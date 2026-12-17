import Sillage 1.0
import QtQuick
import "Demo.js" as Demo

// Search requests and their replies, keyed by query. Suggestions and the results page share
// entries, so a query reaches the source once and a late reply can only fill its own entry.
QtObject {
    id: store
    property bool demo: false
    required property var nextTicket
    // Queries that must survive eviction and invalidation.
    required property var pinned
    readonly property int capacity: 8
    readonly property var idle: ({status: "idle", rows: [], more: false})
    // Entries are replaced, never modified, so bindings on lookup() stay current.
    property var entries: ({})
    property string queued: ""
    property var replaced: null
    signal updated(string query)
    signal invalidated

    property Timer delay: Timer {
        interval: 300
        onTriggered: store.request(store.queued)
    }

    function lookup(query) {
        return entries["q:" + query] || idle;
    }

    // Debounced request for the text being typed. Only one draft waits at a time.
    function draft(query) {
        if (queued !== query)
            cancelDraft();
        const entry = lookup(query);
        if (!query || ["ready", "loading", "queued"].includes(entry.status))
            return;
        queued = query;
        replaced = entry;
        put(query, {status: "queued", rows: entry.rows, more: entry.more});
        delay.restart();
    }

    function cancelDraft() {
        delay.stop();
        const query = queued;
        if (!query)
            return;
        queued = "";
        if (replaced.status === idle.status)
            drop(query);
        else
            put(query, replaced);
    }

    function request(query, force = false) {
        const entry = lookup(query);
        if (!query || !force && ["ready", "loading"].includes(entry.status))
            return;
        if (queued === query) {
            delay.stop();
            queued = "";
        }
        const ticket = nextTicket();
        put(query, {status: "loading", ticket, rows: entry.rows, more: entry.more});
        if (demo)
            receive(ticket, Demo.search(query), false);
        else
            player.browse(ticket, Source.Search, query, "", 0);
    }

    function receive(ticket, rows, more) {
        const key = keyFor(ticket);
        if (!key)
            return false;
        const previous = entries[key].rows;
        // Keep the same list when nothing changed so that views keep their delegates.
        const same = JSON.stringify(previous) === JSON.stringify(rows);
        put(key.slice(2), {status: "ready", rows: same ? previous : rows, more});
        return true;
    }

    function fail(ticket) {
        const key = keyFor(ticket);
        if (!key)
            return false;
        put(key.slice(2), {status: "failed", rows: entries[key].rows, more: false});
        return true;
    }

    function keyFor(ticket) {
        return Object.keys(entries).find(key => entries[key].ticket === ticket);
    }

    function put(query, entry) {
        const key = "q:" + query;
        const kept = pinned().map(item => "q:" + item);
        const others = Object.keys(entries).filter(item => item !== key);
        let excess = others.length + 1 - capacity;
        const next = {};
        for (const item of others) {
            if (excess > 0 && !kept.includes(item))
                --excess;
            else
                next[item] = entries[item];
        }
        next[key] = entry;
        entries = next;
        updated(query);
    }

    function drop(query) {
        const next = Object.assign({}, entries);
        delete next["q:" + query];
        entries = next;
    }

    // Forget cached replies after the library changed or the source went away.
    function invalidate(keep = []) {
        delay.stop();
        queued = "";
        const next = {};
        for (const query of keep) {
            const entry = entries["q:" + query];
            if (entry)
                next["q:" + query] = entry;
        }
        entries = next;
        invalidated();
    }
}
