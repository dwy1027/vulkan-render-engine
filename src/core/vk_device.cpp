#include "core/vk_device.hpp"

#include "core/log.hpp"
#include "core/vk_check.hpp"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace vre {
namespace {

bool has_layer(const char* name) {
  uint32_t count = 0;
  vkEnumerateInstanceLayerProperties(&count, nullptr);
  std::vector<VkLayerProperties> layers(count);
  vkEnumerateInstanceLayerProperties(&count, layers.data());
  for (const auto& l : layers) {
    if (std::strcmp(l.layerName, name) == 0) {
      return true;
    }
  }
  return false;
}

bool has_instance_ext(const char* name) {
  uint32_t count = 0;
  vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr);
  std::vector<VkExtensionProperties> exts(count);
  vkEnumerateInstanceExtensionProperties(nullptr, &count, exts.data());
  for (const auto& e : exts) {
    if (std::strcmp(e.extensionName, name) == 0) {
      return true;
    }
  }
  return false;
}

bool has_device_ext(VkPhysicalDevice phys, const char* name) {
  uint32_t count = 0;
  vkEnumerateDeviceExtensionProperties(phys, nullptr, &count, nullptr);
  std::vector<VkExtensionProperties> exts(count);
  vkEnumerateDeviceExtensionProperties(phys, nullptr, &count, exts.data());
  for (const auto& e : exts) {
    if (std::strcmp(e.extensionName, name) == 0) {
      return true;
    }
  }
  return false;
}

VKAPI_ATTR VkBool32 VKAPI_CALL debug_cb(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                        VkDebugUtilsMessageTypeFlagsEXT,
                                        const VkDebugUtilsMessengerCallbackDataEXT* data,
                                        void* user) {
  auto* ctx = static_cast<VkDeviceContext*>(user);
  if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
    ctx->validation_errors++;
    log_error("validation: %s", data->pMessage);
  } else if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
    ctx->validation_warnings++;
    log_warn("validation: %s", data->pMessage);
  }
  return VK_FALSE;
}

int score_device(VkPhysicalDevice phys, VkSurfaceKHR surface, bool prefer_discrete) {
  VkPhysicalDeviceProperties props{};
  vkGetPhysicalDeviceProperties(phys, &props);
  if (props.apiVersion < VK_API_VERSION_1_3) {
    return -1;
  }
  uint32_t qcount = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(phys, &qcount, nullptr);
  std::vector<VkQueueFamilyProperties> qprops(qcount);
  vkGetPhysicalDeviceQueueFamilyProperties(phys, &qcount, qprops.data());
  bool graphics = false;
  for (uint32_t i = 0; i < qcount; ++i) {
    if (qprops[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
      if (surface) {
        VkBool32 present = VK_FALSE;
        vkGetPhysicalDeviceSurfaceSupportKHR(phys, i, surface, &present);
        if (!present) {
          continue;
        }
      }
      graphics = true;
    }
  }
  if (!graphics) {
    return -1;
  }
  int score = 1;
  if (prefer_discrete && props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
    score += 1000;
  }
  if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
    score += 100;
  }
  if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) {
    score += 10;
  }
  return score;
}

}  // namespace

