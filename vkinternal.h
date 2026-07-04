#ifndef SRE_VULKAN_INTERNAL_H
#define SRE_VULKAN_INTERNAL_H

#include <vulkan/vulkan.h>
#include "srevk.h"

#include <Base/Log.h>

#define SREVK_DEFFUNC(x) PFN_##x x
// Loads an instance function procedure named `x` and returns `x` prefixed with a `P` => `P#x`
#define SREVK_INST_LOADPROC(ins, x) PFN_##x P##x = (PFN_##x)vkGetInstanceProcAddr(ins, #x)
// Loads an device function procedure named `x` and returns `Px`
#define SREVK_DEVI_LOADPROC(dev, x) PFN_##x P##x = (PFN_##x)vkGetDeviceProcAddr(dev, #x)

#define __SREVK_CHECK(call, vr, ret) if (vr < VK_SUCCESS) { sre_log(SRE_LOG_WARN "[VULKAN]: Call to " #call " failed: `%s` (%d)", __SREVK_STR_RES(vr), vr); ret; } do; while(0)

#define SREVK_CALLEX(x, ret) vr = x; __SREVK_CHECK(x, vr, ret)
#define SREVK_CALLF(x) SREVK_CALLEX(x, return false)
#define SREVK_CALLV(x) SREVK_CALLEX(x, (void)0)

#define SREVK_PRIMCOUNT (5)
#define SREVK_PRIMINDEX(p) ((uint32_t)(p) >= SRE_PRIMITIVE_LINELOOP ? ((p)-1) : (p))

#define SREVK_INITDEVPROCADDR(devpaddr) PFN_vkGetDeviceProcAddr const vkGetDeviceProcAddr = devpaddr
#define SREVK_INITINSTPROCADDR(instpaddr) PFN_vkGetInstanceProcAddr const vkGetInstanceProcAddr = instpaddr

#define SREVK_INITPROCADDR(instpaddr, devpaddr) SREVK_INITINSTPROCADDR(instpaddr); SREVK_INITDEVPROCADDR(devpaddr)

#define SREVK_ALLOC(n) malloc(n)
#define SREVK_FREE(x) free(x)
#define SREVK_REALLOC(x, n) realloc(x, n)

#define SREVK_FRAMES_IN_FLIGHT 2

// Only contains vkGetPhysicalDeviceSurfaceCapabilitiesKHR
struct srevk_InstanceFunctions
{
    SREVK_DEFFUNC(vkGetPhysicalDeviceSurfaceCapabilitiesKHR);
};

// Device specific loaded function table (ONLY the frequently used functions are stored)
struct srevk_DeviceFunctions
{
    SREVK_DEFFUNC(vkCmdDraw);
    //SREVK_DEFFUNC(vkCmdCopyBuffer);
    SREVK_DEFFUNC(vkCmdCopyBufferToImage);
    SREVK_DEFFUNC(vkCmdBindPipeline);
    SREVK_DEFFUNC(vkCmdBindVertexBuffers);
    SREVK_DEFFUNC(vkCmdBindDescriptorSets);

    SREVK_DEFFUNC(vkCmdSetViewport);
    SREVK_DEFFUNC(vkCmdSetScissor);

    SREVK_DEFFUNC(vkCmdPushConstants);
    
    SREVK_DEFFUNC(vkCmdBeginRenderPass);
    SREVK_DEFFUNC(vkCmdEndRenderPass);

    SREVK_DEFFUNC(vkCmdPipelineBarrier);

    SREVK_DEFFUNC(vkBeginCommandBuffer);
    SREVK_DEFFUNC(vkEndCommandBuffer);
    //SREVK_DEFFUNC(vkResetCommandBuffer);
    //SREVK_DEFFUNC(vkResetCommandPool);
    SREVK_DEFFUNC(vkQueueSubmit);
    SREVK_DEFFUNC(vkQueuePresentKHR);
    SREVK_DEFFUNC(vkAcquireNextImageKHR);

    SREVK_DEFFUNC(vkWaitForFences);
    SREVK_DEFFUNC(vkResetFences);
    SREVK_DEFFUNC(vkQueueWaitIdle);

    SREVK_DEFFUNC(vkGetBufferMemoryRequirements);
    SREVK_DEFFUNC(vkGetImageMemoryRequirements);
    SREVK_DEFFUNC(vkAllocateMemory);
    SREVK_DEFFUNC(vkFreeMemory);
    SREVK_DEFFUNC(vkBindBufferMemory);
    SREVK_DEFFUNC(vkBindImageMemory);
    SREVK_DEFFUNC(vkMapMemory);
    SREVK_DEFFUNC(vkUnmapMemory);
    SREVK_DEFFUNC(vkFlushMappedMemoryRanges);

