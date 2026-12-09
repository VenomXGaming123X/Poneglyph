// Poneglyph - language files (JSON). A missing key falls back to the built-in English text.
#pragma once
#include <filesystem>
#include <map>
#include <string>
namespace pg {
class Translator {
public:
    bool loadText(const std::string& jsonText,std::string* error=nullptr);                 // nested objects become "menu.home" style keys
    bool loadFile(const std::filesystem::path& file,std::string* error=nullptr);
    std::string tr(const std::string& key,const std::string& fallback) const;
    size_t size() const { return m_.size(); }
    void clear(){ m_.clear(); }
private:
    std::map<std::string,std::string> m_;
};
}
