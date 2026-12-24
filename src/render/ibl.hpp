#pragma once

#include "core/gpu_allocator.hpp"
#include "render/pipelines.hpp"
#include "rhi/bindless.hpp"
#include "rhi/resources.hpp"

namespace vre {

struct IblMaps {
  GpuImage env;
  GpuImage irradiance;
  GpuImage prefilter;
  GpuImage brdf;
  uint32_t env_id = 0;
  uint32_t irradiance_id = 0;
  uint32_t prefilter_id = 0;
  uint32_t brdf_id = 0;
};

void generate_ibl(VkDeviceContext& ctx, GpuAllocator& alloc, BindlessHeap& heap, PipelineLibrary& pipes,
                  VkCommandPool pool, IblMaps& maps);
void destroy_ibl(VkDeviceContext& ctx, GpuAllocator& alloc, IblMaps& maps);

}  // namespace vre
