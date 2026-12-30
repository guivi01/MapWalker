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
namespace {
// Stable IDs above the full Steam AppID range keep existing history readable.
// Only these fixed product codes may be passed to the launcher.
struct Product { uint64_t id; const char* uid; const char* code; };
constexpr uint64_t base=1ULL<<32;
constexpr Product products[]={
    {base+1,"d1","D1"}, {base+2,"s2","S2"}, {base+3,"s1","S1"},
    {base+4,"d3","D3"}, {base+5,"osi","OSI"}, {base+6,"fenris","Fen"},
    {base+7,"wow","WoW"}, {base+8,"wow_classic","WoW_wow_classic"},
    {base+9,"wow_classic_era","WoW_wow_classic_era"}, {base+10,"hero","Hero"},
    {base+11,"hs","WTCG"}, {base+12,"pro","Pro"}, {base+13,"w3","W3"},
    {base+14,"w1","W1"}, {base+15,"w2bn","W2BN"}, {base+16,"w1r","W1R"},
    {base+17,"w2r","W2R"}, {base+18,"anbs","ANBS"}, {base+19,"rtro","RTRO"},
    {base+20,"codhq","CODHQ"}, {base+1,"drtl","D1"}, {base+11,"wtcg","WTCG"}
};
uint64_t battleId(string command) {
    command=folded(command);
    if(command.find("blizzard uninstaller.exe")==string::npos) return 0;
    auto pos=command.find(" --uid=");
    if(pos==string::npos) return 0;
    istringstream args(command.substr(pos+7));
    string uid;
    if(!(args>>quoted(uid))) return 0;
    for(auto& p:products) if(uid==p.uid) return p.id;
    return 0;
}
#ifdef _WIN32
wstring regText(HKEY key,const wstring& path,const wchar_t* field, DWORD view) {
    wchar_t buffer[4096]{};
    DWORD bytes=sizeof(buffer);
    if(RegGetValueW(key,path.c_str(),field,RRF_RT_REG_SZ|view,nullptr,buffer,&bytes)!=ERROR_SUCCESS) return {};
    return buffer;
}
const wstring uninstall=LR"(SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall)";
fs::path battleLauncher() {
    for(DWORD view:{RRF_SUBKEY_WOW6432KEY,RRF_SUBKEY_WOW6464KEY}) {
        fs::path root=regText(HKEY_LOCAL_MACHINE,uninstall+LR"(\Battle.net)",L"InstallLocation",view);
        error_code ec;
        if(root.is_absolute() && fs::is_regular_file(root/"Battle.net.exe",ec)) return root/"Battle.net.exe";
    }
    return {};
}
void addBattle(Catalog& result) {
    if(battleLauncher().empty()) return;
    set<uint64_t> seen;
    for(auto view:{KEY_WOW64_32KEY,KEY_WOW64_64KEY}) {
        HKEY root=nullptr;
        if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,uninstall.c_str(),0,KEY_READ|view,&root)!=ERROR_SUCCESS) continue;
        unique_ptr<remove_pointer_t<HKEY>,decltype(&RegCloseKey)> handle(root,RegCloseKey);
        for(DWORD i=0;;++i) {
            wchar_t name[256];
            DWORD count=256;
            if(RegEnumKeyExW(root,i,name,&count,nullptr,nullptr,nullptr,nullptr)!=ERROR_SUCCESS) break;
            try {
                auto id=battleId(fs::path(regText(root,name,L"UninstallString",0)).u8string());
                if(!id) continue;
                fs::path dir=regText(root,name,L"InstallLocation",0);
                auto title=fs::path(regText(root,name,L"DisplayName",0)).u8string();
                error_code ec;
                if(title.empty() || title.size()>512 || !dir.is_absolute() ||
                   (!fs::is_regular_file(dir/".product.db",ec) && !fs::is_regular_file(dir/".build.info",ec)) ||
                   !seen.insert(id).second) continue;
                result.games.push_back({id,title,{}});
            } catch(const fs::filesystem_error&) { continue; }
        }
    }
}
#endif
}

string battleArgs(uint64_t id) {
    for(auto& p:products) if(id==p.id) return string("--exec=\"launch ")+p.code+"\"";
    return {};
}
Catalog installed() {
    auto result=scan();
#ifdef _WIN32
    addBattle(result);
#endif
    sort(result.games.begin(),result.games.end(),[](const Game& a,const Game& b){
        return folded(a.name)<folded(b.name);
    });
    result.error=result.games.empty()?"No Steam or Battle.net games found. Check your installations and refresh.":"";
    return result;
}
void testBattle() {
    string prefix=R"("C:\Battle.net\Blizzard Uninstaller.exe" --lang=enUS --uid=)";
    if(battleArgs(battleId(prefix+"d1 --displayname=Diablo"))!="--exec=\"launch D1\"" ||
       battleArgs(battleId(prefix+"\"S2\""))!="--exec=\"launch S2\"" ||
       battleId(prefix+"unknown") || battleId(prefix+"s2/invalid") || battleId("other --uid=s2") ||
       !battleArgs(42).empty()) throw runtime_error("Battle.net launch targets");
}

bool launch(uint64_t id) {
#ifdef _WIN32
    if(id>UINT32_MAX) {
        auto exe=battleLauncher();
        auto args=battleArgs(id);
        if(exe.empty() || args.empty()) return false;
        wstring params(args.begin(),args.end());
        return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",exe.c_str(),params.c_str(),
                                                       exe.parent_path().c_str(),SW_SHOWNORMAL))>32;
    }
    auto target=uri(uint32_t(id));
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
