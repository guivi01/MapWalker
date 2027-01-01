#include "encounter.h"
#include "navigation.h"
#include "lighting.h"
#include <rlgl.h>
#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <queue>
#include <memory>
#include <stdexcept>
#include <tuple>

namespace {
float distance(Point d) { return hypotf(d.x,d.z); }
Point forward(float yaw) { return {sinf(yaw),cosf(yaw)}; }

// Find a walkable bend around an obstruction. Bound the local search so an
// unreachable player cannot trigger an exhaustive search of the loaded city.
Point approachGoal(const MapStream& map,Point start,Point target) {
    auto clear=[&](Point a,Point b) { return map.clearPath(a,b,.38f); };
    if(clear(start,target)) return target;
    constexpr int side=41,centre=side*side/2;
    auto point=[&](int i) {
        return start+Point{float(i%side-side/2),float(i/side-side/2)}*1.5f;
    };
    std::array<int,side*side> parent{};
    parent.fill(-1);
    parent[centre]=centre;
    using Step=std::pair<float,int>;
    std::priority_queue<Step,std::vector<Step>,std::greater<Step>> open;
    open.emplace(0.f,centre);
    int best=centre;
    for(int budget=160;budget && !open.empty();--budget) {
        int i=open.top().second;
        open.pop();
        Point p=point(i);
        if(distance(p-target)<distance(point(best)-target)) best=i;
        if(i!=centre && clear(p,target)) { best=i; break; }
        for(int dz=-1;dz<=1;dz++) for(int dx=-1;dx<=1;dx++) {
            int j=i+dz*side+dx;
            if(j<0 || j>=side*side || i%side+dx<0 || i%side+dx>=side || parent[j]>=0) continue;
            Point q=point(j);
            if(!clear(p,q) || !map.canEnter(q)) continue;
            parent[j]=i;
            open.emplace(distance(q-target),j);
        }
    }
    while(best!=centre && !clear(start,point(best))) best=parent[best];
    return point(best);
}
// Pick a different move on each attempt, including interrupted attacks.
ZombieMotion nextAttack(bool crawling,ZombieMotion previous,std::mt19937& rng) {
    int first=int(crawling?ZombieMotion::Rake:ZombieMotion::Swipe);
    int count=crawling?2:3;
    int last=int(previous)-first;
    bool skip=last>=0 && last<count;
    int choice=std::uniform_int_distribution<int>(0,count-1-int(skip))(rng);
    if(skip && choice>=last) ++choice;
    return ZombieMotion(first+choice);
}
}

void Encounter::reset() {
    playerStride={};
    allyStrides={};
    enemyStrides={};
    footprints={};
    allies={};
    team=guest=false;
    for(auto& pack:packs) pack.position.reset();
    enemies={};
    preferred=-1;
    hp=100;
    kills=levelKills=0;
    level=1;
    preparation=clearTime=0;
    victory=false;
    inventory={true};
    rounds=ammoLimit;
    loadouts={};
    localSeat=0;
    shots.clear();
    immunity=0;
    deathAge=0;
    drops.clear();
}

const Footprints& Encounter::trackSnow(Point player,Point origin,float depth,float freshSnow,bool riding) {
    if(depth<=0) {
        if(!footprints.marks.empty()) footprints={};
        playerStride={};
        allyStrides={};
        enemyStrides={};
        return footprints;
    }
    footprints.bury(freshSnow);
    auto step=[&](Stride& stride,Point p,bool active,bool zombie) {
        if(active) footprints.walk(stride,p+origin,depth,zombie);
        else stride={};
    };
    step(playerStride,player,!dead() && !riding,false);
    for(size_t i=0;i<allies.size();++i)
        step(allyStrides[i],allies[i].position,allies[i].present && !allies[i].walker.vehicle.mounted,false);
    for(size_t i=0;i<enemies.size();++i) {
        auto& e=enemies[i];
        step(enemyStrides[i],e.p,e.hp>0 && !e.crawling,true);
    }
    return footprints;
}

// Repeatable offline scenario for the graphics check.
void Encounter::setupBattleCheck() {
    reset();
    rng.seed(87);
    for(auto& e:enemies) e.respawn=30;
    for(int i=0;i<5;i++) {
        auto& e=enemies[i];
        e.crawling=i==1;
        e.hp=e.crawling?50:80;
        e.p=Point{0,1.25f};
        if(i==1) e.p={2.8f,1.3f};
        if(i==2) e.p={-4.3f,2};
        if(i==3) e.p={0,-6.5f};
        if(i==4) e.p={3.9f,-3};
    }
}

void Encounter::setupProjectilePreview() {
    reset();
    rng.seed(87);
    for(auto& e:enemies) e.respawn=30;
    auto& target=enemies[0];
    target.p={0,4};
    target.yaw=PI;
    target.hp=175;
    target.stun=10;
}

void Encounter::setupBloodPreview(bool playerDeath) {
    reset();
    rng.seed(87);
    for(auto& e:enemies) e.respawn=30;
    auto& e=enemies[0];
    e.p={0,.86f};
    e.yaw=PI;
    e.hp=45;
    hp=playerDeath?15:100;
}

void Encounter::rebase(Point delta) {
    for(auto& shot:shots) {
        shot.start=shot.start+delta;
        shot.end=shot.end+delta;
    }
    for(auto& d:drops) d.p=d.p+delta;
    if(dead()) playerPool=playerPool+delta;
    for(auto& pack:packs) if(pack.position) pack.position=*pack.position+delta;
    for(auto& e:enemies) if(e.visible()) {
        e.p=e.p+delta;
        e.home=e.home+delta;
        e.goal=e.goal+delta;
    }
}

void Encounter::beginLevel(const MapStream& map,Point player) {
    shots.clear();
    enemies={};
    auto previous=roster;
    std::shuffle(roster.begin(),roster.end(),rng);
    for(int i=0;i<capacity;i++)
        if(kindAt(i)!=previous[i%zombieKindCount]) rigs[i].reset();
    preferred=-1;
    levelKills=0;
    clearTime=0;
    preparation=8;
    placePacks(map,player);
}

Point Encounter::setupAmmoPreview(Point player,Walker& walker) {
    Point crate=player+Point{0,-1.4f};
    packs[int(Supply::Ammo1)].position=crate;
    inventory[int(Weapon::Pistol)]=true;
    loadouts[localSeat].loaded[int(Weapon::Pistol)]=2;
    rounds[int(Weapon::Pistol)]=4;
    walker.equip(Weapon::Pistol);
    return crate;
}

void Encounter::placePacks(const MapStream& map,Point player,bool preview) {
    for(auto& pack:packs) pack.position.reset();
    if(preview) {
        float middle=(packs.size()-1)*.5f;
        for(int i=0;i<int(packs.size());i++) packs[i].position=player+Point{(i-middle)*1.14f,-2.8f};
        return;
    }
    // Keep stable pack indices for network snapshots. Only shuffle eligible drops.
    std::vector<int> order;
    int healsLeft=level==lastLevel?3:2;
    for(int i=int(packs.size())-1;i>=0;--i) {
        const auto& pack=packs[i];
        if(pack.firstLevel>level || (pack.weapon!=Weapon::None && owns(pack.weapon))) continue;
        // Health packs are ordered from weakest to strongest in the catalogue.
        if(pack.healing) {
            if(!healsLeft) continue;
            --healsLeft;
        }
        order.push_back(i);
    }
    std::shuffle(order.begin(),order.end(),rng);
    // Lead with the newest uncollected weapon, then the strongest available heal.
    // If the team has every weapon, put a crate in the first spot instead.
    auto priority=[&](int i) {
        const auto& p=packs[i];
        return std::make_tuple(p.weapon!=Weapon::None,p.isAmmo(),p.firstLevel,p.weapon>=Weapon::Pistol);
    };
    if(order.empty()) return;
    auto best=std::max_element(order.begin(),order.end(),[&](int a,int b){return priority(a)<priority(b);});
    std::iter_swap(order.begin(),best);
    auto heal=std::max_element(order.begin()+1,order.end(),[&](int a,int b){return packs[a].healing<packs[b].healing;});
    if(heal!=order.end()) std::iter_swap(order.begin()+1,heal);
    for(int slot=0;slot<int(order.size());slot++) {
        for(int attempt=0;attempt<80;attempt++) {
            bool tight=attempt>=60;
            bool starter=level==1 && slot==2;
            float near=slot==0?5.f:starter?8.f:slot==1?11.f:18.f;
            float far=slot==0?9.f:starter?14.f:slot==1?17.f:45.f;
            std::optional<Point> via;
            if(slot>=2 && !starter && attempt%2==0 && !tight) {
                via=packs[order[attempt/2%slot]].position;
            }
            Point origin=via.value_or(player);
            float range=tight?random(2,8):via?random(9,21):random(near,far);
            Point p=origin+forward(random(-PI,PI))*range;
            float gap=distance(p-player);
            if(!tight && (gap<near || gap>far)) continue;
            bool free=true;
            for(auto& other:packs)
                if(other.position && distance(*other.position-p)<(tight?1.65f:8.f)) free=false;
            if(free && map.canEnter(p) && map.clearPath(origin,p)) {
                packs[order[slot]].position=p;
                break;
            }
        }
    }
}

bool Encounter::needsAmmo() const {
    for(int i=int(Weapon::Pistol);i<int(Weapon::Count);++i)
        if(inventory[i] && rounds[i]<ammoLimit[i]) return true;
    return false;
}

void Encounter::requestReload(const Walker& walker,int seat) {
    auto& slot=loadouts[seat];
    auto gun=walker.weapon();
    int i=int(gun);
    if(!walker.ranged() || dead() || won() || slot.loading!=Weapon::None ||
       slot.loaded[i]>=feeds[i].capacity || rounds[i]==0) return;
    slot.loading=gun;
    slot.elapsed=0;
}

void Encounter::advanceReload(Walker& walker,int seat,float dt) {
    auto& slot=loadouts[seat];
    walker.poseReload(0);
    if(slot.loading==Weapon::None) return;
    int i=int(slot.loading);
    auto feed=feeds[i];
    // Switching away cancels the current insertion. Completed shells stay loaded.
    if(dead() || won() || walker.weapon()!=slot.loading || !rounds[i]) {
        slot.loading=Weapon::None;
        slot.elapsed=0;
        return;
    }
    if(walker.attacking()) return; // Queue R during shot recovery.
    if(!guest) {
        slot.elapsed+=dt;
        if(slot.elapsed>=feed.seconds) {
            bool shell=slot.loading==Weapon::Shotgun;
            int count=std::min(rounds[i],shell?1:feed.capacity-slot.loaded[i]);
            slot.loaded[i]+=count;
            rounds[i]-=count;
            slot.elapsed=0;
            if(!shell || slot.loaded[i]==feed.capacity || !rounds[i]) slot.loading=Weapon::None;
        }
    }
    walker.poseReload(slot.elapsed/feed.seconds);
}

int Encounter::nearbyPack(const MapStream& map,Point player) const {
    int best=-1,full=-1;
    float reach=1.5f,fullReach=reach;
    for(int i=0;i<int(packs.size());i++) {
        auto p=packs[i].position;
        if(!p) continue;
        float d=distance(*p-player);
        if(d<=reach && map.clearPath(player,*p)) {
            // Prefer usable supplies over full health or ammunition.
            if((hp==100 && packs[i].healing) || (packs[i].isAmmo() && !needsAmmo())) {
                if(d<=fullReach) { fullReach=d; full=i; }
                continue;
            }
            reach=d;
            best=i;
        }
    }
    return best>=0?best:full;
}

