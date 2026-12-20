#pragma once
#include <atomic>
#include <mutex>
#include <string>
#include <thread>

// One persistent outbound connection. Only the worker touches libcurl.
class Relay {
    std::mutex lock;
    std::string outgoing,incoming,code,error;
    int seat=-1;
    bool fresh=false;
    std::atomic<bool> stop{false};
    std::thread worker;
    void run(std::string address,std::string invite);
public:
    Relay(std::string address,std::string invite);
    ~Relay();
    void publish(std::string frame);
    bool poll(int& slot,std::string& room,std::string& frame,std::string& failure);
};
