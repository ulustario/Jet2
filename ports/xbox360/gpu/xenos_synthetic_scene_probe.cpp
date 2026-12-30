// Synthetic city / workload through the actual Jet2 GPU interface and
// two audited stock shaders. Nothing from the original visual assets.
#include "../../../host/xbox360/gpu_xenos.hpp"
#include "jet2_scene_sources.h"
#include "jet2_scene_constants.h"
#include <vulkan4xenon.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <time.h>
namespace {
using namespace jet2::xbox360::scene_contract;
constexpr unsigned W=640,H=480,OW=1280,OH=720;
constexpr unsigned stride=48,attributes=0x209; // ATTR0,3,9 from actual VS65
using Colour=std::array<float,4>;
constexpr Colour WHITE{1,1,1,1};
void identity(XMatrix& m) {
    std::memset(&m,0,sizeof m);for(unsigned i=0;i<4;++i)m.m[i][i]=1;
}
struct Mesh {
    std::vector<float> vertices;
    std::vector<uint32_t> indices;
    UINT count() const {return UINT(vertices.size()/12);}
};
Mesh grid(unsigned n,Colour colour) {
    Mesh m;
    for(unsigned y=0;y<=n;++y)for(unsigned x=0;x<=n;++x) {
        const float u=float(x)/n,v=float(y)/n;
        const float vertex[]{2*u-1,1-2*v,0,1,colour[0],colour[1],colour[2],colour[3],u,v,0,1};
        m.vertices.insert(m.vertices.end(),vertex,vertex+12);
    }
    for(unsigned y=0;y<n;++y)for(unsigned x=0;x<n;++x) {
        const uint32_t a=y*(n+1)+x,b=a+1,c=a+n+1,d=c+1;
        const uint32_t list[]{a,c,b,b,c,d};m.indices.insert(m.indices.end(),list,list+6);
    }
    return m;
}
struct Persistent {
    gpu::Geometry* handle=nullptr;UINT vertices=0,indices=0;
};
struct Metrics {
    uint64_t draws=0,vertices=0,indices=0,triangles=0,dynamic_draws=0,dynamic_source_bytes=0,
        expanded_fetch_bytes=0,projected_area=0,blended_draws=0;
};
struct Scene {
    gpu::Device* dev=nullptr;gpu::Shader* vs=nullptr,*ps=nullptr;
    gpu::Texture* colour=nullptr,*depth=nullptr,*front=nullptr;
    std::vector<gpu::Texture*> textures;
    std::vector<Persistent> geometry;
    FixedConstants vc{};PixelConstants pc{};
    uint64_t texture_bytes=0;
    Metrics metrics{};
    ~Scene() {
        if(!dev)return;
        for(auto g:geometry)dev->Release(g.handle);
        for(auto* t:textures)dev->Release(t);
        if(front)dev->Release(front);
        if(depth)dev->Release(depth);
        if(colour)dev->Release(colour);
        delete dev;
    }
    bool init() {
        dev=gpu::CreateXenosOffscreen(true);if(!dev)return false;
        const std::string v(jet2_scene_vs,sizeof(jet2_scene_vs)),p(jet2_scene_ps,sizeof(jet2_scene_ps));
        if(!dev->ShaderCached(gpu::STAGE_VERTEX,v)||!dev->ShaderCached(gpu::STAGE_PIXEL,p))return false;
        vs=dev->CreateShader(gpu::STAGE_VERTEX,v,attributes);ps=dev->CreateShader(gpu::STAGE_PIXEL,p,0);
        if(!vs||!ps)return false;
        gpu::TextureDesc d{};d.width=W;d.height=H;d.target=true;
        colour=dev->CreateTexture(d,nullptr);
        d.format=gpu::FORMAT_DEPTH;depth=dev->CreateTexture(d,nullptr);
        d.format=gpu::FORMAT_BGRA8;d.width=OW;d.height=OH;front=dev->CreateTexture(d,nullptr);
        if(!colour||!depth||!front)return false;
        vc.head.screen[0]=2.0f/W;vc.head.screen[1]=2.0f/H;vc.head.screen[2]=1;
        vc.head.screenView[2]=W;vc.head.screenView[3]=H;
        vc.head.depthRange[1]=1;vc.head.depthRange[2]=1.0f/W;vc.head.depthRange[3]=1.0f/H;
        identity(vc.worldViewProjection);identity(vc.worldView);identity(vc.view);identity(vc.normal);
        for(auto& m:vc.texture)identity(m);
        for(auto& scale:pc.textureScale)scale[0]=scale[1]=1;
        return true;
    }
    void clear() {
        constexpr float sky[]{32/255.0f,48/255.0f,80/255.0f,1};
        dev->ClearColour(colour,sky,nullptr,0);
        dev->ClearDepth(depth,true,true,0.0f,0); // reverse depth in original HLSL
        metrics={};
    }
    gpu::Texture* solid(uint8_t r,uint8_t g,uint8_t b) {
        gpu::TextureDesc td{};td.width=td.height=64;
        std::vector<uint8_t> data(64*64*4);
        for(std::size_t i=0;i<data.size();i+=4){data[i]=b;data[i+1]=g;data[i+2]=r;data[i+3]=255;}
        const gpu::SubData sub{data.data(),64*4,64*64*4};
        auto* t=dev->CreateTexture(td,&sub);
        if(t){textures.push_back(t);texture_bytes+=data.size();}
        return t;
    }
    static void le16(uint8_t* out,uint16_t value){out[0]=uint8_t(value);out[1]=uint8_t(value>>8);}
    // Texture generate con mip reali e formati misti; nessun asset/PNG esterno.
    gpu::Texture* load_texture(unsigned id) {
        gpu::TextureDesc td{};td.width=td.height=(id==5||id==7)?256:512;td.levels=3;
        td.format=id<4?gpu::FORMAT_BGRA8:id<6?gpu::FORMAT_BC1:gpu::FORMAT_BC3;
        std::array<std::vector<uint8_t>,3> storage;
        gpu::SubData subs[3]{};
        uint64_t bytes=0;
        for(unsigned level=0;level<3;++level) {
            const unsigned size=td.width>>level;
            const bool bc=td.format!=gpu::FORMAT_BGRA8;
            const unsigned unit=td.format==gpu::FORMAT_BC1?8:td.format==gpu::FORMAT_BC3?16:4;
            const unsigned count=bc?size/4:size,row=count*unit;
            storage[level].resize(row*count);auto* p=storage[level].data();
            for(unsigned y=0;y<count;++y)for(unsigned x=0;x<count;++x) {
                uint8_t* at=p+(y*count+x)*unit;
                if(!bc) {
                    const unsigned q=((x/8)^(y/8)^id)&1;
                    at[0]=uint8_t(32+id*24+q*48);at[1]=uint8_t(64+q*56);
                    at[2]=uint8_t(96+id*20+q*32);at[3]=255;
                } else {
                    if(td.format==gpu::FORMAT_BC3) {
                        at[0]=255;at[1]=128;std::memset(at+2,0,6);at+=8; // alpha0=255
                    }
                    // Endpoint0>endpoint1, deterministic 4-colour DXT block.
                    le16(at,uint16_t(0xf800u+((id&1)?0x07e0:0)));
                    le16(at+2,uint16_t(((x^y)&1)?0x001f:0x07e0));
                    at[4]=at[5]=at[6]=at[7]=0xe4;
                }
            }
            subs[level]={storage[level].data(),row,row*count};bytes+=storage[level].size();
        }
        auto* t=dev->CreateTexture(td,subs);
        if(t){textures.push_back(t);texture_bytes+=bytes;}
        return t;
    }
    bool persist(const Mesh& m) {
        auto* g=dev->CreateGeometry(m.vertices.data(),stride,m.count(),m.indices.data(),UINT(m.indices.size()));
        if(!g)return false;
        geometry.push_back({g,m.count(),UINT(m.indices.size())});return true;
    }
    void transform(unsigned x,unsigned y,unsigned w,unsigned h,float z) {
        identity(vc.worldViewProjection);
        auto& m=vc.worldViewProjection.m;
        m[0][0]=float(w)/W;m[1][1]=float(h)/H;
        m[3][0]=(2.0f*x+w)/W-1;m[3][1]=1-(2.0f*y+h)/H;m[3][2]=z;
    }
    bool draw(unsigned x,unsigned y,unsigned w,unsigned h,float z,gpu::Texture* tex,
              const Mesh* dynamic,const Persistent* kept,bool blend,bool filtered) {
        if(!tex||(!dynamic&&!kept)||!w||!h||w>W||h>H||x>W-w||y>H-h)return false;
        transform(x,y,w,h,z);
        gpu::Draw d{};
        d.colour=colour;d.depth=depth;d.vertexShader=vs;d.pixelShader=ps;d.textures[0]=tex;
        d.viewport[2]=W;d.viewport[3]=H;d.scissor={0,0,W,H};
        d.samplers[0].address[0]=d.samplers[0].address[1]=gpu::ADDRESS_CLAMP;
        d.samplers[0].minLinear=d.samplers[0].magLinear=filtered;
        d.samplers[0].maxLod=filtered?2.f:0.f;
        d.state.topology=gpu::TOPOLOGY_TRIANGLES;d.state.writeMask=15;
        d.state.depthEnable=1;d.state.depthWrite=!blend;d.state.depthFunc=4; // reversed GREATER
        d.state.stencilFunc=7;d.state.srcColour=d.state.srcAlpha=gpu::BLEND_ONE;
        if(blend) {
            d.state.blendEnable=1;d.state.srcColour=gpu::BLEND_SRC_ALPHA;
            d.state.dstColour=d.state.dstAlpha=gpu::BLEND_INV_SRC_ALPHA;
        }
        d.vertexConstants=&vc;d.vertexConstantBytes=offsetof(FixedConstants,materialDiffuse);
        d.pixelConstants=&pc;d.pixelConstantBytes=offsetof(PixelConstants,glow);
        UINT n=0,ic=0;
        if(dynamic) {
            d.vertices=dynamic->vertices.data();d.stride=stride;d.vertexCount=n=dynamic->count();
            d.indices=dynamic->indices.data();d.indexCount=ic=UINT(dynamic->indices.size());
            ++metrics.dynamic_draws;metrics.dynamic_source_bytes+=uint64_t(n)*stride+uint64_t(ic)*4;
        } else {
            d.geometry=kept->handle;n=kept->vertices;ic=kept->indices;
        }
        dev->Submit(d);
        ++metrics.draws;metrics.vertices+=n;metrics.indices+=ic;metrics.triangles+=ic/3;
        metrics.projected_area+=uint64_t(w)*h;metrics.expanded_fetch_bytes+=uint64_t(ic)*stride;
        if(blend)++metrics.blended_draws;
        return true;
    }
    bool rect(unsigned x,unsigned y,unsigned w,unsigned h,float z,gpu::Texture* tex,Colour colour=WHITE,bool blend=false) {
        const auto m=grid(1,colour);
        return draw(x,y,w,h,z,tex,&m,nullptr,blend,false);
    }
    bool read(std::vector<uint8_t>& pixels,bool output) {
        UINT w=0,h=0;return dev->Read(output?front:colour,pixels,w,h)&&
            w==(output?OW:W)&&h==(output?OH:H)&&pixels.size()==std::size_t(w)*h*4;
    }
    bool compose() {return gpu::XenosComposeOffscreenProbe(dev,front,colour,960,720);}
};
bool pixel(const std::vector<uint8_t>& p,unsigned width,unsigned x,unsigned y,int red,int green,int blue,int tolerance=1) {
    const auto* at=p.data()+(std::size_t(y)*width+x)*4;
    return std::abs(int(at[0])-blue)<=tolerance&&std::abs(int(at[1])-green)<=tolerance&&
           std::abs(int(at[2])-red)<=tolerance&&at[3]==255;
}
[[maybe_unused]] uint64_t hash_pixels(const std::vector<uint8_t>& pixels) {
    uint64_t hash=UINT64_C(0xcbf29ce484222325);
    for(auto b:pixels)hash=(hash^b)*UINT64_C(0x100000001b3);
    return hash;
}
[[maybe_unused]] bool write_ppm(const char* path,const std::vector<uint8_t>& p,unsigned w,unsigned h) {
    FILE* f=std::fopen(path,"wb");if(!f)return false;
    bool ok=std::fprintf(f,"P6\n%u %u\n255\n",w,h)>0;
    for(std::size_t i=0;i<std::size_t(w)*h&&ok;++i) {
        const uint8_t rgb[]{p[i*4+2],p[i*4+1],p[i*4]};ok=std::fwrite(rgb,1,3,f)==3;
    }
    return std::fclose(f)==0&&ok;
}
[[maybe_unused]] double seconds() {
    timespec t{};if(clock_gettime(CLOCK_MONOTONIC,&t)!=0)return -1;
    return double(t.tv_sec)+double(t.tv_nsec)*1e-9;
}
#ifndef JET2_SCENE_PROFILE
int correctness(Scene& s) {
    auto* white=s.solid(255,255,255);auto* brick=s.solid(144,80,48);
    auto* glass=s.solid(64,160,192);auto* asphalt=s.solid(48,56,64);
    auto* concrete=s.solid(80,80,112);
    if(!white||!brick||!glass||!asphalt||!concrete)return 1;
    s.clear();
    bool ok=s.rect(0,320,640,160,.85f,asphalt)&&
        s.rect(48,110,176,240,.65f,brick)&&s.rect(420,80,172,270,.65f,concrete);
    for(unsigned y=145;y<=265;y+=60)for(unsigned x=75;x<=175;x+=50)
        ok=ok&&s.rect(x,y,28,34,.45f,glass);
    for(unsigned y=120;y<=240;y+=60)for(unsigned x=448;x<=548;x+=50)
        ok=ok&&s.rect(x,y,24,32,.45f,glass);
    // Red near signal placed before blue distant wall: reverse depth rejects
    // overlapping far fragments. Then alpha glass overlay changes only centre.
    ok=ok&&s.rect(280,160,80,80,.2f,white,{1,0,0,1})&&
        s.rect(240,140,160,120,.7f,white,{0,0,1,1})&&
        s.rect(300,180,40,40,.1f,white,{0,1,1,.5f},true);
    for(unsigned y=350;y<470;y+=40)ok=ok&&s.rect(315,y,10,20,.25f,white);
    std::vector<uint8_t> back,front;unsigned errors=0,checked=0;
    if(!ok||!s.read(back,false)||!s.compose()||!s.read(front,true))return 1;
    struct Anchor {unsigned x,y;int r,g,b;};
    constexpr Anchor samples[]{
        {10,10,32,48,80},{20,440,48,56,64},{60,120,144,80,48},{85,155,64,160,192},
        {430,90,80,80,112},{250,150,0,0,255},{290,170,255,0,0},{320,200,128,128,128},
        {320,438,255,255,255}};
    for(const auto& a:samples) {
        ++checked;if(!pixel(back,W,a.x,a.y,a.r,a.g,a.b,2))++errors;
        ++checked;if(!pixel(front,OW,160+(a.x*3+1)/2,(a.y*3+1)/2,a.r,a.g,a.b,2))++errors;
    }
    for(unsigned y=0;y<OH;++y)for(unsigned x=0;x<OW;++x)if(x<160||x>=1120) {
        ++checked;if(!pixel(front,OW,x,y,0,0,0,0))++errors;
    }
    if(!write_ppm("jet2_synthetic_city.ppm",front,OW,OH))++errors;
    const auto counts=v4x_shader_counts();if(counts.compiled||counts.read)++errors;
    std::printf("XENON SCENE CORRECTNESS vs=65 ps=22 checked=%u draws=%llu errors=%u runtime_compile=%u runtime_read=%u\n",
        checked,static_cast<unsigned long long>(s.metrics.draws),errors,counts.compiled,counts.read);
    if(!errors)std::puts("XENON SCENE CORRECTNESS PASS");
    return errors?1:0;
}
#else
int load(Scene& s) {
    struct Profile {unsigned draws,dynamic,alpha;};
    constexpr Profile profiles[]{{160,10,8},{384,24,16},{672,40,32}};
    static_assert(JET2_SCENE_PROFILE>=0&&JET2_SCENE_PROFILE<=2,"profile 0..2");
    const auto profile=profiles[JET2_SCENE_PROFILE];
    for(unsigned i=0;i<8;++i)if(!s.load_texture(i))return 1;
    // Varied 8/12/16 grid geometry. Persistent working set is generated
    // once, no assets or reconstruction of any actual game mesh.
    for(unsigned i=0;i<64;++i) {
        const unsigned n=i%4==0?16:i%4==1?12:8;
        if(!s.persist(grid(n,{.65f+.05f*(i%5),.72f,.9f,1})))return 1;
    }
    if(!s.persist(grid(4,{.7f,1,.8f,.4f})))return 1;
    std::vector<uint8_t> pixels;uint64_t first_hash=0;unsigned errors=0;
    for(unsigned frame=0;frame<2;++frame) {
        const auto start=seconds();s.clear();bool ok=true;
        const unsigned opaque=profile.draws-profile.alpha;
        for(unsigned i=0;i<opaque;++i) {
            const unsigned w=36+4*(i%3),h=28+4*(i%2);
            const unsigned x=(i*37+17)%(W-w+1),y=(i*53+29)%(H-h+1);
            const float z=.1f+.045f*(i%17);
            auto* tex=s.textures[i%8];
            if(i<profile.dynamic) {
                // Dynamic input, deterministic per object: CPU fetch/expand
                // workload, not gameplay AI or skinning benchmark.
                auto m=grid(8,{.9f,.6f+.03f*(i%7),.8f,1});
                for(unsigned j=0;j<m.count();++j)m.vertices[j*12+2]=float(int((j+i)%7)-3)*.001f;
                ok=ok&&s.draw(x,y,w,h,z,tex,&m,nullptr,false,(i&1)!=0);
            } else ok=ok&&s.draw(x,y,w,h,z,tex,nullptr,&s.geometry[i%64],false,(i&1)!=0);
        }
        for(unsigned i=0;i<profile.alpha;++i) {
            const unsigned w=80,h=40,x=(i*71+13)%(W-w+1),y=(i*31+97)%(H-h+1);
            ok=ok&&s.draw(x,y,w,h,.08f+.02f*(i%7),s.textures[(i+2)%8],nullptr,&s.geometry.back(),true,true);
        }
        s.dev->Finish();const auto end=seconds();
        if(!ok||start<0||end<start||!s.read(pixels,false))return 1;
        const auto hash=hash_pixels(pixels);
        if(frame==0)first_hash=hash;else if(hash!=first_hash)++errors;
        unsigned changed=0;for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x)
            changed+=!pixel(pixels,W,x,y,32,48,80,0);
        if(changed<10000||s.metrics.draws!=profile.draws||s.metrics.dynamic_draws!=profile.dynamic||
           s.metrics.blended_draws!=profile.alpha)++errors;
        const auto& m=s.metrics;
        std::printf("XENON SCENE LOAD profile=%u frame=%u draws=%llu triangles=%llu submitted_source_vertices=%llu indices=%llu dynamic_draws=%llu blended=%llu dynamic_source_bytes=%llu expanded_stream_bytes_est=%llu texture_raw_bytes=%llu projected_area_px=%llu area_ratio_x100=%llu changed_pixels=%u wall_ms=%.3f frame_hash=%016llx\n",
            unsigned(JET2_SCENE_PROFILE),frame,static_cast<unsigned long long>(m.draws),static_cast<unsigned long long>(m.triangles),
            static_cast<unsigned long long>(m.vertices),static_cast<unsigned long long>(m.indices),static_cast<unsigned long long>(m.dynamic_draws),
            static_cast<unsigned long long>(m.blended_draws),static_cast<unsigned long long>(m.dynamic_source_bytes),
            static_cast<unsigned long long>(m.expanded_fetch_bytes),static_cast<unsigned long long>(s.texture_bytes),static_cast<unsigned long long>(m.projected_area),
            static_cast<unsigned long long>(m.projected_area*100/(W*H)),changed,(end-start)*1000,
            static_cast<unsigned long long>(hash));
    }
    const auto begin=seconds();if(!s.compose())return 1;const auto end=seconds();
    if(begin<0||end<begin||!s.read(pixels,true)||!pixel(pixels,OW,5,5,0,0,0,0))++errors;
    gpu::XenosReuseStats reuse{};if(!gpu::XenosReadReuseStats(s.dev,reuse))++errors;
    const auto counts=v4x_shader_counts();if(counts.compiled||counts.read)++errors;
    std::printf("XENON SCENE LOAD metrics compose_ms=%.3f pipeline_entries=%u pipeline_hits=%llu sampler_entries=%u sampler_hits=%llu uniform_allocs=%llu errors=%u\n",
        (end-begin)*1000,reuse.pipeline_entries,static_cast<unsigned long long>(reuse.pipeline_hits),
        reuse.sampler_entries,static_cast<unsigned long long>(reuse.sampler_hits),
        static_cast<unsigned long long>(reuse.uniform_allocations),errors);
    if(!errors)std::puts("XENON SCENE LOAD PASS (synthetic workload only; not actual JSRF frame rate)");
    return errors?1:0;
}
#endif
}
int main() {
    Scene scene;
    if(!scene.init()){std::puts("XENON SCENE FAIL: init/real shader pack");return 1;}
#ifdef JET2_SCENE_PROFILE
    return load(scene);
#else
    return correctness(scene);
#endif
}
