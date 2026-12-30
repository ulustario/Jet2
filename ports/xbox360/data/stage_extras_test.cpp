#include "../../../src/JSRF/Files/Xbox360StageExtras.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int main() {
    // ModelSet: due record dello stesso modello, il secondo è solo ref,
    // sentinel kind=0, una texture BC1, sentinel size=0.
    constexpr std::size_t extra=144, second=24+extra, tex=second+20+4+4, total=tex+40+4;
    std::array<std::uint8_t,total+1> file{};auto raw=file.data()+1;
    Writer w(raw,total);
    auto u=[&](std::size_t p,std::uint32_t x){assert(w.integer(p,Order::Little,x));};
    auto h=[&](std::size_t p,std::uint16_t x){assert(w.integer(p,Order::Little,x));};
    u(0,1);u(4,0);u(8,extra);u(12,2);u(16,1);u(20,0xABCD1234);
    u(24+4,1); // model section count one node
    u(second,1);u(second+4,0);u(second+8,0);u(second+12,0);u(second+16,0);
    u(tex-4,40);u(tex,0xCAFEBABE);h(tex+0x14,4);u(tex+0x18,0x101);
    raw[tex+32]=0xAA;raw[tex+39]=0x55;
    auto before=file;
    StageSetPlan p{};
    assert(stage_modelset_plan(raw,total,2,p));
    assert(p.models.size()==2&&p.textures.size()==1&&before==file);
    assert(p.models[0].mesh==raw+24&&p.models[0].meshSize==extra&&p.models[0].keysSize==8);
    assert(p.models[1].model==0&&p.models[1].meshSize==0);
    auto keys=copy_player_part_keys(p.models[0].keys,p.models[0].keysSize);assert(keys&&keys[0]==1&&keys[1]==0xABCD1234);::operator delete(keys);
    auto native=copy_model_section(p.models[0].mesh,p.models[0].meshSize);assert(native);::operator delete(native);
    assert(p.textures[0].data[32]==0xAA&&p.textures[0].data[39]==0x55);
    assert(!stage_modelset_plan(raw,total-1,2,p)); // sentinel troncato
    assert(!stage_modelset_plan(raw,total,1,p)); // troppi record
    u(8,0xFFFFFFFF);assert(!stage_modelset_plan(raw,total,2,p));file=before;
    u(16,0xFFFFFFFF);assert(!stage_modelset_plan(raw,total,2,p));file=before;
    u(tex-4,39);assert(!stage_modelset_plan(raw,total,2,p));file=before;
    // t.bin: nested section con motion e slot vuoto.
    std::array<std::uint8_t,105> m{};auto data=m.data()+1;Writer mw(data,104);
    auto mu=[&](std::size_t a,std::uint32_t x){assert(mw.integer(a,Order::Little,x));};
    mu(4,1);mu(16,32);mu(24,72);
    mu(32+4,2);mu(32+16,48);mu(32+20,32);mu(32+24,8);
    std::vector<StageExtraRecord> list;
    assert(stage_extra_records(data,104,true,list)&&list.size()==1&&list[0].kind==StageExtraKind::Motion&&list[0].data==data+80);
    mu(32+20,16);assert(!stage_extra_records(data,104,true,list));mu(32+20,32);
    // t.dat: root con group0 keys, group1 mesh, group20 texture.
    constexpr std::size_t root=16+23*16,ka=root,ma=ka+40,ta=ma+32+extra,sz=ta+32+40;
    std::array<std::uint8_t,sz+1> d{};auto base=d.data()+1;Writer dw(base,sz);
    auto du=[&](std::size_t a,std::uint32_t x){assert(dw.integer(a,Order::Little,x));};
    du(4,23);for(unsigned i=0;i<23;++i)du(16+16*i+4,32+16*i);
    du(16,ka);du(24,40);du(32,ma);du(40,32+extra);
    du(16+20*16,ta);du(16+20*16+8,72);
    for(auto at:{ka,ma,ta}){du(at+4,1);du(at+16,32);}
    du(ka+24,8);du(ka+32,1);du(ka+36,0xABCD1234);
    du(ma+24,extra);std::memcpy(base+ma+32,raw+24,extra);
    du(ta+24,40);std::memcpy(base+ta+32,raw+tex,40);
    assert(stage_extra_records(base,sz,false,list)&&list.size()==3);
    assert(list[0].kind==StageExtraKind::PartKeys&&list[1].kind==StageExtraKind::Model&&list[2].kind==StageExtraKind::Texture);
    du(ka+32,2);assert(!stage_extra_records(base,sz,false,list));
    std::puts("Xbox360 Stage t.bin/t.dat/modelsets bounded PASS");
    return 0;
}
