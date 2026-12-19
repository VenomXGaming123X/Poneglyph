#include "poneglyph/steam.hpp"
#include <fstream>
#include <iterator>
namespace pg {
namespace fs=std::filesystem;
static std::vector<std::string> quotedParts(const std::string& line){ std::vector<std::string> out; size_t i=0; while(i<line.size()){ if(line[i]=='"'){ std::string s; i++; while(i<line.size()&&line[i]!='"'){ if(line[i]=='\\'&&i+1<line.size()){ s+=line[i+1]; i+=2; } else s+=line[i++]; } out.push_back(s); i++; } else i++; } return out; }
std::vector<fs::path> parseSteamLibraries(const std::string& vdf){
    std::vector<fs::path> out; size_t pos=0; while(pos<vdf.size()){ size_t e=vdf.find('\n',pos); std::string line=vdf.substr(pos,e==std::string::npos?std::string::npos:e-pos); pos=e==std::string::npos?vdf.size():e+1;
        auto q=quotedParts(line); if(q.size()>=2&&q[0]=="path"&&!q[1].empty()) out.push_back(fs::path(q[1])); }
    return out;
}
std::string parseSteamInstallDir(const std::string& acf){
    size_t pos=0; while(pos<acf.size()){ size_t e=acf.find('\n',pos); std::string line=acf.substr(pos,e==std::string::npos?std::string::npos:e-pos); pos=e==std::string::npos?acf.size():e+1; auto q=quotedParts(line); if(q.size()>=2&&q[0]=="installdir") return q[1]; }
    return std::string();
}
fs::path findSteamGame(const std::vector<fs::path>& libs,const std::string& appId){
    std::error_code ec; for(const auto& lib:libs){ fs::path mf=lib/"steamapps"/("appmanifest_"+appId+".acf"); std::ifstream f(mf,std::ios::binary); if(!f) continue; std::string t((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>());
        std::string dir=parseSteamInstallDir(t); if(dir.empty()||dir.find("..")!=std::string::npos||dir.find_first_of("\\/")!=std::string::npos) continue; fs::path g=lib/"steamapps"/"common"/dir; if(fs::is_directory(g,ec)) return g; }
    return fs::path();
}
std::string steamAppIdFor(const std::string& id){ if(id=="ffxiii") return "292120"; if(id=="ffxiii2") return "292140"; if(id=="lr13") return "345350"; return std::string(); }
}
