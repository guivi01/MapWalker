#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace steam {
struct Game {
    uint64_t id;
    std::string name;
    std::filesystem::path cover;
    bool battle() const { return id>UINT32_MAX; }
};
struct Catalog {
    std::vector<Game> games;
    std::string error;
};
Catalog scan(std::filesystem::path root={});
std::string uri(uint32_t id);
Catalog installed();
std::string battleArgs(uint64_t id);
bool launch(uint64_t id);
void testBattle();
bool running(uint32_t id);
bool talkHeld();
struct Artwork {
    int width=0,height=0;
    std::vector<unsigned char> rgb;
};
Artwork artwork(const std::filesystem::path& file);
std::string folded(std::string text);
}
