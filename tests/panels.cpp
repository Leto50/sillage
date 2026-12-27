#include "fake_provider.h"
#include "settled.h"
#include <QFont>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QTextLayout>
#include <memory>

// The panel on the right: the song that plays, then the queue or the lyrics.
struct App {
    FakeProvider source;
    std::unique_ptr<Interface> ui;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    QObject *nav = nullptr;
    QQuickItem *panel = nullptr;

    bool start(const QSize &size, const QVariantMap &looks = {}) {
        source.defer = true;
        source.hasPanels = source.hasLyrics = source.hasSeeking = source.selectable = true;
        ui = std::make_unique<Interface>(source);
        ui->system.setPreference("motion", "off");
        for (auto look = looks.cbegin(); look != looks.cend(); ++look)
            ui->system.setPreference(look.key(), look.value());
        ui->load(engine, false);
        if (engine.rootObjects().isEmpty())
            return false;
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        if (!window)
            return false;
        window->resize(size);
        if (!QTest::qWaitForWindowExposed(window))
            return false;
        ui->session.restore();
        emit source.outputs({{"speaker", "Speaker", 50, true}});
        emit source.session.outputRequested("speaker");
        nav = window->findChild<QObject *>("navigation");
        panel = window->findChild<QQuickItem *>("rightPanel");
        return nav && panel;
    }
    bool open(const char *view) {
        return QMetaObject::invokeMethod(nav, view) && QTest::qWaitFor([this] {
                   return panel->width() > 0 &&
                          panel->width() == qRound(panel->property("fullWidth").toReal());
               });
    }
    // The first visible item with this name inside the panel.
    QQuickItem *item(const QString &name, QQuickItem *from = nullptr) const {
        for (auto *child : (from ? from : panel)->childItems()) {
            if (!child->isVisible())
                continue;
            if (child->objectName() == name)
                return child;
            if (auto *match = item(name, child))
                return match;
        }
        return nullptr;
    }
    // What this part of the panel says, from top to bottom.
    QStringList says(const QString &name) const {
        QMap<qreal, QString> found;
        auto *root = item(name);
        for (auto *text : root ? root->findChildren<QQuickItem *>() : QList<QQuickItem *>())
            if (text->isVisible() && text->property("lineCount").isValid() &&
                !text->property("text").toString().isEmpty())
                found.insert(area(text).top(), text->property("text").toString());
        return found.values();
    }
    static QRectF area(QQuickItem *item) { return item->mapRectToScene(item->boundingRect()); }
    bool click(const QString &name) {
        auto *target = item(name);
        if (!target)
            return false;
        const auto spot = settled(target).center().toPoint();
        QTest::mouseMove(window, spot);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, spot);
        return true;
    }
    void play(const QString &title, Transport state = Transport::Paused) {
        Timeline song;
        song.state = state;
        if (!title.isEmpty()) {
            song.current = {title, title, "Artist", "", "track", 600};
            song.current.artists = {{"artist", "Artist", "artist"}};
        }
        emit source.timeline(song);
        emit source.queued({});
    }
    QQuickItem *lines() const { return item("lyricsList"); }
    // A verse of the lyrics, and its words.
    QQuickItem *line(int index) const {
        QQuickItem *found = nullptr;
        if (auto *list = lines())
            QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, found),
                                      Q_ARG(int, index));
        return found;
    }
    QQuickItem *words(int index) const {
        auto *verse = line(index);
        for (auto *child : verse ? verse->childItems() : QList<QQuickItem *>())
            if (child->property("lineCount").isValid())
                return child;
        return nullptr;
    }
    // Sings one line each second.
    bool sing(const QStringList &verses) {
        QString text;
        for (int at = 0; at < verses.size(); ++at)
            text += QString("[%1:%2.00]%3\n")
                        .arg((at + 1) / 60, 2, 10, QChar('0'))
                        .arg((at + 1) % 60, 2, 10, QChar('0'))
                        .arg(verses[at]);
        if (source.lyricTickets.isEmpty())
            return false;
        emit source.lyricsFound(source.lyricTickets.last(), LyricsFormat::fromLrc(text, 600000));
        return QTest::qWaitFor(
            [&] { return lines() && lines()->property("count").toInt() == verses.size(); });
    }
    void reach(int index) {
        emit source.elapsed(index + 1.5);
        QTRY_COMPARE(ui->lyrics.current(), index);
        QTRY_VERIFY(words(index));
    }
};

