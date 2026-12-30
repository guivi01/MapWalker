#include "voice.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iomanip>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <shlobj.h>
#endif

using namespace std;
namespace {
constexpr int rate=16000, block=320;
static_assert(Voice::shouldTransmit(Voice::Open,100,true,false,false));
static_assert(Voice::shouldTransmit(Voice::Open,100,true,true,true));
static_assert(!Voice::shouldTransmit(Voice::Open,0,true,false,false));
static_assert(!Voice::shouldTransmit(Voice::Open,100,false,false,false));
static_assert(!Voice::shouldTransmit(Voice::Muted,100,true,true,false));
static_assert(!Voice::shouldTransmit(Voice::Push,100,true,false,false));
static_assert(!Voice::shouldTransmit(Voice::Push,100,true,true,true));
static_assert(Voice::shouldTransmit(Voice::Push,100,true,true,false));
constexpr float attenuation(float metres) {
    if(!(metres<25)) return 0;
    return min(1.f,(25-metres)/(23*max(1.f,metres/2)));
}
static_assert(attenuation(0)==1 && attenuation(2)==1 && attenuation(25)==0 && attenuation(100)==0);
static_assert(attenuation(2)>attenuation(5) && attenuation(5)>attenuation(20) && attenuation(20)>0);
int16_t limitSample(float sample) {
    return int16_t(clamp(sample,-32768.f,32767.f));
}
filesystem::path preferences() {
#ifdef _WIN32
    wchar_t path[MAX_PATH];
    if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,path)))
        return filesystem::path(path)/"MapWalker-voice.txt";
#endif
    return {};
}
#ifdef _WIN32
string utf8(const wchar_t* name) {
    char bytes[128]{};
    WideCharToMultiByte(CP_UTF8,0,name,-1,bytes,sizeof bytes,nullptr,nullptr);
    return bytes;
}
struct Buffer {
    WAVEHDR header{};
    int16_t samples[block]{};
    Buffer() {
        header.lpData=reinterpret_cast<char*>(samples);
        header.dwBufferLength=sizeof samples;
    }
};
#endif
}

