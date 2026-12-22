#include "fake_provider.h"
#include <QQmlIncubationController>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSettings>
#include <QTest>
#include <functional>
#include <memory>

// The pages of the library, with a scripted source.
class PagesTest : public QObject {
    Q_OBJECT

    std::unique_ptr<FakeProvider> source;
    std::unique_ptr<Interface> ui;
    std::unique_ptr<QQmlApplicationEngine> engine;
    QQuickWindow *window = nullptr;
    QObject *nav = nullptr;

    void open(const QSize &size = {1440, 900}, bool demo = false) {
        source = std::make_unique<FakeProvider>();
        source->defer = source->hasPanels = source->hasSearch = source->hasPlaylists = true;
        ui = std::make_unique<Interface>(*source);
        ui->system.setPreference("motion", "off");
        engine = std::make_unique<QQmlApplicationEngine>();
        ui->load(*engine, demo);
        QVERIFY(!engine->rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine->rootObjects().first());
        QVERIFY(window);
        window->resize(size);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        nav = window->findChild<QObject *>("navigation");
        QVERIFY(nav);
        if (!demo)
            ui->session.restore();
    }
    // Delegates belong to the visual tree, not to the object tree.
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
    // Qt prepares the next rows of a list in the background, and reports those that never get used.
    void settle() { QTRY_COMPARE(engine->incubationController()->incubatingObjectCount(), 0); }
    void visit(const QString &name, const QVariantMap &detail = {}) {
        settle();
        QVERIFY(QMetaObject::invokeMethod(nav, "visit", Q_ARG(QVariant, name),
                                          Q_ARG(QVariant, detail), Q_ARG(QVariant, "")));
    }
    void back() {
        settle();
        QVERIFY(QMetaObject::invokeMethod(nav, "back", Q_ARG(QVariant, false)));
    }
    void click(QQuickItem *target) {
        QVERIFY(target);
        QTest::mouseClick(
            window, Qt::LeftButton, Qt::NoModifier,
            target->mapToScene({target->width() / 2, target->height() / 2}).toPoint());
    }
    static QStringList titles(const Catalog &rows) {
        QStringList found;
        for (int row = 0; row < rows.count(); ++row)
            found << rows.at(row)["title"].toString();
        return found;
    }

