#include "vkinternal.h"

#include <Base/Log.h>
#include <Base/Error.h>

#define __CASE(x) case x: return #x

const char* __SREVK_STR_RES(VkResult vr)
{
    switch (vr)
    {
    __CASE(VK_SUCCESS);
    __CASE(VK_NOT_READY); 
    __CASE(VK_TIMEOUT);        
    __CASE(VK_EVENT_SET);        
    __CASE(VK_EVENT_RESET);        
    __CASE(VK_INCOMPLETE);        
    __CASE(VK_ERROR_OUT_OF_HOST_MEMORY);        
    __CASE(VK_ERROR_OUT_OF_DEVICE_MEMORY);        
    __CASE(VK_ERROR_INITIALIZATION_FAILED);        
    __CASE(VK_ERROR_DEVICE_LOST);        
    __CASE(VK_ERROR_MEMORY_MAP_FAILED);        
    __CASE(VK_ERROR_LAYER_NOT_PRESENT);        
    __CASE(VK_ERROR_EXTENSION_NOT_PRESENT);        
    __CASE(VK_ERROR_FEATURE_NOT_PRESENT);        
    __CASE(VK_ERROR_INCOMPATIBLE_DRIVER);        
    __CASE(VK_ERROR_TOO_MANY_OBJECTS);        
    __CASE(VK_ERROR_FORMAT_NOT_SUPPORTED);        
    __CASE(VK_ERROR_FRAGMENTED_POOL);        
    __CASE(VK_ERROR_UNKNOWN);
#if VK_VERSION_1_1
    __CASE(VK_ERROR_OUT_OF_POOL_MEMORY); 
    __CASE(VK_ERROR_INVALID_EXTERNAL_HANDLE); 
#else
    #if VK_KHR_maintenance1
        __CASE(VK_ERROR_OUT_OF_POOL_MEMORY_KHR);
    #endif
    #if VK_KHR_external_memory
        __CASE(VK_ERROR_INVALID_EXTERNAL_HANDLE_KHR);
    #endif
#endif
#if VK_VERSION_1_2
    __CASE(VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS);
    __CASE(VK_ERROR_FRAGMENTATION); 
#else
    #if VK_EXT_descriptor_indexing
        __CASE(VK_ERROR_FRAGMENTATION_EXT);
    #endif
    #if VK_KHR_buffer_device_address
        __CASE(VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS_KHR);
    #elif VK_EXT_buffer_device_address
        __CASE(VK_ERROR_INVALID_DEVICE_ADDRESS_EXT);
    #endif
#endif
#if VK_VERSION_1_3
    __CASE(VK_PIPELINE_COMPILE_REQUIRED);
#else
    #if VK_EXT_pipeline_creation_cache_control
        __CASE(VK_PIPELINE_COMPILE_REQUIRED_EXT);
        //__CASE(VK_ERROR_PIPELINE_COMPILE_REQUIRED_EXT);
    #endif
#endif
#if VK_VERSION_1_4
    __CASE(VK_ERROR_NOT_PERMITTED_KHR);
#endif
#if VK_KHR_surface
    __CASE(VK_ERROR_SURFACE_LOST_KHR); 
    __CASE(VK_ERROR_NATIVE_WINDOW_IN_USE_KHR); 
#endif
#if VK_KHR_swapchain
    __CASE(VK_SUBOPTIMAL_KHR); 
    __CASE(VK_ERROR_OUT_OF_DATE_KHR); 
#endif
#if VK_KHR_display_swapchain
    __CASE(VK_ERROR_INCOMPATIBLE_DISPLAY_KHR);
#endif
#if VK_NV_glsl_shader
    __CASE(VK_ERROR_INVALID_SHADER_NV);
#endif
#if VK_KHR_video_queue
    __CASE(VK_ERROR_IMAGE_USAGE_NOT_SUPPORTED_KHR); 
    __CASE(VK_ERROR_VIDEO_PICTURE_LAYOUT_NOT_SUPPORTED_KHR); 
    __CASE(VK_ERROR_VIDEO_PROFILE_OPERATION_NOT_SUPPORTED_KHR); 
    __CASE(VK_ERROR_VIDEO_PROFILE_FORMAT_NOT_SUPPORTED_KHR); 
    __CASE(VK_ERROR_VIDEO_PROFILE_CODEC_NOT_SUPPORTED_KHR); 
    __CASE(VK_ERROR_VIDEO_STD_VERSION_NOT_SUPPORTED_KHR); 
#endif
#if VK_EXT_image_drm_format_modifier
    __CASE(VK_ERROR_INVALID_DRM_FORMAT_MODIFIER_PLANE_LAYOUT_EXT);
#endif
#if VK_EXT_present_timing
    __CASE(VK_ERROR_PRESENT_TIMING_QUEUE_FULL_EXT);
#endif
#if VK_EXT_full_screen_exclusive
    __CASE(VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT);
#endif
#if VK_KHR_deferred_host_operations
    __CASE(VK_THREAD_IDLE_KHR);
    __CASE(VK_THREAD_DONE_KHR);
    __CASE(VK_OPERATION_DEFERRED_KHR); 
    __CASE(VK_OPERATION_NOT_DEFERRED_KHR); 
#endif
#if VK_KHR_video_encode_queue
    __CASE(VK_ERROR_INVALID_VIDEO_STD_PARAMETERS_KHR);
#endif
#if VK_EXT_image_compression_control
    __CASE(VK_ERROR_COMPRESSION_EXHAUSTED_EXT);
#endif
#if VK_EXT_shader_object
    __CASE(VK_ERROR_INCOMPATIBLE_SHADER_BINARY_EXT);
#endif
#if VK_KHR_pipeline_binary
    __CASE(VK_ERROR_NOT_ENOUGH_SPACE_KHR);
#endif
#if VK_EXT_debug_report
    __CASE(VK_ERROR_VALIDATION_FAILED_EXT);
#elif VK_VERSION_1_0
    __CASE(VK_ERROR_VALIDATION_FAILED);
#endif
    default:
        return NULL;
    }
}

VkBool32 VKAPI_CALL srevk_debugreportcallback(
    VkDebugReportFlagsEXT                       flags,
    VkDebugReportObjectTypeEXT                  objectType,
    uint64_t                                    object,
    size_t                                      location,
    int32_t                                     messageCode,
    const char*                                 pLayerPrefix,
    const char*                                 pMessage,
    void*                                       pUserData)
{
    sre_log("[%s (0x%08x)] pMessage: '%s'", pLayerPrefix, flags, pMessage);

    return VK_FALSE;
}

VkBool32 VKAPI_CALL srevk_debugutilscallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT      messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT             messageTypes,
    const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
    void*                                       pUserData)
{
    #define LOGFMT "[Vulkan]: \"%s\""

    switch (messageSeverity)
    {
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT:
            sre_log(SRE_LOG_DEBUG LOGFMT, pCallbackData->pMessage);
            break;
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT:
            sre_log(SRE_LOG_WARN LOGFMT, pCallbackData->pMessage);
            break;
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:
            sre_error(SRE_ERR_FAIL, pCallbackData->pMessage);
            break;
        default:
            break;
    }

    return VK_FALSE;
}