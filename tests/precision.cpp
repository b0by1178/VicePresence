#include "mock.hpp"
#include "settings.hpp"
#include <fstream>
#include <iostream>
using namespace vp;
static int checks=0, failures=0;
#define CHECK(...) do { ++checks; if(!(__VA_ARGS__)) { ++failures; std::cerr<<"FAIL "<<__LINE__<<": "<<#__VA_ARGS__<<"\n"; } } while(false)
int main(){
    std::ifstream f("dist/VicePresence.ini"); auto base=parse_ini(f);
    auto p=Preferences::load(base);
    for(auto k:{ExtraSpeed,ExtraType,ExtraDrive,ExtraClock,ExtraWeather,ExtraWeapon,ExtraMission,Spoiler,PrivacyTimer,DiscretionKey,TextStyle,PerformanceMode,PreciseLocation,SpeedUnit})CHECK(!p.values[k]);
    Snapshot s;s.mode=Mode::Playing;s.character=Character::Lucia;s.zone="Ocean Beach";s.driving=true;
    std::strcpy(s.vehicle,"Banshee");s.speedKmh=100;s.mission=1;s.wanted=3;s.hourMinute=14*60+25;s.weather=1;s.weapon=1;
    CHECK(location_label("Ocean Beach",0)=="Ocean Beach");
    CHECK(location_label("Ocean Beach",1)=="Vice Beach");
    CHECK(location_label("Ocean Beach",2)=="Leonida · Vice-Dale County · Vice Beach · Ocean Beach");
    CHECK(location_label("Ocean Beach",3)=="Vice Beach · Ocean Beach");
    {
        auto old=p;old.values[PreciseLocation]=2;
        auto current=old;current.values[PreciseLocation]=3;
        std::istringstream input(current.serialize());
        CHECK(Preferences::load(base,parse_ini(input))==current);
        CHECK(!old.same_activity(current));
        Editor editor;editor.begin(old);editor.page=4;
        while(editor.id()!=RPreciseLocation)editor.move(1);
        editor.change(1);CHECK(editor.draft.values[PreciseLocation]==3);
        editor.change(1);CHECK(editor.draft.values[PreciseLocation]==0);
        editor.change(-1);CHECK(editor.draft.values[PreciseLocation]==3);
        for(int l=0;l<LanguageCount;++l)CHECK(*locationLevels[3][l]);
    }
    CHECK(location_label("Key Lento",2)=="Leonida · Mariana County · Key Lento");
    CHECK(location_label("",2).empty());
    LocationCache positionTest;
    CHECK(std::string(positionTest.resolve(2224,494))=="Ocean Beach");
    CHECK(std::string(positionTest.resolve(1e20f,0)).empty());
    for(int l=0;l<LanguageCount;++l){
        p.values[Lang]=l;p.values[DiscordLang]=0;
        p.values[ExtraSpeed]=1;p.values[SpeedUnit]=1;
        p.values[ShowWanted]=0;p.values[ShowMission]=0;
        auto c=p.apply(base);auto a=activity(c,s,100);
        CHECK(c.get("general.slanguage")==codes[l]);
        CHECK(a["details"].get<std::string>().find("Ocean Beach")!=std::string::npos);
        CHECK(a["state"].get<std::string>().find("62 mph")!=std::string::npos);
        CHECK(a["state"].get<std::string>().find("Lucia")!=std::string::npos);
        CHECK(a["state"].get<std::string>().find("Banshee")!=std::string::npos);
        for(int r=0;r<RowCount;++r)CHECK(*labels[r][l]&&*descriptions[r][l]);
        // Locale round trip, including the independent Discord selection.
        p.values[DiscordLang]=l+1;std::istringstream in(p.serialize());
        CHECK(Preferences::load(base,parse_ini(in))==p);
        for(int style=0;style<4;++style)for(int precision:{2,3}){
            p.values[TextStyle]=style;p.values[PreciseLocation]=precision;
            c=p.apply(base);a=activity(c,s,100);
            CHECK(a["details"].get<std::string>().find("Ocean Beach")!=std::string::npos);
            CHECK(a["details"].get<std::string>().size()<=128);
            CHECK(a["state"].get<std::string>().size()<=128);
            CHECK(a["state"].get<std::string>().find("62 mph")!=std::string::npos);
        }
        p.values[TextStyle]=p.values[PreciseLocation]=0;
    }
    p=Preferences::load(base);p.values[Lang]=1;p.values[ExtraSpeed]=1;p.values[SpeedUnit]=1;
    auto c=p.apply(base);CHECK(activity(c,s,100)["details"]=="On a mission in Ocean Beach");
    p.values[Spoiler]=1;c=p.apply(base);
    auto a=activity(c,s,100);
    CHECK(a["details"].get<std::string>().find("mission")==std::string::npos);
    CHECK(a.dump().find("Lucia")==std::string::npos);
    CHECK(!Options::from(c).mission&&!Options::from(c).character);
    s.discreet=true;a=activity(c,s,100);CHECK(!a.contains("state")&&!a.contains("timestamps")&&a["details"]=="In Vice City");
    CHECK(presence_view(s,10,20000).discreet);
    s.mode=Mode::Paused;CHECK(s.visible().discreet);
    p.values[PrivacyTimer]=1;c=p.apply(base);a=activity(c,s,100);CHECK(a.contains("timestamps")&&!a.contains("state"));
    s.discreet=false;s.mode=Mode::Playing;
    p.values[Spoiler]=0;p.values[PrivacyTimer]=0;
    p.values[PerformanceMode]=0;auto ultra=Options::from(p.apply(base));
    p.values[PerformanceMode]=1;auto balanced=Options::from(p.apply(base));
    p.values[PerformanceMode]=2;auto detailed=Options::from(p.apply(base));
    CHECK(ultra.interval[Core]==1000 && balanced.interval[Core]==1000 && detailed.interval[Core]==500);
    CHECK(ultra.interval[Zone]>balanced.interval[Zone]&&balanced.interval[Zone]>detailed.interval[Zone]);
    CHECK(!detailed.weather&&!detailed.gameClock&&!detailed.weapon&&!detailed.driveTime);
    p.values[DiscretionKey]=117;std::istringstream in(p.serialize());CHECK(Preferences::load(base,parse_ini(in))==p);
    CHECK(p.backKey()==Preferences::backspaceVK);
    p.values[BackKey]=Preferences::escapeVK;std::istringstream backIni(p.serialize());CHECK(Preferences::load(base,parse_ini(backIni))==p);
    auto oldIni=base;oldIni.v.erase("general.ibackkeyvk");CHECK(Preferences::load(oldIni).backKey()==Preferences::backspaceVK);
    oldIni.v["general.ibackkeyvk"]="47";CHECK(Preferences::load(oldIni).backKey()==Preferences::backspaceVK);
    oldIni.v["general.ibackkeyvk"]="27";CHECK(Preferences::load(oldIni).backKey()==Preferences::escapeVK);
    auto conflict=base;conflict.v["general.idiscretionkeyvk"]="116";CHECK(!Preferences::load(conflict).values[DiscretionKey]);
    conflict.v["general.idiscretionkeyvk"]="65";CHECK(!Preferences::load(conflict).values[DiscretionKey]);
    auto alias=base;alias.v["general.slanguage"]="ja";CHECK(Preferences::load(alias).lang()==6);
    // No additional native queries in the standard profile. Privacy sampling never invokes a native.
    mock::reset();mock::stateKnown=mock::allKnown;auto h=mock::host();Sampler sampler;sampler.h=&h;sampler.hooks=mock::hooks();auto time=Clock::now()+1h;
    sampler.configure(base,time);for(int i=0;i<2000;++i){int n=mock::total;sampler.tick(time);CHECK(mock::total-n<=2);time+=16ms;}
    CHECK(!mock::calls[n::GET_ENTITY_SPEED]&&!mock::calls[n::GET_CLOCK_HOURS]&&!mock::calls[n::_GET_PED_CURRENT_HELD_WEAPON]);
    // Three stable stationary readings may double the interval; moving in the
    // same area resets it. Disabling the option invalidates the location cache.
    sampler.geoCache.clear();sampler.stable[Zone]=0;
    mock::pos[0]=1706.f;mock::pos[1]=483.1f;
    auto readZone=[&]{sampler.budget={time,500,0};const int n=mock::total;sampler.run(Zone,time);CHECK(mock::total==n+1);};
    for(int i=0;i<4;++i)readZone();
    CHECK(sampler.interval(Zone)==2*sampler.opt.interval[Zone]);
    mock::pos[0]=1730.f;readZone();
    CHECK(std::string(sampler.snap.zone)=="Ocean Beach"&&sampler.interval(Zone)==sampler.opt.interval[Zone]);
    auto hidden=Options::from(base);hidden.zone=false;sampler.configure(hidden,false,time);
    CHECK(!sampler.geoCache.valid&&!*sampler.snap.zone&&!sampler.wants(Zone));
    auto opt=Options::from(base);opt.privacy=true;sampler.configure(opt,false,time);int before=mock::total;
    for(int i=0;i<1000;++i){sampler.tick(time);time+=16ms;}
    CHECK(mock::total==before);
    std::cout<<(failures?"FAIL ":"PASS ")<<checks-failures<<"/"<<checks<<" precision/privacy/language checks\n";return failures?1:0;
}
