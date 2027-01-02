#include "vehicle.h"
#include "flight_game.h"
#include <map>
#include <random>
#include "streaming.h"
#include <raylib.h>
#include <rlgl.h>
#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <chrono>
#include <thread>

using namespace std;
namespace {
Point heading(float yaw) { return {sinf(yaw),cosf(yaw)}; }
Point lateral(Point f) { return {f.z,-f.x}; }
float norm(Point d) { return hypotf(d.x,d.z); }
float dot(Point a,Point b) { return a.x*b.x+a.z*b.z; }
float approach(float a,float b,float step) { return a+clamp(b-a,-step,step); }

// Apply elevator input around the aircraft's own wing axis. Work in the
// current yaw frame so a vertical loop can pass through either pole without
// reversing the controls or spinning the camera by 180 degrees.
void pitchAroundWings(float& yaw,float& pitch,float& roll,float change) {
    if(change==0) return;
    if(roll==0) {
        pitch=remainderf(pitch+change,2*PI);
        return;
    }
    Quaternion orientation=QuaternionMultiply(
        QuaternionFromAxisAngle({1,0,0},pitch),QuaternionFromAxisAngle({0,0,1},roll));
    orientation=QuaternionMultiply(orientation,QuaternionFromAxisAngle({1,0,0},change));
    auto nose=Vector3RotateByQuaternion({0,0,1},orientation);
    auto wing=Vector3RotateByQuaternion({1,0,0},orientation);
    float delta=atan2f(nose.x,nose.z);
    // Either Euler representation describes the same attitude. Keep the
    // one with the smaller yaw change, allowing pitch past +/-90 degrees.
    if(hypotf(nose.x,nose.z)<1e-6f) delta=0;
    else delta=remainderf(delta,PI);
    float s=sinf(delta),c=cosf(delta);
    pitch=atan2f(-nose.y,nose.x*s+nose.z*c);
    roll=atan2f(wing.y*cosf(pitch)+(wing.x*s+wing.z*c)*sinf(pitch),wing.x*c-wing.z*s);
    yaw=remainderf(yaw+delta,2*PI);
}
}

Point Vehicle::forward() const {
    return heading(yaw)*(plane() && cosf(pitch)<0?-1.f:1.f);
}
bool Vehicle::nearby(Point p) const {
    return !mounted && kind!=Ride::Foot && norm(centre-p)<(plane()?3.5f:car()?3.1f:2.f);
}
bool Vehicle::blocks(Point p) const {
    auto d=p-centre,f=forward();
    return !mounted && kind!=Ride::Foot && abs(dot(d,f))<(plane()?5.f:car()?2.32f:1.26f) &&
           abs(dot(d,lateral(f)))<(plane()?1.34f:car()?1.13f:.63f);
}
bool Vehicle::fits(const MapStream& map,Point p,float angle,optional<Point> cabinet) const {
    auto f=heading(angle),s=lateral(f);
    float half=plane()?5.f:car()?1.98f:.97f,width=plane()?5.6f:car()?.88f:.34f;
    if(cabinet && abs(dot(*cabinet-p,f))<half+.55f && abs(dot(*cabinet-p,s))<width+.55f) return false;
    if(!map.canEnter(p)) return false;
    if(abs(map.height(p+s*width)-map.height(p-s*width))>width) return false;
    for(int i=-1;i<=1;i++) {
        Point mid=p+s*(width*i),a=mid-f*half,b=mid+f*half;
        if(!map.canEnter(a) || !map.canEnter(b) || !map.clearPath(a,b,.3f)) return false;
        if(abs(map.height(a)-map.height(b))>half*1.1f) return false;
    }
    if(plane()) {
        for(float z:{-4.f,0.f,1.f}) {
            Point mid=p+f*z,wing=s*(z<0?2.f:width);
            if(!map.clearPath(mid-wing,mid+wing,.35f)) return false;
        }
    }
    return true;
}
bool Vehicle::mount(Ride type,const MapStream& map,Point& p,Point direction,optional<Point> cabinet) {
    if(mounted || (type!=Ride::Hatchback && type!=Ride::Trail)) return false;
    Vehicle next;
    next.kind=type;
    float angle=atan2f(direction.x,direction.z);
    // Try the player's position first, then nearby reachable open ground.
    for(int i=0;i<=24;i++) {
        auto q=p+heading(angle+i*PI/4)*float((i+7)/8);
        if(i && (!map.canEnter(q) || !map.clearPath(p,q,.38f))) continue;
        for(float offset:{0.f,.7853982f,-.7853982f,1.5707963f}) {
            if(!next.fits(map,q,angle+offset,cabinet)) continue;
            next.yaw=angle+offset;
            next.mounted=true;
            next.ground(map,q);
            p=q;
            *this=next;
            return true;
        }
    }
    return false;
}
bool Vehicle::park(const MapStream& map,Point& p,optional<Point> cabinet) {
    if(!mounted || altitude>0 || abs(speed)>.55f) return false;
    auto f=forward(),s=lateral(f);
    for(float z:{0.f,-.7f,.7f}) for(float side:{1.f,-1.f}) {
        Point q=centre+s*(side*(plane()?1.8f:car()?1.47f:.95f))+f*z;
        if(!map.canEnter(q) || !map.clearPath(centre,q,.38f) || (cabinet && norm(*cabinet-q)<.9f)) continue;
        mounted=braking=false;
        speed=turn=lean=0;
        p=q;
        return true;
    }
    return false;
}
void Vehicle::ground(const MapStream& map,Point p) {
    altitude=0;
    roll=levelHold=0;
    centre=p;
    auto f=heading(yaw),s=lateral(f);
    float axle=plane()?1.6f:car()?1.27f:.62f,track=plane()?1.f:car()?.73f:.12f;
    float nose=map.height(p+f*axle),tail=map.height(p-f*axle);
    height=(nose+tail)*.5f;
    pitch=-atan2f(nose-tail,2*axle);
    bank=atan2f(map.height(p+s*track)-map.height(p-s*track),2*track);
}
optional<Vehicle> airportPlane(const MapStream& map,Ride kind,optional<Point> separateFrom) {
    const World& world=map.active();
    Vehicle plane;
    plane.kind=kind;
    optional<Vehicle> best;
    auto consider=[&](Point p,Point direction) {
        // From rest the takeoff roll is about 33 m. Leave space around
        // the spawn circle for the library cabinet in public/local play.
        for(Point f:{direction,direction*(-1)}) {
            for(float offset:{0.f,13.f,-13.f}) {
                if((kind==Ride::Cessna400)!=(offset!=0)) continue;
                Point spot=p+lateral(f)*offset;
                if(separateFrom && norm(spot-*separateFrom)<12) continue;
                if(abs(spot.x)>limit-9 || abs(spot.z)>limit-9 || norm(spot-world.spawn)<9 ||
                   (best && norm(spot-world.spawn)>=norm(best->centre-world.spawn))) continue;
                plane.yaw=atan2f(f.x,f.z);
                Point nearest=spot+f*clamp(dot(world.spawn-spot,f),0.f,40.f);
                if(norm(nearest-world.spawn)<9) continue;
                bool clear=true;
                for(int metres=0;metres<=40;metres+=5) {
                    Point q=spot+f*float(metres);
                    if(!plane.fits(map,q,plane.yaw,{})) { clear=false; break; }
                }
                if(!clear) continue;
                plane.ground(map,spot);
                if(abs(plane.pitch)<.12f && abs(plane.bank)<.12f) best=plane;
                return;
            }
        }
    };
    // Prefer the nearest clear runway, then a taxiway or an airport point.
    for(bool runway:{true,false}) {
        for(auto& road:world.roads) {
            if(!(runway?road.runway:road.taxiway)) continue;
            for(size_t i=1;i<road.path.size();i++) {
                Point a=road.path[i-1],d=road.path[i]-a;
                float len=norm(d);
                if(len<.1f) continue;
                Point f=d*(1/len);
                float t=dot(world.spawn-a,f);
                for(float offset:{0.f,10.f,-10.f,25.f,-25.f,60.f,-60.f}) {
                    float along=clamp(t+offset,0.f,len);
                    consider(a+f*along,along>len/2?f*(-1):f);
                }
            }
        }
        if(best) return best;
    }
    for(Point p:world.aerodromes) for(int i=0;i<8;i++) {
        Point f=heading(i*PI/4);
        consider(p+f*10,f);
    }
    return best;
}

