# Sillage visual inventory and fullscreen token map · [#10](https://github.com/Leto50/sillage/issues/10)

This is a source audit and a proposed mapping. The baseline is [main at baa15e5](https://github.com/Leto50/sillage/tree/baa15e5/ui). It excludes the withdrawn redesign and the unreviewed local dock experiment. The fullscreen renderer, its interactions and its geometry are the reference. No layout decisions or visual approvals are recorded here.

## 1. Inventory

Each row names the visible elements first and the QML files that own them second. File names omit the `.qml` extension. Shared components are listed once and can occur on several screens.

| Area | Elements and states | Owners |
| --- | --- | --- |
| Window | Glass surface, colour palette, page transition, navigation and panel reveal, resize handle, transient notice, focus restoration | Main, PageGlass |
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
| Settings | Welcome, output, style, progress, position, sidebar, density, theme, swatches, typography, colours, artwork, blur, motion, diagnostics, defaults and credits | Preferences, SettingChoice, Field |
| Integrations | Server, credentials, trust, certificate comparison, local audio, presence controls, presets, templates, preview, status and reset | MusicAssistantSettings, CertificatePrompt, DiscordSettings |
| Fullscreen | Artwork, dissolve, focus veil, fallback, resting and expanded card, output popup, mode group, time, stop after current, exit, idle, queue and lyrics | ImmersivePlayer, ImmersiveArtwork, ImmersiveCard, ImmersiveQueue, TimeLeft |
| Shared presentation | Text, icon and text buttons, focus, tooltips, scroll thumb, wheel and keyboard movement | LabelText, ActionButton, GlassButton, ThemeScrollBar, WheelScroll |

**Non-visual owners.** `T.qml` resolves the theme. `Navigation.qml`, `PlaylistStore.qml`, `SearchStore.qml` and `ThemeScrollAnchor.qml` supply state and restoration. `Demo.js`, `Search.js` and `qmldir` supply data, search helpers and registration. None receives a visual style. The implementation adds three consumers of the reference styles, `DockGlass.qml`, `PageGlass.qml` and `PanelButton.qml`.

## 2. What fullscreen actually defines

[The token source](../ui/T.qml) has one shared set of names. The `immersive` flag changes selected values. The same role must remain legible on a user theme. Keep the flag scoped to fullscreen.

| Role | Actual token and fullscreen value | Use outside fullscreen |
| --- | --- | --- |
| Primary and secondary text | `T.text` white, `T.dim` white at 72% | Use the resolved theme values. Avoid multiplying the dim colour by another 72%. |
| Selected control | `T.mark` uses `theme.litAccent` | Use `T.mark` for a toggled icon, heart or current mode. Preserve its state in the accessible label. |
| Interactive colour | `T.accent` white, `T.ink` #111216 | Use this pair for filled primary actions. Keep the accent distinct from the selected-state role. |
| Opaque surface and light overlay | `T.surface` #1d1e22, `T.shade` dark at 24% | Use a readable surface for menus and controls over sharp detail. Resolve the local theme first. |
| Hover, border, groove | `T.hover` and `T.line` white at 10%, `T.groove` white at 28% | Hover, divider and unplayed range have separate roles even where values coincide. |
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
| [GlassButton](../ui/GlassButton.qml) | `T.pill`, `2 × T.border` focus ring, hover adds 0.2 alpha to a fill or uses `T.hover` over glass. | Single icon over artwork. The button alone does not render refraction. |
| [Track](../ui/Track.qml) and [ImmersiveQueue](../ui/ImmersiveQueue.qml) | Current title `T.body + 8`, next `T.body + 3`, both DemiBold. Cover starts at `T.track − T.gap` and grows by `1.5 × T.gap`. | Emphasis of current versus upcoming. Growth and distance fading depend on available space and browsing state. |
| [LyricsPanel](../ui/LyricsPanel.qml) and [LyricLine](../ui/LyricLine.qml) | Fullscreen size bounded by `T.heading` and 74 px. Secondary size 70%. Resting scale 0.91, hovered 0.94, sung 1. Focus marker `3 × T.border`. | Timed lyrics only. Word highlighting needs supplied word boundaries. |
| [ImmersiveArtwork](../ui/ImmersiveArtwork.qml), [soften](../shaders/soften.frag), [immersive](../shaders/immersive.frag) | Sharp artwork, soft palette, frosted copy, focus veil, directional dissolve and separately positioned glass panes. Track change uses InOutSine over `2 × T.slow` or `T.fast`. | Renderer and behaviour, not colour tokens. Use only where artwork supplies the background. Keep the continuous phase and focus veil specific to the scene. |

## 3. Apply the reference by element

**Shared** means the baseline already uses the component or role. **Adopt** identifies the proposed transfer. **Retain** identifies a browsing-specific need with no direct fullscreen equivalent. Each decision applies to the element in its existing position.

### Window, navigation and controls

| Element | Decision and exact mapping | Reference or boundary |
| --- | --- | --- |
| Window, sidebar, page and top fade | Retain `T.bg`, `T.rail`, `T.topShade`, `T.artShade` | Fullscreen has no sidebar or page frame. |
| Page artwork and missing artwork | Use the fullscreen atmosphere at phase zero. Use a 32 × 32 palette of local colours for detail pages and derive the fallback from the theme accent and background. | Keep captions readable while artwork is missing. Avoid a continuously animated browsing background. |
| Sidebar toggle, back, forward, refresh, close and expand | Adopt GlassButton on artwork, with `T.pill`, `T.icon`, `T.text`, `T.hover`, `2 × T.border` and `T.focusRing`. | Use the exit control as reference. On flat surfaces use ActionButton and `T.muted` when unavailable. |
| Queue, lyrics and outputs in both toolbars | Adopt mode switch colours `T.dim` → `T.mark`. Use the same audio-lines, microphone and device glyphs at `T.icon`. | Show the open mode consistently. An active output device and an open output picker are different states. |
| Home, library destinations and settings | Adopt the switcher's `T.mark` for the active glyph, `T.text` for its label, `T.dim` for inactive glyphs, `T.hover` for pointer feedback. | Keep a persistent selection and a separate keyboard ring. |
| Group labels, product name and connection state | Adopt QueueHead's DemiBold `T.body` for labels and the card's `T.body + 4` for the name. Use `T.small` and `T.dim` for status. | Keep the product icon unchanged. |
| Sidebar playlists, new playlist and resize handle | Shared Cover and `T.body` text. Adopt `T.mark` for selection, `T.dim` for plus. Retain `T.line` and `T.focusRing` for the handle. | Keep current drag limits and tooltip on truncation. |
| Panel surface, title, reveal and page entry | Retain `T.rail` and `T.heading`. Adopt the mode group's coordinated opacity with `T.fast`, movement with `T.slow` and `T.curve`. | Preserve overlay and docked geometry. Keep focus during panel changes. |
| Notice, menu and popup | Shared output-popup roles `T.surface`, `T.line`, `T.border`, `T.pad`, `T.text`. Adopt popup radius `1.6 × T.radius` for transient panels. | Keep notices readable without blur. Preserve their existing duration. |
| Scroll thumb, wheel and focus | Shared ThemeScrollBar with `T.sliderWidth + 2`, `T.dim` → `T.text`, `T.fast`. Retain ThemeScrollAnchor. | WheelScroll's queue snapping belongs to the queue. Do not steal normal list scrolling. |

### Home, library, media and search

| Element | Decision and exact mapping | Reference or boundary |
| --- | --- | --- |
| Page titles, collection titles, settings title | Retain `T.title`, `T.family`, bold and `T.text`. | Fullscreen has no page title. Its responsive lyric size belongs to lyrics. |
| Shelf, section, result group and album rail headings | Shared `T.heading`, `T.text`. Adopt the queue's secondary `T.dim` and `T.small` for provenance, counts and subtitles. | Keep recommendation order, source labels and list, grid or row choices. |
| Arrows, see all, retry and create | Adopt `T.icon`, `T.row`, `T.dim` → `T.text`, `T.hover`, `T.focusRing`, `T.muted`. Use `T.accent` for text links. | Use the switcher's clear states. Do not mark one-shot actions as selected. |
| Album, station, playlist and artist artwork | Shared Cover, `T.radius`, `T.line`, `T.border`, `T.slow`. Retain circular portraits, fallback glyph, `T.coverScale`, `T.fast`. | Use local artwork fade. Keep directional dissolve for a scene with adjacent text. |
| Card title, credits and actions | Adopt card hierarchy using `T.body` DemiBold, `T.small` in `T.dim` for credits. Use GlassButton on the cover for play and overflow. | Preserve artist links, keyboard discovery and the round focus outline on portraits. |
| Album, artist and playlist detail | Retain title scale capped at `T.title`. Adopt `T.body` credits and `T.small` secondary metadata from the card and time labels. | Type, year, count and read-only state remain visible. Use Transport's play and shuffle glyphs. |
| Track and search rows | Shared Track. Adopt queue hierarchy with `T.text` DemiBold title, `T.dim` credits, number and duration, `T.mark` current indicator. | Preserve row height, alternating rows where needed, numbered gutter, long-title tooltip and linked columns. |
| Play, add, favorite, dislike, more | Adopt the card's play, heart, filled heart and ellipsis icons. Use `T.text`, `T.mark`, `T.hover`, `T.focusRing` and `T.tooltipDelay`. | Keep slots stable while revealing actions on hover or keyboard focus. Preserve capability checks. |
| Artist, album and origin links | Shared MediaCredits and MediaLink, `T.dim`, `T.accent`, `T.focusRing`. | Keep underline on hover or focus, plain text when unlinked, full accessible names. |
| Context menu and subchoices | Shared MediaMenu, `T.surface`, `T.line`, `T.text`, `T.hover`, `T.muted`, `T.focusRing`, `T.fast`. | Preserve keyboard, context click, queue moves, playlist edits and destination restrictions. |
| Song release, play, share and lyrics | Adopt the card title/credit contrast, `T.small` and `T.dim` for release and duration, `T.mark` for a toggled mode. | Share is a one-shot action. Preserve copy feedback. |
| Detail sections, people and credits | Retain SectionCard's `T.surface`, `T.line`, `T.pad`. Adopt QueueHead's label weight, `T.body` names, `T.small` roles, `T.dim` attribution. | Keep initials, portrait, role badges and source links. |
| Tempo, key, Camelot, provider and quality | Adopt TimeLeft's medium-weight value with `T.text`, labels and notes in `T.small` / `T.dim`. | Preserve unavailable markers and analysis provenance. |
| Search input, magnifier and clear | Retain Field with `T.row`, `T.body`, `T.text`, `T.dim`, `T.hover`, `T.focusRing`. Use `T.icon` for actions. | No fullscreen input field exists. Preserve text selection and editing keys. |
| Suggestion popup and selected result | Adopt output popup surface and radius, queue-row title and credit roles, `T.hover` for highlight and `T.focusRing` for keyboard selection. | Keep draft and committed search independent. |
| Query, category, closest match and results link | Retain `T.heading` for query and closest match. Adopt switcher `T.mark` for chosen category, `T.dim` for inactive labels and counts. | Preserve category limits, artwork, play and menu actions. |
| Loading, stale, empty, unsupported and failure states | Adopt LyricsPanel's `T.dim` explanations and ActionButton retry using `T.text` with `T.focusRing`. | Retain readable failure details and distinguish empty data from a failed request. |

### Playback, queue, lyrics and outputs

| Element | Decision and exact mapping | Reference or boundary |
| --- | --- | --- |
| Floating player | Adopt the ImmersiveCard radius `2 × T.radius` and original glass effect where contrast and blur allow. Retain `T.surface`, `T.line`, `T.border` as fallback. | Keep the user's surface and a safe opaque path for light themes, no blur and software rendering. |
| Fixed player and placement | Retain `T.surface`, `T.dock`, `T.playerSpace`, `T.pageTop`, `T.pageBottom`. | No page sits underneath a fixed player. Preserve both positions. |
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

The implementation follows the inventory above. The floating player uses the fullscreen glass and softening shaders with a stationary sample of the page behind it. The fixed player, software path, disabled blur and themes with dark text use an opaque surface. Queue, lyrics and outputs use the same sidebar colour as navigation. The centre uses the stationary folds and grain of the fullscreen scene. On detail pages, the cover determines whether the text and icons on the glass are light or dark. The same cover keeps its tonal range across light and dark windows. The glass limits brightness for legibility and refracts light along the bevel. The navigation, media actions, search selector, dialogs and settings share focus, icon and selection roles. The regular queue keeps separate artist and album lines because combining them truncated both credits.

The previous narrow detail view lost its title and actions behind the panel. Its content now uses the remaining width, with icon-only playback controls when the labels would crowd the credits. The panel and player retain their positions. The fullscreen QML files and shader sources match the baseline.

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

A temporary Qt driver ran the same demo sequence on the baseline and working copy under Xvfb with Mesa llvmpipe. Qt captured the window at native size. The [silent recording](screenshots/visual/motion.mp4) shows the working copy at 24 fps, encoded at 960 × 600. It includes fullscreen, reduced and disabled motion and player variants. It is not a performance measurement.

Two additional 1440 × 900 captures check [dark artwork in a light window](screenshots/visual/wide/final/album-window-light.webp) and [bright artwork in a dark window](screenshots/visual/wide/final/album-window-dark.webp). After each album loaded, a three-second idle sample with `python3 tests/measure.py PID --seconds 3` recorded no additional CPU ticks. RSS stayed at 276.7 MiB and 274.0 MiB respectively under Xvfb with software OpenGL. This sample covers idle time only. Artwork changes and hardware GPU cost still need profiling.

- Ran `cmake --build build --parallel 4`, `ctest --test-dir build -j4 --output-on-failure` and `git diff --check`. All 18 suites passed after updating the overflow test to check the SVG and its accessible hint. Added checks for slider handles, title clearance narrow panel geometry, sidebar colour, artwork selection and fallback.
- The software suite covers foreground choice and theme independence. To check the actual shader output and a change of covers, run `QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a dbus-run-session -- ./build/provider_test pageGlassRendering` with `QT_QUICK_BACKEND` unset. This check uses Mesa OpenGL under Xvfb.
- An earlier demo driver also ran on Hyprland with the Wayland and XCB plugins on an NVIDIA GeForce RTX 4060 Laptop GPU. The latest startup checks used 939 × 1004. Standalone Xorg, HiDPI and other GPUs remain unverified.
- An isolated Music Assistant startup with local playback disabled loaded playlists, recommendations and artwork. Private data is excluded. No live edits, audio output changes or Discord publishing were tested.
- This pass leaves scrolling content behind the floating player and may elide long metadata in narrow lists. Custom theme contrast, sustained GPU cost, and final layout review remain open. No new queue actions were introduced.