class PanelTests : public QObject {
    Q_OBJECT

    // Where each row of these words starts, with the size they are drawn at.
    static QList<int> rows(QQuickItem *words) {
        QTextOption option;
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        QTextLayout layout(words->property("text").toString(),
                           words->property("font").value<QFont>());
        layout.setTextOption(option);
        const auto width = words->width() - words->property("leftPadding").toReal() -
                           words->property("rightPadding").toReal();
        QList<int> starts;
        layout.beginLayout();
        for (auto row = layout.createLine(); row.isValid(); row = layout.createLine()) {
            row.setLineWidth(width);
            starts << row.textStart();
        }
        layout.endLayout();
        return starts;
    }
    static QStringList numbered(int count) {
        QStringList verses;
        for (int at = 0; at < count; ++at)
            verses << QString("Synthetic verse %1%2")
                          .arg(at)
                          .arg(at % 3 ? "" : " that needs a second row of words");
        return verses;
    }

  private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SillageTests");
        QCoreApplication::setApplicationName("panels_test");
        QQuickStyle::setStyle("Basic");
        qmlRegisterUncreatableType<Provider>("Sillage", 1, 0, "Source", "Enumerations");
    }
    void init() { QSettings().clear(); }
    void cleanupTestCase() { QSettings().clear(); }

    // With nothing to list, the panel says why.
    void rest() {
        App app;
        QVERIFY(app.start({1440, 900}));
        QVERIFY(app.open("showQueue"));
        QTRY_COMPARE(app.says("queueRest"), QStringList{"The queue is empty"});
        QVERIFY(!app.item("panelSong"));
        QVERIFY(app.open("showLyrics"));
        QTRY_COMPARE(app.says("lyricsState"),
                     (QStringList{"Nothing is playing", "Lyrics will appear here."}));
        QVERIFY(app.source.lyricTickets.isEmpty());

        app.play("Song");
        QTRY_VERIFY(app.item("panelSong"));
        QTRY_COMPARE(app.says("lyricsState"), QStringList{"Loading lyrics…"});
        QCOMPARE(app.source.lyricTickets.size(), 1);
        // The source has none, then has some.
        emit app.source.lyricsFound(app.source.lyricTickets.last(), {});
        QTRY_COMPARE(app.says("lyricsState"),
                     (QStringList{"No lyrics are available for this track.", "Try again"}));
        QVERIFY(app.click("lyricsRetry"));
        QTRY_COMPARE(app.source.lyricTickets.size(), 2);
        QVERIFY(app.sing(numbered(4)));
        QTRY_VERIFY(!app.item("lyricsState"));

        QVERIFY(app.open("showQueue"));
        QTRY_COMPARE(app.says("queueRest"), QStringList{"No upcoming tracks"});
    }
    // The cover at the top of the panel pauses the song, its title leads to its page, and it has
    // its own menu.
    void song() {
        App app;
        QVERIFY(app.start({1440, 900}));
        app.play("Song", Transport::Playing);
        QVERIFY(app.open("showQueue"));
        QTRY_VERIFY(app.item("panelTitle"));
        QCOMPARE(app.item("panelTitle")->property("text").toString(), "Song");
        QTRY_VERIFY(app.item("panelToggle"));
        QCOMPARE(app.item("panelToggle")->opacity(), 0.0);
        QVERIFY(!app.item("mediaOverflow", app.item("panelSong")));
        // Only the words lead there, not the empty line after them.
        QVERIFY(app.item("panelTitle")->width() < App::area(app.item("panelSong")).width() / 2);
        QVERIFY(app.click("panelToggle"));
        QCOMPARE(app.source.actions, QList<Action>{Action::Toggle});
        QTRY_COMPARE(app.item("panelToggle")->opacity(), 1.0);
        QCOMPARE(app.item("panelToggle")->property("glyph").toString(), "pause");
        QVERIFY(app.click("panelTitle"));
        QCOMPARE(app.source.actions.size(), 1);
        auto *nav = app.window->findChild<QObject *>("navigation");
        QTRY_COMPARE(nav->property("page").toString(), "track");
        QCOMPARE(nav->property("detail").toMap()["title"].toString(), "Song");
        // The panel stays beside the page.
        QVERIFY(app.item("panelSong"));

        auto *menu = app.window->findChild<QObject *>("mediaMenu");
        QVERIFY(menu && app.click("mediaOverflow"));
        QTRY_VERIFY(menu->property("opened").toBool());
        QCOMPARE(menu->property("item").toMap()["title"].toString(), "Song");
        QTest::keyClick(app.window, Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QCOMPARE(app.source.actions.size(), 1);
    }
    void stops() {
        App app;
        QVERIFY(app.start({1440, 900}));
        app.play("Song", Transport::Playing);
        QList<QueueItem> upcoming;
        for (int at = 1; at < 4; ++at)
            upcoming << QueueItem{{QString::number(at), "Next", "Artist", "", "track", 60},
                                  at,
                                  QString::number(at),
                                  "speaker",
                                  "q",
                                  true};
        emit app.source.queued(upcoming);
        QVERIFY(app.open("showQueue"));
        QTRY_VERIFY(app.item("queueList"));
        auto *list = app.item("queueList");
        QTRY_COMPARE(list->property("count").toInt(), 3);
        QTRY_VERIFY(!app.item("queueRest"));
        const auto top = App::area(list).top();
        Output speaker{"speaker", "Speaker", 50, true};
        speaker.stopsAfterCurrent = true;
        emit app.source.outputs({speaker});
        QTRY_VERIFY(App::area(list).top() > top);
        speaker.stopsAfterCurrent = false;
        emit app.source.outputs({speaker});
        QTRY_COMPARE(App::area(list).top(), top);
    }

    void ends_data() {
        QTest::addColumn<QString>("style");
        QTest::addColumn<QString>("position");
        QTest::newRow("floating") << "floating" << "bottom";
        QTest::newRow("fixed, bottom") << "fixed" << "bottom";
        QTest::newRow("fixed, top") << "fixed" << "top";
    }
    // Nothing marks the place where a fixed player hides the rest of the queue: a row that does not
    // fit fades there. Everywhere else the list ends with its panel, and its rows stay as they are.
    void ends() {
        QFETCH(QString, style);
        QFETCH(QString, position);
        App app;
        app.source.hasReordering = true;
        QVERIFY(app.start({1440, 900}, {{"playerStyle", style}, {"playerPosition", position}}));
        app.play("Song", Transport::Playing);
        QList<QueueItem> upcoming;
        for (int at = 1; at < 31; ++at) {
            const auto id = QString::number(at);
            upcoming << QueueItem{
                {id, "Next " + id, "Artist", "", "track", 60}, at, id, "speaker", "q", true};
        }
        emit app.source.queued(upcoming);
        QVERIFY(app.open("showQueue"));
        QTRY_VERIFY(app.item("queueList"));
        auto *list = app.item("queueList");
        QTRY_COMPARE(list->property("count").toInt(), 30);
        const bool fades = style == "fixed" && position == "bottom";
        const auto start = list->property("contentY").toReal();
        const auto row = [&](int at) {
            QQuickItem *found = nullptr;
            QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, found),
                                      Q_ARG(int, at));
            return found;
        };
        // The last row that an end of the list cuts. Every row must look as its place asks.
        const auto cut = [&](bool &right) {
            int last = -1;
            right = true;
            for (int at = 0; at < 30; ++at) {
                const auto place = row(at) ? App::area(row(at)) : QRectF();
                if (!row(at) || !App::area(list).intersects(place))
                    continue;
                const bool whole = App::area(list).adjusted(0, -0.5, 0, 0.5).contains(place);
                last = whole ? last : at;
                right = right && (row(at)->opacity() < 1) == (fades && !whole);
            }
            return last;
        };
        // Whatever the place of the list, some row meets one of its ends.
        bool right = false;
        for (const int moved : {0, 20, 40}) {
            list->setProperty("contentY", start + moved);
            settled(list);
            QVERIFY(cut(right) >= 0);
            QVERIFY(right);
        }
        // While a song moves down to that end, those above it go up by one place.
        auto *mover = app.item("queueMover");
        const int low = cut(right);
        QVERIFY(mover && low > 2);
        const auto before = App::area(row(low)).top();
        mover->setProperty("from", 1);
        mover->setProperty("to", low);
        mover->setProperty("dragging", true);
        QTRY_VERIFY(App::area(row(low)).top() < before);
        cut(right);
        QVERIFY(right);
        mover->setProperty("dragging", false);
        QTRY_COMPARE(App::area(row(low)).top(), before);
        // A row shows whole under the pointer, and comes into sight with the keyboard.
        const auto seen = App::area(row(low)).intersected(App::area(list));
        QTest::mouseMove(app.window, seen.center().toPoint());
        QTRY_COMPARE(row(low)->opacity(), 1);
        QTest::mouseMove(app.window, {5, 5});
        QTRY_COMPARE(row(low)->opacity() < 1, fades);
        row(low)->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY(App::area(list).adjusted(0, -0.5, 0, 0.5).contains(App::area(row(low))));
        QCOMPARE(row(low)->opacity(), 1);
    }

    void level_data() { ends_data(); }
    // The title of the panel is on the line of the buttons above the page, wherever the player is.
    void level() {
        QFETCH(QString, style);
        QFETCH(QString, position);
        for (const auto *density : {"standard", "compact"}) {
            App app;
            QVERIFY(app.start(
                {1440, 900},
                {{"playerStyle", style}, {"playerPosition", position}, {"density", density}}));
            QVERIFY(app.open("showQueue"));
            auto *close = app.item("closeRightPanel"),
                 *button = app.item("toggleQueue", app.window->contentItem());
            QVERIFY(close && button);
            const auto apart = settled(close).center().y() - settled(button).center().y();
            QVERIFY2(std::abs(apart) <= 1, qPrintable(QString::number(apart)));
        }
    }

    void wraps_data() {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<QString>("density");
        QTest::newRow("beside the page") << QSize(1440, 900) << "standard";
        QTest::newRow("compact") << QSize(1892, 1004) << "compact";
        QTest::newRow("over the page") << QSize(900, 580) << "standard";
    }
    // A line grows when it is sung. Its words stay on the same rows, inside the panel, and the
    // lines around it stay where they are.
    void wraps() {
        QFETCH(QSize, size);
        QFETCH(QString, density);
        App app;
        QVERIFY(app.start(size, {{"density", density}}));
        app.play("Song");
        QVERIFY(app.open("showLyrics"));
        QTRY_COMPARE(app.source.lyricTickets.size(), 1);
        // Every length brings the end of a row to another place in a word.
        QStringList verses;
        for (const QString text :
             {"Où l’été s’élève, jamais trop vite, quatre wagons bleus filent vers la mer",
              "Seven quick lynxes jump over my big fjord while the waltz plays till dawn",
              "いろはにほへとちりぬるをわかよたれそつねならむうゐのおくやまけふこえて"})
            for (int length = 7; length < text.size(); length += 3)
                verses << text.left(length).trimmed();
        QVERIFY(verses.size() > 50);
        QVERIFY(app.sing(verses));

        int broken = 0;
        for (int at = 0; at < verses.size(); ++at) {
            app.reach(at);
            if (QTest::currentTestFailed())
                return;
            auto *line = app.line(at), *words = app.words(at);
            QTRY_VERIFY(line->property("sung").toBool());
            const int type = words->property("font").value<QFont>().pixelSize();
            const auto sung = rows(words);
            const auto height = line->height(), top = line->y();
            QCOMPARE(words->scale(), 1.);
            QCOMPARE(words->property("lineCount").toInt(), int(sung.size()));
            QVERIFY(words->property("contentWidth").toReal() <= line->width());
            broken += sung.size() > 1;
            // Off again, it has the same rows and the same height.
            emit app.source.elapsed(at + 2.5);
            if (at + 1 == verses.size())
                break;
            QTRY_VERIFY(!line->property("sung").toBool());
            QVERIFY(words->property("font").value<QFont>().pixelSize() < type);
            QVERIFY2(rows(words) == sung, qPrintable(verses[at]));
            QCOMPARE(line->height(), height);
            QCOMPARE(line->y(), top);
        }
        QVERIFY(broken > 20);
    }

    void following_data() { wraps_data(); }
    // The list keeps the sung line in its middle and dissolves the lines near its ends.
    void following() {
        QFETCH(QSize, size);
        QFETCH(QString, density);
        App app;
        QVERIFY(app.start(size, {{"density", density}}));
        app.play("Song");
        QVERIFY(app.open("showLyrics"));
        QTRY_COMPARE(app.source.lyricTickets.size(), 1);
        QVERIFY(app.sing(numbered(40)));
        QTest::mouseMove(app.window, {5, 5});
        auto *list = app.lines();
        const auto middle = [&](int index) {
            const auto *line = app.line(index);
            return line->y() + line->height() / 2 - list->property("contentY").toReal();
        };
        // The first line starts at the top.
        app.reach(0);
        QTRY_VERIFY(app.line(0)->y() >= list->property("contentY").toReal());
        QVERIFY(middle(0) < list->height() / 4);
        for (const int at : {20, 21, 39}) {
            app.reach(at);
            QTRY_VERIFY(qAbs(middle(at) - list->height() / 2) < 2);
            for (int near = 0; near < 40; ++near) {
                auto *words = app.words(near);
                if (!words || app.line(near)->opacity() < 0.02)
                    continue;
                // Nothing is cut while it can be seen.
                const auto top = words->mapToItem(list, QPointF()).y();
                QVERIFY(top >= -4);
                QVERIFY(top + words->property("contentHeight").toReal() <= list->height() + 4);
            }
            QCOMPARE(app.line(at)->opacity(), 1.);
        }
        // Someone who points at the lines can read them up to the edge.
        app.reach(20);
        QTRY_VERIFY(qAbs(middle(20) - list->height() / 2) < 2);
        // How far the lines that are not cut have dissolved.
        const auto dissolved = [&] {
            qreal sum = 0;
            for (int near = 0; near < 40; ++near) {
                auto *line = app.line(near);
                const auto top = line ? line->mapToItem(list, QPointF()).y() : -1;
                if (line && top >= 0 && top + line->height() <= list->height())
                    sum += 1 - line->opacity();
            }
            return sum;
        };
        const auto before = dissolved();
        QVERIFY(before > 0.2);
        QTest::mouseMove(app.window, App::area(list).center().toPoint());
        QTRY_VERIFY(dissolved() < before / 2);
    }
    // A mark beside the words tells where the keyboard is: on the line that is sung, until the
    // arrows choose another one. Return sings from it.
    void cursor() {
        App app;
        QVERIFY(app.start({1440, 900}));
        app.play("Song");
        QVERIFY(app.open("showLyrics"));
        QTRY_COMPARE(app.source.lyricTickets.size(), 1);
        QVERIFY(app.sing(numbered(20)));
        app.reach(8);
        auto *list = app.lines();
        QVERIFY(!app.item("lyricsCursor"));
        list->forceActiveFocus(Qt::TabFocusReason);
        for (const int sung : {8, 9}) {
            app.reach(sung);
            QTRY_VERIFY(app.item("lyricsCursor", app.line(sung)));
        }
        QTest::keyClick(app.window, Qt::Key_Up);
        QTest::keyClick(app.window, Qt::Key_Up);
        QTRY_VERIFY(app.item("lyricsCursor", app.line(7)));
        const auto mark = App::area(app.item("lyricsCursor"));
        QVERIFY(App::area(list).contains(mark));
        auto *words = app.words(7);
        const auto start = words->mapToScene({words->property("leftPadding").toReal(), 0}).x();
        QVERIFY(mark.right() < start);
        QCOMPARE(app.line(7)->opacity(), 1.);
        QTRY_VERIFY(app.item("lyricsFollow"));
        QTest::keyClick(app.window, Qt::Key_Return);
        QCOMPARE(app.source.actions, QList<Action>{Action::Seek});
        QCOMPARE(app.source.values.last(), 8);
        QTRY_VERIFY(!app.item("lyricsFollow"));
        // The mark goes on with the song, and leaves with the keyboard.
        for (const int sung : {7, 8}) {
            app.reach(sung);
            QTRY_VERIFY(app.item("lyricsCursor", app.line(sung)));
        }
        app.window->findChild<QQuickItem *>("stage")->forceActiveFocus();
        QTRY_VERIFY(!app.item("lyricsCursor"));
    }
    // Without a sung line, the mark starts in the middle of what shows, also between two lines.
    void cursorBetweenLines() {
        App app;
        QVERIFY(app.start({1280, 800}));
        app.play("Song");
        QVERIFY(QMetaObject::invokeMethod(app.window, "enterImmersive"));
        QTRY_COMPARE(app.source.lyricTickets.size(), 1);
        QStringList words;
        for (int i = 0; i < 60; ++i)
            words << "Line " + QString::number(i);
        emit app.source.lyricsFound(app.source.lyricTickets.last(),
                                    LyricsFormat::fromPlain(words.join('\n')));
        auto *scene = app.window->contentItem();
        QTRY_VERIFY(app.item("immersiveLines", scene));
        auto *list = app.item("immersiveLines", scene);
        app.window->showNormal();
        QVERIFY(resized(app.window, {1280, 800}));
        QTRY_VERIFY(list->height() > 200);
        QVERIFY(list->property("spacing").toReal() > 4);
        for (int place = 300; place < 700; place += 3) {
            list->setProperty("contentY", place);
            app.window->findChild<QQuickItem *>("immersivePlayer")->forceActiveFocus();
            QCOMPARE(list->property("cursor").toInt(), -1);
            list->forceActiveFocus(Qt::TabFocusReason);
            QQuickItem *line = nullptr;
            QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, line),
                                      Q_ARG(int, list->property("cursor").toInt()));
            QVERIFY(line);
            QVERIFY(qAbs(App::area(line).center().y() - App::area(list).center().y()) < 70);
        }
    }
    void timing() {
        App app;
        QVERIFY(app.start({1440, 900}));
        app.play("Song");
        QVERIFY(app.open("showLyrics"));
        QTRY_COMPARE(app.source.lyricTickets.size(), 1);
        QVERIFY(app.sing(numbered(8)));
        const auto told = [&] {
            auto *text = app.item("lyricsTiming");
            return text ? text->property("text").toString() : QString();
        };
        QTRY_COMPARE(told(), "On time");
        QVERIFY(!app.item("lyricsResetTiming"));
        QVERIFY(app.click("lyricsLater"));
        QCOMPARE(app.ui->lyrics.offset(), 250);
        QCOMPARE(told(), "0.25 s later");
        QVERIFY(app.click("lyricsResetTiming"));
        QCOMPARE(app.ui->lyrics.offset(), 0);
        QTRY_VERIFY(!app.item("lyricsResetTiming"));
        QVERIFY(app.click("lyricsEarlier") && app.click("lyricsEarlier"));
        QCOMPARE(told(), "0.50 s earlier");

        // Plain lyrics have no timing to move.
        app.play("Other song");
        QTRY_COMPARE(app.source.lyricTickets.size(), 2);
        emit app.source.lyricsFound(app.source.lyricTickets.last(),
                                    LyricsFormat::fromPlain(u"One line\nAnother line"));
        QTRY_VERIFY(app.lines() && app.lines()->property("count").toInt() == 2);
        QVERIFY(!app.item("lyricsTiming") && !app.item("lyricsLater"));
        QVERIFY(!app.item("lyricsFollow"));
    }
    // Fullscreen, the button of the lyrics is only lit over lyrics. Without any, it says why, and
    // so does the answer to the user who asks for them. The choice stays on for the next song.
    void wordlessSong() {
        App app;
        QVERIFY(app.start({1280, 800}));
        // Only an active window gets the shortcuts.
        QVERIFY(focused(app.window));
        app.play("Silent");
        QVERIFY(QMetaObject::invokeMethod(app.window, "enterImmersive"));
        QQuickItem *button = nullptr;
        QTRY_VERIFY((button = app.window->findChild<QQuickItem *>("immersiveWordsButton")));
        auto *notice = app.window->findChild<QQuickItem *>("notice");
        QVERIFY(notice);
        const auto lit = [&] { return button->property("active").toBool(); };
        const auto hint = [&] { return button->property("hint").toString(); };
        const auto wanted = [&] { return app.window->property("showWords").toBool(); };
        // What the message at the top says, once.
        const auto told = [&] {
            const auto words = notice->property("told").toBool()
                                   ? app.item("noticeText", notice)->property("text").toString()
                                   : QString();
            notice->setProperty("told", false);
            return words;
        };
        const auto ask = [&] {
            QTest::keyClick(app.window, Qt::Key_L, Qt::ControlModifier);
            QCoreApplication::processEvents();
        };
        const auto answer = [&](const Lyrics &text) {
            emit app.source.lyricsFound(app.source.lyricTickets.last(), text);
        };
        const QString none = "No lyrics are available for this track.";
        QTRY_COMPARE(app.source.lyricTickets.size(), 1);
        QVERIFY(lit());
        answer({});
        QCoreApplication::processEvents();
        QVERIFY(!lit() && button->opacity() < 0.6);
        QCOMPARE(hint(), none);
        // Nobody asked.
        QVERIFY(told().isEmpty());
        ask();
        QCOMPARE(told(), none);
        QVERIFY(wanted() && !lit());

        app.play("Sung");
        QTRY_COMPARE(app.source.lyricTickets.size(), 2);
        answer(LyricsFormat::fromPlain(u"Plain words"));
        QCoreApplication::processEvents();
        QVERIFY(lit() && button->opacity() == 1);
        QCOMPARE(hint(), "Hide lyrics (Ctrl+L)");
        QVERIFY(told().isEmpty());
        ask();
        QVERIFY(!wanted() && !lit());
        QCOMPARE(hint(), "Show lyrics (Ctrl+L)");

        // They were off, so the answer comes with the source.
        app.play("Lost");
        QCoreApplication::processEvents();
        QCOMPARE(app.source.lyricTickets.size(), 2);
        ask();
        QTRY_COMPARE(app.source.lyricTickets.size(), 3);
        QVERIFY(told().isEmpty());
        emit app.source.lyricsFailed(app.source.lyricTickets.last());
        QCoreApplication::processEvents();
        QCOMPARE(told(), "Lyrics could not be loaded.");
        QCOMPARE(hint(), "Lyrics could not be loaded.");
        QVERIFY(wanted() && !lit());
        // After a failure, the same key asks the source again.
        ask();
        QTRY_COMPARE(app.source.lyricTickets.size(), 4);
        answer(LyricsFormat::fromPlain(u"Plain words"));
        QCoreApplication::processEvents();
        QVERIFY(wanted() && lit());
        QVERIFY(told().isEmpty());
        // The user got what they asked for. When the source takes it back, nobody asks.
        emit app.source.lyricsChanged("Lost");
        QTRY_COMPARE(app.source.lyricTickets.size(), 5);
        answer({});
        QCoreApplication::processEvents();
        QCOMPARE(hint(), none);
        QVERIFY(told().isEmpty());
        // The next song starts before the answer. Nobody asked for its lyrics.
        app.play("Sung");
        QTRY_VERIFY(lit());
        ask();
        QVERIFY(!wanted());
        app.play("Short");
        ask();
        QTRY_COMPARE(app.source.lyricTickets.size(), 6);
        app.play("Mute");
        QTRY_COMPARE(app.source.lyricTickets.size(), 7);
        answer({});
        QCoreApplication::processEvents();
        QCOMPARE(hint(), none);
        QVERIFY(told().isEmpty());
    }
};
QTEST_MAIN(PanelTests)
#include "panels.moc"
