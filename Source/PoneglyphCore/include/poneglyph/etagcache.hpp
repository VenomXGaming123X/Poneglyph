// Poneglyph - cache for update checks: send the saved ETag so an unchanged answer costs almost nothing.
#pragma once
#include <filesystem>
#include <map>
#include <string>
namespace pg {
class EtagCache {
public:
    explicit EtagCache(const std::filesystem::path& dir):dir_(dir){}
    bool load();
    bool save() const;
    std::string etagFor(const std::string& url) const;
    bool bodyFor(const std::string& url,std::string& body) const;
    void store(const std::string& url,const std::string& etag,const std::string& body);
    std::string conditionalHeader(const std::string& url) const;               // "If-None-Match: <etag>" or empty
    // Turns a server answer into the text to use: 200 stores and returns the new body, 304 returns the cached body, anything else fails.
    bool resolve(const std::string& url,int httpStatus,const std::string& newEtag,const std::string& newBody,std::string& bodyOut);
private:
    std::filesystem::path dir_; std::map<std::string,std::string> etags_;
    std::filesystem::path bodyFile(const std::string& url) const;
};
}
