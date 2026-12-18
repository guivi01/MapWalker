#pragma once
#include <raylib.h>
#include <array>

// Online snapshots use these numeric slots. Keep their order when changing models.
enum class ZombieKind { Shiver, Haze, Chime, Shroud, Murk, MunicipalPatrol, MetropolitanResponse, RuralGuard, Count };
constexpr int zombieKindCount=int(ZombieKind::Count);
enum class ZombieMotion { Walk, Run, Crawl, Swipe, Slam, Bite, Rake, Snap, Recoil, Stagger, Flinch, Fall, Buckle, Collapse, Idle, Rest, Count };
constexpr float zombieContact=14.f/30.f; // Blender attack frame 14

// Owns one independently posed model. Construct and destroy with a graphics context.
class Zombie {
    Model model{};
    ModelAnimation* animations=nullptr;
    int count=0;
    std::array<int,int(ZombieMotion::Count)> clips{};
public:
    Zombie()=default;
    Zombie(const Zombie&)=delete;
    Zombie& operator=(const Zombie&)=delete;
    ~Zombie();
    void load(ZombieKind kind,Shader shader);
    void pose(ZombieMotion motion,float seconds);
    float cycleTime(ZombieMotion mode,float phase) const;
    void travel(float phase,float idleTime,float moving,float running,bool crawling);
    void poseAttack(ZombieMotion travel,float clock,ZombieMotion attack,float seconds,float blend);
    void react(ZombieMotion source,float clock,ZombieMotion reaction,float seconds);
    RayCollision pick(Ray ray,Vector3 position,float yaw,float tilt) const;
    void drawWorld(Vector3 position,float yaw,float tilt,bool flash,Vector2 grade,bool shadowPass) const;
    void draw(Vector3 position,float degrees) const;
};
int zombieGallery(bool record,bool check,bool reactions=false,bool officers=false);