    SREVK_DEFFUNC(vkCreateBuffer);
    SREVK_DEFFUNC(vkCreateImage);
    SREVK_DEFFUNC(vkCreateImageView);
    SREVK_DEFFUNC(vkCreateFramebuffer);
    SREVK_DEFFUNC(vkCreateSwapchainKHR);
    SREVK_DEFFUNC(vkCreateDescriptorPool);
    SREVK_DEFFUNC(vkCreateSemaphore);

    SREVK_DEFFUNC(vkAllocateDescriptorSets);
    SREVK_DEFFUNC(vkUpdateDescriptorSets);
    
    SREVK_DEFFUNC(vkGetSwapchainImagesKHR);
    
    SREVK_DEFFUNC(vkDestroyBuffer);
    SREVK_DEFFUNC(vkDestroyImage);
    SREVK_DEFFUNC(vkDestroyImageView);
    SREVK_DEFFUNC(vkDestroyFramebuffer);
    SREVK_DEFFUNC(vkDestroySwapchainKHR);
    SREVK_DEFFUNC(vkDestroyDescriptorPool);
    SREVK_DEFFUNC(vkDestroySemaphore);
};

typedef struct srevk_Texture
{
    VkBuffer vkstagingbuffer;
    VkDeviceMemory vkstagingmemory;

    VkImage vkimage;
    VkDeviceMemory vkmemory;
    VkImageView vkimageview;

    VkDescriptorSet vkdescriptorset;
    VkDescriptorPool vksetpoolref; // Only a reference to determine which was the last descriptor pool in which the set was created
                                    // it's just like the `srvid` member in D3D12's driver

    uint32_t rowsize;
    uint32_t width;

    struct {
        uint32_t size;
        uint32_t capacity;
        VkBufferImageCopy* data;
    } copies;
} srevk_Texture;

typedef struct srevk_framedata
{
    VkImageView vkimgview;
    VkFramebuffer vkframebuffer;

    VkSemaphore vkpresentsemaphore;
} srevk_framedata;

typedef struct srevk_buffer
{
    VkBufferUsageFlags usage;
    uint32_t memoryindex;
    
    VkDeviceSize pos;
    VkBuffer vkbuffer;
    VkDeviceMemory vkmemory;

    uint8_t* mappedmem;

    VkMemoryRequirements memoryrequirements;
} srevk_buffer;

VK_DEFINE_NON_DISPATCHABLE_HANDLE(srevk_VkObject);
typedef void (VKAPI_PTR* srevk_PFN_DestroyObject)(VkDevice, srevk_VkObject obj, const VkAllocationCallbacks* pAllocator);

typedef struct srevk_destroyed
{
    srevk_VkObject obj;
    srevk_PFN_DestroyObject destructor;
} srevk_destroyed;
typedef struct srevk_destroyqueue
{
    uint32_t size;
    uint32_t capacity;
    srevk_destroyed* data;
} srevk_destroyqueue;

// Frames-in-flight data that differ from swapchain image data
typedef struct srevk_FIFdata
{
    VkFence vkfence;
    VkSemaphore vkimgsemaphore;
    VkSemaphore vktransfersemaphore;

    VkCommandBuffer vkcmdbuffer;
    VkCommandBuffer vkcmdtransferbuffer;

    srevk_buffer draw_buffer;
    srevk_destroyqueue destroy_queue;
} srevk_FIFdata;

typedef struct srevk_Swapchain {
    size_t size;
    srevk_framedata* data;
    VkSwapchainCreateInfoKHR info;
} srevk_Swapchain;

