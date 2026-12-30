# VicePresence 0.10.8 — Personalization & Compatibility Update

- Added optional custom Discord artwork through a public HTTPS image URL; keep the game identity and original art default. Original, Default, and Custom modes reuse the existing image preference slot. Old `bImages` values remain compatible and the URL is configured only in the base INI.
- Validate bounded URLs only at INI load, without image downloading, network client or file processing. Invalid/empty URLs omit custom art; the existing nonce-matched error fallback now handles either external image, retaining the rate limiter and privacy. No new native calls or worker threads.
- Added a localized read-only Dynamic Weather & Seasons detection row in Extras → Environment, with status color, credits and dependency hint. Reuse the existing cached provider state and only refresh on changes. No new checks or automatic activation of climate.
- Preserve all original styles, layouts, locales, extras, diagnostics, rate limits, locations, mission, and weather sampling. Compiled and audited outside the game. 16/16 Release suites, 12/12 selected sanitizer runs, 19/19 static/SDK suites, 25,920 byte-identical legacy activities, and 12,960 custom URL/fallback cases. Two clean builds match byte for byte. Live Windows/Discord validation still pending.

---

# VicePresence 0.10.7 — Game Artwork Update

- Restore the previous VicePresence logo under the existing game application identity, by referencing the verified original asset's Discord CDN URL.
- Reuse the existing image preference and menu row: Previous or Default (custom application mode retains Custom or Default), with translations and short descriptions in all nine languages. No new INI key; previous user choices migrate unchanged.
- Keep the game's identity, existing two text fields, styles, presentation distributions, timer, privacy and all optional extras. No custom resource keys, portraits, hover text or click URL in game integration.
- If Discord explicitly rejects a SET_ACTIVITY containing the logo, retry the latest activity without custom artwork through the existing rate limiter; reset this suppression on an actual image preference change or restart. Ordinary timeouts continue existing reconnect behavior.
- Image changes no longer reconfigure the sampler. No new game calls, downloads, HTTP dependency or thread.
- Compiled and audited outside the game: 16/16 Release suites, 12/12 selected sanitizer runs, 19/19 static/SDK suites, and 25,920/25,920 identical differential activity cases after removing only the new game-logo reference. Two clean builds are byte-identical. Game profile click behavior and actual artwork rendering remain unconfirmed.

---

# VicePresence 0.10.6 — Game Integration Update

- Select the game identity observed in the real WAiNK session by default, using the existing base-INI application ID setting.
- Do not send custom image keys or hover text under that identity; leave artwork and the game page to Discord. Retain the original custom application ID and assets as a manual, restart-required alternative.
- Clarify the image preference in all nine menu languages. Log the selected identity at startup and in opt-in diagnostics.
- Keep the original four text styles, privacy, menu layout, settings persistence and all default-off extras. Expanded layout groups existing vehicle details with the vehicle phrase, and no longer displays zero elapsed driving minutes.
- Coalesce intermediate filtered snapshots before rendering JSON, cancel reverted updates and avoid sending identical payloads. Numeric speed/clock/driving-time changes use a minimum 30-second interval; retain normal configured and priority intervals, rolling rate cap and final privacy checks.
- Reuse position validation, movement distance and held-anchor distance. No geography, hierarchy, boundary or native changes.
- Extend opt-in diagnostics with closed-menu key-query timing, geographic path/candidate counts for the longest resolution, mission match outcomes and Discord ACK categories. No new native calls, mission scans, threads, dependencies, vehicle detection, radio or WAiNK resources.
- Compilation: two independent clean Zig 0.15.2 Release builds (Windows x64), zero warnings with -Werror, identical 1,842,688-byte binaries.
- Audit: 16/16 compiled C++ Release suites, 12/12 ASan/UBSan/TSan runs, 18/18 static/SDK suites; 81,920 exact differential resolver outputs against the pre-optimization implementation. All 24 queried ViceHook exports are present in the user's 0.38.0 DLL.
- Synthetic resolver timing improved in four of five scenarios; local movement was slightly slower (about 2.4 ns per lookup). These are Linux microbenchmarks, not measured FPS or in-game tick timing.
- Known limitations: game load, live timing, Game Profile, permitted use of the game identity, rendering, mission names, weather and text wrapping still require live validation. This is a compiled test candidate.

---

