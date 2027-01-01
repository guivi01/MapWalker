#pragma once
#include "world.h"

class ViewBounds;
void drawTrees(const World& world,Point focus,Point back,float radius,bool cutaway,float zoom,const ViewBounds& view,float cameraSlope,float playerHeight);
void buildBanks(World& world);
void drawBanks(const World& world,Point focus,float radius,const ViewBounds& view,float playerHeight);
