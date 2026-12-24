# vulkan-render-engine

A real-time Vulkan 1.3 renderer in C++20. The project is a compact frame-graph engine with bindless descriptors, metallic-roughness PBR, image-based lighting, cascaded shadows, HDR tonemapping, FXAA, and GPU-driven frustum culling.

## Motivation

Modern Vulkan exposes dynamic rendering, synchronization2, and descriptor indexing as core 1.3 features. This repository implements those features in a small engine that can be built on Linux and Windows, rendered headlessly on a software Vulkan device, and validated with the Khronos validation layers.

## Architecture

```
                    +------------------+
                    |  Application     |
                    |  camera / input  |
                    |  ImGui debug UI  |
                    +--------+---------+
                             |
                    +--------v---------+
                    |  Scene graph     |
                    |  glTF / procedural|
                    +--------+---------+
                             |
          +------------------v-------------------+
          |  Renderer                             |
          |  frames-in-flight, timestamps, IBL    |
          +--+-------------+-------------+--------+
             |             |             |
     +-------v--+   +------v-----+  +---v────────+
     | Bindless |   | Frame graph|  | Pipelines  |
     | heap     |   | barriers   |  | GLSL->SPIR-V|
     +----------+   +------+-----+  +------------+
                           |
                    +------v-------+
                    | Vulkan 1.3   |
                    | VMA / volk   |
                    +--------------+
```

Per frame the graph records:

1. Four cascaded shadow maps
2. Depth prepass
3. Compute frustum cull that writes `VkDrawIndexedIndirectCommand` records
4. Sky + PBR lighting into an RGBA16F target
5. ACES tonemap and FXAA
6. PNG readback in headless mode

The frame graph tracks image layouts and emits `vkCmdPipelineBarrier2` transitions from declared usages, following the resource-state idea in O'Donnell's FrameGraph talk.

## Repository layout

```
cmake/                 shader compilation helpers
shaders/               GLSL compiled to SPIR-V at build time
src/core/              instance, device, VMA
src/rhi/               buffers, images, bindless heap
src/graph/             frame graph
src/scene/             camera, scene graph, glTF, procedural scene
src/render/            pipelines, IBL, CSM, culling, optional ray query
src/cpu/               CPU reference BRDF, frustum, CSM, Hi-Z, tonemap
src/app/               window, ImGui, headless entry
tests/                 CPU and graph unit tests
scripts/               asset download, headless CI, owner GPU run
assets/golden/         small lavapipe reference images
results/               measured output from this environment
third_party/           volk, VMA, cgltf, stb, Dear ImGui
```

## Build, run, test

See [docs/BUILD.md](docs/BUILD.md) for Linux and Windows details.

```bash
make            # configure + Release build
make test       # unit tests
make headless   # lavapipe/offscreen render and golden compare
make ci         # test + headless
```

Interactive viewer:

```bash
./build/vre --validation
```

Headless capture:

```bash
./build/vre --headless --frames 4 --width 128 --height 128 --out results/headless --validation
```

Optional ray query (device must support `VK_KHR_ray_query`):

```bash
./build/vre --headless --frames 4 --width 128 --height 128 --out results/rt --validation --rt
```

glTF models are not committed. Download a small Khronos sample set with:

```bash
./scripts/download_assets.sh
./build/vre --gltf assets/downloaded/DamagedHelmet.glb
```

## Results

All numbers below were produced in this environment on Mesa lavapipe (`llvmpipe`, LLVM 20.1.2). They are **software rasterizer timings and are not representative** of a discrete GPU.

Commands are listed in `results/commands.txt`. Raw logs are under `results/`.

| Check | Result |
| --- | --- |
| Unit tests | 40 checks, 0 failures (`results/unit_tests.txt`) |
| CTest | 2/2 passed (`results/ctest.txt`) |
| Headless 128x128, 4 frames, validation | 0 errors, 0 warnings (`results/lavapipe_timings.txt`) |
| Golden compare | max_abs=0, mean_abs=0 (`results/golden_compare.txt`) |
| Repeat render vs goldens | max_abs=0 (`results/determinism_compare.txt`) |
| Lavapipe ray query 64x64, 1 frame | 0 validation errors (`results/lavapipe_rt_timings.txt`) |

