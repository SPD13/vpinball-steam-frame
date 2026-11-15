// license:GPLv3+

#pragma once

#include "XRGraphicBackend.h"

#ifdef XR_USE_GRAPHICS_API_VULKAN

#include <vulkan/vulkan.h>
#include <algorithm>
#include <cstring>

#ifdef XR_USE_PLATFORM_ANDROID
#include <vulkan/vulkan_android.h>
#endif

#include "bx/os.h"

class LibVulkan
{
public:
   static const LibVulkan& GetInstance()
   {
      static LibVulkan lib;
      return lib;
   }

   PFN_vkCreateInstance _vkCreateInstance;
   PFN_vkDestroyInstance _vkDestroyInstance;
   PFN_vkEnumerateInstanceVersion _vkEnumerateInstanceVersion;
   PFN_vkEnumerateInstanceExtensionProperties _vkEnumerateInstanceExtensionProperties;
   PFN_vkEnumerateDeviceExtensionProperties _vkEnumerateDeviceExtensionProperties;
   PFN_vkGetPhysicalDeviceFeatures _vkGetPhysicalDeviceFeatures;
   PFN_vkGetPhysicalDeviceQueueFamilyProperties _vkGetPhysicalDeviceQueueFamilyProperties;
   PFN_vkGetInstanceProcAddr _vkGetInstanceProcAddr;
   PFN_vkCreateDevice _vkCreateDevice;
   PFN_vkDestroyDevice _vkDestroyDevice;
   PFN_vkGetDeviceQueue _vkGetDeviceQueue;
   PFN_vkDeviceWaitIdle _vkDeviceWaitIdle;

private:
   void* m_vulkan1Dll;
   ~LibVulkan()
   {
      if (m_vulkan1Dll)
         bx::dlclose(m_vulkan1Dll);
   }
   LibVulkan()
   {
#if BX_PLATFORM_WINDOWS || BX_PLATFORM_LINUX
      m_vulkan1Dll = bx::dlopen(
#if BX_PLATFORM_WINDOWS
         "vulkan-1.dll"
#elif BX_PLATFORM_ANDROID
         "libvulkan.so"
#elif BX_PLATFORM_OSX
         "libMoltenVK.dylib"
#else
         "libvulkan.so.1"
#endif // BX_PLATFORM_*
      );
      if (m_vulkan1Dll == nullptr)
         return;
      _vkCreateInstance = (PFN_vkCreateInstance)bx::dlsym(m_vulkan1Dll, "vkCreateInstance");
      _vkDestroyInstance = (PFN_vkDestroyInstance)bx::dlsym(m_vulkan1Dll, "vkDestroyInstance");
      _vkEnumerateInstanceVersion = (PFN_vkEnumerateInstanceVersion)bx::dlsym(m_vulkan1Dll, "vkEnumerateInstanceVersion");
      _vkEnumerateInstanceExtensionProperties = (PFN_vkEnumerateInstanceExtensionProperties)bx::dlsym(m_vulkan1Dll, "vkEnumerateInstanceExtensionProperties");
      _vkEnumerateDeviceExtensionProperties = (PFN_vkEnumerateDeviceExtensionProperties)bx::dlsym(m_vulkan1Dll, "vkEnumerateDeviceExtensionProperties");
      _vkGetPhysicalDeviceFeatures = (PFN_vkGetPhysicalDeviceFeatures)bx::dlsym(m_vulkan1Dll, "vkGetPhysicalDeviceFeatures");
      _vkGetPhysicalDeviceQueueFamilyProperties = (PFN_vkGetPhysicalDeviceQueueFamilyProperties)bx::dlsym(m_vulkan1Dll, "vkGetPhysicalDeviceQueueFamilyProperties");
      _vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)bx::dlsym(m_vulkan1Dll, "vkGetInstanceProcAddr");
      _vkCreateDevice = (PFN_vkCreateDevice)bx::dlsym(m_vulkan1Dll, "vkCreateDevice");
      _vkDestroyDevice = (PFN_vkDestroyDevice)bx::dlsym(m_vulkan1Dll, "vkDestroyDevice");
      _vkGetDeviceQueue = (PFN_vkGetDeviceQueue)bx::dlsym(m_vulkan1Dll, "vkGetDeviceQueue");
      _vkDeviceWaitIdle = (PFN_vkDeviceWaitIdle)bx::dlsym(m_vulkan1Dll, "vkDeviceWaitIdle");
#else
      _vkCreateInstance = &vkCreateInstance;
      _vkDestroyInstance = &vkDestroyInstance;
      _vkEnumerateInstanceVersion = &vkEnumerateInstanceVersion;
      _vkEnumerateInstanceExtensionProperties = &vkEnumerateInstanceExtensionProperties;
      _vkEnumerateDeviceExtensionProperties = &vkEnumerateDeviceExtensionProperties;
      _vkGetPhysicalDeviceFeatures = &vkGetPhysicalDeviceFeatures;
      _vkGetPhysicalDeviceQueueFamilyProperties = &vkGetPhysicalDeviceQueueFamilyProperties;
      _vkGetInstanceProcAddr = &vkGetInstanceProcAddr;
      _vkCreateDevice = &vkCreateDevice;
      _vkDestroyDevice = &vkDestroyDevice;
      _vkGetDeviceQueue = &vkGetDeviceQueue;
      _vkDeviceWaitIdle = &vkDeviceWaitIdle;
#endif
   }
};


