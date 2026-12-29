# VicePresence — Precision & Privacy Update

**Version 0.9.1 · Developed by b0by1178**

[Español](README_ES.md) · [Changelog](CHANGELOG.md)

VicePresence is a lightweight and customizable Discord Rich Presence modification for Grand Theft Auto VI, powered by ViceHook. It focuses on performance, privacy, and simplicity, with an elegant, easy-to-use in-game settings interface.

This is the official **distribution repository**. The source code is not included.

## Download

Open **Releases** in this repository and download the ZIP for the desired version. For 0.9.1, download `VicePresence_0.9.1.zip`.

## Features

- Discord Rich Presence with automatic reconnection and game session time.
- Active character, approximate location, vehicle and wanted level.
- Supported game states (menus, loading screens, cutscenes, and generic mission status on compatible builds).
- Optional total money display and static game/character images.
- In-game settings interface with activity preview, individual visibility controls, descriptions, and performance warnings.
- Location and character formats, with area, city, or region + area presentation.
- Four text styles: Classic, Compact, Immersive, and Neutral.
- Reset the session timer or restore default settings.
- Independent menu and Discord activity languages.
- Customizable menu, back, and discretion keys.

## Optional extras

All additional features are disabled by default. Enable them individually from the Extras category and confirm the performance warning.

| Feature | Description |
| --- | --- |
| Vehicle speed | Approximate driving speed, in km/h or mph. |
| Vehicle type | Recognized vehicle category. |
| Driving time | Duration of the current driving session. |
| Game clock | In-game hours and minutes. |
| Weather | Recognized base weather condition. |
| Equipped weapon | Generic armed/unarmed indicator. |

Discord text limits may cause optional details to be omitted when the activity would otherwise be too long.

## Privacy

- **Privacy Mode:** hides gameplay details and displays a general activity.
- **Automatic Privacy:** hides details during supported cutscenes or when the game is no longer visible. It is not an exact minimized-window detector.
- **Spoiler-Free Mode:** hides character and generic mission information. Other information may remain visible if enabled.
- **Discretion Hotkey:** an optional F1–F12 shortcut for temporary privacy. Unassigned by default; no extra polling while unassigned. The temporary state is not saved.
- **Timer in Privacy:** optionally keep elapsed playtime visible while privacy is active.

Manual privacy takes precedence over the discretion toggle. Changes may be delayed by Discord's update limits.

## Performance

Choose one of three performance modes:

- **Ultra Light (default):** prioritizes minimal overhead.
- **Balanced:** adjusts sampling intervals for more frequent updates.
- **Detailed:** more frequent sampling for users who prefer faster refreshes.

Performance modes do not enable extras automatically.

VicePresence uses adaptive sampling, adaptive protection, cached information, a maximum of two VISE native invocation calls per plugin tick, and a cooperative budget of 500 microseconds (0.5 ms) by default. Configuration writes and Discord IPC are handled by a background worker. Sampling can be suspended when Discord is disconnected; the settings interface does not render while closed.

The time budget is not a guaranteed maximum: a native call cannot be interrupted once started, and game/system scheduling can increase execution time. In-game FPS and performance depend on the environment and enabled options.

## Supported languages

English (EN), Spanish (ES), Portuguese (PT), French (FR), German (DE), Russian (RU), Japanese (JP), Italian (IT), and Polish (PL). The menu language and Discord activity language can be set independently.

## Requirements

- Grand Theft Auto VI, compatible game build.
- Windows x64.
- ViceHook 0.35.0 (SDK 0.35.0 / VISE ABI 1.1+).
- Discord desktop application.

## Installation

1. Make sure ViceHook is correctly installed and close the game.
2. Extract the downloaded release ZIP.
3. Copy **VicePresence.asi** and **VicePresence.ini** into the directory from which your ViceHook installation loads ASI mods.
4. Start Discord desktop, then the game.
5. Press **F5** to open VicePresence settings (unless you have changed the key).

The directory depends on the launcher and ViceHook setup. For a standard Darner setup, the example is `%LOCALAPPDATA%\darner\mods`. With Tequila, VODKA, LarpCity, or another launcher, use the actual ViceHook mod directory for that installation; those paths are not assumed to be identical.

The complete source code is available in this repository for transparency and review.

## Updating

Close the game and replace the existing ASI and INI with the files from the new release. Keep `VicePresence.user.ini` to retain previous preferences. The user INI is created or updated when settings are saved.

To reset preferences, use the restore defaults option and save.

## Default controls

| Key | Action |
| --- | --- |
| F5 | Open or close settings |
| Up / Down | Navigate |
| Left / Right | Change selection or setting |
| Enter | Select or confirm |
| S | Save and close |
| Backspace | Go back or close without saving |
| Escape | Optional alternative back key |

Backspace is the default since 0.9.1. Change it under **General → Back key**. The selection applies immediately while editing and is retained when saved.

## Configuration

Most options can be set in the in-game interface. Advanced users can edit `VicePresence.ini` while the game is closed. Saved settings in `VicePresence.user.ini` take precedence.

In the `[General]` section, `iBackKeyVK=8` selects Backspace and `iBackKeyVK=27` selects Escape. The menu key is F5 by default (`iMenuKeyVK=116`).

Money display, additional extras, privacy, the discretion shortcut, and diagnostic logging are optional. Extras and the discretion shortcut are off/unassigned in the shipped configuration.

## What's new in 0.9.1

- Configurable Backspace / Escape return key.
- Backspace is the default.
- Updated navigation hints and shortcut-capture cancellation.
- Translations for the new option in all nine languages.
- Existing preferences are preserved.
- No additional keyboard polling while the menu is closed.

See the [full changelog](CHANGELOG.md).

## Known limitations

- Locations are approximate; existing geographic points have been grouped and stabilized rather than replaced with verified exact district boundaries.
- Generic mission status detection is limited to the supported 1.0.2.1 game build.
- Actual mission names, interior detection, real temperature, and Celsius/Fahrenheit selection are not available.
- Weather is a recognized base condition, not necessarily the current transition.
- Japanese and Russian font coverage and the actual overlay still need in-game validation.
- The Windows binary and components were tested outside GTA VI, ViceHook, and Discord. Full live stability, launcher compatibility, and performance are not certified.

## Troubleshooting

If the activity does not appear, check that Discord desktop is open and activity sharing is enabled; verify that ViceHook loads both files from the correct mod directory; ensure VicePresence is enabled and no other presence mod is overriding the activity.

For minimum overhead, use Ultra Light mode, leave unnecessary extras disabled, and switch off diagnostics when not needed.

To report a problem, enable diagnostic logging in Advanced settings, reproduce it, and provide `VicePresence.log` and `ViceHook.log` with the game build, launcher, ViceHook version, and enabled extras. Review logs for personal information before posting publicly.

## Validation and integrity

Version 0.9.1 was compiled for Windows x64 with Zig 0.15.2, with zero compiler warnings. A second build in a separate directory produced the same binary (shared compiler runtime cache). The release component tests passed 253,937 checks; targeted menu ASan/UBSan testing also passed. No in-game execution was performed as part of these tests.

SHA-256 (`VicePresence.asi`):

```
644514f65bcf5bb0919dbce656fa30e315509e9a930c19265ff5d6c6e67c049b
```

## Credits

**Developer:** b0by1178

Thanks to the ViceHook developers and the modding community. The dependency license notices are preserved in `VicePresence.ini`; see also [Third-party notices](THIRD_PARTY_NOTICES.txt).

VicePresence is an unofficial community modification, not affiliated with Rockstar Games or Discord.

**Built for players who value performance, privacy, and customization.**
