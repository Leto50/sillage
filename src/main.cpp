#include "artwork.h"
#include "interface.h"
#include "mpris.h"
#include "sources.h"
#include <QGuiApplication>
#include <QIcon>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QQmlApplicationEngine>
#include <QQmlIncubationController>
#include <QQmlNetworkAccessManagerFactory>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QSurfaceFormat>
#include <QTimer>

class Cache : public QQmlNetworkAccessManagerFactory {
    Provider &source;

  public:
    explicit Cache(Provider &source) : source(source) {}
    QNetworkAccessManager *create(QObject *parent) override {
        auto net = source.artworkNetwork(parent);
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
    // Without a request, a Wayland window can get 16-bit colours, which turn gradients into bands.
    QSurfaceFormat format;
    format.setRedBufferSize(8);
    format.setGreenBufferSize(8);
    format.setBlueBufferSize(8);
    QSurfaceFormat::setDefaultFormat(format);
    qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Énumérations");
    auto source = defaultSource();
    Interface ui(*source);
    Cache cache(*source);
    QQmlApplicationEngine engine;
    engine.setNetworkAccessManagerFactory(&cache);
    auto args = app.arguments();
    bool smoke = args.contains("--smoke");
    ui.load(engine, args.contains("--demo") || smoke);
    if (engine.rootObjects().isEmpty())
        return 1;
    auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!smoke && !args.contains("--demo")) {
        // Desktop clients receive local copies instead of provider URLs or credentials.
        auto artwork = new ArtworkFiles(
            source->artworkNetwork(&ui.playback),
            QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/mpris-artwork",
            &ui.playback);
        new Mpris(ui.playback, window, artwork);
        ui.discord.start();
        ui.credits.start(QUrl("https://musicbrainz.org/ws/2"));
        ui.session.restore();
    }
    if (smoke || args.contains("--measure")) {
        QObject::connect(
            window, &QQuickWindow::frameSwapped, &app,
            [&] { qInfo() << "first-frame-ms" << start.elapsed(); }, Qt::SingleShotConnection);
        QObject::connect(window, &QQuickWindow::frameSwapped, &app,
                         [&] { qInfo() << "frame-us" << start.nsecsElapsed() / 1000; });
    }
    if (smoke) {
        auto *cycle = new QTimer(window);
        QObject::connect(cycle, &QTimer::timeout, window, [window, &engine] {
            // Leaving a page while Qt is still building its rows destroys their QML context.
            const auto *controller = engine.incubationController();
            if (!controller || !controller->incubatingObjectCount())
                QMetaObject::invokeMethod(window, "exercise");
        });
        QTimer::singleShot(200, cycle, [cycle] { cycle->start(360); });
    }
    if (args.contains("--capture")) {
        // --capture-delay=MS waits for slower sources before grabbing the window.
        int delay = 1590;
        for (const auto &arg : std::as_const(args))
            if (arg.startsWith("--capture-delay="))
                delay = qBound(0, arg.section('=', 1).toInt(), 60000);
        QTimer::singleShot(delay, window, [window] {
            bool ok = window->grabWindow().save("sillage.png");
            QCoreApplication::exit(ok ? 0 : 1);
        });
    }
    int code = app.exec();
    // A page or a row may still be under creation. Qt needs the engine to give it up.
    delete window;
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return code;
}
