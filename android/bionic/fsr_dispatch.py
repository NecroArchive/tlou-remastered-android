"""Generate hidden Vulkan C entry points for the statically linked FidelityFX SDK.

A physical device obtained directly from an Android HAL is not a system loader
handle. Forward C calls through the same instance/device table as Vulkan-Hpp.
The ELF audit rejects new SDK imports that aren't covered by this list.
"""
from pathlib import Path
import sys
import xml.etree.ElementTree as ET

# Core entry points imported by FSR-Vulkan, including optional profiling.
COMMANDS = """
vkAllocateDescriptorSets vkAllocateMemory vkBindBufferMemory vkBindImageMemory
vkCmdBindDescriptorSets vkCmdBindPipeline vkCmdClearColorImage vkCmdCopyBuffer
vkCmdCopyBufferToImage vkCmdCopyImage vkCmdDispatch vkCmdDispatchIndirect
vkCmdFillBuffer vkCmdPipelineBarrier vkCmdResetQueryPool vkCmdWriteTimestamp
vkCreateBuffer vkCreateBufferView vkCreateComputePipelines vkCreateDescriptorPool
vkCreateDescriptorSetLayout vkCreateImage vkCreateImageView vkCreatePipelineLayout
vkCreateQueryPool vkCreateSampler vkCreateShaderModule vkDestroyBuffer
vkDestroyBufferView vkDestroyDescriptorPool vkDestroyDescriptorSetLayout
vkDestroyImage vkDestroyImageView vkDestroyPipeline vkDestroyPipelineLayout
vkDestroyQueryPool vkDestroySampler vkDestroyShaderModule vkDeviceWaitIdle
vkEnumerateDeviceExtensionProperties vkFlushMappedMemoryRanges vkFreeDescriptorSets
vkFreeMemory vkGetBufferMemoryRequirements vkGetDeviceProcAddr vkGetImageMemoryRequirements
vkGetPhysicalDeviceFeatures vkGetPhysicalDeviceFeatures2 vkGetPhysicalDeviceFormatProperties
vkGetPhysicalDeviceMemoryProperties vkGetPhysicalDeviceProperties vkGetPhysicalDeviceProperties2
vkGetPhysicalDeviceQueueFamilyProperties vkGetQueryPoolResults vkMapMemory
vkResetDescriptorPool vkUnmapMemory vkUpdateDescriptorSets
""".split()


def generate(registry):
    commands = {c.findtext("proto/name"): c for c in ET.parse(registry).findall("commands/command")
                if "vulkan" in c.get("api", "vulkan").split(",")}
    yield '#include "video_core/renderer_vulkan/vk_common.h"'
    yield '#include <type_traits>'
    yield 'extern "C" __attribute__((visibility("hidden"))) const char* TlouMissingFsrProc() {'
    for name in COMMANDS:
        yield f'    if (!VULKAN_HPP_DEFAULT_DISPATCHER.{name}) return "{name}";'
    yield '    return nullptr;'
    yield '}'
    for name in COMMANDS:
        cmd = commands[name]
        result = cmd.findtext("proto/type")
        params = [p for p in cmd.findall("param") if "vulkan" in p.get("api", "vulkan").split(",")]
        decl = ", ".join("".join(p.itertext()) for p in params)
        args = ", ".join(p.findtext("name") for p in params)
        yield f'extern "C" __attribute__((visibility("hidden"))) VKAPI_ATTR {result} VKAPI_CALL {name}({decl}) {{'
        yield f'    return VULKAN_HPP_DEFAULT_DISPATCHER.{name}({args});'
        yield '}'
        yield f'static_assert(std::is_same_v<decltype(&{name}), PFN_{name}>);'


if __name__ == "__main__":
    Path(sys.argv[2]).write_text("\n".join(generate(sys.argv[1])) + "\n")
