#include <QColor>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <QVariantMap>
#include <windows.h>
#include "theme.hpp"

static QColor q(COLORREF c){ return QColor(GetRValue(c),GetGValue(c),GetBValue(c)); }

int main(int argc,char** argv){
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Direct3D11);
    QSurfaceFormat f; f.setSamples(4); QSurfaceFormat::setDefaultFormat(f);
    QGuiApplication app(argc,argv);
    QVariantList themes;
    for(const Theme& t:kThemes)
        themes << QVariantMap{{"name",QString::fromWCharArray(t.name)},{"bg",q(t.bg)},{"side",q(t.sidebar)},{"hi",q(t.panelHi)},{"lo",q(t.panelLo)},
                              {"border",q(t.border)},{"text",q(t.text)},{"dim",q(t.dim)},{"accent",q(t.accent)},{"onAccent",q(t.accentText)}};
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{"themes",themes}});
    engine.loadFromModule("PgPreview","Main");
    return engine.rootObjects().isEmpty()?1:app.exec();
}
