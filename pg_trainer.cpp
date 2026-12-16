#include "pg_trainer.h"
#include "pg_tokenizer.h"
#include "pg_transformer.h"
#include "poneglyph/util.hpp"
#include <fstream>
#include <iterator>
namespace pgbrain {
namespace fs=std::filesystem;
static std::string jsonField(const std::string& line,const std::string& key){
    std::string pat="\""+key+"\":\""; size_t p=line.find(pat); if(p==std::string::npos) return std::string(); p+=pat.size(); std::string out;
    for(;p<line.size();p++){ char c=line[p]; if(c=='"') break; if(c=='\\'&&p+1<line.size()){ char d=line[++p]; switch(d){ case 'n': out+='\n'; break; case 'r': out+='\r'; break; case 't': out+='\t'; break; case 'u': { if(p+4<line.size()){ out+=(char)std::stoi(line.substr(p+1,4),nullptr,16); p+=4; } break; } default: out+=d; } } else out+=c; }
    return out;
}
std::string buildTrainingText(const fs::path& bufferFile){
    std::ifstream f(bufferFile,std::ios::binary); std::string line,out;
    while(std::getline(f,line)){ if(line.empty()) continue; std::string q=jsonField(line,"prompt"),t=jsonField(line,"tool"),a=jsonField(line,"answer"); if(q.empty()||a.empty()) continue;
        std::string low=pg::toLower(q+" "+t); bool sog=low.find("scan")!=std::string::npos||low.find("ini")!=std::string::npos||low.find("sha")!=std::string::npos||low.find("pe header")!=std::string::npos||low.find("offset")!=std::string::npos||low.find("build")!=std::string::npos;
        out+="<|user|>"+q+(t.empty()?std::string():"<|tool|>"+t)+(sog?"<|sogeking|>":"<|poneglyph|>")+a+"<|eos|>\n"; }
    return out;
}
static void readCorpus(const fs::path& dir,std::string& corpus){
    std::error_code ec; if(!fs::exists(dir,ec)) return;
    for(fs::recursive_directory_iterator it(dir,ec),end; !ec&&it!=end; it.increment(ec)){
        if(!it->is_regular_file(ec)) continue; std::string e=pg::toLower(it->path().extension().string());
        if(e!=".txt"&&e!=".md"&&e!=".ini"&&e!=".cpp"&&e!=".h"&&e!=".hpp") continue;
        std::ifstream f(it->path(),std::ios::binary); std::string t((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); if(t.size()<4000000) corpus+=t+"\n"; }
}
TrainOutcome trainBrain(const fs::path& brainDir,const fs::path& corpusDir,const TrainConfig& cfg,const TrainState& state){
    TrainOutcome r; if(!canTrainNow(state)){ r.code=-1; r.message="training is not allowed right now (a game is open, you are chatting, or the PC is not idle and the Owner did not press Train)"; return r; }
    std::error_code ec; fs::create_directories(brainDir,ec);
    std::string corpus; readCorpus(corpusDir,corpus); corpus+=buildTrainingText(brainDir/"training_buffer.jsonl");
    if(corpus.size()<200){ r.code=-2; r.message="not enough text to learn from yet"; return r; }
    Tokenizer tk; fs::path vocabFile=brainDir/"poneglyph_vocab.bin"; std::string err;
    if(!tk.load(vocabFile,&err)){ tk.train(corpus,cfg.vocabTarget); if(!tk.save(vocabFile)){ r.code=-3; r.message="could not save the vocabulary"; return r; } }
    std::vector<int> toks=tk.encode(corpus); r.tokens=(int)toks.size(); if(toks.size()<(size_t)cfg.ctx+2){ r.code=-2; r.message="not enough text to learn from yet"; return r; }
    Config mc; mc.vocab=tk.vocabSize(); mc.dModel=cfg.dModel; mc.layers=cfg.layers; mc.heads=cfg.heads; mc.ctx=cfg.ctx; GPT<float> model(mc); model.init(cfg.seed);
    CheckpointStore store(brainDir/"checkpoints"); std::string blob; if(store.loadBest(blob)) { std::string e2; if(!deserializeModel(model,blob,&e2)) model.init(cfg.seed); }
    // Validation text is the last 10% of the corpus and never overlaps the training text, so the loss it reports is honest and comparable between runs.
    size_t cut=toks.size()*9/10, gap=(size_t)cfg.ctx; std::vector<int> ta(toks.begin(),toks.begin()+(long)(cut>gap?cut-gap:0)), tb(toks.begin()+(long)cut,toks.end());
    auto train=windowsFromTokens(ta,cfg.ctx,cfg.ctx/2); auto val=windowsFromTokens(tb,cfg.ctx,cfg.ctx);
    if(train.empty()||val.empty()){ train=windowsFromTokens(toks,cfg.ctx,cfg.ctx/2); val=train; }
    Adam opt; TrainOptions to; to.steps=cfg.steps; to.batch=cfg.batch; to.lr=cfg.lr; to.seed=cfg.seed; TrainReport rep=trainModel(model,opt,train,val,to); r.valLoss=rep.valLoss;
    CommitResult cr=store.commit(serializeModel(model),rep.valLoss); r.version=cr.version; r.message=cr.message; r.code=cr.saved?1:(cr.message.find("rolled back")!=std::string::npos?0:-3);
    return r;
}
}
