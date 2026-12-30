#pragma once
#include "character.h"
#include "streaming.h"
#include "zombies.h"
#include "footprints.h"
#include <memory>
#include <random>
#include <vector>

struct FirstPersonView;

class Encounter {
    friend class Online;
    friend void testOnline(const char*);
    struct Ally {
        Walker walker;
        Point position{};
        bool present=false;
    };
    std::array<Ally,4> allies{};
    bool team=false,guest=false;
    enum class Supply { Bandage, Dressing, Pouch, FirstAid, Trauma, Bat, Machete, Pistol, Shotgun, BBGun, Launcher, Lewis, Minimi, Ammo1, Ammo2, Ammo3, Count };
    struct Pack {
        const char* name;
        int firstLevel;
        int healing;
        float height;
        std::optional<Point> position;
        Weapon weapon=Weapon::None;
        bool isAmmo() const { return !healing && weapon==Weapon::None; }
    };
    std::array<Pack,int(Supply::Count)> packs{{
        {"Bandage roll",1,10,.14f}, {"Field dressing",3,20,.10f},
        {"Medic pouch",5,30,.24f}, {"First aid case",7,40,.32f}, {"Trauma bag",9,50,.46f},
        {"Baseball bat",1,0,.16f,{},Weapon::BaseballBat}, {"Machete",3,0,.16f,{},Weapon::Machete},
        {"Pistol",2,0,.26f,{},Weapon::Pistol}, {"Shotgun",4,0,.26f,{},Weapon::Shotgun},
        {"BB gun",1,0,.31f,{},Weapon::BBGun}, {"Grenade launcher",9,0,.33f,{},Weapon::Launcher},
        {"Lewis gun",6,0,.37f,{},Weapon::Lewis}, {"M249 Minimi",8,0,.35f,{},Weapon::Minimi},
        {"Ammo",2,0,.44f}, {"Ammo",5,0,.44f}, {"Ammo",8,0,.44f}
    }};
    int nearbyPack(const MapStream& map,Point player) const;
    int damageBonus() const { return (level-1)*5; }
    static void drawPack(Supply type,Vector3 base);
    enum class Behaviour { Roam, Patrol, Guard };
    struct Enemy {
        Behaviour behaviour=Behaviour::Roam;
        Point home{},goal{};
        Point p{};
        float phase=0,idleTime=0,moving=0,running=0;
        float searchDelay=20,retarget=0;
        float yaw=0,wander=0,memory=0,sight=0,windup=0,cooldown=0,stun=0,respawn=0;
        ZombieMotion attack=ZombieMotion::Count, previous=ZombieMotion::Count;
        float attackTime=0,attackBlend=0;
        ZombieMotion reaction=ZombieMotion::Count,source=ZombieMotion::Walk;
        float reactionTime=0,sourceTime=0;
        ZombieMotion locomotion() const {
            if(moving<.5f) return crawling?ZombieMotion::Rest:ZombieMotion::Idle;
            return crawling?ZombieMotion::Crawl:running>.5f?ZombieMotion::Run:ZombieMotion::Walk;
        }
        bool visible() const { return hp>0 || reaction!=ZombieMotion::Count; }
        bool crawling=false,aggressive=false,defeated=false,posed=false;
        int hp=0;
    };
    struct Placement { Vector3 position; float tilt; };
    Placement placement(const MapStream& map,const Enemy& e) const;
    int preferred=-1;
    static constexpr int lastLevel=10, capacity=4+lastLevel;
    int level=1,levelKills=0;
    float preparation=0,clearTime=0;
    bool victory=false;
    std::array<bool,int(Weapon::Count)> inventory{true};
    // The team shares loose ammunition. Loaded magazines belong to each seat.
    std::array<int,int(Weapon::Count)> rounds=ammoLimit;
    struct Loadout {
        std::array<int,int(Weapon::Count)> loaded{};
        Weapon loading=Weapon::None;
        float elapsed=0;
        Loadout() {
            for(int i=int(Weapon::Pistol);i<int(Weapon::Count);++i) loaded[i]=feeds[i].capacity;
        }
    };
    std::array<Loadout,4> loadouts{};
    int localSeat=0;
    void requestReload(const Walker& walker,int seat);
    void advanceReload(Walker& walker,int seat,float dt);
    bool needsAmmo() const;
    struct Shot {
        Weapon item=Weapon::None;
        Point start{},end{};
        float height=0,endHeight=0,age=0,flight=0;
        bool wall=false,pellet=false;
    };
    std::vector<Shot> shots;
    float aimDistance=0;
    void hit(Enemy& e,Point origin,int amount,Strike move,float visualDelay=0);
    void fire(const MapStream& map,Point player,const Walker& walker,const FirstPersonView* view,int seat);
    void melee(const MapStream& map,Point player,const Walker& walker);
    int waveSize() const { return 4+level; }
    int health(bool low) const { return (low?50:80)+(level-1)*(low?6:10); }
    int damage(bool low) const { return (low?10:15)+(level-1)*(low?1:2); }
    float pace() const { return 1+.05f*(level-1); }
    std::array<Enemy,capacity> enemies{};
    Stride playerStride;
    std::array<Stride,4> allyStrides{};
    std::array<Stride,capacity> enemyStrides{};
    Footprints footprints;
    std::array<ZombieKind,zombieKindCount> roster{ZombieKind::Shiver,ZombieKind::Haze,ZombieKind::Chime,
        ZombieKind::Shroud,ZombieKind::Murk,ZombieKind::MunicipalPatrol,ZombieKind::MetropolitanResponse,ZombieKind::RuralGuard};
    ZombieKind kindAt(int slot) const { return roster[slot%zombieKindCount]; }
    std::array<std::unique_ptr<Zombie>,capacity> rigs{};
    std::mt19937 rng;
    int hp=100,kills=0;
    float immunity=0;
    struct Drop {
        Point p,velocity;
        float height,vertical,size,age=0;
    };
    std::vector<Drop> drops;
    std::mt19937 effectsRng{3571}; // Visual variation must not change combat rolls.
    float deathAge=0;
    Point playerPool{};
    void bleed(Point origin,Point direction,float height,bool lethal,float delay=0);
    void advanceBlood(const MapStream& map,float dt);
    float random(float lo,float hi);
    bool spawn(Enemy& e,const MapStream& map,Point player,int index);
    inline static constexpr int radarRanges[]={25,55,100,250,500,750};
    int radarZoom=1;
    bool zoomPressed=false;
    Enemy* target(const MapStream& map,Point player,Point facing,int posture,const WeaponAttack* weapon);
    void pursue(Walker& walker,Enemy& e,int index,const MapStream& map,Point player,float dt);
    friend void testEncounter();
public:
    // Fists, bat, machete, pistol, shotgun, BB gun, launcher, Lewis, M249.
    inline static constexpr std::array<int,int(Weapon::Count)> ammoLimit{0,0,0,24,10,60,4,48,100};
    int ammo(Weapon item) const { return rounds[int(item)]; }
    int loaded(Weapon item) const { return loadouts[localSeat].loaded[int(item)]; }
    bool empty(Weapon item) const { return item>=Weapon::Pistol && !loaded(item); }
    bool reloading() const { return loadouts[localSeat].loading!=Weapon::None; }
    float reloadProgress() const {
        const auto& slot=loadouts[localSeat];
        return reloading()?slot.elapsed/feeds[int(slot.loading)].seconds:0;
    }
    void reload(const Walker& walker) { requestReload(walker,localSeat); }
    void updateReload(Walker& walker,float dt) { advanceReload(walker,localSeat,dt); }
    void setupProjectilePreview();
    const Footprints& trackSnow(Point player,Point origin,float depth,float freshSnow,bool riding=false);
    Point setupAmmoPreview(Point player,Walker& walker);
    explicit Encounter(unsigned seed=std::random_device{}()):rng(seed) {}
    void reset();
    void placePacks(const MapStream& map,Point player,bool preview=false);
    void beginLevel(const MapStream& map,Point player);
    bool won() const { return victory; }
    bool owns(Weapon item) const { return inventory[int(item)]; }
    bool collect(const MapStream& map,Point player,Walker& walker);
    void setupBattleCheck();
    void setupBloodPreview(bool playerDeath);
    void rebase(Point delta);
    bool dead() const { return hp<=0; }
    bool blocked(Point from,Point to) const;
    int hover(const MapStream& map,Ray ray,float* hitDistance=nullptr) const;
    Point position(int index) const { return enemies[index].p; }
    Strike fight(Walker& walker,const MapStream& map,Point player,int hovered=-1,float cursorDistance=0);
    void update(const MapStream& map,Point player,Walker& walker,float dt,const FirstPersonView* view=nullptr);
    void prepare(Point player,float radius);
    void draw(const MapStream& map,Point player,float radius,bool shadowPass) const;
    void drawShots(const MapStream& map,Camera camera) const;
    void drawBlood(const MapStream& map,Point player,float radius) const;
    void zoomRadar(int steps);
    bool radarInput(bool cursor);
    void radar(const MapStream& map,Camera camera,Point player,Point facing,int minutes,bool lobby) const;
    void hud(const MapStream& map,Camera camera,Point player,bool fallen) const;
};
void testEncounter();
