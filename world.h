#pragma once
#include <string>
#include <optional>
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
    bool marine=false;
    bool contains(Point p) const;
    bool intersects(Point start,Point end) const;
};
struct Vertex { Point p; float y; };
// Values 0 and 1 are reserved for ordinary raylib texture coordinates.
enum class Finish { Plain=2, Stone, Brick, Plaster, Timber, Slate, Tile, Metal, Glass, Concrete,
                    Grass, Paving, Asphalt, Gravel, Water, Leaves, Soil, Siding, Ceramic, Membrane, Railing, Sea, Regional,
                    DistantWall, Lamp };
struct Face { Vertex a,b,c; std::uint32_t rgb; Finish finish=Finish::Plain; };
// Face ranges for one exterior wall. A photograph replaces its generated
// windows and trim without disturbing the adjoining walls or roof geometry.
struct Facade {
    Point a,b;
    std::uint64_t key;
    std::size_t shell,details,trim,shellEnd,detailsEnd,trimEnd;
};
struct Building : Area {
    bool blocksWalking() const { return base<2.4f; }
    std::int64_t id=0;
    bool mappedWall=false, allowPhotoStyle=false;
    bool part=false, mappedHeight=false, mappedShape=false;
    float base=0, rise=0, ground=0, foundation=0;
    int floors=0;
    std::string kind, shape;
    std::uint32_t wall=0,roof=0;
    Finish facade=Finish::Plaster, covering=Finish::Slate;
    std::vector<Path> holes;
    Path entrances;
    std::vector<Face> shell, details, trim;
    std::vector<Facade> facades;
};
struct Road { Path path; float width; Finish surface=Finish::Plain; bool runway=false,taxiway=false,raceable=true,lit=false; };
enum class CrownType { Default, Round, Palm, Column, Pine, FanPalm };
struct Tree {
    Point p;
    float height;
    unsigned seed;
    bool conifer=false;
    CrownType form=CrownType::Default;
    bool mappedType=false, mappedHeight=false;
    float radius() const { return height*(form==CrownType::FanPalm?.023f:.034f); }
};
constexpr float limit=250;
constexpr bool nearTenerifeSurvey(double lat,double lon) {
    return lat>28.39 && lat<28.60 && lon>-16.43 && lon< -16.11;
}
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
// Coarse regional elevations in absolute metres, separate from collision.
// Four cells per detailed section keep both grids aligned after rebasing.
struct FlightTerrain {
    static constexpr int cells=640;
    static constexpr float step=125, radius=cells*step/2;
    Point centre;
    std::vector<float> metres=std::vector<float>((cells+1)*(cells+1));
    float& node(int x,int z) { return metres[z*(cells+1)+x]; }
};
FlightTerrain loadFlightTerrain(double lat,double lon,double scale,Point centre,
                                const std::atomic<bool>& cancel);

// Visual coverage only. One texel encodes built-up land, woodland, roads and
// inland water. Never use these estimates for navigation or surface heights.
struct FlightOverview {
    static constexpr int side=2048;
    static constexpr float step=8, radius=side*step/2;
    Point centre;
    using Pixel=std::array<unsigned char,4>;
    std::vector<Pixel> pixels=std::vector<Pixel>(side*side);
    std::vector<unsigned char> lights;
};
FlightOverview loadFlightOverview(double lat,double lon,double scale,Point centre,
                                  const std::atomic<bool>& cancel);
FlightOverview previewFlightOverview();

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
// Contiguous ranges keep the original layer order at road crossings.
struct LandBatch {
    std::size_t first,end;
    Vertex centre,extent;
};
struct PhotoPatch {
    std::uint64_t key;
    int width,height;
    std::vector<unsigned char> pixels;
};
struct World {
    std::vector<PhotoPatch> photos;
    std::vector<std::string> photoCredits;
    std::string sampleStatus,visionStatus;
    int styledBuildings=0,styledTrees=0;
    std::uint32_t foliage=0,masonry=0;
    double latitude=0, longitude=0, scale=1;
    bool geographic=false;
    std::vector<Building> blocks;
    std::vector<Area> parks, water;
    std::vector<Road> roads;
    Path lamps;
    static constexpr int lightSide=512;
    std::vector<unsigned char> lights;
    Path aerodromes;
    std::vector<Tree> trees;
    std::vector<BankPatch> banks;
    Terrain terrain;
    std::vector<Face> land;
    std::vector<LandBatch> landBatches;
    std::uint64_t landRevision=0;
    Vertex renderCentre{},renderExtent{};
    std::size_t baseCount=0;
    Point spawn;
    int surveyedBuildings=0;
    bool santaCruzView=false;
    bool cathedralView=false,concepcionView=false;
    std::optional<Point> plazaOrigin;
    std::optional<Point> concepcionOrigin;
    std::string source;
    bool walkable(Point p) const;
    bool openGround(Point p) const;
    bool unobstructed(Point p) const;
    void place();
};
void anchorBuilding(Building& b);
void loadTerrain(World& world,double lat,double lon,const std::vector<Border>& borders);
World loadSection(double lat,double lon,double scale,const std::vector<Border>& borders,
                  const std::atomic<bool>& cancel);
extern thread_local const std::atomic<bool>* streamCancel;
bool cacheMapResponse(const std::string& file,const std::string& body);
void buildLand(World& world);
void buildStreetLighting(World& world);
void testTerrain();
World demo();
enum class MapStage { Start, Cache, Download, Retry, Streets, Scenery, Geometry };
World loadWorld(double lat,double lon,std::atomic<MapStage>* stage=nullptr);
struct Place {
    std::string name, detail;
    double lat, lon;
};
std::vector<Place> searchPlaces(const std::string& query);
void testWorld();
bool startNetwork();
void stopNetwork();
