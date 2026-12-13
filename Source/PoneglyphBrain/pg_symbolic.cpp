#include "pg_symbolic.h"
#include "poneglyph/ini.hpp"
#include "poneglyph/pe.hpp"
#include "poneglyph/sha256.hpp"
#include "poneglyph/util.hpp"
#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <vector>
namespace pgbrain {
namespace fs=std::filesystem;
static std::vector<std::string> splitTokens(const std::string& s){
    std::vector<std::string> out; std::string cur; char quote=0;
    for(char c:s){
        if(quote){ if(c==quote){ out.push_back(cur); cur.clear(); quote=0; } else cur.push_back(c); }
        else if(c=='"'||c=='\''){ if(!cur.empty()){ out.push_back(cur); cur.clear(); } quote=c; }
        else if(c==' '||c=='\t'||c=='\n'||c=='\r'||c==','||c==';'||c=='?'){ if(!cur.empty()){ out.push_back(cur); cur.clear(); } }
        else cur.push_back(c);
    }
    if(!cur.empty()) out.push_back(cur);
    return out;
}
static bool looksLikePath(const std::string& t){ return t.find('\\')!=std::string::npos||t.find('/')!=std::string::npos||(t.size()>2&&t[1]==':'); }
static int findPath(const std::vector<std::string>& tok,int from=0){ for(size_t i=(size_t)from;i<tok.size();i++) if(looksLikePath(tok[i])) return (int)i; return -1; }
static bool isFile(const std::string& p){ std::error_code ec; fs::path q=fs::u8path(p); return fs::exists(q,ec)&&fs::is_regular_file(q,ec); }
static std::string trimEnd(std::string t){ while(t.size()>1&&(t.back()=='.'||t.back()=='!'||t.back()=='?'||t.back()==','||t.back()==';'||t.back()=='"'||t.back()=='\'')) t.pop_back(); return t; }
// Finds a real file named inside free text. Handles quotes and unquoted paths that contain spaces (it tries the longest text first).
// Returns true with [b,e) = the part of the text that named the file (quotes included).
static bool resolvePathInText(const std::string& text,std::string& path,size_t& b,size_t& e){
    for(size_t i=0;i<text.size();i++){ char q=text[i]; if(q!='"'&&q!='\'') continue; size_t j=text.find(q,i+1); if(j==std::string::npos) break; std::string c=text.substr(i+1,j-i-1);
        if(looksLikePath(c)&&isFile(c)){ path=c; b=i; e=j+1; return true; } i=j; }
    auto startOk=[&](size_t i){ if(i>0&&text[i-1]!=' '&&text[i-1]!='\t'&&text[i-1]!='('&&text[i-1]!=':'&&text[i-1]!=',') return false; size_t k=i; while(k<text.size()&&text[k]!=' ') k++; return looksLikePath(text.substr(i,k-i)); };
    for(size_t i=0;i<text.size();i++){ if(text[i]==' '||!startOk(i)) continue;
        std::vector<size_t> ends; for(size_t k=i+1;k<=text.size();k++) if(k==text.size()||text[k]==' '||text[k]==','||text[k]==';'||text[k]=='?') ends.push_back(k);
        for(size_t n=ends.size();n-->0;){ std::string c=trimEnd(text.substr(i,ends[n]-i)); if(c.size()>2&&isFile(c)){ path=c; b=i; e=i+c.size(); return true; } } }
    return false;
}
static bool hasWord(const std::string& low,const char* w){ return low.find(w)!=std::string::npos; }
static std::string hex8(uint32_t v){ char b[16]; std::snprintf(b,sizeof b,"0x%08X",(unsigned)v); return b; }
ToolResult runSymbolic(const std::string& prompt,const ToolContext* ctx){
    ToolResult r; std::string rest=prompt, pathStr; size_t pb=0,pe_=0; bool found=resolvePathInText(prompt,pathStr,pb,pe_);
    if(found) rest=prompt.substr(0,pb)+" "+prompt.substr(pe_);
    std::string low=pg::toLower(rest); auto tok=splitTokens(rest);
    { std::string t=low; while(!t.empty()&&(t.back()=='!'||t.back()=='.'||t.back()=='?'||t.back()==' ')) t.pop_back(); size_t b0=t.find_first_not_of(' '); if(b0!=std::string::npos) t=t.substr(b0);
      static const char* hello[]={"hi","hey","hello","yo","yow","hola","sup","good morning","good evening","hey there","hi there"};
      static const char* help[]={"help","what can you do","commands","how do you work","what do you do"};
      for(const char* h:hello) if(t==h){ r.handled=true; r.tool="greeting"; r.text="Hello! I am awake. Ask me about Poneglyph, your game, 4 GB / DXVK / add-ons, or ask me to check a file for real (SHA-256, PE header, ini value). Type help to see everything I can do."; return r; }
      for(const char* h:help) if(t==h){ r.handled=true; r.tool="help"; r.text="Here is what I can do:\n  - Check files for real: sha256 of \"C:\\Path\\file.exe\" | is \"C:\\Path\\game.exe\" 4gb large address aware? | ini value Section.Key in \"C:\\Path\\file.ini\"\n  - Say \"my game\" or \"my config\" and I use the game you picked (spaces in paths are fine).\n  - Answer questions about Poneglyph, add-ons, the 4 GB flag, DXVK, backups, logs, stutter and crashes.\n  - Sogeking: say \"scan\" and he reports what he sees on your PC (read-only).\n  - Learn: teach: question => answer  |  remember that ...  |  say good / wrong after an answer  |  forget that: ...\n  - Ask \"what have you learned?\" for my real memory status."; return r; } }
    bool sha=hasWord(low,"sha256")||hasWord(low,"sha-256")||hasWord(low,"sha 256")||hasWord(low,"hash");
    bool peW=hasWord(low,"pe header")||hasWord(low,"large address")||hasWord(low," laa")||hasWord(low,"4gb")||hasWord(low,"4 gb")||hasWord(low,"architecture")||hasWord(low,"x86")||hasWord(low,"x64")||hasWord(low,"32-bit")||hasWord(low,"64-bit");
    bool iniWords=hasWord(low,"ini value")||hasWord(low,"setting")||hasWord(low,"value")||hasWord(low,"key")||hasWord(low,"section")||hasWord(low,"read");
    bool mine=hasWord(low,"my game")||hasWord(low,"the game")||hasWord(low,"game exe")||hasWord(low,"my exe")||hasWord(low,"game.exe");
    bool mineCfg=hasWord(low,"my config")||hasWord(low,"my settings")||hasWord(low,"my ini")||hasWord(low,"poneglyph.ini")||hasWord(low,"my setting");
    bool that=hasWord(low,"that file")||hasWord(low,"same file")||hasWord(low," it")||hasWord(low,"its ");
    std::string ext; for(const auto& t:tok){ size_t d=t.rfind('.'); if(d!=std::string::npos&&d>0&&t.size()-d>=3&&t.size()-d<=5&&!looksLikePath(t)) ext=t; }
    auto firstAt=[&](std::initializer_list<const char*> ks){ size_t m=std::string::npos; for(const char* k:ks){ size_t p=low.find(k); if(p<m) m=p; } return m; };
    bool wantsSha=sha&&!peW, wantsPe=peW&&!sha, wantsIni=false;
    if(sha&&peW){ bool shaFirst=firstAt({"sha256","sha-256","sha 256","hash"})<firstAt({"pe header","large address"," laa","4gb","4 gb","architecture","x86","x64","32-bit","64-bit"}); wantsSha=shaFirst; wantsPe=!shaFirst; }
    std::string pl=pg::toLower(pathStr); bool pathIsIni=pl.size()>4&&pl.compare(pl.size()-4,4,".ini")==0;
    if(!wantsSha&&!wantsPe) wantsIni=(found?pathIsIni:(mineCfg||hasWord(low,".ini")))||(iniWords&&mineCfg);
    if(!wantsSha&&!wantsPe&&!wantsIni) return r;
    if(!found){
        if(ctx&&!ctx->gameExe.empty()&&mine&&!wantsIni&&isFile(ctx->gameExe)){ pathStr=ctx->gameExe; found=true; }
        else if(ctx&&!ctx->config.empty()&&(mineCfg||wantsIni)&&isFile(ctx->config)){ pathStr=ctx->config; found=true; wantsIni=!wantsSha&&!wantsPe; }
        else if(ctx&&!ctx->lastPath.empty()&&that&&isFile(ctx->lastPath)){ pathStr=ctx->lastPath; found=true; }
        else if(ctx&&!ctx->gameExe.empty()&&mine&&isFile(ctx->gameExe)){ pathStr=ctx->gameExe; found=true; }
        if(!found&&findPath(tok)<0&&ext.empty()&&(hasWord(low,"what is a ")||hasWord(low,"what is sha")||hasWord(low,"what are ")||hasWord(low,"what's a ")||hasWord(low,"explain")||hasWord(low,"how does")||hasWord(low,"how do"))) return r;
        bool asksToDo=hasWord(low," of ")||hasWord(low," for ")||hasWord(low,"give me")||hasWord(low,"compute")||hasWord(low,"calculate")||hasWord(low,"check ")||hasWord(low,"show me")||hasWord(low,"read ")||hasWord(low,"is ");
        if(!found&&findPath(tok)<0&&ext.empty()&&!mine&&!mineCfg&&!(that&&asksToDo&&false)&&!asksToDo) return r;   // a general question: the knowledge base answers it
        if(!found&&findPath(tok)<0&&ext.empty()&&!mine&&!mineCfg&&hasWord(low,"what is a ")) return r;
    }
    r.handled=true;
    if(!found){ int pi0=findPath(tok); if(pi0>=0){ r.tool="file-check"; r.text="I could not find a file at: "+tok[pi0]+"\n(Paths with spaces are fine. Check the spelling, or put the path in quotes.)"; return r; }
        r.tool="none"; r.text="I can check that for real, but I need the file. Give me the full path (for example C:\\Games\\Game\\game.exe), or choose your game on Home and say \"my game\"."; return r; }
    fs::path path=fs::u8path(pathStr); r.usedPath=pathStr; std::string shown=pathStr;
    for(auto& t:tok) while(t.size()>1&&(t.back()=='.'||t.back()=='!'||t.back()==')')&&looksLikePath(t)) t.pop_back();
    int pi=-1; (void)pi;
    if(wantsIni){
        std::string sec,key; std::vector<std::string> cand;
        static const char* stop[]={"what","whats","is","the","ini","value","in","of","for","key","section","setting","settings","read","tell","me","get","show","give","please","a","an","file","from","at","its","are","was","does","do","set","to","my","config","mine","poneglyph","that","it"};
        for(size_t i=0;i<tok.size();i++){ std::string t=tok[i]; if(t.empty()||looksLikePath(t)) continue; std::string tl=pg::toLower(t); bool isStop=false; for(const char* sw:stop) if(tl==sw) isStop=true; if(isStop) continue;
            while(!t.empty()&&(t.front()=='['||t.front()=='"')) t.erase(t.begin()); while(!t.empty()&&(t.back()==']'||t.back()=='"')) t.pop_back(); if(!t.empty()) cand.push_back(t); }
        for(const auto& t:cand){ size_t dot=t.find('.'); if(dot!=std::string::npos&&dot>0&&dot+1<t.size()){ sec=t.substr(0,dot); key=t.substr(dot+1); break; } }
        if(sec.empty()&&cand.size()>=2){ sec=cand[0]; key=cand[1]; }
        r.tool="ini-reader";
        if(sec.empty()||key.empty()){ r.text="Tell me the section and the key, for example: ini value Renderer.Mode in my config"; return r; }
        pg::IniFile f; if(!f.load(path)){ r.text="I could not read the ini file: "+shown; return r; }
        const std::string sentinel("\x01<unset>"); std::string v=f.get(sec,key,sentinel);
        r.text=(v==sentinel)?("["+sec+"] "+key+" is not set in that file."):("["+sec+"] "+key+" = "+v+"   (read just now from the file)"); return r;
    }
    if(wantsSha){ r.tool="sha256"; std::string hex; if(!pg::Sha256::ofFile(path,hex)){ r.text="I could not read that file to hash it: "+shown; return r; }
        r.text="SHA-256 of "+path.filename().string()+": "+hex+"   (computed just now by Poneglyph's own SHA-256)"; return r; }
    r.tool="pe-header"; pg::PeInfo pe=pg::inspectPe(path);
    if(!pe.valid){ r.text="That file is not a valid PE (Windows program) file: "+pe.error; return r; }
    r.text=path.filename().string()+": "+pe.archName()+(pe.isDll?", DLL":(pe.isExe?", program (EXE)":""))+"; 4 GB (Large Address Aware) flag: "+(pe.laa?"ON":"OFF")+"; size "+std::to_string((unsigned long long)pe.fileSize)+" bytes; build time stamp "+hex8(pe.timestamp)+"; stored checksum "+hex8(pe.storedChecksum)+", calculated "+hex8(pe.calculatedChecksum)+"   (read just now from the file)";
    return r;
}
}
