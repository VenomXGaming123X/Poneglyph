// Poneglyph - staging check: after a file is written, make sure it is still there and unchanged (a security program may remove or alter new files).
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
namespace pg {
enum class StageResult { Ok, Missing, SizeMismatch, HashMismatch, WriteFailed };
StageResult verifyStaged(const std::filesystem::path& file,uint64_t expectedSize,const std::string& expectedSha256Hex);
StageResult stageFile(const std::filesystem::path& dst,const std::string& data,std::string* message=nullptr);   // atomic write, short pause, then verify
const char* stageMessage(StageResult r);
}
