#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>

struct Voice {
    enum Mode { Muted, Push, Open };
    Mode mode=Open;
    static constexpr bool shouldTransmit(Mode mode,int gain,bool enabled,bool held,bool requireRelease) {
        return enabled && gain>0 && (mode==Open || (mode==Push && held && !requireRelease));
    }
    int gain=100,volume=80;
    float peak=0;
    bool transmitting=false;
    std::vector<std::string> inputs,outputs;
    int input=0,output=0;
    std::string error;
    struct Devices;
    std::unique_ptr<Devices> devices;
    Voice();
    ~Voice();
    void refresh();
    void save();
    void stop();
    void testMic();
    void testSpeaker();
    const char* testLabel() const;
    std::string capture(bool settings,bool talk);
    void play(bool settings,bool listen,const std::array<std::string,4>& streams,
              const std::array<float,4>& distances);
};
