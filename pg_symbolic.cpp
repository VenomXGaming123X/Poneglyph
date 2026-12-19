#include "pg_symbolic.h"
#include "poneglyph/ini.hpp"
#include "poneglyph/pe.hpp"
#include "poneglyph/sha256.hpp"
#include "poneglyph/util.hpp"
#include <cstdio>
#include <filesystem>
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
static std::string hex8(uint32_t v){ char b[16]; std::snprintf(b,sizeof b,"0x%08X",(unsigned)v); return b; }
ToolResult runSymbolic(const std::string& prompt){
    ToolResult r; std::string low=pg::toLower(prompt); auto tok=splitTokens(prompt);
    for(auto& t:tok) if(looksLikePath(t)) while(t.size()>1&&(t.back()=='.'||t.back()=='!'||t.back()==')')) t.pop_back();
    bool wantsIni=low.find(".ini")!=std::string::npos&&(low.find("value")!=std::string::npos||low.find("setting")!=std::string::npos||low.find("read")!=std::string::npos||low.find("what is")!=std::string::npos);
    bool wantsSha=low.find("sha256")!=std::string::npos||low.find("sha-256")!=std::string::npos||low.find("hash")!=std::string::npos;
    bool wantsPe=low.find("pe header")!=std::string::npos||low.find("large address")!=std::string::npos||low.find(" laa")!=std::string::npos||low.find("4gb")!=std::string::npos||low.find("4 gb")!=std::string::npos||low.find("architecture")!=std::string::npos||low.find("x86")!=std::string::npos||low.find("x64")!=std::string::npos||low.find("32-bit")!=std::string::npos||low.find("64-bit")!=std::string::npos;
    { std::string t=low; while(!t.empty()&&(t.back()=='!'||t.back()=='.'||t.back()=='?'||t.back()==' ')) t.pop_back(); size_t b0=t.find_first_not_of(' '); if(b0!=std::string::npos) t=t.substr(b0);
      static const char* hello[]={"hi","hey","hello","yo","yow","hola","sup","good morning","good evening","hey there","hi there"};
      static const char* help[]={"help","what can you do","commands","how do you work","what do you do"};
      for(const char* h:hello) if(t==h){ r.handled=true; r.tool="greeting"; r.text="Hello! I am awake. I can check things for real, never guess: ask me for a file\'s SHA-256, a program\'s PE header (4 GB flag, architecture) or an ini value. Type help to see examples."; return r; }
      for(const char* h:help) if(t==h){ r.handled=true; r.tool="help"; r.text="I can check three things on your PC, read-only, and answer from the real result:\n  1. sha256 of \"C:\\Path\\file.exe\"\n  2. is \"C:\\Path\\game.exe\" 4gb large address aware?\n  3. ini value Section.Key in \"C:\\Path\\file.ini\"\nEverything else I will not guess. Turn Learning on if you want me to keep verified answers to learn from."; return r; } }
    if(!wantsIni&&!wantsSha&&!wantsPe) return r;
    int pi=findPath(tok); r.handled=true;
    if(pi<0){ r.tool="none"; r.text="I can check that for real, but I need the full path of the file (for example C:\\Games\\Game\\game.exe)."; return r; }
    fs::path path=fs::u8path(tok[pi]); std::error_code ec;
    if(!fs::exists(path,ec)||!fs::is_regular_file(path,ec)){ r.tool="file-check"; r.text="I could not find a file at: "+tok[pi]; return r; }
    if(wantsIni){
        std::string sec,key; std::vector<std::string> cand;
        static const char* stop[]={"what","whats","is","the","ini","value","in","of","for","key","section","setting","settings","read","tell","me","get","show","give","please","a","an","file","from","at","its","are","was","does","do","set","to"};
        for(size_t i=0;i<tok.size();i++){ if((int)i==pi) continue; std::string t=tok[i]; if(t.empty()||looksLikePath(t)) continue; std::string tl=pg::toLower(t); bool isStop=false; for(const char* sw:stop) if(tl==sw) isStop=true; if(isStop) continue;
            while(!t.empty()&&(t.front()=='['||t.front()=='"')) t.erase(t.begin()); while(!t.empty()&&(t.back()==']'||t.back()=='"')) t.pop_back(); if(!t.empty()) cand.push_back(t); }
        for(const auto& t:cand){ size_t dot=t.find('.'); if(dot!=std::string::npos&&dot>0&&dot+1<t.size()){ sec=t.substr(0,dot); key=t.substr(dot+1); break; } }
        if(sec.empty()&&cand.size()>=2){ sec=cand[0]; key=cand[1]; }
        r.tool="ini-reader";
        if(sec.empty()||key.empty()){ r.text="Tell me the section and the key, for example: ini value Renderer.Mode in "+tok[pi]; return r; }
        pg::IniFile f; if(!f.load(path)){ r.text="I could not read the ini file: "+tok[pi]; return r; }
        const std::string sentinel("\x01<unset>"); std::string v=f.get(sec,key,sentinel);
        r.text=(v==sentinel)?("["+sec+"] "+key+" is not set in that file."):("["+sec+"] "+key+" = "+v+"   (read just now from the file)"); return r;
    }
    if(wantsSha){ r.tool="sha256"; std::string hex; if(!pg::Sha256::ofFile(path,hex)){ r.text="I could not read that file to hash it: "+tok[pi]; return r; }
        r.text="SHA-256 of "+path.filename().string()+": "+hex+"   (computed just now by Poneglyph's own SHA-256)"; return r; }
    r.tool="pe-header"; pg::PeInfo pe=pg::inspectPe(path);
    if(!pe.valid){ r.text="That file is not a valid PE (Windows program) file: "+pe.error; return r; }
    r.text=path.filename().string()+": "+pe.archName()+(pe.isDll?", DLL":(pe.isExe?", program (EXE)":""))+"; 4 GB (Large Address Aware) flag: "+(pe.laa?"ON":"OFF")+"; size "+std::to_string((unsigned long long)pe.fileSize)+" bytes; build time stamp "+hex8(pe.timestamp)+"; stored checksum "+hex8(pe.storedChecksum)+", calculated "+hex8(pe.calculatedChecksum)+"   (read just now from the file)";
    return r;
}
}
