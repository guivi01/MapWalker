#include "architecture.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
using RGB=std::uint32_t;
constexpr Point across{-.344f,.939f},out{-.939f,-.344f};
constexpr RGB iron=0x323d3b, basalt=0x766b60, sandstone=0xc6b49c;
float dot(Point a,Point b) { return a.x*b.x+a.z*b.z; }

// Looking from the church towards the Ateneo. z increases away from the portico.
struct Frame {
    Point centre,x=across,z=out;
    Point at(float u,float v) const { return centre+x*u+z*v; }
    Point local(Point p) const { return {dot(p-centre,x),dot(p-centre,z)}; }
};

struct Mesh {
    Frame frame;
    std::vector<Face>& faces;
    void box(float x,float z,float width,float depth,float bottom,float top,RGB tint,Finish finish=Finish::Plain) {
        float l=x-width/2,r=x+width/2,f=z+depth/2,b=z-depth/2;
        Point a=frame.at(l,f),c=frame.at(r,f),d=frame.at(r,b),e=frame.at(l,b);
        auto quad=[&](Vertex p,Vertex q,Vertex s,Vertex t) {
            faces.push_back({p,q,s,tint,finish});
            faces.push_back({p,s,t,tint,finish});
        };
        auto wall=[&](Point p,Point q){ quad({p,bottom},{q,bottom},{q,top},{p,top}); };
        wall(a,c); wall(c,d); wall(d,e); wall(e,a);
        quad({a,top},{c,top},{d,top},{e,top});
        if(bottom>0) quad({e,bottom},{d,bottom},{c,bottom},{a,bottom});
    }
};

// Furniture uses the same ground fitting, visibility, shadows and obstacle
// tests as walls. The collision rectangle includes a small walking margin.
Building* fixture(World& w,Frame f,float width,float depth,float height,const char* kind) {
    float x=width/2,z=depth/2;
    Path ring{f.at(-x,-z),f.at(x,-z),f.at(x,z),f.at(-x,z)};
    if(!w.unobstructed(f.centre)) return nullptr;
    for(auto p:ring) if(!w.unobstructed(p)) return nullptr;
    std::vector<Area> areas;
    addArea(areas,ring,height);
    if(areas.empty()) return nullptr;
    auto& b=w.blocks.emplace_back();
    static_cast<Area&>(b)=std::move(areas.front());
    b.mappedWall=true;
    b.kind=kind;
    return &b;
}

void bench(World& w,Frame f) {
    auto b=fixture(w,f,2.5f,1.02f,1.02f,"bench");
    if(!b) return;
    Mesh m{f,b->shell};
    for(int i=0;i<5;i++) {
        m.box(0,-.22f+.112f*i,2.12f,.096f,.43f,.493f,0xa36237,Finish::Timber);
        m.box(0,.255f+.019f*i,2.12f,.069f,.54f+.098f*i,.625f+.098f*i,0x8a4a2d,Finish::Timber);
    }
    for(float x:{-.84f,.84f}) {
        m.box(x,0,.105f,.60f,.35f,.43f,iron);
        for(float z:{-.19f,.19f}) {
            m.box(x,z,.12f,.11f,0,.36f,iron);
            m.box(x,z,.17f,.19f,0,.065f,iron);
        }
        m.box(x,.336f,.074f,.08f,.36f,1.02f,iron);
        m.box(x,-.18f,.07f,.07f,.49f,.69f,iron);
        m.box(x,.05f,.09f,.53f,.68f,.735f,iron);
    }
}

void bed(World& w,Frame f) {
    auto b=fixture(w,f,4.25f,1.86f,.62f,"planter");
    if(!b) return;
    Mesh m{f,b->shell};
    m.box(0,0,4.2f,1.8f,0,.19f,basalt);
    m.box(0,0,3.99f,1.59f,.19f,.22f,0x4c3527,Finish::Soil);
    m.box(0,0,3.58f,.83f,.22f,.59f,0x457130,Finish::Leaves);
    for(int i=0;i<19;i++) for(float side:{-1.f,1.f}) {
        float x=(i-9)*.205f,z=side*(.60f+.05f*sinf(i*12.f));
        float h=.33f+.044f*cosf(3.7f*i+side);
        m.box(x,z,.21f,.29f,.22f,h,0x527b32,Finish::Leaves);
        m.box(x,z,.145f,.14f,h,h+.084f,i%3?0xe46487:0xffadad);
    }
}

