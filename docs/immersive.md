# Fullscreen player review

[Issue #33](https://github.com/Leto50/sillage/issues/33) needs owner review before closure. See the [controls](../README.md#use-and-customize) and [rendering architecture](architecture.md#fullscreen-player).

## Recordings

These silent MP4 files show the running Qt Quick window. A temporary Qt Test driver captured window frames with `grabWindow()` and piped or saved them for FFmpeg. The review copies are scaled down and encoded at 30 fps. A slow readback can repeat a frame. Use the separate timing run below for frame pacing.

| Recording | Original surface | What to check |
| --- | --- | --- |
| [Full motion](screenshots/immersive/full.mp4) | 1920 × 1080 | Blue, red, light and teal artwork. Timed words, moving fields, dissolves, a gap, queue, plain and absent lyrics, missing artwork. |
| [Full motion without blur](screenshots/immersive/clear.mp4) | 1920 × 1080 | The same initial blue artwork and moving palette with a sharp feather. |
| [Reduced motion](screenshots/immersive/reduced.mp4) | 1280 × 960 | Short fades without looping movement or animated scrolling. |
| [Motion and blur off](screenshots/immersive/portrait.mp4) | 960 × 1280 | Top artwork fading down towards the lyrics. Track and line changes are immediate. |
| [Music Assistant playback and seek](screenshots/immersive/wayland.mp4) | 1920 × 1080 at 2× | Real local playback, collapsing transport, line timing, keyboard seek and continued playback. |

The first four runs used a scripted source, Sillage demo artwork and synthetic LRC. The word starts in the first two recordings are explicit enhanced LRC tags. The server run used line timing. The recordings were made during development. The portrait recording includes the final change to fade partially clipped lyric rows. The earlier landscape recordings predate that adjustment and the final hover styling.

## Comparison with Sonoma

The owner's 1920 × 1080 reference shows the queue beside HIGH and MIGHTY COLOR's *東京ナイト*. In that image the subject sits near the first quarter of the screen, the right side of the picture disappears before the queue at about 56% of the width, and the resting title strip is roughly 460 × 70 pixels. Successive views of the running Cider window also showed broad colour fields moving behind the queue while the subject remained legible. The [public Cider repository](https://github.com/ciderapp/Cider) documents the legacy v1 client. The visual comparison used the supplied image and running application. No Cider code, artwork or captures are included.

Compare the blue and teal passages and the queue around 18 seconds in the full-motion recording. The artwork extends from the screen edge to 56% of its width, the text starts at 55.5%, and the resting strip is 460 × 70 at standard density on this screen. The pattern loses detail progressively towards the lyrics. The no-blur recording retains texture until it fades. Sillage uses its own queue rows, theme colours and action set. The requested Madeon lyric screenshot was unavailable, so the typography comparison uses the issue description. The owner still needs to judge the overall motion, blend and lyrics.

## Linux checks on 18 December 2026

- Release build on Arch Linux with Qt 6.12.1, Hyprland 0.57.2, native Wayland and NVIDIA OpenGL ES 3.2 on an RTX 4060 Laptop GPU, driver 620.85.02. Hyprland reported fullscreen on a virtual output. At 2×, Qt moved from maximized 932 × 464 logical pixels to fullscreen 960 × 540 and returned to maximized while playback continued. The virtual output was removed. Use an isolated compositor for future display layout checks. Changing even a virtual output can reposition physical displays in an active session.
- A disposable loopback Music Assistant 2.11.0 server indexed the FLAC files from `tests/lyrics-fixture.sh` with demo artwork. Sendspin CLI 1.0.1 played to a dedicated PipeWire-Pulse null sink. Its monitor recorded 139,200 stereo frames at 48 kHz with a positive peak of 7,986 in signed 16-bit samples. At playback second 7, Down and Enter selected the line at second 26. The server reported 26.46 and 29.46 seconds, and the player was still advancing at second 34 after exit.
- The separate `build/test-bin/tests liveLyrics` test passed on that server. The four measured line updates followed the playback estimate by 1, 9, 3 and 9 ms. These are software timing observations. No acoustic latency was measured.
- `build/provider_test immersivePlayer` exercised both docks under Qt's offscreen software renderer and on XCB under Xvfb with Mesa llvmpipe. A 1440 × 840 XCB window and an 800 × 800 software window were inspected. The software path uses a static gradient feather. Physical Xorg, other GPUs, screen readers and physical speakers remain untested.

## Resource sample

An independent Qt driver loaded the production QML with a scripted playing track and synchronized lyrics. It kept the window on the 60 Hz Wayland output at 2×, used the same image and process throughout, and sampled each state once for 5.7–6.3 s after a settling period. No video capture ran during these samples. CPU is the change in process ticks from `/proc/PID/stat` divided by elapsed time and ticks per second, expressed as a percentage of one logical CPU. RSS and PSS come from `smaps_rollup`. GPU memory is the per-process framebuffer reading from `nvidia-smi pmon -s um` at the end of each interval. GPU busy is the **whole device** average from `nvidia-smi` every 500 ms. Other desktop workloads were active and the per-process utilization counter often returned no value. Do not infer the cost of blur from the device percentage.

| View | Blur | CPU | RSS / PSS MiB | GPU MiB | GPU busy | Frame swaps |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Normal player before entry | On | 0.16% | 288.8 / 136.2 | 51 | 13.9% | 6 |
| Full motion | On | 6.51% | 302.1 / 149.2 | 67 | 31.5% | 378 |
| Full motion | Off | 6.13% | 302.3 / 149.4 | 75 | 38.8% | 343 |
| Reduced | On | 0.18% | 306.3 / 153.4 | 75 | 26.4% | 10 |
| Reduced | Off | 0.32% | 306.3 / 153.4 | 75 | 31.7% | 12 |
| Off | On | 0.18% | 310.3 / 157.4 | 75 | 25.9% | 10 |
| Off | Off | 0.32% | 310.3 / 157.4 | 75 | 31.2% | 10 |
| Normal player after exit | Off | 0.35% | 310.3 / 157.4 | 59 | 22.3% | 6 |

With full motion, successive `frameSwapped` timestamps had a median / 95th percentile of 16.66 / 17.26 ms with blur and 16.68 / 17.18 ms without it. Neither short sample contained an interval over 25 ms. The other modes update on demand, so the time between swaps includes intentional idle time. GPU memory decreased after exit, while resident memory stayed above the initial sample. This run does not establish long-term memory behaviour or jank during network loads.

## Translation notes

The fullscreen player uses `qsTr` for its new labels. The shared transport, volume, queue and output components also supply their own translatable strings. Suggested translations for the fullscreen actions are below.

| English | Français |
| --- | --- |
| Fullscreen player (F11) | Lecteur plein écran (F11) |
| Exit fullscreen player (Esc) | Quitter le lecteur plein écran (Échap) |
| Show lyrics (Ctrl+L) | Afficher les paroles (Ctrl+L) |
| Hide lyrics (Ctrl+L) | Masquer les paroles (Ctrl+L) |
| Focus on lyrics | Agrandir les paroles |
| Show artwork and lyrics | Afficher la pochette et les paroles |
| Show queue | Afficher la file d’attente |
| Hide queue | Masquer la file d’attente |
| Audio output | Sortie audio |
| Nothing playing | Aucune lecture |
