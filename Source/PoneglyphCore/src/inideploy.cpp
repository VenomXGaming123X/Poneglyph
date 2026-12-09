#include "poneglyph/inideploy.hpp"
#include "poneglyph/ini.hpp"
#include "poneglyph/util.hpp"
#include <sstream>
namespace pg {
bool deployDefaultIni(const std::filesystem::path& p,const std::string& defaults){ std::error_code ec; if(std::filesystem::exists(p,ec)) return false; return writeFileAtomic(p,defaults); }
int mergeMissingIniKeys(const std::filesystem::path& p,const std::string& defaults){
    IniFile f; std::error_code ec; if(std::filesystem::exists(p,ec)&&!f.load(p)) return -1;
    std::istringstream is(defaults); std::string line,sec; int added=0;
    while(std::getline(is,line)){ while(!line.empty()&&(line.back()=='\r'||line.back()==' ')) line.pop_back(); size_t a=line.find_first_not_of(" \t"); if(a==std::string::npos) continue; line=line.substr(a); if(line[0]==';'||line[0]=='#') continue;
        if(line[0]=='['){ size_t e=line.find(']'); if(e!=std::string::npos) sec=line.substr(1,e-1); continue; }
        size_t eq=line.find('='); if(eq==std::string::npos||sec.empty()) continue; std::string k=line.substr(0,eq),v=line.substr(eq+1); while(!k.empty()&&k.back()==' ') k.pop_back(); while(!v.empty()&&v.front()==' ') v.erase(v.begin());
        if(!f.has(sec,k)){ f.set(sec,k,v); added++; } }
    if(added>0&&!f.save(p)) return -1; return added;
}
}
