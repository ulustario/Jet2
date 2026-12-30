#include "../../../src/JSRF/Files/Xbox360BootResources.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int main() {
    // Radice Progress: due model, terzo vuoto, una motion obbligatoria.
    constexpr std::size_t a=80,b=a+144,m=b+144,n=m+8;
    std::array<std::uint8_t,n+1> progress{};auto raw=progress.data()+1;Writer w(raw,n);
    auto u=[&](std::size_t at,std::uint32_t x){assert(w.integer(at,Order::Little,x));};
    u(4,4);for(unsigned i=0;i<4;++i)u(16+i*16+4,32+i*16);
    u(16,a);u(24,144);u(32,b);u(40,144);u(64,m);u(72,8);
    u(a+4,1);u(b+4,1);
    auto saved=progress;ProgressPlan p{};
    assert(progress_plan(raw,n,p)&&p.models[0].data==raw+a&&p.models[1].data==raw+b&&!p.models[2].data&&p.motion.size==8);
    auto model=copy_model_section(p.models[0].data,p.models[0].size);assert(model);::operator delete(model);
    assert(progress==saved);
    u(40,0);assert(!progress_plan(raw,n,p));progress=saved;
    assert(!progress_plan(raw,n-1,p));u(72,0);assert(!progress_plan(raw,n,p));progress=saved;

    // Font: sei BC1 4x4; ogni blob ha payload unico. Logo supporta hole.
    constexpr std::size_t froot=16+6*16,fs=froot+6*40;
    std::array<std::uint8_t,fs+1> font{};auto fr=font.data()+1;Writer fw(fr,fs);
    auto fu=[&](std::size_t at,std::uint32_t x){assert(fw.integer(at,Order::Little,x));};
    fu(4,6);
    for(unsigned i=0;i<6;++i){
        auto at=16+i*16; auto payload=froot+i*40;
        fu(at,payload);fu(at+4,at+16);fu(at+8,40);fu(payload,i+1);
        fw.integer(payload+0x14,Order::Little,std::uint16_t(4));fu(payload+0x18,0x101);
        fr[payload+32]=static_cast<std::uint8_t>(i+0xA0);
    }
    MapSpan spans[6]{};auto fsave=font;
    assert(boot_texture_plan(fr,fs,false,spans)&&font==fsave);
    for(unsigned i=0;i<6;++i)assert(spans[i].data[32]==i+0xA0);
    fu(16+8,39);assert(!boot_texture_plan(fr,fs,false,spans));font=fsave;
    fu(16+8,0);assert(!boot_texture_plan(fr,fs,false,spans));font=fsave;
    assert(!boot_texture_plan(fr,fs-1,false,spans));
    MapSpan logos[2]{};
    fu(4,2);fu(32+8,0);assert(boot_texture_plan(fr,fs,true,logos)&&logos[0].data&&!logos[1].data);

    // SprNorm.bin: part keys e motions, con hole e nessuna terza tabella.
    constexpr std::size_t ka=48,ma=ka+40,ss=ma+32+8;
    std::array<std::uint8_t,ss+1> spr{};auto sr=spr.data()+1;Writer sw(sr,ss);
    auto su=[&](std::size_t at,std::uint32_t x){assert(sw.integer(at,Order::Little,x));};
    su(4,2);su(16,ka);su(20,32);su(24,40);su(32,ma);su(40,40);
    su(ka+4,1);su(ka+16,32);su(ka+24,8);su(ka+32,1);su(ka+36,0x1234);
    su(ma+4,1);su(ma+16,32);su(ma+24,8);
    MapPlan map{};assert(map_plan(sr,ss,true,map,false)&&map.groups.size()==2);
    assert(!map_plan(sr,ss,true,map)); // Map.bin invece ha tre gruppi
    assert(sprnorm_model_flat(0x3A)&&sprnorm_model_skin(0x3A)&&sprnorm_model_mode5(0x3A));
    assert(sprnorm_model_texture1(0xEE)&&!sprnorm_model_flat(0xEE));
    assert(sprnorm_model_flat(0x103)&&sprnorm_model_skin(0x103)&&sprnorm_model_mode5(0x103));
    assert(!sprnorm_model_flat(0x39)&&!sprnorm_model_flat(0x4A)&&!sprnorm_model_flat(0x7B));
    std::puts("Xbox360 boot progress/font/logo/SprNorm bounded PASS");
}