class XRVulkanBackend final : public XRGraphicBackend
{
public:
   XRVulkanBackend(const XrInstance& xrInstance, const XrSystemId& systemID)
      : m_xrInstance(xrInstance)
      , m_systemID(systemID)
   {
      assert(m_vulkan._vkCreateDevice != nullptr);
      assert(m_xrInstance != XR_NULL_HANDLE);
      assert(m_systemID != XR_NULL_SYSTEM_ID);

      PLOGI << "Initializing Vulkan OpenXR backend (creating Vulkan instance/device for OpenXR)";
#if defined(VPX_STEAM_FRAME)
      // What Turnip's autotuner is given: main.cpp sets the algorithm, Steam's launch adds flags (preempt_optimize, docs/VR Rooms on the
      // Steam Frame.md, section 9)
      PLOGI << "Turnip autotune: TU_AUTOTUNE_ALGO=" << (getenv("TU_AUTOTUNE_ALGO") ? getenv("TU_AUTOTUNE_ALGO") : "(unset)")
            << ", TU_AUTOTUNE_FLAGS=" << (getenv("TU_AUTOTUNE_FLAGS") ? getenv("TU_AUTOTUNE_FLAGS") : "(unset)");
#endif

      XrResult result;

      // BGFX shares this instance, so enable what it uses when available: debug reporting, the extended physical device queries,
      // and on desktop the surface extensions needed to create the desktop display and ancillary window swapchains
      std::vector<const char*>& instanceExtensions = m_instanceExtensions;
      {
         uint32_t count = 0;
         m_vulkan._vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr);
         std::vector<VkExtensionProperties> available(count);
         m_vulkan._vkEnumerateInstanceExtensionProperties(nullptr, &count, available.data());
         for (const char* name : {
                 VK_EXT_DEBUG_UTILS_EXTENSION_NAME,
                 VK_EXT_DEBUG_REPORT_EXTENSION_NAME,
                 VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME,
#if !BX_PLATFORM_ANDROID
                 VK_KHR_SURFACE_EXTENSION_NAME,
#if BX_PLATFORM_WINDOWS
                 "VK_KHR_win32_surface",
#elif BX_PLATFORM_LINUX
                 "VK_KHR_xlib_surface",
                 "VK_KHR_xcb_surface",
                 "VK_KHR_wayland_surface",
#elif BX_PLATFORM_OSX
                 "VK_MVK_macos_surface",
#endif
#endif
              })
            for (const VkExtensionProperties& ext : available)
               if (strcmp(ext.extensionName, name) == 0)
                  instanceExtensions.push_back(name);
      }
      PLOGI << "Requested Vulkan instance extensions: ";
      for (auto ext : instanceExtensions)
         PLOGI << "\t" << ext;

