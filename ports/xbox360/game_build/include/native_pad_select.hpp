#pragma once
#include <cstdint>
// Il pad logico 4 significa "controller attivo", non quinta porta XAM.
// Il linker originale collocava g_activeControllerInput dopo g_inputs;
// il port non può dipendere dalla loro contiguità o indicizzare fuori array.
namespace jet2::xbox360 {
template<class U>
inline int MapPlayerPad(const U (&map)[8],int controller){
    if(controller<0||controller>=8)return -1;
    const auto pad=map[controller];
    return static_cast<std::uintmax_t>(pad)<=4?static_cast<int>(pad):-1;
}
template<class Input>
inline const Input* SelectLogicalPad(const Input (&physical)[4],const Input& active,int logical){
    if(logical<0||logical>4)return nullptr;
    return logical==4?&active:&physical[logical];
}
template<class Input,class U>
inline const Input* SelectPlayerPad(const Input (&physical)[4],const Input& active,const U (&map)[8],int controller){
    return SelectLogicalPad(physical,active,MapPlayerPad(map,controller));
}
template<class Input,class U>
inline Input SnapshotActivePad(const Input (&physical)[4],U active){
    return static_cast<std::uintmax_t>(active)<4?physical[active]:Input{};
}
template<class U>
inline int ResolvePhysicalPort(U logical,U active){
    if(logical==4)logical=active;
    return static_cast<std::uintmax_t>(logical)<4?static_cast<int>(logical):-1;
}
template<class U>
inline int SelectRumblePort(U logical,U active){return ResolvePhysicalPort(logical,active);}
}
