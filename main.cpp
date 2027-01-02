#include "navigation.h"
#include "weather.h"
#include "game_library.h"
#include "steam_menu.h"
#include "version.h"
#include "distribution.h"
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
#include "menu_ui.h"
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
void RoadCircuit::draw(const MapStream& map,Point offset,int score) const {
    if(score>=count()) return;
    auto vertex=[&](Point p,float lift) {
        p=p-offset;
        return Vector3{p.x,map.height(p)+lift,p.z};
    };
    // Surface arrows trace bends between the gates, including blind corners.
    for(int i=score*stride+1;i<min(int(path.size()),(score+5)*stride);i+=2) {
        auto p=at(i),n=direction(i);
        Point side{n.z,-n.x};
        Color color=i<(score+1)*stride?GOLD:SKYBLUE;
        for(float s:{-1.f,1.f})
            DrawCylinderEx(vertex(p+side*(.78f*s)-n*.5f,.16f),vertex(p+n*.55f,.16f),.115f,.115f,6,color);
    }
    for(int i=min(count(),score+3);i>score;i--) {
        int index=i*stride;
        auto p=at(index),n=direction(index);
        Point side{n.z,-n.x};
        auto a=p-side*3.6f,b=p+side*3.6f;
        Color color=i==score+1?GOLD:SKYBLUE;
        for(auto end:{a,b}) {
            DrawCylinderEx(vertex(end,.02f),vertex(end,4.25f),.14f,.14f,8,color);
            for(int j=0;j<3;j++)
                DrawCylinderEx(vertex(end,j+.45f),vertex(end,j+.75f),.15f,.15f,8,RAYWHITE);
        }
        DrawCylinderEx(vertex(a,4.2f),vertex(b,4.2f),.2f,.2f,8,color);
        if(i==count()) for(int j=0;j<12;j++)
            DrawCylinderEx(vertex(a+side*(j*.6f),4.2f),vertex(a+side*((j+1)*.6f),4.2f),.21f,.21f,8,j%2?WHITE:BLACK);
    }
}

void RoadCircuit::overview(Point position,int score) const {
    Point lo=path.front(),hi=lo;
    for(auto p:path) {
        lo={min(lo.x,p.x),min(lo.z,p.z)};
        hi={max(hi.x,p.x),max(hi.z,p.z)};
    }
    float scale=98/max({1.f,hi.x-lo.x,hi.z-lo.z});
    int x=GetScreenWidth()-86;
    auto project=[&](Point p) {
        auto d=(p-(lo+hi)*.5f)*scale;
        return Vector2{x+clamp(d.x,-56.f,56.f),72+clamp(d.z,-53.f,53.f)};
    };
    DrawRectangle(x-68,12,136,118,ink);
    for(int i=0;i<int(path.size());i++)
        DrawLineEx(project(at(i)),project(at(i+1)),3,i<score*stride?mint:SKYBLUE);
    if(score<count()) {
        auto target=project(at((score+1)*stride));
        DrawCircleV(target,6,GOLD);
        DrawLineEx(project(position),target,1.5f,GOLD);
    }
    DrawCircleV(project(position),5,BLACK);
    DrawCircleV(project(position),3,WHITE);
}

void FlightGame::draw(Vector3 origin,int id) const {
    if(race()) {
        int next=pilots[id].score+1;
        for(int i=std::min(gates,next+3);i>=next;i--) {
            auto centre=Vector3Subtract(gate(i),origin);
            auto n=normal(i);
            auto point=[&](int k) {
                float t=k*2*PI/48;
                return Vector3Add(centre,{radius*cosf(t)*n.z,radius*sinf(t),-radius*cosf(t)*n.x});
            };
            for(int k=0;k<48;k++) {
                Color color=i==next?(k%12<2?RAYWHITE:GOLD):(k%12<2?BLUE:SKYBLUE);
                float r=i==next?2.2f:1.4f;
                DrawCylinderEx(point(k),point(k+1),r,r,8,color);
            }
        }
    } else for(int i=0;i<4;i++) {
        auto& p=planes[i];
        if(!p.active || pilots[i].flash<=0) continue;
        auto a=Vector3Subtract(p.position,origin);
        a.y+=1.35f;
        DrawLine3D(Vector3Add(a,Vector3Scale(p.nose,4)),Vector3Add(a,Vector3Scale(p.nose,range)),GOLD);
    }
}

