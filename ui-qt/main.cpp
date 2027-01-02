// Poneglyph's Trading view in Qt, embedded inside the Poneglyph window. It mirrors every control of the
// Trading panel (which stays hidden) and presses the real ones. It contains no trading logic.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <QDateTime>
#include <QFileInfo>
#include <QSet>
#include <QHash>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QMap>
#include <QMutex>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QWindow>
#include <QThread>
#include <QElapsedTimer>
#include <atomic>
#include <algorithm>
#include <vector>
#include <windows.h>
#include <commctrl.h>

static HWND g_host=nullptr;
static std::atomic<bool> g_slow{false};   // a read timed out: Poneglyph is busy (background thread only)
static QString text(HWND h){ static wchar_t b[262144]; DWORD_PTR n=0; b[0]=0; if(!SendMessageTimeoutW(h,WM_GETTEXT,262143,(LPARAM)b,SMTO_ABORTIFHUNG,300,&n)){ g_slow=true; return {}; } return QString::fromWCharArray(b,int(n)); }
static LRESULT ask(HWND h,UINT m,WPARAM w,LPARAM l){ DWORD_PTR r=0; if(!SendMessageTimeoutW(h,m,w,l,SMTO_ABORTIFHUNG,300,&r)) g_slow=true; return (LRESULT)r; }
// List rows live in Poneglyph's memory, so a small buffer is borrowed there to read them.
// The borrowed buffer is NEVER freed while Poneglyph runs: a message that timed out is still answered later,
// and answering into freed memory crashes Poneglyph. Slot 0 is the reader thread, slot 1 the screen thread.
struct Remote {
    BYTE* m=nullptr; HANDLE p=nullptr;
    Remote(HWND h,int slot){ static HANDLE proc[2]={}; static BYTE* base[2]={}; static DWORD owner[2]={}; DWORD pid=0; GetWindowThreadProcessId(h,&pid); if(!pid) return;
        if(pid!=owner[slot]){ if(proc[slot]) CloseHandle(proc[slot]); base[slot]=nullptr; owner[slot]=pid; proc[slot]=OpenProcess(PROCESS_VM_OPERATION|PROCESS_VM_READ|PROCESS_VM_WRITE,FALSE,pid); if(proc[slot]) base[slot]=(BYTE*)VirtualAllocEx(proc[slot],nullptr,8192,MEM_COMMIT,PAGE_READWRITE); }
        p=proc[slot]; m=base[slot]; }
    void put(const void* d,size_t n,size_t off){ WriteProcessMemory(p,m+off,d,n,nullptr); }
    void get(size_t off,void* d,size_t n){ ReadProcessMemory(p,m+off,d,n,nullptr); }
    QString str(size_t off){ wchar_t b[256]={0}; get(off,b,510); return QString::fromWCharArray(b); }
};
static QVariantMap table(HWND lv){
    QVariantMap t; QVariantList head,rows; Remote r(lv,0); if(!r.m) return t;
    const int cols=(int)ask((HWND)ask(lv,LVM_GETHEADER,0,0),HDM_GETITEMCOUNT,0,0), n=std::min<int>((int)ask(lv,LVM_GETITEMCOUNT,0,0),500);
    for(int c=0;c<cols;c++){ LVCOLUMNW col{}; col.mask=LVCF_TEXT; col.pszText=(LPWSTR)(r.m+3072); col.cchTextMax=255; r.put(&col,sizeof col,2048); ask(lv,LVM_GETCOLUMNW,c,(LPARAM)(r.m+2048)); if(g_slow) return t; head<<r.str(3072); }
    for(int i=0;i<n;i++){ QStringList cells; for(int c=0;c<cols;c++){ LVITEMW it{}; it.iSubItem=c; it.pszText=(LPWSTR)(r.m+1024); it.cchTextMax=255; r.put(&it,sizeof it,0); ask(lv,LVM_GETITEMTEXTW,i,(LPARAM)r.m); if(g_slow) return t; cells<<r.str(1024); }
        rows<<QVariantMap{{"cells",cells},{"selected",(ask(lv,LVM_GETITEMSTATE,i,LVIS_SELECTED)&LVIS_SELECTED)!=0}}; }
    t["head"]=head; t["rows"]=rows; return t;
}

