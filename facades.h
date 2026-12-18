#pragma once
#include "world.h"
#include <memory>

class MapStream;

class PhotoLayer {
    struct State;
    std::unique_ptr<State> state;
public:
    PhotoLayer();
    ~PhotoLayer();
    void reset();
    void update(const MapStream& map);
    void hud(const World& world) const;
    bool hasPhotos() const;
    unsigned texture(std::uint64_t key) const;
};
void loadScenery(World& world,const std::vector<Border>& borders);
void testFacades();
int checkFacades();
