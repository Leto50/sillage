#pragma once
#include <QObject>

// The keys that press what has the focus count once, however long they stay down. Qt would press a
// button again with every repeat, and what the key has just opened too. A text field still repeats
// its spaces.
class HeldKeys final : public QObject {
  protected:
    bool eventFilter(QObject *window, QEvent *event) override;
};
