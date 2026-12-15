from pathlib import Path
s=Path('../../gpu/shadps4/shader_recompiler/resource.h').read_text()
s=s[s.index('using SharpLocation'):s.index('static_assert(sizeof(SharpFetch')]
for n in range(3):
 t=s
 if n:
  t=t.replace('u8 contiguous_words{};', '''u8 contiguous_words{};
    u8 valid_prefix_plus_one{};''').replace('contiguous_words = 0;', '''contiguous_words = 0;
        valid_prefix_plus_one = 1;
        for (const auto pos : offsets) {
            if (pos == UNKNOWN_LOCATION) break;
            ++valid_prefix_plus_one;
        }''')
  a=t.index('        u8 mask = load_mask;')
  b=t.index('        std::memcpy(out, out_dw',a)
  body='''        if (valid_prefix_plus_one) {
            if (valid_prefix_plus_one <= num_dwords) return false;
        } else {
            for (u32 i = 0; i < num_dwords; ++i)
                if (offsets[i] == UNKNOWN_LOCATION) return false;
        }
        std::array<u32, num_dwords> out_dw;
        for (u32 i = 0; i < num_dwords; ++i) {
            const bool load = (load_mask >> i) & 1u;
            const u32* src = load ? flatbuf + offsets[i] : &immediates[i];
            out_dw[i] = *src;
        }
'''
  if n==2:
   body=body.replace('        std::array<u32, num_dwords> out_dw;', '''        constexpr unsigned all = (1u << num_dwords) - 1;
        if ((load_mask & all) == 0) {
            std::memcpy(out, immediates.data(), num_dwords * sizeof(u32));
            return true;
        }
        std::array<u32, num_dwords> out_dw;
        if ((load_mask & all) == all) {
            for (u32 i = 0; i < num_dwords; ++i) out_dw[i] = flatbuf[offsets[i]];
        } else''')
  t=t[:a]+body+t[b:]
 Path('sharp%d.h'%n).write_text('namespace S%d { using Shader::SharpRun;\n'%n+t+'}\n')
