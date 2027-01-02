#pragma once
#include "world.h"
#include <future>
#include <map>
#include <optional>
#include <memory>
#include <utility>

using Section=std::pair<int,int>;

struct FightTarget {
    float distance; // to the nearest surface, in metres
    float top;      // relative to the attacker's feet
    bool low() const { return top<=.65f; }
};

class MapStream {
    std::map<Section,World> loaded;
    // Coordinate frame only. Never counted as loaded for collision or radar.
    World flightFrame;
    // Keep the starting tile available for an immediate offline respawn,
    // outside the set used for rendering and collision while far away.
    std::map<Section,World>::node_type startTile;
    Section current{}, pending{};
    std::optional<Section> ahead;
    std::vector<Section> teamSections;
    double lat=0,lon=0,scale=1;
    std::future<World> task;
    std::future<FlightTerrain> regionalTask;
    std::shared_ptr<std::atomic<bool>> regionalCancel;
    std::optional<FlightTerrain> region;
    double nextRegion=0;
    void updateRegion(bool enabled,double now,bool paused);
    std::future<FlightOverview> overviewTask;
    std::shared_ptr<std::atomic<bool>> overviewCancel;
    std::shared_ptr<const FlightOverview> overview;
    double nextOverview=0;
    void updateOverview(bool flying,double now,bool paused);
    std::shared_ptr<std::atomic<bool>> cancel;
    struct Retry { double until=0; int delay=5; };
    std::map<Section,Retry> retry;
    double nextRequest=0;
    Section locate(Point p) const;
    bool retain(Section key) const;
    void trim();
public:
    explicit MapStream(World first,std::optional<FlightTerrain> initialRegion={},
                       std::shared_ptr<const FlightOverview> initialOverview={}) {
        reset(std::move(first));
        region=std::move(initialRegion);
        overview=std::move(initialOverview);
    }
    ~MapStream() { stop(); }
    void stop();
    void reset(World first);
    void update(Point player,double now,bool paused=false,const std::vector<Point>& teammates={},
                std::optional<Point> flightDirection={},bool preload=false);
    const FlightTerrain* flightTerrain() const { return region?&*region:nullptr; }
    const auto& flightOverview() const { return overview; }
    void advance(Point& player,Point movement);
    void recenter(Point& player,bool airborne=false);
    float flightNode(Point p,bool includeDepth=false) const;
    float flightHeight(Point p) const;
    void returnToStart(Point& player);
    std::optional<float> waterLevel(Point p) const;
    const World& active() const {
        auto it=loaded.find(current);
        return it==loaded.end()?flightFrame:it->second;
    }
    const auto& sections() const { return loaded; }
    bool localSection(Section key) const;
    bool hasLocalDetail(Point p) const { auto key=locate(p); return localSection(key) && loaded.count(key); }
    bool contains(Point p) const { return loaded.count(locate(p))!=0; }
    Point offset(Section key) const;
    Point origin() const { return offset({0,0})*(-1); }
    double originLatitude() const { return lat; }
    double originLongitude() const { return lon; }
    float height(Point p) const;
    bool canEnter(Point p) const;
    bool clearPath(Point from,Point to,float treeClearance=0) const;
    std::optional<FightTarget> targetAhead(Point p,Point facing) const;
    std::string status;
    bool busy() const { return task.valid(); }
};

void testStream();
void checkStream(double lat,double lon);
