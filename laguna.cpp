#include "architecture.h"
#include <algorithm>
#include <cmath>

namespace {
using RGB=std::uint32_t;
constexpr RGB basalt=0x544944, edge=0x756860, ivory=0xf8f3e8, plaster=0xe1dcd0,
              glass=0x25313e, wood=0x572e21, lead=0x535359, bronze=0xb28345;
constexpr float pi=3.14159265f;

// Coordinates in metres from the centre of the west front, facing the altar.
// The mesh is built once per map import, in the same format as ordinary walls.
struct V { float x,y,z; };
struct Cathedral {
    Building& b;
    Point origin,right,back;
    Vertex vertex(V v) const { return {origin+right*v.x+back*v.z,v.y}; }
    void tri(V a,V c,V d,RGB color) {
        b.shell.push_back({vertex(a),vertex(c),vertex(d),color});
    }
    void quad(V a,V c,V d,V e,RGB color) {
        tri(a,c,d,color); tri(a,d,e,color);
    }
    void box(float x,float z,float width,float depth,float low,float high,RGB color) {
        float l=x-width/2,r=x+width/2,f=z-depth/2,h=z+depth/2;
        quad({l,low,f},{r,low,f},{r,high,f},{l,high,f},color);
        quad({r,low,h},{l,low,h},{l,high,h},{r,high,h},color);
        quad({l,low,h},{l,low,f},{l,high,f},{l,high,h},color);
        quad({r,low,f},{r,low,h},{r,high,h},{r,high,f},color);
        quad({l,high,f},{r,high,f},{r,high,h},{l,high,h},color);
    }
    void round(float x,float z,float y,float top,float r,float cap,RGB color,int count=16) {
        auto v=[&](int i,float radius,float height) {
            float a=2*pi*(i+.5f)/count;
            return V{x+radius*cosf(a),height,z+radius*sinf(a)};
        };
        for(int i=0;i<count;i++) {
            auto a=v(i,r,y),c=v(i+1,r,y),d=v(i+1,cap,top),e=v(i,cap,top);
            tri(a,c,d,color);
            if(cap>0) {
                tri(a,d,e,color);
                tri({x,top,z},e,d,color);
            }
        }
    }
    void cross(float x,float z,float y,float h) {
        box(x,z,.07f*h,.07f*h,y,y+h,basalt);
        box(x,z,.55f*h,.08f*h,y+h*.65f,y+h*.72f,basalt);
    }
    void dial(float x,float y,float radius,bool clock,bool rose=false) {
        int n=rose?32:24;
        auto v=[&](int i,float r,float z) {
            float a=2*pi*i/n;
            return V{x+r*radius*cosf(a),y+r*radius*sinf(a),z};
        };
        for(int i=0;i<n;i++) {
            quad(v(i,1,-.29f),v(i+1,1,-.29f),v(i+1,.82f,-.36f),v(i,.82f,-.36f),edge);
            tri({x,y,-.30f},v(i,.84f,-.30f),v(i+1,.84f,-.30f),
                clock?ivory:rose?(i%4<2?0x566581:0x7e413d):basalt);
            if(i%2==0) {
                auto a=v(i,clock?.69f:.06f,-.38f),c=v(i,.84f,-.38f);
                tri(a,c,v(i+1,.84f,-.38f),basalt);
            }
        }
        if(clock) {
            box(x,-.405f,.09f,.05f,y-.05f,y+.64f,glass);
            box(x+.21f,-.41f,.48f,.05f,y-.05f,y+.05f,glass);
        }
    }
    void tower(float x) {
        constexpr float z=3.2f;
        box(x,z,6.6f,6.6f,17.7f,18.35f,edge);
        round(x,z,18.35f,18.9f,3.43f,3.22f,basalt,8);
        // Eight piers and curved spandrels leave actual openings around the bells.
        for(int i=0;i<8;i++) {
            float a=i*pi/4;
            auto p=[&](float s,float y,float r){
                return V{x+r*cosf(a)-s*sinf(a),y,z+r*sinf(a)+s*cosf(a)};
            };
            for(float sign:{-1.f,1.f}) {
                auto foot=p(sign*1.09f,0,2.65f);
                round(foot.x,foot.z,18.9f,24.6f,.45f,.42f,basalt,8);
                round(foot.x,foot.z,23.38f,23.63f,.5f,.5f,edge,8);
            }
            for(int j=0;j<8;j++) {
                auto arch=[&](int k,float r) {
                    float t=pi*(1-k/8.f);
                    return p(.78f*cosf(t),23.48f+.86f*sinf(t),r);
                };
                auto l=arch(j,2.98f),r=arch(j+1,2.98f);
                quad(l,r,p(-.78f*cosf((j+1)*pi/8),24.75f,2.98f),
                         p(-.78f*cosf(j*pi/8),24.75f,2.98f),basalt);
                quad(r,l,arch(j,2.38f),arch(j+1,2.38f),edge);
            }
            if(i%2==0) {
                auto bell=p(0,0,1.95f);
                round(bell.x,bell.z,21.75f,23.2f,.72f,.35f,bronze,12);
                round(bell.x,bell.z,21.66f,21.83f,.83f,.79f,basalt,12);
                round(bell.x,bell.z,23.2f,24.7f,.09f,.09f,glass,6);
            }
            auto trim=p(0,0,2.44f);
            round(trim.x,trim.z,25.2f,26.62f,.20f,.18f,basalt,6);
        }
        round(x,z,24.59f,24.94f,3.18f,3.53f,basalt,8);
        round(x,z,24.94f,25.28f,3.53f,3.53f,edge,8);
        round(x,z,25.28f,26.55f,2.56f,2.56f,ivory,8);
        round(x,z,26.55f,26.93f,2.75f,2.85f,basalt);
        round(x,z,26.93f,27.8f,2.71f,2.47f,lead);
        round(x,z,27.8f,28.85f,2.47f,1.42f,lead);
        round(x,z,28.85f,29.4f,1.42f,.92f,lead);
        round(x,z,29.4f,29.93f,1.02f,1.13f,edge);
        round(x,z,29.93f,30.9f,1.13f,.19f,basalt);
        cross(x,z,30.9f,1.38f);
    }

