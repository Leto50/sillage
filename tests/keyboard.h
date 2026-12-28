#pragma once
#include "shell.h"
#include <algorithm>

// The keyboard in the whole window: what has it, where it goes next and whether that shows.
struct Keyboard : Shell {
    static QList<Media> many(const QString &kind, int count) {
        QList<Media> rows;
        for (int i = 0; i < count; ++i) {
            const auto name = kind + '-' + QString::number(i);
            rows.append({name, name, "Artist", "", kind, 60});
            rows.last().artists = {{"artist", "Artist", "artist"}};
        }
        return rows;
    }
    // Names from the first number to the last one, which can be the smaller one.
    static QStringList names(const QString &kind, int from, int to) {
        QStringList list;
        for (int i = from; i != to + (from < to ? 1 : -1); i += from < to ? 1 : -1)
            list << kind + '-' + QString::number(i);
        return list;
    }
    void setLooks(const QVariantMap &looks) {
        for (auto look = looks.cbegin(); look != looks.cend(); ++look)
            ui->system.setPreference(look.key(), look.value());
    }
    // Opens a page of the library with these rows.
    void library(const QString &page, Section section, const QList<Media> &rows) {
        visit(page);
        QTRY_VERIFY(source->history.contains(section));
        source->answer(section, rows);
        QTRY_VERIFY(item(section == Section::Tracks ? "mediaRow" : "libraryGrid"));
        drawn(window);
    }
    // Lists these shelves on the home page, each with twelve albums or with its own rows.
    void home(const QList<Shelf> &shelves, const QHash<QString, QList<Media>> &rows = {}) {
        QTRY_VERIFY(!source->shelfListings.isEmpty());
        emit source->shelves(source->shelfListings.last(), shelves);
        for (const auto &shelf : shelves) {
            const auto asked = [&] {
                return std::ranges::find(source->shelfRequests, shelf.id,
                                         &std::pair<int, QString>::second);
            };
            // The library has its own shelves, and only four of them load at once.
            for (const auto section : {Section::Albums, Section::Artists, Section::Tracks})
                source->answer(section, {});
            QTRY_VERIFY(asked() != source->shelfRequests.end());
            emit source->shelfItems(asked()->first, rows.value(shelf.id, many(shelf.id, 12)));
        }
        // The cards after the ones that show come a little later.
        QTRY_VERIFY(item("shelfRow"));
        QTRY_VERIFY(
            item("shelfRow")->property("contentItem").value<QQuickItem *>()->childItems().size() >
            area(item("shelfRow")).width() / area(item("albumCard")).width());
    }
    // Rows of the queue, after the one that plays. A frame shows them, unless they come between
    // two.
    void queue(const QStringList &ids, bool frame = true) {
        QList<QueueItem> rows;
        for (const auto &id : ids) {
            QueueItem row{
                {id, id, "Artist", "", "track", 60}, int(rows.size()), id, "speaker", "q"};
            row.removable = !rows.isEmpty();
            rows << row;
        }
        Timeline now;
        now.state = Transport::Playing;
        now.current = rows.first().media;
        now.index = 0;
        emit source->timeline(now);
        emit source->queued(rows);
        if (frame)
            drawn(window);
    }

    // Opens the queue on the fullscreen player, in a window of this size.
    void fullscreen(const QSize &size) {
        QVERIFY(QMetaObject::invokeMethod(window, "enterImmersive"));
        QTRY_VERIFY(item("immersiveQueueButton"));
        window->showNormal();
        QVERIFY(resized(window, size));
        QMetaObject::invokeMethod(item("immersiveQueueButton"), "clicked");
        QTRY_VERIFY(item("immersiveQueueList"));
        drawn(window);
    }

