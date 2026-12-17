#pragma once
#include "streaming.h"
#include <raylib.h>

Point movementStep(Point facing, float right, float forward, bool running, float dt);
std::optional<Point> pickGround(const MapStream& map,Ray ray);
void testNavigation();
