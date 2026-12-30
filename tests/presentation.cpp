// Host-independent regression cases queued for a later authorized build.
#include "settings.hpp"
#include "menu_layout.hpp"
#include <iostream>
using namespace vp;
int main(){
    int checks=0,fail=0;
#define CHECK(...) do{++checks;if(!(__VA_ARGS__)){++fail;std::cerr<<"FAIL "<<__LINE__<<": "<<#__VA_ARGS__<<"\n";}}while(0)
    auto p=Preferences::load(Config{});
    CHECK(p.values[Distribution]==2&&p.values[MenuScale]==0);
    auto other=p;other.values[MenuScale]=4;CHECK(other!=p&&other.same_activity(p));
    other.values[Distribution]=0;CHECK(!other.same_activity(p));
    for(int d=0;d<3;++d)for(int size=0;size<5;++size){
        other=p;other.values[Distribution]=d;other.values[MenuScale]=size;
        std::istringstream ini(other.serialize());CHECK(Preferences::load(Config{},parse_ini(ini))==other);
    }
    std::istringstream invalid("[Custom]\niDistribution=9\n[General]\niMenuScale=-3\n");
    auto bad=Preferences::load(Config{},parse_ini(invalid));CHECK(bad.values[Distribution]==2&&bad.values[MenuScale]==0);
    Editor ed;ed.begin(p);ed.page=4;
    while(ed.id()!=RDistribution)ed.move(1);
    ed.change(1);CHECK(ed.draft.values[Distribution]==0&&!ed.confirmExtra);
    ed.change(-1);CHECK(ed.draft.values[Distribution]==2&&!ed.confirmExtra);
    ed.page=1;ed.row=0;while(ed.id()!=RMenuScale)ed.move(1);
    ed.change(-1);CHECK(ed.draft.values[MenuScale]==4&&!ed.confirmExtra);
    ed.change(1);CHECK(ed.draft.values[MenuScale]==0);
    Snapshot s;s.mode=Mode::Playing;s.character=Character::Lucia;s.zone="Port Gellhorn";
    s.weather=1;s.hourMinute=14*60+35;s.motion=Motion::Running;s.weapon=1;
    // No extras enabled: all three layouts leave the four styles identical.
    // Locale choice and dynamic wording remain independent of distribution.
    for(int l=0;l<LanguageCount;++l)for(int style=0;style<4;++style)for(int motion=0;motion<2;++motion){
        p.values[Lang]=l;p.values[TextStyle]=style;p.values[ExtraActivity]=motion;
        p.values[Distribution]=0;auto base=activity_text(p.apply(Config{}),s);
        for(int d=0;d<3;++d){
            p.values[Distribution]=d;
            auto out=activity_text(p.apply(Config{}),s);
            CHECK(out.details==base.details&&out.state==base.state&&out.largeExtra.empty()&&out.smallExtra.empty());
        }
    }
    p=Preferences::load(Config{});
    p.values[EnvironmentAll]=p.values[ExtraClock]=p.values[ExtraWeather]=p.values[MinimalIcons]=p.values[ExtraWeapon]=1;
    for(int style=0;style<4;++style)for(int d=0;d<3;++d){
        p.values[TextStyle]=style;p.values[Distribution]=d;
        auto cfg=p.apply(Config{});auto out=activity_text(cfg,s);
        CHECK(out.details.find("Port Gellhorn · ☀︎ Despejado · 14:35")!=std::string::npos);
        CHECK(out.state.find("Arma equipada")!=std::string::npos);
        CHECK(out.state.find("14:35")==std::string::npos);
    }
    p.values[ExtraMission]=1;p.values[TextStyle]=0;s.mission=1;s.wanted=3;
    s.missionTitle="A unique mission title";
    for(int d=0;d<3;++d){
        p.values[Distribution]=d;auto cfg=p.apply(Config{});auto out=activity_text(cfg,s);
        CHECK(out.state.find("★★★☆☆☆")!=std::string::npos);
        CHECK(out.state.find(s.missionTitle)!=std::string::npos);
        s.discreet=true;CHECK(activity(cfg,s,10).dump().find(s.missionTitle)==std::string::npos);s.discreet=false;
    }
    std::string block="Jobless";CHECK(!presence_has(block,"Job"));CHECK(presence_append(block,"Job",128));
    CHECK(presence_has(block,"Job"));const auto unchanged=block;CHECK(presence_append(block,"Job",128)&&block==unchanged);
    CHECK(!presence_append(block,std::string(129,'x'),128)&&block==unchanged);
    CHECK(fit_presence(std::string(120,'x')+" · "+std::string(24,'y'))==std::string(120,'x'));
    std::string cjk;for(int i=0;i<60;++i)cjk+="界";
    const auto clipped=fit_presence(cjk);CHECK(clipped.size()<=128&&clipped.size()%3==0&&clipped.substr(clipped.size()-3)=="…");
    // Saturated original state: priority wanted is retained, optional data
    // fills spare fields without cutting optional tokens or leaking privacy.
    p.values[ShowMoney]=1;s.money=999999;p.values[ExtraMission]=1;
    auto longCfg=p.apply(Config{});
    longCfg.v["text.sstatewanted"]=std::string(125,'x')+" · {wanted}";
    auto a=activity(longCfg,s,10);
    CHECK(a.at("state").get<std::string>().find("★★★☆☆☆")!=std::string::npos);
    CHECK(a.at("state").get<std::string>().size()<=128&&a.at("details").get<std::string>().size()<=128);
    p.values[ShowImages]=0;longCfg=p.apply(Config{});CHECK(!activity(longCfg,s,10).contains("assets"));
    // Game identity sends only the verified preceding logo URL, never foreign keys or hover text.
    // The same two text fields, visibility settings and timer remain functional.
    {
        Config native,custom;
        native.v["discord.sapplicationid"]=std::string(kGameApplicationId);
        native.v["images.slarge"]="custom_logo";
        native.v["images.slucia"]="custom_portrait";
        custom=native;custom.v["discord.sapplicationid"]=std::string(kVicePresenceApplicationId);
        auto opt=Preferences::load(native);
        CHECK(native.valid_id()&&native.game_identity()&&!native.custom_assets());
        CHECK(custom.valid_id()&&!custom.game_identity()&&custom.custom_assets());
        Snapshot game;game.mode=Mode::Playing;game.character=Character::Lucia;game.zone="Port Gellhorn";
        for(int l=0;l<LanguageCount;++l)for(int style=0;style<4;++style)for(int dist=0;dist<3;++dist){
            opt.values[Lang]=l;opt.values[TextStyle]=style;opt.values[Distribution]=dist;
            auto ncfg=opt.apply(native),pcfg=opt.apply(custom);
            const auto n=activity(ncfg,game,42),c=activity(pcfg,game,42);
            CHECK(n.contains("assets")&&n.at("assets").size()==1&&n.at("assets").at("large_image")==kPreviousGameLogoUrl&&c.contains("assets"));
            CHECK(n.contains("timestamps")&&n.at("timestamps")==c.at("timestamps"));
            auto without=c;without.erase("assets");
            auto withoutLogo=n;withoutLogo.erase("assets");CHECK(withoutLogo==without);
            CHECK(activity(ncfg,game,42,false)==withoutLogo);
            auto off=ncfg;off.v["images.iimagemode"]="1";CHECK(activity(off,game,42)==withoutLogo);
            CHECK(!activity(ncfg,game,42,false).contains("assets"));
        }
        opt=Preferences::load(native);
        opt.values[ExtraMission]=opt.values[ExtraWeather]=opt.values[ExtraClock]=opt.values[EnvironmentAll]=1;
        opt.values[ExtraSpeed]=opt.values[ExtraDrive]=opt.values[ExtraType]=opt.values[ExtraWeapon]=1;
        opt.values[ShowMoney]=1;opt.values[Distribution]=1;
        game.mission=1;game.missionTitle="Confirmed mission";game.wanted=3;game.driving=true;
        game.speedKmh=90;game.driveMinutes=8;game.vehicleType=1;game.money=1200;game.weapon=1;
        game.weather=2;game.hourMinute=14*60+35;
        auto ncfg=opt.apply(native);auto out=activity_text(ncfg,game);
        CHECK(out.largeExtra.empty()&&out.smallExtra.empty());
        auto n=activity(ncfg,game,42);
        CHECK(n.at("assets").size()==1&&n.at("assets").at("large_image")==kPreviousGameLogoUrl&&n.at("state").get<std::string>().find("★★★☆☆☆")!=std::string::npos);
        CHECK(n.dump().find("Confirmed mission")!=std::string::npos);
        CHECK(n.at("details").get<std::string>().size()<=128&&n.at("state").get<std::string>().size()<=128);
        // Show a real duration only, and keep vehicle extras in the main text.
        game.wanted=0;game.mission=0;game.missionTitle=nullptr;game.driveMinutes=0;
        std::strcpy(game.vehicle,"Vapid Lowline");
        opt.values[Lang]=1;
        opt.values[SpeedUnit]=0;
        n=activity(opt.apply(native),game,42);
        CHECK(n.dump().find("0 min driving")==std::string::npos);
        game.driveMinutes=8;
        n=activity(opt.apply(native),game,42);
        CHECK(n.dump().find("8 min driving")!=std::string::npos);
        CHECK(n.dump().find("90 km/h")!=std::string::npos);
        CHECK(n.at("assets").size()==1&&n.at("assets").at("large_image")==kPreviousGameLogoUrl);
        CHECK(!n.at("assets").contains("large_url")&&!n.at("assets").contains("large_text"));
        CHECK(n.at("assets").at("large_image")==activity(opt.apply(native),Snapshot{},42).at("assets").at("large_image"));
        // Restore a confirmed mission for the privacy regression.
        game.mission=1;game.missionTitle="Confirmed mission";
        opt.values[Privacy]=1;n=activity(opt.apply(native),game,42);
        CHECK(n.at("assets").size()==1&&n.at("assets").at("large_image")==kPreviousGameLogoUrl&&!n.contains("state")&&!n.contains("timestamps"));
        CHECK(!activity(opt.apply(native),game,42,false).contains("assets"));
        CHECK(n.dump().find("Confirmed mission")==std::string::npos);
        opt.values[Privacy]=0;opt.values[ShowImages]=0;
        CHECK(!activity(opt.apply(custom),game,42).contains("assets"));
        CHECK(!activity(opt.apply(native),game,42).contains("assets"));
        // Image mode survives the new preference round-trip.
        std::istringstream saved(opt.serialize());
        auto back=Preferences::load(native,parse_ini(saved));CHECK(!back.values[ShowImages]&&back.same_activity(opt));
    }
    // New URL setting: bounds, saved modes, legacy migration and both app identities.
    {
        std::istringstream stream("[Discord]\nsApplicationId=1445160676522856458\n[Images]\niImageMode=0\nsCustomImageURL=https://cdn.example.com/logo.png?size=1024\n");
        auto base=parse_ini(stream);CHECK(base.customImageValid&&base.image_mode()==ImageOriginal);
        CHECK(valid_custom_image_url("https://cdn.example.com/logo.png"));
        CHECK(valid_custom_image_url("https://cdn.example.com/"+std::string(256-std::string_view("https://cdn.example.com/").size(),'a')));
        CHECK(!valid_custom_image_url("https://cdn.example.com/"+std::string(257-std::string_view("https://cdn.example.com/").size(),'a')));
        for(const char* bad:{"","http://cdn.example.com/a.png","file:///a.png","https://localhost/a.png","https://127.0.0.1/a.png","https://host.local/a.png","https://host.LOCAL/a.png","https://user@cdn.example.com/a.png","https://cdn.example.com:8080/a.png","https://cdn.example.com","https://cdn.example.com/a b.png","https://cdn.example.com/a#b","https://cdn.example.com./a.png","https://a..example.com/a.png","https://-a.example.com/a.png","https://cdn.example.com/\\a.png"})CHECK(!valid_custom_image_url(bad));
        std::istringstream oldOff("[Show]\nbImages=0\n");auto old=Preferences::load(base,parse_ini(oldOff));CHECK(old.values[ShowImages]==ImageDefault);
        std::istringstream oldOn("[Show]\nbImages=1\n");CHECK(Preferences::load(base,parse_ini(oldOn)).values[ShowImages]==ImageOriginal);
        std::istringstream both("[Show]\nbImages=0\n[Images]\niImageMode=2\n");auto opt=Preferences::load(base,parse_ini(both));CHECK(opt.values[ShowImages]==ImageCustom);
        std::istringstream saved(opt.serialize());CHECK(Preferences::load(base,parse_ini(saved))==opt&&opt.serialize().find("scustomimageurl")==std::string::npos);
        CHECK(!opt.same_activity(old));
        Snapshot game;game.mode=Mode::Playing;game.character=Character::Jason;game.zone="Key Lento";
        for(auto id:{kGameApplicationId,kVicePresenceApplicationId}){
            base.v["discord.sapplicationid"]=std::string(id);
            for(int priv=0;priv<2;++priv){
                opt.values[Privacy]=priv;auto cfg=opt.apply(base);auto a=activity(cfg,game,42);
                CHECK(!cfg.custom_assets()&&a.at("assets").size()==1&&a.at("assets").at("large_image")==std::string(cfg.custom_image_url()));
                a.erase("assets");CHECK(activity(cfg,game,42,false)==a);
                CHECK(!priv||(!a.contains("state")&&!a.contains("timestamps")));
            }
        }
        std::istringstream invalidUrl("[Images]\niImageMode=2\nsCustomImageURL=file:///image.png\n");auto invalid=parse_ini(invalidUrl);
        CHECK(!invalid.customImageValid&&!activity(Preferences::load(invalid).apply(invalid),game,42).contains("assets"));
        Editor editor;editor.begin(opt);editor.page=5;while(editor.id()!=RWeatherProvider)editor.move(1);
        auto before=editor.draft;editor.change(1);CHECK(editor.draft==before&&rowSetting[RWeatherProvider]==-1);
        editor.weatherProvider=false;CHECK(!editor.available(RExtraWeather));editor.draft.values[ExtraWeather]=1;CHECK(editor.available(RExtraWeather));
    }
    // Pure geometry in all common resolutions; the same pixel scale applies
    // to the banner, panel, text and margins.
    constexpr int sizes[][2]={{1280,720},{1920,1080},{2560,1440},{3840,2160},{2560,1080},{3440,1440},{5120,1440},{1024,768},{900,600},{320,200}};
    for(auto& wh:sizes)for(int n=0;n<5;++n){
        MenuLayout m;m.update(wh[0],wh[1],n);
        CHECK(std::abs(m.dx(478)*wh[0]/478-m.dy(104)*wh[1]/104)<.0001f);
        CHECK(m.x(484)<1.f&&m.y(685)<1.f&&m.scale>0);
        CHECK(!m.update(wh[0],wh[1],n));
    }
    MenuLayout m;m.update(3440,1440,0);const auto old=m;
    CHECK(!m.update(0,0,0)&&m.width==old.width&&m.height==old.height);
    CHECK(m.update(3440,1440,1)&&m.scale<old.scale);
    std::cout<<"Presentation and geometry: "<<checks-fail<<"/"<<checks<<"\n";
    return fail?1:0;
}
