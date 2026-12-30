#pragma once
// VicePresence 0.10.8 "Personalization & Compatibility Update" by b0by1178.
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
inline constexpr const char* kVersion = "0.10.8";
inline constexpr const char* kUpdate = "Personalization & Compatibility Update";
inline constexpr const char* kAuthor = "b0by1178";
// Public application identifier observed in the user's WAiNK session. Discord
// owns the game-profile presentation; no artwork, links or metadata are copied.
inline constexpr std::string_view kGameApplicationId = "1445160676522856458";
inline constexpr std::string_view kVicePresenceApplicationId = "1584830952230625523";
// Same previous asset, verified against VicePresence's public application asset
// metadata. Discord, not the ASI, resolves this CDN reference. No foreign key
// or URL that changes the click destination is sent to the game's application.
inline constexpr char kPreviousGameLogoUrl[] = "https://cdn.discordapp.com/app-assets/1584830952230625523/1584832279912644658.png";

// Keep the old internal 0/1 representation for off/original; INI modes are
// 0 Original, 1 Default, 2 Custom URL. Never store a URL in the tick mailbox.
enum ImageMode : int { ImageDefault=0, ImageOriginal=1, ImageCustom=2 };
inline constexpr int image_mode_ini(int mode) { return mode==ImageDefault?1:mode==ImageCustom?2:0; }
inline constexpr int image_mode_from_ini(int mode) { return mode==0?ImageOriginal:mode==2?ImageCustom:ImageDefault; }
// A bounded, public HTTPS image reference, not a network request. Reject
// credentials, custom ports, local names, whitespace and malformed DNS labels.
inline bool valid_custom_image_url(std::string_view url) {
    if(url.size()>256||url.substr(0,8)!="https://")return false;
    const auto slash=url.find('/',8);
    if(slash==std::string_view::npos||slash+1>=url.size())return false;
    const auto host=url.substr(8,slash-8);
    if(host.empty()||host.size()>253||host.find('.')==std::string_view::npos)return false;
    auto alpha=[](char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z');};
    auto digit=[](char c){return c>='0'&&c<='9';};
    size_t pos=0;
    while(pos<host.size()){
        const auto dot=host.find('.',pos);
        const auto end=dot==std::string_view::npos?host.size():dot;
        const auto label=host.substr(pos,end-pos);
        if(label.empty()||label.size()>63||label.front()=='-'||label.back()=='-')return false;
        for(char ch:label)if(!alpha(ch)&&!digit(ch)&&ch!='-')return false;
        if(dot==std::string_view::npos){
            if(!alpha(label.front()))return false;
            const auto suffix=label;
            // Case-insensitive comparison without allocating a host copy.
            for(auto blocked:{std::string_view("local"),std::string_view("localhost"),std::string_view("internal"),std::string_view("lan"),std::string_view("home"),std::string_view("test"),std::string_view("invalid")}){
                if(suffix.size()!=blocked.size())continue;
                bool same=true;for(size_t j=0;j<suffix.size();++j){char ch=suffix[j];if(ch>='A'&&ch<='Z')ch+=32;if(ch!=blocked[j]){same=false;break;}}
                if(same)return false;
            }
            break;
        }
        pos=dot+1;if(pos==host.size())return false;
    }
    for(unsigned char ch:url)if(ch<=32||ch>=127||ch=='\\'||ch=='#'||ch=='"'||ch=='<'||ch=='>')return false;
    return true;
}

inline std::string trim(std::string_view s) {
    auto a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string_view::npos ? std::string() : std::string(s.substr(a, b - a + 1));
}
inline void trim_owned(std::string& s) {
    const auto first=s.find_first_not_of(" \t\r\n");
    if(first==std::string::npos){s.clear();return;}
    s.erase(s.find_last_not_of(" \t\r\n")+1);
    s.erase(0,first);
}
inline std::string lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }

