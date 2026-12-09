// PoneglyphBrain end-to-end: governed data -> vocabulary -> network -> checkpoint, with gating and rollback.
#include "pg_learner.h"
#include "pg_trainer.h"
#include "pg_transformer.h"
#include <cstdio>
#include <ctime>
#include <fstream>
namespace fs=std::filesystem;
static int g_ok=0,g_bad=0;
#define CHECK(c) do{ if(c) g_ok++; else { g_bad++; std::printf("FAIL line %d: %s\n",__LINE__,#c); } }while(0)
int main(){
    fs::path T=fs::temp_directory_path()/("pgbrain_tt_"+std::to_string((long long)std::time(nullptr))); std::error_code ec; fs::remove_all(T,ec); fs::create_directories(T/"docs",ec);
    { std::ofstream o(T/"docs"/"notes.txt"); for(int i=0;i<40;i++) o<<"Final Fantasy XIII runs best with a 60 FPS frame limit on a 165 Hz screen. Poneglyph keeps the original d3d9 file as a verified backup.\n"; }
    pgbrain::Learner L(T/"brain"); pgbrain::ObserverPolicy on; on.userEnabled=true; on.brainConfirmed=true;
    for(int i=0;i<12;i++){ pgbrain::Sample s; s.prompt="Why does the game hitch on a fast screen?"; s.toolResult="Screen runs at 165 Hz"; s.answer="Set the frame limit to 60 FPS so the game keeps its 60 FPS timing."; CHECK(L.submit(s,on)==pgbrain::Gate::Accepted); }
    std::string txt=pgbrain::buildTrainingText(T/"brain"/"training_buffer.jsonl"); CHECK(txt.find("<|user|>Why does the game hitch")!=std::string::npos); CHECK(txt.find("<|poneglyph|>Set the frame limit")!=std::string::npos); CHECK(txt.find("<|tool|>Screen runs at 165 Hz")!=std::string::npos);
    pgbrain::TrainConfig cfg; cfg.vocabTarget=300; cfg.dModel=32; cfg.layers=2; cfg.heads=2; cfg.ctx=32; cfg.steps=60; cfg.batch=2; cfg.lr=4e-3f;
    pgbrain::TrainState busy; busy.gameRunning=true; busy.pcIdle=true; auto r0=pgbrain::trainBrain(T/"brain",T/"docs",cfg,busy); CHECK(r0.code==-1); CHECK(!fs::exists(T/"brain"/"poneglyph_vocab.bin"));
    pgbrain::TrainState idle; idle.pcIdle=true; auto r1=pgbrain::trainBrain(T/"brain",T/"docs",cfg,idle); std::printf("run1: code %d, val loss %.3f, tokens %d, %s\n",r1.code,r1.valLoss,r1.tokens,r1.message.c_str());
    CHECK(r1.code==1); CHECK(r1.version==1); CHECK(fs::exists(T/"brain"/"poneglyph_vocab.bin")); CHECK(fs::exists(T/"brain"/"checkpoints"/"poneglyph_model_v1.pgbrain")); CHECK(r1.valLoss>0&&r1.valLoss<6.0);
    auto r2=pgbrain::trainBrain(T/"brain",T/"docs",cfg,idle); std::printf("run2: code %d, val loss %.3f, %s\n",r2.code,r2.valLoss,r2.message.c_str()); CHECK(r2.code==1||r2.code==0); CHECK(r2.valLoss<=r1.valLoss*1.5);
    pgbrain::CheckpointStore cs(T/"brain"/"checkpoints"); CHECK(cs.bestVersion()>=1);
    pgbrain::TrainState none; auto r3=pgbrain::trainBrain(T/"brain",T/"docs",cfg,none); CHECK(r3.code==-1);
    fs::create_directories(T/"empty",ec); auto r4=pgbrain::trainBrain(T/"brain2",T/"empty",cfg,idle); CHECK(r4.code==-2);
    fs::remove_all(T,ec); std::printf("%d checks passed, %d failed\n",g_ok,g_bad); return g_bad==0?0:1;
}
