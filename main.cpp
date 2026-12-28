#include "navigation.h"
#include "weather.h"
#include "game_library.h"
#include "version.h"
#ifdef _WIN32
#include "update.h"
#endif
#include "facades.h"
#include "architecture.h"
#include "encounter.h"
#include "online.h"
#include "voice.h"
#include "zombies.h"
#include "character.h"
#include "survivor_picker.h"
#include "lighting.h"
#include "streaming.h"
#include <unordered_map>
#include "landscape.h"
#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <future>
#include <iostream>
#include <sstream>
using namespace std;

constexpr Color ink{24,41,52,245},mint{133,236,186,255},paper{249,245,227,255};
static Vector3 at(Point p,float y=0) { return {p.x,y,p.z}; }
static float length(Point p) { return hypotf(p.x,p.z); }
struct LandBuilder {
    World& w;
    void flatTriangle(Vector3 a,Vector3 b,Vector3 c,Color color,Finish finish) {
        auto v=[](Vector3 p){ return Vertex{{p.x,p.z},p.y}; };
        unsigned rgb=(color.r<<16)|(color.g<<8)|color.b;
        w.terrain.drape({v(a),v(b),v(c),rgb,finish},w.land);
    }
    void slab(Point a,Point b,float width,Color color,Finish finish) {
        Point d=b-a;
        if(length(d)<0.001f) return;
        Point side=Point{-d.z,d.x}*(width*.5f/length(d));
        flatTriangle(at(a-side),at(b+side),at(b-side),color,finish);
        flatTriangle(at(a-side),at(a+side),at(b+side),color,finish);
    }
    void surface(const Area& a,float h,Color c,Finish finish=Finish::Plain) {
        for(auto& t:a.triangles) flatTriangle(at(t[0],h),at(t[2],h),at(t[1],h),c,finish);
    }
    void joinBend(Point a,Point b,Point c,float width,Color color,Finish finish) {
        Point in=b-a,out=c-b;
        if(length(in)<.001f || length(out)<.001f) return;
        float turn=in.x*out.z-in.z*out.x;
        if(turn==0) return;
        float half=turn>0 ? -.5f*width : .5f*width;
        Point u=b+Point{-in.z,in.x}*(half/length(in));
        Point v=b+Point{-out.z,out.x}*(half/length(out));
        if(turn>0) swap(u,v);
        flatTriangle(at(b),at(u),at(v),color,finish);
    }
    // Flat map features are decals. Composite in priority order before any 3D
    // geometry, so overlapping triangles never compete for depth at crossings.
    void build() {
        w.land.clear();
        Color base{179,172,151,255};
        flatTriangle({-250,0,-250},{-250,0,250},{250,0,250},base,Finish::Paving);
        flatTriangle({-250,0,-250},{250,0,250},{250,0,-250},base,Finish::Paving);
        w.baseCount=w.land.size();
        for(auto& a:w.parks) surface(a,0,{109,150,72,255},Finish::Grass);
        for(auto& a:w.water) {
            if(a.marine) continue;
            auto prev=a.ring.back();
            for(auto p:a.ring) {
                float width=.78f+.23f*sinf(prev.x*1.1f+prev.z);
                slab(prev,p,width,{134,121,93,255},Finish::Soil);
                prev=p;
            }
            surface(a,0,{53,134,149,255},Finish::Water);
        }
        enum Layer { Shoulder, Pathway, Asphalt, Marking };
        for(auto layer:{Shoulder,Pathway,Asphalt,Marking}) {
            for(auto& r:w.roads) {
                float width=r.width;
                Color color{199,193,174,255};
                Finish finish=Finish::Paving;
                switch(layer) {
                    case Shoulder: width+=1.6f; break;
                    case Pathway:
                        if(width>=3) continue;
                        color={231,206,162,255}; finish=Finish::Gravel; break;
                    case Asphalt:
                        if(width<3) continue;
                        color={101,118,125,255}; finish=Finish::Asphalt; break;
                    case Marking:
                        if(width<10) continue;
                        width=.13f;
                        color={247,209,127,255}; finish=Finish::Plain; break;
                }
                if((layer==Pathway || layer==Asphalt) && r.surface!=Finish::Plain) {
                    finish=r.surface;
                    if(finish==Finish::Paving) color={173,168,158,255};
                    if(finish==Finish::Asphalt) color={101,118,125,255};
                    if(finish==Finish::Gravel) color={205,181,139,255};
                }
                for(size_t i=1;i<r.path.size();i++) {
                    slab(r.path[i-1],r.path[i],width,color,finish);
                    if(i+1<r.path.size()) joinBend(r.path[i-1],r.path[i],r.path[i+1],width,color,finish);
                }
            }
        }
    }
};
void buildLand(World& w) {
    LandBuilder{w}.build();
    if(w.plazaOrigin || w.concepcionOrigin) paveLagunaPlaza(w);
    // Quays follow the mapped coast. Do not paint roads or artificial
    // pond banks over the sea or along the internal strip boundaries.
    for(auto& a:w.water) if(a.marine)
        LandBuilder{w}.surface(a,0,{33,103,138,255},Finish::Sea);
    buildBanks(w);
    w.landBatches.clear();
    for(size_t first=0;first<w.land.size();) {
        size_t limit=first<w.baseCount?w.baseCount:w.land.size();
        size_t end=min(first+16,limit);
        Vertex lo=w.land[first].a,hi=lo;
        for(size_t i=first;i<end;i++) {
            const auto& f=w.land[i];
            for(auto v:{f.a,f.b,f.c}) {
                lo.p.x=min(lo.p.x,v.p.x); hi.p.x=max(hi.p.x,v.p.x);
                lo.p.z=min(lo.p.z,v.p.z); hi.p.z=max(hi.p.z,v.p.z);
                lo.y=min(lo.y,v.y); hi.y=max(hi.y,v.y);
            }
        }
        w.landBatches.push_back({first,end,{(lo.p+hi.p)*.5f,(lo.y+hi.y)*.5f},
                                          {(hi.p-lo.p)*.5f,(hi.y-lo.y)*.5f}});
        first=end;
    }
}

static void ground(const World& w) {
    drawLand(w,false,ViewBounds{});
}

static float slopeFor(float zoom) {
    return .32f+.88f*clamp((zoom-3)/10,0.f,1.f);
}
constexpr float lagunaYaw=-1.52f,lagunaZoom=96;
constexpr double lagunaLat=28.488871,lagunaLon=-16.316197;
constexpr float concepcionYaw=2.17f,concepcionZoom=75;
static float plazaBlend(const World& world,Point player,float zoom) {
    if(!world.concepcionView && !world.santaCruzView) return 0;
    return clamp(1-length(player-world.spawn)/31.f,0.f,1.f)*
           clamp((zoom-25)/(concepcionZoom-25),0.f,1.f);
}
static Camera3D cameraAt(Point player,Point back,float zoom,float y=0) {
    return {at(player+back*300,y+1+300*slopeFor(zoom)),at(player,y+1),{0,1,0},zoom,CAMERA_ORTHOGRAPHIC};
}

// Exercise the actual GPU depth and batching state at a road/path crossing.
static int checkLayers() {
    World w;
    w.roads={{{{-50,0},{50,0}},6},{{{0,-50},{0,50}},2}};
    int errors=0;
    for(int i=0;i<24;i++) {
        if(i%2) swap(w.roads[0],w.roads[1]);
        buildLand(w);
        float angle=i*.27f;
        auto cam=cameraAt({.15f*sinf(angle),.2f*cosf(angle)},{sinf(angle),cosf(angle)},i%3?55.f:180.f);
        BeginDrawing();
        ClearBackground(BLACK);
        BeginMode3D(cam);
        // A translated neighbouring section must agree with the active
        // camera even when the two tiles use different elevation origins.
        Point offset{500,-500};
        ViewBounds adjacent(offset,37);
        if(!adjacent.visible(Point{}-offset,-37,1,1,1) ||
           adjacent.visible({},0,1,1,1)) ++errors;
        ground(w);
        EndMode3D();
        Image frame=LoadImageFromScreen();
        for(auto p:{Point{},Point{0,7}}) {
            auto pos=GetWorldToScreen(at(p),cam);
            Color expected=p.z==0?Color{101,118,125,255}:Color{231,206,162,255};
            for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++) {
                auto pixel=GetImageColor(frame,int(pos.x)+x,int(pos.y)+y);
                if(pixel.r!=expected.r || pixel.g!=expected.g || pixel.b!=expected.b) ++errors;
            }
        }
        UnloadImage(frame);
        EndDrawing();
    }
    cout<<"Unexpected layer pixels: "<<errors<<endl;
    return errors?1:0;
}
// A wall with a known height should shade opposite ground samples when the
// sun turns 180 degrees. Also verify that the stone surface has visible joints.
static int checkLighting() {
    Daylight lighting;
    if(!lighting.init()) { lighting.close(); return 1; }
    Building wall;
    Vertex a{{-1,0},0},b{{-1,0},8},c{{1,0},8},d{{1,0},0};
    wall.shell={{a,b,c,0xdbc7a8,Finish::Stone},{a,c,d,0xdbc7a8,Finish::Stone}};
    int errors=0;
    for(float side:{-1.f,1.f}) {
        Camera3D cam=cameraAt({},{0,1},20);
        BeginDrawing();
        lighting.beginShadow({},20,side*PI*.5f);
        DrawCube({0,4,-1},2,8,2,WHITE);
        lighting.endShadow();
        ClearBackground(BLACK);
        BeginMode3D(cam);
        lighting.beginScene();
        DrawPlane({0,0,0},{40,40},LIGHTGRAY);
        drawBuilding(wall,false,false);
        lighting.endScene();
        EndMode3D();
        Image frame=LoadImageFromScreen();
        auto red=[&](Vector3 p) {
            Vector2 pos=GetWorldToScreen(p,cam);
            return int(GetImageColor(frame,int(pos.x),int(pos.y)).r);
        };
        int bright=red({4*side,0,-1}),dark=red({-4*side,0,-1});
        int low=255,high=0;
        for(int i=0;i<120;i++) {
            int r=red({.23f,1+i*.04f,0});
            low=min(low,r); high=max(high,r);
        }
        cout<<"Sunlit "<<bright<<"   shaded "<<dark<<"   stone range "<<high-low<<endl;
        if(bright-dark<45 || high-low<15 || low<20) ++errors;
        UnloadImage(frame);
        EndDrawing();
    }
    lighting.close();
    return errors?1:0;
}
static int checkWater() {
    Daylight lighting;
    if(!lighting.init()) { lighting.close(); return 1; }
    World w;
    Area lake;
    Point a{-10,-10},b{10,-10},c{10,10},d{-10,10};
    lake.ring={a,b,c,d};
    lake.triangles={{a,b,c},{c,d,a}};
    w.water.push_back(lake);
    buildLand(w);
    auto cam=cameraAt({},{0,1},20);
    vector<int> first;
    int reflected=0,changed=0;
    for(int frame=0;frame<2;frame++) {
        BeginDrawing();
        lighting.beginShadow({},20,-.85f);
        lighting.endShadow();
        if(lighting.beginReflection(cam)) {
            DrawCube({0,2,0},4,4,1,RED);
            lighting.endReflection();
        }
        ClearBackground(BLACK);
        BeginMode3D(cam);
        lighting.beginScene(frame*.9f);
        ground(w);
        lighting.endScene();
        EndMode3D();
        Image img=LoadImageFromScreen();
        size_t index=0;
        for(int y=300;y<600;y+=3) for(int x=420;x<860;x+=3) {
            Color sample=GetImageColor(img,x,y);
            if(!frame) {
                first.push_back(sample.g);
                if(sample.r>sample.b) ++reflected;
            } else if(abs(first[index++]-sample.g)>2) ++changed;
        }
        UnloadImage(img);
        EndDrawing();
    }
    lighting.close();
    cout<<"Reflected samples "<<reflected<<"   moving water samples "<<changed<<endl;
    return reflected>100 && changed>500?0:1;
}

// Sweep the space around the survivor towards the orthographic camera.
// Only the part of that corridor at the building's elevation can obscure it.
static bool blocksPlayerView(const Building& b,Point player,Point back,float elevation,float slope,float zoom) {
    float width=clamp(.20f*zoom,1.4f,6.f);
    float depth=.85f*width;
    float nearEdge=max(0.f,(b.foundation-elevation-2.4f)/slope-depth);
    float farEdge=(b.ground+b.height-elevation)/slope+depth;
    if(farEdge<=nearEdge) return false;

    Point start=player+back*nearEdge,end=player+back*farEdge;
    Point side={back.z*width,-back.x*width};
    if(b.hi.x<min(start.x,end.x)-abs(side.x) || b.lo.x>max(start.x,end.x)+abs(side.x) ||
       b.hi.z<min(start.z,end.z)-abs(side.z) || b.lo.z>max(start.z,end.z)+abs(side.z)) return false;

    // A small footprint can fit entirely inside without crossing any edge.
    for(Point vertex:b.ring) {
        Point d=vertex-player;
        float along=d.x*back.x+d.z*back.z;
        if(along>=nearEdge && along<=farEdge && abs(d.x*back.z-d.z*back.x)<=width) return true;
    }
    return b.intersects(start-side,start+side) || b.intersects(end-side,end+side) ||
           b.intersects(start-side,end-side) || b.intersects(start+side,end+side);
}

