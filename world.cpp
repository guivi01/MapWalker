#include "facades.h"
#include "architecture.h"
#include <boost/property_tree/json_parser.hpp>
#include <sstream>
#include <curl/curl.h>
#include <pugixml.hpp>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <chrono>
#include <thread>
#include <random>
#include <stdexcept>

using namespace std;
thread_local const atomic<bool>* streamCancel=nullptr;
static float cross(Point a, Point b, Point c) {
    return (b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);
}
void addArea(vector<Area>& list, Path ring, float height) {
    if(ring.size()<3 || ring.size()>1200) return;
    Point lo=ring.front(), hi=lo;
    double sum=0;
    Point prev=ring.back();
    for(auto p:ring) {
        sum+=cross({},prev,p);
        lo={min(lo.x,p.x),min(lo.z,p.z)};
        hi={max(hi.x,p.x),max(hi.z,p.z)};
        prev=p;
    }
    if(abs(sum)<0.1) return;
    if(sum<0) reverse(ring.begin(),ring.end());
    Area area{ring,height,{},lo,hi};
    // Clip convex ears so concave buildings keep their actual footprint.
    while(ring.size()>2) {
        size_t n=ring.size();
        for(size_t i=0;i<n;i++) {
            auto a=ring[(i+n-1)%n], b=ring[i], c=ring[(i+1)%n];
            float turn=cross(a,b,c);
            if(turn<0) continue;
            if(turn>0) {
                bool occupied=false;
                for(size_t j=0;j<n;j++) {
                    if(j==i || j==(i+1)%n || j==(i+n-1)%n) continue;
                    auto p=ring[j];
                    if(cross(a,b,p)>=0 && cross(b,c,p)>=0 && cross(c,a,p)>=0) {
                        occupied=true; break;
                    }
                }
                if(occupied) continue;
                area.triangles.push_back({a,b,c});
            }
            ring.erase(ring.begin()+i);
            break;
        }
        if(n==ring.size()) return;
    }
    list.push_back(move(area));
}

bool Area::contains(Point p) const {
    if(p.x<lo.x || p.x>hi.x || p.z<lo.z || p.z>hi.z) return false;
    for(auto& t:triangles)
        if(cross(t[0],t[1],p)>=0 && cross(t[1],t[2],p)>=0 && cross(t[2],t[0],p)>=0) return true;
    return false;
}
bool Area::intersects(Point start,Point end) const {
    if(max(start.x,end.x)<lo.x || min(start.x,end.x)>hi.x ||
       max(start.z,end.z)<lo.z || min(start.z,end.z)>hi.z) return false;
    // Clip the sight line against each triangle's three interior half-planes.
    for(const auto& t:triangles) {
        float first=0,last=1;
        for(int i=0;i<3;++i) {
            auto a=t[i],b=t[(i+1)%3];
            float s=cross(a,b,start),e=cross(a,b,end);
            if(s<0 && e<0) { last=-1; break; }
            if(s<0) first=max(first,s/(s-e));
            if(e<0) last=min(last,s/(s-e));
        }
        if(first<=last) return true;
    }
    return false;
}
bool World::openGround(Point p) const {
    return abs(p.x)<=limit && abs(p.z)<=limit && unobstructed(p);
}
bool World::unobstructed(Point p) const {
    for(auto& b:blocks) if(b.blocksWalking() && b.contains(p)) return false;
    for(auto& w:water) if(w.contains(p)) return false;
    return true;
}
bool World::walkable(Point p) const {
    if(!openGround(p)) return false;
    for(auto& tree:trees) {
        float clearance=.38f+tree.radius();
        Point d=p-tree.p;
        if(d.x*d.x+d.z*d.z<clearance*clearance) return false;
    }
    return true;
}

