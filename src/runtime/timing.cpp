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

} // namespace sampe::runtime
