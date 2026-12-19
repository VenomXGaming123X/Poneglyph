// Poneglyph Manager v1.0 - Windows desktop application (64-bit). Separate from the game process.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <uxtheme.h>
#include <richedit.h>
#include <dbt.h>
#include <winevt.h>
#include <winhttp.h>
#include <wincrypt.h>
#include <dwmapi.h>
#include <windowsx.h>
#include <functional>
#include <thread>
#include <mutex>
#include <map>
#include <fstream>
#include <algorithm>
#include <cmath>
#include <cwctype>
#include "theme.hpp"
#include "resource.h"
#include "poneglyph/util.hpp"
#include "poneglyph/ini.hpp"
#include "poneglyph/log.hpp"
#include "poneglyph/steam.hpp"
#include "poneglyph/json.hpp"
#include "poneglyph/ownerbind.hpp"
#include "pg_brain_api.h"
#include <atomic>
#include <cctype>
#include <memory>
#include <thread>
#include "poneglyph/games.hpp"
#include "poneglyph/addons.hpp"
#include "poneglyph/ops.hpp"
#include "poneglyph/report.hpp"
#include "poneglyph/sha256.hpp"
#include "poneglyph/launchopts.hpp"
#include "poneglyph/diagnose.hpp"
#include "controllers.hpp"
#define PG_MANAGER_VERSION "1.1.0"
using namespace pg;

// ------------------------------------------------------------------ small helpers
static std::wstring W(const std::string& s){ if(s.empty()) return L""; int n=MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0); std::wstring w((size_t)n,L'\0'); MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),&w[0],n); return w; }
static std::string U(const std::wstring& w){ if(w.empty()) return ""; int n=WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),nullptr,0,nullptr,nullptr); std::string s((size_t)n,'\0'); WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),&s[0],n,nullptr,nullptr); return s; }
static std::wstring Crlf(const std::string& s){ std::wstring w=W(s),o; for(size_t i=0;i<w.size();i++){ if(w[i]==L'\n'&&(i==0||w[i-1]!=L'\r')) o+=L"\r\n"; else o+=w[i]; } return o; }

// ------------------------------------------------------------------ state
enum { PG_HOME,PG_ADDONS,PG_PERF,PG_MEM,PG_OPTIONS,PG_BACKUPS,PG_SETTINGS,PG_HELP,PG_SOGEKING,PG_LOUNGE,PG_COUNT };
static const wchar_t* kPageNames[PG_COUNT]={L"Home",L"Add-ons",L"Performance",L"Memory (4 GB)",L"Game Options",L"Backups",L"Settings",L"Help",L"Sogeking",L"Developers Lounge"};
enum { ID_NAV=100, ID_PROFILE=110, ID_APPBTN=200 };
enum { B_CHOOSE_EXE=200,B_SEARCH_DIR,B_INSTALL_ENGINE,B_REMOVE_ENGINE,B_LAUNCH,B_OPEN_GAME,
       B_SCAN,B_ENABLE,B_DISABLE,B_INSTALL_ZIP,B_REMOVE_PKG,B_OPEN_ADDONS,
       B_MON_START,B_MON_STOP,B_EXPORT_CSV,B_REPORT,B_SAVE_REPORT,B_COMPARE,B_LAUNCH_MON,
       B_LAA_CHECK,B_LAA_ENABLE,B_LAA_RESTORE,
       B_BK_RESTORE,B_BK_OPEN,
       T_ENABLED,T_LOADADDONS,T_FRAMESTATS,C_SUMMARY,C_LOGLEVEL,C_THEME,B_SAVE_SETTINGS,
       B_README,B_OPEN_LOGS,B_SUPPORT,
       H_VOICE,O_FULLSCREEN,O_VOICEJP,O_DECIDE,C_RES,C_MSAA,C_SHADOW,B_OPT_SAVE,ID_MEMCARD,
       C_FONT,C_FSIZE,T_BOLD,T_WELCOME,ID_HERO,ID_HOMEVIEW,C_RENDERER,ID_QUICKPLAY,T_TRAY,T_EXPLAIN,O_FPS,O_ANISO,O_VSYNC,O_FPSCAP,O_MAPSIZE,B_SOG_SCAN,O_DISPMODE,O_MONITOR,O_REFRESH,O_TRIPLE,O_MIPBIAS,O_PLAYHZ,H_SEC1,H_SEC2,H_SEC3,H_SEC4,O_LOUNGE_WHO,O_LOUNGE_LEARN,B_LOUNGE_TRAIN,B_LOUNGE_SEND,O_LOUNGE_NET,B_LOUNGE_ATTACH,B_LOUNGE_CLEAR,B_LOUNGE_SIGNIN,O_UPDATE };
#define WM_APP_DONE (WM_APP+1)
struct Page { std::vector<HWND> buttons; HWND main=nullptr, second=nullptr, card=nullptr; };
static HINSTANCE g_inst; static HWND g_hwnd, g_status, g_progress; static Page g_pages[PG_COUNT];
static int g_page=PG_HOME, g_theme=0, g_cur=0, g_dpi=96; static HFONT g_fBody,g_fBold,g_fTitle,g_fSmall,g_fText,g_fMono,g_fHead; static int g_nextStep=0; static wchar_t g_faceBody[LF_FACESIZE]=L"Segoe UI",g_faceMono[LF_FACESIZE]=L"Consolas",g_faceHead[LF_FACESIZE]=L"Segoe UI";
static int g_laaState=-1; static LaunchOptions g_opt; static std::vector<ControllerInfo> g_ctl;
static const wchar_t* kFontNames[5]={L"Inter",L"Exo 2",L"Rajdhani",L"Chakra Petch",L"Nunito"};
static const wchar_t* kSizeNames[4]={L"Small",L"Medium",L"Large",L"Extra large"}; static const int kSizeTenths[4]={90,100,110,130};
static int g_fontIdx=0,g_sizeIdx=1,g_hover=0,g_capHover=0,g_homeScroll=0; static bool g_bold=false,g_welcome=true,g_helpOpen=false; static RECT g_helpRect{}; static int g_renderMode=0; static std::string g_exitText; static bool g_trayOpt=false,g_explainOpt=true; static bool g_running=false, g_fpsOverlay=false; static int g_playHz=0; static bool g_hzChanged=false; static std::vector<int> g_hzList; static HWND g_loungeEdit=nullptr,g_loungeSend=nullptr; static int g_loungeWho=0; static bool g_loungeLearn=false; static std::string g_loungeText,g_chatL,g_chatR; static HWND g_loungeRight=nullptr; static bool g_internetOn=false; static int g_busyTick=0; static std::string g_busyText; static std::atomic<bool> g_brainBusy(false); static HMODULE g_brainDll=nullptr; static int g_mipIdx=0,g_anisoIdx=0,g_vsyncIdx=0,g_capIdx=0,g_dispModeIdx=0,g_monitorIdx=0,g_refreshIdx=0; static bool g_triple=false; static const int kRefresh[8]={0,60,75,100,120,144,165,240}; static const int kAniso[5]={0,2,4,8,16}, kCap[15]={0,30,40,45,50,60,72,75,90,100,120,144,165,180,240}; static const char* kVsyncKey[3]={"default","off","on"}; static const char* kMipKey[4]={"default","-0.5","-1","0.5"}; static std::string g_runInfo,g_runName,g_runSince,g_runStamp; static HangTracker g_hang; static uint64_t g_lastWS=0,g_lastPriv=0;
static HBRUSH g_brBg,g_brSide,g_brEdit; static std::map<int,bool> g_toggle; static int g_summarySecs=10, g_logLevel=2;
static Logger g_mlog, g_oplog; static std::mutex g_mx; static bool g_busy=false;
struct Profile { GameId id; fs::path exe; };
static Profile g_prof[3]={{GameId::FFXIII,{}},{GameId::FFXIII2,{}},{GameId::LR,{}}};
static std::vector<AddonEntry> g_scan; static std::vector<ProcSample> g_samples;
struct Mon { DWORD pid=0; HANDLE h=nullptr; ULONGLONG lastCpu=0, lastTick=0; bool on=false; } g_mon;
static const Theme& T(){ return kThemes[g_theme]; }
static int S(int v){ return MulDiv(v,g_dpi,96); }
static fs::path appDataDir(){ wchar_t p[MAX_PATH]; if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_APPDATA,nullptr,0,p))) return fs::path(p)/L"Poneglyph"; return fs::temp_directory_path()/L"Poneglyph"; }
static fs::path exeDir(){ wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr,p,MAX_PATH); return fs::path(p).parent_path(); }
static const GameInfo* curGame(){ return gameInfo(g_prof[g_cur].id); }
static bool haveExe(){ return !g_prof[g_cur].exe.empty(); }
static ProfilePaths curPaths(){ return ProfilePaths::forGameDir(g_prof[g_cur].exe.parent_path()); }
static void Msg(const std::string& title,const std::string& body,UINT icon=MB_ICONINFORMATION){ MessageBoxW(g_hwnd,W(body).c_str(),W(title).c_str(),MB_OK|icon); }
static bool Ask(const std::string& title,const std::string& body){ return MessageBoxW(g_hwnd,W(body).c_str(),W(title).c_str(),MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES; }
static void SetStatus(const std::string& s,bool busy=false){ SetWindowTextW(g_status,W(s).c_str()); if(g_progress){ ShowWindow(g_progress,busy?SW_SHOW:SW_HIDE); SendMessage(g_progress,PBM_SETMARQUEE,busy?TRUE:FALSE,40); } }
static bool IsHeaderLine(const std::wstring& l){
    size_t i=0; while(i<l.size()&&l[i]==L' ') i++; if(i>=l.size()) return false; std::wstring t=l.substr(i);
    int up=0,lo=0; for(wchar_t c:t){ if(c>=L'A'&&c<=L'Z') up++; else if(c>=L'a'&&c<=L'z') lo++; } if(lo==0&&up>=4) return true;
    int tu=0,tl=0; for(wchar_t c:t){ if(c==L' '||c==L'(') break; if(c>=L'A'&&c<=L'Z') tu++; else if(c>=L'a'&&c<=L'z') tl++; } return tu>=4&&tl==0;
}
static void PutText(HWND h,const std::string& text,bool mono=false,bool firstIsTitle=false){
    if(!h) return; std::wstring w=W(text), body; body.reserve(w.size()); for(wchar_t c:w){ if(c==L'\r') continue; body+=(c==L'\n')?L'\r':c; }
    SETTEXTEX st{ST_DEFAULT,1200}; SendMessageW(h,EM_SETTEXTEX,(WPARAM)&st,(LPARAM)body.c_str()); SendMessageW(h,EM_SETBKGNDCOLOR,0,(LPARAM)T().listAlt);
    CHARFORMAT2W cf{}; cf.cbSize=sizeof cf; cf.dwMask=CFM_COLOR|CFM_FACE|CFM_SIZE|CFM_BOLD; cf.dwEffects=0; cf.crTextColor=T().text; cf.yHeight=MulDiv((int)((mono?100:105)*kSizeTenths[g_sizeIdx]/100.0)*2,g_dpi,96); lstrcpyW(cf.szFaceName,mono?g_faceMono:g_faceBody);
    SendMessageW(h,EM_SETSEL,0,-1); SendMessageW(h,EM_SETCHARFORMAT,SCF_SELECTION,(LPARAM)&cf);
    PARAFORMAT2 pf{}; pf.cbSize=sizeof pf; pf.dwMask=PFM_SPACEAFTER|PFM_LINESPACING|PFM_STARTINDENT|PFM_RIGHTINDENT; pf.dySpaceAfter=40; pf.bLineSpacingRule=5; pf.dyLineSpacing=24; pf.dxStartIndent=240; pf.dxRightIndent=200;
    SendMessageW(h,EM_SETPARAFORMAT,0,(LPARAM)&pf);
    LONG pos=0; size_t a=0; bool first=true;
    while(a<=body.size()){ size_t e=body.find(L'\r',a); if(e==std::wstring::npos) e=body.size(); std::wstring line=body.substr(a,e-a); LONG len=(LONG)line.size();
        auto color=[&](LONG from,LONG to,COLORREF c,bool bold,int pt){ CHARFORMAT2W f{}; f.cbSize=sizeof f; f.dwMask=CFM_COLOR|CFM_BOLD|(pt?CFM_SIZE:0); f.dwEffects=bold?CFE_BOLD:0; f.crTextColor=c; if(pt) f.yHeight=MulDiv(pt*20,g_dpi,96); SendMessageW(h,EM_SETSEL,from,to); SendMessageW(h,EM_SETCHARFORMAT,SCF_SELECTION,(LPARAM)&f); };
        if(len>0){
            if(first&&firstIsTitle) color(pos,pos+len,T().header,true,mono?12:15);
            else if(IsHeaderLine(line)) color(pos,pos+len,T().header,true,0);
            else { bool rule=len>=10; for(wchar_t c:line) if(c!=L'='&&c!=L'-') rule=false; if(rule) color(pos,pos+len,T().border,false,0); }
            size_t lb=line.find(L'['), rb=line.find(L']'); if(lb!=std::wstring::npos&&rb!=std::wstring::npos&&rb>lb&&line.find(L"[ ")==lb){ std::wstring tok=line.substr(lb,rb-lb+1); COLORREF c=T().dim; if(tok.find(L"DONE")!=std::wstring::npos) c=T().ok; else if(tok.find(L"TO DO")!=std::wstring::npos) c=T().accent; else if(tok.find(L"NEEDS")!=std::wstring::npos) c=T().warn; color(pos+(LONG)lb,pos+(LONG)rb+1,c,true,0); }
        }
        first=false; pos+=len+1; if(e>=body.size()) break; a=e+1; }
    SendMessageW(h,EM_SETSEL,0,0); SendMessageW(h,WM_VSCROLL,SB_TOP,0);
}
static void SetMain(int pg,const std::string& text){ PutText(g_pages[pg].main,text,pg==PG_PERF,pg==PG_HOME); }
static void RunAsync(const std::string& msg,std::function<void()> work,std::function<void()> done){
    if(g_busy){ Msg("Please wait","Another operation is still running. It will finish in a moment."); return; }
    g_busy=true; SetStatus(msg,true);
    std::thread([work,done]{ work(); auto* d=new std::function<void()>(done); PostMessageW(g_hwnd,WM_APP_DONE,0,(LPARAM)d); }).detach();
}
// ------------------------------------------------------------------ settings persistence
static void LoadManagerSettings(){
    IniFile i; i.load(appDataDir()/"manager.ini"); g_theme=std::clamp(i.getInt("UI","Theme",0),0,kThemeCount-1); g_cur=std::clamp(i.getInt("UI","Profile",0),0,2); g_fontIdx=std::clamp(i.getInt("UI","Font",0),0,4); g_sizeIdx=std::clamp(i.getInt("UI","Size",1),0,3); g_bold=i.getBool("UI","Bold",false); g_welcome=i.getBool("UI","Welcome",true); g_trayOpt=i.getBool("UI","TrayWhilePlaying",false); g_loungeWho=std::clamp(i.getInt("Lounge","Who",0),0,2); g_loungeLearn=i.getBool("Lounge","Learn",false); g_internetOn=i.getBool("Lounge","Internet",false); g_explainOpt=i.getBool("UI","ExplainExit",true);
    for(auto& p:g_prof){ auto gi=gameInfo(p.id); auto e=i.get(std::string("Game.")+gi->key,"Exe"); if(!e.empty()) p.exe=pathFromUtf8(e); }
}
static void SaveManagerSettings(){
    IniFile i; i.setInt("UI","Theme",g_theme); i.setInt("UI","Profile",g_cur); i.setInt("UI","Font",g_fontIdx); i.setInt("UI","Size",g_sizeIdx); i.setBool("UI","Bold",g_bold); i.setBool("UI","Welcome",g_welcome); i.setBool("UI","TrayWhilePlaying",g_trayOpt); i.setInt("Lounge","Who",g_loungeWho); i.setBool("Lounge","Learn",g_loungeLearn); i.setBool("Lounge","Internet",g_internetOn); i.setBool("UI","ExplainExit",g_explainOpt);
    for(auto& p:g_prof){ auto gi=gameInfo(p.id); if(!p.exe.empty()) i.set(std::string("Game.")+gi->key,"Exe",pathToUtf8(p.exe)); }
    i.save(appDataDir()/"manager.ini");
}
// ------------------------------------------------------------------ status computation (plain language)
static std::string RuntimeStatus(GameId g){
    wchar_t p[MAX_PATH]; UINT n=GetSystemWow64DirectoryW(p,MAX_PATH); if(!n||n>=MAX_PATH) n=GetSystemDirectoryW(p,MAX_PATH); if(!n||n>=MAX_PATH) return "Could not check.";
    std::error_code ec; fs::path d=p; bool dx=fs::exists(d/L"d3dx9_43.dll",ec);   // all three game programs import d3dx9_43.dll (verified in their import tables)
    std::string t=dx?"DirectX 9 runtime (d3dx9_43.dll): found.":"DirectX 9 runtime (d3dx9_43.dll): NOT found - the game needs it and Poneglyph does not install it.";
    if(g==GameId::LR){ bool a=fs::exists(d/L"msvcr100.dll",ec), b=fs::exists(d/L"msvcp100.dll",ec); t+=(a&&b)?" Visual C++ 2010 runtime (msvcr100/msvcp100): found.":" Visual C++ 2010 32-bit runtime (msvcr100/msvcp100): NOT found - this game needs it."; }
    else t+=" This game's program file does not list a Visual C++ runtime.";
    return t;
}
struct HomeStep { std::string title, pill, desc; int kind=2; };   // kind: 0 done, 1 to do, 2 waiting, 3 needs you
struct HomeModel { std::string kicker, title, desc, label; HomeStep steps[3]; std::vector<std::pair<std::string,std::string>> chips; };
static HomeModel g_home;
static void ComputeHomeModel(){
    HomeModel m; auto gi=curGame(); m.kicker="Your next step"; std::string exeName=gi->exeName;
    auto setStep=[&](int i,const char* t,int k,const std::string& d){ m.steps[i].title=t; m.steps[i].kind=k; m.steps[i].pill=k==0?"Done":(k==1?"To do":(k==2?"Waiting":"Needs you")); m.steps[i].desc=d; };
    if(!haveExe()){
        g_nextStep=B_CHOOSE_EXE; m.label="Let's begin"; m.title="Find My Game"; m.desc="Let's get "+std::string(gi->displayName)+" ready in three small steps. Nothing changes until you press a button and say Yes.";
        setStep(0,"Find your game",1,"Press Find My Game, then double-click the file called "+exeName+" inside the game's folder ("+gi->commonRelPath+"). Not sure where it is? Press Search a Folder for My Game.");
        setStep(1,"Install Poneglyph",2,"Your old files are saved first, and you can undo it any time."); setStep(2,"Play the game",2,"Start it here, or from Steam as usual."); g_home=m; return; }
    auto pp=curPaths(); auto chk=verifyGameExe(g_prof[g_cur].exe,g_prof[g_cur].id);
    if(!chk.ok){ g_nextStep=B_CHOOSE_EXE; m.label="Needs attention"; m.title="Find My Game"; m.desc="The file that was chosen cannot be used. Poneglyph only works with the real game file, so it can never harm anything else.";
        setStep(0,"Find your game",3,chk.message+" Press Find My Game and choose "+exeName+"."); setStep(1,"Install Poneglyph",2,"Waiting for step 1."); setStep(2,"Play the game",2,"Waiting for step 1."); g_home=m; return; }
    std::string migNote; { auto mr=migrateLegacyLayout(pp,g_oplog); if(!mr.message.empty()) migNote=mr.message; }
    ProxyKind k=classifyD3D9(pp.gameDir/"d3d9.dll"); IniFile cfg; cfg.load(pp.config); bool enabled=cfg.getBool("General","Enabled",true);
    ScanOptions so; so.game=g_prof[g_cur].id; auto all=scanAddons(pp.addons,cfg,so); int ready=0,dis=0,bad=0; for(auto& a:all){ if(a.status==AddonStatus::Ready) ready++; else if(a.status==AddonStatus::Disabled) dis++; else bad++; }
    auto recs=readLoadStatus(pp.status); IniFile st; bool started=st.load(pp.status)&&st.has("Engine","Written"); bool failed=false; for(auto& r:recs) if(r.result=="Failed") failed=true;
    bool foreign=(k==ProxyKind::Dxvk||k==ProxyKind::Other); bool outdated=false;
    if(k==ProxyKind::Poneglyph){ std::string hi,hb; if(Sha256::ofFile(pp.gameDir/"d3d9.dll",hi)&&Sha256::ofFile(exeDir()/"Engine"/"d3d9.dll",hb)&&hi!=hb) outdated=true; }
    setStep(0,"Find your game",0,"Found and checked: "+pathToUtf8(g_prof[g_cur].exe));
    if(k==ProxyKind::None){ g_nextStep=B_INSTALL_ENGINE; m.label="Next: Install Poneglyph"; m.title="Install Poneglyph"; m.desc="It saves a safe copy of anything it replaces, and you can undo it any time.";
        setStep(1,"Install Poneglyph",1,"Press Install Poneglyph. Your old files are saved first."); setStep(2,"Play the game",2,"Press Play the Game, or start it from Steam as usual."); }
    else if(foreign){ g_nextStep=B_INSTALL_ENGINE; m.label="One thing needs your attention"; m.title="Install Poneglyph"; m.desc="Another helper file ("+std::string(proxyKindText(k))+") is already installed for this game. Only one can work at a time.";
        setStep(1,"Install Poneglyph",3,"Poneglyph will NOT replace it unless you press Install Poneglyph and say Yes. Your file is saved first and can be brought back."); setStep(2,"Play the game",2,"Waiting for step 2."); }
    else if(outdated){ g_nextStep=B_INSTALL_ENGINE; m.label="A Poneglyph update is ready"; m.title="Update Poneglyph"; m.desc="A newer Poneglyph engine came with this download. Your settings and mods stay as they are.";
        setStep(1,"Install Poneglyph",3,"Press Install Poneglyph to update it. It takes a second."); setStep(2,"Play the game",2,"Waiting for step 2."); }
    else { g_nextStep=B_LAUNCH; m.label=enabled?((failed||bad)?"One thing needs your attention":"Everything looks good"):"Poneglyph is switched off"; m.title="Play the Game"; m.desc=enabled?((failed||bad)?"Poneglyph is installed. Open the Add-ons page to see what needs attention.":"Poneglyph is installed and ready."):"Poneglyph is installed but switched off in Settings.";
        if(g_running){ m.kicker="Now playing"; m.label="Game is running"; m.title="Running now: "+g_runName; m.desc="Started "+g_runSince+". Graphics engine: "+g_runInfo+". Poneglyph is resting and does nothing while you play."; }
        setStep(1,"Install Poneglyph",0,std::string("Installed")+(enabled?".":", but switched OFF in Settings.")); setStep(2,"Play the game",1,"Press Play the Game, or start it from Steam as usual."); }
    g_ctl=DetectControllers(); std::string cl; for(auto& c:g_ctl) cl+=(cl.empty()?"":", ")+c.name;
    m.chips.push_back({"4 GB memory setting",chk.pe.laa?"On - the game may use up to 4 GB":"Off - turn it on in Memory (4 GB)"});
    m.chips.push_back({"Mods (add-ons)",std::to_string(ready)+" ready, "+std::to_string(dis)+" off, "+std::to_string(bad)+" with a problem"});
    m.chips.push_back({"Controllers",g_ctl.empty()?"None found - plug yours in BEFORE you start the game":cl});
    m.chips.push_back({"Last game start",started?(st.get("Engine","Written")+(recs.empty()?" - ran fine, no mods to load":"")):"None yet"});
    { std::string cm=toLower(cfg.get("Renderer","Mode","system"))=="dxvk"?"dxvk":"system", used=st.get("Engine","Renderer"); std::string txt=cm=="dxvk"?"DXVK (Vulkan)":"Windows Direct3D 9 (default)"; if(started&&!used.empty()&&used!=cm) txt+=" - last start used "+std::string(used=="dxvk"?"DXVK":"Windows")+" instead"; m.chips.push_back({"Graphics engine",txt}); }
    { std::string perr; bool w1=canWriteDirectory(pp.gameDir,perr); std::string pt=w1?"Poneglyph can write to the game folder.":("Poneglyph can NOT write to the game folder: "+perr); if(isProtectedInstallPath(pp.gameDir)) pt+=" The game is inside 'Program Files', which Windows protects, so installing may fail unless the game is moved or Poneglyph is run as administrator."; m.chips.push_back({"Folder permissions",pt}); }
    m.chips.push_back({"Required runtimes",RuntimeStatus(g_prof[g_cur].id)});
    m.chips.push_back({"Safety copies",pathToUtf8(pp.backups)}); m.chips.push_back({"Log files",pathToUtf8(pp.logs)});
    if(!migNote.empty()) m.chips.push_back({"Folders",migNote}); if(g_mon.h) m.chips.push_back({"Game is running","Changes work after you restart the game"});
    g_home=m;
}
static void RefreshHome(){ ComputeHomeModel(); SetStatus(g_home.label+"   |   "+curGame()->displayName); for(HWND b:g_pages[PG_HOME].buttons) InvalidateRect(b,nullptr,TRUE); if(g_pages[PG_HOME].card) InvalidateRect(g_pages[PG_HOME].card,nullptr,TRUE); if(g_pages[PG_HOME].main) InvalidateRect(g_pages[PG_HOME].main,nullptr,TRUE); }
// ------------------------------------------------------------------ list view helpers
static HWND MakeList(HWND parent,int id,std::initializer_list<std::pair<const wchar_t*,int>> cols){
    HWND lv=CreateWindowExW(0,WC_LISTVIEWW,L"",WS_CHILD|WS_TABSTOP|LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS,0,0,10,10,parent,(HMENU)(INT_PTR)id,g_inst,nullptr);
    ListView_SetExtendedListViewStyle(lv,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP); SetWindowTheme(lv,L"",L"");
    int i=0; for(auto& c:cols){ LVCOLUMNW col{}; col.mask=LVCF_TEXT|LVCF_WIDTH; col.pszText=(LPWSTR)c.first; col.cx=c.second; ListView_InsertColumn(lv,i++,&col); } return lv;
}
static void ListSet(HWND lv,int row,int col,const std::string& s){ auto w=W(s); ListView_SetItemText(lv,row,col,(LPWSTR)w.c_str()); }
static int ListAdd(HWND lv,const std::string& s){ auto w=W(s); LVITEMW it{}; it.mask=LVIF_TEXT; it.iItem=ListView_GetItemCount(lv); it.pszText=(LPWSTR)w.c_str(); return ListView_InsertItem(lv,&it); }
// ------------------------------------------------------------------ add-ons page
static HWND LvAddons(){ return g_pages[PG_ADDONS].main; }
static void FillAddonList(){
    HWND lv=LvAddons(); ListView_DeleteAllItems(lv);
    for(auto& a:g_scan){ int r=ListAdd(lv,a.rel); ListSet(lv,r,1,addonStatusText(a.status)); ListSet(lv,r,2,a.order>=0?std::to_string(a.order+1):"-"); ListSet(lv,r,3,a.pe.valid?a.pe.archName():"?");
        ListSet(lv,r,4,formatBytes(a.size)); ListSet(lv,r,5,a.compat); ListSet(lv,r,6,a.reason+(a.duplicateOfHash.empty()?"":" (identical file to "+a.duplicateOfHash+")")); }
}
static void DoScan(){
    if(!haveExe()){ Msg("Choose the game first","Select this game's executable on the Home page first."); return; }
    auto pp=curPaths(); GameId gid=g_prof[g_cur].id; auto result=std::make_shared<std::vector<AddonEntry>>();
    RunAsync("Scanning add-ons...",[=]{ IniFile cfg; cfg.load(pp.config); ScanOptions so; so.game=gid; so.computeHash=true; *result=scanAddons(pp.addons,cfg,so); },
             [=]{ g_scan=*result; FillAddonList(); SetStatus("Scan finished: "+std::to_string(g_scan.size())+" add-on file(s) found in "+pathToUtf8(pp.addons)); SetMain(PG_ADDONS,""); });
}
static int SelRow(HWND lv){ return ListView_GetNextItem(lv,-1,LVNI_SELECTED); }
static void UpdateAddonDetails(){
    int r=SelRow(LvAddons()); if(r<0||r>=(int)g_scan.size()){ PutText(g_pages[PG_ADDONS].second,"Select an add-on in the list to see its details."); return; }
    auto& a=g_scan[(size_t)r]; std::string t="File: "+pathToUtf8(a.path)+"\nStatus: "+addonStatusText(a.status)+"\n"; if(!a.reason.empty()) t+="Why: "+a.reason+"\n";
    t+="SHA-256: "+(a.sha256.empty()?std::string("(not computed)"):a.sha256)+"\nSize: "+formatBytes(a.size)+"   Type: "+a.kind+"   Architecture: "+(a.pe.valid?a.pe.archName():"unknown")+"\nCompatibility: "+a.compat+"\n";
    if(a.meta.present){ t+="Metadata: "+a.meta.name+" "+a.meta.version+" by "+a.meta.author+"\n"; if(!a.meta.description.empty()) t+=a.meta.description+"\n"; } else t+="Metadata: none (compatibility is not assumed).\n";
    PutText(g_pages[PG_ADDONS].second,t);
}
static void SetEnabledSel(bool en){
    int r=SelRow(LvAddons()); if(r<0||r>=(int)g_scan.size()){ Msg("Select an add-on","Click an add-on in the list first."); return; }
    auto res=setAddonEnabled(curPaths(),g_scan[(size_t)r].rel,en,g_oplog); SetStatus(res.message); DoScan();
}
static void InstallZip(){
    if(!haveExe()){ Msg("Choose the game first","Select this game's executable on the Home page first."); return; }
    wchar_t f[MAX_PATH]={0}; OPENFILENAMEW o{}; o.lStructSize=sizeof o; o.hwndOwner=g_hwnd; o.lpstrFile=f; o.nMaxFile=MAX_PATH; o.lpstrFilter=L"ZIP archives (*.zip)\0*.zip\0\0"; o.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST;
    if(!GetOpenFileNameW(&o)) return; auto pp=curPaths(); fs::path z=f; auto res=std::make_shared<OpResult>();
    RunAsync("Installing add-on package...",[=]{ *res=installAddonZip(pp,z,g_oplog); },[=]{ if(!res->ok) Msg("Not installed",res->message,MB_ICONWARNING); else Msg("Installed",res->message+"\n\nIt is on the list now. Add-ons without metadata are shown as 'compatibility unknown'."); DoScan(); });
}
static void RemovePkg(){
    int r=SelRow(LvAddons()); if(r<0||r>=(int)g_scan.size()){ Msg("Select an add-on","Click an add-on from the package you want to remove."); return; }
    std::string rel=g_scan[(size_t)r].rel; auto sl=rel.find('/'); std::string pkg=sl==std::string::npos?"":rel.substr(0,sl);
    auto pkgs=listAddonPackages(curPaths()); if(pkg.empty()||std::find(pkgs.begin(),pkgs.end(),pkg)==pkgs.end()){ Msg("Not managed by Poneglyph","This file was not installed from a ZIP by Poneglyph, so it will not be deleted automatically. You can still use 'Disable', or delete it yourself in the folder."); return; }
    if(!Ask("Remove package","Remove the package '"+pkg+"'?\n\nOnly files Poneglyph installed (and you did not modify) are deleted. Your own files stay.")) return;
    auto res=uninstallAddonPackage(curPaths(),pkg,g_oplog); Msg("Package removal",res.message); DoScan();
}
// ------------------------------------------------------------------ game / engine
static fs::path SteamAutoFind(){
    wchar_t buf[MAX_PATH*2]={0}; DWORD sz=(DWORD)sizeof buf;
    if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Valve\\Steam",L"SteamPath",RRF_RT_REG_SZ,nullptr,buf,&sz)!=ERROR_SUCCESS) return fs::path();
    fs::path root=fs::path(buf).lexically_normal(); std::vector<fs::path> libs; libs.push_back(root);
    { std::ifstream f(root/"steamapps"/"libraryfolders.vdf",std::ios::binary); if(f){ std::string t((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); for(const auto& lp:parseSteamLibraries(t)) libs.push_back(lp); } }
    std::string app=steamAppIdFor(curGame()->key); if(app.empty()) return fs::path();
    fs::path dir=findSteamGame(libs,app); if(dir.empty()) return fs::path();
    return findGameExe(dir,g_prof[g_cur].id);
}
static void ChooseExe(){
    if(!haveExe()){ fs::path found=SteamAutoFind(); if(!found.empty()){ auto chk0=verifyGameExe(found,g_prof[g_cur].id); if(chk0.ok){ g_prof[g_cur].exe=found; SaveManagerSettings(); g_mlog.log(LogLevel::Info,"profile %s exe found through Steam: %s",curGame()->key,U(found).c_str()); SetStatus("Found your game through Steam."); RefreshHome(); return; } } }
    auto gi=curGame(); wchar_t f[MAX_PATH]={0}; OPENFILENAMEW o{}; o.lStructSize=sizeof o; o.hwndOwner=g_hwnd; o.lpstrFile=f; o.nMaxFile=MAX_PATH; std::wstring flt;
    flt=std::wstring(W(gi->exeName)+L'\0'+W(gi->exeName)+L'\0'+L"All executables"+L'\0'+L"*.exe"+L'\0'); o.lpstrFilter=flt.c_str(); o.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST; o.lpstrTitle=L"Choose the game executable";
    if(!GetOpenFileNameW(&o)) return; auto chk=verifyGameExe(f,g_prof[g_cur].id);
    if(!chk.ok){ Msg("This file cannot be used","What was detected: "+chk.message+"\n\nWhy it matters: applying one game's profile to a different file could damage it.\n\nWhat to do: choose "+std::string(gi->exeName)+" from this game's install folder.",MB_ICONWARNING); return; }
    g_prof[g_cur].exe=f; SaveManagerSettings(); g_mlog.log(LogLevel::Info,"profile %s exe set to %s",gi->key,U(f).c_str()); RefreshHome();
}
static void SearchFolder(){
    BROWSEINFOW bi{}; bi.hwndOwner=g_hwnd; bi.lpszTitle=L"Choose the folder where the game is installed (the search looks inside it)"; bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl=SHBrowseForFolderW(&bi); if(!pidl) return; wchar_t p[MAX_PATH]; BOOL ok=SHGetPathFromIDListW(pidl,p); CoTaskMemFree(pidl); if(!ok) return;
    auto res=std::make_shared<fs::path>(); GameId gid=g_prof[g_cur].id; fs::path root=p;
    RunAsync("Searching for the game executable...",[=]{ *res=findGameExe(root,gid); },[=]{
        if(res->empty()){ Msg("Not found","No "+std::string(curGame()->exeName)+" was found inside that folder (searched 5 levels deep). Choose the folder that contains the game, or use 'Find My Game'.",MB_ICONWARNING); SetStatus("Search finished: not found"); return; }
        auto chk=verifyGameExe(*res,gid); if(!chk.ok){ Msg("Found, but not usable",chk.message,MB_ICONWARNING); return; } g_prof[g_cur].exe=*res; SaveManagerSettings(); RefreshHome(); });
}
static void LaaEnable(bool ask);
static void InstallEngine(){
    if(!haveExe()){ Msg("Please do Step 1 first","Press 'Find My Game' first, so Poneglyph knows which game to set up."); return; }
    auto chk=verifyGameExe(g_prof[g_cur].exe,g_prof[g_cur].id); if(!chk.ok){ Msg("This game file cannot be used",chk.message,MB_ICONWARNING); return; }
    if(g_mon.h){ Msg("The game is running","Please close the game first, then press this button again."); return; }
    fs::path eng=exeDir()/"Engine"/"d3d9.dll"; std::error_code ec; if(!fs::exists(eng,ec)){ Msg("A Poneglyph file is missing","Poneglyph's own file  Engine\\d3d9.dll  is not next to Poneglyph.exe.\n\nPlease unzip the WHOLE Poneglyph download again (all files together, in one folder) and try again.\n\nLooked here: "+pathToUtf8(eng),MB_ICONERROR); return; }
    auto pp=curPaths(); InstallOptions io; ProxyKind k=classifyD3D9(pp.gameDir/"d3d9.dll");
    if(k==ProxyKind::Dxvk||k==ProxyKind::Other){
        if(!Ask("Another helper file is already installed",std::string("This game already has a file named d3d9.dll made by: ")+proxyKindText(k)+".\n\nWHY THIS MATTERS\nOnly one such file can work at a time.\n\nIF YOU PRESS YES\nYour current file is copied to a safe backup folder first (and checked to be an exact copy). Then Poneglyph is installed.\n\nHOW TO UNDO\nPress 'Uninstall Poneglyph (undo)' and your old file comes back.\n\nInstall Poneglyph anyway?")) return;
        io.replaceForeignProxy=true; }
    auto res=installEngine(pp,g_prof[g_cur].id,eng,io,g_oplog);
    if(!res.ok){ Msg("Poneglyph was NOT installed",res.message+"\n\nIf anything had been changed, it was put back the way it was.",MB_ICONWARNING); RefreshHome(); return; }
    std::string what; for(auto& c:res.changed) what+="  - "+c+"\n";
    Msg("Poneglyph is installed!","All done. Poneglyph is now set up for "+std::string(curGame()->displayName)+".\n\nWHAT WAS CHANGED\n"+what+"\nNOTHING ELSE on your computer was touched.\n\nTO UNDO ANYTHING\nPress 'Uninstall Poneglyph (undo)' on the Home page.");
    RefreshHome();
    auto pe=inspectPe(g_prof[g_cur].exe,{false,false,false});
    if(pe.valid&&pe.isX86()&&!pe.laa){
        if(Ask("One more optional step: the 4 GB setting","Would you like to turn on the \"4 GB setting\" for this game now?\n\nWHAT IT IS\nThis game is an older 32-bit program. By default Windows lets it use only 2 GB of memory. The 4 GB setting is a single switch inside the game's .exe file that lets it use up to 4 GB.\n\nWHY YOU MAY WANT IT\nMods, bigger textures and long play sessions can make the game run out of memory and crash. More room helps prevent that.\n\nWHAT IT DOES NOT DO\nIt does not make the game faster, and it never goes above 4 GB.\n\nIS IT SAFE?\nBefore changing anything, Poneglyph saves an exact copy of the game's .exe and checks the copy. It changes only that one switch. You can undo it any time: Memory (4 GB) page, then 'Restore Original'. (A few copy-protected editions may refuse a changed .exe. If the game will not start, use Restore Original.)\n\nYES = turn it on now      NO = skip it (you can do it later)")) LaaEnable(false);
    }
}
static void RemoveEngine(){
    if(!haveExe()) return; if(g_mon.h){ Msg("Game is running","Close the game first."); return; }
    if(!Ask("Remove Poneglyph engine","Remove Poneglyph's d3d9.dll from this game's folder?\n\nIf a previous d3d9.dll was backed up, it is restored. Your add-ons, settings and saves are not deleted.")) return;
    auto res=uninstallEngine(curPaths(),g_oplog); Msg(res.ok?"Done":"Not removed",res.message+(res.changed.empty()?"":"\n\n"+join(res.changed,"\n")),res.ok?MB_ICONINFORMATION:MB_ICONWARNING); RefreshHome();
}
// Switch the screen to a lower refresh rate for the game (temporary: Windows puts it back when this program ends) and restore it when the game closes.
static bool ApplyPlayRefresh(int hz){
    if(hz<=0||g_hzChanged) return false; DEVMODEW dm{}; dm.dmSize=sizeof dm; if(!EnumDisplaySettingsW(nullptr,ENUM_CURRENT_SETTINGS,&dm)) return false;
    if((int)dm.dmDisplayFrequency==hz) return false; int was=(int)dm.dmDisplayFrequency; dm.dmDisplayFrequency=(DWORD)hz; dm.dmFields=DM_DISPLAYFREQUENCY;
    if(ChangeDisplaySettingsExW(nullptr,&dm,nullptr,CDS_TEST,nullptr)!=DISP_CHANGE_SUCCESSFUL){ g_mlog.log(LogLevel::Warn,"screen refresh: %d Hz is not available on this screen, left at %d Hz",hz,was); return false; }
    if(ChangeDisplaySettingsExW(nullptr,&dm,nullptr,CDS_FULLSCREEN,nullptr)!=DISP_CHANGE_SUCCESSFUL){ g_mlog.log(LogLevel::Warn,"screen refresh: Windows refused the change to %d Hz",hz); return false; }
    g_hzChanged=true; g_mlog.log(LogLevel::Info,"screen refresh: %d Hz -> %d Hz while the game runs",was,hz); return true;
}
static void RestorePlayRefresh(){ if(!g_hzChanged) return; ChangeDisplaySettingsExW(nullptr,nullptr,nullptr,0,nullptr); g_hzChanged=false; g_mlog.log(LogLevel::Info,"screen refresh restored"); }
static DWORD LaunchGame(){
    if(!haveExe()){ Msg("Choose the game first","Select this game's executable first."); return 0; } auto chk=verifyGameExe(g_prof[g_cur].exe,g_prof[g_cur].id); if(!chk.ok){ Msg("Cannot launch",chk.message,MB_ICONWARNING); return 0; }
    std::wstring exe=g_prof[g_cur].exe.wstring(), dir=g_prof[g_cur].exe.parent_path().wstring(), cmd=L"\""+exe+L"\"";
    { IniFile c; c.load(curPaths().config); auto o=loadLaunchOptions(c); auto bad=validateLaunchOptions(o); if(!bad.empty()) Msg("Game Options need fixing",join(bad,"\n")+"\n\nThe game will start with its normal settings. Open 'Game Options' to fix this.",MB_ICONWARNING); else { auto args=buildLaunchArgs(g_prof[g_cur].id,o); if(!args.empty()){ cmd+=L" "+W(joinArgs(args)); g_mlog.log(LogLevel::Info,"launch options: %s",joinArgs(args).c_str()); } } }
    int playHz=0; { IniFile pc; pc.load(curPaths().config); playHz=pc.getInt("Display","PlayRefresh",0); } bool hzDone=ApplyPlayRefresh(playHz);
    STARTUPINFOW si{}; si.cb=sizeof si; PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),&cmd[0],nullptr,nullptr,FALSE,0,nullptr,dir.c_str(),&si,&pi)){ if(hzDone) RestorePlayRefresh(); Msg("Could not start the game","Windows error "+std::to_string(GetLastError())+".\n\nSome Steam editions must be started through Steam. Start the game from Steam; Poneglyph still loads because it sits next to the game's executable.",MB_ICONWARNING); return 0; }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess); g_mlog.log(LogLevel::Info,"launched %s pid %lu",U(exe).c_str(),pi.dwProcessId); SetStatus("Game started."); return pi.dwProcessId;
}
// ------------------------------------------------------------------ quiet game watcher (no polling) + tray + "what happened" summary
static void ShowPage(int p); static void ShowOptionsText();
enum { WM_APP_GAMEEXIT=WM_APP+3, WM_APP_TRAY=WM_APP+4 };
struct Watch { HANDLE proc=nullptr, wait=nullptr; std::wstring exeName; fs::path engineLog; bool hidden=false; } g_watch;
static VOID CALLBACK WatchCb(PVOID,BOOLEAN){ if(g_hwnd) PostMessageW(g_hwnd,WM_APP_GAMEEXIT,0,0); }   // Windows wakes us only when the game process ends
static void WatchStop(){ if(g_watch.wait){ UnregisterWaitEx(g_watch.wait,INVALID_HANDLE_VALUE); g_watch.wait=nullptr; } if(g_watch.proc){ CloseHandle(g_watch.proc); g_watch.proc=nullptr; } }
static void TrayRemove(){ NOTIFYICONDATAW n{}; n.cbSize=sizeof n; n.hWnd=g_hwnd; n.uID=1; Shell_NotifyIconW(NIM_DELETE,&n); }
static void TrayShow(){ TrayRemove(); ShowWindow(g_hwnd,SW_SHOW); ShowWindow(g_hwnd,SW_RESTORE); SetForegroundWindow(g_hwnd); g_watch.hidden=false; }
static void TrayHide(){ NOTIFYICONDATAW n{}; n.cbSize=sizeof n; n.hWnd=g_hwnd; n.uID=1; n.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP; n.uCallbackMessage=WM_APP_TRAY;
    n.hIcon=(HICON)GetClassLongPtrW(g_hwnd,GCLP_HICONSM); if(!n.hIcon) n.hIcon=(HICON)GetClassLongPtrW(g_hwnd,GCLP_HICON); if(!n.hIcon) n.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    wcscpy_s(n.szTip,L"Poneglyph - resting quietly while the game runs"); if(!Shell_NotifyIconW(NIM_ADD,&n)) return; ShowWindow(g_hwnd,SW_HIDE); g_watch.hidden=true; }
