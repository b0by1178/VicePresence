# VicePresence 0.10.8 — Personalization & Compatibility Update

Cumulative update since 0.9.1. Includes the completed improvements from the intervening development revisions.

## Discord Rich Presence and customization

- Added game identity integration by default, with the previous custom application identity still available through the main INI after restarting.
- Added independent **Balanced, Expanded and Adaptive** information layouts (Adaptive by default), while preserving Classic, Compact, Immersive and Neutral text styles.
- Improved information prioritization: confirmed mission names and wanted indicators take precedence; optional fields are deduplicated and grouped according to available space.
- Grouped weather and game time after the location where space and settings allow. Added an option to show them across all styles, discreet weather symbols and a 12/24-hour clock format.
- Added three artwork modes: **Original, Default and Custom**, preserving the game's Discord integration and existing image preferences.
- Added custom artwork via a public direct HTTPS image URL in the main INI. Validate the URL at load time and fall back to default artwork when it is absent, invalid or rejected. No image download or HTTP client is added.
- Preserve the two primary Discord text fields and their limits. Secondary data can use supported image tooltips in the custom application mode; final wrapping and game-profile presentation remain controlled by Discord.

## Menu and user interface

- Reorganized the seven settings sections; Extras are grouped into vehicle, environment and character/progress.
- Added automatic menu scaling and 80%, 100%, 120% and 140% size options for different resolutions; preserve the menu banner, visual identity and keyboard navigation.
- Improved the activity preview, including optional supported tooltip content, long text handling and cached text-width measurements.
- Added localized short descriptions, extra-feature performance confirmations, dependency indicators and contextual help for image URLs.
- Added an image mode selector and a read-only Dynamic Weather & Seasons detection indicator, including author credit.
- Cache visible menu rows and preview data, refresh only when relevant state changes, and defer initial banner creation to an idle menu frame.
- Preserve F5 as the default opening key, configurable Backspace/Escape navigation, user preferences and all nine menu/activity languages: EN, ES, PT, FR, DE, RU, JP, IT and PL.

## Dynamic activities and gameplay

- Added an independent, default-disabled **Dynamic activities** extra: walking, running/sprinting, swimming, exploring and driving text in all four styles and nine languages.
- Preserve character, wanted level, mission status, vehicle, elapsed time, optional money and all existing privacy/spoiler controls.
- Preserve optional vehicle speed and km/h/mph selection, vehicle type, driving time and equipped-weapon indicator.
- Existing privacy and mission/wanted priorities take precedence over dynamic activity text. Unknown or unconfirmed activity falls back to the existing wording.
- Added experimental mission-title matching from a read-only script catalogue, requiring a valid recent free-roam reference and an unambiguous match. Unsupported builds, uncertain matches and failed reads use generic mission status or omit the title.
- Improved mission reference handling across short uninterrupted cinematics, optional script-list scheduling and increasing cooldowns after slow or invalid reads. Removed periodic story-flow calls and mission event subscriptions.

## Location and geography

- Embedded ViceMenu-derived geographic metadata with MIT attribution: 1,086 source records, 100 display labels and 1,072 search anchors.
- Added City + Area format while preserving area, city and hierarchy formats.
- Improved approximate geographic coverage using an offline spatial index, certified position cache, bounded local label corrections and same-county land recovery.
- Restored distinct Port Gellhorn and Gellhorn labels and corrected other reviewed names, parent relations and broad-area fallbacks without inventing unverified boundaries.
- Improved location stabilization and reduced duplicate display updates. Geographic results remain approximate, not surveyed district polygons.

## Weather compatibility

- Improved recognition of seasonal weather families (195 recognized candidate hashes), suppress unknown values and decode weather only when the raw hash changes.
- **[Dynamic Weather & Seasons](https://github.com/kGierek/dynamic-weather-seasons) is recommended for improved weather detection and is required to enable the optional weather feature.**
- Detect the separately installed module at startup and refresh detection on demand while the menu is open or weather is enabled. The menu displays its detection status; an absent dependency prevents weather activation. Game time remains independent.
- Weather detection is best-effort; a loaded module does not prove every weather state is recognized. No temperatures or interior detection are included.
- Special thanks to **lagman (kGierek)**, creator of Dynamic Weather & Seasons. Its code and assets are not bundled.

## Performance and stability

- Retain the cooperative 500 µs sampling budget and two budgeted game-query slots per tick; expensive SDK calls cannot be preempted once started.
- Stagger optional movement, mission and environment queries; use adaptive sampling, cached information and independent backoff after slow or invalid queries.
- Optimize geographic lookups, position checks, model caching and task scheduling; avoid unnecessary reads when features are disabled or hidden.
- Remove obsolete code, redundant comparisons, unused placeholders and unnecessary allocations. Preserve legacy INI migration and existing functionality.
- Coalesce intermediate activity snapshots, cancel reverted updates and suppress identical Discord payloads. Numeric-only speed, clock and driving-time updates wait at least 30 seconds; preserve configured normal/priority intervals and the rolling rate limit.
- Make menu-only, sampling and diagnostic changes independent of unnecessary Discord rebuilds where appropriate. Recheck privacy before sending and invalidate outdated queued activity when required.
- No new worker threads or mandatory dependencies. All optional extras and diagnostics remain disabled by default.

## Diagnostics

- Improve opt-in log creation, saved setting confirmation, write retries and bounded buffering; service reports across reconnect backoff.
- Performance measurement alone can create VicePresence.log without enabling detailed activity logging. First performance report after 5 seconds, then 30-second windows.
- Extend opt-in reporting of tick phases, peaks, over-budget counts, menu key polling, mission matching, geographic paths and Discord acknowledgement categories.
- No new diagnostic file creation with both logging and performance measurement disabled. Respect privacy when recording detailed gameplay fields.

## Build, audit and compatibility

- Windows x64 Release build using Zig 0.15.2, C++17 and -O2; zero warnings/errors with -Werror.
- 16/16 Release suites, 12/12 selected ASan/UBSan/TSan runs and 19/19 static/SDK suites passed.
- 25,920 legacy serialized activity cases remained byte-identical; 12,960 custom image and fallback cases validated.
- Two independent clean builds produced the same 1,852,416-byte ASI; hash and binary structure verified.
- SHA-256: `24d2ead1e465a3ef64a4f2cd2cf6d0d62ab437f78869d041f0978cddb2b425f8`.
- In-game compatibility testing reported by the developer: **ViceHook 0.38.0, Darner and Tequila**. Other launchers have not been verified.
- Audit and differential results are offline tests, not real-game FPS measurements. Mission-name accuracy, weather transitions and Discord client rendering are best-effort.
- Existing third-party credits and licenses are retained (ViceHook/VISE, ViceMenu, nlohmann/json and Dynamic Weather & Seasons).

**Developed by b0by1178.**

---

# VicePresence 0.9.1 — Precision & Privacy Update
- Backspace replaces Escape as the default return/cancel key. Escape remains configurable under General → Back key or [General] iBackKeyVK=27.
- Both bindings update control hints and key capture cancellation. Existing preferences remain compatible. No additional polling with the menu closed.