void World::place() {
    // Keep the requested centre where clear. Avoid starting inside a block
    // or wedged against a facade when there is an accessible street nearby.
    auto clear=[&](Point p) {
        return walkable(p) && walkable(p+Point{1,0}) && walkable(p-Point{1,0}) &&
               walkable(p+Point{0,1}) && walkable(p-Point{0,1});
    };
    if(clear({})) { spawn={}; return; }
    float nearest=40.f;
    for(auto& road:roads) for(size_t i=1;i<road.path.size();i++) {
        auto a=road.path[i-1],d=road.path[i]-a;
        float t=-(a.x*d.x+a.z*d.z)/max(.00001f,d.x*d.x+d.z*d.z);
        Point p=a+d*clamp(t,0.f,1.f);
        float distance=hypotf(p.x,p.z);
        if(distance<nearest && clear(p)) { nearest=distance; spawn=p; }
    }
    if(nearest<40) return;
    for(int r=0;r<=250;r+=2) for(int i=-r;i<=r;i+=2)
        for(Point p:Path{{float(i),float(r)},{float(i),float(-r)},{float(r),float(i)},{float(-r),float(i)}})
            if(walkable(p)) { spawn=p; return; }
    throw runtime_error("No open ground found. Try a different centre.");
}
static float distanceSquared(Point a,Point b) {
    auto d=a-b;
    return d.x*d.x+d.z*d.z;
}

static bool onRoad(const World& w,Point p) {
    for(auto& road:w.roads) {
        float clearance=road.width*.5f+1.3f;
        for(size_t i=1;i<road.path.size();i++) {
            auto a=road.path[i-1],b=road.path[i],d=b-a;
            if(p.x<min(a.x,b.x)-clearance || p.x>max(a.x,b.x)+clearance ||
               p.z<min(a.z,b.z)-clearance || p.z>max(a.z,b.z)+clearance) continue;
            float t=((p.x-a.x)*d.x+(p.z-a.z)*d.z)/max(.0001f,distanceSquared(a,b));
            if(distanceSquared(p,a+d*clamp(t,0.f,1.f))<clearance*clearance) return true;
        }
    }
    return false;
}

static void plantParks(World& w) {
    // Keep mapped trees. Only fill gaps in sparsely mapped parks.
    const size_t mapped=w.trees.size();
    for(auto& park:w.parks) {
        int count=0;
        for(size_t i=0;i<mapped;i++) if(park.contains(w.trees[i].p)) ++count;
        if(count>=3) continue;
        std::mt19937 rng(unsigned(int(park.lo.x*100)) ^ (unsigned(int(park.lo.z*100))*2654435761u));
        auto random=[&](){return float(rng()>>8)/16777216.f;};
        for(float x=max(-limit,park.lo.x);x<min(limit,park.hi.x);x+=8)
            for(float z=max(-limit,park.lo.z);z<min(limit,park.hi.z);z+=8) {
                if(w.trees.size()>=750) return;
                Point p{x+1+6*random(),z+1+6*random()};
                if(random()<.30f || !park.contains(p) || !w.walkable(p) || onRoad(w,p)) continue;
                if(any_of(w.trees.begin(),w.trees.end(),[&](auto& t){return distanceSquared(t.p,p)<22;})) continue;
                w.trees.push_back({p,5.5f+5.f*random(),unsigned(rng()),random()<.16f});
            }
    }
}

World demo() {
    World w;
    w.source="OFFLINE   /   Garden Quarter";
    for(int i=-5;i<=5;i++) {
        float x=i*50.f;
        w.roads.push_back({{{x,-250},{x,250}},i?6.f:10.f});
        w.roads.push_back({{{-250,x},{250,x}},i?6.f:10.f});
    }
    for(int i=-5;i<5;i++) for(int j=-5;j<5;j++) {
        float x=50.f*i+7,z=50.f*j+7;
        if((i==0 && j==-1) || (i+2*j)%5==2) {
            addArea(w.parks,{{x,z},{x+36,z},{x+36,z+36},{x,z+36}});
            Path bank;
            for(int k=0;k<48;k++) {
                float angle=k*.130899694f;
                float r=1+.115f*sin(3*angle)+.061f*cos(5*angle);
                bank.push_back({x+16+12*r*cos(angle),z+15+9*r*sin(angle)});
            }
            addArea(w.water,move(bank));
            continue;
        }
        for(int k=0;k<4;k++) {
            float a=x+20*(k%2),b=z+20*(k/2);
            demoBuilding(w,{{a,b},{a+16,b},{a+16,b+15},{a,b+15}},5.f+3*((60+i*3+j*5+k*7)%5));
        }
    }
    plantParks(w);
    w.place();
    buildLand(w);
    return w;
}