void FlightGame::hud(Camera3D camera,Vector3 origin,int id,bool multiplayer,bool host) const {
    auto& self=pilots[id];
    auto& plane=planes[id];
    int w=GetScreenWidth(),h=GetScreenHeight();
    auto banner=[&](const char* text,int y,int size,Color color) {
        int width=MeasureText(text,size);
        DrawRectangle((w-width)/2-12,y-7,width+24,size+14,ink);
        DrawText(text,(w-width)/2,y,size,color);
    };
    DrawRectangle(18,18,334,78,ink);
    DrawText(street()?"STREET CIRCUIT":race()?"SKY CIRCUIT":"DOGFIGHT",32,29,22,mint);
    DrawText(TextFormat("P%d",id+1),301,29,20,GOLD);
    if(race()) DrawText(TextFormat(street()?"Gates  %02d / %d     %05.1f s":"Hoops  %02d / %d     %05.1f s",self.score,checkpoints(),std::max(0.f,time)),32,62,19,paper);
    else DrawText(TextFormat("Hull  %d / 3     Kills  %d / %d",self.health,self.score,goal),32,62,19,paper);
    auto forward=Vector3Normalize(Vector3Subtract(camera.target,camera.position));
    auto right=Vector3Normalize(Vector3CrossProduct(forward,camera.up));
    auto up=Vector3CrossProduct(right,forward);
    auto marker=[&](Vector3 target,const char* text,Color color) {
        Vector3 local=Vector3Subtract(target,origin);
        Vector3 delta=Vector3Subtract(local,camera.position);
        Vector2 p=GetWorldToScreen(local,camera);
        bool visible=Vector3DotProduct(delta,forward)>0 && p.x>65 && p.x<w-65 && p.y>60 && p.y<h-50;
        if(!visible) {
            float x=Vector3DotProduct(delta,right),y=-Vector3DotProduct(delta,up);
            if(Vector3DotProduct(delta,forward)<0 && fabsf(x)<1) x=1;
            float scale=std::max(.001f,std::max(fabsf(x)/(w*.5f-78),fabsf(y)/(h*.5f-120)));
            p={w*.5f+x/scale,h*.5f+y/scale};
            DrawLineEx({p.x-x/scale*.08f,p.y-y/scale*.08f},p,5,color);
        }
        if(!race() || !visible) DrawRing(p,10,13,0,360,24,color);
        int width=MeasureText(text,16);
        DrawRectangle(int(p.x)-width/2-6,int(p.y)-43,width+12,23,ink);
        DrawText(text,int(p.x)-width/2,int(p.y)-40,16,color);
    };
    int count=0;
    for(int i=0;i<4;i++) if(planes[i].active) {
        ++count;
        if(i==id) continue;
        auto d=Vector3Distance(plane.position,planes[i].position);
        if(!street()) marker(planes[i].position,TextFormat("P%d  %.0f m",i+1,d),race()?SKYBLUE:ORANGE);
        int y=102+26*(count-(i>id?2:1));
        DrawRectangle(18,y,150,24,ink);
        DrawText(TextFormat("P%d   %d %s",i+1,pilots[i].score,street()?"gates":race()?"hoops":"kills"),30,y+4,16,paper);
    }
    if(winner>=0) {
        banner(!multiplayer?"Circuit complete":winner==id?"You win!":TextFormat(street()?"Racer %d wins":"Pilot %d wins",winner+1),h/2-55,32,GOLD);
        banner(!multiplayer || host?"R   New round      M   Menu":"Waiting for host     M   Room",h/2+5,19,paper);
    } else if(multiplayer && count<2) banner("Waiting for another player    /    M  Room",h/2-60,20,paper);
    else {
        if(street()) {
            if(time<0) banner("1   Car       2   Bike",h/2-65,20,paper);
        } else if(race()) {
            auto p=gate(self.score+1);
            marker(p,TextFormat("%d   %.0f m",self.score+1,Vector3Distance(p,plane.position)),GOLD);
        } else {
            auto aim=Vector3Add(Vector3Subtract(plane.position,origin),Vector3Scale(plane.nose,260));
            aim.y+=1.35f;
            if(Vector3DotProduct(forward,plane.nose)>0) {
                auto p=GetWorldToScreen(aim,camera);
                Color color=self.flash>0 && self.hit>=0?RED:RAYWHITE;
                DrawRing(p,14,16,0,360,32,color);
                DrawCircleV(p,2,color);
            }
            if(self.shield>0) banner("Respawn shield",h/2-85,20,mint);
            else if(self.feedback>0) banner(self.down?"Shootdown!":"Hit",h/2+40,20,self.down?GOLD:ORANGE);
        }
        if(time<0) banner(TextFormat("Ready   %d",int(ceilf(-time))),h/2-118,28,GOLD);
    }
}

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
                    if(finish==Finish::Grass) color={123,153,94,255};
                    if(finish==Finish::Gravel) color={205,181,139,255};
                }
                for(size_t i=1;i<r.path.size();i++) {
                    if(r.runway && layer==Marking) {
                        Point a=r.path[i-1],d=r.path[i]-a;
                        float len=length(d);
                        if(len<.01f) continue;
                        Point f=d*(1/len),side=Point{f.z,-f.x}*(r.width*.5f-.7f);
                        for(float s:{-1.f,1.f}) slab(a+side*s,a+d+side*s,.25f,WHITE,finish);
                        for(float t=0;t<len;t+=18) slab(a+f*t,a+f*min(t+9,len),.52f,WHITE,finish);
                        continue;
                    }
                    slab(r.path[i-1],r.path[i],width,color,finish);
                    if(i+1<r.path.size()) joinBend(r.path[i-1],r.path[i],r.path[i+1],width,color,finish);
                }
            }
        }
    }
};
void buildLand(World& w) {
    static atomic<uint64_t> revision{0};
    w.landRevision=++revision;
    LandBuilder{w}.build();
    buildStreetLighting(w);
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
    // Include objects extending past the tile (roofs, canopies and banks).
    // Built once on the loading worker, shared by all three camera passes.
    Vertex low{},high{};
    auto include=[&](Point p,float y,float margin) {
        low.p.x=min(low.p.x,p.x-margin); high.p.x=max(high.p.x,p.x+margin);
        low.p.z=min(low.p.z,p.z-margin); high.p.z=max(high.p.z,p.z+margin);
        low.y=min(low.y,y-margin); high.y=max(high.y,y+margin);
    };
    for(auto& batch:w.landBatches) {
        auto c=batch.centre,e=batch.extent;
        include(c.p-e.p,c.y-e.y,0);
        include(c.p+e.p,c.y+e.y,0);
    }
    for(auto& b:w.blocks) {
        include(b.lo,b.foundation,2);
        include(b.hi,b.ground+b.height,2);
    }
    for(auto& t:w.trees) include(t.p,w.terrain.at(t.p)+t.height*.5f,t.height*.6f+.22f);
    for(auto p:w.lamps) include(p,w.terrain.at(p)+3.5f,4);
    for(auto& bank:w.banks) include(bank.p,bank.level,1);
    w.renderCentre={(low.p+high.p)*.5f,(low.y+high.y)*.5f};
    w.renderExtent={(high.p-low.p)*.5f,(high.y-low.y)*.5f};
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
    // Look downhill from a plateau. A road below its lip must disappear,
    // while the same road stays visible on an uninterrupted gentle slope.
    w.roads={{{{-40,-10},{40,-10}},6}};
    w.terrain.available=true;
    for(bool ridge:{false,true}) {
        for(int z=0;z<=Terrain::cells;z++) for(int x=0;x<=Terrain::cells;x++) {
            float position=z*Terrain::step-limit;
            w.terrain.node(x,z)=ridge?clamp(position-10.f,0.f,10.f):.2f*(position+10);
        }
        buildLand(w);
        for(float x:{-9.f,0.f,9.f}) {
            MouseLook look;
            look.pitch=-atan2f(11.73f,50.f);
            auto cam=look.view({x,40},10,1).camera;
            BeginDrawing();
            ClearBackground(BLACK);
            BeginMode3D(cam);
            ground(w);
            EndMode3D();
            Image frame=LoadImageFromScreen();
            Color expected=ridge?Color{179,172,151,255}:Color{101,118,125,255};
            for(int dx=-4;dx<=4;dx++) {
                auto pixel=GetImageColor(frame,frame.width/2+dx,frame.height/2);
                if(pixel.r!=expected.r || pixel.g!=expected.g || pixel.b!=expected.b) ++errors;
            }
            UnloadImage(frame);
            EndDrawing();
        }
    }
    // A walk down the middle of an inclined road must never expose the
    // paving underneath, even at grid boundaries far from the tile origin.
    for(int z=0;z<=Terrain::cells;z++) for(int x=0;x<=Terrain::cells;x++)
        w.terrain.node(x,z)=.193f*(z*Terrain::step-limit)+.062f*(x*Terrain::step-limit);
    int exposed=0;
    for(float angle:{0.f,PI/4,PI/2,PI,5*PI/4,-PI/2}) {
        MouseLook look;
        look.yaw=angle;
        Point back=look.back();
        Point start=back*204.6f+Point{back.z,-back.x}*173.f;
        if(abs(back.z)>.6f && abs(back.x)>.6f) start=back*320.f;
        w.roads={{{start+back*8,start-back*230},8}};
        buildLand(w);
        look.pitch=-atanf(.193f*back.z+.062f*back.x)-.29f;
        for(int step=0;step<24;step++) {
            Point p=start-back*(step*.45f);
            auto cam=look.view(p,w.terrain.at(p),1).camera;
            BeginDrawing();
            ClearBackground(BLACK);
            BeginMode3D(cam);
            ground(w);
            EndMode3D();
            Image frame=LoadImageFromScreen();
            auto checkAsphalt=[&](int x,int y) {
                Color pixel=GetImageColor(frame,x,y);
                if(pixel.r!=101 || pixel.g!=118 || pixel.b!=125) ++exposed;
            };
            for(int y=frame.height/2-120;y<frame.height-8;y+=3)
                for(int x=frame.width/2-32;x<=frame.width/2+32;x+=2) checkAsphalt(x,y);
            for(float distance:{30.f,60.f,100.f,125.f}) {
                Point target=p-back*distance;
                Vector2 screen=GetWorldToScreen(at(target,w.terrain.at(target)),cam);
                for(int dx=-5;dx<=5;dx++) checkAsphalt(int(screen.x)+dx,int(screen.y));
            }
            UnloadImage(frame);
            EndDrawing();
        }
    }
    cout<<"Unexpected walking pixels: "<<exposed<<endl;
    errors+=exposed;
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
        drawBuilding(wall,BuildingDetail::Facade);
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
    // Cross the seam both ways, reusing one GPU buffer. A translated road
    // and its light mask must still agree in both camera projections.
    World west;
    west.roads.push_back({{{200,0},{250,0}},6});
    west.lamps.push_back({244,0});
    buildLand(west);
    MapStream stream(move(west));
    Point player{249,0};
    stream.update(player,0);
    while(stream.busy()) { WaitTime(.002); stream.update(player,0,true); }
    lighting.setSky(GameClock(1320).sky());
    for(float step:{0.f,4.f,-4.f}) {
        if(step) stream.advance(player,{step,0});
        Point offset=stream.offset({0,0});
        if(offset.x!=(step>0?-500.f:0.f)) ++errors;
        lighting.origin={-offset.x,0,0};
        for(bool perspective:{false,true}) {
            Point target=offset+Point{237,0};
            auto camera=perspective?Camera3D{at({player.x,12},2),at(target),{0,1,0},72,CAMERA_PERSPECTIVE}:
                                    cameraAt(target,{0,1},24);
            BeginDrawing();
            lighting.setWeather({},camera,{},BLACK,{});
            lighting.beginShadow(player,24,0);
            lighting.endShadow();
            ClearBackground(BLACK);
            BeginMode3D(camera);
            ViewBounds view(offset);
            if(!view.visible({244,0},0,1,1,1) || view.visible({244,300},0,1,1,1)) ++errors;
            lighting.beginScene();
            rlPushMatrix();
            rlTranslatef(offset.x,0,offset.z);
            drawLand(stream.sections().at({0,0}),false,view,0,&lighting);
            rlPopMatrix();
            lighting.endScene();
            EndMode3D();
            Image frame=LoadImageFromScreen();
            auto sample=[&](float x) {
                auto p=GetWorldToScreen(at(offset+Point{x,0}),camera);
                return int(GetImageColor(frame,int(p.x),int(p.y)).r);
            };
            if(sample(244)-sample(230)<65) ++errors;
            UnloadImage(frame);
            EndDrawing();
        }
    }
    cout<<"Lighting and section errors: "<<errors<<endl;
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
        drawLand(w,false,ViewBounds{},0,&lighting);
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

static float flightAngle(float altitude) {
    return atanf(.46f)+.72f*clamp(altitude/1800,0.f,1.f);
}

static void dragOrbit(float& angle,float& tilt,Vector2 delta,float zoom,float altitude=-1) {
    angle=remainderf(angle-delta.x*.005f,2*PI);
    float base=altitude>=0?flightAngle(altitude):atanf(slopeFor(zoom));
    float low=altitude>=0?-min(.85f,altitude/45):.18f;
    tilt=clamp(base+tilt+delta.y*.004f,low,1.46f)-base;
    if(abs(tilt)<.00001f) tilt=0;
}

static void testCutaway() {
    if(buildingDetail(.5f,1)!=BuildingDetail::Hidden || buildingDetail(.5f,80)!=BuildingDetail::Shell ||
       buildingDetail(6,15)!=BuildingDetail::Facade || buildingDetail(20,15)!=BuildingDetail::Trim ||
       treeDetail(.5f)!=TreeDetail::Hidden || treeDetail(8)!=TreeDetail::Silhouette ||
       treeDetail(20)!=TreeDetail::Crown || treeDetail(54)!=TreeDetail::Lobes ||
       treeDetail(125)!=TreeDetail::Branches)
        throw runtime_error("Projected scenery detail");
    for(float height:{-1.f,0.f,5000.f}) {
        float yaw=0,tilt=0;
        dragOrbit(yaw,tilt,{70,40},20,height);
        if(yaw>=0 || tilt<=0) throw runtime_error("Middle mouse orbit axes");
        dragOrbit(yaw,tilt,{-70,-40},20,height);
        if(abs(yaw)>.001f || tilt!=0) throw runtime_error("Middle mouse orbit reversal");
    }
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

static void render(const MapStream& stream,Point p,Point back,const Walker& walker,const Encounter& encounter,const PhotoLayer& photos,const Vehicle* stand,const Vehicle* secondStand,float zoom,float cameraSlope,bool shadowPass,bool reflection=false,const FirstPersonView* eyes=nullptr,bool cockpit=false,Daylight* lighting=nullptr) {
    bool visible=!shadowPass && !reflection;
    float y=stream.height(p);
    bool flying=walker.vehicle.plane() && walker.vehicle.mounted;
    bool streetView=eyes || (cockpit && !flying);
    // Keep the original encounter and vehicle ranges independent of scenery.
    float radius=flying?1100.f:streetView?180.f:
        .5f*zoom*hypotf(float(GetScreenWidth())/GetScreenHeight(),hypotf(1,1/cameraSlope));
    auto& active=stream.active();
    bool regional=flying || (streetView && stream.flightTerrain());
    // The reflection is half resolution. Avoid promoting every tree to full
    // branches just because the overhead shadow texture has 3072 rows.
    int detailHeight=reflection?GetScreenHeight()/2:shadowPass?min(GetScreenHeight(),800):GetRenderHeight();
    unordered_map<int64_t,const World*> owners;
    // Complete all ground layers before drawing objects that cross a seam.
    for(int pass=reflection?1:0;pass<2;pass++) for(auto& [key,w]:stream.sections()) {
        Point offset=stream.offset(key);
        Point local=p-offset;
        float dy=w.terrain.seaLevelOffset-active.terrain.seaLevelOffset;
        // Use the loaded neighbourhood (plus flight lookahead), excluding
        // remote combat tiles. The actual camera frustum handles distance.
        if(!stream.localSection(key)) continue;
        ViewBounds view(offset,dy,detailHeight);
        auto c=w.renderCentre,e=w.renderExtent;
        if(!view.visible(c.p,c.y,e.p.x,e.y,e.p.z)) continue;
        rlPushMatrix();
        rlTranslatef(offset.x,dy,offset.z);
        if(pass==0) drawLand(w,shadowPass,view,flying?walker.vehicle.altitude:0.f,lighting);
        else {
            drawLamps(w,view);
            drawTrees(w,local,back,visible && !streetView && !flying,view,cameraSlope);
            drawBanks(w,view);
            for(auto& b:w.blocks) {
                Point half=(b.hi-b.lo)*.5f;
                // Include roof overhangs, foundations and facade trim.
                float top=b.ground+b.height;
                if(!view.visible(b.lo+half,(top+b.foundation)*.5f,half.x+2,(top-b.foundation)*.5f+2,half.z+2)) continue;
                if(w.geographic && b.id) {
                    auto owner=owners.emplace(b.id,&w).first;
                    if(owner->second!=&w) continue;
                }
                if(shadowPass) {
                    // Camera cutaways never change the physical shadow casters.
                    drawBuilding(b,BuildingDetail::Shadow);
                    continue;
                }
                if(visible && !streetView && !flying && blocksPlayerView(b,local,back,y-dy,cameraSlope,zoom)) {
                    drawFootprint(stream,b,offset,w.terrain);
                    continue;
                }
                float density=view.pixelsPerMetre(b.lo+half,(top+b.foundation)*.5f,half.x,(top-b.foundation)*.5f,half.z);
                auto detail=buildingDetail(density,max({half.x*2,half.z*2,top-b.foundation}));
                if(reflection && detail==BuildingDetail::Trim) detail=BuildingDetail::Facade;
                drawBuilding(b,detail,&photos);
            }
        }
        rlPopMatrix();
    }
    // Draw the horizon last so foreground depth rejects hidden fragments.
    if(regional && visible) drawFlightTerrain(stream,p);
    if(visible) encounter.drawBlood(stream,p,radius);
    if(visible && !streetView && !flying && !encounter.dead() && zoom>14) {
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
    for(const Vehicle* aircraft:{stand,secondStand}) if(aircraft && length(aircraft->centre-p)<radius+6) {
        aircraft->beginDraw();
        rlPopMatrix();
    }
    const auto& parked=walker.vehicle;
    if(!parked.mounted && parked.kind!=Ride::Foot && length(parked.centre-p)<radius+3 &&
       stream.contains(parked.centre)) {
        parked.beginDraw();
        rlPopMatrix();
    }
    if(!cockpit) walker.draw(shadowPass,false,visible && eyes?&eyes->hands:nullptr);
}

using menuui::button;
using menuui::label;
using menuui::Style;
static string fit(string text,int size,int width);
#ifdef _WIN32
// Return true when setup has started or the player closed the window.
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
        menuui::panel(x,y,540,276);
        x+=26;
        label("MAPWALKER    /    UPDATE",x,y+24,16,mint);
        label(TextFormat("Version %s available",release.version.c_str()),x,y+58,30,paper);
        label(TextFormat("Installed   " MAPWALKER_VERSION "      |      Download   %.1f MB",release.bytes/1e6),x,y+104,18,paper);
        bool escape=IsKeyPressed(KEY_ESCAPE);
        bool dismissed=false;
        if(download.valid()) {
            float fraction=float(received.load())/release.bytes;
            label(cancel?"Cancelling...":fraction>=1?"Verifying installer...":TextFormat("Downloading   %.0f%%",100*fraction),x,y+144,18,mint);
            DrawRectangle(x,y+174,488,6,GRAY);
            DrawRectangle(x,y+174,int(488*fraction),6,mint);
            if(button(x+322,y+208,166,"Cancel") || escape) cancel=true;
        } else {
            if(error.empty()) {
                label("MapWalker will close when Windows Setup opens.",x,y+146,18,paper);
                label(fit("From "+release.origin,16,488).c_str(),x,y+170,16,paper);
            } else label(error.c_str(),x,y+150,16,ORANGE);
            if(button(x,y+208,290,error.empty()?"Download & install":"Try again",Style::Primary) && ready && !preview) {
                received=0;
                download=async(launch::async,[&] { updates::install(release,cancel,received); });
            }
            dismissed=button(x+322,y+208,166,"Later   [Esc]") || escape;
        }
        EndDrawing();
        if(preview) { TakeScreenshot("update.png"); dismissed=true; }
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
    if(menuui::width(text.c_str(),size)<=width) return text;
    while(!text.empty() && menuui::width(text.c_str(),size)>width-menuui::width("...",size)-2)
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
        label(text.c_str(),cx-menuui::width(text.c_str(),size)/2,cy+dy,size,color);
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
    menuui::panel(x,y);
    x+=24;
    label("Sound settings",x,y+20,28,paper);
    if(button(x+414,y+14,158,"Done    [Esc]",Style::Primary)) return true;
    auto device=[&](int top,const char* caption,const vector<string>& names,int& index) {
        label(caption,x,top,17,mint,true);
        label(fit(names[index],19,436).c_str(),x,top+25,19,paper);
        int delta=button(x+450,top+4,54,"<")?-1:button(x+518,top+4,54,">")?1:0;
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
        label(name,x,top+4,17,paper);
        DrawRectangle(x+170,top+10,324,6,Fade(paper,.28f));
        int w=324*value/maximum;
        DrawRectangle(x+170,top+10,w,6,mint);
        DrawCircle(x+170+w,top+13,8,mint);
        label(TextFormat("%d%%",value),x+518,top+4,17,paper);
    };
    device(y+74,"MICROPHONE",voice.inputs,voice.input);
    slider(y+128,"Input gain",voice.gain,200);
    label("Input level",x,y+169,17,paper);
    float level=sqrtf(voice.peak);
    for(int i=0;i<36;i++) {
        Color c=i>=33?ORANGE:mint;
        DrawRectangle(x+170+i*9,y+170,7,15,i<level*36?c:Fade(paper,.20f));
    }
    label(voice.peak>.99f?"Peak":TextFormat("%d%%",int(voice.peak*100)),x+518,y+169,17,paper);
    device(y+211,"SPEAKERS",voice.outputs,voice.output);
    slider(y+266,"Voice volume",voice.volume,100);
    if(button(x,y+310,278,voice.testLabel())) voice.testMic();
    if(button(x+294,y+310,278,"Test speakers")) voice.testSpeaker();
    label("Tests play locally. Your mic is private in this menu.",x,y+363,17,mint);
    label("Microphone mode",x,y+395,17,mint,true);
    const char* modes[]={"Muted","Hold T to talk","Open mic"};
    for(int i=0;i<3;i++) {
        int left=x+i*196;
        if(button(left,y+426,180,modes[i],i==voice.mode?Style::Primary:Style::Normal)) voice.mode=Voice::Mode(i);
    }
    if(button(x+450,y+496,122,"Refresh")) voice.refresh();
    label(voice.error.empty()?"Open mic stays on during PC games. Push-to-talk uses F10.":fit(voice.error,15,442).c_str(),
             x,y+507,15,voice.error.empty()?mint:ORANGE);
    return false;
}

static filesystem::path preferenceFile(const char* name) {
#ifdef _WIN32
    auto home=_wgetenv(L"LOCALAPPDATA");
#else
    auto home=getenv("HOME");
#endif
    if(!home || !*home) return {};
    return filesystem::path(home)/name;
}

// Keep the selected roster name or the complete validated MWC1 export in one file.
static bool saveCharacter(const filesystem::path& path,const Walker& player) {
    if(path.empty()) return false;
    auto pending=path;
    pending+=".tmp";
    ofstream output(pending,ios::binary|ios::trunc);
    if(!output) return false;
    if(auto file=player.characterFile()) output<<characterBytes(file);
    else output<<survivorName(player.survivor());
    output.close();
    error_code ec;
    if(output) {
        filesystem::rename(pending,path,ec);
        if(!ec) return true;
    }
    filesystem::remove(pending,ec);
    return false;
}

static void restoreCharacter(const filesystem::path& path,Walker& player) {
    player.select(Survivor::Flux);
    ifstream input(path,ios::binary|ios::ate);
    auto size=input.tellg();
    if(size<=0 || size>5000000) return;
    string data(static_cast<size_t>(size),'\0');
    if(!input.seekg(0).read(data.data(),data.size())) return;
    for(int i=0;i<int(Survivor::Count);++i) {
        if(data==survivorName(Survivor(i))) {
            player.select(Survivor(i));
            return;
        }
    }
    // Older saves contain a short display name. Match its FNV-1a ID by roster slot.
    if(data.size()<=8) {
        constexpr uint32_t previous[]={
            0xb2297528u, 0x32fea463u, 0xff832b8du, 0xa568fff5u,
            0xba540804u, 0x60c74b6cu, 0xa2c41a1du, 0x51eecd22u,
            0xc3683206u, 0xbc66adb4u, 0x36b35bcu, 0x1a8e61c1u,
            0xce9eca6au, 0xaabc3151u, 0x69472d79u, 0xc89f0e25u
        };
        uint32_t id=2166136261u;
        for(unsigned char c:data) id=(id^c)*16777619u;
        for(size_t i=0;i<sizeof(previous)/sizeof(*previous);++i) {
            if(id==previous[i]) {
                player.select(Survivor(i));
                return;
            }
        }
    }
    try { player.select(decodeCharacter(move(data))); }
    catch(const runtime_error& e) {
        TraceLog(LOG_WARNING,"Saved character unavailable, using Flux: %s",e.what());
    }
}

static void testCharacterSave(const char* sample,const filesystem::path& folder) {
    if(!filesystem::create_directory(folder)) throw runtime_error("Expected a new test directory");
    auto kit=creator::saveKit(folder);
    ofstream(kit/"AGENT.md")<<"Player edits";
    auto second=creator::saveKit(folder);
    if(kit==second || filesystem::file_size(kit/"AGENT.md")!=12 ||
       filesystem::file_size(second/"AGENT.md")!=creator::instructions().size())
        throw runtime_error("Creator Kit copy regression");
    auto path=folder/"selection.dat";
    Walker player,restored;
    auto expectFlux=[&] {
        restored.select(Survivor::Vex);
        restoreCharacter(path,restored);
        if(restored.survivor()!=Survivor::Flux || restored.characterFile())
            throw runtime_error("Invalid saved character fallback");
    };
    expectFlux();
    player.select(loadCharacter(sample));
    if(!saveCharacter(path,player)) throw runtime_error("Could not save custom character");
    restoreCharacter(path,restored);
    if(!restored.characterFile() || characterBytes(restored.characterFile())!=characterBytes(player.characterFile()))
        throw runtime_error("Custom character did not round trip");
    for(int i=0;i<int(Survivor::Count);++i) {
        player.select(Survivor(i));
        if(!saveCharacter(path,player)) throw runtime_error("Could not replace saved character");
        restoreCharacter(path,restored);
        if(restored.characterFile() || restored.survivor()!=Survivor(i))
            throw runtime_error("Roster selection did not round trip");
    }
    ofstream(path,ios::binary)<<"MWC1truncated";
    expectFlux();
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
        return preferenceFile(publicHome?"MapWalker-plaza.txt":"MapWalker-lobby.txt");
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

namespace multiplayer {
constexpr auto official=MAPWALKER_DEFAULT_SERVER;
static auto settingsPath() { return preferenceFile("MapWalker-server.txt"); }
static string address(string input) {
    auto url=Relay::url(move(input));
    return url.rfind("https://",0)==0?url.substr(8):url;
}
static string selected(const char* configured,const filesystem::path& path) {
    if(configured && *configured) return configured;
    ifstream saved(path);
    string line;
    return getline(saved,line) && !line.empty()?line:official;
}
static string startup() {
    return selected(getenv("MAPWALKER_SERVER"),settingsPath());
}
static void save(const filesystem::path& path,const string& host) {
    if(path.empty()) throw runtime_error("No settings folder available.");
    auto pending=path;
    pending+=".tmp";
    ofstream output(pending);
    output<<host<<'\n';
    output.close();
    error_code ec;
    if(output) {
        filesystem::rename(pending,path,ec);
        if(!ec) return;
    }
    filesystem::remove(pending,ec);
    throw runtime_error("Could not save the server setting.");
}
static void test() {
    auto folder=filesystem::temp_directory_path()/("mapwalker-server-"+to_string(chrono::steady_clock::now().time_since_epoch().count()));
    if(!filesystem::create_directory(folder)) throw runtime_error("Cannot create server test folder");
    auto path=folder/"server.txt";
    auto first=selected(nullptr,path);
    save(path,address(" HTTPS://Play.Example.org:8443/ "));
    auto overridden=selected("override.example.org",path);
    auto restored=selected("",path);
    save(path,official);
    auto reset=selected(nullptr,path);
    filesystem::remove(path);
    filesystem::remove(folder);
    if(first!=official || overridden!="override.example.org" || restored!="play.example.org:8443" || reset!=official ||
       Relay::url(official)!=string("https://")+official ||
       address("http://127.0.0.1:8787/")!="http://127.0.0.1:8787")
        throw runtime_error("Incorrect multiplayer server selection");
    for(auto bad:{"","https://","http://play.example.org","foo#CODE","a/b","a?x","a@b","a..b","a:0","a:65536","a:xyz"}) {
        try { address(bad); } catch(const runtime_error&) { continue; }
        throw runtime_error("Invalid relay accepted");
    }
}
struct Settings {
    bool open=false,apply=false;
    string draft,error;
    future<void> check;
    void show(const string& server) {
        open=true;
        draft=server;
        error.clear();
    }
    bool draw(int x,int y,string& server) {
        label("Multiplayer and updates",x,y+19,28,paper);
        label("Current server",x,y+78,18,mint,true);
        label(fit(server,18,565).c_str(),x,y+105,18,paper);
        label("Server address",x,y+158,18,mint,true);
        label("Enter a hostname or paste an HTTPS address with Ctrl+V.",x,y+186,16,menuui::muted);
        if(!check.valid()) {
            editQuery(draft);
            if(button(x+464,y+214,108,"Clear")) draft.clear();
            if(button(x,y+271,170,"Use default")) draft=official;
            label(fit(official,17,380).c_str(),x+186,y+282,17,menuui::muted);
        }
        menuui::input(x,y+213,452,draft,"play.example.org",!check.valid());
        DrawRectangle(x,y+333,572,1,menuui::line);
        label("Only use servers you trust with your map, character and voice.",x,y+354,16,paper);
        label("Save to join the lobby and check here for signed updates.",x,y+381,16,paper);
        auto env=getenv("MAPWALKER_SERVER");
        if(env && *env) label("MAPWALKER_SERVER overrides this choice at startup.",x,y+408,16,ORANGE);
        else label("The new update source takes effect at the next launch.",x,y+408,16,menuui::muted);
        if(button(x,y+490,278,"Back    [Esc]") || IsKeyPressed(KEY_ESCAPE)) {
            open=apply=false;
            return false;
        }
        try {
            if(check.valid()) {
                label("Checking server...",x,y+442,17,mint);
                if(check.wait_for(chrono::seconds(0))==future_status::ready) {
                    if(!apply) { check={}; return false; }
                    check.get();
                    save(settingsPath(),draft);
                    server=draft;
                    open=false;
                    return true;
                }
            } else if(button(x+294,y+490,278,"Save & join",Style::Primary) ||
                      IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
                error.clear();
                draft=address(draft);
                check=async(launch::async,Relay::check,draft);
                apply=true;
            }
        } catch(const exception& ex) { error=ex.what(); }
        if(!error.empty()) label(fit(error,16,565).c_str(),x,y+442,16,ORANGE);
        return false;
    }
};
}

struct RoomMenu {
    LobbyPlace home=LobbyPlace::load();
    LobbyPlace plazaHome=LobbyPlace::load(true);
    bool maps=false,privateRooms=false,solo=false,libraryOpen=false;
    int launch=-2; // -1 hosts our offer, 0..3 join a visitor's offer.
    void visit(Online& online) {
        notice.clear();
        open=true;
        libraryOpen=true;
        online.visitPlaza(server,plazaHome.lat,plazaHome.lon);
    }
    bool switchMode=false;
    int selectedGame=-1,browser=-1;
    Ride racer=Ride::Hatchback;
    bool inviteStreet=false;
    string roadError;
    bool hostSurvival=false,hostFlight=false,leavePublic=false;
    AirMode pending=AirMode::None;
    bool open=false,editingCode=true;
    double copiedUntil=0;
    string server=multiplayer::startup();
    multiplayer::Settings settings;
    string invite,notice;
    static const char* title(AirMode mode) {
        return mode==AirMode::Street?"Street Circuit":mode==AirMode::Race?"Sky Circuit":mode==AirMode::Dogfight?"Dogfight":"Zombie Survival";
    }
    void gameDetails(int x,int y,Online& online) {
        AirMode mode=AirMode(selectedGame);
        bool survival=mode==AirMode::None,dogfight=mode==AirMode::Dogfight;
        bool street=mode==AirMode::Street;
        library::thumbnail(x,y+76,selectedGame,1.5f);
        label(dogfight?"MULTIPLAYER   /   2-4":"SOLO + MULTIPLAYER   /   1-4",x+291,y+86,16,mint,true);
        label(title(mode),x+291,y+121,26,paper,true);
        label(street?"Race on local streets.":survival?"Survive the zombie waves.":dogfight?"First to three shootdowns wins.":"Race through 14 golden hoops.",x+291,y+165,17,paper);
        if(street) {
            if(button(x+291,y+190,134,"Car",racer==Ride::Hatchback?Style::Primary:Style::Normal)) racer=Ride::Hatchback;
            if(button(x+438,y+190,134,"Bike",racer==Ride::Trail?Style::Primary:Style::Normal)) racer=Ride::Trail;
        } else label(survival?"Find supplies and fight together.":dogfight?"Hold Space to fire.":"Press F to retry a checkpoint.",x+291,y+191,16,menuui::muted);
        if(!dogfight && button(x,y+240,278,"Play solo",Style::Primary)) {
            if(survival) solo=true;
            else { pending=mode; hostFlight=false; }
            selectedGame=-1;
            return;
        }
        if(button(x+(dogfight?0:294),y+240,dogfight?572:278,"Join with access key")) {
            privateRooms=true;
            editingCode=true;
            selectedGame=-1;
            return;
        }
        DrawRectangle(x,y+302,572,1,menuui::line);
        label("Host multiplayer",x,y+318,20,mint,true);
        if(online.plaza) {
            if(button(x,y+354,278,"Invite lobby",Style::Primary)) {
                if(street) inviteStreet=true;
                else online.propose(server,false,mode);
                selectedGame=-1;
                return;
            }
        } else if(button(x,y+354,278,"Join public lobby")) {
            visit(online);
            return;
        }
        if(button(x+294,y+354,278,"Generate access key",Style::Primary)) {
            if(survival) hostSurvival=true;
            else { pending=mode; hostFlight=true; }
            selectedGame=-1;
            return;
        }
        if(street && !roadError.empty()) label(roadError.c_str(),x,y+410,16,ORANGE);
        else label(online.plaza?"Lobby invites use your current map.":"Join a public lobby to invite its players.",x,y+410,17,paper);
        label(survival?"A private room creates a key for this map.":"For a private key, pick a location or use your current map.",x,y+439,16,menuui::muted);
        if(button(x,y+490,278,"Back to MWGames    [Esc]")) selectedGame=-1;
    }
    void drawLibrary(int x,int y,Online& online,bool& menu,const char* micStatus) {
        label("Game library",x,y+19,28,paper);
        bool connecting=online.plaza && !online.ready;
        if(selectedGame>=0 && !connecting && !online.proposing()) {
            gameDetails(x,y,online);
            return;
        }
        button(x,y+64,180,"MWGames",Style::Primary);
        if(!connecting) {
            if(button(x+196,y+64,180,"Steam")) browser=1;
            if(button(x+392,y+64,180,"Battle.net")) browser=2;
        }
        for(int i=0;i<4;i++) {
            int left=x+i*146;
            Rectangle card{float(left),float(y+116),134,133};
            bool over=!connecting && !online.proposing() && CheckCollisionPointRec(GetMousePosition(),card);
            DrawRectangleRounded(card,.09f,6,over?mint:menuui::line);
            library::thumbnail(left,y+116,i,134.f/180);
            label(title(AirMode(i)),left+7,y+195,15,over?ink:paper,true);
            label(i==2?"2-4 players":"1-4 players",left+7,y+218,14,over?ink:menuui::muted);
            if(over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { roadError.clear(); selectedGame=i; }
        }
        if(connecting) {
            label("Joining the public lobby...",x,y+274,20,mint);
            label(fit(plazaHome.name(),18,560).c_str(),x,y+316,18,paper);
        } else if(!online.plaza) {
            label("Select a game to play solo or host a private room.",x,y+270,17,paper);
            DrawRectangle(x,y+310,572,1,menuui::line);
            label("Offline lobby",x,y+328,20,mint,true);
            label(fit(notice.empty()?"Join a public lobby to invite nearby players.":notice,17,566).c_str(),
                  x,y+362,17,menuui::muted);
        } else {
            if(online.proposing()) {
                bool air=online.proposedFlight!=AirMode::None;
                if(online.advertised() && !online.steamParty && (!air || online.waiting)) {
                    if(button(x,y+260,180,online.proposedFlight==AirMode::Street?"Start race":air?"Start flight":"Start survival",Style::Primary)) launch=-1;
                } else label(online.steamParty?"Voice party":"Waiting for players",x,y+271,17,mint,true);
                label(TextFormat("%s   +%d",online.steamParty?"Voice":title(online.proposedFlight),online.waiting),x+190,y+271,16,paper);
                if(button(x+392,y+260,180,online.steamParty?"End voice party":"Cancel invitation",Style::Leave)) online.cancelProposal();
            } else {
                int slot=0;
                for(int i=0;i<4;i++) if(!online.offer(i).empty()) {
                    auto name=online.steamOffer(i)?"voice party":title(online.flightOffer(i));
                    if(button(x+196*slot++,y+260,180,TextFormat("Join P%d  %s",i+1,name),Style::Primary)) {
                        launch=i;
                        return;
                    }
                }
                if(!slot) label(fit(online.proposalError.empty()?"Select a game to play solo, invite the lobby or create a private key.":online.proposalError,16,560).c_str(),
                               x,y+271,16,online.proposalError.empty()?menuui::muted:ORANGE);
            }
            DrawRectangle(x,y+310,572,1,menuui::line);
            label(fit(plazaHome.name(),19,415).c_str(),x,y+325,19,paper,true);
            auto count=TextFormat("%d / 4 players",online.partyVoice()?online.waiting+1:online.count());
            label(count,x+572-menuui::width(count,17,true),y+326,17,mint,true);
            bool changingRoom=!online.proposing() && CheckCollisionPointRec(GetMousePosition(),
                {float(x+146),float(y+429),134,40});
            label(changingRoom?"Opening Private rooms leaves this public lobby.":
                  TextFormat("%s   /   %s",online.partyVoice()?"Party voice":"Nearby players within 25 m",micStatus),
                  x,y+353,16,changingRoom?ORANGE:menuui::muted);
            int left=x;
            if(!online.partyVoice()) for(int i=0;i<4;++i) if(online.visitor(i)) {
                if(button(left,y+380,180,TextFormat("%s player %d",online.muted(i)?"Unmute":"Mute",i+1))) online.toggleMute(i);
                left+=196;
            }
        }
        if(!connecting && button(x,y+429,134,"Locations")) maps=true;
        if(!online.proposing() && !connecting && button(x+146,y+429,134,"Private rooms")) privateRooms=true;
        if(!online.proposing() && !connecting && button(x+292,y+429,134,"Server")) settings.show(server);
        if(!connecting && button(x+438,y+429,134,"PC games")) browser=0;
        if(online.plaza) {
            if(button(x,y+490,180,"Leave public lobby",Style::Leave)) leavePublic=true;
        } else if(button(x,y+490,180,"Join public lobby")) visit(online);
        if(!connecting && !online.proposing() && button(x+196,y+490,180,"Join with key")) {
            privateRooms=true;
            editingCode=true;
        }
        if(button(x+392,y+490,180,"Back to world    [L]")) menu=false;
    }
    void draw(int x,int y,Online& online,bool& menu,const World& scene,const char* micStatus) {
        if(online.plaza || (libraryOpen && !online.busy())) {
            drawLibrary(x,y,online,menu,micStatus);
            return;
        }
        label(online.flight.active()?online.flight.name():online.plazaGame?"Game party":online.busy() && online.lobby?"Social lobby":"Private rooms",x,y+20,28,paper);
        if(!online.busy()) {
            if(button(x+442,y+14,130,"Library")) { libraryOpen=true; return; }
            auto input=[&](int top,bool code,const char* hint,string& text) {
                int w=code?383:572;
                Rectangle rect{float(x),float(top),float(w),42};
                if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(),rect))
                    editingCode=code;
                menuui::input(x,top,w,text,hint,editingCode==code);
            };
            if(IsKeyPressed(KEY_TAB)) editingCode=!editingCode;
            auto& field=editingCode?invite:server;
            editQuery(field);
            auto split=field.find('#');
            if(split!=string::npos) {
                auto address=field.substr(0,split);
                invite=field.substr(split+1);
                server=move(address);
                editingCode=true;
            }
            for(char& c:invite) if(c>='a' && c<='z') c-=32;
            label("Join with an access key",x,y+76,19,mint,true);
            input(y+104,true,"Paste an invite or 10-character code",invite);
            bool join=button(x+395,y+105,177,"Join room",Style::Primary) ||
                      (editingCode && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)));
            DrawRectangle(x,y+166,572,1,menuui::line);
            label("Host a private room",x,y+183,19,mint,true);
            label("Share your invite after creating the room.",x,y+212,16,menuui::muted);
            bool lobby=button(x,y+241,278,"Create social lobby");
            bool create=button(x+294,y+241,278,"Create survival game");
            if(lobby || create || join) {
                if(server.empty()) notice="Enter the address of your group's relay server.";
                else if(join && (invite.size()!=10 || invite.find_first_not_of("ABCDEFGHJKLMNPQRSTUVWXYZ23456789")!=string::npos))
                    notice="Enter the ten-character code from the host.";
                else { notice.clear(); online.connect(server,join?invite:"",lobby); }
            }
            label(fit("Social lobby map: "+home.name(),17,560).c_str(),x,y+296,17,paper);
            bool useMap=button(x,y+323,278,"Use current map");
            bool reset=button(x+294,y+323,278,"Reset to La Laguna");
            if(useMap || reset) {
                LobbyPlace next=reset?LobbyPlace{}:LobbyPlace{scene.geographic,scene.latitude,scene.longitude};
                if(next.save()) { home=next; notice="Default lobby saved."; }
                else notice="Could not save the default lobby.";
            }
            label("Relay server",x,y+378,17,mint,true);
            input(y+404,false,"Enter a trusted server hostname",server);
            label(fit(notice.empty()?"Private invites share the host's map with other players.":notice,16,565).c_str(),
                  x,y+452,16,notice.empty()?menuui::muted:ORANGE);
            if(button(x,y+490,278,"Locations")) open=false;
            if(button(x+294,y+490,278,"Join public lobby")) {
                if(server.empty()) notice="Enter a relay server.";
                else visit(online);
            }
            return;
        } else {
            if(online.connected()) {
                if(online.steamParty) {
                    label("Game voice party",x,y+114,26,mint);
                    label("Choose a title in PC games. Your mic setting carries over.",x,y+174,17,paper);
                    label("Everyone launches their own copy. The host can end the party.",x,y+213,17,menuui::muted);
                    label(TextFormat("Party voice   /   %s",micStatus),x,y+253,17,mint);
                    return;
                }
                if(online.plazaGame) {
                    if(online.flight.active()) {
                        library::thumbnail(x,y+82,int(online.flight.mode),1.5f);
                        label(online.flight.name(),x+294,y+127,26,mint,true);
                    } else library::cover(x,y+82);
                    label(online.running?"In game":"Waiting for the party leader to launch",x,y+246,20,mint);
                    label(TextFormat("Party voice   /   %s",micStatus),x,y+288,18,paper);
                    int left=x;
                    for(int i=0;i<4;++i) if(online.visitor(i)) {
                        if(button(left,y+346,180,TextFormat("%s P%d",online.muted(i)?"Unmute":"Mute",i+1)))
                            online.toggleMute(i);
                        left+=196;
                    }
                    if(online.running && button(x+294,y+490,278,"Resume game",Style::Primary)) menu=false;
                    return;
                }
                label(online.host()?"Share this access key":"Private room",x,y+101,19,mint);
                label(online.code.c_str(),x,y+138,38,paper);
                if(online.canTravel() && button(x+386,y+193,186,"Locations")) maps=true;
                if(button(x+386,y+134,186,GetTime()<copiedUntil?"Copied!":"Copy invite")) {
                    SetClipboardText((server+"#"+online.code).c_str());
                    copiedUntil=GetTime()+2;
                }
                label(TextFormat("%d / 4 connected    %d ready",online.count(),online.readyCount()),x,y+220,22,mint);
                label(fit(server,18,552).c_str(),x,y+260,18,paper);
                if(online.flight.active()) {
                    label(online.flight.street()?"Pass the gold gates in order. Pick 1 car or 2 bike at the start.":online.flight.race()?"Pass the gold hoops in order. First to finish wins.":
                          "Hold Space to fire. Three hits down a plane. First to 3 wins.",x,y+315,18,paper);
                    bool ready=online.readyCount()>=2 && online.readyCount()==online.count();
                    label(online.running?"M opens this room. The match continues while you browse.":
                          !ready?"Waiting for at least two players and all maps to load.":
                          online.host()?"Ready to start.":"Waiting for the host to start.",x,y+361,17,mint);
                    if(online.ready && (online.running || (online.host() && ready)) &&
                       button(x+294,y+490,278,online.flight.street()?(online.running?"Resume race":"Start race"):online.running?"Resume flight":"Start flight",Style::Primary)) {
                        online.running=true;
                        menu=false;
                    }
                    return;
                }
                label(online.lobby?"No combat. Stay within 25 m to hear each other.":
                         online.running?"The match continues while this menu is open.":
                         online.host()?"Wait for your friends, then start the match.":"Waiting for the host...",x,y+324,18,paper);
                label(online.lobby?"Voice follows your sound settings. F8 opens sound controls.":
                         "Stay in this 500 m district. Leaving returns you to solo play.",x,y+361,16,paper);
                if(online.host() && online.ready && online.running &&
                   button(x,y+405,572,online.lobby?"Start zombie survival here":"End match and return to social lobby",online.lobby?Style::Normal:Style::Leave))
                    switchMode=true;
                if(online.ready && (online.host() || online.running) &&
                   button(x+294,y+490,278,online.lobby?"Enter lobby":online.running?"Resume game":"Start match",Style::Primary)) {
                    online.running=true;
                    menu=false;
                }
            } else label("Connecting to the relay...",x,y+177,22,mint);
        }
        label(fit(notice,16,562).c_str(),x,y+455,16,ORANGE);
    }
};

