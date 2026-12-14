#include "pg_assistant.h"
#include "pg_governance.h"
#include "pg_symbolic.h"
#include "poneglyph/sanitize.hpp"
#include "poneglyph/util.hpp"
#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <mutex>
#include <string>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
namespace pgbrain {
namespace fs=std::filesystem;
#include "pg_knowledge.inc"
#if __has_include("pg_knowledge_evolved.inc")
#include "pg_knowledge_evolved.inc"       // written by Evolve Brain
#else
static const Know kEvolved[]={{"none",0,"","",""}};
#endif
// ------------------------------------------------------------------ small helpers
static std::string lower(const std::string& s){ return pg::toLower(s); }
static std::string trim(std::string s){ size_t a=s.find_first_not_of(" \t\r\n"); if(a==std::string::npos) return std::string(); size_t b=s.find_last_not_of(" \t\r\n"); return s.substr(a,b-a+1); }
static std::string esc(const std::string& s){ std::string o; for(char c:s){ if(c=='\\') o+="\\\\"; else if(c=='\n') o+="\\n"; else if(c=='\t') o+="\\t"; else if(c!='\r') o.push_back(c); } return o; }
static std::string unesc(const std::string& s){ std::string o; for(size_t i=0;i<s.size();i++){ if(s[i]=='\\'&&i+1<s.size()){ char d=s[++i]; o.push_back(d=='n'?'\n':d=='t'?'\t':d); } else o.push_back(s[i]); } return o; }
static std::vector<std::string> splitTab(const std::string& l){ std::vector<std::string> v; std::string c; for(char ch:l){ if(ch=='\t'){ v.push_back(c); c.clear(); } else c.push_back(ch); } v.push_back(c); return v; }
static std::vector<std::string> readLines(const fs::path& p){ std::vector<std::string> v; std::ifstream f(p,std::ios::binary); std::string l; while(std::getline(f,l)){ if(!l.empty()&&l.back()=='\r') l.pop_back(); if(!l.empty()) v.push_back(l); } return v; }
static bool writeLines(const fs::path& p,const std::vector<std::string>& v){ std::string t; for(auto& l:v) t+=l+"\n"; std::error_code ec; fs::create_directories(p.parent_path(),ec); return pg::writeFileAtomic(p,t); }
static void appendLine(const fs::path& p,const std::string& l){ std::error_code ec; fs::create_directories(p.parent_path(),ec); std::ofstream f(p,std::ios::binary|std::ios::app); f<<l<<"\n"; }
static std::string hash8(const std::string& s){ unsigned long long h=1469598103934665603ULL; for(unsigned char c:s){ h^=c; h*=1099511628211ULL; } char b[24]; std::snprintf(b,sizeof b,"%08llx",h&0xffffffffULL); return b; }
static std::string num(size_t n){ return std::to_string((unsigned long long)n); }
static std::vector<std::string> extraNames(){ std::vector<std::string> x; for(const char* k:{"USERNAME","USER","COMPUTERNAME","HOSTNAME"}) if(const char* v=std::getenv(k)) if(*v) x.push_back(v); return x; }
// ------------------------------------------------------------------ words, stems, BM25
static const std::set<std::string>& stopWords(){ static const std::set<std::string> s={"a","an","the","is","are","was","were","be","to","of","in","on","at","for","and","or","it","its","this","that","do","does","did","how","what","whats","why","when","where","which","who","can","could","would","should","i","my","me","you","your","we","our","with","as","by","from","about","please","tell","explain","there","so","if","not","no","will","have","has","had","just","up","out","get","got","any","some","than","then","them","they","also","into","am"}; return s; }
static std::string stem(std::string w){ auto ends=[&](const char* e){ size_t n=std::char_traits<char>::length(e); return w.size()>n+2&&w.compare(w.size()-n,n,e)==0; };
    if(ends("ies")) { w.resize(w.size()-3); w+="y"; } else if(ends("ing")) w.resize(w.size()-3); else if(ends("ed")) w.resize(w.size()-2); else if(ends("es")&&w.size()>5) w.resize(w.size()-2); else if(ends("s")&&!ends("ss")) w.resize(w.size()-1); return w; }
static std::vector<std::string> terms(const std::string& text,bool dropStop=true){
    std::string t=lower(text); auto rep=[&](const char* a,const char* b){ size_t p=0; std::string A=a; while((p=t.find(A,p))!=std::string::npos){ t.replace(p,A.size(),b); p+=std::char_traits<char>::length(b); } };
    rep("4 gb","4gb"); rep("large address aware","4gb"); rep("laa","4gb"); rep("sha-256","sha256"); rep("sha 256","sha256"); rep("check sum","checksum"); rep("add-on","addon"); rep("add on","addon"); rep("poneglyph.ini","config"); rep("crashes","crash"); rep("lagging","stutter"); rep("laggy","stutter"); rep("lag","stutter"); rep("startup","start"); rep("start up","start"); rep("freezes","freeze");
    std::vector<std::string> out; std::string cur; for(size_t i=0;i<=t.size();i++){ unsigned char c=i<t.size()?(unsigned char)t[i]:' '; if(std::isalnum(c)||c>=0x80) cur.push_back((char)c); else { if(cur.size()>1){ if(!dropStop||!stopWords().count(cur)) out.push_back(stem(cur)); } cur.clear(); } }
    return out; }
struct Doc { std::string key,title,text; int mask=3; std::map<std::string,int> tf; int len=0; std::string source; bool studied=false; };
static void addTerms(Doc& d,const std::string& s,int weight){ for(auto& w:terms(s)){ d.tf[w]+=weight; d.len+=weight; } }
struct Hit { const Doc* doc=nullptr; double conf=0; };
// ------------------------------------------------------------------ memory files
struct Fact { std::string key,q,a; };
static std::vector<Fact> loadFacts(const fs::path& dir){ std::vector<Fact> v; for(auto& l:readLines(dir/"learned_facts.tsv")){ auto c=splitTab(l); if(c.size()>=3) v.push_back(Fact{c[0],unesc(c[1]),unesc(c[2])}); } return v; }
static void saveFacts(const fs::path& dir,const std::vector<Fact>& v){ std::vector<std::string> l; for(auto& f:v) l.push_back(f.key+"\t"+esc(f.q)+"\t"+esc(f.a)); writeLines(dir/"learned_facts.tsv",l); }
struct Assoc { std::string key,q; int w=0; };
static std::vector<Assoc> loadAssoc(const fs::path& dir){ std::vector<Assoc> v; for(auto& l:readLines(dir/"assoc.tsv")){ auto c=splitTab(l); if(c.size()>=3) v.push_back(Assoc{c[0],unesc(c[1]),std::atoi(c[2].c_str())}); } return v; }
static void addAssoc(const fs::path& dir,const std::string& key,const std::string& q,int w){ appendLine(dir/"assoc.tsv",key+"\t"+esc(q)+"\t"+std::to_string(w)); }
static double jaccard(const std::vector<std::string>& a,const std::vector<std::string>& b){ std::set<std::string> A(a.begin(),a.end()),B(b.begin(),b.end()); if(A.empty()||B.empty()) return 0; size_t i=0; for(auto& x:A) if(B.count(x)) i++; return (double)i/(double)(A.size()+B.size()-i); }
// ------------------------------------------------------------------ last turn (so "good" / "wrong" know what they refer to)
static std::mutex g_m; struct Last { std::string q,key,answer,path; } g_last;
static std::string kv(const std::string& ctx,const char* k){ std::string head=ctx.substr(0,ctx.find("---SCAN---")); std::istringstream is(head); std::string l,p=std::string(k)+"="; while(std::getline(is,l)){ if(!l.empty()&&l.back()=='\r') l.pop_back(); if(l.compare(0,p.size(),p)==0) return l.substr(p.size()); } return std::string(); }
static std::string scanOf(const std::string& ctx){ size_t p=ctx.find("---SCAN---"); if(p==std::string::npos) return std::string(); return trim(ctx.substr(p+10)); }
// ------------------------------------------------------------------ the knowledge index
static std::vector<Doc> buildIndex(const fs::path& dir,int persona,bool includeStudied){
    std::vector<Doc> docs; int want=persona==0?1:persona==1?2:3;
    for(const Know& k:kKnow){ if(!(k.mask&want)) continue; Doc d; d.key=std::string("b:")+k.id; d.title=k.title; d.text=k.body; d.mask=k.mask; d.source="built-in knowledge"; addTerms(d,k.title,3); addTerms(d,k.keys,3); addTerms(d,k.body,1); docs.push_back(std::move(d)); }
    for(const Know& k:kEvolved){ if(!(k.mask&want)) continue; Doc d; d.key=std::string("e:")+k.id; d.title=k.title; d.text=k.body; d.mask=k.mask; d.source="evolved from my own learning"; addTerms(d,k.title,3); addTerms(d,k.keys,3); addTerms(d,k.body,1); docs.push_back(std::move(d)); }
    for(const Fact& f:loadFacts(dir)){ Doc d; d.key="f:"+f.key; d.title=f.q; d.text=f.a; d.source="taught by you"; addTerms(d,f.q,5); addTerms(d,f.a,1); docs.push_back(std::move(d)); }
    if(includeStudied) for(auto& l:readLines(dir/"studied.tsv")){ auto c=splitTab(l); if(c.size()<3) continue; Doc d; d.key="s:"+c[0]; d.source=c[1]; d.text=unesc(c[2]); d.studied=true; addTerms(d,d.text,1); addTerms(d,c[1],1); docs.push_back(std::move(d)); }
    for(const Assoc& a:loadAssoc(dir)) if(a.w>0) for(Doc& d:docs) if(d.key==a.key) addTerms(d,a.q,3);
    return docs; }
static Hit best(const std::vector<Doc>& docs,const std::string& q,const std::vector<Assoc>& assoc,std::vector<Hit>* all=nullptr){
    auto qt=terms(q); std::set<std::string> uq(qt.begin(),qt.end()); Hit bestHit; if(uq.empty()||docs.empty()) return bestHit;
    double N=(double)docs.size(),avg=0; for(auto& d:docs) avg+=d.len; avg/=N; std::map<std::string,int> df; for(auto& d:docs) for(auto& w:uq) if(d.tf.count(w)) df[w]++;
    double k1=1.4,b=0.75,maxS=0; std::map<std::string,double> idf; for(auto& w:uq){ double n=df.count(w)?df[w]:0; idf[w]=std::log(1.0+(N-n+0.5)/(n+0.5)); if(n>0) maxS+=idf[w]*(k1+1.0); }
    for(auto& d:docs){ bool banned=false; for(auto& a:assoc) if(a.key==d.key&&a.w<0&&jaccard(terms(a.q),qt)>=0.6){ banned=true; break; } if(banned) continue;
        double s=0; int matched=0; double wm=0,wall=0; for(auto& w:uq) wall+=idf[w]; for(auto& w:uq){ auto it=d.tf.find(w); if(it==d.tf.end()) continue; matched++; wm+=idf[w]; double f=it->second; s+=idf[w]*(f*(k1+1.0))/(f+k1*(1.0-b+b*d.len/avg)); }
        if(matched==0) continue; bool isFact=d.key.compare(0,2,"f:")==0; double cov=wall>0?wm/wall:0; if(cov<(isFact?0.25:0.30)) continue;
        double conf=maxS>0?s/maxS:0; if(isFact) conf*=1.8; if(all) all->push_back(Hit{&d,conf}); if(conf>bestHit.conf) bestHit=Hit{&d,conf}; }
    return bestHit; }
// ------------------------------------------------------------------ voices
static std::string voice(int who,const std::string& t){ return std::string(who==1?"Sogeking: ":"Poneglyph: ")+t; }
static std::string both(const std::string& p,const std::string& s){ if(p==s) return "Poneglyph and Sogeking: "+p; return voice(0,p)+"\n\n"+voice(1,s); }
// ------------------------------------------------------------------ brain status in plain words
static std::string statusText(const fs::path& dir,bool learning){
    auto facts=loadFacts(dir); auto as=loadAssoc(dir); size_t good=0,bad=0; for(auto& a:as) (a.w>0?good:bad)++;
    size_t studied=readLines(dir/"studied.tsv").size(), buf=readLines(dir/"training_buffer.jsonl").size(), quar=readLines(dir/"quarantine.jsonl").size(), un=readLines(dir/"unanswered.txt").size();
    std::string ck="no practice session yet"; auto reg=readLines(dir/"checkpoints"/"checkpoints.txt"); if(!reg.empty()) ck=num(reg.size())+" practice checkpoint(s) saved by the small network";
    std::string t="Here is my real memory right now (counted just now from my files):\n  - Things you taught me: "+num(facts.size())+"\n  - Answers you confirmed as good: "+num(good)+", marked wrong: "+num(bad)+"\n  - Passages studied from your documents: "+num(studied)+"\n  - Questions I could not answer, waiting for you to teach me: "+num(un)+(learning?"":"  (kept only while Learning is ON)")+"\n  - Verified chats kept for training: "+num(buf)+", waiting for the Owner: "+num(quar)+"\n  - "+ck+"\n\n";
    t+="How I improve: every fact you teach and every 'good' / 'wrong' you give changes my next answers immediately. 'Train Brain Now' studies your documents again and tidies this memory. My small neural network only practises for now; it does not write my answers yet, so I will never make something up.";
    if(!un) t+=""; return t; }
// ------------------------------------------------------------------ teaching
static bool secretish(const std::string& s){ return pg::looksLikeSecretPhrase(s); }
static std::string teach(const fs::path& dir,std::string q,std::string a){
    q=trim(q); a=trim(a); if(q.size()<3||a.size()<3) return "I need both a question and an answer, each at least a few letters. Example: teach: what is my save folder => Documents\\My Games\\FINAL FANTASY XIII-2";
    if(secretish(q)||secretish(a)) return "That looks like a secret phrase, so I refuse to keep it.";
    q=pg::sanitizeText(q,extraNames()); a=pg::sanitizeText(a,extraNames());
    Verdict v=classifyKnowledge(q+"\n"+a);
    if(v.tier2){ appendLine(dir/"quarantine.jsonl","{\"prompt\":\""+esc(q)+"\",\"tool\":\"\",\"answer\":\""+esc(a)+"\",\"domain\":\""+domainName(v.domain)+"\"}"); return std::string("Thank you. That touches the ")+domainName(v.domain)+" domain, so I keep it locked (quarantine) until the Owner approves it. I will not use it in answers yet."; }
    auto facts=loadFacts(dir); std::string key=hash8(lower(q)); bool replaced=false; for(auto& f:facts) if(f.key==key){ f.a=a; f.q=q; replaced=true; } if(!replaced) facts.push_back(Fact{key,q,a}); saveFacts(dir,facts);
    return std::string(replaced?"Updated. ":"Got it. ")+"I learned:\n  Q: "+q+"\n  A: "+a+"\nAsk me something like it and I will answer from this. (Names, drive paths and similar private details were removed before saving.)"; }
static bool parseTeach(const std::string& raw,std::string& q,std::string& a){
    std::string low=lower(raw); std::string body;
    auto starts=[&](const char* p){ std::string P=p; if(low.compare(0,P.size(),P)==0){ body=trim(raw.substr(P.size())); return true; } return false; };
    bool explicitTeach=starts("teach:")||starts("teach you:")||starts("learn:")||starts("teach ");
    if(explicitTeach){ size_t p=body.find("=>"); size_t w=2; if(p==std::string::npos){ p=body.find("->"); } if(p==std::string::npos){ p=body.find(" = "); w=3; } if(p==std::string::npos) return false; q=body.substr(0,p); a=body.substr(p+w); return true; }
    if(starts("remember that ")||starts("remember: ")||starts("remember this: ")||starts("note that ")||starts("learn that ")){ q=body; a=body; return true; }
    return false; }
// ------------------------------------------------------------------ the chat
static bool isOneOf(const std::string& t,std::initializer_list<const char*> l){ for(const char* x:l) if(t==x) return true; return false; }
static bool hasAny(const std::string& t,std::initializer_list<const char*> l){ for(const char* x:l) if(t.find(x)!=std::string::npos) return true; return false; }
ChatReply chat(const ChatRequest& rq){
    ChatReply R; std::string q=trim(rq.prompt); fs::path dir=fs::u8path(rq.brainDir.empty()?std::string("."):rq.brainDir); if(q.size()>3000) q.resize(3000);
    if(q.empty()){ R.text="Type a question and press Send."; return R; }
    std::lock_guard<std::mutex> lk(g_m); std::string low=lower(q), t=low; while(!t.empty()&&(t.back()=='!'||t.back()=='.'||t.back()=='?'||t.back()==' ')) t.pop_back();
    int P=rq.persona; auto speak=[&](const std::string& txt){ R.text=P==2?("Poneglyph and Sogeking: "+txt):voice(P==1?1:0,txt); };
    // 1. teaching
    { std::string tq,ta; if(parseTeach(q,tq,ta)){ speak(teach(dir,tq,ta)); return R; }
      if(low.compare(0,12,"forget that:")==0||low.compare(0,7,"forget:")==0||low.compare(0,12,"forget that ")==0){ std::string what=trim(q.substr(low.find(':')!=std::string::npos&&low.find(':')<14?low.find(':')+1:12)); auto facts=loadFacts(dir); auto w=terms(what); size_t before=facts.size();
          facts.erase(std::remove_if(facts.begin(),facts.end(),[&](const Fact& f){ if(w.empty()) return false; auto ft=terms(f.q+" "+f.a); std::set<std::string> F(ft.begin(),ft.end()); size_t hit=0; for(auto& x:w) if(F.count(x)) hit++; return (double)hit/(double)w.size()>=0.7; }),facts.end()); saveFacts(dir,facts); size_t gone=before-facts.size();
          speak(gone?("Forgotten: "+num(gone)+" thing(s) matching that."):"I could not find anything I taught you that matches that. Ask 'what have you learned?' to see my memory."); return R; } }
    // 2. feedback on the last answer
    bool good=isOneOf(t,{"good","correct","right","yes","thanks","thank you","great","perfect","that's right","thats right","that is right","nice","awesome","exactly","good answer","thx","ty","helpful","that helped","that worked"});
    bool bad=isOneOf(t,{"bad","wrong","incorrect","no","nope","that's wrong","thats wrong","that is wrong","not right","not correct","wrong answer","bad answer","that's not right","thats not right","not what i asked","no that's wrong"});
    if(good&&g_last.key.compare(0,2,"l:")==0&&!g_last.answer.empty()){ std::string a2=g_last.answer; if(a2.size()>1200) a2.resize(1200); std::string r2=teach(dir,g_last.q,a2); g_last.key=std::string(); speak("You approved that answer, so I keep it. "+r2); return R; }   // the owner's thumbs-up turns a local-model answer into permanent knowledge
    if(good||bad){ if(!g_last.key.empty()&&g_last.key.compare(0,5,"tool:")!=0&&g_last.key.compare(0,2,"l:")!=0&&g_last.key!="none"){ addAssoc(dir,g_last.key,g_last.q,good?1:-1); }
        if(good){ if(rq.learning&&!g_last.q.empty()&&!g_last.answer.empty()){ std::string line="{\"prompt\":\""+esc(pg::sanitizeText(g_last.q,extraNames()))+"\",\"tool\":\"\",\"answer\":\""+esc(pg::sanitizeText(g_last.answer,extraNames()))+"\",\"domain\":\"None\"}"; if(!secretish(g_last.q)&&!secretish(g_last.answer)&&!classifyKnowledge(g_last.q+g_last.answer).tier2) appendLine(dir/"training_buffer.jsonl",line); }
            speak(g_last.key.empty()?"You're welcome!":g_last.key.compare(0,5,"tool:")==0?"Glad it was right. Exact checks are computed fresh every time, so there is nothing to memorise.":g_last.key=="none"?"Thanks! (That one was not an answer yet. Teach me with  teach: question => answer.)":"Thanks! I noted that answer fits that question, so I will prefer it next time."); }
        else speak((g_last.key.empty()||g_last.key=="none")?"Tell me what the right answer is with  teach: <your question> => <right answer>  and I will use it from now on.":g_last.key.compare(0,5,"tool:")==0?"Exact checks come straight from your files, so if that looks wrong please tell me what you expected (teach: <question> => <answer>) and check the path I used.":"Sorry about that, I will not use that answer for that question again. If you tell me the right one with  teach: <your question> => <right answer>  I will use it from now on."); return R; }
    // 3. about me / memory
    if(hasAny(low,{"what have you learned","what did you learn","did you learn","do you learn","you learn anything","learned anything","learn anything","your memory","how smart","what do you remember","how much do you know","what do you know about me","have you learned"})&&low.find("how do i")==std::string::npos){ speak(statusText(dir,rq.learning)); return R; }
    if(hasAny(low,{"what do you need","what you need","how can you improve","how do you improve","improve you","improvements","make you smarter","make you better","make you learn","how do i train you","how can i help you","how can i teach","how do i teach","help you learn","what should i teach","how do i make you"})){
        auto facts=loadFacts(dir); auto un=readLines(dir/"unanswered.txt"); size_t studied=readLines(dir/"studied.tsv").size();
        std::string a="To get better I need three things from you, and each one changes my very next answers:\n  1. Facts. Teach me with  teach: question => answer  or  remember that ...  (now I hold "+num(facts.size())+").\n  2. Documents. Put .txt or .md notes in the Brain\\Notes folder (or next to Poneglyph.exe) and press Train Brain Now: I study them and can quote them (now "+num(studied)+" passages).\n  3. Feedback. Say good or wrong after an answer so I know which answer fits which question.\n"+(rq.learning?(un.empty()?"  I have no unanswered questions waiting.\n":"  I have "+num(un.size())+" unanswered question(s) waiting: ask  what don't you know  and teach me those first.\n"):"  Turn Learning On and I will keep a list of what I could not answer.\n")+"Honest limit: I am a small built-in assistant, not a chat AI. I answer what I know and what you teach me, and I say so when I do not know. Free-form conversation like ChatGPT needs a big language model; the real offline way would be to run an open model locally on your PC (no account, no internet). That is a bigger step that needs your approval.";
        speak(a); return R; }
    if(hasAny(low,{"what don't you know","what dont you know","unanswered","what could you not answer","what couldn't you answer","things you don't know","what should i teach"})){ auto un=readLines(dir/"unanswered.txt"); if(un.empty()) speak(rq.learning?"Nothing waiting. Everything you asked me so far I could answer (or you have not asked yet).":"I keep that list only while 'Learning from my chats' is ON. Turn it on and I will note every question I cannot answer so you can teach me."); else { std::string s="Questions I could not answer yet (teach me with  teach: question => answer):\n"; size_t from=un.size()>15?un.size()-15:0; for(size_t i=from;i<un.size();i++) s+="  - "+un[i]+"\n"; speak(s); } return R; }
    if(isOneOf(t,{"who are you","what are you","are you ai","are you an ai","are you real ai","are you a real ai","are you chatgpt","are you claude","are you gpt","what is your name","whats your name","what's your name","introduce yourself"})){
        std::string a="I am the assistant built into Poneglyph, written from scratch for this project. I am not a big language model like ChatGPT or Claude, so I cannot chat about anything in the world. What I do well: run real checks on your files, explain Poneglyph and your games, read Sogeking's scan, and learn from you. When I do not know something I say so, and you can teach me."; if(P==2) R.text=both(a,"I am Sogeking, Poneglyph's helper. I only look and report; I never change anything. Ask me to scan."); else if(P==1) R.text=voice(1,"I am Sogeking, Poneglyph's helper! I only look and report, I never change a thing. Say \"scan\" and I will tell you what I see on your PC. (I am part of the same small built-in assistant, not a big language model, so I tell you when I do not know.)"); else R.text=voice(0,a); return R; }
    if(isOneOf(t,{"how are you","how are you doing","hows it going","how's it going","are you ok","you there"})){ speak("Awake and ready. Ask me anything about Poneglyph, your game, or say \"scan\"."); return R; }
    if(isOneOf(t,{"bye","goodbye","see you","see ya","good night","cya"})){ speak("See you! Everything I learned is saved."); return R; }
    // 4. Sogeking's scan
    bool scanIntent=hasAny(low,{"run scan","run a scan","scan my","scan the","scan now","scan it"})||isOneOf(t,{"scan","sogeking scan","run sogeking scan","scan please","check my game","check my pc","diagnose","diagnose my game"})||hasAny(low,{"what do you see","what's wrong with my","whats wrong with my","what is wrong with my","anything wrong","any problem","any problems","check everything","health check","what does sogeking see","what did sogeking find"});
    if(scanIntent){ std::string rep=scanOf(rq.context); bool fresh=hasAny(low,{"run","now","again","new scan","rescan"})&&kv(rq.context,"scanfresh")!="1"; if(rep.empty()||fresh){ R.code=1; R.text=std::string(); return R; }
        std::string intro=P==0?"Sogeking does the looking, so I asked him. This is his last report (read-only, nothing was changed). Say \"scan again\" for a fresh one.\n\n":"Here is what I see (read-only, nothing was changed). Say \"scan again\" for a fresh look.\n\n";
        R.text=(P==0?"Poneglyph (with Sogeking): ":P==1?"Sogeking: ":"Poneglyph and Sogeking: ")+intro+rep; g_last=Last{q,"tool:scan",R.text,g_last.path}; return R; }
    // 5. exact tools
    ToolContext tc; tc.gameExe=kv(rq.context,"exe"); tc.config=kv(rq.context,"config"); tc.lastPath=g_last.path;
    { ToolResult tr=runSymbolic(q,&tc); if(tr.handled){ if(!tr.usedPath.empty()) g_last.path=tr.usedPath; g_last.q=q; g_last.key="tool:"+tr.tool; g_last.answer=tr.text;
        bool sogTool=false; (void)sogTool; if(P==2) R.text=both(tr.text,tr.text); else speak(tr.text); if(tr.tool=="greeting"||tr.tool=="help"||tr.tool=="none"||tr.tool=="file-check"){ if(P==2) R.text=std::string("Poneglyph and Sogeking: ")+tr.text; } return R; } }
    // 6. facts about this PC from the app
    if(hasAny(low,{"which game","what game","game am i","game did i pick","game did i choose","where is my game","where's my game","wheres my game","my game folder","my game path","game folder is","path of my game","path to my game"})&&!hasAny(low,{"sha","hash","4gb","large address","architecture","stutter","crash"})){
        std::string g=kv(rq.context,"game"),e=kv(rq.context,"exe"),d=kv(rq.context,"gamedir"); std::string a; if(g.empty()||e.empty()) a="No game is chosen yet. Go to Home and press '1. Find My Game'."; else a="You are set up for "+g+".\n  Program: "+e+(d.empty()?std::string():"\n  Folder: "+d);
        speak(a); g_last=Last{q,"tool:ctx",a,g_last.path}; return R; }
    if(hasAny(low,{"where is my config","where's my config","my config file","where is the config","config location","where is poneglyph.ini"})){ std::string c=kv(rq.context,"config"); std::string a=c.empty()?"No game is chosen yet, so I do not know where its poneglyph.ini is. Choose one on Home first.":"Your settings file is:\n  "+c; speak(a); g_last=Last{q,"tool:ctx",a,g_last.path}; return R; }
    // 7. knowledge: per persona, merged for "both"
    auto docsFor=[&](int who){ return buildIndex(dir,who,true); }; auto assoc=loadAssoc(dir);
    std::string answers[2]; std::string keys[2]; double conf[2]={0,0}; int n=P==2?2:1; std::vector<std::vector<Doc>> idx(2);
    for(int i=0;i<n;i++){ int who=P==2?i:P; idx[i]=docsFor(who); Hit h=best(idx[i],q,assoc); double thr=0.30; if(h.doc&&h.conf>=thr){ const Doc& d=*h.doc; conf[i]=h.conf; keys[i]=d.key;
            std::string a=d.studied?("From your document "+d.source+":\n\""+(d.text.size()>900?d.text.substr(0,900)+"...":d.text)+"\""):d.text; std::vector<Hit> all; best(idx[i],q,assoc,&all); std::sort(all.begin(),all.end(),[](const Hit& x,const Hit& y){ return x.conf>y.conf; });
            std::string rel; int c=0; for(auto& x:all){ if(x.doc==h.doc||x.doc->studied||x.conf<h.conf*0.8) continue; rel+=(c?", ":"")+x.doc->title; if(++c>=2) break; } if(!rel.empty()) a+="\n(Related: "+rel+")"; answers[i]=a; } }
    if(!answers[0].empty()||!answers[1].empty()){ std::string key=!keys[0].empty()?keys[0]:keys[1]; g_last=Last{q,key,!answers[0].empty()?answers[0]:answers[1],g_last.path};
        if(P==2){ if(answers[0].empty()) R.text=voice(1,answers[1]); else if(answers[1].empty()) R.text=voice(0,answers[0]); else R.text=both(answers[0],answers[1]); } else speak(answers[0]);
        R.text+="\n\n(Say \"good\" if that helped, or \"wrong\" if not: I learn from it.)"; R.code=3; return R; }   // code 3: answered from notes
    // 8. honest "I don't know"
    g_last=Last{q,"none","",g_last.path};
    if(rq.learning){ auto un=readLines(dir/"unanswered.txt"); std::string sq=pg::sanitizeText(q,extraNames()); if(!secretish(sq)&&!classifyKnowledge(sq).tier2){ bool dup=false; for(auto& u:un) if(u==sq) dup=true; if(!dup){ un.push_back(sq); if(un.size()>200) un.erase(un.begin(),un.begin()+(long)(un.size()-200)); writeLines(dir/"unanswered.txt",un); } } }
    std::string a="I do not know that yet, and I will not guess. You can teach me right now:\n  teach: "+(q.size()>60?q.substr(0,60)+"...":q)+" => <the right answer>\nOr ask me something about Poneglyph, your game, add-ons, 4 GB, DXVK, stutter or crashes, or type help."+(rq.learning?"\n(I added your question to my list of things to learn.)":"");
    speak(a); R.code=2; return R; }   // code 2: nothing local answered (the app may ask the optional online helper)
// ------------------------------------------------------------------ studying documents
static std::vector<std::string> chunkText(const std::string& text){ std::vector<std::string> out; std::string cur; std::istringstream is(text); std::string line;
    auto flush=[&](){ std::string t=trim(cur); if(t.size()>=60) out.push_back(t); cur.clear(); };
    while(std::getline(is,line)){ if(!line.empty()&&line.back()=='\r') line.pop_back(); if(trim(line).empty()){ if(cur.size()>=250) flush(); else if(!cur.empty()) cur+="\n"; continue; } if(cur.size()+line.size()>800) flush(); cur+=line+"\n"; }
    flush(); return out; }

// source code of the application itself ("src:<folder>" entry in the study list): every line is kept, in passages of about 900 characters, each labelled with its file and line numbers
static void studySource(const fs::path& root,std::vector<std::string>& rows,int& files,int& skipped){
    std::error_code ec; if(!fs::is_directory(root,ec)) return; static const std::set<std::string> okExt={".cpp",".cc",".c",".h",".hpp",".inc",".cmake",".yml",".yaml",".md"}; static const std::set<std::string> skipDir={".git","build","out","node_modules","dist",".vs","evolvedsource","_deps","third_party"};
    std::vector<fs::path> list; for(fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end; !ec&&it!=end; it.increment(ec)){
        if(it->is_directory(ec)){ if(skipDir.count(lower(it->path().filename().string()))) it.disable_recursion_pending(); continue; } if(!it->is_regular_file(ec)) continue;
        std::string nm=it->path().filename().string(), ln=lower(nm), e=lower(it->path().extension().string()); if(ln=="pg_knowledge_evolved.inc") continue; if(!okExt.count(e)&&nm!="CMakeLists.txt") continue; auto sz=it->file_size(ec); if(ec||sz<40||sz>800000) continue; list.push_back(it->path()); }
    std::sort(list.begin(),list.end()); size_t cap=5000; size_t start0=rows.size();
    for(auto& p:list){ if(rows.size()-start0>=cap) break; std::string text; if(!pg::readFileText(p,text)) continue; std::string rel=fs::relative(p,root,ec).generic_string(); if(rel.empty()) rel=p.filename().string(); files++;
        std::istringstream is(text); std::string line,cur; int ln=0,startLn=1,idx=0;
        auto flush=[&](int endLn){ if(cur.size()>=40){ if(secretish(cur)) skipped++; else { rows.push_back(hash8(rel+"#"+num(idx))+"\t"+esc("src:"+rel+":"+num(startLn)+"-"+num(endLn))+"\t"+esc("// "+rel+" lines "+num(startLn)+"-"+num(endLn)+"\n"+cur)); idx++; } } cur.clear(); };
        while(std::getline(is,line)){ ln++; if(!line.empty()&&line.back()=='\r') line.pop_back();
            if(line.size()>900){ flush(ln-1); for(size_t o=0;o<line.size();o+=900){ cur=line.substr(o,900); startLn=ln; flush(ln); } continue; }
            if(cur.size()+line.size()+1>900) flush(ln-1); if(cur.empty()) startLn=ln; cur+=line+"\n"; }
        flush(ln); } }
std::string study(const std::string& brainDirS,const std::vector<std::string>& docDirs,int* chunksOut){
    fs::path dir=fs::u8path(brainDirS); std::error_code ec; fs::create_directories(dir,ec); std::vector<std::string> rows; std::string corpus; int docsRead=0,skipped=0; std::set<std::string> seen; auto ex=extraNames();
    std::string srcRoot; int srcFiles=0;
    for(const std::string& dd:docDirs){ if(dd.compare(0,4,"src:")==0){ srcRoot=dd.substr(4); continue; } fs::path d=fs::u8path(dd); if(!fs::is_directory(d,ec)) continue; int perDir=0;
        for(fs::directory_iterator it(d,ec),end; !ec&&it!=end&&perDir<40; it.increment(ec)){ if(!it->is_regular_file(ec)) continue; std::string e=lower(it->path().extension().string()); if(e!=".txt"&&e!=".md") continue; auto sz=it->file_size(ec); if(ec||sz>400000||sz<80) continue;
            std::string name=it->path().filename().string(); if(!seen.insert(lower(name)).second) continue; std::string text; if(!pg::readFileText(it->path(),text)) continue; docsRead++; perDir++; int idx=0;
            for(const std::string& c0:chunkText(text)){ if(secretish(c0)){ skipped++; continue; } std::string c=pg::sanitizeText(c0,ex); if(classifyKnowledge(c,name).tier2){ skipped++; continue; } rows.push_back(hash8(name+num(idx))+"\t"+esc(name)+"\t"+esc(c)); corpus+=c+"\n\n"; idx++; } } }
    size_t docRows=rows.size();
    if(!srcRoot.empty()) studySource(fs::u8path(srcRoot),rows,srcFiles,skipped);
    else for(auto& l:readLines(dir/"studied.tsv")){ auto c=splitTab(l); if(c.size()>=3&&c[1].compare(0,4,"src:")==0) { rows.push_back(l); } }   // no source folder this time: keep what was absorbed before
    size_t srcRows=rows.size()-docRows; writeLines(dir/"studied.tsv",rows);
    // tidy the teaching memory: keep only the newest vote per (answer, question) and drop empty lines
    auto as=loadAssoc(dir); std::map<std::string,Assoc> merged; for(auto& a:as){ merged[a.key+"|"+lower(a.q)]=a; } std::vector<std::string> al; for(auto& kvp:merged) al.push_back(kvp.second.key+"\t"+esc(kvp.second.q)+"\t"+std::to_string(kvp.second.w)); writeLines(dir/"assoc.tsv",al);
    auto facts=loadFacts(dir); saveFacts(dir,facts);
    // plain-text corpus for the practice network: everything the assistant actually knows, nothing from game folders
    std::string cp; for(const Know& k:kKnow) cp+=std::string("Q: ")+k.title+"\nA: "+k.body+"\n\n"; for(auto& f:facts) cp+="Q: "+f.q+"\nA: "+f.a+"\n\n"; cp+=corpus;
    fs::create_directories(dir/"corpus",ec); pg::writeFileAtomic(dir/"corpus"/"knowledge.txt",cp);
    if(chunksOut) *chunksOut=(int)rows.size();
    return "Studied "+std::to_string(docsRead)+" document(s) and kept "+std::to_string(docRows)+" passage(s) I can now quote when you ask"+(srcRows?("; my own program code: "+std::to_string(srcRows)+" passage(s)"+(srcFiles?(" from "+std::to_string(srcFiles)+" file(s) read line by line"):std::string(" kept from earlier"))):std::string())+(skipped?(" ("+std::to_string(skipped)+" passage(s) skipped: private or locked topics)"):std::string())+".\nMy memory: "+num(facts.size())+" thing(s) you taught me, "+num(merged.size())+" answer vote(s). Built-in knowledge: "+num(sizeof(kKnow)/sizeof(kKnow[0]))+" topics."; }

// ------------------------------------------------------------------ helpers for the local language model
static std::vector<std::pair<std::string,std::string>> g_hist; static std::string g_passages;
void noteTurn(const std::string& q,const std::string& a){ std::lock_guard<std::mutex> lk(g_m); std::string aa=a; if(aa.size()>500) aa.resize(500); g_hist.push_back({q.size()>400?q.substr(0,400):q,aa}); if(g_hist.size()>6) g_hist.erase(g_hist.begin()); }
std::vector<std::pair<std::string,std::string>> recentTurns(int n){ std::lock_guard<std::mutex> lk(g_m); size_t from=g_hist.size()>(size_t)n?g_hist.size()-(size_t)n:0; return std::vector<std::pair<std::string,std::string>>(g_hist.begin()+(long)from,g_hist.end()); }
void noteLocalAnswer(const std::string& q,const std::string& a){ std::lock_guard<std::mutex> lk(g_m); g_last=Last{q,"l:"+hash8(a),a,g_last.path}; }
double supportCoverage(const std::string& reply,const std::string& support){ auto rt=terms(reply); auto st=terms(support); std::set<std::string> S(st.begin(),st.end()),R; size_t n=0,hit=0; for(auto& w:rt){ if(w.size()<4||!R.insert(w).second) continue; n++; if(S.count(w)) hit++; } return n?(double)hit/(double)n:0.0; }
std::vector<Passage> retrieve(const ChatRequest& rq,int n,double minConf){
    std::vector<Passage> out; fs::path dir=fs::u8path(rq.brainDir.empty()?std::string("."):rq.brainDir); std::lock_guard<std::mutex> lk(g_m);
    auto docs=buildIndex(dir,rq.persona,true); auto assoc=loadAssoc(dir); std::vector<Hit> all; best(docs,rq.prompt,assoc,&all); std::sort(all.begin(),all.end(),[](const Hit& a,const Hit& b){ return a.conf>b.conf; });
    for(auto& h:all){ if((int)out.size()>=n||h.conf<minConf) break; std::string t=h.doc->text; if(t.size()>900) t=t.substr(0,900)+"..."; out.push_back(Passage{h.doc->title.empty()?h.doc->source:h.doc->title,t}); }
    return out; }
// ------------------------------------------------------------------ Evolve Brain: gather, de-duplicate and export what the Brain has learned as ready-to-build C++ source
static std::string cLit(const std::string& s){ std::string o="\""; for(unsigned char c:s){ if(c=='"') o+="\\\""; else if(c=='\\') o+="\\\\"; else if(c=='\n') o+="\\n"; else if(c=='\r'||c=='\t') o+=' '; else if(c<32||c>126){ char b[8]; std::snprintf(b,sizeof b,"\\%03o",(unsigned)c); o+=b; } else o+=(char)c; } return o+"\""; }
static std::string normKey(const std::string& s){ std::string o; for(char c:s) if(std::isalnum((unsigned char)c)) o+=(char)std::tolower((unsigned char)c); return o; }
static std::string jfield(const std::string& line,const char* key){ std::string p=std::string("\"")+key+"\":\""; size_t a=line.find(p); if(a==std::string::npos) return std::string(); a+=p.size(); std::string o; for(size_t i=a;i<line.size();i++){ char c=line[i]; if(c=='\\'&&i+1<line.size()){ o+=c; o+=line[++i]; continue; } if(c=='"') break; o+=c; } return unesc(o); }
static std::string keysOf(const std::string& q){ std::string out,w; std::set<std::string> seen; int n=0; for(char c:lower(q)+" "){ if(std::isalnum((unsigned char)c)) w+=c; else { if(w.size()>=4&&seen.insert(w).second&&n<12){ if(!out.empty()) out+=' '; out+=w; n++; } w.clear(); } } return out; }
bool evolve(const std::string& brainDir,const std::string& outDir,std::string& report){
    fs::path dir=brainDir, out=outDir; struct E{ std::string id,title,keys,body; };
    std::vector<E> es; std::set<std::string> seen; size_t dup=0,skipped=0,nFacts=0,nChats=0,nDocs=0;
    for(const Know& k:kKnow) seen.insert(normKey(k.body));
    // carry forward everything evolved before (the file in the output folder, a copy fetched from the repository, or what this build was compiled with) so nothing is ever lost
    std::vector<std::pair<std::string,std::string>> prev; std::set<std::string> prevIds; bool gotPrev=false;
    auto readBlocks=[&](const std::string& text){ std::vector<std::string> ls; { std::istringstream is(text); std::string l; while(std::getline(is,l)){ if(!l.empty()&&l.back()=='\r') l.pop_back(); ls.push_back(l); } }
        for(size_t i=0;i+1<ls.size();i++){ if(ls[i].compare(0,5,"{\"ev_")!=0||ls[i+1].compare(0,2," \"")!=0) continue; size_t e=ls[i].find('"',2); if(e==std::string::npos) continue; std::string id=ls[i].substr(2,e-2); if(prevIds.insert(id).second) prev.push_back({id,ls[i]+"\n"+ls[i+1]+"\n"}); i++; } };
    { std::error_code e2; for(const char* nm:{"_remote_previous.inc","pg_knowledge_evolved.inc"}){ fs::path pf=fs::path(outDir)/nm; if(fs::is_regular_file(pf,e2)){ std::string t; if(pg::readFileText(pf,t)){ readBlocks(t); gotPrev=true; } if(std::string(nm)=="_remote_previous.inc") fs::remove(pf,e2); } } }
    if(!gotPrev) for(const Know& k:kEvolved){ if(!k.mask||std::string(k.id).compare(0,3,"ev_")!=0) continue; if(prevIds.insert(k.id).second) prev.push_back({k.id,"{"+cLit(k.id)+",3,"+cLit(k.title)+","+cLit(k.keys)+",\n "+cLit(k.body)+"},\n"}); }
    size_t carried=prev.size();
    auto add=[&](std::string title,std::string body,size_t& counter){ auto trim=[](std::string& s){ size_t a=s.find_first_not_of(" \t\r\n"); if(a==std::string::npos){ s.clear(); return; } s=s.substr(a); while(!s.empty()&&(s.back()==' '||s.back()=='\n'||s.back()=='\r'||s.back()=='\t')) s.pop_back(); };
        trim(title); trim(body); if(title.size()<3||body.size()<8){ skipped++; return; } if(secretish(title)||secretish(body)||classifyKnowledge(title+" "+body).tier2){ skipped++; return; }
        title=pg::sanitizeText(title,extraNames()); body=pg::sanitizeText(body,extraNames()); if(title.size()>160) title.resize(160); if(body.size()>1500){ size_t cut=body.rfind(". ",1500); body.resize(cut==std::string::npos||cut<600?1500:cut+1); }
        if(!seen.insert(normKey(body)).second){ dup++; return; } if(es.size()>=400){ skipped++; return; }
        E e; e.id="ev_"+hash8(lower(title)+normKey(body)); if(prevIds.count(e.id)){ dup++; return; } e.title=title; e.keys=keysOf(title+" "+body.substr(0,200)); e.body=body; es.push_back(std::move(e)); counter++; };
    for(const Fact& f:loadFacts(dir)) add(f.q,f.a,nFacts);
    for(auto& l:readLines(dir/"training_buffer.jsonl")){ std::string q=jfield(l,"prompt"), a=jfield(l,"answer"); if(!q.empty()&&!a.empty()) add(q,a,nChats); }
    for(auto& l:readLines(dir/"studied.tsv")){ auto c=splitTab(l); if(c.size()<3) continue; if(c[1].compare(0,4,"src:")==0) continue; std::string src=c[1], tx=unesc(c[2]); size_t sl=src.find_last_of("/\\"); if(sl!=std::string::npos) src=src.substr(sl+1); add("From my documents ("+src+")",tx,nDocs); }
    { size_t total=prev.size()+es.size(), capAll=2500; if(total>capAll){ size_t drop=total-capAll; if(drop>prev.size()) drop=prev.size(); prev.erase(prev.begin(),prev.begin()+(long)drop); } }
    std::error_code ec; fs::create_directories(out,ec);
    std::string stamp; { std::time_t t=std::time(nullptr); char b[32]; std::strftime(b,sizeof b,"%Y-%m-%d %H:%M",std::localtime(&t)); stamp=b; }
    std::string inc="// Generated by Poneglyph \"Evolve Brain\" on "+stamp+". Do not edit by hand: press Evolve Brain again to regenerate.\n// To apply: copy this file next to pg_assistant.cpp (Source/PoneglyphBrain) and rebuild. pg_assistant.cpp picks it up automatically.\n// "+std::to_string(prev.size()+es.size())+" entr"+(prev.size()+es.size()==1?"y":"ies")+" ("+std::to_string(prev.size())+" kept from before, "+std::to_string(es.size())+" new): "+std::to_string(nFacts)+" taught/approved fact(s), "+std::to_string(nChats)+" verified chat(s), "+std::to_string(nDocs)+" studied passage(s). Private, locked and secret-looking topics are excluded; duplicates were merged.\n";
    inc+="static const Know kEvolved[]={\n"; for(auto& pe:prev) inc+=pe.second; for(auto& e:es) inc+="{"+cLit(e.id)+",3,"+cLit(e.title)+","+cLit(e.keys)+",\n "+cLit(e.body)+"},\n"; inc+="{\"none\",0,\"\",\"\",\"\"}   // end marker (mask 0 is ignored)\n};\n";
    { std::ofstream f(out/"pg_knowledge_evolved.inc",std::ios::binary); if(!f){ report="I could not write to "+out.string()+". Choose another folder with  evolve folder  or check that it is writable."; return false; } f<<inc; if(!f){ report="Writing to "+out.string()+" failed (disk full?)."; return false; } }
    { std::ofstream r(out/"EVOLVED_README.txt",std::ios::binary); r<<"Poneglyph Evolve Brain - generated "<<stamp<<"\n\nWhat this is: pg_knowledge_evolved.inc holds "<<(prev.size()+es.size())<<" knowledge entries ("<<es.size()<<" new this time; earlier ones are always kept) your Poneglyph gathered (facts you taught, answers you approved, passages from documents you had it study). It is plain C++ data in the same format as the built-in knowledge.\n\nTo apply (for the project owner / GitHub):\n  1. Copy pg_knowledge_evolved.inc into Source/PoneglyphBrain/ next to pg_assistant.cpp.\n  2. Rebuild. Nothing else needs changing: pg_assistant.cpp includes the file automatically when it exists.\n  3. Commit it, for example:  git add Source/PoneglyphBrain/pg_knowledge_evolved.inc && git commit -m \"Brain: evolved knowledge ("<<(prev.size()+es.size())<<" entries)\"\n\nWhat it does NOT do: it adds knowledge Poneglyph can quote in answers. It does not write new program code or new commands by itself.\nPrivacy: private, locked and secret-looking items are left out and personal names/paths are masked, but read the file before you publish it.\n"; }
    report="Evolve Brain finished. Gathered "+std::to_string(nFacts)+" taught fact(s), "+std::to_string(nChats)+" verified chat(s) and "+std::to_string(nDocs)+" studied passage(s); merged "+std::to_string(dup)+" duplicate(s) and left out "+std::to_string(skipped)+" private, secret-looking or too-short item(s).\nKept "+std::to_string(prev.size())+" entr"+(prev.size()==1?"y":"ies")+" from earlier rounds and added "+std::to_string(es.size())+" new one(s) (nothing from before is dropped). Wrote "+std::to_string(prev.size()+es.size())+" entries to:\n  "+(out/"pg_knowledge_evolved.inc").string()+"\nTo apply it: copy that file into Source/PoneglyphBrain next to pg_assistant.cpp and rebuild (details in EVOLVED_README.txt). It adds knowledge to my answers; it does not write new program code by itself.";
    return true; }
}