    static Media artist(const QString &key) { return {key, "Name of " + key, "", "", "artist"}; }
    static Media release(const QString &title, const QString &type, int year,
                         const QString &date = {}) {
        Media album{"album-" + title, title, "Artist", "", "album"};
        album.albumType = type;
        album.year = year;
        album.releaseDate = date;
        return album;
    }
    static QList<Media> songs(int count) {
        QList<Media> rows;
        for (int i = 0; i < count; ++i)
            rows.append({"song-" + QString::number(i), "Song " + QString::number(i), "Artist", "",
                         "track", 60});
        return rows;
    }
    // What the source answers for an artist with everything.
    static QList<Media> discography() {
        return songs(20) + QList<Media>{release("Old", "album", 2001),
                                        release("Undated", "album", 0),
                                        release("New", "album", 2024, "2024-05-01"),
                                        release("Live", "live", 2010),
                                        release("Short", "ep", 2024, "2024-11-02"),
                                        release("Hit", "single", 1999)};
    }
    void openArtist(const QString &key, const QList<Media> &rows) {
        visit("detail", artist(key).view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, rows);
        QTRY_COMPARE(page()->objectName(), QString("artistPage"));
        QTRY_VERIFY(!nav->property("loading").toBool());
    }

  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SillageTests");
        QCoreApplication::setApplicationName("pages_test");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Enumerations");
    }
    void init() { QSettings().clear(); }
    void cleanup() {
        engine.reset();
        ui.reset();
        source.reset();
        window = nullptr;
        QSettings().clear();
    }

    void artistReleases() {
        open();
        openArtist("one", discography());
        // Newest first. A release without a date comes last, and singles have their own shelf.
        QCOMPARE(titles(ui->rail), QStringList({"New", "Live", "Old", "Undated"}));
        QCOMPARE(titles(ui->singles), QStringList({"Short", "Hit"}));
        QCOMPARE(ui->catalog.count(), 20);
        auto *latest = item("latestRelease");
        QVERIFY(latest);
        QCOMPARE(latest->property("entry").toMap()["title"].toString(), "Short");
        QTRY_VERIFY(item("albumShelf") && item("singleShelf"));

        // Nothing has a date, so no release is the latest one. Empty shelves leave no title.
        openArtist("two", songs(2) + QList<Media>{release("Undated", "", 0)});
        QTRY_COMPARE(titles(ui->rail), QStringList({"Undated"}));
        QTRY_VERIFY(!item("latestRelease"));
        QTRY_VERIFY(!item("singleShelf") && !item("peerShelf") && !item("artistStory"));
        QTRY_COMPARE(shown("mediaRow", page()).size(), 2);

        // A source that knows nothing leaves a page with a name and a word about it.
        openArtist("three", {});
        QTRY_VERIFY(item("artistStatus"));
        QTRY_VERIFY(!item("albumShelf") && shown("mediaRow", page()).isEmpty());
    }

    // The pictures decide the shape of the page, so it waits for them, but not for long.
    void artistPictures() {
        open();
        visit("detail", artist("one").view());
        QCOMPARE(page()->property("ready").toBool(), false);
        QVERIFY(!item("featuredDetails"));
        auto described = artist("one");
        described.wideArt = "qrc:/assets/art/3.jpg";
        described.biography = "Words";
        described.formed = 2016;
        emit source->mediaResolved(described);
        QTRY_VERIFY(item("featuredDetails"));
        QVERIFY(page()->property("wide").toBool());
        // The text does not come before the songs above it.
        QVERIFY(!item("artistStory"));
        source->answer(Section::Detail, discography());
        QTRY_VERIFY(item("artistStory"));

        // A photo that cannot be read gives the round header back.
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Cannot open: qrc:/missing.jpg"));
        described.key = "two";
        described.wideArt = "qrc:/missing.jpg";
        visit("detail", artist("two").view());
        emit source->mediaResolved(described);
        QTRY_VERIFY(!page()->property("wide").toBool());
        QTRY_VERIFY(item("featuredCover"));
        QCOMPARE(page()->property("backdrop").toString(), described.art);

        // The description does not arrive.
        visit("detail", artist("three").view());
        QCOMPARE(page()->property("ready").toBool(), false);
        QTRY_VERIFY_WITH_TIMEOUT(page()->property("ready").toBool(), 1000);
        QVERIFY(!page()->property("wide").toBool());
    }

    // The most played songs give their name to the section, and a slow service completes the page.
    void topTracks() {
        open();
        visit("detail", artist("one").view());
        QTRY_VERIFY(source->history.contains(Section::Detail));
        emit source->mediaResolved(artist("one"));
        source->answer(Section::Detail, songs(3), true);
        QTRY_VERIFY(item("songsHead"));
        QCOMPARE(item("songsHead")->property("text").toString(), "Tracks");
        QVERIFY(nav->property("loading").toBool());
        auto rows = discography();
        for (int i = 0; i < 10; ++i)
            rows[i].popular = true;
        source->answer(Section::Detail, rows);
        QTRY_COMPARE(item("songsHead")->property("text").toString(), "Top tracks");
        QVERIFY(!nav->property("loading").toBool());
        QCOMPARE(ui->catalog.count(), 20);
        QCOMPARE(ui->rail.count(), 4);
    }

    // A link knows little about its album. The page starts with the picture of the song that led to
    // it, and the source completes the rest.
    void albumFromALink() {
        open();
        auto song = songs(1).first();
        song.art = "qrc:/assets/art/2.jpg";
        song.album = {"linked", "Estuary", "album"};
        visit("tracks");
        QTRY_VERIFY(source->history.contains(Section::Tracks));
        source->answer(Section::Tracks, {song});
        QQuickItem *link = nullptr;
        QTRY_VERIFY([&] {
            for (auto *credit : shown("mediaCredit", page()))
                if (credit->property("label") == "Estuary")
                    link = credit;
            return link;
        }());
        click(link);
        QTRY_COMPARE(nav->property("detail").toMap()["key"].toString(), "linked");
        QTRY_VERIFY(item("featuredCover"));
        const auto cover = [&] {
            for (auto *child : item("featuredCover")->childItems())
                if (child->property("art").isValid())
                    return child->property("art").toString();
            return QString();
        };
        QCOMPARE(cover(), song.art);
        auto record = release("Estuary", "album", 2019);
        record.key = "linked";
        record.art = "qrc:/assets/art/5.jpg";
        record.artists = {{"alma", "Alma", "artist"}};
        emit source->mediaResolved(record);
        QTRY_COMPARE(cover(), record.art);
        const auto facts = [&] {
            QStringList words;
            const std::function<void(QQuickItem *)> read = [&](QQuickItem *from) {
                for (auto *child : from->childItems()) {
                    const auto text = child->property("text").toString();
                    if (child->isVisible() && !text.isEmpty() && !words.contains(text))
                        words << text;
                    read(child);
                }
            };
            read(item("featuredDetails"));
            return words;
        };
        QTRY_VERIFY(facts().contains("Alma") && facts().contains("2019"));
        // What is known shows at once. The whole album takes its place later.
        source->answer(Section::Detail, songs(1), true);
        QTRY_COMPARE(page()->property("count").toInt(), 1);
        source->answer(Section::Detail, songs(12));
        QTRY_COMPARE(page()->property("count").toInt(), 12);
        QVERIFY(!nav->property("loading").toBool());
        // A record without a picture leaves the one of the song.
        record.art.clear();
        emit source->mediaResolved(record);
        QTRY_COMPARE(cover(), song.art);
    }

    void artistParts() {
        open();
        openArtist("one", discography());
        auto *view = page();
        QTRY_COMPARE(shown("mediaRow", view).size(), 8);
        const auto requests = source->requests.size();
        view->setProperty("contentY", 150);
        click(item("seeAll", view));
        QTRY_COMPARE(page()->objectName(), QString("trackPage"));
        QCOMPARE(page()->property("count").toInt(), 20);
        QCOMPARE(nav->property("part").toString(), "tracks");
        // The same answer serves both pages, and going back returns to the same place.
        QCOMPARE(source->requests.size(), requests);
        back();
        QTRY_COMPARE(page()->objectName(), QString("artistPage"));
        QTRY_COMPARE(page()->property("contentY").toInt(), 150);
        QCOMPARE(ui->catalog.count(), 20);

        auto part = nav->property("detail").toMap();
        part["part"] = "singles";
        visit("detail", part);
        QTRY_COMPARE(page()->objectName(), QString("libraryGrid"));
        QTRY_COMPARE(page()->property("count").toInt(), 2);
        // Another artist starts from nothing.
        openArtist("two", songs(3));
        QCOMPARE(ui->singles.count(), 0);
        QCOMPARE(ui->catalog.count(), 3);
        back();
        QTRY_COMPARE(nav->property("part").toString(), "singles");
        source->answer(Section::Detail, discography());
        QTRY_COMPARE(page()->property("count").toInt(), 2);
    }

    void similarArtists() {
        open();
        openArtist("one", discography());
        QCOMPARE(source->similarTo, QStringList({"one"}));
        const int ticket = source->similarTicket;
        emit source->similarFound(ticket, {artist("one"), artist("near"), artist("far")});
        // The artist is not close to themself.
        QTRY_COMPARE(titles(ui->peers), QStringList({"Name of near", "Name of far"}));
        QTRY_VERIFY(item("peerShelf"));
        // A change of the library does not ask again.
        emit source->libraryChanged();
        QTRY_VERIFY(source->history.contains(Section::Detail));
        source->answer(Section::Detail, discography());
        QTRY_VERIFY(!nav->property("loading").toBool());
        QCOMPARE(source->similarTo, QStringList({"one"}));
        QCOMPARE(ui->peers.count(), 2);
        // A late answer does not reach another artist.
        openArtist("two", songs(3));
        emit source->similarFound(ticket, {artist("near")});
        QCOMPARE(ui->peers.count(), 0);
        QCOMPARE(source->similarTo, QStringList({"one", "two"}));
    }

    // What the keyboard reaches comes into view, between the toolbar and the player.
    void artistKeyboard() {
        open({900, 580});
        openArtist("one", discography());
        auto *view = page();
        auto *card = item("latestRelease");
        QVERIFY(card);
        card->forceActiveFocus(Qt::TabFocusReason);
        for (int step = 0; step < 60; ++step) {
            QTest::keyClick(window, Qt::Key_Tab);
            auto *focus = window->activeFocusItem();
            QVERIFY(focus);
            if (!view->isAncestorOf(focus))
                continue;
            const auto top = focus->mapToItem(view, {0, 0}).y();
            QVERIFY2(top >= 0 && top + qMin(focus->height(), 200.) <= view->height(),
                     qPrintable(QString("%1 at %2").arg(focus->objectName()).arg(top)));
        }
    }
};

QTEST_MAIN(PagesTest)
#include "pages.moc"
