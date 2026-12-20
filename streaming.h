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
    Section current{}, pending{};
    double lat=0,lon=0,scale=1;
    std::future<World> task;
    std::shared_ptr<std::atomic<bool>> cancel;
    struct Retry { double until=0; int delay=15; };
    std::map<Section,Retry> retry;
    double nextRequest=0;
    Section locate(Point p) const;
    void trim();
public:
    explicit MapStream(World first) { reset(std::move(first)); }
    ~MapStream() { stop(); }
    void stop();
    void reset(World first);
    void update(Point player,double now,bool paused=false);
    void advance(Point& player,Point movement);
    const World& active() const { return loaded.at(current); }
    const auto& sections() const { return loaded; }
    Point offset(Section key) const;
    Point origin() const { return offset({0,0})*(-1); }
    float height(Point p) const;
    bool canEnter(Point p) const;
    bool clearPath(Point from,Point to,float treeClearance=0) const;
    std::optional<FightTarget> targetAhead(Point p,Point facing) const;
    std::string status;
    bool busy() const { return task.valid(); }
};

void testStream();
void checkStream(double lat,double lon);