void Vehicle::fly(MapStream& map,Point& p,float throttle,float steering,float elevator,bool brake,
                  float dt,optional<Point> cabinet,float aileron) {
    if(!mounted || !plane() || dt<=0) return;
    dt=min(dt,.05f);
    bool flying=altitude>0;
    braking=brake && !flying;
    float target=braking?0.f:throttle>0?maxAirspeed:throttle<0?(flying?14.f:-3.f):flying?max(speed,18.f):0.f;
    speed=approach(speed,target,dt*(braking?12.f:throttle?5.f:2.f));
    turn=approach(turn,steering,dt*3);
    float rate=turn*(flying?.48f:clamp(speed*.17f,-.78f,.78f));
    float angle=remainderf(yaw+rate*dt,2*PI);
    // The model faces +Z, so negative rotation about X raises the nose.
    // Runway slope sets the parked pose, never the airborne control input.
    float flightPitch=flying?pitch:0.f;
    if(flying || (speed>=18 && elevator>0 && !braking)) {
        constexpr float pitchRate=20*DEG2RAD,rollRate=120*DEG2RAD;
        float twist=flying?aileron*rollRate*dt:0.f;
        roll=remainderf(roll+twist*.5f,2*PI);
        if(!elevator) levelHold=0;
        float inputTime=max(0.f,dt-levelHold);
        levelHold=max(0.f,levelHold-dt);
        float previous=flightPitch;
        pitchAroundWings(angle,flightPitch,roll,-elevator*pitchRate*inputTime);
        roll=remainderf(roll+twist*.5f,2*PI);
        if(abs(roll)<.00001f || (!aileron && abs(roll)<2*DEG2RAD)) roll=0;
        if(!aileron && abs(previous)<PI/2 && previous!=0 &&
           (previous*flightPitch<=0 || abs(flightPitch)<.00001f)) {
            flightPitch=0;
            levelHold=.12f;
        }
        if(abs(flightPitch)<.00001f) flightPitch=0;
    }
    float travel=speed*dt;
    Point q=p+heading(angle)*(travel*cosf(flightPitch));
    spin=remainderf(spin+dt*(6+abs(speed)*1.5f),2*PI);
    // Only ground operations require detailed coverage under both wings.
    bool mapped=true;
    for(float x:{-6.f,6.f}) for(float z:{-6.f,6.f})
        if(!map.contains(q+Point{x,z})) mapped=false;
    if(!mapped && !flying) { speed=0; return; }
    float floor=map.flightHeight(q);
    float rise=-travel*sinf(flightPitch);
    if(flying && speed<18) rise=min(rise,-3.f*dt);
    float above=flying?height+rise-floor:rise;
    // Use the mapped surface, including lakes above sea level. Crossing
    // water in flight is safe until the wheels actually touch the surface.
    if(auto water=map.waterLevel(q); water && floor+above<=max(floor,*water)+.001f) {
        map.returnToStart(p);
        *this={};
        return;
    }
    bool upright=cosf(flightPitch)>0 && cosf(flightPitch)*cosf(roll+bank)>.8f;
    if(mapped && above<=0 && upright && fits(map,q,angle,cabinet)) {
        yaw=angle;
        p=q;
        map.recenter(p);
        ground(map,p);
        return;
    }
    if(!flying && above<=0) { speed=0; return; }

    // Assisted flight keeps the wings clear of roofs and trees and prevents
    // touchdown on obstructed ground. Terrain datum changes at seams.
    float clearance=!mapped || above<=0?1.f:0.f;
    // Raise clearance gradually as the wingtips or tail rotate below the
    // fuselage, rather than teleporting a low aircraft when it passes 90Â°.
    float wingDrop=5.5f*abs(sinf(roll+bank)*cosf(flightPitch));
    float tailDrop=5.3f*max(0.f,-sinf(flightPitch));
    float extra=max(0.f,max(wingDrop,tailDrop)-1.35f);
    clearance=max(clearance,extra);
    if(cabinet && norm(*cabinet-q)<6) clearance=max(clearance,3.f);
    for(auto& [key,w]:map.sections()) {
        Point local=q-map.offset(key);
        float dy=w.terrain.seaLevelOffset-map.active().terrain.seaLevelOffset;
        for(auto& b:w.blocks)
            if(local.x>b.lo.x-6 && local.x<b.hi.x+6 && local.z>b.lo.z-6 && local.z<b.hi.z+6)
                clearance=max(clearance,b.ground+b.height+2+extra+dy-floor);
        for(auto& tree:w.trees)
            if(norm(tree.p-local)<7)
                clearance=max(clearance,w.terrain.at(tree.p)+tree.height+2+extra+dy-floor);
    }
    altitude=min(ceiling,max(clearance,above));
    yaw=angle;
    p=q;
    map.recenter(p,true);
    centre=p;
    height=map.flightHeight(p)+altitude;
    pitch=altitude>=ceiling && flightPitch<0 && flightPitch>-PI/2 && !elevator?0.f:flightPitch;
    bank=approach(bank,-turn*min(.55f,altitude*.12f),dt*1.3f);
}

void Vehicle::drive(MapStream& map,Point& p,float throttle,float steering,bool brake,float dt,optional<Point> cabinet) {
    if(!mounted || plane() || dt<=0) return;
    dt=min(dt,.05f);
    braking=brake || speed*throttle<0;
    float target=throttle>0?(car()?21.f:15.f):throttle<0?-4.f:0;
    float accel=braking?10.f:!throttle?2.4f:car()?5.f:4.f;
    speed=approach(speed,braking?0:target,dt*accel);
    turn=approach(turn,steering,dt*4.2f);
    float rate=turn*speed/(car()?4.6f:2.35f)/(1+speed*speed*(car()?.009f:.022f));
    lean=approach(lean,car()?0.f:clamp(rate*speed*.046f,-.38f,.38f),dt*1.7f);
    int steps=max(1,int(ceilf(abs(speed)*dt/.15f)));
    for(int i=0;i<steps;i++) {
        float next=remainderf(yaw+rate*dt/steps,2*PI);
        float distance=speed*dt/steps*cosf(pitch);
        Point q=p+heading(next)*distance;
        if(!fits(map,q,next,cabinet)) { speed=0; braking=true; break; }
        p=q;
        yaw=next;
        spin=remainderf(spin+distance/(car()?.32f:.29f),2*PI);
    }
    map.recenter(p);
    ground(map,p);
}

