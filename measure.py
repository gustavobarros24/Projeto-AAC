#!/usr/bin/env python3

import argparse
import re
from pathlib import Path
from statistics import median

IQR_MULTIPLIER = 1.5

FLOAT = r"([0-9]+(?:\.[0-9]+)?)"

RE_ELAPSED = re.compile(rf"Elapsed Time:\s*{FLOAT}\s*seconds", re.IGNORECASE)
RE_GFLOPS  = re.compile(rf"Performance:\s*{FLOAT}\s*GFLOPS/s", re.IGNORECASE)
RE_BW      = re.compile(rf"Est\.?\s*Bandwidth:\s*{FLOAT}\s*GB/s", re.IGNORECASE)


def parse_one(file_path: Path):
    txt = file_path.read_text(errors="replace")
    m_t = RE_ELAPSED.search(txt)
    m_p = RE_GFLOPS.search(txt)
    m_b = RE_BW.search(txt)

    # Return None if the expected markers are not present
    if not (m_t and m_p and m_b):
        return None

    return {
        "file": file_path.name,
        "elapsed_s": float(m_t.group(1)),
        "gflops_s": float(m_p.group(1)),
        "bandwidth_gbs": float(m_b.group(1)),
    }


def percentile(sorted_vals, p):
    """Linear interpolation percentile (p in [0,1])."""
    if not sorted_vals:
        return None
    if len(sorted_vals) == 1:
        return sorted_vals[0]
    x = (len(sorted_vals) - 1) * p
    lo = int(x)
    hi = min(lo + 1, len(sorted_vals) - 1)
    frac = x - lo
    return sorted_vals[lo] * (1 - frac) + sorted_vals[hi] * frac


def iqr_filter(values, k=IQR_MULTIPLIER):
    """Return boolean mask of kept values using Tukey fences."""
    n = len(values)
    if n < 4:
        return [True] * n  # too few points to robustly filter

    order = sorted(range(n), key=lambda i: values[i])
    sorted_vals = [values[i] for i in order]

    q1 = percentile(sorted_vals, 0.25)
    q3 = percentile(sorted_vals, 0.75)
    iqr = q3 - q1
    lo = q1 - k * iqr
    hi = q3 + k * iqr

    kept = [False] * n
    for i, v in enumerate(values):
        kept[i] = (lo <= v <= hi)
    return kept


def main():
    ap = argparse.ArgumentParser(description="Parse Jacobi run outputs and compute IQR-filtered median stats.")
    ap.add_argument("--input_dir", required=True, help="Directory containing jacobi_run_*.out")
    ap.add_argument("--iqr-k", type=float, default=IQR_MULTIPLIER, help=f"IQR multiplier (default: {IQR_MULTIPLIER})")
    args = ap.parse_args()

    d = Path(args.input_dir)
    if not d.is_dir():
        raise SystemExit(f"ERROR: input_dir does not exist or is not a directory: {d}")

    files = sorted(d.glob("jacobi_run_*.out"))

    rows = []
    bad = []
    for f in files:
        r = parse_one(f)
        if r is None:
            bad.append(f.name)
        else:
            rows.append(r)

    if not rows:
        raise SystemExit("ERROR: No valid run files parsed. Check file names and output format.")

    # IQR filtering on elapsed time
    elapsed = [r["elapsed_s"] for r in rows]
    keep_mask = iqr_filter(elapsed, k=args.iqr_k)

    kept = [r for r, k in zip(rows, keep_mask) if k]
    removed = [r for r, k in zip(rows, keep_mask) if not k]

    def med(key):
        return median([r[key] for r in kept])

    print("=== Jacobi Summary (IQR-filtered, median) ===")
    print(f"Input dir: {d}")
    print(f"Runs considered: {len(files)}")
    print(f"Runs parsed: {len(rows)}")
    if bad:
        print(f"Runs skipped (unparseable): {bad}")
    print(f"Outlier rule: Tukey IQR, k={args.iqr_k}, applied on elapsed time")
    print(f"Kept runs: {len(kept)} | Removed as outliers: {len(removed)}")
    if removed:
        print("Removed:")
        for r in removed:
            print(f"  - {r['file']}: elapsed={r['elapsed_s']:.6f}s")

    print("")
    print(f"Median Elapsed Time:   {med('elapsed_s'):.6f} s")
    print(f"Median Performance:    {med('gflops_s'):.6f} GFLOP/s")
    print(f"Median Est. Bandwidth: {med('bandwidth_gbs'):.6f} GB/s")
    print("")

    # Optional: show kept runs (useful for traceability)
    print("Kept runs:")
    for r in kept:
        print(f"  - {r['file']}: t={r['elapsed_s']:.6f}s, "
              f"perf={r['gflops_s']:.6f} GFLOP/s, bw={r['bandwidth_gbs']:.6f} GB/s")


if __name__ == "__main__":
    main()
