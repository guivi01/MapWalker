#include "character.h"
#include "streaming.h"
#include <rlgl.h>
#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace {
struct FluxVertex { short x,y,z; unsigned short joint; signed char nx,ny,nz; };
struct FluxFace { unsigned short a,b,c; unsigned rgb; };
#include "assets/flux.inc"
#include "assets/survivors.inc"

// Rotations in the sagittal plane, composed from the root outwards.
// Vertex coordinates are in the rest pose, relative to the ground.
struct Pose {
    float c=1,s=0,y=0,z=0;
    Pose bend(float py,float pz,float angle) const {
        float ca=cosf(angle),sa=sinf(angle);
        float nc=c*ca-s*sa,ns=s*ca+c*sa;
        return {nc,ns,y+(c-nc)*py+(s-ns)*pz,z+(ns-s)*py+(c-nc)*pz};
    }
};
// A gait cycle begins at heel strike. During stance the boot moves
// backwards by exactly the distance travelled at a steady pace.
struct Step { float forward,lift,pitch; };
Step foot(float phase,float stride,float stance,float run,float motion,float along) {
    float u=std::max(0.f,(phase-stance)/(1-stance));
    float arc=sinf(PI*u);
    float reach=stride*stance*.5f;
    // Ease the swing into the next contact without overextending the knee.
    float forward=reach-stride*phase+stride*u*u*(3-2*u);
    forward-=.095f*run*arc+.045f*run;
    float lift=arc*(.128f+.245f*run)*(1+.45f*cosf(PI*u));
    float contact=std::min(1.f,phase/stance);
    float toeOff=std::clamp((contact-.63f)/.37f,0.f,1.f);
    float pitch=.14f*std::max(0.f,1-4*contact)
               -(.26f+.30f*run)*toeOff*toeOff*(1-u)
               -(.18f+.52f*run)*arc*(1-u)+.14f*u*u;
    // Roll over the heel and toe without driving the sole through the ground.
    // Backpedalling lands on the forefoot. Side steps keep the sole level.
    pitch*=along;
    lift*=.61f+.39f*fabsf(along);
    float roll=std::max(.115f*sinf(pitch),-.231f*sinf(pitch));
    return {forward*motion,(lift+roll)*motion,pitch*motion};
}

float ramp(float t,float start,float end) {
    float u=std::clamp((t-start)/(end-start),0.f,1.f);
    return u*u*(3-2*u);
}

// Both the support wrist and the removable parts use the same gun-local path.
struct ReloadPose {
    float hold=0,reach=0,pitch=0,turn=0,open=0;
    Vector3 offset{},hand{};
    ReloadPose(Weapon gun,float t) {
        if(t<=0 || t>=1) return;
        hold=ramp(t,0,.2f)*(1-ramp(t,.8f,1));
        reach=ramp(t,.05f,.24f)*(1-ramp(t,.76f,.96f));
        open=ramp(t,.12f,.3f)*(1-ramp(t,.7f,.87f));
        float lift=ramp(t,.24f,.4f)*(1-ramp(t,.6f,.74f));
        float away=ramp(t,.35f,.49f)*(1-ramp(t,.51f,.64f));
        float insert=1-ramp(t,.45f,.73f);
        switch(gun) {
        case Weapon::Pistol:
            pitch=.32f; turn=.32f;
            offset={.14f*away,-.175f*lift-.08f*away,0};
            hand={.047f,-.113f,0};
            break;
        case Weapon::Shotgun:
            pitch=.22f; turn=-.32f;
            offset={.18f*insert,-.19f*insert,-.08f*insert};
            hand={.026f,-.055f,.115f};
            break;
        case Weapon::BBGun:
            pitch=-.19f; turn=-.4f;
            offset={.17f*away,-.125f*lift,.045f*away};
            hand={.047f,-.087f,.135f};
            break;
        case Weapon::Launcher:
            pitch=-.34f; turn=-.31f;
            offset={.215f*insert,.05f*insert,-.042f*insert};
            hand={.06f,.115f,.23f};
            break;
        case Weapon::Lewis:
            pitch=-.23f; turn=-.38f;
            offset={.25f*away,.127f*lift-.092f*away,0};
            hand={.122f,.215f,.115f};
            break;
        case Weapon::Minimi:
            pitch=-.16f; turn=-.44f;
            offset={.175f*away,-.145f*lift,.026f*away};
            hand={.094f,-.066f,.15f};
            break;
        default: break;
        }
        hand=Vector3Add(hand,offset);
    }
};

// Normalized timing separates preparation, contact and recovery. A character
// looking along +Z has its anatomical left on the positive X side.
struct Action {
    float side,guard,punch,knee,kick,raise,plant,impact,twist,weight;
    float drive=0,follow=0,low=0,load=0,release=0;
    Action(Strike move,float t,bool lowSwing) {
        side=(move==Strike::LeftPunch || move==Strike::LeftKick || move==Strike::LeftStomp)?1.f:-1.f;
        bool fist=move==Strike::LeftPunch || move==Strike::RightPunch;
        bool high=move==Strike::LeftKick || move==Strike::RightKick;
        guard=ramp(t,0,.23f)*(1-ramp(t,.71f,1));
        punch=fist?ramp(t,.23f,.435f)*(1-ramp(t,.49f,.76f)):0;
        knee=high?ramp(t,.10f,.34f)*(1-ramp(t,.69f,.96f)):0;
        kick=high?ramp(t,.33f,.48f)*(1-ramp(t,.54f,.71f)):0;
        // Shift weight before the limb extends. Carry the shoulder beyond
        // contact and let it settle independently of the retracting glove.
        load=ramp(t,0,.18f)*(1-ramp(t,.18f,.37f));
        release=fist?ramp(t,.37f,.48f)*(1-ramp(t,.5f,.81f)):0;
        float stomp=(move==Strike::LeftStomp || move==Strike::RightStomp)?ramp(t,.08f,.39f):0;
        raise=stomp*(1-ramp(t,.46f,.585f));
        plant=stomp*(1-ramp(t,.75f,.98f));
        impact=stomp*ramp(t,.51f,.605f)*(1-ramp(t,.62f,.83f));
        twist=side*(fist?.18f*guard-.61f*punch:.22f*knee+.15f*kick-.15f*plant);
        twist+=side*(.11f*load-.085f*release);
        weight=-side*(.09f*knee+.083f*raise+.025f*guard+.028f*load-.036f*release);
        if(move==Strike::BatSwing || move==Strike::MacheteSlash) {
            bool bat=move==Strike::BatSwing;
            guard=ramp(t,0,bat?.28f:.24f)*(1-ramp(t,bat?.72f:.68f,1));
            // The hips lead the shoulders. Both weapons pass centre at t=.5.
            drive=ramp(t,bat?.27f:.31f,.50f);
            follow=ramp(t,.50f,bat?.73f:.68f);
            low=lowSwing?ramp(t,.19f,.49f)*guard:0;
            twist=guard*(bat?-.78f+1.66f*ramp(t,.28f,.69f):-.48f+1.14f*ramp(t,.30f,.68f));
            weight=guard*(-.079f+.156f*ramp(t,.21f,.54f));
            load=ramp(t,0,.23f)*(1-ramp(t,.23f,.45f));
            release=ramp(t,.38f,.56f)*(1-ramp(t,.56f,.84f));
        }
    }
};

// Work in the rotating shoulder frame. Swing the rigid sleeves about their
// actual pivots so that the bat handle can constrain both gloves.
struct SwingArm {
    Vector3 shoulder,elbow,hinge,hand;
    Quaternion upper,lower;

    void reach(int side,Pose sleeve,Pose cuff,Vector3 target,float amount) {
        auto joint=[](Pose j,float x,float y,float z) {
            return Vector3{x,j.y+j.c*y+j.s*z,j.z+j.c*z-j.s*y};
        };
        shoulder=joint(sleeve,side*.266f,1.522f,0);
        elbow=joint(sleeve,side*.311f,1.185f,-.035f);
        Vector3 glove=joint(cuff,side*.331f,.805f,.077f);
        Vector3 u=Vector3Subtract(elbow,shoulder),v=Vector3Subtract(glove,elbow);
        float a=Vector3Length(u),b=Vector3Length(v);
        auto axis=Vector3Subtract(target,shoulder);
        float d=std::clamp(Vector3Length(axis),fabsf(a-b)+.001f,a+b-.001f);
        axis=Vector3Normalize(axis);
        // Project the elbow outwards and down onto the two-bone solve plane.
        Vector3 pole{side*.8f,-1.f,-.45f};
        pole=Vector3Normalize(Vector3Subtract(pole,Vector3Scale(axis,Vector3DotProduct(axis,pole))));
        float along=(a*a-b*b+d*d)/(2*d);
        auto bend=Vector3Add(Vector3Scale(axis,along),Vector3Scale(pole,sqrtf(std::max(0.f,a*a-along*along))));
        auto rotation=[amount](Vector3 from,Vector3 to) {
            auto q=QuaternionFromVector3ToVector3(Vector3Normalize(from),Vector3Normalize(to));
            return QuaternionSlerp(QuaternionIdentity(),q,amount);
        };
        upper=rotation(u,bend);
        lower=rotation(v,Vector3Subtract(Vector3Scale(axis,d),bend));
        hinge=Vector3Add(shoulder,Vector3RotateByQuaternion(u,upper));
        hand=Vector3Add(hinge,Vector3RotateByQuaternion(v,lower));
    }
};
}