// OSM coastline ways have water on their right. Slice the section at every
// bend and border crossing so a strip can contain multiple quays or islands.
static void addSea(World& w,pugi::xml_node osm) {
    struct Edge {
        Point a,b;
        float x(float z) const { return a.x+(b.x-a.x)*((z-a.z)/(b.z-a.z)); }
    };
    vector<Edge> edges;
    vector<float> rows{-limit,limit};
    auto split=[&](float z) { if(z>-limit && z<limit) rows.push_back(z); };
    for(auto way:osm.children("way")) {
        if(string(way.find_child_by_attribute("tag","k","natural").attribute("v").value())!="coastline") continue;
        optional<Point> last;
        for(auto nd:way.children("nd")) {
            if(!nd.attribute("lat") || !nd.attribute("lon")) { last.reset(); continue; }
            auto p=projectNode(nd,w.latitude,w.longitude,w.scale);
            if(last) {
                Point a=*last,d=p-a;
                edges.push_back({a,p});
                split(a.z);
                split(p.z);
                if(d.x!=0) for(float side:{-limit,limit}) {
                    float t=(side-a.x)/d.x;
                    if(t>0 && t<1) split(a.z+t*d.z);
                }
            }
            last=p;
        }
    }
    if(edges.empty()) return;
    sort(rows.begin(),rows.end());
    vector<const Edge*> crossings;
    for(size_t i=1;i<rows.size();i++) {
        float top=rows[i-1],bottom=rows[i],mid=(top+bottom)*.5f;
        if(bottom-top<.0001f) continue;
        crossings.clear();
        for(auto& e:edges) if((e.a.z<mid)!=(e.b.z<mid)) crossings.push_back(&e);
        sort(crossings.begin(),crossings.end(),[&](auto a,auto b){return a->x(mid)<b->x(mid);});
        bool sea=false;
        if(!crossings.empty()) sea=crossings[0]->a.z<crossings[0]->b.z;
        else {
            // An east-west shore may leave the entire row on one side.
            float nearest=1e9f;
            for(auto& e:edges) if((e.a.x<0)!=(e.b.x<0)) {
                float z=e.a.z-e.a.x*(e.b.z-e.a.z)/(e.b.x-e.a.x);
                if(abs(z-mid)<nearest) {
                    nearest=abs(z-mid);
                    sea=(mid-z)*(e.b.x-e.a.x)>0;
                }
            }
        }
        float leftTop=-limit,leftBottom=-limit;
        auto span=[&](float rightTop,float rightBottom) {
            if(sea && (rightTop>leftTop || rightBottom>leftBottom)) {
                Path ring{{leftTop,top},{rightTop,top},{rightBottom,bottom},{leftBottom,bottom}};
                if(leftTop==rightTop) ring.erase(ring.begin());
                if(leftBottom==rightBottom) ring.pop_back();
                auto before=w.water.size();
                addArea(w.water,move(ring));
                if(w.water.size()>before) w.water.back().marine=true;
            }
            leftTop=rightTop;
            leftBottom=rightBottom;
        };
        for(auto edge:crossings) {
            span(clamp(edge->x(top),-limit,limit),clamp(edge->x(bottom),-limit,limit));
            sea=edge->b.z<edge->a.z;
        }
        span(limit,limit);
    }
}

struct TemporaryFailure : runtime_error { using runtime_error::runtime_error; };

