#include "mpris.h"
#include "artwork.h"
#include <QBuffer>
#include <QDBusArgument>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusVariant>
#include <QFileInfo>
#include <QImage>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QXmlStreamReader>
#include <cstring>
#include <limits>

namespace {
const QString root = "org.mpris.MediaPlayer2";
const QString player = "org.mpris.MediaPlayer2.Player";
const QString properties = "org.freedesktop.DBus.Properties";
constexpr qlonglong second = 1000000;

QByteArray image(int edge, bool alpha = false) {
    QImage picture(edge, edge, alpha ? QImage::Format_ARGB32 : QImage::Format_RGB32);
    picture.fill(alpha ? QColor(10, 20, 30, 128) : QColor(200, 40, 90));
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    picture.save(&buffer, "PNG");
    return bytes;
}
} // namespace

class FakeSession final : public ProviderSession {
  public:
    void restore() override {
        connection = Connection::Ready;
        emit changed();
    }
    void drop() {
        connection = Connection::Offline;
        emit changed();
    }
};

class FakeProvider final : public Provider {
  public:
    FakeSession session;
    QList<QPair<Action, int>> commands;
    QStringList selected;
    Identity identity() const override { return {"test", "Test", {}, {}}; }
    QSet<Feature> capabilities() const override {
        return {Feature::Playback,  Feature::Queue,     Feature::Outputs,      Feature::Seeking,
                Feature::Shuffling, Feature::Repeating, Feature::VolumeControl};
    }
    ProviderSession &sessionState() override { return session; }
    void browse(int, Section, QString, QString, int, Sorting) override {}
    void select(QString id) override { selected << id; }
    void play(QString, QString, bool) override {}
    void enqueue(QString, bool) override {}
    void control(Action action, int value) override { commands.append({action, value}); }
    QList<Action> actions() const {
        QList<Action> list;
        for (const auto &command : commands)
            list << command.first;
        return list;
    }
};

class FakeReply final : public QNetworkReply {
  public:
    FakeReply(const QNetworkRequest &request, QStringList *aborts, QObject *parent)
        : QNetworkReply(parent), aborts(aborts) {
        setRequest(request);
        setUrl(request.url());
        setOperation(QNetworkAccessManager::GetOperation);
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
    }
    bool aborted = false;
    void respond(int status, const QByteArray &body) {
        if (isFinished())
            return;
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, status);
        setHeader(QNetworkRequest::ContentLengthHeader, body.size());
        emit metaDataChanged();
        emit downloadProgress(body.size(), body.size());
        if (isFinished())
            return;
        content = body;
        emit readyRead();
        setFinished(true);
        emit finished();
    }
    void abort() override {
        aborted = true;
        *aborts << url().toString();
        if (isFinished())
            return;
        setError(OperationCanceledError, "Aborted");
        setFinished(true);
        emit errorOccurred(OperationCanceledError);
        emit finished();
    }
    qint64 bytesAvailable() const override {
        return content.size() - offset + QIODevice::bytesAvailable();
    }
    bool isSequential() const override { return true; }

  protected:
    qint64 readData(char *data, qint64 size) override {
        const qint64 count = qMin(size, content.size() - offset);
        std::memcpy(data, content.constData() + offset, size_t(count));
        offset += count;
        return count;
    }

  private:
    QStringList *aborts;
    QByteArray content;
    qint64 offset = 0;
};

class FakeNetwork final : public QNetworkAccessManager {
  public:
    QList<QPointer<FakeReply>> replies;
    // Replies are deleted later, so aborted requests are recorded by URL.
    QStringList aborts;
    FakeReply *last() const { return replies.isEmpty() ? nullptr : replies.last().data(); }

  protected:
    QNetworkReply *createRequest(Operation, const QNetworkRequest &request, QIODevice *) override {
        auto reply = new FakeReply(request, &aborts, this);
        replies << reply;
        return reply;
    }
};

