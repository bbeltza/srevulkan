#include "vkinternal.h"
#include <SDL_vulkan.h>

#include <assert.h>

#include <Base/Log.h>
#include <utils/mem.h>

extern const char __game_title[];

static void vk_instanceclose(PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr, VkInstance vkinstance) {
    SREVK_INST_LOADPROC(vkinstance, vkDestroyInstance);
    PvkDestroyInstance(vkinstance, NULL);
}

static void vk_destructor(void* _inst);
static void vk_loadprocs(srevk_Instance* inst);

static const struct sre_RenderVFT srevk_vftbl = {
    vk_destructor,
    srevk_draw1,
    srevk_draw2,
    srevk_begin,
    srevk_end,
    srevk_resize_window,
    srevk_set_vsync,
    srevk_set_texturestate,
    srevk_set_blendstate,
    srevk_set_camerastate,
    srevk_set_viewportstate,
    srevk_set_scissorstate,
    srevk_texture_setup,
    srevk_texture_update,
    srevk_texture_destroy
};

#define SREVK_CALLMAIN(x) SREVK_CALLEX(x, return SRE_RENDERSTATUS_FAILED)

static int srevk_main(const struct sre_RenderVFT** vft, void* _inst, SDL_Window* window)
{
    if (!(SDL_GetWindowFlags(window) & SDL_WINDOW_VULKAN)) {
        sre_log(SRE_LOG_WARN "Vulkan is not supported in the current window. Please, enable SDL_WINDOW_VULKAN in your SDL window flags (with SRE_HINT_SDL_WINDOWFLAGS)");
        return SRE_RENDERSTATUS_UNSUPPORTED;
    }

    srevk_Instance* inst = _inst;
    SDL_zero(*inst);

    SREVK_INITINSTPROCADDR((PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr());

    VkResult vr;
    {
        SREVK_INST_LOADPROC(NULL, vkEnumerateInstanceVersion);
        if (!PvkEnumerateInstanceVersion) { // No vkEnumerateInstanceVersion found, this is a 1.0 vulkan implementation
            inst->apiversion = VK_API_VERSION_1_0;
        }
        else {
            SREVK_CALLV(PvkEnumerateInstanceVersion(&inst->apiversion));
        }

        sre_log("Vulkan API version: %d.%d.%d", VK_VERSION_MAJOR(inst->apiversion), VK_VERSION_MINOR(inst->apiversion), VK_VERSION_PATCH(inst->apiversion));
    }

#ifndef NDEBUG
    bool has_LAYER_KHRONOS_validation = false;

    {
        SREVK_INST_LOADPROC(NULL, vkEnumerateInstanceLayerProperties);
        assert(PvkEnumerateInstanceLayerProperties);

        uint32_t layercount = 0;
        SREVK_CALLV(PvkEnumerateInstanceLayerProperties(&layercount, NULL));
        
        sre_log("Layers found: %u", layercount);
        if (!layercount) goto EXIT_LAYER;

        ut_dynsalloc(VkLayerProperties, layers, layercount);
        SREVK_CALLV(PvkEnumerateInstanceLayerProperties(&layercount, layers));

        for (uint32_t i = 0; i < layercount; i++) {
            const VkLayerProperties* p_layer = &layers[i];
            sre_log("Layer n%u {\n"
                    "\tlayerName: %.*s;\n"
                    "\tspecVersion: %d.%d.%d;\n"
                    "\timplementationVersion: %d.%d.%d;\n"
                    "\tdescription: %.*s\n"
                  "}",
                1+i,
                VK_MAX_EXTENSION_NAME_SIZE, p_layer->layerName,
                VK_VERSION_MAJOR(p_layer->specVersion), VK_VERSION_MINOR(p_layer->specVersion), VK_VERSION_PATCH(p_layer->specVersion),
                VK_VERSION_MAJOR(p_layer->implementationVersion), VK_VERSION_MINOR(p_layer->implementationVersion), VK_VERSION_PATCH(p_layer->implementationVersion),
                VK_MAX_DESCRIPTION_SIZE, p_layer->description
            );

            if (!has_LAYER_KHRONOS_validation && strncmp(p_layer->layerName, "VK_LAYER_KHRONOS_validation", VK_MAX_EXTENSION_NAME_SIZE) == 0) {
                has_LAYER_KHRONOS_validation = true;
            }
        }
    } EXIT_LAYER:
#endif

#ifndef NDEBUG
    bool has_EXT_debug_utils = false;
    bool has_EXT_debug_report = false;

    {
        SREVK_INST_LOADPROC(NULL, vkEnumerateInstanceExtensionProperties);
        assert(PvkEnumerateInstanceExtensionProperties);

        uint32_t extcount = 0;
        SREVK_CALLV(PvkEnumerateInstanceExtensionProperties(NULL, &extcount, NULL));
        
        sre_log("Extensions found: %u", extcount);
        if (!extcount) goto EXIT_EXT;

        ut_dynsalloc(VkExtensionProperties, extensions, extcount);
        SREVK_CALLV(PvkEnumerateInstanceExtensionProperties(NULL, &extcount, extensions));

        for (uint32_t i = 0; i < extcount; i++) {
            const VkExtensionProperties* p_ext = &extensions[i];
            sre_log("Extension n%u {\n"
                    "\textensionName: %.*s;\n"
                    "\tspecVersion: %d.%d.%d;\n"
                  "}",
                1+i,
                VK_MAX_EXTENSION_NAME_SIZE, p_ext->extensionName,
                VK_VERSION_MAJOR(p_ext->specVersion), VK_VERSION_MINOR(p_ext->specVersion), VK_VERSION_PATCH(p_ext->specVersion)
            );

            // Only one of the two

            if (!has_EXT_debug_utils && strncmp(p_ext->extensionName, VK_EXT_DEBUG_UTILS_EXTENSION_NAME, VK_MAX_EXTENSION_NAME_SIZE) == 0) {
                has_EXT_debug_utils = true;
            }
            /*
            else
            if (!has_EXT_debug_report && strncmp(p_ext->extensionName, VK_EXT_DEBUG_REPORT_EXTENSION_NAME, VK_MAX_EXTENSION_NAME_SIZE) == 0) {
                has_EXT_debug_report = true;
            }
            */
        }
    } EXIT_EXT:
#endif

    {
        uint32_t instexts = 0;
        SDL_Vulkan_GetInstanceExtensions(window, &instexts, NULL);
        #ifndef NDEBUG
            ut_dynsalloc(const char*, extensions, instexts + has_EXT_debug_report + has_EXT_debug_utils);
        #else
            ut_dynsalloc(const char*, extensions, instexts);
        #endif

        SDL_Vulkan_GetInstanceExtensions(window, &instexts, extensions);

    #ifndef NDEBUG
        const char* layers[] = {
            "VK_LAYER_KHRONOS_validation"
        };

        void* pnext = NULL;

        VkDebugReportCallbackCreateInfoEXT info_EXT_debug_report;
        VkDebugUtilsMessengerCreateInfoEXT info_EXT_debug_utils;

        if (has_EXT_debug_report) {
            extensions[instexts] = VK_EXT_DEBUG_REPORT_EXTENSION_NAME;
            instexts++;

            info_EXT_debug_report = (VkDebugReportCallbackCreateInfoEXT){
                .sType = VK_STRUCTURE_TYPE_DEBUG_REPORT_CALLBACK_CREATE_INFO_EXT,
                .pUserData = inst,
                .pfnCallback = srevk_debugreportcallback,
                .flags = //VK_DEBUG_REPORT_INFORMATION_BIT_EXT |
                         VK_DEBUG_REPORT_WARNING_BIT_EXT |
                         VK_DEBUG_REPORT_PERFORMANCE_WARNING_BIT_EXT | 
                         VK_DEBUG_REPORT_ERROR_BIT_EXT |
                         VK_DEBUG_REPORT_DEBUG_BIT_EXT |
                         0
            };

            pnext = &info_EXT_debug_report;
        }
        if (has_EXT_debug_utils) {
            extensions[instexts] = VK_EXT_DEBUG_UTILS_EXTENSION_NAME;
            instexts++;

            info_EXT_debug_utils = (VkDebugUtilsMessengerCreateInfoEXT){
                .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
                .pUserData = inst,
                .pfnUserCallback = srevk_debugutilscallback,
                .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
                                   // VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT |
                                   VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                                   VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT |
                                   0,
                .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                               VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                               VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT |
                               0
            };

            if (pnext) {
                info_EXT_debug_utils.pNext = pnext;
            }
            pnext = &info_EXT_debug_utils;
        }
    #endif

        SREVK_INST_LOADPROC(NULL, vkCreateInstance);
        VkApplicationInfo appinfo = {
            .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
            .apiVersion = VK_API_VERSION_1_0,
            .pEngineName = "Story Royale Engine",
            .engineVersion = VK_MAKE_VERSION(0, 106, 0),
            .pApplicationName = __game_title
        };

        VkInstanceCreateInfo createinfo = {
        #ifndef NDEBUG
            .pNext = pnext,
            .ppEnabledLayerNames = has_LAYER_KHRONOS_validation ? layers : NULL,
            .enabledLayerCount = has_LAYER_KHRONOS_validation,
        #endif

            .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
            .pApplicationInfo = &appinfo,
            .enabledExtensionCount = instexts,
            .ppEnabledExtensionNames = extensions,
        };

        SREVK_CALLMAIN(PvkCreateInstance(&createinfo, NULL, &inst->vkinstance));
    }

    VkPhysicalDeviceProperties adapterproperties;
    {
        // Query the appropiate adapter
        SREVK_INST_LOADPROC(inst->vkinstance, vkEnumeratePhysicalDevices);
        assert(PvkEnumeratePhysicalDevices != NULL);

        uint32_t adaptercount = 0;
        SREVK_CALLV(PvkEnumeratePhysicalDevices(inst->vkinstance, &adaptercount, NULL));

        sre_log(SRE_LOG_INFO "Adapters (physical devices) found: %u", adaptercount);
        if (!adaptercount) { // No adapters found, meaning no vulkan-compatible GPU found
            vk_instanceclose(vkGetInstanceProcAddr, inst->vkinstance);
            return SRE_RENDERSTATUS_UNSUPPORTED;
        }

        SREVK_INST_LOADPROC(inst->vkinstance, vkGetPhysicalDeviceProperties);

        if (adaptercount == 1) { // Just pick the only physical device
            SREVK_CALLV(PvkEnumeratePhysicalDevices(inst->vkinstance, &adaptercount, &inst->vkadapter));

            PvkGetPhysicalDeviceProperties(inst->vkadapter, &adapterproperties);
            inst->devversion = adapterproperties.apiVersion;            
        }
        else {
            ut_dynsalloc(VkPhysicalDevice, vkadapters, adaptercount);
            SREVK_CALLV(PvkEnumeratePhysicalDevices(inst->vkinstance, &adaptercount, vkadapters));

            uint32_t appropiate_dev_index = 0;
            uint32_t appropiate_dev_score = 0;

            for (uint32_t i = 0; i < adaptercount; i++) {
                VkPhysicalDeviceProperties properties;
                PvkGetPhysicalDeviceProperties(vkadapters[i], &properties);

                sre_log("Adapter n%u {\n"
                    "\tapiVersion: %d.%d.%d;\n"
                    "\tdriverVersion: %d.%d.%d;\n"
                    "\tvendorID: %d;\n"
                    "\tdeviceID: %d;\n"
                    "\tdeviceType: %d;\n"
                    "\tdeviceName: %.*s;\n"
                  "}",
                    i+1,
                    VK_VERSION_MAJOR(properties.apiVersion), VK_VERSION_MINOR(properties.apiVersion), VK_VERSION_PATCH(properties.apiVersion),
                    VK_VERSION_MAJOR(properties.driverVersion), VK_VERSION_MINOR(properties.driverVersion), VK_VERSION_PATCH(properties.driverVersion),
                    properties.vendorID, properties.deviceID,
                    properties.deviceType,
                    VK_MAX_PHYSICAL_DEVICE_NAME_SIZE, properties.deviceName
                );

                uint32_t score = 0;
                
                score += properties.apiVersion >= VK_API_VERSION_1_3 ? 3 : 1;
                switch (properties.deviceType)
                {
                    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: score += 4; break;
                    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: score += 2; break;
                    default: break;
                }

                if (score > appropiate_dev_score) {
                    appropiate_dev_score = score;
                    appropiate_dev_index = i;
                    adapterproperties = properties;
                }
            }

            inst->devversion = adapterproperties.apiVersion;
            inst->vkadapter = vkadapters[appropiate_dev_index];
        }
    }

    // Create surface
    if (SDL_Vulkan_CreateSurface(window, inst->vkinstance, &inst->vksurface) == SDL_FALSE) {
        vk_instanceclose(vkGetInstanceProcAddr, inst->vkinstance);
        return SRE_RENDERSTATUS_FAILED;
    }

    VkSurfaceFormatKHR surfaceformat;    
    {
        SREVK_INST_LOADPROC(inst->vkinstance, vkGetPhysicalDeviceSurfaceFormatsKHR);

        uint32_t formatcount = 0;
        SREVK_CALLMAIN(PvkGetPhysicalDeviceSurfaceFormatsKHR(inst->vkadapter, inst->vksurface, &formatcount, NULL));

        assert(formatcount > 0);

        ut_dynsalloc(VkSurfaceFormatKHR, formats, formatcount);
        SREVK_CALLMAIN(PvkGetPhysicalDeviceSurfaceFormatsKHR(inst->vkadapter, inst->vksurface, &formatcount, formats));

        surfaceformat = formats[0];

        
        for (uint32_t i = 0; i < formatcount; i++) {
            sre_log("format n.%u: [ colorSpace=%d format=%d ]", i+1, formats[i].colorSpace, formats[i].format);
        }
        
    }

    {
        // Create the device
        SREVK_INST_LOADPROC(inst->vkinstance, vkCreateDevice);
        SREVK_INST_LOADPROC(inst->vkinstance, vkGetPhysicalDeviceQueueFamilyProperties);

        const char* extensions[] = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME
        };
        const float queue_priority = 1.0f;

        uint32_t queuefamily = 0;
        {
            uint32_t queuefamilycount = 0;
            PvkGetPhysicalDeviceQueueFamilyProperties(inst->vkadapter, &queuefamilycount, NULL);
            assert(queuefamilycount > 0);

            ut_dynsalloc(VkQueueFamilyProperties, properties, queuefamilycount);
            PvkGetPhysicalDeviceQueueFamilyProperties(inst->vkadapter, &queuefamilycount, properties);

            for (uint32_t i = 0; i < queuefamilycount; i++) {
                const VkQueueFamilyProperties* const property = &properties[i];

                // sre_log("%08x", property->queueFlags);
                VkQueueFlags queuemask = property->queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT);
                if (!(queuemask & VK_QUEUE_GRAPHICS_BIT))
                    continue;
                
                if (queuemask == VK_QUEUE_GRAPHICS_BIT) { // Graphics-only queue families are prioritized, but graphics cards like mine wouldn't have
                    queuefamily = i;                        // those types of queues but instead have both a compute and graphics one, which is fine.
                    break;                                  // "If an implementation exposes any queue family that supports graphics operations, at least
                }                                               //  one queue family of at least one physical device exposed by the implementation must support
                                                                //  both graphics and compute operations." -> Vulkan spec (VkQueueFlagsBits)
                queuefamily = i;
            }
            
            // sre_log("Queue found: %u", queuefamily);
        }

        VkDeviceQueueCreateInfo queuecreateinfos[] = {
            {
                .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                .pQueuePriorities = &queue_priority,
                .queueFamilyIndex = queuefamily,
                .queueCount = 1
            }
        };

        VkDeviceCreateInfo createinfo = {
            .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
            .ppEnabledExtensionNames = extensions,
            .pQueueCreateInfos = queuecreateinfos,
            .queueCreateInfoCount = ut_arrcount(queuecreateinfos),
            .enabledExtensionCount = ut_arrcount(extensions)
        };

        SREVK_CALLMAIN(PvkCreateDevice(inst->vkadapter, &createinfo, NULL, &inst->vkdevice));

        inst->queuefamily = queuefamily;
    }

    SREVK_INITDEVPROCADDR((PFN_vkGetDeviceProcAddr)vkGetInstanceProcAddr(inst->vkinstance, "vkGetDeviceProcAddr"));

    {
        SREVK_DEVI_LOADPROC(inst->vkdevice, vkGetDeviceQueue);
        PvkGetDeviceQueue(inst->vkdevice, inst->queuefamily, 0, &inst->vkqueue);
    }

    { // Pipeline setup (Veryyy loooooongg)
        SREVK_DEVI_LOADPROC(inst->vkdevice, vkCreateSampler);
        SREVK_DEVI_LOADPROC(inst->vkdevice, vkCreateDescriptorSetLayout);
        SREVK_DEVI_LOADPROC(inst->vkdevice, vkCreatePipelineLayout);
        SREVK_DEVI_LOADPROC(inst->vkdevice, vkCreateRenderPass);
        SREVK_DEVI_LOADPROC(inst->vkdevice, vkCreateGraphicsPipelines);
        SREVK_DEVI_LOADPROC(inst->vkdevice, vkCreateShaderModule);
        SREVK_DEVI_LOADPROC(inst->vkdevice, vkCreatePipelineCache);
        SREVK_DEVI_LOADPROC(inst->vkdevice, vkDestroyPipelineCache);
        SREVK_DEVI_LOADPROC(inst->vkdevice, vkDestroyShaderModule);

        {
            VkSamplerCreateInfo samplerinfo = {
                .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
                .magFilter = VK_FILTER_NEAREST,
                //.minFilter = VK_FILTER_LINEAR, // Maybe let it linear if things don't go well with minified sampling?!
                .minFilter = VK_FILTER_NEAREST,
                .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
                .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
                .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
                .borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK
            };

            SREVK_CALLMAIN(PvkCreateSampler(inst->vkdevice, &samplerinfo, NULL, &inst->vkdefaultsampler));
        }

        {
            VkDescriptorSetLayoutBinding bindings[] = {
            // Texture & Sampler states
                {
                    .binding = 0,
                    .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                    .descriptorCount = 1,
                    .pImmutableSamplers = &inst->vkdefaultsampler,
                    .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT
                }
            };

            VkDescriptorSetLayoutCreateInfo createinfo = {
                .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                .pBindings = bindings,
                .bindingCount = ut_arrcount(bindings)
            };

            SREVK_CALLMAIN(PvkCreateDescriptorSetLayout(inst->vkdevice, &createinfo, NULL, &inst->vkdescriptorsetlayout));
        }

        {
            VkPushConstantRange pushconstants[] = {
            // Viewport and camera constant
                {
                    .offset = 0,
                    .size = sizeof(float[16]) + sizeof(sre_vec2ut),
                    .stageFlags = VK_SHADER_STAGE_VERTEX_BIT
                }
            };

            VkPipelineLayoutCreateInfo createinfo = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                .pSetLayouts = &inst->vkdescriptorsetlayout,
                .setLayoutCount = 1,
                .pPushConstantRanges = pushconstants,
                .pushConstantRangeCount = ut_arrcount(pushconstants)
            };
            SREVK_CALLMAIN(PvkCreatePipelineLayout(inst->vkdevice, &createinfo, NULL, &inst->vkpipelinelayout));
        }

        VkShaderModule vkfs = srevk_createshader_fs(inst, PvkCreateShaderModule);
        VkShaderModule vkd1vs = srevk_createshader_d1vs(inst, PvkCreateShaderModule);
        VkShaderModule vkd2vs = srevk_createshader_d2vs(inst, PvkCreateShaderModule);

        if (!vkfs || !vkd1vs || !vkd2vs)
            return SRE_RENDERSTATUS_FAILED;

        VkPipelineCache vkpipelinecache = VK_NULL_HANDLE; { // For possible future use
            VkPipelineCacheCreateInfo createinfo = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
                .pInitialData = NULL,
                .initialDataSize = 0
            };
            SREVK_CALLV(PvkCreatePipelineCache(inst->vkdevice, &createinfo, NULL, &vkpipelinecache));
        }

        {
            VkAttachmentDescription renderattachments[] = { { 
                    .format = surfaceformat.format,
                    .samples = VK_SAMPLE_COUNT_1_BIT,
                    .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                    .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                    .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                    .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR
                }
            };

            VkAttachmentReference colorattachments[] = { {
                    .attachment = 0,
                    .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
                }
            };

            VkSubpassDescription subpasses[] = { {
                    .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
                    .pColorAttachments = colorattachments,
                    .colorAttachmentCount = ut_arrcount(colorattachments)
                }
            };

            VkRenderPassCreateInfo createinfo = {
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
                .pAttachments = renderattachments,
                .pSubpasses = subpasses,
                .pDependencies = NULL,
                .attachmentCount = ut_arrcount(renderattachments),
                .subpassCount = ut_arrcount(subpasses),
                .dependencyCount = 0
            };

            SREVK_CALLMAIN(PvkCreateRenderPass(inst->vkdevice, &createinfo, NULL, &inst->vkrenderpass));
        }

        {
            VkPipelineShaderStageCreateInfo draw1stages[2] = { {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                    .module = vkfs,
                    .pName = "PSmain",
                    .stage = VK_SHADER_STAGE_FRAGMENT_BIT
                }, {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                    .module = vkd1vs,
                    .pName = "D1main",
                    .stage = VK_SHADER_STAGE_VERTEX_BIT
                }
            };
            VkPipelineShaderStageCreateInfo draw2stages[2] = {
                draw1stages[0], {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                    .module = vkd2vs,
                    .pName = "D2main",
                    .stage = VK_SHADER_STAGE_VERTEX_BIT
                }
            };

            //

            VkVertexInputBindingDescription draw1vertexbindings[] = { {
                    .binding = 0,
                    .stride = sizeof(sre_RenderInstance1),
                    .inputRate = VK_VERTEX_INPUT_RATE_INSTANCE
                }
            };
            VkVertexInputAttributeDescription draw1vertexattribs[] = { // sre::RenderInstance1 input attributes
                /* rectangle */ { .location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = offsetof(sre_RenderInstance1, rectangle) },
                /* anchor    */ { .location = 1, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(sre_RenderInstance1, anchor) },
                /* color     */ { .location = 2, .binding = 0, .format = VK_FORMAT_R8G8B8A8_UNORM, .offset = offsetof(sre_RenderInstance1, color) },
                /* angle     */ { .location = 3, .binding = 0, .format = VK_FORMAT_R32_SFLOAT, .offset = offsetof(sre_RenderInstance1, angle) },
                /* uv        */ { .location = 4, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(sre_RenderInstance1, uv) },
                /* uv_offset */ { .location = 5, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(sre_RenderInstance1, uv_offset) }
            };
            VkPipelineVertexInputStateCreateInfo draw1vertexinput = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
                .pVertexBindingDescriptions = draw1vertexbindings,
                .pVertexAttributeDescriptions = draw1vertexattribs,
                .vertexBindingDescriptionCount = ut_arrcount(draw1vertexbindings),
                .vertexAttributeDescriptionCount = ut_arrcount(draw1vertexattribs)
            };

            VkVertexInputBindingDescription draw2vertexbindings[] = { {
                    .binding = 0,
                    .stride = sizeof(sre_RenderPoint),
                    .inputRate = VK_VERTEX_INPUT_RATE_VERTEX
                }
            };
            VkVertexInputAttributeDescription draw2vertexattribs[] = { // sre::RenderInstance1 input attributes
                /* pos      */ { .location = 0, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(sre_RenderPoint, pos) },
                /* uv       */ { .location = 1, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(sre_RenderPoint, uv) },
                /* color    */ { .location = 2, .binding = 0, .format = VK_FORMAT_R8G8B8A8_UNORM, .offset = offsetof(sre_RenderPoint, color) }
            };
            VkPipelineVertexInputStateCreateInfo draw2vertexinput = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
                .pVertexBindingDescriptions = draw2vertexbindings,
                .pVertexAttributeDescriptions = draw2vertexattribs,
                .vertexBindingDescriptionCount = ut_arrcount(draw2vertexbindings),
                .vertexAttributeDescriptionCount = ut_arrcount(draw2vertexattribs)
            };

                // Mapping sre_draw2primitives with input assembly state infos. (draw1 uses it too)
            VkPipelineInputAssemblyStateCreateInfo inputassemblystates[SREVK_PRIMCOUNT] = {
                /* SRE_PRIMITIVE_TRIANGLES */ {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                    .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST
                },
                /* SRE_PRIMITIVE_TRIANGLESTRIP */ {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                    .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP
                },
                /* SRE_PRIMITIVE_LINEPERLINE */ {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                    .topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST
                },
                /* SRE_PRIMITIVE_LINESTRIP */ {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                    .topology = VK_PRIMITIVE_TOPOLOGY_LINE_STRIP
                },
                /* SRE_PRIMITIVE_POINTS */ {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                    .topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST
                }
            };

            //
    
            VkPipelineViewportStateCreateInfo viewportstate = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                .viewportCount = 1,
                .scissorCount = 1
            };

            VkPipelineRasterizationStateCreateInfo rasterizationstate = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                .polygonMode = VK_POLYGON_MODE_FILL,
                .lineWidth = 1
            };

            const VkDynamicState dynamicstates[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
            VkPipelineDynamicStateCreateInfo dynamicstate = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
                .pDynamicStates = dynamicstates,
                .dynamicStateCount = ut_arrcount(dynamicstates)
            };

            VkPipelineMultisampleStateCreateInfo multisamplestate = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                .rasterizationSamples = 1
            };

            //

            const VkColorComponentFlags SREVK_COLOR_COMPONENT_ALL = VK_COLOR_COMPONENT_R_BIT |
                                                                    VK_COLOR_COMPONENT_G_BIT |
                                                                    VK_COLOR_COMPONENT_B_BIT |
                                                                    VK_COLOR_COMPONENT_A_BIT;
            VkPipelineColorBlendAttachmentState blendattachments[SRE_NUM_BLENDMODES] = {
                /* SRE_BLEND_BLEND */ {
                    .blendEnable = VK_TRUE,
                    .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
                    .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                    .colorBlendOp = VK_BLEND_OP_ADD,
                    .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
                    .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
                    .alphaBlendOp = VK_BLEND_OP_ADD,
                    .colorWriteMask = SREVK_COLOR_COMPONENT_ALL
                },
                /* SRE_BLEND_ADD */ {
                    .blendEnable = VK_TRUE,
                    .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
                    .dstColorBlendFactor = VK_BLEND_FACTOR_ONE,
                    .colorBlendOp = VK_BLEND_OP_ADD,
                    .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
                    .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
                    .alphaBlendOp = VK_BLEND_OP_ADD,
                    .colorWriteMask = SREVK_COLOR_COMPONENT_ALL
                },
                /* SRE_BLEND_MOD */ {
                    .blendEnable = VK_TRUE,
                    .srcColorBlendFactor = VK_BLEND_FACTOR_DST_COLOR,
                    .dstColorBlendFactor = VK_BLEND_FACTOR_ZERO,
                    .colorBlendOp = VK_BLEND_OP_ADD,
                    .srcAlphaBlendFactor = VK_BLEND_FACTOR_DST_ALPHA,
                    .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
                    .alphaBlendOp = VK_BLEND_OP_ADD,
                    .colorWriteMask = SREVK_COLOR_COMPONENT_ALL
                },
                /* SRE_BLEND_MUL */ {
                    .blendEnable = VK_TRUE,
                    .srcColorBlendFactor = VK_BLEND_FACTOR_DST_COLOR,
                    .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                    .colorBlendOp = VK_BLEND_OP_ADD,
                    .srcAlphaBlendFactor = VK_BLEND_FACTOR_DST_ALPHA,
                    .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                    .alphaBlendOp = VK_BLEND_OP_ADD,
                    .colorWriteMask = SREVK_COLOR_COMPONENT_ALL
                }
            };

            VkPipelineColorBlendStateCreateInfo blendstates[SRE_NUM_BLENDMODES] = { {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                    .attachmentCount = 1,
                    .pAttachments = &blendattachments[SRE_BLEND_BLEND]
                }, {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                    .attachmentCount = 1,
                    .pAttachments = &blendattachments[SRE_BLEND_ADD]
                }, {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                    .attachmentCount = 1,
                    .pAttachments = &blendattachments[SRE_BLEND_MOD]
                }, {
                    .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                    .attachmentCount = 1,
                    .pAttachments = &blendattachments[SRE_BLEND_MUL]
                }
            };

            VkGraphicsPipelineCreateInfo createinfos[ut_arrcount(inst->vkallpipelines)];
            createinfos[0] = (VkGraphicsPipelineCreateInfo){ // Default base pipeline state
                .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                .flags = VK_PIPELINE_CREATE_ALLOW_DERIVATIVES_BIT,
                .stageCount = 2,
                .pStages = draw1stages,
                .pVertexInputState = &draw1vertexinput,
                .pInputAssemblyState = &inputassemblystates[SREVK_PRIMINDEX(SRE_PRIMITIVE_TRIANGLESTRIP)],
                .pViewportState = &viewportstate,
                .pRasterizationState = &rasterizationstate,
                .pMultisampleState = &multisamplestate,
                .pColorBlendState = &blendstates[SRE_BLEND_BLEND],
                .pDynamicState = &dynamicstate,
                    
                .layout = inst->vkpipelinelayout,
                .renderPass = inst->vkrenderpass,
                .subpass = 0,
            };

            for (uint32_t i = 1; i < SRE_NUM_BLENDMODES; i++) { // Setup the rest of the draw1 modes
                VkGraphicsPipelineCreateInfo* pinfo = &createinfos[i];
               *pinfo = createinfos[0];
                pinfo->flags |= VK_PIPELINE_CREATE_DERIVATIVE_BIT;
                pinfo->basePipelineIndex = 0; // Does nothing, since it's already set to 0, but it's good to specify it out
                pinfo->pColorBlendState = &blendstates[i];                
            }

            // Setup base draw2 state
            VkGraphicsPipelineCreateInfo* based2pipeline = &createinfos[SRE_NUM_BLENDMODES];
            *based2pipeline = createinfos[0];
            based2pipeline->flags |= VK_PIPELINE_CREATE_DERIVATIVE_BIT;
            based2pipeline->pStages = draw2stages;
            based2pipeline->pVertexInputState = &draw2vertexinput;
            based2pipeline->pInputAssemblyState = &inputassemblystates[0];

            const uint32_t jm = SREVK_PRIMCOUNT;
            for (uint32_t i = 0; i < SRE_NUM_BLENDMODES; i++) {
                VkGraphicsPipelineCreateInfo* pbaseinfoi = &based2pipeline[i*jm];
                if (i) {
                   *pbaseinfoi = *based2pipeline;
                    pbaseinfoi->pColorBlendState = &blendstates[i];
                    pbaseinfoi->basePipelineIndex = SRE_NUM_BLENDMODES + (i-1)*jm;
                }
                
                for (uint32_t j = 1; j < jm; j++) {
                    VkGraphicsPipelineCreateInfo* pinfo = &pbaseinfoi[j];
                   *pinfo = *pbaseinfoi;
                    pinfo->pInputAssemblyState = &inputassemblystates[j];
                }
            }

            SREVK_CALLMAIN(PvkCreateGraphicsPipelines(inst->vkdevice, vkpipelinecache, ut_arrcount(inst->vkallpipelines), createinfos, NULL, inst->vkallpipelines));
        }

        PvkDestroyPipelineCache(inst->vkdevice, vkpipelinecache, NULL);
        PvkDestroyShaderModule(inst->vkdevice, vkd1vs, NULL);
        PvkDestroyShaderModule(inst->vkdevice, vkd2vs, NULL);
        PvkDestroyShaderModule(inst->vkdevice, vkfs, NULL);
    }

    {
        SREVK_INST_LOADPROC(inst->vkinstance, vkGetPhysicalDeviceSurfacePresentModesKHR);

        uint32_t presentmodecount = 0;
        SREVK_CALLMAIN(PvkGetPhysicalDeviceSurfacePresentModesKHR(inst->vkadapter, inst->vksurface, &presentmodecount, NULL));

        assert(presentmodecount);
        ut_dynsalloc(VkPresentModeKHR, presentmodes, presentmodecount);
        SREVK_CALLMAIN(PvkGetPhysicalDeviceSurfacePresentModesKHR(inst->vkadapter, inst->vksurface, &presentmodecount, presentmodes));

        // VK_PRESENT_MODE_IMMEDIATE_KHR is apparently not garanteed to be supported, so for non-vsync oresent modes, search for either
            //  VK_PRESENT_MODE_IMMEDIATE_KHR, then VK_PRESENT_MAILBOX_KHR, or VK_PRESENT_MODE_FIFO_RELAXED_KHR.
        // FIFO_KHR is garanteed to be supported though. So use that if we ever request for vsync.
        inst->novsyncpresentmode = VK_PRESENT_MODE_FIFO_KHR;
        for (uint32_t i = 0; i < presentmodecount; i++) {
            if (presentmodes[i] == VK_PRESENT_MODE_IMMEDIATE_KHR) {
                inst->novsyncpresentmode = VK_PRESENT_MODE_IMMEDIATE_KHR;
                break;
            }

            if (presentmodes[i] == VK_PRESENT_MODE_MAILBOX_KHR) {
                inst->novsyncpresentmode = VK_PRESENT_MODE_MAILBOX_KHR;
                continue;
            }
            if (inst->novsyncpresentmode == VK_PRESENT_MODE_FIFO_KHR && presentmodes[i] == VK_PRESENT_MODE_FIFO_RELAXED_KHR) {
                inst->novsyncpresentmode = VK_PRESENT_MODE_FIFO_RELAXED_KHR;
                continue;
            }
        }
    }

    inst->vkGetInstanceProcAddr = vkGetInstanceProcAddr;
    inst->vkGetDeviceProcAddr = vkGetDeviceProcAddr;
    inst->vkswapchain = (srevk_Swapchain){
        .size = 0,
        .data = NULL,
        .info = { // The swapchain is created in sre_begin, if `updateswapchain` in the instance is set to true during a call to `resize_window` or `set_vsync`
            .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
            .surface = inst->vksurface,
            .imageFormat = surfaceformat.format,
            .imageColorSpace = surfaceformat.colorSpace,
            .imageArrayLayers = 1,
            .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
            .queueFamilyIndexCount = 1,
            .pQueueFamilyIndices = &inst->queuefamily,
            .preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,
            .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
            .presentMode = VK_PRESENT_MODE_FIFO_KHR,
            .clipped = VK_TRUE,
            .oldSwapchain = VK_NULL_HANDLE
        }
    };

    vk_loadprocs(inst);

    {
        SREVK_INST_LOADPROC(inst->vkinstance, vkGetPhysicalDeviceMemoryProperties);
        VkPhysicalDeviceMemoryProperties memoryprops;
        PvkGetPhysicalDeviceMemoryProperties(inst->vkadapter, &memoryprops);
        for (uint32_t i = 0; i < memoryprops.memoryTypeCount; i++) {
            if (memoryprops.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) {
                inst->memindices.hostvisible = i;
                sre_log("Host visible memory (i: %u) found flags: 0x%08x", i, memoryprops.memoryTypes[i].propertyFlags);
                if (memoryprops.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)
                    break;
            }
        }
        for (uint32_t i = 0; i < memoryprops.memoryTypeCount; i++) {
            if (memoryprops.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) {
                inst->memindices.devicelocal = i;
                sre_log("Device local memory (i: %u) found flags: 0x%08x", i, memoryprops.memoryTypes[i].propertyFlags);
                break;
            }
        }

        //

        if (memoryprops.memoryTypes[inst->memindices.hostvisible].propertyFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) {
            inst->memindices.flush_alignment = 0;
        }
        else {
            inst->memindices.flush_alignment = adapterproperties.limits.nonCoherentAtomSize;
        }
    }

    {
        inst->vkdescriptorpoolcapacity = 1;        
        inst->vkdescriptorpoolsize = 0;

        VkDescriptorPoolSize pollsizes[1] = { {
                .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                .descriptorCount = inst->vkdescriptorpoolcapacity
            }
        };
        VkDescriptorPoolCreateInfo createinfo = {
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
            .maxSets = inst->vkdescriptorpoolcapacity,
            .poolSizeCount = ut_arrcount(pollsizes),
            .pPoolSizes = pollsizes
        };

        SREVK_CALLMAIN(inst->devfuncs.vkCreateDescriptorPool(inst->vkdevice, &createinfo, NULL, &inst->vkdescriptorpool));
    }

    {
        sre_SDLpixelFormat _flattexformat;
        uint32_t white = UINT32_MAX;
        sre_rect2Di region = { 0, 0, 1, 1 };
        if (!srevk_texture_setup(inst, &inst->flattexture, SDL_PIXELFORMAT_RGBA32, 1, 1, &_flattexformat))
            return SRE_RENDERSTATUS_FAILED;
        if (!srevk_texture_update(inst, &inst->flattexture, &region, &white, sizeof(white)))
            return SRE_RENDERSTATUS_FAILED;
    }

    SREVK_DEVI_LOADPROC(inst->vkdevice, vkCreateCommandPool);
    SREVK_DEVI_LOADPROC(inst->vkdevice, vkAllocateCommandBuffers);
    SREVK_DEVI_LOADPROC(inst->vkdevice, vkCreateFence);
    VkCommandPoolCreateInfo cmdpoolcreateinfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT | VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = inst->queuefamily
    };
        
    SREVK_CALLMAIN(PvkCreateCommandPool(inst->vkdevice, &cmdpoolcreateinfo, NULL, &inst->vkcmdpool));

    for (uint32_t i = 0; i < SREVK_FRAMES_IN_FLIGHT; i++)
    {
        srevk_FIFdata* const fif = &inst->framesinflight[i];

        VkCommandBufferAllocateInfo allocateinfo = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool = inst->vkcmdpool,
            .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            .commandBufferCount = 2
        };
        SREVK_CALLMAIN(PvkAllocateCommandBuffers(inst->vkdevice, &allocateinfo, &fif->vkcmdbuffer));

        VkFenceCreateInfo fencecreateinfo = {
            .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
            .flags = VK_FENCE_CREATE_SIGNALED_BIT
        };
        SREVK_CALLMAIN(PvkCreateFence(inst->vkdevice, &fencecreateinfo, NULL, &fif->vkfence));

        VkSemaphoreCreateInfo semcreateinfo = {
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
            .flags = 0
        };
        SREVK_CALLMAIN(inst->devfuncs.vkCreateSemaphore(inst->vkdevice, &semcreateinfo, NULL, &fif->vkimgsemaphore));
        SREVK_CALLMAIN(inst->devfuncs.vkCreateSemaphore(inst->vkdevice, &semcreateinfo, NULL, &fif->vktransfersemaphore));

        srevkbuffer_init(&fif->draw_buffer, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, inst->memindices.hostvisible);
        fif->destroy_queue = (srevk_destroyqueue){ 0 };
    }

    inst->updateswapchain = VK_FALSE;
    inst->cur_fifindex = 0;
    inst->cur_fif = NULL;
    *vft = &srevk_vftbl;
    return SRE_RENDERSTATUS_SUCCEEDED;
}

