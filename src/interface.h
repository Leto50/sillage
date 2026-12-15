#pragma once
#include "catalog.h"
#include "playback.h"
#include "system.h"
#include <QQmlApplicationEngine>
#include <QQmlContext>

class Interface {
  public:
    explicit Interface(Provider &source)
        : playback(source), system(source), session(source.sessionState()) {}
    void load(QQmlApplicationEngine &engine, bool demo) {
        auto context = engine.rootContext();
        context->setContextProperty("sourceSession", &session);
        context->setContextProperty("systemApp", &system);
        context->setContextProperty("catalog", &catalog);
        context->setContextProperty("player", &playback);
        context->setContextProperty("demoMode", demo);
        engine.load(QUrl("qrc:/ui/Main.qml"));
    }
    Playback playback;
    System system;
    Catalog catalog;
    ProviderSession &session;
};
