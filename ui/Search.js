.pragma library

// Display order for categories and suggestion groups.
const kinds = ["track", "artist", "album", "playlist"]
// Tie-break between equally strong title matches.
const matchPriority = ["artist", "album", "track", "playlist"]
// Shorter prefixes match too much to single out one result.
const prefixLength = 3

function fold(text) {
    return String(text || "").normalize("NFD").replace(/[\u0300-\u036f]/g, "")
        .toLowerCase().replace(/\s+/g, " ").trim()
}

function ofKind(rows, kind) {
    return rows.filter(row => row.kind === kind)
}

function score(row, needle) {
    const title = fold(row.title)
    if (title === needle)
        return 2
    return needle.length >= prefixLength && title.startsWith(needle) ? 1 : 0
}

// Sources rank within a kind but not across kinds, so only a title that equals or
// starts with the query qualifies. Returns null when nothing does.
function bestMatch(rows, query) {
    const needle = fold(query)
    if (!needle)
        return null
    let best = null
    let bestScore = 0
    let bestRank = matchPriority.length
    for (const row of rows) {
        const rank = matchPriority.indexOf(row.kind)
        const value = rank < 0 ? 0 : score(row, needle)
        if (value > bestScore || value && value === bestScore && rank < bestRank) {
            best = row
            bestScore = value
            bestRank = rank
        }
    }
    return best
}

// The best match first, then a balanced sample in source order, grouped by kind.
function suggestions(rows, query, limit) {
    const best = bestMatch(rows, query)
    // Compare fields: Qt 6.8 can hand out a new object each time it reads a row.
    const lanes = kinds.map(kind => ofKind(rows, kind)
        .filter(row => !best || row.kind !== best.kind || row.key !== best.key))
    const taken = lanes.map(() => 0)
    let remaining = limit - (best ? 1 : 0)
    for (let depth = 0; remaining > 0 && lanes.some(lane => depth < lane.length); ++depth) {
        for (let index = 0; index < lanes.length && remaining > 0; ++index) {
            if (depth < lanes[index].length) {
                ++taken[index]
                --remaining
            }
        }
    }
    return lanes.reduce((picked, lane, index) => picked.concat(lane.slice(0, taken[index])),
                        best ? [best] : [])
}