Last-frame lavapipe timestamp total at 128x128: **16.318 ms** (software rasterizer, not representative). Per-pass values are in `results/lavapipe_timings.txt`.

RTX 4090 frame times and hardware RT: **not measured**. Run `./scripts/run_gpu.sh` on the owner machine; see [docs/WSL2.md](docs/WSL2.md).

Windows MSVC build: **not measured** in this Linux environment. The CMake project is written for MSVC + the Vulkan SDK.

## Limitations

- Hi-Z occlusion culling has a CPU reference and a compute shader path, but the GPU Hi-Z pyramid is not filled from the depth buffer yet. Runtime culling currently uses frustum tests.
- The default showcase uses a procedural environment rather than a captured HDR panorama.
- glTF loading reads geometry and metallic-roughness factors. Texture images from glTF files are not uploaded yet.
- TAA is not implemented; FXAA is the anti-aliasing path.
- Ray-query reflections currently darken the prefiltered environment on hit rather than tracing a full shaded reflection.
- Lavapipe timings must not be compared with RTX 4090 results.

## Tech Stack

- C++20, CMake, Ninja/Make
- Vulkan 1.3: dynamic rendering, synchronization2
- volk, Vulkan Memory Allocator
- GLFW, GLM
- glTF 2.0 via cgltf
- GLSL compiled with glslangValidator
- Dear ImGui
- Mesa lavapipe for CI
- GitHub Actions on `ubuntu-latest`

## References

- Khronos Group. *Vulkan 1.3 Specification*. https://registry.khronos.org/vulkan/specs/1.3/html/vkspec.html
- Alexander Overvoorde. *Vulkan Tutorial* / vkguide material. https://vkguide.dev/ and https://vulkan-tutorial.com/
- Sascha Willems. *Vulkan Samples*. https://github.com/SaschaWillems/Vulkan
- Joey de Vries. *LearnOpenGL: PBR*. https://learnopengl.com/PBR/Theory
- Brian Karis. *Real Shading in Unreal Engine 4*. SIGGRAPH 2013 Course: Physically Based Shading in Theory and Practice. https://blog.selfshadow.com/publications/s2013-shading-course/karis/s2013_pbs_epic_notes_v2.pdf
- Khronos Group. *glTF Sample Assets*. https://github.com/KhronosGroup/glTF-Sample-Assets
- Yuriy O'Donnell. *FrameGraph: Extensible Rendering Architecture in Frostbite*. GDC 2017. https://www.gdcvault.com/play/1024612/FrameGraph-Extensible-Rendering-Architecture-in
- Zhang, F., Sun, H., Xu, L., Lun, L. *Parallel-Split Shadow Maps for Large-scale Virtual Environments*. ACM VRCIA 2006. Practical split scheme as summarized in *GPU Gems 3*, Chapter 10. https://developer.nvidia.com/gpugems/gpugems3/part-ii-light-and-shadows/chapter-10-parallel-split-shadow-maps-programmable-gpus
- Stephen Hill, Naty Hoffman. *Real-Time Rendering of Glossy Reflections Using Cubemaps*. Game Developers Conference / related split-sum IBL notes; implementation follows LearnOpenGL IBL. https://learnopengl.com/PBR/IBL/Specular-IBL
- Krzysztof Narkowicz. *ACES Filmic Tone Mapping Curve*. 2015. https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/
- Timothy Lottes. *FXAA*. NVIDIA white paper. https://developer.download.nvidia.com/assets/gamedev/files/sdk/11/FXAA_WhitePaper.pdf
- GPUOpen. *Vulkan Memory Allocator*. https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator
- Arseny Kapoulkine. *volk*. https://github.com/zeux/volk
- Johannes Kuhlmann. *cgltf*. https://github.com/jkuhlmann/cgltf
- Omar Cornut. *Dear ImGui*. https://github.com/ocornut/imgui
- GLFW. https://www.glfw.org/
- GLM. https://github.com/g-truc/glm

## License

MIT. Copyright (c) 2026 Wenyu Dong.
