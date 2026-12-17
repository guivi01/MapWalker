#pragma once
#include "world.h"
#include <pugixml.hpp>

void addArea(std::vector<Area>& list,Path ring,float height=0);
Point projectNode(pugi::xml_node node,double lat,double lon,double scale);
void importBuildings(World& w,pugi::xml_node osm,double lat,double lon);
void demoBuilding(World& w,Path ring,float height);
void testArchitecture();
