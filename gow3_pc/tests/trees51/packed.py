from pathlib import Path
s=Path('pm4.cpp').read_text()
s='#include "packed.h"\n'+s
a=s.index('struct World {')
b=s.index('template<bool positive>static void verify()')
c=s.index('#include "tree0.h"')
s=s[:b]+s[a:b].replace('struct World','struct FastWorld').replace('CleanRangeEpoch memo','VideoCore::Detail::PackedRanges memo')+s[b:c].replace('World ','FastWorld ')+s[c:]
s=s.replace('constexpr int variant=mode<=2?0:mode-2;', 'constexpr int variant=mode==4?1:0;')
s=s.replace('World w;Cache cache;', 'std::conditional_t<(mode>=3),FastWorld,World> w;Cache cache;')
s=s.replace('w.add<(', 'w.template add<(').replace('w.sub<(', 'w.template sub<(').replace('w.dirty<(', 'w.template dirty<(')
s=s.replace('2622','2623').replace('196210','194825').replace('182487','182769')
Path('packed.cpp').write_text(s)
