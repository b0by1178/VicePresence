#pragma once
// VicePresence 0.9.1 "Precision & Privacy Update" by b0by1178.
// Host-independent core: INI, snapshot of the game, Discord activity text and rate limiting.
// Nothing in this file calls the game or ViceHook, so it builds and is tested on any platform.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <array>
#include <cmath>
#include <initializer_list>
#include <istream>
#include <sstream>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "json.hpp"
#include "locale.hpp"
#include "locations.hpp"

namespace vp {
using Json = nlohmann::json;
using Clock = std::chrono::steady_clock; // QueryPerformanceCounter on Windows: monotonic.
using namespace std::chrono_literals;

inline constexpr const char* kName = "VicePresence";
inline constexpr const char* kVersion = "0.9.1";
inline constexpr const char* kUpdate = "Precision & Privacy Update";
inline constexpr const char* kAuthor = "b0by1178";

inline std::string trim(std::string_view s) {
    auto a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string_view::npos ? std::string() : std::string(s.substr(a, b - a + 1));
}
inline std::string lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }

// Keys are stored lower-case as "section.key". Lookups happen on settings changes and
// on the Discord thread, never in the per-tick sampling path (see Sampler::configure).
struct Config {
    std::map<std::string, std::string> v;
    std::vector<std::string> warnings;
    std::string get(const std::string& key, const std::string& fallback = "") const {
        auto it = v.find(lower(key)); return it == v.end() ? fallback : it->second;
    }
    bool flag(const std::string& key, bool fallback = true) const {
        auto it = v.find(lower(key)); if (it == v.end()) return fallback;
        auto s = lower(it->second);
        if (s == "1" || s == "true" || s == "yes" || s == "on") return true;
        if (s == "0" || s == "false" || s == "no" || s == "off") return false;
        return fallback;
    }
    int integer(const std::string& key, int fallback, int lo, int hi) const {
        auto it = v.find(lower(key)); if (it == v.end()) return fallback;
        try { size_t p = 0; int a = std::stoi(it->second, &p); if (p != it->second.size()) return fallback; return std::clamp(a, lo, hi); }
        catch (...) { return fallback; }
    }
    std::string id() const { return get("discord.sApplicationId"); }
    bool valid_id() const {
        auto s = id();
        return s.size() >= 17 && s.size() <= 20 && s[0] != '0' && std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; });
    }
    // Minimum gap between two normal Discord updates. State changes use a shorter gap (see Rate).
    int update_ms() const { return integer("performance.iDiscordMinIntervalMs", 15000, 4000, 120000); }
    int budget_us() const { return integer("performance.iBudgetUs", 500, 100, 5000); }
};

// Keys that earlier versions read and 0.9.1 ignores. Reported once in the log, never fatal.
inline constexpr const char* obsoleteKeys[] = {
    "general.isampleintervalms", "general.iupdateseconds", "general.icustommask",
    "show.bdynamic", "show.bspeed", "show.bmph", "show.bnearbyname", "show.smoney",
    "text.smoneyall", "text.sshop", "text.swalletlabel", "text.sbanklabel", "text.sstashlabel"};
inline bool obsolete_key(const std::string& k) {
    if (k.rfind("looks.", 0) == 0 || k.rfind("portraits.", 0) == 0) return true;
    for (auto o : obsoleteKeys) if (k == o) return true;
    return false;
}

inline Config parse_ini(std::istream& in) {
    Config c; std::string line, section; size_t count = 0;
    // Read a bounded file, before allocating an unbounded line.
    std::string raw; raw.resize(65537);
    in.read(raw.data(), static_cast<std::streamsize>(raw.size()));
    const auto read = size_t(in.gcount());
    if (read > 65536) { c.warnings.push_back("INI demasiado grande"); return c; }
    raw.resize(read);
    std::istringstream input(raw);
    while (std::getline(input, line)) {
        if (++count == 1 && line.rfind("\xef\xbb\xbf", 0) == 0) line.erase(0, 3);
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line.front() == '[' && line.back() == ']') { section = lower(trim(std::string_view(line).substr(1, line.size() - 2))); continue; }
        auto p = line.find('=');
        if (p == std::string::npos || section.empty()) { c.warnings.push_back("Linea INI no valida: " + std::to_string(count)); continue; }
        auto key = section + "." + lower(trim(std::string_view(line).substr(0, p))); auto value = trim(std::string_view(line).substr(p + 1));
        if (value.size() > 4096) { c.warnings.push_back("Valor INI demasiado largo: " + key); continue; }
        c.v[key] = value;
    }
    return c;
}

