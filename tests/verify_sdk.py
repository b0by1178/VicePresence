"""VicePresence 0.10.1: check the ViceHook exports and natives the source uses against the SDK.

Usage, from the project root:
    python tests/verify_sdk.py <ViceHook sdk/inc folder> <ViceHook.dll>

The SDK headers (main.h, natives.h) come from github.com/0x000NULL/vicehook, tag v0.35.0.
No objdump needed: the DLL export table is read directly.
"""
import re
import struct
import sys
from pathlib import Path

sdk=Path(sys.argv[1]); dll=Path(sys.argv[2]) if len(sys.argv)>2 else None
src = Path("src")
api = (sdk / "main.h").read_text(encoding="utf-8", errors="replace")
natives = (sdk / "natives.h").read_text(encoding="utf-8", errors="replace")


def pe_exports(path):
    data = path.read_bytes()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    assert data[pe:pe + 4] == b"PE\0\0", "not a PE file"
    opt = pe + 24
    magic = struct.unpack_from("<H", data, opt)[0]
    dirs = opt + (112 if magic == 0x20B else 96)
    exp_rva = struct.unpack_from("<I", data, dirs)[0]
    nsec = struct.unpack_from("<H", data, pe + 6)[0]
    sec = opt + struct.unpack_from("<H", data, pe + 20)[0]
    sections = [struct.unpack_from("<IIII", data, sec + i * 40 + 8) for i in range(nsec)]

    def off(rva):
        for vsize, vaddr, rawsize, rawptr in sections:
            if vaddr <= rva < vaddr + max(vsize, rawsize):
                return rva - vaddr + rawptr
        raise ValueError(hex(rva))

    e = off(exp_rva)
    count, names = struct.unpack_from("<I", data, e + 24)[0], struct.unpack_from("<I", data, e + 32)[0]
    out = set()
    for i in range(count):
        p = off(struct.unpack_from("<I", data, off(names) + 4 * i)[0])
        out.add(data[p:data.index(b"\0", p)].decode())
    return out


def norm(s):
    s = re.sub(r"/\*.*?\*/", "", s)
    s = re.sub(r"\b(const|struct)\b", lambda m: m.group(1), s)
    return re.sub(r"\s+", "", s)


# Exports: name -> parameter types as VicePresence declares them.
expected = {
    "drawText": "constchar*,float,float,float,uint32_t,int", "getTextWidth": "constchar*,float",
    "drawRect": "float,float,float,float,uint32_t",
    "drawGradient": "float,float,float,float,uint32_t,uint32_t,int,float,float",
    "keyIsDown": "int", "inputOwnerPop": "int", "inputOwnerPush": "HMODULE,constchar*,uint32_t",
    "inputOwnerIsTop": "int", "inputOwnerTop": "char*,int",
    "createTextureFromPixels": "constuint32_t*,int,int", "drawImage": "int,float,float,float,float,float",
    "inputClaim": "HMODULE,constchar*,constint*,int,constchar*", "inputRelease": "int",
    "inputConflicts": "int,char*,int", "getHookKey": "int", "showNotification": "constchar*",
    "textLabelGet": "uint32_t,char*,int", "moneyGet": "int", "gameState": "uint32_t*",
    "getHookVersion": "", "gameInView": "", "releaseTexture":"int", "scriptList":"uint32_t*,uint32_t*,int", "catalogGet":"constchar*,char*,int",
}
code = "".join(p.read_text(encoding="utf-8") for p in sorted(src.glob("*.[ch]pp")) if p.name!="header.hpp")
used = set(re.findall(r'(?:VP_API\(\w+,\s*|GetProcAddress\(\w+,\s*|proc<\w+>\(\w+,\s*)"([A-Za-z0-9]+)"', code))
windows={"GetForegroundWindow":"Foreground","GetWindowThreadProcessId":"WindowPid","GetClientRect":"ClientRect"}
for name,alias in windows.items():
    assert f"proc<{alias}>(user32,\"{name}\")" in code and f"using {alias}=decltype(&::{name});" in code
assert used & set(windows)==set(windows)
used-=set(windows)
assert used == set(expected), ("export list changed", sorted(used ^ set(expected)))
exports = pe_exports(dll) if dll else None
flat = re.sub(r"\s+", " ", api)
for name in sorted(used):
    m = re.search(r"VH_API [^;(]*\b" + name + r"\(([^)]*)\)", flat)
    assert m, name + " missing in main.h"
    params = ",".join(re.sub(r"\s*\b\w+$", "", p.strip()) if re.search(r"[\w*]\s+\w+$", p.strip()) else p.strip() for p in m.group(1).split(",")) if m.group(1).strip() not in ("", "void") else ""
    assert norm(params) == expected[name], (name, params, expected[name])
    assert exports is None or name in exports, name + " not exported by the DLL"
assert re.search(r"VH_API float getTextWidth\(", flat)
print("Optional USER32 functions use WINAPI decltype signatures and are resolved separately.")
print(len(used), "ViceHook exports: declared in main.h with the same parameters and exported by the DLL" if dll else "exports checked against bundled header only")

# Natives: names, argument cells and return cells.
table = dict(re.findall(r"inline constexpr uint64_t (\w+) = 0x([0-9A-Fa-f]{16})ULL;", (src / "game.hpp").read_text()))
game = (src / "game.hpp").read_text()
checked = 0
for name, h in sorted(table.items()):
    if name.startswith("VISE_"):
        print(f"{h} {name}: VISE host query, not a ViceHook native (fallback only)")
        continue
    line = next((l for l in natives.splitlines() if "0x" + h.lower() + "ull" in l.lower() and "inline " in l), None)
    assert line, name + " not in natives.h"
    fn = re.search(r"\b(\w+)\(([^)]*)\)\s*\{", line)
    assert fn.group(1) == name, (name, fn.group(1))
    ret = line.split("static inline", 1)[1].split(fn.group(1))[0].strip()
    params = [p for p in fn.group(2).split(",") if p.strip()]
    cells = sum(2 if p.strip().startswith(("Entity ", "Vector3 ")) else 1 for p in params)
    rcells = 2 if ret in ("Entity", "Vector3") else 1
    calls = re.findall(r"(?:call|yes)\(n::" + name + r",\s*\{([^}]*)\}(?:,\s*(\d))?\)", game)
    assert calls, name + " declared but never called"
    for args, r in calls:
        n = len([a for a in args.split(",") if a.strip()])
        assert n == cells, (name, "args", n, cells)
        assert int(r or 1) <= rcells, (name, "returns", r, rcells)
        checked += 1
    print(f"{h} {line.strip().split('{')[0].replace('static inline ', '')}  x{len(calls)}")
print(checked, "native calls checked against natives.h")
other = set(re.findall(r"0x[0-9A-Fa-f]{16}ULL", code)) - {"0x" + h + "ULL" for h in table.values()}
models = {"0xfbf1dae41545b75dULL", "0x6b13b6b43f959856ULL", "0x95460bfdb3907738ULL"}  # Jason, Lucia, Mandy model hashes
assert other <= models, ("unexpected 64-bit constants", other - models)
print("no other native hashes in the source")
