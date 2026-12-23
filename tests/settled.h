#pragma once
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>

// Waits for the next frame. Until then, items keep the places of the previous layout.
inline void drawn(QQuickWindow *window) {
    QSignalSpy frames(window, &QQuickWindow::frameSwapped);
    window->update();
    frames.wait();
}

// Where the item is on screen once it stops moving. A click sent before can miss it.
inline QRectF settled(QQuickItem *item) {
    const auto area = [item] { return item->mapRectToScene(item->boundingRect()); };
    QRectF before;
    do {
        before = area();
        drawn(item->window());
    } while (before != area());
    return before;
}