typedef struct srevk_Instance
{
    uint32_t apiversion;
    uint32_t devversion;

    SREVK_DEFFUNC(vkGetInstanceProcAddr);
    SREVK_DEFFUNC(vkGetDeviceProcAddr);

    uint32_t queuefamily;
    uint16_t novsyncpresentmode;
    bool updateswapchain;
    bool requestvsync;

    VkInstance vkinstance;
    VkPhysicalDevice vkadapter; // Fuck it let's call it adapter even if it's not called like that according to the vulkan spec
    VkDevice vkdevice;
    VkQueue vkqueue;

    VkSampler vkdefaultsampler;
    VkDescriptorSetLayout vkdescriptorsetlayout;
    VkPipelineLayout vkpipelinelayout;
    VkRenderPass vkrenderpass;

    struct {
        uint32_t hostvisible;
        uint32_t devicelocal;

        VkDeviceSize flush_alignment;
    } memindices;

    VkDescriptorPool vkdescriptorpool;
    uint32_t vkdescriptorpoolsize;
    uint32_t vkdescriptorpoolcapacity;
    
    srevk_Texture flattexture;

    VkBool32 usecmdtransfer;

    uint32_t cur_fifindex;
    uint32_t cur_frameindex;
    uint32_t cur_blendindex;

    srevk_FIFdata* cur_fif;

    union {
        struct {
            VkPipeline vkdraw1pipelines[SRE_NUM_BLENDMODES];
            VkPipeline vkdraw2pipelines[SRE_NUM_BLENDMODES][SREVK_PRIMCOUNT];
        };
        VkPipeline vkallpipelines[SRE_NUM_BLENDMODES + SREVK_PRIMCOUNT*SRE_NUM_BLENDMODES];
    };

    VkCommandPool vkcmdpool;

    srevk_FIFdata framesinflight[SREVK_FRAMES_IN_FLIGHT];
    srevk_Swapchain vkswapchain; // All swapchain info, cache create info, which also stores the current swapchain
    VkSurfaceKHR vksurface;

    struct srevk_InstanceFunctions instfuncs;
    struct srevk_DeviceFunctions devfuncs;
} srevk_Instance;

SRE_CAPI_BEGIN

VkShaderModule srevk_createshader_d1vs(const srevk_Instance* inst, PFN_vkCreateShaderModule PvkCreateShaderModule);
VkShaderModule srevk_createshader_d2vs(const srevk_Instance* inst, PFN_vkCreateShaderModule PvkCreateShaderModule);
VkShaderModule srevk_createshader_fs(const srevk_Instance* inst, PFN_vkCreateShaderModule PvkCreateShaderModule);

extern const char* __SREVK_STR_RES(VkResult vr);
extern VkBool32 VKAPI_CALL srevk_debugreportcallback(
    VkDebugReportFlagsEXT                       flags,
    VkDebugReportObjectTypeEXT                  objectType,
    uint64_t                                    object,
    size_t                                      location,
    int32_t                                     messageCode,
    const char*                                 pLayerPrefix,
    const char*                                 pMessage,
    void*                                       pUserData);

extern VkBool32 VKAPI_CALL srevk_debugutilscallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT      messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT             messageTypes,
    const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
    void*                                       pUserData);

// Rendering interface

extern void srevk_draw1(void* _inst, const sre_RenderInstance1* instances, size_t instance_count);
extern void srevk_draw2(void* _inst, const sre_RenderPoint* points, size_t point_count, sre_draw2primitive mode);

extern void srevk_begin(void* _inst, const float clear[4]);
extern void srevk_end(void* _inst);

extern bool srevk_resize_window(void* _inst, int w, int h);

extern void srevk_set_vsync(void* _inst, bool enable);
extern void srevk_set_texturestate(void* _inst, void* _texture);
extern void srevk_set_blendstate(void* _inst, sre_blendMode blendmode);
extern void srevk_set_camerastate(void* _inst, sre_unit x, sre_unit y);
extern void srevk_set_viewportstate(void* _inst, const sre_rect2Di* rectangle, sre_unit scale);
extern void srevk_set_scissorstate(void* _inst, const sre_rect2Di* rectangle);

extern bool srevk_texture_setup(void* _inst, void* _texture, sre_SDLpixelFormat formathint, int w, int h, sre_SDLpixelFormat* outformat);
extern bool srevk_texture_update(void* _inst, void* _texture, const sre_rect2Di* region, const void* pixels, int pitch);
extern void srevk_texture_destroy(void* _inst, void* _texture);

//  Memory and buffer management

#define srevkbuffer_init(buf, _usage, _memoryindex) *(buf) = (srevk_buffer){ .usage = _usage, .memoryindex = _memoryindex }
extern void srevkbuffer_end(srevk_Instance* inst, srevk_buffer* buf);
extern bool srevkbuffer_add(srevk_Instance* inst, srevk_buffer* buf, const void* data, VkDeviceSize size);

//

extern void srevk_flush_destroyqueue(srevk_Instance* inst);
extern void srevk_push_destroyqueue(srevk_Instance* inst, void* handle, void* pfndestroy);
extern void srevk_pushimagecopy(srevk_Texture* texture, const VkBufferImageCopy* copy);

//

SRE_CAPI_END

#endif