    // The song or the card that has the keyboard, also when a button inside it does.
    QQuickItem *holder() const {
        for (auto *at = window->activeFocusItem(); at; at = at->parentItem())
            if (at->property("mediaTarget").toBool() && at->property("entry").isValid())
                return at;
        return nullptr;
    }
    QString held() const {
        const auto *card = holder();
        return card ? card->property("entry").toMap().value("key").toString() : QString();
    }
    bool outlined() const {
        const auto *focus = window->activeFocusItem();
        return focus && focus->property("visualFocus").toBool();
    }
    // Whether a view shows something before its start or after its end.
    static bool astray(const QQuickItem *view) {
        const auto at = [&](const char *name) { return view->property(name).toReal(); };
        const auto out = [&](const char *place, const char *origin, const char *before,
                             const char *content, const char *after, qreal length) {
            const auto start = at(origin) - at(before), end = at(origin) + at(content) + at(after);
            return at(place) < start - 1 || at(place) > std::max(start, end - length) + 1;
        };
        return view->property("contentY").isValid() &&
               (out("contentY", "originY", "topMargin", "contentHeight", "bottomMargin",
                    view->height()) ||
                out("contentX", "originX", "leftMargin", "contentWidth", "rightMargin",
                    view->width()));
    }
    // No view cuts this item, keeps it for later or is astray, and nothing lies over it.
    bool inSight(QQuickItem *target) {
        const auto box = area(target).adjusted(4, 4, -4, -4);
        for (auto *holder = target->parentItem(); holder; holder = holder->parentItem())
            if (holder->clip() && !area(holder).contains(box) ||
                holder->property("pooled").toBool() || astray(holder))
                return false;
        for (const auto *name : {"playerDock", "pageToolbar", "queueEarlier"}) {
            auto *lid = item(name);
            if (lid && !lid->isAncestorOf(target) && area(lid).intersects(box))
                return false;
        }
        return QRectF(QPointF(), window->size()).contains(box);
    }
    bool seen() {
        return QTest::qWaitFor([this] { return inSight(window->activeFocusItem()); }, 1000);
    }
    // Presses this key, and tells each time which song or card has the keyboard.
    QStringList press(Qt::Key which, int times) {
        QStringList met;
        for (int i = 0; i < times; ++i) {
            key(which);
            met << (outlined() && seen() ? held() : "lost");
        }
        return met;
    }
    // Goes all the way around the window with Tab, from this button until it comes again, and tells
    // the songs and the cards in their order.
    QStringList around(const QString &button, bool back = false) {
        QStringList met;
        auto *start = item(button);
        start->forceActiveFocus(Qt::TabFocusReason);
        for (int i = 0; i < 900; ++i) {
            key(back ? Qt::Key_Backtab : Qt::Key_Tab, back ? Qt::ShiftModifier : Qt::NoModifier);
            auto *focus = window->activeFocusItem();
            if (focus == start)
                return met;
            const auto now = held();
            if (!seen())
                return {"out of sight", focus->objectName(), now};
            if (!now.isEmpty() && (met.isEmpty() || met.last() != now))
                met << now;
        }
        return {"no end"};
    }
    // Presses Tab until another song or card has the keyboard.
    QString next(bool back = false) {
        const auto from = held();
        for (int i = 0; i < 20 && held() == from; ++i)
            key(back ? Qt::Key_Backtab : Qt::Key_Tab, back ? Qt::ShiftModifier : Qt::NoModifier);
        return seen() ? held() : "lost";
    }
    // Presses Tab from this button until a song or a card has the keyboard, other than this one.
    QString enter(const QString &button, const QString &except = {}) {
        item(button)->forceActiveFocus(Qt::TabFocusReason);
        for (int i = 0; i < 40 && (held().isEmpty() || held() == except); ++i)
            key(Qt::Key_Tab);
        return seen() ? held() : "lost";
    }
    // Nothing on the page has the keyboard, so Return plays nothing.
    void quiet() {
        QVERIFY(!outlined());
        QCOMPARE(held(), QString());
        const int plays = source->plays;
        key(Qt::Key_Return);
        QCOMPARE(source->plays, plays);
    }
};
