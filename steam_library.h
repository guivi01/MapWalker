#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace steam {
struct Game {
    uint32_t id;
    std::string name;
    std::filesystem::path cover;
};
struct Catalog {
    std::vector<Game> games;
    std::string error;
};
Catalog scan(std::filesystem::path root={});
std::string uri(uint32_t id);
bool launch(uint32_t id);
bool running(uint32_t id);
bool talkHeld();
struct Artwork {
    int width=0,height=0;
    std::vector<unsigned char> rgb;
};
Artwork artwork(const std::filesystem::path& file);
std::string folded(std::string text);
}
