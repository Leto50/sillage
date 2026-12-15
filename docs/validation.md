# V1 validation

[English README](../README.md) · [Guide en français](../README.fr.md) · [Architecture](architecture.md)

The original V1 validation used Arch Linux, Hyprland, Qt 6.12.1, GCC 16.2, a Release build, an NVIDIA GeForce RTX 4060 Laptop GPU, and a small Music Assistant library. The results describe that setup.

## Automated checks

Run `ctest --test-dir build --output-on-failure` after building.

- **protocol** covers metadata, output URLs including IPv6, catalog inserts, a local WebSocket server, fragmented results, search, playback, queue routing and reconnection. A temporary Sendspin stand-in announces a peer ID so the test can verify local selection and switching to a remote output with the same name. Its TLS case uses the `openssl` executable to generate a temporary certificate and skips when the executable is unavailable.
- **provider_ui** loads the production QML with a test-only source linked against the common core. It checks offline settings, catalog loading, implicit playback, rejection of unsupported commands and disconnection.
- **ui** runs the home screen, detail view, panels, library categories, search, and settings under Qt Quick's offscreen software backend. CTest fails on QML source diagnostics. The scenario covers navigation and rendering. Individual mouse and keyboard interactions require separate verification.

## Optional live integration

The original live check used an isolated Music Assistant 2.10.16 container with three 90-second silent stereo FLAC tracks named Silence 1 through Silence 3 on the album Étude. It exercised authentication, catalog and details, search, registration of the local Sendspin player, playback and queue operations, and volume. Sendspin reported 44.1 kHz stereo output. A later check with a music track and a dedicated PipeWire virtual sink captured nonzero PCM. The test did not assess speaker quality, multiroom synchronization, or long-running stability.

A `playerctl` check confirmed title, position, pause, and resume. Music Assistant sometimes reported `idle` while paused, which MPRIS can display as Stopped. Token restoration used a helper in place of `secret-tool`. Writing to a real keyring still needs validation.

To rerun the live check, prepare an isolated test server with the indexed test album, library playlists, and no other available outputs. The test replaces the queue and changes the volume. Install Sendspin as described in the README. With Bash, use the test server's API and audio endpoints and supply its token on standard input.

```bash
export SILLAGE_TEST_URL=http://127.0.0.1:18095
export SILLAGE_TEST_SPIN=ws://127.0.0.1:18927/sendspin
read -rs -p "Isolated server token: " token
printf '%s' "$token" | XDG_CONFIG_HOME="$(mktemp -d)" ./build/tests live
unset token SILLAGE_TEST_URL SILLAGE_TEST_SPIN
```

The live case skips when `SILLAGE_TEST_URL` is unset. The original installation check used a temporary prefix. Graphical launches reported a duplicate XDG portal registration warning and the window remained functional.

## Recorded measurements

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