// Keys are stored lower-case as "section.key". Lookups happen on settings changes and
// on the Discord thread, never in the per-tick sampling path (see Sampler::configure).
struct Config {
    using Map = std::map<std::string, std::string, std::less<>>;
    Map v;
    std::vector<std::string> warnings;
    bool customImageValid=false; // prepared at settings load/apply, never polled
    Map::const_iterator find(std::string_view key) const {
        char normalized[128];
        if(key.size()>sizeof normalized)return v.find(lower(std::string(key)));
        for(size_t i=0;i<key.size();++i) {
            const char c=key[i]; normalized[i]=c>='A'&&c<='Z'?char(c+32):c;
        }
        return v.find(std::string_view(normalized,key.size()));
    }
    std::string get(std::string_view key, std::string_view fallback = "") const {
        auto it = find(key); return it == v.end() ? std::string(fallback) : it->second;
    }
    bool flag(std::string_view key, bool fallback = true) const {
        auto it = find(key); if (it == v.end()) return fallback;
        const auto& s=it->second;
        // All valid boolean values are <=5 ASCII bytes; do not copy a long invalid value.
        if(s.size()>5)return fallback;
        char value[5];
        for(size_t i=0;i<s.size();++i) {
            const char c=s[i]; value[i]=c>='A'&&c<='Z'?char(c+32):c;
        }
        const std::string_view b(value,s.size());
        if (b == "1" || b == "true" || b == "yes" || b == "on") return true;
        if (b == "0" || b == "false" || b == "no" || b == "off") return false;
        return fallback;
    }
    int integer(std::string_view key, int fallback, int lo, int hi) const {
        auto it = find(key); if (it == v.end()) return fallback;
        try { size_t p = 0; int a = std::stoi(it->second, &p); if (p != it->second.size()) return fallback; return std::clamp(a, lo, hi); }
        catch (...) { return fallback; }
    }
    std::string id() const { return get("discord.sApplicationId"); }
    bool game_identity() const {
        const auto it = find("discord.sApplicationId");
        return it != v.end() && std::string_view(it->second) == kGameApplicationId;
    }
    int image_mode() const {
        const auto it=v.find("images.iimagemode");
        if(it!=v.end()){
            const auto& value=it->second;
            return value.size()==1&&value[0]>='0'&&value[0]<='2'?image_mode_from_ini(value[0]-'0'):ImageDefault;
        }
        return flag("show.bImages")?ImageOriginal:ImageDefault;
    }
    void prepare_image_url() {
        const auto it=v.find("images.scustomimageurl");
        customImageValid=it!=v.end()&&valid_custom_image_url(it->second);
    }
    std::string_view custom_image_url() const {
        if(!customImageValid)return {};
        const auto it=v.find("images.scustomimageurl");
        return it==v.end()?std::string_view{}:std::string_view(it->second);
    }
    // Scoped keys and hover text are exclusive to the original custom app.
    bool custom_assets() const { return image_mode()==ImageOriginal && !game_identity(); }
    std::string_view external_artwork() const {
        const int mode=image_mode();
        if(mode==ImageCustom)return custom_image_url();
        if(mode==ImageOriginal&&game_identity())return kPreviousGameLogoUrl;
        return {};
    }
    bool valid_id() const {
        auto s = id();
        return s.size() >= 17 && s.size() <= 20 && s[0] != '0' && std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; });
    }
    // Minimum gap between two normal Discord updates. State changes use a shorter gap (see Rate).
    int update_ms() const { return integer("performance.iDiscordMinIntervalMs", 15000, 4000, 120000); }
    int budget_us() const { return integer("performance.iBudgetUs", 500, 100, 5000); }
};

// Keys that earlier versions read and 0.10.8 ignores. Reported once in the log, never fatal.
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
    c.prepare_image_url(); // only on bounded INI load, not during render or sampling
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
    const size_t limit=std::min(max,s.size());
    if(limit<=256) {
        char buffer[257];
        const auto n=sanitize(s,buffer,limit+1);
        return std::string(buffer,n);
    }
    std::string out(limit + 1, '\0');
    out.resize(sanitize(s, out.data(), limit + 1));
    return out;
}

