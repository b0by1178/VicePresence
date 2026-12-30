// VicePresence 0.10.1 host-independent tests: core, sampler, settings/migration, diagnostics.
// Build: g++ -std=c++17 -Ithird_party -Isrc tests/test.cpp -o test && ./test   (run from the project root)
#include "mock.hpp"
#include "settings.hpp"
#include "diag.hpp"
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <vector>
using namespace vp;
static int checks = 0, failures = 0;
// Every check is tallied under the current SECTION. "--group <name>" (see groups below) still runs
// the whole file, then reports and returns the result of that group's sections only.
static const char* section = "setup";
static std::vector<std::pair<std::string, std::pair<int, int>>> tally; // section -> (checks, failures), in order
static std::pair<int, int>& here() { for (auto& t : tally) if (t.first == section) return t.second; tally.push_back({section, {0, 0}}); return tally.back().second; }
#define SECTION(name) (section = (name))
#define CHECK(...) do { ++checks; auto& t_ = here(); ++t_.first; if (!(__VA_ARGS__)) { ++failures; ++t_.second; std::cerr << "FAIL [" << section << "] " << __LINE__ << ": " << #__VA_ARGS__ << "\n"; } } while (0)
static const std::map<std::string, std::vector<std::string>> groups = {
    {"scheduler", {"Sampler: state probe", "Sampler: spreading, intervals, caches", "Functional transitions (audit 0.7.2)", "Discord gate and presence view"}},
    {"config_migration", {"INI", "Old, incomplete or invalid settings", "Preferences, languages and migration"}},
};
static Config load(const char* path) { std::ifstream f(path, std::ios::binary); if (!f) { std::cerr << "missing " << path << "\n"; std::exit(2); } return parse_ini(f); }
static Config fromText(const std::string& s) { std::istringstream in(s); return parse_ini(in); }

// Runs the sampler with ticks every 'step' ms for 'seconds'; returns the highest number of natives seen in one tick.
static int simulate(Sampler& s, Clock::time_point& t, int seconds, int step = 33, int* maxTasks = nullptr) {
    int worst = 0;
    for (int i = 0; i < seconds * 1000 / step; ++i) {
        uint64_t r0 = 0; for (auto r : s.runs) r0 += r;
        int before = mock::total;
        s.tick(t);
        uint64_t r1 = 0; for (auto r : s.runs) r1 += r;
        worst = std::max(worst, mock::total - before);
        if (maxTasks) *maxTasks = std::max(*maxTasks, int(r1 - r0));
        t += std::chrono::milliseconds(step);
    }
    return worst;
}

