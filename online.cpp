#include "online.h"
#include "navigation.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string_view>

using namespace std;

namespace {
void require(bool ok) {
    if(!ok) throw runtime_error("Invalid or incompatible multiplayer data.");
}
float gap(Point d) { return hypotf(d.x,d.z); }
}

// Version 3 adds per-seat magazines and reloads. Use little-endian IEEE floats and fixed-width integers. Never
// transmit C++ object representations, pointers, filenames or asset data.
struct Packet {
    string data;
    string_view input;
    bool reading=false;
    Packet()=default;
    explicit Packet(string_view bytes):input(bytes),reading(true) {}
    template<class T> void number(T& value) {
        if(reading) {
            require(input.size()>=sizeof(T));
            memcpy(&value,input.data(),sizeof(T));
            input.remove_prefix(sizeof(T));
        } else data.append(reinterpret_cast<const char*>(&value),sizeof(T));
    }
    template<class T> void value(T& v,double lo,double hi) {
        number(v);
        require(v>=lo && v<=hi);
    }
    void flag(bool& v) {
        uint8_t n=v;
        value(n,0,1);
        v=n!=0;
    }
    template<class T> void choice(T& v,int last) {
        uint8_t n=uint8_t(v);
        value(n,0,last);
        v=T(n);
    }
    void point(Point& v,float bound=512) {
        value(v.x,-bound,bound);
        value(v.z,-bound,bound);
    }
};

void Online::Avatar::transfer(Packet& p) {
    uint32_t version=0x4d570003;
    p.number(version);
    if(version!=0x4d570003) throw runtime_error("Co-op version mismatch. Use matching game versions.");
    p.value(round,1,1000000);
    p.point(position,limit);
    p.point(face,1);
    require(gap(face)>.98f && gap(face)<1.02f);
    p.choice(skin,int(Survivor::Count)-1);
    p.choice(weapon,int(Weapon::Count)-1);
    p.choice(move,int(Strike::Fire));
    p.value(attack,0,100000000);
    p.value(collect,0,100000000);
    p.value(reload,0,100000000);
    p.flag(low);
    p.flag(eyes);
    p.value(range,0,40);
    p.value(pitch,-1.5,1.5);
}

