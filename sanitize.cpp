#include "poneglyph/sanitize.hpp"
#include <regex>
#include <algorithm>
#include <cctype>
namespace pg {
static std::string lowerStr(std::string s){ std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){ return (char)std::tolower(c); }); return s; }
static std::string replaceNoCase(const std::string& s,const std::string& needle,const std::string& with){
    if(needle.size()<3) return s;
    std::string low=lowerStr(s), n=lowerStr(needle), out; size_t pos=0;
    for(;;){ size_t f=low.find(n,pos); if(f==std::string::npos){ out+=s.substr(pos); break; } out+=s.substr(pos,f-pos); out+=with; pos=f+n.size(); }
    return out;
}
std::string sanitizeText(const std::string& in,const std::vector<std::string>& extraNames){
    static const std::regex ghToken("(ghp|gho|ghu|ghs|ghr)_[A-Za-z0-9]{20,}");
    static const std::regex ghPat("github_pat_[A-Za-z0-9_]{20,}");
    static const std::regex awsKey("AKIA[0-9A-Z]{16}");
    static const std::regex bearer("Bearer[ \\t]+[A-Za-z0-9._\\-]{16,}",std::regex::icase);
    static const std::regex secretKv("(password|passwd|pwd|token|secret|api[_-]?key)[ \\t]*[:=][ \\t]*[^\\s\"']+",std::regex::icase);
    static const std::regex drivePath("[A-Za-z]:\\\\(?:[^\\\\/:*?\"<>|\\r\\n]+\\\\)*");
    static const std::regex unixHome("(/(?:home|Users)/)[^/\\s\"']+");
    static const std::regex ipv4("\\b(?:[0-9]{1,3}\\.){3}[0-9]{1,3}\\b");
    static const std::regex ipv6("\\b(?:[0-9A-Fa-f]{1,4}:){4,7}[0-9A-Fa-f]{1,4}\\b");
    static const std::regex email("[A-Za-z0-9._%+\\-]+@[A-Za-z0-9.\\-]+\\.[A-Za-z]{2,}");
    std::string s=in;
    s=std::regex_replace(s,ghToken,"<redacted>");
    s=std::regex_replace(s,ghPat,"<redacted>");
    s=std::regex_replace(s,awsKey,"<redacted>");
    s=std::regex_replace(s,bearer,"Bearer <redacted>");
    s=std::regex_replace(s,secretKv,"$1=<redacted>");
    s=std::regex_replace(s,drivePath,"<path>\\");
    s=std::regex_replace(s,unixHome,"$1<user>");
    s=std::regex_replace(s,email,"<email>");
    s=std::regex_replace(s,ipv6,"<ip>");
    s=std::regex_replace(s,ipv4,"<ip>");
    for(const auto& n:extraNames) s=replaceNoCase(s,n,"<user>");
    return s;
}
static bool plainWord(const std::string& t){ if(t.size()<3||t.size()>8) return false; for(unsigned char c:t) if(c<'a'||c>'z') return false; return true; }
bool looksLikeSecretPhrase(const std::string& text){
    std::string low=lowerStr(text); std::vector<std::string> tok; std::string cur;
    for(unsigned char c:low){ if(std::isalnum(c)) cur.push_back((char)c); else { if(!cur.empty()){ tok.push_back(cur); cur.clear(); } } }
    if(!cur.empty()) tok.push_back(cur);
    for(size_t i=0;i+1<tok.size();i++){
        if(tok[i]!="1") continue; size_t j=i; bool ok=true;
        for(int n=1;n<=12;n++){ if(j+1>=tok.size()||tok[j]!=std::to_string(n)||!plainWord(tok[j+1])){ ok=false; break; } j+=2; }
        if(ok) return true;
    }
    bool cue=low.find("secret phrase")!=std::string::npos||low.find("seed phrase")!=std::string::npos||low.find("recovery phrase")!=std::string::npos||low.find("mnemonic")!=std::string::npos||low.find("12-word")!=std::string::npos||low.find("12 word")!=std::string::npos;
    if(cue){ int run=0; for(const auto& t:tok){ if(plainWord(t)){ if(++run>=12) return true; } else run=0; } }
    return false;
}
}
