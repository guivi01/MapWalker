#include "character.h"
#include "streaming.h"
#include <rlgl.h>
#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace {
struct FluxVertex { short x,y,z; unsigned short joint; signed char nx,ny,nz; };
struct FluxFace { unsigned short a,b,c; unsigned rgb; };
#include "assets/flux.inc"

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
Step foot(float phase,float stride,float stance,float run,float motion) {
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
    float roll=std::max(.115f*sinf(pitch),-.231f*sinf(pitch));
    return {forward*motion,(lift+roll)*motion,pitch*motion};
}

float ramp(float t,float start,float end) {
    float u=std::clamp((t-start)/(end-start),0.f,1.f);
    return u*u*(3-2*u);
}

// Normalized timing separates preparation, contact and recovery. A character
// looking along +Z has its anatomical left on the positive X side.
struct Action {
    float side,guard,punch,knee,kick,raise,plant,impact,twist,weight;
    float drive=0,follow=0,low=0;
    Action(Strike move,float t,bool lowSwing) {
        side=(move==Strike::LeftPunch || move==Strike::LeftKick || move==Strike::LeftStomp)?1.f:-1.f;
        bool fist=move==Strike::LeftPunch || move==Strike::RightPunch;
        bool high=move==Strike::LeftKick || move==Strike::RightKick;
        guard=ramp(t,0,.23f)*(1-ramp(t,.71f,1));
        punch=fist?ramp(t,.23f,.435f)*(1-ramp(t,.49f,.76f)):0;
        knee=high?ramp(t,.10f,.34f)*(1-ramp(t,.69f,.96f)):0;
        kick=high?ramp(t,.33f,.48f)*(1-ramp(t,.54f,.71f)):0;
        float stomp=(move==Strike::LeftStomp || move==Strike::RightStomp)?ramp(t,.08f,.39f):0;
        raise=stomp*(1-ramp(t,.46f,.585f));
        plant=stomp*(1-ramp(t,.75f,.98f));
        impact=stomp*ramp(t,.51f,.605f)*(1-ramp(t,.62f,.83f));
        twist=side*(fist?.18f*guard-.61f*punch:.22f*knee+.15f*kick-.15f*plant);
        weight=-side*(.09f*knee+.083f*raise+.025f*guard);
        if(move==Strike::BatSwing || move==Strike::MacheteSlash) {
            bool bat=move==Strike::BatSwing;
            guard=ramp(t,0,.31f)*(1-ramp(t,.69f,1));
            drive=ramp(t,.31f,.50f);
            follow=ramp(t,.50f,.69f);
            low=lowSwing?drive*guard:0;
            // Coil over the right hip, square up at contact, then carry through.
            twist=guard*(bat?-.94f+2.01f*ramp(t,.29f,.65f):-.38f+.91f*ramp(t,.27f,.62f));
            weight=guard*(-.065f+.1f*drive);
        }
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
    if(fatal || attacking()) return false;
    auto weapon=weaponAttack();
    if(weapon ? move!=weapon->move : move==Strike::BatSwing || move==Strike::MacheteSlash) return false;
    lowSwing=false;
    strike=move;
    stompReach=.32f;
    stompHeight=0;
    elapsed=0;
    switch(move) {
        case Strike::LeftPunch: case Strike::RightPunch: duration=.57f; break;
        case Strike::LeftKick: case Strike::RightKick: duration=.91f; break;
        case Strike::LeftStomp: case Strike::RightStomp: duration=.84f; break;
        case Strike::BatSwing: case Strike::MacheteSlash: duration=weapon->duration; break;
    }
    if(!weapon && !targetsCrawler()) guardRemaining=10;
    return true;
}

void Walker::update(Vector3 base,float dx,float dz,float dt,float slopeX,float slopeZ,Point look) {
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
    float hitTime=duration*(armed?.5f:targetsCrawler()?.585f:strike>=Strike::LeftKick?.48f:.435f);
    contact=elapsed<hitTime && elapsed+dt>=hitTime;
    elapsed=std::min(elapsed+dt,duration);
    Action action(strike,attacking()?elapsed/duration:0.f,lowSwing);
    float distance=hypotf(dx,dz);
    float speed=distance/std::max(dt,.001f);
    float ease=1-expf(-14*dt);
    time+=dt;
    motion+=(std::min(1.f,speed/walkSpeed)-motion)*ease;
    run+=(std::clamp((speed-walkSpeed)/(runSpeed-walkSpeed),0.f,1.f)-run)*(1-expf(-9*dt));
    float stride=1.46f+1.58f*run;
    float stance=.565f-.285f*run;
    float turn=0;
    bool aiming=look.x!=0 || look.z!=0;
    if(!fatal && (aiming || distance>.00001f) && !(armed && (attacking() || contact))) {
        float goal=aiming?atan2f(look.x,look.z):atan2f(dx,dz);
        turn=remainderf(goal-yaw,2*PI)*(aiming?1.f:ease);
        yaw=remainderf(yaw+turn,2*PI);
    }
    float c=cosf(yaw),s=sinf(yaw);
    if(distance>.00001f) {
        phase=fmodf(phase+distance/stride,1.f);
        along=aiming?(s*dx+c*dz)/distance:1.f;
        across=aiming?(c*dx-s*dz)/distance:0.f;
    }
    float cycle=2*PI*(phase-stance*.5f);
    float swing=sinf(cycle)*motion;
    float shift=-.038f*cosf(cycle)*motion*(1-.65f*run);
    float bob=-.008f+.004f*sinf(time*2)-motion*(.05f+.035f*run
                  -(.039f-.074f*run)*cosf(2*cycle));
    // The strike takes over the upper body until recovery. Keep the lead
    // foot forward through consecutive punches and soften the stance in motion.
    float stanceWeight=armed?action.guard:ramp(guardBlend,0,1)*(1-motion);
    float ready=armed?0:stanceWeight*(1-action.guard);
    float rock=sinf(3.6f*time);
    float breath=sinf(5.1f*time);
    action.weight+=.021f*rock*ready;
    action.twist-=(.18f+.032f*rock)*ready;
    bob-=(.055f+.009f*breath)*ready;
    shift+=action.weight;
    bob-=.05f*action.guard+.048f*action.punch+.11f*action.impact;
    bob-=.18f*action.low;
    // Fold toward a low bite, or rock away from a blow to the torso.
    bob-=(lowHit?.145f:.066f)*shock;
    shift-=hitSide*.075f*recoil;
    action.twist+=hitSide*(lowHit?.19f:.34f)*recoil;
    shift=blend(shift,-hitSide*.065f);
    bob=blend(bob,-.09f-.73f*drop+.035f*bounce);
    ready*=1-fall;
    Step feet[2];
    float sideStep[2];
    for(int k=0;k<2;k++) {
        auto& f=feet[k];
        f=foot(fmodf(phase+.5f*k,1.f),stride,stance,run,motion);
        float side=k?1.f:-1.f;
        // Project the stride into the independently aimed body frame.
        // Limit inward travel so the boots never cross while strafing.
        sideStep[k]=side*std::clamp(side*across*f.forward,-.055f,.23f);
        f.forward*=along;
        f.pitch*=along;
        f.forward+=side*.145f*stanceWeight*(1-action.plant);
        if(side==action.side) {
            f.forward+=stompReach*action.plant;
            f.lift+=.5f*action.raise+.072f*sinf(PI*action.plant);
            f.pitch+=.17f*action.raise;
        }
        float lateral=shift-action.weight+side*.112f+sideStep[k];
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
    float lean=.045f*motion+.145f*run;
    lean+=(.094f+.013f*breath)*ready;
    lean+=.14f*action.punch-.18f*action.knee-.14f*action.kick+.24f*action.impact;
    if(armed) lean+=.16f*action.drive*action.guard+.39f*action.low;
    lean+=(lowHit?.52f:-.33f*hitFront)*recoil;
    // The pelvis hits first. The head follows the shoulders, then settles.
    lean=blend(lean,.22f-1.79f*ramp(t,.28f,.88f)+.10f*bounce);
    joints[0]=root.bend(.99f,0,-lean);
    joints[1]=joints[0].bend(1.64f,0,blend(.8f*lean+.015f*sinf(time*2)+.39f*hitFront*recoil,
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
        float elbow=.22f+.2f*motion+.8f*run+.10f*side*swing;
        float relaxed=1-action.guard-ready;
        arm=arm*relaxed+.31f*action.guard+(.67f+.074f*side+.038f*breath)*ready;
        elbow=elbow*relaxed+2.05f*action.guard+(2.09f-.14f*side+.035f*rock)*ready;
        if(armed && k==0) {
            bool bat=equipped==Weapon::BaseballBat;
            float raised=bat?.76f:1.87f;
            float extension=bat?1.24f:1.35f;
            float finish=lowSwing?.09f:.38f;
            arm+=(raised+(extension-raised)*action.drive-.31f-finish*action.follow)*action.guard-.24f*action.low;
            elbow+=((bat?1.21f:.86f)*(1-action.drive)+.26f*action.drive-2.05f)*action.guard;
        }
        if(side==action.side) {
            arm+=1.48f*action.punch-.81f*action.knee-.43f*action.plant;
            elbow-=1.95f*action.punch+.95f*action.knee+.53f*action.plant;
        } else {
            arm+=.35f*action.knee-.22f*action.punch;
        }
        arm=blend(arm+(.42f-.23f*side*hitSide)*shock,
            .76f+.47f*side*hitSide-.84f*settle-.47f*side*hitSide*settle);
        elbow=blend(elbow+.57f*shock,1.15f-.96f*settle);
        joints[8+k]=joints[0].bend(1.522f,0,arm);
        joints[10+k]=joints[8+k].bend(1.185f,-.035f,elbow);
        for(int step=0;step<steps;step++) {
            float kick=std::max(0.f,-f.forward)*(.18f+.18f*run);
            float trail=.035f+.135f*motion+.34f*run+kick;
            trail+=.28f*action.knee+.16f*action.kick+.18f*action.impact;
            float drift=.038f*turnRate+.25f*action.twist+side*(.19f*action.knee+.12f*action.raise);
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
    float torsoTwist=blend(swing*(.095f+.075f*run)+action.twist,0);
    // Follow the local ground plane once the body is lying across it.
    auto floorY=[&](float x,float z) {
        return drop*(slopeX*(x-base.x)+slopeZ*(z-base.z));
    };
    if(armed) {
        auto j=joints[10];
        float a=cosf(yaw+torsoTwist),b=sinf(yaw+torsoTwist);
        float x=-.34f+.169f*ready;
        float y=j.y+.805f*j.c+.077f*j.s, z=j.z+.077f*j.c-.805f*j.s;
        float opening=spreadArm(x,z,-1);
        grip={base.x+c*shift+a*x+b*z,base.y+y,base.z-s*shift+a*z-b*x};
        float pitch=atan2f(j.s,j.c)-.55f;
        bool bat=equipped==Weapon::BaseballBat;
        float arc=ramp(attacking()?elapsed/duration:0.f,.29f,.60f);
        float strikePitch=bat?.93f-1.20f*arc:1.95f-2.90f*arc;
        if(lowSwing) strikePitch+=action.follow*(bat?.2f:.58f);
        pitch+=(strikePitch-pitch)*action.guard-(bat?.74f:.53f)*action.low;
        a=cosf(yaw+torsoTwist+opening);
        b=sinf(yaw+torsoTwist+opening);
        grip.y+=floorY(grip.x,grip.z);
        pitch+=(atanf(slopeX*b+slopeZ*a)-pitch)*settle;
        float cp=cosf(pitch),sp=sinf(pitch);
        gripRight={a,0,-b};
        gripUp={-b*sp,cp,-a*sp};
        gripForward={b*cp,sp,a*cp};
    }
    pose.clear();
    normals.clear();
    for(auto v:vertices) {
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
            x-=action.weight*std::clamp((.99f-restY)/.88f,0.f,1.f);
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
        float opening=0;
        if(settle>0 && id>=8 && id<12) opening=spreadArm(x,z,id%2?1.f:-1.f);
        float ca=twist==0?c:cosf(yaw+twist),sa=twist==0?s:sinf(yaw+twist);
        float nc=opening==0?ca:cosf(yaw+twist+opening);
        float ns=opening==0?sa:sinf(yaw+twist+opening);
        normals.push_back({(nc*v.nx+ns*nz)/127,ny/127,(nc*nz-ns*v.nx)/127});
        float wx=base.x+c*shift+ca*x+sa*z, wz=base.z-s*shift+ca*z-sa*x;
        if(fatal) y=std::max(.008f,y)+floorY(wx,wz);
        pose.push_back({wx,base.y+y,wz});
    }
}

void Walker::draw() const {
    rlBegin(RL_TRIANGLES);
    rlTexCoord2f(2,0); // Plain material
    for(auto f:faces) {
        auto a=pose[f.a], b=pose[f.b], c=pose[f.c];
        bool smooth=Vector3LengthSqr(normals[f.a])>0;
        if(!smooth) {
            auto n=Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b,a),Vector3Subtract(c,a)));
            rlNormal3f(n.x,n.y,n.z);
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

void Walker::drawWeapon() const {
    auto point=[&](float x,float y,float z) {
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

void testWalker() {
    for(auto item:{Weapon::None,Weapon::BaseballBat,Weapon::Machete}) {
        Walker victim;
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
                throw std::runtime_error("Player did not settle on slope");
        }
    }
    testFight();
    for(int fps:{20,60,120}) {
        float dt=1.f/fps;
        for(int i=0;i<6;i++) {
            Walker fighter;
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
               (i>=2 && i<4 && high<1.35f) || (i>=4 && (!landed || high>.8f)))
                throw std::runtime_error("Strike "+std::to_string(i)+" failed at "+std::to_string(fps)+
                    " fps, reach "+std::to_string(reach)+", height "+std::to_string(high));
        }
        Walker guard;
        auto gloveHeight=[&]() {
            float y=0;
            for(size_t n=0;n<guard.pose.size();n++)
                if(vertices[n].joint==11 && vertices[n].y<820) y=std::max(y,guard.pose[n].y);
            return y;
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
        for(int frame=0;frame<5*fps;frame++) {
            float speed=frame<fps?Walker::walkSpeed:frame<3*fps?Walker::runSpeed:0;
            bool turned=frame>=2*fps;
            w.update({},turned?speed*dt:0,turned?0:speed*dt,dt,0,0);
            float sole=10;
            for(size_t i=0;i<w.pose.size();i++) {
                auto p=w.pose[i];
                if(!std::isfinite(p.x+p.y+p.z) || p.y<-.04f || p.y>2.2f)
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
