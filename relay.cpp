#include "relay.h"
#include <curl/curl.h>
#include <chrono>
#include <cstring>
#include <string_view>
#include <memory>
#include <stdexcept>
#include <algorithm>

using namespace std;
namespace {
struct TemporaryFailure : runtime_error { using runtime_error::runtime_error; };
size_t receive(char* bytes,size_t size,size_t count,void* context) {
    auto& data=*static_cast<string*>(context);
    if(size*count>24000-data.size()) return 0;
    data.append(bytes,size*count);
    return size*count;
}
// PCM16 mono, 16 kHz. Bound latency independently of the latest game snapshot.
void appendAudio(string& queue,string_view samples) {
    queue.append(samples);
    if(queue.size()>4800) queue.erase(0,queue.size()-4800);
}
struct Features { bool voice=false,characters=false,relay=false; };
size_t capabilities(char* bytes,size_t size,size_t count,void* context) {
    auto& features=*static_cast<Features*>(context);
    string line(bytes,size*count);
    if(curl_strnequal(line.c_str(),"X-MapWalker-Relay:",18)) features.relay=true;
    if(curl_strequal(line.c_str(),"X-MapWalker-Voice: 1\r\n"))
        features.voice=true;
    if(curl_strequal(line.c_str(),"X-MapWalker-Characters: 1\r\n"))
        features.characters=true;
    return line.size();
}
uint16_t readSize(string_view& input) {
    if(input.size()<2) throw runtime_error("Truncated voice frame.");
    uint16_t size;
    memcpy(&size,input.data(),2);
    input.remove_prefix(2);
    if(size>input.size()) throw runtime_error("Invalid voice frame.");
    return size;
}
int cancelled(void* context,curl_off_t,curl_off_t,curl_off_t,curl_off_t) {
    return static_cast<atomic<bool>*>(context)->load();
}
}

Relay::Relay(string address,string invite,Access access):worker(&Relay::run,this,move(address),move(invite),access) {}
Relay::~Relay() {
    stop=true;
    worker.join();
    if(assets.joinable()) assets.join();
}
array<string,4> Relay::audio(const string& samples) {
    lock_guard guard(lock);
    appendAudio(microphone,samples);
    array<string,4> result;
    result.swap(voices);
    return result;
}
void Relay::publish(string frame,CharacterFile file) {
    lock_guard guard(lock);
    outgoing=move(frame);
    selected=move(file);
}
CharacterFile Relay::character(int id,unsigned serial) {
    lock_guard guard(lock);
    return models[id].serial==serial?models[id].file:nullptr;
}
bool Relay::poll(int& slot,string& room,string& frame,string& failure) {
    lock_guard guard(lock);
    slot=seat;
    room=code;
    failure=error;
    if(!fresh) return false;
    fresh=false;
    frame=move(incoming);
    return true;
}

string Relay::url(string address) {
    address.erase(0,address.find_first_not_of(" \t\r\n"));
    address.erase(address.find_last_not_of(" \t\r\n")+1);
    while(!address.empty() && address.back()=='/') address.pop_back();
    for(char& c:address) if(c>='A' && c<='Z') c+='a'-'A';
    if(address=="http://127.0.0.1:8787") return address;
    if(address.rfind("https://",0)==0) address.erase(0,8);
    auto colon=address.find(':');
    auto host=address.substr(0,colon);
    if(host.empty() || address.size()>245 || host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-")!=string::npos ||
       host.front()=='.' || host.back()=='.' || host.front()=='-' || host.back()=='-' ||
       host.find("..")!=string::npos || host.find(".-")!=string::npos || host.find("-.")!=string::npos)
        throw runtime_error("Enter an HTTPS hostname without a path or invite code.");
    if(colon!=string::npos) {
        auto port=address.substr(colon+1);
        if(port.empty() || port.size()>5 || port.find_first_not_of("0123456789")!=string::npos ||
           stoi(port)<1 || stoi(port)>65535)
            throw runtime_error("Use a port between 1 and 65535.");
    }
    return "https://"+address;
}

// Invalid invite, so checking a server never creates a room or sends player data.
void Relay::check(string address) {
    address=url(move(address));
    unique_ptr<CURL,decltype(&curl_easy_cleanup)> client(curl_easy_init(),curl_easy_cleanup);
    if(!client) throw runtime_error("Could not start networking.");
    auto c=client.get();
    string response;
    Features features;
    curl_easy_setopt(c,CURLOPT_URL,(address+"/v1/join").c_str());
    if(address=="http://127.0.0.1:8787") curl_easy_setopt(c,CURLOPT_NOPROXY,"*");
    curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);
    curl_easy_setopt(c,CURLOPT_TIMEOUT_MS,6000L);
    curl_easy_setopt(c,CURLOPT_POSTFIELDS,"0000000000");
    curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receive);
    curl_easy_setopt(c,CURLOPT_WRITEDATA,&response);
    curl_easy_setopt(c,CURLOPT_HEADERFUNCTION,capabilities);
    curl_easy_setopt(c,CURLOPT_HEADERDATA,&features);
    auto result=curl_easy_perform(c);
    if(result!=CURLE_OK) throw runtime_error(curl_easy_strerror(result));
    long status=0;
    curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
    if(status!=404 || !features.relay) throw runtime_error("No MapWalker relay found at this address.");
}