      // Get Vulkan graphics requirements
      XrGraphicsRequirementsVulkan2KHR graphicsRequirements { XR_TYPE_GRAPHICS_REQUIREMENTS_VULKAN2_KHR };
      PFN_xrGetVulkanGraphicsRequirements2KHR xrGetVulkanGraphicsRequirements2KHR;
      xrGetInstanceProcAddr(xrInstance, "xrGetVulkanGraphicsRequirements2KHR", (PFN_xrVoidFunction*)&xrGetVulkanGraphicsRequirements2KHR);
      result = xrGetVulkanGraphicsRequirements2KHR(m_xrInstance, m_systemID, &graphicsRequirements);
      if (result != XR_SUCCESS)
      {
         PLOGE << "Failed to get Vulkan version requirement for OpenXR: " << result;
         return;
      }
      PLOGI << "Min Vulkan API version: " << XR_VERSION_MAJOR(graphicsRequirements.minApiVersionSupported) << '.' << XR_VERSION_MINOR(graphicsRequirements.minApiVersionSupported) << '.'
            << XR_VERSION_PATCH(graphicsRequirements.minApiVersionSupported);
      PLOGI << "Max Vulkan API version: " << XR_VERSION_MAJOR(graphicsRequirements.maxApiVersionSupported) << '.' << XR_VERSION_MINOR(graphicsRequirements.maxApiVersionSupported) << '.'
            << XR_VERSION_PATCH(graphicsRequirements.maxApiVersionSupported);

      // Create the Vulkan instance with the highest version the loader and the OpenXR runtime both support, as BGFX needs at least 1.1
      uint32_t loaderVersion = VK_API_VERSION_1_0;
      if (m_vulkan._vkEnumerateInstanceVersion)
         m_vulkan._vkEnumerateInstanceVersion(&loaderVersion);
      const uint32_t minVersion = VK_MAKE_API_VERSION(0, XR_VERSION_MAJOR(graphicsRequirements.minApiVersionSupported), XR_VERSION_MINOR(graphicsRequirements.minApiVersionSupported), 0);
      const uint32_t maxVersion = VK_MAKE_API_VERSION(0, XR_VERSION_MAJOR(graphicsRequirements.maxApiVersionSupported), XR_VERSION_MINOR(graphicsRequirements.maxApiVersionSupported), 0);
      const uint32_t apiVersion = std::max(minVersion, std::min(maxVersion, VK_MAKE_API_VERSION(0, VK_API_VERSION_MAJOR(loaderVersion), VK_API_VERSION_MINOR(loaderVersion), 0)));
      PLOGI << "Vulkan instance API version: " << VK_API_VERSION_MAJOR(apiVersion) << '.' << VK_API_VERSION_MINOR(apiVersion);
      VkApplicationInfo appInfo = {};
      appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
      appInfo.pApplicationName = "VPinball";
      appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
      appInfo.pEngineName = "bgfx";
      appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
      appInfo.apiVersion = apiVersion;

