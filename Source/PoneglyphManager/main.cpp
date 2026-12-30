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
#include <ole2.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <uxtheme.h>
#include <richedit.h>
#include <dbt.h>
#include <winevt.h>
#include <dwmapi.h>
#include <winhttp.h>
#include <wincrypt.h>
#include <mmsystem.h>
#include "poneglyph/sanitize.hpp"
#include <windowsx.h>
#include <functional>
#include <chrono>
#include <set>
#include <thread>
#include <mutex>
#include <memory>
#include <map>
#include <fstream>
#include <algorithm>
#include <cmath>
#include <cwctype>
#include <vector>
#include <utility>
#include <cstring>
#include <bitset>
#include "theme.hpp"
#include "resource.h"
#include "overlay_web.hpp"
#include "main_web.hpp"
#include "trading_help.hpp"
// Sidebar accordion (two groups) and the bot-only "close profitable" button.
enum { ID_GRP0=7900, ID_GRP1, ID_SEC0=7910, TRP_CLOSEBOTPROF=6600, TRP_MAJ, TRP_PERTF };
static const int kSecN=8; static const wchar_t* kSecNames[kSecN]={L"Dashboard",L"Trades",L"Timeframes",L"Strategy",L"Risk",L"News",L"Journal",L"Setup"};
static int g_navGroup=0, g_navSec=0;
#include "poneglyph/util.hpp"
#include "poneglyph/ini.hpp"
#include "poneglyph/log.hpp"
#include "poneglyph/steam.hpp"
#include "pg_brain_api.h"
#include <sstream>
#include <cstring>
#include <atomic>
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
enum { PG_HOME,PG_ADDONS,PG_PERF,PG_MEM,PG_OPTIONS,PG_BACKUPS,PG_SETTINGS,PG_HELP,PG_SOGEKING,PG_LOUNGE,PG_TRADING,PG_COUNT };
static const wchar_t* kPageNames[PG_COUNT]={L"Home",L"Add-ons",L"Performance",L"Memory (4 GB)",L"Game Options",L"Backups",L"Settings",L"Help",L"Sogeking",L"Developers Lounge",L"Trading"};
enum { ID_NAV=100, ID_PROFILE=120, ID_APPBTN=200 };
enum { B_CHOOSE_EXE=200,B_SEARCH_DIR,B_INSTALL_ENGINE,B_REMOVE_ENGINE,B_LAUNCH,B_OPEN_GAME,
       B_SCAN,B_ENABLE,B_DISABLE,B_INSTALL_ZIP,B_REMOVE_PKG,B_OPEN_ADDONS,
       B_MON_START,B_MON_STOP,B_EXPORT_CSV,B_REPORT,B_SAVE_REPORT,B_COMPARE,B_LAUNCH_MON,
       B_LAA_CHECK,B_LAA_ENABLE,B_LAA_RESTORE,
       B_BK_RESTORE,B_BK_OPEN,
       T_ENABLED,T_LOADADDONS,T_FRAMESTATS,C_SUMMARY,C_LOGLEVEL,C_THEME,B_SAVE_SETTINGS,
       B_README,B_OPEN_LOGS,B_SUPPORT,
       H_VOICE,O_FULLSCREEN,O_VOICEJP,O_DECIDE,C_RES,C_MSAA,C_SHADOW,B_OPT_SAVE,ID_MEMCARD,
       C_FONT,C_FSIZE,T_BOLD,T_WELCOME,ID_HERO,ID_HOMEVIEW,C_RENDERER,ID_QUICKPLAY,T_TRAY,T_EXPLAIN,O_FPS,O_ANISO,O_VSYNC,O_FPSCAP,O_MAPSIZE,B_SOG_SCAN,O_DISPMODE,O_MONITOR,O_REFRESH,O_TRIPLE,O_MIPBIAS,O_PLAYHZ,H_SEC1,H_SEC2,H_SEC3,H_SEC4,O_LOUNGE_WHO,O_LOUNGE_LEARN,B_LOUNGE_TRAIN,B_LOUNGE_SEND,O_LOUNGE_NET,B_PCSPECS,B_LOUNGE_EVOLVE,O_LOUNGE_VIEW,B_LOUNGE_ATTACH,B_LOUNGE_SAVECODE,B_LOUNGE_RUNCODE,O_LOUNGE_LANG,O_LOUNGE_HELP,B_LOUNGE_LOOP,B_SOG_PICK,B_SOG_MODNEW,B_SOG_BUILD,B_SOG_PACK };
#define WM_APP_DONE (WM_APP+1)
struct Page { std::vector<HWND> buttons; HWND main=nullptr, second=nullptr, card=nullptr; };
static HINSTANCE g_inst; static HWND g_hwnd, g_status, g_progress; static Page g_pages[PG_COUNT];
static int g_page=PG_HOME, g_theme=0, g_cur=0, g_dpi=96; static HFONT g_fBody,g_fBold,g_fTitle,g_fSmall,g_fText,g_fMono,g_fHead,g_fBrand=nullptr; static int g_nextStep=0; static wchar_t g_faceBody[LF_FACESIZE]=L"Segoe UI",g_faceMono[LF_FACESIZE]=L"Consolas",g_faceHead[LF_FACESIZE]=L"Segoe UI";
static int g_laaState=-1; static LaunchOptions g_opt; static std::vector<ControllerInfo> g_ctl;
static const int kFontCount=6; static const wchar_t* kFontNames[kFontCount]={L"Inter",L"Exo 2",L"Rajdhani",L"Chakra Petch",L"Nunito",L"Cinzel"};
static const wchar_t* kSizeNames[4]={L"Small",L"Medium",L"Large",L"Extra large"}; static const int kSizeTenths[4]={90,100,110,130};
static int g_fontIdx=0,g_sizeIdx=1,g_hover=0,g_capHover=0,g_homeScroll=0; static bool g_bold=false,g_welcome=true,g_helpOpen=false; static RECT g_helpRect{}; static int g_renderMode=0; static std::string g_exitText; static bool g_trayOpt=false,g_explainOpt=true; static bool g_running=false, g_fpsOverlay=false; static int g_playHz=0; static bool g_hzChanged=false; static std::vector<int> g_hzList; static HWND g_loungeEdit=nullptr,g_loungeSend=nullptr; static int g_loungeWho=0; static bool g_loungeLearn=false;
enum { B_SOG_TAB0=900,B_SOG_TAB1,B_SOG_TAB2,B_SOG_TAB3,B_SOG_FOLDER,B_SOG_FOLDERSTOP,B_SOG_SCANMOD,B_SOG_TEST,B_SOG_UNTEST,B_SOG_OPENMODS,B_SOG_IDEAS,B_SOG_WEBRES,B_SOG_STUDY,B_SOG_ANALYZE,B_SOG_WS,B_SOG_ATTACH,B_SOG_MEM,B_SOG_SYNC };   // Sogeking panel: 4 tabs and their buttons
enum { TRP_TAB0=6000, TRP_TF0=6070, TRP_NBLOCK=6046,TRP_NBIAS,TRP_NWEB,TRP_NREFRESH, TRP_START=6010,TRP_PAUSE,TRP_CLOSEBOT,TRP_CLOSEALL,TRP_CLOSEBOT2,TRP_CLOSESEL,TRP_REFRESH,TRP_OPENJ,TRP_INSTALL,TRP_OPENMT5,TRP_CHECK,TRP_IICHI,TRP_IOB,TRP_IFVG,TRP_ISWEEP, TRP_LIST=6050, TRP_TEXT0=6060, TRP_OPT0=6100, TRP_GATENOW=6990, TRP_OVSHOW=6200,TRP_OVSTATE,TRP_OVOPAC,TRP_OVPIN, HUD_TABSEL=6300, TRP_IND0=6400, TRP_SCANI=6500,TRP_SCANS,TRP_AUTOMAN,TRP_ACCT,TRP_WLIST,TRP_AUTOSETUP,TRP_FOCUS,TRP_MINIMAIN,TRP_RESUME,TRP_SCANM,TRP_SCANC,TRP_TRAIN,TRP_AUTOTRAIN,TRP_HOLD,TRP_QUAL,TRP_CLOSEPROF,TRP_BALLINE,TRP_TRAIL,TRP_GOLD,TRP_DIAG,TRP_SURGE,TRP_BOARD,TRP_JVIEW,TRP_STUDY,TRP_SENDBRAIN,TRP_LUX,TRP_MATH,TRP_RUN };   // Trading panel ids
static int g_trTab=0;
static int g_sogTab=0, g_inputPref=0, g_inputArea=0, g_inputBottom=0; static RECT g_inputSplit{}; static bool g_inputDrag=false;   // Sogeking tab; Lounge input box: preferred height, area height, drag state
static int g_autoSync=1; static bool g_recPendingUp=false, g_recDone=false; static ULONGLONG g_recStartTick=0; static std::string g_lastLocalAns;   // crash recovery + automatic GitHub backup (0 off, 1 on, 2 on and announced)
static size_t g_memArchLen=0; static bool g_memOn=true; static std::string g_memRepo;   // episodic memory: how much of the chat is archived, recall on/off, optional separate GitHub repository
static std::string g_searxUrl="https://searx.be"; static bool g_autoNet=false, g_autoNetAsked=false;   /* automatic study may use Local AI + web by itself (asked once) */ static int g_netMode=0; static std::string g_keyEnc, g_netModel="claude-haiku-5-5", g_onlineQ, g_onlineA, g_netLabel; static bool g_netBusy=false;   /* optional online helper (Off by default) */
static std::atomic<long long> g_lastSync(0); static int g_localOk=0; static std::atomic<bool> g_trainLoop(false); static bool g_autoStudy=false; static int g_cycle=0; static ULONGLONG g_lastTrainEnd=0; static bool g_cycleAuto=false; static std::vector<std::pair<std::wstring,std::wstring>> g_pastes;
static std::string g_loungeText, g_evolveDir, g_ghEnc, g_ghRepo="VenomXGaming123X/Poneglyph"; static bool g_ghUpload=true; static int g_langIdx=0, g_srcCursor=0; static std::atomic<bool> g_brainBusy(false); static HMODULE g_brainDll=nullptr; static int g_mipIdx=0,g_anisoIdx=0,g_vsyncIdx=0,g_capIdx=0,g_dispModeIdx=0,g_monitorIdx=0,g_refreshIdx=0; static bool g_triple=false; static const int kRefresh[8]={0,60,75,100,120,144,165,240}; static const int kAniso[5]={0,2,4,8,16}, kCap[15]={0,30,40,45,50,60,72,75,90,100,120,144,165,180,240}; static const char* kVsyncKey[3]={"default","off","on"}; static const char* kMipKey[4]={"default","-0.5","-1","0.5"}; static std::string g_runInfo,g_runName,g_runSince,g_runStamp; static HangTracker g_hang; static uint64_t g_lastWS=0,g_lastPriv=0;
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
// ---- sounds: both clips are embedded in the program (resources), played with the Windows multimedia API.
static void PgPlay(int id){ PlaySoundW(MAKEINTRESOURCEW(id),GetModuleHandleW(nullptr),SND_RESOURCE|SND_ASYNC|SND_NODEFAULT); }
static void PgErrorSound(){ static ULONGLONG last=0; ULONGLONG n=GetTickCount64(); if(last&&n-last<2500) return; last=n; PgPlay(IDW_PG_ERROR); }   // at most once per 2.5 s so a burst of errors is not a wall of noise
static bool LooksLikeError(const std::string& t){ std::string l; for(char c:t) l+=(char)std::tolower((unsigned char)c); return l.find("error")!=std::string::npos||l.find("failed")!=std::string::npos||l.find("cannot")!=std::string::npos||l.find("could not")!=std::string::npos||l.find("not ")==0||l.find(" not ")!=std::string::npos||l.find("problem")!=std::string::npos; }
static HWND g_msgAlt=nullptr; static HWND MsgOwner();
static void Msg(const std::string& title,const std::string& body,UINT icon=MB_ICONINFORMATION){ if((icon&0xF0)==MB_ICONERROR||(icon&0xF0)==MB_ICONWARNING||LooksLikeError(title)) PgErrorSound(); MessageBoxW(MsgOwner(),W(body).c_str(),W(title).c_str(),MB_OK|icon); }
static HWND MsgOwner(){ return (g_msgAlt&&g_hwnd&&IsIconic(g_hwnd)&&IsWindowVisible(g_msgAlt))?g_msgAlt:g_hwnd; }
static bool Ask(const std::string& title,const std::string& body){ return MessageBoxW(MsgOwner(),W(body).c_str(),W(title).c_str(),MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES; }
static void SetStatus(const std::string& s,bool busy=false){ if(!busy&&LooksLikeError(s)) PgErrorSound(); SetWindowTextW(g_status,W(s).c_str()); if(g_progress){ ShowWindow(g_progress,busy?SW_SHOW:SW_HIDE); SendMessage(g_progress,PBM_SETMARQUEE,busy?TRUE:FALSE,40); } }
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
    IniFile i; i.load(appDataDir()/"manager.ini"); g_theme=std::clamp(i.getInt("UI","Theme",0),0,kThemeCount-1); g_cur=std::clamp(i.getInt("UI","Profile",0),0,2); g_fontIdx=std::clamp(i.getInt("UI","Font",0),0,kFontCount-1); g_sizeIdx=std::clamp(i.getInt("UI","Size",1),0,3); g_bold=i.getBool("UI","Bold",false); g_welcome=i.getBool("UI","Welcome",true); g_trayOpt=i.getBool("UI","TrayWhilePlaying",false); g_loungeWho=std::clamp(i.getInt("Lounge","Who",0),0,2); g_loungeLearn=i.getBool("Lounge","Learn",false); g_netMode=std::clamp(i.getInt("Lounge","Online",0),0,3); g_keyEnc=i.get("Lounge","KeyEnc",""); g_evolveDir=i.get("Lounge","EvolveDir",""); g_ghEnc=i.get("Lounge","GhTok",""); g_ghRepo=i.get("Lounge","GhRepo","VenomXGaming123X/Poneglyph"); if(g_ghRepo.empty()) g_ghRepo="VenomXGaming123X/Poneglyph"; g_ghUpload=i.getBool("Lounge","GhUpload",true); g_langIdx=std::clamp(i.getInt("Lounge","Lang",0),0,23); g_srcCursor=std::max(0,i.getInt("Lounge","SrcCursor",0)); g_localOk=std::max(0,i.getInt("Lounge","LocalOk",0)); g_autoStudy=i.getBool("Lounge","AutoStudy2",false); g_lastSync=(long long)i.getInt("Lounge","LastSync",0); g_netModel=i.get("Lounge","Model","claude-haiku-5-5"); if(g_netModel.empty()) g_netModel="claude-haiku-5-5"; g_explainOpt=i.getBool("UI","ExplainExit",true); { std::string su=i.get("Lounge","SearxUrl",""); if(!su.empty()) g_searxUrl=su; g_memRepo=i.get("Lounge","MemoryRepo",""); g_memOn=i.getBool("Lounge","MemoryOn",true); g_autoNet=i.getBool("Lounge","AutoNet",false); g_autoNetAsked=i.getBool("Lounge","AutoNetAsked",false); g_autoSync=std::clamp(i.getInt("Lounge","AutoSync",1),0,2); }
    for(auto& p:g_prof){ auto gi=gameInfo(p.id); auto e=i.get(std::string("Game.")+gi->key,"Exe"); if(!e.empty()) p.exe=pathFromUtf8(e); }
}
static void SaveManagerSettings(){
    IniFile i; i.setInt("UI","Theme",g_theme); i.setInt("UI","Profile",g_cur); i.setInt("UI","Font",g_fontIdx); i.setInt("UI","Size",g_sizeIdx); i.setBool("UI","Bold",g_bold); i.setBool("UI","Welcome",g_welcome); i.setBool("UI","TrayWhilePlaying",g_trayOpt); i.setInt("Lounge","Who",g_loungeWho); i.setBool("Lounge","Learn",g_loungeLearn); i.setInt("Lounge","Online",g_netMode); if(!g_keyEnc.empty()) i.set("Lounge","KeyEnc",g_keyEnc); i.set("Lounge","EvolveDir",g_evolveDir); if(!g_ghEnc.empty()) i.set("Lounge","GhTok",g_ghEnc); i.set("Lounge","GhRepo",g_ghRepo); i.setBool("Lounge","GhUpload",g_ghUpload); i.setInt("Lounge","Lang",g_langIdx); i.setInt("Lounge","SrcCursor",g_srcCursor); i.setInt("Lounge","LocalOk",g_localOk); i.setBool("Lounge","AutoStudy2",g_autoStudy); i.setInt("Lounge","LastSync",(int)g_lastSync.load()); i.set("Lounge","Model",g_netModel); i.setBool("UI","ExplainExit",g_explainOpt); i.set("Lounge","SearxUrl",g_searxUrl); i.set("Lounge","MemoryRepo",g_memRepo); i.setBool("Lounge","MemoryOn",g_memOn); i.setBool("Lounge","AutoNet",g_autoNet); i.setBool("Lounge","AutoNetAsked",g_autoNetAsked); i.setInt("Lounge","AutoSync",g_autoSync);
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
static HWND MakeList(HWND parent,int id,std::initializer_list<std::pair<const wchar_t*,int>> cols,bool header=false){
    HWND lv=CreateWindowExW(0,WC_LISTVIEWW,L"",WS_CHILD|WS_TABSTOP|LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|(header?0:LVS_NOCOLUMNHEADER),0,0,10,10,parent,(HMENU)(INT_PTR)id,g_inst,nullptr);
    ListView_SetExtendedListViewStyle(lv,LVS_EX_FULLROWSELECT|LVS_EX_LABELTIP); SetWindowTheme(lv,L"",L"");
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
static void ShowPage(int p); static void ShowOptionsText(); static void Layout();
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
static std::string LoungeIntro(){ return "DEVELOPERS LOUNGE\n\nAsk a question or type a command. The Help button (top row) explains everything in short topics.\nSogeking and the Brain work with any PC game, not only Final Fantasy XIII. Enter sends; Shift+Enter starts a new line; drag the top edge of the message box to make it taller. Everything you press on the Sogeking page is also written here.\n\n"; }
static void LoungeScrollEnd(){ HWND h=g_pages[PG_LOUNGE].main; if(!h) return; SendMessageW(h,EM_SETSEL,(WPARAM)-1,(LPARAM)-1); SendMessageW(h,EM_SCROLLCARET,0,0); SendMessageW(h,WM_VSCROLL,SB_BOTTOM,0); }
// ---------------------------------------------------------------- Workspace: a live log of what Poneglyph and Sogeking really write and run, plus speaker colours for the chat
enum { WM_APP_WS=WM_APP+11, WM_APP_CHAT=WM_APP+12, WM_APP_SOG=WM_APP+13, WM_APP_UPD=WM_APP+14, WM_APP_SOGF=WM_APP+15, WM_APP_SOGT=WM_APP+16 };
static std::string g_attachText; static HWND g_wsEdit=nullptr, g_wsCode=nullptr, g_loungeAttach=nullptr; static std::string g_wsText; static bool g_wsView=false; static int g_busyBtn=0; static HWND g_evoWnd=nullptr; static void RefreshEvolution();
static std::string CodeAnalyze(const std::string& text,const std::string& lang); static std::string BrainNotes(const std::string& query,int* ev=nullptr);
static bool TrBotBusy(); static void LoungeTrain(); static void TradeShowPanel(); static bool TrQtWndOpen(); static void TrShowTab(int t); static void TrShowSection(int t); static void TrQtHide(); static void TrQtPlace(); static bool TradeCommand(const std::string& q,const std::string& low); static void OnDropdownPick(int id,int i); static void ShowHelpTopic(int idx); static void StartTrainLoop(); static void StopTrainLoop(); static void BrainLearn(const std::string& q,const std::string& a); static bool SogModCmd(const std::string& q,const std::string& low); static bool RecCommand(const std::string& q,const std::string& low); static void LocalFeedback(const std::string& low); static std::string LocalLearnStatus(); static bool IdeasMoreCmd(const std::string& q,const std::string& low);
static void WsLog(const std::string& line,int who=-1){ if(!g_hwnd) return; static const char* nm[3]={"Poneglyph","Sogeking","Both"}; SYSTEMTIME t; GetLocalTime(&t); char b[40]; std::snprintf(b,sizeof b,"[%02d:%02d:%02d] ",(int)t.wHour,(int)t.wMinute,(int)t.wSecond); int w2=who<0?g_loungeWho:who; PostMessageW(g_hwnd,WM_APP_WS,0,(LPARAM)new std::string(std::string(b)+nm[std::clamp(w2,0,2)]+": "+line+"\n")); }
static void ChatPost(const std::string& text){ if(g_hwnd) PostMessageW(g_hwnd,WM_APP_CHAT,0,(LPARAM)new std::string(text)); }
static COLORREF SpeakerCol(int s){ return s==0?RGB(94,208,255):s==1?RGB(255,196,87):s==2?RGB(196,150,255):RGB(150,160,180); }   // Poneglyph, Sogeking, Both, You
static const struct { const char* name; const char* tag; const char* hint; } kLangs[]={{"Auto (best fit)","",""},{"Python","python",""},{"JavaScript","javascript",""},{"TypeScript","typescript",""},{"C++","cpp",""},{"C","c",""},{"C# / .NET","csharp",""},{"Go","go",""},{"Rust","rust",""},{"Java","java",""},{"Kotlin","kotlin",""},{"Zig","zig",""},{"SQL","sql",""},{"PowerShell","powershell",""},{"Batch (.bat)","batch",""},{"Bash","bash",""},{"CSS","css",""},{"XAML","xaml",""},{"QML","qml",""},{"GLSL shader","glsl",""},{"HLSL shader","hlsl",""},{"WGSL shader","wgsl",""},{"C++ with MinHook","cpp","using the MinHook library"},{"C# with Harmony","csharp","using the HarmonyLib (Harmony) library"},{"Lua","lua",""},{"HTML","html",""},{"PHP","php",""},{"GDScript (Godot)","gdscript",""},{"x86/x64 Assembly (NASM)","asm","for Windows; say whether it is 32-bit or 64-bit and use the right calling convention"},{"Win32 / .asi hook (C++)","cpp","as a Windows .asi/.dll mod: loader-lock safe DllMain, a worker thread, pattern scan, VirtualProtect; for 64-bit use uintptr_t"},{"JSON","json",""},{"XML","xml",""},{"YAML","yaml",""},{"INI","ini",""},{"TOML","toml",""},{"CMake","cmake",""},{"Makefile","makefile",""}};
static const int kLangN=(int)(sizeof(kLangs)/sizeof(kLangs[0])); static bool g_codeNext=false;
static std::string CodePrompt(const std::string& task){ const auto& L=kLangs[std::clamp(g_langIdx,0,kLangN-1)]; std::string p="Write complete, runnable code"; if(L.tag[0]){ p+=std::string(" in ")+L.name; if(L.hint[0]) p+=std::string(" ")+L.hint; }
    p+=" for the task below. Reply with ONE fenced code block that starts with ```"+std::string(L.tag[0]?L.tag:"<language>")+" and then at most three short sentences. If a library or framework is named in the task (for example MinHook, Detours, Harmony, CEF, Electron, NoesisGUI, Ultralight, Coherent GT, Flutter, Skia, Slint), use it. Task: "+task; return p; }
static void LoungeColorize(HWND h,const std::string& full){
    if(!h) return; std::wstring w=W(full), body; body.reserve(w.size()); for(wchar_t c:w){ if(c==L'\r') continue; body+=(c==L'\n')?L'\r':c; }
    auto fmt=[&](LONG from,LONG to,COLORREF c,bool bold){ CHARFORMAT2W f{}; f.cbSize=sizeof f; f.dwMask=CFM_COLOR|CFM_BOLD; f.dwEffects=bold?CFE_BOLD:0; f.crTextColor=c; SendMessageW(h,EM_SETSEL,from,to); SendMessageW(h,EM_SETCHARFORMAT,SCF_SELECTION,(LPARAM)&f); };
    LONG pos=0; size_t a=0; int cur=-1;
    while(a<=body.size()){ size_t e=body.find(L'\r',a); if(e==std::wstring::npos) e=body.size(); std::wstring line=body.substr(a,e-a); LONG len=(LONG)line.size(); int lab=-1;
        auto starts=[&](const wchar_t* n){ size_t k=wcslen(n); return line.compare(0,k,n)==0&&(line.compare(k,1,L":")==0||line.compare(k,2,L" (")==0); };
        if(line.compare(0,8,L"You (to ")==0) lab=3; else if(starts(L"Poneglyph and Sogeking")) lab=2; else if(starts(L"Poneglyph")) lab=0; else if(starts(L"Sogeking")) lab=1;
        if(lab>=0) cur=lab; else if(len==0) cur=-1;
        if(cur>=0&&len>0){ fmt(pos,pos+len,SpeakerCol(cur),false); if(lab>=0){ size_t le=line.find(L": "); if(le!=std::wstring::npos) fmt(pos,pos+(LONG)le+1,SpeakerCol(cur),true); } }
        pos+=len+1; if(e>=body.size()) break; a=e+1; }
}
static void MemOnTrim(size_t n); static std::string MemTakeTrimNote(); static std::string MemBlock(const std::string& q);
static void LoungeAppend(const std::string& t){ g_loungeText+=t; if(g_loungeText.size()>60000){ size_t cut=g_loungeText.find("\n\n",g_loungeText.size()-40000); size_t nn=cut==std::string::npos?g_loungeText.size()-40000:cut+2; MemOnTrim(nn); g_loungeText.erase(0,nn); g_loungeText+=MemTakeTrimNote(); }   // keep the chat short enough to stay fast
    HWND rh=g_pages[PG_LOUNGE].main; if(rh) SendMessageW(rh,WM_SETREDRAW,FALSE,0);   // no flicker while the text is rebuilt
    SetMain(PG_LOUNGE,LoungeIntro()+g_loungeText); LoungeColorize(rh,LoungeIntro()+g_loungeText); LoungeScrollEnd();
    if(rh){ SendMessageW(rh,WM_SETREDRAW,TRUE,0); RedrawWindow(rh,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_NOERASE); } }
static void RefreshLoungeButtons(){
    static const wchar_t* who[3]={L"Poneglyph",L"Sogeking",L"Both"};
    if(HWND b=GetDlgItem(g_hwnd,O_LOUNGE_VIEW)){ SetWindowTextW(b,g_wsView?L"View: Chat":L"View: Workspace"); InvalidateRect(b,nullptr,TRUE); } if(HWND b=GetDlgItem(g_hwnd,B_LOUNGE_LOOP)){ SetWindowTextW(b,g_trainLoop?L"Stop Training":L"Train Indefinitely"); InvalidateRect(b,nullptr,TRUE); }
    if(HWND b=GetDlgItem(g_hwnd,O_LOUNGE_WHO)){ SetWindowTextW(b,(std::wstring(L"Talk to: ")+who[std::clamp(g_loungeWho,0,2)]).c_str()); InvalidateRect(b,nullptr,TRUE); }
    if(HWND b=GetDlgItem(g_hwnd,O_LOUNGE_LANG)){ SetWindowTextW(b,(std::wstring(L"Language: ")+W(kLangs[std::clamp(g_langIdx,0,kLangN-1)].name)).c_str()); InvalidateRect(b,nullptr,TRUE); }
    if(HWND b=GetDlgItem(g_hwnd,O_LOUNGE_LEARN)){ SetWindowTextW(b,(std::wstring(L"Learning: ")+(g_loungeLearn?L"On":L"Off")).c_str()); InvalidateRect(b,nullptr,TRUE); }
    if(HWND b=GetDlgItem(g_hwnd,O_LOUNGE_NET)){ static const wchar_t* nm[4]={L"Off",L"Local AI",L"Local AI + Web",L"AI service"}; SetWindowTextW(b,(std::wstring(L"Helper: ")+nm[std::clamp(g_netMode,0,3)]).c_str()); InvalidateRect(b,nullptr,TRUE); }
}
enum { WM_APP_ANS=WM_APP+6 };
static bool g_askBusy=false; static std::string g_lastScan, g_pendingQ; static int g_pendingWho=0;
static std::string SogekingReport();

// ---------------------------------------------------------------- Optional online helper (OFF unless the owner turns it on)
// Only the question leaves this PC, with names, drive paths, IPs, e-mails and secrets removed first. Web searches the internet with a safety check on every address (no account);
// the AI assistant uses the owner's own API key, kept encrypted for this Windows account (DPAPI) and never shown again.
enum { WM_APP_NET=WM_APP+7 };
static std::string HexEnc(const BYTE* d,size_t n){ static const char* k="0123456789abcdef"; std::string o; for(size_t i=0;i<n;i++){ o+=k[d[i]>>4]; o+=k[d[i]&15]; } return o; }
static bool HexDec(const std::string& t,std::vector<BYTE>& v){ v.clear(); if(t.size()%2) return false; auto nib=[](char c)->int{ return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1; }; for(size_t i=0;i<t.size();i+=2){ int a=nib(t[i]),b=nib(t[i+1]); if(a<0||b<0) return false; v.push_back((BYTE)(a*16+b)); } return true; }
static bool KeyStore(const std::string& key){ DATA_BLOB in; in.cbData=(DWORD)key.size(); in.pbData=(BYTE*)key.data(); DATA_BLOB out{}; if(!CryptProtectData(&in,L"Poneglyph API key",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out)) return false; g_keyEnc=HexEnc(out.pbData,out.cbData); LocalFree(out.pbData); return true; }
static bool KeyLoad(std::string& key){ std::vector<BYTE> v; if(g_keyEnc.empty()||!HexDec(g_keyEnc,v)||v.empty()) return false; DATA_BLOB in; in.cbData=(DWORD)v.size(); in.pbData=v.data(); DATA_BLOB out{}; if(!CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out)) return false; key.assign((const char*)out.pbData,out.cbData); LocalFree(out.pbData); return !key.empty(); }
static std::wstring UrlEnc(const std::string& s0){ std::wstring o; for(unsigned char c:s0){ if((c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='-'||c=='_'||c=='.'||c=='~') o+=(wchar_t)c; else { wchar_t b[8]; swprintf(b,8,L"%%%02X",(unsigned)c); o+=b; } } return o; }
static std::string JsonEsc(const std::string& s0){ std::string o; for(unsigned char c:s0){ if(c=='"') o+="\\\""; else if(c=='\\') o+="\\\\"; else if(c=='\n') o+="\\n"; else if(c=='\r') o+="\\r"; else if(c=='\t') o+="\\t"; else if(c<0x20){ char b[8]; snprintf(b,sizeof b,"\\u%04x",(unsigned)c); o+=b; } else o+=(char)c; } return o; }
static void Utf8Add(std::string& o,unsigned cp){ if(cp<0x80) o+=(char)cp; else if(cp<0x800){ o+=(char)(0xC0|(cp>>6)); o+=(char)(0x80|(cp&63)); } else if(cp<0x10000){ o+=(char)(0xE0|(cp>>12)); o+=(char)(0x80|((cp>>6)&63)); o+=(char)(0x80|(cp&63)); } else { o+=(char)(0xF0|(cp>>18)); o+=(char)(0x80|((cp>>12)&63)); o+=(char)(0x80|((cp>>6)&63)); o+=(char)(0x80|(cp&63)); } }
static bool JsonGet(const std::string& j,const char* key,std::string& out,size_t from=0){
    std::string pat=std::string("\"")+key+"\""; size_t p=j.find(pat,from);
    while(p!=std::string::npos){ size_t q=p+pat.size(); while(q<j.size()&&(j[q]==' '||j[q]==':')) q++;
        if(q<j.size()&&j[q]=='"'){ out.clear(); for(size_t i=q+1;i<j.size();i++){ char c=j[i]; if(c=='"') return true; if(c!='\\'){ out+=c; continue; } if(++i>=j.size()) break; char d=j[i];
                if(d=='n') out+='\n'; else if(d=='t') out+='\t'; else if(d=='r'){} else if(d=='b'||d=='f') out+=' '; else if(d=='u'&&i+4<j.size()){ unsigned cp=(unsigned)strtoul(j.substr(i+1,4).c_str(),nullptr,16); i+=4;
                    if(cp>=0xD800&&cp<0xDC00&&i+6<j.size()&&j[i+1]=='\\'&&j[i+2]=='u'){ unsigned lo=(unsigned)strtoul(j.substr(i+3,4).c_str(),nullptr,16); if(lo>=0xDC00&&lo<0xE000){ cp=0x10000+((cp-0xD800)<<10)+(lo-0xDC00); i+=6; } } Utf8Add(out,cp); } else out+=d; } return false; }
        p=j.find(pat,p+1); }
    return false; }
static bool HttpsCall(const wchar_t* host,const std::wstring& path,bool post,const std::wstring& headers,const std::string& body,std::string& resp,DWORD& status,std::string& err){
    resp.clear(); status=0; HINTERNET s0=WinHttpOpen(L"Poneglyph/1.0",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0); if(!s0){ err="Windows networking could not start."; return false; }
    WinHttpSetTimeouts(s0,8000,8000,15000,45000); HINTERNET c=WinHttpConnect(s0,host,INTERNET_DEFAULT_HTTPS_PORT,0);
    HINTERNET r=c?WinHttpOpenRequest(c,post?L"POST":L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):nullptr; bool ok=false;
    if(r){ BOOL sent=WinHttpSendRequest(r,headers.empty()?WINHTTP_NO_ADDITIONAL_HEADERS:headers.c_str(),headers.empty()?0:(DWORD)-1L,post?(LPVOID)body.data():WINHTTP_NO_REQUEST_DATA,post?(DWORD)body.size():0,post?(DWORD)body.size():0,0);
        if(sent&&WinHttpReceiveResponse(r,nullptr)){ DWORD sz=sizeof status; WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&sz,WINHTTP_NO_HEADER_INDEX);
            for(;;){ DWORD av=0; if(!WinHttpQueryDataAvailable(r,&av)||!av) break; std::string buf(av,'\0'); DWORD got=0; if(!WinHttpReadData(r,&buf[0],av,&got)||!got) break; resp.append(buf,0,got); if(resp.size()>400000) break; } ok=true; }
        else err="Could not reach the internet (Windows error "+std::to_string((unsigned long)GetLastError())+"). Check your connection or firewall."; }
    else err="Could not open the connection.";
    if(r) WinHttpCloseHandle(r); if(c) WinHttpCloseHandle(c); WinHttpCloseHandle(s0); return ok; }
static std::vector<std::string> NetNames(){ std::vector<std::string> v; for(const char* k:{"USERNAME","COMPUTERNAME"}){ char b[256]={0}; if(GetEnvironmentVariableA(k,b,255)&&b[0]) v.push_back(b); } return v; }
static bool g_netCode=false;
static void NetAsk(const std::string& q,int who){
    bool cm=g_netCode; g_netCode=false; int mode=g_netMode; std::string key; if(mode==3&&!KeyLoad(key)){ LoungeAppend("No API key is saved yet, so the AI service cannot answer. Type  setkey: <your key>  (stored encrypted, never shown again), or pick Helper: Local AI (free, on this PC) or Off.\n\n"); return; }
    g_netBusy=true; SetStatus("Asking online...",true); g_onlineQ=cm?q:pg::sanitizeText(q,NetNames()); g_onlineA.clear();
    g_netLabel=std::string(who==1?"Sogeking":who==2?"Poneglyph and Sogeking":"Poneglyph")+(mode==3?" (AI service): ":" (online, Wikipedia): ");
    std::string clean=g_onlineQ, model=g_netModel, game; if(haveExe()){ game=curGame()->displayName; } HWND hw=g_hwnd;
    std::thread([mode,key,clean,model,game,who,hw,cm]() mutable {
        std::string reply, err, resp; DWORD st=0; bool ok=false;
        if(mode==2){ std::wstring path=L"/w/api.php?action=query&format=json&prop=extracts&exintro=1&explaintext=1&exsentences=4&redirects=1&generator=search&gsrlimit=1&gsrsearch="+UrlEnc(clean);
            if(HttpsCall(L"en.wikipedia.org",path,false,L"",std::string(),resp,st,err)){ std::string ex,title; if(st==200&&JsonGet(resp,"extract",ex)&&!ex.empty()){ JsonGet(resp,"title",title); reply=ex+"\n(Source: Wikipedia - "+title+")"; ok=true; } else err=st==200?"Wikipedia had nothing about that. Try different words, or teach me: teach: question => answer":"Wikipedia answered with error "+std::to_string((unsigned long)st)+"."; } }
        else { std::string sys=std::string("You are the ")+(who==1?"Sogeking":"Poneglyph")+" voice inside Poneglyph, a Windows mod manager and mod-making toolkit for PC games (built-in profiles for FINAL FANTASY XIII, XIII-2 and LIGHTNING RETURNS; Sogeking can scan any PC game .exe and help create mods for it). Never say that Poneglyph or Sogeking cannot help with a game; explain how they can and what is untested. Answer exactly what was asked, with the specific details, in plain connected prose. Do not break an answer into bullet points or numbered lists unless the owner asks for a list or the content is a sequence of steps. "+(who==1?"Sogeking is a careful helper: he observes, suggests and creates mod projects only when asked, and never changes the game himself. ":"Poneglyph is the manager that installs the engine, add-ons, the 4 GB flag and backups. ")+"Answer in plain words, in about 150 words or fewer, without tables. You cannot see the user's PC or files; say so if asked. Never ask for passwords or keys. If you are not sure, say so."+(game.empty()?std::string():std::string(" The user has chosen the game: ")+game+".");
            if(cm) sys="You are a careful senior C++ and Windows developer helping on Poneglyph, a Win32 mod loader. Reply with code or a unified diff in fenced code blocks, then at most five short sentences. Make the smallest safe change, never invent APIs, and say plainly when you are not sure.";
            std::string body="{\"model\":\""+JsonEsc(model)+"\",\"max_tokens\":"+std::string(cm?"4096":"700")+",\"system\":\""+JsonEsc(sys)+"\",\"messages\":[{\"role\":\"user\",\"content\":\""+JsonEsc(clean)+"\"}]}";
            std::wstring hd=L"content-type: application/json\r\nanthropic-version: 2023-06-01\r\nx-api-key: "+std::wstring(key.begin(),key.end())+L"\r\n";
            if(HttpsCall(L"api.anthropic.com",L"/v1/messages",true,hd,body,resp,st,err)){ std::string t; if(st==200&&JsonGet(resp,"text",t,resp.find("\"content\""))&&!t.empty()){ reply=t; ok=true; }
                else { std::string em; JsonGet(resp,"message",em); err=st==401||st==403?"The service rejected the API key. Type  setkey: <key>  to replace it.":st==429?"The service says too many requests or no credit left. Try again later.":"The service answered with error "+std::to_string((unsigned long)st)+(em.empty()?std::string("."):": "+em); } } }
        std::fill(key.begin(),key.end(),'\0');
        PostMessageW(hw,WM_APP_NET,ok?1:0,(LPARAM)new std::string(ok?reply:err)); }).detach();
}
static std::string g_pcSpecs; static std::string PcSpecsOneLine();
static int GameFromText(const std::string& q){   // the Lounge works for every game: if the question names one, that game is used, otherwise the selected one
    std::string l=pg::toLower(q); GameId want=GameId::FFXIII; bool found=true;
    if(l.find("lightning returns")!=std::string::npos||l.find("lrff13")!=std::string::npos) want=GameId::LR;
    else if(l.find("xiii-2")!=std::string::npos||l.find("xiii 2")!=std::string::npos||l.find("13-2")!=std::string::npos||l.find("xiii2")!=std::string::npos) want=GameId::FFXIII2;
    else if(l.find("xiii")!=std::string::npos||l.find("ffxiii")!=std::string::npos||l.find("ff13")!=std::string::npos) want=GameId::FFXIII; else found=false;
    if(!found) return -1; for(int i=0;i<3;i++) if(g_prof[i].id==want) return i; return -1; }
// ---- Project record: what Sogeking scanned and made, with dates, so answers about "the current game" come from facts and never from a guess
static fs::path ModsRoot();
static std::string Brief(std::string s,size_t n){ for(char& c:s) if(c=='\n'||c=='\r'||c=='\t') c=' '; if(s.size()>n){ s.resize(n); s+="..."; } return s; }
static fs::path ProjFile(){ fs::path d=appDataDir()/"Brain"; std::error_code ec; fs::create_directories(d,ec); return d/"project_history.tsv"; }
static std::string ProjClean(std::string s,size_t cap){ for(char& c:s) if(c=='\t'||c=='\n'||c=='\r') c=' '; if(s.size()>cap) s.resize(cap); return s; }
static void ProjLog(const std::string& kind,const std::string& name,const std::string& path,const std::string& detail){ std::ofstream o(ProjFile(),std::ios::app|std::ios::binary); if(o) o<<(long long)time(nullptr)<<"\t"<<kind<<"\t"<<ProjClean(name,120)<<"\t"<<ProjClean(path,260)<<"\t"<<ProjClean(detail,300)<<"\n"; }
struct ProjRec{ long long t=0; std::string kind,name,path,detail; };
static std::vector<std::string> ProjSplit(const std::string& l){ std::vector<std::string> c; std::string x; for(char ch:l){ if(ch=='\t'){ c.push_back(x); x.clear(); } else x.push_back(ch); } c.push_back(x); return c; }
static std::vector<ProjRec> ProjRead(){ std::vector<ProjRec> v; std::ifstream f(ProjFile(),std::ios::binary); std::string l; while(std::getline(f,l)){ while(!l.empty()&&l.back()=='\r') l.pop_back(); std::vector<std::string> c=ProjSplit(l); if(c.size()>=5){ ProjRec r; r.t=atoll(c[0].c_str()); r.kind=c[1]; r.name=c[2]; r.path=c[3]; r.detail=c[4]; v.push_back(r); } } return v; }
static long long FileEpoch(const fs::path& p){ WIN32_FILE_ATTRIBUTE_DATA d; if(!GetFileAttributesExW(p.c_str(),GetFileExInfoStandard,&d)) return 0; ULONGLONG t=((ULONGLONG)d.ftLastWriteTime.dwHighDateTime<<32)|d.ftLastWriteTime.dwLowDateTime; return t>116444736000000000ULL?(long long)((t-116444736000000000ULL)/10000000ULL):0; }
static std::string ProjDate(long long t){ if(t<=0) return "date not recorded"; time_t tt=(time_t)t; struct tm m; if(localtime_s(&m,&tt)!=0) return "date not recorded"; char b[32]; std::strftime(b,sizeof b,"%Y-%m-%d %H:%M",&m); return b; }
static std::string ProjFacts(){
    std::vector<ProjRec> v=ProjRead(); bool hasFolder=false; for(auto& r:v) if(r.kind=="folder") hasFolder=true;
    if(!hasFolder){ std::ifstream f(appDataDir()/"Brain"/"learned_facts.tsv",std::ios::binary); std::string l; std::vector<ProjRec> old; const std::string pre="what do you know about the game folder ";   // folders scanned before the record existed were taught to the Brain: the newest one is the last line
        while(std::getline(f,l)){ std::vector<std::string> c=ProjSplit(l); if(c.size()>=3&&c[1].compare(0,pre.size(),pre)==0){ ProjRec r; r.kind="folder"; r.name=c[1].substr(pre.size()); while(!r.name.empty()&&(r.name.back()=='?'||r.name.back()==' '||r.name.back()=='\r')) r.name.pop_back(); r.detail=c[2]; while(!r.detail.empty()&&r.detail.back()=='\r') r.detail.pop_back(); old.push_back(r); } }
        if(!old.empty()) v.insert(v.begin(),old.begin(),old.end()); }
    auto last=[&](const char* k)->const ProjRec*{ const ProjRec* r=nullptr; for(auto& x:v) if(x.kind==k) r=&x; return r; };
    std::vector<std::pair<long long,std::string>> ln;
    if(const ProjRec* r=last("note")) ln.push_back({r->t,"Task game, told by the owner: "+r->name+" ("+ProjDate(r->t)+").\n"});
    if(const ProjRec* r=last("folder")) ln.push_back({r->t,"Last scanned game folder: "+r->name+(r->path.empty()?std::string():" ("+r->path+")")+", "+ProjDate(r->t)+". "+r->detail+"\n"});
    if(const ProjRec* r=last("exe")) ln.push_back({r->t,"Last scanned game program: "+r->name+", "+ProjDate(r->t)+". "+r->detail+"\n"});
    if(const ProjRec* r=last("mod")) ln.push_back({r->t,"Last mod project made: "+r->name+", "+ProjDate(r->t)+". "+r->detail+"\n"});
    if(const ProjRec* r=last("idea")) ln.push_back({r->t,"Last idea the owner approved: "+r->name+", "+ProjDate(r->t)+".\n"});
    std::stable_sort(ln.begin(),ln.end(),[](const std::pair<long long,std::string>& x,const std::pair<long long,std::string>& y){ return x.first>y.first; });
    std::string o; if(!ln.empty()) o="(newest first)\n"; for(auto& l:ln) o+=l.second;
    { std::vector<std::pair<long long,std::string>> mods; std::error_code ec; for(fs::directory_iterator it(ModsRoot(),ec),end; !ec&&it!=end; it.increment(ec)){ std::error_code e2; if(it->is_directory(e2)) mods.push_back({FileEpoch(it->path()),pathToUtf8(it->path().filename())}); }
        std::sort(mods.rbegin(),mods.rend()); if(!mods.empty()){ o+="Mod projects on this PC, newest first: "; for(size_t i=0;i<mods.size()&&i<5;i++) o+=(i?", ":"")+mods[i].second+" ("+ProjDate(mods[i].first)+")"; o+=".\n"; } }
    return o; }
static std::string ProjBlock(){ std::string f=ProjFacts(); if(f.empty()) return "---PROJECT---\nNo game or mod project is recorded yet. Do not assume any game; ask the owner which game this is about.\n---ENDPROJECT---\n"; for(size_t p=0;(p=f.find("---",p))!=std::string::npos;){ f.replace(p,3,"- -"); p+=3; } return "---PROJECT---\n"+f+"---ENDPROJECT---\n"; }
static std::string g_projNoted;
static std::string TakeProjNoted(){ std::string t=g_projNoted; g_projNoted.clear(); return t; }
static bool ProjCommand(const std::string& q,const std::string& low){
    if(q.size()>600) return false; bool isQ=q.find('?')!=std::string::npos; auto has=[&](const char* s){ return low.find(s)!=std::string::npos; };
    auto trim=[](std::string s){ size_t a=s.find_first_not_of(" \t\"'`"); if(a==std::string::npos) return std::string(); s=s.substr(a); while(!s.empty()&&(s.back()==' '||s.back()=='\t'||s.back()=='"'||s.back()=='\''||s.back()=='`'||s.back()=='\r')) s.pop_back(); return s; };
    // 1) the owner says which game the task is for: remember it (project record + Brain) and never assume Final Fantasy XIII
    static const char* pre[]={"this task is for ","this project is for ","this mod is for ","the task is for ","the game is ","we are working on ","we're working on ","i am working on ","i'm working on ","our game is "};
    for(const char* p:pre){ size_t at=low.find(p); if(at==std::string::npos) continue; std::string before=low.substr(0,at); if(before.find('?')!=std::string::npos||before.find("what ")!=std::string::npos||before.find("which ")!=std::string::npos||before.find("tell me")!=std::string::npos||before.find("how ")!=std::string::npos||before.find("if ")!=std::string::npos) continue;
        std::string tail=q.substr(at+std::strlen(p)); size_t cut=tail.find_first_of(".!?,;\n"); if(cut!=std::string::npos) tail.resize(cut); for(const char* sep:{" it's not "," it is not "," and "," because "}){ size_t k=pg::toLower(tail).find(sep); if(k!=std::string::npos) tail.resize(k); } tail=trim(tail);
        std::string tl=pg::toLower(tail); for(const char* g:{"the game ","game ","a game called ","the game called "}){ size_t gl=std::strlen(g); if(tl.compare(0,gl,g)==0){ tail=trim(tail.substr(gl)); break; } }
        if(tail.size()<2||tail.size()>80) continue; ProjLog("note",tail,"",Brief(q,200)); BrainLearn("which game is the owner's current task for?","The owner said the current task is for the game "+tail+". It is not necessarily Final Fantasy XIII: never assume that.");
        g_projNoted="(Noted: the current task is for \""+tail+"\". It is saved in my project record and in my memory, and I will not assume Final Fantasy XIII.)\n\n";
        if(q.size()<140&&!isQ){ LoungeAppend("You: "+q+"\n"+g_projNoted); g_projNoted.clear(); return true; } return false; }
    // 2) the owner tells me the last scanned folder (a correction): record it
    if(!isQ&&has("last scanned")&&has(" is ")&&q.size()<400){ size_t at=low.find(" is "); std::string name=q.substr(at+4), path; size_t pp=pg::toLower(name).find(" from path "); if(pp!=std::string::npos){ path=trim(name.substr(pp+11)); name.resize(pp); } else { size_t pa=pg::toLower(name).find(" at "); if(pa!=std::string::npos){ path=trim(name.substr(pa+4)); name.resize(pa); } } name=trim(name); if(name.size()>=2&&name.size()<=100){ ProjLog("folder",name,path,"told by the owner"); BrainLearn("what is the last game folder Sogeking scanned?","The owner confirmed it is "+name+"."); LoungeAppend("You: "+q+"\nNoted: the last scanned game folder is \""+name+"\". It is saved in my project record and in my memory.\n\n"); return true; } }
    // 3) questions about the current game, task, project or last scan: answer from the record, not from a guess
    if(q.size()>=260) return false;
    bool ask=has("last scanned")||has("last scan")||has("scanned game")||has("current project")||has("current task")||has("working on")||has("left off")||has("what project")||has("what task")||has("what are we doing")||((has("what game")||has("which game")||has("name of the game")||has("game name")||has("what is the game"))&&(has("last")||has("current")||has("scan")||has(" we ")||has(" our ")||has("asking")||has("working")));
    if(!ask) return false;
    LoungeAppend("You: "+q+"\n"); std::string f=ProjFacts();
    if(f.empty()) LoungeAppend("Sogeking: I have no record of a scanned game folder, game program or mod project yet, so I will not guess.\nPress Scan Game Folder on the Sogeking page, or tell me:  this task is for <game name>.\n\n");
    else LoungeAppend("Sogeking (from my project record, not a guess):\n"+f+"\n");
    return true; }
static std::string LoungeContext(bool scanFresh,const std::string& q=std::string()){
    int gi=GameFromText(q); if(gi<0) gi=g_cur; std::string c;
    if(!g_prof[gi].exe.empty()){ auto pp=ProfilePaths::forGameDir(g_prof[gi].exe.parent_path()); c="game="; c+=gameInfo(g_prof[gi].id)->displayName; c+="\nexe="+pathToUtf8(g_prof[gi].exe)+"\nconfig="+pathToUtf8(pp.config)+"\ngamedir="+pathToUtf8(pp.gameDir)+"\n"; }
    c+="games="; for(int i=0;i<3;i++){ c+=gameInfo(g_prof[i].id)->displayName; c+=g_prof[i].exe.empty()?" (not set up); ":" (set up); "; } c+="\n";
    if(!g_pcSpecs.empty()) c+="pc="+PcSpecsOneLine()+"\n";
    if(scanFresh) c+="scanfresh=1\n"; c+=MemBlock(q); c+=ProjBlock(); if(!g_lastScan.empty()) c+="---SCAN---\n"+g_lastScan; return c; }
static void LoungeAsk(const std::string& q,int who,bool scanFresh){
    g_askBusy=true; g_pendingQ=q; g_pendingWho=who; SetStatus("Thinking...");
    std::string ctx=LoungeContext(scanFresh,q), dir=pathToUtf8(appDataDir()/"Brain"); int learn=g_loungeLearn?1:0; HWND hw=g_hwnd; std::string mem; { size_t ma=ctx.find("---MEMORY---\n"), mb=ctx.find("---ENDMEMORY---"); if(ma!=std::string::npos&&mb!=std::string::npos&&mb>ma+13) mem=ctx.substr(ma+13,mb-ma-13); }
    std::thread([q,who,ctx,dir,learn,hw,mem](){ std::vector<char> out(32768); int ns=0; int n=pgbrain_chat(q.c_str(),who,ctx.c_str(),dir.c_str(),learn,out.data(),(int)out.size(),&ns);
        std::string* r=new std::string(n>0?std::string(out.data(),(size_t)n):std::string()); (void)mem; PostMessageW(hw,WM_APP_ANS,(WPARAM)ns,(LPARAM)r); }).detach();
}

// ---------------------------------------------------------------- Local AI: llama.cpp's own server runs on this PC (127.0.0.1 only), started and stopped by Poneglyph
// Nothing is downloaded by Poneglyph. The owner puts llama-server.exe and a .gguf model in %APPDATA%\Poneglyph\Brain\LocalAI. The Brain builds the prompt (question + its own notes) and checks the reply.
enum { WM_APP_LOCAL=WM_APP+8 };
static HANDLE g_srvProc=nullptr, g_srvJob=nullptr; static int g_srvPort=0; static DWORD g_srvLastUse=0; static std::mutex g_srvMx; static std::string g_localFallback; static bool g_localHinted=false;
static fs::path LocalAiDir(){ return appDataDir()/"Brain"/"LocalAI"; }
static fs::path FindFileIn(const fs::path& root,const wchar_t* name,int depth){
    std::error_code ec; if(!fs::is_directory(root,ec)) return fs::path();
    for(fs::directory_iterator it(root,ec),end; !ec&&it!=end; it.increment(ec)){ std::error_code e2; if(it->is_regular_file(e2)&&_wcsicmp(it->path().filename().c_str(),name)==0) return it->path(); }
    if(depth>0) for(fs::directory_iterator it(root,ec),end; !ec&&it!=end; it.increment(ec)){ std::error_code e2; if(it->is_directory(e2)){ fs::path r=FindFileIn(it->path(),name,depth-1); if(!r.empty()) return r; } }
    return fs::path(); }
static int ModelScore(const std::wstring& nm){ std::wstring l=nm; for(auto& c:l) c=(wchar_t)towlower(c); if(l==L"qwen2.5-coder-7b-instruct-q5_k_m.gguf") return 4; if(l.find(L"qwen2.5-coder-7b-instruct-q5_k_m")!=std::wstring::npos) return 3; if(l.find(L"qwen2.5-coder")!=std::wstring::npos) return 2; return 1; }
static fs::path FindModelFile(){   // first choice: qwen2.5-coder-7b-instruct-q5_k_m.gguf; otherwise any other .gguf (the lowest name wins). A split model is loaded from its first part.
    std::error_code ec; fs::path best; int bestScore=0; for(const fs::path& d:{LocalAiDir()/"Models",LocalAiDir()}){ if(!fs::is_directory(d,ec)) continue;
        for(fs::directory_iterator it(d,ec),end; !ec&&it!=end; it.increment(ec)){ std::error_code e2; if(!it->is_regular_file(e2)) continue; std::wstring ext=it->path().extension().wstring(); std::wstring nm=it->path().filename().wstring(); if(_wcsicmp(ext.c_str(),L".gguf")!=0||nm.find(L"mmproj")!=std::wstring::npos) continue;
            { std::wstring lw=nm; for(auto& c:lw) c=(wchar_t)towlower(c); if(lw.find(L"phi-3")!=std::wstring::npos||lw.find(L"phi3")!=std::wstring::npos) continue; }   // an old Phi-3 file is never used
            if(nm.find(L"-of-")!=std::wstring::npos&&nm.find(L"-00001-of-")==std::wstring::npos) continue; int sc=ModelScore(nm); if(sc>bestScore||(sc==bestScore&&it->path().filename()<best.filename())){ best=it->path(); bestScore=sc; } }
        if(!best.empty()) break; }
    return best; }
static bool IsOldModelName(const std::wstring& nm){ std::wstring l=nm; for(auto& c:l) c=(wchar_t)towlower(c); auto ends=[&](const wchar_t* e){ size_t n=wcslen(e); return l.size()>=n&&l.compare(l.size()-n,n,e)==0; }; if(ends(L".gguf")&&(l.find(L"phi-3")!=std::wstring::npos||l.find(L"phi3")!=std::wstring::npos)) return true; return ends(L".part")||ends(L".download"); }
static std::vector<fs::path> OldModelFiles(){ std::vector<fs::path> v; std::error_code ec; for(const fs::path& d:{LocalAiDir()/"Models",LocalAiDir()}){ if(!fs::is_directory(d,ec)) continue; for(fs::directory_iterator it(d,ec),end; !ec&&it!=end; it.increment(ec)){ std::error_code e2; if(it->is_regular_file(e2)&&IsOldModelName(it->path().filename().wstring())) v.push_back(it->path()); } } return v; }
static std::string PurgeOldModels(){ std::error_code ec; int n=0; unsigned long long bytes=0; for(auto& f:OldModelFiles()){ auto sz=fs::file_size(f,ec); if(fs::remove(f,ec)){ n++; bytes+=ec?0:sz; } } return n?"Removed "+std::to_string(n)+" old file(s) ("+std::to_string(bytes/1048576)+" MB freed).":std::string("Nothing old to remove."); }
static std::string LocalSetupText(){
    std::error_code ec; fs::create_directories(LocalAiDir()/"Models",ec); fs::path exe=FindFileIn(LocalAiDir(),L"llama-server.exe",2), model=FindModelFile();
    std::string t="Helper: Local AI is ON. A language model runs on this PC only (127.0.0.1): no account, no internet, nothing leaves your computer. It starts the first time it is needed and stops when a game runs, after 10 idle minutes, or when you quit.\n";
    if(!exe.empty()&&!model.empty()) return t+"Found: "+pathToUtf8(exe.filename())+" and model "+pathToUtf8(model.filename())+". Ready.\n\n";
    t+="Setup (one time, easiest): type  localai install  and I will download both pieces for you: llama.cpp (about 25 MB, from GitHub, checked against its published checksum) and the Qwen 2.5 Coder 7B model (about 5.4 GB, one file, from Hugging Face). I ask you before each download.\nOr by hand: put the llama.cpp Windows CPU zip contents in "+pathToUtf8(LocalAiDir())+" and one .gguf model in "+pathToUtf8(LocalAiDir()/"Models")+".\n";
    if(!OldModelFiles().empty()) t+="Old Phi-3 or half-finished download files are in the Local AI folder. They are never used. Type  localai clean  and I remove them after you say yes.\n"; t+=std::string(exe.empty()?"  Missing now: llama-server.exe\n":"")+(model.empty()?"  Missing now: a .gguf model file\n":"")+"Type  localai folder  to open the folder.\n\n"; return t; }
static bool LocalAlive(){ return g_srvProc&&WaitForSingleObject(g_srvProc,0)==WAIT_TIMEOUT; }
static void LocalStop(){ std::lock_guard<std::mutex> lk(g_srvMx); if(g_srvProc){ if(WaitForSingleObject(g_srvProc,0)==WAIT_TIMEOUT){ TerminateProcess(g_srvProc,0); WaitForSingleObject(g_srvProc,3000); } CloseHandle(g_srvProc); g_srvProc=nullptr; } if(g_hwnd) KillTimer(g_hwnd,89); }
static bool LocalStart(std::string& err){
    std::lock_guard<std::mutex> lk(g_srvMx); if(LocalAlive()) return true; if(g_srvProc){ CloseHandle(g_srvProc); g_srvProc=nullptr; }
    fs::path exe=FindFileIn(LocalAiDir(),L"llama-server.exe",2), model=FindModelFile();
    if(exe.empty()||model.empty()){ err=std::string("Local AI is not set up yet: ")+(exe.empty()?"llama-server.exe is missing":"no .gguf model file found")+". Type  localai install  and I will download it for you, or pick Helper: Off."; return false; }
    g_srvPort=20000+(int)(GetTickCount()%9000); unsigned thr=std::max(2u,std::thread::hardware_concurrency()/2);
    std::wstring cmd=L"\""+exe.wstring()+L"\" -m \""+model.wstring()+L"\" --host 127.0.0.1 --port "+std::to_wstring(g_srvPort)+L" --ctx-size 8192 -ngl 99 --repeat-penalty 1.1 --repeat-last-n 64 -np 1 -t "+std::to_wstring(thr)+(ModelScore(model.filename().wstring())>=2?std::wstring(L" --chat-template chatml"):std::wstring());
    std::vector<wchar_t> buf(cmd.begin(),cmd.end()); buf.push_back(0); STARTUPINFOW si{}; si.cb=sizeof si; PROCESS_INFORMATION pi{}; std::wstring wd=exe.parent_path().wstring();
    if(!CreateProcessW(nullptr,buf.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW|BELOW_NORMAL_PRIORITY_CLASS,nullptr,wd.c_str(),&si,&pi)){ err="Windows could not start llama-server.exe (error "+std::to_string((unsigned long)GetLastError())+")."; return false; }
    CloseHandle(pi.hThread); g_srvProc=pi.hProcess;
    if(!g_srvJob){ g_srvJob=CreateJobObjectW(nullptr,nullptr); if(g_srvJob){ JOBOBJECT_EXTENDED_LIMIT_INFORMATION jl{}; jl.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(g_srvJob,JobObjectExtendedLimitInformation,&jl,sizeof jl); } }
    if(g_srvJob) AssignProcessToJobObject(g_srvJob,g_srvProc);   // if Poneglyph ever dies, Windows closes the model too
    return true; }
static void LocalIdleCheck(){ if(!LocalAlive()){ LocalStop(); return; } if(g_running||g_mon.on||(GetTickCount()-g_srvLastUse)>10u*60u*1000u) LocalStop(); }
static bool HttpLocal(int port,const wchar_t* path,bool post,const std::string& body,std::string& resp,DWORD& status,std::string& err,DWORD recvMs){
    resp.clear(); status=0; HINTERNET s0=WinHttpOpen(L"Poneglyph/1.0",WINHTTP_ACCESS_TYPE_NO_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0); if(!s0){ err="Windows networking could not start."; return false; }
    WinHttpSetTimeouts(s0,2000,2000,10000,(int)recvMs); HINTERNET c=WinHttpConnect(s0,L"127.0.0.1",(INTERNET_PORT)port,0); HINTERNET r=c?WinHttpOpenRequest(c,post?L"POST":L"GET",path,nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,0):nullptr; bool ok=false;
    if(r){ const wchar_t* hd=post?L"content-type: application/json\r\n":WINHTTP_NO_ADDITIONAL_HEADERS; BOOL sent=WinHttpSendRequest(r,hd,post?(DWORD)-1L:0,post?(LPVOID)body.data():WINHTTP_NO_REQUEST_DATA,post?(DWORD)body.size():0,post?(DWORD)body.size():0,0);
        if(sent&&WinHttpReceiveResponse(r,nullptr)){ DWORD sz=sizeof status; WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&sz,WINHTTP_NO_HEADER_INDEX);
            for(;;){ DWORD av=0; if(!WinHttpQueryDataAvailable(r,&av)||!av) break; std::string buf(av,'\0'); DWORD got=0; if(!WinHttpReadData(r,&buf[0],av,&got)||!got) break; resp.append(buf,0,got); if(resp.size()>2000000) break; } ok=true; }
        else err="The local model is not answering yet."; }
    else err="Could not open the local connection.";
    if(r) WinHttpCloseHandle(r); if(c) WinHttpCloseHandle(c); WinHttpCloseHandle(s0); return ok; }
static void WebAsk(const std::string& q,int who);
static bool g_wideWeb=false;
static std::string WebGather(const std::string& clean,std::string& sources);
// asks the running local model and waits for the answer (used by the chat and by Train Brain Now); blocks, so call it from a worker thread
static bool LocalGenerate(const std::string& q,int who,const std::string& ctx,const std::string& dir,int port,HANDLE proc,std::string& text,bool& grounded,std::string& err){
    std::string resp; DWORD st=0; DWORD t0=GetTickCount(); text.clear(); grounded=false;
    for(;;){ if(WaitForSingleObject(proc,0)!=WAIT_TIMEOUT){ err="the model could not be loaded (the file may be damaged, or it is not a GGUF model)"; return false; }
        if(HttpLocal(port,L"/health",false,std::string(),resp,st,err,3000)&&st==200) break; if(GetTickCount()-t0>240000){ err="the model took too long to load"; return false; } Sleep(1000); }
    std::vector<char> rb(65536); int n=pgbrain_local_request(q.c_str(),who,ctx.c_str(),dir.c_str(),rb.data(),(int)rb.size()); if(n<=0){ err="the question could not be prepared"; return false; }
    err.clear(); if(!HttpLocal(port,L"/v1/chat/completions",true,std::string(rb.data(),(size_t)n),resp,st,err,240000)||st!=200){ if(err.empty()) err="the model answered with error "+std::to_string((unsigned long)st); return false; }
    std::vector<char> ob(16384); int g=0; int m=pgbrain_local_finish(q.c_str(),resp.c_str(),ob.data(),(int)ob.size(),&g); if(m<=0){ err="the model gave no usable answer (or tried to claim it changed something)"; return false; }
    text.assign(ob.data(),(size_t)m); grounded=g!=0; return true; }
static void LocalAsk(const std::string& q,int who,const std::string& fallback,bool web){
    g_localFallback=fallback;
    if(g_running||g_mon.on){ LoungeAppend(fallback+"\n\n(Local AI is paused while a game is running, so the game keeps all the CPU.)\n\n"); return; }
    std::string err; if(!LocalStart(err)){ LoungeAppend(fallback+"\n\n("+err+")\n\n"); if(web) WebAsk(q,who); return; }
    g_netBusy=true; g_srvLastUse=GetTickCount(); SetTimer(g_hwnd,89,60000,nullptr);
    g_netLabel=std::string(who==1?"Sogeking":who==2?"Poneglyph and Sogeking":"Poneglyph")+(web?" (local AI + web): ":" (local AI): ");
    SetStatus(web?"Searching the web, then the local AI writes the answer (the first answer waits for the model to load)...":"Local AI is thinking (the first answer waits for the model to load)...",true);
    int port=g_srvPort; HANDLE proc=g_srvProc; std::string ctx=std::string(g_codeNext?"mode=code\n":"")+LoungeContext(false,q), dir=pathToUtf8(appDataDir()/"Brain"), clean=pg::sanitizeText(q,NetNames()); HWND hw=g_hwnd; std::string att=g_attachText; g_codeNext=false;
    WsLog("asking the local AI: "+q.substr(0,80)+(web?" (with web pages)":""),who);
    std::thread([q,who,web,port,proc,ctx,dir,clean,hw,att](){
        std::string text,err,srcs,wn,c2=ctx; bool g=false; if(!att.empty()){ size_t sp=c2.find("---SCAN---"); std::string sec="---ATTACH---\n"+att+"\n---ENDATTACH---\n"; if(sp==std::string::npos) c2+=sec; else c2.insert(sp,sec); }
        if(web){ wn=WebGather(clean,srcs); if(!wn.empty()){ size_t sp=c2.find("---SCAN---"); std::string sec="---WEB---\n"+wn+"\n---ENDWEB---\n"; if(sp==std::string::npos) c2+=sec; else c2.insert(sp,sec); } }
        int code=0; if(LocalGenerate(q,who,c2,dir,port,proc,text,g,err)){ code=!wn.empty()?3:g?2:web?4:1; if(code==3) text+="\n\nSources I read (open one with  open <address>):\n"+srcs; }
        PostMessageW(hw,WM_APP_LOCAL,(WPARAM)code,(LPARAM)new std::string(code?text:err)); }).detach();
}
// ---------------------------------------------------------------- Local AI installer: downloads the two things Local AI needs, only when the owner types "localai install"
// 1) llama.cpp release b13171, Windows CPU x64 zip (from GitHub), checked against its published SHA-256 before it is unpacked.
// 2) Qwen 2.5 Coder 7B Instruct, Q5_K_M, one single file (about 5.4 GB, from Bartowski's Hugging Face repository), downloaded as .download and renamed only when complete, checked for size and the GGUF header.
enum { WM_APP_DL=WM_APP+9 };
static bool g_dlBusy=false;
static const wchar_t* kLlamaUrl=L"https://github.com/ggml-org/llama.cpp/releases/download/b13171/llama-b13171-bin-win-cpu-x64.zip";
static const char* kLlamaSha="5d91f747a77f5418ba825ec7f6b7a51c31fdbada720a51ad6ba3c3982525fbef";
static const wchar_t* kModelUrl=L"https://huggingface.co/bartowski/Qwen2.5-Coder-7B-Instruct-GGUF/resolve/main/Qwen2.5-Coder-7B-Instruct-Q5_K_M.gguf";
static const wchar_t* kModelName=L"qwen2.5-coder-7b-instruct-q5_k_m.gguf";
static bool Sha256File(const fs::path& f,std::string& hex){
    HCRYPTPROV pv=0; HCRYPTHASH h=0; bool ok=false;
    if(!CryptAcquireContextW(&pv,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT)) return false;
    if(CryptCreateHash(pv,CALG_SHA_256,0,0,&h)){
        FILE* fp=_wfopen(f.c_str(),L"rb");
        if(fp){ std::vector<BYTE> b(1<<20); size_t n; ok=true; while((n=fread(b.data(),1,b.size(),fp))>0){ if(!CryptHashData(h,b.data(),(DWORD)n,0)){ ok=false; break; } } fclose(fp);
            if(ok){ BYTE d[32]; DWORD dl=32; if(CryptGetHashParam(h,HP_HASHVAL,d,&dl,0)&&dl==32){ static const char* hx="0123456789abcdef"; hex.clear(); for(int i=0;i<32;i++){ hex+=hx[d[i]>>4]; hex+=hx[d[i]&15]; } } else ok=false; } }
        CryptDestroyHash(h); }
    CryptReleaseContext(pv,0); return ok; }
static bool DownloadFile(const std::wstring& url,const fs::path& dest,const std::string& label,HWND hw,std::string& err){
    URL_COMPONENTSW uc{}; uc.dwStructSize=sizeof uc; wchar_t host[256]={0}, path[2048]={0}; uc.lpszHostName=host; uc.dwHostNameLength=256; uc.lpszUrlPath=path; uc.dwUrlPathLength=2048;
    if(!WinHttpCrackUrl(url.c_str(),0,0,&uc)){ err="the download address is not valid"; return false; }
    HINTERNET s0=WinHttpOpen(L"Poneglyph/1.0",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0); if(!s0){ err="Windows networking could not start"; return false; }
    WinHttpSetTimeouts(s0,15000,15000,30000,60000);
    HINTERNET c=WinHttpConnect(s0,host,uc.nPort,0); HINTERNET r=c?WinHttpOpenRequest(c,L"GET",path,nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):nullptr; bool ok=false;
    fs::path part=dest; part+=L".download";
    if(r&&WinHttpSendRequest(r,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)&&WinHttpReceiveResponse(r,nullptr)){
        DWORD st=0,sz=sizeof st; WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&st,&sz,WINHTTP_NO_HEADER_INDEX);
        unsigned long long cl=0; { wchar_t clb[40]={0}; DWORD cs=sizeof clb-2; if(WinHttpQueryHeaders(r,WINHTTP_QUERY_CONTENT_LENGTH,WINHTTP_HEADER_NAME_BY_INDEX,clb,&cs,WINHTTP_NO_HEADER_INDEX)) cl=_wcstoui64(clb,nullptr,10); }
        if(st!=200) err="the server answered with error "+std::to_string((unsigned long)st);
        else { FILE* fp=_wfopen(part.c_str(),L"wb"); if(!fp) err="could not write to "+pathToUtf8(part);
            else { unsigned long long got=0; DWORD tick=GetTickCount(); std::vector<char> b(256*1024); bool good=true;
                for(;;){ DWORD av=0; if(!WinHttpQueryDataAvailable(r,&av)){ good=false; err="the connection was lost"; break; } if(!av) break; DWORD rd=0; if(av>b.size()) av=(DWORD)b.size();
                    if(!WinHttpReadData(r,b.data(),av,&rd)){ good=false; err="the connection was lost"; break; } if(!rd) break;
                    if(fwrite(b.data(),1,rd,fp)!=rd){ good=false; err="the disk is full or not writable"; break; } got+=rd;
                    if(GetTickCount()-tick>700){ tick=GetTickCount(); std::string m="Downloading "+label+": "+std::to_string(got/1048576)+" MB"+(cl?" of "+std::to_string((unsigned long long)cl/1048576)+" MB ("+std::to_string(got*100/cl)+"%)":std::string()); PostMessageW(hw,WM_APP_DL,0,(LPARAM)new std::string(m)); } }
                fclose(fp); if(good&&cl&&got!=cl){ good=false; err="the download ended early"; } if(good&&!got){ good=false; err="the server sent nothing"; }
                if(good){ if(!MoveFileExW(part.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){ good=false; err="could not finish the file"; } else ok=true; }
                if(!good){ std::error_code ec; fs::remove(part,ec); } } } }
    else err="could not reach "+std::string(url.begin(),url.end()).substr(0,60)+" (check your internet connection)";
    if(r) WinHttpCloseHandle(r); if(c) WinHttpCloseHandle(c); WinHttpCloseHandle(s0); return ok; }
static void LocalInstall(){
    if(g_dlBusy){ LoungeAppend("The Local AI download is already running. Progress is shown in the status bar.\n\n"); return; }
    if(g_running||g_mon.on){ LoungeAppend("A game is running, so I will not start a big download now. Try again after the game closes.\n\n"); return; }
    { bool nE=FindFileIn(LocalAiDir(),L"llama-server.exe",2).empty(), nM=FindModelFile().empty(); auto junk=OldModelFiles();
      if(!nE&&!nM&&junk.empty()){ LoungeAppend("Local AI is already installed (llama-server and the model are in place).\n\n"); return; }
      if(!junk.empty()){ std::string l; for(size_t k=0;k<junk.size()&&k<8;k++) l+="  "+pathToUtf8(junk[k].filename())+"\n"; if(Ask("Clean up old Local AI files?","These old or half-finished files are in the Local AI folder (Phi-3 is no longer used by Poneglyph):\n"+l+"\nDelete them now?")) LoungeAppend(PurgeOldModels()+"\n\n"); }
      if(nE||nM){ std::string what=std::string(nE?"llama.cpp (about 25 MB, from GitHub, checksum verified)":"")+(nE&&nM?" and ":"")+(nM?"the Qwen 2.5 Coder 7B model (about 5.4 GB, one file, from huggingface.co/bartowski)":""); if(!Ask("Download Local AI?","Poneglyph will download "+what+" into:\n"+pathToUtf8(LocalAiDir())+"\n\nNothing else on your PC is changed. Continue?")){ LoungeAppend("Download cancelled. Nothing was downloaded.\n\n"); return; } } else return; }
    LocalStop(); g_dlBusy=true; HWND hw=g_hwnd; fs::path dir=LocalAiDir();
    LoungeAppend("Local AI install started. Nothing is changed outside "+pathToUtf8(dir)+". You can keep chatting; progress shows in the status bar.\n\n");
    std::thread([hw,dir](){
        std::string err,done; bool ok=true; std::error_code ec; fs::create_directories(dir/"Models",ec);
        bool needExe=FindFileIn(dir,L"llama-server.exe",2).empty(), needModel=FindModelFile().empty();
        ULARGE_INTEGER fr{}; GetDiskFreeSpaceExW(dir.c_str(),&fr,nullptr,nullptr);
        if(needModel&&fr.QuadPart<8ull*1024*1024*1024){ ok=false; err="Not enough free disk space: the model needs about 5.4 GB and I want 8 GB free on the drive that holds "+pathToUtf8(dir)+"."; }
        if(ok&&needExe){ fs::path zip=dir/"llama-cpp-b13171-win-cpu-x64.zip";
            if(!DownloadFile(kLlamaUrl,zip,"llama.cpp",hw,err)){ ok=false; err="llama.cpp download failed: "+err; }
            else { std::string hex; if(!Sha256File(zip,hex)||hex!=kLlamaSha){ ok=false; err="The llama.cpp file did not match its published checksum, so I deleted it and did NOT use it."; fs::remove(zip,ec); }
                else { PostMessageW(hw,WM_APP_DL,0,(LPARAM)new std::string("Unpacking llama.cpp...")); wchar_t sysd[MAX_PATH]={0}; GetSystemDirectoryW(sysd,MAX_PATH);
                    fs::path out=dir/"llama.cpp"; fs::create_directories(out,ec); std::wstring cmd=L"\""+std::wstring(sysd)+L"\\tar.exe\" -xf \""+zip.wstring()+L"\" -C \""+out.wstring()+L"\"";
                    std::vector<wchar_t> cb(cmd.begin(),cmd.end()); cb.push_back(0); STARTUPINFOW si{}; si.cb=sizeof si; PROCESS_INFORMATION pi{};
                    if(CreateProcessW(nullptr,cb.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){ WaitForSingleObject(pi.hProcess,120000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
                    fs::remove(zip,ec); if(FindFileIn(dir,L"llama-server.exe",2).empty()){ ok=false; err="I downloaded llama.cpp but could not unpack it (Windows tar.exe is needed). Unzip the file yourself into "+pathToUtf8(dir)+"."; } else done+="llama.cpp installed (checksum verified). "; } } }
        if(ok&&needModel){ fs::path mp=dir/"Models"/kModelName;
            if(!DownloadFile(kModelUrl,mp,"model Qwen 2.5 Coder 7B (about 5.4 GB)",hw,err)){ ok=false; err="model download failed: "+err; }
            else { std::error_code e2; auto sz=fs::file_size(mp,e2); char mg[4]={0}; FILE* fp=_wfopen(mp.c_str(),L"rb"); if(fp){ fread(mg,1,4,fp); fclose(fp); }
                if(e2||sz<4000ull*1024*1024||memcmp(mg,"GGUF",4)!=0){ ok=false; err="The model file looks wrong (too small or not a GGUF file), so I deleted it."; fs::remove(mp,ec); } else done+="Model installed (Qwen 2.5 Coder 7B, Q5_K_M). "; } }
        std::string msg=ok?("Local AI install finished. "+done+"Nothing else was changed. Choose Helper: Local AI and ask me something I have no notes for. The first answer is slow while the model loads."):("Local AI install stopped: "+err+" Whatever was already installed is kept. Type  localai install  to try again.");
        PostMessageW(hw,WM_APP_DL,ok?1:2,(LPARAM)new std::string(msg)); }).detach(); }

// ---------------------------------------------------------------- Web: search the whole internet (not one site), with a safety check on every address
// Only your question leaves this PC (names, drive paths, IPs, e-mails and secrets removed first). Search results come from SearXNG (an open-source meta-search engine; the address is yours to set with  searxng <address> ). Every address gets a basic check:
// obvious dangers are blocked (your own network, local files), suspicious ones are marked CAUTION and open only if you type  allow N.  Pages are shown as plain text only: nothing is run or downloaded.
enum { WM_APP_WEB=WM_APP+10 };
struct WebHit { std::string title,url,snippet,why; int verdict=0; };      // verdict: 0 no warning signs, 1 caution, 2 blocked
struct WebOut { std::string text; bool setHits=false; std::vector<WebHit> hits; };
static std::vector<WebHit> g_webHits; static bool g_webBusy=false;
static const wchar_t* kWebUA=L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) Poneglyph/1.0";
static std::string UrlDec(const std::string& s){ std::string o; for(size_t i=0;i<s.size();i++){ if(s[i]=='%'&&i+2<s.size()&&isxdigit((unsigned char)s[i+1])&&isxdigit((unsigned char)s[i+2])){ o+=(char)strtol(s.substr(i+1,2).c_str(),nullptr,16); i+=2; } else if(s[i]=='+') o+=' '; else o+=s[i]; } return o; }
static std::string HtmlText(const std::string& h0){
    std::string h=h0, low=pg::toLower(h0); std::string o; size_t i=0;
    while(i<h.size()){
        if(h[i]=='<'){ bool skip=false; for(const char* t:{"<script","<style","<noscript","<svg","<head"}){ if(low.compare(i,strlen(t),t)==0){ std::string cl=std::string("</")+(t+1)+">"; size_t e=low.find(cl,i); i=e==std::string::npos?h.size():e+cl.size(); skip=true; break; } } if(skip){ o+=' '; continue; }
            size_t e=h.find('>',i); if(e==std::string::npos) break; i=e+1; o+=' '; continue; }
        if(h[i]=='&'){ size_t e=h.find(';',i); if(e!=std::string::npos&&e-i<9){ std::string en=h.substr(i+1,e-i-1); std::string r; if(en=="amp") r="&"; else if(en=="lt") r="<"; else if(en=="gt") r=">"; else if(en=="quot") r="\""; else if(en=="nbsp") r=" "; else if(en=="apos"||en=="#39"||en=="#x27") r="'"; else if(en.size()>1&&en[0]=='#'){ unsigned cp=en[1]=='x'?(unsigned)strtoul(en.c_str()+2,nullptr,16):(unsigned)strtoul(en.c_str()+1,nullptr,10); if(cp>31&&cp<0x110000) Utf8Add(r,cp); } if(!r.empty()){ o+=r; i=e+1; continue; } } }
        o+=h[i++]; }
    std::string c; bool sp=true; for(char ch:o){ if(ch=='\n'||ch=='\r'||ch=='\t'||ch==' '){ if(!sp) c+=' '; sp=true; } else { c+=ch; sp=false; } } while(!c.empty()&&c.back()==' ') c.pop_back(); return c; }
static bool UrlParts(const std::string& url,std::string& scheme,std::string& host,int& port,bool& hasUser){
    size_t p=url.find("://"); if(p==std::string::npos) return false; scheme=pg::toLower(url.substr(0,p)); size_t a=p+3, e=url.find_first_of("/?#",a); std::string au=url.substr(a,e==std::string::npos?std::string::npos:e-a);
    hasUser=false; size_t at=au.rfind('@'); if(at!=std::string::npos){ hasUser=true; au=au.substr(at+1); }
    port=0; if(!au.empty()&&au[0]=='['){ host=au; return !host.empty(); }
    size_t c=au.rfind(':'); if(c!=std::string::npos){ port=atoi(au.c_str()+c+1); au=au.substr(0,c); } host=pg::toLower(au); while(!host.empty()&&host.back()=='.') host.pop_back(); return !host.empty(); }
static bool HostEndsWith(const std::string& h,const char* suf){ std::string s=suf; return h==s||(h.size()>s.size()&&h.compare(h.size()-s.size(),s.size(),s)==0&&h[h.size()-s.size()-1]=='.'); }
static int WebVerdict(const std::string& url,std::string& why){
    std::string sc,h; int port=0; bool user=false; if(!UrlParts(url,sc,h,port,user)){ why="this is not a normal web address"; return 2; }
    if(sc!="http"&&sc!="https"){ why="only web pages (http/https) are opened, never files or programs"; return 2; }
    if(h[0]=='['){ why="IPv6 numeric addresses are not opened"; return 2; }
    bool ip=!h.empty()&&h.find_first_not_of("0123456789.")==std::string::npos;
    if(ip){ int a=0,b=0,c=0,d=0; if(sscanf(h.c_str(),"%d.%d.%d.%d",&a,&b,&c,&d)==4){ if(a==10||a==127||a==0||(a==169&&b==254)||(a==192&&b==168)||(a==172&&b>=16&&b<=31)||a>=224){ why="this points inside your own network or is not a public address"; return 2; } } else { why="not a valid address"; return 2; } why="a raw numeric address instead of a site name (scam sites often do this)"; return 1; }
    if(h=="localhost"||h.find('.')==std::string::npos||HostEndsWith(h,"local")||HostEndsWith(h,"internal")||HostEndsWith(h,"lan")||HostEndsWith(h,"home")){ why="this points inside your own network"; return 2; }
    if(user){ why="the address hides the real site behind an @ trick"; return 1; }
    static const char* good[]={"wikipedia.org","github.com","githubusercontent.com","steampowered.com","steamcommunity.com","nexusmods.com","pcgamingwiki.com","microsoft.com","gog.com","reddit.com","stackoverflow.com","mozilla.org","nvidia.com","amd.com","intel.com","fandom.com","moddb.com","square-enix-games.com","square-enix.com","gamespot.com","ign.com","eurogamer.net","rockpapershotgun.com","pcgamer.com","wikimedia.org","archive.org","python.org","cppreference.com","khronos.org","vulkan.org","kernel.org","debian.org","ubuntu.com","youtube.com","youtu.be","learn.microsoft.com","stackexchange.com"};
    std::string r; int v=0;
    if(sc=="http"){ r="the page is not encrypted (http)"; v=1; }
    if(port&&port!=80&&port!=443){ r=(r.empty()?"":r+"; ")+"unusual port number"; v=1; }
    for(const char* g:good) if(HostEndsWith(h,g)&&v==0){ why="well-known site"; return 0; }
    if(h.find("xn--")!=std::string::npos){ r=(r.empty()?"":r+"; ")+"look-alike letters in the name (punycode)"; v=1; }
    size_t dot=h.rfind('.'); std::string tld=h.substr(dot+1);
    static const char* badtld[]={"zip","mov","tk","ml","ga","cf","gq","top","xyz","click","country","kim","work","loan","download","stream","review","racing","win","bid","men","party","science","gdn","icu","cyou","buzz","rest","monster","cam","sbs","cfd"};
    for(const char* t:badtld) if(tld==t){ r=(r.empty()?"":r+"; ")+"the ending ."+tld+" is common on scam and junk sites"; v=1; break; }
    int labels=1; for(char ch:h) if(ch=='.') labels++; int hy=0; for(char ch:h) if(ch=='-') hy++; if(labels>4||hy>3){ r=(r.empty()?"":r+"; ")+"unusually long or dashed name"; v=1; }
    static const char* shorts[]={"bit.ly","tinyurl.com","t.co","goo.gl","is.gd","cutt.ly","ow.ly","rb.gy","shorturl.at"}; for(const char* s:shorts) if(HostEndsWith(h,s)){ r=(r.empty()?"":r+"; ")+"a link shortener hides the real destination"; v=1; }
    static const char* kw[]={"crack","keygen","freerobux","free-robux","hacktool","hack-tool","nulled","warez","giftcard","free-vbucks","generator"}; for(const char* k:kw) if(h.find(k)!=std::string::npos){ r=(r.empty()?"":r+"; ")+"the name suggests cracks, cheats or free-money tricks"; v=1; break; }
    why=v?r:"no warning signs found (a basic check, not a guarantee)"; return v; }
// one request, redirects handled by us so every hop is checked
static bool HttpOnce(const std::string& url,size_t maxBytes,bool textOnly,std::string& body,DWORD& st,std::string& loc,std::string& err){
    body.clear(); loc.clear(); st=0; std::wstring wu=W(url); URL_COMPONENTSW uc{}; uc.dwStructSize=sizeof uc; wchar_t host[256]={0},path[2048]={0},extra[2048]={0}; uc.lpszHostName=host; uc.dwHostNameLength=256; uc.lpszUrlPath=path; uc.dwUrlPathLength=2048; uc.lpszExtraInfo=extra; uc.dwExtraInfoLength=2048;
    if(!WinHttpCrackUrl(wu.c_str(),0,0,&uc)){ err="the address could not be read"; return false; } std::wstring full=std::wstring(path)+extra; if(full.empty()) full=L"/";
    HINTERNET s0=WinHttpOpen(kWebUA,WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0); if(!s0){ err="Windows networking could not start"; return false; }
    WinHttpSetTimeouts(s0,8000,8000,15000,30000);
    HINTERNET c=WinHttpConnect(s0,host,uc.nPort,0); HINTERNET r=c?WinHttpOpenRequest(c,L"GET",full.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,uc.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0):nullptr; bool ok=false;
    if(r){ DWORD nored=WINHTTP_DISABLE_REDIRECTS; WinHttpSetOption(r,WINHTTP_OPTION_DISABLE_FEATURE,&nored,sizeof nored); }   // redirects are followed by us, one checked hop at a time
    if(r&&WinHttpSendRequest(r,L"Accept-Language: en\r\n",(DWORD)-1L,WINHTTP_NO_REQUEST_DATA,0,0,0)&&WinHttpReceiveResponse(r,nullptr)){
        DWORD sz=sizeof st; WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&st,&sz,WINHTTP_NO_HEADER_INDEX);
        if(st>=300&&st<400){ wchar_t lb[2048]={0}; DWORD ls=sizeof lb; if(WinHttpQueryHeaders(r,WINHTTP_QUERY_LOCATION,WINHTTP_HEADER_NAME_BY_INDEX,lb,&ls,WINHTTP_NO_HEADER_INDEX)){ int n=WideCharToMultiByte(CP_UTF8,0,lb,-1,nullptr,0,nullptr,nullptr); std::string l8(n>0?n-1:0,'\0'); if(n>1) WideCharToMultiByte(CP_UTF8,0,lb,-1,&l8[0],n,nullptr,nullptr); loc=l8; } ok=true; }
        else { wchar_t ct[256]={0}; DWORD cs=sizeof ct; WinHttpQueryHeaders(r,WINHTTP_QUERY_CONTENT_TYPE,WINHTTP_HEADER_NAME_BY_INDEX,ct,&cs,WINHTTP_NO_HEADER_INDEX); std::wstring cts=ct; for(auto& ch:cts) ch=(wchar_t)towlower(ch);
            if(textOnly&&!cts.empty()&&cts.find(L"text/")==std::wstring::npos&&cts.find(L"xml")==std::wstring::npos&&cts.find(L"json")==std::wstring::npos) err="that address is a file download, not a web page, so I did not open it";
            else { for(;;){ DWORD av=0; if(!WinHttpQueryDataAvailable(r,&av)||!av) break; std::string b(av,'\0'); DWORD got=0; if(!WinHttpReadData(r,&b[0],av,&got)||!got) break; body.append(b,0,got); if(body.size()>=maxBytes) break; } ok=true; } } }
    else err="could not reach that site (check your internet connection or firewall)";
    if(r) WinHttpCloseHandle(r); if(c) WinHttpCloseHandle(c); WinHttpCloseHandle(s0); return ok; }
static bool HttpFetch(std::string url,size_t maxBytes,bool allowCaution,std::string& body,std::string& finalUrl,std::string& err){
    for(int hop=0;hop<6;hop++){ std::string why; int v=WebVerdict(url,why); if(v==2){ err="blocked: "+why; return false; } if(v==1&&!allowCaution){ err="CAUTION: "+why; return false; }
        DWORD st=0; std::string loc; if(!HttpOnce(url,maxBytes,true,body,st,loc,err)) return false; finalUrl=url;
        if(st>=300&&st<400&&!loc.empty()){ if(loc.compare(0,2,"//")==0) loc="https:"+loc; else if(loc[0]=='/'){ std::string sc,h; int pt; bool us; UrlParts(url,sc,h,pt,us); loc=sc+"://"+h+(pt?":"+std::to_string(pt):"")+loc; } else if(loc.compare(0,4,"http")!=0){ err="the site sent me somewhere I could not follow"; return false; } url=loc; continue; }
        if(st!=200&&st!=202){ err="the site answered with error "+std::to_string((unsigned long)st); return false; } return true; }
    err="too many redirects"; return false; }
static std::string UrlEncA(const std::string& s){ std::wstring w=UrlEnc(s); return std::string(w.begin(),w.end()); }
static std::string HostOf(const std::string& u){ std::string sc,h; int p; bool us; return UrlParts(u,sc,h,p,us)?h:u; }
// ---- SearXNG: the web search backend (an open-source meta-search engine). The query goes only to the instance set in g_searxUrl (manager.ini [Lounge] SearxUrl); change it with  searxng <address>
static bool SearxUrlOk(std::string& u,std::string& why){ size_t b=u.find_first_not_of(" \t\"'"); if(b==std::string::npos){ why="empty"; return false; } u=u.substr(b); while(!u.empty()&&(u.back()=='/'||u.back()==' '||u.back()=='"'||u.back()=='\'')) u.pop_back();
    std::string sc,h; int pt=0; bool us=false; if(!UrlParts(u,sc,h,pt,us)||h.empty()){ why="that is not a web address"; return false; } if(us){ why="the address must not contain a user name or password"; return false; } sc=pg::toLower(sc); std::string lh=pg::toLower(h);
    bool priv=lh=="localhost"||lh=="127.0.0.1"||lh=="[::1]"||lh=="::1"||lh.compare(0,8,"192.168.")==0||lh.compare(0,3,"10.")==0; if(lh.compare(0,4,"172.")==0){ int o2=std::atoi(lh.c_str()+4); if(o2>=16&&o2<=31) priv=true; }
    if(sc=="https") return true; if(sc=="http"&&priv) return true; why=sc=="http"?"plain http is only allowed for your own PC or home network (localhost, 127.0.0.1, 192.168.x.x, 10.x.x.x); use https for a public instance":"the address must start with https://"; return false; }
static std::string SearxHost(){ std::string u=g_searxUrl,w; if(!SearxUrlOk(u,w)) return std::string(); return HostOf(u); }
static std::string JStr(const std::string& s,size_t q,size_t* endp=nullptr){ std::string o; size_t i=q+1; while(i<s.size()&&s[i]!='"'){ char c=s[i]; if(c=='\\'&&i+1<s.size()){ char d=s[++i]; if(d=='n'||d=='r'||d=='t') o+=' '; else if(d=='u'&&i+4<s.size()){ unsigned cp=(unsigned)std::strtoul(s.substr(i+1,4).c_str(),nullptr,16); i+=4; if(cp>=0xD800&&cp<0xDC00&&i+6<s.size()&&s[i+1]=='\\'&&s[i+2]=='u'){ unsigned lo=(unsigned)std::strtoul(s.substr(i+3,4).c_str(),nullptr,16); if(lo>=0xDC00&&lo<0xE000){ cp=0x10000+((cp-0xD800)<<10)+(lo-0xDC00); i+=6; } } if(cp<0x80) o+=(char)cp; else if(cp<0x800){ o+=(char)(0xC0|(cp>>6)); o+=(char)(0x80|(cp&63)); } else if(cp<0x10000){ o+=(char)(0xE0|(cp>>12)); o+=(char)(0x80|((cp>>6)&63)); o+=(char)(0x80|(cp&63)); } else { o+=(char)(0xF0|(cp>>18)); o+=(char)(0x80|((cp>>12)&63)); o+=(char)(0x80|((cp>>6)&63)); o+=(char)(0x80|(cp&63)); } } else o+=d; } else o+=c; i++; } if(endp) *endp=i; return o; }
static std::string JKey(const std::string& obj,const char* key){ std::string k=std::string("\"")+key+"\""; size_t p=0; while((p=obj.find(k,p))!=std::string::npos){ size_t q=p+k.size(); while(q<obj.size()&&(obj[q]==' '||obj[q]=='\n'||obj[q]=='\r'||obj[q]=='\t')) q++; if(q<obj.size()&&obj[q]==':'){ q++; while(q<obj.size()&&(obj[q]==' '||obj[q]=='\n'||obj[q]=='\r'||obj[q]=='\t')) q++; if(q<obj.size()&&obj[q]=='"') return JStr(obj,q); return std::string(); } p=q; } return std::string(); }
static std::vector<std::string> JResultObjs(const std::string& body){ std::vector<std::string> v; size_t r=body.find("\"results\""); if(r==std::string::npos) return v; size_t a=body.find('[',r); if(a==std::string::npos) return v; size_t i=a+1; while(i<body.size()&&v.size()<14){ while(i<body.size()&&body[i]!='{'&&body[i]!=']') i++; if(i>=body.size()||body[i]==']') break; size_t st=i; int d=0; bool in=false; for(;i<body.size();i++){ char c=body[i]; if(in){ if(c=='\\') i++; else if(c=='"') in=false; continue; } if(c=='"') in=true; else if(c=='{') d++; else if(c=='}'){ d--; if(d==0){ i++; break; } } } if(d!=0) break; v.push_back(body.substr(st,i-st)); } return v; }
static void SearxAdd(std::vector<WebHit>& hits,WebHit h,const std::string& host){ if(h.url.empty()||h.title.empty()||h.url.compare(0,4,"http")!=0) return; if(!host.empty()&&HostOf(h.url)==host) return; for(auto& x:hits) if(x.url==h.url) return; if(h.snippet.size()>260) h.snippet.resize(260); h.verdict=WebVerdict(h.url,h.why); hits.push_back(h); }
static std::vector<WebHit> ParseSearxJson(const std::string& body,const std::string& host){ std::vector<WebHit> hits; for(const std::string& o:JResultObjs(body)){ if(hits.size()>=6) break; WebHit h; h.url=JKey(o,"url"); h.title=HtmlText(JKey(o,"title")); h.snippet=HtmlText(JKey(o,"content")); SearxAdd(hits,h,host); } return hits; }
static std::vector<WebHit> ParseSearxHtml(const std::string& body,const std::string& host){ std::vector<WebHit> hits; size_t pos=0; while(hits.size()<6){ size_t a=body.find("<article",pos); if(a==std::string::npos) break; size_t e=body.find("</article>",a); if(e==std::string::npos) e=body.size(); std::string art=body.substr(a,e-a); pos=e; WebHit h; size_t h3=art.find("<h3"); size_t src=h3==std::string::npos?0:h3; size_t hr=art.find("href=\"",src); if(hr==std::string::npos) continue; size_t he=art.find('"',hr+6); if(he==std::string::npos) continue; std::string href=art.substr(hr+6,he-hr-6); for(size_t k;(k=href.find("&amp;"))!=std::string::npos;) href.replace(k,5,"&"); h.url=href;
        size_t ts=art.find('>',he); size_t te=ts==std::string::npos?ts:art.find("</a>",ts); if(ts!=std::string::npos&&te!=std::string::npos) h.title=HtmlText(art.substr(ts+1,te-ts-1)); size_t sn=art.find("class=\"content\""); if(sn!=std::string::npos){ size_t s1=art.find('>',sn), s2=s1==std::string::npos?s1:art.find("</p>",s1); if(s1!=std::string::npos&&s2!=std::string::npos) h.snippet=HtmlText(art.substr(s1+1,s2-s1-1)); } SearxAdd(hits,h,host); } return hits; }
// asks the SearXNG instance (JSON first, then its normal result page); err explains what to do when it fails
static bool SearxQuery(const std::string& q,std::vector<WebHit>& hits,std::string& err){
    hits.clear(); std::string base=g_searxUrl, why; if(!SearxUrlOk(base,why)){ err="the SearXNG address is not valid ("+why+"). Set one with:  searxng <address>"; return false; } std::string host=HostOf(base); DWORD lastSt=0; std::string lastErr;
    for(int pass=0;pass<2;pass++){ std::string url=base+"/search?q="+UrlEncA(q)+"&safesearch=1&language=en"+(pass==0?"&format=json":""); std::string body,loc,e; DWORD st=0;
        bool ok=HttpOnce(url,900000,true,body,st,loc,e); if(ok&&st>=300&&st<400&&!loc.empty()){ if(loc[0]=='/') loc=base+loc; else if(loc.compare(0,2,"//")==0) loc="https:"+loc; if(HostOf(loc)==host){ std::string l2; ok=HttpOnce(loc,900000,true,body,st,l2,e); } else { err="the SearXNG instance sent me to another site, so I stopped"; return false; } }
        if(!ok){ lastErr=e; continue; } lastSt=st; if(st!=200) continue; hits=pass==0?ParseSearxJson(body,host):ParseSearxHtml(body,host); if(!hits.empty()) return true; }
    if(!lastErr.empty()) err="I could not reach the SearXNG instance "+host+": "+lastErr; else if(lastSt==403||lastSt==429) err="the SearXNG instance "+host+" refuses automatic searches (answer "+std::to_string((unsigned long)lastSt)+"): many public instances do. Use another one or your own with  searxng <address>  (your own: run SearXNG and enable the json format in its settings.yml)"; else if(lastSt&&lastSt!=200) err="the SearXNG instance "+host+" answered with error "+std::to_string((unsigned long)lastSt); else err="the SearXNG instance "+host+" returned no usable results (try other words, or another instance with  searxng <address> )"; return false; }
static void WebSearchRun(const std::string& clean,int who,HWND hw){
    std::string err; WebOut* out=new WebOut; out->setHits=true;
    if(!SearxQuery(clean,out->hits,err)){ out->text="I could not search the web: "+err+".  (Or teach me the answer: teach: question => answer)"; out->setHits=false; PostMessageW(hw,WM_APP_WEB,0,(LPARAM)out); return; }
    std::string t="Web results for \""+clean+"\" (only your question was sent, with private details removed, to the SearXNG instance "+SearxHost()+"):\n"; int n=1;
    for(auto& h:out->hits){ t+=std::to_string(n++)+". "+h.title+"  ["+(h.verdict==0?std::string("no warning signs"):h.verdict==1?"CAUTION: "+h.why:"blocked: "+h.why)+"]\n   "+HostOf(h.url)+"\n"; if(!h.snippet.empty()) t+="   "+h.snippet+"\n"; }
    t+="\nType  open 1  (or another number) to read that page as plain text. A page marked CAUTION opens only if you type  allow 2  (your decision). I never download or run anything.";
    out->text=t; PostMessageW(hw,WM_APP_WEB,1,(LPARAM)out); (void)who; }
static void WebAsk(const std::string& q,int who){
    if(g_webBusy){ LoungeAppend("A web search is already running.\n\n"); return; } if(g_running||g_mon.on){ LoungeAppend("A game is running, so I keep the internet quiet. Ask again after the game closes.\n\n"); return; }
    g_webBusy=true; SetStatus("Searching the web...",true); std::string clean=pg::sanitizeText(q,NetNames()); HWND hw=g_hwnd; std::thread([clean,who,hw](){ WebSearchRun(clean,who,hw); }).detach(); }
// searches the web and reads the safest pages, returning short excerpts for the local model (W1, W2, ...); worker threads only
static std::string WebGather(const std::string& clean,std::string& sources){
    sources.clear(); std::string err; std::vector<WebHit> hits; if(!SearxQuery(clean,hits,err)) return std::string();
    { std::string lq=pg::toLower(clean); static const char* kc[]={"mod ","mods","modding","game","steam","nexus","dxvk","stutter","fps","crash","patch","c++","python","algorithm","assembly","x64","x86","hook","dll","asi","reverse engineer","shader","directx","vulkan","aob","pointer"}; bool comm=false; for(const char* k:kc) if(lq.find(k)!=std::string::npos) comm=true; if(g_wideWeb) comm=true;
      if(comm){ std::vector<WebHit> more; std::string e2; if(SearxQuery(clean+" site:steamcommunity.com OR site:reddit.com OR site:nexusmods.com OR site:stackoverflow.com OR site:github.com OR site:youtube.com OR site:wikipedia.org OR site:stackexchange.com OR site:medium.com OR site:huggingface.co",more,e2)){ int added=0; for(auto& m:more){ if(added>=(g_wideWeb?4:2)) break; bool dup=false; for(auto& h:hits) if(h.url==m.url) dup=true; if(dup) continue; hits.insert(hits.begin()+(long)std::min<size_t>(1,hits.size()),m); added++; } } } }   // community sites (public pages only, read as plain text; the same safety check runs on every address)
    std::vector<std::string> words; { std::string w2; for(char ch:pg::toLower(clean)+" "){ if(isalnum((unsigned char)ch)) w2+=ch; else { if(w2.size()>=4) words.push_back(w2); w2.clear(); } } }
    std::string notes; int used=0;
    for(auto& h:hits){ if(used>=(g_wideWeb?6:4)||notes.size()>(g_wideWeb?4500u:3000u)) break; if(h.verdict==2) continue; std::string piece;
        if(h.verdict==0){ std::string b2,f2,e2; if(HttpFetch(h.url,400000,false,b2,f2,e2)){ std::string tx=HtmlText(b2); std::vector<std::pair<int,std::string>> ch; size_t p=0;
                while(p<tx.size()&&ch.size()<80){ size_t e=std::min(tx.size(),p+380); if(e<tx.size()){ size_t s2=tx.rfind(' ',e); if(s2!=std::string::npos&&s2>p) e=s2; } std::string c=tx.substr(p,e-p); std::string lc=pg::toLower(c); int sc=0; for(auto& w:words) if(lc.find(w)!=std::string::npos) sc++; ch.push_back({sc,c}); p=e; while(p<tx.size()&&tx[p]==' ') p++; }
                std::vector<size_t> idx; for(size_t i=0;i<ch.size();i++) if(ch[i].first>=1) idx.push_back(i); std::stable_sort(idx.begin(),idx.end(),[&](size_t a,size_t b){ return ch[a].first>ch[b].first; }); if(idx.size()>2) idx.resize(2); std::sort(idx.begin(),idx.end()); for(size_t i:idx) piece+=ch[i].second+" "; } }
        if(piece.empty()) piece=h.snippet; if(piece.empty()) continue; if(piece.size()>800) piece.resize(800);
        notes+="W"+std::to_string(used+1)+" ("+HostOf(h.url)+(h.verdict==1?", caution site, snippet only":"")+"): "+piece+"\n"; sources+="  "+std::to_string(used+1)+". "+HostOf(h.url)+" - "+h.title+"\n     "+h.url+"\n"; used++; }
    return notes; }
static void WebOpen(const std::string& arg,bool allow){
    if(g_webBusy){ LoungeAppend("A web request is already running.\n\n"); return; } if(g_running||g_mon.on){ LoungeAppend("A game is running, so I keep the internet quiet.\n\n"); return; }
    std::string url; std::string a=arg; size_t f=a.find_first_not_of(' '); a=f==std::string::npos?std::string():a.substr(f); while(!a.empty()&&a.back()==' ') a.pop_back();
    if(a.compare(0,4,"http")==0) url=a; else { int n=atoi(a.c_str()); if(n<1||n>(int)g_webHits.size()){ LoungeAppend("There is no result "+a+". Search first, then type  open 1  (a number from the list), or  open https://address\n\n"); return; } url=g_webHits[(size_t)n-1].url; }
    g_webBusy=true; SetStatus("Opening the page...",true); HWND hw=g_hwnd; std::thread([url,allow,hw,a](){ WebOut* out=new WebOut; std::string body,fin,err; int ok=0;
        if(HttpFetch(url,1500000,allow,body,fin,err)){ std::string title; { std::string lo=pg::toLower(body); size_t a1=lo.find("<title"); if(a1!=std::string::npos){ size_t a2=body.find('>',a1), a3=lo.find("</title>",a1); if(a2!=std::string::npos&&a3!=std::string::npos&&a3>a2) title=HtmlText(body.substr(a2+1,a3-a2-1)); } }
            std::string tx=HtmlText(body); if(tx.size()>2200){ size_t cut=tx.find(' ',2100); tx.resize(cut==std::string::npos?2200:cut); tx+=" ..."; }
            out->text="Page from "+HostOf(fin)+(title.empty()?std::string():" - "+title)+" (plain text, first part; I cannot vouch that it is true):\n"+tx+"\n\nI did not run or download anything from it."; ok=1; }
        else out->text="I did not open that page: "+err+(err.compare(0,7,"CAUTION")==0?"\nIf you still want it, type  allow "+a+"  (you decide; nothing is run, it is read as plain text only).":std::string());
        PostMessageW(hw,WM_APP_WEB,ok,(LPARAM)out); }).detach(); }

// ---------------------------------------------------------------- PC specs: read-only look at this computer, shown only when you press Scan (Settings) or ask in the Lounge. Kept in this window, never sent anywhere.
static std::string RegStr(HKEY root,const wchar_t* key,const wchar_t* val){
    HKEY k; if(RegOpenKeyExW(root,key,0,KEY_READ|KEY_WOW64_64KEY,&k)!=ERROR_SUCCESS) return std::string(); wchar_t b[512]={0}; DWORD sz=sizeof b-2, ty=0; std::string r;
    if(RegQueryValueExW(k,val,nullptr,&ty,(BYTE*)b,&sz)==ERROR_SUCCESS&&(ty==REG_SZ||ty==REG_EXPAND_SZ)){ int n=WideCharToMultiByte(CP_UTF8,0,b,-1,nullptr,0,nullptr,nullptr); if(n>1){ r.assign((size_t)n-1,'\0'); WideCharToMultiByte(CP_UTF8,0,b,-1,&r[0],n,nullptr,nullptr); } }
    RegCloseKey(k); while(!r.empty()&&(r.back()==' '||r.back()=='\0')) r.pop_back(); size_t f=r.find_first_not_of(' '); return f==std::string::npos?std::string():r.substr(f); }
static std::string Gb(unsigned long long b,int dec=1){ char t[32]; snprintf(t,sizeof t,dec?"%.1f":"%.0f",(double)b/1073741824.0); return std::string(t)+" GB"; }
static std::string PcSpecsText(){
    std::string t; t+="CPU: "+(RegStr(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",L"ProcessorNameString").empty()?std::string("unknown"):RegStr(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",L"ProcessorNameString"));
    { DWORD len=0; GetLogicalProcessorInformation(nullptr,&len); int cores=0; if(len){ std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> v(len/sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION)); if(GetLogicalProcessorInformation(v.data(),&len)) for(auto& x:v) if(x.Relationship==RelationProcessorCore) cores++; } SYSTEM_INFO si; GetSystemInfo(&si); t+="  ("+std::to_string(cores)+" cores, "+std::to_string(si.dwNumberOfProcessors)+" threads)"; }
    t+="\n"; MEMORYSTATUSEX ms{}; ms.dwLength=sizeof ms; if(GlobalMemoryStatusEx(&ms)) t+="Memory: "+Gb(ms.ullTotalPhys)+" installed, "+Gb(ms.ullAvailPhys)+" free right now\n";
    { bool any=false; for(int i=0;i<10;i++){ wchar_t key[160]; swprintf(key,160,L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\%04d",i); std::string d=RegStr(HKEY_LOCAL_MACHINE,key,L"DriverDesc"); if(d.empty()) continue;
            std::string line="Graphics: "+d; HKEY k; if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,key,0,KEY_READ|KEY_WOW64_64KEY,&k)==ERROR_SUCCESS){ unsigned long long mem=0; DWORD sz=sizeof mem, ty=0; if(RegQueryValueExW(k,L"HardwareInformation.qwMemorySize",nullptr,&ty,(BYTE*)&mem,&sz)==ERROR_SUCCESS&&ty==REG_QWORD&&mem) line+="  ("+Gb(mem,0)+" video memory)"; RegCloseKey(k); }
            std::string drv=RegStr(HKEY_LOCAL_MACHINE,key,L"DriverVersion"); if(!drv.empty()) line+="  driver "+drv; t+=line+"\n"; any=true; } if(!any) t+="Graphics: not reported by Windows\n"; }
    { std::string pn=RegStr(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",L"ProductName"), dv=RegStr(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",L"DisplayVersion"), bn=RegStr(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",L"CurrentBuildNumber"); t+="Windows: "+(pn.empty()?std::string("unknown"):pn)+(dv.empty()?std::string():" "+dv)+(bn.empty()?std::string():" (build "+bn+")")+"\n"; }
    { std::string bm=RegStr(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\BIOS",L"BaseBoardManufacturer"), bp=RegStr(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\BIOS",L"BaseBoardProduct"); if(!bm.empty()||!bp.empty()) t+="Motherboard: "+bm+" "+bp+"\n"; }
    { std::string scr; for(DWORD i=0;;i++){ DISPLAY_DEVICEW dd{}; dd.cb=sizeof dd; if(!EnumDisplayDevicesW(nullptr,i,&dd,0)) break; if(!(dd.StateFlags&DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) continue; DEVMODEW dm{}; dm.dmSize=sizeof dm; if(EnumDisplaySettingsW(dd.DeviceName,ENUM_CURRENT_SETTINGS,&dm)) scr+="  "+std::to_string(dm.dmPelsWidth)+" x "+std::to_string(dm.dmPelsHeight)+" at "+std::to_string(dm.dmDisplayFrequency)+" Hz\n"; }
      if(!scr.empty()) t+="Screens:\n"+scr; }
    { std::string dr; DWORD mask=GetLogicalDrives(); for(int i=0;i<26;i++) if(mask&(1u<<i)){ wchar_t root[4]={(wchar_t)(L'A'+i),L':',L'\\',0}; if(GetDriveTypeW(root)!=DRIVE_FIXED) continue; ULARGE_INTEGER fr{},tot{},tf{}; if(GetDiskFreeSpaceExW(root,&fr,&tot,&tf)) dr+="  "+std::string(1,(char)('A'+i))+":  "+Gb(tf.QuadPart,0)+" free of "+Gb(tot.QuadPart,0)+"\n"; }
      if(!dr.empty()) t+="Drives:\n"+dr; }
    while(!t.empty()&&t.back()=='\n') t.pop_back(); return t; }
static void ShowPcSpecs();
// one short line for the Lounge so the local AI can use it (only after the owner scanned)
static std::string PcSpecsOneLine(){ std::string o; size_t p=0; int n=0; while(p<g_pcSpecs.size()&&n<4){ size_t e=g_pcSpecs.find('\n',p); std::string l=g_pcSpecs.substr(p,e==std::string::npos?std::string::npos:e-p); if(l.compare(0,3,"CPU")==0||l.compare(0,6,"Memory")==0||l.compare(0,8,"Graphics")==0||l.compare(0,7,"Windows")==0){ if(!o.empty()) o+="; "; o+=l; n++; } if(e==std::string::npos) break; p=e+1; } return o; }

// ---------------------------------------------------------------- Evolve Brain, attachments, archives, code in the workspace
static fs::path EvolveOutDir(){ return g_evolveDir.empty()?exeDir()/"EvolvedSource":fs::path(W(g_evolveDir)); }
static fs::path WorkDir(){ return appDataDir()/"Workspace"; }
static std::string WsCodeGet(){ if(!g_wsCode) return std::string(); GETTEXTLENGTHEX gl{}; gl.flags=GTL_USECRLF|GTL_NUMCHARS; gl.codepage=1200; LRESULT n=SendMessageW(g_wsCode,EM_GETTEXTLENGTHEX,(WPARAM)&gl,0); if(n<=0) return std::string();
    std::wstring w((size_t)n+2,L'\0'); GETTEXTEX gt{}; gt.cb=(DWORD)((n+1)*sizeof(wchar_t)); gt.flags=GT_USECRLF; gt.codepage=1200; SendMessageW(g_wsCode,EM_GETTEXTEX,(WPARAM)&gt,(LPARAM)&w[0]); w.resize(wcslen(w.c_str()));
    std::string s8=U(w), o; o.reserve(s8.size()); for(char c:s8) if(c!='\r') o+=c; return o; }
static void WsCodeSet(const std::string& code){ if(!g_wsCode) return; std::wstring w=W(code), b; b.reserve(w.size()); for(wchar_t c:w){ if(c==L'\r') continue; b+=(c==L'\n')?L'\r':c; } SETTEXTEX st{ST_DEFAULT,1200}; SendMessageW(g_wsCode,EM_SETTEXTEX,(WPARAM)&st,(LPARAM)b.c_str()); }
static void StyleCodeEdit(){ if(!g_wsCode) return; SendMessageW(g_wsCode,EM_SETBKGNDCOLOR,0,(LPARAM)T().listAlt); CHARFORMAT2W cf{}; cf.cbSize=sizeof cf; cf.dwMask=CFM_COLOR|CFM_FACE|CFM_SIZE|CFM_BOLD; cf.dwEffects=0; cf.crTextColor=T().text; cf.yHeight=MulDiv((int)(100*kSizeTenths[g_sizeIdx]/100.0)*2,g_dpi,96); lstrcpyW(cf.szFaceName,g_faceMono); SendMessageW(g_wsCode,EM_SETCHARFORMAT,SCF_ALL,(LPARAM)&cf); }
static void LayoutWorkspace(){ if(!g_wsEdit||!g_wsCode||!g_pages[PG_LOUNGE].main) return; RECT mr; GetWindowRect(g_pages[PG_LOUNGE].main,&mr); POINT tl{mr.left,mr.top}; ScreenToClient(g_hwnd,&tl); int w=mr.right-mr.left, h=mr.bottom-mr.top, gap=S(8); int ch=std::max(S(60),(h-gap)*70/100); int lh=std::max(S(40),h-ch-gap);
    SetWindowPos(g_wsCode,nullptr,tl.x,tl.y,w,ch,SWP_NOZORDER); SetWindowPos(g_wsEdit,nullptr,tl.x,tl.y+ch+gap,w,lh,SWP_NOZORDER); }
static void SetLoungeView(bool ws){ g_wsView=ws; if(HWND b=GetDlgItem(g_hwnd,O_LOUNGE_VIEW)){ SetWindowTextW(b,ws?L"View: Chat":L"View: Workspace"); InvalidateRect(b,nullptr,TRUE); }
    if(g_page!=PG_LOUNGE) return;
    if(ws){ Layout(); LayoutWorkspace(); StyleCodeEdit(); if(g_wsText.empty()&&g_wsEdit) PutText(g_wsEdit,"WORKSPACE LOG: what Poneglyph and Sogeking really do here (files written, commands run, pages read). The code editor is above: paste or write code there, pick a Language, then press Save Code or Run Code. Run always asks first.",true,false); }
    if(g_pages[PG_LOUNGE].main) ShowWindow(g_pages[PG_LOUNGE].main,ws?SW_HIDE:SW_SHOW);
    if(g_wsCode) ShowWindow(g_wsCode,ws?SW_SHOW:SW_HIDE); if(g_wsEdit) ShowWindow(g_wsEdit,ws?SW_SHOW:SW_HIDE);
    if(ws){ if(g_wsCode) BringWindowToTop(g_wsCode); if(g_wsEdit) BringWindowToTop(g_wsEdit); if(g_wsCode) SetFocus(g_wsCode); } else if(g_loungeEdit) SetFocus(g_loungeEdit);
    RedrawWindow(g_hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW); }
static std::string GhPublish(const std::string& outDir);
static int GhPrefetch(const std::string& outDir,std::string& msg);
static void LoungeEvolve(){
    if(g_brainBusy){ Msg("Already working","Training or evolving is already running. Please wait until it finishes."); return; }
    if(g_running||g_mon.on){ Msg("A game is running","Evolve Brain never runs while a game is open. Close the game first."); return; }
    g_brainBusy=true; g_busyBtn=B_LOUNGE_EVOLVE; if(HWND eb=GetDlgItem(g_hwnd,B_LOUNGE_EVOLVE)){ SetWindowTextW(eb,L"Evolving..."); SetTimer(g_hwnd,90,40,nullptr); } SetStatus("Evolving the Brain...",true);
    std::string brainDir=pathToUtf8(appDataDir()/"Brain"), outDir=pathToUtf8(EvolveOutDir()); HWND hw=g_hwnd;
    LoungeAppend("Evolve Brain started: I am gathering what I learned, merging duplicates, and writing C++ source to:\n  "+outDir+"\n\n"); WsLog("Evolve Brain: reading facts, verified chats and studied passages from "+brainDir);
    std::thread([brainDir,outDir,hw](){ SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL); std::vector<char> rep(8192); std::string pfMsg; int pf=g_ghUpload?GhPrefetch(outDir,pfMsg):0; int ok=pgbrain_evolve(brainDir.c_str(),outDir.c_str(),rep.data(),(int)rep.size()); std::string m=rep.data();
        WsLog(std::string("Evolve Brain ")+(ok?"wrote pg_knowledge_evolved.inc to ":"failed for ")+outDir); if(ok){ if(pf==2) m+="\n\nGitHub upload skipped: "+pfMsg+". I never upload without first merging with what is already there, so nothing can be lost. Try again in a moment."; else m+="\n\n"+GhPublish(outDir); m+="\n\nSogeking learns from this too: everything the Brain has learned is used in its mod ideas and mod creation (taught rules and verified results at once; new evolved entries as soon as an update that contains them is installed)."; } PostMessageW(hw,WM_APP_BRAIN,0,(LPARAM)new std::string(m)); }).detach(); }
static void EvolveFolderCmd(std::string arg){
    size_t f=arg.find_first_not_of(' '); arg=f==std::string::npos?std::string():arg.substr(f); while(!arg.empty()&&arg.back()==' ') arg.pop_back();
    if(arg=="default"||arg=="reset"){ g_evolveDir.clear(); SaveManagerSettings(); LoungeAppend("Evolve Brain folder: back to the default, next to Poneglyph.exe:\n  "+pathToUtf8(EvolveOutDir())+"\n\n"); return; }
    if(arg.empty()){ BROWSEINFOW bi{}; bi.hwndOwner=g_hwnd; bi.lpszTitle=L"Choose the folder where Evolve Brain should save the generated source"; bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
        PIDLIST_ABSOLUTE pidl=SHBrowseForFolderW(&bi); if(!pidl){ LoungeAppend("Evolve Brain folder unchanged:\n  "+pathToUtf8(EvolveOutDir())+"\n\n"); return; } wchar_t p[MAX_PATH]; BOOL ok=SHGetPathFromIDListW(pidl,p); CoTaskMemFree(pidl); if(!ok) return; arg=pathToUtf8(fs::path(p)); }
    g_evolveDir=arg; SaveManagerSettings(); std::error_code ec; fs::create_directories(EvolveOutDir(),ec);
    LoungeAppend("Evolve Brain will save to:\n  "+pathToUtf8(EvolveOutDir())+(ec?"\n(I could not create that folder yet: check the path.)":"")+"\nType  evolve folder default  to go back to the folder next to Poneglyph.exe.\n\n"); }
// run a program hidden, capture its output (optionally streaming it to the workspace), stop it after a time limit
static bool RunCapture(const std::wstring& cmd,const std::wstring& cwd,DWORD timeoutMs,bool live,std::string& out,DWORD& code,std::string& err){
    out.clear(); code=0; SECURITY_ATTRIBUTES sa{sizeof sa,nullptr,TRUE}; HANDLE rd=nullptr,wr=nullptr; if(!CreatePipe(&rd,&wr,&sa,0)){ err="could not create a pipe"; return false; } SetHandleInformation(rd,HANDLE_FLAG_INHERIT,0);
    HANDLE nul=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
    STARTUPINFOW si{}; si.cb=sizeof si; si.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW; si.wShowWindow=SW_HIDE; si.hStdOutput=wr; si.hStdError=wr; si.hStdInput=(nul==INVALID_HANDLE_VALUE)?nullptr:nul;
    PROCESS_INFORMATION pi{}; std::vector<wchar_t> cb(cmd.begin(),cmd.end()); cb.push_back(0);
    BOOL ok=CreateProcessW(nullptr,cb.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|CREATE_SUSPENDED|BELOW_NORMAL_PRIORITY_CLASS,nullptr,cwd.empty()?nullptr:cwd.c_str(),&si,&pi);
    CloseHandle(wr); if(nul!=INVALID_HANDLE_VALUE) CloseHandle(nul);
    if(!ok){ err="Windows could not start it (error "+std::to_string((unsigned long)GetLastError())+")"; CloseHandle(rd); return false; }
    HANDLE job=CreateJobObjectW(nullptr,nullptr); if(job){ JOBOBJECT_EXTENDED_LIMIT_INFORMATION jl{}; jl.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(job,JobObjectExtendedLimitInformation,&jl,sizeof jl); AssignProcessToJobObject(job,pi.hProcess); }
    ResumeThread(pi.hThread); DWORD t0=GetTickCount(); std::string pend; bool timed=false;
    auto pump=[&](){ for(;;){ DWORD av=0; if(!PeekNamedPipe(rd,nullptr,0,nullptr,&av,nullptr)||!av) break; char buf[4096]; DWORD got=0; if(!ReadFile(rd,buf,std::min<DWORD>(av,(DWORD)sizeof buf),&got,nullptr)||!got) break; if(out.size()<60000) out.append(buf,got);
            if(live){ pend.append(buf,got); size_t nl; while((nl=pend.find('\n'))!=std::string::npos){ std::string ln=pend.substr(0,nl); while(!ln.empty()&&ln.back()=='\r') ln.pop_back(); WsLog("  | "+ln); pend.erase(0,nl+1); } } } };
    for(;;){ pump(); DWORD wt=WaitForSingleObject(pi.hProcess,40); if(wt==WAIT_OBJECT_0){ pump(); break; } if(GetTickCount()-t0>timeoutMs){ timed=true; if(job) TerminateJobObject(job,1); else TerminateProcess(pi.hProcess,1); WaitForSingleObject(pi.hProcess,2000); pump(); break; } }
    if(live&&!pend.empty()) WsLog("  | "+pend);
    GetExitCodeProcess(pi.hProcess,&code); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); if(job) CloseHandle(job); CloseHandle(rd);
    if(timed){ err="it did not finish within "+std::to_string((unsigned long)(timeoutMs/1000))+" seconds, so I stopped it"; return false; } return true; }
// ---------------------------------------------------------------- GitHub: Evolve Brain uploads the generated knowledge file, GitHub builds and tests it, then the finished build is downloaded
// The token is stored encrypted for this Windows account (like the API key), is only ever sent to api.github.com, and is never shown or logged.
static std::mutex g_ghMx; static std::vector<std::string> g_ghEvents; static std::string g_ghStage="idle (nothing running)"; static std::atomic<bool> g_ghActive(false);
static void GhNote(const std::string& t,bool bar=true){ SYSTEMTIME st; GetLocalTime(&st); char b[24]; std::snprintf(b,sizeof b,"%02d:%02d:%02d  ",(int)st.wHour,(int)st.wMinute,(int)st.wSecond); { std::lock_guard<std::mutex> lk(g_ghMx); g_ghStage=t; g_ghEvents.push_back(std::string(b)+t); if(g_ghEvents.size()>14) g_ghEvents.erase(g_ghEvents.begin()); }
    WsLog("GitHub: "+t); if(bar&&g_hwnd) PostMessageW(g_hwnd,WM_APP_DL,0,(LPARAM)new std::string("GitHub: "+t)); }
static void GhStatusReport(){ std::string stage,ev; { std::lock_guard<std::mutex> lk(g_ghMx); stage=g_ghStage; for(auto& e:g_ghEvents) ev+="    "+e+"\n"; } bool has=!g_ghEnc.empty();
    LoungeAppend(std::string("STATUS\n  GitHub upload from Evolve Brain: ")+(g_ghUpload?"On":"Off")+" ("+g_ghRepo+")\n  GitHub token: "+(has?"saved":"NOT saved (type  github token: <token>)")+"\n  Right now: "+stage+"\n  Build watcher: "+(g_ghActive?"RUNNING - waiting for GitHub to finish building and testing":"not running")+"\n  Evolve / Train: "+(g_brainBusy?"working":"idle")+"\n  Last steps:\n"+(ev.empty()?std::string("    (none yet this session)\n"):ev)+"Open View: Workspace for the full live log.\n\n"); }
static bool GhTokenStore(const std::string& tok){ DATA_BLOB in; in.cbData=(DWORD)tok.size(); in.pbData=(BYTE*)tok.data(); DATA_BLOB out{}; if(!CryptProtectData(&in,L"Poneglyph GitHub token",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out)) return false; g_ghEnc=HexEnc(out.pbData,out.cbData); LocalFree(out.pbData); return true; }
static bool GhTokenLoad(std::string& tok){ std::vector<BYTE> v; if(g_ghEnc.empty()||!HexDec(g_ghEnc,v)||v.empty()) return false; DATA_BLOB in; in.cbData=(DWORD)v.size(); in.pbData=v.data(); DATA_BLOB out{}; if(!CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out)) return false; tok.assign((const char*)out.pbData,out.cbData); LocalFree(out.pbData); return !tok.empty(); }
static void GhSaveTokenCmd(std::string k){ auto junk=[](char c){ return c==' '||c=='\t'||c=='\r'||c=='\n'||c=='"'||c=='\''; }; while(!k.empty()&&junk(k.back())) k.pop_back(); size_t f=0; while(f<k.size()&&junk(k[f])) f++; k=k.substr(f); if(pg::toLower(k).compare(0,7,"bearer ")==0) k=k.substr(7);
    bool okc=k.size()>=20&&k.size()<=255; for(char c:k) if(!((c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='-'||c=='_')) okc=false;
    LoungeAppend("You: github token: (hidden)\n"); if(!okc){ LoungeAppend("That does not look like a GitHub token (letters, digits, - and _ only, 20 to 255 characters). Nothing was saved.\n\n"); return; }
    if(GhTokenStore(k)){ SaveManagerSettings(); LoungeAppend("GitHub token saved, encrypted for this Windows account. I will never show it again and I only send it to api.github.com. Evolve Brain will now upload to "+g_ghRepo+" automatically. Type  clear github token  to delete it, or  evolve upload off  to stop uploading.\n\n"); } else LoungeAppend("Windows could not encrypt the token, so nothing was saved.\n\n");
    std::fill(k.begin(),k.end(),'\0'); }
static std::string B64(const std::string& s){ static const char* t="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; std::string o; o.reserve(s.size()*4/3+4); size_t i=0;
    for(;i+2<s.size();i+=3){ unsigned v=((unsigned char)s[i]<<16)|((unsigned char)s[i+1]<<8)|(unsigned char)s[i+2]; o+=t[v>>18]; o+=t[(v>>12)&63]; o+=t[(v>>6)&63]; o+=t[v&63]; }
    if(i+1==s.size()){ unsigned v=(unsigned char)s[i]<<16; o+=t[v>>18]; o+=t[(v>>12)&63]; o+="=="; } else if(i+2==s.size()){ unsigned v=((unsigned char)s[i]<<16)|((unsigned char)s[i+1]<<8); o+=t[v>>18]; o+=t[(v>>12)&63]; o+=t[(v>>6)&63]; o+='='; } return o; }
static std::string GitBlobSha(const std::string& content){ std::string d="blob "+std::to_string(content.size()); d.push_back('\0'); d+=content; HCRYPTPROV p=0; HCRYPTHASH h=0; std::string r;
    if(CryptAcquireContextW(&p,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT)){ if(CryptCreateHash(p,CALG_SHA1,0,0,&h)){ if(CryptHashData(h,(const BYTE*)d.data(),(DWORD)d.size(),0)){ BYTE o[20]; DWORD n=20; if(CryptGetHashParam(h,HP_HASHVAL,o,&n,0)&&n==20) r=HexEnc(o,20); } CryptDestroyHash(h); } CryptReleaseContext(p,0); } return r; }
static std::string JStr(const std::string& j,const std::string& key,size_t from=0){ std::string pat="\""+key+"\":\""; size_t p=j.find(pat,from); if(p==std::string::npos) return std::string(); p+=pat.size(); size_t e=j.find('"',p); return e==std::string::npos?std::string():j.substr(p,e-p); }
static int CountOcc(const std::string& j,const std::string& pat){ int n=0; size_t p=0; while((p=j.find(pat,p))!=std::string::npos){ n++; p+=pat.size(); } return n; }
static bool GhCall(const wchar_t* method,const std::string& pathOrUrl,const std::string& body,const std::string& tok,DWORD& status,std::string& resp,std::string& err,bool noRedirect=false,std::string* loc=nullptr,bool raw=false){
    resp.clear(); status=0; if(loc) loc->clear(); std::string path=pathOrUrl;
    if(path.compare(0,8,"https://")==0){ if(path.compare(0,23,"https://api.github.com/")!=0){ err="refused to send the token to a different website"; return false; } path=path.substr(22); }
    HINTERNET s0=WinHttpOpen(L"Poneglyph/1.0",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0); if(!s0){ err="Windows networking could not start"; return false; }
    WinHttpSetTimeouts(s0,15000,15000,30000,60000);
    HINTERNET c=WinHttpConnect(s0,L"api.github.com",INTERNET_DEFAULT_HTTPS_PORT,0); std::wstring wp=W(path); HINTERNET r=c?WinHttpOpenRequest(c,method,wp.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):nullptr; bool ok=false;
    if(r){ if(noRedirect){ DWORD o=WINHTTP_DISABLE_REDIRECTS; WinHttpSetOption(r,WINHTTP_OPTION_DISABLE_FEATURE,&o,sizeof o); }
        std::wstring h=std::wstring(raw?L"Accept: application/vnd.github.raw+json":L"Accept: application/vnd.github+json")+L"\r\nX-GitHub-Api-Version: 2022-11-28\r\nUser-Agent: Poneglyph\r\n"; if(!tok.empty()) h+=L"Authorization: Bearer "+W(tok)+L"\r\n"; if(!body.empty()) h+=L"Content-Type: application/json\r\n";
        if(WinHttpSendRequest(r,h.c_str(),(DWORD)-1L,body.empty()?WINHTTP_NO_REQUEST_DATA:(LPVOID)body.data(),(DWORD)body.size(),(DWORD)body.size(),0)&&WinHttpReceiveResponse(r,nullptr)){
            DWORD sz=sizeof status; WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&sz,WINHTTP_NO_HEADER_INDEX);
            if(loc){ wchar_t lb[4096]={0}; DWORD ls=sizeof lb; if(WinHttpQueryHeaders(r,WINHTTP_QUERY_LOCATION,WINHTTP_HEADER_NAME_BY_INDEX,lb,&ls,WINHTTP_NO_HEADER_INDEX)) *loc=U(std::wstring(lb)); }
            std::vector<char> b(16384); for(;;){ DWORD av=0; if(!WinHttpQueryDataAvailable(r,&av)||!av) break; DWORD rd=0; if(av>b.size()) av=(DWORD)b.size(); if(!WinHttpReadData(r,b.data(),av,&rd)||!rd) break; if(resp.size()<3000000) resp.append(b.data(),rd); }
            ok=true; } else err="could not reach github.com (check your internet connection)"; }
    else err="could not reach github.com (check your internet connection)";
    if(r) WinHttpCloseHandle(r); if(c) WinHttpCloseHandle(c); WinHttpCloseHandle(s0); return ok; }
static std::string GhErr(DWORD st,const std::string& resp){ std::string m=JStr(resp,"message"); if(st==401) return "GitHub did not accept the token (it may be wrong or expired)"; if(st==403||st==404) return "GitHub says no access ("+std::to_string((unsigned long)st)+"): check the repository name and that the token has Contents: write permission for it"+(m.empty()?std::string():" - "+m); return "GitHub error "+std::to_string((unsigned long)st)+(m.empty()?std::string():": "+m); }
static std::string GhDefaultBranch(const std::string& repo,const std::string& tok,std::string& err){ DWORD st=0; std::string resp; if(!GhCall(L"GET","/repos/"+repo,std::string(),tok,st,resp,err)) return std::string(); if(st!=200){ err=GhErr(st,resp); return std::string(); } std::string b=JStr(resp,"default_branch"); if(b.empty()) err="GitHub did not report the default branch"; return b; }
// before Evolve Brain writes anything, fetch the evolved file already on GitHub so the new file keeps every earlier entry
static int GhPrefetch(const std::string& outDir,std::string& msg){
    std::string tok,err; if(!GhTokenLoad(tok)) return 0; std::string repo=g_ghRepo; GhNote("reading the evolved file already on GitHub so nothing is lost...");
    std::string br=GhDefaultBranch(repo,tok,err); if(br.empty()){ msg="could not read the repository ("+err+")"; return 2; }
    DWORD st=0; std::string resp; if(!GhCall(L"GET","/repos/"+repo+"/contents/Source/PoneglyphBrain/pg_knowledge_evolved.inc?ref="+br,std::string(),tok,st,resp,err,false,nullptr,true)){ msg=err; return 2; }
    if(st==404) return 0; if(st!=200){ msg=GhErr(st,resp); return 2; } if(resp.size()>=2900000){ msg="the evolved file on GitHub is too large to merge safely"; return 2; }
    if(resp.find("kEvolved[]")==std::string::npos){ msg="the file on GitHub is not in the expected format"; return 2; }
    std::error_code ec; fs::create_directories(fs::path(W(outDir)),ec); std::ofstream f(fs::path(W(outDir))/L"_remote_previous.inc",std::ios::binary); if(!f){ msg="could not write into the output folder"; return 2; } f<<resp; return 1; }
// download the build that GitHub finished for one workflow run (the build artifact) and unpack it into the Updates folder
static std::string GhFetchRunArtifact(const std::string& repo,const std::string& tok,const std::string& runId){
    DWORD st=0; std::string resp,err,loc; if(!GhCall(L"GET","/repos/"+repo+"/actions/runs/"+runId+"/artifacts",std::string(),tok,st,resp,err)) return "I could not list the build files: "+err+".";
    if(st!=200) return "I could not list the build files: "+GhErr(st,resp)+".";
    std::string url=JStr(resp,"archive_download_url"), name=JStr(resp,"name"); if(url.empty()) return "The build passed, but GitHub has no downloadable file for it (it may have expired).";
    WsLog("downloading build file "+name+" from GitHub run "+runId);
    if(!GhCall(L"GET",url,std::string(),tok,st,resp,err,true,&loc)) return "I could not start the download: "+err+".";
    if(st!=302||loc.empty()||loc.compare(0,8,"https://")!=0) return "I could not start the download: "+GhErr(st,resp)+".";
    std::error_code ec; fs::path dir=appDataDir()/"Updates"; fs::create_directories(dir,ec); fs::path zip=dir/("build_"+runId+".zip"), outd=dir/("build_"+runId);
    if(!DownloadFile(W(loc),zip,"update build",g_hwnd,err)) return "The download failed: "+err+".";
    fs::create_directories(outd,ec); wchar_t sysd[MAX_PATH]={0}; GetSystemDirectoryW(sysd,MAX_PATH); std::wstring tar=std::wstring(sysd)+L"\\tar.exe"; std::string out,e2; DWORD code=0;
    if(!RunCapture(L"\""+tar+L"\" -xf \""+zip.wstring()+L"\" -C \""+outd.wstring()+L"\"",L"",120000,false,out,code,e2)||code!=0) return "Downloaded the build to "+pathToUtf8(zip)+" but could not unpack it. Open that zip yourself.";
    fs::remove(zip,ec); WsLog("update build unpacked to "+pathToUtf8(outd)); PostMessageW(g_hwnd,WM_APP_UPD,0,(LPARAM)new std::string(pathToUtf8(outd))); return "UPDATE READY: GitHub built and tested a new version and I unpacked it. I will ask you before I install it."; }
static void GhWatchRunInner(std::string repo,std::string tok,std::string sha);
static void GhWatchRun(std::string repo,std::string tok,std::string sha){ GhWatchRunInner(repo,tok,sha); g_ghActive=false; GhNote("idle (nothing running)",false); }
static void GhWatchRunInner(std::string repo,std::string tok,std::string sha){
    int empty=0; for(int i=0;i<60;i++){ for(int s=0;s<30;s++){ Sleep(1000); if(!IsWindow(g_hwnd)) return; } DWORD st=0; std::string resp,err; if(!GhCall(L"GET","/repos/"+repo+"/actions/runs?head_sha="+sha+"&per_page=10",std::string(),tok,st,resp,err)||st!=200){ if(i>2) { ChatPost("I lost contact with GitHub while waiting for the build ("+(err.empty()?GhErr(st,resp):err)+"). Type  check update  later and I will fetch the latest finished build."); return; } continue; }
        int total=atoi(JStr(resp,"total_count").c_str()); { size_t tp=resp.find("\"total_count\":"); if(tp!=std::string::npos) total=atoi(resp.c_str()+tp+14); }
        if(total==0){ if(++empty>=8){ ChatPost("GitHub did not start a build for my upload within 4 minutes. Check that Actions are enabled for the repository."); return; } continue; }
        int done=CountOcc(resp,"\"status\":\"completed\""); GhNote("waiting for the GitHub build and tests: "+std::to_string(done)+" of "+std::to_string(total)+" finished (checked "+std::to_string((i+1)*30)+" seconds after the upload)",false);
        if(done<total) continue;
        size_t wp=resp.find("\"workflow_runs\":[{\"id\":"); std::string runId; if(wp!=std::string::npos){ const char* q=resp.c_str()+wp+23; while(*q>='0'&&*q<='9') runId+=*q++; }
        int bad=CountOcc(resp,"\"conclusion\":\"failure\"")+CountOcc(resp,"\"conclusion\":\"cancelled\"")+CountOcc(resp,"\"conclusion\":\"timed_out\"");
        if(bad>0||runId.empty()){ ChatPost("GitHub built my upload but the BUILD OR TESTS FAILED, so I downloaded nothing.\nDetails: https://github.com/"+repo+"/actions"+(runId.empty()?std::string():"/runs/"+runId)+"\nThe uploaded knowledge file can be reverted on GitHub."); return; }
        ChatPost("GitHub finished the build and tests: PASSED. Downloading the new build now..."); ChatPost(GhFetchRunArtifact(repo,tok,runId)); return; }
    ChatPost("GitHub is still building after 30 minutes. Type  check update  later and I will fetch the latest finished build."); }
static std::string GhPublish(const std::string& outDir){
    if(!g_ghUpload) return "GitHub upload is Off. Type  evolve upload on  to turn it on.";
    std::string tok; if(!GhTokenLoad(tok)) return "The source files are saved locally. To also upload them to GitHub automatically (so GitHub builds and tests them), type  github token: <your token>  once. Use a fine-grained token limited to "+g_ghRepo+" with Contents: write and Actions: read. It is stored encrypted and never shown. The uploaded file is visible to anyone who can see that repository.";
    std::string repo=g_ghRepo, err; ChatPost("Now sending to GitHub ("+repo+"): checking access, comparing with the file already there, then committing. Type  status  any time to see where it is."); GhNote("checking access to "+repo); std::string br=GhDefaultBranch(repo,tok,err); if(br.empty()) return "Saved locally, but the GitHub upload did not happen: "+(err.empty()?std::string("unknown error"):err)+".";
    std::string content; { std::ifstream f(fs::path(W(outDir))/L"pg_knowledge_evolved.inc",std::ios::binary); if(!f) return "Saved locally, but I could not read pg_knowledge_evolved.inc to upload it."; content.assign((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); }
    const std::string path="Source/PoneglyphBrain/pg_knowledge_evolved.inc"; DWORD st=0; std::string resp,oldSha; GhNote("comparing with the file already in "+repo+"...");
    if(GhCall(L"GET","/repos/"+repo+"/contents/"+path+"?ref="+br,std::string(),tok,st,resp,err)&&st==200){ oldSha=JStr(resp,"sha"); if(!oldSha.empty()&&oldSha==GitBlobSha(content)){ g_lastSync=(long long)time(nullptr); return "GitHub already has exactly this knowledge file, so there is nothing new to upload."; } }
    std::string body="{\"message\":\"Evolve Brain: update learned knowledge (automatic)\",\"content\":\""+B64(content)+"\",\"branch\":\""+br+"\""+(oldSha.empty()?std::string():",\"sha\":\""+oldSha+"\"")+"}";
    GhNote("uploading pg_knowledge_evolved.inc to branch "+br+" ("+std::to_string(content.size()/1024)+" KB)...");
    if(!GhCall(L"PUT","/repos/"+repo+"/contents/"+path,body,tok,st,resp,err)) return "Saved locally, but the GitHub upload failed: "+err+".";
    if(st!=200&&st!=201) return "Saved locally, but the GitHub upload failed: "+GhErr(st,resp)+".";
    g_lastSync=(long long)time(nullptr);
    size_t cp=resp.find("\"commit\":{"); std::string sha=cp==std::string::npos?std::string():JStr(resp,"sha",cp); if(sha.size()<7) return "Uploaded to GitHub, but I could not read the commit id, so I cannot watch the build. Type  check update  later.";
    GhNote("committed "+sha.substr(0,7)+"; GitHub is building and testing it",false); g_ghActive=true; std::thread(GhWatchRun,repo,tok,sha).detach();
    return "UPLOADED to GitHub: "+repo+" (branch "+br+", commit "+sha.substr(0,7)+"). GitHub is now building and testing it. When the tests pass I will download the finished build and tell you here; if they fail I will tell you that instead."; }
static void GhCheckUpdate(){
    std::string tok; if(!GhTokenLoad(tok)){ LoungeAppend("I need your GitHub token first: type  github token: <your token>.\n\n"); return; } std::string repo=g_ghRepo; SetStatus("Checking GitHub for the latest finished build...",true); LoungeAppend("Checking "+repo+" for the latest build that passed...\n"); WsLog("checking GitHub for the latest passing build");
    std::thread([repo,tok](){ std::string err,m; std::string br=GhDefaultBranch(repo,tok,err); if(br.empty()){ ChatPost("I could not check GitHub: "+err+"."); return; } DWORD st=0; std::string resp;
        if(!GhCall(L"GET","/repos/"+repo+"/actions/runs?branch="+br+"&status=success&per_page=1",std::string(),tok,st,resp,err)||st!=200){ ChatPost("I could not check GitHub: "+(err.empty()?GhErr(st,resp):err)+"."); return; }
        size_t wp=resp.find("\"workflow_runs\":[{\"id\":"); std::string runId; if(wp!=std::string::npos){ const char* q=resp.c_str()+wp+23; while(*q>='0'&&*q<='9') runId+=*q++; } if(runId.empty()){ ChatPost("GitHub has no passing build for "+repo+" yet."); return; }
        ChatPost(GhFetchRunArtifact(repo,tok,runId)); }).detach(); }
// what kind of file is this? (looks at the first bytes, never runs anything)
static std::string SniffType(const fs::path& p,bool& isArchive,bool& isText){
    isArchive=false; isText=false; std::ifstream f(p,std::ios::binary); unsigned char b[512]={0}; f.read((char*)b,sizeof b); size_t n=(size_t)f.gcount(); if(!n) return "empty file";
    auto has=[&](const char* m,size_t len,size_t off=0){ return n>=off+len&&memcmp(b+off,m,len)==0; };
    if(has("PK\x03\x04",4)||has("PK\x05\x06",4)){ isArchive=true; return "ZIP archive (also used by .jar, .apk, .docx and many game packages)"; }
    if(has("Rar!\x1A\x07",6)){ isArchive=true; return "RAR archive"; } if(has("7z\xBC\xAF\x27\x1C",6)){ isArchive=true; return "7-Zip archive"; } if(has("\x1F\x8B",2)){ isArchive=true; return "gzip data"; }
    if(has("BZh",3)){ isArchive=true; return "bzip2 data"; } if(has("\xFD" "7zXZ",5)){ isArchive=true; return "xz data"; } if(has("MSCF",4)){ isArchive=true; return "Cabinet (.cab) archive"; }
    if(n>=262&&memcmp(b+257,"ustar",5)==0){ isArchive=true; return "tar archive"; }
    if(has("MZ",2)) return "Windows program or library (exe/dll)"; if(has("%PDF",4)) return "PDF document"; if(has("\x89PNG",4)) return "PNG image"; if(has("\xFF\xD8\xFF",3)) return "JPEG image";
    if(has("SQLite format 3",15)) return "SQLite database"; if(has("OggS",4)) return "Ogg audio/video"; if(has("RIFF",4)) return "RIFF container (wav/avi/webp)"; if(has("DDS ",4)) return "DDS texture"; if(has("GGUF",4)) return "GGUF language model";
    size_t pr=0; for(size_t i=0;i<n;i++){ unsigned char c=b[i]; if(c==9||c==10||c==13||(c>=32&&c<127)||c>=128) pr++; } if(pr*100/n>=95&&!memchr(b,0,n)){ isText=true; return "text file"; }
    return "unknown binary data"; }
// ---------------------------------------------------------------- Episodic memory (Developers Lounge): archive conversations, recall them by topic, sync the archive with GitHub (always after a Yes)
// Archives live in %APPDATA%\Poneglyph\Brain\Memory (one .md per conversation, private details removed). Nothing leaves this PC unless the owner says Yes to a GitHub sync.
// On GitHub the archive goes into its own folder:  Poneglyph-Memory/episodes/<year>/<month>/<file>.md  (plus a README.md that explains it).
static std::mutex g_memMx; static std::atomic<bool> g_memBusy(false); static bool g_memPend=false, g_memNeedPublic=false; static std::string g_memLastQ, g_memLastBlock, g_memTrimNote;
static fs::path ModsRoot();
static fs::path MemDir(){ fs::path d=appDataDir()/"Brain"/"Memory"; std::error_code ec; fs::create_directories(d,ec); return d; }
static std::string MemRepoName(){ return g_memRepo.empty()?g_ghRepo:g_memRepo; }
static std::set<std::string> MemReadList(const char* f){ std::set<std::string> s; std::ifstream i(MemDir()/f); std::string l; while(std::getline(i,l)){ while(!l.empty()&&(l.back()=='\r'||l.back()==' ')) l.pop_back(); if(!l.empty()) s.insert(l); } return s; }
static void MemAddList(const char* f,const std::string& n){ std::ofstream o(MemDir()/f,std::ios::app); o<<n<<"\n"; }
static std::vector<std::string> MemTerms(const std::string& t){
    static const std::set<std::string> stop={"the","and","for","are","but","not","you","your","with","this","that","what","when","where","which","who","how","why","can","could","would","should","will","have","has","had","was","were","been","from","into","about","there","their","them","they","then","than","also","just","like","need","want","make","made","does","did","dont","tell","give","show","please","some","any","all","its","our","out","use","using","get","got","let","now","yes","poneglyph","sogeking","memory","remember","earlier","said"};
    std::vector<std::string> v; std::string w; auto fin=[&](){ if(w.size()>=3){ std::string s=w; if(s.size()>4&&s.back()=='s'&&s[s.size()-2]!='s') s.pop_back(); if(!stop.count(s)&&!stop.count(w)&&std::find(v.begin(),v.end(),s)==v.end()) v.push_back(s); } w.clear(); };
    for(unsigned char c:t){ if(std::isalnum(c)) w.push_back((char)std::tolower(c)); else fin(); } fin(); return v; }
static std::string MemNeutral(std::string s){ size_t p=0; while((p=s.find("---",p))!=std::string::npos){ s.replace(p,3,"- -"); p+=3; } return s; }   // archived text can never fake a context marker
static std::string MemStrip(const std::string& t){   // notices Poneglyph itself wrote (memory, sync, library lines) must never become "memories"
    std::string o; std::istringstream is(t); std::string l; bool skip=false;
    static const char* noise[]={"Memory: ","  I am using what we found","Library sync:","Library: I saved","  UPLOAD ","  PULL ","The repository is ","Because it is public","(Memory: ","Recovery: "};
    while(std::getline(is,l)){ std::string s=l; if(!s.empty()&&s.back()=='\r') s.pop_back();
        if(s.compare(0,25,"From our earlier conversa")==0){ skip=true; continue; }
        if(skip){ if(s.compare(0,3,"You")==0) skip=false; else continue; }
        bool nz=false; for(const char* n:noise) if(s.compare(0,std::strlen(n),n)==0) nz=true; if(s.compare(0,6,"  - 20")==0&&s.find(" - \"")==std::string::npos&&s.find(": \"")!=std::string::npos) nz=true; if(nz) continue;
        o+=s; o+="\n"; }
    return o; }
static bool MemIsCmdBlock(const std::string& b){ std::string h=pg::toLower(b.substr(0,std::min<size_t>(b.size(),40))); for(const char* s:{"you: upload","you: pull","you: sync","you: archive","you: recall","you: memory","you: wrong","you: good","you: yes","you: no\n","you: stop"}) if(h.compare(0,std::strlen(s),s)==0) return true; return false; }
static std::string MemFileText(const fs::path& p){ std::ifstream f(p,std::ios::binary); std::string t((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); if(t.size()>300000) t.resize(300000); return t; }
struct MemHit{ std::string file,when,title,text; double score=0; bool pulled=false; };
static std::vector<MemHit> MemSearch(const std::string& q,size_t maxHits){
    std::vector<MemHit> out; std::vector<std::string> qt=MemTerms(q); if(qt.empty()) return out;
    if(qt.size()==1&&qt[0].size()<5&&!std::isdigit((unsigned char)qt[0][0])) return out;   // one short common word is not a topic
    std::error_code ec; std::vector<fs::path> files; for(fs::directory_iterator it(MemDir(),ec),end; !ec&&it!=end; it.increment(ec)){ std::error_code e2; if(it->is_regular_file(e2)&&it->path().extension()==".md") files.push_back(it->path()); }
    for(const char* k:{"code","algorithms","calculations"}){ std::error_code e3; for(fs::directory_iterator it(MemDir()/"Library"/k,e3),end; !e3&&it!=end; it.increment(e3)){ std::error_code e2; if(it->is_regular_file(e2)&&it->path().extension()==".md") files.push_back(it->path()); } }
    std::sort(files.begin(),files.end(),[](const fs::path& a,const fs::path& b){ return a.filename()>b.filename(); }); if(files.size()>300) files.resize(300);
    struct Blk{ size_t ep; std::string txt; std::set<std::string> toks; }; struct Ep{ std::string name,title,when; bool pulled=false; };
    std::vector<Ep> eps; std::vector<Blk> blks; std::set<std::string> pulled=MemReadList("pulled.txt");
    for(auto& p:files){ std::string t=MemStrip(MemFileText(p)); Ep e; e.name=pathToUtf8(p.filename()); e.pulled=pulled.count(e.name)>0; if(t.compare(0,2,"# ")==0){ size_t nl=t.find('\n'); e.title=t.substr(2,nl==std::string::npos?std::string::npos:nl-2); } size_t dp=t.find("\nDate: "); if(dp!=std::string::npos&&dp<600){ size_t de=t.find('\n',dp+7); e.when=t.substr(dp+7,de==std::string::npos?std::string::npos:de-dp-7); }
        size_t bs=t.find("\n---\n"); std::string body=bs==std::string::npos?t:t.substr(bs+5); eps.push_back(e); size_t at=0;
        while(at<body.size()){ size_t nx=body.find("\nYou: ",at+1); std::string b=body.substr(at,nx==std::string::npos?std::string::npos:nx-at); at=nx==std::string::npos?body.size():nx+1; if(b.size()<20||MemIsCmdBlock(b)) continue; if(b.size()>3000) b.resize(3000); Blk k; k.ep=eps.size()-1; k.txt=b; for(auto& w:MemTerms(b)) k.toks.insert(w); blks.push_back(std::move(k)); if(blks.size()>40000) break; } }
    if(blks.empty()) return out; std::map<std::string,int> df; for(auto& b:blks) for(auto& w:qt) if(b.toks.count(w)) df[w]++;
    std::vector<std::pair<double,size_t>> sc; size_t need=qt.size()>=5?3:std::min<size_t>(2,qt.size());
    for(size_t i=0;i<blks.size();i++){ size_t m=0; double s=0; for(auto& w:qt) if(blks[i].toks.count(w)){ m++; s+=std::log(1.0+(double)blks.size()/(double)std::max(1,df[w])); } if(m>=need) sc.push_back({s,i}); }
    std::sort(sc.begin(),sc.end(),[](const std::pair<double,size_t>& a,const std::pair<double,size_t>& b){ return a.first>b.first; }); std::set<size_t> seen;
    for(auto& x:sc){ const Blk& b=blks[x.second]; if(seen.count(b.ep)) continue; seen.insert(b.ep); MemHit h; h.file=eps[b.ep].name; h.when=eps[b.ep].when.empty()?h.file.substr(0,8):eps[b.ep].when; h.title=eps[b.ep].title; h.pulled=eps[b.ep].pulled; h.score=x.first; std::string tx=b.txt; if(tx.size()>700){ tx.resize(700); size_t sp=tx.find_last_of(" \n"); if(sp!=std::string::npos&&sp>500) tx.resize(sp); tx+=" ..."; } h.text=MemNeutral(tx); out.push_back(h); if(out.size()>=maxHits) break; }
    return out; }
static std::string MemBlock(const std::string& q){
    if(!g_memOn) return std::string(); if(q==g_memLastQ) return g_memLastBlock; { std::string lq=pg::toLower(q); for(const char* fb:{"good","wrong","yes","no","ok","okay","thanks","thank you","stop","continue","proceed","next","bad","right","correct","yes public","keep that","keep this"}) if(lq==fb) return std::string(); if(MemTerms(q).size()<2) return std::string(); } g_memLastQ=q; g_memLastBlock.clear();
    std::vector<MemHit> hits=MemSearch(q,3); if(hits.empty()) return g_memLastBlock;
    std::string blk="---MEMORY---\n",shown; for(auto& h:hits){ blk+="["+h.when+" - "+h.title+"] "+h.text+"\n"; shown+="\n  - "+h.when+": \""+h.title+"\" ("+(h.pulled?"pulled from GitHub":"this PC")+")"; }
    if(blk.size()>2600) blk.resize(2600); blk+="\n---ENDMEMORY---\n"; g_memLastBlock=blk;
    { std::string one; for(size_t hi=0;hi<hits.size();hi++){ std::string tt=hits[hi].title; if(tt.size()>45) tt.resize(45); one+=(hi?", ":"")+std::string("\"")+tt+"\" ("+hits[hi].when.substr(0,10)+")"; } (void)shown; LoungeAppend("(Memory: used "+std::to_string(hits.size())+" earlier chat"+(hits.size()>1?"s":"")+": "+one+")\n"); } return g_memLastBlock; }
static std::string MemArchiveText(const std::string& raw,std::string& why){
    size_t you=0; for(size_t p=0;(p=raw.find("You: ",p))!=std::string::npos;p+=5) if(p==0||raw[p-1]=='\n') you++;
    if(you<2){ why="I need at least two of your messages in the conversation"; return std::string(); }
    std::string clean=MemStrip(pg::sanitizeText(raw,NetNames())); size_t fy=clean.find("You: "); std::string title; { size_t p=fy; while(p!=std::string::npos){ size_t e=clean.find('\n',p); std::string l=clean.substr(p+5,e==std::string::npos?std::string::npos:e-p-5); if(MemTerms(l).size()>=2){ title=l; break; } p=clean.find("\nYou: ",p+1); if(p!=std::string::npos) p++; } if(title.empty()&&fy!=std::string::npos){ size_t e=clean.find('\n',fy); title=clean.substr(fy+5,e==std::string::npos?std::string::npos:e-fy-5); } }
    if(title.size()>70){ title.resize(70); } while(!title.empty()&&(title.back()==' '||title.back()=='\r')) title.pop_back(); if(title.empty()) title="Lounge conversation";
    std::map<std::string,int> freq; { std::istringstream is(clean); std::string l; while(std::getline(is,l)) for(auto& w:MemTerms(l)) freq[w]++; } std::vector<std::pair<int,std::string>> fv; for(auto& kv:freq) fv.push_back({kv.second,kv.first}); std::sort(fv.begin(),fv.end(),[](const std::pair<int,std::string>& a,const std::pair<int,std::string>& b){ return a.first!=b.first?a.first>b.first:a.second<b.second; });
    std::string topics; for(size_t i=0;i<fv.size()&&i<8;i++) topics+=(i?", ":"")+fv[i].second;
    SYSTEMTIME st; GetLocalTime(&st); char d1[40],d2[40]; std::snprintf(d1,sizeof d1,"%04d%02d%02d-%02d%02d%02d",(int)st.wYear,(int)st.wMonth,(int)st.wDay,(int)st.wHour,(int)st.wMinute,(int)st.wSecond); std::snprintf(d2,sizeof d2,"%04d-%02d-%02d %02d:%02d",(int)st.wYear,(int)st.wMonth,(int)st.wDay,(int)st.wHour,(int)st.wMinute);
    std::string slug; for(unsigned char c:title){ if(std::isalnum(c)) slug.push_back((char)std::tolower(c)); else if(!slug.empty()&&slug.back()!='-') slug.push_back('-'); if(slug.size()>=32) break; } while(!slug.empty()&&slug.back()=='-') slug.pop_back(); if(slug.empty()) slug="chat";
    std::string name=std::string(d1)+"-"+slug+".md"; size_t cut=fy==std::string::npos?0:fy; std::string body=clean.substr(cut); if(body.size()>250000) body.resize(250000);
    std::string t="# "+title+"\nDate: "+d2+"\nTopics: "+topics+"\nSource: Developers Lounge (Poneglyph and Sogeking). Private details were removed before saving.\n---\n"+body+"\n";
    std::ofstream o(MemDir()/name,std::ios::binary); if(!o){ why="I could not write to the memory folder"; return std::string(); } o.write(t.data(),(std::streamsize)t.size()); return name; }
static bool MemArchiveNow(std::string& msg){
    size_t from=std::min(g_memArchLen,g_loungeText.size()); std::string why; std::string f=MemArchiveText(g_loungeText.substr(from),why);
    if(f.empty()){ msg="Memory: nothing archived ("+why+")."; return false; } g_memArchLen=g_loungeText.size(); WsLog("memory: archived "+f);
    size_t waiting=0; { std::set<std::string> up=MemReadList("uploaded.txt"),pl=MemReadList("pulled.txt"); std::error_code ec; for(fs::directory_iterator it(MemDir(),ec),end; !ec&&it!=end; it.increment(ec)){ std::string n=pathToUtf8(it->path().filename()); if(it->path().extension()==".md"&&!up.count(n)&&!pl.count(n)) waiting++; } }
    msg="Memory: I archived this conversation as "+f+" in my episodic memory ("+pathToUtf8(MemDir())+"). It stays on this PC. "+std::to_string(waiting)+" archived conversation(s) are not on GitHub yet; say  upload archive  and I will ask you first."; return true; }
static void MemOnTrim(size_t n){ size_t from=std::min(g_memArchLen,n); std::string why; if(from<n){ std::string f=MemArchiveText(g_loungeText.substr(from,n-from),why); if(!f.empty()) g_memTrimNote="Memory: the chat got long, so I archived the older part as "+f+" before removing it from this window. Nothing was lost; I can recall it by topic.\n\n"; } g_memArchLen=g_memArchLen>n?g_memArchLen-n:0; }
static std::string MemTakeTrimNote(){ std::string t=g_memTrimNote; g_memTrimNote.clear(); return t; }
static void MemArchiveOnExit(){ std::string m; if(MemArchiveNow(m)){ size_t a=m.find("as ")+3, b=m.find(' ',a); std::ofstream o(MemDir()/"_notice.txt",std::ios::trunc); o<<m.substr(a,b-a)<<"\n"; } }
static void MemStartupNotice(){ static bool done=false; if(done) return; done=true; fs::path p=MemDir()/"_notice.txt"; std::ifstream i(p); std::string f; if(i&&std::getline(i,f)&&!f.empty()){ while(!f.empty()&&(f.back()=='\r'||f.back()==' ')) f.pop_back(); g_loungeText+="Memory: when you last closed Poneglyph I archived that Lounge conversation as "+f+". It is on this PC only; say  upload archive  to send it to GitHub (I will ask first).\n\n"; } i.close(); std::error_code ec; fs::remove(p,ec); }
// ---- Library: everything Poneglyph and Sogeking make (code, algorithms, calculations, mods) plus the Brain's own knowledge files can be synced with GitHub, always after a Yes.
//   Poneglyph-Memory/episodes/<year>/<month>/   conversations            Poneglyph-Memory/code/<year>/<month>/          code they wrote
//   Poneglyph-Memory/algorithms/<year>/<month>/ algorithms                Poneglyph-Memory/calculations/<year>/<month>/  calculations
//   Poneglyph-Memory/mods/<mod name>/...        mod projects (text files)  Poneglyph-Memory/brain-library/               the Brain's learned facts and studied passages
static bool MemSafePath(const std::string& s){ if(s.empty()||s.size()>200||s[0]=='/'||s.find("..")!=std::string::npos||s.find("//")!=std::string::npos) return false; for(unsigned char c:s) if(!(std::isalnum(c)||c=='/'||c=='-'||c=='_'||c=='.')) return false; return true; }
static bool MemTextExt(const fs::path& p){ std::string e=pg::toLower(pathToUtf8(p.extension())); static const std::set<std::string> ok={".cpp",".c",".h",".hpp",".inc",".ini",".txt",".md",".json",".cmake",".py",".lua",".cs",".js",".bat",".asm",".def",".rc",".xml",".yml",".yaml",".tsv"}; return ok.count(e)>0; }
static const char* kLibKinds[3]={"code","algorithms","calculations"};
static fs::path LibDir(const std::string& kind){ fs::path d=MemDir()/"Library"/kind; std::error_code ec; fs::create_directories(d,ec); return d; }
// called for every answer that contains code: saves code, algorithms and calculations into the library (local only; nothing is uploaded here)
static void LibCapture(const std::string& q,const std::string& text){
    if(!g_memOn||text.size()<80) return; std::string lq=pg::toLower(q), lt=pg::toLower(text); bool fence=text.find("```")!=std::string::npos;
    bool algo=lq.find("algorithm")!=std::string::npos||(lt.find("algorithm")!=std::string::npos&&fence);
    bool calc=false; for(const char* k:{"calculate","compute","solve","equation","formula","percent","how many","sum of","average","derivative","integral","probability"}) if(lq.find(k)!=std::string::npos) calc=true; if(!calc){ size_t p=text.find(" = "); if(p!=std::string::npos&&p>0&&p+3<text.size()&&std::isdigit((unsigned char)text[p-1])&&std::isdigit((unsigned char)text[p+3])) calc=true; }
    const char* kind=algo?"algorithms":(calc&&!fence)?"calculations":fence?"code":nullptr; if(!kind) return;
    std::string title=pg::sanitizeText(q,NetNames()); if(title.size()>70) title.resize(70); while(!title.empty()&&(title.back()==' '||title.back()=='\n'||title.back()=='\r')) title.pop_back(); if(title.empty()) title="generated work";
    SYSTEMTIME st; GetLocalTime(&st); char d1[40],d2[40]; std::snprintf(d1,sizeof d1,"%04d%02d%02d-%02d%02d%02d",(int)st.wYear,(int)st.wMonth,(int)st.wDay,(int)st.wHour,(int)st.wMinute,(int)st.wSecond); std::snprintf(d2,sizeof d2,"%04d-%02d-%02d %02d:%02d",(int)st.wYear,(int)st.wMonth,(int)st.wDay,(int)st.wHour,(int)st.wMinute);
    std::string slug; for(unsigned char c:title){ if(std::isalnum(c)) slug.push_back((char)std::tolower(c)); else if(!slug.empty()&&slug.back()!='-') slug.push_back('-'); if(slug.size()>=32) break; } while(!slug.empty()&&slug.back()=='-') slug.pop_back(); if(slug.empty()) slug="work";
    std::string name=std::string(d1)+"-"+slug+".md"; std::string body=pg::sanitizeText(text,NetNames()); if(body.size()>200000) body.resize(200000);
    std::string t="# "+title+"\nDate: "+d2+"\nKind: "+kind+"\nSource: written inside Poneglyph (Developers Lounge). Private details were removed before saving.\n---\nYou: "+title+"\n"+body+"\n";
    std::ofstream o(LibDir(kind)/name,std::ios::binary); if(!o) return; o.write(t.data(),(std::streamsize)t.size()); o.close(); WsLog(std::string("library: saved ")+kind+" "+name);
    ChatPost(std::string("Library: I saved this ")+(algo?"algorithm":calc&&!fence?"calculation":"code")+" in my library as "+kind+"/"+name+" (this PC only). Say  upload library  to send the library to GitHub; I will ask first."); }
struct SyncItem{ std::string cat,label,local,remote,sha; bool update=false; std::string note; };
static void MemLocalItems(std::vector<SyncItem>& v){
    std::error_code ec; auto ymd=[](const std::string& n){ return n.substr(0,4)+"/"+n.substr(4,2)+"/"+n; };
    for(fs::directory_iterator it(MemDir(),ec),end; !ec&&it!=end; it.increment(ec)){ std::string n=pathToUtf8(it->path().filename()); std::error_code e2; if(it->is_regular_file(e2)&&it->path().extension()==".md"&&n.size()>=16&&std::isdigit((unsigned char)n[0])&&MemSafePath(n)) v.push_back({"conversations",n,pathToUtf8(it->path()),"Poneglyph-Memory/episodes/"+ymd(n),"",false}); }
    for(const char* k:kLibKinds){ std::error_code e3; for(fs::directory_iterator it(MemDir()/"Library"/k,e3),end; !e3&&it!=end; it.increment(e3)){ std::string n=pathToUtf8(it->path().filename()); std::error_code e2; if(it->is_regular_file(e2)&&it->path().extension()==".md"&&n.size()>=16&&std::isdigit((unsigned char)n[0])&&MemSafePath(n)) v.push_back({k,n,pathToUtf8(it->path()),std::string("Poneglyph-Memory/")+k+"/"+ymd(n),"",false}); } }
    { std::error_code e6; for(fs::directory_iterator it(MemDir()/"Recovery",e6),end; !e6&&it!=end; it.increment(e6)){ std::string n=pathToUtf8(it->path().filename()); std::error_code e2; if(it->is_regular_file(e2)&&it->path().extension()==".md"&&n.size()>=16&&std::isdigit((unsigned char)n[0])&&MemSafePath(n)) v.push_back({"recovery",n,pathToUtf8(it->path()),"Poneglyph-Memory/recovery/"+ymd(n),"",false}); } }
    { fs::path mr=ModsRoot(); int cnt=0; std::error_code e4; for(fs::recursive_directory_iterator it(mr,fs::directory_options::skip_permission_denied,e4),end; !e4&&it!=end&&cnt<400; it.increment(e4)){ if(it.depth()>4){ it.disable_recursion_pending(); continue; } std::error_code e2; if(!it->is_regular_file(e2)||!MemTextExt(it->path())) continue; auto sz=fs::file_size(it->path(),e2); if(e2||sz>200000||sz==0) continue; std::string rel=pathToUtf8(fs::relative(it->path(),mr,e2)); for(auto& c:rel) if(c=='\\') c='/'; if(rel.find(".pg_bak")!=std::string::npos||rel.find(".log")!=std::string::npos) continue; std::string rp="Poneglyph-Memory/mods/"+rel; if(!MemSafePath(rp)) continue; v.push_back({"mods",rel,pathToUtf8(it->path()),rp,"",false}); cnt++; } }
    for(const char* b:{"learned_facts.tsv","studied.tsv","assoc.tsv"}){ fs::path p=appDataDir()/"Brain"/b; std::error_code e2; if(fs::is_regular_file(p,e2)){ auto sz=fs::file_size(p,e2); if(!e2&&sz>0&&sz<=20000000) v.push_back({"brain-library",b,pathToUtf8(p),std::string("Poneglyph-Memory/brain-library/")+b,"",false}); } }
    { fs::path p=appDataDir()/"Brain"/"trading_lessons.tsv"; std::error_code e2; if(fs::is_regular_file(p,e2)){ auto sz=fs::file_size(p,e2); if(!e2&&sz>0&&sz<=20000000) v.push_back({"brain-library","trading_lessons.tsv",pathToUtf8(p),"Poneglyph-Memory/trading/trading_lessons.tsv","",false}); } } }
static std::set<std::string> MemLines(const std::string& t){ std::set<std::string> s; std::istringstream is(t); std::string l; while(std::getline(is,l)){ while(!l.empty()&&(l.back()=='\r'||l.back()==' ')) l.pop_back(); if(!l.empty()) s.insert(l); } return s; }
static std::string MemUnion(const std::string& base,const std::string& other,size_t& added){ std::set<std::string> have=MemLines(base); std::string o=base; if(!o.empty()&&o.back()!='\n') o+="\n"; added=0; std::istringstream is(other); std::string l; while(std::getline(is,l)){ while(!l.empty()&&(l.back()=='\r'||l.back()==' ')) l.pop_back(); if(!l.empty()&&!have.count(l)){ have.insert(l); o+=l+"\n"; added++; } } return o; }
static std::string MemReadAll(const std::string& p){ std::ifstream f(fs::path(W(p)),std::ios::binary); return std::string((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); }
struct MemPlan{ std::string repo,br; bool doUp=false,doDown=false,priv=true,hasReadme=false; std::vector<SyncItem> up,down; };
static MemPlan g_memPlan;
static void MemRunPlan(MemPlan pl){
    std::string tok; if(!GhTokenLoad(tok)){ ChatPost("Library sync: the GitHub token is no longer available, so I stopped."); g_memBusy=false; return; }
    int upOk=0,dnOk=0,bad=0; DWORD st=0; std::string resp,err;
    if(!pl.up.empty()&&!pl.hasReadme){ std::string rd="# Poneglyph library\n\nEverything Poneglyph and Sogeking made, archived by Poneglyph with the owner's permission. Private details (user name, paths, addresses) were removed from conversations, code and calculations before upload.\n\n- `episodes/<year>/<month>/` conversations from the Developers Lounge\n- `code/`, `algorithms/`, `calculations/` (`<year>/<month>/`) what they wrote and worked out\n- `recovery/<year>/<month>/` sessions saved after an unexpected close (private details removed)\n- `mods/<mod name>/` mod projects (text files only: source, settings, notes)\n- `brain-library/` the Brain's learned facts and studied passages (one entry per line; Poneglyph merges them, it never overwrites)\n- `trading/` lessons the Trading Bot learned from its closed trades (no account numbers or logins; uploaded only when this repository is private)\n\nPoneglyph and Sogeking search this by topic and pull from it when it helps an answer.\n"; std::string body="{\"message\":\"Poneglyph library: add README\",\"content\":\""+B64(rd)+"\",\"branch\":\""+pl.br+"\"}"; GhNote("creating the folder Poneglyph-Memory on "+pl.repo); GhCall(L"PUT","/repos/"+pl.repo+"/contents/Poneglyph-Memory/README.md",body,tok,st,resp,err); }
    int i=0; for(auto& it:pl.up){ i++; std::string c=MemReadAll(it.local); std::string rem=it.sha; if(it.cat=="brain-library"&&!it.sha.empty()){ std::string rc; DWORD s2=0; std::string e2; if(GhCall(L"GET","/repos/"+pl.repo+"/contents/"+it.remote+"?ref="+pl.br,std::string(),tok,s2,rc,e2,false,nullptr,true)&&s2==200){ size_t ad=0; c=MemUnion(rc,c,ad); } }
        if(c.empty()){ bad++; continue; } ChatPost("Library sync: uploading "+std::to_string(i)+" of "+std::to_string(pl.up.size())+" ["+it.cat+"] "+it.remote); GhNote("uploading "+it.label,false);
        std::string body="{\"message\":\"Poneglyph library: "+(it.update?std::string("update "):std::string("add "))+JsonEsc(it.label)+"\",\"content\":\""+B64(c)+"\",\"branch\":\""+pl.br+"\""+(it.update&&!rem.empty()?",\"sha\":\""+rem+"\"":std::string())+"}";
        if(GhCall(L"PUT","/repos/"+pl.repo+"/contents/"+it.remote,body,tok,st,resp,err)&&(st==200||st==201)){ upOk++; if(it.cat=="conversations") MemAddList("uploaded.txt",it.label); } else { bad++; ChatPost("Library sync: could not upload "+it.label+": "+(err.empty()?GhErr(st,resp):err)); } }
    i=0; for(auto& it:pl.down){ i++; ChatPost("Library sync: pulling "+std::to_string(i)+" of "+std::to_string(pl.down.size())+" ["+it.cat+"] "+it.remote); GhNote("pulling "+it.label,false);
        if(!MemSafePath(it.remote)||!MemSafePath(it.label.find('/')==std::string::npos?it.label:std::string("a/")+it.label)){ bad++; continue; }
        if(!GhCall(L"GET","/repos/"+pl.repo+"/contents/"+it.remote+"?ref="+pl.br,std::string(),tok,st,resp,err,false,nullptr,true)||st!=200||resp.size()<4||resp.size()>(it.cat=="brain-library"?20000000u:1000000u)){ bad++; ChatPost("Library sync: could not pull "+it.label+": "+(err.empty()?GhErr(st,resp):err)); continue; }
        if(it.cat=="brain-library"){ size_t ad=0; std::string cur=MemReadAll(it.local); std::string un=MemUnion(cur,resp,ad); if(ad>0){ std::ofstream o(fs::path(W(it.local)),std::ios::binary|std::ios::trunc); o.write(un.data(),(std::streamsize)un.size()); } dnOk++; ChatPost("Library sync: merged "+std::to_string(ad)+" new line(s) into "+it.label); continue; }
        if((it.cat=="conversations"||it.cat==kLibKinds[0]||it.cat==kLibKinds[1]||it.cat==kLibKinds[2])&&resp.compare(0,2,"# ")!=0){ bad++; continue; }
        std::error_code ec; fs::path lp=fs::path(W(it.local)); fs::create_directories(lp.parent_path(),ec); if(fs::exists(lp,ec)){ bad++; continue; } std::ofstream o(lp,std::ios::binary); o.write(resp.data(),(std::streamsize)resp.size()); o.close(); dnOk++; if(it.cat=="conversations"){ MemAddList("pulled.txt",it.label); MemAddList("uploaded.txt",it.label); } else if(it.cat!="mods"){ MemAddList("pulled.txt",it.label); } }
    g_memLastQ.clear(); g_lastSync=(long long)time(nullptr); GhNote("library sync finished",false);
    ChatPost("Library sync: GitHub sync finished. Uploaded "+std::to_string(upOk)+", pulled or merged "+std::to_string(dnOk)+(bad?(", failed "+std::to_string(bad)):std::string())+". "+(dnOk?"Pulled conversations and library items are searchable now; merged Brain knowledge is used from the next question.":"")); g_memBusy=false; }
static void MemPlanSync(bool doUp,bool doDown,bool autoRun=false){
    if(g_memBusy){ if(!autoRun) LoungeAppend("Library sync: a GitHub sync is already running.\n\n"); return; }
    std::string tok; if(!GhTokenLoad(tok)){ LoungeAppend("Library sync: I need your GitHub token first. Type  github token: <your token>  (a fine-grained token for "+MemRepoName()+" with Contents: read and write). It is stored encrypted and never shown.\n\n"); return; }
    g_memBusy=true; std::string repo=MemRepoName(); if(!autoRun) LoungeAppend("Library sync: checking "+repo+" on GitHub (read-only) to see what is saved there...\n\n");
    std::thread([doUp,doDown,autoRun,repo,tok](){
        std::string err,resp; DWORD st=0; std::string br=GhDefaultBranch(repo,tok,err); if(br.empty()){ if(autoRun){ g_memBusy=false; return; } ChatPost("Library sync: I could not reach "+repo+": "+(err.empty()?std::string("unknown error"):err)+". Nothing was sent."); g_memBusy=false; return; }
        MemPlan pl; pl.repo=repo; pl.br=br; pl.doUp=doUp; pl.doDown=doDown; if(GhCall(L"GET","/repos/"+repo,std::string(),tok,st,resp,err)&&st==200) pl.priv=resp.find("\"private\":true")!=std::string::npos; else pl.priv=false;
        std::map<std::string,std::string> remote; bool trunc=false; if(GhCall(L"GET","/repos/"+repo+"/git/trees/"+br+"?recursive=1",std::string(),tok,st,resp,err)&&st==200){ trunc=resp.find("\"truncated\":true")!=std::string::npos; size_t p=0; while((p=resp.find("\"path\":\"",p))!=std::string::npos){ std::string path=JStr(resp,"path",p); size_t np=resp.find("\"path\":\"",p+8); std::string ty=JStr(resp,"type",p), sh=JStr(resp,"sha",p); if(np!=std::string::npos){ size_t tp=resp.find("\"type\":\"",p); if(tp>np) ty.clear(); size_t sp=resp.find("\"sha\":\"",p); if(sp>np) sh.clear(); } p+=8; if(path=="Poneglyph-Memory/README.md") pl.hasReadme=true; if(ty=="blob"&&path.compare(0,16,"Poneglyph-Memory")==0) remote[path]=sh; } }
        std::vector<SyncItem> local; MemLocalItems(local); if(!pl.priv) local.erase(std::remove_if(local.begin(),local.end(),[](const SyncItem& x){ return x.remote.compare(0,25,"Poneglyph-Memory/trading/")==0; }),local.end()); std::set<std::string> localRemote, upl=MemReadList("uploaded.txt");
        for(auto& it:local){ localRemote.insert(it.remote); auto f=remote.find(it.remote);
            if(f==remote.end()){ if(doUp) pl.up.push_back(it); continue; }
            if(it.cat=="conversations") { if(!upl.count(it.label)){ MemAddList("uploaded.txt",it.label); upl.insert(it.label); } continue; } if(it.cat!="mods"&&it.cat!="brain-library") continue;
            std::string c=MemReadAll(it.local); if(GitBlobSha(c)==f->second) continue;
            if(it.cat=="mods"){ if(doUp){ SyncItem u=it; u.sha=f->second; u.update=true; pl.up.push_back(u); } continue; }
            std::string rc; DWORD s2=0; std::string e2; if(!GhCall(L"GET","/repos/"+repo+"/contents/"+it.remote+"?ref="+br,std::string(),tok,s2,rc,e2,false,nullptr,true)||s2!=200) continue; size_t toLocal=0,toRemote=0; MemUnion(c,rc,toLocal); MemUnion(rc,c,toRemote);
            if(doDown&&toLocal>0){ SyncItem d=it; d.note=" (+"+std::to_string(toLocal)+" line(s) to merge in)"; d.sha=f->second; pl.down.push_back(d); }
            if(doUp&&toRemote>0){ SyncItem u=it; u.note=" (+"+std::to_string(toRemote)+" line(s) to add on GitHub)"; u.sha=f->second; u.update=true; pl.up.push_back(u); } }
        if(doDown){ fs::path mr=ModsRoot(); for(auto& kv:remote){ if(localRemote.count(kv.first)) continue; const std::string& rp=kv.first; if(!MemSafePath(rp)||rp=="Poneglyph-Memory/README.md") continue; std::string rest=rp.substr(17); size_t sl=rest.find('/'); if(sl==std::string::npos) continue; std::string top=rest.substr(0,sl), tail=rest.substr(sl+1); SyncItem d; d.remote=rp; d.sha=kv.second;
                if(top=="episodes"){ size_t l2=rp.rfind('/'); d.cat="conversations"; d.label=rp.substr(l2+1); d.local=pathToUtf8(MemDir()/W(d.label)); if(d.label.size()<16||!std::isdigit((unsigned char)d.label[0])) continue; }
                else if(top=="code"||top=="algorithms"||top=="calculations"){ size_t l2=rp.rfind('/'); d.cat=top; d.label=rp.substr(l2+1); d.local=pathToUtf8(LibDir(top)/W(d.label)); if(d.label.size()<16||!std::isdigit((unsigned char)d.label[0])) continue; }
                else if(top=="mods"){ if(!MemTextExt(fs::path(W(tail)))) continue; d.cat="mods"; d.label=tail; fs::path lp=mr; { std::string t2=tail; size_t a=0; while(true){ size_t b=t2.find('/',a); lp/=W(t2.substr(a,b==std::string::npos?std::string::npos:b-a)); if(b==std::string::npos) break; a=b+1; } } d.local=pathToUtf8(lp); std::error_code e5; if(fs::exists(lp,e5)) continue; }
                else if(top=="brain-library"){ d.cat="brain-library"; d.label=tail; d.local=pathToUtf8(appDataDir()/"Brain"/W(tail)); if(tail!="learned_facts.tsv"&&tail!="studied.tsv"&&tail!="assoc.tsv") continue; std::error_code e5; if(fs::exists(fs::path(W(d.local)),e5)) continue; }
                else if(top=="trading"){ if(tail!="trading_lessons.tsv") continue; d.cat="brain-library"; d.label=tail; d.local=pathToUtf8(appDataDir()/"Brain"/W(tail)); std::error_code e5; if(fs::exists(fs::path(W(d.local)),e5)) continue; }
                else continue; pl.down.push_back(d); } }
        if(pl.up.empty()&&pl.down.empty()){ if(autoRun){ g_lastSync=(long long)time(nullptr); g_memBusy=false; return; } ChatPost("Library sync: everything is already in sync. This PC has "+std::to_string(local.size())+" saved item(s); GitHub ("+repo+") has "+std::to_string(remote.size())+" in the Poneglyph-Memory folder."+(trunc?" (GitHub listed only part of a very large repository.)":"")); g_memBusy=false; return; }
        auto summarize=[&](const std::vector<SyncItem>& v,const char* verb)->std::string{ std::map<std::string,std::vector<const SyncItem*>> by; for(auto& x:v) by[x.cat].push_back(&x); std::string m; for(auto& kv:by){ m+="  "+std::string(verb)+" "+std::to_string(kv.second.size())+" in ["+kv.first+"]:"; for(size_t i=0;i<kv.second.size()&&i<4;i++) m+="\n     "+kv.second[i]->label+kv.second[i]->note; if(kv.second.size()>4) m+="\n     ... and "+std::to_string(kv.second.size()-4)+" more"; m+="\n"; } return m; };
        if(autoRun){ std::string am="Auto sync (you allowed this, so I am not asking): "+repo+", folder Poneglyph-Memory.\n"; if(!pl.up.empty()) am+=summarize(pl.up,"SENDING"); if(!pl.down.empty()) am+=summarize(pl.down,"PULLING"); ChatPost(am); MemRunPlan(pl); return; }
        std::string m="Library sync: here is what a sync with "+repo+" (branch "+br+") would do, in the folder Poneglyph-Memory:\n"; if(!pl.up.empty()) m+=summarize(pl.up,"UPLOAD"); if(!pl.down.empty()) m+=summarize(pl.down,"PULL");
        m+="  The repository is "+std::string(pl.priv?"PRIVATE (only people you gave access to can read it).":"PUBLIC: anyone on the internet could read uploaded files.")+" Private details were removed from conversations, code and calculations; mod projects and Brain knowledge are uploaded as they are on this PC, so look at the list above.\n";
        bool needPub=!pl.up.empty()&&!pl.priv; m+=needPub?"Because it is public, type  yes public  to upload anyway, or  No  to cancel. (Safer: create a private repository and type  memory repo owner/name.)":"Shall I go ahead? Yes / No"; m+="\n";
        { std::lock_guard<std::mutex> lk(g_memMx); g_memPlan=pl; g_memNeedPublic=needPub; g_memPend=true; } g_memBusy=false; ChatPost(m); }).detach(); }
static bool MemCommand(const std::string& q,const std::string& low){
    auto is=[&](std::initializer_list<const char*> l){ for(const char* s:l) if(low==s) return true; return false; };
    auto after=[&](const char* pre,std::string& rest){ size_t n=std::strlen(pre); if(low.compare(0,n,pre)!=0) return false; rest=q.substr(n); size_t a=rest.find_first_not_of(" \t:"); rest=a==std::string::npos?std::string():rest.substr(a); while(!rest.empty()&&(rest.back()==' '||rest.back()=='?'||rest.back()=='.')) rest.pop_back(); return true; };
    if(is({"archive chat","archive conversation","archive this chat","archive this conversation","archive the chat","archive the conversation"})){ std::string m; MemArchiveNow(m); LoungeAppend("You: "+q+"\n"+m+"\n\n"); return true; }
    if(is({"memory on","memory off"})){ g_memOn=low=="memory on"; SaveManagerSettings(); LoungeAppend("You: "+q+"\nMemory recall is now "+(g_memOn?"On: when a topic matches an archived conversation I will say so here and use it.":"Off: I will not search the archive while answering. Archiving still works.")+"\n\n"); return true; }
    { std::string a; if(after("memory repo",a)||after("memory repository",a)){ LoungeAppend("You: "+q+"\n"); if(a.empty()){ LoungeAppend("Memory archive repository: "+MemRepoName()+(g_memRepo.empty()?" (the same repository as Evolve Brain)":"")+". Change it:  memory repo owner/name   (a private repository is safer).  memory repo default  resets it.\n\n"); return true; }
        if(pg::toLower(a)=="default"){ g_memRepo.clear(); SaveManagerSettings(); LoungeAppend("The memory archive will use "+g_ghRepo+" again.\n\n"); return true; }
        bool ok=a.size()>=3&&a.size()<=100&&std::count(a.begin(),a.end(),'/')==1; for(char c:a) if(!(std::isalnum((unsigned char)c)||c=='/'||c=='-'||c=='_'||c=='.')) ok=false; if(!ok||a.front()=='/'||a.back()=='/'){ LoungeAppend("I did not change it: use the form  owner/name  (letters, digits, - _ .).\n\n"); return true; }
        g_memRepo=a; SaveManagerSettings(); LoungeAppend("The memory archive will use "+a+". Your GitHub token must have Contents: read and write on it. Nothing is sent until you say  upload archive  and answer Yes.\n\n"); return true; } }
    if(is({"memory","memory status","episodic memory","archive status","memory help"})){ size_t n=0,pl=0,up=0,libN=0; for(const char* k:{"code","algorithms","calculations"}){ std::error_code e3; for(fs::directory_iterator it(MemDir()/"Library"/k,e3),end; !e3&&it!=end; it.increment(e3)) libN++; } std::set<std::string> u=MemReadList("uploaded.txt"),p=MemReadList("pulled.txt"); std::error_code ec; for(fs::directory_iterator it(MemDir(),ec),end; !ec&&it!=end; it.increment(ec)){ std::string nm=pathToUtf8(it->path().filename()); if(it->path().extension()!=".md") continue; n++; if(p.count(nm)) pl++; if(!u.count(nm)&&!p.count(nm)) up++; }
        LoungeAppend("You: "+q+"\nEPISODIC MEMORY\n  Recall while answering: "+(g_memOn?"On":"Off")+"\n  Archived conversations on this PC: "+std::to_string(n)+" ("+std::to_string(pl)+" pulled from GitHub, "+std::to_string(up)+" not on GitHub yet)\n  Folder: "+pathToUtf8(MemDir())+"\n  Library (code, algorithms, calculations): "+std::to_string(libN)+" saved item(s)\n  GitHub library: "+MemRepoName()+", folder Poneglyph-Memory with episodes, code, algorithms, calculations, mods and brain-library\n  The Brain has no built-in size limit: what Poneglyph and Sogeking learn can keep growing, and the GitHub library lets it grow beyond this PC and sync back when needed.\n  Commands:  archive chat  |  recall <topic>  |  upload library  |  pull library  |  sync library  |  memory repo owner/name  |  memory on / off\n  I archive the chat when you clear it, when it grows long, and when you close Poneglyph. Nothing goes to GitHub without your Yes.\n\n"); return true; }
    { std::string a; bool hard=after("recall ",a)||after("search memory ",a)||after("search archive ",a), soft=!hard&&(after("what did we say about ",a)||after("what did we find about ",a)||after("what did we discuss about ",a)||after("what did we decide about ",a)||after("what did we learn about ",a)||after("do you remember ",a)||after("remember when we ",a)); if(hard||soft){ if(a.empty()) return false;
        std::vector<MemHit> h=MemSearch(a,5); if(h.empty()&&soft) return false;   // a normal question that only starts like a memory request is answered normally
        LoungeAppend("You: "+q+"\nMemory: searching my archived conversations for \""+a+"\"...\n"); if(h.empty()){ LoungeAppend("I found no archived conversation about that. If you archived chats on another PC, type  pull archive  to bring them here.\n\n"); return true; }
        std::string m="I found "+std::to_string(h.size())+":\n"; for(auto& x:h){ std::string t=x.text; if(t.size()>420){ t.resize(420); t+=" ..."; } m+="\n  "+x.when+" - \""+x.title+"\" ("+(x.pulled?"pulled from GitHub":"this PC")+")\n    "+t+"\n"; } LoungeAppend(m+"\n"); return true; } }
    bool up=is({"upload archive","upload archives","upload memory","archive to github","push archive","push memory","upload library","push library","upload everything"}), dn=is({"pull archive","pull archives","pull memory","download archive","download archives","pull library","download library"}), sy=is({"sync archive","sync archives","sync memory","sync github archive","sync library","sync everything","sync github"});
    if(up||dn||sy){ LoungeAppend("You: "+q+"\n"); MemPlanSync(up||sy,dn||sy); return true; }
    return false; }
static bool g_askWebPending=false; static std::string g_askWebQ; static int g_askWebWho=0;
static void AttachFile(const fs::path& src,std::string& out){
    std::error_code ec; if(!fs::is_regular_file(src,ec)){ out+="I can attach files, not folders: "+pathToUtf8(src)+"\n"; return; }
    auto sz=fs::file_size(src,ec); if(ec||sz>200ull*1024*1024){ out+="Too large to attach here (limit 200 MB): "+pathToUtf8(src.filename())+"\n"; return; }
    fs::path dir=WorkDir()/"Attachments"; fs::create_directories(dir,ec); fs::path dst=dir/src.filename(); for(int k=1;fs::exists(dst,ec)&&k<1000;k++) dst=dir/(src.stem().wstring()+L" ("+std::to_wstring(k)+L")"+src.extension().wstring());
    fs::copy_file(src,dst,fs::copy_options::overwrite_existing,ec); if(ec){ out+="Could not copy "+pathToUtf8(src.filename())+" into the workspace.\n"; return; }
    bool arc=false,txt=false; std::string ty=SniffType(dst,arc,txt), nm=pathToUtf8(dst.filename()); out+="Attached: "+nm+"  ("+ty+", "+std::to_string((unsigned long long)(sz/1024))+" KB). Your original was not touched; the copy is in "+pathToUtf8(dir)+"\n"; WsLog("attached "+nm+" ("+ty+")");
    if(txt&&sz<=60000){ std::ifstream f(dst,std::ios::binary); std::string t((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); if(t.size()>6000) t.resize(6000); g_attachText+="File "+nm+":\n"+t+"\n"; if(g_attachText.size()>9000) g_attachText.erase(0,g_attachText.size()-9000);
        out+="  I read it. With Helper: Local AI (or Local AI + Web), ask about it and the local AI sees it. Type  clear attachments  to forget it.\n"; }
    else if(arc) out+="  It is an archive. Type  list "+nm+"  to see what is inside, or  extract "+nm+"  to unpack it into the workspace.\n";
    else out+="  I cannot read the inside of this kind of file as text, so it just sits in the workspace.\n";
    { std::vector<char> ib(6144); std::string pu=pathToUtf8(dst); int n1=pgbrain_inspect(pu.c_str(),ib.data(),(int)ib.size()); if(n1>0) out+="  Sogeking's read-only look (nothing was opened or run):\n"+std::string(ib.data(),(size_t)n1)+"\n"; int n2=pgbrain_classify(pu.c_str(),ib.data(),(int)ib.size()); if(n2>0) out+="  Poneglyph's view: "+std::string(ib.data(),(size_t)n2)+"\n"; } }
static void AttachMany(const std::vector<fs::path>& v){ std::string out; for(auto& p:v) AttachFile(p,out); if(!out.empty()) LoungeAppend(out+"\n"); }
static void AttachDialog(){
    std::vector<wchar_t> buf(16384,0); OPENFILENAMEW o{}; o.lStructSize=sizeof o; o.hwndOwner=g_hwnd; o.lpstrFile=buf.data(); o.nMaxFile=(DWORD)buf.size(); o.lpstrTitle=L"Attach files for Poneglyph and Sogeking"; o.Flags=OFN_ALLOWMULTISELECT|OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetOpenFileNameW(&o)) return; std::vector<fs::path> v; std::wstring first=buf.data(); const wchar_t* p=buf.data()+first.size()+1; if(*p==0) v.push_back(first); else while(*p){ v.push_back(fs::path(first)/p); p+=wcslen(p)+1; }
    AttachMany(v); }
static void HandleDrop(HDROP hd){ UINT n=DragQueryFileW(hd,0xFFFFFFFF,nullptr,0); std::vector<fs::path> v; for(UINT i=0;i<n;i++){ wchar_t p[MAX_PATH*2]={0}; if(DragQueryFileW(hd,i,p,MAX_PATH*2)) v.push_back(fs::path(p)); } AttachMany(v); }
static LRESULT CALLBACK DropProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){ if(m==WM_DROPFILES){ HandleDrop((HDROP)w); DragFinish((HDROP)w); return 0; } return DefSubclassProc(h,m,w,l); }
static fs::path FindAttachment(const std::string& name){ std::error_code ec; fs::path direct=fs::path(W(name)); if(direct.is_absolute()&&fs::is_regular_file(direct,ec)) return direct; fs::path dir=WorkDir()/"Attachments"; if(!fs::is_directory(dir,ec)) return fs::path(); std::wstring w=W(name); for(auto& ch:w) ch=(wchar_t)towlower(ch);
    for(fs::directory_iterator it(dir,ec),end; !ec&&it!=end; it.increment(ec)){ std::wstring f=it->path().filename().wstring(); for(auto& ch:f) ch=(wchar_t)towlower(ch); if(f==w) return it->path(); } return fs::path(); }
// archives: Windows' own tar.exe reads zip, 7z, rar, tar, gz, xz, cab. Anything else is reported honestly.
static void ArchiveRun(const fs::path& file,bool extract){
    if(g_running||g_mon.on){ LoungeAppend("A game is running, so I keep the CPU free. Try again after it closes.\n\n"); return; }
    wchar_t sysd[MAX_PATH]={0}; GetSystemDirectoryW(sysd,MAX_PATH); std::wstring tar=std::wstring(sysd)+L"\\tar.exe"; std::error_code ec; if(!fs::exists(tar,ec)){ LoungeAppend("Windows' tar.exe was not found on this PC, so I cannot open archives yet.\n\n"); return; }
    fs::path dest=WorkDir()/"Extracted"/file.stem(); std::wstring cmd=extract?L"\""+tar+L"\" -xf \""+file.wstring()+L"\" -C \""+dest.wstring()+L"\"":L"\""+tar+L"\" -tf \""+file.wstring()+L"\"";
    if(extract) fs::create_directories(dest,ec); WsLog(std::string(extract?"extracting ":"listing ")+pathToUtf8(file.filename())+" with Windows tar.exe"); WsLog("$ "+pathToUtf8(fs::path(cmd)));
    std::string nm=pathToUtf8(file.filename()), dd=pathToUtf8(dest); std::thread([cmd,nm,dd,extract](){ std::string out,err; DWORD code=0; bool ok=RunCapture(cmd,L"",120000,false,out,code,err); std::string r;
        if(!ok) r="I could not "+std::string(extract?"extract ":"list ")+nm+": "+err+".";
        else if(code!=0) r="Windows' extractor (tar) could not open "+nm+" (exit code "+std::to_string((unsigned long)code)+"). "+(out.size()>300?out.substr(0,300):out)+"\nIt reads zip, 7z, rar, tar, gz, xz and cab. Other formats (game containers, unknown .bin files) need a dedicated tool; a permission-gated tool installer is not in this build yet.";
        else if(extract){ r="Extracted "+nm+" into:\n  "+dd; WsLog("extracted to "+dd); }
        else { size_t lines=0; for(char c:out) if(c=='\n') lines++; std::string head; size_t p=0; for(int i=0;i<40&&p<out.size();i++){ size_t e=out.find('\n',p); if(e==std::string::npos) e=out.size(); head+="  "+out.substr(p,e-p)+"\n"; p=e+1; } r=nm+" holds "+std::to_string((unsigned long long)lines)+" entr"+(lines==1?"y":"ies")+(lines>40?" (first 40 shown)":"")+":\n"+head+"Type  extract "+nm+"  to unpack it."; WsLog("listed "+std::to_string((unsigned long long)lines)+" entries"); }
        ChatPost(r); }).detach(); }
// code written by the model: shown in the workspace, saved on request, run only after the owner confirms
struct CodeBlk { std::string lang,code; }; static std::vector<CodeBlk> g_code;
struct RunPlan { std::vector<std::wstring> cmds; std::string note; bool ok=false; };
static std::vector<std::wstring> g_runCmds; static std::string g_runLabel; static bool g_runPending=false;
static std::vector<CodeBlk> ExtractCode(const std::string& t){ std::vector<CodeBlk> v; size_t p=0; while((p=t.find("```",p))!=std::string::npos){ size_t e=t.find('\n',p+3); if(e==std::string::npos) break; std::string lang=pg::toLower(t.substr(p+3,e-p-3)); size_t a=lang.find_first_not_of(" \t\r"); lang=a==std::string::npos?std::string():lang.substr(a); while(!lang.empty()&&(lang.back()==' '||lang.back()=='\r')) lang.pop_back(); size_t c=t.find("```",e+1); if(c==std::string::npos) break; v.push_back(CodeBlk{lang,t.substr(e+1,c-e-1)}); p=c+3; } return v; }
static std::string CodeRisk(const std::string& code){ std::string l=pg::toLower(code); std::vector<std::string> f; auto any=[&](std::initializer_list<const char*> k){ for(const char* x:k) if(l.find(x)!=std::string::npos) return true; return false; };
    if(any({"rm -rf","remove-item","del /","rmdir","rd /s","shutil.rmtree","os.remove","os.unlink","deletefile","fs.unlink","fs.rm"})) f.push_back("deletes files");
    if(any({"invoke-webrequest","curl ","wget ","urllib","requests.","socket","winhttp","fetch(","http://","https://","webclient","net.http"})) f.push_back("uses the network");
    if(any({"subprocess","start-process","createprocess","shellexecute","system(","os.system","child_process","exec(","popen"})) f.push_back("starts other programs");
    if(any({"regsetvalue","reg add","reg delete","set-itemproperty","winreg"})) f.push_back("changes the registry");
    if(any({"writeprocessmemory","virtualallocex","createremotethread","openprocess"})) f.push_back("edits another program's memory");
    if(any({"eval(","-encodedcommand","frombase64string","base64.b64decode","exec(compile"})) f.push_back("runs code it builds at run time");
    if(any({"format c:","diskpart","bcdedit","cipher /w"})) f.push_back("touches disks or boot settings");
    if(f.empty()) return "no risky actions found by my basic check (not a guarantee; read it first).";
    std::string o="this code "; for(size_t i=0;i<f.size();i++) o+=(i?", ":"")+f[i]; return o+". Read it before running."; }
static void NoteCode(const std::string& t){ LibCapture(g_pendingQ,t); g_code=ExtractCode(t); if(g_code.empty()) return; if(g_wsCode&&GetWindowTextLengthW(g_wsCode)==0) WsCodeSet(g_code[0].code); for(size_t k=0;k<g_code.size();k++) WsLog("wrote code block "+std::to_string(k+1)+" ("+(g_code[k].lang.empty()?std::string("unlabeled"):g_code[k].lang)+", "+std::to_string(g_code[k].code.size())+" bytes):\n"+g_code[k].code.substr(0,6000)+"\nsafety check: "+CodeRisk(g_code[k].code)); }
static std::string NormLang(const std::string& l){ static const char* al[][2]={{"py","python"},{"python3","python"},{"js","javascript"},{"node","javascript"},{"ts","typescript"},{"ps1","powershell"},{"pwsh","powershell"},{"bat","batch"},{"cmd","batch"},{"sh","bash"},{"shell","bash"},{"rs","rust"},{"c++","cpp"},{"cc","cpp"},{"cs","csharp"},{"c#","csharp"},{"kt","kotlin"},{"golang","go"},{"dotnet","csharp"},{"nasm","asm"},{"assembly","asm"},{"x86","asm"},{"x64","asm"},{"gd","gdscript"},{"yml","yaml"},{"make","makefile"},{"htm","html"},{"jsx","javascript"},{"mjs","javascript"},{"cjs","javascript"},{"tsx","typescript"},{"cxx","cpp"},{"hpp","cpp"},{"h","cpp"},{"zsh","bash"},{"kts","kotlin"},{"godot","gdscript"},{"masm","asm"},{"cfg","ini"},{"conf","ini"},{"svg","xml"},{"frag","glsl"},{"vert","glsl"},{"fx","hlsl"},{"hlsli","hlsl"},{"mk","makefile"},{"mysql","sql"},{"sqlite","sql"},{"postgresql","sql"}}; for(auto& a:al) if(l==a[0]) return a[1]; return l; }
static const wchar_t* LangExt(const std::string& l){ static const struct{ const char* n; const wchar_t* e; } t[]={{"python",L".py"},{"javascript",L".js"},{"typescript",L".ts"},{"powershell",L".ps1"},{"batch",L".bat"},{"bash",L".sh"},{"go",L".go"},{"java",L".java"},{"kotlin",L".kt"},{"rust",L".rs"},{"zig",L".zig"},{"cpp",L".cpp"},{"c",L".c"},{"csharp",L".cs"},{"sql",L".sql"},{"css",L".css"},{"xaml",L".xaml"},{"qml",L".qml"},{"glsl",L".glsl"},{"hlsl",L".hlsl"},{"wgsl",L".wgsl"},{"dart",L".dart"},{"html",L".html"},{"json",L".json"},{"slint",L".slint"},{"lua",L".lua"},{"ini",L".ini"},{"xml",L".xml"},{"php",L".php"},{"gdscript",L".gd"},{"asm",L".asm"},{"yaml",L".yml"},{"toml",L".toml"},{"cmake",L".cmake"},{"makefile",L".mk"}}; for(auto& x:t) if(l==x.n) return x.e; return L".txt"; }
static std::string GuessLang(const std::string& code){ std::string l=pg::toLower(code.substr(0,6000)); auto has=[&](const char* k){ return l.find(k)!=std::string::npos; };
    auto starts=[&](const char* k){ size_t p=l.find_first_not_of(" \t\r\n"); size_t n=std::char_traits<char>::length(k); return p!=std::string::npos&&l.compare(p,n,k)==0; };
    if(starts("<!doctype html")||has("<html")) return "html"; if(starts("<?php")) return "php"; if(starts("<?xml")) return has("schemas.microsoft.com/winfx")?"xaml":"xml";
    if(starts("#!/bin/bash")||starts("#!/bin/sh")||starts("#!/usr/bin/env bash")) return "bash"; if(starts("@echo off")) return "batch"; if(has("cmake_minimum_required")) return "cmake";
    if(has("#version ")&&(has("void main")||has("gl_fragcolor"))) return "glsl"; if(has("@fragment")||has("@vertex")||has("@compute")||has("var<uniform>")) return "wgsl"; if(has("float4")&&(has("sv_target")||has("cbuffer")||has("register("))) return "hlsl";
    if(has("import qtquick")) return "qml"; if(has("extends ")&&has("func ")) return "gdscript";
    if(has("#include")) return (has("std::")||has("iostream")||has("class ")||has("namespace ")||has("template<")||has("template <")||has("dllmain")||has("virtualprotect"))?"cpp":"c";
    if(has("section .text")||has("global _start")||has("bits 64")||has("bits 32")) return "asm";
    if(has("using system")||has("console.writeline")) return "csharp"; if(has("public static void main")||has("system.out.println")||has("import java.")) return "java"; if(has("package main")||has("func main()")) return "go"; if(has("fn main()")||has("let mut ")||has("println!(")) return "rust"; if(has("fun main")||(has("println(")&&has("val "))) return "kotlin"; if(has("@import(\"std\")")) return "zig";
    if(has("write-host")||has("get-childitem")||(has("param(")&&has("$"))) return "powershell";
    if(has("local function")||(has("local ")&&has(" end")&&has("then"))) return "lua";
    if(has("select ")&&has(" from ")) return "sql"; if(has("create table")||has("insert into")) return "sql";
    if(has(": string")||has(": number")||has("interface ")) return "typescript"; if(has("console.log(")||has("require(")||has("=> ")||(has("const ")&&has(";"))) return "javascript";
    if(has("def ")||has("if __name__")||(has("import ")&&!has(";"))||(has("print(")&&!has(";"))) return "python";
    if(has("[package]")||has("[dependencies]")) return "toml"; if(starts("{")||starts("[")) { if(has("\":")) return "json"; }
    if(has("color:")||has("margin:")||has("padding:")||has("display:")) return "css"; if(has(".phony")) return "makefile"; if(starts("[")&&has("=")) return "ini"; return std::string(); }
static std::string NoRunNote(const std::string& lang){ static const char* data[]={"json","xml","yaml","ini","toml","css","html","xaml","cmake","makefile"}; for(const char* d:data) if(lang==d) return "This is markup, data or a build file, so there is nothing to run. It is saved.";
    if(lang=="glsl"||lang=="hlsl"||lang=="wgsl") return "Shader code is compiled by a game or engine, so it is saved here but not run."; if(lang=="asm") return "Assembly needs an assembler and linker (for example NASM), which Poneglyph does not run. It is saved.";
    if(lang=="qml") return "QML needs the Qt toolchain, so it is saved but not run."; if(lang=="gdscript") return "GDScript runs inside the Godot engine, so it is saved but not run."; if(lang=="kotlin") return "Kotlin needs kotlinc, which Poneglyph does not run. It is saved."; if(lang=="csharp") return "C# needs a .NET project to build, so it is saved but not run.";
    if(lang.empty()) return "I could not tell the language, so it was saved as text. Pick one in the Language menu to run it."; return "This language ("+lang+") is saved but not run here."; }
static std::wstring FindExe(const wchar_t* n){ wchar_t b[MAX_PATH]; DWORD r=SearchPathW(nullptr,n,L".exe",MAX_PATH,b,nullptr); return (r&&r<MAX_PATH)?std::wstring(b):std::wstring(); }
static RunPlan PlanFor(const std::string& lang,const fs::path& file){
    RunPlan p; auto q=[](const std::wstring& s){ return L"\""+s+L"\""; }; std::wstring f=file.wstring(), stem=file.stem().wstring(), dir=file.parent_path().wstring(), exe;
    auto need=[&](const wchar_t* n,const char* human)->bool{ exe=FindExe(n); if(exe.empty()){ p.note=std::string(human)+" is not installed on this PC, so I can save this code but not run it. (A permission-gated tool installer is not in this build yet.)"; return false; } return true; };
    if(lang=="python"){ exe=FindExe(L"python"); if(exe.empty()) exe=FindExe(L"py"); if(exe.empty()){ p.note="Python is not installed on this PC, so I can save this code but not run it."; return p; } p.cmds.push_back(q(exe)+L" "+q(f)); }
    else if(lang=="javascript"){ if(!need(L"node","Node.js")) return p; p.cmds.push_back(q(exe)+L" "+q(f)); }
    else if(lang=="powershell"){ if(!need(L"powershell","PowerShell")) return p; p.cmds.push_back(q(exe)+L" -NoProfile -ExecutionPolicy Bypass -File "+q(f)); }
    else if(lang=="batch"){ p.cmds.push_back(L"cmd.exe /d /s /c \"\""+f+L"\"\""); }
    else if(lang=="bash"){ if(!need(L"bash","bash")) return p; p.cmds.push_back(q(exe)+L" "+q(f)); }
    else if(lang=="go"){ if(!need(L"go","Go")) return p; p.cmds.push_back(q(exe)+L" run "+q(f)); }
    else if(lang=="java"){ if(!need(L"java","Java (JDK 11 or newer)")) return p; p.cmds.push_back(q(exe)+L" "+q(f)); }
    else if(lang=="zig"){ if(!need(L"zig","Zig")) return p; p.cmds.push_back(q(exe)+L" run "+q(f)); }
    else if(lang=="rust"){ if(!need(L"rustc","Rust (rustc)")) return p; p.cmds.push_back(q(exe)+L" "+q(f)+L" -o "+q(dir+L"\\"+stem+L".exe")); p.cmds.push_back(q(dir+L"\\"+stem+L".exe")); }
    else if(lang=="cpp"||lang=="c"){ exe=FindExe(lang=="c"?L"gcc":L"g++"); if(exe.empty()) exe=FindExe(L"clang++"); if(exe.empty()){ p.note="No C/C++ compiler (g++ or clang++) is installed on this PC, so I can save this code but not build it."; return p; } p.cmds.push_back(q(exe)+L" "+q(f)+L" -o "+q(dir+L"\\"+stem+L".exe")); p.cmds.push_back(q(dir+L"\\"+stem+L".exe")); }
    else if(lang=="lua"){ if(!need(L"lua","Lua")) return p; p.cmds.push_back(q(exe)+L" "+q(f)); }
    else if(lang=="php"){ if(!need(L"php","PHP")) return p; p.cmds.push_back(q(exe)+L" "+q(f)); }
    else if(lang=="typescript"){ exe=FindExe(L"deno"); if(!exe.empty()) p.cmds.push_back(q(exe)+L" run --quiet "+q(f)); else { exe=FindExe(L"bun"); if(exe.empty()){ p.note="TypeScript needs Deno or Bun to run, and neither is installed on this PC, so I can save this code but not run it."; return p; } p.cmds.push_back(q(exe)+L" run "+q(f)); } }
    else if(lang=="sql"){ if(!need(L"sqlite3","sqlite3")) return p; p.cmds.push_back(q(exe)+L" "+q(dir+L"\\workspace.db")+L" \".read "+f+L"\""); }
    else { p.note=NoRunNote(lang); return p; }
    p.ok=true; return p; }
static std::string SaveCodeBlk(size_t i,fs::path& out){ std::string lang=NormLang(g_code[i].lang); if(lang.empty()) lang=GuessLang(g_code[i].code); std::error_code ec; fs::create_directories(WorkDir(),ec); SYSTEMTIME t; GetLocalTime(&t); wchar_t nb[64]; swprintf(nb,64,L"code_%02d%02d%02d_%zu",(int)t.wHour,(int)t.wMinute,(int)t.wSecond,i+1); out=WorkDir()/(std::wstring(nb)+LangExt(lang));
    std::ofstream f(out,std::ios::binary); if(!f) return "I could not write the file into the workspace."; f<<g_code[i].code; return std::string(); }
static void RunIt();
static void WsSyncCode(){ if(!g_wsView||!g_wsCode) return; std::string c=WsCodeGet(); if(c.find_first_not_of(" \t\r\n")==std::string::npos) return; std::string lang=kLangs[std::clamp(g_langIdx,0,kLangN-1)].tag; if(lang.empty()) lang=GuessLang(c); g_code.assign(1,CodeBlk{lang,c}); }
static void CodeCmd(const std::string& low,const std::string& arg,bool btn=false){
    WsSyncCode();
    if(g_code.empty()){ WsLog("no code yet: ask with  code: <task>  (Helper must be Local AI)"); LoungeAppend("I have no code from my last answer. Ask me to write something (with Helper: Local AI), then type  save code  or  run code.\n\n"); return; }
    size_t i=0; { int n=atoi(arg.c_str()); if(n>=1&&n<=(int)g_code.size()) i=(size_t)n-1; else if(n!=0||(!arg.empty()&&arg[0]!=' ')){ if(n>(int)g_code.size()){ LoungeAppend("There is no code block "+arg+" (I have "+std::to_string(g_code.size())+").\n\n"); return; } } }
    fs::path file; std::string e=SaveCodeBlk(i,file); if(!e.empty()){ LoungeAppend(e+"\n\n"); return; } std::string lang=NormLang(g_code[i].lang); if(lang.empty()) lang=GuessLang(g_code[i].code); WsLog("saved "+pathToUtf8(file.filename())+" ("+(lang.empty()?std::string("unlabeled"):lang)+")");
    if(low.compare(0,9,"save code")==0){ LoungeAppend("Saved the code to:\n  "+pathToUtf8(file)+"\nNothing was run.\n\n"); return; }
    RunPlan pl=PlanFor(lang,file); if(!pl.ok){ LoungeAppend("Saved to "+pathToUtf8(file)+".\n"+pl.note+"\n\n"); return; }
    if(g_running||g_mon.on){ LoungeAppend("A game is running, so I will not run code now.\n\n"); return; }
    g_runCmds=pl.cmds; g_runLabel=pathToUtf8(file.filename()); g_runPending=true; std::string c; for(auto& x:pl.cmds) c+="  "+pathToUtf8(fs::path(x))+"\n"; c+="Safety check: "+CodeRisk(g_code[i].code)+"\n";
    LoungeAppend("Ready to run "+g_runLabel+". It would execute:\n"+c+"Rules: inside "+pathToUtf8(WorkDir())+", hidden window, 30 second limit, with your normal Windows rights (code written by an AI can do anything you can do, so read it in the Workspace view first). Type  run it  to run it, or just keep chatting to cancel.\n\n");
    if(g_wsView){ std::string msg="Run "+g_runLabel+"?\n\nIt would execute:\n"+c+"\nSafety check: "+CodeRisk(g_code[i].code)+"\n\nIt runs inside "+pathToUtf8(WorkDir())+" with a hidden window and a 30 second limit, using your normal Windows rights. Read the code first."; if(Ask("Run this code?",msg)) RunIt(); else { g_runPending=false; WsLog("run cancelled"); } }
    if(btn){ std::wstring m=L"Run "+W(g_runLabel)+L" now?\n\n"+W(c)+L"\nIt runs in the Workspace folder with a 30 second limit and your normal Windows rights."; if(MessageBoxW(g_hwnd,m.c_str(),L"Run code",MB_YESNO|MB_ICONQUESTION)==IDYES) RunIt(); } }
static void RunIt(){
    if(!g_runPending){ LoungeAppend("Nothing is waiting to run. Type  run code  first.\n\n"); return; } g_runPending=false; if(g_running||g_mon.on){ LoungeAppend("A game is running, so I will not run code now.\n\n"); return; }
    std::vector<std::wstring> cmds=g_runCmds; std::string label=g_runLabel; std::wstring cwd=WorkDir().wstring(); SetStatus("Running code in the workspace...",true);
    std::thread([cmds,label,cwd](){ std::string all; bool good=true; for(auto& c:cmds){ WsLog("$ "+pathToUtf8(fs::path(c))); std::string out,err; DWORD code=0; bool ok=RunCapture(c,cwd,30000,true,out,code,err); if(!ok){ WsLog("stopped: "+err); all+="Stopped: "+err+".\n"; good=false; break; } WsLog("exit code "+std::to_string((unsigned long)code)); all+=out; if(code!=0){ all+="\n(exit code "+std::to_string((unsigned long)code)+")\n"; good=false; break; } }
        if(all.size()>1800) all.resize(1800); ChatPost("Ran "+label+(good?" successfully":" with a problem")+". Output:\n"+(all.empty()?std::string("(no output)"):all)); BrainLearn("did code run in the workspace?",std::string(good?"Yes, a workspace file ran successfully.":"No, a workspace file ran with a problem (exit code or error).")); }).detach(); }
// "improve <file> [lines A-B] : <goal>": the AI writes a PROPOSED change and it is saved for the owner to review. Nothing is ever applied automatically.
static bool g_improvePending=false; static std::string g_improveName;
static void ProposalDone(const std::string& reply){ if(!g_improvePending) return; g_improvePending=false; std::error_code ec; fs::path dir=WorkDir()/"Proposals"; fs::create_directories(dir,ec); SYSTEMTIME t; GetLocalTime(&t); wchar_t nb[96]; swprintf(nb,96,L"proposal_%02d%02d%02d_",(int)t.wHour,(int)t.wMinute,(int)t.wSecond);
    fs::path f=dir/(std::wstring(nb)+W(g_improveName)+L".txt"); std::ofstream o(f,std::ios::binary); if(!o){ LoungeAppend("I could not save the proposal into the workspace.\n\n"); return; }
    o<<"PROPOSED CHANGE for "<<g_improveName<<" - written by an AI model, NOT APPLIED, NOT TESTED. Review it before using any of it.\r\n\r\n"<<reply; WsLog("saved proposal "+pathToUtf8(f.filename())); LoungeAppend("Proposal saved (nothing was changed in your files):\n  "+pathToUtf8(f)+"\n"); }
static void ImproveCmd(const std::string& arg0){
    std::string arg=arg0; size_t c=std::string::npos; for(size_t i=2;i<arg.size();i++) if(arg[i]==':'){ c=i; break; }
    if(c==std::string::npos){ LoungeAppend("Say what to improve after a colon, for example\n  improve main.cpp lines 100-160 : make the error message clearer\nThe file must be attached first (Attach button) or given as a full path.\n\n"); return; }
    std::string fpart=arg.substr(0,c), goal=arg.substr(c+1); auto trim=[](std::string& x){ while(!x.empty()&&(x.back()==' '||x.back()=='\t')) x.pop_back(); size_t f=x.find_first_not_of(" \t"); x=f==std::string::npos?std::string():x.substr(f); }; trim(fpart); trim(goal);
    int la=0,lb=0; { std::string lo=pg::toLower(fpart); size_t lp=lo.rfind(" lines "); if(lp!=std::string::npos){ la=atoi(fpart.c_str()+lp+7); size_t d=fpart.find('-',lp+7); if(d!=std::string::npos) lb=atoi(fpart.c_str()+d+1); fpart=fpart.substr(0,lp); trim(fpart); } }
    if(fpart.empty()||goal.empty()){ LoungeAppend("I need both a file and a goal:  improve <file> [lines A-B] : <goal>\n\n"); return; }
    { std::string kk; if(g_netMode==3&&!KeyLoad(kk)){ LoungeAppend("No API key is saved yet. Type  setkey: <your key>  first (stored encrypted, never shown again).\n\n"); return; } }
    if(g_netMode==0){ LoungeAppend("Press the Helper button first: AI service (best results, needs your API key) or Local AI (weaker). I never send a file anywhere on my own.\n\n"); return; }
    fs::path fp=FindAttachment(fpart); if(fp.empty()){ LoungeAppend("I could not find "+fpart+". Attach it first with the Attach button, or give the full path.\n\n"); return; }
    std::ifstream f(fp,std::ios::binary); std::string all((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); if(all.empty()){ LoungeAppend("That file is empty or unreadable.\n\n"); return; }
    for(unsigned char ch:all.substr(0,2000)) if(ch==0){ LoungeAppend("That looks like a binary file, not source code. I only improve text files.\n\n"); return; }
    std::vector<std::string> lines; { size_t p=0; while(p<=all.size()){ size_t e=all.find('\n',p); if(e==std::string::npos) e=all.size(); std::string ln=all.substr(p,e-p); if(!ln.empty()&&ln.back()=='\r') ln.pop_back(); lines.push_back(ln); p=e+1; } }
    int n=(int)lines.size(); if(la<1) la=1; if(lb<la) lb=(la==1&&lb==0)?n:la; if(lb>n) lb=n; if(la>n){ LoungeAppend("That file only has "+std::to_string(n)+" lines.\n\n"); return; }
    std::string code; for(int i=la;i<=lb;i++){ code+=lines[(size_t)i-1]; code+='\n'; } size_t cap=g_netMode==3?30000:6000;
    if(code.size()>cap){ LoungeAppend("That is "+std::to_string(code.size()/1024)+" KB ("+std::to_string(n)+" lines in the file), too much to send in one go (limit "+std::to_string(cap/1024)+" KB). Pick a part, for example  improve "+pathToUtf8(fp.filename())+" lines "+std::to_string(la)+"-"+std::to_string(std::min(n,la+(int)(cap/45)))+" : "+goal+"\n\n"); return; }
    std::string nm=pathToUtf8(fp.filename());
    if(g_netMode==3){ std::wstring m=L"Send lines "+std::to_wstring(la)+L"-"+std::to_wstring(lb)+L" of "+W(nm)+L" ("+std::to_wstring(code.size()/1024+1)+L" KB) to the AI service (api.anthropic.com) with your API key?\n\nThe code is sent exactly as it is, so check it contains no secrets. Nothing will be changed in your files: you only get a proposal to review.";
        if(MessageBoxW(g_hwnd,m.c_str(),L"Send code to the AI service?",MB_YESNO|MB_ICONQUESTION)!=IDYES){ LoungeAppend("Cancelled. Nothing was sent.\n\n"); return; } }
    std::string prompt="You are reviewing code for the Poneglyph project. File: "+nm+" (lines "+std::to_string(la)+"-"+std::to_string(lb)+" of "+std::to_string(n)+"). Goal: "+goal+"\nReturn ONE fenced ```diff block with a minimal unified diff (with context lines) that achieves the goal, then at most five short sentences about the change and any risk. Do not rewrite unrelated code. If it cannot be done safely from this excerpt, say so instead of guessing.\n\n```\n"+code+"```";
    g_improvePending=true; g_improveName=nm; WsLog("improvement request for "+nm+" lines "+std::to_string(la)+"-"+std::to_string(lb)+": "+goal.substr(0,100));
    if(g_netMode==3){ g_netCode=true; NetAsk(prompt,g_loungeWho); } else { LoungeAppend("(The local model is small, so treat its proposal with extra care.)\n"); g_codeNext=true; LocalAsk(prompt,g_loungeWho,std::string("(no offline answer)"),false); } }
static void KeepDrafts(std::string arg); static void ShowDraft(std::string arg);
static std::string g_lastRealQ;
static bool LocalHelpCommand(const std::string& q,const std::string& low){
    if(q.size()>500||q.find('?')!=std::string::npos) return false; auto has=[&](const char* s){ return low.find(s)!=std::string::npos; };
    bool start=false; for(const char* s:{"get help","get some help","ask ","use ","please ask","please use","research ","check with","go ask","help me with","look into "}) if(low.compare(0,std::strlen(s),s)==0) start=true; if(!start) return false;
    bool ai=has("local ai")||has("localai")||has("local-ai"), web=has("web helper")||has("web search")||has("the web"); if(!(ai||web)) return false; if(!(has("question")||has("again")||has("about that")||has("about it")||(ai&&web))) return false;
    LoungeAppend("You: "+q+"\n"); if(g_lastRealQ.empty()){ LoungeAppend("Sogeking: I have no earlier question to look into yet. Ask it first, then tell me to check it with the Local AI and the web helper.\n\n"); return true; }
    if(g_netMode<1||g_netMode>2){ LoungeAppend(std::string("Sogeking: the Helper is ")+(g_netMode==0?"Off":"set to the AI service")+". Choose Helper: Local AI + Web (top row) and tell me again, and I will look into: \""+Brief(g_lastRealQ,100)+"\"\n\n"); return true; }
    if(g_askBusy||g_netBusy){ LoungeAppend("Sogeking: I am still answering your last question. Tell me again in a moment.\n\n"); return true; }
    LoungeAppend("Sogeking: looking into your earlier question with the Local AI"+std::string(g_netMode==2?" and the web helper":"")+" (nothing is assumed; web answers name their sources): \""+Brief(g_lastRealQ,100)+"\"\n"); g_pendingQ=g_lastRealQ; g_pendingWho=2; LocalAsk(g_lastRealQ,2,"",g_netMode==2); return true; }
static void LoungeSend(){
    if(!g_loungeEdit) return; if(g_askBusy||g_netBusy){ SetStatus("Still answering your last question..."); return; }
    std::wstring wfull; { int n=GetWindowTextLengthW(g_loungeEdit); if(n>0){ wfull.resize((size_t)n+1); GetWindowTextW(g_loungeEdit,&wfull[0],n+1); wfull.resize((size_t)n); } } for(auto& pp:g_pastes){ size_t at=wfull.find(pp.first); if(at!=std::wstring::npos) wfull.replace(at,pp.first.size(),pp.second); } g_pastes.clear(); std::string q=U(wfull); for(size_t cr=0;(cr=q.find("\r\n",cr))!=std::string::npos;) q.erase(cr,1);
    while(!q.empty()&&(q.back()==' '||q.back()=='\r'||q.back()=='\n')) q.pop_back(); size_t a=q.find_first_not_of(' '); if(a==std::string::npos) return; q=q.substr(a);
    SetWindowTextW(g_loungeEdit,L""); static const char* who[3]={"Poneglyph","Sogeking","Poneglyph and Sogeking"}; int w=std::clamp(g_loungeWho,0,2); std::string low=pg::toLower(q);
    if(low=="clear chat"||low=="clear the chat"||low=="clear screen"||low=="clear history"||low=="clear conversation"||low=="cls"){ std::string am; MemArchiveNow(am); g_loungeText.clear(); g_memArchLen=0; g_askWebPending=false; g_runPending=false; if(am.compare(0,15,"Memory: I archi")==0) LoungeAppend(am+"\n\n"); LoungeAppend("Chat cleared. Only this window was cleared: everything Poneglyph and Sogeking learned is still in their memory.\n\n"); return; }
    { std::string k; bool isTok=false; for(const char* pre:{"github token:","gh token:","githubtoken:","github token ","gh token "}) if(low.compare(0,strlen(pre),pre)==0){ k=q.substr(strlen(pre)); isTok=true; break; }
      if(!isTok){ size_t tp=std::string::npos; for(const char* pf:{"github_pat_","ghp_","gho_","ghu_","ghs_","ghr_"}){ size_t x=q.find(pf); if(x!=std::string::npos&&(tp==std::string::npos||x<tp)) tp=x; }
        if(tp!=std::string::npos){ size_t e=tp; while(e<q.size()&&((q[e]>='0'&&q[e]<='9')||(q[e]>='a'&&q[e]<='z')||(q[e]>='A'&&q[e]<='Z')||q[e]=='_'||q[e]=='-')) e++; k=q.substr(tp,e-tp); isTok=true; } }
      if(isTok){ GhSaveTokenCmd(k); return; } }   // a pasted token is always caught here, so it is never echoed or sent to any model
    if(low=="clear github token"||low=="remove github token"||low=="forget github token"||low=="delete github token"){ g_ghEnc.clear(); SaveManagerSettings(); LoungeAppend("You: "+q+"\nThe GitHub token was deleted.\n\n"); return; }
    LocalFeedback(low);
    if(ProjCommand(q,low)) return;
    if(RecCommand(q,low)) return;
    if(TradeCommand(q,low)) return;
    if(LocalHelpCommand(q,low)) return;
    if(IdeasMoreCmd(q,low)) return;
    if(q.size()>=15&&low!="wrong"&&low!="good"){ bool cmd=false; for(const char* c:{"scan ","upload","pull ","sync ","clear","stop ","keep ","show ","memory","archive","recall","yes","no ","autosync","auto sync","github","setkey","helper","use idea","save","load","run ","open ","teach:"}) if(low.compare(0,std::strlen(c),c)==0) cmd=true; for(const char* c:{"stupid","idiot","useless","fucking","shit"}) if(low.find(c)!=std::string::npos) cmd=true; if(!cmd) g_lastRealQ=q; }
    if(MemCommand(q,low)) return;
    // API key commands: the key is never written into the chat
    if(low=="searxng"||low=="searx"||low.rfind("searxng ",0)==0||low.rfind("searx ",0)==0){ LoungeAppend("You: "+q+"\n"); size_t sp=q.find(' '); std::string a=sp==std::string::npos?std::string():q.substr(sp+1); size_t b=a.find_first_not_of(" \t"); a=b==std::string::npos?std::string():a.substr(b); std::string la=pg::toLower(a);
        if(a.empty()||la=="status"||la=="show"){ LoungeAppend("Web search backend: SearXNG at "+g_searxUrl+".\nOnly your question (private details removed) is sent to that instance, and only when the Helper is  Local AI + Web  or you ask me to search. Change it:  searxng <address>   (https://... for a public instance; http://127.0.0.1:8080 for your own).  searxng default  resets it.  searxng test  tries it now.\n\n"); return; }
        if(la=="default"||la=="reset"){ g_searxUrl="https://searx.be"; SaveManagerSettings(); LoungeAppend("SearXNG address reset to "+g_searxUrl+".\n\n"); return; }
        if(la=="test"){ if(g_webBusy){ LoungeAppend("A web search is already running.\n\n"); return; } WebAsk("poneglyph game mod manager",0); return; }
        std::string u=a,why; if(!SearxUrlOk(u,why)){ LoungeAppend("I did not change it: "+why+".\n\n"); return; } g_searxUrl=u; SaveManagerSettings(); LoungeAppend("Web searches now use the SearXNG instance "+u+". Say  searxng test  to try it.\n\n"); BrainLearn("which web search backend does Poneglyph use?","Poneglyph searches the web with SearXNG; the instance address is set with the searxng command."); return; }
    for(const char* pre:{"setkey:","set key:","setkey ","set key "}) if(low.compare(0,strlen(pre),pre)==0){ std::string k=q.substr(strlen(pre)); size_t f=k.find_first_not_of(" \t"); k=f==std::string::npos?std::string():k.substr(f); while(!k.empty()&&(k.back()==' '||k.back()=='\r'||k.back()=='\n')) k.pop_back();
        bool okc=k.size()>=20&&k.size()<=300; for(char c:k) if(!((c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='-'||c=='_')) okc=false;
        LoungeAppend("You: setkey: (hidden)\n"); if(!okc){ LoungeAppend("That does not look like an API key (letters, digits, - and _ only, 20 to 300 characters). Nothing was saved.\n\n"); return; }
        if(KeyStore(k)){ SaveManagerSettings(); LoungeAppend("API key saved, encrypted for this Windows account. I will never show it again. Choose Helper: AI service to use it. Type  clear key  to delete it.\n\n"); } else LoungeAppend("Windows could not encrypt the key, so nothing was saved.\n\n");
        std::fill(k.begin(),k.end(),'\0'); return; }
    if(low=="clear key"||low=="remove key"||low=="forget key"||low=="delete key"){ g_keyEnc.clear(); if(g_netMode==3) g_netMode=0; SaveManagerSettings(); RefreshLoungeButtons(); LoungeAppend("You: "+q+"\nThe API key was deleted.\n\n"); return; }
    LoungeAppend(std::string("You (to ")+who[w]+"): "+q+"\n");
    if(g_memPend){ bool yes=(low=="yes"||low=="y"||low=="ok"||low=="sure"||low=="yes please"||low=="go ahead"), pub=(low=="yes public"||low=="yes, public"), no=(low=="no"||low=="n"||low=="cancel"||low=="no thanks");
        if(yes||pub||no){ LoungeAppend("You: "+q+"\n"); if(no){ g_memPend=false; LoungeAppend("OK. Nothing was uploaded or pulled.\n\n"); return; }
            if(g_memNeedPublic&&!pub){ LoungeAppend("That repository is public, so I need  yes public  to upload (or  No  to cancel).\n\n"); return; }
            MemPlan pl; { std::lock_guard<std::mutex> lk(g_memMx); pl=g_memPlan; } g_memPend=false; g_memBusy=true; LoungeAppend("Memory: starting the GitHub sync now. Every step is shown here.\n\n"); std::thread(MemRunPlan,pl).detach(); return; }
        g_memPend=false; LoungeAppend("(The GitHub memory sync was cancelled because you typed something else. Say  sync archive  to start it again.)\n\n"); }
    if(g_askWebPending){ bool yes=(low=="yes"||low=="y"||low=="allow"||low=="ok"||low=="sure"||low=="yes please"), no=(low=="no"||low=="n"||low=="cancel"||low=="no thanks");
        if(yes||no){ g_askWebPending=false; if(no){ LoungeAppend("OK, staying offline. Nothing was sent anywhere.\n\n"); return; }
            std::string wq=g_askWebQ; int ww=g_askWebWho; WsLog("owner allowed a one-time internet search",ww);
            if(!FindFileIn(LocalAiDir(),L"llama-server.exe",2).empty()&&!FindModelFile().empty()) LocalAsk(wq,ww,std::string("(no offline answer)"),true); else WebAsk(wq,ww); return; }
        g_askWebPending=false; }
    if(low=="status"||low=="evolve status"||low=="github status"||low=="upload status"||low=="build status"||low.find("still uploading")!=std::string::npos||low.find("is it uploading")!=std::string::npos||low.find("upload done")!=std::string::npos||low.find("is it done")!=std::string::npos||low.find("what is it doing")!=std::string::npos||low.find("what are you doing")!=std::string::npos){ GhStatusReport(); return; }
    if(low=="clear attachments"||low=="forget attachments"){ g_attachText.clear(); LoungeAppend("Attached text forgotten. The copies stay in the workspace folder.\n\n"); return; }
    if(low=="attach"||low=="attach file"||low=="attach files"){ AttachDialog(); return; }
    if(low.compare(0,5,"list ")==0){ fs::path f=FindAttachment(q.substr(5)); if(!f.empty()){ ArchiveRun(f,false); return; } }
    if(low.compare(0,8,"extract ")==0){ fs::path f=FindAttachment(q.substr(8)); if(!f.empty()){ ArchiveRun(f,true); return; } }
    if(low=="evolve upload on"||low=="evolve upload off"){ g_ghUpload=(low=="evolve upload on"); SaveManagerSettings(); LoungeAppend(std::string("Evolve Brain GitHub upload is now ")+(g_ghUpload?"On":"Off")+".\n\n"); return; }
    if(low.compare(0,12,"evolve repo ")==0){ std::string rp=q.substr(12); while(!rp.empty()&&rp.back()==' ') rp.pop_back(); size_t f=rp.find_first_not_of(' '); rp=f==std::string::npos?std::string():rp.substr(f); size_t sl=rp.find('/'); bool okr=sl!=std::string::npos&&sl>0&&sl+1<rp.size()&&rp.find('/',sl+1)==std::string::npos&&rp.size()<120; for(char c:rp) if(!((c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='-'||c=='_'||c=='.'||c=='/')) okr=false;
        if(!okr){ LoungeAppend("Write the repository as owner/name, for example  evolve repo VenomXGaming123X/Poneglyph\n\n"); return; } g_ghRepo=rp; SaveManagerSettings(); LoungeAppend("Evolve Brain will upload to https://github.com/"+g_ghRepo+"\n\n"); return; }
    if(low=="check update"||low=="check updates"||low=="download update"){ GhCheckUpdate(); return; }
    if(low=="update folder"||low=="open update folder"){ std::error_code ec; fs::create_directories(appDataDir()/"Updates",ec); ShellExecuteW(nullptr,L"open",(appDataDir()/"Updates").wstring().c_str(),nullptr,nullptr,SW_SHOWNORMAL); LoungeAppend("Opened:\n  "+pathToUtf8(appDataDir()/"Updates")+"\n\n"); return; }
    { std::string task; bool isCode=false; if(low.compare(0,5,"code:")==0){ task=q.substr(5); isCode=true; }
      else if(low.compare(0,6,"write ")==0){ for(const char* kw:{"code","script","program","function","shader","plugin","hook","class","macro"}) if(low.find(kw)!=std::string::npos){ task=q; isCode=true; break; } }
      if(isCode){ size_t f=task.find_first_not_of(' '); task=f==std::string::npos?std::string():task.substr(f); if(task.empty()){ LoungeAppend("Write what the code should do after the colon, for example  code: a python script that lists the files in a folder\n\n"); return; }
        if(g_netMode==0){ LoungeAppend("Writing code needs a helper model. Press the Helper button and choose Local AI (free, on this PC), then ask again. The built-in Brain answers questions; it does not write programs.\n\n"); return; }
        WsLog("code request: "+task.substr(0,100)); if(g_netMode==3){ NetAsk(CodePrompt(task),w); return; } g_codeNext=true; LocalAsk(CodePrompt(task),w,std::string("(no offline answer)"),false); return; } }
    if(low.compare(0,8,"improve ")==0){ ImproveCmd(q.substr(8)); return; }
    if(low=="evolve brain"||low=="evolve"){ LoungeEvolve(); return; }
    if(low.compare(0,13,"evolve folder")==0){ EvolveFolderCmd(q.substr(13)); return; }
    if(low=="help"||low=="help me"||low=="commands"){ LoungeAppend("You: "+q+"\nOpen the Help button (CHAT row) and pick a topic, or type  help commands ,  help teaching ,  help training ,  help code ,  help files  or  help evolve .\n\n"); return; }
    if(low.rfind("help ",0)==0){ static const char* hk[6]={"command","teach","train","code","file","evolve"}; for(int k=0;k<6;k++) if(low.find(hk[k])!=std::string::npos){ ShowHelpTopic(k); LoungeAppend("You: "+q+"\nShowing the Help card for that topic.\n\n"); return; } }
    if(low=="train brain now"||low=="train now"||low=="train brain"){ LoungeAppend("You: "+q+"\nStarting one Train Brain Now pass.\n\n"); LoungeTrain(); return; }
    if(low=="train brain indefinitely"||low=="train indefinitely"||low=="train forever"||low=="start training loop"){ LoungeAppend("You: "+q+"\n"); StartTrainLoop(); return; }
    if(low=="stop training"||low=="stop training loop"||low=="stop indefinite training"||low=="stop brain training"){ LoungeAppend("You: "+q+"\n"); StopTrainLoop(); return; }
    if(low=="auto web on"||low=="auto web off"||low=="auto-web on"||low=="auto-web off"){ g_autoNet=low.find(" on")!=std::string::npos; g_autoNetAsked=true; SaveManagerSettings(); LoungeAppend("You: "+q+"\nAutomatic study "+std::string(g_autoNet?"may now use the internet by itself (only my question, private details removed, to your SearXNG instance; pages are safety-checked and read as plain text). It applies when Helper is Local AI.":"will not use the internet by itself.")+"\n\n"); return; }
    if(low=="auto study on"||low=="auto study off"||low=="auto-study on"||low=="auto-study off"){ g_autoStudy=low.find(" on")!=std::string::npos; SaveManagerSettings(); LoungeAppend("You: "+q+"\nAutomatic study while no game is running is "+std::string(g_autoStudy?"ON: I study in the background (low priority), pause when a game starts and carry on when it closes.":"OFF.")+"\n\n"); return; }
    { int hm=-1; if(low=="helper offline"||low=="helper off") hm=0; else if(low=="helper local ai") hm=1; else if(low=="helper local ai + web"||low=="helper local ai and web"||low=="helper local ai plus web") hm=2; if(hm>=0){ LoungeAppend("You: "+q+"\n"); OnDropdownPick(O_LOUNGE_NET,hm); return; } }
    if(low=="learning on"||low=="learning off"){ LoungeAppend("You: "+q+"\n"); OnDropdownPick(O_LOUNGE_LEARN,low=="learning on"?1:0); return; }
    if(low=="let local ai teach brain"||low=="let local ai teach the brain"){ if(g_netMode<1||g_netMode>2){ LoungeAppend("You: "+q+"\nLocal AI is not the helper right now. Type  helper local ai  or  helper local ai + web  first, then ask again.\n\n"); return; } LoungeAppend("You: "+q+"\nStarting a pass where Local AI studies my unanswered questions and the program code and teaches me what it can back with evidence.\n\n"); LoungeTrain(); return; }
    if(SogModCmd(q,low)) return;
    if(low.compare(0,9,"load code")==0){ LoungeAppend("You: "+q+"\n"); int n=atoi(low.c_str()+9); size_t k=n>=1?(size_t)n-1:0; if(g_code.empty()||k>=g_code.size()){ LoungeAppend("I have no such code block to load yet. Ask for code first (code: <task>).\n\n"); return; } WsCodeSet(g_code[k].code); SetLoungeView(true); LoungeAppend("Loaded code block "+std::to_string(k+1)+" into the Workspace editor. Edit it there, then press Save Code or Run Code.\n\n"); return; }
    if(low=="analyze code"||low=="analyse code"||low=="check code"||low.rfind("analyze file",0)==0||low.rfind("analyse file",0)==0){ LoungeAppend("You: "+q+"\n"); std::string c,lang,src;
        if(low.find("file")!=std::string::npos){ std::string a=q.substr(low.find("file")+4); size_t b=a.find_first_not_of(" \t:\""); a=b==std::string::npos?std::string():a.substr(b); while(!a.empty()&&(a.back()==' '||a.back()=='"')) a.pop_back(); std::error_code ec; fs::path fp(W(a));
            if(a.empty()||!fs::is_regular_file(fp,ec)){ LoungeAppend("Give a file I can read:  analyze file C:\\path\\to\\file.cpp\n\n"); return; } if(fs::file_size(fp,ec)>2000000){ LoungeAppend("That file is over 2 MB; analyze a smaller one (or part of it).\n\n"); return; }
            std::ifstream f(fp,std::ios::binary); std::stringstream ss; ss<<f.rdbuf(); c=ss.str(); std::string ex=pg::toLower(pathToUtf8(fp.extension())); if(!ex.empty()) ex.erase(0,1); lang=NormLang(ex); src=pathToUtf8(fp.filename()); }
        else { c=WsCodeGet(); lang=kLangs[std::clamp(g_langIdx,0,kLangN-1)].tag; src="the Workspace editor"; }
        if(c.find_first_not_of(" \t\r\n")==std::string::npos){ LoungeAppend(src.empty()?std::string("There is no code to analyze."):"There is no code in "+src+" to analyze. Click View: Workspace and paste code, or use  analyze file <path>.\n\n"); return; }
        if(lang.empty()) lang=GuessLang(c); std::string arep=CodeAnalyze(c,lang); LoungeAppend("Analysis of "+src+":\n"+arep+"\n"); { size_t pa=arep.find("PROBLEMS THAT WOULD STOP A BUILD OR RUN\n"),pb=arep.find("RISKS AND ADVICE"); bool none=pa!=std::string::npos&&pb!=std::string::npos&&arep.substr(pa,pb-pa).find("none found")!=std::string::npos; BrainLearn("what did the offline code analysis find in a "+lang+" file?",std::string(none?"No build-stopping problems":"Problems were found")+" in "+std::to_string(c.size())+" characters of "+lang+" code."); } WsLog("offline code analysis of "+src); return; }
    if(low=="explain code"||low=="review code"||low=="fix code"||low=="comment code"){ LoungeAppend("You: "+q+"\n"); std::string c=WsCodeGet(); if(c.find_first_not_of(" \t\r\n")==std::string::npos){ LoungeAppend("The Workspace editor is empty. Click View: Workspace and paste or write code there (or type  load code ), then ask again.\n\n"); return; }
        if(g_netMode<1){ LoungeAppend("Choose a Helper first (Helper: Local AI), then ask again. The Brain alone cannot read code like this.\n\n"); return; }
        if(g_netMode==3&&!Ask("Send this code to the AI service?","The code in the Workspace editor will be sent over the internet to the AI service you chose. Send it?")){ LoungeAppend("Cancelled. Nothing was sent.\n\n"); return; }
        std::string lang=kLangs[std::clamp(g_langIdx,0,kLangN-1)].tag; if(lang.empty()) lang=GuessLang(c); bool wr=(low=="fix code"||low=="comment code");
        const char* meth="Method: 1) say what each function is for; 2) check that every name is declared before it is used and every bracket closes; 3) follow the data from input to output and look for wrong assumptions (empty values, sizes, order, off-by-one); 4) list concrete problems with line numbers, most serious first; 5) give the smallest fix for each and do not rewrite what works; never invent functions, files or addresses. ";
        std::string task=low=="explain code"?"Explain what this code does. Method: 1) the purpose of the whole thing; 2) its main parts; 3) the flow step by step. Keep it brief.":low=="review code"?std::string("Review this code for bugs and risks. ")+meth+"List the fixes, most important first.":low=="fix code"?std::string("Find and fix the bugs in this code. ")+meth+"Give the complete corrected code in one fenced block, then list what you changed.":"Add short, helpful comments to this code and return the complete code in one fenced block.";
        std::string prompt=task+"\n```"+lang+"\n"+c.substr(0,12000)+"\n```"; if(g_netMode==1||g_netMode==2){ std::string nt=BrainNotes("code review method "+lang+" "+low,nullptr); if(!nt.empty()) prompt+="\nNotes the Brain has learned (use where they fit):\n"+nt; } if(g_wsView) SetLoungeView(false); LoungeAppend("Asking the AI helper about the code in the editor (type  load code  afterwards to put a returned code block back into the editor)...\n"); WsLog("sent the editor code to the AI helper: "+low);
        if(g_netMode==3){ g_netCode=true; NetAsk(prompt,g_loungeWho); } else { g_codeNext=wr; LocalAsk(prompt,g_loungeWho,"(no AI answer)",false); } return; }
    if(low=="clear code"||low=="clear editor"){ LoungeAppend("You: "+q+"\n"); WsCodeSet(std::string()); LoungeAppend("The Workspace editor is empty.\n\n"); return; }
    if(low=="show workspace"||low=="workspace"||low=="open workspace"||low=="view workspace"){ SetLoungeView(true); LoungeAppend("You: "+q+"\nShowing the Workspace. Click View: Chat (or type  view chat ) to come back.\n\n"); return; }
    if(low=="view chat"||low=="close workspace"||low=="show chat"||low=="open chat"||low=="back to chat"){ SetLoungeView(false); LoungeAppend("You: "+q+"\nBack in the chat view.\n\n"); return; }
    if(low=="run it"){ RunIt(); return; }
    if(low.compare(0,9,"save code")==0||low.compare(0,8,"run code")==0){ g_runPending=false; CodeCmd(low,low.compare(0,9,"save code")==0?q.substr(9):q.substr(8)); return; }
    if(g_runPending) g_runPending=false;
    if(low.compare(0,8,"improve ")!=0) g_improvePending=false;
    if(low=="localai clean"||low=="clean local ai"||low=="clean localai"){ LoungeAppend("You: "+q+"\n"); auto junk=OldModelFiles(); if(junk.empty()){ LoungeAppend("Nothing old to remove: no Phi-3 files and no half-finished downloads.\n\n"); return; } std::string l; for(size_t k=0;k<junk.size()&&k<8;k++) l+="  "+pathToUtf8(junk[k].filename())+"\n"; if(Ask("Delete old Local AI files?",l+"\nDelete these files?")) LoungeAppend(PurgeOldModels()+"\n\n"); else LoungeAppend("Nothing was deleted.\n\n"); return; }
    if(low=="localai install"||low=="install localai"||low=="install local ai"||low=="download local ai"){ LocalInstall(); return; }
    if(low=="localai folder"||low=="open localai folder"||low=="localai"){ std::error_code ec; fs::create_directories(LocalAiDir()/"Models",ec); ShellExecuteW(nullptr,L"open",LocalAiDir().wstring().c_str(),nullptr,nullptr,SW_SHOWNORMAL); LoungeAppend(LocalSetupText()); return; }
    if(low=="keep that"||low=="save that"||low=="keep this"||low=="remember that answer"){ if(g_onlineA.empty()){ LoungeAppend("There is no online answer to keep right now.\n\n"); return; } std::string a2=g_onlineA; if(a2.size()>1200) a2.resize(1200); std::string tq=g_onlineQ; g_onlineA.clear(); LoungeAsk("teach: "+tq+" => "+a2,w,false); return; }
    if(low.compare(0,5,"open ")==0&&!g_webHits.empty()||low.compare(0,5,"open ")==0&&low.compare(0,10,"open http")==0){ WebOpen(q.substr(5),false); return; }
    if(low.compare(0,6,"allow ")==0&&(!g_webHits.empty()||low.compare(0,10,"allow http")==0)){ WebOpen(q.substr(6),true); return; }
    if(low=="pc specs"||low=="my pc"||low=="my specs"||low=="my pc specs"||low=="scan my pc"||low=="what are my specs"||low=="what are my pc specs"||low=="my hardware"||low=="my computer specs"){ ShowPcSpecs(); LoungeAppend("Here is what Windows reports about this PC (read only, kept here, sent nowhere):\n"+g_pcSpecs+"\n\n"); return; }
    if(low.compare(0,11,"show draft ")==0){ ShowDraft(q.substr(11)); return; }
    if(low.compare(0,11,"keep draft ")==0){ KeepDrafts(q.substr(11)); return; }
    if(low=="keep drafts"||low=="keep all drafts"||low=="keep draft"){ KeepDrafts(""); return; }
    { size_t pl=0; bool raw=false; if(low.compare(0,7,"online:")==0) pl=7; else if(low.compare(0,4,"web:")==0){ pl=4; raw=true; } else if(low.compare(0,7,"search:")==0){ pl=7; raw=true; }
      if(pl){ std::string oq=q.substr(pl); size_t f=oq.find_first_not_of(' '); oq=f==std::string::npos?std::string():oq.substr(f); if(oq.empty()){ LoungeAppend("Write your question after the colon, for example  online: how to fix stuttering in FFXIII\n\n"); return; }
        if(g_netMode==0){ LoungeAppend("The helper is Off. Press the Helper button and choose Local AI + Web (or AI service) first.\n\n"); return; }
        if(g_netMode==1){ LoungeAppend("Helper: Local AI is selected, which stays on this PC. For the internet choose Helper: Local AI + Web.\n\n"); return; }
        if(g_netMode==2){ if(raw) WebAsk(oq,w); else LocalAsk(oq,w,std::string("(no offline answer)"),true); return; }
        NetAsk(oq,w); return; } }
    LoungeAsk(q,w,false);
}
// Train Brain Now, second half: the local AI reads questions I could not answer (with web pages if Helper is Local AI + Web) and writes DRAFT answers.
// A draft is only written when it rests on evidence (my notes or web pages). Nothing becomes knowledge until the owner types  keep draft N.
struct Draft { std::string q,a; };
static std::vector<Draft> g_drafts; static std::mutex g_draftMx;
static std::vector<std::string> g_autoTeach;   // evidence-backed answers waiting to be saved by the main thread
static std::string SelfStudy(const std::string& brainDir,int mode,HWND hw){
    if(mode!=1&&mode!=2) return "Self-study skipped: set Helper to Local AI or Local AI + Web and I will also study questions I could not answer and tour my own program code.";
    struct Item { std::string q; bool tour; }; std::vector<Item> items;
    { std::ifstream f(fs::path(W(brainDir))/L"unanswered.txt"); std::string l; std::vector<std::string> qs; while(std::getline(f,l)){ while(!l.empty()&&(l.back()=='\r'||l.back()==' ')) l.pop_back(); if(l.size()>3) qs.push_back(l); } std::reverse(qs.begin(),qs.end()); static size_t unCursor=0; if(!qs.empty()){ size_t take=std::min<size_t>(20,qs.size()); for(size_t k=0;k<take;k++) items.push_back({qs[(unCursor+k)%qs.size()],false}); unCursor=(unCursor+take)%qs.size(); } }   // newest first, 20 per cycle, and the cursor moves on so every waiting question gets its turn
    { std::ifstream f(fs::path(W(brainDir))/L"studied.tsv"); std::string l; std::vector<std::string> files; std::set<std::string> seenF; while(std::getline(f,l)){ size_t t1=l.find('\t'); if(t1==std::string::npos) continue; size_t t2=l.find('\t',t1+1); if(t2==std::string::npos) continue; std::string src=l.substr(t1+1,t2-t1-1); if(src.compare(0,4,"src:")!=0) continue; size_t e=src.rfind(':'); if(e==std::string::npos||e<4) continue; std::string rel=src.substr(4,e-4); if(seenF.insert(rel).second) files.push_back(rel); }
      if(!files.empty()){ for(int k=0;k<2;k++) items.push_back({"What does "+files[(size_t)(g_srcCursor+k)%files.size()]+" do in Poneglyph?",true}); g_srcCursor=(int)(((size_t)g_srcCursor+2)%files.size()); } }
    if(items.empty()) return "Self-study: nothing was waiting (no unanswered questions, and my program code has not been read yet), so there was nothing to look up.";
    std::string err; if(!LocalStart(err)) return "Self-study skipped: "+err;
    int port=g_srvPort; HANDLE proc=g_srvProc; std::vector<Draft> made; int tried=0, kept=0; std::string note; ULONGLONG t0=GetTickCount64(); std::vector<std::string> keptQ;
    for(auto& it:items){ if(g_running||g_mon.on){ note="Stopped early because a game started. "; break; } if(GetTickCount64()-t0>45ull*60ull*1000ull){ note="Stopped after 45 minutes; the rest waits for the next training. "; break; } tried++;
        PostMessageW(hw,WM_APP_DL,0,(LPARAM)new std::string("Brain self-study "+std::to_string(tried)+" of "+std::to_string(items.size())+": "+it.q.substr(0,60)));
        std::string srcs,wn,ctx,text,e2; bool g=false; if(mode==2&&!it.tour){ g_wideWeb=true; wn=WebGather(it.q,srcs); g_wideWeb=false; if(!wn.empty()) ctx="---WEB---\n"+wn+"\n---ENDWEB---\n"; }
        if(!LocalGenerate(it.q,0,ctx,brainDir,port,proc,text,g,e2)){ note="Stopped: "+e2+". "; break; }
        if(wn.empty()&&!g) continue;     // no evidence behind it: a guess is never kept
        std::string a=text; for(char& c:a) if(c=='\n'||c=='\r') c=' '; for(size_t p=0;(p=a.find("=>",p))!=std::string::npos;) a.replace(p,2,"->"); if(it.tour&&a.size()<60) continue;
        std::string how; if(!wn.empty()){ std::string hosts; size_t p=0; while((p=srcs.find(". ",p))!=std::string::npos){ size_t e=srcs.find(" - ",p); if(e==std::string::npos) break; std::string hn=srcs.substr(p+2,e-p-2); if(hn.find(' ')==std::string::npos&&hn.find('\n')==std::string::npos){ if(!hosts.empty()) hosts+=", "; hosts+=hn; } p=e; } how=" [auto-learned from the web: "+hosts+"]"; }
        else how=it.tour?" [auto-learned from my own program code]":" [auto-learned from my own notes]";
        if(g&&kept<8){ std::lock_guard<std::mutex> lk(g_draftMx); g_autoTeach.push_back("teach: "+it.q+" => "+a+how); kept++; keptQ.push_back(it.q); }
        else made.push_back({it.q,a+how}); }
    { std::lock_guard<std::mutex> lk(g_draftMx); g_drafts=made; }
    if(!keptQ.empty()){ fs::path up=fs::path(W(brainDir))/L"unanswered.txt"; std::vector<std::string> keep; { std::ifstream f(up); std::string l; while(std::getline(f,l)){ std::string t=l; while(!t.empty()&&(t.back()=='\r'||t.back()==' ')) t.pop_back(); bool gone=false; for(auto& k:keptQ) if(k==t) gone=true; if(!gone) keep.push_back(l); } } std::ofstream o(up,std::ios::binary|std::ios::trunc); for(auto& l:keep) o<<l<<"\n"; }   // answered with evidence: off the list. Unanswered ones stay and are tried again in a later cycle.
    std::string r="Self-study: I tried "+std::to_string(tried)+" question(s) with the Local AI and my notes"+std::string(mode==2?" and the web":"")+". "+note;
    r+=kept?"\nSaved to my memory ("+std::to_string(kept)+"; undo one with  forget that: <question>):\n":"\nNothing was sure enough to save by itself.\n"; for(auto& q:keptQ) r+="  - "+Brief(q,70)+"\n";
    if(!made.empty()){ r+="Not sure enough to keep ("+std::to_string(made.size())+"):\n"; int n=1; for(auto& d:made) r+="  "+std::to_string(n++)+". "+Brief(d.q,70)+"\n"; r+="Say  show draft 1  to read one, or  keep draft 1  to keep it.\n"; }
    return r; }
static int g_taughtOk=0;
static std::string ApplyAutoTeach(){
    std::vector<std::string> v; { std::lock_guard<std::mutex> lk(g_draftMx); v.swap(g_autoTeach); } if(v.empty()) return std::string(); std::string brain=pathToUtf8(appDataDir()/"Brain"); int ok=0;
    for(auto& cmd:v){ std::vector<char> out(8192); int ns=0; pgbrain_chat(cmd.c_str(),0,"",brain.c_str(),1,out.data(),(int)out.size(),&ns); if(strstr(out.data(),"earned")) ok++; }
    g_taughtOk=ok; return "Saved to my memory: "+std::to_string(ok)+" of "+std::to_string(v.size())+" answer(s) that rest on evidence."; }
static void ShowDraft(std::string arg){ int n=std::atoi(arg.c_str()); std::vector<Draft> d; { std::lock_guard<std::mutex> lk(g_draftMx); d=g_drafts; }
    if(n<1||n>(int)d.size()){ LoungeAppend("There is no draft "+Brief(arg,12)+". "+(d.empty()?std::string("No drafts are waiting."):"Drafts waiting: 1 to "+std::to_string(d.size())+".")+"\n\n"); return; }
    LoungeAppend("Draft "+std::to_string(n)+": "+d[(size_t)n-1].q+"\n"+d[(size_t)n-1].a+"\n(Say  keep draft "+std::to_string(n)+"  to keep it.)\n\n"); }
static void KeepDrafts(std::string arg){
    std::vector<Draft> d; { std::lock_guard<std::mutex> lk(g_draftMx); d=g_drafts; }
    if(d.empty()){ LoungeAppend("I have no drafts waiting. Press Train Brain Now (Helper: Local AI or Local AI + Web) and I will write some from evidence.\n\n"); return; }
    size_t f=arg.find_first_not_of(' '); arg=f==std::string::npos?std::string():arg.substr(f); std::vector<size_t> pick; if(arg.empty()||arg=="s"||arg=="all"){ for(size_t i=0;i<d.size();i++) pick.push_back(i); } else { int n=atoi(arg.c_str()); if(n<1||n>(int)d.size()){ LoungeAppend("There is no draft "+arg+". Drafts waiting: 1 to "+std::to_string(d.size())+".\n\n"); return; } pick.push_back((size_t)n-1); }
    std::string brain=pathToUtf8(appDataDir()/"Brain"); std::vector<bool> gone(d.size(),false);
    for(size_t i:pick){ std::string cmd="teach: "+d[i].q+" => "+d[i].a; std::vector<char> out(8192); int ns=0; pgbrain_chat(cmd.c_str(),0,"",brain.c_str(),1,out.data(),(int)out.size(),&ns); LoungeAppend(std::string(out.data())+"\n"); gone[i]=true; }
    { std::lock_guard<std::mutex> lk(g_draftMx); std::vector<Draft> rest; for(size_t i=0;i<d.size();i++) if(!gone[i]) rest.push_back(d[i]); g_drafts=rest; } LoungeAppend("\n"); }
// the program's own source: a Source folder next to Poneglyph.exe, an earlier download, or (only with Helper: Local AI + Web) a fresh copy from the GitHub repository
static std::string AcquireSource(int mode,HWND hw,std::string& note){
    std::error_code ec; auto hasSrc=[&](const fs::path& d){ if(!fs::is_directory(d,ec)) return false; int n=0; for(fs::recursive_directory_iterator it(d,fs::directory_options::skip_permission_denied,ec),end; !ec&&it!=end&&n<600; it.increment(ec)){ n++; std::wstring e=it->path().extension().wstring(); if(e==L".cpp"||e==L".hpp") return true; } return false; };
    fs::path a=exeDir()/"Source", b=exeDir().parent_path()/"Source"; if(hasSrc(a)){ note="Program code: read from the Source folder next to Poneglyph.exe."; return pathToUtf8(a); } if(hasSrc(b)){ note="Program code: read from the Source folder beside Poneglyph's folder."; return pathToUtf8(b); }
    fs::path dl=appDataDir()/"Brain"/"Source", stamp=dl/"_downloaded.txt"; bool fresh=false; if(fs::exists(stamp,ec)){ auto t=fs::last_write_time(stamp,ec); if(!ec) fresh=(fs::file_time_type::clock::now()-t)<std::chrono::hours(24); }
    if(hasSrc(dl)&&(fresh||mode!=2)){ note=std::string("Program code: using the copy I downloaded from GitHub earlier")+(fresh?".":" (choose Helper: Local AI + Web to refresh it).")+""; return pathToUtf8(dl); }
    if(mode!=2){ note="Program code: not read yet. Put the Source folder next to Poneglyph.exe, or choose Helper: Local AI + Web and press Train again: then I read the program from GitHub ("+g_ghRepo+") myself."; return std::string(); }
    std::string err, br=GhDefaultBranch(g_ghRepo,std::string(),err); if(br.empty()) br="main"; PostMessageW(hw,WM_APP_DL,0,(LPARAM)new std::string("Reading Poneglyph's own program from GitHub..."));
    fs::create_directories(appDataDir()/"Brain",ec); fs::path zip=appDataDir()/"Brain"/"Source.zip";
    if(!DownloadFile(L"https://codeload.github.com/"+W(g_ghRepo)+L"/zip/refs/heads/"+W(br),zip,"program source",hw,err)){ note="Program code: could not download it ("+err+")."; return hasSrc(dl)?pathToUtf8(dl):std::string(); }
    fs::remove_all(dl,ec); fs::create_directories(dl,ec); wchar_t sysd[MAX_PATH]={0}; GetSystemDirectoryW(sysd,MAX_PATH); std::wstring tar=std::wstring(sysd)+L"\\tar.exe"; std::string out,e2; DWORD code=0;
    bool okx=RunCapture(L"\""+tar+L"\" -xf \""+zip.wstring()+L"\" -C \""+dl.wstring()+L"\"",L"",180000,false,out,code,e2)&&code==0; fs::remove(zip,ec);
    if(!okx||!hasSrc(dl)){ note="Program code: downloaded, but could not unpack it."; return std::string(); } { std::ofstream sf(stamp); sf<<"downloaded from "<<g_ghRepo; } note="Program code: downloaded fresh from github.com/"+g_ghRepo+" (branch "+br+") and read line by line."; return pathToUtf8(dl); }
static void LoungeTrain(){
    if(g_brainBusy){ Msg("Training is already running","Please wait until it finishes."); return; }
    if(g_running||g_mon.on){ Msg("A game is running","Brain training never runs while a game is open. Close the game first."); return; }
    g_brainBusy=true; g_busyBtn=B_LOUNGE_TRAIN; if(HWND tb=GetDlgItem(g_hwnd,B_LOUNGE_TRAIN)){ SetWindowTextW(tb,L"Training..."); SetTimer(g_hwnd,90,40,nullptr); } SetStatus("Brain is studying and training...",true); LoungeAppend("Study and training started in the background at low priority. You can keep using Poneglyph.\n\n");
    std::error_code ec; fs::create_directories(appDataDir()/"Brain"/"Notes",ec);
    std::string brainDir=pathToUtf8(appDataDir()/"Brain"), docs=pathToUtf8(exeDir())+"|"+pathToUtf8(exeDir()/"Documentation")+"|"+pathToUtf8(exeDir()/"Docs")+"|"+pathToUtf8(appDataDir()/"Brain"/"Notes"), corpus=pathToUtf8(appDataDir()/"Brain"/"corpus"); HWND hw=g_hwnd; int mode=g_netMode; bool autoWeb=false; if(g_cycleAuto&&mode==1&&g_autoNet){ mode=2; autoWeb=true; }
    std::thread([brainDir,docs,corpus,hw,mode,autoWeb](){ SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
        std::string srcNote, srcDir=AcquireSource(mode,hw,srcNote); std::string docs2=docs+(srcDir.empty()?std::string():"|src:"+srcDir);
        std::vector<char> rep(4096); pgbrain_study(brainDir.c_str(),docs2.c_str(),rep.data(),(int)rep.size()); std::string m=std::string(rep.data()); if(!srcNote.empty()) m+="\n"+srcNote; double loss=0; int code=pgbrain_train(brainDir.c_str(),corpus.c_str(),300,0,0,0,1,&loss); char b[64]; std::snprintf(b,sizeof b,"%.3f",loss);
        m+="\nPractice network: ";
        m+=code==1?std::string("it improved and a new checkpoint was saved (validation loss ")+b+").":code==0?"no improvement this time, so the previous best was kept (rolled back).":code==-2?"skipped, not enough text yet.":code==-1?"not allowed right now.":"stopped because of an error.";
        
        m+="\n"+SelfStudy(brainDir,mode,hw); if(autoWeb) m+="\nThis automatic cycle used the internet by itself, as you allowed (say  auto web off  to stop that)."; else if(mode==1) m+="\nWeb study is off for automatic cycles: say  auto web on  to let me look things up on the internet by myself while I study (I ask once).";
        PostMessageW(hw,WM_APP_BRAIN,0,(LPARAM)new std::string(m)); }).detach();
}
static LRESULT CALLBACK LoungeEditProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_GETDLGCODE){ LRESULT r=DefSubclassProc(h,m,w,l); MSG* ms=(MSG*)l; if(ms&&(ms->message==WM_KEYDOWN||ms->message==WM_CHAR||ms->message==WM_KEYUP)&&ms->wParam==VK_RETURN) r|=DLGC_WANTMESSAGE; return r; }   // without this the dialog manager eats Enter before the box sees it
    if(m==WM_KEYDOWN&&w==VK_RETURN){ if(GetKeyState(VK_SHIFT)&0x8000) SendMessageW(h,EM_REPLACESEL,TRUE,(LPARAM)L"\r\n"); else PostMessageW(g_hwnd,WM_COMMAND,MAKEWPARAM(B_LOUNGE_SEND,BN_CLICKED),0); return 0; }   // Enter sends; Shift+Enter starts a new line
    if((m==WM_CHAR||m==WM_KEYUP)&&w==VK_RETURN) return 0;
    if(m==WM_DROPFILES){ HandleDrop((HDROP)w); DragFinish((HDROP)w); return 0; }
    if(m==WM_PASTE&&!IsClipboardFormatAvailable(CF_HDROP)&&IsClipboardFormatAvailable(CF_UNICODETEXT)){ if(OpenClipboard(h)){ HANDLE hd=GetClipboardData(CF_UNICODETEXT); std::wstring t; if(hd){ const wchar_t* pw=(const wchar_t*)GlobalLock(hd); if(pw){ t=pw; GlobalUnlock(hd); } } CloseClipboard();
        if(!t.empty()){ bool multi=t.find(L'\n')!=std::wstring::npos||t.size()>400; if(multi){ size_t lines=1; for(wchar_t ch:t) if(ch==L'\n') lines++; std::wstring stub=L"[pasted text #"+std::to_wstring(g_pastes.size()+1)+L": "+std::to_wstring(lines)+L" lines, "+std::to_wstring(t.size())+L" characters]"; g_pastes.push_back({stub,t}); SendMessageW(h,EM_REPLACESEL,TRUE,(LPARAM)stub.c_str()); } else SendMessageW(h,EM_REPLACESEL,TRUE,(LPARAM)t.c_str()); return 0; } } }   // long or multi-line pastes are kept whole and shown as a short tag; the full text is sent when you press Send
    if(m==WM_PASTE&&IsClipboardFormatAvailable(CF_HDROP)){ if(OpenClipboard(h)){ HANDLE hd=GetClipboardData(CF_HDROP); if(hd) HandleDrop((HDROP)hd); CloseClipboard(); return 0; } }   // pasted files are attached; pasted text goes into the box as usual
    return DefSubclassProc(h,m,w,l);
}
static void SaveGraphicsTweaks(){
    auto pp=curPaths(); IniFile c; c.load(pp.config); c.setInt("Graphics","Anisotropy",kAniso[g_anisoIdx]); c.set("Graphics","MipBias",kMipKey[g_mipIdx]); c.set("Graphics","VSync",kVsyncKey[g_vsyncIdx]); c.setInt("Graphics","FrameLimit",kCap[g_capIdx]);
    if(!c.save(pp.config)){ Msg("Could not save","The settings file could not be written."); return; }
    WriteDxvkConf(); }
static int SogTabOf(int id){ switch(id){ case B_SOG_SCAN: case B_SOG_PICK: case B_SOG_FOLDER: case B_SOG_FOLDERSTOP: return 0; case B_SOG_MODNEW: case B_SOG_BUILD: case B_SOG_PACK: case B_SOG_SCANMOD: case B_SOG_TEST: case B_SOG_UNTEST: case B_SOG_OPENMODS: return 1; case B_SOG_IDEAS: case B_SOG_WEBRES: case B_SOG_STUDY: return 2; case B_SOG_ANALYZE: case B_SOG_WS: case B_SOG_ATTACH: case B_SOG_MEM: case B_SOG_SYNC: return 3; } return -1; }
// presses a Sogeking-panel button the same way as typing the command in the Lounge, so the whole activity is visible in the conversation
static void SogViaLounge(const std::string& cmd,bool toLounge=true){ if(!g_loungeEdit) return; if(toLounge&&g_page!=PG_LOUNGE) ShowPage(PG_LOUNGE); std::wstring keep; { int n=GetWindowTextLengthW(g_loungeEdit); if(n>0){ keep.resize((size_t)n+1); GetWindowTextW(g_loungeEdit,&keep[0],n+1); keep.resize((size_t)n); } } SetWindowTextW(g_loungeEdit,W(cmd).c_str()); LoungeSend(); if(!keep.empty()) SetWindowTextW(g_loungeEdit,keep.c_str()); }
static std::string SogekingHome(){
    switch(g_sogTab){
    case 1: return "SOGEKING - MODS\n\nSogeking creates and fixes mods for any PC game, not only the Final Fantasy XIII games. Everything you press here is also written in the Developers Lounge, and Poneglyph feeds it into the Brain.\n\n  Create Mod: asks what it should do, then writes a safe .asi project (source, .ini, README) into Desktop\\Sogeking Mod Creation.\n  Compile Mod: asks first, then builds it with your Visual Studio C++ compiler.\n  Package Mod (.zip): bundles the .asi, .ini and README with a SHA-256 checksum.\n  Scan Mod: reads a mod folder for bugs (code problems, wrong 32/64-bit build, broken .ini, errors in logs) and suggests fixes. Read-only. Each problem is added to the Brain's study list, so Train Brain Now researches it with Local AI and the Web Helper.\n  Test Mod / Remove Test Mod: installs the mod next to the game with a backup, starts the game, watches it and learns the result; removing puts everything back.\n  Open Mod Folder: opens Desktop\\Sogeking Mod Creation.\n";
    case 2: return "SOGEKING - RESEARCH\n\nSogeking researches with the Brain, Local AI and the Web Helper (each asks you first when it needs the internet). Results appear in the Developers Lounge and are kept in the Brain.\n\n  Mod Ideas: lists the ideas found by the last game-folder scan, or asks you to scan first.\n  Research this Game (web): asks what mods, fixes and known bugs already exist for the game and what could be improved.\n  Train Brain Now: Poneglyph studies documents, open questions and the problems found by Scan Mod, with Local AI and the Web Helper correcting, fixing and researching them.\n";
    case 3: return "SOGEKING - TOOLS\n\n  Analyze Code File: choose a source file; Sogeking checks it offline (balanced brackets, declaration order, risky calls) and the Brain adds its notes.\n  Open Workspace: the Lounge code editor and activity log, for writing, saving and running code (Run always asks first).\n  Attach File: sends a file to Poneglyph and Sogeking for a read-only look.\n  Memory Status: shows what is archived and what is in the library.\n  Sync Library: uploads or pulls archived conversations, code, mods and Brain knowledge with GitHub, after you say Yes.\n";
    default: break; }
    return "SOGEKING - YOUR HELPER\n\nSogeking looks things over and tells you what it sees. Scans only read: they never change a file, a setting or the game. It works on ANY PC game (32-bit or 64-bit); the three game tabs at the top only choose which game Poneglyph's own engine is installed for. It sleeps until you press a button and uses no CPU while you play.\n\n  Run Sogeking scan: reads the chosen game's setup. If no game is chosen, it asks you to pick a game folder instead.\n  Scan Game .exe: choose any game's .exe; I show its architecture, graphics API, imported DLLs, the best proxy DLL, the 4 GB flag (32-bit only) and candidate patterns.\n  Scan Game Folder: looks at every file in a game folder (read-only), finds the engine, anti-cheat and ideas, and asks you before anything is made.\n\nTabs: Mods (create, compile, scan, test), Research, Tools. Whatever you press here is also shown in the Developers Lounge conversation.\n"; }
static std::string SogekingReport(){
    std::string r="SOGEKING REPORT (read-only: nothing was changed)\n\n"; std::vector<std::string> tips;
    if(!haveExe()){ return r+"No game is chosen yet. Go to Home, press Find My Game, then run the scan again.\n"; }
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
    g_mlog.log(LogLevel::Info,"Sogeking scan run (read-only): %d suggestion(s)",(int)tips.size()); return r; }
// ---------------------------------------------------------------- Sogeking: universal game .exe scanner, mod generator, compiler and packager (nothing runs or changes without your say-so)
static std::string g_sogExe, g_sogArch, g_sogProxy, g_sogScan, g_modDir, g_modName; static std::atomic<bool> g_sogBusy(false);
static void SogPost(const std::string& text){ if(g_hwnd) PostMessageW(g_hwnd,WM_APP_SOG,0,(LPARAM)new std::string(text)); }
// ---- Scan Mod: read-only bug and fix scan of a mod folder. Findings go to the Sogeking page and the Lounge, into the Brain, and into the study list so Train Brain Now researches each problem with Local AI and the Web Helper.
static std::string TailOf(const fs::path& f,int lines);
static std::string ModLang(const std::string& ext){ if(ext==".cpp"||ext==".cc"||ext==".c"||ext==".h"||ext==".hpp"||ext==".inc") return "cpp"; if(ext==".py") return "python"; if(ext==".lua") return "lua"; if(ext==".cs") return "csharp"; if(ext==".js") return "javascript"; return std::string(); }
static void SogScanModWorker(fs::path dir,std::string gameArch,std::string brainDir){
    std::string modName=pathToUtf8(dir.filename()); std::string o="MOD SCAN (read-only: nothing was changed)\n  Folder: "+pathToUtf8(dir)+"\n"; std::vector<std::pair<std::string,std::string>> bugs; std::vector<std::string> notes;
    std::error_code ec; std::vector<fs::path> list; for(fs::recursive_directory_iterator it(dir,fs::directory_options::skip_permission_denied,ec),end; !ec&&it!=end&&list.size()<300; it.increment(ec)){ if(it.depth()>4){ it.disable_recursion_pending(); continue; } std::error_code e2; if(it->is_regular_file(e2)) list.push_back(it->path()); }
    int src=0,bins=0,inis=0,logs=0; bool hasBin=false,hasIni=false,hasSrc=false,hasReadme=false; std::set<std::string> asiNames,iniNames;
    for(auto& p:list){ std::string ext=pg::toLower(pathToUtf8(p.extension())), nm=pathToUtf8(p.filename()); std::error_code e2; auto sz=fs::file_size(p,e2); if(e2) continue; std::string lang=ModLang(ext);
        if(!lang.empty()){ hasSrc=true; src++; if(sz>600000){ notes.push_back(nm+" is too large to check ("+std::to_string(sz/1024)+" KB)"); continue; } std::string rep=CodeAnalyze(MemReadAll(pathToUtf8(p)),lang); for(const char* hd:{"PROBLEMS THAT WOULD STOP A BUILD OR RUN\n","RISKS AND ADVICE\n"}){ size_t a=rep.find(hd); if(a==std::string::npos) continue; std::istringstream is(rep.substr(a+std::strlen(hd))); std::string l; while(std::getline(is,l)){ if(l.compare(0,4,"  - ")==0){ if(hd[0]=='P') bugs.push_back({nm,l.substr(4)}); else notes.push_back(nm+": "+l.substr(4)); } else if(l.empty()) break; else if(l.find("none found")!=std::string::npos) continue; } } continue; }
        if(ext==".ini"){ hasIni=true; inis++; iniNames.insert(pg::toLower(p.stem().string())); std::istringstream is(MemReadAll(pathToUtf8(p))); std::string l,sec; std::set<std::string> seen; int ln=0; while(std::getline(is,l)){ ln++; while(!l.empty()&&(l.back()=='\r'||l.back()==' ')) l.pop_back(); size_t f=l.find_first_not_of(" \t"); if(f==std::string::npos) continue; l=l.substr(f); if(l[0]==';'||l[0]=='#') continue; if(l[0]=='['){ if(l.back()!=']') bugs.push_back({nm,"line "+std::to_string(ln)+": section header is missing its closing bracket"}); sec=l; seen.clear(); continue; } size_t eq=l.find('='); if(eq==std::string::npos){ bugs.push_back({nm,"line "+std::to_string(ln)+": not a setting (no '=' sign)"}); continue; } std::string k=pg::toLower(l.substr(0,eq)); while(!k.empty()&&k.back()==' ') k.pop_back(); if(k.empty()) bugs.push_back({nm,"line "+std::to_string(ln)+": setting has no name"}); else if(!seen.insert(k).second) bugs.push_back({nm,"line "+std::to_string(ln)+": setting '"+k+"' appears twice in "+sec+" (the later one may be ignored)"}); } continue; }
        if(ext==".asi"||ext==".dll"||ext==".exe"){ hasBin=true; bins++; if(ext==".asi") asiNames.insert(pg::toLower(p.stem().string())); std::vector<char> out(16384); std::string pu=pathToUtf8(p); int n=pgbrain_scan_exe(pu.c_str(),out.data(),(int)out.size()); std::string t=n>0?std::string(out.data(),(size_t)n):std::string(); auto key=[&](const char* k){ std::string kk=std::string(k)+"="; size_t a=t.find(kk); if(a==std::string::npos) return std::string(); size_t e=t.find('\n',a); return t.substr(a+kk.size(),e-a-kk.size()); };
            if(key("ok")!="1") bugs.push_back({nm,"is not a valid Windows program or DLL ("+key("error")+"); rebuild it with Compile Mod"}); else { std::string ar=key("arch"); if(!gameArch.empty()&&!ar.empty()&&ar!=gameArch) bugs.push_back({nm,"is a "+ar+" build but the scanned game is "+gameArch+"; a mod must match the game or it will not load"}); } continue; }
        if(ext==".log"||nm.size()>8&&nm.compare(nm.size()-8,8,".ini.log")==0){ logs++; std::string t=TailOf(p,120); int k=0; std::istringstream is(t); std::string l; while(std::getline(is,l)&&k<5){ std::string lw=pg::toLower(l); if(lw.find("error")!=std::string::npos||lw.find("fail")!=std::string::npos||lw.find("exception")!=std::string::npos||lw.find("access violation")!=std::string::npos||lw.find("crash")!=std::string::npos){ if(l.size()>200) l.resize(200); bugs.push_back({nm,"log shows: "+l}); k++; } } continue; }
        if(pg::toLower(nm).find("readme")!=std::string::npos) hasReadme=true; }
    if(list.empty()) bugs.push_back({modName,"the folder is empty or unreadable"});
    if(hasSrc&&!hasBin) notes.push_back("source is present but there is no compiled .asi yet: press Compile Mod");
    if(hasBin&&!hasIni) notes.push_back("there is no .ini next to the program, so its settings cannot be changed");
    for(auto& a:asiNames) if(hasIni&&!iniNames.count(a)) bugs.push_back({a+".asi","has no matching "+a+".ini; the mod reads <name>.ini next to itself, so a different name means default settings only"});
    if(!hasReadme&&!list.empty()) notes.push_back("no README: add one so players know what the mod does");
    o+="  Looked at "+std::to_string(list.size())+" file(s): "+std::to_string(src)+" source, "+std::to_string(bins)+" program(s), "+std::to_string(inis)+" .ini, "+std::to_string(logs)+" log(s).\n\nBUGS FOUND\n"; if(bugs.empty()) o+="  none found by these offline checks\n"; else for(auto& b:bugs) o+="  - "+b.first+": "+b.second+"\n";
    o+="\nNOTES\n"; if(notes.empty()) o+="  none\n"; else for(auto& n:notes) o+="  - "+n+"\n";
    o+="\nSUGGESTED FIXES\n"; if(bugs.empty()) o+="  Nothing to fix. The next real proof is  test mod  (it runs the game and watches it).\n"; else { for(auto& b:bugs){ std::string l=pg::toLower(b.second), fx; if(l.find("build but the scanned game")!=std::string::npos) fx="rebuild with Compile Mod after scanning the game's .exe, so the architecture matches"; else if(l.find("not a valid windows")!=std::string::npos) fx="delete the broken file and press Compile Mod again"; else if(l.find("no matching")!=std::string::npos) fx="rename the .ini so it has the same name as the .asi"; else if(l.find("twice")!=std::string::npos) fx="keep only one of the repeated settings"; else if(l.find("section header")!=std::string::npos||l.find("not a setting")!=std::string::npos||l.find("no name")!=std::string::npos) fx="correct that line in the .ini (settings look like  name=value, sections like  [name])"; else if(l.find("log shows")!=std::string::npos) fx="open the log, find the first error line and fix its cause; type  review code  for the AI helper"; else fx="fix this in the source, then Compile Mod; type  review code  and the AI helper proposes the change"; o+="  - "+b.first+": "+fx+"\n"; } }
    o+="\nThese are read-only offline checks: they read text and file headers, they do not run the mod. They cannot prove it works in the game.\n";
    { std::string lang=src?"cpp":"mod"; int fed=0; std::error_code ce; fs::create_directories(fs::path(W(brainDir)),ce); std::set<std::string> have=MemLines(MemReadAll(pathToUtf8(fs::path(W(brainDir))/"unanswered.txt"))); std::ofstream uq(fs::path(W(brainDir))/"unanswered.txt",std::ios::app|std::ios::binary); for(auto& b:bugs){ if(fed>=8) break; std::string t=b.first+": "+b.second; for(char& c:t) if(c=='\n'||c=='\r'||c=='\t') c=' '; if(t.size()>170) t.resize(170); std::string qn="How do I fix this problem in a game mod ("+lang+"): "+t+"?"; if(have.count(qn)) continue; uq<<qn<<"\n"; fed++; } if(fed) o+="\nWHAT HAPPENS NEXT\n  "+std::to_string(fed)+" problem(s) were added to the Brain's study list. Train Brain Now researches each with Local AI and the Web Helper and keeps the answers it can back up.\n"; }
    BrainLearn("scan of the mod "+modName,std::to_string(bugs.size())+" problem(s) found by the offline mod scan"+(bugs.empty()?std::string("."):": "+bugs[0].second));
    SogPost(o); g_sogBusy=false; }
static void SogScanMod(){
    if(g_sogBusy){ Msg("Busy","Sogeking is already running a job."); return; } fs::path dir; std::error_code ec;
    if(!g_modDir.empty()&&fs::is_directory(fs::path(W(g_modDir)),ec)&&Ask("Scan this mod?","Scan the mod Sogeking made last:\n"+g_modDir+"\n\nYes = scan it.  No = choose another mod folder.")) dir=fs::path(W(g_modDir));
    else { BROWSEINFOW bi{}; bi.hwndOwner=g_hwnd; bi.lpszTitle=L"Choose the mod folder to scan (read-only)"; bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE; PIDLIST_ABSOLUTE pidl=SHBrowseForFolderW(&bi); if(!pidl) return; wchar_t b[MAX_PATH]={0}; SHGetPathFromIDListW(pidl,b); CoTaskMemFree(pidl); dir=b; }
    if(dir.empty()||!fs::is_directory(dir,ec)) return; g_sogBusy=true; SetStatus("Sogeking is scanning the mod...",true); LoungeAppend("Sogeking: scanning the mod in "+pathToUtf8(dir)+" for bugs (read-only; nothing is changed)...\n\n");
    std::string arch=g_sogArch, brain=pathToUtf8(appDataDir()/"Brain"); std::thread(SogScanModWorker,dir,arch,brain).detach(); }
static void SogekingScan(){
    if(!haveExe()){ std::error_code ec; if(!g_sogExe.empty()&&fs::exists(fs::path(W(g_sogExe)),ec)&&!g_sogScan.empty()){ g_lastScan=g_sogScan; SetMain(PG_SOGEKING,g_lastScan); LoungeAppend("Sogeking panel: Run Sogeking scan. No game profile is set up, so this is the last scan of "+pathToUtf8(fs::path(W(g_sogExe)).filename())+" (use Scan Game .exe or Scan Game Folder for another game).\n\n"); return; }
        LoungeAppend("Sogeking panel: Run Sogeking scan. No game is set up, so I will scan a game folder of your choice (any game works).\n\n"); SogViaLounge("scan game folder"); return; }
    g_lastScan=SogekingReport(); SetMain(PG_SOGEKING,g_lastScan); LoungeAppend("Sogeking panel: Run Sogeking scan.\n"+g_lastScan.substr(0,std::min<size_t>(900,g_lastScan.size()))+(g_lastScan.size()>900?"\n(... the full report is on the Sogeking page)":"")+"\n\n"); BrainLearn("what did the Sogeking scan of the game setup show?",g_lastScan.substr(0,500)); }
static bool SogScanFile(const fs::path& exe,std::string& report){
    std::vector<char> out(32768); std::string p=pathToUtf8(exe); int n=pgbrain_scan_exe(p.c_str(),out.data(),(int)out.size()); if(n<=0){ report="The scan could not run."; return false; } std::string t(out.data(),(size_t)n); size_t rp=t.find("---REPORT---\n");
    auto key=[&](const char* k){ std::string kk=std::string(k)+"="; size_t a=t.find(kk); if(a==std::string::npos||(rp!=std::string::npos&&a>rp)) return std::string(); size_t e=t.find('\n',a); return t.substr(a+kk.size(),e-a-kk.size()); };
    if(key("ok")!="1"){ report="I could not scan that file: "+key("error"); return false; }
    report=t.substr(rp+13); g_sogExe=p; g_sogArch=key("arch"); g_sogProxy=key("proxy"); g_sogScan=report; { std::string sm=key("summary"); if(!sm.empty()) BrainLearn("what do you know about "+pathToUtf8(exe.filename())+"?",sm); } ProjLog("exe",pathToUtf8(exe.filename()),pathToUtf8(exe),g_sogArch+", proxy "+g_sogProxy); WsLog("scanned game program "+pathToUtf8(exe.filename())+" ("+g_sogArch+", proxy "+g_sogProxy+")",1); return true; }
static bool LocalAiReady(){ return !FindFileIn(LocalAiDir(),L"llama-server.exe",2).empty()&&!FindModelFile().empty(); }
struct FolderRes { std::string dir,rep,exe,web,engine,gfx,acList; bool ac=false,cancelled=false,lua=false,pak=false; int videos=0,cfgs=0; unsigned long long files=0; };
static std::atomic<bool> g_fldCancel(false); static FolderRes g_fldR; static std::vector<std::string> g_ideas, g_ideaGoals; static std::string g_fldExe;
static std::string BrainNotes(const std::string& query,int* ev){ std::string brain=pathToUtf8(appDataDir()/"Brain"); std::vector<char> o(6000); int e=0; int n=pgbrain_notes(query.c_str(),1,brain.c_str(),o.data(),(int)o.size(),&e); if(ev) *ev=e; if(n<=0) return std::string(); return std::string(o.data(),(size_t)n); }   // what the Brain has learned (built-in, taught, studied and Evolve Brain) for a mod question
static void SogAiAssist(const std::string& why,const std::string& prompt,const std::string& fallback,bool code=false){ if((g_netMode!=1&&g_netMode!=2)||g_askBusy||g_netBusy||g_running||g_mon.on||!LocalAiReady()) return; WsLog("asking Local AI: "+why,1); if(code) g_codeNext=true; std::string pr=prompt; { std::string nt=BrainNotes(why+" "+prompt.substr(0,300)); if(!nt.empty()) pr+="\n\nNotes the Brain has learned (including what Evolve Brain added); use them where they fit and ignore them where they do not:\n"+nt; } LocalAsk(pr,1,fallback,false); }
static std::string g_modPending; static void ModCreate(const std::string& goalIn,const fs::path& exe);
static void SogPickExe(){
    wchar_t buf[2048]={0}; OPENFILENAMEW o{}; o.lStructSize=sizeof o; o.hwndOwner=g_hwnd; o.lpstrFile=buf; o.nMaxFile=2047; o.lpstrFilter=L"Game programs (*.exe)\0*.exe\0All files\0*.*\0"; o.lpstrTitle=L"Choose a game .exe for Sogeking to scan (read-only)"; o.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR; if(!GetOpenFileNameW(&o)){ g_modPending.clear(); return; }
    std::string rep; bool ok=SogScanFile(fs::path(buf),rep); std::string txt=rep+(ok?"\nNEXT STEPS\n  Scan the whole game folder: type  scan game folder  in the Lounge (read-only; it looks at every file, finds ideas and asks you before anything is made).\n  Create Mod: type  create mod: <what it should do> for "+pathToUtf8(fs::path(buf).filename())+"  in the Lounge.\n  Compile Mod and Package Mod use the files it creates.\n":std::string()); SetMain(PG_SOGEKING,txt); LoungeAppend("Sogeking panel: Scan Game .exe ("+pathToUtf8(fs::path(buf).filename())+")\n"+txt.substr(0,std::min<size_t>(900,txt.size()))+(txt.size()>900?"\n(... the full report is on the Sogeking page)":"")+"\n\n"); if(g_page!=PG_SOGEKING) ShowPage(PG_SOGEKING); if(ok) if(ok&&!g_modPending.empty()){ std::string pend=g_modPending; g_modPending.clear(); LoungeAppend("Sogeking: scan done. Creating the mod you asked for now.\n"); ModCreate(pend,fs::path(buf)); } else if(ok) SogAiAssist("reviewing the scan and proposing mods","Here is a scan of a PC game program. Propose the three most useful and safe mods for it. For each: what it does, how to find the target (never invent addresses) and one risk. Be concise.\n"+rep.substr(0,1800),"(no AI review)"); else g_modPending.clear(); }
static std::string ModSafeName(const std::string& s){ std::string o; for(char c:s){ if(std::isalnum((unsigned char)c)) o.push_back(c); else if(c==' '||c=='_'||c=='-') o.push_back('_'); } if(o.empty()) o="mod"; if(o.size()>24) o.resize(24); return o; }
static const char* kModTemplate=R"PGT(// Mod for @EXE@ (@ARCH@), written by Sogeking. Goal: @GOAL@
// Loader-lock safe: DllMain only starts a worker thread; everything else runs there.
// Needs an ASI loader of the SAME architecture (@ARCH@) placed in the game folder as @PROXY@ (Poneglyph does not ship one).
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
namespace {
HMODULE g_self = nullptr;
std::string IniPath() { char p[MAX_PATH] = {0}; GetModuleFileNameA(g_self, p, MAX_PATH); std::string s = p; size_t d = s.find_last_of('.'); return (d == std::string::npos ? s : s.substr(0, d)) + ".ini"; }
void Log(const char* m) { std::string p = IniPath() + ".log"; FILE* f = std::fopen(p.c_str(), "a"); if (f) { std::fprintf(f, "%s\n", m); std::fclose(f); } }
// Finds "48 8B ?? ?? 89" style patterns (?? = any byte) in the game's main module. Returns 0 when not found.
uintptr_t FindPattern(const char* pattern) {
    std::vector<int> pat; for (const char* p = pattern; *p;) { if (*p == ' ') { ++p; continue; } if (*p == '?') { pat.push_back(-1); while (*p == '?') ++p; } else { pat.push_back((int)std::strtoul(std::string(p, 2).c_str(), nullptr, 16)); p += 2; } }
    HMODULE m = GetModuleHandleA(nullptr); auto* dos = (IMAGE_DOS_HEADER*)m; auto* nt = (IMAGE_NT_HEADERS*)((uint8_t*)m + dos->e_lfanew); uint8_t* base = (uint8_t*)m; size_t size = nt->OptionalHeader.SizeOfImage;
    for (size_t i = 0; i + pat.size() < size; ++i) { bool ok = true; for (size_t k = 0; k < pat.size(); ++k) if (pat[k] >= 0 && base[i + k] != (uint8_t)pat[k]) { ok = false; break; } if (ok) return (uintptr_t)(base + i); }
    return 0; }
bool WriteBytes(uintptr_t addr, const void* bytes, size_t n) { DWORD old = 0; if (!VirtualProtect((void*)addr, n, PAGE_EXECUTE_READWRITE, &old)) return false; std::memcpy((void*)addr, bytes, n); DWORD tmp; VirtualProtect((void*)addr, n, old, &tmp); FlushInstructionCache(GetCurrentProcess(), (void*)addr, n); return true; }
void ApplyMod() {
    std::string ini = IniPath(); if (!GetPrivateProfileIntA("Mod", "Enabled", 1, ini.c_str())) { Log("disabled in the .ini"); return; }
    Log("mod loaded");
    // === MOD LOGIC (goal: @GOAL@) ===
    // Example: uintptr_t hit = FindPattern("@AOB@"); if (hit) { /* confirm this pattern on YOUR game version before writing bytes */ }
}
DWORD WINAPI Worker(LPVOID) { Sleep(3000); ApplyMod(); return 0; }
}
BOOL APIENTRY DllMain(HMODULE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_self = h; DisableThreadLibraryCalls(h); HANDLE t = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr); if (t) CloseHandle(t); }
    return TRUE; }
)PGT";
// Mods are saved where the owner can see them: Desktop\Sogeking Mod Creation\<mod name>. If the Desktop cannot be written, the workspace is the fallback.
static fs::path ModsRoot(){ wchar_t p[MAX_PATH]={0}; std::error_code ec; if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_DESKTOPDIRECTORY,nullptr,0,p))&&p[0]){ fs::path r=fs::path(p)/L"Sogeking Mod Creation"; fs::create_directories(r,ec); if(!ec&&fs::is_directory(r,ec)) return r; } fs::path r=WorkDir()/"Mods"; fs::create_directories(r,ec); return r; }
static void OpenModFolder(){ fs::path d=g_modDir.empty()?ModsRoot():fs::path(W(g_modDir)); std::error_code ec; if(!fs::exists(d,ec)) d=ModsRoot(); ShellExecuteW(g_hwnd,L"open",d.wstring().c_str(),nullptr,nullptr,SW_SHOWNORMAL); }
static void ModCreate(const std::string& goalIn,const fs::path& exe){
    std::string rep; if(!SogScanFile(exe,rep)){ LoungeAppend(rep+"\n\n"); return; }
    std::string goal; for(char c:goalIn){ if(c=='\n'||c=='\r'||c=='\t') c=' '; if((unsigned char)c<32) continue; goal.push_back(c); } for(size_t p=0;(p=goal.find("*/",p))!=std::string::npos;) goal.replace(p,2,"* /"); if(goal.size()>200) goal.resize(200); if(goal.empty()) goal="(describe the change)";
    std::string stem=ModSafeName(pathToUtf8(exe.stem())), nm=stem+"_mod"; std::error_code ec; fs::path dir=ModsRoot()/nm; fs::create_directories(dir,ec); if(ec){ LoungeAppend("I could not create the mod folder: "+ec.message()+"\n\n"); return; }
    std::string aob; { const std::string mk="candidate AOB, verify before use): "; size_t a=rep.find(mk); if(a!=std::string::npos){ size_t e=rep.find('\n',a); aob=rep.substr(a+mk.size(),e-a-mk.size()); } } if(aob.empty()) aob="48 8B ?? ?? 89";
    auto fill=[&](std::string t){ auto sub=[&](const char* k,const std::string& v){ for(size_t p=0;(p=t.find(k,p))!=std::string::npos;) { t.replace(p,std::strlen(k),v); p+=v.size(); } }; sub("@EXE@",pathToUtf8(exe.filename())); sub("@ARCH@",g_sogArch); sub("@GOAL@",goal); sub("@AOB@",aob); sub("@PROXY@",g_sogProxy.empty()?std::string("dinput8.dll"):g_sogProxy); return t; };
    { std::ofstream f(dir/"mod.cpp",std::ios::binary); f<<fill(kModTemplate); }
    { std::ofstream f(dir/(nm+".ini"),std::ios::binary); f<<"; "<<nm<<" settings (written by Sogeking)\n[Mod]\nEnabled=1\n\n[Target]\nExe="<<pathToUtf8(exe.filename())<<"\nArch="<<g_sogArch<<"\n"; }
    { std::ofstream f(dir/"README.txt",std::ios::binary); f<<nm<<"\n"<<std::string(nm.size(),'=')<<"\nFor: "<<pathToUtf8(exe.filename())<<" ("<<g_sogArch<<")\nGoal: "<<goal<<"\n\nInstall:\n 1. Put an ASI loader of the same architecture ("<<g_sogArch<<") in the game folder, named "<<(g_sogProxy.empty()?std::string("dinput8.dll"):g_sogProxy)<<" (not included).\n 2. Copy "<<nm<<".asi and "<<nm<<".ini next to the game .exe.\n 3. Set Enabled=0 in the .ini to switch the mod off. Delete the .asi to remove it.\n\nWritten by Sogeking / Poneglyph. Back up your game first. Use at your own risk.\n"; }
    g_modDir=pathToUtf8(dir); g_modName=nm; WsLog("mod project written to "+g_modDir,1); ProjLog("mod",nm,g_modDir,"for "+pathToUtf8(exe.filename())+" ("+g_sogArch+"); goal: "+goal); BrainLearn("what mod did Sogeking create for "+pathToUtf8(exe.filename())+"?","Sogeking created a "+g_sogArch+" mod project ("+nm+") for "+pathToUtf8(exe.filename())+" with the goal: "+goal+".");
    std::string t="MOD PROJECT CREATED (nothing was compiled or installed)\n  Folder: "+g_modDir+"\n  Files: mod.cpp, "+nm+".ini, README.txt\n  For: "+pathToUtf8(exe.filename())+" ("+g_sogArch+")   Goal: "+goal+"\n\nThe file is a safe, loader-lock-friendly starting point: it loads, reads its .ini, and logs. The mod's own logic goes in ApplyMod(), marked MOD LOGIC.\n"+(g_netMode==1||g_netMode==2?"Local AI is now writing a proposed full mod.cpp for your goal (it appears in the chat; it can be wrong, so read it).\n":"Turn on Helper: Local AI and ask again if you want an AI-written proposal for the logic.\n")+"\nNEXT: Compile Mod (asks first), then Package Mod.\n\n"+rep;
    SetMain(PG_SOGEKING,t); LoungeAppend("Sogeking: mod project created in "+g_modDir+" (on your Desktop, folder Sogeking Mod Creation; say  open mod folder  to open it). See the Sogeking page for the details. Compile Mod asks before it runs the compiler.\n\n");
    if(g_netMode==1||g_netMode==2){ std::string prompt="Write the complete mod.cpp (C++17, one ```cpp block) for a "+g_sogArch+" Windows game mod.\nTarget: "+pathToUtf8(exe.filename())+"\nGoal: "+goal+"\nRules: loader-lock safe (DllMain only starts a thread), no CRT calls in DllMain, read settings from the .ini next to the DLL, scan with a pattern before writing memory, VirtualProtect around writes, "+(g_sogArch=="x64"?"use uintptr_t and RIP-relative patterns (never 32-bit pointers)":"32-bit absolute addresses")+".\nScan facts:\n"+rep.substr(0,1800); { std::string nt=BrainNotes("mod "+goal+" "+pathToUtf8(exe.filename())); if(!nt.empty()) prompt+="\nBrain notes (learned, including what Evolve Brain added; use where they fit):\n"+nt; if(!g_fldR.rep.empty()&&g_fldExe==pathToUtf8(exe)) prompt+="\nGame folder facts:\n"+g_fldR.rep.substr(0,1800); } g_codeNext=true; LocalAsk(prompt,0,std::string("(no offline answer)"),false); } }
static void ModCompile(){
    if(g_sogBusy){ Msg("Busy","Sogeking is already running a job."); return; } if(g_modDir.empty()||!fs::exists(fs::path(W(g_modDir))/"mod.cpp")){ Msg("No mod yet","Create a mod first: type  create mod: <goal> for <game.exe>  in the Lounge."); return; }
    if(g_running||g_mon.on){ Msg("A game is running","Compiling waits until the game is closed."); return; }
    if(!Ask("Compile this mod?","This runs Visual Studio's C++ compiler (cl.exe) on mod.cpp in:\n"+g_modDir+"\n\nIt only builds a "+g_sogArch+" .asi file in that folder. Nothing is installed into any game. Continue?")) return;
    g_sogBusy=true; SetStatus("Compiling the mod...",true); std::string dir=g_modDir, nm=g_modName, arch=g_sogArch;
    std::thread([dir,nm,arch](){ std::string out,err,rep; DWORD code=0; std::wstring pf; { wchar_t b[MAX_PATH]={0}; DWORD n=GetEnvironmentVariableW(L"ProgramFiles(x86)",b,MAX_PATH); pf=n?std::wstring(b):std::wstring(L"C:\\Program Files (x86)"); }
        std::wstring vsw=pf+L"\\Microsoft Visual Studio\\Installer\\vswhere.exe"; std::string vsOut; std::wstring inst;
        if(fs::exists(vsw)&&RunCapture(L"\""+vsw+L"\" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath",pf,30000,false,vsOut,code,err)){ while(!vsOut.empty()&&(vsOut.back()=='\n'||vsOut.back()=='\r'||vsOut.back()==' ')) vsOut.pop_back(); inst=W(vsOut); }
        std::wstring bat=inst.empty()?std::wstring():inst+L"\\VC\\Auxiliary\\Build\\vcvarsall.bat";
        if(bat.empty()||!fs::exists(bat)){ SogPost("COMPILE FAILED (nothing was changed)\nI could not find Visual Studio's C++ tools on this PC. Install \"Desktop development with C++\" (Visual Studio or Build Tools), then press Compile Mod again.\nThe source is ready in "+dir+" if you want to build it yourself."); g_sogBusy=false; return; }
        std::string outName=nm+".asi"; std::wstring cmd=L"cmd.exe /d /s /c \"\""+bat+L"\" "+W(arch=="x86"?"x86":"x64")+L" >nul && cl /nologo /LD /O2 /EHsc /std:c++17 /MT mod.cpp /Fe\""+W(outName)+L"\" /link user32.lib\"";
        bool ok=RunCapture(cmd,W(dir),240000,false,out,code,err); bool built=fs::exists(fs::path(W(dir))/W(outName)); std::string clean; { std::istringstream is(out); std::string ln; int k=0; while(std::getline(is,ln)){ if(ln.find("error")!=std::string::npos||ln.find("warning")!=std::string::npos||ln.find("fatal")!=std::string::npos){ if(k++<30) clean+="  "+ln+"\n"; } } }
        if(ok&&code==0&&built) rep="COMPILE OK\n  Built: "+dir+"\\"+outName+" ("+arch+")\n"+(clean.empty()?std::string():"Messages:\n"+clean)+"\nNEXT: Package Mod to make the .zip with a SHA-256 checksum.\n";
        else rep="COMPILE FAILED (nothing was installed)\n"+(err.empty()?std::string():"  "+err+"\n")+"Compiler messages:\n"+(clean.empty()?out.substr(0,2000):clean)+"\nFix mod.cpp in "+dir+" (the AI proposal in the chat may help) and press Compile Mod again.\n";
        BrainLearn("did the mod for "+nm+" compile?",ok&&code==0&&built?"Yes, it compiled as "+arch+" with Visual Studio.":"No. The compile failed: "+(clean.empty()?out.substr(0,200):clean.substr(0,300)));
        SogPost(rep); g_sogBusy=false; }).detach(); }
static void ModPackage(){
    if(g_sogBusy){ Msg("Busy","Sogeking is already running a job."); return; } fs::path dir=fs::path(W(g_modDir)); std::error_code ec; fs::path asi=dir/W(g_modName+".asi");
    if(g_modDir.empty()||!fs::exists(asi,ec)){ Msg("Nothing to package","Compile the mod first (Compile Mod). There is no "+g_modName+".asi yet."); return; }
    g_sogBusy=true; std::string d8=g_modDir, nm=g_modName; std::thread([d8,nm](){ fs::path dir=fs::path(W(d8)); std::string out,err; DWORD code=0; std::string zip=nm+".zip"; fs::remove(dir/W(zip));
        std::wstring cmd=L"tar.exe -a -c -f \""+W(zip)+L"\" \""+W(nm+".asi")+L"\" \""+W(nm+".ini")+L"\" README.txt"; bool ok=RunCapture(cmd,dir.wstring(),60000,false,out,code,err);
        if(!ok||code!=0||!fs::exists(dir/W(zip))){ SogPost("PACKAGE FAILED: "+(err.empty()?out.substr(0,600):err)+"\n(Windows tar.exe is needed to make the .zip.)"); g_sogBusy=false; return; }
        std::string hex; if(!pg::Sha256::ofFile(dir/W(zip),hex)){ SogPost("The .zip was made but I could not read it to compute its checksum."); g_sogBusy=false; return; }
        { std::ofstream f(dir/W(zip+".sha256.txt"),std::ios::binary); f<<hex<<"  "<<zip<<"\n"; }
        BrainLearn("was the mod "+nm+" packaged?","Yes: "+nm+".zip was made with SHA-256 "+hex+".");
        SogPost("PACKAGE READY\n  "+d8+"\\"+zip+"\n  SHA-256: "+hex+"\n  (also saved as "+zip+".sha256.txt next to it)\nContains: "+nm+".asi, "+nm+".ini, README.txt. Share the .zip and the checksum together."); g_sogBusy=false; }).detach(); }
static int AobMatches(const fs::path& f,const std::string& pat,std::vector<unsigned long long>& offs){
    std::vector<int> p; { std::istringstream is(pat); std::string t; while(is>>t){ if(t=="?"||t=="??") p.push_back(-1); else { if(t.size()!=2||!std::isxdigit((unsigned char)t[0])||!std::isxdigit((unsigned char)t[1])) return -1; p.push_back((int)std::strtol(t.c_str(),nullptr,16)); } } }
    if(p.size()<3) return -1; std::ifstream in(f,std::ios::binary); if(!in) return -1; const size_t CH=4u<<20; const size_t ov=p.size()-1; std::vector<unsigned char> buf(CH+ov); size_t have=0; unsigned long long base=0; int count=0;
    for(;;){ in.read((char*)buf.data()+have,(std::streamsize)CH); size_t got=(size_t)in.gcount(); size_t tot=have+got; if(tot<p.size()) break;
        for(size_t i=0;i+p.size()<=tot;i++){ bool ok=true; for(size_t k=0;k<p.size();k++){ if(p[k]>=0&&buf[i+k]!=(unsigned char)p[k]){ ok=false; break; } } if(ok){ count++; if(offs.size()<5) offs.push_back(base+i); } }
        if(got==0||!in) break; size_t keep=ov<tot?ov:tot; std::memmove(buf.data(),buf.data()+(tot-keep),keep); base+=(tot-keep); have=keep; }
    return count; }
static std::string SogDeepTest(const fs::path& exe,const std::string& goal){
    std::string t="READ-ONLY TEST of this idea against the scanned files (nothing was written or changed)\n  Idea: "+goal+"\n  Program: "+pathToUtf8(exe.filename())+" ("+(g_sogArch.empty()?std::string("architecture unknown"):g_sogArch)+")\n"; int good=0,warn=0,bad=0;
    if(g_fldR.ac){ t+="  [FAIL] Anti-cheat or protection found in the folder: "+g_fldR.acList+". Sogeking does not make mods for these games.\n"; bad++; } else { t+="  [PASS] No anti-cheat or protection files found in the folder.\n"; good++; }
    std::string gl=pg::toLower(goal), mk="candidate AOB, verify before use): "; std::string aob; { size_t a=g_sogScan.find(mk); if(a!=std::string::npos){ size_t e=g_sogScan.find('\n',a); aob=g_sogScan.substr(a+mk.size(),e==std::string::npos?std::string::npos:e-a-mk.size()); } }
    if(aob.empty()) t+="  [WARN] The program scan has no candidate code pattern, so the starter would use a placeholder; the exact spot must be found first.\n", warn++;
    else { std::vector<unsigned long long> offs; int n=AobMatches(exe,aob,offs); if(n<0) t+="  [WARN] The candidate pattern could not be tested (unreadable program file).\n", warn++; else if(n==1){ char b[64]; std::snprintf(b,sizeof b,"0x%llX",offs.empty()?0ULL:offs[0]); t+="  [PASS] The candidate pattern ("+aob+") matches exactly one place in the program file (file offset "+b+"), so it can be targeted.\n"; good++; } else if(n==0){ t+="  [WARN] The candidate pattern ("+aob+") was not found in the program file; the code may be packed or encrypted, so the target must be found another way.\n"; warn++; } else { t+="  [WARN] The candidate pattern ("+aob+") matches "+std::to_string(n)+" places, so it is not unique; the right place must be chosen and verified.\n"; warn++; } }
    std::string px=g_sogProxy.empty()?std::string("dinput8.dll"):g_sogProxy; std::error_code ec; fs::path gd=exe.parent_path(); if(fs::exists(gd/W(px),ec)) t+="  [PASS] "+px+" is already in the game folder (it may be a loader; check it is an ASI loader and not a system copy).\n", good++; else t+="  [WARN] "+px+" is not in the game folder: an ASI loader of the same architecture has to be placed there (not included).\n", warn++;
    if(gl.find("intro")!=std::string::npos||gl.find("video")!=std::string::npos||gl.find("movie")!=std::string::npos||gl.find("splash")!=std::string::npos){ if(g_fldR.videos>0){ t+="  [PASS] "+std::to_string(g_fldR.videos)+" video file(s) found in the folder, so intros can be skipped or replaced (with a restore).\n"; good++; } else { t+="  [WARN] No video files were found in the folder; the intro may be inside the program or an archive.\n"; warn++; } }
    if(gl.find("config")!=std::string::npos||gl.find("setting")!=std::string::npos||gl.find(".ini")!=std::string::npos){ if(g_fldR.cfgs>0){ t+="  [PASS] "+std::to_string(g_fldR.cfgs)+" settings or script file(s) found; values can be changed there with a backup.\n"; good++; } else { t+="  [WARN] No readable settings files were found.\n"; warn++; } }
    if(gl.find("4gb")!=std::string::npos||gl.find("memory")!=std::string::npos){ if(g_sogArch=="x86"){ t+="  [PASS] The program is 32-bit, so the 4 GB flag can raise its memory limit.\n"; good++; } else { t+="  [WARN] The program is not 32-bit, so the 4 GB flag does not apply.\n"; warn++; } }
    t+="\n  Result: "+std::string(bad?"NOT RECOMMENDED":warn>good?"POSSIBLE WITH EXTRA WORK":"PROMISING")+" ("+std::to_string(good)+" pass, "+std::to_string(warn)+" warning, "+std::to_string(bad)+" fail).\n  This test only reads files. The next real test is Compile Mod (it asks first); nothing is installed into the game.\n";
    return t; }
static void SogBuildIdeas(){
    g_ideas.clear(); g_ideaGoals.clear(); if(g_fldR.ac) return; auto add=[&](const std::string& goal,const std::string& detail){ g_ideaGoals.push_back(goal); g_ideas.push_back(goal+"\n      "+detail); };
    add("Read-only probe that logs what the game does","Feasibility: High. Risk: none (it only watches). The safest first step and it shows where the game keeps its values.");
    if(!g_fldR.gfx.empty()) add("Camera distance and field of view tweak","Feasibility: Medium. The game uses "+g_fldR.gfx+". The camera value has to be found and verified first. Risk: low (a wrong spot can crash; the .ini switches it off).");
    add("HUD scale and position","Feasibility: Medium. Risk: low. Needs the HUD scale value found and verified in this game.");
    if(g_fldR.videos>0) add("Skip intro and logo videos","Feasibility: Medium. "+std::to_string(g_fldR.videos)+" video file(s) are in the folder. Risk: low, with a restore of the originals.");
    if(g_fldR.cfgs>0) add("Settings pack for hidden or unlocked options","Feasibility: High. "+std::to_string(g_fldR.cfgs)+" settings or script file(s) were found; values are edited with a backup. Risk: low.");
    if(g_fldR.lua) add("Script tweaks","Feasibility: High. Lua scripts were found; they can be edited with a backup and a restore. Risk: low.");
    if(g_sogArch=="x86") add("4 GB memory flag and stability fix","Feasibility: High. The program is 32-bit, so it is limited to 2 GB of memory until the flag is set. Risk: low (reversible).");
    add("Frame-rate cap and window mode","Feasibility: Medium. Risk: low; the right place in the program must be found first.");
    if(g_fldR.pak) add("Data-file mod: replace or add game files","Feasibility: Medium to Low. Archives (.pak or similar) were found and need a format-specific tool to change. Risk: medium; always with a restore."); }
static bool IdeasMoreCmd(const std::string& q,const std::string& low);
static std::string SogIdeaText(){ std::string t; for(size_t i=0;i<g_ideas.size();i++) t+="  "+std::to_string(i+1)+") "+g_ideas[i]+"\n"; return t; }
static bool IdeasMoreCmd(const std::string& q,const std::string& low){
    if(q.size()>400) return false; bool hit=false; for(const char* s:{"repetitive","same ideas","same mod","same idea","unique mod","unique idea","something unique","something different","different mod","different idea","new mod idea","new idea","more ideas","more mod ideas","other ideas","another idea","another mod","suggest a unique","not unique"}) if(low.find(s)!=std::string::npos) hit=true; if(!hit) return false;
    std::string game,eng; if(!g_fldR.dir.empty()){ game=pathToUtf8(fs::path(W(g_fldR.dir)).filename()); eng=g_fldR.engine; } else { for(auto& r:ProjRead()) if(r.kind=="folder"||r.kind=="note"||r.kind=="exe") game=r.name; }
    LoungeAppend("You: "+q+"\n");
    if(game.empty()){ LoungeAppend("Sogeking: I do not know which game you mean, so I will not guess. Press Scan Game Folder, or tell me:  this task is for <game name>.\n\n"); return true; }
    if(g_netMode<1||g_netMode>2){ LoungeAppend("Sogeking: for fresh ideas that fit "+game+" I need the Local AI. Choose Helper: Local AI (or Local AI + Web) and ask again. Say  ideas  to see the scan's own ideas.\n\n"); return true; }
    if(g_askBusy||g_netBusy){ LoungeAppend("Sogeking: I am still answering your last question. Ask again in a moment.\n\n"); return true; }
    std::string prior; for(auto& g:g_ideaGoals) prior+=g+"; "; if(!g_lastLocalAns.empty()) prior+=" | earlier answer: "+Brief(g_lastLocalAns,900);
    std::string prompt="Suggest 3 NEW mod ideas for the game "+game+(eng.empty()?std::string():" (engine clues from the scan: "+eng+")")+". The owner is unhappy because the earlier ideas were repetitive. Do NOT repeat or reword any earlier idea: "+prior+". Every idea must be specific to this game and its engine, different from the others, and written as: Short name; What it does; How it could work here; Feasibility; Main risk. Never mention FINAL FANTASY XIII.";
    LoungeAppend("Sogeking: asking the Local AI for different ideas that fit "+game+"...\n"); g_pendingQ=prompt; g_pendingWho=1; LocalAsk(prompt,1,"",g_netMode==2); return true; }
static void SogFolderWorker(std::string dir8,bool webOk,std::string exeHint,HWND hw,UINT msg){
    FolderRes* R=new FolderRes; R->dir=dir8; fs::path root=fs::path(W(dir8)); std::error_code ec;
    std::map<std::string,std::pair<size_t,unsigned long long>> ext; size_t dirs=0; unsigned long long files=0,bytes=0; std::vector<std::pair<unsigned long long,fs::path>> exes; std::set<std::string> eng,mf,acs,dllN,gfx,topDirs; std::vector<fs::path> cfgs; std::vector<std::string> exeNames;
    static const char* ek[][2]={{"unityplayer.dll","Unity"},{"globalgamemanagers","Unity"},{"assembly-csharp.dll","Unity (Mono: managed C# code)"},{"gameassembly.dll","Unity (IL2CPP: native code)"},{"data.win","GameMaker"},{".rpgmvp","RPG Maker MV/MZ"},{"package.nw","NW.js"},{".rgss3a","RPG Maker VX Ace"},{".pck","Godot pack (.pck)"},{".utoc","Unreal Engine (IoStore)"},{".uasset","Unreal Engine assets"},{"-shipping.exe","Unreal Engine"},{".bsa","Bethesda archives (.bsa)"},{".ba2","Bethesda archives (.ba2)"},{".esm","Bethesda plugins (.esm)"},{".vpk","Source engine (.vpk)"},{".xp3","Kirikiri (.xp3)"},{"lua51.dll","Lua runtime"},{"mono.dll","Mono runtime"},{"steam_api","Steam (steam_api)"}};
    static const char* mk[][2]={{"bepinex","BepInEx loader folder"},{"melonloader","MelonLoader folder"},{".asi","ASI mods already installed"},{"ultimateasiloader","ASI loader present"},{"scriptextender","a script extender"}};
    static const char* ak[]={"easyanticheat","battleye","beservice","xigncode","gameguard","npggnt","punkbuster","equ8","vgk.sys","faceit","vanguard"};
    static const char* gk[][2]={{"d3d9.dll","Direct3D 9"},{"d3d11.dll","Direct3D 11"},{"d3d12.dll","Direct3D 12"},{"vulkan-1.dll","Vulkan"},{"opengl32.dll","OpenGL"},{"dxgi.dll","DXGI"}};
    for(fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end; !ec&&it!=end; it.increment(ec)){
        if(g_fldCancel){ R->cancelled=true; break; } const fs::directory_entry& de=*it; std::error_code e2; std::string nm=pg::toLower(pathToUtf8(de.path().filename())); int depth=it.depth();
        bool isDir=de.is_directory(e2); if(isDir){ dirs++; if(depth==0) topDirs.insert(nm); } else if(!de.is_regular_file(e2)) continue;
        for(auto& k:ek) if(nm.find(k[0])!=std::string::npos) eng.insert(k[1]); for(auto& k:mk) if(nm.find(k[0])!=std::string::npos) mf.insert(k[1]); for(const char* k:ak) if(nm.find(k)!=std::string::npos) acs.insert(k);
        if(isDir) continue;
        files++; unsigned long long sz=(unsigned long long)de.file_size(e2); if(e2) sz=0; bytes+=sz; std::string ex=pg::toLower(pathToUtf8(de.path().extension())); if(ex.empty()) ex="(none)"; auto& ee=ext[ex]; ee.first++; ee.second+=sz;
        if(ex==".exe"){ exes.push_back({sz,de.path()}); if(exeNames.size()<12) exeNames.push_back(pathToUtf8(de.path().filename())); }
        if(ex==".dll"&&depth<=1){ if(dllN.size()<30) dllN.insert(nm); for(auto& k:gk) if(nm==k[0]) gfx.insert(k[1]); }
        if(ex==".bk2"||ex==".bik"||ex==".webm"||ex==".mp4"||ex==".wmv"||ex==".avi"||ex==".usm") R->videos++;
        if(ex==".lua"||ex==".luac") R->lua=true; if(ex==".pak"||ex==".arc"||ex==".bsa"||ex==".ba2"||ex==".vpk"||ex==".pck"||ex==".xp3"||ex==".utoc") R->pak=true;
        if((ex==".ini"||ex==".cfg"||ex==".conf"||ex==".json"||ex==".xml"||ex==".lua"||ex==".yaml"||ex==".yml"||ex==".toml"||ex==".properties")&&sz>0&&sz<=65536){ R->cfgs++; if(cfgs.size()<400) cfgs.push_back(de.path()); } }
    R->files=files; for(const char* d:{"mods","plugins","scripts","addons","workshop","bepinex","melonloader"}) if(topDirs.count(d)) mf.insert(std::string("a \"")+d+"\" folder");
    auto join=[](const std::set<std::string>& s){ std::string o; for(auto& x:s){ if(!o.empty()) o+=", "; o+=x; } return o; }; R->engine=join(eng); R->gfx=join(gfx); R->acList=join(acs); R->ac=!acs.empty();
    // main program: the hint if it is inside the folder, otherwise the biggest .exe that is not an installer or helper
    fs::path pick; if(!exeHint.empty()){ fs::path h=fs::path(W(exeHint)); std::error_code e3; if(fs::exists(h,e3)&&pg::toLower(pathToUtf8(h)).find(pg::toLower(dir8))==0) pick=h; }
    if(pick.empty()){ unsigned long long best=0; for(auto& e:exes){ std::string n=pg::toLower(pathToUtf8(e.second.filename())); bool junk=false; for(const char* j:{"unins","crash","redist","dxsetup","vcredist","setup","helper","launcher","report","dotnet","updater"}) if(n.find(j)!=std::string::npos) junk=true; if(!junk&&e.first>=best){ best=e.first; pick=e.second; } } if(pick.empty()) for(auto& e:exes) if(e.first>=best){ best=e.first; pick=e.second; } }
    R->exe=pick.empty()?std::string():pathToUtf8(pick);
    char mb[48]; std::snprintf(mb,sizeof mb,"%.1f",(double)bytes/1048576.0); std::string leaf=pathToUtf8(root.filename()); if(leaf.empty()) leaf=pathToUtf8(root.parent_path().filename());
    std::string r="GAME FOLDER SCAN (read-only: nothing was changed or uploaded)\n  Folder: "+dir8+"\n  Files: "+std::to_string(files)+" in "+std::to_string(dirs)+" folders, "+mb+" MB\n  Main program: "+(R->exe.empty()?std::string("none found"):pathToUtf8(pick.filename()))+"\n  Engine or technology clues: "+(R->engine.empty()?std::string("none recognised"):R->engine)+"\n  Graphics libraries next to the program: "+(R->gfx.empty()?std::string("none listed"):R->gfx)+"\n  Mod-friendly signs: "+(mf.empty()?std::string("none"):join(mf))+"\n  Anti-cheat or protection signs: "+(R->ac?R->acList:std::string("none found"))+"\n";
    { std::vector<std::pair<unsigned long long,std::string>> top; for(auto& e:ext) top.push_back({e.second.second,e.first}); std::sort(top.rbegin(),top.rend()); r+="  Biggest file types: "; int k=0; for(auto& e:top){ if(k++>=8) break; char b[48]; std::snprintf(b,sizeof b,"%.1f",(double)e.first/1048576.0); r+=e.second+" ("+std::to_string(ext[e.second].first)+" files, "+b+" MB)  "; } r+="\n"; }
    r+="  Video files: "+std::to_string(R->videos)+"\n  Settings or script files: "+std::to_string(R->cfgs)+"\n"; if(!exeNames.empty()){ r+="  Programs (.exe): "; for(auto& n:exeNames) r+=n+"  "; r+="\n"; } if(!dllN.empty()){ r+="  DLLs near the program: "; int k=0; for(auto& n:dllN){ if(k++>=25) break; r+=n+"  "; } r+="\n"; }
    { std::vector<fs::path> pr; for(const char* key:{"setting","config","option","game","graphic","camera","difficult","input","user"}) for(auto& c:cfgs){ if(pr.size()>=5) break; std::string n=pg::toLower(pathToUtf8(c.filename())); if(n.find(key)==std::string::npos) continue; bool dup=false; for(auto& x:pr) if(x==c) dup=true; if(!dup) pr.push_back(c); }
        if(!pr.empty()){ r+="  Samples of settings files (first lines):\n"; for(auto& c:pr){ std::ifstream f(c,std::ios::binary); std::string buf(500,'\0'); f.read(&buf[0],500); buf.resize((size_t)f.gcount()); std::string o; for(char ch:buf){ if(ch=='\n'||ch=='\r') { if(!o.empty()&&o.back()!='|') o+=" | "; } else if((unsigned char)ch>=32&&(unsigned char)ch<127) o+=ch; } std::string rel=pathToUtf8(fs::relative(c,root,ec)); r+="    "+rel+": "+o.substr(0,260)+"\n"; } } }
    R->rep=r;
    if(webOk&&!R->cancelled){ std::string g=leaf; std::string src; std::string w; for(const std::string& q:{g+" game mods",g+" modding what can be modded"}){ if(g_fldCancel) break; std::string wn=WebGather(q,src); if(!wn.empty()) w+="Search \""+q+"\":\n"+wn+"\n"; } if(w.size()>3500) w.resize(3500); R->web=w; if(w.empty()) R->web="(the web search returned nothing usable)"; }
    PostMessageW(hw,msg,0,(LPARAM)R); }
static void SogFolderDone(FolderRes* R){
    g_sogBusy=false; SetStatus("Ready"); if(!R) return; if(R->cancelled){ LoungeAppend("Sogeking: the folder scan was stopped. Nothing was changed.\n\n"); delete R; return; }
    g_fldR=*R; delete R; g_fldExe.clear(); std::string erep; if(!g_fldR.exe.empty()&&SogScanFile(fs::path(W(g_fldR.exe)),erep)){ g_fldExe=g_sogExe; g_fldR.rep+="\nPROGRAM SCAN\n"+erep; } else g_fldR.rep+="\n(The main program could not be scanned"+(erep.empty()?std::string():": "+erep)+")\n";
    SogBuildIdeas(); std::string ideas=g_fldR.ac?std::string("IDEAS\n  Anti-cheat or protection files were found ("+g_fldR.acList+"). Sogeking does not make mods for games that use them, so it suggests nothing here.\n"):"IDEAS FROM THE SCAN (nothing has been created yet)\n"+SogIdeaText();
    std::string webPart=g_fldR.web.empty()?std::string():"\nEXISTING MODS FOUND ON THE WEB\n"+g_fldR.web+"\n";
    SetMain(PG_SOGEKING,g_fldR.rep+webPart+"\n"+ideas+(g_fldR.ac?std::string():"\nTell me which idea you like in the chat:  use idea 2   or   use idea: <your own idea>   (ideas  shows this list again).\nI will test it read-only against the scanned files and ask you once more before I create anything.\n")); if(g_page!=PG_SOGEKING) ShowPage(PG_SOGEKING);
    ProjLog("folder",pathToUtf8(fs::path(W(g_fldR.dir)).filename()),g_fldR.dir,"Folder scan: "+std::to_string(g_fldR.files)+" files; engine clues: "+(g_fldR.engine.empty()?std::string("none"):g_fldR.engine)+"; anti-cheat: "+(g_fldR.ac?g_fldR.acList:std::string("none"))+"."); BrainLearn("what do you know about the game folder "+pathToUtf8(fs::path(W(g_fldR.dir)).filename())+"?","Folder scan: "+std::to_string(g_fldR.files)+" files; engine clues: "+(g_fldR.engine.empty()?std::string("none"):g_fldR.engine)+"; anti-cheat: "+(g_fldR.ac?g_fldR.acList:std::string("none"))+".");
    std::string chat="Sogeking: the whole folder is scanned ("+std::to_string(g_fldR.files)+" files). Engine clues: "+(g_fldR.engine.empty()?std::string("none recognised"):g_fldR.engine)+". "+(g_fldR.ac?"Anti-cheat found: "+g_fldR.acList+".":std::string("No anti-cheat found."))+(g_fldR.web.empty()?std::string():" I also looked up existing mods on the web (details on the Sogeking page).")+"\n"+ideas;
    if(!g_fldR.ac){ chat+="\nWhich idea do you like? Say  use idea 2  or  use idea: <your own idea>.  Nothing is created until you choose and confirm.\n"; }
    LoungeAppend(chat+"\n");
    if(!g_fldR.ac){ bool ai=(g_netMode==1||g_netMode==2)&&LocalAiReady()&&!g_running&&!g_mon.on&&!g_askBusy&&!g_netBusy;
        if(ai){ std::string titles; for(auto& t:g_ideaGoals) titles+=t+"; "; std::string pr="You are Sogeking, the mod maker of Poneglyph. Below is a READ-ONLY scan of a PC game folder"+std::string(g_fldR.web.empty()?"":" and notes found on the web about existing mods")+". Think of up to 3 NEW mod ideas that fit THIS game and differ from the ideas already listed ("+titles+"). For each give: a short name; what it does; how it could work here (use only the scan, never invent file names, addresses or offsets); feasibility (High, Medium or Low); the main risk. Do not suggest cheats for online or anti-cheat games. End with one line asking which idea the owner likes. Nothing is created yet.\n\nSCAN:\n"+g_fldR.rep.substr(0,2600)+(g_fldR.web.empty()?std::string():"\n\nWEB NOTES (existing mods):\n"+g_fldR.web.substr(0,1800));
            LoungeAppend("(Local AI is now thinking of more ideas from the scan"+std::string(g_fldR.web.empty()?"":" and the web notes")+"; they will appear in the chat.)\n\n"); SogAiAssist("thinking of mod ideas for a "+g_fldR.engine+" game from the folder scan and existing mods",pr,"(no AI ideas)"); }
        else LoungeAppend("(For extra ideas from the AI, turn on Helper: Local AI and run  scan game folder  again. The list above comes from the scan itself.)\n\n"); } }
static void SogFolderStart(const std::string& q,const std::string& low){
    if(g_sogBusy){ LoungeAppend("Sogeking is already running a job. Say  stop scan  to cancel it.\n\n"); return; }
    std::string arg; { size_t p=std::string::npos; size_t l=0; for(const char* k:{"folder","directory"}){ size_t f=low.find(k); if(f!=std::string::npos&&(p==std::string::npos||f<p)){ p=f; l=std::strlen(k); } } if(p!=std::string::npos){ arg=q.substr(p+l); size_t b=arg.find_first_not_of(" \t:\""); arg=b==std::string::npos?std::string():arg.substr(b); while(!arg.empty()&&(arg.back()==' '||arg.back()=='"')) arg.pop_back(); } }
    std::string dir; std::error_code ec; if(!arg.empty()&&fs::is_directory(fs::path(W(arg)),ec)) dir=arg; else if(!g_sogExe.empty()&&fs::exists(fs::path(W(g_sogExe)),ec)) dir=pathToUtf8(fs::path(W(g_sogExe)).parent_path());
    else { BROWSEINFOW bi{}; bi.hwndOwner=g_hwnd; bi.lpszTitle=L"Choose the game folder for Sogeking to scan (read-only)"; bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE; PIDLIST_ABSOLUTE pidl=SHBrowseForFolderW(&bi); if(!pidl){ LoungeAppend("No folder chosen. Nothing was scanned.\n\n"); return; } wchar_t p[MAX_PATH]; BOOL ok=SHGetPathFromIDListW(pidl,p); CoTaskMemFree(pidl); if(!ok){ LoungeAppend("That is not a normal folder. Nothing was scanned.\n\n"); return; } dir=pathToUtf8(fs::path(p)); }
    if(!Ask("Scan the whole game folder?","Sogeking will read every file name in:\n"+dir+"\nand the first lines of a few small settings files. It only reads: nothing is changed, copied or uploaded. It can take a long time on a big game. Continue?")){ LoungeAppend("Okay, nothing was scanned.\n\n"); return; }
    bool web=Ask("Search the internet for existing mods?","After the scan, Sogeking can search the web for existing mods of this game, to get ideas. Only the game's folder name is sent in the search; nothing from your files is sent. Search the internet?");
    g_sogBusy=true; g_fldCancel=false; SetStatus("Sogeking is scanning the game folder (this can take a while)..."); LoungeAppend("Sogeking: scanning "+dir+" now"+std::string(web?" (the web search follows the scan)":" (no internet search)")+". Say  stop scan  to cancel.\n\n");
    std::string hint=g_sogExe; HWND hw=g_hwnd; std::thread(SogFolderWorker,dir,web,hint,hw,(UINT)WM_APP_SOGF).detach(); }
static void SogPickIdea(const std::string& arg){
    if(g_fldR.ac){ LoungeAppend("Sogeking: this game's folder has anti-cheat or protection ("+g_fldR.acList+"). I do not make mods for it.\n\n"); return; }
    std::string goal; if(!arg.empty()&&std::isdigit((unsigned char)arg[0])){ size_t n=(size_t)std::atoi(arg.c_str()); if(n<1||n>g_ideaGoals.size()){ LoungeAppend("Sogeking: there is no idea "+arg+". "+(g_ideaGoals.empty()?std::string("Run  scan game folder  first."):"Choose 1 to "+std::to_string(g_ideaGoals.size())+", or say  use idea: <your own idea>.")+"\n\n"); return; } goal=g_ideaGoals[n-1]; } else goal=arg;
    if(goal.empty()){ LoungeAppend("Sogeking: say  use idea 2  or  use idea: <what the mod should do>.\n\n"); return; } if(goal.size()>200) goal.resize(200);
    std::string ex=!g_fldExe.empty()?g_fldExe:g_sogExe; std::error_code ec; if(ex.empty()||!fs::exists(fs::path(W(ex)),ec)){ LoungeAppend("Sogeking: I have no scanned game program yet. Say  scan game folder  (or  scan exe ) first.\n\n"); return; }
    std::string test=SogDeepTest(fs::path(W(ex)),goal); SetMain(PG_SOGEKING,test); if(g_page!=PG_SOGEKING) ShowPage(PG_SOGEKING); LoungeAppend("You chose: "+goal+"\n"+test+"\n");
    BrainLearn("what did the read-only test say for the mod idea "+goal+"?",test.substr(test.find("  Result: ")==std::string::npos?0:test.find("  Result: ")+2,120));
    if(Ask("Create this mod project?","Idea: "+goal+"\n\nThe read-only test is shown in the chat and on the Sogeking page. Create the mod project files now? (Nothing is compiled or installed into the game.)")){ ProjLog("idea",goal,"","owner approved this idea"); BrainLearn("what mod idea did the owner approve?","The owner approved the idea: "+goal+"."); LoungeAppend("Sogeking: Yes, creating it now.\n"); ModCreate(goal,fs::path(W(ex))); }
    else LoungeAppend("Sogeking: Okay, nothing was created. Pick another idea or say  use idea: <your own idea>.\n\n"); }
// ---- offline code analysis (no AI needed): structure, balance, order of declarations, comment traps and mod-specific risks
static std::string CodeAnalyze(const std::string& text,const std::string& langIn){
    std::string lang=pg::toLower(langIn); bool py=lang=="python"||lang=="py", lua=lang=="lua", hashc=py||lang=="ruby"||lang=="shell"||lang=="bash"||lang=="sh"||lang=="powershell"||lang=="perl"||lang=="yaml"||lang=="toml"||lang=="makefile";
    bool clike=!(py||lua||hashc||lang=="sql"||lang=="html"||lang=="xml"||lang=="json"||lang=="asm"||lang=="batch"||lang=="markdown"); if(lang.empty()) clike=true;
    std::string san=text; std::vector<std::string> warn; size_t n=san.size(); int line=1; int lines=1; for(char c:text) if(c=='\n') lines++;
    struct Br{ char c; int ln; }; std::vector<Br> st; std::vector<int> depthAtLine(lines+2,0); int fdepth=0, typeDepth=0; std::vector<char> isFn;   // isFn: per open brace, 1 if it opens a function body
    struct Fn{ std::string name; int defLine,endLine; }; std::vector<Fn> fns; std::vector<int> fnIdx; std::string head; int headLine=1;
    int swallow=0; std::vector<int> swl; int mism=0; size_t i=0; auto lineComment=[&](size_t k){ if(hashc) return text[k]=='#'; if(lua) return text[k]=='-'&&k+1<n&&text[k+1]=='-'; return text[k]=='/'&&k+1<n&&text[k+1]=='/'; };
    while(i<n){ char c=text[i]; if(c=='\n'){ line++; if(line<(int)depthAtLine.size()) depthAtLine[line]=fdepth; i++; continue; }
        if(lineComment(i)){ size_t e=text.find('\n',i); if(e==std::string::npos) e=n; std::string cm=text.substr(i,e-i); if(clike&&!py&&(cm.find('}')!=std::string::npos||cm.find(");")!=std::string::npos)){ swallow++; if(swl.size()<8) swl.push_back(line); } for(size_t k=i;k<e;k++) san[k]=' '; i=e; continue; }
        if(clike&&c=='/'&&i+1<n&&text[i+1]=='*'){ size_t e=text.find("*/",i+2); e=e==std::string::npos?n:e+2; for(size_t k=i;k<e;k++){ if(text[k]=='\n'){ line++; if(line<(int)depthAtLine.size()) depthAtLine[line]=fdepth; } else san[k]=' '; } i=e; continue; }
        if(clike&&c=='"'&&i>0&&text[i-1]=='R'){ size_t o=text.find('(',i+1); if(o!=std::string::npos&&o-i<=17){ std::string cl=")"+text.substr(i+1,o-i-1)+"\""; size_t e=text.find(cl,o); e=e==std::string::npos?n:e+cl.size(); for(size_t k=i;k<e;k++){ if(text[k]=='\n'){ line++; if(line<(int)depthAtLine.size()) depthAtLine[line]=fdepth; } else san[k]=' '; } i=e; continue; } }
        if(c=='"'||c=='\''||(py&&false)){ size_t k=i+1; while(k<n&&text[k]!=c&&text[k]!='\n'){ if(text[k]=='\\'&&k+1<n) k++; k++; } for(size_t j=i+1;j<k&&j<n;j++) if(text[j]!='\n') san[j]=' '; i=k<n&&text[k]==c?k+1:k; continue; }
        if((c=='('||c=='['||c==')'||c==']')&&fdepth==0) head+=c;
        if(c=='('||c=='['||c=='{'){ char kind=0; if(c=='{'&&clike&&!py){ std::string h=head; size_t b=h.find_first_not_of(" \t\r\n;}"); h=b==std::string::npos?std::string():h.substr(b); std::string w; for(char ch:h){ if(std::isalnum((unsigned char)ch)||ch=='_') w+=ch; else break; } bool kw=(w=="if"||w=="for"||w=="while"||w=="switch"||w=="else"||w=="struct"||w=="class"||w=="namespace"||w=="enum"||w=="union"||w=="do"||w=="try"||w=="catch"||w=="extern"||w=="return"); size_t pa=h.find('('); if(!kw&&pa!=std::string::npos&&h.find(')')!=std::string::npos&&h.find('=')==std::string::npos&&fdepth==0&&typeDepth==0){ size_t e=pa; while(e>0&&h[e-1]==' ') e--; size_t s0=e; while(s0>0&&(std::isalnum((unsigned char)h[s0-1])||h[s0-1]=='_'||h[s0-1]==':'||h[s0-1]=='~')) s0--; std::string nm=h.substr(s0,e-s0); if(!nm.empty()){ kind=1; fns.push_back({nm,line,line}); fnIdx.push_back((int)fns.size()-1); } } else if(w=="namespace"||w=="extern") kind=2; else if(w=="struct"||w=="class"||w=="union") kind=3; }
            st.push_back({c,line}); isFn.push_back(kind); if(kind==1) fdepth++; else if(kind==3) typeDepth++; else if(kind!=2&&fdepth>0) fdepth++; if(c=='{') { head.clear(); } i++; continue; }
        if(c==')'||c==']'||c=='}'){ char want=c==')'?'(':c==']'?'[':'{'; if(st.empty()||st.back().c!=want){ if(mism++<3) warn.push_back("A '"+std::string(1,c)+"' on line "+std::to_string(line)+" has no matching opener"+(st.empty()?std::string():" (the last open one is '"+std::string(1,st.back().c)+"' from line "+std::to_string(st.back().ln)+")")); } else { char k=isFn.back(); isFn.pop_back(); st.pop_back(); if(k==1){ fdepth--; if(!fnIdx.empty()){ fns[(size_t)fnIdx.back()].endLine=line; fnIdx.pop_back(); } } else if(k==3) typeDepth--; else if(k!=2&&fdepth>0) fdepth--; if(c=='}') head.clear(); } i++; continue; }
        if(c==';'){ head.clear(); } else if(fdepth==0) { head+=c; if(head.size()>600) head.erase(0,300); } (void)headLine; i++; }
    for(auto& b:st) if(warn.size()<8) warn.push_back("'"+std::string(1,b.c)+"' opened on line "+std::to_string(b.ln)+" is never closed");
    std::vector<std::string> L; { std::istringstream is(san); std::string l; while(std::getline(is,l)) L.push_back(l); }
    std::string o="CODE ANALYSIS (offline, nothing was run or changed)\n  Language: "+(langIn.empty()?std::string("(not set)"):langIn)+"   Lines: "+std::to_string(lines)+"   Characters: "+std::to_string(text.size())+"\n";
    if(py){ int def=0,cls=0,tabs=0,sp=0; std::string ls; std::istringstream is(text); std::string l; int ln=0; while(std::getline(is,l)){ ln++; size_t b=l.find_first_not_of(" \t"); if(b==std::string::npos) continue; if(l[0]=='\t') tabs++; else if(l[0]==' ') sp++; if(l.compare(b,4,"def ")==0){ def++; if(def<=20) ls+="    line "+std::to_string(ln)+": "+l.substr(b,l.find('(',b)==std::string::npos?60:l.find('(',b)-b)+"\n"; } if(l.compare(b,6,"class ")==0){ cls++; } } o+="  Structure: "+std::to_string(def)+" function(s), "+std::to_string(cls)+" class(es)\n"+ls; if(tabs&&sp) warn.push_back("Tabs and spaces are both used for indentation ("+std::to_string(tabs)+" and "+std::to_string(sp)+" lines): Python may refuse to run it"); }
    else if(clike||lua){ o+="  Structure: "+std::to_string(fns.size())+" function(s) found\n"; for(size_t k=0;k<fns.size()&&k<25;k++) o+="    "+fns[k].name+"  (lines "+std::to_string(fns[k].defLine)+"-"+std::to_string(fns[k].endLine)+")\n"; if(fns.size()>25) o+="    ... and "+std::to_string(fns.size()-25)+" more\n";
        if(lua){ std::string ls; std::istringstream is(san); std::string l; int ln=0,k=0; while(std::getline(is,l)){ ln++; size_t b=l.find("function "); if(b!=std::string::npos&&k++<20) ls+="    line "+std::to_string(ln)+": "+l.substr(b,60)+"\n"; } o+="  Lua functions: "+std::to_string(k)+"\n"+ls; } }
    if(clike&&!lua){ int shown=0; for(auto& f:fns){ if(f.name.size()<3||f.name.find("::")!=std::string::npos||shown>=6) continue; const std::string nm=f.name; int same=0; for(auto& g:fns) if(g.name==nm) same++; if(same>1) continue; bool proto=false; int first=0;
            for(int ln=1;ln<f.defLine&&ln<=(int)L.size()&&!first&&!proto;ln++){ const std::string& s=L[(size_t)ln-1]; size_t p=0;
                while((p=s.find(nm,p))!=std::string::npos){ bool lb=p==0||!(std::isalnum((unsigned char)s[p-1])||s[p-1]=='_'||s[p-1]=='.'||s[p-1]=='>'); size_t q=p+nm.size(); bool rb=q<s.size()&&s[q]=='(';
                    if(lb&&rb){ int dep=ln<(int)depthAtLine.size()?depthAtLine[(size_t)ln]:0; if(dep==0&&s.find(';',q)!=std::string::npos&&s.find('{')==std::string::npos){ proto=true; break; } if(dep>0||(s.find('{')!=std::string::npos&&s.find('{')<p)){ first=ln; break; } } p=q; } }
            if(first){ warn.push_back("'"+nm+"' is used on line "+std::to_string(first)+" but defined on line "+std::to_string(f.defLine)+" with no earlier declaration (possible 'not declared' error on a strict compiler)"); shown++; } } }
    if(swallow) { std::string s; for(int v:swl) s+=std::to_string(v)+" "; warn.push_back(std::to_string(swallow)+" '//' comment line(s) contain '}' or ');' (lines "+s+"): if code follows that comment on the same line, the comment swallows it"); }
    // risks, mainly for game mods (C and C++)
    auto cnt=[&](const char* k){ int c=0; for(auto& l:L){ size_t p=0; while((p=l.find(k,p))!=std::string::npos){ c++; p+=std::strlen(k); } } return c; };
    std::vector<std::string> risk; if(clike&&!lua){
        int vp=cnt("VirtualProtect"); if(vp&&vp%2) risk.push_back("VirtualProtect is called "+std::to_string(vp)+" time(s) (odd): make sure every protection change is restored");
        if(cnt("WriteProcessMemory")) risk.push_back("WriteProcessMemory is used: a mod that runs inside the game does not need it (write directly after VirtualProtect)");
        for(auto& f:fns) if(f.name=="DllMain"){ std::string body; for(int ln=f.defLine;ln<=f.endLine&&ln<=(int)L.size();ln++) body+=L[(size_t)ln-1]+"\n"; for(const char* bad:{"LoadLibrary","WaitForSingleObject","Sleep(","MessageBox","printf(","new ","fopen","ifstream","std::thread"}) if(body.find(bad)!=std::string::npos) risk.push_back(std::string("DllMain (lines ")+std::to_string(f.defLine)+"-"+std::to_string(f.endLine)+") uses '"+bad+"': under the loader lock this can deadlock. Only start a thread (CreateThread) there"); }
        if((cnt("while(true)")+cnt("while (true)")+cnt("while(1)")+cnt("for(;;)"))>0&&cnt("Sleep(")==0) risk.push_back("A endless loop has no Sleep(): it would use a full CPU core");
        int hex=0; for(auto& l:L){ size_t p=0; while((p=l.find("0x",p))!=std::string::npos){ size_t q=p+2; while(q<l.size()&&std::isxdigit((unsigned char)l[q])) q++; if(q-p-2>=6) hex++; p=q; } } if(hex) risk.push_back(std::to_string(hex)+" fixed address constant(s): game addresses move between versions; find them with a pattern scan and verify before writing");
        for(const char* u:{"strcpy(","sprintf(","gets(","system("}) if(cnt(u)) risk.push_back(std::string("'")+u+"' is used: unsafe or dangerous; use a bounded version"); }
    if(py||hashc){ for(const char* u:{"eval(","exec(","os.system(","shell=True"}) if(cnt(u)) risk.push_back(std::string("'")+u+"' is used: it runs text as commands; avoid it with untrusted input"); }
    { int todo=cnt("TODO")+cnt("FIXME"); if(todo) risk.push_back(std::to_string(todo)+" TODO or FIXME note(s) left in the code"); }
    o+="\nPROBLEMS THAT WOULD STOP A BUILD OR RUN\n"; if(warn.empty()) o+="  none found by the offline checks (balance of ( [ {, order of declarations, comment traps)\n"; else for(auto& w:warn) o+="  - "+w+"\n";
    o+="\nRISKS AND ADVICE\n"; if(risk.empty()) o+="  none found by the offline checks\n"; else for(auto& r:risk) o+="  - "+r+"\n";
    o+="\nThese checks are heuristics: they read the text, they do not compile or run it. For the logic itself type  review code  (the AI helper reads it with the Brain's notes), and test for real with Run Code or Compile Mod.\n"; return o; }
// ---- real test: install the compiled mod next to the game (with a backup), start the game, watch it while you play, learn the outcome
struct ModTestMsg { int stage=1; bool crashed=false,clean=false,loaded=false; std::string text,summary; };
static std::atomic<bool> g_testBusy(false), g_testCancel(false); static std::vector<std::pair<std::string,std::string>> g_testFiles; static std::string g_testLog;
static std::string ExitMeaning(unsigned long c){ switch(c){ case 0: return "normal exit"; case 0xC0000005: return "access violation (the game or the mod read or wrote memory it must not)"; case 0xC0000409: return "stack buffer overrun or fast-fail"; case 0xC0000374: return "heap corruption"; case 0xC000001D: return "illegal instruction (a patch landed in the middle of an instruction, or in data)"; case 0xC00000FD: return "stack overflow"; case 0xC0000094: return "integer divide by zero"; case 0xC0000096: return "privileged instruction"; case 0xC0000142: return "a DLL failed to initialise (often a 32-bit and 64-bit mix-up)"; case 0xC000007B: return "bad image format (32-bit and 64-bit mix-up)"; case 0x40010004: return "stopped by the user or the system"; default: return c>=0xC0000000?"a Windows crash code":"the game's own exit code"; } }
static std::string TailOf(const fs::path& f,int lines){ std::ifstream in(f,std::ios::binary); if(!in) return std::string(); std::string all((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>()); if(all.size()>20000) all.erase(0,all.size()-20000); std::vector<std::string> v; std::istringstream is(all); std::string l; while(std::getline(is,l)){ while(!l.empty()&&(l.back()=='\r')) l.pop_back(); if(!l.empty()) v.push_back(l); } std::string o; size_t b=v.size()>(size_t)lines?v.size()-(size_t)lines:0; for(size_t i=b;i<v.size();i++) o+="    "+v[i].substr(0,200)+"\n"; return o; }
static void SogRemoveTestMod(){ std::error_code ec; for(auto& f:g_testFiles){ fs::path ip(W(f.first)); fs::remove(ip,ec); if(!f.second.empty()) fs::rename(fs::path(W(f.second)),ip,ec); } g_testFiles.clear(); }
static void SogTestWorker(uintptr_t hproc,std::string gdir,std::string exeName,std::string nm,HWND hw,UINT msg){
    HANDLE hp=(HANDLE)hproc; DWORD t0=GetTickCount(); bool sent=false; bool cancelled=false; fs::path logp=fs::path(W(gdir))/W(nm+".ini.log");
    for(;;){ DWORD w=WaitForSingleObject(hp,1000); if(w==WAIT_OBJECT_0) break; if(g_testCancel){ cancelled=true; break; }
        if(!sent&&GetTickCount()-t0>=60000){ sent=true; ModTestMsg* m=new ModTestMsg; m->stage=1; std::string lg=TailOf(logp,6); m->loaded=lg.find("mod loaded")!=std::string::npos; m->text="TEST: the game is still running after 60 seconds.\n  Mod log: "+(lg.empty()?std::string("(nothing written yet: the loader may not have loaded the .asi)\n"):"\n"+lg)+"  Keep playing and try what the mod changes. I keep watching until the game closes (say  stop test  to stop watching)."; PostMessageW(hw,msg,0,(LPARAM)m); } }
    DWORD code=STILL_ACTIVE; GetExitCodeProcess(hp,&code); CloseHandle(hp); unsigned secs=(GetTickCount()-t0)/1000; ModTestMsg* m=new ModTestMsg; m->stage=2;
    std::string lg=TailOf(logp,12); m->loaded=lg.find("mod loaded")!=std::string::npos; bool crash=!cancelled&&code>=0xC0000000UL; m->crashed=crash; m->clean=!cancelled&&code==0;
    char cb[24]; std::snprintf(cb,sizeof cb,"0x%08lX",(unsigned long)code);
    std::string t="TEST RESULT for "+nm+" in "+exeName+"\n  Watched for: "+std::to_string(secs)+" seconds\n  How it ended: "+(cancelled?std::string("I stopped watching; the game was left running"):std::string("exit code ")+cb+" - "+ExitMeaning(code))+"\n  Mod loaded by the game: "+(m->loaded?"yes (the mod's log says so)":"NOT confirmed (no 'mod loaded' line in the log)")+"\n  Mod log (last lines):\n"+(lg.empty()?std::string("    (no log file)\n"):lg);
    if(crash){ std::string out,err; DWORD c2=0; if(RunCapture(L"wevtutil qe Application \"/q:*[System[Provider[@Name='Application Error']]]\" /c:4 /rd:true /f:text",W(gdir),20000,false,out,c2,err)){ std::string low=pg::toLower(out),key=pg::toLower("Faulting application name: "+exeName); size_t p=low.find(key); if(p!=std::string::npos){ std::string ev; std::istringstream is(out.substr(p)); std::string l; int k=0; while(std::getline(is,l)&&k<9){ if(l.find("Faulting")!=std::string::npos||l.find("Exception code")!=std::string::npos||l.find("Fault offset")!=std::string::npos){ while(!l.empty()&&(l.back()=='\r'||l.back()==' ')) l.pop_back(); size_t b=l.find_first_not_of(" \t"); ev+="    "+(b==std::string::npos?l:l.substr(b))+"\n"; } k++; } t+="  Windows crash record:\n"+ev; } } }
    t+=cancelled?"":crash?"\nLEARNING: this is a failed run. If the crash record names "+nm+".asi as the faulting module, the mod caused it; if it names the game, the patch hit the wrong place.\n":m->clean?(m->loaded?"\nLEARNING: the mod loaded and the game closed normally.\n":"\nLEARNING: the game ran and closed normally, but the mod did not confirm loading: check the loader and the file names.\n"):"\nLEARNING: the game ended with a non-zero exit code; some games do that normally, so compare with a run without the mod.\n";
    m->text=t; m->summary=std::string(cancelled?"watching stopped":crash?"crashed with "+std::string(cb)+" ("+ExitMeaning(code)+")":m->clean?"closed normally":"ended with exit code "+std::string(cb))+" after "+std::to_string(secs)+" seconds; mod loaded: "+(m->loaded?"yes":"not confirmed"); PostMessageW(hw,msg,0,(LPARAM)m); }
static void SogTestDone(ModTestMsg* m){
    if(!m) return; std::string nm=g_modName;
    if(m->stage==1){ LoungeAppend("Sogeking: "+m->text+"\n\n"); BrainLearn("did the test mod "+nm+" survive 60 seconds in the game?","The game ran 60 seconds with the mod; mod loaded: "+std::string(m->loaded?"yes":"not confirmed")+"."); delete m; return; }
    g_testBusy=false; SetStatus("Ready"); std::string t=m->text, sum=m->summary; bool crashed=m->crashed; delete m;
    SetMain(PG_SOGEKING,t); if(g_page!=PG_SOGEKING) ShowPage(PG_SOGEKING); LoungeAppend("Sogeking: "+t+"\n");
    BrainLearn("what happened when the mod "+nm+" was tested in the real game?","Test: "+sum+"."); if(crashed) BrainLearn("why did the test mod "+nm+" crash the game?","It crashed: "+sum+". The crash record decides if the mod or a wrong patch spot caused it.");
    if(crashed||sum.find("not confirmed")!=std::string::npos){ std::string src; { std::ifstream in(fs::path(W(g_modDir))/"mod.cpp",std::ios::binary); std::string a((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>()); src=a.substr(0,5000); }
        SogAiAssist("explaining the failed test run and proposing a fix",std::string("A game mod was tested in the real game and the result was bad. TEST REPORT:\n")+t.substr(0,2200)+"\n\nTHE MOD SOURCE (mod.cpp, start):\n"+src+"\n\nMethod: 1) say what the report proves and what it does not; 2) list the most likely causes, most likely first; 3) give the smallest fix, as the corrected mod.cpp in one code block; never invent addresses.","(no AI help)",true); }
    if(Ask("Remove the test mod?","The test copy of the mod is in the game folder. Remove it now and put back any file it replaced? (Choose No to keep it installed.)")){ SogRemoveTestMod(); LoungeAppend("Sogeking: the test mod was removed from the game folder and the original files were put back.\n\n"); } else LoungeAppend("Sogeking: the test mod stays installed. Say  remove test mod  when you want it gone.\n\n"); }
static void SogTestMod(){
    if(g_sogBusy||g_testBusy){ LoungeAppend("Sogeking is busy with another job or a test is already running.\n\n"); return; }
    if(g_modDir.empty()||g_modName.empty()){ LoungeAppend("Sogeking: there is no mod yet. Create one first (say  create a mod ), then Compile Mod.\n\n"); return; }
    fs::path dir=fs::path(W(g_modDir)); std::error_code ec; fs::path asi=dir/W(g_modName+".asi"), ini=dir/W(g_modName+".ini"); if(!fs::exists(asi,ec)){ LoungeAppend("Sogeking: "+g_modName+".asi is not built yet. Press Compile Mod first (it asks before it builds).\n\n"); return; }
    if(g_sogExe.empty()||!fs::exists(fs::path(W(g_sogExe)),ec)){ LoungeAppend("Sogeking: I do not know the game program. Say  scan exe  first.\n\n"); return; }
    if(g_fldR.ac&&g_fldExe==g_sogExe){ LoungeAppend("Sogeking: this game has anti-cheat ("+g_fldR.acList+"). I will not test a mod in it.\n\n"); return; }
    if(g_running||g_mon.on){ LoungeAppend("A game is already running. Close it first.\n\n"); return; }
    fs::path exe=fs::path(W(g_sogExe)), gdir=exe.parent_path(); std::string loader=g_sogProxy.empty()?std::string("dinput8.dll"):g_sogProxy;
    if(!fs::exists(gdir/W(loader),ec)){ LoungeAppend("Sogeking: the game folder has no ASI loader ("+loader+"), so the game would never load "+g_modName+".asi and the test would prove nothing. Put an ASI loader of the same architecture ("+g_sogArch+") in the game folder first, then say  test mod  again.\n\n"); return; }
    if(!Ask("Test the mod in the real game?","Sogeking will:\n1) copy "+g_modName+".asi and "+g_modName+".ini into the game folder "+pathToUtf8(gdir)+" (anything it would replace is kept as .pg_bak),\n2) start "+pathToUtf8(exe.filename())+",\n3) watch it while you play (running, exit code, crash record, the mod's log),\n4) then ask whether to remove the mod again.\nIt cannot press keys or see the screen: you play and try the change. Continue?")){ LoungeAppend("Okay, no test was run.\n\n"); return; }
    g_testFiles.clear(); for(const fs::path& src:{asi,ini}){ if(!fs::exists(src,ec)) continue; fs::path dst=gdir/src.filename(); std::string bak; if(fs::exists(dst,ec)){ fs::path b=dst; b+=L".pg_bak"; fs::remove(b,ec); fs::rename(dst,b,ec); if(ec){ LoungeAppend("Sogeking: I could not make a safety copy of "+pathToUtf8(dst.filename())+" (is it read-only?). Nothing was installed.\n\n"); SogRemoveTestMod(); return; } bak=pathToUtf8(b); } fs::copy_file(src,dst,fs::copy_options::overwrite_existing,ec); if(ec){ LoungeAppend("Sogeking: I could not copy "+pathToUtf8(src.filename())+" into the game folder (Windows says: "+ec.message()+"). If the game is in Program Files, run Poneglyph as administrator or move the game. Nothing else was changed.\n\n"); if(!bak.empty()){ fs::rename(fs::path(W(bak)),dst,ec); } SogRemoveTestMod(); return; } g_testFiles.push_back({pathToUtf8(dst),bak}); }
    { fs::path lg=gdir/W(g_modName+".ini.log"); fs::remove(lg,ec); }
    std::wstring cmd=L"\""+exe.wstring()+L"\""; STARTUPINFOW si{}; si.cb=sizeof si; PROCESS_INFORMATION pi{}; std::wstring cwd=gdir.wstring();
    if(!CreateProcessW(exe.c_str(),&cmd[0],nullptr,nullptr,FALSE,0,nullptr,cwd.c_str(),&si,&pi)){ DWORD e=GetLastError(); SogRemoveTestMod(); LoungeAppend("Sogeking: Windows could not start the game (error "+std::to_string(e)+"). Some editions must be started through Steam. The test mod was removed again; nothing was changed.\n\n"); BrainLearn("could Sogeking start the game to test the mod?","No: Windows error "+std::to_string(e)+" when starting the game program directly."); return; }
    CloseHandle(pi.hThread); g_testBusy=true; g_testCancel=false; SetStatus("Sogeking is watching the test run..."); LoungeAppend("Sogeking: the game is starting with "+g_modName+".asi installed. Play, and try what the mod changes. I watch it and report here. (stop test = stop watching, remove test mod = take the mod out)\n\n");
    BrainLearn("did Sogeking install and start the test mod "+g_modName+"?","Yes: copied to the game folder and the game was started for a real test.");
    std::thread(SogTestWorker,(uintptr_t)pi.hProcess,pathToUtf8(gdir),pathToUtf8(exe.filename()),g_modName,g_hwnd,(UINT)WM_APP_SOGT).detach(); }
static bool SogNaturalMod(const std::string& q,const std::string& low){
    static const char* qw[]={"what","which","how","why","who","when","where","is ","does ","do ","are ","list ","show ","explain ","tell "}; for(const char* w:qw) if(low.rfind(w,0)==0) return false;
    size_t pos=0; bool want=false;
    auto skip=[&](const char* w)->bool{ size_t n=std::strlen(w); if(low.compare(pos,n,w)!=0) return false; size_t e=pos+n; if(e<low.size()&&low[e]!=' '&&low[e]!=','&&low[e]!='?'&&low[e]!='.'&&low[e]!='!') return false; pos=e; while(pos<low.size()&&(low[pos]==' '||low[pos]==',')) pos++; return true; };
    static const char* pre[]={"hey","hi","hello","okay","ok","please","sogeking","poneglyph","can you","could you","would you","will you","can sogeking","could sogeking","go ahead and","help me to","help me","lets","let's","let us","now","just"}; static const char* wnt[]={"i want you to","i need you to","i would like to","i'd like to","i want to","i need to","i want","i need"};
    for(bool again=true;again;){ again=false; for(const char* w:pre) if(skip(w)) again=true; for(const char* w:wnt) if(skip(w)){ want=true; again=true; } }
    static const char* vb[]={"create","make","build","generate","write","develop","design","code","craft","produce","give me","start"}; bool verb=false; for(const char* w:vb) if(skip(w)){ verb=true; break; }
    if(!verb&&!want) return false;
    static const char* fl[]={"me","us","a","an","the","some","new","another","one","brand new"}; for(bool again=true;again;){ again=false; for(const char* w:fl) if(skip(w)) again=true; }
    bool modw=false; static const char* mw[]={"mods","mod","add-ons","addons","add-on","addon"}; for(const char* w:mw) if(skip(w)){ modw=true; break; }
    if(!modw) return false;
    std::string rest=pos<q.size()?q.substr(pos):std::string(); auto trim=[](std::string& t){ size_t b=t.find_first_not_of(" \t:,-"); t=b==std::string::npos?std::string():t.substr(b); while(!t.empty()&&(t.back()==' '||t.back()=='?'||t.back()=='.'||t.back()=='!'||t.back()==',')) t.pop_back(); };
    bool question=!q.empty()&&q.find_last_not_of(" \t")!=std::string::npos&&q[q.find_last_not_of(" \t")]=='?'; trim(rest);
    for(bool again=true;again;){ again=false; std::string lr=pg::toLower(rest); static const char* st[]={"for me ","for us ","please ","now "}; for(const char* w:st){ size_t n=std::strlen(w); if(lr.compare(0,n,w)==0){ rest=rest.substr(n); trim(rest); again=true; break; } } std::string e=pg::toLower(rest); if(e=="for me"||e=="for us"||e=="please"||e=="now"){ rest.clear(); again=false; } }
    std::string goal, target, lr=pg::toLower(rest);
    auto after=[&](std::string t){ std::string l=pg::toLower(t); static const char* g0[]={"that ","which ","to ","who ","called "}; for(const char* w:g0){ size_t n=std::strlen(w); if(l.compare(0,n,w)==0){ t=t.substr(n); break; } } trim(t); return t; };
    if(lr.compare(0,4,"for ")==0){ std::string t=rest.substr(4); std::string tl=pg::toLower(t); size_t d=std::string::npos, dl=0; static const char* dm[]={" that "," which "," to "," so "," with "," where "," and it "," :"}; for(const char* w:dm){ size_t k=tl.find(w); if(k!=std::string::npos&&k<d){ d=k; dl=std::strlen(w); } } size_t cc=t.find(':'); if(cc!=std::string::npos&&cc<d){ d=cc; dl=1; }
        if(d==std::string::npos) target=t; else { target=t.substr(0,d); goal=after(t.substr(d+(t[d]==' '?1:0))); if(t[d]==' '&&dl>1) { /* delimiter word kept for context */ } } }
    else { goal=after(rest); std::string gl=pg::toLower(goal); size_t f=gl.rfind(" for "); if(f!=std::string::npos){ std::string tg=goal.substr(f+5); std::string tgl=pg::toLower(tg); bool known=tgl.find(".exe")!=std::string::npos||(!g_sogExe.empty()&&tgl.find(pg::toLower(pathToUtf8(fs::path(W(g_sogExe)).stem())))!=std::string::npos); if(known){ target=tg; goal=goal.substr(0,f); } } }
    trim(target); trim(goal);
    fs::path exe; std::error_code ec; bool named=false;
    if(!target.empty()){ std::string tl=pg::toLower(target); size_t xe=tl.find(".exe"); if(xe!=std::string::npos){ named=true; std::string full=target.substr(0,xe+4); fs::path t(W(full)); if(t.is_absolute()&&fs::exists(t,ec)) exe=t; else { size_t sp=full.find_last_of(" \\/"); std::string nm=pg::toLower(sp==std::string::npos?full:full.substr(sp+1)); if(!g_sogExe.empty()&&pg::toLower(pathToUtf8(fs::path(W(g_sogExe)).filename()))==nm) exe=fs::path(W(g_sogExe)); else if(haveExe()&&pg::toLower(pathToUtf8(g_prof[g_cur].exe.filename()))==nm) exe=g_prof[g_cur].exe; } } else if(!g_sogExe.empty()) exe=fs::path(W(g_sogExe)); }
    else if(!g_sogExe.empty()) exe=fs::path(W(g_sogExe));
    (void)named; LoungeAppend("You: "+q+"\n");
    if(goal.empty()){
        std::string sc=g_sogExe.empty()?std::string("No game is scanned yet."):"Scanned game: "+pathToUtf8(fs::path(W(g_sogExe)).filename())+".";
        if(question){ LoungeAppend("Sogeking: Yes. I make mods for any PC game"+(target.empty()?std::string():" (including "+target+")")+", not only FINAL FANTASY XIII. Say what it should do, for example:\n  create a mod that raises the camera distance for game.exe\nI scan the game's .exe first (read-only), write a safe starter project (mod.cpp, .ini, README) in the Mods folder and, with Helper: Local AI on, propose the full code. Compile Mod and Package Mod come after and each asks first. "+sc+"\n\n"); return true; }
        LoungeAppend("Sogeking: Yes, let's make it. What should the mod do? Write it in one sentence, for example:\n  create a mod that raises the camera distance\n"+(exe.empty()?std::string("I will open the game picker now so I can scan the game's .exe (read-only)."):sc+" I will use it.")+"\n\n"); if(exe.empty()) SogPickExe(); return true; }
    if(exe.empty()){ g_modPending=goal; LoungeAppend("Sogeking: Yes. I need the game's program first, so I can scan it (read-only). Pick the game .exe in the window that opens; I will then create this mod: "+goal+"\n\n"); SogPickExe(); return true; }
    LoungeAppend("Sogeking: Yes, making it now for "+pathToUtf8(exe.filename())+": "+goal+"\n"); ModCreate(goal,exe); return true; }
static bool SogModCmd(const std::string& q,const std::string& low){
    if((low.rfind("create mod",0)==0||low.rfind("make mod",0)==0||low.rfind("generate mod",0)==0)&&q.find(':')!=std::string::npos){ size_t c=q.find(':'); std::string rest=c==std::string::npos?std::string():q.substr(c+1); size_t b=rest.find_first_not_of(' '); rest=b==std::string::npos?std::string():rest.substr(b);
        std::string lr=pg::toLower(rest); size_t f=lr.rfind(" for "); std::string goal=f==std::string::npos?rest:rest.substr(0,f), target=f==std::string::npos?std::string():rest.substr(f+5); while(!target.empty()&&target.back()==' ') target.pop_back();
        LoungeAppend("You: "+q+"\n"); if(goal.empty()){ LoungeAppend("Say what the mod should do: create mod: <goal> for <game.exe>\n\n"); return true; }
        fs::path exe; std::error_code ec; if(!target.empty()){ fs::path t(W(target)); if(t.is_absolute()&&fs::exists(t,ec)) exe=t; else { std::string tl=pg::toLower(target); if(!g_sogExe.empty()&&pg::toLower(pathToUtf8(fs::path(W(g_sogExe)).filename()))==tl) exe=fs::path(W(g_sogExe)); else if(haveExe()&&pg::toLower(pathToUtf8(g_prof[g_cur].exe.filename()))==tl) exe=g_prof[g_cur].exe; } } else if(!g_sogExe.empty()) exe=fs::path(W(g_sogExe));
        if(exe.empty()){ LoungeAppend("I do not know where "+(target.empty()?std::string("that game"):target)+" is. Press Scan Game .exe on the Sogeking page and pick it (or give the full path: create mod: <goal> for C:\\Games\\X\\game.exe).\n\n"); return true; }
        ModCreate(goal,exe); return true; }
    if(low.rfind("scan exe",0)==0||low.rfind("scan game exe",0)==0){ size_t sp=low.find("exe"); std::string a=q.substr(sp+3); size_t b=a.find_first_not_of(' '); a=b==std::string::npos?std::string():a.substr(b); LoungeAppend("You: "+q+"\n"); if(a.empty()){ SogPickExe(); LoungeAppend("Scan shown on the Sogeking page.\n\n"); return true; } std::string rep; bool ok=SogScanFile(fs::path(W(a)),rep); SetMain(PG_SOGEKING,rep); if(ok) SogAiAssist("reviewing the scan and proposing mods","Here is a scan of a PC game program. Propose the three most useful and safe mods for it. For each: what it does, how to find the target (never invent addresses) and one risk. Be concise.\n"+rep.substr(0,1800),"(no AI review)"); LoungeAppend(ok?"Scanned. The full result is on the Sogeking page; the key facts:\n"+rep.substr(0,900)+"\n\n":rep+"\n\n"); return true; }
    if(low=="compile mod"||low=="build mod"){ LoungeAppend("You: "+q+"\n"); ModCompile(); return true; }
    if(low=="package mod"||low=="zip mod"){ LoungeAppend("You: "+q+"\n"); ModPackage(); return true; }
    { bool fold=(low.rfind("scan",0)==0||low.rfind("analy",0)==0||low.rfind("study",0)==0||low.rfind("explore",0)==0)&&(low.find("folder")!=std::string::npos||low.find("directory")!=std::string::npos||low.find("whole game")!=std::string::npos||low.find("game files")!=std::string::npos||low.find("all files")!=std::string::npos); if(fold){ LoungeAppend("You: "+q+"\n"); SogFolderStart(q,low); return true; } }
    if(low=="stop scan"||low=="cancel scan"||low=="stop folder scan"){ LoungeAppend("You: "+q+"\n"); if(g_sogBusy){ g_fldCancel=true; LoungeAppend("Stopping the folder scan...\n\n"); } else LoungeAppend("No scan is running.\n\n"); return true; }
    if(low=="ideas"||low=="show ideas"||low=="mod ideas"||low=="show mod ideas"){ LoungeAppend("You: "+q+"\n"); LoungeAppend(g_fldR.ac?std::string("Sogeking: anti-cheat was found in the scanned folder ("+g_fldR.acList+"), so I suggest nothing for it.\n\n"):g_ideas.empty()?std::string("Sogeking: I have no ideas yet. Say  scan game folder  and I will scan the whole folder first.\n\n"):"Sogeking: ideas from the last folder scan (nothing is created until you choose and confirm):\n"+SogIdeaText()+"Say  use idea 2  or  use idea: <your own idea>.\n\n"); return true; }
    if(low=="no idea"||low=="no ideas"||low=="reject ideas"||low=="none of them"){ LoungeAppend("You: "+q+"\n"); LoungeAppend("Sogeking: Okay, nothing was created. Say  use idea: <what the mod should do>  whenever you have one, or  scan game folder  to start again.\n\n"); return true; }
    { const char* ik[]={"use idea","i like idea","like idea","go with idea","choose idea","pick idea","idea"}; for(const char* k:ik){ size_t n=std::strlen(k); if(low.compare(0,n,k)==0&&(low.size()==n||low[n]==' '||low[n]==':'||low[n]=='#')){ std::string a=q.substr(n); size_t b=a.find_first_not_of(" :#"); a=b==std::string::npos?std::string():a.substr(b); while(!a.empty()&&(a.back()==' '||a.back()=='.')) a.pop_back(); if(std::strcmp(k,"idea")==0&&(a.empty()||!std::isdigit((unsigned char)a[0]))) break; LoungeAppend("You: "+q+"\n"); SogPickIdea(a); return true; } } }
    if(low=="test mod"||low=="test the mod"||low=="play test"||low=="playtest"||low=="run mod test"||low=="test mod in game"||low=="test the mod in the game"||low=="play the game and test the mod"){ LoungeAppend("You: "+q+"\n"); SogTestMod(); return true; }
    if(low=="stop test"||low=="stop watching"){ LoungeAppend("You: "+q+"\n"); if(g_testBusy){ g_testCancel=true; LoungeAppend("Sogeking: I will stop watching (the game is not closed).\n\n"); } else LoungeAppend("Sogeking: no test is running.\n\n"); return true; }
    if(low=="open mod folder"||low=="open my mods"||low=="where are my mods"||low=="where is my mod"||low=="mod folder"){ LoungeAppend("You: "+q+"\n"); LoungeAppend("Sogeking: mods are saved on your Desktop in the folder \"Sogeking Mod Creation\" ("+pathToUtf8(ModsRoot())+"). Opening it now.\n\n"); OpenModFolder(); return true; }
    if(low=="remove test mod"||low=="uninstall test mod"){ LoungeAppend("You: "+q+"\n"); if(g_testBusy){ LoungeAppend("Sogeking: the game is still running; close it first.\n\n"); return true; } if(g_testFiles.empty()) LoungeAppend("Sogeking: no test mod is installed by me right now.\n\n"); else { SogRemoveTestMod(); LoungeAppend("Sogeking: the test mod was removed and the original files were put back.\n\n"); } return true; }
    return SogNaturalMod(q,low); }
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
// ---- soft hover fade (about 130 ms): each hovered or just-left control keeps a 0..1 value that a 16 ms timer moves toward its target
static std::map<int,float> g_fade;
static float FadeOf(int id){ auto it=g_fade.find(id); return it==g_fade.end()?0.0f:it->second; }
static void FadeKick(int a,int b){ if(a) g_fade[a]; if(b) g_fade[b]; if(g_hwnd) SetTimer(g_hwnd,88,16,nullptr); }
static void FadeStep(){
    bool moving=false;
    for(auto it=g_fade.begin();it!=g_fade.end();){
        int id=it->first; float t=(id==g_hover)?1.0f:0.0f; float& v=it->second;
        v=v<t?std::min(t,v+0.25f):std::max(t,v-0.25f);
        if(HWND c=GetDlgItem(g_hwnd,id)) InvalidateRect(c,nullptr,FALSE);
        if(v==t&&t==0.0f){ it=g_fade.erase(it); continue; }
        if(v!=t) moving=true; ++it;
    }
    if(!moving) KillTimer(g_hwnd,88);
}
// ---- smooth (anti-aliased) rounded shapes. GDI+ is loaded on demand from gdiplus.dll that ships with Windows; if it is missing every shape falls back to the plain GDI drawing below.
namespace aa {
    typedef int (WINAPI* PStartup)(ULONG_PTR*,const void*,void*);
    typedef int (WINAPI* PFromHdc)(HDC,void**);       typedef int (WINAPI* PDelG)(void*);
    typedef int (WINAPI* PSmooth)(void*,int);          typedef int (WINAPI* PNewPath)(int,void**);
    typedef int (WINAPI* PArc)(void*,float,float,float,float,float,float);   typedef int (WINAPI* PVoid1)(void*);
    typedef int (WINAPI* PSolid)(unsigned,void**);     typedef int (WINAPI* PLine)(const void*,unsigned,unsigned,int,int,void**);
    typedef int (WINAPI* PFill)(void*,void*,void*);    typedef int (WINAPI* PPen)(unsigned,float,int,void**);
    typedef int (WINAPI* PDraw)(void*,void*,void*);
    struct Api { bool ok=false,tried=false; ULONG_PTR tok=0; HMODULE m=nullptr;
        PFromHdc fromHdc; PDelG delG; PSmooth smooth; PNewPath newPath; PArc arc; PVoid1 closeFig, delPath, delBrush, delPen; PSolid solid; PLine line; PFill fill; PPen pen; PDraw draw; };
    static Api& A(){ static Api a; if(a.tried) return a; a.tried=true;
        a.m=LoadLibraryW(L"gdiplus.dll"); if(!a.m) return a;
        PStartup st=(PStartup)GetProcAddress(a.m,"GdiplusStartup");
        a.fromHdc=(PFromHdc)GetProcAddress(a.m,"GdipCreateFromHDC"); a.delG=(PDelG)GetProcAddress(a.m,"GdipDeleteGraphics"); a.smooth=(PSmooth)GetProcAddress(a.m,"GdipSetSmoothingMode");
        a.newPath=(PNewPath)GetProcAddress(a.m,"GdipCreatePath"); a.arc=(PArc)GetProcAddress(a.m,"GdipAddPathArc"); a.closeFig=(PVoid1)GetProcAddress(a.m,"GdipClosePathFigure"); a.delPath=(PVoid1)GetProcAddress(a.m,"GdipDeletePath");
        a.delBrush=(PVoid1)GetProcAddress(a.m,"GdipDeleteBrush"); a.delPen=(PVoid1)GetProcAddress(a.m,"GdipDeletePen"); a.solid=(PSolid)GetProcAddress(a.m,"GdipCreateSolidFill");
        a.line=(PLine)GetProcAddress(a.m,"GdipCreateLineBrushFromRectI"); a.fill=(PFill)GetProcAddress(a.m,"GdipFillPath"); a.pen=(PPen)GetProcAddress(a.m,"GdipCreatePen1"); a.draw=(PDraw)GetProcAddress(a.m,"GdipDrawPath");
        if(!st||!a.fromHdc||!a.delG||!a.smooth||!a.newPath||!a.arc||!a.closeFig||!a.delPath||!a.delBrush||!a.delPen||!a.solid||!a.line||!a.fill||!a.pen||!a.draw) return a;
        struct { UINT32 ver; void* cb; BOOL noThread; BOOL noCodecs; } in={1,nullptr,FALSE,FALSE};
        if(st(&a.tok,&in,nullptr)==0) a.ok=true; return a; }
    static unsigned Argb(COLORREF c){ return 0xFF000000u|((unsigned)GetRValue(c)<<16)|((unsigned)GetGValue(c)<<8)|(unsigned)GetBValue(c); }
    static void* MakePath(float x,float y,float w,float h,float d){
        Api& a=A(); void* p=nullptr; if(a.newPath(0,&p)!=0||!p) return nullptr;
        a.arc(p,x,y,d,d,180,90); a.arc(p,x+w-d,y,d,d,270,90); a.arc(p,x+w-d,y+h-d,d,d,0,90); a.arc(p,x,y+h-d,d,d,90,90); a.closeFig(p); return p; }
    // returns false when GDI+ is not available, so the caller draws with plain GDI instead
    static bool Rounded(HDC dc,RECT r,COLORREF top,COLORREF bot,COLORREF border,int rad){
        Api& a=A(); if(!a.ok) return false; int W=r.right-r.left, H=r.bottom-r.top; if(W<2||H<2) return false;
        void* g=nullptr; if(a.fromHdc(dc,&g)!=0||!g) return false; a.smooth(g,4);
        float d=(float)std::min(rad,std::min(W,H)); bool ok=true;
        void* fp=MakePath((float)r.left,(float)r.top,(float)W,(float)H,d);
        void* bp=MakePath((float)r.left+0.5f,(float)r.top+0.5f,(float)W-1.0f,(float)H-1.0f,std::max(1.0f,d-1.0f));
        if(fp&&bp){
            void* br=nullptr;
            if(top==bot) a.solid(Argb(top),&br); else { int rc[4]={r.left,r.top,W,H}; a.line(rc,Argb(top),Argb(bot),1,0,&br); }
            if(br){ a.fill(g,br,fp); a.delBrush(br); } else ok=false;
            void* pn=nullptr; if(a.pen(Argb(border),1.0f,0,&pn)==0&&pn){ a.draw(g,pn,bp); a.delPen(pn); }
        } else ok=false;
        if(fp) a.delPath(fp); if(bp) a.delPath(bp); a.delG(g); return ok; }
    // outline only (no fill): used for the keyboard focus ring
    static bool Outline(HDC dc,RECT r,COLORREF c,int rad,float width){
        Api& a=A(); if(!a.ok) return false; int W=r.right-r.left, H=r.bottom-r.top; if(W<4||H<4) return false;
        void* g=nullptr; if(a.fromHdc(dc,&g)!=0||!g) return false; a.smooth(g,4); float hw=width/2;
        void* p=MakePath((float)r.left+hw,(float)r.top+hw,(float)W-width,(float)H-width,std::max(1.0f,(float)std::min(rad,std::min(W,H))-width)); bool ok=false;
        if(p){ void* pn=nullptr; if(a.pen(Argb(c),width,0,&pn)==0&&pn){ a.draw(g,pn,p); a.delPen(pn); ok=true; } a.delPath(p); }
        a.delG(g); return ok; }
}
static bool g_dwmRound=false;   // true when Windows 11 draws the rounded window corners and border for us
// keyboard focus: a rounded accent ring instead of the dotted box (plain dotted box if GDI+ is missing)
static void FocusRing(HDC dc,RECT r){ InflateRect(&r,-S(2),-S(2)); if(!aa::Outline(dc,r,T().accent,S(6),std::max(1.5f,(float)S(2)*0.8f))){ InflateRect(&r,-S(1),-S(1)); DrawFocusRect(dc,&r); } }
static void RoundPanel(HDC dc,RECT r,COLORREF top,COLORREF bot,COLORREF border,int rad=0){
    if(!rad) rad=S(10);
    if(aa::Rounded(dc,r,top,bot,border,rad)) return;   // smooth edges; plain GDI below is the fallback
    HRGN rg=CreateRoundRectRgn(r.left,r.top,r.right+1,r.bottom+1,rad,rad);
    SelectClipRgn(dc,rg);
    if(top==bot) Fill(dc,r,top); else VGrad(dc,r,top,bot);
    SelectClipRgn(dc,nullptr);
    HBRUSH bb=CreateSolidBrush(border); FrameRgn(dc,rg,bb,1,1); DeleteObject(bb); DeleteObject(rg);
}
// Action button: dark rounded face with a visible border. primary = accent fill; outline = accent border (key buttons and hover).
static void Chrome(HDC dc,RECT r,bool pressed,bool selected,bool disabled,bool primary=false,bool outline=false,float hv=-1.0f){
    bool hi=selected||primary; float h=hv>=0.0f?hv:(outline?1.0f:0.0f);
    COLORREF base=hi?T().accent:Mix(Mix(T().panelLo,T().panelHi,0.25+h*0.45),T().accent,h*0.10);   // hover = a lighter surface step
    COLORREF top=Mix(base,RGB(255,255,255),hi?0.05:0.0);
    if(pressed) top=Mix(base,RGB(0,0,0),0.14);
    if(disabled) top=Mix(top,T().bg,0.65);
    COLORREF brd=hi?Mix(T().accent,RGB(255,255,255),0.20):Mix(Mix(T().border,T().accent,0.22),T().accent,h);
    RoundPanel(dc,r,top,top,brd,S(8));
}
// Windows 11: rounded window corners + a soft border in the theme's own border/frame blend. Windows 10 ignores this and keeps the square window.
static void ThemeFrame(HWND w){
    BOOL dark=TRUE; DwmSetWindowAttribute(w,20,&dark,sizeof(dark)); COLORREF bc=Mix(T().border,T().sidebar,0.45), cc=Mix(T().sidebar,T().panelLo,0.5), tc=T().text;
    DwmSetWindowAttribute(w,34,&bc,sizeof(bc)); DwmSetWindowAttribute(w,35,&cc,sizeof(cc)); DwmSetWindowAttribute(w,36,&tc,sizeof(tc)); }
static void ApplyWindowShape(){
    if(!g_hwnd) return; int pref=2; /*DWMWCP_ROUND*/ HRESULT hr=DwmSetWindowAttribute(g_hwnd,33/*DWMWA_WINDOW_CORNER_PREFERENCE*/,&pref,sizeof(pref));
    { BOOL dark=TRUE; DwmSetWindowAttribute(g_hwnd,20/*DWMWA_USE_IMMERSIVE_DARK_MODE*/,&dark,sizeof(dark)); }
    g_dwmRound=SUCCEEDED(hr); if(g_dwmRound){ COLORREF bc=Mix(T().border,T().sidebar,0.45), cc=Mix(T().sidebar,T().panelLo,0.5), tc=T().text; DwmSetWindowAttribute(g_hwnd,34/*DWMWA_BORDER_COLOR*/,&bc,sizeof(bc)); DwmSetWindowAttribute(g_hwnd,35/*DWMWA_CAPTION_COLOR*/,&cc,sizeof(cc)); DwmSetWindowAttribute(g_hwnd,36/*DWMWA_TEXT_COLOR*/,&tc,sizeof(tc)); }   // same dark colours whether the window is selected or not
}
static void DrawIconKindGdi(HDC dc,int k,int cx,int cy,int sz,COLORREF c){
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
// ---- modern line icons: thin rounded strokes on a 24-unit grid, drawn smooth with GDI+ (same colour the old icons used). Falls back to the old GDI icons if GDI+ is missing.
static bool DrawIconAA(HDC dc,int k,int cx,int cy,int sz,COLORREF c){
    aa::Api& a=aa::A(); if(!a.ok) return false;
    typedef int (WINAPI* PCap)(void*,int,int,int); typedef int (WINAPI* PJoin)(void*,int);
    typedef int (WINAPI* PLn)(void*,void*,float,float,float,float); typedef int (WINAPI* PLns)(void*,void*,const void*,int);
    typedef int (WINAPI* PEll)(void*,void*,float,float,float,float); typedef int (WINAPI* PArcD)(void*,void*,float,float,float,float,float,float);
    static PCap cap=(PCap)GetProcAddress(a.m,"GdipSetPenLineCap197819"); static PJoin join=(PJoin)GetProcAddress(a.m,"GdipSetPenLineJoin");
    static PLn ln=(PLn)GetProcAddress(a.m,"GdipDrawLine"); static PLns lns=(PLns)GetProcAddress(a.m,"GdipDrawLines");
    static PEll ell=(PEll)GetProcAddress(a.m,"GdipDrawEllipse"); static PArcD arcd=(PArcD)GetProcAddress(a.m,"GdipDrawArc");
    if(!cap||!join||!ln||!lns||!ell||!arcd) return false;
    void* g=nullptr; if(a.fromHdc(dc,&g)!=0||!g) return false; a.smooth(g,4);
    float u=sz*1.12f/24.0f, pw=std::max(1.4f,sz/11.0f); void* pn=nullptr;
    if(a.pen(aa::Argb(c),pw,0,&pn)!=0||!pn){ a.delG(g); return false; }
    cap(pn,2,2,2); join(pn,2);   // round ends and round corners
    auto X=[&](float x){ return (float)cx+(x-12.0f)*u; }; auto Y=[&](float y){ return (float)cy+(y-12.0f)*u; };
    auto L=[&](float x1,float y1,float x2,float y2){ ln(g,pn,X(x1),Y(y1),X(x2),Y(y2)); };
    auto E=[&](float x,float y,float w,float h){ ell(g,pn,X(x),Y(y),w*u,h*u); };
    auto A=[&](float x,float y,float w,float h,float st,float sw){ arcd(g,pn,X(x),Y(y),w*u,h*u,st,sw); };
    auto RR=[&](float x,float y,float w,float h,float r){ void* p=aa::MakePath(X(x),Y(y),w*u,h*u,2*r*u); if(p){ a.draw(g,pn,p); a.delPath(p); } };
    struct PF{ float x,y; };
    auto P=[&](const std::vector<std::pair<float,float>>& pts){ std::vector<PF> v; for(auto& q:pts) v.push_back({X(q.first),Y(q.second)}); lns(g,pn,v.data(),(int)v.size()); };
    switch(k){
    case PG_HOME: P({{3,11},{12,3},{21,11}}); P({{5.5,9.5},{5.5,20},{18.5,20},{18.5,9.5}}); P({{10,20},{10,14},{14,14},{14,20}}); break;
    case PG_ADDONS: RR(4,4,16,16,4); L(12,8.5f,12,15.5f); L(8.5f,12,15.5f,12); break;
    case PG_PERF: A(3,3,18,18,150,240); L(12,13,16.5f,8.5f); E(11,12,2,2); break;
    case PG_MEM: RR(6,6,12,12,2.5f); RR(9.5f,9.5f,5,5,1); for(int i=0;i<2;i++){ float p=10+i*4; L(p,2.5f,p,6); L(p,18,p,21.5f); L(2.5f,p,6,p); L(18,p,21.5f,p); } break;
    case PG_OPTIONS: { const float ys[3]={6,12,18}, ks[3]={8,16,10}; for(int i=0;i<3;i++){ L(3,ys[i],ks[i]-2.8f,ys[i]); L(ks[i]+2.8f,ys[i],21,ys[i]); E(ks[i]-2.3f,ys[i]-2.3f,4.6f,4.6f); } break; }
    case PG_BACKUPS: E(5,3,14,5); L(5,5.5f,5,18.5f); L(19,5.5f,19,18.5f); A(5,10.5f,14,5,0,180); A(5,16,14,5,0,180); break;
    case PG_SETTINGS: { std::vector<std::pair<float,float>> v; for(int i=0;i<8;i++){ float ang=i*45.0f; const float off[4]={-15,-8,8,15}, rad[4]={7,9.6f,9.6f,7}; for(int j=0;j<4;j++){ float t=(ang+off[j])*3.14159265f/180.0f; v.push_back({12+rad[j]*std::cos(t),12+rad[j]*std::sin(t)}); } } v.push_back(v[0]); P(v); E(8.8f,8.8f,6.4f,6.4f); break; }
    case PG_HELP: E(3,3,18,18); A(9.2f,6.7f,5.6f,5.6f,190,250); L(12.5f,12.3f,12,14.6f); L(12,17.2f,12,17.3f); break;
    case PG_SOGEKING: E(4,4,16,16); L(12,2,12,7); L(12,17,12,22); L(2,12,7,12); L(17,12,22,12); L(12,11.9f,12,12.1f); break;
    case PG_LOUNGE: RR(3,4,18,12,4); P({{8,16},{7,20.5f},{12.5f,16}}); L(8,10,8,10.1f); L(12,10,12,10.1f); L(16,10,16,10.1f); break;
    }
    a.delPen(pn); a.delG(g); return true;
}
static void DrawIconKind(HDC dc,int k,int cx,int cy,int sz,COLORREF c){ if(!DrawIconAA(dc,k,cx,cy,sz,c)) DrawIconKindGdi(dc,k,cx,cy,sz,c); }
static void DrawMemCard(DRAWITEMSTRUCT* d){
    HDC dc=d->hDC; RECT r=d->rcItem; Fill(dc,r,T().bg); SetBkMode(dc,TRANSPARENT);
    RECT tb=r; tb.bottom=tb.top+S(36);
    { HRGN cg=CreateRoundRectRgn(r.left,r.top,r.right+1,r.bottom+1,S(10),S(10)); SelectClipRgn(dc,cg); Fill(dc,r,T().listAlt); Fill(dc,tb,Mix(T().accent,T().bg,0.12)); SelectClipRgn(dc,nullptr); DeleteObject(cg); }
    if(!aa::Outline(dc,r,Mix(T().border,T().panelHi,0.30),S(10),1.0f)){ HBRUSH ob2=CreateSolidBrush(Mix(T().border,T().panelHi,0.30)); FrameRect(dc,&r,ob2); DeleteObject(ob2); } SelectObject(dc,g_fHead); SetTextColor(dc,T().accentText); RECT tt=tb; tt.left+=S(16); DrawTextW(dc,L"Large Address Aware   (the 4 GB setting)",-1,&tt,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    std::wstring st=g_laaState==1?L"Status:  ON  -  the game may use up to 4096 MB of memory space.":(g_laaState==0?L"Status:  OFF  -  the game is limited to 2048 MB. Use 'Enable 4 GB Flag' below to turn it on (a backup is made first).":L"Status:  unknown  -  choose your game on the Home page first.");
    RECT sr={r.left+S(16),tb.bottom+S(8),r.right-S(16),tb.bottom+S(34)}; SelectObject(dc,g_fBold); SetTextColor(dc,g_laaState==1?T().ok:(g_laaState==0?T().warn:T().dim)); DrawTextW(dc,st.c_str(),-1,&sr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    int limit=g_laaState==1?4096:2048; ULONGLONG ws=g_samples.empty()?0:(g_samples.back().privateBytes?g_samples.back().privateBytes:g_samples.back().workingSetBytes); double used=(double)ws/1048576.0;
    RECT bar={r.left+S(16),sr.bottom+S(8),r.right-S(16),sr.bottom+S(26)}; RoundPanel(dc,bar,T().sidebar,T().sidebar,T().border,bar.bottom-bar.top);
    if(ws>0){ double f=std::min(1.0,used/limit); RECT fl=bar; fl.right=bar.left+(int)((bar.right-bar.left)*f); COLORREF fc=T().accent; if(limit==4096){ auto lv=commitLevel(used); fc=lv==CommitLevel::Good?T().ok:(lv==CommitLevel::Caution?T().warn:T().danger); } RoundPanel(dc,fl,fc,fc,fc,fl.bottom-fl.top); }
    wchar_t buf[220]; if(ws>0) swprintf(buf,220,L"Game memory committed right now: %.0f MB   (limit %d MB, %.0f%% used)",used,limit,100.0*used/limit); else lstrcpyW(buf,L"Press 'Start Monitoring' on the Performance page while the game runs to see live memory here.");
    RECT lr={r.left+S(16),bar.bottom+S(4),r.right-S(16),r.bottom-S(2)}; SelectObject(dc,g_fSmall); SetTextColor(dc,T().dim); { std::wstring full=buf; if(ws>0&&limit==4096) full+=L"   -   "+W(commitLevelText(commitLevel(used))); DrawTextW(dc,full.c_str(),-1,&lr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); }
}
static void DrawHero(DRAWITEMSTRUCT* d){
    HDC dc=d->hDC; RECT r=d->rcItem; Fill(dc,r,T().bg); RoundPanel(dc,r,Mix(T().panelHi,T().accent,0.08),Mix(T().panelHi,T().accent,0.08),Mix(T().border,T().frame,0.25),S(12)); SetBkMode(dc,TRANSPARENT);
    int pad=S(20); RECT kr={r.left+pad,r.top+S(12),r.right-pad,r.top+S(30)}; SelectObject(dc,g_fSmall); SetTextColor(dc,T().header); std::wstring k=W(g_home.kicker); for(auto& c:k) c=(wchar_t)towupper(c); DrawTextW(dc,k.c_str(),-1,&kr,DT_LEFT|DT_SINGLELINE);
    RECT tr={r.left+pad,r.top+S(30),r.right-pad,r.top+S(64)}; SelectObject(dc,g_fTitle); SetTextColor(dc,T().text); DrawTextW(dc,W(g_home.title).c_str(),-1,&tr,DT_LEFT|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
    RECT dr={r.left+pad,r.top+S(62),r.right-pad,r.bottom-S(8)}; SelectObject(dc,g_fBody); SetTextColor(dc,T().dim); DrawTextW(dc,W(g_home.desc).c_str(),-1,&dr,DT_LEFT|DT_WORDBREAK|DT_END_ELLIPSIS);
}
// ---- Home page: cards (steps, "where is my game folder", more information). Scrolls with the mouse wheel.
static int g_homeTotal=0;
static void PillDraw(HDC dc,int x,int y,const std::wstring& t,COLORREF c){
    SelectObject(dc,g_fSmall); SIZE sz{}; GetTextExtentPoint32W(dc,t.c_str(),(int)t.size(),&sz); RECT r={x,y,x+sz.cx+S(20),y+sz.cy+S(4)};
    HPEN p=CreatePen(PS_SOLID,1,c); HGDIOBJ op=SelectObject(dc,p),ob=SelectObject(dc,GetStockObject(NULL_BRUSH)); if(!aa::Outline(dc,r,c,r.bottom-r.top,1.0f)) RoundRect(dc,r.left,r.top,r.right,r.bottom,r.bottom-r.top,r.bottom-r.top); SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(p);
    SetTextColor(dc,c); DrawTextW(dc,t.c_str(),-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
}
static int TextH(HDC dc,const std::wstring& t,int w,HFONT f){ RECT q={0,0,std::max(10,w),0}; SelectObject(dc,f); DrawTextW(dc,t.c_str(),-1,&q,DT_CALCRECT|DT_WORDBREAK); return (int)(q.bottom-q.top); }
static int PaintHome(HDC dc,int vw,int scroll,bool draw){
    int y=-scroll, gap=S(10), pad=S(14); SetBkMode(dc,TRANSPARENT);
    for(int i=0;i<3;i++){
        auto& st=g_home.steps[i]; int numW=S(28), left=pad+numW+S(12); std::wstring ds=W(st.desc), ti=W(st.title); int dh=TextH(dc,ds,vw-left-pad,g_fBody), th=S(22); int h=std::max(S(64),pad*2+th+dh+S(2));
        if(draw){
            RECT r={0,y,vw,y+h}; RoundPanel(dc,r,Mix(T().panelLo,T().panelHi,0.18),Mix(T().panelLo,T().panelHi,0.18),Mix(T().border,T().panelHi,0.30),S(10));
            RECT nc={pad,y+pad,pad+numW,y+pad+numW}; HBRUSH nb=CreateSolidBrush(T().panelHi); HPEN np=CreatePen(PS_SOLID,1,st.kind==0?T().ok:T().border); HGDIOBJ op=SelectObject(dc,np),ob=SelectObject(dc,nb); Ellipse(dc,nc.left,nc.top,nc.right,nc.bottom); SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(np); DeleteObject(nb);
            SelectObject(dc,g_fBold); SetTextColor(dc,st.kind==0?T().ok:T().text); wchar_t num[2]={(wchar_t)(L'1'+i),0}; DrawTextW(dc,st.kind==0?L"\u2713":num,-1,&nc,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            RECT tr={left,y+pad,vw-pad,y+pad+th}; SetTextColor(dc,T().text); DrawTextW(dc,ti.c_str(),-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE); SIZE ts{}; GetTextExtentPoint32W(dc,ti.c_str(),(int)ti.size(),&ts);
            COLORREF pc=st.kind==0?T().ok:(st.kind==1?T().accent:(st.kind==3?T().warn:T().dim)); PillDraw(dc,left+ts.cx+S(12),y+pad+S(1),W(st.pill),pc);
            SelectObject(dc,g_fBody); SetTextColor(dc,T().dim); RECT dr={left,y+pad+th+S(2),vw-pad,y+h-S(4)}; DrawTextW(dc,ds.c_str(),-1,&dr,DT_LEFT|DT_WORDBREAK);
        }
        y+=h+gap;
    }
    { std::wstring body=L"1.   Open Steam and go to your Library.\n2.   Right-click the game, then choose Manage, then Browse local files.\n3.   A folder opens. Copy its address from the bar at the top, or press \"Search a Folder for My Game\" and choose that folder.";
      int hh=S(42), bh=g_helpOpen?TextH(dc,body,vw-pad*2,g_fBody)+pad:0, h=hh+bh; RECT r={0,y,vw,y+h}; if(draw){ g_helpRect=r; RoundPanel(dc,r,Mix(T().panelLo,T().panelHi,0.18),Mix(T().panelLo,T().panelHi,0.18),g_helpOpen?T().accent:Mix(T().border,T().panelHi,0.30),S(10));
        SelectObject(dc,g_fBold); SetTextColor(dc,T().accent); RECT tr={pad,y,vw-pad-S(24),y+hh}; DrawTextW(dc,L"Where can I find my game folder?",-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
        HPEN cp=CreatePen(PS_SOLID,S(2),T().accent); HGDIOBJ op=SelectObject(dc,cp); int cx=vw-pad-S(8), cy=y+hh/2; if(g_helpOpen){ MoveToEx(dc,cx-S(5),cy+S(2),nullptr); LineTo(dc,cx,cy-S(3)); LineTo(dc,cx+S(5),cy+S(2)); } else { MoveToEx(dc,cx-S(5),cy-S(3),nullptr); LineTo(dc,cx,cy+S(2)); LineTo(dc,cx+S(5),cy-S(3)); } SelectObject(dc,op); DeleteObject(cp);
        if(g_helpOpen){ SelectObject(dc,g_fBody); SetTextColor(dc,T().text); RECT br={pad,y+hh,vw-pad,y+h}; DrawTextW(dc,body.c_str(),-1,&br,DT_LEFT|DT_WORDBREAK); } }
      y+=h+gap; }
    { int colW=(vw-pad*2-S(10))/2; int rows=((int)g_home.chips.size()+1)/2; std::vector<int> rh(rows,S(50));
      for(int i=0;i<(int)g_home.chips.size();i++){ int h=S(24)+TextH(dc,W(g_home.chips[i].second),colW-S(20),g_fBody); rh[i/2]=std::max(rh[i/2],h+S(8)); }
      int total=S(34)+pad; for(int v:rh) total+=v+S(8); RECT r={0,y,vw,y+total};
      if(draw){ RoundPanel(dc,r,Mix(T().panelLo,T().panelHi,0.18),Mix(T().panelLo,T().panelHi,0.18),Mix(T().border,T().panelHi,0.30),S(10)); SelectObject(dc,g_fBold); SetTextColor(dc,T().header); RECT tr={pad,y+S(8),vw-pad,y+S(32)}; DrawTextW(dc,L"More information",-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
        int cy=y+S(36); for(int row=0;row<rows;row++){ for(int c=0;c<2;c++){ int i=row*2+c; if(i>=(int)g_home.chips.size()) break; RECT cr={pad+c*(colW+S(10)),cy,pad+c*(colW+S(10))+colW,cy+rh[row]}; RoundPanel(dc,cr,Mix(T().sidebar,T().bg,0.25),Mix(T().sidebar,T().bg,0.25),Mix(T().border,T().sidebar,0.40),S(8));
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
struct DDState { std::vector<std::wstring> items; int sel=-1, hot=-1, id=0, rows=0, cols=1, colw=0; };
static DDState g_dd; static HWND g_ddWnd=nullptr; enum { WM_APP_DD=WM_APP+2 };
static bool g_ddAnchorOn=false; static RECT g_ddAnchor{};
static bool TrIsDdId(int id); static void TrDdFill(int id,DDState& d); static void TrDropPick(int id,int i); static HWND TrDdAnchorWnd(int id); static HWND TrDdOwner(int id);
static LRESULT CALLBACK DDProc(HWND h,UINT m,WPARAM w,LPARAM l){
    int ih=S(32), pd=S(5);
    switch(m){
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); RECT rc; GetClientRect(h,&rc); Fill(dc,rc,Mix(T().panelLo,T().bg,0.35)); SetBkMode(dc,TRANSPARENT);
        for(int i=0;i<(int)g_dd.items.size();i++){ int rw=g_dd.rows>0?g_dd.rows:(int)g_dd.items.size(), cw=g_dd.colw>0?g_dd.colw:rc.right-2*pd, cc=i/rw, rr=i%rw; RECT ir={pd+cc*cw,pd+rr*ih,pd+(cc+1)*cw,pd+(rr+1)*ih}; bool hot=i==g_dd.hot, sel=i==g_dd.sel; if(hot) RoundPanel(dc,ir,T().accent,T().accent,T().accent,S(6));
            SelectObject(dc,sel?g_fBold:g_fBody); SetTextColor(dc,hot?T().accentText:(sel?T().header:T().text)); RECT tr=ir; tr.left+=S(12); DrawTextW(dc,g_dd.items[i].c_str(),-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE); }
        HBRUSH fb=CreateSolidBrush(Mix(T().border,T().frame,0.35)); FrameRect(dc,&rc,fb); DeleteObject(fb); EndPaint(h,&ps); return 0; }
    case WM_MOUSEMOVE: { int i=-1; { int mx=GET_X_LPARAM(l), my=GET_Y_LPARAM(l); if(mx>=pd&&my>=pd&&g_dd.rows>0&&g_dd.colw>0){ int cc=(mx-pd)/g_dd.colw, rr=(my-pd)/ih; if(rr<g_dd.rows&&cc<g_dd.cols){ i=cc*g_dd.rows+rr; if(i>=(int)g_dd.items.size()) i=-1; } } } if(i!=g_dd.hot){ g_dd.hot=i; InvalidateRect(h,nullptr,FALSE); } return 0; }
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: { POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)}; RECT rc; GetClientRect(h,&rc);
        if(!PtInRect(&rc,pt)){ if(m==WM_LBUTTONDOWN) DestroyWindow(h); return 0; }
        if(m==WM_LBUTTONUP){ int i=-1; if(pt.x>=pd&&pt.y>=pd&&g_dd.rows>0&&g_dd.colw>0){ int cc=(pt.x-pd)/g_dd.colw, rr=(pt.y-pd)/ih; if(rr<g_dd.rows&&cc<g_dd.cols){ i=cc*g_dd.rows+rr; if(i>=(int)g_dd.items.size()) i=-1; } } if(i>=0){ int id=g_dd.id; DestroyWindow(h); PostMessageW(g_hwnd,WM_APP_DD,(WPARAM)id,(LPARAM)i); } }
        return 0; }
    case WM_KEYDOWN: if(w==VK_ESCAPE) DestroyWindow(h); return 0;
    case WM_DESTROY: ReleaseCapture(); g_ddWnd=nullptr; return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
static void OpenDropdown(int id){
    if(g_ddWnd){ DestroyWindow(g_ddWnd); g_ddWnd=nullptr; }
    DDState d; d.id=id;
    if(TrIsDdId(id)){ TrDdFill(id,d); if(d.items.empty()) return; } else switch(id){
    case C_RES: for(auto& r:kRes) d.items.push_back(r.label); d.sel=ResIndex(); break;
    case C_MSAA: d.items={L"Off",L"2x",L"4x",L"8x",L"16x"}; for(int k=0;k<5;k++) if(kMsaa[k]==g_opt.msaa) d.sel=k; break;
    case C_SHADOW: d.items={L"Game default",L"512",L"1024",L"2048",L"4096",L"8192"}; for(int k=0;k<6;k++) if(kShadow[k]==g_opt.shadow) d.sel=k; break;
    case C_SUMMARY: d.items={L"Every 5 seconds",L"Every 10 seconds",L"Every 30 seconds",L"Every 60 seconds"}; for(int k=0;k<4;k++) if(kSummary[k]==g_summarySecs) d.sel=k; break;
    case C_LOGLEVEL: for(int k=0;k<4;k++) d.items.push_back(W(kLogNames[k])); d.sel=g_logLevel; break;
    case C_THEME: for(int k=0;k<kThemeCount;k++) d.items.push_back(kThemes[k].name); d.sel=g_theme; break;
    case C_FONT: for(int k=0;k<kFontCount;k++) d.items.push_back(std::wstring(kFontNames[k])+(FontExists(kFontNames[k])?L"":L"   (not installed)")); d.sel=g_fontIdx; break;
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
    case O_LOUNGE_WHO: d.items={L"Poneglyph",L"Sogeking",L"Both"}; d.sel=g_loungeWho; break;
    case O_LOUNGE_HELP: d.items={L"Quick Commands & File Checks",L"Teaching & Memory",L"Training & Local AI Self-Study",L"Code Workspace & AI Improvements",L"File Attachments & Archives",L"Evolve Brain & GitHub Sync"}; d.sel=0; break;
    case O_LOUNGE_LANG: for(int k=0;k<kLangN;k++) d.items.push_back(W(kLangs[k].name)); d.sel=g_langIdx; break;
    case O_LOUNGE_LEARN: d.items={L"Off",L"On (I confirm)"}; d.sel=g_loungeLearn?1:0; break;
    case O_LOUNGE_NET: d.items={L"Off",L"Local AI (on this PC, free)",L"Local AI + Web (reads web pages)",L"AI service (my API key)"}; d.sel=g_netMode; break;
    case O_PLAYHZ: { d.items.push_back(L"Game default (no change)"); g_hzList.clear(); DEVMODEW cur{}; cur.dmSize=sizeof cur;
            if(EnumDisplaySettingsW(nullptr,ENUM_CURRENT_SETTINGS,&cur)){ DEVMODEW dm{}; dm.dmSize=sizeof dm;
                for(DWORD mi=0;EnumDisplaySettingsW(nullptr,mi,&dm);mi++){ if(dm.dmPelsWidth!=cur.dmPelsWidth||dm.dmPelsHeight!=cur.dmPelsHeight||dm.dmBitsPerPel!=cur.dmBitsPerPel||dm.dmDisplayFrequency<24) continue; int f=(int)dm.dmDisplayFrequency; if(std::find(g_hzList.begin(),g_hzList.end(),f)==g_hzList.end()) g_hzList.push_back(f); } }
            std::sort(g_hzList.begin(),g_hzList.end()); if(g_playHz>0&&std::find(g_hzList.begin(),g_hzList.end(),g_playHz)==g_hzList.end()) g_hzList.push_back(g_playHz);
            d.sel=0; for(size_t k=0;k<g_hzList.size();k++){ d.items.push_back(std::to_wstring(g_hzList[k])+L" Hz"); if(g_hzList[k]==g_playHz) d.sel=(int)k+1; } } break;
    case T_ENABLED: case T_LOADADDONS: case T_FRAMESTATS: case T_BOLD: case T_WELCOME: case T_TRAY: case T_EXPLAIN: d.items={L"Off",L"On"}; d.sel=g_toggle[id]?1:0; break;
    default: return; }
    const bool trId=TrIsDdId(id); HWND btn=trId?TrDdAnchorWnd(id):GetDlgItem(g_hwnd,id); RECT br{}; if(trId&&g_ddAnchorOn) br=g_ddAnchor; else { if(!btn) return; GetWindowRect(btn,&br); } g_dd=d; const int ih=S(32), pd=S(5); const int n=(int)d.items.size();
    MONITORINFO mi{sizeof mi}; GetMonitorInfoW(MonitorFromRect(&br,MONITOR_DEFAULTTONEAREST),&mi); RECT wr; if(trId) wr=mi.rcWork; else GetWindowRect(g_hwnd,&wr); RECT bd; if(!IntersectRect(&bd,&wr,&mi.rcWork)) bd=mi.rcWork;
    const int bdT=(int)bd.top, bdB=(int)bd.bottom, bdL=(int)bd.left, bdR=(int)bd.right; int roomB=bdB-((int)br.bottom+S(4))-S(4), roomA=((int)br.top-S(4))-bdT-S(4), fullH=n*ih+2*pd, rows=n; bool below=true;
    if(fullH<=roomB) below=true; else if(fullH<=roomA) below=false; else { int whole=(bdB-bdT)-S(8); below=roomB>=roomA; int room=below?roomB:roomA; if(room<whole/2) room=whole; rows=std::min(n,std::max(5,(room-2*pd)/ih)); }
    int cols=(n+rows-1)/rows; rows=(n+cols-1)/cols; g_dd.rows=rows; g_dd.cols=cols; int colw=cols>1?S(230):std::max((int)(br.right-br.left),S(220))-2*pd; g_dd.colw=colw;
    int w=cols*colw+2*pd, hgt=rows*ih+2*pd, x=(int)br.left, y=below?(int)br.bottom+S(4):(int)br.top-hgt-S(4);
    y=std::min(y,bdB-hgt-S(4)); y=std::max(y,bdT+S(4)); x=std::min(x,bdR-w-S(4)); x=std::max(x,bdL+S(4));
    g_ddWnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_TOPMOST,L"PGDropdown",L"",WS_POPUP,x,y,w,hgt,trId?TrDdOwner(id):g_hwnd,nullptr,g_inst,nullptr); if(!g_ddWnd) return;
    ShowWindow(g_ddWnd,SW_SHOWNOACTIVATE); SetCapture(g_ddWnd);
}
static void ApplyFonts(); static void ApplyTheme(); static void ShowPage(int p);
static void ShowHelpTopic(int idx){
    static const char* T[6]={"Quick Commands & File Checks","Teaching & Memory","Training & Local AI Self-Study","Code Workspace & AI Improvements","File Attachments & Archives","Evolve Brain & GitHub Sync"};
    static const char* B[6]={
     "what is sogeking - what Sogeking does.\nsha256 of my game - checksum of the selected game file.\nis my game 4gb large address aware? - checks the 4 GB flag (32-bit games only).\nini value Renderer.Mode in my config - reads one setting from your INI.\nscan - Sogeking looks over your PC (read-only).\nmy game keeps stuttering - step-by-step stutter help.\nstatus - what the Brain is doing right now.\nclear chat - clears this window only; nothing is forgotten.",
     "teach: question => answer - teaches one fact.\nremember that ... - keeps a statement.\nSay good or wrong right after an answer to rate it.\nforget that: ... - removes something taught.\nwhat have you learned? - lists what is kept.\nLearning: On keeps verified chats (names, paths and secrets removed); teaching always works.",
     "Train Brain Now - one pass: reads your Notes folder and the program source, studies unanswered questions with Local AI, and runs a practice session of the small network.\nTrain Indefinitely - repeats passes until you click Stop Training (or type stop training). It pauses while a game runs.\nTrain Brain Now never starts by itself. If you want automatic study whenever no game is running, type  auto study on  (default is off;  auto study off  turns it off).\nNotes folder: %APPDATA%\\Poneglyph\\Brain\\Notes.\nAnswers backed by evidence are kept and tagged [auto-learned]; weaker ones stay as drafts (keep draft N).\nhelper local ai / helper local ai + web / helper offline switch the helper.",
     "code: <task> - writes code with Local AI.\nThe Language button picks the language (36 languages; every one can be saved, and the ones with an installed tool can be run).\nView: Workspace opens a code editor (paste or write code, edit it, then Save Code or Run Code) with the live log under it; click View: Chat (or type view chat) to come back. Code blocks never switch the view by themselves, but an empty editor is filled with the first code block the AI writes.\nSave Code / Run Code use the text in the editor - run always asks first.\nIn chat: load code [n] puts an AI code block into the editor; clear code empties it; explain code, review code, fix code and comment code send the editor's code to the AI helper (the answer appears in the chat).\nanalyze code (the editor) and analyze file <path> run an offline check with no AI: structure, brackets, order of declarations, comment traps and mod risks.\nimprove <file> lines 100-160 : <goal> - an AI writes a PROPOSED change; nothing is applied.",
     "Attach button, drag and drop, or paste a file.\nlist <file> shows what is inside an archive; extract <file> unpacks it (Windows tar.exe).\nLong or multi-line pasted text is kept whole and shown as a short tag until you press Send.",
     "Evolve Brain merges what the Brain learned into C++ knowledge source (EvolvedSource next to Poneglyph.exe).\ngithub token: <token> saves your token encrypted, once. Evolve Brain then uploads, waits for GitHub to build and test, and downloads the passing build.\nevolve upload off stops uploading. check update (also after Evolve Brain) downloads the build GitHub passed, asks you, installs it, restarts, and deletes every temporary file.\nlocalai install downloads Qwen 2.5 Coder 7B after you say yes; localai clean removes old model and half-finished download files. clear github token removes the token.\nThe badge at the top shows the Brain Evolution percentage; hover it for the breakdown."};
    idx=std::clamp(idx,0,5); MessageBoxW(g_hwnd,W(B[idx]).c_str(),W(std::string("Help - ")+T[idx]).c_str(),MB_OK|MB_ICONINFORMATION); }
static void AutoNetConsent(){ if(g_autoNetAsked||g_netMode!=1) return; g_autoNetAsked=true; g_autoNet=Ask("Let Poneglyph study on the internet by itself?","Automatic study cycles can look up the questions I could not answer on the internet (with the Local AI to read and judge what I find), so you do not have to press anything.\n\nOnly my question is sent, with names, paths, IPs, e-mails and secrets removed, to your SearXNG instance. Pages are safety-checked and read as plain text only; nothing is downloaded or run, and nothing is kept without evidence.\n\nYes = automatic study uses Local AI + the internet.\nNo = automatic study stays on Local AI only (you can say  auto web on  later).\n\nThis is asked only once."); SaveManagerSettings(); }
static void StartTrainLoop(){ g_trainLoop=true; g_cycle=0; RefreshLoungeButtons(); LoungeAppend("Train Brain Indefinitely is ON. I study again and again in the background (low priority) until you click Stop Training or type  stop training . It pauses while a game runs and carries on when the game closes. After each pass I show the cycle number, what was studied, the practice result and the Brain Evolution percentage.\n\n");
    if(!g_brainBusy&&!g_running&&!g_mon.on){ AutoNetConsent(); g_cycle++; g_cycleAuto=true; LoungeTrain(); } }
static void StopTrainLoop(){ bool was=g_trainLoop||g_autoStudy; g_trainLoop=false; g_autoStudy=false; SaveManagerSettings(); RefreshLoungeButtons(); LoungeAppend(was?"Training loop stopped. A pass that is already running finishes first (I cannot cancel it half-way). Automatic study while no game runs is OFF too; type  auto study on  to turn it back on.\n\n":"Nothing was running in a loop.\n\n"); }
// ---- Crash recovery and automatic GitHub backup.
//   Every 15 seconds (only when something changed) the session is saved, encrypted for this Windows user, in %APPDATA%\Poneglyph\Brain\Memory\Recovery.
//   A marker file says "running"; a normal exit removes it. If it is still there at the next start, Poneglyph did not close normally: it restores the unsent message,
//   the chat and the code editor, archives the chat into the episodic memory, writes a recovery note (crash code, recent log, private details removed) and, because the owner allowed it,
//   uploads it to the GitHub library by itself. Nothing here runs code from the session; it only restores text.
static fs::path RecDir(){ fs::path d=MemDir()/"Recovery"; std::error_code ec; fs::create_directories(d,ec); return d; }
static wchar_t g_crashPath[MAX_PATH*2]={0}; static bool g_recOff=false; static size_t g_recSig=0; static std::string g_recLastNote;
static std::string RecStamp(){ SYSTEMTIME st; GetLocalTime(&st); char b[40]; std::snprintf(b,sizeof b,"%04d%02d%02d-%02d%02d%02d",(int)st.wYear,(int)st.wMonth,(int)st.wDay,(int)st.wHour,(int)st.wMinute,(int)st.wSecond); return b; }
static bool RecProtect(const std::string& in,std::string& out){ DATA_BLOB a; a.cbData=(DWORD)in.size(); a.pbData=(BYTE*)in.data(); DATA_BLOB b; b.cbData=0; b.pbData=nullptr; if(!CryptProtectData(&a,L"Poneglyph session",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&b)) return false; out.assign((const char*)b.pbData,b.cbData); LocalFree(b.pbData); return true; }
static bool RecUnprotect(const std::string& in,std::string& out){ DATA_BLOB a; a.cbData=(DWORD)in.size(); a.pbData=(BYTE*)in.data(); DATA_BLOB b; b.cbData=0; b.pbData=nullptr; if(!CryptUnprotectData(&a,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&b)) return false; out.assign((const char*)b.pbData,b.cbData); LocalFree(b.pbData); return true; }
static std::string RecDraft(){ if(!g_loungeEdit) return std::string(); int n=GetWindowTextLengthW(g_loungeEdit); if(n<=0) return std::string(); std::wstring w((size_t)n+1,L'\0'); GetWindowTextW(g_loungeEdit,&w[0],n+1); w.resize((size_t)n); std::string s=U(w); for(size_t p=0;(p=s.find("\r\n",p))!=std::string::npos;) s.erase(p,1); return s; }
static std::string RecSec(const char* k,const std::string& v){ return std::string(k)+"="+std::to_string(v.size())+"\n"+v+"\n"; }
static std::string RecCore(){ std::string chat=g_loungeText.substr(std::min(g_memArchLen,g_loungeText.size())); std::string draft=RecDraft(), code=WsCodeGet();
    if(chat.size()<40&&draft.empty()&&code.find_first_not_of(" \t\r\n")==std::string::npos) return std::string();
    return RecSec("page",std::to_string(g_page))+RecSec("tab",std::to_string(g_sogTab))+RecSec("sogexe",g_sogExe)+RecSec("moddir",g_modDir)+RecSec("modname",g_modName)+RecSec("draft",draft)+RecSec("editor",code)+RecSec("chat",chat); }
static std::map<std::string,std::string> RecParse(const std::string& s){ std::map<std::string,std::string> m; if(s.compare(0,5,"PGJ1\n")!=0) return m; size_t p=5;
    while(p<s.size()){ size_t eq=s.find('=',p); if(eq==std::string::npos) break; size_t nl=s.find('\n',eq); if(nl==std::string::npos) break; std::string k=s.substr(p,eq-p); long long len=atoll(s.substr(eq+1,nl-eq-1).c_str()); if(len<0||nl+1+(size_t)len>s.size()) break; m[k]=s.substr(nl+1,(size_t)len); p=nl+1+(size_t)len+1; }
    return m; }
static void RecJournalWrite(){ if(g_recDone||g_recOff||!g_loungeEdit) return; std::string core=RecCore(); fs::path jp=RecDir()/"session.pgj"; std::error_code ec;
    if(core.empty()){ if(g_recSig){ fs::remove(jp,ec); g_recSig=0; } return; }
    size_t sig=std::hash<std::string>()(core); if(sig==g_recSig) return; std::string enc; if(!RecProtect("PGJ1\n"+RecSec("time",std::to_string((long long)time(nullptr)))+core,enc)) return;
    fs::path tp=RecDir()/"session.pgj.tmp"; { std::ofstream o(tp,std::ios::binary|std::ios::trunc); if(!o) return; o.write(enc.data(),(std::streamsize)enc.size()); o.flush(); if(!o) return; }
    if(MoveFileExW(tp.c_str(),jp.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) g_recSig=sig; }
static void RecWriteCrash(DWORD code,const void* addr,const char* note){   // called while the program is failing: no heap-heavy work, one small file
    if(!g_crashPath[0]) return; HANDLE f=CreateFileW(g_crashPath,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr); if(f==INVALID_HANDLE_VALUE) return;
    char mn[MAX_PATH]="?"; unsigned long long off=0; HMODULE mod=nullptr; if(addr&&GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCSTR)addr,&mod)&&mod){ char full[MAX_PATH]={0}; GetModuleFileNameA(mod,full,MAX_PATH); const char* sl=std::strrchr(full,'\\'); std::snprintf(mn,sizeof mn,"%s",sl?sl+1:full); off=(unsigned long long)((const char*)addr-(const char*)mod); }
    char b[700]; int n=std::snprintf(b,sizeof b,"code=%08lX\nnote=%s\nmodule=%s\noffset=%llX\nthread=%lu\ntime=%lld\nversion=%s\n",(unsigned long)code,note?note:"",mn,off,(unsigned long)GetCurrentThreadId(),(long long)time(nullptr),PG_MANAGER_VERSION); DWORD wr=0; if(n>0) WriteFile(f,b,(DWORD)n,&wr,nullptr); CloseHandle(f); }
static LONG WINAPI RecCrashFilter(EXCEPTION_POINTERS* ep){ static volatile LONG once=0; if(InterlockedExchange(&once,1)==0&&ep&&ep->ExceptionRecord){ DWORD c=ep->ExceptionRecord->ExceptionCode; RecWriteCrash(c,ep->ExceptionRecord->ExceptionAddress,c==EXCEPTION_ACCESS_VIOLATION?"access violation":c==EXCEPTION_STACK_OVERFLOW?"stack overflow":"unhandled exception"); } return EXCEPTION_EXECUTE_HANDLER; }
static void RecTerminate(){ RecWriteCrash(0xE0000001u,nullptr,"unhandled C++ exception (terminate)"); std::abort(); }
static void RecInstallCrashHandler(){ std::wstring p=(RecDir()/"crash.txt").wstring(); wcsncpy_s(g_crashPath,p.c_str(),_TRUNCATE); SetUnhandledExceptionFilter(RecCrashFilter); std::set_terminate(RecTerminate); }
static ULONGLONG RecProcTime(HANDLE h){ FILETIME c,e,k,u; if(!GetProcessTimes(h,&c,&e,&k,&u)) return 0; return ((ULONGLONG)c.dwHighDateTime<<32)|c.dwLowDateTime; }
static bool RecLockAlive(){ std::ifstream f(RecDir()/"running.lock"); unsigned long pid=0; unsigned long long ct=0; if(!(f>>pid>>ct)||!pid) return false; if(pid==GetCurrentProcessId()) return false;
    HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,(DWORD)pid); if(!h) return false; bool alive=false; DWORD ec=0; if(GetExitCodeProcess(h,&ec)&&ec==STILL_ACTIVE) alive=(RecProcTime(h)==(ULONGLONG)ct); CloseHandle(h); return alive; }
static void RecWriteLock(){ std::ofstream o(RecDir()/"running.lock",std::ios::trunc); o<<GetCurrentProcessId()<<" "<<RecProcTime(GetCurrentProcess())<<"\n"; }
static void RecCleanExit(){ if(g_recDone) return; g_recDone=true; if(g_recOff) return; std::error_code ec; fs::remove(RecDir()/"session.pgj",ec); fs::remove(RecDir()/"session.pgj.tmp",ec); fs::remove(RecDir()/"crash.txt",ec); fs::remove(RecDir()/"running.lock",ec); }
static std::string RecLogTail(){ std::ifstream f(appDataDir()/"Logs"/"manager.log",std::ios::binary); if(!f) return std::string(); f.seekg(0,std::ios::end); std::streamoff sz=f.tellg(); std::streamoff from=sz>6000?sz-6000:0; f.seekg(from); std::string t((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); size_t nl=t.find('\n'); if(from>0&&nl!=std::string::npos) t=t.substr(nl+1); return t; }
static void RecoveryStartup(){
    g_recStartTick=GetTickCount64(); std::error_code ec; fs::path lock=RecDir()/"running.lock", jp=RecDir()/"session.pgj", cp=RecDir()/"crash.txt";
    bool had=fs::exists(lock,ec); if(had&&RecLockAlive()){ g_recOff=true; return; }   // another Poneglyph is open: leave its files alone
    bool haveJ=fs::exists(jp,ec), haveC=fs::exists(cp,ec);
    if(had||haveJ||haveC){
        std::string crash; if(haveC){ std::ifstream f(cp,std::ios::binary); crash.assign((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); }
        std::map<std::string,std::string> m; if(haveJ){ std::ifstream f(jp,std::ios::binary); std::string enc((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()),plain; if(RecUnprotect(enc,plain)) m=RecParse(plain); }
        std::string chat=m["chat"], draft=m["draft"], code=m["editor"], why, archived; if(!chat.empty()) archived=MemArchiveText(chat,why);
        if(!chat.empty()){ g_loungeText+="----- Restored after Poneglyph closed unexpectedly -----\n"+chat+(chat.back()=='\n'?"":"\n")+"----- end of restored text -----\n\n"; } g_memArchLen=g_loungeText.size();
        if(!draft.empty()&&g_loungeEdit){ std::string d2; for(char c:draft){ if(c=='\n') d2+="\r\n"; else d2.push_back(c); } SetWindowTextW(g_loungeEdit,W(d2).c_str()); }
        if(!code.empty()&&g_wsCode&&WsCodeGet().find_first_not_of(" \t\r\n")==std::string::npos) WsCodeSet(code);
        { std::error_code e2; if(!m["sogexe"].empty()&&fs::exists(fs::path(W(m["sogexe"])),e2)) g_sogExe=m["sogexe"]; if(!m["moddir"].empty()&&fs::exists(fs::path(W(m["moddir"])),e2)){ g_modDir=m["moddir"]; g_modName=m["modname"]; } }
        auto kv=[&](const char* k)->std::string{ size_t a=crash.find(std::string(k)+"="); if(a==std::string::npos) return std::string(); a+=std::strlen(k)+1; size_t e=crash.find('\n',a); return crash.substr(a,e==std::string::npos?std::string::npos:e-a); };
        std::string cr=crash.empty()?std::string("Windows, a power cut or a forced end stopped it without an error report"):kv("note")+" (error "+kv("code")+" in "+kv("module")+")";
        std::string parts; if(!chat.empty()) parts+=std::to_string(chat.size())+" characters of the conversation"; if(!draft.empty()) parts+=std::string(parts.empty()?"":", ")+"your unsent message ("+std::to_string(draft.size())+" characters)"; if(!code.empty()) parts+=std::string(parts.empty()?"":", ")+"the code in your editor ("+std::to_string(code.size())+" characters)"; if(parts.empty()) parts="nothing that needed saving";
        std::string rf="# Recovered session "+RecStamp()+"\nDate: "+ProjDate((long long)time(nullptr))+"\nTopics: crash recovery\nSource: Poneglyph automatic crash recovery. Private details were removed before saving.\n---\nPoneglyph version: "+PG_MANAGER_VERSION+"\nUnexpected close: yes\n";
        rf+=crash.empty()?std::string("Crash record: none (closed by Windows, a power cut or a forced end)\n"):"Crash record:\n"+crash; rf+="Page: "+std::to_string(g_page)+"\nConversation: "+(archived.empty()?std::string(chat.empty()?"none":"kept below (too short to archive)"):"archived as "+archived)+"\n";
        std::vector<std::string> nm=NetNames(); if(archived.empty()&&!chat.empty()) rf+="\nConversation tail:\n"+pg::sanitizeText(chat.substr(chat.size()>6000?chat.size()-6000:0),nm)+"\n";
        if(!draft.empty()) rf+="\nUnsent message:\n"+pg::sanitizeText(draft.substr(0,4000),nm)+"\n"; if(!code.empty()) rf+="\nCode editor:\n```\n"+pg::sanitizeText(code.substr(0,40000),nm)+"\n```\n";
        std::string lg=RecLogTail(); if(!lg.empty()) rf+="\nRecent program log (private details removed):\n"+pg::sanitizeText(lg,nm)+"\n";
        std::string rn=RecStamp()+"-recovery.md"; { std::ofstream o(RecDir()/rn,std::ios::binary|std::ios::trunc); o.write(rf.data(),(std::streamsize)rf.size()); }
        LoungeAppend("Recovery: Poneglyph did not close normally last time ("+cr+"). I restored "+parts+". A copy with private details removed is saved on this PC"+std::string(g_autoSync>=1?" and goes to GitHub by itself in a minute (say  autosync off  to stop that).":". Say  autosync on  to let me also save it to GitHub.")+"\n\n");
        g_recLastNote=ProjDate((long long)time(nullptr))+": restored "+parts; g_recPendingUp=true; BrainLearn("what happened the last time Poneglyph closed unexpectedly?","It closed without warning ("+cr+"). The session was restored and a recovery note was saved.");
        fs::remove(jp,ec); fs::remove(cp,ec); }
    RecWriteLock(); }
static void RecoveryTick(){
    RecJournalWrite(); if(g_recOff||g_autoSync<1||TrBotBusy()) return; ULONGLONG now=GetTickCount64(); if(now-g_recStartTick<60000ull) return; static ULONGLONG lastTry=0; if(lastTry&&now-lastTry<30ull*60ull*1000ull&&!g_recPendingUp) return;
    long long ls=g_lastSync.load(); bool due=g_recPendingUp||ls==0||(long long)time(nullptr)-ls>6*3600; static bool firstPull=true; bool pullOnly=false; if(!due&&firstPull){ due=true; pullOnly=true; } if(!due) return;
    if(g_memBusy||g_memPend||g_askBusy||g_netBusy||g_brainBusy||g_running||g_mon.on) return;
    std::string tok; if(!GhTokenLoad(tok)){ static bool told=false; if(!told&&g_recPendingUp){ told=true; LoungeAppend("Recovery: automatic GitHub backup is on, but I have no GitHub token yet. Type  github token: <your token>  once (I store it encrypted and never show it) and I will back everything up by myself.\n\n"); } return; }
    if(g_autoSync==1){ g_autoSync=2; SaveManagerSettings(); LoungeAppend("Automatic GitHub backup is ON, as you asked: Poneglyph now decides by itself when to save sessions, the library and what it learned to GitHub ("+MemRepoName()+", folder Poneglyph-Memory) and pulls back what is missing, without asking each time and without asking for the repository name. Private details are removed from conversations, code and calculations first. Your GitHub token and API key are never sent. If the repository is public, anyone can read what is uploaded. Say  autosync off  to stop it, or  memory repo owner/name  to use a private repository.\n\n"); }
    lastTry=now; firstPull=false; g_recPendingUp=false; MemPlanSync(!pullOnly,true,true); }
static bool RecCommand(const std::string& q,const std::string& low){
    auto is=[&](std::initializer_list<const char*> l){ for(const char* s:l) if(low==s) return true; return false; };
    if(is({"local learning","local ai learning","what did you learn from local ai","what did you learn from the local ai"})){ LoungeAppend("You: "+q+"\n"+LocalLearnStatus()+"\n\n"); return true; }
    bool on=is({"autosync on","auto sync on","autosync enable","auto backup on"}), off=is({"autosync off","auto sync off","autosync disable","auto backup off"}), st=is({"autosync","auto sync","autosync status","auto sync status","crash recovery","recovery","recovery status","backup status"});
    if(!on&&!off&&!st) return false; LoungeAppend("You: "+q+"\n");
    if(on){ g_autoSync=2; SaveManagerSettings(); g_recPendingUp=true; std::string t0; bool hasTok0=GhTokenLoad(t0); LoungeAppend("Automatic GitHub backup is ON. Poneglyph decides by itself when to save sessions, the library and what it learned to "+MemRepoName()+" (folder Poneglyph-Memory) and when to pull back what is missing; it never asks for the repository name. Private details are removed first; your token and API key are never sent. If the repository is public, anyone can read what is uploaded.\n"+std::string(hasTok0?"":"I still need your GitHub token: type  github token: <your token>.\n")+"\n"); return true; }
    if(off){ g_autoSync=0; SaveManagerSettings(); LoungeAppend("Automatic GitHub backup is OFF. Crash recovery still saves your session on this PC. Say  autosync on  to turn it back on, or  upload library  to send things yourself (I ask first).\n\n"); return true; }
    std::string tk; bool hasTok=GhTokenLoad(tk); long long ls=g_lastSync.load();
    LoungeAppend("CRASH RECOVERY AND AUTOMATIC BACKUP\n  Crash recovery: On. The session (chat, unsent message, code editor) is saved every 15 seconds, encrypted for your Windows account, in "+pathToUtf8(RecDir())+". After an unexpected close it is restored at the next start.\n  Automatic GitHub backup: "+std::string(g_autoSync>=1?"On":"Off")+" ("+MemRepoName()+", folder Poneglyph-Memory; no repository name is ever asked)\n  GitHub token: "+(hasTok?"saved (encrypted)":"missing: type  github token: <your token>")+"\n  Last GitHub sync: "+(ls>0?ProjDate(ls):std::string("never"))+"\n  Last recovery: "+(g_recLastNote.empty()?std::string("none this session"):g_recLastNote)+"\n  Commands:  autosync on  |  autosync off  |  local learning\n\n"); return true; }
static void AutoStudyTick(){ if(!(g_trainLoop||g_autoStudy)) return; if(TrBotBusy()) return; if(g_brainBusy||g_running||g_mon.on||g_dlBusy||g_netBusy||g_askBusy) return; ULONGLONG now=GetTickCount64(); if(g_lastTrainEnd&&now-g_lastTrainEnd<(g_trainLoop?20000ull:120000ull)) return; AutoNetConsent(); g_cycle++; g_cycleAuto=true; LoungeTrain(); }
static void BrainLearn(const std::string& q,const std::string& a){ std::string brain=pathToUtf8(appDataDir()/"Brain"); std::string qq=q, aa=a; for(std::string* t:{&qq,&aa}){ for(size_t p=0;(p=t->find("=>"))!=std::string::npos;) t->replace(p,2,"->"); for(char& c:*t) if(c=='\n'||c=='\r'||c=='\t') c=' '; if(t->size()>700) t->resize(700); }
    std::thread([brain,qq,aa](){ std::string cmd="teach: "+qq+" => "+aa; std::vector<char> out(4096); int ns=0; pgbrain_chat(cmd.c_str(),0,"",brain.c_str(),1,out.data(),(int)out.size(),&ns); }).detach(); }   // verified results of the program's own checks go into the Brain (names and paths are masked by the Brain)
// ---- Learning from the Local AI's answers. Every answer is kept as a candidate (private details removed). It becomes knowledge only when it is safe:
//      grounded in my notes or web pages, sounds sure, its code passes the offline analysis (never run), the owner did not object in the next message, and it waited 10 minutes;
//      or the owner approves it. Code that fails the offline check teaches a pitfall immediately (the analyzer found it, not the AI).
static std::string g_lcLastId;
static fs::path LcFile(){ fs::path d=appDataDir()/"Brain"; std::error_code ec; fs::create_directories(d,ec); return d/"local_candidates.tsv"; }
static std::string LcFlat(std::string s,size_t cap){ for(char& c:s) if(c=='\n'||c=='\r'||c=='\t') c=' '; if(s.size()>cap) s.resize(cap); return s; }
static void LocalLearn(const std::string& q,const std::string& ans,int mode){
    if(q.size()<8||ans.size()<60) return;
    std::string cq=LcFlat(pg::sanitizeText(q,NetNames()),300), ca=pg::sanitizeText(ans,NetNames()); std::string low=pg::toLower(ca);
    bool hedged=false; for(const char* h:{"i'm not sure","i am not sure","i don't know","i do not know","cannot determine","can't determine","not certain","as an ai","might be wrong","no information","i apologize","i'm sorry","sorry about"}) if(low.find(h)!=std::string::npos) hedged=true;
    std::vector<CodeBlk> blks=ExtractCode(ans); std::string stat="n/a"; std::vector<std::string> problems; const std::string hdr="PROBLEMS THAT WOULD STOP A BUILD OR RUN\n";
    for(size_t i=0;i<blks.size()&&i<2;i++){ std::string lang=blks[i].lang.empty()?GuessLang(blks[i].code):blks[i].lang; std::string rep=CodeAnalyze(blks[i].code,lang); size_t pa=rep.find(hdr), pb=rep.find("RISKS AND ADVICE"); if(pa==std::string::npos||pb==std::string::npos||pb<=pa) continue;
        std::string sec=rep.substr(pa+hdr.size(),pb-pa-hdr.size()); if(sec.find("none found")!=std::string::npos){ if(stat=="n/a") stat="ok"; } else { stat="problems"; std::istringstream is(sec); std::string l; while(std::getline(is,l)&&problems.size()<2){ size_t a=l.find_first_not_of(" \t-*"); if(a==std::string::npos) continue; l=l.substr(a); if(l.size()>160) l.resize(160); problems.push_back(lang+": "+l); } } }
    std::string id; { char b[24]; std::snprintf(b,sizeof b,"%08zx",std::hash<std::string>()(cq+std::to_string((long long)time(nullptr)))); id=b; }
    { std::error_code ec; fs::path cf=LcFile(); if(fs::exists(cf,ec)&&fs::file_size(cf,ec)>2000000u){ fs::path old=cf; old.replace_extension(".old"); fs::remove(old,ec); fs::rename(cf,old,ec); }
      std::ofstream o(cf,std::ios::app|std::ios::binary); if(o) o<<"C\t"<<id<<"\t"<<(long long)time(nullptr)<<"\t"<<mode<<"\t"<<(hedged?"hedged":"firm")<<"\t"<<stat<<"\t"<<cq<<"\t"<<LcFlat(ca,900)<<"\n"; }
    g_lcLastId=id;
    for(auto& p:problems) BrainLearn("what mistake can AI-written code contain? ("+Brief(p,50)+")","Local AI wrote code with this problem: "+p+". Check generated code for it before trusting it."); }
static void LocalFeedback(const std::string& low){   // the owner's very next message tells how the last Local AI answer went
    if(g_lcLastId.empty()) return; bool n=false,p=false;
    for(const char* s:{"wrong","not right","incorrect","stupid","idiot","useless","bad answer","that is not","that's not","thats not","nope","you don't","you dont","why are you","never assume","you assumed","don't assume","dont assume","not what i","didn't ask","did not ask","doesn't exist","does not exist","there's no","there is no","theres no","repetitive","hallucinat","fucking","shit"}) if(low.find(s)!=std::string::npos) n=true;
    if(!n&&low.size()<40) for(const char* s:{"good","correct","right","perfect","great","thanks","thank you","nice","exactly","that works","well done"}) if(low.find(s)!=std::string::npos) p=true;
    if(n||p){ std::ofstream o(LcFile(),std::ios::app|std::ios::binary); if(o) o<<(n?"R":"A")<<"\t"<<g_lcLastId<<"\n"; } g_lcLastId.clear(); }
struct LcState{ std::vector<std::vector<std::string>> cands; std::set<std::string> rej,app,pro; };
static LcState LcRead(){ LcState s; std::ifstream f(LcFile(),std::ios::binary); std::string l; while(std::getline(f,l)){ while(!l.empty()&&l.back()=='\r') l.pop_back(); std::vector<std::string> c=ProjSplit(l); if(c.empty()) continue;
        if(c[0]=="C"&&c.size()>=8) s.cands.push_back(c); else if(c.size()>=2){ if(c[0]=="R") s.rej.insert(c[1]); else if(c[0]=="A") s.app.insert(c[1]); else if(c[0]=="P") s.pro.insert(c[1]); } } return s; }
static int LocalPromote(){
    LcState s=LcRead(); long long now=(long long)time(nullptr); int n=0; std::vector<std::string> done;
    for(auto& c:s.cands){ const std::string& id=c[1]; if(s.rej.count(id)||s.pro.count(id)) continue; long long t=atoll(c[2].c_str()); int mode=atoi(c[3].c_str()); bool firm=c[4]=="firm"; const std::string& stat=c[5];
        bool ok=s.app.count(id)>0||((mode==2||mode==3)&&firm&&stat!="problems"&&now-t>=600); if(!ok) continue; if(n>=5) break;
        std::string prose=c[7]; size_t cb=prose.find("```"); if(cb!=std::string::npos) prose.resize(cb); while(!prose.empty()&&prose.back()==' ') prose.pop_back(); if(prose.size()<40) continue;
        BrainLearn(c[6],Brief(prose,600)+" [learned from Local AI after it held up]"); done.push_back(id); n++; }
    if(!done.empty()){ std::ofstream o(LcFile(),std::ios::app|std::ios::binary); for(auto& id:done) o<<"P\t"<<id<<"\n"; } return n; }
static std::string LocalLearnStatus(){
    LcState s=LcRead(); int firm=0,hed=0,ok=0,bad=0; for(auto& c:s.cands){ if(c[4]=="firm") firm++; else hed++; if(c[5]=="ok") ok++; else if(c[5]=="problems") bad++; }
    return "WHAT I LEARN FROM THE LOCAL AI\n  Answers kept as candidates: "+std::to_string(s.cands.size())+" ("+std::to_string(firm)+" sounded sure, "+std::to_string(hed)+" hedged)\n  Saved to my memory after they held up: "+std::to_string(s.pro.size())+"\n  Thrown away because you objected: "+std::to_string(s.rej.size())+"\n  Code checked offline (never run): "+std::to_string(ok)+" passed, "+std::to_string(bad)+" had problems that became pitfalls I look for\n  Rule: nothing becomes knowledge unless it rests on my notes or web pages, passes the checks, and you did not object; or you say good."; }
static void CleanupAfterUpdate(){ std::error_code ec; fs::path root=exeDir(); int depth=0; (void)depth; for(fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end; !ec&&it!=end; it.increment(ec)){ if(it.depth()>3){ it.disable_recursion_pending(); continue; } std::error_code e2; if(!it->is_regular_file(e2)) continue; fs::path pth=it->path(); if(_wcsicmp(pth.extension().c_str(),L".old")!=0) continue; fs::path base=pth; base.replace_extension(); if(fs::exists(base,e2)) fs::remove(pth,e2); }
    fs::remove_all(appDataDir()/"Updates",ec); }
static void ApplyUpdate(const std::string& outd8){
    std::error_code ec; fs::path src=fs::path(W(outd8)); auto cleanup=[&](){ std::error_code e; fs::remove_all(src,e); fs::remove(src.parent_path()/(src.filename().wstring()+L".zip"),e); };
    fs::path root; for(fs::recursive_directory_iterator it(src,fs::directory_options::skip_permission_denied,ec),end; !ec&&it!=end; it.increment(ec)){ std::error_code e2; if(it->is_regular_file(e2)&&_wcsicmp(it->path().filename().c_str(),L"Poneglyph.exe")==0){ root=it->path().parent_path(); break; } }
    if(root.empty()){ LoungeAppend("The downloaded build has no Poneglyph.exe, so I did not install it. Nothing was changed and the download was deleted.\n\n"); cleanup(); return; }
    pg::PeInfo pe=pg::inspectPe(root/"Poneglyph.exe"); if(!pe.valid||pe.machine!=0x8664||pe.fileSize<300000){ LoungeAppend("The downloaded Poneglyph.exe is not a valid 64-bit program, so I did not install it. Nothing was changed.\n\n"); cleanup(); return; }
    if(g_running||g_mon.on){ LoungeAppend("A game is running, so I will not install the update now. The download was deleted; type  check update  after the game closes.\n\n"); cleanup(); return; }
    std::vector<fs::path> files; for(fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end; !ec&&it!=end; it.increment(ec)){ std::error_code e2; if(it->is_regular_file(e2)) files.push_back(it->path()); }
    if(!Ask("Install the update?","GitHub built and tested a new Poneglyph ("+std::to_string(files.size())+" files, Poneglyph.exe "+std::to_string((unsigned long long)pe.fileSize/1024)+" KB).\n\nInstalling replaces Poneglyph's files in:\n"+pathToUtf8(exeDir())+"\nThen Poneglyph restarts and the old files are deleted. Your settings, Brain, mods and backups are not touched.\n\nInstall now and restart?")){ cleanup(); LoungeAppend("Update not installed; the downloaded files were deleted. Type  check update  to fetch it again.\n\n"); return; }
    LocalStop(); SaveManagerSettings();
    struct Done{ fs::path dest,old; bool had; }; std::vector<Done> done; bool fail=false; std::string why;
    for(auto& f:files){ fs::path rel=fs::relative(f,root,ec); fs::path dest=exeDir()/rel; std::string h1,h2; if(fs::exists(dest,ec)&&fs::file_size(dest,ec)==fs::file_size(f,ec)&&Sha256File(dest,h1)&&Sha256File(f,h2)&&h1==h2) continue;
        fs::create_directories(dest.parent_path(),ec); fs::path old=dest; old+=L".old"; bool had=fs::exists(dest,ec);
        if(had){ fs::remove(old,ec); ec.clear(); fs::rename(dest,old,ec); if(ec){ fail=true; why="could not move aside "+pathToUtf8(dest.filename()); break; } }
        if(!CopyFileW(f.c_str(),dest.c_str(),FALSE)){ fail=true; why="could not copy "+pathToUtf8(dest.filename()); if(had){ std::error_code e3; fs::rename(old,dest,e3); } break; }
        done.push_back({dest,old,had}); }
    if(fail){ for(auto it=done.rbegin();it!=done.rend();++it){ std::error_code e3; fs::remove(it->dest,e3); if(it->had) fs::rename(it->old,it->dest,e3); } cleanup(); LoungeAppend("The update was NOT installed ("+why+"). Everything was put back as it was.\n\n"); return; }
    cleanup(); BrainLearn("what happened with the last Poneglyph update?","A build that GitHub built and tested was installed and Poneglyph restarted ("+std::to_string(done.size())+" files changed).");
    std::wstring exe=(exeDir()/L"Poneglyph.exe").wstring(); std::wstring cmd=L"cmd.exe /d /c ping -n 3 127.0.0.1 >nul & start \"\" \""+exe+L"\" --after-update"; std::vector<wchar_t> cb(cmd.begin(),cmd.end()); cb.push_back(0); STARTUPINFOW si{}; si.cb=sizeof si; PROCESS_INFORMATION pi{};
    if(CreateProcessW(nullptr,cb.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){ CloseHandle(pi.hProcess); CloseHandle(pi.hThread); LoungeAppend("Update installed ("+std::to_string(done.size())+" files). Restarting Poneglyph now...\n\n"); PostMessageW(g_hwnd,WM_CLOSE,0,0); }
    else LoungeAppend("Update installed ("+std::to_string(done.size())+" files), but I could not restart Poneglyph by myself. Close it and open it again.\n\n"); }
static void OnDropdownPick(int id,int i){
    if(TrIsDdId(id)){ TrDropPick(id,i); return; }
    switch(id){
    case C_RES: if(i>=0&&i<6){ g_opt.width=kRes[i].w; g_opt.height=kRes[i].h; } RefreshOptionButtons(); break;
    case C_MSAA: if(i>=0&&i<5) g_opt.msaa=kMsaa[i]; RefreshOptionButtons(); break;
    case C_SHADOW: if(i>=0&&i<6) g_opt.shadow=kShadow[i]; RefreshOptionButtons(); break;
    case C_SUMMARY: if(i>=0&&i<4) g_summarySecs=kSummary[i]; RefreshSettingButtons(); break;
    case C_LOGLEVEL: if(i>=0&&i<4) g_logLevel=i; RefreshSettingButtons(); break;
    case C_THEME: if(i>=0&&i<kThemeCount){ g_theme=i; SaveManagerSettings(); ApplyTheme(); } break;
    case C_FONT: if(i>=0&&i<kFontCount){ g_fontIdx=i; SaveManagerSettings(); ApplyFonts(); RefreshSettingButtons(); ShowPage(g_page); RedrawWindow(g_hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN); } break;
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
    case O_LOUNGE_HELP: ShowHelpTopic(i); break;
    case O_LOUNGE_LANG: g_langIdx=std::clamp(i,0,kLangN-1); SaveManagerSettings(); RefreshLoungeButtons(); break;
    case O_LOUNGE_NET: g_netMode=std::clamp(i,0,3); SaveManagerSettings(); RefreshLoungeButtons(); RefreshEvolution();
        if(g_netMode!=1) LocalStop();
        if((g_netMode==1||g_netMode==2)&&(FindFileIn(LocalAiDir(),L"llama-server.exe",2).empty()||FindModelFile().empty()||!OldModelFiles().empty())) LocalInstall();
        LoungeAppend(g_netMode==0?std::string("Helper: Off. Nothing is sent over the internet and no model runs.\n\n"):g_netMode==1?LocalSetupText():g_netMode==2?LocalSetupText()+std::string("Web is ON too: when I do not know something I search the internet (SearXNG; only your question, private details removed), read the safest pages as plain text, and the local AI writes the answer from them and lists its sources. Every address is safety-checked. Type  web: <question>  to see the raw results instead, then  open N  or  allow N.\n\n"):std::string("Helper: AI service is ON. When I do not know something, I send only your question (private details removed) to the AI service using your own API key; usage is billed to your account. ")+(g_keyEnc.empty()?"You have not saved a key yet. Type  setkey: <your key>  (it is stored encrypted and never shown again).\n\n":"Your saved key will be used. Type  clear key  to delete it.\n\n")); break;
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
    RECT body={0,skyH,vw,rc.bottom}; VGrad(dc,body,RGB(255,247,226),RGB(255,233,184));
    wchar_t jfont[LF_FACESIZE]; PickFace(jfont,{L"Yu Gothic UI",L"Meiryo UI",L"MS UI Gothic"},L"Segoe UI");
    auto mk=[&](const wchar_t* face,int pt,int wt){ return CreateFontW(-MulDiv(pt,g_dpi,72),0,0,0,wt,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,face); };
    HFONT fj=mk(jfont,28,FW_BOLD), fr=mk(g_faceHead,18,FW_BOLD), ft=mk(g_faceBody,12,FW_NORMAL);
    const wchar_t* jp=L"\u4E45\u3057\u3076\u308A\u3060\u306A\u2026 \u9EA6\u308F\u3089"; RECT jr={0,skyH+S(12),vw,skyH+S(60)}; HGDIOBJ of=SelectObject(dc,fj); RECT js=jr; OffsetRect(&js,S(2),S(2)); SetTextColor(dc,RGB(255,224,138)); DrawTextW(dc,jp,-1,&js,DT_CENTER|DT_SINGLELINE|DT_VCENTER); SetTextColor(dc,RGB(179,38,30)); DrawTextW(dc,jp,-1,&jr,DT_CENTER|DT_SINGLELINE|DT_VCENTER);
    SelectObject(dc,fr); SetTextColor(dc,RGB(58,34,5)); RECT rr={0,skyH+S(60),vw,skyH+S(92)}; DrawTextW(dc,L"Hisashiburi dana\u2026 Mugiwara",-1,&rr,DT_CENTER|DT_SINGLELINE|DT_VCENTER);
    SelectObject(dc,ft); SetTextColor(dc,RGB(122,83,32)); RECT tr={0,skyH+S(92),vw,skyH+S(118)}; DrawTextW(dc,L"\u201CIt\u2019s been a while\u2026 Straw Hat.\u201D",-1,&tr,DT_CENTER|DT_SINGLELINE|DT_VCENTER); SelectObject(dc,of); DeleteObject(fj); DeleteObject(fr); DeleteObject(ft);
}
static HBITMAP g_welcomeBmp=nullptr;
static LRESULT CALLBACK WelcomeProc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_ERASEBKGND: return 1;
    case WM_TIMER: DestroyWindow(h); return 0;                       // quiet fallback: closes itself after 10 seconds if you do nothing
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); RECT rc; GetClientRect(h,&rc);
        if(!g_welcomeBmp){ HDC mem=CreateCompatibleDC(dc); g_welcomeBmp=CreateCompatibleBitmap(dc,rc.right,rc.bottom); HGDIOBJ ob=SelectObject(mem,g_welcomeBmp);   // drawn ONCE, then only copied: no animation, no stutter
            PaintWelcome(mem,rc,0.0); HPEN pn=CreatePen(PS_SOLID,S(3),RGB(255,224,138)); HGDIOBJ op=SelectObject(mem,pn), obr=SelectObject(mem,GetStockObject(NULL_BRUSH)); int r=S(26); RoundRect(mem,1,1,rc.right-1,rc.bottom-1,r,r); SelectObject(mem,obr); SelectObject(mem,op); DeleteObject(pn); SelectObject(mem,ob); DeleteDC(mem); }
        HDC mem=CreateCompatibleDC(dc); HGDIOBJ ob=SelectObject(mem,g_welcomeBmp); BitBlt(dc,0,0,rc.right,rc.bottom,mem,0,0,SRCCOPY); SelectObject(mem,ob); DeleteDC(mem); EndPaint(h,&ps); return 0; }
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_KEYDOWN: DestroyWindow(h); return 0;   // a click anywhere on it, or any key, closes it
    case WM_ACTIVATE: if(LOWORD(w)==WA_INACTIVE) DestroyWindow(h); return 0;                  // clicking anywhere else on the screen closes it too
    case WM_DESTROY: KillTimer(h,1); if(g_welcomeBmp){ DeleteObject(g_welcomeBmp); g_welcomeBmp=nullptr; } g_welcomeWnd=nullptr; return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
static void ShowWelcome(){
    if(g_welcomeWnd) return; int w=S(640), hgt=S(430); RECT pr; GetWindowRect(g_hwnd,&pr); int x=pr.left+((pr.right-pr.left)-w)/2, y=pr.top+((pr.bottom-pr.top)-hgt)/2;
    g_welcomeStart=GetTickCount64(); PgPlay(IDW_PG_WELCOME); g_welcomeWnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,L"PGWelcome",L"Poneglyph",WS_POPUP,x,y,w,hgt,g_hwnd,nullptr,g_inst,nullptr); if(!g_welcomeWnd) return;
    { int pref=2; COLORREF nob=0xFFFFFFFE; bool smooth=SUCCEEDED(DwmSetWindowAttribute(g_welcomeWnd,33,&pref,sizeof pref)); DwmSetWindowAttribute(g_welcomeWnd,34,&nob,sizeof nob);   // Windows 11: smooth rounded corners, no extra border
      if(!smooth){ HRGN rg=CreateRoundRectRgn(0,0,w+1,hgt+1,S(26),S(26)); SetWindowRgn(g_welcomeWnd,rg,TRUE); } }
    ShowWindow(g_welcomeWnd,SW_SHOW); SetForegroundWindow(g_welcomeWnd); SetFocus(g_welcomeWnd); SetTimer(g_welcomeWnd,1,10000,nullptr);
}
// ---- window caption (our own title bar so the theme reaches the border and the three buttons)
static RECT CapBtn(int i,const RECT& rc){ int w=S(46); RECT r={rc.right-w*(3-i),0,rc.right-w*(2-i),TB()}; return r; }
static void PaintCaption(HDC dc,const RECT& rc){
    RECT cb={0,0,rc.right,TB()}; Fill(dc,cb,Mix(T().sidebar,T().panelLo,0.5)); HPEN fp=CreatePen(PS_SOLID,1,Mix(T().border,T().frame,0.20)); HGDIOBJ op=SelectObject(dc,fp); MoveToEx(dc,0,TB()-1,nullptr); LineTo(dc,rc.right,TB()-1); SelectObject(dc,op); DeleteObject(fp);
    HICON ic=(HICON)SendMessageW(g_hwnd,WM_GETICON,ICON_SMALL,0); if(ic) DrawIconEx(dc,S(12),(TB()-S(16))/2,ic,S(16),S(16),0,nullptr,DI_NORMAL);
    SetBkMode(dc,TRANSPARENT); SelectObject(dc,g_fSmall); SetTextColor(dc,T().dim); RECT tr={S(36),0,rc.right-S(150),TB()}; DrawTextW(dc,L"Poneglyph Mod Loader",-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    const int codes[3]={HTMINBUTTON,HTMAXBUTTON,HTCLOSE};
    for(int i=0;i<3;i++){ RECT b=CapBtn(i,rc); bool hot=g_capHover==codes[i]; COLORREF glyph=T().text;
        if(hot){ Fill(dc,b,i==2?T().danger:Mix(T().panelHi,T().accent,0.24)); glyph=i==2?RGB(255,255,255):T().accent; }
        HPEN gp=CreatePen(PS_SOLID,std::max(1,S(1)+S(1)/2),glyph); HGDIOBJ o2=SelectObject(dc,gp),ob=SelectObject(dc,GetStockObject(NULL_BRUSH)); int cx=(b.left+b.right)/2, cy=(b.top+b.bottom)/2, q=S(6);
        if(i==0){ MoveToEx(dc,cx-q,cy,nullptr); LineTo(dc,cx+q,cy); }
        else if(i==1){ if(IsZoomed(g_hwnd)){ Rectangle(dc,cx-q+S(2),cy-q,cx+q,cy+q-S(2)); Rectangle(dc,cx-q,cy-q+S(2),cx+q-S(2),cy+q); } else Rectangle(dc,cx-q,cy-q,cx+q,cy+q); }
        else { MoveToEx(dc,cx-q,cy-q,nullptr); LineTo(dc,cx+q,cy+q); MoveToEx(dc,cx+q,cy-q,nullptr); LineTo(dc,cx-q,cy+q); }
        SelectObject(dc,o2); SelectObject(dc,ob); DeleteObject(gp); }
}
// ---- hover tracking for every custom button (nav items, tabs, buttons): the text lights up in the theme colour
static LRESULT CALLBACK BtnProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_ERASEBKGND) return 1;   // the button paints its whole face itself: never let Windows flash its own background first
    if(m==WM_MOUSEMOVE){ int id=GetDlgCtrlID(h); if(g_hover!=id){ int old=g_hover; g_hover=id; FadeKick(old,id); TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,h,0}; TrackMouseEvent(&t); InvalidateRect(h,nullptr,FALSE); { RECT cr; GetClientRect(g_hwnd,&cr); RECT ib={S(10),cr.bottom-S(134),S(206),cr.bottom-S(10)}; InvalidateRect(g_hwnd,&ib,FALSE); } if(old){ if(HWND oh=GetDlgItem(g_hwnd,old)) InvalidateRect(oh,nullptr,FALSE); } } }
    else if(m==WM_MOUSELEAVE){ int id=GetDlgCtrlID(h); if(g_hover==id){ g_hover=0; FadeKick(id,0); } InvalidateRect(h,nullptr,FALSE); { RECT cr; GetClientRect(g_hwnd,&cr); RECT ib={S(10),cr.bottom-S(134),S(206),cr.bottom-S(10)}; InvalidateRect(g_hwnd,&ib,FALSE); } }
    else if(m==WM_NCDESTROY) RemoveWindowSubclass(h,BtnProc,2);
    return DefSubclassProc(h,m,w,l);
}
static bool IsDropdownId(int id){
    if(TrIsDdId(id)) return true;
    switch(id){ case C_RENDERER: case C_RES: case C_MSAA: case C_SHADOW: case C_SUMMARY: case C_LOGLEVEL: case C_THEME: case C_FONT: case C_FSIZE:
    case O_FULLSCREEN: case O_VOICEJP: case O_DECIDE: case O_FPS: case O_ANISO: case O_VSYNC: case O_FPSCAP: case O_MAPSIZE: case O_DISPMODE: case O_MONITOR: case O_REFRESH: case O_TRIPLE: case O_MIPBIAS: case O_PLAYHZ:
    case T_ENABLED: case T_LOADADDONS: case T_FRAMESTATS: case T_BOLD: case T_WELCOME: case T_TRAY: case T_EXPLAIN: case H_VOICE: case O_LOUNGE_WHO: case O_LOUNGE_LEARN: case O_LOUNGE_NET: case O_LOUNGE_LANG: case O_LOUNGE_HELP: return true; }
    return false; }
// the running light that travels around the border of "Train Brain Now" while the Brain studies and trains
static void DrawBorderRunner(HDC dc,RECT r,COLORREF col,double phase){
    InflateRect(&r,-1,-1); int rad=S(8); const int N=120; std::vector<POINT> p; double W=(double)(r.right-r.left)-2*rad, H=(double)(r.bottom-r.top)-2*rad; double arc=3.14159265*rad/2, per=2*W+2*H+4*arc; if(W<1||H<1) return;
    auto at=[&](double d)->POINT{ d=std::fmod(d,per); if(d<0) d+=per; double x,y;
        if(d<W){ x=r.left+rad+d; y=r.top; } else if((d-=W)<arc){ double a=d/rad; x=r.right-rad+std::sin(a)*rad; y=r.top+rad-std::cos(a)*rad; }
        else if((d-=arc)<H){ x=r.right; y=r.top+rad+d; } else if((d-=H)<arc){ double a=d/rad; x=r.right-rad+std::cos(a)*rad; y=r.bottom-rad+std::sin(a)*rad; }
        else if((d-=arc)<W){ x=r.right-rad-d; y=r.bottom; } else if((d-=W)<arc){ double a=d/rad; x=r.left+rad-std::sin(a)*rad; y=r.bottom-rad+std::cos(a)*rad; }
        else if((d-=arc)<H){ x=r.left; y=r.bottom-rad-d; } else { d-=H; double a=d/rad; x=r.left+rad-std::cos(a)*rad; y=r.top+rad-std::sin(a)*rad; } POINT q={(LONG)(x+0.5),(LONG)(y+0.5)}; return q; };
    double len=per*0.28, start=phase*per; for(int i=0;i<=N;i++) p.push_back(at(start+len*i/N));
    LOGBRUSH lb{BS_SOLID,col,0}; HPEN pen=ExtCreatePen(PS_GEOMETRIC|PS_SOLID|PS_ENDCAP_ROUND|PS_JOIN_ROUND,S(3),&lb,0,nullptr); HGDIOBJ op=SelectObject(dc,pen); Polyline(dc,p.data(),(int)p.size()); SelectObject(dc,op); DeleteObject(pen); }
static void DrawOwnerBase(DRAWITEMSTRUCT* d);
static void DrawOwnerPaint(DRAWITEMSTRUCT* d){
    const int gid=(int)d->CtlID;
    if(gid==ID_GRP0||gid==ID_GRP1||(gid>=ID_SEC0&&gid<ID_SEC0+kSecN)){
        HDC dc=d->hDC; RECT r=d->rcItem; const bool head=gid<ID_SEC0, on=!head&&g_navSec==gid-ID_SEC0, open=head&&g_navGroup==gid-ID_GRP0, hot=g_hover==gid;
        Fill(dc,r,T().sidebar); SetBkMode(dc,TRANSPARENT);
        if(head||on||hot) RoundPanel(dc,r,head?T().panelLo:Mix(T().sidebar,T().accent,on?0.16:0.08),head?T().panelLo:Mix(T().sidebar,T().accent,on?0.16:0.08),head?(hot?T().accent:T().border):Mix(T().sidebar,T().accent,0.18),S(8));
        HGDIOBJ of=SelectObject(dc,head?g_fBold:g_fBody); SetTextColor(dc,head?T().accent:on?T().text:T().dim);
        wchar_t t[64]={0}; GetWindowTextW(d->hwndItem,t,63); RECT tr=r; tr.left+=head?S(12):S(24); DrawTextW(dc,t,-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        if(head){ RECT ar=r; ar.right-=S(10); DrawTextW(dc,open?L"\x25BE":L"\x25B8",-1,&ar,DT_RIGHT|DT_VCENTER|DT_SINGLELINE); }
        SelectObject(dc,of); return; }
    DrawOwnerBase(d);
    if((int)d->CtlID==O_LOUNGE_WHO){ HPEN pn=CreatePen(PS_SOLID,2,SpeakerCol(std::clamp(g_loungeWho,0,2))); HGDIOBJ op=SelectObject(d->hDC,pn),ob=SelectObject(d->hDC,GetStockObject(NULL_BRUSH)); RoundRect(d->hDC,d->rcItem.left+1,d->rcItem.top+1,d->rcItem.right-1,d->rcItem.bottom-1,S(8),S(8)); SelectObject(d->hDC,ob); SelectObject(d->hDC,op); DeleteObject(pn); } if((int)d->CtlID==g_busyBtn&&g_busyBtn&&g_brainBusy) DrawBorderRunner(d->hDC,d->rcItem,T().accent,(double)(GetTickCount()%1600)/1600.0); }
static void DrawOwnerBase(DRAWITEMSTRUCT* d);
static void DrawOwner(DRAWITEMSTRUCT* d){
    const RECT rc=d->rcItem; const int w=rc.right-rc.left, h=rc.bottom-rc.top; if(w<=0||h<=0) return;
    HDC mem=CreateCompatibleDC(d->hDC); HBITMAP bm=mem?CreateCompatibleBitmap(d->hDC,rc.right,rc.bottom):nullptr; if(!bm){ if(mem) DeleteDC(mem); DrawOwnerPaint(d); return; }
    HGDIOBJ ob=SelectObject(mem,bm); HGDIOBJ of=SelectObject(mem,GetCurrentObject(d->hDC,OBJ_FONT)); DRAWITEMSTRUCT copy=*d; copy.hDC=mem; DrawOwnerPaint(&copy);
    BitBlt(d->hDC,rc.left,rc.top,w,h,mem,rc.left,rc.top,SRCCOPY); SelectObject(mem,of); SelectObject(mem,ob); DeleteObject(bm); DeleteDC(mem); }
static void DrawOwnerBase(DRAWITEMSTRUCT* d){
    int id=(int)d->CtlID; HDC dc=d->hDC; RECT r=d->rcItem; if(id==ID_MEMCARD){ DrawMemCard(d); return; } if(id==ID_HERO){ DrawHero(d); return; }
    if(id==ID_QUICKPLAY){ bool pr=(d->itemState&ODS_SELECTED)!=0, ho=(g_hover==id); Fill(dc,r,T().sidebar); COLORREF a=Mix(T().accent,RGB(255,255,255),ho?0.20:0.08), b=Mix(T().accent,RGB(0,0,0),pr?0.30:0.12);
        RoundPanel(dc,r,a,b,Mix(T().accent,RGB(255,255,255),0.40),S(10)); SetBkMode(dc,TRANSPARENT); int cx=r.left+S(34), cy=(r.top+r.bottom)/2, t=S(9); POINT tri[3]={{cx-t/2,cy-t},{cx-t/2,cy+t},{cx+t,cy}};
        HBRUSH tbr=CreateSolidBrush(T().accentText); HPEN tp=CreatePen(PS_NULL,0,0); HGDIOBJ ob=SelectObject(dc,tbr),op=SelectObject(dc,tp); Polygon(dc,tri,3); SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(tbr); DeleteObject(tp);
        RECT tr=r; tr.left+=S(58); SelectObject(dc,g_fTitle); SetTextColor(dc,T().accentText); DrawTextW(dc,L"Play",-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE); return; }

    bool pressed=(d->itemState&ODS_SELECTED)!=0, dis=(d->itemState&ODS_DISABLED)!=0, hot=(id==g_hover); wchar_t txt[160]; GetWindowTextW(d->hwndItem,txt,160);
    bool isDD=IsDropdownId(id); bool nav=id>=ID_NAV&&id<ID_NAV+PG_COUNT, tab=(id>=ID_PROFILE&&id<ID_PROFILE+3)||(id>=B_SOG_TAB0&&id<=B_SOG_TAB3), tog=g_toggle.count(id)>0&&!isDD; SetBkMode(dc,TRANSPARENT);
    if(id>=H_SEC1&&id<=H_SEC4){ Fill(dc,r,T().bg); SelectObject(dc,g_fBold); SetTextColor(dc,T().accent); RECT htr=r; htr.left+=S(2); DrawTextW(dc,txt,-1,&htr,DT_LEFT|DT_VCENTER|DT_SINGLELINE); SIZE sz{}; GetTextExtentPoint32W(dc,txt,(int)wcslen(txt),&sz);
        HPEN lp=CreatePen(PS_SOLID,1,T().border); HGDIOBJ op2=SelectObject(dc,lp); int ly=(r.top+r.bottom)/2; MoveToEx(dc,r.left+S(2)+sz.cx+S(12),ly,nullptr); LineTo(dc,r.right-S(2),ly); SelectObject(dc,op2); DeleteObject(lp); return; }
    if(tog){ Fill(dc,r,T().bg); RECT bx={r.left+S(4),r.top+(r.bottom-r.top-S(22))/2,r.left+S(42),0}; bx.bottom=bx.top+S(22); bool on=g_toggle[id];
        HBRUSH bg=CreateSolidBrush(on?T().accent:T().sidebar); HPEN pen=CreatePen(PS_SOLID,1,on?T().accent:(hot?T().accent:T().border)); HGDIOBJ op=SelectObject(dc,pen),ob=SelectObject(dc,bg); RoundPanel(dc,bx,on?T().accent:T().sidebar,on?T().accent:T().sidebar,on?T().accent:(hot?T().accent:T().border),S(22)); SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(pen); DeleteObject(bg);
        int kn=S(16), kx=on?bx.right-kn-S(3):bx.left+S(3); HBRUSH kb=CreateSolidBrush(on?T().accentText:T().dim); HPEN kp=CreatePen(PS_NULL,0,0); op=SelectObject(dc,kp); ob=SelectObject(dc,kb); Ellipse(dc,kx,bx.top+S(3),kx+kn,bx.top+S(3)+kn); SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(kb); DeleteObject(kp);
        RECT tr=r; tr.left=bx.right+S(12); SelectObject(dc,g_fBody); SetTextColor(dc,hot?T().accent:T().text); DrawTextW(dc,txt,-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE); if((d->itemState&ODS_FOCUS)&&!(d->itemState&ODS_NOFOCUSRECT)) FocusRing(dc,r); return; }
    if(nav){
        int idx=id-ID_NAV; bool sel=idx==g_page;
        Fill(dc,r,T().sidebar);
        if(sel){
            RoundPanel(dc,r,Mix(T().sidebar,T().accent,0.14),Mix(T().sidebar,T().accent,0.14),Mix(T().border,T().accent,0.40),S(8));
            RECT pill={r.left+S(4),r.top+S(7),r.left+S(7),r.bottom-S(7)};
            RoundPanel(dc,pill,T().accent,T().accent,T().accent,S(3));
        } else if(pressed){
            RoundPanel(dc,r,Mix(T().sidebar,T().panelHi,0.50),Mix(T().sidebar,T().panelHi,0.50),T().border,S(8));
        } else if(FadeOf(id)>0.02f){
            float nf=FadeOf(id); RoundPanel(dc,r,Mix(T().sidebar,T().accent,0.08*nf),Mix(T().sidebar,T().accent,0.08*nf),Mix(T().sidebar,T().accent,0.16*nf),S(8));
        }
        COLORREF ic=sel?T().accent:(hot?T().accent:T().header);
        DrawIconKind(dc,idx,r.left+S(28),(r.top+r.bottom)/2,S(18),ic);
        RECT tr=r; tr.left+=S(54);
        SelectObject(dc,sel?g_fHead:g_fBody);
        SetTextColor(dc,sel?T().text:(hot?T().accent:T().text));
        DrawTextW(dc,txt,-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
        return;
    }
    if(tab){
        bool sel=(id>=B_SOG_TAB0&&id<=B_SOG_TAB3)?(id-B_SOG_TAB0)==g_sogTab:(id-ID_PROFILE)==g_cur;
        Fill(dc,r,Mix(T().sidebar,T().panelLo,0.5));
        COLORREF fillTop=sel?Mix(T().panelHi,T().accent,0.16):Mix(T().sidebar,T().panelLo,0.45);
        COLORREF fillBot=fillTop;
        COLORREF brd=sel?Mix(T().border,T().accent,0.55):(hot?T().accent:Mix(T().border,T().panelHi,0.30));
        RoundPanel(dc,r,fillTop,fillBot,brd,S(8));
        if(sel){
            int barW=std::min(S(48),(int)(r.right-r.left)/3);
            int cx=(r.left+r.right)/2;
            RECT ind={cx-barW/2,r.bottom-S(4),cx+barW/2,r.bottom-S(1)};
            RoundPanel(dc,ind,T().accent,T().accent,T().accent,S(3));
        }
        RECT tr=r; InflateRect(&tr,-S(8),-S(2));
        SelectObject(dc,sel?g_fHead:g_fBody);
        SetTextColor(dc,sel?T().text:(hot?T().accent:T().dim));
        RECT calc=tr; DrawTextW(dc,txt,-1,&calc,DT_CALCRECT|DT_WORDBREAK|DT_CENTER);
        int hh=calc.bottom-calc.top; tr.top+=((tr.bottom-tr.top)-hh)/2;
        DrawTextW(dc,txt,-1,&tr,DT_CENTER|DT_WORDBREAK);
        return;
    }
    if(isDD){ Fill(dc,r,T().bg); bool open=(g_ddWnd&&g_dd.id==id); COLORREF ddFill=hot?Mix(T().sidebar,T().panelHi,0.35):T().sidebar; RoundPanel(dc,r,ddFill,ddFill,(hot||open)?T().accent:Mix(T().border,T().panelHi,0.35),S(6)); RECT tr=r; tr.left+=S(14); tr.right-=S(34); SelectObject(dc,g_fBody); SetTextColor(dc,dis?T().dim:((hot||open)?T().accent:T().text)); DrawTextW(dc,txt,-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_END_ELLIPSIS);
        HPEN cp=CreatePen(PS_SOLID,S(2),(hot||open)?T().accent:T().dim); HGDIOBJ op=SelectObject(dc,cp); int cx=r.right-S(18), cy=(r.top+r.bottom)/2; MoveToEx(dc,cx-S(5),cy-S(2),nullptr); LineTo(dc,cx,cy+S(3)); LineTo(dc,cx+S(5),cy-S(2)); SelectObject(dc,op); DeleteObject(cp); return; }
    bool fillNext=(id==g_nextStep)||id==B_SAVE_SETTINGS||id==B_OPT_SAVE; bool key=(id==B_CHOOSE_EXE||id==B_LAUNCH||id==B_INSTALL_ENGINE);
    Fill(dc,r,T().bg); float fv=fillNext?0.0f:std::max(key?1.0f:0.0f,FadeOf(id)); Chrome(dc,r,pressed,false,dis,fillNext,false,fv);
    SelectObject(dc,(fillNext||key)?g_fHead:g_fBody); SetTextColor(dc,dis?T().dim:(fillNext?T().accentText:Mix(T().text,T().accent,fv))); RECT tr=r; InflateRect(&tr,-S(8),0);
    DrawTextW(dc,txt,-1,&tr,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); if((d->itemState&ODS_FOCUS)&&!(d->itemState&ODS_NOFOCUSRECT)) FocusRing(dc,r);
}
static void PaintHeader(HWND h,HDC dc){
    RECT rc; GetClientRect(h,&rc); Fill(dc,rc,Mix(T().sidebar,T().panelLo,0.5)); SetBkMode(dc,TRANSPARENT); HGDIOBJ of=SelectObject(dc,g_fHead); SetTextColor(dc,T().header);
    int n=Header_GetItemCount(h); HPEN pen=CreatePen(PS_SOLID,1,T().border); HGDIOBJ op=SelectObject(dc,pen);
    for(int i=0;i<n;i++){ RECT ir; Header_GetItemRect(h,i,&ir); wchar_t buf[128]={0}; HDITEMW hi{}; hi.mask=HDI_TEXT; hi.pszText=buf; hi.cchTextMax=128; Header_GetItem(h,i,&hi); RECT tr=ir; tr.left+=S(8); tr.right-=S(4); DrawTextW(dc,buf,-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); }
    MoveToEx(dc,0,rc.bottom-1,nullptr); LineTo(dc,rc.right,rc.bottom-1);   // one hairline under the header, no vertical grid lines
    SelectObject(dc,op); DeleteObject(pen); SelectObject(dc,of);
}
static LRESULT CALLBACK HeaderProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_ERASEBKGND) return 1;
    if(m==WM_PRINTCLIENT||m==WM_PRINT){ PaintHeader(h,(HDC)w); return 0; }   // the window is double-buffered by Windows, which asks for this: draw the same dark header, never the default one
    if(m==WM_PAINT){ PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); RECT rc; GetClientRect(h,&rc);
        HDC mem=CreateCompatibleDC(dc); HBITMAP bm=CreateCompatibleBitmap(dc,std::max(1,(int)rc.right),std::max(1,(int)rc.bottom)); HGDIOBJ ob=SelectObject(mem,bm);
        PaintHeader(h,mem); BitBlt(dc,0,0,rc.right,rc.bottom,mem,0,0,SRCCOPY); SelectObject(mem,ob); DeleteObject(bm); DeleteDC(mem); EndPaint(h,&ps); return 0; }
    if(m==WM_NCDESTROY) RemoveWindowSubclass(h,HeaderProc,1);
    return DefSubclassProc(h,m,w,l);
}
// ------------------------------------------------------------------ construction and layout
enum { ID_LIST_ADDONS=300, ID_LIST_BACKUPS=301, ID_EDIT=310 };
static HWND MakeBtn(int page,int id,const wchar_t* text){ HWND b=CreateWindowExW(0,L"BUTTON",text,WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)id,g_inst,nullptr); SetWindowSubclass(b,BtnProc,2,0); g_pages[page].buttons.push_back(b); return b; }
static HWND MakeRich(int id){ HWND rh=CreateWindowExW(0,MSFTEDIT_CLASS,L"",WS_CHILD|WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|ES_NOHIDESEL,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)id,g_inst,nullptr); if(rh) SetWindowTheme(rh,L"DarkMode_Explorer",nullptr); return rh; }   // dark scrollbars
static void ThemeLists(){
    for(int pg:{PG_ADDONS,PG_BACKUPS}){ HWND lv=g_pages[pg].main; if(!lv) continue; ListView_SetBkColor(lv,T().listAlt); ListView_SetTextBkColor(lv,T().listAlt); ListView_SetTextColor(lv,T().text); HIMAGELIST rowH=ImageList_Create(1,S(28),ILC_COLOR32,1,1); if(rowH){ HIMAGELIST oldIl=ListView_SetImageList(lv,rowH,LVSIL_SMALL); if(oldIl) ImageList_Destroy(oldIl); } }   // taller, calmer rows
}
static bool FontExists(const wchar_t* face){
    bool found=false; LOGFONTW lf{}; lf.lfCharSet=DEFAULT_CHARSET; lstrcpynW(lf.lfFaceName,face,LF_FACESIZE); HDC dc=GetDC(nullptr);
    EnumFontFamiliesExW(dc,&lf,[](const LOGFONTW*,const TEXTMETRICW*,DWORD,LPARAM p)->int{ *(bool*)p=true; return 0; },(LPARAM)&found,0); ReleaseDC(nullptr,dc); return found;
}
static void PickFace(wchar_t* out,std::initializer_list<const wchar_t*> c,const wchar_t* fallback){ for(auto f:c) if(FontExists(f)){ lstrcpyW(out,f); return; } lstrcpyW(out,fallback); }
static void LoadBundledFonts(){   // Google Fonts embedded in Poneglyph.exe (SIL Open Font License), or a Fonts folder next to it - loaded for this program only
    fs::path cache=appDataDir()/"Fonts"; static const char* kFiles[7]={"inter.ttf","exo2.ttf","rajdhani.ttf","chakrapetch.ttf","nunito.ttf","cinzel.ttf","cinzel-regular.ttf"};   // 206 = Cinzel Bold, 207 = Cinzel Regular (same family name)
    for(int id=201;id<=207;id++){ int k=id-201, ni=std::min(k,kFontCount-1);
        HRSRC r=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA); if(!r){ g_mlog.log(LogLevel::Info,"font %s: not inside this build",kFiles[k]); continue; }
        HGLOBAL g=LoadResource(nullptr,r); void* data=g?LockResource(g):nullptr; DWORD sz=SizeofResource(nullptr,r);
        if(!data||!sz){ g_mlog.log(LogLevel::Warn,"font %s: embedded data could not be read",kFiles[k]); continue; }
        DWORD n=0; SetLastError(0); HANDLE h=AddFontMemResourceEx(data,sz,nullptr,&n); DWORD err=h?0:GetLastError(); bool seen=h&&FontExists(kFontNames[ni]); int viaFile=0;
        if(!seen){ fs::path fp=cache/kFiles[k]; if(writeFileAtomic(fp,std::string((const char*)data,sz))) viaFile=AddFontResourceExW(fp.c_str(),FR_PRIVATE,nullptr); }   // fallback: register a private copy from a file
        g_mlog.log(LogLevel::Info,"font %s: memory=%s (fonts %lu, error %lu), visible=%s, file fallback=%d",kFiles[k],h?"added":"refused",(unsigned long)n,(unsigned long)err,FontExists(kFontNames[ni])?"yes":"no",viaFile); }
    std::error_code ec; fs::path d=exeDir()/"Fonts"; if(!fs::is_directory(d,ec)) return;
    for(auto& e:fs::directory_iterator(d,ec)){ auto ext=toLower(pathToUtf8(e.path().extension())); if(ext==".ttf"||ext==".otf") AddFontResourceExW(e.path().c_str(),FR_PRIVATE,nullptr); }
}
static void LogFontStatus(){ std::string t; for(int k=0;k<kFontCount;k++) t+=U(kFontNames[k])+(FontExists(kFontNames[k])?"=available ":"=NOT AVAILABLE "); g_mlog.log(LogLevel::Info,"fonts: %s",t.c_str()); }
// first installed font family whose name starts with `prefix` (variable fonts can be listed under a slightly different family name)
static bool FindFamilyStartingWith(const wchar_t* prefix,wchar_t* out){
    struct Ctx{ const wchar_t* p; wchar_t* o; bool found; } cx{prefix,out,false}; LOGFONTW lf{}; lf.lfCharSet=DEFAULT_CHARSET; HDC dc=GetDC(nullptr);
    EnumFontFamiliesExW(dc,&lf,[](const LOGFONTW* l,const TEXTMETRICW*,DWORD,LPARAM p)->int{ Ctx* c=(Ctx*)p; if(!c->found&&_wcsnicmp(l->lfFaceName,c->p,wcslen(c->p))==0){ lstrcpynW(c->o,l->lfFaceName,LF_FACESIZE); c->found=true; } return 1; },(LPARAM)&cx,0);
    ReleaseDC(nullptr,dc); return cx.found;
}
// true if this font really paints visible letters (guards the sidebar name against a font that loads but draws nothing)
static bool FontDrawsInk(HFONT f,const wchar_t* t){
    HDC sd=GetDC(nullptr); HDC m=CreateCompatibleDC(sd); HBITMAP bm=CreateCompatibleBitmap(sd,300,70); HGDIOBJ ob=SelectObject(m,bm);
    RECT r={0,0,300,70}; FillRect(m,&r,(HBRUSH)GetStockObject(BLACK_BRUSH)); HGDIOBJ of=SelectObject(m,f); SetBkMode(m,TRANSPARENT); SetTextColor(m,RGB(255,255,255));
    DrawTextW(m,t,-1,&r,DT_LEFT|DT_VCENTER|DT_SINGLELINE); bool ink=false;
    for(int y=0;y<70&&!ink;y++) for(int x=0;x<300;x++) if(GetPixel(m,x,y)!=0){ ink=true; break; }
    SelectObject(m,of); SelectObject(m,ob); DeleteObject(bm); DeleteDC(m); ReleaseDC(nullptr,sd); return ink;
}
static void ApplyFonts(){
    if(g_fBody){ DeleteObject(g_fBody); DeleteObject(g_fBold); DeleteObject(g_fTitle); DeleteObject(g_fSmall); DeleteObject(g_fText); DeleteObject(g_fMono); DeleteObject(g_fHead); }
    if(g_fBrand){ DeleteObject(g_fBrand); g_fBrand=nullptr; }
    if(FontExists(kFontNames[g_fontIdx])){ lstrcpyW(g_faceBody,kFontNames[g_fontIdx]); } else PickFace(g_faceBody,{L"Segoe UI Variable Text",L"Segoe UI"},L"Tahoma");
    lstrcpyW(g_faceHead,g_faceBody); PickFace(g_faceMono,{L"Cascadia Mono",L"Cascadia Code",L"Consolas"},L"Courier New");
    double k=kSizeTenths[g_sizeIdx]/100.0; int wBody=g_bold?FW_SEMIBOLD:FW_NORMAL, wBold=g_bold?FW_EXTRABOLD:FW_SEMIBOLD;
    auto mk=[&](const wchar_t* face,int tenths,int wt){ return CreateFontW(-MulDiv((int)(tenths*k),g_dpi,720),0,0,0,wt,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,face); };
    g_fBody=mk(g_faceBody,100,wBody); g_fBold=mk(g_faceBody,100,wBold); g_fTitle=mk(g_faceHead,160,wBold); g_fHead=mk(g_faceHead,100,wBold); g_fSmall=mk(g_faceBody,90,wBody); g_fText=mk(g_faceBody,105,wBody); g_fMono=mk(g_faceMono,100,FW_NORMAL);
    auto mkBrand=[&](const wchar_t* face){ return CreateFontW(-MulDiv(15,g_dpi,72),0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,face); };
    wchar_t brandFace[LF_FACESIZE]={0}; if(FontExists(L"Cinzel")) lstrcpyW(brandFace,L"Cinzel"); else FindFamilyStartingWith(L"Cinzel",brandFace);
    g_fBrand=mkBrand(brandFace[0]?brandFace:g_faceHead);   // sidebar brand name only
    bool brandInk=g_fBrand&&FontDrawsInk(g_fBrand,L"PONEGLYPH");
    g_mlog.log(LogLevel::Info,"sidebar name font: wanted Cinzel, found='%s', draws letters=%s",U(std::wstring(brandFace)).c_str(),brandInk?"yes":"no");
    if(!brandInk){ if(g_fBrand) DeleteObject(g_fBrand); g_fBrand=mkBrand(g_faceHead); g_mlog.log(LogLevel::Warn,"sidebar name: Cinzel not usable - the normal heading font is used"); }
    EnumChildWindows(g_hwnd,[](HWND c,LPARAM)->BOOL{ SendMessageW(c,WM_SETFONT,(WPARAM)g_fBody,TRUE); return TRUE; },0);
    for(int pg:{PG_ADDONS,PG_BACKUPS}){ HWND lv=g_pages[pg].main; if(lv) SendMessageW(ListView_GetHeader(lv),WM_SETFONT,(WPARAM)g_fBold,TRUE); }
    SendMessageW(g_status,WM_SETFONT,(WPARAM)g_fSmall,TRUE);
}
static void ApplyTheme(){
    if(g_brBg){ DeleteObject(g_brBg); DeleteObject(g_brSide); DeleteObject(g_brEdit); } g_brBg=CreateSolidBrush(T().bg); g_brSide=CreateSolidBrush(T().sidebar); g_brEdit=CreateSolidBrush(T().listAlt);
    ThemeLists(); HICON ic=(HICON)LoadImageW(g_inst,MAKEINTRESOURCEW(IDI_PG_SILVER),IMAGE_ICON,0,0,LR_DEFAULTSIZE); if(ic) SendMessageW(g_hwnd,WM_SETICON,ICON_BIG,(LPARAM)ic);
    HICON sm=(HICON)LoadImageW(g_inst,MAKEINTRESOURCEW(IDI_PG_SILVER),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0); if(sm) SendMessageW(g_hwnd,WM_SETICON,ICON_SMALL,(LPARAM)sm);
    ApplyWindowShape(); RefreshSettingButtons(); ShowPage(g_page); RedrawWindow(g_hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);
    if(HWND tp=FindWindowW(L"PGTradePanel",nullptr)) RedrawWindow(tp,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);   // the Trading panel and overlay follow the chosen theme too
    if(HWND hu=FindWindowW(L"PGTradeHud",nullptr)) InvalidateRect(hu,nullptr,FALSE);
}
static std::string SettingsHelp(){ std::string t="SETTINGS\n\nLook settings (theme, font, size, bold, welcome note) are for Poneglyph itself. The other settings are stored for each game in that game's .Poneglyph folder and apply the next time the game starts.\n\n  Poneglyph engine OFF - Poneglyph only passes the game's graphics straight to Windows. Nothing else runs.\n  Load add-ons OFF - no mods (.asi/.dll) are loaded.\n  Frame statistics - a tiny recorder writes one summary line every few seconds. OFF by default; there is no per-frame logging.\n  Hide in tray while playing - after you press Play, Poneglyph hides in the tray and uses no CPU, then shows itself again when the game ends. OFF by default.\n  Explain how the game ended - after the game closes, Poneglyph says in plain words how it ended and what Windows recorded. It never polls or samples while you play.\n\nPress Save Settings to keep your changes."; if(!g_pcSpecs.empty()) t+="\n\nYOUR PC (scanned when you pressed Scan; read only, kept in this window, sent nowhere)\n"+g_pcSpecs; return t; }
static void ShowPcSpecs(){ g_pcSpecs=PcSpecsText(); if(g_page==PG_SETTINGS) SetMain(PG_SETTINGS,SettingsHelp()); }
struct HdrInfo { std::vector<std::wstring> t; std::vector<int> w; HWND strip=nullptr; }; static HdrInfo g_hi[PG_COUNT];
static void Layout();
static void SogApplyTab(){ for(HWND b:g_pages[PG_SOGEKING].buttons){ int id=GetDlgCtrlID(b); int t=SogTabOf(id); bool vis=(g_page==PG_SOGEKING)&&(t<0||t==g_sogTab); ShowWindow(b,vis?SW_SHOW:SW_HIDE); } Layout(); for(int k=0;k<4;k++) InvalidateRect(GetDlgItem(g_hwnd,B_SOG_TAB0+k),nullptr,TRUE); }
static void ShowPage(int p){
    if(g_page==PG_LOUNGE&&p!=PG_LOUNGE) BrainUnload();
    bool wasVis=IsWindowVisible(g_hwnd)!=0; if(wasVis) SendMessageW(g_hwnd,WM_SETREDRAW,FALSE,0);   // change everything while drawing is paused, then show the finished page in one go (no white flashes)
    g_page=p; if(g_loungeEdit) ShowWindow(g_loungeEdit,p==PG_LOUNGE?SW_SHOW:SW_HIDE); if(g_loungeSend) ShowWindow(g_loungeSend,p==PG_LOUNGE?SW_SHOW:SW_HIDE); if(g_loungeAttach) ShowWindow(g_loungeAttach,p==PG_LOUNGE?SW_SHOW:SW_HIDE); if(g_evoWnd){ ShowWindow(g_evoWnd,p==PG_LOUNGE?SW_SHOW:SW_HIDE); if(p==PG_LOUNGE) RefreshEvolution(); } for(int i=0;i<PG_COUNT;i++){ int sh=i==p?SW_SHOW:SW_HIDE; for(HWND b:g_pages[i].buttons) ShowWindow(b,sh); if(g_pages[i].main) ShowWindow(g_pages[i].main,sh); if(g_pages[i].second) ShowWindow(g_pages[i].second,sh); if(g_pages[i].card) ShowWindow(g_pages[i].card,sh); } { bool wv=(p==PG_LOUNGE&&g_wsView); if(wv){ LayoutWorkspace(); StyleCodeEdit(); if(g_pages[PG_LOUNGE].main) ShowWindow(g_pages[PG_LOUNGE].main,SW_HIDE); } if(g_wsEdit) ShowWindow(g_wsEdit,wv?SW_SHOW:SW_HIDE); if(g_wsCode) ShowWindow(g_wsCode,wv?SW_SHOW:SW_HIDE); } for(int hp:{PG_ADDONS,PG_BACKUPS}) if(g_hi[hp].strip) ShowWindow(g_hi[hp].strip,p==hp?SW_SHOW:SW_HIDE); if(p==PG_SOGEKING) SogApplyTab();
    switch(p){ case PG_HOME: LoadOptionsFromProfile(); RefreshHome(); break; case PG_ADDONS: if(haveExe()&&g_scan.empty()) DoScan(); else FillAddonList(); UpdateAddonDetails(); break;
      case PG_PERF: if(!g_mon.on) SetMain(PG_PERF,"PERFORMANCE\n\nThis page watches how hard the game works your computer. It does this from OUTSIDE the game, once per second, and never touches the game.\n\n  Start Monitoring - begin watching (then play).\n  View Report - a summary you can send to whoever is helping you.\n  Export CSV - saves the numbers to a file.\n"); break;
      case PG_MEM: LaaCheck(); break; case PG_OPTIONS: LoadOptionsFromProfile(); ShowOptionsText(); break; case PG_BACKUPS: FillBackups(); break;
      case PG_SETTINGS: LoadSettingsFromProfile(); SetMain(PG_SETTINGS,SettingsHelp()); break;
      case PG_HELP: SetMain(PG_HELP,kHelpText); break; case PG_SOGEKING: SetMain(PG_SOGEKING,SogekingHome()); break; case PG_LOUNGE: MemStartupNotice(); RefreshLoungeButtons(); SetMain(PG_LOUNGE,LoungeIntro()+g_loungeText); LoungeColorize(g_pages[PG_LOUNGE].main,LoungeIntro()+g_loungeText); LoungeScrollEnd(); if(g_loungeEdit) SetFocus(g_loungeEdit); break; default: break; }
    if(wasVis) SendMessageW(g_hwnd,WM_SETREDRAW,TRUE,0);
    for(int i=0;i<PG_COUNT;i++) if(HWND n=GetDlgItem(g_hwnd,ID_NAV+i)) InvalidateRect(n,nullptr,FALSE); RedrawWindow(g_hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_NOERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);
}
// The list header is drawn by my own plain strip above the list (the system header flickered under the composited window). Column widths follow the list width.
static LRESULT CALLBACK StripProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR ref){
    if(m==WM_ERASEBKGND) return 1;
    auto paint=[&](HDC dc){ RECT rc; GetClientRect(h,&rc); Fill(dc,rc,Mix(T().sidebar,T().panelLo,0.5)); SetBkMode(dc,TRANSPARENT); HGDIOBJ of=SelectObject(dc,g_fHead); SetTextColor(dc,T().header); int pg=(int)ref; HWND lv=g_pages[pg].main; int x=0;
        for(size_t i=0;i<g_hi[pg].t.size();i++){ int cw=lv?ListView_GetColumnWidth(lv,(int)i):S(100); RECT tr={x+S(8),0,x+cw-S(4),rc.bottom}; DrawTextW(dc,g_hi[pg].t[i].c_str(),-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); x+=cw; }
        HPEN pen=CreatePen(PS_SOLID,1,T().border); HGDIOBJ op=SelectObject(dc,pen); MoveToEx(dc,0,rc.bottom-1,nullptr); LineTo(dc,rc.right,rc.bottom-1); SelectObject(dc,op); DeleteObject(pen); SelectObject(dc,of); };
    if(m==WM_PRINTCLIENT||m==WM_PRINT){ paint((HDC)w); return 0; }
    if(m==WM_PAINT){ PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); RECT rc; GetClientRect(h,&rc); HDC mem=CreateCompatibleDC(dc); HBITMAP bm=CreateCompatibleBitmap(dc,std::max(1,(int)rc.right),std::max(1,(int)rc.bottom)); HGDIOBJ ob=SelectObject(mem,bm); paint(mem); BitBlt(dc,0,0,rc.right,rc.bottom,mem,0,0,SRCCOPY); SelectObject(mem,ob); DeleteObject(bm); DeleteDC(mem); EndPaint(h,&ps); return 0; }
    if(m==WM_NCDESTROY) RemoveWindowSubclass(h,StripProc,1);
    return DefSubclassProc(h,m,w,l); }

// ---- Brain logo: the owner's PNG, embedded as a ready-made 256x256 premultiplied BGRA bitmap (transparent background), scaled once per size and drawn with AlphaBlend.
static HBITMAP g_brainLogoBmp=nullptr; static int g_brainLogoPx=0;
static bool BrainLogoDraw(HDC dc,int x,int y,int px){
    if(px<8) return false;
    if(g_brainLogoPx!=px||!g_brainLogoBmp){
        if(g_brainLogoBmp){ DeleteObject(g_brainLogoBmp); g_brainLogoBmp=nullptr; } g_brainLogoPx=0;
        HRSRC rs=FindResourceW(g_inst,MAKEINTRESOURCEW(IDR_PG_BRAINLOGO),RT_RCDATA); if(!rs) return false; HGLOBAL hg=LoadResource(g_inst,rs); const unsigned char* src=(const unsigned char*)LockResource(hg); if(!src||SizeofResource(g_inst,rs)<256*256*4) return false;
        BITMAPINFO bi{}; bi.bmiHeader.biSize=sizeof bi.bmiHeader; bi.bmiHeader.biWidth=px; bi.bmiHeader.biHeight=-px; bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32; bi.bmiHeader.biCompression=BI_RGB; void* bits=nullptr;
        HBITMAP bm=CreateDIBSection(nullptr,&bi,DIB_RGB_COLORS,&bits,nullptr,0); if(!bm||!bits) return false; unsigned char* dst=(unsigned char*)bits;
        for(int j=0;j<px;j++){ int y0=j*256/px, y1=std::max(y0+1,(j+1)*256/px); for(int i=0;i<px;i++){ int x0=i*256/px, x1=std::max(x0+1,(i+1)*256/px); unsigned long sum[4]={0,0,0,0}; int n=0; for(int yy=y0;yy<y1&&yy<256;yy++) for(int xx=x0;xx<x1&&xx<256;xx++){ const unsigned char* p=src+((size_t)yy*256+xx)*4; for(int k=0;k<4;k++) sum[k]+=p[k]; n++; } if(n<1) n=1; for(int k=0;k<4;k++) dst[((size_t)j*px+i)*4+k]=(unsigned char)(sum[k]/n); } }
        g_brainLogoBmp=bm; g_brainLogoPx=px; }
    HDC m=CreateCompatibleDC(dc); HGDIOBJ o=SelectObject(m,g_brainLogoBmp); BLENDFUNCTION bf{AC_SRC_OVER,0,255,AC_SRC_ALPHA}; AlphaBlend(dc,x,y,px,px,m,0,0,px,px,bf); SelectObject(m,o); DeleteDC(m); return true; }
// ---- Brain Evolution badge (Developers Lounge header): live figures come from the Brain, nothing here is invented ----
struct EvoInfo{ double total=0,vault=0,ranker=0,reasoning=0,wins=0; std::string stage="Awakening"; std::string tip="Brain evolution: reading the Brain..."; };
static EvoInfo g_evo; static HWND g_evoTip=nullptr; static std::wstring g_evoTipW;
static COLORREF EvoColor(){ if(g_evo.total>=80) return RGB(196,150,255); if(g_evo.total>=50) return RGB(255,196,87); if(g_evo.total>=25) return RGB(94,208,255); return RGB(130,150,185); }
static LRESULT CALLBACK EvoProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_ERASEBKGND) return 1; if(m==WM_NCHITTEST) return HTCLIENT;
    auto paint=[&](HDC dc){ RECT rc; GetClientRect(h,&rc); Fill(dc,rc,Mix(T().sidebar,T().panelLo,0.5)); SetBkMode(dc,TRANSPARENT); COLORREF ac=EvoColor(); int H=rc.bottom, pad=S(8), ic=H-2*pad;
        int x0=pad,y0=pad; BrainLogoDraw(dc,x0,y0,ic);
        int tx=x0+ic+S(12); char buf[64]; snprintf(buf,sizeof buf,"%.1f%%",g_evo.total); std::wstring pct(buf,buf+strlen(buf)); std::wstring stg=W(g_evo.stage);
        HGDIOBJ of=SelectObject(dc,g_fHead); SetTextColor(dc,ac); RECT pr={tx,0,tx+S(86),H}; DrawTextW(dc,pct.c_str(),-1,&pr,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
        SetTextColor(dc,T().header); std::wstring lab=L"Brain Evolution - "+stg; RECT lr={tx+S(90),pad/2,rc.right-pad,H/2}; DrawTextW(dc,lab.c_str(),-1,&lr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); SelectObject(dc,of);
        int bx=tx+S(90), bw=rc.right-pad-bx, by=H/2+S(4), bh=std::max(S(8),H/4); if(bw>S(40)){ RECT tr={bx,by,bx+bw,by+bh}; Fill(dc,tr,Mix(T().panelLo,T().border,0.6)); RECT fr={bx,by,bx+(int)(bw*std::clamp(g_evo.total,0.0,100.0)/100.0),by+bh}; Fill(dc,fr,ac);
            HPEN tp=CreatePen(PS_SOLID,1,T().border); HGDIOBJ otp=SelectObject(dc,tp); for(int q:{25,50,80}){ int px=bx+bw*q/100; MoveToEx(dc,px,by,nullptr); LineTo(dc,px,by+bh); } SelectObject(dc,otp); DeleteObject(tp); }
        HPEN bp=CreatePen(PS_SOLID,1,T().border); HGDIOBJ obp=SelectObject(dc,bp); MoveToEx(dc,0,rc.bottom-1,nullptr); LineTo(dc,rc.right,rc.bottom-1); SelectObject(dc,obp); DeleteObject(bp); };
    if(m==WM_PRINTCLIENT||m==WM_PRINT){ paint((HDC)w); return 0; }
    if(m==WM_PAINT){ PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); RECT rc; GetClientRect(h,&rc); HDC mem=CreateCompatibleDC(dc); HBITMAP bm=CreateCompatibleBitmap(dc,std::max(1,(int)rc.right),std::max(1,(int)rc.bottom)); HGDIOBJ ob=SelectObject(mem,bm); paint(mem); BitBlt(dc,0,0,rc.right,rc.bottom,mem,0,0,SRCCOPY); SelectObject(mem,ob); DeleteObject(bm); DeleteDC(mem); EndPaint(h,&ps); return 0; }
    if(m==WM_NCDESTROY) RemoveWindowSubclass(h,EvoProc,1);
    return DefSubclassProc(h,m,w,l); }
static void RefreshEvolution(){
    if(!g_evoWnd) return; std::string dir=pathToUtf8(appDataDir()/"Brain"); bool inst=!FindFileIn(LocalAiDir(),L"llama-server.exe",2).empty()&&!FindModelFile().empty(); long long ls=g_lastSync.load(); int age=-1; if(ls>0){ long long d=(long long)time(nullptr)-ls; age=(int)std::max(0LL,d/86400); }
    std::vector<char> out(16384); int n=pgbrain_evolution(dir.c_str(),inst?1:0,g_netMode,g_localOk,age,out.data(),(int)out.size()); if(n<0) return; std::string r(out.data()); size_t tp=r.find("---TIP---"); std::string head=tp==std::string::npos?r:r.substr(0,tp), tip=tp==std::string::npos?std::string():r.substr(tp+9); while(!tip.empty()&&(tip[0]=='\n'||tip[0]=='\r')) tip.erase(0,1);
    EvoInfo e; std::istringstream is(head); std::string ln; while(std::getline(is,ln)){ size_t q=ln.find('='); if(q==std::string::npos) continue; std::string k=ln.substr(0,q), v=ln.substr(q+1); if(k=="stage") e.stage=v; else { double d=atof(v.c_str()); if(k=="total") e.total=d; else if(k=="vault") e.vault=d; else if(k=="ranker") e.ranker=d; else if(k=="reasoning") e.reasoning=d; else if(k=="wins") e.wins=d; } }
    e.tip=tip; g_evo=e; g_evoTipW=W(g_evo.tip); if(g_evoTip){ TOOLINFOW ti{}; ti.cbSize=sizeof ti; ti.hwnd=g_hwnd; ti.uId=(UINT_PTR)g_evoWnd; ti.lpszText=(LPWSTR)g_evoTipW.c_str(); SendMessageW(g_evoTip,TTM_UPDATETIPTEXTW,0,(LPARAM)&ti); } InvalidateRect(g_evoWnd,nullptr,FALSE); }
static void MakeEvoBadge(){
    g_evoWnd=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|SS_NOTIFY,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)7200,g_inst,nullptr); SetWindowSubclass(g_evoWnd,EvoProc,1,0);
    g_evoTip=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_NOPREFIX|TTS_ALWAYSTIP,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,g_hwnd,nullptr,g_inst,nullptr);
    if(g_evoTip){ SetWindowTheme(g_evoTip,L"",L""); SendMessageW(g_evoTip,TTM_SETMAXTIPWIDTH,0,S(520)); SendMessageW(g_evoTip,TTM_SETDELAYTIME,TTDT_AUTOPOP,30000); SendMessageW(g_evoTip,TTM_SETDELAYTIME,TTDT_INITIAL,250); SendMessageW(g_evoTip,TTM_SETTIPBKCOLOR,(WPARAM)Mix(T().sidebar,T().panelLo,0.5),0); SendMessageW(g_evoTip,TTM_SETTIPTEXTCOLOR,(WPARAM)T().header,0);
        g_evoTipW=W(g_evo.tip); TOOLINFOW ti{}; ti.cbSize=sizeof ti; ti.uFlags=TTF_IDISHWND|TTF_SUBCLASS; ti.hwnd=g_hwnd; ti.uId=(UINT_PTR)g_evoWnd; ti.lpszText=(LPWSTR)g_evoTipW.c_str(); SendMessageW(g_evoTip,TTM_ADDTOOLW,0,(LPARAM)&ti); } }
static HWND MakeListPg(int pg,int id,std::initializer_list<std::pair<const wchar_t*,int>> cols){ HWND lv=MakeList(g_hwnd,id,cols); for(auto& c:cols){ g_hi[pg].t.push_back(c.first); g_hi[pg].w.push_back(c.second); }
    g_hi[pg].strip=CreateWindowExW(0,L"STATIC",L"",WS_CHILD,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)(7100+pg),g_inst,nullptr); SetWindowSubclass(g_hi[pg].strip,StripProc,1,(DWORD_PTR)pg); return lv; }
static void PlaceHeaderStrips(){ for(int pg:{PG_ADDONS,PG_BACKUPS}){ HWND lv=g_pages[pg].main, st=g_hi[pg].strip; if(!lv||!st) continue; RECT r; GetWindowRect(lv,&r); POINT tl{r.left,r.top}; ScreenToClient(g_hwnd,&tl); int w=r.right-r.left, h=r.bottom-r.top, hh=S(28); if(h<hh+S(40)||w<S(100)) continue;
        SetWindowPos(st,nullptr,tl.x,tl.y,w,hh,SWP_NOZORDER); SetWindowPos(lv,nullptr,tl.x,tl.y+hh,w,h-hh,SWP_NOZORDER);
        RECT cr; GetClientRect(lv,&cr); int avail=std::max(S(200),(int)cr.right-GetSystemMetrics(SM_CXVSCROLL)-S(2)); int sum=0; for(int x:g_hi[pg].w) sum+=x; if(sum<=0) continue; int used=0, n=(int)g_hi[pg].w.size();
        for(int i=0;i<n;i++){ int cw=(i==n-1)?avail-used:avail*g_hi[pg].w[i]/sum; ListView_SetColumnWidth(lv,i,cw); used+=cw; } InvalidateRect(st,nullptr,FALSE); } }
static int InputHeight(int areaH){ int minH=S(32); int maxH=std::max(minH,areaH*45/100); int lines=g_loungeEdit?(int)SendMessageW(g_loungeEdit,EM_GETLINECOUNT,0,0):1; if(lines<1) lines=1; int th=S(18); if(g_loungeEdit){ if(HDC dc=GetDC(g_loungeEdit)){ HGDIOBJ of=SelectObject(dc,g_fBody); TEXTMETRICW tm{}; GetTextMetricsW(dc,&tm); SelectObject(dc,of); ReleaseDC(g_loungeEdit,dc); if(tm.tmHeight>0) th=tm.tmHeight; } } int need=lines*th+S(14); int h=std::max(std::max(minH,g_inputPref),need); return std::min(h,maxH); }   // the message box grows with the text up to 45% of the area, then scrolls; the owner can also drag its top edge
static void LayoutSidebar(){
    const int tb=TB(), sw=S(216); ShowWindow(GetDlgItem(g_hwnd,ID_QUICKPLAY),SW_HIDE);   // "Play the Game" stays on Home
    int y=tb+S(76);
    auto put=[&](int id,bool show,int h){ HWND c=GetDlgItem(g_hwnd,id); if(!c) return; ShowWindow(c,show?SW_SHOWNA:SW_HIDE); if(show){ SetWindowPos(c,nullptr,S(10),y,sw-S(20),h,SWP_NOZORDER|SWP_NOACTIVATE); y+=h+S(3); InvalidateRect(c,nullptr,FALSE); } };
    put(ID_GRP0,true,S(36)); for(int i=0;i<PG_COUNT;i++) put(ID_NAV+i,g_navGroup==0&&i!=PG_TRADING,S(31));
    y+=S(4); put(ID_GRP1,true,S(36)); for(int i=0;i<kSecN;i++) put(ID_SEC0+i,g_navGroup==1,S(31));
    for(int i=0;i<3;i++) ShowWindow(GetDlgItem(g_hwnd,ID_PROFILE+i),g_navGroup==0?SW_SHOWNA:SW_HIDE); }
static void Layout(){
    if(!g_hwnd) return; RECT rc; GetClientRect(g_hwnd,&rc); int tb=TB(), sw=S(216), sh=S(30), pad=S(18), tabBar=S(62);
    LayoutSidebar(); TrQtPlace();
    int tabsX=sw+pad, gapT=S(10), tabW=(rc.right-tabsX-pad-2*gapT)/3, tabH=S(40); for(int i=0;i<3;i++) SetWindowPos(GetDlgItem(g_hwnd,ID_PROFILE+i),nullptr,tabsX+i*(tabW+gapT),tb+(tabBar-tabH)/2,tabW,tabH,SWP_NOZORDER);
    SetWindowPos(g_status,nullptr,sw+pad,rc.bottom-sh,rc.right-sw-pad-S(190),sh,SWP_NOZORDER); SetWindowPos(g_progress,nullptr,rc.right-S(180),rc.bottom-sh+S(8),S(164),S(14),SWP_NOZORDER);
    RECT c={sw+pad,tb+tabBar+pad,rc.right-pad,rc.bottom-sh-S(6)}; int gap=S(10), bh=S(40);
    for(int i=0;i<PG_COUNT;i++){ auto& pg=g_pages[i]; bool cols3=(i==PG_HOME||i==PG_OPTIONS||i==PG_SETTINGS); bool cols4=(i==PG_LOUNGE); int bw=cols3?(c.right-c.left-2*gap)/3:cols4?(c.right-c.left-3*gap)/4:S(236); int x=c.left,yy=c.top,col=0; bool compact=(i==PG_OPTIONS||i==PG_SETTINGS||i==PG_LOUNGE||i==PG_PERF); int bh2=compact?S(32):bh, gap2=compact?S(6):gap;
        if(i==PG_LOUNGE&&g_evoWnd){ int eh=S(48); SetWindowPos(g_evoWnd,nullptr,c.left,c.top,c.right-c.left,eh,SWP_NOZORDER); yy=c.top+eh+S(6); }
        if(i==PG_HOME&&pg.card){ int hh=S(104); SetWindowPos(pg.card,nullptr,c.left,c.top,c.right-c.left,hh,SWP_NOZORDER); yy=c.top+hh+S(12); }
        for(HWND b:pg.buttons){ int bid2=GetDlgCtrlID(b);
            if(i==PG_SOGEKING){ if(bid2>=B_SOG_TAB0&&bid2<=B_SOG_TAB3){ int t=bid2-B_SOG_TAB0, tw=(c.right-c.left-3*gap)/4, th=S(36); SetWindowPos(b,nullptr,c.left+t*(tw+gap),yy,tw,th,SWP_NOZORDER); if(t==3){ yy+=th+gap; x=c.left; col=0; } continue; } int tt=SogTabOf(bid2); if(tt>=0&&tt!=g_sogTab){ ShowWindow(b,SW_HIDE); continue; } if(g_page==PG_SOGEKING) ShowWindow(b,SW_SHOW); }
            if(bid2>=H_SEC1&&bid2<=H_SEC4){ if(col>0) yy+=bh2+gap2; x=c.left; col=0; SetWindowPos(b,nullptr,c.left,yy,c.right-c.left,S(22),SWP_NOZORDER); yy+=S(22)+S(4); continue; } if(cols3?(col==3):cols4?(col==4):(x+bw>c.right&&x>c.left)){ x=c.left; yy+=bh2+gap2; col=0; } SetWindowPos(b,nullptr,x,yy,bw,bh2,SWP_NOZORDER); x+=bw+gap; col++; }
        int top=yy+(pg.buttons.empty()?0:bh2+S(14)); int bottom=c.bottom;
        int inset=(i==PG_HOME)?0:S(4);
        if(i!=PG_HOME&&pg.card){ int ch=S(150); SetWindowPos(pg.card,nullptr,c.left+inset,top+inset,c.right-c.left-2*inset,ch-2*inset,SWP_NOZORDER); top+=ch+S(12); }
        if(pg.main&&pg.second){ int split=top+(bottom-top)*58/100; SetWindowPos(pg.main,nullptr,c.left+inset,top+inset,c.right-c.left-2*inset,split-top-2*inset,SWP_NOZORDER); SetWindowPos(pg.second,nullptr,c.left+inset,split+S(10)+inset,c.right-c.left-2*inset,bottom-split-S(10)-2*inset,SWP_NOZORDER); }
        else if(pg.main){ int ih=(i==PG_LOUNGE)?InputHeight(bottom-top):0; if(i==PG_LOUNGE){ g_inputArea=bottom-top; g_inputBottom=bottom; } int bot2=(i==PG_LOUNGE)?bottom-ih-S(10):bottom; SetWindowPos(pg.main,nullptr,c.left+inset,top+inset,c.right-c.left-2*inset,std::max(S(40),bot2-top-2*inset),SWP_NOZORDER);
            if(i==PG_LOUNGE&&g_loungeEdit&&g_loungeSend){ int by=bottom-ih; g_inputSplit={c.left,by-S(10),c.right,by}; SetWindowPos(g_loungeEdit,nullptr,c.left,by,c.right-c.left-S(216),ih,SWP_NOZORDER); int bby=bottom-S(32); if(g_loungeAttach) SetWindowPos(g_loungeAttach,nullptr,c.right-S(206),bby,S(98),S(32),SWP_NOZORDER); SetWindowPos(g_loungeSend,nullptr,c.right-S(100),bby,S(100),S(32),SWP_NOZORDER); LayoutWorkspace(); } } }
    InvalidateRect(g_hwnd,nullptr,TRUE);
    PlaceHeaderStrips();
}
static void BuildSidebarGroups(){
    auto mk=[&](int id,const wchar_t* t){ HWND n=CreateWindowExW(0,L"BUTTON",t,WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)id,g_inst,nullptr); SetWindowSubclass(n,BtnProc,2,0); };
    mk(ID_GRP0,L"Game Mod Loader"); mk(ID_GRP1,L"Poneglyph Trading Bot"); for(int i=0;i<kSecN;i++) mk(ID_SEC0+i,kSecNames[i]); }
static void BuildUi(){
    BuildSidebarGroups();
    g_status=CreateWindowExW(0,L"STATIC",L"Ready",WS_CHILD|WS_VISIBLE|SS_LEFTNOWORDWRAP|SS_CENTERIMAGE,0,0,10,10,g_hwnd,(HMENU)9001,g_inst,nullptr);
    g_progress=CreateWindowExW(0,PROGRESS_CLASSW,L"",WS_CHILD|PBS_MARQUEE,0,0,10,10,g_hwnd,(HMENU)9002,g_inst,nullptr); SetWindowTheme(g_progress,L"",L"");
    { HWND q=CreateWindowExW(0,L"BUTTON",L"Play",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)ID_QUICKPLAY,g_inst,nullptr); SetWindowSubclass(q,BtnProc,2,0); }
    for(int i=0;i<PG_COUNT;i++){ HWND n=CreateWindowExW(0,L"BUTTON",kPageNames[i],WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)(ID_NAV+i),g_inst,nullptr); SetWindowSubclass(n,BtnProc,2,0); }
    for(int i=0;i<3;i++){ HWND t=CreateWindowExW(0,L"BUTTON",W(gameInfo(g_prof[i].id)->displayName).c_str(),WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)(ID_PROFILE+i),g_inst,nullptr); SetWindowSubclass(t,BtnProc,2,0); }
    MakeBtn(PG_HOME,B_CHOOSE_EXE,L"Find My Game"); MakeBtn(PG_HOME,B_LAUNCH,L"Play the Game"); MakeBtn(PG_HOME,B_INSTALL_ENGINE,L"Install Poneglyph");
    MakeBtn(PG_HOME,B_SEARCH_DIR,L"Search a Folder for My Game"); MakeBtn(PG_HOME,B_OPEN_GAME,L"Open Game Folder"); MakeBtn(PG_HOME,B_REMOVE_ENGINE,L"Uninstall Poneglyph (Undo)"); MakeBtn(PG_HOME,H_VOICE,L"Voice: English");
    g_pages[PG_HOME].card=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|SS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)ID_HERO,g_inst,nullptr); g_pages[PG_HOME].main=CreateWindowExW(0,L"PGHomeView",L"",WS_CHILD|WS_CLIPSIBLINGS,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)ID_HOMEVIEW,g_inst,nullptr);
    MakeBtn(PG_ADDONS,B_SCAN,L"Scan Add-ons"); MakeBtn(PG_ADDONS,B_ENABLE,L"Enable"); MakeBtn(PG_ADDONS,B_DISABLE,L"Disable"); MakeBtn(PG_ADDONS,B_INSTALL_ZIP,L"Install ZIP..."); MakeBtn(PG_ADDONS,B_REMOVE_PKG,L"Remove Package"); MakeBtn(PG_ADDONS,B_OPEN_ADDONS,L"Open Add-ons Folder");
    g_pages[PG_ADDONS].main=MakeListPg(PG_ADDONS,ID_LIST_ADDONS,{{L"Add-on",S(230)},{L"Status",S(150)},{L"Order",S(60)},{L"Architecture",S(110)},{L"Size",S(80)},{L"Compatibility",S(260)},{L"Details",S(420)}}); g_pages[PG_ADDONS].second=MakeRich(ID_EDIT+1);
    EnableWindow(MakeBtn(PG_PERF,H_SEC1,L"MONITOR"),FALSE); MakeBtn(PG_PERF,B_MON_START,L"Start Monitoring"); MakeBtn(PG_PERF,B_MON_STOP,L"Stop Monitoring"); MakeBtn(PG_PERF,B_LAUNCH_MON,L"Launch + Monitor"); EnableWindow(MakeBtn(PG_PERF,H_SEC2,L"REPORTS"),FALSE); MakeBtn(PG_PERF,B_EXPORT_CSV,L"Export CSV"); MakeBtn(PG_PERF,B_REPORT,L"View Report"); MakeBtn(PG_PERF,B_SAVE_REPORT,L"Save Report"); MakeBtn(PG_PERF,B_COMPARE,L"Compare Frame Data..."); g_pages[PG_PERF].main=MakeRich(ID_EDIT+2);
    MakeBtn(PG_MEM,B_LAA_CHECK,L"Check Status"); MakeBtn(PG_MEM,B_LAA_ENABLE,L"Enable 4 GB Flag"); MakeBtn(PG_MEM,B_LAA_RESTORE,L"Restore Original"); g_pages[PG_MEM].card=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|SS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)ID_MEMCARD,g_inst,nullptr); g_pages[PG_MEM].main=MakeRich(ID_EDIT+3);
    EnableWindow(MakeBtn(PG_OPTIONS,H_SEC1,L"PICTURE AND DISPLAY"),FALSE); MakeBtn(PG_OPTIONS,C_RES,L"Resolution: Game default"); MakeBtn(PG_OPTIONS,O_DISPMODE,L"Window mode: Game default"); MakeBtn(PG_OPTIONS,O_MONITOR,L"Monitor: Game default"); MakeBtn(PG_OPTIONS,O_REFRESH,L"Refresh rate: Game default"); MakeBtn(PG_OPTIONS,O_VSYNC,L"VSync: Game default"); MakeBtn(PG_OPTIONS,O_FPSCAP,L"Frame limit: Uncapped"); MakeBtn(PG_OPTIONS,O_TRIPLE,L"Triple buffering: Off"); MakeBtn(PG_OPTIONS,O_PLAYHZ,L"Screen refresh while playing: Game default");
    EnableWindow(MakeBtn(PG_OPTIONS,H_SEC2,L"QUALITY"),FALSE); MakeBtn(PG_OPTIONS,C_MSAA,L"Anti-aliasing: Off"); MakeBtn(PG_OPTIONS,C_SHADOW,L"Shadow quality: Game default"); MakeBtn(PG_OPTIONS,O_ANISO,L"Anisotropic filtering: Game default"); MakeBtn(PG_OPTIONS,O_MIPBIAS,L"Texture sharpness: Game default");
    EnableWindow(MakeBtn(PG_OPTIONS,H_SEC3,L"GAME"),FALSE); MakeBtn(PG_OPTIONS,O_FULLSCREEN,L"Full screen: Off"); MakeBtn(PG_OPTIONS,O_VOICEJP,L"Voice: Game default"); MakeBtn(PG_OPTIONS,O_DECIDE,L"Confirm / Cancel: Normal");
    EnableWindow(MakeBtn(PG_OPTIONS,H_SEC4,L"ENGINE AND TOOLS"),FALSE); MakeBtn(PG_OPTIONS,C_RENDERER,L"Graphics engine: Windows (default)"); MakeBtn(PG_OPTIONS,O_FPS,L"Live FPS overlay: Off"); MakeBtn(PG_OPTIONS,O_MAPSIZE,L"Map size: Game default"); MakeBtn(PG_OPTIONS,B_OPT_SAVE,L"Save Game Options");                  g_pages[PG_OPTIONS].main=MakeRich(ID_EDIT+7);
    MakeBtn(PG_BACKUPS,B_BK_RESTORE,L"Restore Selected"); MakeBtn(PG_BACKUPS,B_BK_OPEN,L"Open Backups Folder"); g_pages[PG_BACKUPS].main=MakeListPg(PG_BACKUPS,ID_LIST_BACKUPS,{{L"Backup file",S(520)},{L"Size",S(110)},{L"Type",S(220)}}); g_pages[PG_BACKUPS].second=MakeRich(ID_EDIT+4);
    EnableWindow(MakeBtn(PG_SETTINGS,H_SEC1,L"LOOK"),FALSE); MakeBtn(PG_SETTINGS,C_THEME,L"Theme"); MakeBtn(PG_SETTINGS,C_FONT,L"Font"); MakeBtn(PG_SETTINGS,C_FSIZE,L"Text size"); MakeBtn(PG_SETTINGS,T_BOLD,L"Bold text"); MakeBtn(PG_SETTINGS,T_WELCOME,L"Show welcome note");
    EnableWindow(MakeBtn(PG_SETTINGS,H_SEC2,L"ENGINE"),FALSE); MakeBtn(PG_SETTINGS,T_ENABLED,L"Poneglyph engine ON"); MakeBtn(PG_SETTINGS,T_LOADADDONS,L"Load add-ons"); MakeBtn(PG_SETTINGS,T_FRAMESTATS,L"Frame statistics (light)"); MakeBtn(PG_SETTINGS,C_SUMMARY,L"Summary every 10 s"); MakeBtn(PG_SETTINGS,C_LOGLEVEL,L"Log detail: Normal");
    EnableWindow(MakeBtn(PG_SETTINGS,H_SEC3,L"WHILE PLAYING"),FALSE); MakeBtn(PG_SETTINGS,T_TRAY,L"Hide in tray while playing"); MakeBtn(PG_SETTINGS,T_EXPLAIN,L"Explain how the game ended");
    EnableWindow(MakeBtn(PG_SETTINGS,H_SEC4,L"THIS PC AND SAVE"),FALSE); MakeBtn(PG_SETTINGS,B_PCSPECS,L"Scan my PC (specs)"); MakeBtn(PG_SETTINGS,B_SAVE_SETTINGS,L"Save Settings"); g_pages[PG_SETTINGS].main=MakeRich(ID_EDIT+5);
    MakeBtn(PG_HELP,B_README,L"Open Read_Me"); MakeBtn(PG_HELP,B_OPEN_LOGS,L"Open Logs Folder"); MakeBtn(PG_HELP,B_SUPPORT,L"Create Support Report"); g_pages[PG_HELP].main=MakeRich(ID_EDIT+6); MakeBtn(PG_SOGEKING,B_SOG_TAB0,L"Overview"); MakeBtn(PG_SOGEKING,B_SOG_TAB1,L"Mods"); MakeBtn(PG_SOGEKING,B_SOG_TAB2,L"Research"); MakeBtn(PG_SOGEKING,B_SOG_TAB3,L"Tools"); MakeBtn(PG_SOGEKING,B_SOG_SCAN,L"Run Sogeking scan"); MakeBtn(PG_SOGEKING,B_SOG_PICK,L"Scan Game .exe"); MakeBtn(PG_SOGEKING,B_SOG_FOLDER,L"Scan Game Folder"); MakeBtn(PG_SOGEKING,B_SOG_FOLDERSTOP,L"Stop Scan"); MakeBtn(PG_SOGEKING,B_SOG_MODNEW,L"Create Mod"); MakeBtn(PG_SOGEKING,B_SOG_BUILD,L"Compile Mod"); MakeBtn(PG_SOGEKING,B_SOG_PACK,L"Package Mod (.zip)"); MakeBtn(PG_SOGEKING,B_SOG_SCANMOD,L"Scan Mod (bugs and fixes)"); MakeBtn(PG_SOGEKING,B_SOG_TEST,L"Test Mod in Game"); MakeBtn(PG_SOGEKING,B_SOG_UNTEST,L"Remove Test Mod"); MakeBtn(PG_SOGEKING,B_SOG_OPENMODS,L"Open Mod Folder"); MakeBtn(PG_SOGEKING,B_SOG_IDEAS,L"Mod Ideas"); MakeBtn(PG_SOGEKING,B_SOG_WEBRES,L"Research this Game (web)"); MakeBtn(PG_SOGEKING,B_SOG_STUDY,L"Train Brain Now"); MakeBtn(PG_SOGEKING,B_SOG_ANALYZE,L"Analyze Code File..."); MakeBtn(PG_SOGEKING,B_SOG_WS,L"Open Workspace"); MakeBtn(PG_SOGEKING,B_SOG_ATTACH,L"Attach File"); MakeBtn(PG_SOGEKING,B_SOG_MEM,L"Memory Status"); MakeBtn(PG_SOGEKING,B_SOG_SYNC,L"Sync Library"); g_pages[PG_SOGEKING].main=MakeRich(ID_EDIT+8);
    EnableWindow(MakeBtn(PG_LOUNGE,H_SEC1,L"CHAT"),FALSE); MakeBtn(PG_LOUNGE,O_LOUNGE_WHO,L"Talk to: Poneglyph"); MakeBtn(PG_LOUNGE,O_LOUNGE_LEARN,L"Learning: Off"); MakeBtn(PG_LOUNGE,O_LOUNGE_NET,L"Helper: Off"); MakeBtn(PG_LOUNGE,O_LOUNGE_VIEW,L"View: Workspace"); MakeBtn(PG_LOUNGE,O_LOUNGE_HELP,L"Help"); EnableWindow(MakeBtn(PG_LOUNGE,H_SEC2,L"BRAIN"),FALSE); MakeBtn(PG_LOUNGE,B_LOUNGE_TRAIN,L"Train Brain Now"); MakeBtn(PG_LOUNGE,B_LOUNGE_EVOLVE,L"Evolve Brain"); MakeBtn(PG_LOUNGE,B_LOUNGE_LOOP,L"Train Indefinitely"); EnableWindow(MakeBtn(PG_LOUNGE,H_SEC3,L"CODE"),FALSE); MakeBtn(PG_LOUNGE,O_LOUNGE_LANG,L"Language: Auto (best fit)"); MakeBtn(PG_LOUNGE,B_LOUNGE_SAVECODE,L"Save Code"); MakeBtn(PG_LOUNGE,B_LOUNGE_RUNCODE,L"Run Code"); g_pages[PG_LOUNGE].main=MakeRich(ID_EDIT+9); g_wsEdit=MakeRich(ID_EDIT+11); if(g_wsEdit) ShowWindow(g_wsEdit,SW_HIDE);
    g_wsCode=CreateWindowExW(0,MSFTEDIT_CLASS,L"",WS_CHILD|WS_VSCROLL|WS_HSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_AUTOHSCROLL|ES_WANTRETURN|ES_NOHIDESEL,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)(ID_EDIT+12),g_inst,nullptr); if(g_wsCode){ SetWindowTheme(g_wsCode,L"DarkMode_Explorer",nullptr); SendMessageW(g_wsCode,EM_SETTEXTMODE,TM_PLAINTEXT,0); SendMessageW(g_wsCode,EM_EXLIMITTEXT,0,0x7FFFFFF0); StyleCodeEdit(); ShowWindow(g_wsCode,SW_HIDE); }
    g_loungeEdit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_TABSTOP|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)(ID_EDIT+10),g_inst,nullptr); SendMessageW(g_loungeEdit,WM_SETFONT,(WPARAM)g_fBody,TRUE); SendMessageW(g_loungeEdit,EM_LIMITTEXT,(WPARAM)0x7FFFFFFE,0); SetWindowTheme(g_loungeEdit,L"DarkMode_Explorer",nullptr); SendMessageW(g_loungeEdit,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(S(6),S(6))); SetWindowSubclass(g_loungeEdit,LoungeEditProc,3,0);
    g_loungeSend=CreateWindowExW(0,L"BUTTON",L"Send",WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)B_LOUNGE_SEND,g_inst,nullptr); SetWindowSubclass(g_loungeSend,BtnProc,2,0);
    g_loungeAttach=CreateWindowExW(0,L"BUTTON",L"Attach",WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,g_hwnd,(HMENU)(INT_PTR)B_LOUNGE_ATTACH,g_inst,nullptr); SetWindowSubclass(g_loungeAttach,BtnProc,2,0); MakeEvoBadge(); SetTimer(g_hwnd,91,30000,nullptr);
    DragAcceptFiles(g_hwnd,TRUE); if(g_pages[PG_LOUNGE].main){ RevokeDragDrop(g_pages[PG_LOUNGE].main); DragAcceptFiles(g_pages[PG_LOUNGE].main,TRUE); SetWindowSubclass(g_pages[PG_LOUNGE].main,DropProc,5,0); } if(g_wsEdit){ RevokeDragDrop(g_wsEdit); DragAcceptFiles(g_wsEdit,TRUE); SetWindowSubclass(g_wsEdit,DropProc,5,0); } RevokeDragDrop(g_loungeEdit); DragAcceptFiles(g_loungeEdit,TRUE);
    for(int i=0;i<PG_COUNT;i++){ for(HWND b:g_pages[i].buttons) ShowWindow(b,SW_HIDE); if(g_pages[i].main) ShowWindow(g_pages[i].main,SW_HIDE); if(g_pages[i].second) ShowWindow(g_pages[i].second,SW_HIDE); if(g_pages[i].card) ShowWindow(g_pages[i].card,SW_HIDE); }
    for(int pg:{PG_ADDONS,PG_BACKUPS}) SetWindowSubclass(ListView_GetHeader(g_pages[pg].main),HeaderProc,1,0);
    g_toggle[T_ENABLED]=true; g_toggle[T_LOADADDONS]=true; g_toggle[T_FRAMESTATS]=false; g_toggle[T_BOLD]=g_bold; g_toggle[T_WELCOME]=g_welcome; g_toggle[T_TRAY]=g_trayOpt; g_toggle[T_EXPLAIN]=g_explainOpt; g_toggle[O_FULLSCREEN]=false; g_toggle[O_VOICEJP]=false; g_toggle[O_DECIDE]=false;
}
static void OpenFolder(const fs::path& p){ std::error_code ec; fs::create_directories(p,ec); ShellExecuteW(g_hwnd,L"open",p.wstring().c_str(),nullptr,nullptr,SW_SHOW); }
static void SwitchProfile(int i){ g_cur=i; g_scan.clear(); g_samples.clear(); g_homeScroll=0; MonitorStop(); SaveManagerSettings(); ShowPage(g_page); for(int k=0;k<3;k++) InvalidateRect(GetDlgItem(g_hwnd,ID_PROFILE+k),nullptr,TRUE); }
static const char* AppEventName(int id){ switch(id){ case B_INSTALL_ENGINE: return "pressed Install Poneglyph"; case B_REMOVE_ENGINE: return "pressed Uninstall Poneglyph"; case B_INSTALL_ZIP: return "used Install ZIP for an add-on"; case B_REMOVE_PKG: return "removed an add-on"; case B_LAA_ENABLE: return "enabled the 4 GB flag"; case B_LAA_RESTORE: return "restored the original 4 GB flag"; case B_BK_RESTORE: return "restored a backup"; case B_SAVE_REPORT: return "saved a support report"; case B_SOG_PICK: return "scanned a game program with Sogeking"; case B_SOG_BUILD: return "pressed Compile Mod"; case B_SOG_PACK: return "pressed Package Mod"; case B_LOUNGE_SAVECODE: return "pressed Save Code"; case B_LOUNGE_RUNCODE: return "pressed Run Code"; default: return nullptr; } }
static void OnCommand(int id){
    if(IsDropdownId(id)){ OpenDropdown(id); return; }
    if(const char* ev=AppEventName(id)){ SYSTEMTIME st; GetLocalTime(&st); char db[16]; std::snprintf(db,sizeof db,"%04d-%02d-%02d",(int)st.wYear,(int)st.wMonth,(int)st.wDay); BrainLearn(std::string("was this done in Poneglyph: the owner ")+ev+"?",std::string("Yes, the owner ")+ev+" (last on "+db+"). This records that the button was used, not that it succeeded."); }
    if(id==ID_GRP0||id==ID_GRP1){ g_navGroup=id-ID_GRP0; if(g_navGroup==1){ TradeShowPanel(); TrShowSection(g_navSec); } else TrQtHide(); LayoutSidebar(); InvalidateRect(g_hwnd,nullptr,TRUE); return; }
    if(id>=ID_SEC0&&id<ID_SEC0+kSecN){ g_navSec=id-ID_SEC0; LayoutSidebar(); TradeShowPanel(); TrShowSection(g_navSec); return; }
    if(id>=ID_NAV&&id<ID_NAV+PG_COUNT) TrQtHide();
    if(id>=ID_NAV&&id<ID_NAV+PG_COUNT){ if(id-ID_NAV==PG_TRADING){ TradeShowPanel(); return; } ShowPage(id-ID_NAV); return; } if(id>=ID_PROFILE&&id<ID_PROFILE+3){ SwitchProfile(id-ID_PROFILE); return; }
    switch(id){
    case ID_QUICKPLAY: { DWORD pid=LaunchGame(); if(pid) WatchStart(pid); } break;
    case B_CHOOSE_EXE: ChooseExe(); break; case B_SEARCH_DIR: SearchFolder(); break; case B_INSTALL_ENGINE: InstallEngine(); break; case B_REMOVE_ENGINE: RemoveEngine(); break;
    case B_LAUNCH: { DWORD pid=LaunchGame(); if(pid) WatchStart(pid); } break; case B_OPEN_GAME: if(haveExe()) OpenFolder(g_prof[g_cur].exe.parent_path()); break;
    case H_VOICE: if(!launchOptionsSupported(g_prof[g_cur].id)) break;
                  g_opt.voiceJP=!g_opt.voiceJP; if(SaveOptions(true)) SetStatus(g_opt.voiceJP?"Voice set to Japanese. It applies the next time you press 'Play the Game'. (Needs Japanese audio in your copy.)":"Voice set to English. It applies the next time you press 'Play the Game'."); RefreshOptionButtons(); break;
    case O_MIPBIAS: case O_ANISO: case O_VSYNC: case O_FPSCAP: if(!haveExe()){ Msg("Choose the game first","Select this game first (Home, Find My Game)."); break; } if(id==O_MIPBIAS) g_mipIdx=(g_mipIdx+1)%4; else if(id==O_ANISO) g_anisoIdx=(g_anisoIdx+1)%5; else if(id==O_VSYNC) g_vsyncIdx=(g_vsyncIdx+1)%3; else g_capIdx=(g_capIdx+1)%7; SaveGraphicsTweaks(); RefreshOptionButtons(); SetStatus("Saved. It applies the next time you press Play, with either graphics engine."); break;
    case O_DISPMODE: case O_MONITOR: case O_REFRESH: case O_TRIPLE: if(!haveExe()){ Msg("Choose the game first","Select this game first (Home, Find My Game)."); break; } if(id==O_DISPMODE) g_dispModeIdx=(g_dispModeIdx+1)%3; else if(id==O_MONITOR) g_monitorIdx=(g_monitorIdx+1)%5; else if(id==O_REFRESH) g_refreshIdx=(g_refreshIdx+1)%8; else g_triple=!g_triple; SaveDisplayTweaks(); RefreshOptionButtons(); SetStatus("Saved. It applies the next time you press Play. If the game does not stay up for 20 seconds, Poneglyph switches these back by itself."); break;
    case O_MAPSIZE: Msg("Map size (coming soon)","An adjustable map size for Final Fantasy XIII and Final Fantasy XIII-2 is planned. It is not active yet."); break;
    case B_SOG_TAB0: case B_SOG_TAB1: case B_SOG_TAB2: case B_SOG_TAB3: g_sogTab=id-B_SOG_TAB0; SetMain(PG_SOGEKING,SogekingHome()); SogApplyTab(); break;
    case B_SOG_FOLDER: SogViaLounge("scan game folder"); break;
    case B_SOG_FOLDERSTOP: SogViaLounge("stop scan",false); break;
    case B_SOG_SCANMOD: LoungeAppend("Sogeking panel: Scan Mod (bugs and fixes)\n"); SogScanMod(); break;
    case B_SOG_TEST: SogViaLounge("test mod"); break;
    case B_SOG_UNTEST: SogViaLounge("remove test mod"); break;
    case B_SOG_OPENMODS: SogViaLounge("open mod folder",false); break;
    case B_SOG_IDEAS: SogViaLounge("ideas"); break;
    case B_SOG_WEBRES: { std::string nm; std::error_code e1; if(!g_sogExe.empty()) nm=pathToUtf8(fs::path(W(g_sogExe)).stem()); else if(haveExe()) nm=curGame()->displayName; if(nm.empty()){ Msg("Scan a game first","Press Scan Game .exe or Scan Game Folder first so I know which game to research."); break; } SogViaLounge("Search the web: which mods, fixes and known bugs already exist for the PC game "+nm+", and what could still be improved?"); break; }
    case B_SOG_STUDY: ShowPage(PG_LOUNGE); LoungeAppend("Sogeking panel: Train Brain Now. Poneglyph studies documents, open questions and the problems found by Scan Mod.\n\n"); LoungeTrain(); break;
    case B_SOG_ANALYZE: { wchar_t buf[2048]={0}; OPENFILENAMEW o{}; o.lStructSize=sizeof o; o.hwndOwner=g_hwnd; o.lpstrFile=buf; o.nMaxFile=2047; o.lpstrFilter=L"Source and text files\0*.cpp;*.c;*.h;*.hpp;*.cs;*.py;*.lua;*.js;*.ini;*.txt;*.json;*.xml\0All files\0*.*\0"; o.lpstrTitle=L"Choose a file for Sogeking to analyze (read-only)"; o.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR; if(GetOpenFileNameW(&o)) SogViaLounge("analyze file "+U(std::wstring(buf))); break; }
    case B_SOG_WS: ShowPage(PG_LOUNGE); SetLoungeView(true); LoungeAppend("Sogeking panel: opened the Workspace.\n\n"); break;
    case B_SOG_ATTACH: ShowPage(PG_LOUNGE); OnCommand(B_LOUNGE_ATTACH); break;
    case B_SOG_MEM: SogViaLounge("memory"); break;
    case B_SOG_SYNC: SogViaLounge("sync library"); break;
    case B_SOG_SCAN: SogekingScan(); break;
    case B_SOG_PICK: SogPickExe(); break;
    case B_SOG_MODNEW: { if(g_sogExe.empty()){ Msg("Scan a game first","Press Scan Game .exe and choose the game's program first."); break; } ShowPage(PG_LOUNGE); if(g_loungeEdit){ std::wstring t=L"create mod: <what the mod should do> for "+fs::path(W(g_sogExe)).filename().wstring(); SetWindowTextW(g_loungeEdit,t.c_str()); SetFocus(g_loungeEdit); SendMessageW(g_loungeEdit,EM_SETSEL,12,36); } break; }
    case B_SOG_BUILD: LoungeAppend("Sogeking panel: Compile Mod\n"); ModCompile(); break;
    case B_SOG_PACK: LoungeAppend("Sogeking panel: Package Mod (.zip)\n"); ModPackage(); break;
    case B_LOUNGE_SEND: LoungeSend(); break;
    case B_LOUNGE_TRAIN: LoungeTrain(); break;
    case B_LOUNGE_EVOLVE: LoungeEvolve(); break;
    case B_LOUNGE_LOOP: if(g_trainLoop) StopTrainLoop(); else StartTrainLoop(); break;
    case B_LOUNGE_SAVECODE: CodeCmd("save code","",true); break;
    case B_LOUNGE_RUNCODE: CodeCmd("run code","",true); break;
    case B_LOUNGE_ATTACH: AttachDialog(); break;
    case O_LOUNGE_VIEW: SetLoungeView(!g_wsView); break;
    case B_PCSPECS: ShowPcSpecs(); SetStatus("PC scanned (read only, nothing was sent anywhere)."); break;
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
// Road Poneglyph logo beside the sidebar title: the icon resource is loaded once per size (DPI) and drawn with its own alpha, so the sidebar shows through
static HICON g_logo=nullptr; static int g_logoPx=0;
static bool DrawSidebarLogo(HDC dc,int x,int y,int px){
    if(g_logoPx!=px){ if(g_logo){ DestroyIcon(g_logo); g_logo=nullptr; } g_logo=(HICON)LoadImageW(g_inst,MAKEINTRESOURCEW(IDI_PG_SILVER),IMAGE_ICON,px,px,LR_DEFAULTCOLOR); g_logoPx=px; }
    if(!g_logo) return false; DrawIconEx(dc,x,y,g_logo,px,px,0,nullptr,DI_NORMAL); return true;
}
static void FrameAround(HDC dc,HWND h,COLORREF c){
    if(!h||!IsWindowVisible(h)) return;
    RECT r; GetWindowRect(h,&r); MapWindowPoints(nullptr,g_hwnd,(POINT*)&r,2);
    InflateRect(&r,S(4),S(4));
    RoundPanel(dc,r,T().listAlt,T().listAlt,Mix(c,T().panelHi,0.30),S(6));
}
static void InfoFor(int id,std::wstring& title,std::wstring& body){
    static const wchar_t* names[PG_COUNT]={L"Home",L"Add-ons",L"Performance",L"Memory (4 GB)",L"Game Options",L"Backups",L"Settings",L"Help",L"Sogeking",L"Developers Lounge",L"Trading"};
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
      L"Ask Poneglyph or Sogeking for exact, verified facts. Idle until you use it.",
      L"Opens the Trading panel: a side window for your MetaTrader 5 account. The bot follows fixed price rules, you set the limits, and you can close every trade at any time. It only watches until you press Start."};
    if(id==ID_QUICKPLAY){ title=L"Play"; body=L"Starts your game right now, using the Game Options you saved. You can press it from any page."; return; }
    bool navHover=(id>=ID_NAV&&id<ID_NAV+PG_COUNT); int idx=navHover?id-ID_NAV:g_page; title=navHover?std::wstring(names[idx]):std::wstring(L"You are here: ")+names[idx]; body=text[idx];
}
static void DrawInfoBox(HDC dc,const RECT& rc){
    RECT ib={S(10),rc.bottom-S(134),S(206),rc.bottom-S(10)}; RoundPanel(dc,ib,Mix(T().panelLo,T().bg,0.30),Mix(T().panelLo,T().bg,0.30),Mix(T().border,T().panelHi,0.30),S(10)); std::wstring title,body; InfoFor(g_hover,title,body);
    SetBkMode(dc,TRANSPARENT); SelectObject(dc,g_fHead); SetTextColor(dc,T().header); RECT tr={ib.left+S(12),ib.top+S(8),ib.right-S(10),ib.top+S(30)}; DrawTextW(dc,title.c_str(),-1,&tr,DT_LEFT|DT_SINGLELINE|DT_END_ELLIPSIS);
    SelectObject(dc,g_fSmall); SetTextColor(dc,T().text); RECT br={ib.left+S(12),ib.top+S(32),ib.right-S(10),ib.bottom-S(6)}; DrawTextW(dc,body.c_str(),-1,&br,DT_LEFT|DT_WORDBREAK|DT_END_ELLIPSIS);
}
static void PaintMain(HDC dc,RECT rc){
    FillRect(dc,&rc,g_brBg); int tb=TB(), sw=S(216), tabBar=S(62);
    RECT side={0,tb,sw,rc.bottom}; Fill(dc,side,T().sidebar);
        RECT tabs={sw,tb,rc.right,tb+tabBar}; Fill(dc,tabs,Mix(T().sidebar,T().panelLo,0.5)); HPEN fp=CreatePen(PS_SOLID,1,Mix(T().border,T().panelHi,0.25)); HGDIOBJ op=SelectObject(dc,fp); MoveToEx(dc,sw,tb+tabBar,nullptr); LineTo(dc,rc.right,tb+tabBar); SelectObject(dc,op); DeleteObject(fp);
    HPEN p2=CreatePen(PS_SOLID,1,Mix(T().border,T().panelHi,0.25)); op=SelectObject(dc,p2); MoveToEx(dc,sw,tb,nullptr); LineTo(dc,sw,rc.bottom); SelectObject(dc,op); DeleteObject(p2);
    SetBkMode(dc,TRANSPARENT); SelectObject(dc,g_fTitle); SetTextColor(dc,T().text); bool hasLogo=DrawSidebarLogo(dc,S(12),tb+S(8),S(60)); int tx=hasLogo?S(74):S(20); RECT tr={tx,tb+S(10),sw,tb+S(46)};
    SelectObject(dc,(hasLogo&&g_fBrand)?g_fBrand:g_fTitle); { SIZE bsz{}; GetTextExtentPoint32W(dc,L"PONEGLYPH",9,&bsz); if(hasLogo&&g_fBrand&&bsz.cx>sw-tx-S(6)) SelectObject(dc,g_fTitle); }   /* Cinzel only beside the logo; plain title font if it would not fit */ DrawTextW(dc,L"PONEGLYPH",-1,&tr,DT_LEFT|DT_SINGLELINE|DT_VCENTER);
    SelectObject(dc,g_fSmall); SetTextColor(dc,T().header); RECT sr={tx+S(2),tb+S(46),sw,tb+S(68)}; DrawTextW(dc,L"Mod Loader   v" PG_MANAGER_VERSION,-1,&sr,DT_LEFT|DT_SINGLELINE);
    for(int i=0;i<PG_COUNT;i++){ if(i!=PG_HOME) FrameAround(dc,g_pages[i].main,T().border); FrameAround(dc,g_pages[i].second,T().border); if(i!=PG_HOME) FrameAround(dc,g_pages[i].card,T().border); }
    DrawInfoBox(dc,rc); PaintCaption(dc,rc);
    if(!IsZoomed(g_hwnd)&&!g_dwmRound){ HBRUSH fb=CreateSolidBrush(Mix(T().border,T().sidebar,0.45)); FrameRect(dc,&rc,fb); DeleteObject(fb); }   // soft outline of the whole window
}
// ---- Trading engine: pure logic (no Windows calls). The bot's own rules decide every trade; the Local AI is never asked.
//   Price bars come from MetaTrader 5 through a small bridge (see TrBridgeEa). Each rule below is a standard, public price-action idea written from scratch.
struct TrBar{ long long t=0; double o=0,h=0,l=0,c=0,v=0; };   // v = tick volume (0 when the candle source has none)
struct TrSpec{ double tickSize=0.01,tickValue=1.0,volMin=0.01,volMax=100.0,volStep=0.01,point=0.01; };
// One pip per symbol. The bridge (PipSize) uses the same table.
static double TrPipSize(const std::string& sym,double point){ std::string u; for(char c:sym) u+=(char)std::toupper((unsigned char)c); auto has=[&](const char* k){ return u.find(k)!=std::string::npos; };
    if(has("XAU")||has("GOLD")) return 0.10; if(has("XAG")||has("SILVER")) return 0.01; if(has("BTC")) return 10.0; if(has("ETH")) return 1.0; if(has("OIL")||has("WTI")||has("BRENT")) return 0.01;
    for(const char* k:{"US30","US500","USTEC","US100","US2000","NAS100","SPX500","DE30","DE40","UK100","JP225","HK50","AUS200","FR40","STOXX50"}) if(u.rfind(k,0)==0) return 1.0;
    static const std::string cur="USD EUR GBP JPY CHF AUD NZD CAD SGD HKD NOK SEK DKK PLN ZAR MXN TRY CNH HUF CZK THB";
    if(u.size()>=6&&cur.find(u.substr(0,3))!=std::string::npos&&cur.find(u.substr(3,3))!=std::string::npos) return u.substr(3,3)=="JPY"?0.01:0.0001;
    return point>0?10.0*point:0.0001; }
static double TrStepPips(int key){ return (key==10005||key==10010||key==10015)?3.0:5.0; }   // the bridge's StepPips
typedef std::bitset<128> TrMask;                 // one bit per indicator; 128 leaves room to add more
struct TrCfg{
    int mode=0;                                   // 0 = watch only (no orders)   1 = trade
    TrMask primMask;                          // indicators that are the priority ones for this symbol: their vote counts double
    double riskPct=0.5, lotFixed=0.0, minLot=0.01, maxLot=0.10;   // lotFixed 0 = size from risk %
    int maxOpen=3, maxPerDay=10, minScore=2;
    double slPips=50.0, tpPips=100.0, pip=0.0, maxSpread=0.0;   // stop and target in pips (0 = no limit); pip = price size of one pip
              // maxSpread in points, 0 = no limit
    double dailyLossPct=2.0; int lossStreak=3, cooldownMin=60;
    int hourFrom=0, hourTo=24;                    // broker-server hours, to is exclusive; from>to wraps midnight
    TrMask indMask=~TrMask();                 // one bit per indicator (see kTrInd); every indicator is on by default
    bool newsBlock=true, useBias=true, useWeb=true; int newsBefore=30, newsAfter=15;   // stay out around big events; let the news veto a trade; read news from the internet
    double maxSpreadShare=0.15;                   // skip a trade when the spread would cost more than this share of the stop distance (0 = off)
    bool math=true;                               // market-regime weighting, caution in wild markets and the expected-value gate
    int tfMask=128;                               // timeframes that are active, one bit each (see kTrTfs); default: 15 minutes
};
struct TrTfDef{ int min; const char* name; const char* group; };   // 'min' is the key: minutes, or 10000+seconds for the second timeframes
static const int kTrTfN=11;
static int TrTfSec(int key){ return key>=10000?key-10000:key*60; }
static const TrTfDef kTrTfs[11]={{10005,"5 seconds","SCALPING"},{10010,"10 seconds","SCALPING"},{10015,"15 seconds","SCALPING"},{10030,"30 seconds","SCALPING"},{1,"1 minute","SCALPING"},{3,"3 minutes","SCALPING"},{5,"5 minutes","SCALPING"},{15,"15 minutes","SCALPING"},{60,"1 hour","NORMAL"},{240,"4 hours","NORMAL"},{1440,"1 day","NORMAL"}};
static std::string TrTfShort(int key){ return key>=10000?std::to_string(key-10000)+"s":std::to_string(key)+"m"; }
static const char* TrTfNameOf(int key){ for(auto& d:kTrTfs) if(d.min==key) return d.name; return "?"; }
// ---- Bias condition, S&R gatekeeper and consensus override (Risk tab). 0 = off. Refreshed once a minute, or at once by Check Now.
static int g_trBiasNeed=4;               // how many of the 9 always-on indicators must agree to set the Bias
static int g_trSrNeed=4;                 // zone strength (timeframes + major indicators) needed to respect a level
static int g_trOvNeed=70;                // share of voting indicators that outvotes a Bias or S&R block
static unsigned g_trGateEpoch=1;         // raised by Check Now
static const ULONGLONG kTrGateMs=60000ull;
struct TrSignal{ bool bounce=false; bool ovr=false; int dir=0; int score=0; double atr=0, slDist=0, tpDist=0, ev=1e9; std::string why, code; bool maj=false; };

static double TrAtr(const std::vector<TrBar>& b,int n=14){
    if((int)b.size()<n+1) return 0; double s=0;
    for(size_t i=b.size()-(size_t)n;i<b.size();i++){ double tr=std::max(b[i].h-b[i].l,std::max(std::fabs(b[i].h-b[i-1].c),std::fabs(b[i].l-b[i-1].c))); s+=tr; }
    return s/n; }
static bool TrMid(const std::vector<TrBar>& b,int end,int n,double& m){      // middle of the highest high and lowest low of the n bars ending at 'end'
    if(end<n-1||end>=(int)b.size()) return false; double hi=-1e300,lo=1e300;
    for(int i=end-n+1;i<=end;i++){ hi=std::max(hi,b[(size_t)i].h); lo=std::min(lo,b[(size_t)i].l); } m=(hi+lo)/2; return true; }
// Ichimoku: +1 when the fast line is above the slow line and price is above the cloud; -1 for the mirror image.
static int TrIchi(const std::vector<TrBar>& b){
    int last=(int)b.size()-1; double t,k; if(!TrMid(b,last,9,t)||!TrMid(b,last,26,k)) return 0;
    int past=last-26; double t2,k2,sb; if(!TrMid(b,past,9,t2)||!TrMid(b,past,26,k2)||!TrMid(b,past,52,sb)) return 0;
    double sa=(t2+k2)/2, top=std::max(sa,sb), bot=std::min(sa,sb), c=b[(size_t)last].c;
    if(t>k&&c>top) return 1; if(t<k&&c<bot) return -1; return 0; }
// Fair value gap: a three-candle gap that price has not closed through yet; signal when the last bar sits inside it and closes back in the trend direction.
static int TrFvg(const std::vector<TrBar>& b,double atr){
    int n=(int)b.size(); if(n<5||atr<=0) return 0; const TrBar& x=b[(size_t)n-1];
    for(int i=n-2;i>=std::max(2,n-30);i--){
        const TrBar& a=b[(size_t)i-2]; const TrBar& c=b[(size_t)i];
        if(c.l>a.h&&c.l-a.h>=0.3*atr){ double lo=a.h,hi=c.l; bool dead=false; for(int j=i+1;j<n-1;j++) if(b[(size_t)j].c<lo){ dead=true; break; } if(!dead&&x.c>=lo&&x.c<=hi&&x.c>x.o) return 1; }
        if(a.l>c.h&&a.l-c.h>=0.3*atr){ double lo=c.h,hi=a.l; bool dead=false; for(int j=i+1;j<n-1;j++) if(b[(size_t)j].c>hi){ dead=true; break; } if(!dead&&x.c>=lo&&x.c<=hi&&x.c<x.o) return -1; }
    } return 0; }
// Order block: the last opposite candle before a strong push (>= 1.5 ATR); signal when price comes back into that candle and turns away from it.
static int TrOb(const std::vector<TrBar>& b,double atr){
    int n=(int)b.size(); if(n<8||atr<=0) return 0; const TrBar& x=b[(size_t)n-1];
    for(int i=n-3;i>=std::max(1,n-40);i--){
        const TrBar& o=b[(size_t)i]; int endj=std::min(n-2,i+3);
        if(o.c<o.o){ bool push=false; for(int j=i+1;j<=endj;j++) if(b[(size_t)j].c>o.h&&b[(size_t)j].c-o.l>=1.5*atr){ push=true; break; }
            if(push){ bool broken=false; for(int j=i+1;j<n-1;j++) if(b[(size_t)j].c<o.l){ broken=true; break; } if(!broken&&x.c>=o.l&&x.c<=o.o&&x.c>x.o) return 1; } }
        if(o.c>o.o){ bool push=false; for(int j=i+1;j<=endj;j++) if(b[(size_t)j].c<o.l&&o.h-b[(size_t)j].c>=1.5*atr){ push=true; break; }
            if(push){ bool broken=false; for(int j=i+1;j<n-1;j++) if(b[(size_t)j].c>o.h){ broken=true; break; } if(!broken&&x.c>=o.o&&x.c<=o.h&&x.c<x.o) return -1; } }
    } return 0; }
// Liquidity sweep: the last bar poked past the 20-bar high/low and closed back inside, in the opposite direction.
static int TrSweep(const std::vector<TrBar>& b){
    int n=(int)b.size(); if(n<22) return 0; double lo=1e300,hi=-1e300; for(int i=n-21;i<n-1;i++){ lo=std::min(lo,b[(size_t)i].l); hi=std::max(hi,b[(size_t)i].h); }
    const TrBar& x=b[(size_t)n-1]; if(x.l<lo&&x.c>lo&&x.c>x.o) return 1; if(x.h>hi&&x.c<hi&&x.c<x.o) return -1; return 0; }

// ---- Indicator library: 30 voters (the 4 original rules plus 26 indicators ported from the supplied Pine scripts, core maths only, nothing is drawn)
// ---- Indicator library. Each function reads closed candles (oldest first) and returns +1 (buy), -1 (sell) or 0 for the newest candle.
// They are written from the maths of the conditions only (swing pivots, structure breaks, fair value gaps, divergences, regression, etc.); nothing is drawn.
typedef std::vector<TrBar> IxB;
static std::vector<double> IxClose(const IxB& b){ std::vector<double> v; v.reserve(b.size()); for(auto& x:b) v.push_back(x.c); return v; }
static std::vector<double> IxEmaS(const std::vector<double>& v,int n){ std::vector<double> o(v.size(),0.0); if(v.empty()) return o; double k=2.0/(n+1.0); o[0]=v[0]; for(size_t i=1;i<v.size();i++) o[i]=v[i]*k+o[i-1]*(1.0-k); return o; }
static std::vector<double> IxSmaS(const std::vector<double>& v,int n){ std::vector<double> o(v.size(),0.0); double s=0; for(size_t i=0;i<v.size();i++){ s+=v[i]; if((int)i>=n) s-=v[i-n]; o[i]=s/std::min<double>((double)i+1.0,(double)n); } return o; }
static std::vector<double> IxRsiS(const IxB& b,int n){ std::vector<double> o(b.size(),50.0); if((int)b.size()<=n) return o; double g=0,l=0; for(int i=1;i<=n;i++){ double d=b[i].c-b[i-1].c; if(d>0) g+=d; else l-=d; } g/=n; l/=n; o[n]=l<=0?100.0:100.0-100.0/(1.0+g/l);
    for(size_t i=n+1;i<b.size();i++){ double d=b[i].c-b[i-1].c; g=(g*(n-1)+(d>0?d:0))/n; l=(l*(n-1)+(d<0?-d:0))/n; o[i]=l<=0?100.0:100.0-100.0/(1.0+g/l); } return o; }
static std::vector<double> IxAtrS(const IxB& b,int n){ std::vector<double> o(b.size(),0.0); if(b.empty()) return o; double a=b[0].h-b[0].l; o[0]=a; for(size_t i=1;i<b.size();i++){ double tr=std::max({b[i].h-b[i].l,std::fabs(b[i].h-b[i-1].c),std::fabs(b[i].l-b[i-1].c)}); a=(i<(size_t)n)?(a*(double)i+tr)/((double)i+1.0):(a*(n-1)+tr)/n; o[i]=a; } return o; }
static bool IxPivH(const IxB& b,int i,int L,int R){ if(i-L<0||i+R>=(int)b.size()) return false; for(int j=i-L;j<=i+R;j++) if(j!=i&&b[j].h>b[i].h) return false; return true; }
static bool IxPivL(const IxB& b,int i,int L,int R){ if(i-L<0||i+R>=(int)b.size()) return false; for(int j=i-L;j<=i+R;j++) if(j!=i&&b[j].l<b[i].l) return false; return true; }
struct IxBrk{ int bar=0,dir=0,lvlBar=0; double level=0, opp=0; bool choch=false; };
// structure breaks: a close beyond the latest confirmed swing high (up) or low (down); CHoCH = the break goes against the trend before it
static std::vector<IxBrk> IxBreaks(const IxB& b,int len){
    std::vector<IxBrk> out; double ph=NAN,pl=NAN; int phb=0,plb=0; int trend=0; int n=(int)b.size();
    for(int i=0;i<n;i++){ int p=i-len; if(p>=len){ if(IxPivH(b,p,len,len)){ ph=b[p].h; phb=p; } if(IxPivL(b,p,len,len)){ pl=b[p].l; plb=p; } }
        if(!std::isnan(ph)&&b[i].c>ph){ IxBrk k; k.bar=i; k.dir=1; k.level=ph; k.lvlBar=phb; k.opp=std::isnan(pl)?b[i].l:pl; k.choch=(trend==-1); out.push_back(k); trend=1; ph=NAN; }
        else if(!std::isnan(pl)&&b[i].c<pl){ IxBrk k; k.bar=i; k.dir=-1; k.level=pl; k.lvlBar=plb; k.opp=std::isnan(ph)?b[i].h:ph; k.choch=(trend==1); out.push_back(k); trend=-1; pl=NAN; } }
    return out; }
static int IxLastBreakDir(const IxB& b,int len,bool chochOnly){ auto v=IxBreaks(b,len); if(v.empty()) return 0; auto& k=v.back(); if(k.bar!=(int)b.size()-1) return 0; if(chochOnly&&!k.choch) return 0; return k.dir; }
static bool IxBull(const TrBar& x){ return x.c>x.o; }
// 5  FVG Positioning Average: price reclaims the average of recent bullish gap floors (buy) or loses the average of recent bearish gap roofs (sell)
static int IxFvgAvg(const IxB& b,double){ int n=(int)b.size(); if(n<40) return 0; std::vector<double> up,dn; double atr=0; auto at=IxAtrS(b,50); for(int i=n-60<2?2:n-60;i<n;i++){ atr=at[i]*0.5; if(b[i].l>b[i-2].h&&b[i-1].c>b[i-2].h&&(b[i].l-b[i-2].h)>atr) up.push_back(b[i-2].h); if(b[i].h<b[i-2].l&&b[i-1].c<b[i-2].l&&(b[i-2].l-b[i].h)>atr) dn.push_back(b[i-2].l); }
    if(up.size()>10) up.erase(up.begin(),up.end()-10); if(dn.size()>10) dn.erase(dn.begin(),dn.end()-10); double ua=0,da=0; for(double v:up) ua+=v; for(double v:dn) da+=v; if(!up.empty()) ua/=up.size(); if(!dn.empty()) da/=dn.size();
    if(!up.empty()&&b[n-2].c<=ua&&b[n-1].c>ua) return 1; if(!dn.empty()&&b[n-2].c>=da&&b[n-1].c<da) return -1; return 0; }
// 6  FVG + Liquidity Sweep + CISD: sweep of a recent extreme inside an opposite gap, then a close through the sweep candle, then a fresh gap in the new direction
static int IxFvgSweepCisd(const IxB& b,double){ int n=(int)b.size(); if(n<50) return 0; auto at=IxAtrS(b,14); bool bearNow=b[n-3].l>b[n-1].h&&b[n-2].c<b[n-3].l, bullNow=b[n-3].h<b[n-1].l&&b[n-2].c>b[n-3].h; if(!bearNow&&!bullNow) return 0;
    for(int s=n-3;s>=n-20&&s>=25;s--){ double hi=-1e300,lo=1e300; for(int j=s-20;j<s;j++){ hi=std::max(hi,b[j].h); lo=std::min(lo,b[j].l); }
        if(bearNow&&b[s].h>hi&&b[s].c<hi){ bool inFvg=false; for(int g=s;g>=s-30&&g>=2;g--) if(b[g].h<b[g-2].l&&(b[g-2].l-b[g].h)>at[g]*0.5&&b[s].h>=b[g].h&&b[s].h<=b[g-2].l+at[g]){ inFvg=true; break; } bool cis=false; for(int c=s+1;c<=n-2;c++) if(b[c].c<b[s].l) cis=true; if(inFvg&&cis) return -1; }
        if(bullNow&&b[s].l<lo&&b[s].c>lo){ bool inFvg=false; for(int g=s;g>=s-30&&g>=2;g--) if(b[g].l>b[g-2].h&&(b[g].l-b[g-2].h)>at[g]*0.5&&b[s].l<=b[g].l&&b[s].l>=b[g-2].h-at[g]){ inFvg=true; break; } bool cis=false; for(int c=s+1;c<=n-2;c++) if(b[c].c>b[s].h) cis=true; if(inFvg&&cis) return 1; } }
    return 0; }
// 7  FVG Trailing Stop: averages of live bullish/bearish gap levels; the trend flips when price closes beyond the opposite average
static void IxFvgDisp(const IxB& b,int fvgLen,int smooth,std::vector<double>& bull,std::vector<double>& bear,std::vector<int>& nb,std::vector<int>& nr){
    int n=(int)b.size(); std::vector<double> bl,br,bs(n,0.0),rs(n,0.0); bull.assign(n,0.0); bear.assign(n,0.0); nb.assign(n,0); nr.assign(n,0); std::vector<double> bsma=IxSmaS(IxClose(b),smooth);
    for(int i=0;i<n;i++){ if(i>=2){ if(b[i].l>b[i-2].h&&b[i-1].c>b[i-2].h) bl.push_back(b[i-2].h); if(b[i].h<b[i-2].l&&b[i-1].c<b[i-2].l) br.push_back(b[i-2].l); }
        if((int)bl.size()>fvgLen) bl.erase(bl.begin()); if((int)br.size()>fvgLen) br.erase(br.begin()); for(int k=(int)bl.size()-1;k>=0;k--) if(b[i].c<bl[k]) bl.erase(bl.begin()+k); for(int k=(int)br.size()-1;k>=0;k--) if(b[i].c>br[k]) br.erase(br.begin()+k);
        double a=0,c=0; for(double v:bl) a+=v; for(double v:br) c+=v; bs[i]=bl.empty()?bsma[i]:a/bl.size(); rs[i]=br.empty()?bsma[i]:c/br.size(); nb[i]=(int)bl.size(); nr[i]=(int)br.size(); }
    bull=IxSmaS(bs,smooth); bear=IxSmaS(rs,smooth); }
static int IxFvgTrail(const IxB& b,double){ int n=(int)b.size(); if(n<30) return 0; std::vector<double> bu,be; std::vector<int> nb,nr; IxFvgDisp(b,5,9,bu,be,nb,nr); int os=0,prev=0; for(int i=0;i<n;i++){ prev=os; os=b[i].c>be[i]?1:(b[i].c<bu[i]?-1:os); } return (os!=prev)?os:0; }
// 8  FVG Sessions: a new gap in the direction of the day (above/below the day's open)
static int IxFvgSession(const IxB& b,double){ int n=(int)b.size(); if(n<10) return 0; long long day=b[n-1].t/86400; double dop=b[n-1].o; for(int i=n-1;i>=0&&b[i].t/86400==day;i--) dop=b[i].o; if(b[n-1].l>b[n-3].h&&b[n-2].c>b[n-3].h&&b[n-1].c>dop) return 1; if(b[n-1].h<b[n-3].l&&b[n-2].c<b[n-3].l&&b[n-1].c<dop) return -1; return 0; }
// 9  FVG Channel: fib levels between the two gap averages; a reversal candle after price travelled through the channel
static int IxFvgChannel(const IxB& b,double){ int n=(int)b.size(); if(n<40) return 0; std::vector<double> bu,be; std::vector<int> nb,nr; IxFvgDisp(b,5,9,bu,be,nb,nr); bool dc=false,uc=false; int sig=0;
    for(int i=std::max(2,n-60);i<n;i++){ double rng=std::fabs(bu[i]-be[i]), f5=bu[i]+rng*0.786, f1=bu[i]+rng*0.236; sig=0; bool gc=b[i-1].c>b[i-1].o, rc=b[i].c<b[i].o, gc2=b[i].c>b[i].o, rc1=b[i-1].c<b[i-1].o;
        if(b[i].c<f5&&!dc) dc=true; if(nr[i]==0&&dc&&(gc&&rc&&b[i].c<b[i-1].o)){ sig=-1; dc=false; }
        if(b[i].c>f1&&!uc) uc=true; if(nb[i]==0&&uc&&(rc1&&gc2&&b[i].c>b[i-1].o)){ sig=1; uc=false; } if(i==n-1) return sig; } return 0; }
// 10  Hidden Divergence (RSI): higher swing low with lower RSI low (buy), lower swing high with higher RSI high (sell); confirmed 3 candles after the swing
static int IxDiv(const IxB& b,bool hidden){ int n=(int)b.size(); const int L=5,R=3; if(n<40) return 0; auto rs=IxRsiS(b,14); int p=n-1-R; if(p<L+2) return 0;
    if(IxPivL(b,p,L,R)){ for(int q=p-L-1;q>=std::max(L,p-60);q--) if(IxPivL(b,q,L,R)){ if(hidden){ if(b[p].l>b[q].l&&rs[p]<rs[q]) return 1; } else if(b[p].l<b[q].l&&rs[p]>rs[q]) return 1; break; } }
    if(IxPivH(b,p,L,R)){ for(int q=p-L-1;q>=std::max(L,p-60);q--) if(IxPivH(b,q,L,R)){ if(hidden){ if(b[p].h<b[q].h&&rs[p]>rs[q]) return -1; } else if(b[p].h>b[q].h&&rs[p]<rs[q]) return -1; break; } }
    return 0; }
static int IxHiddenDiv(const IxB& b,double){ return IxDiv(b,true); }
static int IxRsiDiv(const IxB& b,double){ return IxDiv(b,false); }
// 11  Rubber Band Liquidity: trend, then a tight range, then a sweep of the range edge, then a break the other way (continuation)
static int IxRubber(const IxB& b,double){ int n=(int)b.size(); if(n<90) return 0; auto at=IxAtrS(b,14); const int TL=30,RL=15;
    for(int k=n-4;k>=n-30&&k-RL-TL>=0;k--){ double hi=-1e300,lo=1e300; for(int j=k-RL+1;j<=k;j++){ hi=std::max(hi,b[j].h); lo=std::min(lo,b[j].l); } if(hi-lo>=3.0*at[k]) continue; int t0=k-RL; double mv=b[t0].c-b[t0-TL].c; bool bt=mv>2.0*at[t0-TL], st=mv<-2.0*at[t0-TL];
        if(bt){ bool sw=false; for(int s=k+1;s<=n-2;s++) if(b[s].l<lo&&b[s].c>lo) sw=true; if(sw&&b[n-1].c>hi&&b[n-2].c<=hi) return 1; }
        if(st){ bool sw=false; for(int s=k+1;s<=n-2;s++) if(b[s].h>hi&&b[s].c<hi) sw=true; if(sw&&b[n-1].c<lo&&b[n-2].c>=lo) return -1; } } return 0; }
// 12  HTF Swing Structure Signals: a structure break in the direction of the slow trend (EMA 50)
static int IxHtfSwing(const IxB& b,double){ int n=(int)b.size(); if(n<60) return 0; int d=IxLastBreakDir(b,5,false); if(d==0) return 0; auto em=IxEmaS(IxClose(b),50); int t=b[n-1].c>em[n-1]?1:(b[n-1].c<em[n-1]?-1:0); return d==t?d:0; }
// 13  Lower TF Momentum Projection: two candles against, small second body, then a candle back through the midpoint of the second
static int IxMomentum(const IxB& b,double){ int n=(int)b.size(); if(n<4) return 0; auto& c0=b[n-1]; auto& c1=b[n-2]; auto& c2=b[n-3]; double s1=std::fabs(c1.c-c1.o), s2=std::fabs(c2.c-c2.o);
    if(c2.c<c2.o&&c1.c<c1.o&&s1<s2*0.6&&c0.c>c0.o&&c0.c>(c1.o+c1.c)/2) return 1; if(c2.c>c2.o&&c1.c>c1.o&&s1<s2*0.6&&c0.c<c0.o&&c0.c<(c1.o+c1.c)/2) return -1; return 0; }
// 14  MSS Sweeps: after a structure shift, a wick through the protected level that closes back and in the new direction
static int IxMssSweep(const IxB& b,double){ int n=(int)b.size(); if(n<40) return 0; auto v=IxBreaks(b,5); if(v.empty()) return 0; auto& k=v.back(); if(k.bar>=n-1||n-1-k.bar>40) return 0; double pr=k.opp;
    if(k.dir>0&&b[n-1].l<pr&&b[n-1].c>pr&&b[n-1].c>b[n-1].o) return 1; if(k.dir<0&&b[n-1].h>pr&&b[n-1].c<pr&&b[n-1].c<b[n-1].o) return -1; return 0; }
// 15  CHoCH Sweep: the last swing extreme is swept and rejected, then the opposite swing is broken
static int IxChochSweep(const IxB& b,double){ int n=(int)b.size(); if(n<50) return 0; int ph=-1,pl=-1; for(int i=n-6;i>=5;i--){ if(ph<0&&IxPivH(b,i,5,5)) ph=i; if(pl<0&&IxPivL(b,i,5,5)) pl=i; if(ph>=0&&pl>=0) break; } if(ph<0||pl<0) return 0;
    if(b[n-1].c<b[pl].l&&b[n-2].c>=b[pl].l){ for(int s=std::max(ph+1,n-25);s<n-1;s++) if(b[s].h>b[ph].h&&b[s].c<b[ph].h) return -1; }
    if(b[n-1].c>b[ph].h&&b[n-2].c<=b[ph].h){ for(int s=std::max(pl+1,n-25);s<n-1;s++) if(b[s].l<b[pl].l&&b[s].c>b[pl].l) return 1; } return 0; }
// 16  KNN Supertrend Horizon: supertrend direction confirmed by the vote of the nearest past bars (RSI and volatility features)
static std::vector<int> IxSuper(const IxB& b,int len,double f){ int n=(int)b.size(); std::vector<int> d(n,1); auto at=IxAtrS(b,len); double fu=0,fl=0; for(int i=0;i<n;i++){ double m=(b[i].h+b[i].l)/2, u=m+f*at[i], l=m-f*at[i]; if(i==0){ fu=u; fl=l; continue; } double pu=fu,pl=fl; fu=(u<pu||b[i-1].c>pu)?u:pu; fl=(l>pl||b[i-1].c<pl)?l:pl; d[i]=d[i-1]; if(d[i-1]==-1&&b[i].c>pu) d[i]=1; else if(d[i-1]==1&&b[i].c<pl) d[i]=-1; } return d; }
static int IxKnnSuper(const IxB& b,double){ int n=(int)b.size(); if(n<70) return 0; auto st=IxSuper(b,10,3.0); auto rs=IxRsiS(b,14); auto at=IxAtrS(b,14); std::vector<double> f2(n); for(int i=0;i<n;i++) f2[i]=at[i]/std::max(1e-12,b[i].c)*100.0; double mx=1e-12; for(int i=14;i<n;i++) mx=std::max(mx,f2[i]);
    auto prob=[&](int i)->double{ std::vector<std::pair<double,int>> d; for(int j=std::max(15,i-100);j<i;j++){ double a=(rs[i]-rs[j])/100.0, c=(f2[i]-f2[j])/mx; d.push_back({a*a+c*c,st[j]}); } if(d.size()<8) return 50.0; std::sort(d.begin(),d.end()); int bu=0,be=0; for(int k=0;k<5;k++){ if(d[k].second>0) bu++; else be++; } return 100.0*bu/(bu+be); };
    double sm=50; bool bullish=false,prevB=false; for(int i=n-14;i<n;i++){ double p=prob(i); sm=sm*0.6+p*0.4; prevB=bullish; if(sm>55) bullish=true; else if(sm<45) bullish=false; } if(bullish!=prevB&&((bullish&&st[n-1]>0)||(!bullish&&st[n-1]<0))) return bullish?1:-1; return 0; }
// 17  Structure & Trend Dashboard: the trend flips (change of character)
static int IxTrendFlip(const IxB& b,double){ return IxLastBreakDir(b,5,true); }
// 18  Short-Term Order Block Rejections: price taps the candle that started the last structure shift and closes away from it with a strong body
static int IxObReject(const IxB& b,double){ int n=(int)b.size(); if(n<40) return 0; auto v=IxBreaks(b,5); for(int q=(int)v.size()-1;q>=0;q--){ auto& k=v[q]; if(!k.choch) continue; if(n-1-k.bar>50||k.bar>=n-1) return 0; int z=-1; double best=k.dir>0?1e300:-1e300;
        for(int j=k.lvlBar;j<k.bar;j++){ if(k.dir>0&&b[j].c<b[j].o&&b[j].l<best){ best=b[j].l; z=j; } if(k.dir<0&&b[j].c>b[j].o&&b[j].h>best){ best=b[j].h; z=j; } } if(z<0) return 0; auto& x=b[n-1]; double rg=std::max(1e-12,x.h-x.l), body=std::fabs(x.c-x.o)/rg*100.0;
        if(k.dir>0&&x.l<=b[z].h&&x.c>b[z].h&&x.c>x.o&&body>=40) return 1; if(k.dir<0&&x.h>=b[z].l&&x.c<b[z].l&&x.c<x.o&&body>=40) return -1; return 0; } return 0; }
// 19  Valid BOS Pullback: break of structure, then a pullback to the broken level that holds
static int IxBosPull(const IxB& b,double atr){ int n=(int)b.size(); if(n<40) return 0; auto v=IxBreaks(b,5); if(v.empty()) return 0; auto& k=v.back(); if(n-1-k.bar<2||n-1-k.bar>30) return 0; double tol=0.25*atr; auto& x=b[n-1];
    if(k.dir>0&&x.l<=k.level+tol&&x.c>k.level&&x.c>x.o) return 1; if(k.dir<0&&x.h>=k.level-tol&&x.c<k.level&&x.c<x.o) return -1; return 0; }
// 20  HTF CISD Projections: a change in the state of delivery: after a run of down closes, a close back above the run's open (and the reverse)
static int IxCisd(const IxB& b,double){ int n=(int)b.size(); if(n<12) return 0; int e=n-2; if(e<2) return 0; bool down=b[e].c<b[e-1].c; int s=e; while(s>1&&((b[s-1].c<b[s-2].c)==down)) s--; double op=b[s].o; auto& x=b[n-1];
    if(down&&x.c>=b[n-2].c&&x.c>op&&b[n-2].c<=op) return 1; if(!down&&x.c<b[n-2].c&&x.c<op&&b[n-2].c>=op) return -1; return 0; }
// 21  AMD POC Trade Setup: accumulation range, a manipulation poke beyond it, then a strong close through the range's point of control
static int IxAmd(const IxB& b,double){ int n=(int)b.size(); if(n<50) return 0; auto at=IxAtrS(b,14); const int AL=20; int e=n-8; double hi=-1e300,lo=1e300; for(int j=e-AL+1;j<=e;j++){ hi=std::max(hi,b[j].h); lo=std::min(lo,b[j].l); } if(hi-lo>4.0*at[e]) return 0;
    std::vector<double> cl; for(int j=e-AL+1;j<=e;j++) cl.push_back(b[j].c); std::sort(cl.begin(),cl.end()); double poc=cl[cl.size()/2]; bool mh=false,ml=false; for(int j=e+1;j<n-1;j++){ if(b[j].h>hi) mh=true; if(b[j].l<lo) ml=true; } auto& x=b[n-1]; double rg=std::max(1e-12,x.h-x.l);
    if(mh&&!ml&&x.c<poc&&b[n-2].c>=poc&&(x.h-x.c)/rg>0.6) return -1; if(ml&&!mh&&x.c>poc&&b[n-2].c<=poc&&(x.c-x.l)/rg>0.6) return 1; return 0; }
// 22  Higher Timeframe Stochastic Buckets: the stochastic enters oversold (buy) or overbought (sell)
static int IxStochBucket(const IxB& b,double){ int n=(int)b.size(); if(n<30) return 0; std::vector<double> k(n,50.0); for(int i=13;i<n;i++){ double hh=-1e300,ll=1e300; for(int j=i-13;j<=i;j++){ hh=std::max(hh,b[j].h); ll=std::min(ll,b[j].l); } k[i]=hh>ll?(b[i].c-ll)/(hh-ll)*100.0:50.0; } auto s=IxSmaS(k,3); if(s[n-1]<=20&&s[n-2]>20) return 1; if(s[n-1]>=80&&s[n-2]<80) return -1; return 0; }
// 23  MS Fib Quarters: a swing break that forms a new zone
static int IxMsFib(const IxB& b,double){ return IxLastBreakDir(b,5,false); }
// 24  Volumetric Regression Heatmap: regression channel; while volatility contracts, price crossing back inside a band signals
static int IxRegression(const IxB& b,double){ int n=(int)b.size(); if(n<60) return 0; auto a1=IxAtrS(b,20), a2=IxAtrS(b,100); if(!(a1[n-1]<a2[n-1])) return 0; int len=std::min(100,n-2); auto fit=[&](int end,double& pred,double& sd){ int s=end-len+1; double sx=0,sy=0,sxx=0,sxy=0; for(int i=0;i<len;i++){ double y=b[s+i].c; sx+=i; sy+=y; sxx+=(double)i*i; sxy+=i*y; } double den=len*sxx-sx*sx; double m=den!=0?(len*sxy-sx*sy)/den:0, c=(sy-m*sx)/len; double ss=0; for(int i=0;i<len;i++){ double r=b[s+i].c-(c+m*i); ss+=r*r; } sd=std::sqrt(ss/len); pred=c+m*(len-1); };
    double p1,s1,p0,s0; fit(n-1,p1,s1); fit(n-2,p0,s0); double up1=p1+2*s1, lo1=p1-2*s1, up0=p0+2*s0, lo0=p0-2*s0; if(b[n-2].c<lo0&&b[n-1].c>=lo1) return 1; if(b[n-2].c>up0&&b[n-1].c<=up1) return -1; return 0; }
// 25  Price Pattern Match: the last 15 closes are compared with every earlier window; the best match (correlation >= 0.9) predicts the move that followed it
static int IxPatternMatch(const IxB& b,double){ int n=(int)b.size(); const int Lw=15,span=5; if(n<Lw+span+20) return 0; std::vector<double> c=IxClose(b); auto corr=[&](int s1,int s2){ double m1=0,m2=0; for(int i=0;i<Lw;i++){ m1+=c[s1+i]; m2+=c[s2+i]; } m1/=Lw; m2/=Lw; double xy=0,xx=0,yy=0; for(int i=0;i<Lw;i++){ double a=c[s1+i]-m1,d=c[s2+i]-m2; xy+=a*d; xx+=a*a; yy+=d*d; } return (xx>0&&yy>0)?xy/std::sqrt(xx*yy):0.0; };
    int cur=n-Lw; double best=-2; int bi=-1; for(int s=0;s+Lw+span<cur;s++){ double r=corr(cur,s); if(r>best){ best=r; bi=s; } } if(bi<0||best<0.9) return 0; double mv=c[bi+Lw-1+span]-c[bi+Lw-1]; double th=0.2*IxAtrS(b,14)[n-1]; return mv>th?1:(mv<-th?-1:0); }
// 26  Matrix Profile: nearest earlier window by z-normalised distance (a repeating motif); the move that followed it is expected again
static int IxMatrixProfile(const IxB& b,double){ int n=(int)b.size(); const int m=12,fw=3; if(n<m+fw+30) return 0; std::vector<double> c=IxClose(b); auto zn=[&](int s,std::vector<double>& o){ double mu=0; for(int i=0;i<m;i++) mu+=c[s+i]; mu/=m; double sd=0; for(int i=0;i<m;i++) sd+=(c[s+i]-mu)*(c[s+i]-mu); sd=std::sqrt(sd/m); if(sd<1e-12) return false; o.assign(m,0.0); for(int i=0;i<m;i++) o[i]=(c[s+i]-mu)/sd; return true; };
    std::vector<double> a,z; int cur=n-m; if(!zn(cur,a)) return 0; double best=1e300; int bi=-1; for(int s=0;s+m+fw<cur-m/2;s++){ if(!zn(s,z)) continue; double d=0; for(int i=0;i<m;i++) d+=(a[i]-z[i])*(a[i]-z[i]); d=std::sqrt(d); if(d<best){ best=d; bi=s; } } if(bi<0||best>0.35*std::sqrt(2.0*m)) return 0; double mv=c[bi+m-1+fw]-c[bi+m-1]; double th=0.2*IxAtrS(b,14)[n-1]; return mv>th?1:(mv<-th?-1:0); }
// 27  NQES Week Day Probability (session range): the first break of the overnight range (00:00-08:00 broker time) after it ends
static int IxSessionBreak(const IxB& b,double){ int n=(int)b.size(); if(n<20) return 0; long long day=b[n-1].t/86400; int hr=(int)((b[n-1].t/3600)%24); if(hr<8) return 0; double hi=-1e300,lo=1e300; int cnt=0,first=-1; for(int i=n-1;i>=0&&b[i].t/86400==day;i--){ if(((b[i].t/3600)%24)<8){ hi=std::max(hi,b[i].h); lo=std::min(lo,b[i].l); cnt++; } else first=i; } if(cnt<3||first<0) return 0; bool pre=false; for(int i=first;i<n-1;i++) if(b[i].c>hi||b[i].c<lo) pre=true; if(pre) return 0; if(b[n-1].c>hi) return 1; if(b[n-1].c<lo) return -1; return 0; }
// 28  Smart Money Concepts: an internal structure break confirmed by the candle shape
static int IxSmc(const IxB& b,double){ int n=(int)b.size(); int d=IxLastBreakDir(b,5,false); if(d==0) return 0; auto& x=b[n-1]; bool bb=x.h-std::max(x.c,x.o)>std::min(x.c,x.o-x.l), sb=x.h-std::max(x.c,x.o)<std::min(x.c,x.o-x.l); return (d>0&&bb)?1:((d<0&&sb)?-1:0); }
// 29  Sweeps & IFVGs: a wick through an untouched swing that closes back (sweep), or a close through a gap that failed (inverse gap)
static int IxSweepIfvg(const IxB& b,double){ int n=(int)b.size(); if(n<30) return 0; auto& x=b[n-1];
    for(int p=n-1-5;p>=std::max(5,n-120);p--){ if(IxPivH(b,p,5,5)){ bool brk=false; for(int j=p+1;j<n-1;j++) if(b[j].c>b[p].h){ brk=true; break; } if(!brk&&x.h>b[p].h&&x.c<b[p].h) return -1; } if(IxPivL(b,p,5,5)){ bool brk=false; for(int j=p+1;j<n-1;j++) if(b[j].c<b[p].l){ brk=true; break; } if(!brk&&x.l<b[p].l&&x.c>b[p].l) return 1; } }
    for(int g=n-2;g>=std::max(2,n-40);g--){ if(b[g].l>b[g-2].h&&b[g-1].c>b[g-2].h){ double bot=b[g-2].h; if(b[n-2].c>=bot&&x.c<bot&&n-1>g) return -1; } if(b[g].h<b[g-2].l&&b[g-1].c<b[g-2].l){ double top=b[g-2].l; if(b[n-2].c<=top&&x.c>top&&n-1>g) return 1; } } return 0; }
// ---- Added indicators, set 1: entry conditions only, newest closed candle, no lookahead.
// Ported from community scripts; each script keeps its own licence (MPL 2.0 or CC BY-NC-SA 4.0).
static std::vector<double> NxVol(const IxB& b){ std::vector<double> v; v.reserve(b.size()); for(auto& x:b) v.push_back(x.v); return v; }
static int NxUp(double a1,double a0,double b1,double b0){ return a0>b0&&a1<=b1; }   // a crossed above b
static int NxDn(double a1,double a0,double b1,double b0){ return a0<b0&&a1>=b1; }
static double NxHi(const IxB& b,int i,int n){ double m=b[i].h; for(int j=std::max(0,i-n+1);j<=i;j++) m=std::max(m,b[j].h); return m; }
static double NxLo(const IxB& b,int i,int n){ double m=b[i].l; for(int j=std::max(0,i-n+1);j<=i;j++) m=std::min(m,b[j].l); return m; }
static std::vector<double> NxRma(const std::vector<double>& v,int n){ std::vector<double> o(v.size(),0.0); if(v.empty()) return o; o[0]=v[0]; for(size_t i=1;i<v.size();i++) o[i]=(o[i-1]*(n-1)+v[i])/n; return o; }
static std::vector<double> NxWma(const std::vector<double>& v,int n){ std::vector<double> o(v.size(),0.0); for(int i=0;i<(int)v.size();i++){ double s=0,w=0; for(int k=0;k<n&&i-k>=0;k++){ s+=v[i-k]*(n-k); w+=n-k; } o[i]=s/w; } return o; }
static std::vector<double> NxAdx(const IxB& b,int di,int sm){ int n=(int)b.size(); std::vector<double> tr(n,0),p(n,0),m(n,0),dx(n,0); for(int i=1;i<n;i++){ double up=b[i].h-b[i-1].h,dn=b[i-1].l-b[i].l; p[i]=(up>dn&&up>0)?up:0; m[i]=(dn>up&&dn>0)?dn:0; tr[i]=std::max({b[i].h-b[i].l,std::fabs(b[i].h-b[i-1].c),std::fabs(b[i].l-b[i-1].c)}); }
    auto t=NxRma(tr,di),pp=NxRma(p,di),mm=NxRma(m,di); for(int i=0;i<n;i++){ if(t[i]<=0) continue; double a=100*pp[i]/t[i],c=100*mm[i]/t[i],s=a+c; dx[i]=std::fabs(a-c)/(s==0?1:s); } auto x=NxRma(dx,sm); for(auto& v:x) v*=100; return x; }

// Buy/sell signals with support/resistance: SMA 12/26 cross
static int IxMaCross(const IxB& b,double){ int n=(int)b.size(); if(n<28) return 0; auto c=IxClose(b); auto f=IxSmaS(c,12),s=IxSmaS(c,26); if(NxUp(f[n-2],f[n-1],s[n-2],s[n-1])) return 1; if(NxDn(f[n-2],f[n-1],s[n-2],s[n-1])) return -1; return 0; }
// AI Volume Breakout: 4x volume jump with a 1% body along SMA20, 10-bar cooldown
static int IxVolBreakout(const IxB& b,double){ int n=(int)b.size(); if(n<40) return 0; auto c=IxClose(b); auto s=IxSmaS(c,20); auto a=IxAtrS(b,14); int last=-100,sig=0;
    for(int i=std::max(20,n-200);i<n;i++){ sig=0; if(i-last<10) continue; if(b[i-1].v<=0||b[i].v/b[i-1].v<4.0||a[i]/c[i]>=0.01||std::fabs(b[i].c-b[i].o)/b[i].o<0.010) continue; if(c[i]>s[i]&&b[i].c>b[i].o) sig=1; else if(c[i]<s[i]&&b[i].c<b[i].o) sig=-1; if(sig) last=i; } return sig; }
// Support/Resistance scalping: stop entry through the lowest hlc3(10) of 5 bars ago
static int IxIronSR(const IxB& b,double){ int n=(int)b.size(); if(n<20) return 0; double lv=1e300; for(int j=n-15;j<=n-6;j++) lv=std::min(lv,(b[j].h+b[j].l+b[j].c)/3.0); if(NxUp(b[n-2].c,b[n-1].c,lv,lv)) return 1; if(NxDn(b[n-2].c,b[n-1].c,lv,lv)) return -1; return 0; }
// Scalper Pro (gold): pivot(3) breakout out of consolidation, 30-bar cooldown
static int IxScalperProGold(const IxB& b,double){ int n=(int)b.size(); if(n<40) return 0; auto a=IxAtrS(b,14); double ph=NAN,pl=NAN; int last=-1000,sig=0;
    for(int i=std::max(11,n-300);i<n;i++){ int p=i-3; if(IxPivH(b,p,3,3)) ph=b[p].h; if(IxPivL(b,p,3,3)) pl=b[p].l; sig=0; if(std::isnan(ph)||std::isnan(pl)||i-last<30||NxHi(b,i-1,10)-NxLo(b,i-1,10)>a[i]*3.0) continue;
        if(b[i].c>b[i].o&&b[i].c>ph&&b[i-1].c<=ph&&b[i].l>pl&&b[i].c>pl) sig=1; else if(b[i].c<b[i].o&&b[i].c<pl&&b[i-1].c>=pl&&b[i].h<ph&&b[i].c<ph) sig=-1; if(sig) last=i; } return sig; }
// Smart Grid pullback: beyond grid level 5 from close[20], stretched RSI, turning candle
static int IxSmartGrid(const IxB& b,double){ int n=(int)b.size(); if(n<40) return 0; double at=IxAtrS(b,10)[n-1], r=IxRsiS(b,14)[n-1], base=b[n-21].c, g=6*at*0.35; auto& x=b[n-1]; if(x.c<base-g&&(x.h-x.l)/x.l>0.003&&r<30&&x.c>x.o) return 1; if(x.c>base+g&&(x.h-x.l)/x.h>0.003&&r>70&&x.c<x.o) return -1; return 0; }
// Scalping Ichimoku: conversion/base cross state plus cloud cross, alternating buy and sell
static int IxIchiScalp(const IxB& b,double){ int n=(int)b.size(); if(n<90) return 0; auto mid=[&](int i,int len){ double hi=b[i].c,lo=b[i].c; for(int j=std::max(0,i-len+1);j<=i;j++){ hi=std::max(hi,b[j].c); lo=std::min(lo,b[j].c); } return (hi+lo)/2; };
    std::vector<double> cv(n),bs(n),l1(n),l2(n); for(int i=0;i<n;i++){ cv[i]=mid(i,9); bs[i]=mid(i,26); l1[i]=(cv[i]+bs[i])/2; l2[i]=mid(i,52); } bool lc=false,up=false,dn=false,p1=false,p2=false,buy=true,sell=true; int sig=0;
    for(int i=26;i<n;i++){ sig=0; if(NxUp(cv[i-1],cv[i],bs[i-1],bs[i])) lc=true; if(NxDn(cv[i-1],cv[i],bs[i-1],bs[i])) lc=false; double top=std::max(l1[i-25],l2[i-25]),bot=std::min(l1[i-25],l2[i-25]),top0=std::max(l1[i-26],l2[i-26]),bot0=std::min(l1[i-26],l2[i-26]);
        if(NxUp(b[i-1].c,b[i].c,top0,top)) up=true; if(NxDn(b[i-1].c,b[i].c,top0,top)) up=false; if(NxDn(b[i-1].c,b[i].c,bot0,bot)) dn=true; if(NxUp(b[i-1].c,b[i].c,bot0,bot)) dn=false;
        bool c1=up&&lc,c2=dn&&lc; if(c1&&!p1&&buy){ buy=false; sell=true; sig=1; } if(c2&&!p2&&sell){ buy=true; sell=false; sig=-1; } p1=c1; p2=c2; } return sig; }
// Bollinger(60,2) + RSI(20) 35/65 cross + ADX below 32
static int IxBbRsiAdx(const IxB& b,double){ int n=(int)b.size(); if(n<80) return 0; double m=0,v=0; for(int i=n-60;i<n;i++) m+=b[i].c; m/=60; for(int i=n-60;i<n;i++) v+=(b[i].c-m)*(b[i].c-m); double up=m+2*std::sqrt(v/60); auto r=IxRsiS(b,20); if(NxAdx(b,14,14)[n-1]>=32) return 0;
    if(b[n-1].c<up&&NxUp(r[n-2],r[n-1],35,35)) return 1; if(b[n-1].c>up&&NxDn(r[n-2],r[n-1],65,65)) return -1; return 0; }
// Scalping signals (5 min): RSI 7/28 cross filtered by SMA 10 and SMA 200
static int IxRsiCross(const IxB& b,double){ int n=(int)b.size(); if(n<201) return 0; auto c=IxClose(b); double f=IxSmaS(c,10)[n-1],s=IxSmaS(c,200)[n-1]; auto a=IxRsiS(b,7),z=IxRsiS(b,28); if(c[n-1]>f&&c[n-1]>s&&NxUp(a[n-2],a[n-1],z[n-2],z[n-1])) return 1; if(c[n-1]<f&&c[n-1]<s&&NxDn(a[n-2],a[n-1],z[n-2],z[n-1])) return -1; return 0; }
// Gold 1 minute K-neighbour scalper: similar RSI/MFI/ROC bars vote, with a volume floor
static int IxGoldKnn(const IxB& b,double){ int n=(int)b.size(); if(n<50) return 0; auto r=IxRsiS(b,7); auto mfi=[&](int i){ double p=0,m=0; for(int j=i-6;j<=i;j++){ double t=(b[j].h+b[j].l+b[j].c)/3,y=(b[j-1].h+b[j-1].l+b[j-1].c)/3; if(t>y) p+=t*b[j].v; else if(t<y) m+=t*b[j].v; } return m<=0?100.0:100.0-100.0/(1.0+p/m); }; auto roc=[&](int i){ return 100*(b[i].c-b[i-3].c)/b[i-3].c; };
    double sv=0; for(int i=n-20;i<n;i++) sv+=b[i].v; if(!(b[n-1].v>sv/20*0.8)) return 0; double f1=r[n-1],f2=mfi(n-1),f3=roc(n-1); int bv=0,se=0; for(int i=1;i<=30;i++){ int k=n-1-i; double d=std::log(1+std::fabs(f1-r[k]))+std::log(1+std::fabs(f2-mfi(k)))+std::log(1+std::fabs(f3-roc(k))); if(d<10.0){ if(b[k].c>b[k-1].c) bv++; else se++; } } return bv>se?1:(se>bv?-1:0); }
// Liquidity Sniper Pro: EMA50 reclaim in the EMA50/200 trend, strong volume, 15m agreement when there is enough history
static int IxLiqSniper(const IxB& b,double){ int n=(int)b.size(); if(n<200) return 0; auto c=IxClose(b); auto f=IxEmaS(c,50),s=IxEmaS(c,200); double sv=0; for(int i=n-20;i<n;i++) sv+=b[i].v; if(!(b[n-1].v>sv/20*1.2)) return 0;
    std::vector<double> h; for(int i=0;i<n;i++){ if(i+1<n&&b[i].t/900==b[i+1].t/900) continue; h.push_back(b[i].c); } int ht=0; if(h.size()>=50){ double a=IxEmaS(h,50).back(),z=IxEmaS(h,200).back(); ht=a>z?1:(a<z?-1:0); }
    if(f[n-1]>s[n-1]&&NxUp(c[n-2],c[n-1],f[n-2],f[n-1])&&ht>=0) return 1; if(f[n-1]<s[n-1]&&NxDn(c[n-2],c[n-1],f[n-2],f[n-1])&&ht<=0) return -1; return 0; }
// ITG scalper: TEMA(14) slope with a MACD noise filter, alternating
static int IxItg(const IxB& b,double){ int n=(int)b.size(); if(n<60) return 0; auto c=IxClose(b); auto e1=IxEmaS(c,14),e2=IxEmaS(e1,14),e3=IxEmaS(e2,14),f=IxEmaS(c,12),s=IxEmaS(c,26); std::vector<double> m(n); for(int i=0;i<n;i++) m[i]=f[i]-s[i]; auto sg=IxSmaS(m,9); bool in=false; int sig=0; double prev=3*(e1[0]-e2[0])+e3[0];
    for(int i=1;i<n;i++){ double o=3*(e1[i]-e2[i])+e3[i]; bool up=o>=prev; prev=o; sig=0; if(up&&!in&&m[i]>=sg[i]){ sig=1; in=true; } else if(!up&&in&&m[i]<sg[i]){ sig=-1; in=false; } } return sig; }
// EMA + ADX + RSI scalper
static int IxEmaAdxRsi(const IxB& b,double){ int n=(int)b.size(); if(n<60) return 0; double e=IxEmaS(IxClose(b),50)[n-1]; if(NxAdx(b,5,5)[n-1]<=30) return 0; auto r=IxRsiS(b,3); bool os=false,ob=false; for(int i=n-3;i<n;i++){ if(r[i]<=20) os=true; if(r[i]>=80) ob=true; } auto& x=b[n-1]; if(x.l>e&&os&&x.c>b[n-2].h) return 1; if(x.h<e&&ob&&x.c<b[n-2].l) return -1; return 0; }
// Liquidity zones: sweep of a volume-backed swing zone that closes back
static int IxLiqZones(const IxB& b,double){ int n=(int)b.size(); if(n<60) return 0; double atr=IxAtrS(b,200)[n-1]; auto va=IxSmaS(NxVol(b),8); double m=0,q=0; int k=std::min(500,n); for(int i=n-k;i<n;i++) m+=va[i]; m/=k; for(int i=n-k;i<n;i++) q+=(va[i]-m)*(va[i]-m); double sd=std::sqrt(q/k); if(sd<=0) return 0; int found=0;
    for(int p=n-10;p>=std::max(10,n-300)&&found<10;p--){ bool hi=IxPivH(b,p,10,8),lo=IxPivL(b,p,10,8); if((!hi&&!lo)||va[p+8]/sd<=2.0) continue; found++; double y=hi?b[p].h+atr:b[p].l-atr; bool used=false; for(int j=p+9;j<n-1;j++) if(b[j].h>y&&b[j].l<y){ used=true; break; } if(used) continue;
        if(hi&&b[n-1].h>y&&b[n-1].c<y) return -1; if(lo&&b[n-1].l<y&&b[n-1].c>y) return 1; } return 0; }
// AI breakout: close through the previous 20-bar extreme on the right side of the adaptive average
static int IxAdaptBreak(const IxB& b,double){ int n=(int)b.size(); if(n<60) return 0; auto f=IxEmaS(IxClose(b),20),s=IxEmaS(f,20); double ad=f[n-1]+1.5*(f[n-1]-s[n-1]), h1=NxHi(b,n-2,20),l1=NxLo(b,n-2,20),h0=NxHi(b,n-3,20),l0=NxLo(b,n-3,20); if(NxUp(b[n-2].c,b[n-1].c,h0,h1)&&b[n-1].c>ad) return 1; if(NxDn(b[n-2].c,b[n-1].c,l0,l1)&&b[n-1].c<ad) return -1; return 0; }
// Scalping pullback tool: Heikin Ashi recovery through the price action channel in the EMA 89/200 trend
static int IxPacPull(const IxB& b,double){ int n=(int)b.size(); if(n<210) return 0; std::vector<double> hc(n),ho(n),hh(n),hl(n); for(int i=0;i<n;i++){ hc[i]=(b[i].o+b[i].h+b[i].l+b[i].c)/4; ho[i]=i?(ho[i-1]+hc[i-1])/2:(b[i].o+b[i].c)/2; hh[i]=std::max({b[i].h,ho[i],hc[i]}); hl[i]=std::min({b[i].l,ho[i],hc[i]}); }
    auto f=IxEmaS(hc,89),m=IxEmaS(hc,200),pc=IxEmaS(hc,34),pl=IxEmaS(hl,34),pu=IxEmaS(hh,34); int dir=0,below=-1000,above=-1000,sig=0;
    for(int i=0;i<n;i++){ if(hc[i]<pc[i]) below=i; if(hc[i]>pc[i]) above=i; int tr=(f[i]>m[i]&&pl[i]>m[i])?1:((f[i]<m[i]&&pu[i]<m[i])?-1:0); bool buy=tr==1&&ho[i]<pu[i]&&hc[i]>pu[i]&&i-below<=3, sell=tr==-1&&ho[i]>pl[i]&&hc[i]<pl[i]&&i-above<=3; int was=dir;
        dir=(dir==1&&hc[i]<pc[i])?0:((dir==-1&&hc[i]>pc[i])?0:((dir==0&&buy)?1:((dir==0&&sell)?-1:dir))); sig=(was==0)?dir:0; } return sig; }
// AI Trend Navigator: kNN average of hl2 smoothed by WMA; signals where it turns
static int IxKnnTurn(const IxB& b,double){ int n=(int)b.size(); if(n<60) return 0; std::vector<double> h(n); for(int i=0;i<n;i++) h[i]=(b[i].h+b[i].l)/2; auto v=IxSmaS(h,5),t=NxRma(IxClose(b),5); std::vector<double> k(n,0); for(int i=0;i<n;i++){ std::vector<std::pair<double,double>> d; for(int j=1;j<=30&&i-j>=0;j++) d.push_back({std::fabs(t[i]-v[i-j]),v[i-j]}); if(d.size()<3){ k[i]=b[i].c; continue; } std::partial_sort(d.begin(),d.begin()+3,d.end()); k[i]=(d[0].second+d[1].second+d[2].second)/3; }
    auto w=NxWma(k,5); if(w[n-2]<w[n-1]&&w[n-2]<=w[n-3]) return 1; if(w[n-2]>w[n-1]&&w[n-2]>=w[n-3]) return -1; return 0; }
// Scalping swing tool: candle breaking the price action channel with the EMA200 trend
static int IxPacSwing(const IxB& b,double){ int n=(int)b.size(); if(n<200) return 0; std::vector<double> h(n),l(n); for(int i=0;i<n;i++){ h[i]=b[i].h; l[i]=b[i].l; } auto c=IxClose(b); auto pc=IxEmaS(c,10),pu=IxEmaS(h,10),pl=IxEmaS(l,10),e=IxEmaS(c,200); auto& x=b[n-1]; if(x.c>x.o&&x.c>pu[n-1]&&b[n-2].c<pu[n-2]&&pc[n-1]>e[n-1]) return 1; if(x.c<x.o&&x.c<pl[n-1]&&b[n-2].c>pl[n-2]&&pc[n-1]<e[n-1]) return -1; return 0; }
// Trend channels with liquidity breaks: pivot(8) trend lines 6 ATR wide, broken by a whole candle
static int IxChannelBreak(const IxB& b,double){ int n=(int)b.size(); if(n<80) return 0; auto a=IxAtrS(b,10); struct Ch{ bool on=false; int i0=0; double y0=0,s=0,off=0; } dc,uc; int h1=-1,l1=-1,sig=0;
    for(int i=16;i<n;i++){ sig=0; int p=i-8; if(IxPivH(b,p,8,8)){ if(h1>=0&&b[p].h<=b[h1].h&&!dc.on&&!uc.on){ dc.on=true; dc.i0=p; dc.y0=b[p].h; dc.s=(b[p].h-b[h1].h)/(p-h1); dc.off=a[i]*6; } h1=p; } if(IxPivL(b,p,8,8)){ if(l1>=0&&b[p].l>=b[l1].l&&!uc.on&&!dc.on){ uc.on=true; uc.i0=p; uc.y0=b[p].l; uc.s=(b[p].l-b[l1].l)/(p-l1); uc.off=a[i]*6; } l1=p; }
        if(dc.on){ double top=dc.y0+dc.s*(i-dc.i0); if(b[i].l>top){ sig=1; dc.on=false; } else if(b[i].h<top-dc.off){ sig=-1; dc.on=false; } } if(uc.on){ double bot=uc.y0+uc.s*(i-uc.i0); if(b[i].l>bot+uc.off){ sig=1; uc.on=false; } else if(b[i].h<bot){ sig=-1; uc.on=false; } } } return sig; }
// Liquidity sweep filter: in the filtered trend, price takes the resting peaks (sell) or valleys (buy)
static int IxSweepFilter(const IxB& b,double){ int n=(int)b.size(); if(n<80) return 0; auto c=IxClose(b); auto base=IxSmaS(IxEmaS(c,12),12); std::vector<double> d(n); for(int i=0;i<n;i++) d[i]=std::fabs(c[i]-base[i]); auto dv=IxEmaS(d,36); int tr=0,sig=0; std::vector<double> pk,vl;
    for(int i=2;i<n;i++){ double up=base[i]+2*dv[i],lo=base[i]-2*dv[i]; if(c[i]>up) tr=1; if(c[i]<lo) tr=-1; if(tr<0){ if(b[i-1].h>b[i].h&&b[i-2].h<b[i-1].h&&b[i-1].h<up) pk.push_back(b[i-1].h); } else if(tr>0&&b[i-1].l<b[i].l&&b[i-2].l>b[i-1].l&&b[i-1].l>lo) vl.push_back(b[i-1].l);
        bool se=false,bu=false; for(size_t k=pk.size();k-->0;) if(b[i].h>pk[k]||up<pk[k]){ if(b[i].h>pk[k]) se=true; pk.erase(pk.begin()+k); } for(size_t k=vl.size();k-->0;) if(b[i].l<vl[k]||lo>vl[k]){ if(b[i].l<vl[k]) bu=true; vl.erase(vl.begin()+k); } sig=(se&&!bu)?-1:((bu&&!se)?1:0); } return sig; }
static const double kNxW0[36]={-0.016437,-0.049519,-0.048021,0.090770,0.056462,0.055741,-0.014619,0.011218,0.009433,-0.005029,0.011325,-0.010975,-0.043614,-0.184092,-0.309350,0.464082,0.194277,0.223950,-0.004933,0.075567,-0.000487,0.070679,0.005761,-0.018558,-0.024455,-0.016671,-0.024296,0.063582,0.045213,0.032457,0.009682,0.058880,0.046494,-0.025372,-0.018548,-0.046886};
static const double kNxB0[6]={0.483945,0.019767,0.298471,-0.558298,-0.280925,-0.229825};
static const double kNxW1[36]={-0.006024,-0.038671,-0.000695,0.074737,-0.027921,0.003494,-0.148122,-0.161206,-0.049975,0.084334,0.041295,-0.004448,-0.167930,-0.200587,-0.057010,0.180196,0.002088,-0.006965,0.239595,0.311982,0.092811,-0.229649,-0.009308,0.005570,0.100114,0.134184,0.041749,-0.141555,0.002002,0.017568,0.139181,0.174077,0.044996,-0.101441,-0.020729,0.001627};
static const double kNxB1[6]={-0.275359,-0.225095,-0.313704,0.118809,-0.554719,0.686911};
static const double kNxW2[36]={0.153436,0.224378,0.048825,0.199323,-0.020802,-0.073807,0.190941,0.285684,0.082872,0.236279,-0.038708,-0.088554,0.056669,0.095064,0.017878,0.071278,-0.005834,-0.025291,-0.144312,-0.207242,-0.061443,-0.163340,0.005235,0.006768,-0.025966,0.016969,-0.031211,-0.022361,-0.000707,0.025661,0.041593,-0.031020,0.041194,0.008008,0.015720,-0.016676};
static const double kNxB2[6]={0.113540,0.108651,-0.730301,0.191984,0.629444,-0.904978};
static const double kNxW3[18]={0.121509,0.014769,0.099316,0.157540,0.021358,0.137839,0.057456,-0.037051,-0.011098,0.150178,0.019466,0.114424,-0.002781,0.047883,0.035443,-0.046171,-0.025780,-0.088955};
static const double kNxB3[3]={0.604565,0.433807,0.028369};
// ---- Added indicators, set 2
static std::vector<double> NxStd(const std::vector<double>& v,int n){ std::vector<double> o(v.size(),0.0); for(int i=0;i<(int)v.size();i++){ int a=std::max(0,i-n+1); double m=0,q=0; int k=i-a+1; for(int j=a;j<=i;j++) m+=v[j]; m/=k; for(int j=a;j<=i;j++) q+=(v[j]-m)*(v[j]-m); o[i]=std::sqrt(q/k); } return o; }
static std::vector<int> NxSuper(const IxB& b,int len,double mult){ int n=(int)b.size(); auto a=IxAtrS(b,len); std::vector<int> d(n,1); double up=0,lo=0; for(int i=0;i<n;i++){ double m=(b[i].h+b[i].l)/2,u=m+mult*a[i],l=m-mult*a[i]; if(i){ u=(u<up||b[i-1].c>up)?u:up; l=(l>lo||b[i-1].c<lo)?l:lo; d[i]=b[i].c>up?1:(b[i].c<lo?-1:d[i-1]); } up=u; lo=l; } return d; }   // +1 up trend, -1 down
static double NxSoft(double x){ return std::max(-1.0,std::min(1.0,x)); }
// Support/resistance re-test: a 20/20 pivot level that price left and came back to reject
static int IxRetest(const IxB& b,double){ int n=(int)b.size(); if(n<60) return 0; struct L{ double p; int i; bool left; }; std::vector<L> hi,lo; int sig=0;
    for(int i=40;i<n;i++){ int p=i-20; if(IxPivH(b,p,20,20)) hi.push_back({b[p].h,p,false}); if(IxPivL(b,p,20,20)) lo.push_back({b[p].l,p,false}); bool s=false,r=false;
        for(size_t k=hi.size();k-->0;){ L& x=hi[k]; if(!x.left){ if(b[i].l>x.p) x.left=true; continue; } if(b[i].l<=x.p&&b[i].c>x.p&&b[i].c>b[i].o){ s=true; hi.erase(hi.begin()+k); } else if(i-x.i>1000||b[i].c<x.p) hi.erase(hi.begin()+k); }
        for(size_t k=lo.size();k-->0;){ L& x=lo[k]; if(!x.left){ if(b[i].h<x.p) x.left=true; continue; } if(b[i].h>=x.p&&b[i].c<x.p&&b[i].c<b[i].o){ r=true; lo.erase(lo.begin()+k); } else if(i-x.i>1000||b[i].c>x.p) lo.erase(lo.begin()+k); }
        sig=(s&&!r)?1:((r&&!s)?-1:0); } return sig; }
// Target liquidity (ICT): the last 5 pivot(10) levels; reclaim and wick sweep trade back, a second close through trades with the break
static int IxIctSweep(const IxB& b,double){ int n=(int)b.size(); if(n<40) return 0; std::vector<double> lo,hi; int sig=0;
    for(int i=20;i<n;i++){ int p=i-10; if(IxPivL(b,p,10,10)){ lo.push_back(b[p].l); if(lo.size()>5) lo.erase(lo.begin()); } if(IxPivH(b,p,10,10)){ hi.push_back(b[p].h); if(hi.size()>5) hi.erase(hi.begin()); } int v=0; double c=b[i].c,c1=b[i-1].c;
        for(size_t k=lo.size();k-->0;){ double l=lo[k]; if(c>l&&c1<l){ v++; } else if(c<l&&c1<l&&c<c1){ v--; } else if(b[i].l<=l&&c>l){ v++; } else continue; lo.erase(lo.begin()+k); }
        for(size_t k=hi.size();k-->0;){ double h=hi[k]; if(c<h&&c1>h){ v--; } else if(c>h&&c1>h&&c>c1){ v++; } else if(b[i].h>=h&&c<h){ v--; } else continue; hi.erase(hi.begin()+k); }
        sig=v>0?1:(v<0?-1:0); } return sig; }
// Golden pocket zones: rejection from the 0.559 level of earlier wide days (needs at least 2 finished days of candles)
static int IxGoldenPocket(const IxB& b,double){ int n=(int)b.size(); if(n<30) return 0; struct D{ double h,l; }; std::vector<D> d; long long day=-1; for(int i=0;i<n;i++){ long long k=b[i].t/86400; if(k!=day){ d.push_back({b[i].h,b[i].l}); day=k; } else { d.back().h=std::max(d.back().h,b[i].h); d.back().l=std::min(d.back().l,b[i].l); } }
    if(d.size()<3) return 0; d.pop_back(); d.erase(d.begin()); if(d.empty()) return 0; double adr=0; int m=std::min<int>(10,(int)d.size()); for(int i=(int)d.size()-m;i<(int)d.size();i++) adr+=d[i].h-d[i].l; adr/=m; auto& x=b[n-1];
    for(int i=(int)d.size()-1;i>=0&&i>=(int)d.size()-20;i--){ if(d[i].h-d[i].l<0.6*adr) continue; double mid=d[i].l+(d[i].h-d[i].l)*0.559,z=adr*0.015; if(b[n-2].c>mid+z&&x.l<=mid+z&&x.c>mid+z&&x.c>x.o) return 1; if(b[n-2].c<mid-z&&x.h>=mid-z&&x.c<mid-z&&x.c<x.o) return -1; } return 0; }
// AI SuperTrend: nearest past SuperTrend flips (RSI, average distance, choppiness) must agree with 90% weight
static int IxAiSuper(const IxB& b,double){ int n=(int)b.size(); if(n<150) return 0; auto d=NxSuper(b,10,2.0); auto r=IxRsiS(b,20); auto c=IxClose(b); auto ma=IxSmaS(c,20); auto sg=IxSmaS(r,10); std::vector<double> f1(n),f2(n),f3(n); for(int i=0;i<n;i++){ f1[i]=(r[i]-50)/15.0; f2[i]=b[i].c>0&&i?(c[i]-ma[i-1])/ma[i-1]*400:0; double tr=0,hh=b[i].h,ll=b[i].l; for(int j=std::max(1,i-13);j<=i;j++){ tr+=std::max({b[j].h-b[j].l,std::fabs(b[j].h-b[j-1].c),std::fabs(b[j].l-b[j-1].c)}); hh=std::max(hh,b[j].h); ll=std::min(ll,b[j].l); } f3[i]=(hh>ll&&tr>0)?(100*std::log10(tr/(hh-ll))/std::log10(14.0)-50)/15.0:0; }
    auto prob=[&](int at,double& up,double& dn){ up=dn=0; std::vector<std::pair<double,int>> v; for(int i=10;i<=1010&&at-i>=30;i+=10){ int k=at-i; int t=d[k]; for(int j=1;j<=5;j++) if(d[k-j]!=d[k]) t=0; if(t==0) continue; double a=f1[at]-f1[k],e=f2[at]-f2[k],g=f3[at]-f3[k]; v.push_back({std::sqrt(a*a+e*e+g*g),t}); } if((int)v.size()<10) return; std::sort(v.begin(),v.end()); double s=std::max(v[5].first,1e-4),wu=0,wd=0,w=0; for(int j=0;j<10;j++){ double q=std::exp(-v[j].first*v[j].first/(2*s*s)); (v[j].second>0?wu:wd)+=q; w+=q; } if(w>0){ up=wu/w; dn=wd/w; } };
    double u0,d0,u1,d1; prob(n-1,u0,d0); prob(n-2,u1,d1); if(u1<=0.9&&u0>0.9&&d[n-1]>0) return 1; if(d1<=0.9&&d0>0.9&&d[n-1]<0) return -1; return 0; }
// Gold breakout: every 2 hours (UTC+1) a $10 box around price; the trade is the cross of the stop lines 2 beyond it (gold only)
static int IxGoldBox(const IxB& b,double){ int n=(int)b.size(); if(n<10||b[n-1].c<1000||b[n-1].c>10000) return 0; for(int i=n-1;i>0;i--){ long long t=b[i].t+3600; if(t/7200!=(b[i-1].t+3600)/7200){ double r=b[i].c; if(i>=n-1) return 0; if(NxUp(b[n-2].c,b[n-1].c,r+7,r+7)) return 1; if(NxDn(b[n-2].c,b[n-1].c,r-7,r-7)) return -1; return 0; } } return 0; }
// Liquidity grab zones: the wick that grabs a pivot(25) level forms a zone; trade the retest of its middle
static int IxGrabZone(const IxB& b,double){ int n=(int)b.size(); if(n<60) return 0; auto a=IxAtrS(b,5); std::vector<double> bs,ss; struct Z{ double lo,hi; int i,dir; }; std::vector<Z> z; int sig=0,lastR=-10;
    for(int i=50;i<n;i++){ sig=0; int p=i-25; if(IxPivH(b,p,25,25)){ bool ok=true; for(double v:bs) if(std::fabs(v-b[p].h)<a[i]) ok=false; if(ok) bs.push_back(b[p].h); } if(IxPivL(b,p,25,25)){ bool ok=true; for(double v:ss) if(std::fabs(v-b[p].l)<a[i]) ok=false; if(ok) ss.push_back(b[p].l); }
        for(size_t k=z.size();k-->0;){ if(z[k].dir<0?b[i].c>z[k].hi:b[i].c<z[k].lo) z.erase(z.begin()+k); } double body=std::fabs(b[i].c-b[i].o),top=std::max(b[i].c,b[i].o),bot=std::min(b[i].c,b[i].o);
        for(size_t k=bs.size();k-->0;) if(b[i].h>=bs[k]){ if(body>0&&(b[i].h-top)/body>=0.5) z.push_back({top,b[i].h,i,-1}); bs.erase(bs.begin()+k); }
        for(size_t k=ss.size();k-->0;) if(b[i].l<=ss[k]){ if(body>0&&(bot-b[i].l)/body>=0.5) z.push_back({b[i].l,bot,i,1}); ss.erase(ss.begin()+k); }
        if(i-lastR>5) for(size_t k=z.size();k-->0;){ if(i-z[k].i<3) continue; double m=(z[k].lo+z[k].hi)/2; if(z[k].dir<0?b[i].h>m:b[i].l<m){ sig=z[k].dir; lastR=i; break; } } } return sig; }
// Opening range + EMA 21: EMA crossing the first 15 minutes' high, middle or low (range opens at 09:15 broker time)
static int IxOrbEma(const IxB& b,double){ int n=(int)b.size(); if(n<30) return 0; long long day=b[n-1].t/86400; double hi=-1e300,lo=1e300; for(int i=0;i<n;i++){ if(b[i].t/86400!=day) continue; long long s=b[i].t%86400; if(s>=33300&&s<34200){ hi=std::max(hi,b[i].h); lo=std::min(lo,b[i].l); } }
    long long now=b[n-1].t%86400; if(hi<lo||now<34200||now>=54000) return 0; auto e=IxEmaS(IxClose(b),21); double mid=(hi+lo)/2; for(double lv:{hi,mid,lo}){ if(NxUp(e[n-2],e[n-1],lv,lv)) return 1; if(NxDn(e[n-2],e[n-1],lv,lv)) return -1; } return 0; }
// Scalping screener (15 min): momentum bars above a rising session VWAP
static int IxScreener(const IxB& b,double){ int n=(int)b.size(); if(n<60) return 0; std::vector<double> vw(n,0); double pv=0,v=0,prev=0; long long day=-1; bool hadPrev=false; for(int i=0;i<n;i++){ long long k=b[i].t/86400; if(k!=day){ if(day>=0&&i){ prev=vw[i-1]; hadPrev=true; } day=k; pv=v=0; } pv+=(b[i].h+b[i].l+b[i].c)/3*b[i].v; v+=b[i].v; vw[i]=v>0?pv/v:b[i].c; } if(!hadPrev) return 0;
    auto& x=b[n-1]; auto& y=b[n-2]; auto& z=b[n-3]; double h5=NxHi(b,n-3,5),l5=NxLo(b,n-3,5); if(x.h>y.h&&y.o<y.c&&z.o<z.c&&y.h>z.h&&y.c>vw[n-2]&&vw[n-2]>prev&&y.h>h5&&x.c>b[n-14].c&&x.c>b[n-51].c) return 1; if(x.l<y.l&&y.o>y.c&&z.o>z.c&&y.l<z.l&&y.c<vw[n-2]&&vw[n-2]<prev&&y.l<l5&&x.c<b[n-14].c&&x.c<b[n-51].c) return -1; return 0; }
// Liquidity entry signals: sweep of the 10-bar extreme with the SMA50 trend (checked against 4h when there is history)
static int IxLiqEntry(const IxB& b,double){ int n=(int)b.size(); if(n<60) return 0; auto ma=IxSmaS(IxClose(b),50); double sv=0; for(int i=n-20;i<n;i++) sv+=b[i].v; if(b[n-1].v<sv/20) return 0; auto& x=b[n-1]; double rh=NxHi(b,n-2,10),rl=NxLo(b,n-2,10); if(x.l<rl&&x.c>rl&&x.c>x.o&&b[n-2].c>ma[n-2]) return 1; if(x.h>rh&&x.c<rh&&x.c<x.o&&b[n-2].c<ma[n-2]) return -1; return 0; }
// H4 pressure zones: retest of the long wick of the previous 4 hour block, or of its 3-block gap
static int IxH4Press(const IxB& b,double){ int n=(int)b.size(); if(n<30) return 0; struct S{ double o,h,l,c; long long k; }; std::vector<S> s; for(int i=0;i<n;i++){ long long k=b[i].t/14400; if(s.empty()||s.back().k!=k) s.push_back({b[i].o,b[i].h,b[i].l,b[i].c,k}); else { s.back().h=std::max(s.back().h,b[i].h); s.back().l=std::min(s.back().l,b[i].l); s.back().c=b[i].c; } }
    if(s.size()<3) return 0; const S& p=s[s.size()-2]; double r=p.h-p.l; if(r<=0) return 0; double top=std::max(p.o,p.c),bot=std::min(p.o,p.c); auto& x=b[n-1];
    if((bot-p.l)/r>=0.15&&x.l<=bot&&x.c>bot&&b[n-2].c>bot) return 1; if((p.h-top)/r>=0.15&&x.h>=top&&x.c<top&&b[n-2].c<top) return -1; return 0; }
// Strong Gold NN forecast: the script's own trained weights predict this candle's close
static int IxNnGold(const IxB& b,double){ int n=(int)b.size(); if(n<80) return 0; auto r=IxRsiS(b,14); auto feat=[&](int i,double* f){ double ret[5],rng=0,bod=0; for(int k=0;k<5;k++){ ret[k]=b[i-1-k].c/b[i-2-k].c-1; rng+=(b[i-1-k].h-b[i-1-k].l)/b[i-1-k].c; bod+=(b[i-1-k].c-b[i-1-k].o)/b[i-1-k].o; } double hh=NxHi(b,i-1,5),ll=NxLo(b,i-1,5); double st=hh>ll?(b[i-1].c-ll)/(hh-ll):0.5; f[0]=(ret[0]+ret[1]+ret[2]+ret[3]+ret[4])/5; f[1]=2*st-1; f[2]=(r[i-1]-50)/50; f[3]=rng/5; f[4]=bod/5; f[5]=(ret[0]+ret[1])/2-f[0]; };
    double h[60][6]; for(int k=0;k<60;k++) feat(n-59+k,h[k]); double a[6]; for(int j=0;j<6;j++){ double m=0,q=0; for(int k=0;k<60;k++) m+=h[k][j]; m/=60; for(int k=0;k<60;k++) q+=(h[k][j]-m)*(h[k][j]-m); q=std::sqrt(q/60); a[j]=q>0?(h[59][j]-m)/q:0; }
    auto layer=[&](const double* W,const double* B,int nout,bool act){ double o[6]; for(int j=0;j<nout;j++){ double z=B[j]; for(int i=0;i<6;i++) z+=a[i]*W[i*nout+j]; o[j]=act?std::tanh(z):z; } for(int j=0;j<6;j++) a[j]=j<nout?o[j]:0; };
    layer(kNxW0,kNxB0,6,true); layer(kNxW1,kNxB1,6,true); layer(kNxW2,kNxB2,6,true); layer(kNxW3,kNxB3,3,false);
    double pred=b[n-1].c*(1+a[2]*h[59][3]), room=0.1*h[59][3]*b[n-1].c; return pred>b[n-1].c+room?1:(pred<b[n-1].c-room?-1:0); }
// AI Trend Detector stand-in: the original trains a neural net through an external library; here nearest neighbours estimate the 8-bar outcome
static int IxTrendGauge(const IxB& b,double){ int n=(int)b.size(); if(n<150) return 0; auto c=IxClose(b); auto m=IxEmaS(c,34),f=IxEmaS(c,4),s=IxEmaS(c,60); auto a=IxAtrS(b,14); std::vector<double> x(n),y(n),z(n); for(int i=0;i<n;i++){ double q=a[i]>0?a[i]:1e-9; x[i]=(c[i]-m[i])/q; y[i]=(f[i]-s[i])/q; z[i]=i>=4?(c[i]-c[i-4])/q:0; }
    auto gauge=[&](int at){ std::vector<std::pair<double,int>> d; for(int k=std::max(60,at-600);k+8<=at;k+=2){ double mv=(c[k+8]-c[k])/(a[k]>0?a[k]:1e-9); d.push_back({std::fabs(x[at]-x[k])+std::fabs(y[at]-y[k])+std::fabs(z[at]-z[k]),mv>0.6?1:(mv<-0.6?-1:0)}); } if(d.size()<15) return 50.0; std::partial_sort(d.begin(),d.begin()+15,d.end()); int up=0,dn=0; for(int j=0;j<15;j++){ if(d[j].second>0) up++; else if(d[j].second<0) dn++; } return 50.0+50.0*(dn-up)/15.0; };
    double g[12]; for(int k=0;k<12;k++) g[k]=gauge(n-12+k); std::vector<double> gv(g,g+12); auto e1=IxEmaS(gv,6),e2=IxEmaS(e1,6); double z0=2*e1[11]-e2[11],z1=2*e1[10]-e2[10]; if(NxUp(z1,z0,18.2,18.2)) return 1; if(NxDn(z1,z0,65,65)) return -1; return 0; }
// Strong Gold signals: RSI crossing 50 with the EMA 50/200 trend
static int IxGoldRsi(const IxB& b,double){ int n=(int)b.size(); if(n<200) return 0; auto c=IxClose(b); auto f=IxEmaS(c,50),s=IxEmaS(c,200); auto r=IxRsiS(b,14); if(f[n-1]>s[n-1]&&NxUp(r[n-2],r[n-1],50,50)) return 1; if(f[n-1]<s[n-1]&&NxDn(r[n-2],r[n-1],50,50)) return -1; return 0; }
// Strong Gold zones: reaction at the $50 grid zones (+/- 4), rejection or breakout (gold only)
static int IxGoldGrid(const IxB& b,double){ int n=(int)b.size(); if(n<30) return 0; auto& x=b[n-1]; double pc=b[n-2].c; if(x.c<1000||x.c>10000) return 0; double buf=IxAtrS(b,14)[n-1]*0.1; double L=std::floor(pc/50.0+0.5)*50.0, T=L+4, B=L-4;
    if(pc>T&&x.l<=T&&x.c>T) return 1; if(pc<B&&x.h>=B&&x.c<B) return -1; if(pc<=T&&x.c>T+buf) return 1; if(pc>=B&&x.c<B-buf) return -1; return 0; }
// Ultra Scalper: ZLSMA cross or Chandelier flip confirmed by EMA, RSI, volume, SuperTrend, MACD and stochastic
static int IxUltra(const IxB& b,double){ int n=(int)b.size(); if(n<120) return 0; auto c=IxClose(b);
    auto lin=[&](const std::vector<double>& v,int i,int len){ double sx=0,sy=0,sxy=0,sxx=0; for(int k=0;k<len;k++){ double y=v[i-len+1+k]; sx+=k; sy+=y; sxy+=k*y; sxx+=(double)k*k; } double sl=(len*sxy-sx*sy)/(len*sxx-sx*sx); return (sy-sl*sx)/len+sl*(len-1); };
    std::vector<double> ls(n),z(n); for(int i=0;i<n;i++) ls[i]=i>=31?lin(c,i,32):c[i]; for(int i=0;i<n;i++){ double l2=i>=31?lin(ls,i,32):ls[i]; z[i]=ls[i]+(ls[i]-l2); }
    auto at=IxAtrS(b,22); std::vector<int> ce(n,1); double ls0=0,ss0=0; for(int i=1;i<n;i++){ double lsn=NxHi(b,i,22)-3*at[i],ssn=NxLo(b,i,22)+3*at[i]; if(i>1&&b[i-1].c>ls0) lsn=std::max(lsn,ls0); if(i>1&&b[i-1].c<ss0) ssn=std::min(ssn,ss0); ce[i]=b[i].c>(i>1?ss0:ssn)?1:(b[i].c<(i>1?ls0:lsn)?-1:ce[i-1]); ls0=lsn; ss0=ssn; }
    auto e9=IxEmaS(c,9),e21=IxEmaS(c,21),r=IxRsiS(b,14),f=IxEmaS(c,12),s=IxEmaS(c,26); std::vector<double> mac(n),k(n,50); for(int i=0;i<n;i++){ mac[i]=f[i]-s[i]; double h=NxHi(b,i,14),l=NxLo(b,i,14); if(h>l) k[i]=100*(c[i]-l)/(h-l); } auto msig=IxEmaS(mac,9),sk=IxSmaS(k,3),sd=IxSmaS(sk,3); auto st=NxSuper(b,10,2.0); auto vm=IxSmaS(NxVol(b),20);
    int lastL=-100,lastS=-100,sig=0; for(int i=60;i<n;i++){ sig=0; bool zu=c[i]>z[i]&&c[i-1]<=z[i-1], zd=c[i]<z[i]&&c[i-1]>=z[i-1], cb=ce[i]==1&&ce[i-1]==-1, cs=ce[i]==-1&&ce[i-1]==1, vol=b[i].v>vm[i];
        bool lg=(zu||c[i]>z[i])&&ce[i]==1&&e9[i]>e21[i]&&r[i]>50&&r[i]<70&&vol&&st[i]>0&&mac[i]>msig[i]&&sk[i]>sd[i]&&sk[i]<80&&(zu||cb); bool sh=(zd||c[i]<z[i])&&ce[i]==-1&&e9[i]<e21[i]&&r[i]<50&&r[i]>30&&vol&&st[i]<0&&mac[i]<msig[i]&&sk[i]<sd[i]&&sk[i]>20&&(zd||cs);
        if(lg&&i-lastL>5){ sig=1; lastL=i; } if(sh&&i-lastS>5){ sig=-1; lastS=i; } } return sig; }
// Ultimate Scalping 2.0: first bar of a trending regime (efficiency ratio, adaptive momentum, volatility, order flow)
static int IxRegimeScalp(const IxB& b,double){ int n=(int)b.size(); if(n<120) return 0; auto c=IxClose(b); auto r8=IxRsiS(b,8),r14=IxRsiS(b,14),r21=IxRsiS(b,21); auto a14=IxAtrS(b,14),a5=IxAtrS(b,5),a20=IxAtrS(b,20),base=IxSmaS(a14,50); auto dev=NxStd(c,20),bm=IxSmaS(c,20);
    std::vector<double> der(n,0),ar(n,0),bw(n,0); for(int i=0;i<n;i++){ if(i>=14){ double path=0; for(int k=i-13;k<=i;k++) path+=std::fabs(c[k]-c[k-1]); double net=c[i]-c[i-14]; der[i]=(net>=0?1:-1)*std::fabs(net)/std::max(path,1e-4); } ar[i]=a14[i]/c[i]; bw[i]=bm[i]>0?4*dev[i]/bm[i]:0; } auto de=IxEmaS(der,3);
    auto regime=[&](int i){ double vr=base[i]>0?a14[i]/base[i]:1; double rs=vr>1.5?r8[i]:(vr>1.0?r14[i]:r21[i]); double amvs=NxSoft((rs-50)/50/std::max(0.5,std::min(2.5,vr))*1.5); double al=ar[i],ah=ar[i],bl=bw[i],bh=bw[i]; for(int k=std::max(0,i-49);k<=i;k++){ al=std::min(al,ar[k]); ah=std::max(ah,ar[k]); bl=std::min(bl,bw[k]); bh=std::max(bh,bw[k]); }
        double va=(ar[i]-al)/std::max(ah-al,1e-4)*2-1, vb=NxSoft((a5[i]-a20[i])/std::max(a20[i],1e-4)*3), vc=(bw[i]-bl)/std::max(bh-bl,1e-4)*2-1, vri=NxSoft((va*0.4+vb*0.35+vc*0.25)*1.2); if(de[i]>0.30&&amvs>0&&vri>-0.1) return 1; if(de[i]<-0.30&&amvs<0&&vri>-0.1) return -1; return 0; };
    int v=regime(n-1); return (v!=0&&v!=regime(n-2))?v:0; }
// Liquidity sweep hunter: a wick through resting swing liquidity, confirmed by a close back inside within 2 bars
static int IxSweepHunter(const IxB& b,double){ int n=(int)b.size(); if(n<130) return 0; struct P{ double lvl,rec; int i; }; std::vector<double> up,dn; std::vector<P> pu,pd; int sig=0;
    for(int i=30;i<n;i++){ int p=i-7; if(IxPivH(b,p,14,7)) up.push_back(b[p].h); if(IxPivL(b,p,14,7)) dn.push_back(b[p].l); int nu=0,nd=0; double ru=0,rd=0;
        for(size_t k=up.size();k-->0;) if(b[i].h>up[k]){ ru=nu?std::min(ru,up[k]):up[k]; nu++; up.erase(up.begin()+k); } for(size_t k=dn.size();k-->0;) if(b[i].l<dn[k]){ rd=nd?std::max(rd,dn[k]):dn[k]; nd++; dn.erase(dn.begin()+k); }
        if(nu) pu.push_back({0,ru,i}); if(nd) pd.push_back({0,rd,i}); bool se=false,bu=false; for(size_t k=pu.size();k-->0;){ if(i-pu[k].i>2) pu.erase(pu.begin()+k); else if(b[i].c<pu[k].rec){ se=true; pu.erase(pu.begin()+k); } } for(size_t k=pd.size();k-->0;){ if(i-pd[k].i>2) pd.erase(pd.begin()+k); else if(b[i].c>pd[k].rec){ bu=true; pd.erase(pd.begin()+k); } } sig=(se&&!bu)?-1:((bu&&!se)?1:0); } return sig; }
// Pro Scalper AI: weighted trend/momentum/volume oscillator beyond its dynamic threshold, first bar
static int IxProScalp(const IxB& b,double){ int n=(int)b.size(); if(n<130) return 0; auto c=IxClose(b); auto adx=NxAdx(b,14,14); auto a=IxAtrS(b,14); auto r=IxRsiS(b,12); std::vector<double> k(n,0),obv(n,0),os(n,0);
    for(int i=1;i<n;i++){ double lo=r[i],hi=r[i]; for(int j=std::max(0,i-11);j<=i;j++){ lo=std::min(lo,r[j]); hi=std::max(hi,r[j]); } k[i]=hi>lo?100*(r[i]-lo)/(hi-lo):50; obv[i]=obv[i-1]+(c[i]>c[i-1]?b[i].v:(c[i]<c[i-1]?-b[i].v:0)); } auto sk=IxSmaS(k,3);
    auto w1=NxWma(c,21),w2=NxWma(c,11); std::vector<double> q(n); for(int i=0;i<n;i++) q[i]=2*w2[i]-w1[i]; auto hm=NxWma(q,5);
    for(int i=60;i<n;i++){ double dir=c[i]>hm[i]?1:(c[i]<hm[i]?-1:0); double tr=dir*std::max(0.0,std::min(1.0,(adx[i]-20)/20)); double mom=(sk[i]-50)/50; double lo=obv[i],hi=obv[i]; for(int j=i-49;j<=i;j++){ lo=std::min(lo,obv[j]); hi=std::max(hi,obv[j]); } double vn=hi>lo?(obv[i]-lo)/(hi-lo)*2-1:0;
        double wt=0.3*std::max(0.0,std::min(1.5,adx[i]/25)),wv=0.2*std::max(0.0,std::min(1.5,a[i]/c[i]/0.005)); double w=wt+0.3+wv+0.2; os[i]=(wt*tr+0.3*mom+0.2*vn)/w*100; }
    auto sd=NxStd(os,50); auto state=[&](int i){ double th=25+0.5*sd[i]; double dir=c[i]>hm[i]?1:-1; if(os[i]>th&&dir>0&&adx[i]>20) return 1; if(os[i]<-th&&dir<0&&adx[i]>20) return -1; return 0; };
    int v=state(n-1); return (v!=0&&v!=state(n-2))?v:0; }
struct TrIndDef{ const char* name; const char* shortName; int (*fn)(const IxB&,double); };
static int IxIchi(const IxB& b,double){ return TrIchi(b); }
static int IxOb(const IxB& b,double a){ return TrOb(b,a); }
static int IxFvg(const IxB& b,double a){ return TrFvg(b,a); }
static int IxSweep(const IxB& b,double){ return TrSweep(b); }
static const TrIndDef kTrInd[]={
    {"Ichimoku","Ichimoku",IxIchi},{"Order block","Order block",IxOb},{"Fair value gap","Fair value gap",IxFvg},{"Liquidity sweep","Liquidity sweep",IxSweep},
    {"FVG Positioning Average","FVG average",IxFvgAvg},{"FVG + Liquidity Sweep + CISD","FVG sweep CISD",IxFvgSweepCisd},{"FVG Trailing Stop","FVG trail",IxFvgTrail},{"FVG Sessions","FVG session",IxFvgSession},{"FVG Channel","FVG channel",IxFvgChannel},
    {"Hidden Divergence","Hidden divergence",IxHiddenDiv},{"RSI Divergence","RSI divergence",IxRsiDiv},{"Rubber Band Liquidity Signals","Rubber band",IxRubber},{"HTF Swing Structure Signals","Swing structure",IxHtfSwing},{"Lower TF Momentum Projection","Momentum",IxMomentum},
    {"MSS Sweeps","MSS sweeps",IxMssSweep},{"CHoCH Sweep","CHoCH sweep",IxChochSweep},{"KNN Supertrend Horizon","KNN supertrend",IxKnnSuper},{"Structure & Trend Dashboard","Trend flip",IxTrendFlip},{"Short-Term Order Block Rejections","OB rejection",IxObReject},
    {"Valid BOS Pullback","BOS pullback",IxBosPull},{"HTF CISD Projections","CISD",IxCisd},{"AMD POC Trade Setup","AMD POC",IxAmd},{"Higher Timeframe Stochastic Buckets","Stochastic buckets",IxStochBucket},{"MS Fib Quarters","MS fib",IxMsFib},
    {"Volumetric Regression Heatmap","Regression",IxRegression},{"Price Pattern Match","Pattern match",IxPatternMatch},{"Matrix Profile","Matrix profile",IxMatrixProfile},{"NQES Week Day Probability","Session break",IxSessionBreak},{"Smart Money Concepts","SMC break",IxSmc},{"Sweeps & IFVGs","Sweeps IFVG",IxSweepIfvg},
    {"MA cross SR","MA cross",IxMaCross},{"AI Volume Breakout","Volume breakout",IxVolBreakout},{"Support Resistance Stop","SR stop",IxIronSR},{"Scalper Pro Gold","Gold breakout",IxScalperProGold},{"Smart Grid Pullback","Smart grid",IxSmartGrid},{"Scalping Ichimoku","Ichimoku scalp",IxIchiScalp},{"Bollinger RSI ADX","BB RSI ADX",IxBbRsiAdx},{"Scalping RSI Cross","RSI cross",IxRsiCross},{"Gold KNN Scalper","Gold KNN",IxGoldKnn},{"Liquidity Sniper Pro","Liq sniper",IxLiqSniper},{"ITG Scalper","ITG scalper",IxItg},{"EMA ADX RSI Scalper","EMA ADX RSI",IxEmaAdxRsi},{"Liquidity Zones","Liq zones",IxLiqZones},{"Adaptive Breakout","Adaptive break",IxAdaptBreak},{"Scalping PullBack Tool","PAC pullback",IxPacPull},{"AI Trend Navigator","Trend navigator",IxKnnTurn},{"Scalping Swing Tool","PAC swing",IxPacSwing},{"Trend Channel Breaks","Channel break",IxChannelBreak},{"Liquidity Sweep Filter","Sweep filter",IxSweepFilter},{"SR Retest Signals","SR retest",IxRetest},{"ICT Target Liquidity","ICT sweep",IxIctSweep},{"Golden Pocket Zones","Golden pocket",IxGoldenPocket},{"AI SuperTrend KNN","AI SuperTrend",IxAiSuper},{"Gold Breakout Trader","Gold box",IxGoldBox},{"Liquidity Grab Zones","Grab zones",IxGrabZone},{"ORB EMA Intraday","ORB EMA",IxOrbEma},{"Scalping Screener","Screener",IxScreener},{"Liquidity Entry Signals","Liq entry",IxLiqEntry},{"H4 Pressure Zones","H4 pressure",IxH4Press},{"Gold NN Forecast","Gold NN",IxNnGold},{"AI Trend Detector","AI gauge",IxTrendGauge},{"Strong Gold Signals","Gold RSI",IxGoldRsi},{"Strong Gold Zones","Gold zones",IxGoldGrid},{"Ultra Scalper Pro","Ultra scalper",IxUltra},{"Ultimate Scalping 2","Regime scalp",IxRegimeScalp},{"Liquidity Sweep Hunter","Sweep hunter",IxSweepHunter},{"Pro Scalper AI","Pro scalper",IxProScalp}
};
static const int kTrIndN=(int)(sizeof(kTrInd)/sizeof(kTrInd[0]));
// Code letters for the journal. I, O, F and S are left out: very old journals used them as legacy codes.
static const char kTrIndCodes[]="0123456789abcdefghijklmnopqrstuvwxyzABCDEGHJKLMNPQRTUVWXYZ!#$%&*+@^_~";
static_assert(sizeof(kTrInd)/sizeof(kTrInd[0])<sizeof(kTrIndCodes)&&sizeof(kTrInd)/sizeof(kTrInd[0])<=128,"too many indicators");
static char TrIndChar(int i){ return kTrIndCodes[(i<0||i>=(int)sizeof(kTrIndCodes)-1)?0:i]; }

// The decision. Every switched-on indicator votes buy (+1), sell (-1) or abstains (0) on the newest closed candle. A trade needs at least 'minScore' votes for one side
// and more votes for that side than for the other. 'code' is a short tag kept in the MT5 trade comment, so every closed trade can be traced back to its reasons.
static double TrAdx(const std::vector<TrBar>& b);
// ---- Market regime: 0 mixed, 1 trending, 2 ranging, 3 volatile.
// Volatile = ATR(14) is more than 1.6 x ATR(100). Trending / ranging use ADX and the efficiency ratio (net move / total move over 30 candles).
static int TrRegime(const std::vector<TrBar>& b){
    const size_t n=b.size(); if(n<80) return 0; double a14=TrAtr(b,14), aL=TrAtr(b,(int)std::min<size_t>(100,n-1)); if(aL>1e-12&&a14>1.6*aL) return 3;
    double path=0; for(size_t i=n-30;i<n;i++) path+=std::fabs(b[i].c-b[i-1].c); double er=path>1e-12?std::fabs(b[n-1].c-b[n-31].c)/path:0.0; double adx=TrAdx(b);
    if(adx>=23&&er>=0.30) return 1; if(adx>=0&&adx<20&&er<0.30) return 2; return 0; }
static const char* TrRegimeName(int r){ return r==1?"trending":r==2?"ranging":r==3?"volatile":"mixed"; }
static const char* const kTrTrendInd[]={"Ichimoku","FVG Trailing Stop","Hidden Divergence","HTF Swing Structure Signals","Lower TF Momentum Projection","KNN Supertrend Horizon","Structure & Trend Dashboard","Valid BOS Pullback","MA cross SR","AI Volume Breakout","Scalper Pro Gold","Scalping Ichimoku","Scalping RSI Cross","Liquidity Sniper Pro","ITG Scalper","EMA ADX RSI Scalper","Adaptive Breakout","Scalping PullBack Tool","AI Trend Navigator","Scalping Swing Tool","Trend Channel Breaks","AI SuperTrend KNN","Gold Breakout Trader","ORB EMA Intraday","Scalping Screener","Strong Gold Signals","Ultra Scalper Pro","Ultimate Scalping 2","Pro Scalper AI"};
static const char* const kTrRevInd[]={"Liquidity sweep","RSI Divergence","Rubber Band Liquidity Signals","MSS Sweeps","CHoCH Sweep","Volumetric Regression Heatmap","Sweeps & IFVGs","Smart Grid Pullback","Bollinger RSI ADX","Liquidity Zones","SR Retest Signals","ICT Target Liquidity","Golden Pocket Zones","Liquidity Grab Zones","H4 Pressure Zones","Liquidity Sweep Hunter"};
static int TrIndKind(const char* name){ for(auto* q:kTrTrendInd) if(std::strcmp(q,name)==0) return 1; for(auto* q:kTrRevInd) if(std::strcmp(q,name)==0) return -1; return 0; }
// Vote weight: 10 (primary indicator 20). In a trend, trend-followers count 1.5x and reversal tools 0.7x; in a range it is the other way round.
static int TrVoteWeight(int i,bool prim,int regime){ int w=prim?20:10; int k=TrIndKind(kTrInd[i].name); if(k==0||(regime!=1&&regime!=2)) return w; bool fits=(regime==1)?(k==1):(k==-1); return fits?w*15/10:w*7/10; }
// Indicators that read the same thing belong to one family, so five variants of one idea are not five opinions. 0 = stands alone.
static int TrFamily(const char* name){
    static const char* const f[][6]={{"Fair value gap","FVG Positioning Average","FVG + Liquidity Sweep + CISD","FVG Trailing Stop","FVG Sessions","FVG Channel"},{"Liquidity sweep","MSS Sweeps","CHoCH Sweep","Sweeps & IFVGs","Rubber Band Liquidity Signals",nullptr},
        {"Order block","Short-Term Order Block Rejections",nullptr,nullptr,nullptr,nullptr},{"HTF Swing Structure Signals","Valid BOS Pullback","Smart Money Concepts","Structure & Trend Dashboard",nullptr,nullptr},{"Hidden Divergence","RSI Divergence",nullptr,nullptr,nullptr,nullptr}};
    for(int g=0;g<5;g++) for(int k=0;k<6;k++) if(f[g][k]&&std::strcmp(f[g][k],name)==0) return g+1; return 0; }
static TrSignal TrDecide(const std::vector<TrBar>& b,const TrCfg& c){
    TrSignal s; double atr=TrAtr(b); if(atr<=0||b.size()<80){ s.why="waiting for enough price history"; return s; } s.atr=atr;
    int up=0,dn=0,wu=0,wd=0; std::string nu,nd,cu,cd; const int reg=c.math?TrRegime(b):0; int famUp[6]={0},famDn[6]={0},kindUp=0,kindDn=0;
    auto weigh=[&](int i,int* fam,int& kinds){ int w=TrVoteWeight(i,c.primMask[i],reg); if(!c.math) return w; int f=TrFamily(kTrInd[i].name); if(f==0){ kinds++; return w; } int seen=fam[f]++; if(seen==0){ kinds++; return w; } return seen==1?w/2:w/4; };
    for(int i=0;i<kTrIndN;i++){ if(!(c.indMask[i])) continue; int v=kTrInd[i].fn(b,atr);
        if(v>0){ up++; wu+=weigh(i,famUp,kindUp); if(up<=4) nu+=(nu.empty()?"":" + ")+std::string(kTrInd[i].shortName); if(cu.size()<10) cu+=TrIndChar(i); }
        else if(v<0){ dn++; wd+=weigh(i,famDn,kindDn); if(dn<=4) nd+=(nd.empty()?"":" + ")+std::string(kTrInd[i].shortName); if(cd.size()<10) cd+=TrIndChar(i); } }
    int sc=wu>wd?up:(wd>wu?dn:std::max(up,dn)); s.score=sc; int need=std::max(1,c.minScore)+(reg==3?1:0);   // a volatile market needs one more agreeing indicator
    if(sc==0){ s.why="no setup right now"; return s; }
    if(wu==wd){ s.why=std::to_string(up)+" indicators say buy and "+std::to_string(dn)+" say sell - no trade"; return s; }
    if(sc<need){ s.why="only "+std::to_string(sc)+" indicator"+(sc==1?" agrees":"s agree")+", "+std::to_string(need)+" needed"; return s; }
    if(c.math&&need>=2&&(wu>wd?kindUp:kindDn)<2){ s.why="the agreeing indicators all belong to one family, so it counts as one opinion"; return s; }
    s.dir=wu>wd?1:-1; s.why=(wu>wd?nu:nd)+(sc>4?" + "+std::to_string(sc-4)+" more":"")+(up>0&&dn>0?" ("+std::to_string(up)+" buy vs "+std::to_string(dn)+" sell)":"");
    s.code=std::string(1,s.dir>0?'B':'S')+"-"+(s.dir>0?cu:cd)+"-"+std::to_string(sc); s.slDist=c.slPips*c.pip; s.tpDist=c.tpPips*c.pip; return s; }

// ---- Exposure: buying EURUSD and buying GBPUSD are both "selling the dollar". At most 2 bot trades may lean the same way on one currency.
static bool TrPair(const std::string& sym,std::string& base,std::string& quote){ if(sym.size()<6) return false; for(int i=0;i<6;i++) if(!std::isalpha((unsigned char)sym[(size_t)i])) return false; base.clear(); quote.clear(); for(int i=0;i<3;i++){ base+=(char)std::toupper((unsigned char)sym[(size_t)i]); quote+=(char)std::toupper((unsigned char)sym[(size_t)i+3]); } return true; }
static std::string TrExposureWhy(const std::vector<std::pair<std::string,int>>& open,const std::string& sym,int dir){
    std::string b,q; if(!TrPair(sym,b,q)||dir==0) return std::string(); int sb=0,sq=0;
    for(auto& o:open){ std::string ob,oq; if(!TrPair(o.first,ob,oq)) continue; int d=o.second; if(ob==b) sb+=d; if(oq==b) sb-=d; if(ob==q) sq+=d; if(oq==q) sq-=d; }
    const std::string* cur=nullptr; if(sb*dir>=2) cur=&b; else if(-sq*dir>=2) cur=&q; if(!cur) return std::string();
    return "two open trades already lean the same way on "+*cur+", a third would stack the same risk"; }
// ---- Calibration: what did signals like this one really earn? Results are counted in stop distances.
struct TrCal{ int n=0,w=0; double sumR=0,sumR2=0; };
static void TrCalAdd(TrCal& a,const TrCal& b){ a.n+=b.n; a.w+=b.w; a.sumR+=b.sumR; a.sumR2+=b.sumR2; }
// Clearly losing = at least 30 results and even the optimistic end of the 95% range of the average is below zero.
static bool TrClearlyLosing(const TrCal& c){ if(c.n<30) return false; double m=c.sumR/c.n, var=std::max(0.0,c.sumR2/c.n-m*m); return m+1.96*std::sqrt(var/c.n)<0; }
// Expected R with shrinkage: 20 imaginary break-even trades are added, so a short lucky run is not believed.
static double TrExpect(const TrCal& c){ return c.sumR/(c.n+20.0); }
// Lower end of the 95% Wilson interval for the win rate.
static double TrWilsonLow(int w,int n){ if(n<=0) return 0; const double z=1.96; double p=(double)w/n, d=1+z*z/n; return (p+z*z/(2*n)-z*std::sqrt(p*(1-p)/n+z*z/(4.0*n*n)))/d; }
// The bridge's holding times and trailing step sizes (keep these the same as HoldSecs and StepFor in the bridge).
static int TrHoldSecsOf(int key){ switch(key){ case 10005: return 10; case 10010: return 15; case 10015: return 20; case 10030: return 35; case 1: case 3: case 5: return 300; case 15: return 900; case 60: return 3600; case 240: return 14400; case 1440: return 86400; default: return 0; } }
struct TrExitRules{ double spread=0; int tfSec=0, holdSecs=0; double stepDist=0; bool trail=false, run=false; };   // spread is a price distance
// One simulated trade from the close of candle i, closed the way the bot closes it. Candles are bid prices, so a buy pays the spread on entry
// and a sell pays it on exit. Inside one candle the stop is checked first. The stop is only moved on candle closes. False = not finished yet.
static bool TrOutcome(const std::vector<TrBar>& b,size_t i,int dir,double slDist,double tpDist,double& r,size_t& exitAt,const TrExitRules& x=TrExitRules()){
    const size_t horizon=40; if(dir==0||slDist<=0||i>=b.size()) return false; const double spr=x.spread, e=dir>0?b[i].c+spr:b[i].c; double stopR=-1.0; bool waited=false, running=false;
    for(size_t j=i+1;j<b.size()&&j<=i+horizon;j++){
        if(x.tfSec>0&&b[j].t-b[j-1].t>std::max(3600,10*x.tfSec)) return false;   // a gap in the history: the trade cannot be followed across it
        double adverse=dir>0?e-b[j].l:(b[j].h+spr)-e, favour=dir>0?b[j].h-e:e-(b[j].l+spr), now=(dir>0?b[j].c-e:e-(b[j].c+spr))/slDist;
        if(adverse>=-stopR*slDist){ r=stopR; exitAt=j; return true; } if(tpDist>0&&favour>=tpDist){ r=tpDist/slDist; exitAt=j; return true; }
        const long long age=(long long)(j-i)*x.tfSec;
        if(x.holdSecs>0&&age>=x.holdSecs&&!running){   // holding time over
            if(waited){ if(favour>0){ r=0.02; exitAt=j; return true; } continue; }
            if(now<=0){ waited=true; continue; }
            if(x.run&&x.trail){ if(stopR>0) running=true; else { const double one=spr/slDist, lock=std::max(0.5*now,one); if(lock>0&&lock<=now-1.2*one){ stopR=lock; running=true; } } }   // let the winner run with a profit locked
            if(!running){ r=now; exitAt=j; return true; } }
        if(x.trail&&x.stepDist>0&&now>0){ const double gain=now*slDist; const int n=(int)std::floor(gain/x.stepDist+1e-7); if(n>=1){ const double lock=std::min(n*x.stepDist,gain-1.2*spr)/slDist; if(lock>stopR&&lock>0) stopR=lock; } } }
    if(i+horizon<b.size()){ r=(dir>0?b[i+horizon].c-e:e-(b[i+horizon].c+spr))/slDist; exitAt=i+horizon; return true; } return false; }
// Replays the history without overlapping trades. Each decision sees only the last 300 candles, the same as the live bot.
static void TrCalReplay(const std::vector<TrBar>& b,const TrCfg& c,TrCal out[4],const TrExitRules& x=TrExitRules()){
    for(size_t i=80;i+1<b.size();i++){ const size_t from=i+1>300?i+1-300:0; std::vector<TrBar> pre(b.begin()+(long)from,b.begin()+(long)i+1); TrSignal sg=TrDecide(pre,c); if(sg.dir==0) continue;
        double r=0; size_t ex=i; if(!TrOutcome(b,i,sg.dir,sg.slDist,sg.tpDist,r,ex,x)) continue; TrCal& k=out[TrRegime(pre)]; k.n++; if(r>0) k.w++; k.sumR+=r; k.sumR2+=r*r; i=ex; } }
// Adds newly received candles to the history Poneglyph keeps (the bridge only sends the last 300).
static void TrHistMerge(std::vector<TrBar>& h,const std::vector<TrBar>& fresh,size_t cap){
    if(fresh.empty()) return; while(!h.empty()&&h.back().t>=fresh.front().t) h.pop_back(); h.insert(h.end(),fresh.begin(),fresh.end()); if(h.size()>cap) h.erase(h.begin(),h.end()-(long)cap); }

// Lot size: from risk % of equity and the stop distance (or a fixed lot), snapped to the broker's step and clamped to the owner's limits.
// Returns 0 when the smallest allowed lot would risk more than twice the chosen risk (then the trade is skipped, not forced).
static double TrLot(double equity,const TrCfg& c,const TrSpec& sp,double slDist,double& riskReal){
    riskReal=0; if(equity<=0||sp.volStep<=0||c.maxLot<sp.volMin) return 0;
    if(slDist<=0||sp.tickSize<=0||sp.tickValue<=0){ double lo0=std::max(sp.volMin,c.minLot), hi0=std::min(sp.volMax,c.maxLot); double l0=c.lotFixed>0?c.lotFixed:lo0; if(hi0<lo0) lo0=hi0; l0=std::floor(l0/sp.volStep+1e-9)*sp.volStep; if(l0<lo0) l0=lo0; if(l0>hi0) l0=hi0; return l0; }   // no stop distance: the risk cannot be sized, so the fixed or the smallest lot is used
    double perLot=slDist/sp.tickSize*sp.tickValue; double lot=c.lotFixed>0?c.lotFixed:equity*c.riskPct/100.0/perLot;
    double lo=std::max(sp.volMin,c.minLot), hi=std::min(sp.volMax,c.maxLot); if(hi<lo) lo=hi;
    lot=std::floor(lot/sp.volStep+1e-9)*sp.volStep; if(lot<lo) lot=lo; if(lot>hi) lot=hi; lot=std::floor(lot*1e8+0.5)/1e8;
    riskReal=lot*perLot/equity*100.0; if(c.lotFixed<=0&&riskReal>c.riskPct*2.0) return 0; return lot; }

// Safety gate in front of every new trade.
struct TrGuard{ long long dayKey=-1; double dayStartEq=0; int streak=0; long long cooldownUntil=0; int tradesToday=0; bool paused=false, dayHalt=false; std::string pauseWhy; unsigned recent=0; int recentN=0; };
static std::string TrAllow(TrGuard& g,const TrCfg& c,long long now,long long dayKey,int hour,double equity,int openCount,double spreadPts){
    if(g.dayKey!=dayKey){ g.dayKey=dayKey; g.dayStartEq=equity; g.tradesToday=0; g.dayHalt=false; }
    if(g.dayStartEq>0&&(g.dayStartEq-equity)/g.dayStartEq*100.0>=c.dailyLossPct) g.dayHalt=true;
    if(g.paused) return "paused - "+g.pauseWhy;
    if(g.dayHalt) return "daily loss limit reached - no new trades today";
    if(now<g.cooldownUntil) return "cooling down after losses";
    if(openCount>=c.maxOpen) return "maximum open trades reached";
    if(g.tradesToday>=c.maxPerDay) return "maximum trades for today reached";
    if(c.maxSpread>0&&spreadPts>c.maxSpread) return "spread is too wide";
    bool in=c.hourFrom<=c.hourTo?(hour>=c.hourFrom&&hour<c.hourTo):(hour>=c.hourFrom||hour<c.hourTo); if(!in) return "outside the trading hours you set";
    return std::string(); }
// A closed bot trade. A hand-closed trade pauses the bot (so it cannot re-open what you just closed); a losing streak starts a cool-down.
static void TrOnClosed(TrGuard& g,const TrCfg& c,long long now,double profit,bool manual){
    if(manual){ g.paused=true; g.pauseWhy="you closed a trade by hand. Press Resume when you want the bot to trade again."; g.streak=0; return; }
    g.recent=((g.recent<<1)|(profit>0?1u:0u))&0x3FFu; if(g.recentN<10) g.recentN++;
    if(profit<0){ if(++g.streak>=c.lossStreak){ g.cooldownUntil=now+(long long)c.cooldownMin*60; g.streak=0; } } else if(profit>0) g.streak=0; }
// Defensive sizing only ever makes a trade smaller, never bigger.
static double TrDefensive(const TrGuard& g,double ev,std::string& why){
    int wins=0; for(int i=0;i<10;i++) wins+=(int)((g.recent>>i)&1u); why.clear();
    if(g.streak>=2) why="2 or more losses in a row"; else if(g.recentN>=10&&wins<=3) why="only "+std::to_string(wins)+" of the last 10 trades won"; else if(ev<0.10) why="the measured edge is thin"; return why.empty()?1.0:0.5; }
static double TrScaleLot(double lots,double factor,const TrSpec& sp,double minLot){ if(factor>=1.0||sp.volStep<=0) return lots; double lo=std::max(sp.volMin,minLot); double v=std::floor(lots*factor/sp.volStep+1e-9)*sp.volStep; v=std::floor(v*1e8+0.5)/1e8; if(v<lo) v=std::min(lo,lots); return v; }

// ---- Bridge file format (written by the MT5 side once a second). One value per line; lists use '|'.
struct TrPos{ long long ticket=0; int type=0; double lots=0,open=0,sl=0,tp=0,profit=0; long long magic=0; std::string symbol,comment; };
struct TrClosed{ long long ticket=0,magic=0,t=0; std::string reason,comment,sym; double profit=0; };
struct TrNews{ long long t=0; int imp=0; std::string cur,name,forecast,prev,actual,src; };   // t = UTC seconds; imp 0 low, 1 medium, 2 high
struct TrXSym{ std::string symbol; TrSpec sp; double bid=0,ask=0,spread=0; std::map<int,std::vector<TrBar>> tf; };
struct TrTrl{ std::string state,note; long long age=0,hold=0,next=0,movedAgo=-1; double curPips=0,lockPips=0,stepPips=5; };
struct TrSurge{ double ratio=0; int dir=0; bool active=false; };
struct TrState{ std::map<long long,TrTrl> trl; std::map<std::string,TrSurge> surge; int holdRule=-1,trailRule=-1,runRule=-1; std::map<std::string,TrXSym> x; bool ok=false,real=false,liveOk=false,dayHalt=false,algoOk=true; long long t=0; std::string mode,symbol,server,eaVer; long long login=0; double margin=-1,freeMargin=-1,marginLevel=-1; std::vector<std::string> syms; double equity=0,balance=0,bid=0,ask=0,spread=0; TrSpec sp; std::vector<TrPos> pos; std::vector<TrClosed> closed; std::map<int,std::vector<TrBar>> tf; std::vector<TrNews> news; };
static std::vector<std::string> TrSplit(const std::string& s,char d){ std::vector<std::string> v; size_t p=0; for(;;){ size_t q=s.find(d,p); if(q==std::string::npos){ v.push_back(s.substr(p)); break; } v.push_back(s.substr(p,q-p)); p=q+1; } return v; }
static double TrNum(const std::vector<std::string>& v,size_t i){ return i<v.size()?std::strtod(v[i].c_str(),nullptr):0.0; }
static TrState TrParse(const std::string& txt){
    TrState st; size_t p=0; bool hdr=false;
    while(p<txt.size()){ size_t e=txt.find('\n',p); std::string ln=txt.substr(p,e==std::string::npos?std::string::npos:e-p); p=e==std::string::npos?txt.size():e+1; while(!ln.empty()&&(ln.back()=='\r'||ln.back()==' ')) ln.pop_back(); if(ln.empty()) continue;
        if(ln.compare(0,4,"TRL|")==0){ auto v=TrSplit(ln,'|'); if(v.size()>=6){ TrTrl q; q.state=v[2]; q.age=(long long)TrNum(v,3); q.hold=(long long)TrNum(v,4); q.next=(long long)TrNum(v,5); if(v.size()>6) q.note=v[6]; if(v.size()>10){ q.curPips=TrNum(v,7); q.lockPips=TrNum(v,8); q.stepPips=TrNum(v,9); q.movedAgo=(long long)TrNum(v,10); } st.trl[(long long)TrNum(v,1)]=q; } continue; }
        if(ln.compare(0,6,"SURGE|")==0){ auto v=TrSplit(ln,'|'); if(v.size()>=5){ TrSurge q; q.ratio=TrNum(v,2); q.dir=(int)TrNum(v,3); q.active=TrNum(v,4)>0.5; st.surge[v[1]]=q; } continue; }
        if(ln.compare(0,4,"POS|")==0){ auto v=TrSplit(ln,'|'); if(v.size()>=10){ TrPos q; q.ticket=(long long)TrNum(v,1); q.type=(int)TrNum(v,2); q.lots=TrNum(v,3); q.open=TrNum(v,4); q.sl=TrNum(v,5); q.tp=TrNum(v,6); q.profit=TrNum(v,7); q.magic=(long long)TrNum(v,8); q.symbol=v[9]; if(v.size()>10) q.comment=v[10]; st.pos.push_back(q); } continue; }
        if(ln.compare(0,4,"CLS|")==0){ auto v=TrSplit(ln,'|'); if(v.size()>=6){ TrClosed q; q.ticket=(long long)TrNum(v,1); q.reason=v[2]; q.profit=TrNum(v,3); q.t=(long long)TrNum(v,4); q.magic=(long long)TrNum(v,5); if(v.size()>6) q.comment=v[6]; if(v.size()>7) q.sym=v[7]; st.closed.push_back(q); } continue; }
        if(ln.compare(0,5,"XSYM|")==0){ auto v=TrSplit(ln,'|'); if(v.size()>=11){ TrXSym& q=st.x[v[1]]; q.symbol=v[1]; q.bid=TrNum(v,2); q.ask=TrNum(v,3); q.spread=TrNum(v,4); q.sp.tickSize=TrNum(v,5); q.sp.tickValue=TrNum(v,6); q.sp.volMin=TrNum(v,7); q.sp.volMax=TrNum(v,8); q.sp.volStep=TrNum(v,9); q.sp.point=TrNum(v,10); } continue; }
        if(ln.compare(0,6,"XBARS|")==0){ auto v=TrSplit(ln,'|'); if(v.size()>=8){ TrBar q; int m=(int)TrNum(v,2); q.t=(long long)TrNum(v,3); q.o=TrNum(v,4); q.h=TrNum(v,5); q.l=TrNum(v,6); q.c=TrNum(v,7); if(v.size()>8) q.v=TrNum(v,8); TrXSym& z=st.x[v[1]]; z.symbol=v[1]; z.tf[m].push_back(q); } continue; }
        if(ln.compare(0,5,"BARS|")==0){ auto v=TrSplit(ln,'|'); if(v.size()>=7){ TrBar q; int m=(int)TrNum(v,1); q.t=(long long)TrNum(v,2); q.o=TrNum(v,3); q.h=TrNum(v,4); q.l=TrNum(v,5); q.c=TrNum(v,6); if(v.size()>7) q.v=TrNum(v,7); st.tf[m].push_back(q); } continue; }
        if(ln.compare(0,5,"NEWS|")==0){ auto v=TrSplit(ln,'|'); if(v.size()>=5){ TrNews n; n.t=(long long)TrNum(v,1); n.cur=v[2]; n.imp=(int)TrNum(v,3); n.name=v[4]; if(v.size()>5) n.forecast=v[5]; if(v.size()>6) n.prev=v[6]; if(v.size()>7) n.actual=v[7]; n.src="MT5"; st.news.push_back(n); } continue; }
        size_t eq=ln.find('='); if(eq==std::string::npos) continue; std::string k=ln.substr(0,eq), v=ln.substr(eq+1);
        if(k=="V"){ hdr=(v=="1"); } else if(k=="T") st.t=(long long)std::strtod(v.c_str(),nullptr); else if(k=="MODE"){ st.mode=v; st.real=(v=="REAL"); } else if(k=="SYMBOL") st.symbol=v;
        else if(k=="EQUITY") st.equity=std::strtod(v.c_str(),nullptr); else if(k=="BALANCE") st.balance=std::strtod(v.c_str(),nullptr); else if(k=="BID") st.bid=std::strtod(v.c_str(),nullptr); else if(k=="ASK") st.ask=std::strtod(v.c_str(),nullptr);
        else if(k=="SPREAD") st.spread=std::strtod(v.c_str(),nullptr); else if(k=="TICKSIZE") st.sp.tickSize=std::strtod(v.c_str(),nullptr); else if(k=="TICKVALUE") st.sp.tickValue=std::strtod(v.c_str(),nullptr);
        else if(k=="VOLMIN") st.sp.volMin=std::strtod(v.c_str(),nullptr); else if(k=="VOLMAX") st.sp.volMax=std::strtod(v.c_str(),nullptr); else if(k=="VOLSTEP") st.sp.volStep=std::strtod(v.c_str(),nullptr); else if(k=="POINT") st.sp.point=std::strtod(v.c_str(),nullptr);
        else if(k=="EAVER") st.eaVer=v; else if(k=="HOLDRULE") st.holdRule=atoi(v.c_str()); else if(k=="TRAILRULE") st.trailRule=atoi(v.c_str()); else if(k=="RUNRULE") st.runRule=atoi(v.c_str()); else if(k=="MARGIN") st.margin=std::strtod(v.c_str(),nullptr); else if(k=="FREEMARGIN") st.freeMargin=std::strtod(v.c_str(),nullptr); else if(k=="MARGINLEVEL") st.marginLevel=std::strtod(v.c_str(),nullptr); else if(k=="LOGIN") st.login=(long long)std::strtod(v.c_str(),nullptr); else if(k=="SERVER") st.server=v;
        else if(k=="SYMS"){ st.syms.clear(); for(auto& x:TrSplit(v,',')) if(!x.empty()) st.syms.push_back(x); }
        else if(k=="LIVEOK") st.liveOk=(v=="1"); else if(k=="DAYHALT") st.dayHalt=(v=="1"); else if(k=="ALGO") st.algoOk=(v=="1"); }
    st.ok=hdr&&st.equity>0&&!st.symbol.empty(); return st; }
// Commands to the MT5 side: "<id>|OPEN|BUY|lots|sl|tp|comment", "<id>|CLOSEALL", "<id>|CLOSEEVERY", "<id>|CLOSE|ticket".
static std::string TrFmt(double v,int dec){ char b[48]; std::snprintf(b,sizeof b,"%.*f",dec,v); return b; }
static std::string TrCmdOpen(long long id,int dir,double lots,double sl,double tp,const std::string& comment,const std::string& sym=std::string()){ return std::to_string(id)+"|OPEN|"+(dir>0?"BUY":"SELL")+"|"+TrFmt(lots,2)+"|"+TrFmt(sl,5)+"|"+TrFmt(tp,5)+"|"+comment+(sym.empty()?std::string():"|"+sym)+"\n"; }
// Trade statistics from the journal, per rule. Used for the Journal tab and as advice only: nothing is changed automatically.
struct TrStat{ int n=0,w=0; double pnl=0; };
static std::string TrAdvice(const std::map<char,TrStat>& s,const TrStat& all){
    std::string t;
    for(int ni=0;ni<kTrIndN;ni++){ struct{ const char* nm; } nm{kTrInd[ni].name}; auto it=s.find(TrIndChar(ni)); if(it==s.end()||it->second.n<8) continue; const TrStat& x=it->second; double wr=100.0*x.w/x.n;
        if(wr<35.0&&x.pnl<0) t+="  - "+std::string(nm.nm)+": "+std::to_string(x.w)+" wins in "+std::to_string(x.n)+" trades and "+TrFmt(x.pnl,2)+" in total. Consider switching it off.\n";
        else if(wr>=60.0&&x.pnl>0) t+="  - "+std::string(nm.nm)+": "+std::to_string(x.w)+" wins in "+std::to_string(x.n)+" trades, "+TrFmt(x.pnl,2)+" in total. It is doing well so far.\n"; }
    if(all.n<30) t+="  - Only "+std::to_string(all.n)+" closed trades so far. That is too few to judge anything. Keep learning on a demo account first.\n";
    return t; }

// ---- Timeframes, news and cost guards (all fixed rules; the Local AI and the headlines can only say "not now", they never start a trade).
static std::string TrLower(std::string x){ for(char& c:x) c=(char)std::tolower((unsigned char)c); return x; }
static bool TrIsGold(const std::string& sym){ std::string u; for(char c:sym) u+=(char)std::toupper((unsigned char)c); return u.compare(0,3,"XAU")==0; }
static std::vector<std::string> TrSymCur(const std::string& sym){   // the currencies whose news moves this symbol (gold, silver and crypto are priced in USD)
    std::string s; for(char c:sym){ if(!std::isalpha((unsigned char)c)) break; s+=(char)std::toupper((unsigned char)c); } std::vector<std::string> v;
    if(s.size()>=6) for(int i=0;i<2;i++){ std::string c=s.substr((size_t)i*3,3); if(c!="XAU"&&c!="XAG"&&c!="XPT"&&c!="XPD"&&c!="BTC"&&c!="ETH") v.push_back(c); }
    if(v.empty()) v.push_back("USD"); return v; }
static std::string TrHhmm(long long utc){ char b[16]; long long m=(utc/60)%1440; std::snprintf(b,sizeof b,"%02d:%02d",(int)(m/60),(int)(m%60)); return b; }
// Big-event blackout: no NEW trades from 'before' minutes ahead of a high-impact event until 'after' minutes after it.
static std::string TrNewsBlock(const std::vector<TrNews>& ev,long long nowUtc,int before,int after,const std::vector<std::string>& cur){
    for(const TrNews& e:ev){ if(e.imp<2) continue; bool mine=false; for(auto& c:cur) if(c==e.cur) mine=true; if(!mine) continue;
        if(nowUtc>=e.t-(long long)before*60&&nowUtc<=e.t+(long long)after*60) return "big news: "+e.name+" ("+e.cur+") at "+TrHhmm(e.t)+" UTC"; }
    return std::string(); }
// Headline mood for gold from plain keywords: -1 (bearish) .. +1 (bullish). Fewer than 3 matching headlines gives 0 (not enough to say).
static double TrHeadBias(const std::vector<std::string>& heads,int& used){
    static const char* up[]={"safe haven","safe-haven","geopolit","tension","missile","sanction","rate cut","cuts rates","dovish","weaker dollar","dollar slips","dollar falls","dollar weakens","dollar drops","yields fall","yields drop","inflation rises","inflation jumps","hotter inflation","recession fear","bank crisis","gold rises","gold rallies","gold jumps","gold hits record","gold climbs","trade war","tariff","shutdown"};
    static const char* dn[]={"rate hike","raises rates","hawkish","stronger dollar","dollar rises","dollar surges","dollar strengthens","dollar climbs","yields rise","yields jump","inflation cools","inflation eases","cooler inflation","ceasefire","peace deal","peace talks","risk-on","gold falls","gold slips","gold drops","gold slides","gold retreats","strong jobs","jobs beat","payrolls beat"};
    int u=0,d=0; for(const std::string& h:heads){ std::string l=TrLower(h); bool a=false,b=false; for(const char* k:up) if(l.find(k)!=std::string::npos){ a=true; break; } for(const char* k:dn) if(l.find(k)!=std::string::npos){ b=true; break; } if(a) u++; if(b) d++; }
    used=u+d; if(used<3) return 0.0; return (double)(u-d)/(double)used; }
static std::string TrBiasVeto(double bias,int dir,bool on){ if(!on) return std::string(); if(dir>0&&bias<=-0.5) return "the news leans bearish for this symbol"; if(dir<0&&bias>=0.5) return "the news leans bullish for this symbol"; return std::string(); }
static bool TrSpreadOk(double spreadPts,double point,double slDist,double share){ if(share<=0||slDist<=0) return true; return spreadPts*point<=share*slDist; }
// Local AI answer to the news question: one line "BIAS=bullish|bearish|neutral CONF=0-100". Returns false when the line is missing.
static bool TrParseAiBias(const std::string& t,double& bias,int& conf){
    std::string l=TrLower(t); size_t p=l.find("bias="); if(p==std::string::npos) return false; std::string w=l.substr(p+5,12); double sg=0; if(w.compare(0,7,"bullish")==0) sg=1; else if(w.compare(0,7,"bearish")==0) sg=-1; else if(w.compare(0,7,"neutral")==0) sg=0; else return false;
    conf=50; size_t c=l.find("conf=",p); if(c!=std::string::npos) conf=std::clamp(std::atoi(l.c_str()+c+5),0,100); bias=sg*conf/100.0; return true; }
// ---- News feeds: RSS titles and the free Forex Factory week calendar (JSON). Pure text parsing, no network here.
static std::string TrUnCdata(std::string x){ size_t a=x.find("<![CDATA["); if(a!=std::string::npos){ size_t b=x.find("]]>",a); x=x.substr(a+9,(b==std::string::npos?x.size():b)-a-9); } return x; }
static std::vector<std::string> TrRssTitles(const std::string& xml,size_t maxN){
    std::vector<std::string> v; size_t pos=0; while(v.size()<maxN){ size_t a=xml.find("<item",pos), b=xml.find("<entry",pos); size_t s0=std::min(a,b); if(s0==std::string::npos) break; size_t e=xml.find(a<b?"</item>":"</entry>",s0); if(e==std::string::npos) e=xml.size();
        std::string it=xml.substr(s0,e-s0); size_t t1=it.find("<title"); if(t1!=std::string::npos){ size_t g=it.find('>',t1); size_t t2=it.find("</title>",g==std::string::npos?t1:g); if(g!=std::string::npos&&t2!=std::string::npos){ std::string x=TrUnCdata(it.substr(g+1,t2-g-1)); std::string o; bool tag=false; for(char c:x){ if(c=='<') tag=true; else if(c=='>') tag=false; else if(!tag) o+=c; }
            for(const auto& r:{std::pair<const char*,const char*>{"&amp;","&"},{"&quot;","\""},{"&#39;","'"},{"&apos;","'"},{"&lt;","<"},{"&gt;",">"},{"&#8217;","'"},{"&#8216;","'"},{"&#8211;","-"}}){ size_t q; while((q=o.find(r.first))!=std::string::npos) o.replace(q,std::strlen(r.first),r.second); }
            while(!o.empty()&&(o.back()==' '||o.back()=='\n'||o.back()=='\r')) o.pop_back(); size_t f=o.find_first_not_of(" \n\r\t"); if(f!=std::string::npos&&f>0) o=o.substr(f); if(o.size()>8) v.push_back(o.substr(0,200)); } }
        pos=e+1; }
    return v; }
static long long TrIsoUtc(const std::string& s){   // "2026-12-26T08:30:00-05:00" -> UTC seconds (0 if it cannot be read)
    int Y,M,D,h=0,mi=0,se=0; if(std::sscanf(s.c_str(),"%d-%d-%dT%d:%d:%d",&Y,&M,&D,&h,&mi,&se)<5) return 0; long long days; { int y=Y-(M<=2); int era=(y>=0?y:y-399)/400; unsigned yoe=(unsigned)(y-era*400); unsigned doy=(unsigned)((153*(M+(M>2?-3:9))+2)/5+D-1); unsigned doe=yoe*365+yoe/4-yoe/100+doy; days=(long long)era*146097+(long long)doe-719468; }
    long long t=days*86400+h*3600+mi*60+se; size_t z=s.find_last_of("+-"); if(z!=std::string::npos&&z>10){ int oh=0,om=0; if(std::sscanf(s.c_str()+z+1,"%d:%d",&oh,&om)>=1){ long long off=oh*3600+om*60; t+= s[z]=='-'?off:-off; } } return t; }
static std::string TrJsonStr(const std::string& obj,const char* key){ std::string k=std::string("\"")+key+"\""; size_t p=obj.find(k); if(p==std::string::npos) return std::string(); p=obj.find(':',p+k.size()); if(p==std::string::npos) return std::string(); p=obj.find_first_not_of(" \t\r\n",p+1); if(p==std::string::npos||obj[p]!='"') return std::string(); std::string o; for(size_t i=p+1;i<obj.size()&&obj[i]!='"';i++){ if(obj[i]=='\\'&&i+1<obj.size()) i++; o+=obj[i]; } return o; }
static std::vector<TrNews> TrFfCalendar(const std::string& json){
    std::vector<TrNews> v; size_t pos=0; while(v.size()<400){ size_t a=json.find('{',pos); if(a==std::string::npos) break; size_t e=json.find('}',a); if(e==std::string::npos) break; std::string o=json.substr(a,e-a+1); pos=e+1;
        TrNews n; n.name=TrJsonStr(o,"title"); n.cur=TrJsonStr(o,"country"); n.t=TrIsoUtc(TrJsonStr(o,"date")); std::string im=TrLower(TrJsonStr(o,"impact")); n.imp=im=="high"?2:im=="medium"?1:0; n.forecast=TrJsonStr(o,"forecast"); n.prev=TrJsonStr(o,"previous"); n.src="ForexFactory"; if(n.t>0&&!n.name.empty()&&!n.cur.empty()&&im!="holiday") v.push_back(n); }
    return v; }

// ---- Quality filters. They can only hold a setup back, never create one.
static double TrAdx(const std::vector<TrBar>& b){
    const int n=14; const size_t m=b.size(); if(m<(size_t)(2*n+3)) return -1.0; std::vector<double> tr(m,0.0),pd(m,0.0),md(m,0.0);
    for(size_t i=1;i<m;i++){ double up=b[i].h-b[i-1].h, dn=b[i-1].l-b[i].l; pd[i]=(up>dn&&up>0)?up:0.0; md[i]=(dn>up&&dn>0)?dn:0.0; tr[i]=std::max(b[i].h-b[i].l,std::max(std::fabs(b[i].h-b[i-1].c),std::fabs(b[i].l-b[i-1].c))); }
    double st=0,sp=0,sm=0; for(int i=1;i<=n;i++){ st+=tr[(size_t)i]; sp+=pd[(size_t)i]; sm+=md[(size_t)i]; }
    std::vector<double> dx; for(size_t i=(size_t)n;i<m;i++){ if(i>(size_t)n){ st=st-st/n+tr[i]; sp=sp-sp/n+pd[i]; sm=sm-sm/n+md[i]; } if(st<=0) { dx.push_back(0.0); continue; } double pi=100.0*sp/st, mi=100.0*sm/st; double sum=pi+mi; dx.push_back(sum>0?100.0*std::fabs(pi-mi)/sum:0.0); }
    if(dx.size()<(size_t)n) return -1.0; double adx=0; for(int i=0;i<n;i++) adx+=dx[(size_t)i]; adx/=n; for(size_t i=(size_t)n;i<dx.size();i++) adx=(adx*(n-1)+dx[i])/n; return adx; }
static int TrTrendDir(const std::vector<TrBar>& b){
    const size_t m=b.size(); if(m<35) return 0; double s10=0,s30=0; for(size_t i=m-10;i<m;i++) s10+=b[i].c; for(size_t i=m-30;i<m;i++) s30+=b[i].c; s10/=10.0; s30/=30.0; double atr=TrAtr(b); if(atr<=1e-12) return 0; double z=(s10-s30)/atr; return z>0.25?1:z<-0.25?-1:0; }
static int TrHtfPick(int key,const std::map<int,std::vector<TrBar>>& tfs){
    long want=(long)TrTfSec(key)*8L; int best=0; long bs=0; for(auto& q:tfs){ long s=(long)TrTfSec(q.first); if(s<want||q.second.size()<35) continue; if(best==0||s<bs){ best=q.first; bs=s; } } return best; }
static std::string TrQualityVeto(const std::vector<TrBar>& b,int key,const std::map<int,std::vector<TrBar>>& tfs,int dir){
    double adx=TrAdx(b); if(adx>=0.0&&adx<12.0){ char c[80]; std::snprintf(c,sizeof c,"the market is choppy (ADX %.0f, below 12)",adx); return c; }
    if(b.size()>=60){ auto at=IxAtrS(b,14); size_t m=at.size(); double sa=0; size_t k=std::min<size_t>(m,50); for(size_t i=m-k;i<m;i++) sa+=at[i]; sa/=(double)k; if(sa>1e-12&&at[m-1]/sa<0.5) return "the market is too quiet (volatility is under half of normal)"; }
    int hk=TrHtfPick(key,tfs); if(hk){ int d=TrTrendDir(tfs.at(hk)); if(d!=0&&d!=dir) return std::string("the ")+TrTfNameOf(hk)+" trend points the other way"; }
    return std::string(); }
// ---- Four always-on trend and bias indicators: ADX, MACD, Moving Average and OBV divergence. They are not in the Strategy list, so they cannot be switched off,
// they are read on the closed candles of every timeframe the bridge sends (also timeframes that are off for trading) and they hold back a trade that goes against the trend and bias.
static void TrDmi(const std::vector<TrBar>& b,double& pdi,double& mdi,double& adx){
    pdi=0; mdi=0; adx=-1; const int n=14; const size_t m=b.size(); if(m<(size_t)(2*n+3)) return; std::vector<double> tr(m,0.0),pd(m,0.0),md(m,0.0);
    for(size_t i=1;i<m;i++){ double up=b[i].h-b[i-1].h, dn=b[i-1].l-b[i].l; pd[i]=(up>dn&&up>0)?up:0.0; md[i]=(dn>up&&dn>0)?dn:0.0; tr[i]=std::max(b[i].h-b[i].l,std::max(std::fabs(b[i].h-b[i-1].c),std::fabs(b[i].l-b[i-1].c))); }
    double st=0,sp=0,sm=0; for(size_t i=1;i<=(size_t)n;i++){ st+=tr[i]; sp+=pd[i]; sm+=md[i]; }
    std::vector<double> dx; double pi=0,mi=0; for(size_t i=(size_t)n;i<m;i++){ if(i>(size_t)n){ st=st-st/n+tr[i]; sp=sp-sp/n+pd[i]; sm=sm-sm/n+md[i]; } if(st<=0){ dx.push_back(0.0); continue; } pi=100.0*sp/st; mi=100.0*sm/st; double sum=pi+mi; dx.push_back(sum>0?100.0*std::fabs(pi-mi)/sum:0.0); }
    if(dx.size()<(size_t)n) return; double a=0; for(size_t i=0;i<(size_t)n;i++) a+=dx[i]; a/=n; for(size_t i=(size_t)n;i<dx.size();i++) a=(a*(n-1)+dx[i])/n; pdi=pi; mdi=mi; adx=a; }
static int TrBias4(const std::vector<TrBar>& all,int& adxV,int& macdV,int& maV,int& obvV){
    adxV=0; macdV=0; maV=0; obvV=0; if(all.size()<80) return 0; std::vector<TrBar> b(all.begin(),all.end()-1);   // evaluated on bar close: the candle still forming is left out
    double pi=0,mi=0,ax=-1; TrDmi(b,pi,mi,ax); if(ax>25.0) adxV=pi>mi?1:-1;
    const size_t m=b.size();
    { std::vector<double> ml(m); double ef=b[0].c, es=b[0].c; const double kf=2.0/13.0, ks=2.0/27.0, k9=2.0/10.0; for(size_t i=0;i<m;i++){ ef+=kf*(b[i].c-ef); es+=ks*(b[i].c-es); ml[i]=ef-es; } double sg=ml[0]; for(size_t i=0;i<m;i++) sg+=k9*(ml[i]-sg); double h=ml[m-1]-sg; macdV=h>0?1:(h<0?-1:0); }
    { double s=0,s3=0; for(size_t i=m-20;i<m;i++) s+=b[i].c; for(size_t i=m-23;i<m-3;i++) s3+=b[i].c; s/=20.0; s3/=20.0; double c=b[m-1].c; if(c>s&&s>s3) maV=1; else if(c<s&&s<s3) maV=-1; }
    { std::vector<double> ob(m,0.0), cl(m); cl[0]=b[0].c; for(size_t i=1;i<m;i++){ cl[i]=b[i].c; double v=std::max(b[i].h-b[i].l,1e-12); ob[i]=ob[i-1]+(b[i].c>b[i-1].c?v:(b[i].c<b[i-1].c?-v:0.0)); }   // the bridge sends no volume: candle range stands in for it
      auto mn=[](size_t a0,size_t e0,const std::vector<double>& x)->double{ double r=1e300; for(size_t i=a0;i<e0;i++) r=std::min(r,x[i]); return r; };
      auto mx=[](size_t a0,size_t e0,const std::vector<double>& x)->double{ double r=-1e300; for(size_t i=a0;i<e0;i++) r=std::max(r,x[i]); return r; };
      double pl=mn(m-10,m,cl), pl0=mn(m-30,m-10,cl), ol=mn(m-10,m,ob), ol0=mn(m-30,m-10,ob), ph=mx(m-10,m,cl), ph0=mx(m-30,m-10,cl), oh=mx(m-10,m,ob), oh0=mx(m-30,m-10,ob);
      if(pl<pl0&&ol>ol0) obvV=1; else if(ph>ph0&&oh<oh0) obvV=-1; else { double sm=0; for(size_t i=m-20;i<m;i++) sm+=ob[i]; sm/=20.0; obvV=(ob[m-1]>sm&&ob[m-1]>ob[m-6])?1:((ob[m-1]<sm&&ob[m-1]<ob[m-6])?-1:0); } }
    return adxV+macdV+maV+obvV; }
static std::map<std::string,std::pair<long long,int>> g_trB4Cache;
static int TrBias4Net(const std::string& sym,int key,const std::vector<TrBar>& b){ if(b.size()<80) return 0; long long lt=b[b.size()-2].t; std::string k=sym+"#"+std::to_string(key); auto it=g_trB4Cache.find(k); if(it!=g_trB4Cache.end()&&it->second.first==lt) return it->second.second; int a=0,m=0,v=0,o=0; int net=TrBias4(b,a,m,v,o); g_trB4Cache[k]={lt,net}; return net; }
// ---- The bridge program (MQL5) that Poneglyph copies into MetaTrader 5. Kept as text here; written out only when you press Install.
static const char* kTrBridgeEa=
R"PGEA(//+------------------------------------------------------------------+
//| PoneglyphBridge.mq5 - carries out Poneglyph's trading orders      |
//| Poneglyph decides; this program only places and closes trades.    |
//| It enforces its own hard limits, even if Poneglyph stops.         |
//+------------------------------------------------------------------+
#property copyright "Poneglyph"
#property version   "1.97"
#include <Trade\Trade.mqh>

input long   InpMagic           = 20261225;   // trades of this bot carry this number
input double InpMaxLot          = 0.0;        // hard limit: biggest lot for one order (0 = no limit; Poneglyph sends its own limits)
input int    InpMaxOpen         = 0;          // hard limit: most open trades of this bot (0 = no limit)
input double InpMaxDailyLossPct = 0.0;        // hard limit: closes everything and stops for the day (0 = no limit)
input bool   InpAllowReal       = false;      // set true yourself, or confirm inside Poneglyph, to let this trade a REAL account
input bool   InpRequireSL       = false;      // true = refuse any order that has no stop loss
input int    InpBars            = 300;        // price bars sent to Poneglyph for each timeframe
input bool   InpSendNews        = true;       // send the MetaTrader economic calendar to Poneglyph
input string InpFolder          = "Poneglyph";// folder inside MT5's Common\Files
input bool   InpStyleCharts     = true;       // give every open chart the chart look Poneglyph installed (VenomXTrading template)

CTrade   g_trade;
long     g_lastCmd   = 0;
double   g_dayStart  = 0.0;
long     g_dayKey    = -1;
bool     g_dayHalt   = false;
string   g_closed[];                // newest last: "CLS|ticket|reason|profit|time|magic|comment"
string   g_newsCache = "";          // "NEWS|utc|currency|importance|name|forecast|previous|actual" lines, refreshed once a minute
datetime g_newsAt    = 0;
double   g_maxLot    = 0.0;          // effective limits (0 = no limit); Poneglyph changes them with the CFG command and they are remembered
int      g_maxOpen   = 0;
double   g_dayLoss   = 0.0;
bool     g_allowReal = false;
bool     g_hold = true;
bool     g_trail = true;
bool     g_run = true;       // let a trade that is in profit when its holding time ends keep running with a profit locked
string   g_trlText = "";      // one TRL line per open bot trade for Poneglyph: state, age, holding time, seconds to the next trailing check, note
string SurgeLines();
double   g_token = 0.0;

// ---- candles shorter than a minute are built from ticks (MetaTrader 5 has no built-in 10, 15 or 30 second charts)
struct SecBar { long t; double o, h, l, c; };
int      g_secTf[3]  = { 10, 15, 30 };
SecBar   g_sec0[], g_sec1[], g_sec2[], g_sec5[];

// ---- other symbols Poneglyph scans (set with the WL command, remembered in Poneglyph\wl.txt)
class CExt { public: string name; SecBar s0[], s1[], s2[], s5[]; };
CExt    *g_ext[];
int      g_wlKeys[];
string   g_wlText = "", g_wlKeysText = "";

string Fx(const string n){ return InpFolder + "\\" + n; }
string D(const double v, const int digits){ return DoubleToString(v, digits); }

long DayKey(){ return (long)(TimeCurrent() / 86400); }

void LoadLimits()
{
   g_maxLot = InpMaxLot; g_maxOpen = InpMaxOpen; g_dayLoss = InpMaxDailyLossPct; g_allowReal = InpAllowReal;
   if(GlobalVariableCheck("PGB_MAXLOT"))  g_maxLot  = GlobalVariableGet("PGB_MAXLOT");
   if(GlobalVariableCheck("PGB_MAXOPEN")) g_maxOpen = (int)GlobalVariableGet("PGB_MAXOPEN");
   if(GlobalVariableCheck("PGB_DAYLOSS")) g_dayLoss = GlobalVariableGet("PGB_DAYLOSS");
   g_hold = true; g_trail = true; g_run = true;
   if(GlobalVariableCheck("PGB_LETRUN"))  g_run = GlobalVariableGet("PGB_LETRUN") > 0.5;
   if(GlobalVariableCheck("PGB_HOLD"))    g_hold = GlobalVariableGet("PGB_HOLD") > 0.5;
   if(GlobalVariableCheck("PGB_TRAIL"))   g_trail = GlobalVariableGet("PGB_TRAIL") > 0.5;
}

void PushSec(SecBar &arr[], const long barT, const double price)
{
   int n = ArraySize(arr);
   if(n > 0 && arr[n - 1].t == barT)
   {
      if(price > arr[n - 1].h) arr[n - 1].h = price;
      if(price < arr[n - 1].l) arr[n - 1].l = price;
      arr[n - 1].c = price;
      return;
   }
   int keep = InpBars + 3;
   if(n >= keep)
   {
      for(int i = 1; i < n; i++) arr[i - 1] = arr[i];
      n--;
   }
   ArrayResize(arr, n + 1);
   arr[n].t = barT; arr[n].o = price; arr[n].h = price; arr[n].l = price; arr[n].c = price;
}

void AddPrice(const long sec, const double price)
{
   if(price <= 0.0) return;
   PushSec(g_sec0, (sec / g_secTf[0]) * g_secTf[0], price);
   PushSec(g_sec1, (sec / g_secTf[1]) * g_secTf[1], price);
   PushSec(g_sec2, (sec / g_secTf[2]) * g_secTf[2], price);
   PushSec(g_sec5, (sec / 5) * 5, price);
}

// fills the second-candles from recent ticks, so Poneglyph does not have to wait many minutes after a restart
void BackfillSec()
{
   long nowMs = (long)TimeCurrent() * 1000;
   long fromMs = nowMs - (long)(InpBars + 3) * 30 * 1000;
   MqlTick t[];
   int got = CopyTicksRange(_Symbol, t, COPY_TICKS_ALL, (ulong)fromMs, (ulong)nowMs);
   if(got <= 0) return;
   for(int i = 0; i < got; i++)
   {
      double pr = t[i].bid > 0.0 ? t[i].bid : t[i].last;
      AddPrice((long)(t[i].time_msc / 1000), pr);
   }
}

void AddPriceX(CExt *e, const long sec, const double price)
{
   if(price <= 0.0) return;
   PushSec(e.s0, (sec / g_secTf[0]) * g_secTf[0], price);
   PushSec(e.s1, (sec / g_secTf[1]) * g_secTf[1], price);
   PushSec(e.s2, (sec / g_secTf[2]) * g_secTf[2], price);
   PushSec(e.s5, (sec / 5) * 5, price);
}

void BackfillExt(CExt *e)
{
   long nowMs = (long)TimeCurrent() * 1000;
   long fromMs = nowMs - (long)(InpBars + 3) * 30 * 1000;
   MqlTick t[];
   int got = CopyTicksRange(e.name, t, COPY_TICKS_ALL, (ulong)fromMs, (ulong)nowMs);
   for(int i = 0; i < got; i++)
      AddPriceX(e, (long)(t[i].time_msc / 1000), t[i].bid > 0.0 ? t[i].bid : t[i].last);
}

string SecLinesX(SecBar &arr[], const string nm, const int key, const int sec, const int dg)
{
   string s = "";
   long curBar = ((long)TimeCurrent() / sec) * sec;
   int n = ArraySize(arr);
   int start = n - InpBars - 1; if(start < 0) start = 0;
   for(int i = start; i < n; i++)
   {
      if(arr[i].t >= curBar) continue;
      s += "XBARS|" + nm + "|" + (string)key + "|" + (string)arr[i].t + "|" + DoubleToString(arr[i].o, dg) + "|" + DoubleToString(arr[i].h, dg) + "|" + DoubleToString(arr[i].l, dg) + "|" + DoubleToString(arr[i].c, dg) + "\n";
   }
   return s;
}

void FreeExt()
{
   for(int i = 0; i < ArraySize(g_ext); i++) if(CheckPointer(g_ext[i]) == POINTER_DYNAMIC) delete g_ext[i];
   ArrayResize(g_ext, 0);
}

void LoadWl()
{
   string syms = "", keys = "";
   int h = FileOpen(Fx("wl.txt"), FILE_READ | FILE_TXT | FILE_ANSI | FILE_COMMON);
   if(h != INVALID_HANDLE)
   {
      if(!FileIsEnding(h)) syms = FileReadString(h);
      if(!FileIsEnding(h)) keys = FileReadString(h);
      FileClose(h);
   }
   g_wlText = syms; g_wlKeysText = keys;
   string k[]; int nk = StringSplit(keys, ',', k);
   ArrayResize(g_wlKeys, 0);
   for(int i = 0; i < nk; i++) { int v = (int)StringToInteger(k[i]); if(v > 0) { int n = ArraySize(g_wlKeys); ArrayResize(g_wlKeys, n + 1); g_wlKeys[n] = v; } }
   string sy[]; int ns = StringSplit(syms, ',', sy);
   CExt *keep[]; ArrayResize(keep, 0);
   for(int i = 0; i < ns && ArraySize(keep) < 20; i++)
   {
      string nm = sy[i]; StringTrimLeft(nm); StringTrimRight(nm);
      if(nm == "" || nm == _Symbol) continue;
      if(!SymbolSelect(nm, true)) continue;
      CExt *e = NULL;
      for(int j = 0; j < ArraySize(g_ext); j++) if(g_ext[j] != NULL && g_ext[j].name == nm) { e = g_ext[j]; g_ext[j] = NULL; break; }
      if(e == NULL) { e = new CExt; e.name = nm; BackfillExt(e); }
      int n = ArraySize(keep); ArrayResize(keep, n + 1); keep[n] = e;
   }
   for(int j = 0; j < ArraySize(g_ext); j++) if(g_ext[j] != NULL && CheckPointer(g_ext[j]) == POINTER_DYNAMIC) delete g_ext[j];
   ArrayResize(g_ext, ArraySize(keep));
   for(int i = 0; i < ArraySize(keep); i++) g_ext[i] = keep[i];
}

void SaveWl(const string syms, const string keys)
{
   int h = FileOpen(Fx("wl.txt"), FILE_WRITE | FILE_TXT | FILE_ANSI | FILE_COMMON);
   if(h == INVALID_HANDLE) return;
   FileWriteString(h, syms + "\n" + keys + "\n");
   FileClose(h);
   LoadWl();
}

ENUM_TIMEFRAMES KeyToTf(const int key)
{
   if(key == 1) return PERIOD_M1;
   if(key == 3) return PERIOD_M3;
   if(key == 5) return PERIOD_M5;
   if(key == 15) return PERIOD_M15;
   if(key == 60) return PERIOD_H1;
   if(key == 240) return PERIOD_H4;
   if(key == 1440) return PERIOD_D1;
   return PERIOD_CURRENT;
}

string ExtLines()
{
   string s = "";
   for(int q = 0; q < ArraySize(g_ext); q++)
   {
      CExt *e = g_ext[q];
      if(e == NULL) continue;
      string n = e.name;
      int dg = (int)SymbolInfoInteger(n, SYMBOL_DIGITS);
      s += "XSYM|" + n + "|" + DoubleToString(SymbolInfoDouble(n, SYMBOL_BID), dg) + "|" + DoubleToString(SymbolInfoDouble(n, SYMBOL_ASK), dg) + "|" +
           (string)SymbolInfoInteger(n, SYMBOL_SPREAD) + "|" + DoubleToString(SymbolInfoDouble(n, SYMBOL_TRADE_TICK_SIZE), 8) + "|" + DoubleToString(SymbolInfoDouble(n, SYMBOL_TRADE_TICK_VALUE), 8) + "|" +
           DoubleToString(SymbolInfoDouble(n, SYMBOL_VOLUME_MIN), 4) + "|" + DoubleToString(SymbolInfoDouble(n, SYMBOL_VOLUME_MAX), 4) + "|" + DoubleToString(SymbolInfoDouble(n, SYMBOL_VOLUME_STEP), 4) + "|" +
           DoubleToString(SymbolInfoDouble(n, SYMBOL_POINT), 8) + "\n";
      for(int k = 0; k < ArraySize(g_wlKeys); k++)
      {
         int key = g_wlKeys[k];
         if(key == 10010) { s += SecLinesX(e.s0, n, key, g_secTf[0], dg); continue; }
         if(key == 10015) { s += SecLinesX(e.s1, n, key, g_secTf[1], dg); continue; }
         if(key == 10030) { s += SecLinesX(e.s2, n, key, g_secTf[2], dg); continue; }
         if(key == 10005) { s += SecLinesX(e.s5, n, key, 5, dg); continue; }
         ENUM_TIMEFRAMES tf = KeyToTf(key);
         if(tf == PERIOD_CURRENT) continue;
         MqlRates r[];
         ArraySetAsSeries(r, false);
         int got = CopyRates(n, tf, 1, InpBars, r);
         for(int i = 0; i < got; i++)
            s += "XBARS|" + n + "|" + (string)key + "|" + (string)(long)r[i].time + "|" + DoubleToString(r[i].open, dg) + "|" + DoubleToString(r[i].high, dg) + "|" + DoubleToString(r[i].low, dg) + "|" + DoubleToString(r[i].close, dg) + "|" + (string)r[i].tick_volume + "\n";
      }
   }
   return s;
}

string SecLines(SecBar &arr[], const int key, const int sec)
{
   string s = "";
   long curBar = ((long)TimeCurrent() / sec) * sec;
   int n = ArraySize(arr);
   int start = n - InpBars - 1; if(start < 0) start = 0;
   for(int i = start; i < n; i++)
   {
      if(arr[i].t >= curBar) continue;                         // the candle that is still forming is not sent
)PGEA"
R"PGEA(      s += "BARS|" + (string)key + "|" + (string)arr[i].t + "|" + D(arr[i].o, _Digits) + "|" + D(arr[i].h, _Digits) + "|" + D(arr[i].l, _Digits) + "|" + D(arr[i].c, _Digits) + "\n";
   }
   return s;
}

void LoadDay()
{
   g_dayKey = DayKey();
   if(GlobalVariableCheck("PGB_DAYKEY") && (long)GlobalVariableGet("PGB_DAYKEY") == g_dayKey)
   {
      g_dayStart = GlobalVariableGet("PGB_DAYEQ");
      g_dayHalt  = GlobalVariableGet("PGB_HALT") > 0.5;
   }
   else
   {
      g_dayStart = AccountInfoDouble(ACCOUNT_EQUITY);
      g_dayHalt  = false;
      GlobalVariableSet("PGB_DAYKEY", (double)g_dayKey);
      GlobalVariableSet("PGB_DAYEQ", g_dayStart);
      GlobalVariableSet("PGB_HALT", 0.0);
   }
}

int OwnCount()
{
   int n = 0;
   for(int i = PositionsTotal() - 1; i >= 0; i--)
   {
      ulong t = PositionGetTicket(i);
      if(t == 0) continue;
      if(PositionGetInteger(POSITION_MAGIC) == InpMagic) n++;
   }
   return n;
}

// closes this bot's trades (everyMagic = false) or every trade on the account (everyMagic = true)
int CloseAll(const bool everyMagic)
{
   int closed = 0;
   for(int i = PositionsTotal() - 1; i >= 0; i--)
   {
      ulong t = PositionGetTicket(i);
      if(t == 0) continue;
      if(!everyMagic && PositionGetInteger(POSITION_MAGIC) != InpMagic) continue;
      if(g_trade.PositionClose(t)) closed++;
   }
   return closed;
}

void CheckDay()
{
   if(DayKey() != g_dayKey) LoadDay();
   double eq = AccountInfoDouble(ACCOUNT_EQUITY);
   if(!g_dayHalt && g_dayLoss > 0.0 && g_dayStart > 0.0 && (g_dayStart - eq) / g_dayStart * 100.0 >= g_dayLoss)
   {
      g_dayHalt = true;
      GlobalVariableSet("PGB_HALT", 1.0);
      CloseAll(false);
      Print("PoneglyphBridge: daily loss limit reached, trades closed and trading stopped for today.");
   }
}

bool LiveAllowed()
{
   ENUM_ACCOUNT_TRADE_MODE m = (ENUM_ACCOUNT_TRADE_MODE)AccountInfoInteger(ACCOUNT_TRADE_MODE);
   if(m == ACCOUNT_TRADE_MODE_REAL) return g_allowReal;
   return true;
}

string ModeName()
{
   ENUM_ACCOUNT_TRADE_MODE m = (ENUM_ACCOUNT_TRADE_MODE)AccountInfoInteger(ACCOUNT_TRADE_MODE);
   if(m == ACCOUNT_TRADE_MODE_REAL) return "REAL";
   if(m == ACCOUNT_TRADE_MODE_CONTEST) return "CONTEST";
   return "DEMO";
}


// MetaTrader 5 has its own economic calendar. Times are sent as UTC so Poneglyph can compare them with its clock.
void BuildNews()
{
   if(!InpSendNews) { g_newsCache = ""; return; }
   if(g_newsAt != 0 && TimeCurrent() - g_newsAt < 10) return;     // refreshed every 10 seconds so a released figure reaches Poneglyph quickly
   g_newsAt = TimeCurrent();
   g_newsCache = "";
   long off = (long)(TimeTradeServer() - TimeGMT());
   off = ((off + 450) / 900) * 900;
   string cur[2];
   cur[0] = SymbolInfoString(_Symbol, SYMBOL_CURRENCY_BASE);
   cur[1] = SymbolInfoString(_Symbol, SYMBOL_CURRENCY_PROFIT);
   for(int c = 0; c < 2; c++)
   {
      if(c == 1 && cur[1] == cur[0]) break;
      if(StringLen(cur[c]) != 3) continue;
      MqlCalendarValue v[];
      int n = CalendarValueHistory(v, TimeTradeServer() - 3 * 3600, TimeTradeServer() + 36 * 3600, NULL, cur[c]);
      if(n <= 0) continue;
      for(int i = 0; i < n && i < 80; i++)
      {
         MqlCalendarEvent ev;
         if(!CalendarEventById(v[i].event_id, ev)) continue;
         if(ev.importance == CALENDAR_IMPORTANCE_NONE) continue;
         int imp = 0;
         if(ev.importance == CALENDAR_IMPORTANCE_HIGH) imp = 2;
         else if(ev.importance == CALENDAR_IMPORTANCE_MODERATE) imp = 1;
         string nm = ev.name;
         StringReplace(nm, "|", "/");
         string fc = v[i].HasForecastValue() ? DoubleToString(v[i].GetForecastValue(), 3) : "";
         string pv = v[i].HasPreviousValue() ? DoubleToString(v[i].GetPreviousValue(), 3) : "";
         string ac = v[i].HasActualValue() ? DoubleToString(v[i].GetActualValue(), 3) : "";
         g_newsCache += "NEWS|" + (string)((long)v[i].time - off) + "|" + cur[c] + "|" + (string)imp + "|" + nm + "|" + fc + "|" + pv + "|" + ac + "\n";
      }
   }
}

// One POS line per open trade.
string PosLines()
{
   string s = "";
   for(int i = 0; i < PositionsTotal(); i++)
   {
      ulong t = PositionGetTicket(i);
      if(t == 0) continue;
      string c = PositionGetString(POSITION_COMMENT);
      StringReplace(c, "|", "-");
      int pd = (int)SymbolInfoInteger(PositionGetString(POSITION_SYMBOL), SYMBOL_DIGITS);
      s += "POS|" + (string)t + "|" + (string)PositionGetInteger(POSITION_TYPE) + "|" + D(PositionGetDouble(POSITION_VOLUME), 2) + "|" +
           D(PositionGetDouble(POSITION_PRICE_OPEN), pd) + "|" + D(PositionGetDouble(POSITION_SL), pd) + "|" + D(PositionGetDouble(POSITION_TP), pd) + "|" +
           D(PositionGetDouble(POSITION_PROFIT) + PositionGetDouble(POSITION_SWAP), 2) + "|" + (string)PositionGetInteger(POSITION_MAGIC) + "|" +
           PositionGetString(POSITION_SYMBOL) + "|" + c + "\n";
   }
   return s;
}

void WriteState()
{
   string s = "V=1\n";
   s += "T=" + (string)(long)TimeCurrent() + "\n";
   s += "MODE=" + ModeName() + "\n";
   s += "SYMBOL=" + _Symbol + "\n";
   s += "EQUITY=" + D(AccountInfoDouble(ACCOUNT_EQUITY), 2) + "\n";
   s += "BALANCE=" + D(AccountInfoDouble(ACCOUNT_BALANCE), 2) + "\n";
   s += "MARGIN=" + D(AccountInfoDouble(ACCOUNT_MARGIN), 2) + "\n";
   s += "FREEMARGIN=" + D(AccountInfoDouble(ACCOUNT_MARGIN_FREE), 2) + "\n";
   s += "MARGINLEVEL=" + D(AccountInfoDouble(ACCOUNT_MARGIN_LEVEL), 2) + "\n";
   s += "LOGIN=" + (string)AccountInfoInteger(ACCOUNT_LOGIN) + "\n";
   s += "SERVER=" + AccountInfoString(ACCOUNT_SERVER) + "\n";
   s += "EAVER=1.97\n";
   string syms = "";
   int ns = SymbolsTotal(true);
   for(int q = 0; q < ns && q < 150; q++) syms += (q > 0 ? "," : "") + SymbolName(q, true);
   s += "SYMS=" + syms + "\n";
   s += "BID=" + D(SymbolInfoDouble(_Symbol, SYMBOL_BID), _Digits) + "\n";
   s += "ASK=" + D(SymbolInfoDouble(_Symbol, SYMBOL_ASK), _Digits) + "\n";
   s += "SPREAD=" + (string)SymbolInfoInteger(_Symbol, SYMBOL_SPREAD) + "\n";
   s += "TICKSIZE=" + D(SymbolInfoDouble(_Symbol, SYMBOL_TRADE_TICK_SIZE), 8) + "\n";
   s += "TICKVALUE=" + D(SymbolInfoDouble(_Symbol, SYMBOL_TRADE_TICK_VALUE), 8) + "\n";
   s += "VOLMIN=" + D(SymbolInfoDouble(_Symbol, SYMBOL_VOLUME_MIN), 4) + "\n";
   s += "VOLMAX=" + D(SymbolInfoDouble(_Symbol, SYMBOL_VOLUME_MAX), 4) + "\n";
   s += "VOLSTEP=" + D(SymbolInfoDouble(_Symbol, SYMBOL_VOLUME_STEP), 4) + "\n";
   s += "POINT=" + D(SymbolInfoDouble(_Symbol, SYMBOL_POINT), 8) + "\n";
   s += "LIVEOK=" + (LiveAllowed() ? "1" : "0") + "\n";
   s += "DAYHALT=" + (g_dayHalt ? "1" : "0") + "\n";
   s += "ALGO=" + ((TerminalInfoInteger(TERMINAL_TRADE_ALLOWED) && MQLInfoInteger(MQL_TRADE_ALLOWED)) ? "1" : "0") + "\n";
   s += PosLines();
   s += g_trlText;
   s += SurgeLines();
   s += "HOLDRULE=" + (g_hold ? "1" : "0") + "\n";
   s += "TRAILRULE=" + (g_trail ? "1" : "0") + "\n";
   s += "RUNRULE=" + (g_run ? "1" : "0") + "\n";
   for(int i = 0; i < ArraySize(g_closed); i++) s += g_closed[i] + "\n";
   ENUM_TIMEFRAMES tfs[7] = { PERIOD_M1, PERIOD_M3, PERIOD_M5, PERIOD_M15, PERIOD_H1, PERIOD_H4, PERIOD_D1 };
   int tfMin[7] = { 1, 3, 5, 15, 60, 240, 1440 };
   for(int k = 0; k < 7; k++)
   {
      MqlRates r[];
      ArraySetAsSeries(r, false);
      int got = CopyRates(_Symbol, tfs[k], 1, InpBars, r);      // closed candles only, oldest first
      for(int i = 0; i < got; i++)
         s += "BARS|" + (string)tfMin[k] + "|" + (string)(long)r[i].time + "|" + D(r[i].open, _Digits) + "|" + D(r[i].high, _Digits) + "|" + D(r[i].low, _Digits) + "|" + D(r[i].close, _Digits) + "|" + (string)r[i].tick_volume + "\n";
   }
   s += SecLines(g_sec0, 10010, g_secTf[0]);
   s += SecLines(g_sec1, 10015, g_secTf[1]);
   s += SecLines(g_sec2, 10030, g_secTf[2]);
   s += SecLines(g_sec5, 10005, 5);
   s += ExtLines();
   BuildNews();
   s += g_newsCache;

   string tmp = Fx("state.tmp");
   int h = FileOpen(tmp, FILE_WRITE | FILE_TXT | FILE_ANSI | FILE_COMMON);
   if(h == INVALID_HANDLE) return;
   FileWriteString(h, s);
   FileClose(h);
   FileMove(tmp, FILE_COMMON, Fx("state.txt"), FILE_REWRITE | FILE_COMMON);
}

void Ack(const long id, const string result, const string text)
{
   int h = FileOpen(Fx("ack.txt"), FILE_WRITE | FILE_TXT | FILE_ANSI | FILE_COMMON);
   if(h == INVALID_HANDLE) return;
   FileWriteString(h, (string)id + "|" + result + "|" + text + "\n");
   FileClose(h);
}

string DoOpen(string &p[])
{
   if(g_dayHalt) return "ERR|daily loss limit reached";
   if(!LiveAllowed()) return "ERR|real account not allowed: confirm it inside Poneglyph or set InpAllowReal to true";
   if(g_maxOpen > 0 && OwnCount() >= g_maxOpen) return "ERR|too many open trades";
   if(ArraySize(p) < 6) return "ERR|bad command";
   bool buy = (p[2] == "BUY");
   double lots = StringToDouble(p[3]);
   double sl = StringToDouble(p[4]);
   double tp = StringToDouble(p[5]);
   string cm = ArraySize(p) > 6 ? p[6] : "PG";
   string sym = (ArraySize(p) > 7 && StringLen(p[7]) > 0) ? p[7] : _Symbol;
   if(!SymbolSelect(sym, true)) return "ERR|symbol " + sym + " is not available";
   int dg = (int)SymbolInfoInteger(sym, SYMBOL_DIGITS);
   if(InpRequireSL && sl <= 0.0) return "ERR|a stop loss is required";
   double step = SymbolInfoDouble(sym, SYMBOL_VOLUME_STEP);
   double vmin = SymbolInfoDouble(sym, SYMBOL_VOLUME_MIN);
   double vmax = SymbolInfoDouble(sym, SYMBOL_VOLUME_MAX);
   if(g_maxLot > 0.0 && lots > g_maxLot) lots = g_maxLot;
   if(lots > vmax) lots = vmax;
   if(step > 0.0) lots = MathFloor(lots / step + 0.000000001) * step;
   if(lots < vmin) return "ERR|lot is below the broker minimum";
   double ask = SymbolInfoDouble(sym, SYMBOL_ASK), bid = SymbolInfoDouble(sym, SYMBOL_BID);
   if(sl > 0.0 && buy && sl >= bid) return "ERR|stop loss is on the wrong side";
   if(sl > 0.0 && !buy && sl <= ask) return "ERR|stop loss is on the wrong side";
   sl = (sl > 0.0) ? NormalizeDouble(sl, dg) : 0.0;
   tp = (tp > 0.0) ? NormalizeDouble(tp, dg) : 0.0;
   bool ok = buy ? g_trade.Buy(lots, sym, 0.0, sl, tp, cm) : g_trade.Sell(lots, sym, 0.0, sl, tp, cm);
   if(ok) return "OK|opened " + (string)lots + " " + sym;
   return "ERR|" + (string)g_trade.ResultRetcode() + " " + g_trade.ResultRetcodeDescription();
}

void PollCommands()
{
   int h = FileOpen(Fx("cmd.txt"), FILE_READ | FILE_TXT | FILE_ANSI | FILE_COMMON | FILE_SHARE_READ | FILE_SHARE_WRITE);
   if(h == INVALID_HANDLE) return;
   string lines[];
   while(!FileIsEnding(h))
   {
      string ln = FileReadString(h);
      if(StringLen(ln) < 3) continue;
      int n = ArraySize(lines);
      ArrayResize(lines, n + 1);
      lines[n] = ln;
   }
   FileClose(h);
   for(int i = 0; i < ArraySize(lines); i++)
   {
      string p[];
      int cnt = StringSplit(lines[i], '|', p);
      if(cnt < 2) continue;
      long id = (long)StringToInteger(p[0]);
      if(id <= g_lastCmd) continue;
      g_lastCmd = id;
      GlobalVariableSet("PGB_LASTCMD", (double)id);
      string act = p[1];
)PGEA"
R"PGEA(      string res = "ERR|unknown command";
      if(act == "OPEN") res = DoOpen(p);
      else if(act == "CLOSEALL") res = "OK|closed " + (string)CloseAll(false);
      else if(act == "CLOSEEVERY") res = "OK|closed " + (string)CloseAll(true);
      else if(act == "CLOSE" && cnt >= 3)
      {
         ulong t = (ulong)StringToInteger(p[2]);
         res = g_trade.PositionClose(t) ? "OK|closed" : "ERR|" + g_trade.ResultRetcodeDescription();
      }
      else if(act == "MODSL" && cnt >= 4)
      {
         // MODSL|ticket|newStop   Poneglyph stepping in: the stop loss may only move toward the price, never away
         ulong t = (ulong)StringToInteger(p[2]);
         double nsl = StringToDouble(p[3]);
         if(!PositionSelectByTicket(t) || PositionGetInteger(POSITION_MAGIC) != InpMagic) res = "ERR|no such bot trade";
         else
         {
            bool buy = (PositionGetInteger(POSITION_TYPE) == POSITION_TYPE_BUY);
            double cur = PositionGetDouble(POSITION_SL);
            bool better = (cur <= 0.0) ? true : (buy ? nsl > cur : nsl < cur);
            if(!better) res = "ERR|stop is already at least as close";
            else res = g_trade.PositionModify(t, nsl, PositionGetDouble(POSITION_TP)) ? "OK|stop moved" : "ERR|" + g_trade.ResultRetcodeDescription();
         }
      }
      else if(act == "PING") res = "OK|alive";
      else if(act == "WL")
      {
         // WL|sym1,sym2,...|key1,key2,...   the other symbols to scan and the candle sizes to send for them
         SaveWl(cnt > 2 ? p[2] : "", cnt > 3 ? p[3] : "");
         res = "OK|symbols updated";
      }
      else if(act == "CFG" && cnt >= 6)
      {
         // CFG|maxLot|maxOpen|dailyLossPct|allowReal   (0 = no limit; a value below 0 keeps the current one)
         double v1 = StringToDouble(p[2]); double v2 = StringToDouble(p[3]); double v3 = StringToDouble(p[4]); double v4 = StringToDouble(p[5]);
         if(v1 >= 0.0){ g_maxLot = v1; GlobalVariableSet("PGB_MAXLOT", v1); }
         if(v2 >= 0.0){ g_maxOpen = (int)v2; GlobalVariableSet("PGB_MAXOPEN", v2); }
         if(v3 >= 0.0){ g_dayLoss = v3; GlobalVariableSet("PGB_DAYLOSS", v3); }
         if(v4 >= 0.0) g_allowReal = (v4 > 0.5) || InpAllowReal;
         if(cnt >= 7){ double v5 = StringToDouble(p[6]); if(v5 >= 0.0){ g_hold = (v5 > 0.5); GlobalVariableSet("PGB_HOLD", v5); } }
         if(cnt >= 8){ double v6 = StringToDouble(p[7]); if(v6 >= 0.0){ g_trail = (v6 > 0.5); GlobalVariableSet("PGB_TRAIL", v6); } }
         if(cnt >= 9){ double v7 = StringToDouble(p[8]); if(v7 >= 0.0){ g_run = (v7 > 0.5); GlobalVariableSet("PGB_LETRUN", v7); } }
         res = "OK|limits updated";
      }
      string parts[];
      StringSplit(res, '|', parts);
      Ack(id, parts[0], ArraySize(parts) > 1 ? parts[1] : "");
   }
}

long OpeningMagic(const ulong positionId, string &comment)
{
   comment = "";
   if(!HistorySelectByPosition(positionId)) return 0;
   for(int i = 0; i < HistoryDealsTotal(); i++)
   {
      ulong d = HistoryDealGetTicket(i);
      if(d == 0) continue;
      if((ENUM_DEAL_ENTRY)HistoryDealGetInteger(d, DEAL_ENTRY) == DEAL_ENTRY_IN)
      {
         comment = HistoryDealGetString(d, DEAL_COMMENT);
         StringReplace(comment, "|", "-");
         return HistoryDealGetInteger(d, DEAL_MAGIC);
      }
   }
   return 0;
}

void OnTradeTransaction(const MqlTradeTransaction &trans, const MqlTradeRequest &request, const MqlTradeResult &result)
{
   if(trans.type != TRADE_TRANSACTION_DEAL_ADD) return;
   ulong d = trans.deal;
   if(!HistoryDealSelect(d)) return;
   ENUM_DEAL_ENTRY en = (ENUM_DEAL_ENTRY)HistoryDealGetInteger(d, DEAL_ENTRY);
   if(en != DEAL_ENTRY_OUT && en != DEAL_ENTRY_OUT_BY) return;
   ENUM_DEAL_REASON rs = (ENUM_DEAL_REASON)HistoryDealGetInteger(d, DEAL_REASON);
   string why = "OTHER";
   if(rs == DEAL_REASON_CLIENT || rs == DEAL_REASON_MOBILE || rs == DEAL_REASON_WEB) why = "MANUAL";
   else if(rs == DEAL_REASON_SL) why = "SL";
   else if(rs == DEAL_REASON_TP) why = "TP";
   else if(rs == DEAL_REASON_EXPERT) why = "EXPERT";
   else if(rs == DEAL_REASON_SO) why = "STOPOUT";
   double profit = HistoryDealGetDouble(d, DEAL_PROFIT) + HistoryDealGetDouble(d, DEAL_SWAP) + HistoryDealGetDouble(d, DEAL_COMMISSION);
   ulong pid = (ulong)HistoryDealGetInteger(d, DEAL_POSITION_ID);
   long when = (long)HistoryDealGetInteger(d, DEAL_TIME);
   string cm;
   long magic = OpeningMagic(pid, cm);
   string line = "CLS|" + (string)d + "|" + why + "|" + D(profit, 2) + "|" + (string)when + "|" + (string)magic + "|" + cm + "|" + HistoryDealGetString(d, DEAL_SYMBOL);
   int n = ArraySize(g_closed);
   if(n >= 30)
   {
      for(int i = 1; i < n; i++) g_closed[i - 1] = g_closed[i];
      n--;
   }
   ArrayResize(g_closed, n + 1);
   g_closed[n] = line;
}

// Holding time per candle size, in seconds. The candle size is the last number of the trade comment, for example PG-B-01-3-10005.
int HoldSecs(const int key)
{
   switch(key)
   {
      case 10005: return 10;
      case 10010: return 15;
      case 10015: return 20;
      case 10030: return 35;
      case 1:     return 300;
      case 3:     return 300;
      case 5:     return 300;
      case 15:    return 900;
      case 60:    return 3600;
      case 240:   return 14400;
      case 1440:  return 86400;
   }
   return 0;
}

// One pip per symbol. Poneglyph (TrPipSize) uses the same table.
double PipSize(const string sym)
{
   string u = sym;
   StringToUpper(u);
   if(StringFind(u, "XAU") >= 0 || StringFind(u, "GOLD") >= 0) return 0.10;
   if(StringFind(u, "XAG") >= 0 || StringFind(u, "SILVER") >= 0) return 0.01;
   if(StringFind(u, "BTC") >= 0) return 10.0;
   if(StringFind(u, "ETH") >= 0) return 1.0;
   if(StringFind(u, "OIL") >= 0 || StringFind(u, "WTI") >= 0 || StringFind(u, "BRENT") >= 0) return 0.01;
   string idx[15] = { "US30", "US500", "USTEC", "US100", "US2000", "NAS100", "SPX500", "DE30", "DE40", "UK100", "JP225", "HK50", "AUS200", "FR40", "STOXX50" };
   for(int i = 0; i < 15; i++) if(StringFind(u, idx[i]) == 0) return 1.0;
   string cur = "USD EUR GBP JPY CHF AUD NZD CAD SGD HKD NOK SEK DKK PLN ZAR MXN TRY CNH HUF CZK THB";
   if(StringLen(u) >= 6 && StringFind(cur, StringSubstr(u, 0, 3)) >= 0 && StringFind(cur, StringSubstr(u, 3, 3)) >= 0) return StringSubstr(u, 3, 3) == "JPY" ? 0.01 : 0.0001;
   return 10.0 * SymbolInfoDouble(sym, SYMBOL_POINT);
}

// Trailing step in pips: 3 on 5, 10 and 15 second candles, 5 on every other candle size.
double StepPips(const int key){ return (key == 10005 || key == 10010 || key == 10015) ? 3.0 : 5.0; }

// Step trailing stop, active from the start of every trade: at +1 step of profit the stop locks +1 step, at +2 steps +2 steps, and so on.
// The stop only moves toward the price. If the broker's minimum distance does not allow the exact level yet, it sits as close as allowed.
// Returns "" when there is nothing to do, "MOVED", or the broker's reason when the move was refused.
string StepTrail(const ulong t, const string sym, const bool buy, const double open, const double sl, const double tp, const double step)
{
   double pt = SymbolInfoDouble(sym, SYMBOL_POINT);
   int dg = (int)SymbolInfoInteger(sym, SYMBOL_DIGITS);
   double bid = SymbolInfoDouble(sym, SYMBOL_BID), ask = SymbolInfoDouble(sym, SYMBOL_ASK);
   double price = buy ? bid : ask;
   double d = buy ? price - open : open - price;
   if(step <= 0.0 || d <= 0.0) return "";
   int n = (int)MathFloor(d / step + 1e-7);
   if(n < 1) return "";
   double minDist = MathMax((double)SymbolInfoInteger(sym, SYMBOL_TRADE_STOPS_LEVEL) * pt, ask - bid) * 1.2;
   double off = MathMin((double)n * step, d - minDist);
   if(off <= 0.0) return "";
   double cand = NormalizeDouble(buy ? open + off : open - off, dg);
   if(buy){ if(sl > 0.0 && cand <= sl + 0.1 * step) return ""; }
   else   { if(sl > 0.0 && cand >= sl - 0.1 * step) return ""; }
   if(g_trade.PositionModify(t, cand, tp)){ Print("PoneglyphBridge: trade ", t, " trailing stop moved to ", DoubleToString(cand, dg), " (locked +", DoubleToString(off / PipSize(sym), 1), " pips)."); return "MOVED"; }
   uint rc = g_trade.ResultRetcode();
   if(rc == TRADE_RETCODE_NO_CHANGES) return "";
   return "the broker refused the trailing step (" + (string)rc + " " + g_trade.ResultRetcodeDescription() + ")";
}

string g_nT[];                // last refusal text per trade, so it is reported once and shown next to the trade
string g_nM[];
uint   g_lastMgr = 0;

string NoteGet(const ulong t)
{
   string k = (string)t;
   for(int i = 0; i < ArraySize(g_nT); i++) if(g_nT[i] == k) return g_nM[i];
   return "";
}

void NoteSet(const ulong t, const string m)
{
   string k = (string)t;
   for(int i = 0; i < ArraySize(g_nT); i++) if(g_nT[i] == k){ g_nM[i] = m; return; }
   if(m == "") return;
   int n = ArraySize(g_nT);
   if(n > 80){ ArrayResize(g_nT, 0); ArrayResize(g_nM, 0); n = 0; }
   ArrayResize(g_nT, n + 1); ArrayResize(g_nM, n + 1);
   g_nT[n] = k; g_nM[n] = m;
}

// Holding time rule and smart trailing stop are two separate switches (both on by default).
// The step trailing stop runs from the start of every trade. Holding rule on = once the holding time is over, a trade in profit is closed
// (or, with "let winners run", keeps running with a profit locked); a trade not in profit stays until the stop loss or until it turns profitable.
// Runs on every tick of the chart symbol and every second for all other symbols.
// Puts the stop where the trade keeps a profit: half of what it is making now, never less than one spread.
// "OK" = the stop already keeps a profit, "MOVED" = placed now, "" = the profit is still too small or the broker refused.
string RunLock(const ulong t, const string sym, const bool buy, const double open, const double sl, const double tp)
{
   if(buy && sl > open) return "OK";
   if(!buy && sl > 0.0 && sl < open) return "OK";
   double pt = SymbolInfoDouble(sym, SYMBOL_POINT);
   int dg = (int)SymbolInfoInteger(sym, SYMBOL_DIGITS);
   double bid = SymbolInfoDouble(sym, SYMBOL_BID), ask = SymbolInfoDouble(sym, SYMBOL_ASK);
   double d = buy ? bid - open : open - ask;
   double spr = ask - bid;
   double minDist = MathMax((double)SymbolInfoInteger(sym, SYMBOL_TRADE_STOPS_LEVEL) * pt, spr) * 1.2;
   double off = MathMax(0.5 * d, spr);
   if(off <= 0.0 || off > d - minDist) return "";
   double cand = NormalizeDouble(buy ? open + off : open - off, dg);
   if(buy && cand <= open) return "";
   if(!buy && cand >= open) return "";
   if(g_trade.PositionModify(t, cand, tp)){ Print("PoneglyphBridge: holding time over, trade ", t, " keeps running with a profit locked at ", DoubleToString(cand, dg), "."); return "MOVED"; }
   return "";
}

void ManageHold()
{
   uint nowMs = GetTickCount();
   if(nowMs - g_lastMgr < 200) return;
   g_lastMgr = nowMs;
   string txt = "";
   for(int i = PositionsTotal() - 1; i >= 0; i--)
   {
      ulong t = PositionGetTicket(i);
      if(t == 0) continue;
      if(PositionGetInteger(POSITION_MAGIC) != InpMagic) continue;
)PGEA"
R"PGEA(      string cm = PositionGetString(POSITION_COMMENT);
      int last = -1;
      int d = StringFind(cm, "-", 0);
      while(d >= 0){ last = d; d = StringFind(cm, "-", d + 1); }
      int key = (last < 0) ? 0 : (int)StringToInteger(StringSubstr(cm, last + 1));
      int hold = HoldSecs(key);
      string sym = PositionGetString(POSITION_SYMBOL);
      bool buy = (PositionGetInteger(POSITION_TYPE) == POSITION_TYPE_BUY);
      double open = PositionGetDouble(POSITION_PRICE_OPEN), sl = PositionGetDouble(POSITION_SL), tp = PositionGetDouble(POSITION_TP);
      double profit = PositionGetDouble(POSITION_PROFIT) + PositionGetDouble(POSITION_SWAP);
      long age = (long)(TimeCurrent() - (datetime)PositionGetInteger(POSITION_TIME));
      if(age < 0) age = 0;
      bool higher = (key == 5 || key == 15 || key == 60 || key == 240 || key == 1440);
      string state = "";
      long nextS = 0;
      string res = "";
      string gr = "PGB_RUN_" + (string)t;     // the trade was let run after its holding time
      string gw = "PGB_WAIT_" + (string)t;    // the trade was not in profit when its holding time ended
      bool running = GlobalVariableCheck(gr);
      if(hold > 0 && g_hold && age >= hold && !running && profit > 0.0 && g_run && g_trail && !GlobalVariableCheck(gw))
      {
         string lk = RunLock(t, sym, buy, open, sl, tp);
         if(lk != "")
         {
            running = true;
            GlobalVariableSet(gr, 1.0);
            if(lk == "MOVED")
            {
               res = "MOVED";
               if(PositionSelectByTicket(t)) sl = PositionGetDouble(POSITION_SL);
            }
         }
      }
      double step = StepPips(key) * PipSize(sym);
      if(hold > 0 && g_hold && age >= hold && !running)
      {
         // holding time is over: close at once, but only in profit; otherwise keep holding with the stop loss until it hits or the trade turns profitable
         if(profit > 0.0)
         {
            state = "EXIT";
            if(g_trade.PositionClose(t)){ res = "CLOSED"; Print("PoneglyphBridge: holding time over, trade ", t, " closed in profit."); }
            else res = "the broker refused the profit exit (" + (string)g_trade.ResultRetcode() + " " + g_trade.ResultRetcodeDescription() + ")";
         }
         else
         {
            GlobalVariableSet(gw, 1.0);
            state = "WAITPROFIT";
         }
      }
      else if(!g_trail) state = "OFF";
      else
      {
         if(profit > 0.0)
         {
            string moved = res;
            res = StepTrail(t, sym, buy, open, sl, tp, step);
            if(res == "") res = moved;
         }
         state = running ? "RUN" : ((hold > 0 && g_hold && age < hold) ? "HOLD" : "TRAIL");
         if(state == "HOLD") nextS = hold - age;
      }
      if(res == "MOVED" || res == "CLOSED") NoteSet(t, "");
      else if(res != ""){ if(NoteGet(t) != res) Print("PoneglyphBridge: trailing stop of trade ", t, ": ", res); NoteSet(t, res); }
      if(res == "MOVED") GlobalVariableSet("PGB_M_" + (string)t, (double)TimeCurrent());
      double pxn = buy ? SymbolInfoDouble(sym, SYMBOL_BID) : SymbolInfoDouble(sym, SYMBOL_ASK);
      double pip = PipSize(sym);
      double curPips = (pip > 0.0) ? (buy ? pxn - open : open - pxn) / pip : 0.0;
      double slNow = sl;
      if(res != "CLOSED" && PositionSelectByTicket(t)) slNow = PositionGetDouble(POSITION_SL);
      double lockPips = (pip > 0.0 && slNow > 0.0) ? (buy ? slNow - open : open - slNow) / pip : 0.0;
      string gm = "PGB_M_" + (string)t;
      long ago = GlobalVariableCheck(gm) ? (long)(TimeCurrent() - (datetime)GlobalVariableGet(gm)) : -1;
      string note = NoteGet(t);
      StringReplace(note, "|", "-");
      txt += "TRL|" + (string)t + "|" + state + "|" + (string)age + "|" + (string)hold + "|" + (string)nextS + "|" + (res == "MOVED" ? "moved" : (res == "CLOSED" ? "closed" : note)) + "|" + DoubleToString(curPips, 1) + "|" + DoubleToString(lockPips, 1) + "|" + DoubleToString(StepPips(key), 1) + "|" + (string)ago + "\n";
   }
   g_trlText = txt;
}

// ---- volume surge: tick volume of the last minute against the 20 minutes before it, and whether the price moved one way for three minutes
string SurgeLine(const string sym)
{
   long v[];
   double c[];
   if(CopyTickVolume(sym, PERIOD_M1, 0, 23, v) < 23) return "";
   if(CopyClose(sym, PERIOD_M1, 0, 6, c) < 6) return "";
   double avg = 0.0;
   for(int i = 1; i <= 20; i++) avg += (double)v[i];
   avg /= 20.0;
   if(avg <= 0.0) return "";
   double cur = (double)v[22];
   datetime t0 = (datetime)SeriesInfoInteger(sym, PERIOD_M1, SERIES_LASTBAR_DATE);
   long el = (long)(TimeCurrent() - t0);
   if(el >= 15) cur = cur * 60.0 / (double)el;
   double top = MathMax((double)v[21], cur);
   double ratio = top / avg;
   int dir = 0;
   if(c[5] > c[4] && c[4] > c[3] && c[3] > c[2]) dir = 1;
   else if(c[5] < c[4] && c[4] < c[3] && c[3] < c[2]) dir = -1;
   int active = (ratio >= 3.0 && dir != 0) ? 1 : 0;
   return "SURGE|" + sym + "|" + DoubleToString(ratio, 2) + "|" + (string)dir + "|" + (string)active + "\n";
}

string SurgeLines()
{
   string s = SurgeLine(_Symbol);
   for(int q = 0; q < ArraySize(g_ext); q++) if(g_ext[q] != NULL) s += SurgeLine(g_ext[q].name);
   return s;
}

int OnInit()
{
   FolderCreate(InpFolder, FILE_COMMON);
   g_trade.SetExpertMagicNumber(InpMagic);
   g_trade.SetDeviationInPoints(30);
   if(GlobalVariableCheck("PGB_LASTCMD")) g_lastCmd = (long)GlobalVariableGet("PGB_LASTCMD");
   LoadLimits();
   LoadDay();
   BackfillSec();
   GlobalVariablesDeleteAll("PGB_R_", TimeCurrent() - 7 * 86400);
   GlobalVariablesDeleteAll("PGB_T_", TimeCurrent() - 7 * 86400);
   GlobalVariablesDeleteAll("PGB_RUN_", TimeCurrent() - 7 * 86400);
   GlobalVariablesDeleteAll("PGB_WAIT_", TimeCurrent() - 7 * 86400);
   LoadWl();
   MathSrand((int)(GetTickCount() + (uint)(ChartID() % 100000)));
   g_token = (double)MathRand() * 32768.0 + (double)MathRand() + 1.0;
   GlobalVariableSet("PGB_OWNER", g_token);
   EventSetMillisecondTimer(200);
   Print("PoneglyphBridge 1.97 started. Mode ", ModeName(), ", max lot ", g_maxLot, ", max open ", g_maxOpen, ", daily loss limit ", g_dayLoss, " % (0 = no limit)");
   return INIT_SUCCEEDED;
}

void OnDeinit(const int reason)
{
   EventKillTimer();
   FreeExt();
}

// ---- chart look: the template Poneglyph installed is applied once to every chart that shows a symbol the bot trades (also charts opened later)
string   g_tplDone   = "";
bool     g_ownStyled = false;
datetime g_lastStyle = 0;

bool IsTradedSym(const string s)
{
   if(s == _Symbol) return true;
   for(int q = 0; q < ArraySize(g_ext); q++) if(g_ext[q] != NULL && g_ext[q].name == s) return true;
   return false;
}

// The chart this bridge runs on is styled property by property: applying a template here could unload the bridge itself.
void StyleChartProps(const long c)
{
   ChartSetInteger(c, CHART_MODE, CHART_CANDLES);
   ChartSetInteger(c, CHART_COLOR_BACKGROUND, 0);
   ChartSetInteger(c, CHART_COLOR_FOREGROUND, 16777215);
   ChartSetInteger(c, CHART_COLOR_GRID, 12632256);
   ChartSetInteger(c, CHART_COLOR_VOLUME, 16776960);
   ChartSetInteger(c, CHART_COLOR_CHART_UP, 3329330);
   ChartSetInteger(c, CHART_COLOR_CHART_DOWN, 255);
   ChartSetInteger(c, CHART_COLOR_CHART_LINE, 16777215);
   ChartSetInteger(c, CHART_COLOR_CANDLE_BULL, 3329330);
   ChartSetInteger(c, CHART_COLOR_CANDLE_BEAR, 255);
   ChartSetInteger(c, CHART_COLOR_BID, 65535);
   ChartSetInteger(c, CHART_COLOR_ASK, 65535);
   ChartSetInteger(c, CHART_COLOR_LAST, 65535);
   ChartSetInteger(c, CHART_COLOR_STOP_LEVEL, 17919);
   ChartSetInteger(c, CHART_SHOW_GRID, false);
   ChartSetInteger(c, CHART_SHOW_BID_LINE, true);
   ChartSetInteger(c, CHART_SHOW_ASK_LINE, true);
   ChartSetInteger(c, CHART_SHOW_LAST_LINE, false);
   ChartSetInteger(c, CHART_SHOW_TRADE_LEVELS, true);
   ChartSetInteger(c, CHART_SHIFT, true);
   bool have = false;
   int n = ChartIndicatorsTotal(c, 0);
   for(int i = 0; i < n; i++) if(StringFind(ChartIndicatorName(c, 0, i), "AMA") >= 0) have = true;
   if(!have)
   {
      int h = iAMA(ChartSymbol(c), (ENUM_TIMEFRAMES)ChartPeriod(c), 10, 2, 30, 0, PRICE_CLOSE);
      if(h != INVALID_HANDLE) ChartIndicatorAdd(c, 0, h);
   }
   ChartRedraw(c);
}

void StyleCharts()
{
   if(!InpStyleCharts) return;
   datetime now = TimeLocal();
   if(now - g_lastStyle < 5) return;
   g_lastStyle = now;
   if(!g_ownStyled){ g_ownStyled = true; StyleChartProps(ChartID()); }
   long own = ChartID();
   for(long c = ChartFirst(); c >= 0; c = ChartNext(c))
   {
      if(c == own) continue;
      string key = ";" + (string)c + ";";
      if(StringFind(g_tplDone, key) >= 0) continue;
      g_tplDone += key;
      // A chart with its own expert is styled by settings only, so the template never removes that expert.
      if(ChartGetString(c, CHART_EXPERT_NAME) != "") { StyleChartProps(c); continue; }
      if(!ChartApplyTemplate(c, "VenomXTrading.tpl")) Print("PoneglyphBridge: the chart template could not be applied to ", ChartSymbol(c), " (error ", GetLastError(), ")");
   }
}

// Higher-timeframe candles (15m to 1 week) for the support / resistance guard, written to htf.txt every 20 seconds.
string HtfLines(const string sym)
{
   ENUM_TIMEFRAMES tfs[8] = { PERIOD_M15, PERIOD_M30, PERIOD_H1, PERIOD_H2, PERIOD_H3, PERIOD_H4, PERIOD_D1, PERIOD_W1 };
   int keys[8] = { 15, 30, 60, 120, 180, 240, 1440, 9999 };
   int dg = (int)SymbolInfoInteger(sym, SYMBOL_DIGITS);
   string s = "";
   for(int k = 0; k < 8; k++)
   {
      MqlRates r[];
      ArraySetAsSeries(r, false);
      int got = CopyRates(sym, tfs[k], 1, 160, r);
      for(int i = 0; i < got; i++)
         s += "HTF|" + sym + "|" + (string)keys[k] + "|" + (string)(long)r[i].time + "|" + DoubleToString(r[i].open, dg) + "|" + DoubleToString(r[i].high, dg) + "|" + DoubleToString(r[i].low, dg) + "|" + DoubleToString(r[i].close, dg) + "|" + (string)r[i].tick_volume + "\n";
   }
   return s;
}

void WriteHtf()
{
   static datetime last = 0;
   if(TimeLocal() - last < 20) return;
   last = TimeLocal();
   string s = HtfLines(_Symbol);
   for(int q = 0; q < ArraySize(g_ext); q++)
   {
      CExt *e = g_ext[q];
      if(e == NULL) continue;
      if(e.name != _Symbol) s += HtfLines(e.name);
   }
   s += "END\n";
   int h = FileOpen(Fx("htf.tmp"), FILE_WRITE | FILE_TXT | FILE_ANSI | FILE_COMMON);
   if(h == INVALID_HANDLE) return;
   FileWriteString(h, s);
   FileClose(h);
   FileMove(Fx("htf.tmp"), FILE_COMMON, Fx("htf.txt"), FILE_REWRITE | FILE_COMMON);
}

// Small, fast file for Poneglyph, written five times a second: account figures, prices and open trades.
string PxLine(const string sym)
{
   int dg = (int)SymbolInfoInteger(sym, SYMBOL_DIGITS);
   return "PX|" + sym + "|" + DoubleToString(SymbolInfoDouble(sym, SYMBOL_BID), dg) + "|" + DoubleToString(SymbolInfoDouble(sym, SYMBOL_ASK), dg) + "|" + (string)dg + "\n";
}

void WriteLive()
{
   string s = "V=1\n";
   s += "T=" + (string)(long)TimeCurrent() + "\n";
)PGEA"
R"PGEA(   s += "SYMBOL=" + _Symbol + "\n";
   s += "EQUITY=" + D(AccountInfoDouble(ACCOUNT_EQUITY), 2) + "\n";
   s += "BALANCE=" + D(AccountInfoDouble(ACCOUNT_BALANCE), 2) + "\n";
   s += "MARGIN=" + D(AccountInfoDouble(ACCOUNT_MARGIN), 2) + "\n";
   s += "FREEMARGIN=" + D(AccountInfoDouble(ACCOUNT_MARGIN_FREE), 2) + "\n";
   s += "MARGINLEVEL=" + D(AccountInfoDouble(ACCOUNT_MARGIN_LEVEL), 2) + "\n";
   s += PxLine(_Symbol);
   for(int q = 0; q < ArraySize(g_ext); q++)
   {
      CExt *e = g_ext[q];
      if(e == NULL) continue;
      if(e.name != _Symbol) s += PxLine(e.name);
   }
   s += PosLines();
   s += g_trlText;
   s += "END\n";
   int h = FileOpen(Fx("live.tmp"), FILE_WRITE | FILE_TXT | FILE_ANSI | FILE_COMMON);
   if(h == INVALID_HANDLE) return;
   FileWriteString(h, s);
   FileClose(h);
   FileMove(Fx("live.tmp"), FILE_COMMON, Fx("live.txt"), FILE_REWRITE | FILE_COMMON);
}

void OnTimer()
{
   if(GlobalVariableCheck("PGB_OWNER") && GlobalVariableGet("PGB_OWNER") != g_token)
   {
      Print("PoneglyphBridge: a newer copy of the bridge is running on another chart, so this copy stops.");
      ExpertRemove();
      return;
   }
   // the timer runs every 200 ms: trade care, commands and the fast file each time, the heavy work once a second
   static uint lastSlow = 0;
   CheckDay();
   ManageHold();
   PollCommands();
   WriteLive();
   if(GetTickCount() - lastSlow < 950) return;
   lastSlow = GetTickCount();
   AddPrice((long)TimeCurrent(), SymbolInfoDouble(_Symbol, SYMBOL_BID));
   for(int q = 0; q < ArraySize(g_ext); q++) if(g_ext[q] != NULL) AddPriceX(g_ext[q], (long)TimeCurrent(), SymbolInfoDouble(g_ext[q].name, SYMBOL_BID));
   StyleCharts();
   WriteHtf();
   WriteState();
}

void OnTick()
{
   AddPrice((long)TimeCurrent(), SymbolInfoDouble(_Symbol, SYMBOL_BID));
   CheckDay();
   ManageHold();
}
)PGEA";

// ---- Trading panel (a side window). The bot's rules decide; MetaTrader 5 carries out the orders through the small bridge program (PoneglyphBridge).
//   Hard limits live in two places: here and inside the bridge, so they still hold if Poneglyph stops. Nothing here uses the Local AI.
static const long long kTrMagic=20261225;
static int g_trMajPct=65, g_trPerTf=1;   // majority rule: agreement needed in % (0 = off); most bot trades per symbol and timeframe
static int g_trGoldPct=60;   // gold strict mode: needed indicator agreement in %, 0 = off
static TrCfg TrCfgFor(const std::string& sym);
static TrCfg g_tc; static TrGuard g_tg; static TrState g_ts; static HWND g_trWnd=nullptr; static bool g_trConn=false, g_trSeenInit=false, g_trRealOk=false, g_trFixedOn=false, g_trHaltSeen=false;
// The Qt Trading view ships in the "Trading" folder beside Poneglyph.exe and sits INSIDE this window, right of the
// sidebar. The classic panel stays hidden and does the work.
static HWND TrQtWnd(){ return g_hwnd?FindWindowExW(g_hwnd,nullptr,nullptr,L"Poneglyph Trading"):nullptr; }
static bool TrQtWndOpen(){ HWND q=TrQtWnd(); return q&&IsWindowVisible(q); }
static void TrQtHide(){ if(HWND q=TrQtWnd()) ShowWindow(q,SW_HIDE); }
static void TrQtPlace(){
    auto col=[](const wchar_t* k,COLORREF c){ SetPropW(g_hwnd,k,(HANDLE)(INT_PTR)(c+1)); };
    col(L"PgBg",T().bg); col(L"PgSide",T().sidebar); col(L"PgCtl",T().panelLo); col(L"PgAccent",T().accent); col(L"PgText",T().text); col(L"PgDim",T().dim); col(L"PgOnAccent",T().accentText);
    const int x=S(216), y=TB(); SetPropW(g_hwnd,L"PgX",(HANDLE)(INT_PTR)x); SetPropW(g_hwnd,L"PgY",(HANDLE)(INT_PTR)y);
    if(HWND q=TrQtWnd()){ RECT rc; GetClientRect(g_hwnd,&rc); SetWindowPos(q,HWND_TOP,x,y,rc.right-x,rc.bottom-y,SWP_NOACTIVATE|(IsWindowVisible(q)?0:SWP_NOZORDER)); } }
static bool TrOpenQt(){
    wchar_t me[MAX_PATH]={0}; if(!g_hwnd||!GetModuleFileNameW(nullptr,me,MAX_PATH)) return false; std::wstring dir(me); dir.erase(dir.find_last_of(L"\\/")+1); dir+=L"Trading";
    const std::wstring exe=dir+L"\\PoneglyphTrading.exe"; if(GetFileAttributesW(exe.c_str())==INVALID_FILE_ATTRIBUTES) return false;
    SetWindowLongPtrW(g_hwnd,GWL_STYLE,GetWindowLongPtrW(g_hwnd,GWL_STYLE)|WS_CLIPCHILDREN);
    EnumChildWindows(g_hwnd,[](HWND c,LPARAM)->BOOL{ if(GetParent(c)==g_hwnd) SetWindowLongPtrW(c,GWL_STYLE,GetWindowLongPtrW(c,GWL_STYLE)|WS_CLIPSIBLINGS); return TRUE; },0);
    TrQtPlace();
    if(HWND q=TrQtWnd()){ ShowWindow(q,SW_SHOW); SetWindowPos(q,HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE); return true; }
    static ULONGLONG last=0; if(GetTickCount64()-last<4000) return true; last=GetTickCount64();
    const std::wstring args=L"--host "+std::to_wstring((unsigned long long)(UINT_PTR)g_hwnd);
    return (INT_PTR)ShellExecuteW(nullptr,L"open",exe.c_str(),args.c_str(),dir.c_str(),SW_SHOWNORMAL)>32; }
static void TrShowSection(int t){ if(!g_trWnd) return; TrShowTab(t); if(TrOpenQt()) ShowWindow(g_trWnd,SW_HIDE); }
static double g_trFixedPick=0.01; static long long g_trCmdLast=0; static std::set<long long> g_trSeen; static std::string g_trWhy="not started yet", g_trAckRaw; static std::vector<std::string> g_trLog, g_trCmds; static int g_trClosedN=0;
static HWND g_trAcctLine=nullptr; static HWND g_trTabs[8]={}, g_trList=nullptr, g_trText[8]={}; struct TrCtl{ HWND h; int tab; bool full,tall; }; static std::vector<TrCtl> g_trCtl;   // every button with its tab and size
static std::string g_trShown[8]; static std::map<int,std::string> g_trTfWhy; static std::map<std::string,long long> g_trTfLast; static std::string g_trListSig;
struct TrOpt{ int id,tab; const char* label; std::vector<double> vals; std::function<double()> get; std::function<void(double)> set; int dec; const char* unit; bool hasNo=false; double noVal=0; };
static std::vector<TrOpt> g_trOpts;
static bool g_trFixConsent=false, g_trStartAfterFix=false, g_trAutoTrain=true, g_trHold=true, g_trTrail=true, g_trRun=true, g_trSurge=true, g_trQual=true; static std::string g_trLastSym;
static bool g_trManual=false, g_trResumeCard=false, g_trRemember=true, g_trKeepMin=true, g_trFocus=true;
struct TrPend{ int dir=0; int tf=0; std::string sym; TrSignal sg; ULONGLONG at=0; }; static TrPend g_trPending;
static std::string g_trScanText; static ULONGLONG g_trScanAt=0;
static std::vector<std::string> g_trAccts; static std::set<std::string> g_trWl;
static bool TrBotBusy(){ return g_trFocus&&g_tc.mode==1&&g_trConn; }   // focus mode: while the bot trades, background studying and syncing wait
static void TrMinMain(){ if(g_trKeepMin&&g_hwnd&&!IsIconic(g_hwnd)&&!TrQtWndOpen()) ShowWindow(g_hwnd,SW_MINIMIZE); }
static HWND g_hudWnd=nullptr; static bool g_hudOn=false, g_hudCollapsed=false, g_hudPin=true, g_hudModal=false; static int g_hudOpac=0, g_hudView=0, g_hudX=-32000, g_hudY=-32000;
static std::string g_hudSigSym; static ULONGLONG g_hudScanTick=0, g_hudSigTick=0, g_hudSigShown=0, g_hudModalAt=0, g_hudNoteTick=0; static int g_hudSigDir=0, g_hudSigTf=0, g_hudScore=-1; static std::string g_hudSigHint, g_hudNote; static long long g_trAgeMs=-1;
static bool TrCreatePanel(); static void HudShow(bool on); static void HudApply(); static void TrDdTexts();

static fs::path TrBridgeDir(){ wchar_t p[MAX_PATH]={0}; if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_APPDATA,nullptr,0,p))&&p[0]) return fs::path(p)/L"MetaQuotes"/L"Terminal"/L"Common"/L"Files"/L"Poneglyph"; return fs::path(); }
static std::string TrReadAll(const fs::path& p){ std::ifstream f(p,std::ios::binary); if(!f) return std::string(); return std::string((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); }
static bool TrWriteAtomic(const fs::path& p,const std::string& s){ fs::path t=p; t+=L".tmp"; { std::ofstream o(t,std::ios::binary|std::ios::trunc); if(!o) return false; o.write(s.data(),(std::streamsize)s.size()); o.flush(); if(!o) return false; } return MoveFileExW(t.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0; }
static std::string TrClock(){ SYSTEMTIME st; GetLocalTime(&st); char b[16]; std::snprintf(b,sizeof b,"%02d:%02d:%02d",(int)st.wHour,(int)st.wMinute,(int)st.wSecond); return b; }
static void TrLog(const std::string& m){ std::string l=TrClock()+"  "+m; g_trLog.push_back(l); if(g_trLog.size()>40) g_trLog.erase(g_trLog.begin());
    std::error_code ec; fs::path lp=appDataDir()/"Brain"/"trading_events.log"; fs::create_directories(lp.parent_path(),ec); if(fs::exists(lp,ec)&&fs::file_size(lp,ec)>1000000) fs::remove(lp,ec); std::ofstream o(lp,std::ios::app); if(o) o<<l<<"\n"; }
// ---- News for the Trading panel. Poneglyph reads the headlines and the economic calendar quietly in the background (every 10 minutes) and the Local AI,
//   when it is already ready, gives a one-line mood for gold every 30 minutes. They only feed information to the bot: they can hold a trade back, never start one.
static void TrLog(const std::string& m);
static std::mutex g_trNewsMu; static std::vector<std::string> g_trHeads; static std::vector<TrNews> g_trWebCal; static std::string g_trNewsInfo="news not read yet", g_trAiWhy, g_trHeadSig;
static double g_trKwBias=0, g_trAiBias=0; static int g_trKwUsed=0, g_trAiConf=0; static long long g_trAiAt=0, g_trNewsAt=0; static bool g_trNewsBusy=false, g_trAiQuiet=false; static std::string g_trAiAskedSig;
static fs::path TrSourcesFile(){ std::error_code ec; fs::path d=appDataDir()/"Brain"; fs::create_directories(d,ec); return d/"trading_sources.txt"; }
static std::vector<std::pair<std::string,std::string>> TrSources(){
    fs::path f=TrSourcesFile(); std::error_code ec;
    if(!fs::exists(f,ec)){ std::ofstream o(f); if(o) o<<"# One news source per line:  rss <address>   or   ffjson <address>. Lines starting with # are ignored. Poneglyph reads these quietly every 10 minutes.\n# Edit this file to add or remove sources. The panel's News tab shows which ones answered.\n"
        "ffjson https://nfs.faireconomy.media/ff_calendar_thisweek.json\nrss https://feeds.marketwatch.com/marketwatch/topstories/\nrss https://feeds.marketwatch.com/marketwatch/marketpulse/\nrss https://finance.yahoo.com/news/rssindex\nrss https://www.forexlive.com/feed/\nrss https://investinglive.com/feed\nrss https://www.fxstreet.com/rss/news\nrss https://www.federalreserve.gov/feeds/press_all.xml\nrss https://www.ecb.europa.eu/rss/press.html\nrss https://www.bankofengland.co.uk/rss/news\nrss https://www.bls.gov/feed/news.releases.rss\nrss https://search.cnbc.com/rs/search/combinedcms/view.xml?partnerId=wrss01&id=100003114\n"; }
    { std::string cur; { std::ifstream in0(f); std::stringstream ss; ss<<in0.rdbuf(); cur=ss.str(); }
      if(!cur.empty()&&cur.find("# pg-sources-v2")==std::string::npos){ std::ofstream o(f,std::ios::app); if(o) o<<"\n# pg-sources-v2: world affairs, economies and crypto (large holders and exchange flows are reported by these outlets)\nrss https://feeds.bbci.co.uk/news/world/rss.xml\nrss https://feeds.bbci.co.uk/news/business/rss.xml\nrss https://www.aljazeera.com/xml/rss/all.xml\nrss https://www.theguardian.com/world/rss\nrss https://oilprice.com/rss/main\nrss https://www.coindesk.com/arc/outputfeeds/rss/\nrss https://cointelegraph.com/rss\n"; } }
    std::vector<std::pair<std::string,std::string>> v; std::ifstream in(f); std::string ln;
    while(std::getline(in,ln)){ while(!ln.empty()&&(ln.back()=='\r'||ln.back()==' ')) ln.pop_back(); if(ln.empty()||ln[0]=='#') continue; size_t sp=ln.find(' '); if(sp==std::string::npos) continue; std::string k=ln.substr(0,sp), u=ln.substr(sp+1); if((k=="rss"||k=="ffjson")&&u.compare(0,8,"https://")==0) v.push_back({k,u}); }
    return v; }
static void TrNewsWorker(){
    std::vector<std::string> heads; std::vector<TrNews> cal; int ok=0,total=0; std::string bad;
    for(auto& s:TrSources()){ total++; std::string body,fin,err; if(!HttpFetch(s.second,700000,true,body,fin,err)){ bad+=HostOf(s.second)+" ("+err+"); "; continue; } ok++;
        if(s.first=="ffjson"){ auto e=TrFfCalendar(body); cal.insert(cal.end(),e.begin(),e.end()); } else { for(auto& t:TrRssTitles(body,25)){ bool dup=false; for(auto& h:heads) if(h.size()>=t.size()&&h.compare(h.size()-t.size(),t.size(),t)==0){ dup=true; break; } if(!dup) heads.push_back(HostOf(s.second)+": "+t); } } }
    std::vector<std::string> plain; for(auto& h:heads){ size_t c=h.find(": "); plain.push_back(c==std::string::npos?h:h.substr(c+2)); } int used=0; double kb=TrHeadBias(plain,used); if(heads.size()>80) heads.resize(80);
    { std::error_code ec; std::ofstream o(appDataDir()/"Brain"/"trading_headlines.txt"); if(o){ o<<"# Latest headlines read for the Trading panel (Poneglyph's Brain may study this file).\n"; for(auto& h:heads) o<<h<<"\n"; } }
    { std::lock_guard<std::mutex> lk(g_trNewsMu); g_trHeads=heads; g_trWebCal=cal; g_trKwBias=kb; g_trKwUsed=used; SYSTEMTIME st; GetLocalTime(&st); char b[160]; std::snprintf(b,sizeof b,"News read at %02d:%02d: %d of %d sources answered, %d headlines, %d calendar events.",(int)st.wHour,(int)st.wMinute,ok,total,(int)heads.size(),(int)cal.size()); g_trNewsInfo=std::string(b)+(bad.empty()?"":"\nDid not answer: "+bad); }
    g_trNewsBusy=false; }
static void TrNewsKick(bool force){ if(!g_tc.useWeb||g_trNewsBusy) return; long long now=(long long)time(nullptr); if(!force&&now-g_trNewsAt<600) return; g_trNewsAt=now; g_trNewsBusy=true; std::thread(TrNewsWorker).detach(); }
// The mood the bot uses: the Local AI's line while it is fresh and sure enough, otherwise the keyword count.
static bool TrRelFresh(); static double g_trRelBias=0; static std::string g_trRelWhy; static long long g_trRelAt=0; static std::string g_trRelSym; static int g_trAiMode=0; static std::string g_trStudyAi, g_trLuxTxt;
static double TrBiasNow(std::string& src){ long long now=(long long)time(nullptr); if(TrRelFresh()&&g_ts.symbol==g_trRelSym){ src="news release: "+g_trRelWhy; return g_trRelBias; } std::lock_guard<std::mutex> lk(g_trNewsMu);
    if(g_trAiAt>0&&now-g_trAiAt<7200&&g_trAiConf>=60){ src="Local AI"; return g_trAiBias; } if(g_trKwUsed>=3){ src="headline keywords"; return g_trKwBias; } src="not enough headlines"; return 0.0; }
static std::vector<TrNews> TrAllEvents(){ std::vector<TrNews> v=g_ts.news; if(g_tc.useWeb){ std::lock_guard<std::mutex> lk(g_trNewsMu); v.insert(v.end(),g_trWebCal.begin(),g_trWebCal.end()); } return v; }
static void TrBriefNote(const std::string& t); 
static void TrAiNote(const std::string& t){ if(g_trAiMode==2){ g_trAiMode=0; g_trStudyAi=t; if(g_trStudyAi.size()>1500) g_trStudyAi.resize(1500); BrainLearn("What does Local AI advise about the trading bot indicator ranking?",g_trStudyAi); TrLog("Local AI finished studying the ranking."); g_trShown[6].clear(); return; } if(g_trAiMode==1){ g_trAiMode=0; TrBriefNote(t); return; } double b=0; int c=0; if(!TrParseAiBias(t,b,c)){ TrLog("The Local AI answer about the news could not be read, so it is ignored."); return; } std::string why; std::string l=TrLower(t); size_t w=l.find("why="); if(w!=std::string::npos){ why=t.substr(w+4,90); size_t nl=why.find('\n'); if(nl!=std::string::npos) why.resize(nl); }
    { std::lock_guard<std::mutex> lk(g_trNewsMu); g_trAiBias=b; g_trAiConf=c; g_trAiAt=(long long)time(nullptr); g_trAiWhy=why; } char buf[96]; std::snprintf(buf,sizeof buf,"%s (sure %d %%)",b>0?"bullish":b<0?"bearish":"neutral",c); TrLog(std::string("Local AI read the news: gold looks ")+buf+(why.empty()?"":", "+why));
    BrainLearn("What does the news say about gold right now?",std::string("The Local AI read the latest headlines and thought gold looks ")+buf+(why.empty()?"":" because "+why)+". It is only a hint for the trading bot, never a trade signal."); }
// Quietly asks the Local AI once in a while (only when it is already ready and nothing else is using it).
static void TrAiMaybeAsk(){
    if(!g_tc.useBias||!TrIsGold(g_ts.symbol)||!g_trConn) return; if((g_netMode!=1&&g_netMode!=2)||g_askBusy||g_netBusy||g_running||g_mon.on||g_trAiQuiet||!LocalAiReady()) return; long long now=(long long)time(nullptr); if(now-g_trAiAt<1800) return;
    std::vector<std::string> heads; { std::lock_guard<std::mutex> lk(g_trNewsMu); heads=g_trHeads; } if(heads.size()<6) return; std::string sig; for(size_t i=0;i<heads.size()&&i<12;i++) sig+=heads[i]; if(sig==g_trAiAskedSig) return; g_trAiAskedSig=sig;
    std::string q="You read market news for gold (XAU/USD). Headlines:\n"; for(size_t i=0;i<heads.size()&&i<30;i++) q+="- "+heads[i]+"\n"; q+="\nReply with ONE line only, exactly in this form: BIAS=bullish or BIAS=bearish or BIAS=neutral CONF=0-100 WHY=<at most 12 words>. Consider war and geopolitics, interest rates, the US dollar, inflation and trade wars. If unsure say neutral with a low CONF.";
    g_trAiMode=0; g_trAiQuiet=true; g_trAiAt=now-1500; LocalAsk(q,0,std::string(),false); }
// ---- Real-time news handling for any symbol: a Local AI brief 15 minutes before a big release, and a reaction when the figure comes out.
static std::map<std::string,int> g_trBrief; static std::map<std::string,int> g_trBriefConf;   // event key -> effect on the symbol if the figure comes out HIGHER than forecast (+1 up, -1 down)
static std::set<std::string> g_trBriefAsked, g_trRelSeen; static std::string g_trBriefKey, g_trBriefName; static long long g_trBriefT=0;
static std::vector<std::string> g_trPlan; static long long g_trAvoidFrom=0, g_trAvoidTo=0; static std::string g_trAvoidWhy;
static std::string TrEvKey(const TrNews& e){ return std::to_string(e.t)+"|"+e.cur+"|"+e.name; }
static bool TrNumTxt(const std::string& in,double& v){ std::string t; for(char c:in){ if(c==','||c==' ') continue; t+=c; } if(t.empty()) return false; double mul=1; char last=(char)std::toupper((unsigned char)t.back()); if(last=='K') mul=1e3; else if(last=='M') mul=1e6; else if(last=='B') mul=1e9; else if(last=='T') mul=1e12;
    if(last=='K'||last=='M'||last=='B'||last=='T'||last=='%') t.pop_back(); char* e=nullptr; v=std::strtod(t.c_str(),&e)*mul; return e!=t.c_str(); }
static bool TrInversePolarity(const std::string& name){ std::string l=TrLower(name); return l.find("unemployment")!=std::string::npos||l.find("jobless")!=std::string::npos||l.find("claims")!=std::string::npos||l.find("deficit")!=std::string::npos; }
static int TrSymEffect(const std::string& sym,const std::string& cur){ std::string u; for(char c:sym) if(std::isalpha((unsigned char)c)) u+=(char)std::toupper((unsigned char)c); if(u.size()<6) return 0; if(u.compare(0,3,cur)==0) return 1; if(u.compare(3,3,cur)==0) return -1; return 0; }
static bool TrRelFresh(){ long long now=(long long)time(nullptr); return g_trRelAt>0&&now-g_trRelAt<1800&&g_trRelBias!=0; }
static std::string TrWordAfter(const std::string& l,const char* key){ size_t p=l.find(key); if(p==std::string::npos) return std::string(); p+=std::strlen(key); size_t e=p; while(e<l.size()&&(std::isalnum((unsigned char)l[e])||l[e]=='_')) e++; return l.substr(p,e-p); }
static void TrBriefNote(const std::string& t){
    std::string l=TrLower(t); std::string hi=TrWordAfter(l,"higher="), bf=TrWordAfter(l,"before="), du=TrWordAfter(l,"during="), af=TrWordAfter(l,"after="); int conf=0; { std::string c=TrWordAfter(l,"conf="); conf=std::atoi(c.c_str()); }
    std::string why; { size_t w=l.find("why="); if(w!=std::string::npos){ why=t.substr(w+4,110); size_t nl=why.find('\n'); if(nl!=std::string::npos) why.resize(nl); } }
    int eff=hi=="bullish"?1:hi=="bearish"?-1:0; if(g_trBriefKey.empty()) return; g_trBrief[g_trBriefKey]=eff; g_trBriefConf[g_trBriefKey]=conf;
    auto act=[](const std::string& a){ return a.find("stay")!=std::string::npos||a.find("out")!=std::string::npos||a.find("off")!=std::string::npos?std::string("stay out"):std::string("trade"); };
    std::string plan=TrHhmm(g_trBriefT)+"  "+g_trBriefName+":  before "+act(bf)+", during "+act(du)+", after "+act(af)+(eff!=0?std::string(". If the figure is higher than forecast: ")+(eff>0?"price up":"price down"):std::string(". The figure has no clear direction for this symbol"))+" (sure "+std::to_string(conf)+" %)"+(why.empty()?"":". "+why);
    g_trPlan.push_back(plan); if(g_trPlan.size()>6) g_trPlan.erase(g_trPlan.begin()); TrLog("Local AI brief for "+g_trBriefName+": "+plan);
    if(conf>=60&&(act(bf)=="stay out"||act(du)=="stay out")){ g_trAvoidFrom=g_trBriefT-15*60; g_trAvoidTo=g_trBriefT+(act(af)=="stay out"?std::max(g_tc.newsAfter,5)*60:120); g_trAvoidWhy="the Local AI advises staying out around "+g_trBriefName; }
    BrainLearn("What should the trading bot do around "+g_trBriefName+"?","The Local AI's plan before the release: "+plan+" It is advice for the bot; nothing is changed without your settings."); }
static std::string TrSymNow(){ return g_ts.symbol.empty()?std::string("XAUUSD"):g_ts.symbol; }
static void TrNewsWatch(){
    if(!g_trConn||g_ts.symbol.empty()) return; long long now=(long long)time(nullptr); auto cur=TrSymCur(g_ts.symbol); auto ev=TrAllEvents();
    for(auto& e:ev){ if(e.imp<2) continue; bool mine=false; for(auto& c:cur) if(c==e.cur) mine=true; if(!mine) continue; std::string key=TrEvKey(e);
        // 1) the figure just came out
        if(!e.actual.empty()&&now-e.t<1800&&now>=e.t-60&&!g_trRelSeen.count(key)){ g_trRelSeen.insert(key); double a=0,f=0; bool okA=TrNumTxt(e.actual,a), okF=TrNumTxt(e.forecast.empty()?e.prev:e.forecast,f);
            if(okA&&okF&&std::fabs(a-f)>1e-9){ int sgn=a>f?1:-1; double rel=std::fabs(a-f)/std::max(std::fabs(f),1e-9); double strength=std::min(1.0,0.4+4.0*rel); int dirSym=0; std::string how; auto bi=g_trBrief.find(key);
                if(bi!=g_trBrief.end()&&bi->second!=0&&g_trBriefConf[key]>=50){ dirSym=sgn*bi->second; how="Local AI's plan"; } else { int pol=TrInversePolarity(e.name)?-1:1; dirSym=sgn*pol*TrSymEffect(g_ts.symbol,e.cur); how="actual against forecast"; }
                if(dirSym!=0){ g_trRelBias=dirSym*(0.6+0.4*strength); g_trRelAt=now; g_trRelSym=g_ts.symbol; g_trRelWhy=e.cur+" "+e.name+": actual "+e.actual+" vs forecast "+(e.forecast.empty()?e.prev:e.forecast)+" ("+how+")"; TrLog("News released - "+g_trRelWhy+". Reading: "+(dirSym>0?"bullish":"bearish")+" for "+g_ts.symbol+" for the next 30 minutes."); if(g_tc.useBias) g_trAvoidFrom=0; }
                else TrLog("News released - "+e.cur+" "+e.name+": actual "+e.actual+" vs forecast "+(e.forecast.empty()?e.prev:e.forecast)+". No clear direction for "+g_ts.symbol+"."); } }
        // 2) ask the Local AI for a brief 15 minutes before the release
        long long dt=e.t-now; if(dt<=15*60&&dt>-60&&!g_trBriefAsked.count(key)&&g_tc.useBias){ if((g_netMode!=1&&g_netMode!=2)||g_askBusy||g_netBusy||g_running||g_mon.on||g_trAiQuiet||!LocalAiReady()) continue; g_trBriefAsked.insert(key); g_trBriefKey=key; g_trBriefName=e.cur+" "+e.name; g_trBriefT=e.t; g_trAiMode=1; g_trAiQuiet=true;
            std::string q="You advise a trading bot on "+g_ts.symbol+". In "+std::to_string(std::max<long long>(0,dt/60))+" minutes the "+e.cur+" figure '"+e.name+"' is released (forecast "+(e.forecast.empty()?std::string("unknown"):e.forecast)+", previous "+(e.prev.empty()?std::string("unknown"):e.prev)+"). Think about how markets usually react to this kind of figure, geopolitics and the US dollar.\nReply with ONE line only, exactly in this form: HIGHER=bullish or HIGHER=bearish or HIGHER=neutral (what happens to "+g_ts.symbol+" if the number comes out HIGHER than forecast) CONF=0-100 BEFORE=trade or BEFORE=stay_out DURING=trade or DURING=stay_out AFTER=trade or AFTER=stay_out WHY=<at most 14 words>.";
            TrLog("Fifteen minutes before "+g_trBriefName+": asking the Local AI for a plan."); LocalAsk(q,0,std::string(),false); return; } } }

static std::string TrNewsText(){
    std::string t; std::string src; double b=TrBiasNow(src); long long now=(long long)time(nullptr); auto ev=TrAllEvents(); auto cur=TrSymCur(g_ts.symbol.empty()?"XAUUSD":g_ts.symbol);
    t+="NEWS RIGHT NOW\n"; std::string blk=TrNewsBlock(ev,now,g_tc.newsBefore,g_tc.newsAfter,cur); t+=blk.empty()?"No big event is close. The bot may open new trades.\n":"STAY OUT: "+blk+"\n";
    char bb[160]; std::snprintf(bb,sizeof bb,"News mood: %s (%+.2f), from %s.\n",b>=0.5?"bullish":b<=-0.5?"bearish":"neutral",b,src.c_str()); t+=bb; { std::lock_guard<std::mutex> lk(g_trNewsMu); if(!g_trAiWhy.empty()&&g_trAiAt>0&&now-g_trAiAt<7200) t+="Local AI says: "+g_trAiWhy+"\n"; }
    if(!g_trPlan.empty()){ t+="\nLOCAL AI PLAN FOR UPCOMING RELEASES (made 15 minutes before each one)\n"; for(auto& pl:g_trPlan) t+="  "+pl+"\n"; }
    if(TrRelFresh()) t+="\nLAST RELEASE: "+g_trRelWhy+" -> "+std::string(g_trRelBias>0?"bullish":"bearish")+" for "+TrSymNow()+" (counts for 30 minutes)\n";
    t+="\nNEXT BIG EVENTS (UTC)\n"; std::vector<TrNews> up; for(auto& e:ev){ bool mine=false; for(auto& c:cur) if(c==e.cur) mine=true; if(mine&&e.imp>=1&&e.t>=now-3600&&e.t<=now+24*3600) up.push_back(e); } std::sort(up.begin(),up.end(),[](const TrNews& a,const TrNews& c){ return a.t<c.t; });
    int n=0; for(auto& e:up){ if(n++>=10) break; long long mins=(e.t-now)/60; t+="  "+TrHhmm(e.t)+"  "+(e.imp>=2?"HIGH ":"med  ")+e.cur+"  "+e.name+(e.forecast.empty()?"":"  (forecast "+e.forecast+", before "+e.prev+")")+(mins>=0?"  in "+std::to_string(mins)+" min":"  "+std::to_string(-mins)+" min ago")+"  ["+e.src+"]\n"; } if(up.empty()) t+="  (none in the next 24 hours, or no calendar yet)\n";
    { std::lock_guard<std::mutex> lk(g_trNewsMu); t+="\nSOURCES\n"+g_trNewsInfo+"\n"; t+="\nLATEST HEADLINES\n"; int k=0; for(auto& h:g_trHeads){ if(k++>=14) break; t+="  "+h+"\n"; } if(g_trHeads.empty()) t+="  (none yet)\n"; }
    t+="\nThe list of sources is the file trading_sources.txt in your Poneglyph Brain folder. You can add or remove sources there. MetaTrader 5's own calendar is used too when the bridge sends it. MetaTrader's news headlines cannot be read by programs, only its calendar."; return t; }

static void TrSave(){ IniFile i; i.set("Trading","Risk",TrFmt(g_tc.riskPct,3)); i.set("Trading","MinLot",TrFmt(g_tc.minLot,3)); i.set("Trading","MaxLot",TrFmt(g_tc.maxLot,3)); i.set("Trading","FixedPick",TrFmt(g_trFixedPick,3)); i.setBool("Trading","FixedOn",g_trFixedOn);
    i.setInt("Trading","MaxOpen",g_tc.maxOpen); i.setInt("Trading","MaxPerDay",g_tc.maxPerDay); i.setInt("Trading","MinScore",g_tc.minScore); i.set("Trading","SlPips",TrFmt(g_tc.slPips,1)); i.set("Trading","TpPips",TrFmt(g_tc.tpPips,1)); i.set("Trading","MaxSpread",TrFmt(g_tc.maxSpread,1));
    i.set("Trading","DailyLoss",TrFmt(g_tc.dailyLossPct,3)); i.setInt("Trading","LossStreak",g_tc.lossStreak); i.setInt("Trading","Cooldown",g_tc.cooldownMin); i.setInt("Trading","HourFrom",g_tc.hourFrom); i.setInt("Trading","HourTo",g_tc.hourTo);
    i.setInt("Trading","GoldPct2",g_trGoldPct); i.setInt("Trading","MajPct",g_trMajPct); i.setInt("Trading","PerTf",g_trPerTf); i.setInt("Trading","BiasNeed",g_trBiasNeed); i.setInt("Trading","SrNeed",g_trSrNeed); i.setInt("Trading","OverridePct",g_trOvNeed); i.setBool("Trading","NewsBlock",g_tc.newsBlock); i.setBool("Trading","Bias",g_tc.useBias); i.setBool("Trading","Web",g_tc.useWeb); i.setInt("Trading","NewsBefore",g_tc.newsBefore); i.setInt("Trading","NewsAfter",g_tc.newsAfter); i.set("Trading","SpreadShare",TrFmt(g_tc.maxSpreadShare,3)); i.setInt("Trading","TfMask11",g_tc.tfMask); i.setBool("Trading","AutoTrain",g_trAutoTrain); i.setBool("Trading","HoldRules",g_trHold); i.setBool("Trading","SmartTrail",g_trTrail); i.setBool("Trading","LetRun",g_trRun); i.setBool("Trading","SurgeGuard",g_trSurge); i.setBool("Trading","Math",g_tc.math); i.setBool("Trading","Quality",g_trQual); { std::string bits; for(int k=0;k<kTrIndN;k++) bits+=g_tc.indMask[k]?'1':'0'; i.set("Trading","IndBits",bits); } i.setBool("Trading","FixConsent",g_trFixConsent); i.set("Trading","LastSymbol",g_trLastSym); i.setBool("Trading","Manual",g_trManual); i.setBool("Trading","Remember",g_trRemember); i.setBool("Trading","KeepMin",g_trKeepMin); i.setBool("Trading","Focus",g_trFocus); { std::string a; for(auto& x:g_trAccts) a+=(a.empty()?"":"|")+x; i.set("Accounts","List",a); std::string w; for(auto& x:g_trWl) w+=(w.empty()?"":"|")+x; i.set("Trading","Whitelist",w); } i.setInt("Overlay","X",g_hudX); i.setInt("Overlay","Y",g_hudY); i.setInt("Overlay","Opac",g_hudOpac); i.setBool("Overlay","Pin",g_hudPin); i.setBool("Overlay","Collapsed",g_hudCollapsed); i.setInt("Overlay","View",g_hudView); i.save(appDataDir()/"trading.ini"); }
static void TrApplyLot(){ g_tc.lotFixed=g_trFixedOn?g_trFixedPick:0.0; }
static void TrLoad(){ IniFile i; i.load(appDataDir()/"trading.ini"); auto d=[&](const char* k,double def){ std::string s=i.get("Trading",k,""); return s.empty()?def:std::strtod(s.c_str(),nullptr); };
    g_tc.riskPct=d("Risk",0.5); g_tc.minLot=d("MinLot",0.01); g_tc.maxLot=d("MaxLot",0.10); g_trFixedPick=d("FixedPick",0.01); g_trFixedOn=i.getBool("Trading","FixedOn",false); g_tc.maxOpen=i.getInt("Trading","MaxOpen",3); g_tc.maxPerDay=i.getInt("Trading","MaxPerDay",10); g_tc.minScore=std::clamp(i.getInt("Trading","MinScore",2),0,1000000000);
    g_trGoldPct=(int)d("GoldPct2",60); if(g_trGoldPct) g_trGoldPct=std::max(50,std::min(80,g_trGoldPct)); g_trMajPct=(int)d("MajPct",65); if(g_trMajPct) g_trMajPct=std::max(65,std::min(75,g_trMajPct)); g_trPerTf=std::max(1,std::min(5,(int)d("PerTf",1))); g_tc.slPips=d("SlPips",50.0); g_tc.tpPips=d("TpPips",100.0); g_tc.maxSpread=d("MaxSpread",0); g_tc.dailyLossPct=d("DailyLoss",2.0); g_tc.lossStreak=i.getInt("Trading","LossStreak",3); g_tc.cooldownMin=i.getInt("Trading","Cooldown",60); g_tc.hourFrom=std::clamp(i.getInt("Trading","HourFrom",0),0,23); g_tc.hourTo=std::clamp(i.getInt("Trading","HourTo",24),1,24);
    g_tc.math=i.getBool("Trading","Math",true); g_trBiasNeed=std::clamp(i.getInt("Trading","BiasNeed",4),0,9); g_trSrNeed=std::clamp(i.getInt("Trading","SrNeed",4),0,11); g_trOvNeed=std::clamp(i.getInt("Trading","OverridePct",70),0,100); g_trRun=i.getBool("Trading","LetRun",true); g_tc.newsBlock=i.getBool("Trading","NewsBlock",true); g_tc.useBias=i.getBool("Trading","Bias",true); g_tc.useWeb=i.getBool("Trading","Web",true); g_tc.newsBefore=std::clamp(i.getInt("Trading","NewsBefore",30),0,100000); g_tc.newsAfter=std::clamp(i.getInt("Trading","NewsAfter",15),0,100000); g_tc.maxSpreadShare=d("SpreadShare",0.15); g_trAutoTrain=i.getBool("Trading","AutoTrain",true); g_trHold=i.getBool("Trading","HoldRules",true); g_trTrail=i.getBool("Trading","SmartTrail",true); g_trSurge=i.getBool("Trading","SurgeGuard",true); g_trQual=i.getBool("Trading","Quality",true); { int m11=i.getInt("Trading","TfMask11",-1); if(m11>0) g_tc.tfMask=std::clamp(m11,1,2047); else { int old=std::clamp(i.getInt("Trading","TfMask9",32),1,511); static const int mp[9]={1,2,3,4,6,7,8,9,10}; int nm=0; for(int b=0;b<9;b++) if((old>>b)&1) nm|=(1<<mp[b]); g_tc.tfMask=nm?nm:128; } } { std::string im=i.get("Trading","IndMask",""); if(im.empty()){ unsigned m=0x3FFFFFF0u; if(i.getBool("Trading","Ichi",true)) m|=1u; if(i.getBool("Trading","OB",true)) m|=2u; if(i.getBool("Trading","FVG",true)) m|=4u; if(i.getBool("Trading","Sweep",true)) m|=8u; g_tc.indMask=~TrMask(); for(int k=0;k<4;k++) g_tc.indMask.set(k,((m>>k)&1u)!=0); } else { const unsigned long o=std::strtoul(im.c_str(),nullptr,10); g_tc.indMask=~TrMask(); for(int k=0;k<30;k++) g_tc.indMask.set(k,((o>>k)&1u)!=0); } const std::string bits=i.get("Trading","IndBits",""); for(size_t k=0;k<bits.size()&&k<128;k++) g_tc.indMask.set(k,bits[k]=='1'); } g_trFixConsent=i.getBool("Trading","FixConsent",false); g_trLastSym=i.get("Trading","LastSymbol",""); g_trManual=i.getBool("Trading","Manual",false); g_trRemember=i.getBool("Trading","Remember",true); g_trKeepMin=i.getBool("Trading","KeepMin",true); g_trFocus=i.getBool("Trading","Focus",true); g_trAccts.clear(); for(auto& x:TrSplit(i.get("Accounts","List",""),'|')) if(!x.empty()) g_trAccts.push_back(x); g_trWl.clear(); for(auto& x:TrSplit(i.get("Trading","Whitelist",""),'|')) if(!x.empty()) g_trWl.insert(x); g_hudX=i.getInt("Overlay","X",-32000); g_hudY=i.getInt("Overlay","Y",-32000); g_hudOpac=std::clamp(i.getInt("Overlay","Opac",0),0,2); g_hudPin=i.getBool("Overlay","Pin",true); g_hudCollapsed=i.getBool("Overlay","Collapsed",false); g_hudView=std::clamp(i.getInt("Overlay","View",0),0,3); g_tc.mode=0; TrApplyLot(); }   // the bot always starts watching only; you press Start

// journal: one line per closed bot trade. Statistics and advice come from it; the Brain gets a short summary now and then.
static fs::path TrJournal(){ std::error_code ec; fs::path d=appDataDir()/"Brain"; fs::create_directories(d,ec); return d/"trading_journal.tsv"; }
static std::map<char,std::map<std::string,std::map<int,TrStat>>> g_trJCell; static std::map<int,TrStat> g_trByTf; static std::map<char,TrStat> g_trOvStat; static std::map<std::string,std::map<char,TrStat>> g_trBySym; static std::map<std::string,TrStat> g_trSymAll;
static void TrStats(std::map<char,TrStat>& by,TrStat& all,std::vector<std::string>& last){ g_trOvStat.clear(); g_trJCell.clear(); g_trByTf.clear(); g_trBySym.clear(); g_trSymAll.clear();
    std::ifstream f(TrJournal()); std::string ln; while(std::getline(f,ln)){ auto v=TrSplit(ln,'\t'); if(v.size()<5) continue; double pr=std::strtod(v[3].c_str(),nullptr); all.n++; if(pr>0) all.w++; all.pnl+=pr; auto cp=TrSplit(v[4],'-'); if(cp.size()>=3&&cp[2]=="M") cp[2].clear(); if(cp.size()>=3&&cp[1].size()==2&&cp[1][1]=='O') for(char c3:cp[2]){ TrStat& o=g_trOvStat[c3]; o.n++; if(pr>0) o.w++; o.pnl+=pr; } { std::string sy=v.size()>5?v[5]:std::string(); if(!sy.empty()){ TrStat& sa=g_trSymAll[sy]; sa.n++; if(pr>0) sa.w++; sa.pnl+=pr; if(cp.size()>=3) for(char c2:cp[2]){ TrStat& s2=g_trBySym[sy][c2]; s2.n++; if(pr>0) s2.w++; s2.pnl+=pr; } } } if(cp.size()>=5){ TrStat& z=g_trByTf[std::atoi(cp[4].c_str())]; z.n++; if(pr>0) z.w++; z.pnl+=pr; }
        if(cp.size()>=3) for(char c:cp[2]){ char cc=c; if(c=='I') cc=TrIndChar(0); else if(c=='O') cc=TrIndChar(1); else if(c=='F') cc=TrIndChar(2); else if(c=='S') cc=TrIndChar(3); TrStat& s=by[cc]; s.n++; if(pr>0) s.w++; s.pnl+=pr; if(cp.size()>=5&&v.size()>5&&!v[5].empty()){ TrStat& z2=g_trJCell[cc][v[5]][std::atoi(cp[4].c_str())]; z2.n++; if(pr>0) z2.w++; z2.pnl+=pr; } } last.push_back(v[0]+"  "+v[2]+"  "+TrFmt(pr,2)+"  "+(v[4].empty()?"-":v[4])); if(last.size()>12) last.erase(last.begin()); } }
static void TrLearnNow(const char* why){
    std::map<char,TrStat> by; TrStat all; std::vector<std::string> last; TrStats(by,all,last); if(all.n==0) return;
    std::string t="Trading bot results so far: "+std::to_string(all.n)+" closed trades, "+std::to_string(all.w)+" won, net "+TrFmt(all.pnl,2)+".";
    for(int i=0;i<kTrIndN;i++){ auto it=by.find(TrIndChar(i)); if(it!=by.end()) t+=std::string(" ")+kTrInd[i].name+": "+std::to_string(it->second.w)+"/"+std::to_string(it->second.n)+" won, "+TrFmt(it->second.pnl,2)+"."; }
    t+=std::string(" (")+why+"). Advice only, nothing was changed by itself."; BrainLearn("How is the trading bot doing?",t);
    { std::error_code ec; fs::path bd=appDataDir()/"Brain"; fs::create_directories(bd,ec); std::ofstream o(bd/"trading_lessons.tsv",std::ios::app); if(o) o<<ProjDate((long long)time(nullptr))<<"\ttrading\t"<<t<<"\n"; } }

static void TrSendLine(const std::string& line){ g_trCmds.push_back(line); if(g_trCmds.size()>64) g_trCmds.erase(g_trCmds.begin()); std::string all; for(auto& l:g_trCmds) all+=l; fs::path d=TrBridgeDir(); if(d.empty()) return; std::error_code ec; fs::create_directories(d,ec); TrWriteAtomic(d/"cmd.txt",all); }
static long long TrNewId(){ long long id=(long long)time(nullptr)*1000LL; if(id<=g_trCmdLast) id=g_trCmdLast+1; g_trCmdLast=id; return id; }
static void TrOnExit(){ g_tc.mode=0; g_trPending.dir=0; g_trCmds.clear(); fs::path d=TrBridgeDir(); if(!d.empty()){ std::error_code ec; if(fs::exists(d,ec)) TrWriteAtomic(d/"cmd.txt",std::string()); } }
static void TrRefresh(); static void TrTradesRefresh();
// Trade-close sounds, made in memory: a two-bell "cha-ching" for a profit, a soft rising chime for a loss.
static std::vector<char> TrMakeChime(bool win){
    const int rate=22050, n=rate*7/10; std::vector<char> w(44+n*2,0);
    auto u32=[&](int at,unsigned v){ for(int i=0;i<4;i++) w[at+i]=(char)((v>>(8*i))&255); }; auto u16=[&](int at,unsigned v){ w[at]=(char)(v&255); w[at+1]=(char)((v>>8)&255); };
    std::memcpy(&w[0],"RIFF",4); u32(4,36+n*2); std::memcpy(&w[8],"WAVEfmt ",8); u32(16,16); u16(20,1); u16(22,1); u32(24,rate); u32(28,rate*2); u16(32,2); u16(34,16); std::memcpy(&w[36],"data",4); u32(40,n*2);
    for(int i=0;i<n;i++){ const double t=(double)i/rate; double x=0;
        auto note=[&](double at,double f,double amp,double decay,double bright){ if(t<at) return; const double k=t-at, env=std::min(1.0,k/0.008)*std::exp(-decay*k); x+=amp*env*(std::sin(6.283185307*f*k)+bright*std::sin(6.283185307*f*2.76*k)); };
        if(win){ note(0.0,1318.5,0.28,14,0.45); note(0.11,1975.5,0.34,6,0.45); } else { note(0.0,523.25,0.20,5,0.0); note(0.18,659.25,0.20,4,0.0); }
        const double fade=std::min(1.0,(n-i)/(rate*0.02)); u16(44+i*2,(unsigned)(int)(std::max(-1.0,std::min(1.0,x))*fade*26000)&0xFFFFu); }
    return w; }
static void TrCloseSound(bool win){ static const std::vector<char> good=TrMakeChime(true), soft=TrMakeChime(false); const std::vector<char>& w=win?good:soft; PlaySoundW((LPCWSTR)w.data(),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT); }
static void TrOnTradeClosed(const TrClosed& c){
    bool manual=(c.reason=="MANUAL"); TrOnClosed(g_tg,g_tc,g_ts.t,c.profit,manual);
    { std::ofstream o(TrJournal(),std::ios::app); if(o) o<<c.t<<"\t"<<c.ticket<<"\t"<<c.reason<<"\t"<<TrFmt(c.profit,2)<<"\t"<<c.comment<<"\t"<<c.sym<<"\n"; }
    TrLog(std::string("Trade closed (")+c.reason+"): "+TrFmt(c.profit,2)+(c.comment.empty()?"":"  ["+c.comment+"]")); if(manual){ TrLog("You closed a trade by hand. The bot is paused so it cannot re-open it. Press Resume to continue."); g_trResumeCard=true; g_trPending.dir=0; if(g_hudCollapsed){ g_hudCollapsed=false; HudApply(); } }
    if(manual) TrLearnNow("you closed a trade by hand"); else if(++g_trClosedN%5==0) TrLearnNow("every 5 trades"); }
// ---- Higher-timeframe guard: 30 minutes to 1 week decide where a trade may go.
static std::map<std::string,std::map<int,std::vector<TrBar>>> g_trHtf;
static void TrHtfRead(const fs::path& dir){
    static fs::file_time_type seen{}; std::error_code ec; const fs::path p=dir/"htf.txt"; const auto lw=fs::last_write_time(p,ec);
    if(ec||fs::file_time_type::clock::now()-lw>std::chrono::minutes(10)){ g_trHtf.clear(); seen=fs::file_time_type{}; return; } if(lw==seen) return;
    const std::string t=TrReadAll(p); if(t.find("\nEND")==std::string::npos) return; seen=lw; std::map<std::string,std::map<int,std::vector<TrBar>>> m; std::istringstream in(t); std::string ln;
    while(std::getline(in,ln)){ if(ln.compare(0,4,"HTF|")) continue; auto v=TrSplit(ln,'|'); if(v.size()<8) continue; TrBar b; b.t=(long long)TrNum(v,3); b.o=TrNum(v,4); b.h=TrNum(v,5); b.l=TrNum(v,6); b.c=TrNum(v,7); if(v.size()>8) b.v=TrNum(v,8); m[v[1]][atoi(v[2].c_str())].push_back(b); }
    g_trHtf.swap(m); }
// ---- Default indicators: always on, not in the switch list. Each votes +1 buy, -1 sell or 0 on the newest closed candle.
// The rules follow public scripts (some by ChartPrime, Mozilla Public License 2.0, https://mozilla.org/MPL/2.0/); this block is offered under the same licence.
static double DfRange(const std::vector<TrBar>& b,int i){ return i<1?b[i].h-b[i].l:std::max(b[i].h-b[i].l,std::max(std::fabs(b[i].h-b[i-1].c),std::fabs(b[i].l-b[i-1].c))); }
static double DfAtr(const std::vector<TrBar>& b,int i,int len){ int from=std::max(0,i-len+1); double s=0; for(int k=from;k<=i;k++) s+=DfRange(b,k); return s/(i-from+1); }
// Fibonacci Bollinger Bands: volume-weighted average of (h+l+c)/3 over 200 candles, outer bands at 3 standard deviations. No buying outside the upper band.
static int DfFibBands(const std::vector<TrBar>& b){
    const int n=(int)b.size(); if(n<80) return 0; const int len=std::min(200,n); double sv=0,spv=0,s=0,s2=0;
    for(int i=n-len;i<n;i++){ double x=(b[i].h+b[i].l+b[i].c)/3.0; sv+=b[i].v; spv+=x*b[i].v; s+=x; s2+=x*x; }
    const double mean=s/len, basis=sv>0?spv/sv:mean, dev=3.0*std::sqrt(std::max(0.0,s2/len-mean*mean)), c=b[n-1].c;
    if(c>basis&&c<=basis+dev) return 1; if(c<basis&&c>=basis-dev) return -1; return 0; }
// Fibonacci Trend: supertrend (factor 4, length 25). A move that has given back more than 61.8% of its swing no longer counts.
static int DfFibTrend(const std::vector<TrBar>& b){
    const int n=(int)b.size(); if(n<60) return 0; double atr=0,up=0,dn=0; int dir=1,start=0;
    for(int i=1;i<n;i++){ const double tr=DfRange(b,i); atr=i<=25?(atr*(i-1)+tr)/i:(atr*24+tr)/25.0; const double mid=(b[i].h+b[i].l)/2, u=mid+4*atr, d=mid-4*atr;
        if(i==1){ up=u; dn=d; continue; }
        up=(u<up||b[i-1].c>up)?u:up; dn=(d>dn||b[i-1].c<dn)?d:dn;
        const int was=dir; if(dir>0&&b[i].c<dn) dir=-1; else if(dir<0&&b[i].c>up) dir=1; if(dir!=was) start=i; }
    double hi=b[start].h, lo=b[start].l; for(int i=start;i<n;i++){ hi=std::max(hi,b[i].h); lo=std::min(lo,b[i].l); }
    const double back=dir>0?hi-b[n-1].c:b[n-1].c-lo; return back>0.618*(hi-lo)?0:dir; }
// Sentiment Range MA: a level that only moves when candle bodies leave a range of 6 x average body, then smoothed twice.
static int DfRangeMa(const std::vector<TrBar>& b){
    const int n=(int)b.size(); if(n<80) return 0; std::vector<double> ma(n),sm(n,0),out(n,0); double level=0,top=0,bot=0; bool have=false;
    for(int i=0;i<n;i++){ const int from=std::max(0,i-199); double body=0; for(int k=from;k<=i;k++) body+=std::fabs(b[k].c-b[k].o); body/=(i-from+1);
        const int f5=std::max(0,i-4); double st=0,sbm=0; for(int k=f5;k<=i;k++){ st+=std::max(b[k].o,b[k].c); sbm+=std::min(b[k].o,b[k].c); } st/=(i-f5+1); sbm/=(i-f5+1);
        if(!have||st>top||sbm<bot){ level=b[i].c; top=level+6*body; bot=level-6*body; have=true; } ma[i]=level; }
    for(int i=20;i<n;i++){ double s=0; for(int k=i-20;k<=i;k++) s+=ma[k]; sm[i]=s/21; }
    for(int i=40;i<n;i++){ double s=0,w=0; for(int k=0;k<21;k++){ s+=sm[i-k]*(21-k); w+=21-k; } out[i]=s/w; }
    const double d=out[n-1]-out[n-2], eps=1e-9*std::max(1.0,std::fabs(out[n-1])); if(d>eps) return 1; if(d<-eps) return -1;
    if(b[n-1].l>out[n-1]) return 1; if(b[n-1].h<out[n-1]) return -1; return 0; }
// Support and resistance (high volume boxes): pivot lows bought with strong volume are support, pivot highs sold are resistance.
// Returns the direction of the last hold or break; sup / res get the newest levels (0 = none). Needs volume.
static int DfVolBoxes(const std::vector<TrBar>& b,double& sup,double& res){
    sup=0; res=0; const int n=(int)b.size(); if(n<60) return 0; std::vector<double> vol(n,0); bool buy=true; double total=0;
    for(int i=0;i<n;i++){ if(b[i].c>b[i].o) buy=true; else if(b[i].c<b[i].o) buy=false; vol[i]=buy?b[i].v:-b[i].v; total+=b[i].v; }
    if(total<=0) return 0; int state=0; double supLo=0,resHi=0;
    for(int i=41;i<n;i++){ const int p=i-20; bool lo=true,hi=true; for(int k=p-20;k<=p+20;k++){ if(b[k].c<b[p].c) lo=false; if(b[k].c>b[p].c) hi=false; }
        const double width=DfAtr(b,i,200), vhi=std::max(vol[i]/2.5,vol[i-1]/2.5), vlo=std::min(vol[i]/2.5,vol[i-1]/2.5);
        if(lo&&vol[i]>vhi){ sup=b[p].c; supLo=sup-width; }
        if(hi&&vol[i]<vlo){ res=b[p].c; resHi=res+width; }
        if(res>0&&b[i-1].l<=resHi&&b[i].l>resHi) state=1;
        if(res>0&&b[i-1].h>=res&&b[i].h<res) state=-1;
        if(sup>0&&b[i-1].l<=sup&&b[i].l>sup) state=1;
        if(sup>0&&b[i-1].h>=supLo&&b[i].h<supLo) state=-1; }
    return state; }
// Support and resistance power channel: highest and lowest of 130 candles, leaving out the newest 3; inside it the side with more candles wins.
static bool DfChannel(const std::vector<TrBar>& b,double& hi,double& lo,int& buys,int& sells){
    const int n=(int)b.size(); if(n<60) return false; const int end=n-3, from=std::max(0,end-130); hi=b[from].h; lo=b[from].l; buys=0; sells=0;
    for(int i=from;i<end;i++){ hi=std::max(hi,b[i].h); lo=std::min(lo,b[i].l); if(b[i].c>b[i].o) buys++; else if(b[i].c<b[i].o) sells++; } return true; }
static int DfPower(const std::vector<TrBar>& b){
    double hi,lo; int buys,sells; if(!DfChannel(b,hi,lo,buys,sells)) return 0; const double zone=0.5*DfAtr(b,(int)b.size()-1,200), c=b.back().c;
    if(c>hi+zone) return 1; if(c<lo-zone) return -1; if(c>=hi-zone) return -1; if(c<=lo+zone) return 1; return buys>sells?1:(sells>buys?-1:0); }
static const char* const kTrDefName[5]={"Fibonacci Bollinger Bands","Fibonacci Trend","Sentiment Range MA","High Volume Boxes","S/R Power Channel"};
static void TrDefaultVotes(const std::vector<TrBar>& b,int (&v)[5]){ double s,r; v[0]=DfFibBands(b); v[1]=DfFibTrend(b); v[2]=DfRangeMa(b); v[3]=DfVolBoxes(b,s,r); v[4]=DfPower(b); }
// Gold: at least 2 of the 5 agree and more agree than disagree. Other symbols: refused when 3 or more are against.
static std::string TrDefaultWhy(const std::vector<TrBar>& b,int dir,bool gold){
    if(b.size()<80) return gold?std::string("gold strict mode: not enough candles for the default indicators"):std::string();
    int v[5]; TrDefaultVotes(b,v); int yes=0,no=0; std::string against;
    for(int i=0;i<5;i++){ if(v[i]*dir>0) yes++; else if(v[i]*dir<0){ no++; against+=(against.empty()?"":", ")+std::string(kTrDefName[i]); } }
    if(gold&&(yes<2||yes<=no)) return "gold strict mode: default indicators agree "+std::to_string(yes)+" of 5, against "+std::to_string(no)+(against.empty()?std::string():" ("+against+")");
    if(!gold&&no>=3) return "the default indicators are against it ("+against+")";
    return std::string(); }
static const char* TrHtfTfName(int k){ switch(k){ case 15: return "15m"; case 30: return "30m"; case 60: return "1h"; case 120: return "2h"; case 180: return "3h"; case 240: return "4h"; case 1440: return "1 day"; case 9999: return "1 week"; default: return "?"; } }
struct TrLevel{ double price=0; int tf=0; };
// Levels worth respecting: swing points that price turned at 3 times or more (twice on daily and weekly), the 50-candle range edges, and on 4h and up the default indicators' levels.
static std::vector<TrLevel> TrHtfLevels(const std::map<int,std::vector<TrBar>>& htf){
    std::vector<TrLevel> out;
    for(const auto& q:htf){ const std::vector<TrBar>& b=q.second; const int n=(int)b.size(); if(n<50) continue;
        double atr=0; for(int i=n-14;i<n;i++) atr+=std::max(b[i].h-b[i].l,std::max(std::fabs(b[i].h-b[i-1].c),std::fabs(b[i].l-b[i-1].c))); atr/=14.0;
        std::vector<double> piv; for(int i=std::max(5,n-150);i<n-5;i++){ bool hi=true, lo=true; for(int j=i-5;j<=i+5;j++){ if(b[j].h>b[i].h) hi=false; if(b[j].l<b[i].l) lo=false; } if(hi) piv.push_back(b[i].h); if(lo) piv.push_back(b[i].l); }
        const bool big=q.first==1440||q.first==9999;
        for(double x:piv){ int touches=0; for(double y:piv) if(std::fabs(x-y)<=0.25*atr) touches++; if(touches>=3||(big&&touches>=2)) out.push_back({x,q.first}); }
        double top=b[n-1].h, bot=b[n-1].l; for(int i=std::max(0,n-50);i<n;i++){ top=std::max(top,b[i].h); bot=std::min(bot,b[i].l); } out.push_back({top,q.first}); out.push_back({bot,q.first});
        if(q.first>=240){ double hi,lo,sup,res; int bu,se; if(DfChannel(b,hi,lo,bu,se)){ out.push_back({hi,q.first}); out.push_back({lo,q.first}); } DfVolBoxes(b,sup,res); if(sup>0) out.push_back({sup,q.first}); if(res>0) out.push_back({res,q.first}); } }
    return out; }
static bool TrZoneTf(int tf){ return tf==15||tf==30||tf==60||tf==240||tf==1440||tf==9999; }
// Timeframes that share a level within tol.
static int TrZoneTfs(const std::vector<TrLevel>& lv,double price,double tol){
    std::vector<int> t; for(const auto& y:lv) if(TrZoneTf(y.tf)&&std::fabs(y.price-price)<=tol&&std::find(t.begin(),t.end(),y.tf)==t.end()) t.push_back(y.tf); return (int)t.size(); }
// Higher-timeframe trend: how many of 30m and up run with dir, and how many against.
static void TrTrendCount(const std::map<int,std::vector<TrBar>>& htf,int dir,int& with,int& against,int& loaded){
    with=0; against=0; loaded=0;
    for(const auto& q:htf){ const std::vector<TrBar>& b=q.second; const int n=(int)b.size(); if(n<50||q.first==15) continue; loaded++;
        double fast=b[0].c, slow=b[0].c; for(int i=1;i<n;i++){ fast+=(b[i].c-fast)*2.0/21.0; slow+=(b[i].c-slow)*2.0/51.0; }
        const double c=b[n-1].c; const int trend=(fast>slow&&c>slow)?1:((fast<slow&&c<slow)?-1:0); if(trend==dir) with++; else if(trend==-dir) against++; } }
// S&R gatekeeper: "" = allowed. A level ahead of the trade blocks it only when its zone strength reaches need.
// five = the major indicators' votes; one that votes against the trade supports the level.
static std::string TrSrWhy(const std::vector<TrLevel>& lv,const int (&five)[5],double price,int dir,double room,double tol,int need){
    if(need<=0) return std::string(); int backing=0; for(int i=0;i<5;i++) if(five[i]==-dir) backing++;
    for(const auto& v:lv){ if(!TrZoneTf(v.tf)) continue; const double ahead=dir>0?v.price-price:price-v.price; if(ahead<-0.25*room||ahead>room) continue;
        const int str=TrZoneTfs(lv,v.price,tol)+backing; if(str<need) continue;
        char m[200]; std::snprintf(m,sizeof m,"%s is at %s %.5g on the %s chart (only %.5g away, zone strength %d, needed %d)",dir>0?"the buy":"the sell",dir>0?"RESISTANCE":"SUPPORT",v.price,TrHtfTfName(v.tf),std::max(0.0,ahead),str,need); return m; }
    return std::string(); }
// Bias condition: +1 buy, -1 sell, 0 no bias set. need votes on one side and more than the other side.
static int TrBiasDir(int buy,int sell,int need){ if(need<=0) return 0; if(buy>=need&&buy>sell) return 1; if(sell>=need&&sell>buy) return -1; return 0; }
// Gold also needs the indicators to agree. Returns "" when allowed.
static std::string TrGoldVotes(const std::vector<TrBar>& b,const TrMask& mask,int dir,int pct){
    const double atr=TrAtr(b); if(atr<=0||b.size()<80) return "gold strict mode: not enough candles yet"; int yes=0,no=0;
    for(int i=0;i<kTrIndN;i++){ if(!(mask[i])) continue; const int v=kTrInd[i].fn(b,atr)*dir; if(v>0) yes++; else if(v<0) no++; }
    if(yes<3||yes*100<pct*(yes+no)) return "gold strict mode: indicators agree "+std::to_string(yes)+" against "+std::to_string(no)+" (needs at least 3 and "+std::to_string(pct)+"% agreement)";
    return std::string(); }
static const int kTrMajMin=8;            // the majority rule also needs this many indicators on the winning side
// Counts every switched-on indicator plus the 5 default ones. Indicators with no opinion on this candle are not counted.
static int TrMajorityDir(const std::vector<TrBar>& b,const TrMask& mask,int pct,int& yes,int& total){
    yes=0; total=0; if(b.size()<80) return 0; const double atr=TrAtr(b); if(atr<=0) return 0; int up=0,dn=0;
    for(int i=0;i<kTrIndN;i++){ if(!(mask[i])) continue; const int v=kTrInd[i].fn(b,atr); if(v>0) up++; else if(v<0) dn++; }
    int d[5]; TrDefaultVotes(b,d); for(int i=0;i<5;i++){ if(d[i]>0) up++; else if(d[i]<0) dn++; }
    yes=std::max(up,dn); total=up+dn; if(pct<=0||up==dn||yes<kTrMajMin||yes*100<pct*total) return 0; return up>dn?1:-1; }
// ---- Consensus override of a support / resistance block, and the multi-timeframe bounce.
static const int kTrBounceTfs=3;         // timeframes (of 15m, 30m, 1h, 4h, 1d, 1w) that must share the level
static const int kTrBounceDef=3;         // default indicators that must agree at the level
// Share of the indicators with an opinion that point dir, each weighted by how its earlier override trades ended. code = their journal letters.
static bool TrConsensus(const std::vector<TrBar>& b,const TrMask& mask,int dir,int& yes,int& total,std::string& code){
    yes=0; total=0; code.clear(); if(b.size()<80) return false; const double atr=TrAtr(b); if(atr<=0) return false; double wy=0,wt=0;
    for(int i=0;i<kTrIndN;i++){ if(!(mask[i])) continue; const int v=kTrInd[i].fn(b,atr); if(v==0) continue; double w=1.0; auto q=g_trOvStat.find(TrIndChar(i)); if(q!=g_trOvStat.end()&&q->second.n>=8){ const double r=(double)q->second.w/q->second.n; w=r<0.45?0.5:(r>=0.55?1.5:1.0); }
        total++; wt+=w; if(v==dir){ yes++; wy+=w; if(code.size()<12) code+=TrIndChar(i); } }
    int d[5]; TrDefaultVotes(b,d); for(int i=0;i<5;i++){ if(d[i]==0) continue; total++; wt+=1; if(d[i]==dir){ yes++; wy+=1; } }
    { int x[4]; TrBias4(b,x[0],x[1],x[2],x[3]); for(int i=0;i<4;i++){ if(x[i]==0) continue; total++; wt+=1; if(x[i]==dir){ yes++; wy+=1; } } }
    return g_trOvNeed>0&&yes>=std::max(2,g_tc.minScore)&&wy*100.0>=(double)g_trOvNeed*wt; }
// +1 buy off support, -1 sell off resistance, 0 none. Gatekeeper on: zone strength must reach need. Off: 3 of the 6 timeframes. In both cases and at least 3 of the 9 default indicators (the 5 plus ADX, MACD, moving average, OBV) agree there.
static int TrBounceDir(const std::vector<TrLevel>& all,double atr15,const std::vector<TrBar>& b,int need,std::string& why){
    if(b.size()<80) return 0; const double atr=TrAtr(b), price=b.back().c; if(atr<=0) return 0; double tol=0.5*atr;
    tol=std::max(tol,0.5*atr15);
    std::vector<TrLevel> lv; for(const auto& v:all) if(TrZoneTf(v.tf)) lv.push_back(v);
    int d[9]={0}; bool voted=false; int out=0; std::string text;
    for(const auto& x:lv){ if(std::fabs(x.price-price)>atr) continue; std::vector<int> tfs; for(const auto& y:lv) if(std::fabs(y.price-x.price)<=tol&&std::find(tfs.begin(),tfs.end(),y.tf)==tfs.end()) tfs.push_back(y.tf); if(need<=0&&(int)tfs.size()<kTrBounceTfs) continue;
        const int dir=b[b.size()-6].c>x.price?1:-1;               // came from above: support. From below: resistance.
        if(!voted){ int five[5]; TrDefaultVotes(b,five); for(int i=0;i<5;i++) d[i]=five[i]; TrBias4(b,d[5],d[6],d[7],d[8]); voted=true; } int yes=0; for(int i=0;i<9;i++) if(d[i]==dir) yes++; if(yes<kTrBounceDef) continue;
        if(need>0){ int back=0; for(int i=0;i<5;i++) if(d[i]==dir) back++; if((int)tfs.size()+back<need) continue; }
        if(out!=0&&out!=dir) return 0; out=dir; char m[160]; std::snprintf(m,sizeof m,"bounce off %s %.5g: %d of 6 timeframes and %d of 9 default indicators agree",dir>0?"SUPPORT":"RESISTANCE",x.price,(int)tfs.size(),yes); text=m; }
    why=text; return out; }
struct TrBiasSnap{ ULONGLONG at=0; unsigned epoch=0; int buy=0, sell=0; int five[5]={0,0,0,0,0}; };
struct TrLvlSnap{ ULONGLONG at=0; unsigned epoch=0; std::vector<TrLevel> lv; double atr15=0; };
static std::map<std::string,TrBiasSnap> g_trBiasSnap; static std::map<std::string,TrLvlSnap> g_trLvlSnap;
static bool TrSnapFresh(ULONGLONG at,unsigned epoch){ return at!=0&&epoch==g_trGateEpoch&&GetTickCount64()-at<kTrGateMs; }
static const TrBiasSnap& TrBiasRead(const std::string& key,const std::vector<TrBar>& b){
    TrBiasSnap& s=g_trBiasSnap[key]; if(TrSnapFresh(s.at,s.epoch)) return s; s=TrBiasSnap(); if(b.size()<80) return s;
    TrDefaultVotes(b,s.five); int x[4]; TrBias4(b,x[0],x[1],x[2],x[3]);
    for(int v:s.five){ if(v>0) s.buy++; else if(v<0) s.sell++; } for(int v:x){ if(v>0) s.buy++; else if(v<0) s.sell++; }
    s.at=GetTickCount64(); s.epoch=g_trGateEpoch; return s; }
static const TrLvlSnap& TrLvlRead(const std::string& sym,const std::map<int,std::vector<TrBar>>& htf){
    TrLvlSnap& s=g_trLvlSnap[sym]; if(TrSnapFresh(s.at,s.epoch)) return s; s=TrLvlSnap(); if(htf.empty()) return s;
    s.lv=TrHtfLevels(htf); auto f=htf.find(15); if(f!=htf.end()&&f->second.size()>=20) s.atr15=TrAtr(f->second);
    if(!s.lv.empty()){ s.at=GetTickCount64(); s.epoch=g_trGateEpoch; } return s; }
static std::string TrGateWhy(const TrSignal& sg){
    int own=0; for(auto& p:g_ts.pos) if(p.magic==kTrMagic) own++; int hour=(int)((g_ts.t/3600)%24); long long day=g_ts.t/86400;
    std::string why=TrAllow(g_tg,g_tc,g_ts.t,day,hour,g_ts.equity,own,g_ts.spread); if(why.empty()&&g_ts.real&&!g_trRealOk) why="real account not confirmed this session"; if(why.empty()&&!g_ts.liveOk) why="the bridge blocks real accounts (set Allow real account in its inputs)"; if(why.empty()&&!g_ts.algoOk) why="Algo Trading is switched off in MetaTrader 5";
    if(why.empty()&&!TrSpreadOk(g_ts.spread,g_ts.sp.point,sg.slDist,g_tc.maxSpreadShare)) why="the spread would cost too much of the stop distance ("+TrFmt(g_ts.spread*g_ts.sp.point,2)+" of "+TrFmt(sg.slDist,2)+")";
    if(why.empty()&&g_tc.newsBlock){ std::string nb=TrNewsBlock(TrAllEvents(),(long long)time(nullptr),g_tc.newsBefore,g_tc.newsAfter,TrSymCur(g_ts.symbol)); if(!nb.empty()) why=nb; }
    if(why.empty()&&g_tc.useBias&&g_trAvoidTo>0&&(long long)time(nullptr)>=g_trAvoidFrom&&(long long)time(nullptr)<=g_trAvoidTo) why=g_trAvoidWhy;
    if(why.empty()&&!sg.maj&&g_tc.useBias&&(TrIsGold(g_ts.symbol)||(TrRelFresh()&&g_ts.symbol==g_trRelSym))){ std::string src; double bi=TrBiasNow(src); std::string v=TrBiasVeto(bi,sg.dir,true); if(!v.empty()) why=v+" (from "+src+")"; }
    if(why.empty()&&!g_trWl.empty()&&!g_trWl.count(g_ts.symbol)) why="the symbol "+g_ts.symbol+" is not in your selected list";
    return why; }
static bool TrWithSym(const std::string& sym,const std::function<void()>& fn);
static std::vector<std::string> TrTargets();
// Why nothing is being traded: the last refused entry, how often each reason came up since the last order, and what is blocking right now.
static std::map<std::string,ULONGLONG> g_trCool; static std::map<std::string,int> g_trSkips; static std::string g_trLastSkip; static ULONGLONG g_trLastSkipAt=0, g_trLastOrderAt=0;
static void TrNoteSkip(const std::string& line,const std::string& why){ g_trLastSkip=line; g_trLastSkipAt=GetTickCount64(); size_t p=why.find(" ("); g_trSkips[p==std::string::npos?why:why.substr(0,p)]++; }
// Blocks that apply before any signal appears, checked with the symbol's data in g_ts. tag = short text for the overlay.
static std::string TrBlockNow(int tfm,std::string* tag){
    auto say=[&](const std::string& t,const std::string& l){ if(tag) *tag=t; return l; };
    TrGuard g=g_tg; int own=0; for(auto& p:g_ts.pos) if(p.magic==kTrMagic) own++;
    std::string a=TrAllow(g,g_tc,g_ts.t,g_ts.t/86400,(int)((g_ts.t/3600)%24),g_ts.equity,own,g_ts.spread); if(!a.empty()) return say("Blocked: "+a,a);
    if(!g_ts.algoOk) return say("Blocked: Algo Trading is off","Algo Trading is switched off in MetaTrader 5");
    if(!g_ts.liveOk||(g_ts.real&&!g_trRealOk)) return say("Blocked: real account not allowed","the real account is not allowed or not confirmed");
    auto it=g_ts.tf.find(tfm); if(it!=g_ts.tf.end()&&it->second.size()>=20){ double stop=g_tc.slPips*TrPipSize(g_ts.symbol,g_ts.sp.point); if(stop>0&&!TrSpreadOk(g_ts.spread,g_ts.sp.point,stop,g_tc.maxSpreadShare)){ double sp=g_ts.spread*g_ts.sp.point; std::string pct=std::to_string((int)(100.0*sp/stop+0.5));
                return say("Blocked: spread is "+pct+"% of a "+TrTfShort(tfm)+" stop","the spread ("+TrFmt(sp,2)+") is "+pct+"% of a "+TrTfShort(tfm)+" stop ("+TrFmt(stop,2)+"), the limit is "+std::to_string((int)(100.0*g_tc.maxSpreadShare+0.5))+"%. Every "+TrTfShort(tfm)+" entry is refused: use a longer timeframe for this symbol"); } }
    auto lo=g_trCool.find(g_ts.symbol+"|"+std::to_string(tfm)); ULONGLONG now=GetTickCount64(); if(lo!=g_trCool.end()&&now<lo->second) return say("Cooling down "+std::to_string((lo->second-now)/1000ull+1ull)+" s","cooling down after the last trade");
    if(tag) tag->clear(); return std::string(); }
static std::string TrPriceText(const std::string& sym,double v);
// The plan before the move: which side is building up, how far it is from the majority rule, and the nearest levels in the way. It is not a forecast of price.
static std::string TrPlanText(){
    std::string t="NEXT PLAN\n"; int rows=0; for(auto& sym:TrTargets()) TrWithSym(sym,[&]{
        auto hb=g_trHtf.find(g_ts.symbol); std::vector<TrLevel> lv; if(hb!=g_trHtf.end()) lv=TrHtfLevels(hb->second);
        double up=0,dn=0; for(auto& v:lv){ if(v.price>g_ts.ask&&(up==0||v.price<up)) up=v.price; if(v.price<g_ts.bid&&v.price>dn) dn=v.price; }
        if(up>0||dn>0) t+="  "+sym+": resistance "+(up>0?TrPriceText(sym,up):std::string("-"))+", support "+(dn>0?TrPriceText(sym,dn):std::string("-"))+"\n";
        for(int k=0;k<kTrTfN&&rows<10;k++){ if(!((g_tc.tfMask>>k)&1)) continue; auto q=g_ts.tf.find(kTrTfs[k].min); if(q==g_ts.tf.end()||q->second.size()<80) continue;
            const double atr=TrAtr(q->second); int a=0,b=0; for(int i=0;i<kTrIndN;i++){ if(!(g_tc.indMask[i])) continue; const int v=kTrInd[i].fn(q->second,atr); if(v>0) a++; else if(v<0) b++; } int d[5]; TrDefaultVotes(q->second,d); for(int i=0;i<5;i++){ if(d[i]>0) a++; else if(d[i]<0) b++; }
            const int yes=std::max(a,b), total=a+b; std::string say=std::string(a==b?"no side yet":a>b?"leaning BUY":"leaning SELL")+" ("+std::to_string(a)+" buy, "+std::to_string(b)+" sell)";
            if(g_trMajPct&&a!=b){ int need=0; while(yes+need<kTrMajMin||(yes+need)*100<g_trMajPct*(total+need)) need++; say+=need?", "+std::to_string(need)+" more for the majority rule":std::string(", majority reached"); }
            t+="  "+sym+" "+TrTfShort(kTrTfs[k].min)+": "+say+"\n"; rows++; } });
    if(!rows) t+="  Waiting for candles.\n"; return t; }
static std::string TrWhyNot(){
    std::string t="WHY NO TRADE\n"; int rows=0; for(auto& sym:TrTargets()) TrWithSym(sym,[&]{ for(int k=0;k<kTrTfN&&rows<14;k++){ if(!((g_tc.tfMask>>k)&1)) continue; std::string b=TrBlockNow(kTrTfs[k].min,nullptr); if(!b.empty()){ t+="  "+sym+" "+TrTfShort(kTrTfs[k].min)+": "+b+"\n"; rows++; } } });
    if(!rows) t+="  Nothing is blocking. The bot is waiting for enough indicators to agree on a new candle.\n";
    if(!g_trLastSkip.empty()) t+="  Last refused entry ("+std::to_string((GetTickCount64()-g_trLastSkipAt)/1000ull)+" s ago): "+g_trLastSkip+"\n";
    if(!g_trSkips.empty()){ t+="  Refused since the last order:"; for(auto& q:g_trSkips) t+="  "+q.first+" x"+std::to_string(q.second)+";"; t+="\n"; }
    return t; }
// After 15 minutes without an order the reasons are written to the log and kept for the Journal (no pop-up).
static std::vector<std::string> g_trIdle;
static fs::path TrIdleFile(){ return appDataDir()/"trading_idle.txt"; }
static void TrIdleLoad(){ static bool done=false; if(done) return; done=true; std::string all=TrReadAll(TrIdleFile()); size_t a=0; while(a<all.size()){ size_t e=all.find("\n\n",a); if(e==std::string::npos) e=all.size(); if(e>a) g_trIdle.push_back(all.substr(a,e-a)); a=e+2; } }
static void TrIdleTick(){ static ULONGLONG said=0; ULONGLONG now=GetTickCount64(); if(g_tc.mode!=1){ said=0; return; } if(!said) said=now; if(now-said<900000ull||(g_trLastOrderAt&&now-g_trLastOrderAt<900000ull)) return; said=now;
    std::string why=TrWhyNot(); for(auto& q:g_trTfWhy) why+="  "+TrTfShort(q.first)+": "+q.second+"\n";
    char at[32]=""; time_t t=time(nullptr); if(struct tm* m=localtime(&t)) std::strftime(at,sizeof at,"%Y-%m-%d %H:%M",m);
    while(!why.empty()&&why.back()=='\n') why.pop_back();
    TrIdleLoad(); g_trIdle.push_back(std::string(at)+"  no order for 15 minutes\n"+why); if(g_trIdle.size()>20) g_trIdle.erase(g_trIdle.begin()); std::string all; for(auto& x:g_trIdle) all+=x+"\n\n"; TrWriteAtomic(TrIdleFile(),all); TrLog("No order for 15 minutes. "+why); }
static std::string TrIdleText(){ TrIdleLoad(); std::string t="\nWHY THE BOT DID NOT TRADE (newest first)\n"; if(g_trIdle.empty()) return t+"  Nothing recorded yet. An entry is added after 15 minutes without an order while the bot is running.\n"; for(int i=(int)g_trIdle.size()-1,n=0;i>=0&&n<5;i--,n++) t+=g_trIdle[(size_t)i]+"\n\n"; return t; }
static std::string TrCoolKey(int tfMin){ return g_ts.symbol+"|"+std::to_string(tfMin); }
// Bot trades already open on the current symbol that were entered from this timeframe (the order comment ends in "-<timeframe>").
static int TrOpenOnTf(int tfMin){ int n=0; const std::string tail="-"+std::to_string(tfMin); for(auto& p:g_ts.pos) if(p.magic==kTrMagic&&p.symbol==g_ts.symbol&&p.comment.size()>=tail.size()&&p.comment.compare(p.comment.size()-tail.size(),tail.size(),tail)==0) n++; return n; }
static bool TrTryOpen(const TrSignal& sg,int tfMin){
    const char* dn=sg.dir>0?"BUY":"SELL"; std::string tfn=g_ts.symbol+" "+TrTfShort(tfMin); std::string why=TrGateWhy(sg);
    std::string ovCode; int ovYes=0;
    { const bool gold=!sg.maj&&g_trGoldPct>0&&TrIsGold(g_ts.symbol);
      static const std::vector<TrBar> nob; static const std::map<int,std::vector<TrBar>> none;
      auto q=g_ts.tf.find(tfMin); const std::vector<TrBar>& bars=q==g_ts.tf.end()?nob:q->second;
      auto hb=g_trHtf.find(g_ts.symbol); const std::map<int,std::vector<TrBar>>& htf=hb==g_trHtf.end()?none:hb->second;
      int with=0,against=0,loaded=0; TrTrendCount(htf,sg.dir,with,against,loaded);
      bool soft=why.empty();               // only Bias / S&R blocks can be outvoted, never the money limits
      if(why.empty()){
          const TrBiasSnap& bs=TrBiasRead(g_ts.symbol+"|"+std::to_string(tfMin),bars);
          const int bias=TrBiasDir(bs.buy,bs.sell,g_trBiasNeed);
          if(bias!=0&&bias!=sg.dir) why=std::string("Bias is ")+(bias>0?"BUY":"SELL")+" on "+TrTfShort(tfMin)+" ("+std::to_string(bias>0?bs.buy:bs.sell)+" of 9 agree), so this "+(sg.dir>0?"buy":"sell")+" waits";
          if(why.empty()&&g_trSrNeed>0&&!sg.bounce){
              const TrLvlSnap& ls=TrLvlRead(g_ts.symbol,htf);
              if(!loaded){ why="waiting for higher-timeframe candles from MetaTrader 5 (the bridge must be version 1.97)"; soft=false; }
              else why=TrSrWhy(ls.lv,bs.five,sg.dir>0?g_ts.ask:g_ts.bid,sg.dir,(sg.maj?0.5:1.0)*sg.slDist,std::max(0.5*TrAtr(bars),0.5*ls.atr15),g_trSrNeed); }
          if(why.empty()&&g_trBiasNeed>0&&!sg.maj&&TrTfSec(tfMin)<=900&&against>with) why="the higher timeframes are against it ("+std::to_string(with)+" agree, "+std::to_string(against)+" against)";
          if(why.empty()&&g_trBiasNeed>0&&!sg.maj&&!gold) why=TrDefaultWhy(bars,sg.dir,false);
      }
      if(!why.empty()&&soft){ int tot=0; if(TrConsensus(bars,g_tc.indMask,sg.dir,ovYes,tot,ovCode)){ TrLog(tfn+": consensus override, "+std::to_string(ovYes)+" of "+std::to_string(tot)+" voting indicators agree, so this is ignored: "+why); why.clear(); } else ovCode.clear(); }
      if(why.empty()&&gold&&loaded&&against>=with) why="gold strict mode: more higher timeframes must agree than disagree ("+std::to_string(with)+" agree, "+std::to_string(against)+" against)";
      if(why.empty()&&gold) why=bars.empty()?std::string("gold strict mode: no candles"):TrGoldVotes(bars,g_tc.indMask,sg.dir,g_trGoldPct);
      if(why.empty()&&gold) why=TrDefaultWhy(bars,sg.dir,true); }
    if(why.empty()&&g_trSurge&&TrTfSec(tfMin)<=900){ auto sv=g_ts.surge.find(g_ts.symbol); if(sv!=g_ts.surge.end()&&sv->second.active){ why="volume surge on "+g_ts.symbol+" (x"+TrFmt(sv->second.ratio,1)+", one direction): scalping is too risky right now"; static ULONGLONG said=0; ULONGLONG nw=GetTickCount64(); if(nw-said>60000ull){ said=nw; TrLog("VOLUME SURGE on "+g_ts.symbol+": all scalping entries are paused until it calms down."); } } }
    if(why.empty()&&TrOpenOnTf(tfMin)>=g_trPerTf) why="the most trades for this timeframe are already open ("+std::to_string(g_trPerTf)+")";
    if(why.empty()){ auto lo=g_trCool.find(TrCoolKey(tfMin)); ULONGLONG nowt=GetTickCount64(); if(lo!=g_trCool.end()&&nowt<lo->second) why="it is cooling down after the last trade on "+tfn+" ("+std::to_string((lo->second-nowt)/1000ull+1ull)+" s left)"; }
    if(why.empty()&&g_trQual&&!sg.maj){ std::vector<std::pair<std::string,int>> op; for(auto& ps:g_ts.pos){ if(ps.magic!=kTrMagic||ps.symbol==g_ts.symbol) continue; std::pair<std::string,int> x(ps.symbol,ps.type==0?1:-1); if(std::find(op.begin(),op.end(),x)==op.end()) op.push_back(x); } why=TrExposureWhy(op,g_ts.symbol,sg.dir); }
    if(!why.empty()){ g_trWhy=tfn+": a "+dn+" setup was skipped: "+why; TrNoteSkip(g_trWhy,why); TrLog(g_trWhy); return false; }
    double rr=0, lots=TrLot(g_ts.equity,g_tc,g_ts.sp,sg.slDist,rr); if(lots<=0){ g_trWhy=tfn+": a "+dn+" setup was skipped: the smallest lot would risk too much"; TrNoteSkip(g_trWhy,"the smallest lot would risk too much"); TrLog(g_trWhy); return false; }
    if(g_tc.math&&g_tc.lotFixed<=0){ std::string dw; double fac=TrDefensive(g_tg,sg.ev,dw); double trimmedLot=TrScaleLot(lots,fac,g_ts.sp,g_tc.minLot); if(trimmedLot<lots){ rr*=trimmedLot/lots; lots=trimmedLot; TrLog("Smaller size ("+TrFmt(lots,2)+" lot) because "+dw+"."); } }
    double entry=sg.dir>0?g_ts.ask:g_ts.bid; double sl=sg.slDist>0?entry-sg.dir*sg.slDist:0.0, tp=sg.tpDist>0?entry+sg.dir*sg.tpDist:0.0;
    std::string code=sg.code; if(!ovCode.empty()) code=std::string(sg.dir>0?"BO":"SO")+"-"+ovCode+"-"+std::to_string(ovYes); { auto cv=TrSplit(code,'-'); if(cv.size()>=3){ int fixed=6+(int)cv[0].size()+(int)cv[2].size()+(int)std::to_string(tfMin).size(); int room=std::max(1,31-fixed); if((int)cv[1].size()>room) cv[1].resize((size_t)room); code=cv[0]+"-"+cv[1]+"-"+cv[2]; } }
    TrSendLine(TrCmdOpen(TrNewId(),sg.dir,lots,sl,tp,"PG-"+code+"-"+std::to_string(tfMin),g_ts.symbol)); g_tg.tradesToday++; g_trCool[TrCoolKey(tfMin)]=GetTickCount64()+std::max<ULONGLONG>(15000ull,3000ull*(ULONGLONG)TrTfSec(tfMin)); g_trLastOrderAt=GetTickCount64(); g_trSkips.clear();
    g_trWhy=tfn+": "+dn+" sent: "+sg.why; TrLog(tfn+" "+dn+" "+TrFmt(lots,2)+" lot, stop "+TrFmt(sl,2)+", target "+TrFmt(tp,2)+", risk "+TrFmt(rr,2)+" %. Reason: "+sg.why); g_hudSigSym=g_ts.symbol; return true; }
// The bot can scan several symbols: the bridge sends candles for every symbol in the selected list, and the decision code runs once per symbol with that symbol's data swapped in.
static void TrSwapSym(TrXSym& xs){ std::swap(g_ts.symbol,xs.symbol); std::swap(g_ts.bid,xs.bid); std::swap(g_ts.ask,xs.ask); std::swap(g_ts.spread,xs.spread); std::swap(g_ts.sp,xs.sp); std::swap(g_ts.tf,xs.tf); }
static int g_trSwapped=0;   // another symbol is swapped in: the fast feed must wait
static bool TrWithSym(const std::string& sym,const std::function<void()>& fn){ if(sym.empty()||sym==g_ts.symbol){ fn(); return true; } auto it=g_ts.x.find(sym); if(it==g_ts.x.end()||it->second.tf.empty()) return false; TrSwapSym(it->second); g_trSwapped++; fn(); g_trSwapped--; auto it2=g_ts.x.find(sym); if(it2!=g_ts.x.end()) TrSwapSym(it2->second); return true; }
static int TrRank(const std::string& s){ if(TrIsGold(s)) return 0; return s.find("BTC")!=std::string::npos?1:2; }   // Gold, then BTC, then the rest
static std::vector<std::string> TrTargets(){ std::vector<std::string> v; if(g_trWl.empty()) v.push_back(g_ts.symbol); else for(auto& q:g_trWl) v.push_back(q); std::stable_sort(v.begin(),v.end(),[](const std::string& a,const std::string& b){ return TrRank(a)<TrRank(b); }); return v; }
// Dry-run scans for the Dashboard. Nothing is ever sent to MetaTrader 5 from here.
static void TrScanShow(bool indicators){
    std::string t; int tfs=0;
    for(auto& tsym:TrTargets()){ t+="=== "+tsym+" ===\n"; if(!TrWithSym(tsym,[&]{
    for(int k=0;k<kTrTfN;k++){ if(!((g_tc.tfMask>>k)&1)) continue; tfs++; auto it=g_ts.tf.find(kTrTfs[k].min);
        t+=std::string(kTrTfs[k].group)+"  "+kTrTfs[k].name+"\n";
        if(it==g_ts.tf.end()||it->second.size()<80){ t+="    not enough candles yet ("+std::to_string(it==g_ts.tf.end()?0:(int)it->second.size())+" of 80 needed)\n"; continue; }
        const std::vector<TrBar>& b=it->second; double atr=TrAtr(b);
        if(indicators){ int up=0,dn=0,off=0; std::string lines; for(int i=0;i<kTrIndN;i++){ if(!(g_tc.indMask[i])){ off++; continue; } int v=kTrInd[i].fn(b,atr); if(v>0) up++; else if(v<0) dn++; if(v!=0) lines+=std::string("    ")+(v>0?"BUY   ":"SELL  ")+kTrInd[i].name+"\n"; }
            t+="    votes: "+std::to_string(up)+" buy, "+std::to_string(dn)+" sell, "+std::to_string(kTrIndN-off-up-dn)+" no opinion, "+std::to_string(off)+" switched off\n"+lines; }
        else { TrSignal sg=TrDecide(b,TrCfgFor(g_ts.symbol)); if(sg.dir==0) t+="    no signal: "+sg.why+"\n"; else { std::string gate=TrGateWhy(sg); t+=std::string("    ")+(sg.dir>0?"BUY":"SELL")+" signal ("+std::to_string(sg.score)+" agree): "+sg.why+"\n    "+(gate.empty()?std::string("all safety checks pass - the bot would send it"):"the bot would NOT send it: "+gate)+"\n"; } } }
    })) t+="    no candles yet for this symbol (it is sent by the bridge a few seconds after you pick it)\n"; }
    if(!tfs) t="No timeframe is switched on.\n";
    g_trScanText=std::string(indicators?"SCAN INDICATORS":"SCAN SIGNALS")+"  (a check only, no order is placed)\n"+t+"\n"; g_trScanAt=GetTickCount64(); g_trShown[0].clear(); TrRefresh(); }
// ---- Candle replay: what the indicators would have said on candles Poneglyph already holds (previous day's session until now).
struct TrRep{ int n=0,w=0; };
struct TrRepOut{ int candles=0,sigs=0,sigW=0,held=0; long long from=0,to=0; std::map<char,TrRep> ind; std::map<int,std::map<char,TrRep>> indTf; };
static std::map<std::string,std::map<int,std::map<char,TrRep>>> g_trRCell; static std::map<std::string,TrMask> g_trPrimMask;
static std::map<std::string,TrMask> g_trEdgeMask; static ULONGLONG g_trTrainAt=0; static std::string g_trTrainTxt;
static long long TrPrevDayStart(){ long long tt=g_ts.t>0?g_ts.t:(long long)time(nullptr); return (tt/86400-1)*86400; }
static std::string TrClk(long long tt){ long long z=tt/86400+719468; long long era=(z>=0?z:z-146096)/146097; unsigned doe=(unsigned)(z-era*146097); unsigned yoe=(doe-doe/1460+doe/36524-doe/146096)/365; long long y=(long long)yoe+era*400; unsigned doy=doe-(365*yoe+yoe/4-yoe/100); unsigned mp=(5*doy+2)/153; unsigned d=doy-(153*mp+2)/5+1; unsigned m=mp<10?mp+3:mp-9; if(m<=2) y++; char b[48]; int s=(int)(tt%86400); std::snprintf(b,sizeof b,"%04d-%02u-%02u %02d:%02d",(int)y,m,d,s/3600,s%3600/60); return b; }
static std::string TrPct(int w,int n){ return n>0?std::to_string((int)(100.0*w/n+0.5))+"%":std::string("-"); }
static void TrReplaySym(TrRepOut& o){
    const int H=4; const long long from=TrPrevDayStart();
    for(int k=0;k<kTrTfN;k++){ if(!((g_tc.tfMask>>k)&1)) continue; auto it=g_ts.tf.find(kTrTfs[k].min); if(it==g_ts.tf.end()) continue; const std::vector<TrBar>& b=it->second; int n=(int)b.size(); o.held+=n; if(n<80+H+2) continue;
        int first=n; for(int i=0;i<n;i++) if(b[(size_t)i].t>=from){ first=i; break; } int last=n-1-H; int i0=std::max(80,first); if(last-i0>300) i0=last-300; if(i0>last) continue;
        if(o.from==0||b[(size_t)i0].t<o.from) o.from=b[(size_t)i0].t; if(b[(size_t)last].t>o.to) o.to=b[(size_t)last].t;
        for(int i=i0;i<=last;i++){ std::vector<TrBar> pre(b.begin(),b.begin()+(long)i+1); double atr=TrAtr(pre); double mv=b[(size_t)(i+H)].c-b[(size_t)i].c;
            for(int j=0;j<kTrIndN;j++){ if(!(g_tc.indMask[j])) continue; int v=kTrInd[j].fn(pre,atr); if(v==0) continue; TrRep& r=o.ind[TrIndChar(j)]; r.n++; if(mv*v>0) r.w++; TrRep& r2=o.indTf[kTrTfs[k].min][TrIndChar(j)]; r2.n++; if(mv*v>0) r2.w++; }
            TrSignal sg=TrDecide(pre,TrCfgFor(g_ts.symbol)); o.candles++; if(sg.dir!=0){ o.sigs++; if(mv*sg.dir>0) o.sigW++; } } } }
static std::string TrRanked(const std::map<char,TrRep>& m,int top,bool best){
    std::vector<std::pair<double,int>> v; for(int j=0;j<kTrIndN;j++){ auto it=m.find(TrIndChar(j)); if(it==m.end()||it->second.n<8) continue; v.push_back({(double)it->second.w/(double)it->second.n,j}); }
    std::sort(v.begin(),v.end(),[&](const std::pair<double,int>& a,const std::pair<double,int>& b){ return best?a.first>b.first:a.first<b.first; }); std::string s; for(int i=0;i<(int)v.size()&&i<top;i++){ const TrRep& r=m.find(TrIndChar(v[(size_t)i].second))->second; s+=(s.empty()?"":", ")+std::string(kTrInd[v[(size_t)i].second].name)+" "+TrPct(r.w,r.n)+" ("+std::to_string(r.n)+")"; } return s.empty()?std::string("not enough data yet"):s; }
static void TrScanMarkets(){
    struct Row{ std::string sym,txt; int up=0,dn=0; double px=0; };
    std::vector<Row> rows; int enabled=0; for(int i=0;i<kTrIndN;i++) if(g_tc.indMask[i]) enabled++;
    for(auto& tsym:TrTargets()){ Row r; r.sym=tsym; bool ok=TrWithSym(tsym,[&]{ r.px=g_ts.bid; int tfs=0;
        for(int k=0;k<kTrTfN;k++){ if(!((g_tc.tfMask>>k)&1)) continue; auto it=g_ts.tf.find(kTrTfs[k].min); if(it==g_ts.tf.end()||it->second.size()<80) continue; tfs++; const std::vector<TrBar>& b=it->second; double atr=TrAtr(b); int up=0,dn=0;
            for(int i=0;i<kTrIndN;i++){ if(!(g_tc.indMask[i])) continue; int v=kTrInd[i].fn(b,atr); if(v>0) up++; else if(v<0) dn++; } r.up+=up; r.dn+=dn; TrSignal sg=TrDecide(b,TrCfgFor(g_ts.symbol));
            r.txt+="      "+std::string(kTrTfs[k].name)+": "+std::to_string(up)+" buy / "+std::to_string(dn)+" sell votes"+(sg.dir==0?"  - no setup":std::string("  - ")+(sg.dir>0?"BUY":"SELL")+" setup ("+std::to_string(sg.score)+" agree)")+"\n"; }
        if(!tfs) r.txt="      not enough candles yet on the active timeframes\n"; });
        if(!ok) r.txt="      no candles yet for this symbol (the bridge sends them a few seconds after you pick it)\n"; rows.push_back(r); }
    std::sort(rows.begin(),rows.end(),[](const Row& a,const Row& b){ return std::abs(a.up-a.dn)>std::abs(b.up-b.dn); });
    std::string t="SCAN MARKETS  (the symbols you picked in Setup, every active timeframe, "+std::to_string(enabled)+" indicators on; a check only, no order is placed)\nStrongest lean first.\n\n";
    for(auto& r:rows){ std::string lean=r.up==r.dn?"no lean":r.up>r.dn?"leans BUY":"leans SELL"; t+="  "+r.sym+(r.px>0?"   "+TrFmt(r.px,r.px>=1000?2:r.px>=10?3:5):std::string())+"   "+std::to_string(r.up)+" buy / "+std::to_string(r.dn)+" sell votes   "+lean+"\n"+r.txt; }
    g_trScanText=t+"\n"; g_trScanAt=GetTickCount64(); g_trShown[0].clear(); TrRefresh(); }
static void TrScanCandles(){
    int enabled=0; for(int i=0;i<kTrIndN;i++) if(g_tc.indMask[i]) enabled++;
    std::string t="SCAN CANDLES  (candles from the start of yesterday's session until now, "+std::to_string(enabled)+" indicators on, each setup judged 4 candles later; a check only, no order is placed)\nWindow starts "+TrClk(TrPrevDayStart())+" (broker time). Only candles MetaTrader 5 has sent are used, so fast timeframes cover less than a day.\n\n";
    int any=0; for(auto& tsym:TrTargets()){ TrRepOut o; bool ok=TrWithSym(tsym,[&]{ TrReplaySym(o); }); t+="  "+tsym+"\n"; if(!ok||o.candles==0){ t+="      not enough candles yet (80 are needed on a timeframe)\n"; continue; } any++;
        t+="      "+std::to_string(o.candles)+" candles replayed ("+TrClk(o.from)+" to "+TrClk(o.to)+" broker time), "+std::to_string(o.held)+" candles held\n      the vote engine would have fired "+std::to_string(o.sigs)+" setups; "+std::to_string(o.sigW)+" moved the right way ("+TrPct(o.sigW,o.sigs)+")\n      best indicators: "+TrRanked(o.ind,3,true)+"\n      weakest: "+TrRanked(o.ind,2,false)+"\n"; }
    if(!any) t+="No symbol has enough candles yet.\n"; t+="\nThis is history, not a promise: a past hit rate does not guarantee the next trade.\n"; g_trScanText=t; g_trScanAt=GetTickCount64(); g_trShown[0].clear(); TrRefresh(); }
static void TrTrain(bool manual){
    std::map<char,TrStat> by; TrStat all; std::vector<std::string> last; TrStats(by,all,last); std::string out; int done=0, lessons=0; std::string brain;
    for(auto& sym:TrTargets()){ TrRepOut o; bool ok=TrWithSym(sym,[&]{ TrReplaySym(o); }); if(!ok||o.candles==0){ out+="  "+sym+": no candles to learn from yet\n"; continue; }
        g_trRCell[sym]=o.indTf; const std::map<char,TrStat>* js=nullptr; auto jt=g_trBySym.find(sym); if(jt!=g_trBySym.end()) js=&jt->second; TrMask mask=g_tc.indMask; int dropped=0; std::map<char,TrRep> comb;
        for(int j=0;j<kTrIndN;j++){ if(!(g_tc.indMask[j])) continue; char ch=TrIndChar(j); double n=0,w=0; auto r=o.ind.find(ch); if(r!=o.ind.end()){ n+=r->second.n; w+=r->second.w; } if(js){ auto q=js->find(ch); if(q!=js->end()){ n+=3.0*q->second.n; w+=3.0*q->second.w; } }
            if(n>0){ TrRep cr; cr.n=(int)(n+0.5); cr.w=(int)(w+0.5); comb[ch]=cr; } if(n>=15.0&&w/n<0.45){ mask.reset(j); dropped++; } }
        int left=0; for(int j=0;j<kTrIndN;j++) if(mask[j]) left++; if(left<3){ mask=g_tc.indMask; dropped=0; }
        { std::vector<std::pair<double,int>> pv; for(int j=0;j<kTrIndN;j++){ if(!(mask[j])) continue; auto q=comb.find(TrIndChar(j)); if(q==comb.end()||q->second.n<8) continue; double r0=(double)q->second.w/(double)q->second.n; if(r0>=0.55) pv.push_back({r0,j}); } std::sort(pv.begin(),pv.end(),[](const std::pair<double,int>& a,const std::pair<double,int>& b){ return a.first>b.first; }); TrMask pm; for(size_t q=0;q<pv.size()&&q<3;q++) pm.set(pv[q].second); g_trPrimMask[sym]=pm; }
        g_trEdgeMask[sym]=mask; done++; if(jt!=g_trBySym.end()) lessons+=g_trSymAll[sym].n;
        out+="  "+sym+": "+std::to_string(o.candles)+" candles replayed, vote engine "+TrPct(o.sigW,o.sigs)+" right on "+std::to_string(o.sigs)+" setups"+(js?", "+std::to_string(g_trSymAll[sym].n)+" real trades":std::string())+"\n      best: "+TrRanked(comb,3,true)+"\n      weakest: "+TrRanked(comb,2,false)+"\n      "+(dropped>0?"Poneglyph Edge: "+std::to_string(dropped)+" weak indicators rest for this symbol, "+std::to_string(left)+" stay on":"Poneglyph Edge: all enabled indicators stay on")+"\n";
        brain+=" "+sym+": best "+TrRanked(comb,2,true)+"; "+std::to_string(left)+" indicators kept."; }
    if(!done){ if(manual) g_trTrainTxt="Not trained: no symbol has enough candles yet (80 are needed on an active timeframe).\n"; if(manual){ TrLog("Training: no candles to learn from yet."); g_trShown[6].clear(); TrRefresh(); } return; }
    g_trTrainAt=GetTickCount64(); g_trTrainTxt="Trained "+TrClk((long long)time(nullptr))+" UTC ("+std::string(manual?"you pressed Train":"automatic")+")\n"+out; TrLog(std::string("Training finished for ")+std::to_string(done)+" symbol(s).");
    { static ULONGLONG lastBrain=0; ULONGLONG now=GetTickCount64(); if(manual||!lastBrain||now-lastBrain>1800000ull){ lastBrain=now; std::string sum="Trading bot training: indicator hit rates on recent candles and real trades."+brain+" Advice only: the bot only rests an indicator for a symbol, it never starts trades by itself.";
        BrainLearn("What did the trading bot learn about each symbol?",sum); std::error_code ec; fs::path bd=appDataDir()/"Brain"; fs::create_directories(bd,ec); std::ofstream o(bd/"trading_lessons.tsv",std::ios::app); if(o) o<<ProjDate((long long)time(nullptr))<<"\ttrading\t"<<sum<<"\n"; } }
    (void)lessons; g_trShown[6].clear(); TrRefresh(); }
static TrCfg TrCfgFor(const std::string& sym){ TrCfg c=g_tc; { double pt=0; if(sym==g_ts.symbol) pt=g_ts.sp.point; else { auto x=g_ts.x.find(sym); if(x!=g_ts.x.end()) pt=x->second.sp.point; } c.pip=TrPipSize(sym,pt); } if(g_trAutoTrain){ auto it=g_trEdgeMask.find(sym); if(it!=g_trEdgeMask.end()) c.indMask=it->second; auto pi=g_trPrimMask.find(sym); if(pi!=g_trPrimMask.end()) c.primMask=pi->second&c.indMask; } return c; }
static void TrTrainTick(){ if(!g_trAutoTrain||!g_trConn) return; static ULONGLONG tryAt=0; ULONGLONG now=GetTickCount64(); if(now<tryAt) return; TrTrain(false); tryAt=now+(g_trTrainAt?600000ull:30000ull); }
// The bridge keeps its own copies of the biggest lot, most open trades and daily loss limit (0 = no limit). They follow the panel, so 'No limit' really means none.
static void TrSetupPoll();
static void TrSyncWl(){ static std::string last; static ULONGLONG at=0; std::string wl; int n=0; if(!g_trWl.empty()) for(auto& q:TrTargets()){ if(q==g_ts.symbol) continue; if(n++>=20) break; wl+=(wl.empty()?"":",")+q; } std::string keys; std::set<int> ks; for(int k=0;k<kTrTfN;k++) if((g_tc.tfMask>>k)&1){ ks.insert(kTrTfs[k].min); int cs=TrTfSec(kTrTfs[k].min); static const int ctx[7]={1,3,5,15,60,240,1440}; for(int c:ctx) if(TrTfSec(c)>=cs*8){ ks.insert(c); break; } } for(int c0:{5,15,60}) ks.insert(c0); for(int kk:ks) keys+=(keys.empty()?"":",")+std::to_string(kk);
    std::string sig=wl+"|"+keys; ULONGLONG now=GetTickCount64(); if(sig==last&&now-at<120000ull) return; last=sig; at=now; TrSendLine(std::to_string(TrNewId())+"|WL|"+sig+"\n"); }
static void TrSyncCfg(){ static std::string last; static ULONGLONG at=0; double ml=g_tc.maxLot>=1e5?0.0:g_tc.maxLot; double mo=g_tc.maxOpen>=1000000000?0.0:(double)g_tc.maxOpen; double dl=g_tc.dailyLossPct>=1e8?0.0:g_tc.dailyLossPct; int ar=(g_ts.real&&g_trRealOk)?1:0;
    std::string sig=TrFmt(ml,4)+"|"+TrFmt(mo,0)+"|"+TrFmt(dl,3)+"|"+std::to_string(ar)+"|"+std::to_string(g_trHold?1:0)+"|"+std::to_string(g_trTrail?1:0)+"|"+std::to_string(g_trRun?1:0); ULONGLONG now=GetTickCount64(); if(sig==last&&now-at<120000ull) return; last=sig; at=now; TrSendLine(std::to_string(TrNewId())+"|CFG|"+sig+"\n"); }
static std::set<std::string> g_trXWarned;
static void TrFixPoll(); static void TrWatchdog(); static void TrAudit(); static void TrBridgeUpdateTick(); static void TrFixTick(bool connected); static void TrFixStart(bool manual); static void TrStartStop();
// Decides for the symbol that is currently swapped into g_ts.
// ---- Expected-value gate: a trade is only allowed when signals like it have earned more than the spread costs.
static std::map<std::string,TrCal> g_trCal; static std::string g_trMathLast; static std::set<std::string> g_trCalDone;
// Candle history: up to 1500 candles per symbol and timeframe, kept in trading_history.tsv so it survives a restart.
static std::map<std::string,std::vector<TrBar>> g_trHist;
static std::string TrHistKey(const std::string& sym,int tf){ return g_ts.server+"\t"+sym+"\t"+std::to_string(tf); }
static void TrHistLoad(){ std::ifstream f(appDataDir()/"trading_history.tsv"); std::string line;
    while(std::getline(f,line)){ std::vector<std::string> v=TrSplit(line,'\t'); if(v.size()<8) continue; TrBar b; b.t=std::strtoll(v[3].c_str(),nullptr,10); b.o=TrNum(v,4); b.h=TrNum(v,5); b.l=TrNum(v,6); b.c=TrNum(v,7); auto& h=g_trHist[v[0]+"\t"+v[1]+"\t"+v[2]]; if(h.empty()||b.t>h.back().t) h.push_back(b); } }
static void TrHistSave(){ fs::path p=appDataDir()/"trading_history.tsv", tmp=appDataDir()/"trading_history.tmp"; { std::ofstream f(tmp,std::ios::trunc); if(!f) return; char n[200];
        for(auto& q:g_trHist) for(auto& b:q.second){ std::snprintf(n,sizeof n,"\t%lld\t%.10g\t%.10g\t%.10g\t%.10g\n",b.t,b.o,b.h,b.l,b.c); f<<q.first<<n; } } std::error_code ec; fs::rename(tmp,p,ec); }
// The replay runs on its own thread with copies of the data, so the window never stalls. One symbol at a time.
struct TrCalJob{ std::string sym; TrCfg cfg; std::vector<std::pair<int,std::vector<TrBar>>> tfs; std::vector<TrExitRules> rules; std::map<std::string,TrCal> out; };
static std::mutex g_trCalMu; static std::shared_ptr<TrCalJob> g_trCalResult; static std::atomic<bool> g_trCalBusy{false};
static void TrCalWork(std::shared_ptr<TrCalJob> j){
    for(size_t k=0;k<j->tfs.size();k++){ TrCal rg[4]; TrCalReplay(j->tfs[k].second,j->cfg,rg,j->rules[k]); std::string base=j->sym+"|"+std::to_string(j->tfs[k].first)+"|"; for(int r=0;r<4;r++){ j->out[base+std::to_string(r)]=rg[r]; TrCalAdd(j->out[base+"*"],rg[r]); TrCalAdd(j->out[j->sym+"|*|*"],rg[r]); } }
    { std::lock_guard<std::mutex> lk(g_trCalMu); g_trCalResult=j; } g_trCalBusy=false; }
// Every 5 s until all symbols are measured, then once a minute.
static void TrCalibTick(){
    static ULONGLONG at=0, savedAt=0; static size_t rot=0; static bool loaded=false; ULONGLONG now=GetTickCount64();
    std::shared_ptr<TrCalJob> done; { std::lock_guard<std::mutex> lk(g_trCalMu); done.swap(g_trCalResult); }
    if(done){ for(auto i=g_trCal.begin();i!=g_trCal.end();){ if(i->first.rfind(done->sym+"|",0)==0) i=g_trCal.erase(i); else ++i; } for(auto& q:done->out) g_trCal[q.first]=q.second; g_trCalDone.insert(done->sym); }
    if(!g_tc.math||!g_trConn||g_trCalBusy||now<at) return; std::vector<std::string> tg=TrTargets(); if(tg.empty()) return;
    if(!loaded){ loaded=true; TrHistLoad(); savedAt=now; }
    at=now+(g_trCalDone.size()>=tg.size()?60000ull:5000ull); std::string sym=tg[rot++%tg.size()]; auto job=std::make_shared<TrCalJob>(); job->sym=sym; job->cfg=TrCfgFor(sym);
    TrWithSym(sym,[&]{ for(int k=0;k<kTrTfN;k++){ if(!((g_tc.tfMask>>k)&1)) continue; int key=kTrTfs[k].min; auto it=g_ts.tf.find(key); if(it==g_ts.tf.end()||it->second.empty()) continue;
        std::vector<TrBar>& h=g_trHist[TrHistKey(sym,key)]; TrHistMerge(h,it->second,1500); if(h.size()<82) continue;
        TrExitRules x; x.spread=g_ts.spread*g_ts.sp.point; x.tfSec=TrTfSec(key); x.holdSecs=g_trHold?TrHoldSecsOf(key):0; x.stepDist=TrStepPips(key)*TrPipSize(sym,g_ts.sp.point); x.trail=g_trTrail; x.run=g_trRun; job->tfs.push_back({key,h}); job->rules.push_back(x); } });
    if(now-savedAt>600000ull){ savedAt=now; TrHistSave(); }
    if(job->tfs.empty()) return; g_trCalBusy=true; std::thread(TrCalWork,job).detach(); }
// Empty = allowed (the reason text then carries the numbers). Runs with the symbol's data loaded in g_ts.
static std::string TrMathGate(const std::string& sym,int tf,const std::vector<TrBar>& b,TrSignal& sg){
    const int reg=TrRegime(b); std::string keys[3]={sym+"|"+std::to_string(tf)+"|"+std::to_string(reg),sym+"|"+std::to_string(tf)+"|*",sym+"|*|*"}; const TrCal* c=nullptr; int used=0;
    for(int i=0;i<3;i++){ auto it=g_trCal.find(keys[i]); if(it!=g_trCal.end()&&it->second.n>=20){ c=&it->second; used=i; break; } }
    std::string head=sym+" "+TrTfShort(tf)+" "+TrRegimeName(reg)+": "; if(!c){ g_trMathLast=head+"not enough past signals to judge (20 needed), the gate stays open"; return std::string(); }
    double ev=TrExpect(*c);   // the replay already paid the spread and used the same holding and trailing rules
    char m[200]; std::snprintf(m,sizeof m,"average result after spread %+.0f%% of the stop distance (%d past signals%s, won %d%%, at least %d%% likely)",ev*100.0,c->n,used==0?"":used==1?" of any regime":" of all timeframes",(int)(100.0*c->w/c->n+0.5),(int)(100.0*TrWilsonLow(c->w,c->n)+0.5));
    g_trMathLast=head+m; if(TrClearlyLosing(*c)) return std::string("signals like this have clearly lost: ")+m; sg.ev=ev; sg.why+="  ["+std::string(m)+"]"; return std::string(); }   // a thin or slightly negative estimate only makes the trade smaller
static std::string TrMathText(){ if(!g_tc.math) return std::string("Math layer: off\n"); std::string t="Math layer: regime weighting and expected-value gate on, "+std::to_string(g_trCalDone.size())+" symbol(s) measured (replay includes spread, holding time and step trailing)"; if(!g_trMathLast.empty()) t+="\n   last check: "+g_trMathLast; return t+"\n"; }
static void TrDecideSymbol(bool isChart){
    for(int k=0;k<kTrTfN;k++){ int tm=kTrTfs[k].min; std::string lk=g_ts.symbol+"|"+std::to_string(tm); bool on=((g_tc.tfMask>>k)&1)!=0; auto it=g_ts.tf.find(tm);
        if(it==g_ts.tf.end()||it->second.empty()){ if(on&&isChart) g_trTfWhy[tm]="waiting for MetaTrader 5 to send these candles"; continue; }
        long long lb=it->second.back().t; auto li=g_trTfLast.find(lk); if(li==g_trTfLast.end()){ g_trTfLast[lk]=lb; if(on&&isChart) g_trTfWhy[tm]="watching, waiting for the next candle"; continue; }
        if(lb==li->second) continue; li->second=lb; if(!on) continue;
        TrSignal sg=TrDecide(it->second,TrCfgFor(g_ts.symbol)); if(sg.dir!=0&&g_trQual){ std::string vq=TrQualityVeto(it->second,tm,g_ts.tf,sg.dir); if(!vq.empty()){ sg.why="held back, "+vq; sg.dir=0; } } if(sg.dir!=0&&g_tc.math){ std::string mv=TrMathGate(g_ts.symbol,tm,it->second,sg); if(!mv.empty()){ sg.why="held back, "+mv; sg.dir=0; } } std::string tfn=(isChart?std::string():g_ts.symbol+" ")+kTrTfs[k].name; std::string wy;
        { int yes=0,total=0; const TrCfg mc=TrCfgFor(g_ts.symbol); const int md=TrMajorityDir(it->second,g_tc.indMask,g_trMajPct,yes,total);
          if(md!=0){ const std::string seen=sg.why; sg=TrSignal(); sg.dir=md; sg.maj=true; sg.score=yes; sg.slDist=mc.slPips*mc.pip; sg.tpDist=mc.tpPips*mc.pip; sg.why="majority rule: "+std::to_string(yes)+" of "+std::to_string(total)+" indicators agree"; { int y2=0,t2=0; std::string cd; TrConsensus(it->second,g_tc.indMask,md,y2,t2,cd); sg.code=std::string(1,md>0?'B':'S')+"-"+cd+"-"+std::to_string(yes); } } }
        { auto hb=g_trHtf.find(g_ts.symbol); std::string bw; int bd=0; if(hb!=g_trHtf.end()){ const TrLvlSnap& ls=TrLvlRead(g_ts.symbol,hb->second); bd=TrBounceDir(ls.lv,ls.atr15,it->second,g_trSrNeed,bw); }
          if(bd!=0){ int y2=0,t2=0; std::string cd; const bool against=sg.dir==-bd&&TrConsensus(it->second,g_tc.indMask,sg.dir,y2,t2,cd);      // an override-level consensus the other way wins
            if(!against){ const TrCfg bc=TrCfgFor(g_ts.symbol); TrConsensus(it->second,g_tc.indMask,bd,y2,t2,cd); sg=TrSignal(); sg.dir=bd; sg.maj=true; sg.bounce=true; sg.score=y2; sg.slDist=bc.slPips*bc.pip; sg.tpDist=bc.tpPips*bc.pip; sg.why=bw; sg.code=std::string(1,bd>0?'B':'S')+"-"+cd+"-"+std::to_string(y2); } } }
        g_hudScanTick=GetTickCount64(); g_hudScore=sg.score;
        if(sg.dir==0){ wy="no trade: "+sg.why; g_trWhy=tfn+": no trade: "+sg.why; }
        else if(g_tc.mode!=1){ wy=std::string("watching: it would ")+(sg.dir>0?"BUY":"SELL")+" ("+sg.why+")"; g_trWhy=tfn+": "+wy; TrLog(g_trWhy); }
        else if(g_trManual){ g_trPending.dir=sg.dir; g_trPending.tf=tm; g_trPending.sg=sg; g_trPending.sym=g_ts.symbol; g_trPending.at=GetTickCount64(); wy=std::string(sg.dir>0?"BUY":"SELL")+" setup, waiting for your Execute: "+sg.why; g_trWhy=tfn+": "+wy; TrLog(g_trWhy); if(g_hudCollapsed){ g_hudCollapsed=false; HudApply(); } }
        else { wy=std::string(sg.dir>0?"BUY":"SELL")+" setup: "+sg.why; TrTryOpen(sg,tm); }
        if(isChart) g_trTfWhy[tm]=wy;
        if(sg.dir!=0&&(g_tc.mode!=1||g_trManual||g_trWhy.find("sent:")!=std::string::npos)){ g_hudSigDir=sg.dir; g_hudSigTf=tm; g_hudSigSym=g_ts.symbol; g_hudSigHint=g_tc.mode!=1?std::string("Watching only, no order"):g_trManual?std::string("Waiting for your Execute"):std::string("Order sent"); g_hudSigTick=GetTickCount64(); } }
}
// The day's limits survive a restart of Poneglyph (same MetaTrader account only), so closing the app cannot reset them.
static void TrGuardTick(){
    static long long login=0; static std::string saved; if(!g_trConn||g_ts.login<=0) return; fs::path p=appDataDir()/"trading_guard.ini";
    if(login!=g_ts.login){ if(login!=0){ g_tg.dayKey=-1; g_tg.dayStartEq=0; g_tg.tradesToday=0; g_tg.streak=0; g_tg.cooldownUntil=0; g_tg.recent=0; g_tg.recentN=0; g_tg.dayHalt=false; } login=g_ts.login; saved.clear();
        IniFile i; i.load(p); std::string sec="Acct"+std::to_string(login);
        if(!i.get(sec.c_str(),"DayKey","").empty()){ g_tg.dayKey=std::strtoll(i.get(sec.c_str(),"DayKey","-1").c_str(),nullptr,10); g_tg.dayStartEq=std::strtod(i.get(sec.c_str(),"DayStartEq","0").c_str(),nullptr); g_tg.tradesToday=i.getInt(sec.c_str(),"Trades",0); g_tg.streak=i.getInt(sec.c_str(),"Streak",0); g_tg.cooldownUntil=std::strtoll(i.get(sec.c_str(),"Cooldown","0").c_str(),nullptr,10); g_tg.recent=(unsigned)i.getInt(sec.c_str(),"Recent",0); g_tg.recentN=i.getInt(sec.c_str(),"RecentN",0); g_tg.dayHalt=i.getBool(sec.c_str(),"Halt",false); } }
    std::string sig=std::to_string(g_tg.dayKey)+"|"+TrFmt(g_tg.dayStartEq,2)+"|"+std::to_string(g_tg.tradesToday)+"|"+std::to_string(g_tg.streak)+"|"+std::to_string(g_tg.cooldownUntil)+"|"+std::to_string(g_tg.recent)+"|"+std::to_string(g_tg.recentN)+"|"+(g_tg.dayHalt?"1":"0"); if(sig==saved||g_tg.dayKey<0) return; saved=sig;
    IniFile i; i.load(p); std::string sec="Acct"+std::to_string(login); i.set(sec.c_str(),"DayKey",std::to_string(g_tg.dayKey)); i.set(sec.c_str(),"DayStartEq",TrFmt(g_tg.dayStartEq,2)); i.setInt(sec.c_str(),"Trades",g_tg.tradesToday); i.setInt(sec.c_str(),"Streak",g_tg.streak); i.set(sec.c_str(),"Cooldown",std::to_string(g_tg.cooldownUntil)); i.setInt(sec.c_str(),"Recent",(int)g_tg.recent); i.setInt(sec.c_str(),"RecentN",g_tg.recentN); i.setBool(sec.c_str(),"Halt",g_tg.dayHalt); i.save(p); }
// The fast feed (five times a second): open trades, account figures and prices, so the Trades table follows MetaTrader 5.
struct TrPx{ double bid=0,ask=0; };
static std::map<std::string,int> g_trDigits; static TrState g_trLive; static std::map<std::string,TrPx> g_trPx; static bool g_trLiveOk=false; static long long g_trLiveAge=-1;
static ULONGLONG g_trPingAt=0; static long long g_trPingId=0; static std::string g_trDiag;
static void TrLiveApply(){ if(!g_trLiveOk||!g_trConn||g_trSwapped) return; g_ts.pos=g_trLive.pos; g_ts.trl=g_trLive.trl; g_ts.equity=g_trLive.equity; g_ts.balance=g_trLive.balance; g_ts.margin=g_trLive.margin; g_ts.freeMargin=g_trLive.freeMargin; g_ts.marginLevel=g_trLive.marginLevel;
    auto c=g_trPx.find(g_ts.symbol); if(c!=g_trPx.end()){ g_ts.bid=c->second.bid; g_ts.ask=c->second.ask; } for(auto& x:g_ts.x){ auto i=g_trPx.find(x.first); if(i!=g_trPx.end()){ x.second.bid=i->second.bid; x.second.ask=i->second.ask; } } }
static void TrDiagPing(){ if(!g_trPingId) return; const std::string a=TrReadAll(TrBridgeDir()/"ack.txt"); const bool got=a.rfind(std::to_string(g_trPingId)+"|",0)==0; const long long ms=(long long)(GetTickCount64()-g_trPingAt);
    if(!got&&ms<5000) return; g_trDiag+=got?"  Command round trip to MetaTrader 5: "+std::to_string(ms)+" ms"+(ms>1500?"  <-- SLOW":"  (OK)")+"\n":std::string("  Command round trip: NO ANSWER in 5 seconds  <-- PROBLEM\n"); g_trPingId=0; g_trShown[7].clear(); TrRefresh(); }
static void TrLiveTick(){ TrDiagPing(); std::error_code ec; const fs::path p=TrBridgeDir()/"live.txt"; static fs::file_time_type seen{};
    const auto lw=fs::last_write_time(p,ec); if(ec){ g_trLiveOk=false; g_trLiveAge=-1; return; } g_trLiveAge=(long long)std::chrono::duration_cast<std::chrono::milliseconds>(fs::file_time_type::clock::now()-lw).count(); if(g_trLiveAge>3000){ g_trLiveOk=false; return; } if(lw==seen||g_trSwapped) return;
    const std::string txt=TrReadAll(p); if(txt.find("\nEND")==std::string::npos) return; TrState st=TrParse(txt); if(!st.ok) return; seen=lw; g_trLive=st;
    size_t at=0; while((at=txt.find("\nPX|",at))!=std::string::npos){ const size_t e=txt.find('\n',at+1); auto v=TrSplit(txt.substr(at+1,e==std::string::npos?std::string::npos:e-at-1),'|'); if(v.size()>=5){ TrPx x; x.bid=TrNum(v,2); x.ask=TrNum(v,3); g_trPx[v[1]]=x; g_trDigits[v[1]]=(int)TrNum(v,4); } at+=4; }
    g_trLiveOk=true; TrLiveApply(); if(g_trTab==1) TrTradesRefresh(); }
static void TrTick(){
    fs::path dir=TrBridgeDir(); std::error_code ec; bool fresh=false; fs::path sp=dir/"state.txt";
    if(!dir.empty()&&fs::exists(sp,ec)){ auto lw=fs::last_write_time(sp,ec); if(!ec){ auto age=fs::file_time_type::clock::now()-lw; fresh=age<std::chrono::seconds(12); g_trAgeMs=(long long)std::chrono::duration_cast<std::chrono::milliseconds>(age).count(); } }
    g_trConn=false; if(fresh){ TrState s=TrParse(TrReadAll(sp)); if(s.ok){ g_ts=s; g_trConn=true; TrLiveApply(); TrHtfRead(dir); } }
    if(!g_trConn){ if(g_tc.mode==1) g_trWhy="MetaTrader 5 is not answering (the bridge is not running)"; TrFixPoll(); TrFixTick(false); TrRefresh(); return; }
    TrGuardTick(); TrSetupPoll(); TrFixPoll(); TrFixTick(true); TrSyncCfg(); TrSyncWl(); TrTrainTick(); TrBridgeUpdateTick(); TrWatchdog(); TrAudit(); TrCalibTick(); TrIdleTick(); if(g_trLastSym!=g_ts.symbol){ g_trLastSym=g_ts.symbol; TrSave(); }
    TrNewsKick(false); TrAiMaybeAsk(); for(auto& nsym:TrTargets()) TrWithSym(nsym,[&]{ TrNewsWatch(); });
    if(g_trRemember&&g_ts.login>0){ std::string a=std::to_string(g_ts.login)+(g_ts.server.empty()?std::string():"@"+g_ts.server)+" ("+g_ts.mode+")"; if(std::find(g_trAccts.begin(),g_trAccts.end(),a)==g_trAccts.end()){ g_trAccts.push_back(a); if(g_trAccts.size()>30) g_trAccts.erase(g_trAccts.begin()); TrSave(); } }
    if(g_trPending.dir!=0&&GetTickCount64()-g_trPending.at>180000ull){ g_trPending.dir=0; TrLog("The waiting setup was too old and was dropped."); }
    { std::string a=TrReadAll(dir/"ack.txt"); while(!a.empty()&&(a.back()=='\n'||a.back()=='\r')) a.pop_back(); if(!a.empty()&&a!=g_trAckRaw){ g_trAckRaw=a; TrLog("MetaTrader 5 answered: "+a); if(a.find("OK")!=std::string::npos&&a.find("opened")!=std::string::npos) std::thread([]{ Beep(1000,1000); }).detach(); } }
    if(!g_trSeenInit){ for(auto& c:g_ts.closed) g_trSeen.insert(c.ticket); g_trSeenInit=true; }
    int won=0,lost=0; for(auto& c:g_ts.closed){ if(g_trSeen.count(c.ticket)) continue; g_trSeen.insert(c.ticket); if(c.magic==kTrMagic){ TrOnTradeClosed(c); if(c.profit>0) won++; else if(c.profit<0) lost++; } }
    if(won) TrCloseSound(true); else if(lost) TrCloseSound(false);
    if(g_ts.dayHalt&&!g_trHaltSeen){ g_trHaltSeen=true; TrLog("Daily loss limit reached. The bridge closed the bot's trades and stopped trading for today."); TrLearnNow("daily loss limit reached"); } if(!g_ts.dayHalt) g_trHaltSeen=false;
    for(auto& tsym:TrTargets()){ bool isChart=(tsym==g_ts.symbol); if(!TrWithSym(tsym,[&]{ TrDecideSymbol(isChart); })&&!g_trXWarned.count(tsym)){ g_trXWarned.insert(tsym); TrLog("Waiting for candles of "+tsym+" from MetaTrader 5."); } }
    TrRefresh(); }

static bool TrAnyBotTrade(){ for(auto& p:g_ts.pos) if(p.magic==kTrMagic) return true; return false; }
static int TrKeyOf(const std::string& cm){ size_t d=cm.rfind('-'); if(d==std::string::npos) return 0; return atoi(cm.c_str()+d+1); }
static std::string TrMmSs(long long sec){ if(sec<0) sec=0; char b[32]; if(sec>=3600) std::snprintf(b,sizeof b,"%lldh %02lldm",sec/3600,(sec%3600)/60); else std::snprintf(b,sizeof b,"%lld:%02lld",sec/60,sec%60); return b; }
static bool TrBridgeNew(){ return atof(g_ts.eaVer.c_str())>=1.895; }
// What the "Hold" column of the trades table shows for one trade: the holding time countdown, or what the smart trailing stop is doing.
static std::string TrPipFmt(double p){ char b[32]; std::snprintf(b,sizeof b,"%+.1f pips",std::fabs(p)<0.05?0.0:p); return b; }
static std::string TrPriceText(const std::string& sym,double v){ if(v<=0) return "-"; auto d=g_trDigits.find(sym); const double pip=TrPipSize(sym,0); return TrFmt(v,d!=g_trDigits.end()?d->second:(pip>=1.0?2:pip>=0.01?3:5)); }
static double TrCurPips(const TrPos& p){ double bid=0,ask=0; if(p.symbol==g_ts.symbol){ bid=g_ts.bid; ask=g_ts.ask; } else { auto x=g_ts.x.find(p.symbol); if(x!=g_ts.x.end()){ bid=x->second.bid; ask=x->second.ask; } }
    const double pip=TrPipSize(p.symbol,0), now=p.type==0?bid:ask; if(now>0&&pip>0) return (p.type==0?now-p.open:p.open-now)/pip; auto it=g_ts.trl.find(p.ticket); return it!=g_ts.trl.end()?it->second.curPips:0.0; }
// "Pips / Trail" column: live pips, what the stop has locked in, and a STEP marker for 10 seconds after the stop moved.
static std::string TrPipTrailText(const TrPos& p){
    const double pip=TrPipSize(p.symbol,0); const double lock=(p.sl>0&&pip>0)?(p.type==0?p.sl-p.open:p.open-p.sl)/pip:0.0;
    std::string r=TrPipFmt(TrCurPips(p))+"  "+(lock>0.05?"Locked "+TrPipFmt(lock):std::string("not locked")); auto it=g_ts.trl.find(p.ticket); if(it!=g_ts.trl.end()&&it->second.movedAgo>=0&&it->second.movedAgo<=10) r="STEP > "+r; return r; }
static std::string TrHoldText(const TrPos& p){
    if(p.magic!=kTrMagic) return "-"; if(!TrBridgeNew()) return "bridge is old: update it in Setup"; auto it=g_ts.trl.find(p.ticket); if(it==g_ts.trl.end()) return "...";
    const TrTrl& q=it->second; std::string r;
    const std::string step="+"+TrFmt(q.stepPips,0)+" pips";
    if(q.state=="HOLD") r="Holding "+(q.age<60?std::to_string(q.age)+"s":TrMmSs(q.age))+"/"+(q.hold<60?std::to_string(q.hold)+"s":TrMmSs(q.hold))+" ("+step+")"; else if(q.state=="RUN") r="Running, trail "+step; else if(q.state=="TRAIL") r="Trailing "+step; else if(q.state=="WAITPROFIT") r=(q.hold>0&&q.age>=q.hold)?"Hold over: waiting":"Waiting for profit"; else if(q.state=="EXIT") r="Closing in profit";
    else if(q.state=="OFF") r="Trailing is off"; else r="-";
    if(!q.note.empty()&&q.note!="moved"&&q.note!="closed") r+="  ("+q.note+")"; return r; }
static std::string TrTrailSummary(){
    if(!g_trConn) return std::string(); int hold=0,trail=0,wait=0,bad=0,n=0; for(auto& p:g_ts.pos){ if(p.magic!=kTrMagic) continue; n++; auto it=g_ts.trl.find(p.ticket); if(it==g_ts.trl.end()) continue; const std::string& s2=it->second.state; if(s2=="HOLD") hold++; else if(s2=="TRAIL"||s2=="EVERY2MIN"||s2=="RUN") trail++; else wait++; if(!it->second.note.empty()&&it->second.note!="moved") bad++; }
    std::string t="Profit protection: "; if(!TrBridgeNew()){ return t+"the bridge inside MetaTrader 5 is old ("+(g_ts.eaVer.empty()?std::string("unknown version"):g_ts.eaVer)+") and is NOT trailing stops. Press 'Set up the bridge for me' in Setup.\n"; }
    t+=std::string("holding time rule ")+(g_trHold?"on":"off")+", smart trailing stop "+(g_trTrail?"on":"off")+". "; if(!n) return t+"No bot trade is open.\n";
    t+=std::to_string(n)+" bot trade(s): "+std::to_string(hold)+" holding, "+std::to_string(trail)+" trailing, "+std::to_string(wait)+" waiting for profit"+(bad?", "+std::to_string(bad)+" refused by the broker (see the Hold column)":"")+". Checked on every tick by the bridge.\n"; return t; }
static std::string TrSurgeText(){ if(!g_trSurge) return std::string(); std::string t; for(auto& kv:g_ts.surge) if(kv.second.active) t+=(t.empty()?"":", ")+kv.first+" (volume x"+TrFmt(kv.second.ratio,1)+(kv.second.dir>0?" rising":" falling")+")"; return t.empty()?std::string():"VOLUME SURGE: "+t+". Scalping entries are paused: scalping is too risky during a one-directional volume surge.\n"; }
static std::string g_trBrainMsg; static ULONGLONG g_trBrainAt=0;
static void TrBrainStage(const std::string& m){ g_trBrainMsg=m; g_trBrainAt=GetTickCount64(); TrLog("Brain update: "+m); }
// The live state of the Brain update, shown on the Dashboard and in the Journal.
static std::string TrBrainStatus(){ std::string t; if(!g_trBrainMsg.empty()){ long long ago=(long long)((GetTickCount64()-g_trBrainAt)/1000ull); t="Brain update: "+g_trBrainMsg+" ("+(ago<90?std::to_string(ago)+" s":std::to_string(ago/60)+" min")+" ago)"; } if(g_memBusy) t+=std::string(t.empty()?"":"   ")+"GitHub sync is running..."; if(t.empty()) return t; return t+"\n"; }
static std::string g_trCheck;
// The bars Poneglyph holds for a symbol, preferring one timeframe (null when there are not enough bars yet).
static const std::vector<TrBar>* TrBarsOf(const std::string& sym,int pref){
    const std::map<int,std::vector<TrBar>>* m=nullptr; if(sym==g_ts.symbol) m=&g_ts.tf; else { auto x=g_ts.x.find(sym); if(x!=g_ts.x.end()) m=&x->second.tf; }
    if(!m||m->empty()) return nullptr; int ks[3]={pref,5,1}; for(int k:ks){ auto i=m->find(k); if(i!=m->end()&&i->second.size()>=40) return &i->second; }
    for(auto& q:*m) if(q.second.size()>=40) return &q.second; return nullptr; }
// Sogeking re-checks the numbers behind every signal: the candles must make sense, ADX is worked out a second way, ATR is recomputed,
// and every indicator is run twice (same answer, and only -1, 0 or +1). One symbol per call, so the screen never stalls.
static void TrCrossCheck(){
    static ULONGLONG at=0; static size_t rot=0; static std::map<std::string,std::string> res; static std::set<std::string> told; ULONGLONG now=GetTickCount64(); if(now-at<20000ull) return; at=now;
    std::vector<std::string> tg=TrTargets(); if(tg.empty()) return; std::string sym=tg[rot++%tg.size()]; const std::vector<TrBar>* bp=TrBarsOf(sym,15); if(!bp){ res[sym]="waiting for candles"; }
    else { const std::vector<TrBar>& b=*bp; int bad=0; std::string why;
        for(size_t i=0;i<b.size();i++){ const TrBar& x=b[i]; bool ok=std::isfinite(x.o)&&std::isfinite(x.h)&&std::isfinite(x.l)&&std::isfinite(x.c)&&x.h>=x.l&&x.o<=x.h+1e-9&&x.o>=x.l-1e-9&&x.c<=x.h+1e-9&&x.c>=x.l-1e-9&&(i==0||x.t>b[i-1].t); if(!ok){ bad++; if(why.empty()) why="candle "+std::to_string(i)+" is not valid"; } }
        double pdi,mdi,adx; TrDmi(b,pdi,mdi,adx); double a2=TrAdx(b); if(adx>=0&&a2>=0&&std::fabs(adx-a2)>1e-6){ bad++; why="ADX disagrees ("+TrFmt(adx,3)+" vs "+TrFmt(a2,3)+")"; }
        { double s2=0; size_t n=b.size(); for(size_t i=n-14;i<n;i++) s2+=std::max(b[i].h-b[i].l,std::max(std::fabs(b[i].h-b[i-1].c),std::fabs(b[i].l-b[i-1].c))); double a1=TrAtr(b); if(std::fabs(a1-s2/14.0)>1e-9*std::max(1.0,std::fabs(a1))){ bad++; why="ATR disagrees"; } }
        if(bad==0){ double atr=TrAtr(b); for(int i=0;i<kTrIndN;i++){ int v1=kTrInd[i].fn(b,atr), v2=kTrInd[i].fn(b,atr); if(v1!=v2||v1<-1||v1>1){ bad++; why=std::string(kTrInd[i].name)+" gave an unstable answer"; break; } } }
        if(bad==0) res[sym]="ok"; else { res[sym]=std::to_string(bad)+" problem(s): "+why; if(told.insert(sym+why).second) TrLog("Sogeking check: "+sym+": "+why+". Entries on this symbol are less reliable until the data is clean."); } }
    std::string t; int okn=0,badn=0; for(auto& kv:res){ if(kv.second=="ok") okn++; else if(kv.second!="waiting for candles") badn++; }
    t="Indicator check: "+std::to_string(okn)+" symbol(s) clean, "+std::to_string(badn)+" with problems"; for(auto& kv:res) if(kv.second!="ok"&&kv.second!="waiting for candles") t+="   ["+kv.first+": "+kv.second+"]"; g_trCheck=t+"   (candles, ADX, ATR and all "+std::to_string(kTrIndN)+" indicators re-computed; Local AI is not used for arithmetic)\n"; }
// A short plain-language brief for one symbol, built from the live candles. The "large players" line is only a proxy:
// MetaTrader gives tick volume, not real whale or order-book data, so a one-sided volume surge is the closest honest signal.
static std::string TrBrief(const std::string& sym){
    const std::vector<TrBar>* bp=TrBarsOf(sym,15); if(!bp) return sym+": waiting for candles\n"; const std::vector<TrBar>& b=*bp; size_t n=b.size();
    int td=TrTrendDir(b); double pdi,mdi,adx; TrDmi(b,pdi,mdi,adx); double a1=TrAtr(b); std::vector<TrBar> old(b.begin(),b.end()-14); double a0=old.size()>20?TrAtr(old):0; double vr=(a0>1e-12)?a1/a0:1.0;
    double spr=0; if(sym==g_ts.symbol) spr=g_ts.spread; else { auto x=g_ts.x.find(sym); if(x!=g_ts.x.end()) spr=x->second.spread; }
    std::string t=sym+": "+(td>0?"rising":td<0?"falling":"sideways")+", "+TrRegimeName(TrRegime(b))+" market, "+(adx<0?std::string("trend strength unknown"):adx>=25?"strong trend (ADX "+TrFmt(adx,0)+")":adx>=18?"mild trend (ADX "+TrFmt(adx,0)+")":"weak trend (ADX "+TrFmt(adx,0)+")")+", volatility "+(vr>1.3?"high":vr<0.75?"low":"normal")+" ("+TrFmt(vr,1)+"x)";
    if(spr>0) t+=", spread "+TrFmt(spr,0); auto sg=g_ts.surge.find(sym); if(sg!=g_ts.surge.end()&&sg->second.ratio>=2.0) t+=", LARGE-PLAYER ACTIVITY (proxy): volume x"+TrFmt(sg->second.ratio,1)+(sg->second.dir>0?" buying":sg->second.dir<0?" selling":"");
    else t+=", no unusual volume"; (void)n; return t+"\n"; }
static std::string TrBriefAll(){ std::string t; int c=0; for(auto& q:TrTargets()){ if(c++>=6) break; t+=TrBrief(q); } return t.empty()?t:"MARKET BRIEF (live candles, computed on your PC):\n"+t; }
static std::string g_trHealth;
static std::string TrDash(){
    std::string t; double fl=0; int own=0; for(auto& p:g_ts.pos){ fl+=p.profit; if(p.magic==kTrMagic) own++; }
    if(!g_trConn) t+="METATRADER 5:  not connected.\nOpen the Setup tab and follow the 4 steps. The bridge must be running on a chart.\n\n";
    else { auto mv=[](double v,int d){ return v<0?std::string("-"):TrFmt(v,d); }; t+=std::string("METATRADER 5:  connected   ")+g_ts.mode+" account"+(g_ts.login>0?"  #"+std::to_string(g_ts.login)+(g_ts.server.empty()?std::string():" @ "+g_ts.server):std::string())+"   "+g_ts.symbol+"\nBalance "+TrFmt(g_ts.balance,2)+"    Equity "+TrFmt(g_ts.equity,2)+"    Floating "+TrFmt(fl,2)+"\nMargin "+mv(g_ts.margin,2)+"    Free margin "+mv(g_ts.freeMargin,2)+"    Margin level "+(g_ts.marginLevel<=0?std::string("-"):TrFmt(g_ts.marginLevel,0)+" %")+"    Spread "+TrFmt(g_ts.spread,0)+" pts\nOpen trades: "+std::to_string(g_ts.pos.size())+" (bot: "+std::to_string(own)+")\n\n"; }
    t+=TrTrailSummary(); t+=TrSurgeText(); if(!g_trHealth.empty()) t+="Health: "+g_trHealth; t+=g_trCheck; t+=TrMathText(); t+=TrBrainStatus();
    { std::string sc; for(auto& q:TrTargets()) sc+=(sc.empty()?"":", ")+q; t+=TrBriefAll(); t+="Symbols the bot scans: "+sc+((g_trWl.empty()||g_trWl.count(g_ts.symbol))?std::string():"   (the MetaTrader chart shows "+g_ts.symbol+", which is not on your list, so it is ignored)")+"\n"; }
    t+="Poneglyph BOT:  "; if(g_tg.paused) t+="PAUSED - "+g_tg.pauseWhy; else if(g_tc.mode==1) t+="TRADING"+std::string(g_ts.real?" (REAL money)":" (demo money)"); else t+="WATCH ONLY - it shows what it would do and places no orders";
    { std::string tfs; for(int k=0;k<kTrTfN;k++) if((g_tc.tfMask>>k)&1) tfs+=(tfs.empty()?"":", ")+std::string(kTrTfs[k].name); t+="\nActive timeframes: "+tfs+"\n"; }
    { std::string src; double bi=TrBiasNow(src); std::string blk=g_tc.newsBlock?TrNewsBlock(TrAllEvents(),(long long)time(nullptr),g_tc.newsBefore,g_tc.newsAfter,TrSymCur(g_ts.symbol)):std::string(); t+=blk.empty()?std::string("News: quiet. "):"News: STAY OUT - "+blk+". "; char bb[96]; std::snprintf(bb,sizeof bb,"News mood %+.2f (%s)\n",bi,src.c_str()); t+=bb; }
    t+="Last decision: "+g_trWhy+"\n"; t+=TrPlanText()+TrWhyNot();
    if(g_ts.dayHalt||g_tg.dayHalt) t+="Today: daily loss limit reached. No new trades until tomorrow.\n"; else if(g_tg.dayStartEq>0&&g_trConn) t+="Today: "+std::to_string(g_tg.tradesToday)+" trade(s) sent, equity change "+TrFmt(g_ts.equity-g_tg.dayStartEq,2)+(g_tc.dailyLossPct>0&&g_tc.dailyLossPct<1e8?" (limit "+TrFmt(g_tc.dailyLossPct,1)+" % loss)":std::string(" (no daily loss limit)"))+"\n";
    t+="\nWHAT JUST HAPPENED\n"; int n=0; for(size_t i=g_trLog.size();i-->0&&n<12;n++) t+=g_trLog[i]+"\n"; if(g_trLog.empty()) t+="(nothing yet)\n";
    t+="\nIf you close a trade yourself in MetaTrader 5, the bot pauses on its own. Press Resume to let it trade again."; if(g_trPending.dir!=0) t="WAITING FOR YOU: "+std::string(g_trPending.dir>0?"BUY":"SELL")+" on "+TrTfShort(g_trPending.tf)+" ("+g_trPending.sg.why+"). Press Execute in the overlay.\n\n"+t; if(!g_trScanText.empty()&&GetTickCount64()-g_trScanAt<120000ull) t=g_trScanText+"------------------------------\n"+t; return t; }
static HWND g_trBoard=nullptr; static int g_trJView=0; static std::string g_trBoardSig; static std::mutex g_trLuxMu; static std::atomic<bool> g_trLuxBusy(false), g_trLuxDone(false);
struct TrBoardRow{ int j=0; double n=0,w=0; std::string eff; };
// Indicator leaderboard: real journal trades (counted 3 times) plus the candle replay, per symbol and timeframe.
static std::vector<TrBoardRow> TrBoard(){
    std::vector<TrBoardRow> v; for(int j=0;j<kTrIndN;j++){ char ch=TrIndChar(j); TrBoardRow r; r.j=j; std::map<std::pair<std::string,int>,std::pair<double,double>> cell;
        auto ji=g_trJCell.find(ch); if(ji!=g_trJCell.end()) for(auto& sy:ji->second) for(auto& tf:sy.second){ auto& c=cell[{sy.first,tf.first}]; c.first+=3.0*tf.second.n; c.second+=3.0*tf.second.w; }
        for(auto& sy:g_trRCell) for(auto& tf:sy.second){ auto q=tf.second.find(ch); if(q==tf.second.end()) continue; auto& c=cell[{sy.first,tf.first}]; c.first+=q->second.n; c.second+=q->second.w; }
        double bestR=-1,bestN=0; std::string bt; for(auto& kv:cell){ r.n+=kv.second.first; r.w+=kv.second.second; if(kv.second.first>=6){ double rt=kv.second.second/kv.second.first; if(rt>bestR+1e-9||(std::fabs(rt-bestR)<1e-9&&kv.second.first>bestN)){ bestR=rt; bestN=kv.second.first; bt=kv.first.first+" - "+TrTfShort(kv.first.second)+" ("+std::to_string((int)(rt*100+0.5))+"%)"; } } }
        if(bt.empty()){ if(r.n>0) bt="not enough data yet"; else if(g_tc.indMask[j]) bt="no data yet"; else bt="off in Strategy"; } r.eff=bt; v.push_back(r); }
    std::stable_sort(v.begin(),v.end(),[](const TrBoardRow& a,const TrBoardRow& b){ bool ha=a.n>=8, hb=b.n>=8; if(ha!=hb) return ha; double ra=a.n>0?a.w/a.n:-1, rb=b.n>0?b.w/b.n:-1; if(std::fabs(ra-rb)>1e-9) return ra>rb; return a.n>b.n; });
    return v; }
static void TrListKeepTop(HWND lv,int top);
static void TrBoardFill(){ if(!g_trBoard) return; auto v=TrBoard(); std::string sig; for(auto& r:v) sig+=std::to_string(r.j)+":"+std::to_string((int)r.n)+":"+std::to_string((int)r.w)+r.eff+";"; if(sig==g_trBoardSig) return; g_trBoardSig=sig; const int top=ListView_GetTopIndex(g_trBoard); SendMessageW(g_trBoard,WM_SETREDRAW,FALSE,0); ListView_DeleteAllItems(g_trBoard); int row=0;
    for(auto& r:v){ std::wstring c[4]={W("#"+std::to_string(row+1)),W(kTrInd[r.j].name),r.n>0?W(std::to_string((int)(100.0*r.w/r.n+0.5))+"%   ("+std::to_string((int)(r.n+0.5))+")"):std::wstring(L"-"),W(r.eff)}; LVITEMW it{}; it.mask=LVIF_TEXT; it.iItem=row; it.pszText=(LPWSTR)c[0].c_str(); int ix=ListView_InsertItem(g_trBoard,&it); for(int k=1;k<4;k++) ListView_SetItemText(g_trBoard,ix,k,(LPWSTR)c[k].c_str()); row++; } TrListKeepTop(g_trBoard,top); SendMessageW(g_trBoard,WM_SETREDRAW,TRUE,0); InvalidateRect(g_trBoard,nullptr,FALSE); }
static std::string TrBoardText(){ auto v=TrBoard(); std::string t; int i=0; for(auto& r:v){ i++; t+="#"+std::to_string(i)+" "+kTrInd[r.j].name+": "+(r.n>0?std::to_string((int)(100.0*r.w/r.n+0.5))+"% of "+std::to_string((int)(r.n+0.5)):std::string("no data"))+", best on "+r.eff+". "; } return t; }
static std::string TrPrimText(){ std::string t; for(auto& kv:g_trPrimMask){ if(kv.second.none()) continue; std::string n; for(int j=0;j<kTrIndN;j++) if(kv.second[j]) n+=(n.empty()?"":", ")+std::string(kTrInd[j].name); t+="  "+kv.first+": "+n+"\n"; } return t; }
static void TrSendBrain(){
    std::map<char,TrStat> by; TrStat all; std::vector<std::string> last; TrStats(by,all,last); std::string pr=TrPrimText(); for(char& ch:pr) if(ch=='\n') ch=';';
    std::string sum="Trading bot indicator ranking (win rate and where each works best). "+TrBoardText()+" Priority indicators per symbol: "+(pr.empty()?std::string("not decided yet."):pr)+(g_trStudyAi.empty()?std::string():" Local AI note: "+g_trStudyAi)+" Advice only: the bot never starts a trade from this, it only weights indicators.";
    BrainLearn("Which indicators rank best for the trading bot?",sum); { std::error_code ec; fs::path bd=appDataDir()/"Brain"; fs::create_directories(bd,ec); std::ofstream o(bd/"trading_lessons.tsv",std::ios::app); if(o){ std::string one=sum; for(char& ch:one) if(ch=='\t'||ch=='\n'||ch=='\r') ch=' '; o<<ProjDate((long long)time(nullptr))<<"\ttrading\t"<<one<<"\n"; } }
    std::string tok; bool up=(g_autoSync>=1&&!g_memBusy&&!g_memPend&&!g_recOff&&GhTokenLoad(tok)); if(up) MemPlanSync(true,false,true);
    TrBrainStage(up?"ranking saved in the Brain, GitHub upload started (no account numbers, no logins)":"ranking saved in the Brain on this PC (GitHub sync is off)");
    // hot reload: the live bot takes the new ranking at once. Open trades, tick monitoring and trailing keep running; nothing restarts.
    TrBrainStage("applying it to the live bot (Poneglyph, Sogeking and Local AI weights)"); TrTrain(false); int ns=0; for(auto& kv:g_trPrimMask) if(kv.second.any()) ns++; g_trBrainAt=GetTickCount64();
    TrBrainStage("LIVE: priority indicators updated for "+std::to_string(ns)+" symbol(s); open trades were not touched"); g_trShown[6].clear(); TrRefresh(); }
static void TrStudy(){
    TrTrain(true); if(!((g_netMode==1||g_netMode==2)&&!g_askBusy&&!g_netBusy&&!g_running&&!g_mon.on&&!g_trAiQuiet&&LocalAiReady())){ TrLog("Study finished by Poneglyph. Local AI is not ready right now, so its advice is skipped: start Local AI and press Study again."); return; }
    std::string q="You study a trading bot's indicator ranking. Ranking (win rate, sample size, where it works best): "+TrBoardText()+"\nPriority indicators per symbol: "+TrPrimText()+"\nIn at most 6 short lines say which kinds of indicators (trend, momentum, volatility, structure) work best on which symbols and timeframes according to these numbers, which look unreliable because the sample is small, and what the bot should prefer. Advice only, never an order to trade.";
    g_trAiMode=2; g_trAiQuiet=true; TrLog("Local AI is studying the ranking..."); LocalAsk(q,0,std::string(),false); }
static void TrLuxWorker(){
    std::string body,fin,err,out; bool ok=HttpFetch("https://www.luxalgo.com/library/",1500000,false,body,fin,err);
    if(!ok) out="LuxAlgo library: the page could not be read ("+err+").\n"; else { std::set<std::string> names; size_t p=0; while((p=body.find("/library/",p))!=std::string::npos){ size_t s0=p+9, e=s0; while(e<body.size()&&(std::isalnum((unsigned char)body[e])||body[e]=='-'||body[e]=='_')) e++; std::string slug=body.substr(s0,e-s0); p=e; if(slug.size()<4||slug.size()>70) continue; for(char& c:slug) if(c=='-'||c=='_') c=' '; names.insert(slug); if(names.size()>=80) break; }
        std::string known; for(int j=0;j<kTrIndN;j++) known+=" "+TrLower(kTrInd[j].name)+" "; std::string nw,old; int nn=0;
        for(auto& n:names){ std::istringstream ws(n); std::string w; int hit=0,tot=0; while(ws>>w){ if(w.size()<4) continue; tot++; if(known.find(" "+w)!=std::string::npos||known.find(w+" ")!=std::string::npos) hit++; } bool have=tot>0&&hit*2>=tot; if(have) old+=(old.empty()?"":", ")+n; else { nw+=(nw.empty()?"":"; ")+n; nn++; } }
        out="Read "+TrClk((long long)time(nullptr))+" UTC: "+std::to_string(names.size())+" script names found on the public page, "+std::to_string(nn)+" look new to Poneglyph:\n  "+(nw.empty()?std::string("none"):nw)+"\n  Already close to a Poneglyph indicator: "+(old.empty()?std::string("none"):old)+"\nThese are only names from the public page: no code was copied and nothing was installed. Use them as ideas for what Poneglyph can learn next.\n"; }
    { std::lock_guard<std::mutex> lk(g_trLuxMu); g_trLuxTxt=out; } g_trLuxBusy=false; g_trLuxDone=true; }
static std::string TrStudyText(){
    std::map<char,TrStat> by; TrStat all; std::vector<std::string> last; TrStats(by,all,last);
    std::string t=TrBrainStatus()+"PONEGLYPH AND LOCAL AI TRAIN\nPress 'Study now'. Poneglyph replays recent candles for every symbol you picked, adds your real journal trades (each counts three times), measures what every indicator really did afterwards and ranks them per symbol and timeframe. Local AI then reads the ranking and writes its advice below. The best indicators of a symbol get double weight in the vote, weak ones rest, and the order is decided again every time training runs, so a priority indicator that starts to fail is replaced by the next best one that is switched on in Strategy. Nothing here starts a trade by itself.\nThe indicator formulas are fixed inside the program, so what Poneglyph and Local AI study is how each one behaved against real price.\n\n";
    t+="JOURNAL: "+std::to_string(all.n)+" closed trades, "+std::to_string(all.w)+" won.\n\nTOP OF THE RANKING\n"; { auto v=TrBoard(); int i=0; for(auto& r:v){ if(i>=8||r.n<8) break; i++; t+="  #"+std::to_string(i)+"  "+kTrInd[r.j].name+"   "+std::to_string((int)(100.0*r.w/r.n+0.5))+"% of "+std::to_string((int)(r.n+0.5))+"   best on "+r.eff+"\n"; } if(!i) t+="  not enough data yet\n"; }
    { std::string pr=TrPrimText(); t+="\nPRIORITY INDICATORS PER SYMBOL (double vote)\n"+(pr.empty()?std::string("  not decided yet (about 8 samples and 55% or better are needed)\n"):pr); }
    t+="\nALWAYS ON\nAverage Directional Index, MACD, Moving Average and OBV divergence run on every timeframe, switched on or off, and hold back trades that go against the trend and bias.\n";
    t+="\nLOCAL AI ADVICE\n"+(g_trStudyAi.empty()?std::string("  (none yet)"):g_trStudyAi)+"\n"; { std::lock_guard<std::mutex> lk(g_trLuxMu); t+="\nLUXALGO LIBRARY\n"+(g_trLuxTxt.empty()?std::string("  Not checked yet. Press 'Check the LuxAlgo library'.\n"):g_trLuxTxt); }
    t+="\nLATEST TRAINING\n"+(g_trTrainTxt.empty()?std::string("  Not trained yet.\n"):g_trTrainTxt); return t; }
static std::string HudVoteText(int tfm){ static ULONGLONG at=0; static std::string key,cache; ULONGLONG now=GetTickCount64(); std::string k=g_ts.symbol+"#"+std::to_string(tfm); if(k==key&&now-at<1500) return cache; key=k; at=now; auto it=g_ts.tf.find(tfm);
    if(it==g_ts.tf.end()||it->second.size()<80){ cache="waiting for candles"; return cache; } TrCfg c=TrCfgFor(g_ts.symbol); double atr=TrAtr(it->second); int up=0,dn=0; for(int i=0;i<kTrIndN;i++){ if(!(c.indMask[i])) continue; int v=kTrInd[i].fn(it->second,atr); if(v>0) up++; else if(v<0) dn++; }
    int net=TrBias4Net(g_ts.symbol,tfm,it->second); cache=std::to_string(up)+" buy / "+std::to_string(dn)+" sell  |  bias "+(net>0?"BUY ":net<0?"SELL ":"flat ")+std::to_string(std::abs(net))+"/4"; return cache; }
static std::string TrJournalText(){
    std::map<char,TrStat> by; TrStat all; std::vector<std::string> last; TrStats(by,all,last); std::string t="WHAT THE BRAIN HAS LEARNED\n";
    if(all.n==0) t+="No closed bot trades yet. Every closed trade is written to the journal and the Brain learns from it.\n"; else t+=std::to_string(all.n)+" closed trades, "+std::to_string(all.w)+" won, net "+TrFmt(all.pnl,2)+"\n";
    for(int i=0;i<kTrIndN;i++){ auto it=by.find(TrIndChar(i)); if(it!=by.end()) t+="  "+std::string(kTrInd[i].name)+": "+std::to_string(it->second.w)+" won of "+std::to_string(it->second.n)+", "+TrFmt(it->second.pnl,2)+"\n"; }
    for(auto& z:g_trByTf){ const char* nm=TrTfNameOf(z.first); t+="  Timeframe "+std::string(nm)+": "+std::to_string(z.second.w)+" won of "+std::to_string(z.second.n)+", "+TrFmt(z.second.pnl,2)+"\n"; }
    t+=std::string("\nBEST INDICATORS PER SYMBOL (your real trades)\n"); { bool anyS=false; for(auto& sy:g_trBySym){ std::map<char,TrRep> m; for(auto& q:sy.second){ TrRep r; r.n=q.second.n; r.w=q.second.w; m[q.first]=r; } const TrStat& sa=g_trSymAll[sy.first]; anyS=true; t+="  "+sy.first+": "+std::to_string(sa.n)+" trades, "+std::to_string(sa.w)+" won ("+TrPct(sa.w,sa.n)+"), net "+TrFmt(sa.pnl,2)+"\n      best: "+TrRanked(m,3,true)+"\n      weakest: "+TrRanked(m,2,false)+"\n"; } if(!anyS) t+="  (none yet. New trades are saved with their symbol, indicators and timeframe, so this fills itself.)\n"; }
    t+=std::string("\nTRAINING  (Auto-training: ")+(g_trAutoTrain?"ON":"OFF")+")\nThe bot compares every indicator with what the price really did afterwards, on recent candles and on your real trades, and rests weak indicators for that symbol only (Poneglyph Edge). It runs by itself every 10 minutes while connected, on demo and real accounts alike.\n"+(g_trTrainTxt.empty()?std::string("  Not trained yet.\n"):g_trTrainTxt);
    t+="\nADVICE (nothing is changed by itself)\n"+TrAdvice(by,all)+"\nLAST TRADES (time, why it closed, profit, setup)\n"; for(size_t i=last.size();i-->0;) t+="  "+last[i]+"\n"; if(last.empty()) t+="  (none)\n";
    t+="\nThe journal file is in your Poneglyph Brain folder (trading_journal.tsv). It is never uploaded."; return t; }
// Journal "Brainstorming": the four voices side by side. Text only: nothing here opens, closes or changes a trade.
static std::string TrBrainstormText(){
    std::map<char,TrStat> by; TrStat all; std::vector<std::string> last; TrStats(by,all,last); const int rate=all.n?(int)(100.0*all.w/all.n+0.5):0;
    std::string t="BRAINSTORMING\n\nBOT\n  "+(all.n?std::to_string(all.n)+" closed trades, "+std::to_string(all.w)+" won ("+std::to_string(rate)+"%), net "+TrFmt(all.pnl,2):std::string("No closed bot trades yet."))+"\n  Today: "+std::to_string(g_tg.tradesToday)+" trades, losing streak "+std::to_string(g_tg.streak)+".\n";
    t+="\nPONEGLYPH\n"; int best=-1,worst=-1; double br=-1,wr=2; for(int i=0;i<kTrIndN;i++){ auto it=by.find(TrIndChar(i)); if(it==by.end()||it->second.n<8) continue; const double r=(double)it->second.w/it->second.n; if(r>br){ br=r; best=i; } if(r<wr){ wr=r; worst=i; } }
    if(best>=0) t+="  Best so far: "+std::string(kTrInd[best].name)+" ("+std::to_string((int)(100*br+0.5))+"%). Weakest: "+kTrInd[worst].name+" ("+std::to_string((int)(100*wr+0.5))+"%).\n"; else t+="  Not enough results to rank indicators (8 per indicator are needed).\n";
    for(int k=0;k<kTrTfN;k++){ if(!((g_tc.tfMask>>k)&1)) continue; auto q=g_ts.tf.find(kTrTfs[k].min); if(q==g_ts.tf.end()||q->second.size()<80) continue; int v[5]; TrDefaultVotes(q->second,v); int up=0,dn=0; for(int i=0;i<5;i++){ if(v[i]>0) up++; else if(v[i]<0) dn++; }
        t+="  Default indicators, "+g_ts.symbol+" "+TrTfShort(kTrTfs[k].min)+": "+std::to_string(up)+" buy, "+std::to_string(dn)+" sell, "+std::to_string(5-up-dn)+" no opinion.\n"; }
    t+=TrWhyNot();
    t+="\nSOGEKING\n";
    if(all.n<30) t+="  Too few results to judge the bot. Keep it on demo and let the journal fill up.\n";
    else if(all.pnl<0) t+="  The bot is behind. Keep it on demo, raise the number of agreeing indicators or trade longer timeframes before risking money.\n";
    else t+="  The bot is ahead so far. Keep the same settings long enough to see that it holds.\n";
    if(!g_trSkips.empty()){ auto top=g_trSkips.begin(); for(auto it=g_trSkips.begin();it!=g_trSkips.end();++it) if(it->second>top->second) top=it; t+="  Most common refusal right now: "+top->first+".\n"; }
    t+="\nLOCAL AI\n  "+std::string(LocalAiReady()?"Ready.":"Not running.")+" It only advises and never opens or closes trades.\n  "+(g_trStudyAi.empty()?std::string("No advice yet: press 'Study now' on the Train view."):g_trStudyAi)+"\n";
    return t; }
static std::string TrSetupText(){
    std::string t="SET UP (about one minute, done once)\n1. Press 'Set up the bridge for me'. Poneglyph copies its bridge program into every MetaTrader 5 on this PC and compiles it for you.\n2. In MetaTrader 5 drag PoneglyphBridge from the Navigator onto the chart you want to trade (not into MetaEditor) and make sure the Algo Trading button is green. MetaTrader 5 does not allow another program to attach it to an open chart, so this one drag is the only manual step.\n3. From then on Poneglyph connects by itself whenever the bridge is on a chart. The Dashboard shows 'connected' within a few seconds.\n\n"
        "REAL MONEY\nA REAL account needs your Yes when you press Start (once per session). Only then does Poneglyph tell the bridge it may trade it.\n\n"
        "LIMITS\nThe biggest lot, most open trades and daily loss limit you set in the Risk tab are sent to the bridge and kept there, so they also hold if Poneglyph is closed. 'No limit' means none.\n\n"
        "ACCOUNTS\nPoneglyph remembers which MetaTrader 5 accounts you used (login number and server only). It never asks for or stores a password. Nothing about your accounts, trades or strategy is sent to GitHub; only general trading lessons (no account numbers) can sync, and only to a private repository.\n";
    if(g_trAccts.empty()) t+="  (no account remembered yet)\n"; else for(auto& a:g_trAccts) t+="  "+a+"\n";
    t+="\nCLOSE TRADES YOURSELF\nYou can close any trade in MetaTrader 5 at any time. The bot notices, pauses, and the overlay asks whether to resume.\n\nThis bot follows fixed price rules. Nothing guarantees profit and you can lose money. Start on a demo account.";
    return t; }

// ---- A small themed box for typing a value
struct TrInState{ bool done=false, ok=false; std::string text; HWND edit=nullptr; };
static LRESULT CALLBACK TrInProc(HWND h,UINT m,WPARAM w,LPARAM l){
    TrInState* st=(TrInState*)GetWindowLongPtrW(h,GWLP_USERDATA);
    switch(m){
    case WM_NCCREATE: SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams); break;
    case WM_COMMAND: if(st&&HIWORD(w)==BN_CLICKED){ int id=(int)LOWORD(w); if(id==IDOK){ wchar_t b[200]={0}; GetWindowTextW(st->edit,b,200); st->text=U(b); st->ok=true; st->done=true; } else if(id==IDCANCEL) st->done=true; } return 0;
    case WM_DRAWITEM: DrawOwner((DRAWITEMSTRUCT*)l); return TRUE;
    case WM_ERASEBKGND: { RECT rc; GetClientRect(h,&rc); FillRect((HDC)w,&rc,g_brBg); return 1; }
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); RECT rc; GetClientRect(h,&rc); wchar_t t[600]={0}; { const wchar_t* pp=(const wchar_t*)GetPropW(h,L"PGPROMPT"); if(pp) lstrcpynW(t,pp,600); } SetBkMode(dc,TRANSPARENT); SetTextColor(dc,T().text); HFONT of=(HFONT)SelectObject(dc,(HFONT)SendMessageW(h,WM_GETFONT,0,0)); RECT r={S(14),S(12),rc.right-S(14),S(96)}; DrawTextW(dc,t,-1,&r,DT_WORDBREAK|DT_NOPREFIX); SelectObject(dc,of); EndPaint(h,&ps); return 0; }
    case WM_CTLCOLOREDIT: { HDC dc=(HDC)w; SetTextColor(dc,T().text); SetBkColor(dc,T().listAlt); return (LRESULT)g_brEdit; }
    case WM_CLOSE: if(st) st->done=true; return 0; }
    return DefWindowProcW(h,m,w,l); }
// Returns true when OK was pressed; 'val' holds the typed text (it starts as the current value).
static bool TrInputBox(HWND owner,const std::string& title,const std::string& prompt,std::string& val){
    static bool reg=false; if(!reg){ WNDCLASSEXW wc{sizeof wc}; wc.lpfnWndProc=TrInProc; wc.hInstance=g_inst; wc.hCursor=LoadCursorW(nullptr,IDC_ARROW); wc.lpszClassName=L"PGInputBox"; wc.hbrBackground=nullptr; if(!RegisterClassExW(&wc)) return false; reg=true; }
    TrInState st; int w=S(420), hgt=S(210); RECT orc{0,0,0,0}; HWND own=(owner&&IsWindow(owner))?owner:g_hwnd; GetWindowRect(own,&orc); if(IsIconic(own)){ MONITORINFO mi{sizeof mi}; GetMonitorInfoW(MonitorFromWindow(own,MONITOR_DEFAULTTONEAREST),&mi); orc=mi.rcWork; }
    int x=orc.left+((orc.right-orc.left)-w)/2, y=orc.top+((orc.bottom-orc.top)-hgt)/2;
    HWND h=CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_TOPMOST,L"PGInputBox",W(title).c_str(),WS_POPUP|WS_CAPTION|WS_SYSMENU,x,y,w,hgt,own,nullptr,g_inst,&st); if(!h) return false;
    std::wstring pw=W(prompt); SetPropW(h,L"PGPROMPT",(HANDLE)pw.c_str());
    HFONT f=(HFONT)SendMessageW(own,WM_GETFONT,0,0); if(!f) f=(HFONT)GetStockObject(DEFAULT_GUI_FONT); SendMessageW(h,WM_SETFONT,(WPARAM)f,0);
    st.edit=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",W(val).c_str(),WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,S(14),S(104),w-S(28)-2*GetSystemMetrics(SM_CXFIXEDFRAME),S(28),h,(HMENU)(INT_PTR)100,g_inst,nullptr); SendMessageW(st.edit,WM_SETFONT,(WPARAM)f,0);
    HWND ok=CreateWindowExW(0,L"BUTTON",L"OK",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,S(14),S(146),S(120),S(32),h,(HMENU)(INT_PTR)IDOK,g_inst,nullptr); SetWindowSubclass(ok,BtnProc,2,0);
    HWND cn=CreateWindowExW(0,L"BUTTON",L"Cancel",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,S(146),S(146),S(120),S(32),h,(HMENU)(INT_PTR)IDCANCEL,g_inst,nullptr); SetWindowSubclass(cn,BtnProc,2,0);
    if(own!=g_hwnd||!IsIconic(own)) EnableWindow(own,FALSE); ShowWindow(h,SW_SHOW); SetForegroundWindow(h); SetFocus(st.edit); SendMessageW(st.edit,EM_SETSEL,0,-1);
    MSG msg; while(!st.done&&GetMessageW(&msg,nullptr,0,0)){
        if(msg.message==WM_KEYDOWN&&(msg.hwnd==st.edit||msg.hwnd==h)&&(msg.wParam==VK_RETURN||msg.wParam==VK_ESCAPE)){ if(msg.wParam==VK_RETURN){ wchar_t b[200]={0}; GetWindowTextW(st.edit,b,200); st.text=U(b); st.ok=true; } st.done=true; continue; }
        if(msg.message==WM_QUIT){ PostQuitMessage((int)msg.wParam); break; }
        TranslateMessage(&msg); DispatchMessageW(&msg); }
    EnableWindow(own,TRUE); RemovePropW(h,L"PGPROMPT"); DestroyWindow(h); SetForegroundWindow(own); if(st.ok) val=st.text; return st.ok; }
static bool TrParseValue(const std::string& in,bool allowNo,double noVal,double& out){
    std::string t; for(char c:in){ if(c==','){ t+='.'; continue; } if(c!=' '&&c!='\t') t+=(char)std::tolower((unsigned char)c); }
    if(t.empty()) return false; if(t=="nolimit"||t=="none"||t=="off"||t=="unlimited"||t=="nolimits"||t=="no"){ if(!allowNo) return false; out=noVal; return true; }
    char* e=nullptr; double v=std::strtod(t.c_str(),&e); if(e==t.c_str()||std::isnan(v)||std::isinf(v)||v<0) return false; out=std::min(v,1e9); return true; }

struct TrWlState{ bool done=false, ok=false; HWND lv=nullptr; std::vector<std::string> names; std::set<std::string> sel; };
static LRESULT CALLBACK TrWlProc(HWND h,UINT m,WPARAM w,LPARAM l){
    TrWlState* st=(TrWlState*)GetWindowLongPtrW(h,GWLP_USERDATA);
    switch(m){
    case WM_NCCREATE: SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams); break;
    case WM_COMMAND: if(st&&HIWORD(w)==BN_CLICKED){ int id=(int)LOWORD(w); int n=ListView_GetItemCount(st->lv);
            if(id==IDOK){ st->sel.clear(); for(int i=0;i<n;i++) if(ListView_GetCheckState(st->lv,i)) st->sel.insert(st->names[(size_t)i]); st->ok=true; st->done=true; }
            else if(id==IDCANCEL) st->done=true; else if(id==201||id==202){ for(int i=0;i<n;i++) ListView_SetCheckState(st->lv,i,id==201); } } return 0;
    case WM_DRAWITEM: DrawOwner((DRAWITEMSTRUCT*)l); return TRUE;
    case WM_ERASEBKGND: { RECT rc; GetClientRect(h,&rc); FillRect((HDC)w,&rc,g_brBg); return 1; }
    case WM_CLOSE: if(st) st->done=true; return 0; }
    return DefWindowProcW(h,m,w,l); }
// Tick the symbols the bot may trade. Returns true when OK was pressed.
static bool TrWlDialog(HWND owner,const std::vector<std::string>& names,std::set<std::string>& sel){
    static bool reg=false; if(!reg){ WNDCLASSEXW wc{sizeof wc}; wc.lpfnWndProc=TrWlProc; wc.hInstance=g_inst; wc.hCursor=LoadCursorW(nullptr,IDC_ARROW); wc.lpszClassName=L"PGSymbolBox"; if(!RegisterClassExW(&wc)) return false; reg=true; }
    TrWlState st; st.names=names; int w=S(420), hgt=S(560); HWND own=(owner&&IsWindow(owner))?owner:g_hwnd; RECT orc; GetWindowRect(own,&orc); if(IsIconic(own)){ MONITORINFO mi{sizeof mi}; GetMonitorInfoW(MonitorFromWindow(own,MONITOR_DEFAULTTONEAREST),&mi); orc=mi.rcWork; }
    HWND h=CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_TOPMOST,L"PGSymbolBox",L"Symbols the bot may trade",WS_POPUP|WS_CAPTION|WS_SYSMENU,orc.left+((orc.right-orc.left)-w)/2,orc.top+((orc.bottom-orc.top)-hgt)/2,w,hgt,own,nullptr,g_inst,&st); if(!h) return false;
    RECT cr; GetClientRect(h,&cr);
    st.lv=CreateWindowExW(WS_EX_CLIENTEDGE,WC_LISTVIEWW,L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|LVS_REPORT|LVS_NOCOLUMNHEADER|LVS_SINGLESEL,S(12),S(12),cr.right-S(24),cr.bottom-S(70),h,(HMENU)(INT_PTR)200,g_inst,nullptr);
    ListView_SetExtendedListViewStyle(st.lv,LVS_EX_CHECKBOXES|LVS_EX_FULLROWSELECT); ListView_SetBkColor(st.lv,T().listAlt); ListView_SetTextBkColor(st.lv,T().listAlt); ListView_SetTextColor(st.lv,T().text);
    LVCOLUMNW col{}; col.mask=LVCF_WIDTH; col.cx=cr.right-S(60); ListView_InsertColumn(st.lv,0,&col);
    for(size_t i=0;i<names.size();i++){ std::wstring wn=W(names[i]); LVITEMW it{}; it.mask=LVIF_TEXT; it.iItem=(int)i; it.pszText=(LPWSTR)wn.c_str(); ListView_InsertItem(st.lv,&it); if(sel.count(names[i])) ListView_SetCheckState(st.lv,(int)i,TRUE); }
    int by=cr.bottom-S(48), bw=(cr.right-S(24)-3*S(8))/4; auto mk=[&](int id,const wchar_t* t,int k){ HWND b=CreateWindowExW(0,L"BUTTON",t,WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,S(12)+k*(bw+S(8)),by,bw,S(34),h,(HMENU)(INT_PTR)id,g_inst,nullptr); SetWindowSubclass(b,BtnProc,2,0); };
    mk(IDOK,L"OK",0); mk(IDCANCEL,L"Cancel",1); mk(201,L"Select all",2); mk(202,L"Clear all",3);
    EnableWindow(own,FALSE); ShowWindow(h,SW_SHOW); SetForegroundWindow(h);
    MSG msg; while(!st.done&&GetMessageW(&msg,nullptr,0,0)){ if(msg.message==WM_QUIT){ PostQuitMessage((int)msg.wParam); break; } if(!IsDialogMessageW(h,&msg)){ TranslateMessage(&msg); DispatchMessageW(&msg); } }
    EnableWindow(own,TRUE); DestroyWindow(h); SetForegroundWindow(own); if(st.ok) sel=st.sel; return st.ok; }

// ---- Trading panel window: six tabs. Every setting is a button that steps through sensible values (click to change), like the Game Options page.
static std::string TrOptValText(const TrOpt& o,double v){ char b[64]; std::string L=o.label; if(o.hasNo&&v==o.noVal) return (L=="Bias condition"||L=="S&R gatekeeper"||L=="Consensus override")?"Off":"No limit"; if(L=="Stop loss distance"||L=="Take profit distance"){ std::snprintf(b,sizeof b,"%c%.1f pips",L[0]=='S'?'-':'+',v); return b; } if(L=="Lot size") return v>0.5?"Fixed lot":"Auto from risk %"; if(L=="Biggest spread"&&v<=0) return "no limit"; if(L=="Spread limit vs stop"&&v<=0) return "off"; if(L=="Trade until hour"&&v>=24) return "24 (midnight)"; std::snprintf(b,sizeof b,"%.*f%s",o.dec,v,o.unit?o.unit:""); return b; }
static std::string TrOptText(const TrOpt& o){ return std::string(o.label)+":  "+TrOptValText(o,o.get()); }
static void TrInitOpts(){ if(!g_trOpts.empty()) return; int id=TRP_OPT0;
    auto add=[&](int tab,const char* lab,std::vector<double> vals,std::function<double()> g,std::function<void(double)> s,int dec,const char* unit,double no=1e300){ TrOpt o{id++,tab,lab,vals,g,s,dec,unit}; if(no<1e299){ o.hasNo=true; o.noVal=no; } g_trOpts.push_back(o); };
    add(3,"Indicators that must agree",{1,2,3,4,5,6,8,10,12,15,20,30},[]{return (double)g_tc.minScore;},[](double v){g_tc.minScore=(int)std::clamp(v,0.0,1e9);},0,"",0);
    add(3,"Stop loss distance",{10,20,30,40,50,60,100,120,140,160,180,200},[]{return g_tc.slPips;},[](double v){g_tc.slPips=std::max(0.0,v);},1," pips",0);
    add(3,"Take profit distance",{10,20,30,40,50,60,100,120,140,160,180,200},[]{return g_tc.tpPips;},[](double v){g_tc.tpPips=std::max(0.0,v);},1," pips",0);
    add(4,"Lot size",{0,1},[]{return g_trFixedOn?1.0:0.0;},[](double v){g_trFixedOn=v>0.5; TrApplyLot();},0,"");
    add(4,"Risk per trade",{0.1,0.25,0.5,1.0,2.0,3.0,5.0,10.0,25.0,50.0,100.0},[]{return g_tc.riskPct;},[](double v){g_tc.riskPct=std::max(0.0,v);},2," % of equity",1e6);
    add(4,"Fixed lot",{0.01,0.02,0.03,0.05,0.10,0.20,0.50,1.0,2.0,5.0,10.0},[]{return g_trFixedPick;},[](double v){g_trFixedPick=v; TrApplyLot();},2,"");
    add(4,"Smallest lot",{0.01,0.02,0.05,0.10,0.50,1.0},[]{return g_tc.minLot;},[](double v){g_tc.minLot=std::max(0.0,v);},2,"",0);
    add(4,"Biggest lot",{0.01,0.02,0.05,0.10,0.20,0.50,1.0,2.0,5.0,10.0,50.0,100.0},[]{return g_tc.maxLot;},[](double v){g_tc.maxLot=std::max(0.0,v);},2,"",1e6);
    add(4,"Most open trades",{1,2,3,5,8,10,20,50,100},[]{return (double)g_tc.maxOpen;},[](double v){g_tc.maxOpen=(int)std::clamp(v,0.0,1e9);},0,"",1e9);
    add(4,"Most trades per day",{3,5,10,20,50,100,200,500,1000},[]{return (double)g_tc.maxPerDay;},[](double v){g_tc.maxPerDay=(int)std::clamp(v,0.0,1e9);},0,"",1e9);
    add(4,"Daily loss limit",{0.5,1.0,2.0,3.0,5.0,10.0,20.0,30.0,50.0,75.0,100.0},[]{return g_tc.dailyLossPct;},[](double v){g_tc.dailyLossPct=std::max(0.0,v);},1," % of equity",1e9);
    add(4,"Losses in a row, then rest",{2,3,4,5,8,10,20},[]{return (double)g_tc.lossStreak;},[](double v){g_tc.lossStreak=(int)std::clamp(v,0.0,1e9);},0,"",1e9);
    add(4,"Rest time",{5,15,30,60,120,240,480,1440},[]{return (double)g_tc.cooldownMin;},[](double v){g_tc.cooldownMin=(int)std::clamp(v,0.0,1e7);},0," minutes",0);
    add(4,"Biggest spread",{10,20,30,50,100,200,500,1000},[]{return g_tc.maxSpread;},[](double v){g_tc.maxSpread=std::max(0.0,v);},0," points",0);
    add(4,"Spread limit vs stop",{0.05,0.10,0.15,0.20,0.30,0.50,1.0},[]{return g_tc.maxSpreadShare;},[](double v){g_tc.maxSpreadShare=std::max(0.0,v);},2," of stop",0);
    add(5,"Stay out before big news",{5,15,30,45,60,90,120,180},[]{return (double)g_tc.newsBefore;},[](double v){g_tc.newsBefore=(int)std::clamp(v,0.0,1e5);},0," minutes",0);
    add(5,"Stay out after big news",{5,10,15,30,45,60,90,120,180},[]{return (double)g_tc.newsAfter;},[](double v){g_tc.newsAfter=(int)std::clamp(v,0.0,1e5);},0," minutes",0);
    { std::vector<double> h0,h1; for(int h=0;h<24;h++) h0.push_back(h); for(int h=1;h<=24;h++) h1.push_back(h);
      add(4,"Trade from hour",h0,[]{return (double)g_tc.hourFrom;},[](double v){g_tc.hourFrom=(int)std::clamp(v,0.0,23.0);},0," (broker time)",0); add(4,"Trade until hour",h1,[]{return (double)g_tc.hourTo;},[](double v){g_tc.hourTo=(int)std::clamp(v,1.0,24.0);},0," (broker time)",24); }
    add(4,"Bias condition",{2,4,6,8},[]{return (double)g_trBiasNeed;},[](double v){g_trBiasNeed=(int)std::clamp(v,0.0,9.0);},0," of 9 agree",0);
    add(4,"S&R gatekeeper",{2,4,6,8},[]{return (double)g_trSrNeed;},[](double v){g_trSrNeed=(int)std::clamp(v,0.0,11.0);},0," zone strength",0);
    add(4,"Consensus override",{40,50,60,80},[]{return (double)g_trOvNeed;},[](double v){g_trOvNeed=(int)std::clamp(v,0.0,100.0);},0,"% or more",0); }

static const char* kTrTabNamesA[8]={"Dashboard","Trades","Timeframes","Strategy","Risk","News","Journal","Setup and overlay"};
static const char* kTrTfLab[11]={"SCALPING   5 seconds","SCALPING   10 seconds","SCALPING   15 seconds","SCALPING   30 seconds","SCALPING   1 minute","SCALPING   3 minutes","SCALPING   5 minutes","SCALPING   15 minutes","NORMAL   1 hour","NORMAL   4 hours","NORMAL   1 day"};
static bool TrIsDdId(int id){ return id==TRP_TAB0||(id>=TRP_TF0&&id<TRP_TF0+kTrTfN)||(id>=TRP_NBLOCK&&id<=TRP_NWEB)||(id>=TRP_IND0&&id<TRP_IND0+kTrIndN)||id==TRP_AUTOMAN||id==TRP_ACCT||id==TRP_FOCUS||id==TRP_AUTOTRAIN||id==TRP_HOLD||id==TRP_TRAIL||id==TRP_GOLD||id==TRP_MAJ||id==TRP_PERTF||id==TRP_SURGE||id==TRP_MATH||id==TRP_RUN||id==TRP_JVIEW||id==TRP_QUAL||id==TRP_MINIMAIN||(id>=TRP_OPT0&&id<TRP_OPT0+100)||(id>=TRP_OVSHOW&&id<=TRP_OVPIN)||id==HUD_TABSEL; }
static HWND TrDdAnchorWnd(int id){ if(id==HUD_TABSEL||!g_trWnd) return nullptr; return GetDlgItem(g_trWnd,id); }
static HWND TrDdOwner(int id){ if(id==HUD_TABSEL&&g_hudWnd) return g_hudWnd; if(g_trWnd) return g_trWnd; return g_hwnd; }
static void TrDdFill(int id,DDState& d){
    auto onoff=[&](bool v){ d.items={L"Off",L"On"}; d.sel=v?1:0; };
    if(id==TRP_TAB0){ for(int i=0;i<8;i++) d.items.push_back(W(kTrTabNamesA[i])); d.sel=g_trTab; }
    else if(id>=TRP_TF0&&id<TRP_TF0+kTrTfN) onoff(((g_tc.tfMask>>(id-TRP_TF0))&1)!=0);
    else if(id==TRP_NBLOCK) onoff(g_tc.newsBlock); else if(id==TRP_NBIAS) onoff(g_tc.useBias); else if(id==TRP_NWEB) onoff(g_tc.useWeb);
    else if(id>=TRP_IND0&&id<TRP_IND0+kTrIndN) onoff(g_tc.indMask[id-TRP_IND0]);
    else if(id==TRP_ACCT){ d.items={L"Remember my MT5 accounts (never the password): On",L"Remember my MT5 accounts: Off",L"Forget every remembered account now"}; d.sel=g_trRemember?0:1; }
    else if(id==TRP_FOCUS){ onoff(g_trFocus); }
    else if(id==TRP_AUTOTRAIN){ onoff(g_trAutoTrain); }
    else if(id==TRP_HOLD){ onoff(g_trHold); }
    else if(id==TRP_TRAIL){ onoff(g_trTrail); }
    else if(id==TRP_JVIEW){ d.items={L"Leaderboard and history",L"Poneglyph and Local AI Train",L"Brainstorming"}; d.sel=g_trJView; }
    else if(id==TRP_GOLD){ d.items={L"Off",L"50% agreement",L"60% agreement",L"65% agreement",L"70% agreement",L"80% agreement"}; const int v[6]={0,50,60,65,70,80}; d.sel=0; for(int i=0;i<6;i++) if(g_trGoldPct>=v[i]) d.sel=i; }
    else if(id==TRP_SURGE){ onoff(g_trSurge); }
    else if(id==TRP_MAJ){ d.items={L"Off",L"65% agree",L"70% agree",L"75% agree"}; d.sel=g_trMajPct==65?1:g_trMajPct==70?2:g_trMajPct==75?3:0; }
    else if(id==TRP_PERTF){ d.items={L"1 trade",L"2 trades",L"3 trades",L"4 trades",L"5 trades"}; d.sel=g_trPerTf-1; }
    else if(id==TRP_MATH){ onoff(g_tc.math); }
    else if(id==TRP_RUN){ onoff(g_trRun); }
    else if(id==TRP_QUAL){ onoff(g_trQual); }
    else if(id==TRP_MINIMAIN){ onoff(g_trKeepMin); }
    else if(id==TRP_AUTOMAN){ d.items={L"Automatic: the bot trades by itself",L"Manual: I confirm each trade"}; d.sel=g_trManual?1:0; }
    else if(id>=TRP_OPT0&&id<TRP_OPT0+100){ size_t k=(size_t)(id-TRP_OPT0); if(k>=g_trOpts.size()) return; TrOpt& o=g_trOpts[k]; double cur=o.get(), bd=1e300; for(size_t i=0;i<o.vals.size();i++){ d.items.push_back(W(TrOptValText(o,o.vals[i]))); double df=std::fabs(o.vals[i]-cur); if(df<bd){ bd=df; d.sel=(int)i; } } if(o.hasNo){ d.items.push_back(W(TrOptValText(o,o.noVal))); if(cur==o.noVal) d.sel=(int)o.vals.size(); } d.items.push_back(L"Type a value..."); }
    else if(id==TRP_OVSHOW){ d.items={L"Hidden",L"Shown"}; d.sel=g_hudOn?1:0; }
    else if(id==TRP_OVSTATE){ d.items={L"Full",L"Collapsed (small pill)"}; d.sel=g_hudCollapsed?1:0; }
    else if(id==TRP_OVOPAC){ d.items={L"100 %",L"85 %",L"65 %"}; d.sel=std::clamp(g_hudOpac,0,2); }
    else if(id==TRP_OVPIN){ d.items={L"Pinned on top of MetaTrader 5",L"Not pinned"}; d.sel=g_hudPin?0:1; }
    else if(id==HUD_TABSEL){ d.items={L"Signal",L"Trades",L"Risk",L"News"}; d.sel=std::clamp(g_hudView,0,3); } }
static void TrSetText(int id,const std::string& s){ if(!g_trWnd) return; HWND b=GetDlgItem(g_trWnd,id); if(!b) return; std::wstring w=W(s); wchar_t cur[200]={0}; GetWindowTextW(b,cur,200); if(w!=cur){ SetWindowTextW(b,w.c_str()); InvalidateRect(b,nullptr,FALSE); } }
static void TrDdTexts(){
    auto oo=[](bool v){ return std::string(v?"On":"Off"); };
    TrSetText(TRP_TAB0,std::string("Section:  ")+kTrTabNamesA[std::clamp(g_trTab,0,7)]);
    for(int k=0;k<kTrTfN;k++) TrSetText(TRP_TF0+k,std::string(kTrTfLab[k])+":  "+oo(((g_tc.tfMask>>k)&1)!=0));
    TrSetText(TRP_NBLOCK,"Stay out around big news events:  "+oo(g_tc.newsBlock)); TrSetText(TRP_NBIAS,"Let the news hold back a trade (gold):  "+oo(g_tc.useBias)); TrSetText(TRP_NWEB,"Read news from the internet:  "+oo(g_tc.useWeb));
    for(int k=0;k<kTrIndN;k++) TrSetText(TRP_IND0+k,std::string(kTrInd[k].shortName)+":  "+oo((g_tc.indMask[k])!=0));
    TrSetText(TRP_MAJ,"Majority rule:  "+(g_trMajPct?std::to_string(g_trMajPct)+"% of indicators":std::string("Off"))); TrSetText(TRP_PERTF,"Trades per timeframe and symbol:  "+std::to_string(g_trPerTf)); TrSetText(TRP_GOLD,"Gold strict mode (XAUUSD):  "+(g_trGoldPct?std::to_string(g_trGoldPct)+"% agreement":std::string("Off"))); TrSetText(TRP_ACCT,std::string("Remember MT5 accounts:  ")+(g_trRemember?"On (login and server only, never the password)":"Off")); TrSetText(TRP_FOCUS,"Focus on the bot while it trades (pause other Poneglyph work):  "+oo(g_trFocus)); TrSetText(TRP_HOLD,"Holding time rule (trailing waits for the holding time of each timeframe):  "+oo(g_trHold)); TrSetText(TRP_TRAIL,"Smart trailing stop (follows the price once a trade is in profit):  "+oo(g_trTrail)); TrSetText(TRP_SURGE,"Volume surge protection (no scalping entries during a one-way surge):  "+oo(g_trSurge)); TrSetText(TRP_MATH,"Math layer (market regime + expected-value gate):  "+oo(g_tc.math)); TrSetText(TRP_RUN,"Let winners run after the holding time (lock profit instead of closing):  "+oo(g_trRun)); TrSetText(TRP_JVIEW,std::string("Journal view:  ")+(g_trJView?"Poneglyph and Local AI Train":"Leaderboard and history")); TrSetText(TRP_QUAL,"Quality filters (market regime, higher timeframe, one trade per symbol):  "+oo(g_trQual)); TrSetText(TRP_AUTOTRAIN,"Auto-training (the bot adapts its indicators to each symbol):  "+oo(g_trAutoTrain)); TrSetText(TRP_MINIMAIN,"Keep the main Poneglyph window minimized while trading:  "+oo(g_trKeepMin));
    TrSetText(TRP_WLIST,g_trWl.empty()?std::string("Symbols the bot may trade:  any (no filter)"):"Symbols the bot may trade:  "+std::to_string(g_trWl.size())+" selected");
    TrSetText(TRP_AUTOMAN,std::string("Bot trading:  ")+(g_trManual?"Manual (I confirm each trade)":"Automatic"));
    TrSetText(TRP_OVSHOW,std::string("Overlay window:  ")+(g_hudOn?"Shown":"Hidden")); TrSetText(TRP_OVSTATE,std::string("Overlay size:  ")+(g_hudCollapsed?"Collapsed":"Full")); { static const char* op[3]={"100 %","85 %","65 %"}; TrSetText(TRP_OVOPAC,std::string("Overlay see-through level:  ")+op[std::clamp(g_hudOpac,0,2)]); } TrSetText(TRP_OVPIN,std::string("Overlay on top of MetaTrader 5:  ")+(g_hudPin?"Pinned":"Not pinned")); }
static HWND TrBtn(int tab,int id,const wchar_t* txt,bool full=false,bool tall=false){ HWND b=CreateWindowExW(0,L"BUTTON",txt,WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,g_trWnd,(HMENU)(INT_PTR)id,g_inst,nullptr); SetWindowSubclass(b,BtnProc,2,0); g_trCtl.push_back(TrCtl{b,tab,full,tall}); return b; }
static HWND TrRich(int tab){ HWND r=CreateWindowExW(0,MSFTEDIT_CLASS,L"",WS_CHILD|WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|ES_NOHIDESEL,0,0,10,10,g_trWnd,(HMENU)(INT_PTR)(TRP_TEXT0+tab),g_inst,nullptr); if(r) SetWindowTheme(r,L"DarkMode_Explorer",nullptr); g_trText[tab]=r; return r; }
static void TrShowTab(int t){ g_trTab=t; for(auto& c:g_trCtl) ShowWindow(c.h,c.tab==t?SW_SHOW:SW_HIDE); for(int i=0;i<8;i++){ if(g_trText[i]) ShowWindow(g_trText[i],i==t?SW_SHOW:SW_HIDE); if(g_trTabs[i]) InvalidateRect(g_trTabs[i],nullptr,TRUE); } if(g_trList) ShowWindow(g_trList,t==1?SW_SHOW:SW_HIDE); if(g_trAcctLine) ShowWindow(g_trAcctLine,t==1?SW_SHOW:SW_HIDE); if(g_trBoard) ShowWindow(g_trBoard,(t==6&&g_trJView==0)?SW_SHOW:SW_HIDE); TrRefresh(); }
static void TrThemeList();
static void TrLayout(){
    if(!g_trWnd||!g_trTabs[0]) return; TrThemeList(); RECT rc; GetClientRect(g_trWnd,&rc); int pad=S(10), gap=S(8), th=S(38), bh=S(34);
    SetWindowPos(g_trTabs[0],nullptr,pad,pad,rc.right-2*pad,th,SWP_NOZORDER);
    int top=pad+th+gap+S(4), w=rc.right-2*pad, bot=rc.bottom-pad;
    static const int kCols[8]={2,2,3,2,2,2,2,2};   // buttons per row on each tab: every tab is one even grid, a short last row is stretched to the full width
    for(int t=0;t<8;t++){ std::vector<HWND> hs, inds;
        for(auto& c:g_trCtl){ if(c.tab!=t) continue; int cid=GetDlgCtrlID(c.h); if(t==3&&cid>=TRP_IND0&&cid<TRP_IND0+kTrIndN) inds.push_back(c.h); else hs.push_back(c.h); }
        int n=(int)hs.size();
        if(t==1){ for(int i=0;i<n;i++){ int cw=(w-(n-1)*gap)/n; SetWindowPos(hs[i],nullptr,pad+i*(cw+gap),bot-bh,cw,bh,SWP_NOZORDER); }
            if(g_trAcctLine) SetWindowPos(g_trAcctLine,nullptr,pad,bot-bh-gap-S(26),w,S(26),SWP_NOZORDER); if(g_trList){ int lw=w, lh=std::max(S(60),bot-bh-gap-top-S(26)-gap); SetWindowPos(g_trList,nullptr,pad,top,lw,lh,SWP_NOZORDER); int avail=lw-GetSystemMetrics(SM_CXVSCROLL)-S(4); static const int wt[11]={8,10,5,6,6,9,9,9,14,20,4}; for(int k=0;k<11;k++) ListView_SetColumnWidth(g_trList,k,std::max(S(30),avail*wt[k]/100)); }
            continue; }
        int cols=kCols[t], y=top;
        for(int i=0;i<n;i++){ int row=i/cols, inRow=std::min(cols,n-row*cols), k=i%cols, cw=(w-(inRow-1)*gap)/inRow; SetWindowPos(hs[i],nullptr,pad+k*(cw+gap),top+row*(bh+gap),cw,bh,SWP_NOZORDER); }
        if(n) y=top+((n+cols-1)/cols)*(bh+gap);
        if(!inds.empty()){ int m=(int)inds.size(), cols=m>36?std::max(3,std::min(7,(w+gap)/(S(140)+gap))):3, ih=m>36?S(22):S(28), vg=m>36?S(2):S(5); for(int i=0;i<m;i++){ int row=i/cols, k=i%cols, cw=(w-(cols-1)*gap)/cols; SetWindowPos(inds[i],nullptr,pad+k*(cw+gap),y+row*(ih+vg),cw,ih,SWP_NOZORDER); } y+=((m+cols-1)/cols)*(ih+vg)+gap; }
        if(t==6&&g_trBoard&&g_trJView==0){ int bh2=std::min(S(310),std::max(S(150),(bot-y)*55/100)); SetWindowPos(g_trBoard,nullptr,pad,y,w,bh2,SWP_NOZORDER); int av=w-GetSystemMetrics(SM_CXVSCROLL)-S(4); static const int wt[4]={9,33,19,39}; for(int k=0;k<4;k++) ListView_SetColumnWidth(g_trBoard,k,std::max(S(40),av*wt[k]/100)); y+=bh2+gap; }
        if(g_trText[t]) SetWindowPos(g_trText[t],nullptr,pad,y,w,std::max(S(60),bot-y),SWP_NOZORDER); } }
static std::string TrTfText(){
    std::string t="TIMEFRAMES\nSwitch a timeframe on to let the bot look at that candle size. Several can be active at once; the bot then decides once for each new candle of each active timeframe and shares the same limits.\nScalping timeframes make many small trades and pay the spread often. Normal timeframes make fewer, bigger trades.\n\n";
    for(int k=0;k<kTrTfN;k++){ bool on=((g_tc.tfMask>>k)&1)!=0; auto it=g_trTfWhy.find(kTrTfs[k].min); t+=std::string(kTrTfs[k].group)+"  "+kTrTfs[k].name+":  "+(on?"ACTIVE":"off")+"\n    "+(on?(it==g_trTfWhy.end()?std::string("waiting for the next candle"):it->second):std::string("not looking"))+"\n"; }
    t+="\nOn real price data I tested these rules (before your broker's costs they showed little or no edge, and 1 and 5 minute scalping lost money after costs). The 15 minute and 1 hour timeframes pay the spread less often. Always try a timeframe on a demo account first."; return t; }
static std::string TrStrategyText(){
    int on=0; for(int k=0;k<kTrIndN;k++) if(g_tc.indMask[k]) on++;
    std::string t="HOW THE BOT DECIDES\nEvery indicator that is switched On votes buy, sell or abstains on each new closed candle of every active timeframe. The bot trades when at least the chosen number of indicators agree on one side and that side has more votes than the other side. Now: "+std::to_string(on)+" of "+std::to_string(kTrIndN)+" indicators are On, "+(g_tc.minScore<=0?std::string("no minimum (one vote is enough)"):std::to_string(g_tc.minScore)+" must agree")+".\n";
    t+="Stop loss and take profit are plain pips (Gold 0.10, JPY pairs 0.01, forex 0.0001, BTC 10.00, ETH 1.00). Pick a value, type your own, or choose No limit (no stop / no target). The trailing stop steps +3 pips on 5, 10 and 15 second candles and +5 pips on the rest.\n";
    t+="The indicators are written from the maths of the supplied scripts (conditions and entry triggers only, nothing is drawn). Some need data this bridge does not carry (volume, higher-timeframe candles, index sessions) and use a close stand-in; they say so in their name list below.\n\nALWAYS ON (not in this list, cannot be switched off): Fibonacci Bollinger Bands, Fibonacci Trend, Sentiment Range MA, High Volume Boxes and S/R Power Channel (Gold: none against and 3 agreeing; other symbols: refused when 3 are against); Average Directional Index, MACD, Moving Average and OBV divergence. They are read on every timeframe, also the ones that are off, on closed candles only, and hold back a trade that goes against the trend and bias.\n\nINDICATORS\n";
    for(int k=0;k<kTrIndN;k++){ t+="  "+std::string((g_tc.indMask[k])?"[On]  ":"[Off] ")+kTrInd[k].name+"\n"; } return t; }
static void TrRefresh();
static int g_trSortCol=-1; static bool g_trSortAsc=true;   // trades table: which column is sorted and in which direction
static void TrSortMarks(){ if(!g_trList) return; static const wchar_t* nm[11]={L"Ticket",L"Symbol",L"TF",L"Type",L"Lots",L"Entry Price",L"Stop",L"Profit",L"Pips / Trail",L"Hold",L"By"};
    for(int k=0;k<11;k++){ std::wstring t=nm[k]; if(k==g_trSortCol) t+=g_trSortAsc?L"  \u25B2":L"  \u25BC"; LVCOLUMNW c{}; c.mask=LVCF_TEXT; c.pszText=(LPWSTR)t.c_str(); ListView_SetColumn(g_trList,k,&c); }
    if(HWND hd=ListView_GetHeader(g_trList)) InvalidateRect(hd,nullptr,TRUE); }
static void TrThemeList(){ static COLORREF lb=CLR_INVALID, lt=CLR_INVALID; if(lb==T().listAlt&&lt==T().text) return; lb=T().listAlt; lt=T().text;
    for(HWND lv:{g_trList,g_trBoard}){ if(!lv) continue; ListView_SetBkColor(lv,lb); ListView_SetTextBkColor(lv,lb); ListView_SetTextColor(lv,lt); InvalidateRect(lv,nullptr,TRUE); if(HWND hd=ListView_GetHeader(lv)) InvalidateRect(hd,nullptr,TRUE); } }
static void TrJApply(){ if(g_trText[6]){ POINT z{0,0}; SendMessageW(g_trText[6],EM_SETSCROLLPOS,0,(LPARAM)&z); } if(g_trBoard) ShowWindow(g_trBoard,(g_trTab==6&&g_trJView==0)?SW_SHOW:SW_HIDE); TrLayout(); g_trShown[6].clear(); g_trBoardSig.clear(); TrRefresh(); }
static LRESULT TrListNotify(LPARAM l){ NMHDR* nh=(NMHDR*)l;
    if(nh->code==LVN_COLUMNCLICK&&nh->hwndFrom==g_trList){ int c=((NMLISTVIEW*)l)->iSubItem; if(c==g_trSortCol) g_trSortAsc=!g_trSortAsc; else { g_trSortCol=c; g_trSortAsc=!(c==4||c==7||c==8); } TrSortMarks(); g_trListSig.clear(); TrRefresh(); return 0; }
    if(nh->code==NM_CUSTOMDRAW){ auto* cd=(NMLVCUSTOMDRAW*)l; DWORD st=cd->nmcd.dwDrawStage;
        if(st==CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
        if(st==CDDS_ITEMPREPAINT||st==(CDDS_ITEMPREPAINT|CDDS_SUBITEM)){ int row=(int)cd->nmcd.dwItemSpec; bool sel=ListView_GetItemState(nh->hwndFrom,row,LVIS_SELECTED)!=0;
            cd->clrText=T().text; cd->clrTextBk=sel?T().hot:(row%2?Mix(T().listAlt,T().panelLo,0.30):T().listAlt); if(sel){ cd->nmcd.uItemState&=~(CDIS_SELECTED|CDIS_FOCUS); cd->clrText=RGB(255,255,255); }
            if(st==CDDS_ITEMPREPAINT) return CDRF_NOTIFYSUBITEMDRAW|CDRF_NEWFONT;
            if(!sel&&nh->hwndFrom==g_trList){ wchar_t rb[12]={0}; ListView_GetItemText(g_trList,row,8,rb,12); if(wcsncmp(rb,L"STEP",4)==0) cd->clrTextBk=Mix(T().listAlt,T().ok,0.35); }
            if(cd->iSubItem==3&&!sel&&nh->hwndFrom==g_trList){ wchar_t ty[8]={0}; ListView_GetItemText(g_trList,row,3,ty,8); if(ty[0]==L'B'||ty[0]==L'b') cd->clrText=T().ok; else if(ty[0]==L'S'||ty[0]==L's') cd->clrText=T().danger; }
            if(cd->iSubItem==7&&!sel&&nh->hwndFrom==g_trList){ wchar_t b[40]={0}; ListView_GetItemText(g_trList,row,7,b,40); double v=_wtof(b); if(v>0) cd->clrText=T().ok; else if(v<0) cd->clrText=T().danger; }
            return CDRF_NEWFONT; } }
    return 0; }
// Puts a list back where it was scrolled to after its rows were rebuilt.
static void TrListKeepTop(HWND lv,int top){ const int n=ListView_GetItemCount(lv); if(n<=0||top<=0) return; top=std::min(top,n-1); RECT r{}; if(!ListView_GetItemRect(lv,0,&r,LVIR_BOUNDS)) return; ListView_Scroll(lv,0,(top-ListView_GetTopIndex(lv))*(r.bottom-r.top)); }
// Rewrites a text box without blinking and without losing the scroll position. Waits while the mouse is dragging in it.
static bool TrPutQuiet(HWND h,const std::string& text,bool mono){
    if(!h||GetCapture()==h) return false; POINT at{0,0}; SendMessageW(h,EM_GETSCROLLPOS,0,(LPARAM)&at); SendMessageW(h,WM_SETREDRAW,FALSE,0);
    PutText(h,text,mono); SendMessageW(h,EM_SETSEL,0,0); SendMessageW(h,EM_SETSCROLLPOS,0,(LPARAM)&at);
    SendMessageW(h,WM_SETREDRAW,TRUE,0); InvalidateRect(h,nullptr,FALSE); return true; }
static void TrTradesRefresh(){
    if(!g_trWnd||!(IsWindowVisible(g_trWnd)||(TrQtWndOpen()))) return;
    if(g_trTab==1&&g_trAcctLine){ std::string a="Balance  "+TrFmt(g_ts.balance,2)+"      Equity  "+TrFmt(g_ts.equity,2)+"      Margin  "+(g_ts.margin>=0?TrFmt(g_ts.margin,2):std::string("n/a"))+"      Free  "+(g_ts.freeMargin>=0?TrFmt(g_ts.freeMargin,2):std::string("n/a"))+"      Level  "+(g_ts.marginLevel>0?TrFmt(g_ts.marginLevel,0)+"%":std::string("-")); if(!g_trConn) a="MetaTrader 5 is not connected: account figures are not available."; std::wstring w2=W(a); wchar_t cur[300]={0}; GetWindowTextW(g_trAcctLine,cur,300); if(w2!=cur) SetWindowTextW(g_trAcctLine,w2.c_str()); }
    if(g_trTab==1&&g_trList){ std::string sig=std::to_string(g_trSortCol)+(g_trSortAsc?"a":"d"); for(auto& p:g_ts.pos) sig+=std::to_string(p.ticket)+TrFmt(p.profit,2)+TrFmt(p.sl,2)+TrHoldText(p)+TrPipTrailText(p)+";"; if(sig!=g_trListSig){ g_trListSig=sig; int sel=SelRow(g_trList); long long keep=0; if(sel>=0){ wchar_t b[40]={0}; ListView_GetItemText(g_trList,sel,0,b,40); keep=_wtoi64(b); }
        std::vector<TrPos> sv=g_ts.pos; if(g_trSortCol>=0){ int sc=g_trSortCol; bool as=g_trSortAsc; std::stable_sort(sv.begin(),sv.end(),[sc,as](const TrPos& a,const TrPos& b){ int c=0; switch(sc){ case 0: c=(a.ticket<b.ticket)?-1:(a.ticket>b.ticket?1:0); break; case 1: c=a.symbol.compare(b.symbol); break; case 2: c=TrKeyOf(a.comment)-TrKeyOf(b.comment); break; case 3: c=(a.type<b.type)?-1:(a.type>b.type?1:0); break; case 4: c=(a.lots<b.lots)?-1:(a.lots>b.lots?1:0); break; case 5: c=(a.open<b.open)?-1:(a.open>b.open?1:0); break; case 6: c=(a.sl<b.sl)?-1:(a.sl>b.sl?1:0); break; case 7: c=(a.profit<b.profit)?-1:(a.profit>b.profit?1:0); break; case 8: c=(TrCurPips(a)<TrCurPips(b))?-1:(TrCurPips(a)>TrCurPips(b)?1:0); break; case 9: c=TrHoldText(a).compare(TrHoldText(b)); break; default: c=(int)(a.magic==kTrMagic)-(int)(b.magic==kTrMagic); break; } return as?(c<0):(c>0); }); }
        bool same=ListView_GetItemCount(g_trList)==(int)sv.size(); if(same) for(int r=0;r<(int)sv.size()&&same;r++){ wchar_t b[40]={0}; ListView_GetItemText(g_trList,r,0,b,40); if(_wtoi64(b)!=sv[r].ticket) same=false; }
        const int top=ListView_GetTopIndex(g_trList); if(!same){ SendMessageW(g_trList,WM_SETREDRAW,FALSE,0); ListView_DeleteAllItems(g_trList); }
        for(int row=0;row<(int)sv.size();row++){ const TrPos& p=sv[row]; int key=(p.magic==kTrMagic)?TrKeyOf(p.comment):0; std::wstring c[11]={W(std::to_string(p.ticket)),W(p.symbol),key>0?W(TrTfShort(key)):std::wstring(L"-"),p.type==0?L"Buy":L"Sell",W(TrFmt(p.lots,2)),W(TrPriceText(p.symbol,p.open)),W(TrPriceText(p.symbol,p.sl)),W(TrFmt(p.profit,2)),W(TrPipTrailText(p)),W(TrHoldText(p)),p.magic==kTrMagic?L"Bot":L"You"};
            if(!same){ LVITEMW it{}; it.mask=LVIF_TEXT; it.iItem=row; it.pszText=(LPWSTR)c[0].c_str(); int ix=ListView_InsertItem(g_trList,&it); for(int k=1;k<11;k++) ListView_SetItemText(g_trList,ix,k,(LPWSTR)c[k].c_str()); if(p.ticket==keep) ListView_SetItemState(g_trList,ix,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED); }
            else for(int k=1;k<11;k++){ wchar_t cur[200]={0}; ListView_GetItemText(g_trList,row,k,cur,200); if(c[k]!=cur) ListView_SetItemText(g_trList,row,k,(LPWSTR)c[k].c_str()); } } if(!same){ TrListKeepTop(g_trList,top); SendMessageW(g_trList,WM_SETREDRAW,TRUE,0); InvalidateRect(g_trList,nullptr,FALSE); } } }
}
static void TrRefresh(){
    if(!g_trWnd||!(IsWindowVisible(g_trWnd)||(TrQtWndOpen()))) return; TrThemeList(); if(g_trLuxDone.exchange(false)){ std::string lt; { std::lock_guard<std::mutex> lk(g_trLuxMu); lt=g_trLuxTxt; } if(!lt.empty()) BrainLearn("What new indicator ideas does the LuxAlgo library have?",lt.substr(0,1500)); TrLog("LuxAlgo library check finished."); g_trShown[6].clear(); }
    auto put=[&](int tab,const std::string& s){ if(g_trText[tab]&&g_trShown[tab]!=s&&TrPutQuiet(g_trText[tab],s,tab==0||tab==2||tab==5||tab==6)) g_trShown[tab]=s; };
    if(g_trTab==0) put(0,TrDash()); if(g_trTab==6){ put(6,g_trJView==0?TrIdleText()+"\n"+TrJournalText():g_trJView==2?TrBrainstormText():TrStudyText()); if(g_trJView==0) TrBoardFill(); } if(g_trTab==7) put(7,(g_trDiag.empty()?std::string():g_trDiag+"\n")+TrSetupText()); if(g_trTab==5) put(5,TrNewsText()); if(g_trTab==2) put(2,TrTfText());
    TrDdTexts();
    if(g_trTab==3) put(3,TrStrategyText());
    if(g_trTab==4) put(4,"Click a setting to open its list and pick a value.\nThe bridge in MetaTrader 5 has its own hard limits (biggest lot, most open trades, daily loss). If they are lower than these, the bridge wins.\nIf the smallest lot would risk more than twice your risk %, the trade is skipped instead of forced.");
    for(auto& o:g_trOpts){ HWND b=GetDlgItem(g_trWnd,o.id); if(!b) continue; std::wstring w=W(TrOptText(o)); wchar_t cur[200]={0}; GetWindowTextW(b,cur,200); if(w!=cur){ SetWindowTextW(b,w.c_str()); InvalidateRect(b,nullptr,FALSE); } }
    { const wchar_t* st=g_tc.mode==1?L"STOP BOT":L"START BOT"; HWND b=GetDlgItem(g_trWnd,TRP_START); wchar_t cur[64]={0}; GetWindowTextW(b,cur,64); if(wcscmp(cur,st)){ SetWindowTextW(b,st); InvalidateRect(b,nullptr,FALSE); }
      const wchar_t* pz=g_tg.paused?L"RESUME":L"PAUSE"; HWND p=GetDlgItem(g_trWnd,TRP_PAUSE); GetWindowTextW(p,cur,64); if(wcscmp(cur,pz)){ SetWindowTextW(p,pz); InvalidateRect(p,nullptr,FALSE); } }
    TrTradesRefresh(); }
static void TrCloseBot(bool everything){
    if(!g_trConn){ Msg("MetaTrader 5 is not connected","The bridge is not answering, so Poneglyph cannot close trades. Close them in MetaTrader 5 itself: Trade tab, right-click, Close."); return; }
    if(everything&&!Ask("Close EVERY trade?","This closes every open trade on the account, including trades the bot did not open. Continue?")) return;
    TrSendLine(std::to_string(TrNewId())+(everything?"|CLOSEEVERY\n":"|CLOSEALL\n")); g_tg.paused=true; g_tg.pauseWhy="you pressed Close All. Press Resume to let the bot trade again."; TrLog(everything?"Close EVERYTHING sent. The bot is paused.":"Close all bot trades sent. The bot is paused."); TrRefresh(); }
// ---- Automatic bridge set-up: copies the bridge program into every MetaTrader 5 found, compiles it with MetaEditor and checks the result.
static std::mutex g_trSetupMu; static std::string g_trSetupMsg; static std::atomic<bool> g_trSetupBusy(false), g_trSetupDone(false);
static std::wstring TrUtf16File(const fs::path& p){ std::ifstream f(p,std::ios::binary); std::string raw((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>()); std::wstring w; size_t i=0; if(raw.size()>=2&&(unsigned char)raw[0]==0xFF&&(unsigned char)raw[1]==0xFE) i=2;
    for(;i+1<raw.size();i+=2) w.push_back((wchar_t)((unsigned char)raw[i]|((unsigned char)raw[i+1]<<8))); while(!w.empty()&&(w.back()==L'\r'||w.back()==L'\n'||w.back()==0||w.back()==L' ')) w.pop_back(); return w; }
static const char* kTrChartTpl=R"PGTPL(<chart>
id=134293288816964391
symbol=XAUUSDm
description=Gold vs US Dollar
period_type=0
period_size=15
digits=3
tick_size=0.000000
position_time=1797307200
scale_fix=0
scale_fixed_min=3612.710000
scale_fixed_max=3700.340000
scale_fix11=0
scale_bar=0
scale_bar_val=1.000000
scale=8
mode=1
fore=0
grid=0
volume=0
scroll=1
shift=1
shift_size=19.082377
fixed_pos=0.000000
ticker=1
ohlc=0
one_click=0
one_click_btn=1
bidline=1
askline=1
lastline=0
days=0
descriptions=0
tradelines=1
tradehistory=0
window_left=889
window_top=0
window_right=1920
window_bottom=785
window_type=1
floating=0
floating_left=890
floating_top=45
floating_right=1920
floating_bottom=830
floating_type=1
floating_toolbar=1
floating_tbstate=
background_color=0
foreground_color=16777215
barup_color=3329330
bardown_color=255
bullcandle_color=3329330
bearcandle_color=255
chartline_color=16777215
volumes_color=16776960
grid_color=12632256
bidline_color=65535
askline_color=65535
lastline_color=65535
stops_color=17919
windows_total=1

<window>
height=100.000000
objects=1

<indicator>
name=Main
path=
apply=1
show_data=1
scale_inherit=0
scale_line=0
scale_line_percent=50
scale_line_value=0.000000
scale_fix_min=0
scale_fix_min_val=0.000000
scale_fix_max=0
scale_fix_max_val=0.000000
expertmode=0
fixed_height=-1
</indicator>

<indicator>
name=Custom Indicator
path=Indicators\Examples\AMA.ex5
apply=2
show_data=1
scale_inherit=0
scale_line=0
scale_line_percent=50
scale_line_value=0.000000
scale_fix_min=0
scale_fix_min_val=0.000000
scale_fix_max=0
scale_fix_max_val=0.000000
expertmode=0
fixed_height=-1

<graph>
name=AMA(10,2,30)
draw=1
style=0
width=1
arrow=251
color=255
</graph>
<inputs>
InpPeriodAMA=10
InpFastPeriodEMA=2
InpSlowPeriodEMA=30
InpShiftAMA=0
</inputs>
</indicator>

<indicator>
name=Adaptive Moving Average
path=
apply=1
show_data=1
scale_inherit=0
scale_line=0
scale_line_percent=50
scale_line_value=0.000000
scale_fix_min=0
scale_fix_min_val=0.000000
scale_fix_max=0
scale_fix_max_val=0.000000
expertmode=0
fixed_height=-1

<graph>
name=
draw=129
style=0
width=1
arrow=251
color=255
</graph>
fast_ema=2
slow_ema=30
period=10
</indicator>
<object>
type=20
name=M15 Rectangle 49031
color=3937500
width=3
background=1
filling=0
date1=1797525900
date2=1797350400
value1=3694.169491
value2=3687.157882
</object>

</window>
</chart>)PGTPL";
static void TrWriteTemplates(const fs::path& data){ std::string u; u+=(char)0xFF; u+=(char)0xFE; std::string src=kTrChartTpl, t2; for(char ch:src){ if(ch=='\r') continue; if(ch=='\n') t2+="\r\n"; else t2+=ch; } for(char ch:t2){ u+=ch; u+='\0'; }
    std::error_code ec; for(const wchar_t* sub:{L"Profiles",L"MQL5\\Profiles"}){ fs::path d=data/sub/L"Templates"; fs::create_directories(d,ec); TrWriteAtomic(d/L"VenomXTrading.tpl",u); } }
struct TrTerm{ fs::path data, inst; };
static std::vector<TrTerm> TrInstallAll(std::string& rep,int& found,int& ok){
    std::vector<TrTerm> out; std::error_code ec; wchar_t ap[MAX_PATH]={0}; fs::path root; if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_APPDATA,nullptr,0,ap))&&ap[0]) root=fs::path(ap)/L"MetaQuotes"/L"Terminal";
    if(!root.empty()&&fs::is_directory(root,ec)) for(auto& e:fs::directory_iterator(root,ec)){
        fs::path ex=e.path()/L"MQL5"/L"Experts"; if(!fs::is_directory(ex,ec)) continue; found++;
        fs::path mq5=ex/L"PoneglyphBridge.mq5", ex5=ex/L"PoneglyphBridge.ex5"; std::string label=pathToUtf8(e.path().filename());
        if(!TrWriteAtomic(mq5,kTrBridgeEa)){ rep+="  "+label+": could not write the bridge file.\n"; continue; }
        TrWriteTemplates(e.path());
        std::wstring inst=TrUtf16File(e.path()/L"origin.txt"); fs::path me=fs::path(inst)/L"metaeditor64.exe";
        if(inst.empty()||!fs::exists(me,ec)){ rep+="  "+label+": file installed, but MetaEditor was not found, so compile it yourself (F4, then F7).\n"; continue; }
        auto before=fs::exists(ex5,ec)?fs::last_write_time(ex5,ec):fs::file_time_type::min(); fs::path lg=ex/L"PoneglyphBridge.compile.log"; fs::remove(lg,ec);
        std::wstring cmd=L"\""+me.wstring()+L"\" /compile:\""+mq5.wstring()+L"\" /log:\""+lg.wstring()+L"\""; STARTUPINFOW si{}; si.cb=sizeof si; PROCESS_INFORMATION pi{}; std::vector<wchar_t> cb(cmd.begin(),cmd.end()); cb.push_back(0);
        if(CreateProcessW(nullptr,cb.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){ WaitForSingleObject(pi.hProcess,120000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); } else { rep+="  "+label+": MetaEditor could not be started.\n"; continue; }
        bool built=fs::exists(ex5,ec)&&fs::last_write_time(ex5,ec)>before; std::string firstErr; { std::string l=U(TrUtf16File(lg)); std::string lo=TrLower(l); size_t q=lo.find("error"); size_t r=lo.find("0 errors"); if(!built&&q!=std::string::npos&&r==std::string::npos){ size_t b=l.rfind('\n',q); b=(b==std::string::npos)?0:b+1; size_t en=l.find('\n',q); firstErr=l.substr(b,en==std::string::npos?std::string::npos:en-b); if(firstErr.size()>200) firstErr.resize(200); } }
        if(built){ ok++; out.push_back(TrTerm{e.path(),fs::path(inst)}); rep+="  "+label+": installed and compiled with no errors.\n"; } else rep+="  "+label+": installed, but the compile did not finish"+(firstErr.empty()?std::string("."):": "+firstErr)+"\n"; }
    if(!found) rep="No MetaTrader 5 data folder was found on this PC. Install and start MetaTrader 5 once, then press this button again.\n";
    return out; }
static void TrSetupWorker(){ std::string rep; int found=0, ok=0; TrInstallAll(rep,found,ok);
    { std::lock_guard<std::mutex> lk(g_trSetupMu); g_trSetupMsg=rep+(ok?"\nLast step, done once in MetaTrader 5: drag PoneglyphBridge from the Navigator (Expert Advisors) onto the chart you want to trade and make sure the Algo Trading button is green. After that Poneglyph connects by itself every time.":""); }
    g_trSetupDone=true; g_trSetupBusy=false; }
// ---- Automatic connection fix: Poneglyph does what a person would do. It makes sure the bridge is installed and compiled, closes MetaTrader 5 politely,
// starts it again with the bridge attached to a chart (MetaTrader 5's own startup file) and Algo Trading switched on, then waits until the bridge answers.
static std::mutex g_trFixMu; static std::vector<std::string> g_trFixLines; static std::atomic<bool> g_trFixBusy(false), g_trFixOk(false), g_trFixFinished(false);
static void TrFixSay(const std::string& m){ std::lock_guard<std::mutex> lk(g_trFixMu); g_trFixLines.push_back(m); }
static std::wstring TrNormDir(const fs::path& p){ std::wstring w=p.lexically_normal().wstring(); while(!w.empty()&&(w.back()==L'\\'||w.back()==L'/')) w.pop_back(); return w; }
static std::vector<DWORD> TrFindMt5(const fs::path& inst){
    std::vector<DWORD> out; HANDLE sn=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0); if(sn==INVALID_HANDLE_VALUE) return out; PROCESSENTRY32W pe; pe.dwSize=sizeof pe; std::wstring want=TrNormDir(inst);
    if(Process32FirstW(sn,&pe)) do{ if(_wcsicmp(pe.szExeFile,L"terminal64.exe")!=0) continue; HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pe.th32ProcessID); if(!h) continue; wchar_t buf[MAX_PATH*2]={0}; DWORD n=(DWORD)(sizeof buf/sizeof buf[0]);
        if(QueryFullProcessImageNameW(h,0,buf,&n)){ std::wstring dir=TrNormDir(fs::path(buf).parent_path()); if(_wcsicmp(dir.c_str(),want.c_str())==0) out.push_back(pe.th32ProcessID); } CloseHandle(h); } while(Process32NextW(sn,&pe));
    CloseHandle(sn); return out; }
static BOOL CALLBACK TrCloseWinCb(HWND h,LPARAM l){ DWORD pid=0; GetWindowThreadProcessId(h,&pid); if(pid==(DWORD)l&&IsWindowVisible(h)) PostMessageW(h,WM_CLOSE,0,0); return TRUE; }
static void TrFixWorker(std::string symbol,bool wantRestart){
    struct Done{ ~Done(){ g_trFixFinished=true; g_trFixBusy=false; } } done;
    std::error_code ec; std::string rep; int found=0, ok=0; TrFixSay("Checking that the bridge is installed and compiled.");
    std::vector<TrTerm> terms=TrInstallAll(rep,found,ok); if(terms.empty()){ TrFixSay("FAILED: "+(found?std::string("the bridge could not be compiled.\n"+rep):rep)); return; }
    TrTerm tm=terms[0]; for(auto& t:terms) if(!TrFindMt5(t.inst).empty()){ tm=t; break; }
    fs::path exe=tm.inst/L"terminal64.exe"; if(!fs::exists(exe,ec)){ TrFixSay("FAILED: terminal64.exe was not found in "+pathToUtf8(tm.inst)+"."); return; }
    auto pids=TrFindMt5(tm.inst);
    if(!pids.empty()){ if(!wantRestart){ TrFixSay("FAILED: MetaTrader 5 is running and a restart was not allowed."); return; }
        TrFixSay("Closing MetaTrader 5 politely (your open trades stay open on the broker's server)."); for(DWORD pid:pids) EnumWindows(TrCloseWinCb,(LPARAM)pid);
        for(DWORD pid:pids){ HANDLE h=OpenProcess(SYNCHRONIZE,FALSE,pid); if(h){ WaitForSingleObject(h,45000); CloseHandle(h); } }
        if(!TrFindMt5(tm.inst).empty()){ TrFixSay("FAILED: MetaTrader 5 did not close. Close it yourself and press the button again."); return; } Sleep(1500); }
    fs::path ini=tm.data/L"Poneglyph_start.ini"; { std::string t="[StartUp]\r\nExpert=PoneglyphBridge\r\nSymbol="+symbol+"\r\nPeriod=M1\r\n\r\n[Experts]\r\nEnabled=1\r\nAllowLiveTrading=1\r\nAccount=0\r\nProfile=0\r\n"; if(!TrWriteAtomic(ini,t)){ TrFixSay("FAILED: the start file could not be written."); return; } }
    fs::path state=TrBridgeDir()/L"state.txt"; auto before=fs::file_time_type::clock::now();
    std::wstring cmd=L"\""+exe.wstring()+L"\" /config:\""+ini.wstring()+L"\""; STARTUPINFOW si{}; si.cb=sizeof si; PROCESS_INFORMATION pi{}; std::vector<wchar_t> cb(cmd.begin(),cmd.end()); cb.push_back(0);
    TrFixSay("Starting MetaTrader 5 with the bridge on "+symbol+" and Algo Trading on."); if(!CreateProcessW(nullptr,cb.data(),nullptr,nullptr,FALSE,0,nullptr,tm.inst.wstring().c_str(),&si,&pi)){ TrFixSay("FAILED: MetaTrader 5 could not be started."); return; } CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    for(int i=0;i<75;i++){ Sleep(2000); if(fs::exists(state,ec)){ auto lw=fs::last_write_time(state,ec); if(!ec&&lw>before){ g_trFixOk=true; TrFixSay("Connected: the bridge is answering."); return; } } }
    TrFixSay("FAILED: MetaTrader 5 started but the bridge did not answer within 2.5 minutes. Most often MetaTrader 5 is waiting for you to log in: log in once with 'Save account information' ticked, and Poneglyph will do the rest from then on."); }
static void TrFixStart(bool manual){
    if(g_trFixBusy) return; std::string sym=g_trLastSym; if(!g_trWl.empty()&&(sym.empty()||!g_trWl.count(sym))) sym=*g_trWl.begin();
    if(sym.empty()){ if(!manual) return; std::string v="XAUUSDm"; if(!TrInputBox(g_trWnd,"Which symbol?","Which symbol should the bridge open on?\n(For example XAUUSDm or BTCUSDm. Other symbols are chosen in Setup.)",v)||v.empty()) return; sym=v; }
    if(!g_trFixConsent){ if(!Ask("Let Poneglyph fix the connection?","Poneglyph can reconnect MetaTrader 5 by itself, the way you would: it closes MetaTrader 5, starts it again with the bridge on "+sym+", and waits until the bridge answers. Your open trades stay open on the broker's server and your charts come back.\n\nDo this now, and automatically whenever the bridge stops answering while the bot is on?")){ return; } g_trFixConsent=true; TrSave(); }
    g_trFixBusy=true; g_trFixFinished=false; g_trFixOk=false; TrLog("Fixing the connection. This takes up to a minute or two."); std::thread(TrFixWorker,sym,true).detach(); }
static void TrFixPoll(){ std::vector<std::string> v; { std::lock_guard<std::mutex> lk(g_trFixMu); v.swap(g_trFixLines); } for(auto& l:v) TrLog(l);
    if(g_trFixFinished.exchange(false)){ if(g_trFixOk){ if(!g_trConn){ g_trFixFinished=true; return; } g_trFixOk=false; if(g_trStartAfterFix){ g_trStartAfterFix=false; TrStartStop(); } } else { g_trStartAfterFix=false; std::string last=v.empty()?std::string():v.back(); Msg("The connection could not be fixed",last.empty()?std::string("The bridge did not answer."):last); } } }
// Runs every tick. 'connected' false = the bridge is silent; true = it answers but Algo Trading is off. Only while the bot is switched on.
static void TrFixTick(bool connected){ static ULONGLONG since=0, lastTry=0; ULONGLONG now=GetTickCount64(); bool bad=!connected||!g_ts.algoOk; if(!bad||g_tc.mode!=1||!g_trFixConsent||g_trFixBusy){ since=0; return; } if(!since) since=now;
    if(now-since>60000ull&&now-lastTry>600000ull){ lastTry=now; TrFixStart(false); } }
// Sogeking's regular check (every 15 s): link to MetaTrader 5, news feed (a sign the internet works), Local AI, and every open bot trade. Each problem is reported once in the log.
static void TrAudit(){
    static ULONGLONG at=0; static std::set<std::string> told; static int prevConn=-1; ULONGLONG now=GetTickCount64(); if(now-at<15000ull) return; at=now; std::string h;
    auto alert=[&](const std::string& k,const std::string& m){ if(told.insert(k).second) TrLog("Sogeking check: "+m); };
    if(prevConn!=-1&&prevConn!=(g_trConn?1:0)) TrLog(g_trConn?"Sogeking check: the link to MetaTrader 5 is back.":"Sogeking check: the link to MetaTrader 5 is DOWN. Open trades keep their stop loss and take profit inside MetaTrader 5."); prevConn=g_trConn?1:0;
    h+=std::string("MetaTrader 5 link: ")+(g_trConn?"up":"DOWN");
    if(g_tc.useWeb){ long long age=g_trNewsAt>0?(long long)time(nullptr)-g_trNewsAt:-1; h+="   News feed: "+(age<0?std::string("not read yet"):age<=1800?"fresh ("+std::to_string(age/60)+" min ago)":std::string("STALE, the internet or the news sources may be down")); if(age>1800) alert("news"+std::to_string(age/3600),"the news feed has not updated for over 30 minutes. Check the internet connection."); }
    h+=std::string("   Local AI: ")+(LocalAiReady()?"ready":"not running");
    int bad=0; if(g_trConn){ if(!TrBridgeNew()) alert("oldbridge","the bridge in MetaTrader 5 is old and does not trail stops. Press 'Set up the bridge for me'.");
        for(auto& p:g_ts.pos){ if(p.magic!=kTrMagic) continue; std::string tk=std::to_string(p.ticket); if(p.sl<=0){ bad++; alert("nosl"+tk,"trade "+tk+" ("+p.symbol+") has no stop loss."); }
            auto it=g_ts.trl.find(p.ticket); if(it!=g_ts.trl.end()&&!it->second.note.empty()&&it->second.note!="moved"){ bad++; alert("ref"+tk+it->second.note,"trade "+tk+": "+it->second.note); } } }
    h+="   Trades needing attention: "+std::to_string(bad)+"\n"; g_trHealth=h; TrCrossCheck(); }
// Poneglyph steps in: a bot trade that has been in profit for a while without its stop loss reaching break-even gets the stop moved by Poneglyph itself.
static void TrWatchdog(){
    if(!g_trConn||!g_trTrail||atof(g_ts.eaVer.c_str())<1.795) return; static std::map<long long,ULONGLONG> since, sent; ULONGLONG now=GetTickCount64();
    for(auto& p:g_ts.pos){ if(p.magic!=kTrMagic||p.sl<=0) continue; bool buy=(p.type==0); bool unsafe=buy?(p.sl<p.open):(p.sl>p.open);
        if(p.profit<=0||!unsafe||TrCurPips(p)<TrStepPips(TrKeyOf(p.comment))){ since.erase(p.ticket); continue; } auto it=since.find(p.ticket); if(it==since.end()){ since[p.ticket]=now; continue; }
        int key=TrKeyOf(p.comment); ULONGLONG wait=(key==10005||key==10010||key==10015)?15000ull:(key==10030||key==1||key==3)?60000ull:240000ull; if(now-it->second<wait) continue;
        auto sn=sent.find(p.ticket); if(sn!=sent.end()&&now-sn->second<30000ull) continue; sent[p.ticket]=now;
        double spr=0,pt=0; if(p.symbol==g_ts.symbol){ spr=g_ts.spread; pt=g_ts.sp.point; } else { auto x=g_ts.x.find(p.symbol); if(x!=g_ts.x.end()){ spr=x->second.spread; pt=x->second.sp.point; } } if(pt<=0) continue;
        double be=buy?p.open+spr*pt:p.open-spr*pt; TrSendLine(std::to_string(TrNewId())+"|MODSL|"+std::to_string(p.ticket)+"|"+TrFmt(be,8)+"\n");
        TrLog("Poneglyph stepped in: trade "+std::to_string(p.ticket)+" ("+p.symbol+") is in profit but its stop was still on the losing side, so Poneglyph asked the bridge to move it to break-even."); } }
static void TrBridgeUpdateTick(){ static bool upd=false; if(!upd&&g_trConn&&g_ts.eaVer!="1.97"&&(g_tc.mode!=1||!TrAnyBotTrade())&&!g_trFixBusy&&!g_trFixFinished.load()){ upd=true; TrLog(std::string("The bridge inside MetaTrader 5 is an older version (")+(g_ts.eaVer.empty()?std::string("before 1.50"):g_ts.eaVer)+"). Poneglyph updates it now so every selected symbol can be scanned."); g_trStartAfterFix=false; TrFixStart(false); } }
static void TrInstallBridge(){ g_trStartAfterFix=false; TrFixStart(true); }
static void TrSetupPoll(){ if(!g_trSetupDone.exchange(false)) return; std::string m; { std::lock_guard<std::mutex> lk(g_trSetupMu); m=g_trSetupMsg; } TrLog("Bridge set-up finished."); Msg("Bridge set-up",m); }
static void TrStartStop();
static void TrStartStopImpl();
// Diagnostic Scan: checks the link, the data and the sums and says plainly what is wrong. It sends one PING and changes nothing.
static void TrDiagScan(){
    int bad=0; std::string t="DIAGNOSTIC SCAN\n\nCONNECTION\n"; auto line=[&](bool ok,const std::string& m){ t+=std::string(ok?"  OK       ":"  PROBLEM  ")+m+"\n"; if(!ok) bad++; };
    line(g_trConn,g_trConn?"MetaTrader 5 is answering (full data "+std::to_string(g_trAgeMs)+" ms old)":std::string("MetaTrader 5 is not answering"));
    if(g_trConn){
        line(g_ts.eaVer=="1.97","bridge version "+(g_ts.eaVer.empty()?std::string("unknown"):g_ts.eaVer)+" (needed: 1.97)");
        line(g_trLiveOk&&g_trLiveAge<=1000,g_trLiveOk?"live feed "+std::to_string(g_trLiveAge)+" ms old":std::string("no live feed (old bridge, or MetaTrader 5 is frozen)"));
        line(g_ts.algoOk,"Algo Trading switched on in MetaTrader 5"); line(!g_ts.real,g_ts.real?"REAL MONEY account. Test on a demo account first":"demo account");
        t+="\nOPEN BOT TRADES\n"; int n=0; for(const auto& p:g_ts.pos){ if(p.magic!=kTrMagic) continue; n++; auto it=g_ts.trl.find(p.ticket); const bool have=it!=g_ts.trl.end(); const double mine=TrCurPips(p);
            line(p.sl>0&&have&&std::fabs(mine-it->second.curPips)<=TrStepPips(TrKeyOf(p.comment)),p.symbol+" "+std::to_string(p.ticket)+": "+TrPipFmt(mine)+" here, "+(have?TrPipFmt(it->second.curPips):std::string("nothing"))+" in MetaTrader 5"+(p.sl>0?"":", NO STOP LOSS")); }
        if(!n) t+="  none open\n";
        t+="\nSYMBOLS (check the pip size against your broker)\n";
        for(const auto& sym:TrTargets()) if(!TrWithSym(sym,[&]{ const double pip=TrPipSize(sym,g_ts.sp.point); auto h=g_trHtf.find(sym); const int htf=h==g_trHtf.end()?0:(int)h->second.size(); std::string old; for(int k=0;k<kTrTfN;k++){ if(!((g_tc.tfMask>>k)&1)) continue; const int key=kTrTfs[k].min; auto q=g_ts.tf.find(key); if(q==g_ts.tf.end()||q->second.size()<80||g_ts.t-q->second.back().t>3LL*TrTfSec(key)+120) old+=" "+TrTfShort(key); }
            line(htf>=6&&old.empty(),sym+": 1 pip = "+TrFmt(pip,pip<0.001?4:2)+", spread "+TrFmt(pip>0?g_ts.spread*g_ts.sp.point/pip:0.0,1)+" pips, higher timeframes "+std::to_string(htf)+"/8"+(old.empty()?std::string():", missing or old candles:"+old+" (normal when the market is closed)")); })) line(false,sym+": no data from MetaTrader 5"); }
    t+="\nCALCULATIONS (self-test)\n";
    line(TrPipSize("XAUUSDm",0.001)==0.10&&TrPipSize("USDJPYm",0.001)==0.01&&TrPipSize("EURUSDm",0.00001)==0.0001&&TrPipSize("BTCUSDm",0.01)==10.0,"pip sizes: Gold 0.10, JPY 0.01, forex 0.0001, BTC 10.00");
    { TrExitRules x; x.tfSec=60; x.stepDist=0.5; x.trail=true; std::vector<TrBar> b(3); b[0].c=b[0].h=b[0].l=100; b[1].t=60; b[1].h=b[1].c=101.2; b[1].l=100.2; b[2].t=120; b[2].h=101; b[2].c=b[2].l=99; double r=0; size_t ex=0; line(TrOutcome(b,0,1,2.0,0.0,r,ex,x)&&std::fabs(r-0.5)<1e-9,"step trailing locks two steps and keeps them"); }
    { std::vector<TrLevel> lv={{99.0,30},{99.0,60},{99.0,240},{99.0,1440}}; const int five[5]={0,0,0,0,0}; line(TrSrWhy(lv,five,99.2,-1,1.0,0.5,4).find("SUPPORT")!=std::string::npos,"a sell into support shared by 4 timeframes is refused"); line(TrSrWhy(lv,five,99.2,-1,1.0,0.5,6).empty(),"a weaker zone than the gatekeeper asks for does not block"); }
    t+="\nResult: "+(bad?std::to_string(bad)+" problem(s) found, see above.":std::string("no problem found."))+"\n";
    g_trDiag=t; if(g_trConn){ g_trPingId=TrNewId(); g_trPingAt=GetTickCount64(); TrSendLine(std::to_string(g_trPingId)+"|PING\n"); } TrLog("Diagnostic scan finished: "+std::to_string(bad)+" problem(s)."); }
// Closes the bot's own trades that are in profit right now. Trades opened by hand are left alone.
static void TrCloseBotProfit(){
    if(!g_trConn){ Msg("MetaTrader 5 is not connected","Close them in MetaTrader 5 itself."); return; }
    int n=0; for(auto& p:g_ts.pos) if(p.magic==kTrMagic&&p.profit>0){ TrSendLine(std::to_string(TrNewId())+"|CLOSE|"+std::to_string(p.ticket)+"\n"); n++; }
    TrLog(n?"Close sent for "+std::to_string(n)+" profitable bot trade(s).":std::string("No bot trade is in profit right now.")); TrRefresh(); }
static void TrStartStop(){ if(g_tc.mode!=1&&!g_trConn){ g_trStartAfterFix=true; TrFixStart(true); if(!g_trFixBusy) g_trStartAfterFix=false; return; } TrStartStopImpl(); }
static void TrStartStopImpl(){
    if(g_tc.mode==1){ g_tc.mode=0; TrLog("Bot stopped (watch only). Open trades stay open with their stop loss."); TrRefresh(); return; }
    if(!g_trConn){ Msg("MetaTrader 5 is not connected","Finish the Setup tab first. The bridge must be running on a chart."); return; }
    if(g_ts.real&&!g_trRealOk){ if(!Ask("REAL MONEY account","This MetaTrader 5 account is REAL. The bot will place real trades with real money and can lose it. It follows fixed rules and nothing guarantees profit.\n\nStart trading on this account for this session?")) return; g_trRealOk=true; }
    g_tc.mode=1; TrLog(std::string("Bot started on a ")+g_ts.mode+" account."+(g_trFocus?" Focus mode: studying and syncing wait while the bot trades.":"")); TrMinMain(); TrRefresh(); }
// ---- Floating overlay: a small window that stays on top of MetaTrader 5 and never takes the keyboard focus.
// It keeps its own dark colours on purpose (it sits over price charts) and never touches the theme settings.
static HFONT g_hudF=nullptr, g_hudFB=nullptr, g_hudFS=nullptr, g_hudFBig=nullptr;
static std::vector<std::pair<RECT,int>> g_hudHit;
#define kHBg (T().bg)
#define kHBar (T().sidebar)
#define kHSur (T().panelHi)
#define kHSur2 (Mix(T().panelHi,T().border,0.45))
#define kHBrd (T().border)
#define kHTxt (T().text)
#define kHMut (T().dim)
#define kHGold (T().accent)
static const COLORREF kHGrn=RGB(62,190,142), kHRed=RGB(226,106,116);
static void HudBox(HDC dc,RECT r,COLORREF fill,COLORREF line,int rad,int pw=1){
    HBRUSH b=CreateSolidBrush(fill); HPEN p=(line==CLR_NONE)?CreatePen(PS_NULL,0,0):CreatePen(PS_SOLID,pw,line);
    HGDIOBJ ob=SelectObject(dc,b), op=SelectObject(dc,p); hudweb::RoundRect(dc,r.left,r.top,r.right,r.bottom,rad,rad); SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(b); DeleteObject(p); }
static void HudTxt(HDC dc,const std::string& s,RECT r,COLORREF c,HFONT f,UINT fmt){
    SelectObject(dc,f); SetTextColor(dc,c); SetBkMode(dc,TRANSPARENT); std::wstring w=W(s); hudweb::DrawTextW(dc,w.c_str(),-1,&r,fmt|DT_NOPREFIX); }
static void HudDot(HDC dc,int cx,int cy,int rad,COLORREF c){
    HBRUSH b=CreateSolidBrush(c); HPEN p=CreatePen(PS_NULL,0,0); HGDIOBJ ob=SelectObject(dc,b), op=SelectObject(dc,p); hudweb::Ellipse(dc,cx-rad,cy-rad,cx+rad,cy+rad); SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(b); DeleteObject(p); }
static void HudLine(HDC dc,int x1,int y1,int x2,int y2,COLORREF c,int w){
    HPEN p=CreatePen(PS_SOLID,w,c); HGDIOBJ op=SelectObject(dc,p); MoveToEx(dc,x1,y1,nullptr); hudweb::LineTo(dc,x2,y2); SelectObject(dc,op); DeleteObject(p); }
static void HudTri(HDC dc,POINT a,POINT b,POINT c,COLORREF col){
    POINT t[3]={a,b,c}; HBRUSH br=CreateSolidBrush(col); HPEN p=CreatePen(PS_NULL,0,0); HGDIOBJ ob=SelectObject(dc,br), op=SelectObject(dc,p); hudweb::Polygon(dc,t,3); SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(br); DeleteObject(p); }
static std::string HudTfName(int m){ if(m>=10000) return std::to_string(m-10000)+"s"; return m==1?"M1":m==5?"M5":m==15?"M15":m==60?"H1":m==240?"H4":"D1"; }
static std::string TrBadge(const std::string& sym){ std::string b; for(char c:sym){ if(std::isalpha((unsigned char)c)) b+=(char)std::toupper((unsigned char)c); if(b.size()>=3) break; } return b.empty()?std::string("-"):b; }
static int HudTf(){ for(int k=0;k<kTrTfN;k++) if((g_tc.tfMask>>k)&1) return kTrTfs[k].min; return 15; }
static bool HudSignalRecent(){ return g_hudSigDir!=0 && g_hudSigTick!=0 && GetTickCount64()-g_hudSigTick<600000ull; }
static std::string HudFocusSym(){ if(g_trPending.dir!=0&&!g_trPending.sym.empty()) return g_trPending.sym; if(HudSignalRecent()&&!g_hudSigSym.empty()) return g_hudSigSym; if(!g_trWl.empty()&&!g_trWl.count(g_ts.symbol)) return *g_trWl.begin(); return g_ts.symbol; }
struct HudRd{ bool ok=false; std::vector<double> cl,rs,rg; double rsi=50,atr=0,atrAvg=0,chg=0,hi=0,lo=0,px=0,trend=0; };
static HudRd HudRead(const std::vector<TrBar>& v){
    HudRd r; if(v.size()<35) return r; size_t n=std::min<size_t>(v.size(),90); IxB b(v.end()-(long)n,v.end()); auto rs=IxRsiS(b,14); auto at=IxAtrS(b,14); size_t m=b.size(); size_t k=std::min<size_t>(m,40);
    for(size_t i=m-k;i<m;i++){ r.cl.push_back(b[i].c); r.rs.push_back(rs[i]); r.rg.push_back(b[i].h-b[i].l); }
    r.rsi=rs[m-1]; r.atr=at[m-1]; double sa=0; for(size_t i=m-k;i<m;i++) sa+=at[i]; r.atrAvg=sa/(double)k; r.px=b[m-1].c; r.hi=-1e300; r.lo=1e300; for(double c:r.cl){ r.hi=std::max(r.hi,c); r.lo=std::min(r.lo,c); }
    double ref=b[m-21].c; r.chg=ref!=0.0?(r.px/ref-1.0)*100.0:0.0; double s10=0,s30=0; for(size_t i=m-10;i<m;i++) s10+=b[i].c; for(size_t i=m-30;i<m;i++) s30+=b[i].c; s10/=10.0; s30/=30.0; r.trend=(s10-s30)/std::max(1e-12,r.atr); r.ok=true; return r; }
static HFONT g_hudFMed=nullptr;
static void HudSpark(HDC dc,RECT r,const std::vector<double>& d,COLORREF c,int w,bool glow){
    if(d.size()<2||r.right<=r.left||r.bottom<=r.top) return; double lo=1e300,hi=-1e300; for(double x:d){ lo=std::min(lo,x); hi=std::max(hi,x); } if(hi-lo<1e-12) hi=lo+1e-6;
    std::vector<POINT> pt; pt.reserve(d.size()); for(size_t i=0;i<d.size();i++){ POINT q; q.x=r.left+(LONG)((double)(r.right-r.left)*(double)i/(double)(d.size()-1)); q.y=r.bottom-(LONG)((double)(r.bottom-r.top)*(d[i]-lo)/(hi-lo)); pt.push_back(q); }
    if(glow){ HPEN p1=CreatePen(PS_SOLID,w+4,Mix(kHSur,c,0.18)); HGDIOBJ op=SelectObject(dc,p1); hudweb::Polyline(dc,pt.data(),(int)pt.size()); HPEN p2=CreatePen(PS_SOLID,w+2,Mix(kHSur,c,0.40)); SelectObject(dc,p2); hudweb::Polyline(dc,pt.data(),(int)pt.size()); SelectObject(dc,op); DeleteObject(p1); DeleteObject(p2); }
    HPEN p=CreatePen(PS_SOLID,w,c); HGDIOBJ op2=SelectObject(dc,p); hudweb::Polyline(dc,pt.data(),(int)pt.size()); SelectObject(dc,op2); DeleteObject(p); }
static void HudPaint(HDC dc,RECT rc){
    g_hudHit.clear(); const ULONGLONG now=GetTickCount64(); const int W0=rc.right, H0=rc.bottom, X=S(12);
    { HBRUSH bg=CreateSolidBrush(kHBg); hudweb::FillRect(dc,&rc,bg); DeleteObject(bg); }
    RECT bar={0,0,W0,S(40)}; { HBRUSH bb=CreateSolidBrush(kHBar); hudweb::FillRect(dc,&bar,bb); DeleteObject(bb); } HudLine(dc,0,S(40)-1,W0,S(40)-1,kHBrd,1);
    RECT badge={X,S(10),X+S(26),S(30)}; HudBox(dc,badge,kHGrn,CLR_NONE,S(8)); HudTxt(dc,"PG",badge,RGB(4,23,15),g_hudFB,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    int bx=W0-X-S(24); RECT bClose={bx,S(8),bx+S(24),S(32)}; bx-=S(28); RECT bCol={bx,S(8),bx+S(24),S(32)}; bx-=S(28); RECT bOp={bx,S(8),bx+S(24),S(32)}; bx-=S(28); RECT bPin={bx,S(8),bx+S(24),S(32)};
    g_hudHit.push_back({bPin,1}); g_hudHit.push_back({bOp,2}); g_hudHit.push_back({bCol,3}); g_hudHit.push_back({bClose,4});
    if(g_hudPin) HudBox(dc,bPin,kHSur2,kHBrd,S(8));
    { int cx=(bPin.left+bPin.right)/2, cy=(bPin.top+bPin.bottom)/2; COLORREF c=g_hudPin?kHGrn:kHMut; HudDot(dc,cx,cy-S(3),S(4),c); HudLine(dc,cx,cy,cx,cy+S(7),c,S(2)); }
    { int cx=(bOp.left+bOp.right)/2, cy=(bOp.top+bOp.bottom)/2, r0=S(6); HPEN p=CreatePen(PS_SOLID,S(1)+1,kHMut); HBRUSH nb=(HBRUSH)GetStockObject(NULL_BRUSH); HGDIOBJ op=SelectObject(dc,p), ob=SelectObject(dc,nb); hudweb::Ellipse(dc,cx-r0,cy-r0,cx+r0,cy+r0); SelectObject(dc,ob); HBRUSH fb=CreateSolidBrush(kHMut); SelectObject(dc,fb); Pie(dc,cx-r0,cy-r0,cx+r0,cy+r0,cx,cy-r0,cx,cy+r0); SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(fb); DeleteObject(p); }
    { int cx=(bCol.left+bCol.right)/2, cy=(bCol.top+bCol.bottom)/2; if(g_hudCollapsed){ HPEN p=CreatePen(PS_SOLID,S(1)+1,kHMut); HBRUSH nb=(HBRUSH)GetStockObject(NULL_BRUSH); HGDIOBJ op=SelectObject(dc,p), ob=SelectObject(dc,nb); hudweb::Rectangle(dc,cx-S(5),cy-S(5),cx+S(5),cy+S(5)); SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(p); } else HudLine(dc,cx-S(6),cy,cx+S(6),cy,kHMut,S(2)); }
    { int cx=(bClose.left+bClose.right)/2, cy=(bClose.top+bClose.bottom)/2, d=S(5); HudLine(dc,cx-d,cy-d,cx+d,cy+d,kHMut,S(2)); HudLine(dc,cx-d,cy+d,cx+d,cy-d,kHMut,S(2)); }
    const bool sigNow=HudSignalRecent(); const std::string sigTxt=sigNow?(g_hudSigDir>0?"BUY":"SELL"):"READY"; const COLORREF sigCol=sigNow?(g_hudSigDir>0?kHGrn:kHRed):kHGrn;
    if(g_hudCollapsed){
        RECT pill={X+S(34),S(9),bPin.left-S(8),S(31)}; HudBox(dc,pill,sigNow?(g_hudSigDir>0?RGB(14,38,31):RGB(46,20,24)):RGB(14,30,28),sigCol,S(22)); HudDot(dc,pill.left+S(12),(pill.top+pill.bottom)/2,S(3),g_trConn?kHGrn:kHRed);
        std::string sym=g_ts.symbol.empty()?std::string("-"):g_ts.symbol; RECT tr=pill; tr.left+=S(22); tr.right-=S(8); HudTxt(dc,sym+"   "+sigTxt,tr,sigCol,g_hudFB,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); return; }
    { RECT tr={X+S(34),S(8),X+S(150),S(32)}; HudTxt(dc,"Poneglyph BOT",tr,kHTxt,g_hudFB,DT_LEFT|DT_VCENTER|DT_SINGLELINE); HudDot(dc,X+S(34)+S(108),S(20),S(3),g_trConn?kHGrn:kHRed); }
    // tab slot: one dropdown that lists the views
    static const char* kViews[4]={"Signal","Trades","Risk","News"};
    RECT ts={X,S(46),W0-X,S(72)}; HudBox(dc,ts,kHSur2,kHBrd,S(10)); g_hudHit.push_back({ts,5}); { RECT tr=ts; tr.left+=S(12); HudTxt(dc,std::string("View:  ")+kViews[std::clamp(g_hudView,0,3)],tr,kHTxt,g_hudF,DT_LEFT|DT_VCENTER|DT_SINGLELINE); int ax=ts.right-S(20), ay=(ts.top+ts.bottom)/2; HudTri(dc,POINT{ax-S(5),ay-S(2)},POINT{ax+S(5),ay-S(2)},POINT{ax,ay+S(4)},kHMut); }
    int y=S(80); const int cw=W0-2*X; auto kv=[&](const std::string& k,const std::string& v,COLORREF vc){ RECT a={X+S(4),y,X+cw/2,y+S(24)}, b={X+cw/2,y,X+cw-S(4),y+S(24)}; HudTxt(dc,k,a,kHMut,g_hudF,DT_LEFT|DT_VCENTER|DT_SINGLELINE); HudTxt(dc,v,b,vc,g_hudFB,DT_RIGHT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); y+=S(28); };
    auto button=[&](RECT r,const std::string& t,int id,bool primary,COLORREF tc){ HudBox(dc,r,primary?kHGrn:kHSur2,primary?CLR_NONE:kHBrd,S(10)); HudTxt(dc,t,r,primary?RGB(3,21,13):tc,g_hudFB,DT_CENTER|DT_VCENTER|DT_SINGLELINE); g_hudHit.push_back({r,id}); };
    int own=0; double fl=0; for(auto& p:g_ts.pos){ fl+=p.profit; if(p.magic==kTrMagic) own++; }
    const int tfm=HudTf(); const bool resumeUp=g_tg.paused&&g_trResumeCard; const bool pendUp=!resumeUp&&g_trManual&&g_trPending.dir!=0; bool modalUp=g_hudModal&&!resumeUp&&!pendUp;
    if(g_hudView==0){
        TrXSym* hxs=nullptr; { std::string hs=HudFocusSym(); if(hs!=g_ts.symbol){ auto xi=g_ts.x.find(hs); if(xi!=g_ts.x.end()){ hxs=&xi->second; TrSwapSym(*hxs); } } }
        if(!g_hudFMed) g_hudFMed=CreateFontW(-S(22),0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,g_faceBody);
        auto itb=g_ts.tf.find(tfm); HudRd rd; if(itb!=g_ts.tf.end()) rd=HudRead(itb->second);
        const COLORREF glowC=sigNow?sigCol:kHGold;
        // pair row
        { RECT cd={X,y,W0-X,y+S(52)}; HudBox(dc,cd,kHSur,kHBrd,S(16)); RECT ic={cd.left+S(9),cd.top+S(8),cd.left+S(45),cd.top+S(44)}; HudBox(dc,ic,kHSur2,Mix(kHBrd,kHGold,0.5),S(36)); HudTxt(dc,TrBadge(g_ts.symbol),ic,kHGold,g_hudFS,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
          std::string sym=g_ts.symbol.empty()?std::string("No symbol yet"):g_ts.symbol; RECT n1={cd.left+S(54),cd.top+S(7),cd.right-S(96),cd.top+S(28)}, n2={cd.left+S(54),cd.top+S(28),cd.right-S(96),cd.top+S(46)};
          HudTxt(dc,sym,n1,kHTxt,g_hudFB,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); { SIZE sz{0,0}; SelectObject(dc,g_hudFB); std::wstring ws=W(sym); GetTextExtentPoint32W(dc,ws.c_str(),(int)ws.size(),&sz); int cx0=std::min((int)(n1.left+sz.cx+S(6)),(int)(cd.right-S(150))); RECT ch={cx0,cd.top+S(10),cx0+S(34),cd.top+S(25)}; HudBox(dc,ch,kHSur2,kHBrd,S(8)); HudTxt(dc,HudTfName(tfm),ch,kHMut,g_hudFS,DT_CENTER|DT_VCENTER|DT_SINGLELINE); }
          HudTxt(dc,g_trConn?(std::string(g_ts.mode.empty()?"MT5":g_ts.mode)+" account  -  spread "+TrFmt(g_ts.spread,0)):std::string("waiting for MetaTrader 5"),n2,kHMut,g_hudFS,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
          RECT tg={cd.right-S(86),cd.top+S(15),cd.right-S(10),cd.top+S(37)}; HudBox(dc,tg,Mix(kHBg,kHGold,0.18),Mix(kHBrd,kHGold,0.6),S(22)); HudDot(dc,tg.left+S(11),(tg.top+tg.bottom)/2,S(3),g_trConn?kHGrn:kHRed); RECT tt=tg; tt.left+=S(18); HudTxt(dc,g_tc.mode==1?"BOT ON":"WATCH",tt,kHGold,g_hudFS,DT_CENTER|DT_VCENTER|DT_SINGLELINE); }
        y+=S(60);
        // the big analysing panel
        { RECT st={X,y,W0-X,y+S(170)}; HudBox(dc,st,kHSur,Mix(kHBrd,glowC,0.45),S(18)); const bool noteNow=g_hudNoteTick&&now-g_hudNoteTick<9000ull; const bool analysing=g_trConn&&((now-g_hudScanTick<4000ull&&g_hudScanTick!=0)||noteNow);
          std::string head=sigNow?(g_hudSigDir>0?"Buy":"Sell"):!g_trConn?"Waiting...":analysing?"Analyzing...":"Watching"; std::string sub; if(!g_trConn) sub="Waiting for MetaTrader 5"; else if(sigNow) sub=std::string(g_hudSigDir>0?"Buy":"Sell")+" setup on "+HudTfName(g_hudSigTf?g_hudSigTf:tfm); else if(noteNow) sub=g_hudNote; else if(analysing) sub="Checking momentum..."; else sub="Monitoring the market";
          if(hudweb::rec){ const std::string vt=HudVoteText(tfm); auto num=[&](const char* key){ size_t q=vt.find(key); if(q==std::string::npos) return 0; size_t a=q; while(a>0&&std::isdigit((unsigned char)vt[a-1])) a--; return a<q?std::atoi(vt.c_str()+a):0; };
              hudweb::Gauge(st.left+S(32),st.top+S(34),S(22),glowC,analysing,num(" buy"),num(" sell"),sigNow?g_hudSigDir:0); }
          else
          { int cx=st.left+S(32), cy=st.top+S(34), r0=S(20); HPEN p=CreatePen(PS_SOLID,S(2),Mix(kHSur,glowC,0.55)); HBRUSH nb=CreateSolidBrush(Mix(kHSur,glowC,0.10)); HGDIOBJ op=SelectObject(dc,p), ob=SelectObject(dc,nb); hudweb::Ellipse(dc,cx-r0,cy-r0,cx+r0,cy+r0); SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(p); DeleteObject(nb);
            double rot=analysing?(double)(now/5%360)*3.14159265/180.0:1.5707963; for(int a=0;a<3;a++){ double ang=rot+a*2.0943951; HudLine(dc,cx,cy,cx+(int)(S(11)*std::cos(ang)),cy-(int)(S(11)*std::sin(ang)),glowC,S(2)); }
            if(analysing){ double a0=(double)(now/4%360)*3.14159265/180.0, a1=a0+3.14159265*1.2; HPEN p2=CreatePen(PS_SOLID,S(2),glowC); HGDIOBJ op2=SelectObject(dc,p2); hudweb::Arc(dc,cx-r0-S(4),cy-r0-S(4),cx+r0+S(4),cy+r0+S(4),cx+(int)((r0+S(4))*std::cos(a0)),cy-(int)((r0+S(4))*std::sin(a0)),cx+(int)((r0+S(4))*std::cos(a1)),cy-(int)((r0+S(4))*std::sin(a1))); SelectObject(dc,op2); DeleteObject(p2); } }
          RECT h1={st.left+S(62),st.top+S(12),st.right-S(86),st.top+S(40)}; HudTxt(dc,head,h1,sigNow?sigCol:kHTxt,g_hudFMed,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); RECT h2={st.left+S(62),st.top+S(40),st.right-S(86),st.top+S(58)}; HudTxt(dc,sub,h2,kHMut,g_hudFS,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
          { std::string pxs=!g_trConn?std::string("-"):TrFmt(g_ts.bid,g_ts.bid>=1000?2:g_ts.bid>=10?3:5); RECT pc={st.right-S(82),st.top+S(14),st.right-S(10),st.top+S(36)}; HudBox(dc,pc,Mix(kHBg,kHRed,0.12),Mix(kHBrd,kHRed,0.55),S(8)); HudTxt(dc,pxs,pc,kHRed,g_hudFS,DT_CENTER|DT_VCENTER|DT_SINGLELINE); }
          RECT sp={st.left+S(10),st.top+S(66),st.right-S(10),st.top+S(142)};
          if(rd.ok){ double lo=1e300,hi=-1e300; for(double x:rd.cl){ lo=std::min(lo,x); hi=std::max(hi,x); } if(hi-lo<1e-12) hi=lo+1e-6; const int nn=(int)rd.cl.size(); for(int px=sp.left;px<sp.right;px+=2){ double f=(double)(px-sp.left)/(double)std::max(1,(int)(sp.right-sp.left-1))*(double)(nn-1); int i0=(int)f; if(i0>=nn-1) i0=nn-2; double fr=f-(double)i0; double vv=rd.cl[i0]*(1.0-fr)+rd.cl[i0+1]*fr; int py=sp.bottom-(int)((double)(sp.bottom-sp.top)*(vv-lo)/(hi-lo)); double dep=(double)(py-sp.top)/(double)std::max(1,(int)(sp.bottom-sp.top)); HudLine(dc,px,py,px,sp.bottom,Mix(kHSur,glowC,0.10+0.10*(1.0-dep)),2); }
              HudSpark(dc,sp,rd.cl,glowC,S(2),true); }
          else HudLine(dc,sp.left,(sp.top+sp.bottom)/2,sp.right,(sp.top+sp.bottom)/2,kHBrd,1);
          int pct=0; std::string pt="IDLE"; if(g_trConn&&g_ts.t>0){ long long sec=(long long)TrTfSec(tfm); long long el=g_ts.t%sec; pct=(int)(el*100/sec); long long left=sec-el; char b[48]; if(left>=3600) std::snprintf(b,sizeof b,"%dh %dm to close",(int)(left/3600),(int)(left%3600/60)); else std::snprintf(b,sizeof b,"%d:%02d to close",(int)(left/60),(int)(left%60)); pt=b; }
          RECT tr={st.left+S(12),st.bottom-S(14),st.right-S(112),st.bottom-S(10)}; HudBox(dc,tr,kHSur2,CLR_NONE,S(4)); if(pct>0){ RECT fl2=tr; fl2.right=tr.left+(tr.right-tr.left)*pct/100; HudBox(dc,fl2,glowC,CLR_NONE,S(4)); }
          RECT pr={st.right-S(106),st.bottom-S(22),st.right-S(10),st.bottom-S(4)}; HudTxt(dc,pt,pr,kHMut,g_hudFS,DT_RIGHT|DT_VCENTER|DT_SINGLELINE); }
        y+=S(176);
        // stat row
        { char b[160]; if(rd.ok) std::snprintf(b,sizeof b,"%+.2f%%    RSI 14  %.1f    ATR  %s    spread %s",rd.chg,rd.rsi,TrFmt(rd.atr,rd.atr>=10?2:5).c_str(),TrFmt(g_ts.spread,0).c_str()); else std::snprintf(b,sizeof b,"waiting for candles"); RECT sr={X+S(6),y,W0-X,y+S(18)}; HudTxt(dc,b,sr,rd.ok&&rd.chg<0?kHRed:rd.ok?kHGrn:kHMut,g_hudFS,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); }
        y+=S(24);
        // readings: four mini charts
        { bool ag[4]={false,false,false,false}; double bs[4]={0,0,0,0}; double pos=0.5; if(rd.ok){ pos=(rd.px-rd.lo)/std::max(1e-12,rd.hi-rd.lo); ag[0]=std::fabs(rd.trend)>0.3; bs[0]=std::min(1.0,std::fabs(rd.trend)/1.5); ag[1]=pos<0.2||pos>0.8; bs[1]=std::min(1.0,std::fabs(pos-0.5)*2.0); ag[2]=rd.rsi>55.0||rd.rsi<45.0; bs[2]=std::min(1.0,std::fabs(rd.rsi-50.0)/25.0); double ra=rd.atrAvg>1e-12?rd.atr/rd.atrAvg:1.0; ag[3]=ra>0.9; bs[3]=std::min(1.0,ra/1.5); }
          int agree=0; for(int i=0;i<4;i++) if(ag[i]) agree++; RECT rl={X+S(6),y,X+cw/2,y+S(18)}; HudTxt(dc,"Readings",rl,kHMut,g_hudFS,DT_LEFT|DT_VCENTER|DT_SINGLELINE); RECT rr={X+cw/2,y,W0-X-S(6),y+S(18)}; HudTxt(dc,HudVoteText(tfm),rr,kHTxt,g_hudFB,DT_RIGHT|DT_VCENTER|DT_SINGLELINE); y+=S(22);
          std::string names[4]={std::string("Trend - ")+HudTfName(tfm),"Levels","Momentum - RSI","Range - ATR"}; int tw=(cw-S(8))/2, th=S(68);
          for(int i=0;i<4;i++){ int cx=X+(i%2)*(tw+S(8)), cy=y+(i/2)*(th+S(8)); RECT r={cx,cy,cx+tw,cy+th}; HudBox(dc,r,ag[i]?kHSur:kHBg,ag[i]?Mix(kHBrd,kHGold,0.6):kHBrd,S(14)); RECT a={r.left+S(10),r.top+S(5),r.right-S(30),r.top+S(21)}; HudTxt(dc,names[i],a,ag[i]?kHTxt:kHMut,g_hudFS,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
            if(ag[i]){ int ccx=r.right-S(16), ccy=r.top+S(13); HudDot(dc,ccx,ccy,S(7),kHGold); HudLine(dc,ccx-S(3),ccy,ccx-S(1),ccy+S(3),kHBg,S(2)); HudLine(dc,ccx-S(1),ccy+S(3),ccx+S(4),ccy-S(3),kHBg,S(2)); }
            RECT sp2={r.left+S(10),r.top+S(24),r.right-S(10),r.bottom-S(14)}; const std::vector<double>* ser=i==0?&rd.cl:i==1?&rd.cl:i==2?&rd.rs:&rd.rg; if(rd.ok){ if(i==1){ double lo=1e300,hi=-1e300; for(double x:rd.cl){ lo=std::min(lo,x); hi=std::max(hi,x); } if(hi-lo<1e-12) hi=lo+1e-6; for(int q=0;q<2;q++){ int ly=sp2.bottom-(int)((double)(sp2.bottom-sp2.top)*(q==0?0.0:1.0)); HudLine(dc,sp2.left,ly,sp2.right,ly,kHBrd,1); } } HudSpark(dc,sp2,*ser,ag[i]?kHGold:kHMut,S(1)+1,ag[i]); }
            RECT bar={r.left+S(10),r.bottom-S(9),r.right-S(10),r.bottom-S(5)}; HudBox(dc,bar,kHSur2,CLR_NONE,S(4)); if(bs[i]>0.02){ RECT fb2=bar; fb2.right=bar.left+(int)((double)(bar.right-bar.left)*bs[i]); HudBox(dc,fb2,ag[i]?kHGold:kHMut,CLR_NONE,S(4)); } }
          y+=2*th+S(8)+S(8); }
        // mode / session line
        { std::string lat=(g_trConn&&g_trAgeMs>=0)?std::to_string(g_trAgeMs)+" ms":std::string("-");
          std::string mode=!g_trConn?"Offline":g_tg.paused?"Paused":g_tc.mode==1?(g_ts.real?"REAL bot":"Demo bot"):"Watch only"; COLORREF mc=!g_trConn?kHMut:g_tg.paused?kHGold:g_tc.mode==1?(g_ts.real?kHRed:kHGrn):kHTxt;
          int hr=(int)((g_ts.t/3600)%24); bool inH=g_tc.hourFrom<g_tc.hourTo?(hr>=g_tc.hourFrom&&hr<g_tc.hourTo):(hr>=g_tc.hourFrom||hr<g_tc.hourTo); std::string nb=g_tc.newsBlock?TrNewsBlock(TrAllEvents(),(long long)time(nullptr),g_tc.newsBefore,g_tc.newsAfter,TrSymCur(g_ts.symbol)):std::string();
          std::string ses=!g_trConn?"-":(g_ts.dayHalt||g_tg.dayHalt)?"Day halted":!nb.empty()?"News hold":inH?"Active":"Closed";
          RECT ml={X+S(6),y,X+cw/2+S(30),y+S(18)}; HudTxt(dc,mode,ml,mc,g_hudFB,DT_LEFT|DT_VCENTER|DT_SINGLELINE); RECT mr={X+cw/2,y,W0-X-S(6),y+S(18)}; HudTxt(dc,"Session "+ses+"   "+lat,mr,kHMut,g_hudFS,DT_RIGHT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); y+=S(24); }
        { RECT bt={X,y,W0-X,y+S(34)}; button(bt,"CHECK NOW (no order is placed)",6,true,kHTxt); }
        if(hxs) TrSwapSym(*hxs);
    }
    else if(g_hudView==1){
        kv("Open trades",std::to_string(g_ts.pos.size())+"  (bot "+std::to_string(own)+")",kHTxt); kv("Floating profit",TrFmt(fl,2),fl>=0?kHGrn:kHRed); y+=S(4);
        int shown=0; for(auto& p:g_ts.pos){ if(shown>=7) break; RECT r={X,y,W0-X,y+S(26)}; HudBox(dc,r,kHSur,kHBrd,S(8)); RECT a={r.left+S(10),r.top,r.right-S(90),r.bottom}, b={r.right-S(86),r.top,r.right-S(10),r.bottom}; HudTxt(dc,std::string(p.type==0?"BUY ":"SELL ")+TrFmt(p.lots,2)+"  "+p.symbol+(p.magic==kTrMagic?"":"  (you)"),a,kHTxt,g_hudF,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); HudTxt(dc,TrFmt(p.profit,2),b,p.profit>=0?kHGrn:kHRed,g_hudFB,DT_RIGHT|DT_VCENTER|DT_SINGLELINE); y+=S(30); shown++; }
        if(g_ts.pos.empty()){ RECT r={X,y,W0-X,y+S(40)}; HudTxt(dc,g_trConn?"No open trades.":"Not connected.",r,kHMut,g_hudF,DT_CENTER|DT_VCENTER|DT_SINGLELINE); }
        { RECT bp={X,H0-S(12)-S(78),W0-X,H0-S(12)-S(42)}; button(bp,"CLOSE PROFITABLE POSITIONS",14,false,kHGrn); }
        { RECT bt={X,H0-S(12)-S(36),W0-X,H0-S(12)}; button(bt,"CLOSE ALL BOT TRADES",7,false,kHRed); }
    }
    else if(g_hudView==2){
        kv("Trades today",std::to_string(g_tg.tradesToday)+" of "+std::to_string(g_tc.maxPerDay),kHTxt); kv("Open (bot)",std::to_string(own)+" of "+std::to_string(g_tc.maxOpen),kHTxt);
        { double dl=(g_tg.dayStartEq>0&&g_trConn)?g_ts.equity-g_tg.dayStartEq:0; kv("Equity today",TrFmt(dl,2)+"  (limit "+TrFmt(g_tc.dailyLossPct,1)+" %)",dl>=0?kHGrn:kHRed); }
        kv("Spread now",g_trConn?TrFmt(g_ts.spread,0)+" points":std::string("-"),kHTxt); kv("Lot size",g_tc.lotFixed>0?"fixed "+TrFmt(g_tc.lotFixed,2):"auto, "+TrFmt(g_tc.riskPct,2)+" % risk",kHTxt);
        { std::string rest="no"; if(g_tg.cooldownUntil>g_ts.t&&g_ts.t>0) rest=std::to_string((g_tg.cooldownUntil-g_ts.t)/60+1)+" min left"; kv("Resting after losses",rest,rest=="no"?kHTxt:kHGold); }
        kv("Losses in a row",std::to_string(g_tg.streak)+" of "+std::to_string(g_tc.lossStreak),kHTxt); kv("Bot state",g_tg.paused?"PAUSED":(g_tc.mode==1?"trading":"watch only"),g_tg.paused?kHGold:kHTxt);
    }
    else {
        std::string src; double bi=TrBiasNow(src); std::string nb=g_tc.newsBlock?TrNewsBlock(TrAllEvents(),(long long)time(nullptr),g_tc.newsBefore,g_tc.newsAfter,TrSymCur(g_ts.symbol)):std::string();
        kv("Event gate",g_tc.newsBlock?(nb.empty()?"quiet":"STAY OUT"):"off",nb.empty()?kHGrn:kHRed); { char b[48]; std::snprintf(b,sizeof b,"%+.2f",bi); kv("News mood",b,bi>0.2?kHGrn:bi<-0.2?kHRed:kHTxt); } kv("Mood source",src.empty()?std::string("-"):src,kHMut);
        { std::string tfs; for(int k=0;k<kTrTfN;k++) if((g_tc.tfMask>>k)&1) tfs+=(tfs.empty()?"":", ")+HudTfName(kTrTfs[k].min); kv("Timeframes",tfs,kHTxt); }
        if(!nb.empty()){ RECT r={X,y+S(4),W0-X,y+S(70)}; HudBox(dc,r,kHSur,kHBrd,S(10)); RECT t2=r; InflateRect(&t2,-S(10),-S(6)); HudTxt(dc,nb,t2,kHGold,g_hudFS,DT_LEFT|DT_WORDBREAK); }
    }
    // pop-up result card: it lies over the lower part and never takes the focus
    if(modalUp){
        double k=std::min(1.0,(double)(now-g_hudModalAt)/200.0); int off=(int)((1.0-k)*S(14)); RECT m={X,H0-S(66)+off,W0-X,H0-S(14)+off};
        const bool hi=g_hudSigDir>0; const COLORREF col=hi?kHGrn:kHRed; HudBox(dc,m,RGB(15,19,25),col,S(14),2);
        int cx=m.left+S(28), oy=(m.top+m.bottom)/2; HPEN p=CreatePen(PS_SOLID,S(2),col); HBRUSH nb=CreateSolidBrush(hi?RGB(14,38,31):RGB(46,20,24)); HGDIOBJ op=SelectObject(dc,p), ob=SelectObject(dc,nb); hudweb::Ellipse(dc,cx-S(16),oy-S(16),cx+S(16),oy+S(16)); SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(p); DeleteObject(nb);
        if(hi) HudTri(dc,POINT{cx-S(6),oy+S(4)},POINT{cx+S(6),oy+S(4)},POINT{cx,oy-S(6)},col); else HudTri(dc,POINT{cx-S(6),oy-S(4)},POINT{cx+S(6),oy-S(4)},POINT{cx,oy+S(6)},col);
        RECT h1={m.left+S(54),m.top+S(6),m.right-S(10),m.top+S(28)}; HudTxt(dc,std::string(hi?"BUY  ":"SELL  ")+(g_hudSigSym.empty()?std::string():g_hudSigSym+"  ")+HudTfName(g_hudSigTf?g_hudSigTf:tfm),h1,col,g_hudFB,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        RECT h2={m.left+S(54),m.top+S(28),m.right-S(10),m.bottom-S(6)}; HudTxt(dc,g_hudSigHint,h2,kHMut,g_hudFS,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); }
    auto card=[&](const std::string& head,const std::string& sub,const std::string& body,COLORREF col,const char* t1,int i1,const char* t2,int i2){
        RECT m={X,S(112),W0-X,H0-S(12)}; HudBox(dc,m,kHSur,col,S(14),2);
        RECT c1={m.left,m.top+S(14),m.right,m.top+S(62)}; HudTxt(dc,head,c1,col,g_hudFBig,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        RECT c2={m.left,m.top+S(64),m.right,m.top+S(84)}; HudTxt(dc,sub,c2,kHMut,g_hudFS,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        RECT hb={m.left+S(12),m.top+S(94),m.right-S(12),m.bottom-S(92)}; if(hb.bottom<hb.top+S(40)) hb.bottom=hb.top+S(40); HudBox(dc,hb,kHSur2,kHBrd,S(8)); RECT ht=hb; InflateRect(&ht,-S(8),-S(4)); HudTxt(dc,body,ht,kHMut,g_hudFS,DT_LEFT|DT_WORDBREAK|DT_END_ELLIPSIS);
        RECT r1={m.left+S(12),m.bottom-S(82),m.right-S(12),m.bottom-S(48)}, r2={m.left+S(12),m.bottom-S(40),m.right-S(12),m.bottom-S(10)}; button(r1,t1,i1,true,kHTxt); button(r2,t2,i2,false,kHTxt); };
    if(resumeUp) card("PAUSED","you closed a trade in MetaTrader 5","The bot stopped on its own so it cannot re-open the trade you just closed. Press Resume to let it trade again, or keep it paused.",kHGold,"Resume trading",10,"Keep paused",11);
    else if(pendUp){ const bool hi=g_trPending.dir>0; card(hi?"BUY":"SELL","setup on "+HudTfName(g_trPending.tf)+" - waiting for you",g_trPending.sg.why+"\nStop "+(g_trPending.sg.slDist>0?TrFmt(g_trPending.sg.slDist,2):std::string("none"))+"   Target "+(g_trPending.sg.tpDist>0?TrFmt(g_trPending.sg.tpDist,2):std::string("none"))+"\nManual mode: nothing is sent until you press Execute.",hi?kHGrn:kHRed,"Execute trade",12,"Skip",13); }
}
static void HudApply(){
    if(!g_hudWnd) return; static const BYTE al[3]={255,217,166}; SetLayeredWindowAttributes(g_hudWnd,0,al[((g_hudOpac%3)+3)%3],LWA_ALPHA);
    int w=S(340), hh=g_hudCollapsed?S(44):S(580); RECT cur; GetWindowRect(g_hudWnd,&cur);
    SetWindowPos(g_hudWnd,g_hudPin?HWND_TOPMOST:HWND_NOTOPMOST,cur.left,cur.top,w,hh,SWP_NOACTIVATE);
    HRGN rg=CreateRoundRectRgn(0,0,w+1,hh+1,S(24),S(24)); SetWindowRgn(g_hudWnd,rg,TRUE); InvalidateRect(g_hudWnd,nullptr,FALSE); }
static void HudCheckNow(){
    g_trGateEpoch++;                       // Bias and S&R are read again now
    const ULONGLONG now=GetTickCount64(); g_hudScanTick=now; bool any=false; std::string why;
    for(int k=0;k<kTrTfN;k++){ if(!((g_tc.tfMask>>k)&1)) continue; auto it=g_ts.tf.find(kTrTfs[k].min); if(it==g_ts.tf.end()||it->second.empty()) continue; any=true; TrSignal sg=TrDecide(it->second,TrCfgFor(g_ts.symbol)); g_hudScore=sg.score;
        if(sg.dir!=0){ g_hudSigDir=sg.dir; g_hudSigTf=kTrTfs[k].min; g_hudSigHint=std::string("Check only, no order was placed. ")+sg.why; g_hudSigTick=now; return; } if(why.empty()) why=std::string(kTrTfs[k].name)+": "+sg.why; }
    g_hudNote=any?("No setup right now. "+why):std::string("No candles yet: is the bridge running?"); g_hudNoteTick=now; }
static void HudClick(int id,RECT r){
    switch(id){
    case 1: g_hudPin=!g_hudPin; HudApply(); TrSave(); break;
    case 2: g_hudOpac=(g_hudOpac+1)%3; HudApply(); TrSave(); break;
    case 3: g_hudCollapsed=!g_hudCollapsed; HudApply(); TrSave(); break;
    case 4: HudShow(false); break;
    case 5: { POINT a{r.left,r.top}, b{r.right,r.bottom}; ClientToScreen(g_hudWnd,&a); ClientToScreen(g_hudWnd,&b); g_ddAnchor={a.x,a.y,b.x,b.y}; g_ddAnchorOn=true; OpenDropdown(HUD_TABSEL); g_ddAnchorOn=false; break; }
    case 6: HudCheckNow(); break;
    case 7: TrCloseBot(false); break;
    case 14: TrCloseBotProfit(); break;
    case 8: g_hudModal=false; break;
    case 9: g_hudModal=false; TradeShowPanel(); break;
    case 10: g_tg.paused=false; g_trResumeCard=false; TrLog("Resumed from the overlay."); TrRefresh(); break;
    case 11: g_trResumeCard=false; TrLog("Kept paused. Press Resume in the panel when you want the bot to trade again."); break;
    case 12: if(g_trPending.dir!=0){ TrSignal sg=g_trPending.sg; int tf=g_trPending.tf; std::string ps=g_trPending.sym; g_trPending.dir=0; TrWithSym(ps,[&]{ TrTryOpen(sg,tf); }); } break;
    case 13: g_trPending.dir=0; TrLog("Skipped the waiting setup."); break; }
    if(g_hudWnd) InvalidateRect(g_hudWnd,nullptr,FALSE); }
static std::wstring AppFontData();
// Web look: run the normal overlay drawing off screen, note what it drew and hand that to the page.
static void HudWebFrame(HWND h){
    if(!hudweb::ready||!IsWindowVisible(h)) return; RECT rc; GetClientRect(h,&rc); if(rc.right<=0||rc.bottom<=0) return;
    HDC dc=GetDC(h); HDC mem=CreateCompatibleDC(dc); HBITMAP bm=CreateCompatibleBitmap(dc,rc.right,rc.bottom); HGDIOBJ ob=SelectObject(mem,bm);
    hudweb::ops.clear(); hudweb::rec=true; HudPaint(mem,rc); hudweb::rec=false; hudweb::Send(rc.right,rc.bottom,kHBg,kHGold);
    SelectObject(mem,ob); DeleteObject(bm); DeleteDC(mem); ReleaseDC(h,dc); }
static void HudHelp(HWND h,int x,int y){
    const POINT p{x,y};
    for(size_t i=g_hudHit.size();i-->0;){ if(!PtInRect(&g_hudHit[i].first,p)) continue;
        const wchar_t* k=nullptr; switch(g_hudHit[i].second){ case 1: k=L"Overlay on top"; break; case 2: k=L"Overlay see-through"; break; case 3: k=L"Overlay size"; break; case 4: k=L"Overlay window"; break; case 5: k=L"Journal view"; break; case 6: k=L"CHECK NOW"; break; case 7: k=L"CLOSE ALL BOT TRADES"; break; case 10: case 11: k=L"RESUME"; break; case 12: k=L"EXECUTE"; break; case 13: k=L"SKIP"; break; case 14: k=L"CLOSE PROFITABLE POSITIONS"; break; }
        if(g_hudHit[i].second==5){ thelp::Show(h,L"View\n\nChooses what the overlay shows: Signal, Trades, Risk or News. It only changes the view."); return; }
        if(k) thelp::Show(h,thelp::Text(k,0)); return; } }
static void HudWebMsg(HWND h,const std::wstring& msg){
    if(msg==L"ready"){ const std::wstring f=AppFontData(); if(!f.empty()) hudweb::Post(f); HudWebFrame(h); return; }
    wchar_t k=0; int x=0,y=0; if(swscanf(msg.c_str(),L"%lc %d %d",&k,&x,&y)!=3) return;
    if(k==L'r') HudHelp(h,x,y);
    else if(k==L'c') PostMessageW(h,WM_LBUTTONUP,0,MAKELPARAM(x,y));
    else if(k==L'd'&&y<S(40)){ POINT p{x,y}; for(auto& b:g_hudHit) if(b.second<=4&&PtInRect(&b.first,p)) return; POINT sp; GetCursorPos(&sp); ReleaseCapture(); PostMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,MAKELPARAM(sp.x,sp.y)); } }
static LRESULT CALLBACK HudProc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_CREATE: hudweb::onMsg=HudWebMsg; hudweb::Start(h); g_hudF=CreateFontW(-S(12),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,g_faceBody); g_hudFB=CreateFontW(-S(12),0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,g_faceBody); g_hudFS=CreateFontW(-S(10),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,g_faceBody); g_hudFBig=CreateFontW(-S(30),0,0,0,FW_HEAVY,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,g_faceBody); SetTimer(h,1,400,nullptr); return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_RBUTTONUP: HudHelp(h,(int)(short)LOWORD(l),(int)(short)HIWORD(l)); return 0;
    case WM_SIZE: hudweb::Resize(h); HudWebFrame(h); return 0;
    case WM_MOVE: hudweb::Moved(); return 0;
    case WM_PAINT: if(hudweb::ready){ ValidateRect(h,nullptr); return 0; } { PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); RECT rc; GetClientRect(h,&rc); if(rc.right>0&&rc.bottom>0){ HDC mem=CreateCompatibleDC(dc); HBITMAP bm=CreateCompatibleBitmap(dc,rc.right,rc.bottom); HGDIOBJ ob=SelectObject(mem,bm); HudPaint(mem,rc); BitBlt(dc,0,0,rc.right,rc.bottom,mem,0,0,SRCCOPY); SelectObject(mem,ob); DeleteObject(bm); DeleteDC(mem); } EndPaint(h,&ps); return 0; }
    case WM_NCHITTEST: { POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)}; ScreenToClient(h,&p); if(p.y>=0&&p.y<S(40)){ for(auto& b:g_hudHit) if(b.second<=4&&PtInRect(&b.first,p)) return HTCLIENT; return HTCAPTION; } return HTCLIENT; }
    case WM_NCLBUTTONDBLCLK: return 0;
    case WM_LBUTTONUP: { POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)}; auto hits=g_hudHit; for(size_t i=hits.size();i-->0;) if(PtInRect(&hits[i].first,p)){ HudClick(hits[i].second,hits[i].first); break; } HudWebFrame(h); return 0; }
    case WM_EXITSIZEMOVE: { RECT r; GetWindowRect(h,&r); g_hudX=r.left; g_hudY=r.top; TrSave(); return 0; }
    case WM_TIMER: { if(w!=1) return 0; HudWebFrame(h); ULONGLONG now=GetTickCount64(); if(g_hudSigTick!=0&&g_hudSigTick!=g_hudSigShown){ g_hudSigShown=g_hudSigTick; if(!g_hudCollapsed){ g_hudModal=true; g_hudModalAt=now; } }
        if(g_hudModal&&now-g_hudModalAt>1500ull) g_hudModal=false; static int n=0; if(g_hudPin&&(++n%8)==0) SetWindowPos(h,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE); InvalidateRect(h,nullptr,FALSE); return 0; }
    case WM_CLOSE: HudShow(false); return 0;
    case WM_DESTROY: hudweb::Stop(); KillTimer(h,1); for(HFONT* f:{&g_hudF,&g_hudFB,&g_hudFS,&g_hudFBig}) if(*f){ DeleteObject(*f); *f=nullptr; } g_hudWnd=nullptr; return 0; }
    return DefWindowProcW(h,m,w,l); }
// The Trading icon: a gold coin with three candlesticks, drawn with plain GDI at 4x and shrunk for soft edges.
static HICON TrMakeIcon(int px){
    const int Z=4, N=px*Z; BITMAPINFO bi{}; bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth=N; bi.bmiHeader.biHeight=-N; bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32; bi.bmiHeader.biCompression=BI_RGB;
    void* bits=nullptr; HDC sdc=GetDC(nullptr); HDC mdc=CreateCompatibleDC(sdc); HBITMAP big=CreateDIBSection(sdc,&bi,DIB_RGB_COLORS,&bits,nullptr,0); if(!big||!bits){ DeleteDC(mdc); ReleaseDC(nullptr,sdc); return nullptr; }
    HGDIOBJ old=SelectObject(mdc,big); const COLORREF key=RGB(255,0,255); RECT all={0,0,N,N}; { HBRUSH kb=CreateSolidBrush(key); hudweb::FillRect(mdc,&all,kb); DeleteObject(kb); }
    auto circ=[&](int cx,int cy,int r,COLORREF c){ HBRUSH b=CreateSolidBrush(c); HPEN p=CreatePen(PS_SOLID,1,c); HGDIOBJ ob=SelectObject(mdc,b), op=SelectObject(mdc,p); hudweb::Ellipse(mdc,cx-r,cy-r,cx+r,cy+r); SelectObject(mdc,ob); SelectObject(mdc,op); DeleteObject(b); DeleteObject(p); };
    auto box=[&](int l,int t,int r,int b2,COLORREF c){ HBRUSH b=CreateSolidBrush(c); RECT q={l,t,r,b2}; hudweb::FillRect(mdc,&q,b); DeleteObject(b); };
    int c=N/2; double u=(double)N/128.0; auto U2=[&](double v){ return (int)(v*u+0.5); };
    circ(c,c,N/2-U2(2),RGB(122,82,12)); circ(c,c,N/2-U2(6),RGB(247,178,32)); circ(c,c,N/2-U2(18),RGB(24,20,13));
    const COLORREF gr=RGB(16,185,129), rd=RGB(239,68,68);
    struct Cd{ double x,w,wt,wb,bt,bb; COLORREF col; }; Cd cs[3]={{-22,13,-14,30,0,22,gr},{0,13,-30,14,-22,6,rd},{22,13,-34,6,-26,-2,gr}};
    for(auto& k:cs){ int x=c+U2(k.x); box(x-U2(1.5),c+U2(k.wt),x+U2(1.5),c+U2(k.wb),k.col); box(x-U2(k.w/2),c+U2(k.bt),x+U2(k.w/2),c+U2(k.bb),k.col); }
    GdiFlush(); BITMAPINFO bo=bi; bo.bmiHeader.biWidth=px; bo.bmiHeader.biHeight=-px; void* ob2=nullptr; HBITMAP col=CreateDIBSection(sdc,&bo,DIB_RGB_COLORS,&ob2,nullptr,0);
    if(col&&ob2){ const unsigned* src=(const unsigned*)bits; unsigned* dst=(unsigned*)ob2; const unsigned keyPx=0x00FF00FFu;
        for(int y=0;y<px;y++) for(int x=0;x<px;x++){ int n=0; unsigned r=0,g=0,b=0; for(int dy=0;dy<Z;dy++) for(int dx=0;dx<Z;dx++){ unsigned v=src[(y*Z+dy)*N+(x*Z+dx)]&0x00FFFFFFu; if(v==keyPx) continue; n++; r+=(v>>16)&255; g+=(v>>8)&255; b+=v&255; }
            if(n==0){ dst[y*px+x]=0; continue; } unsigned a=(unsigned)(n*255/(Z*Z)); dst[y*px+x]=(a<<24)|((r/n)<<16)|((g/n)<<8)|(b/n); } }
    SelectObject(mdc,old); DeleteDC(mdc); ReleaseDC(nullptr,sdc); DeleteObject(big);
    HICON ic=nullptr; if(col){ HBITMAP mask=CreateBitmap(px,px,1,1,nullptr); ICONINFO ii{}; ii.fIcon=TRUE; ii.hbmMask=mask; ii.hbmColor=col; ic=CreateIconIndirect(&ii); DeleteObject(mask); DeleteObject(col); } return ic; }
static HICON g_trIcoBig=nullptr, g_trIcoSmall=nullptr;
static void TrSetIcons(HWND h){ if(!h) return; if(!g_trIcoBig) g_trIcoBig=TrMakeIcon(32); if(!g_trIcoSmall) g_trIcoSmall=TrMakeIcon(16); if(g_trIcoBig) SendMessageW(h,WM_SETICON,ICON_BIG,(LPARAM)g_trIcoBig); if(g_trIcoSmall) SendMessageW(h,WM_SETICON,ICON_SMALL,(LPARAM)g_trIcoSmall); }
static void HudShow(bool on){
    if(!on){ g_hudOn=false; if(g_hudWnd) ShowWindow(g_hudWnd,SW_HIDE); TrDdTexts(); return; }
    if(!TrCreatePanel()) return;
    if(!g_hudWnd){ static bool reg=false; if(!reg){ WNDCLASSEXW wc{sizeof wc}; wc.lpfnWndProc=HudProc; wc.hInstance=g_inst; wc.hCursor=LoadCursorW(nullptr,IDC_ARROW); wc.lpszClassName=L"PGTradeHud"; if(!RegisterClassExW(&wc)){ Msg("Overlay","The overlay window could not be created."); return; } reg=true; }
        int w=S(340), hh=g_hudCollapsed?S(44):S(580); int vx=GetSystemMetrics(SM_XVIRTUALSCREEN), vy=GetSystemMetrics(SM_YVIRTUALSCREEN), vw=GetSystemMetrics(SM_CXVIRTUALSCREEN), vh=GetSystemMetrics(SM_CYVIRTUALSCREEN);
        int x=g_hudX, y=g_hudY; if(x<=-32000||y<=-32000||x<vx-w+S(60)||x>vx+vw-S(60)||y<vy||y>vy+vh-S(40)){ MONITORINFO mi{sizeof mi}; GetMonitorInfoW(MonitorFromPoint(POINT{0,0},MONITOR_DEFAULTTOPRIMARY),&mi); x=mi.rcWork.right-w-S(24); y=mi.rcWork.top+S(80); }
        HWND hw=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_NOACTIVATE,L"PGTradeHud",L"Poneglyph BOT",WS_POPUP,x,y,w,hh,nullptr,nullptr,g_inst,nullptr); if(!hw){ Msg("Overlay","The overlay window could not be created."); return; } g_hudWnd=hw; TrSetIcons(hw); }
    g_hudOn=true; TrMinMain(); HudApply(); ShowWindow(g_hudWnd,SW_SHOWNOACTIVATE); if(g_hudPin) SetWindowPos(g_hudWnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE); TrDdTexts(); }
static void TrDropPick(int id,int i){
    if(id==TRP_TAB0){ if(i>=0&&i<8) TrShowTab(i); return; }
    if(id==HUD_TABSEL){ if(i>=0&&i<4){ g_hudView=i; TrSave(); if(g_hudWnd) InvalidateRect(g_hudWnd,nullptr,FALSE); } return; }
    if(id>=TRP_TF0&&id<TRP_TF0+kTrTfN){ int k=id-TRP_TF0; if(i==1) g_tc.tfMask|=(1<<k); else g_tc.tfMask&=~(1<<k); if(g_tc.tfMask==0){ g_tc.tfMask=(1<<k); TrLog("At least one timeframe must stay on, so "+std::string(kTrTfs[k].name)+" stays ACTIVE."); } else TrLog(std::string(kTrTfs[k].name)+" is now "+(((g_tc.tfMask>>k)&1)?"ACTIVE":"off")+"."); TrSave(); }
    else if(id>=TRP_NBLOCK&&id<=TRP_NWEB){ bool on=(i==1); if(id==TRP_NBLOCK) g_tc.newsBlock=on; else if(id==TRP_NBIAS) g_tc.useBias=on; else { g_tc.useWeb=on; if(on) TrNewsKick(true); } TrSave(); }
    else if(id>=TRP_IND0&&id<TRP_IND0+kTrIndN){ g_tc.indMask.set((size_t)(id-TRP_IND0),i==1); TrSave(); }
    else if(id==TRP_ACCT){ if(i==2){ g_trAccts.clear(); TrLog("Remembered accounts were deleted."); } else g_trRemember=(i==0); TrSave(); }
    else if(id==TRP_FOCUS){ g_trFocus=(i==1); TrSave(); }
    else if(id==TRP_HOLD){ g_trHold=(i==1); TrLog(g_trHold?"Holding time rule is on: on fast timeframes the smart trailing stop waits for the holding time of that timeframe. The stop loss and take profit stay in place.":"Holding time rule is off: the smart trailing stop starts the moment a trade is in profit."); TrSave(); }
    else if(id==TRP_JVIEW){ g_trJView=(i==1||i==2)?i:0; TrJApply(); }
    else if(id==TRP_TRAIL){ g_trTrail=(i==1); TrLog(g_trTrail?"Smart trailing stop is on.":"Smart trailing stop is off: trades only end at their stop loss or take profit."); TrSave(); }
    else if(id==TRP_RUN){ g_trRun=(i==1); TrLog(g_trRun?"After the holding time, winners keep running with a profit locked.":"After the holding time, a trade in profit is closed at once."); TrSave(); }
    else if(id==TRP_MATH){ g_tc.math=(i==1); TrLog(g_tc.math?"Math layer is on: regime weighting and the expected-value gate.":"Math layer is off."); TrSave(); }
    else if(id==TRP_MAJ){ const int v[4]={0,65,70,75}; g_trMajPct=v[std::max(0,std::min(3,i))]; TrLog(g_trMajPct?"Majority rule is on ("+std::to_string(g_trMajPct)+"%).":std::string("Majority rule is off.")); TrSave(); }
    else if(id==TRP_PERTF){ g_trPerTf=std::max(1,std::min(5,i+1)); TrLog("Most trades per timeframe and symbol: "+std::to_string(g_trPerTf)+"."); TrSave(); }
    else if(id==TRP_GOLD){ const int v[6]={0,50,60,65,70,80}; g_trGoldPct=v[std::max(0,std::min(5,i))]; TrLog(g_trGoldPct?"Gold strict mode is on ("+std::to_string(g_trGoldPct)+"% indicator agreement).":std::string("Gold strict mode is off.")); TrSave(); }
    else if(id==TRP_SURGE){ g_trSurge=(i==1); TrLog(g_trSurge?"Volume surge protection is on.":"Volume surge protection is off."); TrSave(); }
    else if(id==TRP_QUAL){ g_trQual=(i==1); TrLog(g_trQual?"Quality filters are on.":"Quality filters are off."); TrSave(); }
    else if(id==TRP_AUTOTRAIN){ g_trAutoTrain=(i==1); TrLog(g_trAutoTrain?"Auto-training is on: the bot adapts its indicators to each symbol.":"Auto-training is off: every enabled indicator votes on every symbol."); g_trShown[6].clear(); TrSave(); }
    else if(id==TRP_MINIMAIN){ g_trKeepMin=(i==1); TrSave(); }
    else if(id==TRP_AUTOMAN){ g_trManual=(i==1); g_trPending.dir=0; TrLog(g_trManual?"Manual mode: when the indicators agree the bot shows the trade in the overlay and waits for you to press Execute.":"Automatic mode: the bot sends trades by itself."); TrSave(); }
    else if(id>=TRP_OPT0&&id<TRP_OPT0+100){ size_t k=(size_t)(id-TRP_OPT0); if(k<g_trOpts.size()&&i>=0){ TrOpt& o=g_trOpts[k]; size_t n=o.vals.size(); if((size_t)i<n){ o.set(o.vals[(size_t)i]); TrSave(); } else if(o.hasNo&&(size_t)i==n){ o.set(o.noVal); TrSave(); } else { std::string v=TrOptValText(o,o.get()); if(TrInputBox(g_trWnd,"Type a value",std::string(o.label)+(o.unit&&o.unit[0]?std::string("  (")+o.unit+" )":std::string())+"\n\nAny number is accepted. "+(o.hasNo?"Type 'no limit' for no limit.":""),v)){ double x=0; if(o.unit&&std::string(o.unit)==" pips"){ const size_t z=v.find_first_not_of(" +-"); v=z==std::string::npos?std::string():v.substr(z); } if(TrParseValue(v,o.hasNo,o.noVal,x)){ o.set(x); TrSave(); TrLog(std::string(o.label)+" is now "+TrOptValText(o,o.get())+"."); } else Msg("Not a number","'"+v+"' is not a number, so nothing was changed."); } } } }
    else if(id==TRP_OVSHOW){ HudShow(i==1); }
    else if(id==TRP_OVSTATE){ g_hudCollapsed=(i==1); HudApply(); TrSave(); }
    else if(id==TRP_OVOPAC){ g_hudOpac=std::clamp(i,0,2); HudApply(); TrSave(); }
    else if(id==TRP_OVPIN){ g_hudPin=(i==0); HudApply(); TrSave(); }
    TrDdTexts(); TrRefresh(); }
static void TrOnCommand(int id){
    if(TrIsDdId(id)){ OpenDropdown(id); return; }
    switch(id){
    case TRP_START: TrStartStop(); break;
    case TRP_PAUSE: g_tg.paused=!g_tg.paused; g_tg.pauseWhy="paused by you"; TrLog(g_tg.paused?"Paused by you.":"Resumed."); TrRefresh(); break;
    case TRP_CLOSEBOT: case TRP_CLOSEBOT2: TrCloseBot(false); break;
    case TRP_CLOSEBOTPROF: TrCloseBotProfit(); break;
    case TRP_CLOSEALL: TrCloseBot(true); break;
    case TRP_STUDY: TrStudy(); g_trJView=1; TrJApply(); break;
    case TRP_SENDBRAIN: TrSendBrain(); break;
    case TRP_LUX: { if(g_trLuxBusy) break; if(!Ask("Look at the LuxAlgo library?","Poneglyph will read the public page https://www.luxalgo.com/library/ (one web request, nothing about you or your trades is sent) and list the indicator names it finds, so you and Local AI can see new ideas. It copies no code and installs nothing. Continue?")) break; g_trLuxBusy=true; std::thread(TrLuxWorker).detach(); TrLog("Reading the LuxAlgo library page."); break; }
    case TRP_CLOSEPROF: { if(!g_trConn){ Msg("MetaTrader 5 is not connected","Close them in MetaTrader 5 itself."); break; } int n=0; for(auto& p:g_ts.pos) if(p.profit>0){ TrSendLine(std::to_string(TrNewId())+"|CLOSE|"+std::to_string(p.ticket)+"\n"); n++; }
        if(!n){ Msg("Nothing in profit","None of the open trades is in profit right now."); break; } TrLog("Close sent for "+std::to_string(n)+" trade(s) that are in profit."); break; }
    case TRP_CLOSESEL: { if(!g_trList||ListView_GetSelectedCount(g_trList)<=0){ Msg("Select trades","Click a trade in the list first. Hold Ctrl or Shift to pick several."); break; } if(!g_trConn){ Msg("MetaTrader 5 is not connected","Close it in MetaTrader 5 itself."); break; }
        int n=0; for(int r=ListView_GetNextItem(g_trList,-1,LVNI_SELECTED);r>=0;r=ListView_GetNextItem(g_trList,r,LVNI_SELECTED)){ wchar_t b[40]={0}; ListView_GetItemText(g_trList,r,0,b,40); TrSendLine(std::to_string(TrNewId())+"|CLOSE|"+U(b)+"\n"); n++; } TrLog("Close sent for "+std::to_string(n)+" selected trade(s)."); break; }
    case TRP_NBLOCK: g_tc.newsBlock=!g_tc.newsBlock; g_toggle[id]=g_tc.newsBlock; TrSave(); InvalidateRect(GetDlgItem(g_trWnd,id),nullptr,FALSE); TrRefresh(); break;
    case TRP_NBIAS: g_tc.useBias=!g_tc.useBias; g_toggle[id]=g_tc.useBias; TrSave(); InvalidateRect(GetDlgItem(g_trWnd,id),nullptr,FALSE); TrRefresh(); break;
    case TRP_NWEB: g_tc.useWeb=!g_tc.useWeb; g_toggle[id]=g_tc.useWeb; TrSave(); InvalidateRect(GetDlgItem(g_trWnd,id),nullptr,FALSE); if(g_tc.useWeb) TrNewsKick(true); TrRefresh(); break;
    case TRP_NREFRESH: TrNewsKick(true); TrLog("Reading the news now."); g_trShown[5].clear(); TrRefresh(); break;
    case TRP_SCANI: TrScanShow(true); break;
    case TRP_SCANS: TrScanShow(false); break;
    case TRP_SCANM: TrScanMarkets(); break;
    case TRP_SCANC: TrScanCandles(); break;
    case TRP_TRAIN: TrTrain(true); break;
    case TRP_WLIST: { if(g_ts.syms.empty()){ Msg("Symbols not available","The symbol list comes from MetaTrader 5 through the bridge. Connect the bridge first. If it is connected, press 'Set up the bridge for me' again: older bridge versions do not send the list."); break; } std::set<std::string> sel=g_trWl; if(TrWlDialog(g_trWnd,g_ts.syms,sel)){ g_trWl=sel; TrSave(); TrLog(g_trWl.empty()?std::string("Symbol filter cleared: the bot trades the symbol of the chart it is attached to."):"The bot may trade only: "+[&]{ std::string z; for(auto& x:g_trWl) z+=(z.empty()?"":", ")+x; return z; }()+"."); TrDdTexts(); } break; }
    case TRP_REFRESH: g_trShown[6].clear(); TrRefresh(); break;
    case TRP_GATENOW: HudCheckNow(); TrLog("Check Now: Bias and S&R refreshed. "+g_hudNote); TrRefresh(); break;
    case TRP_DIAG: TrDiagScan(); if(g_trText[7]){ POINT z{0,0}; SendMessageW(g_trText[7],EM_SETSCROLLPOS,0,(LPARAM)&z); } g_trShown[7].clear(); TrRefresh(); break;
    case TRP_OPENJ: { std::error_code ec; fs::path d=TrJournal().parent_path(); fs::create_directories(d,ec); ShellExecuteW(g_trWnd,L"open",d.wstring().c_str(),nullptr,nullptr,SW_SHOW); break; }
    case TRP_INSTALL: TrInstallBridge(); break;
    case TRP_OPENMT5: { wchar_t p[MAX_PATH]={0}; if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_APPDATA,nullptr,0,p))&&p[0]){ fs::path d=fs::path(p)/L"MetaQuotes"/L"Terminal"; std::error_code ec; if(fs::is_directory(d,ec)) ShellExecuteW(g_trWnd,L"open",d.wstring().c_str(),nullptr,nullptr,SW_SHOW); else Msg("Not found","No MetaTrader 5 data folder was found. In MetaTrader 5 use File > Open Data Folder."); } break; }
    case TRP_CHECK: TrTick(); if(g_trConn&&g_ts.algoOk) Msg("Connected",std::string("MetaTrader 5 is answering: ")+g_ts.mode+" account, "+g_ts.symbol+"."); else TrFixStart(true); break;
    } }
static LRESULT CALLBACK TrWndProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_NOTIFY&&l&&thelp::Notify((NMHDR*)l,TRP_IND0,kTrIndN,TRP_TF0,kTrTfN)) return 0;
    if(m==WM_CONTEXTMENU&&(HWND)w!=h&&IsChild(h,(HWND)w)){ const std::wstring t=thelp::ForControl((HWND)w,TRP_IND0,kTrIndN,TRP_TF0,kTrTfN); if(!t.empty()){ thelp::Show(h,t); return 0; } }
    switch(m){
    case WM_NCACTIVATE: ThemeFrame(h); break;
    case WM_CREATE: { g_trWnd=h; g_msgAlt=h; TrSetIcons(h); TrInitOpts(); static const wchar_t* tn[8]={L"Dashboard",L"Trades",L"Timeframes",L"Strategy",L"Risk",L"News",L"Journal",L"Setup"};
        (void)tn; g_trTabs[0]=CreateWindowExW(0,L"BUTTON",L"Section:  Dashboard",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,0,0,10,10,h,(HMENU)(INT_PTR)TRP_TAB0,g_inst,nullptr); SetWindowSubclass(g_trTabs[0],BtnProc,2,0);
        TrBtn(0,TRP_START,L"START BOT",true,true); TrBtn(0,TRP_PAUSE,L"PAUSE"); TrBtn(0,TRP_CLOSEBOT,L"CLOSE ALL BOT TRADES"); TrBtn(0,TRP_CLOSEALL,L"CLOSE EVERYTHING ON THE ACCOUNT"); TrBtn(0,TRP_CLOSEBOTPROF,L"CLOSE PROFITABLE POSITIONS",true); TrBtn(0,TRP_SCANI,L"Scan Indicators"); TrBtn(0,TRP_SCANS,L"Scan Signals"); TrBtn(0,TRP_SCANM,L"Scan Markets"); TrBtn(0,TRP_SCANC,L"Scan Candles"); TrBtn(0,TRP_AUTOMAN,L"Bot trading:  Automatic",true); TrBtn(0,TRP_OVSHOW,L"Overlay window:  Hidden",true); TrBtn(0,TRP_GATENOW,L"Check Now (refresh Bias and S&R)",true); TrRich(0);
        g_trBoard=MakeList(h,TRP_BOARD,{{L"Rank",S(60)},{L"Indicator",S(220)},{L"Win rate",S(120)},{L"Effective to",S(260)}},true); if(g_trBoard){ if(HWND hd=ListView_GetHeader(g_trBoard)){ SetWindowSubclass(hd,HeaderProc,1,0); SendMessageW(hd,WM_SETFONT,(WPARAM)g_fBold,TRUE); } }
        g_trList=MakeList(h,TRP_LIST,{{L"Ticket",S(80)},{L"Symbol",S(80)},{L"TF",S(40)},{L"Type",S(50)},{L"Lots",S(50)},{L"Entry Price",S(90)},{L"Stop",S(80)},{L"Profit",S(70)},{L"Pips / Trail",S(150)},{L"Hold",S(150)},{L"By",S(50)}},true); if(g_trList){ LONG_PTR st=GetWindowLongPtrW(g_trList,GWL_STYLE); SetWindowLongPtrW(g_trList,GWL_STYLE,st&~(LONG_PTR)LVS_SINGLESEL); if(HWND hd=ListView_GetHeader(g_trList)){ SetWindowSubclass(hd,HeaderProc,1,0); SendMessageW(hd,WM_SETFONT,(WPARAM)g_fBold,TRUE); } TrSortMarks(); } TrThemeList(); g_trAcctLine=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|SS_CENTER|SS_CENTERIMAGE,0,0,10,10,h,(HMENU)(INT_PTR)TRP_BALLINE,g_inst,nullptr); if(g_trAcctLine) SendMessageW(g_trAcctLine,WM_SETFONT,(WPARAM)g_fBold,TRUE); TrBtn(1,TRP_CLOSESEL,L"CLOSE SELECTED"); TrBtn(1,TRP_CLOSEPROF,L"CLOSE ALL IN PROFITS"); TrBtn(1,TRP_CLOSEBOT2,L"CLOSE ALL BOT TRADES");
        if(g_trList) ListView_SetExtendedListViewStyleEx(g_trList,LVS_EX_DOUBLEBUFFER,LVS_EX_DOUBLEBUFFER); if(g_trBoard) ListView_SetExtendedListViewStyleEx(g_trBoard,LVS_EX_DOUBLEBUFFER,LVS_EX_DOUBLEBUFFER);
        TrBtn(3,TRP_MAJ,L"Majority rule",true); TrBtn(3,TRP_PERTF,L"Trades per timeframe and symbol",true); for(int k=0;k<kTrIndN;k++) TrBtn(3,TRP_IND0+k,W(kTrInd[k].shortName).c_str());
        { static const wchar_t* tfl[11]={L"SCALPING   5 seconds",L"SCALPING   10 seconds",L"SCALPING   15 seconds",L"SCALPING   30 seconds",L"SCALPING   1 minute",L"SCALPING   3 minutes",L"SCALPING   5 minutes",L"SCALPING   15 minutes",L"NORMAL   1 hour",L"NORMAL   4 hours",L"NORMAL   1 day"}; for(int k=0;k<kTrTfN;k++){ TrBtn(2,TRP_TF0+k,tfl[k],true); g_toggle[TRP_TF0+k]=((g_tc.tfMask>>k)&1)!=0; } TrRich(2); }
        TrBtn(5,TRP_NBLOCK,L"Stay out around big news events",true); TrBtn(5,TRP_NBIAS,L"Let the news hold back a trade (gold)",true); TrBtn(5,TRP_NWEB,L"Read news from the internet",true); g_toggle[TRP_NBLOCK]=g_tc.newsBlock; g_toggle[TRP_NBIAS]=g_tc.useBias; g_toggle[TRP_NWEB]=g_tc.useWeb;
        for(auto& o:g_trOpts) TrBtn(o.tab,o.id,W(TrOptText(o)).c_str()); TrBtn(5,TRP_NREFRESH,L"Read the news now",true); TrRich(3); TrRich(4); TrRich(5);
        TrBtn(6,TRP_REFRESH,L"Refresh"); TrBtn(6,TRP_OPENJ,L"Open the journal folder"); TrBtn(6,TRP_TRAIN,L"Train the bot now"); TrBtn(6,TRP_AUTOTRAIN,L"Auto-training",true); TrBtn(6,TRP_JVIEW,L"Journal view"); TrBtn(6,TRP_STUDY,L"Study now (Poneglyph and Local AI)"); TrBtn(6,TRP_SENDBRAIN,L"Send to the Trading Brain"); TrBtn(6,TRP_LUX,L"Check the LuxAlgo library"); TrRich(6);
        TrBtn(7,TRP_DIAG,L"Diagnostic Scan (check link, data and sums)",true); TrBtn(7,TRP_INSTALL,L"Set up the bridge for me (install + compile)",true); TrBtn(7,TRP_OPENMT5,L"Open the MetaTrader data folder",true); TrBtn(7,TRP_CHECK,L"Check the connection",true); TrBtn(7,TRP_WLIST,L"Symbols the bot may trade",true); TrBtn(7,TRP_HOLD,L"Holding time rule",true); TrBtn(7,TRP_TRAIL,L"Smart trailing stop",true); TrBtn(7,TRP_RUN,L"Let winners run",true); TrBtn(7,TRP_GOLD,L"Gold strict mode",true); TrBtn(7,TRP_SURGE,L"Volume surge protection",true); TrBtn(7,TRP_MATH,L"Math layer",true); TrBtn(7,TRP_QUAL,L"Quality filters",true); TrBtn(7,TRP_ACCT,L"Remember MT5 accounts",true); TrBtn(7,TRP_FOCUS,L"Focus on the bot",true); TrBtn(7,TRP_MINIMAIN,L"Keep the main window minimized",true); TrBtn(7,TRP_OVSTATE,L"Overlay size",true); TrBtn(7,TRP_OVOPAC,L"Overlay see-through level",true); TrBtn(7,TRP_OVPIN,L"Overlay on top of MetaTrader 5",true); TrRich(7);
        SetTimer(h,1,1000,nullptr); SetTimer(h,2,200,nullptr); return 0; }
    case WM_NOTIFY: if(((NMHDR*)l)->hwndFrom==g_trList||(g_trBoard&&((NMHDR*)l)->hwndFrom==g_trBoard)) return TrListNotify(l); break;
    case WM_SIZE: TrLayout(); return 0;
    case WM_SHOWWINDOW: if(w){ TrLayout(); TrShowTab(g_trTab); } return 0;
    case WM_TIMER: if(w==1) TrTick(); else if(w==2) TrLiveTick(); return 0;
    case WM_COMMAND: if(HIWORD(w)==BN_CLICKED) TrOnCommand((int)LOWORD(w)); return 0;
    case WM_DRAWITEM: DrawOwner((DRAWITEMSTRUCT*)l); return TRUE;
    case WM_ERASEBKGND: { RECT rc; GetClientRect(h,&rc); FillRect((HDC)w,&rc,g_brBg); return 1; }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: { HDC dc=(HDC)w; SetTextColor(dc,T().text); SetBkColor(dc,T().listAlt); return (LRESULT)g_brEdit; }
    case WM_GETMINMAXINFO: { MINMAXINFO* mi=(MINMAXINFO*)l; mi->ptMinTrackSize.x=S(700); mi->ptMinTrackSize.y=S(520); return 0; }
    case WM_CLOSE: ShowWindow(h,SW_HIDE); return 0;      // closing only hides the panel: the bot keeps working
    case WM_DESTROY: KillTimer(h,1); KillTimer(h,2); g_trWnd=nullptr; if(g_msgAlt==h) g_msgAlt=nullptr; return 0; }
    return DefWindowProcW(h,m,w,l); }
static bool TrCreatePanel(){
    if(g_trWnd) return true; { static bool reg=false; if(!reg){ WNDCLASSEXW wc{sizeof wc}; wc.lpfnWndProc=TrWndProc; wc.hInstance=g_inst; wc.hCursor=LoadCursorW(nullptr,IDC_ARROW); wc.lpszClassName=L"PGTradePanel"; wc.hIcon=(HICON)SendMessageW(g_hwnd,WM_GETICON,ICON_BIG,0); if(!RegisterClassExW(&wc)){ Msg("Trading panel","The panel window could not be created."); return false; } reg=true; }
        TrLoad(); RECT mr; GetWindowRect(g_hwnd,&mr); HMONITOR mon=MonitorFromWindow(g_hwnd,MONITOR_DEFAULTTONEAREST); MONITORINFO mi{sizeof mi}; GetMonitorInfoW(mon,&mi); int w=S(820), h=std::min(S(780),(int)(mi.rcWork.bottom-mi.rcWork.top)), x=std::min((int)mr.right,(int)mi.rcWork.right-w), y=mi.rcWork.top; if(x<mi.rcWork.left) x=mi.rcWork.left;
        HWND p=CreateWindowExW(WS_EX_APPWINDOW,L"PGTradePanel",L"Poneglyph BOT - Trading",(WS_OVERLAPPEDWINDOW&~WS_MAXIMIZEBOX)|WS_CLIPCHILDREN,x,y,w,h,nullptr,nullptr,g_inst,nullptr); if(!p){ Msg("Trading panel","The panel window could not be created."); return false; } ThemeFrame(p); }
    return true; }
static void TrPullBrain(){ static ULONGLONG last=0; ULONGLONG now=GetTickCount64(); if(g_autoSync<1||g_memBusy||g_memPend||g_recOff||(last&&now-last<15ull*60ull*1000ull)) return; std::string tok; if(!GhTokenLoad(tok)) return; last=now; MemPlanSync(false,true,true); }
static void TradeShowPanel(){ if(!TrCreatePanel()) return; TrPullBrain(); if(TrOpenQt()){ ShowWindow(g_trWnd,SW_HIDE); TrTick(); return; } ShowWindow(g_trWnd,SW_SHOW); TrMinMain(); SetForegroundWindow(g_trWnd); TrTick(); }
static bool TradeCommand(const std::string& q,const std::string& low){
    (void)q; bool news=(low=="trading news"||low=="news bias"||low=="market news"||low=="gold news"||low=="trading headlines"); bool panel=(low=="trading"||low=="trading panel"||low=="open trading"||low=="open trading panel"||low=="show trading panel"||low=="open the trading panel");
    bool closeAll=(low=="close all trades"||low=="close all bot trades"||low=="close all trades now"||low=="stop trading and close all"), status=(low=="trading status"||low=="bot status"||low=="trading bot status"), stop=(low=="stop trading"||low=="stop the bot"||low=="stop trading bot");
    { bool ovOn=(low=="trading overlay"||low=="show overlay"||low=="open overlay"||low=="trading hud"||low=="show trading overlay"), ovOff=(low=="hide overlay"||low=="close overlay"||low=="hide trading overlay"); if(ovOn||ovOff){ HudShow(ovOn); LoungeAppend(ovOn?"Trading overlay is on: a small window that stays on top of MetaTrader 5 and never takes the keyboard focus. Drag its top bar to move it; pin, see-through level and collapse are the small buttons on that bar. Say  hide overlay  to hide it.\n\n":"Trading overlay hidden. The bot keeps working.\n\n"); return true; } }
    if(news){ TrNewsKick(true); LoungeAppend(TrNewsText()+"\n\n"); return true; }
    if(!(panel||closeAll||status||stop)) return false;
    if(!g_trWnd) TradeShowPanel(); 
    if(panel){ LoungeAppend("Trading panel is open (a side window). The bot only watches until you press START BOT there.\n\n"); return true; }
    if(closeAll){ TrCloseBot(false); LoungeAppend("Close all bot trades: "+std::string(g_trConn?"command sent, the bot is paused.":"MetaTrader 5 is not connected, nothing was sent.")+"\n\n"); return true; }
    if(stop){ g_tc.mode=0; LoungeAppend("Trading bot stopped (watch only). Open trades keep their stop loss.\n\n"); TrRefresh(); return true; }
    LoungeAppend(TrDash()+"\n\n"); return true; }

// Web screen for the menu, game tabs and Settings: describe the real controls, the page draws them at the same places.
static std::wstring AppWebText(HWND c){ std::wstring t((size_t)GetWindowTextLengthW(c)+1,L'\0'); const int n=GetWindowTextW(c,&t[0],(int)t.size()); std::wstring e; for(int i=0;i<n;i++){ wchar_t ch=t[i]; if(ch==L'"'||ch==L'\\'){ e+=L'\\'; e+=ch; } else if(ch==L'\n') e+=L"\\n"; else if(ch==L'\t') e+=L' '; else if(ch>=32) e+=ch; } return e; }
static std::wstring AppFontData(){
    HRSRC r=FindResourceW(g_inst,MAKEINTRESOURCEW(201+g_fontIdx),(LPCWSTR)RT_RCDATA); if(!r) return L""; HGLOBAL g=LoadResource(g_inst,r); const BYTE* d=g?(const BYTE*)LockResource(g):nullptr; const DWORD n=SizeofResource(g_inst,r); if(!d||!n) return L"";
    DWORD len=0; CryptBinaryToStringW(d,n,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,nullptr,&len); std::wstring b((size_t)len+1,L'\0'); b[0]=L'F'; if(!CryptBinaryToStringW(d,n,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,&b[1],&len)) return L""; return b.substr(0,(size_t)len+1); }
static void AppWebFont(){ static int sentIdx=-1; if(!appweb::ready||sentIdx==g_fontIdx) return; sentIdx=g_fontIdx; const std::wstring f=AppFontData(); if(!f.empty()) appweb::Post(f); }
static void AppWebSync(){
    if(!appweb::ready||!g_hwnd||IsIconic(g_hwnd)||!IsWindowVisible(g_hwnd)) return;
    RECT rc; GetClientRect(g_hwnd,&rc); const int sw=S(216), edge=IsZoomed(g_hwnd)?0:S(7); const bool full=g_page==PG_SETTINGS;
    const int ox=edge, oy=TB(), ww=(full?rc.right-edge:sw)-ox, hh=rc.bottom-edge-oy; if(ww<=0||hh<=0) return;
    std::wstring items, cards; RECT card={0,0,0,0};
    auto rect=[&](const RECT& r){ return std::to_wstring(r.left)+L","+std::to_wstring(r.top)+L","+std::to_wstring(r.right-r.left)+L","+std::to_wstring(r.bottom-r.top); };
    auto flush=[&](){ if(card.right>card.left){ RECT c=card; InflateRect(&c,S(10),S(8)); cards+=(cards.empty()?L"[":L",[")+rect(c)+L"]"; } card={0,0,0,0}; };
    for(HWND c=GetWindow(g_hwnd,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT)){
        if(c==appweb::host) continue;
        SetWindowLongPtrW(c,GWL_STYLE,GetWindowLongPtrW(c,GWL_STYLE)|WS_CLIPSIBLINGS);
        if(!(GetWindowLongPtrW(c,GWL_STYLE)&WS_VISIBLE)) continue;
        const int id=GetDlgCtrlID(c); RECT r; GetWindowRect(c,&r); MapWindowPoints(nullptr,g_hwnd,(POINT*)&r,2); wchar_t cls[32]={0}; GetClassNameW(c,cls,32);
        const wchar_t* kind=nullptr; int sel=0;
        if(id>=ID_NAV&&id<ID_NAV+PG_COUNT){ kind=L"nav"; sel=(id-ID_NAV)==g_page; }
        else if(id==ID_QUICKPLAY) kind=L"play";
        else if(!full) continue;
        else if(id>=ID_PROFILE&&id<ID_PROFILE+3){ kind=L"tab"; sel=(id-ID_PROFILE)==g_cur; }
        else if(c==g_status) kind=L"head";
        else if(!lstrcmpiW(cls,L"BUTTON")){ if(id>=H_SEC1&&id<=H_SEC4) kind=L"head"; else if(IsDropdownId(id)) kind=L"dd"; else if(g_toggle.count(id)){ kind=L"tog"; sel=g_toggle[id]?1:0; } else kind=(id==B_SAVE_SETTINGS)?L"pri":L"btn"; }
        else if(c==g_pages[PG_SETTINGS].main) kind=L"text";
        else continue;
        const bool isHead=id>=H_SEC1&&id<=H_SEC4;
        if(isHead){ flush(); card=r; } else if(card.right>card.left&&(!lstrcmpiW(cls,L"BUTTON"))&&id!=B_SAVE_SETTINGS) UnionRect(&card,&card,&r);
        items+=(items.empty()?L"[":L",[")+std::to_wstring(id)+L",\""+kind+L"\","+rect(r)+L",\""+AppWebText(c)+L"\","+std::to_wstring(sel)+L","+(IsWindowEnabled(c)||isHead?L"0":L"1")+L"]";
    }
    flush();
    auto col=[](COLORREF c){ return hudweb::Col(c); };
    const std::wstring j=L"{\"ox\":"+std::to_wstring(ox)+L",\"oy\":"+std::to_wstring(oy)+L",\"w\":"+std::to_wstring(ww)+L",\"h\":"+std::to_wstring(hh)+L",\"sw\":"+std::to_wstring(sw)+L",\"fs\":"+std::to_wstring(S(14))
        +L",\"ver\":\"Mod Loader   v" PG_MANAGER_VERSION L"\",\"c\":{\"bg\":"+col(T().bg)+L",\"side\":"+col(T().sidebar)+L",\"tx\":"+col(T().text)+L",\"dim\":"+col(T().dim)+L",\"ac\":"+col(T().accent)+L",\"act\":"+col(T().accentText)+L"},\"cards\":["+cards+L"],\"items\":["+items+L"]}";
    AppWebFont();
    static RECT last={0,0,0,0}; const RECT now={ox,oy,ww,hh};
    if(!EqualRect(&last,&now)||j!=appweb::sent||!IsWindowVisible(appweb::host)){ last=now; appweb::sent=j; appweb::Place(ox,oy,ww,hh); appweb::Post(j); } }
static void CALLBACK AppWebTick(HWND,UINT,UINT_PTR,DWORD){ AppWebSync(); }
static void AppWebMsg(const std::wstring& m){
    if(m==L"ready"){ AppWebSync(); return; }
    int id=0; if(swscanf(m.c_str(),L"c %d",&id)==1){ if(HWND c=GetDlgItem(g_hwnd,id)) if(IsWindowEnabled(c)){ PostMessageW(g_hwnd,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),(LPARAM)c); SetTimer(g_hwnd,93,60,AppWebTick); } } }
static LRESULT CALLBACK WndProc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_CREATE: g_hwnd=h; g_dpi=GetDpiForWindow(h); { std::error_code ec; const fs::path mark=appDataDir()/"ui-soft-font.txt"; if(!fs::exists(mark,ec)){ g_fontIdx=4; std::ofstream(mark)<<"1"; SaveManagerSettings(); } } BuildUi(); ApplyFonts(); ApplyTheme(); Layout(); ShowPage(PG_HOME); return 0;
    case WM_NCCALCSIZE: if(w){ if(IsZoomed(h)){ auto* p=(NCCALCSIZE_PARAMS*)l; int fx=GetSystemMetricsForDpi(SM_CXFRAME,g_dpi)+GetSystemMetricsForDpi(SM_CXPADDEDBORDER,g_dpi), fy=GetSystemMetricsForDpi(SM_CYFRAME,g_dpi)+GetSystemMetricsForDpi(SM_CXPADDEDBORDER,g_dpi); p->rgrc[0].left+=fx; p->rgrc[0].right-=fx; p->rgrc[0].top+=fy; p->rgrc[0].bottom-=fy; } return 0; } break;
    case WM_NCPAINT: return 0;
    case 0x00AE: case 0x00AF: return 0;   // stop Windows painting its old-style frame over ours
    case WM_NCACTIVATE: ApplyWindowShape(); return DefWindowProcW(h,m,w,-1);   // re-apply the dark border colours every time the window gains or loses focus
    case WM_ACTIVATE: ApplyWindowShape(); break;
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
    case WM_COMMAND: if(HIWORD(w)==EN_CHANGE&&LOWORD(w)==ID_EDIT+10){ static int lastH=0; int nh=InputHeight(g_inputArea>0?g_inputArea:S(400)); if(nh!=lastH){ lastH=nh; Layout(); } return 0; } if(HIWORD(w)==BN_CLICKED||HIWORD(w)==0) OnCommand(LOWORD(w)); return 0;
    case WM_SETCURSOR: { POINT pt; GetCursorPos(&pt); ScreenToClient(h,&pt); RECT sp=g_inputSplit; InflateRect(&sp,0,S(3)); if(g_page==PG_LOUNGE&&(g_inputDrag||PtInRect(&sp,pt))&&LOWORD(l)==HTCLIENT){ SetCursor(LoadCursor(nullptr,IDC_SIZENS)); return TRUE; } break; }
    case WM_LBUTTONDOWN: { POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)}; RECT sp=g_inputSplit; InflateRect(&sp,0,S(3)); if(g_page==PG_LOUNGE&&PtInRect(&sp,pt)){ g_inputDrag=true; SetCapture(h); return 0; } break; }
    case WM_MOUSEMOVE: if(g_inputDrag){ int y=GET_Y_LPARAM(l); g_inputPref=std::clamp(g_inputBottom-y-S(5),S(32),std::max(S(32),g_inputArea*45/100)); Layout(); return 0; } break;
    case WM_LBUTTONUP: if(g_inputDrag){ g_inputDrag=false; ReleaseCapture(); return 0; } break;
    case WM_CAPTURECHANGED: g_inputDrag=false; break;
    case WM_APP_DD: OnDropdownPick((int)w,(int)l); return 0;
    case WM_NOTIFY: return OnNotify(l);
    case WM_DEVICECHANGE: if(w==DBT_DEVNODES_CHANGED||w==DBT_DEVICEARRIVAL||w==DBT_DEVICEREMOVECOMPLETE) SetTimer(h,2,1200,nullptr); return TRUE;
    case WM_TIMER: if(w==1) MonitorTick(); else if(w==88) FadeStep(); else if(w==2){ KillTimer(h,2); if(g_page==PG_HOME&&!g_busy) RefreshHome(); } else if(w==89){ LocalIdleCheck(); } else if(w==91){ AutoStudyTick(); } else if(w==92){ RecoveryTick(); } else if(w==90){ if(g_busyBtn) if(HWND tb=GetDlgItem(h,g_busyBtn)) InvalidateRect(tb,nullptr,FALSE); } else if(w==77){ KillTimer(h,77); UpdateRunInfo(); if(g_page==PG_HOME&&!g_busy) RefreshHome(); if(g_page==PG_OPTIONS) ShowOptionsText(); } return 0;
    case WM_APP_BRAIN: { g_brainBusy=false; KillTimer(h,90); g_busyBtn=0; if(HWND tb=GetDlgItem(h,B_LOUNGE_TRAIN)){ SetWindowTextW(tb,L"Train Brain Now"); InvalidateRect(tb,nullptr,TRUE); } if(HWND eb=GetDlgItem(h,B_LOUNGE_EVOLVE)){ SetWindowTextW(eb,L"Evolve Brain"); InvalidateRect(eb,nullptr,TRUE); } SetStatus("Ready"); std::string* r=(std::string*)l; std::string m=r?*r:std::string("Training stopped."); delete r; g_lastTrainEnd=GetTickCount64(); { bool au=g_cycleAuto; g_cycleAuto=false; LoungeAppend((au?"[Study cycle "+std::to_string(g_cycle)+"] ":std::string())+m+"\n\n"); } { double evoBefore=g_evo.total; g_taughtOk=0; std::string at=ApplyAutoTeach(); int lp=LocalPromote(); SaveManagerSettings(); RefreshEvolution(); double dv=g_evo.total-evoBefore; char nb[64], ev[64]; std::snprintf(nb,sizeof nb,"%.1f",dv<0?-dv:dv); std::snprintf(ev,sizeof ev,"%.1f%%",g_evo.total);
          std::string chg=dv>0.04?std::string("up by ")+nb+" points":dv<-0.04?std::string("down by ")+nb+" points":std::string("about the same as before"); int nt=g_taughtOk+lp;
          std::string s2="IN SIMPLE WORDS: I read my files and tried to answer questions I could not answer before. "; s2+=nt>0?"I learned "+std::to_string(nt)+" new thing"+(nt>1?"s":"")+" and saved "+(nt>1?"them":"it")+" in my memory. ":"I did not find anything new that I trusted enough to keep. "; s2+="My Brain Evolution is "+std::string(ev)+" ("+g_evo.stage+"), "+chg+".";
          LoungeAppend((at.empty()?std::string():at+"\n")+s2+"\n\n"); if(g_trainLoop||g_autoStudy) LoungeAppend(std::string(g_trainLoop?"Train Indefinitely is still running (type  stop training  to end it).":"Automatic study runs again when no game is running.")+"\n\n"); } if(g_page!=PG_LOUNGE) BrainUnload(); return 0; }
    case WM_APP_ANS: { std::string* r=(std::string*)l; std::string t=r?*r:std::string(); delete r; g_askBusy=false; SetStatus("Ready");
        if(w==1){ LoungeAppend("Sogeking is looking over your PC (read-only)...\n"); g_lastScan=SogekingReport(); LoungeAsk(g_pendingQ,g_pendingWho,true); return 0; }
        if((w==2||w==3)&&(g_netMode==1||g_netMode==2)){ LocalAsk(g_pendingQ,g_pendingWho,t,g_netMode==2&&w==2); return 0; }
        if(w==2&&g_netMode==3&&g_keyEnc.empty()){ LoungeAppend(t+"\n\n(Helper: AI service is selected, but no API key is saved, so I could not ask it. If you have one, type  setkey: <your key>.  Or pick Helper: Local AI (free, runs on this PC) or Off.)\n\n"); return 0; }
        if(w==2&&g_netMode==3){ LoungeAppend("(I do not know that offline, so I am asking the AI service...)\n"); NetAsk(g_pendingQ,g_pendingWho); return 0; }
        if(w==2&&g_netMode==0){ g_askWebPending=true; g_askWebQ=g_pendingQ; g_askWebWho=g_pendingWho; t+="\n\nMay I search the internet for you, just this once? Type  yes  to allow it or  no  to stay offline. (Nothing is sent anywhere unless you say yes.)"; }
        else if(w==2) t+="\n(Tip: the Helper button can turn on Local AI, which runs on this PC and is free, so I can answer questions I have no notes for.)";
        std::string shown=t.empty()?std::string("I have no answer for that."):t; pgbrain_note_turn(g_pendingQ.c_str(),shown.c_str()); LoungeAppend(TakeProjNoted()+shown+"\n\n"); RefreshEvolution(); return 0; }
    case WM_APP_WS: { std::string* r=(std::string*)l; if(r){ g_wsText+=*r; delete r; if(g_wsText.size()>60000) g_wsText.erase(0,g_wsText.size()-45000);
            if(g_wsEdit){ PutText(g_wsEdit,"WORKSPACE LOG: what Poneglyph and Sogeking really do here (files written, commands run, pages read). The code editor is above: paste or write code there, pick a Language, then press Save Code or Run Code.\n\n"+g_wsText,true,false); SendMessageW(g_wsEdit,EM_SETSEL,(WPARAM)-1,(LPARAM)-1); SendMessageW(g_wsEdit,EM_SCROLLCARET,0,0); } } return 0; }
    case WM_APP_UPD: { std::string* r=(std::string*)l; if(r){ std::string d=*r; delete r; ApplyUpdate(d); } return 0; }
    case WM_APP_SOGT: { SogTestDone((ModTestMsg*)l); return 0; }
    case WM_APP_SOGF: { SogFolderDone((FolderRes*)l); return 0; }
    case WM_APP_SOG: { std::string* r=(std::string*)l; if(r){ SetStatus("Ready"); SetMain(PG_SOGEKING,*r); LoungeAppend("Sogeking: "+r->substr(0,std::min<size_t>(700,r->size()))+(r->size()>700?"\n(... the full text is on the Sogeking page.)":"")+"\n\n"); if(g_wsView) WsLog(r->substr(0,700),1); if(r->compare(0,14,"COMPILE FAILED")==0){ std::string src; { std::ifstream mf(fs::path(W(g_modDir))/L"mod.cpp",std::ios::binary); if(mf){ src.assign((std::istreambuf_iterator<char>(mf)),std::istreambuf_iterator<char>()); if(src.size()>6000) src.resize(6000); } } SogAiAssist("explaining the compile errors","These are Visual Studio compiler messages for a Windows .asi mod. Explain the cause in two sentences, then give the corrected complete mod.cpp in one ```cpp block.\n"+r->substr(0,1500)+"\nCurrent mod.cpp:\n"+src,"(no AI help)",true); } delete r; } return 0; }
    case WM_APP_CHAT: { std::string* r=(std::string*)l; if(r){ SetStatus("Ready"); LoungeAppend(*r+"\n\n"); if(g_wsView) WsLog(r->substr(0,700)); delete r; } return 0; }
    case WM_DROPFILES: { HDROP hd=(HDROP)w; if(g_page==PG_LOUNGE) HandleDrop(hd); else SetStatus("Open the Developers Lounge to attach files."); DragFinish(hd); return 0; }
    case WM_APP_WEB: { WebOut* o=(WebOut*)l; g_webBusy=false; SetStatus("Ready"); if(o){ if(o->setHits) g_webHits=o->hits; LoungeAppend(o->text+"\n\n"); delete o; } return 0; }
    case WM_APP_DL: { std::string* r=(std::string*)l; std::string t=r?*r:std::string(); delete r; if(w==0){ SetStatus(t,true); return 0; } g_dlBusy=false; SetStatus("Ready"); LoungeAppend(t+"\n\n"); RefreshEvolution(); return 0; }
    case WM_APP_LOCAL: { std::string* r=(std::string*)l; std::string t=r?*r:std::string(); delete r; g_netBusy=false; SetStatus("Ready"); if(g_trAiQuiet){ g_trAiQuiet=false; if(w>=1) TrAiNote(t); return 0; }   // the Trading panel asked quietly: no chat text
        if(w>=1){ g_localOk++; NoteCode(t); ProposalDone(t); g_lastLocalAns=t.substr(0,1500); LocalLearn(g_pendingQ,t,(int)w); pgbrain_note_turn(g_pendingQ.c_str(),t.c_str());
            const char* foot=w==2?"\n(Local AI on this PC, from my notes. Say good to keep this answer in my memory, or wrong if it is not right.)\n\n":w==3?"\n(Local AI + web: written from the pages listed above. It can still misread them. Say good to keep this answer, or wrong if it is not right.)\n\n":w==4?"\n(The web search gave nothing usable, so this is from my notes and general knowledge, NOT checked. Say good to keep it, or wrong if it is not right.)\n\n":"\n(Local AI on this PC, general knowledge: NOT checked against my notes, so it may be wrong. Say good to keep it, or wrong if it is not right.)\n\n"; LoungeAppend(TakeProjNoted()+g_netLabel+t+std::string(foot)); }
        else { g_improvePending=false; LoungeAppend(g_localFallback+"\n\n(Local AI: "+t+")\n\n"); } if(w>=1&&!g_code.empty()) LoungeAppend("(I wrote "+std::to_string(g_code.size())+" code block(s). Open View: Workspace to read them. Type  save code  to save, or  run code  to be asked before it runs.)\n\n"); RefreshEvolution(); return 0; }
    case WM_APP_NET: { std::string* r=(std::string*)l; std::string t=r?*r:std::string(); delete r; g_netBusy=false; SetStatus("Ready");
        if(w==1){ g_onlineA=t; NoteCode(t); ProposalDone(t); LoungeAppend(g_netLabel+t+"\n(This answer came from the internet and may be wrong. Say \"keep that\" if you want me to remember it.)\n\n"); }
        else { g_improvePending=false; LoungeAppend("The online lookup did not work: "+t+"\n\n"); } return 0; }
    case WM_APP_GAMEEXIT: OnGameExit(); return 0;
    case WM_APP_TRAY: if(l==WM_LBUTTONUP||l==WM_RBUTTONUP||l==WM_LBUTTONDBLCLK) TrayShow(); return 0;
    case WM_APP_DONE: { auto* d=(std::function<void()>*)l; g_busy=false; SetStatus("Ready"); if(*d) (*d)(); delete d; return 0; }
    case WM_ENDSESSION: if(w){ MemArchiveOnExit(); SaveManagerSettings(); RecCleanExit(); } return 0;
    case WM_CLOSE: if(g_busy&&!Ask("Operation running","An operation is still running. Closing now could interrupt it. Close anyway?")) return 0; MonitorStop(); LocalStop(); MemArchiveOnExit(); SaveManagerSettings(); RecCleanExit(); DestroyWindow(h); return 0;
    case WM_DESTROY: KillTimer(h,93); appweb::Stop(); if(!g_recDone){ MemArchiveOnExit(); RecCleanExit(); } if(g_logo){ DestroyIcon(g_logo); g_logo=nullptr; } if(g_brainLogoBmp){ DeleteObject(g_brainLogoBmp); g_brainLogoBmp=nullptr; } if(g_fBrand){ DeleteObject(g_fBrand); g_fBrand=nullptr; } TrOnExit(); BrainUnload(); RestorePlayRefresh(); WatchStop(); TrayRemove(); g_mlog.log(LogLevel::Info,"manager closed"); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE hi,HINSTANCE,LPWSTR,int show){
    g_inst=hi; typedef BOOL(WINAPI* PFN)(DPI_AWARENESS_CONTEXT); if(auto f=(PFN)GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext")) f(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED); INITCOMMONCONTROLSEX ic{sizeof ic,ICC_LISTVIEW_CLASSES|ICC_PROGRESS_CLASS|ICC_STANDARD_CLASSES}; InitCommonControlsEx(&ic);
    if(!LoadLibraryW(L"Msftedit.dll")){ PgErrorSound(); MessageBoxW(nullptr,L"Windows' text component (Msftedit.dll) could not be loaded, so Poneglyph cannot show its pages.",L"Poneglyph",MB_OK|MB_ICONERROR); return 1; }
    std::error_code ec; fs::create_directories(appDataDir()/"Logs",ec); g_mlog.open(appDataDir()/"Logs"/"manager.log",512*1024,3); g_oplog.open(appDataDir()/"Logs"/"operations.log",512*1024,3); RecInstallCrashHandler();
    g_mlog.log(LogLevel::Info,"==== Poneglyph Manager %s started ====",PG_MANAGER_VERSION); LoadManagerSettings(); CleanupAfterUpdate(); LoadBundledFonts(); LogFontStatus();
    WNDCLASSEXW wc{sizeof wc}; wc.lpfnWndProc=WndProc; wc.hInstance=hi; wc.hCursor=LoadCursorW(nullptr,IDC_ARROW); wc.lpszClassName=L"PoneglyphManagerWnd"; wc.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(IDI_PG_SILVER)); wc.style=CS_HREDRAW|CS_VREDRAW; RegisterClassExW(&wc);
    WNDCLASSEXW hv{sizeof hv}; hv.lpfnWndProc=HomeViewProc; hv.hInstance=hi; hv.hCursor=LoadCursorW(nullptr,IDC_ARROW); hv.lpszClassName=L"PGHomeView"; RegisterClassExW(&hv);
    WNDCLASSEXW dd{sizeof dd}; dd.lpfnWndProc=DDProc; dd.hInstance=hi; dd.hCursor=LoadCursorW(nullptr,IDC_HAND); dd.lpszClassName=L"PGDropdown"; dd.style=CS_DROPSHADOW; RegisterClassExW(&dd);
    WNDCLASSEXW wl{sizeof wl}; wl.lpfnWndProc=WelcomeProc; wl.hInstance=hi; wl.hCursor=LoadCursorW(nullptr,IDC_ARROW); wl.lpszClassName=L"PGWelcome"; RegisterClassExW(&wl);
    HWND h=CreateWindowExW(WS_EX_COMPOSITED,wc.lpszClassName,L"Poneglyph Mod Loader",WS_OVERLAPPED|WS_THICKFRAME|WS_SYSMENU|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1320,820,nullptr,nullptr,hi,nullptr); if(!h) return 1;
    MARGINS mg{1,1,1,1}; DwmExtendFrameIntoClientArea(h,&mg); SetWindowPos(h,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER);
    if(wcsstr(GetCommandLineW(),L"--after-update")) LoungeAppend("Poneglyph was updated and restarted. The old files were removed.\n\n");
    RecoveryStartup(); SetTimer(h,92,15000,nullptr);
    ShowWindow(h,show); UpdateWindow(h); if(g_welcome) ShowWelcome();
    MSG m; while(GetMessageW(&m,nullptr,0,0)>0){ if(!IsDialogMessageW(h,&m)){ TranslateMessage(&m); DispatchMessageW(&m); } } return (int)m.wParam;
}
