#include "zombies.h"
#include <cmath>
#include <rlgl.h>
#include <raymath.h>
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>

namespace {
constexpr const char* names[]={"Shiver","Haze","Chime","Shroud","Murk","MunicipalPatrol","MetropolitanResponse","RuralGuard"};
constexpr const char* labels[]={"Shiver","Haze","Chime","Shroud","Murk","Municipal Patrol","Metropolitan Response","Rural Guard"};
static_assert(sizeof(names)/sizeof(*names)==zombieKindCount && sizeof(labels)/sizeof(*labels)==zombieKindCount);
constexpr const char* modes[]={"Walk","Run","Crawl","Swipe","Slam","Bite","Rake","Snap","Recoil","Stagger","Flinch","Fall","Buckle","Collapse","Idle","Rest"};
constexpr int modeCount=int(ZombieMotion::Count);
static_assert(sizeof(modes)/sizeof(*modes)==modeCount);
constexpr Color accent{184,232,148,255},white{233,239,235,255},dim{142,168,172,255};
constexpr int width=1440,height=810;
constexpr int fps=24,segment=48;
}

Zombie::~Zombie() {
    if(animations) UnloadModelAnimations(animations,count);
    if(model.meshes) UnloadModel(model);
}

void Zombie::load(ZombieKind kind,Shader shader) {
    if(model.meshes) throw std::logic_error("Zombie already loaded");
    std::string path=std::string(GetApplicationDirectory())+"zombies/"+names[int(kind)]+".glb";
    model=LoadModel(path.c_str());
    animations=LoadModelAnimations(path.c_str(),&count);
    if(model.meshCount!=1 || !model.meshes || !model.materials || !model.meshMaterial ||
       !model.meshes[0].vertices || !model.meshes[0].colors || !model.meshes[0].boneIndices ||
       !model.meshes[0].boneWeights || !model.skeleton.bones || model.skeleton.boneCount!=15 ||
       !animations || count!=modeCount)
        throw std::runtime_error("Invalid zombie "+path+" (valid="+std::to_string(IsModelValid(model))+
            ", bones="+std::to_string(model.skeleton.boneCount)+", clips="+std::to_string(count)+")");
    for(int i=0;i<modeCount;i++) {
        int j=0;
        while(j<count && std::strcmp(animations[j].name,modes[i])!=0) ++j;
        if(j==count || !IsModelAnimationValid(model,animations[j]) || animations[j].keyframeCount<2)
            throw std::runtime_error("Invalid "+std::string(modes[i])+" clip in "+path);
        clips[i]=j;
    }
    if(shader.id) {
        for(int i=0;i<model.materialCount;i++) model.materials[i].shader=shader;
    } else {
        auto& mesh=model.meshes[0];
        if(!mesh.animVertices || !mesh.animNormals)
            throw std::runtime_error("World rendering requires raylib CPU skinning");
        // The map shader takes sRGB colours, glTF stores linear vertex colours.
        for(int i=0;i<mesh.vertexCount*4;i++)
            mesh.colors[i]=static_cast<unsigned char>(255*powf(mesh.colors[i]/255.f,1.f/2.2f));
    }
}

void Zombie::pose(ZombieMotion mode,float seconds) {
    auto clip=animations[clips[int(mode)]];
    // Raylib samples glTF at 60 fps.
    float frame=fmodf(std::max(0.f,seconds)*60.f,float(clip.keyframeCount-1));
    UpdateModelAnimation(model,clip,frame);
}

float Zombie::cycleTime(ZombieMotion mode,float phase) const {
    return phase*(animations[clips[int(mode)]].keyframeCount-1)/60.f;
}

