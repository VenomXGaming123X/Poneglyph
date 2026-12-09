#include "pg_governance.h"
#include "poneglyph/util.hpp"
#include <vector>
namespace pgbrain {
const char* domainName(Domain d){ switch(d){ case Domain::Structure: return "Structure"; case Domain::Core: return "Core"; case Domain::UI: return "UI"; case Domain::Authority: return "Authority"; case Domain::Security: return "Security"; default: return "None"; } }
static bool hasAny(const std::string& s,const std::vector<const char*>& keys,std::string& hit){ for(const char* k:keys) if(s.find(k)!=std::string::npos){ hit=k; return true; } return false; }
Verdict classifyKnowledge(const std::string& text,const std::string& path){
    std::string s=pg::toLower(text+"\n"+path), hit; Verdict v;
    static const std::vector<const char*> security={"token","password","credential","secret","phrase","api key","private key","malware","sandbox","encrypt","dpapi","isolat","firewall","exploit"};
    static const std::vector<const char*> authority={"owner","permission","approve","approval","authority","merge right","sign-in","sign in","re-auth","admin right","privilege"};
    static const std::vector<const char*> core={"poneglyphcore","poneglyphengine","d3d9 proxy","pe parser","sha-256 verifier","zip reader","guardian","source/poneglyph"};
    static const std::vector<const char*> structure={"cmakelists","cmake","build pipeline","repository layout","module boundary","ipc","workflow file",".github"};
    static const std::vector<const char*> ui={"interface layout","side panel design","theme code","manager layout","poneglyphmanager"};
    if(hasAny(s,security,hit)) { v.domain=Domain::Security; }
    else if(hasAny(s,authority,hit)) { v.domain=Domain::Authority; }
    else if(hasAny(s,core,hit)) { v.domain=Domain::Core; }
    else if(hasAny(s,structure,hit)) { v.domain=Domain::Structure; }
    else if(hasAny(s,ui,hit)) { v.domain=Domain::UI; }
    if(v.domain!=Domain::None){ v.tier2=true; v.reason=std::string("touches the ")+domainName(v.domain)+" domain (\""+hit+"\"): locked until the Owner approves"; }
    else v.reason="Tier 1 knowledge (game profiles, ini layouts, offsets, troubleshooting): safe to learn";
    return v;
}
}
