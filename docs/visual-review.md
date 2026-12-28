# Sillage visual review · [#10](https://github.com/Leto50/sillage/issues/10)

The inventory uses [main at baa15e5](https://github.com/Leto50/sillage/tree/baa15e5/ui) as the baseline. The fullscreen renderer, its interactions and its geometry are the reference. See the [matched captures](#5-component-pass-and-matched-captures), [column styles](#6-column-styles-and-home), [the home page](#8-home-page-and-shared-cards), [the columns](#9-columns-and-navigation), [the other screens](#10-the-other-screens), [the place of each control](#11-one-place-for-each-control) and [the fixed player](#12-fixed-player-and-whole-names) for the implemented result.

The final captures and the recording were taken again on 25 December 2026, with everything described here. Sections 1 to 11 keep the text of their time, so a later section can replace a decision of an earlier one.

## 1. Inventory

Each row names the visible elements first and the QML files that own them second. File names omit the `.qml` extension. Shared components are listed once and can occur on several screens.

| Area | Elements and states | Owners |
| --- | --- | --- |
| Window | Glass surface, colour palette, page transition, navigation and panel reveal, resize handle, transient notice, focus restoration | Main, Notice, PageGlass |
| Sidebar | Search, home, library groups, active destination, playlist creation, playlist artwork and names, settings, product identity, connection status | Main, SearchBox |
| Toolbars | Sidebar toggle, history, refresh, output, queue, lyrics, panel title, close | Main |
| Home | Page title, shelf heading, subtitle and origin, arrows, see all, rows, grids, lists, opening, empty, incomplete and retry states | HomePage, HomeShelf |
| Library | Category heading, create playlist, media tile, artist portrait, missing image, title, linked credits, play, overflow | LibraryGrid, AlbumCard, Cover |
| Collections | Album, artist and playlist identity, type, year, track count, read-only status, play, shuffle, menu, album rail, numbered tracks | TrackPage, Track |
| Song | Release, credits, actions, artists, albums, tempo, key, Camelot, waveform, providers, quality and unavailable sources | TrackDetail, SectionCard, MusicalFacts, WaveformBars |
| Contributors | Portrait or initials, name, roles, credit groups, attribution, loading, failure, retry | PersonRow, SongCredits |
| Search | Draft field, selector, current suggestion, results link, query, categories, closest match, grouped results, counts, limits, refresh and errors | SearchBox, SearchSuggestions, SearchHeader, SearchOverview, TopMatch |
| Media interactions | Title and credit links, play, favorite, dislike, enqueue, duration, menu, keyboard and pointer targets | MediaLink, MediaCredits, MediaActions, MediaContext, MediaMenu |
| Playlists | Chooser, filter, matches, create, rename, delete, confirm, cancel, busy and failure states | PlaylistDialog, PlaylistDialogs |
| Player | Floating and fixed surfaces, thumbnail, title, credits, waiting state, transport, progress, timestamps, waveform, volume, mute, output, modes, fullscreen entry | Dock, Transport, PlaybackProgress, Scrub, VolumeControl |
| Queue | Current entry, analysis, source, position, previous and upcoming entries, durations, remove, clear, drag, insertion, keyboard moves, empty state | QueuePanel, QueueHead, QueueFold, ClearQueue, QueueMover, QueueSlide, Track |
| Lyrics | Track caption, timing controls, timed and plain lines, word highlighting, secondary voices, instrumental gaps, cursor, follow, retry and attribution | LyricsPanel, LyricLine |
| Outputs | Local device, remote devices, current, connecting, unavailable, no devices, audio settings | OutputList, Main |
| Settings | Welcome, output, style, progress, position, density, theme, swatches, typography, colours, artwork, blur, motion, diagnostics, defaults and credits | Preferences, SettingChoice, Field |
| Integrations | Server, credentials, trust, certificate comparison, local audio, presence controls, presets, templates, preview, status and reset | MusicAssistantSettings, CertificatePrompt, DiscordSettings |
| Fullscreen | Artwork, dissolve, focus veil, fallback, resting and expanded card, output popup, mode group, time, stop after current, exit, idle, queue and lyrics | ImmersivePlayer, ImmersiveArtwork, ImmersiveCard, ImmersiveQueue, TimeLeft |
| Shared presentation | Text, icon and text buttons, focus, tooltips, scroll thumb, wheel and keyboard movement | LabelText, ActionButton, GlassButton, TooltipGlass, ThemeScrollBar, WheelScroll |

**Non-visual owners.** `T.qml` resolves the theme. `Navigation.qml`, `PlaylistStore.qml`, `SearchStore.qml` and `ThemeScrollAnchor.qml` supply state and restoration. `Demo.js`, `Search.js` and `qmldir` supply data, search helpers and registration. None receives a visual style. The [architecture guide](architecture.md#v1-implementation) lists the files of the implementation.

## 2. What fullscreen actually defines

[The token source](../ui/T.qml) has one shared set of names. The `immersive` flag changes selected values. The same role must remain legible on a user theme. Keep the flag scoped to fullscreen.

| Role | Actual token and fullscreen value | Use outside fullscreen |
| --- | --- | --- |
| Primary and secondary text | `T.text` white, `T.dim` white at 72% | Use the resolved theme values. Avoid multiplying the dim colour by another 72%. |
| Selected control | `T.mark` uses `theme.litAccent` | Use `T.mark` for a toggled icon, heart or current mode. Preserve its state in the accessible label. |
| Interactive colour | `T.accent` white, `T.ink` #111216 | Use this pair for filled primary actions. Keep the accent distinct from the selected-state role. |
| Opaque surface and light overlay | `T.surface` #1d1e22, `T.shade` dark at 24% | Use a readable surface for menus and controls over sharp detail. Resolve the local theme first. |
| Hover, border, groove | `T.hover` and `T.line` white at 10%, `T.groove` white at 28% | `T.hover` is the ink of the text at 10% everywhere. Hover, divider and unplayed range have separate roles even where values coincide. |
| Focus, disabled, destructive | `T.focusRing` white, `T.muted` 0.45, `T.danger` #ff7a70 | Preserve visible focus, disabled semantics and explicit destructive wording. Check contrast on light themes. |
| Type | `T.family`, `T.small` 12, `T.body` 14, `T.heading` 22, `T.title` 38 | These are shared sizes. The card and queue derive intermediate sizes as described below. |
| Density | Standard / compact values for `T.gap` 9 / 6, `T.pad` 18 / 12, `T.margin` 36 / 24, `T.row` 39 / 33, `T.track` 61 / 55, `T.icon` 18 / 16 | Use for rhythm and targets. Preserve current positions during component review. |
| Shape and lines | `T.radius` 10, `T.pill` 100, `T.border` 1, `T.sliderWidth` 4 | Choose the shape by role. A compact group and a single round button use different radii. |
| Motion | `T.fast` 100 / 155 / 225 ms by speed, zero when off. `T.slow` rounded 1.6 × fast only in full motion. `T.curve` OutCubic. | Hover and feedback use fast. Movement uses slow. `T.pressScale` 0.94 and `T.coverScale` 0.98 become 1 outside full motion. |

**Local recipes.** These expressions exist in the reference implementation. They have no separate named token in `T.qml`.

| Source | Exact reference | Scope |
| --- | --- | --- |
| [ImmersiveCard](../ui/ImmersiveCard.qml) | Title `T.body + 4`, DemiBold. Credits `T.body`. Radius `2 × T.radius`. Title opacity 0.4 → 1 over `T.slow || T.fast`. | Current media identity. Fallback card fill uses local dark alpha 0.9 over artwork or 0.3 otherwise, with a 16% white edge. |
| [ImmersivePlayer](../ui/ImmersivePlayer.qml) | Mode group radius `1.6 × T.radius`, controls `T.mark` or `T.dim`. Time and exit use `T.pill`. | Use the state language. Keep the 3.5 s idle delay, hidden cursor and resting card specific to fullscreen. |
| [GlassButton](../ui/GlassButton.qml) | `T.pill`, `2 × T.border` focus ring, `T.hover` over glass or, through `T.veiled`, over a fill. | Single icon over artwork. The button alone does not render refraction. [CoverButton](../ui/CoverButton.qml) does over a cover. |
| [Track](../ui/Track.qml) and [ImmersiveQueue](../ui/ImmersiveQueue.qml) | Current title `T.body + 8`, next `T.body + 3`, both DemiBold. Cover starts at `T.track − T.gap` and grows by `1.5 × T.gap`. | Emphasis of current versus upcoming. Growth and distance fading depend on available space and browsing state. |
| [ImmersiveLyrics](../ui/ImmersiveLyrics.qml) and [ImmersiveLine](../ui/ImmersiveLine.qml) | Fullscreen size bounded by `T.heading` and 74 px. Secondary size 70%. Resting scale 0.91, hovered 0.94, sung 1. Focus marker `3 × T.border`. | Timed lyrics only. Word highlighting needs supplied word boundaries. |
| [ImmersiveArtwork](../ui/ImmersiveArtwork.qml), [soften](../shaders/soften.frag), [immersive](../shaders/immersive.frag) | Sharp artwork, soft palette, frosted copy, focus veil, directional dissolve and separately positioned glass panes. Track change uses InOutSine over `2 × T.slow` or `T.fast`. | Renderer and behaviour, not colour tokens. Use only where artwork supplies the background. Keep the continuous phase and focus veil specific to the scene. |

## 3. Apply the reference by element

**Shared** means the baseline already uses the component or role. **Adopt** identifies the proposed transfer. **Retain** identifies a browsing-specific need with no direct fullscreen equivalent. Each decision applies to the element in its existing position.

These tables are the plan drawn up before the mockups, with the component names of the baseline. Where the result differs, sections 7 to 10 prevail.

### Window, navigation and controls

| Element | Decision and exact mapping | Reference or boundary |
| --- | --- | --- |
| Window, sidebar, page and top fade | Retain `T.bg` and `T.topShade`. The columns and the window around the page take their colours from `Theme::columnColors`. | Fullscreen has no sidebar or page frame. |
| Page artwork and missing artwork | Start at phase zero of the fullscreen atmosphere. Use a 32 × 32 palette of the cover of the page, or of the song in the player, and derive the fallback from the theme accent, reflection and background. | Keep captions readable while artwork is missing. Motion requires an explicit choice. |
| Sidebar toggle, back, forward, refresh, close and expand | Adopt GlassButton on artwork, with `T.pill`, `T.icon`, `T.text`, `T.hover`, `2 × T.border` and `T.focusRing`. | Use the exit control as reference. On flat surfaces use ActionButton and `T.muted` when unavailable. |
| Queue, lyrics and outputs in both toolbars | Adopt mode switch colours `T.dim` → `T.mark`. Use the same audio-lines, microphone and device glyphs at `T.icon`. | Show the open mode consistently. An active output device and an open output picker are different states. |
| Home, library destinations and settings | Light the current row with `T.glassAccent`. Adopt the switcher's `T.mark` for its glyph and `T.text` for its label. In the light theme, fill the row with the accent under `T.glassInk`. Use a trace of `T.text` for pointer feedback. | Keep a persistent selection and a separate keyboard ring. |
| Group labels, product name and connection state | Use `T.small`, `T.semibold` and `T.dim` for labels, so that they stay below the entries they introduce. The name uses `T.body + 1`. Use `T.small` and `T.dim` for status. | Keep the product icon unchanged. |
| Sidebar playlists, new playlist and resize handle | Shared Cover and `T.body` text, aligned with the glyphs and labels of the destinations, with the same selection. Adopt `T.dim` for plus. Retain `T.line` and `T.focusRing` for the handle. | Keep current drag limits and tooltip on truncation. |
| Panel surface, title, reveal and page entry | Share ColumnSurface with the sidebar. Retain `T.heading`. Adopt the mode group's coordinated opacity with `T.fast`, movement with `T.slow` and `T.curve`. | Preserve overlay and docked geometry. Keep focus during panel changes. |
| Notice, menu and popup | Shared output-popup roles `T.surface`, `T.line`, `T.border`, `T.pad`, `T.text`. Adopt popup radius `1.6 × T.radius` for transient panels. | Keep notices readable without blur. Preserve their existing duration. |
| Scroll thumb, wheel and focus | Shared ThemeScrollBar with `T.sliderWidth + 2`, `T.dim` → `T.text`, `T.fast`. Retain ThemeScrollAnchor. | WheelScroll's queue snapping belongs to the queue. Do not steal normal list scrolling. |

### Home, library, media and search

| Element | Decision and exact mapping | Reference or boundary |
| --- | --- | --- |
| Home, library and settings titles | Use the shared `PageTitle` at `T.titleTop`, with `T.pageTitle`, bold and `T.text`. | Fullscreen has no page title. Its responsive lyric size belongs to lyrics. |
| Collection titles | Retain `T.title`, `T.family`, bold and `T.text`. | They stand beside the artwork and keep their own scale. |
| Shelf headings of the home page | Use `T.shelfTitle`, bold. Adopt the queue's secondary `T.dim` and `T.small` for provenance. | Keep recommendation order, source labels and list, grid or row choices. |
| Section, result group and album rail headings | Shared `T.heading`, `T.text`, with `T.dim` and `T.small` for counts and subtitles. | Keep the order of the results. |
| Arrows, see all, retry and create | Adopt `T.icon`, `T.row`, `T.dim` → `T.text`, `T.hover`, `T.focusRing`, `T.muted`. Use `T.accent` for text links. | Use the switcher's clear states. Do not mark one-shot actions as selected. |
| Album, playlist and artist artwork | Shared Cover, `T.cardRadius` on cards and `T.radius` elsewhere, `T.line`, `T.border`, `T.slow`. Retain circular portraits, fallback glyph, `T.coverScale`, `T.fast`. | Use local artwork fade. |
| Station artwork | Adopt the directional dissolve of the fullscreen artwork, towards a tint of the same image. | Text lies on the artwork. It stays white and readable in both themes. |
| Card title, credits and actions | Adopt the hierarchy of the playback card with `T.cardTitle` in `T.semibold`, `T.cardCredit` in `T.dim` for credits. Use CoverButton on the cover for play and overflow. | Preserve artist links, keyboard discovery and the round focus outline on portraits. |
| Album, artist and playlist detail | Retain title scale capped at `T.title`. Adopt `T.body` credits and `T.small` secondary metadata from the card and time labels. | Type, year, count and read-only state remain visible. Use Transport's play and shuffle glyphs. |
| Track and search rows | Shared Track. Adopt queue hierarchy with `T.text` DemiBold title, `T.dim` credits, number and duration, `T.mark` current indicator. | Preserve row height, alternating rows where needed, numbered gutter, long-title tooltip and linked columns. |
| Play, add, favorite, dislike, more | Adopt the card's play, heart, filled heart and ellipsis icons. Use `T.text`, `T.mark`, `T.hover`, `T.focusRing` and `T.tooltipDelay`. | Keep slots stable while revealing actions on hover or keyboard focus. Preserve capability checks. |
| Artist, album and origin links | Shared MediaCredits and MediaLink, `T.dim`, `T.accent`, `T.focusRing`. | Keep underline on hover or focus, plain text when unlinked, full accessible names. |
| Context menu and subchoices | Shared MediaMenu, `T.surface`, `T.line`, `T.text`, `T.hover`, `T.muted`, `T.focusRing`, `T.fast`. | Preserve keyboard, context click, queue moves, playlist edits and destination restrictions. |
| Song release, play, share and lyrics | Adopt the card title/credit contrast, `T.small` and `T.dim` for release and duration, `T.mark` for a toggled mode. | Share is a one-shot action. Preserve copy feedback. |
| Detail sections, people and credits | Retain SectionCard's `T.surface`, `T.line`, `T.pad`. Adopt QueueHead's label weight, `T.body` names, `T.small` roles, `T.dim` attribution. | Keep initials, portrait, role badges and source links. |
| Tempo, key, Camelot, provider and quality | Adopt TimeLeft's medium-weight value with `T.text`, labels and notes in `T.small` / `T.dim`. | Preserve unavailable markers and analysis provenance. |
| Search input, magnifier and clear | Retain Field with `T.row`, `T.body`, `T.text`, `T.dim`, `T.hover`, `T.focusRing`. Use `T.icon` for actions. The field of the sidebar is glass and shows its shortcut at rest. | No fullscreen input field exists. Preserve text selection and editing keys. |
| Suggestion popup and selected result | Adopt output popup surface and radius, queue-row title and credit roles, `T.hover` for highlight and `T.focusRing` for keyboard selection. | Keep draft and committed search independent. |
| Query, category, closest match and results link | Retain `T.heading` for query and closest match. Adopt switcher `T.mark` for chosen category, `T.dim` for inactive labels and counts. | Preserve category limits, artwork, play and menu actions. |
| Loading, stale, empty, unsupported and failure states | Adopt LyricsPanel's `T.dim` explanations and ActionButton retry using `T.text` with `T.focusRing`. | Retain readable failure details and distinguish empty data from a failed request. |

### Playback, queue, lyrics and outputs

| Element | Decision and exact mapping | Reference or boundary |
| --- | --- | --- |
| Floating player | Adopt the ImmersiveCard radius `2 × T.radius` and original glass effect where contrast and blur allow. Retain `T.surface`, `T.line`, `T.border` as fallback. | Keep the user's surface and a safe opaque path for light themes, no blur and software rendering. Light themes have a glass of their own since [section 18](#18-glass-of-the-player-in-a-light-theme). |
| Fixed player and placement | Retain `T.dock`, `T.playerSpace`, `T.pageTop`, `T.pageBottom`. Its surface went with [section 12](#12-fixed-player-and-whole-names). | No page sits underneath a fixed player. Preserve both positions. |
| Cover, title, artist, album and waiting state | Adopt card `T.body + 4` DemiBold and `T.body` dim credits. Fade only on track-key change using the card recipe. | Preserve thumbnail and title actions, linked credits, waiting and no-track states. |
| Previous, play, pause, stop and next | Shared Transport. Adopt roomy icon targets `T.heading + 4` and `T.title` within available button bounds. | Keep pending cancellation, pause capability and keyboard names. |
| Shuffle, repeat, favorite, overflow | Adopt `T.dim` inactive mode, `T.mark` active mode or liked heart, `T.text` neutral heart and ellipsis. | Use provider state. Unknown favorite state stays unavailable. |
| Progress, handle and timestamps | Shared PlaybackProgress and Scrub. Adopt anchored handle, `T.sliderWidth`, `T.groove`, `T.text`, `T.small`, `T.clock` and negative remaining time for known duration. | Scrubbing previews the target. Preserve seek capability and live streams. |
| Waveform and preview | Shared WaveformBars, `T.groove` base, `T.text` progress and `T.accent` interaction. | Keep preview distinct from a seekable control. Fall back to the line when data is missing. |
| Volume, mute and output | Shared VolumeControl, Scrub and OutputList. Adopt anchored handle and `T.icon` speaker or monitor. Use `T.mark` for the chosen output. | Preserve restore volume, connecting state, local output and no-device state. |
| Queue duration, end time and sleep | Retain TimeLeft in fullscreen. `T.span`, `T.text`, `T.dim`, `T.pill`, `T.mark`. | The baseline side panel has no time or sleep control. Adding one is a separate scope decision. Preserve partial, repeat and unknown duration logic. |
| Queue headings, origin and position | Adopt QueueHead's `T.body` DemiBold and dim MediaLink. Use `T.small` for secondary position and duration where space is limited. | Preserve analysis and count semantics. Fullscreen's earlier fold and clear confirmation have no equivalent in the regular queue. |
| Current, earlier and upcoming rows | Shared Track. Adopt the current/next contrast and cover emphasis from ImmersiveQueue within existing bounds. Use `T.text` for current, `T.dim` for metadata. | Do not blindly apply the fullscreen 22/17 px pair to a narrow panel. Keep focused and dragged rows fully readable. |
| Remove badge, grip, insertion and keyboard moves | Shared QueueMover and QueueSlide, `T.icon`, `T.focusRing`, `T.fast`, `T.curve`. Retain Track's distinct removal badge. | Preserve insertion feedback, cancellation and pending-provider reconciliation. The local badge red differs from ClearQueue's `T.danger`. |
| Lyrics heading, caption, timing and source | Retain `T.heading`, `T.small`, `T.dim`, `T.text` and `T.icon`. | Timing offsets and attribution belong to the regular panel. |
| Current lyric, secondary voice and words | Shared LyricLine. Adopt emphasis through `T.text`, `T.dim`, `T.fullMotion` and `T.slow`. Preserve the panel's `T.body + 4` and `T.body` base sizes. | Keep secondary italics. Fullscreen word highlights use a local colour and supplied timing. Do not infer word timing or copy white onto a light theme. |
| Lyrics cursor, seek, follow and edge fade | Shared LyricsPanel. Use `3 × T.border` with `T.focusRing`, `2 × T.slow` and `T.curve` for recentering. | Preserve manual scroll, keyboard cursor, seek only on timed lines, plain text and return-to-current action. Never dim a focused line. |
| Fullscreen entry, exit, focus and idle | Adopt GlassButton for entry as used for exit. Retain `T.fast` reveal and `T.slow` expansion in the scene. | Preserve Escape, F11, Ctrl+L, keyboard wake, popup ownership and focus return. Never idle-hide browsing controls. |

### Dialogs, settings and provider surfaces

| Element | Decision and exact mapping | Reference or boundary |
| --- | --- | --- |
| Playlist chooser, filter, matches and empty state | Adopt output picker `T.surface`, `T.line`, `T.pad`, `1.6 × T.radius`. Shared Cover and `T.dim` metadata. | Retain Field, keyboard selection, current scroll and `T.scrim`. |
| Create, rename, delete, confirm and cancel | Retain `T.heading`, `T.body`, `T.accent` / `T.ink` for primary, `T.danger` for destructive confirmation. | Retain explicit confirmation and error text. ClearQueue's two-press interaction stays specific to queue clearing. |
| Welcome, sections, layout and appearance choices | Retain page and section heading roles. Adopt switcher `T.mark` with the check glyph, `T.text`, `T.hover`, `T.focusRing`. | Preserve measured label widths, keyboard selection, motion and density controls. |
| Font, colours, swatches, file reload, reset and diagnostics | Retain `T.swatches`, Field, `T.focusRing`, `T.dim`, `T.text`. | These edit the actual theme. Keep swatch identity, paths and validation errors visible. |
| Credit lookup and presence preferences | Adopt mode-state and disabled roles `T.mark`, `T.muted`, `T.focusRing`. Retain `T.small` notes and `T.body` labels. | Keep opt-in and connection state separate. |
| Discord templates, presets, preview and reset | Retain Field and `T.surface` / `T.line`. Adopt the card's primary and secondary text hierarchy with `T.text`, `T.dim`. | Keep sample, paused, hidden, invalid template and disconnected states explicit. |
| Server, token, storage, trust and local audio | Retain Field, `T.heading`, `T.body`, `T.dim`. Adopt OutputList's state glyphs and `T.mark`. | Provider-specific controls remain in the provider. Keep warnings readable and secrets masked. |
| Certificate prompt, origin, issuer, expiry and fingerprint | Retain opaque `T.surface`, `T.line`, `T.text`, `T.heading`, `T.focusRing`. | Security decisions have no fullscreen analogue. Keep the fingerprint selectable, warnings readable and trust choices distinct. |

## 4. Review boundary

Compare equivalent controls in their current positions before changing page composition. Check standard and compact density, light and dark themes, keyboard and pointer states, blur on and off, full/reduced/off motion, narrow and wide windows and unavailable provider capabilities. Record exceptions and assess resource use separately. This audit alone establishes neither rendered parity nor acceptance.

## 5. Component pass and matched captures

The dark floating player uses the fullscreen glass and softening shaders. The [light floating player](#18-glass-of-the-player-in-a-light-theme) uses the toolbar lens. Both are opaque with blur disabled or software rendering. See [section 12](#12-fixed-player-and-whole-names) for the fixed player. Queue, lyrics and outputs share the navigation column style. The centre keeps the folded light and rounded glass edge without grain. On detail pages, the cover determines whether the text and icons on the glass are light or dark. The same cover keeps its tonal range across light and dark windows. The glass limits brightness for legibility and refracts light along the bevel. The navigation, media actions, search selector, dialogs and settings share focus, icon and selection roles.

The previous narrow detail view lost its title and actions behind the panel. Its content now uses the remaining width, with icon-only playback controls when the labels would crowd the credits. The panel and player retain their positions. The fullscreen scene and its shaders match the baseline. Only its list of outputs changed, to the one of [section 10](#10-the-other-screens).

**Before** is the baseline. **After** is the result of all the sections of this review.

| Demo view | 900 × 580 | 1440 × 900 |
| --- | --- | --- |
| Queue | [Before](screenshots/visual/small/base/queue.webp) · [After](screenshots/visual/small/final/queue.webp) | [Before](screenshots/visual/wide/base/queue.webp) · [After](screenshots/visual/wide/final/queue.webp) |
| Lyrics | [Before](screenshots/visual/small/base/lyrics.webp) · [After](screenshots/visual/small/final/lyrics.webp) | [Before](screenshots/visual/wide/base/lyrics.webp) · [After](screenshots/visual/wide/final/lyrics.webp) |
| Home | [Before](screenshots/visual/small/base/home.webp) · [After](screenshots/visual/small/final/home.webp) | [Before](screenshots/visual/wide/base/home.webp) · [After](screenshots/visual/wide/final/home.webp) |
| Library | [Before](screenshots/visual/small/base/albums.webp) · [After](screenshots/visual/small/final/albums.webp) | [Before](screenshots/visual/wide/base/albums.webp) · [After](screenshots/visual/wide/final/albums.webp) |
| Album | [Before](screenshots/visual/small/base/album.webp) · [After](screenshots/visual/small/final/album.webp) | [Before](screenshots/visual/wide/base/album.webp) · [After](screenshots/visual/wide/final/album.webp) |
| Artist | [Before](screenshots/visual/small/base/artist.webp) · [After](screenshots/visual/small/final/artist.webp) | [Before](screenshots/visual/wide/base/artist.webp) · [After](screenshots/visual/wide/final/artist.webp) |
| Song | [Before](screenshots/visual/small/base/track.webp) · [After](screenshots/visual/small/final/track.webp) | [Before](screenshots/visual/wide/base/track.webp) · [After](screenshots/visual/wide/final/track.webp) |
| Suggestions | [Before](screenshots/visual/small/base/suggest.webp) · [After](screenshots/visual/small/final/suggest.webp) | [Before](screenshots/visual/wide/base/suggest.webp) · [After](screenshots/visual/wide/final/suggest.webp) |
| Results | [Before](screenshots/visual/small/base/results.webp) · [After](screenshots/visual/small/final/results.webp) | [Before](screenshots/visual/wide/base/results.webp) · [After](screenshots/visual/wide/final/results.webp) |
| Media menu | [Before](screenshots/visual/small/base/menu.webp) · [After](screenshots/visual/small/final/menu.webp) | [Before](screenshots/visual/wide/base/menu.webp) · [After](screenshots/visual/wide/final/menu.webp) |
| Playlist | [Before](screenshots/visual/small/base/playlist.webp) · [After](screenshots/visual/small/final/playlist.webp) | [Before](screenshots/visual/wide/base/playlist.webp) · [After](screenshots/visual/wide/final/playlist.webp) |
| Playlist chooser | [Before](screenshots/visual/small/base/chooser.webp) · [After](screenshots/visual/small/final/chooser.webp) | [Before](screenshots/visual/wide/base/chooser.webp) · [After](screenshots/visual/wide/final/chooser.webp) |
| Settings | [Before](screenshots/visual/small/base/settings.webp) · [After](screenshots/visual/small/final/settings.webp) | [Before](screenshots/visual/wide/base/settings.webp) · [After](screenshots/visual/wide/final/settings.webp) |
| Fixed top | [Before](screenshots/visual/small/base/fixedtop.webp) · [After](screenshots/visual/small/final/fixedtop.webp) | [Before](screenshots/visual/wide/base/fixedtop.webp) · [After](screenshots/visual/wide/final/fixedtop.webp) |
| Blur disabled | [Before](screenshots/visual/small/base/noblur.webp) · [After](screenshots/visual/small/final/noblur.webp) | [Before](screenshots/visual/wide/base/noblur.webp) · [After](screenshots/visual/wide/final/noblur.webp) |

A temporary Qt driver opened the demo views under Xvfb with Mesa llvmpipe. Qt captured the window at native size. The [silent recording](screenshots/visual/motion.mp4) shows the final interface for 94 seconds at 60 fps. It was captured at 1440 × 900 in a headless compositor on native Wayland with an RTX 4060, then encoded at 1200 × 750. It covers the home page, an album, an artist, the library pages, a playlist and the menu of a song, the song page, the lyrics, a row dragged in the queue, an enlarged picture, search, the outputs, fullscreen, the settings, both themes, the three column styles, the fixed player at the bottom and at the top, and reduced and disabled motion. The data is the demo set and the pointer is drawn by the recording driver.

Two additional 1440 × 900 captures check [dark artwork in a light window](screenshots/visual/wide/final/album-window-light.webp) and [bright artwork in a dark window](screenshots/visual/wide/final/album-window-dark.webp). In the earlier component pass, a three-second idle sample with `python3 tests/measure.py PID --seconds 3` recorded no additional CPU ticks after each album loaded. RSS stayed at 276.7 MiB and 274.0 MiB respectively under Xvfb with software OpenGL.

- Ran `cmake --build build --parallel 4`, `ctest --test-dir build -j4 --output-on-failure` and `git diff --check`. All 18 suites passed after updating the overflow test to check the SVG and its accessible hint. Added checks for slider handles, title clearance narrow panel geometry, sidebar colour, artwork selection and fallback.
- The software suite covers foreground choice and theme independence. To check the actual shader output and a change of covers, run `QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a dbus-run-session -- ./build/provider_test pageGlassRendering` with `QT_QUICK_BACKEND` unset. This check uses Mesa OpenGL under Xvfb.
- An earlier demo driver also ran on Hyprland with the Wayland and XCB plugins on an NVIDIA GeForce RTX 4060 Laptop GPU. The latest startup checks used 939 × 1004. Standalone Xorg, HiDPI and other GPUs remain unverified.
- An isolated Music Assistant startup with local playback disabled loaded playlists, recommendations and artwork. Private data is excluded. No live edits, audio output changes or Discord publishing were tested.
- This pass leaves scrolling content behind the floating player and may elide long metadata in narrow lists. The contrast of custom themes stays open. Resource use belongs to [#9](https://github.com/Leto50/sillage/issues/9). No new queue actions were introduced.

## 6. Column styles and Home

A Home reference supplied by the maintainer guided the grouping of navigation and panel controls, the space given to artwork and the relationship between the side panels and floating player. Sillage keeps its central glass, with an amber accent and a restrained blue reflection. The default uses Satin glass, Fixed at the start of the cycle, 65% overall tint and 8% reflection. The [appearance guide](themes.md#columns-and-central-glass) covers the independent choices and how to keep a pattern.

| Native demo view | 900 × 580 | 1440 × 900 |
| --- | --- | --- |
| Satin glass, paused | [Small](screenshots/visual/small/final/satin.webp) | [Wide](screenshots/visual/wide/final/satin.webp) |
| Solid columns | [Small](screenshots/visual/small/final/solid.webp) | [Wide](screenshots/visual/wide/final/solid.webp) |
| Amber and blue | [Small](screenshots/visual/small/final/duo.webp) | [Wide](screenshots/visual/wide/final/duo.webp) |
| Satin glass during playback | [Small](screenshots/visual/small/final/playback.webp) | [Wide](screenshots/visual/wide/final/playback.webp) |
| End of the appearance settings | [Small](screenshots/visual/small/final/appearance.webp) | [Wide](screenshots/visual/wide/final/appearance.webp) |

The producer owns the content and order of the home page. Its layout works wherever a row appears, leaving a section editor for future work. [Section 8](#8-home-page-and-shared-cards) describes the rows. The navigation test compares the album card's screen position before opening the album and after returning.

### Verification

- Configured with `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release`, built with `cmake --build build --parallel 4` and ran `ctest --test-dir build -j4 --output-on-failure`. All 18 suites passed. Eight opt-in live cases were skipped, along with the shader case on the software backend.
- Ran `./build/provider_test pageGlassRendering glassControls` with the Wayland and XCB plugins on Hyprland, using the RTX 4060 Laptop GPU. Both passed on each backend, including the shader case. The tests cover the animated phase, pinning a pattern, motion preferences, keyboard adjustment and saved settings. Standalone Qt 6 `qmllint` returned success with warnings about the runtime Sillage module, context properties and dynamic QML types.
- An isolated, read-only Music Assistant startup check with local playback disabled reached Home with five ready shelves. All five reported artwork on the first item. The captures use demo data throughout. Audio output, live edits, standalone Xorg and HiDPI remain untested in this pass.
- The optional animation timer uses a 34 ms interval. Fixed and Random keep it stopped. On native Wayland at 939 × 1004, separate demo launches sampled with `python3 tests/measure.py PID --seconds 6` after three seconds recorded 3.16% of one CPU core for Fixed, 0.00% for Random, 12.49% for Animated and 4.16% for Animated with Reduced motion. RSS ranged from 259.9 to 261.9 MiB. Short samples varied between runs. They do not establish a CPU saving or sustained GPU cost.

## 7. Toolbar and player corners

The page now fills the stage and scrolls behind the toolbar. Only the three groups of buttons are glass. Before, the page stopped at a straight line below them. The floating player keeps its glass. Its corners no longer show a darker square over the page. The captures above include both changes.

### Verification

- Built with `cmake --build build` and ran the 18 CTest suites. All passed. New cases check that every page reaches the top of the stage and starts below the toolbar or a player at the top, that clicks on the glass do not reach the page, that keyboard selection in search stays visible, and that no page pixel changes outside the outlines of the player and the groups.
- The outline check needs a shader backend and is skipped by the software renderer. Run it with `QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a dbus-run-session -- ./build/provider_test glassOutlines`. It passed with Mesa OpenGL under Xvfb and with OpenGL ES 3.2 on native Wayland, in a headless compositor on the RTX 4060 Laptop GPU. It fails with the previous player. It also checks that the glass looks the same each time it comes back.
- Measured icon contrast on the glass over plain white, yellow, black and red pages, in the window theme that suits each one least. The lowest value for an available button was 4.9:1.
- Replayed mouse wheel and touchpad messages through an isolated Wayland compositor. The page scrolled with the pointer over the page, an available button, a disabled button and the player.
- Scrolled the album grid at 1920 × 1080 and 60 fps on the same GPU with Qt's Vulkan renderer, whose timestamps OpenGL ES lacks here. GPU time per frame rose from 0.26 to 0.33 ms and CPU use from 9.3% to 10.7% of one core, over runs of six seconds. A still page drew no frame.
- Captured the album grid and a light album page at display scales of 1.5 and 2 under Xvfb. The corners and the groups stay clean.
- Not checked in this pass: a physical HiDPI screen, other GPUs and a long session.
- The player's glass used to turn black after leaving fullscreen, after switching blur off and on, and after going from a light to a dark theme. `DockGlass` now keeps its softened texture while the player is hidden, and the glass comes back as it was. `glassOutlines` checks the three cases and fails with the previous version. The render log shows that fullscreen draws no extra texture.

## 8. Home page and shared cards

The home page now follows the mockup approved for this issue: the wide station card, the tiles beside it, the headings of the rows and the size of the covers. The mockup itself is not in the repository. Page titles and album, artist and playlist cards are shared, so the library, the search results and the artist pages change with it.

| Element | 1440 × 900 | 900 × 580 |
| --- | --- | --- |
| Page title | 36 px | 28 px |
| Row heading | 21 px | 18 px |
| Stations | One wide card and two tiles, 246 px high | Three strips, 55 px high |
| Covers in a row | Five, or four beside an open panel | Four, or two beside an open panel |
| Card title and credits | 15 and 13 px | 14 and 12 px |

A station card takes its colours from its own artwork. The wide card shows the artwork on the right, dissolved into a dark tint of its average colour on the left. The name takes up to three lines, then a smaller size, before it is cut. In a strip, it takes a second line, or a slightly smaller size in a low window. The buttons that appear under the pointer always lie over the artwork, so the text does not move. Radios and stations use the same card, with or without artwork.

The review of this mockup is closed. These differences stay:

- The player and the rim of the central glass keep their current form. So do the track rows of the home page.
- At 900 × 580, the margins of the page and its toolbar are larger than in the mockup. The rows start 20 px lower and the covers are 142 px wide instead of 150.
- The mockup had six covers in a row at 1440 px. They looked small in a full-size window, so there are now five, and seven at 1892 px, each about 215 px wide.
- The mockup uses slightly larger text in windows of 1800 px and more. Sillage keeps the sizes of 1440 px.
- A cover shrinks slightly under the pointer, as before, instead of growing.
- The button of the wide card always reads **Listen**. No source tells Sillage which station is playing.

### Verification

- Built with `cmake --build build` and ran the 18 CTest suites. All passed. New cases check the size of station cards in wide and small windows, long names, **See all** only on rows with more to show, the same place for the title of the home, library and settings pages, and a page that stays at its beginning when the window changes height.
- The `stationContrast` case needs a shader backend. Run it with `QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a dbus-run-session -- ./build/home_test stationContrast`. It reads the pixels behind each text of a station card, over white, yellow, checkered and transparent images and two demo covers, in both themes and at both sizes above. The contrast is at least 4.5:1, and 3:1 for the large names.
- Scrolled the home page at 1920 × 1080 and 60 fps on the RTX 4060 Laptop GPU with Qt's Vulkan renderer, before and after. With blur off, the new cards cost nothing measurable: 0.21 against 0.20 ms of GPU time per frame, and 10 to 11% of one core in both cases. With blur on, the glass of the toolbar from section 7 draws the page once more: 0.37 against 0.29 ms, and 16 to 17% against 13 to 14%. Each run lasted six seconds. A still page drew no frame.
- Compared the page with the mockup side by side at 1440 × 900, with an open queue panel, at 900 × 580 and in the light theme. Also viewed missing and transparent artwork, long and Japanese names, one or two stations, keyboard focus and a display scale of 1.5.
- Not checked in this pass: stations and artwork from a live server, a physical HiDPI screen and other GPUs.

## 9. Columns and navigation

The background of both columns and the rows of the navigation now follow the same mockup. [Section 10](#10-the-other-screens) covers the content of the right panel. Songs already played are not listed there. They belong to [#60](https://github.com/Leto50/sillage/issues/60).

The tint of a satin or two-colour column used to fade to the window colour before it reached the page. It now touches the page, surrounds its corners and fades above and below it. Light falls from the top of each column and the middle is darker. The tones follow measurements of the mockup with a red and a blue cover, in both themes, during playback and on pause.

The mockup gave each cover a pair of colours picked by hand. Sillage first averaged each half of the playing cover instead. That suits a cover with a single hue, but opposite colours cancel out: a violet and orange cover gave a nearly grey column. The columns now take the two colours that lead the cover, in the places of the accent and the reflection colour of the theme. The first tints the top of the navigation and the bottom of the panel, and the second the other two ends. On eleven of the twelve demo covers, both hues are within 25° of the pair picked by hand. A satin column shows them at the strength of the default amber and blue on pause. The stronger tint of the mockup turned the columns brown with yellow and orange covers.

| Element | Standard density | Compact density | Under 700 px high |
| --- | --- | --- | --- |
| Search field | 36 px | 36 px | 31 px |
| Destinations | 37 px, 14 px text | 34 px, 14 px text | 31 px, 13 px text |
| Playlists | 39 px, 26 px covers | 36 px, 26 px covers | 32 px, 23 px covers |
| Group labels | 12 px | 12 px | 12 px |

The compact density only takes space away between items. It used to make their text and covers smaller too.

Playlist names start under the labels of the destinations, and covers stand under the glyphs. The five demo playlists fit in a 900 × 580 window. Before, the second one was already cut. A playlist that the edge of the list cuts fades out. The name of the application stays visible at every height. In the light theme, the current row is filled with the accent and its text turns black or white to suit it.

Differences from the mockup that stay, besides those of section 8:

- The page starts at the edge of the navigation. The mockup leaves 10 px between them.
- The tint is the same across the width of a column. In the mockup it is slightly diagonal.
- In the light theme, the active buttons of the toolbar and the player are pale brown. The mockup uses amber.
- The first colour of a pair is the one that the cover shows most. The mockup often starts with the lighter one.
- During playback, the tint of a satin column is as light as on pause. In the mockup it is over twice as strong.

### Verification

- Built with `cmake --build build` and ran the 19 CTest suites. All passed. The new `columns_ui` suite is described in the [validation guide](validation.md). It fails when the tint stops at the column, when a corner of the page keeps the window colour, when the rows return to 48 px, when the colours of a cover are averaged, swapped or left in an unstable order, when yellow stays olive, and when a cover tints a column more than the theme does.
- The suite also passed with Mesa OpenGL, `QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a ./build/columns_test`, and with OpenGL ES on an RTX 4060 Laptop GPU, on native Wayland in a headless gamescope.
- Viewed the twelve demo covers before and after the change of colours, in both themes and in the two-colour style, and the violet and orange cover that showed the problem.
- Followed the tint from one track to the next. It fades within 300 ms when the cover is ready, and within 500 ms when the cover takes 250 ms to arrive, without a flash. Reading the two colours takes 0.1 ms per cover.
- Measured contrast on captures with white, yellow, cyan, black and navy covers at 100% tint, in both tinted styles and both themes. Text in the navigation reaches at least 5.1:1. The glyph of the current row and the focus ring reach at least 3.7:1.
- Looked for a line between a column and its tint at display scales of 1.25, 1.5 and 1.75, with four widths on either side. One appeared at 1.5 and was fixed.
- Scrolled the home page at 1320 × 820 under Xvfb with Mesa llvmpipe, twice before and twice after. A frame took 13.3 to 13.6 ms before and 13.2 to 13.4 ms after. A still page drew no frame.
- Viewed hover, keyboard focus, long names, a long list, a widened column, navigation on the right, a fixed player in both positions and a closing column, at 900 × 580, 939 × 1004, 1300 × 800 and 1440 × 900.
- A window connected to a live Music Assistant server showed its stations, playlists and artwork with this navigation. The new colours were not checked there.
- Not checked in this pass: a physical HiDPI screen and other GPUs.

## 10. The other screens

The rest of the interface follows a second mockup, approved as a whole for this issue. It is not in the repository either. [Section 5](#5-component-pass-and-matched-captures) compares its main screens with the baseline. These views complete them:

| Demo view | 900 × 580 | 1440 × 900 |
| --- | --- | --- |
| Artists | [Small](screenshots/visual/small/final/artists.webp) | [Wide](screenshots/visual/wide/final/artists.webp) |
| Songs | [Small](screenshots/visual/small/final/tracks.webp) | [Wide](screenshots/visual/wide/final/tracks.webp) |
| Songs beside the queue | [Small](screenshots/visual/small/final/beside.webp) | [Wide](screenshots/visual/wide/final/beside.webp) |
| Playlists | [Small](screenshots/visual/small/final/playlists.webp) | [Wide](screenshots/visual/wide/final/playlists.webp) |
| End of an artist page | [Small](screenshots/visual/small/final/artist-end.webp) | [Wide](screenshots/visual/wide/final/artist-end.webp) |
| List of outputs | [Small](screenshots/visual/small/final/outputs.webp) | [Wide](screenshots/visual/wide/final/outputs.webp) |
| Layout settings | [Small](screenshots/visual/small/final/layout.webp) | [Wide](screenshots/visual/wide/final/layout.webp) |
| Source settings | [Small](screenshots/visual/small/final/source.webp) | [Wide](screenshots/visual/wide/final/source.webp) |
| First launch | [Small](screenshots/visual/small/final/welcome.webp) | [Wide](screenshots/visual/wide/final/welcome.webp) |

| Screen | Result |
| --- | --- |
| Albums and artists | Walls of covers and of round pictures, which light the page around them. The year of an album stands beside its artist, and the size of the library at the right of the title. |
| Playlists | Wide bands in the tint of their cover, with the name on the left. |
| Songs | One song per line, under the names of its columns: title, artist, album and time. Every second row carries a light band. |
| Album and playlist | Cover, name, linked artist and facts, then the same rows with a number. |
| Artist | A round picture, or a wide photo across the top of the page when the source has one. Then the latest release, the top tracks, the albums, the singles and EPs, the compilations, similar artists and a biography. |
| Song | A name above each value, the waveform across the page, the role before the person in the credits, and the editions that the source can play. |
| Search | The closest result beside four songs, then one row each of artists, albums and playlists. Suggestions lie on glass over the page. |
| Menus, outputs and dialogs | One pane of glass, with its subject at the top and an icon on each line. The outputs open beside their button. What deletes is red. |
| Settings | Four tabs. A choice that changes the window is a small drawing of it. A first launch shows only the connection to the source. |
| Right panel | The song that plays, with its tempo and key on one quiet line, then one song per line with its time. The sung line of the lyrics stays in the middle, and the lines dissolve near both ends. |

A page keeps its content beside an open panel at every width. In a window of 1120 px or less, the panel floats inside the page. The artist then goes under the title of a song, a row holds fewer and larger covers, secondary buttons keep only their icon, and credits take one column. The colours of a page fade into those of the next one, and stay for up to 400 ms while its cover loads.

These controls moved or went:

- **Add to queue** left the rows of the library, of albums and of search. The menu of a song keeps it.
- The rows of the queue panel no longer show a number and the album. Their handle takes the place of the time under the pointer.
- The outputs no longer take the place of the right panel.
- The song page names its artists with links instead of portraits. The full release date is in the tooltip of the year.
- The playlist chooser no longer names the owner of a playlist. Suggestions no longer show the year of an album.

One addition goes beyond the mockup and the issue. Music Assistant gives the version of a title apart, and Sillage did not show it, so a live recording looked like the studio one. The version now follows the title in a quieter ink, as « Récif » does in [Songs](screenshots/visual/wide/final/tracks.webp). The maintainer chose this look between two on 23 December 2026. See [versions of a title](architecture.md#versions-of-a-title).

Differences from the mockup that stay, besides those of sections 8 and 9:

- The pictures of the demo artists are drawings. The mockup used photographs, which only a live source supplies.
- The button that copies a link shows only for a song that has a public one.
- New labels are English beside older French ones, until the translation layer of [#7](https://github.com/Leto50/sillage/issues/7).

### Verification

- Built with `cmake --build build` and ran the 25 CTest suites with Qt 6.12.1. All passed. New suites cover the pages, the panels, the menus, the settings, the versions of a title and the listings of Music Assistant. The [validation guide](validation.md#automated-checks) describes them.
- Ran the 140 cases of the interface suites one by one on the RTX 4060 Laptop GPU, on native Wayland with OpenGL ES 3.2 and on XWayland with OpenGL 4.6, in a headless compositor. [Results and command](validation.md#checks).
- Viewed the screens against a disposable Music Assistant 2.11.0 server, in the window sizes and with the settings of a real desktop, then in the light theme. The [five defects](validation.md#checks) that the demo had hidden are fixed.
- Compared each screen with the mockup side by side at 1440 × 900.
- Compared 64 captures of the demo, in both sizes, with those of the interface before it showed versions. With a still glass and no animation, nothing else differs beyond the noise between two runs.
- Followed the recording frame by frame. A page used to pass through the bare theme for two frames between two covers. `pageColours` checks that it no longer does.
- `bandContrast`, `glassContrast` and `dialogContrast` read the pixels behind the text of playlists, suggestions and dialogs, over difficult pictures and plain sheets of six colours in both themes. Each text reaches at least 4.5:1, and the large names of playlists 3:1.
- The new background of the pages costs nothing measurable, and neither do the panels. [Figures](validation.md#cost-of-the-new-screens).
- Not checked: a Hyprland session with these screens, standalone Xorg, a physical HiDPI screen, other GPUs and a screen reader. The pages of a streaming service on a live server were only seen by the owner of that server.

## 11. One place for each control

On 23 December 2026 the maintainer asked for a review of the logic of the interface, not only of its look: controls that exist twice, and controls that do not do what they show. Every control of every page was pressed, and what it changed was written down. Two rules came out of it. A control appears once, beside what it changes. A click follows what plays.

| Before | Now |
| --- | --- |
| The queue, the lyrics and the outputs had buttons in the toolbar and in the player. | The queue and the lyrics are above the column that they open. The outputs are beside the volume. |
| The sidebar named the playlists twice, as a page and above their list. | One heading opens the page. The button beside it creates a playlist. |
| Every song of an album repeated its artist. | A song names its artists only when they are not those of the album. |
| The song page repeated the elapsed time under its waveform. | Only the player shows it. |
| Every page had a refresh button. | Only the home page has one. The others follow the library by themselves. |
| A song of a list played alone. The server chose what followed, if anything did. | The songs below it follow, up to 100. |
| The large button of the page that plays, its card and its row started everything again. | They pause and resume. |
| The title in the player paused the song. | It opens the page of the song. |
| Only the fullscreen player could stop after the current track. | The queue panel can, too. |
| Menus offered to go to the open page, and to play the song that plays, which dropped the rest of the queue. | They do not. |

A page that did not load now says so, with **Try again**. Album names stay whole beside an open panel. Three things repeat on purpose: the waveform of the song page beside the progress bar, the large **Pause** button beside the one of the player, and the song at the top of the right panel.

### Verification

- Built with `cmake --build build` and ran the 26 CTest suites with Qt 6.12.1. All passed. The new `playing_ui` suite is described in the [validation guide](validation.md#automated-checks).
- Pressed every control again afterwards, on every page and in every menu, with a few of each kind of row and card. At 1892 × 1004 this was a click, a second click, a double click, the right button, Return and Space, and at 939 × 1004 a click and a double click. A temporary program compared the state of the window before and after each press. One defect came from these changes: the switch that stops after the current track lay where the button of the queue had just been. It moved, and `secondClickOnTheQueue` checks it.
- Did the same with a scripted source that is idle, paused, at the end of its queue, on a station, without an output, empty, silent, failing, connecting and offline.
- Played the 63 songs of a list on a disposable Music Assistant 2.11.0 server. See the [checks of the validation guide](validation.md#checks).
- Not checked: a Hyprland session with these changes, and long lists from a music service.

### Second pass

The maintainer then asked for another player, reported covers that flickered, and went through a second list. These changes were accepted:

| Before | Now |
| --- | --- |
| The parts of the player were spread over it, and its width followed the open columns. | It has three groups: the song with a larger cover, the progress above the transport, and the volume with the outputs. Its width is the one that both columns leave it, open or not. |
| The covers of the home page went blank for a moment when a column opened or closed. | They stay in sight. |
| Playing without an output opened the list of outputs, and the song had to be started again. | The song starts with the chosen output. |
| A click left the keyboard in the search field, or an outline on a button. | It leaves nothing behind. **Tab** outlines a button, then Return and Space press it. |
| The title led to the page of the song in the player only. | It does in the right panel and in fullscreen too. In the panel, the cover pauses. |
| The side buttons of a mouse did nothing, nor did the wheel over the volume. | They go back and forward, and change the volume. |
| A home page without content repeated its message for every shelf. | It says it once, with one **Try again** if nothing came. |
| The large buttons of an empty album looked ready. | They are greyed. |
| The picture of a page had the menu of the button beside it, under the right button. | A click enlarges it, and another one closes it. |
| The next covers of a library were requested at its last row. | They are requested two screens earlier. |
| The outputs had several names, and a station lasted 0:00. | They have one name, and a station shows no length. |

How each of them was checked:

- Ran the 28 CTest suites with Qt 6.12.1. All passed. The new `window_ui` and `input_ui` suites are described in the [validation guide](validation.md#automated-checks).
- Ran the 15 interface suites again with Mesa OpenGL under Xvfb, where the shaders are real. This showed three outdated tests and no defect of the application: one still expected the refresh button on every page, one ignored the pictures that a shader draws, and one could click before the last layout was drawn. All pass now. The windows need the focus there, so the virtual screen needs a window manager or a program that gives it.
- Sent wheel steps and side buttons to the demo as a Wayland client of a small test compositor. The volume went from 65 to 70, 80, 75 and 87, the last one with a touchpad, and the pages went back and forward.
- Looked at the empty and the silent home page, the grey buttons, long titles in the three players, the outputs with a waiting song, and enlarged pictures, in both themes at 1892 × 1004 and 939 × 1004. An album slightly longer than the window opened 40 px too low. It now stays at its top, and `restsAtTheTop` checks it.
- Fixed what a review of the code found, such as a suggestion that opened the list of outputs without giving it the keyboard, a key that paused again while it stayed down, and a waiting song that the choice of another output lost. The new cases cover them.
- Not checked: a Hyprland session with these changes, a physical mouse, a group of outputs on a real server, and the new cases with OpenGL ES.

## 12. Fixed player and whole names

On 25 December 2026 the maintainer asked for another fixed player, and for names that stay whole when Sillage takes half of a screen.

| Before | Now |
| --- | --- |
| A fixed player was an opaque strip with a line along it, and cut both columns. | It has no surface and no outline. It lies on the frame of the window, the columns go on behind it, and the page ends against it. |
| Nothing linked this strip to the music. | The light of the playing cover comes from the edge of the window behind the player, and is gone before the page. Solid columns and software rendering show none. |
| In half a screen, the title in the player had room for about twelve letters. | The groups of the player stand closer together, and the title keeps at least 110 px. |
| A long word of the name of a playlist broke in two on its card. | It gets smaller first, down to 70% of its size, and breaks last. |
| The page of a song cut the artist and the album although their line had room. | Each fact is as wide as its text. The artists take a line of their own when the facts do not fit on one, and so does the album after them. |
| On Wayland, a window without the frame that Qt draws could get 16-bit colours, which turn a soft light into bands. | Sillage asks for 8 bits per colour. |
| A low window that grew could leave an empty column beside the covers of a library. | The covers fill the width. |

The three groups of the player are those of [section 11](#second-pass). A fixed player still reserves its own room, and no page goes under it. A row of navigation or of the queue that it would cut fades, unless the pointer or the keyboard is on it.

### Verification

- Built with `cmake --build build` and ran the 28 CTest suites with Qt 6.12.1. All passed. New cases of `columns_ui`, `panels_ui` and `window_ui` are described in the [validation guide](validation.md#automated-checks).
- Ran `columns_ui`, `panels_ui`, `pages_ui`, `home_ui`, `window_ui`, `settings_ui`, `queue_ui` and `provider_ui` on the RTX 4060 Laptop GPU, on native Wayland with OpenGL ES in a headless gamescope. `libraryWalls` failed there, also before this change, and showed the empty column. All cases pass now. In two of the first seven runs of `window_ui`, a window did not open or get the keyboard within five seconds. The cause was not found.
- Looked at the fixed player at the bottom and at the top, in both themes and densities, at 1892 × 1004, 1400 × 760, 1200 × 690, 939 × 1004 and 900 × 580, with navigation on either side or closed, beside the queue and the lyrics, under the menus, at the first start, and at display scales of 1.25 and 1.5. Also compared eleven covers at 100% tint in both themes.
- Counted the levels of each colour in a gradient on Wayland, in a window without the frame of Qt: 32, 64 and 32 before, and at least 252 of 256 after.
- Not checked: a Hyprland session with these changes, a physical HiDPI screen and other GPUs.

## 13. Colours of the music, buttons and margins

On 25 December 2026 the maintainer asked for a pointer feedback that suits the glass, for a page that follows the music, for some room between buttons, and for a margin on both sides of the page.

| Before | Now |
| --- | --- |
| The pointer covered the glass below a button with an opaque disc in the colour `hover` of the theme, or lightened it, or changed its shape, depending on the button. | It lays one thin veil of ink over every button, and the glass stays visible. The surface behind an icon alone is round. |
| The buttons over a cover were opaque discs. | They are made of the glass of the toolbar and show the cover, blurred. |
| Home, the library, search and settings stayed in the colours of the theme. | A page without a picture of its own has the colours of the song in the player. |
| The heart and the menu of the player touched each other, and so did other pairs. | At least 4 px separate two surfaces, or 3 at the compact density. In a narrow player, 2 px separate the play button from its neighbours, which show nothing at rest. |
| With navigation closed or on the right, the page touched the left edge of the window. | The page keeps the same distance to both edges. |

A pause leaves the colours of the page as they are, like the glass of the player. The columns still go back to the theme. **Page background from the cover** turns the colours of covers off for every page. The maintainer tried these changes the same day and accepted them, the pause included.

### Verification

- Ran the CTest suites with Qt 6.12.1. All passed. The new `glass_ui` suite is described in the [validation guide](validation.md#automated-checks).
- The first online run failed on Debian 13: no button lit up under the pointer. Buttons followed the theme of the desktop for that, and a build server has none. They now light up everywhere, and the suites ignore the theme of the desktop, which had hidden this on the development computer.
- Ran `glass_ui`, `pageGlassRendering`, `stationContrast`, `bandContrast` and `glassContrast` on the RTX 4060 Laptop GPU, on native Wayland in a headless gamescope. All passed.
- Listed every button of 17 screens at 1892 × 1004 and 939 × 1004 with its place, before and after, and compared the distance between neighbours.
- Looked at the home page, the library, a detail page of each kind, search, the four tabs of the settings, both panels and fullscreen in both themes, with navigation on either side, open or closed, and with the four players, at 1892 × 1004 and 939 × 1004.
- Compared the resource use with that of the previous interface on the same graphics card, side by side for 12 seconds at 1892 × 1004. With the animated glass on the home page during playback, both took 10% of one core and 222 MiB of proportional memory. With the pointer resting on a card, they took 11%, and 216 against 218 MiB. While the home page scrolled under the pointer at 60 fps, one frame took 0.4 to 0.5 ms to render in both.
- Took the pictures and the recording of the sections above again.
- Not checked: a physical HiDPI screen and other GPUs.

## 14. Tooltip and line of artists

On 26 December 2026 the maintainer approved two corrections, found while the pages of the previous section were reviewed.

| Before | Now |
| --- | --- |
| The tooltip was an opaque box with square corners and a line around it. | It is made of the glass of the menus, with rounded corners and a shorter shadow, and fades in. It keeps 8 px between itself and the button, so it does not touch the glass that some buttons share. |
| In a narrow window or column, a line of artists could end with a comma, and the names after it were missing without a sign. | The line ends with dots. The tooltip of each name then lists all the artists. |

### Verification

- Ran the CTest suites with Qt 6.12.1. All passed.
- Ran `glass_ui`, `versions_ui`, `pages_ui` and `menus_ui` on the RTX 4060 Laptop GPU with OpenGL ES, on native Wayland in a headless gamescope. All passed. In one of eleven runs of `menus_ui`, that compositor did not activate a window in time, before any check of the case.
- Put ten defects back one by one, such as the comma at the end of a line, or a hidden name that keeps the keyboard. Each of them made a test fail.
- Compared the lines of artists with those of the previous interface in the lists, an album, the queue and fullscreen at 1892 × 1004, 939 × 1004 and 900 × 580. Letters and places are the same, except at the end of the lines that lacked room.
- Looked at nine tooltips in both themes with the glass and with blur off, then at twice the scale, at 939 × 1004, with the software renderer and with very long names. After **Next track** changes the colours of the page, the tooltip that stays open cannot be told from a new one.
- Compared the resource use with that of the previous interface on the same graphics card, for 12 seconds at 1892 × 1004 with the animated glass, during playback and with the pointer resting on a button. The new tooltip took 10.2% to 11.5% of one core and the previous one 9.6% to 10.5%, with 158 to 170 MiB of proportional memory for both. Glass that followed the page took 11.1% to 11.9%, so the tooltip keeps a still picture instead. A line takes about 4% longer to create with one artist, 0.38 ms, and about 15% longer with three artists and an album, 1.16 ms.
- Not checked: a physical HiDPI screen and other GPUs.

## 15. Message at the top and name of an album

On 26 December 2026 the maintainer approved two more corrections, found while those of the previous section were reviewed.

| Before | Now |
| --- | --- |
| The short message at the top of the window, such as "Link copied", was an opaque box in the middle of the window. In half a screen it covered the arrow of the next page. | It is made of the glass of the menus, in the middle of the page. It stands in line with the buttons when it has room there, and right under them otherwise. |
| With the pointer on the name of an album after an artist, the line also ran under the "·" and the spaces before it. | It runs under the name alone. |

The message fades in and out, stays as long as before, and still lets clicks through.

### Verification

- Ran the CTest suites with Qt 6.12.1. All passed.
- Ran the `message` case, `versions_ui`, `glass_ui`, `menus_ui` and `pages_ui` on the RTX 4060 Laptop GPU with OpenGL ES, on native Wayland in a headless gamescope. All passed.
- Put ten defects back one by one, such as a message over a player at the top, one that takes the clicks, or a dot that is part of the link. Each of them made a test fail.
- Looked at the message at 1892 × 1004, 939 × 1004 and 900 × 580: on the home page, over a list and its search, with the queue open, in fullscreen, in both themes, with the player at the top and at the bottom, and at both densities.
- Compared the lines of artists with those of the previous interface in the lists, the albums and the queue at 1892 × 1004 and 939 × 1004. The names are at the same place, to less than a pixel.
- Compared the resource use with that of the previous interface on the same graphics card, for 12 seconds at 1892 × 1004 with the animated glass, during playback and with a message on screen all along. The message on glass took 12.6% of one core and the opaque one 11.0%, with 169 and 172 MiB of proportional memory.
- Not checked: a physical HiDPI screen and other GPUs.

## 16. Fewer places for the player and navigation

On 26 December 2026 the maintainer asked to remove two choices of the **Layout** settings.

| Before | Now |
| --- | --- |
| The player floated at the bottom or at the top of the page, or was fixed at the bottom or at the top of the window. | A floating player is always at the bottom. A fixed one keeps both places. |
| Navigation stood on the left or on the right. | It is on the left. |

Saved preferences and theme files of an earlier version need no correction. A floating player at the top goes to the bottom, navigation goes to the left, and no warning shows.

### Verification

- Ran the CTest suites with Qt 6.12.1. All passed.
- Ran `columns_ui`, `panels_ui`, `menus_ui` and the `message`, `playerWidth`, `margins` and `neighbours` cases on the RTX 4060 Laptop GPU with OpenGL ES, on native Wayland in a headless gamescope. All passed.
- Compared the three players with those of the previous interface at 1892 × 1004 and 939 × 1004, on the home page, the library and the settings, beside the queue, and with navigation closed. The 42 pictures are the same, except for a few pixels that differ by at most 5 levels out of 255.
- Looked at the **Layout** settings at 1892 × 1004, 939 × 1004 and 900 × 580, in both themes and at both densities. In half a screen they now fit without scrolling. Took both pictures of them in [section 10](#10-the-other-screens) again.
- Put two defects back, a floating player at the top and a warning for the saved side of navigation. Each made a test fail.

## 17. The keyboard, missing lyrics and assistive tools

On 26 December 2026 the maintainer asked to correct what a last review of the interface had found: a focus that the keyboard could take out of sight, a microphone that stayed lit without lyrics, and settings that a screen reader could not follow.

| Before | Now |
| --- | --- |
| Tab reached stations and covers outside of the window, and songs under the toolbar or the player. Return then opened or played something that nobody saw. | The page, the queue and the rows of the home page move to what has the keyboard, and show the whole card or row clear of the toolbar and the player. |
| The arrows did nothing on the home page. Among songs and covers, the outline did not follow them. | They go to the closest song, cover or playlist in their direction, on every page and in every column, and the outline goes with them. |
| After a page had opened or a song had left the queue, another song could have the keyboard without an outline. | What has the keyboard always has an outline. When a song leaves a list, the one that takes its place gets it. |
| The outline of a slider was a thin line on its handle, in almost the same colour. | It stands around the handle. |
| In fullscreen, the microphone stayed lit when a song had no lyrics, and offered to hide them. | It is dimmed, and its tooltip gives the reason. A press answers with a message, such as "No lyrics are available for this track.", and the lyrics of the next song still show. |
| A screen reader could not tell which switches and choices of the settings were on, nor read the notes beside them. | It gets the name, the state and the note of each, Discord included. |

With the pointer, only the microphone looks different.

### Verification

- Ran the 39 CTest suites with Qt 6.12.1. All passed. The new `focus_ui` suite is described in the [validation guide](validation.md#automated-checks).
- Ran them with Qt 6.8.2 as well, in a Debian 13 container. That version showed what Qt 6.12 hides: when a menu closed, its button lost the outline, and Ctrl+J in fullscreen ended the program. Both are corrected, and all 39 suites pass there.
- Ran `focus_ui`, `panels_ui`, `settings_ui`, `glass_ui` and `input_ui` on the RTX 4060 Laptop GPU with OpenGL ES, on native Wayland in a headless gamescope. All passed. Twice, that compositor did not activate a window in time, before any check of the case.
- Went around the window with Tab and with Shift+Tab, 150 presses at most each time, on the home page, the library, search, a page of each kind, the four tabs of the settings, and beside the queue and the lyrics, at 1892 × 1004, 1440 × 900, 939 × 1004 and 900 × 580, with a floating and a fixed player. In the previous interface, 5967 of 21527 presses led out of sight. Now none of 20430 does.
- A separate review of the change found ten defects that the first tests had missed, such as arrows that did nothing in a new window, or a song without an outline that Return played, then four more in the first corrections. All are corrected and have a test.
- Put 82 defects back one by one. 79 made a test fail. Two others put back what Qt 6.12 does by itself, and older versions may not. The last one is a line that only makes the code clearer.
- Compared 91 pictures of the screens at rest with those of the previous interface, in both themes, at four sizes and in fullscreen. Before and after differ no more than two pictures of one interface do, except for two pixels at the edge of the waveform of a song.
- One press takes 0.1 to 0.3 ms with 300 songs or albums, and at most 4 ms when the page moves. At rest, with the animated glass on the home page during playback at 1892 × 1004, the previous interface took 10.0% to 10.1% of one core and this one 10.2%, with 178 to 230 and 178 to 232 MiB of proportional memory.
- Not checked: a real screen reader. The tests read what Qt gives to it. A physical HiDPI screen and other GPUs neither.

## 18. Glass of the player in a light theme

The first light player used an opaque surface. A first pass gave it the same blur as a menu and a shorter shadow. It passed the text contrast checks, but the 85% tint and broad blur hid almost all the colour of the covers.

The floating player now shares the lens of the toolbar and cover buttons. It samples a small margin around the player so the rim can bend the image. Darker areas get enough light for the text. Neighbouring covers remain distinct as they scroll behind the controls.

| Light Home, menu blur at `dcbfa3b` | With the lens |
| --- | --- |
| [900 × 580, compact](screenshots/visual/small/base/home-light.webp) | [900 × 580, compact](screenshots/visual/small/final/home-light.webp) |
| [1440 × 900, standard](screenshots/visual/wide/base/home-light.webp) | [1440 × 900, standard](screenshots/visual/wide/final/home-light.webp) |

### Lens verification

- `cmake --build build --parallel 4` and `ctest --test-dir build --output-on-failure --parallel 4` passed all 40 suites with Qt 6.12.1. The software renderer skips shader checks.
- Ran `glass_test`, `provider_test`, `menus_test` and `window_test` on the RTX 4060 Laptop GPU in headless gamescope, with native Wayland and XWayland. All passed on both backends. On Debian 13 with Qt 6.8.2 and Xvfb, `player`, `lens` and `glassOutlines` passed with Mesa OpenGL.
- The new colour check in `player(light)` failed with the earlier menu blur. It checks both colours 32 pixels from their join and measures how smoothly they meet. The test also checks at least 4.5:1 for the text over six solid backgrounds.
- In an isolated Wayland window, moving four covers from a live source changed the colours inside the player. With blur off, the same movement left the player unchanged. The fixed player and dark theme keep their previous rendering paths.
- Scrolled Home at 1892 × 1004 with Vulkan, twice in opposite test order. Median GPU time per frame was 2.34 and 2.23 ms with the menu blur, 2.41 and 2.22 ms with the lens. During scrolling, one frame interval exceeded 25 ms with the menu blur and three with the lens, all in the first pair of runs. No physical HiDPI display or second GPU was tested.

### Measurements of the earlier menu blur

- Ran the 39 CTest suites with Qt 6.12.1. All passed.
- Ran `glass_ui`, `menus_ui`, `window_ui` and `panels_ui` on the RTX 4060 Laptop GPU with OpenGL ES, on native Wayland in a headless gamescope. All passed.
- The new `player` case measures each word of the player over six plain colours that fill the page, such as black, red and yellow. All keep at least 7.3:1, and the title 14:1.
- Put five defects back one by one, such as a glass that shows another part of the page, or one that is too thin. Each of them made that case fail.
- Compared five pages of the dark theme with those of the previous interface on the graphics card. They differ no more than two runs of one interface do.
- Looked at the player over covers, titles and lists at 1892 × 1004, 1440 × 900 and 939 × 1004.
- While the home page scrolls at 1892 × 1004, one frame takes 2.50 ms of the graphics card, against 2.10 ms for the opaque card and 2.61 ms for the player of the dark theme. No frame was late.
- Took the picture of dark artwork in a light window in [section 5](#5-component-pass-and-matched-captures) again.
- The same measure tells a limit of the dark player, which is as before. Over a white cover, its title keeps 6.2:1, the artist 3.6:1 and the times 2.6:1.
- Not checked: a physical HiDPI screen and other GPUs.

## 19. Keyboard and accessibility follow-up

On 27 December 2026 we repeated the review with a 65-track test library and two versions of Qt.

| Finding | Change |
| --- | --- |
| A hidden lyrics panel could strand Tab. A card or a retry button that reappeared could pull a scrolled page back to its old position. | Tab and Shift+Tab leave the hidden container. Moving to another control or scrolling that view cancels the return. The queue can scroll independently. |
| A Japanese title and artist needed more height than the Home row allowed. The bottom of the artist's outline was cut off. | The text can use some of the space between the title and cover. Card and row sizes stay fixed. |
| Between a Home refresh and the next frame, Return could still open a removed album or playlist, or play a removed song or station. | Shelf items stop accepting input as soon as their model index becomes invalid. |
| Qt 6.8 reported a zero upper limit for a 200-second song. The default accessibility actions moved the handle without seeking. | The slider reports its full range and offers one action in each direction. Each step seeks five seconds, with either the standard bar or a waveform. |
| The light player's shadow tripped a check written for a player without a shadow. | The test checks the page colour through the two layers of the shadow at the rounded corners. The tolerance remains one level per RGB channel. |

### Verification

- All 40 CTest suites passed on Arch Linux with Qt 6.12.1 and on Debian 13 with Qt 6.8.2. Both software runs skipped 11 opt-in cases and eight shader cases. Qt 6.8 also skipped one grid reuse case. See the [automated checks](validation.md#automated-checks).
- Both CI jobs exposed a timing issue in `freshShelves`. With `QT_QPA_UPDATE_IDLE_TIME=22`, all five attempts on each Qt version failed before the fix. The test now waits for the replacement items to appear before navigating again. It passed 70 runs across both versions with the delay set to 0, 5, 11, 22 and 45 ms. A separate `removedShelfItem` case presses Return immediately after removal, before the next frame, for all four item types.
- A local driver repeated the demo checks from section 17 in 256 passes. Across 20,430 Tab and Shift+Tab presses, no target was hidden or clipped. With 65 test tracks on a disposable Music Assistant 2.11.0 server, the same driver checked Home, Albums, an album and Tracks at 1440 × 900 with a floating player and at 939 × 1004 with a fixed player. Six visits to the Japanese artist link were clipped before the change. All 1,736 presses passed afterwards. Escape returned the outline from the track menu to the same song.
- `liveShelves`, `liveMediaActions` and `liveLyrics` passed against that server. They covered recommendations, artist and album links, favorites, removing one of three queue entries for the same track, and timed, plain and missing lyrics. Playback used a Sendspin null output.
- `settings_ui` checked the Discord group, its switches, their state and explanatory text through Qt accessibility. `analysis_ui` checked the slider in floating and compact fixed layouts. A separate driver invoked both actions during playback on Music Assistant 2.10.16 and read back the active queue position after each. The isolated server could not fetch the Smart Fades model. The driver tested the standard fallback and supplied a synthetic envelope for the two waveform runs. Server analysis was outside that check.
- On the RTX 4060 Laptop GPU in headless gamescope, 17 UI suites passed with native Wayland. The search suite needed a second run after the first run failed during window setup. The focus, focus restoration, settings, provider and analysis suites also passed under XWayland. All eight shader cases ran on Wayland. The analysis test executable now bundles the shaders it was missing in its first GPU run. The corner check also passed with Mesa under Xvfb.
- On the Hyprland desktop, `sillage --smoke` completed under both native Wayland and XWayland with NVIDIA OpenGL and no QML diagnostics. Both runs logged a desktop portal warning about an already associated application ID. In a separate stress test with three demo processes sharing one CPU core, six of nine runs logged errors creating Home delegates. After waiting for pending QML objects before advancing the smoke test, all 12 runs were clean.

### Remaining checks

- [Media actions](validation.md#media-actions-on-music-assistant) still need the new three-state preference in the Music Assistant adapter for [#27](https://github.com/Leto50/sillage/issues/27).
- [Fullscreen review](immersive.md) records the owner's decisions, including the 1.6:1 clear-queue question on one orange cover. The five recordings remain available. The first four predate the fourth review. [#33](https://github.com/Leto50/sillage/issues/33) requires final visual approval.
- This pass used Qt's accessibility interfaces. It did not exercise a spoken screen reader, physical audio, a physical HiDPI display, a standalone Xorg session or another GPU.
