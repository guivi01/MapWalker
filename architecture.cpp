#include "architecture.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>

using namespace std;

Point projectNode(pugi::xml_node node,double lat,double lon,double scale) {
    return {float((node.attribute("lon").as_double()-lon)*111320*scale),
            float((lat-node.attribute("lat").as_double())*111320)};
}

namespace {
using Node=pugi::xml_node;
using RGB=uint32_t;
float dot(Point a,Point b) { return a.x*b.x+a.z*b.z; }
float len(Point a) { return hypotf(a.x,a.z); }
bool same(Point a,Point b) { return a.x==b.x && a.z==b.z; }
string tag(Node n,const char* key) {
    return n.find_child_by_attribute("tag","k",key).attribute("v").value();
}
float metres(string value) {
    char* unit=nullptr;
    float n=strtof(value.c_str(),&unit);
    if(!isfinite(n) || n<=0 || n>5000) return 0;
    while(*unit==' ') ++unit;
    if(*unit=='\'' || string(unit)=="ft" || string(unit)=="feet")
        return .3048f*n+(*unit=='\''?clamp(atoi(unit+1),0,11)*.0254f:0);
    if(string(unit)=="cm") return n*.01f;
    return !*unit || string(unit)=="m"?n:0;
}

RGB shade(RGB color,float factor) {
    auto channel=[&](int shift){ return min(255u,unsigned(((color>>shift)&255)*factor))<<shift; };
    return channel(16)|channel(8)|channel(0);
}

RGB pigment(string name,string material,RGB fallback) {
    static const map<string,RGB> colors{
        {"red",0xaf4935},{"brown",0x845742},{"blue",0x54769a},{"green",0x618269},
        {"white",0xfffcf3},{"black",0x292c35},{"grey",0x93969a},{"gray",0x93969a},
        {"yellow",0xe7c57b},{"orange",0xd27c48},{"beige",0xe7d6b5},{"cream",0xffefcc},
        {"darkgrey",0x555963},{"light_grey",0xc7c7c4},{"sand",0xd9bb92}};
    static const map<string,RGB> materials{
        {"brick",0xbc7158},{"stone",0xcebda3},{"limestone",0xead9b9},{"sandstone",0xd8b28b},
        {"glass",0x84adbd},{"concrete",0xc3bfba},{"plaster",0xf3dfbf},{"wood",0xa37754},
        {"slate",0x536276},{"tiles",0xb7654c},{"roof_tiles",0xb7654c},{"tile",0xb7654c},
        {"metal",0x8e9ca7},{"zinc",0x8795a1},{"copper",0x65a693},{"grass",0x78965e},
        {"asphalt",0x555962},{"thatch",0xb99661},{"tar_paper",0x494c54}};
    if(name.size()==7 && name.front()=='#' && name.find_first_not_of("0123456789abcdefABCDEF",1)==string::npos)
        return RGB(strtoul(name.c_str()+1,nullptr,16));
    if(colors.count(name)) return colors.at(name);
    return materials.count(material)?materials.at(material):fallback;
}

// A pitched roof is the lower envelope of planes. Clip each footprint
// triangle to each slope, retaining concave boundaries and courtyard voids.
struct Plane {
    Point gradient;
    float bias;
    float operator()(Point p) const { return dot(p,gradient)+bias; }
};
vector<Plane> slopes(const Building& b,Node n) {
    if(b.rise<=0) return {{{},0}};
    Point along{},prev=b.ring.back();
    for(auto v:b.ring) {
        if(len(v-prev)>len(along)) along=v-prev;
        prev=v;
    }
    along=along*(1/len(along));
    Point across{-along.z,along.x};
    if(tag(n,"roof:orientation")=="across") swap(across,along);
    string dir=tag(n,"roof:direction");
    static const map<string,int> bearings{{"N",0},{"NE",45},{"E",90},{"SE",135},{"S",180},{"SW",225},{"W",270},{"NW",315}};
    if(!dir.empty() && (bearings.count(dir) || dir.find_first_not_of("0123456789.")==string::npos)) {
        float rad=(bearings.count(dir)?bearings.at(dir):metres(dir))*.01745329252f;
        across={sin(rad),-cos(rad)};
        along={-across.z,across.x};
    }
    auto bounds=[&](Point axis){
        float low=dot(axis,b.ring[0]),high=low;
        for(auto p:b.ring) { low=min(low,dot(axis,p)); high=max(high,dot(axis,p)); }
        return pair<float,float>{low,high};
    };
    auto [l,r]=bounds(across);
    auto [a,z]=bounds(along);
    float width=max(.01f,r-l),depth=max(.01f,z-a);
    if(b.shape=="cone" || b.shape=="dome") {
        // Tangent planes form an elliptical cone or a faceted hemisphere.
        vector<Plane> facets;
        Point centre=across*((l+r)*.5f)+along*((a+z)*.5f);
        for(int i=0;i<16;i++) {
            float angle=i*.39269908f;
            Point dir=across*(2*cos(angle)/width)+along*(2*sin(angle)/depth);
            auto tangent=[&](float slope,float lift) {
                Point g=dir*(-slope*b.rise);
                facets.push_back({g,lift*b.rise-dot(g,centre)});
            };
            if(b.shape=="cone") tangent(1,1);
            else {
                tangent(.2f,1);
                tangent(.9f,1.35f);
                tangent(3.f,3.16f);
            }
        }
        return facets;
    }
    if(b.shape=="skillion") return {{across*(-b.rise/width),r*b.rise/width}};
    bool hip=b.shape=="hipped" || b.shape=="mansard" || b.shape=="pyramidal";
    bool steep=b.shape=="mansard" || b.shape=="gambrel";
    vector<Plane> planes;
    auto pairSlopes=[&](Point axis,float low,float high,float run){
        auto add=[&](float k,float y){
            planes.push_back({axis*k,y-low*k});
            planes.push_back({axis*(-k),y+high*k});
        };
        float k=b.rise/run;
        if(steep) { add(k*2.5f,0); add(k*.24f,b.rise*.76f); }
        else add(k,0);
    };
    pairSlopes(across,l,r,width*.5f);
    if(hip) pairSlopes(along,a,z,(b.shape=="pyramidal"?depth:min(depth,width))*.5f);
    return planes;
}

Path clip(const Path& polygon,Plane active,Plane other) {
    Path out;
    auto a=polygon.back();
    float da=other(a)-active(a);
    for(auto b:polygon) {
        float db=other(b)-active(b);
        if((da<0)!=(db<0)) out.push_back(a+(b-a)*(da/(da-db)));
        if(db>=0) out.push_back(b);
        a=b; da=db;
    }
    return out;
}

void generate(Building& b,Node n) {
    float top=b.height-b.rise;
    auto planes=slopes(b,n);
    // Small separation for coincident roofs of adjacent features.
    float offset=float(uint64_t(b.id)%13)*.001f;
    bool church=b.kind=="cathedral" || b.kind=="church" || b.kind=="chapel";
    bool belfry=tag(n,"tower:type")=="bell_tower";
    for(auto& slope:planes) {
        auto vertex=[&](Point p){ return Vertex{p,top+slope(p)+offset}; };
        RGB color=b.roof;
        for(auto& t:b.triangles) {
            Path poly(t.begin(),t.end());
            for(auto& other:planes)
                if(&slope!=&other && !poly.empty()) poly=clip(poly,slope,other);
            for(size_t i=2;i<poly.size();i++)
                b.shell.push_back({vertex(poly[0]),vertex(poly[i]),vertex(poly[i-1]),color,b.covering});
        }
    }
    auto walls=[&](const Path& ring) {
        Point u=ring.back();
        for(Point v:ring) {
            Point d=v-u;
            float length=len(d);
            if(length<.01f) { u=v; continue; }
            Point normal{d.z/length,-d.x/length};
            RGB wall=b.wall;
            // Split end walls at roof ridges so gables meet the roof exactly.
            for(auto& slope:planes) {
                float start=0,end=1;
                for(auto& other:planes) {
                    float s=other(u)-slope(u),e=other(v)-slope(v);
                    if(s<0 && e<0) { end=-1; break; }
                    if(s<0) start=max(start,s/(s-e));
                    if(e<0) end=min(end,s/(s-e));
                }
                if(end<=start) continue;
                Point a=u+d*start,c=u+d*end;
                Vertex l{a,b.base},r{c,b.base},lt{a,top+slope(a)+offset},rt{c,top+slope(c)+offset};
                b.shell.push_back({l,lt,rt,wall,b.facade});
                b.shell.push_back({l,rt,r,wall,b.facade});
            }
            auto panel=[&](vector<Face>& mesh,float centre,float width,float bottom,float high,float lift,RGB tint,Finish finish=Finish::Plain) {
                Point p=u+d*centre+normal*lift;
                Point a=p-d*(width*.5f/length),c=p+d*(width*.5f/length);
                mesh.push_back({{a,bottom},{a,high},{c,high},tint,finish});
                mesh.push_back({{a,bottom},{c,high},{c,bottom},tint,finish});
            };
            if(length>1.8f && top-b.base>1.8f && b.kind!="roof") {
                int bays=clamp(int(length/(church?4.5f:3.05f)+.4f),1,70);
                float storey=(top-b.base)/b.floors;
                float pane=min(church?2.65f:1.42f,.48f*length/bays);
                panel(b.details,.5f,length,top-.19f,top,.035f,shade(wall,.71f));
                for(int floor=0;floor<b.floors;floor++) {
                    float y=b.base+floor*storey;
                    if(floor) panel(b.trim,.5f,length,y-.12f,y+.015f,.045f,shade(wall,1.12f));
                    for(int i=0;i<bays;i++) {
                        float centre=(i+.5f)/bays;
                        bool door=!floor && b.base==0 && b.entrances.empty() && i==bays/2 && length>5 && normal.z>.65f;
                        bool nearDoor=false;
                        if(!floor) for(auto p:b.entrances) if(len(p-(u+d*centre))<1.5f) nearDoor=true;
                        if(nearDoor) continue;
                        if(church && !door) {
                            if(storey<2.5f || (belfry && floor<2)) continue;
                            float low=y+.19f*storey,high=y+.70f*storey;
                            auto arch=[&](float width,float lift,RGB tint,Finish finish=Finish::Plain) {
                                panel(b.details,centre,width,low,high,lift,tint,finish);
                                Point mid=u+d*centre+normal*lift;
                                Point edge=d*(width*.5f/length);
                                b.details.push_back({{mid-edge,high},{mid,high+.22f*storey},{mid+edge,high},tint,finish});
                            };
                            arch(pane+.38f,.05f,shade(wall,.67f));
                            arch(pane,.08f,belfry?0x282933:0x344657,belfry?Finish::Plain:Finish::Glass);
                            panel(b.details,centre,.14f,low,high+.13f*storey,.11f,shade(wall,.93f));
                            panel(b.details,centre,pane+.62f,low-.22f,low,.15f,shade(wall,1.15f));
                            continue;
                        }
                        float low=door?0:y+storey*.24f,high=y+storey*.81f;
                        RGB glass=door?0x513e35:((i+floor*7+b.id)%5==0?0x7e9da5:0x3a5364);
                        panel(b.details,centre,pane,low,high,.05f,glass,door?Finish::Timber:Finish::Glass);
                        if(!door) {
                            panel(b.trim,centre,pane+.22f,low-.105f,low,.10f,shade(wall,1.18f));
                            panel(b.trim,centre,.068f,low,high,.073f,shade(wall,.90f));
                            panel(b.trim,centre,pane,high-.35f,high-.28f,.072f,shade(wall,.90f));
                        }
                    }
                }
            }
            for(auto p:b.entrances) if(same(u,p) && b.base==0) {
                panel(b.details,0,1.5f,0,min(2.65f,top),.085f,0x49382e,Finish::Timber);
                panel(b.trim,0,1.15f,1.65f,min(2.42f,top),.11f,0x73939a,Finish::Glass);
            }
            u=v;
        }
    };
    walls(b.ring);
    for(auto& hole:b.holes) walls(hole);
}

void design(Building& b,Node n,bool paris) {
    auto get=[&](const char* key){return tag(n,key);};
    auto number=[&](const char* key){return metres(get(key));};
    unsigned seed=unsigned(b.id)*2654435761u;
    bool small=b.kind=="house" || b.kind=="detached" || b.kind=="terrace";
    bool shed=b.kind=="garage" || b.kind=="shed" || b.kind=="garages";
    bool historic=b.kind=="church" || b.kind=="cathedral" || get("building:architecture")=="gothic";
    bool commercial=b.kind=="office" || b.kind=="commercial" || b.kind=="industrial";
    float levels=number("building:levels");
    float minLevel=number("building:min_level");
    b.base=number("min_height");
    if(!b.base) b.base=3*minLevel;
    if(n) b.height=number("height");
    b.mappedHeight=b.height>0;
    if(!b.height) b.height=number("building:height");
    if(!b.height) b.height=number("est_height");
    float roofLevels=number("roof:levels");
    b.shape=get("roof:shape");
    b.mappedShape=!b.shape.empty();
    b.rise=number("roof:height");
    if(!b.rise) b.rise=roofLevels*2.6f;
    if(b.shape.empty()) {
        if(b.part || commercial || shed || levels>=10) b.shape=b.rise?"hipped":"flat";
        else if(paris && !historic) b.shape="mansard";
        else if(small || historic) b.shape="gabled";
        else b.shape=b.rise || (!levels && !b.mappedHeight && seed%3)?"hipped":"flat";
    }
    float span=min(b.hi.x-b.lo.x,b.hi.z-b.lo.z);
    if(b.shape=="flat") b.rise=0;
    else if(!b.rise) {
        float pitch=number("roof:angle");
        b.rise=pitch && pitch<89 ? .5f*span*tanf(pitch*.01745329252f) : clamp(span*.22f,.6f,4.f);
    }
    if(!b.height) {
        float typical=shed?1.f:small?2.f:paris?5.f:3.f;
        b.height=(levels?levels:typical+minLevel)*(historic?5.f:3.f)+b.rise;
    }
    b.height=clamp(b.height,.2f,350.f);
    b.base=min(b.base,b.height-.15f);
    b.rise=min(b.rise,b.height-b.base);
    float wallHeight=b.height-b.rise-b.base;
    b.floors=clamp(int(levels?levels-minLevel:roundf(wallHeight/(historic?13.f:3.f))),1,80);
    RGB masonry[]={0xe3c4a3,0xe8dac1,0xd3af92,0xf2dcbc,0xd6c6b4};
    RGB slate[]={0x697986,0x8797a4,0x56677b,0x768696};
    string wallColor=get("building:colour");
    if(wallColor.empty()) wallColor=get("building:facade:colour");
    string material=get("building:material");
    if(material.empty()) material=get("material");
    b.wall=pigment(wallColor,material,historic?0xe7d9bc:commercial?0xb9c6c8:masonry[seed%5]);
    b.roof=pigment(get("roof:colour"),get("roof:material"),
                   small && !paris && seed%2?0xa8543c:slate[(seed>>8)%4]);
    static const map<string,Finish> finishes{
        {"limestone",Finish::Stone},{"sandstone",Finish::Stone},{"stone",Finish::Stone},
        {"brick",Finish::Brick},{"bricks",Finish::Brick},{"plaster",Finish::Plaster},
        {"stucco",Finish::Plaster},{"wood",Finish::Timber},{"timber",Finish::Timber},
        {"glass",Finish::Glass},{"concrete",Finish::Concrete},{"slate",Finish::Slate},
        {"tile",Finish::Tile},{"tiles",Finish::Tile},{"roof_tiles",Finish::Tile},
        {"copper",Finish::Metal},{"zinc",Finish::Metal},{"metal",Finish::Metal},
        {"steel",Finish::Metal},{"asphalt",Finish::Concrete},{"tar_paper",Finish::Concrete}};
    auto covering=get("roof:material");
    b.facade=finishes.count(material)?finishes.at(material):
             historic || paris?Finish::Stone:small?Finish::Brick:commercial?Finish::Concrete:Finish::Plaster;
    b.covering=finishes.count(covering)?finishes.at(covering):
               b.shape=="flat"?Finish::Concrete:small && !paris && seed%2?Finish::Tile:Finish::Slate;
    generate(b,n);
}

// Even/odd scan conversion between consecutive vertex x coordinates produces
// trapezoids that cover the occupied ground, excluding all courtyard rings.
void courtyards(Building& b) {
    struct Edge {
        Point a,c;
        float at(float x) const { return a.z+(c.z-a.z)*((x-a.x)/(c.x-a.x)); }
    };
    vector<Edge> edges;
    set<float> cuts;
    auto add=[&](const Path& path) {
        Point a=path.back();
        for(auto c:path) {
            cuts.insert(c.x);
            if(a.x<c.x) edges.push_back({a,c});
            if(a.x>c.x) edges.push_back({c,a});
            a=c;
        }
    };
    add(b.ring);
    for(auto& hole:b.holes) add(hole);
    b.triangles.clear();
    for(auto it=next(cuts.begin());it!=cuts.end();++it) {
        float l=*prev(it),r=*it,x=(l+r)*.5f;
        vector<Edge> active;
        for(auto e:edges) if(e.a.x<=l && e.c.x>=r) active.push_back(e);
        sort(active.begin(),active.end(),[&](Edge a,Edge c){return a.at(x)<c.at(x);});
        for(size_t i=1;i<active.size();i+=2) {
            Point a{l,active[i-1].at(l)},c{r,active[i-1].at(r)};
            Point d{r,active[i].at(r)},e{l,active[i].at(l)};
            if(c.z<d.z) b.triangles.push_back({a,c,d});
            if(a.z<e.z) b.triangles.push_back({a,d,e});
        }
    }
}
using Segment=pair<long long,Path>;
vector<Path> join(vector<Segment> pieces,set<long long>& used) {
    vector<Path> rings;
    while(!pieces.empty()) {
        auto [id,ring]=move(pieces.back());
        pieces.pop_back();
        vector<long long> ids{id};
        while(!same(ring.front(),ring.back())) {
            auto it=find_if(pieces.begin(),pieces.end(),[&](auto& p){
                return same(ring.back(),p.second.front()) || same(ring.back(),p.second.back());
            });
            if(it==pieces.end()) break;
            auto& path=it->second;
            if(!same(ring.back(),path.front())) reverse(path.begin(),path.end());
            ring.insert(ring.end(),path.begin()+1,path.end());
            ids.push_back(it->first);
            pieces.erase(it);
        }
        if(ring.size()<4 || !same(ring.front(),ring.back())) continue;
        ring.pop_back();
        rings.push_back(move(ring));
        used.insert(ids.begin(),ids.end());
    }
    return rings;
}
} // namespace

