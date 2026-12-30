#pragma once
#include <filesystem>
#include <string>

namespace creator {
std::filesystem::path saveKit(const std::filesystem::path& parent);
std::filesystem::path choose(void* owner,bool folder);
bool showGuide();
std::string instructions();
}
