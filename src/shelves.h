#pragma once
#include "playback.h"
#include <QSet>

// Produces home shelves. A producer lists its shelves, then loads the items of one shelf on
// request. Every answer carries the request ticket so that the composer can drop late replies.
class ShelfProducer : public QObject {
    Q_OBJECT
  public:
    using QObject::QObject;
    // Scopes shelf identities. Two producers may use the same shelf ID.
    virtual QString name() const = 0;
    virtual void list(int ticket) = 0;
    virtual void load(int ticket, const QString &shelf) = 0;
    // Forgets requests in flight. A disconnected source may never answer them.
    void cancel() { pending.clear(); }
  signals:
    void listed(int ticket, QList<Shelf> shelves);
    void loaded(int ticket, QVariantList items);
    void failed(int ticket);

  protected:
    QSet<int> pending;
};

// Shelves that the active source composes itself, such as recommendations.
class SourceShelves final : public ShelfProducer {
    Q_OBJECT
  public:
    SourceShelves(Provider &source, Playback &playback, QObject *parent = nullptr);
    QString name() const override { return "source"; }
    void list(int ticket) override;
    void load(int ticket, const QString &shelf) override;

  private:
    Provider &source;
    Playback &playback;
};

// Sillage's own shelves, built from the normalized library catalog. They need no other feature,
// so a catalog-only source still has a usable home page.
class LibraryShelves final : public ShelfProducer {
    Q_OBJECT
  public:
    explicit LibraryShelves(Playback &playback, QObject *parent = nullptr);
    QString name() const override { return "library"; }
    void list(int ticket) override;
    void load(int ticket, const QString &shelf) override;

  private:
    Playback &playback;
};
