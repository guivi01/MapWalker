#include "architecture.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <map>
#include <filesystem>
#include <fstream>
#include <raylib.h>
#include <set>
#include <stdexcept>
#include <utility>

using namespace std;

bool loadHarbourCoast(pugi::xml_document& doc) {
    static const auto path=filesystem::path(GetApplicationDirectory())/"santa-cruz-coast.osm";
    return doc.load_file(path.c_str());
}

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
        {"palevioletred",0xdb7093},{"ivory",0xfffff0},{"silver",0xc0c0c0},{"darkgrey",0x555963},{"light_grey",0xc7c7c4},{"sand",0xd9bb92}};
    static const map<string,RGB> materials{
        {"brick",0xbc7158},{"stone",0xcebda3},{"limestone",0xead9b9},{"sandstone",0xd8b28b},
        {"glass",0x84adbd},{"concrete",0xc3bfba},{"plaster",0xf3dfbf},{"wood",0xa37754},
        {"slate",0x536276},{"tiles",0xb7654c},{"roof_tiles",0xb7654c},{"tile",0xb7654c},
        {"metal",0x8e9ca7},{"zinc",0x8795a1},{"copper",0x65a693},{"grass",0x78965e},
        {"granite",0xb4b2ac},{"ceramic",0xd9d4c9},{"wooden",0xa37754},{"asphalt",0x555962},{"thatch",0xb99661},{"tar_paper",0x494c54}};
    for(char& c:name) c=char(tolower(static_cast<unsigned char>(c)));
    if(name.size()==4 && name[0]=='#') name=string("#")+name[1]+name[1]+name[2]+name[2]+name[3]+name[3];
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

enum class Style { Generic, Paris, London, Scottish, Granite, Bay, Tokyo, Canary };

Style localStyle(double lat,double lon) {
    // Coarse design defaults for missing data, selected per footprint so a
    // change of streaming origin does not move the style boundaries.
    auto near=[&](double y,double x,double dy,double dx){return abs(lat-y)<dy && abs(lon-x)<dx;};
    if(near(48.8566,2.3522,.09,.13)) return Style::Paris;
    if(near(51.507,-.128,.17,.34)) return Style::London;
    if(near(55.95,-3.19,.085,.16)) return Style::Scottish;
    if(near(57.15,-2.11,.08,.15)) return Style::Granite;
    if(near(37.76,-122.44,.059,.077)) return Style::Bay;
    if(near(35.68,139.72,.17,.24)) return Style::Tokyo;
    if(near(28.30,-16.56,.31,.45)) return Style::Canary;
    return Style::Generic;
}

string firstTag(Node n,initializer_list<const char*> keys) {
    for(auto key:keys) {
        auto value=tag(n,key);
        if(!value.empty()) return value;
    }
    return {};
}

struct Evidence {
    string wall,roof,shape;
    float levels=0;
};

Evidence mapped(Node n) {
    auto levels=metres(tag(n,"building:levels"));
    if(!levels) {
        float h=metres(firstTag(n,{"height","building:height"}));
        if(h) levels=max(1.f,roundf(h/3.1f));
    }
    return {firstTag(n,{"building:material","building:facade:material","facade:material","material"}),
            tag(n,"roof:material"),tag(n,"roof:shape"),levels};
}

string useGroup(const Building& b) {
    if(b.kind=="terrace" || b.kind=="house" || b.kind=="detached" || b.kind=="semidetached_house") return "house";
    if(b.kind=="residential" || b.kind=="apartments") return "apartments";
    return b.kind;
}

// Learn only from original tags. Inferred attributes must never become
// evidence for another building or depend on the order of the XML ways.
struct Neighbourhood {
    struct Sample { Point centre; Evidence data; string use; };
    using Cell=pair<int,int>;
    map<Cell,vector<Sample>> cells;
    static Cell cell(Point p){return {int(floor(p.x/120)),int(floor(p.z/120))};}
    void add(const Building& b,Node n) {
        if(b.part) return;
        auto data=mapped(n);
        if(!data.levels && data.wall.empty() && data.roof.empty() && data.shape.empty()) return;
        Point p=(b.lo+b.hi)*.5f;
        cells[cell(p)].push_back({p,data,useGroup(b)});
    }
    Evidence estimate(const Building& b) const {
        if(b.part) return {};
        auto use=useGroup(b);
        Point p=(b.lo+b.hi)*.5f;
        auto [x,z]=cell(p);
        map<string,int> walls,roofs,shapes;
        vector<float> floors;
        for(int i=x-1;i<=x+1;i++) for(int j=z-1;j<=z+1;j++) {
            auto it=cells.find({i,j});
            if(it==cells.end()) continue;
            for(auto& sample:it->second) {
                Point d=p-sample.centre;
                float dist=dot(d,d);
                if(dist<.01f || dist>120*120 || sample.use!=use) continue;
                auto& a=sample.data;
                if(!a.wall.empty()) ++walls[a.wall];
                if(!a.roof.empty()) ++roofs[a.roof];
                if(!a.shape.empty()) ++shapes[a.shape];
                if(a.levels) floors.push_back(a.levels);
            }
        }
        auto majority=[](const map<string,int>& votes) {
            int total=0,best=0;
            string value;
            for(auto& [key,n]:votes) {
                total+=n;
                if(n>best) { value=key; best=n; }
            }
            return best>=2 && best*2>total?value:string{};
        };
        float typical=0;
        if(floors.size()>=3) {
            auto mid=floors.begin()+floors.size()/2;
            nth_element(floors.begin(),mid,floors.end());
            typical=clamp(*mid,1.f,30.f);
        }
        return {majority(walls),majority(roofs),majority(shapes),typical};
    }
};

