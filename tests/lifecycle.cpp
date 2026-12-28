// VicePresence 0.7.2: the tick gate of src/lifecycle.hpp (shutdown vs. a late ViceHook tick).
// Meant for ThreadSanitizer and AddressSanitizer (Linux):
//   g++ -std=c++17 -g -O1 -fsanitize=thread -Isrc tests/lifecycle.cpp -o /tmp/vp-life && /tmp/vp-life
//   g++ -std=c++17 -g -O1 -fsanitize=address,undefined -Isrc tests/lifecycle.cpp -o /tmp/vp-life && /tmp/vp-life
// A callback that touched the state after shutdown freed it would be reported by the sanitizer.
// Negative control (expected to FAIL under ASan, proves the test can see the bug):
//   g++ -std=c++17 -g -O1 -fsanitize=address -DVP_LIFECYCLE_NO_GATE -Isrc tests/lifecycle.cpp -o /tmp/vp-life-nc && /tmp/vp-life-nc
#include "lifecycle.hpp"
#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>
using namespace vp;
static int checks = 0, failures = 0;
#define CHECK(...) do { ++checks; if (!(__VA_ARGS__)) { ++failures; std::cerr << "FAIL " << __LINE__ << ": " << #__VA_ARGS__ << "\n"; } } while (0)
struct FakeState { long ticks = 0; char data[256]{}; };
static TickGate gate;
// The plugin's callback shape: gate first, state only when admitted.
static bool tick(void* user) {
#ifndef VP_LIFECYCLE_NO_GATE
    TickGate::Scope scope(gate, user);
    if (!scope.in) return false;
#else // negative control only: without the gate ASan must report a heap-use-after-free below
    if (!user) return false;
#endif
    auto* s = static_cast<FakeState*>(user);
    ++s->ticks; s->data[s->ticks % 256] = char(s->ticks);
    return true;
}
int main() {
    { // closed gate, open gate, stale registration
        FakeState a, b;
        CHECK(!tick(&a));
        gate.open(&a); CHECK(tick(&a)); CHECK(!tick(&b)); CHECK(!tick(nullptr));
        CHECK(gate.close(std::chrono::milliseconds(10))); CHECK(!tick(&a));
        gate.open(&b); CHECK(!tick(&a)); CHECK(tick(&b)); // a tick of the old registration never reaches the new state
        CHECK(gate.close(std::chrono::milliseconds(10)));
        CHECK(gate.inside.load() == 0);
    }
    { // a tick thread keeps calling while shutdown closes the gate and frees the state
        long admittedAfterClose = 0, admitted = 0, rejected = 0;
        for (int round = 0; round < 200; ++round) {
            auto* s = new FakeState;
            gate.open(s);
            std::atomic_bool closed{false}, go{false};
            std::thread ticker([&] {
                while (!go.load()) {}
                // Keeps ticking until 100 ticks after close() returned have been tried, so every round
                // has late ticks whatever the timing (with -O2 2000 fixed ticks could all end before close()).
                for (int after = 0; after < 100;) {
                    const bool wasClosed = closed.load();
                    if (tick(s)) { ++admitted; if (wasClosed) ++admittedAfterClose; } else ++rejected; // 's' is only read as a pointer value
                    if (wasClosed) ++after;
                }
            });
            go.store(true);
            std::this_thread::sleep_for(std::chrono::microseconds(50 + round % 7 * 20));
            const bool idle = gate.close(std::chrono::milliseconds(2000));
            closed.store(true);
            CHECK(idle);
            if (idle) delete s; // what vise_plugin_shutdown does; a later tick must not touch it
            ticker.join();
            if (!idle) delete s;
        }
        CHECK(admittedAfterClose == 0);
        CHECK(rejected > 0);
        std::cout << "gate race: 200 rounds, admitted " << admitted << ", rejected " << rejected << ", admitted after close " << admittedAfterClose << "\n";
    }
    { // shutdown while a tick is stuck inside: bounded wait, then the state is kept (not freed)
        FakeState s; gate.open(&s);
        std::atomic_bool release{false}, entered{false};
        std::thread stuck([&] { TickGate::Scope scope(gate, &s); entered.store(true); while (!release.load()) std::this_thread::sleep_for(std::chrono::milliseconds(1)); });
        while (!entered.load()) std::this_thread::yield();
        auto t0 = std::chrono::steady_clock::now();
        const bool idle = gate.close(std::chrono::milliseconds(50));
        auto waited = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        CHECK(!idle); CHECK(waited >= 50 && waited < 1000);
        release.store(true); stuck.join();
        CHECK(gate.close(std::chrono::milliseconds(10)) && gate.inside.load() == 0);
        std::cout << "stuck tick: close() gave up after " << waited << " ms and kept the state\n";
    }
    std::cout << (failures ? "FAIL " : "PASS ") << (checks - failures) << "/" << checks << "\n";
    return failures ? 1 : 0;
}
