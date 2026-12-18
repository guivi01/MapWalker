#pragma once
#include "streaming.h"
#include <raylib.h>

struct FirstPersonView {
    Camera3D camera;
    Ray sight;
    Matrix hands;
};

struct MouseLook {
    float yaw=0,pitch=0;
    void face(Point forward);
    void turn(Vector2 delta);
    Point back() const;
    FirstPersonView view(Point player,float ground,float stature) const;
};

Point movementStep(Point cameraBack, float right, float up, bool running, float dt);
std::optional<Point> pickGround(const MapStream& map,Ray ray);
void testNavigation();