# VicePresence 0.10.5 — Precision & Performance Update

## Presentation, menu, performance and stability
- Add independent Balanced, Expanded and Adaptive Discord distributions, with Adaptive as default. Preserve the four original styles and dynamic wording; do not activate extras.
- Prioritize confirmed mission titles and wanted indicators, group weather/clock, deduplicate complete optional tokens, retain a 128-byte hard field cap and move secondary information to enabled image tooltips when appropriate.
- Add automatic menu scaling and 80/100/120/140% choices in all nine languages. The one pixel scale preserves proportions and clamps the panel inside supported client dimensions. Keep the old banner and controls.
- Detect viewport changes only while the menu is visible; cache width measurements and wrap long preview content. Use optional getTextWidth and optional already-loaded USER32 APIs with safe fallbacks.
- Changing menu size alone no longer invalidates the Discord activity; size/distribution changes do not reconfigure game sampling. Static and C++ regression cases cover layout, settings and priority.
- Preserve a valid mission reference across uninterrupted cinematics up to 120 seconds; recheck the existing mission flag before resolving the title. Invalidate on player/loading/privacy/background changes and long or interrupted cinematics.
- Isolate optional scriptList in one budgeted tick; yield 250 ms when less than 75% of the configured budget remains. Free-roam baseline cadence 60 s, active mission cadence 30 s. Slow/invalid queries back off 60/120/240 s; successful reads reset the backoff. Resolve candidate titles without an extra active-mission bitset pass.
- Keep raw and displayed geography separately. Single-sample stabilization at ambiguous nearby same-locality transitions, or broad-county-to-land transitions. No holding land over water, exact centres, repairs, different localities/counties, recovered/uncovered results or long movement. No map, label, native or interval changes.
- Lazy menu row cache: visible rows plus Save, values invalidated by language/setting, preview unchanged; avoid a redundant base configuration copy. Draw every host frame with owner, preserve layout and banner; create the original banner on a later idle frame.
- Add opt-in phase maxima, peak-tick attribution, over-budget count and previous report rollover cost; mission SDK/matching timings and validity counters. No new timestamps from these diagnostics when bPerf is off.
- No new required dependencies, native calls, threads or default-enabled extras.
- During release testing, preserve the full localized selector value by removing decorative arrows when space is insufficient, and keep location-phrase suffixes intact when inserting weather/clock text (including Japanese).
## Build and validation
- Two independent clean Zig 0.15.2 Release builds produced a byte-identical Windows x64 ASI (1,832,448 bytes); zero warnings or errors. Verified PE, exports, imports, version, author and SHA-256.
- 16/16 Release suites, 12/12 selected ASan/UBSan/TSan runs and 16/16 static/SDK suites passed. The supplied ViceHook 0.38.0 DLL matches its installed-version manifest and contains the 24 expected exports.
- No in-game performance, Windows load, live Discord or real menu-rendering measurements. See the final audit and test plan.

---

# VicePresence 0.10.4 — Stability & Compatibility Update

## Stability and compatibility
- Recognize 39 seasonal weather families (195 hashes instead of 120), including the previously unknown `am_shower_clear_au`. Keep the existing native, optional Dynamic Weather & Seasons detection and sampling cadence. Unknown hashes remain omitted.
- Log valid mission states (0 = free roam, 1 = mission, -1 = unknown) before the Discord presentation filter. Distinguish unsupported builds and failed reads; revalidate the existing address after a read failure and prioritize the next eligible sample after a cinematic. No new mission memory offsets, script heap scans or event subscriptions.
- With adaptive protection enabled, defer the next location query for 30 seconds if a real query exceeds the tick budget. Keep the last known location while waiting. Separate native and resolver latency in optional performance logs.
- Identify startup delays and explicit initialization failures; start the first performance window at the first real host tick. Publish the startup timestamp once and move formatting and logging to the worker, avoiding a new host-log call on the game thread. File logs remain opt-in.
- Preserve all existing features, menu choices, geographic labels and default-disabled extras.
- Added static guards and C++ regression cases. Two reproducible clean Zig 0.15.2 builds, zero warnings; 15/15 Release suites, 11/11 selected sanitizer suites and 14/14 static checks passed. Confirmed the expected ViceHook 0.38.0 DLL exports. Live game validation remains pending.

---

# VicePresence 0.10.3 — Dynamic World Update

