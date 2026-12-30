"""Static inspection of the built Windows x64 ASI and its shipped INI."""
import hashlib, re, struct, subprocess
from pathlib import Path

root=Path(__file__).resolve().parents[2]
asi=root/"dist/VicePresence.asi"
ini=root/"dist/VicePresence.ini"
b=asi.read_bytes()
u16=lambda at:struct.unpack_from("<H",b,at)[0]
u32=lambda at:struct.unpack_from("<I",b,at)[0]
pe=u32(0x3c)
assert b[:2]==b"MZ" and b[pe:pe+4]==b"PE\0\0"
assert u16(pe+4)==0x8664 and u16(pe+24)==0x20b
assert u16(pe+22)&0x2000, "not a DLL"
flags=u16(pe+24+70)
assert flags&0x140==0x140, "ASLR/NX missing"
obj=subprocess.check_output(["objdump","-p",str(asi)],text=True)
exports_section=obj.split("[Ordinal/Name Pointer] Table",1)[1].split("\n\n",1)[0]
exports=re.findall(r"^\s*\[\s*\d+\].*?\b(vise_plugin_\w+)\s*$",exports_section,re.M)
export_lines=[x for x in exports_section.splitlines() if re.match(r"^\s*\[\s*\d+\]",x)]
assert len(export_lines)==2 and sorted(exports)==["vise_plugin_init","vise_plugin_shutdown"],exports_section
imports=re.findall(r"DLL Name:\s*(\S+)",obj)
assert "KERNEL32.dll" in imports and all(x.lower()=="kernel32.dll" or re.fullmatch(r"api-ms-win-crt-[a-z]+-l1-1-0\.dll",x,re.I) for x in imports),imports
for marker in (b"0.10.8\0",b"Personalization & Compatibility Update\0",b"b0by1178\0"):
    assert marker in b,marker
manifest=(root/"audit/build/BUILD_SHA256SUMS.txt").read_text().splitlines()
for path in (asi,ini):
    digest=hashlib.sha256(path.read_bytes()).hexdigest()
    assert f"{digest}  {path.relative_to(root).as_posix()}" in manifest
    print(f"PASS SHA-256 {path.name}: {digest}, {path.stat().st_size} bytes")
print("PASS PE32+ x86-64 DLL; ASLR and NX")
print("PASS exports:",", ".join(exports))
print("PASS imports:",", ".join(imports))
print("PASS version, update name, author")
print("Static inspection only; no Windows loading, signature verification or execution.")
