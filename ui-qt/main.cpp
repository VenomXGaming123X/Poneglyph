#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QMutex>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QStringList>
#include <QSurfaceFormat>
#include <windows.h>
#include <dwmapi.h>

static QStringList g_log;
static QMutex g_lock;
static void keep(QtMsgType,const QMessageLogContext&,const QString& m){ QMutexLocker l(&g_lock); g_log<<m; }

int main(int argc,char** argv){
    qInstallMessageHandler(keep);
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Direct3D11);
    QSurfaceFormat f; f.setSamples(4); QSurfaceFormat::setDefaultFormat(f);
    QGuiApplication app(argc,argv);
    const bool check=app.arguments().contains("--check");
    QQmlApplicationEngine engine;
    engine.loadFromModule("PgPreview","Main");
    if(engine.rootObjects().isEmpty()){
        const QString text="The preview could not open.\n\n"+g_log.join("\n");
        QFile out(QDir(app.applicationDirPath()).filePath("preview-error.txt"));
        if(out.open(QIODevice::WriteOnly)) out.write(text.toUtf8());
        if(!check) MessageBoxW(nullptr,reinterpret_cast<const wchar_t*>(text.left(1500).utf16()),L"Poneglyph preview",MB_ICONERROR);
        return 1;
    }
    // Windows title bar: paint it with the current theme colour, and again whenever the theme changes.
    if(auto* w=qobject_cast<QQuickWindow*>(engine.rootObjects().first())){
        auto paint=[w](const QColor& col){ const HWND h=reinterpret_cast<HWND>(w->winId()); const BOOL dark=TRUE; const COLORREF bg=RGB(col.red(),col.green(),col.blue()), tx=RGB(217,222,229);
            DwmSetWindowAttribute(h,20,&dark,sizeof dark); DwmSetWindowAttribute(h,34,&bg,sizeof bg); DwmSetWindowAttribute(h,35,&bg,sizeof bg); DwmSetWindowAttribute(h,36,&tx,sizeof tx); };
        QObject::connect(w,&QQuickWindow::colorChanged,w,paint); paint(w->color());
    }
    return check?0:app.exec();
}