namespace {
Strike selectStrike(bool low,int roll) {
    constexpr Strike standing[]={Strike::LeftPunch,Strike::RightPunch,Strike::LeftKick,Strike::RightKick};
    if(low) return roll%2?Strike::RightStomp:Strike::LeftStomp;
    return standing[roll];
}
}

// MWC1 is a fixed-layout little-endian mesh and sampled in-place gait.
// No native structure padding, external references or executable content.
struct CustomCharacter {
    std::string source;
    Outfit mesh;
    std::vector<Vector3> samples;
    Vector3 sample(size_t vertex,float phase,float run) const {
        size_t n=mesh.verts.size();
        float frame=phase*24;
        int a=int(frame)%24,b=(a+1)%24;
        auto loop=[&](size_t start) {
            return Vector3Lerp(samples[(start+a)*n+vertex],samples[(start+b)*n+vertex],frame-int(frame));
        };
        return samples.size()==24*n?loop(0):Vector3Lerp(loop(0),loop(24),run);
    }
};

CharacterFile loadCharacter(const char* path) {
    namespace fs=std::filesystem;
    auto file=fs::u8path(path);
    if(!IsFileExtension(path,".mwc")) throw std::runtime_error("Drop a .mwc character file");
    std::error_code ec;
    if(!fs::is_regular_file(file,ec)) throw std::runtime_error("Cannot open character");
    std::ifstream input(file,std::ios::binary|std::ios::ate);
    auto length=input.tellg();
    if(length<16 || length>5000000) throw std::runtime_error("Invalid character file size");
    std::string bytes(static_cast<size_t>(length),'\0');
    if(!input.seekg(0).read(bytes.data(),bytes.size())) throw std::runtime_error("Invalid character file");
    return decodeCharacter(std::move(bytes));
}

const std::string& characterBytes(const CharacterFile& file) { return file->source; }

CharacterFile decodeCharacter(std::string bytes) {
    if(bytes.size()<16 || bytes.size()>5000000 || std::memcmp(bytes.data(),"MWC1",4))
        throw std::runtime_error("Invalid character file");
    size_t cursor=4;
    auto byte=[&]() -> unsigned { return static_cast<unsigned char>(bytes[cursor++]); };
    auto word=[&]() { unsigned lo=byte(); return lo+(byte()<<8); };
    auto number=[&]() { unsigned lo=word(); return lo+(word()<<16); };
    unsigned n=number(),facesCount=number(),frames=number();
    if(!n || n>16000 || !facesCount || facesCount>30000 || (frames!=24 && frames!=48) ||
       bytes.size()!=16+n*(7+frames*6)+facesCount*9)
        throw std::runtime_error("Invalid mesh or animation length");

    struct Bounds {
        int left=32767,right=-32768,bottom=32767,top=-32768,back=32767,front=-32768;
        void add(int x,int y,int z) {
            left=std::min(left,x); right=std::max(right,x);
            bottom=std::min(bottom,y); top=std::max(top,y);
            back=std::min(back,z); front=std::max(front,z);
        }
        void check(bool moving) const {
            int w=right-left,h=top-bottom,d=front-back,limit=moving?1050:500;
            if(w<300 || w>1200 || h<(moving?1400:1600) || h>2200 ||
               d<150 || d>(moving?1900:900) || left< -650 || right>650 ||
               bottom< -30 || bottom>(moving?300:30) || top>2300 || back< -limit || front>limit)
                throw std::runtime_error(moving?"Movement outside size limits":"Check size and centre of standing model");
        }
    };
    auto result=std::make_shared<CustomCharacter>();
    auto& mesh=result->mesh;
    Bounds rest;
    auto coord=[&]() { return short(int(word()^32768u)-32768); };
    for(unsigned i=0;i<n;i++) {
        FluxVertex v{coord(),coord(),coord(),static_cast<unsigned short>(byte()),0,0,0};
        if(v.joint>=14) throw std::runtime_error("Unknown body joint");
        rest.add(v.x,v.y,v.z);
        mesh.verts.push_back(v);
    }
    rest.check(false);
    unsigned joints=0;
    std::vector<bool> used(n);
    for(unsigned i=0;i<facesCount;i++) {
        unsigned a=word(),b=word(),c=word(),r=byte(),g=byte(),blue=byte();
        if(a>=n || b>=n || c>=n || a==b || b==c || a==c ||
           mesh.verts[a].joint!=mesh.verts[b].joint || mesh.verts[a].joint!=mesh.verts[c].joint)
            throw std::runtime_error("Invalid body triangle");
        joints|=1u<<mesh.verts[a].joint;
        used[a]=used[b]=used[c]=true;
        mesh.tris.push_back({(unsigned short)a,(unsigned short)b,(unsigned short)c,(r<<16)|(g<<8)|blue});
    }
    if((joints&4095)!=4095 || std::find(used.begin(),used.end(),false)!=used.end())
        throw std::runtime_error("Missing body parts or unused vertices");
    result->samples.reserve(n*frames);
    for(unsigned f=0;f<frames;f++) {
        Bounds bounds;
        for(unsigned i=0;i<n;i++) {
            int x=coord(),y=coord(),z=coord();
            bounds.add(x,y,z);
            result->samples.push_back({x*.001f,y*.001f,z*.001f});
        }
        bounds.check(true);
    }
    result->source=std::move(bytes);
    return result;
}

const char* survivorName(Survivor id) { return looks[int(id)].name; }
float Walker::stature() const { return looks[int(identity)].height; }

void Walker::aim(Point direction) {
    if(!attacking()) yaw=atan2f(direction.x,direction.z);
}

Point Walker::facing() const { return {sinf(yaw),cosf(yaw)}; }

Strike Walker::fightEnemy(Point direction,bool crawling) {
    if(!attacking()) {
        aim(direction);
        if(auto weapon=weaponAttack()) {
            attack(weapon->move);
            lowSwing=crawling;
            return strike;
        }
        attack(selectStrike(crawling,GetRandomValue(0,3)));
        if(crawling) {
            stompReach=.43f;
            stompHeight=.37f;
        }
    }
    return strike;
}

Strike Walker::fight(const MapStream& stream,Point player) {
    if(attacking()) return strike;
    if(auto weapon=weaponAttack()) {
        attack(weapon->move);
        return strike;
    }
    auto target=stream.targetAhead(player,facing());
    bool low=target && target->low();
    attack(selectStrike(low,GetRandomValue(0,3)));
    if(low) {
        stompReach=std::clamp(target->distance+.08f,.18f,.55f);
        stompHeight=std::min(target->top,.5f);
    }
    return strike;
}

void Walker::takeHit(Point offset,bool low,bool lethal) {
    if(fatal) return;
    Point front=facing();
    hitFront=offset.x*front.x+offset.z*front.z>=0?1.f:-1.f;
    hitSide=offset.x*front.z-offset.z*front.x>=0?1.f:-1.f;
    lowHit=low;
    fatal=lethal;
    impactAge=0;
    if(fatal) {
        elapsed=duration;
        contact=false;
        guardRemaining=0;
    }
}

bool Walker::attack(Strike move) {
    if(fatal || attacking() || reloadPhase>0) return false;
    auto weapon=weaponAttack();
    if(weapon ? move!=weapon->move : move>=Strike::BatSwing) return false;
    lowSwing=false;
    strike=move;
    stompReach=.32f;
    stompHeight=0;
    elapsed=0;
    switch(move) {
        case Strike::LeftPunch: case Strike::RightPunch: duration=.57f; break;
        case Strike::LeftKick: case Strike::RightKick: duration=.91f; break;
        case Strike::LeftStomp: case Strike::RightStomp: duration=.84f; break;
        case Strike::BatSwing: case Strike::MacheteSlash: case Strike::Fire: duration=weapon->duration; break;
    }
    if(!weapon && !targetsCrawler()) guardRemaining=10;
    return true;
}