static FILETIME ShiftFt(FILETIME ft,int secs){ ULARGE_INTEGER u; u.LowPart=ft.dwLowDateTime; u.HighPart=ft.dwHighDateTime; LONGLONG q=(LONGLONG)u.QuadPart+(LONGLONG)secs*10000000LL; u.QuadPart=(ULONGLONG)q; FILETIME r; r.dwLowDateTime=u.LowPart; r.dwHighDateTime=u.HighPart; return r; }
static std::wstring IsoUtc(FILETIME ft,int secs){ FILETIME f=ShiftFt(ft,secs); SYSTEMTIME st{}; FileTimeToSystemTime(&f,&st); wchar_t b[40]; swprintf(b,40,L"%04d-%02d-%02dT%02d:%02d:%02d.000Z",(int)st.wYear,(int)st.wMonth,(int)st.wDay,(int)st.wHour,(int)st.wMinute,(int)st.wSecond); return b; }
static std::string LocalStamp(FILETIME ft,int secs){ FILETIME f=ShiftFt(ft,secs),fl{}; SYSTEMTIME st{}; FileTimeToLocalFileTime(&f,&fl); FileTimeToSystemTime(&fl,&st); char b[40]; snprintf(b,sizeof b,"%04d-%02d-%02d %02d:%02d:%02d",(int)st.wYear,(int)st.wMonth,(int)st.wDay,(int)st.wHour,(int)st.wMinute,(int)st.wSecond); return b; }
static int CountEvents(const wchar_t* channel,const std::wstring& xp){
    EVT_HANDLE q=EvtQuery(nullptr,channel,xp.c_str(),EvtQueryChannelPath|EvtQueryReverseDirection); if(!q) return 0;
    int n=0; EVT_HANDLE ev[16]; DWORD got=0; while(n<200&&EvtNext(q,16,ev,1500,0,&got)){ n+=(int)got; for(DWORD i=0;i<got;i++) EvtClose(ev[i]); }
    EvtClose(q); return n; }
struct EngNotes { bool found=false, goodbye=false, recovery=false; };
static EngNotes ReadEngineNotes(const fs::path& p,const std::string& minStamp){
    EngNotes r; std::ifstream f(p,std::ios::binary); if(!f) return r; f.seekg(0,std::ios::end); long long sz=(long long)f.tellg(); long long from=std::max(0LL,sz-65536); f.seekg(from);
    std::string s((size_t)(sz-from),'\0'); f.read(&s[0],(std::streamsize)s.size()); size_t k=s.rfind("starting in"); if(k==std::string::npos) return r;
    size_t ls=s.rfind('[',k); if(ls==std::string::npos||ls+20>s.size()) return r; if(s.substr(ls+1,19)<minStamp) return r;   // that start belongs to an older session
    std::string t=s.substr(k); r.found=true; r.goodbye=t.find("shutdown")!=std::string::npos; r.recovery=t.find("RECOVERY")!=std::string::npos; return r; }
static int ScreenHz(){ DEVMODEW dm{}; dm.dmSize=sizeof dm; if(EnumDisplaySettingsW(nullptr,ENUM_CURRENT_SETTINGS,&dm)) return (int)dm.dmDisplayFrequency; return 0; }
struct EngInfo { bool found=false, ended=false, dxvk=false, sys=false, rec=false, health=false, addonsOff=false; std::string stamp, display; };
static EngInfo ReadEngineInfo(const fs::path& p,const std::string& minStamp){
    EngInfo r; std::ifstream f(p,std::ios::binary); if(!f) return r; f.seekg(0,std::ios::end); long long sz=(long long)f.tellg(); long long from=std::max(0LL,sz-65536); f.seekg(from);
    std::string s((size_t)(sz-from),'\0'); f.read(&s[0],(std::streamsize)s.size()); size_t k=s.rfind("starting in"); if(k==std::string::npos) return r;
    size_t ls=s.rfind('[',k); if(ls==std::string::npos||ls+20>s.size()) return r; r.stamp=s.substr(ls+1,19); if(!minStamp.empty()&&r.stamp<minStamp) return r;
    std::string t=s.substr(k); r.found=true; r.ended=t.find("shutdown")!=std::string::npos; r.dxvk=t.find("Forwarding to DXVK")!=std::string::npos||t.find("Chained to DXVK")!=std::string::npos;
    r.sys=t.find("Forwarding to the genuine Windows d3d9.dll")!=std::string::npos; r.rec=t.find("RECOVERY")!=std::string::npos; r.health=t.find("DXVK health check passed")!=std::string::npos; r.addonsOff=t.find("Add-on loading is turned off")!=std::string::npos;
    size_t da=t.rfind("Display applied"); if(da!=std::string::npos){ size_t e=t.find('\n',da); r.display=t.substr(da,e==std::string::npos?std::string::npos:e-da); while(!r.display.empty()&&(r.display.back()=='\r'||r.display.back()==' ')) r.display.pop_back(); } return r; }
static void UpdateRunInfo(){ EngInfo e=ReadEngineInfo(curPaths().logs/"poneglyph.log",g_runStamp); g_runInfo=e.found?(e.dxvk?"DXVK (Vulkan)":e.sys?"Windows Direct3D 9":"not reported"):"waiting for the engine to report"; }
static std::string ActiveBlock(){
    EngInfo e=ReadEngineInfo(curPaths().logs/"poneglyph.log",""); std::string r="WHAT IS ACTIVE\n"; r+=std::string("  Live FPS overlay: ")+(g_fpsOverlay?"ON - a frame-rate number shows in the top-left of the game (DXVK's own display when DXVK is the graphics engine).":"OFF")+"\n";
    r+=std::string("  Display: window mode ")+(g_dispModeIdx==0?"game default":g_dispModeIdx==1?"borderless window":"borderless fullscreen")+", monitor "+(g_monitorIdx?std::to_string(g_monitorIdx):std::string("game default"))+", refresh rate "+(g_refreshIdx?(std::to_string(kRefresh[g_refreshIdx])+" Hz"):std::string("game default"))+", triple buffering "+(g_triple?"on":"off")+".\n";
    r+=std::string("  Graphics tweaks: texture sharpness ")+(g_mipIdx==0?"game default":g_mipIdx==1?"sharper":g_mipIdx==2?"sharpest":"softer")+", anisotropic filtering "+(g_anisoIdx?std::to_string(kAniso[g_anisoIdx])+"x":std::string("game default"))+", VSync "+(g_vsyncIdx==0?"game default":g_vsyncIdx==1?"off":"on")+", frame limit "+(g_capIdx?std::to_string(kCap[g_capIdx])+" FPS":std::string("off"))+" (with DXVK these are applied by DXVK itself; with the Windows engine Poneglyph applies them).\n";
    if(g_running) r+="  Right now: "+g_runName+" is running (started "+g_runSince+"). Poneglyph is resting.\n";
    if(!e.found){ r+="  The Poneglyph engine has not started this game yet, so there is nothing to report. Press Play the Game once.\n\n"; return r; }
    r+="  Last game start: "+e.stamp+((e.ended&&!g_running)?" (that session has ended)":"")+"\n";
    r+=std::string("  Graphics engine used: ")+(e.dxvk?"DXVK (Vulkan)":e.sys?"Windows Direct3D 9":"not reported")+"\n";
    if(e.dxvk) r+=e.health?"  DXVK check: the game stayed up for 20 seconds, so DXVK stays on.\n":"  DXVK check: not finished yet (the game has not run 20 seconds with DXVK).\n";
    if(e.rec) r+="  DXVK was switched off automatically at this start because the previous DXVK start failed.\n";
    if(!e.display.empty()) r+="  What the engine really handed to the game: "+e.display+"\n";
    { int hz=ScreenHz(); if(hz>=100&&g_capIdx==0) r+="  Heads up: your screen runs at "+std::to_string(hz)+" Hz and no frame limit is set. These games were made for 60 FPS and can hitch when they run faster. Set Frame limit to 60 FPS.\n"; }
    if(e.addonsOff) r+="  Add-ons: loading is turned off.\n";
    return r+"\n"; }
static void WriteDxvkConf();
static void SaveDisplayTweaks(){
    auto pp=curPaths(); IniFile c; c.load(pp.config); static const char* kMode[3]={"default","window","fullscreen"}; c.set("Display","Mode",kMode[g_dispModeIdx]); c.setInt("Display","Monitor",g_monitorIdx); c.setInt("Display","RefreshRate",kRefresh[g_refreshIdx]); c.setBool("Display","TripleBuffer",g_triple); c.setInt("Display","PlayRefresh",g_playHz);
    if(!c.save(pp.config)) Msg("Could not save","The settings file could not be written."); WriteDxvkConf(); }
