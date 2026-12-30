// Poneglyph's Trading view in Qt, embedded inside the Poneglyph window. It mirrors every control of the
// Trading panel (which stays hidden) and presses the real ones. It contains no trading logic.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <QColor>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QMutex>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QWindow>
#include <algorithm>
#include <vector>
#include <windows.h>
#include <commctrl.h>

static HWND g_host=nullptr;
static QString text(HWND h){ static wchar_t b[65536]; DWORD_PTR n=0; b[0]=0; if(!SendMessageTimeoutW(h,WM_GETTEXT,65535,(LPARAM)b,SMTO_ABORTIFHUNG,300,&n)) return {}; return QString::fromWCharArray(b,int(n)); }
static LRESULT ask(HWND h,UINT m,WPARAM w,LPARAM l){ DWORD_PTR r=0; SendMessageTimeoutW(h,m,w,l,SMTO_ABORTIFHUNG,300,&r); return (LRESULT)r; }
// List rows live in Poneglyph's memory, so a small buffer is borrowed there to read them.
struct Remote {
    HANDLE p=nullptr; BYTE* m=nullptr;
    explicit Remote(HWND h){ DWORD pid=0; GetWindowThreadProcessId(h,&pid); p=OpenProcess(PROCESS_VM_OPERATION|PROCESS_VM_READ|PROCESS_VM_WRITE,FALSE,pid); if(p) m=(BYTE*)VirtualAllocEx(p,nullptr,4096,MEM_COMMIT,PAGE_READWRITE); }
    ~Remote(){ if(m) VirtualFreeEx(p,m,0,MEM_RELEASE); if(p) CloseHandle(p); }
    void put(const void* d,size_t n){ WriteProcessMemory(p,m,d,n,nullptr); }
    void get(size_t off,void* d,size_t n){ ReadProcessMemory(p,m+off,d,n,nullptr); }
    QString str(size_t off){ wchar_t b[256]={0}; get(off,b,510); return QString::fromWCharArray(b); }
};
static QVariantMap table(HWND lv){
    QVariantMap t; QVariantList head,rows; Remote r(lv); if(!r.m) return t;
    const int cols=(int)ask((HWND)ask(lv,LVM_GETHEADER,0,0),HDM_GETITEMCOUNT,0,0), n=std::min<int>((int)ask(lv,LVM_GETITEMCOUNT,0,0),100);
    for(int c=0;c<cols;c++){ LVCOLUMNW col{}; col.mask=LVCF_TEXT; col.pszText=(LPWSTR)(r.m+1024); col.cchTextMax=255; r.put(&col,sizeof col); ask(lv,LVM_GETCOLUMNW,c,(LPARAM)r.m); head<<r.str(1024); }
    for(int i=0;i<n;i++){ QStringList cells; for(int c=0;c<cols;c++){ LVITEMW it{}; it.iSubItem=c; it.pszText=(LPWSTR)(r.m+1024); it.cchTextMax=255; r.put(&it,sizeof it); ask(lv,LVM_GETITEMTEXTW,i,(LPARAM)r.m); cells<<r.str(1024); }
        rows<<QVariantMap{{"cells",cells},{"selected",(ask(lv,LVM_GETITEMSTATE,i,LVIS_SELECTED)&LVIS_SELECTED)!=0}}; }
    t["head"]=head; t["rows"]=rows; return t;
}

class Bridge : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    Q_PROPERTY(QVariantMap theme READ theme NOTIFY themed)
public:
    Bridge(){ connect(&timer,&QTimer::timeout,this,&Bridge::refresh); timer.start(400); refresh(); }
    QVariantList rows() const { return r; }
    QVariantMap theme() const { return th; }
    Q_INVOKABLE void press(int id,bool dropdown){
        const HWND p=FindWindowW(L"PGTradePanel",nullptr), b=p?GetDlgItem(p,id):nullptr; if(!b) return;
        DWORD pid=0; GetWindowThreadProcessId(p,&pid); AllowSetForegroundWindow(pid);
        if(dropdown){ // the list opens under its hidden button, so bring that button under the mouse first
            POINT c; GetCursorPos(&c); RECT pr,br; GetWindowRect(p,&pr); GetWindowRect(b,&br);
            SetWindowPos(p,nullptr,c.x-(br.left-pr.left)-24,c.y-(br.bottom-pr.top),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE); }
        PostMessageW(p,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),(LPARAM)b);
    }
    Q_INVOKABLE void selectRow(int id,int row,bool on){
        const HWND p=FindWindowW(L"PGTradePanel",nullptr), lv=p?GetDlgItem(p,id):nullptr; if(!lv) return;
        Remote m(lv); if(!m.m) return; LVITEMW it{}; it.stateMask=LVIS_SELECTED; it.state=on?LVIS_SELECTED:0; m.put(&it,sizeof it); ask(lv,LVM_SETITEMSTATE,row,(LPARAM)m.m); refresh(); }
signals:
    void changed();
    void themed();
private:
    QTimer timer; QVariantList r; QVariantMap th;
    void refresh(){
        if(g_host){ const wchar_t* keys[]={L"PgBg",L"PgSide",L"PgCtl",L"PgAccent",L"PgText",L"PgDim",L"PgOnAccent"}; const char* names[]={"bg","side","ctl","accent","text","dim","onAccent"};
            QVariantMap t; for(int i=0;i<7;i++){ const INT_PTR v=(INT_PTR)GetPropW(g_host,keys[i]); if(v){ const COLORREF c=(COLORREF)(v-1); t[names[i]]=QColor(GetRValue(c),GetGValue(c),GetBValue(c)); } }
            if(t!=th){ th=t; emit themed(); } }
        const HWND p=FindWindowW(L"PGTradePanel",nullptr); if(!p) return;
        struct C{ HWND h; RECT rc; }; std::vector<C> list;
        for(HWND c=GetWindow(p,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT)){ if(!(GetWindowLongPtrW(c,GWL_STYLE)&WS_VISIBLE)||GetDlgCtrlID(c)==6000) continue; RECT rc; GetWindowRect(c,&rc); if(rc.right>rc.left&&rc.bottom>rc.top) list.push_back({c,rc}); }
        std::sort(list.begin(),list.end(),[](const C& a,const C& b){ return a.rc.top!=b.rc.top?a.rc.top<b.rc.top:a.rc.left<b.rc.left; });
        QVariantList out,row; LONG top=LONG_MIN;
        for(const C& c:list){ wchar_t cls[64]={0}; GetClassNameW(c.h,cls,63); const QString k=QString::fromWCharArray(cls).toUpper(); QVariantMap m{{"id",GetDlgCtrlID(c.h)},{"enabled",IsWindowEnabled(c.h)!=0}};
            if(k.contains("LISTVIEW")){ m["kind"]="table"; m["table"]=table(c.h); }
            else { const QString t=text(c.h); m["text"]=t; m["kind"]=k=="BUTTON"?(t.contains(": ")?"drop":"button"):"info"; if(t.isEmpty()) continue; }
            if(qAbs(c.rc.top-top)>6&&!row.isEmpty()){ out<<QVariant(row); row.clear(); } top=c.rc.top; row<<m; }
        if(!row.isEmpty()) out<<QVariant(row);
        if(out!=r){ r=out; emit changed(); }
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