void Walker::update(Vector3 base,float dx,float dz,float dt,float slopeX,float slopeZ,Point look,bool firstPerson) {
    if(vehicle.mounted) {
        // The vehicle transform carries the seated mesh through all draw passes.
        yaw=vehicle.yaw;
        pose.clear();
        normals.clear();
        if(vehicle.car() || vehicle.plane()) return;
        Pose seat{1,0,-.085f,-.225f},joints[14];
        joints[0]=seat.bend(.99f,0,-.22f);
        joints[1]=joints[0].bend(1.64f,0,.21f);
        for(int k=0;k<2;++k) {
            joints[2+k]=seat.bend(.99f,0,1.16f);
            joints[4+k]=joints[2+k].bend(.55f,0,-1.59f);
            joints[6+k]=joints[4+k].bend(.11f,0,.43f);
            joints[8+k]=joints[0].bend(1.522f,0,1.00f);
            joints[10+k]=joints[8+k].bend(1.185f,-.035f,.67f);
            joints[12+k]=seat.bend(1.06f,0,-.95f);
        }
        for(auto v:(custom?custom->mesh:outfit(identity)).verts) {
            auto j=joints[v.joint];
            float x=.001f*v.x, y=.001f*v.y, z=.001f*v.z;
            if(v.joint>=2 && v.joint<8)
                x+=(v.joint%2?1.f:-1.f)*.112f*std::clamp((.99f-y)/.36f,0.f,1.f);
            pose.push_back({x,j.y+y*j.c+z*j.s,j.z+z*j.c-y*j.s});
            normals.push_back({});
        }
        return;
    }
    // Count real time even when a slow frame requires a shorter physics step.
    float held=std::min(dt,float(guardRemaining));
    guardRemaining=std::max(0.0,guardRemaining-dt);
    guardBlend=std::max(0.f,std::min(1.f,guardBlend+held/.24f)-(dt-held)/.46f);
    dt=std::min(dt,.05f);
    impactAge=std::min(fallDuration,impactAge+dt);
    float t=impactAge;
    float shock=ramp(t,0,.105f)*(1-ramp(t,.12f,.38f));
    float recoil=shock-.24f*ramp(t,.18f,.34f)*(1-ramp(t,.34f,.53f));
    float fall=fatal?ramp(t,.07f,.29f):0;
    float drop=fatal?ramp(t,.15f,.76f):0;
    float settle=fatal?ramp(t,.62f,1.12f):0;
    float bounce=fatal?ramp(t,.76f,.84f)*(1-ramp(t,.84f,1.02f)):0;
    auto blend=[fall](float a,float b){ return a+(b-a)*fall; };
    bool armed=equipped!=Weapon::None;
    float hitTime=duration*(ranged()?.18f:armed?.5f:targetsCrawler()?.585f:strike>=Strike::LeftKick?.48f:.435f);
    contact=elapsed<hitTime && elapsed+dt>=hitTime;
    bool minimi=equipped==Weapon::Minimi;
    if(minimi) {
        // Critically damped shoulder response. Split the step at ignition so
        // each impulse lands at the same time regardless of frame rate.
        auto relax=[&](float seconds) {
            constexpr float rate=36.f;
            float decay=expf(-rate*seconds);
            float delta=(minimiVelocity+rate*minimiKick)*seconds;
            minimiKick=(minimiKick+delta)*decay;
            minimiVelocity=(minimiVelocity-rate*delta)*decay;
        };
        if(contact) {
            relax(hitTime-elapsed);
            minimiVelocity+=92.f;
            relax(elapsed+dt-hitTime);
        } else relax(dt);
        float target=attacking() && lowSwing?1.f:0.f;
        minimiDip+=(target-minimiDip)*(1-expf(-dt*(target?44.f:12.f)));
    } else minimiKick=minimiVelocity=minimiDip=0;
    elapsed=std::min(elapsed+dt,duration);
    float progress=attacking()?elapsed/duration:0.f;
    Action action(strike,ranged()?0.f:progress,lowSwing);
    float distance=hypotf(dx,dz);
    float speed=distance/std::max(dt,.001f);
    float ease=1-expf(-14*dt);
    time+=dt;
    motion+=(std::min(1.f,speed/walkSpeed)-motion)*ease;
    run+=(std::clamp((speed-walkSpeed)/(runSpeed-walkSpeed),0.f,1.f)-run)*(1-expf(-9*dt));
    float stance=.565f-.285f*run;
    float turn=0;
    bool aiming=look.x!=0 || look.z!=0;
    if(!fatal && (aiming || distance>.00001f) && (firstPerson || !(armed && (attacking() || contact)))) {
        float goal=aiming?atan2f(look.x,look.z):atan2f(dx,dz);
        turn=remainderf(goal-yaw,2*PI)*(aiming?1.f:ease);
        yaw=remainderf(yaw+turn,2*PI);
    }
    float c=cosf(yaw),s=sinf(yaw);
    if(distance>.00001f) {
        float response=motion<.08f?1.f:1-expf(-23*dt);
        along+=((s*dx+c*dz)/distance-along)*response;
        across+=((c*dx-s*dz)/distance-across)*response;
    }
    float stride=(1.46f+1.58f*run)*(1-.23f*fabsf(across)-.12f*std::max(0.f,-along));
    phase=fmodf(phase+distance/stride,1.f);
    float cycle=2*PI*(phase-stance*.5f);
    float swing=sinf(cycle-.16f)*motion*(along+.23f*across);
    float rest=(1-motion)*(1-action.guard)*(1-fall);
    float breathing=sinf(2.05f*time)+.21f*sinf(3.65f*time);
    float quietShift=.014f*rest*sinf(1.41f*time);
    float shift=-.038f*cosf(cycle)*motion*(1-.65f*run);
    float bob=-.008f+.004f*sinf(time*2)-motion*(.05f+.035f*run
                  -(.039f-.074f*run)*cosf(2*cycle));
    // The strike takes over the upper body until recovery. Keep the lead
    // foot forward through consecutive punches and soften the stance in motion.
    float stanceWeight=armed?action.guard:firstPerson?1.f:ramp(guardBlend,0,1)*(1-motion);
    float ready=armed?0:stanceWeight*(1-action.guard);
    float rock=sinf(3.6f*time);
    float breath=sinf(5.1f*time);
    action.weight+=.021f*rock*ready;
    action.twist-=(.18f+.032f*rock)*ready;
    bob-=(.055f+.009f*breath)*ready;
    shift+=action.weight+quietShift;
    bob-=.026f*action.load+.018f*action.release;
    bob-=.05f*action.guard+.048f*action.punch+.11f*action.impact;
    bob-=.18f*action.low;
    // Fold toward a low bite, or rock away from a blow to the torso.
    bob-=(lowHit?.145f:.066f)*shock;
    shift-=hitSide*.075f*recoil;
    action.twist+=hitSide*(lowHit?.19f:.34f)*recoil;
    shift=blend(shift,-hitSide*.065f);
    bob=blend(bob,-.09f-.73f*drop+.035f*bounce);
    ready*=1-fall;
    float plantShift=shift*(1-fall);
    Step feet[2];
    float sideStep[2];
    for(int k=0;k<2;k++) {
        auto& f=feet[k];
        f=foot(fmodf(phase+.5f*k,1.f),stride,stance,run,motion,along);
        float side=k?1.f:-1.f;
        // Project the stride into the independently aimed body frame.
        // Limit inward travel so the boots never cross while strafing.
        sideStep[k]=side*std::clamp(side*across*f.forward,-.055f,.23f);
        f.forward*=along;
        f.forward+=side*.145f*stanceWeight*(1-action.plant);
        if(armed && action.guard>0) {
            // Step the lead foot into the swing, then roll the rear boot
            // onto its toe as the shoulders carry the weapon through.
            float step=4*action.guard*(1-action.guard);
            if(k==1) {
                f.lift+=.048f*step;
                f.pitch+=.11f*step;
            } else {
                float heel=.29f*action.release;
                f.pitch-=heel;
                f.lift+=.231f*sinf(heel);
                f.forward+=.231f*(1-cosf(heel));
            }
        }
        if(side==action.side) {
            f.forward+=stompReach*action.plant;
            f.lift+=.5f*action.raise+.072f*sinf(PI*action.plant);
            f.pitch+=.17f*action.raise;
        }
        float lateral=shift-plantShift+side*.112f+sideStep[k];
        float grade=s*slopeX+c*slopeZ;
        float ground=std::clamp(grade*f.forward+(c*slopeX-s*slopeZ)*lateral,-.16f,.16f);
        f.lift+=ground;
        if(side==action.side && stompHeight>0)
            f.lift+=(stompHeight-ground)*(action.plant-action.raise);
        f.pitch+=atanf(grade);
        // Slide the heels forward as the hips fall back, then let the knees relax.
        float extension=ramp(t,.32f,.96f)+side*.032f*sinf(PI*settle);
        f.forward=blend(f.forward,.38f*drop+(.44f+side*.05f)*extension);
        f.lift=blend(f.lift,.021f*settle);
        f.pitch=blend(f.pitch,(1.34f+side*.15f)*settle);
        sideStep[k]=blend(sideStep[k],side*.087f*drop);
        // Lower the pelvis if either ankle would be out of reach.
        bob=std::min(bob,sqrtf(std::max(0.f,.879f*.879f-f.forward*f.forward))-.88f+f.lift);
    }
    Pose joints[14];
    Pose root{1,0,bob,-.38f*drop};
    float lean=.045f*motion+.145f*run*along+.016f*breathing*rest;
    lean+=.049f*action.release-.046f*action.load;
    lean+=(.094f+.013f*breath)*ready;
    lean+=.14f*action.punch-.18f*action.knee-.14f*action.kick+.24f*action.impact;
    if(armed) lean+=.16f*action.drive*action.guard+.39f*action.low;
    if(minimi) lean+=.09f+.08f*minimiDip-.033f*minimiKick;
    ReloadPose load(equipped,reloadPhase);
    lean+=.055f*load.hold;
    lean+=(lowHit?.52f:-.33f*hitFront)*recoil;
    // The pelvis hits first. The head follows the shoulders, then settles.
    lean=blend(lean,.22f-1.79f*ramp(t,.28f,.88f)+.10f*bounce);
    joints[0]=root.bend(.99f,0,-lean);
    joints[1]=joints[0].bend(1.64f,0,blend(.8f*lean+.015f*sinf(time*2)+.39f*hitFront*recoil-.21f*load.hold,
        -.35f+.38f*ramp(t,.78f,.94f)-.12f*ramp(t,.94f,1.03f)+.075f*ramp(t,1.03f,1.21f)));
    // Each tail has four damped sections. Motion propagates from belt
    // to hem, with small integration steps even on slow frames.
    float turnRate=std::clamp(turn/std::max(.001f,dt),-6.f,6.f);
    int steps=std::max(1,int(ceilf(dt*120)));
    float h=dt/steps;
    for(int k=0;k<2;k++) {
        float side=k?1.f:-1.f;
        auto f=feet[k];
        float drop=.88f+bob-f.lift;
        float bend=acosf(std::min(1.f,hypotf(drop,f.forward)/.88f));
        float hip=atan2f(f.forward,drop)+bend;
        if(side==action.side && action.knee>0) {
            // Chamber the knee, snap the shin out, then fold it before lowering.
            hip+=(1.81f-hip)*action.knee+.66f*action.kick;
            bend+=(1.03f-bend)*action.knee-.96f*action.kick;
            f.pitch+=.16f*action.knee+.35f*action.kick;
        }
        joints[2+k]=root.bend(.99f,0,hip);
        joints[4+k]=joints[2+k].bend(.55f,0,-2*bend);
        joints[6+k]=joints[4+k].bend(.11f,0,2*bend-hip+f.pitch);
        float arm=-side*swing*(.36f+.39f*run)-.1f-.16f*run;
        arm+=rest*(.031f*sinf(time*2.05f-.42f+side*.22f)+side*.019f);
        arm+=fabsf(across)*motion*(.15f+.06f*side*cosf(cycle));
        float elbow=.22f+.2f*motion+.8f*run+.10f*side*swing;
        float relaxed=1-action.guard-ready;
        arm=arm*relaxed+.31f*action.guard+(.67f+.074f*side+.038f*breath)*ready;
        elbow=elbow*relaxed+2.05f*action.guard+(2.09f-.14f*side+.035f*rock)*ready;
        if(armed && k==0) {
            // Keep the weapon close during locomotion.
            arm+=.26f*side*swing*(1-action.guard);
            elbow+=.24f*(1-action.guard);
        }
        if(side==action.side) {
            arm+=1.48f*action.punch-.81f*action.knee-.43f*action.plant;
            elbow-=1.95f*action.punch+.95f*action.knee+.53f*action.plant;
        } else {
            arm+=.35f*action.knee-.22f*action.punch;
        }
        float flail=ramp(t,.035f,.16f)*(1-ramp(t,.18f,.47f));
        arm=blend(arm+(.42f-.23f*side*hitSide)*flail,
            .76f+.47f*side*hitSide-.84f*settle-.47f*side*hitSide*settle);
        elbow=blend(elbow+.57f*flail,1.15f-.96f*settle);
        joints[8+k]=joints[0].bend(1.522f,0,arm);
        joints[10+k]=joints[8+k].bend(1.185f,-.035f,elbow);
        for(int step=0;step<steps;step++) {
            float kick=std::max(0.f,-f.forward)*(.18f+.18f*run);
            float trail=.035f+(.135f*motion+.34f*run)*(.38f+.62f*along)+kick;
            trail+=.12f*recoil*hitFront;
            trail+=.28f*action.knee+.16f*action.kick+.18f*action.impact;
            float drift=-across*(.18f*motion+.29f*run)+.038f*turnRate+.25f*action.twist+side*(.19f*action.knee+.12f*action.raise);
            for(int i=0;i<4;i++) {
                auto& link=tails[k][i];
                float flutter=motion*(.022f+.035f*run)*sinf(2*cycle-i*.72f+side);
                float target=trail+.048f*motion+flutter;
                float freq=28.f-3*i;
                link.speed+=h*(freq*freq*(target-link.angle)-1.55f*freq*link.speed);
                link.angle=std::clamp(link.angle+h*link.speed,-.08f,1.08f);
                link.velocity+=h*(freq*freq*(drift-link.sway)-1.45f*freq*link.velocity);
                link.sway+=h*link.velocity;
                trail=link.angle;
                drift=link.sway;
            }
        }
    }
    // Open the shoulders as the hands come down beside the body.
    auto spreadArm=[&](float& x,float& z,float side) {
        float angle=side*(.44f+.11f*side*hitSide)*settle;
        float a=cosf(angle),b=sinf(angle);
        float px=side*.28f,pz=root.z-.532f*joints[0].s;
        float dx=x-px,dz=z-pz;
        x=px+a*dx+b*dz;
        z=pz+a*dz-b*dx;
        return angle;
    };
    // Joint 10 carries the grip. Rotate the wrist independently of the elbow.
    float torsoTwist=blend(swing*(.095f+.075f*run)+action.twist+.025f*rest*sinf(time*1.41f-.43f),0);
    // Follow the local ground plane once the body is lying across it.
    auto floorY=[&](float x,float z) {
        return drop*(slopeX*(x-base.x)+slopeZ*(z-base.z));
    };
    SwingArm arms[2];
    bool bat=equipped==Weapon::BaseballBat;
    bool aimingGun=ranged() && fall<1;
    bool carryMelee=firstPerson && armed && !ranged() && !fatal;
    bool striking=armed && (aimingGun || carryMelee || action.guard>0);
    // Stretch above the ankle, preserving stride, weapon reach and floor contact.
    float stretch=(stature()-1)*(1-settle);
    auto heightAt=[&](float y) { return y+stretch*std::max(0.f,y-.11f); };
    if(armed) {
        auto j=joints[10];
        float a=cosf(yaw+torsoTwist),b=sinf(yaw+torsoTwist);
        float x=-.34f+.169f*ready;
        float y=j.y+.805f*j.c+.077f*j.s, z=j.z+.077f*j.c-.805f*j.s;
        float pitch=atan2f(j.s,j.c)-.55f;
        float wrist=0;
        if(aimingGun) {
            bool pistol=equipped==Weapon::Pistol;
            float kick=ramp(progress,.18f,.31f)*(1-ramp(progress,.31f,.78f));
            kick*=equipped==Weapon::BBGun?.12f:equipped==Weapon::Lewis?.38f:pistol?.54f:1.f;
            float dip=lowSwing?ramp(progress,0,.18f)*(1-ramp(progress,.45f,1)):0;
            pitch=.17f*kick-.23f*dip+(equipped==Weapon::Launcher?.2f:0);
            wrist=-torsoTwist;
            Vector3 handle{-.12f,1.34f+bob+.045f*kick-.08f*dip,(pistol?.59f:.32f)-.085f*kick};
            if(minimi) {
                // Pivot at the butt, with both hands following the receiver.
                pitch=.043f*minimiKick-.24f*minimiDip;
                handle={-.155f,1.385f+bob+.29f*sinf(pitch),.35f-.026f*minimiKick};
            }
            pitch+=load.pitch*load.hold;
            wrist+=load.turn*load.hold;
            Vector3 work={-.096f,1.32f+bob,pistol?.405f:.315f};
            // Raise the task into the eye camera's field of view.
            if(firstPerson) {
                // Angle the stock past the camera so it cannot hide the feed.
                float raise=equipped==Weapon::Lewis?1.435f:equipped==Weapon::Launcher?1.48f:1.595f;
                work={-.105f,(pistol?1.64f:raise)+bob,pistol?.535f:.46f};
                wrist+=(.66f-load.turn)*load.hold;
                pitch*=1-.52f*load.hold;
            }
            handle=Vector3Lerp(handle,work,load.hold);
            Vector3 dir{sinf(wrist)*cosf(pitch),sinf(pitch),cosf(wrist)*cosf(pitch)};
            arms[0].reach(-1,joints[8],joints[10],handle,1-fall);
            auto support=Vector3Add(arms[0].hand,Vector3Scale(dir,pistol?.015f:.26f));
            support.x+=pistol?.091f:.034f;
            support.y+=pistol?-.03f:.055f;
            if(minimi) {
                support=Vector3Add(arms[0].hand,Vector3Scale(dir,.306f));
                support.x+=.044f;
                support.y+=.018f;
            }
            if(load.reach>0) {
                Vector3 right{cosf(wrist),0,-sinf(wrist)};
                auto target=Vector3Add(arms[0].hand,Vector3Scale(right,load.hand.x));
                target=Vector3Add(target,Vector3Scale(Vector3CrossProduct(dir,right),load.hand.y));
                target=Vector3Add(target,Vector3Scale(dir,load.hand.z));
                support=Vector3Lerp(support,target,load.reach);
            }
            arms[1].reach(1,joints[9],joints[11],support,1-fall);
            x=arms[0].hand.x; y=arms[0].hand.y; z=arms[0].hand.z;
        } else if(striking) {
            float t=progress;
            float reach=action.drive-action.follow;
            float sweep=ramp(t,bat?.315f:.34f,bat?.685f:.66f);
            float crouch=lowSwing?1.f:0.f;
            // The bat trails the hands, then whips around level. The blade
            // starts above the shoulder and cuts diagonally past the left hip.
            float azimuth=bat?-1.97f+4.16f*sweep:-.93f+2.14f*sweep;
            float strikePitch=bat?
                .94f-1.05f*action.drive+.36f*action.follow-.55f*crouch*reach:
                1.73f-2.93f*ramp(t,.30f,.61f)-.39f*crouch*reach+.48f*crouch*action.follow;
            // Let the tip settle as the hands return instead of lifting it
            // back through a boxing guard on the way down.
            float carried=atan2f(j.s,j.c)-.55f-1.95f*action.guard;
            pitch=carried+(strikePitch-carried)*action.guard;
            wrist=(azimuth-action.twist)*action.guard;
            if(carryMelee) {
                pitch=.98f+(strikePitch-.98f)*action.guard;
                wrist+=-.42f*(1-action.guard);
            }
            Vector3 dir{sinf(wrist)*cosf(pitch),sinf(pitch),cosf(wrist)*cosf(pitch)};
            Vector3 centre{0,.99f+bob+.532f*cosf(lean),.532f*sinf(lean)};
            Vector3 wind=bat?Vector3{-.28f,.02f,.29f}:Vector3{-.49f,.31f,.19f};
            Vector3 hit=bat?Vector3{-.11f,-.14f-.21f*crouch,.56f-.09f*crouch}:
                            Vector3{-.16f,-.12f-.25f*crouch,.67f-.15f*crouch};
            Vector3 finish=bat?Vector3{.27f,-.065f-.14f*crouch,.32f}:Vector3{.13f,-.38f,.34f};
            Vector3 handle=Vector3Add(centre,Vector3Lerp(Vector3Lerp(wind,hit,action.drive),finish,action.follow));
            if(carryMelee) handle=Vector3Lerp({-.19f,1.26f+bob,.42f},handle,action.guard);
            float hold=carryMelee?1.f:action.guard;
            arms[0].reach(-1,joints[8],joints[10],Vector3Add(handle,Vector3Scale(dir,bat?.06f:0.f)),hold);
            if(bat) arms[1].reach(1,joints[9],joints[11],Vector3Subtract(handle,Vector3Scale(dir,.067f)),hold);
            auto pivot=Vector3Subtract(arms[0].hand,Vector3Scale(dir,bat?.06f*hold:0.f));
            x=pivot.x; y=pivot.y; z=pivot.z;
        }
        float opening=spreadArm(x,z,-1);
        grip={base.x+c*shift+a*x+b*z,base.y+heightAt(y),base.z-s*shift+a*z-b*x};
        a=cosf(yaw+torsoTwist+opening+wrist);
        b=sinf(yaw+torsoTwist+opening+wrist);
        grip.y+=floorY(grip.x,grip.z);
        pitch+=(atanf(slopeX*b+slopeZ*a)-pitch)*settle;
        float cp=cosf(pitch),sp=sinf(pitch);
        gripRight={a,0,-b};
        gripUp={-b*sp,cp,-a*sp};
        gripForward={b*cp,sp,a*cp};
        if(striking && !bat && !ranged()) {
            // Turn the sharpened edge into the diagonal cut.
            float angle=.55f*action.guard+(carryMelee?1.1f*(1-action.guard):0.f);
            auto roll=QuaternionFromAxisAngle(gripForward,angle);
            gripRight=Vector3RotateByQuaternion(gripRight,roll);
            gripUp=Vector3RotateByQuaternion(gripUp,roll);
        }
    }
    pose.clear();
    normals.clear();
    const auto& body=custom?custom->mesh:outfit(identity);
    // Keep the procedural rig for weapon grips, reactions and strafing.
    float gait=custom && !firstPerson && !armed && !attacking() && !reacting()
        ? motion*ramp(along,.55f,.95f)*(1-guardBlend) : 0;
    for(auto v:body.verts) {
        int id=v.joint;
        auto j=joints[id];
        float x=.001f*v.x, restY=.001f*v.y;
        float twist=(id==0 || (id>=8 && id<12))?torsoTwist:0;
        if(id==0) twist*=std::clamp((restY-1.09f)/.39f,0.f,1.f);
        if(id>=12) {
            j=root;
            constexpr float pivot[]={1.065f,.93f,.69f,.435f};
            float previous=0;
            for(int i=0;i<4 && restY<pivot[i];i++) {
                auto link=tails[id-12][i];
                // Spread the coat under the legs instead of letting it hang below ground.
                link.angle=blend(link.angle,-1.56f*drop);
                link.sway=blend(link.sway,sideStep[id-12]*1.5f);
                j=j.bend(pivot[i],0,previous-link.angle);
                previous=link.angle;
                float end=i==3?.206f:pivot[i+1];
                x+=link.sway*(pivot[i]-std::max(restY,end));
            }
        }
        float y=j.y+.001f*(v.y*j.c+v.z*j.s), z=j.z+.001f*(v.z*j.c-v.y*j.s);
        float ny=v.ny*j.c+v.nz*j.s, nz=v.nz*j.c-v.ny*j.s;
        // Tuck the gloves toward the cheeks without moving the elbows.
        if(id==10 || id==11)
            x-=(id==11?1.f:-1.f)*.169f*ready*std::clamp((1.185f-restY)/.35f,0.f,1.f);
        if(id>=2 && id<8)
            x+=sideStep[id%2]*std::clamp((.99f-restY)/.88f,0.f,1.f);
        // Keep the supporting boot planted as the pelvis moves over it.
        if(id>=2 && id<8 && ((id%2?1.f:-1.f)!=action.side || !action.knee))
            x-=plantShift*std::clamp((.99f-restY)/.88f,0.f,1.f);
        // Square the punching forearm toward the target while the shoulder turns.
        if(id>=8 && id<12 && (id%2?1.f:-1.f)==action.side && action.punch>0) {
            float angle=action.side*.22f*action.punch;
            float a=cosf(angle),b=sinf(angle),px=action.side*.265f;
            float pz=-(1.522f-.99f)*joints[0].s;
            float local=x-px;
            x=px+a*local+b*(z-pz);
            z=pz+a*(z-pz)-b*local;
            float nx=a*v.nx+b*nz;
            nz=a*nz-b*v.nx;
            v.nx=static_cast<signed char>(std::clamp(nx,-127.f,127.f));
        }
        float nx=v.nx;
        if(striking && id>=8 && id<12 && (bat || aimingGun || id%2==0)) {
            const auto& arm=arms[id%2];
            auto rotation=id<10?arm.upper:arm.lower;
            auto local=Vector3Subtract({x,y,z},id<10?arm.shoulder:arm.elbow);
            auto point=Vector3Add(id<10?arm.shoulder:arm.hinge,Vector3RotateByQuaternion(local,rotation));
            auto normal=Vector3RotateByQuaternion({nx,ny,nz},rotation);
            x=point.x; y=point.y; z=point.z;
            nx=normal.x; ny=normal.y; nz=normal.z;
        }
        float opening=0;
        if(settle>0 && id>=8 && id<12) opening=spreadArm(x,z,id%2?1.f:-1.f);
        float ca=twist==0?c:cosf(yaw+twist),sa=twist==0?s:sinf(yaw+twist);
        float nc=opening==0?ca:cosf(yaw+twist+opening);
        float ns=opening==0?sa:sinf(yaw+twist+opening);
        normals.push_back({(nc*nx+ns*nz)/127,ny/127,(nc*nz-ns*nx)/127});
        float wx=base.x+c*shift+ca*x+sa*z, wz=base.z-s*shift+ca*z-sa*x;
        y=heightAt(y);
        if(fatal) y=std::max(.008f,y)+floorY(wx,wz);
        if(gait>0) {
            auto p=custom->sample(pose.size(),phase,run);
            wx=Lerp(wx,base.x+c*p.x+s*p.z,gait);
            wz=Lerp(wz,base.z+c*p.z-s*p.x,gait);
            y=Lerp(y,p.y,gait);
        }
        pose.push_back({wx,base.y+y,wz});
    }
}