static World parse(const string& xml,double lat,double lon,double scale=1,bool section=false) {
    pugi::xml_document doc;
    if(!doc.load_buffer(xml.data(),xml.size()) || !doc.child("osm") || doc.child("osm").child("remark"))
        throw TemporaryFailure("Incomplete map response. Try again later.");
    World w;
    w.latitude=lat; w.longitude=lon; w.scale=scale; w.geographic=true;
    for(auto node:doc.child("osm").children("node")) {
        auto value=[&](const char* key) {return node.find_child_by_attribute("tag","k",key).attribute("v");};
        if(string(value("aeroway").value())=="aerodrome")
            w.aerodromes.push_back(projectNode(node,lat,lon,w.scale));
        if(string(value("natural").value())!="tree") continue;
        auto p=projectNode(node,lat,lon,w.scale);
        if(abs(p.x)>limit || abs(p.z)>limit) continue;
        unsigned seed=node.attribute("id").as_uint();
        float h=value("height").as_float();
        string leaf=value("leaf_type").value();
        string species=string(value("genus").value())+" "+value("species").value()+" "+value("taxon").value();
        auto named=[&](const char* name){ return species.find(name)!=string::npos; };
        bool palm=named("Phoenix") || named("Washingtonia") || named("Cocos") ||
                  named("Trachycarpus") || named("Arecaceae") || leaf=="palm";
        bool column=named("Cupressus sempervirens") || named("Populus nigra Italica");
        bool pine=leaf=="needleleaved" || named("Pinus") || named("Abies") || named("Picea");
        auto form=palm?CrownType::Palm:column?CrownType::Column:pine?CrownType::Pine:CrownType::Default;
        w.trees.push_back({p,h>0?clamp(h,2.f,28.f):6.f+seed%6,seed,form==CrownType::Pine,
                           form,!leaf.empty() || species!="  ",h>0});
    }
    for(auto way:doc.child("osm").children("way")) {
        if(way.find_child_by_attribute("tag","k","building") || way.find_child_by_attribute("tag","k","building:part")) continue;
        Path path;
        for(auto nd:way.children("nd")) {
            if(!nd.attribute("lat") || !nd.attribute("lon")) { path.clear(); break; }
            Point p=projectNode(nd,lat,lon,w.scale);
            if(path.empty() || path.back().x!=p.x || path.back().z!=p.z) path.push_back(p);
        }
        if(path.size()<2) continue;
        auto tag=[&](const char* key)->string {
            return way.find_child_by_attribute("tag","k",key).attribute("v").value();
        };
        auto road=tag("highway");
        auto air=tag("aeroway");
        if((air=="runway" || air=="taxiway") && tag("area")!="yes" &&
           tag("surface")!="water" && tag("runway")!="water") {
            bool runway=air=="runway";
            float width=way.find_child_by_attribute("tag","k","width").attribute("v").as_float(runway?30.f:12.f);
            auto surface=tag("surface")=="grass"?Finish::Grass:Finish::Asphalt;
            w.roads.push_back({move(path),clamp(width,6.f,80.f),surface,runway,!runway});
        } else if(!road.empty() && tag("area")!="yes" && tag("tunnel")!="yes") {
            float width=(road=="footway" || road=="path" || road=="steps" || road=="cycleway")?2:
                        (road=="primary" || road=="trunk" || road=="motorway")?10:5;
            auto surface=tag("surface");
            Finish finish=Finish::Plain;
            if(surface=="paving_stones" || surface=="sett" || surface=="cobblestone" || surface=="concrete") finish=Finish::Paving;
            else if(surface=="asphalt") finish=Finish::Asphalt;
            else if(surface=="gravel" || surface=="fine_gravel" || surface=="unpaved") finish=Finish::Gravel;
            // Closed race events can also use named pedestrianised streets in historic centres.
            bool drive=(road=="pedestrian" && !tag("name").empty()) || road=="residential" || road=="unclassified" || road=="living_street" ||
                       road=="service" || road=="tertiary" || road=="secondary" || road=="primary" ||
                       road=="trunk" || road=="motorway" || road=="road" || road=="track" ||
                       (road.size()>5 && road.substr(road.size()-5)=="_link");
            w.roads.push_back({move(path),width,finish,false,false,drive && tag("motor_vehicle")!="no"});
        } else if(path.front().x==path.back().x && path.front().z==path.back().z) {
            path.pop_back();
            if(tag("natural")=="water") addArea(w.water,move(path));
            else if(tag("leisure")=="park" || tag("natural")=="wood" || tag("landuse")=="grass") addArea(w.parks,move(path));
        }
    }
    // Original Santa Cruz caches predate coastline downloads. Use one
    // continuous harbour extract across the preset and its neighbours.
    pugi::xml_document harbour;
    if(lat>28.453 && lat<28.485 && lon>-16.261 && lon< -16.219 &&
       loadHarbourCoast(harbour))
        addSea(w,harbour.child("osm"));
    else addSea(w,doc.child("osm"));
    importBuildings(w,doc.child("osm"),lat,lon);
    if(!section && w.blocks.empty() && w.roads.empty() && w.aerodromes.empty() && w.parks.empty() && w.water.empty())
        throw runtime_error("No supported map features here. Try a town centre.");
    plantParks(w);
    if(w.plazaOrigin || w.concepcionOrigin) plantLagunaPlaza(w);
    if(!section) {
        w.place();
        if(abs(lat-28.467531)<.000001 && abs(lon+16.246993)<.000001) {
            for(Point p:Path{{10,117},{15,113},{7,122},{12,106}}) {
                if(w.walkable(p)) { w.spawn=p; w.santaCruzView=true; break; }
            }
        }
        // The Concepción shortcut uses the western neighbour of the
        // cathedral cache. Start on the open, north side of the nave.
        if(abs(lat-28.488871)<.0000005 && abs(lon+16.321307)<.0000005) {
            for(const auto& b:w.blocks) if(b.id==119181568) {
                for(Point offset:Path{{8,-17},{14,-20},{9,-19},{19,-21},{4,-22}}) {
                    Point p=(b.lo+b.hi)*.5f+offset;
                    if(w.walkable(p)) { w.spawn=p; w.concepcionView=true; break; }
                }
                break;
            }
        }
        // At the cathedral preset start in Plaza de los Remedios, facing the portico.
        if(abs(lat-28.488871)<.00001 && abs(lon+16.316197)<.00001) {
            for(float distance:{9.f,7.f,11.f,5.f}) {
                Point p=Point{-31.72f,-15.29f}-Point{.939f,.344f}*distance;
                if(w.walkable(p)) { w.spawn=p; w.cathedralView=true; break; }
            }
        }
    }
    return w;
}

