#pragma once
// Fake VISE host and ViceHook exports for the Linux tests. No game needed.
#define VP_TEST_COUNTERS 1
#include "game.hpp"
#include <chrono>
#include <map>
namespace mock {
inline std::map<uint64_t, int> calls;   // per native
inline int total = 0, labels = 0, moneyCalls = 0, stateCalls = 0;
inline bool capability = true, failAll = false, menuOpen = false, faded = false, dead = false, playing = true, noPed = false;
inline bool inVehicle = false, passenger = false, inView = true;
inline vp::Motion pedMotion=vp::Motion::None;
inline bool underwater=false,sprinting=false,movementFails=false,vehiclePresenceFails=false;
inline uint64_t ped = 1, car = 3, carModel = 0x1234;
inline uint64_t pedModel = 0x6b13b6b43f959856ULL; // Lucia
inline uint64_t wanted = 0;
inline float pos[2] = {-2493, -6146};             // Key Lento
inline int costUs = 0;                             // busy time per native, for budget tests
inline uint32_t stateBits = 0, stateKnown = 0;     // gameState
inline int64_t money[4] = {100, 200, 300, 400};
inline int mission = 0; inline bool labelFails=false, seatFails=false;
inline void reset() {
    calls.clear(); total = labels = moneyCalls = stateCalls = 0; capability = true; failAll = menuOpen = faded = dead = noPed = false; playing = true;
    inVehicle = passenger = false; inView = true;pedMotion=vp::Motion::None;underwater=sprinting=movementFails=vehiclePresenceFails=false; ped = 1; car = 3; carModel = 0x1234; pedModel = 0x6b13b6b43f959856ULL; wanted = 0;
    pos[0] = -2493; pos[1] = -6146; costUs = 0; stateBits = stateKnown = 0; money[0] = 100; money[1] = 200; money[2] = 300; money[3] = 400; mission = 0;labelFails=seatFails=false;
}
inline void spin(int us) { auto end = std::chrono::steady_clock::now() + std::chrono::microseconds(us); while (std::chrono::steady_clock::now() < end) {} }
inline vise_status_t cap(void*, vise_str_view_t, int32_t* out) { *out = capability; return VISE_OK; }
inline vise_status_t reg(void*, vise_tick_fn, void*, vise_handle_t*) { return VISE_OK; }
inline vise_status_t unreg(void*, vise_handle_t) { return VISE_OK; }
inline vise_status_t menu(void*, int32_t* out) { *out = menuOpen; return VISE_OK; }
inline vise_status_t invoke(void*, uint64_t n, vise_native_ctx_v1* c) {
    ++total; ++calls[n]; if (costUs) spin(costUs);
    if (failAll) return VISE_ERR_UNAVAILABLE;
    c->return_count = 1;
    using namespace vp::n;
    switch (n) {
        case PLAYER_PED_ID: c->return_count = 2; c->returns[0] = noPed ? 0 : ped; c->returns[1] = noPed ? 0 : 2; break;
        case IS_SCREEN_FADED_OUT: c->returns[0] = faded; break;
        case IS_ENTITY_DEAD: if (c->arg_count != 2) return VISE_ERR_INVALID_ARG; c->returns[0] = dead; break;
        case GET_PLAYER_INDEX: c->returns[0] = 0; break;
        case IS_PLAYER_PLAYING: c->returns[0] = playing; break;
        case GET_PLAYER_WANTED_LEVEL: if (c->arg_count != 2) return VISE_ERR_INVALID_ARG; c->returns[0] = wanted; break;
        case IS_PED_IN_ANY_VEHICLE: if(vehiclePresenceFails)return VISE_ERR_UNAVAILABLE; if (c->arg_count != 5) return VISE_ERR_INVALID_ARG; c->returns[0] = inVehicle; break;
        case GET_VEHICLE_PED_IS_USING: if (c->arg_count != 3) return VISE_ERR_INVALID_ARG; c->return_count = 2; c->returns[0] = car; c->returns[1] = 4; break;
        case GET_PED_IN_VEHICLE_SEAT: if(seatFails)return VISE_ERR_UNAVAILABLE; if (c->arg_count != 3 || int(c->args[2]) != -1) return VISE_ERR_INVALID_ARG; c->return_count = 2; c->returns[0] = passenger ? 8 : ped; c->returns[1] = 2; break;
        case GET_ENTITY_MODEL: if (c->arg_count != 2) return VISE_ERR_INVALID_ARG; c->returns[0] = c->args[0] == ped ? pedModel : carModel; break;
        case GET_DISPLAY_NAME_FROM_VEHICLE_MODEL: if (c->arg_count != 1) return VISE_ERR_INVALID_ARG; c->returns[0] = c->args[0] == 0x1234 ? 99 : 98; break;
        case GET_ENTITY_COORDS: if (c->arg_count != 3) return VISE_ERR_INVALID_ARG; c->return_count = 2; std::memcpy(c->returns, pos, sizeof pos); break;
        case GET_ENTITY_SPEED:{float f=15.f;uint32_t bits;std::memcpy(&bits,&f,4);c->returns[0]=bits;break;}
        case IS_PED_SWIMMING:case IS_PED_SWIMMING_UNDER_WATER:case IS_PED_RUNNING:case IS_PED_SPRINTING:case IS_PED_WALKING:
            if(movementFails)return VISE_ERR_UNAVAILABLE;
            if(c->arg_count!=2||c->args[0]!=ped||c->args[1]!=2)return VISE_ERR_INVALID_ARG;
            c->returns[0]=n==IS_PED_SWIMMING?pedMotion==vp::Motion::Swimming&&!underwater:
                n==IS_PED_SWIMMING_UNDER_WATER?pedMotion==vp::Motion::Swimming&&underwater:
                n==IS_PED_RUNNING?pedMotion==vp::Motion::Running&&!sprinting:
                n==IS_PED_SPRINTING?pedMotion==vp::Motion::Running&&sprinting:pedMotion==vp::Motion::Walking;
            break;
        case GET_CLOCK_HOURS:c->returns[0]=14;break;
        case GET_CLOCK_MINUTES:c->returns[0]=25;break;
        case GET_PREV_WEATHER_TYPE_HASH_NAME:c->returns[0]=vp::extra_hash("CLEAR");break;
        case _GET_PED_CURRENT_HELD_WEAPON:c->returns[0]=1;break;
        case IS_THIS_MODEL_A_CAR:c->returns[0]=1;break;
        case IS_THIS_MODEL_A_BIKE:case IS_THIS_MODEL_A_BOAT:case IS_THIS_MODEL_A_HELI:case IS_THIS_MODEL_A_PLANE:case IS_THIS_MODEL_A_BICYCLE:c->returns[0]=0;break;
        case VISE_CASH: c->returns[0] = c->args[0] == 0x96f2de61 ? 100 : c->args[0] == 0x545aa73a ? 200 : 300; break;
        case VISE_BANK: return VISE_ERR_NOT_SUPPORTED;
        default: return VISE_ERR_NOT_FOUND;
    }
    return VISE_OK;
}
inline int label(uint32_t hash, char* out, int size) {
    ++labels; if(labelFails)return 0; const char* s = hash == 99 ? "Banshee" : "Infernus\x01\xff";
    int n = int(std::strlen(s)); if (n >= size) return 0; std::memcpy(out, s, size_t(n)); return n;
}
inline int64_t moneyGet(int k) { ++moneyCalls; return k >= 0 && k < 4 ? money[k] : -1; }
inline uint32_t gameState(uint32_t* known) { ++stateCalls; if (known) *known = stateKnown; return stateBits; }
inline int gameInView() { return inView; }
inline int missionRead(void*) { return mission; }
inline vise_host_api_v1 host() {
    vise_host_api_v1 h{}; h.size = sizeof(h); h.abi_major = 1; h.abi_minor = 8;
    h.query_capability = cap; h.invoke_native = invoke; h.register_tick = reg; h.unregister_tick = unreg; h.is_menu_open = menu;
    return h;
}
inline vp::Hooks hooks(bool withState = true) {
    vp::Hooks k; k.label = label; k.money = moneyGet; k.inView = gameInView; k.mission = missionRead;
    if (withState) k.state = gameState;
    return k;
}
// Everything ViceHook 0.35.0 can tell, nothing on.
inline constexpr uint32_t allKnown = 1u | 2u | 4u | 8u | 16u | 32u | 64u | 128u | 256u | 512u | 1024u | 2048u | 0x80000000u;
}
