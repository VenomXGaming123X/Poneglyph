// PoneglyphBrain network tests: the hand-written learning step is checked against numerical differences.
#include "pg_transformer.h"
#include <cstdio>
#include <ctime>
#include <fstream>
namespace fs=std::filesystem;
static int g_ok=0,g_bad=0;
#define CHECK(c) do{ if(c) g_ok++; else { g_bad++; std::printf("FAIL line %d: %s\n",__LINE__,#c); } }while(0)
int main(){
    // 1) gradient check in double precision: analytic gradient vs finite differences on every kind of parameter
    { pgbrain::Config cfg; cfg.vocab=11; cfg.dModel=8; cfg.layers=2; cfg.heads=2; cfg.ctx=6;
      pgbrain::GPT<double> m(cfg); m.init(7); pgbrain::Rng rr(99); for(auto& x:m.p) x+=0.05*rr.normal();   // move off the symmetric start
      std::vector<int> ids={3,1,4,1,5,9}; m.zeroGrad(); double L0=m.loss(ids,true); std::vector<double> an=m.g; CHECK(L0>0);
      size_t N=m.paramCount(); int checked=0,bad=0; double worst=0; pgbrain::Rng pick(5);
      for(int k=0;k<120;k++){ size_t i=(size_t)(pick.next()%N); double keep=m.p[i], eps=1e-5; m.p[i]=keep+eps; double lp=m.loss(ids,false); m.p[i]=keep-eps; double lm=m.loss(ids,false); m.p[i]=keep;
          double num=(lp-lm)/(2*eps), den=std::max(1e-6,std::fabs(num)+std::fabs(an[i])); double rel=std::fabs(num-an[i])/den; if(std::fabs(num)<1e-9&&std::fabs(an[i])<1e-9) rel=0; worst=std::max(worst,rel); checked++; if(rel>1e-4) bad++; }
      std::printf("gradient check: %d parameters, worst relative error %.2e\n",checked,worst); CHECK(bad==0); }
    // 2) learning: a tiny float network learns a repeating pattern from scratch and continues it
    { pgbrain::Config cfg; cfg.vocab=12; cfg.dModel=32; cfg.layers=2; cfg.heads=2; cfg.ctx=16; pgbrain::GPT<float> m(cfg); m.init(1);
      std::vector<int> toks; for(int i=0;i<400;i++) toks.push_back(i%5+2);
      auto train=pgbrain::windowsFromTokens(toks,16,3); CHECK(!train.empty()); pgbrain::Adam opt; pgbrain::TrainOptions o; o.steps=140; o.batch=4; o.lr=6e-3f;
      double before=pgbrain::evalLoss(m,train); auto rep=pgbrain::trainModel(m,opt,train,train,o); std::printf("pattern loss %.3f -> %.3f\n",before,rep.valLoss);
      CHECK(before>2.0); CHECK(rep.valLoss<0.35);
      auto out=pgbrain::generate(m,{2,3,4},9,0.0f,0,1,-1); CHECK(out.size()==12); bool pat=true; for(size_t i=0;i<out.size();i++) if(out[i]!=(int)(i%5)+2) pat=false; CHECK(pat);
      // 3) determinism and saving
      pgbrain::GPT<float> m2(cfg); m2.init(1); pgbrain::Adam opt2; auto rep2=pgbrain::trainModel(m2,opt2,train,train,o); CHECK(rep2.valLoss==rep.valLoss);
      fs::path T=fs::temp_directory_path()/("pgbrain_tr_"+std::to_string((long long)std::time(nullptr))); std::error_code ec; fs::create_directories(T,ec);
      CHECK(pgbrain::saveModel(m,T/"m.pgbrain")); pgbrain::GPT<float> m3(cfg); std::string err; CHECK(pgbrain::loadModel(m3,T/"m.pgbrain",&err)); CHECK(m3.p==m.p);
      std::vector<float> a,b; m.nextLogits({2,3},a); m3.nextLogits({2,3},b); CHECK(a==b);
      pgbrain::Config rc; CHECK(pgbrain::readModelConfig(T/"m.pgbrain",rc)&&rc.vocab==12&&rc.layers==2);
      { std::ifstream f(T/"m.pgbrain",std::ios::binary); std::string raw((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); raw[100]^=0x01; std::ofstream o2(T/"bad.pgbrain",std::ios::binary); o2.write(raw.data(),(std::streamsize)raw.size()); }
      pgbrain::GPT<float> m4(cfg); CHECK(!pgbrain::loadModel(m4,T/"bad.pgbrain",&err)); CHECK(err.find("SHA-256")!=std::string::npos);
      pgbrain::Config other=cfg; other.dModel=16; pgbrain::GPT<float> m5(other); CHECK(!pgbrain::loadModel(m5,T/"m.pgbrain",&err)); CHECK(!pgbrain::loadModel(m5,T/"missing.pgbrain",&err));
      fs::remove_all(T,ec); }
    // 4) sampling stays inside the vocabulary and stops at the end token
    { pgbrain::Config cfg; cfg.vocab=9; cfg.dModel=16; cfg.layers=1; cfg.heads=2; cfg.ctx=8; pgbrain::GPT<float> m(cfg); m.init(3);
      auto o=pgbrain::generate(m,{1,2},30,0.8f,4,11,-1); CHECK(o.size()==32); bool ok=true; for(int t:o) if(t<0||t>=9) ok=false; CHECK(ok);
      auto o2=pgbrain::generate(m,{1,2},30,0.8f,4,11,-1); CHECK(o==o2); }
    std::printf("%d checks passed, %d failed\n",g_ok,g_bad); return g_bad==0?0:1;
}