void Relay::run(string address,string invite,Access access) {
    bool plaza=access==Access::Plaza;
    try {
        address=url(move(address));
        bool local=address=="http://127.0.0.1:8787";
        unique_ptr<CURL,decltype(&curl_easy_cleanup)> client(curl_easy_init(),curl_easy_cleanup);
        if(!client) throw runtime_error("Could not start networking.");
        auto c=client.get();
        curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);
        curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT_MS,4000L);
        curl_easy_setopt(c,CURLOPT_TIMEOUT_MS,6000L);
        curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receive);
        curl_easy_setopt(c,CURLOPT_XFERINFOFUNCTION,cancelled);
        curl_easy_setopt(c,CURLOPT_XFERINFODATA,&stop);
        curl_easy_setopt(c,CURLOPT_NOPROGRESS,0L);
        if(local) curl_easy_setopt(c,CURLOPT_NOPROXY,"*");
        unique_ptr<curl_slist,decltype(&curl_slist_free_all)> headers(
            curl_slist_append(nullptr,"Content-Type: application/octet-stream"),curl_slist_free_all);
        curl_easy_setopt(c,CURLOPT_HTTPHEADER,headers.get());
        auto post=[&](const char* path,const string& body) {
            string response;
            curl_easy_setopt(c,CURLOPT_URL,(address+"/v1/"+path).c_str());
            curl_easy_setopt(c,CURLOPT_POSTFIELDS,body.data());
            curl_easy_setopt(c,CURLOPT_POSTFIELDSIZE,long(body.size()));
            curl_easy_setopt(c,CURLOPT_WRITEDATA,&response);
            auto result=curl_easy_perform(c);
            if(result==CURLE_OPERATION_TIMEDOUT || result==CURLE_RECV_ERROR ||
               result==CURLE_SEND_ERROR || result==CURLE_GOT_NOTHING)
                throw TemporaryFailure("Lost connection to the room.");
            if(result!=CURLE_OK) throw runtime_error(string("Connection failed: ")+curl_easy_strerror(result));
            long status=0;
            curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
            if(status==404 && plaza) throw runtime_error("Public plaza unavailable. Update the relay and proxy.");
            if(status==404) throw runtime_error("Room not found. Check server and invite code.");
            if(status==409) throw runtime_error("Room is full.");
            if(status==410) throw runtime_error("Room closed or connection expired.");
            if(status==429 || status>=500) throw TemporaryFailure("Relay is busy. Try again shortly.");
            if(status!=200) throw runtime_error("Relay unavailable (HTTP "+to_string(status)+").");
            return response;
        };
        Features features;
        curl_easy_setopt(c,CURLOPT_HEADERFUNCTION,capabilities);
        curl_easy_setopt(c,CURLOPT_HEADERDATA,&features);
        string body=invite;
        if(access==Access::PlazaGame) body=invite.empty()?"party":"party:"+invite;
        string ticket=post(plaza?"plaza":invite.empty()?"create":"join",body);
        curl_easy_setopt(c,CURLOPT_HEADERFUNCTION,nullptr);
        curl_easy_setopt(c,CURLOPT_HEADERDATA,nullptr);
        bool talk=features.voice;
        voiceAvailable=talk;
        if(ticket.size()!=43 || static_cast<unsigned char>(ticket[10])>=4 ||
           (!plaza && (ticket[10]==0)!=invite.empty()) || ticket.find_first_not_of("ABCDEFGHJKLMNPQRSTUVWXYZ23456789")<10)
            throw runtime_error("Incompatible relay.");
        {
            lock_guard guard(lock);
            seat=ticket[10];
            code=ticket.substr(0,10);
        }
        if(features.characters) assets=thread(&Relay::transferCharacters,this,address,ticket);
        int retries=0;
        curl_easy_setopt(c,CURLOPT_TIMEOUT_MS,3000L);
        while(!stop) {
            auto next=chrono::steady_clock::now()+chrono::milliseconds(50);
            string body=ticket;
            {
                lock_guard guard(lock);
                if(talk) {
                    uint16_t size=uint16_t(outgoing.size());
                    body.append(reinterpret_cast<const char*>(&size),2);
                }
                body+=outgoing;
                if(talk) body+=microphone;
                microphone.clear();
            }
            string frame;
            try { frame=post(talk?"talk":"sync",body); retries=0; }
            catch(const TemporaryFailure&) {
                if(stop) break;
                if(++retries>2) throw;
                this_thread::sleep_for(chrono::milliseconds(150*retries));
                continue;
            }
            catch(const runtime_error&) {
                if(stop) break;
                throw;
            }
            {
                lock_guard guard(lock);
                if(talk) {
                    string_view input(frame);
                    auto length=readSize(input);
                    incoming.assign(input.substr(0,length));
                    input.remove_prefix(length);
                    while(!input.empty()) {
                        unsigned id=(unsigned char)input.front();
                        input.remove_prefix(1);
                        auto size=readSize(input);
                        if(id>=4 || id==seat || size>4800 || size%2)
                            throw runtime_error("Invalid voice stream.");
                        appendAudio(voices[id],input.substr(0,size));
                        input.remove_prefix(size);
                    }
                } else incoming=move(frame);
                fresh=true;
            }
            this_thread::sleep_until(next);
        }
        curl_easy_setopt(c,CURLOPT_NOPROGRESS,1L);
        curl_easy_setopt(c,CURLOPT_TIMEOUT_MS,500L);
        post("leave",ticket);
    } catch(const exception& e) {
        lock_guard guard(lock);
        error=e.what();
    }
}

