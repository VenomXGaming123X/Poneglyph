#include "poneglyph/patchengine.hpp"
#include "poneglyph/util.hpp"
#include <fstream>
#include <iterator>
namespace pg {
const char* patchStatusName(PatchStatus s){ switch(s){ case PatchStatus::Applied: return "applied"; case PatchStatus::AlreadyPatched: return "already patched"; case PatchStatus::NotFound: return "expected bytes not found (different game version?)"; case PatchStatus::Ambiguous: return "expected bytes found in more than one place"; default: return "invalid patch definition"; } }
static size_t countMatches(const std::string& img,const std::vector<int>& pat,size_t& firstAt){
    size_t cnt=0; firstAt=0; if(pat.empty()||img.size()<pat.size()) return 0;
    for(size_t i=0;i+pat.size()<=img.size();i++){ bool ok=true; for(size_t k=0;k<pat.size();k++){ if(pat[k]>=0&&(unsigned char)img[i+k]!=(unsigned)pat[k]){ ok=false; break; } } if(ok){ if(cnt==0) firstAt=i; cnt++; if(cnt>1) break; } }
    return cnt;
}
PatchOutcome applyPatch(std::string& img,const PatchSpec& s){
    PatchOutcome o; if(s.pattern.empty()||s.pattern.size()!=s.replacement.size()){ o.status=PatchStatus::BadSpec; return o; }
    for(int b:s.pattern) if(b<-1||b>255){ o.status=PatchStatus::BadSpec; return o; } for(int b:s.replacement) if(b<-1||b>255){ o.status=PatchStatus::BadSpec; return o; }
    size_t at=0; size_t c=countMatches(img,s.pattern,at);
    if(c==1){ for(size_t k=0;k<s.pattern.size();k++) if(s.replacement[k]>=0) img[at+k]=(char)(unsigned char)s.replacement[k]; o.status=PatchStatus::Applied; o.offset=at; return o; }
    if(c>1){ o.status=PatchStatus::Ambiguous; return o; }
    std::vector<int> done(s.replacement.size()); for(size_t k=0;k<done.size();k++) done[k]=s.replacement[k]>=0?s.replacement[k]:s.pattern[k];
    size_t at2=0; size_t c2=countMatches(img,done,at2); if(c2==1){ o.status=PatchStatus::AlreadyPatched; o.offset=at2; return o; }
    o.status=PatchStatus::NotFound; return o;
}
static bool readAll(const std::filesystem::path& p,std::string& b){ std::ifstream f(p,std::ios::binary); if(!f) return false; b.assign((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); return true; }
bool patchFile(const std::filesystem::path& file,const std::vector<PatchSpec>& specs,const std::filesystem::path& backup,std::string* msg){
    auto say=[&](const std::string& m){ if(msg) *msg=m; };
    std::string img; if(!readAll(file,img)){ say("cannot read the file"); return false; }
    std::string work=img; bool changed=false;
    for(const auto& s:specs){ PatchOutcome o=applyPatch(work,s); if(o.status==PatchStatus::Applied) changed=true; else if(o.status!=PatchStatus::AlreadyPatched){ say(s.name+": "+patchStatusName(o.status)+"; nothing was changed"); return false; } }
    if(!changed){ say("already patched; nothing to do"); return true; }
    std::error_code ec; if(!std::filesystem::exists(backup,ec)&&!writeFileAtomic(backup,img)){ say("could not save the backup; nothing was changed"); return false; }
    if(!writeFileAtomic(file,work)){ say("could not write the patched file; the original is untouched"); return false; }
    say("patched; backup saved"); return true;
}
bool restoreFile(const std::filesystem::path& file,const std::filesystem::path& backup,std::string* msg){
    std::string b; if(!readAll(backup,b)){ if(msg) *msg="no backup found"; return false; } if(!writeFileAtomic(file,b)){ if(msg) *msg="could not write the restored file"; return false; } if(msg) *msg="restored from the backup"; return true;
}
}
