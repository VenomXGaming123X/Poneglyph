// Poneglyph - find installed Steam games from Steam's own text files. Read-only.
#pragma once
#include <filesystem>
#include <string>
#include <vector>
namespace pg {
std::vector<std::filesystem::path> parseSteamLibraries(const std::string& libraryFoldersVdf);   // the "path" entries
std::string parseSteamInstallDir(const std::string& appManifestAcf);                             // the "installdir" value
std::filesystem::path findSteamGame(const std::vector<std::filesystem::path>& libraries,const std::string& appId);   // empty when not installed
std::string steamAppIdFor(const std::string& gameId);                                            // ffxiii, ffxiii2, lr13 -> Steam app id
}
