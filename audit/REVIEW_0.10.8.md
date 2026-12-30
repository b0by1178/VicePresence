# VicePresence 0.10.8 — Auditoría de publicación / Release audit

**Autor / Author:** b0by1178

## Original build and offline validation
The compiled release was built with Zig 0.15.2, C++17, Windows x64 GNU, `-O2 -s -Wall -Wextra -Werror`. Two separate clean builds generated the identical ASI with zero warnings or errors. PE32+ x64, ASLR and NX; exports only `vise_plugin_init` and `vise_plugin_shutdown`. Imports KERNEL32 and universal CRT components; no digital signature.

| Check / Comprobación | Result / Resultado |
| --- | --- |
| Release C++ suites | 16/16 |
| ASan + UBSan executions | 10/10 |
| TSan executions | 2/2 |
| Static and SDK suites | 19/19 |
| Image/provider source/model guards | 22/22 |
| Menu checks | 242,066/242,066 |
| Presentation and geometry checks | 1,153/1,153 |
| Activity comparison cases | 25,920/25,920 identical |
| Custom image and fallback combinations | 12,960/12,960 |
| SDK exports and native calls | 24 exports, 29 natives checked |

Sanitizers were run on portable C++ components in Linux, not on the Windows DLL; leak detection was not enabled. SDK declarations checked against bundled SDK 0.35.0 and exports checked against a local ViceHook 0.36.0 DLL. Live test reported by the developer: **ViceHook 0.38.0, Darner and Tequila**. Other launchers are not verified.

## Publication package
- ASI unchanged from the verified build: 1,852,416 bytes; SHA-256 `24d2ead1e465a3ef64a4f2cd2cf6d0d62ab437f78869d041f0978cddb2b425f8`.
- INI settings unchanged; only a comment was edited for publication. SHA-256 of the distributed INI: `1c8cd67a277ecb9694385f0c2be72c3979ec9796d04814780401fe3a4a7ee63d`.
- The production C++ files, catalogue data, art, SDK and dependencies are byte-identical to the audited build inputs. Two provenance Markdown files were edited for publication without changing the data. Integrity-list entries for those edited documents and the INI were refreshed; original comparative evidence remains in the private audited project. Historical test fixtures and migration checks are retained intact.
- The package includes source checks and test inputs, not raw execution logs. This summary records the original audit; the publication packaging does not constitute a fresh compilation or full sanitizer rerun.

## Publication checks / Comprobaciones del paquete

Rechecked after the documentation edits: all 39 input manifest entries, 22/22 image/provider checks, 21/21 presentation compatibility checks, 89 INI keys with zero discrepancies, and both offline catalogue generators. No C++ compilation was performed.

## Limits / Límites
No independent live FPS measurement or Windows DLL execution was performed during the offline audit. Mission names and geography are heuristic; weather requires the separate optional provider and unknown states are omitted. Discord controls image acceptance, line wrapping and its game card. No claim of universal compatibility or zero performance impact. Confirm authorization for the configured Discord application identity and external artwork before distributing.
