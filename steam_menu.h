#pragma once
#include "menu_ui.h"
#include "steam_library.h"
#include <algorithm>
#include <fstream>
#include <future>
#include <map>
#include <set>

namespace steam {
struct History {
    std::set<uint32_t> favourites;
    std::vector<uint32_t> recent;
    std::filesystem::path path;
    explicit History(std::filesystem::path file):path(std::move(file)) {
        std::ifstream in(path);
        char group;
        uint32_t id;
        while(in>>group>>id) {
            if(group=='F') favourites.insert(id);
            if(group=='R' && recent.size()<24) recent.push_back(id);
        }
    }
    void remember(uint32_t id) {
        recent.erase(std::remove(recent.begin(),recent.end(),id),recent.end());
        recent.insert(recent.begin(),id);
        if(recent.size()>24) recent.pop_back();
    }
    bool save() const {
        std::ofstream out(path);
        for(auto id:favourites) out<<"F "<<id<<'\n';
        for(auto id:recent) out<<"R "<<id<<'\n';
        out.close();
        return bool(out);
    }
};

// A successful protocol dispatch is not proof the player started the game.
// Restore automatically only after Steam reported a running -> stopped transition.
struct Session {
    uint32_t app=0;
    bool seenRunning=false,armed=false;
    double checkAt=0;
    bool active() const { return app!=0; }
    bool ended(double now) {
        if(now<checkAt) return false;
        checkAt=now+1;
        if(running(app)) seenRunning=true;
        else if(seenRunning) return true;
        return false;
    }
    bool transmit(bool held,bool connected,bool muted) {
        if(!held) armed=true;
        if(!connected || muted) armed=false;
        return armed && held;
    }
};

struct Browser {
    bool visible=false;
    std::string query,status;
    Session session;
    History history;
    Catalog catalog;
    std::future<Catalog> loading;
    enum Filter { Installed,Favourites,Recent } filter=Installed;
    int page=0,detail=-1;
    bool scanned=false;
    std::map<uint32_t,Texture2D> textures;
    explicit Browser(const std::filesystem::path& file):history(file) {}
    void clearArt() {
        for(auto& item:textures) if(item.second.id) UnloadTexture(item.second);
        textures.clear();
    }
    void refresh() {
        if(loading.valid()) return;
        clearArt();
        detail=-1;
        page=0;
        status.clear();
        loading=std::async(std::launch::async,[]{return scan();});
        scanned=true;
    }
    void open() {
        visible=true;
        if(!scanned) refresh();
    }
    void back() {
        status.clear();
        if(detail>=0) detail=-1;
        else visible=false;
    }
    void drawCover(const Game& game,int x,int y,int w,int h) {
        // Cache a few pages, never the entire library.
        if(textures.size()>=24 && !textures.count(game.id)) clearArt();
        auto [it,added]=textures.try_emplace(game.id);
        auto& texture=it->second;
        if(added) {
            auto image=artwork(game.cover);
            if(!image.rgb.empty()) {
                texture=LoadTextureFromImage({image.rgb.data(),image.width,image.height,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8});
                SetTextureFilter(texture,TEXTURE_FILTER_BILINEAR);
            }
        }
        if(texture.id) {
            DrawTexturePro(texture,{0,0,float(texture.width),float(texture.height)},
                           {float(x),float(y),float(w),float(h)},{},0,WHITE);
        } else {
            DrawRectangleGradientH(x,y,w,h,{24,93,124,255},{23,45,78,255});
            menuui::label("STEAM",x+15,y+h/2-11,22,menuui::white);
        }
    }
    std::vector<int> matches() const {
        std::vector<int> result;
        auto needle=folded(query);
        auto rank=[&](int i){return std::find(history.recent.begin(),history.recent.end(),catalog.games[i].id);};
        for(int i=0;i<int(catalog.games.size());++i) {
            const auto& game=catalog.games[i];
            if(filter==Favourites && !history.favourites.count(game.id)) continue;
            if(filter==Recent && rank(i)==history.recent.end()) continue;
            if(!needle.empty() && folded(game.name).find(needle)==std::string::npos) continue;
            result.push_back(i);
        }
        if(filter==Recent) std::sort(result.begin(),result.end(),[&](int a,int b){return rank(a)<rank(b);});
        return result;
    }
    void draw(const char* voice,bool invite,bool& create,bool& endParty,bool hosting,bool preview=false) {
        using namespace menuui;
        int x=(GetScreenWidth()-714)/2,y=(GetScreenHeight()-554)/2;
        panel(x-23,y,760);
        label("Steam games",x,y+19,28,white);
        if(button(x+574,y+14,140,detail<0?"Back    [Esc]":"All games")) { back(); return; }
        if(loading.valid() && loading.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            try { catalog=loading.get(); }
            catch(const std::exception&) { catalog={{},"Could not read the Steam library. Try refreshing."}; }
        }
        if(detail<0) {
            if(button(x+446,y+14,118,"Refresh")) refresh();
            input(x,y+69,298,query,"Search installed games",true);
            if(button(x+305,y+70,66,"Clear")) { query.clear(); page=0; }
            const char* names[]={"Installed","Favourites","Recent"};
            for(int i=0;i<3;i++)
                if(button(x+381+113*i,y+70,107,names[i],filter==i?Style::Primary:Style::Normal)) {
                    page=0;
                    filter=Filter(i);
                }
            auto list=matches();
            int pages=std::max(1,(int(list.size())+5)/6);
            int step=int(IsKeyPressed(KEY_PAGE_DOWN))-int(IsKeyPressed(KEY_PAGE_UP));
            float wheel=GetMouseWheelMove();
            if(wheel) step=wheel<0?1:-1;
            page=std::clamp(page+step,0,pages-1);
            if(loading.valid() || list.empty()) {
                label(loading.valid()?"Looking for installed games...":!catalog.error.empty()?catalog.error.c_str():
                      !query.empty()?"No matches. Try another title.":filter==Recent?"Games launched here will appear in Recent.":
                      "Choose a game and add it to Favourites.",x,y+242,19,muted);
            } else for(int slot=0;slot<6 && page*6+slot<int(list.size());slot++) {
                int index=list[page*6+slot];
                const auto& game=catalog.games[index];
                int left=x+(slot%3)*242,top=y+127+(slot/3)*145;
                Rectangle card{float(left),float(top),230,134};
                bool over=CheckCollisionPointRec(GetMousePosition(),card);
                DrawRectangleRounded(card,.09f,6,over?accent:line);
                drawCover(game,left+2,top+2,226,98);
                int size=16;
                while(size>12 && width(game.name.c_str(),size,true)>212) --size;
                BeginScissorMode(left+7,top+101,216,32);
                label(game.name.c_str(),left+8,top+116-size/2,size,over?surface:white,true);
                EndScissorMode();
                if(over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { detail=index; status.clear(); }
            }
            label(TextFormat("%d games    /    Page %d of %d",int(list.size()),page+1,pages),x,y+433,16,muted);
            if(page>0 && button(x+472,y+421,116,"Previous")) --page;
            if(page+1<pages && button(x+598,y+421,116,"Next")) ++page;
        } else {
            const auto& game=catalog.games[detail];
            drawCover(game,x,y+75,372,174);
            label("INSTALLED ON THIS PC",x+394,y+82,16,accent,true);
            int size=24;
            while(size>14 && width(game.name.c_str(),size,true)>314) --size;
            BeginScissorMode(x+394,y+110,320,40);
            label(game.name.c_str(),x+394,y+112,size,white,true);
            EndScissorMode();
            if(button(x+394,y+159,320,"Play on Steam",Style::Primary) && !preview) {
                if(!launch(game.id)) status="Steam could not open. Start Steam, then try again.";
                else {
                    history.remember(game.id);
                    status=history.save()?"Launch requested. Steam handles updates and sign-in.":"Could not save launch history.";
                    session={game.id};
                    SetWindowState(FLAG_WINDOW_ALWAYS_RUN);
                    MinimizeWindow();
                }
            }
            if(button(x+394,y+209,320,history.favourites.count(game.id)?"Remove from favourites":"Add to favourites") && !preview) {
                if(!history.favourites.erase(game.id)) history.favourites.insert(game.id);
                if(!history.save()) status="Could not save favourites.";
            }
            label("While you play",x,y+282,22,white);
            label("MapWalker minimises. Return from the taskbar at any time.",x,y+320,18,muted);
            label("Each player launches their own copy and joins the match inside Steam.",x,y+352,18,muted);
            label("Your library stays on this PC. Steam checks access to the game.",x,y+384,17,muted);
            label(status.c_str(),x,y+431,16,accent);
        }
        label(voice,x,y+501,16,accent,true);
        if(invite && button(x+490,y+490,224,"Invite lobby to voice")) create=true;
        if(hosting && button(x+490,y+490,224,"End voice party",Style::Leave)) endParty=true;
    }
};
}