enum class Mode : uint8_t { Uncertain, Menu, Loading, Playing, Paused, Dead, Map, Switching, Cutscene, ModMenu };
enum class Character : uint8_t { Other, Jason, Lucia, Mandy };

// UTF-8 clean-up into a caller buffer: invalid bytes are dropped, control characters
// become spaces, the result is cut on a character boundary and trimmed.
inline size_t sanitize(std::string_view in, char* out, size_t cap) {
    if (!cap) return 0;
    size_t o = 0, i = 0;
    while (i < in.size()) {
        auto b = static_cast<unsigned char>(in[i]);
        size_t n = b < 0x80 ? 1 : (b >> 5) == 6 ? 2 : (b >> 4) == 14 ? 3 : (b >> 3) == 30 ? 4 : 0;
        bool ok = n && i + n <= in.size();
        for (size_t k = 1; ok && k < n; ++k) ok = (static_cast<unsigned char>(in[i + k]) & 0xC0) == 0x80;
        if (ok && n > 1) {
            const auto b1 = static_cast<unsigned char>(in[i+1]);
            if (b < 0xC2 || b > 0xF4 || (b == 0xE0 && b1 < 0xA0) ||
                (b == 0xED && b1 >= 0xA0) || (b == 0xF0 && b1 < 0x90) ||
                (b == 0xF4 && b1 >= 0x90)) ok = false;
        }
        if (!ok) { ++i; continue; }
        if (o + n >= cap) break;
        if (n == 1) out[o++] = (b < 32 || b == 127) ? ' ' : char(b);
        else { std::memcpy(out + o, in.data() + i, n); o += n; }
        i += n;
    }
    while (o && out[o - 1] == ' ') --o;
    size_t s = 0; while (s < o && out[s] == ' ') ++s;
    if (s) { std::memmove(out, out + s, o - s); o -= s; }
    out[o] = 0;
    return o;
}
inline std::string shorten(std::string_view s, size_t max = 128) {
    std::string out(max + 1, '\0');
    out.resize(sanitize(s, out.data(), max + 1));
    return out;
}

// What the game thread knows. Plain data: copying it never allocates.
struct Snapshot {
    Mode mode = Mode::Uncertain;
    Character character = Character::Other;
    int8_t wanted = -1;   // -1 unknown, 0..6
    int8_t mission = -1;  // -1 unknown, 0 no, 1 yes
    bool driving = false;
    const char* zone = ""; // static string from locations.hpp
    char vehicle[48]{};
    int64_t money = -1;   // total money, -1 unknown
    int16_t speedKmh = -1, hourMinute = -1;
    int32_t driveMinutes = -1;
    uint8_t vehicleType = 0, weather = 0, weapon = 0;
    bool background = false, discreet = false;
    bool operator==(const Snapshot& o) const {
        return mode == o.mode && character == o.character && wanted == o.wanted && mission == o.mission &&
               driving == o.driving && money == o.money && speedKmh == o.speedKmh && hourMinute == o.hourMinute &&
               driveMinutes == o.driveMinutes && vehicleType == o.vehicleType && weather == o.weather && weapon == o.weapon &&
               background == o.background && discreet == o.discreet && (zone == o.zone || std::strcmp(zone ? zone : "", o.zone ? o.zone : "") == 0) &&
               std::strcmp(vehicle, o.vehicle) == 0;
    }
    bool operator!=(const Snapshot& o) const { return !(*this == o); }
    // Only the mode matters outside gameplay: the rest is hidden, so it must not trigger updates.
    Snapshot visible() const { if (mode == Mode::Playing) return *this; Snapshot s; s.mode = mode; s.background = background; s.discreet = discreet; return s; }
};

