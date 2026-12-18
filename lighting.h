#pragma once
#include "world.h"
#include "game_clock.h"
#include <raylib.h>

class Daylight {
    RenderTexture2D shadow{},reflection{};
    Matrix reflectedMatrix{};
    bool reflecting=false,hasReflection=false;
    int originLoc=-1,cycleLoc=-1;
    Vector2 cycle{1,0};
    int waterLoc=-1,reflectedLoc=-1,timeLoc=-1,viewLoc=-1;
    Vector3 toEye{};
    Shader shader{};
    Matrix lightMatrix{};
    Vector3 sun{};
    float texel=0;
    int matrixLoc=-1, sunLoc=-1, mapLoc=-1, texelLoc=-1;
public:
    Vector3 origin{};
    bool init();
    void close();
    void beginShadow(Point player,float zoom,float angle,float ground=0,float slope=1.24f);
    void setSky(SkyLight sky) { cycle={sky.daylight,sky.twilight}; }
    void endShadow();
    bool beginReflection(Camera3D camera,float level=0);
    void endReflection();
    void beginScene(float seconds=float(GetTime()));
    void endScene();
};

class PhotoLayer;
void drawBuilding(const Building& building,bool shadowPass,bool fine,const PhotoLayer* photos=nullptr);

// Orthographic bounds for the current render pass in section-local coordinates.
class ViewBounds {
    Matrix clip;
public:
    ViewBounds(Point offset={},float height=0);
    bool visible(Point centre,float y,float halfX,float halfY,float halfZ) const;
};
void drawLand(const World& world,bool shadowPass,const ViewBounds& view);
