#pragma once
#include "architecture.h"

struct Observation {
    Point origin,direction;
    Front front=Front::Unknown;
    CrownType crown=CrownType::Default;
};

class StreetVision {
    std::vector<Observation> observations;
    int processed=0,cached=0,failed=0;
public:
    void observe(Point p,float heading,float fov,int width,int height,
                 const unsigned char* pixels,const std::string& jpg);
    void apply(World& world) const;
    friend void testVision();
};
void testVision();