struct Voice::Devices {
    bool recording=false,failedIn=false,failedOut=false;
    deque<int16_t> test;
    array<deque<int16_t>,4> queues;
    using Clock=chrono::steady_clock;
    array<Clock::time_point,4> first{},last{};
    array<bool,4> started{};
#ifdef _WIN32
    WAVEFORMATEX format{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
    HWAVEIN mic=nullptr;
    HWAVEOUT speaker=nullptr;
    Buffer in[10],out[5];
    int next=0;
    void closeInput() {
        if(!mic) return;
        waveInReset(mic);
        for(auto& b:in) waveInUnprepareHeader(mic,&b.header,sizeof(WAVEHDR));
        waveInClose(mic);
        mic=nullptr;
        next=0;
    }
    void closeOutput() {
        if(!speaker) return;
        waveOutReset(speaker);
        for(auto& b:out) waveOutUnprepareHeader(speaker,&b.header,sizeof(WAVEHDR));
        waveOutClose(speaker);
        speaker=nullptr;
    }
    ~Devices() { closeInput(); closeOutput(); }
    bool openInput(int index) {
        if(mic) return true;
        if(waveInOpen(&mic,UINT(index-1),&format,0,0,CALLBACK_NULL)) return false;
        for(auto& b:in) {
            if(waveInPrepareHeader(mic,&b.header,sizeof(WAVEHDR)) ||
               waveInAddBuffer(mic,&b.header,sizeof(WAVEHDR))) return false;
        }
        return waveInStart(mic)==MMSYSERR_NOERROR;
    }
    bool openOutput(int index) {
        if(speaker) return true;
        if(waveOutOpen(&speaker,UINT(index-1),&format,0,0,CALLBACK_NULL)) return false;
        for(auto& b:out)
            if(waveOutPrepareHeader(speaker,&b.header,sizeof(WAVEHDR))) return false;
        return true;
    }
#endif
};

Voice::Voice() {
    refresh();
    ifstream file(preferences());
    int m,g,v;
    string a,b;
    if(file>>m>>g>>v>>quoted(a)>>quoted(b) && m>=0 && m<=2) {
        mode=Mode(m);
        gain=clamp(g,0,200);
        volume=clamp(v,0,100);
        for(int i=1;i<int(inputs.size());i++) if(inputs[i]==a) input=i;
        for(int i=1;i<int(outputs.size());i++) if(outputs[i]==b) output=i;
        if(!input && a!=inputs[0]) mode=Muted;
    }
}
Voice::~Voice()=default;
void Voice::save() {
    ofstream file(preferences());
    file<<mode<<' '<<gain<<' '<<volume<<' '<<quoted(inputs[input])<<' '<<quoted(outputs[output]);
}
void Voice::stop() {
    devices=make_unique<Devices>();
    peak=0;
    transmitting=false;
    error.clear();
}
void Voice::refresh() {
    string oldInput=inputs.empty()?"":inputs[input];
    string oldOutput=outputs.empty()?"":outputs[output];
    stop();
    inputs={"System default"};
    outputs={"System default"};
    input=output=0;
#ifdef _WIN32
    for(UINT i=0;i<waveInGetNumDevs();i++) {
        WAVEINCAPSW caps{};
        waveInGetDevCapsW(i,&caps,sizeof caps);
        inputs.push_back(utf8(caps.szPname));
        if(inputs.back()==oldInput) input=int(i)+1;
    }
    for(UINT i=0;i<waveOutGetNumDevs();i++) {
        WAVEOUTCAPSW caps{};
        waveOutGetDevCapsW(i,&caps,sizeof caps);
        outputs.push_back(utf8(caps.szPname));
        if(outputs.back()==oldOutput) output=int(i)+1;
    }
#endif
}
const char* Voice::testLabel() const {
    return devices->recording?"Recording...  Stop":devices->test.empty()?"Test mic   /   3 sec":"Playing...  Stop";
}
void Voice::testMic() {
    bool start=!devices->recording && devices->test.empty();
    stop();
    devices->recording=start;
}
void Voice::testSpeaker() {
    stop();
    for(int i=0;i<rate/2;i++)
        devices->test.push_back(int16_t(8000*sin(440*6.2831853*i/rate)*sin(6.2831853*i/rate)));
}

string Voice::capture(bool settings,bool talk) {
    string result;
    transmitting=false;
#ifdef _WIN32
    auto& d=*devices;
    if(!settings && !talk) {
        d.closeInput();
        peak=0;
        return {};
    }
    if(d.failedIn) return {};
    auto fail=[&] {
        d.closeInput();
        d.failedIn=true;
        d.recording=false;
        d.test.clear();
        error="Microphone unavailable. Check permissions or change input.";
    };
    if(!d.openInput(input)) { fail(); return {}; }
    transmitting=talk && !settings;
    for(int j=0;j<10;j++) {
        auto& b=d.in[d.next];
        if(!(b.header.dwFlags&WHDR_DONE)) break;
        peak*=.90f;
        for(unsigned i=0;i<b.header.dwBytesRecorded/2;i++) {
            auto s=limitSample(b.samples[i]*gain/100.f);
            peak=max(peak,abs(float(s))/32768);
            if(transmitting) result.append(reinterpret_cast<const char*>(&s),2);
            if(d.recording) {
                d.test.push_back(s);
                if(d.test.size()==3*rate) d.recording=false;
            }
        }
        if(waveInAddBuffer(d.mic,&b.header,sizeof(WAVEHDR))) { fail(); break; }
        d.next=(d.next+1)%10;
    }
#else
    if(settings || talk) error="Voice devices require Windows.";
#endif
    return result;
}

void Voice::play(bool settings,bool listen,const array<string,4>& streams,const array<float,4>& distances) {
#ifdef _WIN32
    auto& d=*devices;
    if(!settings && !listen) { d.closeOutput(); d.queues={}; d.started={}; return; }
    if(d.failedOut) return;
    auto fail=[&] {
        d.closeOutput();
        d.failedOut=true;
        d.test.clear();
        d.recording=false;
        error="Speaker unavailable. Select another output.";
    };
    if(!d.openOutput(output)) { fail(); return; }
    auto now=Devices::Clock::now();
    array<float,4> gains{};
    for(int i=0;i<4;i++) {
        auto& q=d.queues[i];
        gains[i]=listen && !settings?attenuation(distances[i]):0;
        if(!gains[i]) { q.clear(); d.started[i]=false; continue; }
        // Keep the stream active between 50 ms syncs even after queuing
        // the last samples to Windows. Prebuffer only at speech onset.
        if(now-d.last[i]>chrono::milliseconds(250)) {
            q.clear();
            d.started[i]=false;
        }
        if(!streams[i].empty()) {
            if(q.empty() && !d.started[i]) d.first[i]=now;
            d.last[i]=now;
        }
        for(size_t j=0;j+1<streams[i].size();j+=2) {
            int16_t s;
            memcpy(&s,streams[i].data()+j,2);
            q.push_back(s);
        }
        while(q.size()>rate/5) q.pop_front();
        if(q.size()>=4*block || (!q.empty() && now-d.first[i]>=chrono::milliseconds(70)))
            d.started[i]=true;
    }
    for(auto& b:d.out) {
        if(b.header.dwFlags&WHDR_INQUEUE) continue;
        bool have=settings && !d.recording && !d.test.empty();
        for(int i=0;i<4;i++) if(d.started[i] && !d.queues[i].empty()) have=true;
        if(!have) break;
        for(auto& sample:b.samples) {
            float mix=0;
            if(settings && !d.recording && !d.test.empty()) {
                mix=d.test.front();
                d.test.pop_front();
            }
            for(int i=0;i<4;i++) if(d.started[i] && !d.queues[i].empty()) {
                auto& q=d.queues[i];
                mix+=gains[i]*q.front();
                q.pop_front();
            }
            sample=limitSample(mix*volume/100);
        }
        if(waveOutWrite(d.speaker,&b.header,sizeof(WAVEHDR))) { fail(); break; }
    }
#endif
}
