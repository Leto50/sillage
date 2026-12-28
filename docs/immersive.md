# Fullscreen player review

[Issue #33](https://github.com/Leto50/sillage/issues/33) needs owner review before closure. See the [controls](../README.md#use-and-customize) and [rendering architecture](architecture.md#fullscreen-player).

## Recordings

These silent MP4 files show the running Qt Quick window. A temporary Qt Test driver captured window frames with `grabWindow()` and piped or saved them for FFmpeg. The first four ran on the GPU inside a headless gamescope. The review copies are scaled down and encoded at 30 fps. A slow readback can repeat a frame. Use the separate timing run below for frame pacing.

| Recording | Original surface | What to check |
| --- | --- | --- |
| [Full motion](screenshots/immersive/full.mp4) | 1920 × 1080 | Blue, red, light and teal artwork. Glass card, timed words, moving fields, dissolves, a gap, the queue advancing to the next track, plain lyrics, the artwork alone without lyrics, missing artwork. |
| [Full motion without blur](screenshots/immersive/clear.mp4) | 1920 × 1080 | The same initial blue artwork and moving palette with a sharp feather. |
| [Reduced motion](screenshots/immersive/reduced.mp4) | 1280 × 960 | Short fades without looping movement or animated scrolling. |
| [Motion and blur off](screenshots/immersive/portrait.mp4) | 960 × 1280 | Top artwork fading down towards the lyrics. Track and line changes are immediate. |
| [Music Assistant playback and seek](screenshots/immersive/wayland.mp4) | 1920 × 1080 at 2× | Real local playback, collapsing transport, line timing, keyboard seek and continued playback. |

The first four runs used a scripted source, Sillage demo artwork and synthetic LRC. The word starts in the first two recordings are explicit enhanced LRC tags. They show the scene after the third owner review, so the changes of the fourth one are not in them. The server run used line timing and predates the reviews, so use it for playback and seeking, not for the look of the scene.

## Comparison with Sonoma

The owner's 1920 × 1080 reference shows the queue beside HIGH and MIGHTY COLOR's *東京ナイト*. In that image the subject sits near the first quarter of the screen, the right side of the picture disappears before the queue at about 56% of the width, and the resting title strip is roughly 460 × 70 pixels. Successive views of the running Cider window also showed broad colour fields moving behind the queue while the subject remained legible. The [public Cider repository](https://github.com/ciderapp/Cider) documents the legacy v1 client. The visual comparison used the supplied image and running application. No Cider code, artwork or captures are included.

Compare the blue and teal passages and the queue around 18 seconds in the full-motion recording. The artwork is centred on the first quarter of the screen, above the title card. It starts to soften at about a third of the width and is gone before 57%, behind the start of the text. The text starts at 56%, and the resting strip is 460 × 70 at standard density on this screen. The no-blur recording retains texture until it fades. Sillage uses its own action set and toolbar. The requested Madeon lyric screenshot was unavailable, so the typography comparison uses the issue description.

### First owner review

The owner found the queue panel and the filled lyric hover inelegant, asked for a livelier background, and then asked for design and elegance before imitation. The reference now informs the mood only. These decisions follow from looking at the Sillage scene itself.

| Element | First version | Now |
| --- | --- | --- |
| Background | One averaged, almost grey tint | Folds of the artwork's own colours, kept dark enough for white text. Dark yellows lean to bronze instead of olive. |
| Queue | Tinted panel, numbers, three text lines | Directly on the scene. Larger covers replace the numbers, and later rows recede like later lyrics. |
| Pointer response | Filled rectangle | The words or rows brighten. Nothing is drawn behind them, and the effect ends when the pointer rests and hides. |
| Keyboard position | Filled rectangle | A thin bar in the margin for lyrics, a focus ring for rows |
| Colour | Theme accent over the artwork | White ink, so the artwork is the only source of colour |
| Buttons | Opaque outlined shapes | Borderless translucent fills, denser over sharp artwork |
| Alignment | Separate left edges | Lyrics, queue covers and the queue heading share one left edge |

### Second owner review

The owner asked for a glass playback card arranged like Apple Music's, without copying it, and pointed to Music Assistant's queue, which also shows earlier tracks and the current one.

| Element | Now |
| --- | --- |
| Card material | The artwork behind the card stays visible through a blur. The rim bends and gathers its colours, a light from the upper left catches the edge, and a soft shadow lifts the card. The tone curve keeps the area behind the text dark. |
| Card layout | Title and round actions, full-width progress with elapsed and remaining time below, large centred transport, then volume with the output button. At rest only the title and credits stay. |
| Queue | Earlier tracks above the current one, upcoming tracks below. The current entry stays at the same height while tracks advance, like the current lyric. The list holds still while the pointer or the keyboard is browsing it, then catches up. This replaces the list of upcoming tracks from the first review. |
| Queue actions | Click an earlier or upcoming track to play it, or the current one to pause. Only upcoming tracks can be removed or [moved](validation.md#queue-reordering-issue-36). |

### Third owner review

The owner confirmed the queue and the card on their own server and desktop. They found the artwork blurry, the centred artwork too eroded by the background, and the background brown beside a cover full of colour.

| Element | Now |
| --- | --- |
| Artwork resolution | Music Assistant was not at fault. Sillage asked its image proxy for the 512 px size used by the lists. The fullscreen player now asks for 1024 px, or for the original file when the screen needs more. The small copy shows at once and the larger one sharpens into place. |
| Artwork alone | The whole picture fits on the screen. It used to fade from half of its width. It now keeps its own colours up to the sides that do not touch the screen, and the background pours out of them: the last 3% stretch outwards, then blur and bend along slow waves that travel away from the picture. The owner found an earlier version with a clean edge excessive, then asked for colours that stay intact at the border and an effect that seems to come out of it. |
| Artwork beside text | The dissolve starts later, so faces near the middle of the cover stay sharp. In portrait layouts the top of the cover stays on the screen. |
| Background colours | Saturated areas of the cover count more than neutral ones in the average. Dark oranges and yellows lean towards red instead of turning brown, and the limit behind white text applies to luminance, which leaves red, orange and blue vivid. |

On one rendered frame for each of 24 covers, white text kept a contrast of at least 5.0:1 against the brightest 1% of the background beside the artwork. WCAG asks for 4.5:1.

The resolution also depends on the source. Music Assistant 2.11.0 requests Apple Music artwork at no more than 1000 px, so larger originals from that service do not reach Sillage.

### Fourth owner review

The owner approved the artwork that pours into the background and asked for more from the queue and the controls. They tried each step on their own server and Hyprland desktop.

| Element | Now |
| --- | --- |
| Glass | The time left, the exit button and the view buttons use the same glass as the playback card, in the same shader pass. Buttons that are on change the colour of their icon, not their fill. |
| Lyrics over the artwork | The centred view keeps its artwork behind the lyrics, blurred and darkened by the same share for every colour. |
| Queue | It opens on the current track. A short scroll up shows the previous tracks with room for two of them, and a scroll down or their line folds them away. The wheel moves smoothly and always by the same distance. A playlist numbers its tracks in the margin, and its name leads back to the song in it. |
| Time left | The remaining time of the queue and the time it ends. Without the duration of every track, it shows a minimum and no end. |
| Stop after this track | The moon beside the time left. It needs an output that can stop by itself. |
| Clear queue | A small icon at the end of the **Up next** line, above the menus of the rows. The first click asks and the second one clears. |
| Corners of the artwork | A hard graphic shape in a corner of the cover dissolves along the edge. It used to grow into a bubble. |

**Known limit.** The question before clearing the queue is light red text on the scene. It is hard to read on orange and very light backgrounds: about 1.6:1 on one orange cover of the owner. They chose to leave it for now.

The change at the corners costs about 0.05 ms of GPU time per frame at 2560 × 1440 on the RTX 4060 Laptop GPU. The scene was run again with OpenGL ES 3.2 on that GPU, as on native Wayland. AMD and Intel GPUs remain untested.

### Later changes

| Element | Now |
| --- | --- |
| Song without lyrics | The microphone is dimmed, and its tooltip gives the reason. A press answers with a message, such as "No lyrics are available for this track.". It used to stay lit and to offer to hide lyrics that were not there. |
| Keyboard in the queue | Tab, Shift+Tab and the arrows scroll the queue, so the outline is always in sight. The arrows go from one track to the next. |

## Linux checks on 18 December 2026

- Release build on Arch Linux with Qt 6.12.1, Hyprland 0.57.2, native Wayland and NVIDIA OpenGL ES 3.2 on an RTX 4060 Laptop GPU, driver 620.85.02. Hyprland reported fullscreen on a virtual output. At 2×, Qt moved from maximized 932 × 464 logical pixels to fullscreen 960 × 540 and returned to maximized while playback continued. The virtual output was removed. Use an isolated compositor for future display layout checks. Changing even a virtual output can reposition physical displays in an active session.
- A disposable loopback Music Assistant 2.11.0 server indexed the FLAC files from `tests/lyrics-fixture.sh` with demo artwork. Sendspin CLI 1.0.1 played to a dedicated PipeWire-Pulse null sink. Its monitor recorded 139,200 stereo frames at 48 kHz with a positive peak of 7,986 in signed 16-bit samples. At playback second 7, Down and Enter selected the line at second 26. The server reported 26.46 and 29.46 seconds, and the player was still advancing at second 34 after exit.
- The separate `build/test-bin/tests liveLyrics` test passed on that server. The four measured line updates followed the playback estimate by 1, 9, 3 and 9 ms. These are software timing observations. No acoustic latency was measured.
- `build/provider_test immersivePlayer` exercised both docks under Qt's offscreen software renderer and on XCB under Xvfb with Mesa llvmpipe. A 1440 × 840 XCB window and an 800 × 800 software window were inspected. The software path uses a static gradient feather. After the owner review, 1920 × 1080, 1280 × 720, 900 × 1200 and 2100 × 900 windows were inspected under Xvfb with light and dark covers, a light theme, no blur and the software renderer. After the third review, 1920 × 1080 and 900 × 1200 windows were inspected again, with the artwork alone and beside the queue or lyrics, square and 1000 × 878 covers, a light theme, no blur and the software renderer. The scene also rendered through Mesa llvmpipe with an OpenGL ES 3.2 context, the type Qt uses on native Wayland. Physical Xorg, other GPUs, screen readers and physical speakers remain untested.

## Resource sample

An independent Qt driver loaded the production QML with a scripted playing track, synchronized lyrics and a 1000 × 992 cover at 1920 × 1080 and scale 1. It ran in a headless gamescope 3.17.2 at 60 Hz through Xwayland on the RTX 4060 Laptop GPU, so it never touched the desktop session. Each state was sampled once for 4.5 s after settling. GPU time is Qt's own timestamp query for each frame. CPU is process time as a percentage of one logical CPU. Other desktop workloads were active.

| View | Blur | CPU | PSS MiB | Frames | GPU time per frame, median / 95th percentile |
| --- | --- | ---: | ---: | ---: | ---: |
| Normal player before entry | On | 0.67% | 128.1 | 7 | 0.05 / 0.05 ms |
| Full motion | On | 4.00% | 151.0 | 270 | 1.06 / 1.24 ms |
| Full motion | Off | 4.22% | 157.5 | 270 | 1.31 / 1.45 ms |
| Reduced | On | 0.67% | 157.5 | 5 | 1.51 / 1.55 ms |
| Normal player after exit | On | 0.67% | 157.8 | 5 | 1.26 / 1.36 ms |

With full motion the interval between frames had a median / 95th percentile of 16.67 / 16.87 ms with blur and 16.67 / 16.90 ms without it. GPU clocks were not fixed, so these times do not rank the settings against each other. The unchanged normal player took about nine times longer after exit than in an earlier run, which shows how far the clock state moves them. PSS also varied between runs of one build, from 164 to 230 MiB with full motion and blur.

To compare versions, the scene shader of the previous revision and the current one ran in turn, twice each, with two samples per run. The medians were 1.12 to 1.81 ms for the previous shader and 1.28 to 1.91 ms for the current one, so no difference was measurable. The table predates the colours that pour out of the artwork. The same comparison for that change gave 1.43 to 1.48 ms before and 1.51 to 1.66 ms after, about 0.1 ms more per frame. Reduced motion draws only when something changes. Integrated GPUs, HiDPI surfaces, long sessions and network loads were not measured.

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
| Queue | File d’attente |
| Previous tracks | Titres précédents |
| Continue playing | Reprendre la lecture |
| Stop after this track | Arrêter après ce titre |
| Keep playing after this track | Continuer après ce titre |
| Stops after this track | Arrêt après ce titre |
| Clear queue | Vider la file d’attente |
| Clear the queue? | Vider la file d’attente ? |
| %1 of %2 | %1 sur %2 |
| Up next | À suivre |
| No upcoming tracks | Aucun titre à suivre |
| Loading lyrics… | Chargement des paroles… |
| No lyrics are available for this track. | Aucune parole n’est disponible pour ce titre. |
| This source does not provide lyrics. | Cette source ne fournit pas de paroles. |
| Lyrics could not be loaded. | Les paroles n’ont pas pu être chargées. |