static QByteArray readShared(const QString& path){
    const HANDLE h=CreateFileW((LPCWSTR)QDir::toNativeSeparators(path).utf16(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE) return {};
    QByteArray all; char buf[65536]; DWORD n=0; while(ReadFile(h,buf,sizeof buf,&n,nullptr)&&n) all.append(buf,int(n)); CloseHandle(h); return all; }

class Bridge : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList buttons READ buttons NOTIFY buttonsChanged)
    Q_PROPERTY(QVariantList infos READ infos NOTIFY infosChanged)
    Q_PROPERTY(QVariantList tables READ tables NOTIFY tablesChanged)
    Q_PROPERTY(QVariantMap live READ live NOTIFY liveChanged)
    Q_PROPERTY(QString log READ log NOTIFY logChanged)
    Q_PROPERTY(QStringList setup READ setupList NOTIFY setupChanged)
    Q_PROPERTY(QVariantList news READ news NOTIFY newsChanged)
    Q_PROPERTY(QVariantMap theme READ theme NOTIFY themed)
public:
    Bridge(){
        worker=QThread::create([this]{
            quint64 shape=0; QElapsedTimer clock; clock.start(); qint64 lastRead=-10000, lastPanel=-10000, lastTable=-10000;
            while(!stop){
                const quint64 s=signature(); const qint64 t=clock.elapsed(); const bool jump=(s!=shape)||wake.exchange(false); shape=s;
                if(jump||t-lastRead>=500){ lastRead=t;
                    const bool panel=jump||t-lastPanel>=1000, tab=jump||t-lastTable>=6000; if(panel) lastPanel=t; if(tab) lastTable=t;
                    const QVariantMap now=read(panel,tab);
                    if(!now.isEmpty()) QMetaObject::invokeMethod(this,[this,now]{
                        const QVariantMap old=r; r=now;
                        if(old["buttons"]!=now["buttons"]) emit buttonsChanged(); if(old["infos"]!=now["infos"]) emit infosChanged();
                        if(old["tables"]!=now["tables"]) emit tablesChanged(); if(old["live"]!=now["live"]) emit liveChanged(); if(old["log"]!=now["log"]) emit logChanged(); if(old["setup"]!=now["setup"]) emit setupChanged(); if(old["news"]!=now["news"]) emit newsChanged(); },Qt::QueuedConnection);
                }
                QThread::msleep(60); } });
        connect(&timer,&QTimer::timeout,this,&Bridge::colours); timer.start(1000); colours(); worker->start(); }
    ~Bridge(){ stop=true; if(worker&&worker->wait(10000)) delete worker; }
    QVariantList buttons() const { return r["buttons"].toList(); }
    QVariantList infos() const { return r["infos"].toList(); }
    QVariantList tables() const { return r["tables"].toList(); }
    QVariantMap live() const { return r["live"].toMap(); }
    QString log() const { return r["log"].toString(); }
    QStringList setupList() const { return r["setup"].toStringList(); }
    QVariantList news() const { return r["news"].toList(); }
    QVariantMap theme() const { return th; }
    Q_INVOKABLE void press(int id,bool dropdown){
        const HWND p=FindWindowW(L"PGTradePanel",nullptr), b=p?GetDlgItem(p,id):nullptr; if(!b) return;
        DWORD pid=0; GetWindowThreadProcessId(p,&pid); AllowSetForegroundWindow(pid);
        if(dropdown){ // the list opens under its hidden button, so bring that button under the mouse first
            POINT c; GetCursorPos(&c); RECT pr,br; GetWindowRect(p,&pr); GetWindowRect(b,&br);
            SetWindowPos(p,nullptr,c.x-(br.left-pr.left)-24,c.y-(br.bottom-pr.top),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_ASYNCWINDOWPOS); }
        PostMessageW(p,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),(LPARAM)b);
        wake=true;
    }
    Q_INVOKABLE void selectRow(int id,const QString& key,bool on){
        const HWND p=FindWindowW(L"PGTradePanel",nullptr), lv=p?GetDlgItem(p,id):nullptr; if(!lv||IsHungAppWindow(p)) return;
        Remote m(lv,1); if(!m.m) return; const int n=(int)ask(lv,LVM_GETITEMCOUNT,0,0);
        for(int i=0;i<n;i++){ LVITEMW g{}; g.pszText=(LPWSTR)(m.m+1024); g.cchTextMax=255; m.put(&g,sizeof g,0); ask(lv,LVM_GETITEMTEXTW,i,(LPARAM)m.m); if(m.str(1024)!=key) continue;
            LVITEMW it{}; it.stateMask=LVIS_SELECTED; it.state=on?LVIS_SELECTED:0; m.put(&it,sizeof it,4096); ask(lv,LVM_SETITEMSTATE,i,(LPARAM)(m.m+4096)); { QMutexLocker l(&pickLock); picked[key]=on; } break; }
        wake=true; }
