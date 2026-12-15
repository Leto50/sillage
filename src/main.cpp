#include "tls.h"
#include "catalog.h"
#include "mpris.h"
#include "system.h"
#include <QGuiApplication>
#include <QIcon>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlNetworkAccessManagerFactory>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>

class Cache : public QQmlNetworkAccessManagerFactory {
    QNetworkAccessManager *create(QObject *parent) override {
        auto net = new ArtworkNetwork(parent);
        auto cache = new QNetworkDiskCache(net);
        cache->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) +
                                 "/images");
        cache->setMaximumCacheSize(96 * 1024 * 1024);
        net->setCache(cache);
        return net;
    }
};
int main(int argc, char **argv) {
    QElapsedTimer start;
    start.start();
    QGuiApplication app(argc, argv);
    app.setApplicationName("Sillage");
    app.setOrganizationName("Sillage");
    app.setDesktopFileName("sillage");
    app.setWindowIcon(QIcon(":/assets/icon.svg"));
    QQuickStyle::setStyle("Basic");
    MusicAssistant ma;
    Catalog catalog;
    Playback playback(ma);
    System system(ma, playback);
    Cache cache;
    QQmlApplicationEngine engine;
    engine.setNetworkAccessManagerFactory(&cache);
    auto args = app.arguments();
    bool smoke = args.contains("--smoke");
    engine.rootContext()->setContextProperty("systemApp", &system);
    engine.rootContext()->setContextProperty("catalog", &catalog);
    engine.rootContext()->setContextProperty("player", &playback);
    engine.rootContext()->setContextProperty("demoMode", args.contains("--demo") || smoke);
    engine.load(QUrl("qrc:/ui/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!smoke && !args.contains("--demo")) {
        new Mpris(playback, window);
        system.restore();
    }
    if (smoke || args.contains("--measure")) {
        QObject::connect(
            window, &QQuickWindow::frameSwapped, &app,
            [&] { qInfo() << "first-frame-ms" << start.elapsed(); }, Qt::SingleShotConnection);
        QObject::connect(window, &QQuickWindow::frameSwapped, &app,
                         [&] { qInfo() << "frame-us" << start.nsecsElapsed() / 1000; });
    }
    if (smoke)
        QTimer::singleShot(200, window,
                           [window] { QMetaObject::invokeMethod(window, "exercise"); });
    if (args.contains("--capture"))
        QTimer::singleShot(1590, window, [window] {
            bool ok = window->grabWindow().save("sillage.png");
            QCoreApplication::exit(ok ? 0 : 1);
        });
    return app.exec();
}
