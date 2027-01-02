#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <filesystem>
#include <fstream>
#include "facades.h"
#include "vision.h"
#include "lighting.h"
#include "streaming.h"
#include <raymath.h>
#include <boost/property_tree/json_parser.hpp>
#include <curl/curl.h>
#include <turbojpeg.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <future>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

using namespace std;
namespace {
using TreeNode=boost::property_tree::ptree;
using Bytes=vector<unsigned char>;
struct Wall {
    Point a,b;
    float bottom,top;
    uint64_t key;
};
struct Scene { vector<Wall> walls; };
struct CameraData {
    Point p{};
    float y=0,f=0;
    int width=0,height=0;
    Quaternion rotation{};
};
struct Raster {
    int w,h;
    Bytes rgb;
    Raster(int width,int height):w(width),h(height),rgb(size_t(width)*height*3) {}
};
float norm(Point p) { return hypotf(p.x,p.z); }
float cross2(Point a,Point b) { return a.x*b.z-a.z*b.x; }
// Inverse warp a flat wall into a level camera looking along its compass heading.
Vector2 project(const CameraData& c,Point p,float y) {
    auto v=Vector3RotateByQuaternion({p.x-c.p.x,c.p.z-p.z,y-c.y},c.rotation);
    if(v.z<=.2f) return {-1,-1};
    return {.5f+c.f*v.x/v.z,.5f+c.f*v.y/v.z*c.width/c.height};
}

bool blocked(const Scene& s,const CameraData& c,const Wall& wall,Point end) {
    auto ray=end-c.p;
    for(auto& other:s.walls) {
        if(other.key==wall.key || other.bottom>max(c.y,wall.top)) continue;
        Point edge=other.b-other.a,rel=other.a-c.p;
        float det=cross2(ray,edge);
        if(fabsf(det)<.00001f) continue;
        float t=cross2(rel,edge)/det,u=cross2(rel,ray)/det;
        if(t<=.001f || t>=.995f || u<0 || u>1) continue;
        if(other.top>c.y+t*(wall.bottom-c.y) && other.bottom<c.y+t*(wall.top-c.y)) return true;
    }
    return false;
}

float score(const Scene& s,const CameraData& c,const Wall& w) {
    Point edge=w.b-w.a,middle=(w.a+w.b)*.5f,delta=c.p-middle;
    float width=norm(edge),dist=norm(delta);
    if(dist<3 || dist>48 || width<2 || width>55 || w.top-w.bottom<2) return 0;
    float facing=cross2(delta,edge)/(dist*width);
    if(facing<.48f) return 0;
    float minU=1,maxU=0,minV=1,maxV=0;
    for(float u:{0.f,.5f,1.f}) for(float v:{0.f,.5f,1.f}) {
        auto uv=project(c,w.a+edge*u,w.bottom+v*(w.top-w.bottom));
        if(!isfinite(uv.x+uv.y) || uv.y<.01f || uv.y>.99f ||
           uv.x<.01f || uv.x>.99f) return 0;
        minU=min(minU,uv.x); maxU=max(maxU,uv.x);
        minV=min(minV,uv.y); maxV=max(maxV,uv.y);
    }
    float px=min(2048.f,float(max(c.width,c.height)))/max(c.width,c.height);
    float density=min((maxU-minU)*c.width/width,(maxV-minV)*c.height/(w.top-w.bottom))*px;
    if(density<7 || (maxU-minU)*c.width*px<48) return 0;
    for(float u:{.1f,.5f,.9f}) if(blocked(s,c,w,w.a+edge*u)) return 0;
    return facing*density/(1+dist*.018f);
}

Raster rectify(const Raster& src,const CameraData& c,const Wall& w) {
    float width=norm(w.b-w.a),height=w.top-w.bottom;
    float scale=min(48.f,768.f/max(width,height));
    Raster image(max(1,int(width*scale)),max(1,int(height*scale)));
    for(int y=0;y<image.h;y++) for(int x=0;x<image.w;x++) {
        auto uv=project(c,w.a+(w.b-w.a)*((x+.5f)/image.w),w.top-height*(y+.5f)/image.h);
        if(!isfinite(uv.x+uv.y) || uv.x<0 || uv.x>1 || uv.y<0 || uv.y>1)
            throw runtime_error("Incomplete facade");
        float sx=clamp(uv.x*src.w-.5f,0.f,float(src.w-1));
        float sy=clamp(uv.y*src.h-.5f,0.f,float(src.h-1));
        int a=int(sx),b=int(sy),right=min(a+1,src.w-1),below=min(b+1,src.h-1);
        for(int k=0;k<3;k++) {
            auto row=[&](int j) {
                return (1-(sx-a))*src.rgb[3*(j*src.w+a)+k]+(sx-a)*src.rgb[3*(j*src.w+right)+k];
            };
            image.rgb[3*(y*image.w+x)+k]=static_cast<unsigned char>(row(b)*(1-(sy-b))+row(below)*(sy-b));
        }
    }
    return image;
}

constexpr size_t maxBytes=4*1024*1024;
using Clock=chrono::steady_clock;
size_t collect(char* data,size_t size,size_t count,void* target) {
    auto& out=*static_cast<string*>(target);
    if(!size || count>(maxBytes-out.size())/size) return 0;
    try { out.append(data,count*size); } catch(...) { return 0; }
    return count*size;
}
int cancelled(void* p,curl_off_t,curl_off_t,curl_off_t,curl_off_t) {
    return static_cast<const atomic<bool>*>(p)->load();
}
string getData(const string& url,Clock::time_point deadline,const atomic<bool>* cancel) {
    long ms=long(chrono::duration_cast<chrono::milliseconds>(deadline-Clock::now()).count());
    unique_ptr<CURL,decltype(&curl_easy_cleanup)> handle(curl_easy_init(),curl_easy_cleanup);
    auto c=handle.get();
    if(!c || ms<=0 || (cancel && *cancel)) return {};
    string data;
    curl_easy_setopt(c,CURLOPT_URL,url.c_str());
    curl_easy_setopt(c,CURLOPT_USERAGENT,"MapWalker/0.2 (local scenery)");
    curl_easy_setopt(c,CURLOPT_TIMEOUT_MS,ms);
    curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);
    curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,collect);
    curl_easy_setopt(c,CURLOPT_WRITEDATA,&data);
    curl_easy_setopt(c,CURLOPT_ACCEPT_ENCODING,"");
    if(cancel) {
        curl_easy_setopt(c,CURLOPT_NOPROGRESS,0L);
        curl_easy_setopt(c,CURLOPT_XFERINFOFUNCTION,cancelled);
        curl_easy_setopt(c,CURLOPT_XFERINFODATA,cancel);
    }
    if(curl_easy_perform(c)!=CURLE_OK) return {};
    long status=0;
    curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
    return status==200?move(data):string{};
}

