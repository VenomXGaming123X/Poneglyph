#include "pg_tokenizer.h"
#include "poneglyph/sha256.hpp"
#include "poneglyph/util.hpp"
#include <climits>
#include <cctype>
#include <iterator>
#include <string>
#include <cstring>
#include <fstream>
namespace pgbrain {
static int charClass(unsigned char c){ if(c>=128) return 1; if(std::isalpha(c)) return 1; if(std::isdigit(c)) return 2; if(std::isspace(c)) return 3; return 4; }
static std::vector<std::string> splitWords(const std::string& t){
    std::vector<std::string> out; size_t i=0,n=t.size();
    while(i<n){
        size_t s=i; unsigned char c=(unsigned char)t[i];
        if(c==' '&&i+1<n){ unsigned char d=(unsigned char)t[i+1]; int k=charClass(d); if(k!=3){ i++; c=d; } }
        int k=charClass(c);
        if(k==3){ while(i<n&&charClass((unsigned char)t[i])==3) i++; if(i==s) i++; }
        else { while(i<n&&charClass((unsigned char)t[i])==k) i++; }
        out.push_back(t.substr(s,i-s));
    }
    return out;
}
static void put32(std::string& b,uint32_t v){ for(int i=0;i<4;i++) b.push_back((char)((v>>(8*i))&0xFF)); }
static uint32_t get32(const std::string& b,size_t o){ uint32_t v=0; for(int i=0;i<4;i++) v|=((uint32_t)(unsigned char)b[o+i])<<(8*i); return v; }
static std::string hexToRaw(const std::string& hex){ std::string raw; for(size_t i=0;i+1<hex.size();i+=2) raw.push_back((char)std::stoi(hex.substr(i,2),nullptr,16)); return raw; }

Tokenizer::Tokenizer(){ specials_={"<|pad|>","<|eos|>","<|poneglyph|>","<|sogeking|>","<|user|>","<|tool|>"}; rebuild(); }
void Tokenizer::rebuild(){
    vocab_.clear(); rank_.clear(); mergedId_.clear();
    for(int i=0;i<256;i++) vocab_.push_back(std::string(1,(char)i));
    for(const auto& s:specials_) vocab_.push_back(s);
    for(size_t i=0;i<merges_.size();i++){ int id=(int)vocab_.size(); vocab_.push_back(vocab_[merges_[i].first]+vocab_[merges_[i].second]); rank_[merges_[i]]=(int)i; mergedId_[merges_[i]]=id; }
}
int Tokenizer::specialId(const std::string& name) const { for(size_t k=0;k<specials_.size();k++) if(specials_[k]==name) return 256+(int)k; return -1; }
bool Tokenizer::train(const std::string& corpus,int vocabSize){
    merges_.clear(); rebuild();
    if(vocabSize<=(int)vocab_.size()) return true;
    std::map<std::string,long long> freq; for(const auto& w:splitWords(corpus)) freq[w]++;
    struct Word { std::vector<int> sym; long long f; };
    std::vector<Word> words; for(const auto& kv:freq){ Word w; w.f=kv.second; for(unsigned char c:kv.first) w.sym.push_back((int)c); words.push_back(std::move(w)); }
    while((int)vocab_.size()<vocabSize){
        std::map<std::pair<int,int>,long long> pc;
        for(const auto& w:words) for(size_t i=0;i+1<w.sym.size();i++) pc[std::make_pair(w.sym[i],w.sym[i+1])]+=w.f;
        std::pair<int,int> best(-1,-1); long long bc=1;
        for(const auto& kv:pc) if(kv.second>bc){ bc=kv.second; best=kv.first; }       // ascending keys: smallest pair wins a tie
        if(best.first<0) break;
        int id=(int)vocab_.size(); merges_.push_back(best); vocab_.push_back(vocab_[best.first]+vocab_[best.second]); rank_[best]=(int)merges_.size()-1; mergedId_[best]=id;
        for(auto& w:words){ std::vector<int> ns; ns.reserve(w.sym.size());
            for(size_t i=0;i<w.sym.size();){ if(i+1<w.sym.size()&&w.sym[i]==best.first&&w.sym[i+1]==best.second){ ns.push_back(id); i+=2; } else { ns.push_back(w.sym[i]); i++; } }
            w.sym.swap(ns); }
    }
    return true;
}
void Tokenizer::encodeChunk(const std::string& chunk,std::vector<int>& out) const{
    for(const auto& word:splitWords(chunk)){
        std::vector<int> sym; for(unsigned char c:word) sym.push_back((int)c);
        while(sym.size()>1){
            int bestRank=INT_MAX; std::pair<int,int> bp(-1,-1);
            for(size_t i=0;i+1<sym.size();i++){ auto it=rank_.find(std::make_pair(sym[i],sym[i+1])); if(it!=rank_.end()&&it->second<bestRank){ bestRank=it->second; bp=it->first; } }
            if(bestRank==INT_MAX) break;
            int id=mergedId_.at(bp); std::vector<int> ns;
            for(size_t i=0;i<sym.size();){ if(i+1<sym.size()&&sym[i]==bp.first&&sym[i+1]==bp.second){ ns.push_back(id); i+=2; } else { ns.push_back(sym[i]); i++; } }
            sym.swap(ns);
        }
        out.insert(out.end(),sym.begin(),sym.end());
    }
}
std::vector<int> Tokenizer::encode(const std::string& text) const{
    std::vector<int> out; size_t pos=0;
    while(pos<text.size()){
        size_t bestPos=std::string::npos, bestLen=0; int bestId=-1;
        for(size_t k=0;k<specials_.size();k++){ size_t f=text.find(specials_[k],pos); if(f!=std::string::npos&&(bestPos==std::string::npos||f<bestPos)){ bestPos=f; bestId=256+(int)k; bestLen=specials_[k].size(); } }
        size_t end=(bestPos==std::string::npos)?text.size():bestPos;
        if(end>pos) encodeChunk(text.substr(pos,end-pos),out);
        if(bestPos==std::string::npos) break;
        out.push_back(bestId); pos=bestPos+bestLen;
    }
    return out;
}
std::string Tokenizer::decode(const std::vector<int>& ids) const{ std::string s; for(int id:ids) if(id>=0&&id<(int)vocab_.size()) s+=vocab_[id]; return s; }
bool Tokenizer::save(const std::filesystem::path& file) const{
    std::string b("PGVOC001",8); put32(b,(uint32_t)specials_.size()); put32(b,(uint32_t)merges_.size());
    for(const auto& m:merges_){ put32(b,(uint32_t)m.first); put32(b,(uint32_t)m.second); }
    b+=hexToRaw(pg::Sha256::ofBuffer(b.data(),b.size()));
    return pg::writeFileAtomic(file,b);
}
bool Tokenizer::load(const std::filesystem::path& file,std::string* error){
    auto fail=[&](const char* m){ if(error) *error=m; return false; };
    std::ifstream f(file,std::ios::binary); if(!f) return fail("cannot open the vocabulary file");
    std::string b((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>());
    if(b.size()<8+8+32||b.compare(0,8,"PGVOC001")!=0) return fail("not a Poneglyph vocabulary file");
    std::string body=b.substr(0,b.size()-32), tail=b.substr(b.size()-32);
    if(hexToRaw(pg::Sha256::ofBuffer(body.data(),body.size()))!=tail) return fail("vocabulary file failed its SHA-256 check");
    uint32_t sp=get32(body,8), mc=get32(body,12);
    if(sp!=specials_.size()||body.size()!=16+(size_t)mc*8) return fail("vocabulary file has the wrong size");
    std::vector<std::pair<int,int>> merges; int limit=256+(int)sp;
    for(uint32_t i=0;i<mc;i++){ uint32_t a=get32(body,16+i*8), c=get32(body,20+i*8); if((int)a>=limit+(int)i||(int)c>=limit+(int)i) return fail("vocabulary file refers to an unknown token"); merges.push_back(std::make_pair((int)a,(int)c)); }
    merges_=merges; rebuild(); return true;
}
}
