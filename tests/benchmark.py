"""Record Linux process-tree samples and Sillage's Qt frame trace as JSON Lines."""

import argparse
import json
import math
import os
import platform
import re
import selectors
import signal
import statistics
import subprocess
import sys
import time
from datetime import datetime, timezone
from pathlib import Path

TICKS = os.sysconf("SC_CLK_TCK")
PAGE_KIB = os.sysconf("SC_PAGE_SIZE") // 1024
MEMORY_FIELDS = {"Rss", "Pss", "Private_Clean", "Private_Dirty", "Private_Hugetlb"}
FRAME = re.compile(rb"^(first-frame-ms|frame-us) (\d+)$")


def process_tree(root):
    pending = [root]
    seen = set()
    while pending:
        pid = pending.pop()
        if pid in seen:
            continue
        seen.add(pid)
        task = Path("/proc") / str(pid)
        try:
            fields = (task / "stat").read_text().rsplit(")", 1)[1].split()
            if fields[0] == "Z":
                continue
        except (FileNotFoundError, ProcessLookupError, PermissionError):
            continue
        for thread in (task / "task").glob("*"):
            try:
                pending.extend(map(int, (thread / "children").read_text().split()))
            except (FileNotFoundError, ProcessLookupError, PermissionError):
                continue
        yield pid, task, int(fields[19]), int(fields[11]) + int(fields[12])


def memory(task):
    try:
        # Keep a process sample even when ptrace restrictions deny smaps_rollup.
        with (task / "smaps_rollup").open() as rollup:
            values = {}
            for line in rollup:
                field, _, value = line.partition(":")
                if field in MEMORY_FIELDS:
                    values[field] = int(value.split()[0])
        return {
            "rss_kib": values["Rss"],
            "pss_kib": values["Pss"],
            "uss_kib": values["Private_Clean"] + values["Private_Dirty"]
            + values.get("Private_Hugetlb", 0),
        }
    except (OSError, KeyError):
        try:
            rss = PAGE_KIB * int((task / "statm").read_text().split()[1])
        except (OSError, IndexError):
            rss = None
        return {"rss_kib": rss, "pss_kib": None, "uss_kib": None}


def summarize(samples, frames, refresh):
    """Count observed CPU only; short-lived jobs can fall between snapshots."""
    cpu_ticks = 0
    previous = {}
    seen = set()
    for sample in samples:
        current = {}
        for process in sample["processes"]:
            key = process["pid"], process["start_ticks"]
            ticks = process["cpu_ticks"]
            current[key] = ticks
            if key in previous:
                cpu_ticks += ticks - previous[key]
            elif seen and key not in seen:
                # A child started inside the phase. Count its observed lifetime.
                if process["start_ticks"] / TICKS >= samples[0]["boottime_s"]:
                    cpu_ticks += ticks
        previous = current
        seen.update(current)

    elapsed = samples[-1]["elapsed_s"] - samples[0]["elapsed_s"] if len(samples) > 1 else 0
    result = {
        "sample_span_s": elapsed,
        "cpu_s_observed": cpu_ticks / TICKS,
        "cpu_percent_of_one_core": 100 * cpu_ticks / TICKS / elapsed if elapsed else None,
        "unique_processes": len(seen),
        "frames": len(frames),
    }
    for field in ("rss_kib", "pss_kib", "uss_kib"):
        complete = []
        for sample in samples:
            values = [process[field] for process in sample["processes"]]
            if values and None not in values:
                complete.append(sum(values))
        result[field] = {
            "samples": len(complete),
            "median": statistics.median(complete) if complete else None,
            "peak": max(complete, default=None),
        }
    intervals = [(after - before) / 1000 for before, after in zip(frames, frames[1:])]
    if intervals:
        result["frame_interval_ms"] = {
            "median": statistics.median(intervals),
            "p95": sorted(intervals)[math.ceil(len(intervals) * 0.95) - 1],
            "over_1_5_refresh_periods": sum(dt > 1500 / refresh for dt in intervals),
        }
    return result


