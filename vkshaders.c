
// `draw1` vertex shader:
    // glslc -o shaders_d1vs.h -fshader-stage=vert -fentry-point=D1main -mfmt=c vkshaders.hlsl
static const unsigned D1_VS[] =
#include "shaders_d1vs.h"
;

// `draw2` vertex shader:
    // glslc -o shaders_d2vs.h -fshader-stage=vert -fentry-point=D2main -mfmt=c vkshaders.hlsl
static const unsigned D2_VS[] =
#include "shaders_d2vs.h"
;

// Fragment shader:
    // glslc -o shaders_fs.h -fshader-stage=frag -fentry-point=PSmain -mfmt=c vkshaders.hlsl
static const unsigned FS[] =
#include "shaders_fs.h"
;

#include "vkinternal.h"

static VkShaderModule vk_createshader(VkDevice vkdevice, PFN_vkCreateShaderModule PvkCreateShaderModule, const unsigned code[], size_t codesize)
{
    VkShaderModuleCreateInfo createinfo = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .pCode = code,
        .codeSize = codesize
    };

    VkShaderModule module = VK_NULL_HANDLE;
    PvkCreateShaderModule(vkdevice, &createinfo, NULL, &module);
    return module;
}

VkShaderModule srevk_createshader_d1vs(const srevk_Instance* inst, PFN_vkCreateShaderModule PvkCreateShaderModule) { return vk_createshader(inst->vkdevice, PvkCreateShaderModule, D1_VS, sizeof(D1_VS)); }
VkShaderModule srevk_createshader_d2vs(const srevk_Instance* inst, PFN_vkCreateShaderModule PvkCreateShaderModule) { return vk_createshader(inst->vkdevice, PvkCreateShaderModule, D2_VS, sizeof(D2_VS)); }
VkShaderModule srevk_createshader_fs(const srevk_Instance* inst, PFN_vkCreateShaderModule PvkCreateShaderModule) { return vk_createshader(inst->vkdevice, PvkCreateShaderModule, FS, sizeof(FS)); }
