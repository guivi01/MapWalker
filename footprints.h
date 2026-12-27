#pragma once
#include "world.h"
#include <algorithm>
#include <cmath>
#include <deque>

struct Footprint {
    Point centre,direction;
    float side,depth,remaining;
    bool zombie;
};

struct Stride {
    std::optional<Point> last;
    float travelled=0,side=1;
};

struct Footprints {
    std::deque<Footprint> marks;
    unsigned revision=0;

    void bury(float freshSnow) {
        if(freshSnow<=0 || marks.empty()) return;
        // A shallow depression fills long before a fresh layer covers bare ground.
        float fill=freshSnow/.25f;
        for(auto& mark:marks) mark.remaining-=fill;
        while(!marks.empty() && marks.front().remaining<=0) marks.pop_front();
    }

    void walk(Stride& stride,Point position,float depth,bool zombie) {
        Point start=stride.last.value_or(position);
        stride.last=position;
        Point delta=position-start;
        float distance=std::hypot(delta.x,delta.z);
        if(distance>2 || depth<=0) {
            stride.travelled=0;
            return;
        }
        if(distance<.00001f) return;
        Point forward=delta*(1/distance),right={-forward.z,forward.x};
        float step=zombie?.49f:.68f;
        stride.travelled+=distance;
        while(stride.travelled>=step) {
            stride.travelled-=step;
            float along=distance-stride.travelled;
            Point centre=start+forward*along+right*(stride.side*(zombie?.15f:.105f));
            marks.push_back({centre,forward,stride.side,depth,1,zombie});
            if(marks.size()>2048) marks.pop_front();
            stride.side=-stride.side;
            ++revision;
        }
    }
};
