#pragma once
#include "interface.h"
#include <QTest>

// A source with scripted replies, shared by the UI suites.
class FakeSession final : public ProviderSession {
  public:
    void restore() override {
        connection = Connection::Ready;
        status = "Prêt";
        emit changed();
    }
};

class FakeProvider final : public Provider {
  public:
    FakeSession session;
    QString played;
    QList<Action> actions;
    QList<Section> requests;
    QStringList searched;
    bool defer = false;
    bool hasPanels = false;
    bool hasSearch = false;
    bool hasLyrics = false;
    bool hasSeeking = false;
    bool hasAnalysis = false;
    bool hasWaveform = false;
    QList<int> lyricTickets, analysisTickets, waveformTickets;
    int lastTicket = 0, lastOffset = 0;
    int searchCap = 0;
    QHash<Section, int> tickets;
    Identity identity() const override { return {"test", "Test", {}, {}}; }
    QSet<Feature> capabilities() const override {
        QSet<Feature> features{Feature::Catalog, Feature::Playback};
        if (hasPanels)
            features.unite({Feature::Queue, Feature::Outputs});
        if (hasSearch)
            features.insert(Feature::Searchable);
        if (hasLyrics)
            features.insert(Feature::Lyrics);
        if (hasSeeking)
            features.insert(Feature::Seeking);
        if (hasAnalysis)
            features.insert(Feature::Analysis);
        if (hasWaveform)
            features.insert(Feature::Waveform);
        return features;
    }
    ProviderSession &sessionState() override { return session; }
    SearchScope searchScope() const override {
        return {{"track", "artist", "album", "playlist"}, searchCap};
    }
    void browse(int ticket, Section section, QString query, QString, int offset) override {
        requests << section;
        if (section == Section::Search)
            searched << query;
        tickets[section] = ticket;
        lastTicket = ticket;
        lastOffset = offset;
        if (defer)
            return;
        QList<Media> items;
        if (section == Section::Tracks)
            items.append({"opaque", "Titre", "Artiste", "", "track", 45});
        emit results(ticket, items, false);
    }
    void play(QString key, QString, bool) override {
        played = key;
        Timeline t;
        t.state = Transport::Playing;
        t.current = {key, "Titre", "Artiste", "", "track", 45};
        emit timeline(t);
    }
    void select(QString) override { QFAIL("Unexpected output selection"); }
    void enqueue(QString, bool) override { QFAIL("Unexpected queue command"); }
    void control(Action action, int value) override {
        actions << action;
        values << value;
    }
    QList<int> values;
    QStringList resolved;
    void resolveMedia(QString key, bool) override { resolved << key; }
    void requestLyrics(int ticket, QString) override { lyricTickets << ticket; }
    void requestAnalysis(int ticket, QString) override { analysisTickets << ticket; }
    void requestWaveform(int ticket, QString) override { waveformTickets << ticket; }
};
