#pragma once
#include "core.hpp"
namespace vp {
// Worker only. The ViceHook 0.35+ addon-vehicle catalogue is already in
// memory and does not launch vicerpf. Never request the full vehicle catalogue.
inline constexpr int addonCatalogLimit=64*1024;
inline void addon_name(std::string_view json,uint64_t model,char (&out)[48]) {
    out[0]=0;
    if(!model||json.empty()||json.size()>addonCatalogLimit)return;
    const auto root=Json::parse(json.begin(),json.end(),nullptr,false);
    if(!root.is_array())return;
    char key[17]{};
    std::snprintf(key,sizeof key,"%016llx",static_cast<unsigned long long>(model));
    for(const auto& item:root) {
        if(!item.is_object())continue;
        const auto id=item.find("key"), name=item.find("name");
        if(id==item.end()||name==item.end()||!id->is_string()||!name->is_string())continue;
        const auto& text=id->get_ref<const std::string&>();
        if(text!=key)continue; // SDK specifies lowercase name64 hexadecimal keys.
        sanitize_vehicle_name(name->get_ref<const std::string&>(),out);
        return;
    }
}
}
