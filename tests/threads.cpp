// VicePresence 0.7.2: concurrency check of the diagnostics ring shared by the game thread and the
// Discord thread. Meant for ThreadSanitizer (Linux):
//   g++ -std=c++17 -g -O1 -fsanitize=thread -Ithird_party -Isrc tests/threads.cpp -o /tmp/vp-threads && /tmp/vp-threads
#include "diag.hpp"
#include <atomic>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>
using namespace vp;
static int checks = 0, failures = 0;
#define CHECK(...) do { ++checks; if (!(__VA_ARGS__)) { ++failures; std::cerr << "FAIL " << __LINE__ << ": " << #__VA_ARGS__ << "\n"; } } while (0)
static size_t lines(const std::string& s) { size_t n = 0; for (char c : s) n += c == '\n'; return n; }
int main() {
    LogRing ring; ring.on.store(true);
    std::atomic_bool done{false};
    long long slowest = 0;
    // "Game thread": never waits (push with wait=false) and measures its own worst call.
    std::thread game([&] {
        for (int i = 0; i < 200000; ++i) {
            auto t0 = std::chrono::steady_clock::now();
            ring.push("tick " + std::to_string(i), false);
            slowest = std::max<long long>(slowest, std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count());
        }
        done.store(true);
    });
    // "Discord thread": drains in batches and also logs with wait=true.
    size_t maxBatch = 0, drained = 0;
    std::thread worker([&] {
        while (!done.load()) {
            ring.push("worker", true);
            auto text = ring.drain();
            maxBatch = std::max(maxBatch, lines(text)); drained += lines(text);
            std::this_thread::sleep_for(std::chrono::microseconds(200));
        }
        drained += lines(ring.drain());
    });
    game.join(); worker.join();
    CHECK(drained > 0);
    CHECK(maxBatch <= LogRing::capacity + 2);   // bounded: at most the ring plus the "dropped" line
    CHECK(ring.drain().empty());
    ring.on.store(false); ring.push("ignored", false); CHECK(ring.drain().empty()); // log off: nothing kept
    std::cout << "ring: drained " << drained << " lines, largest batch " << maxBatch << ", slowest push " << slowest << " us\n";
    std::cout << (failures ? "FAIL " : "PASS ") << (checks - failures) << "/" << checks << "\n";
    return failures ? 1 : 0;
}
