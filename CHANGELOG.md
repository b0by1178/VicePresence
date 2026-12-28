# VicePresence — Changelog

**Developer: b0by1178** · [Español](CHANGELOG_ES.md)

## 0.9.1 — Precision & Privacy Update

### Added and improved
- Configurable Backspace / Escape return and cancel key (Backspace is the new default).
- Updated navigation hints and shortcut capture cancellation according to the selected key.
- Translated the new setting in all nine supported languages.
- Validated key values and retained compatibility with previous user preferences.
- No additional keyboard polling while the menu is closed.

### Validation
- Windows x64 build with Zig 0.15.2, zero compiler warnings and reproducible binary.
- 253,937 component checks passed; targeted menu ASan/UBSan passed.
- Live game, Discord, and launcher validation remains pending.

## 0.9.0 — Precision & Privacy Update

### Features
- Added French, German, Russian, Japanese, Italian, and Polish; retained English, Spanish, and Portuguese.
- Independent menu and Discord activity languages.
- Area, city, and region + area location formats, with approximate locations grouped into a hierarchy and exit hysteresis to reduce area switching.
- Vehicle speed in km/h or mph.
- Classic, Compact, Immersive, and Neutral text styles.
- Ultra Light (default), Balanced, and Detailed performance modes.
- Spoiler-free character/mission suppression, optional session time in privacy, and an optional discretion hotkey unassigned by default.
- Visible performance impact warnings, confirmation prompts, Discord confirmation status, and translated/cached menu strings.

### Performance and compatibility
- Preserved 0.8.0 default sampling intervals and native hashes.
- No additional native calls for text formatting, language selection, discretion key, or location hierarchy.
- Extras remain opt-in; performance modes do not activate them automatically.
- Previous user INI settings remain compatible.
- Existing approximate locations are maintained; no new exact coordinates or temperature asserted without verification.
- Compiled for Windows x64 with Zig 0.15.2. Component, SDK header, and simulated tests outside the game.

### Pending
- Verified real temperature and Celsius/Fahrenheit selection.
- New exact district boundaries, real mission titles, and interiors.
- Rendering of Japanese and Russian in the overlay and live Discord/game performance validation.

## 0.8.0 — Extended Experience Update

### Features
- Seven menu categories; ES/EN/PT descriptions and extra-feature warnings; original design/banner retained.
- Location and character formats, session timer reset on save, restore defaults, and automatic privacy.
- Activity preview and independent interface/activity languages.
- Six opt-in extras: vehicle speed/type, driving time, game clock, recognized base weather, and generic equipped weapon indicator.
- Actual mission names remain disabled because no reliable provider is documented in SDK 0.35.0; generic mission status remains on the compatible build.

### Performance and cleanup
- Deadline-based idle fast path without task scanning or snapshot comparison on idle ticks.
- At most two native invocations per plugin tick, cooperative budget checks, and staged complex queries.
- Shared vehicle identity/model cache, retries, and driver seat validation.
- Gradual adaptive protection and suspension of unsupported mission queries.
- Cached menu values, fewer checks when opening, and release of the decoded banner resource on unload.
- Background preference saving, serialization, and application; no write when unchanged; warning on failure.
- Strict UTF-8, IPC recovery and rate limits preserved, priority for activity clearing/privacy.
- Per-task diagnostics, P95/P99, active/idle ticks, contention drops, and worker-side reporting.
- Static page tables, fixed rate limiter buffer, bounded INI size before parsing.
- Legacy shop/phone/dynamic activity remnants and obsolete settings removed; migration compatibility retained.

### Compatibility
- New Extras configuration section; obsolete speed settings do not enable the extras.
- Optional whole fields may be omitted to fit Discord's text limits.
- Base weather and generic armed/unarmed indicators only; no unverified weapon name.
- Compiled and checked outside the game; not a live-certified stable release.

---

**Note:** Actual performance and compatibility depend on the game build, launcher, ViceHook version and enabled options. Component and simulation tests are not in-game FPS measurements.
