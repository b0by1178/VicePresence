# VicePresence — Advanced & Lightweight Discord Rich Presence
### v0.10.8 · Personalization & Compatibility Update

**By b0by1178** · Windows x64 · ViceHook / VISE

VicePresence is a lightweight, customizable Discord Rich Presence plugin for GTA VI. Show your character, current activity and location in Discord, with a clean and elegant in-game settings menu. Optional features are disabled by default so players can decide how much information to share.

The complete plugin source code is available in this repository for transparency and review. Get the compiled installation package from the repository's **Releases** section.

[Español](README_ES.md) · [Changelog](CHANGELOG.md) · [Technical reference](TECHNICAL_REFERENCE.md) · [Audit](audit/REVIEW_0.10.8.md)

## Features

- Character, location, wanted level, mission status, vehicle and session time.
- Classic, Compact, Immersive and Neutral text styles; Balanced, Expanded and Adaptive Discord layouts.
- Area, city, hierarchy or city + area location formats.
- Original, Discord default or user-configured public HTTPS image.
- Optional dynamic activities, driving speed and units, vehicle type, driving time, game clock, weather symbols, weapon indicator and experimental mission names.
- Optional weather integration with Dynamic Weather & Seasons: the menu indicates whether the separate mod is detected.
- Privacy, automatic privacy, spoiler protection, optional discretion hotkey and session timer reset.
- Nine languages: English, Spanish, Portuguese, French, German, Russian, Japanese, Italian and Polish.
- Responsive menu with activity preview, short descriptions, adjustable size and an extra-feature performance notice.

All extras and diagnostics are off by default. Discord controls the final wrapping, artwork and game-profile rendering. Mission titles, location labels and weather are best-effort; temperature and interior detection are not included.

## Requirements and installation

1. Install a compatible ViceHook build for your launcher. Close the game.
2. Download the release ZIP and extract the contents of its `mods` folder into your launcher's existing ViceHook mod directory. Copy **VicePresence.asi** and **VicePresence.ini**. Example for Darner: `%LOCALAPPDATA%\darner\mods`. Tequila, Vodka and Larp City may use different paths; use the actual folder where your ViceHook installation discovers ASIs.
3. Keep `VicePresence.user.ini` if upgrading and you want to preserve your settings. Back up the previous ASI and INIs.
4. Open Discord and launch the game. **F5** opens the menu by default; arrows navigate, Enter selects, S saves and Backspace returns (Escape is configurable).

Use only one Rich Presence plugin at a time. Dynamic Weather & Seasons is only required to enable the optional weather feature; install it separately if wanted.

## Custom Discord image

Set `[Images] sCustomImageURL` in the main INI to a public direct HTTPS image URL you have permission to use. Restart the game, choose **Discord Presence → Discord image → Custom** and save. The original and default modes remain available. Empty, invalid or rejected external images fall back to the default; Discord can still decide not to render a valid image. No image is downloaded by VicePresence.

## Build and verification

Build with Zig 0.15.2 for Windows x64. In PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1
```

Or use the exact command in [TECHNICAL_REFERENCE.md](TECHNICAL_REFERENCE.md). The output is `dist/VicePresence.asi`. Optional test instructions and complete evidence are described in [PRUEBAS.md](PRUEBAS.md) and the [audit report](audit/REVIEW_0.10.8.md).

- 16/16 Release suites
- 12/12 selected sanitizer runs
- 19/19 static/SDK suites
- 25,920 unchanged legacy activity cases; 12,960 custom-image and fallback cases
- Two byte-identical clean builds

These are offline checks, not measurements of in-game FPS or proof of compatibility with every launcher. The source uses ViceHook SDK 0.35.0, and the audit additionally checked the 0.36.0 DLL export table.

## Credits and notices

VicePresence by **b0by1178**. Credits to ViceHook/VISE, ViceMenu's geographic and story metadata, nlohmann/json and lagman (kGierek), creator of Dynamic Weather & Seasons. The weather mod is separate and its code/assets are not included. See existing [third_party](third_party/) and [SDK](sdk/) license notices and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Unofficial community project; not affiliated with Rockstar Games, Discord or the launchers.