// Frame the whole cathedral on arrival. Blend back to the usual player-centred
// view as the player walks away, turns the camera or zooms in.
static Camera3D streetCamera(const World& world,Point player,Point back,float zoom,float elevation,float tilt=0) {
    if(tilt!=0) {
        float angle=clamp(atanf(slopeFor(zoom))+tilt,.18f,1.46f);
        auto cam=cameraAt(player,back,zoom,elevation);
        cam.position=at(player+back*(460*cosf(angle)),elevation+1+460*sinf(angle));
        return cam;
    }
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

static void testSteam() {
    steam::testBattle();
    steam::Session session{42};
    steam::Browser browser({});
    browser.catalog.games={{42,"Test Alpha",{}},{23,"Test Beta",{}}};
    auto check=[](bool ok){ if(!ok) throw runtime_error("Steam library regression"); };
    check(steam::uri(42)=="steam://rungameid/42" && steam::uri(0).empty());
    check(session.transmit(Voice::Open,100,true,false));
    check(!session.transmit(Voice::Open,100,false,false));
    check(!session.transmit(Voice::Open,0,true,true));
    check(!session.transmit(Voice::Muted,100,true,true));
    check(!session.transmit(Voice::Push,100,true,true));
    check(!session.transmit(Voice::Push,100,true,false) && session.transmit(Voice::Push,100,true,true));
    check(!session.transmit(Voice::Muted,100,true,true) && !session.transmit(Voice::Push,100,true,true));
    session.transmit(Voice::Push,100,true,false);
    check(!session.transmit(Voice::Push,100,false,true) && !session.transmit(Voice::Push,100,true,true));
    browser.catalog.games.push_back({(1ULL<<32)+1,"Diablo",{}});
    browser.provider=2;
    check(browser.matches()==vector<int>{2});
    browser.provider=1;
    check(browser.matches()==vector<int>({0,1}));
    browser.provider=0;
    browser.query="bEt";
    check(browser.matches()==vector<int>{1});
    browser.query.clear();
    browser.filter=steam::Browser::Favourites;
    browser.history.favourites.insert(42);
    check(browser.matches()==vector<int>{0});
    browser.filter=steam::Browser::Recent;
    for(auto id:{23,42,23}) browser.history.remember(id);
    check(browser.matches()==vector<int>{1,0} && browser.history.recent.size()==2);
}

static int run(int argc,char** argv) {
    if(argc==2 && string(argv[1])=="--check-games") {
        auto catalog=steam::installed();
        for(auto& game:catalog.games)
            cout<<(game.battle()?"Battle.net "+steam::battleArgs(game.id):steam::uri(uint32_t(game.id)))<<" | "<<game.name<<endl;
        if(!catalog.error.empty()) cerr<<catalog.error<<endl;
        return 0;
    }
    if((argc==2 || argc==3) && string(argv[1])=="--check-steam") {
        auto catalog=steam::scan(argc==3?filesystem::u8path(argv[2]):filesystem::path{});
        for(auto& game:catalog.games)
            cout<<steam::uri(uint32_t(game.id))<<" | "<<game.name<<" | "<<steam::artwork(game.cover).width<<endl;
        if(!catalog.error.empty()) cerr<<catalog.error<<endl;
        return 0;
    }
#ifdef _WIN32
    if(argc==4 && string(argv[1])=="--verify-update") { updates::verify(argv[2],argv[3]); return 0; }
    if(argc==2 && string(argv[1])=="--test-update-feed") { updates::testFeed(multiplayer::startup()); return 0; }
    if(argc==2 && string(argv[1])=="--test") updates::test();
#endif
    if((argc==2 || argc==3) && string(argv[1])=="--test-online") {
        testOnline(argc==3?argv[2]:nullptr);
        return 0;
    }
    if(argc==2 && string(argv[1])=="--check-district") { checkDistrict(); return 0; }
    if(argc==2 && string(argv[1])=="--test-survivors") { testWalker(); return 0; }
    if(argc==4 && string(argv[1])=="--test-character-save") {
        testCharacterSave(argv[2],filesystem::u8path(argv[3]));
        return 0;
    }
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
    if(argc==2 && string(argv[1])=="--test") { multiplayer::test(); testVehicles(); testSteam(); testLobbyPlace(); testWeather(); testCutaway(); testClock(); testFacades(); testWorld(); testStream(); testWalker(); testEncounter(); testNavigation(); return 0; }
    if(argc==4 && string(argv[1])=="--weather") return checkWeather(stod(argv[2]),stod(argv[3]));
    if(argc==4 && string(argv[1])=="--check-flight-overview") {
        double lat=stod(argv[2]),lon=stod(argv[3]);
        atomic<bool> cancel{false};
        auto map=loadFlightOverview(lat,lon,cos(lat*DEG2RAD),{},cancel);
        int count[4]={};
        for(auto& pixel:map.pixels) for(int i=0;i<4;i++) count[i]+=pixel[i]>0;
        cout<<"Overview texels: urban "<<count[0]<<" forest "<<count[1]<<" roads "<<count[2]<<" water "<<count[3]
            <<" lit "<<count_if(map.lights.begin(),map.lights.end(),[](unsigned char v){return v!=0;})<<endl;
        return 0;
    }
    if(argc==4 && string(argv[1])=="--check-flight-terrain") {
        double lat=stod(argv[2]),lon=stod(argv[3]);
        atomic<bool> cancel{false};
        auto grid=loadFlightTerrain(lat,lon,cos(lat*DEG2RAD),{},cancel);
        auto bounds=minmax_element(grid.metres.begin(),grid.metres.end());
        cout<<"Regional elevations "<<*bounds.first<<" to "<<*bounds.second
            <<" across "<<2*grid.radius<<" m"<<endl;
        return 0;
    }
    if(argc==4 && string(argv[1])=="--check-stream") { checkStream(stod(argv[2]),stod(argv[3])); return 0; }
    if(argc==4 && string(argv[1])=="--fetch") {
        auto w=loadWorld(stod(argv[2]),stod(argv[3]));
        int parts=0,shapes=0,heights=0,holes=0,doors=0;
        for(auto& b:w.blocks) {
            parts+=b.part; shapes+=b.mappedShape; heights+=b.mappedHeight;
            holes+=int(b.holes.size()); doors+=int(b.entrances.size());
        }
        cout<<"Surveyed buildings "<<w.surveyedBuildings<<endl;
        cout<<"Street lamps "<<w.lamps.size()<<"   lit roads "<<count_if(w.roads.begin(),w.roads.end(),[](auto& r){return r.lit;})<<endl;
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
    bool creatorPreview=smoke && argc==3 && string(argv[2])=="creator";
    bool smallCockpit=smoke && argc==3 && (string(argv[2])=="cockpit-small" || string(argv[2])=="driving-small");
    bool smallMenus=creatorPreview || (smoke && argc==3 && string(argv[2])=="menus-small");
    bool battlePreview=smoke && argc==3 && string(argv[2])=="battlenet";
    bool steamPreview=battlePreview || (smoke && argc==3 && string(argv[2])=="steam");
    bool cancelPreview=smoke && argc==5 && string(argv[2])=="cancel-location";
    bool locationPreview=cancelPreview || (smoke && argc==5 && string(argv[2])=="location");
    bool menuPreview=smallMenus || (smoke && argc==3 && string(argv[2])=="menus");
    InitWindow((smallMenus || smallCockpit)?800:1280,(smallMenus || smallCockpit)?600:800,"MapWalker " MAPWALKER_VERSION);
    if(!IsWindowReady()) return 1;
    if(check) {
        int result=checkPhotos?checkFacades():waterCheck?checkWater():checkLight?checkLighting():checkLayers();
        CloseWindow();
        return result;
    }
    menuui::load();
    SetWindowMinSize(800,600);
    if(!benchmark) SetTargetFPS(60);
    SetExitKey(KEY_NULL);
    bool updatePreview=smoke && argc==3 && string(argv[2])=="update";
    bool failedCheckPreview=smoke && argc==3 && string(argv[2])=="update-unavailable";
    bool loadingPreview=argc==3 && string(argv[1])=="--smoke" && string(argv[2])=="loading";
    bool defaultPreview=argc==3 && string(argv[1])=="--smoke" && string(argv[2])=="default";
    bool travelPreview=argc==3 && string(argv[1])=="--smoke" && string(argv[2])=="lobby-travel";
    bool libraryPreview=travelPreview || (argc==3 && string(argv[1])=="--smoke" && string(argv[2])=="library");
    string travelCode;
    RoomMenu room;
    if(smoke) room.plazaHome={};
    if(libraryPreview) room.server="http://127.0.0.1:8787";
    string message;
    bool stopStartup=false;
    auto startup=[&] {
        atomic<bool> offline{loadingPreview || updatePreview || failedCheckPreview};
        bool checking=false;
#ifdef _WIN32
        // Check alongside map loading, before joining a room or starting audio.
        atomic<bool> cancelCheck{false};
        future<updates::Release> offer;
        if(!smoke || updatePreview || failedCheckPreview) {
            offer=async(launch::async,[&] {
                if(updatePreview) return updates::Release{"1.10.0","",80000000,Relay::url(multiplayer::official)};
                if(failedCheckPreview) throw runtime_error("Simulated unavailable update feed");
                return updates::check(room.server,cancelCheck);
            });
            checking=true;
        }
#endif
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
        for(;;) {
            if(IsKeyPressed(KEY_ESCAPE)) offline=true;
#ifdef _WIN32
            if(checking && offer.wait_for(chrono::seconds(0))==future_status::ready) {
                checking=false;
                updates::Release release;
                try { release=offer.get(); }
                catch(const exception& e) { TraceLog(LOG_WARNING,"Update check skipped: %s",e.what()); }
                if(!release.version.empty() && updatePrompt(release,updatePreview)) {
                    stopStartup=true;
                    offline=true;
                    return World{};
                }
            }
#endif
            bool loaded=task.wait_for(chrono::seconds(0))==future_status::ready;
            BeginDrawing();
            ClearBackground({18,35,45,255});
            auto status=offline?MapStage::Start:progress.load();
            if(loaded && checking) {
                const char* text="Checking for updates...";
                label(text,(GetScreenWidth()-menuui::width(text,22))/2,GetScreenHeight()/2-11,22,mint);
            } else loadingPanel(GetScreenWidth()/2,GetScreenHeight()/2,status==MapStage::Start?"":room.plazaHome.name(),status,GetTime()-start,true);
            EndDrawing();
            if(WindowShouldClose()) {
#ifdef _WIN32
                cancelCheck=true;
#endif
                stopStartup=true;
                offline=true;
                return World{};
            }
            if(loaded && !checking) break;
        }
        if(!offline && progress==MapStage::Start) message="Lobby map unavailable. Loaded the offline district.";
        return task.get();
    };
    bool mappedRacePreview=smoke && argc==3 && string(argv[2])=="street-map";
    World world=(!smoke || mappedRacePreview || loadingPreview || defaultPreview || libraryPreview || updatePreview || failedCheckPreview)?startup():demo();
    if(stopStartup || updatePreview || failedCheckPreview) {
        if(!stopStartup) TraceLog(LOG_INFO,"Startup completed after update check");
        menuui::unload();
        CloseWindow();
        return stopStartup && smoke ? 1 : 0;
    }
    if(loadingPreview) TakeScreenshot("startup.png");
    Point player=world.spawn;
    float yaw=.58f,zoom=22,previousZoom=22;
    if(world.cathedralView) { yaw=lagunaYaw; zoom=previousZoom=lagunaZoom; }
    Walker walker;
    const auto characterPath=preferenceFile("MapWalker-character.dat");
    if(!smoke) restoreCharacter(characterPath,walker);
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
    bool edgePreview=preview=="plane-edge";
    bool regionPreview=preview=="region" || preview=="region-night";
    bool pitchPreview=preview=="pitch";
    bool rollPreview=preview=="roll";
    bool groundPreview=preview=="region-ground";
    Cockpit cockpit;
    bool cessnaPreview=preview=="cessna400" || preview=="cessna400-cockpit";
    bool cockpitPreview=preview=="cockpit-small" || preview=="cockpit" || preview=="cessna400-cockpit";
    bool drivingPreview=preview=="driving" || preview=="driving-small";
    bool planePreview=cockpitPreview || cessnaPreview || preview=="plane" || edgePreview || regionPreview || pitchPreview || rollPreview;
    bool streetPreview=mappedRacePreview || preview=="street";
    bool airPreview=streetPreview || preview=="sky-race" || preview=="dogfight";
    bool vehiclePreview=airPreview || drivingPreview || preview=="vehicles" || planePreview;
    float rideZoom=10,orbit=0,walkTilt=0,rideTilt=0;
    optional<float> chaseYaw;
    float peekYaw=0,peekTilt=0;
    bool dragging=false;
    string rideNotice;
    double rideNoticeUntil=0;
    MouseLook mouse;
    Survivor previewCharacter=Survivor::Count;
    // --smoke flux already exercises the in-world player.
    for(int i=int(Survivor::Flux)+1;i<int(Survivor::Count);i++)
        if(preview==TextToLower(survivorName(Survivor(i)))) previewCharacter=Survivor(i);
    bool previewRoster=preview=="roster" || previewCharacter!=Survivor::Count;
    if(previewRoster) picker.open(preview=="roster"?Survivor::Helix:previewCharacter);
    if(creatorPreview) { picker.open(Survivor::Flux); picker.creatorOpen=true; }
    if(smoke && argc>=4 && !locationPreview) {
        world=loadWorld(stod(argv[2]),stod(argv[3]));
        player=world.spawn;
        menu=false;
        if(argc>=5) yaw=stof(argv[4]);
        if(argc>=6 && string(argv[5])=="firstperson") {
            firstPerson=true;
            mouse.yaw=yaw;
            if(argc>=7) mouse.pitch=clamp(stof(argv[6]),-1.45f,1.45f);
        } else zoom=argc>=6?stof(argv[5]):115;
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
    } else if(preview=="streetlights") {
        for(float z=-230;z<245;z+=28) {
            world.lamps.push_back({-5.6f,z});
            world.lamps.push_back({5.6f,z+11});
        }
        for(auto& road:world.roads) road.lit=road.width==10;
        buildLand(world);
        menu=false;
        firstPerson=true;
        mouse.face({0,1});
        mouse.pitch=.03f;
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
    } else if(groundPreview) {
        world={};
        buildLand(world);
        menu=false;
        player={};
        firstPerson=true;
        mouse.face({0,1});
        mouse.pitch=.06f;
    } else if(vehiclePreview) {
        if(planePreview) {
            world={};
            world.roads.push_back({{{0,-250},{0,250}},28,Finish::Asphalt,true});
            addArea(world.water,{{22,-250},{250,-250},{250,250},{86,250},{25,100},{45,40}});
            buildLand(world);
        }
        menu=false;
        player={};
    } else if(defaultPreview) {
        if(world.cathedralView) checkLagunaView(world);
        menu=false;
    } else if(smoke && !steamPreview && !menuPreview && !previewRoster && !loadingPreview && !coopPreview && !libraryPreview && argc==3 && string(argv[2])!="edge") {
        field=argv[2];
        matches=searchPlaces(field);
    }
    optional<FlightTerrain> previewTerrain;
    if(regionPreview || groundPreview || cockpitPreview || (airPreview && !streetPreview)) {
        // Repeatable ridges and a coast across every level of the terrain mesh.
        auto& grid=previewTerrain.emplace();
        for(int z=0;z<=grid.cells;z++) for(int x=0;x<=grid.cells;x++) {
            float u=(x-grid.cells/2)*grid.step,v=(z-grid.cells/2)*grid.step;
            float ridge=sinf(u*.0007f)+cosf(v*.0006f)+.5f*sinf((u+v)*.0011f);
            grid.node(x,z)=1+clamp((hypotf(u,v)-600)/6000,0.f,1.f)*(850+ridge*750-u*.045f);
        }
    }
    MapStream stream(move(world),move(previewTerrain),regionPreview || benchmark?
                     make_shared<FlightOverview>(previewFlightOverview()):nullptr);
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
    bool live=!smoke || libraryPreview || locationPreview || checkBattle || bloodPreview || levelPreview || projectiles || minimiPreview || eyePreview || coopPreview;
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
    if(vehiclePreview) online.lobby=true;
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
    atomic<bool> cancelLoad{false};
    future<World> job;
    steam::Browser games(preferenceFile("MapWalker-steam.txt"));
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
    if(menuPreview || steamPreview) menu=room.open=room.libraryOpen=online.lobby=true;
    if(steamPreview) { games.provider=battlePreview?2:1; games.open(); }
    if(locationPreview) {
        online.lobby=true;
        field="Test location";
        matches.push_back({field,"",stod(argv[3]),stod(argv[4])});
    }
    auto cabinet=library::cabinet(stream);
    auto airfield=airportPlane(stream,Ride::Plane);
    auto cessnaAirfield=airportPlane(stream,Ride::Cessna400,airfield?optional<Point>(airfield->centre):optional<Point>{});
    auto refreshAirfield=[&] {
        airfield=airportPlane(stream,Ride::Plane);
        cessnaAirfield=airportPlane(stream,Ride::Cessna400,airfield?optional<Point>(airfield->centre):optional<Point>{});
    };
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
        games.visible=false;
        room.selectedGame=-1;
        if(online.flight.active()) {
            stream.returnToStart(player);
            cabinet=library::cabinet(stream);
            refreshAirfield();
            cockpit.active=false;
            orbit=rideTilt=0;
        }
        bool publicSession=online.plaza || online.plazaGame;
        bool rejoin=online.plazaGame && !games.session.active() && (!smoke || partyPreview);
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
    auto launchFlight=[&] {
        if(room.pending==AirMode::Street && !online.flight.road.generate(stream,streetPreview?42:GetRandomValue(1,9999999))) {
            message="No drivable loop here. Choose another location.";
            menu=true;
            room.open=false;
            matches.clear();
            field.clear();
            return;
        }
        online.lobby=true;
        online.flight.mode=room.pending;
        room.pending=AirMode::None;
        field.clear();
        matches.clear();
        selected=0;
        room.open=true;
        room.libraryOpen=false;
        room.notice.clear();
        restart();
        if(room.hostFlight) {
            online.connect(room.server,"",true);
            menu=true;
        } else {
            soloGame=true;
            online.newFlight(stream);
            menu=false;
        }
    };
    if(streetPreview) {
        if(mappedRacePreview && !stream.active().geographic) throw runtime_error("No cached streets");
        room.pending=AirMode::Street;
        launchFlight();
        if(!online.flight.street()) throw runtime_error("No street circuit");
        if(mappedRacePreview) online.flight.road.testLap(stream);
    } else if(airPreview) {
        room.pending=AirMode::Race;
        launchFlight();
        online.flight.start(preview=="sky-race"?AirMode::Race:AirMode::Dogfight,382956,520);
        online.flight.time=1;
    }
    string destination;
    double loadStart=0;
    auto beginLoad=[&](string name,MapStage first) {
        cancelLoad=false;
        message.clear();
        stream.stop();
        destination=move(name);
        loadStart=GetTime();
        stage=first;
    };
    auto request=[&](string name,double lat,double lon) {
        beginLoad(move(name),MapStage::Cache);
        job=async(launch::async,[&,lat,lon] {
            struct Reset { ~Reset(){ streamCancel=nullptr; } } reset;
            streamCancel=&cancelLoad;
            return loadWorld(lat,lon,&stage);
        });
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
    float previewAngle=smoke && argc>=7 && !firstPerson?stof(argv[6]):-0.85f;
    int frames=0;
    int partyFrames=0;
    constexpr int warmup=6,samples=36,period=warmup+samples;
    double started=0,shadowSeconds=0,sceneSeconds=0;
    const char* views[]={"street","pond","overview","avenue","flight"};
    while(!WindowShouldClose()) {
        if(picker.active) {
            if(voice.transmitting) voice.stop();
            if(picker.frame(walker) && !smoke && !saveCharacter(characterPath,walker))
                message="Character selected, but could not save it for next time.";
            if(creatorPreview && picker.creatorOpen) {
                TakeScreenshot("creator.png");
                picker.creatorOpen=false;
                continue;
            }
            if(menuPreview) { TakeScreenshot("characters.png"); break; }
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
        if(job.valid() && job.wait_for(chrono::seconds(0))==future_status::ready) {
            try {
                World next=job.get();
                if(cancelLoad) throw runtime_error("Cancelled");
                stream.reset(move(next));
                cabinet=library::cabinet(stream);
                refreshAirfield();
                snowpack={};
                air={};
                restart();
                if(!stream.active().geographic) { yaw=.58f; zoom=22; }
                if(stream.active().santaCruzView) { yaw=2.94f; zoom=113; }
                if(stream.active().cathedralView) { yaw=lagunaYaw; zoom=lagunaZoom; }
                if(stream.active().concepcionView) { yaw=concepcionYaw; zoom=concepcionZoom; }
                if(room.pending!=AirMode::None) launchFlight();
                else if(online.canTravel()) {
                    online.travel(stream.active(),encounter);
                    room.open=true;
                    room.libraryOpen=online.plaza;
                    field.clear();
                    matches.clear();
                    selected=0;
                    menu=false;
                } else if(online.busy()) enterRoom();
                else {
                    // A successful local load enters the new district. Keep the
                    // search results only on failure so the player can retry.
                    field.clear();
                    matches.clear();
                    selected=0;
                    menu=false;
                }
            }
            catch(const exception& e) {
                if(cancelLoad && online.busy() && !online.ready) {
                    room.open=menu=true;
                } else if(online.busy() && !online.canTravel()) leaveRoom(e.what());
                else {
                    message=cancelLoad?"Loading cancelled. Your previous map is still available.":e.what();
                    menu=true;
                    room.open=false;
                }
            }
        }
        if(lookup.valid() && lookup.wait_for(chrono::seconds(0))==future_status::ready) {
            try {
                matches=lookup.get();
                if(matches.empty()) message="No matches. Add a city or country and try again.";
            } catch(const exception& e) { message=e.what(); }
        }
        if(online.busy() && (!job.valid() || online.canTravel())) {
            try {
                bool wasRunning=online.running;
                online.poll(encounter,gameClock);
                if(!online.ready && job.valid()) {
                    // The private host started a match during our trip. Discard
                    // this result before loading the newly advertised map.
                    cancelLoad=true;
                } else if(!online.ready && (online.host() || online.offered || (online.plaza && online.connected()))) {
                    room.open=true;
                    const auto& current=stream.active();
                    if(online.plaza && !room.plazaHome.matches(current)) {
                        request(room.plazaHome.name(),room.plazaHome.lat,room.plazaHome.lon);
                    } else if(online.host() && online.lobby && !online.flight.active() && !room.home.matches(current)) {
                        if(room.home.geographic) request(room.home.name(),room.home.lat,room.home.lon);
                        else {
                            beginLoad("Offline district",MapStage::Geometry);
                            job=async(launch::async,demo);
                        }
                    } else if(auto arrival=online.arrival(); !online.host() && online.geographic &&
                       (!current.geographic || current.latitude!=arrival.lat || current.longitude!=arrival.lon ||
                        current.scale!=arrival.scale)) {
                        if(!arrival.offset.x && !arrival.offset.z) request("Host's district",arrival.lat,arrival.lon);
                        else {
                            beginLoad("Host's current section",MapStage::Download);
                            job=async(launch::async,[arrival,&cancelLoad] {
                                auto section=loadSection(arrival.lat,arrival.lon,arrival.scale,{},cancelLoad);
                                section.place();
                                return section;
                            });
                        }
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
        // While another game owns the screen the relay threads keep their last snapshots.
        // Pump window events and party audio without rendering the district.
        bool resumed=false;
        if(games.session.active()) {
            auto& session=games.session;
            if(!IsWindowMinimized() || session.ended(GetTime())) {
                if(IsWindowMinimized()) RestoreWindow();
                ClearWindowState(FLAG_WINDOW_ALWAYS_RUN);
                session={};
                resumed=true;
                voice.stop();
                releaseTalk=true;
                menu=true;
            } else {
                // An invitation can finish connecting after the launch click.
                if(online.plaza && online.ready) {
                    try { online.publish(encounter,gameClock,walker,player,mouse,false); }
                    catch(const exception& e) { leaveRoom(e.what()); continue; }
                }
                if(wasPartyVoice!=online.partyVoice()) {
                    voice.stop();
                    session.armed=false;
                    wasPartyVoice=online.partyVoice();
                }
                bool channel=online.partyVoice() || (online.connected() && !online.publicVoice() && online.lobby);
                bool listen=channel && online.voiceAvailable();
                bool talk=session.transmit(voice.mode,voice.gain,listen,
                                           listen && voice.mode==Voice::Push && steam::talkHeld());
                auto samples=voice.capture(false,talk);
                array<string,4> streams;
                if(online.voiceAvailable()) streams=online.audio(samples);
                voice.play(false,listen,streams,online.distances(player));
                PollInputEvents();
                WaitTime(.015);
                continue;
            }
        }
        if(games.visible || sound) menu=true;
        if(room.settings.open) menu=true;
        else if((IsKeyPressed(KEY_F8) && !job.valid() && !lookup.valid()) ||
           (sound && IsKeyPressed(KEY_ESCAPE))) toggleSound();
        else if(games.visible) {
            if(IsKeyPressed(KEY_ESCAPE)) games.back();
            else if(games.detail<0) {
                auto before=games.query;
                editQuery(games.query);
                if(games.query!=before) games.page=0;
            }
        }
        else if(IsKeyPressed(KEY_ESCAPE)) {
            if(room.pending!=AirMode::None && job.valid()) cancelLoad=true;
            else if(menu && room.open && room.selectedGame>=0) room.selectedGame=-1;
            else if(room.pending!=AirMode::None && !job.valid()) {
                room.selectedGame=int(room.pending);
                room.pending=AirMode::None;
                room.open=room.libraryOpen=true;
            } else if(menu && room.open && !online.busy() && !room.libraryOpen && !soloGame) room.libraryOpen=true;
            else if(!online.busy() || online.running) menu=!menu;
        }
        else if(!sound && !online.flight.active() && room.pending==AirMode::None && online.lobby && (online.plaza || !online.busy()) &&
                (!menu || (room.open && room.libraryOpen)) && IsKeyPressed(KEY_L) &&
                !job.valid() && (!online.busy() || online.ready)) {
            room.open=room.libraryOpen=true;
            menu=!menu;
        }
        else if(!menu && IsKeyPressed(KEY_M)) {
            if(online.canTravel() && !job.valid() && !lookup.valid()) room.open=true;
            if(online.lobby && !online.busy() && !job.valid() && !lookup.valid()) room.open=room.libraryOpen=true;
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
            if(view==3 && frames%period==0) {
                // Measure the long street with the normal walking window
                // resident. Keep loading and worker scheduling out of timings.
                for(int i=0;i<8;i++) {
                    stream.update(player,GetTime(),false,{},nullopt,true);
                    while(stream.busy()) {
                        WaitTime(.002);
                        stream.update(player,GetTime(),true);
                    }
                }
                if(stream.sections().size()!=9) throw runtime_error("Incomplete benchmark district");
                firstPerson=true;
                mouse.face({0,1});
                mouse.pitch=.08f;
            }
            if(view==4 && frames%period==0) {
                firstPerson=false;
                auto& plane=walker.vehicle;
                plane.kind=Ride::Plane;
                plane.mounted=true;
                plane.height=plane.altitude=780;
                plane.centre=player;
                rideZoom=21;
                rideTilt=-.12f;
            }
            if(frames%period==warmup) {
                started=GetTime();
                shadowSeconds=sceneSeconds=0;
            }
        }
        float frameTime=resumed?1.f/60:reloadPreview?1.f/24:(projectiles || minimiPreview || eyePreview)?1.f/60:(benchmark || bloodPreview || checkBattle || combat || gait)?1.f/30:GetFrameTime();
        float dt=min(frameTime,.05f);
        bool playing=!smoke && !menu && !encounter.dead() && !encounter.won() && IsWindowFocused();
        auto& ride=walker.vehicle;
        bool vehiclesAllowed=online.lobby && online.canStream() && (!online.plazaGame || online.flight.active());
        auto& flight=online.flight;
        bool airGame=flight.active() && flight.seed && (soloGame || online.running);
        bool roadRace=airGame && flight.street();
        int pilot=online.pilot();
        auto obstacle=!airGame && (online.plaza || !online.busy())?cabinet:optional<Point>{};
        if(streetPreview && frames==1) { room.racer=Ride::Trail; flight.time=1; }
        if(airGame) {
            if(playing && flight.winner>=0 && (soloGame || online.host()) && IsKeyPressed(KEY_R))
                online.newFlight(stream);
            auto anchor=online.flightOrigin(stream);
            bool retry=playing && flight.race() && flight.flying() && IsKeyPressed(KEY_F);
            if(roadRace && playing && flight.time<0) {
                if(IsKeyPressed(KEY_ONE)) room.racer=Ride::Hatchback;
                if(IsKeyPressed(KEY_TWO)) room.racer=Ride::Trail;
            }
            Point position=player+Point{anchor.x,anchor.z};
            bool reset=roadRace?(ride.kind!=room.racer || abs(position.x)>limit-3 || abs(position.z)>limit-3):
                                (ride.altitude<8 || length(position)>1800);
            if(flight.spawned!=flight.seed || flight.life!=flight.pilots[pilot].livesLost ||
               !ride.mounted || retry || reset) {
                auto spawn=flight.spawn(pilot);
                player={spawn.position.x-anchor.x,spawn.position.z-anchor.z};
                Point previous=stream.origin();
                stream.recenter(player,true);
                Point shift=previous-stream.origin();
                online.crossSection(shift,encounter);
                encounter.rebase(shift);
                ride={};
                ride.kind=roadRace?room.racer:Ride::Plane;
                ride.mounted=true;
                ride.centre=player;
                ride.yaw=atan2f(spawn.nose.x,spawn.nose.z);
                if(roadRace) ride.ground(stream,player);
                else {
                    ride.speed=42;
                    float floor=stream.flightHeight(player);
                    ride.altitude=clamp(spawn.position.y-stream.active().terrain.seaLevelOffset-floor,20.f,Vehicle::ceiling);
                    ride.height=floor+ride.altitude;
                }
                flight.spawned=flight.seed;
                flight.life=flight.pilots[pilot].livesLost;
                chaseYaw.reset();
                rideZoom=roadRace?34.f:20.f;
                orbit=0;
                rideTilt=roadRace?0.f:.13f-flightAngle(ride.altitude);
            }
        }
        if(rollPreview) {
            if(!frames) {
                ride.kind=Ride::Plane;
                ride.mounted=true;
                ride.speed=Vehicle::maxAirspeed;
                ride.height=ride.altitude=120;
                rideZoom=19;
            }
            for(int i=0;i<15;i++) ride.fly(stream,player,1,0,0,false,.05f,{},1);
        } else if(pitchPreview) {
            if(!frames) {
                ride.kind=Ride::Plane;
                ride.mounted=true;
                ride.speed=30;
                ride.height=ride.altitude=65;
                rideZoom=19;
                orbit=1.35f;
            }
            // Raise the nose, coast, level out and descend using the live controls.
            constexpr int inputs[]={20,0,-20,-15};
            for(int i=0;i<abs(inputs[frames]);i++)
                ride.fly(stream,player,0,0,inputs[frames]>0?1.f:-1.f,false,.05f,{});
            for(int i=0;i<8;i++) ride.fly(stream,player,0,0,0,false,.05f,{});
        } else if(edgePreview) {
            // Hold back downloads for a repeatable outbound and return pass.
            if(!frames) {
                ride.kind=Ride::Plane;
                ride.mounted=true;
                player=ride.centre={240,0};
                ride.speed=30;
                ride.height=ride.altitude=65;
            }
            rideZoom=frames==2?31.f:16.f;
            ride.yaw=frames==3?-PI/2:PI/2;
            orbit=frames==2?PI:0;
            constexpr int steps[]={0,10,30,45};
            for(int i=0;i<steps[frames];i++) ride.fly(stream,player,0,0,0,false,.05f,{});
            if(stream.contains(player)!=(frames==0 || frames==3)) throw runtime_error("Flight preview crossing failed");
        } else if(planePreview) {
            if(!airfield) throw runtime_error("No plane on test runway");
            ride=*airfield;
            if(cessnaPreview && cessnaAirfield) ride=*cessnaAirfield;
            ride.mounted=true;
            player=ride.centre;
            rideZoom=frames<2?11.f:24.f;
            orbit=frames==0?2.35f:frames==1?.7f:0;
            if(frames>=2) for(int i=0;i<110;i++) ride.fly(stream,player,1,0,1,false,.05f,{});
            if(frames==3) {
                ride.height=ride.altitude=Vehicle::ceiling;
                ride.pitch=0;
                encounter.zoomRadar(3);
            }
            if(cockpitPreview) {
                cockpit.active=false;
                orbit=0;
                ride.speed=frames?45.f:0.f;
                ride.height=ride.altitude=frames*130.f;
                ride.pitch=frames==2?.095f:0;
                ride.roll=frames==2?.48f:frames==3?PI:0;
            }
            if(regionPreview) {
                ride.pitch=0;
                ride.height=ride.altitude=frames==3?4800.f:frames*1200.f+50;
                rideTilt=frames==3?0.f:frames==2?-.97f:-.34f;
                orbit=frames*1.3f;
            }
        } else if(vehiclePreview && !airPreview) {
            ride={};
            player={};
            if(!ride.mount(frames<2?Ride::Hatchback:Ride::Trail,stream,player,{0,1},{}))
                throw runtime_error("Vehicle preview spawn failed");
            orbit=frames%2?.69f:2.04f;
            rideZoom=ride.car()?4.8f:3.15f;
            if(drivingPreview) cockpit.active=false;
        }
        bool wasMounted=ride.mounted;
        if(playing && vehiclesAllowed && !flight.active()) {
            Point previousOrigin=stream.origin();
            auto note=[&](const char* text){ rideNotice=text; rideNoticeUntil=GetTime()+2; };
            bool boardCessna=!ride.mounted && !ride.plane() && airfield && airfield->nearby(player) && IsKeyPressed(KEY_THREE);
            if(IsKeyPressed(KEY_F) || boardCessna) {
                if(ride.mounted) {
                    if(ride.plane() && ride.altitude>0) note("Land before getting out");
                    else if(abs(ride.speed)>.55f) note("Brake before getting out");
                    else if(!ride.park(stream,player,obstacle)) note("Find room beside the vehicle");
                    else if(firstPerson) mouse.face(ride.forward());
                } else if(!boardCessna && !ride.plane() && cessnaAirfield && cessnaAirfield->nearby(player) &&
                          stream.clearPath(player,cessnaAirfield->centre)) {
                    ride=*cessnaAirfield;
                    player=ride.centre;
                    ride.mounted=true;
                    orbit=0;
                    rideZoom=19;
                } else if(!ride.plane() && airfield && airfield->nearby(player) &&
                          stream.clearPath(player,airfield->centre)) {
                    ride=*airfield;
                    if(boardCessna) {
                        ride.kind=Ride::Cessna400;
                        note("Cessna 400");
                    }
                    player=ride.centre;
                    ride.mounted=true;
                    orbit=0;
                    rideZoom=19;
                } else if(!boardCessna && ride.nearby(player) && stream.clearPath(player,ride.centre)) {
                    player=ride.centre;
                    ride.mounted=true;
                    orbit=0;
                }
            } else if(!ride.mounted && (IsKeyPressed(KEY_ONE) || IsKeyPressed(KEY_TWO))) {
                Ride type=IsKeyPressed(KEY_ONE)?Ride::Hatchback:Ride::Trail;
                Point direction=firstPerson?mouse.back()*(-1):Point{-sinf(yaw),-cosf(yaw)};
                if(!ride.mount(type,stream,player,direction,obstacle)) note("Move to open ground");
                else { orbit=0; rideZoom=ride.car()?10.f:7.f; }
            }
            // The safe door or mounting point can be on the next section.
            stream.recenter(player);
            Point shift=previousOrigin-stream.origin();
            if(shift.x || shift.z) {
                ride.centre=ride.centre+shift;
                ride.ground(stream,ride.centre);
                online.crossSection(shift,encounter);
                encounter.rebase(shift);
                cabinet=library::cabinet(stream);
                refreshAirfield();
                if(online.plaza || !online.busy()) obstacle=cabinet;
            }
        }
        if(!wasMounted && ride.mounted) rideTilt=0;
        if(!ride.mounted || !wasMounted) cockpit.active=false;
        bool switchView=(playing && IsKeyPressed(KEY_V)) || cockpitPreview || drivingPreview || (airPreview && frames==1);
        if(switchView && ride.mounted) {
            cockpit.active=!cockpit.active;
        } else if(switchView) {
            firstPerson=!firstPerson;
            if(firstPerson) mouse.face(walker.facing());
        }
        bool radarCursor=firstPerson && !ride.mounted && IsKeyDown(KEY_LEFT_ALT);
        bool drag=playing && !radarCursor && IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
        bool peek=drag && firstPerson && !ride.mounted;
        bool eyesActive=firstPerson && !ride.mounted && !peek && !encounter.dead() && !encounter.won();
        bool capture=drag || (playing && eyesActive && !radarCursor);
        if(peek && !dragging) { peekYaw=mouse.yaw; peekTilt=0; }
        if(capture!=captured) {
            if(capture) DisableCursor();
            else EnableCursor();
            captured=capture;
        } else if(drag && dragging && cockpit.active) {
            Vector2 delta=GetMouseDelta();
            cockpit.yaw-=delta.x*.004f;
            cockpit.tilt-=delta.y*.004f;
        } else if(drag && dragging) {
            float& angle=ride.mounted?orbit:peek?peekYaw:yaw;
            float& tilt=ride.mounted?rideTilt:peek?peekTilt:walkTilt;
            dragOrbit(angle,tilt,GetMouseDelta(),ride.mounted?rideZoom:zoom,
                      ride.mounted && ride.plane()?ride.altitude:-1.f);
        } else if(captured && !drag && !dragging) mouse.turn(GetMouseDelta());
        dragging=drag;
        float cameraTilt=ride.mounted?rideTilt:peek?peekTilt:walkTilt;
        if(cockpit.active && playing) {
            int turn=IsKeyDown(KEY_Q)-IsKeyDown(KEY_E);
            cockpit.yaw=clamp(cockpit.yaw+turn*dt*1.8f,-1.35f,1.35f);
            cockpit.tilt=clamp(cockpit.tilt,-.38f,.38f);
            if(!drag && !turn) {
                cockpit.yaw*=expf(-12*dt);
                cockpit.tilt*=expf(-12*dt);
            }
        } else if(playing && ride.mounted) {
            orbit+=(IsKeyDown(KEY_E)-IsKeyDown(KEY_Q))*dt*1.8f;
            rideZoom=clamp(rideZoom*powf(.88f,GetMouseWheelMove()),ride.plane()?10.f:ride.car()?4.5f:3.f,36.f);
        } else if(!menu && !eyesActive && !ride.mounted) {
            yaw+=(IsKeyDown(KEY_E)-IsKeyDown(KEY_Q))*dt*1.8f;
            if(IsKeyPressed(KEY_C)) {
                if(zoom<10) zoom=previousZoom;
                else { previousZoom=zoom; zoom=3.2f; }
            }
            zoom=clamp(zoom*powf(.88f,GetMouseWheelMove()),2.8f,180.f);
        }
        Point back=eyesActive?mouse.back():peek?Point{sinf(peekYaw),cosf(peekYaw)}:Point{sin(yaw),cos(yaw)};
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
        bool radarHover=playing && encounter.radarInput(!captured && IsCursorOnScreen());
        Point look{};
        int hovered=-1;
        if(eyesActive) {
            look=back*(-1);
            if(!walker.ranged() && playing) {
                auto sight=mouse.view(player,stream.height(player),walker.stature()).sight;
                hovered=encounter.hover(stream,sight);
            }
        } else if(playing && !ride.mounted && !drag && !radarHover) {
            Ray ray=GetScreenToWorldRay(pixel,streetCamera(stream.active(),player,back,zoom,stream.height(player),cameraTilt));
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
        } else if((playing && !online.lobby && !drag && !radarHover && !radarCursor && (captured || IsCursorOnScreen()) && !walker.attacking() &&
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
        if(ride.mounted) {
            Point origin=stream.origin();
            bool wasMounted=ride.mounted;
            bool advanceFlight=airGame && flight.flying() && (soloGame?playing:online.readyCount()>1);
            if(vehiclesAllowed && (airGame?advanceFlight:playing)) {
                float throttle=playing?float(IsKeyDown(KEY_W)-IsKeyDown(KEY_S)):0.f;
                float steering=playing?float(IsKeyDown(KEY_A)-IsKeyDown(KEY_D)):0.f;
                if(ride.plane()) {
                    ride.fly(stream,player,throttle,steering,
                        playing?float(IsKeyDown(KEY_DOWN)-IsKeyDown(KEY_UP)):0.f,
                        !airGame && IsKeyDown(KEY_SPACE),dt,obstacle,
                        playing?float(IsKeyDown(KEY_RIGHT)-IsKeyDown(KEY_LEFT)):0.f);
                    if(!ride.mounted && !airGame) {
                        rideNotice="Water landing: back at start";
                        rideNoticeUntil=GetTime()+3;
                        orbit=0;
                    }
                }
                else ride.drive(stream,player,throttle,steering,playing && IsKeyDown(KEY_SPACE),dt,obstacle);
            } else if(drivingPreview) {
                ride.turn=frames%2?.65f:0;
                ride.lean=ride.car()?0:ride.turn*.35f;
                ride.speed=frames%2?10.f:0;
            } else if(!ride.plane()) { ride.speed=ride.lean=ride.turn=0; ride.braking=false; }
            Point shift=origin-stream.origin();
            if(shift.x || shift.z) {
                online.crossSection(shift,encounter);
                cabinet=library::cabinet(stream);
                refreshAirfield();
                encounter.rebase(shift);
            }
            if(ride.mounted) {
                float direction=ride.yaw;
                if(ride.plane() && ride.altitude>0) {
                    // Ease behind the new horizontal course after going vertical.
                    Point f=ride.forward();
                    direction=atan2f(f.x,f.z);
                    if(chaseYaw) {
                        float delta=remainderf(direction-*chaseYaw,2*PI);
                        direction=*chaseYaw+clamp(delta,-3.f*dt,3.f*dt);
                    }
                    chaseYaw=remainderf(direction,2*PI);
                } else chaseYaw.reset();
                back=Point{-sinf(direction+orbit),-cosf(direction+orbit)};
            }
        } else if((playing || gait) && (!walker.attacking() || (eyesActive && walker.ranged()))) {
            Point d=movementStep(peek?mouse.back():back,float(IsKeyDown(KEY_D)-IsKeyDown(KEY_A)),
                                 float(IsKeyDown(KEY_W)-IsKeyDown(KEY_S)),
                                 IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT),dt);
            if(gait) {
                Point direction=frames<120?Point{0,1}:frames<140?Point{1,0}:Point{};
                d=direction*(dt*(frames>=66?Walker::runSpeed:Walker::walkSpeed));
            }
            if(length(d)>0) {
                // Don't leave the spawn section during the room handshake.
                if(!online.canStream()) {
                    if(abs(player.x+d.x)>=limit-.1f) d.x=0;
                    if(abs(player.z+d.z)>=limit-.1f) d.z=0;
                }
                Point before=player,origin=stream.origin();
                bool cabinetBlocks=online.lobby && (online.plaza || !online.busy()) && cabinet &&
                    length(player+d-*cabinet)<.84f && length(player+d-*cabinet)<length(player-*cabinet);
                bool planeBlocks=vehiclesAllowed && !ride.plane() &&
                    ((airfield && airfield->blocks(player+d)) || (cessnaAirfield && cessnaAirfield->blocks(player+d)));
                if(!cabinetBlocks && !planeBlocks && !ride.blocks(player+d) && !encounter.blocked(player,player+d)) stream.advance(player,d);
                Point shift=origin-stream.origin();
                if(shift.x || shift.z) {
                    ride.centre=ride.centre+shift;
                    if(ride.kind!=Ride::Foot && stream.contains(ride.centre)) ride.ground(stream,ride.centre);
                    online.crossSection(shift,encounter);
                    cabinet=library::cabinet(stream);
                    refreshAirfield();
                }
                encounter.rebase(shift);
                moved=player-before-shift;
            }
        }
        bool overRegional=ride.mounted && ride.plane() && !stream.contains(player);
        float datum=stream.active().terrain.seaLevelOffset;
        stream.update(player,GetTime(),(menu && !online.running) || job.valid() || !online.canStream() || harbourPreview || edgePreview,
                      online.combatTeammates(),ride.mounted && ride.plane()?optional<Point>{ride.forward()}:nullopt,!smoke);
        if(overRegional) {
            // A download can replace the ground and its vertical reference
            // between frames, even while the controls are paused.
            float ground=stream.flightHeight(player);
            ride.height+=datum-stream.active().terrain.seaLevelOffset;
            ride.altitude=clamp(ride.height-ground,1.f,Vehicle::ceiling);
            ride.height=ground+ride.altitude;
            if(stream.contains(player)) {
                cabinet=library::cabinet(stream);
                refreshAirfield();
            }
        }
        if(airGame && (!menu || online.running))
            online.updateFlight(stream,ride,playing && IsKeyDown(KEY_SPACE),dt);
        if(airPreview && !flight.race()) {
            flight.planes[1]=flight.spawn(1);
            flight.planes[1].position.z=-55;
            flight.planes[1].position.x=26;
        }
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
            report.snowDepthCm=8;
            report.celsius=-4;
            report.air.snow=frames?.5f:0;
            air=report.air;
            report.snowfallCmPerHour=frames?1.f:0.f;
            freshSnow=snowpack.update(report,1800);
        } else if(snowPreview) {
            // Skip ahead between captures, keeping the same overhead view.
            static constexpr float elapsed[]={0,3600,14400,3600,56000,25200};
            report.snowDepthCm=2;
            report.snowfallCmPerHour=frames>0 && frames<3?1.f:0.f;
            report.air.clouds=.7f;
            report.air.snow=report.snowfallCmPerHour*.5f;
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
        if(planePreview && frames==3) {
            air.clouds=.56f;
            windTravel={12,5};
        }
        Point offset=stream.origin();
        lighting.origin={offset.x,scene.terrain.seaLevelOffset,offset.z};
        const Vehicle* stand=vehiclesAllowed && !roadRace && airfield && !ride.plane()?&*airfield:nullptr;
        const Vehicle* secondStand=vehiclesAllowed && !roadRace && cessnaAirfield && !ride.plane()?&*cessnaAirfield:nullptr;
        const Vehicle* nearestStand=stand;
        if(secondStand && (!nearestStand || length(secondStand->centre-player)<length(nearestStand->centre-player)))
            nearestStand=secondStand;
        bool piloting=ride.mounted && ride.plane();
        if(!ride.mounted) cockpit.active=false;
        if(!cockpit.active) cockpit.yaw=cockpit.tilt=0;
        float elevation=piloting?ride.height:stream.height(player);
        float slopeX=stream.height(player+Point{.5f,0})-stream.height(player-Point{.5f,0});
        float slopeZ=stream.height(player+Point{0,.5f})-stream.height(player-Point{0,.5f});
        FirstPersonView eyeView{};
        if(eyesActive) eyeView=mouse.view(player,elevation,walker.stature());
        const auto* eyes=eyesActive?&eyeView:nullptr;
        bool streetView=eyes || (cockpit.active && !piloting);
        float sceneZoom=streetView?65.f:ride.mounted?rideZoom:zoom;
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
        const auto& tracks=encounter.trackSnow(player,offset,snowpack.ground,freshSnow,ride.mounted);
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
        bool voiceFocus=!room.settings.open && !games.visible && (playing || (online.publicVoice() && IsWindowFocused() && !job.valid()));
        bool talk=Voice::shouldTransmit(voice.mode,voice.gain,listen && voiceFocus && !smoke,
                                        IsKeyDown(KEY_T),releaseTalk);
        if(games.visible && !smoke) {
            bool channel=online.partyVoice() || (!online.publicVoice() && online.lobby);
            talk=Voice::shouldTransmit(voice.mode,voice.gain,listen && IsWindowFocused() && channel,
                                       IsKeyDown(KEY_F10),false);
        }
        auto microphone=voice.capture(sound && !smoke,talk);
        array<string,4> streams;
        if(online.voiceAvailable()) streams=online.audio(microphone);
        if(!smoke) voice.play(sound,listen,streams,online.distances(player));
        Camera3D cam=eyes?eyes->camera:streetCamera(scene,player,back,sceneZoom,elevation,cameraTilt);
        if(cockpit.active) cam=cockpit.camera(ride);
        else if(piloting) {
            float angle=clamp(flightAngle(ride.altitude)+cameraTilt,
                              -min(.85f,ride.altitude/45),1.46f);
            float distance=rideZoom*.9f;
            cam={at(player+back*(distance*cosf(angle)),elevation+2+distance*sinf(angle)),
                 at(player,elevation+2),{0,1,0},55,CAMERA_PERSPECTIVE};
        }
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
        if(cockpit.active) cockpit.instruments(ride,!stream.contains(player));
        BeginDrawing();
        SkyLight sky=report.sunrise>=0?report.sky(gameClock.minuteOfDay()):gameClock.sky();
        if(smoke && !levelPreview) sky={previewAngle,1.24f,1,0};
        if(preview=="streetlights" || preview=="region-night") sky=GameClock(1320).sky();
        if(weatherPreview && frames>=10) sky=GameClock(frames<12?1080:1320).sky();
        Color horizon=skyHorizon(sky,air);
        float viewSlope=streetView || piloting?slopeFor(sceneZoom):
            max(.1f,(cam.position.y-cam.target.y)/max(.01f,hypotf(cam.position.x-cam.target.x,cam.position.z-cam.target.z)));
        double renderStart=benchmark?GetTime():0;
        if(lit) {
            lighting.setSky(sky);
            lighting.retainLand(stream);
            lighting.setOverview(piloting?stream.flightOverview():nullptr);
            lighting.updateTracks(tracks,player+offset);
            // Cloud height follows the aircraft even when the pilot looks straight up.
            Camera3D weatherView=cam;
            if(cockpit.active && piloting) weatherView.target.y=ride.height+2;
            lighting.setWeather(air,weatherView,windTravel,horizon,snowpack,piloting?ride.altitude:-1.f);
            lighting.beginShadow(player,sceneZoom,sky.angle,elevation,sky.slope);
            render(stream,player,back,walker,encounter,photos,stand,secondStand,sceneZoom,viewSlope,true,false,eyes);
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
            if((!piloting || ride.altitude<150) && nearest<=range && lighting.beginReflection(cam,waterLevel)) {
                render(stream,player,back,walker,encounter,photos,stand,secondStand,sceneZoom,viewSlope,false,true,eyes);
                lighting.endReflection();
            }
        }
        ClearBackground(horizon);
        if(lit && (cockpit.active || weatherPreview || !report.label.empty())) lighting.drawSky(cam);
        double nearClip=rlGetCullDistanceNear(),farClip=rlGetCullDistanceFar();
        bool longView=piloting || (streetView && stream.flightTerrain());
        if(longView) rlSetClipPlanes(piloting && !cockpit.active?max(1.f,rideZoom*.25f):.1f,45000);
        BeginMode3D(cam);
        if(lit) lighting.beginScene(benchmark?3.f:float(GetTime()));
        render(stream,player,back,walker,encounter,photos,stand,secondStand,sceneZoom,viewSlope,false,false,eyes,cockpit.active,lit?&lighting:nullptr);
        if(lit) lighting.endScene();
        encounter.drawShots(stream,cam);
        if(airPreview && !flight.race()) {
            Vehicle aircraft;
            auto p=Vector3Subtract(flight.planes[1].position,online.flightOrigin(stream));
            aircraft.kind=Ride::Plane;
            aircraft.mounted=true;
            aircraft.centre={p.x,p.z};
            aircraft.yaw=PI;
            aircraft.height=aircraft.altitude=p.y;
            aircraft.beginDraw();
            rlPopMatrix();
        }
        if(roadRace) {
            auto anchor=online.flightOrigin(stream);
            flight.road.draw(stream,{anchor.x,anchor.z},flight.pilots[pilot].score);
        } else if(airGame) flight.draw(online.flightOrigin(stream),pilot);
        bool inLibraryWorld=!flight.active() && online.lobby && (online.plaza || !online.busy());
        if(inLibraryWorld && cabinet && length(*cabinet-player)<45)
            library::drawCabinet(*cabinet,stream.height(*cabinet),scene.spawn);
        Atmosphere localAir=air;
        if(piloting) {
            float deck=1200-500*max(air.rain,air.snow);
            float amount=clamp((deck+150-ride.altitude)/300,0.f,1.f);
            localAir.rain*=amount;
            localAir.snow*=amount;
        }
        drawPrecipitation(cam,localAir,lighting.origin,windTravel,weatherPreview?3.f:float(GetTime()),sky.daylight);
        EndMode3D();
        if(cockpit.active) cockpit.draw(ride);
        if(longView) rlSetClipPlanes(nearClip,farClip);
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
        if(!menu && !airGame) {
            DrawRectangle(18,18,385,69,ink);
            DrawText("MAPWALKER",34,29,22,mint);
            if(scene.geographic) {
                DrawText(TextFormat("%.6f, %.6f",lat,lon),34,58,16,paper);
                if(!smoke) {
                    const auto& label=report.label;
                    if(!label.empty()) {
                        int size=MeasureText(label.c_str(),17)>190?14:17;
                        DrawText(label.c_str(),387-MeasureText(label.c_str(),size),31,size,paper);
                        const char* source=snowpack.depthCm>=.05?
                            TextFormat("~%.1f cm / %s",snowpack.depthCm,weather.provider()):weather.provider();
                        DrawText(source,387-MeasureText(source,13),59,13,mint);
                    }
                }
                DrawRectangle(18,87,385,28,ink);
                const char* info=piloting && !stream.contains(player)?
                    (stream.flightTerrain()?"Regional terrain":"Estimated ground level"):scene.terrain.available?
                    TextFormat("%.1f m   /   Mapzen terrain",scene.terrain.seaLevelOffset+elevation):
                    "Elevation unavailable   /   Flat map";
                DrawText(info,34,89,16,mint);
                photos.hud(scene);
            } else DrawText(scene.source.c_str(),34,58,16,paper);
            if(piloting && !stream.contains(player)) {
                DrawRectangle(18,121,385,32,ink);
                DrawText("Landing needs detailed map data",34,129,16,mint);
            } else if(!stream.status.empty() && !(piloting && ride.altitude>0 && stream.status=="Loading nearby map...")) {
                DrawRectangle(18,121,385,32,ink);
                DrawText(stream.status.c_str(),34,129,16,mint);
            }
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
        if(!menu) DrawRectangle(0,height-38,width,38,ink);
        const char* controls=eyes?"V overhead    Mouse look    WASD move    Shift run    F collect    M menu":
            "V first person    WASD walk    Shift run    Q/E rotate    Wheel zoom    C close-up    [ ] time    M places";
        if(width<1040) controls=eyes?"V overhead   Mouse look   WASD move   Shift run   F collect":
            "V first person   WASD move   Q/E rotate   C close-up";
        if(online.lobby) controls=inLibraryWorld?"WASD walk    V change view    L library    M menu    F8 sound":
                                                 "WASD walk    Shift run    V change view    M lobby    F8 sound";
        if(vehiclesAllowed && !menu) {
            if(ride.mounted) controls=cockpit.active?"W/S drive   A/D steer   Space brake   F exit   V view   Q/E look":
                                                     "W/S drive    A/D steer    Space brake    F exit    V view    Q/E orbit";
            const char* hint=ride.mounted?TextFormat("%s   %s%d km/h   [F] Exit",ride.car()?"Hatchback":"Trail 80",
                ride.speed<0?"R ":"",int(roundf(abs(ride.speed)*3.6f))):
                ride.nearby(player)?"[F] Get in     1 Car    2 Bike":"[1] Hatchback     [2] Trail bike";
            if(piloting) {
                controls=ride.altitude>0?"W/S speed   A/D turn   Arrows pitch/roll   V view":
                                         "W/S speed  A/D turn  Up/Down pitch  Space brake  F exit  V view";
                hint=TextFormat("%d km/h    %d m AGL",int(roundf(ride.speed*3.6f)),int(roundf(ride.altitude)));
                if(!stream.contains(player))
                    hint=TextFormat("%d km/h    ~%d m AGL",int(roundf(ride.speed*3.6f)),int(roundf(ride.altitude)));
                else if(!ride.altitude && ride.speed<18)
                    hint=TextFormat("%d km/h   W + Down to lift",int(roundf(ride.speed*3.6f)));
            } else if(nearestStand && nearestStand->nearby(player) && !ride.mounted)
                hint=nearestStand->kind==Ride::Cessna400?"[F] Board Cessna 400":"[F] Light  [3] Cessna 400";
            else if(ride.plane() && ride.nearby(player))
                hint=ride.kind==Ride::Cessna400?"[F] Board Cessna 400":"[F] Board light plane";
            else if(nearestStand && !ride.mounted && !ride.nearby(player)) {
                Point delta=nearestStand->centre-player;
                float angle=atan2f(delta.x,-delta.z);
                static const char* compass[]={"N","NE","E","SE","S","SW","W","NW"};
                hint=TextFormat("%s  %d m  %s",nearestStand->kind==Ride::Cessna400?"Cessna 400":"Plane",
                    int(length(delta)),compass[(int(roundf(angle*4/PI))+8)%8]);
            }
            if(roadRace) hint=TextFormat("%s    %d km/h",ride.car()?"Car":"Bike",int(roundf(abs(ride.speed)*3.6f)));
            else if(GetTime()<rideNoticeUntil) hint=rideNotice.c_str();
            bool showPitch=piloting && ride.altitude>0;
            DrawRectangle(width-268,136,250,showPitch?60:36,ink);
            label(hint,width-255,146,16,paper,true);
            if(showPitch) {
                const char* attitude=TextFormat("Pitch %+d   Roll %+d deg",
                    int(roundf(-ride.pitch*RAD2DEG)),int(roundf(ride.roll*RAD2DEG)));
                label(attitude,width-255,170,16,mint,true);
            }
        }
        if(roadRace) controls="W/S drive  A/D steer  Space brake  F reset  V view  M menu";
        else if(airGame) controls=flight.race()?"W/S speed  A/D steer  Arrows pitch/roll  F retry  V view  M menu":
                                           "Space fire   W/S speed   A/D steer   Arrows pitch/roll   V view";
        if(!menu) DrawText(controls,16,height-26,width<1120?12:15,paper);
        if(!menu) DrawText("OpenStreetMap contributors | ODbL",width-294,height-26,15,mint);
        if(!menu && scene.surveyedBuildings>0)
            DrawText("Buildings: D.G. del Catastro",width-294,height-13,11,mint);
        bool chooseCharacter=false;
        if(inLibraryWorld && !menu) {
            DrawRectangle(width-245,18,227,65,ink);
            DrawText("[L]   Game library",width-230,29,20,mint);
            DrawText(online.plaza?"Public lobby":"Local lobby   /   Offline",width-230,56,15,paper);
            const char* character=TextFormat("[F2]  Character: %s",walker.name());
            if(eyes) {
                DrawRectangle(width-245,89,227,40,ink);
                label(character,width-230,100,16,mint,true);
            } else chooseCharacter=button(width-245,89,227,character);
            chooseCharacter=chooseCharacter || IsKeyPressed(KEY_F2);
            if(cabinet && length(*cabinet-player)<6 && !eyes && !ride.mounted) {
                auto label=GetWorldToScreen(at(*cabinet,stream.height(*cabinet)+2.35f),cam);
                if(label.y>55 && label.y<height-105) {
                    DrawRectangle(int(label.x)-59,int(label.y)-12,118,24,ink);
                    DrawText("LIBRARY   L",int(label.x)-48,int(label.y)-7,15,mint);
                }
            }
        }
        const char* micStatus=!online.voiceAvailable()?"Voice unavailable":
            !voice.error.empty()?"Audio error":voice.mode==Voice::Muted || !voice.gain?"Mic muted":
            voice.mode==Voice::Open?(voice.transmitting?"Open mic live":"Mic idle"):
            releaseTalk?"Release T":voice.transmitting?"Talking":"Hold T to talk";
        if(online.running && !menu) {
            if(!airGame) online.labels(stream,encounter,cam,player);
            int top=height-(online.lobby?82:218);
            DrawRectangle(18,top,544,30,ink);
            DrawText(micStatus,278,top+7,16,voice.transmitting?ORANGE:paper);
            DrawText("F8  Sound",460,top+7,16,mint);
            DrawText(TextFormat("%s  %d / 4   |   M  Room",roadRace?"Racers":airGame?"Pilots":online.partyVoice()?"Party":online.plaza?"Plaza":online.lobby?"Lobby":"Co-op",online.partyVoice() && online.plaza?online.waiting+1:online.count()),32,top+7,16,mint);
            if(online.plaza) {
                const char* activity=nullptr;
                if(online.proposing()) activity=TextFormat(online.steamParty?"Voice party   /   %d joined    M  Manage":"Your game   /   %d waiting    M  Manage",online.waiting);
                else for(int i=0;i<4;++i) if(!online.offer(i).empty()) {
                    activity=TextFormat("P%d offers %s    M  Join",i+1,online.steamOffer(i)?"voice chat":RoomMenu::title(online.flightOffer(i)));
                    break;
                }
                if(activity) {
                    DrawRectangle(18,top-36,388,32,ink);
                    DrawText(activity,32,top-28,16,mint);
                }
            }
        }
        if(!menu && (live || packPreview || vehiclePreview || menuPreview || harbourPreview)) {
            if(!online.lobby) encounter.hud(stream,cam,player,walker.fallen());
            if(!encounter.dead() && !encounter.won())
                encounter.radar(stream,cam,player,ride.mounted?ride.forward():walker.facing(),
                                gameClock.minuteOfDay(),online.lobby);
        }
        if(airGame && !menu) {
            flight.hud(cam,online.flightOrigin(stream),pilot,online.busy(),online.host());
            if(roadRace) {
                auto p=flight.planes[pilot].position;
                flight.road.overview({p.x,p.z},flight.pilots[pilot].score);
            }
        }
        if(sound) {
            if(soundPanel(voice,width,height)) toggleSound();
        } else if(games.visible) {
            bool create=false,endParty=false;
            bool invite=online.plaza && online.ready && !online.proposing();
            bool privateVoice=online.connected() && online.lobby && !online.publicVoice();
            const char* info=online.steamParty && online.plaza && !online.waiting?"Voice invite open. Waiting for players...":
                online.partyVoice() || privateVoice ?
                    !online.voiceAvailable()?"Voice unavailable":
                    voice.mode==Voice::Muted || !voice.gain?"Mic muted. Press F8 for sound settings.":
                    !voice.error.empty()?"Audio error. Press F8 for sound settings.":
                    voice.mode==Voice::Open?
                        (privateVoice?"Private lobby (25 m)   /   Open mic stays on in game":"Party chat   /   Open mic stays on in game"):
                    voice.transmitting?"Talking on F10":
                    privateVoice?"Private lobby   /   Hold F10 to talk within 25 m":"Party chat   /   Hold F10 to talk while playing":
                invite?"Invite lobby players to keep talking while playing.":
                online.proposing()?"Waiting for players to join your party.":"No party. Open the public lobby to invite players.";
            games.draw(info,invite,create,endParty,online.steamParty && online.plaza,smoke,online.plaza || !online.busy());
            if(create) online.propose(room.server,true);
            if(endParty) online.cancelProposal();
        } else if(menu && soloGame) {
            int x=(width-572)/2,y=(height-290)/2;
            menuui::panel(x-24,y-20,620,320);
            if(online.flight.active()) label(online.flight.name(),x,y+48,32,mint,true);
            else library::cover(x,y);
            label("Solo game paused",x,y+143,21,mint,true);
            label("Returning to the lobby ends this run.",x,y+174,17,menuui::muted);
            if(online.flight.active() && button(x,y+212,278,"Return to library",Style::Leave)) {
                soloGame=false;
                leaveRoom("");
                room.libraryOpen=true;
            } else if(!online.flight.active() && button(x,y+212,278,"Return to public lobby",Style::Leave)) {
                soloGame=false;
                online.lobby=true;
                restart();
                room.visit(online);
            }
            if(button(x+294,y+212,278,"Resume game",Style::Primary)) menu=false;
        } else if(menu && room.settings.open) {
            int x=(width-620)/2,y=(height-554)/2;
            menuui::panel(x,y);
            if(room.settings.draw(x+24,y,room.server)) {
                voice.stop();
                releaseTalk=true;
                online.leave(encounter);
                online.lobby=true;
                room.invite.clear();
                restart();
                room.visit(online);
            }
        } else if(menu && room.open) {
            int x=(width-620)/2,y=(height-554)/2;
            menuui::panel(x,y);
            if(job.valid()) loadingPanel(width/2,y+258,destination,stage.load(),GetTime()-loadStart);
            else {
                bool libraryMenu=online.plaza || (room.libraryOpen && !online.busy());
                bool connectedMenu=online.busy();
                room.draw(x+24,y,online,menu,scene,micStatus);
                if(libraryMenu && (button(x+226,y+14,217,TextFormat("Character: %s   [F2]",walker.name()),Style::Primary) ||
                                   IsKeyPressed(KEY_F2)))
                    picker.open(walker.survivor(),walker.characterFile());
                if(button(x+(libraryMenu || connectedMenu?456:316),y+14,140,"Sound    [F8]")) toggleSound();
                if(libraryMenu && room.browser>=0) {
                    games.provider=room.browser;
                    games.page=0;
                    games.detail=-1;
                    games.open();
                    room.browser=-1;
                }
                if(!libraryMenu && !online.flight.active() && online.connected() && (online.steamParty || (online.lobby && online.ready)) &&
                   button(x+253,y+14,190,"PC games",Style::Primary)) games.open();
                if(room.inviteStreet) {
                    room.inviteStreet=false;
                    if(online.flight.road.generate(stream,GetRandomValue(1,9999999)))
                        online.propose(room.server,false,AirMode::Street);
                    else {
                        room.selectedGame=int(AirMode::Street);
                        room.roadError="No drivable loop here. Choose another map in Locations.";
                    }
                } else if(room.hostSurvival) {
                    room.hostSurvival=false;
                    online.leave(encounter);
                    room.libraryOpen=false;
                    room.notice.clear();
                    online.connect(room.server,"");
                    restart();
                } else if(room.pending!=AirMode::None) {
                    online.leave(encounter);
                    online.lobby=true;
                    room.open=room.libraryOpen=false;
                    field.clear();
                    matches.clear();
                    selected=0;
                    message.clear();
                    restart();
                } else if(room.maps && online.canTravel()) {
                    room.maps=false;
                    room.open=false;
                    field.clear();
                    matches.clear();
                    selected=0;
                    message.clear();
                } else if(room.solo || room.maps || room.privateRooms) {
                    online.leave(encounter);
                    soloGame=room.solo;
                    online.lobby=!soloGame;
                    room.open=room.privateRooms;
                    room.maps=room.solo=room.privateRooms=room.libraryOpen=false;
                    room.notice.clear();
                    menu=!soloGame;
                    field.clear();
                    matches.clear();
                    message.clear();
                    restart();
                } else if(room.launch!=-2) {
                    online.enterProposal(room.server,room.launch);
                    if(online.steamParty) games.open();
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
                if(room.leavePublic) {
                    room.leavePublic=false;
                    leaveRoom("Disconnected.");
                } else if(connectedMenu && !libraryMenu && online.busy() &&
                          button(x+24,y+490,278,online.plazaGame?"Return to lobby":online.host()?"Close room":"Leave room",Style::Leave))
                    leaveRoom("Disconnected.");
            }
        } else if(menu) {
            int x=(width-620)/2,y=(height-554)/2;
            menuui::panel(x,y);
            x+=24;
            label(room.pending==AirMode::None?"Locations":room.pending==AirMode::Street?"Race in":"Fly from",x,y+19,28,paper);
            bool alreadyLoading=job.valid();
            if(button(x+148,y+14,115,"Sound  [F8]")) toggleSound();
            if(online.canTravel() && !job.valid() && !lookup.valid() &&
               (button(x+274,y+14,134,"Lobby map") || (travelPreview && frames==7))) {
                if(online.geographic) request("Lobby map",online.latitude,online.longitude);
                else {
                    beginLoad("Offline district",MapStage::Geometry);
                    job=async(launch::async,demo);
                }
            } else if(room.pending==AirMode::None && !online.busy() && !job.valid() && !lookup.valid() && button(x+274,y+14,134,"Private rooms")) {
                room.libraryOpen=false;
                room.open=true;
            }
            if(button(x+419,y+14,153,TextFormat("Character: %s",walker.name())))
                picker.open(walker.survivor(),walker.characterFile());
            if(!job.valid() && !lookup.valid()) {
                string before=field;
                editQuery(field);
                if(button(x+392,y+70,64,"Clear")) field.clear();
                if(field!=before) { matches.clear(); message.clear(); selected=0; }
                menuui::input(x,y+69,384,field,"Place, address or coordinates",true);
                bool enter=IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) ||
                           (travelPreview && ((frames==3 && !cancelLoad) || frames==4));
                if(button(x+466,y+70,106,"Search",Style::Primary) || (enter && matches.empty())) {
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
                if(matches.empty() && room.pending!=AirMode::None) {
                    label(room.pending==AirMode::Street?"Street Circuit":room.pending==AirMode::Dogfight?"Dogfight":room.hostFlight?"Sky Circuit   /   Private race":"Sky Circuit   /   Solo",x,y+147,24,mint,true);
                    label("Search for a place or pick a destination below.",x,y+194,18,paper);
                    label(room.pending==AirMode::Street?"Pick a district with connected roads and a closed loop.":
                          room.hostFlight?"Share the room code after the map loads.":"Fly through each gold hoop to set your time.",x,y+228,17,paper);
                    if(room.pending==AirMode::Street) {
                        if(button(x,y+257,160,"Car",room.racer==Ride::Hatchback?Style::Primary:Style::Normal)) room.racer=Ride::Hatchback;
                        if(button(x+175,y+257,160,"Bike",room.racer==Ride::Trail?Style::Primary:Style::Normal)) room.racer=Ride::Trail;
                    }
                    label("Search goes to Photon. Multiplayer shares the map with your room.",x,y+310,16,menuui::muted);
                } else if(matches.empty() && online.canTravel() && !online.plaza) {
                    label("Private lobby",x,y+134,19,mint,true);
                    label("Travel keeps your invite and room. Other players stay where they are.",x,y+170,16,paper);
                    label("Choose the same destination to meet and talk nearby.",x,y+202,16,paper);
                    label("Lobby map takes you back to the original meeting point.",x,y+242,16,menuui::muted);
                    label("Search goes to Photon. Your room receives your destination.",x,y+280,15,paper);
                } else if(matches.empty()) {
                    label("Home lobby",x,y+134,19,mint,true);
                    label(room.plazaHome.name().c_str(),x,y+162,18,paper);
                    LobbyPlace current{scene.geographic,scene.latitude,scene.longitude};
                    label(("Current map: "+current.name()).c_str(),x,y+195,16,paper);
                    bool use=current.geographic && button(x,y+231,278,"Save current map and join",Style::Primary);
                    if(!current.geographic) label("Choose a city to set a new home.",x,y+242,16,menuui::muted);
                    bool reset=button(x+294,y+231,278,"Reset to La Laguna");
                    if(use || reset) {
                        LobbyPlace next=reset?LobbyPlace{}:current;
                        if(next.save(true)) {
                            if(online.busy()) online.leave(encounter);
                            room.plazaHome=next;
                            room.visit(online);
                        } else message="Could not save public lobby location.";
                    }
                    label(online.plaza?"Travel keeps this lobby. Saving or resetting home rejoins the public lobby.":
                          "A public lobby shares the selected map centre with the relay.",x,y+287,15,paper);
                    label("Search goes to Photon. Your lobby receives your destination.",x,y+310,15,paper);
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
                        label(fit(place.name,18,542).c_str(),x+12,top+6,18,fg);
                        label(fit(place.detail,15,542).c_str(),x+12,top+28,15,fg);
                        if(!job.valid() && ((hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ||
                                             (enter && selected==i) || (locationPreview && frames==0)))
                            request(place.name,place.lat,place.lon);
                    }
                }
                label(fit(message.empty()?(matches.empty()?"Popular locations":"Click a match or use arrows and Enter"):message,16,572).c_str(),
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
                if(button(x,y+490,130,online.canTravel() && !online.plaza?"Room menu":"Library")) {
                    room.pending=AirMode::None;
                    room.open=room.libraryOpen=true;
                }
                if(button(x+140,y+490,144,"Offline district") || (loadingPreview && frames==0)) {
                    beginLoad("Offline district",MapStage::Geometry);
                    job=async(launch::async,demo);
                }
            } else if(lookup.valid()) label("Searching for places...",x,y+140,20,mint);
            if(job.valid()) {
                DrawRectangle(x,y+62,572,474,{24,41,52,255});
                loadingPanel(width/2,y+248,destination,stage.load(),GetTime()-loadStart);
                if((alreadyLoading && (!online.busy() || online.canTravel()) &&
                    button(x,y+490,278,cancelLoad?"Cancelling...":"Cancel loading",Style::Leave)) ||
                    (travelPreview && frames==3))
                    cancelLoad=true;
            }
            if(room.pending!=AirMode::None) {
                if(!job.valid() && !lookup.valid() && button(x+294,y+490,278,room.pending==AirMode::Street?"Race on current map":"Fly from current map",Style::Primary))
                    launchFlight();
            } else if(button(x+294,y+490,278,job.valid()?"Explore while loading":online.canTravel()?"Back to world    [Esc]":"Explore locally    [Esc]")) menu=false;
        } else if(job.valid()) {
            double elapsed=GetTime()-loadStart;
            DrawRectangleRounded({float(width/2-190),126,380,64},.18f,5,ink);
            DrawRing({float(width/2-162),158},9,13,float(elapsed*240),float(elapsed*240+270),32,mint);
            DrawText(fit("Loading "+destination,18,320).c_str(),width/2-138,137,18,mint);
            DrawText(loadingLabel(stage.load()),width/2-138,163,15,paper);
        }

        if(menu && scene.geographic) {
            string credit="OpenStreetMap contributors | ODbL";
            if(scene.surveyedBuildings>0) credit+="    /    D.G. del Catastro";
            if(!scene.photoCredits.empty()) credit+="    /    KartaView    [F7]";
            int w=menuui::width(credit.c_str(),14);
            DrawRectangle(width-w-22,height-21,w+22,21,ink);
            label(credit.c_str(),width-w-11,height-19,14,menuui::muted);
        }

        // Handle the click after drawing menus so it cannot also press a library button.
        if(playing && chooseCharacter) {
            if(captured) { EnableCursor(); captured=false; }
            picker.open(walker.survivor(),walker.characterFile());
        } else if(playing && !drag && !radarHover && inLibraryWorld && !eyes && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            bool hit=CheckCollisionPointRec(pixel,{float(width-245),18,227,65});
            if(cabinet && length(*cabinet-player)<6) {
                Point p=*cabinet;
                float h=stream.height(p);
                auto ray=GetScreenToWorldRay(pixel,cam);
                hit|=GetRayCollisionBox(ray,{{p.x-.62f,h,p.z-.62f},{p.x+.62f,h+2.6f,p.z+.62f}}).hit;
            }
            if(hit) menu=room.open=room.libraryOpen=true;
        }

        bool dot=!online.lobby && !drag && !radarHover && !radarCursor && (playing || eyePreview) && !encounter.dead() && !encounter.won() && (eyes || IsCursorOnScreen());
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
        if(vehiclePreview) {
            TakeScreenshot(TextFormat("vehicle-%d.png",frames));
            if(++frames==(airPreview?2:4)) break;
            continue;
        }
        if(steamPreview) {
            if(games.loading.valid()) continue;
            if(++frames==2) {
                TakeScreenshot(battlePreview?"battlenet.png":"steam.png");
                auto list=games.matches();
                if(list.empty()) break;
                games.detail=list.front();
            }
            if(frames==4) { TakeScreenshot(battlePreview?"battlenet-game.png":"steam-game.png"); break; }
            continue;
        }
        if(menuPreview) {
            switch(++frames) {
                case 1: TakeScreenshot("library.png"); room.selectedGame=1; break;
                case 2: TakeScreenshot("sky-circuit.png"); room.selectedGame=int(AirMode::Street); break;
                case 3: TakeScreenshot("street-circuit.png"); room.selectedGame=-1; room.pending=AirMode::Street; room.open=false; break;
                case 4: TakeScreenshot("street-location.png"); room.pending=AirMode::None; room.open=true; room.settings.show(room.server); break;
                case 5: TakeScreenshot("server.png"); room.settings.open=room.libraryOpen=false; break;
                case 6: TakeScreenshot("rooms.png"); room.open=false; break;
                case 7: TakeScreenshot("locations.png"); room.pending=AirMode::Race; break;
                case 8: TakeScreenshot("flight-location.png"); room.pending=AirMode::None; sound=true; break;
                case 10: TakeScreenshot("sound.png"); sound=false; soloGame=true; break;
                case 12: TakeScreenshot("pause.png"); soloGame=menu=false; break;
                case 14: TakeScreenshot("lobby.png"); picker.open(Survivor::Vex); break;
            }
            continue;
        }
        if(locationPreview) {
            if(GetTime()>120) throw runtime_error("Location preview timed out");
            if(!frames++) {
                if(!job.valid()) throw runtime_error("Location selection did not start loading");
                if(cancelPreview) cancelLoad=true;
            } else if(cancelPreview && !job.valid()) {
                if(!menu || matches.empty() || scene.geographic || !cancelLoad)
                    throw runtime_error("Cancelled location replaced the current map or discarded results");
                cout<<"Cancelled location kept the original map and search results"<<endl;
                break;
            } else if(!job.valid() && !room.solo && !soloGame) {
                if(menu || !matches.empty() || !scene.geographic || !stream.canEnter(player) ||
                   scene.latitude!=stod(argv[3]) || scene.longitude!=stod(argv[4]))
                    throw runtime_error("Location did not enter a playable district: "+message);
                TakeScreenshot("location.png");
                menu=room.open=room.libraryOpen=room.solo=true;
            } else if(soloGame && ++partyFrames==3) {
                if(menu || online.lobby || !scene.geographic) throw runtime_error("Solo game did not enter selected map");
                TakeScreenshot("location-solo.png");
                break;
            }
            continue;
        }
        if(travelPreview) {
            if(GetTime()>60 || !online.plaza) throw runtime_error("Lobby travel lost the public room");
            if(!online.ready || job.valid()) continue;
            if(frames && (!online.running || online.code!=travelCode)) throw runtime_error("Lobby changed during travel");
            switch(++frames) {
                case 1: travelCode=online.code; menu=room.open=room.maps=true; break;
                case 2: if(room.open || !menu) throw runtime_error("Locations did not open"); break;
                case 3: TakeScreenshot("travel.png"); field="39.891165, -84.3371094"; break;
                case 4: if(!cancelLoad || !menu || !room.plazaHome.matches(scene))
                            throw runtime_error("Cancelled trip changed map");
                        break;
                case 5: if(menu || !room.open || abs(scene.latitude-39.891165)>.00001 || !online.canTravel())
                            throw runtime_error("Lobby trip did not enter destination");
                        TakeScreenshot("destination.png");
                        menu=room.maps=true;
                        break;
                case 8: if(menu || !room.plazaHome.matches(scene) || !online.canTravel())
                            throw runtime_error("Return to lobby map failed");
                        break;
            }
            if(frames==8) break;
            continue;
        }
        if(libraryPreview) {
            if(GetTime()>30) throw runtime_error("Library preview timed out");
            if(online.busy() && !online.ready) continue;
            if(++frames==3) { TakeScreenshot("arrival.png"); menu=room.open=room.libraryOpen=true; }
            if(frames==5) { TakeScreenshot("library.png"); room.selectedGame=2; }
            if(frames==6) { TakeScreenshot("dogfight.png"); room.selectedGame=0; }
            if(frames==7) { TakeScreenshot("survival-card.png"); room.selectedGame=-1; room.solo=true; }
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
                if(view+1==int(size(views))) break;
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
    cancelLoad=true;
    if(captured) EnableCursor();
    stream.stop();
    battle.reset();
    games.clearArt();
    picker.unload();
    photos.reset();
    cockpit.close();
    lighting.close();
    menuui::unload();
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