      VkInstanceCreateInfo instanceInfo { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
      instanceInfo.pApplicationInfo = &appInfo;
      instanceInfo.enabledExtensionCount = static_cast<uint32_t>(instanceExtensions.size());
      instanceInfo.ppEnabledExtensionNames = instanceExtensions.data();

      XrVulkanInstanceCreateInfoKHR vulkanInstanceCreateInfo { XR_TYPE_VULKAN_INSTANCE_CREATE_INFO_KHR };
      vulkanInstanceCreateInfo.systemId = m_systemID;
      vulkanInstanceCreateInfo.pfnGetInstanceProcAddr = m_vulkan._vkGetInstanceProcAddr;
      vulkanInstanceCreateInfo.createFlags = 0;
      vulkanInstanceCreateInfo.vulkanCreateInfo = &instanceInfo;

      VkResult vulkanResult;
      PFN_xrCreateVulkanInstanceKHR xrCreateVulkanInstanceKHR;
      xrGetInstanceProcAddr(xrInstance, "xrCreateVulkanInstanceKHR", (PFN_xrVoidFunction*)&xrCreateVulkanInstanceKHR);
      result = xrCreateVulkanInstanceKHR(m_xrInstance, &vulkanInstanceCreateInfo, &m_instance, &vulkanResult);
      if (result != XR_SUCCESS)
      {
         PLOGE << "Failed to create Vulkan instance for OpenXR: " << result;
         return;
      }

      // Get Vulkan physical device
      XrVulkanGraphicsDeviceGetInfoKHR deviceGetInfo { XR_TYPE_VULKAN_GRAPHICS_DEVICE_GET_INFO_KHR };
      deviceGetInfo.systemId = m_systemID;
      deviceGetInfo.vulkanInstance = m_instance;

      PFN_xrGetVulkanGraphicsDevice2KHR xrGetVulkanGraphicsDevice2KHR;
      xrGetInstanceProcAddr(xrInstance, "xrGetVulkanGraphicsDevice2KHR", (PFN_xrVoidFunction*)&xrGetVulkanGraphicsDevice2KHR);
      xrGetVulkanGraphicsDevice2KHR(m_xrInstance, &deviceGetInfo, &m_physicalDevice);

      // Create Vulkan device
      uint32_t queueFamilyCount = 0;
      m_vulkan._vkGetPhysicalDeviceQueueFamilyProperties(m_physicalDevice, &queueFamilyCount, nullptr);
      std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
      m_vulkan._vkGetPhysicalDeviceQueueFamilyProperties(m_physicalDevice, &queueFamilyCount, queueFamilies.data());

      m_queueFamilyIndex = UINT32_MAX;
      constexpr VkQueueFlags requiredQueueFlags = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
      for (uint32_t i = 0; i < queueFamilyCount; i++)
      {
         if ((queueFamilies[i].queueFlags & requiredQueueFlags) == requiredQueueFlags)
         {
            m_queueFamilyIndex = i;
            break;
         }
      }
      if (m_queueFamilyIndex == UINT32_MAX)
      {
         PLOGE << "No Vulkan queue family supports both graphics and compute";
         return;
      }

      float queuePriorities[1] = { 0.0f };
      VkDeviceQueueCreateInfo dcqi;
      dcqi.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
      dcqi.pNext = NULL;
      dcqi.flags = 0;
      dcqi.queueFamilyIndex = m_queueFamilyIndex;
      dcqi.queueCount = 1;
      dcqi.pQueuePriorities = queuePriorities;

      VkPhysicalDeviceFeatures availableFeatures {};
      m_vulkan._vkGetPhysicalDeviceFeatures(m_physicalDevice, &availableFeatures);

      VkPhysicalDeviceFeatures deviceFeatures {};
      if (availableFeatures.samplerAnisotropy)
         deviceFeatures.samplerAnisotropy = VK_TRUE;
      if (availableFeatures.textureCompressionETC2)
         deviceFeatures.textureCompressionETC2 = VK_TRUE;
      if (availableFeatures.textureCompressionASTC_LDR)
         deviceFeatures.textureCompressionASTC_LDR = VK_TRUE;
      if (availableFeatures.fillModeNonSolid)
         deviceFeatures.fillModeNonSolid = VK_TRUE;
      if (availableFeatures.independentBlend)
         deviceFeatures.independentBlend = VK_TRUE;
      if (availableFeatures.depthClamp)
         deviceFeatures.depthClamp = VK_TRUE;
      if (availableFeatures.depthBiasClamp)
         deviceFeatures.depthBiasClamp = VK_TRUE;

      // Only the extensions listed here are usable by BGFX on this device (it can not know what was enabled otherwise)
      std::vector<const char*>& deviceExtensions = m_deviceExtensions;
      deviceExtensions.push_back(VK_KHR_MAINTENANCE1_EXTENSION_NAME);
      deviceExtensions.push_back(VK_EXT_SHADER_VIEWPORT_INDEX_LAYER_EXTENSION_NAME);
#if !BX_PLATFORM_ANDROID
      deviceExtensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME); // Desktop display and ancillary window swapchains
#endif
      {
         uint32_t count = 0;
         m_vulkan._vkEnumerateDeviceExtensionProperties(m_physicalDevice, nullptr, &count, nullptr);
         std::vector<VkExtensionProperties> available(count);
         m_vulkan._vkEnumerateDeviceExtensionProperties(m_physicalDevice, nullptr, &count, available.data());
         for (const char* name : { VK_EXT_MEMORY_BUDGET_EXTENSION_NAME })
            for (const VkExtensionProperties& ext : available)
               if (strcmp(ext.extensionName, name) == 0)
                  deviceExtensions.push_back(name);
      }

