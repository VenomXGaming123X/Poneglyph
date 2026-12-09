#include "pg_learner.h"
#include "pg_governance.h"
#include "poneglyph/sanitize.hpp"
#include "poneglyph/util.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <sstream>
namespace pgbrain {
namespace fs=std::filesystem;
const char* gateName(Gate g){ switch(g){ case Gate::Accepted: return "accepted"; case Gate::Quarantined: return "quarantined (waits for the Owner)"; case Gate::RejectedSecret: return "rejected (looks like a secret)"; case Gate::RejectedEmpty: return "rejected (empty)"; case Gate::NotAllowed: return "not recorded (learning is off)"; default: return "write failed"; } }
static std::string jsonEscape(const std::string& s){
    std::string o; for(unsigned char c:s){ switch(c){ case '"': o+="\\\""; break; case '\\': o+="\\\\"; break; case '\n': o+="\\n"; break; case '\r': o+="\\r"; break; case '\t': o+="\\t"; break;
        default: if(c<0x20){ char b[8]; std::snprintf(b,sizeof b,"\\u%04x",(unsigned)c); o+=b; } else o.push_back((char)c); } } return o; }
static size_t countLines(const fs::path& p){ std::ifstream f(p,std::ios::binary); size_t n=0; std::string line; while(std::getline(f,line)) if(!line.empty()) n++; return n; }
Learner::Learner(const fs::path& brainDir):dir_(brainDir){}
size_t Learner::bufferedCount() const { return countLines(dir_/"training_buffer.jsonl"); }
size_t Learner::quarantinedCount() const { return countLines(dir_/"quarantine.jsonl"); }
Gate Learner::submit(const Sample& in,const ObserverPolicy& policy,const std::vector<std::string>& extraNames){
    if(!policy.userEnabled||!policy.brainConfirmed) return Gate::NotAllowed;
    if(pg::looksLikeSecretPhrase(in.prompt)||pg::looksLikeSecretPhrase(in.toolResult)||pg::looksLikeSecretPhrase(in.answer)) return Gate::RejectedSecret;
    Sample s; s.prompt=pg::sanitizeText(in.prompt,extraNames); s.toolResult=pg::sanitizeText(in.toolResult,extraNames); s.answer=pg::sanitizeText(in.answer,extraNames);
    if(s.prompt.empty()||s.answer.empty()) return Gate::RejectedEmpty;
    Verdict v=classifyKnowledge(s.prompt+"\n"+s.toolResult+"\n"+s.answer);
    std::string line="{\"prompt\":\""+jsonEscape(s.prompt)+"\",\"tool\":\""+jsonEscape(s.toolResult)+"\",\"answer\":\""+jsonEscape(s.answer)+"\",\"domain\":\""+domainName(v.domain)+"\"}\n";
    std::error_code ec; fs::create_directories(dir_,ec);
    std::ofstream f(dir_/(v.tier2?"quarantine.jsonl":"training_buffer.jsonl"),std::ios::binary|std::ios::app);
    if(!f) return Gate::WriteFailed; f.write(line.data(),(std::streamsize)line.size()); f.flush(); if(!f) return Gate::WriteFailed;
    return v.tier2?Gate::Quarantined:Gate::Accepted;
}
bool canTrainNow(const TrainState& st){ if(st.gameRunning||st.userChatting) return false; return st.pcIdle||st.ownerClickedTrain; }
std::vector<CheckpointStore::Entry> CheckpointStore::readRegistry() const{
    std::vector<Entry> out; std::ifstream f(dir_/"checkpoints.txt"); std::string line;
    while(std::getline(f,line)){ std::istringstream is(line); int v=0; double l=0; if(is>>v>>l) out.push_back(Entry{v,l}); }
    return out;
}
int CheckpointStore::bestVersion() const{ auto reg=readRegistry(); int bv=0; double bl=1e300; for(const auto& e:reg) if(e.loss<=bl){ bl=e.loss; bv=e.version; } return bv; }
bool CheckpointStore::loadBest(std::string& blob) const{
    int v=bestVersion(); if(v<=0) return false; std::ifstream f(dir_/("poneglyph_model_v"+std::to_string(v)+".pgbrain"),std::ios::binary); if(!f) return false;
    blob.assign((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); return true;
}
CommitResult CheckpointStore::commit(const std::string& blob,double loss){
    CommitResult r; auto reg=readRegistry(); double best=1e300; int last=0; for(const auto& e:reg){ if(e.loss<best) best=e.loss; if(e.version>last) last=e.version; }
    if(!reg.empty()&&loss>best*(1.0+tol_)){ r.version=bestVersion(); r.message="rolled back: the new checkpoint is worse, the previous best is kept"; return r; }
    int v=last+1; std::error_code ec; fs::create_directories(dir_,ec);
    if(!pg::writeFileAtomic(dir_/("poneglyph_model_v"+std::to_string(v)+".pgbrain"),blob)){ r.message="could not write the checkpoint"; return r; }
    std::string regText; for(const auto& e:reg){ char b[64]; std::snprintf(b,sizeof b,"%d %.8f\n",e.version,e.loss); regText+=b; }
    char nb[64]; std::snprintf(nb,sizeof nb,"%d %.8f\n",v,loss); regText+=nb;
    if(!pg::writeFileAtomic(dir_/"checkpoints.txt",regText)){ r.message="could not update the checkpoint list"; return r; }
    r.saved=true; r.version=v; r.message="saved checkpoint v"+std::to_string(v); return r;
}
}
