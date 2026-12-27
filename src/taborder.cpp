#include "taborder.h"
#include <QKeyEvent>
#include <QQmlEngine>
#include <QQmlIncubationController>
#include <QQuickItem>
#include <QQuickWindow>
#include <algorithm>

static void arrange(QQuickItem *item) {
    if (item->inherits("QQuickItemView")) {
        auto rows = item->property("contentItem").value<QQuickItem *>()->childItems();
        std::stable_sort(rows.begin(), rows.end(), [](const QQuickItem *a, const QQuickItem *b) {
            return a->y() != b->y() ? a->y() < b->y() : a->x() < b->x();
        });
        for (qsizetype i = 1; i < rows.size(); ++i)
            rows[i]->stackAfter(rows[i - 1]);
    }
    const auto children = item->childItems();
    for (auto *child : children)
        if (child->isVisible())
            arrange(child);
}

bool TabOrder::eventFilter(QObject *window, QEvent *event) {
    if (event->type() != QEvent::KeyPress)
        return false;
    const int key = static_cast<const QKeyEvent *>(event)->key();
    const bool tab = key == Qt::Key_Tab || key == Qt::Key_Backtab;
    auto *place = qobject_cast<QQuickWindow *>(window);
    if (!place || !tab && (key < Qt::Key_Left || key > Qt::Key_Down))
        return false;
    // Qt makes the next rows little by little. Until they are complete, they lie at the start of
    // the view, where the key would find them. The limit only counts on a very slow computer.
    if (const auto *engine = qmlEngine(place); engine && engine->incubationController())
        engine->incubationController()->incubateFor(1000);
    if (tab)
        arrange(place->contentItem());
    return false;
}