// L lists (seat serial, revision, byte count). P replaces our own file,
// G reads one chunk pinned to both the seat occupant and the file revision.
void Relay::transferCharacters(string address,string ticket) {
    using namespace chrono_literals;
    constexpr size_t chunk=65536;
    auto receiveChunk=+[](char* bytes,size_t size,size_t count,void* context)->size_t {
        auto& data=*static_cast<string*>(context);
        if(size*count>65536-data.size()) return 0;
        data.append(bytes,size*count);
        return size*count;
    };
    unique_ptr<CURL,decltype(&curl_easy_cleanup)> client(curl_easy_init(),curl_easy_cleanup);
    if(!client) return;
    auto c=client.get();
    curl_easy_setopt(c,CURLOPT_URL,(address+"/v1/character").c_str());
    curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);
    curl_easy_setopt(c,CURLOPT_TIMEOUT_MS,5000L);
    curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receiveChunk);
    curl_easy_setopt(c,CURLOPT_XFERINFOFUNCTION,cancelled);
    curl_easy_setopt(c,CURLOPT_XFERINFODATA,&stop);
    curl_easy_setopt(c,CURLOPT_NOPROGRESS,0L);
    if(address=="http://127.0.0.1:8787") curl_easy_setopt(c,CURLOPT_NOPROXY,"*");
    unique_ptr<curl_slist,decltype(&curl_slist_free_all)> headers(
        curl_slist_append(nullptr,"Content-Type: application/octet-stream"),curl_slist_free_all);
    curl_easy_setopt(c,CURLOPT_HTTPHEADER,headers.get());
    auto post=[&](const string& body) {
        this_thread::sleep_for(16ms);
        string response;
        curl_easy_setopt(c,CURLOPT_POSTFIELDS,body.data());
        curl_easy_setopt(c,CURLOPT_POSTFIELDSIZE,long(body.size()));
        curl_easy_setopt(c,CURLOPT_WRITEDATA,&response);
        if(stop || curl_easy_perform(c)!=CURLE_OK) throw TemporaryFailure("Character transfer interrupted");
        long status=0;
        curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
        if(status!=200) throw TemporaryFailure("Character unavailable");
        return response;
    };
    auto append=[](string& body,uint32_t n) { body.append(reinterpret_cast<const char*>(&n),4); };
    CharacterFile sent;
    bool interrupted=false;
    array<string,4> known;
    while(!stop) {
        try {
            CharacterFile current;
            { lock_guard guard(lock); current=selected; }
            if(interrupted || current!=sent) {
                interrupted=true;
                string_view data=current?string_view(characterBytes(current)):string_view{};
                size_t offset=0;
                do {
                    string request=ticket+"P";
                    append(request,uint32_t(data.size()));
                    append(request,uint32_t(offset));
                    request+=data.substr(offset,chunk);
                    post(request);
                    offset+=chunk;
                } while(offset<data.size());
                sent=current;
                interrupted=false;
            }
        } catch(const TemporaryFailure&) {
            // A full relay storage budget must not block downloads from teammates.
        }
        try {
            auto list=post(ticket+"L");
            if(list.size()!=48) throw TemporaryFailure("Invalid character list");
            for(int i=0;i<4;i++) {
                string entry=list.substr(i*12,12);
                if(i==ticket[10] || known[i]==entry) continue;
                uint32_t serial,length;
                memcpy(&serial,entry.data(),4);
                memcpy(&length,entry.data()+8,4);
                { lock_guard guard(lock); models[i]={}; }
                if(length>=16 && length<=5000000) {
                    string bytes;
                    bytes.reserve(length);
                    while(bytes.size()<length) {
                        string request=ticket+"G"+char(i)+entry.substr(0,8);
                        append(request,uint32_t(bytes.size()));
                        auto part=post(request);
                        if(part.size()!=min(chunk,length-bytes.size())) throw TemporaryFailure("Incomplete character");
                        bytes+=part;
                    }
                    try {
                        auto file=decodeCharacter(move(bytes));
                        lock_guard guard(lock);
                        models[i]={serial,move(file)};
                    } catch(const runtime_error&) {
                        // Remember the invalid revision so it cannot trigger repeated downloads.
                    }
                }
                known[i]=entry;
            }
        } catch(const TemporaryFailure&) {
            // Refresh the manifest after a switch, disconnect or interrupted request.
        }
        for(int n=0;n<10 && !stop;n++) this_thread::sleep_for(50ms);
    }
}
