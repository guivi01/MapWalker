#include "streaming.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <thread>

using namespace std;
namespace {
constexpr float span=2*limit;
bool adjacent(Section a,Section b) {
    return abs(a.first-b.first)<=1 && abs(a.second-b.second)<=1;
}
}

void MapStream::stop() {
    if(cancel) *cancel=true;
    if(regionalCancel) *regionalCancel=true;
    if(overviewCancel) *overviewCancel=true;
}

void MapStream::reset(World first) {
    stop();
    loaded.clear();
    region.reset();
    nextRegion=0;
    overview.reset();
    nextOverview=0;
    startTile={};
    current={};
    ahead.reset();
    teamSections.clear();
    lat=first.latitude; lon=first.longitude; scale=first.scale;
    loaded.emplace(current,move(first));
    retry.clear();
    status.clear();
    nextRequest=0;
}

Point MapStream::offset(Section key) const {
    return {(key.first-current.first)*span,(key.second-current.second)*span};
}

Section MapStream::locate(Point p) const {
    return {current.first+int(floor((p.x+limit)/span)),
            current.second+int(floor((p.z+limit)/span))};
}

float MapStream::flightNode(Point p,bool includeDepth) const {
    // Match the detailed grid on shared edges, including diagonal neighbours.
    if(abs(p.x)<=1251 && abs(p.z)<=1251)
        for(float dx:{-.1f,.1f}) for(float dz:{-.1f,.1f}) {
            Point q=p+Point{dx,dz};
            if(contains(q)) return height(q);
        }
    if(!region) return 0;
    Point relative=p+origin()-region->centre;
    constexpr int n=FlightTerrain::cells;
    int x=clamp(n/2+int(roundf(relative.x/FlightTerrain::step)),0,n);
    int z=clamp(n/2+int(roundf(relative.z/FlightTerrain::step)),0,n);
    float metres=region->metres[z*(n+1)+x];
    return (includeDepth?metres:max(0.f,metres))-active().terrain.seaLevelOffset;
}

float MapStream::flightHeight(Point p) const {
    if(contains(p)) return height(p);
    constexpr float step=FlightTerrain::step;
    Point a{floorf(p.x/step)*step,floorf(p.z/step)*step};
    Point t=(p-a)*(1.f/step);
    // Use the same diagonal as the regional terrain triangles.
    return flightNode(a)*(1-max(t.x,t.z))+flightNode(a+Point{step,step})*min(t.x,t.z)
        +flightNode(a+(t.x>t.z?Point{step,0}:Point{0,step}))*abs(t.x-t.z);
}

float MapStream::height(Point p) const {
    auto key=locate(p);
    auto it=loaded.find(key);
    if(it==loaded.end()) return active().terrain.at(p);
    auto& terrain=it->second.terrain;
    return terrain.at(p-offset(key))+(terrain.seaLevelOffset-active().terrain.seaLevelOffset);
}

optional<FightTarget> MapStream::targetAhead(Point p,Point facing) const {
    optional<FightTarget> best;
    float floor=height(p);
    auto consider=[&](Point d,float radius,float bottom,float top) {
        float ahead=d.x*facing.x+d.z*facing.z;
        float across=abs(d.x*facing.z-d.z*facing.x);
        if(ahead<=0 || across>ahead*.7f+radius*.5f || top<.035f || bottom>1.8f) return;
        FightTarget candidate{max(0.f,hypotf(d.x,d.z)-radius),top};
        if(candidate.distance>(candidate.low()?.62f:1.f)) return;
        if(!best || candidate.distance<best->distance) best=candidate;
    };
    for(auto& [key,w]:loaded) {
        Point local=p-offset(key);
        float dy=w.terrain.seaLevelOffset-active().terrain.seaLevelOffset-floor;
        for(auto& patch:w.banks) {
            float r=patch.radius();
            if(r>0) consider(patch.stone()-local,r,patch.centreY()+dy-r,patch.centreY()+dy+r);
        }
        for(auto& tree:w.trees) {
            Point d=tree.p-local;
            if(abs(d.x)>1+tree.radius() || abs(d.z)>1+tree.radius()) continue;
            float ground=w.terrain.at(tree.p)+dy;
            consider(d,tree.radius(),ground,ground+tree.height);
        }
        for(auto& b:w.blocks) {
            if(local.x<b.lo.x-1 || local.x>b.hi.x+1 || local.z<b.lo.z-1 || local.z>b.hi.z+1) continue;
            // Intersect the facing ray with each wall, including long facades
            // whose centre may be far outside the player's reach.
            auto walls=[&](const Path& ring) {
                if(ring.empty()) return;
                Point a=ring.back()-local;
                for(auto vertex:ring) {
                    Point bEnd=vertex-local;
                    float x=a.x*facing.z-a.z*facing.x;
                    float y=bEnd.x*facing.z-bEnd.z*facing.x;
                    if((x<=0 && y>0) || (x>=0 && y<0))
                        consider(a+(bEnd-a)*(x/(x-y)),0,b.ground+b.base+dy,b.ground+b.height+dy);
                    a=bEnd;
                }
            };
            walls(b.ring);
            for(auto& hole:b.holes) walls(hole);
        }
    }
    return best;
}