namespace {
constexpr Color rubber{26,30,38,255},glass{35,63,78,255},chrome{201,213,221,255},
    charcoal{49,56,66,255},lamp{255,243,185,255},amber{255,150,32,255},red{196,33,32,255};
void box(float x,float y,float z,float w,float h,float d,Color color) {
    DrawCube({x,y,z},w,h,d,color);
}
void rod(Vector3 a,Vector3 b,float r,Color color,int sides=10) {
    DrawCylinderEx(a,b,r,r,sides,color);
}
void disc(float x,float r,float depth,Color color) {
    rod({x-depth/2,0,0},{x+depth/2,0,0},r,color,24);
}
void wheel(float x,float y,float z,float steer,float spin,bool car) {
    rlPushMatrix();
    rlTranslatef(x,y,z);
    rlRotatef(steer*RAD2DEG,0,1,0);
    rlRotatef(spin*RAD2DEG,1,0,0);
    if(car) {
        disc(0,.32f,.21f,rubber);
        disc(0,.225f,.218f,chrome);
        disc(0,.196f,.221f,charcoal);
        disc(0,.077f,.24f,chrome);
        disc(0,.047f,.245f,charcoal);
        disc(0,.025f,.25f,chrome);
        for(int i=0;i<6;i++) {
            rlRotatef(60,1,0,0);
            box(0,.124f,0,.235f,.15f,.033f,chrome);
            box(0,.062f,0,.245f,.012f,.012f,rubber);
        }
    } else {
        disc(0,.081f,.113f,chrome);
        disc(0,.058f,.122f,charcoal);
        disc(0,.034f,.149f,chrome);
        for(int i=0;i<24;i++) {
            rlRotatef(15,1,0,0);
            box(0,.253f,0,.104f,.074f,.074f,rubber);
            box(0,.216f,0,.078f,.019f,.061f,chrome);
            rod({i%2?.04f:-.04f,.047f,0},{0,.21f,.03f},.004f,chrome,5);
            box(0,.284f,0,.112f,.016f,.035f,charcoal);
        }
    }
    rlPopMatrix();
}
// Eight-sided horizontal sections give the body tapered corners and sloped glass.
struct Ring { float y,w,rear,nose,cut; };
void surfaceTriangle(Vector3 p,Vector3 q,Vector3 r) {
    auto n=Vector3Normalize(Vector3CrossProduct(Vector3Subtract(q,p),Vector3Subtract(r,p)));
    rlNormal3f(n.x,n.y,n.z);
    for(auto v:{p,q,r}) rlVertex3f(v.x,v.y,v.z);
}
void shell(Ring bottom,Ring top,Color paint,bool closeBottom=false) {
    auto ring=[](Ring r) {
        float w=r.w,z=r.rear,f=r.nose,y=r.y,c=r.cut;
        return array<Vector3,8>{{{-w+c,y,z},{w-c,y,z},{w,y,z+c},{w,y,f-c},
                                  {w-c,y,f},{-w+c,y,f},{-w,y,f-c},{-w,y,z+c}}};
    };
    auto a=ring(bottom),b=ring(top);
    rlBegin(RL_TRIANGLES);
    rlTexCoord2f(2,0);
    rlColor4ub(paint.r,paint.g,paint.b,255);
    for(int i=0;i<8;i++) {
        int j=(i+1)%8;
        surfaceTriangle(a[i],b[i],b[j]);
        surfaceTriangle(a[i],b[j],a[j]);
        if(i>0 && i<7) {
            surfaceTriangle(b[0],b[j],b[i]);
            if(closeBottom) surfaceTriangle(a[0],a[i],a[j]);
        }
    }
    rlTexCoord2f(0,0);
    rlEnd();
}
// Span stations describe a cambered wing with a thin trailing edge and raised tips.
struct Station { float x,y,chord; Color paint; };
void wing(const array<Station,7>& stations) {
    auto section=[](Station p,float s) {
        array<Vector3,8> points{};
        int i=0;
        constexpr Vector2 profile[]={{.016f,-.87f},{-.024f,-.87f},{-.06f,.38f},{-.04f,.71f},
                                    {.01f,.8f},{.075f,.72f},{.115f,.34f},{.092f,-.18f}};
        for(Vector2 a:profile)
            points[i++]={p.x*s,p.y+a.x*p.chord,a.y*p.chord};
        return points;
    };
    rlBegin(RL_TRIANGLES);
    rlTexCoord2f(2,0);
    for(float s:{-1.f,1.f}) {
        auto triangle=[s](Vector3 a,Vector3 b,Vector3 c) {
            if(s<0) swap(b,c);
            surfaceTriangle(a,b,c);
        };
        auto a=section(stations[0],s);
        for(size_t k=1;k<size(stations);k++) {
            auto b=section(stations[k],s);
            Color c=stations[k-1].paint;
            rlColor4ub(c.r,c.g,c.b,255);
            for(int i=0;i<8;i++) {
                int j=(i+1)%8;
                triangle(a[i],b[i],b[j]);
                triangle(a[i],b[j],a[j]);
            }
            a=b;
        }
        for(int i=1;i<7;i++) triangle(a[0],a[i+1],a[i]);
    }
    rlTexCoord2f(0,0);
    rlEnd();
}
void highWing(Color white,Color blue,Color gold) {
    wing({{{0,2.12f,1,white},{2.4f,2.17f,1,white},
        {4.91f,2.23f,.81f,gold},{5.03f,2.233f,.8f,white},{5.14f,2.236f,.79f,blue},
        {5.4f,2.242f,.76f,blue},{5.48f,2.244f,.65f,blue}}});
    for(float s:{-1.f,1.f}) {
        // Separate the inboard flaps from the outboard ailerons.
        rod({s*.68f,2.176f,-.55f},{s*2.4f,2.212f,-.55f},.012f,charcoal,6);
        rod({s*2.4f,2.212f,-.55f},{s*5.14f,2.27f,-.435f},.012f,charcoal,6);
        rod({s*2.4f,2.212f,-.55f},{s*2.4f,2.187f,-.87f},.012f,charcoal,6);
        rod({s*5.47f,2.25f,.29f},{s*5.47f,2.25f,.46f},.06f,s>0?red:Color{40,220,111,255});
    }
}
void landingGear(Color white,Color blue) {
    for(float x:{-1.12f,0.f,1.12f}) {
        float z=x?-.55f:1.86f;
        rod({x*.36f,.86f,z},{x,.24f,z},.064f,chrome);
        rod({x-.09f,.24f,z},{x+.09f,.24f,z},.24f,rubber,18);
        rod({x-.1f,.24f,z},{x+.1f,.24f,z},.11f,chrome);
        rlPushMatrix();
        rlTranslatef(x,0,z);
        shell({.25f,.13f,-.45f,.27f,.12f},{.41f,.15f,-.33f,.24f,.12f},blue,true);
        shell({.41f,.15f,-.33f,.24f,.12f},{.53f,.08f,-.16f,.13f,.06f},white);
        rlPopMatrix();
    }
}
void lightPlane(const Vehicle& v,bool inside=false) {
    constexpr Color white{243,241,224,255},blue{26,78,133,255},gold{245,163,36,255};
    // Cockpit, engine cowling and tapered tail boom.
    if(inside) {
        shell({1.32f,.66f,.86f,2.33f,.21f},{1.43f,.63f,.86f,2.28f,.2f},blue);
    } else {
        shell({.68f,.47f,-1.2f,2.15f,.21f},{1.32f,.66f,-1.45f,2.33f,.21f},white,true);
        shell({1.32f,.66f,-1.45f,2.33f,.21f},{1.43f,.63f,-1.43f,2.28f,.2f},blue);
        shell({1.43f,.63f,-1.43f,1.26f,.16f},{2.07f,.56f,-.88f,.71f,.13f},glass);
        for(float s:{-1.f,1.f}) {
            box(s*.317f,1.21f,2.31f,.225f,.108f,.055f,rubber);
            box(s*.317f,1.21f,2.342f,.21f,.012f,.015f,chrome);
            rod({s*.63f,1.42f,-1.27f},{s*.56f,2.08f,-.75f},.063f,white);
            rod({s*.66f,1.31f,-.27f},{s*.49f,.73f,-.27f},.011f,blue);
            box(s*.642f,1.23f,-.12f,.065f,.038f,.17f,charcoal);
        }
        rod({0,1.43f,1.26f},{0,2.07f,.71f},.021f,white);
    }
    DrawCylinderEx({0,1.18f,-.84f},{0,1.49f,-5.3f},.64f,.14f,16,white);
    shell({1.43f,1.89f,-5.26f,-4.42f,.19f},{1.54f,1.89f,-5.26f,-4.42f,.19f},white,true);
    box(0,1.54f,-5.01f,3.76f,.014f,.022f,blue);
    rlPushMatrix();
    rlTranslatef(0,2.05f,-4.96f);
    rlRotatef(-23,1,0,0);
    shell({-.72f,.08f,-.54f,.86f,.05f},{.79f,.065f,-.41f,.27f,.04f},blue,true);
    box(0,.54f,-.04f,.155f,.13f,.82f,gold);
    box(0,.83f,-.24f,.09f,.09f,.14f,red);
    for(float s:{-1.f,1.f})
        rod({s*.081f,-.64f,-.24f},{s*.067f,.78f,-.24f},.012f,white,6);
    rlPopMatrix();
    highWing(white,blue,gold);
    rod({0,2.22f,.04f},{0,2.55f,-.13f},.019f,charcoal);
    for(float s:{-1.f,1.f}) {
        rod({s*.49f,.83f,.4f},{s*3.59f,2.18f,.2f},.048f,white);
        rod({s*.62f,1.4f,1.11f},{s*.54f,2.08f,.59f},.043f,white);
        rod({s*.64f,1.4f,-.27f},{s*.56f,2.1f,-.27f},.04f,white);
        rod({s*.64f,1.24f,2.05f},{s*.65f,1.24f,-1.22f},.042f,gold);
        rod({s*.61f,1.34f,-1.2f},{s*.14f,1.52f,-5.16f},.063f,blue);
    }
    landingGear(white,blue);
    rlPushMatrix();
    rlTranslatef(0,1.13f,2.43f);
    rlRotatef(v.spin*RAD2DEG,0,0,1);
    if(!inside) {
        box(0,0,0,.12f,1.98f,.06f,rubber);
        for(float y:{-.91f,.91f}) box(0,y,0,.13f,.11f,.07f,gold);
    }
    DrawCylinderEx({0,0,-.14f},{0,0,.29f},.21f,.03f,16,blue);
    rlPopMatrix();
}
void cessna400(const Vehicle& v,bool inside=false) {
    constexpr Color pearl{248,248,240,255},wine{171,25,46,255},navy{28,43,68,255};
    wing({{{0,.78f,1.21f,pearl},{.8f,.8f,1.17f,pearl},{3.f,.97f,.92f,pearl},
           {4.94f,1.12f,.7f,navy},{5.02f,1.126f,.69f,pearl},{5.12f,1.134f,.68f,wine},
           {5.46f,1.16f,.55f,wine}}});
    for(float s:{-1.f,1.f}) {
        rod({s*.68f,.85f,-.65f},{s*3,1.01f,-.51f},.011f,navy,6);
        rod({s*3,1.01f,-.51f},{s*5.12f,1.165f,-.38f},.011f,navy,6);
        rod({s*3,1.01f,-.51f},{s*3,.985f,-.8f},.011f,navy,6);
        rod({s*5.45f,1.18f,.2f},{s*5.45f,1.18f,.38f},.052f,s>0?red:Color{40,220,111,255});
        rod({s*.612f,1.3f,1.07f},{s*.48f,1.89f,.23f},.036f,inside?navy:pearl);
        rod({s*.68f,1.32f,-.52f},{s*.655f,1.53f,-.52f},.034f,pearl);
        rod({s*.655f,1.53f,-.52f},{s*.59f,1.73f,-.52f},.034f,pearl);
        rod({s*.59f,1.73f,-.52f},{s*.47f,1.9f,-.52f},.034f,pearl);
    }
    // Oval cross sections from tail cone to spinner. The upper arcs form the canopy.
    struct Frame { float z,y,width,top,bottom; bool window=false; };
    constexpr Frame frames[]={
        {-4.91f,1.48f,.035f,.045f,.045f},{-4.18f,1.45f,.16f,.24f,.16f},
        {-2.5f,1.38f,.34f,.43f,.32f},{-1.62f,1.34f,.54f,.61f,.54f,true},
        {-.72f,1.32f,.68f,.82f,.69f,true},{.23f,1.32f,.68f,.8f,.69f,true},
        {1.08f,1.29f,.61f,.3f,.57f},{1.94f,1.26f,.54f,.26f,.43f},
        {2.36f,1.25f,.38f,.19f,.28f},{2.43f,1.25f,.18f,.16f,.16f}};
    auto oval=[](Frame f) {
        array<Vector3,24> points;
        for(int i=0;i<24;i++) {
            float a=i*PI/12,c=cosf(a);
            points[i]={sinf(a)*f.width,f.y+c*(c>0?f.top:f.bottom),f.z};
        }
        return points;
    };
    rlBegin(RL_TRIANGLES);
    rlTexCoord2f(2,0);
    auto a=oval(frames[0]);
    for(size_t k=1;k<size(frames);k++) {
        auto b=oval(frames[k]);
        if(!inside || frames[k-1].z>=1.f) {
            for(int i=0;i<24;i++) {
                int j=(i+1)%24,arc=min(i,23-i);
                bool glazed=frames[k-1].window && arc<6 && (arc>=3 || !frames[k].window);
                Color color=glazed?glass:arc==6?wine:arc>=8?navy:pearl;
                rlColor4ub(color.r,color.g,color.b,255);
                surfaceTriangle(a[i],b[i],b[j]);
                surfaceTriangle(a[i],b[j],a[j]);
            }
        }
        a=b;
    }
    rlTexCoord2f(0,0);
    rlEnd();
    if(inside) {
        // Bridge the instrument panel to the base of the curved windshield.
        box(0,1.535f,1.04f,1.14f,.12f,.26f,charcoal);
        return;
    }
    landingGear(pearl,wine);
    for(float s:{-1.f,1.f}) {
        rod({s*.29f,1.26f,2.33f},{s*.29f,1.26f,2.404f},.088f,rubber,16);
        rod({s*.68f,1.28f,-.38f},{s*.68f,1.28f,-.18f},.021f,chrome);
        rod({s*.51f,1.05f,1.77f},{s*.54f,.97f,1.6f},.047f,charcoal);
    }
    shell({1.41f,1.84f,-4.84f,-4.f,.32f},{1.5f,1.84f,-4.84f,-4.f,.32f},pearl,true);
    box(0,1.501f,-4.62f,3.44f,.014f,.026f,navy);
    shell({1.43f,.095f,-4.87f,-2.96f,.07f},{2.43f,.062f,-4.9f,-4.09f,.045f},wine,true);
    shell({2.43f,.062f,-4.9f,-4.09f,.045f},{2.53f,.06f,-4.9f,-4.18f,.045f},pearl);
    shell({2.53f,.06f,-4.9f,-4.18f,.045f},{2.71f,.05f,-4.91f,-4.36f,.04f},navy);
    box(0,2.73f,-4.75f,.065f,.06f,.1f,red);
    rlPushMatrix();
    rlTranslatef(0,1.25f,2.49f);
    rlRotatef(v.spin*RAD2DEG,0,0,1);
    for(int blade=0;blade<3;blade++) {
        DrawCylinderEx({0,.11f,0},{.08f,.89f,0},.075f,.045f,10,rubber);
        rod({.08f,.89f,0},{.09f,.97f,0},.046f,pearl);
        rlRotatef(120,0,0,1);
    }
    DrawCylinderEx({0,0,-.09f},{0,0,.34f},.19f,.026f,20,chrome);
    rlPopMatrix();
}
void hatch(const Vehicle& v) {
    constexpr Color paint{26,146,159,255},trim{15,97,115,255};
    Color tail=v.braking?Color{255,52,29,255}:red;
    shell({.19f,.79f,-1.91f,1.91f,.15f},{.43f,.85f,-1.98f,1.98f,.12f},trim,true);
    shell({.43f,.85f,-1.98f,1.98f,.12f},{.86f,.84f,-1.90f,1.86f,.15f},paint);
    shell({.86f,.84f,-1.90f,1.86f,.15f},{.95f,.81f,-1.84f,1.05f,.11f},paint);
    shell({.95f,.81f,-1.84f,1.05f,.11f},{1.44f,.68f,-1.47f,.42f,.10f},glass);
    shell({1.44f,.69f,-1.49f,.44f,.1f},{1.50f,.65f,-1.43f,.39f,.11f},paint);
    box(0,1.436f,-1.505f,1.29f,.055f,.18f,trim);
    box(0,.62f,1.955f,1.36f,.23f,.078f,rubber);
    for(int i=-2;i<=2;i++) box(0,.62f+i*.039f,1.997f,.8f,.014f,.012f,i==1?chrome:charcoal);
    rod({0,.635f,2.f},{0,.635f,2.018f},.064f,chrome,16);
    rod({0,.635f,2.018f},{0,.635f,2.022f},.042f,trim,16);
    box(0,.36f,1.975f,.93f,.11f,.04f,charcoal);
    // Recessed roof glass, hatch release and rear screen wiper.
    box(0,1.502f,-.185f,1.03f,.012f,.84f,rubber);
    box(0,1.51f,-.185f,.98f,.009f,.79f,glass);
    box(0,.63f,-1.957f,.36f,.058f,.032f,charcoal);
    rod({0,.962f,-1.85f},{.29f,1.066f,-1.782f},.014f,charcoal);
    rod({.02f,1.04f,-1.795f},{.56f,1.09f,-1.758f},.012f,rubber);
    for(float side:{-1.f,1.f}) {
        box(side*.816f,.235f,0,.093f,.09f,1.78f,charcoal);
        box(side*.61f,1.492f,-.52f,.024f,.017f,1.63f,trim);
        rod({side*.09f,.974f,1.035f},{side*.48f,1.026f,.971f},.012f,rubber);
        for(float end:{-1.f,1.f}) {
            wheel(side*.772f,.32f,end*1.27f,end>0?v.turn*.38f:0,v.spin,true);
            if(side>0) {
                box(0,.46f,1.965f*end,1.57f,.10f,.088f,charcoal);
                box(0,.47f,2.014f*end,.43f,.115f,.018f,chrome);
            }
            // Flared lip follows the wheel opening down to the sill.
            for(int i=-6;i<=6;i++) {
                float a=i*.29f;
                rlPushMatrix();
                rlTranslatef(side*.848f,.32f,end*1.27f);
                rlRotatef(a*RAD2DEG,1,0,0);
                box(0,.345f,0,.074f,.065f,.109f,charcoal);
                box(0,.387f,0,.054f,.028f,.118f,trim);
                rlPopMatrix();
            }
            box(side*.852f,.59f,end*.48f,.015f,.029f,.94f,trim);
            box(side*.844f,.824f,end*.55f-.39f,.024f,.03f,.15f,charcoal);
        }
        box(side*.554f,.684f,1.943f,.382f,.18f,.104f,charcoal);
        box(side*.526f,.69f,1.991f,.276f,.119f,.02f,lamp);
        box(side*.702f,.69f,1.991f,.054f,.119f,.021f,amber);
        box(side*.59f,.35f,1.966f,.22f,.099f,.055f,rubber);
        box(side*.59f,.35f,1.995f,.15f,.052f,.01f,chrome);
        box(side*.56f,.70f,-1.937f,.36f,.18f,.079f,tail);
        box(side*.424f,.66f,-1.98f,.062f,.036f,.015f,chrome);
        box(side*.56f,.66f,-1.978f,.31f,.036f,.012f,amber);
        box(side*.91f,.99f,.69f,.22f,.105f,.14f,trim);
        box(side*.91f,.99f,.615f,.16f,.07f,.012f,chrome);
        for(float z:{-1.70f,-.27f,.94f})
            rod({side*.802f,.94f,z},{side*.679f,1.45f,z>.5f?.32f:z<-1?-1.37f:z},
                z<-1?.093f:.042f,z==-.27f?rubber:paint);
        rod({side*.80f,.95f,-1.72f},{side*.80f,.95f,.94f},.022f,chrome);
        rod({side*.856f,.34f,-.27f},{side*.842f,.89f,-.27f},.009f,trim,6);
        rod({side*.57f,.947f,1.095f},{side*.50f,.871f,1.81f},.009f,trim,6);
    }
    box(0,1.41f,-1.55f,.54f,.032f,.034f,tail);
    box(0,.76f,-1.935f,.13f,.055f,.034f,chrome);
    rod({-.48f,.19f,-1.8f},{-.48f,.19f,-2.f},.047f,charcoal);
}
void trail(const Vehicle& v) {
    wheel(0,.29f,-.62f,0,v.spin,false);
    wheel(0,.29f,.62f,v.turn*.42f,v.spin,false);
    // Chain drive on the opposite side from the silencer.
    rod({.066f,.29f,-.62f},{.079f,.29f,-.62f},.112f,charcoal,20);
    rod({.079f,.29f,-.62f},{.084f,.29f,-.62f},.085f,chrome,20);
    rod({.08f,.4f,-.62f},{.08f,.43f,-.06f},.013f,rubber);
    rod({.08f,.18f,-.62f},{.08f,.32f,-.06f},.013f,rubber);
    rod({-.24f,1.18f,.46f},{.24f,1.18f,.46f},.018f,chrome);
    box(0,1.21f,.5f,.197f,.089f,.05f,rubber);
    rod({0,.981f,.195f},{0,1.008f,.195f},.046f,charcoal,16);
    box(0,.535f,-.876f,.164f,.087f,.021f,chrome);
    box(0,.459f,-.856f,.145f,.238f,.022f,rubber);
    for(float s:{-1.f,1.f}) {
        float x=.095f*s;
        // Round mirrors, levers and fork-mounted indicators.
        rod({s*.22f,1.18f,.46f},{s*.41f,1.37f,.49f},.011f,chrome);
        rod({s*.41f,1.37f,.49f},{s*.41f,1.37f,.525f},.075f,rubber,16);
        rod({s*.41f,1.37f,.483f},{s*.41f,1.37f,.49f},.064f,chrome,16);
        rod({s*.22f,1.18f,.46f},{s*.28f,1.2f,.545f},.011f,charcoal);
        rod({s*.28f,1.2f,.545f},{s*.4f,1.18f,.50f},.009f,chrome);
        for(float end:{-1.f,1.f}) {
            float y=end>0?.91f:.64f,z=end>0?.49f:-.81f;
            rod({s*.062f,y,z},{s*.18f,y,z},.015f,charcoal);
            rod({s*.18f,y,z-.035f},{s*.18f,y,z+.035f},.043f,rubber);
            rod({s*.18f,y,z+.035f*end},{s*.18f,y,z+.048f*end},.037f,amber);
        }
        for(int i=0;i<6;i++) {
            float y=.64f+i*.035f,z=.62f-(y-.29f)*.341f;
            rod({x,y,z},{x,y+.024f,z-.008f},.039f,rubber);
            rod({x,.46f+i*.032f,-.528f+i*.0175f},{x,.475f+i*.032f,-.52f+i*.0175f},.046f,chrome);
        }
        rod({x,.29f,.62f},{s*.131f,.29f,.62f},.019f,charcoal);
        rod({x,.29f,-.62f},{s*.131f,.29f,-.62f},.019f,charcoal);
        rod({x,.29f,-.62f},{x,.32f,0},.022f,charcoal);
        rod({x,.29f,-.62f},{x,.71f,-.39f},.024f,chrome);
        rod({x,.45f,-.54f},{x,.71f,-.39f},.037f,red);
        rod({x,.29f,.62f},{x,.92f,.405f},.021f,chrome);
        rod({x,.30f,.62f},{x,.62f,.51f},.031f,red);
        rod({x,.90f,.41f},{s*.24f,1.18f,.46f},.019f,chrome);
        rod({s*.24f,1.18f,.46f},{s*.385f,1.18f,.40f},.026f,rubber);
        rod({s*.10f,.63f,-.76f},{s*.10f,.72f,-.36f},.019f,red);
        rod({x,.33f,0},{x,.84f,.39f},.029f,red);
        rod({x,.68f,-.38f},{x,.83f,.38f},.046f,red);
        rod({x,.33f,0},{s*.26f,.33f,.015f},.025f,rubber);
        box(s*.132f,.72f,-.655f,.022f,.022f,.41f,red);
    }
    for(float z:{-.84f,-.74f,-.64f,-.54f,-.46f}) box(0,.72f,z,.264f,.022f,.022f,red);
    for(float z:{-.62f,.62f}) for(int i=-4;i<=4;i++) {
        rlPushMatrix();
        rlTranslatef(0,.29f,z);
        rlRotatef(i*13.f,1,0,0);
        box(0,.342f,0,.15f,.038f,.083f,red);
        rlPopMatrix();
    }
    shell({.4f,.112f,-.34f,-.08f,.035f},{.68f,.14f,-.415f,-.06f,.043f},red,true);
    for(float s:{-1.f,1.f}) {
        box(s*.134f,.615f,-.28f,.018f,.062f,.183f,chrome);
        box(s*.145f,.615f,-.28f,.008f,.028f,.148f,rubber);
    }
    rod({-.152f,.377f,-.045f},{.152f,.377f,-.045f},.144f,chrome,20);
    for(int i=0;i<7;i++) box(0,.423f+i*.031f,.132f,.216f,.019f,.192f,charcoal);
    rod({-.11f,.49f,.19f},{-.155f,.26f,.31f},.026f,chrome);
    rod({-.155f,.26f,.31f},{-.155f,.225f,-.43f},.029f,chrome);
    rod({-.155f,.225f,-.27f},{-.155f,.264f,-.90f},.059f,chrome);
    for(float z:{-.37f,-.78f}) {
        float y=.225f-(z+.27f)*.062f;
        rod({-.155f,y,z},{-.155f,y,z-.029f},.064f,charcoal);
    }
    rod({-.155f,.254f,-.74f},{-.095f,.345f,-.53f},.017f,charcoal);
    rod({-.155f,.264f,-.9f},{-.155f,.264f,-.915f},.036f,rubber);
    box(0,.757f,-.23f,.315f,.106f,.43f,rubber);
    box(0,.711f,-.23f,.318f,.021f,.434f,chrome);
    DrawSphereEx({0,.816f,.195f},.174f,12,20,chrome);
    shell({.693f,.116f,-.017f,.29f,.05f},{.82f,.166f,-.022f,.352f,.075f},chrome);
    shell({.82f,.166f,-.022f,.352f,.075f},{.928f,.115f,.04f,.315f,.07f},chrome);
    for(float s:{-1.f,1.f}) {
        box(s*.158f,.797f,.092f,.028f,.117f,.154f,rubber);
        box(s*.168f,.831f,.238f,.015f,.055f,.082f,red);
    }
    rod({0,.909f,.394f},{0,.909f,.555f},.107f,red,20);
    rod({0,.909f,.55f},{0,.909f,.579f},.106f,chrome,20);
    rod({0,.909f,.58f},{0,.909f,.597f},.088f,lamp,20);
    box(0,.618f,-.861f,.151f,.103f,.065f,charcoal);
    box(0,.618f,-.897f,.129f,.087f,.022f,v.braking?Color{255,70,50,255}:red);
}
}

