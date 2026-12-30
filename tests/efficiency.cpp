// Prepared source-only regression tests: run after compilation is authorized.
#include "settings.hpp"
#include <fstream>
#include <iostream>
using namespace vp;
static int checks=0,failed=0;
#define CHECK(...) do{++checks;if(!(__VA_ARGS__)){++failed;std::cerr<<"FAIL "<<__LINE__<<": "<<#__VA_ARGS__<<"\n";}}while(false)
static void equivalence(const Config& c,const Snapshot& s,int64_t start) {
    const auto input=ActivityFilter::from(c).input(s,start);
    const auto rendered=activity(c,s,start);
    CHECK(activity(c,input.snap,input.start)==rendered);
    auto text=activity_text(c,s);
    CHECK(shorten(text.details)==rendered.value("details",""));
    CHECK(shorten(text.state)==rendered.value("state",""));
}
int main() {
    // A drift-only update never hides a structural, timer, privacy or availability change.
    ActivityInput prev{};prev.start=100;prev.snap.mode=Mode::Playing;
    prev.snap.speedKmh=20;prev.snap.hourMinute=600;prev.snap.driveMinutes=2;
    auto next=prev;next.snap.speedKmh=30;next.snap.hourMinute=604;next.snap.driveMinutes=3;
    CHECK(next.numeric_drift(prev));next.snap.speedKmh=-1;CHECK(!next.numeric_drift(prev));
    next=prev;next.snap.hourMinute=-1;CHECK(!next.numeric_drift(prev));
    next=prev;next.snap.driveMinutes=0;CHECK(!next.numeric_drift(prev));
    next=prev;next.snap.wanted=2;CHECK(!next.numeric_drift(prev));
    next=prev;next.snap.mission=1;CHECK(!next.numeric_drift(prev));
    next=prev;next.snap.zone="Port Gellhorn";CHECK(!next.numeric_drift(prev));
    next=prev;next.snap.weather=2;CHECK(!next.numeric_drift(prev));
    next=prev;next.snap.discreet=true;CHECK(!next.numeric_drift(prev));
    next=prev;next.start=101;CHECK(!next.numeric_drift(prev));

    std::ifstream f("dist/VicePresence.ini");auto base=parse_ini(f);
    auto prefs=Preferences::load(base);
    auto ui=prefs;ui.key=117;ui.values[Log]=!ui.values[Log];ui.values[Perf]=!ui.values[Perf];
    ui.values[PerformanceMode]=2;ui.values[BackKey]=Preferences::escapeVK;ui.values[DiscretionKey]=118;
    CHECK(prefs!=ui&&prefs.same_activity(ui));
    ui.values[ShowZone]=!ui.values[ShowZone];CHECK(!prefs.same_activity(ui));
    Snapshot s;s.mode=Mode::Playing;s.character=Character::Lucia;s.mission=1;s.wanted=3;
    s.zone="Ocean Beach";s.driving=true;std::strcpy(s.vehicle,"Banshee");s.money=123456;
    s.speedKmh=100;s.vehicleType=2;s.driveMinutes=3;s.hourMinute=14*60+30;s.weather=1;s.weapon=1;
    for(int l=0;l<LanguageCount;++l)for(int style=0;style<4;++style)for(int loc=0;loc<4;++loc)
    for(int scenario=0;scenario<8;++scenario) {
        auto p=prefs;p.values[Lang]=l;p.values[DiscordLang]=0;p.values[TextStyle]=style;p.values[PreciseLocation]=loc;
        p.values[LocationFormat]=loc%3;p.values[CharacterFormat]=loc%3;
        for(auto k:{ExtraSpeed,ExtraType,ExtraDrive,ExtraClock,ExtraWeather,ExtraWeapon,ShowMoney})p.values[k]=scenario==1;
        p.values[EnvironmentAll]=scenario==1;
        p.values[Spoiler]=scenario==2;p.values[Privacy]=scenario==3;
        p.values[PrivacyTimer]=scenario==4;p.values[AutoPrivacy]=scenario==5;
        p.values[Elapsed]=scenario!=6;p.values[ShowImages]=scenario!=7;
        auto c=p.apply(base);auto sample=s;
        sample.discreet=scenario==4;sample.background=scenario==5;
        equivalence(c,sample,123);
        sample.mode=Mode::Cutscene;equivalence(c,sample,123);
    }
    auto c=prefs.apply(base);auto filter=ActivityFilter::from(c);
    Snapshot changed=s;changed.speedKmh=55;changed.weapon=2;changed.hourMinute=400;changed.money=9999;
    CHECK(filter.input(s,123)==filter.input(changed,123)); // all changed fields off by default
    changed.zone="Downtown";CHECK(filter.input(s,123)!=filter.input(changed,123));
    changed=s;changed.zoneReason=GeoReason::CoveredAlternative;
    CHECK(filter.input(s,123)==filter.input(changed,123));
    auto cityConfig=c;cityConfig.v["custom.ipreciselocation"]="1";
    const auto cityFilter=ActivityFilter::from(cityConfig);
    changed=s;changed.zone="Washington Beach";
    CHECK(cityFilter.input(s,123)==cityFilter.input(changed,123));
    cityConfig.v["custom.ipreciselocation"]="3";
    CHECK(ActivityFilter::from(cityConfig).input(s,123)!=ActivityFilter::from(cityConfig).input(changed,123));
    changed=s;changed.wanted=0;auto unknown=changed;unknown.wanted=-1;
    CHECK(filter.input(changed,123)==filter.input(unknown,123));
    CHECK(filter.input(s,123)!=filter.input(s,456));
    c.v["general.belapsedtime"]="0";filter=ActivityFilter::from(c);
    CHECK(filter.input(s,123)==filter.input(s,456));
    c.v["general.belapsedtime"]="1";c.v["general.bprivacymode"]="1";filter=ActivityFilter::from(c);
    CHECK(filter.input(s,123)==filter.input(changed,456));
    c.v["general.bprivacytimer"]="1";filter=ActivityFilter::from(c);
    CHECK(filter.input(s,123)!=filter.input(s,456));
    c.v["general.bprivacymode"]="0";c.v["general.bautoprivacy"]="1";filter=ActivityFilter::from(c);
    changed=s;changed.background=true;CHECK(filter.input(s,123)!=filter.input(changed,123));
    c.v["general.bautoprivacy"]="0";c.v["general.bprivacytimer"]="0";
    c.v["text.szonemission"]=" [ {zone} | {character} ] ";c.v["text.sstatewanted"]=" | {wanted} · {money} | ";
    c.v["show.bmoney"]="1";equivalence(c,s,123);
    for(uint8_t m=0;m<=uint8_t(Mode::ModMenu);++m){changed=s;changed.mode=Mode(m);equivalence(c,changed,123);}
    // INI lookup and UTF-8 boundary behavior must not change.
    c.v["test.bool"]="TrUe";CHECK(c.flag("TEST.BOOL",false));
    c.v["test.bool"]="FaLsE";CHECK(!c.flag("Test.Bool",true));
    c.v["test.bool"]=std::string(512,'x');CHECK(c.flag("test.bool",true)&&!c.flag("test.bool",false));
    std::string longKey(170,'a');c.v[longKey]="hello";CHECK(c.get(std::string(170,'A'))=="hello");
    c.v["test.int"]="+17";CHECK(c.integer("TEST.INT",0,0,20)==17);
    CHECK(shorten("abc",0).empty());CHECK(shorten("  abc  ",128)=="abc");
    CHECK(shorten("abé",3)=="ab");CHECK(shorten("abé",4)=="abé");
    CHECK(shorten(std::string(500,'a'),300)==std::string(300,'a'));
    CHECK(shorten("Infernus\x01\xff",40)=="Infernus");
    std::cout<<(failed?"FAIL ":"PASS ")<<checks-failed<<"/"<<checks<<" efficiency/visibility checks\n";
    return failed?1:0;
}
