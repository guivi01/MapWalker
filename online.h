#pragma once
#include "encounter.h"
#include "game_clock.h"
#include "relay.h"

struct MouseLook;
struct Packet;

// The host simulates the encounter. All clients animate the other walkers.
class Online {
    struct Avatar {
        Point position{},face{0,1};
        Survivor skin=Survivor::Flux;
        Weapon weapon=Weapon::None;
        Strike move=Strike::LeftPunch;
        int attack=0,collect=0,reload=0,round=0;
        bool low=false,eyes=false;
        float range=0,pitch=0;
        void transfer(Packet& p);
    } local;
    struct Peer {
        Avatar avatar;
        unsigned serial=0;
        int seenAttack=0,seenCollect=0,seenReload=0;
        bool connected=false,ready=false;
    };
    std::array<Peer,4> peers{};
    std::unique_ptr<Relay> relay;
    int seat=-1;
    Weapon pendingPickup=Weapon::None;
    float pickupTime=0;
    void state(Packet&,Encounter&,GameClock&);
    void decode(const std::string&,Encounter&,GameClock&);
    friend void testOnline(const char*);
public:
    std::string code;
    bool geographic=false,offered=false,ready=false,running=false;
    double latitude=0,longitude=0;
    int round=1;
    bool connected() const { return seat>=0; }
    bool host() const { return seat==0; }
    bool busy() const { return bool(relay); }
    bool voiceAvailable() const { return relay && relay->voiceAvailable; }
    std::array<std::string,4> audio(const std::string& samples) { return relay->audio(samples); }
    std::array<float,4> distances(Point player) const;
    int count() const;
    int readyCount() const;
    void connect(const std::string& address,const std::string& invite);
    void leave(Encounter& encounter);
    void poll(Encounter&,GameClock&);
    void begin(const MapStream&,Point&,Encounter&);
    void attack(const Walker&,float range);
    void reload() { ++local.reload; }
    void collect(const Encounter&,const MapStream&,Point);
    void animate(Encounter&,const MapStream&,Walker&,float dt);
    void publish(Encounter&,GameClock&,const Walker&,Point,const MouseLook&,bool eyes);
    void labels(const MapStream&,const Encounter&,Camera,Point) const;
};
void testOnline(const char* sample=nullptr);
