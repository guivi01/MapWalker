#pragma once
#include "streaming.h"
#include <raylib.h>
#include <rlgl.h>
#include <cmath>

namespace library {
// Place the cabinet in the first reachable space off the spawn circle.
inline std::optional<Point> cabinet(const MapStream& map) {
    Point spawn=map.active().spawn;
    for(int i=0;i<16;i++) {
        float angle=.39f+i*PI/8;
        Point p=spawn+Point{cosf(angle),sinf(angle)}*3.4f;
        if(map.canEnter(p) && map.clearPath(spawn,p)) return p;
    }
    return {};
}

inline void drawCabinet(Point p,float ground,Point spawn) {
    Color shell{26,38,57,255},edge{39,75,89,255},glow{106,249,195,255},gold{255,179,71,255};
    rlPushMatrix();
    rlTranslatef(p.x,ground,p.z);
    rlRotatef(atan2f(spawn.x-p.x,spawn.z-p.z)*RAD2DEG,0,1,0);
    DrawCube({0,.46f,0},.91f,.92f,.72f,shell);
    DrawCube({0,.09f,0},.94f,.08f,.74f,edge);
    DrawCube({0,.94f,.12f},1,.13f,.96f,edge);
    DrawCube({0,1.44f,-.1f},.97f,.9f,.60f,shell);
    DrawCube({0,1.43f,.21f},.82f,.64f,.03f,edge);
    DrawCube({0,1.43f,.23f},.73f,.55f,.02f,{9,22,37,255});
    DrawCube({0,1.94f,-.03f},1.04f,.21f,.84f,edge);
    DrawCube({0,1.94f,.4f},.94f,.14f,.02f,glow);
    for(float s:{-1.f,1.f}) {
        DrawCube({s*.485f,1.45f,.19f},.032f,.92f,.045f,glow);
        DrawCube({s*.46f,.47f,.34f},.025f,.68f,.035f,glow);
        DrawCube({s*.494f,1.41f,-.08f},.025f,.38f,.38f,edge);
        DrawCube({s*.51f,1.41f,-.08f},.02f,.08f,.27f,glow);
        DrawCube({s*.51f,1.41f,-.08f},.02f,.27f,.08f,glow);
    }
    DrawCube({-.18f,1.43f,.25f},.22f,.067f,.02f,glow);
    DrawCube({-.18f,1.43f,.25f},.067f,.22f,.02f,glow);
    DrawSphere({.12f,1.39f,.25f},.047f,gold);
    DrawSphere({.235f,1.49f,.25f},.047f,glow);
    DrawCube({-.25f,1.075f,.41f},.035f,.15f,.035f,BLACK);
    DrawSphere({-.25f,1.16f,.41f},.067f,gold);
    DrawCube({.15f,1.02f,.41f},.1f,.04f,.1f,glow);
    DrawCube({.3f,1.02f,.41f},.1f,.04f,.1f,gold);
    rlPopMatrix();
}

// Built-in game cover. Keep the artwork independent of map downloads.
inline void cover(int x,int y) {
    Color dark{19,26,40,255},shadow{73,47,55,255};
    BeginScissorMode(x,y,572,128);
    DrawRectangleGradientV(x,y,572,128,{182,64,60,255},{255,170,80,255});
    DrawCircle(x+444,y+73,56,{255,213,128,255});
    for(int i=0;i<35;i++) {
        int h=12+(i*37)%48;
        DrawRectangle(x+i*17,y+128-h,18,h,shadow);
        if(i%4==0) DrawRectangle(x+i*17+8,y+112-h,2,19,shadow);
    }
    for(int i:{0,1,2}) {
        int u=x+381+i*67,v=y+73+abs(i-1)*24;
        DrawCircle(u,v,11,dark);
        DrawLineEx({float(u-1),float(v+7)},{float(u+9),float(v+64)},28,dark);
        DrawLineEx({float(u),float(v+21)},{float(u-34),float(v+15)},10,dark);
        DrawLineEx({float(u-34),float(v+15)},{float(u-53),float(v+5)},7,dark);
        DrawRectangle(u-9,v-1,4,2,{255,191,94,255});
    }
    DrawRectangleGradientH(x,y,370,128,dark,Fade(dark,.04f));
    DrawText("ZOMBIE",x+19,y+16,42,RAYWHITE);
    DrawText("SURVIVAL",x+19,y+59,34,{255,211,142,255});
    DrawText("INCLUDED    /    1 - 4 PLAYERS",x+21,y+101,14,RAYWHITE);
    EndScissorMode();
}
}
