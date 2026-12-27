#pragma once
#include "game_clock.h"
#include <ctime>
#include <future>
#include <string>

struct Atmosphere {
    float clouds=0,rain=0,snow=0,fog=0;
    float windX=0,windZ=0;
    void approach(const Atmosphere& target,float seconds);
};

struct WeatherReport {
    std::string label;
    Atmosphere air;
    float celsius=0;
    int utcOffset=0,sunrise=-1,dayLength=0;
    int localMinute(std::time_t now) const;
    SkyLight sky(int minute) const;
};

// Normalized retained snow for the current district, independent of falling flakes.
struct Snowpack {
    float ground=0,roofs=0;
    // Returns new snowfall even when ground cover is saturated.
    float update(const WeatherReport& report,float seconds);
};

class Weather {
    std::string key;
    WeatherReport report;
    std::future<WeatherReport> pending;
    bool rejected=false;
    double latitude=0, longitude=0, refresh=0, earliest=0;
public:
    Weather();
    const WeatherReport& update(double lat,double lon,double now);
};

void testWeather();
int checkWeather(double lat,double lon);