inline constexpr size_t presenceLimit=128;
inline constexpr std::string_view presenceSeparator=" · ";
// Preserve complete separator-delimited parts where possible. Only an
// indivisible oversized value needs a UTF-8-safe ellipsis.
inline std::string fit_presence(std::string_view value,size_t limit=presenceLimit) {
    if(value.size()<=limit)return shorten(value,limit);
    const auto boundary=value.rfind(presenceSeparator,limit);
    if(boundary!=std::string_view::npos&&boundary>0)return shorten(value.substr(0,boundary),limit);
    if(limit<3)return shorten(value,limit);
    auto out=shorten(value,limit-3);
    if(!out.empty())out+="…";
    return out;
}
inline size_t presence_position(std::string_view line,std::string_view value) {
    if(value.empty())return 0;
    for(size_t at=line.find(value);at!=std::string_view::npos;at=line.find(value,at+value.size())) {
        const size_t end=at+value.size();
        if((at==0||(at>=presenceSeparator.size()&&line.substr(at-presenceSeparator.size(),presenceSeparator.size())==presenceSeparator))&&
           (end==line.size()||line.substr(end,presenceSeparator.size())==presenceSeparator))return at;
    }
    return std::string_view::npos;
}
inline bool presence_has(std::string_view line,std::string_view value) {return presence_position(line,value)!=std::string_view::npos;}
inline bool presence_append(std::string& line,std::string_view value,size_t limit) {
    if(value.empty())return true;
    if(presence_has(line,value))return true;
    if(line.size()+value.size()+(line.empty()?0:presenceSeparator.size())>limit)return false;
    if(!line.empty())line+=presenceSeparator;
    line+=value;return true;
}
// Shared for SDK labels and the optional add-on catalogue; a missing label
// never becomes the literal "null" or "not found" in Discord.
inline void sanitize_vehicle_name(std::string_view text,char (&out)[48]) {
    sanitize(text,out,41);
    if(std::strcmp(out,"null")==0||std::strcmp(out,"NULL")==0||
       std::strcmp(out,"not found")==0||std::strcmp(out,"NOT FOUND")==0)out[0]=0;
}

enum class Motion : uint8_t { None, Walking, Running, Swimming, Exploring, Driving };

// What the game thread knows. Plain data: copying it never allocates.
struct Snapshot {
    Mode mode = Mode::Uncertain;
    Character character = Character::Other;
    int8_t wanted = -1;   // -1 unknown, 0..6
    int8_t mission = -1;  // -1 unknown, 0 no, 1 yes
    bool driving = false;
    const char* missionTitle = nullptr; // immutable catalogue title, no allocation
    const char* zone = ""; // static string from locations.hpp
    char vehicle[48]{};
    int64_t money = -1;   // total money, -1 unknown
    int16_t speedKmh = -1, hourMinute = -1;
    int32_t driveMinutes = -1;
    uint8_t vehicleType = 0, weather = 0, weapon = 0;
    Motion motion=Motion::None;
    GeoReason zoneReason=GeoReason::Unknown; // diagnostic metadata, never exposed to Discord
    uint64_t weatherRaw = 0; // diagnostics only, removed from visible render input
    bool background = false, discreet = false;
    bool operator==(const Snapshot& o) const {
        return mode == o.mode && character == o.character && wanted == o.wanted && mission == o.mission && missionTitle == o.missionTitle &&
               driving == o.driving && money == o.money && speedKmh == o.speedKmh && hourMinute == o.hourMinute &&
               driveMinutes == o.driveMinutes && vehicleType == o.vehicleType && weather == o.weather && weatherRaw == o.weatherRaw && weapon == o.weapon && motion == o.motion && zoneReason == o.zoneReason &&
               background == o.background && discreet == o.discreet && (zone == o.zone || std::strcmp(zone ? zone : "", o.zone ? o.zone : "") == 0) &&
               std::strcmp(vehicle, o.vehicle) == 0;
    }
    bool operator!=(const Snapshot& o) const { return !(*this == o); }
    // Only the mode matters outside gameplay: the rest is hidden, so it must not trigger updates.
    Snapshot visible() const { if (mode == Mode::Playing) return *this; Snapshot s; s.mode = mode; s.background = background; s.discreet = discreet; return s; }
};

