#include "heldkeys.h"
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickWindow>

bool HeldKeys::eventFilter(QObject *window, QEvent *event) {
    if (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease)
        return false;
    const auto *key = static_cast<const QKeyEvent *>(event);
    const bool space = key->key() == Qt::Key_Space;
    if (!key->isAutoRepeat() ||
        !(space || key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter))
        return false;
    const auto *place = qobject_cast<QQuickWindow *>(window);
    const auto *item = place ? place->activeFocusItem() : nullptr;
    return !(space && item && item->flags().testFlag(QQuickItem::ItemAcceptsInputMethod));
}