void Walker::draw(bool shadowPass,bool studio,const Matrix* hands) const {
    if(vehicle.mounted) {
        vehicle.beginDraw();
        if(vehicle.car() || vehicle.plane()) { rlPopMatrix(); return; }
    }
    if(hands) {
        rlPushMatrix();
        rlMultMatrixf(MatrixToFloat(*hands));
    }
    const auto& model=custom?custom->mesh:outfit(identity);
    rlBegin(RL_TRIANGLES);
    rlTexCoord2f(2,0); // Plain material
    for(auto f:model.tris) {
        if(hands) {
            int joint=model.verts[f.a].joint;
            bool kicking=attacking() && strike>=Strike::LeftKick && strike<=Strike::RightStomp;
            if(joint<(kicking?2:8) || joint>=12) continue;
        }
        auto a=pose[f.a], b=pose[f.b], c=pose[f.c];
        if(shadowPass) {
            rlVertex3f(a.x,a.y,a.z);
            rlVertex3f(b.x,b.y,b.z);
            rlVertex3f(c.x,c.y,c.z);
            continue;
        }
        bool smooth=Vector3LengthSqr(normals[f.a])>0;
        if(!smooth || studio) {
            auto n=Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b,a),Vector3Subtract(c,a)));
            rlNormal3f(n.x,n.y,n.z);
            if(studio) {
                float light=.77f+.32f*Vector3DotProduct(n,{-.45f,.59f,.67f});
                auto shade=[&](unsigned value) { return std::min(255u,unsigned((value&255)*light)); };
                f.rgb=(shade(f.rgb>>16)<<16)|(shade(f.rgb>>8)<<8)|shade(f.rgb);
            }
        }
        rlColor4ub(f.rgb>>16,(f.rgb>>8)&255,f.rgb&255,255);
        for(auto i:{f.a,f.b,f.c}) {
            auto v=pose[i], n=normals[i];
            if(smooth) rlNormal3f(n.x,n.y,n.z);
            rlVertex3f(v.x,v.y,v.z);
        }
    }
    if(equipped!=Weapon::None) drawWeapon();
    rlTexCoord2f(0,0);
    rlNormal3f(0,1,0);
    rlEnd();
    if(hands) rlPopMatrix();
    if(vehicle.mounted) rlPopMatrix();
}

