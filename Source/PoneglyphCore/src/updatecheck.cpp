#include "poneglyph/updatecheck.hpp"
#include "poneglyph/json.hpp"
#include <cstdlib>
namespace pg {
static void split(const std::string& v,std::vector<long>& nums,bool& pre){
    nums.clear(); pre=false; size_t i=0; while(i<v.size()){ if(v[i]>='0'&&v[i]<='9'){ long n=0; while(i<v.size()&&v[i]>='0'&&v[i]<='9'){ n=n*10+(v[i]-'0'); i++; } nums.push_back(n); if(i<v.size()&&v[i]=='.') i++; else break; } else break; }
    if(i<v.size()) pre=true;
}
int compareVersions(const std::string& a,const std::string& b){
    std::vector<long> x,y; bool px=false,py=false; split(a,x,px); split(b,y,py); size_t n=std::max(x.size(),y.size());
    for(size_t i=0;i<n;i++){ long p=i<x.size()?x[i]:0, q=i<y.size()?y[i]:0; if(p!=q) return p<q?-1:1; }
    if(px==py) return 0; return px?-1:1;
}
bool parseReleaseManifest(const std::string& text,std::vector<Release>& out,std::string* error){
    Json j; if(!parseJson(text,j,error)) return false; if(j.type!=Json::Obj){ if(error) *error="the manifest must be a JSON object"; return false; }
    const Json* rel=j.get("releases"); if(!rel||rel->type!=Json::Arr){ if(error) *error="the manifest has no releases list"; return false; }
    std::vector<std::string> pulled; if(const Json* p=j.get("pulled")) if(p->type==Json::Arr) for(const auto& x:p->a) if(x.type==Json::Str) pulled.push_back(x.s);
    std::vector<Release> res;
    for(const auto& r:rel->a){ if(r.type!=Json::Obj) continue; Release e; e.version=r.str("version"); e.url=r.str("url"); e.sha256=r.str("sha256"); if(const Json* pj=r.get("pulled")) e.pulled=(pj->type==Json::Bool&&pj->b);
        for(const auto& pv:pulled) if(pv==e.version) e.pulled=true; if(!e.version.empty()) res.push_back(e); }
    out=res; return true;
}
const Release* chooseUpdate(const std::vector<Release>& rs,const std::string& cur){
    const Release* best=nullptr;
    for(const auto& r:rs){ if(r.pulled||r.url.compare(0,8,"https://")!=0||r.sha256.size()!=64) continue; if(compareVersions(r.version,cur)<=0) continue; if(!best||compareVersions(r.version,best->version)>0) best=&r; }
    return best;
}
}
