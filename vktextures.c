#include "vkinternal.h"

#include <string.h>
#define BYTES_PER_PIXEL 4

bool srevk_texture_setup(void* _inst, void* _texture, sre_SDLpixelFormat formathint, int w, int h, sre_SDLpixelFormat* outformat)
{
    srevk_Instance* inst = _inst;
    srevk_Texture* texture = _texture;

    VkResult vr;
    VkImageCreateInfo imgcreateinfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = VK_FORMAT_R8G8B8A8_UNORM,
        .extent = { w, h, 1 },
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED
    };
    SREVK_CALLF(inst->devfuncs.vkCreateImage(inst->vkdevice, &imgcreateinfo, NULL, &texture->vkimage));

    VkMemoryRequirements memrequirements;
    inst->devfuncs.vkGetImageMemoryRequirements(inst->vkdevice, texture->vkimage, &memrequirements);

    VkMemoryAllocateInfo allocateinfo = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = memrequirements.size,
        .memoryTypeIndex = inst->memindices.devicelocal
    };
    SREVK_CALLF(inst->devfuncs.vkAllocateMemory(inst->vkdevice, &allocateinfo, NULL, &texture->vkmemory));

    imgcreateinfo.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    imgcreateinfo.initialLayout = VK_IMAGE_LAYOUT_PREINITIALIZED;
    allocateinfo.memoryTypeIndex = inst->memindices.hostvisible;
    VkBufferCreateInfo bufcreateinfo = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = memrequirements.size,
        .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT
    };

    SREVK_CALLF(inst->devfuncs.vkCreateBuffer(inst->vkdevice, &bufcreateinfo, NULL, &texture->vkstagingbuffer));
    SREVK_CALLF(inst->devfuncs.vkAllocateMemory(inst->vkdevice, &allocateinfo, NULL, &texture->vkstagingmemory));

    SREVK_CALLF(inst->devfuncs.vkBindImageMemory(inst->vkdevice, texture->vkimage, texture->vkmemory, 0));
    SREVK_CALLF(inst->devfuncs.vkBindBufferMemory(inst->vkdevice, texture->vkstagingbuffer, texture->vkstagingmemory, 0));

    VkImageViewCreateInfo viewcreateinfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = texture->vkimage,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = VK_FORMAT_R8G8B8A8_UNORM,
        .components = { VK_COMPONENT_SWIZZLE_IDENTITY },
        .subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .subresourceRange.layerCount = 1,
        .subresourceRange.levelCount = 1
    };
    SREVK_CALLF(inst->devfuncs.vkCreateImageView(inst->vkdevice, &viewcreateinfo, NULL, &texture->vkimageview));

    texture->vkdescriptorset = VK_NULL_HANDLE;
    texture->vksetpoolref = VK_NULL_HANDLE;
    texture->rowsize = BYTES_PER_PIXEL * w;
    texture->width = w;
    texture->copies.capacity = 1;
    texture->copies.size = 0;
    texture->copies.data = SREVK_ALLOC(texture->copies.capacity * sizeof(*texture->copies.data));
    *outformat = SDL_PIXELFORMAT_RGBA32;
    srevk_pushimagecopy(texture, &(VkBufferImageCopy){
        .imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .imageSubresource.layerCount = 1,
        .imageExtent = { w, h, 1 }
    });
    return true;
}
bool srevk_texture_update(void* _inst, void* _texture, const sre_rect2Di* region, const void* pixels, int pitch)
{
    srevk_Instance* inst = _inst;
    srevk_Texture* texture = _texture;

    VkResult vr;

    const uint8_t* data = pixels;
    uint8_t* mapped = NULL;
    VkDeviceSize offset = region->x * BYTES_PER_PIXEL + region->y * texture->rowsize;
    SREVK_CALLF(inst->devfuncs.vkMapMemory(inst->vkdevice, texture->vkstagingmemory, offset, texture->rowsize * region->h, 0, (void**)&mapped));
        for (int i = 0; i < region->h; i++) {
            memcpy(mapped, data, pitch);
            mapped += texture->rowsize;
            data += pitch;
        }
    inst->devfuncs.vkUnmapMemory(inst->vkdevice, texture->vkstagingmemory);

    srevk_pushimagecopy(texture, &(VkBufferImageCopy){
        .bufferOffset = offset,
        .bufferRowLength = texture->width,
        .bufferImageHeight = 0,
        .imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .imageSubresource.layerCount = 1,
        .imageOffset = {
            region->x, region->y, 0
        },
        .imageExtent = {
            region->w, region->h, 1
        }
    });
    return true;
}
void srevk_texture_destroy(void* _inst, void* _texture)
{
    srevk_Instance* inst = _inst;
    srevk_Texture* texture = _texture;

    VkResult vr;
    SREVK_CALLV(inst->devfuncs.vkQueueWaitIdle(inst->vkqueue));

    inst->devfuncs.vkDestroyImageView(inst->vkdevice, texture->vkimageview, NULL);
    inst->devfuncs.vkDestroyImage(inst->vkdevice, texture->vkimage, NULL);
    inst->devfuncs.vkDestroyBuffer(inst->vkdevice, texture->vkstagingbuffer, NULL);
    inst->devfuncs.vkFreeMemory(inst->vkdevice, texture->vkmemory, NULL);
    inst->devfuncs.vkFreeMemory(inst->vkdevice, texture->vkstagingmemory, NULL);
}