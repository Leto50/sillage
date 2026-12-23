#include "fake_provider.h"
#include "settled.h"
#include <QFontMetricsF>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <memory>

// The version of a title, such as "Live", wherever the title shows.
class VersionsTest : public QObject {
    Q_OBJECT

    std::unique_ptr<FakeProvider> source;
    std::unique_ptr<Interface> ui;
    std::unique_ptr<QQmlApplicationEngine> engine;
    QQuickWindow *window = nullptr;
    QObject *nav = nullptr;

    void open(const QSize &size = {1440, 900}) {
        source = std::make_unique<FakeProvider>();
        source->defer = source->hasPanels = source->hasSearch = source->selectable = true;
        ui = std::make_unique<Interface>(*source);
        ui->system.setPreference("motion", "off");
        engine = std::make_unique<QQmlApplicationEngine>();
        ui->load(*engine, false);
        QVERIFY(!engine->rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine->rootObjects().first());
        QVERIFY(window);
        window->resize(size);
        QVERIFY(focused(window));
        nav = window->findChild<QObject *>("navigation");
        QVERIFY(nav);
        ui->session.restore();
    }
    // What is on screen under this name, popups included.
    QList<QQuickItem *> shown(const QString &name, QQuickItem *from = nullptr) {
        QList<QQuickItem *> items;
        for (auto *item : (from ? from : window->contentItem())->childItems()) {
            if (item->objectName() == name && item->isVisible() && item->height() > 0)
                items << item;
            items << shown(name, item);
        }
        return items;
    }
    QQuickItem *item(const QString &name, QQuickItem *from = nullptr) {
        return shown(name, from).value(0);
    }
    QQuickItem *page() {
        return window->findChild<QObject *>("pageContent")->property("item").value<QQuickItem *>();
    }
    static QString words(QObject *text) {
        return text ? text->property("text").toString() : QString();
    }
    static QString attached(QObject *item, const char *name) {
        return QQmlProperty(item, name, qmlContext(item)).read().toString();
    }
    static bool cut(QObject *title) {
        QVariant answer;
        QMetaObject::invokeMethod(title, "cut", Q_RETURN_ARG(QVariant, answer));
        return answer.toBool();
    }
    // A list keeps the rows that it no longer shows, so the first one is not always the right one.
    QQuickItem *titled(const QString &title) {
        for (auto *found : shown("trackTitle"))
            if (words(found) == title)
                return found;
        return nullptr;
    }
    // Titles with what follows them on their line, from top to bottom.
    QStringList lines(const QString &name, QQuickItem *from = nullptr) {
        QMap<qreal, QString> found;
        for (auto *title : shown(name, from))
            found.insert(title->mapToScene({}).y(),
                         words(title) + "|" + words(item("titleVersion", title)));
        return found.values();
    }
    // What follows the artists under a cover, without its separator.
    QString credited(QQuickItem *card) {
        auto *place = item("versionCredit", card);
        auto *text = place ? place->property("item").value<QObject *>() : nullptr;
        return words(text).section("·", 1).trimmed();
    }
    void visit(const QString &name, const QVariantMap &detail = {}) {
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, name),
                                          Q_ARG(QVariant, detail), Q_ARG(QVariant, "")));
    }
    void answer(Section section, const QList<Media> &rows) {
        QTRY_VERIFY(source->history.contains(section));
        source->answer(section, rows);
    }
    static Media media(const QString &kind, const QString &title, const QString &version = {},
                       int year = 0) {
        Media found{kind + title + version + QString::number(year), title, "Artist", "", kind};
        found.artists = {{"artist", "Artist", "artist"}};
        found.version = version;
        found.year = year;
        if (kind == "track")
            found.duration = 60;
        if (kind == "album")
            found.albumType = version.endsWith("Single") ? "single" : "album";
        return found;
    }

  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SillageTests");
        QCoreApplication::setApplicationName("versions_test");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Enumerations");
    }
    void cleanup() {
        engine.reset();
        ui.reset();
        source.reset();
        window = nullptr;
        QSettings().clear();
    }

    void rows_data() {
        QTest::addColumn<QString>("title");
        // What a title made for the test leaves of its column.
        QTest::addColumn<int>("room");
        QTest::addColumn<QString>("version");
        QTest::addColumn<bool>("visible");
        QTest::addColumn<bool>("shortened");
        const QString edition = "Fiftieth Anniversary Edition";
        QTest::newRow("beside the title") << "Song" << 0 << "Live" << true << false;
        QTest::newRow("none") << "Song" << 0 << "" << false << false;
        QTest::newRow("words written from the right") << "أغنية" << 0 << "Live" << true << false;
        QTest::newRow("cut first") << "" << 100 << edition << true << true;
        QTest::newRow("too little room") << "" << 34 << edition << false << true;
        QTest::newRow("room for a short one") << "" << 50 << "Live" << true << false;
        QTest::newRow("long title") << "" << -40 << "Live" << false << true;
    }
    // A version follows its title on the line. The title keeps its place, and the tooltip has the
    // whole text.
    void rows() {
        QFETCH(QString, title);
        QFETCH(int, room);
        QFETCH(QString, version);
        QFETCH(bool, visible);
        QFETCH(bool, shortened);
        open();
        visit("tracks");
        answer(Section::Tracks, {media("track", "Any")});
        QTRY_VERIFY(titled("Any"));
        settled(titled("Any"));
        const auto column = titled("Any")->parentItem()->width();
        const QFontMetricsF metrics(titled("Any")->property("font").value<QFont>());
        while (room && metrics.horizontalAdvance(title + "n") <= column - room)
            title += "n";
        ui->catalog.replace({media("track", title, version).view()});
        QTRY_VERIFY(titled(title));
        settled(titled(title));

        auto *name = titled(title);
        QCOMPARE(name->width(), qMin(name->property("natural").toReal(), column));
        QCOMPARE(name->property("truncated").toBool(), room < 0);
        QCOMPARE(cut(name), shortened);
        const auto whole = version.isEmpty() ? title : title + " (" + version + ")";
        QCOMPARE(attached(name, "ToolTip.text"), whole);
        QCOMPARE(attached(name->parentItem()->parentItem(), "Accessible.name"), whole);

        auto *after = item("titleVersion", name);
        QCOMPARE(!!after, visible);
        if (!visible)
            return;
        QCOMPARE(words(after), version);
        QCOMPARE(after->property("truncated").toBool(), shortened);
        QVERIFY(after->x() > name->property("contentWidth").toReal());
        QVERIFY(after->x() + after->width() <= name->width());
        QCOMPARE(qRound(after->y() + after->baselineOffset()), qRound(name->baselineOffset()));
        QCOMPARE(name->property("effectiveHorizontalAlignment").toInt(), int(Qt::AlignLeft));
        QVERIFY(after->property("color") != name->property("color"));
    }

    // A column that narrows takes the room of the version first, then gives it back.
    void narrowed() {
        open();
        visit("tracks");
        const QString brief = "Song", filling(20, 'n');
        answer(Section::Tracks, {media("track", brief, "Fiftieth Anniversary Edition"),
                                 media("track", filling, "Live")});
        QTRY_VERIFY(titled(brief) && titled(filling));
        const auto version = [&](const QString &title) {
            auto *name = titled(title);
            settled(name);
            return !item("titleVersion", name) ? "none" : cut(name) ? "cut" : "whole";
        };
        for (const auto expected : {"whole", "cut", "whole"}) {
            const bool narrow = qstrcmp(expected, "cut") == 0;
            nav->setProperty("panel", narrow);
            QVERIFY(resized(window, narrow ? QSize(900, 580) : QSize(1440, 900)));
            QTRY_COMPARE(version(brief), expected);
            QTRY_COMPARE(version(filling), narrow ? "none" : "whole");
        }
    }

    // Under a cover, the version follows the year. Some sources repeat there that a release is a
    // single.
    void releases() {
        open({1892, 1004});
        visit("detail", media("artist", "Artist").view());
        answer(Section::Detail,
               {media("album", "Tides", "Deluxe Edition", 2020), media("album", "Tides", "", 2019),
                media("album", "Unplugged", "Live"), media("album", "Hit", "Single", 1999),
                media("album", "Hit", "Remix - Single", 1998)});
        QTRY_VERIFY(item("albumShelf") && item("singleShelf"));
        const auto notes = [&](const QString &shelf) {
            QStringList found;
            for (auto *note : shown("cardNote", item(shelf)))
                found << words(note);
            return found;
        };
        QTRY_COMPARE(notes("albumShelf"),
                     QStringList({"2020  ·  Deluxe Edition", "2019", "Album  ·  Live"}));
        QTRY_COMPARE(notes("singleShelf"), QStringList({"1999", "1998  ·  Remix"}));
        QCOMPARE(attached(item("latestRelease"), "Accessible.name"), "Tides (Deluxe Edition)");
        QCOMPARE(words(item("latestReleaseKind")), "Album  ·  Deluxe Edition");
    }

    // In the library, it follows the artists, who give nothing up for it.
    void library() {
        open({1892, 1004});
        auto crowded = media("album", "Tides", "Deluxe Edition", 2018);
        crowded.artists = {{"artist", "A quartet with a name as long as its career", "artist"}};
        visit("albums");
        answer(Section::Albums,
               {media("album", "Tides", "Live", 2021), media("album", "Tides", "Single", 2020),
                media("album", "Tides", "Fiftieth Anniversary Edition", 2019), crowded});
        QTRY_COMPARE(page()->property("count").toInt(), 4);
        QTRY_COMPARE(shown("mediaCredit", page()).size(), 4);
        const auto artists = shown("mediaCredit", page());
        const QStringList versions{"Live", "", "Fiftieth Anniversary Edition", ""};
        for (int at = 0; at < artists.size(); ++at) {
            auto *line = artists[at]->parentItem()->parentItem();
            settled(line);
            QCOMPARE(credited(line), versions[at]);
            auto *name = artists[at]->property("contentItem").value<QQuickItem *>();
            QCOMPARE(name->property("truncated").toBool(), at == 3);
            if (auto *place = item("versionCredit", line))
                QVERIFY(place->x() + place->width() <= line->width() + 1);
        }
    }

    void header_data() {
        QTest::addColumn<QSize>("size");
        QTest::newRow("wide") << QSize(1440, 900);
        QTest::newRow("smallest") << QSize(900, 580);
    }
    // A page gives it a line between the name and the facts. A link to an album does not know it,
    // so it comes with the answer of the source.
    void header() {
        QFETCH(QSize, size);
        open(size);
        const auto album = media("album", "Tides", "Deluxe Edition", 2020);
        auto link = album;
        link.version.clear();
        visit("detail", link.view());
        answer(Section::Detail, {media("track", "Song")});
        QTRY_VERIFY(item("playEntity", page()));
        QVERIFY(!item("featuredVersion"));
        // The buttons stay in line with the end of the cover.
        const auto aligned = [&] {
            return qAbs(settled(item("playEntity", page())).bottom() -
                        settled(item("featuredCover")).bottom()) <= 1;
        };
        QVERIFY(aligned());
        emit source->mediaResolved(album);
        QTRY_COMPARE(words(item("featuredVersion")), "Deluxe Edition");
        QVERIFY(aligned());
        const auto line = settled(item("featuredVersion"));
        QVERIFY(line.top() > settled(item("featuredDetails")).top());
        QVERIFY(line.bottom() <= settled(item("mediaCredit", item("featuredDetails"))).top() + 1);

        visit("detail", media("album", "Hit", "Single", 1999).view());
        answer(Section::Detail, {media("track", "Hit")});
        QTRY_VERIFY(!item("featuredVersion"));
        visit("detail", media("track", "Song", "Live").view());
        QTRY_COMPARE(words(item("featuredVersion")), "Live");
    }

    // The player, the right panel, the fullscreen card and both queues.
    void player() {
        open();
        emit source->outputs({{"speaker", "Speaker", 50, true}});
        emit source->session.outputRequested("speaker");
        Timeline song;
        song.state = Transport::Playing;
        song.current = media("track", "Song", "Live");
        song.index = 0;
        emit source->timeline(song);
        emit source->queued({{song.current, 0, "0", "speaker", "q"},
                             {media("track", "Next", "Remix"), 1, "1", "speaker", "q"},
                             {media("track", "Last"), 2, "2", "speaker", "q"}});
        QTRY_VERIFY(item("dockTitle"));
        QTRY_COMPARE(words(item("titleVersion", item("dockTitle"))), "Live");
        auto *toggle = item("dockTitle")->property("item").value<QQuickItem *>();
        QCOMPARE(attached(toggle, "Accessible.name"), "Toggle playback for Song (Live)");

        QVERIFY(QMetaObject::invokeMethod(nav, "showQueue"));
        QTRY_COMPARE(lines("panelTitle"), QStringList{"Song|Live"});
        QTRY_COMPARE(lines("trackTitle", item("queueList")), (QStringList{"Next|Remix", "Last|"}));

        window->setProperty("immersive", true);
        QTRY_COMPARE(lines("immersiveTitle"), QStringList{"Song|Live"});
        // A song without a cover has its name on the scene.
        QCOMPARE(words(item("immersiveCredit")), "Artist  ·  Live");
        QVERIFY(item("immersivePlayer")->setProperty("queue", true));
        QTRY_COMPARE(lines("trackTitle", item("immersivePlayer")),
                     (QStringList{"Song|Live", "Next|Remix", "Last|"}));

        song.current = media("track", "Song");
        emit source->timeline(song);
        QTRY_COMPARE(lines("immersiveTitle"), QStringList{"Song|"});
        window->setProperty("immersive", false);
        QTRY_COMPARE(lines("panelTitle"), QStringList{"Song|"});
        QVERIFY(!item("titleVersion", item("dockTitle")));
    }

    // Suggestions, the closest result and the head of a menu.
    void search() {
        open();
        QTest::keyClick(window, Qt::Key_K, Qt::ControlModifier);
        for (char key : QByteArray("song"))
            QTest::keyClick(window, key);
        QTRY_VERIFY(source->tickets.contains(Section::Search));
        emit source->results(
            source->tickets[Section::Search],
            {media("track", "Song", "Live"), media("album", "Songbook", "Single", 2020)}, false);
        QTRY_COMPARE(lines("suggestionTitle"), (QStringList{"Song|Live", "Songbook|"}));
        QVERIFY(attached(item("suggestion"), "Accessible.name").startsWith("Song (Live), "));
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(item("topMatch"));
        QTRY_COMPARE(credited(item("topMatch")), "Live");
        QCOMPARE(attached(item("topMatch"), "Accessible.name"), "Song (Live)");
        QTRY_VERIFY(!item("suggestionTitle"));
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier,
                          settled(item("topMatchTitle")).center().toPoint());
        QTRY_VERIFY(item("menuSubject"));
        QCOMPARE(words(item("titleVersion", item("menuSubject"))), "Live");
    }
};

QTEST_MAIN(VersionsTest)
#include "versions.moc"