void lamp(World& w,Frame f) {
    auto b=fixture(w,f,.65f,.65f,4.95f,"street_lamp");
    if(!b) return;
    Mesh m{f,b->shell};
    m.box(0,0,.38f,.38f,0,.18f,basalt);
    m.box(0,0,.21f,.21f,.18f,.83f,iron);
    m.box(0,0,.12f,.12f,.83f,4.48f,iron);
    m.box(0,0,.55f,.55f,4.47f,4.55f,iron);
    m.box(0,0,.43f,.43f,4.55f,4.83f,0xffe8aa);
    m.box(0,0,.60f,.60f,4.83f,4.91f,iron);
    m.box(0,0,.26f,.26f,4.91f,4.95f,iron);
}
}

void plantLagunaPlaza(World& w) {
    if(w.concepcionOrigin) {
        Frame f{*w.concepcionOrigin,{.9063f,.4226f},{.4226f,-.9063f}};
        // OSM tree row along the north edge of the pedestrian square.
        for(Point local:Path{{38.6f,45.4f},{45.5f,45.6f},{52,47.4f},{60.5f,44.6f}}) {
            Point p=f.at(local.x,local.z);
            auto tree=std::find_if(w.trees.begin(),w.trees.end(),[&](const Tree& t){return dot(t.p-p,t.p-p)<4;});
            bool palm=local.x==52;
            if(tree==w.trees.end() && w.unobstructed(p))
                w.trees.push_back({p,palm?13.f:7.f,3020+unsigned(local.x),false,palm?CrownType::FanPalm:CrownType::Round,true});
            else if(tree!=w.trees.end() && palm) {
                tree->form=CrownType::FanPalm;
                tree->mappedType=true;
                if(!tree->mappedHeight) tree->height=13;
            }
            bed(w,{p,f.x,f.z});
            bench(w,{p-f.z*1.85f,f.x,f.z});
        }
        for(float x:{30.f,43.f,57.f,68.f}) lamp(w,{f.at(x,42),f.x,f.z});
    }
    if(!w.plazaOrigin) return;
    Frame plaza{*w.plazaOrigin};
    // Match existing tree nodes first. Some Overpass responses omit all nodes.
    struct Plant { float x,z,h; CrownType form; };
    const Plant row[]={{-27.1f,12.3f,10,CrownType::Round},{-16.2f,11.1f,13,CrownType::FanPalm},
        {-7.4f,9.5f,15,CrownType::FanPalm},{10.6f,10.5f,14,CrownType::FanPalm},
        {19.3f,9.7f,12,CrownType::FanPalm},{31.7f,7.4f,9,CrownType::Round}};
    unsigned seed=2800;
    for(auto plant:row) {
        ++seed;
        Point p=plaza.at(plant.x,plant.z);
        auto it=std::find_if(w.trees.begin(),w.trees.end(),[&](auto& tree){
            Point d=tree.p-p; return dot(d,d)<6.25f;
        });
        if(it!=w.trees.end()) {
            if(!it->mappedType) {
                it->form=plant.form;
                it->conifer=false;
                it->mappedType=true;
                if(!it->mappedHeight) it->height=plant.h;
            }
        } else if(w.unobstructed(p)) w.trees.push_back({p,plant.h,seed,false,plant.form,true});
    }
    for(float x:{-16.2f,-7.4f,10.6f,19.3f}) {
        float z=x<0?10.3f-.18f*(x+12):10.1f-.09f*(x-15);
        bed(w,{plaza.at(x,z)});
        bench(w,{plaza.at(x,z-1.85f)});
        bench(w,{plaza.at(x,z+1.85f),across*(-1),out*(-1)});
    }
    for(float x:{-20.f,-4.f,6.9f,23.1f}) lamp(w,{plaza.at(x,10.5f-.05f*x)});
}

