"""Keep retired features out of production; speed and type are opt-in again in 0.9.0."""
from pathlib import Path
import re,sys
src="\n".join(p.read_text(encoding="utf8") for p in Path("src").glob("*") if p.suffix in (".hpp",".cpp") and p.name!="header.hpp")
ini=Path("dist/VicePresence.ini").read_text(encoding="utf8")
gone=["phoneScreenOpen","pedWorn","getVehicleParts","wardrobeItems","IS_PED_SHOOTING","IS_PED_IN_COMBAT","GET_BLIP_COORDS","VI_GET_CLOSEST_WORLD_BLIP_GROUP"]
errors=[x for x in gone if re.search(r"\b"+x+r"\b",src)]
# Locomotion predicates are intentionally restored only in the new opt-in activities task.
# Their gates and cadence are checked by check_activities.py.
# The old full catalog was retired. New add-on fallback is bounded and
# worker-only; the documented addon-vehicle kind never invokes vicerpf.
if re.search(r'readAddonCatalog\(\s*"(?!addon-vehicle")[^"]*"',src):errors.append("full catalogue lookup")
for x in ["bDynamic","bMph","bNearbyName","iCustomMask","sShop","sMoneyAll"]:
    if re.search(r"(?im)^\s*"+x+r"\s*=",ini):errors.append(x)
for key in ["bSpeed","bVehicleType","bDriveTime","bGameClock","bWeather","bWeapon","bMissionName","bDynamicActivities"]:
    if not re.search(r"(?im)^"+key+r"\s*=\s*0\s*$",ini):errors.append(key+" not off")
print(("FAIL" if errors else "PASS")+" removed features and opt-in defaults",errors)
sys.exit(bool(errors))
