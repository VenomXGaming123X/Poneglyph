#include "pg_retrieval.h"
#include "poneglyph/util.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <vector>
namespace pgbrain {
namespace fs=std::filesystem;
static const std::set<std::string>& stop(){ static const std::set<std::string> s={"the","and","for","are","was","you","your","with","that","this","what","how","does","can","from","have","has","not","but","all","any","into","when","where","which","will","would","should","could","about","there","their","them","then","than","its","our","out","use","using","get","got","set"}; return s; }
static std::vector<std::string> words(const std::string& t){ std::vector<std::string> out; std::string cur; for(unsigned char c:t){ if(std::isalnum(c)) cur.push_back((char)std::tolower(c)); else { if(cur.size()>=3&&!stop().count(cur)) out.push_back(cur); cur.clear(); } } if(cur.size()>=3&&!stop().count(cur)) out.push_back(cur); return out; }
struct Para { std::string text, file; std::map<std::string,int> tf; int len=0; };
std::string answerFromKnowledge(const std::string& question,const fs::path& dir){
    std::vector<Para> ps; std::error_code ec; size_t budget=2u*1024u*1024u;
    for(fs::directory_iterator it(dir,ec),end; !ec&&it!=end; it.increment(ec)){ if(!it->is_regular_file(ec)) continue; std::string e=pg::toLower(it->path().extension().string()); if(e!=".txt"&&e!=".md") continue;
        std::ifstream f(it->path(),std::ios::binary); std::string t((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); if(t.size()>budget) continue; budget-=t.size();
        size_t pos=0; while(pos<t.size()){ size_t e2=t.find("\n\n",pos); std::string chunk=t.substr(pos,e2==std::string::npos?std::string::npos:e2-pos); pos=e2==std::string::npos?t.size():e2+2;
            while(!chunk.empty()&&(chunk.back()=='\n'||chunk.back()=='\r'||chunk.back()==' ')) chunk.pop_back(); size_t a=chunk.find_first_not_of("\r\n "); if(a==std::string::npos) continue; chunk=chunk.substr(a); if(chunk.size()<40) continue;
            Para p; p.text=chunk; p.file=it->path().filename().string(); for(const auto& w:words(chunk)){ p.tf[w]++; p.len++; } ps.push_back(std::move(p)); } }
    if(ps.empty()) return std::string(); auto q=words(question); std::set<std::string> qs(q.begin(),q.end()); if(qs.empty()) return std::string();
    std::map<std::string,int> df; for(const auto& p:ps) for(const auto& kv:p.tf) df[kv.first]++;
    double best=0; size_t bi=0; int bestMatch=0; double N=(double)ps.size();
    for(size_t i=0;i<ps.size();i++){ double s=0; int m=0; for(const auto& w:qs){ auto it=ps[i].tf.find(w); if(it==ps[i].tf.end()) continue; m++; double idf=std::log(1.0+N/(1.0+(double)df[w])); s+=idf*((double)it->second*2.2)/((double)it->second+1.2*(0.25+0.75*(double)ps[i].len/60.0)); }
        if(s>best){ best=s; bi=i; bestMatch=m; } }
    int need=qs.size()>=3?2:1; if(bestMatch<need||best<0.9) return std::string();
    std::string t=ps[bi].text; if(t.size()>700){ t=t.substr(0,700); size_t sp=t.find_last_of(" \n"); if(sp!=std::string::npos&&sp>400) t=t.substr(0,sp); t+=" ..."; }
    return t+"\n(from "+ps[bi].file+")";
}
}
