#pragma once
#include "character_file.h"
#include <atomic>
#include <array>
#include <mutex>
#include <string>
#include <thread>

// Separate persistent connections keep asset transfers off the game/voice worker.
class Relay {
public:
    enum class Access { Private,Plaza,PlazaGame };
    static std::string url(std::string address);
    static void check(std::string address);
private:
    std::mutex lock;
    std::string outgoing,incoming,code,error;
    int seat=-1;
    bool fresh=false;
    std::atomic<bool> stop{false};
    std::string microphone;
    std::array<std::string,4> voices;
    CharacterFile selected;
    struct Remote { unsigned serial=0; CharacterFile file; };
    std::array<Remote,4> models{};
    std::thread assets;
    void transferCharacters(std::string address,std::string ticket);
    void run(std::string address,std::string invite,Access access);
public:
    std::atomic<bool> voiceAvailable{false};
private:
    std::thread worker;
public:
    std::array<std::string,4> audio(const std::string& samples);
    Relay(std::string address,std::string invite,Access access=Access::Private);
    ~Relay();
    void publish(std::string frame,CharacterFile file);
    CharacterFile character(int id,unsigned serial);
    bool poll(int& slot,std::string& room,std::string& frame,std::string& failure);
};
