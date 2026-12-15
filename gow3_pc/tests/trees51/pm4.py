from pathlib import Path
s=Path('../../gpu/shadps4/video_core/amdgpu/regs.h').read_text()
Path('dirty.inc').write_text('struct Regs {\n'+s[s.index('    static constexpr u32 NumRegs'):s.index('    static constexpr u32 ShRegWordOffset')]+ '    static constexpr u32 ShRegWordOffset = 0x2C00;\n};\n'+s[s.index("struct RegDirty {"):s.index("    template <typename T>",s.index("struct RegDirty {"))]+s[s.index('    void Clear()',s.index('struct RegDirty {')):s.index('struct RegDelta')])
s=Path('parallel.cpp').read_text().replace('#include "sharp.inc"','#include "sharp.inc"\n#include "pm4.inc"').replace('Descs<variant>', 'CmdStream pm(light,f.ranges[width].x%8388608==108?0:unsigned(f.ids[0]%3+1),f.cmds);\n Descs<0>').replace('  if(i%24==0)','  sum+=pm.step<variant>(i,light);\n  if(i%24==0)').replace('digest=sum+consumer+t.Size();','digest=sum+consumer+t.Size()+pm.finish<variant>();').replace('testfetch<Buf,4>();','checkpm();testfetch<Buf,4>();')
s=s.replace('unsigned count,cmds;', 'unsigned count,cmds,pattern_id;').replace('cmds=light?', 'pattern_id=pattern;cmds=light?').replace('f.ranges[width].x%8388608==108?0:unsigned(f.ids[0]%3+1)','f.pattern_id')
s=s.replace('for(U p=0;p<4096;++p){w.add','for(U p=0;p<4096;++p){if(p%7>=2 && limit==25)continue;w.add')
Path('pm4.cpp').write_text(s)