// Local +Z runs from the grip to the tip. Submit flat facets in the same
// triangle batch as Flux so the equipment participates in both lighting passes.
void Walker::drawPickup(Weapon item,Vector3 base) {
    Walker display;
    display.equipped=item;
    display.grip={base.x-.21f,base.y+.11f,base.z-.08f};
    display.gripRight={.36f,0,-.933f};
    display.gripUp={0,1,0};
    display.gripForward={.933f,0,.36f};
    rlBegin(RL_TRIANGLES);
    rlTexCoord2f(2,0);
    display.drawWeapon();
    rlTexCoord2f(0,0);
    rlEnd();
}

static float barrelEnd(Weapon item) {
    return item==Weapon::Pistol?.235f:item==Weapon::Shotgun?.78f:item==Weapon::Launcher?.54f:
           item==Weapon::Lewis?.87f:item==Weapon::Minimi?.765f:.68f;
}

Vector3 Walker::muzzle() const {
    return Vector3Add(grip,Vector3Add(Vector3Scale(gripForward,barrelEnd(equipped)),Vector3Scale(gripUp,.107f)));
}

void Walker::drawWeapon() const {
    ReloadPose load(equipped,reloadPhase);
    Vector3 offset{};
    float coverAngle=0;
    auto point=[&](float x,float y,float z) {
        if(coverAngle>0) {
            // Hinge the M249 rail, sight and cover at the front of the receiver.
            float dy=y-.15f,dz=z-.221f;
            y=.15f+dy*cosf(coverAngle)-dz*sinf(coverAngle);
            z=.221f+dy*sinf(coverAngle)+dz*cosf(coverAngle);
        }
        x+=offset.x; y+=offset.y; z+=offset.z;
        return Vector3Add(grip,Vector3Add(Vector3Scale(gripRight,x),
            Vector3Add(Vector3Scale(gripUp,y),Vector3Scale(gripForward,z))));
    };
    auto triangle=[](Vector3 a,Vector3 b,Vector3 c,unsigned rgb) {
        auto n=Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b,a),Vector3Subtract(c,a)));
        rlNormal3f(n.x,n.y,n.z);
        rlColor4ub(rgb>>16,(rgb>>8)&255,rgb&255,255);
        for(auto v:{a,b,c}) rlVertex3f(v.x,v.y,v.z);
    };
    auto quad=[&](Vector3 a,Vector3 b,Vector3 c,Vector3 d,unsigned color) {
        triangle(a,b,c,color);
        triangle(a,c,d,color);
    };
    if(ranged()) {
        auto box=[&](float x,float y,float z,float w,float h,float d,unsigned tint) {
            Vector3 v[8];
            for(int i=0;i<8;i++)
                v[i]=point(x+(i&1?w:-w),y+(i&2?h:-h),z+(i&4?d:-d));
            quad(v[0],v[2],v[3],v[1],tint);
            quad(v[4],v[5],v[7],v[6],tint);
            quad(v[0],v[4],v[6],v[2],tint);
            quad(v[1],v[3],v[7],v[5],tint);
            quad(v[0],v[1],v[5],v[4],tint);
            quad(v[2],v[6],v[7],v[3],tint);
        };
        constexpr unsigned black=0x202631,steel=0x556274,wood=0xb86c37;
        if(equipped==Weapon::Minimi) {
            constexpr unsigned olive=0x58603d,shadow=0x353e2b,iron=0x39424b,rail=0x77818b;
            float end=barrelEnd(equipped);
            // Shoulder stock, grip, receiver, feed cover and sight rail.
            box(0,.084f,-.173f,.037f,.039f,.14f,iron);
            box(0,.052f,-.238f,.044f,.057f,.076f,black);
            box(0,.061f,-.318f,.048f,.079f,.012f,iron);
            box(0,-.005f,0,.029f,.085f,.036f,black);
            box(0,.092f,.078f,.052f,.055f,.179f,iron);
            coverAngle=.48f*load.open;
            box(0,.15f,.066f,.055f,.019f,.155f,black);
            for(int i=0;i<10;i++) box(0,.173f,-.046f+.023f*i,.033f,.006f,.007f,steel);
            box(0,.19f,-.074f,.025f,.026f,.013f,iron);
            coverAngle=0;
            box(-.054f,.11f,.093f,.004f,.017f,.058f,black);
            // Fabric ammunition pouch with a reinforced lid and exposed belt.
            offset=load.offset;
            box(.014f,-.046f,.148f,.087f,.091f,.077f,olive);
            box(.014f,.036f,.148f,.094f,.015f,.084f,shadow);
            for(float s:{-1.f,1.f}) {
                box(.014f+s*.087f,-.048f,.148f,.005f,.085f,.014f,shadow);
                box(.014f+s*.092f,-.012f,.148f,.004f,.013f,.016f,steel);
            }
            for(int i=0;i<6;i++) {
                float a=i*.34f;
                float x=.055f+.057f*cosf(a),y=.056f+.071f*sinf(a);
                box(x,y,.14f,.009f,.009f,.042f,0xc09449);
                box(x,y,.133f,.011f,.011f,.013f,black);
                box(x,y,.19f,.006f,.006f,.01f,0xa65a34);
            }
            offset={};
            // Vented handguard, gas tube, folded bipod and front sight.
            box(0,.083f,.355f,.047f,.053f,.119f,shadow);
            for(int i=0;i<8;i++) box(0,.083f,.25f+i*.029f,.052f,.056f,.009f,olive);
            box(0,.065f,.541f,.018f,.017f,.078f,iron);
            for(float s:{-1.f,1.f}) {
                box(s*.048f,.05f,.483f,.01f,.012f,.121f,black);
                box(s*.048f,.05f,.368f,.017f,.018f,.021f,steel);
            }
            box(0,.116f,.608f,.03f,.054f,.018f,iron);
            box(0,.181f,.608f,.009f,.023f,.009f,black);
            for(int i=0;i<12;i++) {
                auto rim=[&](int k,float r,float z) {
                    return point(r*cosf(k*PI/6),.107f+r*sinf(k*PI/6),z);
                };
                auto section=[&](float z,float r,float next,float radius,unsigned color) {
                    quad(rim(i,r,z),rim(i+1,r,z),rim(i+1,radius,next),rim(i,radius,next),color);
                };
                section(.46f,.021f,end-.068f,.021f,steel);
                section(end-.068f,.021f,end-.059f,.033f,rail);
                section(end-.059f,.033f,end,.033f,black);
                section(end,.033f,end,.018f,rail);
                triangle(rim(i,.018f,end),rim(i+1,.018f,end),point(0,.107f,end-.03f),0x101419);
            }
            return;
        }
        bool bb=equipped==Weapon::BBGun,launcher=equipped==Weapon::Launcher;
        unsigned trim=bb?0x2bcac4:launcher?0xd8a037:equipped==Weapon::Lewis?0x894926:wood;
        box(0,0,0,.032f,.098f,.043f,black);
        if(equipped==Weapon::Pistol) {
            offset=load.offset;
            box(0,-.043f,0,.023f,.067f,.033f,steel);
            box(0,-.112f,0,.034f,.009f,.044f,black);
            offset={};
            box(0,.095f,.079f,.04f,.038f,.145f,0x8897a5);
            box(0,.103f,.222f,.027f,.024f,.013f,black);
            box(0,.14f,.19f,.01f,.009f,.014f,0xe95532);
            for(int i=0;i<4;i++) box(0,.096f,-.043f+i*.017f,.041f,.023f,.004f,steel);
            return;
        }
        box(0,.073f,-.172f,.047f,.053f,.14f,trim);
        box(0,.059f,-.309f,.052f,.08f,.016f,black);
        box(0,.088f,.093f,.056f,.058f,.165f,steel);
        float end=barrelEnd(equipped);
        if(equipped==Weapon::Lewis) {
            // Ribbed pan above the receiver, with a raised central hub.
            constexpr unsigned gunmetal=0x35404a,edge=0x75838a;
            box(0,.151f,.115f,.062f,.018f,.072f,black);
            offset=load.offset;
            for(int i=0;i<24;i++) {
                auto pan=[&](int k,float r,float y) {
                    float a=k*PI/12;
                    return point(r*sinf(a),y,.115f+r*cosf(a));
                };
                auto band=[&](float r,float y,float radius,float height,unsigned color) {
                    quad(pan(i,r,y),pan(i+1,r,y),pan(i+1,radius,height),pan(i,radius,height),color);
                };
                triangle(point(0,.161f,.115f),pan(i+1,.157f,.161f),pan(i,.157f,.161f),black);
                band(.157f,.161f,.157f,.212f,i%2?black:gunmetal);
                band(.157f,.212f,.149f,.22f,edge);
                band(.149f,.22f,.047f,.22f,i%2?gunmetal:steel);
                band(.047f,.22f,.039f,.235f,black);
                triangle(point(0,.235f,.115f),pan(i,.039f,.235f),pan(i+1,.039f,.235f),edge);
            }
            offset={};
            // Long cylindrical cooling shroud with a flared lip and recessed muzzle.
            for(int i=0;i<16;i++) {
                auto rim=[&](int k,float r,float z) {
                    return point(r*cosf(k*PI/8),.107f+r*sinf(k*PI/8),z);
                };
                auto shell=[&](float r,float z,float radius,float next,unsigned color) {
                    quad(rim(i,r,z),rim(i+1,r,z),rim(i+1,radius,next),rim(i,radius,next),color);
                };
                shell(.055f,.21f,.055f,.30f,black);
                shell(.055f,.30f,.051f,.32f,edge);
                shell(.051f,.32f,.051f,end-.09f,gunmetal);
                shell(.051f,end-.09f,.061f,end-.07f,steel);
                shell(.061f,end-.07f,.061f,end,black);
                shell(.061f,end,.045f,end,edge);
                triangle(rim(i,.045f,end),rim(i+1,.045f,end),point(0,.107f,end-.04f),0x101419);
            }
            box(0,.175f,end-.105f,.009f,.029f,.013f,black);
            box(0,.055f,-.26f,.048f,.071f,.046f,trim);
        } else if(launcher) {
            box(0,.026f,.237f,.024f,.013f,.105f,steel);
            offset.z=.16f*load.open;
            for(int i=0;i<12;i++) {
                auto rim=[&](int k,float r,float z) {
                    return point(r*cosf(k*PI/6),.107f+r*sinf(k*PI/6),z);
                };
                quad(rim(i,.105f,.16f),rim(i+1,.105f,.16f),rim(i+1,.105f,end),rim(i,.105f,end),black);
                quad(rim(i,.105f,end),rim(i+1,.105f,end),rim(i+1,.077f,end),rim(i,.077f,end),trim);
                triangle(rim(i,.077f,end),rim(i+1,.077f,end),point(0,.107f,end-.04f),0x13161d);
                triangle(rim(i+1,.105f,.16f),rim(i,.105f,.16f),point(0,.107f,.16f),trim);
            }
            offset={};
            box(0,.195f,.045f,.018f,.047f,.02f,black);
        } else {
            box(0,.107f,(end+.17f)/2,.029f,.029f,(end-.17f)/2,black);
            box(0,.055f,.345f,.049f,.041f,.12f,trim);
            if(bb) {
                offset=load.offset;
                box(0,-.018f,.135f,.031f,.078f,.037f,black);
                box(0,-.096f,.135f,.034f,.01f,.041f,trim);
                offset={};
                box(0,.185f,.067f,.034f,.045f,.115f,black);
                box(0,.107f,end-.025f,.035f,.035f,.026f,0xff6e22);
            } else {
                box(0,.051f,.593f,.023f,.023f,.139f,steel);
                for(int i=0;i<5;i++) box(0,.055f,.255f+.04f*i,.051f,.043f,.007f,0x693f28);
            }
        }
        if((launcher || equipped==Weapon::Shotgun) && reloadPhase>.24f && reloadPhase<.76f) {
            offset=load.offset;
            float r=launcher?.047f:.019f,y=launcher?.107f:.005f,z=launcher?.25f:.145f;
            auto rim=[&](int i,float depth) {
                return point(r*cosf(i*PI/6),y+r*sinf(i*PI/6),z+depth);
            };
            for(int i=0;i<12;++i) {
                quad(rim(i,-.045f),rim(i+1,-.045f),rim(i+1,.05f),rim(i,.05f),launcher?0x657445:0xbf3625);
                quad(rim(i,-.06f),rim(i+1,-.06f),rim(i+1,-.045f),rim(i,-.045f),0xd7a448);
                triangle(point(0,y,z-.06f),rim(i+1,-.06f),rim(i,-.06f),0xd7a448);
                triangle(point(0,y,z+.05f),rim(i,.05f),rim(i+1,.05f),black);
            }
        }
        return;
    }
    struct Ring { float z,r; unsigned color; };
    auto turned=[&](const Ring* rings,int count) {
        for(int i=0;i<12;i++) {
            float a=i*PI/6,b=(i+1)*PI/6;
            auto at=[&](Ring r,float angle) { return point(r.r*cosf(angle),r.r*sinf(angle),r.z); };
            triangle(point(0,0,rings[0].z),at(rings[0],b),at(rings[0],a),rings[0].color);
            for(int k=1;k<count;k++) {
                auto p=rings[k-1],q=rings[k];
                quad(at(p,a),at(p,b),at(q,b),at(q,a),p.color);
            }
            auto end=rings[count-1];
            triangle(point(0,0,end.z),at(end,a),at(end,b),end.color);
        }
    };
    if(equipped==Weapon::BaseballBat) {
        constexpr unsigned maple=0xe2a461,tape=0x302b30,red=0xa83124;
        constexpr Ring bat[]={
            {-.145f,.022f,maple},{-.139f,.029f,maple},{-.124f,.029f,maple},
            {-.116f,.016f,tape},{.112f,.017f,red},{.129f,.017f,maple},
            {.232f,.018f,maple},{.465f,.034f,maple},{.53f,.036f,red},
            {.548f,.036f,maple},{.56f,.036f,red},{.567f,.036f,maple},
            {.68f,.036f,maple},{.692f,.033f,maple},{.698f,.026f,0xbb7847}};
        turned(bat,sizeof bat/sizeof *bat);
        return;
    }
    constexpr Ring handle[]={
        {-.123f,.024f,0xb58046},{-.11f,.026f,0x633824},{-.09f,.021f,0x462c23},
        {.088f,.022f,0x996437},{.096f,.036f,0xc08c52},{.11f,.036f,0x483522}};
    turned(handle,sizeof handle/sizeof *handle);

    // A dark spine, brushed steel flats and a bright bevel along the belly.
    struct Slice { float z,edge,spine; };
    constexpr Slice blade[]={{.11f,-.029f,.023f},{.36f,-.045f,.026f},
        {.48f,-.058f,.032f},{.538f,-.047f,.04f},{.585f,-.01f,.047f},{.616f,.044f,.051f}};
    Vector3 prev[5]{};
    for(auto section:blade) {
        auto [z,edge,spine]=section;
        float bevel=edge+std::min(.014f,(spine-edge)*.5f);
        Vector3 next[]={point(0,edge,z),point(.005f,bevel,z),point(.005f,spine,z),
                        point(-.005f,spine,z),point(-.005f,bevel,z)};
        constexpr unsigned colors[]={0xf2fbff,0x95afc1,0x415061,0x95afc1,0xf2fbff};
        if(z!=blade[0].z) for(int i=0;i<5;i++) {
            int j=(i+1)%5;
            quad(prev[i],prev[j],next[j],next[i],colors[i]);
        }
        std::copy_n(next,5,prev);
    }
    for(int i=1;i<4;i++) triangle(prev[0],prev[i],prev[i+1],0xd8e1ec);
}

