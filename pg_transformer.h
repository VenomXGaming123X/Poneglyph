// PoneglyphBrain - nano GPT-style transformer written from scratch (no outside weights, no outside code).
// Pre-layer-norm decoder, causal multi-head attention, GELU MLP, tied input/output embedding, hand-written back-propagation.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <limits>
#include <string>
#include <vector>
namespace pgbrain {
struct Config { int vocab=0, dModel=64, layers=2, heads=4, ctx=64; int dFF() const { return 4*dModel; } };
struct Rng {   // small deterministic generator: identical numbers on every platform
    uint64_t s; explicit Rng(uint64_t seed):s(seed?seed:0x9E3779B97F4A7C15ull){}
    uint64_t next(){ s^=s<<13; s^=s>>7; s^=s<<17; return s; }
    double uni(){ return (double)(next()>>11)*(1.0/9007199254740992.0); }
    double normal(){ double u1=uni(); if(u1<1e-12) u1=1e-12; double u2=uni(); return std::sqrt(-2.0*std::log(u1))*std::cos(6.283185307179586*u2); }
};
template<typename R> class GPT {
public:
    Config cfg; std::vector<R> p, g;
    explicit GPT(const Config& c):cfg(c){ layout(); p.assign(total_,R(0)); g.assign(total_,R(0)); }
    size_t paramCount() const { return total_; }
    void zeroGrad(){ std::fill(g.begin(),g.end(),R(0)); }
    void init(uint64_t seed){
        Rng rng(seed); const size_t D=(size_t)cfg.dModel,F=(size_t)cfg.dFF(); R proj=(R)(0.02/std::sqrt(2.0*cfg.layers));
        std::fill(p.begin(),p.end(),R(0));
        for(size_t i=0;i<(size_t)cfg.vocab*D;i++) p[offTok_+i]=(R)(0.02*rng.normal());
        for(size_t i=0;i<(size_t)cfg.ctx*D;i++) p[offPos_+i]=(R)(0.01*rng.normal());
        for(const auto& o:lo_){
            for(size_t i=0;i<D;i++){ p[o.ln1g+i]=R(1); p[o.ln2g+i]=R(1); }
            for(size_t i=0;i<D*D;i++){ p[o.wq+i]=(R)(0.02*rng.normal()); p[o.wk+i]=(R)(0.02*rng.normal()); p[o.wv+i]=(R)(0.02*rng.normal()); p[o.wo+i]=(R)(proj*rng.normal()); }
            for(size_t i=0;i<D*F;i++) p[o.w1+i]=(R)(0.02*rng.normal());
            for(size_t i=0;i<F*D;i++) p[o.w2+i]=(R)(proj*rng.normal());
        }
        for(size_t i=0;i<D;i++) p[offLnfG_+i]=R(1);
    }
    // Average next-token cross-entropy over the sequence. When grad is true the gradients are ADDED to g.
    R loss(const std::vector<int>& ids,bool grad){
        const int n=(int)ids.size(); if(n<2||n>cfg.ctx) return R(0);
        Cache c; forward(ids,c); const int V=cfg.vocab,D=cfg.dModel,cnt=n-1; R total=0;
        std::vector<R> probs; if(grad) probs.assign((size_t)cnt*V,R(0));
        std::vector<R> z((size_t)V);
        for(int t=0;t<cnt;t++){
            const R* a=&c.af[(size_t)t*D]; R mx=-std::numeric_limits<R>::infinity();
            for(int v=0;v<V;v++){ const R* e=&p[offTok_+(size_t)v*D]; R s=0; for(int d=0;d<D;d++) s+=a[d]*e[d]; z[v]=s; if(s>mx) mx=s; }
            R sum=0; for(int v=0;v<V;v++){ z[v]=std::exp(z[v]-mx); sum+=z[v]; }
            int tgt=ids[t+1]; total+=-std::log(z[tgt]/sum+(R)1e-30);
            if(grad) for(int v=0;v<V;v++) probs[(size_t)t*V+v]=z[v]/sum;
        }
        total/=(R)cnt; if(!grad) return total;
        backward(ids,c,probs); return total;
    }
    // Scores for the token that comes after the last token of ids.
    void nextLogits(const std::vector<int>& ids,std::vector<R>& out){
        const int n=(int)ids.size(); out.assign((size_t)cfg.vocab,R(0)); if(n<1||n>cfg.ctx) return;
        Cache c; forward(ids,c); const int D=cfg.dModel; const R* a=&c.af[(size_t)(n-1)*D];
        for(int v=0;v<cfg.vocab;v++){ const R* e=&p[offTok_+(size_t)v*D]; R s=0; for(int d=0;d<D;d++) s+=a[d]*e[d]; out[v]=s; }
    }
private:
    struct LayerOff { size_t ln1g,ln1b,wq,bq,wk,bk,wv,bv,wo,bo,ln2g,ln2b,w1,b1,w2,b2; };
    struct LC { std::vector<R> xin,a1,m1,r1,q,k,v,P,ctx,xmid,a2,m2,r2,h1,g1; };
    struct Cache { std::vector<LC> lc; std::vector<R> xf,af,mf,rf; };
    size_t offTok_=0,offPos_=0,offLnfG_=0,offLnfB_=0,total_=0; std::vector<LayerOff> lo_;
    void layout(){
        const size_t D=(size_t)cfg.dModel,F=(size_t)cfg.dFF(),V=(size_t)cfg.vocab,T=(size_t)cfg.ctx; size_t o=0;
        offTok_=o; o+=V*D; offPos_=o; o+=T*D; lo_.clear();
        for(int l=0;l<cfg.layers;l++){ LayerOff a; a.ln1g=o;o+=D; a.ln1b=o;o+=D; a.wq=o;o+=D*D; a.bq=o;o+=D; a.wk=o;o+=D*D; a.bk=o;o+=D; a.wv=o;o+=D*D; a.bv=o;o+=D; a.wo=o;o+=D*D; a.bo=o;o+=D;
            a.ln2g=o;o+=D; a.ln2b=o;o+=D; a.w1=o;o+=D*F; a.b1=o;o+=F; a.w2=o;o+=F*D; a.b2=o;o+=D; lo_.push_back(a); }
        offLnfG_=o; o+=D; offLnfB_=o; o+=D; total_=o;
    }
    static R gelu(R x){ const R c=(R)0.7978845608028654; R t=std::tanh(c*(x+(R)0.044715*x*x*x)); return (R)0.5*x*(R(1)+t); }
    static R geluGrad(R x){ const R c=(R)0.7978845608028654; R t=std::tanh(c*(x+(R)0.044715*x*x*x)); return (R)0.5*(R(1)+t)+(R)0.5*x*(R(1)-t*t)*c*(R(1)+(R)3*(R)0.044715*x*x); }
    static void lnFwd(const R* x,const R* gam,const R* bet,R* y,R* mean,R* rstd,int n,int D){
        for(int i=0;i<n;i++){ const R* xi=x+(size_t)i*D; R m=0; for(int d=0;d<D;d++) m+=xi[d]; m/=(R)D; R var=0; for(int d=0;d<D;d++){ R e=xi[d]-m; var+=e*e; } var/=(R)D; R rs=R(1)/std::sqrt(var+(R)1e-5);
            mean[i]=m; rstd[i]=rs; for(int d=0;d<D;d++) y[(size_t)i*D+d]=(xi[d]-m)*rs*gam[d]+bet[d]; }
    }
    static void lnBwd(const R* dy,const R* x,const R* gam,const R* mean,const R* rstd,R* dx,R* dg,R* db,int n,int D){
        for(int i=0;i<n;i++){ const R* xi=x+(size_t)i*D; const R* dyi=dy+(size_t)i*D; R s1=0,s2=0;
            for(int d=0;d<D;d++){ R xh=(xi[d]-mean[i])*rstd[i]; R dxh=dyi[d]*gam[d]; s1+=dxh; s2+=dxh*xh; dg[d]+=dyi[d]*xh; db[d]+=dyi[d]; }
            for(int d=0;d<D;d++){ R xh=(xi[d]-mean[i])*rstd[i]; R dxh=dyi[d]*gam[d]; dx[(size_t)i*D+d]+=rstd[i]*(dxh-s1/(R)D-xh*s2/(R)D); } }
    }
    static void linFwd(const R* x,const R* W,const R* b,R* y,int n,int in,int out){
        for(int i=0;i<n;i++) for(int o=0;o<out;o++){ R s=b[o]; for(int k=0;k<in;k++) s+=x[(size_t)i*in+k]*W[(size_t)k*out+o]; y[(size_t)i*out+o]=s; }
    }
    static void linBwd(const R* dy,const R* x,const R* W,R* dx,R* dW,R* db,int n,int in,int out){
        for(int i=0;i<n;i++) for(int o=0;o<out;o++){ R d=dy[(size_t)i*out+o]; db[o]+=d; for(int k=0;k<in;k++){ dW[(size_t)k*out+o]+=x[(size_t)i*in+k]*d; dx[(size_t)i*in+k]+=W[(size_t)k*out+o]*d; } }
    }
    void forward(const std::vector<int>& ids,Cache& c){
        const int n=(int)ids.size(),D=cfg.dModel,F=cfg.dFF(),H=cfg.heads,hd=D/H,L=cfg.layers; const R scale=R(1)/std::sqrt((R)hd);
        c.lc.assign((size_t)L,LC()); std::vector<R> x((size_t)n*D);
        for(int t=0;t<n;t++) for(int d=0;d<D;d++) x[(size_t)t*D+d]=p[offTok_+(size_t)ids[t]*D+d]+p[offPos_+(size_t)t*D+d];
        for(int l=0;l<L;l++){ LC& k=c.lc[l]; const LayerOff& o=lo_[l]; k.xin=x;
            k.a1.resize((size_t)n*D); k.m1.resize(n); k.r1.resize(n); lnFwd(x.data(),&p[o.ln1g],&p[o.ln1b],k.a1.data(),k.m1.data(),k.r1.data(),n,D);
            k.q.resize((size_t)n*D); k.k.resize((size_t)n*D); k.v.resize((size_t)n*D);
            linFwd(k.a1.data(),&p[o.wq],&p[o.bq],k.q.data(),n,D,D); linFwd(k.a1.data(),&p[o.wk],&p[o.bk],k.k.data(),n,D,D); linFwd(k.a1.data(),&p[o.wv],&p[o.bv],k.v.data(),n,D,D);
            k.P.assign((size_t)H*n*n,R(0)); k.ctx.assign((size_t)n*D,R(0));
            for(int h=0;h<H;h++) for(int i=0;i<n;i++){ R* row=&k.P[((size_t)h*n+i)*n]; R mx=-std::numeric_limits<R>::infinity();
                for(int j=0;j<=i;j++){ R s=0; for(int d=0;d<hd;d++) s+=k.q[(size_t)i*D+h*hd+d]*k.k[(size_t)j*D+h*hd+d]; s*=scale; row[j]=s; if(s>mx) mx=s; }
                R sum=0; for(int j=0;j<=i;j++){ row[j]=std::exp(row[j]-mx); sum+=row[j]; } for(int j=0;j<=i;j++) row[j]/=sum;
                for(int j=0;j<=i;j++) for(int d=0;d<hd;d++) k.ctx[(size_t)i*D+h*hd+d]+=row[j]*k.v[(size_t)j*D+h*hd+d]; }
            std::vector<R> ao((size_t)n*D); linFwd(k.ctx.data(),&p[o.wo],&p[o.bo],ao.data(),n,D,D);
            k.xmid.resize((size_t)n*D); for(size_t i=0;i<k.xmid.size();i++) k.xmid[i]=k.xin[i]+ao[i];
            k.a2.resize((size_t)n*D); k.m2.resize(n); k.r2.resize(n); lnFwd(k.xmid.data(),&p[o.ln2g],&p[o.ln2b],k.a2.data(),k.m2.data(),k.r2.data(),n,D);
            k.h1.resize((size_t)n*F); linFwd(k.a2.data(),&p[o.w1],&p[o.b1],k.h1.data(),n,D,F);
            k.g1.resize((size_t)n*F); for(size_t i=0;i<k.g1.size();i++) k.g1[i]=gelu(k.h1[i]);
            std::vector<R> mo((size_t)n*D); linFwd(k.g1.data(),&p[o.w2],&p[o.b2],mo.data(),n,F,D);
            for(size_t i=0;i<x.size();i++) x[i]=k.xmid[i]+mo[i]; }
        c.xf=x; c.af.resize((size_t)n*D); c.mf.resize(n); c.rf.resize(n); lnFwd(c.xf.data(),&p[offLnfG_],&p[offLnfB_],c.af.data(),c.mf.data(),c.rf.data(),n,D);
    }
    void backward(const std::vector<int>& ids,Cache& c,const std::vector<R>& probs){
        const int n=(int)ids.size(),cnt=n-1,D=cfg.dModel,F=cfg.dFF(),H=cfg.heads,hd=D/H,L=cfg.layers,V=cfg.vocab; const R scale=R(1)/std::sqrt((R)hd);
        std::vector<R> daf((size_t)n*D,R(0));
        for(int t=0;t<cnt;t++) for(int v=0;v<V;v++){ R dz=probs[(size_t)t*V+v]; if(v==ids[t+1]) dz-=R(1); dz/=(R)cnt; if(dz==R(0)) continue;
            R* ge=&g[offTok_+(size_t)v*D]; const R* e=&p[offTok_+(size_t)v*D]; const R* a=&c.af[(size_t)t*D];
            for(int d=0;d<D;d++){ ge[d]+=dz*a[d]; daf[(size_t)t*D+d]+=dz*e[d]; } }
        std::vector<R> dx((size_t)n*D,R(0)); lnBwd(daf.data(),c.xf.data(),&p[offLnfG_],c.mf.data(),c.rf.data(),dx.data(),&g[offLnfG_],&g[offLnfB_],n,D);
        for(int l=L-1;l>=0;l--){ LC& k=c.lc[l]; const LayerOff& o=lo_[l];
            std::vector<R> dxmid=dx; std::vector<R> dg1((size_t)n*F,R(0));
            linBwd(dx.data(),k.g1.data(),&p[o.w2],dg1.data(),&g[o.w2],&g[o.b2],n,F,D);
            std::vector<R> dh1((size_t)n*F); for(size_t i=0;i<dh1.size();i++) dh1[i]=dg1[i]*geluGrad(k.h1[i]);
            std::vector<R> da2((size_t)n*D,R(0)); linBwd(dh1.data(),k.a2.data(),&p[o.w1],da2.data(),&g[o.w1],&g[o.b1],n,D,F);
            lnBwd(da2.data(),k.xmid.data(),&p[o.ln2g],k.m2.data(),k.r2.data(),dxmid.data(),&g[o.ln2g],&g[o.ln2b],n,D);
            std::vector<R> dctx((size_t)n*D,R(0)); linBwd(dxmid.data(),k.ctx.data(),&p[o.wo],dctx.data(),&g[o.wo],&g[o.bo],n,D,D);
            std::vector<R> dq((size_t)n*D,R(0)),dk((size_t)n*D,R(0)),dv((size_t)n*D,R(0)),dP((size_t)n);
            for(int h=0;h<H;h++) for(int i=0;i<n;i++){ const R* row=&k.P[((size_t)h*n+i)*n]; R dot=0;
                for(int j=0;j<=i;j++){ R s=0; for(int d=0;d<hd;d++){ s+=dctx[(size_t)i*D+h*hd+d]*k.v[(size_t)j*D+h*hd+d]; dv[(size_t)j*D+h*hd+d]+=row[j]*dctx[(size_t)i*D+h*hd+d]; } dP[j]=s; dot+=row[j]*s; }
                for(int j=0;j<=i;j++){ R ds=row[j]*(dP[j]-dot)*scale; for(int d=0;d<hd;d++){ dq[(size_t)i*D+h*hd+d]+=ds*k.k[(size_t)j*D+h*hd+d]; dk[(size_t)j*D+h*hd+d]+=ds*k.q[(size_t)i*D+h*hd+d]; } } }
            std::vector<R> da1((size_t)n*D,R(0));
            linBwd(dq.data(),k.a1.data(),&p[o.wq],da1.data(),&g[o.wq],&g[o.bq],n,D,D); linBwd(dk.data(),k.a1.data(),&p[o.wk],da1.data(),&g[o.wk],&g[o.bk],n,D,D); linBwd(dv.data(),k.a1.data(),&p[o.wv],da1.data(),&g[o.wv],&g[o.bv],n,D,D);
            std::vector<R> dxin=dxmid; lnBwd(da1.data(),k.xin.data(),&p[o.ln1g],k.m1.data(),k.r1.data(),dxin.data(),&g[o.ln1g],&g[o.ln1b],n,D);
            dx=dxin; }
        for(int t=0;t<n;t++) for(int d=0;d<D;d++){ g[offTok_+(size_t)ids[t]*D+d]+=dx[(size_t)t*D+d]; g[offPos_+(size_t)t*D+d]+=dx[(size_t)t*D+d]; }
    }
};
// ---- training, sampling and saving for the float model
struct Adam { std::vector<float> m,v; int t=0;
    void step(std::vector<float>& p,const std::vector<float>& g,float lr,float wd=0.0f){ const float b1=0.9f,b2=0.999f,eps=1e-8f; if(m.size()!=p.size()){ m.assign(p.size(),0.0f); v.assign(p.size(),0.0f); } t++;
        const float c1=1.0f-std::pow(b1,(float)t), c2=1.0f-std::pow(b2,(float)t);
        for(size_t i=0;i<p.size();i++){ m[i]=b1*m[i]+(1-b1)*g[i]; v[i]=b2*v[i]+(1-b2)*g[i]*g[i]; p[i]-=lr*((m[i]/c1)/(std::sqrt(v[i]/c2)+eps)+wd*p[i]); } } };
struct TrainOptions { int steps=200; int batch=4; float lr=3e-3f; float clip=1.0f; float wd=0.01f; uint64_t seed=1; };   // wd: L2-style weight decay, keeps the small network from memorising a few votes
struct TrainReport { double firstLoss=0, lastLoss=0, valLoss=0; int steps=0; };
std::vector<std::vector<int>> windowsFromTokens(const std::vector<int>& tokens,int ctx,int stride);
double evalLoss(GPT<float>& m,const std::vector<std::vector<int>>& seqs);
TrainReport trainModel(GPT<float>& m,Adam& opt,const std::vector<std::vector<int>>& train,const std::vector<std::vector<int>>& val,const TrainOptions& o);
std::vector<int> generate(GPT<float>& m,std::vector<int> prompt,int maxNew,float temperature,int topK,uint64_t seed,int eosId);
std::string serializeModel(const GPT<float>& m);                       // header + weights + SHA-256 trailer
bool deserializeModel(GPT<float>& m,const std::string& blob,std::string* error=nullptr);
bool readModelConfigBlob(const std::string& blob,Config& cfg,std::string* error=nullptr);
bool saveModel(const GPT<float>& m,const std::filesystem::path& file);
bool readModelConfig(const std::filesystem::path& file,Config& cfg,std::string* error=nullptr);
bool loadModel(GPT<float>& m,const std::filesystem::path& file,std::string* error=nullptr);   // m must have the same Config
}