bool MapStream::canEnter(Point p) const {
    auto key=locate(p);
    auto it=loaded.find(key);
    if(it==loaded.end() || !it->second.walkable(p-offset(key))) return false;
    // A mapped footprint or trunk can straddle an edge even if only one
    // server response includes it.
    for(auto& [other,w]:loaded) {
        if(other==key) continue;
        Point local=p-offset(other);
        if(!w.unobstructed(local)) return false;
        if(abs(local.x)>limit+1.5f || abs(local.z)>limit+1.5f) continue;
        for(auto& t:w.trees) {
            auto d=t.p-local;
            float r=t.radius()+.38f;
            if(d.x*d.x+d.z*d.z<r*r) return false;
        }
    }
    return true;
}

bool MapStream::clearPath(Point from,Point to,float treeClearance) const {
    Point d=to-from;
    float length2=max(.00001f,d.x*d.x+d.z*d.z);
    for(auto& [key,w]:loaded) {
        Point a=from-offset(key),b=to-offset(key);
        for(auto& block:w.blocks) if(block.blocksWalking() && block.intersects(a,b)) return false;
        for(auto& lake:w.water) if(lake.intersects(a,b)) return false;
        for(auto& tree:w.trees) {
            Point rel=tree.p-a;
            float t=clamp((rel.x*d.x+rel.z*d.z)/length2,0.f,1.f);
            Point gap=rel-d*t;
            float radius=tree.radius()+treeClearance;
            if(gap.x*gap.x+gap.z*gap.z<radius*radius) return false;
        }
    }
    return true;
}

bool MapStream::localSection(Section key) const {
    return (ahead && key==*ahead) || adjacent(current,key);
}

bool MapStream::retain(Section key) const {
    if(localSection(key)) return true;
    for(auto centre:teamSections) if(adjacent(centre,key)) return true;
    return false;
}

void MapStream::returnToStart(Point& player) {
    ahead.reset();
    current={};
    trim();
    player=active().spawn;
}

optional<float> MapStream::waterLevel(Point p) const {
    auto key=locate(p);
    auto it=loaded.find(key);
    if(it==loaded.end()) return {};
    auto& w=it->second;
    for(auto& a:w.water) if(a.contains(p-offset(key)))
        return a.height+w.terrain.seaLevelOffset-active().terrain.seaLevelOffset;
    return {};
}

void MapStream::trim() {
    if(!retain({}) && startTile.empty()) startTile=loaded.extract(Section{});
    if(retain({}) && !startTile.empty()) loaded.insert(move(startTile));
    for(auto it=loaded.begin();it!=loaded.end();)
        if(!retain(it->first)) it=loaded.erase(it); else ++it;
    for(auto it=retry.begin();it!=retry.end();)
        if(!retain(it->first)) it=retry.erase(it); else ++it;
    // A stale detail request must not cancel the independent horizon download.
    if(task.valid() && !retain(pending)) *cancel=true;
}

void MapStream::advance(Point& p,Point movement) {
    int steps=max(1,int(ceil(hypotf(movement.x,movement.z)/.10f)));
    Point delta=movement*(1.f/steps);
    for(int i=0;i<steps;i++) {
        float rise=height(p+delta)-height(p);
        float run=hypotf(delta.x,delta.z);
        Point stride=delta*(run>0?run/hypotf(run,rise):0);
        if(canEnter(p+Point{stride.x,0})) p.x+=stride.x;
        if(canEnter(p+Point{0,stride.z})) p.z+=stride.z;
        recenter(p);
    }
}