    void facade() {
        box(0,3.6f,39.35f,7.2f,0,18,basalt);
        box(0,3.6f,39.85f,7.7f,10.35f,10.76f,edge);
        box(0,3.6f,39.75f,7.64f,11.05f,11.32f,basalt);
        box(0,3.6f,39.76f,7.62f,17.65f,18.02f,edge);
        for(float s:{-1.f,1.f}) {
            float x=s*16.43f;
            tower(x);
            for(float centre:{x,s*10.85f,s*5.32f}) {
                box(centre,-.04f,4.18f,.16f,11.45f,17.42f,ivory);
                if(centre==x) dial(centre,14.56f,1.42f,s>0);
                else {
                    box(centre,-.15f,2.48f,.14f,12.21f,16.71f,edge);
                    box(centre,-.23f,2.06f,.08f,12.47f,16.48f,glass);
                    for(int i=-1;i<=1;i++) box(centre+i*.53f,-.295f,.072f,.06f,12.47f,16.48f,bronze);
                }
            }
            box(x,-.05f,4.3f,.14f,.42f,10.06f,ivory);
            box(x,-.18f,1.7f,.18f,3.94f,8.1f,basalt);
            box(x,-.29f,1.35f,.09f,4.15f,7.92f,glass);
            float side=s*10.7f;
            box(side,-.05f,4.16f,.14f,.35f,10.06f,ivory);
            box(side,-.18f,3.12f,.2f,0,5.94f,basalt);
            box(side,-.32f,2.5f,.12f,0,5.49f,wood);
            box(side,-.42f,.08f,.12f,0,5.49f,basalt);
            box(side,-.3f,3.54f,.52f,5.91f,6.28f,edge);
            dial(side,7.95f,1.37f,false);
            for(float pos:{2.55f,7.41f}) {
                float col=s*pos;
                box(col,-.65f,1.49f,1.43f,0,1.06f,edge);
                round(col,-.65f,1.06f,9.6f,.67f,.54f,basalt);
                round(col,-.65f,9.6f,9.97f,.58f,.85f,edge);
                box(col,-.65f,1.68f,1.56f,9.97f,10.37f,basalt);
            }
            round(7.85f*s,0,18,18.89f,.46f,.23f,edge);
            round(7.85f*s,0,18.89f,19.36f,.35f,.03f,basalt);
        }
        box(0,-.035f,15.5f,.08f,0,10.2f,0x302a29);
        box(0,-.14f,3.72f,.16f,0,7.4f,wood);
        box(0,-.55f,16.75f,1.98f,10.27f,11.42f,basalt);
        box(0,-.05f,5.1f,.15f,11.5f,17.41f,ivory);
        dial(0,14.48f,1.98f,false,true);
        tri({-8.4f,18,-.24f},{8.4f,18,-.24f},{0,21.72f,-.24f},basalt);
        tri({8.4f,18,1},{-8.4f,18,1},{0,21.72f,1},basalt);
        for(float s:{-1.f,1.f}) {
            V a{8.6f*s,18,-.48f},c{0,21.81f,-.48f},d{0,21.81f,1},e{8.6f*s,18,1};
            if(s<0) quad(a,c,d,e,edge); else quad(c,a,e,d,edge);
        }
        cross(0,0,21.68f,2.32f);
    }

