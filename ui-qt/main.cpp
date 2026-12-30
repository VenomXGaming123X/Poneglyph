// Poneglyph Trading in Qt. Connected to the running Poneglyph: reads the bridge's state file and
// presses the real buttons of Poneglyph's Trading window. It contains no trading logic of its own.
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QGuiApplication>
#include <QMap>
#include <QMutex>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QStringList>
#include <QSurfaceFormat>
#include <QTimer>
#include <QVariantMap>
#include <windows.h>
#include <dwmapi.h>

class Bridge : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap data READ data NOTIFY changed)
public:
    Bridge(){ connect(&timer,&QTimer::timeout,this,&Bridge::refresh); timer.start(1000); refresh(); }
    QVariantMap data() const { return d; }
    // Presses one button of Poneglyph's own Trading window (same as clicking it there).
    Q_INVOKABLE QString press(int id){
        const HWND p=FindWindowW(L"PGTradePanel",nullptr);
        if(!p) return "Open Poneglyph and its Trading window first.";
        const HWND b=GetDlgItem(p,id);
        if(!b) return "This Poneglyph version does not have that button.";
        if(!IsWindowEnabled(b)) return "Poneglyph has that button switched off right now.";
        PostMessageW(p,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),reinterpret_cast<LPARAM>(b));
        return "Sent to Poneglyph.";
    }
    // Shows Poneglyph's full Trading panel (timeframes, strategy, risk, overlay options).
    Q_INVOKABLE QString showPanel(){
        const HWND p=FindWindowW(L"PGTradePanel",nullptr);
        if(!p) return "Open Trading in Poneglyph first.";
        ShowWindow(p,SW_SHOW); SetForegroundWindow(p); return QString();
    }
signals:
    void changed();
private:
    QTimer timer; QVariantMap d;
    static QString windowText(HWND h){
        if(!h) return {};
        static wchar_t buf[32768]; DWORD_PTR n=0; buf[0]=0;
        if(!SendMessageTimeoutW(h,WM_GETTEXT,32767,reinterpret_cast<LPARAM>(buf),SMTO_ABORTIFHUNG,200,&n)) return {};
        return QString::fromWCharArray(buf,int(n));
    }
    void refresh(){
        QVariantMap m; const HWND panel=FindWindowW(L"PGTradePanel",nullptr);
        m["app"]=panel!=nullptr;
        m["startText"]=panel?windowText(GetDlgItem(panel,6010)):QString();
        m["pauseText"]=panel?windowText(GetDlgItem(panel,6011)):QString();
        m["report"]=panel?windowText(GetDlgItem(panel,6060)):QString();
        const QString path=qEnvironmentVariable("APPDATA")+"/MetaQuotes/Terminal/Common/Files/Poneglyph/state.txt";
        QFile f(path); QVariantList pos, news; QMap<QString,QVariantList> series; QString chart;
        const bool fresh=QFileInfo(path).lastModified().secsTo(QDateTime::currentDateTime())<15;
        if(f.open(QIODevice::ReadOnly)){
            const QStringList lines=QString::fromLocal8Bit(f.readAll()).split('\n');
            QMap<QString,int> frame;   // first timeframe seen per symbol
            QVariantList mainSeries; int mainTf=-1;
            for(const QString& raw:lines){
                const QString ln=raw.trimmed(); const QStringList v=ln.split('|');
                if(v[0]=="POS"&&v.size()>=10) pos<<QVariantMap{{"symbol",v[9]},{"side",v[2].toInt()==0?"Buy":"Sell"},{"lots",v[3].toDouble()},{"profit",v[7].toDouble()},{"bot",v[8].toLongLong()==20261225}};
                else if(v[0]=="XBARS"&&v.size()>=8){ const int tf=v[2].toInt(); if(!frame.contains(v[1])) frame[v[1]]=tf; if(frame[v[1]]==tf) series[v[1]]<<v[7].toDouble(); }
                else if(v[0]=="BARS"&&v.size()>=7){ const int tf=v[1].toInt(); if(mainTf<0) mainTf=tf; if(tf==mainTf) mainSeries<<v[6].toDouble(); }
                else if(v[0]=="NEWS"&&v.size()>=5) news<<(v[2]+"  "+v[4]);
                else { const int eq=ln.indexOf('='); if(eq>0){ const QString k=ln.left(eq), val=ln.mid(eq+1);
                    if(k=="BALANCE") m["balance"]=val.toDouble(); else if(k=="EQUITY") m["equity"]=val.toDouble(); else if(k=="MARGINLEVEL") m["marginLevel"]=val.toDouble();
                    else if(k=="MODE") m["mode"]=val; else if(k=="SYMBOL") chart=val; } }
            }
            if(!chart.isEmpty()&&!series.contains(chart)) series[chart]=mainSeries;
        }
        QStringList symbols; for(const QVariant& p:pos){ const QString s=p.toMap()["symbol"].toString(); if(!symbols.contains(s)) symbols<<s; }
        if(symbols.isEmpty()&&!chart.isEmpty()) symbols<<chart;
        QVariantList cards; for(const QString& s:symbols){ double total=0; int count=0; for(const QVariant& p:pos) if(p.toMap()["symbol"].toString()==s){ total+=p.toMap()["profit"].toDouble(); count++; }
            QVariantList pts=series.value(s); while(pts.size()>80) pts.removeFirst();
            cards<<QVariantMap{{"symbol",s},{"count",count},{"profit",total},{"points",pts}}; }
        m["connected"]=fresh; m["symbol"]=chart; m["positions"]=pos; m["news"]=news.mid(0,8); m["cards"]=cards;
        if(m!=d){ d=m; emit changed(); }
    }
};