// The survey points are in decimetres relative to the cathedral, sorted
// north to south. Match in footprint space, independent of streaming origin.
struct LagunaProfile {
    bool inside=false,traditional=false,palace=false,church=false,parcel=false;
    int levels=0;
    RGB tint=0;
};
struct Part { int x,z,area,floors,year; };
struct Parcel { int x,z,area,floors,start,end; };
struct Survey {
    vector<Part> parts;
    vector<Parcel> parcels;
    vector<int> outlines;
    Survey() {
        static_assert(sizeof(Part)==20 && sizeof(Parcel)==24 && sizeof(int)==4);
        ifstream file(filesystem::path(GetApplicationDirectory())/"tenerife.bin",ios::binary);
        char magic[4];
        unsigned counts[3];
        if(!file.read(magic,4) || string(magic,4)!="TNF1" ||
           !file.read(reinterpret_cast<char*>(counts),sizeof counts) ||
           counts[0]>500000 || counts[1]>250000 || counts[2]>8000000)
            throw runtime_error("Missing or invalid tenerife.bin building survey");
        auto read=[&](auto& rows,unsigned count) {
            rows.resize(count);
            if(!file.read(reinterpret_cast<char*>(rows.data()),count*sizeof(rows.front())))
                throw runtime_error("Truncated Tenerife building survey");
        };
        read(parts,counts[0]);
        read(parcels,counts[1]);
        read(outlines,counts[2]);
        for(auto& p:parcels) {
            if(p.start<0 || p.start>=p.end || size_t(p.end)>outlines.size())
                throw runtime_error("Invalid Tenerife building outline");
            for(int i=p.start;i<p.end;) {
                int n=outlines[i++];
                if(n<3 || n>(p.end-i)/2) throw runtime_error("Invalid Tenerife ring");
                i+=2*n;
            }
        }
    }
};
const Survey& survey() {
    static const Survey data;
    return data;
}
LagunaProfile lagunaProfile(const Building& b,Node n,Point origin,float eastScale) {
    const auto& parts=survey().parts;
    auto mid=(b.lo+b.hi)*.5f-origin;

    LagunaProfile result;

    auto it=lower_bound(begin(parts),end(parts),10*(b.lo.z-origin.z),
                        [](const Part& p,float z){return p.z<z;});
    // An outline can contain a front house, patios and lower rear annexes.
    // Choose the floor count covering the largest total area, not the tallest shed.
    int weights[81]{},best=0,year=0,largest=0;
    for(;it!=end(parts) && it->z<=10*(b.hi.z-origin.z);++it) {
        Point p=origin+Point{it->x*.1f*eastScale,it->z*.1f};
        if(!b.contains(p)) continue;
        int floors=clamp(it->floors,1,80);
        weights[floors]+=it->area;
        if(weights[floors]>best) { best=weights[floors]; result.levels=floors; }
        if(it->area>largest) { year=it->year; largest=it->area; }
    }
    if(!best && (abs(mid.x)>500*eastScale || abs(mid.z)>500)) return {};
    result.inside=true;
    result.church=b.kind=="church" || b.kind=="chapel" || b.id==85788469 || b.id==1310853200;
    result.traditional=result.church || b.kind=="convent" || !tag(n,"heritage").empty() ||
                       (year && year<1950) || (!year && abs(mid.z)<225 && abs(mid.x)<425);
    switch(b.id) {
        case -2641752: case -2643750: // Nava and Salazar
            result.palace=true; result.levels=2; result.tint=0x75675e; break;
        case -2641754: result.tint=0xd78d58; result.levels=2; break; // Lercaro
        case -1639388: result.tint=0xd5a040; break; // Casa de los Capitanes
        case -17995782: result.tint=0xe9dfc8; break; // Montañés
        case 607484353: result.tint=0xf2e4c9; result.levels=3; break; // Teatro Leal
        case 121364749: result.tint=0xb3a28a; result.levels=1; break; // San Agustín ruins
        case 607484362: result.tint=0xdfaf6e; break; // Ossuna
        case -1639623: result.tint=0xf4eddc; break; // Santa Clara
    }
    if(result.tint) result.traditional=true;
    return result;
}

