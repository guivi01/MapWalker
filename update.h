#pragma once
#include <atomic>
#include <string>

namespace updates {
struct Release {
    std::string version,hash;
    size_t bytes=0;
    std::string origin;
};
Release check(const std::string& server,std::atomic<bool>& cancel);
void install(const Release& release,std::atomic<bool>& cancel,std::atomic<size_t>& received);
void verify(const char* manifest,const char* file);
void testFeed(const std::string& server);
void test();
}
