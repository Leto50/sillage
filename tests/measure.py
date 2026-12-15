"""Sample user + kernel CPU ticks and resident memory on Linux, without polling the app."""
import argparse
import os
import time
from pathlib import Path


def snapshot(pid):
    process = Path("/proc") / str(pid)
    fields = (process / "stat").read_text().rsplit(")", 1)[1].split()
    rss = int((process / "statm").read_text().split()[1]) * os.sysconf("SC_PAGE_SIZE")
    return int(fields[11]) + int(fields[12]), rss / 2**20


parser = argparse.ArgumentParser()
parser.add_argument("pid", type=int, nargs="+")
parser.add_argument("--seconds", type=float, default=10)
args = parser.parse_args()
initial = {pid: snapshot(pid) for pid in args.pid}
start = time.monotonic()
time.sleep(args.seconds)
for pid, (before, rss) in initial.items():
    after, last = snapshot(pid)
    seconds = time.monotonic() - start
    cpu = 100 * (after - before) / os.sysconf("SC_CLK_TCK") / seconds
    print(f"{pid} | {seconds:.2f} s | {rss:.1f} → {last:.1f} MiB RSS | {cpu:.2f}% CPU")
