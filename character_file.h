#pragma once
#include <memory>
#include <string>

struct CustomCharacter;
using CharacterFile=std::shared_ptr<const CustomCharacter>;
CharacterFile loadCharacter(const char* path);
CharacterFile decodeCharacter(std::string bytes);
const std::string& characterBytes(const CharacterFile& file);
