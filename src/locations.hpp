#pragma once
#include <cmath>
#include <algorithm>
#include <cstring>
#include <cstdint>
#include <cstddef>
#include <string>
#include "location_index.hpp"

namespace vp {
// No allocations, file I/O, plugin calls, or game-memory reads in this resolver.
// The generated cell list contains every anchor that could be nearest in that cell.
inline bool valid_position(float x,float y) {
    return std::isfinite(x)&&std::isfinite(y)&&std::abs(x)<=30000.f&&std::abs(y)<=30000.f&&(x!=0.f||y!=0.f);
}
inline float geo_distance2(const geo::Anchor& a,float x,float y) {
    const float dx=x-a.x,dy=y-a.y;
    return dx*dx+dy*dy;
}
inline uint8_t geo_correction(uint8_t id,float x,float y) {
    const auto& c=geo::corrections[id];
    const float dx=x-c.x,dy=y-c.y;
    return dx*dx+dy*dy<=static_cast<float>(c.radius2)?c.label:0;
}
inline uint8_t geo_label_for(const geo::Anchor& a,float d2,float x,float y) {
    if(d2>static_cast<float>(a.radius2))return a.county;
    // Only a few unnamed land anchors may intersect a reviewed legacy circle.
    // The IDs occupy existing padding; no global scan or extra native query.
    if(a.correction) {
        const auto label=geo_correction(a.correction,x,y);
        if(label)return label;
    }
    return a.label;
}
enum class GeoReason : uint8_t { Unknown, Anchor, LocalRepair, County, WaterCounty, CoveredAlternative, Stabilized };
inline const char* geo_reason_name(GeoReason reason) {
    switch(reason) {
        case GeoReason::Anchor:return "anchor";
        case GeoReason::LocalRepair:return "local_repair";
        case GeoReason::County:return "county";
        case GeoReason::WaterCounty:return "water_county";
        case GeoReason::CoveredAlternative:return "covered_alternative";
        case GeoReason::Stabilized:return "stabilized";
        default:return "unknown";
    }
}
struct GeoMatch {
    uint16_t anchor=geo::noAnchor; // real nearest anchor, even when label is recovered
    uint8_t label=0;
    GeoReason reason=GeoReason::Unknown; // formerly padding
    float d2=geo::maxDistance2;
};
static_assert(sizeof(GeoMatch)==8,"Unexpected geographic match layout");

// Same exact nearest-centre search as before. Only an uncovered land result
// can use the precomputed, bounded same-county alternatives. Waters and
// unknown county assignments deliberately keep the broad fallback.
enum class GeoPath : uint8_t { Invalid, Same, Certified, Grid, Outside, Count };
struct GeoTrace {
    GeoPath path=GeoPath::Invalid;
    uint16_t candidates=0, alternatives=0;
};
inline GeoMatch geo_resolve_match(uint16_t index,float d2,float x,float y,GeoTrace* trace=nullptr) {
    const auto& a=geo::anchors[index];
    if(d2<=static_cast<float>(a.radius2)) {
        const uint8_t label=geo_label_for(a,d2,x,y);
        const auto reason=a.water?GeoReason::WaterCounty:
            label!=a.label?GeoReason::LocalRepair:
            label==a.county?GeoReason::County:GeoReason::Anchor;
        return {index,label,reason,d2};
    }
    if(a.water)return {index,a.county,GeoReason::WaterCounty,d2};
    uint16_t best=geo::noAnchor;
    float bestDistance=geo::maxDistance2;
    if(trace)trace->alternatives=uint16_t(geo::fallbackOffsets[index+1]-geo::fallbackOffsets[index]);
    for(uint16_t j=geo::fallbackOffsets[index],end=geo::fallbackOffsets[index+1];j<end;++j) {
        const uint16_t candidate=geo::fallbackCandidates[j];
        const auto& b=geo::anchors[candidate];
        const float distance=geo_distance2(b,x,y);
        if(distance<=static_cast<float>(b.radius2)&&(distance<bestDistance||(distance==bestDistance&&candidate<best))) {
            best=candidate;bestDistance=distance;
        }
    }
    if(best!=geo::noAnchor)return {index,geo::anchors[best].label,GeoReason::CoveredAlternative,d2}; // repairs remain restricted to the true nearest anchor
    return {index,a.county,GeoReason::County,d2};
}
inline int geo_cell_valid(float x,float y) noexcept {
    if(x<geo::minX || y<geo::minY ||
       x>=geo::minX+geo::width*geo::cellSize || y>=geo::minY+geo::height*geo::cellSize)return -1;
    const int cx=static_cast<int>((x-geo::minX)/geo::cellSize);
    const int cy=static_cast<int>((y-geo::minY)/geo::cellSize);
    return cx<geo::width&&cy<geo::height?cy*geo::width+cx:-1;
}
inline GeoMatch geo_nearest_valid(float x,float y,GeoTrace* trace=nullptr) {
    GeoMatch best;
    const int cell=geo_cell_valid(x,y);
    if(cell<0){if(trace)trace->path=GeoPath::Outside;return best;}
    if(trace){trace->path=GeoPath::Grid;trace->candidates=uint16_t(geo::offsets[cell+1]-geo::offsets[cell]);}
    for(uint16_t j=geo::offsets[cell],end=geo::offsets[cell+1];j<end;++j) {
        const uint16_t i=geo::candidates[j];
        const float d2=geo_distance2(geo::anchors[i],x,y);
        if(d2<best.d2||(d2==best.d2&&i<best.anchor)) {
            best.anchor=i;best.d2=d2;
        }
    }
    if(best.anchor!=geo::noAnchor)return geo_resolve_match(best.anchor,best.d2,x,y,trace);
    return best;
}
inline GeoMatch geo_nearest(float x,float y) {
    return valid_position(x,y)?geo_nearest_valid(x,y):GeoMatch{};
}
struct LocationCache {
    bool valid=false, held=false;
    float x=0,y=0;
    GeoMatch raw{}, match{}; // exact resolver result vs one-sample display hold
    void clear(){*this={};}
    // A single ambiguous reading may keep the previous label. Never cache the
    // held anchor as the nearest one. Movement, confirmed centres and crossings
    // between cities/counties bypass the hold.
    bool can_hold(const GeoMatch& next,float nx,float ny,float movement2,float& heldDistance) const {
        if(!valid||held||match.label==next.label||match.anchor==geo::noAnchor||
           next.anchor==geo::noAnchor||next.reason!=GeoReason::Anchor||next.d2<=0.f)return false;
        if(movement2>3600.f)return false; // at most 60 coordinate units between readings
        const auto& previous=geo::anchors[match.anchor];
        const auto& candidate=geo::anchors[next.anchor];
        if(previous.county!=candidate.county||!candidate.county||candidate.water||
           next.label!=candidate.label)return false;
        // Land-to-land: same locality (including a district and its parent).
        // Water-to-land: retain only the broad county briefly; never hold a land
        // name when the raw result becomes water, uncovered, repaired or unknown.
        const bool sameLocality=match.reason==GeoReason::Anchor&&!previous.water&&match.label==previous.label&&
            geo::labels[match.label].city==geo::labels[next.label].city&&
            geo::labels[match.label].county==geo::labels[next.label].county;
        const bool broadWater=match.reason==GeoReason::WaterCounty&&previous.water&&match.label==previous.county;
        if(!sameLocality&&!broadWater)return false;
        const float d2=heldDistance=geo_distance2(previous,nx,ny);
        return d2<=geo::maxDistance2&&d2<=static_cast<float>(previous.radius2)&&
            geo_label_for(previous,d2,nx,ny)==match.label&&d2<=next.d2*1.20f+625.f;
    }
    const char* resolve(float nx,float ny,bool* hit=nullptr,bool* still=nullptr,GeoTrace* trace=nullptr) {
        if(hit)*hit=false;
        if(still)*still=false;
        if(trace)*trace={};
        if(!valid_position(nx,ny)){clear();return geo::labels[0].name;}
        if(valid&&nx==x&&ny==y) {
            if(hit)*hit=true;
            if(still)*still=!held;
            if(trace)trace->path=GeoPath::Same;
            // A second identical reading confirms the raw label, not the held one.
            if(held){match=raw;held=false;}
            return geo::labels[match.label].name;
        }
        const float dx=nx-x,dy=ny-y,movement2=dx*dx+dy*dy;
        if(still)*still=valid&&!held&&movement2<=100.f;
        GeoMatch next{};
        bool certified=false;
        if(valid&&raw.anchor!=geo::noAnchor) {
            const auto& a=geo::anchors[raw.anchor];
            const float d2=geo_distance2(a,nx,ny);
            if(a.safeRadius2&&d2<=static_cast<float>(a.safeRadius2)) {
                if(trace){trace->path=GeoPath::Certified;trace->candidates=1;}
                next=geo_resolve_match(raw.anchor,d2,nx,ny,trace);certified=true;
                if(hit)*hit=true;
            }
        }
        if(!certified)next=geo_nearest_valid(nx,ny,trace);
        float heldDistance=0;
        const bool keep=can_hold(next,nx,ny,movement2,heldDistance);
        raw=next;
        if(keep){
            match.reason=GeoReason::Stabilized;
            match.d2=heldDistance;
            if(still)*still=false;
        }else match=next;
        held=keep;valid=true;x=nx;y=ny;
        return geo::labels[match.label].name;
    }
};
inline void unpack_location(uint64_t slot,float& x,float& y) {
    float xy[2];std::memcpy(xy,&slot,sizeof(slot));x=xy[0];y=xy[1];
}
// Formatting happens on the Discord worker or a menu preview refresh, not the sampling path.
// The sorted static label table also supplies parents; there is no second map to maintain.
inline const geo::Label* find_geo_label(const char* zone) {
    size_t lo=1,hi=sizeof(geo::labels)/sizeof(geo::labels[0]);
    while(lo<hi) {
        const size_t mid=lo+(hi-lo)/2;
        const int cmp=std::strcmp(zone,geo::labels[mid].name);
        if(cmp==0)return &geo::labels[mid];
        if(cmp<0)hi=mid;else lo=mid+1;
    }
    return nullptr;
}
inline std::string location_label(const char* zone,int level) {
    if(!zone||!*zone)return {};
    if(level==0)return zone;
    const auto* p=find_geo_label(zone);
    if(!p)return zone;
    const char* city=geo::labels[p->city].name;
    if(level==1)return city;
    if(level==3)return std::strcmp(city,zone)==0?std::string(zone):std::string(city)+" · "+zone;
    if(level==2) {
        const char* county=geo::labels[p->county].name;
        std::string out="Leonida";
        if(std::strcmp(county,"Leonida")!=0){out+=" · ";out+=county;}
        if(std::strcmp(city,county)!=0){out+=" · ";out+=city;}
        if(std::strcmp(zone,city)!=0){out+=" · ";out+=zone;}
        return out;
    }
    return zone;
}
}