class Recorder : public QObject {
    Q_OBJECT
  public:
    QList<QVariantMap> changes;
    QList<qlonglong> seeks;
    QStringList invalidations;
    QVariantMap merged() const {
        QVariantMap all;
        for (const auto &change : changes)
            all.insert(change);
        return all;
    }
  public slots:
    void propertiesChanged(const QString &interface, const QVariantMap &changed,
                           const QStringList &invalidated) {
        QVERIFY(interface == player);
        changes << changed;
        invalidations << invalidated;
    }
    void seeked(qlonglong position) { seeks << position; }
};

class MprisTest : public QObject {
    Q_OBJECT

    QDBusConnection client{QString()};
    QString service = Mpris::service;

    QDBusMessage call(const QString &interface, const QString &method,
                      const QVariantList &arguments = {}) {
        auto message = QDBusMessage::createMethodCall(service, Mpris::path, interface, method);
        message.setArguments(arguments);
        // The adaptors run on this thread, so the caller must keep processing events.
        return client.call(message, QDBus::BlockWithGui, 5000);
    }
    QVariant get(const QString &interface, const QString &name) {
        const auto reply = call(properties, "Get", {interface, name});
        if (reply.type() != QDBusMessage::ReplyMessage)
            return {};
        return reply.arguments().value(0).value<QDBusVariant>().variant();
    }
    QDBusMessage set(const QString &name, const QVariant &value) {
        return call(properties, "Set", {player, name, QVariant::fromValue(QDBusVariant(value))});
    }
    QVariantMap metadata() { return qdbus_cast<QVariantMap>(get(player, "Metadata")); }
    void settle() {
        get(root, "Identity");
        QCoreApplication::processEvents();
    }
    void listen(Recorder &recorder) {
        QVERIFY(client.connect(service, Mpris::path, properties, "PropertiesChanged", &recorder,
                               SLOT(propertiesChanged(QString, QVariantMap, QStringList))));
        QVERIFY(client.connect(service, Mpris::path, player, "Seeked", &recorder,
                               SLOT(seeked(qlonglong))));
    }
    void ignore(Recorder &recorder) {
        client.disconnect(service, Mpris::path, properties, "PropertiesChanged", &recorder,
                          SLOT(propertiesChanged(QString, QVariantMap, QStringList)));
        client.disconnect(service, Mpris::path, player, "Seeked", &recorder,
                          SLOT(seeked(qlonglong)));
    }

    struct Fixture {
        FakeProvider source;
        Playback playback{source};
        Mpris *mpris = nullptr;
        explicit Fixture(ArtworkFiles *artwork = nullptr) {
            mpris = new Mpris(playback, nullptr, artwork);
        }
        void connect(bool canPause = false, int volume = 40) {
            source.session.restore();
            emit source.outputs({{"out", "Output", volume, canPause}});
            emit source.session.outputRequested("out");
        }
        Timeline track(Transport state = Transport::Playing, int position = 10,
                       const QString &art = {}, int index = 3) {
            Timeline t;
            t.state = state;
            t.index = index;
            t.position = position;
            t.current = {"library://track/7", "Title", "First, Second", art, "track", 200};
            t.current.artists = {{"library://artist/1", "First", "artist"},
                                 {"library://artist/2", "Second", "artist"}};
            t.current.album = {"library://album/5", "Album", "album"};
            emit source.timeline(t);
            return t;
        }
    };