static void testFight() {
    for(int roll=0;roll<4;roll++) {
        if(selectStrike(false,roll)!=Strike(roll) ||
           selectStrike(true,roll)!=(roll%2?Strike::RightStomp:Strike::LeftStomp))
            throw std::runtime_error("Incorrect random fight pool");
    }
    World arena;
    arena.trees.push_back({{0,1.1f},8,42});
    arena.banks.push_back({{0,.73f},{0,-1},0,1});
    MapStream stream(std::move(arena));
    auto nearest=stream.targetAhead({},{0,1});
    if(!nearest || !nearest->low() || fabsf(nearest->top-.18f)>.001f)
        throw std::runtime_error("Stone should take precedence over distant trunk");
    if(stream.targetAhead({},{0,-1}) || stream.targetAhead({},{1,0}) ||
       stream.targetAhead({0,-2},{0,1}))
        throw std::runtime_error("Target outside facing or reach");
    Walker fighter;
    Strike stomp=fighter.fight(stream,{});
    if((stomp!=Strike::LeftStomp && stomp!=Strike::RightStomp) || fighter.fight(stream,{0,3})!=stomp)
        throw std::runtime_error("Stomp selection or interruption");
    auto trunk=stream.targetAhead({0,2},{0,-1});
    if(!trunk || trunk->low()) throw std::runtime_error("Trunk target");
    stream.reset(demo());
    auto wall=stream.targetAhead({10,6.5f},{0,1});
    if(!wall || wall->low() || fabsf(wall->distance-.5f)>.001f)
        throw std::runtime_error("Wall facing test");
    for(Point p:{Point{10,6.5f},Point{}}) {
        Walker fresh;
        auto move=fresh.fight(stream,p);
        if(move==Strike::LeftStomp || move==Strike::RightStomp)
            throw std::runtime_error("Unexpected stomp without low target");
    }
    for(const auto& patch:stream.active().banks) {
        if(patch.radius()==0) continue;
        Point p=patch.stone()-Point{0,.6f};
        if(!stream.active().walkable(p)) continue;
        auto target=stream.targetAhead(p,{0,1});
        if(target && target->low()) return;
    }
    throw std::runtime_error("No reachable stones in the offline district");
}

