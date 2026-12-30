#pragma once
#include "core.hpp"
namespace vp {
// Cooperative deadline and native-call limit. A native already in progress cannot be interrupted.
struct TickBudget {
    Clock::time_point start{};
    int limitUs = 500, calls = 0;
    bool available() const { return calls < 2 && Clock::now() - start < std::chrono::microseconds(limitUs); }
};
struct Protection {
    uint8_t pressure = 0, tier = 0;
    Clock::time_point review{};
    void observe(bool slow, Clock::time_point now) {
        if (slow) pressure = uint8_t(std::min(24, int(pressure)+2));
        else if (pressure) --pressure;
        if (now < review) return;
        if (pressure >= 12 && tier < 2) { ++tier; review = now + 15s; }
        else if (!pressure && tier) { --tier; review = now + 15s; }
    }
};
}