// Inputs to the renderer, stripped of fields that the settings cannot expose.
// Cached flags are computed only after a settings change, on the Discord worker.
struct ActivityInput {
    Snapshot snap;
    int64_t start=0;
    bool operator==(const ActivityInput& o) const {return start==o.start&&snap==o.snap;}
    bool operator!=(const ActivityInput& o) const {return !(*this==o);}
    // Only numeric drift can wait longer. Appearance/disappearance of an
    // optional value, and every other visible change, retain normal urgency.
    bool numeric_drift(const ActivityInput& o) const {
        if(start!=o.start||(snap.speedKmh<0)!=(o.snap.speedKmh<0)||
           (snap.hourMinute<0)!=(o.snap.hourMinute<0)||
           (snap.driveMinutes>0)!=(o.snap.driveMinutes>0))return false;
        auto a=snap,b=o.snap;
        a.speedKmh=b.speedKmh=-1;a.hourMinute=b.hourMinute=-1;a.driveMinutes=b.driveMinutes=-1;
        return a==b;
    }
};
struct ActivityFilter {
    bool privacy=false,autoPrivacy=false,elapsed=true,privacyTimer=false;
    bool character=true,wanted=true,mission=true,zone=true,vehicle=true,money=false;
    bool speed=false,type=false,drive=false,clock=false,weather=false,weapon=false,missionName=false,dynamicActivity=false;
    int preciseLocation=0;
    static ActivityFilter from(const Config& c) {
        ActivityFilter f;
        f.privacy=c.flag("general.bPrivacyMode",false);f.autoPrivacy=c.flag("general.bAutoPrivacy",false);
        f.elapsed=c.flag("general.bElapsedTime");f.privacyTimer=c.flag("general.bPrivacyTimer",false);
        const bool spoiler=c.flag("general.bSpoilerMode",false);
        f.character=c.flag("show.bCharacter")&&!spoiler;f.mission=c.flag("show.bMission")&&!spoiler;
        f.missionName=f.mission&&c.flag("extras.bMissionName",false);
        f.wanted=c.flag("show.bWanted");f.zone=c.flag("show.bZone");f.vehicle=c.flag("show.bVehicle");f.money=c.flag("show.bMoney",false);
        f.speed=c.flag("extras.bSpeed",false);f.type=c.flag("extras.bVehicleType",false);f.drive=c.flag("extras.bDriveTime",false);
        const bool environment=c.integer("custom.iTextStyle",0,0,3)==2||c.flag("extras.bEnvironmentAllFormats",false);
        f.clock=environment&&c.flag("extras.bGameClock",false);f.weather=environment&&c.flag("extras.bWeather",false);f.weapon=c.flag("extras.bWeapon",false);
        f.dynamicActivity=c.flag("extras.bDynamicActivities",false);
        f.preciseLocation=c.integer("custom.iPreciseLocation",0,0,3);
        return f;
    }
    ActivityInput input(const Snapshot& raw,int64_t start) const {
        const bool privateNow=raw.discreet||privacy||(autoPrivacy&&(raw.background||raw.mode==Mode::Cutscene));
        if(!elapsed||start<=0||(privateNow&&!privacyTimer))start=0;
        if(privateNow){Snapshot hidden;hidden.discreet=true;return {hidden,start};}
        Snapshot s=raw.visible();
        s.background=false; // if background mattered, the privacy branch above handled it
        if(!character)s.character=Character::Other;
        if(!mission||s.mission!=1)s.mission=-1;
        if(!missionName||s.mission!=1)s.missionTitle=nullptr;
        if(!wanted||s.wanted<=0||s.wanted>6)s.wanted=-1;
        if(!dynamicActivity||raw.background||s.driving||s.wanted>0||s.mission==1)s.motion=Motion::None;
        if(!zone||!s.zone)s.zone="";
        // In locality-only format, changing districts within the same
        // locality must not rebuild an identical Discord activity.
        else if(preciseLocation==1&&*s.zone) {
            if(const auto* label=find_geo_label(s.zone))s.zone=geo::labels[label->city].name;
        }
        s.zoneReason=GeoReason::Unknown;
        if(!vehicle||!s.driving)s.vehicle[0]=0;
        if(!money||s.money<0)s.money=-1;
        if(!speed||s.speedKmh<0)s.speedKmh=-1;
        if(!type||s.vehicleType>=8)s.vehicleType=0;
        if(!drive||s.driveMinutes<=0)s.driveMinutes=-1;
        if(!clock||s.hourMinute<0)s.hourMinute=-1;
        if(!weather||s.weather>=6)s.weather=0;
        s.weatherRaw=0;
        if(!weapon||s.weapon>2)s.weapon=0;
        return {s,start};
    }
};