// Use the collision triangles so courtyard openings remain walkable and visible.
// Terrain::drape clips to one tile, so include adjacent tiles at map seams.
static void drawFootprint(const MapStream& stream,const Building& b,Point offset,const Terrain& origin) {
    if(!b.blocksWalking()) return;
    constexpr Color slate{72,82,92,255};
    vector<Face> faces;
    for(auto& [key,w]:stream.sections()) {
        Point shift=offset-stream.offset(key);
        if(b.hi.x+shift.x < -limit || b.lo.x+shift.x > limit ||
           b.hi.z+shift.z < -limit || b.lo.z+shift.z > limit) continue;
        faces.clear();
        auto lifted=[&](Point p) { return Vertex{p+shift,.025f}; };
        for(auto& t:b.triangles)
            w.terrain.drape({lifted(t[0]),lifted(t[2]),lifted(t[1]),0},faces);
        auto local=[&](Vertex v) {
            return at(v.p-shift,v.y+(w.terrain.seaLevelOffset-origin.seaLevelOffset));
        };
        for(auto& f:faces) DrawTriangle3D(local(f.a),local(f.b),local(f.c),slate);
    }
}

static void testCutaway() {
    auto check=[](float x,float z,float size,float height,float base,float zoom,bool expected,Point back=Point{0,1}) {
        World w;
        demoBuilding(w,{{x,z},{x+size,z},{x+size,z+size},{x,z+size}},height);
        auto& b=w.blocks.back();
        b.foundation=base;
        if(blocksPlayerView(b,{},back,0,slopeFor(zoom),zoom)!=expected)
            throw runtime_error("Third-person building cutaway regression");
    };
    check(-8,3,16,9,0,22,true);       // Wide facade crossing the entire corridor
    check(3,2,1,8,0,22,true);         // Foreground on either side of the street
    check(-4,2,1,8,0,22,true);
    check(3,2,1,8,0,10,false);        // Tighter framing
    check(7,2,1,8,0,150,false);       // Capped at district scale
    check(-2,-8,4,18,0,22,false);     // Behind the survivor
    check(-1,12,2,5,0,22,false);      // Below the view
    check(-1,12,2,18,0,22,true);
    check(-1,2,2,20,16,22,false);     // Elevated structure above the view
    check(3,-4,1,8,0,22,true,{1,0});
}

static float drawRadius(float zoom) {
    return .5f*zoom*hypotf(float(GetScreenWidth())/GetScreenHeight(),hypotf(1,1/slopeFor(zoom)));
}

static void render(const MapStream& stream,Point p,Point back,const Walker& walker,const Encounter& encounter,const PhotoLayer& photos,float zoom,bool shadowPass,bool reflection=false,const FirstPersonView* eyes=nullptr) {
    float cameraSlope=slopeFor(zoom)-plazaBlend(stream.active(),p,zoom)*160/300;
    bool visible=!shadowPass && !reflection;
    float y=stream.height(p);
    float radius=eyes?180.f:drawRadius(zoom);
    auto& active=stream.active();
    unordered_map<int64_t,const World*> owners;
    // Complete all ground layers before drawing objects that cross a seam.
    for(int pass=reflection?1:0;pass<2;pass++) for(auto& [key,w]:stream.sections()) {
        Point offset=stream.offset(key);
        Point local=p-offset;
        float dy=w.terrain.seaLevelOffset-active.terrain.seaLevelOffset;
        float reach=radius+limit+abs(dy-y)/cameraSlope+(shadowPass?170.f:60.f);
        if(abs(local.x)>reach || abs(local.z)>reach) continue;
        ViewBounds view(offset,dy);
        rlPushMatrix();
        rlTranslatef(offset.x,dy,offset.z);
        if(pass==0) drawLand(w,shadowPass,view);
        else {
            drawTrees(w,local,back,radius,visible && !eyes,zoom,view,cameraSlope);
            drawBanks(w,local,radius,view);
            for(auto& b:w.blocks) {
                if(w.geographic && b.id) {
                    auto owner=owners.emplace(b.id,&w).first;
                    if(owner->second!=&w) continue;
                }
                Point half=(b.hi-b.lo)*.5f;
                // Include roof overhangs, foundations and facade trim.
                float top=b.ground+b.height;
                if(!view.visible(b.lo+half,(top+b.foundation)*.5f,half.x+2,(top-b.foundation)*.5f+2,half.z+2)) continue;
                if(shadowPass) {
                    // Camera cutaways never change the physical shadow casters.
                    drawBuilding(b,true,false);
                    continue;
                }
                float diff=b.ground+dy-y;
                float reach=radius+(abs(diff)+b.height)/cameraSlope+2;
                if(local.x<b.lo.x-reach || local.x>b.hi.x+reach ||
                   local.z<b.lo.z-reach || local.z>b.hi.z+reach) continue;
                if(visible && !eyes && blocksPlayerView(b,local,back,y-dy,cameraSlope,zoom)) {
                    drawFootprint(stream,b,offset,w.terrain);
                    continue;
                }
                drawBuilding(b,false,visible && zoom<85,&photos);
            }
        }
        rlPopMatrix();
    }
    if(visible) encounter.drawBlood(stream,p,radius);
    if(visible && !eyes && !encounter.dead() && zoom>14) {
        auto disc=[&](float radius,float lift,Color color) {
            Point prev=p+Point{radius,0};
            for(int i=1;i<=32;i++) {
                float angle=i*(2*PI/32);
                Point next=p+Point{radius*cosf(angle),radius*sinf(angle)};
                DrawTriangle3D(at(p,y+lift),at(next,stream.height(next)+lift),
                               at(prev,stream.height(prev)+lift),color);
                prev=next;
            }
        };
        disc(1.12f,.10f,ink);
        disc(.96f,.13f,mint);
    }
    encounter.draw(stream,p,radius,shadowPass);
    walker.draw(shadowPass,false,visible && eyes?&eyes->hands:nullptr);
}

static bool button(int x,int y,int width,const char* label) {
    Rectangle box{float(x),float(y),float(width),40};
    bool hover=CheckCollisionPointRec(GetMousePosition(),box);
    DrawRectangleRounded(box,.25f,5,hover?paper:mint);
    int font=18;
    while(font>12 && MeasureText(label,font)>width-20) --font;
    DrawText(label,x+10,y+20-font/2,font,ink);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}
#ifdef _WIN32
// Only show offers on the location menu. Keep the world paused during setup.
static bool updatePrompt(const updates::Release& release,bool preview=false) {
    atomic<bool> cancel{false};
    atomic<size_t> received{0};
    future<void> download;
    string error;
    bool ready=false;
    while(!WindowShouldClose()) {
        if(download.valid() && download.wait_for(chrono::seconds(0))==future_status::ready) {
            try { download.get(); return true; }
            catch(const exception& e) {
                if(cancel) return false;
                error=e.what();
            }
        }
        int x=GetScreenWidth()/2-270,y=GetScreenHeight()/2-138;
        BeginDrawing();
        ClearBackground({15,30,40,255});
        DrawRectangleRounded({float(x),float(y),540,276},.09f,8,ink);
        x+=26;
        DrawText("MAPWALKER    /    UPDATE",x,y+24,16,mint);
        DrawText(TextFormat("Version %s available",release.version.c_str()),x,y+58,30,paper);
        DrawText(TextFormat("Installed   " MAPWALKER_VERSION "      |      Download   %.1f MB",release.bytes/1e6),x,y+104,18,paper);
        bool escape=IsKeyPressed(KEY_ESCAPE);
        bool dismissed=false;
        if(download.valid()) {
            float fraction=float(received.load())/release.bytes;
            DrawText(cancel?"Cancelling...":fraction>=1?"Verifying installer...":TextFormat("Downloading   %.0f%%",100*fraction),x,y+144,18,mint);
            DrawRectangle(x,y+174,488,6,GRAY);
            DrawRectangle(x,y+174,int(488*fraction),6,mint);
            if(button(x+322,y+208,166,"Cancel") || escape) cancel=true;
        } else {
            if(error.empty()) {
                DrawText("MapWalker will close when Windows Setup opens.",x,y+146,18,paper);
                DrawText("You can finish the upgrade in the installer.",x,y+170,16,paper);
            } else DrawText(error.c_str(),x,y+150,16,ORANGE);
            if(button(x,y+208,290,error.empty()?"Download & install":"Try again") && ready && !preview) {
                received=0;
                download=async(launch::async,[&] { updates::install(release,cancel,received); });
            }
            dismissed=button(x+322,y+208,166,"Later   [Esc]") || escape;
        }
        EndDrawing();
        if(preview) { TakeScreenshot("update.png"); return true; }
        if(dismissed) return false;
        ready=true;
    }
    cancel=true;
    return true;
}
#endif
static void eraseLast(string& text) {
    if(text.empty()) return;
    size_t i=text.size()-1;
    while(i && (text[i]&0xc0)==0x80) --i;
    text.resize(i);
}

static string fit(string text,int size,int width) {
    if(MeasureText(text.c_str(),size)<=width) return text;
    while(!text.empty() && MeasureText(text.c_str(),size)>width-MeasureText("...",size)-2)
        eraseLast(text);
    return text+"...";
}

static const char* loadingLabel(MapStage stage) {
    switch(stage) {
        case MapStage::Start: return "Preparing the offline district";
        case MapStage::Cache: return "Checking saved maps";
        case MapStage::Download: return "Downloading map data";
        case MapStage::Retry: return "Retrying with a smaller download";
        case MapStage::Streets: return "Reading streets and buildings";
        case MapStage::Scenery: return "Loading terrain and local scenery";
        case MapStage::Geometry: return "Building the district";
    }
    return "Loading map";
}

// A travelling dot shows activity without implying a download percentage.
static void loadingPanel(int cx,int cy,const string& destination,MapStage stage,double elapsed,bool startup=false) {
    auto center=[&](const string& text,int dy,int size,Color color) {
        DrawText(text.c_str(),cx-MeasureText(text.c_str(),size)/2,cy+dy,size,color);
    };
    constexpr Color street{65,91,103,255};
    Vector2 route[]={{-104,12},{-56,12},{-56,-12},{4,-12},{4,12},{59,12},{59,-12},{104,-12}};
    for(auto& p:route) { p.x+=cx; p.y+=cy-78; }
    for(int i=1;i<int(size(route));i++) DrawLineEx(route[i-1],route[i],4,street);
    DrawCircleV(route[0],6,mint);
    auto pin=route[size(route)-1];
    DrawTriangle(pin,{pin.x+10,pin.y-14},{pin.x-10,pin.y-14},mint);
    DrawCircleV({pin.x,pin.y-18},11,mint);
    DrawCircleV({pin.x,pin.y-18},5,ink);
    float remaining=float(fmod(elapsed,2.4)/2.4)*280; // 208 horizontal + 3 turns of 24
    for(int i=1;i<int(size(route));i++) {
        auto a=route[i-1],b=route[i];
        float span=hypotf(b.x-a.x,b.y-a.y);
        float t=min(1.f,remaining/span);
        Vector2 tip{a.x+t*(b.x-a.x),a.y+t*(b.y-a.y)};
        DrawLineEx(a,tip,4,mint);
        if(remaining<=span) {
            DrawCircleV(tip,12,Fade(mint,.22f));
            DrawCircleV(tip,6,paper);
            break;
        }
        remaining-=span;
    }
    center(stage==MapStage::Start?"MAPWALKER":"Loading map",-31,32,paper);
    if(!destination.empty()) center(fit(destination,22,524),16,22,mint);
    center(loadingLabel(stage),destination.empty()?18:63,18,paper);
    if(stage!=MapStage::Start) {
        int seconds=int(elapsed);
        center(TextFormat("%d:%02d elapsed",seconds/60,seconds%60),95,16,mint);
        if(startup) center("Press Esc to use the offline district",139,16,paper);
        else if(seconds>=10) center("You can resume playing while the map loads.",139,16,paper);
    }
}

static void editQuery(string& field) {
    bool paste=(IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)
                || IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER)) && IsKeyPressed(KEY_V);
    auto append=[&](int code) {
        if(code<32 || code==127) return;
        int count=0;
        auto bytes=CodepointToUTF8(code,&count);
        if(field.size()+count<=256) field.append(bytes,count);
    };
    if(paste) {
        if(auto clip=GetClipboardText()) {
            field.clear();
            while(*clip && field.size()<256) {
                int n=0;
                int code=GetCodepointNext(clip,&n);
                append(code<32?' ':code);
                clip+=n;
            }
        }
    }
    for(int k=GetCharPressed();k;k=GetCharPressed()) if(!paste) append(k);
    if(IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) eraseLast(field);
}

