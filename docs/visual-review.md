# Visual review for [#10](https://github.com/Leto50/sillage/issues/10)

## Direction

The [Cider album](https://cider.sh/client/album.webp), [artist](https://cider.sh/client/artist.webp) and [immersive](https://cider.sh/client/immersive.webp) views show how artwork can establish hierarchy while navigation and the queue stay readable. The [legacy sidebar](https://github.com/ciderapp/Cider/blob/main/src/renderer/views/components/sidebar.ejs) also keeps draft search close to navigation. These are comparison points only. Sillage keeps its own layout, controls, assets and theme contract.

Sillage's [fullscreen player](immersive.md) sets the visual direction. Its artwork dissolves towards the lyrics, the track title leads the controls, and the queue rests directly on the scene. The browsing player adapts the curved rim and shadow to a horizontal strip. The fullscreen scene, its 420 px card limit and its shader remain as on main.

## Matched captures

**Left** shows main at `baa15e5`. **Right** shows the revised UI. Each column retains the original pixel dimensions. A temporary Qt driver opened the same views in the Release demo under Xvfb with Mesa llvmpipe and captured the window via `grabWindow()`. The stationary virtual pointer can reveal an action or a tooltip. The fullscreen scene was kept at the comparison size.

| Rows from top to bottom | 900 × 580 | 1440 × 900 |
| --- | --- | --- |
| Home, album library | [Narrow](screenshots/visual/small-library.webp) | [Wide](screenshots/visual/wide-library.webp) |
| Album opened from a credit, artist, album with queue | [Narrow](screenshots/visual/small-details.webp) | [Wide](screenshots/visual/wide-details.webp) |
| Draft suggestions, categorized results | [Narrow](screenshots/visual/small-search.webp) | [Wide](screenshots/visual/wide-search.webp) |
| Track menu, playlist chooser | [Narrow](screenshots/visual/small-actions.webp) | [Wide](screenshots/visual/wide-actions.webp) |
| Lyrics panel, fullscreen lyrics, fullscreen queue | [Narrow](screenshots/visual/small-playback.webp) | [Wide](screenshots/visual/wide-playback.webp) |

## Findings and changes

- The home heading and equal-sized rows gave every shelf the same weight. The opening horizontal shelf now names the page and presents its items as panoramas with playback and menu actions beside the image. One selection fills the available width. The counter, arrows and background follow the selected item. History stores the selection index so resizing preserves it. The producer retains control of order, provenance and list or grid layouts.
- Album, artist and playlist pages now pair a larger image with vertically centred type. The right edge of the artwork dissolves towards the credits, as in fullscreen. On album pages a track number replaces the repeated cover and becomes a play button on hover or focus. The page title identifies the album once and individual artist credits remain actionable. Demo links carry artwork and credits through navigation.
- The portrait shader softens the trailing edge when blur is enabled. The software path displays the square crop. Instead of confining colour to each card, the navigation, page and panel sample a single soft copy of the active artwork. The sampling positions stay aligned as the panel opens.
- Sillage and the connection state now sit above search. Navigation and panel controls rest directly on the backdrop. Keyboard focus follows circular portraits in the library. Results and library titles share a type scale.
- The [player views](screenshots/visual/players.webp) show floating bottom, floating top, fixed top, fixed bottom and floating without blur. The floating player draws its glass from the scrolling page. The fixed player has no page underneath and samples the soft backdrop. Both use the fullscreen transport icons and visible seek handle. With blur off the controls sit on a solid theme surface.
- The previous title could overlap the transport when opening the queue. Its width now follows the free space next to the artwork and menu. Below 890 px of player width, the same progress control moves from under the centre buttons to the whole available width. Narrow layouts give the title and artist priority over the thumbnail and secondary album link.
- The queue still overlays content through 1120 px and reserves space above that breakpoint. On narrow album, artist and playlist pages the content now fits beside the panel while the floating player keeps its full width below or above it. This keeps the title, credits and action row accessible at 900 × 580. The queue button in the dock also shows when the queue is open. Scrolled settings now share the same top clearance as other pages so controls cannot scroll underneath the toolbar or top player.

## Validation and limits

The [silent recording](screenshots/visual/motion.mp4) follows the demo from home to search, the playlist chooser, settings and fullscreen. Around 8 seconds, watch the right edge of the artwork soften towards the words. The queue opens, the artwork changes, then the driver selects reduced motion and turns motion off before displaying playlist, track and layout variants. FFmpeg recorded the isolated Xvfb display at 24 fps and scaled it to 960 × 600. Use it to review transitions, not as a frame-time benchmark.

- The demo driver also stepped through the views with the Wayland and XCB plugins on Hyprland. Qt reported NVIDIA RTX 4060 Laptop GPU on both. The matched comparisons and recording used Xvfb. Standalone Xorg, other GPUs and HiDPI were not tested.
- Earlier in this PR, a separate read-only Music Assistant session loaded native recommendations, artwork and playlists. No private captures are included. Catalog fallback, queue reordering and removal, playlist edits, Discord states and missing analysis use the existing scripted tests. The demo review included the playlist editor, Discord preview, track analysis and waveform, both player positions and styles, and blur off. No live edits, Discord publishing or audio changes were exercised.
- Before restoring fullscreen, after two seconds of settling, a single three-second idle sample of the default 1320 × 820 Release demo under Xvfb recorded 264.8 MiB RSS, 179.6 MiB PSS and no additional CPU ticks with `python tests/measure.py PID --seconds 3`. This is a spot check only.