    void dome() {
        constexpr float z=45;
        round(0,z,14,17.4f,9.65f,9.32f,plaster,32);
        round(0,z,17.4f,18.1f,9.56f,9.72f,edge,32);
        round(0,z,18.1f,23.2f,8.92f,8.92f,ivory,32);
        for(int i=0;i<16;i++) {
            float a=2*pi*i/16;
            auto p=[&](float u,float h) {
                return V{9*cosf(a)-u*sinf(a),h,z+9*sinf(a)+u*cosf(a)};
            };
            quad(p(-.64f,18.75f),p(.64f,18.75f),p(.64f,21.72f),p(-.64f,21.72f),glass);
            tri(p(-.64f,21.72f),p(.64f,21.72f),p(0,22.55f),glass);
            float t=a+pi/16;
            round(8.9f*cosf(t),z+8.9f*sinf(t),18.1f,23.2f,.33f,.33f,edge,6);
        }
        round(0,z,23.2f,23.85f,9.31f,9.57f,basalt,32);
        // Ellipsoidal metal cap with raised radial seams.
        auto point=[&](int sector,int level,float lift) {
            float a=sector*pi/32,t=level*pi/20;
            float r=(9.32f+lift)*cosf(t);
            return V{r*cosf(a),23.85f+(8.12f+lift)*sinf(t),z+r*sinf(a)};
        };
        for(int i=0;i<64;i++) for(int j=0;j<9;j++) {
            float r=i%4==0?.18f:0.f,s=(i+1)%4==0?.18f:0.f;
            quad(point(i,j,r),point(i+1,j,s),point(i+1,j+1,s),point(i,j+1,r),
                 r||s?0x42434a:lead);
        }
        round(0,z,31.76f,32.3f,1.84f,1.91f,edge);
        round(0,z,32.3f,34.79f,1.29f,1.29f,ivory,8);
        for(int i=0;i<8;i++)
            round(1.23f*cosf(i*pi/4),z+1.23f*sinf(i*pi/4),32.3f,34.79f,.17f,.17f,basalt,6);
        round(0,z,34.79f,35.2f,1.62f,1.62f,basalt);
        round(0,z,35.2f,36.54f,1.55f,.25f,lead);
        cross(0,z,36.54f,1.85f);
    }