- Gate weather sampling on DynamicWeatherSeasons.asi presence, with on-demand 30-second rediscovery. With the menu closed and weather disabled the check runs once.
- Generate candidate game weather hashes for common seasonal names; preserve five existing localized categories.
- Explain missing dependency in menu; clock remains independent.
- Weather diagnostics also enabled with performance logging; report file write failure to host.
- Attempt file creation on diagnostic activation, before Discord connection; report effective saved settings and resolved log path via ViceHook.
- Confirm actual log writes or retry failures in the menu, with localized messages.
- Retain failed batches in bounded worker storage; service writes and performance reports during reconnect backoff without increasing reconnect frequency.
- bPerf creates the log without bLog, with a first report after 5 seconds and subsequent 30-second windows; no extra sampling natives.
- Keep detailed gameplay fields and acknowledged Discord payload opt-in through bLog; retain weather diagnostics when specifically requested and privacy allows.
- Both diagnostics options remain disabled by default.
- Added an independent, default-off Dynamic activities extra, with a localized menu description and performance confirmation. Available for all four presentation styles.
- Added walking, running (including sprint), swimming (including underwater), generic exploring and driving phrases in all nine languages. Reuse the existing confirmed driver state; unknown motion or unconfirmed vehicle state preserves existing wording.
- Optional on-foot predicates are staggered one per scheduler execution, check the last confirmed state first, use fixed 5 s / 8 s intervals, and back off for 30 s after slow or invalid results. Adaptive protection and the existing two-slot tick budget remain in force.
- Existing police, mission, privacy, spoiler and character visibility settings take priority; disabled dynamic-activity wording and Discord send rate remain unchanged.
- Added **City + area** as location precision 3, localized in all nine languages, keeping the three previous IDs and default area format.
- Retained all 100 geographic labels and 1,072 anchors; offline-generated bounded same-county land recovery corrects some broad fallback results without changing the nearest search grid/radii. Preserve water, unknown county and independently named points. Local corrections apply only to the true nearest anchor.
- Keep hysteresis within the same locality and suppress identical Discord activity construction after a district change in locality-only format.
- Detailed diagnostic logs now record the area and selection reason only when allowed; performance-only logging and Discord do not include the reason or exact coordinates.
- Geographic review: preserve confirmed spellings and distinct Gellhorn/Port Gellhorn; VCIA and unconfirmed parent relations remain as documented instead of guessing.
- No new natives or increased sampling frequency for the geography renovation itself. Live validation remains pending.

## Final source audit and cleanup

- Narrow adaptive stability comparisons to wanted, mission, zone and money fields; retain full comparison only for vehicle sampling. Diagnostic location-reason changes do not accelerate location polling.
- Decode weather only when its raw hash changes. No additional weather native calls.
- Back off transient mission-state failures for 30 s and retain the existing 60 s slow-call cooldown and unsupported-build gate.
- Account for core-only ticks in adaptive protection; avoid type-only vehicle model queries and repeated mission-name baseline resets at maximum protection.
- Invalidate unsent activity on saving preferences or toggling discretion, including during slow handshakes. Recheck automatic privacy before sending when enabled.
- Count overwritten performance reports, preserve pending reports at orderly shutdown, and avoid unnecessary diagnostic string growth or partial UTF-8 characters at the line cap.
- Clean generated caches and outdated comments. Keep all features, INI controls, geographic data, languages, menu layout, sampling cap and Discord rate policy.
## Build and validation
- Compiled Release with Zig 0.15.2: PE32+ x64, 0 warnings/errors; two clean independent builds produced an identical ASI (1,796,608 bytes).
- 15/15 C++ regression suites, 11/11 selected ASan/UBSan/TSan runs and 13/13 static/SDK checks passed. Corrected two outdated test expectations for the new dynamic-activities option and expanded its menu/migration regression coverage. Runtime source and INI are byte-identical to the audited draft.
- 17,280 generated activity JSON records matched 0.10.2 exactly with extras disabled and the existing location formats.
- Confirmed 23 ViceHook SDK exports against the bundled 0.35.0 header and supplied 0.36.0 DLL export table; 29 native calls checked against the SDK. This is static compatibility evidence, not in-game testing.
- No measured real-game FPS, live Discord validation or confirmed mission/weather compatibility. See bundled audit and test plan.

