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

// Original card art in a 180 x 94 canvas. The library works without downloaded assets.
inline void thumbnail(int left,int top,int game,float scale=1) {
    BeginScissorMode(left,top,int(180*scale),int(94*scale));
    rlPushMatrix();
    rlTranslatef(float(left),float(top),0);
    rlScalef(scale,scale,1);
    constexpr Color night{15,26,44,255},sun{255,220,133,255};
    if(game==0) {
        DrawRectangleGradientV(0,0,180,94,{120,37,61,255},{255,149,66,255});
        DrawCircle(112,48,34,sun);
        for(int i=0;i<23;i++) {
            int h=10+(i*31)%29;
            DrawRectangle(i*8,94-h,9,h,{103,48,56,255});
            if(i%3==0) DrawRectangle(i*8+3,84-h,2,12,night);
            for(int j=0;j<h/8;j++) DrawRectangle(i*8+2,98-h+j*7,2,3,ORANGE);
        }
        for(int i:{0,1,2}) {
            float x=40.f+i*57,y=i==1?32.f:53.f;
            DrawCircleV({x,y},i==1?11:9,night);
            DrawLineEx({x,y+7},{x+9,104},i==1?29:23,night);
            DrawLineEx({x,y+20},{x-29,y+11},10,night);
            DrawLineEx({x-27,y+12},{x-43,y-5},7,night);
            DrawLineEx({x+4,y+19},{x+24,y+32},9,night);
            DrawRectangle(int(x)-8,int(y)-1,4,2,sun);
            DrawRectangle(int(x)-1,int(y)-1,4,2,sun);
        }
    } else if(game==3) {
        DrawRectangleGradientV(0,0,180,94,{32,63,105,255},{255,137,77,255});
        DrawCircle(130,33,21,sun);
        for(int i=0;i<16;i++) {
            int h=14+(i*31)%29;
            DrawRectangle(i*12,55-h,12,h,night);
            for(int j=0;j<h-5;j+=7) DrawRectangle(i*12+3,59-h+j,5,2,ORANGE);
        }
        DrawRectangle(0,54,180,40,{58,69,88,255});
        for(int s:{-1,1}) DrawLineEx({90.f+s*22,54},{90.f+s*92,94},3,GOLD);
        DrawRectangleRounded({54,39,72,33},.45f,8,{38,191,184,255});
        DrawRectangle(62,44,56,14,night);
        DrawRectangleRounded({45,56,90,24},.35f,8,{20,154,160,255});
        for(int x:{51,111}) {
            DrawRectangle(x,76,18,9,night);
            DrawRectangle(x,62,18,6,RED);
            DrawRectangle(x+3,64,12,2,sun);
        }
        DrawRectangle(79,68,22,7,RAYWHITE);
        for(int i=0;i<18;i++) DrawRectangle(i*10,(i%2)*9,10,9,RAYWHITE);
    } else {
        bool race=game==1;
        DrawRectangleGradientV(0,0,180,94,race?Color{28,114,181,255}:Color{28,31,76,255},
                               race?Color{174,245,236,255}:Color{245,107,71,255});
        DrawCircle(race?35:140,38,22,race?Color{255,244,196,255}:sun);
        for(int i=0;i<8;i++) {
            float x=float(i*31-27),y=float(38+(i*13)%31);
            DrawTriangle({x,y},{x-38,94},{x+51,94},race?Color{62,141,151,255}:Color{84,57,95,255});
            DrawTriangle({x,y},{x+8,94},{x+51,94},race?Color{49,101,131,255}:Color{53,44,82,255});
        }
        DrawTriangle({0,64},{0,94},{180,94},night);
        if(race) {
            for(int i=0;i<3;i++) {
                float r=32.f-i*11;
                Vector2 c{75.f+i*41,45.f-i*6};
                DrawRing(c,r,r+4,0,360,48,{255,169,18,255});
                for(int k=0;k<4;k++) DrawRing(c,r,r+4,k*90.f,k*90.f+16,6,RAYWHITE);
            }
        } else {
            for(float i:{0.f,7.f}) {
                DrawLineEx({0,81+i},{57,66+i},2,Fade(WHITE,.6f));
                DrawLineEx({85,54+i},{105,41+i},2,YELLOW);
                DrawLineEx({111,37+i},{121,31+i},2,YELLOW);
            }
        }
        auto plane=[](float x,float y,float angle,float size,Color body,Color stripe) {
            rlPushMatrix();
            rlTranslatef(x,y,0);
            rlRotatef(angle,0,0,1);
            rlScalef(size,size,1);
            DrawRectangle(-46,-5,92,8,body);
            for(int side:{-1,1}) DrawRectangle(side*40-3,-5,6,8,stripe);
            DrawEllipse(0,3,8,11,body);
            DrawRectangle(-18,6,36,4,body);
            DrawRectangle(-2,-12,4,23,stripe);
            DrawRectangle(-5,-4,10,5,{22,41,59,255});
            rlPopMatrix();
        };
        if(!race) plane(131,25,20,.54f,night,RED);
        plane(race?70:56,race?57:62,-17,1,RAYWHITE,race?BLUE:RED);
    }
    rlPopMatrix();
    EndScissorMode();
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
