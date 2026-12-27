<img src="assets/icon.svg" width="56" alt="">

# Sillage

Sillage is a general-purpose native Linux music player. Its animated interface can be customized with JSON themes. The project aims to stay lightweight and work with different music sources.

[Version française](README.fr.md)

V1 covers browsing, search, and playback control. Music Assistant is the first provider and the only integration available in this release. It serves as the initial integration for validating V1. Demo mode runs without a server or audio. The current UI is in French. English is the canonical documentation language and the priority for future UI localization.

![Sillage home screen with demo data](docs/accueil.png)

## Run

After building, run `./build/sillage`. To explore the interface with sample data, run `./build/sillage --demo`.

## Build and install

Building requires CMake 3.22 or later, a C++20 compiler, Qt 6.6 or later with Quick, Quick Controls, WebSockets, D-Bus, SVG, and Shader Tools. The default build also requires Qt Test. The QML interface needs the Qt Quick Controls modules at runtime. Validation used Qt 6.12.1.

On Arch Linux x86-64, build and install the local package from a checkout:

```sh
sudo pacman -S --needed base-devel
cd packaging/arch
makepkg -si
```

The package installs Sillage in the desktop menu, brings in the audio and TLS libraries, and includes a private copy of [sendspin-cli 1.0.1](https://github.com/Sendspin/sendspin-cpp-cli/releases/tag/v1.0.1). Use a desktop session with working PipeWire or PulseAudio. The package includes Qt's Wayland plugin and uses Qt's OpenSSL backend and system CA bundle for WSS.

For a user-local source install on Arch:

```sh
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-declarative qt6-websockets qt6-svg qt6-shadertools qt6-imageformats qt6-wayland noto-fonts libsecret openssl ca-certificates alsa-lib portaudio libpulse libpipewire avahi
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$HOME/.local"
```

The menu launcher uses the installed executable's absolute path. CMake downloads and verifies the pinned Linux archive for x86-64 or AArch64 at configure time. For an offline build, pass `-DSILLAGE_SENDSPIN_ARCHIVE=/absolute/path/to/the/archive.tar.gz`. The library and Qt plugin dependencies come from your distribution. The Arch package targets x86-64 and AArch64 has yet to be validated.

The Linux workflow also builds and stages an install on Debian 13 x86-64. See the [build and desktop validation matrix](docs/validation.md#linux-build-and-install-matrix-issue-12) for dependency lists, CI artifacts and tested environments.

## Connect Music Assistant

1. In Music Assistant, open **Settings → Profile** and create a long-lived token using the [Music Assistant API guide](https://www.music-assistant.io/api/). The account needs access to the library, player, and queue.
2. On its first launch, Sillage asks for the server. Enter a base URL such as `https://music.example.org` or `http://192.168.1.20:8095` and paste the token. Sillage appends the WebSocket path. With HTTP, the token travels in clear text. Use HTTP only on a trusted network.
3. Click **Connect**. Saving the token requires `secret-tool` and an unlocked Secret Service keyring. If saving fails, the session still works and you must enter the token again next time. **Forget this server**, in **Réglages → Source**, requests removal of its token from the keyring. Revoke the token in Music Assistant to invalidate it.
4. Use the button beside the volume to choose an output. If you play a song before that, the list opens and the song starts with your choice. By default, Sillage starts Sendspin and selects **This computer**. Selecting a different player stops the local output and saves the explicit choice. If that output is unavailable, choose another.

Validation used [Music Assistant Server 2.10.16](https://github.com/music-assistant/server/tree/2.10.16) with API schema 65. The client checks the server's advertised compatibility range at connection time. Other server versions still need testing.

### Local or self-signed certificates

When Sillage encounters an untrusted HTTPS certificate, it pauses the connection before sending the token and shows the address, issuer, expiration date, and SHA-256 fingerprint. Verify the fingerprint through an independent channel. Choose **Refuser** if you cannot verify it.

**Pour cette session** trusts the certificate until the process exits. **Toujours faire confiance** saves its fingerprint for the host and port. Renewing or replacing an untrusted certificate prompts for confirmation again. **Stop trusting it and disconnect**, in **Réglages → Source**, removes saved trust. Expired certificates and hostname mismatches remain blocked.

### Play on this PC

Sillage starts and stops its bundled Sendspin player with the local output. Keep any standalone Sendspin service off so TCP port 8928 is available. Sillage prefers native PipeWire to avoid [startup crackling](docs/validation.md#startup-audio-integrity). Explicit `PULSE_SINK` or `PULSE_SERVER` settings select PulseAudio.

Enable the Sendspin provider on your server. The local player starts on connection. To switch back from a remote player, open the list of outputs and select **This computer**. To correct the address, turn **Listen on this computer** off in **Réglages → Source**, enter the audio endpoint such as `ws://192.168.1.20:8927/sendspin`, and turn it on again. The latest track requested during startup plays once the output is identified. Press Pause to cancel. If local audio fails, correct the endpoint or audio setup and select **This computer** to retry, or choose another output. The audio endpoint is separate from the control API. An HTTPS proxy may leave the audio port inaccessible.

On first connection, start pairing in the **Sillage** player settings in Music Assistant. Enter the code shown in Sillage under **Réglages → Source**. Automatic selection requires a paired, ungrouped player with a single output protocol. If the request expires after 35 seconds, play the track again. The C++ client has a new identity. Existing Python data is left untouched.

Sendspin uses Noise pairing on both transports. Use `ws://` on a trusted LAN or enter a secure endpoint such as `wss://music.example.org:8443/audio/sendspin`. WSS requires Qt's TLS backend and checks the system CA store independently of the control API. See [proxy setup, private CAs and certificate pinning](docs/validation.md#secure-sendspin-audio). The default output uses software volume. On Music Assistant 2.10.16, pausing **This computer** stops playback. Press Play to resume.

## Use and customize

- **Ctrl+K** opens search. Typing shows up to six suggestions under the field without leaving the page. Use the arrow keys to pick one and Enter to open an artist, album or playlist, or to play a track. Enter without a highlighted suggestion, or **All results**, opens the results page. Escape or a click outside closes the suggestions.
- The results page keeps the submitted query while you type a new one. Filter it by **Tracks**, **Artists**, **Albums** or **Playlists**. **All** shows a sample of each kind and, when a title equals or starts with the query, that closest match. Back and Forward restore the query, filter and scroll position.
- Click the name of a column above the songs to sort them, and click it again to reverse the order. In a playlist, **#** above the numbers brings its own order back, and so does a third click. **Ctrl+F**, or the button beside those of the queue and the lyrics, finds songs in the open playlist, and items in a section of the library. **Esc** brings the whole list back. What plays next follows the page: the songs in their new order, or the songs found and then the rest of the playlist.
- **Ctrl+click** picks a song with others, **Shift+click** every song up to one, and **Ctrl+A** the whole list. The menu of a picked song then plays them all, puts them in the queue, adds them to a playlist or takes them out of the open one, in the order of the list. After a search in the list, these are exactly the songs found. **Esc** ends the selection, and a plain click still plays the song. From the keyboard, **Ctrl+Space** and **Shift+Space** pick the focused row.
- Drag a song, or all the picked ones, to a playlist of the left column to add them there. The playlist that would get them is lit, and those that cannot take them are dimmed. Hold them near the top or the bottom of the column to scroll it. Press **Esc** or drop them anywhere else to cancel.
- **F11** or the expand button in either player opens the [fullscreen player](docs/immersive.md). Move the pointer or press **Tab** to reveal the controls. **Ctrl+L** toggles the lyrics. Use the three-line button for larger lyrics or the queue button to see the queue. A short scroll up shows the previous tracks. The moon stops the playback after the current track, if the output supports it. The queue panel has it too. The button at the end of the **Up next** line empties the rest of the queue after a second click. **Up** and **Down** select a line in the focused lyrics list. **Enter** seeks if the source supplies timing and supports seeking. **Esc**, **F11** or the close button returns to the previous window and page.
- The two buttons at the top right open the queue and the lyrics in a panel beside the page. The button beside the volume chooses where the music plays.
- **Ctrl+L**, or the microphone button at the top, shows the lyrics provided by the source. Synced lyrics follow playback. Click a line to play from it, scroll freely, then use **Back to current line**. The **−** and **+** buttons shift the timing of the current track by 250 ms. Sillage contacts no lyrics service itself. See [lyrics sources and privacy](docs/validation.md#source-policy-and-privacy).
- **Ctrl+J** goes back to the page where the music was started, with the song that plays in its middle: a playlist, an album, the tracks of an artist, your library or a search. The name of that page above the queue leads there too. A song started from the home page opens in its album. **Ctrl+I** opens the page of the song itself. The menu of the song in the player has both.
- Space plays or pauses, **M** mutes the output and gives it its level back, **Ctrl+S** shuffles and **Ctrl+R** repeats, also in fullscreen, unless you are typing. The wheel over the volume changes it.
- **Ctrl+,** opens settings. Use **Alt+Left** and **Alt+Right**, or the side buttons of the mouse, to move back and forward. Escape closes the panel.
- **Tab** goes through every link and button, and the page scrolls along. The arrow keys go from one song or cover to the next, on a page, in the queue and in the playlists of the left column. Return opens or plays what is outlined. Space also presses an outlined button.
- Select an artist credit, album title or album cover, or playlist title to open its page when the source provides a link. Select a track row to play it. The rest of its album, playlist or list follows, up to 100 tracks of a list. A search result plays alone. Select the row again, or the main button of the page, to pause and resume. Select the title in the player, in the panel or in fullscreen to open the page of the track. Select the picture at the top of a page to enlarge it, and click again to close it.
- **Add to playlist…** in the menu of a track or album opens a list of the playlists that you can change, and **New playlist** there creates one for it. In a playlist, the same menu offers **Remove from playlist** for that row. The menu of a playlist offers **Rename playlist…** and **Delete playlist…** when the source allows them. [What Music Assistant allows](docs/validation.md#playlist-editing-issue-35).
- An artist page shows the latest release, the top tracks, every release, similar artists and a biography, as far as the source knows them. **See all** opens a longer list. Lists of songs name their columns. Hover a track or focus its controls to reveal playback on the artwork and the heart beside the duration. Its menu adds it to the queue. Supported upcoming entries expose removal at the corner of the artwork.
- Right-click media, use its overflow button, or press **Shift+F10** from a focused media row or card. Use the arrow keys to select an action and Enter to activate it. Escape or a click outside dismisses the menu. The menu offers playback and favorite actions when the source and account support them. The heart indicates a favorite. Music Assistant may add an item to its library when you favorite it. Removing a favorite leaves the library item in place.
- Drag an upcoming row of the queue to move it, in the side panel or in fullscreen. A handle appears in the row under the pointer. Hold the row near the top or bottom of the list to scroll. Press **Esc** or drop it beside the list to cancel. From the keyboard, **Alt+Up** and **Alt+Down** move the focused row, and its menu offers **Move up** and **Move down**. [What the source allows](docs/validation.md#queue-reordering-issue-36).
- Use the remove button on an upcoming queue row or choose **Remove from queue** in its menu. An entry already committed to playback, such as a buffered next track, cannot be removed. Music Assistant 2.10.16 has no reversible dislike command. [Provider validation](docs/validation.md#media-actions-on-music-assistant)
- Open Settings with **Ctrl+,** to choose a floating player or a fixed one at the bottom or the top, the density, colors, font, backdrop, blur and motion. **Restore defaults** returns to the built-in dark layout.
- Copy an example and select **Custom** to try it. Sillage reloads the theme when the file changes. **Reload the theme file** and **Ctrl+Shift+R** also reload it. See the [theme guide](docs/themes.md).

```sh
dir="${XDG_CONFIG_HOME:-$HOME/.config}/Sillage/Sillage"
mkdir -p "$dir"
cp themes/lagune.json "$dir/theme.json"
# For a light theme, use themes/papier.json instead.
```

Preferences are stored in `$XDG_CONFIG_HOME/Sillage/Sillage.conf`. Sendspin keeps its data in the `sendspin-cli/` subdirectory next to `theme.json`. The artwork cache is in `$XDG_CACHE_HOME/Sillage/Sillage/images`. The default roots are `~/.config` and `~/.cache`.

### Media keys and desktop controls

Sillage publishes its playback through MPRIS as `org.mpris.MediaPlayer2.sillage`. A second instance uses `org.mpris.MediaPlayer2.sillage.instance<PID>`. Desktop widgets, `playerctl` and media keys control the selected output. Sillage does not capture global shortcuts. Your desktop or compositor binds the keys.

```sh
playerctl -l                  # sillage must be listed
playerctl -p sillage status
playerctl -p sillage metadata
playerctl -p sillage play-pause
```

Without `-p`, `playerctl` sends the command to the first listed player that accepts it, such as another open music app or browser. On Hyprland, bind the keys to the most recently active player through `playerctld`, which D-Bus starts on demand:

```ini
bindl = , XF86AudioPlay, exec, playerctl -p playerctld play-pause
bindl = , XF86AudioPause, exec, playerctl -p playerctld play-pause
bindl = , XF86AudioNext, exec, playerctl -p playerctld next
bindl = , XF86AudioPrev, exec, playerctl -p playerctld previous
```

To prefer Sillage whenever it has something to play, use `-p sillage,%any` instead. `hyprctl binds` lists the active bindings. If `playerctl -p sillage play-pause` works and the key does not, check the compositor binding.

Play/pause follows the player button. When the output cannot pause, such as **This computer** on Music Assistant 2.10.16, it stops playback and Play resumes at the saved position. MPRIS then reports `Stopped` and `CanPause=false`. Desktop controls receive the artwork as a local file in `$XDG_CACHE_HOME/Sillage/Sillage/mpris-artwork`. Sillage downloads it with the same certificate decisions as the interface, keeps at most 32 images, and never puts server credentials in the address. [Validation and limits](docs/validation.md#mpris-and-media-keys-issue-39)

### Discord Rich Presence

Sillage can show the current track in your Discord profile as **Listening to Sillage**. It is off by default. Turn it on in **Réglages → Services → Discord**. It talks to the Discord desktop app on the same computer and needs no API key, token or extra account. Your Discord settings decide who sees your activity.

- Choose which of the title, artist, album, artwork and playback time are shared. The two text lines accept the `{title}`, `{artist}` and `{album}` placeholders. A hidden field is also removed from the lines.
- A paused track is hidden by default. **Show**, under **While paused**, keeps it without a timer.
- A cover is sent only when its original comes from a known public image host, such as the Cover Art Archive, TheAudioDB or a streaming catalog. Covers stored on your server are never sent: Sillage does not upload them, so its icon is shown instead.
- **Public link** adds a button to the track on a public streaming catalog. Discord usually shows buttons to other people only.
- Native, Flatpak and Snap socket locations of Discord and Vesktop are searched. Sillage itself is not sandboxed and needs no extra permission.

Builds use the public application ID of the Sillage project. To test another Discord application, set `SILLAGE_DISCORD_APPLICATION_ID` at run time or as a CMake cache variable. Its name appears in the profile, and the icon fallback needs an art asset with the key `sillage`. [Validation and limits](docs/validation.md#discord-rich-presence-issue-38)

## V1 status

| Area | Available | Limits |
|---|---|---|
| Catalog | Home, albums, artists, tracks, playlists, details, artwork, and search | Home shows the source's own shelves, such as Music Assistant recommendations, then one shelf per library section, each with at most 24 items. [Details](docs/architecture.md#home-page). Search returns at most 25 results per type, without pagination. Artist details list tracks. Music Assistant cannot sort the library by album. |
| Playlists | Create, rename and delete playlists, add tracks and albums from their menu or by dragging songs, remove one or several rows | Renaming and deleting cover only playlists stored by Music Assistant itself. The server skips tracks that a playlist already holds. Rows cannot be reordered. [Details](docs/validation.md#playlist-editing-issue-35). |
| Playback | Output selection, transport, seeking, volume, shuffle, repeat, and queue actions | Lists a long queue in parts while you scroll. Controls depend on the selected output. Only upcoming entries that the player has not loaded yet can be moved. [Details](docs/validation.md#queue-reordering-issue-36). |
| Linux | Wayland and XCB backends, desktop launcher, MPRIS, keyring integration, and XDG paths | Graphical validation covered Hyprland and XWayland. GNOME, Plasma, and standalone Xorg still need testing. |
| Appearance | JSON themes, accents, font, density, animations, and sidebar | Custom shortcuts and external QML execution are unavailable. Software rendering uses square artwork corners. |
| Sources and network | Music Assistant, token authentication, reconnects, and event updates | One active server. Server discovery, Home Assistant Ingress, offline playback, and direct playback of local files are unavailable. |

[Architecture](docs/architecture.md) · [Validation](docs/validation.md) · [Lucide icon license](assets/icons/LICENSE)
