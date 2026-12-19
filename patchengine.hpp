// Poneglyph - signature-checked patch engine. A patch is applied only when the bytes found are exactly the bytes expected,
// at exactly one place. Used by every game-specific fix, so a wrong game version is refused instead of corrupted.
#pragma once
#include <filesystem>
#include <string>
#include <vector>
namespace pg {
struct PatchSpec { std::string name; std::vector<int> pattern; std::vector<int> replacement; };   // 0-255 = exact byte, -1 = any byte (pattern) / keep the original byte (replacement); equal lengths
enum class PatchStatus { Applied, AlreadyPatched, NotFound, Ambiguous, BadSpec };
struct PatchOutcome { PatchStatus status=PatchStatus::NotFound; size_t offset=0; };
PatchOutcome applyPatch(std::string& image,const PatchSpec& spec);                 // in memory or on a file image
const char* patchStatusName(PatchStatus s);
// All patches are applied to a copy first; the file changes only if every one succeeds. The original is saved once to backupFile.
bool patchFile(const std::filesystem::path& file,const std::vector<PatchSpec>& specs,const std::filesystem::path& backupFile,std::string* message=nullptr);
bool restoreFile(const std::filesystem::path& file,const std::filesystem::path& backupFile,std::string* message=nullptr);
}
