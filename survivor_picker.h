#pragma once
#include "character.h"
#include "creator_kit.h"
#include "menu_ui.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

// A separate walker keeps selection previews independent of the paused run.
class SurvivorPicker {
    static constexpr int count=int(Survivor::Count);
    std::array<RenderTexture2D,count> portraits{};
    RenderTexture2D stage{};
    Walker model;
    CharacterFile imported;
    std::string error;
    std::string notice;
    void previewFile(const char* path) {
        imported=loadCharacter(path);
        custom=true;
        error.clear();
        creatorOpen=false;
    }
    void creatorMenu() {
        int x=GetScreenWidth()/2-322,y=GetScreenHeight()/2-226;
        BeginDrawing();
        ClearBackground(backdrop);
        menuui::panel(x-24,y,692,452);
        menuui::label("Create your own character",x,y+25,26,text,true);
        bool back=menuui::button(x+510,y+18,134,"Back   [Esc]") || IsKeyPressed(KEY_ESCAPE);
        menuui::label("Start with Flux in Blender",x,y+85,20,accent,true);
        menuui::label("Save a new folder with the model, exporter, creation guide and AGENT.md.",x,y+118,16,muted);
        bool save=menuui::button(x,y+153,307,"Save Creator Kit",menuui::Style::Primary);
        bool guide=menuui::button(x+321,y+153,323,"Open Creation Guide");
        bool copy=menuui::button(x,y+208,215,"Copy AGENT.md");
        menuui::label("Copy instructions to paste into an AI assistant.",x+231,y+220,16,muted);
        DrawRectangle(x,y+271,644,1,menuui::line);
        menuui::label("Already have a character?",x,y+298,20,text,true);
        menuui::label("Preview an .mwc file before selecting it.",x,y+331,16,muted);
        bool load=menuui::button(x+413,y+301,231,"Import Character");
        menuui::label("Your selected model is shared with players in your room.",x,y+364,16,muted);
        menuui::label(error.empty()?notice.c_str():error.c_str(),x,y+407,16,error.empty()?accent:Color{255,155,128,255});
        EndDrawing();
        if(back) { creatorOpen=false; error.clear(); return; }
        if(!save && !guide && !copy && !load) return;
        error.clear();
        notice.clear();
        try {
            if(guide) {
                if(!creator::showGuide()) error="Cannot open CharacterKit.txt. Save the kit to read the guide.";
            } else if(copy) {
                auto instructions=creator::instructions();
                SetClipboardText(instructions.c_str());
                notice="AGENT.md copied to the clipboard.";
            } else {
                auto path=creator::choose(GetWindowHandle(),save);
                if(path.empty()) return;
                if(load) previewFile(path.u8string().c_str());
                else notice="Saved "+creator::saveKit(path).filename().u8string()+" in the selected folder.";
            }
        } catch(const std::filesystem::filesystem_error&) {
            error="Cannot access that location. Check permissions or choose another folder.";
        } catch(const std::exception& e) { error=e.what(); }
    }
    bool custom=false;
    int choice=0;
    float angle=.32f;
    bool walking=false;
    static constexpr Color backdrop{19,34,44,255},tile{43,65,76,255},text{248,244,225,255},
                           accent{133,236,186,255},muted{166,194,201,255};

