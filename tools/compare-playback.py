#!/usr/bin/env python3
"""Compare two trios of exported Peel reports for one matched normal-speed scene."""
import argparse
import json
import math
import statistics
from pathlib import Path


def metric(group, key):
    value = group.get(key)
    if type(value) not in (float, int) or not math.isfinite(value) or value < 0:
        raise ValueError("missing or invalid " + key)
    return value


def extract(report):
    run = report["logs"]["runtime"]
    if run.get("termination") != "clean":
        raise ValueError("incomplete session")
    samples = run.get("health", [])
    if (not samples or run.get("ff_sessions") or run.get("fast_forward")
            or any(s.get("fast") is not False for s in samples)):
        raise ValueError("normal-speed samples required")
    totals = run["playback_totals"]
    frames = metric(totals, "frames")
    if frames < 1:
        raise ValueError("no frames")
    values = {
        "Frames": frames,
        "Speed (%)": statistics.median(metric(s, "speed_pct") for s in samples),
        "Holds >= 100 ms": metric(run["diagnosis"], "holds_100ms"),
        "Audio recoveries": metric(totals, "audio_recoveries"),
        "Audio dropped (ms)": metric(totals, "audio_dropped_ms"),
        "Audio stretched (ms)": metric(totals, "audio_stretched_ms"),
    }
    panels = run.get("panels") or {}
    if panels.get("poll_to_flip_us") is not None:
        values["Poll to flip (ms)"] = metric(panels, "poll_to_flip_us") / 1000
    return values


def compare(runs):
    frames = [r["Frames"] for r in runs]
    if max(frames) > min(frames) * 1.05:
        raise ValueError("frame counts differ by more than 5%")
    print("Median of three runs. Speed uses the last available health samples.")
    print(f"{'Measurement':24} {'Before':>12} {'After':>12} {'Delta':>12}")
    for key in runs[0]:
        if not all(key in r for r in runs):
            continue
        a, b = (statistics.median(r[key] for r in group)
                for group in (runs[:3], runs[3:]))
        print(f"{key:24} {a:12.2f} {b:12.2f} {b-a:+12.2f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--before", nargs=3, required=True, type=Path)
    parser.add_argument("--after", nargs=3, required=True, type=Path)
    args = parser.parse_args()
    try:
        paths = args.before + args.after
        if len({p.resolve() for p in paths}) != 6:
            raise ValueError("six separate reports required")
        compare([extract(json.loads(p.read_text(encoding="utf-8"))) for p in paths])
    except (KeyError, OSError, ValueError, TypeError, AttributeError, OverflowError) as exc:
        parser.error("check report format and matched sessions (" + type(exc).__name__ + ")"
                     if type(exc) is not ValueError else str(exc))
