#pragma once
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>

// Where the item is on screen once it stops moving. Places are those of the previous layout until
// the next frame, so a click sent before it can miss its target.
inline QRectF settled(QQuickItem *item) {
    const auto area = [item] { return item->mapRectToScene(item->boundingRect()); };
    QRectF before;
    do {
        before = area();
        QSignalSpy frames(item->window(), &QQuickWindow::frameSwapped);
        item->window()->update();
        frames.wait();
    } while (before != area());
    return before;
}
