import Sillage 1.0
import QtQuick

// How the user looks at the list of the open page: in which order, and what they look for in it.
// Sillage does both by itself with a list that it holds whole. A library comes in pages, so its
// source does them there.
QtObject {
    id: list
    property bool demo: false
    property string page: ""
    property string part: ""
    property var detail: ({})
    // The page is a section of the library.
    property bool paged: false
    property int section: Source.Tracks
    // The rows of the page, whether they are up to date, whether more of them can come, and where
    // the page stands.
    property var rows: null
    property bool settled: true
    property bool more: false
    property var capture: () => null

    readonly property bool library: paged && !demo
    readonly property bool playlist: page === "detail" && detail.kind === "playlist"
    readonly property bool sortable: page === "tracks" || playlist || part === "tracks"
    readonly property bool searchable: library ? player.canFind(section) : paged || playlist || part !== ""

    // The order that the names of the columns show. The rows of a library follow once its source
    // has answered.
    property int order: Source.AsListed
    property bool reversed: false
    // The orders that the user chose until the window closes, by the name of the list.
    property var orders: ({})
    readonly property string name: [page, part, detail.key].join("/")
    // What the rows of a library were asked for.
    property var listed: ({})
    // The source sorts the open playlist too, and this is what it is asked for.
    property int orderTicket: -1

    // The field of the search is open, and what it holds.
    property bool searching: false
    property string text: ""
    // What the list was searched for. Without it, the list is whole.
    property string query: ""
    // The page shows what the search found. Until then, a library still shows what it had before.
    readonly property bool found: !!query && (!library || listed.query === query)
    // How the whole list was before the search.
    property var behind: null
    // Every row is there, at its own place.
    readonly property bool plain: order === Source.AsListed && !query
    // A library waits for a pause in the typing.
    property Timer pause: Timer {
        interval: 300
        onTriggered: list.apply()
    }

    // The source has to list the library again, from its first row on.
    signal wanted()
    // The page shows what a new search found.
    signal narrowed()
    // The list is whole again. It has to come again when it changed behind the search.
    signal widened(var behind)
    signal fieldWanted()

    function offers(column) {
        return sortable && (!library || player.canSort(section, column));
    }
    // The first choice of a column sorts the list and the second one reverses it. The third one gives
    // the list its own order back, as the name of the numbers does at once. A library has none, and
    // turns again.
    function sort(column) {
        if (!offers(column))
            return;
        const again = order === column && column !== Source.AsListed;
        order = again && reversed && !library ? Source.AsListed : column;
        reversed = again && !reversed;
        orders = Object.assign({}, orders, {[name]: {order, reversed}});
        if (library) {
            behind = query ? Object.assign({}, behind, {whole: false, position: null}) : null;
            wanted();
        } else {
            rows.arrange(order, reversed, query);
            compare();
        }
    }
    // Sillage has sorted the playlist already. Its source may put a few songs elsewhere, and what it
    // plays after a song has to be what the page shows.
    function compare() {
        orderTicket = -1;
        if (!playlist || demo || !rows.total || order === Source.AsListed || !player.canSort(Source.Detail, order))
            return;
        orderTicket = player.ticket();
        player.browse(orderTicket, Source.Detail, "", detail.key, 0, order, reversed);
    }
    // Its answer. Some sources send the first rows before all of them.
    function adopt(ticket, items, partly) {
        if (ticket !== orderTicket)
            return false;
        if (!partly) {
            orderTicket = -1;
            rows.adopt(items);
        }
        return true;
    }
    // The source can go on with the open playlist from any of its songs, in the order of the page.
    function sourced() {
        return playlist && !demo && (order === Source.AsListed || rows.adopted());
    }

    function search() {
        if (!searchable)
            return;
        searching = true;
        fieldWanted();
    }
    function find(typed) {
        text = typed;
        if (library)
            pause.restart();
        else
            apply();
    }
    function close() {
        searching = false;
        text = "";
        apply();
    }
    function apply() {
        pause.stop();
        const words = text.trim();
        if (words === query)
            return;
        if (!query)
            behind = {position: capture(), listed, more, whole: settled && rows.total > 0};
        query = words;
        if (!query) {
            rows.arrange(library ? Source.AsListed : order, !library && reversed, "");
            const before = behind;
            behind = null;
            listed = before?.listed ?? {};
            widened(before);
        } else if (library) {
            wanted();
        } else {
            rows.arrange(order, reversed, query);
            narrowed();
        }
    }
    // What is behind the search is not up to date any more.
    function outdate() {
        if (query)
            behind = Object.assign({}, behind, {whole: false});
    }

    // The library as it was asked for, from its first row on.
    function receive(items) {
        const news = listed.query !== query;
        if (query)
            rows.find(items);
        else if (listed.order === order && listed.reversed === reversed)
            rows.replace(items);
        else
            rows.reorder(items);
        listed = {order, reversed, query};
        if (query && news)
            narrowed();
    }
    function extend(items) {
        if (query)
            rows.findMore(items);
        else
            rows.append(items);
    }
    // The source did not answer. The names of the columns tell the order of the rows again, and the
    // page shows nothing for what was not found.
    function refuse() {
        if (query && listed.query !== query)
            rows.find([]);
        order = listed.order ?? order;
        reversed = listed.reversed ?? reversed;
        // The list opens with this order the next time too.
        orders = Object.assign({}, orders, {[name]: {order, reversed}});
    }

    // What brings the list back as the user asked for it, or as its rows are until the source answers.
    function state(as = {order, reversed, query}) {
        return {order: as.order, reversed: as.reversed, text: as.query, behind};
    }
    // An artist and the page of all their songs share a list, so it is left whole.
    function leave() {
        pause.stop();
        orderTicket = -1;
        rows.arrange(Source.AsListed, false, "");
    }
    // Another page opens, or one that the user comes back to.
    function start(state) {
        const known = state ?? orders[name];
        order = known?.order ?? (library && offers(Source.ByTitle) ? Source.ByTitle : Source.AsListed);
        reversed = known?.reversed ?? false;
        text = query = state?.text ?? "";
        searching = query !== "";
        behind = state?.behind ?? null;
        listed = {order, reversed, query};
        if (!library)
            rows.arrange(order, reversed, query);
    }
}
