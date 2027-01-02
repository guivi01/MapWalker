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
// Plane snapshots have no equipped weapon. Keep v3 peers rendering a standard plane.
constexpr Weapon cessnaMarker=Weapon::Minimi;
constexpr float roomExtent=5000000.f;
void require(bool ok) {
    if(!ok) throw runtime_error("Invalid or incompatible multiplayer data.");
}
float gap(Point d) { return hypotf(d.x,d.z); }

// Mounted pilots never use the first-person flag. When set, the v3 pose
// float holds two 12-bit angles, with roll in the high bits. The whole
// fraction is exact in a float and remains within legacy bank limits.
constexpr int angleSteps=4096;
constexpr float angleUnit=2*PI/angleSteps;
constexpr int poseScale=angleSteps*angleSteps/2;
float encodePlanePose(float pitch,float roll) {
    auto index=[](float radians) {
        int steps=int(roundf(remainderf(radians,2*PI)/angleUnit));
        return (steps+angleSteps/2)%angleSteps;
    };
    return float(index(roll)*angleSteps+index(pitch)-poseScale)/poseScale;
}
void decodePlanePose(float pose,float& pitch,float& roll) {
    int packed=int(roundf(pose*poseScale))+poseScale;
    pitch=(packed%angleSteps-angleSteps/2)*angleUnit;
    roll=(packed/angleSteps-angleSteps/2)*angleUnit;
}
float followAngle(float current,float target,float amount) {
    return remainderf(current+remainderf(target-current,2*PI)*amount,2*PI);
}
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
    p.point(position,roomExtent);
    p.point(face,1);
    require(gap(face)>.98f && gap(face)<1.02f);
    p.choice(skin,int(Survivor::Count)-1);
    p.choice(weapon,int(Weapon::Count)-1);
    p.choice(move,int(Strike::Fire));
    // Social avatars cannot attack, collect or reload. Reuse those v3
    // fields only when travelling, keeping the voice prefix and offers intact.
    constexpr int travelTag=100000000;
    int first=mapNorth?mapNorth:attack,second=mapNorth?mapEast:collect,third=mapNorth?travelTag:reload;
    p.value(first,0,travelTag);
    p.value(second,0,travelTag);
    p.value(third,0,travelTag);
    if(p.reading) {
        bool travelling=third==travelTag;
        mapNorth=travelling?first:0;
        mapEast=travelling?second:0;
        attack=travelling?0:first;
        collect=travelling?0:second;
        reload=travelling?0:third;
    }
    p.flag(low);
    p.flag(eyes);
    p.value(range,0,40);
    p.value(pitch,-1.5,1.5);
}

void Online::state(Packet& p,Encounter& game,GameClock& clock) {
    int minutes=clock.minuteOfDay();
    p.value(minutes,0,1439);
    if(p.reading) clock=GameClock(minutes);
    if(flight.active()) {
        int oldSeed=flight.seed;
        p.value(flight.seed,1,9999999);
        if(p.reading && oldSeed!=flight.seed) {
            flight.trigger=0;
            flight.reload=0;
            flight.spawned=0;
        }
        if(flight.street()) {
            // Keep the host's sampled centreline in the round frame, including for late joins.
            // At most 4800 bytes of the relay's 8192-byte snapshot budget.
            uint16_t size=uint16_t(flight.road.path.size());
            p.value(size,6*RoadCircuit::stride,RoadCircuit::maxPoints);
            require(size%RoadCircuit::stride==0);
            if(p.reading) flight.road.path.resize(size);
            for(auto& point:flight.road.path) p.point(point,limit);
        }
        p.value(flight.base,-2000,20000);
        p.value(flight.time,flight.street()?-5:-3,10000000);
        p.value(flight.winner,-1,3);
        for(auto& pilot:flight.pilots) {
            p.value(pilot.score,0,flight.race()?flight.checkpoints():FlightGame::goal);
            p.value(pilot.health,1,3);
            p.value(pilot.livesLost,0,12);
            p.value(pilot.shield,0,3);
            p.value(pilot.flash,0,1);
            p.value(pilot.hit,-1,3);
            p.value(pilot.feedback,0,2);
            p.flag(pilot.down);
        }
        return;
    }
    if(lobby) return; // No combat, supplies or wave state in a social room.
    // Snapshots use the round's fixed origin. Neither a send nor a receive
    // may shift the other player's simulation when just one crosses a seam.
    auto worldPoint=[&](Point& localPoint) {
        Point wire{};
        if(!p.reading) wire=localPoint+sectionOffset;
        p.point(wire,roomExtent+1024.f);
        if(p.reading) localPoint=wire-sectionOffset;
    };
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
            worldPoint(*pack.position);
        }
    }
    for(auto& e:game.enemies) {
        worldPoint(e.p);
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
        worldPoint(shot.start);
        worldPoint(shot.end);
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
void Online::propose(const string& address,bool voiceOnly,AirMode mode) {
    if(!plaza || !running || proposed) return;
    steamParty=voiceOnly;
    proposedFlight=voiceOnly?AirMode::None:mode;
    proposalError.clear();
    proposed=make_unique<Relay>(address,"",Relay::Access::PlazaGame);
}

void Online::cancelProposal() {
    steamParty=false;
    proposedFlight=AirMode::None;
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
        next.flight.mode=proposedFlight;
        if(next.flight.street()) next.flight.road=move(flight.road);
        next.relay=move(proposed);
    } else {
        if(proposed || offer(id).empty()) return;
        next.steamParty=steamOffer(id);
        next.flight.mode=flightOffer(id);
        next.relay=make_unique<Relay>(address,offer(id),Relay::Access::PlazaGame);
    }
    next.lobby=next.flight.active();
    *this=move(next);
}
void Online::leave(Encounter& game) {
    *this=Online{};
    game.allies={};
    game.team=game.guest=false;
}
vector<Point> Online::combatTeammates() const {
    vector<Point> result;
    if(host() && ready && running && !lobby)
        for(auto& peer:peers) if(peer.ready && peer.avatar.round==round)
            result.push_back(peer.avatar.position-sectionOffset);
    return result;
}