unique_ptr<Raster> decode(const string& jpg) {
    unique_ptr<void,decltype(&tj3Destroy)> decoder(tj3Init(TJINIT_DECOMPRESS),tj3Destroy);
    auto d=decoder.get();
    auto data=reinterpret_cast<const unsigned char*>(jpg.data());
    if(!d || jpg.empty() || tj3DecompressHeader(d,data,jpg.size())) return {};
    int w=tj3Get(d,TJPARAM_JPEGWIDTH),h=tj3Get(d,TJPARAM_JPEGHEIGHT);
    if(w<64 || h<64 || w>4096 || h>4096 || w*h>4000000) return {};
    auto image=make_unique<Raster>(w,h);
    if(tj3Decompress8(d,data,jpg.size(),image->rgb.data(),0,TJPF_RGB)) return {};
    return image;
}

struct Sample {
    string credit,url,jpg;
    string date;
    Point p;
    float heading=-1,fov=0;
    unique_ptr<Raster> image;
};
using Samples=vector<Sample>;
bool valid(const Sample& s) {
    return norm(s.p)<350 && s.heading>=-1 && s.heading<=360 && s.fov>=0 && s.fov<=360;
}
Samples nearby(const World& w,const string& json) {
    TreeNode root;
    istringstream input(json);
    boost::property_tree::read_json(input,root);
    if(root.get<int>("status.apiCode")!=600) throw runtime_error("Street imagery unavailable");
    Samples choices;
    for(auto& row:root.get_child("result.data")) {
        auto& n=row.second;
        if(n.get("visibility","")!="public" || n.get("status","")!="active" ||
           n.get("autoImgProcessingResult","")!="BLURRED") continue;
        Sample s;
        s.date=n.get("shotDate","").substr(0,4);
        s.url=n.get("imageLthUrl","");
        if(s.url.rfind("https://cdn.kartaview.org/",0)!=0) continue;
        s.p={float((n.get("lng",999.)-w.longitude)*111320*w.scale),
             float((w.latitude-n.get("lat",999.))*111320)};
        s.heading=n.get("heading",-1.f);
        if(n.get("projection","")=="PLANE" && n.get("gpsAccuracy",99.f)<=6)
            s.fov=n.get("fieldOfView",0.f);
        auto id=n.get("id","");
        if(!valid(s) || id.empty() || id.find_first_not_of("0123456789")!=string::npos) continue;
        s.credit=n.get("user.username","Contributor")+"   https://api.kartaview.org/2.0/photo/"+id;
        if(s.credit.size()>160 || s.credit.find_first_of("\r\n")!=string::npos) continue;
        choices.push_back(move(s));
    }
    sort(choices.begin(),choices.end(),[](auto& a,auto& b){
        // Legacy thumbnails sometimes remain indexed after disappearing from the CDN.
        if((a.date<"2020")!=(b.date<"2020")) return a.date>b.date;
        return norm(a.p)<norm(b.p);
    });
    Samples picked;
    for(auto& s:choices) {
        bool duplicate=false;
        for(auto& prev:picked)
            if(norm(s.p-prev.p)<24 && fabsf(remainderf(s.heading-prev.heading,360))<45) duplicate=true;
        if(!duplicate) picked.push_back(move(s));
        if(picked.size()==4) break;
    }
    return picked;
}

