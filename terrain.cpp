#include "world.h"
#include <curl/curl.h>
#include <png.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <stdexcept>
using namespace std;

namespace {
using Tile=vector<unsigned char>;
bool decode(const string& bytes,Tile& pixels) {
    png_image img{};
    img.version=PNG_IMAGE_VERSION;
    if(!png_image_begin_read_from_memory(&img,bytes.data(),bytes.size())) return false;
    if(img.width!=256 || img.height!=256) { png_image_free(&img); return false; }
    img.format=PNG_FORMAT_RGB;
    pixels.resize(PNG_IMAGE_SIZE(img));
    return png_image_finish_read(&img,nullptr,pixels.data(),0,nullptr)!=0;
}

size_t receiveTile(char* data,size_t size,size_t n,void* ptr) {
    auto& bytes=*static_cast<string*>(ptr);
    if(bytes.size()+size*n>1024*1024) return 0;
    bytes.append(data,size*n);
    return size*n;
}

Tile getTile(int zoom,int x,int y) {
    string key=to_string(zoom)+"-"+to_string(x)+"-"+to_string(y);
    string path="maps/"+key+".png";
    Tile tile;
    if(ifstream file{path,ios::binary}) {
        string data(istreambuf_iterator<char>(file),{});
        if(decode(data,tile)) return tile;
    }
    const char* endpoint=getenv("MAPWALKER_TERRARIUM");
    if(endpoint && string(endpoint)=="offline") throw runtime_error("Terrain offline");
    string url=endpoint?endpoint:"https://s3.amazonaws.com/elevation-tiles-prod/terrarium";
    url+="/"+to_string(zoom)+"/"+to_string(x)+"/"+to_string(y)+".png";
    unique_ptr<CURL,decltype(&curl_easy_cleanup)> c(curl_easy_init(),curl_easy_cleanup);
    if(!c) throw runtime_error("Terrain client unavailable");
    string data;
    curl_easy_setopt(c.get(),CURLOPT_URL,url.c_str());
    curl_easy_setopt(c.get(),CURLOPT_USERAGENT,"MapWalker/0.2 (C++ terrain explorer)");
    curl_easy_setopt(c.get(),CURLOPT_TIMEOUT,6L);
    if(streamCancel) {
        auto cancelled=+[](void*,curl_off_t,curl_off_t,curl_off_t,curl_off_t)->int {
            return streamCancel && streamCancel->load();
        };
        curl_easy_setopt(c.get(),CURLOPT_NOPROGRESS,0L);
        curl_easy_setopt(c.get(),CURLOPT_XFERINFOFUNCTION,cancelled);
    }
    curl_easy_setopt(c.get(),CURLOPT_FAILONERROR,1L);
    curl_easy_setopt(c.get(),CURLOPT_WRITEFUNCTION,receiveTile);
    curl_easy_setopt(c.get(),CURLOPT_WRITEDATA,&data);
    if(curl_easy_perform(c.get())!=CURLE_OK || !decode(data,tile))
        throw runtime_error("Terrain tile unavailable");
    cacheMapResponse(path,data);
    return tile;
}

template<class Grid>
void sampleGrid(Grid& grid,double lat,double lon,double scale,int zoom) {
    constexpr double radians=.017453292519943295;
    if(abs(lat)>85) throw runtime_error("Outside Mercator coverage");
    double width=256.*(1<<zoom);
    map<pair<int,int>,Tile> loaded;
    auto pixel=[&](int x,int y) {
        if(streamCancel && *streamCancel) throw runtime_error("Cancelled");
        auto key=make_pair(x/256,y/256);
        auto& tile=loaded[key];
        if(tile.empty()) tile=getTile(zoom,key.first,key.second);
        auto rgb=tile.data()+3*((y%256)*256+x%256);
        float v=(rgb[0]*256-32768)+rgb[1]+rgb[2]/256.f;
        if(v<-11000 || v>9000) throw runtime_error("Invalid elevation");
        return v;
    };
    for(int z=0;z<=Grid::cells;z++) for(int x=0;x<=Grid::cells;x++) {
        double latitude=lat-(z-Grid::cells/2)*Grid::step/111320.;
        double longitude=lon+(x-Grid::cells/2)*Grid::step/(111320.*scale);
        // Web Mercator coordinates measured from the first pixel centre.
        double u=width*(longitude+180)/360-.5;
        double v=width*(1-asinh(tan(latitude*radians))/3.141592653589793)/2-.5;
        if(u<0 || v<0 || u>=width-1 || v>=width-1) throw runtime_error("Tile boundary");
        int i=int(u),j=int(v);
        float a=float(u-i),b=float(v-j);
        auto row=[&](int k){ return (1-a)*pixel(i,k)+a*pixel(i+1,k); };
        grid.node(x,z)=row(j)*(1-b)+row(j+1)*b;
    }
}

Terrain sample(double lat,double lon,double scale) {
    Terrain grid;
    sampleGrid(grid,lat,lon,scale,scale<.25?11:scale<.5?12:13);
    grid.available=true;
    grid.seaLevelOffset=grid.node(Terrain::cells/2,Terrain::cells/2);
    for(float& y:grid.grid) y-=grid.seaLevelOffset;
    return grid;
}

float distanceToEdge(Point p,const Area& area) {
    if(area.contains(p)) return 0;
    float best=1e9f;
    auto a=area.ring.back();
    for(auto b:area.ring) {
        auto d=b-a,q=p-a;
        float t=clamp((q.x*d.x+q.z*d.z)/max(.00001f,d.x*d.x+d.z*d.z),0.f,1.f);
        auto diff=q-d*t;
        best=min(best,diff.x*diff.x+diff.z*diff.z);
        a=b;
    }
    return sqrtf(best);
}

void fitScene(World& world,const vector<Border>& borders) {
    auto& terrain=world.terrain;
    // Level the grid cells touching ponds and blend the adjacent bank.
    for(auto& lake:world.water) {
        if(lake.marine) { lake.height=-terrain.seaLevelOffset; continue; }
        float level=0;
        for(auto p:lake.ring) level+=terrain.at(p);
        lake.height=level/lake.ring.size();
        for(int z=0;z<=Terrain::cells;z++) for(int x=0;x<=Terrain::cells;x++) {
            Point p{x*Terrain::step-limit,z*Terrain::step-limit};
            if(p.x<lake.lo.x-30 || p.x>lake.hi.x+30 || p.z<lake.lo.z-30 || p.z>lake.hi.z+30) continue;
            float weight=clamp((30-distanceToEdge(p,lake))/15,0.f,1.f);
            auto& h=terrain.node(x,z);
            h+=(lake.height-h)*weight;
        }
    }
    // All sea strips share one absolute level. Apply the nearest shore's
    // blend only once so tessellation does not change the terrain slope.
    if(any_of(world.water.begin(),world.water.end(),[](const Area& a){return a.marine;})) {
        for(int z=0;z<=Terrain::cells;z++) for(int x=0;x<=Terrain::cells;x++) {
            Point p{x*Terrain::step-limit,z*Terrain::step-limit};
            float gap=30;
            for(auto& a:world.water) {
                if(!a.marine || p.x<a.lo.x-gap || p.x>a.hi.x+gap || p.z<a.lo.z-gap || p.z>a.hi.z+gap) continue;
                gap=min(gap,distanceToEdge(p,a));
                if(gap<15) break;
            }
            auto& h=terrain.node(x,z);
            h-=(h+terrain.seaLevelOffset)*min(1.f,(30-gap)/15);
        }
    }
    // Share the exact edge elevations, including any shoreline adjustments.
    // Blend a missing DEM into the neighbouring height over the first 50 m.
    constexpr int n=Terrain::cells;
    for(auto& edge:borders) for(int i=0;i<=n;i++) {
        auto at=[&](int depth)->float& {
            int x=edge.dx<0?depth:edge.dx>0?n-depth:i;
            int z=edge.dz<0?depth:edge.dz>0?n-depth:i;
            return terrain.node(x,z);
        };
        float delta=edge.metres[i]-terrain.seaLevelOffset-at(0);
        for(int j=0;j<5;j++) {
            if(j && (i==0 || i==n)) continue;
            at(j)+=delta*(1-j/5.f);
        }
        if(edge.dx && edge.dz) break;
    }
    for(auto& b:world.blocks) {
        // Keep floors horizontal. Extend the wall base down the slope.
        float low=1e6f,high=-1e6f;
        for(auto p:b.ring) {
            float h=terrain.at(p);
            low=min(low,h); high=max(high,h);
        }
        b.ground=(low+high)*.5f;
        b.foundation=b.base==0?low-.4f:b.ground+b.base;
        anchorBuilding(b);
    }
}
}