// Detailed diagnostics distinguish a confirmed free-roam state (0) from
// unknown (-1); the Discord filter intentionally collapses both to -1.
// Call only after the existing privacy and gameplay-mode checks.
inline int diagnostic_mission_state(const Snapshot& raw) noexcept {
    return raw.mission>=0&&raw.mission<=1?raw.mission:-1;
}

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
    trim_owned(out);return out;
}
inline std::string tidy(std::string s) {
    trim_owned(s); static const char* seps[] = {"·", "|", "•", "—"};
    bool again = true;
    while (again) {
        again = false;
        for (std::string_view x : seps) {
            if (s.size() >= x.size() && s.compare(0, x.size(), x) == 0) { s.erase(0,x.size());trim_owned(s); again = true; }
            if (s.size() >= x.size() && s.compare(s.size() - x.size(), x.size(), x) == 0) { s.erase(s.size()-x.size());trim_owned(s); again = true; }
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
struct ActivityText {
    std::string details,state,character,key,largeExtra,smallExtra;
    bool privateNow=false;
};
inline ActivityText activity_text(const Config& c, const Snapshot& s) {
    ActivityText output;
    auto& details=output.details;auto& state=output.state;
    auto& character=output.character;auto& key=output.key;
    output.privateNow=s.discreet||c.flag("general.bPrivacyMode",false)||
        (c.flag("general.bAutoPrivacy",false)&&(s.background||s.mode==Mode::Cutscene));
    // Do not prepare any private gameplay text or portraits that would be discarded.
    if(output.privateNow){details=c.get("text.sPrivate","En Vice City");return output;}
    const bool spoiler=c.flag("general.bSpoilerMode",false);
    if (c.flag("show.bCharacter")&&!spoiler) switch (s.character) {
        case Character::Jason: key = "jason"; character = c.get("text.sJason", "Jason"); break;
        case Character::Lucia: key = "lucia"; character = c.get("text.sLucia", "Lucia"); break;
        case Character::Mandy: key = "mandy"; character = c.get("text.sMandy", "Mandy"); break;
        default: break;
    }
    auto lang=c.get("general.sdiscordlanguage");if(lang=="sync")lang=c.get("general.slanguage");
    const int l = language_id(lang);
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
            std::string wanted, m = money(c, s);
            if (c.flag("show.bWanted") && s.wanted > 0 && s.wanted <= 6) {
                std::string stars, on = c.get("text.sStar", "★"), off = c.get("text.sNoStar", "☆");
                for (int i = 0; i < 6; i++) stars += i < s.wanted ? on : off;
                wanted = format(c.get("text.sWanted", "Buscado {stars}"), {{"stars", stars}, {"level", std::to_string(s.wanted)}});
            }
            const int style=c.integer("custom.iTextStyle",0,0,3);
            const std::string zone = c.flag("show.bZone") && s.zone ? location_label(s.zone,c.integer("custom.iPreciseLocation",0,0,3)) : "";
            auto addField=[&](std::string_view v){if(!v.empty()){if(!state.empty())state+=" · ";state+=v;}};
            Motion action=Motion::None;
            if(!mission&&wanted.empty()&&c.flag("extras.bDynamicActivities",false))
                action=s.driving?Motion::Driving:s.background?Motion::None:s.motion;
            if(action>Motion::None&&action<=Motion::Driving){
                // Replace the generic free-roam wording instead of adding a third
                // copy of the character/action. Keep location available to the
                // existing weather/clock layout and leave priority states alone.
                const size_t index=size_t(action)-1;
                const std::string verb=motionOnly[index][l];
                const std::string phrase=character.empty()?verb:format(motionWithCharacter[index][l],{{"character",character}});
                const int lf=c.integer("custom.iLocationFormat",0,0,2);
                const int cf=c.integer("custom.iCharacterFormat",0,0,2);
                if(style==3){
                    details=wordPlaying[l];if(!zone.empty())details+=" · "+zone;
                    addField(phrase);
                }else if(style==1){
                    if(zone.empty())details=phrase;
                    else{details=zone;addField(phrase);}
                }else if(lf==2||zone.empty()){
                    details=cf==1?verb:cf==2&&!character.empty()?character+" · "+verb:phrase;
                    if(!zone.empty())details+=" · "+zone;
                    if(cf==1)addField(character);
                }else{
                    details=zone;
                    if(cf==2&&!character.empty()){details=character+" · "+zone;addField(verb);}
                    else if(cf==1&&!character.empty()){addField(character);addField(verb);}
                    else addField(phrase);
                }
                if(c.flag("show.bVehicle")&&s.driving)addField(s.vehicle);
                addField(m);
            }else if(style==1){
                details=mission?c.get("text.sDetailsAnyoneMission","En misión"):!wanted.empty()?c.get("text.sFleeing","Huyendo de la policía"):s.driving?c.get("text.sDriving","Conduciendo"):zone.empty()?std::string(wordPlaying[l]):zone;
                if(!zone.empty()&&details!=zone)details+=" · "+zone;
                state.clear(); if(!character.empty())state=character;
                if(c.flag("show.bVehicle")&&s.driving)addField(s.vehicle);
                addField(wanted);addField(m);
            }else if(style==3){
                details=wordPlaying[l];
                if(!zone.empty())details+=" · "+zone;
                state.clear();
                if(!character.empty())addField(character);
                if(mission)addField(c.get("text.sDetailsAnyoneMission","En misión"));
                if(c.flag("show.bVehicle")&&s.driving)addField(s.vehicle);
                addField(wanted);addField(m);
            }else{
                const int locationFormat=c.integer("custom.iLocationFormat",0,0,2);
                auto templ = character.empty() ? (mission ? c.get("text.sDetailsAnyoneMission", "En misión") : c.get("text.sDetailsAnyone", "En Vice City"))
                                               : (mission ? c.get("text.sDetailsMission", "En misión con {character}") : c.get("text.sDetails", "Jugando con {character}"));
                if (m.empty() && !wanted.empty()) state = wanted;
                else state = tidy(format(wanted.empty() ? c.get("text.sState", "{money}") : c.get("text.sStateWanted", "{wanted} · {money}"), {{"wanted", wanted}, {"money", m}}));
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
                } else {
                    details=format(templ,{{"character",character}});
                }
                auto prepend = [&](std::string_view v) {
                    if(v.empty())return;
                    if(!state.empty())state.insert(0," · ");
                    state.insert(0,v);
                };
                if (c.flag("show.bVehicle") && s.driving) prepend(s.vehicle);
                if (locationFormat == 1 && !zone.empty()) { details = zone; second = true; }
                if (locationFormat == 2 && !zone.empty()) { details = format(templ, {{"character", character}}) + " · " + zone; second = false; }
                const int characterFormat=c.integer("custom.iCharacterFormat",0,0,2);
                if (characterFormat == 1 && !character.empty()) { if(details.find(character)==std::string::npos)prepend(character); second = false; }
                if (characterFormat == 2 && !character.empty()) { if(details.find(character)==std::string::npos)details = character + " · " + details; second = false; }
                if (second && !character.empty()) prepend(format(c.get("text.sDetails", "Jugando con {character}"), {{"character", character}}));
                if(style==2&&!zone.empty()&&!mission&&wanted.empty()&&!s.driving&&locationFormat==0)
                    details=format(wordImmersive[l],{{"zone",zone}});
            }
            // Render the original style first. Distribution touches only optional
            // tokens; the base wording and user-selected formats are kept intact.
            // A pathological custom state exceeding the RPC limit must not drop
            // an existing wanted indicator solely because it is last.
            if(!wanted.empty()&&state.size()>presenceLimit&&presence_has(state,wanted)&&
                !presence_has(fit_presence(state),wanted)){
                const auto at=presence_position(state,wanted);
                const size_t end=at+wanted.size();
                if(at>0){
                    if(end==state.size()&&at>=presenceSeparator.size())state.erase(at-presenceSeparator.size());
                    else if(state.compare(end,presenceSeparator.size(),presenceSeparator)==0)state.erase(at,wanted.size()+presenceSeparator.size());
                    state.insert(0,wanted+std::string(presenceSeparator));
                }
            }
            if((!s.missionTitle||!mission)&&s.speedKmh<0&&!s.vehicleType&&s.driveMinutes<=0&&s.hourMinute<0&&!s.weather&&!s.weapon)break;
            const int distribution=c.integer("custom.iDistribution",2,0,2);
            const size_t softLimit=distribution==0||(distribution==2&&!wanted.empty())?88:distribution==1?presenceLimit:104;
            const bool showImages=c.custom_assets();
            const bool logo=showImages&&!c.get("images.sLarge","logo").empty();
            const bool portrait=showImages&&!key.empty()&&!c.get("images.s"+key).empty();
            const bool main=portrait&&(!logo||c.flag("images.bPortraitMain"));
            auto contains=[&](std::string_view value){
                return value.empty()||presence_has(details,value)||presence_has(state,value)||
                    presence_has(output.largeExtra,value)||presence_has(output.smallExtra,value);
            };
            auto hover=[&](std::string_view value){
                if(contains(value))return true;
                auto& logoText=main?output.smallExtra:output.largeExtra;
                auto& portraitText=main?output.largeExtra:output.smallExtra;
                if(logo&&presence_append(logoText,value,108))return true;
                return portrait&&presence_append(portraitText,value,108);
            };
            auto append=[&](std::string_view value,bool priority=false){
                if(contains(value))return;
                // A real, confirmed mission title gets first choice of visible
                // space ahead of weather, speed, type, driving time and weapon.
                if(priority){
                    if(!presence_append(state,value,presenceLimit)&&
                       !presence_append(details,value,presenceLimit))hover(value);
                    return;
                }
                if(presence_append(state,value,softLimit))return;
                if(distribution!=0&&presence_append(details,value,softLimit))return;
                if(!hover(value)){
                    if(!presence_append(state,value,presenceLimit)&&distribution!=0)
                        presence_append(details,value,presenceLimit);
                }
            };
            if (mission && s.missionTitle && c.flag("extras.bMissionName",false)) append(s.missionTitle,true);
            // Environment still needs the existing option/style gate. Keep the
            // clock and weather together, after the actual location where possible.
            if(style==2||c.flag("extras.bEnvironmentAllFormats",false)){
                std::string env;
                if(c.flag("extras.bWeather",false)&&s.weather&&s.weather<6){
                    static constexpr Words names[]={wordClear,wordClear,wordCloudy,wordRain,wordThunder,wordFog};
                    if(c.flag("extras.bMinimalIcons",false)){
                        static constexpr const char* symbols[]={"","☀︎","☁︎","☂︎","ϟ","≋"};
                        env=(s.weather==1&&s.hourMinute>=0&&(s.hourMinute<360||s.hourMinute>=1200))?"☾":symbols[s.weather];
                        env+=" ";
                    }
                    env+=names[s.weather][l];
                    if(contains(env))env.clear();
                }
                if(c.flag("extras.bGameClock",false)&&s.hourMinute>=0&&s.hourMinute<1440){
                    char hhmm[20];const int h=s.hourMinute/60,mn=s.hourMinute%60;
                    if(c.flag("extras.bClock12h",false))std::snprintf(hhmm,sizeof hhmm,"%d:%02d %s",h%12?h%12:12,mn,h<12?"AM":"PM");
                    else std::snprintf(hhmm,sizeof hhmm,"%02d:%02d",h,mn);
                    if(!contains(hhmm))presence_append(env,hhmm,presenceLimit);
                }
                if(!contains(env)){
                    auto besideZone=[&](std::string& line){
                        if(zone.empty()||line.size()+presenceSeparator.size()+env.size()>softLimit)return false;
                        const auto pos=line.find(zone);
                        if(pos==std::string::npos)return false;
                        // Some translations (notably Japanese) place a
                        // grammatical suffix after the zone. Insert after the
                        // entire existing phrase, never split that suffix.
                        const size_t end=pos+zone.size();
                        const size_t boundary=line.find(presenceSeparator,end);
                        line.insert(boundary==std::string::npos?line.size():boundary,
                                    std::string(presenceSeparator)+env);return true;
                    };
                    if(!besideZone(details)&&!besideZone(state))append(env);
                }
            }
            // Expanded: keep vehicle-specific data together with the existing
            // vehicle phrase when possible. Never change the base style or
            // push mission/wanted out of their existing visible positions.
            auto vehicleExtra=[&](std::string_view value){
                if(contains(value))return;
                if(distribution==1&&s.driving&&s.vehicle[0]){
                    auto prefer=[&](std::string& line){
                        return line.find(s.vehicle)!=std::string::npos&&presence_append(line,value,presenceLimit);
                    };
                    if(prefer(details)||prefer(state))return;
                }
                append(value);
            };
            if (c.flag("extras.bSpeed",false) && s.speedKmh >= 0) vehicleExtra(c.flag("custom.iSpeedUnit",false) ? std::to_string(int(std::lround(s.speedKmh * 0.621371)))+" mph" : std::to_string(s.speedKmh)+" km/h");
            if (c.flag("extras.bVehicleType",false) && s.vehicleType) {
                static constexpr Words names[]={wordVehicle,wordCar,wordMotorcycle,wordBoat,wordHelicopter,wordPlane,wordBicycle,wordVehicle};
                if (s.vehicleType < std::size(names)) vehicleExtra(names[s.vehicleType][l]);
            }
            if (c.flag("extras.bDriveTime",false) && s.driveMinutes > 0) vehicleExtra(std::to_string(s.driveMinutes) + wordDriveMin[l]);
            if (c.flag("extras.bWeapon",false) && s.weapon == 1) append(wordEquipped[l]);
            if (c.flag("extras.bWeapon",false) && s.weapon == 2) append(wordUnarmed[l]);
            break;
        }
    }
    return output;
}
inline Json activity(const Config& c,const Snapshot& s,int64_t start,bool allowExternalArtwork=true) {
    auto text=activity_text(c,s);
    const bool privateNow=text.privateNow;
    const auto& character=text.character;const auto& key=text.key;
    Json a=Json::object();
    auto put=[&](Json& obj,const char* k,std::string_view val,size_t max=128) {
        auto v=max==presenceLimit?fit_presence(val,max):shorten(val,max);if(!v.empty())obj[k]=std::move(v);
    };
    put(a,"details",text.details);put(a,"state",text.state);
    if ((!privateNow || c.flag("general.bPrivacyTimer",false)) && c.flag("general.bElapsedTime") && start > 0) a["timestamps"] = {{"start", start}};
    if (c.custom_assets()) {
        Json assets=Json::object();
        auto logo = c.get("images.sLarge", "logo"), title = c.get("images.sLargeText", "Grand Theft Auto VI");
        std::string portrait = (s.mode == Mode::Playing && !key.empty()) ? c.get("images.s" + key) : std::string();
        bool main = !portrait.empty() && (logo.empty() || c.flag("images.bPortraitMain"));
        put(assets, "large_image", main ? portrait : logo, 256);
        if (assets.contains("large_image")) put(assets, "large_text", text.largeExtra.empty()?(main ? character : title):text.largeExtra);
        put(assets, "small_image", main ? logo : portrait, 256);
        if (assets.contains("small_image")) put(assets, "small_text", text.smallExtra.empty()?(main ? title : character):text.smallExtra);
        if (!assets.empty()) a["assets"] = std::move(assets);
    } else if (allowExternalArtwork) {
        // User-selected static art, including in privacy mode. Discord resolves
        // the whole validated URL; never truncate it or send a click override.
        const auto url=c.external_artwork();
        if(!url.empty())a["assets"] = {{"large_image", std::string(url)}};
    }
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
inline bool activity_error(const Json& j,std::string_view nonce) {
    return !nonce.empty()&&has_string(j,"nonce",nonce)&&has_string(j,"evt","ERROR");
}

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