namespace {
Camera3D vehicleSeat(const Vehicle& v,float yaw,float tilt) {
    Vector3 eye=v.plane()?Vector3{0,1.77f,.14f}:
                v.car()?Vector3{.29f,1.245f,-.17f}:Vector3{0,1.56f,-.24f};
    float a=tilt-(v.plane()?.14f:v.car()?.15f:.18f);
    Vector3 forward{sinf(yaw)*cosf(a),sinf(a),cosf(yaw)*cosf(a)};
    return {eye,Vector3Add(eye,forward),{0,1,0},68,CAMERA_PERSPECTIVE};
}

Quaternion attitude(const Vehicle& v) {
    return QuaternionMultiply(QuaternionFromAxisAngle({0,1,0},v.yaw),
           QuaternionMultiply(QuaternionFromAxisAngle({1,0,0},v.pitch),
                              QuaternionFromAxisAngle({0,0,1},v.roll+v.bank-v.lean)));
}

void dial(int x,float value,float limit,const char* units,bool estimated=false) {
    constexpr Color amber{255,186,61,255};
    DrawCircle(x,198,175,BLACK);
    DrawCircle(x,198,165,rubber);
    auto mark=[&](float fraction,float radius) {
        float angle=(fraction*260-220)*DEG2RAD;
        return Vector2{x+radius*cosf(angle),198+radius*sinf(angle)};
    };
    for(int i=0;i<=40;i++)
        DrawLineEx(mark(i/40.f,155),mark(i/40.f,i%5?143:128),i%5?3.f:6.f,chrome);
    DrawLineEx(mark(value/limit,-16),mark(value/limit,144),8,amber);
    DrawCircle(x,198,13,chrome);
    auto number=TextFormat(estimated?"~%.0f":"%.0f",value);
    DrawRectangle(x-95,222,190,70,BLACK);
    DrawText(number,x-MeasureText(number,60)/2,226,60,RAYWHITE);
    DrawText(units,x-MeasureText(units,32)/2,302,32,chrome);
}
}