    void capture(RenderTexture2D target,bool portrait) {
        BeginTextureMode(target);
        ClearBackground(BLANK);
        float y=portrait?1.73f*model.stature():1.04f;
        Camera3D camera{{0,y+.3f,6},{0,y,0},{0,1,0},portrait?.56f:2.36f,CAMERA_ORTHOGRAPHIC};
        BeginMode3D(camera);
        model.draw(false,true);
        EndMode3D();
        EndTextureMode();
    }
    static void show(RenderTexture2D target,Rectangle dest) {
        auto t=target.texture;
        DrawTexturePro(t,{0,0,float(t.width),-float(t.height)},dest,{},0,WHITE);
    }
    static void centered(const char* label,int x,int y,int size,Color color) {
        menuui::label(label,x-menuui::width(label,size,true)/2,y,size,color,true);
    }
public:
    bool active=false;
    bool creatorOpen=false;
    void open(Survivor current,CharacterFile selected={}) {
        active=true;
        creatorOpen=false;
        notice.clear();
        error.clear();
        custom=bool(selected);
        if(selected) imported=selected;
        choice=int(current);
        model=Walker{};
        angle=.32f;
        walking=false;
    }
    void prepare() {
        if(!stage.id) {
            stage=LoadRenderTexture(480,720);
            SetTextureFilter(stage.texture,TEXTURE_FILTER_BILINEAR);
            for(int i=0;i<count;i++) {
                portraits[i]=LoadRenderTexture(216,192);
                SetTextureFilter(portraits[i].texture,TEXTURE_FILTER_BILINEAR);
                model.select(Survivor(i));
                model.update({},0,0,0,0,0,{.18f,1});
                capture(portraits[i],true);
            }
        }
    }
    void lineup() {
        BeginDrawing();
        ClearBackground(backdrop);
        for(int i=0;i<count;i++) {
            int x=80+160*(i%8),y=400*(i/8);
            Walker figure;
            figure.select(Survivor(i));
            figure.update({},0,0,0,0,0,{.32f,1});
            DrawEllipse(x,y+336,50,10,{10,23,32,255});
            float offset=(640-x)*5.6f/800;
            float mid=1.04f+(y+180-400)*5.6f/800;
            Camera3D camera{{offset,mid,6},{offset,mid,0},{0,1,0},5.6f,CAMERA_ORTHOGRAPHIC};
            BeginMode3D(camera);
            figure.draw(false,true);
            EndMode3D();
            centered(survivorName(Survivor(i)),x,y+354,20,text);
        }
        EndDrawing();
    }
    void unload() {
        if(!stage.id) return;
        for(auto p:portraits) UnloadRenderTexture(p);
        UnloadRenderTexture(stage);
    }
    bool frame(Walker& player) {
        if(IsFileDropped()) {
            auto files=LoadDroppedFiles();
            try {
                if(files.count!=1) throw std::runtime_error("Drop one .mwc file at a time");
                previewFile(files.paths[0]);
            } catch(const std::exception& e) { error=e.what(); }
            UnloadDroppedFiles(files);
        }
        if(creatorOpen) { creatorMenu(); return false; }
        prepare();
        int w=GetScreenWidth(),h=GetScreenHeight();
        int cell=std::min({(h-138)/4,(w-72)/6,184});
        int x=(w-cell*6)/2,y=(h-cell*4)/2+10;
        int cx=x+cell*5;
        auto rect=[&](int i) {
            return Rectangle{float(x+i%4*cell),float(y+i/4*cell),float(cell-8),float(cell-8)};
        };
        int hover=-1;
        for(int i=0;i<count;i++) if(CheckCollisionPointRec(GetMousePosition(),rect(i))) hover=i;
        bool click=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        if(click && hover>=0) { choice=hover; custom=false; }
        int step=IsKeyPressed(KEY_RIGHT)-IsKeyPressed(KEY_LEFT)+4*(IsKeyPressed(KEY_DOWN)-IsKeyPressed(KEY_UP));
        if(step) custom=false;
        choice=(choice+step+count)%count;
        if(imported && IsKeyPressed(KEY_TAB)) custom=!custom;
        if(IsKeyPressed(KEY_SPACE)) walking=!walking;
        float dt=std::min(.05f,GetFrameTime());
        angle+=dt*2.3f*(IsKeyDown(KEY_E)-IsKeyDown(KEY_Q));
        Point face{sinf(angle),cosf(angle)};
        float stride=walking?(IsKeyDown(KEY_LEFT_SHIFT)?Walker::runSpeed:Walker::walkSpeed)*dt:0;
        if(custom) model.select(imported);
        else model.select(Survivor(choice));
        model.update({},face.x*stride,face.z*stride,dt,0,0,face);
        capture(stage,false);
        BeginDrawing();
        ClearBackground(backdrop);
        menuui::label("Choose a character",x,y-49,cell<135?21:26,text,true);
        if(menuui::button(x+cell*2,y-55,cell*2-8,"Creator Kit  /  Import")) {
            error.clear();
            notice.clear();
            creatorOpen=true;
        }
        int size=cell<135?16:19;
        for(int i=0;i<count;i++) {
            auto r=rect(i);
            bool selected=!custom && i==choice;
            DrawRectangleRounded(r,.11f,6,selected?accent:i==hover?Color{65,93,104,255}:tile);
            int middle=int(r.x+r.width/2);
            float ph=r.height-size-13,pw=ph*1.125f;
            show(portraits[i],{middle-pw/2,r.y+4,pw,ph});
            centered(survivorName(Survivor(i)),middle,int(r.y+r.height-size-5),size,selected?backdrop:text);
        }
        centered(model.name(),cx,y-53,27,accent);
        float sh=cell*3.3f;
        DrawEllipse(cx,int(y+sh*.94f),cell*.63f,cell*.098f,{10,23,32,255});
        show(stage,{cx-sh/3,y+0.f,sh*2/3,sh});
        Rectangle walkToggle{float(cx-cell+10),y+cell*3.28f,float(cell*2-20),26};
        bool hoverWalk=CheckCollisionPointRec(GetMousePosition(),walkToggle);
        if(hoverWalk && click) walking=!walking;
        centered(walking?"Space stop / Shift run":"Walk    [Space]",cx,int(walkToggle.y+4),16,hoverWalk?accent:muted);
        bool apply=menuui::button(cx-cell+10,y+cell*4-49,2*cell-20,"Select    [Enter]",menuui::Style::Primary);
        bool back=menuui::button(cx-cell+10,y+cell*4+4,2*cell-20,"Back    [Esc]");
        if(error.empty() && imported) {
            if(menuui::button(x,y+cell*4+4,140,custom?"Roster   [Tab]":"Custom   [Tab]")) custom=!custom;
            menuui::label("Q / E to rotate     Drop .mwc to import",x+152,y+cell*4+6,15,muted);
            if(custom) menuui::label("Shared with your room when selected.",x+152,y+cell*4+27,15,accent);
        } else if(error.empty()) menuui::label("Arrows to browse     Q / E to rotate     Drop .mwc to import",x,y+cell*4+9,16,muted);
        else menuui::label(error.c_str(),x,y+cell*4+9,16,{255,155,128,255});
        bool confirmed=apply || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
        if(confirmed) {
            if(custom) player.select(imported);
            else player.select(model.survivor());
            active=false;
        } else if(back || IsKeyPressed(KEY_ESCAPE)) active=false;
        EndDrawing();
        return confirmed;
    }
};
