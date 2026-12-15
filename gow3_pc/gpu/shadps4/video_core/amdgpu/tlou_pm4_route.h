// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstdint>
namespace AmdGpu::Detail {
struct Pm4Route {
    std::uint32_t base{};
    bool set{}, draw{};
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
    return t;
}
}