signals:
    void buttonsChanged();
    void infosChanged();
    void tablesChanged();
    void liveChanged();
    void logChanged();
    void setupChanged();
    void newsChanged();
    void themed();
private:
    QTimer timer; QVariantMap r; QVariantMap th;
    QThread* worker=nullptr; std::atomic<bool> stop{false}, wake{false}; QMap<int,QVariantMap> cache;
    void colours(){
        if(g_host){ const wchar_t* keys[]={L"PgBg",L"PgSide",L"PgCtl",L"PgAccent",L"PgText",L"PgDim",L"PgOnAccent"}; const char* names[]={"bg","side","ctl","accent","text","dim","onAccent"};
            QVariantMap t; for(int i=0;i<7;i++){ const INT_PTR v=(INT_PTR)GetPropW(g_host,keys[i]); if(v){ const COLORREF c=(COLORREF)(v-1); t[names[i]]=QColor(GetRValue(c),GetGValue(c),GetBValue(c)); } }
            if(t!=th){ th=t; emit themed(); } }
    }
    // Which controls are showing (no messages sent, so it costs Poneglyph nothing).
    quint64 signature(){ const HWND p=FindWindowW(L"PGTradePanel",nullptr); quint64 s=0; if(p) for(HWND h=GetWindow(p,GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT)) if(GetWindowLongPtrW(h,GWL_STYLE)&WS_VISIBLE) s=s*131+quint64(GetDlgCtrlID(h)); return s; }
    QHash<int,QString> lastText; QHash<int,int> shortSeen; QHash<QString,QStringList> lastRow;
    QVariantList lastInfos; qint64 lastChange=0; QString eventLog; qint64 logSize=-1;
    void readLog(){   // the bot's own event log, newest first
        QFile f(qEnvironmentVariable("APPDATA")+"/Poneglyph/Brain/trading_events.log"); if(f.size()==logSize||!f.open(QIODevice::ReadOnly)) return; logSize=f.size();
        if(logSize>60000) f.seek(logSize-60000);
        const QStringList all=QString::fromUtf8(f.readAll()).split('\n',Qt::SkipEmptyParts); QStringList out;
        static const char* keys[]={"bias","s&r","support","resistance","override","consensus","skip","refus","block"};
        for(int i=all.size()-1;i>=0&&out.size()<150;i--) if(!all[i].contains("Chart bias")) for(const char* k:keys) if(all[i].contains(k,Qt::CaseInsensitive)){ out<<all[i].trimmed(); break; }
        eventLog=out.join("\n"); }
    // Figures straight from the MT5 bridge file, so they stay current even when Poneglyph is busy.
    struct Pos{ QString symbol,side; double lots,profit; QString entry,stop; bool bot; };
    QMap<QString,Pos> openNow; QVariantMap account; QVariantList panelButtons,panelInfos,panelTables; QHash<QString,bool> picked; QMutex pickLock; qint64 lastAge=-1;
    void readBridge(){
        const QString path=qEnvironmentVariable("APPDATA")+"/MetaQuotes/Terminal/Common/Files/Poneglyph/state.txt";
        const qint64 age=QFileInfo(path).lastModified().secsTo(QDateTime::currentDateTime());
        lastAge=QFileInfo::exists(path)?age:-1; const QByteArray data=readShared(path); if(data.isEmpty()) return;
        QVariantList cal;
        QMap<QString,Pos> pos; double floating=0; bool balance=false;
        for(const QString& raw:QString::fromLocal8Bit(data).split('\n')){ const QString ln=raw.trimmed(); const QStringList v=ln.split('|');
            if(v[0]=="POS"&&v.size()>=10){ pos[v[1]]={v[9],v[2].toInt()==0?"Buy":"Sell",v[3].toDouble(),v[7].toDouble(),v[4],v[5],v[8].toLongLong()==20261225}; floating+=v[7].toDouble(); }
            else if(v[0]=="NEWS"&&v.size()>=5&&cal.size()<200) cal<<QVariantMap{{"at",v[1].toLongLong()},{"cur",v[2]},{"imp",v[3].toInt()},{"name",v[4]},{"forecast",v.value(5)},{"previous",v.value(6)},{"actual",v.value(7)}};
            else if(ln.startsWith("BALANCE=")){ account["balance"]=ln.mid(8).toDouble(); balance=true; }
            else if(ln.startsWith("EQUITY=")) account["equity"]=ln.mid(7).toDouble(); }
        if(!balance) return;   // file caught half written: keep the last good figures
        int botWin=0,yourWin=0; for(const Pos& x:pos) if(x.profit>0){ if(x.bot) botWin++; else yourWin++; }
        account["botWin"]=botWin; account["yourWin"]=yourWin;
        std::sort(cal.begin(),cal.end(),[](const QVariant& a,const QVariant& b){ return a.toMap()["at"].toLongLong()<b.toMap()["at"].toLongLong(); }); calendar=cal;
        openNow=pos; account["floating"]=floating; account["count"]=int(pos.size());
    }
    QStringList setup; QVariantList calendar;
    void readSetup(HWND p){
        static const char* keys[]={"Indicators that must agree","Stop loss distance","Take profit distance","Majority rule","Trades per timeframe","Bias condition","S&R gatekeeper","Consensus override","Risk per trade","Daily loss limit"};
        QStringList out,frames; for(HWND h=GetWindow(p,GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT)){ const int id=GetDlgCtrlID(h); if(id<6000||id>=8000) continue; wchar_t cls[32]={0}; GetClassNameW(h,cls,31); if(lstrcmpiW(cls,L"BUTTON")) continue;
            const QString t=text(h).simplified(); if(g_slow) return; for(const char* k:keys) if(t.startsWith(k)){ out<<t; break; }
            if((t.startsWith("SCALPING")||t.startsWith("NORMAL"))&&t.endsWith(": On")) frames<<t.section(' ',1).section(':',0,0); }
        out.sort(); if(!frames.isEmpty()) out.prepend("Timeframes: "+frames.join(", ")); setup=out; }
    void readPanel(HWND p,bool withTables){
        g_slow=false;
        if(withTables) readSetup(p);
        if(g_slow) return;
        std::vector<std::pair<int,HWND>> list;
        for(HWND h=GetWindow(p,GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT)){ const int id=GetDlgCtrlID(h); if((GetWindowLongPtrW(h,GWL_STYLE)&WS_VISIBLE)&&id!=6000) list.push_back({id,h}); }
        std::sort(list.begin(),list.end(),[](const std::pair<int,HWND>& x,const std::pair<int,HWND>& y){ return x.first<y.first; });
        QVariantList buttons,infos,tables; QSet<int> seen;
        for(const auto& it:list){ wchar_t cls[64]={0}; GetClassNameW(it.second,cls,63); const QString k=QString::fromWCharArray(cls).toUpper(); QVariantMap m{{"id",it.first},{"enabled",IsWindowEnabled(it.second)!=0}};
            if(k.contains("LISTVIEW")){ if(withTables||!cache.contains(it.first)){ const QVariantMap t=table(it.second); if(g_slow) return; if(!t.isEmpty()) cache[it.first]=t; } if(cache.contains(it.first)){ m["table"]=cache[it.first]; tables<<m; } continue; }
            const QString t=text(it.second).trimmed(); if(g_slow) return;   // busy: keep what is on screen
            QString shown=t; const int id=it.first; const QString before=lastText.value(id);
            if(k!="BUTTON"&&!before.isEmpty()&&shown.size()<before.size()/3&&++shortSeen[id]<4) shown=before; else shortSeen[id]=0;
            if(shown.isEmpty()) continue; lastText[id]=shown; if(shown.startsWith("Bias condition")) shown.replace(" of 8 agree","/8 of votes cast"); m["text"]=shown;
            if(k=="BUTTON"){ m["kind"]=shown.contains(": ")?"drop":"button"; buttons<<m; } else infos<<m; }
        if(buttons.isEmpty()&&infos.isEmpty()&&tables.isEmpty()) return;
        panelButtons=buttons; panelInfos=infos; panelTables=tables;
    }
    // Puts the newest profit into the trade rows, drops closed trades and adds new ones.
    QVariantList liveTables(bool fresh){
        QVariantList out;
        for(const QVariant& v:panelTables){ QVariantMap m=v.toMap(), t=m["table"].toMap(); const QStringList head=t["head"].toStringList();
            const int tk=head.indexOf("Ticket"), pr=head.indexOf("Profit");
            if(fresh&&tk>=0&&pr>=0){ QVariantList rows; QSet<QString> have;
                for(const QVariant& rv:t["rows"].toList()){ QVariantMap row=rv.toMap(); QStringList cells=row["cells"].toStringList(); if(cells.size()<=pr) continue; const QString id=cells[tk]; if(!openNow.contains(id)) continue;
                    cells[pr]=QString::number(openNow[id].profit,'f',2); lastRow[id]=cells; row["cells"]=cells; { QMutexLocker l(&pickLock); if(picked.contains(id)) row["selected"]=picked.value(id); } rows<<row; have.insert(id); }
                for(auto i=openNow.cbegin();i!=openNow.cend();++i){ if(have.contains(i.key())) continue; QStringList cells=lastRow.value(i.key()); if(cells.size()!=head.size()){ cells.clear(); for(int c=0;c<head.size();c++) cells<<"\u2026"; }
                    const int en=head.indexOf("Entry Price"), sp=head.indexOf("Stop"); if(en>=0) cells[en]=i->entry; if(sp>=0) cells[sp]=i->stop;
                    cells[tk]=i.key(); cells[pr]=QString::number(i->profit,'f',2);
                    const int s=head.indexOf("Symbol"), ty=head.indexOf("Type"), l=head.indexOf("Lots"); if(s>=0) cells[s]=i->symbol; if(ty>=0) cells[ty]=i->side; if(l>=0) cells[l]=QString::number(i->lots,'f',2);
                    rows<<QVariantMap{{"cells",cells},{"selected",false}}; }
                t["rows"]=rows; m["table"]=t; }
            out<<m; }
        return out;
    }
    QVariantMap read(bool panelToo,bool tablesToo){   // background thread only
        const HWND p=FindWindowW(L"PGTradePanel",nullptr); if(!p) return {};
        if(g_host){ const HWND me=FindWindowExW(g_host,nullptr,nullptr,L"Poneglyph Trading"); if(me&&!IsWindowVisible(me)) return {}; }
        readBridge();
        const bool hung=IsHungAppWindow(p)!=0;
        if(!hung&&panelToo) readPanel(p,tablesToo);
        const qint64 age=lastAge; const bool fresh=age>=0&&age<=12;
        account["state"]=hung||g_slow?"busy":fresh?"running":"nodata";
        readLog();
        const qint64 nowMs=QDateTime::currentMSecsSinceEpoch(); if(panelInfos!=lastInfos){ lastInfos=panelInfos; lastChange=nowMs; }
        DWORD_PTR res=0; account["settled"]=!hung&&nowMs-lastChange>2000&&SendMessageTimeoutW(p,WM_NULL,0,0,SMTO_ABORTIFHUNG,100,&res)!=0;
        QVariantList infos; for(const QVariant& v:panelInfos) if(!(fresh&&v.toMap()["text"].toString().contains("account figures are not available"))) infos<<v;
        return {{"buttons",panelButtons},{"infos",infos},{"tables",liveTables(fresh)},{"live",account},{"log",eventLog},{"setup",setup},{"news",calendar}};
    }
};

