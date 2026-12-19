#include "poneglyph/stageverify.hpp"
#include "poneglyph/sha256.hpp"
#include "poneglyph/util.hpp"
#include <chrono>
#include <thread>
namespace pg {
const char* stageMessage(StageResult r){ switch(r){ case StageResult::Ok: return "ok"; case StageResult::Missing: return "The file disappeared right after it was written. A security program may have removed it; add an exception for the game folder and try again."; case StageResult::SizeMismatch: return "The file changed size after it was written."; case StageResult::HashMismatch: return "The file was changed after it was written (its SHA-256 no longer matches)."; default: return "The file could not be written."; } }
StageResult verifyStaged(const std::filesystem::path& f,uint64_t size,const std::string& hex){
    std::error_code ec; if(!std::filesystem::is_regular_file(f,ec)) return StageResult::Missing; if(std::filesystem::file_size(f,ec)!=size) return StageResult::SizeMismatch;
    std::string got; if(!Sha256::ofFile(f,got)) return StageResult::Missing; return toLower(got)==toLower(hex)?StageResult::Ok:StageResult::HashMismatch;
}
StageResult stageFile(const std::filesystem::path& dst,const std::string& data,std::string* message){
    StageResult r=StageResult::WriteFailed;
    if(writeFileAtomic(dst,data)){ std::this_thread::sleep_for(std::chrono::milliseconds(120)); r=verifyStaged(dst,(uint64_t)data.size(),Sha256::ofBuffer(data.data(),data.size())); }
    if(message) *message=stageMessage(r); return r;
}
}
