#include "navigation.h"
#include "character.h"
#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {
float length(Point p) { return hypotf(p.x,p.z); }
}

void MouseLook::face(Point forward) {
    yaw=atan2f(-forward.x,-forward.z);
    pitch=-.09f;
}

void MouseLook::turn(Vector2 delta) {
    constexpr float sensitivity=.0024f;
    yaw=remainderf(yaw-delta.x*sensitivity,2*PI);
    pitch=std::clamp(pitch-delta.y*sensitivity,-1.45f,1.45f);
}

Point MouseLook::back() const { return {sinf(yaw),cosf(yaw)}; }

FirstPersonView MouseLook::view(Point player,float ground,float stature) const {
    Point b=back();
    Vector3 eye{player.x,ground+.11f+1.62f*stature,player.z};
    Vector3 direction{-b.x*cosf(pitch),sinf(pitch),-b.z*cosf(pitch)};
    // Keep the eye stable and rotate the animated hands and muzzle together.
    Matrix offset=MatrixTranslate(-eye.x-.09f*b.x,.045f-eye.y,-eye.z-.09f*b.z);
    Matrix rotation=MatrixRotate({b.z,0,-b.x},pitch);
    Matrix hands=MatrixMultiply(MatrixMultiply(offset,rotation),MatrixTranslate(eye.x,eye.y,eye.z));
    return {{eye,Vector3Add(eye,direction),{0,1,0},72,CAMERA_PERSPECTIVE},{eye,direction},hands};
}

// The camera sits behind its target, so screen up points away from it.
Point movementStep(Point cameraBack,float right,float up,bool running,float dt) {
    Point d=Point{cameraBack.z,-cameraBack.x}*right-cameraBack*up;
    float magnitude=length(d);
    if(magnitude==0) return {};
    return d*(dt*(running?Walker::runSpeed:Walker::walkSpeed)/magnitude);
}

std::optional<Point> pickGround(const MapStream& map,Ray ray) {
    // Use the same NW-SE diagonal as Terrain::at. Reject cells whose XZ
    // footprint cannot intersect the ray before doing triangle tests.
    float nearest=std::numeric_limits<float>::max();
    std::optional<Point> result;
    constexpr float step=Terrain::step;
    for(auto& [key,w]:map.sections()) {
        Point offset=map.offset(key);
        float dy=w.terrain.seaLevelOffset-map.active().terrain.seaLevelOffset;
        for(int z=0;z<Terrain::cells;z++) for(int x=0;x<Terrain::cells;x++) {
            float a=offset.x+x*step-limit,b=offset.z+z*step-limit;
            float side=(a+step*.5f-ray.position.x)*ray.direction.z-(b+step*.5f-ray.position.z)*ray.direction.x;
            if(fabsf(side)>step*.708f) continue;
            auto h=&w.terrain.grid[z*(Terrain::cells+1)+x];
            Vector3 nw{a,h[0]+dy,b},se{a+step,h[Terrain::cells+2]+dy,b+step};
            for(Vector3 other:{Vector3{a+step,h[1]+dy,b},Vector3{a,h[Terrain::cells+1]+dy,b+step}}) {
                auto hit=GetRayCollisionTriangle(ray,nw,se,other);
                if(hit.hit && hit.distance<nearest) {
                    nearest=hit.distance;
                    result=Point{hit.point.x,hit.point.z};
                }
            }
        }
    }
    return result;
}

void testNavigation() {
    MouseLook mouse;
    mouse.face({0,-1});
    mouse.turn({120,-100});
    auto view=mouse.view({12,-5},3,1);
    if(view.sight.direction.x<=0 || view.sight.direction.y<=0 ||
       fabsf(view.camera.position.y-4.73f)>.001f)
        throw std::runtime_error("Inverted first-person mouse look or incorrect eye height");
    for(float dy:{-10000.f,10000.f}) {
        mouse.turn({0,dy});
        auto ray=mouse.view({},0,1).sight;
        if(ray.direction.y*dy>=0 || fabsf(ray.direction.y)>=1 || fabsf(Vector3Length(ray.direction)-1)>.001f)
            throw std::runtime_error("Invalid first-person pitch limit");
    }
    World world;
    world.trees.push_back({{0,2},9,1});
    for(int z=0;z<=Terrain::cells;z++) for(int x=0;x<=Terrain::cells;x++)
        world.terrain.node(x,z)=.2f*(x*Terrain::step-limit);
    MapStream map(std::move(world));
    for(float sign:{-1.f,1.f}) {
        auto hit=pickGround(map,{{4*sign,10,6},{0,-1,0}});
        if(!hit || length(*hit-Point{4*sign,6})>.001f)
            throw std::runtime_error("Terrain cursor ray");
    }
    for(Point back:Path{{0,1},{0,-1},{1,0},{-1,0},{.6f,.8f}}) {
        mouse.face(back*(-1));
        if(length(mouse.back()-back)>.001f) throw std::runtime_error("View switch changed facing");
        Point down=back*.09f;
        Point right{down.z,-down.x};
        if(length(movementStep(back,0,1,false,.05f)+down)>.0001f ||
           length(movementStep(back,0,-1,false,.05f)-down)>.0001f ||
           length(movementStep(back,-1,0,false,.05f)+right)>.0001f ||
           length(movementStep(back,1,0,false,.05f)-right)>.0001f ||
           length(movementStep(back,0,0,true,.05f))!=0)
            throw std::runtime_error("Screen-relative movement");
        Walker walker;
        Point step=movementStep(back,0,1,false,.05f);
        for(Point aim:Path{{0,1},{1,0},{0,-1},{-1,0}}) {
            walker.update({},step.x,step.z,.05f,0,0,aim);
            if(length(walker.facing()-aim)>.001f) throw std::runtime_error("Travel overrode cursor");
        }
    }
    Point d=movementStep({0,1},1,-1,true,.05f);
    if(fabsf(length(d)-.28f)>.0001f || d.x<=0 || d.z<=0)
        throw std::runtime_error("Diagonal run speed");
}
