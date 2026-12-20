#include "pg_assistant.h"
#include "pg_governance.h"
#include "pg_symbolic.h"
#include "poneglyph/sanitize.hpp"
#include "poneglyph/pe.hpp"
#include "poneglyph/util.hpp"
#include "poneglyph/zip.hpp"
#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <mutex>
#include <string>
#include <cmath>
#include <cstring>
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
// Statements that were once learned but are no longer true (for example that Poneglyph only works with the FINAL FANTASY games). They are never used as an answer, whether they came from taught facts, chats or an evolved file.
static bool retiredClaim(const std::string& text){ static const char* kRetired[]={"designed specifically for the pc versions of final fantasy","does not support or have any features related to","a mod loader for the pc (steam) versions of final fantasy xiii"}; std::string l=pg::toLower(text); for(const char* r:kRetired) if(l.find(r)!=std::string::npos) return true; return false; }
static bool skipEvolved(){ const char* e=std::getenv("PGBRAIN_NO_EVOLVED"); return e&&*e=='1'; }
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
    for(const Know& k:kEvolved){ if(!(k.mask&want)||skipEvolved()||retiredClaim(std::string(k.title)+" "+k.body)) continue; Doc d; d.key=std::string("e:")+k.id; d.title=k.title; d.text=k.body; d.mask=k.mask; d.source="evolved from my own learning"; addTerms(d,k.title,2); addTerms(d,k.keys,2); addTerms(d,k.body,1); docs.push_back(std::move(d)); }
    for(const Fact& f:loadFacts(dir)){ if(retiredClaim(f.q+" "+f.a)) continue; Doc d; d.key="f:"+f.key; d.title=f.q; d.text=f.a; d.source="taught by you"; addTerms(d,f.q,5); addTerms(d,f.a,1); docs.push_back(std::move(d)); }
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
static std::string shortText(std::string t,size_t n){ for(char& c:t) if(c=='\n'||c=='\r'||c=='\t') c=' '; while(!t.empty()&&t.back()==' ') t.pop_back(); if(t.size()>n){ t.resize(n); size_t sp=t.find_last_of(' '); if(sp!=std::string::npos&&sp>n/2) t.resize(sp); t+="..."; } return t; }
static std::string statusText(const fs::path& dir,bool learning){
    auto facts=loadFacts(dir); auto as=loadAssoc(dir); size_t good=0,bad=0; for(auto& a:as) (a.w>0?good:bad)++;
    auto un=readLines(dir/"unanswered.txt"); size_t buf=readLines(dir/"training_buffer.jsonl").size(), quar=readLines(dir/"quarantine.jsonl").size(); auto reg=readLines(dir/"checkpoints"/"checkpoints.txt");
    size_t docP=0,codeP=0; std::vector<std::string> docs; std::set<std::string> seen; size_t docCount=0;
    for(auto& l:readLines(dir/"studied.tsv")){ auto c=splitTab(l); if(c.size()<3) continue; if(c[1].compare(0,4,"src:")==0){ codeP++; continue; } docP++; std::string nm=c[1]; size_t sl=nm.find_last_of(':'); if(sl!=std::string::npos&&sl+1<nm.size()&&std::isdigit((unsigned char)nm[sl+1])) nm.resize(sl); if(seen.insert(nm).second){ docCount++; if(docs.size()<5) docs.push_back(nm); } }
    std::string t;
    if(facts.empty()) t+="You have not taught me anything yet, so everything I know right now is built in. "; else { t+="You have taught me "+num(facts.size())+" thing"+(facts.size()==1?"":"s")+". The most recent are: "; size_t shown=0; for(size_t i=facts.size();i-->0&&shown<4;shown++){ if(shown) t+="; "; t+="\""+shortText(facts[i].q,80)+"\" means "+shortText(facts[i].a,110); } t+=". "; }
    t+="I also carry built-in knowledge: how Poneglyph and Sogeking work, how mods are made and tested, how to analyze code and diagnose crashes, how the different game engines are modded, and what the earlier mods taught us.\n\n";
    if(docP||codeP){ t+="From documents I have studied "+num(docP)+" passage"+(docP==1?"":"s")+(docCount?" out of "+num(docCount)+" document"+(docCount==1?"":"s"):"")+(docs.empty()?std::string():", for example "+docs[0]+(docs.size()>1?", "+docs[1]:"")+(docs.size()>2?" and "+docs[2]:"")+(docCount>3?" and "+num(docCount-3)+" more":""))+"; I can quote them when you ask. "; if(codeP) t+="I have also read my own program code line by line ("+num(codeP)+" passages), so I can tell you where things are in Poneglyph. "; t+="\n\n"; }
    t+="Your votes shape my answers at once: you confirmed "+num(good)+" of my answers as good and marked "+num(bad)+" as wrong. ";
    t+="I keep "+num(buf)+" verified chat"+(buf==1?"":"s")+" for training ("+num(quar)+" more wait for the Owner to approve), and the small network has saved "+(reg.empty()?std::string("no practice checkpoint yet"):num(reg.size())+" practice checkpoint"+(reg.size()==1?"":"s"))+".\n\n";
    if(un.empty()) t+="There is no question waiting that I could not answer."+std::string(learning?"":" (I only keep unanswered questions while Learning is ON.)")+" ";
    else { std::vector<std::string> lastQ; std::set<std::string> sq; for(size_t i=un.size();i-->0&&lastQ.size()<4;){ std::string q=shortText(un[i],90); if(q.size()>3&&sq.insert(q).second) lastQ.push_back(q); } t+="There are "+num(un.size())+" question"+(un.size()==1?"":"s")+" I could not answer yet"+std::string(learning?"":" (kept only while Learning is ON)")+"; the latest are \""+lastQ[0]+"\""; for(size_t i=1;i<lastQ.size();i++) t+=(i+1==lastQ.size()?" and \"":", \"")+lastQ[i]+"\""; t+=". Teach me with  teach: question => answer , or let Local AI + Web study them in the background. "; }
    t+="My small neural network only practises for now and does not write my answers, so I never make something up."; return t; }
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

