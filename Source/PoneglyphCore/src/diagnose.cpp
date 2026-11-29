#include "poneglyph/diagnose.hpp"
#include "poneglyph/util.hpp"
#include <fstream>
#include <cstdio>
#include <algorithm>
namespace pg {
static std::string hex(uint32_t c){ char b[16]; std::snprintf(b,sizeof b,"0x%08X",c); return b; }
ExitDiagnosis translateExitCode(uint32_t code,uint64_t ws,uint64_t priv){
    ExitDiagnosis d; d.certainty="certain";
    if(code==0){ d.title="The game closed normally (exit code 0)."; d.explanation="Nothing went wrong that Windows can see."; return d; }
    d.abnormal=true;
    switch(code){
    case 0xC0000005u: {
        d.title="The game crashed: access violation ("+hex(code)+")";
        uint64_t used=std::max(ws,priv); const uint64_t lim=(uint64_t)(3.5*1024.0*1024.0*1024.0);
        if(used==0){ d.explanation="The program touched memory it was not allowed to use. Poneglyph has no memory reading from just before the crash, so it cannot say why. Common causes are a graphics driver or Direct3D fault, a faulty mod, or running out of memory."; d.certainty="unknown"; }
        else if(used>=lim){ d.explanation="Just before it stopped the game was using about "+std::to_string(used/(1024*1024))+" MB, which is close to the 4 GB limit of a 32-bit program. Running out of memory is a LIKELY cause. Turning on the 4 GB setting (Memory page) or switching off heavy mods may help."; d.certainty="likely"; }
        else { d.explanation="Just before it stopped the game was using about "+std::to_string(used/(1024*1024))+" MB, which is NOT near the 4 GB limit, so running out of memory is unlikely. The code alone cannot tell the cause; common ones are a graphics driver or Direct3D (shader/device) fault, or a faulty mod. Try switching mods off one at a time."; d.certainty="unlikely memory; cause unknown"; }
        return d; }
    case 0xC0000135u: d.title="A required file (DLL) was not found ("+hex(code)+")"; d.explanation="Windows could not find a library the game needs, so it could not start. Typical causes are a missing DirectX 9 runtime or a missing 32-bit (x86) Visual C++ runtime. The log of the last start may name the file."; return d;
    case 0xC000007Bu: d.title="A file could not be loaded: wrong type ("+hex(code)+")"; d.explanation="Windows refused a file because it is the wrong kind (for example a 64-bit file used by a 32-bit game, or a damaged file). Typical causes are a mod or library built for the wrong architecture, or a missing 32-bit runtime."; return d;
    case 0xC0000142u: d.title="A library failed to start ("+hex(code)+")"; d.explanation="A DLL was found but could not initialise. A broken mod or runtime library is a common cause."; return d;
    case 0xC0000409u: d.title="The program stopped itself after detecting damage ("+hex(code)+")"; d.explanation="This is Windows' 'stack buffer overrun / fast fail' stop. It means the program found its own memory in a bad state; the cause cannot be told from the code."; return d;
    case 0xC00000FDu: d.title="Stack overflow ("+hex(code)+")"; d.explanation="The program used up its call stack (usually an endless loop of calls inside a program or mod)."; return d;
    case 0xC0000374u: d.title="Heap corruption ("+hex(code)+")"; d.explanation="The program's memory manager found that memory had been damaged, often by a faulty mod or driver. The exact cause cannot be told from the code."; return d;
    }
    d.certainty="unknown";
    if(code>=0xC0000000u){ d.title="The game stopped with Windows error "+hex(code); d.explanation="Poneglyph does not have a plain-language meaning for this code, and will not guess. Search the code on the Microsoft 'NTSTATUS' list, and share it with whoever is helping you."; }
    else { d.title="The game ended with exit code "+std::to_string(code); d.explanation="Windows programs use 0 for a normal finish, but each program decides what other numbers mean, so Poneglyph cannot tell what this one means. It may be a normal 'quit' or an error."; }
    return d;
}
CommitLevel commitLevel(double mb){ if(mb<3000.0) return CommitLevel::Good; if(mb<=3600.0) return CommitLevel::Caution; return CommitLevel::Danger; }
const char* commitLevelText(CommitLevel l){ return l==CommitLevel::Good?"Good":(l==CommitLevel::Caution?"Getting high":"Danger - close to the 4 GB limit"); }
bool HangTracker::tick(bool hungNow,int thr){
    if(!hungNow){ hungSeconds=0; flagged=false; return false; }
    hungSeconds++; if(hungSeconds>=thr&&!flagged){ flagged=true; events++; return true; } return false;
}
bool isProtectedInstallPath(const fs::path& p){
    std::string s=toLower(pathToUtf8(p)); std::replace(s.begin(),s.end(),'/','\\'); s+="\\";
    return s.find("\\program files\\")!=std::string::npos||s.find("\\program files (x86)\\")!=std::string::npos;
}
bool canWriteDirectory(const fs::path& dir,std::string& err){
    std::error_code ec; if(!fs::is_directory(dir,ec)){ err="The folder does not exist."; return false; }
    fs::path f=dir/(".pg_write_test_"+nowStampCompact()+".tmp");
    { std::ofstream o(f,std::ios::binary|std::ios::trunc); if(!o){ err="Windows would not let Poneglyph create a file here."; return false; } o.put('x'); o.flush(); if(!o){ err="Windows would not let Poneglyph write a file here."; fs::remove(f,ec); return false; } }
    fs::remove(f,ec); return true;
}
}
