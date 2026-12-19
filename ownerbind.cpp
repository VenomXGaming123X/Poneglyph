#include "poneglyph/ownerbind.hpp"
#include "poneglyph/sha256.hpp"
#include "poneglyph/util.hpp"
#include <cstdlib>
namespace pg {
static std::string hexOf(const std::string& raw){ static const char* d="0123456789abcdef"; std::string o; for(unsigned char c:raw){ o+=d[c>>4]; o+=d[c&15]; } return o; }
static std::string unhex(const std::string& h){ std::string o; for(size_t i=0;i+1<h.size();i+=2) o.push_back((char)std::strtol(h.substr(i,2).c_str(),nullptr,16)); return o; }
std::vector<std::string> normalizePhrase(const std::vector<std::string>& in){
    std::vector<std::string> out; for(const auto& w:in){ std::string t=toLower(w); size_t a=t.find_first_not_of(" \t\r\n"); size_t b=t.find_last_not_of(" \t\r\n"); out.push_back(a==std::string::npos?std::string():t.substr(a,b-a+1)); } return out; }
bool phraseWordsValid(const std::vector<std::string>& words,std::string* why){
    auto n=normalizePhrase(words); if(n.size()!=12){ if(why) *why="the phrase must have exactly 12 words"; return false; }
    for(const auto& w:n){ if(w.size()<3||w.size()>12){ if(why) *why="each word must be 3 to 12 letters"; return false; } for(unsigned char c:w) if(c<'a'||c>'z'){ if(why) *why="words may only use the letters a-z"; return false; } }
    return true;
}
static std::string checkValue(const std::vector<std::string>& words,const std::string& salt,int iterations){
    auto n=normalizePhrase(words); std::string payload=salt; for(size_t i=0;i<n.size();i++) payload+=std::to_string(i+1)+":"+n[i]+"\n";
    std::string v=Sha256::ofBuffer(payload.data(),payload.size()); for(int i=0;i<iterations;i++){ std::string x=v+salt; v=Sha256::ofBuffer(x.data(),x.size()); } return v;
}
std::string makeOwnerBinding(const std::vector<std::string>& words,const std::string& salt,int iterations){
    if(!phraseWordsValid(words)||salt.size()<8||iterations<1000||iterations>2000000) return std::string();
    return "PGBIND1:"+std::to_string(iterations)+":"+hexOf(salt)+":"+checkValue(words,salt,iterations);
}
bool checkOwnerBinding(const std::string& rec,const std::vector<std::string>& words){
    if(rec.compare(0,8,"PGBIND1:")!=0||!phraseWordsValid(words)) return false;
    size_t a=rec.find(':',8); if(a==std::string::npos) return false; size_t b=rec.find(':',a+1); if(b==std::string::npos) return false;
    int iterations=std::atoi(rec.substr(8,a-8).c_str()); if(iterations<1000||iterations>2000000) return false; std::string salt=unhex(rec.substr(a+1,b-a-1)); std::string want=rec.substr(b+1); while(!want.empty()&&(want.back()=='\n'||want.back()=='\r')) want.pop_back();
    if(salt.size()<8) return false; std::string got=checkValue(words,salt,iterations); if(got.size()!=want.size()) return false; unsigned diff=0; for(size_t i=0;i<got.size();i++) diff|=(unsigned)(got[i]^want[i]); return diff==0;
}
}