void Online::state(Packet& p,Encounter& game,GameClock& clock) {
    int minutes=clock.minuteOfDay();
    p.value(minutes,0,1439);
    if(p.reading) clock=GameClock(minutes);
    if(lobby) return; // No combat, supplies or wave state in a social room.
    p.value(game.hp,0,100);
    p.value(game.level,1,game.lastLevel);
    p.value(game.levelKills,0,game.waveSize());
    p.value(game.kills,0,1000);
    p.value(game.preparation,0,10);
    p.flag(game.victory);
    p.value(game.immunity,0,2);
    for(auto& item:game.inventory) p.flag(item);
    for(int i=int(Weapon::Pistol);i<int(Weapon::Count);++i)
        p.value(game.rounds[i],0,Encounter::ammoLimit[i]);
    for(auto& slot:game.loadouts) {
        for(int i=int(Weapon::Pistol);i<int(Weapon::Count);++i)
            p.value(slot.loaded[i],0,feeds[i].capacity);
        p.choice(slot.loading,int(Weapon::Count)-1);
        require(slot.loading==Weapon::None || slot.loading>=Weapon::Pistol);
        p.value(slot.elapsed,0,feeds[int(slot.loading)].seconds);
    }
    for(int i=0;i<zombieKindCount;i++) {
        auto old=game.roster[i];
        p.choice(game.roster[i],zombieKindCount-1);
        if(old!=game.roster[i])
            for(int j=i;j<game.capacity;j+=zombieKindCount) {
                game.rigs[j].reset();
                game.enemies[j].posed=false;
            }
    }
    for(auto& pack:game.packs) {
        bool present=pack.position.has_value();
        p.flag(present);
        if(!present) pack.position.reset();
        else {
            if(!pack.position) pack.position=Point{};
            p.point(*pack.position);
        }
    }
    for(auto& e:game.enemies) {
        p.point(e.p);
        p.value(e.hp,0,500);
        p.flag(e.crawling);
        p.flag(e.aggressive);
        p.value(e.yaw,-1000000,1000000);
        p.value(e.moving,0,1);
        p.value(e.running,0,1);
        p.value(e.phase,0,1000000);
        p.value(e.idleTime,0,1000000);
        p.value(e.windup,0,2);
        p.value(e.stun,0,120);
        p.value(e.respawn,-1000000,120);
        p.choice(e.attack,int(ZombieMotion::Count));
        p.value(e.attackTime,0,2);
        p.value(e.attackBlend,0,1);
        require(e.attackBlend==0 || e.attack!=ZombieMotion::Count);
        p.choice(e.source,int(ZombieMotion::Count)-1);
        p.choice(e.reaction,int(ZombieMotion::Count));
        p.value(e.reactionTime,-1,1000000);
        p.value(e.sourceTime,0,1000000);
        if(p.reading && !e.visible()) e.posed=false;
    }
    int count=int(game.shots.size());
    p.value(count,0,96);
    if(p.reading) game.shots.resize(count);
    for(auto& shot:game.shots) {
        p.choice(shot.item,int(Weapon::Count)-1);
        require(shot.item>=Weapon::Pistol);
        p.point(shot.start);
        p.point(shot.end);
        p.value(shot.age,0,4);
        p.value(shot.flight,.001,2);
        p.value(shot.height,-500,500);
        p.value(shot.endHeight,-500,500);
        p.flag(shot.wall);
        p.flag(shot.pellet);
    }
}

void Online::connect(const string& address,const string& invite,bool createLobby) {
    lobby=createLobby && invite.empty();
    relay=make_unique<Relay>(address,invite);
}
void Online::visitPlaza(const string& address,double lat,double lon) {
    plaza=lobby=true;
    geographic=true;
    latitude=lat;
    longitude=lon;
    Packet centre;
    int32_t north=int32_t(lround(lat*1e6)),east=int32_t(lround(lon*1e6));
    centre.number(north);
    centre.number(east);
    relay=make_unique<Relay>(address,move(centre.data),Relay::Access::Plaza);
}

// Keep chatting in the plaza while a separate private room gathers players.
void Online::propose(const string& address,bool voiceOnly) {
    if(!plaza || !running || proposed) return;
    steamParty=voiceOnly;
    proposalError.clear();
    proposed=make_unique<Relay>(address,"",Relay::Access::PlazaGame);
}

void Online::cancelProposal() {
    steamParty=false;
    if(partyActive) relay->audio({}); // discard buffered plaza speech
    partyActive=false;
    proposed.reset();
    proposalCode.clear();
    waiting=0;
}

void Online::enterProposal(const string& address,int id) {
    if(!plaza || !running) return;
    Online next;
    next.plazaGame=true;
    if(id<0) {
        if(!advertised() || steamParty) return;
        next.relay=move(proposed);
    } else {
        if(proposed || offer(id).empty()) return;
        next.steamParty=steamOffer(id);
        next.relay=make_unique<Relay>(address,offer(id),Relay::Access::PlazaGame);
    }
    *this=move(next);
}
void Online::leave(Encounter& game) {
    *this=Online{};
    game.allies={};
    game.team=game.guest=false;
}
array<float,4> Online::distances(Point player) const {
    array<float,4> result{};
    if(partyActive) return result;
    for(int i=0;i<4;i++) {
        const auto& p=peers[i];
        if(p.muted) result[i]=INFINITY;
        else if(plazaGame) result[i]=0;
        else result[i]=p.ready && p.avatar.round==round?gap(p.avatar.position-player):INFINITY;
    }
    return result;
}
int Online::count() const {
    int n=connected()?1:0;
    for(auto& peer:peers) if(peer.connected) ++n;
    return n;
}
int Online::readyCount() const {
    int n=ready?1:0;
    for(auto& peer:peers) if(peer.ready && peer.avatar.round==round) ++n;
    return n;
}

