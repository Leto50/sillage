import QtQuick

// The arrows go to the closest song or card, whatever list holds it. Tab also goes through what each of
// them contains.
QtObject {
    // The songs and the cards in an item.
    function targets(item, found) {
        for (const child of Array.from(item.children)) {
            if (!child.visible || !child.enabled)
                continue;
            if (child.mediaTarget && child.entry)
                found.push(child);
            else
                targets(child, found);
        }
        return found;
    }
    // Whether a list hides the middle of an item. From inside that list, the way there is open.
    function hidden(item, part, holders) {
        for (let at = item.parent; at && at !== part; at = at.parent) {
            if (at.clip && !holders.includes(at)
                    && !at.contains(at.mapFromItem(item, item.width / 2, item.height / 2)))
                return true;
        }
        return false;
    }
    // The keyboard stays in its part of the window: navigation, the page or the panel.
    function press(event, part) {
        const across = event.key === Qt.Key_Left || event.key === Qt.Key_Right;
        const back = event.key === Qt.Key_Left || event.key === Qt.Key_Up;
        if (!across && !back && event.key !== Qt.Key_Down || event.modifiers & ~Qt.KeypadModifier
                || win.activeFocusItem instanceof TextInput)
            return;
        // Where an item starts and ends in the direction of the key, and across it.
        const placed = item => {
            const box = item.mapToItem(part, 0, 0, item.width, item.height);
            const from = across ? box.x : box.y, to = from + (across ? box.width : box.height);
            const side = across ? box.y : box.x;
            return {item, start: back ? -to : from, end: back ? -from : to,
                    side, edge: side + (across ? box.height : box.width)};
        };
        const all = targets(part, []), holders = [];
        let held = win.activeFocusItem;
        for (let at = held; at && at !== part; at = at.parent) {
            holders.push(at);
            if (all.includes(at))
                held = at;
        }
        // What only holds songs or cards has no place among them. The arrows then start with the first line
        // that shows, or the last one, and the toolbar and the player lie over the ends of a page.
        const nowhere = !all.includes(held) && targets(held, []).length > 0;
        if (nowhere && across)
            return;
        const page = part === stage;
        const here = !nowhere ? placed(held)
            : {end: back ? (page ? T.pageBottom : 0) - part.height : page ? T.pageTop : 0, side: 0};
        const ahead = all.map(placed).filter(at => at.start + at.end > 2 * here.end
            && (!across || at.side < here.edge && at.edge > here.side)
            && !hidden(at.item, part, nowhere ? [] : holders));
        if (!ahead.length)
            return;
        // The next row, and there what starts the closest to the same column.
        const line = ahead.reduce((next, at) => at.start < next.start ? at : next).end;
        const off = at => Math.abs(at.side - here.side);
        const next = ahead.filter(at => at.start < line).reduce((next, at) =>
            off(at) < off(next) || off(at) === off(next) && at.start < next.start ? at : next);
        next.item.forceActiveFocus(Qt.TabFocusReason);
        event.accepted = true;
    }
}