static bool soundPanel(Voice& voice,int width,int height) {
    int x=(width-620)/2,y=(height-554)/2;
    DrawRectangle(0,0,width,height,{18,33,48,100});
    DrawRectangleRounded({float(x),float(y),620,554},.06f,6,ink);
    x+=24;
    DrawText("Sound settings",x,y+20,28,paper);
    if(button(x+414,y+14,158,"Done   [Esc]")) return true;
    auto device=[&](int top,const char* label,const vector<string>& names,int& index) {
        DrawText(label,x,top,17,mint);
        DrawText(fit(names[index],19,436).c_str(),x,top+25,19,paper);
        int delta=button(x+450,top+4,54,"  <")?-1:button(x+518,top+4,54,"  >")?1:0;
        if(delta) {
            index=(index+delta+int(names.size()))%int(names.size());
            voice.stop();
        }
    };
    auto slider=[&](int top,const char* name,int& value,int maximum) {
        Rectangle r{float(x+170),float(top),324,26};
        Vector2 mouse=GetMousePosition();
        if(CheckCollisionPointRec(mouse,r) && IsMouseButtonDown(MOUSE_BUTTON_LEFT))
            value=int(round((mouse.x-r.x)*maximum/r.width));
        DrawText(name,x,top+4,17,paper);
        DrawRectangle(x+170,top+10,324,6,Fade(paper,.28f));
        int w=324*value/maximum;
        DrawRectangle(x+170,top+10,w,6,mint);
        DrawCircle(x+170+w,top+13,8,mint);
        DrawText(TextFormat("%d%%",value),x+518,top+4,17,paper);
    };
    device(y+74,"MICROPHONE",voice.inputs,voice.input);
    slider(y+128,"Input gain",voice.gain,200);
    DrawText("Input level",x,y+169,17,paper);
    float level=sqrtf(voice.peak);
    for(int i=0;i<36;i++) {
        Color c=i>=33?ORANGE:mint;
        DrawRectangle(x+170+i*9,y+170,7,15,i<level*36?c:Fade(paper,.20f));
    }
    DrawText(voice.peak>.99f?"Peak":TextFormat("%d%%",int(voice.peak*100)),x+518,y+169,17,paper);
    device(y+211,"SPEAKERS",voice.outputs,voice.output);
    slider(y+266,"Voice volume",voice.volume,100);
    if(button(x,y+310,278,voice.testLabel())) voice.testMic();
    if(button(x+294,y+310,278,"Test speakers")) voice.testSpeaker();
    DrawText("Tests play locally. Your mic is private in this menu.",x,y+363,17,mint);
    DrawText("IN-GAME MICROPHONE",x,y+401,17,paper);
    const char* modes[]={"Muted","Hold T to talk","Open mic"};
    for(int i=0;i<3;i++) {
        int left=x+i*196;
        if(button(left,y+430,180,modes[i])) voice.mode=Voice::Mode(i);
        if(i==voice.mode) DrawRectangle(left,y+475,180,4,paper);
    }
    if(button(x+450,y+496,122,"Refresh")) voice.refresh();
    DrawText(voice.error.empty()?"Voices fade with distance up to 25 m.":fit(voice.error,15,442).c_str(),
             x,y+507,15,voice.error.empty()?mint:ORANGE);
    return false;
}

struct LobbyPlace {
    bool geographic=true;
    double lat=lagunaLat,lon=lagunaLon;
    bool matches(const World& w) const {
        return geographic==w.geographic && (!geographic || (lat==w.latitude && lon==w.longitude));
    }
    string name() const {
        if(!geographic) return "Offline district";
        if(lat==lagunaLat && lon==lagunaLon) return "Catedral de La Laguna";
        return TextFormat("%.6f, %.6f",lat,lon);
    }
    static filesystem::path file(bool publicHome) {
#ifdef _WIN32
        auto home=_wgetenv(L"LOCALAPPDATA");
#else
        auto home=getenv("HOME");
#endif
        if(!home || !*home) return {};
        return filesystem::path(home)/(publicHome?"MapWalker-plaza.txt":"MapWalker-lobby.txt");
    }
    static LobbyPlace read(istream& input) {
        LobbyPlace place;
        if(input>>place.geographic>>place.lat>>place.lon &&
           abs(place.lat)<89.9 && abs(place.lon)<180) return place;
        return {};
    }
    static LobbyPlace load(bool publicHome=false) {
        ifstream input(file(publicHome));
        auto place=read(input);
        return publicHome && !place.geographic?LobbyPlace{}:place;
    }
    bool save(bool publicHome=false) const {
        ofstream output(file(publicHome));
        write(output);
        output.close();
        return bool(output);
    }
    void write(ostream& output) const {
        output<<geographic<<' '<<setprecision(17)<<lat<<' '<<lon<<'\n';
    }
};

static void testLobbyPlace() {
    istringstream invalid("1 91 0");
    if(LobbyPlace::read(invalid).name()!="Catedral de La Laguna") throw runtime_error("Invalid lobby fallback");
    for(auto place:{LobbyPlace{},LobbyPlace{true,51.5115123456789,-.128},LobbyPlace{false,0,0}}) {
        stringstream data;
        place.write(data);
        auto saved=LobbyPlace::read(data);
        if(place.geographic!=saved.geographic || place.lat!=saved.lat || place.lon!=saved.lon)
            throw runtime_error("Default lobby location did not round trip");
    }
}

struct RoomMenu {
    LobbyPlace home=LobbyPlace::load();
    LobbyPlace plazaHome=LobbyPlace::load(true);
    bool maps=false,solo=false,libraryOpen=false;
    int launch=-2; // -1 hosts our offer, 0..3 join a visitor's offer.
    void visit(Online& online) {
        notice.clear();
        open=true;
        libraryOpen=true;
        online.visitPlaza(server,plazaHome.lat,plazaHome.lon);
    }
    bool switchMode=false;
    bool open=false,editingCode=true;
    double copiedUntil=0;
    string server=[] {
        const char* configured=getenv("MAPWALKER_SERVER");
        return configured && *configured ? configured : "mapwalker.guivi.one";
    }();
    string invite,notice;
    void drawLibrary(int x,int y,Online& online,bool& menu) {
        DrawText("Game library",x,y+20,28,paper);
        if(!online.proposing() && button(x+414,y+14,158,"Locations")) { maps=true; return; }
        library::cover(x,y+68);
        if(online.plaza && !online.ready) {
            DrawText("Connecting to the public lobby...",x,y+221,19,paper);
            DrawText(fit(plazaHome.name(),18,560).c_str(),x,y+257,18,mint);
            return;
        }
        if(!online.plaza) {
            DrawText("Local lobby",x,y+219,20,mint);
            DrawText(fit(notice,16,562).c_str(),x,y+252,16,paper);
            if(button(x,y+310,278,"Play solo")) solo=true;
            if(button(x+294,y+310,278,"Join public lobby")) visit(online);
        } else {
            DrawText(fit(plazaHome.name(),18,370).c_str(),x,y+210,18,mint);
            DrawText(TextFormat("%d / 4 players",online.partyVoice()?online.waiting+1:online.count()),x+432,y+210,17,paper);
            DrawText(online.partyVoice()?"Party voice    /    Hold T to talk with your group":
                     "Lobby voice    /    Hold T to talk within 25 m",x,y+238,16,paper);
            if(online.proposing()) {
                DrawText(online.advertised()?TextFormat("Survival offered    /    %d joined",online.waiting):
                         "Creating a party...",x,y+279,19,mint);
                if(online.advertised() && button(x,y+320,278,"Launch survival"))
                    launch=-1;
                if(button(x+294,y+320,278,"Cancel party")) online.cancelProposal();
            } else {
                if(button(x,y+274,278,"Play solo")) solo=true;
                if(button(x+294,y+274,278,"Invite lobby to play")) online.propose(server);
                int slot=0;
                for(int i=0;i<4;i++) if(!online.offer(i).empty()) {
                    if(button(x+196*slot++,y+329,180,TextFormat("Join P%d",i+1))) {
                        launch=i;
                        return;
                    }
                }
                if(!slot) DrawText(fit(online.proposalError.empty()?"Invitations from other players appear here.":online.proposalError,16,560).c_str(),
                                   x,y+342,16,online.proposalError.empty()?paper:ORANGE);
            }
            int left=x;
            if(!online.partyVoice()) for(int i=0;i<4;++i) if(online.visitor(i)) {
                if(button(left,y+404,180,TextFormat("%s P%d",online.muted(i)?"Unmute":"Mute",i+1))) online.toggleMute(i);
                left+=196;
            }
        }
        if(button(x+294,y+490,278,"Back to world   [L]")) menu=false;
    }
    void draw(int x,int y,Online& online,bool& menu,const World& scene) {
        if(online.plaza || (libraryOpen && !online.busy())) {
            drawLibrary(x,y,online,menu);
            return;
        }
        DrawText(online.plazaGame?"Game party":online.busy() && online.lobby?"Social lobby":"Online rooms",x,y+20,28,paper);
        if(!online.busy()) {
            if(button(x+414,y+14,158,"Back to maps")) { open=false; return; }
            auto input=[&](int top,bool code,const char* label,const char* hint,string& text) {
                Rectangle rect{float(x),float(top),572,42};
                if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(),rect))
                    editingCode=code;
                DrawText(label,x,top-25,17,mint);
                DrawRectangleRec(rect,paper);
                if(editingCode==code) DrawRectangleLinesEx(rect,3,mint);
                DrawText(fit(text.empty()?hint:text,18,550).c_str(),x+12,top+12,18,
                         text.empty()?Color{87,99,108,255}:ink);
            };
            if(IsKeyPressed(KEY_TAB)) editingCode=!editingCode;
            auto& field=editingCode?invite:server;
            editQuery(field);
            auto split=field.find('#');
            if(split!=string::npos) {
                auto address=field.substr(0,split);
                invite=field.substr(split+1);
                server=move(address);
            }
            for(char& c:invite) if(c>='a' && c<='z') c-=32;
            input(y+101,false,"Relay server","Enter a hostname or paste a full invite",server);
            if(button(x,y+155,572,("Join public plaza    /    "+plazaHome.name()).c_str())) {
                if(server.empty()) notice="Enter a relay server.";
                else visit(online);
            }
            DrawText("No invite needed. Hold T to speak to nearby visitors.",x,y+203,16,paper);
            input(y+258,true,"Private invite code","Only needed to join a friend",invite);
            bool lobby=button(x,y+312,180,"Create lobby");
            bool create=button(x+196,y+312,180,"Create co-op");
            bool join=button(x+392,y+312,180,"Join room");
            if(lobby || create || join) {
                if(server.empty()) notice="Enter the address of your group's relay server.";
                else if(join && (invite.size()!=10 || invite.find_first_not_of("ABCDEFGHJKLMNPQRSTUVWXYZ23456789")!=string::npos))
                    notice="Enter the ten-character code from the host.";
                else { notice.clear(); online.connect(server,join?invite:"",lobby); }
            }
            DrawText(("Private lobby   /   "+home.name()).c_str(),x,y+374,18,mint);
            bool useMap=button(x,y+406,278,"Use current map");
            bool reset=button(x+294,y+406,278,"Reset to La Laguna");
            if(useMap || reset) {
                LobbyPlace next=reset?LobbyPlace{}:LobbyPlace{scene.geographic,scene.latitude,scene.longitude};
                if(next.save()) { home=next; notice="Default lobby saved."; }
                else notice="Could not save the default lobby.";
            }
            DrawText("Private invites share the host's map. Use a trusted relay.",x,y+459,15,paper);
        } else {
            if(online.connected()) {
                if(online.plazaGame) {
                    library::cover(x,y+82);
                    DrawText(online.running?"In game":"Waiting for the party leader to launch",x,y+246,20,mint);
                    DrawText("Party voice    /    Hold T anywhere on the map",x,y+288,18,paper);
                    int left=x;
                    for(int i=0;i<4;++i) if(online.visitor(i)) {
                        if(button(left,y+346,180,TextFormat("%s P%d",online.muted(i)?"Unmute":"Mute",i+1)))
                            online.toggleMute(i);
                        left+=196;
                    }
                    if(online.running && button(x+294,y+490,278,"Resume")) menu=false;
                    return;
                }
                DrawText(online.host()?"Share this invite code":"Private room",x,y+101,19,mint);
                DrawText(online.code.c_str(),x,y+138,38,paper);
                if(button(x+386,y+134,186,GetTime()<copiedUntil?"Copied!":"Copy invite")) {
                    SetClipboardText((server+"#"+online.code).c_str());
                    copiedUntil=GetTime()+2;
                }
                DrawText(TextFormat("%d / 4 connected    %d ready",online.count(),online.readyCount()),x,y+220,22,mint);
                DrawText(fit(server,18,552).c_str(),x,y+260,18,paper);
                DrawText(online.lobby?"No combat. Stay within 25 m to hear each other.":
                         online.running?"The match continues while this menu is open.":
                         online.host()?"Wait for your friends, then start the match.":"Waiting for the host...",x,y+324,18,paper);
                DrawText(online.lobby?"Voice follows your sound settings. F8 opens sound controls.":
                         "Stay in this 500 m district. Leaving returns you to solo play.",x,y+361,16,paper);
                if(online.host() && online.ready && online.running &&
                   button(x,y+405,572,online.lobby?"Start zombie survival here":"End match and return to social lobby"))
                    switchMode=true;
                if(online.ready && (online.host() || online.running) &&
                   button(x+294,y+490,278,online.lobby?"Enter lobby":online.running?"Resume":"Start match")) {
                    online.running=true;
                    menu=false;
                }
            } else DrawText("Connecting to the relay...",x,y+177,22,mint);
        }
        DrawText(fit(notice,16,562).c_str(),x,y+481,16,ORANGE);
    }
};

// Frame the whole cathedral on arrival. Blend back to the usual player-centred
// view as the player walks away, turns the camera or zooms in.
static Camera3D streetCamera(const World& world,Point player,Point back,float zoom,float elevation) {
    if(world.concepcionView || world.santaCruzView) {
        float blend=plazaBlend(world,player,zoom);
        player=player-back*((world.santaCruzView?43:12)*blend);
        auto cam=cameraAt(player,back,zoom,elevation);
        cam.position.y-=blend*160;
        return cam;
    }
    if(world.cathedralView) {
        float proximity=clamp(1-length(player-world.spawn)/32.f,0.f,1.f);
        float facing=clamp(2*(back.x*sinf(lagunaYaw)+back.z*cosf(lagunaYaw))-1,0.f,1.f);
        player=player-back*(34*proximity*facing*clamp((zoom-25)/(lagunaZoom-25),0.f,1.f));
    }
    return cameraAt(player,back,zoom,elevation);
}