static void WriteDxvkConf(){
    auto pp=curPaths(); std::error_code ec; fs::path conf=pp.renderers/"dxvk"/"dxvk.conf"; std::string keep; { std::ifstream f(conf,std::ios::binary); if(f) keep.assign((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); }
    const std::string kBeg="# >>> Poneglyph managed settings (set in Game Options; do not edit between these two lines)", kEnd="# <<< Poneglyph managed settings";
    size_t b=keep.find(kBeg); if(b!=std::string::npos){ size_t e=keep.find(kEnd,b); if(e!=std::string::npos){ e=keep.find('\n',e); keep.erase(b,(e==std::string::npos?keep.size():e+1)-b); } }
    if(keep.rfind("# Written by Poneglyph",0)==0) keep.clear();      // older Poneglyph-only file format
    bool any=g_fpsOverlay||g_triple||g_anisoIdx>0||g_mipIdx>0||g_vsyncIdx>0||g_capIdx>0;
    std::string blk;
    if(any){ blk=kBeg+"\n";
        if(g_fpsOverlay) blk+="dxvk.hud = fps\n";
        if(g_anisoIdx>0) blk+="d3d9.samplerAnisotropy = "+std::to_string(kAniso[g_anisoIdx])+"\n";
        if(g_mipIdx>0){ static const char* kLod[4]={"0","-0.5","-1.0","0.5"}; blk+=std::string("d3d9.samplerLodBias = ")+kLod[g_mipIdx]+"\n"; }
        if(g_vsyncIdx==1) blk+="d3d9.presentInterval = 0\n"; else if(g_vsyncIdx==2) blk+="d3d9.presentInterval = 1\n";
        if(g_capIdx>0) blk+="d3d9.maxFrameRate = "+std::to_string(kCap[g_capIdx])+"\n";
        if(g_triple) blk+="d3d9.numBackBuffers = 3\n";
        blk+=kEnd+"\n"; }
    if(!keep.empty()&&keep.back()!='\n') keep+="\n";
    std::string out=keep+blk; if(out.empty()){ fs::remove(conf,ec); return; }
    if(!writeFileAtomic(conf,out)) Msg("DXVK settings file","The DXVK settings file could not be written."); }
// ---------------------------------------------------------------- Developers Lounge: talks to PoneglyphBrain.dll, which is loaded only while the page is open
typedef int (*PFN_BrainTrain)(const char*,const char*,int,int,int,int,int,double*);
enum { WM_APP_BRAIN=WM_APP+5 };
static bool BrainLoad(){ return true; }     // the Brain is part of this program: nothing to find, nothing to load
static void BrainUnload(){}
static std::string BrainKnowledgeText();    // defined after the help text
static void AuthInput(); static void LoungeGithub(const std::string& q); static void LoadGhState(); static void CheckForUpdate();
static int g_authStep=0; static std::string g_ghLogin;
static std::string LoungeIntroL(){ return "PONEGLYPH\n\nI explain how this app works from its own documents and I guard its rules. Ask me how something works.\n\nI keep nothing unless Learning is On. Nothing is sent anywhere unless you turn Internet On and ask for it.\n\n"; }
static std::string LoungeIntroR(){ return "SOGEKING\n\nI check files for real, read-only. Examples:\n  sha256 of \"C:\\Games\\Game\\game.exe\"\n  is \"C:\\Games\\Game\\game.exe\" 4gb large address aware?\n  ini value Renderer.Mode in \"C:\\Games\\Game\\.Poneglyph\\poneglyph.ini\"\nYou can also attach any file with Attach file, or drop it on this page.\n\n"; }
static void ScrollToEnd(HWND h){ if(h){ SendMessageW(h,WM_VSCROLL,SB_BOTTOM,0); } }
static void RenderLounge(){
    HWND L=g_pages[PG_LOUNGE].main; if(L){ PutText(L,LoungeIntroL()+g_chatL,false,true); ScrollToEnd(L); }
    if(g_loungeRight){ PutText(g_loungeRight,LoungeIntroR()+g_chatR,false,true); ScrollToEnd(g_loungeRight); }
}
static void LoungeAdd(int side,const std::string& t){ if(side==0||side==2) g_chatL+=t; if(side==1||side==2) g_chatR+=t; RenderLounge(); }   // 0 Poneglyph pane, 1 Sogeking pane, 2 both
static void LoungeAppend(const std::string& t){ LoungeAdd(2,t); }
// A visible "working" indicator in the status bar: a timer runs only while something is busy.
static void StartBusy(const std::string& what){ g_busyText=what; g_busyTick=0; SetTimer(g_hwnd,78,180,nullptr); SetStatus(what+" ...",true); }
static void StopBusy(const std::string& done){ KillTimer(g_hwnd,78); g_busyText.clear(); SetStatus(done); }
static void BusyTick(){ if(g_busyText.empty()) return; static const char sp[4]={'|','/','-','\\'}; g_busyTick++; SetStatus(g_busyText+"   "+std::string(1,sp[g_busyTick&3]),true); }
static void RefreshLoungeButtons(){
    static const wchar_t* who[3]={L"Poneglyph",L"Sogeking",L"Both side by side"};
    if(HWND b=GetDlgItem(g_hwnd,O_LOUNGE_WHO)){ SetWindowTextW(b,(std::wstring(L"Talk to: ")+who[std::clamp(g_loungeWho,0,2)]).c_str()); InvalidateRect(b,nullptr,TRUE); }
    if(HWND b=GetDlgItem(g_hwnd,O_LOUNGE_LEARN)){ SetWindowTextW(b,(std::wstring(L"Learning from my chats: ")+(g_loungeLearn?L"On":L"Off")).c_str()); InvalidateRect(b,nullptr,TRUE); }
    if(HWND b=GetDlgItem(g_hwnd,B_LOUNGE_SIGNIN)){ SetWindowTextW(b,g_ghLogin.empty()?L"Sign in with GitHub":(L"Sign out ("+W(g_ghLogin)+L")").c_str()); InvalidateRect(b,nullptr,TRUE); }
    if(HWND b=GetDlgItem(g_hwnd,O_LOUNGE_NET)){ SetWindowTextW(b,(std::wstring(L"Internet: ")+(g_internetOn?L"On":L"Off")).c_str()); InvalidateRect(b,nullptr,TRUE); }
}
static std::string KnowledgeDir(){
    fs::path d=appDataDir()/"Brain"/"knowledge"; std::error_code ec; fs::create_directories(d,ec); std::string text=BrainKnowledgeText();
    { std::ifstream f(exeDir()/"Read_Me.txt",std::ios::binary); if(f){ std::string t((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); if(t.size()<400000) text+="\n\n"+t; } }
    std::string old; { std::ifstream f(d/"app_help.txt",std::ios::binary); if(f) old.assign((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); }
    if(old!=text) writeFileAtomic(d/"app_help.txt",text); return pathToUtf8(d);
}
static void LoungeSend(){
    if(!g_loungeEdit) return; if(g_authStep!=0){ AuthInput(); return; }
    wchar_t wb[1024]={0}; GetWindowTextW(g_loungeEdit,wb,1023); std::string q=U(std::wstring(wb));
    while(!q.empty()&&(q.back()==' '||q.back()=='\r'||q.back()=='\n')) q.pop_back(); size_t a=q.find_first_not_of(' '); if(a==std::string::npos) return; q=q.substr(a);
    SetWindowTextW(g_loungeEdit,L""); int who=std::clamp(g_loungeWho,0,2); int side=(who==0)?0:(who==1)?1:2;
    { std::string lq=pg::toLower(q); if(lq=="github"||lq.rfind("github ",0)==0){ LoungeAdd(2,"You: "+q+"\n"); LoungeGithub(q); return; } }
    LoungeAdd(side,"You: "+q+"\n");
    std::string kd=KnowledgeDir(); std::vector<char> out(4096);
    for(int pers=0;pers<2;pers++){ if(who==0&&pers==1) continue; if(who==1&&pers==0) continue;
        int n=pgbrain_ask_persona(q.c_str(),pers,kd.c_str(),out.data(),(int)out.size()); LoungeAdd(pers,(n>0?std::string(out.data(),(size_t)n):std::string("..."))+"\n\n"); }
    if(g_loungeLearn){ int tn=pgbrain_ask(q.c_str(),out.data(),(int)out.size()); if(tn>0){ std::string tool(out.data(),(size_t)tn), dir=pathToUtf8(appDataDir()/"Brain"); pgbrain_submit(q.c_str(),tool.c_str(),tool.c_str(),1,1,dir.c_str()); } }   // only verified tool answers are kept
}
static void LoungeAttach(const fs::path& p){
    std::string nm=pathToUtf8(p.filename()), pu=pathToUtf8(p); StartBusy("Checking "+nm); LoungeAdd(2,"You attached: "+nm+"\n"); std::vector<char> out(8192);
    int n=pgbrain_classify(pu.c_str(),out.data(),(int)out.size()); LoungeAdd(0,(n>0?std::string(out.data(),(size_t)n):std::string("I cannot read that file."))+"\n");
    n=pgbrain_inspect(pu.c_str(),out.data(),(int)out.size()); LoungeAdd(1,(n>0?std::string(out.data(),(size_t)n):std::string("I cannot read that file."))+"\n");
    StopBusy("Attachment checked. Nothing was opened, run or installed.");
}
static void LoungeChooseAttachment(){
    wchar_t f[MAX_PATH*2]={0}; OPENFILENAMEW o{}; o.lStructSize=sizeof o; o.hwndOwner=g_hwnd; o.lpstrFile=f; o.nMaxFile=(DWORD)(sizeof f/sizeof f[0]); o.lpstrFilter=L"All files (*.*)\0*.*\0"; o.lpstrTitle=L"Attach a file to the chat"; o.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_HIDEREADONLY;
    if(GetOpenFileNameW(&o)) LoungeAttach(fs::path(f));
}
static void LoungeTrain(){
    if(g_brainBusy){ Msg("Training is already running","Please wait until it finishes."); return; }
    if(g_running||g_mon.on){ Msg("A game is running","Brain training never runs while a game is open. Close the game first."); return; }
    g_brainBusy=true; LoungeAppend("Training started in the background at low priority. You can keep using Poneglyph.\n\n"); StartBusy("Training the Brain (low priority)");
    std::string brainDir=pathToUtf8(appDataDir()/"Brain"), corpus=pathToUtf8(exeDir()); PFN_BrainTrain fn=&pgbrain_train; HWND hw=g_hwnd;
    std::thread([fn,brainDir,corpus,hw](){ SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL); double loss=0; int code=fn(brainDir.c_str(),corpus.c_str(),300,0,0,0,1,&loss);
        PostMessageW(hw,WM_APP_BRAIN,(WPARAM)(code+10),(LPARAM)(loss*1000.0)); }).detach();
}
// ---------------------------------------------------------------- Internet: GitHub sign-in, GitHub commands and the update check.
// Only when you press something, only with Internet On, never while a game is running. Tokens and the phrase never appear in the chat or in learning.
enum { WM_APP_NET=WM_APP+6 };
static const char* kOwnerLogin="VenomXGaming123X"; static const int kUpdateNumber=17;
enum { AS_NONE=0, AS_TOKEN, AS_WAIT, AS_PH_ENTER, AS_PH_CONFIRM, AS_PH_CHECK };
static std::vector<std::string> g_ph1,g_ph2; static std::string g_pendingToken,g_pendingLogin; static bool g_ghOwner=false;
struct NetJob { std::string kind,host,path,method,headers,body,tag; int status=0; std::string out; bool ok=false; };
static fs::path GhDir(){ return appDataDir()/"Brain"; }
static bool DpapiSave(const fs::path& f,const std::string& plain){ DATA_BLOB in; in.cbData=(DWORD)plain.size(); in.pbData=(BYTE*)plain.data(); DATA_BLOB out; out.cbData=0; out.pbData=nullptr;
    if(!CryptProtectData(&in,L"Poneglyph",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out)) return false; std::string blob((const char*)out.pbData,out.cbData); LocalFree(out.pbData); return writeFileAtomic(f,blob); }
static bool DpapiLoad(const fs::path& f,std::string& plain){ std::ifstream r(f,std::ios::binary); if(!r) return false; std::string blob((std::istreambuf_iterator<char>(r)),std::istreambuf_iterator<char>());
    DATA_BLOB in; in.cbData=(DWORD)blob.size(); in.pbData=(BYTE*)blob.data(); DATA_BLOB out; out.cbData=0; out.pbData=nullptr; if(!CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out)) return false;
    plain.assign((const char*)out.pbData,out.cbData); SecureZeroMemory(out.pbData,out.cbData); LocalFree(out.pbData); return true; }
static std::string RandomSalt(){ std::string s(16,'\0'); HCRYPTPROV pv=0; if(!CryptAcquireContextW(&pv,nullptr,nullptr,PROV_RSA_FULL,CRYPT_VERIFYCONTEXT|CRYPT_SILENT)) return std::string(); BOOL ok=CryptGenRandom(pv,16,(BYTE*)&s[0]); CryptReleaseContext(pv,0); return ok?s:std::string(); }
static std::string GhToken(){ std::string t; DpapiLoad(GhDir()/"github.tok",t); return t; }
static bool HttpsDo(NetJob& j){
    HINTERNET s=WinHttpOpen(L"Poneglyph",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0); if(!s) return false;
    HINTERNET c=WinHttpConnect(s,W(j.host).c_str(),INTERNET_DEFAULT_HTTPS_PORT,0); if(!c){ WinHttpCloseHandle(s); return false; }
    HINTERNET r=WinHttpOpenRequest(c,W(j.method).c_str(),W(j.path).c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE); bool ok=false;
    if(r){ std::wstring hd=W(j.headers); WinHttpSetTimeouts(r,10000,10000,20000,20000);
        if(WinHttpSendRequest(r,hd.c_str(),(DWORD)-1L,j.body.empty()?WINHTTP_NO_REQUEST_DATA:(LPVOID)j.body.data(),(DWORD)j.body.size(),(DWORD)j.body.size(),0)&&WinHttpReceiveResponse(r,nullptr)){
            DWORD st=0,sz=sizeof st; WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&st,&sz,WINHTTP_NO_HEADER_INDEX); j.status=(int)st;
            for(;;){ DWORD av=0; if(!WinHttpQueryDataAvailable(r,&av)||av==0) break; std::string buf(av,'\0'); DWORD got=0; if(!WinHttpReadData(r,&buf[0],av,&got)||got==0) break; j.out.append(buf.data(),got); if(j.out.size()>2u*1024u*1024u) break; }
            ok=true; } }
    if(r) WinHttpCloseHandle(r); WinHttpCloseHandle(c); WinHttpCloseHandle(s); return ok;
}
static bool NetAllowed(){ if(!g_internetOn){ Msg("Internet is Off","Turn the Internet drop-down On in the Developers Lounge first."); return false; } if(g_running||g_mon.on){ Msg("A game is running","Poneglyph never uses the Internet while a game is running."); return false; } return true; }
static void NetRun(NetJob* j,const std::string& busyText){ StartBusy(busyText); HWND hw=g_hwnd; std::thread([j,hw](){ j->ok=HttpsDo(*j); PostMessageW(hw,WM_APP_NET,0,(LPARAM)j); }).detach(); }
static std::string GhHeaders(const std::string& token,bool json,bool raw){ std::string h="User-Agent: Poneglyph\r\nX-GitHub-Api-Version: 2022-11-28\r\nAccept: "+std::string(raw?"application/vnd.github.raw+json":"application/vnd.github+json")+"\r\n"; if(!token.empty()) h+="Authorization: Bearer "+token+"\r\n"; if(json) h+="Content-Type: application/json\r\n"; return h; }
static void AuthReset(){ g_authStep=AS_NONE; g_ph1.clear(); g_ph2.clear(); if(!g_pendingToken.empty()) SecureZeroMemory(&g_pendingToken[0],g_pendingToken.size()); g_pendingToken.clear(); g_pendingLogin.clear(); if(g_loungeEdit) SendMessageW(g_loungeEdit,EM_SETPASSWORDCHAR,0,0); RefreshLoungeButtons(); }
static void AuthPrompt(const std::string& t){ LoungeAdd(0,t+"\n"); }
static void FinishSignIn(const std::string& login,bool owner){
    std::error_code ec; fs::create_directories(GhDir(),ec); bool ok=DpapiSave(GhDir()/"github.tok",g_pendingToken); if(ok) writeFileAtomic(GhDir()/"github.login",login);
    if(!ok){ AuthPrompt("I could not store the token safely, so you are not signed in."); AuthReset(); return; }
    g_ghLogin=login; g_ghOwner=owner; AuthReset(); LoungeAdd(2,"Signed in to GitHub as "+login+(owner?" (Owner).":".")+"\n  Reading your GitHub (repositories, issues, files) is allowed now. Anything that changes your account asks you first. Type github help to see what I can do. Use Sign out to remove the token from this PC.\n\n");
}
static void GhSignOut(){ std::error_code ec; fs::remove(GhDir()/"github.tok",ec); fs::remove(GhDir()/"github.login",ec); g_ghLogin.clear(); g_ghOwner=false; RefreshLoungeButtons(); LoungeAdd(2,"Signed out. The token was removed from this PC.\n\n"); }
static void LoadGhState(){
    if(!g_ghLogin.empty()) return; std::ifstream f(GhDir()/"github.login",std::ios::binary); std::string l; std::error_code ec;
    if(f&&std::getline(f,l)&&fs::exists(GhDir()/"github.tok",ec)){ while(!l.empty()&&(l.back()=='\r'||l.back()==' ')) l.pop_back(); g_ghLogin=l; g_ghOwner=pg::toLower(l)==pg::toLower(kOwnerLogin)&&fs::exists(GhDir()/"owner.bind",ec); }
}
static void LoungeSignIn(){
    LoadGhState(); if(!g_ghLogin.empty()){ GhSignOut(); return; } if(!NetAllowed()) return;
    LoungeAdd(0,"GITHUB SIGN-IN\n  Poneglyph never sees your GitHub password. Create a personal access token on GitHub (Settings > Developer settings > Personal access tokens), paste it in the box below and press Enter. What you type is hidden. The token is stored encrypted by Windows on this PC only, and Sign out removes it. Using Poneglyph without signing in always works.\n\n");
    g_authStep=AS_TOKEN; if(g_loungeEdit){ SendMessageW(g_loungeEdit,EM_SETPASSWORDCHAR,L'*',0); SetFocus(g_loungeEdit); } SetStatus("Paste your GitHub token and press Enter");
}
static bool wordShapeOk(const std::string& w){ if(w.size()<3||w.size()>12) return false; for(unsigned char c:w) if(c<'a'||c>'z') return false; return true; }
static void AuthInput(){
    wchar_t wb[256]={0}; GetWindowTextW(g_loungeEdit,wb,255); std::string v=U(std::wstring(wb)); SecureZeroMemory(wb,sizeof wb); SetWindowTextW(g_loungeEdit,L"");
    while(!v.empty()&&(v.back()==' '||v.back()=='\r'||v.back()=='\n')) v.pop_back(); size_t a=v.find_first_not_of(' '); v=(a==std::string::npos)?std::string():v.substr(a);
    if(g_authStep==AS_WAIT){ return; }
    if(g_authStep==AS_TOKEN){
        if(v.size()<20){ AuthPrompt("That does not look like a token, so sign-in was cancelled."); AuthReset(); return; }
        g_pendingToken=v; g_authStep=AS_WAIT; NetJob* j=new NetJob(); j->kind="gh-user"; j->host="api.github.com"; j->path="/user"; j->method="GET"; j->headers=GhHeaders(g_pendingToken,false,false); NetRun(j,"Asking GitHub who you are"); return; }
    v=pg::toLower(v); if(!wordShapeOk(v)){ AuthPrompt("Each word must be 3 to 12 letters (a-z). Type this word again."); return; }
    std::vector<std::string>& cur=(g_authStep==AS_PH_CONFIRM)?g_ph2:g_ph1; cur.push_back(v); if(!v.empty()) SecureZeroMemory(&v[0],v.size());
    if(cur.size()<12){ AuthPrompt("Word "+std::to_string(cur.size()+1)+" of 12:"); return; }
    if(g_authStep==AS_PH_ENTER){ g_authStep=AS_PH_CONFIRM; AuthPrompt("Now confirm: enter the same 12 words again.\nWord 1 of 12:"); return; }
    if(g_authStep==AS_PH_CONFIRM){
        if(g_ph1!=g_ph2){ AuthPrompt("The two phrases did not match. Nothing was saved. Press Sign in to start again."); AuthReset(); return; }
        std::string salt=RandomSalt(); std::string rec=pg::makeOwnerBinding(g_ph1,salt,60000); if(rec.empty()){ AuthPrompt("I could not create the owner check safely. Nothing was saved."); AuthReset(); return; }
        std::error_code ec; fs::create_directories(GhDir(),ec); if(!writeFileAtomic(GhDir()/"owner.bind",rec)){ AuthPrompt("I could not save the owner check. Nothing was saved."); AuthReset(); return; }
        std::string login=g_pendingLogin; FinishSignIn(login,true); return; }
    if(g_authStep==AS_PH_CHECK){
        std::string rec; { std::ifstream f(GhDir()/"owner.bind",std::ios::binary); if(f) rec.assign((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); }
        bool ok=pg::checkOwnerBinding(rec,g_ph1); if(!ok){ AuthPrompt("Rejected. Owner sign-in needs both your GitHub account and your 12-word phrase."); AuthReset(); return; }
        std::string login=g_pendingLogin; FinishSignIn(login,true); return; }
}
static void CheckForUpdate(){
    if(!NetAllowed()) return; NetJob* j=new NetJob(); j->kind="update"; j->host="api.github.com"; j->path="/repos/VenomXGaming123X/Poneglyph/contents/Documentation/CHANGELOG.md"; j->method="GET"; j->headers=GhHeaders(GhToken(),false,true); NetRun(j,"Checking GitHub for updates");
}
static bool safeRepo(const std::string& r){ size_t sl=r.find('/'); if(sl==std::string::npos||sl==0||sl+1>=r.size()||r.find('/',sl+1)!=std::string::npos) return false; for(unsigned char c:r) if(!(std::isalnum(c)||c=='/'||c=='.'||c=='_'||c=='-')) return false; return true; }
static bool safePath(const std::string& p){ if(p.empty()||p.find("..")!=std::string::npos) return false; for(unsigned char c:p) if(!(std::isalnum(c)||c=='/'||c=='.'||c=='_'||c=='-')) return false; return true; }
static std::vector<std::string> splitSpaces(const std::string& s){ std::vector<std::string> o; std::string c; for(char ch:s){ if(ch==' '){ if(!c.empty()){ o.push_back(c); c.clear(); } } else c.push_back(ch); } if(!c.empty()) o.push_back(c); return o; }
static std::string trimStr(std::string s){ while(!s.empty()&&(s.back()==' '||s.back()=='\r'||s.back()=='\n')) s.pop_back(); size_t a=s.find_first_not_of(' '); return a==std::string::npos?std::string():s.substr(a); }
static void LoungeGithub(const std::string& q){
    LoadGhState(); if(g_ghLogin.empty()){ LoungeAdd(1,"You are not signed in to GitHub. Press Sign in with GitHub first.\n\n"); return; }
    auto t=splitSpaces(q); std::string cmd=t.size()>1?pg::toLower(t[1]):std::string("help"); std::string tok=GhToken();
    if(cmd=="help"){ LoungeAdd(1,"GitHub commands (signed in as "+g_ghLogin+"):\n  github whoami\n  github repos\n  github issues owner/name\n  github read owner/name path/to/file\n  github create-issue owner/name | title | text   (asks you first)\n\n"); return; }
    if(cmd=="whoami"){ LoungeAdd(1,"Signed in as "+g_ghLogin+(g_ghOwner?" (Owner, phrase verified).":".")+"\n\n"); return; }
    if(!NetAllowed()) return; NetJob* j=new NetJob(); j->host="api.github.com"; j->method="GET"; j->headers=GhHeaders(tok,false,false);
    if(cmd=="repos"){ j->kind="gh-repos"; j->path="/user/repos?per_page=30&sort=updated"; NetRun(j,"Asking GitHub for your repositories"); return; }
    if(cmd=="issues"&&t.size()>2&&safeRepo(t[2])){ j->kind="gh-issues"; j->tag=t[2]; j->path="/repos/"+t[2]+"/issues?state=open&per_page=15"; NetRun(j,"Asking GitHub for issues"); return; }
    if(cmd=="read"&&t.size()>3&&safeRepo(t[2])&&safePath(t[3])){ j->kind="gh-read"; j->tag=t[3]; j->headers=GhHeaders(tok,false,true); j->path="/repos/"+t[2]+"/contents/"+t[3]; NetRun(j,"Reading the file from GitHub"); return; }
    if(cmd=="create-issue"){ std::string rest=trimStr(q.substr(q.find(' ')+1)); rest=trimStr(rest.substr(rest.find(' ')==std::string::npos?rest.size():rest.find(' ')+1)); size_t b1=rest.find('|'); size_t b2=(b1==std::string::npos)?b1:rest.find('|',b1+1);
        std::string repo=trimStr(rest.substr(0,b1==std::string::npos?rest.size():b1)), title=(b1==std::string::npos)?std::string():trimStr(rest.substr(b1+1,(b2==std::string::npos?rest.size():b2)-b1-1)), body=(b2==std::string::npos)?std::string():trimStr(rest.substr(b2+1));
        if(!safeRepo(repo)||title.empty()){ delete j; LoungeAdd(1,"Use: github create-issue owner/name | title | text\n\n"); return; }
        if(MessageBoxW(g_hwnd,W("Create an issue on "+repo+" titled:\n\n"+title+"\n\nThis changes your GitHub account. Allow it?").c_str(),L"Poneglyph asks first",MB_YESNO|MB_ICONQUESTION)!=IDYES){ delete j; LoungeAdd(1,"Cancelled. Nothing was changed on GitHub.\n\n"); return; }
        j->kind="gh-issue"; j->method="POST"; j->headers=GhHeaders(tok,true,false); j->path="/repos/"+repo+"/issues"; j->body="{\"title\":"+pg::jsonQuote(title)+",\"body\":"+pg::jsonQuote(body)+"}"; NetRun(j,"Creating the issue on GitHub"); return; }
    delete j; LoungeAdd(1,"I did not understand that. Type github help.\n\n");
}
static void HandleNet(NetJob* j){
    if(!j) return; std::unique_ptr<NetJob> own(j); StopBusy("Done."); bool reach=j->ok&&j->status>0; pg::Json js; std::string err; bool parsed=reach&&pg::parseJson(j->out,js,&err);
    if(j->kind=="gh-user"){
        if(!reach){ AuthPrompt("I could not reach GitHub."); AuthReset(); return; }
        if(j->status!=200||!parsed||js.str("login").empty()){ AuthPrompt("GitHub rejected that token (error "+std::to_string(j->status)+"). Nothing was saved."); AuthReset(); return; }
        std::string login=js.str("login"); g_pendingLogin=login; bool isOwner=pg::toLower(login)==pg::toLower(kOwnerLogin); std::error_code ec;
        if(!isOwner){ FinishSignIn(login,false); return; }
        if(fs::exists(GhDir()/"owner.bind",ec)){ g_authStep=AS_PH_CHECK; g_ph1.clear(); AuthPrompt("GitHub confirms "+login+". Owner sign-in also needs your 12-word secret phrase. Enter it one word at a time (hidden).\nWord 1 of 12:"); }
        else { g_authStep=AS_PH_ENTER; g_ph1.clear(); g_ph2.clear(); AuthPrompt("GitHub confirms "+login+". ONE-TIME OWNER BINDING: choose 12 words that only you know and enter them in order, one word per Enter (hidden). Then you will enter them again to confirm. The words are never stored, only a salted one-way check value. If you forget them you cannot sign in as Owner again, so keep them somewhere safe.\nWord 1 of 12:"); }
        return; }
    if(j->kind=="update"){
        if(!reach){ Msg("Update check","I could not reach GitHub."); return; } if(j->status==404){ Msg("Update check","I could not read the repository. If it is private, sign in in the Developers Lounge first."); return; } if(j->status!=200){ Msg("Update check","GitHub answered with error "+std::to_string(j->status)+"."); return; }
        int best=0; size_t pos=0; while((pos=j->out.find("## Update ",pos))!=std::string::npos){ pos+=10; int n=std::atoi(j->out.c_str()+pos); if(n>best) best=n; }
        if(best<=0){ Msg("Update check","I could not find an update number in the change log."); return; }
        if(best>kUpdateNumber){ if(MessageBoxW(g_hwnd,W("You have Update "+std::to_string(kUpdateNumber)+". GitHub has Update "+std::to_string(best)+".\n\nOpen the GitHub page where the new build is made?").c_str(),L"Update available",MB_YESNO|MB_ICONINFORMATION)==IDYES) ShellExecuteW(g_hwnd,L"open",L"https://github.com/VenomXGaming123X/Poneglyph/actions",nullptr,nullptr,SW_SHOWNORMAL); }
        else Msg("Update check","You are up to date (Update "+std::to_string(kUpdateNumber)+"). GitHub's newest is Update "+std::to_string(best)+"."); return; }
    if(!reach){ LoungeAdd(1,"I could not reach GitHub.\n\n"); return; }
    if(j->status==401||j->status==403||j->status==404){ LoungeAdd(1,"GitHub said no (error "+std::to_string(j->status)+"). Check the name, or that your token may read it.\n\n"); return; }
    if(j->kind=="gh-repos"&&parsed&&js.type==pg::Json::Arr){ std::string o="Your repositories (newest activity first):\n"; for(const auto& r:js.a){ o+="  "+r.str("full_name"); const pg::Json* pv=r.get("private"); if(pv&&pv->type==pg::Json::Bool&&pv->b) o+="  [private]"; o+="\n"; } LoungeAdd(1,o+"\n"); return; }
    if(j->kind=="gh-issues"&&parsed&&js.type==pg::Json::Arr){ std::string o="Open issues in "+j->tag+":\n"; int n=0; for(const auto& r:js.a){ if(r.get("pull_request")) continue; const pg::Json* num=r.get("number"); o+="  #"+std::to_string(num?(int)num->n:0)+"  "+pg::sanitizeText(r.str("title"))+"\n"; n++; } if(!n) o+="  none\n"; LoungeAdd(1,o+"\n"); return; }
    if(j->kind=="gh-read"){ std::string t=pg::sanitizeText(j->out.substr(0,4000)); LoungeAdd(1,j->tag+":\n"+t+(j->out.size()>4000?"\n  ... (only the first 4000 characters are shown)":"")+"\n\n"); return; }
    if(j->kind=="gh-issue"){ if(j->status==201&&parsed) LoungeAdd(1,"Issue created: "+js.str("html_url")+"\n\n"); else LoungeAdd(1,"GitHub did not create the issue (error "+std::to_string(j->status)+").\n\n"); return; }
    LoungeAdd(1,"GitHub answered, but I could not read the reply.\n\n");
}
static LRESULT CALLBACK LoungeEditProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_GETDLGCODE) return DLGC_WANTALLKEYS|DLGC_WANTCHARS|DLGC_HASSETSEL;       // keep Enter for the chat box instead of the dialog manager
    if(m==WM_CHAR&&w==VK_RETURN){ PostMessageW(g_hwnd,WM_COMMAND,MAKEWPARAM(B_LOUNGE_SEND,BN_CLICKED),0); return 0; }
    return DefSubclassProc(h,m,w,l);
}
static void SaveGraphicsTweaks(){
    auto pp=curPaths(); IniFile c; c.load(pp.config); c.setInt("Graphics","Anisotropy",kAniso[g_anisoIdx]); c.set("Graphics","MipBias",kMipKey[g_mipIdx]); c.set("Graphics","VSync",kVsyncKey[g_vsyncIdx]); c.setInt("Graphics","FrameLimit",kCap[g_capIdx]);
    if(!c.save(pp.config)){ Msg("Could not save","The settings file could not be written."); return; }
    WriteDxvkConf(); }
static std::string SogekingHome(){
    return "SOGEKING - YOUR HELPER\n\nSogeking looks things over and tells you what it sees. It only reads: it never changes a file, a setting or the game. Poneglyph and you decide what to do. It sleeps until you press 'Run Sogeking scan' and uses no CPU while you play.\n\nPress 'Run Sogeking scan' to begin.\n"; }
static void SogekingScan(){
    std::string r="SOGEKING REPORT (read-only: nothing was changed)\n\n"; std::vector<std::string> tips;
    if(!haveExe()){ SetMain(PG_SOGEKING,r+"No game is chosen yet. Go to Home, press Find My Game, then run the scan again.\n"); return; }
    auto pp=curPaths(); IniFile c; c.load(pp.config); auto onoff=[](bool b){ return std::string(b?"ON":"OFF"); };
    r+=std::string("GAME\n  ")+curGame()->displayName+"\n  "+pathToUtf8(g_prof[g_cur].exe)+"\n\n";
    auto k=classifyD3D9(pp.gameDir/"d3d9.dll"); r+="GRAPHICS FILE IN THE GAME FOLDER\n  d3d9.dll: "+std::string(proxyKindText(k))+"\n\n";
    if(k==ProxyKind::None) tips.push_back("Poneglyph is not installed in this game. Press Install on Home if you want it.");
    if(k==ProxyKind::Other) tips.push_back("Another d3d9.dll is in the game folder. Poneglyph asks before replacing it, so nothing is lost.");
    if(k==ProxyKind::Unreadable) tips.push_back("The d3d9.dll in the game folder could not be read. Check that no other program is locking it.");
    EngInfo e=ReadEngineInfo(pp.logs/"poneglyph.log",""); r+="LAST GAME START (from the engine log)\n";
    if(!e.found) r+="  Nothing yet. Press Play the Game once.\n"; else { r+="  Started: "+e.stamp+"\n  Graphics engine used: "+std::string(e.dxvk?"DXVK (Vulkan)":e.sys?"Windows Direct3D 9":"not reported")+"\n";
        if(e.dxvk) r+=e.health?"  DXVK check: the game stayed up for 20 seconds.\n":"  DXVK check: not finished (the game has not run 20 seconds with DXVK).\n";
        if(e.rec) tips.push_back("DXVK was switched off automatically after a failed start. Try it again in Game Options only if you want to."); }
    bool fstat=c.getBool("Diagnostics","FrameStats",false), ov=c.getBool("Diagnostics","FpsOverlay",false), en=c.getBool("General","Enabled",true), la=c.getBool("Addons","LoadAddons",true);
    r+="\nSETTINGS SOGEKING CAN SEE\n  Poneglyph engine: "+onoff(en)+"\n  Load add-ons: "+onoff(la)+"\n  Frame statistics: "+onoff(fstat)+"\n  Live FPS overlay: "+onoff(ov)+"\n  Graphics engine setting: "+std::string(toLower(c.get("Renderer","Mode","system"))=="dxvk"?"DXVK":"Windows")+"\n";
    if(fstat) tips.push_back("Frame statistics is ON. It is the one Poneglyph part that runs inside the game. Turn it OFF in Settings if you see stutter.");
    if(ov) tips.push_back("The Live FPS overlay is ON. Turn it OFF in Game Options when you do not need it.");
    if(!en) tips.push_back("The Poneglyph engine is OFF in Settings, so Poneglyph only passes graphics through.");
    { int hz=ScreenHz(); r+="  Screen refresh rate: "+std::to_string(hz)+" Hz\n  Frame limit setting: "+(g_capIdx?std::to_string(kCap[g_capIdx])+" FPS":std::string("off"))+"\n"; if(hz>=100&&g_capIdx==0) tips.push_back("Your screen runs at "+std::to_string(hz)+" Hz and no frame limit is set. These games were made for 60 FPS and can hitch when they run faster. Set Frame limit to 60 FPS in Game Options."); }
    FILETIME nowF; GetSystemTimeAsFileTime(&nowF); std::wstring tr=L"TimeCreated[@SystemTime>='"+IsoUtc(nowF,-86400)+L"' and @SystemTime<='"+IsoUtc(nowF,0)+L"']", ex=L"EventData[Data='"+g_prof[g_cur].exe.filename().wstring()+L"']";
    int cr=CountEvents(L"Application",L"*[System[EventID=1000 and "+tr+L"] and "+ex+L"]"), hg=CountEvents(L"Application",L"*[System[EventID=1002 and "+tr+L"] and "+ex+L"]"), gp=CountEvents(L"System",L"*[System[Provider[@Name='Display'] and EventID=4101 and "+tr+L"]]");
    r+="\nWINDOWS RECORDS (last 24 hours)\n  Crash reports for this game: "+std::to_string(cr)+"\n  Freeze reports for this game: "+std::to_string(hg)+"\n  Graphics-driver resets: "+std::to_string(gp)+"\n";
    if(cr>0) tips.push_back("Windows recorded game crashes in the last day. Open Event Viewer > Windows Logs > Application and look for 'Application Error' at that time.");
    if(hg>0) tips.push_back("Windows recorded the game freezing in the last day. Poneglyph cannot see why unless Performance monitoring was on.");
    if(gp>0) tips.push_back("Windows reset the graphics driver in the last day. Update the graphics driver and check temperatures.");
    if(!g_exitText.empty()) r+="\nLAST GAME END (since Poneglyph opened)\n"+g_exitText;
    r+="\nWHAT SOGEKING SUGGESTS (it only proposes; you and Poneglyph decide)\n"; if(tips.empty()) r+="  Nothing. No problems were found by the checks that can be measured.\n"; else for(auto& t:tips) r+="  - "+t+"\n";
    g_mlog.log(LogLevel::Info,"Sogeking scan run (read-only): %d suggestion(s)",(int)tips.size()); SetMain(PG_SOGEKING,r); }
static void OnGameExit(){
    RestorePlayRefresh(); HANDLE h=g_watch.proc; if(!h) return; bool wasHidden=g_watch.hidden;
    if(g_mon.on||!g_explainOpt){ g_running=false; WatchStop(); if(wasHidden) TrayShow(); RefreshHome(); ShowOptionsText(); return; }   // the Performance monitor reports this exit, or the explanation is switched off
    DWORD ec=STILL_ACTIVE; bool gotEc=GetExitCodeProcess(h,&ec)&&ec!=STILL_ACTIVE;
    FILETIME ct{},et{},kt{},ut{}; bool gotT=GetProcessTimes(h,&ct,&et,&kt,&ut)!=0; std::string out="HOW IT ENDED\n";
    if(gotEc){ auto dg=translateExitCode((uint32_t)ec,0,0); out+=" "+dg.title+"\n "+dg.explanation+"\n"; g_mlog.log(LogLevel::Info,"game exited with code 0x%08lX: %s",(unsigned long)ec,dg.title.c_str()); }
    else { out+=" Windows would not tell Poneglyph the exit code.\n"; g_mlog.log(LogLevel::Info,"game exited (exit code unavailable)"); }
    int crashes=0,hangs=0,gpu=0; EngNotes en;
    if(gotT){
        ULARGE_INTEGER a,b; a.LowPart=ct.dwLowDateTime; a.HighPart=ct.dwHighDateTime; b.LowPart=et.dwLowDateTime; b.HighPart=et.dwHighDateTime; unsigned long long secs=b.QuadPart>a.QuadPart?(b.QuadPart-a.QuadPart)/10000000ULL:0ULL;
        out+="\nTHIS SESSION\n Ran for "+std::to_string(secs/60)+" min "+std::to_string(secs%60)+" s.\n";
        std::wstring t0=IsoUtc(ct,0), t1=IsoUtc(et,20), tr=L"TimeCreated[@SystemTime>='"+t0+L"' and @SystemTime<='"+t1+L"']", ex=L"EventData[Data='"+g_watch.exeName+L"']";
        crashes=CountEvents(L"Application",L"*[System[EventID=1000 and "+tr+L"] and "+ex+L"]");
        hangs=CountEvents(L"Application",L"*[System[EventID=1002 and "+tr+L"] and "+ex+L"]");
        gpu=CountEvents(L"System",L"*[System[Provider[@Name='Display'] and EventID=4101 and "+tr+L"]]");
        out+=" Windows recorded "+std::to_string(crashes)+" crash report(s), "+std::to_string(hangs)+" freeze report(s) and "+std::to_string(gpu)+" graphics-driver reset(s) while the game ran.\n";
        en=ReadEngineNotes(g_watch.engineLog,LocalStamp(ct,-10));
        if(en.found) out+=std::string(" Poneglyph engine: ")+(en.goodbye?"the game shut down normally.":"the game never reached a normal shutdown (it was stopped from outside or crashed hard).")+(en.recovery?" DXVK was switched off automatically because the previous start failed.":"")+"\n";
    }
    std::string v;
    if(crashes>0) v="Windows recorded a crash report for this game during the session (Event Viewer > Windows Logs > Application > 'Application Error'). That is the strongest sign the game itself crashed.";
    else if(gpu>0) v="Windows reset the graphics driver during this session (Display event 4101). A driver reset can freeze or end a game, so check the graphics driver and temperatures first.";
    else if(hangs>0) v="Windows recorded that the game stopped responding. The game froze; Poneglyph cannot see the reason unless Performance monitoring was on.";
    else if(gotEc&&ec==0) v="The game closed normally. Windows recorded no crash, freeze or graphics reset.";
    else if(en.found&&!en.goodbye) v="Windows recorded no crash, but the game never reached a normal shutdown. That usually means it froze and was closed from outside (End task) or was killed. Poneglyph cannot see why it froze unless Performance monitoring was on.";
    else v="Windows recorded no crash, freeze or graphics reset, so the exit code above is the only clue.";
    out+="\nWHAT THIS MEANS\n "+v+"\n\nLAG\n Lag cannot be explained after the fact without measuring. Turn on Frame statistics in Settings for real frame numbers; Poneglyph never invents them.\n";
    g_exitText=out; g_running=false; WatchStop(); RefreshHome(); ShowOptionsText(); if(wasHidden){ TrayShow(); ShowPage(PG_PERF); }
    SetMain(PG_PERF,"THE GAME HAS ENDED\n\n"+out); SetStatus("The game ended. Open Performance to see what happened."); }
