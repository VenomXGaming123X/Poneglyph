#include "pg_brain_api.h"
#include "pg_assistant.h"
#include "pg_attach.h"
#include "pg_learner.h"
#include "pg_symbolic.h"
#include "pg_tokenizer.h"
#include "pg_trainer.h"
#include <cstdlib>
#include <cstring>
#ifdef _MSC_VER
#pragma warning(disable:4996)
#endif
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
namespace fs=std::filesystem;
PG_BRAIN_API const char* pgbrain_version(void){ return "PoneglyphBrain 0.1 (tokenizer, tools, governed learning; neural core in progress)"; }
PG_BRAIN_API int pgbrain_ask(const char* prompt,char* out,int capacity){
    if(!prompt||!out||capacity<=1) return 0; pgbrain::ToolResult r=pgbrain::runSymbolic(prompt); if(!r.handled) { out[0]=0; return 0; }
    int n=(int)r.text.size(); if(n>capacity-1) n=capacity-1; std::memcpy(out,r.text.data(),(size_t)n); out[n]=0; return n;
}
static int copyOut(const std::string& t,char* out,int cap){ int n=(int)t.size(); if(n>cap-1) n=cap-1; if(n<0) n=0; std::memcpy(out,t.data(),(size_t)n); out[n]=0; return n; }
PG_BRAIN_API int pgbrain_chat(const char* prompt,int persona,const char* context,const char* brainDir,int learningOn,char* out,int capacity,int* needScan){
    if(needScan) *needScan=0; if(!prompt||!out||capacity<=1) return -1; out[0]=0;
    try{ pgbrain::ChatRequest rq; rq.prompt=prompt; rq.persona=persona<0?0:persona>2?2:persona; rq.context=context?context:""; rq.brainDir=brainDir?brainDir:""; rq.learning=learningOn!=0;
        pgbrain::ChatReply r=pgbrain::chat(rq); if(needScan) *needScan=r.code; return copyOut(r.text,out,capacity); }
    catch(...){ return copyOut("Something went wrong inside the Brain while answering. Nothing was changed.",out,capacity); }
}
PG_BRAIN_API int pgbrain_evolve(const char* brainDir,const char* outDir,char* out,int capacity){
    if(!brainDir||!outDir||!out||capacity<=1) return 0; out[0]=0;
    try{ std::string rep; bool ok=pgbrain::evolve(brainDir,outDir,rep); copyOut(rep,out,capacity); return ok?1:0; } catch(...){ copyOut("Evolve Brain stopped because of an error. Nothing was changed.",out,capacity); return 0; }
}
PG_BRAIN_API int pgbrain_evolution(const char* brainDir,int localInstalled,int helperMode,int localAnswers,int syncAgeDays,char* out,int capacity){
    if(!brainDir||!out||capacity<=1) return -1; out[0]=0; try{ return copyOut(pgbrain::evolutionReport(brainDir,localInstalled,helperMode,localAnswers,syncAgeDays),out,capacity); } catch(...){ return -1; } }