void importBuildings(World& w,Node osm,double lat,double lon) {
    bool paris=abs(lat-48.8566)<.09 && abs(lon-2.3522)<.13;
    Path doors;
    for(auto node:osm.children("node"))
        if(!tag(node,"entrance").empty() && tag(node,"entrance")!="no")
            doors.push_back(projectNode(node,lat,lon,w.scale));
    auto read=[&](Node way) {
        Path points;
        for(auto nd:way.children("nd")) {
            if(!nd.attribute("lat") || !nd.attribute("lon")) return Path{};
            Point p=projectNode(nd,lat,lon,w.scale);
            if(points.empty() || !same(points.back(),p)) points.push_back(p);
        }
        return points;
    };
    vector<Node> sources;
    set<long long> members;
    auto add=[&](Node n,Path path,const vector<Path>& holes) {
        vector<Area> areas;
        addArea(areas,move(path));
        if(areas.empty()) return;
        Building b;
        static_cast<Area&>(b)=move(areas.front());
        b.id=n.attribute("id").as_llong();
        if(string(n.name())=="relation") b.id=-b.id;
        b.part=!tag(n,"building:part").empty() && tag(n,"building:part")!="no";
        b.kind=tag(n,"building");
        if(b.kind.empty()) b.kind=tag(n,"building:part");
        for(auto& ring:holes) if(b.contains(ring.front())) {
            vector<Area> inner;
            addArea(inner,ring);
            if(inner.empty()) continue;
            auto& edge=inner.front().ring;
            b.holes.emplace_back(edge.rbegin(),edge.rend());
        }
        if(!b.holes.empty()) courtyards(b);
        for(auto p:doors) for(auto v:b.ring)
            if(same(p,v)) { b.entrances.push_back(p); break; }
        sources.push_back(n);
        w.blocks.push_back(move(b));
    };
    for(auto rel:osm.children("relation")) {
        if(tag(rel,"type")!="multipolygon") continue;
        vector<Segment> outer,inner;
        for(auto m:rel.children("member")) {
            auto path=read(m);
            if(path.size()<2) continue;
            auto& group=string(m.attribute("role").value())=="inner"?inner:outer;
            group.emplace_back(m.attribute("ref").as_llong(),move(path));
        }
        set<long long> ignored,used;
        auto holes=join(move(inner),ignored);
        size_t before=w.blocks.size();
        for(auto& path:join(move(outer),used)) add(rel,move(path),holes);
        if(w.blocks.size()>before) members.insert(used.begin(),used.end());
    }
    for(auto way:osm.children("way")) {
        string kind=tag(way,"building"),part=tag(way,"building:part");
        if((kind.empty() || kind=="no") && (part.empty() || part=="no")) continue;
        if(members.count(way.attribute("id").as_llong()) || tag(way,"location")=="underground") continue;
        auto path=read(way);
        if(path.size()<4 || !same(path.front(),path.back())) continue;
        path.pop_back();
        add(way,move(path),{});
    }
    // An untyped part often belongs to a named landmark. Inherit its use
    // before choosing a facade, while retaining the part's own dimensions.
    for(size_t i=0;i<w.blocks.size();i++) {
        auto& b=w.blocks[i];
        if(b.part && b.kind=="yes" && !b.triangles.empty()) {
            auto& t=b.triangles.front();
            Point sample=(t[0]+t[1]+t[2])*(1.f/3);
            for(auto& parent:w.blocks)
                if(!parent.part && parent.kind!="yes" && parent.contains(sample)) {
                    b.kind=parent.kind;
                    break;
                }
        }
        design(b,sources[i],paris);
    }
    // Suppress an outline only when mapped ground parts cover most of it.
    // Sample the footprint rather than counting overlapping storeys twice.
    vector<const Building*> parts;
    for(auto& b:w.blocks) if(b.part && b.base<2) parts.push_back(&b);
    set<const Building*> replaced;
    for(auto& b:w.blocks) if(!b.part) {
        vector<const Building*> local;
        for(auto part:parts) if(part->lo.x<b.hi.x && part->hi.x>b.lo.x &&
                                 part->lo.z<b.hi.z && part->hi.z>b.lo.z) local.push_back(part);
        if(local.empty()) continue;
        int occupied=0,covered=0;
        for(int i=0;i<14;i++) for(int j=0;j<14;j++) {
            Point p{b.lo.x+(b.hi.x-b.lo.x)*(i+.5f)/14,b.lo.z+(b.hi.z-b.lo.z)*(j+.5f)/14};
            if(!b.contains(p)) continue;
            ++occupied;
            for(auto part:local) if(part->contains(p)) { ++covered; break; }
        }
        if(occupied && covered>=occupied*.85f) replaced.insert(&b);
    }
    w.blocks.erase(remove_if(w.blocks.begin(),w.blocks.end(),[&](const Building& b){
        return replaced.count(&b)!=0;
    }),w.blocks.end());
}

