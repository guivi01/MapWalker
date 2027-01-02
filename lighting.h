#pragma once
#include "world.h"
#include "weather.h"
#include "footprints.h"
#include <raylib.h>
#include <memory>

class MapStream;
class ViewBounds;
class Daylight {
    struct LandBuffer {
        std::uint64_t revision=0;
        unsigned vao=0,vbo=0;
        Texture2D lights{};
        void release();
    };
    std::vector<LandBuffer> terrain;
    const LandBuffer& buffer(const World& world);
    int sectionLoc=-1,lightsLoc=-1,lightAreaLoc=-1;
    Texture2D regionalLights{};
    void bindLights(Texture2D texture,Vector3 area);
    friend void drawLand(const World&,bool,const ViewBounds&,float,Daylight*);
    RenderTexture2D shadow{},reflection{};
    Matrix reflectedMatrix{};
    bool reflecting=false,hasReflection=false;
    int originLoc=-1,cycleLoc=-1;
    Vector2 cycle{1,0};
    int waterLoc=-1,reflectedLoc=-1,timeLoc=-1,viewLoc=-1;
    Vector3 toEye{};
    Shader shader{};
    Shader skyShader{};
    Vector4 weather{};
    Vector2 flight{};
    int flightLoc=-1;
    std::shared_ptr<const FlightOverview> overview;
    Texture2D coverage{};
    int coverageLoc=-1,coverageAreaLoc=-1;
    Vector2 snowCover{};
    int snowLoc=-1;
    RenderTexture2D trackMask{};
    Texture2D sole{};
    Vector3 trackArea{};
    int trackLoc=-1,trackAreaLoc=-1;
    unsigned trackRevision=0;
    float lastStrength=0;
    Vector4 observer{};
    Vector3 haze{};
    Vector2 drift{};
    int weatherLoc=-1,observerLoc=-1,hazeLoc=-1,driftLoc=-1;
    Matrix lightMatrix{};
    Vector3 sun{};
    float texel=0;
    int matrixLoc=-1, sunLoc=-1, mapLoc=-1, texelLoc=-1;
public:
    Vector3 origin{};
    bool init();
    void close();
    void beginShadow(Point player,float zoom,float angle,float ground=0,float slope=1.24f);
    void setSky(SkyLight sky) { cycle={sky.daylight,sky.twilight}; }
    void setWeather(const Atmosphere& air,Camera3D camera,Vector2 displacement,Color horizon,const Snowpack& pack,float altitude=-1);
    void drawSky(Camera3D camera);
    void setOverview(std::shared_ptr<const FlightOverview> next);
    void retainLand(const MapStream& map);
    void updateTracks(const Footprints& prints,Point centre);
    void endShadow();
    bool beginReflection(Camera3D camera,float level=0);
    void endReflection();
    void beginScene(float seconds=float(GetTime()));
    void endScene();
};

Color skyHorizon(SkyLight sky,const Atmosphere& air);
void drawPrecipitation(Camera3D camera,const Atmosphere& air,Vector3 origin,Vector2 displacement,float seconds,float daylight);

void drawFlightTerrain(const MapStream& map,Point player);
class PhotoLayer;
enum class BuildingDetail { Hidden, Shell, Facade, Trim, Shadow };
// The silhouette depends on the whole building. Windows and narrow trim
// depend on the resolution of individual features, even on a skyscraper.
constexpr BuildingDetail buildingDetail(float pixelsPerMetre,float span) {
    if(pixelsPerMetre*span<1) return BuildingDetail::Hidden;
    if(pixelsPerMetre<4) return BuildingDetail::Shell;
    return pixelsPerMetre<10?BuildingDetail::Facade:BuildingDetail::Trim;
}
void drawBuilding(const Building& building,BuildingDetail detail,const PhotoLayer* photos=nullptr);

// Frustum bounds for the current render pass in section-local coordinates.
class ViewBounds {
    Matrix clip;
    float pixelScale;
public:
    ViewBounds(Point offset={},float height=0,int detailHeight=0);
    bool visible(Point centre,float y,float halfX,float halfY,float halfZ) const;
    float pixelsPerMetre(Point centre,float y,float halfX,float halfY,float halfZ) const;
};
void drawLand(const World& world,bool shadowPass,const ViewBounds& view,float flightHeight=0,Daylight* lighting=nullptr);