    void vault(float x,float z,float w,float d,float y,float rise) {
        auto v=[&](int i,int j) {
            float u=i*.25f-1,t=j*.25f-1;
            return V{x+u*w*.5f,y+rise*(1-u*u)*(1-t*t),z+t*d*.5f};
        };
        for(int i=0;i<8;i++) for(int j=0;j<8;j++)
            quad(v(i,j),v(i+1,j),v(i+1,j+1),v(i,j+1),0xa33a3a);
        round(x,z,y+rise-.04f,y+rise+.19f,.48f,.53f,plaster,8);
    }
    void nave() {
        // Keep the surveyed apse and attached sacristy, including their irregular edges.
        for(auto& t:b.triangles)
            b.shell.push_back({{t[0],12},{t[2],12},{t[1],12},0xbda696});
        Point a=b.ring.back();
        for(auto c:b.ring) {
            Point delta=c-a;
            float length=hypotf(delta.x,delta.z);
            if(length<.001f) { a=c; continue; }
            Point n{delta.z/length,-delta.x/length};
            auto strip=[&](float l,float r,float low,float high,float lift,RGB color) {
                auto p=a+delta*l+n*lift,q=a+delta*r+n*lift;
                b.shell.push_back({{p,low},{p,high},{q,high},color});
                b.shell.push_back({{p,low},{q,high},{q,low},color});
            };

            Point mid=(a+c)*.5f-origin;
            if(mid.x*back.x+mid.z*back.z>1) {
                strip(0,1,0,12,0,plaster);
                strip(0,1,11.37f,12,.09f,edge);
                int bays=std::max(1,int(length/5+.5f));
                if(length>2.5f) for(int i=0;i<bays;i++) {
                    float centre=(i+.5f)/bays;
                    strip(centre-.67f/length,centre+.67f/length,4.6f,9.7f,.07f,glass);
                    strip(centre-.05f/length,centre+.05f/length,4.6f,9.7f,.13f,ivory);
                    auto p=a+delta*(float(i)/bays);
                    auto q=p+delta*(.4f/length);
                    auto side=[&](Point start,Point end) {
                        b.shell.push_back({{start,0},{start,11.4f},{end,11.4f},edge});
                        b.shell.push_back({{start,0},{end,11.4f},{end,0},edge});
                    };
                    side(p,p+n*.18f);
                    side(q+n*.18f,q);
                    strip(float(i)/bays,float(i)/bays+.4f/length,0,11.4f,.18f,edge);
                }
            }
            a=c;
        }
        box(0,31.5f,34.7f,49,11.95f,12.56f,ivory);
        box(0,34,12,54,12.5f,15.06f,plaster);
        for(int j=0;j<5;j++) {
            float z=11.93f+j*9.8f;
            if(j<3) vault(0,z,11.98f,9.78f,15.08f,2.65f);
            for(float side:{-1.f,1.f}) vault(side*11.67f,z,11.27f,9.78f,12.58f,2.34f);
        }
        box(0,60.5f,20,10.5f,11.95f,13.23f,ivory);
        vault(0,60.5f,19.95f,10.45f,13.25f,3.2f);
        dome();
        facade();
    }
};
}

bool buildLagunaCathedral(Building& b) {
    // Project the surveyed west-front axis onto the actual map polygon. This
    // stays aligned across streamed sections even when a doorway splits an edge.
    Point back{.939f,.344f},right{-back.z,back.x};
    float nearest=1e6f;
    auto dot=[](Point a,Point v){return a.x*v.x+a.z*v.z;};
    for(auto p:b.ring) nearest=std::min(nearest,dot(p,back));
    float left=1e6f,r=-1e6f,depth=0;
    for(auto p:b.ring) {
        float d=dot(p,back)-nearest;
        depth=std::max(depth,d);
        if(d>1.5f) continue;
        left=std::min(left,dot(p,right));
        r=std::max(r,dot(p,right));
    }
    if(r-left<35 || r-left>44 || depth<68 || depth>81) return false;
    Point centre=(back*nearest+right*((left+r)*.5f))*(1/dot(back,back));
    b.height=38.39f;
    b.floors=2;
    b.mappedWall=true;
    b.shape="dome";
    b.wall=ivory;
    b.roof=lead;
    Cathedral{b,centre,right,back}.nave();
    return true;
}