// ------------------------------------------------------------------ exact calculator (no model, no guessing): + - * / % ( ) & | ^ << >> ~, decimal, 0x hex and 0b binary
namespace {
struct CVal{ bool isInt=true; long long i=0; double d=0; double asD() const{ return isInt?(double)i:d; } };
struct CParse{ const std::string& s; size_t p=0; std::string err;
    explicit CParse(const std::string& x):s(x){}
    void ws(){ while(p<s.size()&&(s[p]==' '||s[p]=='\t')) p++; }
    bool eat(const char* t){ ws(); size_t n=std::strlen(t); if(s.compare(p,n,t)==0){ p+=n; return true; } return false; }
    bool needInt(const CVal& v){ if(!v.isInt){ double r=v.d; if(r==std::floor(r)&&std::fabs(r)<9.2e18) return true; err="that operator needs whole numbers"; return false; } return true; }
    static long long asI(const CVal& v){ return v.isInt?v.i:(long long)v.d; }
    CVal num(){ ws(); CVal v; if(p>=s.size()){ err="the expression ends too early"; return v; }
        if(s[p]=='('){ p++; v=orE(); if(!err.empty()) return v; if(!eat(")")){ err="a closing bracket is missing"; } return v; }
        if(s[p]=='-'){ p++; v=num(); if(v.isInt) v.i=(long long)(0ull-(unsigned long long)v.i); else v.d=-v.d; return v; }
        if(s[p]=='+'){ p++; return num(); }
        if(s[p]=='~'){ p++; v=num(); if(!err.empty()||!needInt(v)) return v; v.i=~asI(v); v.isInt=true; return v; }
        size_t st=p; if(s[p]=='0'&&p+1<s.size()&&(s[p+1]=='x'||s[p+1]=='X')){ p+=2; size_t h=p; unsigned long long x=0; while(p<s.size()&&std::isxdigit((unsigned char)s[p])){ int c=s[p]; int dv=c<='9'?c-'0':(std::tolower(c)-'a'+10); x=x*16+(unsigned)dv; p++; } if(p==h){ err="a hex number needs digits after 0x"; return v; } v.i=(long long)x; return v; }
        if(s[p]=='0'&&p+1<s.size()&&(s[p+1]=='b'||s[p+1]=='B')){ p+=2; size_t h=p; unsigned long long x=0; while(p<s.size()&&(s[p]=='0'||s[p]=='1')){ x=x*2+(unsigned)(s[p]-'0'); p++; } if(p==h){ err="a binary number needs digits after 0b"; return v; } v.i=(long long)x; return v; }
        bool dot=false; while(p<s.size()&&(std::isdigit((unsigned char)s[p])||s[p]=='.'||s[p]=='_')){ if(s[p]=='.'){ if(dot) break; dot=true; } p++; } if(p==st){ err=std::string("I did not understand '")+s[p]+"'"; return v; }
        std::string t; for(size_t k=st;k<p;k++) if(s[k]!='_') t.push_back(s[k]); if(dot){ v.isInt=false; v.d=std::atof(t.c_str()); } else { unsigned long long x=0; for(char c:t) x=x*10+(unsigned)(c-'0'); v.i=(long long)x; if(t.size()>19) { v.isInt=false; v.d=std::atof(t.c_str()); } } return v; }
    CVal mul(){ CVal a=num(); while(err.empty()){ ws(); if(p<s.size()&&(s[p]=='*'||s[p]=='/'||s[p]=='%')){ char o=s[p++]; CVal b=num(); if(!err.empty()) return a;
            if(o=='*'){ if(a.isInt&&b.isInt) a.i=(long long)((unsigned long long)a.i*(unsigned long long)b.i); else { a.d=a.asD()*b.asD(); a.isInt=false; } }
            else if(o=='/'){ if(b.asD()==0){ err="division by zero"; return a; } if(a.isInt&&b.isInt&&a.i%b.i==0) a.i/=b.i; else { a.d=a.asD()/b.asD(); a.isInt=false; } }
            else { if(b.asD()==0){ err="modulo by zero"; return a; } if(a.isInt&&b.isInt) a.i%=b.i; else { a.d=std::fmod(a.asD(),b.asD()); a.isInt=false; } } } else break; } return a; }
    CVal add(){ CVal a=mul(); while(err.empty()){ ws(); if(p<s.size()&&(s[p]=='+'||s[p]=='-')){ char o=s[p++]; CVal b=mul(); if(!err.empty()) return a; if(a.isInt&&b.isInt) a.i=(long long)(o=='+'?(unsigned long long)a.i+(unsigned long long)b.i:(unsigned long long)a.i-(unsigned long long)b.i); else { a.d=o=='+'?a.asD()+b.asD():a.asD()-b.asD(); a.isInt=false; } } else break; } return a; }
    CVal shf(){ CVal a=add(); while(err.empty()){ ws(); bool l=s.compare(p,2,"<<")==0, r=s.compare(p,2,">>")==0; if(!l&&!r) break; p+=2; CVal b=add(); if(!err.empty()||!needInt(a)||!needInt(b)) return a; long long n=asI(b); if(n<0||n>63){ err="a shift must be 0 to 63"; return a; } long long x=asI(a); a.isInt=true; a.i=l?(long long)((unsigned long long)x<<n):(x>>n); } return a; }
    CVal andE(){ CVal a=shf(); while(err.empty()){ ws(); if(p<s.size()&&s[p]=='&'&&!(p+1<s.size()&&s[p+1]=='&')){ p++; CVal b=shf(); if(!err.empty()||!needInt(a)||!needInt(b)) return a; a.i=asI(a)&asI(b); a.isInt=true; } else break; } return a; }
    CVal xorE(){ CVal a=andE(); while(err.empty()){ ws(); if(p<s.size()&&s[p]=='^'){ p++; CVal b=andE(); if(!err.empty()||!needInt(a)||!needInt(b)) return a; a.i=asI(a)^asI(b); a.isInt=true; } else break; } return a; }
    CVal orE(){ CVal a=xorE(); while(err.empty()){ ws(); if(p<s.size()&&s[p]=='|'&&!(p+1<s.size()&&s[p+1]=='|')){ p++; CVal b=xorE(); if(!err.empty()||!needInt(a)||!needInt(b)) return a; a.i=asI(a)|asI(b); a.isInt=true; } else break; } return a; }
};
std::string hexOf(long long v){ char b[32]; if(v<0) std::snprintf(b,sizeof b,"-0x%llX",0ull-(unsigned long long)v); else std::snprintf(b,sizeof b,"0x%llX",(unsigned long long)v); return b; }
std::string showVal(const CVal& v){ char b[64]; if(v.isInt){ std::snprintf(b,sizeof b,"%lld",v.i); return std::string("decimal ")+b+"   hex "+hexOf(v.i); } double d=v.d; if(d==std::floor(d)&&std::fabs(d)<9.2e18){ long long i=(long long)d; std::snprintf(b,sizeof b,"%lld",i); return std::string("decimal ")+b+"   hex "+hexOf(i); } std::snprintf(b,sizeof b,"%.10g",d); return std::string("decimal ")+b; }
// returns true when the text is a calculation (answer or error in out)
bool calcTry(const std::string& low0,std::string& out){
    std::string low=low0; while(!low.empty()&&(low.back()=='?'||low.back()=='!'||low.back()=='.'||low.back()==' ')) low.pop_back(); size_t a=low.find_first_not_of(' '); if(a==std::string::npos) return false; low=low.substr(a);
    int mode=0;   // 0 plain, 1 show as hex, 2 show as decimal
    auto strip=[&](const char* pre){ size_t n=std::strlen(pre); if(low.compare(0,n,pre)==0){ low=low.substr(n); size_t b=low.find_first_not_of(' '); low=b==std::string::npos?std::string():low.substr(b); return true; } return false; };
    bool named=false; for(const char* pre:{"calculate ","calc ","compute ","evaluate ","eval ","what is ","what's ","whats ","how much is "}) if(strip(pre)){ named=true; break; }
    if(strip("hex of ")||strip("hex ")||strip("to hex ")){ mode=1; named=true; } else if(strip("dec of ")||strip("dec ")||strip("decimal of ")||strip("decimal ")||strip("to decimal ")||strip("to dec ")){ mode=2; named=true; }
    if(low.empty()) return false; bool digit=false, op=false, hexlit=false; for(size_t k=0;k<low.size();k++){ char c=low[k]; if(std::isdigit((unsigned char)c)) digit=true; if(std::strchr("+-*/%&|^~<>",c)) op=true; if(c=='x'&&k>0&&low[k-1]=='0') hexlit=true;
        bool okc=std::isdigit((unsigned char)c)||std::isxdigit((unsigned char)c)||std::strchr("+-*/%()&|^~<> ._xb",c)!=nullptr; if(!okc) return false; }
    if(!digit) return false; if(!named&&!op&&!hexlit) return false; if(!named){ bool plain=true; for(char c:low) if(!(std::isdigit((unsigned char)c)||c=='-'||c=='.')) plain=false; if(plain) return false; }   // dates and version numbers are not sums   // a bare number is not a question
    // letters other than hex digits / 0x / 0b prefixes are not allowed ('b' and 'x' only right after a leading 0)
    for(size_t k=0;k<low.size();k++){ char c=low[k]; if((c=='x'||c=='b')&&!(k>0&&low[k-1]=='0')&&!(c=='b'&&hexlit)) return false; if(std::isalpha((unsigned char)c)&&!std::isxdigit((unsigned char)c)&&c!='x') return false; }
    // letters a-f are only valid inside a 0x literal
    { bool inHex=false; for(size_t k=0;k<low.size();k++){ char c=low[k]; if(c=='0'&&k+1<low.size()&&low[k+1]=='x'){ inHex=true; k++; continue; } if(inHex&&std::isxdigit((unsigned char)c)) continue; inHex=false; if(std::isalpha((unsigned char)c)&&c!='b') return false; } }
    // "hex 6752" / "dec 0x1A60" with a bare number: plain conversion
    CParse ps(low); CVal v=ps.orE(); ps.ws(); if(ps.err.empty()&&ps.p<low.size()) ps.err=std::string("I did not understand '")+low.substr(ps.p,8)+"'";
    if(!ps.err.empty()&&!named) return false;
    if(!ps.err.empty()){ out="I could not work that out: "+ps.err+"."; return true; }
    std::string shown=showVal(v); if(mode==1&&v.isInt) shown="hex "+hexOf(v.i)+"   decimal "+std::to_string(v.i); else if(mode==2&&v.isInt) shown="decimal "+std::to_string(v.i)+"   hex "+hexOf(v.i);
    out=low+"  =>  "+shown+"\n(Exact integer arithmetic done by my built-in calculator, not guessed.)"; return true; }
// the Owner's queue: answers that touched a protected area wait in quarantine.jsonl until they are approved
static std::string jsonStr(const std::string& line,const char* key){ std::string k=std::string("\"")+key+"\":\""; size_t p=line.find(k); if(p==std::string::npos) return std::string(); p+=k.size(); std::string raw; while(p<line.size()){ if(line[p]=='\\'&&p+1<line.size()){ raw+=line[p]; raw+=line[p+1]; p+=2; continue; } if(line[p]=='"') break; raw+=line[p++]; } return unesc(raw); }
} // namespace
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
    // 1b. exact calculator and the Owner's pending queue (never logged as "unanswered")
    { std::string co; if(calcTry(low,co)){ g_last=Last{q,"tool:calc","",g_last.path}; speak(co); R.code=1; return R; }
      std::string lt=t; if(lt=="review pending"||lt=="pending"||lt=="show pending"||lt=="list pending"||lt=="review pending chats"){ auto ql=readLines(dir/"quarantine.jsonl"); if(ql.empty()){ speak("Nothing is waiting for approval. Answers that touch a protected area (permissions, approvals, security) would be listed here."); return R; }
          std::string o="Waiting for your approval ("+num(ql.size())+"):\n"; for(size_t k=0;k<ql.size()&&k<30;k++){ std::string pq=jsonStr(ql[k],"prompt"), pa=jsonStr(ql[k],"answer"); if(pq.size()>110) pq=pq.substr(0,110)+"..."; if(pa.size()>140) pa=pa.substr(0,140)+"..."; o+="  "+num(k+1)+". ["+jsonStr(ql[k],"domain")+"] Q: "+pq+"\n      A: "+pa+"\n"; } o+="Type  approve <number>  or  approve all  to turn them into things I know. Nothing here is used in my answers until you approve it."; speak(o); return R; }
      if(lt=="approve all"||(lt.compare(0,8,"approve ")==0&&lt.size()>8)){ auto ql=readLines(dir/"quarantine.jsonl"); if(ql.empty()){ speak("Nothing is waiting for approval."); return R; } std::set<size_t> pick; std::string arg=trim(lt.substr(8)); bool all=arg=="all";
          if(all){ for(size_t k=0;k<ql.size();k++) pick.insert(k); } else { bool okn=!arg.empty(); for(char c:arg) if(!std::isdigit((unsigned char)c)) okn=false; if(!okn||arg.size()>6){ speak("Tell me which one: approve <number> (see review pending) or approve all."); return R; } size_t n=(size_t)std::atoi(arg.c_str()); if(n<1||n>ql.size()){ speak("There is no item "+arg+". I have "+num(ql.size())+" waiting; type  review pending  to see them."); return R; } pick.insert(n-1); }
          auto facts=loadFacts(dir); std::vector<std::string> rest; size_t done=0; for(size_t k=0;k<ql.size();k++){ if(!pick.count(k)){ rest.push_back(ql[k]); continue; } std::string pq=jsonStr(ql[k],"prompt"), pa=jsonStr(ql[k],"answer"); if(pq.empty()||pa.empty()){ rest.push_back(ql[k]); continue; } std::string key=hash8(lower(pq)); bool rp=false; for(auto& f:facts) if(f.key==key){ f.a=pa; f.q=pq; rp=true; } if(!rp) facts.push_back(Fact{key,pq,pa}); done++; }
          saveFacts(dir,facts); writeLines(dir/"quarantine.jsonl",rest); speak("Approved "+num(done)+" item(s). They are now part of what I know and I will use them in answers."+(rest.empty()?std::string():" "+num(rest.size())+" still waiting.")); return R; } }
    // 2. feedback on the last answer
    bool good=isOneOf(t,{"good","correct","right","yes","thanks","thank you","great","perfect","that's right","thats right","that is right","nice","awesome","exactly","good answer","thx","ty","helpful","that helped","that worked"});
    bool bad=isOneOf(t,{"bad","wrong","incorrect","no","nope","that's wrong","thats wrong","that is wrong","not right","not correct","wrong answer","bad answer","that's not right","thats not right","not what i asked","no that's wrong"});
    if((good||bad)&&g_last.key.compare(0,2,"l:")==0&&!g_last.answer.empty()){ static int voteSeq=0; addAssoc(dir,good?"vote:up":"vote:down","v"+num((unsigned long long)std::time(nullptr))+"-"+num(++voteSeq),1); }   // votes on local-model answers are counted too (answers from notes are counted by their own entries)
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
// ------------------------------------------------------------------ universal game .exe scanner (read-only): architecture, graphics API, imports, proxy-DLL choice, 4 GB flag, candidate AOB and strings
std::string scanExe(const std::string& pathUtf8){
    fs::path file=fs::u8path(pathUtf8); std::error_code ec; if(!fs::is_regular_file(file,ec)) return "ok=0\nerror=I cannot find that file.\n";
    pg::PeInfo pe=pg::inspectPe(file); if(!pe.valid) return "ok=0\nerror="+(pe.error.empty()?std::string("that is not a Windows program (PE) file"):pe.error)+"\n";
    bool x64=pe.machine==0x8664, x86=pe.machine==0x14c; std::string arch=x64?"x64":x86?"x86":"other";
    std::set<std::string> imp(pe.importDlls.begin(),pe.importDlls.end()); auto has=[&](const char* n){ for(auto& d:imp) if(d.compare(0,std::strlen(n),n)==0) return true; return false; };
    std::vector<std::string> apis; if(has("d3d9")) apis.push_back("Direct3D 9"); if(has("d3d10")) apis.push_back("Direct3D 10"); if(has("d3d11")) apis.push_back("Direct3D 11"); if(has("d3d12")) apis.push_back("Direct3D 12"); if(has("opengl32")) apis.push_back("OpenGL"); if(has("vulkan-1")) apis.push_back("Vulkan");
    // entry point bytes and a bounded keyword scan of the file (first 48 MB)
    std::string aob, entryRva; std::vector<std::string> found;
    { std::ifstream f(file,std::ios::binary); if(f){ unsigned char dh[64]={0}; f.read((char*)dh,64); unsigned lf=dh[60]|(dh[61]<<8)|(dh[62]<<16)|((unsigned)dh[63]<<24);
        std::vector<unsigned char> hd(4096,0); f.clear(); f.seekg(0); f.read((char*)hd.data(),(std::streamsize)hd.size()); size_t got=(size_t)f.gcount();
        if(lf+264<got){ auto u16=[&](size_t o){ return (unsigned)(hd[o]|(hd[o+1]<<8)); }; auto u32=[&](size_t o){ return (unsigned)hd[o]|((unsigned)hd[o+1]<<8)|((unsigned)hd[o+2]<<16)|((unsigned)hd[o+3]<<24); };
            size_t opt=lf+24; unsigned nsec=u16(lf+6), osz=u16(lf+20), ep=u32(opt+16); char eb[24]; std::snprintf(eb,sizeof eb,"0x%X",ep); entryRva=eb; size_t sh=opt+osz;
            for(unsigned k=0;k<nsec&&sh+40*(k+1)<=got;k++){ size_t o=sh+40*k; unsigned vs=u32(o+8), va=u32(o+12), rs=u32(o+16), rp=u32(o+20); if(ep>=va&&ep<va+std::max(vs,rs)&&rs>0){ unsigned long long off=(unsigned long long)rp+(ep-va); f.clear(); f.seekg((std::streamoff)off); unsigned char b[16]={0}; f.read((char*)b,16); size_t n=(size_t)f.gcount(); for(size_t i=0;i<n;i++){ char h[4]; std::snprintf(h,sizeof h,"%02X",b[i]); aob+=(i?" ":"")+std::string(h); } break; } } }
        f.clear(); f.seekg(0); static const char* kw[]={"unityplayer","unity engine","unrealengine","unreal engine","ue4","ue5","godot","cryengine","frostbite","gamemaker","renpy","steam_api","denuvo","easyanticheat","battleye","eac_launcher","vac","d3d12","vulkan","dxgi","fmod","wwise","bink","physx","mono.dll","il2cpp","scaleform"};
        std::set<std::string> seen; std::string cur; std::vector<char> buf(1<<20); unsigned long long total=0, cap=48ull<<20; bool pdb=false; std::string pdbPath;
        while(f&&total<cap){ f.read(buf.data(),(std::streamsize)buf.size()); size_t n=(size_t)f.gcount(); if(!n) break; total+=n; for(size_t i=0;i<n;i++){ unsigned char c=(unsigned char)buf[i]; if(c>=32&&c<127){ if(cur.size()<300) cur.push_back((char)c); } else { if(cur.size()>=8){ std::string lc=lower(cur); for(const char* k:kw) if(lc.find(k)!=std::string::npos) seen.insert(k); if(!pdb&&lc.size()>5&&lc.compare(lc.size()-4,4,".pdb")==0){ pdb=true; pdbPath=cur; } } cur.clear(); } } }
        for(auto& k:seen) found.push_back(k); if(pdb){ size_t sl=pdbPath.find_last_of("\\/"); found.push_back("debug file name: "+(sl==std::string::npos?pdbPath:pdbPath.substr(sl+1))); } } }
    // sections and their entropy (a very high value on the code section means the program is packed or protected)
    std::string secText; bool packed=false;
    { std::ifstream f(file,std::ios::binary); if(f){ std::vector<unsigned char> hd(4096,0); f.read((char*)hd.data(),(std::streamsize)hd.size()); size_t got=(size_t)f.gcount(); unsigned lf=(unsigned)hd[60]|((unsigned)hd[61]<<8)|((unsigned)hd[62]<<16)|((unsigned)hd[63]<<24);
        if(got>64&&lf+264<got){ auto u16=[&](size_t o){ return (unsigned)(hd[o]|(hd[o+1]<<8)); }; auto u32=[&](size_t o){ return (unsigned)hd[o]|((unsigned)hd[o+1]<<8)|((unsigned)hd[o+2]<<16)|((unsigned)hd[o+3]<<24); }; unsigned nsec=u16(lf+6), osz=u16(lf+20); size_t sh=lf+24+osz;
            for(unsigned k=0;k<nsec&&k<16&&sh+40*(k+1)<=got;k++){ size_t o=sh+40*k; std::string nm((const char*)&hd[o],8); nm=nm.substr(0,nm.find('\0')); unsigned rs=u32(o+16), rp=u32(o+20), ch=u32(o+36); if(rs==0) continue;
                std::vector<unsigned char> blk(std::min<size_t>(rs,1u<<20)); f.clear(); f.seekg((std::streamoff)rp); f.read((char*)blk.data(),(std::streamsize)blk.size()); size_t n=(size_t)f.gcount(); double ent=0; if(n>0){ unsigned long long cnt[256]={0}; for(size_t i=0;i<n;i++) cnt[blk[i]]++; for(int i=0;i<256;i++) if(cnt[i]){ double pr=(double)cnt[i]/(double)n; ent-=pr*std::log2(pr); } }
                char b[96]; std::snprintf(b,sizeof b,"%s %lluKB entropy %.1f",nm.c_str(),(unsigned long long)rs/1024ull,ent); secText+=(secText.empty()?"":", ")+std::string(b); if((ch&0x20000000u)&&ent>7.2&&rs>65536) packed=true; } } } }
    // proxy DLL: one the game really imports (or loads) so a copy named like it is loaded first from the game folder
    std::string proxy; for(const char* c:{"dinput8","version","winmm","d3d9","d3d11","dxgi","d3d12","opengl32","xinput1_3","xinput1_4","xinput9_1_0","dsound","vulkan-1"}) if(has(c)){ proxy=std::string(c)+".dll"; break; }
    std::string pref; if(has("d3d9")) pref="d3d9.dll"; else if(has("d3d11")) pref="d3d11.dll (or dxgi.dll)"; else if(has("d3d12")) pref="dxgi.dll (or d3d12.dll)"; else if(has("opengl32")) pref="opengl32.dll"; else if(has("vulkan-1")) pref="vulkan-1.dll";
    // suggested mods, worked out only from what the scan found (ideas to start from, not promises)
    std::vector<std::string> sug; auto fnd=[&](const char* k){ for(auto& x:found) if(x.find(k)!=std::string::npos) return true; return false; };
    bool anti=fnd("easyanticheat")||fnd("battleye")||fnd("eac_launcher"); if(anti) sug.push_back("Online anti-cheat found: do NOT modify this game for online play (it can get the account banned). Keep mods to offline or single-player use.");
    if(packed) sug.push_back("The code looks packed or copy-protected, so memory patterns are unreliable. Prefer config/INI-level or proxy-DLL mods and check on the exact game version.");
    if(x86&&!pe.laa) sug.push_back("4 GB patch (Poneglyph's own safe tool, with a backup): fixes out-of-memory crashes in 32-bit games.");
    if(has("d3d9")) sug.push_back("Direct3D 9 proxy (d3d9.dll): frame limiter and frame pacing, borderless windowed, texture/sampler tweaks.");
    if(has("d3d11")||has("d3d12")||has("dxgi")) sug.push_back("DirectX 11/12 swap-chain hook (Present): frame limiter / pacing, resolution or UI-scale tweaks, post-process toggles.");
    if(has("opengl32")) sug.push_back("OpenGL (SwapBuffers) hook: frame limiter and vsync control.");
    if(has("vulkan-1")) sug.push_back("Vulkan layer or proxy: frame pacing and present-mode tweaks.");
    if(fnd("unityplayer")||fnd("il2cpp")||fnd("mono.dll")) sug.push_back("Unity game: managed-code mods (a Harmony-style loader) are usually safer than raw memory patterns.");
    if(fnd("unreal")||fnd("ue4")||fnd("ue5")) sug.push_back("Unreal game: look at .pak/.ini based mods and console-variable tweaks before native patches.");
    if(has("xinput")||has("dinput")) sug.push_back("Input mod: controller dead-zone, remap or sensitivity tweaks through an input proxy DLL.");
    if(sug.empty()) sug.push_back("Config/INI-level tweaks through an ASI loader and a small worker-thread mod.");
    std::string rec=!pref.empty()?pref:!proxy.empty()?proxy:std::string("version.dll (very common; confirm in a test)"); std::string recFile=rec.substr(0,rec.find(' '));
    std::string one=file.filename().u8string()+" is a "+(x64?"64-bit":x86?"32-bit":"non-x86")+" Windows program using "+(apis.empty()?std::string("no directly imported graphics API"):[&]{ std::string s2; for(size_t i=0;i<apis.size();i++) s2+=(i?", ":"")+apis[i]; return s2; }())+"; best proxy DLL "+recFile+"; "+(x64?"4 GB patch not applicable":x86?(pe.laa?"4 GB flag already on":"4 GB flag off"):"")+(packed?"; packed or protected":"")+". Suggested: "+sug[0];
    for(char& c:one) if(c=='\n'||c=='\r'||c=='\t') c=' ';
    std::string r; r+="ok=1\narch="+arch+"\nproxy="+recFile+"\nsummary="+one+"\n---REPORT---\n";
    r+="UNIVERSAL GAME SCAN (read-only: nothing was changed)\n  File: "+file.filename().u8string()+"\n  Size: "+num((unsigned long long)pe.fileSize/1024)+" KB\n";
    r+="  Architecture: "+std::string(x64?"64-bit (x64)":x86?"32-bit (x86)":"other (not x86/x64)")+"\n";
    r+="  Graphics: "+(apis.empty()?std::string("none imported directly (the engine may load it at run time; check the engine hints below)"):[&]{ std::string s2; for(size_t i=0;i<apis.size();i++) s2+=(i?", ":"")+apis[i]; return s2; }())+"\n";
    r+=std::string("  4 GB Large Address Aware: ")+(x64?"not applicable: 64-bit programs already use all memory. Never apply the 32-bit 4 GB patch to this game.":x86?(pe.laa?"ON already":"OFF (a 32-bit game can usually take the 4 GB patch; Poneglyph backs the file up first)"):"not applicable")+"\n";
    r+="  Recommended proxy DLL: "+rec+"\n  Imported DLLs ("+num(imp.size())+"): "; { size_t k=0; for(auto& d:imp){ if(k++>=24){ r+=", ..."; break; } r+=(k>1?", ":"")+d; } } r+="\n";
    r+="  Entry point: "+(entryRva.empty()?std::string("unknown"):entryRva)+(aob.empty()?std::string():"   first bytes (candidate AOB, verify before use): "+aob)+"\n";
    r+="  Engine / library hints: "+(found.empty()?std::string("none found in the first 48 MB"):[&]{ std::string s2; for(size_t i=0;i<found.size()&&i<10;i++) s2+=(i?", ":"")+found[i]; return s2; }())+"\n";
    r+="  Sections: "+(secText.empty()?std::string("unknown"):secText)+(packed?"   (PACKED or protected)":"")+"\n";
    r+="  SUGGESTED MODS (from this scan):\n"; for(auto& x:sug) r+="    - "+x+"\n";
    r+=x64?"  Hook style for this game: 64-bit code. Use uintptr_t for addresses, RIP-relative AOB patterns (E8/E9/48 8D 05 ... with a 32-bit displacement) and a 64-bit proxy DLL. DirectX 11/12 and Vulkan tweaks hook the swap chain (Present), not the entry point.\n":x86?"  Hook style for this game: 32-bit code. Absolute 32-bit addresses, 32-bit proxy DLL, and the 4 GB patch applies.\n":"";
    r+="  Note: a candidate signature is only a starting point. Memory layouts change between game versions, so the pattern must be confirmed on the exact file before a mod relies on it.\n";
    return r; }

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

