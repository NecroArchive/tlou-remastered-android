from pathlib import Path
import sys
src=Path('../../gpu/shadps4/video_core/renderer_vulkan')
for n in range(3):
 for ext in ('h','cpp'):
  s=(src/('vk_barrier_tracker.'+ext)).read_text()
  if n>=1:
   if ext=='h':
    a=s.index('    constexpr static u64 NodeIndexMask')
    b=s.index('    bool IsRoot()',a)
    s=s[:a]+'''    u32 left{}, right{};
    AddressRange address_range{};
    u32 parent_color{};
    void ResetLinks() { left=right=parent_color=0; }
    void SetRed(bool red) { parent_color=(parent_color & ~1u) | u32(red); }
    bool IsRed() const { return parent_color & 1u; }
    void SetParent(u32 p) { parent_color=(p<<1) | (parent_color&1u); }
    void SetChild(u32 i,u32 p) { (i?right:left)=p; }
    u32 Parent() const { return parent_color>>1; }
    u32 Child(u32 i) const { return i?right:left; }
'''+s[b:]
   else:
    s=s.replace('.header = 0;', '.ResetLinks();').replace('!root.header','!(root.left | root.right | root.parent_color)')
  if n>=2 and ext=='cpp':
   a=s.index('    // Otherwise, check if there are any other')
   b=s.index('    if (!has_overlap)',a)
   s=s[:a]+'''    // Search from the intersected node for adjacent overlaps. A missing
    // subtree may still have a predecessor/successor above this node.
    bool has_overlap=false;
    if (range.range_start < node.address_range.range_start) {
        u32 p=node.Child(0);
        if(p) { while(nodes[p].Child(1)) p=nodes[p].Child(1); }
        else {
            u32 prev=node_index;
            p=node.Parent();
            while(p && nodes[p].Child(0)==prev) { prev=p; p=nodes[p].Parent(); }
        }
        has_overlap=p && nodes[p].address_range.Overlaps(range);
    }
    if (!has_overlap && range.range_end > node.address_range.range_end) {
        u32 p=node.Child(1);
        if(p) { while(nodes[p].Child(0)) p=nodes[p].Child(0); }
        else {
            u32 prev=node_index;
            p=node.Parent();
            while(p && nodes[p].Child(1)==prev) { prev=p; p=nodes[p].Parent(); }
        }
        has_overlap=p && nodes[p].address_range.Overlaps(range);
    }
'''+s[b:]
  Path('tree%d.%s'%(n,ext)).write_text(s.replace('namespace Vulkan','namespace T%d'%n).replace('video_core/renderer_vulkan/vk_barrier_tracker.h','tree%d.h'%n))
