// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstdint>
namespace AmdGpu::Detail {
struct Pm4Route {
    std::uint32_t base{};
    bool set{}, draw{}, registers{}, pipelined{};
    // 2^22 packets per report. The two fields cannot carry.
    std::uint64_t counts{};
};
// The opcode field is exactly eight bits. A single lookup supplies both
// the register bank and the counters, even when checksums require replay.
template<class Op, class Bank>
constexpr auto Pm4Routes() {
    std::array<Pm4Route, 256> t{};
    t[unsigned(Op::SetShReg)] = {Bank::ShRegWordOffset, true, false};
    t[unsigned(Op::SetConfigReg)] = {Bank::ConfigRegWordOffset, true, false};
    t[unsigned(Op::SetUconfigReg)] = {Bank::UconfigRegWordOffset, true, false};
    t[unsigned(Op::SetContextReg)] = {Bank::ContextRegWordOffset, true, false};
    t[unsigned(Op::DrawIndex2)].draw = true;
    t[unsigned(Op::DrawIndexAuto)].draw = true;
    t[unsigned(Op::DrawIndexOffset2)].draw = true;
    for (auto& r : t) {
        r.registers = r.set || r.draw;
        r.counts = std::uint64_t(r.set) | (std::uint64_t(r.draw) << 32);
    }
    return t;
}
struct CompactRoute {
    std::uint32_t word{};
    constexpr CompactRoute() = default;
    constexpr explicit CompactRoute(Pm4Route r)
        :word(r.base | (std::uint32_t(r.set)<<16) | (std::uint32_t(r.draw)<<17) |
              (std::uint32_t(r.registers)<<18) | (std::uint32_t(r.pipelined)<<19)) {}
    constexpr std::uint32_t Base() const {return word&65535;}
    constexpr bool Set() const {return word&(1u<<16);}
    constexpr bool Registers() const {return word&(1u<<18);}
    constexpr bool Pipelined() const {return word&(1u<<19);}
    // A block has at most 2^22 packets, so the set count cannot carry.
    constexpr std::uint64_t Counts() const {return ((word>>16)&1) | (std::uint64_t((word>>17)&1)<<23);}
};
static_assert(sizeof(CompactRoute)==4);
}
