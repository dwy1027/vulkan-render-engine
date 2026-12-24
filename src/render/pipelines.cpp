#include "render/pipelines.hpp"

#include "core/vk_check.hpp"
#include "rhi/resources.hpp"

#include <array>
#include <stdexcept>

namespace vre {
namespace {

VkPipelineShaderStageCreateInfo stage(VkShaderStageFlagBits s, VkShaderModule m) {
  VkPipelineShaderStageCreateInfo ci{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
  ci.stage = s;
  ci.module = m;
  ci.pName = "main";
  return ci;
}

Pipeline make_graphics(VkDevice device, VkPipelineLayout layout, VkShaderModule vs, VkShaderModule fs,
                       bool depth_only, bool has_fs, VkFormat color, VkFormat depth, bool depth_test,
                       bool depth_write, VkCullModeFlags cull, VkCompareOp depth_op) {
  std::vector<VkPipelineShaderStageCreateInfo> stages;
  stages.push_back(stage(VK_SHADER_STAGE_VERTEX_BIT, vs));
  if (has_fs) stages.push_back(stage(VK_SHADER_STAGE_FRAGMENT_BIT, fs));

  VkVertexInputBindingDescription bind{0, sizeof(float) * 12, VK_VERTEX_INPUT_RATE_VERTEX};
  std::array<VkVertexInputAttributeDescription, 4> attr{{
      {0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0},
      {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12},
      {2, 0, VK_FORMAT_R32G32_SFLOAT, 24},
      {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 32},
  }};
  VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  vi.vertexBindingDescriptionCount = 1;
  vi.pVertexBindingDescriptions = &bind;
  vi.vertexAttributeDescriptionCount = depth_only ? 1u : 4u;
  vi.pVertexAttributeDescriptions = attr.data();

  VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
  ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

  VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
  vp.viewportCount = 1;
  vp.scissorCount = 1;

  VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
  rs.polygonMode = VK_POLYGON_MODE_FILL;
  rs.cullMode = cull;
  rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
  rs.lineWidth = 1.0f;
  rs.depthBiasEnable = depth_only ? VK_TRUE : VK_FALSE;
  rs.depthBiasConstantFactor = 1.25f;
  rs.depthBiasSlopeFactor = 1.75f;

  VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
  ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

  VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
  ds.depthTestEnable = depth_test ? VK_TRUE : VK_FALSE;
  ds.depthWriteEnable = depth_write ? VK_TRUE : VK_FALSE;
  ds.depthCompareOp = depth_op;

  VkPipelineColorBlendAttachmentState blend{};
  blend.colorWriteMask = 0xF;
  VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
  cb.attachmentCount = (has_fs && !depth_only) ? 1u : 0u;
  cb.pAttachments = &blend;

  std::array<VkDynamicState, 2> dyn{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
  VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
  dy.dynamicStateCount = 2;
  dy.pDynamicStates = dyn.data();

  VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
  ri.colorAttachmentCount = (has_fs && !depth_only) ? 1u : 0u;
  ri.pColorAttachmentFormats = (has_fs && !depth_only) ? &color : nullptr;
  ri.depthAttachmentFormat = depth;

  VkGraphicsPipelineCreateInfo ci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
  ci.pNext = &ri;
  ci.stageCount = uint32_t(stages.size());
  ci.pStages = stages.data();
  ci.pVertexInputState = &vi;
  ci.pInputAssemblyState = &ia;
  ci.pViewportState = &vp;
  ci.pRasterizationState = &rs;
  ci.pMultisampleState = &ms;
  ci.pDepthStencilState = &ds;
  ci.pColorBlendState = &cb;
  ci.pDynamicState = &dy;
  ci.layout = layout;

  Pipeline p;
  p.layout = layout;
  VK_CHECK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &ci, nullptr, &p.pipeline));
  return p;
}

Pipeline make_fullscreen(VkDevice device, VkPipelineLayout layout, VkShaderModule vs, VkShaderModule fs,
                         VkFormat color, VkFormat depth = VK_FORMAT_UNDEFINED) {
  auto s0 = stage(VK_SHADER_STAGE_VERTEX_BIT, vs);
  auto s1 = stage(VK_SHADER_STAGE_FRAGMENT_BIT, fs);
  VkPipelineShaderStageCreateInfo stages[2] = {s0, s1};
  VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
  ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
  vp.viewportCount = 1;
  vp.scissorCount = 1;
  VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
  rs.cullMode = VK_CULL_MODE_NONE;
  rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
  rs.lineWidth = 1;
  rs.polygonMode = VK_POLYGON_MODE_FILL;
  VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
  ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
  VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
  VkPipelineColorBlendAttachmentState blend{};
  blend.colorWriteMask = 0xF;
  VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
  cb.attachmentCount = 1;
  cb.pAttachments = &blend;
  std::array<VkDynamicState, 2> dyn{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
  VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
  dy.dynamicStateCount = 2;
  dy.pDynamicStates = dyn.data();
  VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
  ri.colorAttachmentCount = 1;
  ri.pColorAttachmentFormats = &color;
  ri.depthAttachmentFormat = depth;
  VkGraphicsPipelineCreateInfo ci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
  ci.pNext = &ri;
  ci.stageCount = 2;
  ci.pStages = stages;
  ci.pVertexInputState = &vi;
  ci.pInputAssemblyState = &ia;
  ci.pViewportState = &vp;
  ci.pRasterizationState = &rs;
  ci.pMultisampleState = &ms;
  ci.pDepthStencilState = &ds;
  ci.pColorBlendState = &cb;
  ci.pDynamicState = &dy;
  ci.layout = layout;
  Pipeline p;
  p.layout = layout;
  VK_CHECK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &ci, nullptr, &p.pipeline));
  return p;
}

Pipeline make_compute(VkDevice device, VkPipelineLayout layout, VkShaderModule cs) {
  VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
  ci.stage = stage(VK_SHADER_STAGE_COMPUTE_BIT, cs);
  ci.layout = layout;
  Pipeline p;
  p.layout = layout;
  VK_CHECK(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &ci, nullptr, &p.pipeline));
  return p;
}

