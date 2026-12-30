#pragma once
#include <cstdint>
#include <string_view>
#include <array>
namespace vp {
enum EventHint : uint32_t {
    EventPlayer=1u, EventVehicle=2u, EventWanted=4u
};
struct EventName { std::string_view name; uint32_t hint; };
inline constexpr std::array<EventName,5> gameEvents{{
    {"player_spawned",EventPlayer},{"player_died",EventPlayer},
    {"entered_vehicle",EventVehicle},{"left_vehicle",EventVehicle},
    {"wanted_changed",EventWanted}
}};
inline uint32_t event_hint(std::string_view name) noexcept {
    for(const auto& e:gameEvents)if(e.name==name)return e.hint;
    return 0;
}
}