void Online::decode(const string& frame,Encounter& game,GameClock& clock) {
    Packet envelope(frame);
    bool seen[4]{};
    while(!envelope.input.empty()) {
        uint8_t id;
        uint32_t serial;
        uint16_t size;
        envelope.value(id,0,3);
        require(id!=seat && !seen[id]);
        seen[id]=true;
        envelope.number(serial);
        envelope.number(size);
        require(size<=envelope.input.size());
        Packet p(envelope.input.substr(0,size));
        envelope.input.remove_prefix(size);
        auto& peer=peers[id];
        if(!peer.connected || peer.serial!=serial) {
            peer={};
            game.allies[id]={};
            if(host()) {
                game.loadouts[id].loading=Weapon::None;
                game.loadouts[id].elapsed=0;
            }
            peer.connected=true;
            peer.serial=serial;
        }
        if(plaza) {
            if(!size) continue;
            // Visitors may supply only their own avatar and an optional
            // same-server game code. No seat controls the map or game state.
            try {
                Avatar avatar;
                avatar.transfer(p);
                // Voice-only offers carry no game identifier, URL or launch instruction.
                peer.voiceOnly=p.input.size()==11 && p.input.back()=='+';
                if(peer.voiceOnly) p.input.remove_suffix(1);
                require(avatar.round==1 && (p.input.empty() || p.input.size()==10));
                require(p.input.find_first_not_of("ABCDEFGHJKLMNPQRSTUVWXYZ23456789")==string_view::npos);
                peer.avatar=avatar;
                peer.offer=string(p.input);
                peer.ready=true;
            } catch(const runtime_error&) {
                peer.ready=false;
                peer.voiceOnly=false;
                peer.offer.clear();
                game.allies[id]={};
            }
            continue;
        }
        if(!size) continue;
        peer.avatar.transfer(p);
        peer.ready=true;
        if(id==0) {
            bool geo=false;
            double lat=0,lon=0;
            p.flag(geo);
            p.value(lat,-89.9,89.9);
            p.value(lon,-180,180);
            // Existing co-op packets use 0 (waiting) and 1 (playing).
            uint8_t phase=0;
            p.value(phase,0,2);
            require(!offered || (geo==geographic && lat==latitude && lon==longitude));
            require(!offered || round!=peer.avatar.round || lobby==(phase==2));
            lobby=phase==2;
            geographic=geo;
            latitude=lat;
            longitude=lon;
            offered=true;
            if(round!=peer.avatar.round) {
                round=peer.avatar.round;
                ready=running=false;
            }
            if(!ready) continue;
            running=phase!=0;
            state(p,game,clock);
        }
        require(p.input.empty());
    }
    for(int i=0;i<4;i++) if(!seen[i] && peers[i].connected) {
        peers[i]={};
        game.allies[i]={};
    }
}

void Online::poll(Encounter& game,GameClock& clock) {
    string frame,error;
    if(relay->poll(seat,code,frame,error)) decode(frame,game,clock);
    if(!error.empty()) throw runtime_error(error);
    if(proposed) {
        int slot=-1;
        if(proposed->poll(slot,proposalCode,frame,error)) {
            // Waiting clients send empty snapshots until the host arrives.
            Packet pending(frame);
            waiting=0;
            while(!pending.input.empty()) {
                uint8_t id;
                uint32_t serial;
                uint16_t size;
                pending.value(id,1,3);
                pending.number(serial);
                pending.number(size);
                require(size<=pending.input.size());
                pending.input.remove_prefix(size);
                ++waiting;
            }
            // Stay on the party channel if the last guest leaves. Never send
            // an ongoing party conversation back into the public plaza.
            if(waiting) partyActive=true;
        }
        if(!error.empty()) {
            cancelProposal();
            proposalError=error;
        }
    }
}