static void vk_destroyswapchain(srevk_Instance* inst, srevk_Swapchain* swapchain, PFN_vkGetDeviceProcAddr vkGetDeviceProcAddr) {
    if (swapchain->info.oldSwapchain) {
        assert(swapchain->size);
        assert(swapchain->data);
        
        for (size_t i = 0; i < swapchain->size; i++) {
            inst->devfuncs.vkDestroyFramebuffer(inst->vkdevice, swapchain->data[i].vkframebuffer, NULL);
            inst->devfuncs.vkDestroyImageView(inst->vkdevice, swapchain->data[i].vkimgview, NULL);
            inst->devfuncs.vkDestroySemaphore(inst->vkdevice, swapchain->data[i].vkpresentsemaphore, NULL);
        }

        inst->devfuncs.vkDestroySwapchainKHR(inst->vkdevice, swapchain->info.oldSwapchain, NULL);

        SREVK_FREE(swapchain->data);
    }
    else {
        (void)0;
        assert(swapchain->size == 0);
        assert(swapchain->data == NULL);
    }
}

static void vk_destructor(void* _inst)
{
    srevk_Instance* inst = _inst;
    SREVK_INITPROCADDR(inst->vkGetInstanceProcAddr, inst->vkGetDeviceProcAddr);

    srevk_texture_destroy(inst, &inst->flattexture);
    vk_destroyswapchain(inst, &inst->vkswapchain, vkGetDeviceProcAddr);

    SREVK_DEVI_LOADPROC(inst->vkdevice, vkDestroyFence);
    SREVK_DEVI_LOADPROC(inst->vkdevice, vkDestroyCommandPool);
    SREVK_DEVI_LOADPROC(inst->vkdevice, vkDestroyPipeline);
    SREVK_DEVI_LOADPROC(inst->vkdevice, vkDestroyRenderPass);
    SREVK_DEVI_LOADPROC(inst->vkdevice, vkDestroySampler);
    SREVK_DEVI_LOADPROC(inst->vkdevice, vkDestroyPipelineLayout);
    SREVK_DEVI_LOADPROC(inst->vkdevice, vkDestroyDescriptorSetLayout);
    SREVK_DEVI_LOADPROC(inst->vkdevice, vkDestroyDevice);

    SREVK_INST_LOADPROC(inst->vkinstance, vkDestroySurfaceKHR);
    SREVK_INST_LOADPROC(inst->vkinstance, vkDestroyInstance);

    for (uint32_t i = 0; i < ut_arrcount(inst->vkallpipelines); i++) {
        PvkDestroyPipeline(inst->vkdevice, inst->vkallpipelines[i], NULL);
        inst->vkallpipelines[i] = VK_NULL_HANDLE;
    }

    inst->devfuncs.vkDestroyDescriptorPool(inst->vkdevice, inst->vkdescriptorpool, NULL);

    for (uint32_t i = 0; i < SREVK_FRAMES_IN_FLIGHT; i++) {
        srevk_FIFdata* const fif = &inst->framesinflight[i];
        
        assert(fif->destroy_queue.size == 0);

        PvkDestroyFence(inst->vkdevice, fif->vkfence, NULL);
        inst->devfuncs.vkDestroySemaphore(inst->vkdevice, fif->vkimgsemaphore, NULL);
        inst->devfuncs.vkDestroySemaphore(inst->vkdevice, fif->vktransfersemaphore, NULL);
        inst->devfuncs.vkDestroyBuffer(inst->vkdevice, fif->draw_buffer.vkbuffer, NULL);
        inst->devfuncs.vkFreeMemory(inst->vkdevice, fif->draw_buffer.vkmemory, NULL);
    }

    PvkDestroyCommandPool(inst->vkdevice, inst->vkcmdpool, NULL);
    PvkDestroyRenderPass(inst->vkdevice, inst->vkrenderpass, NULL);
    PvkDestroySampler(inst->vkdevice, inst->vkdefaultsampler, NULL);
    PvkDestroyPipelineLayout(inst->vkdevice, inst->vkpipelinelayout, NULL);
    PvkDestroyDescriptorSetLayout(inst->vkdevice, inst->vkdescriptorsetlayout, NULL);
    PvkDestroyDevice(inst->vkdevice, NULL);

    PvkDestroySurfaceKHR(inst->vkinstance, inst->vksurface, NULL);
    PvkDestroyInstance(inst->vkinstance, NULL);
}

