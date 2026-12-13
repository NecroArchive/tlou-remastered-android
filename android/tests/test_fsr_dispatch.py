"""Android FSR must call the renderer's driver even with a direct Vulkan HAL."""
import importlib.util
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("fsr_dispatch", ROOT/"android/bionic/fsr_dispatch.py")
dispatch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(dispatch)


class FsrDispatchTest(unittest.TestCase):
    def test_device_and_instance_calls_are_covered(self):
        names = set(dispatch.COMMANDS)
        self.assertEqual(len(names), len(dispatch.COMMANDS))
        self.assertTrue({"vkGetPhysicalDeviceProperties", "vkGetPhysicalDeviceProperties2",
                         "vkGetPhysicalDeviceFeatures2", "vkGetPhysicalDeviceQueueFamilyProperties",
                         "vkGetPhysicalDeviceFormatProperties", "vkGetPhysicalDeviceMemoryProperties",
                         "vkCreateImage", "vkAllocateMemory", "vkBindImageMemory",
                         "vkGetDeviceProcAddr", "vkDestroyImage", "vkFreeMemory"} <= names)

    def test_registry_generation_preserves_abi_and_guards_calls(self):
        xml = "<registry><commands>" + "".join(
            f"<command><proto><type>void</type> <name>{name}</name></proto>"
            "<param><type>VkDevice</type> <name>device</name></param>"
            "<param api='vulkansc'><type>int</type> <name>scOnly</name></param>"
            "<param>const <type>char</type>* <name>value</name></param></command>"
            for name in dispatch.COMMANDS) + "</commands></registry>"
        with tempfile.TemporaryDirectory() as root:
            registry = Path(root)/"vk.xml"
            registry.write_text(xml)
            source = "\n".join(dispatch.generate(registry))
        self.assertNotIn("scOnly", source)
        for name in dispatch.COMMANDS:
            self.assertIn(f"if (!VULKAN_HPP_DEFAULT_DISPATCHER.{name})", source)
            self.assertIn(f"{name}(VkDevice device, const char* value)", source)
            self.assertIn(f"return VULKAN_HPP_DEFAULT_DISPATCHER.{name}(device, value);", source)
            self.assertIn(f"PFN_{name}>", source)
