from pathlib import Path
p=Path('../../gpu/shadps4/video_core/buffer_cache/tlou_packed_ranges.h')
s=p.read_text().replace('class PackedRanges','class DualRanges')
s=s.replace('mutable std::array<std::atomic<U>,4096> entries{};', '''struct Pair {
        std::atomic<U> clean{}, modified{};
        void clear() {
            clean.store(0,std::memory_order_release);
            modified.store(0,std::memory_order_release);
        }
    };
    mutable std::array<Pair,4096> entries{};''').replace('.store(0,std::memory_order_release);','.clear();').replace('clean.clear();','clean.store(0,std::memory_order_release);').replace('modified.clear();','modified.store(0,std::memory_order_release);')
a=s.index('        const U word=')
b=s.index('        std::shared_lock guard(lock);',a)
s=s[:a]+'''        const U first=a&65535, last=first+n-1;
        const U word=entry.clean.load(std::memory_order_acquire);
        if ((word>>32)==(tag>>32) && first>=(word&65535) && last<=((word>>16)&65535))
            return false;
        if constexpr (positive) {
            const U other=entry.modified.load(std::memory_order_acquire);
            if ((other>>32)==(tag>>32) && first<=((other>>16)&65535) && last>=(other&65535))
                return true;
        }
'''+s[b:]
s=s.replace('entry.store(tag|(clean?0:dirty)|','(clean?entry.clean:entry.modified).store(tag|').replace('dirty=U{1}<<62, ','').replace('One atomic holds valid + dirty','Each atomic holds valid')
Path('dual.h').write_text(s)
s=Path('packed.cpp').read_text()
a=s.index('struct FastWorld')
b=s.index('template<bool positive>static void verify()')
s='#include "dual.h"\n'+s[:b]+s[a:b].replace('FastWorld','DualWorld').replace('PackedRanges','DualRanges')+s[b:].replace('FastWorld w;', 'DualWorld w;').replace('FastWorld x;', 'DualWorld x;')
s=s.replace('mode==4?1:0','mode?1:0').replace('mode>=2','mode>=1').replace('std::conditional_t<(mode>=3),FastWorld,World>', 'std::conditional_t<(mode==2||mode==4),DualWorld,std::conditional_t<(mode!=0),FastWorld,World>>')
s=s.replace('if(wr)add(2);add(1);','if constexpr(mode>=3){if(wr){t.InsertRange({k,x,y},T0::Access(2));t.InsertRange({k,x,y},T0::Access(1));}else add(1);}else{if(wr)add(2);add(1);}')
Path('dual.cpp').write_text(s)
Path('dual_guard.cpp').write_text(Path('packed_guard.cpp').read_text().replace('packed.h','dual.h').replace('PackedRanges','DualRanges'))