void paveLagunaPlaza(World& w) {
    Frame frame{};
    // Draw as terrain decals after the pedestrian road. Leave the mapped
    // pool on the north side uncovered. Align the street edge with the shops.
    auto paving=[&](float x0,float x1,float z0,float z1,RGB tint,float slope=0.f) {
        Point a=frame.at(x0,z0+slope*x0),b=frame.at(x1,z0+slope*x1);
        Point c=frame.at(x1,z1+slope*x1),d=frame.at(x0,z1+slope*x0);
        if(frame.x.x*frame.z.z<frame.x.z*frame.z.x) std::swap(b,d);
        w.terrain.drape({{a,0},{d,0},{c,0},tint,Finish::Paving},w.land);
        w.terrain.drape({{a,0},{c,0},{b,0},tint,Finish::Paving},w.land);
    };
    if(w.concepcionOrigin) {
        frame={*w.concepcionOrigin,{.9063f,.4226f},{.4226f,-.9063f}};
        paving(26,70,25,46,0xc6bba9);
        paving(70,91,25,37,0xc6bba9);
        paving(1,26,38,47,0xc6bba9);
        for(float z:{27.f,28.f,34.f,40.f,41.f}) paving(26,70,z,z+.2f,0x82776f);
        for(float x=28;x<70;x+=6) paving(x,x+.21f,27,41,0x82776f);
        paving(37,41,25,35,0xd7cbb8);
    }
    if(!w.plazaOrigin) return;
    frame={*w.plazaOrigin};
    paving(-21,31,0,15,0xc4b6a4);
    paving(-31,33,13.4f,21,0xb19d8f,-.09f);
    for(float z:{13.5f,14.f,18.7f,19.2f}) paving(-31,33,z,z+.15f,0x756763,-.09f);
    for(float z:{1.4f,6.6f,12.15f}) paving(-21,21,z,z+.2f,0x88796d);
    for(float x:{-20.f,-12.f,-4.f,4.f,12.f,20.f}) paving(x-.11f,x+.11f,1.4f,12.35f,0x88796d);
    paving(-3.84f,3.84f,1.6f,12.15f,0xd1c5af);
}