void MapStream::recenter(Point& p,bool airborne) {
    auto key=locate(p);
    if(key!=current && (airborne || loaded.count(key))) {
        if(!loaded.count(key)) {
            flightFrame.geographic=active().geographic;
            flightFrame.terrain.seaLevelOffset=active().terrain.seaLevelOffset;
            flightFrame.scale=scale;
            flightFrame.latitude=lat-key.second*span/111320.;
            flightFrame.longitude=lon+key.first*span/(111320.*scale);
        }
        p=p-offset(key);
        current=key;
        ahead.reset();
        trim();
    }
}

void MapStream::updateRegion(bool enabled,double now,bool paused) {
    if(!enabled && regionalCancel) *regionalCancel=true;
    if(regionalTask.valid() && regionalTask.wait_for(chrono::seconds(0))==future_status::ready) {
        try {
            auto next=regionalTask.get();
            if(!*regionalCancel) region=move(next);
        } catch(const exception&) {
            if(!*regionalCancel) nextRegion=now+60;
        }
    }
    if(!enabled || paused || !active().geographic || regionalTask.valid() || now<nextRegion) return;
    Point centre=origin();
    if(region && abs(region->centre.x-centre.x)<5000 && abs(region->centre.z-centre.z)<5000) return;
    regionalCancel=make_shared<atomic<bool>>(false);
    regionalTask=async(launch::async,[latitude=active().latitude,longitude=active().longitude,
                                     factor=scale,centre,token=regionalCancel] {
        return loadFlightTerrain(latitude,longitude,factor,centre,*token);
    });
}

void MapStream::updateOverview(bool flying,double now,bool paused) {
    if(!flying && overviewCancel) *overviewCancel=true;
    if(overviewTask.valid() && overviewTask.wait_for(chrono::seconds(0))==future_status::ready) {
        try {
            auto next=overviewTask.get();
            if(!*overviewCancel) overview=make_shared<FlightOverview>(move(next));
        } catch(const exception&) {
            if(!*overviewCancel) nextOverview=now+60;
        }
    }
    if(!flying || paused || !active().geographic || overviewTask.valid() || now<nextOverview) return;
    // Reuse the same cache keys on the return trip. Keep the previous map
    // visible while the next one loads and avoid oscillating at a grid edge.
    Point p=origin();
    if(overview && abs(p.x-overview->centre.x)<4000 && abs(p.z-overview->centre.z)<4000) return;
    Point centre{roundf(p.x/4000)*4000,roundf(p.z/4000)*4000};
    double latitude=lat-centre.z/111320.,longitude=lon+centre.x/(111320.*scale);
    overviewCancel=make_shared<atomic<bool>>(false);
    overviewTask=async(launch::async,[latitude,longitude,factor=scale,centre,token=overviewCancel] {
        return loadFlightOverview(latitude,longitude,factor,centre,*token);
    });
}

