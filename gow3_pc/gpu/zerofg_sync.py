"""Apply the Android scratch-buffer synchronization fix to pinned ZeroFG 1.3."""
from pathlib import Path
import sys

source = Path(sys.argv[1]) / "src/df/df_context.cc"
original = source.read_text()
fill = "      dispatch_.cmd_fill_buffer(cmd, clean_.buffer(),"
barrier = """\
      // TLOU Android: order the camera scratch and prior indirect reads before recycling clean_.
      MemoryBarrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT |
                         VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT,
                    VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT |
                         VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT,
                    VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
"""
if original.count(fill) != 2:
    raise RuntimeError("Unexpected ZeroFG cleanup path, review synchronization")
if original.count(barrier + fill) != 2:
    if barrier in original:
        raise RuntimeError("Partial ZeroFG synchronization patch")
    source.write_text(original.replace(fill, barrier + fill))
