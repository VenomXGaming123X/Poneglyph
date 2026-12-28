#pragma once
// Web-drawn look for the main window (menu, game tabs, Settings). The real buttons stay underneath and do the work.
#include "overlay_web.hpp"
namespace appweb {
inline bool ready=false;
inline HWND host=nullptr;
inline std::wstring sent;
inline void (*onMsg)(const std::wstring&)=nullptr;
#ifdef PG_WEBVIEW2
inline Microsoft::WRL::ComPtr<ICoreWebView2Controller> ctl;
inline Microsoft::WRL::ComPtr<ICoreWebView2> view;
inline const wchar_t* kPage=LR"PG(<!doctype html><meta charset="utf-8"><style>
*{box-sizing:border-box;margin:0;padding:0}body{overflow:hidden;user-select:none;background:var(--bg);color:var(--tx);font-family:PG,'Segoe UI Variable Text','Segoe UI',sans-serif}
.a{position:absolute;overflow:hidden;white-space:nowrap;text-overflow:ellipsis;font-family:inherit;color:inherit;border:0;background:none;display:flex;align-items:center;transition:background .15s,border-color .15s}
button.a{cursor:pointer}button.a:disabled{cursor:default;opacity:.55}
.side{position:absolute;background:var(--side)}.card{position:absolute;border-radius:14px;background:#ffffff08;border:1px solid #ffffff12}
.nav{border-radius:9px;padding-left:18px;color:var(--dim)}.nav:hover{background:#ffffff0a;color:var(--tx)}.nav.s{background:color-mix(in srgb,var(--ac) 14%,transparent);color:var(--ac);font-weight:700}
.play,.pri{justify-content:center;border-radius:10px;background:var(--ac);color:var(--act);font-weight:700}.play:hover,.pri:hover{filter:brightness(1.07)}
.tab{justify-content:center;border-radius:20px;background:#ffffff08;color:var(--dim)}.tab.s{background:color-mix(in srgb,var(--ac) 18%,transparent);color:var(--tx)}
.dd,.btn,.tog{border-radius:9px;background:#00000030;border:1px solid #ffffff14;padding:0 14px}.btn{justify-content:center}.dd:hover,.btn:hover,.tog:hover{border-color:var(--ac)}
.dd{justify-content:space-between}.head{color:var(--ac);font-weight:700;font-size:.9em}
.tog{justify-content:space-between}.sw{flex:none;width:36px;height:20px;border-radius:10px;background:#ffffff26;position:relative;margin-left:10px}.sw:after{content:'';position:absolute;top:3px;left:3px;width:14px;height:14px;border-radius:7px;background:#e8e8ec;transition:left .15s}.on .sw{background:var(--ac)}.on .sw:after{left:19px;background:var(--act)}
.text{display:block;white-space:pre-wrap;overflow:auto;border-radius:14px;background:#ffffff06;border:1px solid #ffffff12;padding:14px 18px;line-height:1.55;color:var(--dim);user-select:text}
</style><body><div id="r"></div><script>
const R=document.getElementById('r'),P=m=>chrome.webview.postMessage(m);let keep=0;
chrome.webview.addEventListener('message',e=>{const m=e.data;
if(m[0]=='F'){const b=Uint8Array.from(atob(m.slice(1)),c=>c.charCodeAt(0));new FontFace('PG',b).load().then(f=>{document.fonts.add(f)});return}
const f=JSON.parse(m),d=devicePixelRatio,s=document.documentElement.style;for(const k in f.c)s.setProperty('--'+k,f.c[k]);document.body.style.fontSize=f.fs/d+'px';
const old=R.querySelector('.text');if(old)keep=old.scrollTop;R.textContent='';
const add=(tag,cls,x,y,w,h,t)=>{const n=document.createElement(tag);n.className=cls;n.style.cssText=`left:${(x-f.ox)/d}px;top:${(y-f.oy)/d}px;width:${w/d}px;height:${h/d}px`;if(t!==undefined)n.textContent=t;R.appendChild(n);return n};
add('div','side',0,f.oy,f.sw,f.h);
for(const c of f.cards)add('div','card',...c);
add('div','a',f.sw*.08,f.oy+f.sw*.04,f.sw*.9,f.sw*.15,'PONEGLYPH').style.cssText+=';font-weight:800;letter-spacing:2px;font-size:1.35em';
add('div','a head',f.sw*.09,f.oy+f.sw*.21,f.sw*.85,f.sw*.09,f.ver);
for(const[id,k,x,y,w,h,t,sel,dis]of f.items){
 if(k=='text'){const n=add('div','a text',x,y,w,h,t);n.scrollTop=keep;continue}
 if(k=='head'){add('div','a head',x,y,w,h,t);continue}
 const n=add('button','a '+k+(sel?(k=='tog'?' on':' s'):''),x,y,w,h);n.disabled=!!dis;n.onclick=()=>P('c '+id);
 const l=document.createElement('span');l.textContent=k=='play'?'\u25B6  '+t:t;l.style.cssText='overflow:hidden;text-overflow:ellipsis';n.appendChild(l);
 if(k=='dd'||k=='tog'){const q=document.createElement('span');if(k=='tog')q.className='sw';else q.textContent='\u2304';n.appendChild(q)}}
});
P('ready');
</script>)PG";
inline void Stop(){ ready=false; sent.clear(); view.Reset(); if(ctl){ ctl->Close(); ctl.Reset(); } if(host){ DestroyWindow(host); host=nullptr; } }
inline void Start(HWND parent){
    using Microsoft::WRL::Callback;
    wchar_t dir[MAX_PATH]={0}; if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,dir))) return;
    const std::wstring data=std::wstring(dir)+L"\\Poneglyph\\WebView2";
    host=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|WS_CLIPSIBLINGS,0,0,10,10,parent,nullptr,GetModuleHandleW(nullptr),nullptr); if(!host) return;
    CreateCoreWebView2EnvironmentWithOptions(nullptr,data.c_str(),nullptr,Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
      [](HRESULT hr,ICoreWebView2Environment* env)->HRESULT{
        if(FAILED(hr)||!env||!host) return S_OK;
        env->CreateCoreWebView2Controller(host,Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
          [](HRESULT hr2,ICoreWebView2Controller* c)->HRESULT{
            if(FAILED(hr2)||!c||!host) return S_OK;
            ctl=c; ctl->get_CoreWebView2(&view); if(!view) return S_OK;
            Microsoft::WRL::ComPtr<ICoreWebView2Settings> st; if(SUCCEEDED(view->get_Settings(&st))&&st){ st->put_AreDefaultContextMenusEnabled(FALSE); st->put_AreDevToolsEnabled(FALSE); st->put_IsStatusBarEnabled(FALSE); st->put_IsZoomControlEnabled(FALSE); }
            EventRegistrationToken tok{};
            view->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>(
              [](ICoreWebView2*,ICoreWebView2WebMessageReceivedEventArgs* a)->HRESULT{
                LPWSTR m=nullptr; if(SUCCEEDED(a->TryGetWebMessageAsString(&m))&&m){ const std::wstring msg=m; CoTaskMemFree(m); if(msg==L"ready") ready=true; if(onMsg) onMsg(msg); }
                return S_OK; }).Get(),&tok);
            view->NavigateToString(kPage); return S_OK; }).Get());
        return S_OK; }).Get());
}
inline void Place(int x,int y,int w,int h){ if(!host||!ctl) return; SetWindowPos(host,HWND_TOP,x,y,w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW); RECT r={0,0,w,h}; ctl->put_Bounds(r); }
inline void Post(const std::wstring& s){ if(ready&&view) view->PostWebMessageAsString(s.c_str()); }
#else
inline void Start(HWND){} inline void Stop(){} inline void Place(int,int,int,int){} inline void Post(const std::wstring&){}
#endif
}
