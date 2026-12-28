#pragma once
#include <raylib.h>
#include <cstdlib>
#include <string>

// Shared controls for the in-game menus. Keep the pixel lettering on the game cover.
namespace menuui {
inline constexpr Color surface{17,32,43,255}, line{54,79,92,255}, muted{180,202,213,255},
                       white{241,247,247,255}, accent{125,235,189,255};
inline Font regular{},bold{};

inline void load() {
    std::string root;
#ifdef _WIN32
    if(auto dir=std::getenv("WINDIR")) root=std::string(dir)+"/Fonts/";
    const char* names[]={"segoeui.ttf","segoeuib.ttf"};
#else
    root="/usr/share/fonts/truetype/dejavu/";
    const char* names[]={"DejaVuSans.ttf","DejaVuSans-Bold.ttf"};
#endif
    int glyphs[191]; // Printable ASCII and Latin-1, excluding control characters.
    for(int i=0;i<191;i++) glyphs[i]=i<95?32+i:160+i-95;
    for(int i=0;i<2;i++) {
        auto path=root+names[i];
        auto& font=i?bold:regular;
        font=FileExists(path.c_str())?LoadFontEx(path.c_str(),44,glyphs,191):GetFontDefault();
        if(font.texture.id!=GetFontDefault().texture.id) SetTextureFilter(font.texture,TEXTURE_FILTER_BILINEAR);
    }
}
inline void unload() {
    for(auto font:{regular,bold}) if(font.texture.id!=GetFontDefault().texture.id) UnloadFont(font);
}
inline Font face(int size,bool strong) { return strong || size>=22?bold:regular; }
inline float height(int size) { return regular.texture.id==GetFontDefault().texture.id?float(size):size*1.24f; }
inline int width(const char* text,int size,bool strong=false) {
    return int(MeasureTextEx(face(size,strong),text,height(size),.35f).x+.5f);
}
inline void label(const char* text,int x,int y,int size,Color color,bool strong=false) {
    float h=height(size);
    DrawTextEx(face(size,strong),text,{float(x),y+(size-h)*.5f},h,.35f,color);
}
inline void panel(int x,int y,int w=620,int h=554) {
    DrawRectangle(0,0,GetScreenWidth(),GetScreenHeight(),{4,12,19,164});
    DrawRectangleRounded({float(x),float(y+6),float(w),float(h)},.055f,8,{3,10,17,100});
    DrawRectangleRounded({float(x),float(y),float(w),float(h)},.055f,8,line);
    DrawRectangleRounded({float(x+1),float(y+1),float(w-2),float(h-2)},.055f,8,surface);
    if(h==554) DrawRectangle(x+24,y+478,w-48,1,line);
}
inline void input(int x,int y,int w,const std::string& text,const char* hint,bool focused) {
    DrawRectangleRounded({float(x),float(y),float(w),42},.26f,6,focused?accent:line);
    DrawRectangleRounded({float(x+2),float(y+2),float(w-4),38},.23f,6,{10,23,32,255});
    int length=width(text.c_str(),18);
    int offset=length>w-28?length-w+28:0;
    BeginScissorMode(x+10,y,w-20,42);
    label(text.empty()?hint:text.c_str(),x+12-offset,y+11,18,text.empty()?muted:white);
    if(focused && int(GetTime()*2)%2==0)
        DrawRectangle(x+13+length-offset,y+10,2,22,accent);
    EndScissorMode();
}
enum class Style { Normal, Primary, Leave };
inline bool button(int x,int y,int w,const char* text,Style style=Style::Normal) {
    Rectangle box{float(x),float(y),float(w),40};
    bool hover=CheckCollisionPointRec(GetMousePosition(),box);
    bool primary=style==Style::Primary,leave=style==Style::Leave;
    Color bg=primary?(hover?Color{167,250,215,255}:accent):
             leave?(hover?Color{99,53,54,255}:Color{57,42,48,255}):
             hover?Color{52,83,98,255}:Color{34,55,69,255};
    Color fg=primary?surface:leave?Color{255,186,170,255}:white;
    DrawRectangleRounded(box,.32f,6,hover?fg:primary?accent:leave?Color{114,70,70,255}:line);
    DrawRectangleRounded({box.x+1,box.y+1,box.width-2,38},.30f,6,bg);
    int size=17;
    while(size>12 && width(text,size,true)>w-16) --size;
    label(text,x+(w-width(text,size,true))/2,y+(40-size)/2,size,fg,true);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}
}