void Online::begin(const MapStream& map,Point& player,Encounter& game) {
    if(lobby) {
        game.reset();
        if(host() || plaza) running=true;
    }
    ready=true;
    game.team=true;
    game.guest=!host();
    game.localSeat=seat;
    local={};
    local.round=round;
    pendingPickup=Weapon::None;
    if(host()) {
        geographic=map.active().geographic;
        latitude=map.active().latitude;
        longitude=map.active().longitude;
    } else {
        auto anchor=plaza?map.active().spawn:peers[0].avatar.position;
        if(map.canEnter(anchor)) player=anchor;
        for(int i=0;i<12;i++) {
            float angle=seat*PI/2+i*PI/6;
            Point candidate=anchor+Point{cosf(angle),sinf(angle)}*1.6f;
            if(map.canEnter(candidate) && map.clearPath(anchor,candidate)) { player=candidate; break; }
        }
    }
    for(auto& peer:peers) {
        peer.seenAttack=peer.avatar.round==round?peer.avatar.attack:0;
        peer.seenCollect=peer.avatar.round==round?peer.avatar.collect:0;
        peer.seenReload=peer.avatar.round==round?peer.avatar.reload:0;
    }
}

void Online::attack(const Walker& walker,float range) {
    ++local.attack;
    local.move=walker.currentStrike();
    local.low=walker.targetsCrawler();
    local.range=clamp(range,0.f,40.f);
}

void Online::collect(const Encounter& game,const MapStream& map,Point position) {
    int index=game.nearbyPack(map,position);
    if(index<0) return;
    ++local.collect;
    pendingPickup=game.packs[index].weapon;
    pickupTime=2;
}

void Online::animate(Encounter& game,const MapStream& map,Walker& self,float dt) {
    if(!host()) {
        if(pendingPickup!=Weapon::None) {
            pickupTime-=dt;
            if(game.owns(pendingPickup) && !self.attacking()) {
                self.equip(pendingPickup);
                pendingPickup=Weapon::None;
            } else if(pickupTime<=0) pendingPickup=Weapon::None;
        }
        if(game.dead()) {
            self.takeHit({0,1},false,true);
            game.deathAge+=dt;
        }
        for(auto& shot:game.shots) shot.age+=dt;
    }
    for(int i=0;i<4;i++) {
        auto& peer=peers[i];
        auto& a=peer.avatar;
        if(!peer.ready || a.round!=round) continue;
        auto& ally=game.allies[i];
        auto& w=ally.walker;
        if(!ally.present) {
            ally.present=true;
            ally.position=a.position;
        }
        auto delta=(a.position-ally.position)*(1-expf(-25*dt));
        ally.position=ally.position+delta;
        Point pos=ally.position;
        auto custom=relay->character(i,peer.serial);
        if(custom && a.skin==Survivor::Flux) w.select(custom);
        else w.select(a.skin);
        if(lobby) {
            w.update({pos.x,map.height(pos),pos.z},delta.x,delta.z,dt,0,0,a.face);
            continue;
        }
        if(game.owns(a.weapon)) w.equip(a.weapon);
        if(game.dead()) w.takeHit({0,1},false,true);
        if(peer.seenCollect!=a.collect) {
            peer.seenCollect=a.collect;
            if(host()) game.collect(map,a.position,w);
        }
        if(peer.seenAttack!=a.attack && !w.attacking()) {
            peer.seenAttack=a.attack;
            auto& slot=game.loadouts[i];
            if(!w.ranged() || (slot.loaded[int(w.weapon())] && slot.loading==Weapon::None)) {
                w.aim(a.face);
                if(w.weaponAttack()) w.fightEnemy(a.face,a.low);
                else w.attack(a.move);
            }
        }
        if(host() && peer.seenReload!=a.reload) {
            peer.seenReload=a.reload;
            game.requestReload(w,i);
        }
        game.advanceReload(w,i,dt);
        w.update({pos.x,map.height(pos),pos.z},delta.x,delta.z,dt,0,0,a.face);
        if(!host() || !w.atContact() || game.dead() || game.won()) continue;
        if(w.ranged()) {
            float saved=game.aimDistance;
            game.aimDistance=a.range>0?a.range:w.weaponAttack()->reach;
            MouseLook mouse;
            mouse.face(a.face);
            mouse.pitch=a.pitch;
            auto view=mouse.view(pos,map.height(pos),w.stature());
            game.fire(map,pos,w,a.eyes?&view:nullptr,i);
            game.aimDistance=saved;
        } else if(game.preparation<=0) {
            int saved=game.preferred;
            game.preferred=-1;
            game.melee(map,pos,w);
            game.preferred=saved;
        }
    }
}

