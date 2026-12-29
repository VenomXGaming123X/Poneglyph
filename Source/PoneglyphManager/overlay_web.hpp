#pragma once
// Web-drawn look for the trading overlay (Microsoft Edge WebView2).
// The overlay code draws as before; these wrappers also note each shape and text so a web page can restyle them.
// Without the WebView2 runtime (or build package) the normal overlay stays on screen.
#include <windows.h>
#include <shlobj.h>
#include <cmath>
#include <string>
#ifdef PG_WEBVIEW2
#include <wrl.h>
#include "WebView2.h"
#endif

namespace hudweb {
inline bool rec=false, ready=false;
inline std::wstring ops, sent;
inline void (*onMsg)(HWND,const std::wstring&)=nullptr;

inline std::wstring Col(COLORREF c){ wchar_t b[12]; swprintf(b,12,L"\"#%02x%02x%02x\"",GetRValue(c),GetGValue(c),GetBValue(c)); return b; }
inline std::wstring N(long v){ return std::to_wstring(v); }
inline std::wstring Pen(HDC dc){ LOGPEN p{}; if(!GetObjectW(GetCurrentObject(dc,OBJ_PEN),sizeof p,&p)||p.lopnStyle==PS_NULL) return L"\"none\",0"; return Col(p.lopnColor)+L","+N(p.lopnWidth.x<1?1:p.lopnWidth.x); }
inline std::wstring Brush(HDC dc){ LOGBRUSH b{}; if(!GetObjectW(GetCurrentObject(dc,OBJ_BRUSH),sizeof b,&b)||b.lbStyle==BS_NULL) return L"\"none\""; return Col(b.lbColor); }
inline void Add(const std::wstring& s){ if(!ops.empty()) ops+=L','; ops+=L'['+s+L']'; }
inline std::wstring Box(long l,long t,long r,long b){ return N(l)+L","+N(t)+L","+N(r-l)+L","+N(b-t); }

inline BOOL RoundRect(HDC dc,int l,int t,int r,int b,int w,int h){ if(rec) Add(L"\"b\","+Box(l,t,r,b)+L","+N(w/2)+L","+Brush(dc)+L","+Pen(dc)); return ::RoundRect(dc,l,t,r,b,w,h); }
inline BOOL Rectangle(HDC dc,int l,int t,int r,int b){ if(rec) Add(L"\"b\","+Box(l,t,r,b)+L",1,"+Brush(dc)+L","+Pen(dc)); return ::Rectangle(dc,l,t,r,b); }
inline int FillRect(HDC dc,const RECT* r,HBRUSH br){ if(rec){ LOGBRUSH b{}; if(GetObjectW(br,sizeof b,&b)) Add(L"\"f\","+Box(r->left,r->top,r->right,r->bottom)+L","+Col(b.lbColor)); } return ::FillRect(dc,r,br); }
inline BOOL Ellipse(HDC dc,int l,int t,int r,int b){ if(rec) Add(L"\"e\","+Box(l,t,r,b)+L","+Brush(dc)+L","+Pen(dc)); return ::Ellipse(dc,l,t,r,b); }
inline BOOL LineTo(HDC dc,int x,int y){ if(rec){ POINT p{}; GetCurrentPositionEx(dc,&p); Add(L"\"p\",\""+N(p.x)+L","+N(p.y)+L" "+N(x)+L","+N(y)+L"\",\"none\","+Pen(dc)); } return ::LineTo(dc,x,y); }
inline void Points(HDC dc,const POINT* p,int n,bool closed){ std::wstring s; for(int i=0;i<n;i++) s+=N(p[i].x)+L","+N(p[i].y)+L" "; if(closed&&n) s+=N(p[0].x)+L","+N(p[0].y); Add(L"\"p\",\""+s+L"\","+(closed?Brush(dc):std::wstring(L"\"none\""))+L","+Pen(dc)); }
inline BOOL Polygon(HDC dc,const POINT* p,int n){ if(rec) Points(dc,p,n,true); return ::Polygon(dc,p,n); }
inline BOOL Polyline(HDC dc,const POINT* p,int n){ if(rec) Points(dc,p,n,false); return ::Polyline(dc,p,n); }
inline BOOL Arc(HDC dc,int l,int t,int r,int b,int x1,int y1,int x2,int y2){
    if(rec){ const double cx=(l+r)/2.0, cy=(t+b)/2.0, rx=(r-l)/2.0, ry=(b-t)/2.0, a0=std::atan2(y1-cy,x1-cx), a1=std::atan2(y2-cy,x2-cx);
        const bool cw=GetArcDirection(dc)==AD_CLOCKWISE; double d=cw?a1-a0:a0-a1; while(d<=0) d+=6.283185307;
        wchar_t q[200]; swprintf(q,200,L"M%.1f %.1f A%.1f %.1f 0 %d %d %.1f %.1f",cx+rx*std::cos(a0),cy+ry*std::sin(a0),rx,ry,d>3.14159265?1:0,cw?1:0,cx+rx*std::cos(a1),cy+ry*std::sin(a1));
        Add(std::wstring(L"\"a\",\"")+q+L"\","+Pen(dc)); }
    return ::Arc(dc,l,t,r,b,x1,y1,x2,y2); }
inline int DrawTextW(HDC dc,const wchar_t* s,int n,RECT* r,UINT fmt){
    if(rec&&!(fmt&DT_CALCRECT)){ LOGFONTW f{}; GetObjectW(GetCurrentObject(dc,OBJ_FONT),sizeof f,&f);
        std::wstring e; for(const wchar_t* c=s; n<0?*c!=0:c<s+n; ++c){ if(*c==L'"'||*c==L'\\'){ e+=L'\\'; e+=*c; } else if(*c==L'\n') e+=L"\\n"; else if(*c<32) e+=L' '; else e+=*c; }
        Add(L"\"t\","+Box(r->left,r->top,r->right,r->bottom)+L","+Col(GetTextColor(dc))+L","+N(f.lfHeight<0?-f.lfHeight:f.lfHeight)+L","+N(f.lfWeight)+L",\""+f.lfFaceName+L"\","+N((long)fmt)+L",\""+e+L"\""); }
    return ::DrawTextW(dc,s,n,r,fmt); }

inline void Gauge(int cx,int cy,int r,COLORREF c,bool busy,int up,int dn,int dir){ if(rec) Add(L"\"g\","+N(cx)+L","+N(cy)+L","+N(r)+L","+Col(c)+L","+N(busy?1:0)+L","+N(up)+L","+N(dn)+L","+N(dir)); }

#ifdef PG_WEBVIEW2
inline const wchar_t* kPage=LR"PG(<!doctype html><meta charset="utf-8"><style>
html,body{margin:0;overflow:hidden;user-select:none;cursor:default}
#s{display:block}@keyframes sp{to{transform:rotate(360deg)}}.t{display:flex;width:100%;height:100%;overflow:hidden;line-height:1.2;white-space:nowrap}.t span{overflow:hidden;min-width:0;max-width:100%}
</style><body><svg id="s"></svg><script>
const s=document.getElementById('s'),esc=t=>t.replace(/&/g,'&amp;').replace(/</g,'&lt;');
chrome.webview.addEventListener('message',ev=>{if(ev.data[0]=='F'){new FontFace('PG',Uint8Array.from(atob(ev.data.slice(1)),c=>c.charCodeAt(0))).load().then(x=>document.fonts.add(x));return}
const f=JSON.parse(ev.data),W=f.w,H=f.h,d=window.devicePixelRatio;
s.setAttribute('width',W/d);s.setAttribute('height',H/d);s.setAttribute('viewBox','0 0 '+W+' '+H);
document.body.style.background=`radial-gradient(70% 40% at 90% 0%,${f.ac}40,transparent),radial-gradient(80% 45% at 0% 100%,${f.ac}26,transparent),${f.bg}`;
let o='<defs><linearGradient id="g" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".11"/><stop offset=".6" stop-color="#fff" stop-opacity=".015"/><stop offset="1" stop-color="#000" stop-opacity=".12"/></linearGradient></defs>';
const glow=c=>'';
for(const a of f.ops){const k=a[0];
 if(k=='f'){const[,x,y,w,h,c]=a;if(w>=W&&h>=H)continue;o+=`<rect x="${x}" y="${y}" width="${w}" height="${h}" fill="${c}" opacity="${w>=W?.55:1}" ${w<W&&h<12?glow(c):''}/>`}
 else if(k=='b'){const[,x,y,w,h,r,c,l,p]=a;const rr=Math.min(r*1.5,h/2,w/2);o+=`<rect x="${x+.5}" y="${y+.5}" width="${w-1}" height="${h-1}" rx="${rr}" fill="${c}" fill-opacity=".86" stroke="${l}" stroke-opacity=".85" stroke-width="${p}"/><rect x="${x+1}" y="${y+1}" width="${w-2}" height="${h-2}" rx="${rr}" fill="url(#g)"/>`}
 else if(k=='e'){const[,x,y,w,h,c,l,p]=a;o+=`<ellipse cx="${x+w/2}" cy="${y+h/2}" rx="${w/2}" ry="${h/2}" fill="${c}" stroke="${l}" stroke-width="${p}" ${glow(w<16?c:'none')}/>`}
 else if(k=='p'){const[,pt,c,l,p]=a;if(pt.length>80&&l!='none')o+=`<polyline points="${pt}" fill="none" stroke="${l}" stroke-width="${p+4}" stroke-opacity=".22" stroke-linejoin="round"/>`;o+=`<polyline points="${pt}" fill="${c}" stroke="${l}" stroke-width="${p}" stroke-linecap="round" stroke-linejoin="round" ${pt.length>80?glow(l):''}/>`}
 else if(k=='g'){const[,x,y,r,c,busy,up,dn,dir]=a,n=up+dn,u=n?100*up/n:0,ring=(col,len,off,wd)=>`<circle cx="${x}" cy="${y}" r="${r}" pathLength="100" fill="none" stroke="${col}" stroke-width="${wd}" stroke-dasharray="${len} ${100-len}" stroke-dashoffset="${-off}" transform="rotate(-90 ${x} ${y})"/>`;
  o+=`<circle cx="${x}" cy="${y}" r="${r}" fill="${c}" fill-opacity=".10" stroke="#ffffff" stroke-opacity=".12" stroke-width="4"/>`;if(n){o+=ring('#3ebe8e',u,0,4)+ring('#e26a74',100-u,u,4)}
  if(busy)o+=`<g style="transform-origin:${x}px ${y}px;animation:sp 1.6s linear infinite;animation-delay:-${Math.round(performance.now()%1600)}ms"><circle cx="${x}" cy="${y}" r="${r*1.28}" pathLength="100" fill="none" stroke="${c}" stroke-width="2.5" stroke-linecap="round" stroke-dasharray="22 78"/></g>`;
  const q=r*.42;o+=dir?`<path d="M${x-q} ${y+dir*q*.6}L${x} ${y-dir*q*.7}L${x+q} ${y+dir*q*.6}Z" fill="${c}"/>`:`<circle cx="${x}" cy="${y}" r="${r*.2}" fill="${c}"/>`}
 else if(k=='a'){const[,path,l,p]=a;o+=`<path d="${path}" fill="none" stroke="${l}" stroke-width="${p}" stroke-linecap="round" ${glow(l)}/>`}
 else{const[,x,y,w,h,c,sz,wt,face,m,t]=a;if(w<=0||h<=0)continue;const wrap=m&16;
  o+=`<foreignObject x="${x}" y="${y}" width="${w}" height="${h}"><div class="t" xmlns="http://www.w3.org/1999/xhtml" style="color:${c};font:${wt} ${sz}px PG,'${face}','Segoe UI',sans-serif;justify-content:${m&1?'center':m&2?'flex-end':'flex-start'};align-items:${m&4?'center':m&8?'flex-end':'flex-start'};${wrap?'white-space:pre-wrap;':''}${sz>16?'text-shadow:0 0 10px '+c:''}"><span style="${m&32768?'text-overflow:ellipsis':'flex:none;overflow:visible'}">${esc(t)}</span></div></foreignObject>`}}
s.innerHTML=o;});
const send=(k,e)=>chrome.webview.postMessage(k+' '+Math.round(e.clientX*devicePixelRatio)+' '+Math.round(e.clientY*devicePixelRatio));
addEventListener('mousedown',e=>{if(e.button==0)send('d',e)});addEventListener('mouseup',e=>{if(e.button==0)send('c',e)});
addEventListener('contextmenu',e=>{e.preventDefault();send('r',e)});
chrome.webview.postMessage('ready');
</script>)PG";