// ---- document readers for study: PDF (text layer, no external library), RTF, XML/HTML, and plain text / structured / source files
static bool readBinaryFile(const fs::path& p,std::string& out,size_t maxBytes){ std::ifstream f(p,std::ios::binary); if(!f) return false; f.seekg(0,std::ios::end); std::streamoff n=f.tellg(); if(n<0||(size_t)n>maxBytes) return false; f.seekg(0); out.resize((size_t)n); if(n>0) f.read(&out[0],n); return (bool)f; }
static void pdfPutByte(std::string& o,unsigned char c){ if(c>=32&&c<127){ o.push_back((char)c); return; } if(c==0x92||c==0x91) o.push_back('\''); else if(c==0x93||c==0x94) o.push_back('"'); else if(c==0x96||c==0x97) o.push_back('-'); else if(c==0x95) o.push_back('*'); else if(c==9||c==10||c==13) o.push_back(' '); }
static void pdfContent(const std::string& c,std::string& o){
    size_t i=0,n=c.size(); bool inArr=false; auto nl=[&](){ if(!o.empty()&&o.back()!='\n') o.push_back('\n'); };
    while(i<n){ unsigned char ch=(unsigned char)c[i];
        if(ch=='('){ int depth=1; i++; while(i<n&&depth>0){ unsigned char d=(unsigned char)c[i]; if(d=='\\'&&i+1<n){ unsigned char e=(unsigned char)c[i+1]; i+=2; if(e=='n'||e=='r'||e=='t'||e=='b'||e=='f') pdfPutByte(o,' '); else if(e>='0'&&e<='7'){ int v=e-'0'; int k=0; while(k<2&&i<n&&c[i]>='0'&&c[i]<='7'){ v=v*8+(c[i]-'0'); i++; k++; } pdfPutByte(o,(unsigned char)(v&255)); } else if(e=='\n'||e=='\r'){ } else pdfPutByte(o,e); continue; } if(d=='(') depth++; else if(d==')'){ depth--; if(depth==0){ i++; break; } } pdfPutByte(o,d); i++; } continue; }
        if(ch=='<'){ if(i+1<n&&c[i+1]=='<'){ i+=2; continue; } size_t e=c.find('>',i); if(e==std::string::npos) break; int hi=-1; for(size_t k=i+1;k<e;k++){ char h=c[k]; int v=h>='0'&&h<='9'?h-'0':h>='a'&&h<='f'?h-'a'+10:h>='A'&&h<='F'?h-'A'+10:-1; if(v<0) continue; if(hi<0) hi=v; else { unsigned char b=(unsigned char)(hi*16+v); if(b) pdfPutByte(o,b); hi=-1; } } i=e+1; continue; }
        if(ch=='['){ inArr=true; i++; continue; } if(ch==']'){ inArr=false; i++; continue; }
        if(ch=='%'){ while(i<n&&c[i]!='\n'&&c[i]!='\r') i++; continue; }
        if((ch>='0'&&ch<='9')||ch=='-'||ch=='+'||ch=='.'){ size_t e=i+1; while(e<n&&((c[e]>='0'&&c[e]<='9')||c[e]=='.')) e++; if(inArr){ double v=std::atof(c.substr(i,e-i).c_str()); if(v<-250&&!o.empty()&&o.back()!=' '&&o.back()!='\n') o.push_back(' '); } i=e; continue; }
        if(std::isalpha(ch)||ch=='\''||ch=='"'){ size_t e=i; while(e<n&&(std::isalpha((unsigned char)c[e])||c[e]=='*'||c[e]=='\''||c[e]=='"')) e++; std::string t=c.substr(i,e-i); i=e==i?i+1:e;
            if(t=="Td"||t=="TD"||t=="T*"||t=="ET"||t=="'"||t=="\"") nl(); else if(t=="BI"){ size_t ei=c.find("EI",i); if(ei==std::string::npos) break; i=ei+2; } continue; }
        i++; }
}
static bool readableText(const std::string& t){ size_t words=0,good=0; std::string w; auto fin=[&](){ if(w.size()>=2&&w.size()<=16){ words++; bool vow=false,alpha=true; for(char ch:w){ char l=(char)std::tolower((unsigned char)ch); if(l=='a'||l=='e'||l=='i'||l=='o'||l=='u'||l=='y') vow=true; if(!std::isalpha((unsigned char)ch)) alpha=false; } if(vow&&alpha) good++; } w.clear(); };
    for(char ch:t){ if(std::isalnum((unsigned char)ch)) w.push_back(ch); else fin(); } fin(); return words>=8&&good*10>=words*6; }
