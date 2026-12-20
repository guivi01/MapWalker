#include "relay.h"
#include <curl/curl.h>
#include <chrono>
#include <memory>
#include <stdexcept>

using namespace std;
namespace {
struct TemporaryFailure : runtime_error { using runtime_error::runtime_error; };
size_t receive(char* bytes,size_t size,size_t count,void* context) {
    auto& data=*static_cast<string*>(context);
    if(size*count>9000-data.size()) return 0;
    data.append(bytes,size*count);
    return size*count;
}
int cancelled(void* context,curl_off_t,curl_off_t,curl_off_t,curl_off_t) {
    return static_cast<atomic<bool>*>(context)->load();
}
}

Relay::Relay(string address,string invite):worker(&Relay::run,this,move(address),move(invite)) {}
Relay::~Relay() {
    stop=true;
    worker.join();
}
void Relay::publish(string frame) {
    lock_guard guard(lock);
    outgoing=move(frame);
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

void Relay::run(string address,string invite) {
    try {
        while(!address.empty() && address.back()=='/') address.pop_back();
        if(address.find("://")==string::npos) address="https://"+address;
        bool local=address=="http://127.0.0.1:8787";
        if((!local && address.rfind("https://",0)!=0) || address.size()<=8 ||
           address.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-:",8)!=string::npos)
            throw runtime_error("Enter a server hostname, e.g. game.example.org");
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
            if(status==404) throw runtime_error("Room not found. Check server and invite code.");
            if(status==409) throw runtime_error("Room is full.");
            if(status==410) throw runtime_error("Room closed or connection expired.");
            if(status==429 || status>=500) throw TemporaryFailure("Relay is busy. Try again shortly.");
            if(status!=200) throw runtime_error("Relay unavailable (HTTP "+to_string(status)+").");
            return response;
        };
        string ticket=post(invite.empty()?"create":"join",invite);
        if(ticket.size()!=43 || static_cast<unsigned char>(ticket[10])>=4 ||
           ((ticket[10]==0)!=invite.empty()) || ticket.find_first_not_of("ABCDEFGHJKLMNPQRSTUVWXYZ23456789")<10)
            throw runtime_error("Incompatible relay.");
        {
            lock_guard guard(lock);
            seat=ticket[10];
            code=ticket.substr(0,10);
        }
        int retries=0;
        curl_easy_setopt(c,CURLOPT_TIMEOUT_MS,3000L);
        while(!stop) {
            auto next=chrono::steady_clock::now()+chrono::milliseconds(50);
            string body=ticket;
            {
                lock_guard guard(lock);
                body+=outgoing;
            }
            string frame;
            try { frame=post("sync",body); retries=0; }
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
                incoming=move(frame);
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