static void checkLagunaView(const World& world) {
    Point back{sinf(lagunaYaw),cosf(lagunaYaw)};
    auto camera=streetCamera(world,world.spawn,back,lagunaZoom,world.terrain.at(world.spawn));
    float low=1,high=0;
    int count=0;
    for(auto& b:world.blocks) if(b.id==78229891) {
        for(auto& f:b.shell) for(auto v:{f.a,f.b,f.c}) {
            auto p=GetWorldToScreenEx(at(v.p,v.y),camera,1280,800);
            if(!(p.x>0 && p.x<1280 && p.y>0 && p.y<800)) throw runtime_error("Cathedral outside opening view");
            low=min(low,p.y/800);
            high=max(high,p.y/800);
        }
        count=int(b.shell.size());
    }
    if(count<1000 || !world.walkable(world.spawn)) throw runtime_error("Missing cathedral or obstructed plaza");
    int palms=0,benches=0,beds=0;
    for(auto& tree:world.trees) if(tree.form==CrownType::FanPalm) ++palms;
    for(auto& b:world.blocks) {
        if(b.kind=="bench") ++benches;
        if(b.kind=="planter") ++beds;
    }
    if(!world.plazaOrigin || !benches || !beds) throw runtime_error("Missing plaza fixtures");
    cout<<"Plaza fan palms "<<palms<<"   benches "<<benches<<"   planted beds "<<beds<<endl;
    cout<<"Cathedral triangles "<<count<<"   screen height range "<<low<<" to "<<high<<endl;
}

// Offline audit of the nine overlapping 500 m cache files. Count each
// address only once, even if the outline crosses a streaming boundary.
static void checkDistrict() {
    constexpr double lat=28.488871,lon=-16.316197;
    double scale=cos(lat*.017453292519943295);
    unordered_map<int64_t,float> heights;
    int parcels=0,tiles=0;
    for(int i=-1;i<=1;i++) for(int j=-1;j<=1;j++) {
        double y=lat-j*500/111320.,x=lon+i*500/(111320.*scale);
        string file="maps/"+to_string(y)+", "+to_string(x)+".v2.xml";
        pugi::xml_document xml;
        if(!xml.load_file(file.c_str())) throw runtime_error("Missing district cache "+file);
        World w;
        w.scale=scale;
        importBuildings(w,xml.child("osm"),y,x);
        for(auto& b:w.blocks) {
            Point centre=(b.lo+b.hi)*.5f+Point{500.f*i,500.f*j};
            if(abs(centre.x)>500 || abs(centre.z)>500) continue;
            if(b.shell.empty() || !isfinite(b.height) || b.height<=0) throw runtime_error("Invalid district mesh");
            for(auto& f:b.shell) for(auto v:{f.a,f.b,f.c})
                if(!isfinite(v.p.x+v.p.z+v.y)) throw runtime_error("Invalid district vertex");
            if(!heights.emplace(b.id,b.height).second) continue;
            if(b.id>=1000000000000LL) ++parcels;
            if(b.covering==Finish::Tile) ++tiles;
            if(b.id==119181568 && (!w.concepcionOrigin || b.shell.size()<1500 || b.height<28))
                throw runtime_error("Missing Concepcion belfry");
        }
    }
    if(!heights.count(119181568) || !heights.count(78229891) || !parcels)
        throw runtime_error("Incomplete historic centre");
    cout<<heights.size()<<" unique volumes, "<<parcels<<" cadastral subdivisions, "<<tiles<<" tiled roofs"<<endl;
}

static void testClock() {
    GameClock clock(1439);
    clock.update(1,0);
    if(clock.minuteOfDay()!=0 || clock.sky().daylight!=0) throw runtime_error("Midnight rollover");
    clock.update(.1,-1);
    if(clock.minuteOfDay()!=1425) throw runtime_error("Clock rewind");
    clock.update(.25,1);
    clock.update(4,1);
    if(clock.minuteOfDay()!=720 || clock.sky().daylight!=1) throw runtime_error("Clock fast forward");
    if(GameClock(360).sky().twilight<.9f || GameClock(1080).sky().twilight<.9f)
        throw runtime_error("Missing twilight");
}