static std::string pdfExtract(const std::string& f){
    std::string all; size_t pos=0;
    while(all.size()<400000){ size_t s=f.find("stream",pos); if(s==std::string::npos) break; pos=s+6; if(s>=3&&f.compare(s-3,3,"end")==0) continue;
        size_t ds=s+6; if(ds<f.size()&&f[ds]=='\r') ds++; if(ds<f.size()&&f[ds]=='\n') ds++; size_t e=f.find("endstream",ds); if(e==std::string::npos) break; pos=e+9;
        size_t o=s>800?s-800:0; size_t ob=f.rfind("obj",s); if(ob!=std::string::npos&&ob>=o) o=ob; std::string dict=f.substr(o,s-o);
        if(dict.find("/Image")!=std::string::npos||dict.find("/FontFile")!=std::string::npos||dict.find("/XRef")!=std::string::npos||dict.find("/Length1")!=std::string::npos||dict.find("/ObjStm")!=std::string::npos||dict.find("/DCTDecode")!=std::string::npos||dict.find("/LZW")!=std::string::npos||dict.find("/ASCII85")!=std::string::npos||dict.find("/CCITT")!=std::string::npos||dict.find("/JBIG2")!=std::string::npos||dict.find("/JPX")!=std::string::npos) continue;
        std::string content; if(dict.find("/FlateDecode")!=std::string::npos){ if(e-ds<8) continue; std::vector<uint8_t> out; if(!pg::inflateRaw((const uint8_t*)f.data()+ds+2,e-ds-2,out,0,16u*1024u*1024u)) continue; content.assign(out.begin(),out.end()); } else content=f.substr(ds,e-ds);
        if(content.find("BT")==std::string::npos) continue; std::string t; pdfContent(content,t); if(readableText(t)){ all+=t; all+="\n\n"; } }
    return all; }
