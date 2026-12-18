#include "navigation.h"
#include "character.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {
float length(Point p) { return hypotf(p.x,p.z); }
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