static void WatchStart(DWORD pid){
    if(!pid||g_mon.on) return; WatchStop();
    HANDLE h=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid); if(!h){ g_mlog.log(LogLevel::Warn,"watcher: could not open pid %lu (error %lu)",(unsigned long)pid,(unsigned long)GetLastError()); return; }
    g_watch.proc=h; g_watch.exeName=g_prof[g_cur].exe.filename().wstring(); g_watch.engineLog=curPaths().logs/"poneglyph.log";
    if(!RegisterWaitForSingleObject(&g_watch.wait,h,WatchCb,nullptr,INFINITE,WT_EXECUTEONLYONCE|WT_EXECUTEINWAITTHREAD)){ WatchStop(); return; }
    g_mlog.log(LogLevel::Info,"quiet watcher on for pid %lu (no polling)",(unsigned long)pid);
    FILETIME nowF; GetSystemTimeAsFileTime(&nowF); g_runStamp=LocalStamp(nowF,-10); SYSTEMTIME lt; GetLocalTime(&lt); char hm[16]; snprintf(hm,sizeof hm,"%02d:%02d",(int)lt.wHour,(int)lt.wMinute); g_runSince=hm;
    g_runName=curGame()->displayName; g_running=true; g_runInfo="waiting for the engine to report"; SetTimer(g_hwnd,77,6000,nullptr); RefreshHome();   // one-shot refresh once the engine has written its start line
    if(g_trayOpt) TrayHide(); }
// ------------------------------------------------------------------ performance monitor (Level 1) + frame stats (Level 2)
static DWORD FindPid(const std::wstring& exeName){
    HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0); if(s==INVALID_HANDLE_VALUE) return 0; PROCESSENTRY32W pe{}; pe.dwSize=sizeof pe; DWORD pid=0;
    if(Process32FirstW(s,&pe)) do{ if(_wcsicmp(pe.szExeFile,exeName.c_str())==0){ pid=pe.th32ProcessID; break; } }while(Process32NextW(s,&pe)); CloseHandle(s); return pid;
}
static ULONGLONG Ft(const FILETIME& f){ return ((ULONGLONG)f.dwHighDateTime<<32)|f.dwLowDateTime; }
static void MonitorStop(){ if(g_mon.on){ KillTimer(g_hwnd,1); g_mon.on=false; } if(g_mon.h){ CloseHandle(g_mon.h); g_mon.h=nullptr; } g_mon.pid=0; }
struct WinFind { DWORD pid; HWND h; };
static HWND FindGameWindow(DWORD pid){ WinFind f{pid,nullptr}; EnumWindows([](HWND w,LPARAM l)->BOOL{ auto* q=(WinFind*)l; DWORD wp=0; GetWindowThreadProcessId(w,&wp); if(wp==q->pid&&IsWindowVisible(w)&&GetWindow(w,GW_OWNER)==nullptr){ q->h=w; return FALSE; } return TRUE; },(LPARAM)&f); return f.h; }
static void MonitorTick(){
    if(!g_mon.h){ DWORD pid=FindPid(g_prof[g_cur].exe.filename().wstring()); if(!pid){ SetMain(PG_PERF,"Monitoring is ON. Waiting for "+std::string(curGame()->exeName)+" to start...\nSamples so far: "+std::to_string(g_samples.size())); return; }
        g_mon.h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid); if(!g_mon.h) return; g_mon.pid=pid; g_mon.lastCpu=0; g_mon.lastTick=0; g_mlog.log(LogLevel::Info,"monitor attached to pid %lu",pid); }
    DWORD ec=0; BOOL gotEc=GetExitCodeProcess(g_mon.h,&ec);
    if(!gotEc||ec!=STILL_ACTIVE){ CloseHandle(g_mon.h); g_mon.h=nullptr;
        if(!gotEc){ g_exitText="The game stopped, but Windows would not tell Poneglyph why (exit code unavailable)."; SetMain(PG_PERF,"THE GAME HAS EXITED\n\n"+g_exitText+"\n\nSamples kept: "+std::to_string(g_samples.size())+"."); return; }
        RestorePlayRefresh(); if(g_watch.hidden){ TrayShow(); ShowPage(PG_PERF); }
        auto dg=translateExitCode((uint32_t)ec,g_lastWS,g_lastPriv); g_exitText=dg.title+"\n "+dg.explanation; g_mlog.log(LogLevel::Info,"game exited with code 0x%08lX: %s",(unsigned long)ec,dg.title.c_str());
        SetMain(PG_PERF,"THE GAME HAS EXITED\n\n"+dg.title+"\n"+dg.explanation+"\n\nSamples kept: "+std::to_string(g_samples.size())+". You can export the CSV or view the report."); return; }
    FILETIME c,e,k,u; if(!GetProcessTimes(g_mon.h,&c,&e,&k,&u)) return; ULONGLONG cpu=Ft(k)+Ft(u), now=GetTickCount64(); SYSTEM_INFO si; GetSystemInfo(&si);
    PROCESS_MEMORY_COUNTERS_EX pmc{}; pmc.cb=sizeof pmc; GetProcessMemoryInfo(g_mon.h,(PROCESS_MEMORY_COUNTERS*)&pmc,sizeof pmc); g_lastWS=pmc.WorkingSetSize; g_lastPriv=pmc.PrivateUsage;
    { HWND gw=FindGameWindow(g_mon.pid); bool hung=(gw!=nullptr)&&IsHungAppWindow(gw); if(g_hang.tick(hung)){ g_mlog.log(LogLevel::Warn,"the game window stopped responding for 10 seconds or more"); SetStatus("The game window has stopped responding for 10 seconds or more."); } }
    if(g_mon.lastTick){ double wall100ns=(double)(now-g_mon.lastTick)*10000.0; double pct=wall100ns>0?(double)(cpu-g_mon.lastCpu)/wall100ns/(double)si.dwNumberOfProcessors*100.0:0; if(pct<0) pct=0;
        ProcSample s; s.time=nowStamp(); s.cpuPct=pct; s.workingSetBytes=pmc.WorkingSetSize; s.privateBytes=pmc.PrivateUsage; if(g_samples.size()<36000) g_samples.push_back(s); if(g_page==PG_MEM&&g_pages[PG_MEM].card&&IsWindowVisible(g_hwnd)&&GetForegroundWindow()==g_hwnd) InvalidateRect(g_pages[PG_MEM].card,nullptr,TRUE);
        char b[256]; snprintf(b,sizeof b,"Monitoring the game (pid %lu)\nCPU (share of all cores): %.1f %%\nWorking set: %s   Private bytes: %s\nSamples: %zu   (one per second; negligible overhead)\n",g_mon.pid,pct,formatBytes(pmc.WorkingSetSize).c_str(),formatBytes(pmc.PrivateUsage).c_str(),g_samples.size()); if(g_page==PG_PERF&&IsWindowVisible(g_hwnd)&&!IsIconic(g_hwnd)&&GetForegroundWindow()==g_hwnd) SetMain(PG_PERF,b); }
    g_mon.lastCpu=cpu; g_mon.lastTick=now;
}
static void MonitorStart(){ if(!haveExe()){ Msg("Choose the game first","Select this game's executable first."); return; } if(g_mon.on) return; g_samples.clear(); g_exitText.clear(); g_hang=HangTracker(); g_mon.on=true; SetTimer(g_hwnd,1,1000,nullptr); MonitorTick(); SetStatus("Monitoring started. It only samples once per second while this is on."); }
struct CsvAgg { size_t rows=0, frames=0, spikes=0; double seconds=0, worstP99=0, worstLow1=1e9; FrameSummary last; };
static CsvAgg ReadFrameCsv(const fs::path& f){
    CsvAgg a; std::ifstream in(f); std::string line; bool first=true;
    while(std::getline(in,line)){ if(first){ first=false; continue; } auto c=split(trim(line),','); if(c.size()<12) continue;
        try{ FrameSummary s; s.frames=(size_t)std::stoull(c[1]); s.seconds=std::stod(c[2]); s.fps=std::stod(c[3]); s.avgMs=std::stod(c[4]); s.p50=std::stod(c[5]); s.p95=std::stod(c[6]); s.p99=std::stod(c[7]); s.maxMs=std::stod(c[8]); s.low1Fps=std::stod(c[9]); s.low01Fps=std::stod(c[10]); s.spikes=(size_t)std::stoull(c[11]);
            a.rows++; a.frames+=s.frames; a.seconds+=s.seconds; a.spikes+=s.spikes; a.worstP99=std::max(a.worstP99,s.p99); a.worstLow1=std::min(a.worstLow1,s.low1Fps); a.last=s; }catch(...){} }
    return a;
}
static ReportInput BuildInput(){
    ReportInput in; in.gameName=curGame()->displayName; in.exePath=pathToUtf8(g_prof[g_cur].exe); in.managerVersion=PG_MANAGER_VERSION; auto pp=curPaths();
    if(haveExe()){ in.exe=inspectPe(g_prof[g_cur].exe,{false,false,false}); IniFile cfg; cfg.load(pp.config); ScanOptions so; so.game=g_prof[g_cur].id; so.computeHash=true; in.addons=scanAddons(pp.addons,cfg,so); in.loadRecords=readLoadStatus(pp.status);
        IniFile st; st.load(pp.status); in.engineVersion=st.get("Engine","Version"); in.engineStarted=st.has("Engine","Written"); in.engineLastStart=st.get("Engine","Written"); { EngInfo ei=ReadEngineInfo(pp.logs/"poneglyph.log",""); if(ei.found){ in.engineStarted=true; if(in.engineLastStart.empty()||ei.stamp>in.engineLastStart) in.engineLastStart=ei.stamp; } } auto agg=ReadFrameCsv(pp.logs/"framestats.csv"); if(agg.rows){ in.haveFrames=true; in.frames=agg.last; in.frames.frames=agg.frames; in.frames.spikes=agg.spikes; in.frames.seconds=agg.seconds; if(agg.seconds>0) in.frames.fps=(double)agg.frames/agg.seconds; in.frames.p99=agg.worstP99; in.frames.low1Fps=agg.worstLow1; in.note="Frame figures aggregate "+std::to_string(agg.rows)+" summary window(s); p99 and 1% low are the WORST window. Frame time = interval between Present calls (CPU-side), not GPU time."; } }
    in.samples=g_samples; in.exitDiagnosis=g_exitText; in.hangEvents=g_hang.events; if(!haveExe()) in.warnings.push_back("No game executable selected."); return in;
}
static void ShowReport(){ if(!haveExe()){ Msg("Choose the game first","Select this game's executable first."); return; } auto in=std::make_shared<ReportInput>(); auto txt=std::make_shared<std::string>();
    RunAsync("Building report...",[=]{ *in=BuildInput(); *txt=buildReport(*in); },[=]{ SetMain(PG_PERF,*txt); SetStatus("Report ready."); }); }
static void SaveReport(bool openFolder=false){
    if(!haveExe()) return; auto pp=curPaths(); auto txt=std::make_shared<std::string>(); fs::path out=pp.logs/("report_"+nowStampCompact()+".txt");
    RunAsync("Saving report...",[=]{ *txt=buildReport(BuildInput()); writeFileAtomic(out,*txt); },[=]{ SetMain(PG_PERF,*txt); SetStatus("Saved: "+pathToUtf8(out)); if(openFolder) ShellExecuteW(g_hwnd,L"open",pp.logs.wstring().c_str(),nullptr,nullptr,SW_SHOW); });
}
static void ExportCsv(){
    if(g_samples.empty()){ Msg("Nothing to export","Start monitoring while the game runs first."); return; } auto pp=curPaths(); std::error_code ec; fs::create_directories(pp.logs,ec); fs::path out=pp.logs/("process_"+nowStampCompact()+".csv");
    std::ofstream o(out,std::ios::binary); o<<"timestamp,cpu_percent_of_all_cores,working_set_mb\n"; char b[160]; for(auto& s:g_samples){ snprintf(b,sizeof b,"%s,%.2f,%.1f\n",s.time.c_str(),s.cpuPct,(double)s.workingSetBytes/1048576.0); o<<b; }
    SetStatus("Exported "+std::to_string(g_samples.size())+" samples to "+pathToUtf8(out)); ShellExecuteW(g_hwnd,L"open",pp.logs.wstring().c_str(),nullptr,nullptr,SW_SHOW);
}
static void CompareFrames(){
    if(!haveExe()){ Msg("Choose the game first","Select this game's executable first."); return; } wchar_t f[MAX_PATH]={0}; OPENFILENAMEW o{}; o.lStructSize=sizeof o; o.hwndOwner=g_hwnd; o.lpstrFile=f; o.nMaxFile=MAX_PATH; o.lpstrFilter=L"Frame statistics (*.csv)\0*.csv\0\0"; o.lpstrTitle=L"Choose the BASELINE framestats CSV (e.g. from before your change)"; o.Flags=OFN_FILEMUSTEXIST;
    if(!GetOpenFileNameW(&o)) return; auto base=ReadFrameCsv(f), cur=ReadFrameCsv(curPaths().logs/"framestats.csv"); if(!base.rows||!cur.rows){ Msg("No data","Both files need at least one summary row. Enable 'Frame statistics' in Settings and play a session first."); return; }
    auto line=[&](const char* n,const CsvAgg& a){ char b[300]; snprintf(b,sizeof b,"%-9s frames %-8zu avg %.1f FPS   worst p99 %.1f ms   worst 1%% low %.1f FPS   spikes %zu   windows %zu\n",n,a.frames,a.seconds>0?(double)a.frames/a.seconds:0.0,a.worstP99,a.worstLow1,a.spikes,a.rows); return std::string(b); };
    std::string t="BEFORE / AFTER COMPARISON\n\n"+line("Baseline",base)+line("Current",cur)+"\nOnly compare runs of the SAME scene, settings, add-ons and duration, repeated several times. A single run is not evidence of an improvement; Poneglyph makes no automatic claim.\n"; SetMain(PG_PERF,t);
}
// ------------------------------------------------------------------ memory (LAA)
static const char* kLaaText=
"WHAT THIS DOES\nThe three games are 32-bit programs. A 32-bit program normally can use 2 GB of address space. The 'Large Address Aware' (4 GB) flag is one setting in the program's header. When it is ON and you use 64-bit Windows, the game may address up to 4 GB.\n\n"
"WHAT IT DOES NOT DO\n- It does not turn the game into a 64-bit game.\n- It does not give the game more than 4 GB. Nothing can, for a 32-bit program.\n- It does not use more of your installed RAM beyond that limit, and it does not add speed.\n\n"
"SAFETY\nBefore any change Poneglyph copies the executable byte-for-byte (SHA-256 checked), changes ONLY that flag (and the file checksum if it was in use), verifies the result, and keeps 'Restore Original' available. It refuses any file that is not this game's executable, is not 32-bit, or is a DLL. It never runs third-party patchers.\n";
static void LaaCheck(){
    if(!haveExe()){ SetMain(PG_MEM,std::string(kLaaText)+"\nNo executable selected for this game yet."); return; } auto p=inspectPe(g_prof[g_cur].exe,{false,false,true}); g_laaState=p.valid?(p.laa?1:0):-1; std::string t="CURRENT STATE\nFile: "+pathToUtf8(g_prof[g_cur].exe)+"\n";
    if(!p.valid) t+="Could not read the file: "+p.error+"\n"; else { t+="Architecture: "+p.archName()+"\n4 GB flag: "+std::string(p.laa?"ON - already Large Address Aware. Nothing to do.":"OFF - you can enable it with the button above.")+"\n"; }
    auto pp=curPaths(); std::error_code ec; int n=0; if(fs::is_directory(pp.backups,ec)) for(auto& e:fs::directory_iterator(pp.backups,ec)) if(e.path().extension()==".pgbak"&&e.path().filename().string().rfind(g_prof[g_cur].exe.filename().string(),0)==0) n++;
    t+="Backups of this executable: "+std::to_string(n)+"\n\n"+kLaaText; SetMain(PG_MEM,t); if(g_pages[PG_MEM].card) InvalidateRect(g_pages[PG_MEM].card,nullptr,TRUE);
}
static void LaaEnable(bool ask){
    if(!haveExe()){ Msg("Choose the game first","Select this game's executable first."); return; } if(g_mon.h){ Msg("Game is running","Close the game first."); return; }
    auto p=inspectPe(g_prof[g_cur].exe,{false,false,false}); if(p.valid&&p.laa){ Msg("Already enabled","This executable is already Large Address Aware. No change needed."); return; }
    if(ask&&!Ask("Enable the 4 GB flag?","This changes ONE flag in "+std::string(curGame()->exeName)+". A verified backup is made first and you can restore it any time.\n\nIt allows up to 4 GB of address space on 64-bit Windows. It does NOT allow more than 4 GB and does not add RAM or speed.\n\nSome copy-protected editions may reject a modified executable; if the game does not start, use 'Restore Original'.\n\nContinue?")) return;
    auto rep=std::make_shared<LaaReport>(); auto exe=g_prof[g_cur].exe; auto bd=curPaths().backups; std::vector<std::string> names{curGame()->exeName};
    RunAsync("Patching with backup...",[=]{ *rep=patchLaa(exe,bd,names); },[=]{ bool ok=rep->result==LaaResult::Patched||rep->result==LaaResult::AlreadyLaa; Msg(ok?"Done":"Not changed",rep->message,ok?MB_ICONINFORMATION:MB_ICONWARNING); g_mlog.log(LogLevel::Info,"LAA: %s",rep->message.c_str()); LaaCheck(); RefreshHome(); });
}
static fs::path LatestBackupFor(const fs::path& exe,const fs::path& dir){
    fs::path best; fs::file_time_type bt{}; std::error_code ec; if(!fs::is_directory(dir,ec)) return best;
    for(auto& e:fs::directory_iterator(dir,ec)) if(e.path().extension()==".pgbak"&&e.path().filename().string().rfind(exe.filename().string()+".",0)==0){ auto t=fs::last_write_time(e.path(),ec); if(best.empty()||t>bt){ best=e.path(); bt=t; } }
    return best;
}
static void LaaRestore(){
    if(!haveExe()) return; if(g_mon.h){ Msg("Game is running","Close the game first."); return; } auto b=LatestBackupFor(g_prof[g_cur].exe,curPaths().backups);
    if(b.empty()){ Msg("No backup found","There is no Poneglyph backup of this executable, so there is nothing to restore."); return; }
    if(!Ask("Restore original executable","Restore "+pathToUtf8(b.filename())+" over the game executable? The backup's SHA-256 is verified first.")) return;
    auto r=restoreFromBackup(b,g_prof[g_cur].exe); Msg(r.result==LaaResult::Patched?"Restored":"Not restored",r.message,r.result==LaaResult::Patched?MB_ICONINFORMATION:MB_ICONWARNING); LaaCheck(); RefreshHome();
}
// ------------------------------------------------------------------ backups page
static void FillBackups(){
    HWND lv=g_pages[PG_BACKUPS].main; ListView_DeleteAllItems(lv); if(!haveExe()){ PutText(g_pages[PG_BACKUPS].second,"Choose a game first."); return; }
    auto pp=curPaths(); std::error_code ec; if(!fs::is_directory(pp.backups,ec)){ PutText(g_pages[PG_BACKUPS].second,"No backups yet. Poneglyph saves a safe copy automatically before it changes any game file."); return; }
    for(auto& e:fs::directory_iterator(pp.backups,ec)){ if(!e.is_regular_file(ec)) continue; auto n=pathToUtf8(e.path().filename()); int r=ListAdd(lv,n); ListSet(lv,r,1,formatBytes(fs::file_size(e.path(),ec)));
        std::string kind=e.path().extension()==".pgbak"?(n.rfind("d3d9.dll",0)==0?"Previous d3d9.dll":"Game executable"):"Record"; ListSet(lv,r,2,kind); }
    PutText(g_pages[PG_BACKUPS].second,"Folder: "+pathToUtf8(pp.backups)+"\nSelect a 'Game executable' backup and click 'Restore Selected'. To get your previous d3d9.dll back, use 'Uninstall Poneglyph (undo)' on the Home page - it verifies and restores it for you.");
}
static void RestoreSelectedBackup(){
    HWND lv=g_pages[PG_BACKUPS].main; int r=SelRow(lv); if(r<0){ Msg("Select a backup","Click a backup in the list first."); return; } wchar_t b[260]; ListView_GetItemText(lv,r,0,b,260); fs::path bk=curPaths().backups/b;
    if(bk.filename().string().rfind(g_prof[g_cur].exe.filename().string()+".",0)!=0){ Msg("Use the Home page","Only game-executable backups are restored here. For the previous d3d9.dll use 'Uninstall Poneglyph (undo)' on Home."); return; }
    if(!Ask("Restore backup","Restore this backup over the game executable?")) return; auto res=restoreFromBackup(bk,g_prof[g_cur].exe); Msg(res.result==LaaResult::Patched?"Restored":"Not restored",res.message); RefreshHome(); FillBackups();
}
// ------------------------------------------------------------------ settings page
static const int kSummary[4]={5,10,30,60}; static const char* kLogNames[4]={"Errors only","Warnings","Normal","Detailed"}; static const char* kLogKeys[4]={"error","warn","info","debug"};
static void RefreshSettingButtons(){
    auto set=[&](int id,const std::wstring& t){ for(HWND h:g_pages[PG_SETTINGS].buttons) if(GetDlgCtrlID(h)==id){ SetWindowTextW(h,t.c_str()); InvalidateRect(h,nullptr,TRUE); } };
    set(C_SUMMARY,L"Summary every "+std::to_wstring(g_summarySecs)+L" s"); set(C_LOGLEVEL,std::wstring(L"Log detail: ")+W(kLogNames[g_logLevel])); set(C_THEME,std::wstring(L"Theme: ")+T().name);
    set(C_FONT,std::wstring(L"Font: ")+kFontNames[g_fontIdx]); set(C_FSIZE,std::wstring(L"Text size: ")+kSizeNames[g_sizeIdx]);
    g_toggle[T_BOLD]=g_bold; g_toggle[T_WELCOME]=g_welcome; g_toggle[T_TRAY]=g_trayOpt; g_toggle[T_EXPLAIN]=g_explainOpt;
    auto onOff=[&](int id){ return std::wstring(g_toggle[id]?L"On":L"Off"); };
    set(T_ENABLED,L"Poneglyph engine: "+onOff(T_ENABLED)); set(T_LOADADDONS,L"Load add-ons: "+onOff(T_LOADADDONS)); set(T_FRAMESTATS,L"Frame statistics: "+onOff(T_FRAMESTATS)); set(T_BOLD,L"Bold text: "+onOff(T_BOLD)); set(T_WELCOME,L"Welcome note: "+onOff(T_WELCOME)); set(T_TRAY,L"Hide in tray while playing: "+onOff(T_TRAY)); set(T_EXPLAIN,L"Explain how the game ended: "+onOff(T_EXPLAIN));
    for(HWND h:g_pages[PG_SETTINGS].buttons) InvalidateRect(h,nullptr,TRUE);
}
static void LoadSettingsFromProfile(){
    g_toggle[T_ENABLED]=true; g_toggle[T_LOADADDONS]=true; g_toggle[T_FRAMESTATS]=false; g_summarySecs=10; g_logLevel=2; if(haveExe()){ IniFile c; c.load(curPaths().config); g_toggle[T_ENABLED]=c.getBool("General","Enabled",true); g_toggle[T_LOADADDONS]=c.getBool("Addons","LoadAddons",true); g_toggle[T_FRAMESTATS]=c.getBool("Diagnostics","FrameStats",false);
        g_summarySecs=c.getInt("Diagnostics","SummarySeconds",10); auto lv=toLower(c.get("General","LogLevel","info")); for(int i=0;i<4;i++) if(lv==kLogKeys[i]) g_logLevel=i; }
    RefreshSettingButtons();
}
static void SaveSettings(){
    SaveManagerSettings();
    if(!haveExe()){ SetStatus("Look settings saved. Choose a game on Home to save the game settings."); return; } auto pp=curPaths(); std::error_code ec; fs::create_directories(pp.root,ec); IniFile c; c.load(pp.config); c.set("General","Game",curGame()->key);
    c.setBool("General","Enabled",g_toggle[T_ENABLED]); c.set("General","LogLevel",kLogKeys[g_logLevel]); c.setBool("Addons","LoadAddons",g_toggle[T_LOADADDONS]); c.setBool("Diagnostics","FrameStats",g_toggle[T_FRAMESTATS]); c.setInt("Diagnostics","SummarySeconds",g_summarySecs);
    if(!c.save(pp.config)) Msg("Could not save","The settings file could not be written: "+pathToUtf8(pp.config),MB_ICONWARNING); else { SetStatus("Settings saved for "+std::string(curGame()->displayName)+". Game settings apply the next time the game starts."); g_mlog.log(LogLevel::Info,"settings saved for %s",curGame()->key); RefreshHome(); }
}
static const char* kHelpText=
"WELCOME TO PONEGLYPH\n\nPoneglyph helps your game run mods safely. You do not need to know anything technical. Follow the three steps on the Home page.\n\n"
"THE THREE STEPS\n  1. 'Find My Game'  - choose the game's main file (for example ffxiii2img.exe).\n  2. 'Install Poneglyph' - Poneglyph saves safety copies first, then installs. It also offers an optional 4 GB memory setting.\n  3. 'Play the Game' - or start the game from Steam as you always do.\n\n"
"TO ADD A MOD\n  Go to 'Add-ons', press 'Install ZIP...' and choose the mod's .zip file. Poneglyph checks it is safe and 32-bit before installing. You can switch any mod off and on again without deleting it.\n\n"
"TO UNDO EVERYTHING\n  Home page, press 'Uninstall Poneglyph (undo)'. Your old files come back. Your saves and mods are never deleted.\n\n"
"WHAT THE WORDS ON HOME MEAN\n  Everything looks good - nothing to do.     One thing needs your attention - read the lines on Home.     Poneglyph is switched off - turn it on in Settings.\n\n"
"IF THE GAME WILL NOT START\n  Poneglyph turns a mod off by itself if the last start crashed while loading it. You can also use 'Uninstall Poneglyph (undo)'. Then press Help > 'Create Support Report' and send the file to the person helping you, together with Logs\\poneglyph.log.\n\n"
"GAME OPTIONS (FFXIII and FFXIII-2 only)\n  Resolution, window mode, anti-aliasing, shadow quality, Japanese voice and swapping Confirm/Cancel. They are applied when you start the game with 'Play the Game'.\n\nSHOWN ON HOME\n  Poneglyph shows which controllers are plugged in. Plug yours in BEFORE starting the game: these games only look for controllers when they start.\n\nNOT AVAILABLE YET (planned, one at a time, each tested first)\n  Controller hot-plug and vibration inside the game, ReShade, DXVK, frame limiter, text-language choice.\n";
// ------------------------------------------------------------------ game options (launch options) page
static const int kMsaa[5]={0,2,4,8,16}, kShadow[6]={0,512,1024,2048,4096,8192};
struct ResPreset { int w,h; const wchar_t* label; };
static const ResPreset kRes[6]={{0,0,L"Game default"},{1280,720,L"1280 x 720"},{1600,900,L"1600 x 900"},{1920,1080,L"1920 x 1080"},{2560,1440,L"2560 x 1440"},{3840,2160,L"3840 x 2160"}};
static int ResIndex(){ for(int i=0;i<6;i++) if(kRes[i].w==g_opt.width&&kRes[i].h==g_opt.height) return i; return -1; }
static void RefreshOptionButtons(){
    auto set=[&](int id,const std::wstring& t){ for(int pg:{PG_OPTIONS,PG_HOME}) for(HWND h:g_pages[pg].buttons) if(GetDlgCtrlID(h)==id){ SetWindowTextW(h,t.c_str()); InvalidateRect(h,nullptr,TRUE); } };
    int ri=ResIndex(); std::wstring rl=ri>=0?std::wstring(kRes[ri].label):std::to_wstring(g_opt.width)+L" x "+std::to_wstring(g_opt.height);
    set(C_RENDERER,g_renderMode==1?L"Graphics engine: DXVK (Vulkan)":L"Graphics engine: Windows (default)");
    set(O_DISPMODE,std::wstring(L"Window mode: ")+(g_dispModeIdx==0?L"Game default":g_dispModeIdx==1?L"Borderless window":L"Borderless fullscreen")); set(O_MONITOR,std::wstring(L"Monitor: ")+(g_monitorIdx?(L"Monitor "+std::to_wstring(g_monitorIdx)):std::wstring(L"Game default"))); set(O_REFRESH,std::wstring(L"Refresh rate: ")+(g_refreshIdx?(std::to_wstring(kRefresh[g_refreshIdx])+L" Hz"):std::wstring(L"Game default")));
    set(O_FULLSCREEN,std::wstring(L"Full screen: ")+(g_opt.fullscreen?L"On":L"Off")); set(O_VOICEJP,std::wstring(L"Voice: ")+(g_opt.voiceJP?L"Japanese":L"Game default")); set(O_DECIDE,std::wstring(L"Confirm / Cancel: ")+(g_opt.decideReverse?L"Swapped":L"Normal"));
    set(O_PLAYHZ,std::wstring(L"Screen refresh while playing: ")+(g_playHz>0?(std::to_wstring(g_playHz)+L" Hz"):std::wstring(L"Game default"))); set(O_FPS,std::wstring(L"Live FPS overlay: ")+(g_fpsOverlay?L"On":L"Off")); set(O_TRIPLE,std::wstring(L"Triple buffering: ")+(g_triple?L"On":L"Off")); set(O_MAPSIZE,L"Map size: Game default");
    set(O_MIPBIAS,std::wstring(L"Texture sharpness: ")+(g_mipIdx==0?L"Game default":g_mipIdx==1?L"Sharper":g_mipIdx==2?L"Sharpest":L"Softer"));
    set(O_ANISO,std::wstring(L"Anisotropic filtering: ")+(g_anisoIdx?std::to_wstring(kAniso[g_anisoIdx])+L"x":std::wstring(L"Game default"))); set(O_VSYNC,std::wstring(L"VSync: ")+(g_vsyncIdx==0?L"Game default":g_vsyncIdx==1?L"Off":L"On")); set(O_FPSCAP,std::wstring(L"Frame limit: ")+(g_capIdx?std::to_wstring(kCap[g_capIdx])+L" FPS":std::wstring(L"Uncapped")));
    set(C_RES,L"Resolution: "+rl); set(C_MSAA,g_opt.msaa?L"Anti-aliasing: "+std::to_wstring(g_opt.msaa)+L"x":std::wstring(L"Anti-aliasing: Off")); set(C_SHADOW,g_opt.shadow?L"Shadow quality: "+std::to_wstring(g_opt.shadow):std::wstring(L"Shadow quality: Game default"));
    bool sup=launchOptionsSupported(g_prof[g_cur].id); set(H_VOICE,!sup?L"Voice: set inside the game":(g_opt.voiceJP?L"Voice: Japanese":L"Voice: English"));
    for(int pg:{PG_OPTIONS,PG_HOME}) for(HWND hb:g_pages[pg].buttons){ int bid=GetDlgCtrlID(hb); if(bid==C_RES||bid==C_MSAA||bid==C_SHADOW||bid==O_FULLSCREEN||bid==O_VOICEJP||bid==O_DECIDE||bid==H_VOICE) EnableWindow(hb,sup?TRUE:FALSE); }
    g_toggle[O_FULLSCREEN]=g_opt.fullscreen; g_toggle[O_VOICEJP]=g_opt.voiceJP; g_toggle[O_DECIDE]=g_opt.decideReverse; g_toggle[O_FPS]=g_fpsOverlay; g_toggle[O_TRIPLE]=g_triple;
    for(HWND h:g_pages[PG_OPTIONS].buttons) InvalidateRect(h,nullptr,TRUE);
}
static void LoadOptionsFromProfile(){ g_opt=LaunchOptions(); g_renderMode=0; g_fpsOverlay=false; g_anisoIdx=0; g_mipIdx=0; g_vsyncIdx=0; g_capIdx=0; g_dispModeIdx=0; g_monitorIdx=0; g_refreshIdx=0; g_triple=false; g_playHz=0; if(haveExe()){ IniFile c; c.load(curPaths().config); g_opt=loadLaunchOptions(c); g_fpsOverlay=c.getBool("Diagnostics","FpsOverlay",false);
        { int a=c.getInt("Graphics","Anisotropy",0); g_anisoIdx=0; for(int i=1;i<5;i++) if(kAniso[i]==a) g_anisoIdx=i; std::string v=toLower(c.get("Graphics","VSync","default")); g_vsyncIdx=v=="off"?1:v=="on"?2:0; int f=c.getInt("Graphics","FrameLimit",0); g_capIdx=0; for(int i=1;i<15;i++) if(kCap[i]==f) g_capIdx=i;
          { std::string mk=toLower(c.get("Graphics","MipBias","default")); g_mipIdx=0; for(int i=1;i<4;i++) if(mk==kMipKey[i]) g_mipIdx=i; }
          std::string dm=toLower(c.get("Display","Mode","default")); g_dispModeIdx=dm=="window"?1:dm=="fullscreen"?2:0; g_monitorIdx=c.getInt("Display","Monitor",0); if(g_monitorIdx<0||g_monitorIdx>4) g_monitorIdx=0; int rr=c.getInt("Display","RefreshRate",0); g_refreshIdx=0; for(int i=1;i<8;i++) if(kRefresh[i]==rr) g_refreshIdx=i; g_triple=c.getBool("Display","TripleBuffer",false); g_playHz=std::clamp(c.getInt("Display","PlayRefresh",0),0,1000); } g_renderMode=(toLower(c.get("Renderer","Mode","system"))=="dxvk")?1:0; } RefreshOptionButtons(); ShowOptionsText(); }
