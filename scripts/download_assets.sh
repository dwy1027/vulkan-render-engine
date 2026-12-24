#!/usr/bin/env bash
# Download a small subset of Khronos glTF Sample Assets. Files are not committed.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEST="$ROOT/assets/downloaded"
mkdir -p "$DEST"

download() {
  local name="$1"
  local url="$2"
  if [[ -f "$DEST/$name" ]]; then
    echo "already present: $name"
    return
  fi
  echo "downloading $name"
  curl -fL --retry 3 -o "$DEST/$name" "$url"
}

# Damaged Helmet (glTF 2.0 binary) from Khronos glTF-Sample-Assets
download "DamagedHelmet.glb" \
  "https://github.com/KhronosGroup/glTF-Sample-Assets/raw/main/Models/DamagedHelmet/glTF-Binary/DamagedHelmet.glb"

download "BoomBox.glb" \
  "https://github.com/KhronosGroup/glTF-Sample-Assets/raw/main/Models/BoomBox/glTF-Binary/BoomBox.glb"

echo "assets in $DEST"