PG_BRAIN_API int pgbrain_study(const char* brainDir,const char* docDirs,char* out,int capacity){
    if(!brainDir||!out||capacity<=1) return -1; out[0]=0; std::vector<std::string> dirs; std::string cur; for(const char* p=docDirs?docDirs:"";;p++){ if(*p=='|'||!*p){ if(!cur.empty()) dirs.push_back(cur); cur.clear(); if(!*p) break; } else cur.push_back(*p); }
    try{ int n=0; std::string rep=pgbrain::study(brainDir,dirs,&n); copyOut(rep,out,capacity); return n; } catch(...){ copyOut("Studying stopped because of an error. Nothing was changed.",out,capacity); return -1; }
}
PG_BRAIN_API int pgbrain_local_request(const char* question,int persona,const char* context,const char* brainDir,char* out,int capacity){
    if(!question||!out||capacity<=1) return -1; out[0]=0;
    try{ pgbrain::ChatRequest rq; rq.prompt=question; rq.persona=persona<0?0:persona>2?2:persona; rq.context=context?context:""; rq.brainDir=brainDir?brainDir:""; std::string b=pgbrain::localRequest(rq); if((int)b.size()>=capacity) return -1; return copyOut(b,out,capacity); } catch(...){ return -1; }
}
PG_BRAIN_API int pgbrain_local_finish(const char* question,const char* responseJson,char* out,int capacity,int* grounded){
    if(grounded) *grounded=0; if(!question||!responseJson||!out||capacity<=1) return -1; out[0]=0;
    try{ std::string t; bool g=false; if(!pgbrain::localFinish(question,responseJson,t,g)) return -1; if(grounded) *grounded=g?1:0; return copyOut(t,out,capacity); } catch(...){ return -1; }
}
PG_BRAIN_API void pgbrain_note_turn(const char* question,const char* answer){ try{ if(question&&answer) pgbrain::noteTurn(question,answer); } catch(...){} }
PG_BRAIN_API int pgbrain_train_tokenizer(const char* corpusDir,const char* outFile,int vocabSize){
    if(!corpusDir||!outFile) return 0; std::string corpus; std::error_code ec;
    for(fs::recursive_directory_iterator it(fs::u8path(corpusDir),ec),end; !ec&&it!=end; it.increment(ec)){
        if(!it->is_regular_file(ec)) continue; std::string e=it->path().extension().string();
        if(e!=".txt"&&e!=".md"&&e!=".ini"&&e!=".cpp"&&e!=".h"&&e!=".hpp"&&e!=".jsonl") continue;
        std::ifstream f(it->path(),std::ios::binary); std::string t((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); if(t.size()<4000000) corpus+=t+"\n"; }
    if(corpus.empty()) return 0; pgbrain::Tokenizer tk; tk.train(corpus,vocabSize); if(!tk.save(fs::u8path(outFile))) return 0; return tk.vocabSize();
}
PG_BRAIN_API int pgbrain_submit(const char* prompt,const char* toolResult,const char* answer,int userEnabled,int brainConfirmed,const char* brainDir){
    if(!prompt||!answer||!brainDir) return 5; pgbrain::Learner l(fs::u8path(brainDir)); pgbrain::Sample s; s.prompt=prompt; s.toolResult=toolResult?toolResult:""; s.answer=answer;
    pgbrain::ObserverPolicy p; p.userEnabled=userEnabled!=0; p.brainConfirmed=brainConfirmed!=0;
    std::vector<std::string> extra; for(const char* k:{"USERNAME","USER","COMPUTERNAME","HOSTNAME"}) if(const char* v=std::getenv(k)) if(*v) extra.push_back(v);
    return (int)l.submit(s,p,extra);
}
PG_BRAIN_API int pgbrain_train(const char* brainDir,const char* corpusDir,int steps,int gameRunning,int userChatting,int pcIdle,int ownerClickedTrain,double* outValLoss){
    if(!brainDir||!corpusDir) return -3; pgbrain::TrainState st; st.gameRunning=gameRunning!=0; st.userChatting=userChatting!=0; st.pcIdle=pcIdle!=0; st.ownerClickedTrain=ownerClickedTrain!=0;
    pgbrain::TrainConfig cfg; if(steps>0) cfg.steps=steps; pgbrain::TrainOutcome o=pgbrain::trainBrain(fs::u8path(brainDir),fs::u8path(corpusDir),cfg,st); if(outValLoss) *outValLoss=o.valLoss; return o.code;
}
PG_BRAIN_API int pgbrain_notes(const char* query,int persona,const char* brainDir,char* out,int capacity,int* evolved){ if(evolved) *evolved=0; if(!query||!out||capacity<2) return -1; out[0]=0; try{ int ev=0; std::string t=pgbrain::notesFor(query,persona,brainDir?brainDir:"",&ev); if(evolved) *evolved=ev; if(t.empty()) return 0; return copyOut(t,out,capacity); }catch(...){ return -1; } }
PG_BRAIN_API int pgbrain_inspect(const char* path,char* out,int cap){ if(!path||!out||cap<=1) return 0; try{ return copyOut(pgbrain::inspectAttachment(fs::u8path(path)),out,cap); } catch(...){ return 0; } }
PG_BRAIN_API int pgbrain_classify(const char* path,char* out,int cap){ if(!path||!out||cap<=1) return 0; try{ return copyOut(pgbrain::poneglyphView(fs::u8path(path)),out,cap); } catch(...){ return 0; } }
PG_BRAIN_API int pgbrain_scan_exe(const char* exePathUtf8,char* out,int capacity){ if(!exePathUtf8||!out||capacity<2) return -1; try{ return copyOut(pgbrain::scanExe(exePathUtf8),out,capacity); }catch(...){ return -1; } }