static bool SaveOptions(bool quiet){
    if(!haveExe()){ Msg("Please do Step 1 first","Press 'Find My Game' on the Home page first."); return false; }
    auto bad=validateLaunchOptions(g_opt); if(!bad.empty()){ Msg("These options cannot be saved",join(bad,"\n"),MB_ICONWARNING); return false; }
    auto pp=curPaths(); std::error_code ec; fs::create_directories(pp.root,ec); IniFile c; c.load(pp.config); saveLaunchOptions(c,g_opt);
    if(!c.save(pp.config)){ Msg("Could not save","The file could not be written: "+pathToUtf8(pp.config),MB_ICONWARNING); return false; }
    g_mlog.log(LogLevel::Info,"game options saved for %s",curGame()->key); if(!quiet) SetStatus("Game options saved. They are used the next time you press 'Play the Game'."); return true;
}
static void ShowOptionsText(){
    std::string t;
    if(!launchOptionsSupported(g_prof[g_cur].id)) t="GAME OPTIONS\n\nLightning Returns does not read these launch options, so Poneglyph does not offer them for this game. Nothing is guessed: when a safe, tested way exists for this game, it will appear on this page.\n";
    else t="GAME OPTIONS\n\nThese are the same start-up options the game's own launcher uses. Poneglyph does not change any game file or add anything to the game. It simply starts the game with the choices you make here.\n\nHOW TO USE\n  1. Pick your choices with the buttons above.\n  2. Press 'Save Game Options'.\n  3. Start the game with 'Play the Game' on the Home page.\n\nIMPORTANT\n  These options apply only when the game is started from Poneglyph. If you start it from Steam, Steam's own launcher decides.\n\nWHAT EACH ONE DOES\n  Resolution - the size of the picture. 'Game default' lets the game decide.\n  Full screen - OFF means the game runs in a window.\n  Anti-aliasing - smoother edges (2x to 16x). Higher looks nicer but needs a stronger graphics card.\n  Shadow quality - sharper shadows at higher numbers (uses more video memory).\n  Japanese voice - uses the Japanese voice-over. It works only if your copy contains Japanese audio. Some editions have only Japanese, some have both. Choosing a language in Steam's Properties does not change the voice - this option does.\n  Swap Confirm / Cancel - exchanges the two buttons.\n\nNOT GUESSED\n  The presets are the safe choices. Other sizes are accepted by the game's start-up options but have not been tested by us. If the picture looks wrong, set Resolution back to 'Game default'.\n";
    t+="\nGRAPHICS ENGINE (all three games)\n  Windows (default) - the game uses Windows' own Direct3D 9, as always.\n  DXVK (Vulkan) - Poneglyph starts the game through DXVK instead. It needs Poneglyph installed and a Vulkan-capable graphics card, and it can be switched back here at any time. If the game cannot stay running for 20 seconds with DXVK, Poneglyph switches back by itself.\n";
    PutText(g_pages[PG_OPTIONS].main,ActiveBlock()+t);
}
// ------------------------------------------------------------------ graphics engine (DXVK) - chained by the Poneglyph engine, never copied over d3d9.dll
static bool HasEmbeddedDxvk(){ return FindResourceW(nullptr,MAKEINTRESOURCEW(301),RT_RCDATA)!=nullptr; }
static bool ExtractDxvk(const fs::path& dest,std::string& err){
    HRSRC r=FindResourceW(nullptr,MAKEINTRESOURCEW(301),RT_RCDATA); if(!r){ err="DXVK is not part of this build."; return false; }
    HGLOBAL g=LoadResource(nullptr,r); void* d=g?LockResource(g):nullptr; DWORD sz=SizeofResource(nullptr,r); if(!d||!sz){ err="The built-in DXVK file could not be read."; return false; }
    std::error_code ec; fs::create_directories(dest.parent_path(),ec); fs::path tmp=dest; tmp+=".pgtmp";
    { std::ofstream o(tmp,std::ios::binary|std::ios::trunc); o.write((const char*)d,(std::streamsize)sz); o.flush(); if(!o){ err="Could not write the DXVK file."; fs::remove(tmp,ec); return false; } }
    std::string h1=Sha256::ofBuffer(d,sz),h2; if(!Sha256::ofFile(tmp,h2)||h1!=h2){ err="The copied DXVK file failed its SHA-256 check."; fs::remove(tmp,ec); return false; }
    auto pe=inspectPe(tmp,{true,false,false}); bool has=false; for(auto& e:pe.exports) if(e.name=="Direct3DCreate9") has=true;
    if(!(pe.valid&&pe.isX86()&&pe.isDll&&has)){ err="The DXVK file is not a valid 32-bit d3d9.dll."; fs::remove(tmp,ec); return false; }
    fs::remove(dest,ec); fs::rename(tmp,dest,ec); if(ec){ err="Could not place the DXVK file: "+ec.message(); fs::remove(tmp,ec); return false; }
    g_mlog.log(LogLevel::Info,"DXVK extracted to %s (sha256 %s)",pathToUtf8(dest).c_str(),h1.c_str()); return true;
}
static std::string VulkanStatus(){
    HMODULE v=LoadLibraryW(L"vulkan-1.dll"); if(!v) return "No Vulkan runtime was found. DXVK cannot work until your graphics driver provides Vulkan.";
    typedef int(__stdcall* PFN)(unsigned*); auto f=(PFN)GetProcAddress(v,"vkEnumerateInstanceVersion"); unsigned ver=(1u<<22); if(f) f(&ver); FreeLibrary(v);
    unsigned maj=ver>>22, mn=(ver>>12)&0x3FF; std::string t="Vulkan runtime found (version "+std::to_string(maj)+"."+std::to_string(mn)+"). ";
    return t+((maj>1||mn>=3)?"DXVK 2.x also needs your graphics card itself to support Vulkan 1.3; this check can only see the runtime.":"This is older than 1.3, so DXVK 2.x may not work on this PC.");
}
static void ApplyRenderer(int mode){
    if(!haveExe()){ Msg("Please do Step 1 first","Press 'Find My Game' on the Home page first."); return; }
    auto pp=curPaths(); std::error_code ec; fs::create_directories(pp.root,ec); IniFile c; c.load(pp.config);
    if(mode==0){ c.set("Renderer","Mode","system"); if(!c.save(pp.config)){ Msg("Could not save","The settings file could not be written.",MB_ICONWARNING); return; } g_renderMode=0; RefreshOptionButtons(); SetStatus("Graphics engine: Windows Direct3D 9 (default). It applies the next time the game starts."); return; }
    if(classifyD3D9(pp.gameDir/"d3d9.dll")!=ProxyKind::Poneglyph){ Msg("Install Poneglyph first","DXVK is started by the Poneglyph engine, so Poneglyph must be installed for this game first.\n\nPress 'Install Poneglyph' on the Home page, then choose DXVK again."); return; }
    if(!HasEmbeddedDxvk()){ Msg("DXVK is not in this download","This copy of Poneglyph was built without the DXVK file (its download failed while the program was being made), so DXVK cannot be offered. Nothing was changed."); return; }
    if(!Ask("Use DXVK (Vulkan) for this game?","WHAT IT IS\nDXVK translates the game's old Direct3D 9 graphics into Vulkan, a newer way of talking to your graphics card.\n\nWHY YOU MAY WANT IT\nOn many PCs it smooths out stutter and driver problems. It does not help on every PC, and some graphics cards or drivers do not support it.\n\nYOUR PC\n"+VulkanStatus()+"\n\nIF YOU PRESS YES\nPoneglyph copies ONE file into the game's .Poneglyph\\Renderers folder (checked by SHA-256). No game file is changed. If the game cannot stay running for 20 seconds with DXVK, Poneglyph switches back to Windows by itself.\n\nHOW TO UNDO\nChoose \"Windows (default)\" here at any time.\n\nUse DXVK?")) return;
    std::string err; if(!ExtractDxvk(pp.renderers/"dxvk"/"d3d9.dll",err)){ Msg("DXVK was not set up",err+"\n\nNothing was changed.",MB_ICONWARNING); return; }
    fs::path conf=pp.renderers/"dxvk"/"dxvk.conf"; if(!fs::exists(conf,ec)) writeFileAtomic(conf,"# DXVK settings for this game. Poneglyph does not guess any tuning values; add your own lines below if you know them.\n# See https://github.com/doitsujin/dxvk for the list of options.\n"); WriteDxvkConf();
    c.set("Renderer","Mode","dxvk"); c.remove("Renderer","LastRecovery"); if(!c.save(pp.config)){ Msg("Could not save","The settings file could not be written.",MB_ICONWARNING); return; }
    g_renderMode=1; RefreshOptionButtons(); RefreshHome(); Msg("DXVK is ready","DXVK will be used the next time the game starts. To check it, look at 'Graphics engine' on the Home page after the game has run.");
}
// ------------------------------------------------------------------ chrome drawing
static int TB(){ return S(38); }
static COLORREF Mix(COLORREF a,COLORREF b,double t){ return RGB((int)(GetRValue(a)*(1-t)+GetRValue(b)*t),(int)(GetGValue(a)*(1-t)+GetGValue(b)*t),(int)(GetBValue(a)*(1-t)+GetBValue(b)*t)); }
static void VGrad(HDC dc,const RECT& r,COLORREF top,COLORREF bot){
    TRIVERTEX v[2]={{r.left,r.top,(COLOR16)(GetRValue(top)<<8),(COLOR16)(GetGValue(top)<<8),(COLOR16)(GetBValue(top)<<8),0},{r.right,r.bottom,(COLOR16)(GetRValue(bot)<<8),(COLOR16)(GetGValue(bot)<<8),(COLOR16)(GetBValue(bot)<<8),0}};
    GRADIENT_RECT g{0,1}; GradientFill(dc,v,2,&g,1,GRADIENT_FILL_RECT_V);
}
static void Fill(HDC dc,const RECT& r,COLORREF c){ HBRUSH b=CreateSolidBrush(c); FillRect(dc,&r,b); DeleteObject(b); }
static void RoundPanel(HDC dc,RECT r,COLORREF top,COLORREF bot,COLORREF border,int rad=0){
    if(!rad) rad=S(14); HRGN rg=CreateRoundRectRgn(r.left,r.top,r.right+1,r.bottom+1,rad,rad); SelectClipRgn(dc,rg); VGrad(dc,r,top,bot); SelectClipRgn(dc,nullptr);
    HBRUSH bb=CreateSolidBrush(border); FrameRgn(dc,rg,bb,1,1); DeleteObject(bb); DeleteObject(rg);
}
// Action button: dark rounded face with a visible border. primary = accent fill; outline = accent border (key buttons and hover).
static void Chrome(HDC dc,RECT r,bool pressed,bool selected,bool disabled,bool primary=false,bool outline=false){
    bool hi=selected||primary; COLORREF base=hi?T().accent:T().panelLo; COLORREF top=Mix(base,RGB(255,255,255),hi?0.14:0.08), bot=Mix(base,RGB(0,0,0),hi?0.10:0.14);
    if(pressed){ top=Mix(top,RGB(0,0,0),0.22); bot=Mix(bot,RGB(0,0,0),0.22); } if(disabled){ top=Mix(top,T().bg,0.65); bot=Mix(bot,T().bg,0.65); }
    RoundPanel(dc,r,top,bot,hi?Mix(T().accent,RGB(255,255,255),0.35):(outline?T().accent:T().border),S(12));
}
static void DrawIconKind(HDC dc,int k,int cx,int cy,int sz,COLORREF c){
    int h=sz/2; HPEN pen=CreatePen(PS_SOLID,std::max(1,S(2)),c); HGDIOBJ op=SelectObject(dc,pen), ob=SelectObject(dc,GetStockObject(NULL_BRUSH));
    switch(k){
    case PG_HOME: { POINT roof[3]={{cx-h,cy},{cx,cy-h},{cx+h,cy}}; Polyline(dc,roof,3); Rectangle(dc,cx-h+S(3),cy,cx+h-S(3),cy+h); Rectangle(dc,cx-S(3),cy+S(3),cx+S(3),cy+h); break; }
    case PG_ADDONS: Rectangle(dc,cx-h,cy-h+S(4),cx+h-S(4),cy+h); Ellipse(dc,cx+h-S(9),cy-h,cx+h+S(1),cy-h+S(10)); break;
    case PG_PERF: Ellipse(dc,cx-h,cy-h,cx+h,cy+h); MoveToEx(dc,cx,cy,nullptr); LineTo(dc,cx+h*2/3,cy-h*2/3); break;
    case PG_MEM: Rectangle(dc,cx-h+S(3),cy-h+S(3),cx+h-S(3),cy+h-S(3)); for(int i=-1;i<=1;i++){ MoveToEx(dc,cx+i*S(5),cy-h,nullptr); LineTo(dc,cx+i*S(5),cy-h+S(3)); MoveToEx(dc,cx+i*S(5),cy+h-S(3),nullptr); LineTo(dc,cx+i*S(5),cy+h); } break;
    case PG_OPTIONS: for(int i=-1;i<=1;i++){ int y=cy+i*S(6); MoveToEx(dc,cx-h,y,nullptr); LineTo(dc,cx+h,y); int kx=cx+(i==0?-S(3):(i<0?S(4):-S(5))); Ellipse(dc,kx-S(2),y-S(2),kx+S(3),y+S(3)); } break;
    case PG_BACKUPS: RoundRect(dc,cx-h,cy-h,cx+h,cy-h/3,S(4),S(4)); RoundRect(dc,cx-h,cy-h/3+S(2),cx+h,cy+h/3+S(2),S(4),S(4)); RoundRect(dc,cx-h,cy+h/3+S(4),cx+h,cy+h,S(4),S(4)); break;
    case PG_SETTINGS: Ellipse(dc,cx-h*2/3,cy-h*2/3,cx+h*2/3,cy+h*2/3); for(int i=0;i<8;i++){ double a=i*3.14159265/4; MoveToEx(dc,cx+(int)(std::cos(a)*h*0.8),cy+(int)(std::sin(a)*h*0.8),nullptr); LineTo(dc,cx+(int)(std::cos(a)*h),cy+(int)(std::sin(a)*h)); } break;
    case PG_LOUNGE: { Ellipse(dc,cx-h,cy-h,cx+h,cy+h); SelectObject(dc,g_fBold); SetTextColor(dc,c); SetBkMode(dc,TRANSPARENT); RECT q={cx-h,cy-h,cx+h,cy+h}; DrawTextW(dc,L"D",1,&q,DT_CENTER|DT_VCENTER|DT_SINGLELINE); break; }
    case PG_SOGEKING: { Ellipse(dc,cx-h,cy-h,cx+h,cy+h); SelectObject(dc,g_fBold); SetTextColor(dc,c); SetBkMode(dc,TRANSPARENT); RECT q={cx-h,cy-h,cx+h,cy+h}; DrawTextW(dc,L"S",1,&q,DT_CENTER|DT_VCENTER|DT_SINGLELINE); break; }
    case PG_HELP: { Ellipse(dc,cx-h,cy-h,cx+h,cy+h); SelectObject(dc,g_fBold); SetTextColor(dc,c); SetBkMode(dc,TRANSPARENT); RECT q={cx-h,cy-h,cx+h,cy+h}; DrawTextW(dc,L"?",1,&q,DT_CENTER|DT_VCENTER|DT_SINGLELINE); break; }
    }
    SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(pen);
}
static void DrawMemCard(DRAWITEMSTRUCT* d){
    HDC dc=d->hDC; RECT r=d->rcItem; Fill(dc,r,T().listAlt); SetBkMode(dc,TRANSPARENT);
    RECT tb=r; tb.bottom=tb.top+S(36); VGrad(dc,tb,Mix(T().accent,RGB(255,255,255),0.10),Mix(T().accent,T().bg,0.35)); SelectObject(dc,g_fHead); SetTextColor(dc,T().accentText); RECT tt=tb; tt.left+=S(16); DrawTextW(dc,L"Large Address Aware   (the 4 GB setting)",-1,&tt,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    std::wstring st=g_laaState==1?L"Status:  ON  -  the game may use up to 4096 MB of memory space.":(g_laaState==0?L"Status:  OFF  -  the game is limited to 2048 MB. Use 'Enable 4 GB Flag' below to turn it on (a backup is made first).":L"Status:  unknown  -  choose your game on the Home page first.");
    RECT sr={r.left+S(16),tb.bottom+S(8),r.right-S(16),tb.bottom+S(34)}; SelectObject(dc,g_fBold); SetTextColor(dc,g_laaState==1?T().ok:(g_laaState==0?T().warn:T().dim)); DrawTextW(dc,st.c_str(),-1,&sr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    int limit=g_laaState==1?4096:2048; ULONGLONG ws=g_samples.empty()?0:(g_samples.back().privateBytes?g_samples.back().privateBytes:g_samples.back().workingSetBytes); double used=(double)ws/1048576.0;
    RECT bar={r.left+S(16),sr.bottom+S(8),r.right-S(16),sr.bottom+S(26)}; Fill(dc,bar,T().sidebar);
    if(ws>0){ double f=std::min(1.0,used/limit); RECT fl=bar; fl.right=bar.left+(int)((bar.right-bar.left)*f); COLORREF fc=T().accent; if(limit==4096){ auto lv=commitLevel(used); fc=lv==CommitLevel::Good?T().ok:(lv==CommitLevel::Caution?T().warn:T().danger); } Fill(dc,fl,fc); }
    HBRUSH fr=CreateSolidBrush(T().border); FrameRect(dc,&bar,fr); DeleteObject(fr);
    wchar_t buf[220]; if(ws>0) swprintf(buf,220,L"Game memory committed right now: %.0f MB   (limit %d MB, %.0f%% used)",used,limit,100.0*used/limit); else lstrcpyW(buf,L"Press 'Start Monitoring' on the Performance page while the game runs to see live memory here.");
    RECT lr={r.left+S(16),bar.bottom+S(4),r.right-S(16),r.bottom-S(2)}; SelectObject(dc,g_fSmall); SetTextColor(dc,T().dim); { std::wstring full=buf; if(ws>0&&limit==4096) full+=L"   -   "+W(commitLevelText(commitLevel(used))); DrawTextW(dc,full.c_str(),-1,&lr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); }
}
static void DrawHero(DRAWITEMSTRUCT* d){
    HDC dc=d->hDC; RECT r=d->rcItem; Fill(dc,r,T().bg); RoundPanel(dc,r,Mix(T().panelHi,T().accent,0.10),Mix(T().panelLo,T().bg,0.30),T().frame,S(16)); SetBkMode(dc,TRANSPARENT);
    int pad=S(20); RECT kr={r.left+pad,r.top+S(12),r.right-pad,r.top+S(30)}; SelectObject(dc,g_fSmall); SetTextColor(dc,T().header); std::wstring k=W(g_home.kicker); for(auto& c:k) c=(wchar_t)towupper(c); DrawTextW(dc,k.c_str(),-1,&kr,DT_LEFT|DT_SINGLELINE);
    RECT tr={r.left+pad,r.top+S(30),r.right-pad,r.top+S(64)}; SelectObject(dc,g_fTitle); SetTextColor(dc,T().text); DrawTextW(dc,W(g_home.title).c_str(),-1,&tr,DT_LEFT|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
    RECT dr={r.left+pad,r.top+S(62),r.right-pad,r.bottom-S(8)}; SelectObject(dc,g_fBody); SetTextColor(dc,T().dim); DrawTextW(dc,W(g_home.desc).c_str(),-1,&dr,DT_LEFT|DT_WORDBREAK|DT_END_ELLIPSIS);
}
// ---- Home page: cards (steps, "where is my game folder", more information). Scrolls with the mouse wheel.
static int g_homeTotal=0;
static void PillDraw(HDC dc,int x,int y,const std::wstring& t,COLORREF c){
    SelectObject(dc,g_fSmall); SIZE sz{}; GetTextExtentPoint32W(dc,t.c_str(),(int)t.size(),&sz); RECT r={x,y,x+sz.cx+S(20),y+sz.cy+S(4)};
    HPEN p=CreatePen(PS_SOLID,1,c); HGDIOBJ op=SelectObject(dc,p),ob=SelectObject(dc,GetStockObject(NULL_BRUSH)); RoundRect(dc,r.left,r.top,r.right,r.bottom,r.bottom-r.top,r.bottom-r.top); SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(p);
    SetTextColor(dc,c); DrawTextW(dc,t.c_str(),-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
}
static int TextH(HDC dc,const std::wstring& t,int w,HFONT f){ RECT q={0,0,std::max(10,w),0}; SelectObject(dc,f); DrawTextW(dc,t.c_str(),-1,&q,DT_CALCRECT|DT_WORDBREAK); return (int)(q.bottom-q.top); }
static int PaintHome(HDC dc,int vw,int scroll,bool draw){
    int y=-scroll, gap=S(10), pad=S(14); SetBkMode(dc,TRANSPARENT);
    for(int i=0;i<3;i++){
        auto& st=g_home.steps[i]; int numW=S(28), left=pad+numW+S(12); std::wstring ds=W(st.desc), ti=W(st.title); int dh=TextH(dc,ds,vw-left-pad,g_fBody), th=S(22); int h=std::max(S(64),pad*2+th+dh+S(2));
        if(draw){
            RECT r={0,y,vw,y+h}; RoundPanel(dc,r,Mix(T().panelLo,RGB(255,255,255),0.04),Mix(T().panelLo,T().bg,0.30),T().border);
            RECT nc={pad,y+pad,pad+numW,y+pad+numW}; HBRUSH nb=CreateSolidBrush(T().panelHi); HPEN np=CreatePen(PS_SOLID,1,st.kind==0?T().ok:T().border); HGDIOBJ op=SelectObject(dc,np),ob=SelectObject(dc,nb); Ellipse(dc,nc.left,nc.top,nc.right,nc.bottom); SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(np); DeleteObject(nb);
            SelectObject(dc,g_fBold); SetTextColor(dc,st.kind==0?T().ok:T().text); wchar_t num[2]={(wchar_t)(L'1'+i),0}; DrawTextW(dc,st.kind==0?L"\u2713":num,-1,&nc,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            RECT tr={left,y+pad,vw-pad,y+pad+th}; SetTextColor(dc,T().text); DrawTextW(dc,ti.c_str(),-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE); SIZE ts{}; GetTextExtentPoint32W(dc,ti.c_str(),(int)ti.size(),&ts);
            COLORREF pc=st.kind==0?T().ok:(st.kind==1?T().accent:(st.kind==3?T().warn:T().dim)); PillDraw(dc,left+ts.cx+S(12),y+pad+S(1),W(st.pill),pc);
            SelectObject(dc,g_fBody); SetTextColor(dc,T().dim); RECT dr={left,y+pad+th+S(2),vw-pad,y+h-S(4)}; DrawTextW(dc,ds.c_str(),-1,&dr,DT_LEFT|DT_WORDBREAK);
        }
        y+=h+gap;
    }
    { std::wstring body=L"1.   Open Steam and go to your Library.\n2.   Right-click the game, then choose Manage, then Browse local files.\n3.   A folder opens. Copy its address from the bar at the top, or press \"Search a Folder for My Game\" and choose that folder.";
      int hh=S(42), bh=g_helpOpen?TextH(dc,body,vw-pad*2,g_fBody)+pad:0, h=hh+bh; RECT r={0,y,vw,y+h}; if(draw){ g_helpRect=r; RoundPanel(dc,r,Mix(T().panelLo,RGB(255,255,255),0.04),Mix(T().panelLo,T().bg,0.30),g_helpOpen?T().accent:T().border);
        SelectObject(dc,g_fBold); SetTextColor(dc,T().accent); RECT tr={pad,y,vw-pad-S(24),y+hh}; DrawTextW(dc,L"Where can I find my game folder?",-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
        HPEN cp=CreatePen(PS_SOLID,S(2),T().accent); HGDIOBJ op=SelectObject(dc,cp); int cx=vw-pad-S(8), cy=y+hh/2; if(g_helpOpen){ MoveToEx(dc,cx-S(5),cy+S(2),nullptr); LineTo(dc,cx,cy-S(3)); LineTo(dc,cx+S(5),cy+S(2)); } else { MoveToEx(dc,cx-S(5),cy-S(3),nullptr); LineTo(dc,cx,cy+S(2)); LineTo(dc,cx+S(5),cy-S(3)); } SelectObject(dc,op); DeleteObject(cp);
        if(g_helpOpen){ SelectObject(dc,g_fBody); SetTextColor(dc,T().text); RECT br={pad,y+hh,vw-pad,y+h}; DrawTextW(dc,body.c_str(),-1,&br,DT_LEFT|DT_WORDBREAK); } }
      y+=h+gap; }
    { int colW=(vw-pad*2-S(10))/2; int rows=((int)g_home.chips.size()+1)/2; std::vector<int> rh(rows,S(50));
      for(int i=0;i<(int)g_home.chips.size();i++){ int h=S(24)+TextH(dc,W(g_home.chips[i].second),colW-S(20),g_fBody); rh[i/2]=std::max(rh[i/2],h+S(8)); }
      int total=S(34)+pad; for(int v:rh) total+=v+S(8); RECT r={0,y,vw,y+total};
      if(draw){ RoundPanel(dc,r,Mix(T().panelLo,RGB(255,255,255),0.04),Mix(T().panelLo,T().bg,0.30),T().border); SelectObject(dc,g_fBold); SetTextColor(dc,T().header); RECT tr={pad,y+S(8),vw-pad,y+S(32)}; DrawTextW(dc,L"More information",-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
        int cy=y+S(36); for(int row=0;row<rows;row++){ for(int c=0;c<2;c++){ int i=row*2+c; if(i>=(int)g_home.chips.size()) break; RECT cr={pad+c*(colW+S(10)),cy,pad+c*(colW+S(10))+colW,cy+rh[row]}; RoundPanel(dc,cr,T().sidebar,T().sidebar,T().border,S(10));
            SelectObject(dc,g_fSmall); SetTextColor(dc,T().header); std::wstring lb=W(g_home.chips[i].first); for(auto& ch:lb) ch=(wchar_t)towupper(ch); RECT lr={cr.left+S(10),cr.top+S(5),cr.right-S(10),cr.top+S(22)}; DrawTextW(dc,lb.c_str(),-1,&lr,DT_LEFT|DT_SINGLELINE|DT_END_ELLIPSIS);
            SelectObject(dc,g_fBody); SetTextColor(dc,T().text); RECT vr={cr.left+S(10),cr.top+S(22),cr.right-S(10),cr.bottom-S(2)}; DrawTextW(dc,W(g_home.chips[i].second).c_str(),-1,&vr,DT_LEFT|DT_WORDBREAK); }
          cy+=rh[row]+S(8); } }
      y+=total+gap; }
    return y+scroll;
}
static LRESULT CALLBACK HomeViewProc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEWHEEL: { RECT rc; GetClientRect(h,&rc); int maxS=std::max(0,g_homeTotal-(int)rc.bottom); g_homeScroll=std::clamp(g_homeScroll-GET_WHEEL_DELTA_WPARAM(w)/2,0,maxS); InvalidateRect(h,nullptr,FALSE); return 0; }
    case WM_LBUTTONDOWN: { POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)}; if(PtInRect(&g_helpRect,pt)){ g_helpOpen=!g_helpOpen; InvalidateRect(h,nullptr,FALSE); } return 0; }
    case WM_SIZE: InvalidateRect(h,nullptr,FALSE); return 0;
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); RECT rc; GetClientRect(h,&rc); HDC mem=CreateCompatibleDC(dc); HBITMAP bm=CreateCompatibleBitmap(dc,rc.right,rc.bottom); HGDIOBJ ob=SelectObject(mem,bm);
        Fill(mem,rc,T().bg); int vw=rc.right-S(10); g_homeTotal=PaintHome(mem,vw,0,false); g_homeScroll=std::clamp(g_homeScroll,0,std::max(0,g_homeTotal-(int)rc.bottom)); PaintHome(mem,vw,g_homeScroll,true);
        if(g_homeTotal>rc.bottom){ int th=std::max(S(30),(int)((double)rc.bottom*rc.bottom/g_homeTotal)); int ty=(int)((double)g_homeScroll*(rc.bottom-th)/std::max(1,g_homeTotal-(int)rc.bottom)); RECT tr={rc.right-S(5),ty,rc.right-S(1),ty+th}; RoundPanel(mem,tr,T().border,T().border,T().border,S(4)); }
        BitBlt(dc,0,0,rc.right,rc.bottom,mem,0,0,SRCCOPY); SelectObject(mem,ob); DeleteObject(bm); DeleteDC(mem); EndPaint(h,&ps); return 0; }
    }
    return DefWindowProcW(h,m,w,l);
}
// ---- dropdown popup (100% solid background, full-contrast text)
static bool FontExists(const wchar_t* face);
struct DDState { std::vector<std::wstring> items; int sel=-1, hot=-1, id=0; };
static DDState g_dd; static HWND g_ddWnd=nullptr; enum { WM_APP_DD=WM_APP+2 };
static LRESULT CALLBACK DDProc(HWND h,UINT m,WPARAM w,LPARAM l){
    int ih=S(32), pd=S(5);
    switch(m){
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); RECT rc; GetClientRect(h,&rc); Fill(dc,rc,Mix(T().panelLo,T().bg,0.35)); SetBkMode(dc,TRANSPARENT);
        for(int i=0;i<(int)g_dd.items.size();i++){ RECT ir={pd,pd+i*ih,rc.right-pd,pd+(i+1)*ih}; bool hot=i==g_dd.hot, sel=i==g_dd.sel; if(hot) RoundPanel(dc,ir,T().accent,T().accent,T().accent,S(8));
            SelectObject(dc,sel?g_fBold:g_fBody); SetTextColor(dc,hot?T().accentText:(sel?T().header:T().text)); RECT tr=ir; tr.left+=S(12); DrawTextW(dc,g_dd.items[i].c_str(),-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE); }
        HBRUSH fb=CreateSolidBrush(T().frame); FrameRect(dc,&rc,fb); DeleteObject(fb); EndPaint(h,&ps); return 0; }
    case WM_MOUSEMOVE: { int i=(GET_Y_LPARAM(l)-pd)/ih; if(GET_Y_LPARAM(l)<pd||i<0||i>=(int)g_dd.items.size()) i=-1; if(i!=g_dd.hot){ g_dd.hot=i; InvalidateRect(h,nullptr,FALSE); } return 0; }
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: { POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)}; RECT rc; GetClientRect(h,&rc);
        if(!PtInRect(&rc,pt)){ if(m==WM_LBUTTONDOWN) DestroyWindow(h); return 0; }
        if(m==WM_LBUTTONUP){ int i=(pt.y-pd)/ih; if(pt.y>=pd&&i>=0&&i<(int)g_dd.items.size()){ int id=g_dd.id; DestroyWindow(h); PostMessageW(g_hwnd,WM_APP_DD,(WPARAM)id,(LPARAM)i); } }
        return 0; }
    case WM_KEYDOWN: if(w==VK_ESCAPE) DestroyWindow(h); return 0;
    case WM_DESTROY: ReleaseCapture(); g_ddWnd=nullptr; return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