void Walker::testRig(Survivor id) {
    const auto& vertices=outfit(id).verts;
    float scale=looks[int(id)].height;
    for(int g=int(Weapon::Pistol);g<int(Weapon::Count);g++) {
        auto gun=Weapon(g);
        Walker shooter;
        shooter.select(id);
        shooter.equip(gun);
        shooter.fightEnemy({0,1},true);
        int contacts=0;
        for(int i=0;i<90;i++) {
            shooter.update({},0,0,1.f/60,0,0);
            auto tip=shooter.muzzle();
            if(!std::isfinite(tip.x+tip.y+tip.z) || tip.y<.72f || tip.z<.62f)
                throw std::runtime_error("Invalid ranged pose");
            contacts+=shooter.atContact();
        }
        if(contacts!=1 || shooter.attacking()) throw std::runtime_error("Incorrect shot timing");
        for(bool firstPerson:{false,true}) {
            auto start=shooter.muzzle();
            float movement=0;
            for(int i=0;i<=24;++i) {
                shooter.poseReload(i/24.f);
                shooter.update({},0,0,1.f/60,0,0,{0,1},firstPerson);
                auto tip=shooter.muzzle();
                if(!std::isfinite(tip.x+tip.y+tip.z) || shooter.atContact())
                    throw std::runtime_error("Invalid reload pose");
                movement=std::max(movement,Vector3Distance(start,tip));
            }
            if(movement<.06f) throw std::runtime_error("Missing reload motion");
        }
    }
    // Sample both arcs around the actual damage event, including low attacks.
    for(auto item:{Weapon::BaseballBat,Weapon::Machete}) for(bool low:{false,true}) {
        Walker w;
        w.select(id);
        w.equip(item);
        w.fightEnemy({0,1},low);
        bool bat=item==Weapon::BaseballBat;
        Vector3 previous{};
        for(int i=0;i<=100;i++) {
            w.update({},0,0,i?w.duration/100:0,0,0);
            auto tip=Vector3Add(w.grip,Vector3Scale(w.gripForward,bat?.698f:.616f));
            if(!std::isfinite(tip.x+tip.y+tip.z) || tip.y<0 ||
               (i && Vector3Distance(previous,tip)>.25f))
                throw std::runtime_error("Discontinuous swing "+std::to_string(int(item))+" frame "+std::to_string(i));
            if(i==50 && (fabsf(tip.x)>.18f || tip.z<1.1f ||
               (low?(tip.y<.12f || tip.y>.59f):(tip.y<.92f || tip.y>1.6f))))
                throw std::runtime_error("Weapon missed contact "+std::to_string(tip.x)+" "+std::to_string(tip.y)+" "+std::to_string(tip.z));
            if(bat && i>=28 && i<=72) {
                Vector3 glove{};
                int count=0;
                for(size_t n=0;n<w.pose.size();n++) if(vertices[n].joint==11 && vertices[n].y==805) {
                    glove=Vector3Add(glove,w.pose[n]);
                    ++count;
                }
                auto handle=Vector3Subtract(w.grip,Vector3Scale(w.gripForward,.067f));
                if(!count || Vector3Distance(Vector3Scale(glove,1.f/count),handle)>.032f)
                    throw std::runtime_error("Loose bat grip at "+std::to_string(i));
            }
            previous=tip;
        }
    }
    for(auto item:{Weapon::None,Weapon::BaseballBat,Weapon::Machete}) {
        Walker victim;
        victim.select(id);
        victim.equip(item);
        victim.takeHit({1,1},false,false);
        for(int i=0;i<20;i++) victim.update({},0,0,1.f/30,0,0);
        if(victim.reacting()) throw std::runtime_error("Recoil failed to recover");
        victim.fightEnemy({0,1},false);
        victim.takeHit({0,-1},true,true);
        if(victim.fallen() || victim.attacking()) throw std::runtime_error("Invalid fatal hit");
        for(int i=0;i<50;i++) victim.update({},0,0,1.f/30,.12f,-.08f);
        if(!victim.fallen() || victim.atContact()) throw std::runtime_error("Unfinished collapse");
        auto body=victim.pose;
        victim.update({},0,0,.05f,.12f,-.08f);
        for(size_t i=0;i<body.size();i++) {
            auto p=body[i];
            float height=p.y-.12f*p.x+.08f*p.z;
            if(!std::isfinite(height) || height<0 || height>.55f || Vector3Distance(p,victim.pose[i])>.001f)
                throw std::runtime_error("Player did not settle on slope, joint "+std::to_string(vertices[i].joint)+
                    " at rest y="+std::to_string(vertices[i].y)+", z="+std::to_string(vertices[i].z)+
                    ", height="+std::to_string(height)+", drift="+std::to_string(Vector3Distance(p,victim.pose[i])));
        }
    }
    for(int fps:{20,60,120}) {
        float dt=1.f/fps;
        for(int i=0;i<6;i++) {
            Walker fighter;
            fighter.select(id);
            if(!fighter.attack(Strike(i)) || fighter.attack(Strike(i)))
                throw std::runtime_error("Unexpected strike interruption");
            int side=1-i%2;
            float reach=0,high=0;
            bool landed=false;
            for(int frame=0;frame<fps;frame++) {
                fighter.update({},0,0,dt,0,0);
                float support=10,sole=10;
                for(size_t n=0;n<fighter.pose.size();n++) {
                    auto v=fighter.pose[n];
                    int joint=vertices[n].joint;
                    if(!std::isfinite(v.x+v.y+v.z) || v.y<-.025f)
                        throw std::runtime_error("Invalid strike pose");
                    if(joint==7-side) support=std::min(support,v.y);
                    if(joint==6+side) sole=std::min(sole,v.y);
                    if(joint==(i<2?10:6)+side) reach=std::max(reach,v.z);
                }
                if(support>.03f) throw std::runtime_error("Support foot left ground");
                high=std::max(high,sole);
                if(high>.4f && sole<.025f && fighter.elapsed<.6f) landed=true;
            }
            if((fighter.guardRemaining>0)!=(i<4))
                throw std::runtime_error("Unexpected guard activation");
            if(fighter.attacking() || (i<2 && reach<.8f) ||
               (i>=2 && i<4 && high<1.35f*scale) || (i>=4 && (!landed || high>.8f*scale)))
                throw std::runtime_error("Strike "+std::to_string(i)+" failed at "+std::to_string(fps)+
                    " fps, reach "+std::to_string(reach)+", height "+std::to_string(high));
        }
        Walker strafe;
        strafe.select(id);
        for(Point direction:Path{{1,0},{0,-1},{-1,0},{0,1}}) {
            for(int frame=0;frame<fps;frame++) {
                auto step=direction*(Walker::walkSpeed*dt);
                strafe.update({},step.x,step.z,dt,0,0,{0,1});
                float sole=10;
                for(size_t i=0;i<strafe.pose.size();i++) {
                    if(vertices[i].joint!=6 && vertices[i].joint!=7) continue;
                    sole=std::min(sole,strafe.pose[i].y);
                }
                if(sole<-.04f || sole>.04f || strafe.facing().z<.999f)
                    throw std::runtime_error("Directional step lost ground contact or aim");
            }
        }
        Walker guard;
        guard.select(id);
        auto gloveHeight=[&]() {
            float y=0;
            for(size_t n=0;n<guard.pose.size();n++)
                if(vertices[n].joint==11 && vertices[n].y<820) y=std::max(y,guard.pose[n].y);
            return y/scale;
        };
        guard.attack(Strike::RightPunch);
        for(int frame=1;frame<=13*fps;frame++) {
            if(frame==2*fps+1) guard.attack(Strike::LeftKick);
            if(frame==8*fps+1) guard.attack(Strike::RightStomp);
            bool walking=frame>4*fps && frame<=5*fps;
            guard.update({},0,walking?Walker::walkSpeed*dt:0,dt,0,0);
            if((frame==fps || frame==3*fps || frame==6*fps || frame==12*fps) && gloveHeight()<1.4f)
                throw std::runtime_error("Fighting idle dropped before timeout");
            if((frame==5*fps || frame==13*fps) && gloveHeight()>1.15f)
                throw std::runtime_error("Guard did not release for movement or timeout");
        }
        Walker w;
        w.select(id);
        for(int frame=0;frame<5*fps;frame++) {
            float speed=frame<fps?Walker::walkSpeed:frame<3*fps?Walker::runSpeed:0;
            bool turned=frame>=2*fps;
            w.update({},turned?speed*dt:0,turned?0:speed*dt,dt,0,0);
            float sole=10;
            for(size_t i=0;i<w.pose.size();i++) {
                auto p=w.pose[i];
                if(!std::isfinite(p.x+p.y+p.z) || p.y<-.04f || p.y>2.2f*scale)
                    throw std::runtime_error("Walker pose outside expected bounds");
                if(vertices[i].joint==6 || vertices[i].joint==7)
                    sole=std::min(sole,p.y);
            }
            if(frame<fps && sole>.04f) throw std::runtime_error("Both boots airborne while walking");
            if(frame==2*fps-1 && w.tails[0][3].angle<.35f)
                throw std::runtime_error("Coat did not trail during run");
        }
        for(auto& tail:w.tails) for(auto link:tail)
            if(fabsf(link.angle-.035f)>.001f || fabsf(link.sway)>.001f)
                throw std::runtime_error("Coat did not settle");
    }
}

void testWalker() {
    testFight();
    for(int i=0;i<int(Survivor::Count);i++) {
        try { Walker::testRig(Survivor(i)); }
        catch(const std::exception& e) { throw std::runtime_error(std::string(looks[i].name)+" - "+e.what()); }
    }
}
