#pragma once
#include "core.hpp"
namespace vp {
// JOAAT for known text identifiers; unknown hashes are never shown as a guessed label.
constexpr uint32_t extra_hash(std::string_view s) {
    uint32_t h=0;
    for(char c:s) { h += uint8_t(c >= 'A' && c <= 'Z' ? c+32 : c); h += h<<10; h ^= h>>6; }
    h += h<<3; h ^= h>>11; h += h<<15; return h;
}
// Independently generated candidate names for the game's weather hashes.
// No external mod code or binary interface is used.
constexpr uint32_t weather_variant_hash(std::string_view base, std::string_view suffix) {
    uint32_t h=0;
    for(auto part:{std::string_view("am_"),base,suffix}) for(char c:part){h+=uint8_t(c);h+=h<<10;h^=h>>6;}
    h+=h<<3;h^=h>>11;h+=h<<15;return h;
}
struct WeatherEntry { uint32_t hash; uint8_t code; };
// Seasonal names observed in DynamicWeatherSeasons 0.9.5 (user's DLL).
// Only descriptive families are classified; no code or assets from that mod.
struct WeatherFamily { std::string_view name; uint8_t code; };
inline constexpr WeatherFamily kWeatherFamilies[]={
    {"sunny",1},{"clear",1},{"clear_cool",1},{"clear_cooln",1},
    {"highpressure",1},{"highpressure_cool",1},{"highpressure_cooln",1},
    {"clouds",2},{"overcast",2},{"overcast_bright",2},{"scattered_clouds",2},
    {"mixed",2},{"mixed_heavy",2},{"mixed_cool",2},{"overcast_bright_cool",2},
    {"scattered_clouds_cool",2},{"scattered_cool_clouds",2},
    {"rain",3},{"drizzle",3},{"shower",3},{"heavyrain",3},
    {"shower_clear",3},{"shower_thin",3},{"shower_thick",3},
    {"shower_mixed",3},{"shower_mixedh",3},{"heavyshowera",3},{"heavyshowerb",3},
    {"thunder",4},{"thunder_storm",4},{"tropical_storm",4},{"hurricane",4},
    {"thunder_lightning",4},{"thunder_thick",4},
    {"fog",5},{"veryfoggy",5},{"misty",5},{"patchymist",5},{"seafog",5}
};
constexpr auto weather_candidates(){
    constexpr std::array<std::string_view,5> suffixes={"","_sp","_su","_au","_w"};
    std::array<WeatherEntry,sizeof(kWeatherFamilies)/sizeof(kWeatherFamilies[0])*suffixes.size()> out{};
    size_t i=0;
    for(auto family:kWeatherFamilies)for(auto suffix:suffixes)
        out[i++]={weather_variant_hash(family.name,suffix),family.code};
    // Compile-time insertion sort; runtime uses a bounded binary search.
    for(size_t j=1;j<out.size();++j){
        const auto entry=out[j];size_t k=j;
        while(k&&out[k-1].hash>entry.hash){out[k]=out[k-1];--k;}
        out[k]=entry;
    }
    return out;
}
inline constexpr auto kWeatherCandidates=weather_candidates();
constexpr bool unique_weather_hashes(){
    for(size_t i=1;i<kWeatherCandidates.size();++i)
        if(kWeatherCandidates[i-1].hash>=kWeatherCandidates[i].hash)return false;
    return true;
}
static_assert(unique_weather_hashes(),"Seasonal weather hashes must be unique");
inline uint8_t weather_code(uint64_t value) {
    // A Hash can be zero-extended or sign-extended into the 64-bit VISE cell.
    if(value > UINT32_MAX && ((value>>32)!=UINT32_MAX||!(uint32_t(value)&0x80000000u))) return 0;
    switch(uint32_t(value)) {
        case extra_hash("CLEAR"): case extra_hash("EXTRASUNNY"): case extra_hash("SUNNY"): case extra_hash("HIGHPRESSURE"): return 1;
        case extra_hash("CLOUDS"): case extra_hash("OVERCAST"): case extra_hash("OVERCASTDARK"): return 2;
        case extra_hash("RAIN"): case extra_hash("DRIZZLE"): case extra_hash("SHOWER"): return 3;
        case extra_hash("THUNDER"): case extra_hash("THUNDERSTORM"): case extra_hash("TROPICALSTORM"): case extra_hash("HURRICANE"): return 4;
        case extra_hash("FOGGY"): case extra_hash("FOG"): case extra_hash("MISTY"): return 5;
        default: {
            const auto hash=uint32_t(value);
            const auto it=std::lower_bound(kWeatherCandidates.begin(),kWeatherCandidates.end(),hash,
                [](const WeatherEntry& e,uint32_t key){return e.hash<key;});
            return it!=kWeatherCandidates.end()&&it->hash==hash?it->code:0;
        }
    }
}
inline int16_t speed_code(uint64_t cell) {
    uint32_t bits=uint32_t(cell); float v; std::memcpy(&v,&bits,sizeof(v));
    if(!std::isfinite(v)||v<0||v>500) return -1;
    return int16_t(std::round(v*3.6f/5.f)*5);
}
}
