#pragma once
#include "Xbox360Map.hpp"

namespace jet2::xbox360::disc {
inline bool garage_plan(const void* data,std::size_t size,bool bin,MapPlan& plan){
    return map_plan(data,size,bin,plan,true,true);
}
// Garage0: RoboyMenuRecord[39]. Garage1: MenuCell[24], vettori celle,
// player e 28 indicatori stat; sette float per ID cella.
inline bool garage_table_valid(std::uint32_t id,std::size_t index,const void* data,std::size_t size){
    if(!size||size>64*1024*1024)return false;
    View v(data,size);if(!v.fits(0,size))return false;
    if(id==0){
        if(index||size%16||size<39*16)return false;
        for(std::size_t i=0;i<39;++i){
            std::int32_t stage=0,page=0;
            if(!v.integer(i*16+4,Order::Little,stage)||!v.integer(i*16+12,Order::Little,page)||stage<0||stage>=14||page< -1||page>=17)return false;
        }
    }else if(id==1){
        switch(index){
        case 0:
            if(size%40||size<24*40)return false;
            for(std::size_t i=0;i<24;++i){
                std::uint32_t cell=0,charId=0;
                if(!v.le32(i*40,cell)||!v.le32(i*40+4,charId)||cell>=24||charId>=24)return false;
                for(std::size_t j=0;j<4;++j){
                    std::uint32_t neighbour=0;
                    if(!v.le32(i*40+16+j*4,neighbour)||neighbour>=24)return false;
                }
            }
            break;
        case 1:if(size%12||size<24*12)return false;break;
        case 2:if(size%12||size<8*12)return false;break;
        case 3:if(size%12||size<28*12)return false;break;
        case 4:if(size%4||size<24*7*4)return false;break;
        default:return false;
        }
    }else return false;
    return true;
}
inline bool garage_tables_valid(std::uint32_t id,const std::vector<MapSpan>& records){
    auto required=id==0?1u:(id==1?5u:0u);
    if(!required||records.size()<required)return false;
    for(std::size_t i=0;i<records.size();++i){
        if(!records[i].data){if(i<required)return false;continue;}
        if(!garage_table_valid(id,i,records[i].data,records[i].size))return false;
    }
    return true;
}
inline std::uint8_t* copy_garage_table(std::uint32_t id,std::size_t index,const void* data,std::size_t size){
    if(!garage_table_valid(id,index,data,size))return nullptr;
    auto out=static_cast<std::uint8_t*>(::operator new(size));if(!out)return nullptr;
    View v(data,size);
    for(std::size_t i=0;i<size;i+=4){std::uint32_t word=0;v.le32(i,word);std::memcpy(out+i,&word,4);}
    return out;
}
inline bool garage_flat_model(std::uint32_t id,std::size_t i){
    if(id==1)return i==3||i==4||i==5||i==6||i==8||i==9;
    return id==0&&(i==0x13||i==0x15||i==0x17||i==0x19||(i>=0x38&&i<=0x3C)||
                   (i>=0x44&&i<=0x49)||i==0x4C||i==0x4D||i==0x50||i==0x51);
}
} // namespace jet2::xbox360::disc
