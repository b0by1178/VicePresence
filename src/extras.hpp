#pragma once
#include "core.hpp"
namespace vp {
// JOAAT for known text identifiers; unknown hashes are never shown as a guessed label.
constexpr uint32_t extra_hash(std::string_view s) {
    uint32_t h=0;
    for(char c:s) { h += uint8_t(c >= 'A' && c <= 'Z' ? c+32 : c); h += h<<10; h ^= h>>6; }
    h += h<<3; h ^= h>>11; h += h<<15; return h;
}
inline uint8_t weather_code(uint64_t value) {
    if(value > UINT32_MAX) return 0;
    switch(uint32_t(value)) {
        case extra_hash("CLEAR"): case extra_hash("EXTRASUNNY"): return 1;
        case extra_hash("CLOUDS"): case extra_hash("OVERCAST"): return 2;
        case extra_hash("RAIN"): return 3;
        case extra_hash("THUNDER"): return 4;
        case extra_hash("FOGGY"): return 5;
        default: return 0;
    }
}
inline int16_t speed_code(uint64_t cell) {
    uint32_t bits=uint32_t(cell); float v; std::memcpy(&v,&bits,sizeof(v));
    if(!std::isfinite(v)||v<0||v>500) return -1;
    return int16_t(std::round(v*3.6f/5.f)*5);
}
}
