#pragma once
#include "world.h"

class ViewBounds;
enum class TreeDetail { Hidden, Silhouette, Crown, Lobes, Branches };
constexpr TreeDetail treeDetail(float pixels) {
    return pixels<1?TreeDetail::Hidden:pixels<14?TreeDetail::Silhouette:
           pixels<36?TreeDetail::Crown:pixels<96?TreeDetail::Lobes:TreeDetail::Branches;
}
void drawTrees(const World& world,Point focus,Point back,bool cutaway,const ViewBounds& view,float cameraSlope);
void buildBanks(World& world);
void drawBanks(const World& world,const ViewBounds& view);
void drawLamps(const World& world,const ViewBounds& view);