Camera3D Cockpit::camera(const Vehicle& v) const {
    Camera3D cam=vehicleSeat(v,yaw,tilt);
    Quaternion q=attitude(v);
    auto rotate=[&](Vector3 p){ return Vector3RotateByQuaternion(p,q); };
    Vector3 forward=rotate(Vector3Subtract(cam.target,cam.position));
    // Match the airborne pivot in Vehicle::beginDraw, including inverted flight.
    float pivot=v.altitude>0?1.35f:0.f;
    cam.position.y-=pivot;
    cam.position=Vector3Add({v.centre.x,v.height+pivot,v.centre.z},rotate(cam.position));
    cam.target=Vector3Add(cam.position,Vector3Scale(forward,100.f));
    cam.up=rotate(cam.up);
    return cam;
}

void Cockpit::instruments(const Vehicle& v,bool estimated) {
    int width=v.plane()?1440:480;
    if(panel.texture.width!=width) {
        close();
        panel=LoadRenderTexture(width,v.plane()?400:180);
        SetTextureFilter(panel.texture,TEXTURE_FILTER_BILINEAR);
    }
    BeginTextureMode(panel);
    if(!v.plane()) {
        ClearBackground({9,21,27,255});
        Color accent=v.braking?Color{255,109,71,255}:Color{80,235,202,255};
        float speed=abs(v.speed);
        for(int i=0;i<22;i++) DrawRectangle(22+i*20,16,15,14,
            i* (v.car()?21.f:15.f)<speed*22?accent:charcoal);
        DrawText(v.speed<0?"R":"D",32,70,62,accent);
        auto digits=TextFormat("%.0f",speed*3.6f);
        DrawText(digits,286-MeasureText(digits,112),44,112,RAYWHITE);
        DrawText("KM/H",313,90,42,chrome);
        EndTextureMode();
        return;
    }
    ClearBackground({44,54,64,255});
    for(int x:{50,1390}) {
        for(int y:{45,350}) {
            DrawCircle(x,y,12,chrome);
            DrawLine(x-6,y-6,x+6,y+6,BLACK);
        }
        for(int i=0;i<7;i++) DrawRectangle(x-38,114+i*24,76,12,rubber);
    }
    dial(330,v.speed*3.6f,240,"KM/H");
    dial(1110,v.altitude,Vehicle::ceiling,"M AGL",estimated);
    // Project world up into the aircraft frame to keep the horizon continuous through loops.
    Vector3 up=Vector3RotateByQuaternion({0,1,0},QuaternionInvert(attitude(v)));
    DrawCircle(720,198,180,BLACK);
    rlPushMatrix();
    rlTranslatef(720,198,0);
    rlRotatef(-atan2f(up.x,up.y)*RAD2DEG,0,0,1);
    float horizon=clamp(up.z*330,-164.f,164.f);
    DrawCircle(0,0,165,{69,152,203,255});
    constexpr Color earth{156,93,53,255};
    float angle=acosf(horizon/165)*RAD2DEG;
    DrawCircleSector({0,0},165,90-angle,90+angle,64,earth);
    float half=sqrtf(165*165-horizon*horizon);
    Vector2 a{-half,horizon},b{half,horizon};
    if(horizon<0) DrawTriangle({0,0},b,a,earth);
    else DrawTriangle({0,0},a,b,{69,152,203,255});
    DrawLineEx(a,b,5,WHITE);
    rlPopMatrix();
    for(int sign:{-1,1}) DrawRectangle(720+sign*80-50,192,100,12,GOLD);
    DrawCircle(720,198,10,GOLD);
    EndTextureMode();
}

