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
 { L"Silver Chrome", RGB(11,16,24), RGB(17,26,42), RGB(34,60,91), RGB(26,42,66), RGB(51,84,121), RGB(191,202,216), RGB(224,227,233), RGB(157,176,202), RGB(143,202,230), RGB(118,182,219), RGB(4,18,31), RGB(60,79,110), RGB(17,28,45), RGB(114,202,154), RGB(235,192,121), RGB(235,132,143) },
 { L"Dark Purple Chrome", RGB(13,8,32), RGB(21,12,48), RGB(55,33,115), RGB(38,22,79), RGB(91,56,159), RGB(187,162,224), RGB(230,226,237), RGB(187,167,230), RGB(139,182,230), RGB(173,138,219), RGB(24,6,50), RGB(105,78,156), RGB(27,15,50), RGB(117,203,155), RGB(235,199,129), RGB(235,132,154) },
 { L"Elbaf Aurora", RGB(6,17,13), RGB(10,27,21), RGB(44,69,45), RGB(27,49,34), RGB(78,107,70), RGB(197,171,118), RGB(227,223,213), RGB(166,189,175), RGB(127,207,184), RGB(206,172,104), RGB(37,24,0), RGB(50,88,71), RGB(18,35,25), RGB(127,207,160), RGB(235,201,136), RGB(235,143,132) },
  { L"Wano Night", RGB(12,10,20), RGB(20,14,34), RGB(65,27,43), RGB(43,20,34), RGB(117,47,62), RGB(204,180,130), RGB(231,223,214), RGB(190,168,172), RGB(230,159,165), RGB(184,87,96), RGB(255,244,236), RGB(101,50,63), RGB(28,15,29), RGB(129,193,156), RGB(221,183,106), RGB(235,122,122) },
  { L"Egghead Lab", RGB(6,14,24), RGB(10,24,38), RGB(24,69,90), RGB(16,47,66), RGB(40,116,144), RGB(155,212,224), RGB(220,232,237), RGB(140,176,190), RGB(138,230,192), RGB(99,200,219), RGB(2,22,30), RGB(42,82,101), RGB(11,26,39), RGB(128,216,169), RGB(235,206,121), RGB(235,135,141) } };
