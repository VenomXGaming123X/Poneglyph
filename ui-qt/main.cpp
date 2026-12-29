#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSurfaceFormat>

int main(int argc,char** argv){
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Direct3D11);
    QSurfaceFormat f; f.setSamples(4); QSurfaceFormat::setDefaultFormat(f);
    QGuiApplication app(argc,argv);
    QQmlApplicationEngine engine;
    engine.loadFromModule("PgPreview","Main");
    return engine.rootObjects().isEmpty()?1:app.exec();
}
