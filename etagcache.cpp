#include "poneglyph/etagcache.hpp"
#include "poneglyph/json.hpp"
#include "poneglyph/sha256.hpp"
#include "poneglyph/util.hpp"
#include <fstream>
#include <iterator>
namespace pg {
std::filesystem::path EtagCache::bodyFile(const std::string& url) const { return dir_/(Sha256::ofBuffer(url.data(),url.size()).substr(0,32)+".body"); }
bool EtagCache::load(){
    etags_.clear(); std::ifstream f(dir_/"etags.json",std::ios::binary); if(!f) return true; std::string t((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>());
    Json j; if(!parseJson(t,j)||j.type!=Json::Obj) return false; for(const auto& kv:j.o) if(kv.second.type==Json::Str) etags_[kv.first]=kv.second.s; return true;
}
bool EtagCache::save() const {
    std::string t="{"; bool first=true; for(const auto& kv:etags_){ if(!first) t+=","; first=false; t+=jsonQuote(kv.first)+":"+jsonQuote(kv.second); } t+="}\n"; return writeFileAtomic(dir_/"etags.json",t);
}
std::string EtagCache::etagFor(const std::string& url) const { auto it=etags_.find(url); return it==etags_.end()?std::string():it->second; }
bool EtagCache::bodyFor(const std::string& url,std::string& body) const { if(!etags_.count(url)) return false; std::ifstream f(bodyFile(url),std::ios::binary); if(!f) return false; body.assign((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); return true; }
void EtagCache::store(const std::string& url,const std::string& etag,const std::string& body){ if(etag.empty()) return; if(writeFileAtomic(bodyFile(url),body)){ etags_[url]=etag; save(); } }
std::string EtagCache::conditionalHeader(const std::string& url) const { std::string e=etagFor(url); std::string b; if(e.empty()||!bodyFor(url,b)) return std::string(); return "If-None-Match: "+e; }
bool EtagCache::resolve(const std::string& url,int status,const std::string& newEtag,const std::string& newBody,std::string& out){
    if(status==200){ store(url,newEtag,newBody); out=newBody; return true; }
    if(status==304) return bodyFor(url,out);
    return false;
}
}