  private slots:
    void initTestCase() {
        if (qEnvironmentVariable("SILLAGE_PRIVATE_BUS") != "1")
            QSKIP("Run through CTest so the suite owns a private session bus");
        QVERIFY(QDBusConnection::sessionBus().isConnected());
        const auto address = qEnvironmentVariable("DBUS_SESSION_BUS_ADDRESS");
        const auto runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
        QVERIFY2(runtime.isEmpty() || !address.startsWith("unix:path=" + runtime + "/bus"),
                 "Refusing to use the desktop session bus");
        const auto names = QDBusConnection::sessionBus().interface()->registeredServiceNames();
        QVERIFY2(names.value().filter("org.mpris.MediaPlayer2.").isEmpty(),
                 "The private bus already has media players");
        client = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "mpris-client");
        QVERIFY(client.isConnected());
    }

    void registrationAndLifecycle() {
        auto bus = client.interface();
        {
            Fixture first;
            QVERIFY(first.mpris->registered());
            QCOMPARE(first.mpris->serviceName(), service);
            QVERIFY(bus->isServiceRegistered(service));
            QString instance;
            {
                auto other = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "second");
                FakeProvider source;
                Playback playback(source);
                Mpris second(playback, nullptr, nullptr, other);
                QVERIFY(second.registered());
                instance = second.serviceName();
                QVERIFY(instance.startsWith(service + ".instance"));
                QVERIFY(bus->isServiceRegistered(instance));
            }
            QDBusConnection::disconnectFromBus("second");
            QTRY_VERIFY(!bus->isServiceRegistered(instance));
            QVERIFY(bus->isServiceRegistered(service));
        }
        QTRY_VERIFY(!bus->isServiceRegistered(service));
    }

    void introspection() {
        Fixture f;
        const auto reply = call("org.freedesktop.DBus.Introspectable", "Introspect");
        QCOMPARE(reply.type(), QDBusMessage::ReplyMessage);
        QXmlStreamReader xml(reply.arguments().value(0).toString());
        QString interface, member;
        QHash<QString, QString> found;
        while (!xml.atEnd()) {
            if (!xml.readNextStartElement())
                continue;
            const auto attributes = xml.attributes();
            const auto name = attributes.value("name").toString();
            if (xml.name() == u"interface")
                interface = name;
            else if (xml.name() == u"property")
                member = interface + "." + name,
                found[member] = attributes.value("type").toString() + " " +
                                attributes.value("access").toString();
            else if (xml.name() == u"annotation")
                found[member + "@" + name] = attributes.value("value").toString();
            else if (xml.name() == u"method" || xml.name() == u"signal")
                member = interface + "." + name, found[member] = xml.name().toString();
            else if (xml.name() == u"arg")
                found[member] += " " + attributes.value("type").toString();
        }
        const QHash<QString, QString> expected{
            {root + ".Identity", "s read"},
            {root + ".DesktopEntry", "s read"},
            {root + ".CanQuit", "b read"},
            {root + ".CanRaise", "b read"},
            {root + ".HasTrackList", "b read"},
            {root + ".SupportedUriSchemes", "as read"},
            {root + ".SupportedMimeTypes", "as read"},
            {root + ".Raise", "method"},
            {root + ".Quit", "method"},
            {player + ".PlaybackStatus", "s read"},
            {player + ".LoopStatus", "s readwrite"},
            {player + ".Rate", "d readwrite"},
            {player + ".Shuffle", "b readwrite"},
            {player + ".Metadata", "a{sv} read"},
            {player + ".Volume", "d readwrite"},
            {player + ".Position", "x read"},
            {player + ".MinimumRate", "d read"},
            {player + ".MaximumRate", "d read"},
            {player + ".CanGoNext", "b read"},
            {player + ".CanGoPrevious", "b read"},
            {player + ".CanPlay", "b read"},
            {player + ".CanPause", "b read"},
            {player + ".CanSeek", "b read"},
            {player + ".CanControl", "b read"},
            {player + ".Next", "method"},
            {player + ".Previous", "method"},
            {player + ".Pause", "method"},
            {player + ".PlayPause", "method"},
            {player + ".Stop", "method"},
            {player + ".Play", "method"},
            {player + ".Seek", "method x"},
            {player + ".SetPosition", "method o x"},
            {player + ".OpenUri", "method s"},
            {player + ".Seeked", "signal x"},
            {player + ".Position@org.freedesktop.DBus.Property.EmitsChangedSignal", "false"},
            {player + ".CanControl@org.freedesktop.DBus.Property.EmitsChangedSignal", "false"},
        };
        for (auto it = expected.cbegin(); it != expected.cend(); ++it)
            QVERIFY2(found.value(it.key()) == it.value(),
                     qPrintable(it.key() + ": " + found.value(it.key())));
        QCOMPARE(get(root, "Identity").toString(), "Sillage");
        QCOMPARE(get(root, "DesktopEntry").toString(), "sillage");
        QCOMPARE(get(root, "CanQuit").toBool(), true);
        QCOMPARE(get(root, "CanRaise").toBool(), false);
        QCOMPARE(get(root, "HasTrackList").toBool(), false);
        QCOMPARE(get(player, "Rate").toDouble(), 1.);
        QCOMPARE(get(player, "MinimumRate").toDouble(), 1.);
        QCOMPARE(get(player, "MaximumRate").toDouble(), 1.);
        QCOMPARE(get(player, "Position").metaType(), QMetaType::fromType<qlonglong>());
    }

    void offlineAndReconnect() {
        Fixture f;
        Recorder recorder;
        listen(recorder);
        QCOMPARE(get(player, "PlaybackStatus").toString(), "Stopped");
        QCOMPARE(get(player, "CanControl").toBool(), true);
        for (const auto *name : {"CanPlay", "CanPause", "CanSeek", "CanGoNext", "CanGoPrevious"})
            QVERIFY2(!get(player, name).toBool(), name);
        QCOMPARE(metadata(), QVariantMap({{"mpris:trackid",
                                           QVariant::fromValue(QDBusObjectPath(
                                               "/org/mpris/MediaPlayer2/TrackList/NoTrack"))}}));
        const auto refused = call(player, "PlayPause");
        QCOMPARE(refused.type(), QDBusMessage::ErrorMessage);
        QCOMPARE(refused.errorName(), "org.freedesktop.DBus.Error.Failed");
        for (const auto *method : {"Play", "Pause", "Stop", "Next", "Previous"})
            QCOMPARE(call(player, method).type(), QDBusMessage::ReplyMessage);
        QCOMPARE(set("Volume", 0.5).type(), QDBusMessage::ReplyMessage);
        QVERIFY(f.source.commands.isEmpty());

        f.connect();
        f.track();
        QTRY_VERIFY(recorder.merged().value("CanPlay").toBool());
        QCOMPARE(get(player, "PlaybackStatus").toString(), "Playing");
        recorder.changes.clear();
        f.source.session.drop();
        // A change sent for the track can still arrive first.
        QTRY_COMPARE(recorder.merged().value("PlaybackStatus").toString(), "Stopped");
        auto offline = recorder.merged();
        QCOMPARE(offline.value("CanPlay").toBool(), false);
        QCOMPARE(qdbus_cast<QVariantMap>(offline.value("Metadata")).size(), 1);
        QVERIFY(f.source.commands.isEmpty());
        f.connect();
        f.track(Transport::Paused);
        QTRY_COMPARE(get(player, "PlaybackStatus").toString(), "Paused");
        QVERIFY(get(player, "CanPlay").toBool());
        ignore(recorder);
    }

    void metadataAndSignals() {
        Fixture f;
        Recorder recorder;
        listen(recorder);
        f.connect(false, 40);
        const auto timeline = f.track();
        QTRY_VERIFY(recorder.merged().contains("Metadata"));
        const auto data = metadata();
        const auto id = data.value("mpris:trackid").value<QDBusObjectPath>().path();
        QVERIFY(id.startsWith("/sillage/track/t"));
        QVERIFY(!id.startsWith("/org/mpris"));
        QCOMPARE(data.value("mpris:length").metaType(), QMetaType::fromType<qlonglong>());
        QCOMPARE(data.value("mpris:length").toLongLong(), 200 * second);
        QCOMPARE(data.value("xesam:title").toString(), "Title");
        QCOMPARE(data.value("xesam:artist").toStringList(), QStringList({"First", "Second"}));
        QCOMPARE(data.value("xesam:album").toString(), "Album");
        QVERIFY(!data.contains("mpris:artUrl"));
        QCOMPARE(get(player, "Volume").toDouble(), 0.4);
        QCOMPARE(get(player, "LoopStatus").toString(), "None");
        QCOMPARE(get(player, "Shuffle").toBool(), false);
        QCOMPARE(get(player, "CanSeek").toBool(), true);
        QCOMPARE(get(player, "CanPause").toBool(), false);
        QCOMPARE(get(player, "Position").toLongLong() / second, 10);

        settle();
        recorder.changes.clear();
        emit f.source.timeline(timeline);
        emit f.source.elapsed(11);
        settle();
        QVERIFY2(recorder.changes.isEmpty(), "Unchanged state must not be announced");
        auto paused = timeline;
        paused.state = Transport::Paused;
        emit f.source.timeline(paused);
        QTRY_COMPARE(recorder.changes.size(), 1);
        QCOMPARE(recorder.changes.first(), QVariantMap({{"PlaybackStatus", "Paused"}}));
        for (const auto &change : recorder.changes)
            QVERIFY(!change.contains("Position"));
        QVERIFY(recorder.invalidations.join("").isEmpty());

        recorder.changes.clear();
        auto moved = paused;
        moved.index = 9;
        emit f.source.timeline(moved);
        settle();
        QVERIFY2(recorder.changes.isEmpty(), "Shuffling or queue edits keep the track ID");
        auto other = moved;
        other.current.key = "library://track/8";
        emit f.source.timeline(other);
        QTRY_COMPARE(recorder.changes.size(), 1);
        const auto next = qdbus_cast<QVariantMap>(recorder.changes.first().value("Metadata"));
        QVERIFY(next.value("mpris:trackid").value<QDBusObjectPath>().path() != id);
        ignore(recorder);
    }

    void transport() {
        Fixture f;
        f.connect(false, 40);
        f.track();
        settle();
        QCOMPARE(call(player, "Pause").type(), QDBusMessage::ReplyMessage);
        QVERIFY2(f.source.commands.isEmpty(), "Outputs without pause ignore Pause");
        QCOMPARE(call(player, "PlayPause").type(), QDBusMessage::ReplyMessage);
        QCOMPARE(f.source.actions(), QList<Action>({Action::Toggle}));
        QCOMPARE(call(player, "Play").type(), QDBusMessage::ReplyMessage);
        QCOMPARE(f.source.actions().size(), 1);
        call(player, "Next");
        call(player, "Previous");
        call(player, "Stop");
        QCOMPARE(f.source.actions(),
                 QList<Action>({Action::Toggle, Action::Next, Action::Previous, Action::Stop}));
        f.source.commands.clear();
        QCOMPARE(set("Volume", 0.555).type(), QDBusMessage::ReplyMessage);
        set("Volume", 4.0);
        set("Volume", -1.0);
        set("LoopStatus", "Track");
        set("LoopStatus", "Playlist");
        set("LoopStatus", "Sometimes");
        set("Shuffle", true);
        set("Rate", 2.0);
        settle();
        const QList<QPair<Action, int>> expected{{Action::Volume, 56},
                                                 {Action::Volume, 100},
                                                 {Action::Volume, 0},
                                                 {Action::RepeatMode, int(Repeat::One)},
                                                 {Action::RepeatMode, int(Repeat::All)},
                                                 {Action::Shuffle, 1}};
        QCOMPARE(f.source.commands, expected);
        const auto open = call(player, "OpenUri", {"file:///tmp/a.flac"});
        QCOMPARE(open.errorName(), "org.freedesktop.DBus.Error.NotSupported");

        f.source.commands.clear();
        emit f.source.outputs({{"out", "Output", 40, true}});
        QTRY_VERIFY(get(player, "CanPause").toBool());
        call(player, "Pause");
        set("Rate", 0.0);
        auto paused = f.track(Transport::Paused);
        settle();
        call(player, "Pause");
        call(player, "Play");
        call(player, "PlayPause");
        QCOMPARE(f.source.actions(),
                 QList<Action>({Action::Pause, Action::Pause, Action::Play, Action::Toggle}));

        f.source.commands.clear();
        paused.state = Transport::Stopped;
        emit f.source.timeline(paused);
        settle();
        call(player, "Stop");
        QVERIFY2(f.source.commands.isEmpty(), "Stop is ignored while stopped");
        QCOMPARE(get(player, "PlaybackStatus").toString(), "Stopped");
        QVERIFY2(get(player, "CanPlay").toBool(), "A stopped queue item can resume");

        emit f.source.outputs({{"out", "Output", -1, true}});
        settle();
        set("Volume", 0.5);
        settle();
        QVERIFY2(f.source.commands.isEmpty(), "Unknown output volume is read-only");
        QCOMPARE(get(player, "Volume").toDouble(), 0.);
    }

    void seeking() {
        Fixture f;
        Recorder recorder;
        listen(recorder);
        f.connect(true);
        f.track(Transport::Paused, 10);
        settle();
        const auto id = metadata().value("mpris:trackid").value<QDBusObjectPath>();
        const QDBusObjectPath stale("/sillage/track/tstale");
        call(player, "SetPosition", {QVariant::fromValue(stale), 30 * second});
        call(player, "SetPosition", {QVariant::fromValue(id), -1LL});
        call(player, "SetPosition", {QVariant::fromValue(id), 201 * second});
        QVERIFY(f.source.commands.isEmpty());
        call(player, "SetPosition", {QVariant::fromValue(id), 30 * second + 600000});
        call(player, "SetPosition", {QVariant::fromValue(id), 200 * second});
        call(player, "Seek", {5 * second});
        call(player, "Seek", {-1000 * second});
        call(player, "Seek", {191 * second});
        call(player, "Seek", {std::numeric_limits<qlonglong>::min()});
        call(player, "Seek", {std::numeric_limits<qlonglong>::max()});
        const QList<QPair<Action, int>> expected{
            {Action::Seek, 31}, {Action::Seek, 200}, {Action::Seek, 15}, {Action::Seek, 0},
            {Action::Next, 0},  {Action::Seek, 0},   {Action::Next, 0}};
        QCOMPARE(f.source.commands, expected);
        settle();
        QVERIFY2(recorder.seeks.isEmpty(), "Seeked waits for the provider's position");

        emit f.source.elapsed(31);
        QTRY_COMPARE(recorder.seeks, QList<qlonglong>({31 * second}));
        emit f.source.elapsed(32);
        settle();
        QCOMPARE(recorder.seeks.size(), 1);
        auto playing = f.track(Transport::Playing, 32);
        emit f.source.elapsed(33);
        settle();
        QCOMPARE(recorder.seeks.size(), 1);
        emit f.source.elapsed(5);
        QTRY_COMPARE(recorder.seeks.size(), 2);
        QCOMPARE(recorder.seeks.last(), 5 * second);
        playing.current.key = "library://track/8";
        playing.position = 0;
        emit f.source.timeline(playing);
        settle();
        QVERIFY2(recorder.seeks.size() == 2, "A new track starts without Seeked");

        f.source.commands.clear();
        playing.current.duration = 0;
        emit f.source.timeline(playing);
        settle();
        QVERIFY(!get(player, "CanSeek").toBool());
        call(player, "Seek", {5 * second});
        QVERIFY(f.source.commands.isEmpty());
        ignore(recorder);
    }

    void artworkFiles() {
        QTemporaryDir dir;
        FakeNetwork network;
        ArtworkFiles::Limits limits;
        limits.files = 2;
        limits.bytes = 64 * 1024;
        limits.edge = 64;
        limits.timeoutMs = 100;
        const auto folder = dir.filePath("cache/artwork");
        ArtworkFiles art(&network, folder, limits);
        QSignalSpy changed(&art, &ArtworkFiles::changed);

        art.request("https://server.test/imageproxy/a?size=512");
        QCOMPARE(network.replies.size(), 1);
        QVERIFY(art.current().isEmpty());
        network.last()->respond(200, image(256));
        QCOMPARE(changed.size(), 1);
        const auto first = art.current();
        QVERIFY(first.isLocalFile());
        const QFileInfo file(first.toLocalFile());
        QCOMPARE(file.absolutePath(), QFileInfo(folder).absoluteFilePath());
        constexpr int mode = 0x7077; // Owner, group and other bits.
        QCOMPARE(file.permissions() & mode, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QCOMPARE(QFileInfo(folder).permissions() & mode,
                 QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QVERIFY(!file.fileName().contains("imageproxy"));
        const QImage stored(file.absoluteFilePath());
        QCOMPARE(stored.size(), QSize(64, 64));

        art.request("https://server.test/b");
        auto stale = network.last();
        QVERIFY(art.current().isEmpty());
        art.request("https://server.test/c");
        QVERIFY(stale->aborted);
        stale->respond(200, image(32));
        QVERIFY(art.current().isEmpty());
        network.last()->respond(200, image(32, true));
        QVERIFY(art.current().toLocalFile().endsWith(".png"));

        art.request("https://server.test/imageproxy/a?size=512");
        QCOMPARE(network.replies.size(), 3);
        QCOMPARE(art.current(), first);

        for (const auto &[source, status, body] :
             {std::tuple{"https://server.test/missing", 404, image(16)},
              std::tuple{"https://server.test/text", 200, QByteArray("<html>not an image</html>")},
              std::tuple{"https://server.test/huge", 200, QByteArray(limits.bytes + 1, 'x')}}) {
            art.request(source);
            auto reply = network.last();
            reply->respond(status, body);
            QVERIFY2(art.current().isEmpty(), source);
        }
        QCOMPARE(network.aborts.last(), "https://server.test/huge");

        art.request("https://server.test/slow");
        QTRY_COMPARE(network.aborts.last(), "https://server.test/slow");
        QVERIFY(art.current().isEmpty());

        art.request("");
        QVERIFY(art.current().isEmpty());
        art.request("ftp://server.test/a.jpg");
        art.request("file:///nonexistent/cover.jpg");
        QVERIFY(art.current().isEmpty());
        art.request(QUrl::fromLocalFile(file.absoluteFilePath()).toString());
        QCOMPARE(art.current(), first);
        art.request("https://server.test/d");
        network.last()->respond(200, image(16));
        const auto files = QDir(folder).entryList(QDir::Files);
        QVERIFY2(files.size() == 2, qPrintable(files.join(", ")));
        QVERIFY(files.contains(QFileInfo(art.current().toLocalFile()).fileName()));
    }

    void artworkMetadata() {
        QTemporaryDir dir;
        FakeNetwork network;
        auto art = new ArtworkFiles(&network, dir.filePath("art"));
        Fixture f(art);
        art->setParent(&f.playback);
        Recorder recorder;
        listen(recorder);
        f.connect();
        f.track(Transport::Playing, 10, "https://server.test/imageproxy/one");
        QTRY_VERIFY(recorder.merged().contains("Metadata"));
        QVERIFY(!metadata().contains("mpris:artUrl"));
        recorder.changes.clear();
        network.last()->respond(200, image(48));
        QTRY_COMPARE(recorder.changes.size(), 1);
        const auto data = qdbus_cast<QVariantMap>(recorder.changes.first().value("Metadata"));
        const QUrl url(data.value("mpris:artUrl").toString());
        QVERIFY(url.isLocalFile());
        QVERIFY(QFileInfo(url.toLocalFile()).isReadable());
        QCOMPARE(metadata().value("mpris:artUrl"), data.value("mpris:artUrl"));

        f.track(Transport::Playing, 10, "https://server.test/imageproxy/two", 4);
        settle();
        QVERIFY(!metadata().contains("mpris:artUrl"));
        f.source.session.drop();
        settle();
        QCOMPARE(network.aborts, QStringList({"https://server.test/imageproxy/two"}));
        QVERIFY(!metadata().contains("mpris:artUrl"));
        ignore(recorder);
    }
};

QTEST_GUILESS_MAIN(MprisTest)
#include "mpris.moc"