# VicePresence 0.10.2 — Rich Presence Refinement Update
## Discord presentation
- Preserved the original Classic, Compact, Immersive and Neutral activity wording, character and police/wanted behavior.
- Prioritize existing essential text; append optional whole fields without truncating them to fit, using available image hover text if necessary.
- Optional clock and weather after the location in Immersive; separate all-styles toggle, 12/24-hour clock, and discreet weather symbols. All extras remain disabled by default.
- More recognized weather hash names and support for sign-extended hash values; unknown weather remains hidden.
## Menu
- Reorganized the seven existing sections and grouped Extras into vehicle, environment and character/progress.
- Added nine-language descriptions for new options, dependency indicators, and a unified preview including optional hover information.
- Preserved banner, visual identity, keyboard navigation, privacy, discretion key and settings migration.
## Performance and diagnostics
- Removed periodic getFlowState calls and mission event subscriptions to avoid expensive story-flow checks.
- Guarded legacy mission flag for game build 1.0.2.1; mission and vehicle-type queries back off independently after overruns.
- Experimental script title resolution skips scans when no valid baseline is available; confirmed titles use a slower refresh.
- No environment samples in styles where those fields cannot appear. No additional native or SDK dependency.
- Opt-in worker diagnostics for weather hashes, locations, mission state/title and acknowledged Discord payload text.
- Existing geography, 100 labels and 1,072 anchors remain unchanged.
## Validation
- Compiled Windows x64 candidate and host-independent regression tests; see the bundled audit for exact outcomes.
- Actual GTA VI / ViceHook / Discord compatibility, timing, weather and mission title accuracy still require live validation.

---

# VicePresence 0.10.1 — Geographic Accuracy Update
## Geographic corrections
- Keep distinct Gellhorn and Port Gellhorn labels. Restore Port Gellhorn within its previous approximate coverage only where an unnamed land anchor originally resolved to Gellhorn.
- Restore Mount Kalaga, Gellhorn Raceway, Peacock Estates and Flamingo Island as bounded approximate local labels from the 0.9.1 estimates, preserving known named source centres and water.
- Resolve 21 missing-parent records via the original referenced names Belpoint, Sandbars and Capri Island. County remains unknown, using Leonida as fallback. Normalize 35 explicitly Leonida-prefixed root records.
- Expand the display label port vc to Port Vice City. Audit all 1,086 records and all 100 display labels and hierarchy formats.
## Performance
- Same 1,072 anchors, 52×56 grid, 5,308 candidate entries, 1.82 average and 18 maximum candidates per cell. Geometry digest matches 0.10.0.
- Preselect at most one local repair per anchor offline; only 34 anchors have a repair ID, using existing padding (20-byte anchor layout asserted in C++). No extra native, search loop, heap allocation, I/O or configuration key.
- Remove redundant coordinate validation from the internal resolver. Preserve certified cache and recompute the local correction at new coordinates; no hysteresis across active corrections or county boundaries.
## Validation
- Two reproducible clean Zig 0.15.2 Windows x64 builds with zero warnings; 296,479 checks in 12 Release suites and 12 ASan/UBSan suites (leak detection unavailable); 219 checks in two TSan suites. Static/Python checks passed. Actual gameplay accuracy and performance remain unverified; previous estimates are not surveyed boundaries. See audit/FINAL_AUDIT.md and audit/LOCATION_REVIEW.md.
- Preserves original menu, nine languages, 82 INI options, privacy and disabled-by-default extras.

---

