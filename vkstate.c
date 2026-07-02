#include "vkinternal.h"

#include <utils/mem.h>

bool srevk_resize_window(void* _inst, int w, int h)
{
    srevk_Instance* inst = _inst;
    inst->vkswapchain.info.imageExtent = (VkExtent2D){
        .width = w,
        .height = h
    };
    inst->updateswapchain = VK_TRUE;
    
    return true;
}

void srevk_set_vsync(void* _inst, bool enable)
{
    srevk_Instance* inst = _inst;
    inst->requestvsync = enable;
    inst->updateswapchain = VK_TRUE;
}
void srevk_set_texturestate(void* _inst, void* _texture)
{
    srevk_Instance* inst = _inst;
    srevk_Texture* texture = _texture ? _texture : &inst->flattexture;
    VkResult vr;

    if (texture->copies.size)
    {
        if (!inst->usecmdtransfer)
        {
            inst->usecmdtransfer = VK_TRUE;

            VkCommandBufferBeginInfo begininfo = {
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
            };
            SREVK_CALLV(inst->devfuncs.vkBeginCommandBuffer(inst->cur_fif->vkcmdtransferbuffer, &begininfo));
        }

        VkImageMemoryBarrier imgbarrier = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_SHADER_READ_BIT,
            .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
            .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
            .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = texture->vkimage,
            .subresourceRange = {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .layerCount = 1,
                .levelCount = 1
            }
        };

        inst->devfuncs.vkCmdPipelineBarrier(inst->cur_fif->vkcmdtransferbuffer, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &imgbarrier);
        inst->devfuncs.vkCmdCopyBufferToImage(inst->cur_fif->vkcmdtransferbuffer, texture->vkstagingbuffer, texture->vkimage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, texture->copies.size, texture->copies.data);

        imgbarrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        imgbarrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        imgbarrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        imgbarrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        inst->devfuncs.vkCmdPipelineBarrier(inst->cur_fif->vkcmdtransferbuffer, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0, NULL, 1, &imgbarrier);

        texture->copies.size = 0;
    }

    if (texture->vksetpoolref != inst->vkdescriptorpool)
    {
        if (inst->vkdescriptorpoolsize >= inst->vkdescriptorpoolcapacity) {
            inst->vkdescriptorpoolcapacity *= 2;
            inst->vkdescriptorpoolsize = 0;

            srevk_push_destroyqueue(inst, (void*)inst->vkdescriptorpool, inst->devfuncs.vkDestroyDescriptorPool);
            VkDescriptorPoolSize poolsizes[1] = { {
                    .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                    .descriptorCount = inst->vkdescriptorpoolcapacity
                }
            };
            VkDescriptorPoolCreateInfo createinfo = {
                .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                .maxSets = inst->vkdescriptorpoolcapacity,
                .poolSizeCount = ut_arrcount(poolsizes),
                .pPoolSizes = poolsizes
            };
            SREVK_CALLV(inst->devfuncs.vkCreateDescriptorPool(inst->vkdevice, &createinfo, NULL, &inst->vkdescriptorpool));
        }

        VkDescriptorSetAllocateInfo allocateinfo = {
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .descriptorPool = inst->vkdescriptorpool,
            .descriptorSetCount = 1,
            .pSetLayouts = &inst->vkdescriptorsetlayout
        };
        SREVK_CALLV(inst->devfuncs.vkAllocateDescriptorSets(inst->vkdevice, &allocateinfo, &texture->vkdescriptorset));

        VkDescriptorImageInfo imageinfo = {
            .sampler = VK_NULL_HANDLE,
            .imageView = texture->vkimageview,
            .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
        };
        VkWriteDescriptorSet setwrite = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = texture->vkdescriptorset,
            .dstBinding = 0,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .pImageInfo = &imageinfo
        };
        inst->devfuncs.vkUpdateDescriptorSets(inst->vkdevice, 1, &setwrite, 0, NULL);
        inst->vkdescriptorpoolsize++;
        texture->vksetpoolref = inst->vkdescriptorpool;
    }

    inst->devfuncs.vkCmdBindDescriptorSets(inst->cur_fif->vkcmdbuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, inst->vkpipelinelayout, 0, 1, &texture->vkdescriptorset, 0, NULL);
}
void srevk_set_blendstate(void* _inst, sre_blendMode blendmode)
{
    srevk_Instance* inst = _inst;
    inst->cur_blendindex = blendmode;
}
void srevk_set_camerastate(void* _inst, sre_unit x, sre_unit y)
{
    srevk_Instance* inst = _inst;
    sre_unit pos[] = { x, y };
    inst->devfuncs.vkCmdPushConstants(inst->cur_fif->vkcmdbuffer, inst->vkpipelinelayout, VK_SHADER_STAGE_VERTEX_BIT, sizeof(float[16]), sizeof(pos), pos);
}
void srevk_set_viewportstate(void* _inst, const sre_rect2Di* rectangle, sre_unit scale)
{
    srevk_Instance* inst = _inst;
    VkViewport viewport = {
        .x = (float)rectangle->x,
        .y = (float)rectangle->y,
        .width = (float)rectangle->w,
        .height = (float)rectangle->h,
        .minDepth = 0.0f,
        .maxDepth = 1.0f
    };
    const float vpmatrix[16] = { // NOTE: Slightly different than the other viewport matrices in the other drivers, involving the sign of the y matrices. Vulkan's NDCs are different
        2.0f/viewport.width, 0.0f, 0.0f, 0.0f,
        0.0f, 2.0f/viewport.height, 0.0f, 0.0f,
        0.0f, 0.0f, scale, 0.0f,
        -1.0f, -1.0f, 0.0f, 1.0f
    };

    inst->devfuncs.vkCmdPushConstants(inst->cur_fif->vkcmdbuffer, inst->vkpipelinelayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(vpmatrix), vpmatrix);
    inst->devfuncs.vkCmdSetViewport(inst->cur_fif->vkcmdbuffer, 0, 1, &viewport);

}
void srevk_set_scissorstate(void* _inst, const sre_rect2Di* rectangle)
{
    srevk_Instance* inst = _inst;
    VkRect2D rect = {
        .offset = {
            .x = rectangle->x,
            .y = rectangle->y
        },
        .extent = {
            .width = rectangle->w,
            .height = rectangle->h
        }
    };
    inst->devfuncs.vkCmdSetScissor(inst->cur_fif->vkcmdbuffer, 0, 1, &rect);
}