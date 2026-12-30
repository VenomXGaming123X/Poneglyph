#pragma once
// Plain-language help for every control of the Trading bot. Hover to read it; right-click to keep it open.
// Display only: nothing here presses a button or changes a setting.
#include <windows.h>
#include <commctrl.h>
#include <string>

namespace thelp {
struct Item{ const wchar_t* key; const wchar_t* what; const wchar_t* how; const wchar_t* when; const wchar_t* why; };
// key = start of the text shown on the control
inline const Item kItems[]={
{L"START BOT",L"Lets the bot open trades.",L"Switches from watch only to trading. If MetaTrader 5 is not connected it first tries to fix the connection.",L"After the bridge is connected and your risk settings are checked.",L"Until you press it, the bot only shows what it would do."},
{L"STOP BOT",L"Stops the bot opening trades.",L"Returns to watch only. Open trades STAY OPEN with their stop loss.",L"When you want no new trades but keep the current ones.",L"It is the gentle way to stop."},
{L"PAUSE",L"Holds back new trades for a while.",L"Press again to resume. Open trades are not closed.",L"Before stepping away, or when the market looks odd.",L"Quick to undo, and your settings stay as they are."},
{L"RESUME",L"Lets the bot trade again after a pause.",L"Removes the pause.",L"After a pause or a Close All.",L"Close All pauses the bot on purpose."},
{L"CLOSE ALL BOT TRADES",L"Closes the trades the bot opened.",L"Sends the close order at once, WITHOUT asking first, then pauses the bot.",L"When you want the bot out of the market now.",L"Results, good or bad, become final."},
{L"CLOSE EVERYTHING",L"Closes EVERY open trade on the account, including ones you opened yourself.",L"Asks you to confirm, then pauses the bot.",L"Emergencies only.",L"It cannot be undone."},
{L"CLOSE PROFITABLE POSITIONS",L"Closes the bot's own trades that are in profit right now.",L"Acts at once, without asking. Trades you opened yourself are left open. The bot is not paused.",L"To take the bot's gains.",L"Losing trades stay open. The final amount can differ a little from what you saw."},
{L"CLOSE SELECTED",L"Closes only the trades you picked in the list.",L"Click a trade first; hold Ctrl or Shift to pick several.",L"When only some trades should end.",L"The others keep running."},
{L"CLOSE ALL IN PROFITS",L"Closes every trade that is in profit right now, INCLUDING trades you opened yourself.",L"Sends the close orders at once, without asking first.",L"To take the gains on the whole account.",L"Losing trades stay open. The final amount can differ a little from what you saw."},
{L"Scan Indicators",L"Shows what the switched-on indicators say.",L"Lists every allowed symbol on each active timeframe.",L"To understand why the bot is or is not interested.",L"It is a check only; no order is placed."},
{L"Scan Signals",L"Shows current buy or sell setups.",L"Checks every allowed symbol on each active timeframe.",L"Before trading, or to see what is lining up.",L"It is a check only; no order is placed."},
{L"Scan Markets",L"Compares the allowed symbols side by side.",L"Counts how many readings point up or down for each one.",L"To see which markets are moving.",L"It is a check only; no order is placed."},
{L"Scan Candles",L"Replays recent candles to see how setups would have done.",L"From the start of yesterday's session until now; each setup is judged 4 candles later.",L"After changing indicators or timeframes.",L"Past results do not promise future ones."},
{L"Bot trading",L"Chooses who has the last word.",L"Automatic: the bot trades by itself. Manual: each trade waits for your Execute.",L"Use Manual while you are still learning how it behaves.",L"You stay in control."},
{L"Overlay window",L"Shows or hides the small floating window.",L"It sits on top of MetaTrader 5 and does not take the keyboard.",L"While watching the chart.",L"You see the bot's state without opening this panel."},
{L"CHECK NOW",L"Looks for a setup right now.",L"Reads the current candles.",L"Any time you want a fresh opinion.",L"No order is placed."},
{L"Indicators that must agree",L"How many indicators must point the same way before a trade.",L"Higher means fewer trades; lower means more.",L"Raise it if the bot trades too eagerly.",L"Agreement filters out weak setups, but cannot remove losses."},
{L"Stop loss distance",L"How far price may move against a trade before it closes.",L"Set in pips (Gold 0.10, JPY pairs 0.01, forex 0.0001, BTC 10.00, ETH 1.00). No limit means no stop.",L"Set it before starting the bot.",L"It limits a single loss. Choosing No limit is very risky."},
{L"Take profit distance",L"How far in your favour before the trade closes with a gain.",L"Set in pips, the same way as the stop loss.",L"Set it before starting the bot.",L"It locks in gains automatically."},
{L"Lot size",L"Chooses how the trade size is decided.",L"Either worked out from Risk per trade, or always the Fixed lot.",L"Set it before starting the bot.",L"Trade size decides how much you can win or lose."},
{L"Risk per trade",L"Share of your equity put at risk on one trade.",L"The lot is calculated from this and the stop distance.",L"Used when Lot size follows risk.",L"Small values survive losing streaks better."},
{L"Fixed lot",L"The same trade size every time.",L"Used when Lot size is set to fixed.",L"When you want a predictable size.",L"It does not shrink when your balance falls."},
{L"Smallest lot",L"Lowest trade size allowed.",L"The calculated size is raised to at least this.",L"If your broker or plan needs a minimum.",L"A high minimum can risk more than you meant."},
{L"Biggest lot",L"Highest trade size allowed.",L"The calculated size is cut down to this.",L"Always sensible as a ceiling.",L"Protects against an oversized order."},
{L"Most open trades",L"How many trades may be open at once.",L"No new trade is taken at the limit.",L"Lower it on small accounts.",L"Many open trades add up to more total risk."},
{L"Most trades per day",L"Daily ceiling on new trades.",L"Counts from the start of the trading day.",L"To stop over-trading.",L"More trades also means more spread paid."},
{L"Daily loss limit",L"Stops NEW trades after equity falls this much in a day.",L"Measured as a percentage from where the day started, open trades included. Open trades are NOT closed.",L"Set it before starting the bot.",L"It stops a bad day from growing through new trades."},
{L"Losses in a row",L"Makes the bot rest after several losses.",L"After this many, it waits for the Rest time.",L"Choppy markets.",L"It breaks a losing streak before it grows."},
{L"Rest time",L"How long the bot waits after the losses above.",L"No new trades during the rest.",L"Works together with Losses in a row.",L"Gives the market time to change."},
{L"Biggest spread",L"Skips a trade when the spread is above this.",L"The spread is the gap between buy and sell price.",L"Thin markets and news times.",L"A wide spread is a cost paid on entry."},
{L"Spread limit vs stop",L"Skips a trade when the spread is large compared with the stop.",L"Compares the two before entry.",L"Short, tight trades especially.",L"Otherwise the spread eats much of the trade."},
{L"Trade from hour",L"First hour of the day the bot may open trades.",L"Works with Trade until hour.",L"To trade only your preferred session.",L"Quiet hours behave differently."},
{L"Trade until hour",L"Last hour of the day the bot may open trades.",L"Open trades are not closed by this.",L"To stop before quiet or risky hours.",L"Works with Trade from hour."},
{L"Stay out before big news",L"How long before major news to stop entering.",L"Uses the news calendar the bot reads.",L"Keep it on around important releases.",L"Prices can jump sharply."},
{L"Stay out after big news",L"How long after major news to keep waiting.",L"Works with the setting before news.",L"Keep it on around important releases.",L"Gives the price time to settle."},
{L"Stay out around big news",L"Turns the news block on or off.",L"Uses the two waiting times.",L"Recommended on.",L"News moves can jump past a stop."},
{L"Let the news hold back",L"Lets news mood block a gold trade.",L"Headlines that point against the setup can hold it back.",L"When trading gold.",L"It only holds trades back; it never starts one."},
{L"Read news from the internet",L"Allows the bot to fetch headlines.",L"Needs an internet connection.",L"If you use the news settings.",L"Without it the news is not updated."},
{L"Read the news now",L"Fetches fresh headlines immediately.",L"One update on request.",L"Before starting the bot.",L"So it is not working from old news."},
{L"Refresh",L"Reloads the journal shown here.",L"Reads the latest records.",L"After trades close.",L"To see current numbers."},
{L"Open the journal folder",L"Opens the folder with the trade records.",L"Opens in File Explorer.",L"To check or back up your history.",L"The records stay on your PC."},
{L"Train the bot now",L"Re-ranks indicators for each symbol.",L"Uses recent candles and your journal.",L"After a day of new data.",L"It changes which indicators count more; it cannot promise profit."},
{L"Auto-training",L"Lets the bot adapt its indicators to each symbol by itself.",L"Off: every switched-on indicator votes on every symbol.",L"On once it has enough history.",L"Markets differ from each other."},
{L"Journal view",L"Chooses what this tab shows.",L"Leaderboard and history, or the training view.",L"Any time.",L"It only changes the view."},
{L"Study now",L"Trains, then asks the Local AI for advice on the ranking.",L"Local AI must be running, otherwise its advice is skipped.",L"Occasionally, after training data builds up.",L"Advice only; it never starts a trade."},
{L"Send to the Trading Brain",L"Saves the indicator ranking as a lesson.",L"Stored on your PC.",L"After training.",L"Keeps what was learned."},
{L"Check the LuxAlgo library",L"Reads a public web page listing indicator names.",L"Asks first; nothing about you or your trades is sent.",L"If you want to see what else exists.",L"It only lists names."},
{L"Set up the bridge",L"Installs and compiles the link to MetaTrader 5.",L"Run it once, and again after updates.",L"First setup, or when the version is old.",L"Without the bridge the bot cannot see or trade."},
{L"Open the MetaTrader data folder",L"Opens MetaTrader's files.",L"Opens in File Explorer.",L"For manual checks.",L"Useful when setup needs help."},
{L"Check the connection",L"Tests whether MetaTrader 5 is answering.",L"Offers a fix if it is not.",L"When nothing updates.",L"It finds the problem without trading."},
{L"Symbols the bot may trade",L"Your list of allowed markets.",L"Pick from the symbols MetaTrader 5 sends.",L"Before starting the bot.",L"Markets not on the list are ignored."},
{L"Holding time rule",L"Delays trailing on fast timeframes.",L"The trailing stop waits for that timeframe's holding time. Stop loss and take profit stay in place.",L"On for very short trades.",L"Avoids being shaken out too early."},
{L"Smart trailing stop",L"Moves the stop along once a trade is in profit.",L"Steps +3 pips on 5, 10 and 15 second candles, +5 pips on the rest.",L"Usually on.",L"Protects gains. Off: trades end only at stop loss or take profit."},
{L"Let winners run",L"What happens to a winner after the holding time.",L"On: it keeps running with some profit locked. Off: it closes at once.",L"On for trending markets.",L"Trades a sure small gain for a chance of more."},
{L"Majority rule",L"Trades when most indicators with an opinion agree (at least 8 of them).",L"Choose off, 65, 70 or 75 percent.",L"When the bot waits too long on a clear move.",L"More trades. The majority passes the quality filters, but not your risk limits, the news block, or a 4 hour, daily or weekly level close ahead."},
{L"Trades per timeframe and symbol",L"The most bot trades open at once for one symbol from one timeframe.",L"Choose 1 to 5. Most open trades on the Risk tab still applies.",L"To let the bot add trades while one is running.",L"More trades means more money at risk at the same time."},
{L"Gold strict mode",L"Asks for stronger agreement before a gold trade.",L"Choose off or the agreement level.",L"When gold entries feel too loose.",L"Fewer but stricter gold trades."},
{L"Volume surge protection",L"Blocks short scalping entries during a one-way rush.",L"Watches for unusual volume.",L"Usually on.",L"Avoids jumping in front of a strong move."},
{L"Math layer",L"Adds a market-type and expected-value check.",L"Weighs indicators by market type and blocks setups with poor measured odds.",L"Usually on.",L"An extra filter, not a guarantee."},
{L"Quality filters",L"Extra conditions before entry.",L"Market type, higher timeframe, and one trade per symbol.",L"Usually on.",L"Fewer, cleaner trades."},
{L"Remember",L"Keeps a list of your MT5 accounts.",L"Login and server only, never the password. You can forget them all here.",L"If you switch accounts.",L"Saves retyping."},
{L"Focus on the bot",L"Pauses other Poneglyph work while trading.",L"Gives the bot the attention.",L"On busy or slow PCs.",L"Smoother updates."},
{L"Keep the main",L"Keeps the main Poneglyph window minimised while trading.",L"Only the Trading windows stay up.",L"When you want a clean screen.",L"Less clutter."},
{L"Overlay size",L"Full window or small pill.",L"Changes only how the overlay looks.",L"When the chart needs room.",L"The bot works the same either way."},
{L"Overlay see-through",L"How transparent the overlay is.",L"100, 85 or 65 percent.",L"To see the chart behind it.",L"Looks only."},
{L"Overlay on top",L"Keeps the overlay above MetaTrader 5.",L"Pinned or not pinned.",L"Pin it while watching charts.",L"So it does not get buried."},
{L"Dashboard",L"Overview: connection, account, market brief and the bot's last decision.",L"Click to open.",L"Start here.",L"It answers why the bot is or is not trading."},
{L"Trades",L"Open trades and the buttons to close them.",L"Click to open.",L"To manage positions.",L"One place for every open trade."},
{L"Timeframes",L"Which candle lengths the bot watches.",L"Click to open.",L"Before starting.",L"Short ones trade more often."},
{L"Strategy",L"Indicators, agreement, stop and target.",L"Click to open.",L"Before starting.",L"It defines what counts as a setup."},
{L"Risk",L"Trade size and safety limits.",L"Click to open.",L"Check it first.",L"It controls how much can be lost."},
{L"News",L"News blocking and reading.",L"Click to open.",L"Around important releases.",L"News can move prices fast."},
{L"Journal",L"History, rankings and training.",L"Click to open.",L"After trading.",L"To learn what worked."},
{L"Setup",L"Connecting MetaTrader 5 and overlay options.",L"Click to open.",L"First time.",L"The bot needs the bridge."},
{L"EXECUTE",L"Places the waiting trade.",L"Only in Manual mode.",L"After you have checked the setup.",L"Real money is used on a real account."},
{L"SKIP",L"Drops the waiting setup.",L"No order is placed.",L"When you do not like it.",L"The bot keeps watching."},
};
inline std::wstring Make(const std::wstring& label,const Item& i){ return label+L"\n\nWhat it does: "+i.what+L"\nHow it works: "+i.how+L"\nWhen to use it: "+i.when+L"\nWhy it matters: "+i.why; }
// kind: 0 = ordinary control, 1 = indicator switch, 2 = timeframe switch
inline std::wstring Text(const std::wstring& label,int kind){
    if(label.empty()) return L"";
    if(kind==1) return label+L"\n\nWhat it does: switches this indicator on or off.\nHow it works: only switched-on indicators vote on a setup.\nWhen to use it: keep the ones you want the bot to listen to.\nWhy it matters: it changes which setups appear. More indicators is not always better.";
    if(kind==2) return label+L"\n\nWhat it does: switches this candle length on or off.\nHow it works: the bot looks for setups on every switched-on timeframe.\nWhen to use it: short ones for quick trades, long ones for slower trades.\nWhy it matters: short timeframes trade more often and pay the spread more often.";
    const Item* best=nullptr; size_t len=0;
    for(const Item& i:kItems){ const size_t n=wcslen(i.key); if(n>len&&label.size()>=n&&_wcsnicmp(label.c_str(),i.key,n)==0){ best=&i; len=n; } }
    return best?Make(label,*best):std::wstring();
}
inline std::wstring Label(HWND c){ wchar_t b[200]={0}; GetWindowTextW(c,b,199); return b; }
inline std::wstring ForControl(HWND c,int indBase,int indCount,int tfBase,int tfCount){ const int id=GetDlgCtrlID(c); return Text(Label(c),(id>=indBase&&id<indBase+indCount)?1:(id>=tfBase&&id<tfBase+tfCount)?2:0); }
inline void Show(HWND owner,const std::wstring& t){ if(!t.empty()) MessageBoxW(owner,t.c_str(),L"Poneglyph BOT - help",MB_OK|MB_ICONINFORMATION|MB_TOPMOST); }

inline HWND tip=nullptr; inline std::wstring shown;
inline void Attach(HWND panel){
    tip=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,panel,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!tip) return;
    SendMessageW(tip,TTM_SETMAXTIPWIDTH,0,440); SendMessageW(tip,TTM_SETDELAYTIME,TTDT_INITIAL,600); SendMessageW(tip,TTM_SETDELAYTIME,TTDT_AUTOPOP,1000);
    EnumChildWindows(panel,[](HWND c,LPARAM p)->BOOL{ TOOLINFOW ti{}; ti.cbSize=TTTOOLINFOW_V2_SIZE; ti.uFlags=TTF_IDISHWND|TTF_SUBCLASS; ti.hwnd=(HWND)p; ti.uId=(UINT_PTR)c; ti.lpszText=LPSTR_TEXTCALLBACKW; SendMessageW(tip,TTM_ADDTOOLW,0,(LPARAM)&ti); return TRUE; },(LPARAM)panel);
}
inline bool Notify(NMHDR* n,int indBase,int indCount,int tfBase,int tfCount){
    if(!tip||n->hwndFrom!=tip||n->code!=TTN_GETDISPINFOW) return false;
    NMTTDISPINFOW* d=(NMTTDISPINFOW*)n; const std::wstring t=ForControl((HWND)n->idFrom,indBase,indCount,tfBase,tfCount);
    shown=t.empty()?std::wstring():t+L"\n\n(Right-click to keep this open.)"; d->lpszText=shown.empty()?nullptr:const_cast<wchar_t*>(shown.c_str()); return true;
}
}
