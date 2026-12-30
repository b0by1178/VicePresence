# VicePresence 0.10.6 — Game Integration Update
**Historical source-only integration checkpoint.** Author: b0by1178. This describes the prior integration-only draft; current verification and further edits are in REVIEW_0.10.6.md. The former static_summary.log has been replaced by the current run.

## Evidence and scope
The uploaded WAiNK 0.4.1 log on Darner identified application 1445160676522856458. The user's final WAiNK settings had full preset, empty large_image and small_image; the log records 98/101 bytes in details/state during driving, no hover text. The user also reported that clicking the game icon opens Discord's internal game profile. Discord's Game Profile behavior is controlled by the client (https://support.discord.com/hc/en-us/articles/22045487931799-Members-List-Recent-Activity-FAQ). These observations justify a test with the game identity; they do not establish ownership or authorization, a guaranteed clickable profile or a fixed number of visible rows. Confirm permitted use of the identity before public release.

## Implemented
- Main INI selects the game identity by default. The existing manual sApplicationId configuration can select our own application 1584830952230625523; no new menu preference or user.ini format change. Restart required.
- Config::game_identity identifies the exact game ID. Config::custom_assets is false in game integration even if Show images is on, preventing our application-scoped asset names from being sent to the other application. No asset URL, third-party image, code or binary is reused.
- Both activity_text and activity check the same custom-asset gate, so unavailable hover text is not generated or sent. Existing visible-field priority and byte caps remain. Discord supplies any default artwork; Show images does not suppress an image supplied by Discord itself.
- Original custom applications and the existing image options continue to work. Menu description clarified in all nine languages.
- Add startup/opt-in diagnostic line for selected identity. No new runtime native, host import, per-tick operation, thread, reconnect path or dependency.
- Version markers and documentation are 0.10.6. No actual game-profile link is injected. The use of the registered identity is a test of real gameplay presence, not a claim to be an official mod or the game's publisher.

## Verification
17/17 static source/data/SDK suites passed, including 11/11 new integration guards, 34/34 inherited presentation guards and 88 INI keys consistent with menu and code. The complete game-tick callback, geography, mission sampler, scheduler, assets, data, and SDK are byte-identical to 0.10.5. Only one active INI value changed: sApplicationId. See static_summary.log and integration_comparison.log.
Added C++ regression cases for game-vs-custom identity, old image path, 9 languages, 4 styles, 3 distributions, no custom assets or hover in game mode, privacy, timestamps, mission/wanted priority and 128-byte limits. These cases have NOT been compiled or executed.
The sampler is unchanged; any CPU improvement or degradation is unmeasured. This checkpoint omits all binaries. It is not an installer.

## Pending
Compile and run regression and sanitizer suites after the user's authorization. Then test the two IDs with the same game scene, extras and Discord view (not simultaneously), verify game profile interaction and actual wrapping, and confirm permitted use before distribution. No changes to the separately identified menu-input/geo-performance issues or further layout enhancements were requested in this step.
