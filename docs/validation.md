# V1 validation

[English README](../README.md) · [Guide en français](../README.fr.md) · [Architecture](architecture.md)

The original V1 validation used Arch Linux, Hyprland, Qt 6.12.1, GCC 16.2, a Release build, an NVIDIA GeForce RTX 4060 Laptop GPU, and a small Music Assistant library. The results describe that setup.

## Automated checks

Run `ctest --test-dir build --output-on-failure` after building. The suites ignore the theme of the desktop, so they give the same result there and on a build server.

- **protocol** covers metadata, lyrics requests and their fallback, output URLs including IPv6, catalog inserts, a local WebSocket server, fragmented results, search, playback, queue routing, reconnection and the states of a connection that is refused, accepted and lost. A temporary CLI simulates missing installation, retry, unpaired and paired status, and switching to a remote output with the same name. Its TLS case uses the `openssl` executable to generate a temporary certificate and skips when the executable is unavailable.
- **provider_ui** loads the production QML with a test-only source linked against the common core. It checks offline settings, catalog loading, implicit playback, rejection of unsupported commands and disconnection. Its `lyricsPanel` case opens the lyrics panel from the floating and fixed players and checks loading, synced and unavailable states, keyboard and pointer seeking, manual scrolling without seeking, the return to the current line and the timing controls.
- **search_ui** loads the same QML with a scripted source and sends Qt key and mouse events. It covers the best-match policy, draft and committed queries, the 300 ms debounce, stale and failed replies, keyboard and pointer selection, dismissal, category filters, history and scroll restoration, demo mode, the place of the closest result and of the songs beside it, and selector bounds at 900 × 580 and 1600 × 900 with every player and density. Its `glassContrast` case measures both text colours of each theme on the glass of the selector, over a window in one colour, for six colours. With the software renderer it measures the plain pane instead.
- **analysis_ui** checks the song page and the waveform in both player layouts. It reads the slider's name, description, range, position and step through Qt accessibility. Each increase or decrease within the range must seek exactly once. A new song clears the old description and falls back to the standard bar while its envelope loads.
- **queue** and **queue_ui** cover moves of upcoming queue entries. See [queue reordering](#queue-reordering-issue-36). The `liveReorder`, `liveSongs` and `liveJoin` cases are opt-in and skip by default.
- **home_ui** drives the home composer and the production QML with scripted producers. It covers shelf identity, order and limits, item deduplication, the four-load limit, listing and load failures with retry, in-place refreshes without model resets, stale tickets, disconnection, a catalog-only source, a discovery source without catalog in the composer and in the application, the row, grid and list forms in both player styles, stations that play without a detail page, **See all**, position restoration after opening an item and after a background refresh, and the size of station cards in wide and small windows. Its `stationContrast` case measures the text of station cards over difficult artwork. It needs a shader backend and skips with the software renderer.
- **columns_ui** covers the navigation and the panel. It reads the pixels around the page to check that the tint of a docked column surrounds its corners and fades, beside navigation and the panel and in both themes, and that a closed or overlaid column leaves none. It checks which two colours lead a cover with opposite, close, tied or single hues, that a grey cover stays grey, that both colours reach the columns at the strength of the theme's own, and that the columns follow the playing cover. It checks text and focus contrast for nine extreme covers at full tint, and on the light behind a fixed player for five of them, in both themes and both tinted styles. A fixed player shows the same colours of the window as a floating one, at every height and in each column style, and the page and the queue end before it. The suite also covers the alignment of playlists with the destinations, the room for five of them at 900 × 580, the fading of a cut row and the shortcut hint of the search field.
- **pages_ui** opens the page of an artist with a scripted source. It checks the order of the releases, the parts behind **See all** and their history entries, the wide photo and the round picture, a photo that cannot be read, similar artists, the keyboard, songs that become top tracks when a slow service answers, and the picture of an album opened from a link. It also checks that the rows of the library pages end at the margins in three windows and both densities, that the light of a cover stays with it while the page scrolls, and that a playlist opens, plays and shows its menu. Other cases check that the playing song is marked under any of its addresses, and that a page stays beside an open panel in small windows. Its `bandContrast` case measures the text of playlists over difficult artwork and needs a shader backend.
- **playing_ui** clicks through the production QML with a scripted source, and checks what starts, pauses or opens: a song of a list with those that follow it, a song of an album or a playlist, a search result, the main button of a page, the button of a card, the title in the player, the switch that ends the playback after the current track, **Try again**, and the queue of the demo. It also checks that each control has one place, that an album names its artist once, and that a second click where the button of the queue was changes nothing that plays, in three windows and both densities.
- **arrangement** checks the lists that Sillage holds whole: the rules of each order, ties, songs without an artist or a time, the search by words, what plays after a song, the order that a source found by itself, and a list that changes meanwhile. Its `longList` case sorts and searches 5,000 songs without creating or removing a row.
- **lists_ui** sorts and searches the open list with the pointer and the keyboard, with a source that does both for its library, or neither. It covers what each click asks for, a refused order, what plays next, the numbers, the history, the place of the page after a search, the room for the field in three windows, playlists that are sorted twice, and the demo. Its `longPlaylist` case measures 5,000 songs on the page.
- **selection** checks which songs of a list are picked: one by one, up to another one, a song that is there twice, a whole library with some left out, and a list that changes order, loses a song or shows only what a search finds.
- **selection_ui** picks songs with the pointer and the keyboard, and takes each line of their menu. It covers links and buttons under a click with Ctrl, songs found by a search, the order in which they play, a long playlist in an order that the source does not know, a library whose other pages load first or fail, two choices that wait for them with other songs, playlists that accept songs, refuse them or change meanwhile, what ends a selection and when the user hears of it, and the demo. Its `longPlaylist` case measures 5,000 songs.
- **drag_ui** drags one song and several to the playlists of the left column. It covers those that cannot take them or have not been described yet, a drop anywhere else, Escape, a column that scrolls under the pointer, a hand that is quick or shakes, a finger that scrolls, a page that changes meanwhile, a name that looks like HTML, the pages that offer the drag and those that do not, and the demo.
- **library** runs the Music Assistant adapter against a scripted server that answers like 2.10.16 and 2.11.0. It checks the orders that it asks for, what a search of one or several words finds, playlists sorted by the server, and the songs found with the rest of a playlist after them. Its `liveLists` case is opt-in and skips by default.
- **listings** runs the Music Assistant adapter against a scripted server that answers like 2.11.0. It checks that the page of an artist joins the library and the services, that an artist or an album known only by a name is found, that the whole album plays from the chosen song, that the rest of a list stops for another choice, an emptied queue or another client, and follows an output into the queue of its group, that a slow or failing service delays or removes only its own part, and that albums without a picture borrow one.
- **joining** sends several lists to the queues of a scripted server with two outputs, which answers at once or late. It checks where each of them comes, what waits for a choice or for an emptied queue, what stays after it, a queue that the server refuses to read, music that another client starts, songs that the server does not find, another output, an output in a group, and a lost connection.
- **recommendations** runs the Music Assistant adapter against a local WebSocket server. It checks folder filtering and order, rows that the account turned on or off, origins with and without `providers.read`, inline items, item mapping and dropped kinds, and failures. Its `liveShelves` case is opt-in and skips by default.
- **mpris** starts its own session bus through `dbus-run-session` and skips outside CTest. It checks bus names for one and two instances, introspected types, properties and capabilities while disconnected and connected, metadata, changed-property signals, transport commands, outputs without pause, seek boundaries, `Seeked`, disconnection and reconnection. Its artwork cases use a fake network to cover cached files and their permissions, stale and failed downloads, size limits and cache pruning.
- **lyrics** feeds a scripted source and timeline to the lyrics parser and engine. It covers LRC stamps and precision, metadata tags, plain text, repeated and duplicate timestamps, gaps, word timing, Unicode, duration checks, request tickets and stale answers, source and track changes, failures and retry, play, pause, seek and resume, grouped and background lines, the offset, click-to-seek rounding, unsupported seeking and demo previews.
- **panels_ui** opens the queue and the lyrics with a scripted source. It covers what the panel says when it has nothing to list, the song at its top, the output that stops after the current song, the timing controls and the keyboard cursor, which starts in the middle of what shows, also between two lines. Its `wordlessSong` case checks what the lyrics button of the fullscreen player tells when a song has no lyrics, while they load and after a failure, that the next song shows its own, and that no message comes without a press. Its `wraps` case sings more than 50 lines in Latin and Japanese script in three windows and checks that no word changes rows and no line moves. Its `following` case checks that the sung line stays in the middle, that nothing visible is cut, and that a pointed list is readable. Its `ends` case checks that a queue row cut by a fixed player fades, unless the pointer or the keyboard is on it, also while another row is dragged. Its `level` case checks that the title of the panel is level with the buttons of the page.
- **menus_ui** opens the menus with a scripted source, from the pointer and the keyboard. It covers the place of the list of outputs beside each player, a long or an empty list, outputs that come and go, the song that waits for an output and starts with it, once even after a double click, the demo, and the menu under the picture of its subject.
- **window_ui** checks what surrounds the pages: the width of the player whatever the columns, the room of its title in half a screen and its icons on whole pixels, the names of playlists and the facts of a song, which stay whole in small windows, covers that stay while a column opens, the title in fullscreen and the length of a station. Its `message` case shows a short, a long and a four-line message in four windows, on two pages, with a floating player and a fixed one at the top, with the queue open, beside the search of a list and in fullscreen. The message stays in the middle, whole and clear of the buttons and of the player, and does not move when the controls hide. The page behind it has the pointer and the clicks. Each message has its own time. The suite also covers the single message of an empty or silent home page, an empty album or playlist, a page that stays at its top, the next rows of a long library, and the large picture with and without motion.
- **input_ui** checks the keyboard, the mouse and the touchpad: what a click leaves behind it, also in the search field, Tab, Return, Space and Escape, keys that stay down, a suggestion chosen without an output, a search of the library that the user leaves before the answer, the side buttons, a finger that taps and scrolls, and the wheel over the volume.
- **regain_ui** checks what has the keyboard once something else had it, with and without motion: after a menu, a dialog, two dialogs in a row and fullscreen, after a song that its menu took out of the queue or left for its album, and after a playlist that was deleted. Songs, covers and results also come and go behind an open menu, and the source is lost between two dialogs. Buttons, cards and lyrics that no longer show must not keep the keyboard, and Tab goes on from there. The cases cover Tab and Shift+Tab while the next lyrics load, a card hidden by the lyrics panel, and a retry button that disappears during a request. Scrolling the affected view cancels focus restoration. Scrolling the adjacent queue preserves it.
- **focus_ui** follows the keyboard through the pages, the panels and fullscreen, and fails when something out of sight has it. Its cases go all the way around the window with Tab and with Shift+Tab, in three windows with a floating and a fixed player, and hold the arrows down in long lists, with and without motion. They also cover album rows, the full outline of an artist link under a Japanese title with a taller fallback font, the arrow at the end of a row, the four tabs of the settings, the playlists of navigation, the outline of the sliders, and text fields, which keep the arrows even over a scrolled list. Others start with the arrows in a new window, on a page that the keyboard opened or left, on the page of an artist, after a panel has closed and where the wheel has led, and check that Return never plays a song without an outline. The home page of the demo is also crossed while Qt still makes its rows. Songs leave, come and change places around the one that has the keyboard, in a playlist, on the home page and in both queues, and another list of the demo replaces them all. The keyboard stays with its song or goes to the one that takes its place, and a queue that was scrolled away stays there. Ctrl+J takes the keyboard to a song that is far away, with and without motion.
- **keys_ui** presses the keys of the player in the window, in fullscreen, beside a large cover, in a text field and behind a menu, with sources and outputs that can and cannot do what they ask. It checks the level that comes back after a silence for two outputs, a key that stays down, and that Ctrl+J finds the song from any page: far down a long playlist, with its number whole up to four digits, out of a search, while the page loads or comes again, for a song that is there several times or known under another key, and after fullscreen. It also covers the album that stands in for an unknown origin, a song that leads nowhere, the lines of the menu and the demo.
- **origins_ui** starts songs from the library, from a search of it, from an artist, a selection, a sorted playlist and the search of everything, then checks that Ctrl+J comes back there from another page. It covers a library that is not loaded as far as the song, was sorted since or has lost it, a song started elsewhere or before an output was chosen, the page that keeps its name until the new songs play, a playlist renamed or deleted meanwhile, another connection, the names above both queues, and the demo.
- **glass_ui** checks the glass of the pages. A page without a picture has the colours of the song in the player, through pauses, songs of one album and an empty player between two songs. An album keeps its own, also when its picture is late, and a picture that is missing or cannot be read leads to those of the song, then to the theme. Quick skips never show the bare theme between two covers, and the colours of a song do not wait for a server that sends no picture. The suite measures the margins of the page with navigation open and closed, and the distance between neighbouring buttons in three windows, both densities and both players. It checks the veil that the pointer lays over buttons. Its `inks` case looks for texts and icons that keep an ink of the theme on a coloured page, in the library, a search and the four tabs of the settings, and `lens` measures the glass of a button over a cover. Both need a shader backend and a window that can get the focus, and skip with the software renderer. So does `player`, which looks at the floating player over plain colours in both themes. It checks where the player samples the page and that it turns opaque with blur off. In the light theme, it measures text contrast over six colours and checks that neighbouring red and blue covers stay distinct with a soft transition between them. The `tooltip` case checks that the tooltip is made of glass, stays inside a small window, leaves its button in sight and closes at once. With a shader backend, it also compares the picture that the glass keeps with what lies behind it.
- **versions_ui** follows the version of a title, such as "Live", through lists, covers, both queues, the players, suggestions, the closest result, menus, and the pages of an artist, an album and a song. It checks that the title keeps its place, that a version is cut first and left out where it cannot be read, that a column that narrows and widens gives it back, and that the tooltip and the accessible name are complete. Its `names` case narrows a line of artists pixel by pixel and widens it again. A comma always stands between two names, dots stand for those that are left out, no name covers another, a cut name keeps enough letters to be read, and a name that is left out does not keep the keyboard. Its `separator` case checks that the pointer underlines the name of an album and not the "·" before it, and that both stand on the same line in another script.
- **settings_ui** drives the settings with the keyboard and the pointer, and a scripted session in place of a server. It covers the four tabs and their history, the drawn choices, the switches, the values that replace those of the theme, a value that cannot be used, the first launch with a refused address and a refused token, a lost connection, the form that comes back when the server refuses the token, local listening, the pairing code and the buttons that go away once pressed. Its `heard` case starts a screen reader in the middle, then checks the state, the note and the group that Qt gives to it, after clicks, keys and the actions of the reader, and that one press tells one state. Its `readable` case checks that no text is cut and nothing leaves the page in three windows and both densities.
- **ui** runs the home screen, detail view, panels, library categories, search, and settings under Qt Quick's offscreen software backend. The smoke test waits for pending QML objects before leaving each page. CTest fails on QML source diagnostics. The scenario covers navigation and rendering. Individual mouse and keyboard interactions require separate verification.

## Linux build and install matrix (issue #12)

The [Linux workflow](../.github/workflows/linux.yml) builds from committed files
in a fresh tree. It runs CTest on both targets and uses the same pinned
Sendspin CLI 1.0.1 and SDK 0.10.0 as the Arch recipe. The Arch job builds the
package with `makepkg`, installs it in a second container and exercises the
desktop entry over X11/Xvfb with a private D-Bus session. It uploads the
`sillage-arch-x86_64` package after that check. Debian 13 builds against the
distribution's Qt 6.8 and runs the staged binary over X11/Xvfb.

To reproduce the jobs from a committed checkout on x86-64, use Bash and
Docker with BuildKit. The [container file](../packaging/ci/Dockerfile) lists
the dependencies for each distribution and pins both base images by digest.
Distribution package updates are resolved at build time and the jobs print
the resolved CMake, compiler, Qt and OpenSSL versions. These are clean builds
against distribution repositories, without a bit-for-bit reproducibility guarantee.

```sh
set -o pipefail
git archive HEAD | docker build --progress=plain --target arch-package \
  --output type=local,dest=artifacts -f packaging/ci/Dockerfile -
git archive HEAD | docker build --progress=plain --target debian-build \
  -f packaging/ci/Dockerfile -
```

On Arch, extract the package artifact and pass its `.pkg.tar.zst` file to
`sudo pacman -U`. The desktop entry launches `/usr/bin/sillage`.
For a Debian 13 source build, install the packages listed in the Debian
container stage and run the [CMake commands for a user-local install](../README.md#build-and-install).
The staged install check is also available through CTest as `installed_runtime`.
Debian packaging is outside the distribution coverage of these jobs.

| Environment | Coverage |
| --- | --- |
| Arch x86-64, offscreen and Xvfb | CTest, clean package install, desktop entry launch and MPRIS identity on D-Bus. |
| Debian 13 x86-64, offscreen and Xvfb | CTest, staged install and installed demo smoke test with the XCB platform plugin. |
| Arch x86-64, native Hyprland Wayland | Current package launched and resized on Hyprland 0.57.2. Prior #1 WS/WSS playback through a virtual sink, TLS error recovery and output selection. |
| Native KDE Plasma and GNOME sessions | Pending. Desktop menu launch, Secret Service persistence, resize, HiDPI, MPRIS artwork and physical media keys need session coverage. |
| Standalone Xorg desktop | Pending. Xvfb provides X11 protocol coverage. |
| AArch64, Ubuntu and other Linux distributions | Untested by this workflow. |

The Arch job was reproduced locally with CMake 4.5.1, GCC 16.2.1, Qt 6.12.1
and OpenSSL 4.1.1. All five CTest suites passed. The clean install reported
56 package files and zero altered files. The installed Sendspin CLI reported
version 1.0.1 with SDK 0.10.0. The installed desktop entry was also launched
from the clean container on a live Hyprland 0.57.2 socket with Qt's Wayland
platform and software rendering. The compositor reported a native surface
and accepted resizes to 1050 × 700 and 1350 × 850 at scale 1. The MPRIS
identity resolved on the isolated bus and the installed demo smoke test
rendered without QML source warnings.

Final installed validation still requires the restart and recovery cases from
#37, the supported playlist and queue actions from #35/#36, and the MPRIS
artwork, `playerctl` and physical key cases from #39. Record session-specific
media key bindings where needed. For #38, cover native and Flatpak Discord
where available, including the registered application ID and fallback artwork,
an absent client, client restart and the minimum sandbox permissions. Verify
that Sillage also runs without Discord. Record resize, HiDPI and credential
persistence per real desktop session when repeating the installed WS/WSS check.

## Clean installation and local output (issue #1)

The Arch x86-64 recipe and the CMake install both use the same SHA-256-pinned
Sendspin archive. The package installs the CLI under `/usr/lib/sillage/` and
the system packages provide the audio libraries, Qt's OpenSSL backend and
the CA bundle. Sillage owns the child process. The package also installs the
CLI and bundled library notices. For development, `SILLAGE_SENDSPIN_CLI` can
override the build-tree executable while the installation uses the release
archive.

### Reproduce the installed playback check

1. Build with `makepkg -s` in `packaging/arch` and install the resulting package
   with `pacman -U` on clean Arch x86-64. Run
   `/usr/lib/sillage/sendspin-cli --version`, `ldd /usr/lib/sillage/sendspin-cli`
   and `pacman -Qkk sillage`. Confirm that all libraries resolve and the runtime
   reports CLI 1.0.1 and SDK 0.10.0.
2. Prepare an isolated Music Assistant 2.10.16 server with Sendspin and a
   filesystem library containing tagged, non-silent stereo tracks. Pair a
   second output with the server and leave it idle. Launch with the desktop
   launcher or `gtk-launch sillage` from outside the checkout with the stock
   session PATH. Connect to the test server using a fresh Sillage configuration.
3. For the capture, use an isolated PipeWire-Pulse session with a dedicated
   virtual sink, or use a PulseAudio session. Supply the sink to the
   launcher and record its monitor. Route only the test player to that sink.
   Stop the app before removing the sink. For example, on a PipeWire-Pulse
   test session with `pactl` and `parec` installed:

   ```sh
   module=$(pactl load-module module-null-sink sink_name=sillage_install_test rate=48000)
   PULSE_SINK=sillage_install_test gtk-launch sillage
   timeout 15s parec -d sillage_install_test.monitor --raw --format=s16le --rate=48000 --channels=2 > sillage-test.pcm
   od -An -td2 -w2 -v sillage-test.pcm | awk '
     { n++; if ($1 > peak) peak = $1; if (-$1 > peak) peak = -$1 }
     END { print n/2, "stereo frames, peak", peak+0; exit !(n && peak > 0) }
   '
   # After quitting Sillage
   pactl unload-module "$module"
   ```

4. Request a track while the local output is unpaired. Cancel it with Pause,
   request a different track and complete pairing before the 35-second
   timeout. Verify that only the second request plays on **This computer** and that
   the monitor capture contains its signal. Identify the Sendspin process as
   a child of the installed Sillage instance and check its executable via
   `/proc/PID/exe`. Quit and verify that the recorded child PID exits.
5. Repeat with a trusted WSS audio endpoint as described below. Use the same
   test identity and check for audible PCM again. Try the endpoint with a
   mismatched certificate name, check for the TLS error and exit of the audio
   child, then correct the address and retry from **Réglages → Source**.
   Choose the remote output in the list of outputs, relaunch with the same test
   configuration, and verify that playback routes to that output.

### Recorded clean-install results

On Arch x86-64 with Qt 6.12.1, the package built with `makepkg -f` in a fresh
Arch container and installed with `pacman -U` in a second clean container.
The rebased build exposed a missing Noto Serif font in the clean
container. The recipe declares `noto-fonts` as a test dependency because
`provider_ui` validates the example themes against installed font families.
All five CTest suites passed with that dependency. `installed_runtime` staged a prefix containing
spaces under DESTDIR, checked the launcher and installed CLI version, then
ran the installed GUI smoke test. The protocol suite covered the local
output state transitions and certificate regression cases. Its separate
opt-in live slot was skipped in CTest. `ldd` resolved the CLI's dependencies
and the clean package included the Qt OpenSSL TLS plugin. A separate CMake
configuration fetched the archive directly, and configuration rejected an
invalid local archive with a SHA-256 mismatch.

The installed package was launched with `gtk-launch sillage` and
`PATH=/usr/bin` from an Arch container attached to the Hyprland 0.57.2 Wayland
session. The child ran from `/usr/lib/sillage/sendspin-cli`. The control API
used an isolated Music Assistant 2.10.16 container with three tagged sine-tone
FLAC tracks and a second paired Sendspin output. On WS, cancellation and
replacement of a pending album request before first pairing resulted in
only the replacement track playing. The signed 16-bit monitor capture had
589,824 stereo frames and a peak of 6,751. On WSS, the same pairing worked
through a local TLS proxy and a test CA added to the container's trust
store. Its capture had 491,520 stereo frames and a peak of 7,101. The WS
child exited on quit. The WSS child exited when the remote output was
selected. The explicit remote selection persisted after relaunch and a
subsequent track played there. A mismatched WSS hostname displayed the
TLS error and left no audio child. Correcting the address in the settings
and clicking **Écouter sur ce PC** reconnected with the existing pairing. The
final rebased package was launched again with the remote fixture already
available. It selected the local output and produced 294,912 stereo frames
with a peak of 7,110 in each of the WS and WSS captures. The WSS child exited
on quit.

These captures used a dedicated PipeWire-Pulse virtual sink with explicit
Pulse routing. AArch64, Debian-family packaging, GNOME, Plasma, standalone
Xorg and physical audio were outside this check. Final installed restart and
media-control validation with the implementations from #37 and #39 belongs
in the #12 release validation.

## Background refresh (issue #3)

A temporary Qt harness ran the production home screen offscreen against an isolated Music Assistant 2.10.16 server (schema 65). After the initial load, each run created two distinct built-in playlists 2.5 seconds apart via `music/playlists/create_playlist`. The trace counted incoming `media_item_added` events and the `libraryChanged`, `results` and catalog `modelReset` signals.

| Run | Added events | Library notifications | Browse replies | Catalog resets |
|---|---:|---:|---:|---:|
| Before | 2 | 2 | 6 | 2 |
| After | 2 | 2 | 6 | 0 |

This trace measures model resets on the home screen. The separate `provider_ui` test uses 80 tracks to check scroll position, focus, selection, paginated refresh and late replies across navigation and reconnection. The `protocol` suite checks repeated timelines, output changes and queue edits with duplicate tracks.

## Local audio decision

Use [sendspin-cli 1.0.1](https://github.com/Sendspin/sendspin-cpp-cli/releases/tag/v1.0.1) with its pinned [sendspin-cpp 0.10.0](https://github.com/Sendspin/sendspin-cpp/tree/v0.10.0) SDK. Both use Apache-2.0, as does the previous Python 9.1.0 client. Distributors must include applicable licenses and notices, including those for bundled dependencies. The release executable provides [scriptable status](https://github.com/Sendspin/sendspin-cpp-cli/blob/v1.0.1/src/status_kv.cpp), persistence, pairing, decoding, software volume and device management. Embedding the SDK directly would require maintaining more of this code. The trade-off is one supervised process plus short status queries during setup.

On Arch Linux x86-64, the upstream tarball executable links to ALSA, PortAudio, PulseAudio, PipeWire, DNS-SD (Avahi compatibility), glibc and the C++ runtime. Sillage prefers native PipeWire and supports PulseAudio. The CLI still binds TCP 8928 with outbound dialing. Leave the port free. Pairing is required, mDNS advertising is disabled, and the control socket is private. Pair only when you have initiated setup on the intended server. No pairing code is copied into Sillage logs or preferences. The client stores its own keys under `sendspin-cli/`.

**Compatibility tested** with Music Assistant 2.10.16, schema 65, Sendspin enabled and PIN pairing. Other server versions must include schema 65 and compatible Sendspin pairing and routing. No broader version range has been verified. This server exposes software volume and falls back to stop for Pause. Sillage reports Stopped and CanPause=false through MPRIS. Play resumed the queue in testing.

### Startup audio integrity

[Issue #20](https://github.com/Leto50/sillage/issues/20) remains open for listening confirmation. On Linux, LocalPlayer selects native PipeWire when the configured Unix socket exists (normally `$XDG_RUNTIME_DIR/pipewire-0`, also respecting `PIPEWIRE_RUNTIME_DIR` and `PIPEWIRE_REMOTE`). It uses PulseAudio otherwise, including when a nonempty `PULSE_SERVER` or `PULSE_SINK` requests a Pulse route. An explicit Pulse route through PipeWire-Pulse can still exhibit the defect. Socket presence does not establish that the graph is usable.

**Reproduction.** Use an isolated audio session with PipeWire-Pulse, `pactl`, `parec`, Python 3.14, NumPy, PyAV 19.1.0 and aiosendspin 10.2.2. Leave TCP 18927 and 19828 free. The server is loopback-only with discovery off. The CLI has its usual inbound listener on the test port. Each run creates and removes a dedicated null sink, temporary keys, logs and PCM. Run each command separately. The first is a negative control expected to fail on the affected setup.

```sh
python tests/audio_startup.py build/sendspin-cli pulse
python tests/audio_startup.py build/sendspin-cli pipewire
```

**Observed mechanism.** On Arch x86-64, Linux 7.3.8-arch1-1, PipeWire 1.6.12, sendspin-cli 1.0.1 and SDK 0.10.0, the standalone CLI and Sillage's LocalPlayer both reproduced abrupt waveform jumps with Pulse. In one run the decoder opened stereo FLAC at 44.1 kHz/24 bits. The Pulse queue granted 70 ms of the requested 100 ms. After initial scheduled silence (464 + 20 ms), Sendspin reported a 5,091 µs lag, dropped 224 frames and kept dropping blocks of tens to hundreds of frames. The first dry notification came at stream exhaustion, six seconds later. The same client using native PipeWire (4,410-frame ring, observed quantum 968 frames) retained synchronization. The logs isolate a problem at the Sendspin/PipeWire-Pulse timing boundary. They do not prove which component misestimates latency. No change to buffer settings, timing correction, gain or decoding was needed.

**PCM comparison.** Push six seconds of 997 Hz stereo signed 16-bit PCM, peak 12,000, in 100 ms blocks over paired local WS. Prefer lossless FLAC 44.1 kHz/24-bit. Record the same 48 kHz float stereo sink monitor as signed 16-bit stereo at unity gain. Align to the first sample above 50 in magnitude, allow 32 monitor frames for resampling edge effects, and measure the first five seconds. For a sine of any phase or gain the residual
`x[n+1] + x[n-1] - 2 cos(2π × 997 / 48000) x[n]` should approach zero. Count samples exceeding 100 in absolute value. The script also checks stereo agreement, peak, 10 ms RMS, duration and hard drops. Its limits separate these runs and are not an audibility standard. A periodic reference cannot detect every whole-cycle slip.

| Player and output | Hard-dropped frames (log) | Residuals > 100 | Max absolute residual |
| --- | ---: | ---: | ---: |
| Standalone C++ Pulse | 2,190 | 523 | 15,548 |
| Standalone C++ PipeWire | 0 | 5 | 303 |
| LocalPlayer Pulse, 3 runs | 2,103–2,219 | 531–588 | 17,462–18,388 |
| LocalPlayer PipeWire, 3 runs | 0 | 17–22 | 638–743 |
| Python 9.1.0 daemon, Pulse, volume 100 | unavailable | 2,604 | 1,498 |

Pulse peaks reached 14,691 versus 12,014 native, without full-scale clipping. Small deviations persist on native. The Python run used the same format, source and monitor with software volume. Its frequent smaller deviations do not establish the same failure mechanism.

**Cost.** Three alternating fresh pairings per backend through a headless Qt 6.12.1 LocalPlayer driver. The wrapper changed the CLI port, enabled verbose logs and pinned the test sink and format. The baseline uses the #8 native Pulse launch path on the current WS build. Approximate median first signal from driver launch (monitor offset minus 300 ms pre-roll, includes pairing) was 879 ms Pulse and 898 ms native, with overlapping ranges 874–925 and 850–900 ms. Median CLI PSS near stream end was 3,925 versus 5,281 KiB. CLI user plus system CPU was 70–90 versus 70–80 ms per run (100 Hz process counters, roughly 8 s elapsed). The extra 1.3 MiB PSS buys direct graph output within the same process.

**Scope.** With automatic format negotiation (48 kHz/16-bit FLAC), stop/start, a seek-style stream clear with source change from 44.1 to 48 kHz, forced disconnect, paired reconnect and restart yielded the expected 997, 701, 557, 881 and 997 Hz FFT peaks. Sampled `pw-top` error counters stayed zero. Three consecutive three-second synthesized chords in one lossless stream retained all nine expected frequency components across the three segments. Neither boundary had a silent 10 ms window. These tests cover stream operations, not Music Assistant queue automation or its pause policy. The six-second fixture yielded about 5.64 seconds of tone on native. The unmeasured tail needs separate investigation before drawing conclusions about end-of-track behavior. No physical listening, Easy Effects processing, long-run drift or real album transition was verified. Confirm the original symptom on the affected output before closure.

### Secure Sendspin audio

Enter the full audio URL under **Réglages → Source**, for example `wss://music.example.org:8443/audio/sendspin`. Stop the local player before editing, then restart it. Configure that exact path on the reverse proxy to forward HTTP/1.1 WebSocket upgrades to the provider (typically `ws://127.0.0.1:8927/sendspin` on the proxy host). Preserve the Upgrade and Connection headers. Use a protected upstream network. TLS ends at the proxy. Use a DNS name on the certificate for SNI. Port 443 and path `/` apply when omitted. Redirects, credentials in the URL, query parameters, fragments and proxy login pages are unsupported. The LAN default is still explicit WS on port 8927, independent of the control URL.

The [host SDK disables TLS](https://github.com/Sendspin/sendspin-cpp/blob/v0.10.0/cmake/host.cmake), including on [the upstream revision checked](https://github.com/Sendspin/sendspin-cpp/blob/aaf82f90133f5b03efd4342299c740e92f0f0652/cmake/host.cmake). For WSS only, Sillage opens a loopback listener on an ephemeral port with a random route passed in the CLI's private temporary configuration. Qt Network verifies the remote peer before sending the upgrade with the configured host, port and path. Only an HTTP 101 upgrade reaches the CLI, which checks the handshake and handles frames, Noise, pairing and retries. The remote connection never retries over plaintext. This does not change the CLI's own inbound listener on 8928. Restrict inbound access to that port when deploying an outbound-only player.

Package Qt Network's TLS backend (on Arch, the OpenSSL plugin from `qt6-base`), its compatible OpenSSL libraries and the system CA bundle. No additional proxy program or Python runtime is needed by Sillage. For a private CA, install the independently verified CA in the system trust store and restart Sillage. The Music Assistant control certificate dialog grants no trust to audio.

For an audio-only self-signed certificate or a required leaf pin, obtain the certificate independently from the server administrator. Verify its SHA-256 fingerprint over a trusted channel using `openssl x509 -in server.pem -noout -fingerprint -sha256`. With Sillage closed, add this entry to `$XDG_CONFIG_HOME/Sillage/Sillage.conf` (default root `~/.config`), replacing the placeholder with the full uppercase colon-separated digest without the OpenSSL label.

```ini
[audioPins]
https%253A%252F%252Fmusic.example.org%253A8443=REPLACE_WITH_VERIFIED_SHA256
```

The key is the shared origin format used by Sillage (`https://music.example.org:8443`, always including the port), percent-encoded with each percent sign escaped again by Qt's INI format. The separate audio group scopes the pin to that host and port across paths. A pin permits only issuer trust errors for this exact leaf. Name and validity checks still apply. A replacement certificate, even one issued by a trusted CA, needs a newly verified fingerprint. Remove the entry to return to system trust.

### WSS validation

Run `ctest --test-dir build --output-on-failure` with OpenSSL installed. The protocol suite generates temporary certificates. The expiry case needs `openssl req -not_before -not_after`. All eight audio transport cases ran on Qt 6.12.1. They covered a trusted CA, independent control trust, a pinned self-signed leaf, a changed pin despite CA trust, wrong host, expiry, a plaintext redirect and cancellation during upgrade. Successful connections exchanged 300,000-byte binary messages in both directions and reconnected.

The live check used a headless Qt driver of Sillage's LocalPlayer with sendspin-cli 1.0.1, the real aiosendspin server from the Music Assistant 2.10.16 image and a dedicated PipeWire-Pulse null sink. The server exposed the same handler on WS and directly on TLS at `wss://localhost:18929/proxy/music` with a pinned local certificate. It observed SNI `localhost`. A test wrapper selected an unused CLI listen port (19828). The server paired by code and recognized the same client across both transports. A 480 Hz stereo tone at 48 kHz produced signed 16-bit monitor peaks of 1200 on both. Stopping the stream brought the peak to zero, restarting restored 1200, and a forced disconnect triggered a paired WSS reconnect with sound again. The test player exited without a surviving child. These checks exercised the server's stream stop/start behavior directly. The full Music Assistant UI and a production reverse proxy were outside this run.

| Paired run | Driver + CLI PSS | Combined CPU | First PCM after server stream start |
|---|---:|---:|---:|
| Direct WS (issue #8 transport) | 5.8 + 3.3 MiB | 1.1% | 615 ms |
| WSS | 9.3 + 3.6 MiB | 1.3% | 619 ms |

Both used the same driver, identity and sink. Linux `tests/measure.py` sampled ten seconds starting five seconds after launch. CPU refers to one logical core. Timing uses the first nonzero 10 ms monitor block and excludes connection and pairing. The extra 3.8 MiB PSS was mostly in the Qt driver, which also loads the TLS backend in the secure run. Sillage may already have loaded it for HTTPS. These short samples do not establish a significant latency or CPU difference. The older launch-to-sound figures below use a different starting point.

### Same-host comparison

Two runs per client, alternating C++ and Python on the same host and isolated server. Both used the same 90-second 44.1 kHz stereo FLAC tone, software volume and dedicated PipeWire-Pulse null sink. Python used `daemon --disable-mpris --hardware-volume false --audio-device pulse`. C++ used `--output pulse` with an existing pairing. Server availability was sampled every 200 ms, then the album was requested immediately. First sound is elapsed time from process launch to nonzero bytes from `parec` on the sink monitor. CPU covers ten seconds starting one second after first sound, as a percentage of one logical core. Memory comes from the audio PID's Linux smaps_rollup at the end of that interval. The server and Sillage are excluded.

| Client | Available (s) | First sound (s) | RSS (MiB) | PSS (MiB) | USS (MiB) | CPU |
|---|---:|---:|---:|---:|---:|---:|
| C++ paired | 0.21 | 0.92 | 12.6 | 5.7 | 5.3 | 1.3% |
| Python new identity | 16.62 | 17.11 | 124.1 | 86.1 | 70.8 | 1.6% |
| C++ paired | 0.21 | 0.92 | 12.6 | 5.6 | 5.2 | 1.3% |
| Python known identity | 1.44 | 1.88 | 124.6 | 86.6 | 71.1 | 1.6% |

All four runs produced PCM. Compare the known identities for startup. A new C++ identity also needs initial discovery and human pairing, which are excluded from the paired timings. These short runs establish a memory advantage on this host. They cannot establish long-term reliability or a general CPU advantage.

The integrated test used an installed CLI beside the test executable, with no PATH changes. A fresh identity paired by PIN while the first album request was pending. Two further runs reused that identity. All three passed playback, pause fallback, resume, seek to 30 seconds, volume changes to 38 and 42, queue operations and shutdown. The final signed 16-bit monitor capture ranged from −2374 to +2208. No CLI process remained after exit.

## Optional live integration

Search-as-you-type was checked against an isolated Music Assistant 2.10.16 instance with three indexed FLAC tracks. Typing `silence` with 35 ms between keystrokes issued one search request and displayed all three tracks without Enter. Refining to `silence 2` issued one more request and displayed the matching track. Clearing kept focus in the search field and sent no request.

The original live check used an isolated Music Assistant 2.10.16 container with three 90-second silent stereo FLAC tracks named Silence 1 through Silence 3 on the album Étude. It exercised authentication, catalog and details, search, registration of the local Sendspin player, playback and queue operations, and volume. Sendspin reported 44.1 kHz stereo output. A later check with a music track and a dedicated PipeWire virtual sink captured nonzero PCM. The test did not assess speaker quality, multiroom synchronization, or long-running stability.

A `playerctl` check confirmed title, position, pause, and resume. Music Assistant sometimes reported `idle` while paused, which MPRIS can display as Stopped. Token restoration used a helper in place of `secret-tool`. Writing to a real keyring still needs validation.

To rerun the live check, prepare an isolated test server with the indexed test album, library playlists, and no other available outputs. The test replaces the queue and changes the volume. Build Sillage to stage the pinned sendspin-cli in the build tree. Use an isolated configuration root containing a previously paired test identity under `tests/sendspin-cli/` (copy only from a dedicated Sillage test configuration while the app is stopped). The headless test does not display pairing codes. For an audible signal, retain the fixture names and replace silence with a low-level tone. Route both the player and monitor to a dedicated virtual sink. With Bash, use the test server's API and audio endpoints and supply its token on standard input.

```bash
export SILLAGE_TEST_URL=http://127.0.0.1:18095
export SILLAGE_TEST_SPIN=ws://127.0.0.1:18927/sendspin
read -rs -p "Isolated server token: " token
printf '%s' "$token" | XDG_CONFIG_HOME="${TEST_CONFIG:?paired test configuration required}" PULSE_SINK="${TEST_SINK:?virtual sink required}" ./build/tests live
unset token SILLAGE_TEST_URL SILLAGE_TEST_SPIN
```

The live case skips when `SILLAGE_TEST_URL` is unset. The original installation check used a temporary prefix. Graphical launches reported a duplicate XDG portal registration warning and the window remained functional.

## MPRIS and media keys (issue #39)

### Diagnosis on the owner's session

Recorded on 17 December 2026 on Arch Linux with Hyprland, playerctl 2.4.1 and the previous Sillage build connected to Music Assistant 2.10.16 with Ce PC selected.

| Check | Observation |
| --- | --- |
| `playerctl -l` | `cider`, `firefox.instance_1_182`, `sillage`. Sillage was registered. |
| `playerctl -p sillage metadata` | `mpris:artUrl` was the server's `https://…/imageproxy/…?size=512` address, the artists were one joined string, the album was missing and the track ID used the reserved `/org/mpris` namespace. |
| `curl` on that address | HTTP 200 only with `-k`. With verification, curl failed with error 20. The image proxy needed no credentials, but the server certificate was trusted only inside Sillage through its stored fingerprint, so external clients could not load the image. |
| `busctl --user get-property` | Sillage reported `Stopped`, `CanPause=false` and no `DesktopEntry`. Cider reported `CanPlay=true` while stopped. |
| Hyprland bindings | `XF86AudioPlay`, `XF86AudioPause`, `XF86AudioNext` and `XF86AudioPrev` ran `playerctl` without `-p`. |
| playerctl 2.4.1 source | Without `-p`, the CLI walks the players in bus order and stops at the first one whose `CanPlay` or `CanGoNext` allows the command. `playerctld` was running, but the CLI uses it only with `-p playerctld`. |
| Previous `PlayPause` | Ignored while playing when `CanPause` was false, so the key could not stop Ce PC. |
| Music Assistant 2.10.16 source | `players/cmd/pause` on a player without the pause feature stores the queue position, then stops. `players/cmd/play` from a stopped queue resumes at that position. |

The artwork failure was on the Sillage side. The media keys failed for two reasons: the compositor bindings selected Cider first, and Sillage ignored play/pause during playback on Ce PC.

### Behavior

- The root object exports `Identity`, `DesktopEntry=sillage`, `CanQuit`, `CanRaise` and no track list. Sillage registers the object before its name and falls back to an instance name when the name is taken.
- `CanControl` is constant. `CanPlay`, `CanGoNext` and `CanGoPrevious` require a connected source, a selected output and a current or playing track. `CanPause` also requires the output's pause support. `CanSeek` requires seeking support and a known length.
- Metadata contains `mpris:trackid`, the length in microseconds, the title, the credited artists, the album and a local `mpris:artUrl` when available. The track ID is a hash of the opaque media key, so shuffling and queue edits keep it. Without a current track, only `/org/mpris/MediaPlayer2/TrackList/NoTrack` is published.
- `PropertiesChanged` carries only the values that changed, never `Position`. `Seeked` is emitted after the provider reports a position that departs by at least 2 seconds from the expected one, including seeks made from another client.
- `Seek` clamps before the start to 0 and calls `Next` past the end. `SetPosition` ignores stale track IDs and positions outside the track. Positions are rounded to whole seconds for the provider.
- `PlayPause` sends the same toggle as the player button and returns `org.freedesktop.DBus.Error.Failed` when nothing can play. `Stop` is ignored while stopped. `OpenUri` returns `NotSupported`. Unsupported volume, loop and shuffle writes have no effect and never show interface warnings.
- Artwork is downloaded through the provider's artwork network with the user's certificate decisions. A download is cancelled after 15 seconds or above 8 MiB. Images above 16 megapixels or needing more than 64 MiB to decode are rejected. Sillage limits the image to 1024 pixels, re-encodes it as JPEG, or PNG when the decoded image has an alpha channel, and stores it under a hashed name. The folder is created with mode 0700 and files with 0600. A new track cancels the previous download. The cache keeps the current image and up to 31 recently used ones. A failed download is retried only after the artwork changes again.

### Limits

- `PlayPause` deliberately differs from the MPRIS rule for `CanPause=false`: the specification asks for an error, which would leave the media key unable to stop Ce PC. The provider decides whether Play resumes the position.
- Music Assistant can report `idle` while a queue is paused. MPRIS then shows `Stopped`.
- Provider positions have a resolution of one second, so seeks of less than 2 seconds made outside Sillage are not announced.
- `LoopStatus` and `Shuffle` are always exported. Sources without these features ignore writes.
- Rate is fixed at 1.0, and setting it to 0 pauses. TrackList, Playlists, `Fullscreen` and `OpenUri` are unsupported.
- A queue item played twice in a row keeps the same track ID, so restarting it can produce `Seeked` instead of a track change.
- `CanGoNext` and `CanGoPrevious` stay true while a track is loaded, as MPRIS requires when the result is unknown. Music Assistant can extend the queue dynamically, so Next may have no effect on the last track.
- Wayland compositors may refuse focus for `Raise` without an activation token.
- The artwork file appears in metadata after its download completes. MPRIS downloads separately from the interface's HTTP cache.

### Live validation

Automated coverage uses a fake provider on a private bus and proves neither audio effects nor physical keys. On 17 December 2026, the branch build replaced the owner's instance on Hyprland, with the same configuration, Music Assistant 2.10.16 and Ce PC through EasyEffects. A `gdbus monitor` recorded the signals.

| Command | Result |
| --- | --- |
| `playerctl -l`, `busctl --user introspect` | `sillage` listed with both interfaces, `DesktopEntry` `sillage`. |
| `playerctl -p sillage metadata` | Title, two separate artists, album and `file:///home/…/.cache/Sillage/Sillage/mpris-artwork/<sha256>.jpg`. Files were 512 px JPEGs with mode 0600 in a 0700 folder. A restart reused the cached file. |
| `play-pause` while stopped | Playing. Position advanced and the sink monitor peaked at 16212. |
| `play-pause` while playing | Stopped, monitor silent. The next `play-pause` resumed at 1:03, where playback had stopped. |
| `position 30`, `position 5+` | 0:32 and 0:39 three seconds later, each followed by `Seeked`. |
| `next`, `previous` | Track, metadata and artwork changed. The cache held three files. |
| `volume 0.4`, `volume 1.0`, `loop Playlist`, `shuffle Toggle` | Applied and announced through `PropertiesChanged`, then restored. |
| `playerctl -p playerctld status`, `playerctl status` | Both reached Sillage. Cider was closed by then, so this does not test the choice between competing players. |

A second Sillage instance started by another local test during the first attempt changed the same queue, so that attempt was discarded. The physical keys, a server disconnection and KDE Plasma and GNOME were not checked. Repeat them with the bindings above:

1. With another MPRIS player open, press play/pause, next and previous and confirm that Sillage responds.
2. Stop the server, then restart it, and check that MPRIS reports `Stopped` without metadata and then the current track again.

The live run also showed two provider limits:

- While stopped by the pause fallback, Music Assistant reports position 0 although Play resumes at the saved position.
- After a seek or track change, the reported position overshot for one update before the next timing event corrected it: 38 then 30 seconds after a seek to 30, and 5 then 0 after Next. MPRIS emitted a second `Seeked`, and the interface showed the same estimate. The cause is not established. Music Assistant 2.10.16 updates the queue position and its timestamp together, so Sillage's extrapolation is unlikely to add the gap. The server derives the queue position from the player's elapsed time plus the seek offset, so a Sendspin player that has not yet reset its elapsed time would produce this pattern. Check during final validation (#12, #13): seek on Ce PC from the Music Assistant web interface and watch its progress bar. If it also jumps, report the issue upstream. Otherwise, log the raw `elapsed_time`, `elapsed_time_last_updated` and `queue_time_updated` values that Sillage receives around a seek.

### Resource impact

A track change costs one artwork download and one decode and encode. For a 512 × 450 JPEG of 90 KiB from the owner's server, the best of 20 runs took 1.79 ms on the validation machine and produced a 66 KiB file. With at most 32 files, the folder stays within a few MiB. MPRIS adds no timer or polling. It reacts to existing playback signals and emits one signal per actual change.

## Discord Rich Presence (issue #38)

### Automated coverage

The `discord` suite runs against a fake client on a temporary socket. It covers templates, the public address filter, hidden fields, Unicode and missing or long metadata, discovery of sandbox paths, partial frames, ping, an unknown application ID, a silent handshake, a client that starts late or restarts, seeks, pause, stop, output and source changes, live settings, the rate limit and the final clear. `protocol` covers the adapter's public addresses and `provider_ui` the settings page. No suite needs Discord. All eight CTest suites passed on Arch Linux with Qt 6.12.

### Real client

Checked on 17 December 2026 on Arch Linux with Hyprland and the native Discord client 1.0.175, using the production presence code with fictional tracks. Discord's replies to `SET_ACTIVITY` showed:

| Sent | Reply |
| --- | --- |
| Activity type 2 with start and end in milliseconds | Accepted, type 2, name `Sillage`, same timestamps |
| Public HTTPS cover | Accepted and rewritten to an `mp:external/…` asset |
| Asset key `sillage` | Dropped from the reply: the application has no art asset with that key yet |
| One button | Accepted |
| One-character title padded with U+200B, title cut at 128 characters | Accepted |
| Paused activity without timestamps | Accepted |
| Request without an activity | Cleared |

The maintainer then enabled the presence in the application built from this branch and reported that it worked. The report did not list the actions exercised.

### Not yet verified

- A step-by-step pass on a profile: progress bar, paused activity, seek, stop, output change, disable and exit.
- Which Music Assistant covers come from a listed host.
- The `sillage` fallback icon. The application's public asset list was still empty on 17 December 2026.
- A Discord restart during playback with the real client.
- Flatpak, Snap and Vesktop installations. Only their documented socket paths are covered by tests.
- Presence removal when Sillage is killed. It relies on Discord dropping the activity of a closed connection.

### Limits

- The rate limit of five updates per 20 seconds is documented by Discord for gateway clients. The local protocol documents none, so Sillage applies the same one.
- Activities without a known duration show elapsed time only.
- An output that cannot pause, such as Ce PC on Music Assistant 2.10.16, reports a stop: the activity is removed.
- Public image hosts are listed in the adapter. A cover from another public host falls back to the icon.
- Settings texts are English. Their French translation belongs to #7.

### Resource impact

Two processes without a window played the same fictional timeline for 40 seconds against a fake client. With the integration on, the process used 0.01 s of CPU, 41.6 MB of resident memory and sent two commands. With it off, it used less than 0.01 s and 39.7 MB. This is not a measurement of the whole application, which remains part of #9.

## Media actions on Music Assistant

Music Assistant Server 2.10.16 advertises API schema 65. It exposes `music/favorites/add_item`, `music/favorites/remove_item` and `music/get_library_item`. Writes require `library.write`; removal uses the library item ID. The server persists favorites in its library and emits `media_item_updated`. The library may sync favorites to an underlying service when that service supports it. [Music controller at 2.10.16](https://github.com/music-assistant/server/blob/2.10.16/music_assistant/controllers/music/controller.py)

The queue uses `player_queues/get_active_queue`, `player_queues/items` and `player_queues/delete_item`. The delete command accepts an occurrence ID and protects items committed to playback. The client exposes removal for future entries in manual queues within the account's output permissions. [Queue controller at 2.10.16](https://github.com/music-assistant/server/blob/2.10.16/music_assistant/controllers/player_queues/controller.py)

The 2.10.16 server has no WebSocket command for a persistent, reversible negative preference. Its negative feedback in individual integrations does not expose a general media mutation and state. [Music Assistant Server 2.10.16](https://github.com/music-assistant/server/tree/2.10.16)

On 27 December 2026, a disposable Music Assistant 2.11.0 server (API 133) passed `liveMediaActions` with a Sendspin null output. A separate direct check of [`music/favorites/set_item`](https://github.com/music-assistant/server/blob/2.11.0/music_assistant/controllers/music/controller.py#L1770-L1781) on the local track `Silence 1` confirmed three states. After each write, `music/get_library_item` returned `false` for dislike, `null` for neutral and `true` for like. Switching directly from like to dislike worked. The test restored the neutral state.

Sillage still offers only the favorite actions with this provider. [Issue #27](https://github.com/Leto50/sillage/issues/27) remains open for the adapter to distinguish all three states on supported servers and expose **Dislike** and **Undo dislike**. Older servers must retain their existing favorite behavior.

With three local FLAC fixtures and a paired Sendspin 1.0.1 null output, the live Qt test found a track via search, browsed its linked artist and album, and verified the stored favorite after each toggle. It enqueued three copies of the playing track and removed the last occurrence by ID. The other two IDs and the playing track were preserved. The run did not measure audio or test mutations on an underlying streaming service.

To repeat, use a disposable server, a paired test output, and a fixture track named `Silence 1` with an indexed artist and album. The test changes favorites and replaces the selected queue.

```bash
export SILLAGE_TEST_URL=http://127.0.0.1:18097
export SILLAGE_TEST_MEDIA_OUTPUT='<disposable output ID>'
read -rs -p "Isolated server token: " token
printf '%s' "$token" | XDG_CONFIG_HOME="$(mktemp -d)" ./build/test-bin/tests liveMediaActions
unset token SILLAGE_TEST_URL SILLAGE_TEST_MEDIA_OUTPUT
```

A follow-up check against Music Assistant 2.10.16 with Apple Music found a provider-scoped artist credit for which `artist_tracks` returned zero rows. The server resolved the credit through `music/item_by_uri` to an indexed artist with 46 tracks and 10 albums. Artist details now use the server-resolved identity and display the associated albums. When the source has no full track listing, the adapter requests its top tracks once. In the live Wayland window, artist links were exercised from the player and from a playlist. The playlist hover check showed the artwork play button, the favorite and queue shortcuts, and the overflow menu in place.

A layout follow-up compared the same playlist and queue in Cider and Sillage on the desktop. The revised Sillage preview at the same window size used long titles, albums and multiple artist credits. It showed the favorite beside the title at rest, its action in the number column on hover, playback directly on the artwork, and queue removal in the artwork corner. The two-line track and card labels and separate compact queue credits were checked in that preview.

The Release build passed all five CTest suites with Qt 6.12.1. The dedicated media navigation and queue action cases also passed with `QT_QPA_PLATFORM=wayland ./build/provider_test mediaNavigation queueMediaActions` on Hyprland 0.57.2. They exercise the floating and fixed styles, standard and compact densities, same-name artist links, nested pointer targets, keyboard menus, and the queue hover action. The standard CTest run skips the live cases unless explicitly configured.

Two short pairs used `tests/benchmark.py --phase transitions=6 --interval 0.5 --allow-exit` with the Release demo's `--smoke` scene on the same 60 Hz native Wayland desktop. Compared with `main` at `5c95fea`, the candidate used an additional 2.2 to 4.0 percentage points of one CPU core and 4 to 7 MiB of median PSS. Frame intervals varied across runs. These are brief demo transitions. The live interaction workloads and the final V1 resource comparison remain part of #9. Issue #26 integration is pending.

The technical review repeated `liveMediaActions` on Music Assistant 2.10.16, schema 65, with the paired Sendspin 1.0.1 null output. The case passed artist and album browsing from search, stored favorite and unlike, and removal of one duplicate without changing the playing occurrence. Protocol fixtures exercised delayed and failed metadata responses, coalescing, a newer favorite event, and a queue change between display and removal.

For the desktop regression checks, run the matching cases under a Wayland compositor:

```bash
QT_QPA_PLATFORM=wayland ./build/provider_test mediaNavigation:floating-wide queueMediaActions:floating-wide
QT_QPA_PLATFORM=wayland ./build/provider_test mediaNavigation:fixed-compact queueMediaActions:fixed-compact
```

These passed with Qt 6.12.1 and isolated Weston 15.0.1 outputs at 1440 × 940 and 900 × 600. The rendered application was inspected in both player styles and density modes, including the light theme, the queue overlay and the current search results. The nested Hyprland 0.57.2 attempt was blocked by the parent compositor's `wl_compositor` version. The review used a null audio output and the existing search. The #26 search selector and dedicated results remain outside this validation.

Two short 60 Hz OpenGL smoke runs per revision on the isolated Weston setup measured 16.5–17.7% of one CPU core on main, 24.2–25.2% on the previous PR head, and about 24.7% after the review. Median PSS ranged from 138 to 150 MiB across the six runs. These are demo transition workloads. Live resource measurements remain part of #9.

## Search suggestions and results (issue #26)

The six CTest suites passed with Qt 6.12.1, and in a Debian 13 container with Qt 6.8.2. `provider_ui` and `search_ui` also passed on XCB under Xvfb with Mesa software OpenGL. The demo selector and results pages were inspected at 1320 × 820 and 900 × 580.

A temporary Qt test drove the window against a disposable Music Assistant 2.10.16 server, schema 65, with three silent FLAC tracks. Typing `silence` with 35 ms between keystrokes issued one search, and Enter reused its reply. A second draft left the committed results in place. Opening an album suggestion and going back restored the query and the All filter. The fixtures cover no playlist or artist match for this query. Playback from suggestions was checked only with the scripted source.

Native Wayland under Hyprland, other desktops, a real streaming catalog, screen readers and resource use were not validated for this change.

## Fullscreen player (issue #33)

See the [visual comparison, recordings, Linux checks and resource measurements](immersive.md). The `provider_ui` suite covers both player layouts, window and focus restoration, overlay controls, timed and plain lyrics, seeking, late replies, missing artwork, hidden views, the pointer response of a lyric line, earlier and current queue entries, scrolling with a wheel and a touchpad, long queues listed in parts, queue actions, clearing after a question, light themes, and the larger artwork copy, including a missing one. The `protocol` suite covers how the queue splits and advances, its playing time, playlist numbers, clearing a long queue, stopping after the current track, and the artwork sizes requested from the image proxy.

## Synchronized lyrics (issue #32)

![Lyrics panel with the demo data](screenshots/lyrics.png)

### Music Assistant 2.10.16

Checked in the server source at tag 2.10.16 and on a live server.

- `MediaItemMetadata` has `lyrics` (plain text) and `lrc_lyrics` (LRC). `music/item_by_uri` returns them for a track. Library listings omit them, so Sillage requests the track once when lyrics are shown.
- `metadata/get_track_lyrics` returns `[lyrics, lrc_lyrics]`. It asks the track's provider, then the enabled metadata providers with lyrics support. Sillage uses it only when the track metadata has neither field.
- The filesystem provider reads a sidecar `.lrc` file with the same base name and the lyrics tag. ID3 `SYLT` frames become LRC with centisecond times. Sillage looks for timestamps in both fields.
- The server normalizes LRC before storing it. It removes ID tags such as `[ar:]`, `[ti:]` and `[la:]`, removes enhanced `<mm:ss.xx>` word tags, expands lines with several timestamps and sorts the result. With this server, word timing and the language never reach Sillage. The parser still supports them for other sources.
- Precision follows the source: centiseconds for the sidecar and `SYLT`, milliseconds for a millisecond LRC tag. Sillage keeps the precision it receives.
- The position comes from `queue_time_updated` and `elapsed_time` in seconds, and a seek takes whole seconds. Output latency is not reported, so Sillage cannot compensate for it.
- LRCLIB is a built-in metadata provider of the server. Its throttle allows about one request every 30 s, so `get_track_lyrics` can wait. The server administrator can disable it.

### Source policy and privacy

Sillage sends no request to a lyrics service. It asks only the active source, which already knows the track. Music Assistant decides which lyrics providers to query from its own configuration.

LRCLIB needs no key or account and was evaluated as a client-side fallback. It was not added because every lookup would send the title, artist, album and duration of the current track from the desktop to a third party, outside the source's configuration. Its lyrics are contributed by users, so their rights belong to the original rights holders. Users who accept these terms can keep the LRCLIB provider enabled on their Music Assistant server. Lyrics stay in memory for at most 24 tracks and are never written to disk. Test lyrics are synthetic.

Local files and Navidrome are future providers. They will implement `requestLyrics` and reuse `LyricsFormat`. Navidrome's OpenSubsonic `getLyricsBySongId` already returns structured lines with millisecond times.

### Behavior and limits

- States: idle, loading, unsupported source, unavailable, plain, synced and failed. A failure is retried once after 10 s, and **Try again** retries on demand.
- Plain lyrics are shown as text without highlighting or seeking. When synced lyrics end more than 5 s after the track, or `[length:]` disagrees with it, they are shown as plain text with a note.
- The offset applies to the current track until Sillage exits, in 250 ms steps between -10 and +10 s.
- Clicking a line, or Enter on the focused line, seeks to its start rounded to a whole second. Seeking is disabled when the source cannot seek.
- The panel follows the current line until the user scrolls with the wheel, touchpad, a drag, or Up and Down, which move a focus through the lines. **Back to current line** returns to it. Scrolling is animated only with full motion.
- Ctrl+L, the microphone button in the top bar and the one in the player open the panel in both player styles.
- The regular panel highlights whole lines. Fullscreen also highlights timed words when the source provides them.
- Accuracy depends on the position estimate, which uses whole-second reports from the server. The #39 notes describe a temporary overshoot after seeks and track changes. The lyrics follow the same estimate.

### Live validation

On 17 December 2026, a disposable Music Assistant 2.10.16 container used the four synthetic FLAC tracks from `tests/lyrics-fixture.sh` with the filesystem provider, LRCLIB disabled and a paired sendspin-cli 1.0.1 null output. The server stored the sidecar LRC with centisecond times, without word tags or `[la:]` and with the repeated chorus expanded. It stored the tagged LRC in both fields with millisecond times, the plain lyrics in `lyrics` and nothing for the last track.

```bash
tests/lyrics-fixture.sh "$MUSIC_DIR"   # index this folder with the filesystem provider
export SILLAGE_TEST_URL=http://127.0.0.1:18095
export SILLAGE_TEST_LYRICS_OUTPUT='<disposable output ID>'
read -rs -p "Isolated server token: " token
printf '%s' "$token" | XDG_CONFIG_HOME="$(mktemp -d)" ./build/test-bin/tests liveLyrics
unset token SILLAGE_TEST_URL SILLAGE_TEST_LYRICS_OUTPUT
```

`liveLyrics` passed in three runs of about 24 s. It plays the sidecar track and checks 10 lines, centisecond precision, Unicode and the absence of word timing. Line changes followed the estimated position by 1 to 8 ms. The estimate stayed within 1 ms of the server position read at the same moment. The run then seeks from a line, pauses, applies and removes an offset, seeks from the server side, resumes, and changes track to the millisecond LRC, the plain lyrics and the track without lyrics.

In the application, the panel opened from the floating player at 1320 × 820 under the offscreen platform showed the synced lyrics at 0:24 with the line after the gap highlighted, as in the screenshot. The fixed player is covered by `provider_ui`.

On 17 December 2026, the owner ran the branch build on Hyprland against their own Music Assistant server and reported that the lyrics panel worked with Apple Music tracks streamed through Music Assistant. Click-to-seek, manual scrolling with **Back to current line**, both player styles and disabled animations behaved as expected. Lyrics appeared slightly early, by the same amount in the Music Assistant web interface, so the advance comes from the server data or the uncompensated output latency, not from Sillage. The **−** and **+** offset compensates it per track. Plain and missing lyrics were not checked on that server. HiDPI scaling, screen readers and output latency were not checked.

### Resource impact

The panel adds no polling. The engine sends no request and runs no timer unless the panel is open and the window visible. While playing, it wakes once per line and once per playback tick. In two 15-second samples per case with `tests/measure.py`, offscreen with the software renderer during playback, Sillage used 0.13% of one core and about 118 MiB RSS with the panel closed, and 0.40% and about 127 MiB with it open. These short runs give an order of magnitude, not a GPU measurement.

### Memory with Chinese and Japanese lyrics (issue #61)

Qt's default text renderer keeps a large scalable glyph for every character it has shown, and recycles unused ones only once three textures of the largest size the GPU supports are full. Lyric lines therefore use native glyphs, which Qt also keeps but which are small bitmaps at the displayed size. The resting and the sung line are each drawn at their own type size, and a line becomes a smooth texture only while it moves between the two. In the fullscreen player, the sung line is drawn at its own size and the lines that stand back from it are smooth textures.

On 18 December 2026, the production QML played generated lyrics in a 1320 × 820 window under headless gamescope, with Qt 6.12.1, OpenGL, an NVIDIA RTX 4060 and a 2.2 GiB memory limit. A temporary harness linked to the `provider_ui` objects drove the panel and is not in the repository. Values are the PSS of the process before the first song and after the last one.

| Lyrics | `main` at `73feb76` | This change |
| --- | --- | --- |
| 10 songs in Chinese, 1,834 distinct characters | 262 → 892 MiB after 2 songs. The next ones exceeded the limit and the process was stopped | 257 → 276 MiB |
| 14 songs, 5,253 distinct characters | Not measured | 264 → 285 MiB |

The final captures showed the expected characters, also at a scale factor of 1.25 for one Japanese song. In 4,000 generated phrases, the two type sizes wrapped to a different number of lines once with the default hinting and 23 times with full hinting. Such a line changes height while it is sung. Other GPUs, drivers and Qt versions were not tested.

The fullscreen player was measured the same way at 1920 × 1080 on 18 and 19 December 2026, with 10 songs in Japanese and 921 distinct characters. It went from 256 to 758 MiB after 6 songs and was then stopped by the limit. With native glyphs it went from 248 to 324 MiB after all 10. Timed words, background vocals in italics, Vietnamese, Thai, Arabic and Japanese lines were inspected at scale factors of 1 and 1.25 and with the software renderer.

### Interface strings

The new strings are English. French translations for #7:

| English | Français |
|---|---|
| Lyrics | Paroles |
| Loading lyrics… | Chargement des paroles… |
| This source does not provide lyrics. | Cette source ne fournit pas de paroles. |
| No lyrics are available for this track. | Aucune parole n’est disponible pour ce morceau. |
| Lyrics could not be loaded. | Impossible de charger les paroles. |
| Nothing is playing / Lyrics will appear here. | Aucune lecture / Les paroles s’afficheront ici. |
| Try again | Réessayer |
| On time | À l’heure |
| %1 s later / %1 s earlier | %1 s plus tard / %1 s plus tôt |
| Show lyrics earlier / later | Afficher les paroles plus tôt / plus tard |
| Reset lyrics timing | Réinitialiser le décalage |
| These lyrics are not synchronized. | Ces paroles ne sont pas synchronisées. |
| The source timing does not match this recording, so these lyrics are not synchronized. | Le minutage de la source ne correspond pas à cet enregistrement : ces paroles ne sont pas synchronisées. |
| Back to current line | Revenir à la ligne en cours |
| Play from this line | Lire à partir de cette ligne |
| Instrumental | Instrumental |
| Source: %1 | Source : %1 |

## Audio analysis and waveform seeking (issue #40)

![Tempo, key and waveform with the demo data](screenshots/analysis.png)

### Music Assistant 2.10.16

Sillage reads analysis that the server has already stored. It never starts an analysis, decodes audio or contacts another service. Music Assistant stores Smart Fades results per provider item. `music/item_by_uri` returns them for a track as `audio_metadata` (`bpm` and `musical_key`, such as `"F# minor"`), or null. `audio_analysis/wave_form` returns 1800 RMS energy bins between 0 and 1 covering the track, or null, for a provider item ID and provider instance. Any authenticated user may call both. Beat, downbeat, vocal and spectral data are not exposed through the public API and are not used.

### Live validation

On 17 December 2026, a disposable Music Assistant 2.10.16 container, bound to the loopback interface, indexed three synthetic 44.1 kHz FLAC files with the filesystem provider. Smart Fades was enabled by default in that image. Two files carried a low pulse at 120 and 90 beats per minute over chord tones. The first alternated quiet and loud 10-second sections, the second faded in over 20 seconds, and a third was a steady 440 Hz tone added after the first scan.

Before analysis, `audio_metadata` was null and `audio_analysis/wave_form` returned null for both the provider item and the library ID. After `tasks/run audio_analysis_background_scan`, the server returned 120.0 BPM and E minor for the first file, 90.0214 BPM and F minor for the second, and 1800 bins for each. The first envelope averaged 0.19 and 0.75 over alternating 5-second blocks, as in the fixture. The keys reflect the server's model on synthetic tones, not music theory. Sillage reports them as received. The library ID always returned null, which confirms that provider mappings are required.

```bash
export SILLAGE_TEST_URL=http://127.0.0.1:18140
export SILLAGE_TEST_ANALYZED_TRACK=library://track/2
read -rs -p "Isolated server token: " token
printf '%s' "$token" | XDG_CONFIG_HOME="$(mktemp -d)" ./build/analysis_test liveAnalysis
unset token SILLAGE_TEST_URL SILLAGE_TEST_ANALYZED_TRACK
```

`liveAnalysis` passed for both analyzed tracks: 120 BPM, E, 9A, and 90.0214 BPM, F, 4A, each with 1800 bins over 60 000 ms from the local file mapping.

The release build then ran unmodified under Xvfb at 1320 × 820 with xcb, a private D-Bus session, an isolated configuration, a stand-in `secret-tool` that returned the test token, and sendspin-cli 1.0.1 paired with the disposable server and routed to a PipeWire null sink. With the waveform style selected:

- Playback showed the server envelope with its 10-second sections. A click at 75 % of the bar seeked the server to 45 s. A click at 32.5 % and then the Left key moved it to 19.5 s and back by 5 s, as read from `player_queues/get_active_queue`.
- Pause kept the waveform and position. Resume continued from the server position.
- At the end of the track, the next one showed its own fade-in envelope and, in the queue panel, `90 BPM · F minor · 4A` with `Analysis from Music Assistant`. Repeat returned to the first track and its cached envelope without a new request.
- The tone added after the scan kept the standard bar and showed `No tempo or key from the source for this track.` Smart Fades analyzed it while it played. Playing another track and then the tone again showed `62,6 BPM · A minor · 8A` in the French locale, and its flat envelope.
- Switching to **Standard** in Settings showed the conventional bar and saved `progressStyle`. Switching back restored the waveform.

The demo was also captured offscreen at scale factor 2 with the fixed player and compact density. The bars stayed sharp and the dock kept its height.

### Song page

![Song page with credits, artists and albums in demo mode](screenshots/track.png)

**Go to song** in the media menu of any track, or Ctrl+I for the current track, opens a page with the cover, the artists, album, year and length under their names, and buttons for playback, lyrics and the public link. Then come the waveform with tempo, key and Camelot code, the credits, the editions the source can play, and the albums. While the track plays, its waveform seeks like the progress bar.

- `tests/credits.cpp` checks roles, matching rules, request order and spacing, retries, the cache, late identifiers and the preference against a local HTTP server.
- `tests/analysis_ui.cpp` checks the page sections, one row for each role, a song that the source knows nothing about, that each song waits for its own identifiers, and that analysis requests are shared with the dock. `tests/analysis.cpp` checks the Music Assistant fields and the albums command against a scripted server.
- `SILLAGE_TEST_MUSICBRAINZ=1 ./build/credits_test liveMusicBrainz` asks the public service. On 2026-12-18 it returned a vocalist, an arranger, composer and lyricist, and a producer and mixing engineer for `ルル` by Ado, by ISRC and by search. Coverage varies by song: other recordings had writers only, or nothing.
- The layout was checked in demo mode at 1440 × 900 and 900 × 580 in both themes, and at 1892 × 1004 and 939 × 1004 at the compact density, with long names and many credits. On 2026-12-23 it was also viewed against the [disposable server](#checks) of the artist and album pages.

### Requests and resource impact

With the standard bar and the queue panel closed, Sillage sends no analysis request. Opening the queue panel reads the current track once. The waveform style reads it once and requests `audio_analysis/wave_form` once for the first usable mapping, up to three when earlier mappings return nothing. Lyrics, analysis and envelope share the read. A track change sends at most these requests again. The song page reads its track once and the albums once, and asks analysis and envelope for it once, shared with the dock when it shows the current track. There is no polling and no request for library rows. `tests/analysis.cpp` and `tests/analysis_ui.cpp` count these requests.

In single 10-second samples with `tests/measure.py` during the live playback above, on the home page under Xvfb, Sillage used 3.1 % of one core and 298.8 MiB RSS with the waveform, and 3.2 % and 296.4 MiB with the standard bar. An earlier waveform sample before visiting Settings used 2.8 % and 281.1 MiB. The difference is within the noise of these short software-rendered runs. An envelope takes about 7 KiB, and at most 12 are cached.

### Limits

- Only tracks that the server has analyzed show data. Streaming items depend on the server's own analysis, which only scans local files in the background.
- A track repeated by itself keeps the first answer until another track plays.
- MusicBrainz has no page of the source for the people it names. Only those whom the source lists as artists of the song are links.
- Native Wayland under Hyprland, a real music library and screen readers were not checked on a live server. The provider UI suite covers both player styles and compact density offscreen.
- The immersive view reuses the same progress bar and `analysis.peaks()`. The envelope is not suitable for beat-synchronized effects.

### Interface strings

The new strings are English. French translations for #7:

| English | Français |
|---|---|
| Standard / Waveform | Standard / Forme d’onde |
| Playback position | Position de lecture |
| Loudness waveform from %1 | Forme d’onde de volume fournie par %1 |
| Volume | Volume |
| %1 BPM | %1 BPM |
| %1 major / %1 minor | %1 majeur / %1 mineur |
| Analysis from %1 | Analyse fournie par %1 |
| Tempo %1 beats per minute | Tempo de %1 battements par minute |
| Key %1 / Camelot %1 | Tonalité %1 / Camelot %1 |
| Synthetic demo analysis | Analyse de démonstration synthétique |
| Go to song | Voir le morceau |
| Go to album | Voir l’album |
| Go to %1 | Voir %1 |
| Artist / Artists / Album / Albums | Artiste / Artistes / Album / Albums |
| Year / Length | Année / Durée |
| Credits / Invented demo credits | Crédits / Crédits de démonstration inventés |
| Looking for credits on MusicBrainz… | Recherche des crédits sur MusicBrainz… |
| MusicBrainz has no credits for this song yet. | MusicBrainz n’a pas encore de crédits pour ce morceau. |
| Add credits on MusicBrainz | Ajouter des crédits sur MusicBrainz |
| MusicBrainz did not recognize this song. | MusicBrainz n’a pas reconnu ce morceau. |
| MusicBrainz did not recognize this song. Add an ISRC or a MusicBrainz ID to its tags, for example with MusicBrainz Picard. | MusicBrainz n’a pas reconnu ce morceau. Ajoutez un ISRC ou un identifiant MusicBrainz à ses tags, par exemple avec MusicBrainz Picard. |
| MusicBrainz could not be reached. / Try again | Impossible de joindre MusicBrainz. / Réessayer |
| Copy link / Link copied | Copier le lien / Lien copié |
| Song credits | Crédits des morceaux |
| Tempo / Key / Camelot | Tempo / Tonalité / Camelot |
| Lyrics / Pause | Paroles / Pause |
| Play the track to seek in its waveform | Lancez le morceau pour vous déplacer dans sa forme d’onde |
| Loading the waveform… | Chargement de la forme d’onde… |
| Available on / Unavailable | Disponible sur / Indisponible |
| %1 bit / %1 kHz / %1 kbps | %1 bits / %1 kHz / %1 kb/s |
| Local files / Network share | Fichiers locaux / Partage réseau |

## Home page sections (issue #28)

![Home page against a disposable Music Assistant 2.10.16 server with an invented library](screenshots/home-music-assistant.png)

### Music Assistant 2.10.16

Checked in the server source at tag 2.10.16 and on two live servers with schema 65.

- `music/recommendations` returns recommendation folders from every provider with recommendation support. A folder has `item_id`, `provider`, `name`, `subtitle`, `icon`, `type`, `enabled_by_default`, `supports_provider_filter` and `items`. It reports `media_type: folder` and `is_playable: false`.
- `music/recommendations/items` takes `provider` and `item_id` and returns the items of one folder. Items are media items, `ItemMapping` values without artists or artwork, or browse folders. The server catches provider errors and answers with an empty list, so Sillage cannot tell a failed folder from an empty one. Both are hidden.
- `providers` requires the `providers.read` scope. Without it Sillage shows no origin.
- Streaming stations arrive as playlists with `is_dynamic: true`.

### Music Assistant 2.11.0

Checked in the code of a 2.11.0 server and of its web client on 22 December 2026.

- Apple Music stations arrive as radios. `is_dynamic` is false only for live broadcasts.
- Apple Music enables only its first sections by default, so a section with personalized stations can start turned off.
- The web client stores the rows chosen by an account in the user preference `discover.rows`, as the lists `shown`, `hidden` and `order` of folder URIs such as `instance://folder/id`. The answer to `auth` carries the user preferences. Sillage reads the first two when it connects, so a change made later appears after the next connection.

The **recommendations** suite covers dynamic radios and chosen rows with a scripted server. The owner of a 2.11.0 server then found the rows of their account in Sillage, on 22 December 2026.

### Live validation

On 17 December 2026, a disposable 2.10.16 container indexed six synthetic FLAC tracks in three albums with the filesystem provider. Library Recommendations, MusicBrainz and Last.fm had recommendation support. Only Library Recommendations returned folders: 16, of which `in_progress`, `recently_played` and `recently_added_albums` are enabled by default. After `music/mark_played`, Recently played held a track and an album as item mappings. The screenshot shows that page with the provider as origin. The empty In progress folder is hidden. Covers are placeholders because the fixtures have no artwork.

```bash
export SILLAGE_TEST_URL=http://127.0.0.1:18128 SILLAGE_TEST_SHELVES=1
read -rs -p "Isolated server token: " token
printf '%s' "$token" | ./build/recommendations_test liveShelves
unset token SILLAGE_TEST_URL SILLAGE_TEST_SHELVES
```

`liveShelves` passed. It lists the three default folders and loads each one: In progress empty, Recently played with a track and an album, Recently added albums with three albums.

The same day, with the owner's agreement, Sillage read the owner's own server through its saved connection, without changing anything and without starting playback. Library Recommendations, MusicBrainz, Last.fm and Apple Music had recommendation support. The default folders were 12 personalized Apple Music stations as dynamic playlists, six Last.fm folders of artists or tracks and three library folders. Four Last.fm folders took about 13 s each and the others under 0.03 s, which is why four shelves load at once. Last.fm items carry Apple Music URIs. Opening one of these artists resolved to the library artist with its tracks and albums. The application showed every non-empty folder with its origin. These screenshots are not published because they show the owner's listening history.

MusicBrainz returned no folder on either server.

### Behavior and limits

- Stations play when clicked. They are not queued and offer no favorite or dislike, because Sillage has not verified these actions on dynamic playlists or radios. **Playing a station was not exercised on the owner's server**, to avoid sound on their outputs. It remains to be checked on a desktop. On 18 December 2026, the owner ran the branch build on their desktop and reported that the home page worked, without reporting on station playback.
- Podcasts, audiobooks, genres, folders and unknown types are dropped until Sillage can render them. Recommendation rows containing only these kinds are hidden.
- Folders that the server disables by default are shown only when the account turned them on in the official client. Sillage has no setting of its own yet.
- Folder titles and subtitles come from the server in its language. Sillage does not translate them.
- Every shelf shows at most 24 items. Source shelves have no **See all**, because Music Assistant offers no complete listing for a folder. Library shelves open the matching library page.
- Screenshots use the offscreen software renderer, which omits rounded covers.
- Native Wayland under Hyprland, keyboard navigation inside rails, screen readers and HiDPI were not checked for this change.

### Resource impact

The page sends no request until it is shown, loads shelves as the view reaches them and keeps no timer. With the Release demo, offscreen with the software renderer, two 10-second idle samples with `tests/measure.py` gave 0.00% CPU and 135.1 to 135.3 MiB RSS for this branch, against 0.00% and 134.7 to 135.4 MiB for `main` at `cb90e6b`. These short runs give an order of magnitude, not a GPU measurement.

### Interface strings

The new strings are English. French translations for #7:

| English | Français |
|---|---|
| Loading… | Chargement… |
| Nothing to show yet. Add music to your library and it will appear here. | Rien à afficher pour l’instant. Ajoutez de la musique à votre bibliothèque et elle apparaîtra ici. |
| The source did not answer. | La source n’a pas répondu. |
| Some sections could not be updated. | Certaines sections n’ont pas pu être mises à jour. |
| This section could not be loaded. | Cette section n’a pas pu être chargée. |
| Try again | Réessayer |
| See all | Tout voir |
| Previous / Next | Précédent / Suivant |
| Your library | Votre bibliothèque |
| Albums / Artists / Playlists / Tracks | Albums / Artistes / Playlists / Morceaux |
| Radio / Station | Radio / Station |

## Artist and album pages (issue #10)

See [complete artists and albums](architecture.md#complete-artists-and-albums) for the rules. They were written against the source code of Music Assistant 2.11.0 and the counters of a real library with the Apple Music provider, read without opening a session. The scripted server of the **listings** suite repeats the shapes found there.

| Fact | Source |
|---|---|
| A library artist lists only what the library holds | `controllers/music/media/artists.py` |
| The server keeps 100 releases of an artist at Apple Music, and reads only the first page of the top songs, which has ten. Apple has more | `providers/apple_music/media.py` |
| The name takes the place of the ID when Apple Music leaves the relation out | `providers/apple_music/parsers.py` |
| A release of Apple Music can be a single, a compilation, a live album or a soundtrack, never an EP, which therefore stands among the albums | `providers/apple_music/parsers.py` |
| `player_queues/play_media` plays nothing when `start_item` is not in the album | `controllers/player_queues/media_resolver.py` |

### Behavior and limits

- **Play** on an artist sends the artist to the server, which chooses the songs. By default it plays those of the library first.
- An artist with more than 100 releases at a service shows the newest ones and every release of the library.
- An album known by its name stays without a picture when no song of it has one, and lists only the songs of the library when none of them has a web address.
- A picture that arrives after 1.5 s appears at the next visit of the list.

### Checks

On 2026-12-22 the artist page was captured at 1440 × 900 and 900 × 580 in both themes, and at 1892 × 1004 and 939 × 1004 at the compact density, with public domain photos. Over a white, a black and a crowded test photo at 1440 × 900, the lowest contrast was 5.2:1 for the name and 6.9:1 for the facts. The library pages were captured the same day in the same windows and themes. Scrolling 120 demo albums at 1920 × 1080 stayed at 60 frames per second, with 24.0 % of one core instead of 21.5 % for the former grid without light.

On 2026-12-23 the application ran under Xvfb with Mesa against a disposable 2.11.0 server, on a network without Internet access. It held 60 invented songs in 14 albums by 8 artists, and two silent outputs. The home page, the library pages, an album, an artist, a song, a playlist, both panels, the suggestions and the results of a search were viewed at 1892 × 1004 and 939 × 1004 at the compact density, and at 1440 × 900 in the light theme. The outputs, the tab of the source and the fullscreen player were viewed in one window each. A playlist was created, filled, renamed and deleted from the interface. This showed five defects that the demo hides, now fixed and covered by tests:

- The playing song was not marked in playlists, which list the address of the service while the queue uses the one of the library.
- An empty row of the home page left its space behind.
- The name of a single artist was cut on the song page.
- The page of the playing song offered **Pause** where the output can only stop.
- With little room, every artist of a song was cut. The first names now stay whole.

Beside an open panel, the pages also passed under it in small windows. They now stay beside it at 939 × 1004, 1100 × 760 and 900 × 580.

The same day, each of the 140 interface cases ran alone on an NVIDIA GeForce RTX 4060 Laptop GPU with driver 620.85.02, in a headless gamescope 3.17.3, as a Wayland client with OpenGL ES 3.2 and as an XWayland client with OpenGL 4.6. Of these 280 runs, 279 passed. In the other one the window never appeared, after an error of the compositor, and the same case then passed 30 times out of 30. The cases are those of the suites named `*_ui`. The software renderer skips the ones that read a shader.

One of them, on Wayland:

```sh
env -u WAYLAND_DISPLAY -u DISPLAY gamescope --backend headless --expose-wayland -W 1920 -H 1080 -- \
  env QT_QPA_PLATFORM=wayland ./build/pages_test bandContrast
```

For XWayland, the inner command starts with `env -u WAYLAND_DISPLAY QT_QPA_PLATFORM=xcb`. This version of gamescope crashes when it closes, after the result of the test. Run `ulimit -c 0` first, or each run leaves a crash file of 4 MB on the disk.

Later that day, `liveSongs` passed on another disposable 2.11.0 server, with 63 local songs and a silent sendspin-cli 1.0.1 output:

- The chosen song was heard after 0.15 s. The 62 others were in the queue within 0.9 s, in the order of the list.
- Another choice, an emptied queue and another client ended the list when they came 0, 60 and 300 ms after its start. Up to ten songs still joined what the other client had just started.
- An album, an artist and a playlist were named as the page that plays, and the end of the queue was reported.

By default, this server adds 25 songs of its own choice five seconds after the last song of a queue starts. They did not come back after the queue was emptied. The test replaces the queue of its output:

```sh
SILLAGE_TEST_QUEUE_OUTPUT='<disposable output ID>' SILLAGE_TEST_URL=http://127.0.0.1:8095 \
  QT_QPA_PLATFORM=offscreen XDG_CONFIG_HOME=/tmp/sillage-queue \
  ./build/queue_test liveSongs < token.txt
```

These disposable servers had no music service. The owner of a server with Apple Music opened artist pages on their own library on 22 and 23 December 2026. They found compilations among the albums, which have had their own row since.

Not checked: services other than Apple Music, long lists of songs from a music service, the versions of titles with a live server, these screens in a Hyprland session, an Xorg session, other GPUs, a physical HiDPI screen, and a screen reader.

### Cost of the new screens

Measured at 1892 × 1004 on the same GPU with OpenGL ES 3.2, full motion, a scripted source and runs of 6 to 7 seconds. They give an order of magnitude.

| Window | Frames per second | One core | RSS |
|---|---:|---:|---:|
| Paused, with or without the lyrics or a menu | 0 | 0.3–0.4 % | 283–342 MiB |
| Playing, with or without the queue | 1 | 0.6 % | 283–300 MiB |
| Playing with the lyrics | 32 | 7.2–7.7 % | 283–335 MiB |
| Scrolling the queue panel | 60 | 20.5–20.6 % | 284 MiB |

The former panels took 7.2 to 7.4 % with the lyrics and 20.8 to 22.1 % while scrolling. An album page with the animated glass takes 9.6 to 10.6 % of one core, against 9.7 to 9.9 % before its colours could fade.

Scrolling 4,000 songs at 1,440 pixels per second stays at 60 frames per second. When half of the songs have a version, it takes 22.6 % of one core on average, against 21.3 % when Sillage did not show versions. Without any version, the difference is within the spread of the runs.

### Interface strings

The screens reviewed for #10 use the strings below, besides those listed in the other sections. They are English, beside older French ones, until the translation layer of #7. French translations for it:

**Pages**

| English | Français |
|---|---|
| Top tracks / Latest release / Similar artists | Meilleurs titres / Dernière sortie / Artistes similaires |
| Singles and EPs / Compilations | Singles et EP / Compilations |
| Single / EP / Compilation / Live album / Soundtrack | Single / EP / Compilation / Album live / Bande originale |
| About / Read more / Show less | À propos / Lire la suite / Réduire |
| Born / Formed / Genres | Naissance / Formation / Genres |
| 1 album / %1 albums | 1 album / %1 albums |
| 1 artist / %1 artists | 1 artiste / %1 artistes |
| 1 playlist / %1 playlists | 1 playlist / %1 playlists |
| 1 release / %1 releases | 1 sortie / %1 sorties |
| %1 min / %1 h %2 min | %1 min / %1 h %2 min |
| Title / Year / Length / Time | Titre / Année / Durée / Durée |
| Available on | Disponible sur |
| Play %1 / Stop | Lire %1 / Arrêter |
| Listen | Écouter |

**Search**

| English | Français |
|---|---|
| Best result / All results / Enter | Meilleur résultat / Tous les résultats / Entrée |
| Ctrl K | Ctrl K |

**Outputs and panels**

| English | Français |
|---|---|
| Audio output / This computer / Connecting… | Sortie audio / Cet ordinateur / Connexion… |
| Choose an audio output / No audio output available | Choisissez une sortie audio / Aucune sortie audio disponible |
| Connecting to this computer… / Starting the audio output | Connexion à cet ordinateur… / Démarrage de la sortie audio |
| This audio output has no volume control. | Cette sortie audio n’a pas de réglage de volume. |
| This computer could not be found. Check the audio settings. | Cet ordinateur reste introuvable. Vérifiez les réglages audio. |
| Sendspin does not answer. Check its version and address, then choose this computer again. | Sendspin ne répond pas. Vérifiez sa version et son adresse, puis choisissez de nouveau cet ordinateur. |
| Active output | Sortie active |
| Nothing is playing / Lyrics will appear here. | Aucune lecture / Les paroles s’afficheront ici. |
| The queue is empty | La file d’attente est vide |
| Delete / Open | Supprimer / Ouvrir |
| Demo / Demo without audio | Démo / Démo sans audio |

**Appearance and layout**

| English | Français |
|---|---|
| Theme color / Accent / Text / Reflection / Tint | Couleur du thème / Accent / Texte / Reflet / Teinte |
| The colors of the whole window. | Les couleurs de toute la fenêtre. |
| Buttons, selection and playback. | Les boutons, la sélection et la lecture. |
| Columns / The background of navigation and of the panels. | Colonnes / Le fond de la navigation et des panneaux. |
| Satin glass / Solid / Amber and blue | Verre satiné / Unies / Ambre et bleu |
| Pattern / The pattern behind the pages. | Motif / Le motif derrière les pages. |
| Random / Animated | Aléatoire / Animé |
| A new one each time Sillage opens. / Moves only with full animations. | Un nouveau à chaque ouverture de Sillage. / Bouge seulement avec les animations complètes. |
| New pattern / Keep this pattern | Nouveau motif / Garder ce motif |
| This renderer uses a static gradient. | Ce moteur de rendu utilise un dégradé fixe. |
| Covers / What the music changes in the window. | Pochettes / Ce que la musique change dans la fenêtre. |
| Page background from the cover / Columns in the colors of what plays | Fond de page tiré de la pochette / Colonnes aux couleurs de ce qui joue |
| Glass / Motion / Speed | Verre / Animations / Vitesse |
| Font and colors / Font | Police et couleurs / Police |
| Replaces a value of the theme. / Use the value of the theme | Remplace une valeur du thème. / Utiliser la valeur du thème |
| Custom values / Use the file values / Reload the theme file | Valeurs personnalisées / Utiliser les valeurs du fichier / Recharger le fichier du thème |
| Density / The space between items. | Densité / L’espace entre les éléments. |
| Player / Its shape and its place. | Lecteur / Sa forme et sa place. |
| Floating / Fixed, bottom / Fixed, top | Flottant / Fixe, en bas / Fixe, en haut |
| Progress / Bar | Progression / Barre |
| The waveform comes from the source. Without one, the bar stays. | La forme d’onde vient de la source. Sans elle, la barre reste. |

**Source and first launch**

| English | Français |
|---|---|
| Source / Your library and your players. | Source / Votre bibliothèque et vos lecteurs. |
| Connect your library with the address of the server and a token created in your Music Assistant profile. | Connectez votre bibliothèque avec l’adresse du serveur et un jeton créé dans votre profil Music Assistant. |
| Server address / Personal access token / Remember in the keyring / Connect | Adresse du serveur / Jeton d’accès personnel / Mémoriser dans le trousseau / Se connecter |
| HTTP sends the token in clear text. Use HTTPS or a local network that you trust. | HTTP envoie le jeton en clair. Utilisez HTTPS ou un réseau local de confiance. |
| Edit the connection / Forget this server | Modifier la connexion / Oublier ce serveur |
| Certificate / Its authority is unknown, and you accepted it. / Stop trusting it and disconnect | Certificat / Son autorité est inconnue, et vous l’avez accepté. / Ne plus lui faire confiance et se déconnecter |
| Listening / Where the music plays. | Écoute / Où la musique est jouée. |
| This computer becomes a player of Music Assistant. / This computer is the active output. | Cet ordinateur devient un lecteur de Music Assistant. / Cet ordinateur est la sortie active. |
| The player is connecting to Music Assistant… | Le lecteur se connecte à Music Assistant… |
| Check the Sendspin port and take Sillage out of any group, then switch this off and on. | Vérifiez le port Sendspin et retirez Sillage de tout groupe, puis désactivez et réactivez ceci. |
| Sendspin address / Pairing / Waiting for the code… | Adresse Sendspin / Association / En attente du code… |
| In Music Assistant, open the settings of the Sillage player, start pairing and type this code. | Dans Music Assistant, ouvrez les réglages du lecteur Sillage, lancez l’association et saisissez ce code. |
| Restart Sillage without --demo to connect. | Relancez Sillage sans --demo pour vous connecter. |

**Services**

| English | Français |
|---|---|
| Services / Share what plays | Services / Partager ce qui joue |
| Shows what you listen to in the Discord app of this computer. Your Discord settings decide who sees it. | Affiche ce que vous écoutez dans l’application Discord de cet ordinateur. Vos réglages Discord décident qui le voit. |
| Nothing is sent to Discord. / Closed / Connected | Rien n’est envoyé à Discord. / Fermé / Connecté |
| Show / With the playing time / With a link to the song / With “%1” | Afficher / Avec la durée de lecture / Avec un lien vers le morceau / Avec « %1 » |
| Picture / Cover / Icon / Playing time / Public link | Image / Pochette / Icône / Durée de lecture / Lien public |
| A cover without a public address is replaced by the Sillage icon. | Une pochette sans adresse publique est remplacée par l’icône de Sillage. |
| Your own words / Only {title}, {artist} and {album} can be replaced. | Vos propres mots / Seuls {title}, {artist} et {album} peuvent être remplacés. |
| Reset the Discord options | Réinitialiser les options Discord |
| Show the credits | Afficher les crédits |
| Opening the page of a song asks MusicBrainz, an open music database, who made it. No account is needed. | Ouvrir la page d’un morceau demande à MusicBrainz, une base de données musicale ouverte, qui l’a créé. Aucun compte n’est nécessaire. |
| MusicBrainz receives the identifiers of the recording, or its title, artist and duration. | MusicBrainz reçoit les identifiants de l’enregistrement, ou son titre, son artiste et sa durée. |

## Order and search of a list (issue #70)

See [order and search of a list](architecture.md#order-and-search-of-a-list) for the rules.

### Music Assistant API

Read in the source code of 2.10.16 and 2.11.0, then checked on 25 December 2026 against a disposable server of each version.

| Need | Command | Notes |
|---|---|---|
| Sort the library | `music/tracks/library_items` | By title, artist or duration. No version sorts it by album. |
| Search a section of the library | `library_items` with `search` | One text as it is, in the names, then in the names of the artists. |
| Sort a playlist | `music/playlists/playlist_tracks` with `sort_field` | Since 2.11.0. Each row keeps its `position`. |
| Go on with a sorted playlist | `player_queues/play_media` with `start_item` and `sort_field` | Since 2.11.0. The playlist stays the origin of the queue. |

### Behavior and limits

- **On 2.10.16, a sorted playlist plays at most 100 songs from the chosen one.** Sillage sorts it, and the server knows nothing about that order. In its own order, the whole playlist follows.
- A search in the library asks for 200 items at once. When several words are each in the names of more than 200 items, a song that holds them in two different names can be missing.
- What a search finds in the library comes in one order when it fits in one answer. Longer answers keep the order of the server, which puts the names first.
- An album cannot be sorted or searched. Ctrl+F leads to the search of everything there.
- When a song is in a sorted playlist several times, 2.11.0 goes on after its first copy.

### Live check

`liveLists` passed on both versions, on a closed network, with 5,060 invented local songs and a silent sendspin-cli 1.0.1 output. It read the first 300 songs of the library in each order and direction, and found 40 of them by the last word of their title and the first one of their artist, in capitals and without accents. On 2.11.0 it then sorted a playlist of 100 songs in every order and direction. The queue of the server was the rest of the page each time, from the chosen song and after two songs of a search.

The test replaces the queue of its output, and creates and deletes a playlist:

```sh
SILLAGE_TEST_QUEUE_OUTPUT='<disposable output ID>' SILLAGE_TEST_URL=http://127.0.0.1:8095 \
  QT_QPA_PLATFORM=offscreen XDG_CONFIG_HOME=/tmp/sillage-library \
  ./build/library_test liveLists < token.txt
```

With a playlist of 5,000 of these songs, 2.11.0 answered in 0.4 to 0.6 s in any order, and in 0.3 s when it had to play the last 2,500 of them. Sillage does not wait for that: on the same computer, the page changed 14 ms after a click on a column and 15 ms after a letter of a search, with the software renderer.

Not checked: a playlist of a music service in another order, a group of outputs, a Hyprland session and a screen reader.

### Interface strings

| English | Français |
|---|---|
| Title / Artist / Album / Time | Titre / Artiste / Album / Durée |
| Sort by title / Sort by artist / Sort by album / Sort by time | Trier par titre / Trier par artiste / Trier par album / Trier par durée |
| Ascending / Descending | Croissant / Décroissant |
| Search in this list / Search in this list (Ctrl+F) | Rechercher dans cette liste / Rechercher dans cette liste (Ctrl+F) |
| Close the search | Fermer la recherche |
| No results | Aucun résultat |
| Playlist order | Ordre de la playlist |

## Playing song and playback keys (issue #71)

See [back to the song that plays](architecture.md#back-to-the-song-that-plays) and [keyboard and mouse](architecture.md#keyboard-and-mouse) for the rules.

### Behavior and limits

- Ctrl+J leads where the source says that the music comes from. **Music Assistant tells it since 2.11.0**, for a playlist, an album or an artist. For songs that it got one by one, it is the page where they were started in this window. Without one, as for a playlist with 2.10.16, it is the open list if the song is there, else the album of the song.
- That page is forgotten when something else starts, when the window closes or when the connection ends. Songs started from the home page, from a suggestion or from another client have none.
- A radio station, and a song without an origin nor an album, lead nowhere. The menu has no line for them.
- When a playlist repeats a song, Ctrl+J finds the copy that plays only if the source tells which one it is. Else it is the first one.
- An artist opens on all of their tracks, not on their page, which only shows a few.
- M gives back the last level that stayed on this output, whoever changed it. After Sillage starts with a silent output, that is 65%.
- The keys follow the letters of the keyboard layout, and cannot be changed yet.

Not checked: a Hyprland session, other keyboard layouts than French and English, and a screen reader.

### Interface strings

| English | Français |
|---|---|
| Show in list | Afficher dans la liste |
| Go to playlist | Voir la playlist |
| Go to tracks by %1 | Voir les morceaux de %1 |
| Go to search results | Voir les résultats de la recherche |
| From %1 | Depuis %1 |
| Mute or restore volume (M) | Couper ou rétablir le son (M) |
| Shuffle (Ctrl+S) / Repeat (Ctrl+R) | Aléatoire (Ctrl+S) / Répéter (Ctrl+R) |

## Several songs at once (issue #72)

See [several songs at once](architecture.md#several-songs-at-once) and [songs dragged to a playlist](architecture.md#songs-dragged-to-a-playlist) for the rules.

### Behavior and limits

- Songs that the playlist already holds are skipped by Music Assistant. The message then tells how many of them joined it.
- Songs that cannot play stay out of the queue, and still join a playlist.
- Picking everything in a library loads its other pages once an action is chosen. When one of them does not come, or when the selection ends before, nothing is done.
- **A song that the server has already loaded stays before those that play next.** When it loads one while a long selection still joins the queue, that song comes before the rest of the selection.
- 2.10.16 does not keep several songs together in a shuffled queue. They join it one by one there.
- The songs of the open playlist cannot be dropped on that same playlist.
- A finger taps and scrolls. It neither picks nor drags a song, and a long press opens no menu.

### Live check

On 25 December 2026, disposable servers 2.10.16 and 2.11.0 ran on a closed network, each with 60 invented local songs and a silent sendspin-cli 1.0.1 output. `liveJoin` passed on both:

- 25 songs joined the queue after 0.35 s, right behind the current one and in their order. 12 others then came behind all of them.
- 8 songs stayed together in a shuffled queue, after 0.25 s on 2.11.0 and 0.36 s on 2.10.16.
- 3 songs joined a queue that was over, and Play went on with the first of them.
- On 2.11.0, 25 songs added to a queue of two came before the 25 others that the server had put there by itself, as it does by default when a queue is nearly over.

It replaces the queue of its output, switches the songs that the server adds by itself off there, and needs a library of 60 songs:

```sh
SILLAGE_TEST_QUEUE_OUTPUT='<disposable output ID>' SILLAGE_TEST_URL=http://127.0.0.1:8095 \
  QT_QPA_PLATFORM=offscreen XDG_CONFIG_HOME=/tmp/sillage-queue \
  ./build/queue_test liveJoin < token.txt
```

`liveReorder` and `liveSongs` passed again on both, and so did `livePlaylists`, which now [edits several rows at once](#playlist-editing-issue-35). `liveSongs` starts something from another client once the first song of a list plays. When that client was faster, the 59 other songs of the list sometimes joined its music on 2.10.16.

The whole window then ran against both servers. Three picked songs were dragged to a playlist, two left another one, a whole library joined the queue after 0.3 to 0.4 s, and the songs found by a search played next. The only difference is that 2.10.16 does not name the playlist that plays.

### Pointer, graphics card and cost

- With Qt 6.12.1, a headless test compositor sent native Wayland pointer events: a drag of one song and of two, a drop elsewhere, plain clicks, and the wheel and the touchpad before and after a drag.
- **selection_ui**, **drag_ui** and **input_ui** ran on an NVIDIA GeForce RTX 4060 Laptop GPU with driver 620.85.02, as a Wayland client of a headless gamescope 3.17.3. The last two passed 4 times out of 4. The first one passed 8 times out of 10. In the two others, the compositor did not show a window within 5 seconds.
- These runs showed that a list did not always follow a finger, and that a tap went back a page. Both came from handlers of mouse buttons that also answered to fingers, and are now fixed. The fingers are those of Qt Test.
- In a playlist of 5,000 songs, with the software renderer, Ctrl+A took 11 ms, another order with all of them picked 27 ms, their menu 18 ms, and sending them to the queue 12 ms.

Not checked: a Hyprland session, a real touch screen, a screen reader, a music service, and grouped outputs.

### Interface strings

| English | Français |
|---|---|
| Clear selection | Effacer la sélection |
| Remove from playlist… | Retirer de la playlist… |
| %1 tracks / All tracks | %1 morceaux / Tous les morceaux |
| Remove %1? | Retirer %1 ? |
| They leave “%1”. Nothing else changes. | Ils quittent « %1 ». Rien d’autre ne change. |
| Remove | Retirer |
| %1 tracks added to “%2” / %1 of %2 tracks added to “%3” | %1 morceaux ajoutés à « %2 » / %1 morceaux sur %2 ajoutés à « %3 » |
| %1 tracks removed from the playlist | %1 morceaux retirés de la playlist |
| Some tracks could not be loaded. Nothing was changed. | Certains morceaux n’ont pas pu être chargés. Rien n’a changé. |
| The selection ended before all tracks were loaded. Nothing was changed. | La sélection s’est terminée avant le chargement de tous les morceaux. Rien n’a changé. |

## Playlist editing (issue #35)

| Chooser | Deletion, 900 × 580 | Read-only |
|---|---|---|
| ![Add to playlist](screenshots/playlist-chooser.png) | ![Delete a playlist](screenshots/playlist-delete-compact.png) | ![Read-only playlist](screenshots/playlist-read-only.png) |

The screenshots show demo data under Xvfb.

### Music Assistant API

The reference is Music Assistant 2.11.0. Checked on 19 December 2026 against a disposable server, with an administrator token and in its source code.

| Action | Command | Restriction |
|---|---|---|
| Create | `music/playlists/create_playlist` | Needs `library.write`. |
| Add | `music/playlists/add_playlist_tracks` | The server skips tracks that the playlist holds. It has no way to add a duplicate on purpose. |
| Remove a row | `music/playlists/remove_playlist_tracks` | Identified by position. The server compares the URI and refuses a mismatch. |
| Rename | `music/playlists/update` | Needs to be the owner of the playlist, or `library.manage`, which only administrators have. |
| Delete | `music/library/remove_item` | Deletes the playlist only when Music Assistant stores it. |

- **Playlists of a music service cannot be renamed or deleted from Sillage.** The server would rename only its own copy, and remove the playlist from the library without deleting it on the service. Sillage does not offer either action there, rather than present something else as a rename or a deletion.
- Dynamic and generated playlists, and those whose provider does not support edits, are read-only.
- **A new name can be lost on the server.** When a playlist is first opened after it received tracks, 2.11.0 builds its cover and its genres, then saves the copy that it read before. A name given in between is lost. Sillage shows the one that the server kept.

### Automated coverage

`playlists` covers the queue of edits, late answers, disconnection, rights by scope, owner and provider, repeated tracks, concurrent changes, failed and refused tasks, and reused IDs against a scripted server. `playlists_ui` covers the menus, chooser, filter, dialogs, keyboard and focus at 1280 × 800 and 900 × 580, read-only playlists, scroll position and selection, deletion and its cancellation, loss of the source, fullscreen and the demo. It also measures the text of a dialog over plain sheets of six colours in both themes, on the glass and in the name field. `menus_ui` covers the list of outputs beside each of its buttons, with more outputs than the window can hold, the choice of an output and of this computer, the keyboard, playing without an output in both players, the demo, and what is highlighted when the media menu opens.

### Live check

`livePlaylists` ran against 2.11.0, and against 2.10.16 for compatibility. It created a playlist, added three tracks, tried to add one again, removed a track from another connection's point of view and confirmed that the outdated removal was refused, removed the right row, renamed the playlist, reconnected, read the result back and deleted the playlist. Since [issue #72](#several-songs-at-once-issue-72), it also adds two tracks at once, removes two rows in one edit, and checks that both stay when one of them is not where it was. The server needs three tracks.

```sh
SILLAGE_TEST_PLAYLISTS=1 SILLAGE_TEST_URL=http://127.0.0.1:8095 \
  QT_QPA_PLATFORM=offscreen XDG_CONFIG_HOME=/tmp/sillage-playlists \
  ./build/playlists_test livePlaylists < token.txt
```

Not checked live: accounts without administrator rights, playlists of a music service, and playback during an edit. Automated tests cover these rights and check that an edit sends no playback command. Native Wayland, HiDPI and screen readers were not checked for this change.

### Interface strings

| English | Français |
|---|---|
| Add to playlist… / Add to playlist | Ajouter à une playlist… / Ajouter à une playlist |
| Remove from playlist | Retirer de la playlist |
| New playlist | Nouvelle playlist |
| Rename playlist… / Delete playlist… | Renommer la playlist… / Supprimer la playlist… |
| Find a playlist | Rechercher une playlist |
| Loading playlists… | Chargement des playlists… |
| Your playlists could not be loaded. | Vos playlists n’ont pas pu être chargées. |
| No playlist accepts tracks yet. | Aucune playlist n’accepte encore de morceaux. |
| No playlist has this name. | Aucune playlist ne porte ce nom. |
| With “%1” | Avec « %1 » |
| Name / Create / Rename / Cancel | Nom / Créer / Renommer / Annuler |
| Delete “%1”? | Supprimer « %1 » ? |
| The playlist is deleted for good. Its tracks stay in your library. | La playlist est supprimée définitivement. Ses morceaux restent dans votre bibliothèque. |
| Delete | Supprimer |
| Read-only | Lecture seule |
| Added to “%1” / Already in “%1” | Ajouté à « %1 » / Déjà dans « %1 » |
| Removed from the playlist / “%1” was deleted | Retiré de la playlist / « %1 » a été supprimée |
| “%1” was created, but nothing was added. | « %1 » a été créée, mais rien n’y a été ajouté. |
| The connection was lost. Check your playlist before trying again. | La connexion a été perdue. Vérifiez votre playlist avant de réessayer. |
| This playlist changed in the meantime. Nothing was removed. | Cette playlist a changé entre-temps. Rien n’a été retiré. |
| The source did not confirm this change. | La source n’a pas confirmé cette modification. |
| The playlist could not be changed. | La playlist n’a pas pu être modifiée. |

## Queue reordering (issue #36)

| Side panel | Fullscreen |
|---|---|
| ![Dragging a row in the side panel](screenshots/queue-reorder.png) | ![Dragging a row in fullscreen](screenshots/queue-reorder-fullscreen.png) |

The screenshots show demo data under Xvfb.

### Music Assistant API

Read in the source code of 2.10.16 and 2.11.0, then checked on 20 December 2026 against a disposable server of each version.

| Step | Command | Notes |
|---|---|---|
| Confirm the route | `player_queues/get_active_queue` | Also gives the last entry that the player holds. |
| Read the order | `player_queues/items` | A window around the entry and its destination. |
| Move | `player_queues/move_item` | `queue_item_id` and a relative `pos_shift`. Needs `queues.control`. |
| Verify | `player_queues/items` | A shift out of the queue returns success without moving anything. |

- **The next track stays in place once the player has loaded it**, usually near the end of the current one. Both servers refuse to move it, and Sillage then hides its handle.
- **Shuffle.** A move changes the shuffled play order. When shuffle is switched off, 2.10.16 goes back to its own order and forgets every move made by hand, earlier ones included. 2.11.0 kept the moves made before the shuffle, but not those made during it. Repeat makes no difference.
- Queues that Music Assistant fills by itself (`is_dynamic`) cannot be reordered.
- Two simultaneous edits from different clients remain possible between the read and the move, since the server has no conditional move. Sillage detects the result, shows the order of the server and says so.

### Automated coverage

`queue` checks the moves in `Playback` and the Music Assistant adapter against a scripted server: duplicates, invalid places, one request at a time, refusals and late answers, concurrent changes, unlisted entries, dynamic queues, disconnection and another output. `queue_ui` drags, cancels, scrolls at the edges and moves rows from the keyboard and the menu in the side panel and in fullscreen, at 1280 × 800, 900 × 600 and 760 × 1300. It also checks that clicks, links, removal and the menu still work, a source without reordering, and the demo. Both suites passed with Qt 6.12.1 on Arch Linux and Qt 6.8.2 on Debian 13.

### Live check

`liveReorder` passed on 2.10.16 and 2.11.0 with silent tracks and a sendspin-cli 1.0.1 null output. A second connection read the order of the server after each step. Exactly the named one of three entries of the same track moved, the current entry, state and position went on, and the order survived a reconnection. An outdated move was refused, shuffle and repeat behaved as above, the loaded next track was locked, and removal, play next and jump still found the right entries.

```sh
SILLAGE_TEST_QUEUE_OUTPUT='<disposable output ID>' SILLAGE_TEST_URL=http://127.0.0.1:8095 \
  QT_QPA_PLATFORM=offscreen XDG_CONFIG_HOME=/tmp/sillage-queue \
  ./build/queue_test liveReorder < token.txt
```

The test replaces the queue of that output and needs four tracks longer than a minute.

With Qt 6.12.1, a headless test compositor also sent native Wayland pointer events to both queue views: drag and drop, the closed-hand cursor, scrolling at the edge, a drop beside the list, and plain and shaky clicks. Not checked: a Hyprland session, touch and stylus, screen readers, HiDPI, audible output and grouped players.

### Interface strings

| English | Français |
|---|---|
| Drag to reorder · Alt+↑ or Alt+↓ | Glisser pour réorganiser · Alt+↑ ou Alt+↓ |
| Alt+Up and Alt+Down move this track in the queue | Alt+Haut et Alt+Bas déplacent ce morceau dans la file |
| Move up / Move down | Monter / Descendre |
| The queue changed in the meantime. Nothing was moved. | La file a changé entre-temps. Rien n’a été déplacé. |
| The queue changed during this move. Check its order. | La file a changé pendant ce déplacement. Vérifiez son ordre. |
| The next track is already loaded. Nothing was moved. | Le morceau suivant est déjà chargé. Rien n’a été déplacé. |

## Recorded measurements

See the [resource benchmark](resource-benchmark.md) for the repeatable issue #9 workloads and baseline on the native Sendspin build.

These are historical observations from short runs. They establish neither limits nor expectations for other machines or libraries. The CPU numbers are percentages of a single logical core. RSS includes shared pages. The Docker server is excluded. Sendspin 9.1.0 ran separately with the application's audio options so each PID could be sampled.

| Process | State | RSS start → end | Average CPU |
|---|---|---:|---:|
| Sillage | Connected, idle | 224.8 → 227.8 MiB | 0.80% |
| Sendspin | Connected, idle | 118.4 → 118.4 MiB | 0.20% |
| Sillage | FLAC playback | 236.4 → 238.0 MiB | 1.80% |
| Sendspin | FLAC playback | 129.4 → 129.4 MiB | 1.50% |

Sample the two processes with `python tests/measure.py PID_SILLAGE PID_SENDSPIN --seconds 10`. Rendering cost varies with window dimensions, scaling, and interaction.

In a separate pass, `nvidia-smi pmon -s um -c 10` showed 25 MiB of video memory for Sillage. GPU utilization and electrical consumption were unavailable. Across two connected launches, `--measure` reported a first frame at 321 and 350 ms from entry into `main`. That interval excludes dynamic loading and says nothing about when the library finishes loading.

The graphical `--smoke` run showed its first frame at 394 ms on Wayland and 383 ms on XCB under XWayland. After excluding the first 100 ms following the first frame, median presentation intervals were 16.66 and 16.68 ms, with 95th percentiles of 25.39 and 52.32 ms respectively. The intervals include periods between transitions and cannot quantify dropped frames.

To collect the frame trace, run `QT_FORCE_STDERR_LOGGING=1 QT_QPA_PLATFORM=wayland ./build/sillage --smoke 2>frames.log` and repeat with `xcb`. The `frame-us` lines record the timestamp of each Qt `frameSwapped` notification in microseconds.