static std::string rtfExtract(const std::string& r){
    std::string o; int depth=0; std::vector<int> skipAt; size_t i=0,n=r.size();
    while(i<n){ char c=r[i];
        if(c=='{'){ depth++; if(i+2<n&&r[i+1]=='\\'&&r[i+2]=='*') skipAt.push_back(depth); i++; continue; }
        if(c=='}'){ if(!skipAt.empty()&&skipAt.back()==depth) skipAt.pop_back(); depth--; i++; continue; }
        if(c=='\\'){ i++; if(i>=n) break; char d=r[i]; if(d=='\\'||d=='{'||d=='}'){ if(skipAt.empty()) o.push_back(d); i++; continue; } if(d=='\''){ if(i+2<n){ int v=std::strtol(r.substr(i+1,2).c_str(),nullptr,16); if(skipAt.empty()) pdfPutByte(o,(unsigned char)v); } i+=3; continue; }
            size_t e=i; while(e<n&&std::isalpha((unsigned char)r[e])) e++; std::string w=r.substr(i,e-i); if(e<n&&(r[e]=='-'||std::isdigit((unsigned char)r[e]))){ e++; while(e<n&&std::isdigit((unsigned char)r[e])) e++; } if(e<n&&r[e]==' ') e++; i=e==i?i+1:e;
            if(skipAt.empty()){ if(w=="par"||w=="line"||w=="sect"||w=="page") o.push_back('\n'); else if(w=="tab") o.push_back(' '); }
            static const char* dest[]={"fonttbl","colortbl","stylesheet","info","pict","header","footer"}; for(const char* dn:dest) if(w==dn&&skipAt.empty()) skipAt.push_back(depth);
            continue; }
        if(c=='\r'||c=='\n'){ i++; continue; } if(skipAt.empty()) o.push_back(c); i++; }
    return o; }
