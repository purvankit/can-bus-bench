"""Look for floods and replays in a CAN capture.

    python tools/find_attacks.py data/capture.csv

Flood:  frames arrive at 100 per second or faster, measured over 200 ms.
Replay: the same payload turns up at least 5 times within 20 frames.
"""
import csv
import sys
from collections import deque

FLOOD_WINDOW_US = 200_000
FLOOD_RATE = 100
REPLAY_WINDOW = 20
REPLAY_REPEATS = 5


def load(path):
    with open(path, newline="") as f:
        return [(int(r["timestamp_us"]), r["can_id"], r["data_list"]) for r in csv.DictReader(f)]


def label(frames):
    labels = ["ok"] * len(frames)

    recent = deque()
    for i, (_, _, data) in enumerate(frames):
        recent.append((i, data))
        if len(recent) > REPLAY_WINDOW:
            recent.popleft()
        same = [j for j, d in recent if d == data]
        if data != "[]" and len(same) >= REPLAY_REPEATS:
            for j in same:
                labels[j] = "replay"

    # Floods are marked last, so a very fast replay counts as a flood
    recent = deque()
    for i, (t, _, _) in enumerate(frames):
        recent.append(i)
        while frames[recent[0]][0] < t - FLOOD_WINDOW_US:
            recent.popleft()
        if len(recent) * 1_000_000 / FLOOD_WINDOW_US >= FLOOD_RATE:
            for j in recent:
                labels[j] = "flood"
    return labels


def events(frames, labels, gap_us=2_000_000):
    """Join neighbouring marked frames of one kind into events."""
    found = []
    for (t, can_id, _), kind in zip(frames, labels):
        if kind == "ok":
            continue
        last = found[-1] if found else None
        if last and last["kind"] == kind and t - last["end"] <= gap_us:
            last["end"] = t
            last["frames"] += 1
            last["ids"].add(can_id)
        else:
            found.append({"kind": kind, "start": t, "end": t, "frames": 1, "ids": {can_id}})
    return found


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    frames = load(sys.argv[1])
    if not frames:
        sys.exit("No frames in this file.")
    start = frames[0][0]
    print(f"{len(frames)} frames over {(frames[-1][0] - start) / 1e6:.0f} s\n")
    for e in events(frames, label(frames)):
        a, b = (e["start"] - start) / 1e6, (e["end"] - start) / 1e6
        print(f"{e['kind']:<7} {a:6.1f} s to {b:6.1f} s  {e['frames']:5d} frames  {', '.join(sorted(e['ids']))}")


if __name__ == "__main__":
    main()