      // Foveated rendering: fragment density maps (and one map layer per eye on a layered frame buffer) when the driver has them and bgfx can attach them
      VkPhysicalDeviceFragmentDensityMapFeaturesEXT fdmFeatures { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_FEATURES_EXT };
      VkPhysicalDeviceFragmentDensityMapLayeredFeaturesVALVE fdmLayeredFeatures { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_LAYERED_FEATURES_VALVE };
      VkPhysicalDeviceFragmentDensityMapOffsetFeaturesEXT fdmOffsetFeatures { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_OFFSET_FEATURES_EXT };
      VkPhysicalDeviceFragmentShadingRateFeaturesKHR fsrFeatures { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR };
      void* deviceInfoNext = nullptr;
      #ifdef BGFX_TEXTURE_FRAGMENT_DENSITY_MAP
      {
         const PFN_vkEnumerateDeviceExtensionProperties enumerateDeviceExtensions = m_vulkan._vkEnumerateDeviceExtensionProperties;
         uint32_t count = 0;
         if (enumerateDeviceExtensions && enumerateDeviceExtensions(m_physicalDevice, nullptr, &count, nullptr) == VK_SUCCESS && count > 0)
         {
            std::vector<VkExtensionProperties> available(count);
            enumerateDeviceExtensions(m_physicalDevice, nullptr, &count, available.data());
            const auto has = [&](const char* name) { return std::any_of(available.begin(), available.end(), [name](const VkExtensionProperties& p) { return strcmp(p.extensionName, name) == 0; }); };
            const auto enable = [&](const char* name)
            {
               if (std::none_of(deviceExtensions.begin(), deviceExtensions.end(), [name](const char* e) { return strcmp(e, name) == 0; }))
                  deviceExtensions.push_back(name);
            };
            #ifdef BGFX_TEXTURE_FRAGMENT_SHADING_RATE
            // Fragment shading rate attachments: the other way to foveate, which Turnip applies in its direct render path too (density maps
            // force the tiled one). Needs the pipeline rate feature for the combiner that lets the attachment's rate win.
            if (has(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME) && has(VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME))
            {
               const PFN_vkGetPhysicalDeviceFeatures2 getFeatures2 = (PFN_vkGetPhysicalDeviceFeatures2)m_vulkan._vkGetInstanceProcAddr(m_instance, "vkGetPhysicalDeviceFeatures2");
               const PFN_vkGetPhysicalDeviceProperties2 getProperties2 = (PFN_vkGetPhysicalDeviceProperties2)m_vulkan._vkGetInstanceProcAddr(m_instance, "vkGetPhysicalDeviceProperties2");
               if (getFeatures2 && getProperties2)
               {
                  VkPhysicalDeviceFragmentShadingRateFeaturesKHR fsrAvailable { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR };
                  VkPhysicalDeviceFeatures2 features2 { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &fsrAvailable };
                  getFeatures2(m_physicalDevice, &features2);
                  VkPhysicalDeviceFragmentShadingRatePropertiesKHR fsrProperties { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_PROPERTIES_KHR };
                  VkPhysicalDeviceProperties2 properties2 { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &fsrProperties };
                  getProperties2(m_physicalDevice, &properties2);
                  if (fsrAvailable.pipelineFragmentShadingRate && fsrAvailable.attachmentFragmentShadingRate && fsrProperties.minFragmentShadingRateAttachmentTexelSize.width > 0)
                  {
                     m_fsrSupported = true;
                     m_fsrTexelSize = fsrProperties.minFragmentShadingRateAttachmentTexelSize.width;
                     m_fsrMaxFragmentSize = fsrProperties.maxFragmentSize.width;
                     enable(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME);
                     enable(VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME);
                     fsrFeatures.pipelineFragmentShadingRate = VK_TRUE;
                     fsrFeatures.attachmentFragmentShadingRate = VK_TRUE;
                     fsrFeatures.primitiveFragmentShadingRate = fsrAvailable.primitiveFragmentShadingRate;
                     fsrFeatures.pNext = deviceInfoNext;
                     deviceInfoNext = &fsrFeatures;
                  }
               }
            }
            PLOGI << "Fragment shading rate attachments: " << (m_fsrSupported ? "supported, texel " + std::to_string(m_fsrTexelSize) + ", fragments up to " + std::to_string(m_fsrMaxFragmentSize) + 'x' + std::to_string(m_fsrMaxFragmentSize) : "not supported by the driver");
            #endif
            if (has(VK_EXT_FRAGMENT_DENSITY_MAP_EXTENSION_NAME))
            {
               m_fdmSupported = true;
               enable(VK_EXT_FRAGMENT_DENSITY_MAP_EXTENSION_NAME);
               fdmFeatures.fragmentDensityMap = VK_TRUE;
               fdmFeatures.pNext = deviceInfoNext;
               deviceInfoNext = &fdmFeatures;
               if (has(VK_VALVE_FRAGMENT_DENSITY_MAP_LAYERED_EXTENSION_NAME))
               {
                  m_fdmLayeredSupported = true;
                  enable(VK_VALVE_FRAGMENT_DENSITY_MAP_LAYERED_EXTENSION_NAME);
                  fdmLayeredFeatures.fragmentDensityMapLayered = VK_TRUE;
                  fdmLayeredFeatures.pNext = deviceInfoNext;
                  deviceInfoNext = &fdmLayeredFeatures;
               }
               // Offsets move the map's high density area to where the eyes look, at the end of each render pass (vkCmdEndRenderPass2)
               if (has(VK_EXT_FRAGMENT_DENSITY_MAP_OFFSET_EXTENSION_NAME) && has(VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME))
               {
                  m_fdmOffsetSupported = true;
                  enable(VK_EXT_FRAGMENT_DENSITY_MAP_OFFSET_EXTENSION_NAME);
                  enable(VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME);
                  fdmOffsetFeatures.fragmentDensityMapOffset = VK_TRUE;
                  fdmOffsetFeatures.pNext = deviceInfoNext;
                  deviceInfoNext = &fdmOffsetFeatures;
               }
            }
         }
         PLOGI << "Fragment density maps: " << (m_fdmSupported ? "supported" : "not supported by the driver") << (m_fdmLayeredSupported ? ", one layer per eye" : "")
               << (m_fdmOffsetSupported ? ", with offsets" : "");
      }
      #endif

