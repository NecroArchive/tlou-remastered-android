from pathlib import Path
s=Path('pm4.cpp').read_text()
s='#include "video_core/renderer_vulkan/tlou_access_memo.h"\n'+s
s=s.replace('constexpr int variant=mode<=2?0:mode-2;', 'constexpr int variant=mode==4?1:0;')
s=s.replace(' B t;Memo',' Vulkan::Detail::AccessRangeMemo exact; B t;Memo')
s=s.replace('if(wr)add(2);add(1);','''if constexpr(mode>=3){
    exact.Record(k,x,y,epoch,wr?3:1,[&](unsigned a){t.InsertRange({k,x,y},T0::Access(a));});
   }else {if(wr)add(2);add(1);}''')
s=s.replace('2622','2623')
Path('combined.cpp').write_text(s)
