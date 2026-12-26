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
    // What follows the artists under a cover.
    QString credited(QQuickItem *card) {
        auto *place = item("versionCredit", card);
        auto *text = place ? place->property("item").value<QObject *>() : nullptr;
        return place && place->isVisible() ? words(text) : QString();
    }
    // What can be read on a line of names, from left to right.
    struct Piece {
        QString text;
        qreal from = 0, to = 0;
        bool cut = false;
    };
    static QList<Piece> pieces(QQuickItem *line, QQuickItem *within = nullptr) {
        QList<Piece> found;
        for (auto *child : (within ? within : line)->childItems()) {
            if (!child->isVisible())
                continue;
            if (child->inherits("QQuickText") && !words(child).isEmpty()) {
                const auto from = child->mapToItem(line, QPointF()).x();
                found << Piece{words(child), from, from + child->width(),
                               child->property("truncated").toBool()};
            }
            found << pieces(line, child);
        }
        std::ranges::sort(found, {}, &Piece::from);
        return found;
    }
    // The first name of a line, which is a link or a text.
    static QObject *name(QQuickItem *line) {
        for (auto *child : line->childItems())
            if (auto *found = child->property("item").value<QObject *>())
                return found;
        return nullptr;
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

    void names_data() {
        QTest::addColumn<QVariantMap>("line");
        // Each name in its order, then what follows the artists.
        QTest::addColumn<QStringList>("artists");
        QTest::addColumn<QStringList>("rest");
        const auto name = [](const QString &title, const QString &key = "key") {
            return QVariantMap{{"title", title}, {"key", key}, {"kind", "artist"}};
        };
        const QVariantList two{name("Maison Nord"), name("Alma Rivière")},
            three{name("June Park"), name("U2"), name("Pacific Club")},
            unlinked{name("June Park", ""), name("U2"), name("Pacific Club", "")};
        const QVariantMap album{{"title", "Estuary"}, {"key", "album"}, {"kind", "album"}};
        const QStringList pair{"Maison Nord", "Alma Rivière"},
            trio{"June Park", "U2", "Pacific Club"};
        QTest::newRow("one") << QVariantMap{{"entry", QVariantMap{{"artist", "Alma Rivière"}}}}
                             << QStringList{"Alma Rivière"} << QStringList();
        QTest::newRow("two") << QVariantMap{{"entry", QVariantMap{{"artists", two}}}} << pair
                             << QStringList();
        QTest::newRow("a short one")
            << QVariantMap{{"entry", QVariantMap{{"artists", three}}}} << trio << QStringList();
        QTest::newRow("some without a page")
            << QVariantMap{{"entry", QVariantMap{{"artists", unlinked}}}} << trio << QStringList();
        QTest::newRow("album") << QVariantMap{{"entry",
                                               QVariantMap{{"artists", two}, {"album", album}}},
                                              {"showAlbum", true}}
                               << pair << QStringList{"  ·  ", "Estuary"};
        QTest::newRow("version") << QVariantMap{{"entry", QVariantMap{{"artists", two}}},
                                                {"version", "Live"}}
                                 << pair << QStringList{"  ·  ", "Live"};
        QTest::newRow("album and year")
            << QVariantMap{{"entry", QVariantMap{{"artists", two}, {"album", album}}},
                           {"showArtists", false},
                           {"showAlbum", true},
                           {"note", "2024"}}
            << QStringList() << QStringList{"Estuary", "  ·  2024"};
    }
    // Wherever the room ends, a comma or a dot stands between two names only, and dots tell that
    // names are left out. A name after the first one shows only when it can be read, and does not
    // keep the keyboard otherwise.
    void names() {
        QFETCH(QVariantMap, line);
        QFETCH(QStringList, artists);
        QFETCH(QStringList, rest);
        open();
        QQmlComponent component(engine.get(), QUrl("qrc:/ui/MediaCredits.qml"));
        const std::unique_ptr<QObject> made(
            component.createWithInitialProperties(line, qmlContext(window)));
        auto *credits = qobject_cast<QQuickItem *>(made.get());
        QVERIFY2(credits, qPrintable(component.errorString()));
        credits->setParentItem(window->contentItem());
        const int natural = qRound(credits->implicitWidth()), wide = natural + 80;
        QVERIFY(natural > 40);
        const auto links = shown("mediaCredit", credits);
        if (!links.isEmpty()) {
            links.last()->forceActiveFocus(Qt::TabFocusReason);
            QCOMPARE(window->activeFocusItem(), links.last());
        }

        QStringList narrowing;
        const auto look = [&](int width) {
            credits->setWidth(width);
            const auto shown = pieces(credits);
            QStringList text;
            for (const auto &piece : shown)
                text << piece.text + (piece.cut ? "|" : "");
            const auto all = text.join("");
            const auto place = QString("%1 px: %2").arg(width).arg(all);
            QVERIFY2(!shown.isEmpty(), qPrintable(place));
            QCOMPARE(credits->implicitWidth(), natural);
            const auto *focus = window->activeFocusItem();
            QVERIFY2(!focus || focus->isVisible(), qPrintable(place));
            const auto named = qMin(shown.size(), artists.size());
            const bool complete = named == artists.size();
            for (qsizetype at = 0; at < shown.size(); ++at) {
                const bool final = at + 1 == shown.size();
                const auto expected = at >= named      ? rest.value(at - named)
                                      : at + 1 < named ? artists[at] + ","
                                      : complete       ? artists[at]
                                                       : artists[at] + "…";
                QVERIFY2(shown[at].text == expected, qPrintable(place));
                QVERIFY2(!shown[at].cut || final, qPrintable(place));
                QVERIFY2(!final || shown[at].text != "  ·  ", qPrintable(place));
                QVERIFY2(shown[at].to <= (final ? width : shown[at + 1].from) + 1,
                         qPrintable(place));
                // The dot before a name counts with it.
                const auto from = shown[at && shown[at - 1].text == "  ·  " ? at - 1 : at].from;
                QVERIFY2(at == 0 || !shown[at].cut || shown[at].to - from >= 47, qPrintable(place));
            }
            if (!artists.isEmpty())
                QCOMPARE(attached(name(credits), "ToolTip.text"),
                         complete ? artists.first() : artists.join(", "));
            // A line that widens again shows what it did before.
            if (narrowing.size() <= wide - width)
                narrowing << all;
            QCOMPARE(all, narrowing.value(wide - width));
        };
        for (int step = 1 - wide; step < wide; ++step) {
            look(1 + qAbs(step));
            if (QTest::currentTestFailed())
                return;
        }
        QCOMPARE(pieces(credits).size(), artists.size() + rest.size());
        // Its own width is enough for all of it, but for a note.
        credits->setWidth(natural);
        QCOMPARE(pieces(credits).size(), artists.size() + rest.size() - line.contains("note"));
        QVERIFY(!pieces(credits).last().cut);
        // An entry without names takes no room.
        QVERIFY(credits->implicitHeight() > 0);
        credits->setProperty("entry", QVariantMap());
        credits->setProperty("version", QString());
        QCOMPARE(credits->implicitWidth(), 0);
        QCOMPARE(credits->implicitHeight(), 0);
    }

    // The dot between an artist and an album belongs to neither. Under the pointer, a name alone is
    // a link with a line under it. The dot stays level with a name in another script.
    void separator() {
        open();
        Timeline now;
        now.state = Transport::Playing;
        now.current = media("track", "Song");
        now.current.album = {"record", "河口", "album"};
        emit source->timeline(now);
        auto *dock = window->findChild<QQuickItem *>("playerDock");
        QTRY_COMPARE(shown("mediaCredit", dock).size(), 2);
        const auto links = shown("mediaCredit", dock);
        const auto level = [](QQuickItem *text) {
            return text->mapToScene({0, text->baselineOffset()}).y();
        };
        auto *dot = shown("albumCredit", dock).value(0)->childItems().value(0);
        QCOMPARE(words(dot), "  ·  ");
        QCOMPARE(level(dot), level(links[1]));
        const auto underlined = [&] {
            QStringList names;
            for (auto *link : links) {
                auto *text = link->property("contentItem").value<QObject *>();
                if (text->property("font").value<QFont>().underline())
                    names << words(text);
            }
            return names;
        };
        const auto artist = settled(links[0]), album = settled(links[1]);
        QVERIFY(album.left() - artist.right() > 10);
        const auto point = [&](double x) {
            QTest::mouseMove(window, QPointF(x, album.center().y()).toPoint());
        };
        point(album.center().x());
        QTRY_COMPARE(underlined(), QStringList{"河口"});
        point((artist.right() + album.left()) / 2);
        QTRY_COMPARE(underlined(), QStringList());
        point(artist.center().x());
        QTRY_COMPARE(underlined(), QStringList{"Artist"});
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
        QCOMPARE(attached(item("dockTitle"), "Accessible.name"), "Song (Live)");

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
