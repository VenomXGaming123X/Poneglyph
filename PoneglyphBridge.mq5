//+------------------------------------------------------------------+
//| PoneglyphBridge.mq5 - carries out Poneglyph's trading orders      |
//| Poneglyph decides; this program only places and closes trades.    |
//| It enforces its own hard limits, even if Poneglyph stops.         |
//+------------------------------------------------------------------+
#property copyright "Poneglyph"
#property version   "2.03"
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
int g_slowMs = 0;                  // milliseconds the last heavy cycle took
uint g_appSeen = 0;                // when Poneglyph last sent its settings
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

// Text of closed candles, kept until a new candle appears. Building it again every second made the timer late.
string g_cId[], g_cStamp[], g_cText[];
int CacheSlot(const string id)
{
   int n = ArraySize(g_cId);
   for(int i = 0; i < n; i++) if(g_cId[i] == id) return i;
   ArrayResize(g_cId, n + 1); ArrayResize(g_cStamp, n + 1); ArrayResize(g_cText, n + 1);
   g_cId[n] = id; g_cStamp[n] = ""; g_cText[n] = "";
   return n;
}

string RateLines(const string head, const string sym, const ENUM_TIMEFRAMES tf, const int count, const int dg)
{
   int c = CacheSlot(head + sym);
   string stamp = (string)(long)iTime(sym, tf, 1) + "," + (string)Bars(sym, tf);
   if(g_cStamp[c] == stamp) return g_cText[c];
   MqlRates r[];
   ArraySetAsSeries(r, false);
   int got = CopyRates(sym, tf, 1, count, r);      // closed candles only, oldest first
   string s = "";
   for(int i = 0; i < got; i++)
      s += head + (string)(long)r[i].time + "|" + DoubleToString(r[i].open, dg) + "|" + DoubleToString(r[i].high, dg) + "|" + DoubleToString(r[i].low, dg) + "|" + DoubleToString(r[i].close, dg) + "|" + (string)r[i].tick_volume + "\n";
   g_cText[c] = s;
   g_cStamp[c] = (got > 0) ? stamp : "";
   return s;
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
         s += RateLines("XBARS|" + n + "|" + (string)key + "|", n, tf, InpBars, dg);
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
      s += "BARS|" + (string)key + "|" + (string)arr[i].t + "|" + D(arr[i].o, _Digits) + "|" + D(arr[i].h, _Digits) + "|" + D(arr[i].l, _Digits) + "|" + D(arr[i].c, _Digits) + "\n";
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
   if(g_dayHalt && g_dayLoss <= 0.0){ g_dayHalt = false; GlobalVariableSet("PGB_HALT", 0.0); }   // no limit: lift today's stop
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
   s += "EAVER=2.03\n";
   s += "SLOWMS=" + (string)g_slowMs + "\n";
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
   for(int k = 0; k < 7; k++) s += RateLines("BARS|" + (string)tfMin[k] + "|", _Symbol, tfs[k], InpBars, _Digits);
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
      string res = "ERR|unknown command";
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
         g_appSeen = GetTickCount();
         // CFG|maxLot|maxOpen|dailyLossPct|allowReal   (0 = no limit; a value below 0 keeps the current one)
         double v1 = StringToDouble(p[2]); double v2 = StringToDouble(p[3]); double v3 = StringToDouble(p[4]); double v4 = StringToDouble(p[5]);
         if(v1 >= 0.0){ g_maxLot = v1; GlobalVariableSet("PGB_MAXLOT", v1); }
         if(v2 >= 0.0){ g_maxOpen = (int)v2; GlobalVariableSet("PGB_MAXOPEN", v2); }
         if(v3 >= 0.0){ if(g_dayHalt && (v3 <= 0.0 || v3 > g_dayLoss)){ g_dayHalt = false; GlobalVariableSet("PGB_HALT", 0.0); }  g_dayLoss = v3; GlobalVariableSet("PGB_DAYLOSS", v3); }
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

bool g_histDirty = true;      // history.txt is rewritten after every closing deal and every ten minutes
uint g_histAt = 0;

// One closing deal as a CLS line. The deal must already be selected.
string DealLine(const ulong d)
{
   string dealSym = HistoryDealGetString(d, DEAL_SYMBOL);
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
   string line = "CLS|" + (string)d + "|" + why + "|" + D(profit, 2) + "|" + (string)when + "|" + (string)magic + "|" + cm + "|" + dealSym;
   return line;
}

// Every closed deal the terminal knows about (newest 3000), so Poneglyph can rebuild its records from MetaTrader 5.
void WriteHistory()
{
   if(!HistorySelect(0, TimeCurrent() + 86400)) return;
   ulong ids[];
   int n = 0;
   for(int i = HistoryDealsTotal() - 1; i >= 0 && n < 3000; i--)
   {
      ulong d = HistoryDealGetTicket(i);
      if(d == 0) continue;
      ENUM_DEAL_ENTRY en = (ENUM_DEAL_ENTRY)HistoryDealGetInteger(d, DEAL_ENTRY);
      if(en != DEAL_ENTRY_OUT && en != DEAL_ENTRY_OUT_BY) continue;
      ArrayResize(ids, n + 1, 3000);
      ids[n++] = d;
   }
   int h = FileOpen(Fx("history.tmp"), FILE_WRITE | FILE_TXT | FILE_ANSI | FILE_COMMON);
   if(h == INVALID_HANDLE) return;
   for(int i = n - 1; i >= 0; i--)
      if(HistoryDealSelect(ids[i])) FileWriteString(h, DealLine(ids[i]) + "\n");
   FileWriteString(h, "END\n");
   FileClose(h);
   FileMove(Fx("history.tmp"), FILE_COMMON, Fx("history.txt"), FILE_REWRITE | FILE_COMMON);
}

void OnTradeTransaction(const MqlTradeTransaction &trans, const MqlTradeRequest &request, const MqlTradeResult &result)
{
   if(trans.type != TRADE_TRANSACTION_DEAL_ADD) return;
   ulong d = trans.deal;
   if(!HistoryDealSelect(d)) return;
   ENUM_DEAL_ENTRY en = (ENUM_DEAL_ENTRY)HistoryDealGetInteger(d, DEAL_ENTRY);
   if(en != DEAL_ENTRY_OUT && en != DEAL_ENTRY_OUT_BY) return;
   string line = DealLine(d);
   g_histDirty = true;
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
      case 10005: case 10010: case 10015: case 10030: return 60;
      case 1: case 3: case 5: return 300;
      case 15: case 60: case 240: case 1440: return 1200;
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

// Price rounded to the broker's tick size, always to the side away from the current price.
double TickRound(const string sym, const bool buy, const double price)
{
   int dg = (int)SymbolInfoInteger(sym, SYMBOL_DIGITS);
   double ts = SymbolInfoDouble(sym, SYMBOL_TRADE_TICK_SIZE);
   if(ts <= 0.0) return NormalizeDouble(price, dg);
   double n = price / ts;
   return NormalizeDouble((buy ? MathFloor(n + 1e-7) : MathCeil(n - 1e-7)) * ts, dg);
}

// Smallest distance a stop may sit from the current price: the broker's stop or freeze level, never less than the spread.
double StopGap(const string sym)
{
   double lv = (double)MathMax(SymbolInfoInteger(sym, SYMBOL_TRADE_STOPS_LEVEL), SymbolInfoInteger(sym, SYMBOL_TRADE_FREEZE_LEVEL)) * SymbolInfoDouble(sym, SYMBOL_POINT);
   return MathMax(lv, SymbolInfoDouble(sym, SYMBOL_ASK) - SymbolInfoDouble(sym, SYMBOL_BID)) * 1.2;
}

string g_stopDetail = "";      // numbers behind the last refused stop, printed once per new refusal

// Step trailing stop, active from the start of every trade: at +1 step of profit the stop locks +1 step, at +2 steps +2 steps, and so on.
// The stop only moves toward the price. If the broker's minimum distance does not allow the exact level yet, it sits as close as allowed.
// Returns "" when there is nothing to do, "MOVED", or the broker's reason when the move was refused.
string StepTrail(const ulong t, const string sym, const bool buy, const double open, const double sl, const double tp, const double step, const double minGain)
{
   g_stopDetail = "";
   if(step <= 0.0) return "";
   string err = "";
   for(int attempt = 0; attempt < 2; attempt++)
   {
      double bid = SymbolInfoDouble(sym, SYMBOL_BID), ask = SymbolInfoDouble(sym, SYMBOL_ASK);
      double price = buy ? bid : ask;
      double d = buy ? price - open : open - price;
      if(d <= 0.0) return err;
      int n = (int)MathFloor(d / step + 1e-7);
      if(n < 1) return err;
      double gap = StopGap(sym);
      if(tp > 0.0 && (buy ? tp - bid : ask - tp) <= gap) return "";      // the take profit is about to be hit, the broker would refuse any change
      double off = MathMin((double)n * step, d - gap * (attempt + 1));   // the retry keeps twice the distance, for a fast market
      if(off <= 0.0) return err;
      double cand = TickRound(sym, buy, buy ? open + off : open - off);
      if(buy ? cand < open : cand > open) return err;
      if(buy){ if(sl > 0.0 && cand <= sl + minGain * step) return err; }
      else   { if(sl > 0.0 && cand >= sl - minGain * step) return err; }
      if(g_trade.PositionModify(t, cand, tp)){ g_stopDetail = ""; Print("PoneglyphBridge: trade ", t, " trailing stop moved to ", DoubleToString(cand, (int)SymbolInfoInteger(sym, SYMBOL_DIGITS)), " (locked +", DoubleToString((buy ? cand - open : open - cand) / PipSize(sym), 1), " pips)."); return "MOVED"; }
      uint rc = g_trade.ResultRetcode();
      if(rc == TRADE_RETCODE_NO_CHANGES) return "";
      int dg = (int)SymbolInfoInteger(sym, SYMBOL_DIGITS);
      err = "the broker refused the trailing step (" + (string)rc + " " + g_trade.ResultRetcodeDescription() + ")";
      g_stopDetail = sym + (buy ? " BUY" : " SELL") + " price " + DoubleToString(price, dg) + ", wanted stop " + DoubleToString(cand, dg) + ", old stop " + DoubleToString(sl, dg) + ", take profit " + DoubleToString(tp, dg) + ", minimum distance " + DoubleToString(gap, dg);
      if(rc != TRADE_RETCODE_INVALID_STOPS && rc != TRADE_RETCODE_INVALID_PRICE) break;
   }
   return err;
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
   double bid = SymbolInfoDouble(sym, SYMBOL_BID), ask = SymbolInfoDouble(sym, SYMBOL_ASK);
   double d = buy ? bid - open : open - ask;
   double spr = ask - bid;
   double minDist = StopGap(sym);
   double off = MathMax(0.5 * d, spr);
   if(off <= 0.0 || off > d - minDist) return "";
   double cand = TickRound(sym, buy, buy ? open + off : open - off);
   if(buy && cand <= open) return "";
   if(!buy && cand >= open) return "";
   if(g_trade.PositionModify(t, cand, tp)){ Print("PoneglyphBridge: holding time over, trade ", t, " keeps running with a profit locked at ", DoubleToString(cand, (int)SymbolInfoInteger(sym, SYMBOL_DIGITS)), "."); return "MOVED"; }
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
      long mg = PositionGetInteger(POSITION_MAGIC);
      bool hand = (mg == 0);                       // opened by hand: the trailing stop only, never a timed or forced close
      if(mg != InpMagic && !hand) continue;
      if(hand && (g_appSeen == 0 || GetTickCount() - g_appSeen > 300000)) continue;      // only while Poneglyph is running
      string cm = hand ? "" : PositionGetString(POSITION_COMMENT);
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
         if(profit >= 0.0)      // breakeven or better: the timer never closes a trade at a loss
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
            res = StepTrail(t, sym, buy, open, sl, tp, step, hand ? 0.99 : 0.1);
            if(res == "") res = moved;
         }
         state = running ? "RUN" : ((hold > 0 && g_hold && age < hold) ? "HOLD" : "TRAIL");
         if(state == "HOLD") nextS = hold - age;
      }
      if(res == "MOVED" || res == "CLOSED") NoteSet(t, "");
      else if(res != ""){ if(NoteGet(t) != res) Print("PoneglyphBridge: trailing stop of trade ", t, ": ", res, ". ", g_stopDetail); NoteSet(t, res); }
      else if(profit <= 0.0 || !g_trail) NoteSet(t, "");      // an old refusal no longer applies to a trade that is not in profit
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
   Print("PoneglyphBridge 2.03 started. Mode ", ModeName(), ", max lot ", g_maxLot, ", max open ", g_maxOpen, ", daily loss limit ", g_dayLoss, " % (0 = no limit)");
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
      s += RateLines("HTF|" + sym + "|" + (string)keys[k] + "|", sym, tfs[k], 160, dg);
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
   s += "SYMBOL=" + _Symbol + "\n";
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
   if(g_histDirty || GetTickCount() - g_histAt > 600000){ g_histDirty = false; g_histAt = GetTickCount(); WriteHistory(); }
   lastSlow = GetTickCount();
   uint t0 = GetTickCount();
   AddPrice((long)TimeCurrent(), SymbolInfoDouble(_Symbol, SYMBOL_BID));
   for(int q = 0; q < ArraySize(g_ext); q++) if(g_ext[q] != NULL) AddPriceX(g_ext[q], (long)TimeCurrent(), SymbolInfoDouble(g_ext[q].name, SYMBOL_BID));
   StyleCharts();
   WriteHtf();
   WriteState();
   g_slowMs = (int)(GetTickCount() - t0);
   WriteLive();   // the heavy work takes a while, so the fast file is refreshed right after it
}

void OnTick()
{
   AddPrice((long)TimeCurrent(), SymbolInfoDouble(_Symbol, SYMBOL_BID));
   CheckDay();
   ManageHold();
}
