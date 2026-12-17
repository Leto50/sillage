#pragma once
#include "analysisengine.h"
#include "catalog.h"
#include "discord.h"
#include "lyricsengine.h"
#include "playback.h"
#include "system.h"
#include <QQmlApplicationEngine>
#include <QQmlContext>

class Interface {
  public:
    explicit Interface(Provider &source)
        : playback(source), lyrics(playback, source), analysis(playback, source), system(source),
          discord(playback), session(source.sessionState()) {}
    void load(QQmlApplicationEngine &engine, bool demo) {
        qmlRegisterUncreatableType<LyricsEngine>("Sillage", 1, 0, "Lyrics",
                                                 "Lyrics is provided by the application");
        qmlRegisterUncreatableType<AnalysisEngine>("Sillage", 1, 0, "Analysis",
                                                   "Analysis is provided by the application");
        auto context = engine.rootContext();
        context->setContextProperty("sourceSession", &session);
        context->setContextProperty("systemApp", &system);
        context->setContextProperty("catalog", &catalog);
        context->setContextProperty("homeTracks", &tracks);
        context->setContextProperty("sidebarPlaylists", &playlists);
        context->setContextProperty("albumRail", &rail);
        context->setContextProperty("player", &playback);
        context->setContextProperty("lyrics", &lyrics);
        context->setContextProperty("analysis", &analysis);
        context->setContextProperty("discord", &discord);
        context->setContextProperty("demoMode", demo);
        engine.load(QUrl("qrc:/ui/Main.qml"));
    }
    Playback playback;
    LyricsEngine lyrics;
    AnalysisEngine analysis;
    System system;
    DiscordPresence discord;
    Catalog catalog, tracks, playlists, rail;
    ProviderSession &session;
};