VkPipelineLayout make_layout(VkDevice device, const std::vector<VkDescriptorSetLayout>& sets,
                             uint32_t pc_size, VkShaderStageFlags pc_stages) {
  VkPushConstantRange pcr{};
  pcr.stageFlags = pc_stages;
  pcr.size = pc_size;
  VkPipelineLayoutCreateInfo ci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
  ci.setLayoutCount = uint32_t(sets.size());
  ci.pSetLayouts = sets.data();
  if (pc_size) {
    ci.pushConstantRangeCount = 1;
    ci.pPushConstantRanges = &pcr;
  }
  VkPipelineLayout layout;
  VK_CHECK(vkCreatePipelineLayout(device, &ci, nullptr, &layout));
  return layout;
}

}  // namespace

void PipelineLibrary::init(VkDeviceContext& ctx, BindlessHeap& heap, VkFormat hdr, VkFormat ldr,
                           VkFormat depth, const std::string& spv_dir) {
  auto load = [&](const char* name) { return load_shader(ctx.device, spv_dir + "/" + name); };

  VkDescriptorSetLayoutBinding imgb{};
  imgb.binding = 0;
  imgb.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
  imgb.descriptorCount = 1;
  imgb.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
  VkDescriptorSetLayoutCreateInfo lci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
  lci.bindingCount = 1;
  lci.pBindings = &imgb;
  VK_CHECK(vkCreateDescriptorSetLayout(ctx.device, &lci, nullptr, &compute_image_layout));
  VK_CHECK(vkCreateDescriptorSetLayout(ctx.device, &lci, nullptr, &compute_image_layout_set1));

  VkShaderModule pbr_vs = load("pbr.vert.spv");
  VkShaderModule pbr_fs = load("pbr.frag.spv");
  VkShaderModule pbr_rt_fs = VK_NULL_HANDLE;
  if (ctx.caps.ray_query) {
    pbr_rt_fs = load("pbr_rt.frag.spv");
  }
  VkShaderModule sh_vs = load("shadow.vert.spv");
  VkShaderModule sh_fs = load("shadow.frag.spv");
  VkShaderModule dp_vs = load("depth.vert.spv");
  VkShaderModule dp_fs = load("depth.frag.spv");
  VkShaderModule fs_vs = load("fullscreen.vert.spv");
  VkShaderModule sky_fs = load("sky.frag.spv");
  VkShaderModule tm_fs = load("tonemap.frag.spv");
  VkShaderModule fx_fs = load("fxaa.frag.spv");
  VkShaderModule cull_cs = load("cull.comp.spv");
  VkShaderModule hiz_cs = load("hiz.comp.spv");
  VkShaderModule brdf_cs = load("brdf_lut.comp.spv");
  VkShaderModule env_cs = load("gen_env.comp.spv");
  VkShaderModule irr_cs = load("irradiance.comp.spv");
  VkShaderModule pref_cs = load("prefilter.comp.spv");

  VkPipelineLayout pbr_layout = make_layout(ctx.device, {heap.layout()}, 0, 0);
  pbr = make_graphics(ctx.device, pbr_layout, pbr_vs, pbr_fs, false, true, hdr, depth, true, true,
                      VK_CULL_MODE_BACK_BIT, VK_COMPARE_OP_LESS_OR_EQUAL);
  if (ctx.caps.ray_query) {
    pbr_rt = make_graphics(ctx.device, pbr_layout, pbr_vs, pbr_rt_fs, false, true, hdr, depth, true, true,
                           VK_CULL_MODE_BACK_BIT, VK_COMPARE_OP_LESS_OR_EQUAL);
  }

  VkPipelineLayout shadow_layout =
      make_layout(ctx.device, {heap.layout()}, sizeof(uint32_t), VK_SHADER_STAGE_VERTEX_BIT);
  shadow = make_graphics(ctx.device, shadow_layout, sh_vs, sh_fs, true, false, hdr, depth, true, true,
                         VK_CULL_MODE_FRONT_BIT, VK_COMPARE_OP_LESS_OR_EQUAL);

  VkPipelineLayout depth_layout = make_layout(ctx.device, {heap.layout()}, 0, 0);
  depth_prepass = make_graphics(ctx.device, depth_layout, dp_vs, dp_fs, true, false, hdr, depth, true, true,
                                VK_CULL_MODE_BACK_BIT, VK_COMPARE_OP_LESS);

  VkPipelineLayout sky_layout = make_layout(ctx.device, {heap.layout()}, 0, 0);
  sky = make_fullscreen(ctx.device, sky_layout, fs_vs, sky_fs, hdr, depth);

  VkPipelineLayout post_layout =
      make_layout(ctx.device, {heap.layout()}, sizeof(uint32_t), VK_SHADER_STAGE_FRAGMENT_BIT);
  tonemap = make_fullscreen(ctx.device, post_layout, fs_vs, tm_fs, ldr);
  fxaa = make_fullscreen(ctx.device, post_layout, fs_vs, fx_fs, ldr);

  VkPipelineLayout cull_layout = make_layout(ctx.device, {heap.layout()}, 12, VK_SHADER_STAGE_COMPUTE_BIT);
  cull = make_compute(ctx.device, cull_layout, cull_cs);

  VkPipelineLayout hiz_layout = make_layout(ctx.device, {heap.layout(), compute_image_layout_set1}, 16,
                                            VK_SHADER_STAGE_COMPUTE_BIT);
  hiz = make_compute(ctx.device, hiz_layout, hiz_cs);

  VkPipelineLayout img_layout = make_layout(ctx.device, {compute_image_layout}, 0, 0);
  brdf_lut = make_compute(ctx.device, img_layout, brdf_cs);
  gen_env = make_compute(ctx.device, img_layout, env_cs);

  VkPipelineLayout irr_layout =
      make_layout(ctx.device, {heap.layout(), compute_image_layout_set1}, 4, VK_SHADER_STAGE_COMPUTE_BIT);
  irradiance = make_compute(ctx.device, irr_layout, irr_cs);
  VkPipelineLayout pref_layout =
      make_layout(ctx.device, {heap.layout(), compute_image_layout_set1}, 8, VK_SHADER_STAGE_COMPUTE_BIT);
  prefilter = make_compute(ctx.device, pref_layout, pref_cs);

  for (VkShaderModule m : {pbr_vs, pbr_fs, sh_vs, sh_fs, dp_vs, dp_fs, fs_vs, sky_fs, tm_fs, fx_fs,
                           cull_cs, hiz_cs, brdf_cs, env_cs, irr_cs, pref_cs}) {
    vkDestroyShaderModule(ctx.device, m, nullptr);
  }
  if (pbr_rt_fs) {
    vkDestroyShaderModule(ctx.device, pbr_rt_fs, nullptr);
  }
}