FlightTerrain loadFlightTerrain(double lat,double lon,double scale,Point centre,const atomic<bool>& cancel) {
    struct Reset { ~Reset(){ streamCancel=nullptr; } } reset;
    streamCancel=&cancel;
    FlightTerrain grid;
    grid.centre=centre;
    // Keep the source tile count bounded even at high latitudes.
    sampleGrid(grid,lat,lon,scale,scale<.125?6:scale<.25?7:scale<.5?8:9);
    return grid;
}

void anchorBuilding(Building& b) {
    for(auto mesh:{&b.shell,&b.details,&b.trim}) for(auto& f:*mesh)
        for(auto v:{&f.a,&f.b,&f.c}) {
            if(mesh==&b.shell && b.base==0 && v->y==0) v->y=b.foundation;
            else v->y+=b.ground;
        }
}

void loadTerrain(World& world,double lat,double lon,const vector<Border>& borders) {
    try { world.terrain=sample(lat,lon,world.scale); }
    catch(const runtime_error&) {
        if(borders.empty()) return;
        world.terrain.seaLevelOffset=borders.front().metres[Terrain::cells/2];
    }
    fitScene(world,borders);
}

float Terrain::at(Point p) const {

    float u=clamp((p.x+limit)/step,0.f,float(cells));
    float v=clamp((p.z+limit)/step,0.f,float(cells));
    int x=min(int(u),cells-1),z=min(int(v),cells-1);
    float a=u-x,b=v-z;
    auto row=&grid[z*(cells+1)+x];
    // Match the terrain mesh's NW to SE diagonal exactly.
    return row[0]*(1-max(a,b))+row[cells+2]*min(a,b)+
           (a>b?row[1]*(a-b):row[cells+1]*(b-a));
}