static size_t receive(char* bytes,size_t size,size_t count,void* ptr) {
    auto& body=*static_cast<string*>(ptr);
    if(body.size()+size*count>16000000) return 0;
    body.append(bytes,size*count);
    return size*count;
}
static string download(string url,const string& query,bool search);

static void checkCancelled() {
    if(streamCancel && streamCancel->load()) throw runtime_error("Cancelled");
}

static void retryPause() {
    for(int i=0;i<10;++i) {
        checkCancelled();
        this_thread::sleep_for(chrono::milliseconds(75));
    }
}

// Readers must never see a half-written response, even if a download is
// interrupted or two workers finish the same district at the same time.
bool cacheMapResponse(const string& file,const string& body) {
    error_code ec;
    filesystem::create_directories(filesystem::path(file).parent_path(),ec);
    if(ec) return false;
    static atomic<unsigned> serial{0};
    string temp=file+"."+to_string(chrono::steady_clock::now().time_since_epoch().count())+
                "."+to_string(++serial)+".part";
    ofstream out(temp,ios::binary);
    if(!out) return false;
    out<<body;
    out.close();
    if(out) {
        filesystem::rename(temp,file,ec);
        if(!ec) return true;
    }
    filesystem::remove(temp,ec);
    return false;
}

static World loadMap(double lat,double lon,double scale,bool section,atomic<MapStage>* stage=nullptr) {
    if(!(abs(lat)<89.9 && abs(lon)<180)) throw runtime_error("Invalid coordinates.");
    double dy=(limit+(section?20:0))/111320., dx=dy/scale;
    if(dx>0.03 || abs(lon)+dx>=180) throw runtime_error("Too close to pole or date line.");
    string key=to_string(lat)+", "+to_string(lon);
    string file="maps/"+key+".v2.xml";
    for(const auto& cached:{file,"maps/"+key+".xml"}) {
        ifstream in{cached,ios::binary};
        if(!in) continue;
        try {
            World w=parse(string(istreambuf_iterator<char>(in),{}),lat,lon,scale,section);
            w.source="SAVED   /   "+key;
            return w;
        } catch(const runtime_error&) {}
    }
    string bbox="("+to_string(lat-dy)+","+to_string(lon-dx)+","+to_string(lat+dy)+","+to_string(lon+dx)+");";
    // A long runway can cross the entire tile without a node in its box.
    string nearby="(around:360,"+to_string(lat)+","+to_string(lon)+");";
    string ways="[out:xml][timeout:25];(way[building]"+bbox+"way[\"building:part\"]"+bbox+
                "way[aeroway=runway]"+nearby+"way[aeroway=taxiway]"+nearby+"node[aeroway=aerodrome]"+bbox+
                "way[highway]"+bbox+"way[leisure=park]"+bbox+"way[natural=water]"+bbox+
                "way[natural=coastline]"+bbox;
    string extra="rel[building]"+bbox+"rel[\"building:part\"]"+bbox+"node[entrance]"+bbox+
                 "node[natural=tree]"+bbox+"way[natural=wood]"+bbox+"way[landuse=grass]"+bbox;
    auto endpoint=getenv("MAPWALKER_OVERPASS");
    string url=endpoint?endpoint:"https://maps.vk.com/osm/tools/overpass/api/interpreter";
    for(int attempt=0;;++attempt) {
        checkCancelled();
        if(stage) *stage=attempt?MapStage::Retry:MapStage::Download;
        if(attempt) retryPause();
        try {
            // Preserve the Cabildo and other large relations on the lighter retry.
            string details=attempt==0?extra:nearTenerifeSurvey(lat,lon)?"rel[building]"+bbox:"";
            string body=download(url,ways+details+");out geom;",false);
            checkCancelled();
            if(stage) *stage=MapStage::Streets;
            World w=parse(body,lat,lon,scale,section);
            checkCancelled();
            w.source=(cacheMapResponse(file,body)?"LIVE   /   ":"UNSAVED   /   ")+key;
            return w;
        } catch(const TemporaryFailure&) {
            if(attempt) throw;
        }
    }
}

