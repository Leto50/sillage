# Sillage architecture

[English README](../README.md) · [Guide en français](../README.fr.md) · [Validation](validation.md)

## V1 implementation

Music Assistant is the only production adapter in V1. Without a saved server, the application starts on a welcome page that shows the login form of the source. With one, it starts on the settings until the server answers. Appearance preferences and demo mode work without a server.

Sillage uses Qt Quick and C++20 with CMake. Qt WebSockets and Qt D-Bus handle provider communication and desktop media controls. QML consumes QObject and QAbstractListModel directly. The window uses Qt platform plugins, which allows the same application to run under Hyprland on Wayland or through XCB under XWayland.

| Code | Responsibility |
|---|---|
| `src/main.cpp` | Owns the source chosen by `src/sources.cpp`, the shared `Interface` model, the QML engine and MPRIS. Configures a 96 MiB HTTP disk cache for artwork. Decoded images and GPU textures use separate memory. |
| `src/provider.h` | Defines the `Provider` interface and the `Media`, `Output`, and `Timeline` types. Media keys are opaque outside the provider. |
| `src/catalog.*` | Reconciles library, queue and output rows by identity while preserving surviving model indexes. Keeps the whole list while the page shows it in another order or only what a search finds. See [order and search of a list](#order-and-search-of-a-list). |
| `src/arrangement.*` | Sorts songs and finds words in them. It depends on no provider. |
| `src/selection.*` | The songs of the open list that the user picked. Published to QML as `selection`. See [several songs at once](#several-songs-at-once). |
| `src/session.*` | Implements the Music Assistant WebSocket session, authentication, request correlation, partial results, timeouts, and reconnects. |
| `src/tls.*` | Handles certificate trust for the session and artwork requests. |
| `src/musicassistant.*` | Adapts Music Assistant commands, events, metadata, and artwork to the common types. |
| `src/malibrary.cpp` and `src/maplay.cpp` | The library of the server with its orders and its searches, and what the user chooses to play. |
| `src/maartist.cpp`, `src/maalbum.cpp` and `src/malisting.*` | Build the whole page of an artist or an album from the library and the music services. See [complete artists and albums](#complete-artists-and-albums). |
| `src/playback.*` | Manages the selected output, commands, queue, and position estimates using a monotonic clock. |
| `src/shelves.*` | Defines the `ShelfProducer` contract and its two producers: the active source's own shelves and the library shelves built by Sillage. See [home page](#home-page). |
| `src/home.*` | Composes producers into the `home` model, keeps shelf identity across refreshes and loads shelf items with bounded concurrency. |
| `src/playlists.*` | `PlaylistEditor` runs playlist edits one at a time and lists the playlists that accept tracks. Published to QML as `playlistEditor`. See [playlist editing](#playlist-editing). |
| `src/maplaylists.*` | Music Assistant side of playlist editing: rights, edits and the background tasks that apply them. |
| `src/lyrics.*` | Parses LRC and plain text into the provider-neutral `Lyrics` document. See [lyrics](#lyrics). |
| `src/lyricsengine.*` | Requests lyrics for the current track, caches them and follows the `Playback` timeline. Published to QML as `lyrics`. |
| `src/analysis.*` | Provider-neutral tempo, musical key and loudness envelope, with validation and Camelot notation. See [audio analysis](#audio-analysis). |
| `src/analysisengine.*` | `AnalysisStore` requests, coalesces and caches analysis per track. Each `AnalysisEngine` shows one track from it, only while a view needs it: `analysis` follows the current track, `trackAnalysis` shows the track page's subject. |
| `src/heldkeys.*` and `src/taborder.*` | See the keys before the window does. A key that stays down presses something only once. Tab goes through the rows of a list in the order in which they are read, and no key finds one that is still being made. See [keyboard and mouse](#keyboard-and-mouse). |
| `src/system.*` and `src/theme.*` | Expose source identity and optional QML component URLs, validate the theme, and publish live appearance updates. |
| `src/masession.*` | Owns the WebSocket transport, saved connection and output preferences, token storage via `secret-tool`, certificate decisions and local routing. |
| `src/localplayer.*` | Starts and reaps the native Sendspin process, reads its private control socket via the CLI and exposes pairing state. |
| `src/mpris.*` | Exposes MPRIS 2.2 metadata, capabilities, changed properties, `Seeked`, and commands on D-Bus. Checks commands before they reach `Playback`. |
| `src/covertones.*` | Finds the two colours that lead a cover, for the columns. |
| `src/artwork.*` | Copies the current artwork into a private, bounded cache so that desktop clients read a local file without provider credentials or certificate decisions. |
| `src/discordipc.*` | Finds the local Discord socket, checks that its owner is the current user, frames messages and reconnects with a backoff from 1 to 60 seconds. |
| `src/presence.*` | Builds the activity from the timeline and the user's choices: templates, field limits and the public address filter. |
| `src/discord.*` | Persists the settings, follows `Playback`, groups updates and applies the rate limit of five per 20 seconds. |
| `ui/Navigation.qml` and `ui/Main.qml` | Manage page history, views, panels, and shortcuts. Navigation discards results for superseded requests. The demo supplies its own data. |
| `ui/PlayerState.qml`, `ui/PlayerCommands.qml` and `ui/DemoPlayer.qml` | What plays, what the source allows and the queue around it, then what the user asks of the player, which `Navigation` extends. The demo has a queue of its own. See [playing](#playing). |
| `ui/OpenList.qml` and `ui/ListSearch.qml` | The order and the search of the open list, published as `n.list`, and the field of the search in the toolbar. See [order and search of a list](#order-and-search-of-a-list). |
| `ui/SongPicks.qml`, `ui/SelectionMenu.qml` and `ui/SongPile.qml` | What becomes of the picked songs, published as `n.picks`, their menu, and the covers that stand for them. See [several songs at once](#several-songs-at-once). |
| `ui/SongDrag.qml` | Takes songs from the open list to a playlist of the left column. See [songs dragged to a playlist](#songs-dragged-to-a-playlist). |
| `ui/Dock.qml`, `ui/DockSong.qml`, `ui/DockLight.qml` and `ui/VolumeControl.qml` | The player: the song on the left, the progress above the transport in the middle, the volume and the outputs on the right. In a narrow window the progress takes the whole width above the three groups. `DockLight` is the light behind a fixed player. |
| `ui/PlayerKeys.qml` and `ui/VolumeState.qml` | The keys of the player, in the window and in fullscreen alike, and the volume that they share with both volume controls. See [keyboard and mouse](#keyboard-and-mouse). |
| `ui/PageToolbar.qml` | The sidebar and the history on the left, the queue and the lyrics on the right above the column that they open, in glass groups over the scrolling page. The search of the open list stands beside them. The home page has a refresh there instead, because the other pages follow the library by themselves. |
| `ui/PopupGlass.qml`, `ui/TooltipGlass.qml`, `ui/Lens.qml` and `ui/Frost.qml` | Menus and tooltips use a dense blur. Cover buttons and the light floating player use the toolbar lens. All sample the page through `Frost`. |
| `ui/Notice.qml` | The short message at the top of the page, such as what became of an edit. |
| `ui/MediaCredits.qml` | The artists of an entry on one line, with its album or its version. See [line of artists](#line-of-artists). |
| `ui/GlassMenu.qml`, `ui/MenuChoice.qml` and `ui/MenuLine.qml` | A menu on glass and its lines. `ui/MediaMenu.qml` lists what a song, an album, an artist or a playlist can do, and `ui/OutputsMenu.qml` where the music can play. See [menus and dialogs](#menus-and-dialogs). |
| `ui/GlassDialog.qml` | A question in the middle of the window, on glass, with its buttons. The playlist dialogs and the certificate prompt are made of it. |
| `ui/ClickFocus.qml`, `ui/FocusReveal.qml` and `ui/ArrowKeys.qml` | Take the focus of the keyboard away from what was clicked, scroll to what has it, and lead the arrows from one song or card to the next. See [keyboard and mouse](#keyboard-and-mouse). |
| `ui/Segments.qml` and `ui/KeyCap.qml` | A choice between a few values side by side, and the drawing of a key. |
| `ui/Preferences.qml`, `ui/SettingsState.qml` and `ui/*Settings.qml` | The settings in four tabs, the tab that shows, and the content of each. See [settings and first launch](#settings-and-first-launch). |
| `ui/SettingsTab.qml`, `ui/SettingRow.qml` and `ui/SettingLine.qml` | A tab, one subject with its name on the left, and one option on a line. `Toggle`, `Segments`, `TextAction` and `PictureChoices` are the controls that go there. |
| `ui/PictureChoices.qml` and `ui/WindowSketch.qml` | Choices shown by a small drawing of the window, in the colours of the theme. |
| `ui/WelcomePage.qml` | The window of a first launch, around the login form of the source. |
| `ui/SidebarContent.qml` | Search, destinations, playlists, settings and connection status, inside the resizable navigation column. |
| `ui/ColumnSurface.qml` and `ui/ColumnEdge.qml` | Background of the navigation and the open panel, and its continuation around the page. |
| `ui/HomePage.qml` and `ui/HomeShelf.qml` | Home page and shelf renderer: row, grid and list layouts, per-shelf loading and failure, **See all**, and restoration of the page and rail positions. |
| `ui/StationCard.qml` and `ui/StationArt.qml` | A station on the home page, as a wide card, a tile or a low strip, and its artwork, drawn by `station.frag`. The same artwork makes the band of a playlist. |
| `ui/PageTitle.qml` and `ui/HeaderAnchor.qml` | The title of the home, library and settings pages, and the rule that keeps a page at its beginning when its header changes height. |
| `ui/SongRow.qml`, `ui/SongColumns.qml` and `ui/SongNames.qml` | A song on one line, the place of each of its columns, and their names above the list. See [lists of songs](#lists-of-songs). |
| `ui/TitleText.qml` | A title and its version, such as "Live", on one line. See [versions of a title](#versions-of-a-title). |
| `ui/PlayButton.qml` | The round play button of a card, which pauses what it started. |
| `ui/ListEnd.qml` and `ui/Retry.qml` | The end of a list: more is coming, it did not come, or there is nothing. **Try again** asks the source once more. |
| `ui/EntityHeader.qml`, `ui/EntityActions.qml`, `ui/FactLine.qml` and `ui/Portrait.qml` | The top of an album, an artist, a playlist or a song: picture, name, facts that may lead to another page, and buttons. An artist without a picture shows initials. |
| `ui/CoverZoom.qml` | The picture at the top of a page, as large as the window allows. See [menus and dialogs](#menus-and-dialogs). |
| `ui/PageHead.qml` | The title of a library page, with the size of the library and the actions of the page. |
| `ui/MediaCard.qml`, `ui/CardCover.qml`, `ui/AlbumCard.qml` and `ui/ArtistCard.qml` | What every card shares: the click, the keyboard and the menu. Then a cover with its play button, and the cards made of them. |
| `ui/LibraryGrid.qml`, `ui/PlaylistCard.qml` and `ui/Halo.qml` | The pages of albums, artists and playlists, a playlist as a wide band, and the light or the shadow of a cover. See [library pages](#library-pages). |
| `ui/CardShelf.qml` and `ui/ShelfHead.qml` | One row of cards that fills the width of a page, and the title of a section with **See all**. |
| `ui/ArtistPage.qml`, `ui/Artist.js`, `ui/ArtistPhoto.qml`, `ui/ArtistBanner.qml`, `ui/LatestRelease.qml` and `ui/Story.qml` | Page of an artist: order of the releases, wide photo, name on the photo, latest release and biography. See [artist page](#artist-page). |
| `ui/PlaylistStore.qml` and `ui/PlaylistDialogs.qml` | Playlist rights and edits for the interface, including demo playlists kept in memory, and the dialogs that choose, name and delete a playlist. |
| `ui/Search*.qml`, `ui/TopMatch.qml` and `ui/Search.js` | Suggestion selector, results page with its closest result, reply store and best-match policy. See [search](#search). |
| `ui/Scrub.qml`, `ui/WaveformBars.qml` and `ui/MusicalFacts.qml` | Progress bar with the optional waveform, its generic bar renderer, and tempo and key under the current track in the queue panel. |
| `ui/TrackDetail.qml`, `ui/SongSpecs.qml` and `ui/SongWave.qml` | Song page: the header with each value under its name, then the waveform, seekable while the song plays, with tempo, key and Camelot code. Opened from **Go to song** in the media menu or with Ctrl+I for the current song. See [song page](#song-page). |
| `src/credits.*` and `src/creditsengine.*` | MusicBrainz documents and matching rules, and the engine that asks for the credits of the song on the page. They depend on no provider. |
| `ui/SongCredits.qml` and `ui/SongEditions.qml` | Credits, one row for each role with everyone who had it, and the editions that the source can play. |
| `ui/ImmersivePlayer.qml`, `ui/ImmersiveArtwork.qml`, `ui/ImmersiveCard.qml` and `ui/ImmersiveQueue.qml` | Fullscreen player: layout, artwork scene, playback card, and the whole queue around the current track. `QueueHead`, `QueueFold`, `ClearQueue`, `TimeLeft`, `GlassButton` and `WheelScroll` are its parts. See [fullscreen player](#fullscreen-player). |
| `ui/QueueMover.qml` and `ui/QueueSlide.qml` | Queue reordering for both queue views: the drag, its gap, edge scrolling and cancellation, and the offset of each row. See [queue reordering](#queue-reordering). |
| `ui/SidePanel.qml`, `ui/PanelSong.qml` and `ui/PanelRest.qml` | The panel on the right: the song that plays, then the queue or the lyrics, or why there is nothing to list. See [side panel](#side-panel). |
| `ui/SleepButton.qml` | Stops the playback after the current track, in the queue panel and in fullscreen. |
| `ui/QueuePanel.qml` and `ui/QueueRow.qml` | The upcoming songs in the panel, below the name of what the music comes from. |
| `ui/LyricsList.qml` and `ui/LyricLine.qml` | The lines of the lyrics, how they follow the song and how they answer. `LyricsPanel` with `PanelLine` shows them in the panel, and `ImmersiveLyrics` with `ImmersiveLine` on the fullscreen scene. |
| `ui/T.qml` | Maps validated theme values and local preferences to shared palette, metrics, typography, and motion. |

### Queue reordering

A source with `Feature::QueueReordering` marks the entries that can change places with `QueueItem::movable`. A `QueueMove` names the entry by output, queue and entry ID, never by media key, and its destination by the two entries that surround it there. The source must move nothing when these are no longer side by side. It answers with `queueMoved(ticket)` once it holds the new order, or `queueMoveFailed(ticket)` after its session reported why.

`Playback` shows a move at once over the last reported entries and sends one request at a time. Further steps of the same entry join into one request while the first one waits. A refusal restores the reported order and discards the waiting moves, as does a lost connection or another output. While the source still has unlisted upcoming entries, nothing goes behind the last listed one, because the entry that follows is unknown.

The list model does not change during a drag. `QueueSlide` offsets the rows to open a gap, and a copy of the row follows the pointer, so a cancelled drag leaves nothing to undo and nothing is sent before the drop. The drag area lies behind the rows, whose clicks and links keep working. Fingers on a touch screen still scroll the list.

### Song page

The page has no frames. The header is the one of an album, with the artists, the album, the year and the length under their names. The day of the release is in the tooltip of the year. `SongWave` keeps the place of the waveform with a flat line while the answer is on its way, and takes no room when the source has none. The credits stand beside the editions, or above them when the page is narrower than 760 px. The albums of the song take as many rows as they need.

A source that knows less gets a shorter page: no waveform, facts, editions or albums, and no empty section in their place.

### Song credits

Credits come from [MusicBrainz](https://musicbrainz.org/doc/MusicBrainz_API) for every source, because sources rarely expose roles. Its core data is in the public domain (CC0) and needs no key or account. `Media` carries the open identifiers the source knows: `recordingId` and `isrcs`.

The engine tries the recording ID, then up to two ISRCs, then a search. A search result counts only when title and artist agree, the duration is within 3 s and the recording has no comment such as "live". Comments that only name a master ("explicit", "clean", "Dolby Atmos mix") are accepted. Versions other than remasters, explicit, album or original versions are not searched. Up to three matching recordings are read until one has credits. No match means no credits rather than a guess. The page then tells a recording without credits, with a link to complete it, from a song that was not recognized, with advice on tags when the user has a local file.

Requests start at least 1.1 s apart, and a busy server is retried three times with a growing delay. The last 64 answers stay in memory. Nothing is sent before a song page opens, in demo mode, or when **Song credits** is off in Settings. The user agent names Sillage, its version and the repository, as MusicBrainz asks. Builds maintained elsewhere can set another contact with `-DSILLAGE_CONTACT=`.

Albums come from the provider: `Section::Detail` with a track key returns the albums it appears on. Music Assistant searches its services for them, so the page asks once and a library change does not repeat it.

### Home page

![Demo home page with a source shelf and library shelves](accueil.png)

The home page separates three roles. Producers decide which shelves exist and what they contain. `Home` composes them into one ordered model. `HomePage.qml` and `HomeShelf.qml` render that model and know nothing about the producers.

A `Shelf` (`src/provider.h`) carries an ID that is stable within its producer, a title, an optional subtitle, an optional origin naming the service that supplied the content, a layout hint and an optional `Section` for **See all**. The hint is `Automatic`, `Row`, `Grid` or `List`. The renderer shows rows as a horizontal rail, grids as at most two rows and lists as at most five track rows. `Automatic` is rendered as a row. **See all** appears only when the shelf names a library section, which shows the complete content, and has more items than it shows at once. A shelf without a section never pretends to have more.

Items are ordinary `Media` values, so a shelf can mix kinds. `Media::playable` and `Media::browsable` record actions the source confirmed. When unset, an item keeps the behavior of its kind. An item with `browsable == false` has no detail page: it plays when clicked and its menu offers no **Open details**. An item with `playable == false` shows no play button and cannot be queued. A `station` is a continuous stream: it plays but is never queued and offers no favorite or dislike. This leaves room for non-playable informational items without changing the contract.

`ShelfProducer` has two requests, `list(ticket)` and `load(ticket, shelf)`, and answers with `listed`, `loaded` or `failed` carrying the same ticket. `name()` scopes shelf IDs, so the composed key is `producer/id`. Two producers exist:

- `SourceShelves` forwards to `Provider::requestShelves` and `requestShelf` when the source declares `Feature::Discovery`. Without it, the producer lists nothing. While the source is offline, both requests fail.
- `LibraryShelves` builds Albums, Artists and Playlists rails and a Tracks list from the normalized catalog through `Playback::browse`, with the subtitle **Your library** and **See all** for each. It needs only catalog browsing, so a source without discovery still has a usable home page.

`Interface` lists the source producer first, then the library producer. A new producer, such as a local history or a second source, implements `ShelfProducer` and joins that list. `Playback::ticket()` allocates tickets for the producers, Navigation and search, so a ticket is never reused within a session.

`Home::refresh()` lists every producer and composes only when all have answered, so the page never shows a partial order. Composition keeps producer order and the order of each listing, skips shelves without an ID or a title and the second occurrence of a key, and keeps at most 24 shelves. Rows are reconciled with inserts, moves and removals, never a model reset, and a surviving shelf keeps its items while they reload. A producer whose listing fails keeps the shelves it showed before, and the page reports that some sections could not be updated, with **Try again**.

A shelf loads its items when its delegate is created. The view keeps delegates for one screen beyond the visible area, so shelves further down wait until the user scrolls toward them. At most four shelves load at once and the rest wait in a queue. Items are deduplicated by key within a shelf, items without a key are dropped and each shelf keeps at most 24. A shelf that returns nothing is hidden. A failed load shows **This section could not be loaded.** with **Try again**, or keeps the previous items and marks the page incomplete. Late answers carry an unknown ticket and are ignored. Losing the session clears the page.

`Home::outcome` sums the shelves up. It is `ready` as soon as one of them has items, `loading` until then, and `empty` when all of them answered with nothing. When nothing came at all and nothing is still expected it is `failed`, then `retrying` while the page asks again. In these last two states the page hides its shelves and says it once, with one **Try again**. An empty library gets one sentence too.

For each populated shelf, `Home` exposes the kind that all items share, or nothing when they differ. Radios count as stations. `HomeShelf` uses that role on horizontal rows, at any position in the producer's order. Mixed rows, grids and lists keep their normal cards.

- In a row of stations, the first card is wide. Its artwork stands on the right and dissolves into a tint of its own colours, under the name and a **Listen** button. The next cards are tiles with the name at the bottom. When the row is narrower than 700 px, all of them become low strips.
- In a row of artists, each portrait has only a name. The library, search and artist pages use the same cards and allow two lines for each text.

A window under 700 px in height uses the small titles, cards and gaps of compact density (`T.tight`), and strips for stations. This leaves room for two rows above the player.

`station.frag` draws a station card in one pass, with its rounded outline. The tint is the average of the artwork, read from a 32 × 32 layer that is drawn once per image, with a bounded luminance. On a tile, a veil darkens the bottom. It gets denser where the artwork is light behind the text, and what still shines through is dimmed around the label. The text is white in both themes. Software rendering uses plain gradients.

`Navigation` keeps the page position when the user opens an item and comes back, including the horizontal offset of each rail. A library update refreshes the shelves in place without moving the page. Playback is independent of the home model, so neither a refresh nor a failure interrupts it. Demo mode calls `home.preview()` with fixed shelves from `ui/Demo.js`. Preview updates reuse the item models when the shelf IDs and order are unchanged.

### Search

The text in the search field is a draft. `Navigation.query` and `Navigation.category` hold the committed search, which changes only on submission or a filter change. Both add history entries. Typing never does.

`SearchStore` keeps the eight most recent replies, keyed by query, for the selector and the results page. A draft waits 300 ms. Submitting it reuses the pending or answered request. A reply can only fill the entry of its own ticket, so a late reply never replaces newer results. A library change or disconnection drops the cache. The committed results then refresh in place.

`Provider::searchScope()` declares the result kinds and the per-kind cap. The page offers only those filters, and its last line says when a category reached the cap. Search has no pagination: a provider that returns `more` gets a note that results are missing.

Sources rank results within a kind, not across kinds. The closest title match ignores case, accents and repeated spaces. A title equal to the query wins over a title that starts with it, which requires at least three characters. Ties go to artist, album, track, then playlist, then source order. Suggestions list that match first, then take up to six results in turn from each kind.

The **All** page starts with the closest result beside four songs, and does not repeat it under its own kind. When no title qualifies, the songs take the whole width, with the columns of a library page. Artists, albums and playlists follow in one row each, and **See all** opens the filter of that kind.

### Playlist editing

A source with `Feature::PlaylistEditing` answers `playlistRights(key)` with three separate rights: change the tracks, rename, and delete the playlist itself. The answer is unset until the source has described the playlist, and the interface then offers nothing. `canCreatePlaylist()` and `playlistContent()` cover creation and the kinds of media that can be added. Deleting a playlist must never stand for removing a reference to it from the library.

A row of a playlist carries `Media::playlist` and `Media::entry`. The entry is opaque and belongs to one occurrence, so repeated tracks stay distinct. `removeFromPlaylist()` takes several rows of one playlist, each with the key of the media that the user saw there. They leave together. The source must refuse all of them when the playlist no longer holds one of these media at its place.

`PlaylistEditor` sends one edit at a time, because a position read during one edit is wrong during the next. Each edit has a ticket. Nothing is shown as done before `playlistEdited(ticket, ...)`. Removal is disabled on a playlist with an edit in progress. When the connection drops, waiting edits are discarded, dialogs close and nothing is sent again: the source may have applied the interrupted edit, so the user is asked to check.

After an edit, pages reload through `libraryChanged()`. `Catalog` keeps the rows before and after the change in place, so one copy of a repeated track can leave without moving the others, the scroll position or the selection.

### Lyrics

`src/lyrics.*` defines one document for every source. A `Lyrics` value carries its timing level (`None`, `Line` or `Word`), the lines, the source name, the language, the precision of the source timestamps in milliseconds, and whether the timing was rejected. A line has a start and end in milliseconds, its text, an optional voice, optional word timings, and a flag for background vocals. A gap is a timed line without text. Untimed lines have a start of -1.

`LyricsFormat::fromLrc()` accepts `[mm:ss]`, `[mm:ss.x]` to `[mm:ss.xxx]` and `[mm:ss:xx]` stamps, several stamps on one line, `[offset:]`, `[la:]`, `[length:]`, enhanced `<mm:ss.xx>` word tags, `v1:` voice prefixes and `[bg:…]` background lines. It sorts lines stably, removes identical duplicates, merges consecutive gaps and derives each end from the next lead line. Word timings are kept only when the source supplies them. A text with fewer than half its lines timed becomes plain text. The timing is rejected, and the text kept as plain lyrics, when the last line starts more than 5 s after the track duration or when `[length:]` differs from it by more than 5 s. `choose()` prefers synced lyrics and falls back to plain text.

`LyricsEngine` is the single consumer for the lyrics panel and fullscreen player. A view sets `enabled`. While disabled or offline the engine sends nothing. It requests lyrics only for `track` media, through `Provider::requestLyrics(ticket, key)`. A track or source change bumps the ticket, so late answers are ignored. A failure is retried once after 10 s. **Try again** retries on demand. The last 24 tracks are cached with their offset. Disconnection clears the cache. `Provider::lyricsChanged(key)` refetches a cached track only when it had no synced lyrics.

The engine keeps no clock of its own. It reads `Playback::elapsedMs()`, the same monotonic estimate as the progress bar, on `Playback::tick` and at the next line start with one precise single-shot timer. It publishes the current line, the last line of a group of lines that start together, progress within the line and the time remaining. Background lines never become the current line. Signals fire only on line changes, on state changes and when progress drifts by more than 250 ms. The timer stops when paused, stopped, disabled or plain.

The offset applies to the current track for the session, between -10 and +10 s. A positive value shows lyrics later. `seekTo(line)` adds the offset and rounds up to a whole second, or down when rounding up would skip the line. It is available only when the source supports seeking. The panel follows the current line until the user scrolls. Scrolling never seeks. **Back to current line** resumes following.

Demo mode calls `preview()` with synthetic LRC from `ui/Demo.js` and a fixed position. Sillage contacts no lyrics service itself. Sources and privacy are covered in the [validation notes](validation.md#synchronized-lyrics-issue-32).

### Audio analysis

`src/analysis.h` defines `TrackAnalysis` and `Waveform`. A `TrackAnalysis` carries an optional tempo in beats per minute, an optional `MusicalKey`, its source, its origin and the source fields that Sillage does not interpret. Unknown values stay empty: a tempo is never zero and a key without a mode never becomes major. `AnalysisOrigin` distinguishes provider results from future tags and local estimates. V1 sources only relay provider results.

`MusicalKey::parse()` accepts a pitch class with `#`, `b`, `♯` or `♭` and an optional `major`, `minor`, `maj`, `min` or `m`. `camelot()` returns the Camelot code only when the mode is known. `AnalysisFormat::bpm()` keeps finite numbers between 1 and 999. `AnalysisFormat::envelope()` accepts 2 to 16384 finite values between 0 and 1 and rejects the whole envelope otherwise.

A `Waveform` is a precalculated loudness envelope whose bins evenly cover the recording. It is neither PCM, a spectrum nor beat timing, and nothing in Sillage reacts to the audio itself. It records the duration it covers and the analyzed edition. `AnalysisFormat::aligned()` refuses an envelope whose duration differs from the playing item by more than 2 s, because it would place the progress wrongly.

`AnalysisStore` owns the requests and caches of one source. It sends at most one request per track and kind at a time, whichever views show the track, and keeps the last 64 analyses and 12 envelopes. Answers carry store tickets, so an answer always lands on its own track and never on the one shown since. Views hold the tracks they show. An empty answer or a failure is forgotten when no view holds its track any more, so a track that the server analyzes in the meantime is asked again when it is shown again. Disconnection clears everything.

`AnalysisEngine` shows one track from the store. The `analysis` instance follows the current track like the lyrics engine. `detailsEnabled` is set while the queue panel shows it, and `waveformEnabled` while the waveform progress bar is selected. The `trackAnalysis` instance shows the track given to `inspect()` by the track page and is enabled while the page is visible. While a flag is off or the source is offline, the matching request is not sent, so the standard bar never fetches an envelope. When the page shows the current track, both instances share one request and one answer. A failure is not retried automatically, only when the view is shown again or the track changes. `peaks(count)` returns the maximum of each slice, so short peaks remain visible at any width.

`Scrub` draws the envelope with `WaveformBars` when given one and keeps the standard bar otherwise, including while loading, for unanalyzed tracks and with unsupported sources. Each color is painted once per size or data change, and progress moves a clip. Keyboard steps seek by 5 s. Demo mode calls `preview()` with generated values labeled as synthetic.

### Discord Rich Presence

`DiscordPresence` consumes the same `Playback` signals as MPRIS and owns no timer while nothing changes. Only `main.cpp` calls `start()`, so demo mode and tests never contact Discord. A position that agrees with the clock within 2 seconds sends nothing. One of the five slots per window is kept for settings changes. When a change that hides data finds no slot, the connection is dropped so that Discord forgets the old activity.

Providers set `Media::publicArt` and `Media::publicLink` only for addresses anyone may open. The core filter then accepts plain HTTPS addresses of public hosts without credentials, ports, queries or fragments. The Music Assistant adapter restricts both to known public catalogs and image hosts, because a self-hosted server may have a public name of its own.

### Rendering and themes

In a window of 1120 px or less, the right panel floats inside the page. See [side panel](#side-panel). A single player host either floats inside the stage or lies on the frame of the window. See [player](#player).

PageGlass uses the fullscreen softening shader to derive a 32 × 32 palette from a 128 px sample of a cover. The atmosphere shader stretches colours from the perimeter through the fullscreen folds. A 256 × 256 half-float layer caches the field. The page shader refracts it at the rim and diffuses neighbouring colours when blur is enabled. The central pane has no grain.

`PageGlass` stacks three of these backgrounds: one in the colours of the theme and two that take turns to hold a cover. The next cover loads behind the current colours, then fades in over them within `T.slow`. Only the backgrounds that show are drawn, and one that has faded out releases its picture.

`glassSeed` selects a position in the 120-second cycle. Fixed and Random hold that position across navigation. Random draws once per window or on demand. Keeping a pattern saves its position as Fixed. The motion timer runs only for Animated with full motion, a nonzero tint and a visible, non-minimized accelerated pane. Its 34 ms interval limits updates on high-refresh screens. The fullscreen clock remains independent.

A page tinted by a cover stays dark in a dark window and light in a light one, whatever the cover. `page.frag` holds the colours of the cover between two extremes, the page behind a white cover and the page behind a black one, and `Theme::pageInk` picks inks that stay readable on both. A dark page dims bright colours along one curve instead of clipping them. A pale page lets a share of them through its paper. The inks therefore never wait for the picture and never change between two covers. The accent keeps its hue and moves until it stands out on the harder extreme.

The page of an album, an artist, a playlist or a song has the colours of its own cover, `art`. Any other page has those of the song in the player, `playing`, and so has a page whose cover is missing or cannot be read. A pause changes nothing. A page that is `awaiting` its cover keeps the current colours until 400 ms go by without news of it, and so does every page while the player is empty between two songs. When the cover of a song takes more than three seconds, the theme shows until it is there. Without any of these covers, or with **Page background from the cover** off, the theme gives the background, the accent and the reflection. What lies on a page takes its inks from `PageGlass.colors`, through a `colors` property that each component passes on. Software rendering uses a static theme gradient.

The pointer lays a thin veil of ink over a button, `T.hover`, so that the glass below stays visible. `T.veiled` mixes it with the fill of a button that has one. The surface behind an icon alone is round and leaves `ActionButton.air` around it, and `T.apart` separates the buttons of a group.

Pages fill the stage and scroll behind the toolbar and the floating player. Each page keeps the room for them inside its own content, `T.pageTop` above and `T.pageBottom` below. The large page titles start a little higher, at `T.titleTop`, and so do not move from one page to the next. Keyboard focus, restored positions and `ThemeScrollAnchor` take these two strips into account.

`PageToolbar` draws nothing between its groups. One texture holds the strip of the page under them, `frost.frag` blurs it at a sixth of its size and `glass.frag` draws each group from the result. The glass follows the theme: dark under light icons, light under dark ones. The textures update only when the page changes. With blur off or software rendering, the groups use a solid fill. The buttons and the player stop clicks from reaching the page and let the wheel through. A button over a cover is made of the same glass. `CoverButton` loads its `Lens` only while it shows, which is on the cards under the pointer and the keyboard focus.

`PopupGlass` is the background of what opens over the window. `Frost` keeps a picture of what lies under it at a ninth of its size, blurs it with `frost.frag`, and `popup.frag` draws the pane and its shadow in one pass. The pane dims what shows through, or lightens it in a light theme, until both text colours of the theme keep a contrast of 4.5:1. Colours that respect this bound stay as they are. With blur off, nothing shows through. The software renderer draws a plain pane with a line around it. Behind a dialog the window is dimmed, and the glass takes the same veil so that it looks as if it lay above it.

One tooltip serves the whole window, and `TooltipGlass` gives it this glass with a shorter shadow. A tooltip stays for as long as the pointer rests on a button. Glass that follows the page draws the window a second time in every frame, so the one of the tooltip is not `live`: it keeps the picture that it had when it came. The tooltip fades in and leaves at once, because Qt opens the next one without a delay while it still shows.

`Notice` writes a short message on this glass for 4.6 seconds. It stays in the middle of the page and in line with the buttons at its top. When it would touch one, or has several lines, it goes under them. `PageToolbar` and `ImmersivePlayer` tell what their buttons leave free. The message is an item over the page and not a popup, because Qt keeps the clicks on a popup from what lies behind it. Its glass takes the picture of the page alone: a picture of the window would hold the message itself.

`Theme::columnColors` returns three colours for each column, from top to bottom, and the colour of the window around the page. The navigation and the open panel take the same two hues in opposite order. The function limits the tint for text and focus contrast. Solid columns use the sidebar colour everywhere. `ColumnEdge` continues a docked column under the page. The tint stays whole around the corners of the page, then fades to the window colour. The page is opaque, so only the strips around it show this light. The four masks that round its corners take their colour from the edges. The function also returns the light of a fixed player, whose strength suits the ends of both columns and the window between them. When playback tint is enabled, the window samples a single 32 × 32 cover for the columns and that light. An asynchronous result is valid only for the current cover. With playback paused, artwork disabled or no usable sample, the columns use the accent and the reflection colour of the theme.

`coverTones` picks the two colours that take their place during playback. It weighs the hues of the sample, vivid pixels more than dull ones. The heaviest hue comes first. The second is the next one that differs enough, which may be a neighbour such as orange beside red. A cover with a single hue gets a deeper shade of it. Scaling a cover changes the weights a little, so between two close ones the warmer hue leads. `glow` then turns each colour into light at full value. On a dark column it brings yellow to amber, which would otherwise look olive, and limits the luminance so that cyan or white does not outshine violet. The less colour a cover has, the closer its tint stays to its own grey. A satin column uses these two colours at the strength of the theme's own, so a cover changes the hue of a column but not how much it shows. The two-colour style mixes 32% of them into the colours of the theme.

For #9, compare idle and scrolling CPU, GPU time and memory at the same window size and scale with both player styles, blur on and off, and artwork disabled. Include panel transitions and changes of artwork. The floating player adds rendering passes and intermediate textures when blur is enabled. Rounded covers use a compiled shader and an intermediate texture for each visible cover. The software renderer omits this mask.

A preliminary #25 check used the Release demo at 1320 × 820 under Xvfb with Mesa llvmpipe and Qt 6.12.1. Each configuration ran in a fresh process for two seconds before one three-second idle sample with `python tests/measure.py PID --seconds 3`. Floating RSS was 250.5 MiB with blur and 245.5 MiB without it. Fixed RSS was 248.8 and 243.3 MiB respectively. All four samples recorded zero extra CPU ticks. These short software OpenGL runs cannot establish GPU cost, interactive performance or a desktop baseline.

Library lists and grids reuse delegates and request async artwork decoding at the display size. A card or the header of a page keeps one decoding size, such as `T.cardPixels`, when its width changes. Otherwise a column that opens would load every cover again and leave gaps meanwhile. Networking and child processes are event-driven. JSON conversion runs on the main thread. Very large playlists are assembled before display and remain a profiling case.

The [theme guide](themes.md) defines the version 2 contract, precedence, live reload, and the extension boundary for trusted components.

### Player

The floating player stays centred at the bottom of the page. It keeps the width that both columns leave it, whether they are open or closed. In a dark theme, `trim.frag` clips the rectangular output of the fullscreen glass shader to the rounded outline. In a light theme, `Lens` samples the page and a narrow strip beyond the outline for refraction. `glass.frag` lifts shadows for legibility while preserving colour differences between covers. The toolbar and cover buttons use the same material. `pane.glsl` supplies the rounded outline and shadow for both the lens and `PopupGlass`. With blur off or software rendering, the player is opaque.

A fixed player has no surface and no outline. It lies on the frame of the window, above or below the page, which ends against it. Both columns go on behind it to the edge of the window, and what they show ends before it. Nothing marks that end, so `T.whole` fades a row that does not fit, unless the pointer or the keyboard is on it. `DockLight` draws the light of the playing cover with `wash.frag`. The light starts at the edge of the window and is gone before the page. The first colour of the cover is on the left, beside the cover, and the second one is on the right, weaker. Solid columns and software rendering show no light.

### Library pages

Albums, artists and playlists share one `GridView`, and so do the parts of an artist. `T.wall` and `T.bands` choose how many cards fit in a row, and the cards share the whole width. The density changes the gaps, not the covers. Once the user scrolls, the next covers are requested as soon as less than two screens are left below.

Each cover lights the page around it. `Halo` draws that light from the layer that already rounds the cover, whose small mipmaps are the blurred picture, so it needs no blur pass. The lights lie in one item behind all the cells, or they would cover the neighbours. A cell kept for reuse hides its light. Before Qt 6.9, a grid does not tell its cells that it keeps them, so `systemApp.gridPools` turns their reuse off. Those versions only reuse the cells of removed rows anyway. Initials and a missing picture have none, and neither does the software renderer. The same item, with a plain colour, is the shadow under the picture at the top of an album, an artist, a playlist or a song.

A playlist is a band in the tint of its cover, which stands on the right. `station.frag` keeps the part of the artwork behind the text dark enough for a contrast of 4.5:1 with any picture.

### Lists of songs

One `SongColumns` object measures the list and gives the place of every column to the rows and to the names above them. The library form has a cover, title, artist, album, favorite, time and menu. The album form has a number, title and artist. The brief form puts the album or the artist under the title, for the few songs of an artist or a search. Under 760 px, the library form drops the album, and the album form moves the artist under the title. Under 520 px, beside an open panel, the library form does the same and leaves the favorite to the menu. Every second row carries a light band. Brief rows have none.

In an album, a song names its artists only when they are not those of the album.

The number beside a song is its place in the album or the playlist, whatever the order of the page. A library has no numbers.

`Provider::requestCount` asks how many items a library section holds, and the source answers with `counted(ticket, total)` if it can. A library page asks for it with its first rows and never waits for it. Without an answer, the page shows its total once the whole section is loaded.

### Order and search of a list

The names above the songs are buttons. The first click sorts the list, the second one reverses it, and the third one gives a playlist its own order back. The `#` above its numbers does that at once, from any order. A library has no order of its own, so its names only turn. An arrow shows the order in use. A name stays a plain label where a click would do nothing: on an album, and in a library that its source cannot sort that way.

Ctrl+F or the button in the toolbar opens a field that stays there while the list scrolls. Every word of the query has to be somewhere in the title, the version, the artist or the album, in any order, whatever the case and the accents. The first song found goes under the toolbar unless the top of the page shows already, and a short list leaves the page as high as before, so nothing jumps from one letter to the next. Escape closes the field and brings the whole list back where it was. An empty field closes with a click somewhere else.

Who does the work depends on who holds the list:

| List | Order | Search |
|---|---|---|
| A playlist, all the songs or the releases of an artist | `Catalog::arrange` | `Catalog::arrange` |
| A section of the library, which comes in pages | The source, when `canSort` says so | The source, when `canFind` says so |
| The demo | `Catalog::arrange` | `Catalog::arrange` |

`Catalog` keeps the list as its source gave it. `total` counts it, `count` counts the rows that the page shows, and an update of the list is sorted and searched again. In another order each row stays where it is and shows another song, so a playlist of 5,000 songs changes at once and creates no row. `Arrangement` compares names by the rules of the user's language, with numbers by their value and without the signs before the first letter. Songs that tie keep the order of the list, and those without a name or a time come last in both directions.

A library waits for a pause of 300 ms in the typing. Its rows stay until the answer arrives, and the arrow answers the click at once. When the source refuses, the arrow goes back to the order that the rows are in, which is also the one of the next visit. Return and Down lead from the field to the first song found. When they come before the answer, the keyboard waits in the field, because the rows on the page are not the ones that the user asked for. It follows once they are there, unless the user goes on typing or goes somewhere else.

A source may also sort playlists, with `canSort` for `Section::Detail`. Sillage then sorts the playlist by itself at once and asks the source for the same order. What the source answers takes the place of its own if it holds the same songs, because the source goes on with the playlist by itself and may put a few names elsewhere. What plays next is what the page shows either way. See [playing](#playing).

`Navigation` keeps the order, the search and the place of the page behind it in each history entry. The order of a list also comes back when the user opens it again, until the window closes.

### Several songs at once

`Selection` keeps which songs of the open list are picked, by their key and their place in the playlist, so two copies of one song are two songs. It holds names, not rows: the songs stay picked in another order, and a song that leaves the list, or that a search hides, is not picked any more. Another page starts without a selection.

A library comes in pages. Ctrl+A picks all of it at once, also what is not loaded, and `Selection` then keeps what the user leaves out. `SongPicks` loads the other pages when the user chooses what to do, and then does it. A second choice waits behind the first one, and each has the songs that were picked when it was made. Nothing is done with a part of the songs: a message says so when a page does not come, or when the selection ends before, as with another page of the window. Escape and **Clear selection** give up the wait without a message. Ctrl+A only works where the whole list shows, which an artist page and the overview of a search do not.

`SongRow` with `pickable` answers to Ctrl and Shift anywhere on the row, links and buttons included. A click without them plays, ends the selection, and is where the next range starts. The menu of a picked song is `SelectionMenu`, about all of them, and any other song keeps its own menu, which ends the selection too. Taking songs out of a playlist asks first, because their places cannot be given back.

The picked songs keep the order of the list, whatever the order of the clicks. Songs that cannot play stay out of the queue. A whole album or playlist goes to the source under its own name, so that it stays the origin of what plays. When the source cannot play the playlist in the order of the page, it gets every song of it instead. `Provider::enqueueSongs` takes several songs at once, right after the current entry or behind the others. A source that does not implement it gets them one by one.

Behind a picked song lies the accent of the theme. `Theme` makes that fill as strong as the text over it allows, on the hardest page that a cover can give: 4.8:1 at rest and 4.5:1 under the pointer.

### Songs dragged to a playlist

`SongDrag` takes the song under the pointer, or every picked one when it is one of them. It works in any list of `SongRow`, and only offers itself when the left column shows playlists and the source can edit them. The playlists that cannot be changed are dimmed, and so is the one that the song comes from. A playlist that the source has not described yet is asked for when the pointer reaches it.

The handler lies behind the page, whose clicks and links keep working, as for the [queue](#queue-reordering). The page does not scroll from the press on, or a quick hand could start both. Fingers on a touch screen never start a drag. The songs change nothing before the drop, so there is nothing to undo when Escape, another page or a drop elsewhere ends it.

### Playing

`play(item, shuffle, place)` in `PlayerCommands` starts something from its beginning, and `place` says what follows a song:

- `{page: true}` is the rest of the open album, through `Playback::play` with the song to start from.
- `{list, row}` is the rest of a list, such as the songs of the library or the top tracks of an artist, through `Playback::playSongs`. A queue gets at most 100 songs of a list.
- `{page: true, list, row}` is the open playlist, as the page shows it. In its own order, or in one that its source found, the source goes on with the playlist by itself from that song and stays its origin. In an order that only Sillage knows, the next 100 songs play one by one. A radio in the playlist plays alone.
- Without a place, the song plays alone, as from a search result. The source decides what comes after it. By default, Music Assistant 2.11 goes on with songs of its own choice, and always plays what Sillage adds before them.

After a search, the songs found play first, from the chosen one on. The list then goes on after the last of them. The main button of a playlist starts with the first song that the page shows, and shuffle always takes the whole playlist.

`Provider::playSongs` starts the first song at once. `Rest` names the playlist that follows the songs, the song to start it from and its order. A source that plays one thing at a time leaves the others out.

Music Assistant looks up every song before it answers, so its adapter sends them in parts of ten, the last ones first when they play next. `joining` holds what the user sent and that is not all there yet, in the order of the requests:

- A queue has two places, right after the current entry and behind the others. Two lists for the same place come one after the other. A long list behind the others does not hold up a song that plays next.
- Everything waits for a choice to start. A new choice, here or from another client, drops what was still to come, also the lists that wait behind another one. The first entry of the queue tells whether it is still the same one.
- Emptying the queue drops it too, and takes out the part that was on its way as soon as it is there. What the user adds afterwards waits until the server has told which entries leave, and stays. If the server refuses to tell, nothing leaves the queue.
- An output has a queue of its own, or the one of its group. What happens in a queue does not end a list of another one, and a list goes on when the user selects another output.

A part that the server receives while another client starts something still joins it. Before the first song plays, the server does not tell whose choice it is, so the whole list can join what another client starts in that moment.

Whatever plays can also be paused where it was started. `PlayerState.isCurrent` recognizes the current song, and the album, artist or playlist that it comes from, which `Timeline::origin` names. The main button of a page, the button of a card and a row then pause and resume instead of starting again. A source may know one thing under several keys, so `Media::aliases` carries the other keys of the current song and of its origin. `Timeline::ended` tells that the queue reached its end: its last song stays in the player, but the next click starts something again.

The demo has no source, so `DemoPlayer` keeps its queue and answers like one.

### Back to the song that plays

Ctrl+J shows the song in the player among the others, in the middle of what the toolbar and the player leave free. `placeOfPlaying` in `Navigation` chooses where:

1. The page that the music comes from, `originPage`. `Timeline::origin` names a playlist, an album or an artist. An origin of another kind only has a name. When the source does not tell, it is the page where the user started the song.
2. Else the open list if it holds the song. A result of the search of everything does not count, since nothing follows it.
3. Else the album of the song. It also stands in for a list that the song has left, once that list is open.

Without any of them, as for a radio station or a file without an album, the key does nothing and the menu has no line for it.

A source does not know what songs come from when it gets them one by one: those of the library, of the page of an artist, of a selection, or of a playlist in an order that only Sillage knows. `PlayerCommands.started` tells which ones the user starts, and `launches` keeps them with the page that listed them until the user starts something else, the window closes or the connection ends. The song in the player keeps its own page until the new ones play, so the name of that page does not go away meanwhile. A song started from a shelf of the home page or from a suggestion has no such page, even if the open page lists it too. An artist always opens on all of their tracks, because their page only shows a few.

`originName` names the page above the queue, in the side panel and in fullscreen, and a click there does what the key does.

An open list goes there without loading anything. A library that is not loaded as far as the song loads again up to it, in the order and with the search that it had when the song started. Only the last screen of the way moves, so 5,000 songs do not run past. A search stays when it shows the song, and ends otherwise. On a page that opens, the history entry carries `{playing: true}` instead of a place, and `TrackPage` finds the row once the list is there. The same goes for a list that its source still has to give again. `Catalog::locate` looks for every key of the song, and prefers the copy with the number of `Timeline::originPlace` when a playlist repeats a song. From fullscreen, the window gets its size back a little after the page shows, so the page keeps the song in its middle for one second, or until the user scrolls.

### Versions of a title

A source may give apart from a title what tells two recordings or two releases of one name apart, such as "Live" or "Deluxe Edition". `Media::version` carries it, and the interface writes it in a quieter ink:

- `TitleText` puts it after the title in lists, both queues, the players, suggestions and menus. The title comes first. Its version takes the room that is left, and shows only if it can be read there.
- Under a cover, it follows the year or the artists.
- The page of an album or a song gives it a line of its own below the name.

Tooltips and accessible names have both in full. `T.version` prepares the text: some sources write there that an album is a single or an EP, and these words are left out. Nothing is read from the title itself, so a source that writes "Live" in the title shows it as a part of the title.

`TitleText` places the version from widths only. While a text looks for its width, Qt changes `truncated` without a signal, and a binding that reads it at that moment keeps the wrong value.

### Line of artists

`MediaCredits` writes the artists of an entry in their order, then its album or its version. Names stay whole, and the one where the room ends is cut. A name after the first one is left out when neither 48 px nor the whole of it could show. Those that follow it go with it, and "…" takes the place of the comma after the last name that shows. The album and the version follow the same rule without dots. When an artist is left out, the tooltip of every name on the line lists them all.

The comma and the dots are part of the text of the name before them, because fonts bring them closer to some letters. A name is measured with its comma, so the next one does not move when dots replace it. The "·" before the album or the version is a text of its own, so that only the name is a link. It stands on the baseline of that name, which is lower when another script needs another font.

### Artist page

The page takes the shape of what its source knows. With `Media::wideArt`, the photo fills the top of the page, runs under the toolbar and dissolves into colours that `PageGlass` takes from it. `hero.frag` lays a veil behind the name, in the colour of the page, so that the text keeps a contrast of 5:1 on a white photo in the dark theme and on a black one in the light theme. Without a wide photo, the page starts like an album, with a round picture or with initials. A photo that cannot be read gives the same page.

Below, the latest release stands beside the songs. Albums, singles and EPs, compilations, similar artists and the biography follow. `Artist.js` sorts the releases by date. The types `single` and `ep` have their own shelf, and so has `compilation`. The type is the one that the source gives: a source that calls an EP an album gets it among the albums. A section without content is not created. **See all** opens a part of the artist, which is a history entry of its own.

The first answer to describe the artist decides between the photo and the round picture. The page waits up to 400 ms for it instead of changing under the reader. Songs marked `Media::popular` come first, and their section is then called **Top tracks**. Similar artists come from `Provider::requestSimilar`, which a source answers only when it can.

### Menus and dialogs

The window owns one menu for media and one for outputs, both made of `GlassMenu`. A page may add its own. The menu that is open tells the window, whose shortcuts then wait. Qt handles selection, activation, dismissal and the return of the focus. A choice that makes no sense for the media is not `offered` and leaves no line. One that is only unavailable for now is not `ready` and stays, dimmed. For the song in the player, the line that leads [back to it](#back-to-the-song-that-plays) names what opens, or the open list. Lines that have a key for that song show it. The media menu starts with the picture and the name of its subject. Its first enabled choice is current from the start, so Return works at once. It is highlighted only when the keyboard opened the menu.

`OutputsMenu` opens beside the button that asks for it, on the side of the window with enough room, and scrolls when the outputs need more. It lists this computer when the source can play there, then the outputs of the source. Playing without an output opens it beside the button of the player in use, and the choice of an output then starts what was asked for. Closing the list gives that up. While this computer connects, the choice of another output starts it there instead. Choosing this computer again retries a connection that failed. The list follows `Playback::devices`, so outputs come and go while it is open.

A dialog closes with Escape or a click outside. Only the certificate prompt needs an answer, and Escape refuses.

A click on the picture at the top of a page opens `CoverZoom` over the blurred window. The copy that the page has already loaded grows from its place, and a copy of up to 1536 px replaces it when it is ready. A click anywhere, Escape or Return brings it back. Without full motion it fades.

### Keyboard and mouse

Tab outlines a control, and Return or Space presses it. A click leaves no focus behind it. Controls take the focus from Tab only (`Qt.TabFocus`), and `ClickFocus` lies over the page to see every press first and let it through. A text field gives the focus back when the click is somewhere else, and what Tab had outlined loses its outline. The page has the focus when nothing else does, so its keys work in a new window and once a panel has closed. A menu, a dialog, the large picture and the fullscreen player return the focus to where it was, with its outline only when the keyboard closed them. Qt gives it back once they have faded out, and before Qt 6.9 only if nothing else took it meanwhile, so `ClickFocus` leaves it alone while they are over the page (`covered`). Qt also leaves the focus to an item that is hidden, whose keys would still press it. `ClickFocus` then gives it to the song around that item, or else to the page. Tab and Shift+Tab continue from the outermost hidden container. A temporarily hidden control, such as a lyrics button between songs, can regain focus when it returns. A click, a move to another control or scrolling its own view cancels that return. Scrolling another view leaves it intact.

What has the keyboard is always in sight. Each view that scrolls holds a `FocusReveal`, which moves it when the item that gets the focus is cut or lies under the toolbar or the player. The view then shows the whole card, row or section around that item, as far as there is room. Nothing out of sight may get the focus by itself. The rows that a view keeps for later are disabled, and `displayMarginBeginning` makes the row before the first visible one exist, or Shift+Tab would skip it. Qt goes through items in the order of their creation, which a scroll upsets, so `TabOrder` puts the rows of each view back in order before each press of Tab. Qt also makes the rows after the visible ones little by little, and they lie at the start of the view until they are complete, so `TabOrder` completes them before Tab or an arrow looks for the next one. When a row that had the keyboard leaves its list, as a song that is removed from the queue does, the one that takes its place has it next, unless the user has scrolled away. `FocusReveal` follows that row through the changes of the model for this, also behind a menu or a dialog. Qt gives the focus back to an item, not to a song, and that item may be gone or show another song by then. Qt also gives the focus to the current row of a view, without an outline, so the lists of songs and covers have none.

The arrows go to the closest song or card in their direction. `ArrowKeys` finds it by its place, whatever view holds it, and stays in the same part of the window: navigation, the page or the panel. It passes over what a list hides, unless the keyboard is in that list. When nothing there has the keyboard, Down starts with the first row that shows and Up with the last one. Tab also stops at the links and the buttons of a row, but only once in the playlists of navigation. In the lyrics, a mark shows the sung line as soon as Tab reaches the list, and Up and Down start from there.

Space plays or pauses unless a text field or an outlined control needs it, which `keysTaken` in `Main.qml` tells. A slider only takes the arrows. Return and Space count once however long they stay down. Qt would press a button again with every repeat, so `HeldKeys` keeps the repeats away from the whole window. A text field still repeats its spaces. Ctrl+K leads to the search of everything and Ctrl+F to the one of the open list, or to the first one on a page without a list. Ctrl+A picks the whole list, and Ctrl+Space or Shift+Space the outlined song, as a click with these keys does. Escape closes the suggestions, else it ends the selection, else it closes the search of the list, else the column on the right. The side buttons of a mouse go back and forward.

A screen reader gets the name of each control, whether a choice is on, and the note beside it. Once a reader has started, Qt gives a button the state of its own `checkable` and `checked` and drops the one of `Accessible`. `Toggle` and the other choices therefore set these two, and bind `checked` to the stored value again after each click, because a click changes it. `SettingRow` is a group with its name and its note.

A finger on a touch screen does what a click does, and scrolls. It has no buttons, and Qt then gives a tap to handlers of any button. Those of the right click and of the side buttons therefore name the devices that they answer to. The menu of a song opens from its **…** button.

`PlayerKeys` holds the keys that act on what plays, in the window, in fullscreen and beside a large cover: M silences the output and gives it its level back, Ctrl+S shuffles, Ctrl+R turns the repeat, and Ctrl+J leads [back to the song](#back-to-the-song-that-plays). They wait behind a menu or a dialog. The first three also wait while a text field has the keyboard, and do nothing for a source or an output that cannot do it. In fullscreen, they bring the controls back to show what they changed.

`VolumeState` keeps the level that was asked for and the one that comes back after a silence, for both volume controls and the key. The control shows what was asked for until the source has had one second to answer, or until another output plays. The level that comes back is the last one that stayed, for each output, whoever changed it. The steps of a wheel on its way to silence are not among them. The wheel over the volume changes it by 5% per notch. Fingers on a touchpad scroll further, so each of their steps is 2%. A command leaves at most every 100 ms.

### Settings and first launch

The settings have four tabs: the look, the layout, the source and the services. `SettingsState` keeps the tab for the whole window, so any page can open one, and a history entry remembers its own. A tab is created when it opens. The first one is the look. When the connection is lost, the window goes to the tab of the source.

Choices that change the window are drawn. `WindowSketch` paints the window from what a choice changes, with the accent and the reflection of the theme, and the covers of the demo. A player has a shape and a place, which one choice sets together.

`System::overrides` names the values that the user replaced in the interface. A field of **Font and colors** shows the value in use, and offers to go back to the theme only when it is replaced. A value that cannot be used is kept, reported below the fields and ignored.

The source brings the rows of its own tab with `Identity::settings`. With `Identity::login`, it also brings the form of its first connection. The welcome page shows that form when `ProviderSession::configured()` is false, which means that the source does not know where to connect. It stays until the first connection succeeds, so a refused token does not take the form away. Nothing can play before that, so a floating player is not shown.

### Side panel

The queue and the lyrics share one column on the right, below the song that plays. A window wider than 1120 px keeps it beside the page. In a smaller one it floats inside the page, within its rim and clear of the player. The page gives it the room, so lists, covers and headers end before it. A click on the cover of the song pauses it, and its title opens its page. Tempo and key follow the name in the queue, on one line that is absent when the source has not analysed the song. The switch that ends the playback after the current track stands beside the title of the queue. It keeps clear of the place that the button of the queue leaves when the column opens, so a second click there changes nothing.

The name of what the music comes from stands above the upcoming songs, with the place of the song in its playlist, and leads [back to the song](#back-to-the-song-that-plays). Without a name, the songs take its place. They are rows of `SongRow` without their album. Under the pointer the handle takes the place of the time, and a badge on the cover removes the song.

The sung line is a fifth larger than the others, which stay where they are: at rest a line already breaks at the words where it breaks once sung, so its height never changes. While the list follows the song, the sung line stays in the middle and the lines near both ends fade out before the edge cuts them. As soon as the pointer is over the list, or after a scroll, every whole line is readable. Lyrics without timings use the full width and never fade. The timing of the lyrics is moved below the list, by a quarter of a second at a time.

### Fullscreen player

`Main.qml` keeps the navigation tree alive, saves focus and window visibility and loads `ImmersivePlayer` only while the scene is visible. The same transport, progress, volume, outputs, media actions, queue and lyrics components serve both players. The fullscreen view changes which lyrics and analysis consumers are active. Selecting an artist or album navigates in the existing window. The scene is dark in every theme, so `T.immersive` switches the shared colour tokens to white ink while it is open. Menus and popups follow. `ImmersiveQueue` shows `Playback::entries`. It keeps the current entry at the same height while tracks advance, and does not move under a moving pointer or the keyboard cursor. Entries before the current one stay above the visible part until a scroll opens them.

The queue view asks for optional data only while it shows it. `listQueue` widens the listed part while the user scrolls and gives it back afterwards. `measureQueue` asks for the playing time of unlisted entries, and `numberQueue` for the place of each entry in its playlist. Clearing the queue depends on `Feature::QueueClearing`, and stopping after the current track on `Output::stopsAfterCurrent`. Each control disappears when the source or the output does not support it.

`ImmersiveArtwork` holds at most two covers during a transition. The copy that lists already loaded shows at once. `Provider::artwork(art, edge)` then names a copy for the size on the screen, which replaces the first when it is ready. If it never arrives, the first stays. The first copy is decoded at 512 pixels when a larger one exists. Other decode requests are limited to 1536 × 1536 pixels. `soften.frag` averages the first copy once into a 128 × 128 half-float texture, where saturated areas weigh more than neutral ones. `immersive.frag` folds that texture into the moving scene, lifts muted hues and caps the luminance behind white text. At the trailing edge it increases the mip bias of the sharp image, then blends into the soft copy. When the artwork stands alone, a narrow hem along the sides that do not reach the screen stretches outwards without end. The sampled position never jumps, so there is no seam. The blur grows with the distance and waves bend the colours until the moving scene takes over. Near a free corner the soft copy also spreads along the edge, so that a hard graphic shape there dissolves instead of growing into a bubble. A second copy of 192 × 192 with a lighter blur supplies the glass of the playback card. The shader bends it along the rim, lights the edge and casts the shadow, so no pass reads the screen back. With blur off, the image has no mip chain, the soft texture shrinks to a palette of 4 × 4 averages and the card uses a dense fill. A software renderer or shader error selects a gradient feather. The ambient phase is independent of audio and lyrics. A future signal-driven effect can be composed alongside the artwork without driving that phase or changing the playback clock.

When the lyrics are on and the song has none, the scene shows the artwork alone. The button of the lyrics is then dimmed and its tooltip gives the reason. A press answers with the same words in a message, asks the source again after a failure, and leaves the lyrics on for the next song.

The lyrics list follows `LyricsEngine::current` and `currentLast`. Only active lines with word tags schedule a wake-up at the next supplied word start. Each wake-up reads `timeMs()` again to include pauses, seeks and timing offsets. The delegate escapes the supplied words before adding local highlighting. Other lines use plain text. Under the pointer a line brightens without a background, until the pointer rests and hides. See the [recordings and measurements](immersive.md).

### Music Assistant and Sendspin

The WebSocket session connects to `/ws`, checks that the advertised schema range includes 65, and sends `auth` with `args.token`. Events arrive after authentication. Commands carry unique IDs and partial results are assembled before delivery. Reconnect delays grow from 1 to 30 seconds. Incompatible schemas and rejected credentials stop reconnect attempts. Interrupted commands are dropped. After reconnect, Sillage requests fresh catalog and output data.

The adapter requests library pages of 60 items, uses album, artist, and playlist track endpoints for detail views, and aggregates four search categories. See [library orders and searches](#library-orders-and-searches). Artwork uses the server image proxy or a directly accessible URL. Playback resolves the active queue for the selected output. It asks for up to 30 earlier entries and 100 upcoming ones around the current track. Queue revisions discard stale responses. Timing events update the position estimate without fetching the queue again. The provider uses player commands for transport and queue commands for shuffle, repeat, and jumping to a queue occurrence.

#### Library orders and searches

`library_items` sorts the songs by `sort_name`, which leaves the article out, by artist or by duration, and never by album. The adapter reads the schema of the server: from 133 on, which is 2.11.0, an order is a `sort_field` and a `sort_direction`. Before, one `order_by` names both.

The `search` of `library_items` looks for one text as it is, in the names or in the names of the artists. The adapter sends the whole query first, for up to 200 items. If the query has several words and the answer is shorter than that, it looks for the two longest ones too and keeps what holds every word, so "daft one more" finds the song. The server takes " - " for a sign between an artist and a title, so it becomes a space. The server puts what it finds in the names before what it finds in the artists, so the adapter sorts the answer again.

Since 2.11, `music/playlists/playlist_tracks` and `player_queues/play_media` take the same order for a playlist. The server then plays it from `start_item`, sorted like the page, and keeps it as the origin of the queue. After a search, the songs found join the queue in parts of ten, then the playlist joins it with the song after the last one found as `start_item`. Before 2.11 the adapter offers no order for `Section::Detail`, and the songs of a sorted playlist play one by one.

#### Complete artists and albums

In Music Assistant 2.11, `music/artists/artist_albums` and `artist_tracks` list only what the library holds when they get a library artist. The page of an artist therefore also asks each music service that has the artist, four at most, and merges the answers. An item of the library stays itself, with its favorite, and takes from the service what it lacks. Songs are the same when they share an address or an ISRC. Releases are the same when they share an address, or a title that no version, year or type contradicts. Of two editions at a service, the one with explicit words stays. The order of the songs is the one of `music/artists/top_tracks`, followed by the other songs of the library. The server limits what it reads from a service: 100 releases and the first ten top songs at Apple Music, which has more.

An album of the library keeps the order of the service and its own favorites. Some library items know their album or their artist only by a name, because the service left out the identifier. The server then has no picture, no year and only the songs of the library. `standsForName` recognizes these names, and `albumPlace` finds the album in the web addresses of its songs. The page then shows the whole album. Play, queue and playlist actions use the service's album too, starting from the same song. In lists, such an album borrows the picture of its first song.

`assemble` shows a page after 1.5 s with the answers it has, and once more when the last one arrives. A failed service leaves the others in place. The page fails only when all of them do.

Media credits carry provider-scoped keys and labels. Shared QML components open these keys through Navigation and use one window-owned Qt Quick Controls menu. Hover actions reserve their layout space and leave hit testing and tab order while hidden.

The adapter uses identifiers from catalog and queue responses. It checks incomplete current-track details on track changes and other missing relationships on demand from the menu. A single queue serializes lookups, coalesces requests for the same key and clears pending work on disconnect. The playback layer caches resolved details by opaque key and retains the browse ticket for each catalog request.

Favorite and dislike are independent provider capabilities. The adapter checks write scopes and reconciles mutations from library events and authoritative reads. Removing a favorite resolves the stable library item first. Queue removal carries the output, active queue, and occurrence IDs. The adapter revalidates the route and checks the playback boundary before sending the occurrence ID to Music Assistant.

Music Assistant moves an entry by a relative number of places, and silently ignores a shift that leads out of the queue. Before a move, the adapter confirms the route, reads the entries around it, checks both neighbours and the playback boundary, and computes the shift from this fresh order. It then reads the entries again and reports success only if the entry is there. [Commands and limits](validation.md#queue-reordering-issue-36).

Tempo and key come from the `audio_metadata` of `music/item_by_uri`, which Music Assistant 2.10.16 fills from stored analysis as `{"bpm": 120.0, "musical_key": "E minor"}` or sends as null. The envelope comes from `audio_analysis/wave_form`, which needs a provider item ID and provider instance, never a library ID. The adapter tries at most three provider mappings, available local files first, and moves on when one returns null, an invalid envelope or a rejection. Rejections from every mapping are a failure, a null answer means not analyzed. Concurrent lyrics, analysis and envelope requests for the same track share one `music/item_by_uri` request. Reads pending at disconnection fail instead of waiting. A rejected envelope command is not reported as an error, so older servers simply keep the standard bar.

The track page lists the editions behind a track from its `provider_mappings`, as `Media::sources`. Each one has a provider name, the `audio_format` content type and its availability. Sample rate and bit depth are kept for lossless formats only, because Music Assistant fills them with defaults for lossy ones, and the bit rate for lossy formats. Editions are ordered available first, then lossless, then by quality. Known provider domains get their product name and other domains a readable form of the domain.

Home shelves come from `music/recommendations`, which lists recommendation folders from every provider with recommendation support. Sillage skips folders with `enabled_by_default` set to false, the same default as the official client, unless the account turned them on there. These choices arrive with the sign-in answer, in `user.preferences["discover.rows"]`, as lists of folder URIs. Rows turned on by hand come first and rows turned off are skipped. Sillage does not follow the order kept by the official client. This is only the starting content of the page, which Sillage will let its users arrange. The shelf ID is `provider/item_id`. A folder that already carries items is shown without another request. Otherwise its items come from `music/recommendations/items` with the provider instance and folder ID. `providers`, read once per session, supplies the provider name shown as the origin. Without the `providers.read` scope the origin stays empty. Tracks and radios are playable without a detail page. Dynamic playlists and dynamic radios, the two forms of personalized stations, become `station`. Albums, artists and playlists open their detail pages. Podcasts, audiobooks, genres, folders and unknown types are dropped until Sillage can render them. An item whose `is_playable` or `available` is false is kept only when it can still be opened. See the [validation notes](validation.md#home-page-sections-issue-28).

Lyrics come from `music/item_by_uri`, whose metadata carries `lyrics` and `lrc_lyrics`. Without either, the adapter sends `metadata/get_track_lyrics`, which asks the track's provider and the server's enabled lyrics providers. That command can wait for a rate-limited provider. Sillage gives up after 30 s, as for other commands, but keeps the session open. A rejection or timeout means no lyrics. `media_item_updated` emits `lyricsChanged`.

The audio endpoint is independent of the control WebSocket. Sillage runs sendspin-cli 1.0.1 in the foreground with a private state directory, a temporary control socket and an empty configuration. It reads version 1 of `status-kv` until connected and paired, then matches `client_id` against available standalone Sendspin routes. A route is the player's only output protocol id. Since Music Assistant 2.11 a native output is named `native`, so the client id comes from the player's `protocols` entry with the `native` role instead. Grouped and multi-protocol outputs require explicit selection. Display names and logs never identify the device. A pending playback request expires after 35 seconds. Disconnecting, switching outputs or exiting stops the child. Linux also kills the child if the parent dies unexpectedly.

The Music Assistant adapter checks `volume_set`, volume control and level, and the player's `pause` feature. MPRIS reports the queue state and disables Pause when unsupported. Its play/pause command follows the interface toggle, which stops such an output and resumes at the saved position. Music Assistant can implement the UI transport toggle as stop followed by resume. See the [native client comparison](validation.md#local-audio-decision).

A token stays in memory for reconnects. When saving is requested, Sillage passes it to `secret-tool` over standard input after authentication. QSettings stores the server address and output preference. Changing the address leaves the previous server's keyring entry in place. The settings UI can request removal for the current address.

Playlist rights combine the account's scopes, `is_editable`, `is_dynamic`, the owner that 2.11 reports in `access`, and the `playlist_tracks_edit` feature of the playlist's provider. Adding and removing tracks run as server tasks. Their end arrives through `tasks_updated`, with `tasks/get` as a check right after the request and then once a minute. The server may report an addition for a track that it skipped, so the adapter compares the number of rows before and after. Before a removal, it reads the playlist again with `force_refresh` and compares the position and the URI. Before renaming or deleting, it reads the playlist again and compares its origin, since a library ID may be reused. See [limits](validation.md#playlist-editing-issue-35).

## Provider contract and migration

The executable selects one source at startup in `defaultSource()`. Its stable ID and display name identify the integration. A media key identifies an item within that source. An output ID selects a playback destination. Switching destinations leaves the source and its catalog intact.

1. Implement `Provider` and supply a `ProviderSession` with the same lifetime. The application owns the provider and destroys the QML engine before the interface and provider. The session publishes connection changes and typed failures. Call `restore()` after the UI subscribes. An offline source can still expose settings or a prompt through the optional URLs in `Identity`. If it needs an address or an account, override `configured()` and give a `login` page, which the first launch shows alone.
2. Declare the supported features for the lifetime of the source. Catalog browsing covers the library sections and details. Search is independent. Basic playback includes transport controls. Queue, removal of one entry or of all upcoming ones, reordering, seeking, volume, shuffle, repeat and lyrics are optional. QML reads capabilities through `Playback.supports()`, and C++ checks commands from both QML and MPRIS.
3. Translate `Section` and `Action` in the adapter. Override `searchScope()` if search returns fewer kinds or caps them. Return typed media with the original request ticket or emit `browseFailed(ticket)` on rejection. For `Section::Detail`, `more` announces a second answer to the same ticket with the whole list. For an artist, the rows are songs and albums, with `Media::albumType` and a date where the source knows them. Supply stable related-entity keys when available. `Media::art` is sized for lists. Override `artwork(art, edge)` if the source can serve the same picture for a larger display, and return other addresses unchanged. Emit `queued()` after `timeline()` with the entries around the current one. `Playback` compares their index with `Timeline::index` to tell earlier, current and upcoming entries apart. It advances through known entries at once, and waits for the next list when another queue replaces them. A source may list only upcoming entries. Report those that the list leaves out with `unlisted()`. `Timeline::origin` names the playlist, album or artist that the current entry was played from, if the source knows it, with its other keys in `Media::aliases`. `Timeline::ended` tells that nothing is left to play. Override `playSongs()` if the source can queue songs that no album or playlist holds together, and the rest of a playlist after them. Otherwise only the first one plays. Give the rows of a playlist their `Media::number`, so that they keep it in another order. Override `canSort()` for the orders that the source can give to its songs or to a playlist, and `canFind()` for the sections of the library that it can search with `browse()`. Without them, Sillage sorts and searches playlists by itself, and the library offers neither. Preserve the legacy queue jump index for adapters that need it. Provide stable output, queue, and entry IDs for removable queue occurrences. Report `Timeline` in seconds. The position may carry a fraction. Keep media keys opaque. `Playback` converts results to QML values and `Navigation` ignores stale tickets.
4. With `Feature::Lyrics`, implement `requestLyrics(ticket, key)` and answer with `lyricsFound(ticket, lyrics)`, using empty lyrics when the track has none, or `lyricsFailed(ticket)` when the request fails. Build the value with `LyricsFormat`, set its source name and never invent word timings. Emit `lyricsChanged(key)` when the source learns new lyrics for a track.
5. With `Feature::Analysis` or `Feature::Waveform`, implement `requestAnalysis(ticket, key)` or `requestWaveform(ticket, key)`. Answer with `analysisFound` or `waveformFound`, using an empty value when the item was not analyzed, or with the matching failure signal. Validate values with `AnalysisFormat`, set the source name, and never compute, estimate or invent analysis in the adapter.
6. With `Feature::Discovery`, implement `requestShelves(ticket)` and answer with `shelves(ticket, list)`, then `requestShelf(ticket, id)` and answer with `shelfItems(ticket, items)`. Either may end with `shelvesFailed(ticket)`. Shelf IDs must stay stable while the content behind them is the same. Set `origin` when the content comes from a service other than the source itself, set `more` only for a library section with the same content, and mark items with `playable` or `browsable` when their kind alone would suggest the wrong action. Drop kinds that Sillage cannot render instead of mapping them to a different kind. Without this feature, the home page shows only the library shelves. A source with discovery but without catalog browsing opens on the home page with its own shelves, and its items have no detail pages.
7. A source with implicit playback can omit both output features. For selectable outputs, publish devices and emit `outputRequested` for the preferred ID. For managed local audio, the session starts and stops the process, reports startup and resolves the local identity to an output ID. Playback holds the latest request while waiting. The adapter owns protocol IDs and queue routing.
8. Link a new adapter at the composition point. The `core` target has no WebSocket or Music Assistant dependency. See `tests/provider.cpp` for a source that uses the same QML and playback code without provider settings or selectable outputs.

### Listening history (planned)

This is a design decision from 19 December 2026. Nothing below is implemented yet. Today **Previous tracks** lists the entries placed before the current one in the queue, heard or not. It should list what was heard, the latest first.

The rule also holds for other features: let the source do what it already does, declare it as an optional capability, and fill the gaps in Sillage.

1. A source that keeps a history declares it, and Sillage shows that history. It also covers what was played while Sillage was closed, and nothing is written locally.
2. Without one, Sillage remembers what it observes for as long as it runs. Keeping that after a restart belongs to [issue #29](https://github.com/Leto50/sillage/issues/29), with a way to clear it.
3. In both cases, what Sillage observed during the session completes the list: the artist, the duration, or a track that was heard for a while and then skipped.

What each server offers, read in its code or API description on that day. Check again before writing an adapter.

| Source | What it keeps | Limits |
| --- | --- | --- |
| Music Assistant | Every completed play of a user, in order, through [`statistics/play_history`](https://github.com/music-assistant/server/blob/2.11.0/music_assistant/controllers/statistics/history.py) | Since 2.11.0. A track skipped before [90 %](https://github.com/music-assistant/server/blob/2.11.0/music_assistant/controllers/player_queues/playback_tracker.py) is absent. Answers hold a name and an image, without artist, duration or time. Plays on every output are mixed. |
| Navidrome | Every play with its time, through `/scrobble` of its [native API](https://github.com/navidrome/navidrome/blob/v0.64.0/server/nativeapi/native_api.go) | Since 0.64.0, and the administrator can turn recording off. Answers hold a track ID and a time only. This is not the Subsonic API. |
| Other OpenSubsonic servers | Recent albums through [`getAlbumList2`](https://opensubsonic.github.io/docs/endpoints/getalbumlist2/), and a last played date on a song | No list of recent songs. |
| Jellyfin | The last played date and the play count of each item, sortable by `DatePlayed` in its [API](https://api.jellyfin.org/openapi/jellyfin-openapi-stable.json) | One entry per item, so repeated plays do not show. |

Open question: whether the list covers every output of the user, or only the selected one.

Existing installations retain their QSettings keys, keyring lookup, certificate decisions and audio configuration. No data migration is required. The Music Assistant settings and certificate prompt load only when selected by the adapter.

Protocol references for the initial adapter include the [Music Assistant contributor API guide](https://contributors.music-assistant.io/api/), the [official client](https://github.com/music-assistant/client), and the [2.10.16 server controllers](https://github.com/music-assistant/server/tree/2.10.16/music_assistant/controllers).