# VicePresence 0.10.0 — Geographic Coverage Update
## Added
- Embedded geographical catalogue derived from ViceMenu (MIT): 1,086 geographical records, 93 named labels and 1,072 unique search anchors. Retains provenance and license.
- Locality, city, county and state hierarchy from the catalogue; unnamed areas inherit a known parent and water anchors use a broad fallback. Unknown distant positions are omitted.
- Offline spatial index, exact nearest-centre search within the covered radius, repeated-position cache and bounded boundary hysteresis.
## Performance and compatibility
- A single GET_ENTITY_COORDS per location sample; existing profile intervals, two-native limit, budget, privacy, and all optional extras preserved.
- The adaptive zone interval doubles only when the label and position are stable. Movement within a large area may therefore sample more often than 0.9.1 without exceeding the chosen profile's base rate.
- Index averages 1.82 candidates per cell (max 18), down from 3.98 and 42. No heap allocation, network, filesystem, or dependency on a running ViceMenu in the location sampler.
- Original menu design, settings keys and languages preserved; existing configurations migrate unchanged.
## Efficiency pass (development checkpoint)
- Removed redundant option assignments and obsolete synchronous money helper; kept legacy INI safety/migration and staged money sampling.
- Bounded stack normalization for ordinary INI keys and UTF-8 shortening; reduced temporary strings, reused IPC receive buffer and moved acknowledged JSON.
- Worker consumes dirty snapshots/settings/reports only; unchanged visible data does not wake it. Timer resets no longer rebuild settings, nor do menu-only/diagnostic/sampling preferences. Hidden fields do not regenerate activity; exact JSON equality continues to suppress duplicate IPC.
- Menu preview shares text formatter without JSON, avoids rebuilding language labels/descriptions or preview on unrelated changes, and skips idle editor preference copies and comparisons. No new native hashes.
## Hybrid performance pass (development checkpoint)
- Optional game-event subscriptions (VISE ABI 1.3+); callbacks only coalesce invalidation hints. Reprioritize affected tasks within existing budget, retain periodic repair, and lengthen stable polling only after observing events. Callback gate/teardown cover events and ticks.
- Documented getFlowState export preferred for generic story status where available; bounded polling, failure/over-budget backoff and verified legacy flag as fallback. No flow mutation, enumeration, invented titles or new native hashes.
- Model memo expanded from 8 to 64 fixed entries with four-way lookup. Reuse successful names/types across character/vehicle transitions and reconnects; clear on loading/main menu. Skip name native when textLabelGet unavailable.
- On-demand add-on vehicle fallback uses only SDK addon-vehicle catalogue on worker (0.35+), bounded request/reply and 64 KiB JSON; never full catalogue/vicerpf.
- Offline elimination of dominated anchors (mean 3.98 -> 1.82, max 42 -> 18) and certified movement cache. Polygon and static vehicle importers accept authorised data only; tables intentionally empty (no verified redistribution grant for ragetools data). Existing MIT point coverage active.
- Added static guards and C++ regressions for events, ABI fallback, cache, polygon math, catalogue parsing and feature gates.
## Mission title and menu cleanup (development checkpoint)
- Enabled the optional experimental mission-name setting (off by default), with the existing extra-performance warning. Read-only scriptList via the optional ViceHook export (0.19+, game 1.0.2.1). No story-flow enumeration, new natives or direct script-memory access.
- 97 unique candidate content IDs, 93 original-language titles from ViceMenu; recent free-roam baseline and a unique new matching title required. The mapping to live script hashes remains unverified; uncertainty falls back to generic mission status.
- Fixed 30 s free-roam/15 s mission polling, minimum 5 s between calls at transitions, 60 s backoff for failed or slow queries. No queries when disabled or hidden; protection tier 2 suspends the extra.
- Removed the temperature row and its nine localized labels/descriptions; no temperature setting/provider added. Weather kept intact.
- Added mission regressions and static guards; updated SDK verification and configuration/menu review.
## Pre-build cleanup (development checkpoint)
- Removed unused polygon/static-vehicle placeholders, offline importers, empty JSON inputs and synthetic tests; no active geographic or vehicle feature removed. Existing point index and worker-only SDK add-on fallback retained.
- Excluded disabled trailing extra tasks from the scheduler scan; stable snapshots only for five adaptive tasks. Release no longer contains the test-only task-run counters; diagnostic counters, backlog scan and cache hit accounting only run with bPerf enabled.
- Money and label SDK calls now occupy the existing cooperative two-call budget alongside native/mission queries. Per-task performance output reports budget_calls (mission_title retains sdk_calls), and the total native count remains separate.
- Consolidated vehicle-name sanitation, task-name table and diagnostic histogram count. Preference reading and serialization avoid temporary key strings; obsolete base INI entries are removed after counting while legacy migration/safety remain.
- Retained all 82 INI keys, languages, menu art, warnings, original light extras/defaults, build and regression scripts. Added cleanup regression tests.
## Validation / pending
- Two independent clean Zig 0.15.2 Windows x64 builds produced byte-identical output with zero warnings. 12 Release suites and combined ASan/UBSan suites passed (296,434 checks per mode; leak detection unavailable in the sandbox); two TSan suites passed (219 checks). Verified SDK declarations and ViceHook 0.36.0 DLL exports. Added a simulated mission-sampling regression. No in-game measurements. See audit/FINAL_AUDIT.md in the source archive.
- Approximate point coverage remains (no polygon implementation/data). Experimental mission-name matching requires live validation; authorised static vehicle data pending. Live event/SDK compatibility, teardown, overlay, Discord and FPS need verification.

