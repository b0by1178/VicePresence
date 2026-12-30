#pragma once
// VicePresence 0.10.5: guard for the ViceHook tick callback across shutdown.
// The VISE ABI (third_party/vise.h, unregister_tick) does not say whether a tick that is already
// executing, or one queued on another thread, can still arrive after unregister_tick returns. The
// gate lives in static storage (it is never freed), so a late callback only reads these atomics and
// returns without touching the plugin state. Shutdown closes the gate, waits a bounded time for a
// callback that is already inside, and frees the state only when none is.
#include <atomic>
#include <chrono>
#include <thread>
namespace vp {
struct TickGate {
    std::atomic<void*> live{nullptr}; // the user pointer of the current registration, null when closed
    std::atomic<int> inside{0};       // callbacks between enter() and leave()
    void open(void* user) noexcept { live.store(user); }
    // Callback entry. seq_cst on both sides: either close() sees this callback inside, or the
    // callback sees the gate closed (or a newer registration) and leaves without using 'user'.
    bool enter(void* user) noexcept {
        inside.fetch_add(1);
        if (user && live.load() == user) return true;
        inside.fetch_sub(1); return false;
    }
    void leave() noexcept { inside.fetch_sub(1); }
    // Closes the gate. true: no callback is inside, the state may be freed. false: one is still
    // executing after 'timeout' (for example shutdown called from inside the tick); keep the state.
    bool close(std::chrono::milliseconds timeout) noexcept {
        live.store(nullptr);
        const auto end = std::chrono::steady_clock::now() + timeout;
        while (inside.load() != 0) {
            if (std::chrono::steady_clock::now() >= end) return false;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return true;
    }
    struct Scope { // RAII for one callback
        TickGate& g; bool in;
        Scope(TickGate& gate, void* user) noexcept : g(gate), in(gate.enter(user)) {}
        ~Scope() { if (in) g.leave(); }
        Scope(const Scope&) = delete; Scope& operator=(const Scope&) = delete;
    };
};
}
