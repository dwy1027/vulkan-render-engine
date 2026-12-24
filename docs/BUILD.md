# Build instructions

## Linux (Ubuntu 24.04)

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build pkg-config \
  libvulkan-dev vulkan-tools vulkan-validationlayers mesa-vulkan-drivers \
  libglfw3-dev libglm-dev glslang-tools \
  libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev \
  python3 python3-pil python3-numpy
make
make test
make headless
```

If GLFW or GLM are missing, CMake fetches them.

Headless lavapipe:

```bash
export VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/lvp_icd.json
./build/vre --headless --frames 4 --width 128 --height 128 --out results/headless --validation
```

## Windows (MSVC + Vulkan SDK)

1. Install Visual Studio 2022 with the Desktop development with C++ workload.
2. Install the LunarG Vulkan SDK and confirm `VULKAN_SDK` is set.
3. Install CMake and Ninja (or use the Visual Studio generator).

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
build\vre.exe
build\vre.exe --headless --frames 4 --width 128 --height 128 --out results\headless --validation
```

GLFW and GLM are fetched automatically if they are not installed.

## Interactive controls

- WASD: move
- Mouse: look (GLFW cursor capture depends on the platform backend)
- Esc: quit
- ImGui panel: exposure, per-pass GPU timestamps, optional ray-query toggles