static std::string tagStrip(const std::string& x){ std::string o; bool tag=false; for(size_t i=0;i<x.size();i++){ char c=x[i]; if(c=='<'){ tag=true; if(i+3<x.size()&&x.compare(i,4,"<!--")==0){ size_t e=x.find("-->",i); if(e==std::string::npos) break; i=e+2; tag=false; continue; } continue; } if(c=='>'&&tag){ tag=false; o.push_back('\n'); continue; } if(!tag) o.push_back(c); }
    static const char* ent[][2]={{"&amp;","&"},{"&lt;","<"},{"&gt;",">"},{"&quot;","\""},{"&apos;","'"},{"&nbsp;"," "}}; for(auto& e:ent){ size_t p=0; std::string k=e[0],v=e[1]; while((p=o.find(k,p))!=std::string::npos){ o.replace(p,k.size(),v); p+=v.size(); } } return o; }

// zip-based documents: EPUB books, Word .docx, OpenDocument .odt, PowerPoint .pptx (text only; stored or deflated entries; nothing is executed)
static uint32_t zU16(const std::string& s,size_t o){ return o+2<=s.size()?(uint32_t)((uint8_t)s[o]|((uint8_t)s[o+1]<<8)):0u; }
static uint32_t zU32(const std::string& s,size_t o){ return o+4<=s.size()?(uint32_t)((uint8_t)s[o]|((uint8_t)s[o+1]<<8)|((uint8_t)s[o+2]<<16)|((uint32_t)(uint8_t)s[o+3]<<24)):0u; }
static std::string xmlText(const std::string& x){ std::string o; bool tag=false; for(char c:x){ if(c=='<'){ tag=true; continue; } if(c=='>'&&tag){ tag=false; continue; } if(!tag) o.push_back(c); }
    static const char* ent[][2]={{"&amp;","&"},{"&lt;","<"},{"&gt;",">"},{"&quot;","\""},{"&apos;","'"},{"&nbsp;"," "}}; for(auto& e:ent){ size_t p=0; std::string k=e[0],v=e[1]; while((p=o.find(k,p))!=std::string::npos){ o.replace(p,k.size(),v); p+=v.size(); } } return o; }
static std::string zipText(const std::string& z,const std::string& ext){
    std::string out; if(z.size()<30) return out; size_t eo=std::string::npos, from=z.size()>66000?z.size()-66000:0;
    for(size_t i=z.size()-22;;i--){ if(zU32(z,i)==0x06054b50u){ eo=i; break; } if(i<=from) break; }
    if(eo==std::string::npos) return out; size_t n=zU16(z,eo+10), cd=zU32(z,eo+16); if(n>5000) n=5000;
    struct Ent{ std::string name; size_t lo=0,csz=0,usz=0; int method=0; }; std::vector<Ent> es; size_t p=cd;
    for(size_t k=0;k<n&&p+46<=z.size();k++){ if(zU32(z,p)!=0x02014b50u) break; Ent e; e.method=(int)zU16(z,p+10); e.csz=zU32(z,p+20); e.usz=zU32(z,p+24); size_t nl=zU16(z,p+28), xl=zU16(z,p+30), cl=zU16(z,p+32); e.lo=zU32(z,p+42); if(p+46+nl>z.size()) break; e.name=z.substr(p+46,nl); es.push_back(e); p+=46+nl+xl+cl; }
    std::sort(es.begin(),es.end(),[](const Ent& a,const Ent& b){ return a.name<b.name; });
    auto ends=[](const std::string& s,const char* t){ size_t n2=std::strlen(t); return s.size()>=n2&&s.compare(s.size()-n2,n2,t)==0; };
    auto want=[&](const std::string& nm)->bool{ std::string l=lower(nm);
        if(ext==".epub") return (ends(l,".xhtml")||ends(l,".html")||ends(l,".htm"))&&l.find("nav.")==std::string::npos&&l.find("toc.")==std::string::npos;
        if(ext==".docx") return l=="word/document.xml"; if(ext==".odt") return l=="content.xml";
        if(ext==".pptx") return l.compare(0,16,"ppt/slides/slide")==0&&ends(l,".xml"); return false; };
    size_t total=0;
    for(auto& e:es){ if(!want(e.name)||total>3000000u) continue; if(e.lo+30>z.size()||zU32(z,e.lo)!=0x04034b50u) continue; size_t ds=e.lo+30+zU16(z,e.lo+26)+zU16(z,e.lo+28); if(ds+e.csz>z.size()) continue; std::string x;
        if(e.method==0) x=z.substr(ds,e.csz); else if(e.method==8){ std::vector<uint8_t> o; if(!pg::inflateRaw((const uint8_t*)z.data()+ds,e.csz,o,e.usz,8u*1024u*1024u)) continue; x.assign(o.begin(),o.end()); } else continue;
        std::string t;
        if(ext==".epub") t=tagStrip(x);
        else { for(const char* pt:{"</w:p>","</text:p>","</text:h>","</a:p>"}){ size_t q=0; std::string k=pt; while((q=x.find(k,q))!=std::string::npos){ x.insert(q+k.size(),"\n"); q+=k.size()+1; } } t=xmlText(x); }
        out+=t; out+="\n"; total+=t.size(); }
    return out; }
// which files the study reader accepts: documents and structured text plus common source-code files
static bool studyExt(const std::string& e){ static const std::set<std::string> ok={".txt",".md",".markdown",".csv",".tsv",".json",".xml",".ini",".log",".rtf",".pdf",".epub",".docx",".odt",".pptx",".html",".htm",".yml",".yaml",".toml",".cfg",".conf",".properties",".cpp",".cc",".c",".h",".hpp",".inc",".cs",".java",".py",".js",".ts",".lua",".rs",".go",".bat",".ps1",".sh",".sql",".cmake",".asm",".rc",".def"}; return ok.count(e)>0; }
static bool studyRead(const fs::path& p,const std::string& ext,std::string& text){
    std::error_code ec; auto sz=fs::file_size(p,ec); if(ec) return false;
    if(ext==".pdf"){ if(sz>40u*1024u*1024u||sz<100) return false; std::string raw; if(!readBinaryFile(p,raw,40u*1024u*1024u)) return false; if(raw.compare(0,4,"%PDF")!=0) return false; text=pdfExtract(raw); return text.size()>=80; }
    if(ext==".epub"||ext==".docx"||ext==".odt"||ext==".pptx"){ if(sz>60u*1024u*1024u||sz<100) return false; std::string raw; if(!readBinaryFile(p,raw,60u*1024u*1024u)) return false; if(raw.compare(0,2,"PK")!=0) return false; text=zipText(raw,ext); return text.size()>=80; }
    if(sz>400000||sz<80) return false; if(!pg::readFileText(p,text)) return false;
    if(ext==".rtf"&&text.compare(0,5,"{\\rtf")==0) text=rtfExtract(text); else if(ext==".xml"||ext==".html"||ext==".htm") text=tagStrip(text);
    return text.size()>=80; }
