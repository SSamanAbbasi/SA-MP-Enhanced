#pragma once
#include "sampe/runtime/engine.hpp"

namespace sampe::runtime::sa10 {

struct Site {
    unsigned feature;
    std::uintptr_t call;
    std::uintptr_t original;
};

// Fixed GTA SA US 1.0 game calls. No offsets are accepted from input.
// Array order corresponds to the adapters in engine.cpp.
constexpr std::uintptr_t base = 0x400000;
constexpr std::array<Site, 9> sites{{
    {timers, 0x56191A, 0x821B40}, // clipped delta
    {timers, 0x561902, 0x821B40}, // non-clipped total
    {timers, 0x561C32, 0x821B40}, // pause total
    {timers, 0x46A036, 0x821B40}, // script delta
    {frames, 0x748D1F, 0x561A80}, // limiter query
    {frames, 0x748D9B, 0x619B60}, // idle dispatch
    {mouse, 0x53F417, 0x746ED0},  // CPad mouse sample
    {graphics, 0x53D7FD, 0x619450}, // world camera
    {graphics, 0x53EB6E, 0x619450}, // menu camera
}};
constexpr std::uintptr_t platform = 0xC17054;
constexpr std::uintptr_t device = 0xC97C28;
constexpr std::size_t mouse_offset = 0x1C;
using Call = std::array<unsigned char, 5>;
using Plan = std::array<Call, sites.size()>;
bool matches(const Plan& plan, unsigned features) noexcept;
Call original_call(const Site& site) noexcept;
void reset_clocks() noexcept;
void game_delta();
void non_clipped_total();
void pause_total();
void script_delta();
} // namespace sampe::runtime::sa10
