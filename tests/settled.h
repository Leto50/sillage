#pragma once
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTest>

// Waits for the next frame. Until then, items keep the places of the previous layout. A frame that
// another thread still draws belongs to that layout, so its end does not count.
inline void drawn(QQuickWindow *window) {
    QSignalSpy frames(window, &QQuickWindow::afterAnimating);
    window->update();
    frames.wait();
}

// Waits for a window that receives keys. The ones sent before are lost.
inline bool focused(QQuickWindow *window) {
    return QTest::qWaitForWindowExposed(window) &&
           QTest::qWaitFor([window] { return window->isActive(); });
}

// Resizes a window with its content, which follows a little later on X11.
inline bool resized(QQuickWindow *window, QSize size) {
    window->resize(size);
    return QTest::qWaitFor([&] { return window->contentItem()->size() == QSizeF(size); });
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