void MapStream::update(Point player,double now,bool paused,const vector<Point>& teammates,
                       optional<Point> flightDirection,bool preload) {
    updateRegion(preload || flightDirection.has_value(),now,paused);
    updateOverview(flightDirection.has_value(),now,paused);
    status.clear();
    // The survival host needs collision data near each teammate, even when
    // that section no longer borders the host's own rendering window.
    vector<Section> centres;
    for(Point p:teammates) centres.push_back(locate(p));
    if(centres!=teamSections || (ahead && !flightDirection)) {
        if(!flightDirection) ahead.reset();
        teamSections=move(centres);
        trim();
    }
    if(task.valid() && task.wait_for(chrono::seconds(0))==future_status::ready) {
        try {
            World world=task.get();
            if(!*cancel && retain(pending)) {
                loaded.emplace(pending,move(world));
                retry.erase(pending);
            }
        } catch(const exception&) {
            if(!*cancel) {
                auto& failure=retry[pending];
                failure.until=now+failure.delay;
                failure.delay=min(60,failure.delay*2);
            }
        }
    }
    if(paused) return;

    // Warm the local window without competing with approaching players.
    // Teammates and targeted checks only need the edges they approach.
    float best=1e6f;
    bool urgent=false;
    Section target{};
    auto consider=[&](Point p,Section centre,bool localPlayer) {
        Point local=p-offset(centre);
        for(int x=-1;x<=1;x++) for(int z=-1;z<=1;z++) {
            Section key{centre.first+x,centre.second+z};
            if(loaded.count(key)) continue;
            float dx=x?limit-x*local.x:0,dz=z?limit-z*local.z:0;
            bool flight=flightDirection && localPlayer;
            bool nearEdge=max(dx,dz)<=200;
            if(!nearEdge && !(localPlayer && (preload || flight))) continue;
            if(auto it=retry.find(key);it!=retry.end() && now<it->second.until) {
                if(nearEdge) status="Section unavailable. Retrying in "+to_string(int(ceil(it->second.until-now)))+" s";
                continue;
            }
            float distance=(x || z)?hypotf(dx,dz):-1.f;
            // Queue the section ahead first, then fill the surrounding
            // 3 x 3 window without competing simultaneous Overpass requests.
            if(flight && distance>0) {
                float along=(flightDirection->x*x*dx+flightDirection->z*z*dz)/distance;
                distance*=1-.75f*along;
            }
            if(!nearEdge && !flight) distance+=500;
            if(distance<best) { best=distance; target=key; urgent=nearEdge; }
        }
    };
    consider(player,current,true);
    for(size_t i=0;i<teammates.size();++i) consider(teammates[i],teamSections[i],false);
    if(flightDirection && preload && !task.valid() && now>=nextRequest) {
        // Trace the heading just past the outer edge of the 3 x 3 window.
        // Keep at most one extra section, even when circling an airport.
        Point f=*flightDirection;
        auto exitDistance=[](float p,float d) {
            return abs(d)<.0001f?1e9f:(copysignf(3*limit,d)-p)/d;
        };
        float t=min(exitDistance(player.x,f.x),exitDistance(player.z,f.z));
        if(t<1e9f) {
            Section next=locate(player+f*(t+1));
            Section edge=locate(player+f*(t-1));
            if(loaded.count(edge) && !loaded.count(next) && best>t*.25f &&
               (!retry.count(next) || now>=retry.at(next).until)) {
                ahead=next;
                trim();
                if(!loaded.count(next)) {
                    best=t*.25f;
                    target=next;
                    urgent=false;
                }
            }
        }
    }
    if(best==1e6f) return;
    if(task.valid() || now<nextRequest) {
        if(urgent && status.empty()) status="Loading nearby map...";
        return;
    }
    pending=target;
    bool offline=!active().geographic;
    double latitude=lat-target.second*span/111320.;
    double longitude=lon+target.first*span/(111320.*scale);
    // Workers receive only value copies. No GPU or live scene state is shared.
    vector<Border> borders;
    for(auto& [key,w]:loaded) if(adjacent(key,target)) {
        Border edge{key.first-target.first,key.second-target.second};
        constexpr int n=Terrain::cells;
        for(int i=0;i<=n;i++) {
            int x=edge.dx<0?n:edge.dx>0?0:i;
            int z=edge.dz<0?n:edge.dz>0?0:i;
            edge.metres[i]=w.terrain.node(x,z)+w.terrain.seaLevelOffset;
        }
        borders.push_back(edge);
    }
    cancel=make_shared<atomic<bool>>(false);
    task=async(launch::async,[offline,latitude,longitude,factor=scale,borders,token=cancel] {
        if(offline) return demo();
        return loadSection(latitude,longitude,factor,borders,*token);
    });
    nextRequest=now+(offline?0.:1.);
    if(urgent) status="Loading nearby map...";
}

namespace {
void settle(MapStream& stream,Point p,double now,const vector<Point>& team={}) {
    stream.update(p,now,false,team);
    auto deadline=chrono::steady_clock::now()+chrono::seconds(110);
    while(stream.busy()) {
        if(chrono::steady_clock::now()>deadline) throw runtime_error("Section load timed out");
        this_thread::sleep_for(chrono::milliseconds(2));
        stream.update(p,now,true,team);
    }
}
}

