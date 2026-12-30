#include "vehicle.h"
#include "streaming.h"
#include <raylib.h>
#include <rlgl.h>
#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

using namespace std;
namespace {
Point heading(float yaw) { return {sinf(yaw),cosf(yaw)}; }
Point lateral(Point f) { return {f.z,-f.x}; }
float norm(Point d) { return hypotf(d.x,d.z); }
float dot(Point a,Point b) { return a.x*b.x+a.z*b.z; }
float approach(float a,float b,float step) { return a+clamp(b-a,-step,step); }
}

Point Vehicle::forward() const { return heading(yaw); }
bool Vehicle::nearby(Point p) const {
    return !mounted && kind!=Ride::Foot && norm(centre-p)<(car()?3.1f:2.f);
}
bool Vehicle::blocks(Point p) const {
    auto d=p-centre,f=forward();
    return !mounted && kind!=Ride::Foot && abs(dot(d,f))<(car()?2.32f:1.26f) &&
           abs(dot(d,lateral(f)))<(car()?1.13f:.63f);
}
bool Vehicle::fits(const MapStream& map,Point p,float angle,optional<Point> cabinet) const {
    auto f=heading(angle),s=lateral(f);
    float half=car()?1.98f:.97f,width=car()?.88f:.34f;
    if(cabinet && abs(dot(*cabinet-p,f))<half+.55f && abs(dot(*cabinet-p,s))<width+.55f) return false;
    if(!map.canEnter(p)) return false;
    if(abs(map.height(p+s*width)-map.height(p-s*width))>width) return false;
    for(int i=-1;i<=1;i++) {
        Point mid=p+s*(width*i),a=mid-f*half,b=mid+f*half;
        if(!map.canEnter(a) || !map.canEnter(b) || !map.clearPath(a,b,.3f)) return false;
        if(abs(map.height(a)-map.height(b))>half*1.1f) return false;
    }
    return true;
}
bool Vehicle::mount(Ride type,const MapStream& map,Point& p,Point direction,optional<Point> cabinet) {
    if(mounted || type==Ride::Foot) return false;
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
    if(!mounted || abs(speed)>.55f) return false;
    auto f=forward(),s=lateral(f);
    for(float z:{0.f,-.7f,.7f}) for(float side:{1.f,-1.f}) {
        Point q=centre+s*(side*(car()?1.47f:.95f))+f*z;
        if(!map.canEnter(q) || !map.clearPath(centre,q,.38f) || (cabinet && norm(*cabinet-q)<.9f)) continue;
        mounted=braking=false;
        speed=turn=lean=0;
        p=q;
        return true;
    }
    return false;
}
void Vehicle::ground(const MapStream& map,Point p) {
    centre=p;
    auto f=forward(),s=lateral(f);
    float axle=car()?1.27f:.62f,track=car()?.73f:.12f;
    float nose=map.height(p+f*axle),tail=map.height(p-f*axle);
    height=(nose+tail)*.5f;
    pitch=-atan2f(nose-tail,2*axle);
    bank=atan2f(map.height(p+s*track)-map.height(p-s*track),2*track);
}
void Vehicle::drive(MapStream& map,Point& p,float throttle,float steering,bool brake,float dt,optional<Point> cabinet) {
    if(!mounted || dt<=0) return;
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
        for(int i=0;i<6;i++) {
            rlRotatef(60,1,0,0);
            box(0,.124f,0,.235f,.15f,.047f,chrome);
        }
    } else {
        disc(0,.081f,.113f,chrome);
        for(int i=0;i<24;i++) {
            rlRotatef(15,1,0,0);
            box(0,.253f,0,.104f,.074f,.074f,rubber);
            box(0,.216f,0,.078f,.019f,.061f,chrome);
            rod({i%2?.04f:-.04f,.047f,0},{0,.21f,.03f},.004f,chrome,5);
            box(0,.285f,0,.084f,.016f,.035f,charcoal);
        }
    }
    rlPopMatrix();
}
// Eight-sided horizontal sections give the body tapered corners and sloped glass.
struct Ring { float y,w,rear,nose,cut; };
void shell(Ring bottom,Ring top,Color paint) {
    auto ring=[](Ring r) {
        float w=r.w,z=r.rear,f=r.nose,y=r.y,c=r.cut;
        return array<Vector3,8>{{{-w+c,y,z},{w-c,y,z},{w,y,z+c},{w,y,f-c},
                                  {w-c,y,f},{-w+c,y,f},{-w,y,f-c},{-w,y,z+c}}};
    };
    auto a=ring(bottom),b=ring(top);
    auto tri=[&](Vector3 p,Vector3 q,Vector3 r) {
        auto n=Vector3Normalize(Vector3CrossProduct(Vector3Subtract(q,p),Vector3Subtract(r,p)));
        rlNormal3f(n.x,n.y,n.z);
        for(auto v:{p,q,r}) rlVertex3f(v.x,v.y,v.z);
    };
    rlBegin(RL_TRIANGLES);
    rlTexCoord2f(2,0);
    rlColor4ub(paint.r,paint.g,paint.b,255);
    for(int i=0;i<8;i++) {
        int j=(i+1)%8;
        tri(a[i],b[i],b[j]); tri(a[i],b[j],a[j]);
        if(i>0 && i<7) tri(b[0],b[j],b[i]);
    }
    rlTexCoord2f(0,0);
    rlEnd();
}
void hatch(const Vehicle& v) {
    constexpr Color paint{26,146,159,255},trim{15,97,115,255};
    shell({.19f,.79f,-1.91f,1.91f,.15f},{.43f,.85f,-1.98f,1.98f,.12f},trim);
    shell({.43f,.85f,-1.98f,1.98f,.12f},{.86f,.84f,-1.90f,1.86f,.15f},paint);
    shell({.86f,.84f,-1.90f,1.86f,.15f},{.95f,.81f,-1.84f,1.05f,.11f},paint);
    shell({.95f,.81f,-1.84f,1.05f,.11f},{1.44f,.68f,-1.47f,.42f,.10f},glass);
    shell({1.44f,.69f,-1.49f,.44f,.1f},{1.50f,.65f,-1.43f,.39f,.11f},paint);
    box(0,1.436f,-1.505f,1.29f,.055f,.18f,trim);
    box(0,.62f,1.955f,1.36f,.23f,.078f,rubber);
    box(0,.65f,1.997f,1.26f,.025f,.012f,chrome);
    box(0,.36f,1.975f,.93f,.11f,.04f,charcoal);
    for(float side:{-1.f,1.f}) {
        for(float end:{-1.f,1.f}) {
            wheel(side*.772f,.32f,end*1.27f,end>0?v.turn*.38f:0,v.spin,true);
            if(side>0) {
                box(0,.46f,1.965f*end,1.57f,.10f,.088f,charcoal);
                box(0,.47f,2.014f*end,.43f,.115f,.018f,chrome);
            }
            box(side*.852f,.59f,end*.85f,.015f,.029f,1.68f,trim);
            box(side*.844f,.824f,end*.55f-.39f,.024f,.03f,.15f,charcoal);
        }
        box(side*.54f,.678f,1.965f,.31f,.126f,.078f,lamp);
        box(side*.56f,.70f,-1.937f,.36f,.18f,.079f,v.braking?Color{255,52,29,255}:red);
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
    box(0,1.41f,-1.50f,.54f,.032f,.034f,red);
    box(0,.76f,-1.935f,.13f,.055f,.034f,chrome);
    rod({-.48f,.19f,-1.8f},{-.48f,.19f,-2.f},.047f,charcoal);
}
void trail(const Vehicle& v) {
    wheel(0,.29f,-.62f,0,v.spin,false);
    wheel(0,.29f,.62f,v.turn*.42f,v.spin,false);
    for(float s:{-1.f,1.f}) {
        float x=.095f*s;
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
    box(0,.54f,-.23f,.255f,.28f,.34f,red);
    rod({-.152f,.377f,-.045f},{.152f,.377f,-.045f},.144f,chrome,20);
    for(int i=0;i<7;i++) box(0,.423f+i*.031f,.132f,.216f,.019f,.192f,charcoal);
    rod({-.11f,.49f,.19f},{-.155f,.26f,.31f},.026f,chrome);
    rod({-.155f,.26f,.31f},{-.155f,.225f,-.43f},.029f,chrome);
    rod({-.155f,.225f,-.27f},{-.155f,.264f,-.90f},.059f,chrome);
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
    box(0,.618f,-.861f,.129f,.087f,.065f,v.braking?Color{255,70,50,255}:red);
}
}

void Vehicle::beginDraw() const {
    rlPushMatrix();
    rlTranslatef(centre.x,height,centre.z);
    rlRotatef(yaw*RAD2DEG,0,1,0);
    rlRotatef(pitch*RAD2DEG,1,0,0);
    rlRotatef((bank-lean)*RAD2DEG,0,0,1);
    if(car()) hatch(*this);
    else trail(*this);
}

void testVehicles() {
    MapStream map(demo());
    for(auto type:{Ride::Hatchback,Ride::Trail}) {
        auto check=[](bool ok){ if(!ok) throw runtime_error("Lobby vehicle regression"); };
        Point p{};
        Vehicle v;
        check(v.mount(type,map,p,{0,1},{}));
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