      PLOGI << "Requested device extensions: ";
      for (auto ext : deviceExtensions)
         PLOGI << "\t" << ext;

      VkDeviceCreateInfo deviceInfo { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO };
      deviceInfo.pNext = deviceInfoNext;
      deviceInfo.queueCreateInfoCount = 1;
      deviceInfo.pQueueCreateInfos = &dcqi;
      deviceInfo.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size());
      deviceInfo.ppEnabledExtensionNames = deviceExtensions.data();
      deviceInfo.pEnabledFeatures = &deviceFeatures;

      XrVulkanDeviceCreateInfoKHR deviceCreateInfo { XR_TYPE_VULKAN_DEVICE_CREATE_INFO_KHR };
      deviceCreateInfo.systemId = m_systemID;
      deviceCreateInfo.pfnGetInstanceProcAddr = m_vulkan._vkGetInstanceProcAddr;
      deviceCreateInfo.vulkanPhysicalDevice = m_physicalDevice;
      deviceCreateInfo.createFlags = 0;
      deviceCreateInfo.vulkanCreateInfo = &deviceInfo;

      PFN_xrCreateVulkanDeviceKHR xrCreateVulkanDeviceKHR;
      xrGetInstanceProcAddr(xrInstance, "xrCreateVulkanDeviceKHR", (PFN_xrVoidFunction*)&xrCreateVulkanDeviceKHR);
      result = xrCreateVulkanDeviceKHR(m_xrInstance, &deviceCreateInfo, &m_device, &vulkanResult);
      if (result != XR_SUCCESS || vulkanResult != VK_SUCCESS)
      {
         PLOGE << "Failed to create Vulkan device: " << result << ", " << vulkanResult;
         return;
      }

      m_graphicsBinding = { XR_TYPE_GRAPHICS_BINDING_VULKAN_KHR };
      m_graphicsBinding.instance = m_instance;
      m_graphicsBinding.physicalDevice = m_physicalDevice;
      m_graphicsBinding.device = m_device;
      m_graphicsBinding.queueFamilyIndex = m_queueFamilyIndex;
      m_graphicsBinding.queueIndex = 0;

      m_externalDevice.instance = (void*)m_instance;
      m_externalDevice.physicalDevice = (void*)m_physicalDevice;
      m_externalDevice.queueFamilyIndex = m_queueFamilyIndex;
      m_externalDevice.instanceExtensions = m_instanceExtensions.data();
      m_externalDevice.numInstanceExtensions = static_cast<uint32_t>(m_instanceExtensions.size());
      m_externalDevice.deviceExtensions = m_deviceExtensions.data();
      m_externalDevice.numDeviceExtensions = static_cast<uint32_t>(m_deviceExtensions.size());
   }

   ~XRVulkanBackend() override
   {
      if (m_device != VK_NULL_HANDLE)
      {
         m_vulkan._vkDeviceWaitIdle(m_device);
         m_vulkan._vkDestroyDevice(m_device, nullptr);
      }
      if (m_instance != VK_NULL_HANDLE)
      {
         m_vulkan._vkDestroyInstance(m_instance, nullptr);
      }
   }

   void* GetGraphicContext() const override { return (void*)m_device; }

   // Instance, physical device, queue family and enabled extensions shared with BGFX (bgfx::PlatformData::queue), so that it
   // can create the desktop swapchains on the same instance and only rely on the extensions enabled here
   void* GetGraphicPlatformQueue() override { return &m_externalDevice; }

   bgfx::RendererType::Enum GetRendererType() const override { return bgfx::RendererType::Vulkan; }

   void* GetGraphicsBinding() override { return &m_graphicsBinding; }

   void CreateImageViews(VRDevice::SwapchainInfo& swapchain) override
   {
      uint64_t flags = BGFX_TEXTURE_RT;
      swapchain.format = bgfx::TextureFormat::Enum::Count;
      switch (swapchain.backendFormat)
      {
      case VK_FORMAT_R8G8B8A8_UNORM: swapchain.format = bgfx::TextureFormat::RGBA8; break;
      case VK_FORMAT_R8G8B8A8_SRGB:
         swapchain.format = bgfx::TextureFormat::RGBA8;
         flags |= BGFX_TEXTURE_SRGB;
         break;
      case VK_FORMAT_D32_SFLOAT:
         swapchain.format = bgfx::TextureFormat::D32F;
         flags |= BGFX_TEXTURE_BLIT_DST;
         break;
      case VK_FORMAT_D24_UNORM_S8_UINT:
         swapchain.format = bgfx::TextureFormat::D24S8;
         flags |= BGFX_TEXTURE_BLIT_DST;
         break;
      case VK_FORMAT_D16_UNORM:
         swapchain.format = bgfx::TextureFormat::D16;
         flags |= BGFX_TEXTURE_BLIT_DST;
         break;
      default: PLOGE << "ERROR: Unsupported Vulkan swapchain format: " << swapchain.backendFormat; return;
      }
      flags |= BGFX_TEXTURE_RT_WRITE_ONLY;
      for (size_t i = 0; i < m_swapchainImages[swapchain.swapchain].size(); ++i)
      {
         const bgfx::TextureHandle handle = bgfx::createTexture2D(static_cast<uint16_t>(swapchain.width), static_cast<uint16_t>(swapchain.height), false,
            static_cast<uint16_t>(swapchain.arraySize), swapchain.format, flags, nullptr, reinterpret_cast<uintptr_t>(GetSwapchainImage(swapchain.swapchain, (uint32_t)i)));
         swapchain.imageViews.push_back(handle);
      }
   }

   XrSwapchainImageBaseHeader* AllocateSwapchainImageData(XrSwapchain swapchain, VRDevice::SwapchainType type, uint32_t count) override
   {
      m_swapchainImages[swapchain].resize(count, { XR_TYPE_SWAPCHAIN_IMAGE_VULKAN_KHR });
      if (m_requestFoveationImages && type == VRDevice::SwapchainType::COLOR)
      {
         // The runtime fills in its fragment density map for each image (XR_FB_foveation_vulkan)
         auto& foveationImages = m_swapchainFoveationImages[swapchain];
         foveationImages.resize(count, { XR_TYPE_SWAPCHAIN_IMAGE_FOVEATION_VULKAN_FB });
         for (uint32_t i = 0; i < count; i++)
            m_swapchainImages[swapchain][i].next = &foveationImages[i];
      }
      return reinterpret_cast<XrSwapchainImageBaseHeader*>(m_swapchainImages[swapchain].data());
   }

   void FreeSwapchainImageData(XrSwapchain swapchain) override
   {
      m_swapchainImages[swapchain].clear();
      m_swapchainImages.erase(swapchain);
      m_swapchainFoveationImages.erase(swapchain);
   }

   void RequestFoveationImages(bool request) override { m_requestFoveationImages = request && m_fdmSupported; }
   bool IsFragmentDensityMapSupported() const override { return m_fdmSupported; }
   bool IsFragmentDensityMapOffsetSupported() const override { return m_fdmOffsetSupported; }
   bool IsFragmentShadingRateSupported() const override { return m_fsrSupported; }
   uint32_t GetFragmentShadingRateTexelSize() const override { return m_fsrTexelSize; }
   uint32_t GetFragmentShadingRateMaxFragmentSize() const override { return m_fsrMaxFragmentSize; }

   // Wrap the runtime's density map images as textures (external images: bgfx neither allocates nor transitions them), so the scene render target can attach them
   bool CreateFoveationTextures(VRDevice::SwapchainInfo& swapchain) override
   {
      #ifdef BGFX_TEXTURE_FRAGMENT_DENSITY_MAP
      const auto it = m_swapchainFoveationImages.find(swapchain.swapchain);
      if (!m_fdmSupported || it == m_swapchainFoveationImages.end())
         return false;
      swapchain.foveationTextures.clear();
      std::map<VkImage, bgfx::TextureHandle> created; // The runtime may hand the same map for several images
      for (const XrSwapchainImageFoveationVulkanFB& foveation : it->second)
      {
         bgfx::TextureHandle handle = BGFX_INVALID_HANDLE;
         if (foveation.image != VK_NULL_HANDLE && foveation.width > 0 && foveation.height > 0)
         {
            const auto known = created.find(foveation.image);
            if (known != created.end())
               handle = known->second;
            else
            {
               handle = bgfx::createTexture2D(static_cast<uint16_t>(foveation.width), static_cast<uint16_t>(foveation.height), false, static_cast<uint16_t>(swapchain.arraySize),
                  bgfx::TextureFormat::RG8, BGFX_TEXTURE_FRAGMENT_DENSITY_MAP, nullptr, reinterpret_cast<uintptr_t>(foveation.image));
               created[foveation.image] = handle;
               swapchain.foveationWidth = foveation.width;
               swapchain.foveationHeight = foveation.height;
            }
         }
         swapchain.foveationTextures.push_back(handle);
      }
      return !created.empty();
      #else
      return false;
      #endif
   }

   void* GetSwapchainImage(XrSwapchain swapchain, uint32_t index) override { return (void*)(uintptr_t)m_swapchainImages[swapchain][index].image; }

   const std::vector<int64_t> GetSupportedColorSwapchainFormats() override { return { VK_FORMAT_R8G8B8A8_SRGB, VK_FORMAT_R8G8B8A8_UNORM }; }

   const std::vector<int64_t> GetSupportedDepthSwapchainFormats() override { return { VK_FORMAT_D32_SFLOAT, VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D16_UNORM }; }
   bool IsSRGBColorSwapchainFormat(int64_t format) const override { return format == VK_FORMAT_R8G8B8A8_SRGB; }

private:
   const LibVulkan& m_vulkan = LibVulkan::GetInstance();
   XrInstance m_xrInstance;
   XrSystemId m_systemID;
   VkInstance m_instance = VK_NULL_HANDLE;
   VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
   std::vector<const char*> m_instanceExtensions;
   std::vector<const char*> m_deviceExtensions;
   bgfx::VulkanExternalDevice m_externalDevice;
   VkDevice m_device = VK_NULL_HANDLE;
   uint32_t m_queueFamilyIndex = 0;
   XrGraphicsBindingVulkanKHR m_graphicsBinding {};
   std::map<XrSwapchain, std::vector<XrSwapchainImageVulkanKHR>> m_swapchainImages;
   std::map<XrSwapchain, std::vector<XrSwapchainImageFoveationVulkanFB>> m_swapchainFoveationImages;
   bool m_fdmSupported = false;
   bool m_fdmLayeredSupported = false;
   bool m_fdmOffsetSupported = false;
   bool m_fsrSupported = false;
   uint32_t m_fsrTexelSize = 0;
   uint32_t m_fsrMaxFragmentSize = 1;
   bool m_requestFoveationImages = false;
};

#endif
