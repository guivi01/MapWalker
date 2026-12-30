#include "update.h"
#include "version.h"
#include "distribution.h"
#include "relay.h"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <curl/curl.h>
#include <array>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace updates {
namespace {
using namespace std;
namespace fs=std::filesystem;
constexpr char publisher[]=MAPWALKER_UPDATE_PUBLIC_KEY;
static_assert(sizeof(publisher)==145,"Expected a 72-byte CNG public key in hex");
constexpr size_t maxPackage=256*1024*1024;
void require(bool ok) {
    if(!ok) throw runtime_error("Update verification failed.");
}
unsigned number(string_view field) {
    unsigned n=0;
    auto r=from_chars(field.data(),field.data()+field.size(),n);
    require(r.ec==errc{} && r.ptr==field.data()+field.size() && to_string(n)==field);
    return n;
}
array<unsigned,3> version(string_view text) {
    auto a=text.find('.'),b=text.rfind('.');
    require(a<b);
    array<unsigned,3> parts{number(text.substr(0,a)),number(text.substr(a+1,b-a-1)),number(text.substr(b+1))};
    require(parts[0]<=255 && parts[1]<=255 && parts[2]<=65535);
    return parts;
}
template<size_t N> array<UCHAR,N> unhex(string_view text) {
    require(text.size()==N*2);
    array<UCHAR,N> result{};
    for(auto& c:result) {
        auto r=from_chars(text.data(),text.data()+2,c,16);
        require(r.ec==errc{} && r.ptr==text.data()+2);
        text.remove_prefix(2);
    }
    return result;
}
array<UCHAR,32> digest(string_view data) {
    array<UCHAR,32> result{};
    require(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,(PUCHAR)data.data(),ULONG(data.size()),result.data(),32)==0);
    return result;
}
Release parse(const string& body) {
    // Sign the exact canonical ASCII payload "version bytes sha256".
    istringstream input(body);
    string v,length,hash,signature;
    require(bool(input>>v>>length>>hash>>signature));
    auto payload=v+" "+length+" "+hash;
    require(body==payload+" "+signature+"\n");
    version(v);
    unsigned size=number(length);
    require(size && size<=maxPackage);
    unhex<32>(hash);
    auto sig=unhex<64>(signature);
    auto key=unhex<72>(publisher);
    auto sha=digest(payload);
    BCRYPT_KEY_HANDLE handle=nullptr;
    require(BCryptImportKeyPair(BCRYPT_ECDSA_P256_ALG_HANDLE,nullptr,BCRYPT_ECCPUBLIC_BLOB,
                                &handle,key.data(),ULONG(key.size()),0)==0);
    auto status=BCryptVerifySignature(handle,nullptr,sha.data(),32,sig.data(),64,0);
    BCryptDestroyKey(handle);
    require(status==0);
    return {v,hash,size};
}
struct Transfer {
    size_t limit;
    atomic<bool>& cancel;
    atomic<size_t>* received;
    string data;
};
size_t receive(char* data,size_t size,size_t count,void* context) {
    auto& t=*static_cast<Transfer*>(context);
    size_t n=size*count;
    if(t.cancel || n>t.limit-t.data.size()) return 0;
    try { t.data.append(data,n); } catch(...) { return 0; }
    if(t.received) *t.received=t.data.size();
    return n;
}
int stopped(void* context,curl_off_t,curl_off_t,curl_off_t,curl_off_t) {
    return static_cast<Transfer*>(context)->cancel?1:0;
}
string fetch(const string& origin,const string& name,Transfer t) {
    unique_ptr<CURL,decltype(&curl_easy_cleanup)> request(curl_easy_init(),curl_easy_cleanup);
    auto c=request.get();
    if(!c) throw runtime_error("Update service unavailable.");
    t.data.reserve(t.limit);
    curl_easy_setopt(c,CURLOPT_URL,(origin+"/downloads/"+name).c_str());
    if(origin=="http://127.0.0.1:8787") curl_easy_setopt(c,CURLOPT_NOPROXY,"*");
    curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);
    curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,4L);
    curl_easy_setopt(c,CURLOPT_TIMEOUT,t.received?300L:6L);
    curl_easy_setopt(c,CURLOPT_LOW_SPEED_LIMIT,1024L);
    curl_easy_setopt(c,CURLOPT_LOW_SPEED_TIME,20L);
    curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receive);
    curl_easy_setopt(c,CURLOPT_WRITEDATA,&t);
    curl_easy_setopt(c,CURLOPT_NOPROGRESS,0L);
    curl_easy_setopt(c,CURLOPT_XFERINFOFUNCTION,stopped);
    curl_easy_setopt(c,CURLOPT_XFERINFODATA,&t);
    auto result=curl_easy_perform(c);
    long status=0;
    curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
    if(result!=CURLE_OK || status!=200) throw runtime_error("Download failed. Check your connection.");
    return move(t.data);
}
void validate(const Release& release,const string& data) {
    require(data.size()==release.bytes && digest(data)==unhex<32>(release.hash));
}
string read(const char* file,size_t limit) {
    auto size=fs::file_size(file);
    require(size<=limit);
    string data(size_t(size),'\0');
    ifstream in(file,ios::binary);
    require(bool(in.read(data.data(),data.size())));
    return data;
}
}

