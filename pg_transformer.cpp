#include "pg_transformer.h"
#include "poneglyph/sha256.hpp"
#include "poneglyph/util.hpp"
#include <fstream>
#include <iterator>
namespace pgbrain {
static void put32(std::string& b,uint32_t v){ for(int i=0;i<4;i++) b.push_back((char)((v>>(8*i))&0xFF)); }
static uint32_t get32(const std::string& b,size_t o){ uint32_t v=0; for(int i=0;i<4;i++) v|=((uint32_t)(unsigned char)b[o+i])<<(8*i); return v; }
static std::string hexToRaw(const std::string& hex){ std::string raw; for(size_t i=0;i+1<hex.size();i+=2) raw.push_back((char)std::stoi(hex.substr(i,2),nullptr,16)); return raw; }
std::vector<std::vector<int>> windowsFromTokens(const std::vector<int>& tokens,int ctx,int stride){
    std::vector<std::vector<int>> out; if(ctx<2||stride<1) return out;
    for(size_t s=0;s+2<=tokens.size();s+=(size_t)stride){ size_t e=std::min(tokens.size(),s+(size_t)ctx); if(e-s>=2) out.push_back(std::vector<int>(tokens.begin()+(long)s,tokens.begin()+(long)e)); if(e==tokens.size()) break; }
    return out;
}
double evalLoss(GPT<float>& m,const std::vector<std::vector<int>>& seqs){ if(seqs.empty()) return 0; double t=0; for(const auto& s:seqs) t+=m.loss(s,false); return t/(double)seqs.size(); }
TrainReport trainModel(GPT<float>& m,Adam& opt,const std::vector<std::vector<int>>& train,const std::vector<std::vector<int>>& val,const TrainOptions& o){
    TrainReport r; if(train.empty()) return r; Rng rng(o.seed); r.firstLoss=-1;
    for(int step=0;step<o.steps;step++){
        m.zeroGrad(); double loss=0;
        for(int b=0;b<o.batch;b++){ const auto& s=train[(size_t)(rng.next()%train.size())]; loss+=m.loss(s,true); }
        loss/=o.batch; for(auto& x:m.g) x/=(float)o.batch;
        double nrm=0; for(float x:m.g) nrm+=(double)x*x; nrm=std::sqrt(nrm); if(o.clip>0&&nrm>o.clip){ float k=(float)(o.clip/nrm); for(auto& x:m.g) x*=k; }
        opt.step(m.p,m.g,o.lr,o.wd); if(r.firstLoss<0) r.firstLoss=loss; r.lastLoss=loss; r.steps++;
    }
    r.valLoss=val.empty()?r.lastLoss:evalLoss(m,val); return r;
}
std::vector<int> generate(GPT<float>& m,std::vector<int> ids,int maxNew,float temperature,int topK,uint64_t seed,int eosId){
    Rng rng(seed); std::vector<float> z;
    for(int i=0;i<maxNew;i++){
        std::vector<int> win=ids; if((int)win.size()>m.cfg.ctx) win.erase(win.begin(),win.end()-m.cfg.ctx);
        m.nextLogits(win,z); int pick=0;
        if(temperature<=0.0f){ for(int v=1;v<(int)z.size();v++) if(z[v]>z[pick]) pick=v; }
        else { std::vector<int> idx(z.size()); for(size_t v=0;v<idx.size();v++) idx[v]=(int)v; if(topK>0&&topK<(int)idx.size()){ std::partial_sort(idx.begin(),idx.begin()+topK,idx.end(),[&](int a,int b){ return z[a]>z[b]||(z[a]==z[b]&&a<b); }); idx.resize((size_t)topK); }
            float mx=-1e30f; for(int v:idx) mx=std::max(mx,z[v]); std::vector<double> pr; double sum=0; for(int v:idx){ double e=std::exp((double)(z[v]-mx)/temperature); pr.push_back(e); sum+=e; }
            double u=rng.uni()*sum, acc=0; pick=idx.back(); for(size_t k=0;k<idx.size();k++){ acc+=pr[k]; if(u<=acc){ pick=idx[k]; break; } } }
        ids.push_back(pick); if(pick==eosId) break;
    }
    return ids;
}
std::string serializeModel(const GPT<float>& m){
    std::string b("PGBRN001",8); put32(b,(uint32_t)m.cfg.vocab); put32(b,(uint32_t)m.cfg.dModel); put32(b,(uint32_t)m.cfg.layers); put32(b,(uint32_t)m.cfg.heads); put32(b,(uint32_t)m.cfg.ctx); put32(b,(uint32_t)m.p.size());
    b.append(reinterpret_cast<const char*>(m.p.data()),m.p.size()*sizeof(float));
    b+=hexToRaw(pg::Sha256::ofBuffer(b.data(),b.size())); return b;
}
bool saveModel(const GPT<float>& m,const std::filesystem::path& file){ return pg::writeFileAtomic(file,serializeModel(m)); }
static bool parseBlob(const std::string& b,std::string* error,Config& cfg,uint32_t& count){
    auto fail=[&](const char* m){ if(error) *error=m; return false; };
    if(b.size()<8+24+32||b.compare(0,8,"PGBRN001")!=0) return fail("not a Poneglyph model file");
    if(hexToRaw(pg::Sha256::ofBuffer(b.data(),b.size()-32))!=b.substr(b.size()-32)) return fail("model file failed its SHA-256 check");
    cfg.vocab=(int)get32(b,8); cfg.dModel=(int)get32(b,12); cfg.layers=(int)get32(b,16); cfg.heads=(int)get32(b,20); cfg.ctx=(int)get32(b,24); count=get32(b,28);
    if(b.size()!=8+24+(size_t)count*sizeof(float)+32) return fail("model file has the wrong size");
    return true;
}
static bool readFile(const std::filesystem::path& file,std::string& b,std::string* error){ std::ifstream f(file,std::ios::binary); if(!f){ if(error) *error="cannot open the model file"; return false; } b.assign((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); return true; }
bool readModelConfigBlob(const std::string& blob,Config& cfg,std::string* error){ uint32_t c=0; return parseBlob(blob,error,cfg,c); }
bool readModelConfig(const std::filesystem::path& file,Config& cfg,std::string* error){ std::string b; if(!readFile(file,b,error)) return false; return readModelConfigBlob(b,cfg,error); }
bool deserializeModel(GPT<float>& m,const std::string& b,std::string* error){
    Config cfg; uint32_t count=0; if(!parseBlob(b,error,cfg,count)) return false;
    if(cfg.vocab!=m.cfg.vocab||cfg.dModel!=m.cfg.dModel||cfg.layers!=m.cfg.layers||cfg.heads!=m.cfg.heads||cfg.ctx!=m.cfg.ctx||count!=m.p.size()){ if(error) *error="the model file was made for a different network size"; return false; }
    std::memcpy(m.p.data(),b.data()+32,(size_t)count*sizeof(float)); return true;
}
bool loadModel(GPT<float>& m,const std::filesystem::path& file,std::string* error){ std::string b; if(!readFile(file,b,error)) return false; return deserializeModel(m,b,error); }
}
