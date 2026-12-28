#pragma once
#include "core.hpp"
namespace vp {
// ViceHook 0.35.0 exports, as declared in sdk/inc/main.h (github.com/0x000NULL/vicehook, tag v0.35.0).
// All are looked up with GetProcAddress: a missing one only turns its feature off.
using ReadBalance = int64_t (*)(int);              // moneyGet: -1 when it can't be read. Any thread.
using ReadState = uint32_t (*)(uint32_t*);         // gameState: VH_STATE_* bits. Any thread.
using ReadLabel = int (*)(uint32_t, char*, int);   // textLabelGet. Any thread.
using HookVersion = uint32_t (*)();                // getHookVersion: 0xMMmmpp. Any thread.
using InView = int (*)();                          // gameInView: BOOL. Any thread.

namespace vh_state {
// Only the bits VicePresence uses; gameState may report others, which are ignored.
inline constexpr uint32_t LOADING = 1u, FADED_OUT = 2u, MAP = 8u, PAUSE_MENU = 16u, PAUSED = 32u,
    SWITCHING = 64u, CUTSCENE = 128u, DEAD = 256u, MENU = 2048u, NOT_READY = 0x80000000u;
}
// VH_MONEY_WALLET, VH_MONEY_STASH, VH_MONEY_CHECKING, VH_MONEY_SAVINGS.
inline constexpr int moneyAccounts[] = {0, 1, 2, 3};

inline bool supported_build(std::string_view name, uint32_t stamp) {
    return stamp == 0x6af783d4u && (name == "Xbox Series 1.0.2.1" || name == "1.0.2.1");
}
// Total story-mode money. -1 if any part can't be read: a partial sum would be wrong.
inline int64_t total_money(ReadBalance get) {
    if (!get) return -1;
    int64_t sum = 0;
    for (int k : moneyAccounts) { auto n = get(k); if (n < 0 || n > 999999999) return -1; sum += n; }
    return sum;
}
// A screen that gameState can tell. Returns Mode::Playing when none of them is on.
inline Mode state_mode(uint32_t bits, uint32_t known) {
    using namespace vh_state;
    const auto on = bits & known;
    if (on & LOADING) return Mode::Loading;
    if (on & MAP) return Mode::Map;
    if (on & (PAUSE_MENU | PAUSED)) return Mode::Paused;
    if (on & SWITCHING) return Mode::Switching;
    if (on & CUTSCENE) return Mode::Cutscene;
    if (on & DEAD) return Mode::Dead;
    if (on & MENU) return Mode::ModMenu;
    // Same meaning as the IS_SCREEN_FADED_OUT check of earlier versions: black screen = loading.
    if (on & (NOT_READY | FADED_OUT)) return Mode::Loading;
    return Mode::Playing;
}
inline std::string hook_version(uint32_t v) {
    return std::to_string((v >> 16) & 0xff) + "." + std::to_string((v >> 8) & 0xff) + "." + std::to_string(v & 0xff);
}
}