static QStringList g_log; static QMutex g_lock;
static void keep(QtMsgType,const QMessageLogContext&,const QString& m){ QMutexLocker l(&g_lock); g_log<<m; }

int main(int argc,char** argv){
    qInstallMessageHandler(keep);
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Direct3D11);
    QGuiApplication app(argc,argv);
    const QStringList a=app.arguments(); const bool check=a.contains("--check");
    const int at=a.indexOf("--host"); if(at>0&&at+1<a.size()) g_host=(HWND)(quintptr)a[at+1].toULongLong();
    Bridge bridge; QQmlApplicationEngine engine;
    engine.setInitialProperties({{"bridge",QVariant::fromValue<QObject*>(&bridge)}});
    engine.loadFromModule("PgPreview","Main");
    auto* w=engine.rootObjects().isEmpty()?nullptr:qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if(!w){ QFile out(QDir(app.applicationDirPath()).filePath("preview-error.txt")); if(out.open(QIODevice::WriteOnly)) out.write(g_log.join("\n").toUtf8()); return 1; }
    if(check) return 0;
    if(!g_host||!IsWindow(g_host)) return 0;   // only ever runs inside Poneglyph
    w->setParent(QWindow::fromWinId((WId)g_host)); w->setFlags(Qt::FramelessWindowHint);
    const HWND me=(HWND)w->winId();
    w->show();
    RECT rc; GetClientRect(g_host,&rc); const int x=(int)(INT_PTR)GetPropW(g_host,L"PgX"), y=(int)(INT_PTR)GetPropW(g_host,L"PgY");
    SetWindowPos(me,HWND_TOP,x,y,rc.right-x,rc.bottom-y,SWP_SHOWWINDOW);
    QTimer alive; QObject::connect(&alive,&QTimer::timeout,&app,[]{ if(!IsWindow(g_host)) QCoreApplication::quit(); }); alive.start(1000);
    return app.exec();
}
#include "main.moc"
