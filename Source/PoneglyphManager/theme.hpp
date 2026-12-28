// Poneglyph Manager - themes (approved design preview).  0 = Silver Chrome, 1 = Dark Purple Chrome, 2 = Elbaf Aurora.
// `frame` is the bright outline around the window; the SAME colours drive the title bar, its three buttons, tabs, menu and dropdowns.
// Elbaf Aurora is an original design (deep forest night, aurora mint, Norse-gold frame) and uses no official artwork.
#pragma once
#include <windows.h>
struct Theme {
    const wchar_t* name; COLORREF bg, sidebar, panelHi, panelLo, border, frame, text, dim, header, accent, accentText, hot, listAlt, ok, warn, danger;
};
static const int kThemeCount = 5;
static const Theme kThemes[kThemeCount]={
 { L"Silver Chrome", RGB(11,16,24), RGB(17,26,42), RGB(34,60,91), RGB(26,42,66), RGB(51,84,121), RGB(207,224,245), RGB(238,243,251), RGB(157,176,202), RGB(127,214,255), RGB(92,195,255), RGB(4,18,31), RGB(52,78,120), RGB(17,28,45), RGB(94,224,154), RGB(255,193,90), RGB(255,107,122) },
 { L"Dark Purple Chrome", RGB(13,8,32), RGB(21,12,48), RGB(55,33,115), RGB(38,22,79), RGB(91,56,159), RGB(199,160,255), RGB(246,240,255), RGB(187,167,230), RGB(121,184,255), RGB(181,124,255), RGB(24,6,50), RGB(100,64,170), RGB(27,15,50), RGB(98,226,154), RGB(255,203,102), RGB(255,107,138) },
 { L"Elbaf Aurora", RGB(6,17,13), RGB(10,27,21), RGB(44,69,45), RGB(27,49,34), RGB(78,107,70), RGB(224,184,104), RGB(244,239,225), RGB(166,189,175), RGB(111,230,196), RGB(240,185,74), RGB(37,24,0), RGB(44,96,72), RGB(18,35,25), RGB(111,230,160), RGB(255,207,112), RGB(255,122,107) },
  { L"Wano Night", RGB(12,10,20), RGB(20,14,34), RGB(65,27,43), RGB(43,20,34), RGB(117,47,62), RGB(232,196,120), RGB(248,238,226), RGB(190,168,172), RGB(255,150,160), RGB(214,58,72), RGB(255,244,236), RGB(110,40,58), RGB(28,15,29), RGB(120,214,160), RGB(240,185,74), RGB(255,92,92) },
  { L"Egghead Lab", RGB(6,14,24), RGB(10,24,38), RGB(24,69,90), RGB(16,47,66), RGB(40,116,144), RGB(150,236,255), RGB(232,248,255), RGB(140,176,190), RGB(120,255,200), RGB(60,224,255), RGB(2,22,30), RGB(30,84,110), RGB(11,26,39), RGB(110,240,170), RGB(255,214,90), RGB(255,110,120) } };
