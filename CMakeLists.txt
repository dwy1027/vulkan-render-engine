cmake_minimum_required(VERSION 3.20)
project(vulkan_render_engine VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(MSVC)
  add_compile_options(/W4 /permissive- /Zc:__cplusplus /utf-8)
  add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options(-Wall -Wextra -Wpedantic -Wno-unused-parameter -Wno-missing-field-initializers)
endif()

option(VRE_BUILD_TESTS "Build unit tests" ON)
option(VRE_ENABLE_VALIDATION "Enable Vulkan validation layers by default in Debug" ON)
option(VRE_FETCH_DEPS "Fetch GLFW and GLM if not found" ON)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake)
include(CompileShaders)
include(FetchContent)

find_package(Vulkan REQUIRED)

# GLFW
find_package(glfw3 QUIET)
if(NOT glfw3_FOUND)
  if(NOT VRE_FETCH_DEPS)
    message(FATAL_ERROR "glfw3 not found")
  endif()
  FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
  )
  set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(glfw)
endif()

# GLM
find_package(glm QUIET)
if(NOT glm_FOUND)
  if(NOT VRE_FETCH_DEPS)
    message(FATAL_ERROR "glm not found")
  endif()
  FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.1
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(glm)
endif()

# volk (vendored)
add_library(vre_volk STATIC third_party/volk/volk.c)
target_include_directories(vre_volk PUBLIC third_party/volk)
target_compile_definitions(vre_volk PUBLIC VK_NO_PROTOTYPES)
target_link_libraries(vre_volk PUBLIC Vulkan::Vulkan)
if(UNIX AND NOT APPLE)
  target_link_libraries(vre_volk PUBLIC ${CMAKE_DL_LIBS})
endif()

# Dear ImGui
add_library(vre_imgui STATIC
  third_party/imgui/imgui.cpp
  third_party/imgui/imgui_draw.cpp
  third_party/imgui/imgui_tables.cpp
  third_party/imgui/imgui_widgets.cpp
  third_party/imgui/backends/imgui_impl_glfw.cpp
  third_party/imgui/backends/imgui_impl_vulkan.cpp
)
target_include_directories(vre_imgui PUBLIC
  third_party/imgui
  third_party/imgui/backends
  third_party/volk
)
target_compile_definitions(vre_imgui PUBLIC
  IMGUI_IMPL_VULKAN_USE_VOLK
  VK_NO_PROTOTYPES
)
target_link_libraries(vre_imgui PUBLIC Vulkan::Vulkan glfw vre_volk)