void Online::publish(Encounter& game,GameClock& clock,const Walker& walker,Point player,const MouseLook& mouse,bool eyes) {
    local.position=player;
    local.face=walker.facing();
    local.skin=walker.survivor();
    local.weapon=walker.weapon();
    local.eyes=eyes;
    local.pitch=mouse.pitch;
    Packet packet;
    local.transfer(packet);
    if(host()) {
        packet.flag(geographic);
        packet.number(latitude);
        packet.number(longitude);
        uint8_t phase=lobby?2:running?1:0;
        packet.number(phase);
        state(packet,game,clock);
    }
    if(plaza) {
        packet.data+=proposalCode;
        if(steamParty && advertised()) packet.data+='+';
    }
    relay->publish(move(packet.data),walker.characterFile());
}

void Online::labels(const MapStream& map,const Encounter& game,Camera camera,Point player) const {
    for(int i=0;i<4;i++) {
        auto& ally=game.allies[i];
        if(!ally.present || !map.clearPath(player,ally.position)) continue;
        auto pos=ally.position;
        Vector3 top{pos.x,map.height(pos)+2.25f,pos.z};
        if(camera.projection==CAMERA_PERSPECTIVE &&
           (top.x-camera.position.x)*(camera.target.x-camera.position.x)+
           (top.z-camera.position.z)*(camera.target.z-camera.position.z)<=0) continue;
        auto at=GetWorldToScreen(top,camera);
        if(!(at.x>=0 && at.y>=0 && at.x<GetScreenWidth() && at.y<GetScreenHeight())) continue;
        auto name=TextFormat("P%d  %s",i+1,ally.walker.name());
        int width=MeasureText(name,16);
        DrawRectangle(int(at.x)-width/2-6,int(at.y)-4,width+12,24,{17,30,37,225});
        DrawText(name,int(at.x)-width/2,int(at.y),16,SKYBLUE);
    }
}