def benchmark(args, output):
    start = time.monotonic()
    env = dict(os.environ, QT_FORCE_STDERR_LOGGING="1", QT_MESSAGE_PATTERN="%{message}")
    executable, *arguments = args.command
    app = subprocess.Popen([executable, "--measure", *arguments], stderr=subprocess.PIPE, env=env,
                           start_new_session=True)
    selector = selectors.DefaultSelector()
    selector.register(app.stderr, selectors.EVENT_READ)
    pending = b""
    phase_frames = []
    first_frame = None

    def record(event, **details):
        row = dict(event=event, elapsed_s=time.monotonic() - start, **details)
        print(json.dumps(row), file=output, flush=True)
        return row

    def read(timeout):
        nonlocal pending, first_frame
        entered = False
        for key, _ in selector.select(timeout):
            if key.fileobj is sys.stdin:
                char = os.read(sys.stdin.fileno(), 1)
                if not char:
                    raise RuntimeError("End of input while waiting for a phase")
                entered = char == b"\n"
                continue
            chunk = os.read(app.stderr.fileno(), 65536)
            if not chunk:
                selector.unregister(app.stderr)
            pending += chunk
            *lines, pending = pending.split(b"\n")
            for line in lines:
                match = FRAME.fullmatch(line)
                if match is None:
                    print(line.decode(errors="replace"), file=sys.stderr)
                    continue
                value = int(match[2])
                if match[1] == b"first-frame-ms":
                    first_frame = record("first_frame", main_to_swap_ms=value)
                else:
                    phase_frames.append(value)
                    record("frame", main_to_swap_us=value)
        return entered

    try:
        record("run", pid=app.pid, revision=args.revision, environment=args.describe,
               utc=datetime.now(timezone.utc).isoformat(),
               kernel=platform.release(), clock_ticks_per_s=TICKS, refresh_hz=args.refresh,
               qt_env={key: env[key] for key in ("QT_QPA_PLATFORM", "QT_QUICK_BACKEND",
                       "QSG_RHI_BACKEND", "QSG_RENDER_LOOP", "QT_SCALE_FACTOR") if key in env})
        startup_deadline = time.monotonic() + 30
        while first_frame is None and app.poll() is None and time.monotonic() < startup_deadline:
            read(0.1)
        if first_frame is None:
            raise RuntimeError("No first frame in the startup trace")

        for name, duration in args.phase:
            if args.interactive:
                print(f"Prepare {name}; press Enter when ready.", file=sys.stderr, flush=True)
                selector.register(sys.stdin, selectors.EVENT_READ)
                try:
                    while app.poll() is None and not read(0.1):
                        pass
                finally:
                    selector.unregister(sys.stdin)
                if app.poll() is not None:
                    raise RuntimeError(f"Sillage exited before phase {name}")

            # Drain frames received during preparation before marking the phase.
            read(0)
            phase_frames.clear()
            record("phase_start", name=name, requested_s=duration)
            phase_start = time.monotonic()
            next_sample = phase_start
            samples = []
            while app.poll() is None:
                now = time.monotonic()
                if now >= next_sample or now >= phase_start + duration:
                    boottime = time.clock_gettime(time.CLOCK_BOOTTIME)
                    processes = [dict(pid=pid, start_ticks=born, cpu_ticks=ticks, **memory(task))
                                 for pid, task, born, ticks in process_tree(app.pid)]
                    if processes:
                        samples.append(record("sample", boottime_s=boottime, processes=processes))
                    next_sample = now + args.interval
                remaining = phase_start + duration - time.monotonic()
                if remaining <= 0:
                    break
                read(max(0, min(remaining, next_sample - time.monotonic())))
            read(0)
            exited = app.poll()
            record("phase_summary", name=name, app_exit=exited,
                   **summarize(samples, phase_frames, args.refresh))
            if exited is not None:
                if not args.allow_exit or exited != 0:
                    raise RuntimeError(f"Sillage exited during phase {name} with status {exited}")
                break
    finally:
        selector.close()
        # SIGTERM also reaches the supervised audio child if Qt cannot shut down normally.
        try:
            os.killpg(app.pid, signal.SIGTERM)
        except ProcessLookupError:
            pass
        try:
            app.wait(timeout=5)
        except subprocess.TimeoutExpired:
            os.killpg(app.pid, signal.SIGKILL)
            app.wait()
        app.stderr.close()


def phase(value):
    name, separator, seconds = value.rpartition("=")
    if not separator or not name:
        raise argparse.ArgumentTypeError("Use NAME=SECONDS")
    return name, positive(seconds)


def positive(value):
    try:
        number = float(value)
    except ValueError:
        raise argparse.ArgumentTypeError("Expected a finite positive number") from None
    if not math.isfinite(number) or number <= 0:
        raise argparse.ArgumentTypeError("Expected a finite positive number")
    return number


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True, help="New JSONL output file")
    parser.add_argument("--revision", required=True, help="Revision used to build the executable")
    parser.add_argument("--describe", required=True, help="Hardware, renderer, build and fixture")
    parser.add_argument("--refresh", type=positive, required=True, help="Display refresh in Hz")
    parser.add_argument("--interval", type=positive, default=1, help="Sampling interval in seconds")
    parser.add_argument("--phase", action="append", type=phase, required=True)
    parser.add_argument("--interactive", action="store_true", help="Wait for Enter before each phase")
    parser.add_argument("--allow-exit", action="store_true", help="Allow a successful smoke-test exit")
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    if args.command[:1] == ["--"]:
        args.command.pop(0)
    if not args.command:
        parser.error("Provide the Sillage executable after --")
    if args.allow_exit and len(args.phase) != 1:
        parser.error("--allow-exit requires exactly one phase")
    try:
        with args.out.open("x") as output:
            benchmark(args, output)
    except (OSError, RuntimeError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
