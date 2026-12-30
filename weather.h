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
    float snowDepthCm=-1, snowfallCmPerHour=0;
    unsigned revision=0;
    int localMinute(std::time_t now) const;
    SkyLight sky(int minute) const;
};

// Normalized retained snow for the current district, independent of falling flakes.
struct Snowpack {
    float ground=0,roofs=0;
    double depthCm=0,roofCm=0,correction=0,roofCorrection=0;
    unsigned revision=0;
    bool initialized=false;
    // Returns new snowfall even when ground cover is saturated.
    float update(const WeatherReport& report,float seconds);
};

class Weather {
    std::string key;
    WeatherReport report;
    std::future<WeatherReport> pending;
    bool rejected=false;
    unsigned revision=0;
    double latitude=0, longitude=0, refresh=0, earliest=0;
public:
    Weather();
    const char* provider() const { return key.empty()?"Open-Meteo":"OpenWeather"; }
    const WeatherReport& update(double lat,double lon,double now);
};

void testWeather();
int checkWeather(double lat,double lon);
