#pragma once
#include "world.h"
#include <raylib.h>

class Daylight {
    RenderTexture2D shadow{},reflection{};
    Matrix reflectedMatrix{};
    bool reflecting=false,hasReflection=false;
    int originLoc=-1;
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
    void beginShadow(Point player,float zoom,float angle,float ground=0);
    void endShadow();
    bool beginReflection(Camera3D camera,float level=0);
    void endReflection();
    void beginScene(float seconds=float(GetTime()));
    void endScene();
};

void drawBuilding(const Building& building,bool shadowPass,bool fine);

void drawLand(const std::vector<Face>& land,std::size_t baseCount,bool shadowPass);