void Zombie::travel(float phase,float idleTime,float moving,float running,bool crawling) {
    auto walk=animations[clips[int(crawling?ZombieMotion::Crawl:ZombieMotion::Walk)]];
    auto run=animations[clips[int(ZombieMotion::Run)]];
    auto idle=animations[clips[int(crawling?ZombieMotion::Rest:ZombieMotion::Idle)]];
    auto ease=[](float u){return u*u*(3-2*u);};
    if(!crawling && moving>=1) {
        UpdateModelAnimationEx(model,walk,phase*(walk.keyframeCount-1),run,phase*(run.keyframeCount-1),ease(running));
    } else {
        auto gait=!crawling && running>.5f?run:walk;
        float rest=fmodf(idleTime*60.f,float(idle.keyframeCount-1));
        UpdateModelAnimationEx(model,idle,rest,gait,phase*(gait.keyframeCount-1),ease(moving));
    }
}

void Zombie::poseAttack(ZombieMotion travel,float clock,ZombieMotion attack,float seconds,float blend) {
    auto movement=animations[clips[int(travel)]];
    auto strike=animations[clips[int(attack)]];
    float frame=fmodf(clock*60.f,float(movement.keyframeCount-1));
    float attackFrame=std::clamp(seconds,0.f,1.f)*(strike.keyframeCount-1);
    UpdateModelAnimationEx(model,movement,frame,strike,attackFrame,blend*blend*(3-2*blend));
}

// Blend out of the interrupted action. Death clips clamp at their last
// frame instead of wrapping around to an upright pose.
void Zombie::react(ZombieMotion source,float clock,ZombieMotion reaction,float seconds) {
    auto from=animations[clips[int(source)]];
    auto to=animations[clips[int(reaction)]];
    float amount=std::min(1.f,seconds/.083f);
    if(reaction<ZombieMotion::Fall) amount=std::min(amount,std::max(0.f,(.5f-seconds)/.14f));
    // Raylib interpolates across the loop seam on its last sample. Hold
    // an earlier settled sample instead (the last two Blender poses match).
    float frame=std::min(seconds*60.f,float(to.keyframeCount-3));
    amount=amount*amount*(3-2*amount);
    float start=fmodf(clock*60.f,float(from.keyframeCount-1));
    UpdateModelAnimationEx(model,from,start,to,frame,amount);
}

RayCollision Zombie::pick(Ray ray,Vector3 position,float yaw,float tilt) const {
    Vector3 centre=position;
    centre.y+=.92f;
    if(!GetRayCollisionSphere(ray,centre,1.8f).hit) return {};
    // Undo the draw transform, then test the animated triangles in local space.
    auto inverse=MatrixMultiply(MatrixRotateY(-yaw),MatrixRotateX(-tilt*DEG2RAD));
    ray.position=Vector3Transform(Vector3Subtract(ray.position,position),inverse);
    ray.direction=Vector3Transform(ray.direction,inverse);
    auto mesh=model.meshes[0];
    mesh.vertices=mesh.animVertices;
    return GetRayCollisionMesh(ray,mesh,MatrixIdentity());
}

// Submit the same posed geometry to the active map, reflection and shadow passes.
void Zombie::drawWorld(Vector3 position,float yaw,float tilt,bool flash,Vector2 grade,bool shadowPass) const {
    auto& mesh=model.meshes[0];
    rlPushMatrix();
    rlTranslatef(position.x,position.y,position.z);
    float slope=hypotf(grade.x,grade.y);
    if(slope>.001f) rlRotatef(atanf(slope)*RAD2DEG,-grade.y/slope,0,grade.x/slope);
    rlRotatef(yaw*RAD2DEG,0,1,0);
    rlRotatef(tilt,1,0,0);
    rlBegin(RL_TRIANGLES);
    rlTexCoord2f(2,0);
    for(int n=0;n<mesh.triangleCount*3;n++) {
        int i=mesh.indices?mesh.indices[n]:n;
        auto v=mesh.animVertices+3*i;
        if(!shadowPass) {
            auto normal=mesh.animNormals+3*i;
            auto rgb=mesh.colors+4*i;
            if(flash) rlColor4ub(255,95,74,255);
            else rlColor4ub(rgb[0],rgb[1],rgb[2],255);
            rlNormal3f(normal[0],normal[1],normal[2]);
        }
        rlVertex3f(v[0],v[1],v[2]);
    }
    rlEnd();
    rlTexCoord2f(0,0);
    rlNormal3f(0,1,0);
    rlPopMatrix();
}

