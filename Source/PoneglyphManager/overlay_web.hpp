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
#lg{position:absolute;display:none;pointer-events:none}
#lg img{width:100%;height:100%;animation:bob 3.2s ease-in-out infinite,aura 2.4s ease-in-out infinite,zap 5s linear infinite}
#lg b{position:absolute;inset:-2px;animation:turn 2.6s linear infinite}#lg b:after{content:'';position:absolute;left:50%;top:0;width:3px;height:3px;border-radius:2px;background:#8ff0e8;box-shadow:0 0 6px 2px #8ff0e8}
#lg b+b{animation-duration:3.7s;animation-direction:reverse}#lg b+b:after{background:#ffd45a;box-shadow:0 0 6px 2px #ffd45a}
@keyframes turn{to{transform:rotate(360deg)}}@keyframes bob{50%{transform:translateY(-2px) scale(1.06)}}
@keyframes aura{0%,100%{filter:drop-shadow(0 0 2px #ffb84a)}50%{filter:drop-shadow(0 0 7px #ff6f7d)}}
@keyframes zap{0%,91%,95%,100%{opacity:1}92%,94%{opacity:.75}93%{opacity:1}}
</style><body><svg id="s"></svg><div id="lg"><img src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAIAAAACACAMAAAD04JH5AAABgFBMVEWiaVTdpZbWn2NeY2Osopvq0airjGaZWjiqcV7yaWiYYiprlZqviWjap47W2tStnmCwjHFgGQYiFx2hdVFaIh/HbVgkEA7pEB+urKyi3922nIk1N0RtPUIlEBJzYRTctsZiSTcuFhz//wA4SljxZFrmj3P4qaNZKijhlnj20mzgmmzqGCZcfIaed1jeoIj16rBMHhmFPUGUZDnjMU7//3+rx7Xwc2S0GRl3g3a7oIfXjzhZWVn/AP/0wabP5el/zdDsOEVdQzu0f7TfTD7SczgAAH8AAP8Af38A/wAA//9/P39+bGB//39///+QPzyELSu/P3+RVSi8gzyq/6rCIyn4Qj7MZpn/f//MmcwAAAAxFhlNJikzJi35+O7w59BwNjVIGRswHCNONDfNuK1pKSrJp4/////VxrJQRk769NOPR0fTtpSsV1Lq1rNKHCLZ1c1tRkhLOkSPVU+0mI5/f3/l2snLp6o3MjnOd2v5AAPq6uUsDRGIOjVwRjZxVk7WhXLYabu8AAAAgHRSTlP+8vz++fj2/hMTIP9hpf0ToA31Vfb/GRkD/6j+/mIK/vydAf9kXwyfmP8WUP+SYQxm/lESAv+QDv9p/gMBsAX/VKsFGP8CAQIBAQSXAgKh/gSx/wOCUQUCBQD+/v7+/v7+/v79/v0B/P7+/v3+/f79/v7++QL9/f7/Cf79//7+/UJmo40AABZZSURBVHja7VoHe9tWlkUH2KtEieqyZMlyi0ucNsnU7b0vCgEShSDB3otY/vqeC8rZjIusJDObb79Pz7IsyaTuebece97FY9RfeDH3AO4B3AO4B3AP4Ce8p/qLARj+wh6oVv/U2/8JISAQv0wIhjvqrIo/gFC9K4JhKvInAxB5NXv4D1X1dBh5qAzvBuBh+LKdanVn+PMB/H3k/Kwwi1w9fxh5VYj8zR0QnOJvNKVsvtn52QCqhbOW+OZxYfaqcB6JpH51y0tnbx0UFzumyRZFthhVX//8EDwemaJ4mTgrRADg4x6IVG9yVWFL369OXE3hh0rqZwCABx4/Pj9LJAqRV5Hq8LZCVVIpRP4rGJ7PTdOsE4KcmorMfqQHhjvfJ0+1+l3hDVt4OCsULn/z6ouZUp197F3RRDLJxoHjZasE6y36KJVMIforJZf+MR54uLFMECKF2Wz2WEzMqjupV4WzV4jB93WQ2d7O/C/kajTRmY+ehThGtHkfxlsteMCBU5S4U8xU7wbgFK+LxuNRVT1UT7+InJ0lxG/PIlfD4X++Oo+cXxauQgSZbzav3r7Jvp0MW0omnXQunuhg1+a8JDbqWKbvDKLE44oQf4/OmY9wPlJ4Pu8kopRV/yGKSL4vQgqMZCKFs0hheGP24OKC/h1mhqnUjprpzJPJzmhkwnrLYcWR2WiIrZbfcNLqQ+KkXE5V7gBgqGYSpTCHSmy0qkbfmOy/J3wxEScEOzsIQSFDZrcv7P1udz9/cOOCFDvvwJjfIfe3WJFlGy0RCEaNBodApZSM+np2hxAMqxkqIbhwZPpRNdVgTdHx4VAzoX63k0opX1xd4WWf5a3ufs+2e72efnJw9fxZwjd97FgEBsdhsYDAa9XFeqnl+H5CyXX8NAL1aQBVtQj7YqdDPJJRMyzbEum7TmcUf/ua7YOLbrdm27ph6IBQs48Z3xzBvpeOx+PSeMyOHbbFjgWPwmHWkYzJtD8fFTM7s08BUNT4CLk7Ks0bcKXPOqMkCwBJ3092/MRXz549x+Zta9+2azbMA4Jd69VqhlGTPDYOV0fT+AI4zuEEZ9yA7XqdUJidZHKUfpeWmQ84IE2VWyqNGvQuc5R0QgCOgOiao5bXt6x9a2nZtHVb12173zZsQJhMji+Av/q3qI/wN51xjxNjB1komqEfkshQT3mnDt4BcHgKABKKqFQH84JERGcwHntwKC3fd1pS2+735aWOZVk6stDW8c8EDlitVvv6Jh//AlWvRB6zz9Q4IWj4DaKleSfZQT387hYARFWHM7zJb7UaDd9zWg7COWDZ9cBzHEFadfuyLOt2X+L6BGG/L3L9HmXCSmJWPV2W/+Ukf3KA3/LNYaRwmQCdwW/1ludRLvh+p+MI7+gZ5o+9H83NomrU85DMnsfiY8zGo9vniS+u0hKz75LvGY6Tra4kMUyf2axVrcswUnfJfP213K3VepMsFeYskZgp8fRAGHhiY8A6COkcANhbqqCqxtPKUIkmfMc0AbqB5T09VKsPE7//7MK1rK5lBYwUAILUh3VZXiIRbBtfdm1Z4jimCzCoiVrPODkofBvJ5NJF4WiMNWAHpRZyygeAj3pgiOz7Sn2uFkejUr3Beihj0UvnniOn/jFYBJZlubqr9zlJ7iIES6vbJUD7wb7eWzHcI2nVox+jKIze3l7PuEh8EXan4lgoHiGOo7rnwP75O1zI/CD+ysinHErM53WT9VguFz+nF9Pmmy+QcWXX1fW23mW+lttuk2GaAT4F8EvbYhhbX0p8z6igIIABBLXfvQ6zQY1GkYpjwa+P4FXpcDj7CIAdNTcqqpkim5yX6i2uwR2GjHOhg24DS29biwU8YFnkenkZyMFiax0ETVdfwA8BqoFCseoZvckexQBv69XAkbSl79QcO/DrpY4nbVeVW3gAzaqIfmaW6iLHKaqivL7Y36eqd3ULu7eCBWWgHDS3ptNpc7pmLNdyg/VWYAX9oAs2WEmSxFMa2iFD1GohhOHhTsZjAWDuSLfrgaeK0il1fHRx30ur6B0HQR+c)PG"
LR"PG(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)PG"
LR"PG(nfTtbDZ7XKGBUAX0y+/VQgCSRB7Qe3at262dqMp3arpRquOc5o1vfWg1VKODr5Qx6KJBz7xbYvi4rWQuAUA3oM/JA2jNbQupp7XbJAjg5mw4kao8EfYqoKSsJOwJfAUIdJhfSYMitpxDWolwQXIs3coDh2oqnYpTD2iIIhKhVS/RnMILhw+GZeW/lstbTZCT/AhyvU0jtK6d1bLXQIBWjKNSLQYAyASExO51VwJtwM9d4phvtkqjUccp3v7YrqpmUmrcGw9otIyTPT21w799Xc+XsygInNChj7Bk1KIWykIIsiwdTWoxkmf8rkEAahVDt2srn/xXNz1RFOtiq97qOE78E1OyiKq+VjPxwcCjJ+9ig1CUTCbkgcV6yrFbf5A3rKBTBHTDpXkcTcTgdGwbYggAujV6ntr1w6d/dREATL9B84bxOHoLEf3gcP7U8xx68t6gp8+myR7k2+6Cm+a5LRdbL7e1EAAIQXfDgWS7rJUrUAlUfJJkHNf0Xu9ECh9AtwhA+OBuzI6P4u/dZ2E+dDCOCoNOyYf/aU5DlyASL+XmmnPzdEax7fI19qzTCDVsVXQ8b7dvpKFhMNJerbaXPbiiywtwn8jBPnbveOOj9Pv3aZgPXcCJohfSU9v6ZuEr0WSZvKX/QW7r7XJ+uVoty9eGvrF/MyHJXlPqGxVG6vGTg201Af83sH/kM8yjDUXT8Q/oYuaDA5Li0cDHgdwMr6Eghcx5qXWuXqAGNc2WRiXRkxjQoL6ZzdF0ZkOXkCAGv6rAfPXwEtBFr0EYfLM+Zt6OKe5ygaEaHRyNx46HDobibYVPGsxEKrOduWDQVp1V+RqJWC7DHa4RJmG5vZlMwgcnbzt7A+/De0sindWPBPW/1WL8TiEIH+EWnSNn7AmO72ATVBE0o+hQTfpMVkMGUo8gAFoIgJwA81nQ0jY2mkihs9KDlzrdZPHngoDwD59KO9XZ3QYUdOHkq/TAGQuCR0vwO4gCDT0cgddoCIgWWXbhBneThAgBakDLZg/oCluRTf0lCwaA+6CCfAiiIxqT537EiCa8JRMfHx2RmJRSytOB44tQNIN0VD0gD5TDLn0DgJwB+WmQ+epm5L5NROJDiZEeE46SafW/fuRVLkXZUaOXUKZCmm7zSM5RMnlEX8PCgdaGTGi3y2EIrq/DcLS1k5u7TEo0ek55k4RpFL8wPmLTkFfqNz/2LhmR5uEh3X9JKdFculiki0WnNHHaPinfHBHcMANgX6OHtBk1kxBH5oimWp0OAAye5iSWTb/8ibfphkr17XWqt+n59mtAcKFWQwA0qiXvb9OQ16TpWLgcSOuX9Oz68LZLmJ+6zHZ6c5o8PUzt7CjfQ4FbDrLtPBiaIqCR+QwdKBx/INGCDMbJapyO7pAbq8qf4V4xHH5Qzudp+9cn4SBwR007cHkU66VEB6tEmPanyuGf72LzyXX2+vpk+2bEnebib2+2HQLF9p2uv/4cAOF1ru1NQOhQRYeaoXI4Oz3duPxh6s9+tTvzg2S5wqFD+Z7ohsPh7P/4bnn06ifdvP5TXm6fqb8wAPUewD2AewD3AO4B3AO4B3AP4B7APYB7AP8vAfwPgofz3FYdHjkAAAAASUVORK5CYII="><b></b><b></b></div><script>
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
  o+=`<circle cx="${x}" cy="${y}" r="${r}" fill="${c}" fill-opacity=".10" stroke="#ffffff" stroke-opacity=".)PG"
LR"PG(12" stroke-width="4"/>`;if(n){o+=ring('#3ebe8e',u,0,4)+ring('#e26a74',100-u,u,4)}
  if(busy)o+=`<g style="transform-origin:${x}px ${y}px;animation:sp 1.6s linear infinite;animation-delay:-${Math.round(performance.now()%1600)}ms"><circle cx="${x}" cy="${y}" r="${r*1.28}" pathLength="100" fill="none" stroke="${c}" stroke-width="2.5" stroke-linecap="round" stroke-dasharray="22 78"/></g>`;
  const q=r*.42;o+=dir?`<path d="M${x-q} ${y+dir*q*.6}L${x} ${y-dir*q*.7}L${x+q} ${y+dir*q*.6}Z" fill="${c}"/>`:`<circle cx="${x}" cy="${y}" r="${r*.2}" fill="${c}"/>`}
 else if(k=='a'){const[,path,l,p]=a;o+=`<path d="${path}" fill="none" stroke="${l}" stroke-width="${p}" stroke-linecap="round" ${glow(l)}/>`}
 else{const[,x,y,w,h,c,sz,wt,face,m,t]=a;if(w<=0||h<=0)continue;const wrap=m&16;
  o+=`<foreignObject x="${x}" y="${y}" width="${w}" height="${h}"><div class="t" xmlns="http://www.w3.org/1999/xhtml" style="color:${c};font:${wt} ${sz}px PG,'${face}','Segoe UI',sans-serif;justify-content:${m&1?'center':m&2?'flex-end':'flex-start'};align-items:${m&4?'center':m&8?'flex-end':'flex-start'};${wrap?'white-space:pre-wrap;':''}${sz>16?'text-shadow:0 0 10px '+c:''}"><span style="${m&32768?'text-overflow:ellipsis':'flex:none;overflow:visible'}">${esc(t)}</span></div></foreignObject>`}}
s.innerHTML=o;
const badge=f.ops.find(a=>a[0]=='t'&&a[a.length-1]=='PG'),L=document.getElementById('lg');
if(badge){const[,x,y,w,hh]=badge,z=Math.max(w,hh)*1.45;L.style.display='block';L.style.width=L.style.height=z/d+'px';L.style.left=(x+w/2-z/2)/d+'px';L.style.top=(y+hh/2-z/2)/d+'px';
for(const n of s.querySelectorAll('foreignObject,rect')){if(Math.abs(n.x.baseVal.value-x)<2&&Math.abs(n.y.baseVal.value-y)<2&&Math.abs(n.width.baseVal.value-w)<3)n.style.display='none'}}
else L.style.display='none';});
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