static void OpenDropdown(int id){
    if(g_ddWnd){ DestroyWindow(g_ddWnd); g_ddWnd=nullptr; }
    DDState d; d.id=id;
    switch(id){
    case C_RES: for(auto& r:kRes) d.items.push_back(r.label); d.sel=ResIndex(); break;
    case C_MSAA: d.items={L"Off",L"2x",L"4x",L"8x",L"16x"}; for(int k=0;k<5;k++) if(kMsaa[k]==g_opt.msaa) d.sel=k; break;
    case C_SHADOW: d.items={L"Game default",L"512",L"1024",L"2048",L"4096",L"8192"}; for(int k=0;k<6;k++) if(kShadow[k]==g_opt.shadow) d.sel=k; break;
    case C_SUMMARY: d.items={L"Every 5 seconds",L"Every 10 seconds",L"Every 30 seconds",L"Every 60 seconds"}; for(int k=0;k<4;k++) if(kSummary[k]==g_summarySecs) d.sel=k; break;
    case C_LOGLEVEL: for(int k=0;k<4;k++) d.items.push_back(W(kLogNames[k])); d.sel=g_logLevel; break;
    case C_THEME: for(int k=0;k<kThemeCount;k++) d.items.push_back(kThemes[k].name); d.sel=g_theme; break;
    case C_FONT: for(int k=0;k<5;k++) d.items.push_back(std::wstring(kFontNames[k])+(FontExists(kFontNames[k])?L"":L"   (not installed)")); d.sel=g_fontIdx; break;
    case C_RENDERER: d.items={L"Windows Direct3D 9 (default)",L"DXVK (Vulkan)"}; d.sel=g_renderMode; break;
    case C_FSIZE: for(int k=0;k<4;k++) d.items.push_back(kSizeNames[k]); d.sel=g_sizeIdx; break;
    case O_FULLSCREEN: d.items={L"Off",L"On"}; d.sel=g_opt.fullscreen?1:0; break;
    case O_VOICEJP: case H_VOICE: d.items={L"Game default (English)",L"Japanese"}; d.sel=g_opt.voiceJP?1:0; break;
    case O_DECIDE: d.items={L"Normal",L"Swapped"}; d.sel=g_opt.decideReverse?1:0; break;
    case O_FPS: d.items={L"Off",L"On"}; d.sel=g_fpsOverlay?1:0; break;
    case O_TRIPLE: d.items={L"Off",L"On"}; d.sel=g_triple?1:0; break;
    case O_ANISO: d.items={L"Game default",L"2x",L"4x",L"8x",L"16x"}; d.sel=g_anisoIdx; break;
    case O_MIPBIAS: d.items={L"Game default",L"Sharper",L"Sharpest",L"Softer"}; d.sel=g_mipIdx; break;
    case O_VSYNC: d.items={L"Game default",L"Off",L"On"}; d.sel=g_vsyncIdx; break;
    case O_FPSCAP: d.items.push_back(L"Uncapped (no limit)"); for(int k=1;k<15;k++) d.items.push_back(std::to_wstring(kCap[k])+L" FPS"); d.sel=g_capIdx; break;
    case O_DISPMODE: d.items={L"Game default",L"Borderless window",L"Borderless fullscreen"}; d.sel=g_dispModeIdx; break;
    case O_MONITOR: { d.items.push_back(L"Game default"); int nm=std::max(1,std::min(4,GetSystemMetrics(SM_CMONITORS))); for(int k=1;k<=nm;k++) d.items.push_back(L"Monitor "+std::to_wstring(k)); d.sel=std::min(g_monitorIdx,(int)d.items.size()-1); } break;
    case O_REFRESH: d.items.push_back(L"Game default"); for(int k=1;k<8;k++) d.items.push_back(std::to_wstring(kRefresh[k])+L" Hz"); d.sel=g_refreshIdx; break;
    case O_MAPSIZE: d.items={L"Game default",L"Adjustable (coming soon)"}; d.sel=0; break;
    case O_LOUNGE_WHO: d.items={L"Poneglyph",L"Sogeking",L"Both side by side"}; d.sel=g_loungeWho; break;
    case O_LOUNGE_LEARN: d.items={L"Off",L"On (I confirm)"}; d.sel=g_loungeLearn?1:0; break;
    case O_LOUNGE_NET: d.items={L"Off",L"On"}; d.sel=g_internetOn?1:0; break;
    case O_UPDATE: d.items={L"Choose an action",L"Check for updates now",L"Open the update page"}; d.sel=0; break;
    case O_PLAYHZ: { d.items.push_back(L"Game default (no change)"); g_hzList.clear(); DEVMODEW cur{}; cur.dmSize=sizeof cur;
            if(EnumDisplaySettingsW(nullptr,ENUM_CURRENT_SETTINGS,&cur)){ DEVMODEW dm{}; dm.dmSize=sizeof dm;
                for(DWORD mi=0;EnumDisplaySettingsW(nullptr,mi,&dm);mi++){ if(dm.dmPelsWidth!=cur.dmPelsWidth||dm.dmPelsHeight!=cur.dmPelsHeight||dm.dmBitsPerPel!=cur.dmBitsPerPel||dm.dmDisplayFrequency<24) continue; int f=(int)dm.dmDisplayFrequency; if(std::find(g_hzList.begin(),g_hzList.end(),f)==g_hzList.end()) g_hzList.push_back(f); } }
            std::sort(g_hzList.begin(),g_hzList.end()); if(g_playHz>0&&std::find(g_hzList.begin(),g_hzList.end(),g_playHz)==g_hzList.end()) g_hzList.push_back(g_playHz);
            d.sel=0; for(size_t k=0;k<g_hzList.size();k++){ d.items.push_back(std::to_wstring(g_hzList[k])+L" Hz"); if(g_hzList[k]==g_playHz) d.sel=(int)k+1; } } break;
    case T_ENABLED: case T_LOADADDONS: case T_FRAMESTATS: case T_BOLD: case T_WELCOME: case T_TRAY: case T_EXPLAIN: d.items={L"Off",L"On"}; d.sel=g_toggle[id]?1:0; break;
    default: return; }
    HWND btn=GetDlgItem(g_hwnd,id); if(!btn) return; g_dd=d; RECT br; GetWindowRect(btn,&br); int w=std::max((int)(br.right-br.left),S(220)), hgt=(int)d.items.size()*S(32)+S(10), x=br.left, y=br.bottom+S(4);
    MONITORINFO mi{sizeof mi}; GetMonitorInfoW(MonitorFromWindow(btn,MONITOR_DEFAULTTONEAREST),&mi); if(y+hgt>mi.rcWork.bottom) y=br.top-hgt-S(4); if(x+w>mi.rcWork.right) x=mi.rcWork.right-w;
    g_ddWnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,L"PGDropdown",L"",WS_POPUP,x,y,w,hgt,g_hwnd,nullptr,g_inst,nullptr); if(!g_ddWnd) return;
    ShowWindow(g_ddWnd,SW_SHOWNOACTIVATE); SetCapture(g_ddWnd);
}
static void ApplyFonts(); static void ApplyTheme(); static void ShowPage(int p);
static void OnDropdownPick(int id,int i){
    switch(id){
    case C_RES: if(i>=0&&i<6){ g_opt.width=kRes[i].w; g_opt.height=kRes[i].h; } RefreshOptionButtons(); break;
    case C_MSAA: if(i>=0&&i<5) g_opt.msaa=kMsaa[i]; RefreshOptionButtons(); break;
    case C_SHADOW: if(i>=0&&i<6) g_opt.shadow=kShadow[i]; RefreshOptionButtons(); break;
    case C_SUMMARY: if(i>=0&&i<4) g_summarySecs=kSummary[i]; RefreshSettingButtons(); break;
    case C_LOGLEVEL: if(i>=0&&i<4) g_logLevel=i; RefreshSettingButtons(); break;
    case C_THEME: if(i>=0&&i<kThemeCount){ g_theme=i; SaveManagerSettings(); ApplyTheme(); } break;
    case C_FONT: if(i>=0&&i<5){ g_fontIdx=i; SaveManagerSettings(); ApplyFonts(); RefreshSettingButtons(); ShowPage(g_page); RedrawWindow(g_hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN); } break;
    case C_RENDERER: if(i>=0&&i<2) ApplyRenderer(i); break;
    case C_FSIZE: if(i>=0&&i<4){ g_sizeIdx=i; SaveManagerSettings(); ApplyFonts(); RefreshSettingButtons(); ShowPage(g_page); RedrawWindow(g_hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN); } break;
    case O_FULLSCREEN: g_opt.fullscreen=(i==1); RefreshOptionButtons(); break;
    case O_VOICEJP: g_opt.voiceJP=(i==1); RefreshOptionButtons(); break;
    case O_DECIDE: g_opt.decideReverse=(i==1); RefreshOptionButtons(); break;
    case H_VOICE: if(!launchOptionsSupported(g_prof[g_cur].id)) break; g_opt.voiceJP=(i==1); if(SaveOptions(true)) SetStatus(g_opt.voiceJP?"Voice set to Japanese. It applies the next time you press 'Play the Game'. (Needs Japanese audio in your copy.)":"Voice set to English. It applies the next time you press 'Play the Game'."); RefreshOptionButtons(); break;
    case O_FPS: case O_TRIPLE: case O_DISPMODE: case O_MONITOR: case O_REFRESH: case O_ANISO: case O_MIPBIAS: case O_VSYNC: case O_FPSCAP:
        if(!haveExe()){ Msg("Choose the game first","Select this game first (Home, Find My Game)."); break; }
        if(id==O_FPS){ g_fpsOverlay=(i==1); IniFile fc; fc.load(curPaths().config); fc.setBool("Diagnostics","FpsOverlay",g_fpsOverlay); if(!fc.save(curPaths().config)) Msg("Could not save","The settings file could not be written."); WriteDxvkConf(); }
        else if(id==O_TRIPLE||id==O_DISPMODE||id==O_MONITOR||id==O_REFRESH){ if(id==O_TRIPLE) g_triple=(i==1); else if(id==O_DISPMODE) g_dispModeIdx=i; else if(id==O_MONITOR) g_monitorIdx=i; else g_refreshIdx=i; SaveDisplayTweaks(); }
        else { if(id==O_ANISO) g_anisoIdx=i; else if(id==O_MIPBIAS) g_mipIdx=i; else if(id==O_VSYNC) g_vsyncIdx=i; else g_capIdx=i; SaveGraphicsTweaks(); }
        RefreshOptionButtons(); ShowOptionsText(); SetStatus("Saved. It applies the next time you press Play."); break;
    case O_LOUNGE_WHO: g_loungeWho=std::clamp(i,0,2); SaveManagerSettings(); RefreshLoungeButtons(); break;
    case O_UPDATE: if(i==1) CheckForUpdate(); else if(i==2) ShellExecuteW(g_hwnd,L"open",L"https://github.com/VenomXGaming123X/Poneglyph/actions",nullptr,nullptr,SW_SHOWNORMAL); break;
    case O_LOUNGE_NET: g_internetOn=(i==1); SaveManagerSettings(); RefreshLoungeButtons(); LoungeAppend(g_internetOn?"Internet is ON. Nothing is fetched or sent until you ask for it, and the Internet is never used while a game is running.\n\n":"Internet is OFF. Poneglyph makes no network connection.\n\n"); break;
    case O_LOUNGE_LEARN: g_loungeLearn=(i==1); SaveManagerSettings(); RefreshLoungeButtons(); LoungeAppend(g_loungeLearn?"Learning is ON: verified questions and answers are kept (with names, paths and secrets removed) so the Brain can learn from them. Nothing is sent anywhere.\n\n":"Learning is OFF: nothing from this chat is kept.\n\n"); break;
    case O_PLAYHZ: if(!haveExe()){ Msg("Choose the game first","Select this game first (Home, Find My Game)."); break; } g_playHz=(i>=1&&i<=(int)g_hzList.size())?g_hzList[(size_t)i-1]:0; SaveDisplayTweaks(); RefreshOptionButtons(); ShowOptionsText(); SetStatus(g_playHz?("Saved. While you play, Poneglyph switches your screen to "+std::to_string(g_playHz)+" Hz and puts it back when the game closes."):"Saved. Your screen refresh rate is left alone."); break;
    case O_MAPSIZE: if(i==1) Msg("Map size (coming soon)","An adjustable map size for Final Fantasy XIII and Final Fantasy XIII-2 is planned. It is not active yet."); break;
    case T_ENABLED: case T_LOADADDONS: case T_FRAMESTATS: g_toggle[id]=(i==1); RefreshSettingButtons(); break;
    case T_BOLD: g_bold=(i==1); g_toggle[T_BOLD]=g_bold; SaveManagerSettings(); ApplyFonts(); ShowPage(g_page); RedrawWindow(g_hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN); RefreshSettingButtons(); break;
    case T_TRAY: g_trayOpt=(i==1); g_toggle[T_TRAY]=g_trayOpt; SaveManagerSettings(); RefreshSettingButtons(); break;
    case T_EXPLAIN: g_explainOpt=(i==1); g_toggle[T_EXPLAIN]=g_explainOpt; SaveManagerSettings(); RefreshSettingButtons(); break;
    case T_WELCOME: g_welcome=(i==1); g_toggle[T_WELCOME]=g_welcome; SaveManagerSettings(); RefreshSettingButtons(); break;
    }
}
// ---- welcome note: 5 seconds, OK button, closes by itself. One Piece-style sunset (original drawing, no official artwork).
static void PickFace(wchar_t* out,std::initializer_list<const wchar_t*> c,const wchar_t* fallback);
static ULONGLONG g_welcomeStart=0; static HWND g_welcomeWnd=nullptr; static RECT g_okRect{};
static void PaintWelcome(HDC dc,RECT rc,double elapsed){
    int vw=rc.right, skyH=S(250); SetBkMode(dc,TRANSPARENT);
    RECT s1={0,0,vw,skyH/3}, s2={0,skyH/3,vw,skyH*2/3}, s3={0,skyH*2/3,vw,skyH}; VGrad(dc,s1,RGB(27,47,107),RGB(106,74,165)); VGrad(dc,s2,RGB(106,74,165),RGB(255,138,92)); VGrad(dc,s3,RGB(255,138,92),RGB(255,211,122));
    int cx=vw/2, cy=skyH-S(70); for(int i=12;i>=0;i--){ int r=S(40)+i*S(8); COLORREF c=Mix(RGB(255,211,122),RGB(255,138,92),i/12.0); HBRUSH b=CreateSolidBrush(c); HPEN pn=CreatePen(PS_NULL,0,0); HGDIOBJ ob=SelectObject(dc,b),op=SelectObject(dc,pn); if(i<11) Ellipse(dc,cx-r,cy-r,cx+r,cy+r); SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(b); DeleteObject(pn); }
    { HBRUSH b=CreateSolidBrush(RGB(255,236,160)); HPEN pn=CreatePen(PS_NULL,0,0); HGDIOBJ ob=SelectObject(dc,b),op=SelectObject(dc,pn); Ellipse(dc,cx-S(62),cy-S(62),cx+S(62),cy+S(62)); SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(b); DeleteObject(pn); }
    RECT sea={0,skyH-S(62),vw,skyH}; VGrad(dc,sea,RGB(20,74,125),RGB(10,42,82));
    { std::vector<POINT> pts; for(int x=0;x<=vw;x+=S(6)) pts.push_back({x,skyH-S(64)+(int)(std::sin((x+elapsed*160.0)/S(22))*S(5))}); pts.push_back({vw,skyH-S(40)}); pts.push_back({0,skyH-S(40)}); HBRUSH b=CreateSolidBrush(RGB(28,106,168)); HPEN pn=CreatePen(PS_NULL,0,0); HGDIOBJ ob=SelectObject(dc,b),op=SelectObject(dc,pn); Polygon(dc,pts.data(),(int)pts.size()); SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(b); DeleteObject(pn); }
    { int bob=(int)(std::sin(elapsed*2.2)*S(5)), hx=cx, hy=S(70)+bob; HPEN pn=CreatePen(PS_NULL,0,0); HGDIOBJ op=SelectObject(dc,pn);
      HBRUSH brim=CreateSolidBrush(RGB(233,196,106)); HGDIOBJ ob=SelectObject(dc,brim); Ellipse(dc,hx-S(76),hy+S(10),hx+S(76),hy+S(52)); SelectObject(dc,ob); DeleteObject(brim);
      HBRUSH dome=CreateSolidBrush(RGB(244,215,138)); ob=SelectObject(dc,dome); Chord(dc,hx-S(46),hy-S(36),hx+S(46),hy+S(48),hx+S(46),hy+S(12),hx-S(46),hy+S(12)); SelectObject(dc,ob); DeleteObject(dome);
      HBRUSH band=CreateSolidBrush(RGB(193,39,45)); ob=SelectObject(dc,band); RECT bd={hx-S(45),hy+S(4),hx+S(45),hy+S(16)}; FillRect(dc,&bd,band); SelectObject(dc,ob); DeleteObject(band); SelectObject(dc,op); DeleteObject(pn); }
    { RECT fl={vw-S(70),S(16),vw-S(18),S(68)}; RoundPanel(dc,fl,RGB(17,17,17),RGB(17,17,17),RGB(60,60,60),S(8)); HBRUSH b=CreateSolidBrush(RGB(255,255,255)); HPEN pn=CreatePen(PS_SOLID,S(3),RGB(255,255,255)); HGDIOBJ ob=SelectObject(dc,b),op=SelectObject(dc,pn); int fx=(fl.left+fl.right)/2, fy=(fl.top+fl.bottom)/2-S(2); Ellipse(dc,fx-S(10),fy-S(11),fx+S(10),fy+S(9)); MoveToEx(dc,fl.left+S(8),fl.bottom-S(10),nullptr); LineTo(dc,fl.right-S(8),fl.bottom-S(22)); MoveToEx(dc,fl.left+S(8),fl.bottom-S(22),nullptr); LineTo(dc,fl.right-S(8),fl.bottom-S(10)); SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(b); DeleteObject(pn); }
    RECT body={0,skyH,vw,rc.bottom}; VGrad(dc,body,RGB(255,247,226),RGB(255,233,184));
    wchar_t jfont[LF_FACESIZE]; PickFace(jfont,{L"Yu Gothic UI",L"Meiryo UI",L"MS UI Gothic"},L"Segoe UI");
    auto mk=[&](const wchar_t* face,int pt,int wt){ return CreateFontW(-MulDiv(pt,g_dpi,72),0,0,0,wt,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,face); };
    HFONT fj=mk(jfont,28,FW_BOLD), fr=mk(g_faceHead,18,FW_BOLD), ft=mk(g_faceBody,12,FW_NORMAL);
    const wchar_t* jp=L"\u4E45\u3057\u3076\u308A\u3060\u306A\u2026 \u9EA6\u308F\u3089"; RECT jr={0,skyH+S(12),vw,skyH+S(60)}; HGDIOBJ of=SelectObject(dc,fj); RECT js=jr; OffsetRect(&js,S(2),S(2)); SetTextColor(dc,RGB(255,224,138)); DrawTextW(dc,jp,-1,&js,DT_CENTER|DT_SINGLELINE|DT_VCENTER); SetTextColor(dc,RGB(179,38,30)); DrawTextW(dc,jp,-1,&jr,DT_CENTER|DT_SINGLELINE|DT_VCENTER);
    SelectObject(dc,fr); SetTextColor(dc,RGB(58,34,5)); RECT rr={0,skyH+S(60),vw,skyH+S(92)}; DrawTextW(dc,L"Hisashiburi dana\u2026 Mugiwara",-1,&rr,DT_CENTER|DT_SINGLELINE|DT_VCENTER);
    SelectObject(dc,ft); SetTextColor(dc,RGB(122,83,32)); RECT tr={0,skyH+S(92),vw,skyH+S(118)}; DrawTextW(dc,L"\u201CIt\u2019s been a while\u2026 Straw Hat.\u201D",-1,&tr,DT_CENTER|DT_SINGLELINE|DT_VCENTER); SelectObject(dc,of); DeleteObject(fj); DeleteObject(fr); DeleteObject(ft);
    double left=std::max(0.0,5.0-elapsed); int rx=cx-S(110), ry=rc.bottom-S(60), rr2=S(20); HPEN bg=CreatePen(PS_SOLID,S(5),RGB(232,201,138)); HGDIOBJ op=SelectObject(dc,bg); HGDIOBJ ob=SelectObject(dc,GetStockObject(NULL_BRUSH)); Ellipse(dc,rx-rr2,ry-rr2,rx+rr2,ry+rr2); SelectObject(dc,op); DeleteObject(bg);
    if(left>0.02){ HPEN fg=CreatePen(PS_SOLID,S(5),RGB(179,38,30)); op=SelectObject(dc,fg); SetArcDirection(dc,AD_CLOCKWISE); double f=left/5.0, th=2*3.14159265*f; int ex=rx+(int)(std::sin(th)*rr2), ey=ry-(int)(std::cos(th)*rr2); if(f>0.995) Ellipse(dc,rx-rr2,ry-rr2,rx+rr2,ry+rr2); else Arc(dc,rx-rr2,ry-rr2,rx+rr2,ry+rr2,rx,ry-rr2,ex,ey); SelectObject(dc,op); DeleteObject(fg); }
    SelectObject(dc,ob); HFONT fn=mk(g_faceBody,12,FW_BOLD); of=SelectObject(dc,fn); SetTextColor(dc,RGB(179,38,30)); wchar_t nb[8]; swprintf(nb,8,L"%d",(int)std::ceil(left)); RECT nr={rx-rr2,ry-rr2,rx+rr2,ry+rr2}; DrawTextW(dc,nb,-1,&nr,DT_CENTER|DT_VCENTER|DT_SINGLELINE); SelectObject(dc,of); DeleteObject(fn);
    g_okRect={cx-S(40),ry-S(20),cx+S(120),ry+S(20)}; RoundPanel(dc,g_okRect,RGB(205,50,42),RGB(160,28,22),RGB(125,24,18),S(12)); HFONT fo=mk(g_faceBody,13,FW_BOLD); of=SelectObject(dc,fo); SetTextColor(dc,RGB(255,255,255)); DrawTextW(dc,L"OK",-1,&g_okRect,DT_CENTER|DT_VCENTER|DT_SINGLELINE); SelectObject(dc,of); DeleteObject(fo);
}
static LRESULT CALLBACK WelcomeProc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_ERASEBKGND: return 1;
    case WM_TIMER: { double el=(double)(GetTickCount64()-g_welcomeStart)/1000.0; if(el>=5.0){ DestroyWindow(h); return 0; } InvalidateRect(h,nullptr,FALSE); return 0; }
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); RECT rc; GetClientRect(h,&rc); HDC mem=CreateCompatibleDC(dc); HBITMAP bm=CreateCompatibleBitmap(dc,rc.right,rc.bottom); HGDIOBJ ob=SelectObject(mem,bm);
        PaintWelcome(mem,rc,(double)(GetTickCount64()-g_welcomeStart)/1000.0); HBRUSH fb=CreateSolidBrush(RGB(255,224,138)); FrameRect(mem,&rc,fb); RECT in=rc; InflateRect(&in,-1,-1); FrameRect(mem,&in,fb); DeleteObject(fb);
        BitBlt(dc,0,0,rc.right,rc.bottom,mem,0,0,SRCCOPY); SelectObject(mem,ob); DeleteObject(bm); DeleteDC(mem); EndPaint(h,&ps); return 0; }
    case WM_LBUTTONDOWN: { POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)}; if(PtInRect(&g_okRect,pt)) DestroyWindow(h); return 0; }
    case WM_KEYDOWN: if(w==VK_RETURN||w==VK_ESCAPE||w==VK_SPACE) DestroyWindow(h); return 0;
    case WM_DESTROY: KillTimer(h,1); g_welcomeWnd=nullptr; return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
static void ShowWelcome(){
    if(g_welcomeWnd) return; int w=S(640), hgt=S(430); RECT pr; GetWindowRect(g_hwnd,&pr); int x=pr.left+((pr.right-pr.left)-w)/2, y=pr.top+((pr.bottom-pr.top)-hgt)/2;
    g_welcomeStart=GetTickCount64(); g_welcomeWnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,L"PGWelcome",L"Poneglyph",WS_POPUP,x,y,w,hgt,g_hwnd,nullptr,g_inst,nullptr); if(!g_welcomeWnd) return;
    HRGN rg=CreateRoundRectRgn(0,0,w+1,hgt+1,S(26),S(26)); SetWindowRgn(g_welcomeWnd,rg,TRUE); ShowWindow(g_welcomeWnd,SW_SHOW); SetForegroundWindow(g_welcomeWnd); SetFocus(g_welcomeWnd); SetTimer(g_welcomeWnd,1,50,nullptr);
}
// ---- window caption (our own title bar so the theme reaches the border and the three buttons)
static RECT CapBtn(int i,const RECT& rc){ int w=S(46); RECT r={rc.right-w*(3-i),0,rc.right-w*(2-i),TB()}; return r; }
static void PaintCaption(HDC dc,const RECT& rc){
    RECT cb={0,0,rc.right,TB()}; VGrad(dc,cb,T().panelHi,T().panelLo); HPEN fp=CreatePen(PS_SOLID,1,T().frame); HGDIOBJ op=SelectObject(dc,fp); MoveToEx(dc,0,TB()-1,nullptr); LineTo(dc,rc.right,TB()-1); SelectObject(dc,op); DeleteObject(fp);
    HICON ic=(HICON)SendMessageW(g_hwnd,WM_GETICON,ICON_SMALL,0); if(ic) DrawIconEx(dc,S(12),(TB()-S(16))/2,ic,S(16),S(16),0,nullptr,DI_NORMAL);
    SetBkMode(dc,TRANSPARENT); SelectObject(dc,g_fSmall); SetTextColor(dc,T().dim); RECT tr={S(36),0,rc.right-S(150),TB()}; DrawTextW(dc,L"Poneglyph Mod Loader",-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    const int codes[3]={HTMINBUTTON,HTMAXBUTTON,HTCLOSE};
    for(int i=0;i<3;i++){ RECT b=CapBtn(i,rc); bool hot=g_capHover==codes[i]; COLORREF glyph=T().text;
        if(hot){ Fill(dc,b,i==2?T().danger:Mix(T().panelHi,T().accent,0.30)); glyph=i==2?RGB(255,255,255):T().accent; }
        HPEN gp=CreatePen(PS_SOLID,std::max(1,S(1)+S(1)/2),glyph); HGDIOBJ o2=SelectObject(dc,gp),ob=SelectObject(dc,GetStockObject(NULL_BRUSH)); int cx=(b.left+b.right)/2, cy=(b.top+b.bottom)/2, q=S(6);
        if(i==0){ MoveToEx(dc,cx-q,cy,nullptr); LineTo(dc,cx+q,cy); }
        else if(i==1){ if(IsZoomed(g_hwnd)){ Rectangle(dc,cx-q+S(2),cy-q,cx+q,cy+q-S(2)); Rectangle(dc,cx-q,cy-q+S(2),cx+q-S(2),cy+q); } else Rectangle(dc,cx-q,cy-q,cx+q,cy+q); }
        else { MoveToEx(dc,cx-q,cy-q,nullptr); LineTo(dc,cx+q,cy+q); MoveToEx(dc,cx+q,cy-q,nullptr); LineTo(dc,cx-q,cy+q); }
        SelectObject(dc,o2); SelectObject(dc,ob); DeleteObject(gp); }
}
// ---- hover tracking for every custom button (nav items, tabs, buttons): the text lights up in the theme colour
static LRESULT CALLBACK BtnProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_MOUSEMOVE){ int id=GetDlgCtrlID(h); if(g_hover!=id){ int old=g_hover; g_hover=id; TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,h,0}; TrackMouseEvent(&t); InvalidateRect(h,nullptr,FALSE); { RECT cr; GetClientRect(g_hwnd,&cr); RECT ib={S(10),cr.bottom-S(134),S(206),cr.bottom-S(10)}; InvalidateRect(g_hwnd,&ib,FALSE); } if(old){ if(HWND oh=GetDlgItem(g_hwnd,old)) InvalidateRect(oh,nullptr,FALSE); } } }
    else if(m==WM_MOUSELEAVE){ int id=GetDlgCtrlID(h); if(g_hover==id) g_hover=0; InvalidateRect(h,nullptr,FALSE); { RECT cr; GetClientRect(g_hwnd,&cr); RECT ib={S(10),cr.bottom-S(134),S(206),cr.bottom-S(10)}; InvalidateRect(g_hwnd,&ib,FALSE); } }
    else if(m==WM_NCDESTROY) RemoveWindowSubclass(h,BtnProc,2);
    return DefSubclassProc(h,m,w,l);
}
static bool IsDropdownId(int id){
    switch(id){ case C_RENDERER: case C_RES: case C_MSAA: case C_SHADOW: case C_SUMMARY: case C_LOGLEVEL: case C_THEME: case C_FONT: case C_FSIZE:
    case O_FULLSCREEN: case O_VOICEJP: case O_DECIDE: case O_FPS: case O_ANISO: case O_VSYNC: case O_FPSCAP: case O_MAPSIZE: case O_DISPMODE: case O_MONITOR: case O_REFRESH: case O_TRIPLE: case O_MIPBIAS: case O_PLAYHZ:
    case T_ENABLED: case T_LOADADDONS: case T_FRAMESTATS: case T_BOLD: case T_WELCOME: case T_TRAY: case T_EXPLAIN: case H_VOICE: case O_LOUNGE_WHO: case O_LOUNGE_LEARN: case O_LOUNGE_NET: case O_UPDATE: return true; }
    return false; }
