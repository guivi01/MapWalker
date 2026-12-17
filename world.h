#pragma once
#include <string>
#include <atomic>
#include <vector>
#include <array>
#include <cstdint>

struct Point {
    float x=0,z=0;
    Point operator+(Point b) const { return {x+b.x,z+b.z}; }
    Point operator-(Point b) const { return {x-b.x,z-b.z}; }
    Point operator*(float k) const { return {x*k,z*k}; }
};
using Path = std::vector<Point>;
struct Area {
    Path ring;
    float height=0;
    std::vector<std::array<Point,3>> triangles;
    Point lo,hi;
    bool contains(Point p) const;
    bool intersects(Point start,Point end) const;
};
struct Vertex { Point p; float y; };
// Values 0 and 1 are reserved for ordinary raylib texture coordinates.
enum class Finish { Plain=2, Stone, Brick, Plaster, Timber, Slate, Tile, Metal, Glass, Concrete,
                    Grass, Paving, Asphalt, Gravel, Water, Leaves, Soil };
struct Face { Vertex a,b,c; std::uint32_t rgb; Finish finish=Finish::Plain; };
struct Building : Area {
    std::int64_t id=0;
    bool part=false, mappedHeight=false, mappedShape=false;
    float base=0, rise=0, ground=0;
    int floors=0;
    std::string kind, shape;
    std::uint32_t wall=0,roof=0;
    Finish facade=Finish::Plaster, covering=Finish::Slate;
    std::vector<Path> holes;
    Path entrances;
    std::vector<Face> shell, details, trim;
};
struct Road { Path path; float width; Finish surface=Finish::Plain; };
struct Tree {
    Point p;
    float height;
    unsigned seed;
    bool conifer=false;
    float radius() const { return height*.034f; }
};
constexpr float limit=250;
struct Terrain {
    static constexpr int cells=50;
    static constexpr float step=2*limit/cells;
    std::array<float,(cells+1)*(cells+1)> grid{};
    bool available=false;
    float seaLevelOffset=0;
    float at(Point p) const;
    float& node(int x,int z) { return grid[z*(cells+1)+x]; }
    void drape(const Face& face,std::vector<Face>& output) const;
};
struct Border {
    int dx,dz;
    std::array<float,Terrain::cells+1> metres{};
};
// Store bank geometry once so rendering and combat use the same stones.
struct BankPatch {
    Point p,out;
    float level,cluster;
    Point stone() const { return p+out*.13f; }
    float radius() const { return cluster>.7f?.13f+.12f*cluster:0.f; }
    float centreY() const { return level-.07f; }
};
struct World {
    double latitude=0, longitude=0, scale=1;
    bool geographic=false;
    std::vector<Building> blocks;
    std::vector<Area> parks, water;
    std::vector<Road> roads;
    std::vector<Tree> trees;
    std::vector<BankPatch> banks;
    Terrain terrain;
    std::vector<Face> land;
    std::size_t baseCount=0;
    Point spawn;
    std::string source;
    bool walkable(Point p) const;
    bool openGround(Point p) const;
    bool unobstructed(Point p) const;
    void place();
};
void loadTerrain(World& world,double lat,double lon,const std::vector<Border>& borders);
World loadSection(double lat,double lon,double scale,const std::vector<Border>& borders,
                  const std::atomic<bool>& cancel);
extern thread_local const std::atomic<bool>* streamCancel;
void buildLand(World& world);
void testTerrain();
World demo();
World loadWorld(double lat,double lon);
struct Place {
    std::string name, detail;
    double lat, lon;
};
std::vector<Place> searchPlaces(const std::string& query);
void testWorld();
bool startNetwork();
void stopNetwork();
