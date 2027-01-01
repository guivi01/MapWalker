#pragma once
#include "vehicle.h"
#include <raymath.h>
#include <algorithm>
#include <cmath>

// Positions are relative to the selected district centre, heights above sea level.
// Keep the course fixed as each pilot independently crosses map sections.
enum class AirMode { None, Race, Dogfight, Street };

struct RoadCircuit {
    // Uniformly spaced samples around one lap, with no duplicated finish point.
    static constexpr int stride=6, maxPoints=600;
    Path path;
    bool generate(const MapStream& map,int seed);
    void testLap(MapStream& streets) const;
    int count() const { return int(path.size())/stride; }
    Point at(int index) const {
        int n=int(path.size());
        return path[(index%n+n)%n];
    }
    Point direction(int index) const {
        Point d=at(index+1)-at(index-1);
        return d*(1.f/std::max(.001f,hypotf(d.x,d.z)));
    }
    bool crossed(int checkpoint,Vector3 a,Vector3 b) const {
        int index=checkpoint*stride;
        Point c=at(index),n=direction(index);
        Point start{a.x-c.x,a.z-c.z},end{b.x-c.x,b.z-c.z};
        float before=start.x*n.x+start.z*n.z,after=end.x*n.x+end.z*n.z;
        if(before>=0 || after<0 || hypotf(a.x-b.x,a.z-b.z)>15) return false;
        Point pass=start+(end-start)*(-before/(after-before));
        return hypotf(pass.x,pass.z)<=4.f;
    }
    void draw(const MapStream&,Point offset,int score) const;
    void overview(Point position,int score) const;
};

struct FlightGame {
    static constexpr int gates=14, goal=3;
    static constexpr float radius=46, range=720;
    struct Pilot {
        int score=0,health=3,livesLost=0;
        float shield=0,flash=0,feedback=0;
        int hit=-1;
        bool down=false;
        // Host-only history for gate crossing and trigger rate.
        bool tracked=false;
        Vector3 previous{};
        int trigger=0;
        float cooldown=0;
    };
    struct Pose {
        Vector3 position{},nose{};
        bool active=false;
        int trigger=0;
    };
    RoadCircuit road;
    AirMode mode=AirMode::None;
    int seed=0,winner=-1;
    float base=0,time=-3;
    std::array<Pilot,4> pilots{};
    std::array<Pose,4> planes{};
    int spawned=0,life=0,trigger=0;
    float reload=0;
    bool active() const { return mode!=AirMode::None; }
    bool street() const { return mode==AirMode::Street; }
    bool race() const { return mode==AirMode::Race || street(); }
    int checkpoints() const { return street()?road.count():gates; }
    const char* name() const { return street()?"Street Circuit":race()?"Sky Circuit":"Dogfight"; }
    bool flying() const { return seed && time>=0 && winner<0; }

    void start(AirMode kind,int layout,float elevation) {
        *this={};
        mode=kind;
        seed=layout;
        base=elevation;
    }

    Vector3 gate(int index) const {
        float t=(index%gates)*(2*PI/gates);
        float a=(seed%360)*DEG2RAD;
        float bend=sinf(2*t+a)*.08f;
        float x=(365+(seed/360)%90)*cosf(t+bend);
        float z=(345+(seed/36000)%95)*sinf(t+bend);
        return {x*cosf(a)-z*sinf(a),base+32*sinf(2*t+a),z*cosf(a)+x*sinf(a)};
    }
    Vector3 normal(int index) const {
        auto d=Vector3Subtract(gate(index+1),gate(index+gates-1));
        d.y=0;
        return Vector3Normalize(d);
    }
    bool crossed(int index,Vector3 a,Vector3 b) const {
        if(street()) return road.crossed(index,a,b);
        auto n=normal(index),c=gate(index);
        float before=Vector3DotProduct(Vector3Subtract(a,c),n);
        float after=Vector3DotProduct(Vector3Subtract(b,c),n);
        if(before>=0 || after<0 || Vector3Distance(a,b)>120) return false;
        return Vector3Distance(Vector3Lerp(a,b,-before/(after-before)),c)<=radius;
    }
    Pose spawn(int id) const {
        if(street()) {
            int index=pilots[id].score*RoadCircuit::stride;
            if(!index) index-=id*2;
            auto p=road.at(index),n=road.direction(index);
            return {{p.x,0,p.z},{n.x,0,n.z},true};
        }
        if(race()) {
            int next=pilots[id].score+1;
            auto p=gate(next-1),n=Vector3Subtract(gate(next),p);
            float len=hypotf(n.x,n.z);
            n.y=0;
            n=Vector3Scale(n,1/len);
            float lane=(id%2?-1.f:1.f)*(id/2*16+8);
            return {{p.x+n.z*lane,p.y,p.z-n.x*lane},n,true};
        }
        float a=(id%2)*PI+(id/2)*PI/2+pilots[id].livesLost*.77f;
        Vector3 n{sinf(a),0,cosf(a)};
        // Offset opposing lanes so holding fire on the countdown cannot score.
        return {{-n.x*260+n.z*42,base,-n.z*260-n.x*42},n,true};
    }
    static Vector3 nose(float yaw,float pitch) {
        return {sinf(yaw)*cosf(pitch),-sinf(pitch),cosf(yaw)*cosf(pitch)};
    }
    void fire(int id) {
        auto& gun=pilots[id];
        auto& plane=planes[id];
        if(plane.trigger==gun.trigger) return;
        gun.trigger=plane.trigger;
        if(gun.cooldown>0 || gun.shield>0) return;
        gun.cooldown=.12f;
        gun.flash=.115f;
        gun.hit=-1;
        float nearest=range;
        for(int j=0;j<4;j++) {
            if(j==id || !planes[j].active || pilots[j].shield>0) continue;
            auto delta=Vector3Subtract(planes[j].position,plane.position);
            float along=Vector3DotProduct(plane.nose,delta);
            if(along<=0 || along>=nearest) continue;
            if(Vector3Length(Vector3CrossProduct(delta,plane.nose))>7+along*.018f) continue;
            nearest=along;
            gun.hit=j;
        }
        if(gun.hit<0) return;
        auto& target=pilots[gun.hit];
        gun.feedback=.35f;
        gun.down=target.health==1;
        if(--target.health==0) {
            gun.feedback=1.2f;
            target.health=3;
            ++target.livesLost;
            target.shield=3;
            target.flash=0;
            if(++gun.score==goal) winner=id;
        }
    }
    void advance(float dt,bool multiplayer) {
        if(winner>=0) return;
        int present=0;
        for(auto& p:planes) present+=p.active;
        if(!present || (multiplayer && present<2)) return;
        time+=dt;
        for(int i=0;i<4;i++) {
            auto& p=pilots[i];
            p.shield=std::max(0.f,p.shield-dt);
            p.cooldown=std::max(0.f,p.cooldown-dt);
            p.flash=std::max(0.f,p.flash-dt);
            p.feedback=std::max(0.f,p.feedback-dt);
            auto& plane=planes[i];
            if(!plane.active) { p.tracked=false; continue; }
            if(time>=0 && race() && p.tracked && crossed(p.score+1,p.previous,plane.position)) {
                if(++p.score==checkpoints()) winner=i;
            }
            p.previous=plane.position;
            p.tracked=true;
            if(time>=0 && !race()) fire(i);
            if(winner>=0) break;
        }
    }
    void draw(Vector3 origin,int id) const;
    void hud(Camera3D camera,Vector3 origin,int id,bool multiplayer,bool host) const;
};
