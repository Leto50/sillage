#pragma once
#include "catalog.h"
#include "discord.h"
#include "home.h"
#include "lyricsengine.h"
#include "playback.h"
#include "system.h"
#include <QQmlApplicationEngine>
#include <QQmlContext>

class Interface {
  public:
    explicit Interface(Provider &source)
        : playback(source), lyrics(playback, source), system(source), discord(playback),
          session(source.sessionState()), sourceShelves(source, playback), libraryShelves(playback),
          home(playback, session, {&sourceShelves, &libraryShelves}) {}
    void load(QQmlApplicationEngine &engine, bool demo) {
        qmlRegisterUncreatableType<LyricsEngine>("Sillage", 1, 0, "Lyrics",
                                                 "Lyrics is provided by the application");
        auto context = engine.rootContext();
        context->setContextProperty("sourceSession", &session);
        context->setContextProperty("systemApp", &system);
        context->setContextProperty("catalog", &catalog);
        context->setContextProperty("home", &home);
        context->setContextProperty("sidebarPlaylists", &playlists);
        context->setContextProperty("albumRail", &rail);
        context->setContextProperty("player", &playback);
        context->setContextProperty("lyrics", &lyrics);
        context->setContextProperty("discord", &discord);
        context->setContextProperty("demoMode", demo);
        engine.load(QUrl("qrc:/ui/Main.qml"));
    }
    Playback playback;
    LyricsEngine lyrics;
    System system;
    DiscordPresence discord;
    Catalog catalog, playlists, rail;
    ProviderSession &session;
    // Source shelves come first. The library shelves keep the page usable without them.
    SourceShelves sourceShelves;
    LibraryShelves libraryShelves;
    Home home;
};