bool Encounter::collect(const MapStream& map,Point player,Walker& walker) {
    if(dead() || won()) return false;
    int i=nearbyPack(map,player);
    if(i<0) return false;
    auto item=packs[i].weapon;
    if(packs[i].isAmmo()) {
        if(!needsAmmo()) return false;
        for(int j=int(Weapon::Pistol);j<int(Weapon::Count);++j)
            if(inventory[j]) rounds[j]=std::min(ammoLimit[j],rounds[j]+ammoLimit[j]/2);
    } else if(item!=Weapon::None) {
        if(walker.attacking()) return false;
        inventory[int(item)]=true;
        rounds[int(item)]=ammoLimit[int(item)];
        walker.equip(item);
    } else {
        if(hp>=100) return false;
        hp=std::min(100,hp+packs[i].healing);
    }
    packs[i].position.reset();
    return true;
}

float Encounter::random(float lo,float hi) {
    return std::uniform_real_distribution<float>(lo,hi)(rng);
}

bool Encounter::spawn(Enemy& e,const MapStream& map,Point player,int index) {
    // Mix sentries, local patrols and free roamers. A sentry needs a path
    // to its supply, but need not be visible from the player's position.
    auto role=Behaviour((index+level)%3);
    std::optional<Point> post;
    if(role==Behaviour::Guard) {
        for(int n=0;n<int(packs.size());n++) {
            auto p=packs[(index+level+n)%packs.size()].position;
            if(p && distance(*p-player)>19 && distance(*p-player)<50) { post=p; break; }
        }
        if(!post) role=Behaviour::Patrol;
    }
    for(int attempt=0;attempt<56;attempt++) {
        bool guard=post && attempt<16;
        bool tight=attempt>=44;
        std::optional<Point> via;
        if(!guard && !tight && attempt%2==0)
            via=packs[(index+attempt/2)%packs.size()].position;
        Point origin=guard?*post:via.value_or(player);
        float range=guard?random(2,5):tight?random(6,18):via?random(8,16):random(19,48);
        Point p=origin+forward(random(-PI,PI))*range;
        float gap=distance(p-player);
        if(gap>53 || gap<(tight?6.f:16.f)) continue;
        bool clear=true;
        for(auto& other:enemies) if(&other!=&e && other.hp>0 &&
            distance(other.p-p)<(tight?2.f:7.f)) clear=false;
        if(!clear || !map.canEnter(p) || !map.clearPath(origin,p)) continue;
        int remaining=e.hp;
        bool low=remaining?e.crawling:random(0,1)<.22f;
        e={};
        e.p=e.home=e.goal=p;
        e.behaviour=guard?Behaviour::Guard:role==Behaviour::Guard?Behaviour::Patrol:role;
        e.crawling=low;
        e.hp=remaining?remaining:health(low);
        e.phase=random(0,1);
        e.idleTime=random(0,4);
        e.yaw=random(-PI,PI);
        e.wander=random(1,4);
        // Separate departure windows even when the entire wave spawns together.
        e.searchDelay=(6.f+index*3.5f+random(0,2.5f))/pace();
        return true;
    }
    e.respawn=1;
    return false;
}

bool Encounter::blocked(Point from,Point to) const {
    for(auto& e:enemies) if(e.hp>0) {
        float gap=distance(to-e.p);
        if(gap<(e.crawling?.84f:.58f) && gap<distance(from-e.p)) return true;
    }
    return false;
}

// Measure from the torso for standing enemies and the head for prone ones.
// Recheck the front arc, elevation, reach and obstructions at impact.
Encounter::Enemy* Encounter::target(const MapStream& map,Point player,Point facing,int posture,const WeaponAttack* weapon) {
    Enemy* best=nullptr;
    float closest=weapon?weapon->reach:1.26f;
    for(auto& e:enemies) {
        if(e.hp<=0 || (posture>=0 && e.crawling!=bool(posture))) continue;
        Point centre=e.crawling?e.p+forward(e.yaw)*.49f:e.p;
        Point d=centre-player;
        float gap=distance(d);
        float dot=d.x*facing.x+d.z*facing.z;
        float reach=weapon?(e.crawling?weapon->lowReach:weapon->reach):(e.crawling?.9f:1.26f);
        if(gap>reach || dot<gap*(posture<0?.38f:.73f)) continue;
        if(fabsf(map.height(e.p)-map.height(player))>.68f || !map.clearPath(player,e.p)) continue;
        if(preferred>=0 && &e==&enemies[preferred]) return &e;
        if(gap>closest) continue;
        closest=gap;
        best=&e;
    }
    return best;
}

Strike Encounter::fight(Walker& walker,const MapStream& map,Point player,int hovered,float cursorDistance) {
    if(walker.attacking()) return walker.currentStrike();
    if(walker.ranged()) {
        if(reloading() || empty(walker.weapon())) return walker.currentStrike();
        aimDistance=cursorDistance>0?cursorDistance:walker.weaponAttack()->reach;
        if(hovered>=0 && hovered<capacity && enemies[hovered].hp>0) {
            auto& e=enemies[hovered];
            Point aim=e.p-player;
            aimDistance=distance(aim);
            return walker.fightEnemy(aim,e.crawling);
        }
        return walker.fight(map,player);
    }
    preferred=hovered;
    if(auto e=target(map,player,walker.facing(),-1,walker.weaponAttack())) {
        Point aim=e->p-player;
        if(e->crawling) aim=aim+forward(e->yaw)*.49f;
        return walker.fightEnemy(aim,e->crawling);
    }
    return walker.fight(map,player);
}

void Encounter::pursue(Walker& walker,Enemy& e,int index,const MapStream& map,Point player,float dt) {
    e.searchDelay=std::max(0.f,e.searchDelay-dt);
    e.stun=std::max(0.f,e.stun-dt);
    e.cooldown=std::max(0.f,e.cooldown-dt);
    if(e.stun>0) {
        e.attackBlend=std::max(0.f,e.attackBlend-10*dt);
        return;
    }
    if(e.attack!=ZombieMotion::Count && e.attackBlend>0)
        e.attackTime=std::min(1.f,e.attackTime+dt);
    Point d=player-e.p;
    float gap=distance(d);
    float stop=e.crawling?1.02f:.86f;
    e.sight-=dt;
    e.memory-=dt;
    bool chasing=e.aggressive;
    if(e.sight<=0) {
        e.sight=.19f;
        float alert=e.behaviour==Behaviour::Guard?8.f:e.behaviour==Behaviour::Patrol?11.f:14.f;
        if(gap<(e.aggressive?25.f:alert) && map.clearPath(e.p,player)) e.memory=2.4f;
    }
    e.aggressive=e.memory>0 && gap<26;
    if(e.windup>0) {
        e.attackBlend=std::min(1.f,e.attackBlend+dt*9);
        e.windup=std::max(0.f,zombieContact-e.attackTime);
        if(e.windup==0) {
            Point facing=forward(e.yaw);
            if(immunity<=0 && gap<stop+.34f && d.x*facing.x+d.z*facing.z>.58f*gap &&
               fabsf(map.height(player)-map.height(e.p))<.68f && map.clearPath(e.p,player)) {
                hp=std::max(0,hp-damage(e.crawling));
                walker.takeHit(e.p-player,e.crawling,dead());
                bleed(player,player-e.p,e.crawling?.42f:1.38f,dead());
                if(dead()) playerPool=player-walker.facing()*.83f;
                immunity=.74f;
            }
            e.cooldown=.98f;
        }
        return;
    }
    // Finish the follow-through before turning or chasing again.
    if(e.cooldown>0 && e.attackTime<.79f && e.attackBlend>0) return;
    if(e.aggressive) {
        e.retarget=0;
        e.yaw=atan2f(d.x,d.z);
        if(gap<=stop+.06f) {
            if(e.cooldown==0 && map.clearPath(e.p,player)) {
                e.previous=e.attackBlend>=1.f?e.attack:ZombieMotion::Count;
                e.attack=nextAttack(e.crawling,e.attack,rng);
                e.attackTime=0;
                e.attackBlend=std::max(e.attackBlend,.01f);
                e.windup=zombieContact;
            }
            return;
        }
    } else if(e.searchDelay==0) {
        // Walk towards a sampled position between sightings. A moving survivor
        // can change direction before the next check.
        e.retarget-=dt;
        if(e.retarget<=0) {
            e.goal=approachGoal(map,e.p,player);
            e.retarget=random(2,4);
        }
        Point route=e.goal-e.p;
        if(distance(route)<.18f) {
            e.attackBlend=std::max(0.f,e.attackBlend-7*dt);
            return;
        }
        e.yaw=atan2f(route.x,route.z);
    } else if(e.behaviour!=Behaviour::Roam) {
        if(chasing && !map.clearPath(e.p,e.home)) e.home=e.p;
        if(e.behaviour==Behaviour::Guard || chasing) e.goal=e.home;
        if(distance(e.p-e.goal)<.45f || (e.wander-=dt)<=0) {
            if(distance(e.p-e.home)>.6f) e.goal=e.home;
            else if(e.behaviour==Behaviour::Patrol) {
                Point p=e.home+forward(random(-PI,PI))*random(5,11);
                if(map.canEnter(p) && map.clearPath(e.p,p)) e.goal=p;
            }
            e.wander=24;
        }
        Point route=e.goal-e.p;
        if(distance(route)<.45f) {
            e.attackBlend=std::max(0.f,e.attackBlend-7*dt);
            return;
        }
        e.yaw=atan2f(route.x,route.z);
    } else if((e.wander-=dt)<=0) {
        e.wander=random(1.5f,5);
        e.yaw+=random(-2,2);
    }
    e.attackBlend=std::max(0.f,e.attackBlend-7*dt);
    constexpr float speeds[]={2.45f,3.4f,2.15f,3.75f,2.6f,3.12f,3.47f,2.72f};
    float speed=e.crawling?(e.aggressive?1.45f:.38f):(e.aggressive?speeds[int(kindAt(index))]:.74f);
    speed*=pace();
    // Steer around a blocked step without moving the player's streaming origin.
    float sign=index%2?1.f:-1.f;
    for(float steer:{0.f,.72f,-.72f,1.48f,-1.48f}) {
        float angle=e.yaw+sign*steer;
        Point next=e.p+forward(angle)*(speed*dt);
        if(distance(player-next)<stop && distance(player-next)<gap) continue;
        if(!map.canEnter(next) || !map.clearPath(e.p,next,.38f)) continue;
        bool crowded=false;
        for(auto& other:enemies) if(&other!=&e && other.hp>0 &&
            distance(next-other.p)<.67f && distance(next-other.p)<distance(e.p-other.p)) {
            crowded=true;
            break;
        }
        if(crowded) continue;
        e.p=next;
        e.yaw=angle;
        // Match feet and palm contacts to travel distance, keeping the same
        // cycle phase through gait changes. Strides are metres per rig cycle.
        constexpr float walks[]={.79f,.84f,.62f,.96f,.75f,.84f,.96f,.75f};
        constexpr float runs[]={1.76f,1.98f,1.74f,2.13f,1.90f,1.98f,2.13f,1.90f};
        constexpr float pulls[]={.61f,.88f,1.10f,1.05f,.70f,.88f,.87f,.81f};
        int kind=int(kindAt(index));
        float stride=e.crawling?pulls[kind]:walks[kind]+(runs[kind]-walks[kind])*e.running;
        e.phase=fmodf(e.phase+speed*dt/stride,1.f);
        return;
    }
    if(!e.aggressive) e.wander=0;
}