// Preserve facade ranges so a matched street photograph can replace the trim.
void lagunaFront(Building& b,const LagunaProfile& profile,Point a,Point v,float length,Point normal) {
    Point axis=(v-a)*(1/length);
    float top=b.height-b.rise;
    auto panel=[&](vector<Face>& mesh,float x,float width,float y,float high,float depth,
                   RGB tint,Finish material=Finish::Plain) {
        Point p=a+axis*(x-width/2)+normal*depth,q=p+axis*width;
        mesh.push_back({{p,y},{p,high},{q,high},tint,material});
        mesh.push_back({{p,y},{q,high},{q,y},tint,material});
    };
    unsigned seed=unsigned(b.id)*2654435761u;
    constexpr RGB timber[]={0x4b382c,0x415e57,0x58332a,0x304852,0x4e483a};
    RGB wood=timber[seed%5],stone=profile.palace?0xa5937f:0x716456;
    bool formal=profile.palace || b.id==607484353;
    if(b.id==607484353) stone=0xfbf4dc;
    float h=top/b.floors;
    panel(b.details,length/2,length,0,.46f,.026f,stone,Finish::Stone);
    panel(b.details,length/2,length,top-.21f,top,.09f,wood);
    for(float x:{.21f,length-.21f})
        panel(b.details,x,.4f,0,top,.055f,stone,Finish::Stone);
    int bays=clamp(int(length/(formal?3.5f:3.1f)+.35f),1,48);
    float span=length/bays;
    for(int j=0;j<b.floors;j++) {
        float base=h*j;
        if(j) panel(b.trim,length/2,length,base-.12f,base+.04f,.08f,stone);
        for(int i=0;i<bays;i++) {
            float x=span*(i+.5f);
            bool central=i==bays/2;
            bool door=!j && central && b.entrances.empty() && length>4;
            float w=min(span*.58f,door?2.02f:1.32f);
            float low=base+(door?0:.19f*h),high=base+.82f*h;
            panel(b.details,x,w+.3f,low-.08f,high+.17f,.072f,formal?stone:wood,Finish::Timber);
            panel(b.details,x,w,low,high,.096f,door?0x663b24:0x35434a,door?Finish::Timber:Finish::Glass);
            panel(b.trim,x,.075f,low,high,.119f,wood);
            panel(b.trim,x,w,high-h*.16f,high-h*.16f+.075f,.12f,wood);
            if(!door) panel(b.trim,x,w,low,low+h*.15f,.13f,wood,Finish::Timber);
            if(formal || door) {
                for(float side:{-1.f,1.f})
                    panel(b.trim,x+side*(w*.5f+.19f),.25f,low,high+.25f,.16f,stone,Finish::Stone);
                panel(b.details,x,w+.85f,high+.15f,high+.32f,.19f,stone);
                if(j && formal) {
                    Point m=a+axis*x+normal*.19f,e=axis*(w*.5f+.42f);
                    b.details.push_back({{m-e,high+.32f},{m,high+.61f},{m+e,high+.32f},stone});
                }
            }
            if(j==1 && central && length>6 && (formal || seed%4==0)) {
                Point m=a+axis*x,e=axis*(w*.5f+.44f),d=normal*.63f;
                b.details.push_back({{m-e,base},{m-e+d,base},{m+e+d,base},wood});
                b.details.push_back({{m-e,base},{m+e+d,base},{m+e,base},wood});
                panel(b.details,x,w+.88f,base-.16f,base,.63f,wood);
                panel(b.details,x,w+.88f,base,base+.87f,.63f,wood,Finish::Railing);
                panel(b.details,x,w+.88f,base+.87f,base+.96f,.64f,wood);
            }
        }
    }
}