// La Concepción. X follows the nave to the east, Z points into the plaza.
// The wing breaks and both belfry footprints follow Cadastre 0921201CS7502S.
namespace {
struct Concepcion : Cathedral {
    static constexpr RGB stone=0x66564d, sill=0x897669, dark=0x332e2b, clay=0xb55e39;
    Concepcion side(float x,float z,float angle) {
        float a=cosf(angle),s=sinf(angle);
        return {{b,vertex({x,0,z}).p,right*a+back*s,back*a-right*s}};
    }
    void wing(float x,float z,float width,float depth,float y,float rise,RGB wall) {
        box(x,z,width,depth,0,y,wall);
        box(x,z,width+.44f,depth+.44f,y-.22f,y,wood);
        float w=width/2+.35f,d=depth/2+.35f,run=std::min(w,d)*.74f;
        V a{x-w,y,z-d},c{x+w,y,z-d},e{x+w,y,z+d},f{x-w,y,z+d};
        V l{x-w+run,y+rise,z},r{x+w-run,y+rise,z};
        auto tile=[&](V p,V q,V t) {
            b.shell.push_back({vertex(p),vertex(q),vertex(t),clay,Finish::Tile});
        };
        tile(a,c,r); tile(a,r,l); tile(c,e,r);
        tile(e,f,l); tile(e,l,r); tile(f,a,l);
        box(x,z,2*(w-run),.26f,y+rise-.1f,y+rise+.12f,0xd78957);
    }
    // Arched reveals on a local wall at Z=0, facing negative Z.
    void arch(float x,float y,float r,float depth,bool open) {
        for(int i=0;i<12;i++) {
            auto p=[&](int k,float radius,float z) {
                float a=k*pi/12;
                return V{x+radius*cosf(a),y+radius*sinf(a),z};
            };
            auto l=p(i+1,r,-.17f),h=p(i,r,-.17f);
            quad(l,h,p(i,r+.24f,-.17f),p(i+1,r+.24f,-.17f),i%2?stone:sill);
            if(open) {
                quad(l,p(i+1,r,depth),p(i,r,depth),h,sill);
                quad(l,h,{h.x,y+r+.23f,-.17f},{l.x,y+r+.23f,-.17f},stone);
            } else tri({x,y,-.14f},h,l,wood);
        }
    }
    void portal(float x,float w) {
        box(x,-.05f,w*2,.16f,0,3.15f,wood);
        arch(x,3.15f,w,.1f,false);
        for(int s:{-1,1}) {
            box(x+s*(w+.21f),-.17f,.45f,.42f,0,3.29f,stone);
            box(x+s*(w+.21f),-.2f,.67f,.54f,3.05f,3.33f,sill);
            for(int j=0;j<3;j++) box(x+s*w*.5f,-.15f,w*.74f,.06f,.22f+j,.91f+j,0x743e25);
        }
        box(x,-.2f,w*2+1.5f,.57f,3.4f+w,3.73f+w,stone);
        cross(x,-.21f,3.73f+w,1.04f);
    }
    void bell(float x,float z,float y,float r) {
        round(x,z,y,y+.25f*r,r,.76f*r,bronze);
        round(x,z,y+.25f*r,y+1.29f*r,.76f*r,.52f*r,0x89703e);
        round(x,z,y+1.29f*r,y+1.53f*r,.52f*r,.21f*r,bronze);
        round(x,z,y-.31f*r,y,.14f*r,.11f*r,dark);
        box(x,z,2.75f*r,.28f,y+1.5f*r,y+1.86f*r,wood);
    }
    void campanile() {
        box(0,0,7.15f,7.15f,0,19.5f,stone);
        for(float y:{.45f,4.45f,8.05f,11.6f,15.15f,19.3f,24.35f}) {
            box(0,0,7.51f,7.51f,y-.22f,y,sill);
            box(0,0,7.68f,7.68f,y,y+.14f,dark);
        }
        for(int k=0;k<4;k++) {
            auto face=side(0,0,k*pi/2).side(0,-3.58f,0);
            for(int i=0;i<4;i++) {
                float y=4.6f+i*3.56f;
                for(float x:{-3.21f,3.21f}) face.box(x,0,.55f,.2f,y,y+3.35f,sill);
                if(i==3) { face.dial(0,17.22f,1.39f,true); continue; }
                face.box(0,-.09f,1.63f,.25f,y+.17f,y+2.83f,sill);
                face.box(0,-.23f,1.23f,.09f,y+.26f,y+2.53f,dark);
                face.box(0,-.45f,2.48f,1.04f,y+.08f,y+.29f,stone);
                for(int j=-5;j<=5;j++) face.box(.213f*j,-.89f,.07f,.09f,y+.29f,y+1.11f,dark);
                face.box(0,-.89f,2.32f,.13f,y+1.1f,y+1.21f,wood);
            }
            if(k==1) face.portal(0,.72f);
            else face.box(0,-.08f,.58f,.18f,2.14f,3.29f,dark);
            for(float x:{-3.12f,0.f,3.12f}) {
                face.box(x,.43f,.94f,.96f,19.43f,24.26f,stone);
                face.box(x,.43f,1.12f,1.1f,22.37f,22.59f,sill);
            }
            for(float x:{-1.56f,1.56f}) {
                face.arch(x,22.52f,1.09f,.92f,true);
                face.bell(x,.54f,21,.71f);
            }
            face.box(0,.33f,7.18f,1,23.78f,24.37f,stone);
        }
        round(0,0,24.48f,24.76f,3.4f,3.29f,sill,8);
        for(int k=0;k<8;k++) {
            auto face=side(0,0,k*pi/4).side(0,-2.98f,0);
            face.box(-1.1f,.18f,.52f,.67f,24.72f,27.64f,stone);
            face.arch(0,26.48f,.84f,.55f,true);
            face.box(0,.18f,2.48f,.7f,27.48f,27.84f,stone);
        }
        bell(0,0,25,.88f);
        round(0,0,27.8f,28.15f,3.48f,3.55f,sill,8);
        round(0,0,28.15f,29.24f,3.42f,.42f,lead,8);
        cross(0,0,29.24f,1.65f);
    }
    void gallery(float length) {
        box(length/2,-.08f,length,.2f,0,.52f,stone);
        for(float x:{.26f,length-.26f})
            for(int i=0;i<14;i++) box(x,-.067f,i%2?.5f:.69f,.21f,i*.51f,i*.51f+.49f,sill);
        for(int i=0;i<4;i++) {
            float x=length*(i+.5f)/4;
            for(float y:{.92f,4.2f}) {
                box(x,-.06f,1.68f,.16f,y,y+2.08f,wood);
                box(x,-.16f,1.41f,.08f,y+.19f,y+1.89f,glass);
                box(x,-.21f,.08f,.07f,y+.14f,y+1.94f,wood);
                box(x,-.21f,1.46f,.07f,y+1.34f,y+1.42f,wood);
            }
        }
        box(length/2,-.58f,length-2,1.21f,3.54f,3.77f,wood);
        box(length/2,-1.11f,length-2,.15f,4.61f,4.75f,wood);
        for(int i=0;i<=44;i++) box(1+i*(length-2)/44,-1.1f,.08f,.09f,3.77f,4.61f,wood);
        for(int i=0;i<=6;i++) box(1+i*(length-2)/6,-1.1f,.16f,.16f,3.39f,6.64f,wood);
        box(length/2,-.62f,length-1.4f,1.56f,6.62f,6.83f,clay);
    }
    void build() {
        wing(27,12.86f,54,9.64f,10.5f,2.51f,ivory);
        wing(34.3f,4.64f,39.4f,6.83f,8.25f,1.87f,plaster);
        wing(34.3f,21.35f,39.4f,7.4f,7.95f,1.72f,ivory);
        wing(7.36f,4.01f,14.72f,8.02f,8.6f,2,ivory);
        wing(8.34f,21.5f,13.23f,7.7f,8.2f,1.93f,ivory);
        wing(5.36f,32,7.3f,13,6.5f,1.93f,0xf4e3bb);
        wing(17.77f,27.92f,17.56f,5.96f,6.3f,1.49f,ivory);
        for(int i=0;i<3;i++) wing(58.55f,4.25f+8.5f*i,9.44f,8.5f,i==1?11.f:8.58f,2.45f,ivory);
        wing(73.42f,12.81f,20.37f,25.62f,7.25f,3.25f,0xf5e2ba);
        auto plaza=side(53.9f,25.05f,pi);
        side(83.55f,25.62f,pi).gallery(20.25f);
        side(63.31f,0,0).gallery(20.25f);
        plaza.box(13.6f,-.09f,27.2f,.22f,0,.52f,stone);
        plaza.box(13.6f,-.11f,27.2f,.24f,7.44f,7.65f,sill);
        for(float x:{.3f,10.6f,21.8f,26.9f}) {
            plaza.box(x,0,.55f,.6f,0,7.46f,sill);
            plaza.box(x,-.22f,.8f,.63f,0,1.08f,stone);
        }
        for(float x:{1.9f,5.4f}) {
            auto annex=side(9.01f,38.47f,pi);
            annex.box(x,-.1f,1.52f,.27f,2.2f,4.7f,stone);
            annex.box(x,-.26f,1.1f,.09f,2.43f,4.44f,glass);
        }
        cross(2,12.8f,12.84f,2.07f);
        cross(59,12.8f,13.3f,2.05f);
        plaza.portal(15,1.44f);
        auto south=side(14.7f,1.22f,0);
        south.portal(19,1.39f);
        for(int i=0;i<7;i++) {
            float x=2.65f+5.51f*i;
            for(bool north:{false,true}) {
                if(north?(i==2 || i>=5):i==3) continue;
                auto wall=north?plaza:south;
                wall.box(x,-.06f,1.47f,.23f,4.15f,6.76f,stone);
                wall.box(x,-.21f,1.06f,.09f,4.39f,6.55f,glass);
                wall.box(x,-.28f,.08f,.05f,4.4f,6.53f,wood);
            }
        }
        auto end=side(83.61f,0,pi/2);
        for(int i=0;i<6;i++) {
            float x=2.26f+4.22f*i;
            for(float y:{.59f,4.12f}) {
                end.box(x,-.03f,1.57f,.2f,y,y+2.1f,wood);
                end.box(x,-.16f,1.29f,.09f,y+.15f,y+1.95f,glass);
                for(float s:{-1.f,1.f}) end.box(x+s*.98f,-.14f,.56f,.12f,y,y+2,0x597263);
            }
        }
        side(0,17.91f,-pi/2).portal(5,1.38f);
        side(23,34.8f,0).campanile();
    }
};
}

