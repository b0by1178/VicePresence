// Compile once against 0.10.6 and once against 0.10.7 (-DVP_ARTWORK107).
// Compare every serialized activity after validating the only intentional change.
#include "settings.hpp"
#include <iostream>
using namespace vp;
int main(){
    int cases=0;
    for(int own=0;own<2;++own){
        Config base;
        base.v["discord.sapplicationid"]=std::string(own?kVicePresenceApplicationId:kGameApplicationId);
        auto p=Preferences::load(base);
        for(int l=0;l<LanguageCount;++l)for(int style=0;style<4;++style)for(int dist=0;dist<3;++dist)
        for(int mode=0;mode<=int(Mode::ModMenu);++mode)for(int images=0;images<2;++images)for(int var=0;var<6;++var){
            p.values[Lang]=l;p.values[TextStyle]=style;p.values[Distribution]=dist;p.values[ShowImages]=images;
            p.values[ExtraMission]=p.values[ExtraClock]=p.values[ExtraWeather]=p.values[ExtraSpeed]=p.values[ExtraType]=p.values[ExtraDrive]=p.values[ExtraWeapon]=p.values[ExtraActivity]=p.values[EnvironmentAll]=p.values[MinimalIcons]=var>=2;
            p.values[Privacy]=var==4;p.values[ShowMoney]=var>=2;
            Snapshot s;s.mode=Mode(mode);s.character=Character(var%4);s.zone="Port Gellhorn";s.wanted=var==2?3:0;
            s.driving=var==3;s.mission=var==2?1:0;s.missionTitle=var==2?"Confirmed mission":nullptr;
            s.money=12345;s.weather=2;s.hourMinute=14*60+35;s.speedKmh=90;s.vehicleType=1;s.driveMinutes=8;
            s.weapon=1;s.motion=Motion::Running;s.discreet=var==5;std::strcpy(s.vehicle,"Vapid Lowline");
            auto config=p.apply(base);auto a=activity(config,s,123);
#ifdef VP_ARTWORK107
            if(!own&&images){
                if(!a.contains("assets")||a["assets"].size()!=1||a["assets"]["large_image"]!=kPreviousGameLogoUrl){std::cerr<<"unexpected art at case "<<cases<<'\n';return 1;}
                a.erase("assets");
            }
            if(a!=activity(config,s,123,false)){std::cerr<<"fallback differs at case "<<cases<<'\n';return 2;}
#endif
            std::cout<<a.dump()<<'\n';++cases;
        }
    }
    std::cerr<<"PASS "<<cases<<" serialized activity cases\n";
}
