// Poneglyph - ini-first deployment: ship good defaults without ever overwriting what the owner has changed.
#pragma once
#include <filesystem>
#include <string>
namespace pg {
bool deployDefaultIni(const std::filesystem::path& iniPath,const std::string& defaultsText);   // true when created; false when it already exists (left untouched) or cannot be written
int mergeMissingIniKeys(const std::filesystem::path& iniPath,const std::string& defaultsText);   // adds only keys that are missing; returns how many; -1 on failure
}
