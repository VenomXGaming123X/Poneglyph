#include "pg_brain_api.h"
#include "pg_attach.h"
#include "pg_learner.h"
#include "pg_retrieval.h"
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
static int copyOut(const std::string& s,char* out,int cap){ if(!out||cap<=1) return 0; int n=(int)s.size(); if(n>cap-1) n=cap-1; std::memcpy(out,s.data(),(size_t)n); out[n]=0; return n; }
PG_BRAIN_API int pgbrain_ask_persona(const char* prompt,int persona,const char* knowledgeDir,char* out,int cap){
    if(!prompt) return copyOut("",out,cap); pgbrain::ToolResult r=pgbrain::runSymbolic(prompt);
    if(persona==0){
        if(r.tool=="greeting") return copyOut("Hello, I am Poneglyph. I guard this app's structure, security and rules, and I can explain how it works from its own documents. Ask me how something works.",out,cap);
        if(r.tool=="help") return copyOut("Ask me how Poneglyph works (installing, add-ons, game options, backups, safety rules) and I answer from the app's own documents. For checks on files, Sogeking answers on the right.",out,cap);
        if(r.handled) return copyOut("That is a file check, which is Sogeking's job. His answer is on the right.",out,cap);
        std::string a=(knowledgeDir&&*knowledgeDir)?pgbrain::answerFromKnowledge(prompt,fs::u8path(knowledgeDir)):std::string();
        return copyOut(a.empty()?"I have nothing in my documents about that yet, and I will not guess.":a,out,cap);
    }
    if(r.tool=="greeting") return copyOut("Yo, Sogeking here! Give me a file path and I will check it for real: SHA-256, PE header or an ini value.",out,cap);
    if(r.handled) return copyOut(r.text,out,cap);
    return copyOut("That is not a file check. Poneglyph answers how-to questions on the left. For me, give a full path and ask for a hash, a PE header (4 GB flag) or an ini value.",out,cap);
}
PG_BRAIN_API int pgbrain_inspect(const char* path,char* out,int cap){ if(!path) return 0; return copyOut(pgbrain::inspectAttachment(fs::u8path(path)),out,cap); }
PG_BRAIN_API int pgbrain_classify(const char* path,char* out,int cap){ if(!path) return 0; return copyOut(pgbrain::poneglyphView(fs::u8path(path)),out,cap); }
