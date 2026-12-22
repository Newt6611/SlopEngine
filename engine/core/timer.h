#pragma once

#include <chrono>

namespace slop {

class Timer {
public:
    void Tick() {
        const auto now = std::chrono::steady_clock::now();
        delta_time_ = now - previous_tick_;
        previous_tick_ = now;
    }

    // Seconds since the previous tick, or since construction on the first tick.
    [[nodiscard]] float GetDeltaTime() const { return delta_time_.count(); }

private:
    std::chrono::steady_clock::time_point previous_tick_ = std::chrono::steady_clock::now();
    std::chrono::duration<float> delta_time_{};
};

} // namespace slop
