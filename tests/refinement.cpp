#include "mock.hpp"
#include "settings.hpp"
#include <iostream>
using namespace vp;
int main(){
    int pass=0,fail=0;
    #define CHECK(x) do{if(x)++pass;else{++fail;std::cerr<<"FAIL "<<__LINE__<<" "<<#x<<"\n";}}while(0)
    auto p=Preferences::load(Config{});
    CHECK(!p.values[EnvironmentAll]&&!p.values[MinimalIcons]&&!p.values[ClockFormat]);
    CHECK(!row_available(RClockFormat,p)&&!row_available(RMinimalIcons,p));
    p.values[ExtraClock]=p.values[ExtraWeather]=p.values[MinimalIcons]=1;
    CHECK(row_available(RClockFormat,p)&&row_available(RMinimalIcons,p));
    Snapshot s;s.mode=Mode::Playing;s.character=Character::Lucia;s.zone="Port Gellhorn";s.hourMinute=14*60+35;s.weather=1;
    for(int l=0;l<LanguageCount;++l){
        p.values[Lang]=l;
        for(int style=0;style<4;++style){
            p.values[TextStyle]=style;p.values[EnvironmentAll]=0;
            auto c=p.apply(Config{});auto t=activity_text(c,s);
            CHECK((t.details.find("14:35")!=std::string::npos)==(style==2));
            CHECK((t.details.find("☀︎")!=std::string::npos)==(style==2));
            CHECK(Options::from(c).gameClock==(style==2));
            p.values[EnvironmentAll]=1;c=p.apply(Config{});t=activity_text(c,s);
            // The location phrase must remain whole in every language,
            // including the post-position/suffix of Japanese.
            auto plain=p;plain.values[ExtraClock]=plain.values[ExtraWeather]=0;
            const auto base=activity_text(plain.apply(Config{}),s);
            CHECK(base.details.find("Port Gellhorn")!=std::string::npos);
            CHECK(t.details.find(base.details+" · ")==0&&t.details.find("14:35")!=std::string::npos);
            CHECK(t.state.find("14:35")==std::string::npos);
            CHECK(Options::from(c).gameClock);
        }
    }
    p.values[Lang]=0;p.values[ClockFormat]=1;
    auto c=p.apply(Config{});CHECK(activity_text(c,s).details.find("2:35 PM")!=std::string::npos);
    s.hourMinute=0;CHECK(activity_text(c,s).details.find("12:00 AM")!=std::string::npos);
    CHECK(activity_text(c,s).details.find("☾")!=std::string::npos);
    p.values[Privacy]=1;c=p.apply(Config{});CHECK(activity(c,s,10).dump().find("12:00")==std::string::npos);
    p.values[Privacy]=0;
    CHECK(weather_code(extra_hash("SUNNY"))==1);
    CHECK(weather_code(extra_hash("am_sunny_sp"))==1);
    CHECK(weather_code(extra_hash("am_rain_au"))==3);
    CHECK(weather_code(extra_hash("am_hurricane"))==4);
    CHECK(weather_code(extra_hash("am_veryfoggy_w"))==5);
    CHECK(weather_code(extra_hash("am_mission_unknown"))==0);
    CHECK(extra_hash("am_shower_clear_au")==0x8a3bc54cu);
    CHECK(weather_code(0xffffffff8a3bc54cULL)==3);
    CHECK(weather_code(0x8a3bc54cULL)==3);
    CHECK(weather_code(0xffffffffa981634bULL)==2);
    CHECK(weather_code(0x73e28c8aULL)==1);
    CHECK(weather_code(0xffffffffeb89e1abULL)==2);
    CHECK(weather_code(0x43f7d610ULL)==2);
    CHECK(weather_code(extra_hash("am_shower_mixedh_su"))==3);
    CHECK(weather_code(extra_hash("am_thunder_lightning_au"))==4);
    CHECK(weather_code(extra_hash("am_seafog_w"))==5);
    CHECK(weather_code(0x000000018a3bc54cULL)==0);
    CHECK(unique_weather_hashes());
    for(auto e:kWeatherCandidates)CHECK(weather_code(e.hash)==e.code);
    Editor editor;editor.weatherProvider=false;editor.begin(Preferences::load(Config{}));
    CHECK(!editor.available(RExtraWeather));CHECK(editor.available(RExtraClock));
    CHECK(weather_code(extra_hash("DRIZZLE"))==3);
    CHECK(weather_code(extra_hash("THUNDERSTORM"))==4);
    CHECK(weather_code(extra_hash("MISTY"))==5);
    CHECK(weather_code(0x1234567812345678ULL)==0);
    auto raw=s;raw.weatherRaw=12345;
    const auto f=ActivityFilter::from(p.apply(Config{}));CHECK(f.input(s,10)==f.input(raw,10));
    raw.mission=0; CHECK(diagnostic_mission_state(raw)==0&&f.input(raw,10).snap.mission==-1);
    raw.mission=-1; CHECK(diagnostic_mission_state(raw)==-1&&f.input(raw,10).snap.mission==-1);
    raw.mission=1; CHECK(diagnostic_mission_state(raw)==1&&f.input(raw,10).snap.mission==1);
    std::istringstream ini(p.serialize());CHECK(Preferences::load(Config{},parse_ini(ini))==p);
    p.values[TextStyle]=2;p.values[ShowWanted]=1;p.values[ShowMoney]=1;p.values[ExtraMission]=1;
    c=p.apply(Config{});s.discreet=false;s.wanted=6;s.mission=1;s.missionTitle="A unique test mission title";
    s.money=123456789;s.driving=true;std::strcpy(s.vehicle,"Long test vehicle description");s.zone="Port Gellhorn";
    auto rendered=activity(c,s,10);
    CHECK(rendered.dump().find("A unique test mission title")!=std::string::npos);
    CHECK(rendered["details"].get<std::string>().size()<=128);
    CHECK(rendered["state"].get<std::string>().size()<=128);
    auto withSign=extra_hash("THUNDERSTORM");
    if(withSign&0x80000000u)CHECK(weather_code(0xffffffff00000000ULL|withSign)==4);
    // Real host calls are not made; simulate a slow mission provider.
    mock::reset();mock::stateKnown=mock::allKnown;auto host=mock::host();Sampler sampler;sampler.h=&host;sampler.hooks=mock::hooks();
    sampler.hooks.mission=[](void*){mock::spin(2000);return 1;};
    auto now=Clock::now()+1h;sampler.configure(Options{},true,now);
    for(int i=0;i<300;++i){sampler.tick(now);now+=33ms;}
    CHECK(sampler.missionEarliest>now);auto reads=sampler.runs[Mission];
    for(int i=0;i<300;++i){sampler.tick(now);now+=33ms;}
    CHECK(sampler.runs[Mission]==reads);
    // A post-cinematic check must honor an existing backoff.
    auto ready=sampler.missionEarliest;
    sampler.set_mode(Mode::Cutscene,now);sampler.set_mode(Mode::Playing,now);
    CHECK(sampler.due[Mission]==std::max(now,ready));
    sampler.missionEarliest={};
    sampler.set_mode(Mode::Cutscene,now);sampler.set_mode(Mode::Playing,now);
    CHECK(sampler.due[Mission]==now);
    // Model an isolated slow coordinate read. No additional game calls,
    // no retry during cooldown (including event hints and rescheduling).
    mock::reset(); mock::stateKnown=mock::allKnown;
    auto geoHost=mock::host();
    geoHost.invoke_native=[](void* ctx,uint64_t hash,vise_native_ctx_v1* call)->vise_status_t{
        if(hash==n::GET_ENTITY_COORDS)mock::spin(2000);
        return mock::invoke(ctx,hash,call);
    };
    Sampler geoSampler;geoSampler.h=&geoHost;geoSampler.hooks=mock::hooks();
    auto opt=Options{};geoSampler.configure(opt,true,now);
    for(int i=0;i<150;++i){geoSampler.tick(now);now+=33ms;}
    CHECK(mock::calls[n::GET_ENTITY_COORDS]==1&&geoSampler.zoneEarliest>now);
    CHECK(geoSampler.zoneTiming.reads==1&&geoSampler.zoneTiming.cooldowns==1);
    CHECK(geoSampler.zoneTiming.nativeMaxNs>=1000000);
    CHECK(geoSampler.snap.zone&&*geoSampler.snap.zone);
    geoSampler.on_events(EventPlayer,now);geoSampler.schedule(now);
    CHECK(geoSampler.due[Zone]>=geoSampler.zoneEarliest);
    for(int i=0;i<300;++i){geoSampler.tick(now);now+=33ms;}
    CHECK(mock::calls[n::GET_ENTITY_COORDS]==1);
    // Turning off the existing automatic protection removes the cooldown;
    // diagnostics disabled means no phase counters are collected.
    opt.protection=false;geoSampler.configure(opt,false,now);
    CHECK(geoSampler.zoneEarliest==Clock::time_point{});
    for(int i=0;i<150;++i){geoSampler.tick(now);now+=33ms;}
    CHECK(mock::calls[n::GET_ENTITY_COORDS]>=2&&geoSampler.zoneTiming.reads==1);
    std::cout<<"Refinement: "<<pass<<" passed, "<<fail<<" failed\n";return fail?1:0;
}
