"""Inspect the game integration draft without compiling or connecting to Discord."""
from pathlib import Path
import configparser
root=Path(__file__).resolve().parents[1]
c=(root/'src/core.hpp').read_text()
p=(root/'src/plugin.cpp').read_text()
s=(root/'src/settings.hpp').read_text()
cfg=configparser.ConfigParser(interpolation=None)
cfg.read(root/'dist/VicePresence.ini',encoding='utf-8')
def part(text,a,b):
    i=text.index(a)
    return text[i:text.index(b,i+len(a))]
game_id="1445160676522856458"
own_id="1584830952230625523"
checks={
 "shipped game ID and manual custom alternative":cfg['Discord']['sApplicationId']==game_id and own_id in (root/'dist/VicePresence.ini').read_text(),
 "existing ID validation remains":'s.size() >= 17 && s.size() <= 20' in c and 'if (!c.valid_id())' in p,
 "game detection uses exact configured ID":f'kGameApplicationId = "{game_id}"' in c and 'std::string_view(it->second) == kGameApplicationId' in c,
 "game art omits foreign scoped keys and unavailable tooltips":'return image_mode()==ImageOriginal && !game_identity()' in c and 'const bool showImages=c.custom_assets();' in c and 'if (c.custom_assets()) {\n        Json assets=Json::object();' in c,
 "preserve custom image and tooltip path":'put(assets, "large_image", main ? portrait : logo, 256)' in c and 'if (assets.contains("large_image"))' in c and 'if (assets.contains("small_image"))' in c,
 "existing IPC handshake uses selected application ID":'appId=local.id();' in p and '{{"v", 1}, {"client_id", appId}}' in p,
 "no explicit game-page link or competitor resources":'details_url' not in c and 'state_url' not in c and 'large_url' not in c and 'cdn.discordapp.com/app-icons/' not in c,
 "no new menu setting or sampling feature":'discord.sapplicationid' not in part(s,'keys[PrefCount]','// Default when') and all(cfg['Extras'][k]=='0' for k in cfg['Extras']),
 "both diagnostics default off":cfg['Diagnostics']['bLog']=='0' and cfg['Diagnostics']['bPerf']=='0',
 "startup and optional diagnostic identify selected ID":p.count('Discord Application ID: ')==2,
 "original worker/tick code has no integration operations":'game_identity()' not in part(p,'static void VISE_CALL on_tick(','template <class Pred>'),
}
for key,ok in checks.items():print('PASS' if ok else 'FAIL',key)
print(f'{sum(checks.values())}/{len(checks)} static integration checks; C++ execution and Discord behavior pending.')
raise SystemExit(not all(checks.values()))