// A late joiner starts in the host's current section, with the same grid
// scale as the original round. Lobby arrivals still use the shared spawn.
Online::Arrival Online::arrival() const {
    Point offset{};
    if(!host() && !lobby && offered) {
        auto centre=[](float value) { return floorf((value+limit)/(2*limit))*(2*limit); };
        auto p=peers[0].avatar.position;
        offset={centre(p.x),centre(p.z)};
    }
    double scale=cos(latitude*.017453292519943295);
    return {offset,latitude-offset.z/111320.,longitude+offset.x/(111320.*scale),scale};
}

void Online::travel(const World& destination,Encounter& game) {
    if(proposedFlight==AirMode::Street) flight.road.path.clear();
    require(canTravel());
    // Keep the room identity and host's advertised home unchanged. A map
    // chosen through Locations starts a fresh streaming grid at its centre.
    auto coordinate=[](double degrees){ return int(lround(degrees*100000)); };
    bool home=geographic==destination.geographic && (!geographic ||
        (coordinate(latitude)==coordinate(destination.latitude) &&
         coordinate(longitude)==coordinate(destination.longitude)));
    local.mapNorth=local.mapEast=0;
    sectionOffset={};
    if(!home) {
        local.mapNorth=destination.geographic?9000002+coordinate(destination.latitude):1;
        local.mapEast=destination.geographic?18000001+coordinate(destination.longitude):0;
        // Older relays check only the position prefix for nearby speech.
        // Separate grids there too, keeping positions within v3 bounds.
        uint32_t hash=uint32_t(local.mapNorth)*2654435761u ^ uint32_t(local.mapEast)*2246822519u;
        sectionOffset={float(100000+(hash&1023)*500),float(100000+((hash>>10)&1023)*500)};
    }
    game.allies={};
    game.team=true;
    game.guest=!host();
    game.localSeat=seat;
}

void Online::crossSection(Point shift,Encounter& game) {
    if(proposedFlight==AirMode::Street) flight.road.path.clear();
    if(!ready && !flight.active()) return;
    sectionOffset=sectionOffset-shift;
    for(auto& ally:game.allies) if(ally.present) ally.position=ally.position+shift;
}

