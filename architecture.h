#pragma once
#include "world.h"
#include <pugixml.hpp>

void addArea(std::vector<Area>& list,Path ring,float height=0);
Point projectNode(pugi::xml_node node,double lat,double lon,double scale);
bool loadHarbourCoast(pugi::xml_document& doc);
void importBuildings(World& w,pugi::xml_node osm,double lat,double lon);
void demoBuilding(World& w,Path ring,float height);
enum class Front { Unknown, Brick, Ornate, Bay, Balcony, Glass, Stone, Gable };
bool adaptBuilding(Building& b,Front front);
bool buildLagunaCathedral(Building& b);
bool buildPlazaMonument(Building& b);
bool buildCabildo(Building& b);
bool buildConcepcion(Building& b);
bool plazaFacade(Building& b,Point origin,Point a,Point end);
void plantLagunaPlaza(World& w);
void paveLagunaPlaza(World& w);
void testPlaza();
void testArchitecture();
