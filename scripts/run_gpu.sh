#!/usr/bin/env bash
# Owner-run GPU validation. Requires a real Vulkan device (RTX 4090 expected).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-gpu}"
OUT="$ROOT/results/gpu"
mkdir -p "$OUT"

echo "=== GPU detection ===" | tee "$OUT/gpu_detect.txt"
"$ROOT/scripts/detect_gpu_arch.sh" | tee -a "$OUT/gpu_detect.txt"

cmake -S "$ROOT" -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" -j "$(nproc 2>/dev/null || echo 4)"
ctest --test-dir "$BUILD_DIR" --output-on-failure | tee "$OUT/ctest.txt"

echo "=== vulkaninfo ===" | tee "$OUT/vulkaninfo_summary.txt"
vulkaninfo --summary | tee -a "$OUT/vulkaninfo_summary.txt" || true

echo "=== windowed is interactive; headless GPU capture ==="
"$BUILD_DIR/vre" --headless --frames 32 --width 1280 --height 720 \
  --out "$OUT/headless" --validation | tee "$OUT/headless.log"

if "$BUILD_DIR/vre" --help >/dev/null; then
  "$BUILD_DIR/vre" --headless --frames 16 --width 1280 --height 720 \
    --out "$OUT/headless_rt" --validation --rt | tee "$OUT/headless_rt.log" || true
fi

if [[ -f "$ROOT/assets/downloaded/DamagedHelmet.glb" ]]; then
  "$BUILD_DIR/vre" --headless --frames 8 --width 1280 --height 720 \
    --gltf "$ROOT/assets/downloaded/DamagedHelmet.glb" \
    --out "$OUT/helmet" --validation | tee "$OUT/helmet.log"
fi

echo "GPU results written under $OUT"
echo "RTX 4090 frame times should be copied into results/ after this script."
