#pragma once
#include "encounter.h"
#include "game_clock.h"
#include "relay.h"
#include "flight_game.h"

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
        int mapNorth=0,mapEast=0;
        bool sameMap(const Avatar& other) const {
            return mapNorth==other.mapNorth && mapEast==other.mapEast;
        }
        bool low=false,eyes=false;
        float range=0,pitch=0;
        void transfer(Packet& p);
    } local;
    struct Peer {
        Avatar avatar;
        std::string offer;
        bool voiceOnly=false;
        AirMode airOffer=AirMode::None;
        unsigned serial=0;
        int seenAttack=0,seenCollect=0,seenReload=0;
        bool connected=false,ready=false,muted=false;
    };
    std::array<Peer,4> peers{};
    std::unique_ptr<Relay> relay;
    std::unique_ptr<Relay> proposed;
    bool partyActive=false;
    Point sectionOffset{};
    float flightDatum=0;
    std::string proposalCode;
    int seat=-1;
    Weapon pendingPickup=Weapon::None;
    float pickupTime=0;
    void state(Packet&,Encounter&,GameClock&);
    void decode(const std::string&,Encounter&,GameClock&);
    friend void testOnline(const char*);
public:
    FlightGame flight;
    int pilot() const { return seat<0?0:seat; }
    Vector3 flightOrigin(const MapStream&) const;
    void newFlight(const MapStream&);
    void updateFlight(const MapStream&,const Vehicle&,bool firing,float dt);
    std::string code;
    bool geographic=false,offered=false,ready=false,running=false,lobby=false;
    bool plaza=false,plazaGame=false;
    bool steamParty=false;
    AirMode proposedFlight=AirMode::None;
    AirMode flightOffer(int id) const { return peers.at(id).airOffer; }
    bool steamOffer(int id) const { return peers.at(id).voiceOnly; }
    bool publicVoice() const { return plaza || plazaGame; }
    bool visitor(int id) const { return peers.at(id).ready; }
    bool muted(int id) const { return peers.at(id).muted; }
    void toggleMute(int id) { peers.at(id).muted=!peers.at(id).muted; }
    std::string proposalError;
    bool proposing() const { return bool(proposed); }
    bool advertised() const { return !proposalCode.empty(); }
    int waiting=0;
    const std::string& offer(int id) const { return peers.at(id).offer; }
    void visitPlaza(const std::string& address,double lat,double lon);
    void propose(const std::string& address,bool voiceOnly=false,AirMode mode=AirMode::None);
    void cancelProposal();
    void enterProposal(const std::string& address,int id);
    double latitude=0,longitude=0;
    int round=1;
    bool connected() const { return seat>=0; }
    bool host() const { return !plaza && seat==0; }
    bool busy() const { return bool(relay); }
    bool canStream() const { return !busy() || (ready && running); }
    bool canTravel() const { return lobby && !flight.active() && ready && running && !plazaGame; }
    void travel(const World& destination,Encounter& game);
    std::vector<Point> combatTeammates() const;
    struct Arrival {
        Point offset;
        double lat,lon,scale;
    };
    Arrival arrival() const;
    void crossSection(Point shift,Encounter& game);
    bool partyVoice() const { return plazaGame || partyActive; }
    bool voiceAvailable() const { return voiceRelay() && voiceRelay()->voiceAvailable; }
    std::array<std::string,4> audio(const std::string& samples) { return voiceRelay()->audio(samples); }
    std::array<float,4> distances(Point player) const;
    int count() const;
    int readyCount() const;
    void connect(const std::string& address,const std::string& invite,bool createLobby=false);
    void leave(Encounter& encounter);
    void poll(Encounter&,GameClock&);
    void begin(const MapStream&,Point&,Encounter&);
    void attack(const Walker&,float range);
    void reload() { ++local.reload; }
    void collect(const Encounter&,const MapStream&,Point);
    void animate(Encounter&,const MapStream&,Walker&,float dt);
    void publish(Encounter&,GameClock&,const Walker&,Point,const MouseLook&,bool eyes);
    void labels(const MapStream&,const Encounter&,Camera,Point) const;
private:
    Relay* voiceRelay() const { return partyActive?proposed.get():relay.get(); }
};
void testOnline(const char* sample=nullptr);
