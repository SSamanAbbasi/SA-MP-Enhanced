#include "sampe/runtime/timing.hpp"

#include <cmath>
#include <iostream>
#include <limits>

using sampe::runtime::Timer;
using sampe::runtime::TimerDeltas;

int main() {
    TimerDeltas clock;
    for (const int fps : {25, 30, 60, 75, 120, 144, 240, 1000, 2000}) {
        clock.reset();
        const double delta = 1000.0 / fps;
        int truncated = 0, corrected = 0;
        for (int frame = 1; frame <= 60 * fps; ++frame) {
            const auto elapsed = clock.advance(Timer::game, delta);
            if (!elapsed) return 1;
            truncated += static_cast<int>(delta);
            corrected += *elapsed;
            const double expected = 1000.0 * frame / fps;
            if (std::abs(corrected - expected) > 1.000001) return 2;
        }
        std::cout << fps << " fps, 60 s: truncated=" << truncated
                  << " ms, carried=" << corrected << " ms\n";
        if ((fps == 60 && truncated != 57600) || (fps == 2000 && truncated != 0)) return 3;
    }

    clock.reset();
    for (auto channel : {Timer::game, Timer::non_clipped, Timer::script, Timer::pause_mode})
        if (clock.advance(channel, 0.75) != 0) return 4;
    for (int i = 0; i < 100; ++i)
        if (clock.advance(Timer::pause_mode, 10.0) != 10) return 5;
    if (clock.advance(Timer::game, 0.0) != 0 || clock.advance(Timer::game, 0.25) != 1)
        return 6;

    using Limits = std::numeric_limits<double>;
    const double maximum = std::numeric_limits<int>::max();
    for (double invalid : {-0.1, Limits::infinity(), Limits::quiet_NaN(), maximum + 1, maximum + 0.5})
        if (clock.advance(Timer::script, invalid)) return 7;
    if (clock.advance(Timer::count, 1.0) || clock.advance(Timer::script, 0.25) != 1) return 8;
    clock.reset();
    if (clock.advance(Timer::non_clipped, 0.25) != 0) return 9;

    // Mixed fractional frame durations checked against an integer tick reference.
    int ticks = 0, total = 0;
    for (int i = 0; i < 100000; ++i) {
        const int frame = 1 + (i * 13) % 521;
        ticks += frame;
        const auto step = clock.advance(Timer::game, frame / 16.0);
        if (!step || (total += *step) != ticks / 16) return 10;
    }
    return 0;
}