// One self-contained file per section. A complete zero-count file records a coverage gap.
bool readCache(istream& in,Samples& result) {
    string version;
    int count;
    if(!(in>>version>>count) || version!="KV1" || count<0 || count>4) return false;
    Samples samples;
    for(int i=0;i<count;i++) {
        Sample s;
        size_t bytes;
        if(!(in>>quoted(s.credit)>>s.p.x>>s.p.z>>s.heading>>s.fov>>bytes) ||
           in.get()!='\n' || !valid(s) || bytes>maxBytes || s.credit.size()>160) return false;
        s.jpg.resize(bytes);
        if(!in.read(s.jpg.data(),bytes) || !(s.image=decode(s.jpg))) return false;
        samples.push_back(move(s));
    }
    result=move(samples);
    return true;
}
void writeCache(ostream& out,const Samples& samples) {
    out<<"KV1 "<<samples.size()<<'\n'<<setprecision(9);
    for(auto& s:samples)
        out<<quoted(s.credit)<<' '<<s.p.x<<' '<<s.p.z<<' '<<s.heading<<' '<<s.fov<<' '
           <<s.jpg.size()<<'\n'<<s.jpg<<'\n';
}
Samples load(World& w) {
    string centre=to_string(w.latitude)+","+to_string(w.longitude);
    string path="maps/streets/"+centre+".kv";
    Samples samples;
    {
        ifstream in(path,ios::binary);
        if(in && readCache(in,samples)) {
            w.sampleStatus="cached";
            return samples;
        }
    }
    if(getenv("MAPWALKER_STREETS_OFFLINE")) { w.sampleStatus="offline"; return {}; }
    auto deadline=Clock::now()+chrono::seconds(5);
    auto url="https://api.kartaview.org/2.0/photo/?lat="+to_string(w.latitude)+
             "&lng="+to_string(w.longitude)+"&radius=340&itemsPerPage=100";
    auto choices=nearby(w,getData(url,deadline,streamCancel));
    vector<future<string>> jobs;
    for(auto& s:choices) jobs.push_back(async(launch::async,getData,s.url,deadline,streamCancel));
    for(size_t i=0;i<choices.size();i++) {
        auto& s=choices[i];
        s.jpg=jobs[i].get();
        if((s.image=decode(s.jpg))) samples.push_back(move(s));
    }
    if(samples.empty() && !choices.empty()) throw runtime_error("Street download failed");
    w.sampleStatus="unsaved";
    error_code ec;
    filesystem::create_directories("maps/streets",ec);
    static atomic<unsigned> serial{0};
    auto tmp=path+".tmp"+to_string(++serial);
    ofstream out(tmp,ios::binary);
    writeCache(out,samples);
    out.close();
    if(out) {
        filesystem::rename(tmp,path,ec);
        if(!ec) w.sampleStatus="live";
    }
    if(w.sampleStatus=="unsaved") filesystem::remove(tmp,ec);
    return samples;
}

