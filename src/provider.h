#pragma once
#include <QObject>
#include <QVariant>
struct Media {
    QString key, title, artist, art, kind;
    int duration = 0, year = 0;
    QVariantMap view() const {
        return {{"key", key},   {"title", title},       {"artist", artist}, {"art", art},
                {"kind", kind}, {"duration", duration}, {"year", year}};
    }
};
struct Output {
    QString id, name;
    int volume;
    QStringList endpoints;
};
struct Timeline {
    QString id, state, repeat;
    bool shuffle = false;
    int index = -1, position = 0;
    Media current;
};
class Provider : public QObject {
    Q_OBJECT
  public:
    virtual void browse(int ticket, QString category, QString query, QString parent,
                        int offset) = 0;
    virtual void select(QString id) = 0;
    virtual void play(QString key, QString start, bool shuffle) = 0;
    virtual void enqueue(QString key, bool next) = 0;
    virtual void control(QString action, int value) = 0;
  signals:
    void results(int ticket, QVariantList rows, bool more);
    void outputs(QList<Output> devices);
    void timeline(Timeline state);
    void elapsed(int seconds);
    void upcoming(QVariantList rows);
    void libraryChanged();
    void failure(QString message);
};
