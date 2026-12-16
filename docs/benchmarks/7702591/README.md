# Issue #9 initial baseline

Application revision `770259122b1945b66db249306f3b05c489e47202`, the merged main after the theme foundation and PipeWire fixes. The benchmark adds no product changes. See the [methodology](../../resource-benchmark.md).

## Host and workloads

Arch Linux 7.3.8-arch1-1, AMD Ryzen 7 7435HS, Hyprland 0.57.2, Qt 6.12.1, GCC 16.2.1 Release, NVIDIA GeForce RTX 4060 Laptop GPU with driver 620.85.02. Native Wayland, Qt Quick threaded OpenGL renderer, 1920 × 1080 at 60 Hz and scale 1. This was the normal desktop session with other applications open. Tiled window dimensions and background load were not held fixed across all launches. The live scroll window was 939 × 1004 pixels. The server and audio monitor ran outside the Sillage process tree.

The demo uses bundled artwork. The connected fixture used Music Assistant 2.10.16, schema 65, with 100 albums and 300 generated FLAC tracks. FFmpeg stream copy retained the source duration in the headers of truncated fixture tracks. Only the full-length Album 000 was used for audio. Sillage restored its test token via a temporary keyring helper. Sendspin CLI 1.0.1 with SDK 0.10.0 used paired WS and the native PipeWire 1.6.12 backend. A wrapper selected the dedicated PipeWire virtual sink while preserving the original backend. Four seconds of monitor capture during visible playback contained 196,608 signed 16-bit samples at 48 kHz stereo with a range of −6559 to +6559. Speakers and WSS were outside this run.

## Startup and graphics

| Demo run | First Qt swap from main (ms) | First frame message from launch (ms) | Median PSS during first 3 s (MiB) |
| --- | ---: | ---: | ---: |
| Fresh cache 1 | 472 | 493 | 172.8 |
| Reused cache 1 | 341 | 361 | 116.3 |
| Fresh cache 2 | 614 | 645 | 173.6 |
| Reused cache 2 | 371 | 391 | 117.7 |
| Fresh cache 3 | 473 | 498 | 176.1 |
| Reused cache 3 | 358 | 378 | 117.9 |

The fresh/reused pairs show higher first-frame latency and memory with a fresh app cache on this host. QML, shader and renderer cache state can all vary across these launches. A separate instrumented smoke pair recorded seven loaded OpenGL program binaries on reuse, with peak Qt render-stage timings of 78 ms fresh and 5 ms reused. Both used the same 1024 × 512 texture atlas. The instrumented pair used clean Qt exits and enabled Qt render logging. Its [stage summaries](qt-render-summary.json) support investigating shader and pipeline preparation alongside QML and artwork, without isolating their individual cost. The launch pairs use normal OS page-cache conditions.

The three demo transition runs took about four seconds each. They used 11.2–12.0% of one logical CPU core and had a median swap interval of about 16.7 ms, with p95 at 19.1, 24.6 and 26.3 ms. There were 9, 9 and 10 gaps above 25 ms including periods between transitions. The 30-second demo home run used 0.93% CPU with 130 swaps, clustered during startup and two subsequent bursts. The bursts were not attributed.

## Connected phases

Memory columns are per-phase medians. CPU is aggregate observed CPU as a percentage of one logical core. Qt swap counts are distinct from presentation or animation deadlines.

| Phase | Seconds | RSS (MiB) | PSS (MiB) | USS (MiB) | CPU | Swaps |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Connected idle | 20 | 300.0 | 111.4 | 93.0 | 0.30% | 0 |
| Playing | 20 | 300.6 | 112.0 | 93.7 | 0.95% | 20 |
| Playing on unopened special workspace | 20 | 301.0 | 108.7 | 87.5 | 0.95% | 0 |
| Restore window and stop | 5 | 301.0 | 110.2 | 90.4 | 3.20% | 137 |
| Album grid scrolling | 20 | 302.5 | 114.4 | 96.0 | 4.65% | 664 |
| Server restart and reconnect | 40 | 327.1 | 131.5 | 110.6 | 0.82% | 57 |

The scroll phase used four alternating bursts of ten mouse wheel detents, spaced 450 ms apart with bursts beginning five seconds apart. Screenshots confirmed the view moved from Album 000 to later rows. The p95 swap interval was 17.4 ms with ten gaps over 25 ms. The result covers the live grid and its placeholder delegates. Artwork traffic and image decode under scrolling require an artwork-bearing fixture.

During the repeated connected run, visible playback drew roughly once a second. The hidden workspace stopped swaps while observed process-tree CPU stayed at 0.95% at this resolution. This does not establish whether the visibility-dependent position timer stopped. The first live attempt also produced valid PCM. It showed 215 swaps and 163.5 MiB PSS during playback, with different geometry and cache state. Its legacy window-move command failed. Both traces are included. The hidden phase belongs to the repeated connected run.

A clean restart with fixed loopback port mappings restored the paired output in 8.9 seconds from the restart request, at approximately one-second observation intervals. The process samples show the original audio child exit and its replacement join the tree. The earlier reconnect attempt used automatically published Docker ports, which changed on restart. The attempted phase in `live.jsonl` is incomplete and is excluded from the reconnect row.

NVIDIA `pmon` reported 15 MiB of framebuffer memory per sample for the repeated connected window and detected 4% SM utilization on its startup sample. Most utilization rows were unavailable. The demo home reached 29 MiB in the sampled output. Utilization during scroll and sub-frame GPU load, power and compositor presentation were not measured.

## Validation commands

- `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` initially reported missing system Qt WebSockets. Configuration succeeded with `Qt6WebSockets_DIR` pointing to the existing Qt package and `SILLAGE_SENDSPIN_CLI` pointing to the staged 1.0.1 CLI. `cmake --build build --parallel 4` succeeded.
- `ctest --test-dir build --output-on-failure` passed protocol, provider UI, offscreen UI smoke and the CLI version check. The default CTest run skipped the optional live protocol case. The separate Wayland workload above exercised actual audio against the isolated server.
- `tests/benchmark-demo.sh`, the interactive `tests/benchmark.py` runs and `nvidia-smi pmon -s um` produced the recorded traces. The fixture generated by `tests/benchmark-fixture.sh` matched the dataset used for the live run byte for byte.

## Observations for follow-up

- In the paired state, the CLI status timer stops. The idle trace showed no swaps and little observed CPU. The sampling frequency can miss short-lived processes. While playing, the position timer and provider elapsed notifications can both emit ticks. Scope the follow-up to measurable notification/render work, especially when compositor occlusion and Qt window visibility differ.
- The HTTP artwork cache is capped at 96 MiB on disk. Covers request 100, 320 or 512 pixel decode bounds, and the rounded-cover shader uses an intermediate layer texture for loaded covers. These controls do not establish peak decoded-image or texture residency during fast scrolling. Measure those on the final artwork fixture and inspect image uploads and model updates before changing cache sizes or shader behavior.
- The scroll and transition traces describe their exact workloads. Call-stack cost, attributable model churn and actual dropped presentations are still unprofiled. No before/after optimization or visual equivalence claim is made. The final pass depends on the V1 changes and variants identified in [issue #9](https://github.com/Leto50/sillage/issues/9).
