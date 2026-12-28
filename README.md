
# VicePresence 0.9.1 — Precision & Privacy Update

**Developed by b0by1178**

VicePresence is a lightweight and customizable Discord Rich Presence mod for Grand Theft Auto VI, powered by ViceHook.

Designed with performance, simplicity, and customization in mind, VicePresence displays relevant gameplay information on your Discord profile while minimizing unnecessary background processing.

It includes a simple, elegant, and easy-to-use in-game interface that allows you to customize your experience without manually editing configuration files.

## Main Features

- Dynamic Discord Rich Presence.
- Active character detection.
- Current approximate location.
- Area, city, and region-based location formats.
- Current vehicle information.
- Wanted level detection.
- Mission status detection on supported game builds.
- Optional total money display.
- Game session timer.
- Static character and game images.
- Detection of supported gameplay states, including menus, loading screens, and cutscenes.
- Automatic Discord reconnection.
- Independent menu and Discord languages.
- In-game activity preview.

## Customization

Personalize how your activity appears on Discord directly from the in-game settings menu.

Available options include:

- Location and character display formats.
- Individual information visibility.
- Show or hide elapsed playtime.
- Reset the session timer.
- Restore default settings.
- Customizable menu controls.
- Vehicle speed units: km/h or mph.

### Text Styles

Choose between four different activity styles:

- **Classic:** The original VicePresence experience.
- **Compact:** Shorter and more direct activity information.
- **Immersive:** More descriptive gameplay wording.
- **Neutral:** A simple, understated presentation.

## Optional Extras

All additional features are disabled by default and must be manually enabled.

- **Vehicle Speed:** Displays your approximate driving speed.
- **Vehicle Type:** Identifies the current vehicle category.
- **Driving Time:** Displays the duration of the current driving session.
- **Game Clock:** Displays the in-game time.
- **Weather:** Displays recognized base weather conditions.
- **Equipped Weapon:** Indicates whether your character is armed or unarmed.

Features that require additional processing include a visible performance warning in the menu.

You decide which features to enable.

## Privacy Features

VicePresence offers multiple options to control what other people can see on your Discord profile.

### Privacy Mode

Hides gameplay details and displays a general activity instead.

### Automatic Privacy

Automatically hides gameplay information during supported cutscenes or when the game is no longer visible.

### Spoiler-Free Mode

Hides your active character and mission status to reduce accidental spoilers.

### Discretion Hotkey

An optional keyboard shortcut that allows you to quickly toggle temporary privacy mode.

- Unassigned by default.
- Configurable between F1 and F12.
- Does not perform additional keyboard polling while unassigned.
- Includes a notification when toggled.

You can also choose whether to keep the session timer visible while privacy mode is active.

Discord rate limits may delay activity changes.

## Performance

VicePresence prioritizes low overhead and efficient resource usage.

It offers three performance modes:

- **Ultra Light:** The default and recommended mode for minimal overhead.
- **Balanced:** A balance between performance and information refresh frequency.
- **Detailed:** More frequent sampling for users who prefer faster information updates.

Performance modes do not automatically enable optional extras.

Additional optimizations include:

- Adaptive sampling intervals.
- Adaptive performance protection.
- A maximum of two VISE native invocations per plugin tick.
- Cooperative execution budgeting.
- Cached gameplay information.
- Reduced processing while idle or in menus.
- Suspension of gameplay sampling when Discord is disconnected.
- Background configuration saving and Discord communication.
- No overlay rendering while the settings menu is closed.
- Optional performance diagnostics.

The default cooperative execution budget is 0.5 ms. This is not a guaranteed maximum execution time, as individual game calls and system scheduling may exceed the budget.

## Supported Languages

VicePresence supports nine languages for both the settings interface and Discord activity:

- 🇺🇸 English
- 🇪🇸 Spanish
- 🇧🇷 Portuguese
- 🇫🇷 French
- 🇩🇪 German
- 🇷🇺 Russian
- 🇯🇵 Japanese
- 🇮🇹 Italian
- 🇵🇱 Polish

The menu language and Discord activity language can be configured independently.

## Requirements

