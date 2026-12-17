#include "encounter.h"
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
float distance(Point d) { return hypotf(d.x,d.z); }
Point forward(float yaw) { return {sinf(yaw),cosf(yaw)}; }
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
    for(auto& pack:packs) pack.position.reset();
    enemies={};
    preferred=-1;
    hp=100;
    kills=levelKills=0;
    level=1;
    preparation=clearTime=0;
    victory=false;
    inventory={true,false,false};
    immunity=0;
    deathAge=0;
    drops.clear();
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
    for(auto& d:drops) d.p=d.p+delta;
    if(dead()) playerPool=playerPool+delta;
    for(auto& pack:packs) if(pack.position) pack.position=*pack.position+delta;
    for(auto& e:enemies) if(e.visible()) e.p=e.p+delta;
}

void Encounter::beginLevel(const MapStream& map,Point player) {
    enemies={};
    preferred=-1;
    levelKills=0;
    clearTime=0;
    preparation=8;
    placePacks(map,player);
}

void Encounter::placePacks(const MapStream& map,Point player,bool preview) {
    for(auto& pack:packs) pack.position.reset();
    // Reserve space for weapons first on narrow streets.
    for(int slot=0;slot<int(packs.size());slot++) {
        int i=(slot+int(Supply::Bat))%int(packs.size());
        auto& pos=packs[i].position;
        if(preview) {
            pos=player+Point{(i-3)*.78f,.95f};
            continue;
        }
        // Search in different directions without changing the enemy RNG.
        for(int attempt=0;attempt<60;attempt++) {
            float angle=i*2*PI/packs.size()+attempt*2.4f;
            float radius=attempt<30?(packs[i].healing?3.f+i*.75f:2.35f):1.6f+(attempt%6)*.55f;
            Point p=player+forward(angle)*radius;
            if(!map.canEnter(p) || !map.clearPath(player,p)) continue;
            bool free=true;
            for(auto& other:packs)
                if(other.position && distance(*other.position-p)<(attempt<45?1.75f:.8f)) free=false;
            if(free) { pos=p; break; }
        }
    }
}