void VkDeviceContext::create_instance(bool enable_validation, bool headless, GLFWwindow* window) {
  VK_CHECK(volkInitialize());

  validation_enabled = enable_validation && has_layer("VK_LAYER_KHRONOS_validation");
  if (enable_validation && !validation_enabled) {
    log_warn("validation requested but VK_LAYER_KHRONOS_validation is not available");
  }

  VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
  app.pApplicationName = "vulkan-render-engine";
  app.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
  app.pEngineName = "vre";
  app.engineVersion = VK_MAKE_VERSION(0, 1, 0);
  app.apiVersion = VK_API_VERSION_1_3;

  std::vector<const char*> exts;
  if (!headless && window) {
    uint32_t n = 0;
    const char** glfw_exts = glfwGetRequiredInstanceExtensions(&n);
    for (uint32_t i = 0; i < n; ++i) {
      exts.push_back(glfw_exts[i]);
    }
  } else if (has_instance_ext(VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME)) {
    // Headless path renders offscreen; surface is optional.
  }
  if (validation_enabled && has_instance_ext(VK_EXT_DEBUG_UTILS_EXTENSION_NAME)) {
    exts.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
  }

  std::vector<const char*> layers;
  if (validation_enabled) {
    layers.push_back("VK_LAYER_KHRONOS_validation");
  }

  VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
  ci.pApplicationInfo = &app;
  ci.enabledExtensionCount = uint32_t(exts.size());
  ci.ppEnabledExtensionNames = exts.empty() ? nullptr : exts.data();
  ci.enabledLayerCount = uint32_t(layers.size());
  ci.ppEnabledLayerNames = layers.empty() ? nullptr : layers.data();
  VK_CHECK(vkCreateInstance(&ci, nullptr, &instance));
  volkLoadInstance(instance);

  if (validation_enabled && vkCreateDebugUtilsMessengerEXT) {
    VkDebugUtilsMessengerCreateInfoEXT dci{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
    dci.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                          VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    dci.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                      VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                      VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    dci.pfnUserCallback = debug_cb;
    dci.pUserData = this;
    VK_CHECK(vkCreateDebugUtilsMessengerEXT(instance, &dci, nullptr, &debug));
  }
}

void VkDeviceContext::create_surface(GLFWwindow* window) {
  VK_CHECK(glfwCreateWindowSurface(instance, window, nullptr, &surface));
}

void VkDeviceContext::pick_device(bool prefer_discrete) {
  uint32_t count = 0;
  vkEnumeratePhysicalDevices(instance, &count, nullptr);
  if (count == 0) {
    throw std::runtime_error("no Vulkan physical devices");
  }
  std::vector<VkPhysicalDevice> devices(count);
  vkEnumeratePhysicalDevices(instance, &count, devices.data());
  int best = -1;
  for (auto d : devices) {
    int s = score_device(d, surface, prefer_discrete);
    if (s > best) {
      best = s;
      physical = d;
    }
  }
  if (best < 0 || physical == VK_NULL_HANDLE) {
    throw std::runtime_error("no suitable Vulkan 1.3 device");
  }

  VkPhysicalDeviceProperties props{};
  vkGetPhysicalDeviceProperties(physical, &props);
  caps.device_name = props.deviceName;
  caps.api_version = props.apiVersion;
  caps.device_type = props.deviceType;
  caps.timestamp_period = props.limits.timestampPeriod;
  caps.max_sampled_images = props.limits.maxPerStageDescriptorSampledImages;

  VkPhysicalDeviceDriverProperties drv{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
  VkPhysicalDeviceProperties2 props2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
  props2.pNext = &drv;
  vkGetPhysicalDeviceProperties2(physical, &props2);
  caps.driver_name = drv.driverName;

  uint32_t qcount = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(physical, &qcount, nullptr);
  std::vector<VkQueueFamilyProperties> qprops(qcount);
  vkGetPhysicalDeviceQueueFamilyProperties(physical, &qcount, qprops.data());
  graphics_family = present_family = UINT32_MAX;
  for (uint32_t i = 0; i < qcount; ++i) {
    if (qprops[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
      graphics_family = i;
      if (!surface) {
        present_family = i;
        break;
      }
      VkBool32 present = VK_FALSE;
      vkGetPhysicalDeviceSurfaceSupportKHR(physical, i, surface, &present);
      if (present) {
        present_family = i;
        break;
      }
    }
  }
  if (graphics_family == UINT32_MAX) {
    throw std::runtime_error("no graphics queue");
  }
  if (present_family == UINT32_MAX) {
    present_family = graphics_family;
  }
  log_info("device: %s (%s) api %u.%u.%u", caps.device_name.c_str(), caps.driver_name.c_str(),
           VK_API_VERSION_MAJOR(caps.api_version), VK_API_VERSION_MINOR(caps.api_version),
           VK_API_VERSION_PATCH(caps.api_version));
}

void VkDeviceContext::create_device(bool enable_ray_query) {
  VkPhysicalDeviceFeatures feats{};
  vkGetPhysicalDeviceFeatures(physical, &feats);

  VkPhysicalDeviceVulkan12Features f12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
  VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
  f12.pNext = &f13;
  VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
  f2.pNext = &f12;
  vkGetPhysicalDeviceFeatures2(physical, &f2);

  caps.dynamic_rendering = f13.dynamicRendering;
  caps.synchronization2 = f13.synchronization2;
  caps.descriptor_indexing = f12.runtimeDescriptorArray && f12.shaderSampledImageArrayNonUniformIndexing &&
                             f12.descriptorBindingPartiallyBound;
  caps.draw_indirect_count = true;
  caps.multi_draw_indirect = feats.multiDrawIndirect;
  caps.buffer_device_address = f12.bufferDeviceAddress;
  caps.sampler_anisotropy = feats.samplerAnisotropy;
  caps.fill_mode_non_solid = feats.fillModeNonSolid;
  caps.timeline_semaphore = f12.timelineSemaphore;
  caps.host_query_reset = f12.hostQueryReset;
  caps.acceleration_structure = has_device_ext(physical, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
  caps.ray_query = has_device_ext(physical, VK_KHR_RAY_QUERY_EXTENSION_NAME) && caps.acceleration_structure &&
                   caps.buffer_device_address;

  if (!caps.dynamic_rendering || !caps.synchronization2) {
    throw std::runtime_error("device lacks Vulkan 1.3 dynamic rendering / synchronization2");
  }
  if (!caps.descriptor_indexing) {
    throw std::runtime_error("device lacks descriptor indexing");
  }

  float prio = 1.0f;
  VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
  qci.queueFamilyIndex = graphics_family;
  qci.queueCount = 1;
  qci.pQueuePriorities = &prio;

  std::vector<const char*> exts;
  if (surface) {
    exts.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
  }

  bool want_rt = enable_ray_query && caps.ray_query;
  VkPhysicalDeviceAccelerationStructureFeaturesKHR as_feat{
      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR};
  VkPhysicalDeviceRayQueryFeaturesKHR rq_feat{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR};
  if (want_rt) {
    exts.push_back(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
    exts.push_back(VK_KHR_RAY_QUERY_EXTENSION_NAME);
    exts.push_back(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
    as_feat.accelerationStructure = VK_TRUE;
    rq_feat.rayQuery = VK_TRUE;
    rq_feat.pNext = &as_feat;
  }

  VkPhysicalDeviceVulkan13Features e13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
  e13.dynamicRendering = VK_TRUE;
  e13.synchronization2 = VK_TRUE;
  e13.maintenance4 = f13.maintenance4;

  VkPhysicalDeviceVulkan12Features e12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
  e12.pNext = &e13;
  e12.runtimeDescriptorArray = VK_TRUE;
  e12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
  e12.descriptorBindingPartiallyBound = VK_TRUE;
  e12.descriptorBindingVariableDescriptorCount = f12.descriptorBindingVariableDescriptorCount;
  e12.descriptorBindingSampledImageUpdateAfterBind = f12.descriptorBindingSampledImageUpdateAfterBind;
  e12.descriptorBindingStorageBufferUpdateAfterBind = f12.descriptorBindingStorageBufferUpdateAfterBind;
  e12.descriptorBindingUpdateUnusedWhilePending = f12.descriptorBindingUpdateUnusedWhilePending;
  e12.timelineSemaphore = f12.timelineSemaphore;
  e12.bufferDeviceAddress = caps.buffer_device_address ? VK_TRUE : VK_FALSE;
  e12.hostQueryReset = f12.hostQueryReset;
  e12.drawIndirectCount = VK_TRUE;
  e12.scalarBlockLayout = f12.scalarBlockLayout;
  if (want_rt) {
    e12.pNext = &rq_feat;
    rq_feat.pNext = &as_feat;
    e13.pNext = nullptr;
    // chain: f2 -> e12 -> e13, and rq/as attached via e12.pNext after e13? Keep it simple:
    e12.pNext = &e13;
    e13.pNext = &rq_feat;
  }

  VkPhysicalDeviceFeatures enabled{};
  enabled.samplerAnisotropy = feats.samplerAnisotropy;
  enabled.multiDrawIndirect = feats.multiDrawIndirect;
  enabled.fillModeNonSolid = feats.fillModeNonSolid;
  enabled.shaderInt64 = feats.shaderInt64;
  enabled.independentBlend = feats.independentBlend;
  enabled.fragmentStoresAndAtomics = feats.fragmentStoresAndAtomics;
  enabled.vertexPipelineStoresAndAtomics = feats.vertexPipelineStoresAndAtomics;

  VkPhysicalDeviceFeatures2 ef2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
  ef2.features = enabled;
  ef2.pNext = &e12;

  VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
  dci.pNext = &ef2;
  dci.queueCreateInfoCount = 1;
  dci.pQueueCreateInfos = &qci;
  dci.enabledExtensionCount = uint32_t(exts.size());
  dci.ppEnabledExtensionNames = exts.empty() ? nullptr : exts.data();
  VK_CHECK(vkCreateDevice(physical, &dci, nullptr, &device));
  volkLoadDevice(device);
  vkGetDeviceQueue(device, graphics_family, 0, &graphics_queue);
  present_queue = graphics_queue;

  caps.ray_query = want_rt;
  log_info("ray query: %s", caps.ray_query ? "enabled" : "disabled");
}

uint32_t VkDeviceContext::find_memory_type(uint32_t bits, VkMemoryPropertyFlags flags) const {
  VkPhysicalDeviceMemoryProperties mem{};
  vkGetPhysicalDeviceMemoryProperties(physical, &mem);
  for (uint32_t i = 0; i < mem.memoryTypeCount; ++i) {
    if ((bits & (1u << i)) && (mem.memoryTypes[i].propertyFlags & flags) == flags) {
      return i;
    }
  }
  throw std::runtime_error("no matching memory type");
}

VkFormat VkDeviceContext::find_depth_format() const {
  VkFormat candidates[] = {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT};
  for (VkFormat f : candidates) {
    VkFormatProperties p{};
    vkGetPhysicalDeviceFormatProperties(physical, f, &p);
    if (p.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
      return f;
    }
  }
  return VK_FORMAT_D32_SFLOAT;
}

void VkDeviceContext::destroy() {
  if (device) {
    vkDeviceWaitIdle(device);
    vkDestroyDevice(device, nullptr);
    device = VK_NULL_HANDLE;
  }
  if (surface) {
    vkDestroySurfaceKHR(instance, surface, nullptr);
    surface = VK_NULL_HANDLE;
  }
  if (debug && vkDestroyDebugUtilsMessengerEXT) {
    vkDestroyDebugUtilsMessengerEXT(instance, debug, nullptr);
    debug = VK_NULL_HANDLE;
  }
  if (instance) {
    vkDestroyInstance(instance, nullptr);
    instance = VK_NULL_HANDLE;
  }
}

}  // namespace vre
