#!/usr/bin/env bash
# Report the local NVIDIA GPU and a CUDA arch hint. Defaults to sm_89 (RTX 4090).
set -euo pipefail
DEFAULT_ARCH="${CUDA_ARCH:-sm_89}"
if command -v nvidia-smi >/dev/null 2>&1; then
  nvidia-smi --query-gpu=name,memory.total,driver_version,compute_cap --format=csv
  CAP="$(nvidia-smi --query-gpu=compute_cap --format=csv,noheader | head -n1 | tr -d ' ')"
  if [[ -n "$CAP" ]]; then
    echo "sm_${CAP/./}"
    exit 0
  fi
fi
echo "nvidia-smi not available; default CUDA arch ${DEFAULT_ARCH}"
echo "$DEFAULT_ARCH"