void generate(Building& b,Node n,Style style,const Point* plaza=nullptr,LagunaProfile district={}) {
    float top=b.height-b.rise;
    auto planes=slopes(b,n);
    // Small separation for coincident roofs of adjacent features.
    float offset=float(uint64_t(b.id)%13)*.001f;
    bool church=b.kind=="cathedral" || b.kind=="church" || b.kind=="chapel";
    bool belfry=tag(n,"tower:type")=="bell_tower";
    bool paris=style==Style::Paris, london=style==Style::London;
    bool sash=london || style==Style::Scottish || style==Style::Granite;
    bool bay=style==Style::Bay && b.facade!=Finish::Glass;
    bool balcony=style==Style::Canary || style==Style::Tokyo;
    bool curtain=b.facade==Finish::Glass;
    RGB frame=bay?0xf5f1e6:sash?0xe5ded0:paris?0x675f55:0x424a50;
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
            Facade range{u,v,0,b.shell.size(),b.details.size(),b.trim.size(),0,0,0};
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
            if(plaza && &ring==&b.ring && plazaFacade(b,*plaza,u,v)) {
                u=v;
                continue;
            }
            auto panel=[&](vector<Face>& mesh,float centre,float width,float bottom,float high,float lift,RGB tint,Finish finish=Finish::Plain) {
                Point p=u+d*centre+normal*lift;
                Point a=p-d*(width*.5f/length),c=p+d*(width*.5f/length);
                mesh.push_back({{a,bottom},{a,high},{c,high},tint,finish});
                mesh.push_back({{a,bottom},{c,high},{c,bottom},tint,finish});
            };
            if(district.traditional && !district.church && length>2.35f && top>2.8f &&
               b.base==0 && b.kind!="roof" && b.floors<=4 && top/b.floors>2.7f) {
                lagunaFront(b,district,u,v,length,normal);
            } else if(length>1.8f && top-b.base>1.8f && b.kind!="roof") {
                float spacing=church?4.5f:curtain?1.65f:bay?3.7f:sash?2.56f:balcony?3.6f:3.05f;
                int bays=clamp(int(length/spacing+.4f),1,70);
                float storey=(top-b.base)/b.floors;
                float pane=curtain?.89f*length/bays:min(church?2.65f:sash?1.13f:balcony?2.16f:1.42f,
                                                       (balcony?.68f:.48f)*length/bays);
                // Project a shallow boxed bay with closed cheeks and a shaded cap.
                auto ledge=[&](float centre,float width,float low,float high,float depth,RGB tint) {
                    Point mid=u+d*centre, edge=d*(width*.5f/length);
                    Point a=mid-edge,c=mid+edge,front=normal*depth;
                    auto quad=[&](Vertex p,Vertex q,Vertex r,Vertex s,RGB color) {
                        b.trim.push_back({p,q,r,color});
                        b.trim.push_back({p,r,s,color});
                    };
                    panel(b.trim,centre,width,low,high,depth,tint);
                    quad({a,low},{a,high},{a+front,high},{a+front,low},tint);
                    quad({c+front,low},{c+front,high},{c,high},{c,low},tint);
                    quad({a+front,high},{a,high},{c,high},{c+front,high},shade(tint,.91f));
                    quad({a,low},{a+front,low},{c+front,low},{c,low},shade(tint,.63f));
                };
                if((bay || london || balcony) && !b.rise)
                    ledge(.5f,length,top-.24f,top+.10f,.16f,shade(wall,1.12f));
                panel(b.details,.5f,length,top-.19f,top,.035f,shade(wall,.71f));
                for(int floor=0;floor<b.floors;floor++) {
                    float y=b.base+floor*storey;
                    if(floor && !curtain) panel(b.trim,.5f,length,y-.12f,y+.015f,.045f,shade(wall,1.12f));
                    if(floor && storey>2.35f && length>4 && !curtain &&
                       ((paris && (floor==1 || floor==b.floors-2)) || balcony)) {
                        float depth=paris?.39f:.68f;
                        ledge(.5f,length-.2f,y-.16f,y+.025f,depth,shade(wall,1.12f));
                        panel(b.trim,.5f,length-.22f,y+.025f,y+.92f,depth-.04f,0x35373a,Finish::Railing);
                        panel(b.trim,.5f,length-.20f,y+.92f,y+1.f,depth-.04f,0x383637);
                    }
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
                        float sill=curtain?.06f:paris || balcony?.12f:sash?.19f:.24f;
                        float low=door?0:y+storey*sill,high=y+storey*(curtain?.94f:sash?.85f:.81f);
                        RGB glass=door?0x513e35:((i+floor*7+b.id)%5==0?0x7e9da5:0x3a5364);
                        panel(b.details,centre,pane,low,high,.05f,glass,door?Finish::Timber:Finish::Glass);
                        if(door || curtain) continue;
                        if(bay && floor && storey>2.25f && length/bays>2.5f && (i+b.id)%2==0) {
                            float width=min(2.65f,.81f*length/bays);
                            ledge(centre,width,y,high+.18f,.47f,shade(wall,1.06f));
                            panel(b.trim,centre,width-.19f,low,high,.49f,glass,Finish::Glass);
                            for(int s:{-1,1}) panel(b.trim,centre+s*.18f*width/length,.085f,low,high,.515f,frame);
                            panel(b.trim,centre,width,high-.025f,high+.105f,.53f,frame);
                            panel(b.trim,centre,width,low-.11f,low,.53f,frame);
                        } else if(sash || paris || balcony) {
                            panel(b.trim,centre,pane+.19f,low-.115f,low,.11f,shade(wall,1.17f));
                            if(sash) panel(b.trim,centre,pane+.26f,high,high+.16f,.09f,
                                           london?0xdac49f:shade(wall,1.14f));
                            float bar=low+(high-low)*(sash?.51f:.72f);
                            panel(b.trim,centre,pane,bar-.035f,bar+.035f,.082f,frame);
                            if(!sash || london) panel(b.trim,centre,.055f,low,high,.085f,frame);
                        } else {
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
            if(&ring==&b.ring && b.id && length>=2 && top-b.base>=2 && b.kind!="roof") {
                static atomic<uint64_t> nextKey{1};
                range.key=nextKey.fetch_add(1,memory_order_relaxed);
                range.shellEnd=b.shell.size();
                range.detailsEnd=b.details.size();
                range.trimEnd=b.trim.size();
                b.facades.push_back(range);
            }
            u=v;
        }
    };
    walls(b.ring);
    for(auto& hole:b.holes) walls(hole);
}

void design(Building& b,Node n,Style style,const Evidence& nearby={},Node parent={},const Point* plaza=nullptr,
            LagunaProfile district={}) {
    bool paris=style==Style::Paris;
    bool london=style==Style::London;
    bool stone=style==Style::Scottish || style==Style::Granite;
    bool bay=style==Style::Bay;
    bool japan=style==Style::Tokyo;
    bool island=style==Style::Canary;
    auto get=[&](const char* key){return tag(n,key);};
    auto number=[&](const char* key){return metres(get(key));};
    unsigned seed=unsigned(b.id)*2654435761u;
    bool small=useGroup(b)=="house";
    bool shed=b.kind=="garage" || b.kind=="shed" || b.kind=="garages";
    bool historic=b.kind=="church" || b.kind=="cathedral" || get("building:architecture")=="gothic";
    bool commercial=b.kind=="office" || b.kind=="commercial" || b.kind=="industrial";
    float levels=number("building:levels");
    if(district.parcel) levels=district.levels;
    if(!levels && !b.part && district.inside && !shed)
        levels=district.church?1:district.levels?district.levels:district.traditional?2:0;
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
    float pitch=number("roof:angle");
    if(b.shape.empty() && pitch && pitch<89) b.shape="gabled";
    if(b.shape.empty() && district.traditional && !b.part && !shed && levels<=4 && !b.rise)
        b.shape=district.church?"gabled":district.palace || b.id==607484353?"flat":"hipped";
    if(b.shape.empty() && !historic && !b.rise) b.shape=nearby.shape;
    if(b.shape.empty()) {
        if(b.part || commercial || shed || levels>=10) b.shape=b.rise?"hipped":"flat";
        else if(paris && !historic) b.shape="mansard";
        else if(!historic && !b.rise && (island || (bay && (!small || seed%4)) || (japan && !small))) b.shape="flat";
        else if(stone || small || historic) b.shape="gabled";
        else b.shape=b.rise || (!levels && !b.mappedHeight && seed%3)?"hipped":"flat";
    }
    float span=min(b.hi.x-b.lo.x,b.hi.z-b.lo.z);
    if(b.shape=="flat") b.rise=0;
    else if(!b.rise) {
        b.rise=pitch && pitch<89 ? .5f*span*tanf(pitch*.01745329252f) : clamp(span*.22f,.6f,4.f);
    }
    if(!b.height) {
        float typical=shed?1.f:small?2.f:paris?5.f:stone || london?4.f:3.f;
        if(nearby.levels && !historic && !shed) typical=nearby.levels;
        float storey=district.church?(span>12?10.f:6.4f):district.palace?5.2f:
                     district.traditional?3.94f:historic?5.f:3.f;
        b.height=(levels?levels:typical+minLevel)*storey+b.rise;
    }
    b.height=clamp(b.height,.2f,350.f);
    b.base=min(b.base,b.height-.15f);
    b.rise=min(b.rise,b.height-b.base);
    float wallHeight=b.height-b.rise-b.base;
    b.floors=clamp(int(levels?levels-minLevel:roundf(wallHeight/(historic?13.f:3.f))),1,80);
    RGB masonry[]={0xe3c4a3,0xe8dac1,0xd3af92,0xf2dcbc,0xd6c6b4};
    RGB slate[]={0x697986,0x8797a4,0x56677b,0x768696};
    auto colour=[](Node node){return firstTag(node,{"building:colour","building:color",
        "building:facade:colour","building:facade:color","facade:colour"});};
    string wallColor=colour(n);
    auto own=mapped(n);
    if(parent) {
        auto outer=mapped(parent);
        if(own.wall.empty()) own.wall=outer.wall;
        if(wallColor.empty() && own.wall==outer.wall) wallColor=colour(parent);
    }
    string material=own.wall.empty()?nearby.wall:own.wall;
    string covering=own.roof.empty()?nearby.roof:own.roof;
    bool flat=b.shape=="flat";
    bool modern=b.floors>=10 || b.kind=="office";
    RGB plaster[]={0xc4d4c2,0xedd6b2,0xb1c9d2,0xf2ead9,0xd7b6aa,0xa9bcb6};
    RGB brick[]={0x98604e,0xaa755e,0xc2a47a,0x8c5849,0xc3ac83};
    RGB wall=historic?0xe7d9bc:commercial?0xb9c6c8:masonry[seed%5];
    RGB roof=slate[(seed>>8)%4];
    Finish facade=historic?Finish::Stone:small?Finish::Brick:commercial?Finish::Concrete:Finish::Plaster;
    Finish cap=flat?Finish::Concrete:Finish::Slate;
    if(historic) {
        if(paris) { cap=Finish::Metal; roof=0x737d89; }
    } else if(modern) {
        facade=Finish::Concrete; wall=0xc1c6c8;
    } else if(paris || stone) {
        facade=Finish::Stone;
        wall=paris?0xeadcc3:style==Style::Granite?0xb4b5b2:0xb49c7e;
        if(paris && !flat) { cap=Finish::Metal; roof=0x89949e; }
        if(stone) roof=0x49515d;
    } else if(london) {
        facade=Finish::Brick; wall=brick[seed%5]; roof=flat?0x847f76:0x504f55;
    } else if(bay) {
        facade=seed%3?Finish::Siding:Finish::Plaster;
        wall=plaster[seed%6]; roof=flat?0x99948a:0x696562;
    } else if(island) {
        facade=Finish::Plaster; wall=seed%3?0xf4ecda:plaster[seed%6];
        roof=flat?0xd2b39b:0xb76143;
        if(!flat) cap=Finish::Tile;
    } else if(japan) {
        facade=small?Finish::Plaster:Finish::Ceramic;
        wall=seed%2?0xdcd5c8:0xb9b6b0;
        roof=flat?0xb6b7b6:0x485661;
        if(!flat) cap=Finish::Tile;
    } else if(small && !flat && seed%2) { cap=Finish::Tile; roof=0xa8543c; }
    if(flat && style!=Style::Generic && !historic) cap=Finish::Membrane;
    float weather=.93f+.014f*((seed>>12)%10);
    b.allowPhotoStyle=!historic && !shed && !b.part && get("tower:type").empty() &&
        get("building:architecture").empty() && get("building:style").empty() &&
        get("roof:orientation").empty() && get("roof:direction").empty() &&
        (small || b.kind=="yes" || b.kind=="residential" || b.kind=="apartments" ||
         b.kind=="office" || b.kind=="commercial");
    b.mappedWall=!wallColor.empty() || !own.wall.empty();
    b.wall=pigment(wallColor,material,style==Style::Generic?wall:shade(wall,weather));
    b.roof=pigment(firstTag(n,{"roof:colour","roof:color"}),covering,style==Style::Generic?roof:shade(roof,weather));
    static const map<string,Finish> finishes{
        {"limestone",Finish::Stone},{"sandstone",Finish::Stone},{"stone",Finish::Stone},
        {"brick",Finish::Brick},{"bricks",Finish::Brick},{"plaster",Finish::Plaster},
        {"stucco",Finish::Plaster},{"wood",Finish::Timber},{"timber",Finish::Timber},
        {"glass",Finish::Glass},{"concrete",Finish::Concrete},{"slate",Finish::Slate},
        {"tile",Finish::Tile},{"tiles",Finish::Tile},{"roof_tiles",Finish::Tile},
        {"copper",Finish::Metal},{"zinc",Finish::Metal},{"metal",Finish::Metal},
        {"granite",Finish::Stone},{"wooden",Finish::Timber},{"weatherboard",Finish::Siding},
        {"ceramic",Finish::Ceramic},{"render",Finish::Plaster},{"steel",Finish::Metal},{"asphalt",Finish::Concrete},{"tar_paper",Finish::Concrete}};
    b.facade=finishes.count(material)?finishes.at(material):facade;
    b.covering=finishes.count(covering)?finishes.at(covering):cap;
    if(district.traditional && !b.part && !shed) {
        b.allowPhotoStyle=false;
        if(!b.mappedWall) {
            constexpr RGB paints[]={0xf6eedb,0xe4b664,0xf2e6d3,0xb6d1c5,0xdc9575,0xe7ce99,0xf8f3e9,0xb4cad3};
            b.wall=district.tint?district.tint:district.church?0xf8f2e2:paints[(seed>>12)%8];
            b.facade=district.palace?Finish::Stone:Finish::Plaster;
        }
        if(!flat && own.roof.empty() && firstTag(n,{"roof:colour","roof:color"}).empty()) {
            b.covering=Finish::Tile;
            b.roof=shade(0xba683e,weather);
        }
    }
    generate(b,n,historic || shed || modern || b.part?Style::Generic:style,plaza,district);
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
// Some OSM residential outlines represent an entire street block. Resolve
// these into independently roofed, collidable houses, including open patios.
constexpr long long parcelBase=1000000000000LL;
Building parcelBuilding(const Parcel* it,Point origin,float scale) {
    const auto& outlines=survey().outlines;
    auto local=[&](int x,int z){ return origin+Point{x*.1f*scale,z*.1f}; };
    int index=it->start;
    auto ring=[&] {
        Path path;
        int size=outlines[index++];
        for(int i=0;i<size;i++,index+=2) path.push_back(local(outlines[index],outlines[index+1]));
        return path;
    };
    auto exterior=ring();
    vector<Area> areas;
    addArea(areas,move(exterior));
    if(areas.empty()) return {};
    Building house;
    static_cast<Area&>(house)=move(areas.front());
    house.id=parcelBase+(it-survey().parcels.data());
    while(index<it->end) {
        vector<Area> inner;
        addArea(inner,ring());
        if(!inner.empty()) house.holes.emplace_back(inner.front().ring.rbegin(),inner.front().ring.rend());
    }
    if(!house.holes.empty()) courtyards(house);
    return house;
}

// Add survey-only footprints where the street map leaves a gap. Keep mapped
// structures, water and road corridors clear even if the two surveys disagree.
void fillGaps(World& w,vector<Node>& sources,Point origin,float scale) {
    const auto& parcels=survey().parcels;
    auto it=lower_bound(parcels.begin(),parcels.end(),10*(-limit-origin.z),
                        [](const Parcel& p,float z){return p.z<z;});
    size_t mapped=w.blocks.size();
    for(;it!=parcels.end() && it->z<10*(limit-origin.z);++it) {
        Point p=origin+Point{it->x*.1f*scale,it->z*.1f};
        if(p.x< -limit || p.x>=limit || !w.openGround(p)) continue;
        auto house=parcelBuilding(&*it,origin,scale);
        if(house.ring.empty()) continue;
        auto overlaps=[&](const Area& area) {
            if(house.lo.x>area.hi.x || house.hi.x<area.lo.x ||
               house.lo.z>area.hi.z || house.hi.z<area.lo.z) return false;
            Point last=house.ring.back();
            for(Point q:house.ring) {
                if(area.intersects(last,q)) return true;
                last=q;
            }
            return house.contains(area.ring.front());
        };
        if(any_of(w.blocks.begin(),w.blocks.begin()+mapped,overlaps) ||
           any_of(w.water.begin(),w.water.end(),overlaps)) continue;
        auto blocked=[&](const Road& road) {
            for(size_t i=1;i<road.path.size();i++) {
                Point a=road.path[i-1],c=road.path[i],d=c-a;
                float r=road.width*.5f;
                if(max(a.x,c.x)+r<house.lo.x || min(a.x,c.x)-r>house.hi.x ||
                   max(a.z,c.z)+r<house.lo.z || min(a.z,c.z)-r>house.hi.z) continue;
                if(house.intersects(a,c)) return true;
                for(Point q:house.ring) {
                    float t=clamp(dot(q-a,d)/max(.001f,dot(d,d)),0.f,1.f);
                    if(len(q-a-d*t)<r) return true;
                }
            }
            return false;
        };
        if(any_of(w.roads.begin(),w.roads.end(),blocked)) continue;
        house.kind="yes";
        w.blocks.push_back(move(house));
        sources.emplace_back();
    }
}

vector<Building> subdivide(const Building& block,Node n,Point origin,float scale) {
    const auto& parcels=survey().parcels;
    if(block.part ||
       (block.kind!="residential" && block.kind!="apartments" && block.kind!="house" && block.kind!="yes") ||
       !tag(n,"name").empty() || !tag(n,"height").empty() || !tag(n,"building:height").empty() ||
       !tag(n,"roof:shape").empty() || !tag(n,"historic").empty()) return {};
    float area=0;
    for(auto& t:block.triangles) {
        auto a=t[1]-t[0],c=t[2]-t[0];
        area+=abs(a.x*c.z-a.z*c.x)*.5f;
    }
    if(area<350) return {};
    auto local=[&](int x,int z){ return origin+Point{x*.1f*scale,z*.1f}; };
    auto inside=[&](Point p) {
        return block.contains(p) || block.intersects(p-Point{1,0},p+Point{1,0}) ||
               block.intersects(p-Point{0,1},p+Point{0,1});
    };
    vector<Building> houses;
    int covered=0;
    auto it=lower_bound(begin(parcels),end(parcels),10*(block.lo.z-origin.z),
                        [](const Parcel& p,float z){return p.z<z;});
    for(;it!=end(parcels) && it->z<=10*(block.hi.z-origin.z);++it) {
        if(!block.contains(local(it->x,it->z))) continue;
        Building house=parcelBuilding(&*it,origin,scale);
        if(house.ring.empty() || !all_of(house.ring.begin(),house.ring.end(),inside)) continue;
        house.kind=block.kind;
        for(auto p:block.entrances) for(auto v:house.ring)
            if(len(p-v)<.55f) { house.entrances.push_back(v); break; }
        covered+=it->area;
        houses.push_back(move(house));
    }
    // Large blocks include private gardens and courtyards, so a lower
    // built-up fraction is expected when many separate addresses match.
    float minimum=houses.size()>=6?.57f:.78f;
    if(houses.size()<2 || covered<minimum*area || covered>1.09f*area) return {};
    return houses;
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

bool adaptBuilding(Building& b,Front front) {
    if(!b.allowPhotoStyle || b.mappedWall || b.ring.size()<3 || front==Front::Unknown) return false;
    bool office=b.kind=="office" || b.kind=="commercial" || b.floors>=9;
    if(office && front!=Front::Glass) return false;
    Style style=Style::Generic;
    switch(front) {
        case Front::Brick: style=Style::London; b.facade=Finish::Brick; b.wall=0xad7059; break;
        case Front::Stone: style=Style::Scottish; b.facade=Finish::Stone; b.wall=0xc2b49e; break;
        case Front::Ornate: style=Style::Paris; b.facade=Finish::Stone; b.wall=0xe5d8bc; break;
        case Front::Bay:
            if(b.floors>5) return false;
            style=Style::Bay; b.facade=Finish::Siding; break;
        case Front::Balcony:
            if(b.floors<2) return false;
            style=Style::Canary; b.facade=Finish::Plaster; break;
        case Front::Glass:
            if(!office && (b.kind!="yes" || b.floors<4)) return false;
            b.facade=Finish::Glass; b.wall=0x718997; break;
        case Front::Gable:
            if(b.floors>3 || b.mappedShape || !b.rise || b.shape=="gabled") return false;
            b.shape="gabled"; break;
        default: return false;
    }
    b.shell.clear(); b.details.clear(); b.trim.clear(); b.facades.clear();
    generate(b,{},style);
    anchorBuilding(b);
    return true;
}

void importBuildings(World& w,Node osm,double lat,double lon) {
    Neighbourhood area;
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
    Point origin{float((-16.316197-lon)*111320*w.scale),float((lat-28.488871)*111320)};
    float eastScale=float(w.scale/cos(28.488871*.017453292519943295));
    // Broad phase only. A survey sample inside the actual outline determines coverage.
    bool tenerife=nearTenerifeSurvey(lat,lon);
    if(tenerife) {
        size_t original=w.blocks.size();
        for(size_t i=0;i<original;i++) {
            auto houses=subdivide(w.blocks[i],sources[i],origin,eastScale);
            if(houses.empty()) continue;
            w.blocks[i]=move(houses.front());
            for(size_t j=1;j<houses.size();j++) {
                sources.push_back(sources[i]);
                w.blocks.push_back(move(houses[j]));
            }
        }
    }
    if(tenerife) fillGaps(w,sources,origin,eastScale);
    for(auto& b:w.blocks) if(b.id==78229891 && !b.part) {
        // West portico centre, independent of the current streaming tile's origin.
        w.plazaOrigin=Point{float((-16.316197-lon)*111320*w.scale)-31.72f,
                            float((lat-28.488871)*111320)-15.29f};
        break;
    }
    for(size_t i=0;i<w.blocks.size();i++) area.add(w.blocks[i],sources[i]);
    // An untyped part often belongs to a named landmark. Inherit its use
    // before choosing a facade, while retaining the part's own dimensions.
    for(size_t i=0;i<w.blocks.size();i++) {
        auto& b=w.blocks[i];
        Node outline;
        if(b.part && !b.triangles.empty()) {
            auto& t=b.triangles.front();
            Point sample=(t[0]+t[1]+t[2])*(1.f/3);
            for(size_t j=0;j<w.blocks.size();j++) {
                auto& parent=w.blocks[j];
                if(parent.part || !parent.contains(sample)) continue;
                outline=sources[j];
                if(b.kind=="yes" && parent.kind!="yes") b.kind=parent.kind;
                break;
            }
        }
        Point p=(b.lo+b.hi)*.5f;
        auto style=localStyle(lat-p.z/111320.,lon+p.x/(111320.*w.scale));
        if(!b.part && (b.id==78229891 || tag(sources[i],"wikidata")=="Q34562") &&
           buildLagunaCathedral(b)) continue;
        if(!b.part && (b.id==119181568 || tag(sources[i],"wikidata")=="Q1024943") &&
           buildConcepcion(b)) {
            w.concepcionOrigin=*min_element(b.ring.begin(),b.ring.end(),[](Point a,Point c){return a.x<c.x;});
            continue;
        }
        if(tenerife && buildPlazaMonument(b)) continue;
        if(b.id==-3347954 && buildCabildo(b)) continue;
        LagunaProfile district;
        if(tenerife && !b.part) {
            const auto& parcels=survey().parcels;
            district=lagunaProfile(b,sources[i],origin,eastScale);
            if(district.inside) ++w.surveyedBuildings;
            if(b.id>=parcelBase && b.id<parcelBase+int64_t(size(parcels))) {
                district.parcel=true;
                district.levels=parcels[b.id-parcelBase].floors;
            }
        }
        design(b,sources[i],style,area.estimate(b),outline,w.plazaOrigin?&*w.plazaOrigin:nullptr,district);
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
    design(b,{},Style::Generic);
    b.mappedHeight=false;
    w.blocks.push_back(move(b));
}

void testArchitecture() {
    auto require=[](bool ok,const char* reason){ if(!ok) throw runtime_error(reason); };
    require(abs(metres("30' 6\"")-9.2964f)<.001f && metres("12 m")==12 &&
            metres("invalid")==0,"Architecture units regression");
    // Survey-only imports outside the old historic district, in both towns.
    for(auto [lat,lon]:{pair{28.481,-16.32},pair{28.465,-16.26}}) {
        World town;
        town.scale=cos(lat*.017453292519943295);
        importBuildings(town,{},lat,lon);
        require(town.surveyedBuildings>10,"Missing Tenerife neighbourhood");
        for(auto& b:town.blocks)
            require(!b.shell.empty() && b.height>0 && b.floors>0,"Invalid survey mesh");
    }
    Building landmark;
    Point across{-.344f,.939f},inward{.939f,.344f};
    landmark.ring={across*(-20),across*20,across*20+inward*74,across*(-20)+inward*74};
    require(buildLagunaCathedral(landmark),"Cathedral footprint alignment");
    for(Point origin:Path{{-447.7f,-174.1f},{52.3f,-174.1f}}) {
        Building church;
        Point x{.9063f,.4226f},z{x.z,-x.x};
        church.ring={origin,origin+x*83.6f,origin+x*83.6f+z*25,origin+x*23+z*38.5f};
        require(buildConcepcion(church),"Concepcion footprint alignment");
        int crown=0;
        for(auto& face:church.shell) for(auto v:{face.a,face.b,face.c}) {
            require(isfinite(v.y+v.p.x+v.p.z) && v.y<=church.height+.01f,"Concepcion bounds");
            if(v.y>24.8f) {
                require(len(v.p-(origin+x*23+z*34.8f))<3.7f,"Displaced octagonal belfry");
                ++crown;
            }
        }
        require(crown>150,"Missing upper arcade");
    }
    bool north=false,south=false,lantern=false;
    for(auto& face:landmark.shell) for(auto v:{face.a,face.b,face.c}) {
        require(isfinite(v.y+v.p.x+v.p.z) && v.y<=landmark.height+.001f,"Cathedral bounds");
        if(v.y>31 && dot(v.p,inward)<7) {
            north|=dot(v.p,across)<-15;
            south|=dot(v.p,across)>15;
        }
        if(v.y>38 && dot(v.p,inward)>40) lantern=true;
    }
    require(north && south && lantern,"Cathedral towers and dome");
    // Identical footprints should use different local defaults, while a
    // change of section origin must leave the same building style intact.
    pugi::xml_document sample;
    sample.load_string(R"(<osm><way id="25"><nd lat="51.5115" lon="-.128"/>
        <nd lat="51.5115" lon="-.1278"/><nd lat="51.5116" lon="-.1278"/>
        <nd lat="51.5116" lon="-.128"/><nd lat="51.5115" lon="-.128"/>
        <tag k="building" v="apartments"/></way></osm>)");
    World london,shifted;
    london.scale=shifted.scale=.623;
    importBuildings(london,sample.child("osm"),51.5115,-.128);
    importBuildings(shifted,sample.child("osm"),51.5115,-.128+500/(111320.*shifted.scale));
    require(london.blocks.size()==1 && shifted.blocks.size()==1,"Location import");
    auto& row=london.blocks[0];
    require(row.facade==Finish::Brick && row.wall==shifted.blocks[0].wall &&
            row.roof==shifted.blocks[0].roof && row.shape==shifted.blocks[0].shape,"Style across section boundary");
    auto observed=row;
    observed.ground=7; observed.foundation=6;
    require(adaptBuilding(observed,Front::Balcony) && observed.height==row.height &&
            observed.facade==Finish::Plaster && observed.shape==row.shape &&
            any_of(observed.trim.begin(),observed.trim.end(),[](auto& f){return f.finish==Finish::Railing;}) &&
            all_of(observed.shell.begin(),observed.shell.end(),[](auto& f){return f.a.y>=6;}),
            "Balcony reconstruction and terrain anchoring");
    observed.mappedWall=true;
    require(!adaptBuilding(observed,Front::Glass),"Protect mapped facade");
    Building blank;
    static_cast<Area&>(blank)=row;
    blank.height=0;
    blank.kind=row.kind;
    auto tokyo=blank;
    design(tokyo,sample.child("osm").child("way"),localStyle(35.6595,139.7005));
    require(tokyo.facade==Finish::Ceramic && tokyo.shape=="flat" && tokyo.wall!=row.wall,"Local finishes");
    pugi::xml_document tags;
    tags.load_string(R"(<osm><way><tag k="building:material" v="limestone"/>
        <tag k="building:levels" v="5"/><tag k="roof:shape" v="hipped"/>
        <tag k="roof:material" v="tile"/></way>
        <way><tag k="building:facade:material" v="wood"/><tag k="building:color" v="#ac7"/>
        <tag k="height" v="11"/><tag k="roof:shape" v="flat"/><tag k="roof:material" v="metal"/></way></osm>)");
    auto source=tags.child("osm").child("way");
    Neighbourhood area;
    for(float x:{-40.f,20.f,46.f}) {
        auto other=blank;
        other.lo.x+=x; other.hi.x+=x;
        area.add(other,source);
    }
    auto evidence=area.estimate(blank);
    auto inferred=blank;
    design(inferred,sample.child("osm").child("way"),Style::London,evidence);
    require(inferred.facade==Finish::Stone && inferred.covering==Finish::Tile &&
            inferred.shape=="hipped" && inferred.floors==5 && !inferred.mappedShape,"Local evidence");
    auto tagged=blank;
    design(tagged,source.next_sibling("way"),Style::London,evidence);
    require(tagged.facade==Finish::Timber && tagged.wall==0xaacc77 && tagged.height==11 &&
            tagged.shape=="flat" && tagged.covering==Finish::Metal,"Tag precedence");
    blank.kind="garage";
    require(area.estimate(blank).wall.empty(),"Unrelated building influenced estimate");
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