// Integration check using the same transport, poses and encounter logic as play.
void testOnline(const char* sample) {
    constexpr auto endpoint="http://127.0.0.1:8787";
    MapStream map(demo());
    Online host,guest;
    GameClock clock(642),remote;
    Encounter game(42),copy(5);
    Walker one,two;
    MouseLook mouse;
    Point a{-2,0},b{};
    auto until=[](const char* what,auto step) {
        for(int i=0;i<500;i++) {
            if(step()) { cout<<what<<" passed"<<endl; return; }
            this_thread::sleep_for(chrono::milliseconds(10));
        }
        throw runtime_error(string("Timeout: ")+what);
    };
    host.connect(endpoint,"");
    until("Host handshake",[&]{ host.poll(game,clock); return host.host(); });
    game.setupProjectilePreview();
    game.level=2;
    game.placePacks(map,a);
    game.packs[int(Encounter::Supply::Pistol)].position=Point{};
    host.begin(map,a,game);
    host.publish(game,clock,one,a,mouse,false);
    guest.connect(endpoint,host.code);
    until("Guest handshake",[&]{ guest.poll(copy,remote); return guest.offered; });
    guest.begin(map,b,copy);
    two.select(Survivor::Vex);
    b={};
    auto tick=[&] {
        host.poll(game,clock);
        guest.poll(copy,remote);
        one.update({a.x,0,a.z},0,0,.01f,0,0);
        two.update({b.x,0,b.z},0,0,.01f,0,0);
        host.animate(game,map,one,.01f);
        guest.animate(copy,map,two,.01f);
        if(host.running && !host.lobby) game.update(map,a,one,.01f);
        host.publish(game,clock,one,a,mouse,false);
        guest.publish(copy,remote,two,b,mouse,false);
    };
    until("Shared lobby",[&] {
        tick();
        return host.count()==2 && guest.count()==2 && game.allies[1].present &&
            game.allies[1].walker.survivor()==Survivor::Vex && remote.minuteOfDay()==642 &&
            copy.packs[int(Encounter::Supply::Pistol)].position.has_value();
    });
    require(host.voiceAvailable() && guest.voiceAvailable());
    const string pcm(1280,'x');
    guest.audio(pcm);
    until("Proximity audio delivery",[&] {
        tick();
        return host.audio({})[1]==pcm;
    });
    host.running=true;
    guest.collect(copy,map,b);
    until("Shared pickup",[&] {
        tick();
        return guest.running && copy.owns(Weapon::Pistol) && two.weapon()==Weapon::Pistol &&
               !copy.packs[int(Encounter::Supply::Pistol)].position;
    });
    two.fightEnemy({0,1},false);
    guest.attack(two,4);
    until("Guest shot with level bonus",[&] { tick(); return copy.enemies[0].hp==128; });
    require(copy.loaded(Weapon::Pistol)==11 && game.loaded(Weapon::Pistol)==12);
    guest.reload();
    until("Guest reload animation",[&]{ tick(); return copy.reloadProgress()>.1f; });
    until("Guest reload completed",[&]{ tick(); return !copy.reloading(); });
    require(copy.loaded(Weapon::Pistol)==12 && copy.ammo(Weapon::Pistol)==23 && game.ammo(Weapon::Pistol)==23);
    const int crate=int(Encounter::Supply::Ammo1);
    game.packs[crate].position=b;
    until("Ammo drop",[&]{ tick(); return copy.packs[crate].position && gap(*copy.packs[crate].position-b)<.01f; });
    guest.collect(copy,map,b);
    until("Shared ammo refill",[&] {
        tick();
        return copy.ammo(Weapon::Pistol)==24 && !copy.packs[crate].position && !game.packs[crate].position;
    });
    b={0,3.2f};
    until("Remote motion",[&] { tick(); return gap(game.allies[1].position-b)<.05f; });
    game.enemies[0].stun=0;
    until("Zombie targets guest",[&] { tick(); return copy.hp<100; });
    require(copy.hp==game.hp && game.hp==83 && game.enemies[0].hp==128);
    game.level=4;
    game.beginLevel(map,a);
    until("Shared level progression",[&] {
        tick();
        return copy.level==4 && copy.owns(Weapon::Pistol) &&
            !copy.packs[int(Encounter::Supply::Pistol)].position &&
            copy.packs[int(Encounter::Supply::Shotgun)].position &&
            !copy.packs[int(Encounter::Supply::Minimi)].position &&
            copy.packs[int(Encounter::Supply::Dressing)].position &&
            !copy.packs[int(Encounter::Supply::Ammo2)].position;
    });
    ++host.round;
    game.reset();
    game.beginLevel(map,a);
    one=Walker{};
    host.begin(map,a,game);
    until("New round",[&] { tick(); return !guest.ready && guest.round==host.round; });
    copy.reset();
    two=Walker{};
    guest.begin(map,b,copy);
    until("Round reset",[&] {
        tick();
        return host.readyCount()==2 && guest.running && copy.hp==100 && !copy.owns(Weapon::Pistol) &&
            copy.level==1 && copy.packs[int(Encounter::Supply::BBGun)].position &&
            !copy.packs[int(Encounter::Supply::Pistol)].position && !copy.packs[crate].position;
    });
    // Use the same invite and seats across mode changes.
    auto originalCode=host.code;
    host.lobby=true;
    ++host.round;
    host.begin(map,a,game);
    until("Social lobby offered",[&] { tick(); return !guest.ready && guest.lobby; });
    guest.begin(map,b,copy);
    until("Social lobby avatars",[&] {
        tick();
        return guest.running && host.readyCount()==2 && game.allies[1].present && copy.allies[0].present;
    });
    for(auto room:{&game,&copy}) {
        for(auto& enemy:room->enemies) require(!enemy.visible());
        for(auto& pack:room->packs) require(!pack.position);
        require(room->shots.empty() && room->preparation==0);
    }
    guest.audio(pcm);
    until("Social lobby voice",[&] { tick(); return host.audio({})[1]==pcm; });
    host.lobby=false;
    ++host.round;
    game.reset();
    game.beginLevel(map,a);
    host.begin(map,a,game);
    until("Survival offered",[&] { tick(); return !guest.ready && !guest.lobby; });
    copy.reset();
    guest.begin(map,b,copy);
    until("Survival on same invite",[&] {
        tick();
        return guest.running && host.readyCount()==2 && copy.preparation>0 && host.code==originalCode;
    });
    if(sample) {
        auto file=loadCharacter(sample);
        one.select(file);
        two.select(file);
        until("Custom characters in both directions",[&] {
            tick();
            auto first=copy.allies[0].walker.characterFile();
            auto second=game.allies[1].walker.characterFile();
            return first && second && characterBytes(first)==characterBytes(file) &&
                   characterBytes(second)==characterBytes(file);
        });
        one.select(Survivor::Flux);
        until("Restore default character",[&] {
            tick();
            return !copy.allies[0].walker.characterFile();
        });
        one.select(file);
        host.publish(game,clock,one,a,mouse,false);
    }
    guest.leave(copy);
    until("Guest departure",[&] { host.poll(game,clock); return host.count()==1; });
    guest.connect(endpoint,host.code);
    until("Rejoin",[&] { guest.poll(copy,remote); return guest.offered; });
    if(sample) {
        two=Walker{};
        guest.begin(map,b,copy);
        until("Late join receives character",[&] {
            tick();
            require(!game.allies[1].walker.characterFile());
            return copy.allies[0].walker.characterFile()!=nullptr && game.allies[1].present;
        });
    }
    host.leave(game);
    until("Room closure",[&] {
        try { guest.poll(copy,remote); }
        catch(const runtime_error& e) { return string(e.what()).find("Room closed")!=string::npos; }
        return false;
    });
    guest.leave(copy);
    host.visitPlaza(endpoint,28.488871,-16.316197);
    until("Plaza arrival",[&]{ host.poll(game,clock); return host.connected(); });
    host.begin(map,a,game);
    guest.visitPlaza(endpoint,28.488871,-16.316197);
    until("No-invite arrival",[&]{ guest.poll(copy,remote); return guest.connected(); });
    guest.begin(map,b,copy);
    until("Hostless plaza",[&] {
        tick();
        return !host.host() && !guest.host() && host.running && guest.running &&
               game.allies[1].present && copy.allies[0].present;
    });
    guest.audio(pcm);
    until("Plaza voice",[&]{ tick(); return host.audio({})[1]==pcm; });
    guest.toggleMute(0);
    require(isinf(guest.distances(b)[0]));
    host.leave(game);
    until("First visitor left",[&]{ guest.poll(copy,remote); return guest.count()==1 && guest.running; });
    host.visitPlaza(endpoint,28.488871,-16.316197);
    until("Seat reuse",[&]{ host.poll(game,clock); return host.connected(); });
    host.begin(map,a,game);
    until("New visitor unmuted",[&]{ tick(); return guest.visitor(0) && !guest.muted(0); });
    auto sharedModels=[&] {
        tick();
        auto first=copy.allies[0].walker.characterFile();
        auto second=game.allies[1].walker.characterFile();
        return first && second && characterBytes(first)==characterBytes(one.characterFile()) &&
               characterBytes(second)==characterBytes(two.characterFile());
    };
    if(sample) {
        one.select(loadCharacter(sample));
        two.select(loadCharacter(sample));
        until("Public plaza character sharing",sharedModels);
    }
    host.propose(endpoint);
    until("Survival advertised",[&]{ tick(); return !guest.offer(0).empty(); });
    require(!guest.steamOffer(0));
    require(guest.plaza && guest.running);
    guest.enterProposal(endpoint,0);
    until("Opt-in guest waiting",[&] {
        host.poll(game,clock);
        guest.poll(copy,remote);
        return host.waiting==1 && guest.connected() && !guest.offered && host.running;
    });
    guest.audio(pcm);
    until("Party voice before launch",[&] {
        host.poll(game,clock);
        return host.partyVoice() && host.audio({})[1]==pcm;
    });
    host.enterProposal(endpoint,-1);
    until("Plaza game host",[&]{ host.poll(game,clock); return host.host(); });
    game.reset();
    game.beginLevel(map,a);
    host.begin(map,a,game);
    host.publish(game,clock,one,a,mouse,false);
    until("Plaza game map",[&]{ guest.poll(copy,remote); return guest.offered; });
    copy.reset();
    guest.begin(map,b,copy);
    host.running=true;
    until("Plaza game started",[&] {
        tick();
        return guest.running && !guest.lobby && guest.plazaGame && host.readyCount()==2 && copy.preparation>0;
    });
    if(sample) until("Library party character sharing",sharedModels);
    b={100,100};
    until("Party separated",[&]{ tick(); return gap(host.peers[1].avatar.position-b)<1; });
    host.audio(pcm);
    until("Party voice across district",[&] {
        tick();
        return guest.distances(b)[0]==0 && guest.audio({})[0]==pcm;
    });
    guest.leave(copy);
    host.leave(game);
    host.visitPlaza(endpoint,28.488871,-16.316197);
    until("Voice host arrival",[&]{ host.poll(game,clock); return host.connected(); });
    host.begin(map,a,game);
    guest.visitPlaza(endpoint,28.488871,-16.316197);
    until("Voice guest arrival",[&]{ guest.poll(copy,remote); return guest.connected(); });
    guest.begin(map,b,copy);
    host.propose(endpoint,true);
    until("Voice party advertised",[&]{ tick(); return guest.steamOffer(0) && !guest.offer(0).empty(); });
    guest.enterProposal(endpoint,0);
    auto pollVoice=[&]{ host.poll(game,clock); guest.poll(copy,remote); };
    until("Voice party connected",[&] {
        pollVoice();
        return host.waiting==1 && host.partyVoice() && guest.steamParty && guest.connected() &&
               guest.voiceAvailable() && host.voiceAvailable();
    });
    host.enterProposal(endpoint,-1);
    require(host.plaza && host.steamParty && !guest.running);
    guest.audio(pcm);
    until("Background guest speech",[&]{ pollVoice(); return host.audio({})[1]==pcm; });
    host.audio(pcm);
    until("Background host speech",[&]{ pollVoice(); return guest.audio({})[0]==pcm; });
    guest.leave(copy);
    host.cancelProposal();
    require(!host.partyVoice() && !host.steamParty);
    host.leave(game);
}