bool buildConcepcion(Building& b) {
    Point x{.9063f,.4226f},z{x.z,-x.x};
    Point origin=*std::min_element(b.ring.begin(),b.ring.end(),[](Point a,Point c){return a.x<c.x;});
    float length=0,width=0;
    for(Point p:b.ring) {
        auto d=p-origin;
        length=std::max(length,d.x*x.x+d.z*x.z);
        width=std::max(width,d.x*z.x+d.z*z.z);
    }
    if(std::abs(length-83.6f)>2 || std::abs(width-38.5f)>2) return false;
    b.height=30.89f;
    b.floors=2;
    b.mappedWall=true;
    b.shape="hipped";
    b.wall=ivory;
    b.roof=Concepcion::clay;
    Concepcion{{b,origin,x,z}}.build();
    return true;
}

// Palacio Insular. Align the five-bay portico with the projecting edge
// on Plaza de España. The taller corner faces the waterfront.
bool buildCabildo(Building& b) {
    if(b.ring.empty()) return false;
    Point x{-.911f,-.412f},z{-.412f,.911f};
    auto project=[](Point a,Point axis){return a.x*axis.x+a.z*axis.z;};
    float l=1e6f,r=-1e6f,f=1e6f,h=-1e6f;
    for(auto p:b.ring) {
        l=std::min(l,project(p,x)); r=std::max(r,project(p,x));
        f=std::min(f,project(p,z)); h=std::max(h,project(p,z));
    }
    if(std::abs(r-l-35.6f)>3 || std::abs(h-f-55.4f)>3) return false;
    Point centre=x*((l+r)*.5f)+z*((f+h)*.5f);
    constexpr RGB stone=0x837973, cream=0xeadcc2, trim=0xc5b59b;
    b.height=50; b.floors=5; b.shape="flat"; b.mappedWall=true;
    b.wall=cream; b.roof=trim;
    Cathedral mesh{b,centre,x,z};
    mesh.box(0,1.65f,35.6f,52,0,5,stone);
    mesh.box(0,1.65f,35.6f,52,5,20,cream);
    mesh.box(0,1.65f,36.4f,52.8f,19.7f,20.4f,trim);
    auto sides=[&](Point origin,float width,float depth,auto draw) {
        Point a=x,d=z;
        for(int i=0;i<4;i++) {
            Cathedral side{b,origin-d*(depth/2),a,d};
            draw(side,width,i);
            std::swap(width,depth);
            std::swap(a,d);
            d=d*(-1);
        }
    };
    sides(centre+z*1.65f,35.6f,52,[&](Cathedral side,float w,int face){
        int bays=face%2?17:11;
        for(int i=0;i<bays;i++) {
            float u=w*((i+.5f)/bays-.5f);
            if(!face && std::abs(u)<9.6f) continue;
            for(int j=0;j<5;j++) {
                float y=1.4f+3.77f*j;
                side.box(u,-.05f,1.5f,.15f,y,y+2.25f,glass);
                side.box(u,-.12f,1.83f,.26f,y-.16f,y,trim);
            }
        }
    });
    auto arcade=[](Cathedral side,int count,float step,float bottom,float spring,float top) {
        float radius=.39f*step;
        for(int i=0;i<=count;i++) {
            float u=(i-count*.5f)*step;
            side.box(u,0,.22f*step,.6f,bottom,top,basalt);
            if(i==count) break;
            auto arch=[&](int k) {
                float a=k*pi/10;
                return V{u+.5f*step-radius*cosf(a),spring+radius*sinf(a),-.3f};
            };
            for(int k=0;k<10;k++) {
                auto a=arch(k),c=arch(k+1);
                side.quad(a,c,{c.x,top,c.z},{a.x,top,a.z},basalt);
            }
        }
    };
    Cathedral front{b,centre-z*27.65f,x,z};
    for(int i=-1;i<=1;i++) front.box(i*3.6f,3.19f,2.5f,.25f,0,4.5f,wood);
    arcade(front,5,3.8f,0,3.7f,5.6f);
    front.box(0,1.6f,19.8f,4,5.6f,6,stone);
    front.box(0,2,19,3.3f,6,19,cream);
    for(int i=-3;i<=2;i++) {
        front.round((i+.5f)*3.8f,0,6,17,.39f,.34f,stone,10);
        if(i>-3) for(float y:{6.5f,10.3f,14.1f})
            front.box(i*3.8f,.3f,2.25f,.2f,y,y+2.55f,glass);
    }
    front.box(0,1.5f,20,4.2f,17,18.5f,stone);
    front.box(0,1.5f,20.5f,4.5f,18.5f,19,trim);
    for(float i:{-1.f,1.f}) for(float j:{-1.f,1.f}) {
        if(i<0 && j<0) continue;
        for(int k=0;k<3;k++)
            mesh.box(i*14,j*22+1.65f,7.f-k*1.6f,7.f-k*1.6f,20+k,21+k, k==1?stone:cream);
    }
    Point tower=centre-x*12.8f-z*19.35f;
    Cathedral top{b,tower,x,z};
    top.box(0,0,10,10,19,39,cream);
    for(float y:{21.f,32.f,38.8f}) top.box(0,0,10.8f,10.8f,y,y+.55f,stone);
    sides(tower,10,10,[&](Cathedral side,float,int){
        for(float u:{-4.f,4.f}) side.round(u,0,21,32,.4f,.4f,stone,8);
        for(int j=0;j<3;j++) for(float u:{-2.f,0.f,2.f})
            side.box(u,0,1.2f,.22f,22+3.4f*j,24.4f+3.4f*j,glass);
        side.dial(0,35.7f,2.64f,true);
        arcade(side,5,1.92f,39.35f,41.7f,42.6f);
    });
    for(int i=0;i<3;i++) {
        float w=10.6f-2.7f*i,y=42.6f+i*2.35f;
        top.box(0,0,w,w,y,y+.45f,trim);
        sides(tower,w-1,w-1,[&](Cathedral side,float span,int){
            for(int k=0;k<6;k++) side.box(span*(k/6.f-.5f),0,.35f,.35f,y+.45f,y+2.35f,stone);
        });
    }
    top.box(0,0,4.8f,4.8f,49.65f,50,trim);
    return true;
}

