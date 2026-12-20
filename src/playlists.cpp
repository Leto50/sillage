#include "playlists.h"
#include <algorithm>
#include <utility>

PlaylistEditor::PlaylistEditor(Playback &playback, Provider &source)
    : playback(playback), source(source) {
    connect(&source, &Provider::playlistEdited, this, [this](int id, Media playlist, int added) {
        if (id == running)
            finish(playlist, added);
    });
    connect(&source, &Provider::playlistEditFailed, this, [this](int id) {
        if (id != running)
            return;
        if (edits.head().fresh)
            emit notice(tr("“%1” was created, but nothing was added.").arg(edits.head().title));
        next();
    });
    connect(&source, &Provider::playlistRemoved, this, &PlaylistEditor::removed);
    connect(&source, &Provider::mediaActionsChanged, this, &PlaylistEditor::touch);
    connect(&source, &Provider::results, this, [this](int id, QList<Media> rows, bool more) {
        if (id != ticket)
            return;
        found += rows;
        // Enough for any real library, and an end for a source that repeats itself.
        constexpr int most = 5000;
        if (more && !rows.isEmpty() && found.size() < most) {
            listPage(int(found.size()));
            return;
        }
        ticket = -1;
        QVariantList writable;
        for (const auto &playlist : std::as_const(found))
            if (const auto rights = this->source.playlistRights(playlist.key);
                rights && rights->tracks)
                writable << playlist.view();
        found.clear();
        choices.replace(writable);
        touch();
    });
    connect(&source, &Provider::browseFailed, this, [this](int id) {
        if (id != ticket)
            return;
        ticket = -1;
        found.clear();
        failedListing = true;
        touch();
    });
    connect(&source.sessionState(), &ProviderSession::changed, this, [this] {
        if (!this->source.sessionState().connected())
            drop();
        touch();
    });
}
void PlaylistEditor::touch() {
    ++serial;
    emit changed();
}
void PlaylistEditor::drop() {
    const bool interrupted = running >= 0;
    running = ticket = -1;
    failedListing = false;
    edits.clear();
    found.clear();
    choices.clear();
    emit dismissed();
    // The source may have applied the edit before it went away. Sending it again could repeat it.
    if (interrupted)
        emit notice(tr("The connection was lost. Check your playlist before trying again."));
}
bool PlaylistEditor::canCreate() const {
    return online() && source.canCreatePlaylist();
}
bool PlaylistEditor::accepts(QString kind) const {
    return online() && source.playlistContent().contains(kind);
}
QVariantMap PlaylistEditor::rights(QString key) const {
    const auto known = online() && !key.isEmpty() ? source.playlistRights(key) : std::nullopt;
    const auto rights = known.value_or(PlaylistRights{});
    return {{"known", known.has_value()},
            {"tracks", rights.tracks},
            {"rename", rights.rename},
            {"erase", rights.erase}};
}
bool PlaylistEditor::pending(const QString &key) const {
    return std::ranges::any_of(edits, [&](const Edit &edit) { return edit.key == key; });
}
bool PlaylistEditor::canRemove(QString playlist, QString entry, QString key) const {
    if (!online() || !PlaylistOccurrence{playlist, entry, key}.valid())
        return false;
    // The rows on screen are older than an edit in progress.
    const auto rights = source.playlistRights(playlist);
    return rights && rights->tracks && !pending(playlist);
}
void PlaylistEditor::list() {
    if (!online() || !playback.supports(Feature::Catalog))
        return;
    found.clear();
    failedListing = false;
    listPage(0);
    touch();
}
void PlaylistEditor::listPage(int offset) {
    ticket = playback.ticket();
    source.browse(ticket, Section::Playlists, "", "", offset);
}
void PlaylistEditor::create(QString name, QStringList media) {
    name = tidy(name);
    if (canCreate() && !name.isEmpty())
        submit({Kind::Create, {}, name, media, {}});
}
void PlaylistEditor::rename(QString key, QString name) {
    name = tidy(name);
    if (rights(key)["rename"].toBool() && !name.isEmpty())
        submit({Kind::Rename, key, name, {}, {}});
}
void PlaylistEditor::add(QString key, QString title, QStringList media) {
    media.removeAll(QString());
    if (rights(key)["tracks"].toBool() && !media.isEmpty())
        submit({Kind::Add, key, title, media, {}});
}
void PlaylistEditor::remove(QString playlist, QString entry, QString key) {
    if (canRemove(playlist, entry, key))
        submit({Kind::Remove, playlist, {}, {key}, entry});
}
void PlaylistEditor::erase(QString key, QString title) {
    if (rights(key)["erase"].toBool())
        submit({Kind::Erase, key, title, {}, {}});
}
void PlaylistEditor::submit(Edit edit) {
    edits.enqueue(std::move(edit));
    if (edits.size() == 1)
        run();
    touch();
}
void PlaylistEditor::run() {
    const auto edit = edits.head();
    running = playback.ticket();
    switch (edit.kind) {
    case Kind::Create:
        source.createPlaylist(running, edit.title);
        break;
    case Kind::Rename:
        source.renamePlaylist(running, edit.key, edit.title);
        break;
    case Kind::Add:
        source.addToPlaylist(running, edit.key, edit.media);
        break;
    case Kind::Remove:
        source.removeFromPlaylist(running, {edit.key, edit.entry, edit.media.first()});
        break;
    case Kind::Erase:
        source.deletePlaylist(running, edit.key);
        break;
    }
}
void PlaylistEditor::next() {
    running = -1;
    if (!edits.isEmpty())
        edits.dequeue();
    if (!edits.isEmpty())
        run();
    touch();
}
void PlaylistEditor::finish(const Media &playlist, int added) {
    const auto edit = edits.head();
    switch (edit.kind) {
    case Kind::Create:
        if (edit.media.isEmpty()) {
            next();
            emit created(playlist.view());
            return;
        }
        // Fill it before anything else that waits.
        edits.insert(1, {Kind::Add, playlist.key, playlist.title, edit.media, {}, true});
        next();
        return;
    case Kind::Rename:
        next();
        emit renamed(edit.key, playlist.title.isEmpty() ? edit.title : playlist.title);
        return;
    case Kind::Add:
        next();
        emit notice(added > 0 ? tr("Added to “%1”").arg(edit.title)
                              : tr("Already in “%1”").arg(edit.title));
        return;
    case Kind::Remove:
        next();
        emit notice(tr("Removed from the playlist"));
        return;
    case Kind::Erase:
        next();
        emit removed(edit.key);
        emit notice(tr("“%1” was deleted").arg(edit.title));
        return;
    }
}
