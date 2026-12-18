#pragma once
#include <algorithm>
#include <cmath>

struct SkyLight {
    float angle, slope, daylight, twilight;
};

class GameClock {
    double minutes;
    double held=0;
    int direction=0;
public:
    explicit GameClock(int start=9*60):minutes(start) {}
    int minuteOfDay() const { return int(minutes); }
    void update(double seconds,int adjustment) {
        if(adjustment!=direction) {
            direction=adjustment;
            held=0;
            minutes+=15*direction;
        }
        if(direction) {
            // Delay continuous scrubbing so a tap always moves a quarter hour.
            double before=std::max(0.,held-.25);
            held+=seconds;
            minutes+=direction*180*(std::max(0.,held-.25)-before);
        } else minutes+=seconds;
        minutes=std::fmod(minutes,1440.);
        if(minutes<0) minutes+=1440;
    }
    SkyLight sky() const {
        // East at 06:00, south at noon, west at 18:00.
        float angle=float((720-minutes)*3.141592653589793/720);
        float altitude=std::cos(angle);
        float t=std::clamp((altitude+.20f)/.48f,0.f,1.f);
        float day=t*t*(3-2*t);
        return {angle,.38f+.86f*std::abs(altitude),day,4*day*(1-day)};
    }
};
