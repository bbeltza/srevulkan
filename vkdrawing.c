#include "vkinternal.h"

#include <utils/mem.h>
#include <utils/math.h>

#include <assert.h>

static bool vk_reset_swapchain(srevk_Instance* inst);

void srevk_begin(void* _inst, const float clear[4])
{
    VkResult vr;
    srevk_Instance* inst = _inst;
    if (inst->updateswapchain) {
        bool result = vk_reset_swapchain(inst);
        assert(result == true);
        inst->cur_fifindex = 0;
        inst->cur_fif = inst->framesinflight;
    }
    else {
        inst->cur_fif = &inst->framesinflight[inst->cur_fifindex];
        SREVK_CALLV(inst->devfuncs.vkWaitForFences(inst->vkdevice, 1, &inst->cur_fif->vkfence, VK_TRUE, UINT64_MAX));
    }

    srevk_flush_destroyqueue(inst);

    VkCommandBufferBeginInfo begininfo = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
    };

    SREVK_CALLV(inst->devfuncs.vkAcquireNextImageKHR(inst->vkdevice, inst->vkswapchain.info.oldSwapchain, UINT64_MAX, inst->cur_fif->vkimgsemaphore, VK_NULL_HANDLE, &inst->cur_frameindex));
    
    const srevk_framedata* imgdata = &inst->vkswapchain.data[inst->cur_frameindex];


    //SREVK_CALLV(inst->devfuncs.vkResetCommandPool(inst->vkdevice, inst->cur_fif->vkcmdpool, 0));
    SREVK_CALLV(inst->devfuncs.vkBeginCommandBuffer(inst->cur_fif->vkcmdbuffer, &begininfo));

    {
        VkClearValue clearvalue;
        memcpy(clearvalue.color.float32, clear, sizeof(clearvalue.color.float32));

        VkRenderPassBeginInfo passinfo = {
            .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
            .renderPass = inst->vkrenderpass, 
            .framebuffer = imgdata->vkframebuffer,
            .renderArea = {
                .extent = inst->vkswapchain.info.imageExtent
            },
            .clearValueCount = 1,
            .pClearValues = &clearvalue
        };
        inst->devfuncs.vkCmdBeginRenderPass(inst->cur_fif->vkcmdbuffer, &passinfo, VK_SUBPASS_CONTENTS_INLINE);
    }

    inst->usecmdtransfer = VK_FALSE;
}

void srevk_end(void* _inst)
{
    VkResult vr;
    srevk_Instance* inst = _inst;

    srevkbuffer_end(inst, &inst->cur_fif->draw_buffer);

    inst->devfuncs.vkCmdEndRenderPass(inst->cur_fif->vkcmdbuffer);

    VkPipelineStageFlags stagemasks[2] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT };
    VkSemaphore waitsemaphores[2] = { inst->cur_fif->vkimgsemaphore, inst->cur_fif->vktransfersemaphore };
    VkSubmitInfo submits[2];

    VkSubmitInfo* psubmits = &submits[1];
    uint32_t submitcount = 1;

    srevk_framedata* framedata = &inst->vkswapchain.data[inst->cur_frameindex];

    submits[1] = (VkSubmitInfo){
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .waitSemaphoreCount = 1,
        .signalSemaphoreCount = 1,
        .commandBufferCount = 1,
        .pWaitSemaphores = waitsemaphores,
        .pSignalSemaphores = &framedata->vkpresentsemaphore,
        .pCommandBuffers = &inst->cur_fif->vkcmdbuffer,
        .pWaitDstStageMask = stagemasks
    };
    if (inst->usecmdtransfer) {
        psubmits = &submits[0];
        submits[0] = (VkSubmitInfo){
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
            .signalSemaphoreCount = 1,
            .commandBufferCount = 1,
            .pSignalSemaphores = &inst->cur_fif->vktransfersemaphore,
            .pCommandBuffers = &inst->cur_fif->vkcmdtransferbuffer
        };

        submitcount++;
        submits[1].waitSemaphoreCount++;

        SREVK_CALLV(inst->devfuncs.vkEndCommandBuffer(inst->cur_fif->vkcmdtransferbuffer));
    }

    VkPresentInfoKHR present = {
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .swapchainCount = 1,
        .pWaitSemaphores = &framedata->vkpresentsemaphore,
        .pSwapchains = &inst->vkswapchain.info.oldSwapchain,
        .pImageIndices = &inst->cur_frameindex
    };

    SREVK_CALLV(inst->devfuncs.vkResetFences(inst->vkdevice, 1, &inst->cur_fif->vkfence));
    SREVK_CALLV(inst->devfuncs.vkEndCommandBuffer(inst->cur_fif->vkcmdbuffer));
    SREVK_CALLV(inst->devfuncs.vkQueueSubmit(inst->vkqueue, submitcount, psubmits, inst->cur_fif->vkfence));
    SREVK_CALLV(inst->devfuncs.vkQueuePresentKHR(inst->vkqueue, &present));

    inst->cur_fifindex = (++inst->cur_fifindex) % SREVK_FRAMES_IN_FLIGHT;
    inst->cur_fif = NULL;
}


