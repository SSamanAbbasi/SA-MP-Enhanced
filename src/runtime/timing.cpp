#include "sampe/runtime/timing.hpp"

#include <cmath>
#include <limits>

namespace sampe::runtime {

std::optional<int> TimerDeltas::advance(Timer timer, double milliseconds) noexcept {
    const auto index = static_cast<std::size_t>(timer);
    constexpr int max_delta = std::numeric_limits<int>::max();
    if (index >= fractions_.size() || !std::isfinite(milliseconds) ||
        milliseconds < 0.0 || milliseconds >= static_cast<double>(max_delta) + 1.0)
        return std::nullopt;

    // Separate the input first so a long stall cannot swallow a saved fraction.
    const int whole = static_cast<int>(milliseconds);
    const double pending = fractions_[index] + (milliseconds - whole);
    const int carry = static_cast<int>(pending);
    if (whole > max_delta - carry) return std::nullopt;
    fractions_[index] = pending - carry;
    return whole + carry;
}

std::optional<std::uint32_t> TimerDeltas::total(Timer timer, double milliseconds) noexcept {
    if ((timer != Timer::non_clipped && timer != Timer::pause_mode) ||
        !std::isfinite(milliseconds) || milliseconds < 0.0 || milliseconds >= 8589934592.0)
        return std::nullopt;
    const auto index = static_cast<std::size_t>(timer);
    const auto whole = static_cast<std::uint64_t>(milliseconds);
    if (whole < previous_[index]) fractions_[index] = 0.0;
    const double pending = (milliseconds - static_cast<double>(whole)) + fractions_[index];
    const auto carry = static_cast<std::uint32_t>(pending);
    fractions_[index] = pending - carry;
    previous_[index] = static_cast<std::uint32_t>(whole + carry);
    return previous_[index];
}

} // namespace sampe::runtime
