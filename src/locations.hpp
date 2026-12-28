#pragma once
#include <cmath>
#include <cstring>
#include <cstdint>
#include <string>
namespace vp {
// Approximate landmarks, not official boundaries. Area labels: six.mics.dev/map?tab=official.
// Radii and additional Key Lento coverage are local estimates. No network lookup.
struct Place {const char* name; float x,y,r;};
inline constexpr Place places[]={
    {"Key Lento",-2493,-6146,630},{"Key Lento",-2239,-5832,460},
    {"Ocean Beach",1784,494,430},{"Downtown",-508,21,470},
    {"Starfish Island",778,468,260},{"Vice Beach",1272,1182,460},
    {"Washington Beach",1756,1996,390},{"Leaf Links",640,2508,320},
    {"Port Gellhorn",-6564,3960,840},{"Ambrosia",-2835,3969,640},
    {"Grassrivers",-4506,-2527,950},{"Mount Kalaga",-3804,6464,860},
    {"Vice City",-979,564,520},{"Gloriana Key",846,-1554,300},
    {"Maroon Key",-4408,-6794,320},{"Permit Keys",-5807,-6232,365},
    {"Gellhorn Raceway",-6844,1925,325},{"Peacock Estates",-1233,-2554,340},
    {"Decor District",-160,2205,280},{"Southside",-1838,-2135,355},
    {"Flamingo Island",1070,3064,270},{"Bayside",-292,1425,340},
    {"Tequesta",-914,-1090,375},{"VCIA",-2633,-672,600}
};
// Preserve the existing locally estimated landmark coordinates. Group only established city districts.
inline const char* city_of(const char* zone){
    if(!zone)return "";
    for(auto name:{"Ocean Beach","Downtown","Starfish Island","Vice Beach","Washington Beach","Leaf Links","Decor District","Bayside","Tequesta","VCIA","Vice City"})
        if(std::strcmp(zone,name)==0)return "Vice City";
    if(std::strcmp(zone,"Port Gellhorn")==0||std::strcmp(zone,"Gellhorn Raceway")==0)return "Port Gellhorn";
    return zone;
}
inline std::string location_label(const char* zone,int level){
    if(!zone||!*zone)return {};
    const char* city=city_of(zone);
    if(level==1)return city;
    if(level==2){
        // Leonida is the region. Avoid repeating a city that is itself the area.
        std::string out="Leonida · ";out+=city;
        if(std::strcmp(city,zone)!=0){out+=" · ";out+=zone;}
        return out;
    }
    return zone;
}
inline const char* locate(float x,float y,const char* previous=nullptr){
    if(!std::isfinite(x)||!std::isfinite(y)||std::abs(x)>30000||std::abs(y)>30000||(x==0&&y==0))return "";
    float best=1e12f;const char* match="";
    for(auto& p:places){
        float dx=x-p.x,dy=y-p.y,d=dx*dx+dy*dy;
        // A small exit margin for the previous area; retain nearest-point selection on overlap.
        const bool same=previous&&std::strcmp(previous,p.name)==0;
        const float radius=p.r*(same?1.08f:1.f);
        const float score=d*(same?0.85f:1.f);
        if(d<radius*radius&&score<best){match=p.name;best=score;}
    }
    return match;
}
inline const char* locationSlot(uint64_t slot,const char* previous=nullptr){
    float xy[2];std::memcpy(xy,&slot,sizeof(slot));return locate(xy[0],xy[1],previous);
}
}