static void DrawOwner(DRAWITEMSTRUCT* d){
    int id=(int)d->CtlID; HDC dc=d->hDC; RECT r=d->rcItem; if(id==ID_MEMCARD){ DrawMemCard(d); return; } if(id==ID_HERO){ DrawHero(d); return; }
    if(id==ID_QUICKPLAY){ bool pr=(d->itemState&ODS_SELECTED)!=0, ho=(g_hover==id); Fill(dc,r,T().sidebar); COLORREF a=Mix(T().accent,RGB(255,255,255),ho?0.20:0.08), b=Mix(T().accent,RGB(0,0,0),pr?0.30:0.12);
        RoundPanel(dc,r,a,b,Mix(T().accent,RGB(255,255,255),0.40),S(14)); SetBkMode(dc,TRANSPARENT); int cx=r.left+S(34), cy=(r.top+r.bottom)/2, t=S(9); POINT tri[3]={{cx-t/2,cy-t},{cx-t/2,cy+t},{cx+t,cy}};
        HBRUSH tbr=CreateSolidBrush(T().accentText); HPEN tp=CreatePen(PS_NULL,0,0); HGDIOBJ ob=SelectObject(dc,tbr),op=SelectObject(dc,tp); Polygon(dc,tri,3); SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(tbr); DeleteObject(tp);
        RECT tr=r; tr.left+=S(58); SelectObject(dc,g_fTitle); SetTextColor(dc,T().accentText); DrawTextW(dc,L"Play",-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE); return; }

    bool pressed=(d->itemState&ODS_SELECTED)!=0, dis=(d->itemState&ODS_DISABLED)!=0, hot=(id==g_hover); wchar_t txt[160]; GetWindowTextW(d->hwndItem,txt,160);
    bool isDD=IsDropdownId(id); bool nav=id>=ID_NAV&&id<ID_NAV+PG_COUNT, tab=id>=ID_PROFILE&&id<ID_PROFILE+3, tog=g_toggle.count(id)>0&&!isDD; SetBkMode(dc,TRANSPARENT);
    if(id>=H_SEC1&&id<=H_SEC4){ Fill(dc,r,T().bg); SelectObject(dc,g_fBold); SetTextColor(dc,T().accent); RECT htr=r; htr.left+=S(2); DrawTextW(dc,txt,-1,&htr,DT_LEFT|DT_VCENTER|DT_SINGLELINE); SIZE sz{}; GetTextExtentPoint32W(dc,txt,(int)wcslen(txt),&sz);
        HPEN lp=CreatePen(PS_SOLID,1,T().border); HGDIOBJ op2=SelectObject(dc,lp); int ly=(r.top+r.bottom)/2; MoveToEx(dc,r.left+S(2)+sz.cx+S(12),ly,nullptr); LineTo(dc,r.right-S(2),ly); SelectObject(dc,op2); DeleteObject(lp); return; }
    if(tog){ Fill(dc,r,T().bg); RECT bx={r.left+S(4),r.top+(r.bottom-r.top-S(22))/2,r.left+S(42),0}; bx.bottom=bx.top+S(22); bool on=g_toggle[id];
        HBRUSH bg=CreateSolidBrush(on?T().accent:T().sidebar); HPEN pen=CreatePen(PS_SOLID,1,on?T().accent:(hot?T().accent:T().border)); HGDIOBJ op=SelectObject(dc,pen),ob=SelectObject(dc,bg); RoundRect(dc,bx.left,bx.top,bx.right,bx.bottom,S(22),S(22)); SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(pen); DeleteObject(bg);
        int kn=S(16), kx=on?bx.right-kn-S(3):bx.left+S(3); HBRUSH kb=CreateSolidBrush(on?T().accentText:T().dim); HPEN kp=CreatePen(PS_NULL,0,0); op=SelectObject(dc,kp); ob=SelectObject(dc,kb); Ellipse(dc,kx,bx.top+S(3),kx+kn,bx.top+S(3)+kn); SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(kb); DeleteObject(kp);
        RECT tr=r; tr.left=bx.right+S(12); SelectObject(dc,g_fBody); SetTextColor(dc,hot?T().accent:T().text); DrawTextW(dc,txt,-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE); if(d->itemState&ODS_FOCUS){ RECT f=r; InflateRect(&f,-1,-1); DrawFocusRect(dc,&f); } return; }
    if(nav){ int idx=id-ID_NAV; bool sel=idx==g_page; Fill(dc,r,T().sidebar); if(sel||pressed) Chrome(dc,r,pressed&&!sel,sel,false); else if(hot) RoundPanel(dc,r,Mix(T().sidebar,T().accent,0.12),Mix(T().sidebar,T().accent,0.08),Mix(T().sidebar,T().accent,0.12),S(12));
        COLORREF ic=sel?T().accentText:(hot?T().accent:T().header); DrawIconKind(dc,idx,r.left+S(28),(r.top+r.bottom)/2,S(18),ic);
        RECT tr=r; tr.left+=S(54); SelectObject(dc,sel?g_fHead:g_fBody); SetTextColor(dc,sel?T().accentText:(hot?T().accent:T().text)); DrawTextW(dc,txt,-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE); return; }
    if(tab){ bool sel=(id-ID_PROFILE)==g_cur; Fill(dc,r,Mix(T().panelHi,T().panelLo,0.5)); COLORREF fill=sel?Mix(T().sidebar,T().accent,0.22):T().sidebar; HBRUSH fb=CreateSolidBrush(fill); HPEN bp=CreatePen(PS_SOLID,sel?std::max(2,S(2)):1,(sel||hot)?T().accent:T().border); HGDIOBJ op=SelectObject(dc,bp),ob=SelectObject(dc,fb);
        RoundRect(dc,r.left+1,r.top+1,r.right-1,r.bottom-1,S(12),S(12)); SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(bp); DeleteObject(fb);
        RECT tr=r; InflateRect(&tr,-S(8),-S(2)); SelectObject(dc,sel?g_fHead:g_fBody); SetTextColor(dc,sel?T().text:(hot?T().accent:T().dim));
        RECT calc=tr; DrawTextW(dc,txt,-1,&calc,DT_CALCRECT|DT_WORDBREAK|DT_CENTER); int hh=calc.bottom-calc.top; tr.top+=((tr.bottom-tr.top)-hh)/2; DrawTextW(dc,txt,-1,&tr,DT_CENTER|DT_WORDBREAK); return; }
    if(isDD){ Fill(dc,r,T().bg); bool open=(g_ddWnd&&g_dd.id==id); RoundPanel(dc,r,T().sidebar,T().sidebar,(hot||open)?T().accent:T().border,S(12)); RECT tr=r; tr.left+=S(14); tr.right-=S(34); SelectObject(dc,g_fBody); SetTextColor(dc,dis?T().dim:((hot||open)?T().accent:T().text)); DrawTextW(dc,txt,-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_END_ELLIPSIS);
        HPEN cp=CreatePen(PS_SOLID,S(2),(hot||open)?T().accent:T().dim); HGDIOBJ op=SelectObject(dc,cp); int cx=r.right-S(18), cy=(r.top+r.bottom)/2; MoveToEx(dc,cx-S(5),cy-S(2),nullptr); LineTo(dc,cx,cy+S(3)); LineTo(dc,cx+S(5),cy-S(2)); SelectObject(dc,op); DeleteObject(cp); return; }
    bool fillNext=(id==g_nextStep)||id==B_SAVE_SETTINGS||id==B_OPT_SAVE; bool key=(id==B_CHOOSE_EXE||id==B_LAUNCH||id==B_INSTALL_ENGINE);
    Fill(dc,r,T().bg); Chrome(dc,r,pressed,false,dis,fillNext,(key||hot)&&!fillNext);
    SelectObject(dc,(fillNext||key)?g_fHead:g_fBody); SetTextColor(dc,dis?T().dim:(fillNext?T().accentText:((key||hot)?T().accent:T().text))); RECT tr=r; InflateRect(&tr,-S(8),0);
    DrawTextW(dc,txt,-1,&tr,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); if(d->itemState&ODS_FOCUS){ RECT f=r; InflateRect(&f,-S(3),-S(3)); DrawFocusRect(dc,&f); }
}
static LRESULT CALLBACK HeaderProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_ERASEBKGND) return 1;
    if(m==WM_PAINT){ PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); RECT rc; GetClientRect(h,&rc); VGrad(dc,rc,T().panelHi,T().panelLo); SetBkMode(dc,TRANSPARENT); SelectObject(dc,g_fHead); SetTextColor(dc,T().header);
        int n=Header_GetItemCount(h); HPEN pen=CreatePen(PS_SOLID,1,T().border); HGDIOBJ op=SelectObject(dc,pen);
        for(int i=0;i<n;i++){ RECT ir; Header_GetItemRect(h,i,&ir); wchar_t buf[128]={0}; HDITEMW hi{}; hi.mask=HDI_TEXT; hi.pszText=buf; hi.cchTextMax=128; Header_GetItem(h,i,&hi); RECT tr=ir; tr.left+=S(8); tr.right-=S(4); DrawTextW(dc,buf,-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); MoveToEx(dc,ir.right-1,ir.top+2,nullptr); LineTo(dc,ir.right-1,ir.bottom-2); }
        SelectObject(dc,op); DeleteObject(pen); EndPaint(h,&ps); return 0; }
    if(m==WM_NCDESTROY) RemoveWindowSubclass(h,HeaderProc,1);
    return DefSubclassProc(h,m,w,l);
}
// ------------------------------------------------------------------ construction and layout
enum { ID_LIST_ADDONS=300, ID_LIST_BACKUPS=301, ID_EDIT=310 };
static HWND MakeBtn(int page,int id,const wchar_t* text){ HWND b=CreateWindowExW(0,L"BUTTON",text,WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)id,g_inst,nullptr); SetWindowSubclass(b,BtnProc,2,0); g_pages[page].buttons.push_back(b); return b; }
static HWND MakeRich(int id){ return CreateWindowExW(0,MSFTEDIT_CLASS,L"",WS_CHILD|WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|ES_NOHIDESEL,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)id,g_inst,nullptr); }
static void ThemeLists(){
    for(int pg:{PG_ADDONS,PG_BACKUPS}){ HWND lv=g_pages[pg].main; if(!lv) continue; ListView_SetBkColor(lv,T().listAlt); ListView_SetTextBkColor(lv,T().listAlt); ListView_SetTextColor(lv,T().text); }
}
static bool FontExists(const wchar_t* face){
    bool found=false; LOGFONTW lf{}; lf.lfCharSet=DEFAULT_CHARSET; lstrcpynW(lf.lfFaceName,face,LF_FACESIZE); HDC dc=GetDC(nullptr);
    EnumFontFamiliesExW(dc,&lf,[](const LOGFONTW*,const TEXTMETRICW*,DWORD,LPARAM p)->int{ *(bool*)p=true; return 0; },(LPARAM)&found,0); ReleaseDC(nullptr,dc); return found;
}
static void PickFace(wchar_t* out,std::initializer_list<const wchar_t*> c,const wchar_t* fallback){ for(auto f:c) if(FontExists(f)){ lstrcpyW(out,f); return; } lstrcpyW(out,fallback); }
static void LoadBundledFonts(){   // Google Fonts embedded in Poneglyph.exe (SIL Open Font License), or a Fonts folder next to it - loaded for this program only
    fs::path cache=appDataDir()/"Fonts"; static const char* kFiles[5]={"inter.ttf","exo2.ttf","rajdhani.ttf","chakrapetch.ttf","nunito.ttf"};
    for(int id=201;id<=205;id++){ int k=id-201;
        HRSRC r=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA); if(!r){ g_mlog.log(LogLevel::Info,"font %s: not inside this build",kFiles[k]); continue; }
        HGLOBAL g=LoadResource(nullptr,r); void* data=g?LockResource(g):nullptr; DWORD sz=SizeofResource(nullptr,r);
        if(!data||!sz){ g_mlog.log(LogLevel::Warn,"font %s: embedded data could not be read",kFiles[k]); continue; }
        DWORD n=0; SetLastError(0); HANDLE h=AddFontMemResourceEx(data,sz,nullptr,&n); DWORD err=h?0:GetLastError(); bool seen=h&&FontExists(kFontNames[k]); int viaFile=0;
        if(!seen){ fs::path fp=cache/kFiles[k]; if(writeFileAtomic(fp,std::string((const char*)data,sz))) viaFile=AddFontResourceExW(fp.c_str(),FR_PRIVATE,nullptr); }   // fallback: register a private copy from a file
        g_mlog.log(LogLevel::Info,"font %s: memory=%s (fonts %lu, error %lu), visible=%s, file fallback=%d",kFiles[k],h?"added":"refused",(unsigned long)n,(unsigned long)err,FontExists(kFontNames[k])?"yes":"no",viaFile); }
    std::error_code ec; fs::path d=exeDir()/"Fonts"; if(!fs::is_directory(d,ec)) return;
    for(auto& e:fs::directory_iterator(d,ec)){ auto ext=toLower(pathToUtf8(e.path().extension())); if(ext==".ttf"||ext==".otf") AddFontResourceExW(e.path().c_str(),FR_PRIVATE,nullptr); }
}
static void LogFontStatus(){ std::string t; for(int k=0;k<5;k++) t+=U(kFontNames[k])+(FontExists(kFontNames[k])?"=available ":"=NOT AVAILABLE "); g_mlog.log(LogLevel::Info,"fonts: %s",t.c_str()); }
static void ApplyFonts(){
    if(g_fBody){ DeleteObject(g_fBody); DeleteObject(g_fBold); DeleteObject(g_fTitle); DeleteObject(g_fSmall); DeleteObject(g_fText); DeleteObject(g_fMono); DeleteObject(g_fHead); }
    if(FontExists(kFontNames[g_fontIdx])){ lstrcpyW(g_faceBody,kFontNames[g_fontIdx]); } else PickFace(g_faceBody,{L"Segoe UI Variable Text",L"Segoe UI"},L"Tahoma");
    lstrcpyW(g_faceHead,g_faceBody); PickFace(g_faceMono,{L"Cascadia Mono",L"Cascadia Code",L"Consolas"},L"Courier New");
    double k=kSizeTenths[g_sizeIdx]/100.0; int wBody=g_bold?FW_SEMIBOLD:FW_NORMAL, wBold=g_bold?FW_EXTRABOLD:FW_SEMIBOLD;
    auto mk=[&](const wchar_t* face,int tenths,int wt){ return CreateFontW(-MulDiv((int)(tenths*k),g_dpi,720),0,0,0,wt,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,face); };
    g_fBody=mk(g_faceBody,100,wBody); g_fBold=mk(g_faceBody,100,wBold); g_fTitle=mk(g_faceHead,160,wBold); g_fHead=mk(g_faceHead,100,wBold); g_fSmall=mk(g_faceBody,90,wBody); g_fText=mk(g_faceBody,105,wBody); g_fMono=mk(g_faceMono,100,FW_NORMAL);
    EnumChildWindows(g_hwnd,[](HWND c,LPARAM)->BOOL{ SendMessageW(c,WM_SETFONT,(WPARAM)g_fBody,TRUE); return TRUE; },0);
    for(int pg:{PG_ADDONS,PG_BACKUPS}){ HWND lv=g_pages[pg].main; if(lv) SendMessageW(ListView_GetHeader(lv),WM_SETFONT,(WPARAM)g_fBold,TRUE); }
    SendMessageW(g_status,WM_SETFONT,(WPARAM)g_fSmall,TRUE);
}
static void ApplyTheme(){
    if(g_brBg){ DeleteObject(g_brBg); DeleteObject(g_brSide); DeleteObject(g_brEdit); } g_brBg=CreateSolidBrush(T().bg); g_brSide=CreateSolidBrush(T().sidebar); g_brEdit=CreateSolidBrush(T().listAlt);
    ThemeLists(); HICON ic=(HICON)LoadImageW(g_inst,MAKEINTRESOURCEW(g_theme==1?IDI_PG_PURPLE:IDI_PG_SILVER),IMAGE_ICON,0,0,LR_DEFAULTSIZE); if(ic) SendMessageW(g_hwnd,WM_SETICON,ICON_BIG,(LPARAM)ic);
    HICON sm=(HICON)LoadImageW(g_inst,MAKEINTRESOURCEW(g_theme==1?IDI_PG_PURPLE:IDI_PG_SILVER),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0); if(sm) SendMessageW(g_hwnd,WM_SETICON,ICON_SMALL,(LPARAM)sm);
    RefreshSettingButtons(); ShowPage(g_page); RedrawWindow(g_hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);
}
static std::string BrainKnowledgeText(){ return std::string("HELP\n\n")+kHelpText; }
static void ShowPage(int p){
    if(g_page==PG_LOUNGE&&p!=PG_LOUNGE) BrainUnload();
    g_page=p; if(g_loungeEdit) ShowWindow(g_loungeEdit,p==PG_LOUNGE?SW_SHOW:SW_HIDE); if(g_loungeSend) ShowWindow(g_loungeSend,p==PG_LOUNGE?SW_SHOW:SW_HIDE); if(g_loungeRight) ShowWindow(g_loungeRight,p==PG_LOUNGE?SW_SHOW:SW_HIDE); for(int i=0;i<PG_COUNT;i++){ int sh=i==p?SW_SHOW:SW_HIDE; for(HWND b:g_pages[i].buttons) ShowWindow(b,sh); if(g_pages[i].main) ShowWindow(g_pages[i].main,sh); if(g_pages[i].second) ShowWindow(g_pages[i].second,sh); if(g_pages[i].card) ShowWindow(g_pages[i].card,sh); }
    switch(p){ case PG_HOME: LoadOptionsFromProfile(); RefreshHome(); break; case PG_ADDONS: if(haveExe()&&g_scan.empty()) DoScan(); else FillAddonList(); UpdateAddonDetails(); break;
      case PG_PERF: if(!g_mon.on) SetMain(PG_PERF,"PERFORMANCE\n\nThis page watches how hard the game works your computer. It does this from OUTSIDE the game, once per second, and never touches the game.\n\n  Start Monitoring - begin watching (then play).\n  View Report - a summary you can send to whoever is helping you.\n  Export CSV - saves the numbers to a file.\n"); break;
      case PG_MEM: LaaCheck(); break; case PG_OPTIONS: LoadOptionsFromProfile(); ShowOptionsText(); break; case PG_BACKUPS: FillBackups(); break;
      case PG_SETTINGS: LoadSettingsFromProfile(); SetMain(PG_SETTINGS,"SETTINGS\n\nLook settings (theme, font, size, bold, welcome note) are for Poneglyph itself. The other settings are stored for each game in that game's .Poneglyph folder and apply the next time the game starts.\n\n  Poneglyph engine OFF - Poneglyph only passes the game's graphics straight to Windows. Nothing else runs.\n  Load add-ons OFF - no mods (.asi/.dll) are loaded.\n  Frame statistics - a tiny recorder writes one summary line every few seconds. OFF by default; there is no per-frame logging.\n  Hide in tray while playing - after you press Play, Poneglyph hides in the tray and uses no CPU, then shows itself again when the game ends. OFF by default.\n  Explain how the game ended - after the game closes, Poneglyph says in plain words how it ended and what Windows recorded. It never polls or samples while you play.\n\nPress Save Settings to keep your changes."); break;
      case PG_HELP: SetMain(PG_HELP,kHelpText); break; case PG_SOGEKING: SetMain(PG_SOGEKING,SogekingHome()); break; case PG_LOUNGE: LoadGhState(); RefreshLoungeButtons(); RenderLounge(); if(g_loungeEdit) SetFocus(g_loungeEdit); break; default: break; }
    for(int i=0;i<PG_COUNT;i++) if(HWND n=GetDlgItem(g_hwnd,ID_NAV+i)) InvalidateRect(n,nullptr,TRUE); InvalidateRect(g_hwnd,nullptr,FALSE);
}
static void Layout(){
    if(!g_hwnd) return; RECT rc; GetClientRect(g_hwnd,&rc); int tb=TB(), sw=S(216), sh=S(30), pad=S(18), tabBar=S(62);
    SetWindowPos(GetDlgItem(g_hwnd,ID_QUICKPLAY),nullptr,S(10),tb+S(76),sw-S(20),S(46),SWP_NOZORDER);
    int y=tb+S(132); for(int i=0;i<PG_COUNT;i++){ SetWindowPos(GetDlgItem(g_hwnd,ID_NAV+i),nullptr,S(10),y,sw-S(20),S(31),SWP_NOZORDER); y+=S(34); }
    int tabsX=sw+pad, gapT=S(10), tabW=(rc.right-tabsX-pad-2*gapT)/3, tabH=S(40); for(int i=0;i<3;i++) SetWindowPos(GetDlgItem(g_hwnd,ID_PROFILE+i),nullptr,tabsX+i*(tabW+gapT),tb+(tabBar-tabH)/2,tabW,tabH,SWP_NOZORDER);
    SetWindowPos(g_status,nullptr,sw+pad,rc.bottom-sh,rc.right-sw-pad-S(190),sh,SWP_NOZORDER); SetWindowPos(g_progress,nullptr,rc.right-S(180),rc.bottom-sh+S(8),S(164),S(14),SWP_NOZORDER);
    RECT c={sw+pad,tb+tabBar+pad,rc.right-pad,rc.bottom-sh-S(6)}; int gap=S(10), bh=S(40);
    for(int i=0;i<PG_COUNT;i++){ auto& pg=g_pages[i]; bool cols3=(i==PG_HOME||i==PG_OPTIONS||i==PG_SETTINGS); int bw=cols3?(c.right-c.left-2*gap)/3:S(236); int x=c.left,yy=c.top,col=0; int bh2=(i==PG_OPTIONS)?S(32):bh, gap2=(i==PG_OPTIONS)?S(6):gap;
        if(i==PG_HOME&&pg.card){ int hh=S(104); SetWindowPos(pg.card,nullptr,c.left,c.top,c.right-c.left,hh,SWP_NOZORDER); yy=c.top+hh+S(12); }
        for(HWND b:pg.buttons){ int bid2=GetDlgCtrlID(b); if(bid2>=H_SEC1&&bid2<=H_SEC4){ if(col>0) yy+=bh2+gap2; x=c.left; col=0; SetWindowPos(b,nullptr,c.left,yy,c.right-c.left,S(22),SWP_NOZORDER); yy+=S(22)+S(4); continue; } if(cols3?(col==3):(x+bw>c.right&&x>c.left)){ x=c.left; yy+=bh2+gap2; col=0; } SetWindowPos(b,nullptr,x,yy,bw,bh2,SWP_NOZORDER); x+=bw+gap; col++; }
        int top=yy+(pg.buttons.empty()?0:bh2+S(14)); int bottom=c.bottom;
        if(i!=PG_HOME&&pg.card){ int ch=S(150); SetWindowPos(pg.card,nullptr,c.left,top,c.right-c.left,ch,SWP_NOZORDER); top+=ch+S(12); }
        if(pg.main&&pg.second){ int split=top+(bottom-top)*58/100; SetWindowPos(pg.main,nullptr,c.left,top,c.right-c.left,split-top,SWP_NOZORDER); SetWindowPos(pg.second,nullptr,c.left,split+S(10),c.right-c.left,bottom-split-S(10),SWP_NOZORDER); }
        else if(pg.main){ int bot2=(i==PG_LOUNGE)?bottom-S(44):bottom; int wMain=(i==PG_LOUNGE)?((c.right-c.left)-S(8))/2:(c.right-c.left); SetWindowPos(pg.main,nullptr,c.left,top,wMain,std::max(S(40),bot2-top),SWP_NOZORDER);
            if(i==PG_LOUNGE&&g_loungeRight) SetWindowPos(g_loungeRight,nullptr,c.left+wMain+S(8),top,(c.right-c.left)-wMain-S(8),std::max(S(40),bot2-top),SWP_NOZORDER);
            if(i==PG_LOUNGE&&g_loungeEdit&&g_loungeSend){ int by=bottom-S(36); SetWindowPos(g_loungeEdit,nullptr,c.left,by,c.right-c.left-S(110),S(32),SWP_NOZORDER); SetWindowPos(g_loungeSend,nullptr,c.right-S(100),by,S(100),S(32),SWP_NOZORDER); } } }
    InvalidateRect(g_hwnd,nullptr,TRUE);
}
static void BuildUi(){
    g_status=CreateWindowExW(0,L"STATIC",L"Ready",WS_CHILD|WS_VISIBLE|SS_LEFTNOWORDWRAP|SS_CENTERIMAGE,0,0,10,10,g_hwnd,(HMENU)9001,g_inst,nullptr);
    g_progress=CreateWindowExW(0,PROGRESS_CLASSW,L"",WS_CHILD|PBS_MARQUEE,0,0,10,10,g_hwnd,(HMENU)9002,g_inst,nullptr); SetWindowTheme(g_progress,L"",L"");
    { HWND q=CreateWindowExW(0,L"BUTTON",L"Play",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)ID_QUICKPLAY,g_inst,nullptr); SetWindowSubclass(q,BtnProc,2,0); }
    for(int i=0;i<PG_COUNT;i++){ HWND n=CreateWindowExW(0,L"BUTTON",kPageNames[i],WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)(ID_NAV+i),g_inst,nullptr); SetWindowSubclass(n,BtnProc,2,0); }
    for(int i=0;i<3;i++){ HWND t=CreateWindowExW(0,L"BUTTON",W(gameInfo(g_prof[i].id)->displayName).c_str(),WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)(ID_PROFILE+i),g_inst,nullptr); SetWindowSubclass(t,BtnProc,2,0); }
    MakeBtn(PG_HOME,B_CHOOSE_EXE,L"Find My Game"); MakeBtn(PG_HOME,B_LAUNCH,L"Play the Game"); MakeBtn(PG_HOME,B_INSTALL_ENGINE,L"Install Poneglyph");
    MakeBtn(PG_HOME,B_SEARCH_DIR,L"Search a Folder for My Game"); MakeBtn(PG_HOME,B_OPEN_GAME,L"Open Game Folder"); MakeBtn(PG_HOME,B_REMOVE_ENGINE,L"Uninstall Poneglyph (Undo)"); MakeBtn(PG_HOME,H_VOICE,L"Voice: English");
    g_pages[PG_HOME].card=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|SS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)ID_HERO,g_inst,nullptr); g_pages[PG_HOME].main=CreateWindowExW(0,L"PGHomeView",L"",WS_CHILD|WS_CLIPSIBLINGS,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)ID_HOMEVIEW,g_inst,nullptr);
    MakeBtn(PG_ADDONS,B_SCAN,L"Scan Add-ons"); MakeBtn(PG_ADDONS,B_ENABLE,L"Enable"); MakeBtn(PG_ADDONS,B_DISABLE,L"Disable"); MakeBtn(PG_ADDONS,B_INSTALL_ZIP,L"Install ZIP..."); MakeBtn(PG_ADDONS,B_REMOVE_PKG,L"Remove Package"); MakeBtn(PG_ADDONS,B_OPEN_ADDONS,L"Open Add-ons Folder");
    g_pages[PG_ADDONS].main=MakeList(g_hwnd,ID_LIST_ADDONS,{{L"Add-on",S(230)},{L"Status",S(150)},{L"Order",S(60)},{L"Architecture",S(110)},{L"Size",S(80)},{L"Compatibility",S(260)},{L"Details",S(420)}}); g_pages[PG_ADDONS].second=MakeRich(ID_EDIT+1);
    MakeBtn(PG_PERF,B_MON_START,L"Start Monitoring"); MakeBtn(PG_PERF,B_MON_STOP,L"Stop Monitoring"); MakeBtn(PG_PERF,B_LAUNCH_MON,L"Launch + Monitor"); MakeBtn(PG_PERF,B_EXPORT_CSV,L"Export CSV"); MakeBtn(PG_PERF,B_REPORT,L"View Report"); MakeBtn(PG_PERF,B_SAVE_REPORT,L"Save Report"); MakeBtn(PG_PERF,B_COMPARE,L"Compare Frame Data..."); g_pages[PG_PERF].main=MakeRich(ID_EDIT+2);
    MakeBtn(PG_MEM,B_LAA_CHECK,L"Check Status"); MakeBtn(PG_MEM,B_LAA_ENABLE,L"Enable 4 GB Flag"); MakeBtn(PG_MEM,B_LAA_RESTORE,L"Restore Original"); g_pages[PG_MEM].card=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|SS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)ID_MEMCARD,g_inst,nullptr); g_pages[PG_MEM].main=MakeRich(ID_EDIT+3);
    EnableWindow(MakeBtn(PG_OPTIONS,H_SEC1,L"PICTURE AND DISPLAY"),FALSE); MakeBtn(PG_OPTIONS,C_RES,L"Resolution: Game default"); MakeBtn(PG_OPTIONS,O_DISPMODE,L"Window mode: Game default"); MakeBtn(PG_OPTIONS,O_MONITOR,L"Monitor: Game default"); MakeBtn(PG_OPTIONS,O_REFRESH,L"Refresh rate: Game default"); MakeBtn(PG_OPTIONS,O_VSYNC,L"VSync: Game default"); MakeBtn(PG_OPTIONS,O_FPSCAP,L"Frame limit: Uncapped"); MakeBtn(PG_OPTIONS,O_TRIPLE,L"Triple buffering: Off"); MakeBtn(PG_OPTIONS,O_PLAYHZ,L"Screen refresh while playing: Game default");
    EnableWindow(MakeBtn(PG_OPTIONS,H_SEC2,L"QUALITY"),FALSE); MakeBtn(PG_OPTIONS,C_MSAA,L"Anti-aliasing: Off"); MakeBtn(PG_OPTIONS,C_SHADOW,L"Shadow quality: Game default"); MakeBtn(PG_OPTIONS,O_ANISO,L"Anisotropic filtering: Game default"); MakeBtn(PG_OPTIONS,O_MIPBIAS,L"Texture sharpness: Game default");
    EnableWindow(MakeBtn(PG_OPTIONS,H_SEC3,L"GAME"),FALSE); MakeBtn(PG_OPTIONS,O_FULLSCREEN,L"Full screen: Off"); MakeBtn(PG_OPTIONS,O_VOICEJP,L"Voice: Game default"); MakeBtn(PG_OPTIONS,O_DECIDE,L"Confirm / Cancel: Normal");
    EnableWindow(MakeBtn(PG_OPTIONS,H_SEC4,L"ENGINE AND TOOLS"),FALSE); MakeBtn(PG_OPTIONS,C_RENDERER,L"Graphics engine: Windows (default)"); MakeBtn(PG_OPTIONS,O_FPS,L"Live FPS overlay: Off"); MakeBtn(PG_OPTIONS,O_MAPSIZE,L"Map size: Game default"); MakeBtn(PG_OPTIONS,B_OPT_SAVE,L"Save Game Options");                  g_pages[PG_OPTIONS].main=MakeRich(ID_EDIT+7);
    MakeBtn(PG_BACKUPS,B_BK_RESTORE,L"Restore Selected"); MakeBtn(PG_BACKUPS,B_BK_OPEN,L"Open Backups Folder"); g_pages[PG_BACKUPS].main=MakeList(g_hwnd,ID_LIST_BACKUPS,{{L"Backup file",S(520)},{L"Size",S(110)},{L"Type",S(220)}}); g_pages[PG_BACKUPS].second=MakeRich(ID_EDIT+4);
    MakeBtn(PG_SETTINGS,T_ENABLED,L"Poneglyph engine ON"); MakeBtn(PG_SETTINGS,T_LOADADDONS,L"Load add-ons"); MakeBtn(PG_SETTINGS,T_FRAMESTATS,L"Frame statistics (light)"); MakeBtn(PG_SETTINGS,T_BOLD,L"Bold text"); MakeBtn(PG_SETTINGS,T_WELCOME,L"Show welcome note"); MakeBtn(PG_SETTINGS,T_TRAY,L"Hide in tray while playing"); MakeBtn(PG_SETTINGS,T_EXPLAIN,L"Explain how the game ended"); MakeBtn(PG_SETTINGS,O_UPDATE,L"Updates: choose an action");
    MakeBtn(PG_SETTINGS,C_THEME,L"Theme"); MakeBtn(PG_SETTINGS,C_FONT,L"Font"); MakeBtn(PG_SETTINGS,C_FSIZE,L"Text size"); MakeBtn(PG_SETTINGS,C_SUMMARY,L"Summary every 10 s"); MakeBtn(PG_SETTINGS,C_LOGLEVEL,L"Log detail: Normal"); MakeBtn(PG_SETTINGS,B_SAVE_SETTINGS,L"Save Settings"); g_pages[PG_SETTINGS].main=MakeRich(ID_EDIT+5);
    MakeBtn(PG_HELP,B_README,L"Open Read_Me"); MakeBtn(PG_HELP,B_OPEN_LOGS,L"Open Logs Folder"); MakeBtn(PG_HELP,B_SUPPORT,L"Create Support Report"); g_pages[PG_HELP].main=MakeRich(ID_EDIT+6); MakeBtn(PG_SOGEKING,B_SOG_SCAN,L"Run Sogeking scan"); g_pages[PG_SOGEKING].main=MakeRich(ID_EDIT+8);
    MakeBtn(PG_LOUNGE,O_LOUNGE_WHO,L"Talk to: Poneglyph"); MakeBtn(PG_LOUNGE,O_LOUNGE_LEARN,L"Learning from my chats: Off"); MakeBtn(PG_LOUNGE,O_LOUNGE_NET,L"Internet: Off"); MakeBtn(PG_LOUNGE,B_LOUNGE_SIGNIN,L"Sign in with GitHub"); MakeBtn(PG_LOUNGE,B_LOUNGE_ATTACH,L"Attach file..."); MakeBtn(PG_LOUNGE,B_LOUNGE_CLEAR,L"Clear chat"); MakeBtn(PG_LOUNGE,B_LOUNGE_TRAIN,L"Train Brain Now"); g_pages[PG_LOUNGE].main=MakeRich(ID_EDIT+9); g_loungeRight=MakeRich(ID_EDIT+11); ShowWindow(g_loungeRight,SW_HIDE); DragAcceptFiles(g_hwnd,TRUE);
    g_loungeEdit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_TABSTOP|ES_AUTOHSCROLL,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)(ID_EDIT+10),g_inst,nullptr); SendMessageW(g_loungeEdit,WM_SETFONT,(WPARAM)g_fBody,TRUE); SetWindowSubclass(g_loungeEdit,LoungeEditProc,3,0);
    g_loungeSend=CreateWindowExW(0,L"BUTTON",L"Send",WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)B_LOUNGE_SEND,g_inst,nullptr); SetWindowSubclass(g_loungeSend,BtnProc,2,0);
    for(int i=0;i<PG_COUNT;i++){ for(HWND b:g_pages[i].buttons) ShowWindow(b,SW_HIDE); if(g_pages[i].main) ShowWindow(g_pages[i].main,SW_HIDE); if(g_pages[i].second) ShowWindow(g_pages[i].second,SW_HIDE); if(g_pages[i].card) ShowWindow(g_pages[i].card,SW_HIDE); }
    for(int pg:{PG_ADDONS,PG_BACKUPS}) SetWindowSubclass(ListView_GetHeader(g_pages[pg].main),HeaderProc,1,0);
    g_toggle[T_ENABLED]=true; g_toggle[T_LOADADDONS]=true; g_toggle[T_FRAMESTATS]=false; g_toggle[T_BOLD]=g_bold; g_toggle[T_WELCOME]=g_welcome; g_toggle[T_TRAY]=g_trayOpt; g_toggle[T_EXPLAIN]=g_explainOpt; g_toggle[O_FULLSCREEN]=false; g_toggle[O_VOICEJP]=false; g_toggle[O_DECIDE]=false;
}
static void OpenFolder(const fs::path& p){ std::error_code ec; fs::create_directories(p,ec); ShellExecuteW(g_hwnd,L"open",p.wstring().c_str(),nullptr,nullptr,SW_SHOW); }
static void SwitchProfile(int i){ g_cur=i; g_scan.clear(); g_samples.clear(); g_homeScroll=0; MonitorStop(); SaveManagerSettings(); ShowPage(g_page); for(int k=0;k<3;k++) InvalidateRect(GetDlgItem(g_hwnd,ID_PROFILE+k),nullptr,TRUE); }
static void OnCommand(int id){
    if(IsDropdownId(id)){ OpenDropdown(id); return; }
    if(id>=ID_NAV&&id<ID_NAV+PG_COUNT){ ShowPage(id-ID_NAV); return; } if(id>=ID_PROFILE&&id<ID_PROFILE+3){ SwitchProfile(id-ID_PROFILE); return; }
    switch(id){
    case ID_QUICKPLAY: { DWORD pid=LaunchGame(); if(pid) WatchStart(pid); } break;
    case B_CHOOSE_EXE: ChooseExe(); break; case B_SEARCH_DIR: SearchFolder(); break; case B_INSTALL_ENGINE: InstallEngine(); break; case B_REMOVE_ENGINE: RemoveEngine(); break;
    case B_LAUNCH: { DWORD pid=LaunchGame(); if(pid) WatchStart(pid); } break; case B_OPEN_GAME: if(haveExe()) OpenFolder(g_prof[g_cur].exe.parent_path()); break;
    case H_VOICE: if(!launchOptionsSupported(g_prof[g_cur].id)) break;
                  g_opt.voiceJP=!g_opt.voiceJP; if(SaveOptions(true)) SetStatus(g_opt.voiceJP?"Voice set to Japanese. It applies the next time you press 'Play the Game'. (Needs Japanese audio in your copy.)":"Voice set to English. It applies the next time you press 'Play the Game'."); RefreshOptionButtons(); break;
    case O_MIPBIAS: case O_ANISO: case O_VSYNC: case O_FPSCAP: if(!haveExe()){ Msg("Choose the game first","Select this game first (Home, Find My Game)."); break; } if(id==O_MIPBIAS) g_mipIdx=(g_mipIdx+1)%4; else if(id==O_ANISO) g_anisoIdx=(g_anisoIdx+1)%5; else if(id==O_VSYNC) g_vsyncIdx=(g_vsyncIdx+1)%3; else g_capIdx=(g_capIdx+1)%7; SaveGraphicsTweaks(); RefreshOptionButtons(); SetStatus("Saved. It applies the next time you press Play, with either graphics engine."); break;
    case O_DISPMODE: case O_MONITOR: case O_REFRESH: case O_TRIPLE: if(!haveExe()){ Msg("Choose the game first","Select this game first (Home, Find My Game)."); break; } if(id==O_DISPMODE) g_dispModeIdx=(g_dispModeIdx+1)%3; else if(id==O_MONITOR) g_monitorIdx=(g_monitorIdx+1)%5; else if(id==O_REFRESH) g_refreshIdx=(g_refreshIdx+1)%8; else g_triple=!g_triple; SaveDisplayTweaks(); RefreshOptionButtons(); SetStatus("Saved. It applies the next time you press Play. If the game does not stay up for 20 seconds, Poneglyph switches these back by itself."); break;
    case O_MAPSIZE: Msg("Map size (coming soon)","An adjustable map size for Final Fantasy XIII and Final Fantasy XIII-2 is planned. It is not active yet."); break;
    case B_SOG_SCAN: SogekingScan(); break;
    case IDOK: if(g_page==PG_LOUNGE&&GetFocus()==g_loungeEdit) LoungeSend(); break;
    case B_LOUNGE_SEND: LoungeSend(); break;
    case B_LOUNGE_ATTACH: LoungeChooseAttachment(); break;
    case B_LOUNGE_SIGNIN: LoungeSignIn(); break;
    case B_LOUNGE_CLEAR: g_chatL.clear(); g_chatR.clear(); RenderLounge(); SetStatus("Chat cleared."); break;
    case B_LOUNGE_TRAIN: LoungeTrain(); break;
    case O_FPS: if(!haveExe()){ Msg("Choose the game first","Select this game first (Home, Find My Game)."); break; } { g_fpsOverlay=!g_fpsOverlay; IniFile c; c.load(curPaths().config); c.setBool("Diagnostics","FpsOverlay",g_fpsOverlay); if(!c.save(curPaths().config)){ g_fpsOverlay=!g_fpsOverlay; Msg("Could not save","The settings file could not be written."); } RefreshOptionButtons(); SetStatus(g_fpsOverlay?"Live FPS overlay ON. It shows in the game the next time you press Play.":"Live FPS overlay OFF."); } break;
    case O_FULLSCREEN: g_opt.fullscreen=!g_opt.fullscreen; RefreshOptionButtons(); break; case O_VOICEJP: g_opt.voiceJP=!g_opt.voiceJP; RefreshOptionButtons(); break; case O_DECIDE: g_opt.decideReverse=!g_opt.decideReverse; RefreshOptionButtons(); break;
    case C_RENDERER: case C_RES: case C_MSAA: case C_SHADOW: case C_SUMMARY: case C_LOGLEVEL: case C_THEME: case C_FONT: case C_FSIZE: OpenDropdown(id); break;
    case B_OPT_SAVE: if(!launchOptionsSupported(g_prof[g_cur].id)){ Msg("Not available for this game","Lightning Returns does not read these start-up options."); break; } SaveOptions(false); break;
    case B_SCAN: DoScan(); break; case B_ENABLE: SetEnabledSel(true); break; case B_DISABLE: SetEnabledSel(false); break; case B_INSTALL_ZIP: InstallZip(); break; case B_REMOVE_PKG: RemovePkg(); break; case B_OPEN_ADDONS: if(haveExe()) OpenFolder(curPaths().addons); break;
    case B_MON_START: MonitorStart(); break; case B_MON_STOP: MonitorStop(); SetStatus("Monitoring stopped."); break; case B_LAUNCH_MON: MonitorStart(); if(LaunchGame()&&g_trayOpt) TrayHide(); break;
    case B_EXPORT_CSV: ExportCsv(); break; case B_REPORT: ShowReport(); break; case B_SAVE_REPORT: SaveReport(); break; case B_COMPARE: CompareFrames(); break;
    case B_LAA_CHECK: LaaCheck(); break; case B_LAA_ENABLE: LaaEnable(true); break; case B_LAA_RESTORE: LaaRestore(); break;
    case B_BK_RESTORE: RestoreSelectedBackup(); break; case B_BK_OPEN: if(haveExe()) OpenFolder(curPaths().backups); break;
    case T_ENABLED: case T_LOADADDONS: case T_FRAMESTATS: g_toggle[id]=!g_toggle[id]; for(HWND h:g_pages[PG_SETTINGS].buttons) InvalidateRect(h,nullptr,TRUE); break;
    case T_BOLD: g_bold=!g_bold; g_toggle[T_BOLD]=g_bold; SaveManagerSettings(); ApplyFonts(); ShowPage(g_page); RedrawWindow(g_hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN); break;
    case T_TRAY: g_trayOpt=!g_trayOpt; g_toggle[T_TRAY]=g_trayOpt; SaveManagerSettings(); InvalidateRect(GetDlgItem(g_hwnd,T_TRAY),nullptr,TRUE); break;
    case T_EXPLAIN: g_explainOpt=!g_explainOpt; g_toggle[T_EXPLAIN]=g_explainOpt; SaveManagerSettings(); InvalidateRect(GetDlgItem(g_hwnd,T_EXPLAIN),nullptr,TRUE); break;
    case T_WELCOME: g_welcome=!g_welcome; g_toggle[T_WELCOME]=g_welcome; SaveManagerSettings(); InvalidateRect(GetDlgItem(g_hwnd,T_WELCOME),nullptr,TRUE); break;
    case B_SAVE_SETTINGS: SaveSettings(); break;
    case B_README: { fs::path r=exeDir()/"Read_Me.txt"; ShellExecuteW(g_hwnd,L"open",r.wstring().c_str(),nullptr,nullptr,SW_SHOW); break; }
    case B_OPEN_LOGS: if(haveExe()) OpenFolder(curPaths().logs); else OpenFolder(appDataDir()); break; case B_SUPPORT: if(haveExe()) SaveReport(true); else Msg("Please do Step 1 first","Press 'Find My Game' on the Home page first."); break;
    }
}
static LRESULT OnNotify(LPARAM l){
    NMHDR* h=(NMHDR*)l; if(h->idFrom!=ID_LIST_ADDONS&&h->idFrom!=ID_LIST_BACKUPS) return 0;
    if(h->code==LVN_ITEMCHANGED&&h->idFrom==ID_LIST_ADDONS){ UpdateAddonDetails(); return 0; }
    if(h->code==NM_CUSTOMDRAW){ auto* cd=(NMLVCUSTOMDRAW*)l;
        if(cd->nmcd.dwDrawStage==CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
        if(cd->nmcd.dwDrawStage==CDDS_ITEMPREPAINT){ bool sel=ListView_GetItemState(h->hwndFrom,(int)cd->nmcd.dwItemSpec,LVIS_SELECTED)!=0; int row=(int)cd->nmcd.dwItemSpec;
            cd->clrText=T().text; cd->clrTextBk=sel?T().hot:(row%2?Mix(T().listAlt,T().panelLo,0.30):T().listAlt); if(sel){ cd->nmcd.uItemState&=~(CDIS_SELECTED|CDIS_FOCUS); cd->clrText=RGB(255,255,255); } return CDRF_NEWFONT; } }
    return 0;
}
static void FrameAround(HDC dc,HWND h,COLORREF c){ if(!h||!IsWindowVisible(h)) return; RECT r; GetWindowRect(h,&r); MapWindowPoints(nullptr,g_hwnd,(POINT*)&r,2); InflateRect(&r,1,1); HBRUSH b=CreateSolidBrush(c); FrameRect(dc,&r,b); DeleteObject(b); }
static void InfoFor(int id,std::wstring& title,std::wstring& body){
    static const wchar_t* names[PG_COUNT]={L"Home",L"Add-ons",L"Performance",L"Memory (4 GB)",L"Game Options",L"Backups",L"Settings",L"Help",L"Sogeking",L"Developers Lounge"};
    static const wchar_t* text[PG_COUNT]={
      L"Your starting point. It shows the next step, and the state of your game, mods and controller.",
      L"Your mods. Install a ZIP, switch mods on or off, and see which ones have a problem. Switching a mod off never deletes it.",
      L"Watches how hard the game works your computer while you play, from outside the game. It makes a report you can share.",
      L"Lets this older 32-bit game use up to 4 GB of memory instead of 2 GB, so it crashes less. A backup is made first and you can undo it.",
      L"Picture size, window or full screen, smoother edges, shadows, voice language, the graphics engine (Windows or DXVK) and the optional live FPS overlay. Used when you press Play.",
      L"Safe copies of game files that Poneglyph saved before changing anything. Restore them if something goes wrong.",
      L"How Poneglyph looks (theme, font, size) and how it behaves.",
      L"Quick answers, your log files, and a report you can send if you ever need help.",
      L"Your helper. It looks things over, points out problems and suggests fixes. It only reads: it never changes anything. Poneglyph and you decide.",
      L"Ask Poneglyph or Sogeking for exact, verified facts. Idle until you use it."};
    if(id==ID_QUICKPLAY){ title=L"Play"; body=L"Starts your game right now, using the Game Options you saved. You can press it from any page."; return; }
    bool navHover=(id>=ID_NAV&&id<ID_NAV+PG_COUNT); int idx=navHover?id-ID_NAV:g_page; title=navHover?std::wstring(names[idx]):std::wstring(L"You are here: ")+names[idx]; body=text[idx];
}
static void DrawInfoBox(HDC dc,const RECT& rc){
    RECT ib={S(10),rc.bottom-S(134),S(206),rc.bottom-S(10)}; RoundPanel(dc,ib,Mix(T().panelLo,T().bg,0.15),Mix(T().panelLo,T().bg,0.45),T().border,S(12)); std::wstring title,body; InfoFor(g_hover,title,body);
    SetBkMode(dc,TRANSPARENT); SelectObject(dc,g_fHead); SetTextColor(dc,T().header); RECT tr={ib.left+S(12),ib.top+S(8),ib.right-S(10),ib.top+S(30)}; DrawTextW(dc,title.c_str(),-1,&tr,DT_LEFT|DT_SINGLELINE|DT_END_ELLIPSIS);
    SelectObject(dc,g_fSmall); SetTextColor(dc,T().text); RECT br={ib.left+S(12),ib.top+S(32),ib.right-S(10),ib.bottom-S(6)}; DrawTextW(dc,body.c_str(),-1,&br,DT_LEFT|DT_WORDBREAK|DT_END_ELLIPSIS);
}
static void PaintMain(HDC dc,RECT rc){
    FillRect(dc,&rc,g_brBg); int tb=TB(), sw=S(216), tabBar=S(62);
    RECT side={0,tb,sw,rc.bottom}; VGrad(dc,side,T().sidebar,Mix(T().sidebar,T().bg,0.55));
    if(g_theme==2){ RECT glow={sw,tb,rc.right,tb+S(160)}; VGrad(dc,glow,Mix(T().bg,T().header,0.07),T().bg); }
    RECT tabs={sw,tb,rc.right,tb+tabBar}; VGrad(dc,tabs,T().panelHi,T().panelLo); HPEN fp=CreatePen(PS_SOLID,1,T().frame); HGDIOBJ op=SelectObject(dc,fp); MoveToEx(dc,sw,tb+tabBar,nullptr); LineTo(dc,rc.right,tb+tabBar); SelectObject(dc,op); DeleteObject(fp);
    HPEN p2=CreatePen(PS_SOLID,1,T().border); op=SelectObject(dc,p2); MoveToEx(dc,sw,tb,nullptr); LineTo(dc,sw,rc.bottom); SelectObject(dc,op); DeleteObject(p2);
    SetBkMode(dc,TRANSPARENT); SelectObject(dc,g_fTitle); SetTextColor(dc,T().text); RECT tr={S(20),tb+S(10),sw,tb+S(46)}; DrawTextW(dc,L"PONEGLYPH",-1,&tr,DT_LEFT|DT_SINGLELINE|DT_VCENTER);
    SelectObject(dc,g_fSmall); SetTextColor(dc,T().header); RECT sr={S(22),tb+S(46),sw,tb+S(68)}; DrawTextW(dc,L"Mod Loader   v" PG_MANAGER_VERSION,-1,&sr,DT_LEFT|DT_SINGLELINE);
    for(int i=0;i<PG_COUNT;i++){ if(i!=PG_HOME) FrameAround(dc,g_pages[i].main,T().border); FrameAround(dc,g_pages[i].second,T().border); if(i!=PG_HOME) FrameAround(dc,g_pages[i].card,T().border); }
    DrawInfoBox(dc,rc); PaintCaption(dc,rc);
    if(!IsZoomed(g_hwnd)){ HBRUSH fb=CreateSolidBrush(T().frame); FrameRect(dc,&rc,fb); DeleteObject(fb); }   // the bright outline of the whole window
}
static LRESULT CALLBACK WndProc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_CREATE: g_hwnd=h; g_dpi=GetDpiForWindow(h); BuildUi(); ApplyFonts(); ApplyTheme(); Layout(); ShowPage(PG_HOME); return 0;
    case WM_NCCALCSIZE: if(w){ if(IsZoomed(h)){ auto* p=(NCCALCSIZE_PARAMS*)l; int fx=GetSystemMetricsForDpi(SM_CXFRAME,g_dpi)+GetSystemMetricsForDpi(SM_CXPADDEDBORDER,g_dpi), fy=GetSystemMetricsForDpi(SM_CYFRAME,g_dpi)+GetSystemMetricsForDpi(SM_CXPADDEDBORDER,g_dpi); p->rgrc[0].left+=fx; p->rgrc[0].right-=fx; p->rgrc[0].top+=fy; p->rgrc[0].bottom-=fy; } return 0; } break;
    case WM_NCPAINT: return 0;
    case WM_NCACTIVATE: return DefWindowProcW(h,m,w,-1);
    case WM_NCHITTEST: { POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)}; ScreenToClient(h,&pt); RECT rc; GetClientRect(h,&rc); int b=S(7);
        if(!IsZoomed(h)){ bool L=pt.x<b,R=pt.x>=rc.right-b,Tp=pt.y<b,Bt=pt.y>=rc.bottom-b; if(Tp&&L) return HTTOPLEFT; if(Tp&&R) return HTTOPRIGHT; if(Bt&&L) return HTBOTTOMLEFT; if(Bt&&R) return HTBOTTOMRIGHT; if(L) return HTLEFT; if(R) return HTRIGHT; if(Tp) return HTTOP; if(Bt) return HTBOTTOM; }
        if(pt.y>=0&&pt.y<TB()){ for(int i=0;i<3;i++){ RECT br=CapBtn(i,rc); if(PtInRect(&br,pt)) return i==0?HTMINBUTTON:(i==1?HTMAXBUTTON:HTCLOSE); } return HTCAPTION; }
        return HTCLIENT; }
    case WM_NCMOUSEMOVE: { int nh=(w==HTMINBUTTON||w==HTMAXBUTTON||w==HTCLOSE)?(int)w:0; if(nh!=g_capHover){ g_capHover=nh; RECT rc; GetClientRect(h,&rc); RECT cb={0,0,rc.right,TB()}; InvalidateRect(h,&cb,FALSE); } TRACKMOUSEEVENT t{sizeof t,TME_LEAVE|TME_NONCLIENT,h,0}; TrackMouseEvent(&t); break; }
    case WM_NCMOUSELEAVE: if(g_capHover){ g_capHover=0; RECT rc; GetClientRect(h,&rc); RECT cb={0,0,rc.right,TB()}; InvalidateRect(h,&cb,FALSE); } return 0;
    case WM_NCLBUTTONDOWN: if(w==HTMINBUTTON||w==HTMAXBUTTON||w==HTCLOSE) return 0; break;
    case WM_NCLBUTTONUP: if(w==HTCLOSE){ PostMessageW(h,WM_SYSCOMMAND,SC_CLOSE,0); return 0; } if(w==HTMINBUTTON){ PostMessageW(h,WM_SYSCOMMAND,SC_MINIMIZE,0); return 0; } if(w==HTMAXBUTTON){ PostMessageW(h,WM_SYSCOMMAND,IsZoomed(h)?SC_RESTORE:SC_MAXIMIZE,0); return 0; } break;
    case WM_SIZE: Layout(); InvalidateRect(h,nullptr,FALSE); return 0;
    case WM_GETMINMAXINFO: { auto* mm=(MINMAXINFO*)l; mm->ptMinTrackSize.x=S(1000); mm->ptMinTrackSize.y=S(680); return 0; }
    case WM_DPICHANGED: g_dpi=HIWORD(w); { RECT* r=(RECT*)l; SetWindowPos(h,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE); } ApplyFonts(); Layout(); ShowPage(g_page); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); RECT rc; GetClientRect(h,&rc); HDC mem=CreateCompatibleDC(dc); HBITMAP bm=CreateCompatibleBitmap(dc,rc.right,rc.bottom); HGDIOBJ ob=SelectObject(mem,bm); PaintMain(mem,rc); BitBlt(dc,0,0,rc.right,rc.bottom,mem,0,0,SRCCOPY); SelectObject(mem,ob); DeleteObject(bm); DeleteDC(mem); EndPaint(h,&ps); return 0; }
    case WM_DRAWITEM: DrawOwner((DRAWITEMSTRUCT*)l); return TRUE;
    case WM_MOUSEWHEEL: { static bool busy=false; if(busy) break; POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)}; HWND t=WindowFromPoint(pt); if(t&&t!=h){ busy=true; LRESULT r=SendMessageW(t,m,w,l); busy=false; return r; } break; }
    case WM_CTLCOLOREDIT: case WM_CTLCOLORSTATIC: { HDC dc=(HDC)w; HWND c=(HWND)l; if(c==g_status){ SetTextColor(dc,T().dim); SetBkColor(dc,T().bg); return (LRESULT)g_brBg; } SetTextColor(dc,T().text); SetBkColor(dc,T().listAlt); return (LRESULT)g_brEdit; }
    case WM_COMMAND: if(HIWORD(w)==BN_CLICKED||HIWORD(w)==0) OnCommand(LOWORD(w)); return 0;
    case WM_APP_DD: OnDropdownPick((int)w,(int)l); return 0;
    case WM_NOTIFY: return OnNotify(l);
    case WM_DEVICECHANGE: if(w==DBT_DEVNODES_CHANGED||w==DBT_DEVICEARRIVAL||w==DBT_DEVICEREMOVECOMPLETE) SetTimer(h,2,1200,nullptr); return TRUE;
    case WM_TIMER: if(w==1) MonitorTick(); else if(w==2){ KillTimer(h,2); if(g_page==PG_HOME&&!g_busy) RefreshHome(); } else if(w==77){ KillTimer(h,77); UpdateRunInfo(); if(g_page==PG_HOME&&!g_busy) RefreshHome(); if(g_page==PG_OPTIONS) ShowOptionsText(); } else if(w==78){ BusyTick(); } return 0;
    case WM_APP_BRAIN: { g_brainBusy=false; int code=(int)w-10; char b[160]; std::snprintf(b,sizeof b,"%.3f",(double)l/1000.0); std::string v=b;
        std::string m=code==1?"Training finished: a better checkpoint was saved (validation loss "+v+").":code==0?"Training finished: the new result was worse, so the previous best was kept (rolled back).":code==-2?"Not enough text to learn from yet. Turn Learning on and chat, or add text files next to Poneglyph.exe.":code==-1?"Training is not allowed right now.":"Training stopped because of an error.";
        StopBusy("Training finished."); LoungeAppend(m+"\n\n"); if(g_page!=PG_LOUNGE) BrainUnload(); return 0; }
    case WM_APP_NET: HandleNet((NetJob*)l); return 0;
    case WM_DROPFILES: { HDROP hd=(HDROP)w; wchar_t pth[MAX_PATH]={0}; if(g_page==PG_LOUNGE&&DragQueryFileW(hd,0,pth,MAX_PATH)) LoungeAttach(fs::path(pth)); DragFinish(hd); return 0; }
    case WM_APP_GAMEEXIT: OnGameExit(); return 0;
    case WM_APP_TRAY: if(l==WM_LBUTTONUP||l==WM_RBUTTONUP||l==WM_LBUTTONDBLCLK) TrayShow(); return 0;
    case WM_APP_DONE: { auto* d=(std::function<void()>*)l; g_busy=false; SetStatus("Ready"); if(*d) (*d)(); delete d; return 0; }
    case WM_CLOSE: if(g_busy&&!Ask("Operation running","An operation is still running. Closing now could interrupt it. Close anyway?")) return 0; MonitorStop(); SaveManagerSettings(); DestroyWindow(h); return 0;
    case WM_DESTROY: BrainUnload(); RestorePlayRefresh(); WatchStop(); TrayRemove(); g_mlog.log(LogLevel::Info,"manager closed"); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE hi,HINSTANCE,LPWSTR,int show){
    g_inst=hi; typedef BOOL(WINAPI* PFN)(DPI_AWARENESS_CONTEXT); if(auto f=(PFN)GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext")) f(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED); INITCOMMONCONTROLSEX ic{sizeof ic,ICC_LISTVIEW_CLASSES|ICC_PROGRESS_CLASS|ICC_STANDARD_CLASSES}; InitCommonControlsEx(&ic);
    if(!LoadLibraryW(L"Msftedit.dll")){ MessageBoxW(nullptr,L"Windows' text component (Msftedit.dll) could not be loaded, so Poneglyph cannot show its pages.",L"Poneglyph",MB_OK|MB_ICONERROR); return 1; }
    std::error_code ec; fs::create_directories(appDataDir()/"Logs",ec); g_mlog.open(appDataDir()/"Logs"/"manager.log",512*1024,3); g_oplog.open(appDataDir()/"Logs"/"operations.log",512*1024,3);
    g_mlog.log(LogLevel::Info,"==== Poneglyph Manager %s started ====",PG_MANAGER_VERSION); LoadManagerSettings(); LoadBundledFonts(); LogFontStatus();
    WNDCLASSEXW wc{sizeof wc}; wc.lpfnWndProc=WndProc; wc.hInstance=hi; wc.hCursor=LoadCursorW(nullptr,IDC_ARROW); wc.lpszClassName=L"PoneglyphManagerWnd"; wc.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(IDI_PG_SILVER)); wc.style=CS_HREDRAW|CS_VREDRAW; RegisterClassExW(&wc);
    WNDCLASSEXW hv{sizeof hv}; hv.lpfnWndProc=HomeViewProc; hv.hInstance=hi; hv.hCursor=LoadCursorW(nullptr,IDC_ARROW); hv.lpszClassName=L"PGHomeView"; RegisterClassExW(&hv);
    WNDCLASSEXW dd{sizeof dd}; dd.lpfnWndProc=DDProc; dd.hInstance=hi; dd.hCursor=LoadCursorW(nullptr,IDC_HAND); dd.lpszClassName=L"PGDropdown"; dd.style=CS_DROPSHADOW; RegisterClassExW(&dd);
    WNDCLASSEXW wl{sizeof wl}; wl.lpfnWndProc=WelcomeProc; wl.hInstance=hi; wl.hCursor=LoadCursorW(nullptr,IDC_ARROW); wl.lpszClassName=L"PGWelcome"; RegisterClassExW(&wl);
    HWND h=CreateWindowExW(0,wc.lpszClassName,L"Poneglyph Mod Loader",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1320,820,nullptr,nullptr,hi,nullptr); if(!h) return 1;
    MARGINS mg{1,1,1,1}; DwmExtendFrameIntoClientArea(h,&mg); SetWindowPos(h,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER);
    ShowWindow(h,show); UpdateWindow(h); if(g_welcome) ShowWelcome();
    MSG m; while(GetMessageW(&m,nullptr,0,0)>0){ if(!IsDialogMessageW(h,&m)){ TranslateMessage(&m); DispatchMessageW(&m); } } return (int)m.wParam;
}
