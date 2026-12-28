# Resource benchmark

Use the same host, monitor, display scale, window geometry, renderer, power mode, provider dataset and playback output for both revisions. Build in Release from clean checkouts and record the commit, Qt and compiler versions, GPU and driver, rendering API, audio backend, provider version and dataset in the run description. Keep background activity and input consistent. Repeat workloads and keep the individual runs. The baseline uses the existing production executable and its measurement flags.

## Demo startup and transitions

On the target desktop, explicitly select the Qt platform plugin. A separate launch with `QSG_INFO=1` identifies the renderer, render loop, texture atlas and pipeline cache status. Turn that extra logging off for comparison runs. [Qt Quick renderer diagnostics](https://doc.qt.io/qt-6/qtquick-visualcanvas-scenegraph-renderer.html)

```sh
QT_QPA_PLATFORM=wayland tests/benchmark-demo.sh ./build/sillage build/demo-baseline \
  "$(git rev-parse HEAD)" 60 'Record the host, display, build, renderer and dataset here'
```

The script performs three fresh/reused pairs using three isolated XDG cache directories and the same isolated preferences. Use the same on-disk cache condition on each revision. A fresh app cache does not flush Linux page caches or any cache the graphics driver keeps elsewhere. For a system-cold comparison, schedule the first run after each reboot under identical conditions and record the reboot and run order. Startup reports both entry to `main` through the first Qt swap and time from the runner's launch request to receipt of the first frame message. Library readiness needs its own observation.

The script samples the demo home for 30 seconds from first swap and runs the built-in `--smoke` scene three times. The scene uses 12 bundled covers and exercises detail, panels, category pages, search, settings and return to home. It checks every 360 ms and advances one step when Qt has finished creating the pending QML objects. It exits after the last step. Its frame intervals include gaps between steps. Keep the fixture and steps comparable if the application changes the built-in exercise.

## Isolated provider runs

Generate the baseline library with `tests/benchmark-fixture.sh build/benchmark-music`. Use a disposable Music Assistant server and point its Filesystem provider at the generated directory. Wait for 100 albums, 300 tracks and 20 artists to finish indexing. This fixture uses stereo 44.1 kHz FLAC and no artwork. `Album 000` contains three 180-second 997 Hz tones; the other tracks contain about four seconds of PCM, with the original duration still in the stream-copy headers. Use a second representative library with artwork for scroll and artwork-cache comparisons, and record item counts, image dimensions and cache state.

Start Sillage with a dedicated profile and keyring entry or test keyring helper. Pair a dedicated Sendspin identity. Route playback to a dedicated sink. Keep the server, compositor and, if used, monitor process outside the measured process tree. Verify the monitor produces the expected nonzero PCM at the beginning and after lifecycle changes, and record format and signal range. Set the Qt platform and profile before invoking the runner.

```sh
QT_QPA_PLATFORM=wayland python3 tests/benchmark.py \
  --out build/live-baseline.jsonl --revision "$(git rev-parse HEAD)" --refresh 60 \
  --describe 'Record the host, build, library, provider and sink here' --interactive \
  --phase idle-connected=20 --phase playing=20 --phase playing-hidden=20 \
  --phase restore=5 --phase scroll=20 --phase reconnect=40 -- ./build/sillage
```

- **Idle connected**. Wait for the home view, provider and local output to settle. Leave playback stopped and do not interact during sampling.
- **Playing**. Start `Album 000` on the isolated output, observe valid PCM, then measure from a stable point on the first track.
- **Playing hidden**. While playback continues, move only the Sillage window to an unopened special workspace or minimize it on desktops that support minimization. Confirm that the window is hidden and record which operation was used. Keep those conditions consistent across revisions. Restore it for the next phase and check playback. [Hyprland special workspaces](https://wiki.hypr.land/0.57.0/configuring/core/dispatchers/#special-workspaces)
- **Scroll**. Open the same long, populated library page at the top. After starting the phase, repeat a fixed wheel or gesture sequence for the full sample, using the same directions, rates and pause points. Record its timing and whether artwork was already cached. Use the animation or scroll segments when evaluating long frame intervals.
- **Media interactions**. In the same library fixture, repeatedly open artist and album links and return to the original scroll position. Open and dismiss the media menu with the pointer and keyboard. With playback running on the disposable output, toggle a favorite and remove one of two identical upcoming occurrences. Repeat with the queue open in each player style and note the interaction timings.
- **Reconnect**. With the window visible and playback stopped, start the phase and immediately restart the disposable server with fixed loopback port mappings. Record when connectivity, catalog and the paired output return. An explicit recovery check can start a track again and verify output through the monitor.

Interactive phases wait for Enter between workloads. For deliberate fault injection, label the phase with the operation and make the operation at the same offset in each run. Separate setup, warm-up and measurement where appropriate. The runner sends SIGTERM to its process group at the end of the run. Use the isolated profile throughout.

## Counters and limits

- JSON Lines contains first-frame and swap timestamps, phase boundaries, per-process snapshots and phase summaries. Samples walk Linux `/proc/PID/task/TID/children`, include Sendspin when it is a descendant and distinguish reused PIDs by process start tick. Children that live entirely between snapshots and CPU after a disappearing child's last sample can be missed. Process-tree RSS sums include shared pages. PSS apportions shared pages. USS sums private pages. Linux reports memory from `smaps_rollup` and falls back to approximate RSS from `statm` when needed. Missing counters are null. Summary memory totals use samples with a value for every observed process.
- CPU uses user and kernel ticks from consecutive observations. `100%` means one logical core. Sample with the same interval on both revisions. At the default 1 s interval, brief peaks need separate instrumentation. During an early smoke exit the CPU denominator ends at the last process sample, which can fall before the last frame.
- Frame intervals use Qt's `frameSwapped` timestamps. The summary reports the median, nearest-rank p95 and count above 1.5 refresh periods when two or more swaps are seen. Deliberate idle gaps and sparse playback position updates count as long intervals. This metric can flag gaps for inspection. It cannot count compositor-dropped frames or distinguish work from intentional inactivity. For fine attribution, capture Qt Quick render timing separately with `QSG_RENDER_TIMING=1`; use a compositor or presentation trace for presented-frame deadlines.
- On NVIDIA, run `nvidia-smi pmon -s um -o DT` in parallel and retain rows for the app and audio PIDs with sample times. The driver reports unsupported or unobserved values as dashes. A 1 s GPU sample can miss brief transitions. Other drivers need equivalent per-client instrumentation or an explicit unavailable result. These samples exclude compositor work. Where permissions allow, use a CPU sampling profiler in a separate pass and correlate hotspots with the frame trace. Keep profiler overhead out of the comparison runs.

See the [initial Wayland run](benchmarks/7702591/README.md) for measurements and open work. The final V1 matrix and its ordering are tracked in [issue #9](https://github.com/Leto50/sillage/issues/9).
