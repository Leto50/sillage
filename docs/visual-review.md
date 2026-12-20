# Visual review for [#10](https://github.com/Leto50/sillage/issues/10)

## Direction

The [Cider album](https://cider.sh/client/album.webp), [artist](https://cider.sh/client/artist.webp) and [immersive](https://cider.sh/client/immersive.webp) views show how artwork can establish hierarchy while navigation and the queue stay readable. The [legacy sidebar](https://github.com/ciderapp/Cider/blob/main/src/renderer/views/components/sidebar.ejs) also keeps draft search close to navigation. These are comparison points only. Sillage keeps its own layout, controls, assets and theme contract.

Sillage's [fullscreen player](immersive.md) sets the visual direction. Its artwork dissolves towards the lyrics, the track title leads the controls, and the queue rests directly on the scene. The narrow screenshot below shows the same composition at the minimum window size for comparison. No changes to the fullscreen shaders or choreography were needed.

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

- The toolbar gradient hid the top of the artwork. The stage now carries more colour through the header, using the existing blur pass and preserving the 18% maximum artwork opacity. The artist remains a circular portrait. Demo links now carry the same artwork and credits as library items.
- Home and library headings occupied a full player height. Shared page typography and shorter heading space expose more artwork. Search results and the track library use the same title scale. Tighter sidebar spacing leaves room for playlists.
- Thin outlines around every control competed with keyboard focus. Secondary borders are quieter, active buttons have a tinted fill, and the keyboard ring follows circular portraits. The linked artist credit is larger on detail pages.
- A narrow player could leave only two characters of the title. Transport buttons and outer margins now yield space first. The title and artist take priority over the thumbnail and secondary album link. The floating bottom player fades the scrolling content behind it. The fixed player retains its own strip.
- The queue still overlays content through 1120 px and reserves space above that breakpoint. The narrow plate intentionally shows the page continuing behind the panel. Scrolled settings now share the same top clearance as other pages so controls cannot scroll underneath the toolbar or top player.

## Validation and limits

The [silent recording](screenshots/visual/motion.mp4) follows the demo from home to search, the playlist chooser, settings and fullscreen. Around 8 seconds, watch the right edge of the artwork soften towards the words. The queue opens, the artwork changes, then the driver selects reduced motion and finally turns motion off. FFmpeg recorded the isolated Xvfb display at 24 fps and scaled it to 960 × 600. Use it to review transitions, not as a frame-time benchmark.

- The demo was also launched with the Wayland and XCB plugins on Hyprland. Qt reported NVIDIA RTX 4060 Laptop GPU on both. These were startup and rendering checks. The complete comparison sequence ran on Xvfb. Standalone Xorg, other GPUs and HiDPI were not tested.
- A separate read-only Music Assistant session loaded native recommendations, artwork and playlists. No private captures are included. Catalog fallback, queue reordering and removal, playlist edits, Discord states and missing analysis use the existing scripted tests. The demo review included the playlist editor, Discord preview, track analysis and waveform, both player positions and styles, and blur off. No live edits, Discord publishing or audio changes were exercised.
- After two seconds of settling, a single three-second idle sample of the default 1320 × 820 Release demo under Xvfb recorded 263.3 MiB RSS, 192.4 MiB PSS and no additional CPU ticks with `python tests/measure.py PID --seconds 3`. This is a spot check only.