// Split long mapped apartment blocks into shop-sized frontages. The rear
// walls, courtyards and roof geometry remain part of the original OSM mesh.
bool plazaFacade(Building& b,Point origin,Point a,Point end) {
    if(b.part || b.base>0 || b.floors<1 || b.floors>5 || b.height-b.rise<4) return false;
    Frame plaza{origin};
    Point d=end-a;
    float width=hypotf(d.x,d.z);
    if(width<3) return false;
    Point axis=d*(1/width),normal{axis.z,-axis.x};
    Point mid=plaza.local((a+end)*.5f);
    bool opposite=std::abs(mid.x)<36 && mid.z>16 && mid.z<26 && dot(normal,out)<-.8f;
    bool sides=std::abs(mid.x)>33 && std::abs(mid.x)<47 && std::abs(mid.z)<26 &&
               dot(normal,across)*mid.x<0 && width<60;
    if(!opposite && !sides) return false;
    Frame wall{end,axis*(-1),normal};
    Mesh m{wall,b.shell};
    Mesh detail{wall,b.details};
    bool ateneo=b.id==-2641750;
    float top=b.height-b.rise,storey=top/b.floors;
    int units=ateneo?1:std::max(1,int(std::round(width/9.f)));
    float span=width/units;
    RGB paint[]={0xe9b38a,0xf2e7cf,0xc7d9d3,0xe8cb84,0xd19a81};
    for(int i=0;i<units;i++) {
        float centre=(i+.5f)*span;
        float along=plaza.local(wall.at(centre,0)).x;
        RGB stucco=b.mappedWall?b.wall:ateneo?0xf7dfa9:paint[int(std::abs(along)*.27f+i)%5];
        bool veranda=!ateneo && span>5 && i%2==0;
        RGB wood=ateneo?0x634237:veranda?0x4c3e36:0x345654;
        m.box(centre,.036f,span-.01f,.07f,.03f,top,stucco,Finish::Plaster);
        m.box(centre,.09f,span-.02f,.05f,0,storey-.06f,ateneo?sandstone:0xb6a893,Finish::Stone);
        m.box(centre,.16f,span-.01f,.34f,top-.19f,top+.03f,basalt);
        m.box(centre,.19f,span-.01f,.42f,top+.03f,top+.12f,0xf4ead5);
        for(float s:{-1.f,1.f})
            m.box(centre+s*(span/2-.13f),.122f,.22f,.10f,0,top-.19f,ateneo?basalt:0xf5ead4);
        int bays=std::max(1,int(std::round(span/2.75f)));
        float step=span/bays;
        for(int floor=0;floor<b.floors;floor++) {
            float base=floor*storey;
            if(floor) m.box(centre,.135f,span-.03f,.17f,base-.08f,base+.06f,basalt);
            for(int j=0;j<bays;j++) {
                float x=centre+(j+.5f-bays*.5f)*step;
                bool door=!floor && j==bays/2;
                float low=base+(door?0.f:floor?.20f:.105f)*storey,high=base+.84f*storey;
                float pane=std::min(step*.72f,floor?1.36f:2.16f);
                m.box(x,.15f,pane+.18f,.12f,low,high,wood);
                detail.box(x,.223f,pane,.045f,low+.12f,high-.12f,door?0x674437:0x405567,
                           door?Finish::Timber:Finish::Glass);
                for(int bar=1;bar<=3;bar++) {
                    float h=low+(high-low)*bar/4;
                    detail.box(x,.26f,pane,.045f,h-.026f,h+.026f,door?wood:0xe8e0d2);
                }
                detail.box(x,.27f,.058f,.04f,low+.08f,high-.08f,door?wood:0xe8e0d2);
                if(!door) m.box(x,.19f,pane+.32f,.30f,low-.08f,low+.035f,basalt);
            }
            if(floor && veranda) {
                m.box(centre,.41f,span-.65f,.86f,base-.13f,base+.04f,wood);
                detail.box(centre,.79f,span-.71f,.055f,base+.04f,base+.83f,iron,Finish::Railing);
                m.box(centre,.79f,span-.64f,.11f,base+.83f,base+.94f,wood);
            }
        }
        if(!ateneo && span>4.5f) {
            RGB fabric=i%2?0xa54535:0x39726a;
            m.box(centre,.53f,span-.58f,1,storey-.58f,storey-.49f,fabric);
            m.box(centre,1,span-.58f,.09f,storey-.76f,storey-.56f,fabric);
        }
        if(ateneo) {
            m.box(centre,.07f,span-.08f,.16f,top+.12f,top+.65f,basalt,Finish::Railing);
            m.box(centre,.07f,span-.04f,.21f,top+.65f,top+.75f,basalt);
        }
    }
    b.allowPhotoStyle=false;
    return true;
}

void testPlaza() {
    World w;
    w.plazaOrigin=Point{};
    Frame f{};
    w.trees.push_back({f.at(-16.2f,11.1f),11,5,false,CrownType::Default,false,true});
    plantLagunaPlaza(w);
    paveLagunaPlaza(w);
    if(w.land.empty() || w.trees.size()!=6 || w.trees.front().height!=11 ||
       w.trees.front().form!=CrownType::FanPalm || w.walkable(f.at(-7.4f,7.62f)))
        throw std::runtime_error("Plaza paving, palm or bench regression");
    for(int z=1;z<20;z++) if(!w.walkable(f.at(0,float(z))))
        throw std::runtime_error("Blocked portico approach");
    Building ateneo;
    ateneo.id=-2641750; ateneo.height=10; ateneo.floors=3;
    if(!plazaFacade(ateneo,{},f.at(-8,22),f.at(1,21)) || ateneo.details.empty())
        throw std::runtime_error("Ateneo facade regression");
}
