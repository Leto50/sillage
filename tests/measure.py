"""Sample user + kernel CPU ticks and resident memory on Linux, without polling the app."""
import argparse
import os
import time
from pathlib import Path


def snapshot(pid):
    process = Path("/proc") / str(pid)
    fields = (process / "stat").read_text().rsplit(")", 1)[1].split()
    memory = {}
    for line in (process / "smaps_rollup").read_text().splitlines()[1:]:
        key, value = line.split(":", 1)
        memory[key] = int(value.split()[0]) / 1024
    uss = memory["Private_Clean"] + memory["Private_Dirty"]
    return int(fields[11]) + int(fields[12]), memory["Rss"], memory["Pss"], uss


parser = argparse.ArgumentParser()
parser.add_argument("pid", type=int, nargs="+")
parser.add_argument("--seconds", type=float, default=10)
args = parser.parse_args()
initial = {pid: snapshot(pid) for pid in args.pid}
start = time.monotonic()
time.sleep(args.seconds)
for pid, (before, rss, _, _) in initial.items():
    after, last, pss, uss = snapshot(pid)
    seconds = time.monotonic() - start
    cpu = 100 * (after - before) / os.sysconf("SC_CLK_TCK") / seconds
    print(f"{pid} | {seconds:.2f} s | {rss:.1f} → {last:.1f} MiB RSS | {pss:.1f} MiB PSS | {uss:.1f} MiB USS | {cpu:.2f}% CPU")
