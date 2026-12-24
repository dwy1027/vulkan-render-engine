# WSL2 GPU validation (RTX 4090)

These steps are for the owner machine: Windows 11 + WSL2 Ubuntu 24.04 with an NVIDIA RTX 4090.

GPU numbers stay **not measured** until this script is run on that machine.

## 1. Windows host

1. Install the current NVIDIA Game Ready / Studio driver.
2. Install WSL2 and Ubuntu 24.04.
3. Confirm the GPU is visible from Windows: `nvidia-smi`.

## 2. Ubuntu packages

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build pkg-config \
  libvulkan-dev vulkan-tools vulkan-validationlayers \
  libglfw3-dev libglm-dev glslang-tools \
  python3 python3-pil python3-numpy
```

WSL2 uses the Windows NVIDIA driver through `/usr/lib/wsl/lib`. Check:

```bash
nvidia-smi
vulkaninfo --summary
```

The device name should report the RTX 4090, not llvmpipe.

## 3. One-command GPU run

```bash
chmod +x scripts/*.sh
./scripts/run_gpu.sh
```

The script:

- Detects the GPU with `nvidia-smi` (`scripts/detect_gpu_arch.sh`, default `sm_89`)
- Builds Release
- Runs unit tests
- Captures a 1280x720 headless sequence
- Optionally enables `--rt` for `VK_KHR_ray_query`
- Loads `DamagedHelmet.glb` if `scripts/download_assets.sh` has been run

Results land in `results/gpu/`. Copy the measured frame times into `results/gpu_rtx4090.txt`.

## 4. Interactive viewer

```bash
./build-gpu/vre --validation
./build-gpu/vre --validation --rt
```

## 5. CUDA note

This repository is a Vulkan renderer. `scripts/detect_gpu_arch.sh` still reports the CUDA compute capability so the same machine notes used by companion CUDA projects stay consistent. The default override is `sm_89`.
