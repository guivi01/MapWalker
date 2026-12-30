#pragma once
#include <raylib.h>
#include <vector>
#include "character_file.h"
#include "world.h"
#include "vehicle.h"

class MapStream;

enum class Survivor {
    Flux, Cinder, Vex, Quartz, Zephyr, Onyx, Ember, Sable,
    Drift, Summit, Helix, Glint, Slate, Prism, Flint, Volt, Count
};
const char* survivorName(Survivor id);

enum class Strike { LeftPunch, RightPunch, LeftKick, RightKick, LeftStomp, RightStomp, BatSwing, MacheteSlash, Fire };
enum class Weapon { None, BaseballBat, Machete, Pistol, Shotgun, BBGun, Launcher, Lewis, Minimi, Count };
inline constexpr const char* weaponNames[]={"Fists","Bat","Machete","Pistol","Shotgun","BB gun","Launcher","Lewis gun","M249"};
static_assert(std::size(weaponNames)==int(Weapon::Count));

struct WeaponAttack {
    Strike move;
    float duration, reach, lowReach;
    int damage;
};
struct Feed { int capacity; float seconds; };
// Shotgun time is per shell. All other times cover one complete reload.
inline constexpr Feed feeds[]={
    {0,0},{0,0},{0,0},{12,1.35f},{5,.68f},{20,1.55f},{1,2.1f},{24,2.65f},{50,3.25f}
};
static_assert(std::size(feeds)==int(Weapon::Count));
inline constexpr WeaponAttack batSwing{Strike::BatSwing,.88f,1.73f,1.37f,65};
inline constexpr WeaponAttack macheteSlash{Strike::MacheteSlash,.58f,1.54f,1.24f,45};
inline constexpr WeaponAttack guns[]={
    {Strike::Fire,.36f,30,30,45}, {Strike::Fire,.87f,12,12,100},
    {Strike::Fire,.16f,18,18,16}, {Strike::Fire,1.35f,27,27,135},
    {Strike::Fire,.15f,36,36,32}, {Strike::Fire,.10f,38,38,24}
};
static_assert(std::size(guns)==int(Weapon::Count)-int(Weapon::Pistol));

class Walker {
    static void testRig(Survivor id);
    Survivor identity=Survivor::Flux;
    CharacterFile custom;
    float impactAge=2, hitSide=1, hitFront=1;
    bool lowHit=false, fatal=false;
    Weapon equipped=Weapon::None;
    float reloadPhase=0;
    bool lowSwing=false;
    float minimiKick=0, minimiVelocity=0, minimiDip=0;
    Vector3 grip{}, gripRight{}, gripUp{}, gripForward{};
    void drawWeapon() const;
    Strike strike=Strike::LeftPunch;
    float elapsed=0, duration=0;
    bool contact=false;
    float stompReach=.32f, stompHeight=0;
    double guardRemaining=0;
    float guardBlend=0;
    float along=1,across=0;
    float yaw=0, phase=0, motion=0, run=0, time=0;
    struct Section { float angle=.035f,speed=0,sway=0,velocity=0; };
    Section tails[2][4];
    std::vector<Vector3> pose, normals;
public:
    Vehicle vehicle;
    Survivor survivor() const { return identity; }
    void select(Survivor id) { identity=id; custom.reset(); }
    void select(CharacterFile file) { identity=Survivor::Flux; custom=file; }
    CharacterFile characterFile() const { return custom; }
    const char* name() const { return custom?"Custom":survivorName(identity); }
    void restart() {
        Walker fresh;
        fresh.identity=identity;
        fresh.custom=custom;
        *this=std::move(fresh);
    }
    float stature() const;
    static constexpr float fallDuration=1.35f;
    void takeHit(Point attackerOffset,bool low,bool lethal);
    bool reacting() const { return fatal || impactAge<.53f; }
    bool fallen() const { return fatal && impactAge>=fallDuration; }
    void equip(Weapon item) { if(!attacking()) equipped=item; }
    Weapon weapon() const { return equipped; }
    void poseReload(float phase) { reloadPhase=phase; }
    bool automatic() const { return equipped==Weapon::Lewis || equipped==Weapon::Minimi; }
    bool ranged() const { return equipped>=Weapon::Pistol; }
    Vector3 muzzle() const;
    const WeaponAttack* weaponAttack() const {
        if(ranged()) return &guns[int(equipped)-int(Weapon::Pistol)];
        return equipped==Weapon::BaseballBat?&batSwing:equipped==Weapon::Machete?&macheteSlash:nullptr;
    }
    bool targetsCrawler() const {
        return lowSwing || strike==Strike::LeftStomp || strike==Strike::RightStomp;
    }
    static constexpr float walkSpeed=1.8f,runSpeed=5.6f;
    bool attacking() const { return elapsed<duration; }
    bool attack(Strike move);
    Strike fight(const MapStream& stream,Point player);
    Strike fightEnemy(Point direction,bool crawling);
    void aim(Point direction);
    Point facing() const;
    bool atContact() const { return contact; }
    Strike currentStrike() const { return strike; }
    void update(Vector3 base, float dx, float dz, float dt, float slopeX, float slopeZ, Point look={},bool firstPerson=false);
    void draw(bool shadowPass,bool studio=false,const Matrix* hands=nullptr) const;
    static void drawPickup(Weapon item,Vector3 base);
    friend void testWalker();
};

void testWalker();