World loadWorld(double lat,double lon,atomic<MapStage>* stage) {
    auto world=loadMap(lat,lon,cos(lat*.017453292519943295),false,stage);
    checkCancelled();
    if(stage) *stage=MapStage::Scenery;
    loadScenery(world,{});
    checkCancelled();
    if(stage) *stage=MapStage::Geometry;
    buildLand(world);
    return world;
}

World loadSection(double lat,double lon,double scale,const vector<Border>& borders,const atomic<bool>& cancel) {
    struct Reset { ~Reset(){ streamCancel=nullptr; } } reset;
    streamCancel=&cancel;
    World world=loadMap(lat,lon,scale,true);
    if(cancel) throw runtime_error("Cancelled");
    loadScenery(world,borders);
    if(cancel) throw runtime_error("Cancelled");
    buildLand(world);
    return world;
}

static int cancelled(void*,curl_off_t,curl_off_t,curl_off_t,curl_off_t) {
    return streamCancel && streamCancel->load();
}

static string download(string url,const string& query,bool search) {
    checkCancelled();
    unique_ptr<CURL,decltype(&curl_easy_cleanup)> c(curl_easy_init(),curl_easy_cleanup);
    if(!c) throw runtime_error("Network initialisation failed.");
    auto encoded=curl_easy_escape(c.get(),query.c_str(),0);
    if(!encoded) throw runtime_error("Query encoding failed.");
    string form;
    if(search) url+=string("?q=")+encoded+"&limit=4&lang=en";
    else form=string("data=")+encoded;
    curl_free(encoded);
    string body;
    curl_easy_setopt(c.get(),CURLOPT_URL,url.c_str());
    if(!search) curl_easy_setopt(c.get(),CURLOPT_POSTFIELDS,form.c_str());
    curl_easy_setopt(c.get(),CURLOPT_USERAGENT,"MapWalker/0.1 (local C++ map explorer)");
    curl_easy_setopt(c.get(),CURLOPT_TIMEOUT,search?12L:40L);
    curl_easy_setopt(c.get(),CURLOPT_CONNECTTIMEOUT,10L);
    curl_easy_setopt(c.get(),CURLOPT_NOSIGNAL,1L);
    curl_easy_setopt(c.get(),CURLOPT_WRITEFUNCTION,receive);
    curl_easy_setopt(c.get(),CURLOPT_WRITEDATA,&body);
    curl_easy_setopt(c.get(),CURLOPT_FAILONERROR,1L);
    if(streamCancel) {
        curl_easy_setopt(c.get(),CURLOPT_NOPROGRESS,0L);
        curl_easy_setopt(c.get(),CURLOPT_XFERINFOFUNCTION,cancelled);
    }
    auto result=curl_easy_perform(c.get());
    checkCancelled();
    long status=0;
    curl_easy_getinfo(c.get(),CURLINFO_RESPONSE_CODE,&status);
    if(result!=CURLE_OK || status!=200) {
        string reason=string(search?"Search failed. ":"Map request failed. ")+
                      (status && status!=200?"HTTP "+to_string(status):curl_easy_strerror(result));
        if(status==408 || status==500 || status==502 || status==503 || status==504 ||
           result==CURLE_OPERATION_TIMEDOUT || result==CURLE_COULDNT_CONNECT ||
           result==CURLE_COULDNT_RESOLVE_HOST || result==CURLE_RECV_ERROR ||
           result==CURLE_PARTIAL_FILE || result==CURLE_GOT_NOTHING || result==CURLE_SEND_ERROR)
            throw TemporaryFailure(reason);
        throw runtime_error(reason);
    }
    return body;
}

