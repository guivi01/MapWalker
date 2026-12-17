#include "landscape.h"
#include <raylib.h>
#include <rlgl.h>
#include <array>
#include <cmath>
#include <algorithm>

namespace {
struct CrownVertex { Vector3 offset, normal; };
template<int sides,int rings>
using Crown=std::array<CrownVertex,sides*rings*6>;

// Build reusable irregular lobes with shared normals at the seams.
template<int sides,int rings>
Crown<sides,rings> crownShape(int variant) {
    Crown<sides,rings> mesh{};
    auto sample=[=](int i,int j) {
        float lat=(float(j)/rings-.5f)*PI;
        float lon=(i%sides)*PI*2.f/sides+.17f*(j%2);
        float c=cosf(lat);
        Vector3 n{c*cosf(lon),sinf(lat),c*sinf(lon)};
        float r=1+.16f*c*sinf(3*lon+variant+j*1.7f);
        return CrownVertex{{n.x*r,n.y*r,n.z*r},n};
    };
    int k=0;
    for(int j=0;j<rings;j++) for(int i=0;i<sides;i++) {
        auto a=sample(i,j),b=sample(i+1,j),c=sample(i,j+1),d=sample(i+1,j+1);
        for(auto v:{a,c,b,b,c,d}) mesh[k++]=v;
    }
    return mesh;
}

// Alternate branch tips and recesses, then rotate successive tiers so
// the silhouette follows the branch structure instead of stacked cones.
void pine(const Tree& tree,float ground) {
    float h=tree.height;
    rlBegin(RL_TRIANGLES);
    rlTexCoord2f(float(Finish::Leaves),0);
    for(int layer=0;layer<7;layer++) {
        float r=h*(.238f-.026f*layer);
        float base=ground+h*(.15f+.105f*layer);
        auto rim=[&](int k) {
            k%=32;
            float angle=k*(PI/16)+layer*1.77f+float(tree.seed%360)*DEG2RAD;
            float spread=r*((k%2?.61f:.96f)+.12f*sinf(4.17f*k+layer));
            return Vector3{tree.p.x+spread*cosf(angle),
                           base+(.13f*cosf(7.1f*k+layer)+(k%2?.35f:0))*r,
                           tree.p.z+spread*sinf(angle)};
        };
        for(int i=0;i<32;i++) {
            auto a=rim(i),b=rim(i+1);
            float y=base+h*.228f;
            rlColor4ub(31+4*layer,76+7*layer,57+2*layer,255);
            rlNormal3f((a.x-tree.p.x)/r,.48f,(a.z-tree.p.z)/r);
            rlVertex3f(a.x,a.y,a.z);
            rlNormal3f(0,1,0);
            rlVertex3f(tree.p.x,y,tree.p.z);
            rlNormal3f((b.x-tree.p.x)/r,.48f,(b.z-tree.p.z)/r);
            rlVertex3f(b.x,b.y,b.z);
            rlColor4ub(32,74,52,255);
            rlNormal3f(0,-1,0);
            rlVertex3f(a.x,a.y,a.z);
            rlVertex3f(b.x,b.y,b.z);
            rlVertex3f(tree.p.x,base-.12f*r,tree.p.z);
        }
    }
    rlTexCoord2f(0,0);
    rlNormal3f(0,1,0);
    rlEnd();
}

template<int sides,int rings>
void foliage(Vector3 pos,float width,float height,Color color,unsigned variant) {
    static const Crown<sides,rings> forms[]={crownShape<sides,rings>(0),
        crownShape<sides,rings>(1),crownShape<sides,rings>(2)};
    rlBegin(RL_TRIANGLES);
    rlColor4ub(color.r,color.g,color.b,255);
    rlTexCoord2f(float(Finish::Leaves),0);
    for(auto& v:forms[variant%3]) {
        rlNormal3f(v.normal.x,v.normal.y,v.normal.z);
        rlVertex3f(pos.x+width*v.offset.x,pos.y+height*v.offset.y,pos.z+width*v.offset.z);
    }
    rlTexCoord2f(0,0);
    rlNormal3f(0,1,0);
    rlEnd();
}
}

