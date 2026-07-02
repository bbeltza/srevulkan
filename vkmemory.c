#include "vkinternal.h"

#include <string.h>
#include <assert.h>

extern void srevkbuffer_end(srevk_Instance* inst, srevk_buffer* buf) {
    VkResult vr;
    if (buf->pos > 0) {
        VkDeviceSize flush_alignment = inst->memindices.flush_alignment;
        if (flush_alignment) {
            VkMappedMemoryRange range = {
                .sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
                .memory = buf->vkmemory,
                .offset = 0,
                .size = (buf->pos / (flush_alignment - 1) + 1) * flush_alignment
            };
            range.size = buf->memoryrequirements.size < range.size ? range.size : buf->memoryrequirements.size;

            SREVK_CALLV(inst->devfuncs.vkFlushMappedMemoryRanges(inst->vkdevice, 1, &range));
        }
        buf->pos = 0;
    }
}

extern bool srevkbuffer_add(srevk_Instance* inst, srevk_buffer* buf, const void* data, VkDeviceSize size)
{
    bool resized = false;
    if (buf->pos + size > buf->memoryrequirements.size) {
        resized = true;
        
        if (buf->mappedmem) {
            // Garbage values in those? Forgot to call the srevkbuffer_init macro??¿¿
            assert(buf->vkbuffer != VK_NULL_HANDLE);
            assert(buf->vkmemory != VK_NULL_HANDLE);

            inst->devfuncs.vkUnmapMemory(inst->vkdevice, buf->vkmemory);

            // These SHOULD be queued
            srevk_push_destroyqueue(inst, (void*)buf->vkbuffer, inst->devfuncs.vkDestroyBuffer);
            srevk_push_destroyqueue(inst, (void*)buf->vkmemory, inst->devfuncs.vkFreeMemory);

            buf->pos = 0;
            buf->mappedmem = NULL;
            buf->vkbuffer = VK_NULL_HANDLE;
            buf->vkmemory = VK_NULL_HANDLE;
        }

        VkResult vr;
        VkDeviceSize newsize = (buf->memoryrequirements.size + size)*2;
        VkBufferCreateInfo createinfo = {
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = newsize,
            .usage = buf->usage,
            .queueFamilyIndexCount = 1,
            .pQueueFamilyIndices = &inst->queuefamily
        };

        SREVK_CALLV(inst->devfuncs.vkCreateBuffer(inst->vkdevice, &createinfo, NULL, &buf->vkbuffer));
        inst->devfuncs.vkGetBufferMemoryRequirements(inst->vkdevice, buf->vkbuffer, &buf->memoryrequirements);

        VkMemoryAllocateInfo allocateinfo = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
            .allocationSize = buf->memoryrequirements.size,
            .memoryTypeIndex = buf->memoryindex
        };
        SREVK_CALLV(inst->devfuncs.vkAllocateMemory(inst->vkdevice, &allocateinfo, NULL, &buf->vkmemory));
        SREVK_CALLV(inst->devfuncs.vkBindBufferMemory(inst->vkdevice, buf->vkbuffer, buf->vkmemory, 0));
        SREVK_CALLV(inst->devfuncs.vkMapMemory(inst->vkdevice, buf->vkmemory, 0, VK_WHOLE_SIZE, 0, (void**)&buf->mappedmem));
    }
    assert(buf->mappedmem != NULL);

    memcpy(buf->mappedmem + buf->pos, data, (size_t)size);
    buf->pos += size;    
    return resized;
}

extern void srevk_flush_destroyqueue(srevk_Instance* inst)
{
    assert(inst->cur_fif);

    srevk_destroyqueue* queue = &inst->cur_fif->destroy_queue;

    for (uint32_t i = 0; i < queue->size; i++) {
        srevk_destroyed* data = &queue->data[i];
        data->destructor(inst->vkdevice, data->obj, NULL);
    }
    queue->size = 0;
}

static bool srevk_pushdestroy_internal(srevk_Instance* inst, srevk_VkObject handle, srevk_PFN_DestroyObject pfndestroy, srevk_destroyqueue* destroyqueue);
extern void srevk_push_destroyqueue(srevk_Instance* inst, void* handle, void* pfndestroy) {
    if (!handle)
        return;

    assert(pfndestroy);
    assert(inst->cur_fif);
    bool result = srevk_pushdestroy_internal(inst, (srevk_VkObject)handle, (srevk_PFN_DestroyObject)pfndestroy, &inst->cur_fif->destroy_queue);
    (void)0;
}

extern void srevk_pushimagecopy(srevk_Texture* texture, const VkBufferImageCopy* copy)
{
    assert(copy);

    if (texture->copies.size >= texture->copies.capacity) {
        texture->copies.capacity *= 2;
        texture->copies.data = SREVK_REALLOC(texture->copies.data, sizeof(VkBufferImageCopy) * texture->copies.capacity);

        assert(texture->copies.capacity != 0);
    }

    texture->copies.data[texture->copies.size++] = *copy;
}

static bool srevk_pushdestroy_internal(srevk_Instance* inst, srevk_VkObject handle, srevk_PFN_DestroyObject pfndestroy, srevk_destroyqueue* destroyqueue)
{
    if (destroyqueue->size >= destroyqueue->capacity) {
        destroyqueue->capacity = destroyqueue->capacity ? destroyqueue->capacity * 3 : 2;
        destroyqueue->data = SREVK_REALLOC(destroyqueue->data, sizeof(*destroyqueue->data) * destroyqueue->capacity);
        if (!destroyqueue->data) {
            destroyqueue->capacity = 0;
            destroyqueue->size = 0;
            return false;
        }
    }

    destroyqueue->data[destroyqueue->size] = (srevk_destroyed){
        .obj = handle,
        .destructor = pfndestroy
    };
    destroyqueue->size++;
    return true;
}