// Split map triangles at grid lines and diagonals. Even long roads follow
// precisely the same piecewise-linear surface as the player's feet.
void Terrain::drape(const Face& face,vector<Face>& out) const {

    using Polygon=array<Point,10>;
    Polygon source{face.a.p,face.b.p,face.c.p};
    auto cell=[](float v){return clamp(int((v+limit)/step),0,cells-1);};
    int x0=cells,z0=cells,x1=0,z1=0;
    for(int i=0;i<3;i++) {
        int x=cell(source[i].x),z=cell(source[i].z);
        x0=min(x0,x); x1=max(x1,x); z0=min(z0,z); z1=max(z1,z);
    }
    for(int z=z0;z<=z1;z++) for(int x=x0;x<=x1;x++) {
        float l=x*step-limit,t=z*step-limit;
        Polygon poly=source;
        int count=3;
        auto clip=[&](float nx,float nz,float bias) {
            if(count<3) return;
            Polygon result{};
            int n=0;
            Point prev=poly[count-1];
            float s=prev.x*nx+prev.z*nz+bias;
            for(int i=0;i<count;i++) {
                Point p=poly[i];
                float e=p.x*nx+p.z*nz+bias;
                if((s<0 && e>0) || (s>0 && e<0)) result[n++]=prev+(p-prev)*(s/(s-e));
                if(e>=0) result[n++]=p;
                prev=p; s=e;
            }
            poly=result; count=n;
        };
        clip(1,0,-l); clip(-1,0,l+step); clip(0,1,-t); clip(0,-1,t+step);
        if(count<3) continue;
        Polygon square=poly;
        int total=count;
        for(float side:{1.f,-1.f}) {
            poly=square; count=total;
            clip(side,-side,side*(t-l));
            auto vertex=[&](Point p){ return Vertex{p,at(p)+face.a.y}; };
            for(int i=2;i<count;i++) {
                auto a=poly[i-1]-poly[0],b=poly[i]-poly[0];
                if(abs(a.x*b.z-a.z*b.x)<.000001f) continue;
                out.push_back({vertex(poly[0]),vertex(poly[i-1]),vertex(poly[i]),face.rgb,face.finish});
            }
        }
    }
}

void testTerrain() {
    Terrain t;
    t.available=true;
    for(int z=0;z<=Terrain::cells;z++) for(int x=0;x<=Terrain::cells;x++) t.node(x,z)=float(x+2*z);
    if(t.at({-250,-250})!=0 || t.at({250,250})!=150 || t.at({5,5})!=76.5f)
        throw runtime_error("Terrain interpolation regression");
    t.node(25,25)+=20;
    vector<Face> output;
    t.drape({{{-60,-2},0},{{-60,2},0},{{60,0},0},0},output);
    float area=0;
    for(auto& f:output) {
        auto a=f.b.p-f.a.p,b=f.c.p-f.a.p;
        area+=abs(a.x*b.z-a.z*b.x)*.5f;
        if(abs(t.at((f.a.p+f.b.p+f.c.p)*(1.f/3))-(f.a.y+f.b.y+f.c.y)/3)>.001f)
            throw runtime_error("Road leaves terrain");
    }
    if(abs(area-240)>.01f) throw runtime_error("Terrain clipping regression");
}