static int run(int argc,char** argv) {
#ifdef _WIN32
    if(argc==4 && string(argv[1])=="--verify-update") { updates::verify(argv[2],argv[3]); return 0; }
    if(argc==2 && string(argv[1])=="--test-update-feed") { updates::testFeed(); return 0; }
    if(argc==2 && string(argv[1])=="--test") updates::test();
#endif
    if((argc==2 || argc==3) && string(argv[1])=="--test-online") {
        testOnline(argc==3?argv[2]:nullptr);
        return 0;
    }
    if(argc==2 && string(argv[1])=="--check-district") { checkDistrict(); return 0; }
    if(argc==2 && string(argv[1])=="--test-survivors") { testWalker(); return 0; }
    if(argc==3 && string(argv[1])=="--check-character") {
        Walker sample;
        sample.select(loadCharacter(argv[2]));
        for(int i=0;i<120;i++) sample.update({},0,i<60?.03f:.093f,1.f/60,0,0);
        cout<<"Character accepted"<<endl;
        return 0;
    }
    if(argc==2 && string(argv[1])=="--check-laguna") {
        checkLagunaView(loadWorld(lagunaLat,lagunaLon));
        return 0;
    }
    if(argc==2 && string(argv[1])=="--test") { testLobbyPlace(); testWeather(); testCutaway(); testClock(); testFacades(); testWorld(); testStream(); testWalker(); testEncounter(); testNavigation(); return 0; }
    if(argc==4 && string(argv[1])=="--weather") return checkWeather(stod(argv[2]),stod(argv[3]));
    if(argc==4 && string(argv[1])=="--check-stream") { checkStream(stod(argv[2]),stod(argv[3])); return 0; }
    if(argc==4 && string(argv[1])=="--fetch") {
        auto w=loadWorld(stod(argv[2]),stod(argv[3]));
        int parts=0,shapes=0,heights=0,holes=0,doors=0;
        for(auto& b:w.blocks) {
            parts+=b.part; shapes+=b.mappedShape; heights+=b.mappedHeight;
            holes+=int(b.holes.size()); doors+=int(b.entrances.size());
        }
        cout<<"Surveyed buildings "<<w.surveyedBuildings<<endl;
        cout<<"Parts "<<parts<<"   tagged roofs "<<shapes<<"   tagged heights "<<heights
            <<"   courtyards "<<holes<<"   mapped entrances "<<doors<<endl;
        auto& grid=w.terrain.grid;
        auto [low,high]=minmax_element(grid.begin(),grid.end());
        cout<<"Terrain "<<(w.terrain.available?"DEM":"flat")<<"   metres "<<*low+w.terrain.seaLevelOffset
            <<" to "<<*high+w.terrain.seaLevelOffset<<"   triangles "<<w.land.size()<<endl;
        cout<<"KartaView "<<w.sampleStatus<<"   samples "<<w.photoCredits.size()<<"   projected "<<w.photos.size()
            <<"   walls "<<hex<<w.masonry<<"   foliage "<<w.foliage<<dec<<endl;
        cout<<"Vision "<<w.visionStatus<<"   styled buildings "<<w.styledBuildings
            <<"   styled trees "<<w.styledTrees<<endl;
        cout<<w.source<<"   buildings "<<w.blocks.size()<<"   roads "<<w.roads.size()<<endl;
        return 0;
    }
    if(argc==3 && string(argv[1])=="--search") {
        for(auto& place:searchPlaces(argv[2]))
            cout<<place.name<<" | "<<place.detail<<" | "<<to_string(place.lat)<<", "<<to_string(place.lon)<<endl;
        return 0;
    }
    if(argc==2) {
        string command=argv[1];
        if(command=="--check-officers") return zombieGallery(false,true,false,true);
        if(command=="--preview-reactions") return zombieGallery(true,false,true);
        if(command=="--zombies" || command=="--preview-zombies" || command=="--check-zombies")
            return zombieGallery(command=="--preview-zombies",command=="--check-zombies");
    }
    bool benchmark=argc==2 && string(argv[1])=="--benchmark";
    bool gait=argc==2 && string(argv[1])=="--preview-gait";
    bool guardPreview=argc==2 && string(argv[1])=="--preview-guard";
    bool weaponPreview=argc==2 && string(argv[1])=="--preview-weapons";
    bool damagePreview=argc==2 && string(argv[1])=="--preview-damage";
    bool combat=damagePreview || guardPreview || weaponPreview || (argc==2 && string(argv[1])=="--preview-strikes");
    constexpr const char* moveNames[]={"Left punch","Right punch","Left high kick","Right high kick","Left stomp","Right stomp","Bat swing","Machete slash"};
    constexpr int moveFrames=32;
    int lastMove=-1;
    bool bloodPreview=argc==2 && string(argv[1])=="--preview-blood";
    bool checkBattle=argc==2 && string(argv[1])=="--check-battle";
    bool nightPreview=argc==3 && string(argv[1])=="--smoke" && string(argv[2])=="night";
    bool patrolPreview=nightPreview || (argc==3 && string(argv[1])=="--smoke" && string(argv[2])=="patrol");
    bool levelPreview=patrolPreview || (argc==3 && string(argv[1])=="--smoke" && string(argv[2])=="level");
    bool gunPreview=argc==3 && string(argv[1])=="--smoke" && string(argv[2])=="guns";
    bool smoke=benchmark || bloodPreview || checkBattle || combat || gait || (argc>=2 && string(argv[1])=="--smoke");
    bool checkLight=argc==2 && string(argv[1])=="--check-lighting";
    bool waterCheck=argc==2 && string(argv[1])=="--check-water";
    bool checkPhotos=argc==2 && string(argv[1])=="--check-facades";
    bool check=checkPhotos || waterCheck || checkLight || (argc==2 && string(argv[1])=="--check-layers");
    SetConfigFlags(FLAG_MSAA_4X_HINT|FLAG_WINDOW_RESIZABLE|((smoke || check)?FLAG_WINDOW_HIDDEN:0));
    InitWindow(1280,800,"MapWalker " MAPWALKER_VERSION);
    if(!IsWindowReady()) return 1;
    if(check) {
        int result=checkPhotos?checkFacades():waterCheck?checkWater():checkLight?checkLighting():checkLayers();
        CloseWindow();
        return result;
    }
    SetWindowMinSize(800,600);
    if(!benchmark) SetTargetFPS(60);
    SetExitKey(KEY_NULL);
#ifdef _WIN32
    if(smoke && argc==3 && string(argv[2])=="update") {
        updatePrompt({"1.7.0","",80000000},true);
        CloseWindow();
        return 0;
    }
    atomic<bool> cancelCheck{false};
    future<updates::Release> offer;
    if(!smoke) offer=async(launch::async,updates::check,ref(cancelCheck));
#endif
    bool loadingPreview=argc==3 && string(argv[1])=="--smoke" && string(argv[2])=="loading";
    bool defaultPreview=argc==3 && string(argv[1])=="--smoke" && string(argv[2])=="default";
    bool libraryPreview=argc==3 && string(argv[1])=="--smoke" && string(argv[2])=="library";
    RoomMenu room;
    if(smoke) room.plazaHome={};
    if(libraryPreview) room.server="http://127.0.0.1:8787";
    string message;
    auto startup=[&] {
        atomic<bool> offline{loadingPreview};
        atomic<MapStage> progress{MapStage::Cache};
        auto task=async(launch::async,[&] {
            if(!offline) {
                streamCancel=&offline;
                try {
                    World district=loadWorld(room.plazaHome.lat,room.plazaHome.lon,&progress);
                    streamCancel=nullptr;
                    if(!offline) return district;
                } catch(const exception& e) {
                    streamCancel=nullptr;
                    TraceLog(LOG_WARNING,"Public lobby map unavailable: %s",e.what());
                }
            }
            progress=MapStage::Start;
            return demo();
        });
        double start=GetTime();
        do {
            if(IsKeyPressed(KEY_ESCAPE)) offline=true;
            BeginDrawing();
            ClearBackground({18,35,45,255});
            auto status=offline?MapStage::Start:progress.load();
            loadingPanel(GetScreenWidth()/2,GetScreenHeight()/2,status==MapStage::Start?"":room.plazaHome.name(),status,GetTime()-start,true);
            EndDrawing();
            if(WindowShouldClose()) { offline=true; break; }
        } while(task.wait_for(chrono::seconds(0))!=future_status::ready);
        if(!offline && progress==MapStage::Start) message="Lobby map unavailable. Loaded the offline district.";
        return task.get();
    };
    World world=(!smoke || loadingPreview || defaultPreview || libraryPreview)?startup():demo();
    if(loadingPreview) TakeScreenshot("startup.png");
    Point player=world.spawn;
    float yaw=.58f,zoom=22,previousZoom=22;
    if(world.cathedralView) { yaw=lagunaYaw; zoom=previousZoom=lagunaZoom; }
    Walker walker;
    bool menu=!benchmark;
    SurvivorPicker picker;
    string preview=smoke && argc==3?argv[2]:"";
    bool reloadEyes=preview=="reload-fps";
    bool reloadPreview=preview=="reload" || reloadEyes;
    bool ammoPreview=preview=="ammo";
    bool packPreview=preview=="packs" || ammoPreview;
    bool projectiles=preview=="projectiles";
    bool partyPreview=preview=="party";
    bool plazaPreview=preview=="plaza" || partyPreview;
    bool socialPreview=preview=="social" || plazaPreview;
    bool coopPreview=preview=="coop" || preview=="coop-default" || socialPreview;
    bool minimiPreview=preview=="minimi";
    bool eyePreview=preview=="firstperson";
    bool snowPreview=preview=="snow";
    bool tracksPreview=preview=="footprints";
    bool weatherPreview=preview=="weather" || snowPreview || tracksPreview;
    bool harbourPreview=preview=="harbour";
    bool firstPerson=eyePreview || reloadEyes,captured=false;
    MouseLook mouse;
    Survivor previewCharacter=Survivor::Count;
    // --smoke flux already exercises the in-world player.
    for(int i=int(Survivor::Flux)+1;i<int(Survivor::Count);i++)
        if(preview==TextToLower(survivorName(Survivor(i)))) previewCharacter=Survivor(i);
    bool previewRoster=preview=="roster" || previewCharacter!=Survivor::Count;
    if(previewRoster) picker.open(preview=="roster"?Survivor::Helix:previewCharacter);
    if(smoke && argc>=4) {
        world=loadWorld(stod(argv[2]),stod(argv[3]));
        player=world.spawn;
        menu=false;
        zoom=argc>=6?stof(argv[5]):115;
        if(argc>=5) yaw=stof(argv[4]);
    }
    string field;
    vector<Place> matches;
    future<vector<Place>> lookup;
    int selected=0;
    if(weatherPreview) {
        menu=false;
        player={0,-4};
        mouse.face({0,1});
        mouse.pitch=.13f;
    } else if(harbourPreview) {
        world=loadWorld(28.467531,-16.246993);
        player={185,110};
        menu=false;
        firstPerson=true;
        mouse.face({1,.15f});
        mouse.pitch=-.18f;
        zoom=155;
        yaw=-PI/2;
    } else if(eyePreview) {
        menu=false;
        player={0,-4};
        mouse.face({0,1});
        walker.equip(Weapon::Minimi);
    } else if(minimiPreview) {
        menu=false;
        player={0,-4};
        zoom=2.6f;
        yaw=-PI/2;
        walker.equip(Weapon::Minimi);
    } else if(projectiles) {
        menu=false;
        player={0,-4};
        zoom=8;
        yaw=-PI/2;
    } else if(bloodPreview) {
        menu=false;
        player={};
        zoom=5.5f;
        yaw=-PI/2;
    } else if(checkBattle) {
        menu=false;
        zoom=5.9f;
        yaw=2.58f;
    } else if(levelPreview) {
        menu=false;
        if(patrolPreview) zoom=64;
    } else if(gunPreview || reloadPreview) {
        if(reloadEyes) mouse.face({0,1});
        menu=false;
        zoom=2.9f;
        yaw=-1.17f;
    } else if(packPreview) {
        menu=false;
        zoom=12.f;
        yaw=0;
    } else if(combat) {
        player={0,0};
        zoom=2.92f;
        menu=false;
    } else if(gait) {
        player={0,-6};
        zoom=3.15f;
        yaw=-1.25f;
        menu=false;
    } else if(smoke && argc==3 && (string(argv[2])=="flux" || string(argv[2])=="bat" || string(argv[2])=="machete")) {
        if(string(argv[2])!="flux") {
            walker.equip(string(argv[2])=="bat"?Weapon::BaseballBat:Weapon::Machete);
            yaw=-1.15f;
        }
        player=walker.weapon()==Weapon::None?Point{21,-17}:Point{};
        zoom=2.8f;
        menu=false;
    } else if(smoke && argc==3 && string(argv[2])=="scenery") {
        world=World{};
        world.source="Scenery preview";
        world.roads.push_back({{{-100,0},{100,0}},6});
        addArea(world.parks,{{-40,3},{40,3},{40,22},{-40,22}});
        CrownType forms[]={CrownType::Palm,CrownType::Pine,CrownType::Column,CrownType::Round};
        Front fronts[]={Front::Bay,Front::Brick,Front::Ornate,Front::Balcony};
        for(int i=0;i<4;i++) {
            float x=(i-1.5f)*11;
            world.trees.push_back({{x,6},9,unsigned(117*i),forms[i]==CrownType::Pine,forms[i]});
            demoBuilding(world,{{x-5,-16},{x+5,-16},{x+5,-6},{x-5,-6}},10);
            auto& b=world.blocks.back();
            b.allowPhotoStyle=true;
            adaptBuilding(b,fronts[i]);
        }
        buildLand(world);
        yaw=.12f; zoom=31; menu=false;
    } else if(preview=="alley") {
        // Aim through the four-metre gap between two foreground buildings.
        player={25,5};
        yaw=0;
        zoom=22;
        menu=false;
    } else if(smoke && argc==3 && string(argv[2])=="pond") {
        player={21,-17};
        yaw=.25f;
        zoom=37;
        menu=false;
    } else if(defaultPreview) {
        if(world.cathedralView) checkLagunaView(world);
        menu=false;
    } else if(smoke && !previewRoster && !loadingPreview && !coopPreview && !libraryPreview && argc==3 && string(argv[2])!="edge") {
        field=argv[2];
        matches=searchPlaces(field);
    }
    MapStream stream(move(world));
    if(harbourPreview) {
        stream.update(player,0);
        while(stream.busy()) {
            WaitTime(.002);
            stream.update(player,0,true);
        }
        if(!stream.sections().count({1,0}) || !stream.canEnter(player) ||
           stream.canEnter({220,110}) || stream.canEnter({270,110}))
            throw runtime_error("Santa Cruz harbour or eastern water section unavailable");
        Point edge=player;
        stream.advance(edge,{40,0});
        if(edge.x<190 || edge.x>200) throw runtime_error("Incorrect quay collision");
    }
    auto battle=make_unique<Encounter>();
    auto& encounter=*battle;
    bool live=!smoke || libraryPreview || checkBattle || bloodPreview || levelPreview || projectiles || minimiPreview || eyePreview || coopPreview;
    if(projectiles || minimiPreview || eyePreview) encounter.setupProjectilePreview();
    if(tracksPreview) {
        encounter.setupProjectilePreview();
        encounter.rebase({1,-1});
        for(int i=0;i<=60;++i) {
            player={-1,3-.1f*i};
            if(i) encounter.rebase({0,-.1f});
            encounter.trackSnow(player,{},1,0);
        }
        encounter.prepare(player,20);
    }
    if(levelPreview) encounter.beginLevel(stream,player);
    if(patrolPreview)
        for(int i=0;i<200;i++) encounter.update(stream,player,walker,.05f);
    Point previewCrate{};
    if(ammoPreview) previewCrate=encounter.setupAmmoPreview(player,walker);
    else if(packPreview) encounter.placePacks(stream,player,true);
    if(checkBattle) {
        encounter.setupBattleCheck();
        for(float view:{2.8f,6.f,55.f,180.f}) for(float angle:{-.9f,0.f,1.6f}) {
            auto camera=cameraAt(player,{sinf(angle),cosf(angle)},view);
            Vector2 cursor{435,525};
            auto p=pickGround(stream,GetScreenToWorldRay(cursor,camera));
            if(!p) throw runtime_error("No terrain beneath test cursor");
            Vector2 projected=GetWorldToScreen(at(*p,stream.height(*p)),camera);
            if(hypotf(cursor.x-projected.x,cursor.y-projected.y)>1)
                throw runtime_error("Cursor projection drift");
        }
    }
    Online online;
    auto restart=[&]() {
        walker.restart();
        encounter.reset();
        lastMove=-1;
        if(stream.canEnter(stream.active().spawn)) player=stream.active().spawn;
        if(!online.lobby) encounter.beginLevel(stream,player);
    };
    if(smoke && ((argc==3 && string(argv[2])=="edge") || argc==8)) {
        player={248,argc==8?stof(argv[7]):0.f};
        menu=false;
        stream.update(player,0);
        while(stream.busy()) {
            WaitTime(.002);
            stream.update(player,0,true);
        }
        if(stream.sections().size()<2) throw runtime_error("Could not load neighbouring section");
        stream.advance(player,{4,0});
    }
    // The future joins its worker before the shared stage is destroyed.
    atomic<MapStage> stage{MapStage::Cache};
    future<World> job;
    Voice voice;
    bool wasPartyVoice=false,releaseTalk=false;
    bool sound=smoke && preview=="sound",previousMenu=false;
    auto toggleSound=[&] {
        if(sound) voice.save();
        voice.stop();
        if(!sound) previousMenu=menu;
        sound=!sound;
        menu=sound || previousMenu;
    };
    bool soloGame=false;
    auto cabinet=library::cabinet(stream);
    if(!smoke || libraryPreview) {
        online.lobby=true;
        if(stream.active().geographic) room.visit(online);
        else { room.notice=message; menu=false; }
    }
    if(coopPreview) {
        room.open=true;
        if(preview=="coop" || socialPreview) room.server="http://127.0.0.1:8787";
        if(socialPreview) room.home={};
        if(auto invite=getenv("MAPWALKER_TEST_CODE")) {
            room.invite=invite;
            walker.select(Survivor::Vex);
        }
        zoom=6;
    }
    auto leaveRoom=[&](string reason) {
        bool publicSession=online.plaza || online.plazaGame;
        bool rejoin=online.plazaGame && (!smoke || partyPreview);
        online.leave(encounter);
        online.lobby=true;
        restart();
        room.notice=move(reason);
        room.libraryOpen=publicSession;
        if(publicSession) zoom=previousZoom=10;
        room.open=true;
        menu=!publicSession;
        if(rejoin) { room.visit(online); menu=true; }
    };
    auto enterRoom=[&] {
        online.begin(stream,player,encounter);
        if(online.plazaGame && online.host()) online.running=true;
        if(online.lobby) zoom=previousZoom=10;
        if(online.plaza) menu=false;
    };
    string destination;
    double loadStart=0;
    auto beginLoad=[&](string name,MapStage first) {
        message.clear();
        stream.stop();
        destination=move(name);
        loadStart=GetTime();
        stage=first;
    };
    auto request=[&](string name,double lat,double lon) {
        beginLoad(move(name),MapStage::Cache);
        job=async(launch::async,loadWorld,lat,lon,&stage);
    };
    Daylight lighting;
    PhotoLayer photos;
    bool lit=lighting.init();
    if(!lit) TraceLog(LOG_WARNING,"Daylight unavailable, using unlit geometry");
    GameClock gameClock(nightPreview?22*60:9*60);
    Weather weather;
    Atmosphere air;
    Snowpack snowpack;
    Vector2 windTravel{};
    bool localTime=true;
    float previewAngle=smoke && argc>=7?stof(argv[6]):-0.85f;
    int frames=0;
    int partyFrames=0;
    constexpr int warmup=6,samples=36,period=warmup+samples;
    double started=0,shadowSeconds=0,sceneSeconds=0;
    const char* views[]={"street","pond","overview"};
    while(!WindowShouldClose()) {
        if(picker.active) {
            picker.frame(walker);
            if(previewRoster) {
                if(previewCharacter!=Survivor::Count) {
                    TakeScreenshot((preview+".png").c_str());
                    break;
                }
                TakeScreenshot("roster.png");
                picker.lineup();
                TakeScreenshot("lineup.png");
                break;
            }
            continue;
        }
#ifdef _WIN32
        if(menu && !sound && !room.open && !online.busy() && !job.valid() && !lookup.valid() &&
           offer.valid() && offer.wait_for(chrono::seconds(0))==future_status::ready) {
            try {
                auto release=offer.get();
                if(!release.version.empty()) {
                    if(updatePrompt(release)) break;
                    continue;
                }
            } catch(const exception& e) { TraceLog(LOG_WARNING,"Update check skipped: %s",e.what()); }
        }
#endif
        if(job.valid() && job.wait_for(chrono::seconds(0))==future_status::ready) {
            try {
                stream.reset(job.get());
                cabinet=library::cabinet(stream);
                snowpack={};
                air={};
                restart();
                if(!stream.active().geographic) { yaw=.58f; zoom=22; }
                if(stream.active().santaCruzView) { yaw=2.94f; zoom=113; }
                if(stream.active().cathedralView) { yaw=lagunaYaw; zoom=lagunaZoom; }
                if(stream.active().concepcionView) { yaw=concepcionYaw; zoom=concepcionZoom; }
                if(online.busy()) enterRoom();
                else menu=!smoke && online.lobby && stream.active().geographic;
            }
            catch(const exception& e) {
                if(online.busy()) leaveRoom(e.what());
                else { message=e.what(); menu=true; }
            }
        }
        if(lookup.valid() && lookup.wait_for(chrono::seconds(0))==future_status::ready) {
            try {
                matches=lookup.get();
                if(matches.empty()) message="No matches. Add a city or country and try again.";
            } catch(const exception& e) { message=e.what(); }
        }
        if(online.busy() && !job.valid()) {
            try {
                bool wasRunning=online.running;
                online.poll(encounter,gameClock);
                if(!online.ready && (online.host() || online.offered || (online.plaza && online.connected()))) {
                    const auto& current=stream.active();
                    if(online.plaza && !room.plazaHome.matches(current)) {
                        request(room.plazaHome.name(),room.plazaHome.lat,room.plazaHome.lon);
                    } else if(online.host() && online.lobby && !room.home.matches(current)) {
                        if(room.home.geographic) request(room.home.name(),room.home.lat,room.home.lon);
                        else {
                            beginLoad("Offline district",MapStage::Geometry);
                            job=async(launch::async,demo);
                        }
                    } else if(!online.host() && online.geographic &&
                       (!current.geographic || current.latitude!=online.latitude || current.longitude!=online.longitude)) {
                        request("Host's district",online.latitude,online.longitude);
                    } else if(!online.host() && !online.geographic && current.geographic) {
                        beginLoad("Offline district",MapStage::Geometry);
                        job=async(launch::async,demo);
                    } else {
                        stream.stop();
                        restart();
                        enterRoom();
                    }
                    menu=!online.running;
                }
                if(!wasRunning && online.running && !online.host()) menu=false;
            } catch(const exception& e) { leaveRoom(e.what()); }
        }
        if(coopPreview) {
            if(!room.notice.empty()) throw runtime_error(room.notice);
            if(GetTime()>25) throw runtime_error("Co-op preview timed out");
            if(socialPreview && !plazaPreview && online.running && online.count()>1) menu=false;
            if(online.host() && online.ready && online.count()>1 && !online.running) {
                online.running=true;
                menu=false;
            }
        }
        if(sound) menu=true;
        if((IsKeyPressed(KEY_F8) && !job.valid() && !lookup.valid()) ||
           (sound && IsKeyPressed(KEY_ESCAPE))) toggleSound();
        else if(IsKeyPressed(KEY_ESCAPE)) {
            if(room.open && !online.busy() && !room.libraryOpen) room.open=false;
            else if(!online.busy() || online.running) menu=!menu;
        }
        else if(!sound && online.lobby && (online.plaza || !online.busy()) &&
                (!menu || (room.open && room.libraryOpen)) && IsKeyPressed(KEY_L) &&
                !job.valid() && (!online.busy() || online.ready)) {
            room.open=room.libraryOpen=true;
            menu=!menu;
        }
        else if(!menu && IsKeyPressed(KEY_M)) {
            if(online.lobby && !online.busy()) room.open=room.libraryOpen=true;
            menu=true;
            while(GetCharPressed()) {} // Don't insert the shortcut into the query.
        }
        if(!menu && (encounter.dead() || encounter.won()) && IsKeyPressed(KEY_R) &&
           (!online.busy() || online.host())) {
            restart();
            if(online.host()) { ++online.round; online.begin(stream,player,encounter); }
        }
        int view=frames/period;
        if(benchmark) {
            zoom=view==0?22.f:view==1?37.f:150.f;
            player=view==1?Point{21,-17}:Point{};
            yaw=view==1?.25f:.58f;
            if(frames%period==warmup) {
                started=GetTime();
                shadowSeconds=sceneSeconds=0;
            }
        }
        float frameTime=reloadPreview?1.f/24:(projectiles || minimiPreview || eyePreview)?1.f/60:(benchmark || bloodPreview || checkBattle || combat || gait)?1.f/30:GetFrameTime();
        float dt=min(frameTime,.05f);
        bool playing=!smoke && !menu && !encounter.dead() && !encounter.won() && IsWindowFocused();
        if(playing && IsKeyPressed(KEY_V)) {
            firstPerson=!firstPerson;
            if(firstPerson) mouse.face(walker.facing());
        }
        bool eyesActive=firstPerson && !encounter.dead() && !encounter.won();
        bool capture=playing && eyesActive;
        if(capture!=captured) {
            if(capture) DisableCursor();
            else EnableCursor();
            captured=capture;
        } else if(captured) mouse.turn(GetMouseDelta());
        if(!menu && !eyesActive) {
            yaw+=(IsKeyDown(KEY_E)-IsKeyDown(KEY_Q))*dt*1.8f;
            if(IsKeyPressed(KEY_C)) {
                if(zoom<10) zoom=previousZoom;
                else { previousZoom=zoom; zoom=3.2f; }
            }
            zoom=clamp(zoom*powf(.88f,GetMouseWheelMove()),2.8f,180.f);
        }
        Point back=eyesActive?mouse.back():Point{sin(yaw),cos(yaw)};
        if(playing) {
            int forward=IsKeyPressed(KEY_RIGHT_BRACKET) || IsKeyDown(KEY_RIGHT_BRACKET);
            int backward=IsKeyPressed(KEY_LEFT_BRACKET) || IsKeyDown(KEY_LEFT_BRACKET);
            if(!online.busy() || online.host() || online.plaza) {
                if(forward || backward) localTime=false;
                if(IsKeyPressed(KEY_F9)) localTime=true;
                gameClock.update(frameTime,forward-backward);
            }
        }
        if(playing && !online.lobby) {
            if(IsKeyPressed(KEY_F)) {
                if(online.ready && !online.host()) online.collect(encounter,stream,player);
                else encounter.collect(stream,player,walker);
            }
            for(int i=0;i<int(Weapon::Count);i++)
                if(IsKeyPressed(KEY_ONE+i) && encounter.owns(Weapon(i))) walker.equip(Weapon(i));
            if(IsKeyPressed(KEY_R) && walker.ranged()) {
                if(online.ready && !online.host()) online.reload();
                else encounter.reload(walker);
            }
        }
        if(gunPreview) walker.equip(Weapon(int(Weapon::Pistol)+frames));
        Vector2 pixel=GetMousePosition();
        Point look{};
        int hovered=-1;
        if(eyesActive) {
            look=back*(-1);
            if(!walker.ranged() && playing) {
                auto sight=mouse.view(player,stream.height(player),walker.stature()).sight;
                hovered=encounter.hover(stream,sight);
            }
        } else if(playing) {
            Ray ray=GetScreenToWorldRay(pixel,streetCamera(stream.active(),player,back,zoom,stream.height(player)));
            hovered=encounter.hover(stream,ray);
            auto goal=pickGround(stream,ray);
            if(hovered>=0) goal=encounter.position(hovered);
            if(goal) {
                look=*goal-player;
            } else {
                // Aim beyond an unloaded edge without sending Flux into the void.
                float t=(stream.height(player)-ray.position.y)/ray.direction.y;
                look={ray.position.x+t*ray.direction.x-player.x,ray.position.z+t*ray.direction.z-player.z};
            }
            if(length(look)<.025f) look=walker.facing();
        }
        if(eyePreview) {
            if(frames==3) lastMove=int(encounter.fight(walker,stream,player));
        } else if(minimiPreview) {
            look={0,8};
            bool firing=(frames>=18 && frames<48) || (frames>=78 && frames<120);
            if(firing && !walker.attacking()) encounter.fight(walker,stream,player,-1,8);
        } else if(projectiles) {
            look={0,8};
            if(frames==6 || frames==38 || frames==100) {
                walker.equip(frames==6?Weapon::Pistol:frames==38?Weapon::Shotgun:Weapon::Launcher);
                walker.aim(look);
                lastMove=int(encounter.fight(walker,stream,player,-1,frames==100?3.6f:8.f));
            }
        } else if(bloodPreview) {
            if(frames==0 || frames==90) {
                walker=Walker{};
                encounter.setupBloodPreview(frames==90);
            }
            if(frames==0) {
                lastMove=int(Strike::RightKick);
                walker.attack(Strike::RightKick);
            }
        } else if(damagePreview) {
            yaw=-1.15f;
            zoom=3.5f;
            if(frames==10) walker.takeHit({1,1},false,false);
            if(frames==40) walker.takeHit({-1,-1},false,false);
            if(frames==70) walker.takeHit({1,1},true,false);
            if(frames==100) walker.takeHit({-1,1},false,true);
        } else if(guardPreview) {
            yaw=-.66f;
            if(frames==12 || frames==84) {
                lastMove=frames==12?0:3;
                walker.attack(Strike(lastMove));
            }
        } else if(weaponPreview) {
            int clip=frames/moveFrames;
            yaw=-1.15f;
            zoom=3.85f;
            walker.equip(clip%2?Weapon::Machete:Weapon::BaseballBat);
            if(frames%moveFrames==2) lastMove=int(walker.fightEnemy({0,1},clip>=2));
        } else if(combat) {
            lastMove=frames/moveFrames;
            yaw=lastMove%2?-1.07f:1.07f;
            if(frames%moveFrames==2) walker.attack(Strike(lastMove));
        } else if((playing && !online.lobby && (captured || IsCursorOnScreen()) && !walker.attacking() &&
                   !encounter.empty(walker.weapon()) && !encounter.reloading() &&
                   (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
                    (walker.automatic() && IsMouseButtonDown(MOUSE_BUTTON_LEFT)))) ||
                  (checkBattle && frames==24)) {
            if(length(look)>0) walker.aim(look);
            lastMove=int(encounter.fight(walker,stream,player,hovered,length(look)));
            if(online.ready) online.attack(walker,length(look));
        }
        if(combat) back={sin(yaw),cos(yaw)};
        Point moved{};
        if((playing || gait) && (!walker.attacking() || (eyesActive && walker.ranged()))) {
            Point d=movementStep(back,float(IsKeyDown(KEY_D)-IsKeyDown(KEY_A)),
                                 float(IsKeyDown(KEY_W)-IsKeyDown(KEY_S)),
                                 IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT),dt);
            if(gait) {
                Point direction=frames<120?Point{0,1}:frames<140?Point{1,0}:Point{};
                d=direction*(dt*(frames>=66?Walker::runSpeed:Walker::walkSpeed));
            }
            if(length(d)>0) {
                // Room coordinates stay relative to the selected section on every client.
                if(online.ready) {
                    if(abs(player.x+d.x)>=limit-.1f) d.x=0;
                    if(abs(player.z+d.z)>=limit-.1f) d.z=0;
                }
                Point before=player,origin=stream.origin();
                bool cabinetBlocks=online.lobby && (online.plaza || !online.busy()) && cabinet &&
                    length(player+d-*cabinet)<.84f && length(player+d-*cabinet)<length(player-*cabinet);
                if(!cabinetBlocks && !encounter.blocked(player,player+d)) stream.advance(player,d);
                Point shift=origin-stream.origin();
                if(shift.x || shift.z) cabinet=library::cabinet(stream);
                encounter.rebase(shift);
                moved=player-before-shift;
            }
        }
        stream.update(player,GetTime(),menu || job.valid() || online.busy() || harbourPreview);
        photos.update(stream);
        const World& scene=stream.active();
        double lat=scene.latitude-player.z/111320.;
        double lon=scene.geographic?scene.longitude+player.x/(111320.*scene.scale):0;
        WeatherReport report;
        float freshSnow=0;
        if(!smoke && scene.geographic && (!menu || online.running)) {
            report=weather.update(lat,lon,GetTime());
            if(localTime && report.sunrise>=0 && (!online.busy() || online.host() || online.plaza))
                gameClock=GameClock(report.localMinute(std::time(nullptr)));
            air.approach(report.air,frameTime);
            freshSnow=snowpack.update(report,frameTime);
        } else if(!scene.geographic) air={};
        windTravel.x+=air.windX*frameTime;
        windTravel.y+=air.windZ*frameTime;
        if(tracksPreview) {
            snowpack={1,1};
            report.celsius=-4;
            report.air.snow=frames?.5f:0;
            air=report.air;
            freshSnow=snowpack.update(report,15);
        } else if(snowPreview) {
            // Skip ahead between captures, keeping the same overhead view.
            static constexpr float elapsed[]={0,55,105,120,75,110};
            report.air.clouds=.7f;
            report.air.snow=frames<3?.5f:0;
            report.celsius=frames<4?-3.f:4.f;
            air=report.air;
            snowpack.update(report,elapsed[frames]);
        } else if(weatherPreview) {
            static constexpr Atmosphere samples[]={{},{.68f},{1,.9f,0,.3f,5,2},{.95f,0,.8f,.4f,2,1},{.9f,0,0,.94f}};
            air=samples[frames<10?frames/2:frames<12?1:2];
            snowpack=air.snow>0?Snowpack{.85f,.72f}:Snowpack{};
            firstPerson=frames%2==0;
            eyesActive=firstPerson;
            windTravel={air.windX*3,air.windZ*3};
        }
        Point offset=stream.origin();
        lighting.origin={offset.x,scene.terrain.seaLevelOffset,offset.z};
        float elevation=stream.height(player);
        float slopeX=stream.height(player+Point{.5f,0})-stream.height(player-Point{.5f,0});
        float slopeZ=stream.height(player+Point{0,.5f})-stream.height(player-Point{0,.5f});
        FirstPersonView eyeView{};
        if(eyesActive) eyeView=mouse.view(player,elevation,walker.stature());
        const auto* eyes=eyesActive?&eyeView:nullptr;
        float sceneZoom=eyes?65.f:zoom;
        bool simulating=live && (!menu || online.running);
        if(simulating && !online.lobby) encounter.updateReload(walker,dt);
        if(reloadPreview) {
            int index=reloadEyes?frames:frames/84;
            auto gun=Weapon(int(Weapon::Pistol)+index);
            walker.equip(gun);
            walker.select(Survivor(1+index));
            look={0,1};
            walker.aim(look);
            walker.poseReload(reloadEyes?.48f:clamp((frames%84-6)/24.f/feeds[int(gun)].seconds,0.f,1.f));
        }
        walker.update(at(player,elevation),moved.x,moved.z,live && !simulating?0:frameTime,slopeX,slopeZ,look,eyesActive);
        if(simulating) {
            if(online.running) online.animate(encounter,stream,walker,dt);
            if(!online.lobby && (!online.ready || online.host())) encounter.update(stream,player,walker,dt,eyes);
            // Host-side first-person shots can target zombies near a distant teammate.
            if(!online.lobby) encounter.prepare(player,online.host()?3*limit:drawRadius(sceneZoom));
        }
        const auto& tracks=encounter.trackSnow(player,offset,snowpack.ground,freshSnow);
        if(online.ready) {
            try { online.publish(encounter,gameClock,walker,player,mouse,eyesActive); }
            catch(const exception& e) { leaveRoom(e.what()); continue; }
        }
        bool listen=(online.running || online.plazaGame) && online.voiceAvailable() && !sound;
        if(online.partyVoice()!=wasPartyVoice) {
            if(!sound && !smoke) voice.stop();
            wasPartyVoice=online.partyVoice();
            releaseTalk=IsKeyDown(KEY_T);
        }
        if(!IsKeyDown(KEY_T)) releaseTalk=false;
        bool voiceFocus=playing || (online.publicVoice() && IsWindowFocused() && !job.valid());
        bool talk=listen && !releaseTalk && voiceFocus && voice.gain>0 && voice.mode!=Voice::Muted &&
                  ((!online.publicVoice() && voice.mode==Voice::Open) || IsKeyDown(KEY_T));
        auto microphone=voice.capture(sound && !smoke,talk);
        array<string,4> streams;
        if(online.voiceAvailable()) streams=online.audio(microphone);
        if(!smoke) voice.play(sound,listen,streams,online.distances(player));
        Camera3D cam=eyes?eyes->camera:streetCamera(scene,player,back,zoom,elevation);
        if(reloadPreview && !reloadEyes) {
            cam={{player.x+1.8f,elevation+2.15f,player.z+1.45f},
                 {player.x,elevation+1.45f,player.z+.24f},{0,1,0},1.48f,CAMERA_ORTHOGRAPHIC};
        }
        if(ammoPreview) {
            Point p=previewCrate;
            float y=stream.height(p);
            cam={{p.x+.85f,y+1.1f,p.z+1.7f},{p.x,y+.26f,p.z},{0,1,0},1.05f,CAMERA_ORTHOGRAPHIC};
        }
        if(projectiles) cam={{-10,5,-2},{0,1,0},{0,1,0},6.8f,CAMERA_ORTHOGRAPHIC};
        if(tracksPreview) cam={{0,18,7},{0,0,0},{0,1,0},7.6f,CAMERA_ORTHOGRAPHIC};
        if(minimiPreview) {
            float angle=1.21f*cosf(PI*frames/149.f);
            cam={{5*sinf(angle),2.6f,-3.65f+5*cosf(angle)},{0,1.28f,-3.65f},{0,1,0},1.92f,CAMERA_ORTHOGRAPHIC};
        }
        int width=GetScreenWidth(),height=GetScreenHeight();
        BeginDrawing();
        SkyLight sky=report.sunrise>=0?report.sky(gameClock.minuteOfDay()):gameClock.sky();
        if(smoke && !levelPreview) sky={previewAngle,1.24f,1,0};
        if(weatherPreview && frames>=10) sky=GameClock(frames<12?1080:1320).sky();
        Color horizon=skyHorizon(sky,air);
        double renderStart=benchmark?GetTime():0;
        if(lit) {
            lighting.setSky(sky);
            lighting.updateTracks(tracks,player+offset);
            lighting.setWeather(air,cam,windTravel,horizon,snowpack);
            lighting.beginShadow(player,sceneZoom,sky.angle,elevation,sky.slope);
            render(stream,player,back,walker,encounter,photos,sceneZoom,true,false,eyes);
            lighting.endShadow();
            if(benchmark) shadowSeconds+=GetTime()-renderStart;
            float range=sceneZoom*hypotf(float(width)/height,1.32f)*.5f;
            float nearest=range+1,waterLevel=0;
            for(auto& [key,section]:stream.sections()) {
                Point local=player-stream.offset(key);
                for(auto& a:section.water) {
                    float dist=max({0.f,a.lo.x-local.x,local.x-a.hi.x,a.lo.z-local.z,local.z-a.hi.z});
                    if(dist<nearest) {
                        nearest=dist;
                        waterLevel=a.height+section.terrain.seaLevelOffset-scene.terrain.seaLevelOffset;
                    }
                }
            }
            if(nearest<=range && lighting.beginReflection(cam,waterLevel)) {
                render(stream,player,back,walker,encounter,photos,sceneZoom,false,true,eyes);
                lighting.endReflection();
            }
        }
        ClearBackground(horizon);
        if(lit && (weatherPreview || !report.label.empty())) lighting.drawSky(cam);
        BeginMode3D(cam);
        if(lit) lighting.beginScene(benchmark?3.f:float(GetTime()));
        render(stream,player,back,walker,encounter,photos,sceneZoom,false,false,eyes);
        if(lit) lighting.endScene();
        encounter.drawShots(stream,cam);
        bool inLibraryWorld=online.lobby && (online.plaza || !online.busy());
        if(inLibraryWorld && cabinet && length(*cabinet-player)<45)
            library::drawCabinet(*cabinet,stream.height(*cabinet),scene.spawn);
        drawPrecipitation(cam,air,lighting.origin,windTravel,weatherPreview?3.f:float(GetTime()),sky.daylight);
        EndMode3D();
        if(weatherPreview) {
            EndDrawing();
            TakeScreenshot(TextFormat(tracksPreview?"footprints-%i.png":snowPreview?"snow-%i.png":"weather-%i.png",frames));
            if(++frames==(tracksPreview?3:snowPreview?6:14)) break;
            continue;
        }
        if(reloadPreview) {
            DrawText(weaponNames[int(walker.weapon())],28,28,30,paper);
            EndDrawing();
            TakeScreenshot(TextFormat(reloadEyes?"view%03d.png":"reload%03d.png",frames));
            if(++frames==(reloadEyes?6:504)) break;
            continue;
        }
        if(!lit) DrawRectangle(0,0,width,height,Fade({6,15,45,255},.66f*(1-sky.daylight)));
        if(benchmark) sceneSeconds+=GetTime()-renderStart;
        if(minimiPreview) {
            EndDrawing();
            TakeScreenshot(TextFormat("minimi%03i.png",frames));
            if(++frames==150) break;
            continue;
        }
        if(projectiles) {
            EndDrawing();
            TakeScreenshot(TextFormat("projectile%03i.png",frames));
            if(++frames==216) break;
            continue;
        }
        DrawRectangle(18,18,385,69,ink);
        DrawText("MAPWALKER",34,29,22,mint);
        if(scene.geographic) {
            DrawText(TextFormat("%.6f, %.6f",lat,lon),34,58,16,paper);
            if(!smoke && !menu) {
                const auto& label=report.label;
                if(!label.empty()) {
                    int size=MeasureText(label.c_str(),17)>190?14:17;
                    DrawText(label.c_str(),387-MeasureText(label.c_str(),size),31,size,paper);
                    DrawText("OpenWeather",387-MeasureText("OpenWeather",13),59,13,mint);
                }
            }
            DrawRectangle(18,87,385,28,ink);
            const char* info=scene.terrain.available?
                TextFormat("%.1f m   /   Mapzen terrain",scene.terrain.seaLevelOffset+elevation):
                "Elevation unavailable   /   Flat map";
            DrawText(info,34,89,16,mint);
            photos.hud(scene);
        } else DrawText(scene.source.c_str(),34,58,16,paper);
        if(!stream.status.empty()) {
            DrawRectangle(18,121,385,32,ink);
            DrawText(stream.status.c_str(),34,129,16,mint);
        }
        if(!menu && !gait && !damagePreview && !online.lobby) {
            bool showMove=(combat && !guardPreview) || walker.attacking();
            bool all=smoke && !levelPreview && !packPreview;
            int count=0;
            for(int i=0;i<int(Weapon::Count);i++) if(all || encounter.owns(Weapon(i))) ++count;
            int panel=showMove?77:45+21*((count+1)/2);
            DrawRectangle(width-242,18,224,panel+(walker.ranged()?34:0),ink);
            if(walker.ranged()) {
                int left=encounter.loaded(walker.weapon()),maxAmmo=feeds[int(walker.weapon())].capacity;
                Color color=!left?Color{255,112,88,255}:left*4<=maxAmmo?ORANGE:mint;
                int y=18+panel;
                DrawText(TextFormat("%d / %d",left,maxAmmo),width-226,y,17,color);
                DrawText(TextFormat("%s %d",online.ready?"Team":"Reserve",encounter.ammo(walker.weapon())),
                         width-133,y,16,paper);
                DrawRectangle(width-226,y+22,192,4,{65,83,88,255});
                if(encounter.reloading()) DrawRectangle(width-226,y+22,int(192*encounter.reloadProgress()),4,SKYBLUE);
                else DrawRectangle(width-226,y+22,192*left/maxAmmo,4,color);
            }
            const char* hint=walker.automatic()?"Hold left click   Fire":
                walker.ranged()?"Left click   Fire":"Left click   Attack";
            if(encounter.reloading()) hint="Reloading...";
            else if(encounter.empty(walker.weapon())) hint=encounter.ammo(walker.weapon())?"Empty   /   R  Reload":"Empty   /   Find ammo";
            else if(walker.ranged() && encounter.ammo(walker.weapon()) &&
                    encounter.loaded(walker.weapon())<feeds[int(walker.weapon())].capacity)
                hint=walker.automatic()?"Hold fire   R  Reload":"Fire   /   R  Reload";
            DrawText(hint,width-226,32,16,paper);
            if(showMove && lastMove>=0) {
                const char* label=walker.ranged()?weaponNames[int(walker.weapon())]:moveNames[lastMove];
                DrawText(label,width-226,57,23,mint);
            } else if(!showMove) {
                int slot=0;
                for(int i=0;i<int(Weapon::Count);i++) if(all || encounter.owns(Weapon(i))) {
                    DrawText(TextFormat("%d %s",i+1,weaponNames[i]),width-230+104*(slot%2),55+21*(slot/2),15,
                             walker.weapon()==Weapon(i)?mint:paper);
                    ++slot;
                }
            }
        }
        DrawRectangle(0,height-38,width,38,ink);
        const char* controls=eyes?"V overhead    Mouse look    WASD move    Shift run    F collect    M menu":
            "V first person    WASD walk    Shift run    Q/E rotate    Wheel zoom    C close-up    [ ] time    M places";
        if(width<1040) controls=eyes?"V overhead   Mouse look   WASD move   Shift run   F collect":
            "V first person   WASD move   Q/E rotate   C close-up";
        if(online.lobby) controls=inLibraryWorld?"WASD walk    V change view    L library    M menu    F8 sound":
                                                 "WASD walk    Shift run    V change view    M lobby    F8 sound";
        DrawText(controls,16,height-26,width<1120?12:15,paper);
        DrawText("OpenStreetMap contributors | ODbL",width-294,height-26,15,mint);
        if(scene.surveyedBuildings>0)
            DrawText("Buildings: D.G. del Catastro",width-294,height-13,11,mint);
        if(inLibraryWorld && !menu) {
            DrawRectangle(width-245,18,227,65,ink);
            DrawText("[L]   Game library",width-230,29,20,mint);
            DrawText(online.plaza?"Public lobby":"Local lobby   /   Offline",width-230,56,15,paper);
            if(cabinet && length(*cabinet-player)<6 && !eyes) {
                auto label=GetWorldToScreen(at(*cabinet,stream.height(*cabinet)+2.35f),cam);
                if(label.y>55 && label.y<height-105) {
                    DrawRectangle(int(label.x)-59,int(label.y)-12,118,24,ink);
                    DrawText("LIBRARY   L",int(label.x)-48,int(label.y)-7,15,mint);
                }
            }
        }
        if(online.running && !menu) {
            online.labels(stream,encounter,cam,player);
            const char* status=!online.voiceAvailable()?"Voice unavailable":
                !voice.error.empty()?"Audio error":releaseTalk?"Release T":voice.transmitting?"Talking":
                voice.mode==Voice::Muted || !voice.gain?"Mic muted":!online.publicVoice() && voice.mode==Voice::Open?"Mic idle":"Hold T to talk";
            int top=height-(online.lobby?82:218);
            DrawRectangle(18,top,544,30,ink);
            DrawText(status,278,top+7,16,voice.transmitting?ORANGE:paper);
            DrawText("F8  Sound",460,top+7,16,mint);
            DrawText(TextFormat("%s  %d / 4   |   M  Room",online.partyVoice()?"Party":online.plaza?"Plaza":online.lobby?"Lobby":"Co-op",online.partyVoice() && online.plaza?online.waiting+1:online.count()),32,top+7,16,mint);
            if(online.plaza) {
                const char* activity=nullptr;
                if(online.proposing()) activity=TextFormat("Your game   /   %d waiting    M  Manage",online.waiting);
                else for(int i=0;i<4;++i) if(!online.offer(i).empty()) {
                    activity=TextFormat("P%d offers zombie survival    M  Join",i+1);
                    break;
                }
                if(activity) {
                    DrawRectangle(18,top-36,388,32,ink);
                    DrawText(activity,32,top-28,16,mint);
                }
            }
        }
        if((live || packPreview) && !menu && !online.lobby) encounter.hud(stream,cam,player,walker.fallen(),gameClock.minuteOfDay());
        if(sound) {
            if(soundPanel(voice,width,height)) toggleSound();
        } else if(menu && soloGame) {
            int x=(width-572)/2,y=(height-290)/2;
            DrawRectangleRounded({float(x-24),float(y-20),620,320},.06f,6,ink);
            library::cover(x,y);
            DrawText("Solo game paused",x,y+152,20,mint);
            if(button(x,y+212,278,"Return to public lobby")) {
                soloGame=false;
                online.lobby=true;
                restart();
                room.visit(online);
            }
            if(button(x+294,y+212,278,"Resume")) menu=false;
        } else if(menu && room.open) {
            int x=(width-620)/2,y=(height-554)/2;
            DrawRectangle(0,0,width,height,{18,33,48,85});
            DrawRectangleRounded({float(x),float(y),620,554},.06f,6,ink);
            if(job.valid()) loadingPanel(width/2,y+258,destination,stage.load(),GetTime()-loadStart);
            else {
                room.draw(x+24,y,online,menu,scene);
                if(room.solo || room.maps) {
                    online.leave(encounter);
                    soloGame=room.solo;
                    online.lobby=room.maps;
                    room.maps=room.solo=room.open=room.libraryOpen=false;
                    menu=!soloGame;
                    field.clear();
                    matches.clear();
                    message.clear();
                    restart();
                } else if(room.launch!=-2) {
                    online.enterProposal(room.server,room.launch);
                    room.launch=-2;
                    if(!online.plaza) restart();
                }
                if(room.switchMode) {
                    room.switchMode=false;
                    online.lobby=!online.lobby;
                    ++online.round;
                    restart();
                    enterRoom();
                    menu=false;
                }
                if(button(x+284,y+14,140,"Sound   F8")) toggleSound();
                if(online.busy() && button(x+24,y+490,278,online.plazaGame?"Return to lobby":online.plaza?"Leave plaza":online.host()?"Close room":"Leave room"))
                    leaveRoom("Disconnected.");
            }
        } else if(menu) {
            int x=(width-620)/2,y=(height-554)/2;
            DrawRectangle(0,0,width,height,{18,33,48,85});
            DrawRectangleRounded({float(x),float(y),620,554},.06f,6,ink);
            x+=24;
            if(button(x,y+14,176,"Sound   [F8]")) toggleSound();
            if(!job.valid() && !lookup.valid() && button(x+190,y+14,112,"Online")) {
                room.libraryOpen=false;
                room.open=true;
            }
            if(button(x+314,y+14,258,TextFormat("Character   /   %s",walker.name())))
                picker.open(walker.survivor(),walker.characterFile());
            if(!job.valid() && !lookup.valid()) {
                string before=field;
                editQuery(field);
                if(button(x+392,y+70,64,"Clear")) field.clear();
                if(field!=before) { matches.clear(); message.clear(); selected=0; }
                DrawRectangle(x,y+69,384,42,paper);
                BeginScissorMode(x+10,y+70,364,40);
                int offset=max(0,MeasureText(field.c_str(),18)-357);
                DrawText(field.empty()?"Place, address or coordinates":field.c_str(),x+10-offset,y+81,18,ink);
                if(fmod(GetTime(),1)<.55)
                    DrawRectangle(x+11+MeasureText(field.c_str(),18)-offset,y+80,2,20,ink);
                EndScissorMode();
                bool enter=IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
                if(button(x+466,y+70,106,"Search") || (enter && matches.empty())) {
                    size_t first=field.find_first_not_of(" ");
                    if(first==string::npos) message="Type a place or address first.";
                    else {
                        string query=field.substr(first,field.find_last_not_of(" ")-first+1);
                        istringstream input(query);
                        double lat,lon; char comma,extra;
                        matches.clear(); message.clear(); selected=0;
                        if(input>>lat>>comma>>lon && comma==',' && !(input>>extra)) request(query,lat,lon);
                        else lookup=async(launch::async,searchPlaces,query);
                    }
                }
                if(matches.empty()) {
                    DrawText("Public lobby at startup",x,y+134,19,paper);
                    DrawText(room.plazaHome.name().c_str(),x,y+162,17,mint);
                    LobbyPlace current{scene.geographic,scene.latitude,scene.longitude};
                    DrawText(("Loaded   /   "+current.name()).c_str(),x,y+195,16,paper);
                    bool use=current.geographic && button(x,y+231,278,"Save as home and join");
                    bool reset=button(x+294,y+231,278,"Reset to La Laguna");
                    if(use || reset) {
                        LobbyPlace next=reset?LobbyPlace{}:current;
                        if(next.save(true)) {
                            room.plazaHome=next;
                            room.visit(online);
                        } else message="Could not save public lobby location.";
                    }
                    DrawText("A public lobby shares the selected map centre with the relay.",x,y+287,15,paper);
                    DrawText("Search text is sent to the Photon geocoder.",x,y+310,15,paper);
                } else {
                    if(IsKeyPressed(KEY_UP) && selected>0) --selected;
                    if(IsKeyPressed(KEY_DOWN) && selected+1<int(matches.size())) ++selected;
                    for(int i=0;i<int(matches.size());++i) {
                        auto& place=matches[i];
                        int top=y+121+55*i;
                        Rectangle row{float(x),float(top),572,51};
                        bool hover=CheckCollisionPointRec(GetMousePosition(),row);
                        bool active=hover || selected==i;
                        Color fg=active?ink:paper;
                        DrawRectangleRounded(row,.14f,4,active?mint:Color{48,67,79,255});
                        DrawText(fit(place.name,18,542).c_str(),x+12,top+6,18,fg);
                        DrawText(fit(place.detail,15,542).c_str(),x+12,top+28,15,fg);
                        if(!job.valid() && ((hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ||
                                             (enter && selected==i))) request(place.name,place.lat,place.lon);
                    }
                }
                DrawText(fit(message.empty() && !matches.empty()?"Click a match or use arrows and Enter":message,16,572).c_str(),
                         x,y+348,16,message.empty()?mint:ORANGE);
                auto preset=[&](int dx,int dy,int w,const char* name,double lat,double lon) {
                    if(button(x+dx,y+dy,w,name)) request(name,lat,lon);
                };
                preset(0,376,120,"London",51.5115,-.128);
                preset(130,376,110,"Paris",48.853,2.3499);
                preset(250,376,110,"Tokyo",35.6595,139.7005);
                preset(370,376,202,"San Francisco",37.8024,-122.4187);
                preset(0,426,174,"Catedral La Laguna",lagunaLat,lagunaLon);
                preset(184,426,161,"La Concepci\xc3\xb3n",28.488871,-16.321307);
                preset(355,426,217,"Santa Cruz de Tenerife",28.467531,-16.246993);
                if(button(x,y+490,278,"Offline district") || (loadingPreview && frames==0)) {
                    beginLoad("Offline district",MapStage::Geometry);
                    job=async(launch::async,demo);
                }
            } else if(lookup.valid()) DrawText("Searching for places...",x,y+140,20,mint);
            if(job.valid()) {
                DrawRectangle(x,y+62,572,474,{24,41,52,255});
                loadingPanel(width/2,y+248,destination,stage.load(),GetTime()-loadStart);
            }
            if(button(x+294,y+490,278,"Explore locally   [Esc]")) menu=false;
        } else if(job.valid()) {
            double elapsed=GetTime()-loadStart;
            DrawRectangleRounded({float(width/2-190),126,380,64},.18f,5,ink);
            DrawRing({float(width/2-162),158},9,13,float(elapsed*240),float(elapsed*240+270),32,mint);
            DrawText(fit("Loading "+destination,18,320).c_str(),width/2-138,137,18,mint);
            DrawText(loadingLabel(stage.load()),width/2-138,163,15,paper);
        }

        // Handle the click after drawing menus so it cannot also press a library button.
        if(playing && inLibraryWorld && !eyes && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            bool hit=CheckCollisionPointRec(pixel,{float(width-245),18,227,65});
            if(cabinet && length(*cabinet-player)<6) {
                Point p=*cabinet;
                float h=stream.height(p);
                auto ray=GetScreenToWorldRay(pixel,cam);
                hit|=GetRayCollisionBox(ray,{{p.x-.62f,h,p.z-.62f},{p.x+.62f,h+2.6f,p.z+.62f}}).hit;
            }
            if(hit) menu=room.open=room.libraryOpen=true;
        }

        bool dot=!online.lobby && (playing || eyePreview) && !encounter.dead() && !encounter.won() && (eyes || IsCursorOnScreen());
        if(checkBattle) {
            dot=true;
            // Aim at the hips because the torso swings clear during hit reactions.
            pixel=frames<23?Vector2{810,180}:GetWorldToScreen(at(encounter.position(0),.85f),cam);
        }
        if(dot) {
            if(!smoke && !captured && !IsCursorHidden()) HideCursor();
            float hitDistance=0;
            if(eyes) pixel={width*.5f,height*.5f};
            hovered=eyes?encounter.hover(stream,eyes->sight,&hitDistance):encounter.hover(stream,GetScreenToWorldRay(pixel,cam));
            if(checkBattle && ((frames==21 && hovered!=-1) || (frames==39 && hovered!=0)))
                throw runtime_error("Incorrect battle cursor target");
            Color aim=hovered>=0?Color{255,54,57,255}:Color{59,255,110,255};
            if(eyes) {
                for(Vector2 axis:{Vector2{1,0},Vector2{-1,0},Vector2{0,1},Vector2{0,-1}}) {
                    Vector2 inner{pixel.x+axis.x*5,pixel.y+axis.y*5},outer{pixel.x+axis.x*12,pixel.y+axis.y*12};
                    DrawLineEx(inner,outer,4,ink);
                    DrawLineEx(inner,outer,2,aim);
                }
                DrawCircleV(pixel,1.5f,aim);
            } else {
                DrawCircleV(pixel,6,{12,23,23,240});
                DrawCircleV(pixel,4.5f,aim);
            }
        } else if(!smoke && !captured && IsCursorHidden()) ShowCursor();
        EndDrawing();
        if(libraryPreview) {
            if(GetTime()>30) throw runtime_error("Library preview timed out");
            if(online.busy() && !online.ready) continue;
            if(++frames==3) { TakeScreenshot("arrival.png"); menu=room.open=room.libraryOpen=true; }
            if(frames==5) { TakeScreenshot("library.png"); room.solo=true; }
            if(frames==9) {
                if(!soloGame || online.lobby) throw runtime_error("Solo game did not launch");
                TakeScreenshot("survival.png");
                break;
            }
            continue;
        }
        if(smoke && sound) { TakeScreenshot("sound.png"); break; }
        if(coopPreview) {
            if(!online.busy()) {
                if(room.invite.empty()) TakeScreenshot("online.png");
                if(plazaPreview) room.visit(online);
                else online.connect(room.server,room.invite,socialPreview);
            } else if(plazaPreview) {
                if(partyPreview && online.plazaGame) {
                    if(online.running && (online.readyCount()==2 || partyFrames) &&
                       ++partyFrames==(online.host()?24:12)) {
                        if(!online.partyVoice()) throw runtime_error("Party lost voice");
                        TakeScreenshot(online.host()?"party-host.png":"party-guest.png");
                        break;
                    }
                    continue;
                }
                if(!online.ready) continue;
                if(!frames) { cout<<"PLAZA READY"<<endl; frames=1; }
                if(online.readyCount()>1 || frames>1) ++frames;
                if(frames==3 && walker.survivor()==Survivor::Vex) online.propose(room.server);
                if(frames==12) {
                    TakeScreenshot(walker.survivor()==Survivor::Vex?"visitor.png":"plaza.png");
                    menu=true;
                }
                if(partyPreview && frames>=15) {
                    if(online.proposing() && online.waiting) room.launch=-1;
                    else if(!online.proposing())
                        for(int i=0;i<4;++i) if(!online.offer(i).empty()) room.launch=i;
                } else if(frames==15) {
                    if(walker.survivor()!=Survivor::Vex) TakeScreenshot("plaza-menu.png");
                    break;
                }
            } else if(!frames && online.host() && online.ready) {
                cout<<"TEST ROOM "<<online.code<<endl;
                TakeScreenshot("lobby.png");
                frames=1;
            } else if(online.running && (!socialPreview || (!menu && (online.readyCount()>1 || frames>=12)))) {
                ++frames;
                if(online.host() && frames==12) TakeScreenshot("host.png");
                if(!online.host() && frames==30) { TakeScreenshot("guest.png"); break; }
                if(online.host() && frames>12 && online.count()==1) break;
            }
            continue;
        }
        if(loadingPreview) {
            if(!frames++) TakeScreenshot("loading.png");
            if(!job.valid()) {
                if(menu) throw runtime_error("Loading preview did not enter the game");
                TakeScreenshot("loaded.png");
                break;
            }
            continue;
        }
        if(harbourPreview) {
            if(frames==2) { TakeScreenshot("harbour.png"); firstPerson=false; }
            if(frames==4) { TakeScreenshot("harbour-overhead.png"); break; }
            ++frames;
            continue;
        }
        if(eyePreview) {
            if(frames==2) {
                if(hovered!=0) throw runtime_error("First-person crosshair missed the target");
                TakeScreenshot("firstperson.png");
            }
            if(frames==4) TakeScreenshot("firstperson-fire.png");
            if(frames==14) { mouse.turn({200,160}); walker.equip(Weapon::None); }
            if(frames==24) {
                if(hovered!=-1) throw runtime_error("First-person crosshair followed the target");
                TakeScreenshot("firstperson-fists.png");
                walker.equip(Weapon::BaseballBat);
            }
            if(frames==26) { TakeScreenshot("firstperson-bat.png"); walker.equip(Weapon::Machete); }
            if(frames==28) { TakeScreenshot("firstperson-blade.png"); break; }
            ++frames;
            continue;
        }
        if(gunPreview) {
            TakeScreenshot(TextFormat("gun%d.png",frames+4));
            if(++frames==int(std::size(guns))) break;
            continue;
        }
        if(benchmark) {
            if(++frames%period==0) {
                cout<<"BENCH "<<views[view]<<" frame_ms="<<(GetTime()-started)*1000/samples
                    <<" render_ms="<<sceneSeconds*1000/samples<<" shadow_ms="<<shadowSeconds*1000/samples<<endl;
                TakeScreenshot(TextFormat("bench-%s.png",views[view]));
                if(view==2) break;
            }
        } else if(bloodPreview) {
            TakeScreenshot(TextFormat("blood%03i.png",frames));
            if(++frames==180) break;
        } else if(damagePreview) {
            TakeScreenshot(TextFormat("damage%03i.png",frames));
            if(++frames==165) break;
        } else if(guardPreview) {
            if(frames%2==0) TakeScreenshot(TextFormat("guard%03i.png",frames/2));
            if(++frames==420) break;
        } else if(weaponPreview) {
            TakeScreenshot(TextFormat("weapon%03i.png",frames));
            if(++frames==4*moveFrames) break;
        } else if(combat) {
            TakeScreenshot(TextFormat("strike%03i.png",frames));
            if(++frames==6*moveFrames) break;
        } else if(gait) {
            TakeScreenshot(TextFormat("gait%03i.png",frames));
            if(++frames==165) break;
        } else if(checkBattle) {
            if(frames==21 || frames==39 || frames==55)
                TakeScreenshot(TextFormat("battle%02d.png",frames));
            if(++frames==57) break;
        } else if(smoke && ++frames==3) { TakeScreenshot("smoke.png"); break; }
    }
#ifdef _WIN32
    cancelCheck=true;
#endif
    if(captured) EnableCursor();
    stream.stop();
    battle.reset();
    picker.unload();
    photos.reset();
    lighting.close();
    CloseWindow();
    return smoke && !lit ? 1 : 0;
}
int main(int argc,char** argv) {
    if(!startNetwork()) return 1;
    int status=1;
    try { status=run(argc,argv); }
    catch(const exception& e) { cerr<<e.what()<<endl; }
    stopNetwork();
    return status;
}