---

# VicePresence 0.9.1 — Precision & Privacy Update
- Backspace replaces Escape as the default return/cancel key. Escape remains configurable under General → Back key or [General] iBackKeyVK=27.
- Both bindings update control hints and key capture cancellation. Existing preferences remain compatible. No additional polling with the menu closed.

---

# VicePresence 0.9.0 — Precision & Privacy Update
## Added
- 6 new menu and activity languages (FR, DE, RU, JP, IT, PL); existing ES/EN/PT preserved.
- Area/city/region+area formats, existing approximate locations organized in a hierarchy, with exit hysteresis.
- km/h or mph selection; Classic, Compact, Immersive and Neutral text styles.
- Ultra light / Balanced / Detailed sampling profiles; extras remain opt-in.
- Spoiler-free character/mission suppression, optional session time in privacy, unassigned-by-default discretion key.
- Visible impact warning, confirmations, Discord confirmation state, translated labels and cached menu strings.
## Performance and compatibility
- Same default sampling intervals and native hashes as 0.8.0; no extra native calls for formatting, languages, privacy key, or location hierarchy.
- No WAiNK resources used. No real temperature or new geographic coordinates claimed without verification.
- Existing user.ini preferences are preserved; newly introduced settings default off / baseline.
- Compiled Windows x64 with Zig 0.15.2. Component, SDK header and simulation tests performed outside the game; live compatibility not certified.
## Pending
- Actual temperature and °C/°F selection: unverified provider in SDK; no native invoked.
- New exact district boundaries, real mission title and interiors, live Discord and overlay validation.
- Font coverage/visual rendering of the added languages in ViceHook must be checked in game.

---

# VicePresence 0.8.0 — Extended Experience Update
## Nuevas opciones
- Menú con siete categorías, textos descriptivos ES/EN/PT y avisos para extras; conserva diseño y banner del mod.
- Formato de ubicación/personaje, reinicio de tiempo al guardar, restaurar opciones, privacidad automática.
- Seis extras ligeros opt-in: velocidad, tipo de vehículo, tiempo conduciendo, hora, clima base e indicador de arma.
- Título real de misión reservado y deshabilitado: sin proveedor documentado fiable en SDK 0.35.0. La misión genérica sigue disponible en el build compatible.
## Rendimiento y limpieza
- Fast path por vencimientos, sin barrido de tareas ni comparaciones de snapshots en ticks inactivos.
- Límite real de dos invocaciones nativas por tick; presupuesto cooperativo entre etapas. Core fallback, vehículo, dinero, hora y tipo repartidos.
- Se comparten identidad/modelo del vehículo. Reintentos de nombre y revisión de conductor; corrección de caché al activar la opción.
- Protección gradual de extras. Consultas incompatibles de misión suspendidas.
- Menú con valores cacheados, menos comprobaciones al abrir, liberación del recurso decodificado del banner al descargar (el SDK conserva el ID).
- Guardado asíncrono de preferencias planas, serialización/aplicación en el trabajador. No escribir si no hay cambios; aviso de fallo de disco.
- UTF-8 estricto; recuperación del IPC y límites de envío preservados, prioridad de limpieza/privacidad.
- Diagnósticos por tarea, P95/P99, ticks activos/inactivos, registro de pérdidas por contención. Formateo de resumen y disco en trabajador.
- Tablas de páginas estáticas, buffer de rate limit fijo, INI limitado antes de parsear. Sin funciones de tiendas, teléfono, interiores, perfiles, editor o personalización dinámica.
## Cambios de compatibilidad
- [Extras] es un espacio de claves nuevo; no se reactiva velocidad antigua automáticamente.
- El texto puede omitir extras completos si alcanza el límite de Discord.
- La detección meteorológica usa el clima base y el arma es un indicador, no un nombre verificado.
- Candidato compilado y comprobado fuera del juego, no versión estable validada en GTA VI.