- Grand Theft Auto VI.
- Windows 64-bit.
- ViceHook 0.35.0.
- A compatible GTA VI game build.
- Discord desktop application.

## Installation

1. Make sure ViceHook is correctly installed.
2. Close the game.
3. Extract the downloaded archive.
4. Copy the following two files into the folder where your ViceHook installation loads mods:
   - VicePresence.asi
   - VicePresence.ini
5. Launch Discord and then start the game.
6. Press F5 to open the VicePresence settings menu.

### Launcher Compatibility

The installation directory depends on your launcher and ViceHook configuration.

Whether you use Darner, Tequila, VODKA, LarpCity, or another launcher, place both VicePresence files in the directory from which ViceHook loads your mods.

For a standard Darner installation, this may be:

`%LOCALAPPDATA%\darner\mods`

Do not assume that every launcher uses the same installation path.

## Updating

1. Close the game.
2. Replace your existing VicePresence.asi and VicePresence.ini with the new versions.
3. Keep VicePresence.user.ini if you want to preserve your existing preferences.
4. Launch the game again.

The user configuration file is automatically created or updated when settings are saved.

To reset your settings, use the restore defaults option in the menu.

## Default Controls

| Key | Action |
|---|---|
| F5 | Open or close the settings menu |
| Up / Down | Navigate menu options |
| Left / Right | Change settings |
| Enter | Select or confirm |
| S | Save settings and close |
| Backspace | Return or cancel without saving |
| Escape | Optional alternative back key |

The menu and back keys can be changed in the General settings category.

Backspace is the default return key starting with version 0.9.1.

## Configuration

Most settings can be changed directly through the in-game interface.

Advanced users can also edit VicePresence.ini manually while the game is closed.

Saved preferences in VicePresence.user.ini take priority over the default configuration file.

## What's New in Version 0.9.1

- Backspace replaces Escape as the default return and cancellation key.
- Added a configurable back key.
- Escape remains available as an alternative.
- Updated menu instructions to reflect the selected key.
- Added translations for the new setting in all nine supported languages.
- Preserved compatibility with previous user preferences.
- No additional keyboard polling when the menu is closed.

All features introduced in version 0.9.0 remain available.

## Known Limitations

- Location detection is based on approximate geographic data.
- Generic mission detection is currently limited to the supported 1.0.2.1 game build.
- Actual mission names, interior detection, and temperature display are not currently available.
- Weather and vehicle information depend on recognized gameplay data.
- Discord may omit optional fields when its activity text limits are reached.
- Japanese and Russian font rendering requires further verification in the actual game overlay.
- Different launchers and game builds may affect compatibility.
- This release passed compilation and component tests outside the game. Full in-game stability and performance have not yet been certified.

## Troubleshooting

If VicePresence does not appear on Discord:

- Make sure the Discord desktop application is running.
- Confirm that Discord activity sharing is enabled.
- Verify that ViceHook is correctly installed.
- Check that both VicePresence files are in the correct mod directory.
- Make sure no other mod is overriding the same Discord activity.
- Verify that VicePresence is enabled in its settings menu.

If you experience performance issues:

- Select Ultra Light mode.
- Disable unnecessary optional extras.
- Disable performance diagnostics when they are not needed.

For bug reports, enable diagnostic logging in the Advanced settings category and provide VicePresence.log and ViceHook.log, together with your game build, launcher, and ViceHook version.

## Validation

Version 0.9.1 was compiled for Windows x64 using Zig 0.15.2.

- Zero compiler warnings.
- Reproducible binary compilation.
- 253,937 successful component checks.
- Targeted AddressSanitizer and UndefinedBehaviorSanitizer tests passed.

These results do not replace testing inside the game.

## File Integrity

The official SHA-256 checksum of the version 0.9.1 ASI file is:

644514f65bcf5bb0919dbce656fa30e315509e9a930c19265ff5d6c6e67c049b

Use this checksum to verify that your file matches the original release.

## Credits

**Developer:** b0by1178

Thanks to the ViceHook developers and the modding community.

Third-party license notices are included in VicePresence.ini.

VicePresence is an unofficial community modification and is not affiliated with Rockstar Games or Discord.

**Built for players who value performance, privacy, and customization.**
