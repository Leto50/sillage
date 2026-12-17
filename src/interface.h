#pragma once
#include "catalog.h"
#include "discord.h"
#include "playback.h"
#include "system.h"
#include <QQmlApplicationEngine>
#include <QQmlContext>

class Interface {
  public:
    explicit Interface(Provider &source)
        : playback(source), system(source), discord(playback), session(source.sessionState()) {}
    void load(QQmlApplicationEngine &engine, bool demo) {
        auto context = engine.rootContext();
        context->setContextProperty("sourceSession", &session);
        context->setContextProperty("systemApp", &system);
        context->setContextProperty("catalog", &catalog);
        context->setContextProperty("homeTracks", &tracks);
        context->setContextProperty("sidebarPlaylists", &playlists);
        context->setContextProperty("albumRail", &rail);
        context->setContextProperty("player", &playback);
        context->setContextProperty("discord", &discord);
        context->setContextProperty("demoMode", demo);
        engine.load(QUrl("qrc:/ui/Main.qml"));
    }
    Playback playback;
    System system;
    DiscordPresence discord;
    Catalog catalog, tracks, playlists, rail;
    ProviderSession &session;
};