int Encounter::nearbyPack(const MapStream& map,Point player) const {
    int best=-1,full=-1;
    float reach=1.5f,fullReach=reach;
    for(int i=0;i<int(packs.size());i++) {
        auto p=packs[i].position;
        if(!p) continue;
        float d=distance(*p-player);
        if(d<=reach && map.clearPath(player,*p)) {
            // A health pack that cannot be used must not hide a nearby weapon.
            if(hp==100 && packs[i].healing) {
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
    if(item!=Weapon::None) {
        if(walker.attacking()) return false;
        inventory[int(item)]=true;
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

bool Encounter::spawn(Enemy& e,const MapStream& map,Point player) {
    for(int attempt=0;attempt<24;attempt++) {
        // Shorten the search radius in alleys and small enclosed courtyards.
        float range=attempt<16?random(8,14):attempt<22?random(3.5f,8):random(2,3.5f);
        Point p=player+forward(random(-PI,PI))*range;
        if(!map.canEnter(p) || !map.clearPath(player,p)) continue;
        bool clear=true;
        for(auto& other:enemies) if(other.hp>0 && distance(other.p-p)<1.5f) clear=false;
        if(!clear) continue;
        int remaining=e.hp;
        bool low=remaining?e.crawling:random(0,1)<.22f;
        e={};
        e.p=p;
        e.crawling=low;
        e.hp=remaining?remaining:health(low);
        e.clock=random(0,2);
        e.yaw=random(-PI,PI);
        e.wander=random(1,4);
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

Strike Encounter::fight(Walker& walker,const MapStream& map,Point player,int hovered) {
    if(walker.attacking()) return walker.currentStrike();
    preferred=hovered;
    if(auto e=target(map,player,walker.facing(),-1,walker.weaponAttack())) {
        Point aim=e->p-player;
        if(e->crawling) aim=aim+forward(e->yaw)*.49f;
        return walker.fightEnemy(aim,e->crawling);
    }
    return walker.fight(map,player);
}

void Encounter::pursue(Walker& walker,Enemy& e,int index,const MapStream& map,Point player,float dt) {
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
    if(e.sight<=0) {
        e.sight=.19f;
        if(gap<(e.aggressive?25.f:14.f) && map.clearPath(e.p,player)) e.memory=2.4f;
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
    } else if((e.wander-=dt)<=0) {
        e.wander=random(1.5f,5);
        e.yaw+=random(-2,2);
    }
    e.attackBlend=std::max(0.f,e.attackBlend-7*dt);
    constexpr float speeds[]={2.45f,3.4f,2.15f,3.75f,2.6f};
    float speed=e.crawling?(e.aggressive?1.45f:.38f):(e.aggressive?speeds[index%5]:.74f);
    speed*=pace();
    // Steer around a blocked step without moving the player's streaming origin.
    float sign=index%2?1.f:-1.f;
    for(float steer:{0.f,.72f,-.72f,1.48f,-1.48f}) {
        float angle=e.yaw+sign*steer;
        Point next=e.p+forward(angle)*(speed*dt);
        if(distance(player-next)<stop && distance(player-next)<gap) continue;
        if(!map.canEnter(next)) continue;
        bool crowded=false;
        for(auto& other:enemies) if(&other!=&e && other.hp>0 &&
            distance(next-other.p)<.67f && distance(next-other.p)<distance(e.p-other.p)) {
            crowded=true;
            break;
        }
        if(crowded) continue;
        e.p=next;
        e.yaw=angle;
        e.clock+=dt*pace();
        return;
    }
    if(!e.aggressive) e.wander=0;
}

void Encounter::update(const MapStream& map,Point player,Walker& walker,float dt) {
    advanceBlood(map,dt);
    immunity=std::max(0.f,immunity-dt);
    if(dead()) {
        deathAge+=dt;
        return;
    }
    if(victory) return;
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
    if(walker.atContact()) {
        auto move=walker.currentStrike();
        auto weapon=walker.weaponAttack();
        if(auto e=target(map,player,walker.facing(),walker.targetsCrawler(),weapon)) {
            int damage=weapon?weapon->damage:(move==Strike::LeftPunch || move==Strike::RightPunch?32:50);
            e->hp=std::max(0,e->hp-damage);
            Point wound=e->crawling?e->p+forward(e->yaw)*.46f:e->p;
            bleed(wound,wound-player,e->crawling?.37f:weapon?1.23f:1.52f,!e->hp);
            e->stun=move==Strike::BatSwing?.55f:.31f;
            e->source=e->attackBlend>.5f?e->attack:
                e->crawling?ZombieMotion::Crawl:e->aggressive?ZombieMotion::Run:ZombieMotion::Walk;
            e->sourceTime=e->attackBlend>.5f?e->attackTime:e->clock;
            e->reactionTime=0;
            e->attackBlend=0;
            e->windup=0;
            if(e->hp>0)
                e->reaction=e->crawling?ZombieMotion::Flinch:
                    (move==Strike::BatSwing || move==Strike::RightPunch || move==Strike::RightKick)?
                        ZombieMotion::Stagger:ZombieMotion::Recoil;
            else
                e->reaction=e->crawling?ZombieMotion::Collapse:
                    (move==Strike::BatSwing || move==Strike::LeftKick || move==Strike::RightKick)?
                        ZombieMotion::Fall:ZombieMotion::Buckle;
            e->memory=2.4f;
            if(e->hp==0) {
                ++kills;
                ++levelKills;
                e->defeated=true;
                e->respawn=random(7,13);
            }
        }
    }
    for(int i=0;i<waveSize();i++) {
        auto& e=enemies[i];
        if(e.reaction!=ZombieMotion::Count) {
            e.reactionTime+=dt;
            if(e.hp>0 && e.reactionTime>=.5f) e.reaction=ZombieMotion::Count;
        }
        if(e.hp==0) {
            if(e.defeated && !e.visible()) continue;
            if((e.respawn-=dt)<=0) {
                e.reaction=ZombieMotion::Count;
                if(!e.defeated) spawn(e,map,player);
            }
            continue;
        }
        // Rejoin the wave after losing the player behind buildings or across a tile seam.
        e.lost=e.aggressive?0:e.lost+dt;
        if(e.lost>8 || distance(e.p-player)>45) {
            if((e.respawn-=dt)<=0 && spawn(e,map,player)) continue;
        }
        pursue(walker,e,i,map,player,dt);
    }
}

void Encounter::prepare() {
    for(int i=0;i<capacity;i++) {
        auto& e=enemies[i];
        if(!e.visible()) continue;
        if(!rigs[i]) {
            rigs[i]=std::make_unique<Zombie>();
            rigs[i]->load(ZombieKind(i%5),{});
        }
        if(e.reaction!=ZombieMotion::Count) {
            // Hold the last death pose without uploading identical meshes each frame.
            if(e.hp>0 || e.reactionTime<1.3f) {
                bool returning=e.hp>0 && e.reactionTime>.35f;
                auto source=returning?(e.crawling?ZombieMotion::Crawl:ZombieMotion::Run):e.source;
                rigs[i]->react(source,returning?e.clock:e.sourceTime,e.reaction,e.reactionTime);
            }
            continue;
        }
        auto travel=e.crawling?ZombieMotion::Crawl:e.aggressive?ZombieMotion::Run:ZombieMotion::Walk;
        // Chain attacks from the previous resting pose without snapping the feet.
        if(e.windup>0 && e.previous!=ZombieMotion::Count && e.attackTime<.12f)
            rigs[i]->poseAttack(e.previous,0,e.attack,e.attackTime,e.attackTime/.12f);
        else if(e.attackBlend>0)
            rigs[i]->poseAttack(travel,e.clock,e.attack,e.attackTime,e.attackBlend);
        else rigs[i]->pose(travel,e.clock);
    }
}

Encounter::Placement Encounter::placement(const MapStream& map,const Enemy& e) const {
    // Lower the resting body below the surface just before slot reuse.
    float sink=e.hp>0?0.f:.75f*std::clamp(1-e.respawn,0.f,1.f);
    return {{e.p.x,map.height(e.p)-sink,e.p.z},0};
}

int Encounter::hover(const MapStream& map,Ray ray) const {
    int selected=-1;
    float nearest=1e9f;
    for(int i=0;i<capacity;i++) {
        auto& e=enemies[i];
        if(!e.hp || !rigs[i]) continue;
        auto pose=placement(map,e);
        auto hit=rigs[i]->pick(ray,pose.position,e.yaw,pose.tilt);
        if(hit.hit && hit.distance<nearest) {
            nearest=hit.distance;
            selected=i;
        }
    }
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
    case Supply::Bat: case Supply::Machete:
        Walker::drawPickup(type==Supply::Bat?Weapon::BaseballBat:Weapon::Machete,base);
        break;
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

void Encounter::bleed(Point origin,Point direction,float height,bool lethal) {
    auto sample=[&](float a,float b){ return std::uniform_real_distribution<float>(a,b)(effectsRng); };
    float heading=atan2f(direction.x,direction.z);
    for(int i=0;i<(lethal?26:16);i++) {
        Point v=forward(heading+sample(-1.38f,1.38f))*sample(.55f,2.8f);
        drops.push_back({origin,v,height+sample(-.09f,.09f),sample(-.65f,2.15f),sample(.012f,.037f)});
    }
}

void Encounter::advanceBlood(const MapStream& map,float dt) {
    for(auto& d:drops) {
        d.age+=dt;
        if(d.height<=0) continue;
        // Keep height relative to the terrain, including when the active tile changes.
        float base=map.height(d.p);
        d.p=d.p+d.velocity*dt;
        d.height+=base-map.height(d.p)+(d.vertical-4.905f*dt)*dt;
        d.vertical-=9.81f*dt;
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
    for(auto& d:drops) if(d.height>0 && distance(d.p-player)<radius+2) {
        Vector3 head=ground(d.p,d.height);
        Vector3 tail{head.x-.035f*d.velocity.x,head.y-.035f*d.vertical,head.z-.035f*d.velocity.z};
        DrawCylinderEx(head,tail,d.size,d.size*.22f,5,{188,8,16,255});
    }
}

void Encounter::draw(const MapStream& map,Point player,float radius) const {
    for(int i=0;i<int(packs.size());i++) {
        auto p=packs[i].position;
        if(p && distance(*p-player)<=radius+1)
            drawPack(Supply(i),{p->x,map.height(*p),p->z});
    }
    for(int i=0;i<capacity;i++) {
        auto& e=enemies[i];
        if(!e.visible() || !rigs[i] || distance(e.p-player)>radius+5) continue;
        auto pose=placement(map,e);
        Vector2 grade{};
        if(!e.hp) {
            float amount=std::min(1.f,e.reactionTime*2);
            grade.x=amount*(map.height(e.p+Point{.5f,0})-map.height(e.p-Point{.5f,0}));
            grade.y=amount*(map.height(e.p+Point{0,.5f})-map.height(e.p-Point{0,.5f}));
        }
        bool flash=e.reaction!=ZombieMotion::Count && e.reactionTime<.075f;
        rigs[i]->drawWorld(pose.position,e.yaw,pose.tilt,flash,grade);
    }
}

void Encounter::hud(const MapStream& map,Camera camera,Point player,bool fallen) const {
    constexpr Color dark{17,30,37,234},pale{242,246,230,255},red{247,91,68,255};
    int w=GetScreenWidth(),h=GetScreenHeight();
    if(immunity>.48f) DrawRectangle(0,0,w,h,Fade(red,(immunity-.48f)*.75f));
    for(auto& e:enemies) {
        if(!e.hp || (!e.aggressive && e.stun<=0) || distance(player-e.p)>15 ||
            !map.clearPath(player,e.p)) continue;
        auto screen=GetWorldToScreen({e.p.x,map.height(e.p)+(e.crawling?1.08f:2.28f),e.p.z},camera);
        int x=int(screen.x)-23,y=int(screen.y);
        DrawRectangle(x,y,46,7,dark);
        DrawRectangle(x+1,y+1,44*e.hp/health(e.crawling),5,red);
        if(e.windup>0) DrawRectangle(x,y+8,int(46*(1-e.windup/zombieContact)),4,GOLD);
    }
    if(!dead() && !victory) {
        constexpr Color mint{133,236,186,255};
        for(const auto& pack:packs) {
            if(!pack.position || distance(*pack.position-player)>15) continue;
            Point p=*pack.position;
            auto screen=GetWorldToScreen({p.x,map.height(p)+pack.height+.24f,p.z},camera);
            int x=int(screen.x),y=int(screen.y);
            if(pack.weapon!=Weapon::None) {
                const char* label=pack.weapon==Weapon::BaseballBat?"Bat":"Machete";
                int width=MeasureText(label,15);
                DrawRectangle(x-width/2-6,y-10,width+12,21,dark);
                DrawText(label,x-width/2,y-7,15,{255,203,100,255});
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
        const char* notice=preparation>0?
            TextFormat("Level %d    |    Collect supplies [F]    |    %ds",level,int(ceilf(preparation))):
            TextFormat("Level %d cleared",level);
        int width=MeasureText(notice,19);
        DrawRectangle((w-width)/2-15,163,width+30,40,dark);
        DrawText(notice,(w-width)/2,174,19,{255,203,100,255});
    }
    DrawText(TextFormat("HP  %d / 100",hp),32,h-97,17,pale);
    DrawText(TextFormat("Kills  %d",kills),183,h-97,17,pale);
    DrawRectangle(32,h-70,226,9,{63,81,87,255});
    DrawRectangle(32,h-70,226*hp/100,9,hp>30?Color{133,236,186,255}:red);
    if((dead() && fallen) || victory) {
        DrawRectangle(0,0,w,h,{13,15,24,176});
        const char* title=victory?"All levels cleared":"You fell";
        const char* prompt="R   Try again       M   Choose a place";
        DrawText(title,(w-MeasureText(title,46))/2,h/2-57,46,pale);
        DrawText(prompt,(w-MeasureText(prompt,20))/2,h/2+13,20,pale);
    }
}


void testEncounter() {
    Encounter game(41);
    Walker w;
    MapStream map(World{});
    MapStream district(demo());
    game.placePacks(district,district.active().spawn);
    for(auto& pack:game.packs) {
        if(!pack.position || !district.canEnter(*pack.position) ||
           !district.clearPath(district.active().spawn,*pack.position))
            throw std::runtime_error("Unreachable offline health pack");
    }
    game.placePacks(map,{});
    if(game.collect(map,game.packs[0].position.value(),w))
        throw std::runtime_error("Consumed pack at full health");
    game.hp=20;
    if(game.collect(map,{},w)) throw std::runtime_error("Used distant pack");
    game.rebase({2,3});
    if(distance(game.packs[0].position.value()-Point{2,6})>.001f)
        throw std::runtime_error("Health pack drift across map edge");
    for(auto& pack:game.packs) {
        if(!pack.position) throw std::runtime_error("Missing supply");
        Point p=*pack.position;
        game.hp=20;
        if(!game.collect(map,p,w) || game.hp!=20+pack.healing || pack.position ||
           (pack.weapon!=Weapon::None && (!game.owns(pack.weapon) || w.weapon()!=pack.weapon)) || game.collect(map,p,w))
            throw std::runtime_error("Incorrect single-use healing");
    }
    game.placePacks(map,{});
    Point first=game.packs[0].position.value();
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
        if(!z.hp || r<2 || r>14 || !map.canEnter(z.p))
            throw std::runtime_error("Invalid zombie spawn");
    }
    game.rebase({-500,0});
    if(e.p.x>-450) throw std::runtime_error("Zombie did not cross map seam");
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
        for(auto& pack:game.packs) if(!pack.position) throw std::runtime_error("Missing level drop");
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
    game.reset();
    if(game.won() || game.level!=1 || game.owns(Weapon::BaseballBat)) throw std::runtime_error("Run reset failed");
    // Exercise the densest wave at the district spawn and next to a wall.
    for(Point start:{district.active().spawn,Point{6.4f,9}}) {
        game.reset();
        game.level=Encounter::lastLevel;
        game.beginLevel(district,start);
        for(auto& item:game.packs)
            if(!item.position || !district.canEnter(*item.position) || !district.clearPath(start,*item.position))
                throw std::runtime_error("Unreachable drop near buildings");
        for(int pass=0;pass<12;pass++)
            for(auto& z:game.enemies) if(!z.hp) game.spawn(z,district,start);
        for(auto& z:game.enemies)
            if(!z.hp || !district.clearPath(z.p,start)) throw std::runtime_error("Unreachable wave");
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
    setup({0,.86f});
    w.attack(Strike::RightPunch);
    tick(35);
    if(e.aggressive || e.hp!=80 || game.hp!=100)
        throw std::runtime_error("Combat through wall");
    w.equip(Weapon::BaseballBat);
    game.fight(w,map,{});
    tick(36);
    if(e.hp!=80) throw std::runtime_error("Weapon hit through wall");
    game.reset();
    if(game.hp!=100 || game.kills || e.hp) throw std::runtime_error("Invalid restart");
}
