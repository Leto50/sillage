#pragma once
#include <QObject>

// Tab goes through the rows of a view in the order in which Qt created them. A scroll creates rows
// at both ends, so before each press this puts them back in the order in which they are read. Tab
// and the arrows also need rows that are complete, and have their place.
class TabOrder final : public QObject {
  protected:
    bool eventFilter(QObject *window, QEvent *event) override;
};