using Fields = std::initializer_list<std::pair<std::string_view, std::string_view>>;
inline std::string format(std::string_view tmpl, Fields vals) {
    std::string out; out.reserve(tmpl.size() + 32);
    for (size_t i = 0; i < tmpl.size();) {
        if (tmpl[i] == '{') {
            auto end = tmpl.find('}', i + 1);
            if (end != std::string_view::npos) {
                auto name = tmpl.substr(i + 1, end - i - 1); bool done = false;
                for (auto& kv : vals) if (kv.first == name) { out += kv.second; done = true; break; }
                if (done) { i = end + 1; continue; }
            }
        }
        out += tmpl[i++];
    }
    return trim(out);
}
inline std::string tidy(std::string s) {
    s = trim(s); static const char* seps[] = {"·", "|", "•", "—"};
    bool again = true;
    while (again) {
        again = false;
        for (std::string_view x : seps) {
            if (s.size() >= x.size() && s.compare(0, x.size(), x) == 0) { s = trim(std::string_view(s).substr(x.size())); again = true; }
            if (s.size() >= x.size() && s.compare(s.size() - x.size(), x.size(), x) == 0) { s = trim(std::string_view(s).substr(0, s.size() - x.size())); again = true; }
        }
    }
    return s;
}
inline std::string number(int64_t n, const std::string& sep) {
    auto s = std::to_string(n); for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), sep); return s;
}
inline std::string money(const Config& c, const Snapshot& s) {
    if (!c.flag("show.bMoney", false) || s.money < 0) return "";
    return format(c.get("text.sMoney", "${amount}"), {{"amount", number(s.money, c.get("text.sThousandsSeparator", ","))}});
}
inline Json activity(const Config& c, const Snapshot& s, int64_t start) {
    Json a = Json::object(), assets = Json::object();
    auto put = [&](Json& obj, const char* k, const std::string& val, size_t max = 128) { auto v = shorten(val, max); if (!v.empty()) obj[k] = v; };
    std::string character, key;
    const bool spoiler=c.flag("general.bSpoilerMode",false);
    if (c.flag("show.bCharacter")&&!spoiler) switch (s.character) {
        case Character::Jason: key = "jason"; character = c.get("text.sJason", "Jason"); break;
        case Character::Lucia: key = "lucia"; character = c.get("text.sLucia", "Lucia"); break;
        case Character::Mandy: key = "mandy"; character = c.get("text.sMandy", "Mandy"); break;
        default: break;
    }
    const auto lang = c.get("general.sdiscordlanguage") == "sync" ? c.get("general.slanguage") : c.get("general.sdiscordlanguage");
    const int l = language_id(lang);
    std::string details, state;
    switch (s.mode) {
        case Mode::Map: details = c.get("text.sMap", "Consultando el mapa"); break;
        case Mode::Switching: details = c.get("text.sSwitching", "Cambiando de personaje"); break;
        case Mode::Cutscene: details = c.get("text.sCutscene", "Viendo una cinemática"); break;
        case Mode::ModMenu: details = c.get("text.sModMenu", "En el menú de mods"); break;
        case Mode::Uncertain: details = c.get("text.sUnknown", "En Vice City"); break;
        case Mode::Menu: details = c.get("text.sMenu", "En el menú"); break;
        case Mode::Loading: details = c.get("text.sLoading", "Cargando partida"); break;
        case Mode::Paused: details = c.get("text.sPaused", "En pausa"); break;
        case Mode::Dead: details = c.get("text.sDead", "Eliminado"); break;
        case Mode::Playing: {
            const bool mission = !spoiler && c.flag("show.bMission") && s.mission == 1;
            auto templ = character.empty() ? (mission ? c.get("text.sDetailsAnyoneMission", "En misión") : c.get("text.sDetailsAnyone", "En Vice City"))
                                           : (mission ? c.get("text.sDetailsMission", "En misión con {character}") : c.get("text.sDetails", "Jugando con {character}"));
            details = format(templ, {{"character", character}});
            std::string wanted, m = money(c, s);
            if (c.flag("show.bWanted") && s.wanted > 0 && s.wanted <= 6) {
                std::string stars, on = c.get("text.sStar", "★"), off = c.get("text.sNoStar", "☆");
                for (int i = 0; i < 6; i++) stars += i < s.wanted ? on : off;
                wanted = format(c.get("text.sWanted", "Buscado {stars}"), {{"stars", stars}, {"level", std::to_string(s.wanted)}});
            }
            if (m.empty() && !wanted.empty()) state = wanted;
            else state = tidy(format(wanted.empty() ? c.get("text.sState", "{money}") : c.get("text.sStateWanted", "{wanted} · {money}"), {{"wanted", wanted}, {"money", m}}));
            const std::string zone = c.flag("show.bZone") && s.zone ? location_label(s.zone,c.integer("custom.iPreciseLocation",0,0,2)) : "";
            bool second = false;
            if (!zone.empty()) {
                const auto phrase = mission ? c.get("text.sZoneMission", "En misión en {zone}")
                                  : !wanted.empty() ? c.get("text.sZoneWanted", "Huyendo de la policía en {zone}")
                                  : s.driving ? c.get("text.sZoneDriving", "Conduciendo por {zone}")
                                  : c.get("text.sZone", "Explorando {zone}");
                details = format(phrase, {{"zone", zone}, {"character", character}});
                second = phrase.find("{character}") == std::string::npos;
            } else if (!mission && !wanted.empty()) {
                details = c.get("text.sFleeing", "Huyendo de la policía"); second = true;
            } else if (!mission && s.driving) {
                details = c.get("text.sDriving", "Conduciendo"); second = true;
            }
            auto prepend = [&](const std::string& v) { if (!v.empty()) state = v + (state.empty() ? "" : " · " + state); };
            if (c.flag("show.bVehicle") && s.driving) prepend(s.vehicle);
            if (c.integer("custom.iLocationFormat",0,0,2) == 1 && !zone.empty()) { details = zone; second = true; }
            if (c.integer("custom.iLocationFormat",0,0,2) == 2 && !zone.empty()) { details = format(templ, {{"character", character}}) + " · " + zone; second = false; }
            if (c.integer("custom.iCharacterFormat",0,0,2) == 1 && !character.empty()) { if(details.find(character)==std::string::npos)prepend(character); second = false; }
            if (c.integer("custom.iCharacterFormat",0,0,2) == 2 && !character.empty()) { if(details.find(character)==std::string::npos)details = character + " · " + details; second = false; }
            if (second && !character.empty()) prepend(format(c.get("text.sDetails", "Jugando con {character}"), {{"character", character}}));
            const int style=c.integer("custom.iTextStyle",0,0,3);
            if(style==1){
                details=mission?c.get("text.sDetailsAnyoneMission","En misión"):!wanted.empty()?c.get("text.sFleeing","Huyendo de la policía"):s.driving?c.get("text.sDriving","Conduciendo"):zone.empty()?std::string(wordPlaying[l]):zone;
                if(!zone.empty()&&details!=zone)details+=" · "+zone;
                state.clear(); if(!character.empty())state=character;
                auto addCompact=[&](std::string_view v){if(!v.empty()){if(!state.empty())state+=" · ";state+=v;}};
                if(c.flag("show.bVehicle")&&s.driving)addCompact(s.vehicle);
                addCompact(wanted);addCompact(m);
            }else if(style==2 && !zone.empty()&&!mission&&wanted.empty()&&!s.driving&&c.integer("custom.iLocationFormat",0,0,2)==0){
                details=format(wordImmersive[l],{{"zone",zone}});
            }else if(style==3){
                details=wordPlaying[l];
                if(!zone.empty())details+=" · "+zone;
                state.clear();
                auto addNeutral=[&](std::string_view v){if(!v.empty()){if(!state.empty())state+=" · ";state+=v;}};
                if(!character.empty())addNeutral(character);
                if(mission)addNeutral(c.get("text.sDetailsAnyoneMission","En misión"));
                if(c.flag("show.bVehicle")&&s.driving)addNeutral(s.vehicle);
                addNeutral(wanted);addNeutral(m);
            }
            // Never let an optional field truncate the essential presence. Append whole tokens only.
            auto append = [&](std::string value) {
                value = shorten(value, 128);
                if (!value.empty() && state.size() + value.size() + (state.empty()?0:4) <= 128) {
                    if (!state.empty()) state += " · ";
                    state += value;
                }
            };
            if (c.flag("extras.bSpeed",false) && s.speedKmh >= 0) append(c.flag("custom.iSpeedUnit",false) ? std::to_string(int(std::lround(s.speedKmh * 0.621371)))+" mph" : std::to_string(s.speedKmh)+" km/h");
            if (c.flag("extras.bVehicleType",false) && s.vehicleType) {
                static constexpr Words names[]={wordVehicle,wordCar,wordMotorcycle,wordBoat,wordHelicopter,wordPlane,wordBicycle,wordVehicle};
                if (s.vehicleType < std::size(names)) append(names[s.vehicleType][l]);
            }
            if (c.flag("extras.bDriveTime",false) && s.driveMinutes >= 0) append(std::to_string(s.driveMinutes) + wordDriveMin[l]);
            if (c.flag("extras.bGameClock",false) && s.hourMinute >= 0) {
                char hhmm[16]; std::snprintf(hhmm,sizeof hhmm,"%02d:%02d",int(s.hourMinute/60),int(s.hourMinute%60)); append(hhmm);
            }
            if (c.flag("extras.bWeather",false) && s.weather) {
                static constexpr Words names[]={wordClear,wordClear,wordCloudy,wordRain,wordThunder,wordFog};
                if (s.weather < std::size(names)) append(names[s.weather][l]);
            }
            if (c.flag("extras.bWeapon",false) && s.weapon == 1) append(wordEquipped[l]);
            if (c.flag("extras.bWeapon",false) && s.weapon == 2) append(wordUnarmed[l]);
            // No documented reliable mission-name provider in SDK 0.35.0. Existing mission status remains.
            break;
        }
    }
    const bool privateNow = s.discreet || c.flag("general.bPrivacyMode", false) ||
        (c.flag("general.bAutoPrivacy",false) && (s.background || s.mode == Mode::Cutscene));
    if (privateNow) { details = c.get("text.sPrivate", "En Vice City"); state.clear(); key.clear(); character.clear(); }
    put(a, "details", details); put(a, "state", state);
    if ((!privateNow || c.flag("general.bPrivacyTimer",false)) && c.flag("general.bElapsedTime") && start > 0) a["timestamps"] = {{"start", start}};
    if (c.flag("show.bImages")) {
        auto logo = c.get("images.sLarge", "logo"), title = c.get("images.sLargeText", "Grand Theft Auto VI");
        std::string portrait = (s.mode == Mode::Playing && !key.empty()) ? c.get("images.s" + key) : std::string();
        bool main = !portrait.empty() && (logo.empty() || c.flag("images.bPortraitMain"));
        put(assets, "large_image", main ? portrait : logo, 256);
        if (assets.contains("large_image")) put(assets, "large_text", main ? character : title);
        put(assets, "small_image", main ? logo : portrait, 256);
        if (assets.contains("small_image")) put(assets, "small_text", main ? title : character);
    }
    if (!assets.empty()) a["assets"] = std::move(assets);
    return a;
}
// What the Discord thread publishes for a snapshot: "Loading" before the first game tick,
// "Uncertain" once the game thread has been silent for more than 15 s (frozen or not ticking).
inline Snapshot presence_view(const Snapshot& s, int64_t heartbeatMs, int64_t nowMs) {
    if (heartbeatMs && nowMs - heartbeatMs <= 15000) return s;
    Snapshot only; only.mode = heartbeatMs ? Mode::Uncertain : Mode::Loading; only.discreet=s.discreet; return only;
}
inline Json command(uint32_t pid, const Json& a, const std::string& nonce) { return {{"cmd", "SET_ACTIVITY"}, {"args", {{"pid", pid}, {"activity", a}}}, {"nonce", nonce}}; }
inline bool has_string(const Json& j, const char* key, std::string_view value) {
    return j.is_object() && j.contains(key) && j[key].is_string() && j[key].get_ref<const std::string&>() == value;
}
inline bool ready(const Json& j) { return has_string(j, "evt", "READY"); }
inline bool ack(const Json& j, std::string_view nonce) { return has_string(j, "nonce", nonce) && has_string(j, "cmd", "SET_ACTIVITY") && (!j.contains("evt") || j["evt"].is_null()); }