void srevk_draw1(void* _inst, const sre_RenderInstance1* instances, size_t instance_count)
{
    srevk_Instance* inst = _inst;

    VkDeviceSize size = sizeof(*instances) * instance_count;
    VkDeviceSize offset;
    srevkbuffer_add(inst, &inst->cur_fif->draw_buffer, instances, size);
    offset = inst->cur_fif->draw_buffer.pos - size;

    VkPipeline pipeline = inst->vkdraw1pipelines[inst->cur_blendindex];
    inst->devfuncs.vkCmdBindPipeline(inst->cur_fif->vkcmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    inst->devfuncs.vkCmdBindVertexBuffers(inst->cur_fif->vkcmdbuffer, 0, 1, &inst->cur_fif->draw_buffer.vkbuffer, &offset);
    inst->devfuncs.vkCmdDraw(inst->cur_fif->vkcmdbuffer, 4, (uint32_t)instance_count, 0, 0);
}

void srevk_draw2(void* _inst, const sre_RenderPoint* points, size_t point_count, sre_draw2primitive mode)
{
    srevk_Instance* inst = _inst;

    VkDeviceSize size = sizeof(*points) * point_count;
    VkDeviceSize offset;
    srevkbuffer_add(inst, &inst->cur_fif->draw_buffer, points, size);
    offset = inst->cur_fif->draw_buffer.pos - size;

    inst->devfuncs.vkCmdBindPipeline(inst->cur_fif->vkcmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, inst->vkdraw2pipelines[inst->cur_blendindex][SREVK_PRIMINDEX(mode)]);
    inst->devfuncs.vkCmdBindVertexBuffers(inst->cur_fif->vkcmdbuffer, 0, 1, &inst->cur_fif->draw_buffer.vkbuffer, &offset);
    inst->devfuncs.vkCmdDraw(inst->cur_fif->vkcmdbuffer, (uint32_t)point_count, 1, 0, 0);
}

static bool vk_reset_swapchain(srevk_Instance* inst)
{
    VkResult vr;
    SREVK_CALLF(inst->devfuncs.vkQueueWaitIdle(inst->vkqueue));

    VkSurfaceCapabilitiesKHR surfacecaps;
    SREVK_CALLF(inst->instfuncs.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(inst->vkadapter, inst->vksurface, &surfacecaps));
    
    for (size_t i = 0; i < inst->vkswapchain.info.minImageCount; i++) {
        srevk_framedata* data = &inst->vkswapchain.data[i];
        inst->devfuncs.vkDestroyFramebuffer(inst->vkdevice, data->vkframebuffer, NULL);
        inst->devfuncs.vkDestroyImageView(inst->vkdevice, data->vkimgview, NULL);
    }

    const uint32_t preferred_imgcount = 3; // 3 for triple buffering, 2 for only double buffering
                                        // Triple buffering seems to work best, so leave it like that, as shown in here:
                                            // https://docs.vulkan.org/samples/latest/samples/performance/swapchain_images/README.html
                                        // Also note that it isn't guaranteed that this amount of images will be supported, hence the `ut_clamp` call below
    uint32_t surfaceimgcount = ut_clamp(preferred_imgcount, surfacecaps.minImageCount, surfacecaps.maxImageCount);

    
    inst->vkswapchain.info.presentMode = inst->requestvsync ? inst->vsyncpresentmode : VK_PRESENT_MODE_IMMEDIATE_KHR;
    if (inst->vkswapchain.info.minImageCount != surfaceimgcount) {    
        //sre_log("%u [ %u - %u ]", surfaceimgcount, surfacecaps.minImageCount, surfacecaps.maxImageCount);
        inst->vkswapchain.info.minImageCount = surfaceimgcount;
    }

    if (~surfacecaps.currentExtent.width && ~surfacecaps.currentExtent.height) {
        inst->vkswapchain.info.imageExtent = surfacecaps.currentExtent;
    }
    else {
        (void)0;
        assert(inst->vkswapchain.info.imageExtent.width && inst->vkswapchain.info.imageExtent.height);
    }

    VkSwapchainKHR vkswapchain = VK_NULL_HANDLE;
    SREVK_CALLF(inst->devfuncs.vkCreateSwapchainKHR(inst->vkdevice, &inst->vkswapchain.info, NULL, &vkswapchain));

    if (inst->vkswapchain.info.oldSwapchain) {
        inst->devfuncs.vkDestroySwapchainKHR(inst->vkdevice, inst->vkswapchain.info.oldSwapchain, NULL);
    }

    {
        uint32_t imagecount = 0;
        SREVK_CALLF(inst->devfuncs.vkGetSwapchainImagesKHR(inst->vkdevice, vkswapchain, &imagecount, NULL));

        if (imagecount != inst->vkswapchain.size)
        {
            for (size_t i = imagecount; i < inst->vkswapchain.size; i++) { // Only runs when (`imagecount` < inst->vkswapchain.size)
                inst->devfuncs.vkDestroySemaphore(inst->vkdevice, inst->vkswapchain.data[i].vkpresentsemaphore, NULL);
            }

            inst->vkswapchain.data = SREVK_REALLOC(inst->vkswapchain.data, imagecount * sizeof(*inst->vkswapchain.data));
            if (!inst->vkswapchain.data)
                return false;

            
            for (size_t i = inst->vkswapchain.size; i < imagecount; i++) {
                VkSemaphoreCreateInfo createinfo = {
                    .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
                    .flags = 0
                };
                SREVK_CALLF(inst->devfuncs.vkCreateSemaphore(inst->vkdevice, &createinfo, NULL, &inst->vkswapchain.data[i].vkpresentsemaphore));
            }
            
            inst->vkswapchain.size = imagecount;
        }

        ut_dynsalloc(VkImage, vkimages, imagecount);
        SREVK_CALLF(inst->devfuncs.vkGetSwapchainImagesKHR(inst->vkdevice, vkswapchain, &imagecount, vkimages));
        for (uint32_t i = 0; i < imagecount; i++) {
            VkImage vkimage = vkimages[i];
            srevk_framedata* data = &inst->vkswapchain.data[i];

            {
                VkImageViewCreateInfo createinfo = {
                    .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                    .image = vkimage,
                    .viewType = VK_IMAGE_VIEW_TYPE_2D,
                    .format = inst->vkswapchain.info.imageFormat,
                    .components.r = VK_COMPONENT_SWIZZLE_IDENTITY,
                    .components.g = VK_COMPONENT_SWIZZLE_IDENTITY,
                    .components.b = VK_COMPONENT_SWIZZLE_IDENTITY,
                    .components.a = VK_COMPONENT_SWIZZLE_IDENTITY,
                    .subresourceRange = {
                        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT ,
                        .baseMipLevel = 0,
                        .levelCount = 1,
                        .baseArrayLayer = 0,
                        .layerCount = 1
                    }
                };
                SREVK_CALLF(inst->devfuncs.vkCreateImageView(inst->vkdevice, &createinfo, NULL, &data->vkimgview));
            }

            {
                VkFramebufferCreateInfo createinfo = {
                    .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
                    .renderPass = inst->vkrenderpass,
                    .attachmentCount = 1,
                    .pAttachments = &data->vkimgview,
                    .width = inst->vkswapchain.info.imageExtent.width,
                    .height = inst->vkswapchain.info.imageExtent.height,
                    .layers = inst->vkswapchain.info.imageArrayLayers
                };
                SREVK_CALLF(inst->devfuncs.vkCreateFramebuffer(inst->vkdevice, &createinfo, NULL, &data->vkframebuffer));
            }
        }
    }

    inst->vkswapchain.info.oldSwapchain = vkswapchain;
    inst->updateswapchain = VK_FALSE;

    return true;
}