array<float,4> Online::distances(Point player) const {
    array<float,4> result{};
    if(partyActive) return result;
    for(int i=0;i<4;i++) {
        const auto& p=peers[i];
        if(p.muted) result[i]=INFINITY;
        else if(plazaGame) result[i]=0;
        else result[i]=p.ready && p.avatar.round==round && (!lobby || local.sameMap(p.avatar))?
            gap(p.avatar.position-sectionOffset-player):INFINITY;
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
            if(host() && flight.active()) flight.pilots[id]={};
        }
        if(plaza) {
            if(!size) continue;
            // Visitors may supply only their own avatar and an optional
            // same-server game code. No seat controls the map or game state.
            try {
                Avatar avatar;
                avatar.transfer(p);
                // Untagged invitations are survival. Only accept known party types.
                peer.voiceOnly=false;
                peer.airOffer=AirMode::None;
                if(p.input.size()==11) {
                    char tag=p.input.back();
                    require(tag=='+' || tag=='R' || tag=='D' || tag=='S');
                    peer.voiceOnly=tag=='+';
                    if(tag!='+') peer.airOffer=tag=='S'?AirMode::Street:tag=='R'?AirMode::Race:AirMode::Dogfight;
                    p.input.remove_suffix(1);
                }
                require(avatar.round==1 && (p.input.empty() || p.input.size()==10));
                require(p.input.find_first_not_of("ABCDEFGHJKLMNPQRSTUVWXYZ23456789")==string_view::npos);
                peer.avatar=avatar;
                peer.offer=string(p.input);
                peer.ready=true;
            } catch(const runtime_error&) {
                peer.ready=false;
                peer.voiceOnly=false;
                peer.airOffer=AirMode::None;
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
            // Private air games keep the v3 avatar prefix for relay voice.
            // 3/4 are waiting rooms, 5/6 are running races/dogfights.
            // Street Circuit adds 7 (waiting) and 8 (racing).
            p.value(phase,0,8);
            AirMode kind=phase>=7?AirMode::Street:phase<3?AirMode::None:phase%2?AirMode::Race:AirMode::Dogfight;
            require(!offered || round!=peer.avatar.round ||
                    (geo==geographic && lat==latitude && lon==longitude));
            require(!offered || round!=peer.avatar.round || (lobby==(phase>=2) && kind==flight.mode));
            if(kind!=flight.mode || round!=peer.avatar.round) flight={};
            flight.mode=kind;
            lobby=phase>=2;
            geographic=geo;
            latitude=lat;
            longitude=lon;
            offered=true;
            if(round!=peer.avatar.round) {
                round=peer.avatar.round;
                ready=running=false;
            }
            if(!ready) continue;
            running=phase==1 || phase==2 || phase==5 || phase==6 || phase==8;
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
    sectionOffset=arrival().offset;
    if(lobby) {
        game.reset();
        if((host() || plaza) && !flight.active()) running=true;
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
        // Keep the projection anchored to the original map when starting
        // or restarting survival after walking into another section.
        if(!lobby && geographic) sectionOffset=map.origin();
        latitude=lobby?map.active().latitude:map.originLatitude();
        longitude=lobby?map.active().longitude:map.originLongitude();
        if(flight.active()) newFlight(map);
    } else {
        auto anchor=plaza?map.active().spawn:peers[0].avatar.position-sectionOffset;
        if(abs(anchor.x)>=limit || abs(anchor.z)>=limit) anchor=map.active().spawn;
        if(map.canEnter(anchor)) player=anchor;
        for(int i=0;i<12;i++) {
            float angle=seat*PI/2+i*PI/6;
            Point candidate=anchor+Point{cosf(angle),sinf(angle)}*1.6f;
            if(abs(candidate.x)<limit && abs(candidate.z)<limit &&
               map.canEnter(candidate) && map.clearPath(anchor,candidate)) { player=candidate; break; }
        }
    }
    for(auto& peer:peers) {
        peer.seenAttack=peer.avatar.round==round?peer.avatar.attack:0;
        peer.seenCollect=peer.avatar.round==round?peer.avatar.collect:0;
        peer.seenReload=peer.avatar.round==round?peer.avatar.reload:0;
    }
}

Vector3 Online::flightOrigin(const MapStream& map) const {
    return {sectionOffset.x,map.active().terrain.seaLevelOffset,sectionOffset.z};
}

void Online::newFlight(const MapStream& map) {
    if(flight.street()) {
        RoadCircuit course=move(flight.road);
        int seed=GetRandomValue(1,9999999);
        if(course.path.empty() && !course.generate(map,seed))
            throw runtime_error("No drivable loop here. Choose a different district.");
        flight.start(AirMode::Street,seed,0);
        flight.road=move(course);
        flight.time=-5;
        return;
    }
    float highest=map.flightHeight({-sectionOffset.x,-sectionOffset.z});
    for(int x=-500;x<=500;x+=50) for(int z=-500;z<=500;z+=50)
        highest=max(highest,map.flightHeight(Point{float(x),float(z)}-sectionOffset));
    for(auto& b:map.active().blocks) highest=max(highest,b.ground+b.height);
    flight.start(flight.mode,GetRandomValue(1,9999999),highest+map.active().terrain.seaLevelOffset+350);
}

void Online::updateFlight(const MapStream& map,const Vehicle& v,bool firing,float dt) {
    auto& f=flight;
    flightDatum=map.active().terrain.seaLevelOffset;
    f.reload=max(0.f,f.reload-dt);
    if(!f.race() && firing && readyCount()>1 && f.flying() && f.reload<=0 && !f.pilots[pilot()].shield) {
        f.reload=.19f;
        ++f.trigger;
    }
    for(int i=0;i<4;i++) {
        auto& pose=f.planes[i];
        if(f.street()) {
            if(i==pilot()) {
                Point p=v.centre+sectionOffset;
                pose={{p.x,0,p.z},{},v.mounted && !v.plane()};
            } else {
                const auto& a=peers[i].avatar;
                pose={{a.position.x,0,a.position.z},{},peers[i].ready && a.round==round && a.low &&
                      (a.move==Strike::LeftPunch || a.move==Strike::RightPunch)};
            }
        } else if(i==pilot()) {
            pose={{v.centre.x+sectionOffset.x,v.height+flightDatum,v.centre.z+sectionOffset.z},
                  FlightGame::nose(v.yaw,v.pitch),v.mounted && v.plane(),f.trigger};
        } else {
            const auto& a=peers[i].avatar;
            pose.active=peers[i].ready && a.round==round && a.low && a.eyes &&
                a.move==Strike::LeftStomp && a.reload==f.pilots[i].livesLost;
            if(!pose.active) continue;
            if(a.collect<1800000 || a.collect>4000000 || a.pitch<-1 || a.pitch>=1) {
                pose.active=false;
                continue;
            }
            float pitch,roll;
            decodePlanePose(a.pitch,pitch,roll);
            pose.position={a.position.x,a.collect*.01f-20000,a.position.z};
            pose.nose=FlightGame::nose(atan2f(a.face.x,a.face.z),pitch);
            pose.trigger=a.attack;
        }
    }
    if(!busy() || host()) f.advance(dt,busy());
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
        auto& ally=game.allies[i];
        if(!peer.ready || a.round!=round || (lobby && !local.sameMap(a))) {
            ally.present=false;
            continue;
        }
        Point target=a.position-sectionOffset;
        bool airborne=lobby && a.low && a.move==Strike::LeftStomp && a.range>0;
        if(!map.contains(target) && !(airborne && gap(target)<1500)) { ally.present=false; continue; }
        auto& w=ally.walker;
        bool following=airborne && ally.present && w.vehicle.plane() && w.vehicle.altitude>0;
        if(!ally.present) {
            ally.present=true;
            ally.position=target;
        }
        float blend=1-expf(-25*dt);
        auto delta=(target-ally.position)*blend;
        ally.position=ally.position+delta;
        Point pos=ally.position;
        auto custom=relay->character(i,peer.serial);
        if(custom && a.skin==Survivor::Flux) w.select(custom);
        else w.select(a.skin);
        if(lobby) {
            auto& ride=w.vehicle;
            Ride aircraft=a.weapon==cessnaMarker?Ride::Cessna400:Ride::Plane;
            if(airborne && a.eyes && a.pitch>=-1 && a.pitch<1) {
                float pitch,roll;
                decodePlanePose(a.pitch,pitch,roll);
                if(!following) ride={};
                float amount=following?blend:1.f;
                ride.kind=aircraft;
                ride.mounted=true;
                ride.centre=pos;
                ride.yaw=followAngle(ride.yaw,atan2f(a.face.x,a.face.z),amount);
                ride.pitch=followAngle(ride.pitch,pitch,amount);
                ride.roll=followAngle(ride.roll,roll,amount);
                ride.bank=ride.lean=0;
                ride.altitude+=(a.range*(Vehicle::ceiling/40.f)-ride.altitude)*amount;
                ride.height=flight.active()?a.collect*.01f-20000-map.active().terrain.seaLevelOffset:
                    map.flightHeight(pos)+ride.altitude;
                ride.spin=remainderf(ride.spin+dt*38,2*PI);
            } else if(a.low) {
                ride.kind=a.move==Strike::LeftStomp?aircraft:a.move==Strike::RightPunch?Ride::Trail:Ride::Hatchback;
                ride.mounted=true;
                ride.yaw=atan2f(a.face.x,a.face.z);
                ride.speed=a.range-5;
                ride.turn=clamp(a.pitch,-1.f,1.f);
                ride.spin=remainderf(ride.spin+dt*ride.speed/(ride.car()?.32f:.29f),2*PI);
                ride.lean=ride.car()?0.f:ride.turn*min(.38f,abs(ride.speed)*.035f);
                ride.ground(map,pos);
                if(ride.plane()) {
                    ride.altitude=a.range*(Vehicle::ceiling/40.f);
                    ride.height+=ride.altitude;
                    ride.lean=0;
                    ride.bank=a.pitch;
                    ride.spin=remainderf(ride.spin+dt*38,2*PI);
                }
            } else ride={};
            w.update({pos.x,map.height(pos),pos.z},delta.x,delta.z,dt,0,0,a.face);
            continue;
        }
        w.vehicle={};
        if(game.owns(a.weapon)) w.equip(a.weapon);
        if(game.dead()) w.takeHit({0,1},false,true);
        if(peer.seenCollect!=a.collect) {
            peer.seenCollect=a.collect;
            if(host()) game.collect(map,target,w);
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
    local.position=player+sectionOffset;
    local.face=walker.facing();
    local.skin=walker.survivor();
    local.weapon=walker.weapon();
    local.eyes=eyes;
    local.pitch=mouse.pitch;
    Packet packet;
    // The v3 action pose is idle in social rooms. Send only the visual
    // mount state there, retaining normal weapon/attack fields in combat.
    Avatar wire=local;
    if(lobby && walker.vehicle.mounted) {
        auto& ride=walker.vehicle;
        wire.face=ride.forward();
        wire.low=true;
        wire.move=ride.car()?Strike::LeftPunch:Strike::RightPunch;
        wire.range=ride.speed+5;
        wire.pitch=ride.turn;
        if(ride.plane()) {
            wire.weapon=ride.kind==Ride::Cessna400?cessnaMarker:Weapon::None;
            wire.move=Strike::LeftStomp;
            wire.range=clamp(ride.altitude*(40.f/Vehicle::ceiling),0.f,40.f);
            wire.pitch=ride.bank;
            wire.eyes=ride.altitude>0;
            if(wire.eyes) {
                // forward() reverses the horizontal course past vertical.
                // Send the model yaw so pitch applies that reversal only once.
                wire.face={sinf(ride.yaw),cosf(ride.yaw)};
                wire.pitch=encodePlanePose(ride.pitch,ride.roll+ride.bank);
            }
        }
    }
    if(flight.active() && !flight.street()) {
        // Flight rounds do not use survival actions. Carry the trigger sequence,
        // altitude in centimetres with a positive bias, and respawn acknowledgement.
        wire.attack=flight.trigger;
        wire.collect=int(roundf((walker.vehicle.height+flightDatum+20000)*100));
        wire.reload=flight.life;
    }
    wire.transfer(packet);
    if(host()) {
        packet.flag(geographic);
        packet.number(latitude);
        packet.number(longitude);
        uint8_t phase=lobby?2:running?1:0;
        if(flight.street()) phase=running?8:7;
        else if(flight.active()) phase=(flight.race()?3:4)+(running?2:0);
        packet.number(phase);
        state(packet,game,clock);
    }
    if(plaza) {
        packet.data+=proposalCode;
        if(steamParty && advertised()) packet.data+='+';
        else if(advertised() && proposedFlight!=AirMode::None)
            packet.data+=proposedFlight==AirMode::Street?'S':proposedFlight==AirMode::Race?'R':'D';
    }
    relay->publish(move(packet.data),walker.characterFile());
}

void Online::labels(const MapStream& map,const Encounter& game,Camera camera,Point player) const {
    for(int i=0;i<4;i++) {
        auto& ally=game.allies[i];
        if(!ally.present || gap(ally.position-player)>2*limit || !map.clearPath(player,ally.position)) continue;
        auto pos=ally.position;
        auto& ride=ally.walker.vehicle;
        float y=ride.plane() && ride.altitude>0?ride.height+7.f:map.height(pos)+2.25f;
        Vector3 top{pos.x,y,pos.z};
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
    Relay::check(endpoint);
    MapStream map(demo()),roaming(demo());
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
        host.animate(game,roaming,one,.01f);
        guest.animate(copy,map,two,.01f);
        if(host.running && !host.lobby) game.update(roaming,a,one,.01f);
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
    auto testAerobatics=[&](Vehicle& pilot,const Vehicle& seen,Ride model) {
        pilot={};
        pilot.kind=model;
        pilot.mounted=true;
        pilot.altitude=pilot.height=180;
        pilot.yaw=.7f;
        pilot.bank=.22f;
        auto matches=[](float a,float b) { return abs(remainderf(a-b,2*PI))<.01f; };
        for(auto pose:{Point{-1.6f,0},Point{-3.13f,1.4f},Point{3.13f,2.92f},
                       Point{1.7f,-3.12f},Point{0,-1.6f},Point{0,0}}) {
            pilot.pitch=pose.x;
            pilot.roll=pose.z;
            until("Aircraft pitch and roll",[&] {
                tick();
                return seen.kind==model && matches(seen.yaw,pilot.yaw) &&
                       matches(seen.pitch,pilot.pitch) && matches(seen.roll+seen.bank,pilot.roll+pilot.bank)
                       && abs(seen.altitude-pilot.altitude)<.01f;
            });
        }
        require(abs(followAngle(3.13f,-3.13f,.5f))>3.14f);
        pilot.altitude=pilot.height=pilot.roll=pilot.pitch=pilot.bank=0;
        until("Aircraft touchdown",[&] {
            tick();
            return seen.kind==model && seen.altitude==0 && seen.roll==0;
        });
        pilot={};
        until("Pilot on foot",[&]{ tick(); return !seen.mounted; });
    };
    testAerobatics(two.vehicle,game.allies[guest.seat].walker.vehicle,Ride::Cessna400);
    World tokyo=demo();
    tokyo.geographic=true;
    tokyo.latitude=35.6595;
    tokyo.longitude=139.7005;
    auto testTravel=[&] {
        auto code=host.code;
        int first=host.seat,second=guest.seat;
        a={-2,0}; b={};
        guest.travel(tokyo,copy);
        until("Lobby travel separates maps",[&] {
            tick();
            return !game.allies[second].present && !copy.allies[first].present &&
                   isinf(host.distances(a)[second]) && isinf(guest.distances(b)[first]);
        });
        require(host.count()==2 && guest.count()==2 && guest.visitor(first));
        host.travel(tokyo,game);
        until("Lobby travellers meet at destination",[&] {
            tick();
            return game.allies[second].present && copy.allies[first].present &&
                   abs(host.distances(a)[second]-2)<.05f && abs(guest.distances(b)[first]-2)<.05f;
        });
        guest.audio(pcm);
        until("Proximity speech at destination",[&] { tick(); return host.audio({})[second]==pcm; });
        World home=demo();
        home.geographic=host.geographic;
        home.latitude=host.latitude;
        home.longitude=host.longitude;
        host.travel(home,game);
        guest.travel(home,copy);
        until("Lobby travel returns to original room",[&] {
            tick();
            return game.allies[second].present && copy.allies[first].present &&
                   host.code==code && guest.code==code && host.seat==first && guest.seat==second &&
                   !host.local.mapNorth && !guest.local.mapNorth;
        });
    };
    testTravel();
    for(auto mode:{AirMode::Race,AirMode::Dogfight,AirMode::Street}) {
        ++host.round;
        host.running=false;
        host.flight.mode=mode;
        host.begin(map,a,game);
        until("Air game offered",[&]{ tick(); return !guest.ready && guest.flight.mode==mode; });
        guest.begin(map,b,copy);
        until("Pilots ready",[&]{ tick(); return host.readyCount()==2 && guest.flight.seed==host.flight.seed; });
        require(!guest.running && !guest.canTravel());
        host.running=true;
        host.flight.time=0;
        until("Air start",[&]{ tick(); return guest.running && guest.flight.time>=0; });
        auto place=[](Vehicle& v,Point& pos,Vector3 p,float yaw) {
            v={};
            v.kind=Ride::Plane;
            v.mounted=true;
            v.centre=pos={p.x,p.z};
            v.yaw=yaw;
            v.altitude=v.height=p.y;
        };
        place(one.vehicle,a,{0,450,150},PI);
        place(two.vehicle,b,{0,450,-150},0);
        if(mode==AirMode::Street) {
            require(guest.flight.road.path.size()==host.flight.road.path.size());
            one.vehicle.kind=Ride::Hatchback;
            two.vehicle.kind=Ride::Trail;
            a=one.vehicle.centre=host.flight.road.at(0);
            b=two.vehicle.centre=guest.flight.road.at(5);
        }
        auto step=[&](bool fire=false) {
            guest.updateFlight(map,two.vehicle,fire,.02f);
            host.updateFlight(map,one.vehicle,false,.02f);
            tick();
        };
        until("Playing together",[&]{ step(); return host.flight.planes[1].active && guest.flight.planes[0].active; });
        if(mode==AirMode::Street) {
            b=two.vehicle.centre=guest.flight.road.at(7);
            until("Shared road gate",[&]{ step(); return guest.flight.pilots[1].score==1; });
        } else if(mode==AirMode::Race) {
            auto c=guest.flight.gate(1),n=guest.flight.normal(1);
            place(two.vehicle,b,Vector3Subtract(c,n),0);
            until("Gate approach",[&]{ step(); return Vector3Distance(host.flight.planes[1].position,c)<2; });
            place(two.vehicle,b,Vector3Add(c,n),0);
            until("Shared hoop score",[&]{ step(); return guest.flight.pilots[1].score==1; });
        } else {
            until("Guest downs host",[&]{ step(true); return guest.flight.pilots[1].score==1; });
            require(host.flight.pilots[0].livesLost==1 && guest.flight.pilots[0].shield>0);
        }
        one.vehicle=two.vehicle={};
        host.flight={};
    }
    a={-2,0}; b={};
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
    // Separate streams let the guest cross first, then the host. The
    // authoritative pickup, enemy and active projectile stay in world space.
    require(host.canStream() && guest.canStream());
    auto moveAcross=[](MapStream& stream,Online& session,Encounter& encounter,Point& p,float dx) {
        Point before=stream.origin();
        stream.advance(p,{dx,0});
        Point shift=before-stream.origin();
        session.crossSection(shift,encounter);
        encounter.rebase(shift);
    };
    a={0,0}; b={249,0};
    until("Survival host preloads guest edge",[&] {
        tick();
        map.update(b,1);
        roaming.update(a,1,false,host.combatTeammates());
        return map.sections().count({1,0}) && roaming.sections().count({1,0});
    });
    moveAcross(map,guest,copy,b,4);
    require(map.origin().x==500 && b.x<0);
    int pickup=int(Encounter::Supply::Pistol);
    game.packs[pickup].position=Point{253,0};
    game.enemies[0].hp=75;
    game.enemies[0].p={255,0};
    game.shots.push_back({Weapon::Pistol,{249,0},{255,0},1,1,0,2});
    until("Survival shared coordinates across edge",[&] {
        tick();
        auto pack=copy.packs[pickup].position;
        return pack && gap(*pack-b)<.01f && gap(game.allies[1].position-Point{253,0})<.05f &&
               copy.enemies[0].p.x==-245 && !copy.shots.empty() &&
               copy.shots[0].start.x==-251 && copy.shots[0].end.x==-245;
    });
    a={249,0};
    moveAcross(roaming,host,game,a,4);
    require(roaming.origin().x==500 && host.sectionOffset.x==500);
    until("Survival host follows guest",[&] {
        tick();
        return gap(copy.allies[0].position-a)<.05f && copy.enemies[0].p.x==-245 &&
               !copy.shots.empty() && copy.shots[0].start.x==-251;
    });
    guest.collect(copy,map,b);
    until("Survival pickup after crossing",[&] {
        tick();
        return game.owns(Weapon::Pistol) && copy.owns(Weapon::Pistol) && !copy.packs[pickup].position;
    });
    require(guest.arrival().offset.x==500);
    guest.leave(copy);
    until("Guest leaves streamed section",[&] { host.poll(game,clock); return host.count()==1; });
    guest.connect(endpoint,host.code);
    until("Join ongoing survival",[&] { guest.poll(copy,remote); return guest.offered; });
    copy.reset();
    guest.begin(map,b,copy);
    require(guest.sectionOffset.x==500 && gap(b-a)<2);
    until("Rejoin near travelling host",[&] {
        tick();
        return guest.running && game.allies[1].present && copy.owns(Weapon::Pistol) &&
               copy.enemies[0].p.x==-245;
    });
    b={-247,0};
    moveAcross(map,guest,copy,b,-4);
    moveAcross(roaming,host,game,a,-4);
    require(map.origin().x==0 && roaming.origin().x==0);
    a={-2,0}; b={};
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
    require(host.canStream() && guest.canStream());
    a={249,0}; b={247,0};
    until("Plaza neighbour ready",[&] {
        roaming.update(a,1,!host.canStream());
        map.update(b,1,!guest.canStream());
        tick();
        return roaming.sections().count({1,0}) && map.sections().count({1,0}) &&
               gap(game.allies[1].position-b)<.05f;
    });
    require(one.vehicle.mount(Ride::Hatchback,roaming,a,{1,0},{}));
    require(two.vehicle.mount(Ride::Trail,map,b,{0,1},{}));
    until("Lobby car and trail bike",[&] {
        tick();
        return copy.allies[0].walker.vehicle.car() &&
               game.allies[1].walker.vehicle.kind==Ride::Trail;
    });
    Point startOrigin=roaming.origin();
    for(int n=0;n<20;n++) one.vehicle.drive(roaming,a,1,0,false,.05f,{});
    host.crossSection(startOrigin-roaming.origin(),game);
    require(roaming.origin().x==500 && a.x<0);
    until("Driving across a lobby section",[&] {
        tick();
        auto& car=copy.allies[0].walker.vehicle;
        return car.mounted && car.speed>4 && gap(car.centre-(a+Point{500,0}))<.08f;
    });
    for(int n=0;n<15;n++) one.vehicle.drive(roaming,a,0,0,true,.05f,{});
    require(one.vehicle.park(roaming,a,{}) && two.vehicle.park(map,b,{}));
    until("Both drivers back on foot",[&] {
        tick();
        return !copy.allies[0].walker.vehicle.mounted && !game.allies[1].walker.vehicle.mounted;
    });
    one.vehicle.kind=Ride::Plane;
    one.vehicle.mounted=true;
    one.vehicle.altitude=Vehicle::ceiling;
    until("Lobby aircraft altitude",[&] {
        tick();
        auto& plane=copy.allies[0].walker.vehicle;
        return plane.plane() && abs(plane.altitude-Vehicle::ceiling)<.01f;
    });
    testAerobatics(one.vehicle,copy.allies[host.seat].walker.vehicle,Ride::Plane);
    one.vehicle=two.vehicle={};
    a={-249,0}; b={247,0};
    roaming.advance(a,{-2,0});
    host.crossSection({500,0},game);
    require(roaming.origin().x==0);
    auto cross=[&](float dx) {
        auto old=roaming.origin();
        roaming.advance(a,{dx,0});
        host.crossSection(old-roaming.origin(),game);
    };
    cross(4);
    require(roaming.origin().x==500 && a.x<0);
    until("Plaza positions across boundary",[&] {
        tick();
        return guest.visitor(0) && copy.allies[0].present &&
               gap(copy.allies[0].position-Point{253,0})<.05f && abs(guest.distances(b)[0]-6)<.01f &&
               abs(host.distances(a)[1]-6)<.01f && game.allies[1].present &&
               gap(game.allies[1].position-Point{-253,0})<.05f;
    });
    guest.audio(pcm);
    until("Plaza voice across boundary",[&]{ tick(); return host.audio({})[1]==pcm; });
    cross(-4);
    require(roaming.origin().x==0);
    a={-2,0}; b={};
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
    testTravel();
    require(host.advertised() && !guest.offer(0).empty());
    require(!guest.steamOffer(0));
    require(guest.plaza && guest.running);
    guest.enterProposal(endpoint,0);
    until("Opt-in guest waiting",[&] {
        host.poll(game,clock);
        guest.poll(copy,remote);
        return host.waiting==1 && guest.connected() && !guest.offered && host.running;
    });
    roaming.reset(std::move(tokyo));
    host.travel(roaming.active(),game);
    require(host.partyVoice() && host.advertised() && host.waiting==1);
    guest.audio(pcm);
    until("Party voice before launch",[&] {
        host.poll(game,clock);
        return host.partyVoice() && host.audio({})[1]==pcm;
    });
    host.enterProposal(endpoint,-1);
    until("Plaza game host",[&]{ host.poll(game,clock); return host.host(); });
    game.reset();
    game.beginLevel(roaming,a);
    host.begin(roaming,a,game);
    host.publish(game,clock,one,a,mouse,false);
    until("Plaza game map",[&]{ guest.poll(copy,remote); return guest.offered; });
    require(guest.geographic && guest.latitude==roaming.active().latitude &&
            guest.longitude==roaming.active().longitude && !host.local.mapNorth);
    auto destination=demo();
    destination.geographic=true;
    destination.latitude=guest.latitude;
    destination.longitude=guest.longitude;
    map.reset(std::move(destination));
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
    map.reset(demo());
    roaming.reset(demo());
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
    for(auto mode:{AirMode::Race,AirMode::Dogfight,AirMode::Street}) {
        host.visitPlaza(endpoint,28.488871,-16.316197);
        until("MWGames host arrival",[&]{ host.poll(game,clock); return host.connected(); });
        host.begin(map,a,game);
        guest.visitPlaza(endpoint,28.488871,-16.316197);
        until("MWGames guest arrival",[&]{ guest.poll(copy,remote); return guest.connected(); });
        guest.begin(map,b,copy);
        host.propose(endpoint,false,mode);
        until("Named flight invitation",[&]{ tick(); return guest.flightOffer(0)==mode && !guest.offer(0).empty(); });
        require(!guest.steamOffer(0) && guest.plaza && !guest.flight.active());
        guest.enterProposal(endpoint,0);
        until("Pilot opts in",[&]{ pollVoice(); return host.waiting==1 && guest.connected(); });
        require(guest.flight.mode==mode && !guest.running);
        host.enterProposal(endpoint,-1);
        until("Flight party host",[&]{ host.poll(game,clock); return host.host(); });
        require(host.flight.mode==mode && host.lobby);
        host.begin(map,a,game);
        host.running=true;
        host.publish(game,clock,one,a,mouse,false);
        until("Flight party map",[&]{ guest.poll(copy,remote); return guest.offered; });
        guest.begin(map,b,copy);
        until("Shared flight party",[&] {
            tick();
            return guest.running && guest.lobby && guest.flight.mode==mode && guest.flight.seed==host.flight.seed &&
                   host.readyCount()==2 && guest.partyVoice();
        });
        guest.leave(copy);
        host.leave(game);
    }
}