static vector<Place> parsePlaces(const string& json) {
    istringstream input(json);
    boost::property_tree::ptree root;
    vector<Place> places;
    try {
        boost::property_tree::read_json(input,root);
        if(root.get<string>("type")!="FeatureCollection")
            throw TemporaryFailure("Unexpected search response.");
        for(auto& item:root.get_child("features")) {
            auto& feature=item.second;
            auto coords=feature.get_child_optional("geometry.coordinates");
            auto props=feature.get_child_optional("properties");
            if(!coords || !props || coords->size()!=2) continue;
            auto lon=coords->front().second.get_value_optional<double>();
            auto lat=coords->back().second.get_value_optional<double>();
            if(!lon || !lat || !(abs(*lon)<=180 && abs(*lat)<=90)) continue;
            auto value=[&](const char* key){ return props->get<string>(key,""); };
            string name=value("name"), street=value("street"), number=value("housenumber");
            if(!number.empty()) street=number+" "+street;
            string detail;
            for(auto part:{street,value("city"),value("state"),value("postcode"),value("country")}) {
                if(part.empty() || part==name) continue;
                if(name.empty()) name=part;
                else detail+=(detail.empty()?"":", ")+part;
            }
            if(name.empty()) continue;
            places.push_back({name,detail,*lat,*lon});
            if(places.size()==4) break;
        }
    } catch(const boost::property_tree::ptree_error&) {
        throw TemporaryFailure("Invalid search response. Try again later.");
    }
    return places;
}
vector<Place> searchPlaces(const string& query) {
    auto endpoint=getenv("MAPWALKER_PHOTON");
    uint64_t hash=14695981039346656037ull;
    for(unsigned char ch:query) hash=(hash^ch)*1099511628211ull;
    string path="maps/search/"+to_string(hash)+".json";
    if(!endpoint) {
        ifstream file(path,ios::binary);
        if(file) try {
            auto places=parsePlaces(string(istreambuf_iterator<char>(file),{}));
            if(!places.empty()) return places;
        } catch(const runtime_error&) {}
    }
    for(int attempt=0;;++attempt) {
        try {
            string json=download(endpoint?endpoint:"https://photon.komoot.io/api/",query,true);
            auto places=parsePlaces(json);
            if(!endpoint && !places.empty()) cacheMapResponse(path,json);
            return places;
        } catch(const TemporaryFailure&) {
            if(attempt) throw;
            retryPause();
        }
    }
}
void testWorld() {
    auto airport=parse(R"(<osm><way><nd lat="0" lon="-.001"/><nd lat="0" lon=".001"/>
        <tag k="aeroway" v="runway"/><tag k="width" v="23"/></way></osm>)",0,0);
    if(airport.roads.size()!=1 || !airport.roads[0].runway || airport.roads[0].width!=23)
        throw runtime_error("Runway import failed");
    testArchitecture();
    testPlaza();
    testTerrain();
    auto shore=parse(R"(<osm>
        <way><nd lat="-.004" lon=".001"/><nd lat="0" lon=".001"/>
            <tag k="natural" v="coastline"/></way>
        <way><nd lat="0" lon=".001"/><nd lat=".004" lon=".001"/>
            <tag k="natural" v="coastline"/></way>
    </osm>)",0,0);
    if(!shore.walkable({90,20}) || shore.walkable({140,20}) || shore.walkable({140,-20}))
        throw runtime_error("Open coastline or reversed sea side");
    auto harbour=parse("<osm/>",28.467531,-16.246993,cos(28.467531*.017453292519943295),true);
    if(harbour.water.empty() || !harbour.walkable({170,110}) || harbour.walkable({220,110}) ||
       !harbour.walkable({240,-80}) || harbour.walkable({110,-230}))
        throw runtime_error("Santa Cruz harbour coastline missing or quay submerged");
    auto garden=parse(R"(<osm>
        <node id="123" lat="0" lon="0"><tag k="natural" v="tree"/>
        <tag k="height" v="11"/><tag k="leaf_type" v="needleleaved"/></node>
        <node id="124" lat=".0004" lon="0"><tag k="natural" v="tree"/>
        <tag k="species" v="Phoenix canariensis"/></node>
        <way><nd lat="0" lon=".0002"/><nd lat="0" lon=".0005"/>
        <tag k="highway" v="footway"/><tag k="surface" v="paving_stones"/></way>
    </osm>)",0,0);
    if(garden.trees.size()!=2 || garden.trees[1].form!=CrownType::Palm || !garden.trees[1].mappedType || !garden.trees[0].conifer || garden.trees[0].height!=11 ||
       garden.roads.size()!=1 || garden.roads[0].surface!=Finish::Paving)
        throw runtime_error("Mapped landscape regression");
    if(garden.walkable({}) || !garden.walkable(garden.spawn))
        throw runtime_error("Mapped trunk collision regression");
    auto planted=demo();
    if(planted.trees.empty()) throw runtime_error("Missing garden trees");
    for(auto& t:planted.trees)
        if(!planted.openGround(t.p) || planted.walkable(t.p) || onRoad(planted,t.p)) throw runtime_error("Tree placement regression");
    auto w=parse(R"(<osm><way><nd lat=".0001" lon="-.0001"/><nd lat=".0001" lon=".0001"/>
    <nd lat="-.0001" lon=".0001"/><nd lat="-.0001" lon="-.0001"/><nd lat=".0001" lon="-.0001"/>
    <tag k="building" v="yes"/><tag k="building:levels" v="4"/></way>
    <way><nd lat="0" lon="0"/><nd lat="0" lon=".001"/><tag k="highway" v="path"/></way></osm>)",0,0);
    if(w.blocks.size()!=1 || w.blocks.front().height!=12 || w.walkable({}) || !w.walkable(w.spawn)
       || w.walkable({251,0}) || w.roads.size()!=1 || abs(w.roads[0].path[1].x-111.32f)>.01f)
        throw runtime_error("Importer or collision regression");
    addArea(w.water,{{20,20},{20,40},{30,40},{30,30},{40,30},{40,20}});
    if(w.walkable({25,35}) || !w.walkable({35,35})) throw runtime_error("Concave polygon regression");
    auto& shape=w.water.front();
    if(!shape.intersects({19,21.1f},{21.1f,19}) || shape.intersects({31,35},{35,31}) ||
       !shape.intersects({25,25},{25,26}) || shape.intersects({15,25},{19,25}))
        throw runtime_error("Camera sight line regression");
}
bool startNetwork() { return curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK; }
void stopNetwork() { curl_global_cleanup(); }
