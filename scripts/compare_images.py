#!/usr/bin/env python3
"""Compare rendered PNGs against golden images with a per-channel tolerance."""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image


def load(path: Path) -> np.ndarray:
    return np.asarray(Image.open(path).convert("RGBA"), dtype=np.int16)


def main() -> int:
    p = argparse.ArgumentParser()
    p.add_argument("--golden", required=True)
    p.add_argument("--candidate", required=True)
    p.add_argument("--max-abs", type=int, default=8)
    p.add_argument("--max-mean", type=float, default=1.5)
    p.add_argument("--report", default="")
    args = p.parse_args()

    golden_dir = Path(args.golden)
    cand_dir = Path(args.candidate)
    goldens = sorted(golden_dir.glob("*.png"))
    if not goldens:
        print(f"no golden PNGs in {golden_dir}", file=sys.stderr)
        return 1

    lines = []
    failed = False
    for g in goldens:
        c = cand_dir / g.name
        if not c.exists():
            lines.append(f"MISSING {g.name}")
            failed = True
            continue
        a = load(g)
        b = load(c)
        if a.shape != b.shape:
            lines.append(f"SHAPE {g.name}: golden {a.shape} candidate {b.shape}")
            failed = True
            continue
        diff = np.abs(a.astype(np.int16) - b.astype(np.int16))
        max_abs = int(diff.max())
        mean_abs = float(diff.mean())
        ok = max_abs <= args.max_abs and mean_abs <= args.max_mean
        status = "OK" if ok else "FAIL"
        lines.append(f"{status} {g.name}: max_abs={max_abs} mean_abs={mean_abs:.4f}")
        if not ok:
            failed = True

    report = "\n".join(lines) + "\n"
    print(report, end="")
    if args.report:
        Path(args.report).write_text(report, encoding="utf-8")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
