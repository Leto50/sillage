# Fullscreen player review

[Issue #33](https://github.com/Leto50/sillage/issues/33) needs owner review before closure. See the [controls](../README.md#use-and-customize) and [rendering architecture](architecture.md#fullscreen-player).

## Recordings

These silent MP4 files show the running Qt Quick window. A temporary Qt Test driver captured window frames with `grabWindow()` and piped or saved them for FFmpeg. The first four ran on the GPU inside a headless gamescope. The review copies are scaled down and encoded at 30 fps. A slow readback can repeat a frame. Use the separate timing run below for frame pacing.

| Recording | Original surface | What to check |
| --- | --- | --- |
| [Full motion](screenshots/immersive/full.mp4) | 1920 × 1080 | Blue, red, light and teal artwork. Timed words, moving fields, dissolves, a gap, queue, plain and absent lyrics, missing artwork. |
| [Full motion without blur](screenshots/immersive/clear.mp4) | 1920 × 1080 | The same initial blue artwork and moving palette with a sharp feather. |
| [Reduced motion](screenshots/immersive/reduced.mp4) | 1280 × 960 | Short fades without looping movement or animated scrolling. |
| [Motion and blur off](screenshots/immersive/portrait.mp4) | 960 × 1280 | Top artwork fading down towards the lyrics. Track and line changes are immediate. |
| [Music Assistant playback and seek](screenshots/immersive/wayland.mp4) | 1920 × 1080 at 2× | Real local playback, collapsing transport, line timing, keyboard seek and continued playback. |

The first four runs used a scripted source, Sillage demo artwork and synthetic LRC. The word starts in the first two recordings are explicit enhanced LRC tags. They show the scene after the first owner review. The server run used line timing and predates that review, so use it for playback and seeking, not for the look of the scene.

## Comparison with Sonoma

The owner's 1920 × 1080 reference shows the queue beside HIGH and MIGHTY COLOR's *東京ナイト*. In that image the subject sits near the first quarter of the screen, the right side of the picture disappears before the queue at about 56% of the width, and the resting title strip is roughly 460 × 70 pixels. Successive views of the running Cider window also showed broad colour fields moving behind the queue while the subject remained legible. The [public Cider repository](https://github.com/ciderapp/Cider) documents the legacy v1 client. The visual comparison used the supplied image and running application. No Cider code, artwork or captures are included.

Compare the blue and teal passages and the queue around 18 seconds in the full-motion recording. The artwork is centred on the first quarter of the screen, above the title card, and dissolves before 54.5% of the width. The text starts at 56%, and the resting strip is 460 × 70 at standard density on this screen. The no-blur recording retains texture until it fades. Sillage uses its own action set and toolbar. The requested Madeon lyric screenshot was unavailable, so the typography comparison uses the issue description.

### First owner review

The owner found the queue panel and the filled lyric hover inelegant, asked for a livelier background, and then asked for design and elegance before imitation. The reference now informs the mood only. These decisions follow from looking at the Sillage scene itself.

| Element | First version | Now |
| --- | --- | --- |
| Background | One averaged, almost grey tint | Folds of the artwork's own colours, kept dark enough for white text. Dark yellows lean to bronze instead of olive. |
| Queue | Tinted panel, a row for the current track, numbers, three text lines | Upcoming tracks only, on the scene. The artwork and title card already present the current one. Larger covers replace the numbers, and later rows recede like later lyrics. |
| Pointer response | Filled rectangle | The words or rows brighten. Nothing is drawn behind them, and the effect ends when the pointer rests and hides. |
| Keyboard position | Filled rectangle | A thin bar in the margin for lyrics, a focus ring for rows |
| Colour | Theme accent over the artwork | White ink, so the artwork is the only source of colour |
| Buttons | Opaque outlined shapes | Borderless translucent fills, denser over sharp artwork |
| Alignment | Separate left edges | Lyrics, queue covers and the queue heading share one left edge |

The owner still needs to judge the motion, blend, queue and lyrics.

## Linux checks on 18 December 2026

- Release build on Arch Linux with Qt 6.12.1, Hyprland 0.57.2, native Wayland and NVIDIA OpenGL ES 3.2 on an RTX 4060 Laptop GPU, driver 620.85.02. Hyprland reported fullscreen on a virtual output. At 2×, Qt moved from maximized 932 × 464 logical pixels to fullscreen 960 × 540 and returned to maximized while playback continued. The virtual output was removed. Use an isolated compositor for future display layout checks. Changing even a virtual output can reposition physical displays in an active session.
- A disposable loopback Music Assistant 2.11.0 server indexed the FLAC files from `tests/lyrics-fixture.sh` with demo artwork. Sendspin CLI 1.0.1 played to a dedicated PipeWire-Pulse null sink. Its monitor recorded 139,200 stereo frames at 48 kHz with a positive peak of 7,986 in signed 16-bit samples. At playback second 7, Down and Enter selected the line at second 26. The server reported 26.46 and 29.46 seconds, and the player was still advancing at second 34 after exit.
- The separate `build/test-bin/tests liveLyrics` test passed on that server. The four measured line updates followed the playback estimate by 1, 9, 3 and 9 ms. These are software timing observations. No acoustic latency was measured.
- `build/provider_test immersivePlayer` exercised both docks under Qt's offscreen software renderer and on XCB under Xvfb with Mesa llvmpipe. A 1440 × 840 XCB window and an 800 × 800 software window were inspected. The software path uses a static gradient feather. After the owner review, 1920 × 1080, 1280 × 720, 900 × 1200 and 2100 × 900 windows were inspected under Xvfb with light and dark covers, a light theme, no blur and the software renderer. The scene also rendered through Mesa llvmpipe with an OpenGL ES 3.2 context, the type Qt uses on native Wayland. Physical Xorg, other GPUs, screen readers and physical speakers remain untested.

## Resource sample

An independent Qt driver loaded the production QML with a scripted playing track and synchronized lyrics at 1920 × 1080 and scale 1. It ran in a headless gamescope 3.17.2 at 60 Hz through Xwayland on the RTX 4060 Laptop GPU, so it never touched the desktop session. Each state was sampled once for 4.5 s after settling. GPU time is Qt's own timestamp query for each frame. CPU is process time as a percentage of one logical CPU. Other desktop workloads were active.

| View | Blur | CPU | PSS MiB | Frames | GPU time per frame, median / 95th percentile |
| --- | --- | ---: | ---: | ---: | ---: |
| Normal player before entry | On | 0.44% | 133.1 | 7 | 0.05 / 0.05 ms |
| Full motion | On | 4.00% | 204.7 | 270 | 0.30 / 1.20 ms |
| Full motion | Off | 3.55% | 209.6 | 270 | 1.08 / 1.19 ms |
| Reduced | On | 0.44% | 209.7 | 5 | 0.96 / 0.98 ms |
| Normal player after exit | On | 0.67% | 210.2 | 5 | 1.45 / 1.54 ms |

With full motion the interval between frames had a median / 95th percentile of 16.67 / 16.79 ms with blur and 16.67 / 16.78 ms without it. GPU clocks were not fixed, so treat the GPU times as a range. An earlier run of nearly the same scene gave 1.02 / 1.08 ms with blur, and the first version of the scene took 0.89 ms. Reduced motion draws only when something changes. Integrated GPUs, HiDPI surfaces, long sessions and network loads were not measured.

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