struct Swatch {
    int r=0,g=0,b=0,n=0;
    void add(int red,int green,int blue) { r+=red; g+=green; b+=blue; n++; }
    unsigned color(int minimum) const {
        if(n<minimum) return 0;
        return ((r/n)<<16)|((g/n)<<8)|(b/n);
    }
};
void sampleColors(const Raster& image,Swatch& walls,Swatch& leaves) {
    // Sample side regions above road level. Avoid sky, deep shadows and vivid signs.
    for(int y=image.h/6;y<image.h*3/5;y+=max(1,image.h/120))
        for(int x=0;x<image.w;x+=max(1,image.w/160)) {
            if(x>image.w/3 && x<image.w*2/3) continue;
            auto p=&image.rgb[3*(y*image.w+x)];
            int r=p[0],g=p[1],b=p[2];
            if(g>48 && g<210 && g>r+6 && g>b+12 && r>b-8) leaves.add(r,g,b);
            else if(r>85 && r<223 && g>60 && b>45 && b<=r+8 && g<=r+5 &&
                    max({r,g,b})-min({r,g,b})<88) walls.add(r,g,b);
        }
}

CameraData cameraFor(const Sample& s,float y) {
    auto rotation=QuaternionMultiply(QuaternionFromAxisAngle({1,0,0},PI/2),
                                     QuaternionFromAxisAngle({0,0,1},s.heading*DEG2RAD));
    return {s.p,y,.5f/tanf(s.fov*DEG2RAD*.5f),s.image->w,s.image->h,rotation};
}
void applySamples(World& w,const Samples& samples) {
    StreetVision vision;
    for(auto& s:samples)
        vision.observe(s.p,s.heading,s.fov,s.image->w,s.image->h,s.image->rgb.data(),s.jpg);
    vision.apply(w);
    Swatch walls,leaves;
    Scene scene;
    struct Match {float quality; Wall wall; CameraData camera; const Raster* source;};
    map<uint64_t,Match> best;
    for(auto& s:samples) {
        w.photoCredits.push_back(s.credit);
        sampleColors(*s.image,walls,leaves);
        if(abs(s.p.x)>limit || abs(s.p.z)>limit || s.fov<30 || s.fov>120 || s.heading<0) continue;
        if(scene.walls.empty()) for(auto& b:w.blocks) for(auto& side:b.facades)
            scene.walls.push_back({side.a,side.b,b.ground+b.base,b.ground+b.height-b.rise,side.key});
        auto c=cameraFor(s,w.terrain.at(s.p)+1.8f);
        for(auto& side:scene.walls) {
            float q=score(scene,c,side);
            if(q>0 && q>best[side.key].quality) best[side.key]={q,side,c,s.image.get()};
        }
    }
    w.foliage=leaves.color(60);
    w.masonry=walls.color(200);
    if(w.masonry) for(auto& b:w.blocks) {
        if(b.mappedWall) continue;
        auto tint=ColorLerp(GetColor((b.wall<<8)|255),GetColor((w.masonry<<8)|255),.42f);
        for(auto& f:b.shell) if(f.finish==b.facade && f.rgb==b.wall) f.rgb=ColorToInt(tint)>>8 & 0xffffff;
    }
    vector<Match> ranked;
    for(auto& entry:best) ranked.push_back(entry.second);
    sort(ranked.begin(),ranked.end(),[](auto& a,auto& b){return a.quality>b.quality;});
    for(auto& m:ranked) {
        auto patch=rectify(*m.source,m.camera,m.wall);
        w.photos.push_back({m.wall.key,patch.w,patch.h,move(patch.rgb)});
        if(w.photos.size()==8) break;
    }
}
}

