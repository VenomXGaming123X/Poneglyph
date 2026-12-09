// PoneglyphBrain - five-domain governance filter. Decides which knowledge may be learned automatically.
#pragma once
#include <string>
namespace pgbrain {
enum class Domain { None, Structure, Core, UI, Authority, Security };
struct Verdict { Domain domain=Domain::None; bool tier2=false; std::string reason; };   // tier2 = locked until the Owner approves
const char* domainName(Domain d);
Verdict classifyKnowledge(const std::string& text,const std::string& path=std::string());
}
