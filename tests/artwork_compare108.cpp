// Compile against 0.10.7 and 0.10.8 (-DVP_ARTWORK108). Compare complete
// legacy JSON, and independently verify custom URL and fallback in 0.10.8.
#include "settings.hpp"
#include <iostream>
using namespace vp;
int main(){
    int cases=0;
#ifdef VP_ARTWORK108
    int customCases=0;
#endif
    for(int own=0;own<2;++own){
        Config base;
        base.v["discord.sapplicationid"]=std::string(own?kVicePresenceApplicationId:kGameApplicationId);
        base.v["images.slarge"]="logo_gta6_discord_1024";
        base.v["images.sjason"]="jason_portrait";
        base.v["images.slucia"]="lucia_portrait";
        base.v["images.smandy"]="mandy_portrait";
#ifdef VP_ARTWORK108
        base.v["images.scustomimageurl"]="https://cdn.example.com/custom.png?size=1024";
        base.prepare_image_url();
        if(!base.customImageValid)return 3;
#endif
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
#ifdef VP_ARTWORK108
            // Check both application identities, all styles/modes/privacy and extras.
            // The default selection's complete JSON is the expected custom fallback.
            if(!images){
                auto custom=p;custom.values[ShowImages]=ImageCustom;
                auto customCfg=custom.apply(base);
                auto art=activity(customCfg,s,123);
                if(!art.contains("assets")||art["assets"].size()!=1||art["assets"]["large_image"]!=std::string(base.custom_image_url())){std::cerr<<"custom URL mismatch "<<cases<<'\n';return 1;}
                art.erase("assets");
                if(art!=a||activity(customCfg,s,123,false)!=a){std::cerr<<"custom fallback differs "<<cases<<'\n';return 2;}
                auto missing=base;missing.v["images.scustomimageurl"]="file:///image.png";missing.prepare_image_url();
                if(activity(custom.apply(missing),s,123)!=a){std::cerr<<"invalid URL fallback differs "<<cases<<'\n';return 4;}
                ++customCases;
            }
#endif
            std::cout<<a.dump()<<'\n';++cases;
        }
    }
    std::cerr<<"PASS "<<cases<<" legacy serialized activity cases\n";
#ifdef VP_ARTWORK108
    std::cerr<<"PASS "<<customCases<<" custom URL, explicit rejection fallback and invalid URL cases\n";
#endif
}
