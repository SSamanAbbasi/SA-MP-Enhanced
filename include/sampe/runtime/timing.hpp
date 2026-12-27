#pragma once

#include <array>
#include <cstddef>
#include <optional>

namespace sampe::runtime {

enum class Timer : std::size_t { game, non_clipped, pause_mode, script, count };

// One instance per game session, driven on the simulation thread. The engine
// selects which clocks advance and supplies their already-scaled deltas.
class TimerDeltas {
public:
    // An invalid input leaves all clocks untouched. The caller owns fallback.
    [[nodiscard]] std::optional<int> advance(Timer timer, double milliseconds) noexcept;
    void reset() noexcept { fractions_.fill(0.0); }

private:
    std::array<double, static_cast<std::size_t>(Timer::count)> fractions_{};
};

} // namespace sampe::runtime
