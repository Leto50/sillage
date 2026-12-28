#pragma once
#include "analysisengine.h"
#include "catalog.h"
#include "creditsengine.h"
#include "discord.h"
#include "heldkeys.h"
#include "home.h"
#include "lyricsengine.h"
#include "playback.h"
#include "playlists.h"
#include "selection.h"
#include "system.h"
#include "taborder.h"
#include <QQmlApplicationEngine>
#include <QQmlContext>

class Interface {
  public:
    explicit Interface(Provider &source)
        : playback(source), lyrics(playback, source), analyses(playback, source),
          analysis(playback, analyses, true), trackAnalysis(playback, analyses, false),
          system(source), discord(playback), editor(playback, source),
          session(source.sessionState()), sourceShelves(source, playback), libraryShelves(playback),
          home(playback, session, {&sourceShelves, &libraryShelves}) {}
    void load(QQmlApplicationEngine &engine, bool demo) {
        qmlRegisterUncreatableType<LyricsEngine>("Sillage", 1, 0, "Lyrics",
                                                 "Lyrics is provided by the application");
        qmlRegisterUncreatableType<AnalysisEngine>("Sillage", 1, 0, "Analysis",
                                                   "Analysis is provided by the application");
        qmlRegisterUncreatableType<CreditsEngine>("Sillage", 1, 0, "Credits",
                                                  "Credits is provided by the application");
        auto context = engine.rootContext();
        context->setContextProperty("sourceSession", &session);
        context->setContextProperty("systemApp", &system);
        context->setContextProperty("catalog", &catalog);
        context->setContextProperty("selection", &selection);
        context->setContextProperty("home", &home);
        context->setContextProperty("sidebarPlaylists", &playlists);
        context->setContextProperty("albumRail", &rail);
        context->setContextProperty("singleRail", &singles);
        context->setContextProperty("compilationRail", &compilations);
        context->setContextProperty("peerRail", &peers);
        context->setContextProperty("player", &playback);
        context->setContextProperty("lyrics", &lyrics);
        context->setContextProperty("analysis", &analysis);
        context->setContextProperty("trackAnalysis", &trackAnalysis);
        context->setContextProperty("songCredits", &credits);
        context->setContextProperty("discord", &discord);
        context->setContextProperty("playlistEditor", &editor);
        context->setContextProperty("demoMode", demo);
        engine.load(QUrl("qrc:/ui/Main.qml"));
        for (auto *window : engine.rootObjects()) {
            window->installEventFilter(&heldKeys);
            window->installEventFilter(&tabOrder);
        }
    }
    HeldKeys heldKeys;
    TabOrder tabOrder;
    Playback playback;
    LyricsEngine lyrics;
    // The current track and the track that a page inspects share requests and answers.
    AnalysisStore analyses;
    AnalysisEngine analysis, trackAnalysis;
    // Asks MusicBrainz, whatever the source. Silent until start().
    CreditsEngine credits;
    System system;
    DiscordPresence discord;
    PlaylistEditor editor;
    // An artist page also shows albums, shorter releases, compilations and similar artists.
    Catalog catalog, playlists, rail, singles, compilations, peers;
    // The songs of the open list that the user picked.
    Selection selection{catalog};
    ProviderSession &session;
    // Source shelves come first. The library shelves keep the page usable without them.
    SourceShelves sourceShelves;
    LibraryShelves libraryShelves;
    Home home;
};
