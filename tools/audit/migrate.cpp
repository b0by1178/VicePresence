// VicePresence 0.7.2 audit: runs the real settings migration (settings.hpp) on given INI files.
//   g++ -std=c++17 -O2 -Ithird_party -Isrc tools/audit/migrate.cpp -o migrate
//   migrate <VicePresence.ini base> [<VicePresence.user.ini of 0.7.x>]
// Prints what State's constructor (src/plugin.cpp) would do at the first start of 0.7.2:
// the obsolete keys it ignores in the base INI, the migration counters, the rewritten user file
// and the effective options the sampler would use.
#include "game.hpp"
#include "settings.hpp"
#include <fstream>
#include <iostream>
using namespace vp;
static Config load(const char* p) { std::ifstream f(p, std::ios::binary); if (!f) { std::cerr << "no se puede abrir " << p << "\n"; std::exit(2); } return parse_ini(f); }
int main(int argc, char** argv) {
    if (argc < 2) { std::cerr << "uso: migrate <base ini> [<user ini>]\n"; return 2; }
    auto base = load(argv[1]);
    std::cout << "Base: " << argv[1] << " (" << base.v.size() << " claves, " << base.warnings.size() << " avisos)\n";
    int stale = 0; for (auto& kv : base.v) if (obsolete_key(kv.first)) { ++stale; std::cout << "  clave obsoleta ignorada: " << kv.first << " = " << kv.second << "\n"; }
    std::cout << "Claves obsoletas en la base: " << stale << "\n";
    Config user; if (argc > 2) user = load(argv[2]);
    Migration mig; auto prefs = Preferences::load(base, user, &mig);
    if (argc > 2) {
        std::cout << "Usuario: " << argv[2] << " (" << user.v.size() << " claves)\n";
        for (auto& kv : user.v) std::cout << "  entrada: " << kv.first << " = " << kv.second << "\n";
        std::cout << "Migracion: claves obsoletas retiradas=" << mig.obsolete << ", desde mascara antigua=" << (mig.fromMask ? "si" : "no")
                  << ", reescritura necesaria=" << (mig.needed() ? "si (se guarda antes VicePresence.user.ini.0.7.1.bak)" : "no") << "\n";
        std::cout << "---- VicePresence.user.ini despues de migrar ----\n" << prefs.serialize() << "---- fin ----\n";
    }
    auto cfg = prefs.apply(base); auto o = Options::from(cfg);
    std::cout << "Opciones efectivas: enabled=" << o.enabled << " privacy=" << o.privacy << " character=" << o.character << " wanted=" << o.wanted
              << " mission=" << o.mission << " zone=" << o.zone << " vehicle=" << o.vehicle << " money=" << o.money << " adaptive=" << o.adaptive
              << " budgetUs=" << o.budgetUs << "\n";
    const char* names[] = {"Core", "Wanted", "Who", "Vehicle", "Mission", "Zone", "Money"};
    std::cout << "Intervalos (ms):"; for (int t = 0; t < TaskCount; ++t) std::cout << " " << names[t] << "=" << o.interval[t]; std::cout << "\n";
    std::cout << "Discord: iDiscordMinIntervalMs=" << cfg.update_ms() << " bLog=" << cfg.flag("diagnostics.bLog", false) << " bPerf=" << cfg.flag("diagnostics.bPerf", false) << "\n";
    return 0;
}