# Shaders
set(VRE_SHADER_DIR ${CMAKE_SOURCE_DIR}/shaders)
set(VRE_SPV_DIR ${CMAKE_BINARY_DIR}/shaders)
file(GLOB VRE_SHADER_SOURCES
  ${VRE_SHADER_DIR}/*.vert
  ${VRE_SHADER_DIR}/*.frag
  ${VRE_SHADER_DIR}/*.comp
)
# Ray-query variant of the PBR fragment shader
set(VRE_RT_FRAG ${VRE_SHADER_DIR}/pbr.frag)
find_program(GLSLANG_VALIDATOR glslangValidator HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin")
if(NOT GLSLANG_VALIDATOR)
  message(FATAL_ERROR "glslangValidator not found")
endif()
file(MAKE_DIRECTORY ${VRE_SPV_DIR})
set(VRE_SPV_OUTPUTS "")
foreach(SRC ${VRE_SHADER_SOURCES})
  get_filename_component(FNAME ${SRC} NAME)
  set(SPV ${VRE_SPV_DIR}/${FNAME}.spv)
  add_custom_command(
    OUTPUT ${SPV}
    COMMAND ${GLSLANG_VALIDATOR} -V --target-env vulkan1.3 -I${VRE_SHADER_DIR} -o ${SPV} ${SRC}
    DEPENDS ${SRC} ${VRE_SHADER_DIR}/common.glsl
    COMMENT "SPIR-V ${FNAME}"
    VERBATIM
  )
  list(APPEND VRE_SPV_OUTPUTS ${SPV})
endforeach()
# RT variant
add_custom_command(
  OUTPUT ${VRE_SPV_DIR}/pbr_rt.frag.spv
  COMMAND ${GLSLANG_VALIDATOR} -V --target-env vulkan1.3 -DVRE_RAY_QUERY=1 -I${VRE_SHADER_DIR} -o ${VRE_SPV_DIR}/pbr_rt.frag.spv ${VRE_RT_FRAG}
  DEPENDS ${VRE_RT_FRAG} ${VRE_SHADER_DIR}/common.glsl
  COMMENT "SPIR-V pbr_rt.frag"
  VERBATIM
)
list(APPEND VRE_SPV_OUTPUTS ${VRE_SPV_DIR}/pbr_rt.frag.spv)
add_custom_target(vre_shaders ALL DEPENDS ${VRE_SPV_OUTPUTS})

# CPU reference library (no Vulkan)
add_library(vre_cpu STATIC
  src/cpu/brdf.cpp
  src/cpu/frustum.cpp
  src/cpu/tonemap.cpp
  src/cpu/csm.cpp
  src/cpu/hiz.cpp
  src/cpu/image.cpp
  src/scene/scene_graph.cpp
  src/scene/camera.cpp
)
target_include_directories(vre_cpu PUBLIC src third_party third_party/stb)
if(TARGET glm::glm)
  target_link_libraries(vre_cpu PUBLIC glm::glm)
else()
  target_link_libraries(vre_cpu PUBLIC glm)
endif()
target_compile_definitions(vre_cpu PUBLIC GLM_FORCE_DEPTH_ZERO_TO_ONE GLM_FORCE_RADIANS)

# Engine
add_library(vre_engine STATIC
  src/core/log.cpp
  src/core/vk_device.cpp
  src/core/gpu_allocator.cpp
  src/core/vma_impl.cpp
  src/rhi/resources.cpp
  src/rhi/bindless.cpp
  src/graph/render_graph.cpp
  src/scene/gltf_loader.cpp
  src/scene/procedural.cpp
  src/render/ibl.cpp
  src/render/pipelines.cpp
  src/render/timestamps.cpp
  src/render/renderer.cpp
  src/render/accel.cpp
  src/app/window.cpp
  src/app/imgui_layer.cpp
  src/app/png_write.cpp
  src/app/application.cpp
)
target_include_directories(vre_engine PUBLIC
  src
  third_party
  third_party/volk
  third_party/vma
  third_party/cgltf
  third_party/stb
  third_party/imgui
  third_party/imgui/backends
)
target_compile_definitions(vre_engine PUBLIC
  VK_NO_PROTOTYPES
  GLM_FORCE_DEPTH_ZERO_TO_ONE
  GLM_FORCE_RADIANS
  VRE_SHADER_DIR="${VRE_SPV_DIR}"
  VRE_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets"
  VRE_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)
if(VRE_ENABLE_VALIDATION)
  target_compile_definitions(vre_engine PUBLIC VRE_ENABLE_VALIDATION=1)
endif()
if(TARGET glm::glm)
  target_link_libraries(vre_engine PUBLIC vre_cpu vre_volk vre_imgui Vulkan::Vulkan glfw glm::glm)
else()
  target_link_libraries(vre_engine PUBLIC vre_cpu vre_volk vre_imgui Vulkan::Vulkan glfw glm)
endif()
add_dependencies(vre_engine vre_shaders)

add_executable(vre src/app/main.cpp)
target_link_libraries(vre PRIVATE vre_engine)
add_dependencies(vre vre_shaders)

if(VRE_BUILD_TESTS)
  enable_testing()
  add_executable(vre_tests
    tests/test_main.cpp
    tests/test_brdf.cpp
    tests/test_frustum.cpp
    tests/test_tonemap.cpp
    tests/test_csm.cpp
    tests/test_scene_graph.cpp
    tests/test_hiz.cpp
    tests/test_image.cpp
    tests/test_render_graph.cpp
  )
  target_include_directories(vre_tests PRIVATE src tests)
  target_link_libraries(vre_tests PRIVATE vre_cpu vre_engine)
  add_test(NAME unit COMMAND vre_tests)
  add_test(NAME vulkan_headless COMMAND vre --headless --frames 2 --width 64 --height 64 --out ${CMAKE_BINARY_DIR}/test_headless --validation)
endif()

install(TARGETS vre RUNTIME DESTINATION bin)
