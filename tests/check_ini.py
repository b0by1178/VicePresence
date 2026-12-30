"""VicePresence 0.10.1: the shipped INI, the code and the menu must describe the same features.

Run from the project root:  python tests/check_ini.py

* Every key in dist/VicePresence.ini must be read somewhere in src/ (no dead settings).
* Every setting the menu edits (settings.hpp keys[]) must exist in dist/VicePresence.ini.
* Every [Performance] key the code reads must be documented in the INI.
"""
import re
import sys
from pathlib import Path

root = Path(__file__).resolve().parent.parent
code = "\n".join(p.read_text(encoding="utf-8") for p in sorted((root / "src").glob("*")) if p.suffix in (".cpp", ".hpp") and p.name != "header.hpp")
lits = {m.lower() for m in re.findall(r'"((?:discord|general|show|performance|diagnostics|text|images|custom|extras)\.[A-Za-z0-9]+)"', code)}
# Built from a prefix at run time: "images.s" + character key, and "text." + translation key.
dynamic = {"images.sjason", "images.slucia", "images.smandy"}
dynamic |= {"text." + k for k in re.findall(r'\{"(s[a-z]+)", "', code)}

ini, section = {}, ""
for line in (root / "dist" / "VicePresence.ini").read_text(encoding="utf-8").splitlines():
    line = line.strip()
    if not line or line[0] in ";#":
        continue
    if line.startswith("[") and line.endswith("]"):
        section = line[1:-1].lower(); continue
    key = line.split("=", 1)[0].strip().lower()
    ini[f"{section}.{key}"] = line

problems = []
for k in ini:
    if k not in lits and k not in dynamic:
        problems.append(f"INI key not read by the code: {k}")
menu_keys = re.search(r"inline constexpr const char\* keys\[PrefCount\] = \{(.*?)\};", code, re.S).group(1)
for k in re.findall(r'"([a-z]+\.[a-z0-9]+)"', menu_keys):
    if k not in ini:
        problems.append(f"menu setting missing from the INI: {k}")
for k in sorted(l for l in lits if l.startswith("performance.")):
    if k not in ini:
        problems.append(f"performance setting read by the code but not in the INI: {k}")
for p in problems:
    print("FOUND", p)
print(("FAIL " if problems else "PASS ") + f"INI/menu/code consistency: {len(ini)} INI keys, {len(problems)} problems")
sys.exit(1 if problems else 0)