void loadScenery(World& w,const vector<Border>& borders) {
    // Only the location and sample status are used by load(). Terrain adjusts
    // the building vertices, so wait for both jobs before matching any walls.
    future<Samples> job;
    if(w.geographic && !getenv("MAPWALKER_OVERPASS")) {
        try {
            job=async(launch::async,[&w,cancel=streamCancel] {
                streamCancel=cancel;
                return load(w);
            });
        } catch(const system_error&) { w.sampleStatus="unavailable"; }
    }
    loadTerrain(w,w.latitude,w.longitude,borders);
    if(!job.valid() || (streamCancel && *streamCancel)) return;
    try { applySamples(w,job.get()); }
    catch(const exception&) { w.sampleStatus="unavailable"; }
}

struct PhotoLayer::State {
    map<uint64_t,Texture2D> textures;
    vector<string> credits;
    bool expanded=false;
};
PhotoLayer::PhotoLayer():state(make_unique<State>()) {}
PhotoLayer::~PhotoLayer() { reset(); }
void PhotoLayer::reset() {
    for(auto& item:state->textures) UnloadTexture(item.second);
    state->textures.clear();
}
bool PhotoLayer::hasPhotos() const {return !state->textures.empty();}
unsigned PhotoLayer::texture(uint64_t key) const {
    auto it=state->textures.find(key);
    return it==state->textures.end()?0:it->second.id;
}
void PhotoLayer::update(const MapStream& stream) {
    if(IsKeyPressed(KEY_F7)) state->expanded=!state->expanded;
    if(state->expanded) state->credits.clear();
    set<uint64_t> active;
    for(auto& entry:stream.sections()) {
        auto shift=stream.offset(entry.first);
        if(abs(shift.x)>2*limit || abs(shift.z)>2*limit) continue;
        auto& world=entry.second;
        if(state->expanded) for(auto& credit:world.photoCredits) state->credits.push_back(credit);
        for(auto& p:world.photos) {
            active.insert(p.key);
            if(texture(p.key)) continue;
            Image img{const_cast<unsigned char*>(p.pixels.data()),p.width,p.height,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8};
            auto tex=LoadTextureFromImage(img);
            if(!tex.id) continue;
            GenTextureMipmaps(&tex);
            SetTextureFilter(tex,TEXTURE_FILTER_TRILINEAR);
            SetTextureWrap(tex,TEXTURE_WRAP_CLAMP);
            state->textures[p.key]=tex;
        }
    }
    for(auto it=state->textures.begin();it!=state->textures.end();) {
        if(active.count(it->first)) { ++it; continue; }
        UnloadTexture(it->second);
        it=state->textures.erase(it);
    }
}
void PhotoLayer::hud(const World& world) const {
    if(world.photoCredits.empty() && !state->expanded) return;
    if(state->expanded && state->credits.empty()) return;
    bool show=state->expanded;
    DrawRectangle(18,155,show?730:385,show?66+int(state->credits.size())*17:28,{14,26,32,230});
    DrawText(TextFormat("KartaView   %i %s   /   F7 credits",int(world.photoCredits.size()),
                        world.sampleStatus.c_str()),34,161,15,RAYWHITE);
    if(!show) return;
    DrawText("Colour samples and rectified images   /   https://creativecommons.org/licenses/by-sa/4.0/",34,184,14,RAYWHITE);
    int y=205;
    for(auto& row:state->credits) { DrawText(row.c_str(),34,y,14,RAYWHITE); y+=17; }
}

