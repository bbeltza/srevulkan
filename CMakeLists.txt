find_package(Vulkan REQUIRED)

project(sre_vulkan)

add_library(sre_vulkan STATIC "vkhelpers.c" "vkmemory.c" "vkmain.c" "vkshaders.c" "vkdrawing.c" "vkstate.c" "vktextures.c")

target_link_libraries(sre_vulkan PRIVATE sre)
target_link_libraries(sre_vulkan PRIVATE sre_werror)
target_include_directories(sre_vulkan INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

# Only link the vulkan headers, don't link with the static library
target_link_libraries(sre_vulkan PRIVATE Vulkan::Headers)