#pragma once
#include "world.h"
#include <raylib.h>

class MapStream;
enum class Ride { Foot, Hatchback, Trail, Plane, Cessna400 };

struct Vehicle {
    Ride kind=Ride::Foot;
    bool mounted=false,braking=false;
    Point centre{};
    float yaw=0,speed=0,turn=0,spin=0,lean=0,height=0,pitch=0,bank=0;
    static constexpr float ceiling=5000.f;
    static constexpr float maxAirspeed=230.f/3.6f;
    float altitude=0; // metres above terrain
    float roll=0; // pilot-controlled rotation about the nose, separate from turn banking
    float levelHold=0; // brief stop at level when pitching through zero
    bool plane() const { return kind==Ride::Plane || kind==Ride::Cessna400; }
    bool car() const { return kind==Ride::Hatchback; }
    Point forward() const;
    bool nearby(Point p) const;
    bool blocks(Point p) const;
    bool fits(const MapStream& map,Point p,float angle,std::optional<Point> cabinet) const;
    bool mount(Ride type,const MapStream& map,Point& p,Point direction,std::optional<Point> cabinet);
    bool park(const MapStream& map,Point& p,std::optional<Point> cabinet);
    void fly(MapStream& map,Point& p,float throttle,float steering,float elevator,bool brake,float dt,
             std::optional<Point> cabinet,float aileron=0);
    void drive(MapStream& map,Point& p,float throttle,float steering,bool brake,float dt,std::optional<Point> cabinet);
    void ground(const MapStream& map,Point p);
    void beginDraw() const;
};

struct Cockpit {
    bool active=false;
    float yaw=0,tilt=0;
    RenderTexture2D panel{};
    Camera3D camera(const Vehicle& plane) const;
    void instruments(const Vehicle& plane,bool estimated);
    void draw(const Vehicle& plane) const;
    void close();
};

std::optional<Vehicle> airportPlane(const MapStream& map,Ride kind=Ride::Plane,std::optional<Point> separateFrom=std::nullopt);
void testVehicles();
