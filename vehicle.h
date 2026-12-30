#pragma once
#include "world.h"

class MapStream;
enum class Ride { Foot, Hatchback, Trail };

struct Vehicle {
    Ride kind=Ride::Foot;
    bool mounted=false,braking=false;
    Point centre{};
    float yaw=0,speed=0,turn=0,spin=0,lean=0,height=0,pitch=0,bank=0;
    bool car() const { return kind==Ride::Hatchback; }
    Point forward() const;
    bool nearby(Point p) const;
    bool blocks(Point p) const;
    bool fits(const MapStream& map,Point p,float angle,std::optional<Point> cabinet) const;
    bool mount(Ride type,const MapStream& map,Point& p,Point direction,std::optional<Point> cabinet);
    bool park(const MapStream& map,Point& p,std::optional<Point> cabinet);
    void drive(MapStream& map,Point& p,float throttle,float steering,bool brake,float dt,std::optional<Point> cabinet);
    void ground(const MapStream& map,Point p);
    void beginDraw() const;
};

void testVehicles();
