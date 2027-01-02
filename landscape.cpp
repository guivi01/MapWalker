#include "landscape.h"
#include "lighting.h"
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
void pine(const Tree& tree,float ground,unsigned foliageTint,bool fine) {
    float h=tree.height;
    int sides=fine?32:10;
    rlBegin(RL_TRIANGLES);
    rlTexCoord2f(float(Finish::Leaves),0);
    for(int layer=0;layer<7;layer+=fine?1:2) {
        float r=h*(.238f-.026f*layer);
        float base=ground+h*(.15f+.105f*layer);
        auto rim=[&](int k) {
            k%=sides;
            float angle=k*(2*PI/sides)+layer*1.77f+float(tree.seed%360)*DEG2RAD;
            float spread=r*((k%2?.61f:.96f)+.12f*sinf(4.17f*k+layer));
            return Vector3{tree.p.x+spread*cosf(angle),
                           base+(.13f*cosf(7.1f*k+layer)+(k%2?.35f:0))*r,
                           tree.p.z+spread*sinf(angle)};
        };
        Color shade=GetColor(((31u+4*layer)<<24)|((76+7*layer)<<16)|((57+2*layer)<<8)|255);
        if(foliageTint) shade=ColorLerp(shade,GetColor((foliageTint<<8)|255),.28f);
        for(int i=0;i<sides;i++) {
            auto a=rim(i),b=rim(i+1);
            float y=base+h*.228f;
            rlColor4ub(shade.r,shade.g,shade.b,255);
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

// A fan emerges from a narrow stem, folds along the ribs and splits
// into fingers. Use fewer folds when the crown is small on screen.
void fanPalm(const Tree& tree,float ground,bool close) {
    float h=tree.height;
    float radius=tree.radius();
    if(close) for(int i=1;i<=22;i++) {
        float t=i/23.f;
        float r=radius*(1.08f-.41f*t);
        DrawCylinder({tree.p.x,ground+h*.79f*t,tree.p.z},r*.95f,r,.067f,8,{132,108,81,255});
    }
    rlBegin(RL_TRIANGLES);
    rlTexCoord2f(float(Finish::Leaves),0);
    auto triangle=[](Vector3 a,Vector3 b,Vector3 c) {
        for(auto v:{a,b,c,c,b,a}) rlVertex3f(v.x,v.y,v.z);
    };
    int fingers=close?11:3;
    for(int i=0;i<35;i+=close?1:2) {
        float a=(tree.seed%360)*DEG2RAD+i*2.39996f;
        float x=cosf(a),z=sinf(a),age=i/34.f;
        float angle=1.14f-age*2.11f;
        float reach=std::min(h*.267f,3.45f)*(1+.08f*sinf(17*i));
        auto leaf=[&](float t,float s,float fold) {
            float along=reach*(t*cosf(angle)-.085f*s*s);
            float side=reach*s*.32f;
            float y=ground+h*.78f+reach*(t*sinf(angle)+.46f*t*(1-t)+fold-.10f*s*s);
            return Vector3{tree.p.x+x*along-z*side,y,tree.p.z+z*along+x*side};
        };
        auto joint=leaf(.37f,0,0);
        rlNormal3f(x*.4f,.75f,z*.4f);
        rlColor4ub(115,126,63,255);
        triangle(leaf(0,-.06f,0),leaf(0,.06f,0),joint);
        for(int j=0;j<fingers;j++) {
            float s=2.f*j/fingers-1,mid=s+1.f/fingers;
            auto l=leaf(.76f-.095f*s*s,s,0);
            auto r=leaf(.76f-.095f*(s+2.f/fingers)*(s+2.f/fingers),s+2.f/fingers,0);
            auto tip=leaf(.99f-.19f*mid*mid+.04f*cosf(i+3.f*j),mid,-.037f);
            float light=1.15f-.42f*age+(j%2?.07f:-.055f);
            rlNormal3f(x*age-z*mid*.45f,.85f-age*.4f,z*age+x*mid*.45f);
            rlColor4ub(80*light,131*light,61*light,255);
            triangle(joint,l,r);
            triangle(l,tip,r);
        }
    }
    rlTexCoord2f(0,0);
    rlNormal3f(0,1,0);
    rlEnd();
}

// Tapered, arched leaves with a raised centre rib. The outer ring droops
// below the crown and the younger inner leaves point upwards.
void palm(const Tree& tree,float ground,Color green,bool fine) {
    float h=tree.height;
    int segments=fine?7:3;
    rlBegin(RL_TRIANGLES);
    rlTexCoord2f(float(Finish::Leaves),0);
    for(int i=0;i<19;i+=fine?1:2) {
        float angle=(tree.seed%360)*DEG2RAD+i*2.39996f;
        float x=cosf(angle),z=sinf(angle),age=i/18.f;
        float reach=.12f+.26f*age;
        auto leaf=[&](float t,int side) {
            float width=.047f*sinf(t*PI)*side;
            float y=.78f+(.42f-.18f*age)*t-(.20f+.25f*age)*t*t-.42f*fabsf(width);
            return Vector3{tree.p.x+h*(x*t*reach-z*width),ground+h*y,tree.p.z+h*(z*t*reach+x*width)};
        };
        auto shade=ColorBrightness(green,.15f-.38f*age);
        rlColor4ub(shade.r,shade.g,shade.b,255);
        for(int j=0;j<segments;j++) {
            float t=float(j)/segments,next=float(j+1)/segments;
            for(int s:{-1,1}) {
                auto a=leaf(t,0),b=leaf(next,0),c=leaf(next,s),d=leaf(t,s);
                rlNormal3f(x*t*.65f-z*s*.35f,.85f,z*t*.65f+x*s*.35f);
                // Wind both ways so leaves also appear in the reflection.
                for(auto v:{a,b,c,a,c,d,c,b,a,d,c,a}) rlVertex3f(v.x,v.y,v.z);
            }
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

void drawTrees(const World& world,Point focus,Point back,bool cutaway,const ViewBounds& view,float cameraSlope) {
    static constexpr Color greens[]={{82,129,54,255},{111,145,54,255},{54,119,72,255},
                                      {79,132,65,255},{128,151,66,255},{65,116,65,255}};
    float focusHeight=cutaway?world.terrain.at(focus):0;
    float verticalScale=1/hypotf(1,cameraSlope);
    for(auto& tree:world.trees) {
        float h=tree.height;
        float ground=world.terrain.at(tree.p);
        if(!view.visible(tree.p,ground+.5f*h,.53f*h,.6f*h+.22f,.53f*h)) continue;
        float pixels=h*view.pixelsPerMetre(tree.p,ground+.5f*h,.53f*h,.6f*h+.22f,.53f*h);
        auto detail=treeDetail(pixels);
        if(detail==TreeDetail::Hidden) continue;
        bool fine=detail==TreeDetail::Branches;
        Vector3 foot{tree.p.x,ground-.22f,tree.p.z};
        bool fan=tree.form==CrownType::FanPalm;
        bool isPalm=fan || tree.form==CrownType::Palm;
        bool narrow=tree.form==CrownType::Column;
        if(cutaway) {
            Point d=tree.p-focus;
            float along=d.x*back.x+d.z*back.z;
            float lateral=d.x*back.z-d.z*back.x;
            float vertical=(focusHeight+1.3f+cameraSlope*along-ground-.64f*h)*verticalScale;
            float clearance=(narrow?.13f:tree.conifer?.21f:.35f)*h+.45f;
            if(along>0 && vertical*vertical+lateral*lateral<clearance*clearance) {
                // Keep a short visible stump at the solid obstacle.
                DrawCylinder(foot,tree.radius()*.89f,tree.radius(),.96f,fine?7:4,{100,75,51,255});
                continue;
            }
        }
        unsigned seed=tree.seed;
        Color green=tree.conifer?Color{42,97,62,255}:greens[seed%6];
        if(world.foliage) green=ColorLerp(green,GetColor((world.foliage<<8)|255),.48f);
        // At skyline scale the stem is narrower than a pixel. Keep one
        // small crown, including the characteristic taper of evergreens.
        if(detail==TreeDetail::Silhouette) {
            foliage<4,2>({foot.x,ground+h*(isPalm?.81f:tree.conifer?.45f:.65f),foot.z},
                         h*(narrow?.12f:tree.conifer?.24f:isPalm?.32f:.39f),
                         h*(isPalm?.17f:tree.conifer?.52f:.35f),green,seed);
            continue;
        }
        DrawCylinder(foot,h*.014f,tree.radius(),h*(isPalm?.79f:.64f)+.22f,fine?7:4,{100,75,51,255});
        if(detail==TreeDetail::Crown) {
            if(tree.conifer)
                DrawCylinder({foot.x,ground+.15f*h,foot.z},0,.24f*h,.85f*h,6,green);
            else
                foliage<5,3>({foot.x,ground+h*(isPalm?.81f:.65f),foot.z},
                             h*(narrow?.12f:isPalm?.32f:.39f),h*(isPalm?.17f:.35f),green,seed);
            continue;
        }
        if(tree.conifer) { pine(tree,ground,world.foliage,fine); continue; }
        auto crown=fine?foliage<8,5>:foliage<5,3>;
        if(fan) { fanPalm(tree,ground,fine); continue; }
        if(isPalm) { palm(tree,ground,green,fine); continue; }
        if(narrow) {
            for(int layer=0;layer<4;layer++) {
                float width=(.115f-.014f*layer)*h;
                crown({foot.x,ground+h*(.30f+.17f*layer),foot.z},width,.195f*h,
                      ColorBrightness(green,-.31f+.055f*layer),seed+layer);
            }
            continue;
        }
        if(tree.form==CrownType::Round) {
            // Broad domed crown over a forked trunk, with an open lower canopy.
            crown({foot.x,ground+h*.755f,foot.z},.32f*h,.245f*h,green,seed);
            for(unsigned i=0;i<5;i++) {
                float a=(seed%360)*DEG2RAD+i*2*PI/5;
                Vector3 tip{foot.x+.225f*h*cosf(a),ground+h*(.595f+.025f*(i%3)),foot.z+.225f*h*sinf(a)};
                if(fine)
                    DrawCylinderEx({foot.x,ground+.37f*h,foot.z},tip,h*.023f,h*.008f,5,{98,73,51,255});
                crown(tip,h*.204f,h*.18f,ColorBrightness(green,-.20f+.035f*i),seed+i);
            }
            continue;
        }
        crown({foot.x,ground+h*.746f,foot.z},.233f*h,.26f*h,green,seed);
        for(unsigned i=0;i<6;i++) {
            float a=(seed%360)*DEG2RAD+i*2.39996f;
            float r=h*(.17f+.029f*(i%3));
            float y=ground+h*(.51f+.042f*i);
            Vector3 p{foot.x+r*cosf(a),y,foot.z+r*sinf(a)};
            if(fine)
                DrawCylinderEx({foot.x,ground+.29f*h,foot.z},p,h*.019f,h*.006f,5,{97,73,48,255});
            float scale=.158f+.015f*((seed>>(i*3))%5);
            Color shade=ColorBrightness(green,-.16f+.032f*i);
            crown(p,h*scale,h*scale*1.1f,shade,seed+i);
        }
    }
}

// Only mapped points get poles. Beyond this scale the filtered ground
// lighting carries the same lights without submitting subpixel geometry.
void drawLamps(const World& world,const ViewBounds& view) {
    for(auto p:world.lamps) {
        float y=world.terrain.at(p);
        if(!view.visible(p,y+3.2f,.4f,3.6f,.4f)) continue;
        float density=view.pixelsPerMetre(p,y+3.2f,.4f,3.6f,.4f);
        if(density<2) continue;
        int sides=density>12?8:4;
        Color metal{57,66,69,255};
        DrawCylinder({p.x,y-.1f,p.z},.065f,.115f,6.3f,sides,metal);
        if(density>8) {
            DrawCylinder({p.x,y,p.z},.14f,.19f,.62f,sides,metal);
            DrawCylinder({p.x,y+6.47f,p.z},.12f,.36f,.12f,sides,metal);
        }
        rlBegin(RL_TRIANGLES);
        rlTexCoord2f(float(Finish::Lamp),0);
        rlColor4ub(245,234,206,255);
        for(int i=0;i<sides;i++) {
            float a=i*2*PI/sides,b=(i+1)*2*PI/sides;
            Vector3 u{p.x+.32f*cosf(a),y+6.47f,p.z+.32f*sinf(a)};
            Vector3 v{p.x+.32f*cosf(b),y+6.47f,p.z+.32f*sinf(b)};
            rlNormal3f(cosf(a),-.6f,sinf(a));
            rlVertex3f(u.x,u.y,u.z); rlVertex3f(v.x,v.y,v.z); rlVertex3f(p.x,y+6.12f,p.z);
            rlNormal3f(0,1,0);
            rlVertex3f(v.x,v.y,v.z); rlVertex3f(u.x,u.y,u.z); rlVertex3f(p.x,y+6.49f,p.z);
        }
        rlTexCoord2f(0,0);
        rlEnd();
    }
}

// Short grass clumps and stones along vegetated banks only.
void buildBanks(World& world) {
    world.banks.clear();
    for(auto& lake:world.water) {
        if(lake.marine) continue;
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

void drawBanks(const World& world,const ViewBounds& view) {
    for(auto& patch:world.banks) {
        auto [p,out,level,cluster]=patch;
        if(!view.visible(p,level,1,1,1)) continue;
        float density=view.pixelsPerMetre(p,level,1,1,1);
        float diameter=2*patch.radius()*density;
        if(diameter>=1.5f) {
            auto rock=patch.stone();
            DrawSphereEx({rock.x,patch.centreY(),rock.z},patch.radius(),diameter<6?2:4,diameter<6?4:6,{120,114,95,255});
        }
        int blades=std::clamp(int(2*(density-5)),0,30);
        if(!blades) continue;
        rlBegin(RL_TRIANGLES);
        for(int k=0;k<blades;k++) {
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
