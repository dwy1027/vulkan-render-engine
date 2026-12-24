#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${1:-$ROOT/build}"
OUT_DIR="${2:-$ROOT/results/headless}"
FRAMES="${FRAMES:-4}"
WIDTH="${WIDTH:-128}"
HEIGHT="${HEIGHT:-128}"

mkdir -p "$OUT_DIR"
export VK_ICD_FILENAMES="${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}"
export VK_DRIVER_FILES="${VK_DRIVER_FILES:-$VK_ICD_FILENAMES}"

"$BUILD_DIR/vre" --headless --frames "$FRAMES" --width "$WIDTH" --height "$HEIGHT" \
  --out "$OUT_DIR" --validation | tee "$ROOT/results/headless_run.log"

if [[ -d "$ROOT/assets/golden" ]] && ls "$ROOT/assets/golden"/*.png >/dev/null 2>&1; then
  python3 "$ROOT/scripts/compare_images.py" \
    --golden "$ROOT/assets/golden" \
    --candidate "$OUT_DIR" \
    --max-abs 32 \
    --max-mean 2.0 \
    --report "$ROOT/results/golden_compare.txt"
fi
