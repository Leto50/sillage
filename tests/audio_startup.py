"""Opt-in Sendspin startup reproducer. See docs/validation.md for prerequisites."""

import argparse
import asyncio
import re
import subprocess
import tempfile
from pathlib import Path

import numpy as np
from aiosendspin.audio.format import AudioFormat
from aiosendspin.models.types import PairMethod, PairingCodeFormat
from aiosendspin.noise.keys import Identity
from aiosendspin.noise.pairing import PairingAttempt
from aiosendspin.noise.trust_store import InMemoryServerPairingStore
from aiosendspin.server import SendspinServer

RATE = 44100
MONITOR = 48000
TONE = 997


def measure(path):
    samples = np.fromfile(path, "<i2").reshape(-1, 2).astype(float)
    active = np.flatnonzero(abs(samples[:, 0]) > 50)
    if not active.size or active[-1] - active[0] < 5 * MONITOR:
        raise RuntimeError("Missing or short monitor capture")
    x = samples[active[0]:active[0] + 5 * MONITOR]
    if not np.array_equal(x[:, 0], x[:, 1]):
        raise RuntimeError("Stereo channels differ")
    # A sine obeys this recurrence at any gain and initial phase. Allow 32
    # monitor frames for the resampler's edge response, then include all gaps.
    y = x[32:, 0]
    error = abs(y[2:] + y[:-2] - 2 * np.cos(2 * np.pi * TONE / MONITOR) * y[1:-1])
    peak = abs(y).max()
    # A missing interval can also have zero recurrence error throughout.
    rms = np.sqrt(np.mean(x[:, 0].reshape(-1, MONITOR // 100) ** 2, axis=1))
    if rms.min() < 7500:
        raise RuntimeError("Low or missing signal in a 10 ms window")
    print(f"peak={peak:.0f} max_error={error.max():.0f} errors_over_100={(error > 100).sum()}")
    if not 11500 < peak < 12500 or error.max() > 2000 or (error > 100).sum() > 100:
        raise RuntimeError("Startup tone outside reference limits")


async def play(server, cli, control):
    async def read_code():
        while True:
            status = subprocess.check_output(
                [cli, "status-kv", "--config", "/dev/null", "--control-socket", control],
                timeout=2,
            )
            match = re.search(rb"^pairing_code=(\d+)", status, re.MULTILINE)
            if match:
                return match[1].decode()
            await asyncio.sleep(.05)

    async with asyncio.timeout(10):
        while not server.connected_clients:
            await asyncio.sleep(.02)
        await server.initiate_pairing(
            server.connected_clients[0].client_id,
            PairingAttempt(PairMethod.DYNAMIC_PAIRING_CODE, read_code, PairingCodeFormat.DIGITS),
        )
        while not server.connected_clients or "player@v1" not in server.connected_clients[0].active_role_ids:
            await asyncio.sleep(.02)

    group = server.connected_clients[0].group
    stream = group.start_stream()
    tone = np.rint(12000 * np.sin(2 * np.pi * TONE * np.arange(RATE) / RATE))
    chunks = np.split(np.repeat(tone, 2).astype("<i2"), 10)
    for chunk in chunks * 6:
        await stream.sleep_to_limit_buffer(1_000_000)
        stream.prepare_audio(chunk.tobytes(), AudioFormat(RATE, 16, 2))
        await stream.commit_audio()
    await asyncio.sleep(2.2)
    group.stop_stream()


async def capture(cli, backend, root):
    server = SendspinServer(asyncio.get_running_loop(), Identity.generate(), "Startup test",
                            pairing_store=InMemoryServerPairingStore())
    sink = root.name
    control = root / "control"
    pcm = root / "monitor.raw"
    log = root / "player.log"
    await server.start_server(18927, "127.0.0.1", discover_clients=False)
    try:
        with pcm.open("wb") as file, subprocess.Popen([
            "parec", "-d", sink + ".monitor", "--format=s16le", "--channels=2",
            f"--rate={MONITOR}", "--latency-msec=10",
        ], stdout=file) as recorder:
            try:
                await asyncio.sleep(.3)
                if recorder.poll() is not None:
                    raise RuntimeError("Cannot record test sink")
                with subprocess.Popen([
                    cli, "--config", "/dev/null", "--state-dir", root, "--control-socket", control,
                    "--port", "19828", "--server", "ws://127.0.0.1:18927/sendspin",
                    "--output", f"{backend}:{sink}", "--audio-format", "flac:44100:24:2",
                    "-d", "verbose", "-f", log,
                ], stderr=subprocess.DEVNULL) as player:
                    try:
                        await asyncio.wait_for(play(server, cli, control), timeout=25)
                    finally:
                        player.terminate()
            finally:
                recorder.terminate()
    finally:
        await server.close()
    trace = log.read_text()
    drops = sum(map(int, re.findall(r"dropping (\d+) frames", trace)))
    print(f"{backend}: lost_sync={trace.count('Lost sync')} hard_dropped_frames={drops}")
    measure(pcm)
    if drops:
        raise RuntimeError("Sendspin dropped frames")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cli")
    parser.add_argument("backend", choices=["pulse", "pipewire"])
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="sillage_") as tmp:
        root = Path(tmp)
        module = subprocess.check_output([
            "pactl", "load-module", "module-null-sink", f"sink_name={root.name}",
            f"rate={MONITOR}", "channels=2",
        ], text=True).strip()
        try:
            asyncio.run(capture(args.cli, args.backend, root))
        finally:
            subprocess.run(["pactl", "unload-module", module], check=True)
