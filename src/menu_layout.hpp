#pragma once
#include <algorithm>
#include <cmath>

namespace vp {
// Pure geometry: convert a single reference-pixel scale to normalized
// overlay coordinates for each axis. Never scale X and Y independently.
struct MenuLayout {
    int width=1920,height=1080,option=0;
    float scale=1.f;
    static bool valid(int w,int h) noexcept {return w>=320&&h>=200&&w<=32768&&h<=32768;}
    bool update(int w,int h,int size) noexcept {
        if(!valid(w,h)){w=width;h=height;}
        size=std::clamp(size,0,4);
        const bool changed=w!=width||h!=height||size!=option;
        width=w;height=h;option=size;
        constexpr float factors[]={1.f,.8f,1.f,1.2f,1.4f};
        // Include the original origin, full panel, drop shadow and safe margin.
        scale=std::min({std::min(w/1920.f,h/1080.f)*factors[size],
                        w/574.f,h/811.f});
        return changed;
    }
    float dx(float pixels)const noexcept{return pixels*scale/width;}
    float dy(float pixels)const noexcept{return pixels*scale/height;}
    float x(float v)const noexcept{return dx(70+v);}
    float y(float v)const noexcept{return dy(106+v);}
};
}