void demoBuilding(World& w,Path path,float height) {
    vector<Area> list;
    addArea(list,move(path));
    if(list.empty()) return;
    Building b;
    static_cast<Area&>(b)=move(list.front());
    b.id=w.blocks.size()+1;
    b.kind="house";
    b.height=height;
    design(b,{},false);
    b.mappedHeight=false;
    w.blocks.push_back(move(b));
}

void testArchitecture() {
    auto require=[](bool ok,const char* reason){ if(!ok) throw runtime_error(reason); };
    require(abs(metres("30' 6\"")-9.2964f)<.001f && metres("12 m")==12 &&
            metres("invalid")==0,"Architecture units regression");
    pugi::xml_document doc;
    doc.load_string(R"(<osm>
      <node lat="0" lon="0"><tag k="entrance" v="main"/></node>
      <relation id="73">
        <member type="way" role="outer" ref="2"><nd lat="0" lon="0"/><nd lat="0" lon=".001"/><nd lat=".001" lon=".001"/></member>
        <member type="way" role="outer" ref="3"><nd lat="0" lon="0"/><nd lat=".001" lon="0"/><nd lat=".001" lon=".001"/></member>
        <member type="way" role="inner" ref="4"><nd lat=".0003" lon=".0003"/><nd lat=".0003" lon=".0007"/>
        <nd lat=".0007" lon=".0007"/><nd lat=".0007" lon=".0003"/><nd lat=".0003" lon=".0003"/></member>
        <tag k="type" v="multipolygon"/><tag k="building" v="apartments"/>
        <tag k="height" v="18"/><tag k="building:levels" v="4"/><tag k="roof:height" v="4"/>
        <tag k="roof:shape" v="gabled"/><tag k="building:colour" v="#abcdef"/><tag k="roof:material" v="slate"/>
      </relation>
      <way id="5"><nd lat="0" lon="-.001"/><nd lat="0" lon="-.002"/>
        <nd lat=".001" lon="-.002"/><nd lat="0" lon="-.001"/>
        <tag k="building" v="church"/></way>
      <way id="6"><nd lat="0" lon="-.001"/><nd lat="0" lon="-.002"/>
        <nd lat=".001" lon="-.002"/><nd lat="0" lon="-.001"/>
        <tag k="building:part" v="yes"/><tag k="height" v="36 ft"/></way>
      <way id="7"><nd lat="0" lon="-.001"/><nd lat="0" lon="-.002"/>
        <nd lat=".001" lon="-.002"/><nd lat="0" lon="-.001"/>
        <tag k="building:part" v="roof"/><tag k="min_height" v="15"/>
        <tag k="height" v="22"/><tag k="roof:shape" v="pyramidal"/><tag k="roof:height" v="7"/></way>
    </osm>)");
    World w;
    importBuildings(w,doc.child("osm"),0,0);
    require(w.blocks.size()==3,"Building outline suppression regression");
    auto& b=w.blocks[0];
    require(b.holes.size()==1 && w.walkable({55,-55}) && !w.walkable({15,-15}) &&
            !b.intersects({47,-53},{66,-53}),"Courtyard collision regression");
    require(b.entrances.size()==1 && b.wall==0xabcdef && b.roof==0x536276 &&
            b.covering==Finish::Slate && !b.shell.empty() && b.shell.front().finish==Finish::Slate &&
            b.shell.back().finish==b.facade &&
            b.height==18 && b.floors==4 && b.rise==4,"Mapped architecture regression");
    float peak=0;
    for(auto& face:b.shell) for(auto v:{face.a,face.b,face.c}) peak=max(peak,v.y);
    require(abs(peak-18)<.02f,"Gable ridge regression");
    require(w.blocks[1].kind=="church" && abs(w.blocks[1].height-10.9728)<.01f &&
            w.blocks[2].base==15 && w.blocks[2].rise==7,"Part metadata regression");
    for(auto& block:w.blocks) for(auto& face:block.shell)
        for(auto v:{face.a,face.b,face.c})
            require(isfinite(v.p.x) && isfinite(v.p.z) && v.y>=block.base-.02f &&
                    v.y<=block.height+.02f,"Invalid roof or wall vertex");
}
