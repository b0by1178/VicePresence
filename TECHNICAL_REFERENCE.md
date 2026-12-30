# VicePresence 0.10.8 — Technical reference / Referencia técnica

**Author / Autor:** b0by1178 · Windows x64 · C++17

## Architecture / Arquitectura
- Game state is sampled through ViceHook / VISE with staggered deadlines, independent backoff and adaptive protection. The default sampling budget is cooperative (500 µs); a native query already in progress cannot be interrupted.
- Discord RPC, configuration persistence and log writes are handled outside the game tick. Unchanged activities are suppressed, optional numeric changes are throttled and privacy is revalidated before sending.
- The spatial index and mission candidate table are generated offline. See [geography](data/GEOGRAPHY.md) and [mission candidates](data/MISSIONS.md) for provenance, coverage and limitations.
- Optional features and diagnostics are disabled by default. No extra mandatory dependencies, HTTP client or image download service.

## Configuration / Configuración
- `dist/VicePresence.ini`: base configuration; `VicePresence.user.ini`: settings saved from the menu.
- `[Discord] sApplicationId`: optional application identity setting. Default game integration relies on Discord; the separate application identity also remains supported. Confirm authorization for the identity and artwork you distribute.
- `[Images] iImageMode`: 0 original, 1 Discord default, 2 custom. Set `sCustomImageURL` to a public direct HTTPS image URL (max 256 bytes, no credentials), restart and select Custom in the menu. No downloading by the plugin; rejected/invalid URLs fall back to default.
- `[Custom] iDistribution`: Balanced, Expanded or Adaptive. Discord determines line wrapping and available presentation space. The display modes and four text styles are independent of layout. `iLocationFormat` offers area, city, hierarchy and city + area.
- `[Extras]`: individually enabled optional game information. Dynamic activities are subordinate to privacy, mission and wanted states.
- `[Performance] iProfile`: sampling profile; `iBudgetUs`: cooperative budget. Defaults prioritize performance.
- `[Diagnostics] bLog` and `bPerf`: independent opt-in logging and timing measurements. No new log when both are off. Performance output starts after 5 seconds and then uses 30-second windows.
- Default menu key F5; arrows, Enter, S and Backspace (configurable return key). Resolution-responsive scale and preview.

## Optional weather / Clima opcional
[Dynamic Weather & Seasons](https://github.com/kGierek/dynamic-weather-seasons) by lagman (kGierek) is a separate mod required only for optional weather reporting and recommended for improved detection. No source or assets from it are bundled. The menu's indicator identifies the nominal loaded module, not guaranteed weather precision. Unknown values are omitted; game time is independent.

## Build / Compilación
Zig 0.15.2, C++17, Windows x64 GNU:
```sh
zig c++ -target x86_64-windows-gnu -std=c++17 -shared -O2 -s -Wall -Wextra -Werror -Ithird_party -Isrc src/plugin.cpp -o dist/VicePresence.asi
```
Alternatively run `build.ps1`. See [tests](PRUEBAS.md) and [audit](audit/REVIEW_0.10.8.md).
The published ASI is 1,852,416 bytes; SHA-256 `24d2ead1e465a3ef64a4f2cd2cf6d0d62ab437f78869d041f0978cddb2b425f8`. Actual live timing, Discord presentation and launcher compatibility depend on the user's environment. Tested by the developer with ViceHook 0.38.0 on Darner and Tequila.