void Zombie::draw(Vector3 position,float degrees) const {
    DrawModelEx(model,position,{0,1,0},degrees,{1,1,1},WHITE);
}

namespace {
const char* vs=R"glsl(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
out vec3 color;
out vec3 n;
void main(){
    gl_Position=mvp*vec4(vertexPosition,1);
    color=vertexColor.rgb;
    n=mat3(matModel)*vertexNormal;
}
)glsl";
const char* fs=R"glsl(#version 330
in vec3 color;
in vec3 n;
out vec4 finalColor;
void main(){
    vec3 normal=normalize(n);
    float key=max(0.,dot(normal,normalize(vec3(-.6,.85,.58))));
    float rim=max(0.,dot(normal,normalize(vec3(.75,.4,-.55))));
    vec3 lit=pow(color,vec3(.4545))*(vec3(.51,.56,.62)+key*vec3(.68,.65,.58));
    finalColor=vec4(lit+vec3(.24,.36,.39)*rim*rim,1.);
}
)glsl";

void centered(const char* label,int x,int y,int size,Color ink) {
    DrawText(label,x-MeasureText(label,size)/2,y,size,ink);
}

void gallery(Shader shader,bool record,bool check,bool reactions,bool officers) {
    Zombie cast[zombieKindCount];
    for(int i=0;i<zombieKindCount;i++) cast[i].load(ZombieKind(i),shader);
    float seconds=0,angle=-37;
    constexpr int page=int(ZombieMotion::Recoil);
    int mode=reactions?page:0;
    bool paused=false;
    for(int frame=0;!WindowShouldClose();frame++) {
        if(record || check) {
            mode=check?frame:frame/segment+(reactions?page:0);
            if(mode==(reactions?int(ZombieMotion::Idle):modeCount)) break;
            seconds=check?(mode>=int(ZombieMotion::Fall)?1.2f:mode>=page?.16f:mode>=3?zombieContact:.24f)
                         :float(frame%segment)/fps;
            angle=check?-37:-25-32*sinf(seconds*PI/2);
        } else {
            if(IsKeyPressed(KEY_P)) officers=!officers;
            if(IsKeyPressed(KEY_TAB)) { mode=mode<page?page:0; seconds=0; }
            int first=mode<page?0:page;
            for(int i=first;i<std::min(modeCount,first+page);i++)
                if(IsKeyPressed(KEY_ONE+i-first)) { mode=i; seconds=0; }
            if(IsKeyPressed(KEY_SPACE)) paused=!paused;
            if(!paused) seconds+=GetFrameTime();
            angle+=80*GetFrameTime()*(IsKeyDown(KEY_E)-IsKeyDown(KEY_Q));
        }
        int firstKind=officers?int(ZombieKind::MunicipalPatrol):0;
        int cell=width/(zombieKindCount-firstKind);
        auto motion=ZombieMotion(mode);
        bool crawl=mode==2 || mode==6 || mode==7 || motion==ZombieMotion::Flinch || motion==ZombieMotion::Collapse || motion==ZombieMotion::Rest;
        bool falling=motion>=ZombieMotion::Fall && motion<ZombieMotion::Idle;
        if(falling && record) angle=-23-11*sinf(seconds*PI/2);
        float span=crawl?8.2f:falling?7.8f:mode>=3?5.95f:4.65f;
        if(officers) span=crawl || falling?4.8f:mode<3 || motion==ZombieMotion::Idle?3.5f:4.45f;
        float target=crawl?.32f:mode>=3 && motion!=ZombieMotion::Idle?1.05f:.86f;
        Camera camera={{0,target+2,10},{0,target,0},{0,1,0},span,CAMERA_ORTHOGRAPHIC};
        BeginDrawing();
        ClearBackground({15,24,31,255});
        DrawText("MAPWALKER    /    CREATURE STUDIES",40,32,19,accent);
        DrawText(officers?"Infected officers":"The infected",38,66,officers?41:48,white);
        int start=mode<page?0:page;
        for(int j=start;j<std::min(modeCount,start+page);j++) {
            int x=472+(j-start)*117;
            DrawRectangleRounded({float(x),53,109,48},.23f,8,j==mode?accent:Color{33,48,57,255});
            centered(TextFormat("%i   %s",j-start+1,modes[j]),x+54,69,17,j==mode?Color{19,35,29,255}:dim);
        }
        // Leave space in front of the rig for the extended arms.
        float offset=mode>=3 && mode<page?-.31f*sinf(angle*DEG2RAD):0;
        if(motion==ZombieMotion::Fall) offset=.69f*sinf(angle*DEG2RAD)*std::clamp((fmodf(seconds,2.f)-.09f)*1.9f,0.f,1.f);

        for(int i=firstKind;i<zombieKindCount;i++) {
            int x=cell/2+cell*(i-firstKind);
            DrawRectangleGradientV(x-cell/2+4,142,cell-8,510,{25,39,48,255},{47,67,76,255});
            DrawEllipse(x+int((falling?0:offset)*height/span),int(height/2+target*height/span),crawl?76:57,15,{14,24,31,190});
            int size=officers?29:MeasureText(labels[i],22)>cell-16?17:22;
            while(size>12 && MeasureText(labels[i],size)>cell-16) --size;
            centered(labels[i],x,680,size,white);
        }
        BeginMode3D(camera);
        for(int i=firstKind;i<zombieKindCount;i++) {
            if(mode>=page && motion<ZombieMotion::Idle) {
                float t=fmodf(seconds,falling?2.f:1.f);
                cast[i].react(motion,0,motion,t);
            } else cast[i].pose(motion,seconds);
            cast[i].draw({(i-(zombieKindCount-1+firstKind)*.5f)*cell*span/height+offset,0,0},angle);
        }
        EndMode3D();
        DrawLine(40,743,width-40,743,{52,73,79,255});
        DrawText(record||check?(officers?"MOTION LIBRARY     /     03 MODELS     /     48 CLIPS":"MOTION LIBRARY     /     08 MODELS     /     128 CLIPS"):
                 "P   Officers / all       Tab   Attacks / reactions       1 - 8   Motion       Q / E   Rotate       Space   Pause       Esc   Exit",40,768,18,dim);
        DrawText(paused?"PAUSED":modes[mode],1310,766,21,accent);
        if(record || check) {
            Image shot=LoadImageFromScreen();
            bool ok=ExportImage(shot,check?TextFormat("%s-%s.png",officers?"officer":"zombie",modes[mode]):TextFormat("cast%03i.png",frame));
            UnloadImage(shot);
            if(!ok) throw std::runtime_error("Unable to save animation preview");
        }
        EndDrawing();
    }
}
}

int zombieGallery(bool record,bool check,bool reactions,bool officers) {
    SetConfigFlags(FLAG_MSAA_4X_HINT|((record||check)?FLAG_WINDOW_HIDDEN:0));
    InitWindow(width,height,"MapWalker | The infected");
    if(!IsWindowReady()) return 1;
    if(!record && !check) SetTargetFPS(60);
    auto shader=LoadShaderFromMemory(vs,fs);
    try { gallery(shader,record,check,reactions,officers); }
    catch(...) { UnloadShader(shader); CloseWindow(); throw; }
    UnloadShader(shader);
    CloseWindow();
    return 0;
}