void testFacades() {
    testVision();
    auto check=[](bool ok){if(!ok) throw runtime_error("Street sample regression");};
    Sample sample;
    sample.image=make_unique<Raster>(800,600);
    sample.heading=0;
    sample.fov=90;
    auto& src=*sample.image;
    for(int i=0;i<src.w*src.h;i++) {
        bool leaf=i%src.w<400;
        src.rgb[3*i]=leaf?75:180;
        src.rgb[3*i+1]=leaf?120:131;
        src.rgb[3*i+2]=leaf?60:110;
    }
    Swatch walls,leaves;
    sampleColors(src,walls,leaves);
    check(walls.color(200)==0xb4836e && leaves.color(60)==0x4b783c);
    CameraData c=cameraFor(sample,2);
    Wall w{{4,-10},{-4,-12},0,5,1};
    Scene scene{{w}};
    check(score(scene,c,w)>0);
    auto rect=rectify(src,c,w);
    check(rect.rgb.front()==180 && rect.rgb.back()==60);
    scene.walls.push_back({{3,-5},{-3,-5},0,6,2});
    check(score(scene,c,w)==0);
    World district;
    Building block;
    block.height=5;
    block.facades.push_back({w.a,w.b,1});
    block.wall=0xcccccc;
    block.shell.push_back({{},{},{},block.wall,block.facade});
    district.blocks.push_back(block);
    block.facades.clear();
    block.mappedWall=true;
    district.blocks.push_back(block);
    Samples photos;
    photos.push_back(move(sample));
    applySamples(district,photos);
    check(district.photos.size()==1 && district.photos.front().key==1);
    check(district.blocks[0].shell[0].rgb!=block.wall && district.blocks[1].shell[0].rgb==block.wall);
    World uncalibrated;
    uncalibrated.blocks=district.blocks;
    photos.front().fov=0;
    applySamples(uncalibrated,photos);
    check(uncalibrated.photos.empty() && uncalibrated.foliage==district.foliage);
    stringstream cache;
    Samples result;
    writeCache(cache,result);
    check(readCache(cache,result) && result.empty());
    istringstream broken("KV1 1\n");
    check(!readCache(broken,result) && !decode("broken"));
}

int checkFacades() {
    Daylight light;
    if(!light.init()) { light.close(); return 1; }
    World w;
    w.photos.push_back({1,2,2,{255,0,0,0,255,0,255,0,0,0,255,0}});
    MapStream stream(move(w));
    PhotoLayer photos;
    photos.update(stream);
    Building wall;
    wall.height=4;
    Vertex a{{2,0},0},b{{2,0},4},c{{-2,0},4},d{{-2,0},0};
    wall.shell={{a,b,c,0xffffff},{a,c,d,0xffffff}};
    wall.facades.push_back({a.p,d.p,1,0,0,0,2,0,0});
    Camera3D cam{{0,2,8},{0,2,0},{0,1,0},45,CAMERA_PERSPECTIVE};
    BeginDrawing();
    light.beginShadow({},20,0);
    drawBuilding(wall,BuildingDetail::Shadow);
    light.endShadow();
    ClearBackground(BLACK);
    BeginMode3D(cam);
    light.beginScene();
    drawBuilding(wall,BuildingDetail::Trim,&photos);
    light.endScene();
    EndMode3D();
    Image screen=LoadImageFromScreen();
    auto sample=[&](float x) {
        auto p=GetWorldToScreen({x,2,0},cam);
        return GetImageColor(screen,int(p.x),int(p.y));
    };
    auto right=sample(1),left=sample(-1);
    UnloadImage(screen);
    EndDrawing();
    light.close();
    TraceLog(LOG_INFO,"Facade left %d %d, right %d %d",left.r,left.g,right.r,right.g);
    return right.r>right.g+25 && left.g>left.r+25?0:1;
}
