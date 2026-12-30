#pragma once
#include "Xbox360Map.hpp"
namespace jet2::xbox360::disc {
inline bool object_dat_plan(const void* data,std::size_t size,bool car,MapPlan& out){
    constexpr MapKind kinds[]={MapKind::Texture,MapKind::Texture,MapKind::Model,MapKind::Model};
    return map_plan_typed(data,size,kinds,car?4:3,out);
}
} // namespace jet2::xbox360::disc
