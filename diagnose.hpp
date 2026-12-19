// Poneglyph - plain-language diagnostics that need no guessing:
//  * translate a game's exit code, saying only what the code really means;
//  * memory-use levels for a 32-bit game (thresholds from the owner's specification: green < 3000 MB, amber 3000-3600 MB, red > 3600 MB);
//  * hang tracking (a window that stays "not responding" for >= N seconds);
//  * folder checks (protected install location, can Poneglyph write here).
#pragma once
#include <cstdint>
#include <string>
#include <filesystem>
namespace pg {
struct ExitDiagnosis { std::string title, explanation; bool abnormal=false; std::string certainty; };   // certainty: "certain", "likely", "unknown"
ExitDiagnosis translateExitCode(uint32_t code,uint64_t lastWorkingSetBytes,uint64_t lastPrivateBytes);
enum class CommitLevel { Good, Caution, Danger };
CommitLevel commitLevel(double megabytes);               // for a 32-bit game that may use up to 4096 MB
const char* commitLevelText(CommitLevel l);
struct HangTracker {
    int hungSeconds=0, events=0; bool flagged=false;
    bool tick(bool hungNow,int thresholdSeconds=10);        // call once per second; returns true exactly once when a new hang episode reaches the threshold
};
bool isProtectedInstallPath(const std::filesystem::path& p);          // inside "Program Files" / "Program Files (x86)"
bool canWriteDirectory(const std::filesystem::path& dir,std::string& error);   // creates and removes a tiny temp file
}