static Release latest(const string& server,atomic<bool>& cancel) {
    auto origin=Relay::url(server);
    auto release=parse(fetch(origin,"latest.txt",{512,cancel,nullptr,{}}));
    // Keep the installer and retries on the exact origin that supplied the offer.
    release.origin=move(origin);
    return release;
}

Release check(const string& server,atomic<bool>& cancel) {
    auto release=latest(server,cancel);
    return version(release.version)>version(MAPWALKER_VERSION)?release:Release{};
}

static string filename(const Release& release) {
    return "MapWalker-"+release.version+"-x64.msi";
}

static string download(const Release& release,atomic<bool>& cancel,atomic<size_t>& received) {
    auto data=fetch(release.origin,filename(release),{release.bytes,cancel,&received,{}});
    validate(release,data);
    return data;
}

void testFeed(const string& server) {
    atomic<bool> cancel{false};
    atomic<size_t> received{0};
    auto release=latest(server,cancel);
    require(release.version==MAPWALKER_VERSION);
    download(release,cancel,received);
    require(received==release.bytes);
}

void install(const Release& release,atomic<bool>& cancel,atomic<size_t>& received) {
    require(version(release.version)>version(MAPWALKER_VERSION));
    auto data=download(release,cancel,received);
    if(cancel) throw runtime_error("Update cancelled.");
    // Create a fresh directory and never execute a command supplied by the server.
    unsigned long long nonce=0;
    require(BCryptGenRandom(nullptr,(PUCHAR)&nonce,sizeof nonce,BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0);
    auto dir=fs::temp_directory_path()/("MapWalker-"+to_string(nonce));
    auto file=dir/filename(release);
    if(!fs::create_directory(dir)) throw runtime_error("Cannot create update folder.");
    try {
        ofstream out(file,ios::binary);
        out.write(data.data(),data.size());
        out.close();
        if(!out) throw runtime_error("Cannot save the installer. Check disk space.");
        wchar_t system[MAX_PATH];
        auto n=GetSystemDirectoryW(system,MAX_PATH);
        require(n && n<MAX_PATH);
        auto exe=fs::path(system)/"msiexec.exe";
        wstring command=L"\""+exe.wstring()+L"\" /i \""+file.wstring()+L"\"";
        STARTUPINFOW startup{};
        startup.cb=sizeof startup;
        PROCESS_INFORMATION process{};
        if(cancel || !CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,system,&startup,&process))
            throw runtime_error("Could not start Windows Installer.");
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    } catch(...) {
        error_code ec;
        fs::remove(file,ec);
        fs::remove(dir,ec);
        throw;
    }
}

void verify(const char* manifest,const char* file) {
    auto release=parse(read(manifest,512));
    require(release.version==MAPWALKER_VERSION);
    validate(release,read(file,maxPackage));
}

void test() {
    require(version("1.10.0")>version("1.9.9") && version("2.0.0")>version("1.255.65535"));
    for(auto invalid:{"1.2","1.2.3.4","1.2.-1","1.2.3/","01.2.3","1.256.0"}) {
        try { version(invalid); } catch(const runtime_error&) { continue; }
        throw runtime_error("Accepted invalid update version");
    }
    try { parse("2.0.0 12 "+string(64,'a')+" "+string(128,'0')+"\n"); }
    catch(const runtime_error&) { return; }
    throw runtime_error("Accepted unsigned update");
}
}
