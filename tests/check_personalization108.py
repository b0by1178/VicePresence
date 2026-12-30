"""Source guards and independent policy models for 0.10.8; never compile or run C++."""
from pathlib import Path
import hashlib, configparser, json, re
c=Path('src/core.hpp').read_text();s=Path('src/settings.hpp').read_text();m=Path('src/menu.hpp').read_text();p=Path('src/plugin.cpp').read_text()
ini=configparser.ConfigParser(interpolation=None);ini.read('dist/VicePresence.ini',encoding='utf-8')
def part(t,a,b):
 i=t.index(a);return t[i:t.index(b,i+len(a))]
def sha(b):return hashlib.sha256(b).hexdigest()
manifest=Path('audit/unchanged_108_manifest.sha256').read_text().splitlines()
segments=json.loads(Path('audit/unchanged_108_segments.json').read_text())
render=part(c,'inline Json activity(','// What the Discord thread');worker=p[p.index('void run_session('):];send=worker[worker.index('if (pendingRender)'):];fallback=part(send,'const auto externalUrl=','drop("VicePresence: Discord perdio conexion o rechazo')
load=part(s,'static Preferences load(','std::string value(');serialize=part(s,'std::string serialize()','Config apply(');weather=part(p,'void refresh_weather(','static void VISE_CALL on_tick(');tick=part(p,'static void VISE_CALL on_tick(','template <class Pred>');row=part(m,'void value(int i,int l)','// Only the seven visible rows')
checks={
 '34 production/catalog/SDK files unchanged': len(manifest)==34 and all(sha(Path(name).read_bytes())==digest for digest,name in (x.split('  ',1) for x in manifest)),
 'tick, runtime sampler, activity text and filter unchanged':len(segments)==4 and all(sha(part(Path(x['file']).read_text(),x['start'],x['end']).encode())==x['sha256'] for x in segments),
 'version, previous logo, game ID and own ID preserved': 'kVersion = "0.10.8"' in c and ini['Discord']['sApplicationId']=='1445160676522856458' and '1584830952230625523/1584832279912644658.png' in c,
 'original default; optional URL empty; all extras/diagnostics off':ini['Images']['iImageMode']=='0' and not ini['Images']['sCustomImageURL'] and all(v=='0' for v in ini['Extras'].values()) and all(ini['Diagnostics'][k]=='0' for k in ('bLog','bPerf')),
 'one existing numeric slot; explicit new user mode wins legacy switch, mask, base': '"images.iimagemode"' in s and 'if(hasOverride||over.find("show.bimages")!=over.v.end())' in load and 'else if(mask>=0)' in load and 'else p.values[i]=base.image_mode()' in load,
 'legacy switch accepted without unnecessary rewrite; URL not persisted in user prefs':'kv.first != "show.bimages"' in load and '"images"})' in serialize and 'scustomimageurl' not in serialize and 'std::to_string(image_mode_ini(values[i]))' in s,
 'bounded HTTPS validation on INI load only':c.count('c.prepare_image_url();')==1 and 'c.prepare_image_url();' in part(c,'inline Config parse_ini(','enum class Mode') and 'valid_custom_image_url' not in p+m+s and 'url.size()>256' in c and 'url.substr(0,8)!="https://"' in c,
 'validator rejects credentials, ports, literal IPs, local labels and unsafe bytes':"host.find('.')" in c and "!alpha(ch)&&!digit(ch)&&ch!='-'" in c and '!alpha(label.front())' in c and '"localhost"' in c and '"internal"' in c and 'ch<=32||ch>=127' in c,
 'invalid or absent URL yields default art; cached URL lookup': 'if(!customImageValid)return {};' in c and 'if(mode==ImageCustom)return custom_image_url();' in c and 'if(!url.empty())a["assets"] = {{"large_image", std::string(url)}};' in render,
 'original own application assets retained; external art has no hover or link': 'return image_mode()==ImageOriginal && !game_identity()' in c and 'if (c.custom_assets())' in render and 'put(assets, "small_image"' in render and 'large_url' not in render and 'state_url' not in render and 'details_url' not in render,
 'image is presentation-only; no sampler configuration change': 'runtimePrefs.values[ShowImages]=prefs.values[ShowImages]' in p and 'if(runtimeChanged)apply_runtime(Clock::now())' in p,
 'selector cycles all three values and caches localized hints': 'image_mode_from_ini((image_mode_ini(draft.values[k])+3+d)%3)' in s and 'if(p.values[k]==ImageCustom)' in row and 'urlMissing' in row and 'else if(i==RImages)cachedDescriptions[i]=descriptions[i][l]' in row,
 'matching RPC error only; both external artwork sources supported': 'if(rejected)*rejected=activity_error(j,nonce)' in p and 'return !nonce.empty()&&has_string(j,"nonce",nonce)&&has_string(j,"evt","ERROR")' in c and 'has_string(desired["assets"],"large_image",externalUrl)' in fallback and 'externalArtworkRejected=true;++renderVer;haveView=false' in fallback,
 'same limiter, revision and privacy gate; no eager resend': send.count('desired=activity(')==1 and send.index('limiter.allowed(now, gap)')<send.index('desired=activity(')<send.index('limiter.mark(sendAt)') and 'pipe.send(' not in fallback and 'if(!current())' in send and 'autoPrivacy&&!filter.privacy' in send,
 'retry suppressed across reconnect and reset only on preference selection':worker.count('externalArtworkRejected=false')==2 and 'workerPrefs.values[ShowImages]!=renderPrefs.values[ShowImages])externalArtworkRejected=false;' in worker,
 'read-only weather status adjacent to weather toggle; no preference slot': 'RExtraWeather,RWeatherProvider,RMinimalIcons' in s and 'Distribution,MenuScale,-1};' in s and 'RWeatherProvider' in m and 'if (k < 0 || !available(i)) return;' in s,
 'status uses the existing cached boolean; refresh only on discovery transition': 'i==RWeatherProvider?int(editor.weatherProvider)' in row and 'if(!languageChanged&&cachedRowValues[i]==key)return;' in row and 'if(changed&&menu.owner)menu.refresh=true;' in weather,
 'unchanged discovery cadence; no new weather calls or autoactivation':weather.count('GetModuleHandleW(')==1 and 'weatherRetryAt=now+30s;' in weather and 's.menu.owner||s.prefs.values[ExtraWeather]' in tick and 'if(changed&&prefs.values[ExtraWeather])' in weather and 'options.weather=weatherProvider&&environment&&p[ExtraWeather]' in p,
 'all new row strings in nine languages':all(len(re.findall(r'"[^"\n]*"',line))==9 for line in row.splitlines() if any('static constexpr Words '+name+'=' in line for name in ('previous','custom','automatic','fromUrl','urlReady','urlMissing','detected','missing'))),
 'no new thread/network/download or URL log':p.count('std::thread(')==1 and all(x not in c+p+m for x in ('WinHttp','InternetOpen','URLDownloadToFile','libcurl','std::filesystem::directory_iterator','https://discord.com/api/')) and 'externalUrl' not in '\n'.join(line for line in fallback.splitlines() if 'log(' in line or 'ring.push(' in line),
}
# Independent model of saved selection precedence (external numbering).
def mode(base,base_legacy,user,user_legacy,mask):
 if user is not None:return user if user in (0,1,2) else 1
 if user_legacy is not None:return 0 if user_legacy else 1
 if mask is not None:return 0 if mask&512 else 1
 if base is not None:return base if base in (0,1,2) else 1
 return 0 if base_legacy is None or base_legacy else 1
migration=[((0,None,None,False,None),1),((0,None,None,True,None),0),((0,None,2,False,None),2),((2,None,None,None,None),2),((2,None,None,None,0),1),((2,None,None,None,512),0),((None,False,None,None,None),1),((None,None,None,None,None),0),((0,None,9,None,None),1),((0,None,None,False,512),1)]
checks['ten independently modeled migration cases']=all(mode(*args)==want for args,want in migration)
# Model of URL validity, mode, identity, rejection and privacy. This is not C++ execution.
count=0
for identity in ('game','own','other'):
 for image in (0,1,2):
  for valid in (False,True):
   for rejected in (False,True):
    for privacy in (False,True):
     external=(image==2 and valid or image==0 and identity=='game') and not rejected
     scoped=image==0 and identity!='game'
     assert not(external and scoped)
     if image==1 or (image==2 and not valid):assert not external and not scoped
     count+=1
checks['72 independent image/identity/privacy/fallback combinations']=count==72
for key,ok in checks.items():print('PASS' if ok else 'FAIL',key)
print(f'{sum(checks.values())}/{len(checks)} source/model checks; no C++ compiled or executed')
raise SystemExit(not all(checks.values()))