static void vk_loadprocs(srevk_Instance* inst)
{
    #define SREVK_LOADPROCINIT(x) do { \
                                    SREVK_DEVI_LOADPROC(inst->vkdevice, x); \
                                    assert(P##x != NULL); \
                                    inst->devfuncs.x = P##x; \
                                } while (0)
    #define SREVK_LOADPROCINIT_INST(x) do { \
                                    SREVK_INST_LOADPROC(inst->vkinstance, x); \
                                    assert(P##x != NULL); \
                                    inst->instfuncs.x = P##x; \
                                } while (0)
    SREVK_INITPROCADDR(inst->vkGetInstanceProcAddr, inst->vkGetDeviceProcAddr);

    SREVK_LOADPROCINIT_INST(vkGetPhysicalDeviceSurfaceCapabilitiesKHR);

    SREVK_LOADPROCINIT(vkCmdDraw);
    SREVK_LOADPROCINIT(vkCmdCopyBufferToImage);
    SREVK_LOADPROCINIT(vkCmdBindPipeline);
    SREVK_LOADPROCINIT(vkCmdBindVertexBuffers);
    SREVK_LOADPROCINIT(vkCmdBindDescriptorSets);

    SREVK_LOADPROCINIT(vkCmdSetViewport);
    SREVK_LOADPROCINIT(vkCmdSetScissor);

    SREVK_LOADPROCINIT(vkCmdPushConstants);
    
    SREVK_LOADPROCINIT(vkCmdBeginRenderPass);
    SREVK_LOADPROCINIT(vkCmdEndRenderPass);

    SREVK_LOADPROCINIT(vkCmdPipelineBarrier);

    SREVK_LOADPROCINIT(vkAcquireNextImageKHR);
    SREVK_LOADPROCINIT(vkBeginCommandBuffer);
    SREVK_LOADPROCINIT(vkEndCommandBuffer);
    //SREVK_LOADPROCINIT(vkResetCommandBuffer);
    //SREVK_LOADPROCINIT(vkResetCommandPool);
    SREVK_LOADPROCINIT(vkQueueSubmit);
    SREVK_LOADPROCINIT(vkQueuePresentKHR);

    SREVK_LOADPROCINIT(vkWaitForFences);
    SREVK_LOADPROCINIT(vkResetFences);
    SREVK_LOADPROCINIT(vkQueueWaitIdle);

    SREVK_LOADPROCINIT(vkGetBufferMemoryRequirements);
    SREVK_LOADPROCINIT(vkGetImageMemoryRequirements);
    SREVK_LOADPROCINIT(vkAllocateMemory);
    SREVK_LOADPROCINIT(vkFreeMemory);
    SREVK_LOADPROCINIT(vkBindBufferMemory);
    SREVK_LOADPROCINIT(vkBindImageMemory);
    SREVK_LOADPROCINIT(vkMapMemory);
    SREVK_LOADPROCINIT(vkUnmapMemory);
    SREVK_LOADPROCINIT(vkFlushMappedMemoryRanges);

    SREVK_LOADPROCINIT(vkCreateBuffer);
    SREVK_LOADPROCINIT(vkCreateImage);
    SREVK_LOADPROCINIT(vkCreateImageView);
    SREVK_LOADPROCINIT(vkCreateFramebuffer);
    SREVK_LOADPROCINIT(vkCreateSwapchainKHR);
    SREVK_LOADPROCINIT(vkCreateDescriptorPool);
    SREVK_LOADPROCINIT(vkCreateSemaphore);

    SREVK_LOADPROCINIT(vkAllocateDescriptorSets);
    SREVK_LOADPROCINIT(vkUpdateDescriptorSets);

    SREVK_LOADPROCINIT(vkGetSwapchainImagesKHR);

    SREVK_LOADPROCINIT(vkDestroyBuffer);
    SREVK_LOADPROCINIT(vkDestroyImage);
    SREVK_LOADPROCINIT(vkDestroyImageView);
    SREVK_LOADPROCINIT(vkDestroyFramebuffer);
    SREVK_LOADPROCINIT(vkDestroySwapchainKHR);
    SREVK_LOADPROCINIT(vkDestroyDescriptorPool);
    SREVK_LOADPROCINIT(vkDestroySemaphore);
}

const sre_RenderDriverData srevk = {srevk_main, sizeof(srevk_Instance), sizeof(srevk_Texture), "Vulkan"};