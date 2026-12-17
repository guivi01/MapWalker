#pragma once
#include "character.h"
#include "streaming.h"
#include "zombies.h"
#include <memory>
#include <random>

class Encounter {
    enum class Supply { Bandage, Dressing, Pouch, FirstAid, Trauma, Bat, Machete, Count };
    struct Pack {
        const char* name;
        int healing;
        float height;
        std::optional<Point> position;
        Weapon weapon=Weapon::None;
    };
    std::array<Pack,int(Supply::Count)> packs{{
        {"Bandage roll",10,.14f}, {"Field dressing",20,.10f},
        {"Medic pouch",30,.24f}, {"First aid case",40,.32f}, {"Trauma bag",50,.46f},
        {"Baseball bat",0,.16f,{},Weapon::BaseballBat}, {"Machete",0,.16f,{},Weapon::Machete}
    }};
    int nearbyPack(const MapStream& map,Point player) const;
    static void drawPack(Supply type,Vector3 base);
    struct Enemy {
        Point p{};
        float yaw=0,clock=0,wander=0,memory=0,sight=0,windup=0,cooldown=0,stun=0,respawn=0;
        ZombieMotion attack=ZombieMotion::Count, previous=ZombieMotion::Count;
        float attackTime=0,attackBlend=0;
        ZombieMotion reaction=ZombieMotion::Count,source=ZombieMotion::Walk;
        float reactionTime=0,sourceTime=0;
        bool visible() const { return hp>0 || reaction!=ZombieMotion::Count; }
        bool crawling=false,aggressive=false,defeated=false;
        float lost=0;
        int hp=0;
    };
    struct Placement { Vector3 position; float tilt; };
    Placement placement(const MapStream& map,const Enemy& e) const;
    int preferred=-1;
    static constexpr int lastLevel=10, capacity=4+lastLevel;
    int level=1,levelKills=0;
    float preparation=0,clearTime=0;
    bool victory=false;
    std::array<bool,3> inventory{true,false,false};
    int waveSize() const { return 4+level; }
    int health(bool low) const { return (low?50:80)+(level-1)*(low?6:10); }
    int damage(bool low) const { return (low?10:15)+(level-1)*(low?1:2); }
    float pace() const { return 1+.05f*(level-1); }
    std::array<Enemy,capacity> enemies{};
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
    void bleed(Point origin,Point direction,float height,bool lethal);
    void advanceBlood(const MapStream& map,float dt);
    float random(float lo,float hi);
    bool spawn(Enemy& e,const MapStream& map,Point player);
    Enemy* target(const MapStream& map,Point player,Point facing,int posture,const WeaponAttack* weapon);
    void pursue(Walker& walker,Enemy& e,int index,const MapStream& map,Point player,float dt);
    friend void testEncounter();
public:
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
    int hover(const MapStream& map,Ray ray) const;
    Point position(int index) const { return enemies[index].p; }
    Strike fight(Walker& walker,const MapStream& map,Point player,int hovered=-1);
    void update(const MapStream& map,Point player,Walker& walker,float dt);
    void prepare();
    void draw(const MapStream& map,Point player,float radius) const;
    void drawBlood(const MapStream& map,Point player,float radius) const;
    void hud(const MapStream& map,Camera camera,Point player,bool fallen) const;
};
void testEncounter();
