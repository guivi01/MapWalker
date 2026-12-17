#pragma once
#include "world.h"

void drawTrees(const World& world,Point focus,Point back,float radius,bool cutaway,float zoom);
void buildBanks(World& world);
void drawBanks(const World& world,Point focus,float radius);