void drawTrees(const World& world,Point focus,Point back,float radius,bool cutaway,float zoom) {
    static constexpr Color greens[]={{82,129,54,255},{111,145,54,255},{54,119,72,255},
                                      {79,132,65,255},{128,151,66,255},{65,116,65,255}};
    for(auto& tree:world.trees) {
        Point d=tree.p-focus;
        float h=tree.height,dist=d.x*d.x+d.z*d.z;
        if(dist>(radius+h*1.5f)*(radius+h*1.5f)) continue;
        float along=d.x*back.x+d.z*back.z;
        float ground=world.terrain.at(tree.p);
        Vector3 foot{tree.p.x,ground-.22f,tree.p.z};
        float lateral=d.x*back.z-d.z*back.x;
        float vertical=(world.terrain.at(focus)+1.3f+1.2f*along-ground-.64f*h)/1.56205f;
        float clearance=(tree.conifer?.21f:.35f)*h+.45f;
        bool obscures=cutaway && along>0 && vertical*vertical+lateral*lateral<clearance*clearance;
        // Keep a short visible stump at the solid obstacle when hiding foliage.
        DrawCylinder(foot,obscures?tree.radius()*.89f:h*.014f,tree.radius(),
                     obscures?.96f:h*.64f+.22f,7,{100,75,51,255});
        if(obscures) continue;
        unsigned seed=tree.seed;
        if(tree.conifer) {
            pine(tree,ground);
            continue;
        }
        Color green=greens[seed%6];
        auto crown=zoom>95 || dist>110*110 ? foliage<5,3> : foliage<8,5>;
        crown({foot.x,ground+h*.746f,foot.z},.233f*h,.26f*h,green,seed);
        for(unsigned i=0;i<6;i++) {
            float a=(seed%360)*DEG2RAD+i*2.39996f;
            float r=h*(.17f+.029f*(i%3));
            float y=ground+h*(.51f+.042f*i);
            Vector3 p{foot.x+r*cosf(a),y,foot.z+r*sinf(a)};
            if(dist<80*80)
                DrawCylinderEx({foot.x,ground+.29f*h,foot.z},p,h*.019f,h*.006f,5,{97,73,48,255});
            float scale=.158f+.015f*((seed>>(i*3))%5);
            Color shade=ColorBrightness(green,-.16f+.032f*i);
            crown(p,h*scale,h*scale*1.1f,shade,seed+i);
        }
    }
}

// Short grass clumps and stones along vegetated banks only.
void buildBanks(World& world) {
    world.banks.clear();
    for(auto& lake:world.water) {
        Point a=lake.ring.back();
        for(Point b:lake.ring) {
            Point d=b-a;
            float length=hypotf(d.x,d.z);
            if(length<.01f) { a=b; continue; }
            Point out{d.z/length,-d.x/length};
            int patches=std::clamp(int(length/1.1f),1,300);
            for(int j=0;j<patches;j++) {
                Point p=a+d*((j+.5f)/patches);
                if(std::abs(p.x)>limit+5 || std::abs(p.z)>limit+5) continue;
                bool green=false;
                for(auto& park:world.parks) if(park.contains(p)) { green=true; break; }
                if(!green) continue;
                float cluster=sinf(p.x*1.12f+p.z*.81f)+cosf(p.z*1.25f);
                if(cluster<-.52f) continue;
                world.banks.push_back({p,out,lake.height,cluster});
            }
            a=b;
        }
    }
}

void drawBanks(const World& world,Point focus,float radius) {
    for(auto& patch:world.banks) {
        auto [p,out,level,cluster]=patch;
        if(hypotf(p.x-focus.x,p.z-focus.z)>radius+2) continue;
        if(patch.radius()>0) {
            auto rock=patch.stone();
            DrawSphereEx({rock.x,patch.centreY(),rock.z},patch.radius(),4,6,{120,114,95,255});
        }
        if(radius>105) continue;
        rlBegin(RL_TRIANGLES);
        for(int k=0;k<30;k++) {
            float angle=k*2.4f+cluster;
            Point dir{cosf(angle),sinf(angle)};
            Point base=p+out*.28f+dir*(.38f*(k%7)/7.f);
            Point tip=base+dir*.15f;
            Point edge{-.036f*dir.z,.036f*dir.x};
            float height=.21f+.31f*(k%9)/9.f+.13f*cluster;
            rlColor4ub(64,89,39,255);
            rlVertex3f(base.x-edge.x,level,base.z-edge.z);
            rlColor4ub(163,172,72,255);
            rlVertex3f(tip.x,level+height,tip.z);
            rlColor4ub(64,89,39,255);
            rlVertex3f(base.x+edge.x,level,base.z+edge.z);
        }
        rlEnd();
    }
}
