# Sillage architecture

[English README](../README.md) · [Guide en français](../README.fr.md) · [Validation](validation.md)

## V1 implementation

This section describes the initial V1 implementation at `1c11fca`.

Sillage uses Qt Quick and C++20 with CMake. Qt WebSockets and Qt D-Bus handle provider communication and desktop media controls. QML consumes QObject and QAbstractListModel directly. The window uses Qt platform plugins, which allows the same application to run under Hyprland on Wayland or through XCB under XWayland.

| Code | Responsibility |
|---|---|
| `src/main.cpp` | Instantiates Music Assistant, the catalog, playback, settings, and MPRIS, and exposes the objects to QML. Configures a 96 MiB HTTP disk cache for artwork. Decoded images and GPU textures use separate memory. |
| `src/provider.h` | Defines the `Provider` interface and the `Media`, `Output`, and `Timeline` types. Media keys are opaque outside the provider. |
| `src/catalog.h` | Appends catalog results while preserving existing model indexes. |
| `src/session.*` | Implements the Music Assistant WebSocket session, authentication, request correlation, partial results, timeouts, and reconnects. |
| `src/tls.*` | Handles certificate trust for the session and artwork requests. |
| `src/musicassistant.*` | Adapts Music Assistant commands, events, metadata, and artwork to the common types. |
| `src/playback.*` | Manages the selected output, commands, queue, and position estimates using a monotonic clock. |
| `src/system.*` | Handles QSettings, JSON themes, token storage via `secret-tool`, and the Sendspin process. |
| `src/mpris.*` | Exposes media metadata, property changes, and commands through MPRIS on D-Bus. |
| `ui/Navigation.qml` and `ui/Main.qml` | Manage page history, views, panels, and shortcuts. Navigation discards results for superseded requests. The demo supplies its own data. |
| `ui/T.qml` | Defines the palette, metrics, typography, and transitions used by shared QML controls. |

### Rendering and themes

[Cider](https://cider.sh/) influenced the sidebar, artwork-led detail views, floating playback controls, and queue. Below 1120 px, the queue overlays the content. The backdrop enlarges a 12 × 12 artwork sample under a gradient. Rounded covers use a compiled shader and an intermediate texture for each visible cover. The software renderer omits this mask.

Library lists and grids reuse delegates and request async artwork decoding at the display size. Networking and child processes are event-driven. JSON conversion runs on the main thread. Very large playlists are assembled before display and remain a profiling case.

The JSON theme file is limited to 64 KiB. Colors use QColor formats, including alpha-first eight-digit hex values. Supported ranges are 11–18 px for body text, 5–12 for spacing, 0–24 for radius, 185–260 for the sidebar, and 0–500 ms for the base transition. Compact mode and explicit accent choices take precedence. External themes supply values only.

### Music Assistant and Sendspin

The WebSocket session connects to `/ws`, checks that the advertised schema range includes 65, and sends `auth` with `args.token`. Events arrive after authentication. Commands carry unique IDs and partial results are assembled before delivery. Reconnect delays grow from 1 to 30 seconds. Incompatible schemas and rejected credentials stop reconnect attempts. Interrupted commands are dropped. After reconnect, Sillage requests fresh catalog and output data.

The adapter requests library pages of 60 items, uses album, artist, and playlist track endpoints for detail views, and aggregates four search categories. Artwork uses the server image proxy or a directly accessible URL. Playback resolves the active queue for the selected output. Queue revisions discard stale responses. Timing events update the position estimate without fetching the queue again. The provider uses player commands for transport and queue commands for shuffle, repeat, and jumping to an index.

The adjustable audio endpoint is independent of the control WebSocket. The Sendspin 9.1.0 Python daemon uses its own identity, software volume, and disabled MPRIS integration. Sillage matches the identity emitted at startup against the server player ID and output protocols. This lookup depends on the daemon's log format. A pending playback request expires after 35 seconds.

A token stays in memory for reconnects. When saving is requested, Sillage passes it to `secret-tool` over standard input after authentication. QSettings stores the server address and output preference. Changing the address leaves the previous server's keyring entry in place. The settings UI can request removal for the current address.

## Target architecture

The goal is a provider-agnostic player. The existing `Provider` contract gives catalog and playback code a common vocabulary, while `main.cpp`, `System`, and the connection settings still wire up Music Assistant directly. [Issue #6](https://github.com/Leto50/sillage/issues/6) tracks the separation needed to extend this architecture. [Issue #7](https://github.com/Leto50/sillage/issues/7) tracks UI localization.

Protocol references for the initial adapter include the [Music Assistant contributor API guide](https://contributors.music-assistant.io/api/), the [official client](https://github.com/music-assistant/client), and the [2.10.16 server controllers](https://github.com/music-assistant/server/tree/2.10.16/music_assistant/controllers).
