// Poneglyph - small, strict JSON reader (used by language files, update manifests and the update cache).
#pragma once
#include <string>
#include <utility>
#include <vector>
namespace pg {
struct Json {
    enum Type { Null, Bool, Num, Str, Arr, Obj };
    Type type=Null; bool b=false; double n=0; std::string s; std::vector<Json> a; std::vector<std::pair<std::string,Json>> o;
    const Json* get(const std::string& key) const;
    std::string str(const std::string& key,const std::string& def=std::string()) const;
};
bool parseJson(const std::string& text,Json& out,std::string* error=nullptr);   // depth limit 64, size limit 8 MB, no trailing text
std::string jsonQuote(const std::string& s);                                    // quoted + escaped
}