int main(int argc, char** argv) {
    const char* group = argc > 2 && std::strcmp(argv[1], "--group") == 0 ? argv[2] : nullptr;
    if (group && !groups.count(group)) { std::cerr << "unknown group " << group << "\n"; return 2; }
    SECTION("INI");
    auto base = load("dist/VicePresence.ini");
    CHECK(base.warnings.empty());
    CHECK(base.valid_id() && base.game_identity() && !base.custom_assets());
    CHECK(!base.flag("show.bMoney", true));          // total money off by default
    CHECK(!base.flag("diagnostics.bLog", true) && !base.flag("diagnostics.bPerf", true));
    CHECK(base.flag("performance.bAdaptiveSampling", false) && base.flag("performance.bSuspendWhenDiscordDown", false));
    CHECK(base.update_ms() == 15000 && base.budget_us() == 500);
    for (auto& kv : base.v) CHECK(!obsolete_key(kv.first));
    {
        auto o = Options::from(base);
        CHECK(o.interval[Core] == 1000 && o.interval[Wanted] == 2000 && o.interval[Who] == 3000 && o.interval[Vehicle] == 3000);
        CHECK(o.interval[Mission] == 5000 && o.interval[Zone] == 10000 && o.interval[Money] == 30000 && !o.money && o.budgetUs == 500);
    }
    auto c = fromText("\xef\xbb\xbf[Discord]\r\nsApplicationId = 1584830952230625523\r\n[Performance]\niDiscordMinIntervalMs=1\niBudgetUs=999999\n[General]\nbPrivacyMode = false\n");
    CHECK(c.valid_id() && c.update_ms() == 4000 && c.budget_us() == 5000 && !c.flag("general.bPrivacyMode"));
    auto bad = c; bad.v["discord.sapplicationid"] = "abc"; CHECK(!bad.valid_id());
    auto old = load("tests/fixtures/VicePresence.0.7.0.ini");
    CHECK(old.valid_id());
    { int n = 0; for (auto& kv : old.v) n += obsolete_key(kv.first); CHECK(n >= 10); }

    SECTION("sanitize");
    char buf[16];
    CHECK(sanitize("  Ban\x01shee  ", buf, sizeof buf) == 8 && std::string(buf) == "Ban shee");
    CHECK(sanitize("ab\xff\xfe" "cd", buf, sizeof buf) == 4 && std::string(buf) == "abcd");
    CHECK(sanitize("ñññññññññ", buf, 6) == 4 && std::string(buf) == "ññ"); // never cuts a character in half
    CHECK(shorten("Infernus\x01\xff", 40) == "Infernus");

    SECTION("Sampler: state probe");
    auto h = mock::host();
    mock::reset();
    Sampler s; s.h = &h; s.hooks = mock::hooks();
    auto t = Clock::now() + 1h; // simulated clock ahead of the real one: the budget never trips here
    s.configure(base, t);
    mock::stateKnown = mock::allKnown;
    s.tick(t);
    CHECK(s.snap.mode == Mode::Playing);
    CHECK(mock::total == 1);                                    // gameState answers the rest: only PLAYER_PED_ID
    CHECK(mock::calls[n::IS_SCREEN_FADED_OUT] == 0 && mock::calls[n::IS_PLAYER_PLAYING] == 0);
    // Without gameState the natives are the fallback (0.7.1 behaviour).
    {
        mock::reset(); Sampler f; f.h = &h; f.hooks = mock::hooks(false); auto tf = Clock::now() + 1h; f.configure(base, tf);
        auto probe=[&]{for(int i=0;i<6;++i){f.tick(tf);tf+=33ms;}}; probe(); CHECK(f.snap.mode == Mode::Playing && mock::total == 5);
        mock::faded = true; tf += 2s; probe(); CHECK(f.snap.mode == Mode::Loading); mock::faded = false;
        mock::dead = true; tf += 2s; probe(); CHECK(f.snap.mode == Mode::Dead); mock::dead = false;
        mock::playing = false; tf += 2s; probe(); CHECK(f.snap.mode == Mode::Loading); mock::playing = true;
        mock::noPed = true; tf += 2s; probe(); CHECK(f.snap.mode == Mode::Menu); mock::noPed = false;
        mock::failAll = true; tf += 2s; probe(); CHECK(f.snap.mode == Mode::Uncertain); mock::failAll = false;
        mock::capability = false; int before = mock::total; tf += 2s; probe(); CHECK(f.snap.mode == Mode::Uncertain && mock::total == before); mock::capability = true;
        mock::menuOpen = true; tf += 2s; probe(); CHECK(f.snap.mode == Mode::ModMenu); mock::menuOpen = false;
    }
    // gameState screens: no natives at all, no secondary queries.
    {
        struct Case { uint32_t bit; Mode mode; } cases[] = {{1u, Mode::Loading}, {8u, Mode::Map}, {16u, Mode::Paused}, {32u, Mode::Paused},
            {64u, Mode::Switching}, {128u, Mode::Cutscene}, {256u, Mode::Dead}, {2048u, Mode::ModMenu}, {2u, Mode::Loading}, {0x80000000u, Mode::Loading}};
        for (auto cs : cases) {
            mock::reset(); mock::stateKnown = mock::allKnown; mock::stateBits = cs.bit;
            Sampler g; g.h = &h; g.hooks = mock::hooks(); auto tg = Clock::now() + 1h; g.configure(base, tg);
            simulate(g, tg, 12);
            CHECK(g.snap.mode == cs.mode); CHECK(mock::total == 0);
        }
        // Unknown bits are "can't tell", never "no": a bit outside KNOWN is ignored.
        CHECK(state_mode(8u, 0u) == Mode::Playing && state_mode(8u | 1024u | 512u, mock::allKnown) == Mode::Map);
        CHECK(state_mode(1024u | 512u, mock::allKnown) == Mode::Playing); // phone and shop no longer change the state
        CHECK(state_mode(32u | 0x80000000u, mock::allKnown) == Mode::Paused);
    }

    SECTION("Sampler: spreading, intervals, caches");
    mock::reset(); mock::stateKnown = mock::allKnown; mock::wanted = 2;
    Sampler p; p.h = &h; p.hooks = mock::hooks(); auto tp = Clock::now() + 1h;
    auto withMoney = base; withMoney.v["show.bmoney"] = "1"; withMoney.v["diagnostics.bperf"]="1";
    p.configure(withMoney, tp);
    int maxTasks = 0;
    int worst = simulate(p, tp, 60, 33, &maxTasks);
    CHECK(maxTasks <= 2);                                     // never every query in one frame
    CHECK(worst <= 2);                                        // natives in the busiest tick
    CHECK(p.snap.mode == Mode::Playing && p.snap.character == Character::Lucia && p.snap.wanted == 2);
    CHECK(std::string(p.snap.zone) == "Key Lento" && p.snap.money == 1000 && p.snap.mission == 0 && !p.snap.driving);
    CHECK(mock::calls[n::GET_ENTITY_MODEL] == 2);             // character cached: once, re-checked after 30 s
    CHECK(mock::moneyCalls / 4 <= 3);                         // total money every 30 s (+ first read)
    CHECK(mock::calls[n::GET_ENTITY_COORDS] <= 7);            // zone every 10 s, 20 s when stable
    CHECK(mock::calls[n::GET_PLAYER_WANTED_LEVEL] >= 25 && mock::calls[n::GET_PLAYER_WANTED_LEVEL] <= 31); // every 2 s
    CHECK(p.runs[Core] >= 58 && p.runs[Core] <= 61);         // state probe every 1 s
    std::cout << "natives in 60 s of play (on foot, money on): " << mock::total << ", busiest tick: " << worst << ", spread: " << p.spread << "\n";
    // Driving: name read once per vehicle model, then cached.
    mock::inVehicle = true;
    int labelsBefore = mock::labels;
    simulate(p, tp, 30);
    CHECK(p.snap.driving && std::string(p.snap.vehicle) == "Banshee");
    CHECK(mock::labels - labelsBefore == 1);
    CHECK(mock::calls[n::GET_PED_IN_VEHICLE_SEAT] >= 2 && mock::calls[n::GET_PED_IN_VEHICLE_SEAT] <= 6); // refresh seat, not every tick
    mock::passenger = true; mock::car = 5; simulate(p, tp, 4);
    CHECK(!p.snap.driving && std::string(p.snap.vehicle) == "Banshee"); // passenger: vehicle shown, not "driving"
    mock::passenger = false; mock::carModel = 0x5678; mock::car = 6; simulate(p, tp, 4);
    CHECK(p.snap.driving && std::string(p.snap.vehicle) == "Infernus");
    mock::inVehicle = false; simulate(p, tp, 4);
    CHECK(!p.snap.driving && p.snap.vehicle[0] == 0);
    // Character switch: new ped handle invalidates the caches.
    int models = mock::calls[n::GET_ENTITY_MODEL];
    mock::ped = 11; mock::pedModel = 0xfbf1dae41545b75dULL; simulate(p, tp, 4);
    CHECK(p.snap.character == Character::Jason && mock::calls[n::GET_ENTITY_MODEL] > models);
    // Loading a save: caches dropped, everything read again.
    mock::stateBits = 1u; simulate(p, tp, 3); CHECK(p.snap.mode == Mode::Loading);
    mock::stateBits = 0; mock::pos[0] = 1784; mock::pos[1] = 494; simulate(p, tp, 2);
    CHECK(p.snap.mode == Mode::Playing && std::string(p.snap.zone) == "Ocean Beach");
    // Minimised / covered: state probe every 5 s, no secondary queries.
    mock::inView = false; simulate(p, tp, 2); { int n0 = mock::total; uint64_t core0 = p.runs[Core];
    simulate(p, tp, 20); CHECK(p.level == Level::Background && p.runs[Core] - core0 <= 5 && mock::total - n0 <= 5); }
    mock::inView = true;
    // Privacy mode: only the state probe.
    { auto priv = base; priv.v["general.bprivacymode"] = "1"; p.configure(priv, tp); int n0 = mock::total; uint64_t core0 = p.runs[Core];
      simulate(p, tp, 10); CHECK(mock::total - n0 == int(p.runs[Core] - core0)); }
    // Disabled options are never queried.
    { mock::reset(); mock::stateKnown = mock::allKnown; Sampler q; q.h = &h; q.hooks = mock::hooks(); auto tq = Clock::now() + 1h;
      auto off = base; for (auto k : {"show.bwanted", "show.bcharacter", "show.bzone", "show.bmission", "show.bmoney", "show.bvehicle"}) off.v[k] = "0";
      q.configure(off, tq); simulate(q, tq, 30);
      CHECK(mock::calls[n::GET_PLAYER_WANTED_LEVEL] == 0 && mock::calls[n::GET_ENTITY_COORDS] == 0 && mock::moneyCalls == 0 && mock::calls[n::GET_ENTITY_MODEL] == 0);
      CHECK(mock::calls[n::IS_PED_IN_ANY_VEHICLE] > 0); // "Driving" state still detected
      // Disabled VicePresence: nothing at all.
      auto none = base; none.v["general.benabled"] = "0"; q.configure(none, tq); int n0 = mock::total; simulate(q, tq, 10); CHECK(mock::total == n0); }
    // Budget: slow natives (300 us each) with a 500 us budget defer secondary queries to later ticks.
    { mock::reset(); mock::stateKnown = mock::allKnown; mock::costUs = 300; Sampler b; b.h = &h; b.hooks = mock::hooks();
      auto money = base; money.v["show.bmoney"] = "1"; money.v["diagnostics.bperf"]="1"; b.configure(money, Clock::now());
      b.tick(Clock::now());                           // enter gameplay
      for (auto& due : b.due) due = Clock::now();     // worst case: every query due in the same tick
      int longest = 0, peakCalls=0;
      for (int i = 0; i < 400; ++i) { auto t0 = Clock::now();int before=mock::total;b.tick(t0);peakCalls=std::max(peakCalls,mock::total-before);longest = std::max<int>(longest, int(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - t0).count())); mock::spin(2000); }
      CHECK(b.deferred > 0);                     // some queries waited for the next tick
      CHECK(b.snap.wanted == 0 && b.snap.character == Character::Lucia && std::string(b.snap.zone) == "Key Lento"); // but all ran eventually
      std::cout << "budget test: longest tick " << longest << " us with 300 us natives, deferred " << b.deferred << "\n";
      CHECK(peakCalls<=2); } // OS scheduling may preempt; wall time is informational
    // Money: total of the four accounts; unreadable part = unknown, never a partial sum.
    { Sampler v; v.h=&h;v.hooks=mock::hooks();
      for(int i=0;i<4;++i){v.budget={Clock::now()+1h,500,0};if(v.money_stage())break;}
      CHECK(v.snap.money==1000);
      mock::money[2]=-1;
      for(int i=0;i<4;++i){v.budget={Clock::now()+1h,500,0};if(v.money_stage())break;}
      CHECK(v.snap.money==-1);mock::money[2]=300; }
    { Sampler v; v.h = &h; v.hooks = mock::hooks(); v.hooks.money = nullptr; for(int i=0;i<5;++i){v.budget={Clock::now()+1h,500,0};if(v.money_stage())break;} CHECK(v.snap.money==600); } // VISE fallback
    CHECK(hook_version(0x002300) == "0.35.0");

    SECTION("Functional transitions (audit 0.7.2)");
    {
        mock::reset(); mock::stateKnown = mock::allKnown;
        Sampler f; f.h = &h; f.hooks = mock::hooks(); auto tf = Clock::now() + 1h;
        f.configure(base, tf); simulate(f, tf, 12);
        CHECK(f.snap.mode == Mode::Playing && f.snap.wanted == 0 && f.snap.mission == 0);
        mock::wanted = 3; simulate(f, tf, 3); CHECK(f.snap.wanted == 3);          // wanted level rises
        mock::wanted = 0; simulate(f, tf, 3); CHECK(f.snap.wanted == 0);          // and clears
        mock::mission = 1; simulate(f, tf, 22); CHECK(f.snap.mission == 1);       // mission starts
        mock::mission = 0; simulate(f, tf, 22); CHECK(f.snap.mission == 0);       // and ends
        mock::pos[0] = -562.7f; mock::pos[1] = 34.1f; simulate(f, tf, 22); CHECK(std::string(f.snap.zone) == "Downtown"); // location change
        int coords = mock::calls[n::GET_ENTITY_COORDS];
        mock::stateBits = 256u; simulate(f, tf, 2); CHECK(f.snap.mode == Mode::Dead && f.snap.visible().zone[0] == 0); // death
        mock::stateBits = 0; simulate(f, tf, 2); CHECK(f.snap.mode == Mode::Playing && mock::calls[n::GET_ENTITY_COORDS] > coords); // caches re-read
        for (uint32_t bit : {128u, 16u, 8u, 64u}) {                                // cutscene, pause, map, switch: no natives on screen
            mock::stateBits = bit; simulate(f, tf, 1); int n0 = mock::total; simulate(f, tf, 10); CHECK(mock::total == n0);
        }
        mock::stateBits = 0; simulate(f, tf, 2); CHECK(f.snap.mode == Mode::Playing);
        mock::stateBits = 16u; simulate(f, tf, 1);                                // adaptive: paused = state probe every 2 s
        { uint64_t c0 = f.runs[Core]; simulate(f, tf, 20); CHECK(f.runs[Core] - c0 >= 9 && f.runs[Core] - c0 <= 11); }
        mock::stateBits = 0;
        // Mod switched off and on again: nothing while off, fresh data right after.
        auto off = base; off.v["general.benabled"] = "0"; f.configure(off, tf);
        { int n0 = mock::total; simulate(f, tf, 5); CHECK(mock::total == n0); }
        f.configure(base, tf); mock::wanted = 4; simulate(f, tf, 2); CHECK(f.snap.wanted == 4); mock::wanted = 0;
    }
    SECTION("Discord gate and presence view"); // should_sample (plugin.cpp) and what the Discord thread shows for a silent game thread
    CHECK(should_sample(true, true, true) && !should_sample(true, false, true) && should_sample(true, false, false) && !should_sample(false, true, false));
    {
        Snapshot live; live.mode = Mode::Playing; live.wanted = 2;
        CHECK(presence_view(live, 0, 5000).mode == Mode::Loading);              // no game tick yet
        CHECK(presence_view(live, 1000, 16000) == live);                        // fresh
        CHECK(presence_view(live, 1000, 16001).mode == Mode::Uncertain && presence_view(live, 1000, 16001).wanted == -1); // silent > 15 s
    }
    SECTION("Old, incomplete or invalid settings");
    {
        auto bad = fromText("[performance]\niBudgetUs=abc\niWantedIntervalMs=-5\niDiscordMinIntervalMs=999999999999\n[show]\nbMoney=maybe\n");
        CHECK(bad.budget_us() == 500 && bad.update_ms() == 15000);
        auto o = Options::from(bad); CHECK(o.interval[Wanted] == 500 && !o.money && o.budgetUs == 500 && o.interval[Zone] == 10000);
        auto empty = fromText(""); auto oe = Options::from(empty); CHECK(oe.enabled && !oe.money && !oe.privacy && oe.budgetUs == 500);
        // Options of removed features set to 1 in an old INI change nothing.
        auto old = base; for (auto k : {"show.bspeed", "show.bmph", "show.bdynamic", "show.bnearbyname", "text.sshop"}) old.v[k] = "1"; // removed options
        Snapshot sp; sp.mode = Mode::Playing; sp.zone = "Key Lento"; sp.driving = true; std::strcpy(sp.vehicle, "Banshee"); sp.wanted = 1;
        CHECK(activity(Preferences::load(old).apply(old), sp, 0) == activity(Preferences::load(base).apply(base), sp, 0));
        // An old INI that turned mission detection off keeps it off.
        auto noMem = base; noMem.v["general.bmissionmemory"] = "0"; CHECK(!Options::from(noMem).mission && Options::from(base).mission);
    }

    SECTION("Snapshot");
    Snapshot a1, a2; CHECK(a1 == a2);
    a2.zone = "Key Lento"; CHECK(a1 != a2);
    a1.zone = "Key Lento"; CHECK(a1 == a2);
    std::strcpy(a2.vehicle, "Banshee"); CHECK(a1 != a2);
    Snapshot paused = a2; paused.mode = Mode::Paused; CHECK(paused.visible() == Snapshot{} || paused.visible().mode == Mode::Paused);
    CHECK(paused.visible().vehicle[0] == 0 && paused.visible().zone[0] == 0);

    SECTION("activity text");
    auto cfg = Preferences::load(base).apply(base);
    Snapshot g; g.mode = Mode::Playing; g.character = Character::Jason; g.zone = "Key Lento"; g.wanted = 0; g.mission = 0;
    auto act = activity(cfg, g, 123);
    CHECK(act["details"] == "Explorando Key Lento" && act["state"] == "Jugando con Jason" && act["timestamps"]["start"] == 123);
    CHECK(act.contains("assets")&&act["assets"].size()==1&&act["assets"]["large_image"]==kPreviousGameLogoUrl);
    CHECK(!activity(cfg,g,123,false).contains("assets")); // disabled after an explicit RPC rejection
    auto original=cfg;original.v["images.iimagemode"]="1";
    CHECK(!activity(original,g,123).contains("assets"));
    auto noArt=act;noArt.erase("assets");CHECK(noArt==activity(original,g,123));
    CHECK(activity_error(Json{{"nonce","7"},{"evt","ERROR"}},"7"));
    CHECK(!activity_error(Json{{"nonce","8"},{"evt","ERROR"}},"7"));
    CHECK(!activity_error(Json{{"nonce","7"},{"evt",nullptr}},"7"));
    CHECK(!activity_error(Json{{"nonce",""},{"evt","ERROR"}},""));
    auto own=cfg; own.v["discord.sapplicationid"]=std::string(kVicePresenceApplicationId);
    CHECK(!own.game_identity()&&own.custom_assets());
    CHECK(activity(own,g,123)["assets"]["large_image"] == "logo_gta6_discord_1024");
    g.driving = true; std::strcpy(g.vehicle, "Banshee");
    act = activity(cfg, g, 0); CHECK(act["details"] == "Conduciendo por Key Lento" && act["state"] == "Jugando con Jason · Banshee" && !act.contains("timestamps"));
    g.wanted = 3; act = activity(cfg, g, 0); CHECK(act["details"] == "Huyendo de la policía en Key Lento");
    CHECK(act["state"].get<std::string>().find("★★★☆☆☆") != std::string::npos);
    g.mission = 1; act = activity(cfg, g, 0); CHECK(act["details"] == "En misión en Key Lento");
    g.zone = ""; act = activity(cfg, g, 0); CHECK(act["details"] == "En misión con Jason");
    g.mission = 0; act = activity(cfg, g, 0); CHECK(act["details"] == "Huyendo de la policía");
    g.wanted = 0; act = activity(cfg, g, 0); CHECK(act["details"] == "Conduciendo" && act["state"] == "Jugando con Jason · Banshee");
    g.money = 1234567; act = activity(cfg, g, 0); CHECK(act["state"] == "Jugando con Jason · Banshee"); // money off by default
    auto mcfg = cfg; mcfg.v["show.bmoney"] = "1"; act = activity(mcfg, g, 0); CHECK(act["state"] == "Jugando con Jason · Banshee · $1,234,567");
    auto portrait = own; portrait.v["images.sjason"] = "jason_art"; act = activity(portrait, g, 0);
    CHECK(act["assets"]["large_image"] == "jason_art" && act["assets"]["small_image"] == "logo_gta6_discord_1024");
    auto priv = own; priv.v["general.bprivacymode"] = "1"; act = activity(priv, g, 0);
    CHECK(act["details"] == "En Vice City" && !act.contains("state") && act["assets"]["large_image"] == "logo_gta6_discord_1024" && !act["assets"].contains("small_image"));
    struct ModeText { Mode m; const char* es; } modes[] = {{Mode::Paused, "En pausa"}, {Mode::Map, "Consultando el mapa"}, {Mode::Cutscene, "Viendo una cinemática"},
        {Mode::Loading, "Cargando partida"}, {Mode::Switching, "Cambiando de personaje"}, {Mode::Dead, "Eliminado"}, {Mode::Menu, "En el menú"}};
    for (auto mt : modes) { Snapshot m; m.mode = mt.m; CHECK(activity(cfg, m, 0)["details"] == mt.es); }
    for (const char* removed : {"km/h", "mph", "Cartera", "Banco", "Escondite", "teléfono", "compras", "Personalizando", "Cerca de"}) {
        CHECK(activity(mcfg, g, 0).dump().find(removed) == std::string::npos);
    }

    SECTION("Preferences, languages and migration");
    auto def = Preferences::load(base);
    CHECK(def.lang() == 0 && def.values[Enabled] && !def.values[Privacy] && !def.values[ShowMoney] && !def.values[Log] && !def.values[Perf] && def.values[DiscordLang] == 0 && def.key == 116);
    auto user = load("tests/fixtures/VicePresence.user.0.7.1.ini");
    Migration mig; auto up = Preferences::load(base, user, &mig);
    CHECK(mig.needed() && mig.obsolete == 5 && !mig.fromMask); // iCustomMask, smoney, bdynamic, bspeed, bmph
    CHECK(up.lang() == 1 && up.values[DiscordLang] == 0 && up.discordLang() == 1);
    CHECK(up.values[Enabled] && !up.values[Privacy] && up.values[Elapsed] && up.values[ShowCharacter] && up.values[ShowWanted] && up.values[ShowMission]);
    CHECK(up.values[ShowZone] && up.values[ShowVehicle] && up.values[ShowImages] && up.values[ShowMoney]); // the user's own choice is kept
    auto text = up.serialize();
    for (const char* gone : {"iCustomMask", "smoney", "bdynamic=", "bmph", "[looks]", "bnearbyname"}) CHECK(text.find(gone) == std::string::npos);
    CHECK(!up.values[ExtraActivity] && text.find("bdynamicactivities=0") != std::string::npos); // legacy bdynamic must not activate the new extra
    CHECK(text.find("[diagnostics]") != std::string::npos && text.find("slanguage=en") != std::string::npos && text.find("sdiscordlanguage=sync") != std::string::npos);
    Migration again; auto reread = Preferences::load(base, fromText(text), &again);
    CHECK(reread == up && !again.needed());
    // A file with only the old mask: values come from its bits (old layout decoded).
    Migration mm; auto masked = Preferences::load(base, fromText("[general]\niCustomMask=14200\n"), &mm);
    CHECK(mm.fromMask && mm.obsolete == 1 && !masked.values[ExtraActivity]);
    CHECK(!masked.values[Privacy] && masked.values[ShowCharacter] && masked.values[ShowWanted] && masked.values[ShowMission] && masked.values[ShowMoney]);
    CHECK(masked.values[Elapsed] && masked.values[ShowImages] && masked.values[ShowZone] && masked.values[ShowVehicle]);
    auto masked2 = Preferences::load(base, fromText("[general]\niCustomMask=4\n"));
    CHECK(masked2.values[Privacy] && !masked2.values[ShowCharacter] && !masked2.values[ShowZone] && !masked2.values[ShowMoney] && !masked2.values[Elapsed]);
    auto looks = Preferences::load(base, fromText("[looks]\nlucia_123=2\n[portraits]\nlucia_2=x\n[show]\nbzone=0\n"), &mm);
    CHECK(!looks.values[ShowZone]);
    // Discord language: independent from the menu, or synced.
    auto pt = def; pt.values[DiscordLang] = 3; auto ptc = pt.apply(base);
    CHECK(pt.discordLang() == 2 && pt.lang() == 0);
    Snapshot d; d.mode = Mode::Playing; d.zone = "Key Lento"; d.driving = true;
    CHECK(activity(ptc, d, 0)["details"] == "Dirigindo por Key Lento");
    auto en = def; en.values[Lang] = 1; auto enc = en.apply(base);
    CHECK(activity(enc, d, 0)["details"] == "Driving through Key Lento");
    d.mode = Mode::Dead; CHECK(activity(enc, d, 0)["details"] == "Wasted");
    auto noimg = def; noimg.values[ShowImages] = 0; CHECK(noimg.apply(base).get("images.slarge").empty());

    SECTION("Rate limit and reconnect");
    Rate r; auto t0 = Clock::now();
    CHECK(r.allowed(t0, 15000)); r.mark(t0);
    CHECK(!r.allowed(t0 + 14s, 15000) && r.allowed(t0 + 15s, 15000) && r.allowed(t0 + 4s, 4000));
    CHECK(r.wait(t0 + 10s, 15000) > 4900ms && r.wait(t0 + 10s, 15000) < 5100ms);
    for (int i = 1; i < 5; ++i) r.mark(t0 + std::chrono::seconds(i));
    CHECK(!r.allowed(t0 + 6s, 0) && r.allowed(t0 + 20s, 0));
    Backoff bo; int seq[] = {1, 2, 4, 8, 16, 32, 60, 60};
    for (int v : seq) CHECK(bo.next().count() == v);
    bo.reset(); CHECK(bo.next().count() == 1);

    SECTION("Diagnostics");
    Histogram hist;
    for (int i = 0; i < 990; ++i) hist.add(50);
    for (int i = 0; i < 10; ++i) hist.add(4000);
    CHECK(hist.n == 1000 && hist.max == 4000 && hist.average() == 89 && hist.percentile(99) == 60 && hist.percentile(99.5) == 4000);
    hist.add(50000); CHECK(hist.max == 50000 && hist.percentile(100) == 50000);
    LogRing ring;
    ring.push("off", true); CHECK(ring.drain().empty());   // disabled: nothing kept
    ring.on = true;
    for (int i = 0; i < 100; ++i) ring.push("linea " + std::to_string(i), true);
    auto out = ring.drain();
    CHECK(out.find("36 lineas descartadas") != std::string::npos && out.find("linea 99") != std::string::npos && out.find("linea 35\r") == std::string::npos);
    CHECK(ring.drain().empty());
    PerfWindow w; w.hist.add(100);
    auto line = w.summary(10, 2, 3, 4, 30.0);
    CHECK(line.find("medio=100us") != std::string::npos && line.find("p99=") != std::string::npos && line.find("nativas=10") != std::string::npos && line.find("aplazadas=2") != std::string::npos);
    CHECK(w.hist.n == 0 && w.natives0 == 10);

    SECTION("Menu model");
    Editor e; e.begin(def);
    CHECK(e.id() == RGeneral); e.change(1); CHECK(e.page == 1 && e.id() == REnabled);
    e.move(3); CHECK(e.id() == RKey && e.page == keyPage && e.row == keyRow);
    e.back(); CHECK(e.page == 0 && e.id() == RGeneral);
    e.move(1); e.change(1); CHECK(e.page == 2 && pages[2].size() == 9);
    e.move(5); CHECK(e.id() == RMoney); e.change(1); CHECK(e.draft.values[ShowMoney] == 1);
    e.back(); e.move(1); e.change(1); CHECK(e.page == 3); e.move(1); CHECK(e.id() == RDiscordLang);
    for (int i = 0; i < LanguageCount+1; ++i) e.change(1);
    CHECK(e.draft.values[DiscordLang] == 0);
    e.back(); e.move(4); e.change(1); CHECK(e.page == 7 && e.id() == RLog);

    std::cout << "checks per section:\n";
    for (auto& t : tally) std::cout << "  [" << t.first << "] " << t.second.first - t.second.second << "/" << t.second.first << "\n";
    std::cout << (failures ? "FAIL " : "PASS ") << checks - failures << "/" << checks << "\n";
    if (group) {
        int c = 0, f = 0;
        for (auto& t : tally) for (auto& s : groups.at(group)) if (t.first == s) { c += t.second.first; f += t.second.second; }
        std::cout << "GROUP " << group << ": " << (f || !c ? "FAIL " : "PASS ") << c - f << "/" << c << " (sections:";
        for (auto& s : groups.at(group)) std::cout << " [" << s << "]";
        std::cout << ")\n";
        return f || !c ? 1 : 0;
    }
    return failures ? 1 : 0;
}
