#pragma once
#include "streaming.h"
#include <raylib.h>

Point movementStep(Point cameraBack, float right, float up, bool running, float dt);
std::optional<Point> pickGround(const MapStream& map,Ray ray);
void testNavigation();