void PipelineLibrary::shutdown(VkDevice device) {
  auto destroy_pipe = [&](Pipeline& p) {
    if (p.pipeline) vkDestroyPipeline(device, p.pipeline, nullptr);
    p.pipeline = VK_NULL_HANDLE;
  };
  auto destroy_layout = [&](Pipeline& p) {
    if (p.layout) vkDestroyPipelineLayout(device, p.layout, nullptr);
    p.layout = VK_NULL_HANDLE;
  };
  destroy_pipe(pbr);
  destroy_pipe(pbr_rt);
  destroy_layout(pbr);
  pbr_rt.layout = VK_NULL_HANDLE;
  destroy_pipe(shadow);
  destroy_layout(shadow);
  destroy_pipe(depth_prepass);
  destroy_layout(depth_prepass);
  destroy_pipe(sky);
  destroy_layout(sky);
  destroy_pipe(tonemap);
  destroy_pipe(fxaa);
  destroy_layout(tonemap);
  fxaa.layout = VK_NULL_HANDLE;
  destroy_pipe(cull);
  destroy_layout(cull);
  destroy_pipe(hiz);
  destroy_layout(hiz);
  destroy_pipe(brdf_lut);
  destroy_pipe(gen_env);
  destroy_layout(brdf_lut);
  gen_env.layout = VK_NULL_HANDLE;
  destroy_pipe(irradiance);
  destroy_layout(irradiance);
  destroy_pipe(prefilter);
  destroy_layout(prefilter);
  if (compute_image_layout) vkDestroyDescriptorSetLayout(device, compute_image_layout, nullptr);
  if (compute_image_layout_set1) vkDestroyDescriptorSetLayout(device, compute_image_layout_set1, nullptr);
}

}  // namespace vre