void testStream() {
    World first=demo();
    first.trees.push_back({{249.9f,3},11,18});
    first.trees.push_back({{0,0},11,19});
    MapStream stream(move(first));
    Point p{-2,0};
    stream.advance(p,{4,0});
    if(p.x>-.75f) throw runtime_error("Passed through trunk");
    p={-2,1};
    stream.advance(p,{4,0});
    if(p.x<1.9f) throw runtime_error("Blocked by canopy");
    p={249,0};
    stream.advance(p,{2,0});
    if(p.x>250 || stream.busy()) throw runtime_error("Entered missing section");
    settle(stream,p,1);
    stream.advance(p,{3,0});
    if(stream.origin().x!=500 || p.x>-246) throw runtime_error("East crossing");
    auto across=stream.targetAhead({-249,3},{-1,0});
    if(!across || across->low() || abs(across->distance-.726f)>.002f)
        throw runtime_error("Combat target across streaming seam");
    Point fromEast{-248,3};
    stream.advance(fromEast,{-4,0});
    if(stream.origin().x!=500 || fromEast.x< -249.4f) throw runtime_error("Trunk at seam");
    stream.advance(p,{-6,0});
    if(stream.origin().x!=0 || p.x<245) throw runtime_error("West crossing");
    p={249,249};
    settle(stream,p,2); settle(stream,p,3);
    stream.advance(p,{3,3});
    if(stream.origin().x!=500 || stream.origin().z!=500) throw runtime_error("Diagonal crossing");
    for(int i=0;i<5;i++) {
        p={0,-249};
        settle(stream,p,4+i);
        stream.advance(p,{0,-3});
        if(p.z<247 || stream.sections().size()>9) throw runtime_error("North crossing or retention");
    }
    stream.returnToStart(p);
    if(stream.origin().x || stream.origin().z || p.x!=stream.active().spawn.x ||
       p.z!=stream.active().spawn.z || stream.active().trees.back().seed!=19)
        throw runtime_error("Original lobby tile lost on respawn");
    stream.update({},11,false,{},Point{1,0});
    while(stream.busy()) {
        this_thread::sleep_for(chrono::milliseconds(2));
        stream.update({},11,true,{},Point{1,0});
    }
    if(!stream.sections().count({1,0})) throw runtime_error("Flight prefetch missed heading");
    stream.update({249,0},12);
    stream.reset(demo());
    settle(stream,{},13);
    if(stream.sections().size()!=1) throw runtime_error("Stale section after reset");
    settle(stream,{},14,{{1500,0}});
    if(!stream.contains({1500,0}) || stream.hasLocalDetail({1500,0}))
        throw runtime_error("Distant teammate section must be collision only");
    settle(stream,{},15);
    if(stream.sections().size()!=1) throw runtime_error("Departed teammate section retained");

    auto warm=[&](Point player,optional<Point> heading={}) {
        stream.update(player,20,false,{},heading,true);
        while(stream.busy()) {
            this_thread::sleep_for(chrono::milliseconds(2));
            stream.update(player,20,true,{},heading,true);
        }
    };
    for(int i=0;i<8;i++) warm({});
    if(stream.sections().size()!=9 || !stream.status.empty()) throw runtime_error("Startup window incomplete");
    warm({},Point{1,0});
    if(stream.sections().size()!=10 || !stream.hasLocalDetail({1000,0})) throw runtime_error("Missing flight lookahead");
    p={251,0};
    stream.recenter(p);
    if(!stream.contains({500,0}) || stream.sections().size()>9) throw runtime_error("Lost prefetched neighbour");
    warm(p,Point{1,0});
    if(stream.sections().size()>10) throw runtime_error("Flight window grew beyond limit");
    warm(p);
    if(stream.sections().size()>9) throw runtime_error("Flight window retained after landing");
}

void checkStream(double lat,double lon) {
    MapStream stream(loadWorld(lat,lon));
    Point p{249,0};
    settle(stream,p,1);
    if(stream.sections().size()==1) {
        stream.update(p,2);
        if(stream.busy() || stream.status.empty()) throw runtime_error("Missing retry delay");
        settle(stream,p,17);
    }
    if(stream.sections().size()!=2) throw runtime_error("Neighbour unavailable");
    auto& east=stream.sections().at({1,0});
    bool clear=false;
    for(int z=-70;z<=70 && !clear;z++) {
        clear=true;
        for(int i=-6;i<=6;i++) {
            if(!stream.active().walkable({250.f+min(0,i),float(z)}) ||
               !east.walkable({-250.f+max(0,i),float(z)})) clear=false;
        }
        p.z=float(z);
    }
    if(!clear) throw runtime_error("No clear test crossing");
    for(int z=-250;z<=250;z++) {
        Point edge{limit,float(z)};
        if(abs(stream.height(edge)-stream.active().terrain.at(edge))>.001f)
            throw runtime_error("Elevation seam");
    }
    stream.advance(p,{3,0});
    if(stream.origin().x!=500) throw runtime_error("Crossing failed");
    stream.advance(p,{-6,0});
    if(stream.origin().x!=0) throw runtime_error("Return failed");
    cout<<"Crossed at z="<<p.z<<endl;
    cout<<"Section round trip passed"<<endl;
}