void Encounter::hit(Enemy& e,Point origin,int amount,Strike move,float visualDelay) {
    // Apply once, after pellet falloff or blast attenuation, on the simulation host.
    if(move==Strike::Fire) amount+=(amount*damageBonus()+50)/100;
    e.hp=std::max(0,e.hp-amount);
    Point wound=e.crawling?e.p+forward(e.yaw)*.46f:e.p;
    bleed(wound,wound-origin,e.crawling?.37f:move>=Strike::BatSwing?1.23f:1.52f,!e.hp,visualDelay);
    e.stun=move==Strike::BatSwing?.55f:.31f;
    e.source=e.attackBlend>.5f?e.attack:e.locomotion();
    e.sourceTime=e.attackBlend>.5f?e.attackTime:e.moving<.5f?e.idleTime:e.phase;
    e.reactionTime=-visualDelay;
    e.attackBlend=0;
    e.windup=0;
    if(e.hp>0)
        e.reaction=e.crawling?ZombieMotion::Flinch:
            (move==Strike::BatSwing || move==Strike::RightPunch || move==Strike::RightKick)?
                ZombieMotion::Stagger:ZombieMotion::Recoil;
    else
        e.reaction=e.crawling?ZombieMotion::Collapse:
            (move==Strike::BatSwing || move==Strike::LeftKick || move==Strike::RightKick)?
                ZombieMotion::Fall:ZombieMotion::Buckle;
    e.memory=2.4f;
    if(e.hp==0) {
        ++kills;
        ++levelKills;
        e.defeated=true;
        e.respawn=random(7,13);
    }
}

namespace {
constexpr float blastRadius=3.4f;
constexpr float gravity=9.81f;
Vector3 trajectory(Vector3 start,Vector3 end,float flight,float age) {
    float t=std::clamp(age,0.f,flight);
    auto p=Vector3Lerp(start,end,t/flight);
    p.y+=.5f*gravity*t*(flight-t);
    return p;
}
}

void Encounter::fire(const MapStream& map,Point player,const Walker& walker,const FirstPersonView* view,int seat) {
    auto item=walker.weapon();
    auto& magazine=loadouts[seat].loaded[int(item)];
    if(!magazine) return;
    --magazine;
    auto stats=walker.weaponAttack();
    auto muzzle=walker.muzzle();
    Point dir=walker.facing();
    float range=item==Weapon::Launcher?std::min(aimDistance,stats->reach):stats->reach;
    int aimed=-1;
    float hitDistance=0,flat=1;
    bool groundHit=false;
    if(view) {
        muzzle=Vector3Transform(muzzle,view->hands);
        auto ray=view->sight;
        flat=hypotf(ray.direction.x,ray.direction.z);
        dir={ray.direction.x/flat,ray.direction.z/flat};
        aimed=hover(map,ray,&hitDistance);
        range=stats->reach*flat;
        if(auto ground=pickGround(map,ray);ground && distance(*ground-player)<range) {
            range=distance(*ground-player);
            groundHit=true;
        }
        if(item==Weapon::Launcher) {
            if(aimed>=0) range=std::min(range,distance(enemies[aimed].p-player));
            else if(!groundHit) range=stats->reach;
        }
    }
    // Clip the shot at the first obstruction, including shots aimed through a wall.
    bool wall=!map.clearPath(player,player+dir*range);
    if(wall) {
        float lo=0,hi=range;
        for(int i=0;i<12;i++) {
            float mid=(lo+hi)*.5f;
            if(map.clearPath(player,player+dir*mid)) lo=mid;
            else hi=mid;
        }
        range=lo;
    }
    Shot shot{item,{muzzle.x,muzzle.z},player+dir*range};
    shot.wall=wall;
    shot.height=muzzle.y-map.height(shot.start);
    shot.endHeight=1.15f;
    if(view) {
        shot.endHeight=view->sight.position.y+view->sight.direction.y*range/flat-map.height(shot.end);
        shot.wall=wall || groundHit;
    }
    if(item==Weapon::Launcher) {
        shot.flight=.4f+range*.027f;
        shot.endHeight=.065f;
        shots.push_back(shot);
        return;
    }
    // Damage is resolved at trigger contact. Stretch only the visible travel
    // so even a close shot reads for a couple of frames.
    constexpr float minFlight=.052f;
    Enemy* nearest=nullptr;
    float closest=range;
    for(auto& e:enemies) {
        if(e.hp<=0) continue;
        Point d=e.p-player;
        float depth=d.x*dir.x+d.z*dir.z;
        float side=fabsf(d.x*dir.z-d.z*dir.x);
        if(view) {
            // Single rounds follow the centre ray. The shotgun also catches
            // nearby silhouettes inside its spread, including on slopes.
            if(aimed>=0 && &e==&enemies[aimed] && hitDistance*flat<=range) {
                if(item==Weapon::Shotgun) hit(e,player,stats->damage-int(hitDistance*5),Strike::Fire,minFlight);
                nearest=&e;
                closest=hitDistance*flat;
                continue;
            }
            if(item!=Weapon::Shotgun || depth<=0 || depth>range || !map.clearPath(player,e.p)) continue;
            float height=view->sight.position.y+view->sight.direction.y*depth/flat-map.height(e.p);
            float vertical=std::max(0.f,fabsf(height-(e.crawling?.35f:1.f))-(e.crawling?.3f:.88f));
            if(hypotf(side,vertical)<.32f+.25f*depth)
                hit(e,player,stats->damage-int(depth*5),Strike::Fire,minFlight);
            continue;
        }
        float width=(e.crawling?.5f:.36f)+(item==Weapon::Shotgun?.25f*depth:0.f);
        if(depth<=0 || depth>range || side>width || !map.clearPath(player,e.p)) continue;
        if(depth<=closest) { nearest=&e; closest=depth; }
        if(item==Weapon::Shotgun) hit(e,player,stats->damage-int(depth*5),Strike::Fire,minFlight);
    }
    if(nearest) {
        shot.wall=false;
        shot.end=nearest->p;
        shot.endHeight=nearest->crawling?.35f:1.2f;
        if(view) {
            shot.end=player+dir*closest;
            shot.endHeight=view->sight.position.y+view->sight.direction.y*hitDistance-map.height(shot.end);
        }
    }
    float speed=item==Weapon::BBGun?135.f:350.f;
    shot.flight=std::max(minFlight,distance(shot.end-shot.start)/speed);
    if(nearest && item!=Weapon::Shotgun) hit(*nearest,player,stats->damage,Strike::Fire,shot.flight);
    shots.push_back(shot);
    if(item==Weapon::Shotgun) {
        shot.pellet=true;
        shot.wall=false;
        Point right{dir.z,-dir.x};
        for(int i=1;i<=7;i++) {
            float angle=i*2.4f,spread=.068f*sqrtf(float(i))*closest;
            auto end=player+dir*closest+right*(spread*cosf(angle));
            if(!map.clearPath(player,end)) continue;
            auto pellet=shot;
            pellet.end=end;
            pellet.endHeight=std::max(.12f,shot.endHeight+spread*.44f*sinf(angle));
            pellet.flight+=i*.002f;
            shots.push_back(pellet);
        }
    }
}

