// Poneglyph Engine - optional lightweight frame-time sampler.
// Method: patch the Present slot of the device's vtable. The hook does only QueryPerformanceCounter + one
// array store. A background thread aggregates every N seconds. Measures the interval between consecutive Present
// calls (CPU-side frame time). It is not GPU time and is only active when Diagnostics/FrameStats=1.
#include "engine.h"
#include "poneglyph/stats.hpp"
#include "poneglyph/util.hpp"
#include <atomic>
#include <cstring>
#include <mmsystem.h>
#include <vector>
#include <cstdio>
namespace pgengine {
namespace {
constexpr size_t kRing=16384;                       // power of two
float g_ring[kRing]; std::atomic<unsigned long> g_head{0}; LARGE_INTEGER g_last{}, g_freq{};
void* g_patchedVtables[8]; int g_nPatched=0;
typedef HRESULT (STDMETHODCALLTYPE* PFN_CreateDevice)(void*,UINT,UINT,HWND,DWORD,void*,void**);
typedef HRESULT (STDMETHODCALLTYPE* PFN_Present)(void*,const RECT*,const RECT*,HWND,const void*);
typedef HRESULT (STDMETHODCALLTYPE* PFN_PresentEx)(void*,const RECT*,const RECT*,HWND,const void*,DWORD);
PFN_CreateDevice g_origCreateDevice=nullptr, g_origCreateDeviceEx=nullptr; PFN_Present g_origPresent=nullptr; PFN_PresentEx g_origPresentEx=nullptr;
inline void Tick(){
    LARGE_INTEGER n; QueryPerformanceCounter(&n);
    if(g_last.QuadPart){ double ms=(double)(n.QuadPart-g_last.QuadPart)*1000.0/(double)g_freq.QuadPart; if(ms<10000.0){ unsigned long h=g_head.load(std::memory_order_relaxed); g_ring[h&(kRing-1)]=(float)ms; g_head.store(h+1,std::memory_order_release); } }
    g_last=n;
}
// ---- optional live FPS overlay: draws a small number with plain Clear() rectangles (no textures, shaders or D3DX), only when FpsOverlay=1
std::atomic<bool> g_overlay{false}; unsigned g_ovFrames=0; LARGE_INTEGER g_ovStart{}; int g_fps=0;
typedef HRESULT (STDMETHODCALLTYPE* PFN_Clear)(void*,DWORD,const RECT*,DWORD,DWORD,float,DWORD);
const unsigned char kSeg[10]={63,6,91,79,102,109,125,7,127,111};   // seven-segment masks for 0-9 (a=1 b=2 c=4 d=8 e=16 f=32 g=64)
const int kSegRect[7][4]={{1,0,7,2},{6,1,8,7},{6,7,8,13},{1,12,7,14},{0,7,2,13},{0,1,2,7},{1,6,7,8}};   // a b c d e f g in a 8x14 cell
typedef HRESULT (STDMETHODCALLTYPE* PFN_GetBackBuffer)(void*,UINT,UINT,DWORD,void**);
typedef HRESULT (STDMETHODCALLTYPE* PFN_ColorFill)(void*,void*,const RECT*,DWORD);
typedef HRESULT (STDMETHODCALLTYPE* PFN_SurfGetDesc)(void*,void*);
typedef HRESULT (STDMETHODCALLTYPE* PFN_GetRT)(void*,DWORD,void**);
typedef HRESULT (STDMETHODCALLTYPE* PFN_SetRT)(void*,DWORD,void*);
typedef HRESULT (STDMETHODCALLTYPE* PFN_ViewportFn)(void*,void*);
typedef HRESULT (STDMETHODCALLTYPE* PFN_GetRS)(void*,DWORD,DWORD*);
typedef HRESULT (STDMETHODCALLTYPE* PFN_SetRS)(void*,DWORD,DWORD);
typedef ULONG (STDMETHODCALLTYPE* PFN_Release)(void*);
bool g_ovUseClear=false;
void OverlayClearFallback(void* dev,void* surf,UINT w,UINT h,const RECT& bg,const RECT* segs,int n,DWORD col){
    void** vt=*(void***)dev; PFN_Clear clr=(PFN_Clear)vt[43]; PFN_GetRT grt=(PFN_GetRT)vt[38]; PFN_SetRT srt=(PFN_SetRT)vt[37]; PFN_ViewportFn gvp=(PFN_ViewportFn)vt[48], svp=(PFN_ViewportFn)vt[47]; PFN_GetRS grs=(PFN_GetRS)vt[58]; PFN_SetRS srs=(PFN_SetRS)vt[57];
    void* oldRT=nullptr; DWORD oldVp[6]={0}, oldScissor=0; bool gotRT=grt(dev,0,&oldRT)==S_OK, gotVp=gvp(dev,oldVp)==S_OK, gotSc=grs(dev,174,&oldScissor)==S_OK;   // 174 = D3DRS_SCISSORTESTENABLE
    srt(dev,0,surf); DWORD vp[6]={0,0,w,h,0,0x3F800000}; svp(dev,vp); srs(dev,174,0);
    clr(dev,1,&bg,1,0xFF101418,1.0f,0); if(n>0) clr(dev,(DWORD)n,segs,1,col,1.0f,0);
    if(gotSc) srs(dev,174,oldScissor); if(gotVp) svp(dev,oldVp); if(gotRT&&oldRT){ srt(dev,0,oldRT); ((PFN_Release)(*(void***)oldRT)[2])(oldRT); } }
void OverlayDraw(void* dev){
    void** vt=*(void***)dev; PFN_GetBackBuffer gb=(PFN_GetBackBuffer)vt[18]; PFN_ColorFill cf=(PFN_ColorFill)vt[35]; if(!gb||!cf) return;
    void* surf=nullptr; if(FAILED(gb(dev,0,0,0,&surf))||!surf) return;      // swap chain 0, back buffer 0
    void** sv=*(void***)surf; DWORD desc[8]={0}; PFN_SurfGetDesc gd=(PFN_SurfGetDesc)sv[12]; UINT bw=0,bh=0; int s=2;
    if(gd&&SUCCEEDED(gd(surf,desc))&&desc[7]>0){ bw=desc[6]; bh=desc[7]; s=(int)(bh/360); if(s<1) s=1; if(s>6) s=6; }
    int v=g_fps<0?0:(g_fps>999?999:g_fps); int digits[3]; int nd=0; if(v>=100) digits[nd++]=v/100; if(v>=10) digits[nd++]=(v/10)%10; digits[nd++]=v%10;
    const int margin=6*s, pad=3*s, cellW=8*s, gap=3*s, boxW=3*cellW+2*gap+2*pad, boxH=14*s+2*pad;
    RECT bg={margin,margin,margin+boxW,margin+boxH}; RECT segs[21]; int n=0; int x0=margin+pad+(3-nd)*(cellW+gap), y0=margin+pad;
    for(int d=0;d<nd;d++){ int x=x0+d*(cellW+gap); for(int k=0;k<7;k++) if(kSeg[digits[d]]&(1<<k)){ segs[n].left=x+kSegRect[k][0]*s; segs[n].top=y0+kSegRect[k][1]*s; segs[n].right=x+kSegRect[k][2]*s; segs[n].bottom=y0+kSegRect[k][3]*s; n++; } }
    DWORD col=g_fps>=55?0xFF38E070:(g_fps>=30?0xFFFFD83A:0xFFFF4545);
    if(!g_ovUseClear){ bool ok=SUCCEEDED(cf(dev,surf,&bg,0xFF101418)); if(ok){ for(int i=0;i<n;i++) cf(dev,surf,&segs[i],col); } else g_ovUseClear=true; }   // ColorFill is refused on multisampled back buffers
    if(g_ovUseClear&&bw>0&&bh>0) OverlayClearFallback(dev,surf,bw,bh,bg,segs,n,col);
    static bool logged=false; if(!logged){ logged=true; g_log.log(pg::LogLevel::Info,"Live FPS overlay drawn for the first time (%s, back buffer %ux%u).",g_ovUseClear?"Clear fallback":"ColorFill",(unsigned)bw,(unsigned)bh); }
    ((PFN_Release)sv[2])(surf);
}
inline void OverlayFrame(void* dev){
    LARGE_INTEGER n; QueryPerformanceCounter(&n); if(!g_ovStart.QuadPart){ g_ovStart=n; g_ovFrames=0; }
    ++g_ovFrames; double el=(double)(n.QuadPart-g_ovStart.QuadPart)/(double)g_freq.QuadPart;
    if(el>=0.5){ g_fps=(int)((double)g_ovFrames/el+0.5); g_ovFrames=0; g_ovStart=n; }
    OverlayDraw(dev);
}
// ---- optional display options and frame limiter. Everything is off unless the owner turns it on in Game Options.
// They work by adjusting the device settings the game hands to Direct3D (x86 D3DPRESENT_PARAMETERS = 14 DWORDs), so no game memory is touched.
DisplayCfg g_disp; bool g_dispOn=false; void* g_lastD3d=nullptr; UINT g_lastAdapter=0; double g_limitMs=0.0; LARGE_INTEGER g_nextFrame{};
typedef HMONITOR (STDMETHODCALLTYPE* PFN_GetAdapterMonitor)(void*,UINT);
typedef HRESULT (STDMETHODCALLTYPE* PFN_Reset)(void*,void*);
PFN_Reset g_origReset=nullptr;
void ApplyParams(UINT* adapter,DWORD* p){
    if(!g_dispOn||!p) return;
    if(adapter&&g_disp.monitor>0) *adapter=(UINT)(g_disp.monitor-1);
    if(g_disp.vsync==1) p[13]=0x80000000u; else if(g_disp.vsync==2) p[13]=1u;      // immediate / every refresh
    if(g_disp.triple&&p[3]<2) p[3]=2;                                              // back buffer count 2 = triple buffering
    if(g_disp.borderless){ p[8]=1; p[12]=0; }                                      // windowed, refresh rate must be 0
    else if(g_disp.refresh>0&&p[8]==0) p[12]=(DWORD)g_disp.refresh;                // exclusive full screen only
}
bool g_needPresent=true;
void LogApplied(const char* tag,const DWORD* b,const DWORD* a,UINT adB,UINT adA){
    if(!b||!a) return;
    g_log.log(pg::LogLevel::Info,"Display applied (%s): window %lu->%lu, back buffer %lux%lu, buffers %lu->%lu, refresh %lu->%lu, present interval 0x%lX->0x%lX, adapter %u->%u",tag,
        (unsigned long)b[8],(unsigned long)a[8],(unsigned long)a[0],(unsigned long)a[1],(unsigned long)b[3],(unsigned long)a[3],(unsigned long)b[12],(unsigned long)a[12],(unsigned long)b[13],(unsigned long)a[13],adB,adA); }
bool MonitorRectFor(void* d3d,UINT adapter,RECT* r){
    if(!d3d) return false; void** vt=*(void***)d3d; PFN_GetAdapterMonitor f=(PFN_GetAdapterMonitor)vt[15]; if(!f) return false;
    HMONITOR m=f(d3d,adapter); if(!m) return false; MONITORINFO mi{}; mi.cbSize=sizeof mi; if(!GetMonitorInfoW(m,&mi)) return false; *r=mi.rcMonitor; return true; }
void StyleBorderless(HWND w,DWORD* p){
    if(!g_dispOn||!g_disp.borderless||!p) return; HWND hw=(HWND)(UINT_PTR)p[7]; if(!hw) hw=w; if(!hw||!IsWindow(hw)) return;
    LONG st=GetWindowLongW(hw,GWL_STYLE); st&=~(WS_CAPTION|WS_THICKFRAME|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_SYSMENU); st|=WS_POPUP; SetWindowLongW(hw,GWL_STYLE,st);
    LONG ex=GetWindowLongW(hw,GWL_EXSTYLE); ex&=~(WS_EX_DLGMODALFRAME|WS_EX_CLIENTEDGE|WS_EX_STATICEDGE|WS_EX_WINDOWEDGE); SetWindowLongW(hw,GWL_EXSTYLE,ex);
    RECT mr{}; if(!MonitorRectFor(g_lastD3d,g_lastAdapter,&mr)){ HMONITOR m=MonitorFromWindow(hw,MONITOR_DEFAULTTOPRIMARY); MONITORINFO mi{}; mi.cbSize=sizeof mi; if(!GetMonitorInfoW(m,&mi)) return; mr=mi.rcMonitor; }
    int x=mr.left,y=mr.top,cw=mr.right-mr.left,ch=mr.bottom-mr.top;
    if(g_disp.borderless==1){ int bw=(int)p[0],bh=(int)p[1]; if(bw<=0||bh<=0){ RECT cr{}; GetClientRect(hw,&cr); bw=cr.right; bh=cr.bottom; } if(bw>0&&bh>0&&bw<=cw&&bh<=ch){ x=mr.left+(cw-bw)/2; y=mr.top+(ch-bh)/2; cw=bw; ch=bh; } }
    SetWindowPos(hw,HWND_TOP,x,y,cw,ch,SWP_FRAMECHANGED|SWP_SHOWWINDOW|SWP_NOACTIVATE); }
inline void LimitFrame(){
    if(g_limitMs<=0.0) return; LARGE_INTEGER n; QueryPerformanceCounter(&n); LONGLONG step=(LONGLONG)(g_limitMs*(double)g_freq.QuadPart/1000.0); if(step<1) return;
    if(g_nextFrame.QuadPart==0||n.QuadPart>g_nextFrame.QuadPart+step*8) g_nextFrame.QuadPart=n.QuadPart;   // first frame, or far behind: restart the schedule
    g_nextFrame.QuadPart+=step;
    for(;;){ QueryPerformanceCounter(&n); LONGLONG rem=g_nextFrame.QuadPart-n.QuadPart; if(rem<=0) break; double ms=(double)rem*1000.0/(double)g_freq.QuadPart; if(ms>2.5) Sleep((DWORD)(ms-1.5)); else YieldProcessor(); }
}
// ---- optional texture filtering: anisotropic filtering and mip bias, applied ONLY to textures that have mip levels (3D scenery), so flat UI and pixel-art textures stay untouched
typedef HRESULT (STDMETHODCALLTYPE* PFN_SetTexture)(void*,DWORD,void*);
typedef HRESULT (STDMETHODCALLTYPE* PFN_SetSamplerState)(void*,DWORD,DWORD,DWORD);
typedef DWORD (STDMETHODCALLTYPE* PFN_GetLevelCount)(void*);
PFN_SetTexture g_origSetTexture=nullptr; PFN_SetSamplerState g_origSetSampler=nullptr; bool g_stageMip[16];
inline DWORD FloatBits(float f){ DWORD d=0; memcpy(&d,&f,sizeof d); return d; }
HRESULT STDMETHODCALLTYPE HookSetSamplerState(void* self,DWORD s,DWORD type,DWORD value){
    if(s<16&&g_stageMip[s]){
        if((type==5||type==6)&&value==2&&g_disp.aniso>0) value=3;                    // MAG/MIN filter: linear -> anisotropic (point filters are left alone)
        else if(type==10&&g_disp.aniso>0) value=(DWORD)g_disp.aniso;                 // max anisotropy
        else if(type==8&&g_disp.mipBiasOn) value=FloatBits(g_disp.mipBias); }        // mip LOD bias
    return g_origSetSampler(self,s,type,value); }
HRESULT STDMETHODCALLTYPE HookSetTexture(void* self,DWORD s,void* tex){
    HRESULT hr=g_origSetTexture(self,s,tex);
    if(s<16){ bool mip=false; if(tex){ void** tv=*(void***)tex; PFN_GetLevelCount f=(PFN_GetLevelCount)tv[13]; if(f) mip=f(tex)>1; } g_stageMip[s]=mip;
        if(mip&&SUCCEEDED(hr)){ if(g_disp.aniso>0){ g_origSetSampler(self,s,5,3); g_origSetSampler(self,s,6,3); g_origSetSampler(self,s,10,(DWORD)g_disp.aniso); } if(g_disp.mipBiasOn) g_origSetSampler(self,s,8,FloatBits(g_disp.mipBias)); } }
    return hr; }
HRESULT STDMETHODCALLTYPE HookReset(void* self,void* p){ DWORD* pp=(DWORD*)p; ApplyParams(nullptr,pp); HRESULT hr=g_origReset(self,p); if(SUCCEEDED(hr)) StyleBorderless(nullptr,pp); return hr; }
HRESULT STDMETHODCALLTYPE HookPresent(void* self,const RECT* a,const RECT* b,HWND w,const void* c){ Tick(); if(g_overlay.load(std::memory_order_relaxed)) OverlayFrame(self); HRESULT hr=g_origPresent(self,a,b,w,c); LimitFrame(); return hr; }
HRESULT STDMETHODCALLTYPE HookPresentEx(void* self,const RECT* a,const RECT* b,HWND w,const void* c,DWORD f){ Tick(); if(g_overlay.load(std::memory_order_relaxed)) OverlayFrame(self); HRESULT hr=g_origPresentEx(self,a,b,w,c,f); LimitFrame(); return hr; }
bool PatchSlot(void** vtbl,int idx,void* hook,void** origOut){
    for(int i=0;i<g_nPatched;i++) if(g_patchedVtables[i]==(void*)(vtbl+idx)) return true;   // already patched (shared vtable)
    DWORD old; if(!VirtualProtect(&vtbl[idx],sizeof(void*),PAGE_READWRITE,&old)) return false;
    if(!*origOut) *origOut=vtbl[idx]; if(vtbl[idx]!=hook) vtbl[idx]=hook; DWORD tmp; VirtualProtect(&vtbl[idx],sizeof(void*),old,&tmp);
    if(g_nPatched<8) g_patchedVtables[g_nPatched++]=(void*)(vtbl+idx); return true;
}
void HookDevice(void* dev,bool ex){
    if(!dev) return; void** vt=*(void***)dev;
    if(g_needPresent&&PatchSlot(vt,17,(void*)HookPresent,(void**)&g_origPresent)){ g_log.log(pg::LogLevel::Debug,"Present hooked"); if(g_overlay.load()||g_dispOn) g_log.log(pg::LogLevel::Info,"Frame hooks installed (FPS overlay %s, display options %s).",g_overlay.load()?"on":"off",g_dispOn?"on":"off"); }
    if(ex&&g_needPresent) PatchSlot(vt,121,(void*)HookPresentEx,(void**)&g_origPresentEx);
    if(g_dispOn) PatchSlot(vt,16,(void*)HookReset,(void**)&g_origReset);   // IDirect3DDevice9::Reset (index 16)
    if(g_dispOn&&(g_disp.aniso>0||g_disp.mipBiasOn)){ PatchSlot(vt,65,(void*)HookSetTexture,(void**)&g_origSetTexture); PatchSlot(vt,69,(void*)HookSetSamplerState,(void**)&g_origSetSampler); }
}
HRESULT STDMETHODCALLTYPE HookCreateDevice(void* self,UINT a,UINT t,HWND w,DWORD f,void* p,void** out){
    DWORD* pp=(DWORD*)p; UINT ad=a; if(g_dispOn){ DWORD before[14]={0}; if(pp) memcpy(before,pp,sizeof before); ApplyParams(&ad,pp); g_lastD3d=self; g_lastAdapter=ad; if(pp) LogApplied("CreateDevice",before,pp,a,ad); }
    HRESULT hr=g_origCreateDevice(self,ad,t,w,f,p,out); if(SUCCEEDED(hr)&&out&&*out){ HookDevice(*out,false); if(g_dispOn) StyleBorderless(w,pp); } return hr; }
HRESULT STDMETHODCALLTYPE HookCreateDeviceEx(void* self,UINT a,UINT t,HWND w,DWORD f,void* p,void* m,void** out){
    typedef HRESULT (STDMETHODCALLTYPE* F)(void*,UINT,UINT,HWND,DWORD,void*,void*,void**); DWORD* pp=(DWORD*)p; UINT ad=a; if(g_dispOn){ ApplyParams(&ad,pp); g_lastD3d=self; g_lastAdapter=ad; }
    HRESULT hr=((F)g_origCreateDeviceEx)(self,ad,t,w,f,p,m,out); if(SUCCEEDED(hr)&&out&&*out){ HookDevice(*out,true); if(g_dispOn) StyleBorderless(w,pp); } return hr; }
// sampler thread
HANDLE g_thread=nullptr, g_stop=nullptr; wchar_t g_csv[MAX_PATH]; int g_secs=10; unsigned long g_tail=0; bool g_started=false;
void Flush(){
    unsigned long h=g_head.load(std::memory_order_acquire); unsigned long n=h-g_tail; if(n==0) return; if(n>kRing){ g_tail=h-kRing; n=kRing; }
    std::vector<double> v; v.reserve(n); for(unsigned long i=g_tail;i<h;i++) v.push_back((double)g_ring[i&(kRing-1)]); g_tail=h;
    auto s=pg::summarizeFrames(v); bool fresh=GetFileAttributesW(g_csv)==INVALID_FILE_ATTRIBUTES;
    WIN32_FILE_ATTRIBUTE_DATA fa; if(!fresh&&GetFileAttributesExW(g_csv,GetFileExInfoStandard,&fa)&&fa.nFileSizeLow>512*1024){ std::wstring old=std::wstring(g_csv)+L".1"; MoveFileExW(g_csv,old.c_str(),MOVEFILE_REPLACE_EXISTING); fresh=true; }
    FILE* f=_wfopen(g_csv,L"ab"); if(!f) return; if(fresh) fprintf(f,"%s\n",pg::summaryCsvHeader().c_str()); fprintf(f,"%s\n",pg::summaryCsvLine(pg::nowStamp(),s).c_str()); fclose(f);
}
DWORD WINAPI SamplerMain(LPVOID){ SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL); while(WaitForSingleObject(g_stop,(DWORD)g_secs*1000)==WAIT_TIMEOUT) Flush(); Flush(); return 0; }
}
void SetFpsOverlay(bool on){ g_overlay.store(on); }
void SetNeedPresentHook(bool need){ g_needPresent=need; }
void SetDisplayConfig(const DisplayCfg& d){ g_disp=d; g_dispOn=d.any(); g_limitMs=d.frameLimit>0?1000.0/(double)d.frameLimit:0.0; QueryPerformanceFrequency(&g_freq); if(d.frameLimit>0) timeBeginPeriod(1); }
void InstallD3DHooks(void* d3d,bool ex){
    if(!d3d) return; QueryPerformanceFrequency(&g_freq); void** vt=*(void***)d3d;
    if(ex) PatchSlot(vt,20,(void*)HookCreateDeviceEx,(void**)&g_origCreateDeviceEx);
    PatchSlot(vt,16,(void*)HookCreateDevice,(void**)&g_origCreateDevice);   // IDirect3D9::CreateDevice (index 16 in both interfaces)
}
void StartFrameSampler(const wchar_t* csv,int secs){
    if(g_started) return; g_started=true; lstrcpynW(g_csv,csv,MAX_PATH); g_secs=secs; g_stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(g_stop) g_thread=CreateThread(nullptr,0,SamplerMain,nullptr,0,nullptr);
}
void StopFrameSampler(bool wait){
    if(!g_started) return; if(wait&&g_stop&&g_thread){ SetEvent(g_stop); WaitForSingleObject(g_thread,3000); } else Flush();
}
}
