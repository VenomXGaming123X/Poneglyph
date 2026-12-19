#include "poneglyph/translator.hpp"
#include "poneglyph/json.hpp"
#include <fstream>
#include <iterator>
namespace pg {
static void flatten(const Json& j,const std::string& prefix,std::map<std::string,std::string>& out){
    if(j.type==Json::Str){ out[prefix]=j.s; return; }
    if(j.type==Json::Obj) for(const auto& kv:j.o) flatten(kv.second,prefix.empty()?kv.first:prefix+"."+kv.first,out);
}
bool Translator::loadText(const std::string& text,std::string* error){
    Json j; if(!parseJson(text,j,error)) return false; if(j.type!=Json::Obj){ if(error) *error="a language file must be a JSON object"; return false; }
    std::map<std::string,std::string> m; flatten(j,std::string(),m); m_=m; return true;
}
bool Translator::loadFile(const std::filesystem::path& file,std::string* error){
    std::ifstream f(file,std::ios::binary); if(!f){ if(error) *error="cannot open the language file"; return false; }
    std::string t((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); if(t.size()>=3&&(unsigned char)t[0]==0xEF&&(unsigned char)t[1]==0xBB&&(unsigned char)t[2]==0xBF) t.erase(0,3);
    return loadText(t,error);
}
std::string Translator::tr(const std::string& key,const std::string& fallback) const { auto it=m_.find(key); return it==m_.end()||it->second.empty()?fallback:it->second; }
}