static QStringList g_log;
static QMutex g_lock;
static void keep(QtMsgType,const QMessageLogContext&,const QString& m){ QMutexLocker l(&g_lock); g_log<<m; }

int main(int argc,char** argv){
    qInstallMessageHandler(keep);
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Direct3D11);
    QSurfaceFormat fmt; fmt.setSamples(4); QSurfaceFormat::setDefaultFormat(fmt);
    QGuiApplication app(argc,argv);
    app.setOrganizationName("Poneglyph"); app.setApplicationName("TradingQt");
    const bool check=app.arguments().contains("--check");
    Bridge bridge;
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{"bridge",QVariant::fromValue<QObject*>(&bridge)}});
    engine.loadFromModule("PgPreview","Main");
    if(engine.rootObjects().isEmpty()){
        const QString text="The window could not open.\n\n"+g_log.join("\n");
        QFile out(QDir(app.applicationDirPath()).filePath("preview-error.txt"));
        if(out.open(QIODevice::WriteOnly)) out.write(text.toUtf8());
        if(!check) MessageBoxW(nullptr,reinterpret_cast<const wchar_t*>(text.left(1500).utf16()),L"Poneglyph Trading",MB_ICONERROR);
        return 1;
    }
    if(auto* w=qobject_cast<QQuickWindow*>(engine.rootObjects().first())){
        auto paint=[w](const QColor& col){ const HWND h=reinterpret_cast<HWND>(w->winId()); const BOOL dark=TRUE; const COLORREF bg=RGB(col.red(),col.green(),col.blue()), tx=RGB(217,222,229);
            DwmSetWindowAttribute(h,20,&dark,sizeof dark); DwmSetWindowAttribute(h,34,&bg,sizeof bg); DwmSetWindowAttribute(h,35,&bg,sizeof bg); DwmSetWindowAttribute(h,36,&tx,sizeof tx); };
        QObject::connect(w,&QQuickWindow::colorChanged,w,paint); paint(w->color());
    }
    return check?0:app.exec();
}
#include "main.moc"