// Discord accepts 5 SET_ACTIVITY per 20 s. Each update also waits min_ms since the last send.
struct Rate {
    std::array<Clock::time_point,5> sends{};
    size_t used = 0;
    void expire(Clock::time_point t) { while (used && t - sends[0] >= 20s) { for(size_t i=1;i<used;++i) sends[i-1]=sends[i]; --used; } }
    bool allowed(Clock::time_point t, int min_ms) {
        expire(t);
        return used < 5 && (used == 0 || t - sends[used-1] >= std::chrono::milliseconds(min_ms));
    }
    // Time until allowed() can become true; zero when it already is.
    std::chrono::milliseconds wait(Clock::time_point t, int min_ms) {
        expire(t);
        if (used == 0) return 0ms;
        auto a = sends[used-1] + std::chrono::milliseconds(min_ms), b = used >= 5 ? sends[0] + 20s : t;
        auto until = std::max(a, b);
        return until <= t ? 0ms : std::chrono::duration_cast<std::chrono::milliseconds>(until - t) + 1ms;
    }
    void mark(Clock::time_point t) { expire(t); if (used < sends.size()) sends[used++] = t; }
};

// Progressive reconnect: 1, 2, 4, 8, 16, 32, 60, 60... seconds.
struct Backoff {
    unsigned seconds = 1;
    std::chrono::seconds next() { auto s = std::chrono::seconds(seconds); seconds = std::min(60u, seconds * 2); return s; }
    void reset() { seconds = 1; }
};
}
