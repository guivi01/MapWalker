#include "creator_kit.h"
#include <fstream>
#include <memory>
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shobjidl.h>
#include <shellapi.h>
#else
#include <raylib.h>
#endif

namespace creator {
namespace fs=std::filesystem;
static fs::path source() {
#ifdef _WIN32
    wchar_t file[32768];
    DWORD n=GetModuleFileNameW(nullptr,file,32768);
    if(!n || n>=32768) throw std::runtime_error("Cannot locate MapWalker.");
    return fs::path(file).parent_path()/"CharacterKit";
#else
    return fs::path(GetApplicationDirectory())/"CharacterKit";
#endif
}

std::string instructions() {
    std::ifstream in(source()/"AGENT.md",std::ios::binary|std::ios::ate);
    auto size=in.tellg();
    if(size<=0 || size>65536) throw std::runtime_error("Cannot read AGENT.md. Repair the installation.");
    std::string text(static_cast<size_t>(size),'\0');
    if(!in.seekg(0).read(text.data(),size)) throw std::runtime_error("Cannot read AGENT.md.");
    return text;
}

fs::path saveKit(const fs::path& parent) {
    auto kit=source();
    const char* files[]={"Flux.blend","export_character.py","CharacterKit.txt","AGENT.md"};
    for(auto name:files) if(!fs::is_regular_file(kit/name))
        throw std::runtime_error("Creator Kit incomplete. Repair the installation.");
    for(int n=1;n<=999;n++) {
        auto folder=parent/(n==1?"MapWalker Creator Kit":"MapWalker Creator Kit ("+std::to_string(n)+")");
        if(!fs::create_directory(folder)) continue;
        int copied=0;
        try {
            for(auto name:files) {
                fs::copy_file(kit/name,folder/name);
                ++copied;
            }
            return folder;
        } catch(...) {
            std::error_code ec;
            while(copied) fs::remove(folder/files[--copied],ec);
            fs::remove(folder,ec);
            throw;
        }
    }
    throw std::runtime_error("Choose a different folder for the kit.");
}

bool showGuide() {
#ifdef _WIN32
    auto guide=source()/"CharacterKit.txt";
    return fs::is_regular_file(guide) &&
        reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",guide.c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32;
#else
    OpenURL(("file://"+(source()/"CharacterKit.txt").string()).c_str());
    return true;
#endif
}

fs::path choose(void* owner,bool folder) {
#ifdef _WIN32
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))
        throw std::runtime_error("Cannot start the Windows file picker.");
    struct Apartment { ~Apartment(){ CoUninitialize(); } } apartment;
    auto check=[](HRESULT result) {
        if(FAILED(result)) throw std::runtime_error("Cannot open this location. Try another folder.");
    };
    IFileOpenDialog* raw=nullptr;
    check(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&raw)));
    auto release=[](IUnknown* p){p->Release();};
    std::unique_ptr<IFileOpenDialog,decltype(release)> dialog(raw,release);
    check(dialog->SetOptions(FOS_FORCEFILESYSTEM|FOS_NOCHANGEDIR|FOS_PATHMUSTEXIST|
                             (folder?FOS_PICKFOLDERS:FOS_FILEMUSTEXIST)));
    check(dialog->SetTitle(folder?L"Choose where to save the MapWalker Creator Kit":L"Import a MapWalker character"));
    COMDLG_FILTERSPEC type{L"MapWalker character (*.mwc)",L"*.mwc"};
    if(!folder) check(dialog->SetFileTypes(1,&type));
    auto hr=dialog->Show(static_cast<HWND>(owner));
    if(hr==HRESULT_FROM_WIN32(ERROR_CANCELLED)) return {};
    check(hr);
    IShellItem* item=nullptr;
    check(dialog->GetResult(&item));
    std::unique_ptr<IShellItem,decltype(release)> selected(item,release);
    PWSTR path=nullptr;
    check(item->GetDisplayName(SIGDN_FILESYSPATH,&path));
    std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> storage(path,CoTaskMemFree);
    return fs::path(path);
#else
    throw std::runtime_error("Use the CharacterKit folder beside the game and drag in an .mwc file.");
#endif
}
}
