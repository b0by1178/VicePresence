#include "locations.hpp"
#include <iostream>
#include <limits>
#include <random>
using namespace vp;
static int checks=0,failed=0;
#define CHECK(...) do { ++checks; if(!(__VA_ARGS__)) { ++failed; std::cerr<<"FAIL "<<__LINE__<<": "<<#__VA_ARGS__<<"\n"; } } while(false)
static GeoMatch exhaustive(float x,float y) {
    GeoMatch best;
    if(!valid_position(x,y))return best;
    for(uint16_t i=0;i<sizeof(geo::anchors)/sizeof(geo::anchors[0]);++i) {
        const auto d2=geo_distance2(geo::anchors[i],x,y);
        if(d2<best.d2||(d2==best.d2&&i<best.anchor)){best.anchor=i;best.d2=d2;}
    }
    if(best.anchor==geo::noAnchor)return best;
    const auto& a=geo::anchors[best.anchor];
    best.label=geo_label_for(a,best.d2,x,y);
    best.reason=a.water?GeoReason::WaterCounty:best.d2>a.radius2||a.label==a.county?GeoReason::County:
        best.label!=a.label?GeoReason::LocalRepair:GeoReason::Anchor;
    if(best.d2>a.radius2&&!a.water&&geo::labels[a.county].kind==1){
        // Exhaustive valid-coverage scan, deliberately not using the fallback table.
        uint16_t alternative=geo::noAnchor;float distance=geo::maxDistance2;
        for(uint16_t i=0;i<sizeof(geo::anchors)/sizeof(geo::anchors[0]);++i){
            const auto& b=geo::anchors[i];
            if(b.water||b.county!=a.county||geo::labels[b.label].kind<3)continue;
            const float d=geo_distance2(b,x,y);
            if(d<=b.radius2&&(d<distance||(d==distance&&i<alternative))){alternative=i;distance=d;}
        }
        if(alternative!=geo::noAnchor){best.label=geo::anchors[alternative].label;best.reason=GeoReason::CoveredAlternative;}
    }
    return best;
}
static void compare(float x,float y) {
    const auto a=geo_nearest(x,y),b=exhaustive(x,y);
    CHECK(a.anchor==b.anchor&&a.label==b.label&&a.d2==b.d2&&a.reason==b.reason);
}
int main() {
    CHECK(sizeof(geo::labels)/sizeof(geo::labels[0])==101);
    for(const auto& a:geo::anchors) {
        compare(a.x,a.y);
        CHECK(geo_nearest(a.x,a.y).label==geo_label_for(a,0.f,a.x,a.y));
        if(a.water)CHECK(geo_nearest(a.x,a.y).reason==GeoReason::WaterCounty);
    }
    std::mt19937 rng(100);
    std::uniform_real_distribution<float> x(geo::minX,geo::minX+geo::width*geo::cellSize);
    std::uniform_real_distribution<float> y(geo::minY,geo::minY+geo::height*geo::cellSize);
    for(int i=0;i<20000;++i)compare(x(rng),y(rng));
    for(int iy=0;iy<geo::height;++iy)for(int ix=0;ix<geo::width;++ix) {
        compare(float(geo::minX+ix*geo::cellSize),float(geo::minY+iy*geo::cellSize));
    }
    LocationCache cache;bool hit=true,still=false;GeoTrace trace;
    CHECK(!*cache.resolve(0,0)&&!*cache.resolve(30000,30000));
    CHECK(!*cache.resolve(std::numeric_limits<float>::quiet_NaN(),100));
    CHECK(!*cache.resolve(100,std::numeric_limits<float>::infinity()));
    CHECK(std::string(cache.resolve(1706,483.1f,&hit))=="Ocean Beach"&&!hit);
    CHECK(std::string(cache.resolve(1707,483.1f,&hit,&still,&trace))=="Ocean Beach"&&still);
    cache.resolve(1720,483.1f,&hit,&still);CHECK(!still);
    cache.resolve(1706,483.1f);
    CHECK(std::string(cache.resolve(1706,483.1f,&hit,&still,&trace))=="Ocean Beach"&&hit&&still&&trace.path==GeoPath::Same);
    cache.resolve(0,0,&hit,&still,&trace);CHECK(!still&&!hit&&trace.path==GeoPath::Invalid);
    cache.resolve(30000,30000,&hit,&still,&trace);CHECK(!still&&trace.path==GeoPath::Outside);
    cache.clear();cache.resolve(1706,483.1f,&hit,&still,&trace);CHECK(!still&&trace.path==GeoPath::Grid&&trace.candidates>0);
    CHECK(std::string(cache.resolve(-562.7f,34.1f,&hit))=="Downtown"&&!hit);
    CHECK(!*cache.resolve(0,0)&&!cache.valid);
    CHECK(!*cache.resolve(30000,30000));
    CHECK(!*cache.resolve(30000,30000,&hit)&&hit);
    cache.clear();CHECK(!cache.valid);
    for(const auto& a:geo::anchors)if(a.safeRadius2>9) {
        cache.clear();cache.resolve(a.x,a.y);
        const float shift=std::sqrt(float(a.safeRadius2))*0.5f;
        const auto expected=exhaustive(a.x+shift,a.y);
        cache.resolve(a.x+shift,a.y,&hit);
        CHECK(hit&&cache.match.anchor==expected.anchor&&cache.match.label==expected.label);
    }
    // Regression: protect distinct named centres and keep local repairs bounded.
    auto spot=[&](float x,float y,const char* expected){
        cache.clear(); CHECK(std::string(cache.resolve(x,y))==expected);
        CHECK(std::string(cache.resolve(x,y,&hit))==expected&&hit);
        compare(x,y);
    };
    spot(-6329.9f,4107.5f,"Port Gellhorn");
    spot(-5646.7f,2575.1f,"Gellhorn");
    spot(-6164,3260,"Port Gellhorn");
    spot(-5831.9f,3777.1f,"Port Gellhorn");
    spot(-5769.0f,4203.2f,"Port Gellhorn");
    // Cross the previous approximate Port Gellhorn circle within the same
    // certified anchor disk; no stale corrected label from the cache.
    cache.clear();
    CHECK(std::string(cache.resolve(-5769.0f,4203.2f))=="Port Gellhorn");
    CHECK(std::string(cache.resolve(-5749.0f,4203.2f,&hit))=="Gellhorn"&&hit);
    CHECK(std::string(cache.resolve(-5769.0f,4203.2f,&hit))=="Port Gellhorn"&&hit);
    spot(-6844,1925,"Gellhorn Raceway");
    spot(-3804,6464,"Mount Kalaga");
    spot(-1233,-2554,"Peacock Estates");
    spot(1070,3064,"Flamingo Island");
    spot(-8192.6f,-399.1f,"Belpoint");
    spot(-9303.5f,2431.6f,"Sandbars");
    spot(-7347.5f,599.2f,"Capri Island");
    // Synthetic positions previously falling back to the county, despite
    // a same-county named land anchor covering them. No true boundaries implied.
    spot(-8901.5f,-5769.6f,"Riquezas Keys");CHECK(cache.match.reason==GeoReason::CoveredAlternative);
    spot(-3501.5f,-7369.6f,"Key Lento");CHECK(cache.match.reason==GeoReason::CoveredAlternative);
    spot(2698.5f,-969.6f,"Ocean Beach");CHECK(cache.match.reason==GeoReason::CoveredAlternative);
    // Synthetic neighbouring anchors, not surveyed real-world boundaries.
    cache.clear();
    CHECK(std::string(cache.resolve(-7492.84f,3287.52f))=="Wild Hog Point");
    CHECK(std::string(cache.resolve(-7487.56f,3284.68f))=="Wild Hog Point"&&cache.held);
    CHECK(cache.raw.anchor==216&&cache.match.anchor==50&&cache.match.reason==GeoReason::Stabilized);
    CHECK(std::string(cache.resolve(-7487.56f,3284.68f,&hit,&still,&trace))=="Wild Hog Airfield"&&hit&&!cache.held&&!still&&trace.path==GeoPath::Same);
    cache.clear();
    CHECK(std::string(cache.resolve(-7465.65f,3420.31f))=="Kelly County");
    CHECK(std::string(cache.resolve(-7469.35f,3415.59f))=="Kelly County"&&cache.held);
    CHECK(std::string(cache.resolve(-7469.35f,3415.59f))=="Wild Hog Point"&&!cache.held);
    CHECK(std::string(cache.resolve(-7465.65f,3420.31f))=="Kelly County"&&!cache.held); // never retain land over water
    cache.clear();cache.resolve(-7492.84f,3287.52f);
    const auto& exact=geo::anchors[216];
    CHECK(std::string(cache.resolve(exact.x,exact.y))=="Wild Hog Airfield"&&!cache.held);
    CHECK(location_label("Ocean Beach",3)=="Vice Beach · Ocean Beach");
    CHECK(location_label("Downtown",3)=="Vice City · Downtown");
    CHECK(location_label("Port Vice City",3)=="Vice City · Port Vice City");
    CHECK(location_label("Key Lento",3)=="Key Lento");
    CHECK(location_label("Belpoint",3)=="Belpoint");
    CHECK(location_label("Port Gellhorn",3)=="Port Gellhorn");
    CHECK(location_label("Leonida",3)=="Leonida");
    CHECK(location_label("",3).empty());
    CHECK(location_label("Port Vice City",2)=="Leonida · Vice-Dale County · Vice City · Port Vice City");
    CHECK(location_label("Belpoint",2)=="Leonida · Belpoint");
    CHECK(location_label("Sandbars",2)=="Leonida · Sandbars");
    CHECK(location_label("Capri Island",2)=="Leonida · Capri Island");
    CHECK(location_label("Gellhorn Raceway",1)=="Gellhorn");
    CHECK(location_label("Mount Kalaga",1)=="Kalaga");
    CHECK(location_label("Ocean Beach",1)=="Vice Beach");
    CHECK(location_label("Ocean Beach",2)=="Leonida · Vice-Dale County · Vice Beach · Ocean Beach");
    CHECK(location_label("Leonida",2)=="Leonida");
    CHECK(location_label("Mariana County",2)=="Leonida · Mariana County");
    CHECK(location_label("",2).empty());
    std::cout<<(failed?"FAIL ":"PASS ")<<checks-failed<<"/"<<checks<<" geo checks\n";
    return failed?1:0;
}