inline Microsoft::WRL::ComPtr<ICoreWebView2Controller> ctl;
inline Microsoft::WRL::ComPtr<ICoreWebView2> view;

inline void Resize(HWND h){ if(ctl){ RECT rc; GetClientRect(h,&rc); ctl->put_Bounds(rc); sent.clear(); } }
inline void Moved(){ if(ctl) ctl->NotifyParentWindowPositionChanged(); }
inline void Stop(){ ready=false; sent.clear(); view.Reset(); if(ctl){ ctl->Close(); ctl.Reset(); } }
inline void Start(HWND h){
    using Microsoft::WRL::Callback;
    wchar_t dir[MAX_PATH]={0}; if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,dir))) return;
    const std::wstring data=std::wstring(dir)+L"\\Poneglyph\\WebView2";
    CreateCoreWebView2EnvironmentWithOptions(nullptr,data.c_str(),nullptr,Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
      [h](HRESULT hr,ICoreWebView2Environment* env)->HRESULT{
        if(FAILED(hr)||!env||!IsWindow(h)) return S_OK;
        env->CreateCoreWebView2Controller(h,Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
          [h](HRESULT hr2,ICoreWebView2Controller* c)->HRESULT{
            if(FAILED(hr2)||!c||!IsWindow(h)) return S_OK;
            ctl=c; ctl->put_IsVisible(FALSE); ctl->get_CoreWebView2(&view); if(!view) return S_OK;
            Microsoft::WRL::ComPtr<ICoreWebView2Settings> st; if(SUCCEEDED(view->get_Settings(&st))&&st){ st->put_AreDefaultContextMenusEnabled(FALSE); st->put_AreDevToolsEnabled(FALSE); st->put_IsStatusBarEnabled(FALSE); st->put_IsZoomControlEnabled(FALSE); }
            EventRegistrationToken tok{};
            view->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>(
              [h](ICoreWebView2*,ICoreWebView2WebMessageReceivedEventArgs* a)->HRESULT{
                LPWSTR m=nullptr; if(SUCCEEDED(a->TryGetWebMessageAsString(&m))&&m){ const std::wstring msg=m; CoTaskMemFree(m);
                    if(msg==L"ready"){ ready=true; sent.clear(); if(ctl) ctl->put_IsVisible(TRUE); }
                    if(onMsg) onMsg(h,msg); }
                return S_OK; }).Get(),&tok);
            Resize(h); view->NavigateToString(kPage); return S_OK; }).Get());
        return S_OK; }).Get());
}
inline void Post(const std::wstring& s){ if(ready&&view) view->PostWebMessageAsString(s.c_str()); }
inline void Send(int w,int h,COLORREF bg,COLORREF ac){
    if(!ready||!view) return;
    std::wstring j=L"{\"w\":"+N(w)+L",\"h\":"+N(h)+L",\"bg\":"+Col(bg)+L",\"ac\":"+Col(ac)+L",\"ops\":["+ops+L"]}";
    if(j==sent) return; sent=j; view->PostWebMessageAsString(j.c_str()); }
#else
inline void Post(const std::wstring&){} inline void Start(HWND){} inline void Stop(){} inline void Resize(HWND){} inline void Moved(){} inline void Send(int,int,COLORREF,COLORREF){}
#endif
}