bool buildPlazaMonument(Building& b) {
    if(b.id!=186269060 && b.id!=186269069 && b.id!=186269072) return false;
    constexpr RGB rock=0x938678, sill=0xc6baa7;
    b.mappedWall=true;
    b.wall=rock; b.roof=sill; b.floors=1; b.shape="flat";
    if(b.id==186269060) {
        Cathedral m{b,(b.lo+b.hi)*.5f,{-.911f,-.412f},{-.412f,.911f}};
        b.height=25;
        m.box(0,0,5.8f,8.4f,0,1,sill);
        m.box(0,0,5.4f,7.9f,1,4.5f,rock);
        m.box(0,0,5.8f,8.2f,4.5f,5,sill);
        m.box(0,0,4,5,5,25,rock);
        m.box(0,0,11,5,17,20,sill);
        for(float z:{-2.51f,2.51f}) for(float x:{-.7f,0.f,.7f})
            m.box(x,z,.43f,.06f,6,16,glass);
    } else {
        // Follow both curves of the mapped colonnade, independent of ring order.
        b.height=7;
        for(auto t:b.triangles) for(float y:{.8f,7.f})
            b.shell.push_back({{t[0],y},{t[1],y},{t[2],y},sill});
        Point a=b.ring.back();
        for(auto c:b.ring) {
            Point d=c-a;
            float length=std::hypot(d.x,d.z);
            if(length<.01f) continue;
            Cathedral m{b,(a+c)*.5f,d*(1/length),{d.z/length,-d.x/length}};
            m.box(0,0,length,.12f,0,.8f,rock);
            m.box(0,0,length,.12f,6.2f,7,sill);
            m.round(-length/2,0,.8f,6.2f,.31f,.28f,rock,8);
            a=c;
        }
    }
    return true;
}
