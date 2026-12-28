#include "steam_library.h"
#include <algorithm>
#include <charconv>
#include <fstream>
#include <iomanip>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <turbojpeg.h>
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#endif

namespace steam {
using namespace std;
namespace fs=std::filesystem;
string folded(string text) {
    for(char& c:text) if(c>='A' && c<='Z') c+='a'-'A';
    return text;
}

namespace {
fs::path installation() {
#ifdef _WIN32
    wchar_t dir[4096]{};
    DWORD size=sizeof(dir);
    if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Valve\\Steam",L"SteamPath",
                    RRF_RT_REG_SZ,nullptr,dir,&size)==ERROR_SUCCESS) return dir;
    size=sizeof(dir);
    if(RegGetValueW(HKEY_LOCAL_MACHINE,L"Software\\Valve\\Steam",L"InstallPath",
                    RRF_RT_REG_SZ|RRF_SUBKEY_WOW6432KEY,nullptr,dir,&size)==ERROR_SUCCESS) return dir;
    if(auto base=_wgetenv(L"ProgramFiles(x86)")) return fs::path(base)/"Steam";
#endif
    return {};
}
string readFile(const fs::path& path) {
    ifstream in(path,ios::binary|ios::ate);
    auto size=in.tellg();
    if(size<=0 || size>4*1024*1024) return {};
    string bytes(static_cast<size_t>(size),'\0');
    if(!in.seekg(0).read(bytes.data(),size)) return {};
    return bytes;
}
bool number(const string& s,uint32_t& value) {
    auto end=s.data()+s.size();
    auto result=from_chars(s.data(),end,value);
    return result.ec==errc{} && result.ptr==end;
}

// Read only the root's scalar fields and library path entries, ignoring nested
// app lists, launch options and user settings.
using Fields=map<string,string>;
Fields fields(const fs::path& file,const string& root) {
    istringstream input(readFile(file));
    string key,value,section;
    char ch;
    if(!(input>>quoted(key)>>ch) || folded(key)!=root || ch!='{') return {};
    Fields result;
    int depth=1;
    while(input>>ws && input.good()) {
        if(input.peek()=='}') {
            input.get();
            if(--depth==0) return result;
            continue;
        }
        if(input.peek()=='/') { getline(input,value); continue; }
        if(input.peek()!='"' || !(input>>quoted(key)>>ws)) return {};
        if(input.peek()=='{') {
            input.get();
            if(depth==1) section=key;
            ++depth;
            continue;
        }
        if(input.peek()!='"' || !(input>>quoted(value))) return {};
        if(depth==1) result[folded(key)]=value;
        if(root=="libraryfolders" && depth==2 && folded(key)=="path") result[section]=value;
    }
    return {};
}
fs::path cover(const fs::path& cache,const string& id) {
    error_code ec;
    auto dir=cache/id;
    for(auto file:{dir/"header.jpg",dir/"library_header.jpg",cache/(id+"_header.jpg")})
        if(fs::is_regular_file(file,ec)) return file;
    for(fs::directory_iterator i(dir,ec),end; !ec && i!=end; i.increment(ec)) {
        if(!i->is_directory(ec)) continue;
        for(auto name:{"library_header.jpg","header.jpg"})
            if(fs::is_regular_file(i->path()/name,ec)) return i->path()/name;
        ec.clear();
    }
    return {};
}
}

Catalog scan(fs::path root) {
    if(root.empty()) root=installation();
    error_code ec;
    if(root.empty() || !fs::is_directory(root/"steamapps",ec))
        return {{},"Steam not found. Install or open Steam, then refresh."};
    set<fs::path> libraries{root};
    for(auto& [key,path]:fields(root/"steamapps"/"libraryfolders.vdf","libraryfolders")) {
        uint32_t index;
        if(!number(key,index)) continue;
        try {
            auto library=fs::u8path(path);
            if(library.is_absolute()) libraries.insert(library);
        } catch(const exception&) { continue; }
    }
    Catalog result;
    set<uint32_t> seen;
    for(auto& library:libraries) {
        auto apps=library/"steamapps";
        for(fs::directory_iterator i(apps,ec),end; !ec && i!=end; i.increment(ec)) {
            try {
                auto file=i->path();
                if(file.extension()!=".acf" || file.filename().u8string().find("appmanifest_")!=0) continue;
                auto info=fields(file,"appstate");
                uint32_t id,flags;
                if(!number(info["appid"],id) || !id || id==228980 || id==1007 ||
                   file.filename()!=("appmanifest_"+to_string(id)+".acf") ||
                   !number(info["stateflags"],flags) || !(flags&4) || (flags&1)) continue;
                auto folder=fs::u8path(info["installdir"]);
                auto& title=info["name"];
                error_code check;
                if(title.empty() || title.size()>512 || folder.empty() || folder.has_parent_path() ||
                   folder=="." || folder==".." || !fs::is_directory(apps/"common"/folder,check) ||
                   !seen.insert(id).second) continue;
                result.games.push_back({id,title,cover(root/"appcache"/"librarycache",to_string(id))});
            } catch(const exception&) { continue; }
        }
    }
    sort(result.games.begin(),result.games.end(),[](const Game& a,const Game& b){
        return folded(a.name)<folded(b.name);
    });
    if(result.games.empty()) result.error="No installed games found. Install a Steam game, then refresh.";
    return result;
}

Artwork artwork(const fs::path& file) {
    if(file.empty()) return {};
    string jpg=readFile(file);
    auto bytes=reinterpret_cast<const unsigned char*>(jpg.data());
    unique_ptr<void,decltype(&tj3Destroy)> decoder(tj3Init(TJINIT_DECOMPRESS),tj3Destroy);
    auto d=decoder.get();
    if(!d || jpg.empty() || tj3DecompressHeader(d,bytes,jpg.size())) return {};
    int w=tj3Get(d,TJPARAM_JPEGWIDTH),h=tj3Get(d,TJPARAM_JPEGHEIGHT);
    if(w<32 || h<32 || w>2048 || h>2048) return {};
    Artwork result{w,h,vector<unsigned char>(w*h*3)};
    if(tj3Decompress8(d,bytes,jpg.size(),result.rgb.data(),0,TJPF_RGB)) return {};
    return result;
}

string uri(uint32_t id) {
    return id?"steam://rungameid/"+to_string(id):string{};
}
bool launch(uint32_t id) {
#ifdef _WIN32
    auto target=uri(id);
    if(!target.empty()) {
        wstring link(target.begin(),target.end());
        return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",link.c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32;
    }
#endif
    return false;
}
bool running(uint32_t id) {
#ifdef _WIN32
    auto path=L"Software\\Valve\\Steam\\Apps\\"+to_wstring(id);
    DWORD value=0,size=sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER,path.c_str(),L"Running",RRF_RT_REG_DWORD,
                        nullptr,&value,&size)==ERROR_SUCCESS && value;
#else
    return false;
#endif
}
bool talkHeld() {
#ifdef _WIN32
    return (GetAsyncKeyState(VK_F10)&0x8000)!=0;
#else
    return false;
#endif
}
}