namespace {
void displayPanel(Texture2D display,float x,float y,float z,float w,float h) {
    rlSetTexture(display.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    rlTexCoord2f(0,1); rlVertex3f(x+w,y+h,z);
    rlTexCoord2f(0,0); rlVertex3f(x+w,y-h,z);
    rlTexCoord2f(1,0); rlVertex3f(x-w,y-h,z);
    rlTexCoord2f(1,1); rlVertex3f(x-w,y+h,z);
    rlEnd();
    rlSetTexture(0);
}

void driverView(const Vehicle& v,Texture2D display) {
    constexpr Color paint{26,146,159,255},trim{15,97,115,255};
    shell({.86f,.84f,.78f,1.86f,.15f},{.95f,.81f,.75f,1.05f,.11f},paint);
    box(0,1.45f,0,1.4f,.065f,.82f,charcoal);
    rod({-.68f,1.426f,.4f},{.68f,1.426f,.4f},.032f,rubber);
    for(float s:{-1.f,1.f}) {
        rod({s*.802f,.94f,.94f},{s*.679f,1.45f,.32f},.049f,charcoal);
        rod({s*.784f,.94f,.91f},{s*.661f,1.45f,.29f},.025f,rubber);
        box(s*.79f,.73f,0,.11f,.45f,1.92f,rubber);
        box(s*.738f,.91f,0,.016f,.015f,1.86f,paint);
        box(s*.91f,.99f,.69f,.22f,.105f,.14f,trim);
        box(s*.91f,.99f,.615f,.16f,.07f,.012f,chrome);
        rod({s*.57f,.947f,1.095f},{s*.50f,.871f,1.81f},.009f,trim,6);
    }
    box(0,.74f,.72f,1.56f,.49f,.52f,charcoal);
    box(0,.968f,.72f,1.56f,.06f,.56f,rubber);
    box(0,.872f,.451f,1.54f,.018f,.025f,paint);
    for(int i=0;i<5;i++) box(-.16f,.923f-i*.018f,.44f,.32f,.011f,.03f,rubber);
    box(.29f,1.014f,.571f,.30f,.123f,.12f,rubber);
    displayPanel(display,.29f,1.021f,.51f,.127f,.048f);
    // Steering wheel and centre mark rotate with the front wheels.
    rlPushMatrix();
    rlTranslatef(.29f,.825f,.29f);
    rlRotatef(18,1,0,0);
    rlRotatef(-110*v.turn,0,0,1);
    for(int i=0;i<40;i++) {
        rod({0,.176f,0},{.0275f,.174f,0},.018f,i==0 || i==39?paint:rubber);
        rlRotatef(9,0,0,1);
    }
    box(0,0,0,.348f,.052f,.032f,charcoal);
    box(0,-.095f,0,.05f,.155f,.028f,charcoal);
    rod({0,0,-.035f},{0,0,.04f},.076f,rubber,24);
    rod({0,0,-.037f},{0,0,-.036f},.033f,chrome,16);
    rod({0,0,-.039f},{0,0,-.038f},.027f,trim,16);
    rlPopMatrix();
}

void riderView(const Vehicle& v,Texture2D display) {
    rlPushMatrix();
    rlTranslatef(0,1.18f,.46f);
    rlRotatef(v.turn*.42f*RAD2DEG,0,1,0);
    rod({-.24f,0,0},{.24f,0,0},.018f,chrome);
    for(float s:{-1.f,1.f}) {
        rod({s*.095f,-.28f,-.05f},{s*.24f,0,0},.019f,chrome);
        rod({s*.24f,0,0},{s*.385f,0,-.06f},.026f,rubber);
        box(s*.215f,0,0,.065f,.073f,.062f,charcoal);
        box(s*.215f,.02f,-.034f,.036f,.018f,.014f,red);
        rod({s*.23f,.018f,.02f},{s*.29f,.02f,.07f},.009f,charcoal);
        rod({s*.29f,.02f,.07f},{s*.393f,.01f,.022f},.008f,chrome);
        rod({s*.08f,-.07f,0},{s*.08f,.015f,0},.024f,rubber);
        // The rider grips the bars throughout the steering travel.
        Vector3 wrist{s*.333f,-.02f,-.105f};
        rod({s*.405f,-.17f,-.34f},wrist,.048f,rubber);
        rod({s*.339f,-.035f,-.13f},wrist,.052f,charcoal);
        rod(wrist,{s*.31f,.018f,-.032f},.047f,rubber);
        for(int i=0;i<4;i++) {
            float x=s*(.277f+i*.022f);
            rod({x,.044f,-.051f},{x,.032f,.006f-i*.009f},.013f,charcoal);
        }
    }
    rlTranslatef(0,.042f,.04f);
    rlRotatef(25,1,0,0);
    box(0,0,0,.197f,.089f,.05f,rubber);
    box(0,.046f,0,.192f,.008f,.05f,red);
    displayPanel(display,0,0,-.026f,.087f,.033f);
    rlPopMatrix();
    DrawSphereEx({0,.816f,.195f},.174f,12,20,chrome);
}
}

void Cockpit::draw(const Vehicle& v) const {
    // Keep close surfaces in aircraft coordinates to avoid jitter far from the map origin.
    BeginMode3D(vehicleSeat(v,yaw,tilt));
    if(!v.plane()) {
        if(v.car()) driverView(v,panel.texture);
        else riderView(v,panel.texture);
        EndMode3D();
        return;
    }
    bool cessna=v.kind==Ride::Cessna400;
    if(cessna) cessna400(v,true);
    else lightPlane(v,true);
    box(0,1.37f,.88f,1.26f,.37f,.15f,rubber);
    box(0,1.56f,.88f,1.3f,.04f,.22f,charcoal);
    rod({-.65f,1.55f,.77f},{.65f,1.55f,.77f},.02f,rubber);
    for(float s:{-1.f,1.f}) {
        if(!cessna) rod({s*.60f,1.4f,1.08f},{s*.52f,2.08f,.56f},.041f,rubber);
        box(s*.615f,1.42f,.25f,.08f,.12f,1.6f,rubber);
    }
    box(0,2.04f,.39f,1.15f,.04f,.56f,charcoal);
    // Leave room for the fixed-size radar on narrow windows.
    float clearance=GetScreenWidth()*.5f-208;
    float shift=clamp(clearance*1.05f/GetScreenHeight()-.43f,-.08f,0.f);
    displayPanel(panel.texture,-shift,1.3915f,.8f,.535f,.1485f);
    EndMode3D();
}

void Cockpit::close() {
    if(panel.id) UnloadRenderTexture(panel);
    panel={};
}

void Vehicle::beginDraw() const {
    rlPushMatrix();
    rlTranslatef(centre.x,height,centre.z);
    // Rotate airborne aircraft around the fuselage, not the wheel contact point.
    float pivot=plane() && altitude>0?1.35f:0.f;
    rlTranslatef(0,pivot,0);
    rlRotatef(yaw*RAD2DEG,0,1,0);
    rlRotatef(pitch*RAD2DEG,1,0,0);
    rlRotatef((roll+bank-lean)*RAD2DEG,0,0,1);
    rlTranslatef(0,-pivot,0);
    if(kind==Ride::Cessna400) cessna400(*this);
    else if(plane()) lightPlane(*this);
    else if(car()) hatch(*this);
    else trail(*this);
}

bool RoadCircuit::generate(const MapStream& map,int seed) {
    path.clear();
    const auto& world=map.active();
    // Mapped ways share junction nodes. Never connect a bridge to the street below it.
    std::map<pair<int,int>,int> nodes;
    Path points;
    vector<vector<int>> links;
    auto node=[&](Point p) {
        if(abs(p.x)>limit-6 || abs(p.z)>limit-6) return -1;
        auto [it,added]=nodes.emplace(make_pair(lround(p.x*10),lround(p.z*10)),int(points.size()));
        if(added) { points.push_back(p); links.emplace_back(); }
        return it->second;
    };
    auto connect=[&](int a,int b) {
        if(a<0 || b<0 || a==b || find(links[a].begin(),links[a].end(),b)!=links[a].end()) return;
        links[a].push_back(b);
        links[b].push_back(a);
    };
    for(auto& road:world.roads) {
        if(!road.raceable || road.width<4 || road.runway || road.taxiway) continue;
        for(size_t i=1;i<road.path.size();i++) {
            Point a=road.path[i-1],d=road.path[i]-a;
            // The offline district stores each grid street as one unsplit line.
            vector<float> cuts{0,1};
            if(!world.geographic) for(auto& other:world.roads) {
                if(!other.raceable || other.runway || other.taxiway || other.width<4) continue;
                for(size_t j=1;j<other.path.size();j++) {
                    Point b=other.path[j-1],e=other.path[j]-b;
                    auto cross=[](Point p,Point q){ return p.x*q.z-p.z*q.x; };
                    float det=cross(d,e);
                    if(abs(det)<.001f) continue;
                    float t=cross(b-a,e)/det,u=cross(b-a,d)/det;
                    if(t>0 && t<1 && u>=0 && u<=1) cuts.push_back(t);
                }
            }
            sort(cuts.begin(),cuts.end());
            int last=node(a);
            for(size_t j=1;j<cuts.size();j++) {
                int next=node(a+d*cuts[j]);
                connect(last,next);
                last=next;
            }
        }
    }
    if(points.size()<3) return false;
    mt19937 random(seed);
    vector<int> order;
    for(int i=0;i<int(points.size());i++) order.push_back(i);
    vector<pair<float,vector<int>>> candidates;
    // Every non-tree edge closes a simple loop through the common ancestor.
    for(int pass=0;pass<8 && candidates.size()<1024;pass++) {
        shuffle(order.begin(),order.end(),random);
        for(auto& neighbours:links) shuffle(neighbours.begin(),neighbours.end(),random);
        vector<int> parent(points.size(),-1),depth(points.size());
        for(int root:order) {
            if(parent[root]>=0) continue;
            parent[root]=root;
            vector<int> queue{root};
            for(size_t j=0;j<queue.size();j++) {
                int a=queue[j];
                for(int b:links[a]) {
                    if(parent[b]<0) {
                        parent[b]=a;
                        depth[b]=depth[a]+1;
                        queue.push_back(b);
                        continue;
                    }
                    if(a>=b || parent[a]==b || parent[b]==a || candidates.size()>=1024) continue;
                    vector<int> left,right;
                    int u=a,v=b;
                    while(u!=v && left.size()+right.size()<600) {
                        if(depth[u]>=depth[v]) { left.push_back(u); u=parent[u]; }
                        else { right.push_back(v); v=parent[v]; }
                    }
                    if(u!=v) continue;
                    left.push_back(u);
                    left.insert(left.end(),right.rbegin(),right.rend());
                    float metres=0,area=0;
                    Point prev=points[left.back()];
                    for(int k:left) {
                        Point p=points[k];
                        metres+=norm(p-prev);
                        area+=p.x*prev.z-p.z*prev.x;
                        prev=p;
                    }
                    if(metres<110 || metres>1650 || abs(area)<700) continue;
                    float rank=abs(metres-850)+float(random()%220)-abs(area)/500;
                    candidates.emplace_back(rank,move(left));
                }
            }
        }
    }
    TraceLog(LOG_INFO,"Road graph: %d nodes, %d candidates",int(points.size()),int(candidates.size()));
    sort(candidates.begin(),candidates.end());
    // Validate against the same terrain, buildings, water and trees as driving.
    Vehicle car,bike;
    car.kind=Ride::Hatchback;
    bike.kind=Ride::Trail;
    int attempts=0;
    for(auto& candidate:candidates) {
        if(++attempts>64) break;
        Path loop;
        for(int i:candidate.second) loop.push_back(points[i]);
        if(random()%2) reverse(loop.begin(),loop.end());
        loop.push_back(loop.front());
        vector<float> distances{0};
        for(size_t i=1;i<loop.size();i++) distances.push_back(distances.back()+norm(loop[i]-loop[i-1]));
        float total=distances.back();
        int samples=int(roundf(total/18))*stride;
        float step=total/samples;
        auto sample=[&](float s) {
            s=fmodf(s+total,total);
            int i=int(upper_bound(distances.begin(),distances.end(),s)-distances.begin());
            i=clamp(i,1,int(loop.size())-1);
            return loop[i-1]+(loop[i]-loop[i-1])*((s-distances[i-1])/(distances[i]-distances[i-1]));
        };
        RoadCircuit trial;
        for(int i=0;i<samples;i++) {
            float s=i*step;
            trial.path.push_back(sample(s)*.5f+(sample(s-4)+sample(s+4))*.25f);
        }
        int start=-1;
        bool valid=true;
        for(int i=0;i<samples;i++) {
            Point p=trial.at(i),f=trial.direction(i);
            float yaw=atan2f(f.x,f.z);
            if(norm(p-trial.at(i+1))<1.6f || dot(f,trial.direction(i+1))<.45f ||
               !car.fits(map,p,yaw,{}) || !bike.fits(map,p,yaw,{}) ||
               !map.clearPath(p,trial.at(i+1),1.2f)) { valid=false; break; }
            if(start<0 && norm(trial.at(i+4)-trial.at(i-7))>step*10.7f) start=i;
        }
        if(valid) {
            if(start<0) start=0;
            rotate(trial.path.begin(),trial.path.begin()+start,trial.path.end());
            path=move(trial.path);
            return true;
        }
    }
    return false;
}

void RoadCircuit::testLap(MapStream& streets) const {
    for(Ride kind:{Ride::Hatchback,Ride::Trail}) {
        FlightGame race;
        race.start(AirMode::Street,42,0);
        race.road=*this;
        race.time=0;
        Point p=at(0),d=direction(0);
        Vehicle v;
        v.kind=kind;
        v.mounted=true;
        v.yaw=atan2f(d.x,d.z);
        v.ground(streets,p);
        int nearest=0;
        for(int step=0;step<12000 && race.winner<0;step++) {
            if(norm(at(nearest+1)-p)<norm(at(nearest)-p)) nearest++;
            Point to=at(nearest+2)-p;
            float error=remainderf(atan2f(to.x,to.z)-v.yaw,2*PI);
            v.drive(streets,p,v.speed<5?1:0,clamp(error*1.9f,-1.f,1.f),false,.05f,{});
            race.planes[0]={{p.x,0,p.z},{},true};
            race.advance(.05f,false);
        }
        if(race.winner!=0) throw runtime_error("Road lap stopped after gate "+to_string(race.pilots[0].score));
    }
}

void testVehicles() {
    {
        MapStream streets(demo());
        RoadCircuit course;
        if(!course.generate(streets,42)) throw runtime_error("No offline road circuit");
        Point before=course.at(5),after=course.at(7);
        if(course.crossed(1,{after.x,0,after.z},{before.x,0,before.z}))
            throw runtime_error("Reverse road gate counted");
        course.testLap(streets);
        World empty=demo();
        empty.roads.resize(1);
        if(course.generate(MapStream(move(empty)),42)) throw runtime_error("Open road accepted as loop");
    }
    {
        auto check=[](bool ok){ if(!ok) throw runtime_error("Flight game regression"); };
        FlightGame f;
        f.start(AirMode::Race,56312,650);
        f.planes[0]=f.spawn(0);
        f.advance(.05f,true);
        check(f.time==-3);
        f.time=0;
        for(int i=1;i<=FlightGame::gates;i++) {
            auto c=f.gate(i),n=f.normal(i);
            check(!f.crossed(i,Vector3Add(c,n),Vector3Subtract(c,n)));
            auto high=Vector3Add(c,{0,60,0});
            check(!f.crossed(i,Vector3Subtract(high,n),Vector3Add(high,n)));
            f.planes[0].position=Vector3Subtract(c,n);
            f.advance(.05f,false);
            f.planes[0].position=Vector3Add(c,n);
            f.advance(.05f,false);
            check(f.pilots[0].score==i);
        }
        check(f.winner==0 && Vector3Distance(f.gate(0),f.gate(f.gates))<.01f);
        // Fly complete courses using normal steering and section rebasing.
        for(int seed:{1,382956,7549201}) {
            MapStream course(World{});
            f.start(AirMode::Race,seed,500);
            f.time=0;
            auto start=f.spawn(0);
            Vehicle plane;
            plane.kind=Ride::Plane;
            plane.mounted=true;
            plane.speed=42;
            plane.height=plane.altitude=f.base;
            plane.yaw=atan2f(start.nose.x,start.nose.z);
            Point p{start.position.x,start.position.z};
            course.recenter(p,true);
            for(int frame=0;frame<3600 && f.winner<0;frame++) {
                auto goal=f.gate(f.pilots[0].score+1);
                Point d=Point{goal.x,goal.z}-(p+course.origin());
                float angle=remainderf(atan2f(d.x,d.z)-plane.yaw,2*PI);
                plane.fly(course,p,0,clamp(angle*3,-1.f,1.f),0,false,.025f,{});
                Point world=p+course.origin();
                f.planes[0]={{world.x,plane.height,world.z},{},true};
                f.advance(.025f,false);
            }
            check(f.winner==0);
        }
        f.start(AirMode::Dogfight,42,500);
        f.planes[0]=f.spawn(0);
        f.planes[1]=f.spawn(1);
        f.time=0;
        ++f.planes[0].trigger;
        f.advance(.2f,true);
        check(f.pilots[1].health==3);
        f.planes[1].position.x=f.planes[0].position.x;
        for(int kill=0;kill<3;kill++) {
            for(int hit=0;hit<3;hit++) {
                ++f.planes[0].trigger;
                f.advance(.2f,true);
            }
            check(f.pilots[0].score==kill+1 && f.pilots[1].health==3);
            ++f.planes[0].trigger;
            f.advance(.2f,true);
            check(f.pilots[1].health==3);
            f.advance(3,true);
        }
        check(f.winner==0);
    }
    {
        auto check=[](bool ok){ if(!ok) throw runtime_error("Airport flight regression"); };
        Cockpit seat;
        seat.tilt=.14f;
        Vehicle aircraft;
        aircraft.kind=Ride::Plane;
        aircraft.altitude=aircraft.height=100;
        aircraft.yaw=PI/2;
        auto cam=seat.camera(aircraft);
        check(cam.target.x>99 && abs(cam.position.y-101.77f)<.001f);
        aircraft.roll=PI;
        cam=seat.camera(aircraft);
        check(cam.up.y<-.999f && abs(cam.position.y-100.93f)<.001f);
        aircraft.pitch=-PI/2;
        cam=seat.camera(aircraft);
        check(cam.target.y-cam.position.y>99 && abs(cam.up.x)>.999f);
        World strip;
        strip.roads.push_back({{{0,-250},{0,250}},30,Finish::Asphalt,true});
        MapStream field(move(strip));
        auto parked=airportPlane(field);
        check(parked && parked->plane() && parked->nearby(parked->centre+Point{2,0}));
        auto cessna=airportPlane(field,Ride::Cessna400,parked->centre);
        check(cessna && cessna->kind==Ride::Cessna400 && norm(cessna->centre-parked->centre)>=12);
        check(!parked->blocks(cessna->centre) && !cessna->blocks(parked->centre));
        Vehicle v=*parked;
        Point p=v.centre;
        v.mounted=true;
        Point cabinet{3.1f,1.3f};
        for(int i=0;i<60;i++) v.fly(field,p,1,0,1,false,.05f,cabinet);
        check(v.altitude==0 && v.speed>14);
        for(int i=0;i<40;i++) v.fly(field,p,1,0,1,false,.05f,cabinet);
        check(v.altitude>5 && v.pitch<0 && !v.park(field,p,{}));
        float held=v.pitch;
        v.fly(field,p,0,1,0,false,.05f,{});
        check(v.yaw>0 && v.bank<0 && v.pitch==held);
        // Establish a shallow approach and hold it through touchdown.
        for(int i=0;i<105;i++) v.fly(field,p,0,0,i<51?-1:0,false,.05f,{});
        check(v.altitude==0 && !v.park(field,p,{}));
        for(int i=0;i<45;i++) v.fly(field,p,0,0,0,true,.05f,{});
        check(v.park(field,p,{}) && v.nearby(p) && !v.blocks(p));
        v.mounted=true;
        // At 30 degrees exactly half the airspeed is vertical. Test both
        // directions and verify that changing speed keeps the selected angle.
        v.altitude=v.height=100;
        v.yaw=0;
        v.speed=30;
        p={};
        for(int i=0;i<30;i++) v.fly(field,p,0,0,1,false,.05f,{});
        check(abs(v.pitch+30*DEG2RAD)<.00001f);
        auto cruise=[&](float speed,float rise) {
            v.speed=speed;
            Point before=p;
            float y=v.height,angle=v.pitch;
            for(int i=0;i<20;i++) v.fly(field,p,0,0,0,false,.05f,{});
            check(v.pitch==angle && abs(v.height-y-rise)<.001f);
            check(abs(norm(p-before)-speed*cosf(angle))<.001f);
        };
        cruise(30,15);
        cruise(20,10);
        for(int i=0;i<30;i++) v.fly(field,p,0,0,-1,false,.05f,{});
        check(v.pitch==0);
        cruise(20,0);
        for(int i=0;i<30;i++) v.fly(field,p,0,0,-1,false,.05f,{});
        cruise(30,-15);
        v.altitude=v.height=Vehicle::ceiling-.1f;
        v.pitch=-10*DEG2RAD;
        v.speed=30;
        v.fly(field,p,0,0,0,false,.05f,{});
        check(v.altitude==Vehicle::ceiling && v.pitch==0);
        // Full loops in both directions, passing through vertical and inverted
        // flight without losing speed or reversing the elevator.
        for(float direction:{-1.f,1.f}) {
            Vehicle stunt;
            stunt.kind=Ride::Plane;
            stunt.mounted=true;
            stunt.altitude=stunt.height=1000;
            stunt.speed=Vehicle::maxAirspeed;
            Point pos{};
            for(int i=1;i<=360;i++) {
                stunt.fly(field,pos,1,0,direction,false,.05f,{});
                if(i==90) check(abs(sinf(stunt.pitch)+direction)<.001f);
                if(i==180) check(stunt.forward().z<-.999f && (stunt.height-1000)*direction>350);
            }
            check(norm(pos)<.02f && abs(stunt.height-1000)<.02f && abs(stunt.pitch)<.001f);
            for(int i=1;i<=60;i++) {
                stunt.fly(field,pos,1,0,0,false,.05f,{},direction);
                if(i==15) check(abs(stunt.roll-direction*PI/2)<.001f);
                if(i==30) check(cosf(stunt.roll)<-.999f);
            }
            check(abs(stunt.roll)<.001f && abs(stunt.height-1000)<.02f);
            check(abs(pos.z-3*Vehicle::maxAirspeed)<.02f);
            // Pulling up with the wings vertical bends the path sideways.
            stunt.roll=direction*PI/2;
            stunt.fly(field,pos,0,0,1,false,.05f,{});
            check(stunt.forward().x*direction<-.01f && abs(stunt.pitch)<.001f);
            // A barrel roll should climb, move laterally, and return close
            // to level with the nose still pointing along the original course.
            stunt.pitch=stunt.roll=stunt.yaw=0;
            pos={};
            for(int i=1;i<=180;i++) {
                stunt.fly(field,pos,1,0,1,false,1.f/60,{},direction);
                if(i==90) check(stunt.height>1005 && cosf(stunt.roll)<-.98f);
            }
            check(pos.x*direction<-10 && stunt.forward().z>.99f &&
                  abs(stunt.roll)<.12f && abs(stunt.height-1000)<1);
        }
        {
            Vehicle fast;
            fast.kind=Ride::Plane;
            fast.mounted=true;
            fast.altitude=fast.height=100;
            fast.speed=18;
            Point pos{0,-220};
            for(int i=0;i<200;i++) fast.fly(field,pos,1,0,0,false,.05f,{});
            check(abs(fast.speed*3.6f-230)<.001f);
            fast.roll=PI;
            fast.altitude=fast.height=.1f;
            fast.pitch=.1f;
            fast.fly(field,pos,0,0,0,false,.05f,{});
            check(fast.mounted && fast.altitude>0 && cosf(fast.roll)<0);
        }
        v.altitude=v.height=60;
        v.speed=30;
        v.yaw=PI/2;
        p={243,0};
        for(int i=0;i<8;i++) v.fly(field,p,0,0,0,false,.05f,{});
        check(field.origin().x==500 && !field.contains(p) && !field.canEnter(p));
        check(abs(p.x+245)<.01f && v.speed==30 && v.altitude==60);
        v.yaw=-PI/2;
        for(int i=0;i<8;i++) v.fly(field,p,0,0,0,false,.05f,{});
        check(field.origin().x==0 && abs(p.x-243)<.01f && v.altitude==60);
        v.yaw=PI/2;
        v.altitude=v.height=0;
        v.fly(field,p,0,0,0,false,.05f,{});
        check(p.x==243 && v.speed==0);
        v.altitude=v.height=60;
        v.speed=30;
        field.update(p,1);
        while(field.busy()) {
            this_thread::sleep_for(chrono::milliseconds(2));
            field.update(p,1,true);
        }
        for(int i=0;i<8;i++) v.fly(field,p,0,0,0,false,.05f,{});
        check(field.origin().x==500 && p.x<0 && v.altitude==60);
        v.yaw=-PI/2;
        for(int i=0;i<8;i++) v.fly(field,p,0,0,0,false,.05f,{});
        check(field.origin().x==0 && abs(p.x-243)<.01f && v.altitude==60);
        // Outrun several downloads, descend and let detail catch up in place.
        v.yaw=PI/2;
        float expected=243;
        for(int i=0;i<800;i++) {
            v.fly(field,p,0,0,i>=400 && i<430?-1:0,false,.05f,{});
            expected+=1.5f*cosf(v.pitch);
        }
        check(field.origin().x==1500 && !field.contains(p) && v.mounted && v.altitude>0);
        check(abs(field.origin().x+p.x-expected)<.05f);
        field.update(p,2,false,{},v.forward());
        while(field.busy()) {
            this_thread::sleep_for(chrono::milliseconds(2));
            field.update(p,2,true,{},v.forward());
        }
        check(field.contains(p) && field.sections().size()==1);
        field.returnToStart(p);
        check(airportPlane(field).has_value());
        World lake;
        lake.spawn={40,12};
        Area water;
        water.lo={-20,-20}; water.hi={20,20};
        water.triangles.push_back({water.lo,{20,-20},{0,20}});
        lake.water.push_back(water);
        field.reset(move(lake));
        p={};
        v.altitude=v.height=.5f;
        v.pitch=10*DEG2RAD;
        v.fly(field,p,0,0,0,false,.05f,{});
        check(v.mounted && v.altitude>0);
        v.fly(field,p,0,0,0,false,.05f,{});
        check(!v.mounted && v.kind==Ride::Foot && p.x==40 && p.z==12);
    }
    MapStream map(demo());
    for(auto type:{Ride::Hatchback,Ride::Trail}) {
        auto check=[](bool ok){ if(!ok) throw runtime_error("Lobby vehicle regression"); };
        Point p{};
        Vehicle v;
        check(v.mount(type,map,p,{0,1},{}));
        Cockpit seat;
        auto cam=seat.camera(v);
        check(abs(cam.position.y-v.height-(v.car()?1.245f:1.56f))<.001f);
        check(cam.target.z>cam.position.z+95);
        seat.yaw=PI/3;
        check(seat.camera(v).target.x>cam.position.x+80);
        for(int i=0;i<40;i++) v.drive(map,p,1,0,false,.025f,{});
        check(p.z>1 && v.speed>3 && !v.park(map,p,{}));
        v.drive(map,p,1,1,false,.05f,{});
        check(v.yaw>0);
        for(int i=0;i<20;i++) v.drive(map,p,0,0,true,.05f,{});
        check(v.speed==0 && v.park(map,p,{}) && v.nearby(p) && !v.blocks(p) && v.blocks(v.centre));
        check(!v.fits(map,{},0,Point{}));
        check(!v.fits(map,{10,10},0,{}));
        check(!v.fits(map,{23,-28},0,{}));
        Point wall{11,2};
        Vehicle collision;
        check(collision.mount(type,map,wall,{0,1},{}));
        for(int i=0;i<60;i++) collision.drive(map,wall,1,0,false,.05f,{});
        check(wall.z>2 && wall.z<7 && collision.speed==0);
        check(!v.fits(map,{0,249.8f},0,{}));
        p={0,245};
        check(v.mount(type,map,p,{0,1},{}));
        for(int i=0;i<80;i++) v.drive(map,p,1,0,false,.05f,{});
        check(p.z<250 && v.speed==0);
        for(int i=0;i<15;i++) v.drive(map,p,-1,0,false,.05f,{});
        check(v.speed<0 && p.z<248);
    }
}
