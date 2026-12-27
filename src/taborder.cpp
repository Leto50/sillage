#include "taborder.h"
#include <QKeyEvent>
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
    if (key == Qt::Key_Tab || key == Qt::Key_Backtab)
        if (auto *place = qobject_cast<QQuickWindow *>(window))
            arrange(place->contentItem());
    return false;
}