void Encounter::drawShots(const MapStream& map,Camera camera) const {
    if(shots.empty()) return;
    auto view=Vector3Normalize(Vector3Subtract(camera.position,camera.target));
    auto right=Vector3Normalize(Vector3CrossProduct(camera.up,view));
    auto up=Vector3CrossProduct(view,right);
    // Soft particles use the default shader after scene lighting. Keep the
    // opaque depth test so smoke and flashes disappear behind buildings.
    auto puff=[&](Vector3 p,float radius,Color color,float opacity) {
        if(opacity<=0 || radius<=0) return;
        auto edge=[&](float a) {
            return Vector3Add(p,Vector3Add(Vector3Scale(right,radius*cosf(a)),Vector3Scale(up,radius*sinf(a))));
        };
        Vector3 prev=edge(0);
        rlBegin(RL_TRIANGLES);
        for(int i=1;i<=12;i++) {
            auto next=edge(i*PI/6);
            rlColor4ub(color.r,color.g,color.b,(unsigned char)(255*std::min(opacity,1.f)));
            rlVertex3f(p.x,p.y,p.z);
            rlColor4ub(color.r,color.g,color.b,0);
            rlVertex3f(prev.x,prev.y,prev.z);
            rlVertex3f(next.x,next.y,next.z);
            prev=next;
        }
        rlEnd();
    };
    constexpr Color amber{255,152,49,255},hot{255,243,194,255},dust{155,139,119,255};
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    for(const auto& shot:shots) {
        if(!map.contains(shot.start) && !map.contains(shot.end)) continue;
        Vector3 a{shot.start.x,map.height(shot.start)+shot.height,shot.start.z};
        Vector3 b{shot.end.x,map.height(shot.end)+shot.endHeight,shot.end.z};
        float age=shot.age,impact=age-shot.flight;
        bool launcher=shot.item==Weapon::Launcher,bb=shot.item==Weapon::BBGun;
        auto axis=Vector3Normalize(Vector3Subtract(b,a));
        if(launcher && impact<0) {
            auto p=trajectory(a,b,shot.flight,age);
            auto velocity=Vector3Scale(Vector3Subtract(b,a),1/shot.flight);
            velocity.y+=gravity*(shot.flight*.5f-age);
            axis=Vector3Normalize(velocity);
            auto along=[&](float offset){return Vector3Add(p,Vector3Scale(axis,offset));};
            DrawCylinderEx(along(-.10f),along(.045f),.052f,.052f,10,{65,70,53,255});
            DrawCylinderEx(along(-.08f),along(-.05f),.055f,.055f,10,{201,150,61,255});
            DrawCylinderEx(along(.045f),along(.11f),.052f,.018f,10,{150,143,119,255});
        }
        if(!bb && !shot.pellet && age<.155f) {
            float flash=std::max(0.f,1-age/.046f);
            float size=shot.item==Weapon::Shotgun?.42f:launcher?.21f:.29f;
            if(flash>0) {
                auto tip=Vector3Add(a,Vector3Scale(axis,size*flash));
                puff(a,size*1.6f,amber,.72f*flash);
                DrawCylinderEx(a,tip,size*.21f,.004f,7,Fade(hot,flash));
                puff(Vector3Lerp(a,tip,.45f),size*.6f,hot,flash);
            }
            auto smoke=Vector3Add(a,Vector3Scale(axis,.12f+age*1.8f));
            smoke.y+=age*.55f;
            puff(smoke,.09f+age*1.6f,LIGHTGRAY,.42f*(1-age/.155f));
        }
        if(!launcher) {
            // Short exposure streak with a tapered tail, never a muzzle-to-hit beam.
            float t=age/shot.flight;
            if(t<1) {
                float head=.16f+.84f*t;
                auto to=Vector3Lerp(a,b,head);
                float span=std::min(.145f,(bb?.26f:1.35f)/std::max(.01f,Vector3Distance(a,b)));
                auto from=Vector3Lerp(a,b,head-span);
                float width=shot.pellet?.009f:bb?.014f:.019f;
                if(Vector3DistanceSqr(from,to)>1e-8f)
                    DrawCylinderEx(from,to,width*.18f,width,5,Fade(bb?LIGHTGRAY:hot,shot.pellet?.57f:.88f));
                puff(to,width*3,bb?WHITE:hot,.8f);
            }
            if(shot.wall && impact>=0) {
                auto p=Vector3Subtract(b,Vector3Scale(axis,impact*.85f));
                p.y+=impact*.6f;
                puff(p,.07f+impact, dust,.85f*(1-impact/.24f));
            }
        } else if(impact<0) {
            for(int i=1;i<=6;i++) {
                float lag=i*.011f;
                if(lag<age) puff(trajectory(a,b,shot.flight,age-lag),.046f+lag,
                                 LIGHTGRAY,.23f*(1-lag/.08f));
            }
        } else {
            // Stable directions keep each particle on its own path at any frame rate.
            float t=impact,fade=1-t/1.15f;
            for(int i=0;i<15;i++) {
                float angle=i*2.4f,speed=1.8f+.67f*(i%5);
                Vector3 dir{cosf(angle),0,sinf(angle)};
                auto cloud=Vector3Add(b,Vector3Scale(dir,speed*t/(1+1.65f*t)));
                cloud.y+=t*(.45f+.48f*(i%6));
                cloud.x+=.32f*t*t;
                puff(cloud,.17f+(.68f+.12f*(i%4))*sqrtf(t),i%3?DARKGRAY:dust,fade);
                if(i%3==0) {
                    auto ground=Vector3Add(b,Vector3Scale(dir,blastRadius*(1-expf(-4*t))));
                    ground.y+=.15f*t;
                    puff(ground,.18f+.88f*t,dust,.65f*fade);
                }
                if(t<.43f) {
                    auto spark=Vector3Add(b,Vector3Scale(dir,speed*2*t));
                    spark.y+=t*(1.3f+i%5-gravity*.5f*t);
                    if(spark.y>b.y) {
                        auto tail=Vector3Lerp(b,spark,.81f);
                        tail.y+=.075f*t;
                        if(t>.001f) DrawCylinderEx(tail,spark,.005f,.018f,4,Fade(amber,1-t/.43f));
                        puff(spark,.085f,hot,1-t/.43f);
                    }
                }
            }
            if(t<.32f) {
                float heat=1-t/.32f;
                for(int i=0;i<8;i++) {
                    float r=.12f+(2+i%3)*t;
                    Vector3 flame{b.x+r*cosf(i*2.4f),b.y+.13f+t*(1+2*(i%4)),b.z+r*sinf(i*2.4f)};
                    puff(flame,.42f+1.45f*t,i%2?amber:ORANGE,heat);
                    puff(flame,.29f+.55f*t,hot,heat*heat);
                }
                puff({b.x,b.y+.28f+2*t,b.z},1.6f,hot,heat*heat);
            }
        }
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

void Encounter::melee(const MapStream& map,Point player,const Walker& walker) {
    auto move=walker.currentStrike();
    auto weapon=walker.weaponAttack();
    if(auto e=target(map,player,walker.facing(),walker.targetsCrawler(),weapon)) {
        int damage=weapon?weapon->damage:(move==Strike::LeftPunch || move==Strike::RightPunch?32:50);
        hit(*e,player,damage,move);
    }
}

void Encounter::update(const MapStream& map,Point player,Walker& walker,float dt,const FirstPersonView* view) {
    advanceBlood(map,dt);
    immunity=std::max(0.f,immunity-dt);
    if(dead()) {
        shots.clear();
        deathAge+=dt;
        return;
    }
    if(victory) return;
    for(auto& shot:shots) {
        float before=shot.age;
        shot.age+=dt;
        if(shot.item==Weapon::Launcher && before<shot.flight && shot.age>=shot.flight) {
            for(auto& e:enemies) {
                float gap=distance(e.p-shot.end);
                if(e.hp>0 && gap<=blastRadius && map.clearPath(shot.end,e.p))
                    hit(e,shot.end,guns[int(Weapon::Launcher)-int(Weapon::Pistol)].damage-int(20*gap),Strike::Fire);
            }
        }
    }
    shots.erase(std::remove_if(shots.begin(),shots.end(),[](const Shot& s) {
        return s.age>=s.flight+(s.item==Weapon::Launcher?1.15f:s.wall?.24f:.11f);
    }),shots.end());
    // Advance existing reactions before firing, so a new shot and its visual
    // reaction share the same time origin even at low frame rates.
    for(auto& e:enemies) if(e.reaction!=ZombieMotion::Count) {
        e.reactionTime+=dt;
        if(e.hp>0 && e.reactionTime>=.5f) e.reaction=ZombieMotion::Count;
    }
    if(walker.atContact() && walker.ranged()) fire(map,player,walker,view,localSeat);
    if(preparation>0) {
        preparation=std::max(0.f,preparation-dt);
        if(preparation>0) return;
    }
    if(levelKills==waveSize()) {
        clearTime+=dt;
        if(clearTime>=3) {
            if(level==lastLevel) victory=true;
            else {
                ++level;
                beginLevel(map,player);
            }
            return;
        }
    }
    if(walker.atContact() && !walker.ranged()) melee(map,player,walker);
    for(int i=0;i<waveSize();i++) {
        auto& e=enemies[i];
        if(e.hp==0) {
            if(e.defeated && !e.visible()) continue;
            if((e.respawn-=dt)<=0) {
                e.reaction=ZombieMotion::Count;
                if(!e.defeated) spawn(e,map,player,i);
            }
            continue;
        }
        // Ordinary loss of sight must never move a zombie. Only recycle
        // distant enemies when the player walks away from the encounter.
        Point focus=player;
        Walker* victim=&walker;
        for(auto& ally:allies) if(ally.present &&
            distance(ally.position-e.p)<distance(focus-e.p)) {
            focus=ally.position;
            victim=&ally.walker;
        }
        if(distance(e.p-focus)>115 && (e.respawn-=dt)<=0 && spawn(e,map,focus,i)) continue;
        Point before=e.p;
        pursue(*victim,e,i,map,focus,dt);
        if(dead() && victim!=&walker) walker.takeHit(e.p-player,false,true);
        bool stepped=distance(e.p-before)>.00001f;
        e.idleTime+=dt;
        // Pick the gait while fully at rest. Finish the idle transition
        // before blending between walk and run at the same foot phase.
        if(e.moving==0) e.running=e.aggressive?1.f:0.f;
        else if(e.moving==1 && stepped)
            e.running=std::clamp(e.running+dt*(e.aggressive?6.f:-5.f),0.f,1.f);
        e.moving=std::clamp(e.moving+dt*(stepped?7.f:-5.f),0.f,1.f);
    }
}

void Encounter::prepare(Point player,float radius) {
    for(int i=0;i<capacity;i++) {
        auto& e=enemies[i];
        // Advance AI and clip clocks independently. Only skin meshes that a
        // render pass can use, sampling the current pose on re-entry.
        // The host also needs hit meshes for first-person shots fired by
        // teammates outside the host's own draw distance.
        bool needed=distance(e.p-player)<=radius+5;
        if(team && !guest && !needed)
            for(const auto& ally:allies)
                if(ally.present && distance(e.p-ally.position)<=50) { needed=true; break; }
        if(!e.visible() || !needed) {
            e.posed=false;
            continue;
        }
        if(e.posed && (dead() || (!e.hp && e.reactionTime>=1.3f))) continue;
        if(!rigs[i]) {
            rigs[i]=std::make_unique<Zombie>();
            rigs[i]->load(kindAt(i),{});
        }
        e.posed=true;
        auto travel=e.locomotion();
        auto sample=[&](ZombieMotion mode,float clock){
            return mode<=ZombieMotion::Crawl?rigs[i]->cycleTime(mode,clock):clock;
        };
        float clock=sample(travel,e.moving<.5f?e.idleTime:e.phase);
        if(e.reaction!=ZombieMotion::Count) {
            bool returning=e.hp>0 && e.reactionTime>.35f;
            rigs[i]->react(returning?travel:e.source,returning?clock:sample(e.source,e.sourceTime),
                           e.reaction,std::max(0.f,e.reactionTime));
            continue;
        }
        // Chain attacks from the previous resting pose without snapping the feet.
        if(e.windup>0 && e.previous!=ZombieMotion::Count && e.attackTime<.12f)
            rigs[i]->poseAttack(e.previous,0,e.attack,e.attackTime,e.attackTime/.12f);
        else if(e.attackBlend>0)
            rigs[i]->poseAttack(travel,clock,e.attack,e.attackTime,e.attackBlend);
        else rigs[i]->travel(e.phase,e.idleTime,e.moving,e.running,e.crawling);
    }
}

Encounter::Placement Encounter::placement(const MapStream& map,const Enemy& e) const {
    // Lower the resting body below the surface just before slot reuse.
    float sink=e.hp>0?0.f:.75f*std::clamp(1-e.respawn,0.f,1.f);
    return {{e.p.x,map.height(e.p)-sink,e.p.z},0};
}

int Encounter::hover(const MapStream& map,Ray ray,float* hitDistance) const {
    int selected=-1;
    float nearest=1e9f;
    for(int i=0;i<capacity;i++) {
        auto& e=enemies[i];
        if(!e.hp || !e.posed || !map.contains(e.p)) continue;
        auto pose=placement(map,e);
        auto hit=rigs[i]->pick(ray,pose.position,e.yaw,pose.tilt);
        if(hit.hit && hit.distance<nearest &&
           (!hitDistance || map.clearPath({ray.position.x,ray.position.z},e.p))) {
            nearest=hit.distance;
            selected=i;
        }
    }
    if(hitDistance) *hitDistance=nearest;
    return selected;
}

void Encounter::drawPack(Supply type,Vector3 base) {
    constexpr Color ivory{248,244,215,255},navy{29,44,53,255},green{32,151,102,255},
        orange{245,111,32,255},blue{53,132,198,255},steel{168,184,176,255};
    auto box=[&](float x,float y,float z,float w,float h,float d,Color color) {
        DrawCube({base.x+x,base.y+y,base.z+z},w,h,d,color);
    };
    auto badge=[&](float y,float z,float size) {
        for(float side:{-1.f,1.f}) {
            box(0,y,side*z,size,size/3,.008f,ivory);
            box(0,y,side*z,size/3,size,.009f,ivory);
        }
    };
    auto handle=[&](float y) {
        for(float side:{-1.f,1.f}) box(side*.065f,y,0,.024f,.06f,.035f,navy);
        box(0,y+.03f,0,.15f,.02f,.035f,navy);
    };
    switch(type) {
    case Supply::Ammo1: case Supply::Ammo2: case Supply::Ammo3: {
        // Open steel field case with a hinged lid and two rows of cartridges.
        constexpr Color olive{84,102,62,255},rim{131,146,87,255},brass{242,185,65,255},
            copper{203,99,48,255},black{36,43,37,255};
        box(0,.116f,0,.61f,.22f,.34f,olive);
        box(0,.029f,0,.63f,.046f,.36f,black);
        box(0,.22f,0,.634f,.04f,.364f,rim);
        box(0,.24f,0,.57f,.012f,.30f,black);
        box(0,.336f,-.18f,.63f,.246f,.032f,olive);
        box(0,.34f,-.159f,.565f,.192f,.014f,black);
        box(0,.451f,-.18f,.64f,.025f,.044f,rim);
        for(float s:{-1.f,1.f}) {
            box(s*.238f,.125f,0,.04f,.21f,.355f,rim);
            box(s*.195f,.19f,.187f,.059f,.102f,.022f,navy);
            box(s*.195f,.184f,.201f,.04f,.052f,.012f,steel);
            box(s*.312f,.135f,0,.025f,.038f,.18f,black);
            for(int i=-1;i<=1;i++) {
                box(i*.055f,.121f,s*.171f,.031f,.079f,.006f,brass);
                box(i*.055f,.171f,s*.171f,.021f,.019f,.006f,brass);
            }
        }
        for(int row=0;row<2;++row) for(int i=-3;i<=3;++i) {
            float x=base.x+i*.076f,z=base.z-.066f+row*.135f,y=base.y+.244f;
            float h=row?.087f:.118f;
            DrawCylinder({x,y,z},.031f,.031f,h,10,brass);
            DrawCylinder({x,y+h,z},.022f,.031f,.018f,10,brass);
            DrawCylinder({x,y+h+.018f,z},.009f,.022f,.049f,10,copper);
        }
        break;
    }
    case Supply::Bat: case Supply::Machete: case Supply::Pistol: case Supply::Shotgun:
    case Supply::BBGun: case Supply::Launcher: case Supply::Lewis: case Supply::Minimi: break; // Handled by drawPickup.
    case Supply::Bandage:
        DrawCylinder(base,.102f,.102f,.14f,20,ivory);
        DrawCylinder({base.x,base.y+.045f,base.z},.104f,.104f,.05f,20,green);
        DrawCylinder({base.x,base.y+.14f,base.z},.038f,.038f,.003f,20,navy);
        box(.123f,.009f,0,.108f,.018f,.14f,ivory);
        break;
    case Supply::Dressing:
        box(0,.045f,0,.32f,.09f,.21f,ivory);
        box(0,.05f,0,.18f,.1f,.216f,blue);
        box(0,.103f,0,.118f,.008f,.04f,ivory);
        box(0,.103f,0,.04f,.009f,.118f,ivory);
        for(float side:{-1.f,1.f}) box(side*.17f,.045f,0,.025f,.02f,.21f,steel);
        break;
    case Supply::Pouch:
        box(0,.11f,0,.34f,.22f,.174f,green);
        box(0,.204f,0,.35f,.024f,.181f,navy);
        box(0,.228f,0,.32f,.024f,.16f,green);
        for(float side:{-1.f,1.f}) box(side*.125f,.11f,0,.031f,.22f,.18f,navy);
        badge(.105f,.088f,.136f);
        break;
    case Supply::FirstAid:
        box(0,.134f,0,.44f,.268f,.16f,ivory);
        box(0,.134f,0,.45f,.276f,.034f,green);
        box(0,.13f,0,.196f,.196f,.168f,green);
        for(float side:{-1.f,1.f}) box(side*.15f,.246f,0,.049f,.055f,.17f,navy);
        handle(.28f);
        badge(.13f,.085f,.144f);
        break;
    case Supply::Trauma:
        box(0,.206f,0,.36f,.412f,.24f,orange);
        box(0,.042f,0,.38f,.084f,.255f,navy);
        for(float side:{-1.f,1.f}) {
            box(side*.22f,.164f,0,.092f,.267f,.21f,orange);
            box(side*.22f,.215f,0,.096f,.043f,.216f,ivory);
            box(0,.139f,side*.14f,.31f,.152f,.06f,navy);
            box(0,.139f,side*.156f,.29f,.123f,.05f,orange);
            box(0,.12f,side*.182f,.29f,.035f,.008f,ivory);
        }
        handle(.427f);
        badge(.31f,.121f,.15f);
        break;
    case Supply::Count: break;
    }
}

void Encounter::bleed(Point origin,Point direction,float height,bool lethal,float delay) {
    auto sample=[&](float a,float b){ return std::uniform_real_distribution<float>(a,b)(effectsRng); };
    float heading=atan2f(direction.x,direction.z);
    for(int i=0;i<(lethal?26:16);i++) {
        Point v=forward(heading+sample(-1.38f,1.38f))*sample(.55f,2.8f);
        drops.push_back({origin,v,height+sample(-.09f,.09f),sample(-.65f,2.15f),sample(.012f,.037f),-delay});
    }
}

void Encounter::advanceBlood(const MapStream& map,float dt) {
    for(auto& d:drops) {
        d.age+=dt;
        if(d.height<=0 || d.age<=0) continue;
        float step=std::min(d.age,dt);
        // Keep height relative to the terrain, including when the active tile changes.
        float base=map.height(d.p);
        d.p=d.p+d.velocity*step;
        d.height+=base-map.height(d.p)+(d.vertical-4.905f*step)*step;
        d.vertical-=9.81f*step;
    }
    drops.erase(std::remove_if(drops.begin(),drops.end(),[](const Drop& d){return d.age>=3;}),drops.end());
}

void Encounter::drawBlood(const MapStream& map,Point player,float radius) const {
    // Match the depth-tested ground surface, with a small bias above road markings.
    auto ground=[&](Point p,float bias){return Vector3{p.x,map.height(p)+bias,p.z};};
    auto stain=[&](Point p,float size,float phase,bool pool) {
        if(size<.003f || distance(p-player)>radius+2) return;
        int segments=pool?40:7;
        float bias=pool?.013f:.009f;
        Vector3 centre=ground(p,bias);
        auto edge=[&](float a) {
            float r=size*(1+.11f*sinf(3*a+phase)+.072f*cosf(7*a-phase)+.04f*sinf(11*a));
            return ground(p+Point{cosf(a)*r,sinf(a)*r*.84f},bias);
        };
        auto prev=edge(0);
        for(int i=1;i<=segments;i++) {
            auto next=edge(2*PI*i/segments);
            rlColor4ub(132,7,15,255);
            rlVertex3f(centre.x,centre.y,centre.z);
            rlColor4ub(79,4,9,255);
            rlVertex3f(next.x,next.y,next.z);
            rlVertex3f(prev.x,prev.y,prev.z);
            prev=next;
        }
    };
    rlBegin(RL_TRIANGLES);
    rlNormal3f(0,1,0);
    rlTexCoord2f(2,0);
    for(auto& d:drops) if(d.height<=0)
        stain(d.p,d.size*1.75f*std::min(1.f,3-d.age),d.velocity.x,false);
    auto pool=[&](Point p,float age,float remaining,float phase) {
        float u=std::clamp(age/1.45f,0.f,1.f);
        float size=.71f*u*(2-u)*std::clamp(remaining,0.f,1.f);
        stain(p,size,phase,true);
    };
    if(dead()) pool(playerPool,deathAge-.82f,1,2.1f);
    for(auto& e:enemies) if(!e.hp && e.visible()) {
        bool back=e.reaction==ZombieMotion::Fall;
        float shift=e.crawling?.25f:back?-1.15f:.43f;
        float land=e.crawling?.41f:back?.69f:.82f;
        pool(e.p+forward(e.yaw)*shift,e.reactionTime-land,e.respawn,e.yaw);
    }
    rlTexCoord2f(0,0);
    rlEnd();
    for(auto& d:drops) if(d.age>=0 && d.height>0 && distance(d.p-player)<radius+2) {
        Vector3 head=ground(d.p,d.height);
        Vector3 tail{head.x-.035f*d.velocity.x,head.y-.035f*d.vertical,head.z-.035f*d.velocity.z};
        DrawCylinderEx(head,tail,d.size,d.size*.22f,5,{188,8,16,255});
    }
}

void Encounter::draw(const MapStream& map,Point player,float radius,bool shadowPass) const {
    ViewBounds view;
    for(auto& ally:allies) if(ally.present) {
        auto& ride=ally.walker.vehicle;
        if(ride.plane() && ride.altitude>0) {
            // A loop can carry a visible aircraft beyond the ground draw radius.
            if(!view.visible(ride.centre,ride.height+1.35f,6,6,6)) continue;
        } else if(distance(ally.position-player)>radius+5) continue;
        ally.walker.draw(shadowPass);
    }
    for(int i=0;i<int(packs.size());i++) {
        auto p=packs[i].position;
        if(p && distance(*p-player)<=radius+1 && map.contains(*p)) {
            Vector3 base{p->x,map.height(*p),p->z};
            if(packs[i].weapon!=Weapon::None) Walker::drawPickup(packs[i].weapon,base);
            else drawPack(Supply(i),base);
        }
    }
    for(int i=0;i<capacity;i++) {
        auto& e=enemies[i];
        if(!e.posed || !e.visible() || distance(e.p-player)>radius+5 || !map.contains(e.p)) continue;
        auto pose=placement(map,e);
        if(!view.visible(e.p,pose.position.y,2.5f,2.5f,2.5f)) continue;
        Vector2 grade{};
        if(!e.hp) {
            float amount=std::clamp(e.reactionTime*2,0.f,1.f);
            grade.x=amount*(map.height(e.p+Point{.5f,0})-map.height(e.p-Point{.5f,0}));
            grade.y=amount*(map.height(e.p+Point{0,.5f})-map.height(e.p-Point{0,.5f}));
        }
        bool flash=e.reaction!=ZombieMotion::Count && e.reactionTime>=0 && e.reactionTime<.075f;
        rigs[i]->drawWorld(pose.position,e.yaw,pose.tilt,flash,grade,shadowPass);
    }
}

namespace {
Rectangle zoomButton(int step) {
    return {float(GetScreenWidth()-107-step*57-16),float(GetScreenHeight()-75),32,29};
}

// Clip the radar disc against a tile and then each water triangle. This
// preserves the shoreline without drawing the internal edges of sea strips.
struct RadarPolygon {
    std::array<Point,48> points;
    int count=0;
    void clip(Point a,Point b) {
        if(count<3) return;
        auto side=[&](Point p){return (b.x-a.x)*(p.z-a.z)-(b.z-a.z)*(p.x-a.x);};
        RadarPolygon out;
        Point prev=points[count-1];
        float start=side(prev);
        for(int i=0;i<count;i++) {
            Point p=points[i];
            float end=side(p);
            if((start<0 && end>0) || (start>0 && end<0))
                out.points[out.count++]=prev+(p-prev)*(start/(start-end));
            if(end>=0) out.points[out.count++]=p;
            prev=p;
            start=end;
        }
        *this=out;
    }
};
}

void Encounter::zoomRadar(int steps) {
    radarZoom=std::clamp(radarZoom+steps,0,int(std::size(radarRanges))-1);
}

bool Encounter::radarInput(bool cursor) {
    int step=0;
    for(int i:{-1,1}) if(cursor && CheckCollisionPointRec(GetMousePosition(),zoomButton(i))) step=i;
    if(!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) zoomPressed=false;
    if(step && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        zoomPressed=true;
        zoomRadar(step);
    }
    if(IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) zoomRadar(-1);
    if(IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) zoomRadar(1);
    return step || zoomPressed;
}

void Encounter::radar(const MapStream& map,Camera camera,Point player,Point facing,int minutes,bool lobby) const {
    constexpr Color frame{21,36,42,223},line{91,124,129,180},gold{255,203,100,255};
    int x=GetScreenWidth()-107,y=GetScreenHeight()-176;
    float range=float(radarRanges[radarZoom]);
    Point back{camera.position.x-camera.target.x,camera.position.z-camera.target.z};
    float span=distance(back);
    back=span>.0001f?back*(1/span):facing*(-1);
    auto rotate=[&](Point d,float scale) {
        return Vector2{x+(back.z*d.x-back.x*d.z)*scale,y+(back.x*d.x+back.z*d.z)*scale};
    };
    auto marker=[&](Point p) {
        Point d=p-player;
        return rotate(d,74.f/std::max(range,distance(d)));
    };
    // Keep the clock centred above the radar at every window size.
    int cy=y-121;
    DrawRectangleRounded({float(x-63),float(cy-18),126,36},.45f,8,frame);
    if(minutes>=360 && minutes<1080) {
        DrawCircle(x-42,cy,6,gold);
        for(int i=0;i<8;i++) {
            float a=i*PI/4;
            DrawLineV({x-42+9*cosf(a),cy+9*sinf(a)},{x-42+12*cosf(a),cy+12*sinf(a)},gold);
        }
    } else {
        DrawCircle(x-42,cy,10,{184,218,255,255});
        DrawCircle(x-38,cy-4,9,{21,36,42,255});
    }
    auto label=TextFormat("%02d:%02d",minutes/60,minutes%60);
    DrawText(label,x+15-MeasureText(label,24)/2,cy-12,24,{242,246,230,255});
    DrawCircle(x,y,99,frame);
    DrawCircle(x,y,75,{12,23,31,255});
    RadarPolygon disc;
    for(int i=0;i<40;i++) disc.points[disc.count++]=forward(i*2*PI/40)*range;
    auto fill=[&](const RadarPolygon& shape,Color color) {
        if(shape.count<3) return;
        std::array<Vector2,48> vertices;
        for(int i=0;i<shape.count;i++) vertices[i]=rotate(shape.points[i],74/range);
        DrawTriangleFan(vertices.data(),shape.count,color);
    };
    for(auto& [key,w]:map.sections()) {
        Point local=player-map.offset(key);
        if(std::abs(local.x)>limit+range || std::abs(local.z)>limit+range) continue;
        RadarPolygon tile=disc;
        Point corners[]={{-limit,-limit},{limit,-limit},{limit,limit},{-limit,limit}};
        for(int i=0;i<4;i++) tile.clip(corners[i]-local,corners[(i+1)%4]-local);
        if(tile.count<3) continue;
        fill(tile,{48,71,65,255});
        for(auto& area:w.water) {
            if(local.x<area.lo.x-range || local.x>area.hi.x+range ||
               local.z<area.lo.z-range || local.z>area.hi.z+range) continue;
            for(auto& tri:area.triangles) {
                RadarPolygon water=tile;
                for(int i=0;i<3;i++) water.clip(tri[i]-local,tri[(i+1)%3]-local);
                fill(water,{33,124,172,255});
            }
        }
    }
    DrawCircleLines(x,y,98,line);
    DrawCircleLines(x,y,76,line);
    const char* cardinal[]={"N","E","S","W"};
    for(int i=0;i<24;i++) {
        float a=i*PI/12;
        Point dir{sinf(a),-cosf(a)};
        if(i%6) DrawLineEx(rotate(dir,80),rotate(dir,i%3?83.f:88.f),1.5f,line);
        else {
            auto p=rotate(dir,87);
            const char* text=cardinal[i/6];
            DrawText(text,int(p.x)-MeasureText(text,17)/2,int(p.y)-8,17,i?RAYWHITE:gold);
        }
    }
    for(int step:{-1,1}) {
        Rectangle r=zoomButton(step);
        bool enabled=radarZoom+step>=0 && radarZoom+step<int(std::size(radarRanges));
        bool hover=IsCursorOnScreen() && CheckCollisionPointRec(GetMousePosition(),r);
        DrawRectangleRounded(r,.4f,6,hover && enabled?Color{50,110,103,255}:frame);
        Color tint=enabled?RAYWHITE:line;
        DrawRectangle(int(r.x)+9,int(r.y)+13,14,3,tint);
        if(step<0) DrawRectangle(int(r.x)+15,int(r.y)+7,3,15,tint);
    }
    DrawRectangle(x-37,y+101,74,29,frame);
    const char* scale=TextFormat("%d m",int(range));
    DrawText(scale,x-MeasureText(scale,16)/2,y+108,16,RAYWHITE);
    DrawCircleLines(x,y,37,line);
    DrawLine(x-80,y,x+80,y,line);
    DrawLine(x,y-80,x,y+80,line);
    if(!lobby) for(auto& item:packs) if(item.position && distance(*item.position-player)<=range) {
        auto p=marker(*item.position);
        if(item.weapon!=Weapon::None) {
            DrawRectangle(int(p.x)-3,int(p.y)-3,7,7,gold);
            if(item.firstLevel==level) DrawCircleLines(int(p.x),int(p.y),7,gold);
        }
        else if(item.isAmmo()) {
            for(int k=-1;k<=1;k++)
                DrawRectangle(int(p.x)+3*k-1,int(p.y)-4,2,9,ORANGE);
        } else {
            DrawRectangle(int(p.x)-4,int(p.y)-1,9,3,{125,236,182,255});
            DrawRectangle(int(p.x)-1,int(p.y)-4,3,9,{125,236,182,255});
        }
    }
    if(!lobby) for(auto& e:enemies) if(e.hp>0) {
        auto p=marker(e.p);
        if(e.aggressive) DrawCircleLines(int(p.x),int(p.y),6,{255,166,115,255});
        DrawCircleV(p,3.6f,{255,83,80,255});
    }
    for(auto& ally:allies) if(ally.present) DrawCircleV(marker(ally.position),4,SKYBLUE);
    Point side{facing.z,-facing.x};
    DrawCircle(x,y,7,{12,23,31,255});
    DrawTriangle(rotate(facing,10),rotate(side-facing,4),rotate(side+facing,-4),WHITE);
}

void Encounter::hud(const MapStream& map,Camera camera,Point player,bool fallen) const {
    constexpr Color dark{17,30,37,234},pale{242,246,230,255},red{247,91,68,255};
    int w=GetScreenWidth(),h=GetScreenHeight();
    auto behind=[&](Vector3 p) {
        return camera.projection==CAMERA_PERSPECTIVE &&
            Vector3DotProduct(Vector3Subtract(p,camera.position),Vector3Subtract(camera.target,camera.position))<.05f;
    };
    if(immunity>.48f) DrawRectangle(0,0,w,h,Fade(red,(immunity-.48f)*.75f));
    for(auto& e:enemies) {
        if(!e.hp || (!e.aggressive && e.stun<=0) || distance(player-e.p)>15 ||
            !map.clearPath(player,e.p)) continue;
        Vector3 label{e.p.x,map.height(e.p)+(e.crawling?1.08f:2.28f),e.p.z};
        if(behind(label)) continue;
        auto screen=GetWorldToScreen(label,camera);
        int x=int(screen.x)-23,y=int(screen.y);
        DrawRectangle(x,y,46,7,dark);
        DrawRectangle(x+1,y+1,std::min(44,44*e.hp/health(e.crawling)),5,red);
        if(e.windup>0) DrawRectangle(x,y+8,int(46*(1-e.windup/zombieContact)),4,GOLD);
    }
    if(!dead() && !victory) {
        constexpr Color mint{133,236,186,255};
        for(const auto& pack:packs) {
            if(!pack.position || distance(*pack.position-player)>15) continue;
            Point p=*pack.position;
            Vector3 anchor{p.x,map.height(p)+pack.height+.24f,p.z};
            if(behind(anchor) || (camera.projection==CAMERA_PERSPECTIVE && !map.clearPath(player,p))) continue;
            auto screen=GetWorldToScreen(anchor,camera);
            int x=int(screen.x),y=int(screen.y);
            if(pack.weapon!=Weapon::None || pack.isAmmo()) {
                const char* label=pack.isAmmo()?pack.name:weaponNames[int(pack.weapon)];
                int width=MeasureText(label,15);
                DrawRectangle(x-width/2-6,y-10,width+12,21,dark);
                DrawText(label,x-width/2,y-7,15,pack.isAmmo()?ORANGE:Color{255,203,100,255});
                continue;
            }
            DrawCircle(x,y,10,dark);
            DrawRectangle(x-6,y-2,12,4,mint);
            DrawRectangle(x-2,y-6,4,12,mint);
        }
        int i=nearbyPack(map,player);
        if(i>=0) {
            auto& pack=packs[i];
            const char* prompt=pack.weapon!=Weapon::None?TextFormat("[F]  Equip %s",pack.name):
                pack.isAmmo()?(needsAmmo()?"[F]  Ammo   +50% per gun":
                    (std::any_of(inventory.begin()+int(Weapon::Pistol),inventory.end(),[](bool b){return b;})?
                     "Ammo full":"Find a gun first")):
                hp==100?TextFormat("%s   |   Full health",pack.name):
                TextFormat("[F]  %s   +%d HP",pack.name,std::min(100-hp,pack.healing));
            DrawRectangle(18,h-180,256,36,dark);
            DrawText(prompt,32,h-170,16,mint);
        }
    }
    DrawRectangle(18,h-144,256,96,dark);
    DrawText(TextFormat("Level %d / %d",level,lastLevel),32,h-133,17,pale);
    DrawText(TextFormat("%d left",waveSize()-levelKills),183,h-133,17,pale);
    if(!dead() && !victory && (preparation>0 || levelKills==waveSize())) {
        std::string notice=TextFormat("Level %d cleared",level),details;
        if(preparation>0) {
            notice=TextFormat("Level %d    |    Collect [F]    |    %ds",level,int(ceilf(preparation)));
            std::string weapons;
            int crates=0,healing=0;
            for(const auto& pack:packs) if(pack.position) {
                if(pack.weapon!=Weapon::None && pack.firstLevel==level) {
                    if(!weapons.empty()) weapons+=" + ";
                    weapons+=weaponNames[int(pack.weapon)];
                }
                crates+=pack.isAmmo();
                healing+=pack.healing;
            }
            if(!weapons.empty()) notice+="    |    New: "+weapons;
            details=level==1?"Gold rings mark new weapons    /    Pistol and ammo at level 2":
                TextFormat("Gun damage +%d%%    /    Ammo crates %d    /    Healing %d HP",damageBonus(),crates,healing);
        }
        int width=std::max(MeasureText(notice.c_str(),19),MeasureText(details.c_str(),15));
        DrawRectangle((w-width)/2-15,163,width+30,details.empty()?40:62,dark);
        DrawText(notice.c_str(),(w-MeasureText(notice.c_str(),19))/2,174,19,{255,203,100,255});
        if(!details.empty()) DrawText(details.c_str(),(w-MeasureText(details.c_str(),15))/2,200,15,pale);
    }
    DrawText(TextFormat(team?"Team HP %d":"HP  %d / 100",hp),32,h-97,17,pale);
    DrawText(TextFormat("Kills  %d",kills),183,h-97,17,pale);
    DrawRectangle(32,h-70,226,9,{63,81,87,255});
    DrawRectangle(32,h-70,226*hp/100,9,hp>30?Color{133,236,186,255}:red);
    if((dead() && fallen) || victory) {
        DrawRectangle(0,0,w,h,{13,15,24,176});
        const char* title=victory?"All levels cleared":team?"Your team fell":"You fell";
        const char* prompt=guest?"Waiting for host    M   Room menu":team?"R   Restart team    M   Room menu":"R   Try again       M   Choose a place";
        DrawText(title,(w-MeasureText(title,46))/2,h/2-57,46,pale);
        DrawText(prompt,(w-MeasureText(prompt,20))/2,h/2+13,20,pale);
    }
}


void testEncounter() {
    {
        auto test=std::make_unique<Encounter>();
        auto radius=[&](){return Encounter::radarRanges[test->radarZoom];};
        if(radius()!=55) throw std::runtime_error("Radar default range");
        test->zoomRadar(-2);
        if(radius()!=25) throw std::runtime_error("Radar near range");
        test->zoomRadar(10);
        if(radius()!=750) throw std::runtime_error("Radar far range");
        RadarPolygon polygon;
        polygon.points[polygon.count++]={-1,-1};
        polygon.points[polygon.count++]={1,-1};
        polygon.points[polygon.count++]={0,1};
        polygon.clip({-1,0},{1,0});
        if(polygon.count!=3 || polygon.points[0].z!=0 || polygon.points[1].z!=0)
            throw std::runtime_error("Radar shoreline clipping");
    }
    Vector3 from{1,1.4f,2},to{3,.1f,14};
    if(Vector3Distance(trajectory(from,to,.8f,0),from)>.001f ||
       Vector3Distance(trajectory(from,to,.8f,.81f),to)>.001f ||
       fabsf(trajectory(from,to,.8f,.4f).y-1.5348f)>.001f)
        throw std::runtime_error("Incorrect grenade trajectory");
    Encounter game(41);
    {
        game.setupBattleCheck();
        game.trackSnow({}, {},1,0);
        game.enemies[0].p.x+=1;
        game.enemies[1].p.x+=1; // A crawler must not produce boot prints.
        auto& marks=game.trackSnow({0,1.4f},{},1,0).marks;
        if(marks.size()!=4 || marks[0].zombie || marks[0].side==marks[1].side ||
           !marks[2].zombie || marks[2].side==marks[3].side)
            throw std::runtime_error("Incorrect tracks in snow");
        game.rebase({-500,0});
        game.trackSnow({-500,1.4f},{500,0},1,0);
        if(marks.size()!=4 || marks.front().remaining!=1)
            throw std::runtime_error("Rebasing disturbed tracks");
        game.trackSnow({-500,1.4f},{500,0},1,.125f);
        if(marks.front().remaining!=.5f) throw std::runtime_error("Partial snow burial");
        game.trackSnow({-500,1.4f},{500,0},1,.125f);
        if(!marks.empty()) throw std::runtime_error("Complete snow burial");
        game.trackSnow({-500,2.4f},{500,0},1,0);
        if(marks.empty()) throw std::runtime_error("Fresh trail missing");
        game.trackSnow({-500,2.4f},{500,0},0,0);
        if(!marks.empty()) throw std::runtime_error("Footprints after thaw");
        game.reset();
    }
    Walker w;
    MapStream map(World{});
    MapStream district(demo());
    auto reachable=[&](Point start,Point p) {
        if(!district.canEnter(p)) return false;
        std::vector<Point> connected{start};
        for(size_t i=0;i<connected.size();i++) {
            if(district.clearPath(connected[i],p)) return true;
            for(auto& pack:game.packs) if(pack.position &&
                std::none_of(connected.begin(),connected.end(),[&](Point q){return distance(*pack.position-q)<.01f;}) &&
                district.clearPath(connected[i],*pack.position)) connected.push_back(*pack.position);
        }
        return false;
    };
    constexpr int healingByLevel[]={10,10,30,30,50,50,70,70,90,120};
    constexpr int weaponsByLevel[]={2,3,4,5,5,6,6,7,8,8};
    for(int wave=1;wave<=Encounter::lastLevel;++wave) {
        game.level=wave;
        game.placePacks(district,district.active().spawn);
        int heals=0,crates=0,weapons=0;
        for(const auto& pack:game.packs) if(pack.position) {
            if(pack.firstLevel>wave || !district.canEnter(*pack.position) ||
               !reachable(district.active().spawn,*pack.position))
                throw std::runtime_error("Locked or unreachable drop");
            heals+=pack.healing;
            crates+=pack.isAmmo();
            weapons+=pack.weapon!=Weapon::None;
        }
        if(weapons!=weaponsByLevel[wave-1] || heals!=healingByLevel[wave-1] || crates!=(wave+1)/3)
            throw std::runtime_error("Incorrect level supplies");
    }
    game.reset();
    game.placePacks(map,{});
    if(game.collect(map,game.packs[0].position.value(),w))
        throw std::runtime_error("Consumed pack at full health");
    game.hp=20;
    if(game.collect(map,{},w)) throw std::runtime_error("Used distant pack");
    auto firstDrop=*game.packs[0].position;
    for(auto& a:game.packs) for(auto& b:game.packs)
        if(&a!=&b && a.position && b.position && distance(*a.position-*b.position)<7.99f)
            throw std::runtime_error("Supplies clustered in open terrain");
    game.rebase({2,3});
    if(distance(game.packs[0].position.value()-firstDrop-Point{2,3})>.001f)
        throw std::runtime_error("Health pack drift across map edge");
    // The preview includes the entire catalogue, independent of level.
    game.placePacks(map,{},true);
    for(auto& pack:game.packs) pack.position=*pack.position*2.f;
    for(auto& pack:game.packs) {
        if(!pack.position) throw std::runtime_error("Missing supply");
        Point p=*pack.position;
        game.hp=20;
        if(pack.isAmmo()) {
            if(game.collect(map,p,w)) throw std::runtime_error("Wasted crate at full ammo");
            game.rounds[int(Weapon::Pistol)]=0;
            game.rounds[int(Weapon::Launcher)]=3;
        }
        if(!game.collect(map,p,w) || game.hp!=20+pack.healing || pack.position ||
           (pack.weapon!=Weapon::None && (!game.owns(pack.weapon) || w.weapon()!=pack.weapon)) || game.collect(map,p,w))
            throw std::runtime_error("Incorrect single-use supply");
        if(pack.isAmmo()) {
            if(game.ammo(Weapon::Pistol)!=12 || game.ammo(Weapon::Launcher)!=4)
                throw std::runtime_error("Incorrect ammo replenishment");
            game.rounds=Encounter::ammoLimit;
        }
    }
    game.placePacks(map,{});
    Point first=game.packs[0].position.value();
    if(distance(first-firstDrop)<.01f) throw std::runtime_error("Repeated supply layout");
    game.hp=0;
    if(game.collect(map,first,w)) throw std::runtime_error("Pack revived defeated player");
    game.hp=99;
    if(!game.collect(map,first,w) || game.hp!=100) throw std::runtime_error("Healing cap");
    game.reset();
    w=Walker{};
    auto& e=game.enemies[0];
    auto setup=[&](Point p,bool crawler=false) {
        game.reset();
        w=Walker{};
        for(auto& other:game.enemies) other.respawn=60;
        e.hp=crawler?50:80;
        e.crawling=crawler;
        e.p=p;
        e.yaw=PI;
    };
    auto tick=[&](int count,Point player=Point{}) {
        for(int i=0;i<count;i++) {
            w.update({player.x,0,player.z},0,0,.025f,0,0);
            game.update(map,player,w,.025f);
        }
    };
    tick(1);
    if(game.owns(Weapon::BaseballBat) || game.owns(Weapon::Machete)) throw std::runtime_error("Inventory not reset");
    for(int i=0;i<game.waveSize();i++) {
        auto& z=game.enemies[i];
        float r=distance(z.p);
        if(!z.hp || r<16 || r>53 || !map.canEnter(z.p))
            throw std::runtime_error("Invalid zombie spawn");
        if(z.searchDelay<6 || (i && z.searchDelay<=game.enemies[i-1].searchDelay))
            throw std::runtime_error("Zombie departures were not staggered");
    }
    auto post=e.home;
    tick(360);
    if(distance(post-e.p)>11.1f || e.aggressive) throw std::runtime_error("Idle patrol relocated");
    game.rebase({-500,0});
    if(distance(e.home-post-Point{-500,0})>.001f || e.p.x>-440) throw std::runtime_error("Zombie did not cross map seam");
    for(bool crawling:{false,true}) {
        setup({0,crawling?1.02f:.86f},crawling);
        ZombieMotion last=ZombieMotion::Count;
        for(int hit=0;hit<4;hit++) {
            for(int t=0;t<80 && e.windup<=0;t++) tick(1);
            if(e.windup<=0 || e.attack==last || e.attack<ZombieMotion::Swipe ||
               e.attack>=ZombieMotion::Count || (e.attack>=ZombieMotion::Rake)!=crawling)
                throw std::runtime_error("Invalid zombie attack variation");
            last=e.attack;
            int before=game.hp;
            tick(18);
            if(game.hp!=before || e.attackTime>=zombieContact || e.attackBlend<.99f)
                throw std::runtime_error("Attack out of sync before contact");
            tick(1);
            if(game.hp!=before-(crawling?10:15) || e.attackTime<zombieContact)
                throw std::runtime_error("Attack contact frame missed");
            tick(12);
            if(e.attackTime<.75f || e.windup>0)
                throw std::runtime_error("Attack recovery skipped");
        }
    }
    setup({0,10});
    e.behaviour=Encounter::Behaviour::Guard;
    e.home=e.goal=e.p;
    tick(400);
    if(e.aggressive || distance(e.p-Point{0,10})>.01f || e.idleTime<9 || e.locomotion()!=ZombieMotion::Idle)
        throw std::runtime_error("Guard abandoned its post without seeing the player");
    tick(20,{0,3});
    if(!e.aggressive || e.p.z>=10 || e.locomotion()!=ZombieMotion::Run) throw std::runtime_error("Guard ignored nearby player");
    tick(260,{0,-30});
    if(e.aggressive || distance(e.p-e.home)>.5f) throw std::runtime_error("Guard failed to return");
    for(bool crawling:{false,true}) {
        setup({0,22},crawling);
        e.behaviour=Encounter::Behaviour::Guard;
        e.goal=e.home=e.p;
        e.searchDelay=2;
        tick(60);
        if(e.p.z!=22) throw std::runtime_error("Distant guard left early");
        tick(100);
        if(e.p.z>=22 || e.aggressive || e.running>0) throw std::runtime_error("Expected walking search");
        for(int n=0;n<2000 && game.hp==100;n++) tick(1);
        if(game.hp==100) throw std::runtime_error("Stationary survivor never reached");
    }
    setup({0,10});
    tick(40);
    if(!e.aggressive || e.p.z>=8) throw std::runtime_error("Zombie did not pursue");
    setup({0,.86f});
    tick(10);
    if(!e.windup || game.hp!=100) throw std::runtime_error("Missing wind-up");
    tick(12,{0,-2});
    if(game.hp!=100 || !game.drops.empty()) throw std::runtime_error("Dodged attack dealt damage");
    setup({0,.86f});
    tick(22);
    if(game.hp!=85 || !w.reacting() || game.drops.empty()) throw std::runtime_error("Zombie damage");
    tick(420);
    if(!game.dead()) throw std::runtime_error("Expected player defeat");
    tick(60);
    if(!w.fallen() || game.deathAge<1.35f) throw std::runtime_error("Missing player death animation");
    setup({0,.86f});
    w.attack(Strike::LeftPunch);
    tick(8);
    if(e.hp!=80 || !game.drops.empty()) throw std::runtime_error("Hit before contact");
    tick(18);
    if(e.hp!=48 || game.hp!=100) throw std::runtime_error("Repeated hit or missed interrupt");
    if(e.reaction!=ZombieMotion::Recoil) throw std::runtime_error("Missing punch recoil");
    w.attack(Strike::RightKick);
    tick(23);
    if(e.hp || game.kills!=1) throw std::runtime_error("High kick did not kill");
    if(!e.visible() || e.reaction!=ZombieMotion::Fall || game.blocked({},e.p))
        throw std::runtime_error("Missing fall or solid corpse");
    tick(60);
    if(!e.visible() || e.reactionTime<1.2f) throw std::runtime_error("Fall ended early");
    if(game.drops.empty() || game.drops.back().height>0) throw std::runtime_error("Blood failed to land");
    auto spot=game.drops.back().p;
    auto corpse=e.p;
    game.rebase({-500,0});
    if(fabsf(game.drops.back().p.x-spot.x+500)>.001f) throw std::runtime_error("Blood did not shift with map");
    if(fabsf(e.p.x-corpse.x+500)>.001f) throw std::runtime_error("Corpse did not shift with map");
    game.rebase({500,0});
    tick(470);
    if(!game.drops.empty()) throw std::runtime_error("Blood failed to expire");
    if(e.hp || game.kills!=1 || e.visible()) throw std::runtime_error("Defeated zombie rejoined wave");
    setup({0,1.04f},true);
    if(game.fight(w,map,{})<Strike::LeftStomp) throw std::runtime_error("Crawler not targeted");
    tick(22);
    if(e.hp || game.kills!=1 || e.reaction!=ZombieMotion::Collapse) throw std::runtime_error("Stomp failed");
    setup({0,.9f});
    w.attack(Strike::LeftKick);
    tick(10);
    e.p={0,4};
    tick(12);
    if(e.hp!=80) throw std::runtime_error("Missed kick dealt damage");
    for(auto item:{Weapon::BaseballBat,Weapon::Machete}) {
        bool bat=item==Weapon::BaseballBat;
        for(bool low:{false,true}) {
            setup({0,low?1.04f:1.45f},low);
            e.stun=2;
            w.equip(item);
            if(game.fight(w,map,{})!=(bat?Strike::BatSwing:Strike::MacheteSlash) ||
               w.targetsCrawler()!=low) throw std::runtime_error("Wrong weapon attack");
            w.equip(Weapon::None);
            tick(bat?17:11);
            int health=low?50:80;
            if(e.hp!=health || w.weapon()!=item) throw std::runtime_error("Early or interrupted swing");
            tick(1);
            int after=std::max(0,health-(bat?65:45));
            if(e.hp!=after || !w.atContact()) throw std::runtime_error("Incorrect weapon contact");
            tick(20);
            if(e.hp!=after || game.kills!=(after==0) || w.attacking())
                throw std::runtime_error("Weapon recovery or duplicate damage");
        }
        setup({0,.9f});
        w.equip(item);
        game.fight(w,map,{});
        e.p={0,4};
        tick(20);
        if(e.hp!=80) throw std::runtime_error("Weapon hit after target moved away");
    }
    for(int i=int(Weapon::Pistol);i<int(Weapon::Count);i++) {
        auto item=Weapon(i);
        setup({0,6});
        e.stun=3;
        auto& other=game.enemies[1];
        other=e;
        other.p=item==Weapon::Shotgun?Point{1,6}:Point{0,8};
        auto& outside=game.enemies[2];
        outside=e;
        outside.p={4,6};
        w.equip(item);
        if(game.fight(w,map,{},0)!=Strike::Fire) throw std::runtime_error("No ranged attack");
        tick(1);
        if(e.hp!=(item==Weapon::Minimi?56:80)) throw std::runtime_error("Incorrect trigger timing");
        tick(10);
        if(item==Weapon::Launcher) {
            if(e.hp!=80 || other.hp!=80) throw std::runtime_error("Early explosion");
            game.rebase({-500,0});
            tick(30,{-500,0});
            if(e.hp || other.hp || game.kills!=2) throw std::runtime_error("Blast missed after rebase");
            if(game.shots.size()!=1 || game.shots.front().age<game.shots.front().flight)
                throw std::runtime_error("Missing blast animation");
            tick(50,{-500,0});
            if(!game.shots.empty() || game.kills!=2) throw std::runtime_error("Lingering or repeated blast");
        } else if(item==Weapon::Shotgun) {
            if(e.hp!=10 || other.hp!=10) throw std::runtime_error("Shotgun spread or falloff");
        } else if(e.hp!=80-w.weaponAttack()->damage || other.hp!=80)
            throw std::runtime_error("Incorrect single-target shot");
        if(outside.hp!=80) throw std::runtime_error("Stray ranged hit");
        setup({0,40});
        e.stun=2;
        w.equip(item);
        game.fight(w,map,{},0);
        tick(50);
        if(e.hp!=80) throw std::runtime_error("Shot exceeded range");
    }
    // A missed centre ray must not fall back to a hit along the ground plane.
    setup({0,6});
    w.equip(Weapon::Pistol);
    MouseLook mouse;
    mouse.face({0,1});
    mouse.turn({0,-230});
    auto eyes=mouse.view({},0,w.stature());
    game.fight(w,map,{});
    for(int i=0;i<2;i++) {
        w.update({},0,0,.04f,0,0,{0,1},true);
        game.update(map,{},w,.04f,&eyes);
    }
    if(e.hp!=80 || game.shots.size()!=1 || game.shots.front().endHeight<10)
        throw std::runtime_error("First-person shot ignored pitch");
    // Hold the trigger for two cycles, then release it.
    setup({0,10});
    e.stun=3;
    w.equip(Weapon::Lewis);
    for(int i=0;i<12;i++) {
        if(!w.attacking()) game.fight(w,map,{},0);
        tick(1);
    }
    tick(12);
    if(e.hp!=16 || w.attacking()) throw std::runtime_error("Incorrect Lewis burst or recovery");
    setup({0,10});
    e.stun=3;
    w.equip(Weapon::Minimi);
    for(int i=0;i<12;i++) {
        if(!w.attacking()) game.fight(w,map,{},0);
        tick(1);
    }
    tick(12);
    if(e.hp!=8 || w.attacking()) throw std::runtime_error("Incorrect M249 burst or recovery");
    if(game.loaded(Weapon::Minimi)!=47 || game.ammo(Weapon::Minimi)!=100)
        throw std::runtime_error("M249 burst count");
    for(int i=int(Weapon::Pistol);i<int(Weapon::Count);++i) {
        setup({0,6});
        e.stun=3;
        w.equip(Weapon(i));
        game.loadouts[0].loaded[i]=1;
        game.rounds[i]=1;
        game.fight(w,map,{},0);
        tick(60);
        if(!game.empty(w.weapon()) || w.attacking()) throw std::runtime_error("Final shot failed");
        game.fight(w,map,{},0);
        if(w.attacking() || game.rounds[i]!=1) throw std::runtime_error("Fired empty gun");
        game.reload(w);
        game.updateReload(w,.2f);
        game.fight(w,map,{});
        if(!game.reloading() || w.attacking() || game.loaded(w.weapon())) throw std::runtime_error("Early load");
        for(int n=0;n<150;n++) game.updateReload(w,.025f);
        if(game.reloading() || game.loaded(w.weapon())!=1 || game.ammo(w.weapon()))
            throw std::runtime_error("Partial reload failed");
        game.reload(w);
        if(game.reloading()) throw std::runtime_error("Reloaded without reserves");
    }
    setup({0,6});
    w.equip(Weapon::Shotgun);
    game.loadouts[0].loaded[int(Weapon::Shotgun)]=1;
    game.reload(w);
    for(int n=0;n<30;n++) game.updateReload(w,.025f);
    if(game.loaded(w.weapon())!=2 || !game.reloading()) throw std::runtime_error("Shotgun insertion");
    w.equip(Weapon::Pistol);
    game.updateReload(w,.025f);
    if(game.reloading() || game.loaded(Weapon::Shotgun)!=2 || game.ammo(Weapon::Shotgun)!=9)
        throw std::runtime_error("Interrupted shotgun reload");
    setup({3,4},true);
    w.equip(Weapon::Pistol);
    game.fight(w,map,{},0);
    tick(4);
    if(e.hp!=5 || !w.targetsCrawler()) throw std::runtime_error("Missed aimed crawler");
    // Drive a complete run through the usual attack, pickup and level transitions.
    game.reset();
    w=Walker{};
    game.beginLevel(map,{});
    game.hp=65;
    int total=0;
    for(int level=1;level<=Encounter::lastLevel;level++) {
        if(game.level!=level || game.waveSize()!=level+4 || game.hp!=65 || game.levelKills ||
           game.kills!=total || game.preparation<=0 || game.won())
            throw std::runtime_error("Incorrect level transition");
        for(auto& pack:game.packs) if(pack.weapon!=Weapon::None) {
            bool available=pack.firstLevel<=level && !game.owns(pack.weapon);
            if(available!=pack.position.has_value()) throw std::runtime_error("Weapon progression");
            if(available && pack.firstLevel==level && pack.weapon!=Weapon::BaseballBat &&
               distance(*pack.position)>9.01f) throw std::runtime_error("New weapon too far away");
        }
        if(level==1) {
            auto bat=*game.packs[int(Encounter::Supply::Bat)].position;
            if(!game.collect(map,bat,w)) throw std::runtime_error("Bat pickup failed");
        }
        if(!game.owns(Weapon::BaseballBat) || w.weapon()!=Weapon::BaseballBat)
            throw std::runtime_error("Weapon lost across levels");
        tick(310);
        if(e.visible()) throw std::runtime_error("Early wave");
        tick(13);
        for(int i=0;i<Encounter::capacity;i++) {
            auto& z=game.enemies[i];
            if(z.hp!=(i<game.waveSize()?game.health(z.crawling):0))
                throw std::runtime_error("Wrong wave size or health");
            z.stun=100;
        }
        for(int i=0;i<game.waveSize();i++) {
            auto& z=game.enemies[i];
            z.p={0,1};
            z.yaw=PI;
            for(int swing=0;swing<3 && z.hp;swing++) {
                game.fight(w,map,{});
                tick(36);
            }
            if(z.hp || game.kills!=++total) throw std::runtime_error("Wave kill not counted");
        }
        tick(108);
    }
    if(!game.won() || game.kills!=95) throw std::runtime_error("Victory did not trigger");
    // An equipped team still receives supplies but never duplicate guns.
    game.inventory.fill(true);
    game.placePacks(map,{});
    for(const auto& pack:game.packs) {
        if(pack.weapon!=Weapon::None && pack.position) throw std::runtime_error("Duplicate weapon");
        if(pack.isAmmo() && !pack.position) throw std::runtime_error("Missing late ammo");
    }
    setup({0,6});
    game.level=10;
    e.hp=170;
    e.stun=3;
    w.equip(Weapon::Pistol);
    game.fight(w,map,{},0);
    tick(6);
    if(e.hp!=105) throw std::runtime_error("Final wave pistol bonus");
    game.reset();
    if(game.won() || game.level!=1 || game.owns(Weapon::BaseballBat)) throw std::runtime_error("Run reset failed");
    // Exercise the densest wave at the district spawn and next to a wall.
    for(Point start:{district.active().spawn,Point{6.4f,9}}) {
        game.reset();
        game.level=Encounter::lastLevel;
        game.beginLevel(district,start);
        for(auto& item:game.packs)
            if(item.position && (!district.canEnter(*item.position) || !reachable(start,*item.position)))
                throw std::runtime_error("Unreachable drop near buildings");
        for(int pass=0;pass<12;pass++)
            for(int i=0;i<game.waveSize();i++) if(!game.enemies[i].hp) game.spawn(game.enemies[i],district,start,i);
        for(auto& z:game.enemies)
            if(!z.hp || !reachable(start,z.p)) throw std::runtime_error("Unreachable wave");
    }
    setup({0,.86f});
    game.level=Encounter::lastLevel;
    tick(22);
    if(game.hp!=67 || game.pace()<=1 || game.health(false)!=170)
        throw std::runtime_error("Final level difficulty");
    World arena;
    Building wall;
    wall.lo={-2,.4f};
    wall.hi={2,.5f};
    wall.triangles.push_back({Point{-2,.4f},Point{2,.4f},Point{0,.5f}});
    arena.blocks.push_back(wall);
    map.reset(std::move(arena));
    setup({0,18});
    e.searchDelay=0;
    game.allies[1].present=true;
    game.allies[1].position={0,-5};
    for(int n=0;n<1600 && game.hp==100;n++) {
        Point before=e.p;
        tick(1,{0,45});
        if(!map.clearPath(before,e.p)) throw std::runtime_error("Zombie crossed wall");
    }
    if(game.hp==100 || distance(e.p-game.allies[1].position)>1.3f)
        throw std::runtime_error("Zombie did not approach closer stationary guest around wall");
    setup({0,.86f});
    w.attack(Strike::RightPunch);
    tick(35);
    if(e.aggressive || e.hp!=80 || game.hp!=100)
        throw std::runtime_error("Combat through wall");
    w.equip(Weapon::BaseballBat);
    game.fight(w,map,{});
    tick(36);
    if(e.hp!=80) throw std::runtime_error("Weapon hit through wall");
    for(int i=int(Weapon::Pistol);i<int(Weapon::Count);i++) {
        auto item=Weapon(i);
        setup({0,.86f});
        e.stun=2; // Keep the target behind the wall throughout the flight.
        w.equip(item);
        game.fight(w,map,{},0);
        tick(56);
        if(e.hp!=80) throw std::runtime_error(std::string(weaponNames[int(item)])+" hit through wall");
    }
    game.reset();
    if(game.hp!=100 || game.kills || e.hp) throw std::runtime_error("Invalid restart");
}