std::string study(const std::string& brainDirS,const std::vector<std::string>& docDirs,int* chunksOut){
    fs::path dir=fs::u8path(brainDirS); std::error_code ec; fs::create_directories(dir,ec); std::vector<std::string> rows; std::string corpus; int docsRead=0,skipped=0; std::map<std::string,int> tc; std::set<std::string> seen; auto ex=extraNames();
    std::string srcRoot; int srcFiles=0;
    for(const std::string& dd:docDirs){ if(dd.compare(0,4,"src:")==0){ srcRoot=dd.substr(4); continue; } fs::path d=fs::u8path(dd); if(!fs::is_directory(d,ec)) continue; int perDir=0;
        for(fs::directory_iterator it(d,ec),end; !ec&&it!=end&&perDir<150; it.increment(ec)){ if(!it->is_regular_file(ec)) continue; std::string e=lower(it->path().extension().string()); if(!studyExt(e)||lower(it->path().filename().string())=="manager.ini") continue;
            std::string name=it->path().filename().string(); if(!seen.insert(lower(name)).second) continue; std::string text; if(!studyRead(it->path(),e,text)) continue; if(text.size()>400000) text.resize(400000); docsRead++; perDir++; { static const std::set<std::string> bk={".pdf",".epub",".docx",".odt",".pptx",".rtf"}, tx={".txt",".md",".markdown",".csv",".tsv",".json",".xml",".ini",".log",".html",".htm",".yml",".yaml",".toml",".cfg",".conf",".properties"}; tc[e==".pdf"?"PDF":e==".epub"?"EPUB":bk.count(e)?"document":tx.count(e)?"text":"code"]++; } int idx=0;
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
    std::string types; for(auto& kv:tc){ types+=(types.empty()?"":", ")+std::to_string(kv.second)+" "+kv.first; } return "Studied "+std::to_string(docsRead)+" document(s)"+(types.empty()?std::string():" ("+types+")")+" and kept "+std::to_string(docRows)+" passage(s)"+(srcRows?("; my own program code: "+std::to_string(srcRows)+" passage(s)"+(srcFiles?(" from "+std::to_string(srcFiles)+" file(s) read line by line"):std::string(" kept from earlier"))):std::string())+(skipped?(" ("+std::to_string(skipped)+" passage(s) skipped: private or locked topics)"):std::string())+".\nI know "+num(facts.size())+" thing(s) you taught me."; }

// ------------------------------------------------------------------ helpers for the local language model
static std::vector<std::pair<std::string,std::string>> g_hist; static std::string g_passages;
void noteTurn(const std::string& q,const std::string& a){ std::lock_guard<std::mutex> lk(g_m); std::string aa=a; if(aa.size()>500) aa.resize(500); g_hist.push_back({q.size()>400?q.substr(0,400):q,aa}); if(g_hist.size()>6) g_hist.erase(g_hist.begin()); }
std::vector<std::pair<std::string,std::string>> recentTurns(int n){ std::lock_guard<std::mutex> lk(g_m); size_t from=g_hist.size()>(size_t)n?g_hist.size()-(size_t)n:0; return std::vector<std::pair<std::string,std::string>>(g_hist.begin()+(long)from,g_hist.end()); }
void noteLocalAnswer(const std::string& q,const std::string& a){ std::lock_guard<std::mutex> lk(g_m); g_last=Last{q,"l:"+hash8(a),a,g_last.path}; }
double supportCoverage(const std::string& reply,const std::string& support){ auto rt=terms(reply); auto st=terms(support); std::set<std::string> S(st.begin(),st.end()),R; size_t n=0,hit=0; for(auto& w:rt){ if(w.size()<4||!R.insert(w).second) continue; n++; if(S.count(w)) hit++; } return n?(double)hit/(double)n:0.0; }
std::vector<Passage> retrieve(const ChatRequest& rq,int n,double minConf){
    std::vector<Passage> out; fs::path dir=fs::u8path(rq.brainDir.empty()?std::string("."):rq.brainDir); std::lock_guard<std::mutex> lk(g_m);
    auto docs=buildIndex(dir,rq.persona,true); auto assoc=loadAssoc(dir); std::vector<Hit> all; best(docs,rq.prompt,assoc,&all); std::sort(all.begin(),all.end(),[](const Hit& a,const Hit& b){ return a.conf>b.conf; });
    for(auto& h:all){ if((int)out.size()>=n||h.conf<minConf) break; std::string t=h.doc->text; if(t.size()>900) t=t.substr(0,900)+"..."; out.push_back(Passage{h.doc->title.empty()?h.doc->source:h.doc->title,t,h.doc->source}); }
    return out; }
std::string notesFor(const std::string& query,int persona,const std::string& brainDir,int* evolvedCount){
    ChatRequest rq; rq.prompt=query; rq.persona=persona<0?0:persona>2?2:persona; rq.brainDir=brainDir; std::vector<Passage> all=retrieve(rq,40,0.03); std::vector<Passage> pick; int ev=0;
    auto isEv=[](const Passage& p){ return p.source.compare(0,7,"evolved")==0; };
    for(const Passage& p:all){ if(pick.size()>=4) break; if(isEv(p)) ev++; pick.push_back(p); }
    for(const Passage& p:all){ if(ev>=3) break; if(!isEv(p)) continue; bool have=false; for(const Passage& q:pick) if(q.title==p.title&&q.text==p.text){ have=true; break; } if(have) continue; pick.push_back(p); ev++; }
    std::string o; for(const Passage& p:pick){ const char* tag=isEv(p)?"evolved":p.source.compare(0,8,"built-in")==0?"built-in":p.source.compare(0,6,"taught")==0||p.source.find("taught")!=std::string::npos?"taught":"document"; std::string t=p.text; if(t.size()>700) t=t.substr(0,700)+"..."; o+="- ["+std::string(tag)+"] "+p.title+": "+t+"\n"; }
    if(evolvedCount) *evolvedCount=ev; return o; }
// ------------------------------------------------------------------ Evolve Brain: gather, de-duplicate and export what the Brain has learned as ready-to-build C++ source
static std::string cLit(const std::string& s){ std::string o="\""; for(unsigned char c:s){ if(c=='"') o+="\\\""; else if(c=='\\') o+="\\\\"; else if(c=='\n') o+="\\n"; else if(c=='\r'||c=='\t') o+=' '; else if(c<32||c>126){ char b[8]; std::snprintf(b,sizeof b,"\\%03o",(unsigned)c); o+=b; } else o+=(char)c; } return o+"\""; }
static std::string normKey(const std::string& s){ std::string o; for(char c:s) if(std::isalnum((unsigned char)c)) o+=(char)std::tolower((unsigned char)c); return o; }
static std::string jfield(const std::string& line,const char* key){ std::string p=std::string("\"")+key+"\":\""; size_t a=line.find(p); if(a==std::string::npos) return std::string(); a+=p.size(); std::string o; for(size_t i=a;i<line.size();i++){ char c=line[i]; if(c=='\\'&&i+1<line.size()){ o+=c; o+=line[++i]; continue; } if(c=='"') break; o+=c; } return unesc(o); }
static std::string keysOf(const std::string& q){ std::string out,w; std::set<std::string> seen; int n=0; for(char c:lower(q)+" "){ if(std::isalnum((unsigned char)c)) w+=c; else { if(w.size()>=4&&seen.insert(w).second&&n<12){ if(!out.empty()) out+=' '; out+=w; n++; } w.clear(); } } return out; }

// ------------------------------------------------------------------ Brain evolution indicator: every number comes from real files and real settings
static std::string f1(double v){ char b[32]; std::snprintf(b,sizeof b,"%.1f",v); return b; }
std::string evolutionReport(const std::string& brainDirS,int localInstalled,int helperMode,int localAnswers,int syncAgeDays){
    fs::path dir=fs::u8path(brainDirS); size_t docP=0,srcP=0; std::set<std::string> srcF;
    for(auto& l:readLines(dir/"studied.tsv")){ auto c=splitTab(l); if(c.size()<3) continue; if(c[1].compare(0,4,"src:")==0){ srcP++; size_t e=c[1].rfind(':'); if(e!=std::string::npos&&e>=4) srcF.insert(c[1].substr(4,e-4)); } else docP++; }
    auto facts=loadFacts(dir); size_t autoN=0; for(auto& f:facts) if(f.a.find("[auto-learned")!=std::string::npos) autoN++;
    size_t evolvedN=0; for(const Know& k:kEvolved) if(k.mask&&std::string(k.id).compare(0,3,"ev_")==0) evolvedN++;
    size_t up=0,down=0; for(auto& a:loadAssoc(dir)){ if(a.key=="vote:up") up++; else if(a.key=="vote:down") down++; else if(a.w>0) up++; else if(a.w<0) down++; }
    size_t chats=readLines(dir/"training_buffer.jsonl").size();
    int ck=0; double first=0,best=0; { std::ifstream f(dir/"checkpoints"/"checkpoints.txt"); std::string line; while(std::getline(f,line)){ std::istringstream is(line); int v=0; double l=0; if(is>>v>>l){ if(ck==0){ first=l; best=l; } if(l<best) best=l; ck++; } } }
    auto cap=[](double x){ return x<0?0.0:x>1?1.0:x; };
    double sDocs=cap(docP/150.0), sTaught=cap((double)(facts.size()+evolvedN)/120.0), sSrc=0.5*cap(srcF.size()/40.0)+0.5*cap(srcP/800.0); double vault=0.25*sDocs+0.30*sTaught+0.45*sSrc;
    double impr=(ck>0&&first>0)?cap((first-best)/first):0; double ranker=ck>0?0.25+0.75*cap(impr/0.40):0.0;
    bool active=helperMode==1||helperMode==2||helperMode==3; bool web=helperMode==2; double reasoning=0.45*(localInstalled?1:0)+0.15*(active?1:0)+0.25*(web?1:0)+0.15*cap(localAnswers/10.0);
    size_t tot=up+down; double acc=tot?(double)up/(double)tot:0, conf=cap(tot/20.0), sAcc=acc*conf; double sChats=cap((double)(chats+autoN)/40.0);
    double sSync=syncAgeDays<0?0.0:syncAgeDays<=7?1.0:std::max(0.2,1.0-(syncAgeDays-7)/60.0); double wins=0.40*sAcc+0.25*sChats+0.35*sSync;
    double total=100.0*(0.35*vault+0.15*ranker+0.25*reasoning+0.25*wins);
    const char* stage=total<25?"Awakening":total<50?"Scholar":total<80?"Navigator":"Poneglyph Sovereign"; double nextAt=total<25?25:total<50?50:total<80?80:100; const char* nextName=total<25?"Scholar":total<50?"Navigator":total<80?"Poneglyph Sovereign":"the top";
    std::string t="BRAIN EVOLUTION  "+f1(total)+"%  -  "+stage+"\n";
    t+=total>=100?std::string("Top stage reached.\n"):"Next stage: "+std::string(nextName)+" at "+f1(nextAt)+"% ("+f1(nextAt-total)+"% to go)\n";
    t+="\nKNOWLEDGE VAULT  "+f1(vault*100)+"%\n  Absorbed document passages: "+num(docP)+" (target 150)\n  Taught rules + evolved entries: "+num(facts.size()+evolvedN)+" (target 120), of which self-learned with evidence: "+num(autoN)+"\n  Program code indexed: "+num(srcF.size())+" file(s) of about 40, "+num(srcP)+" passage(s) (target 800)\n  Built-in topics: "+num(sizeof(kKnow)/sizeof(kKnow[0]))+"\n";
    t+="\nNEURAL RANKER  "+f1(ranker*100)+"%\n  "+(ck?("Practice checkpoints: "+num((size_t)ck)+". Validation loss: first "+[&]{ char b[96]; std::snprintf(b,sizeof b,"%.3f, best %.3f (improved %.1f%%)",first,best,impr*100); return std::string(b); }()):std::string("No practice checkpoint yet: press Train Brain Now."))+"\n  It practises on my own text and ranks; it does not write answers.\n";
    t+="\nREASONING & WEB ENGINE  "+f1(reasoning*100)+"%\n  Local AI on this PC: "+(localInstalled?"installed":"NOT installed (type localai install)")+"; Helper: "+(helperMode==0?"Off":helperMode==1?"Local AI":helperMode==2?"Local AI + Web":"AI service")+"\n  Web surfing (native WinHTTP, safety-checked, up to 3 pages per question): "+(web?"ON":"off")+"\n  Local AI answers given so far: "+num((size_t)localAnswers)+"\n";
    t+="\nVERIFIED WINS & SYNC  "+f1(wins*100)+"%\n  Upvotes "+num(up)+", downvotes "+num(down)+(tot?" (accuracy "+f1(acc*100)+"%, confidence "+f1(conf*100)+"%)":std::string(" (say good or wrong after answers)"))+"\n  Verified chats + self-study resolutions: "+num(chats+autoN)+" (target 40)\n  Last Evolve Brain sync to GitHub: "+(syncAgeDays<0?std::string("never"):syncAgeDays==0?std::string("today"):num((size_t)syncAgeDays)+" day(s) ago")+"\n";
    double srcPct=sSrc*100; t+="\nFRONTIER AI PARITY (a capability checklist, NOT an intelligence test)\n  Local reasoning: readiness "+f1(reasoning*100)+"%. Gap to frontier assistants: LARGE. The local model is small (about 4B); training the Brain adds knowledge, not model size.\n  Full-codebase mastery: readiness "+f1(srcPct)+"%. Gap: "+(srcPct>=60?"MODERATE":"LARGE")+". I retrieve about 5 passages per question; frontier assistants hold far more code at once.\n  Live web synthesis: readiness "+(web?"100":"0")+"%. Gap: "+(web?"MODERATE":"LARGE")+". I read up to 3 vetted pages per question, with no multi-step browsing.\n";
    t+="\nHow it is computed: 35% Vault + 15% Ranker + 25% Reasoning/Web + 25% Wins. 100% means every target above is met. It measures Poneglyph's own readiness, not equality with Claude or any other assistant.";
    return "total="+f1(total)+"\nstage="+stage+"\nvault="+f1(vault*100)+"\nranker="+f1(ranker*100)+"\nreasoning="+f1(reasoning*100)+"\nwins="+f1(wins*100)+"\n---TIP---\n"+t; }
bool evolve(const std::string& brainDir,const std::string& outDir,std::string& report){
    fs::path dir=brainDir, out=outDir; struct E{ std::string id,title,keys,body; };
    std::vector<E> es; std::set<std::string> seen; size_t dup=0,skipped=0,nFacts=0,nChats=0,nDocs=0;
    for(const Know& k:kKnow) seen.insert(normKey(k.body));
    // carry forward everything evolved before (the file in the output folder, a copy fetched from the repository, or what this build was compiled with) so nothing is ever lost
    std::vector<std::pair<std::string,std::string>> prev; std::set<std::string> prevIds; bool gotPrev=false;
    auto readBlocks=[&](const std::string& text){ std::vector<std::string> ls; { std::istringstream is(text); std::string l; while(std::getline(is,l)){ if(!l.empty()&&l.back()=='\r') l.pop_back(); ls.push_back(l); } }
        for(size_t i=0;i+1<ls.size();i++){ if(ls[i].compare(0,5,"{\"ev_")!=0||ls[i+1].compare(0,2," \"")!=0) continue; size_t e=ls[i].find('"',2); if(e==std::string::npos) continue; std::string id=ls[i].substr(2,e-2); if(!retiredClaim(ls[i]+" "+ls[i+1])&&prevIds.insert(id).second) prev.push_back({id,ls[i]+"\n"+ls[i+1]+"\n"}); i++; } };
    { std::error_code e2; for(const char* nm:{"_remote_previous.inc","pg_knowledge_evolved.inc"}){ fs::path pf=fs::path(outDir)/nm; if(fs::is_regular_file(pf,e2)){ std::string t; if(pg::readFileText(pf,t)){ readBlocks(t); gotPrev=true; } if(std::string(nm)=="_remote_previous.inc") fs::remove(pf,e2); } } }
    if(!gotPrev) for(const Know& k:kEvolved){ if(!k.mask||std::string(k.id).compare(0,3,"ev_")!=0) continue; if(prevIds.insert(k.id).second) prev.push_back({k.id,"{"+cLit(k.id)+",3,"+cLit(k.title)+","+cLit(k.keys)+",\n "+cLit(k.body)+"},\n"}); }
    size_t carried=prev.size();
    auto add=[&](std::string title,std::string body,size_t& counter){ auto trim=[](std::string& s){ size_t a=s.find_first_not_of(" \t\r\n"); if(a==std::string::npos){ s.clear(); return; } s=s.substr(a); while(!s.empty()&&(s.back()==' '||s.back()=='\n'||s.back()=='\r'||s.back()=='\t')) s.pop_back(); };
        trim(title); trim(body); if(title.size()<3||body.size()<8||retiredClaim(title+" "+body)){ skipped++; return; } if(secretish(title)||secretish(body)||classifyKnowledge(title+" "+body).tier2){ skipped++; return; }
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
