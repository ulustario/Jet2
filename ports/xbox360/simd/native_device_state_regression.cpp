#include "../../../host/xd3d.h"
#include "../../../host/video.h"
#include <cassert>
#include <cstdio>

extern "C" {
void D3DDevice_SetRenderState_ZEnable(DWORD);
void D3DDevice_SetRenderState_CullMode(DWORD);
void D3DDevice_SetRenderState_TextureFactor(DWORD);
void D3DDevice_SetTextureState_TexCoordIndex(DWORD,DWORD);
void D3DDevice_SetTextureState_BumpEnv(DWORD,DWORD,DWORD);
void D3DDevice_SetIndices(XResource*,UINT);
extern WORD* D3D__IndexData;
extern DWORD D3D__DirtyFlags;
}
void HostReadOptions();

int jet2_native_device_state_regression(){
    // Simboli condivisi veri: nessun device/mock GPU, i setter originali scrivono
    // direttamente lo stato che MUSASHI e shader generator leggono.
    D3DDevice_SetRenderState_ZEnable(1);
    D3DDevice_SetRenderState_CullMode(0x901);
    D3DDevice_SetRenderState_TextureFactor(0x1234abcd);
    assert(D3D__RenderState[RS_ZENABLE]==1&&D3D__RenderState[RS_CULLMODE]==0x901);
    assert(D3D__RenderState[RS_TEXTUREFACTOR]==0x1234abcd);
    D3DDevice_SetTextureState_TexCoordIndex(3,2);
    D3DDevice_SetTextureState_BumpEnv(1,TSS_BUMPENVMAT00,0x3f800000);
    assert(D3D__TextureState[3][TSS_TEXCOORDINDEX]==2);
    assert(D3D__TextureState[1][TSS_BUMPENVMAT00]==0x3f800000);
    WORD idx[]={2,1,0};
    XResource r{};r.Data=reinterpret_cast<uintptr_t>(idx);
    D3DDevice_SetIndices(&r,0);assert(D3D__IndexData==idx&&D3D__IndexData[2]==0);
    D3DDevice_SetIndices(nullptr,0);assert(!D3D__IndexData);
    // Layout reale di una superficie lineare e di una texture BC1 swizzled.
    XPixelContainer tex{};
    tex.Format=1|(2<<4)|(0x12<<8)|(1<<16);
    tex.Size=63|(31<<12)|(3<<24);
    XTextureInfo info=XDecodeTexture(&tex);UINT bytes=0;
    assert(info.width==64&&info.height==32&&info.pitch==256);
    assert(XNativeTextureBytes(info,bytes)&&bytes==8192);
    tex.Format=1|(2<<4)|(0x0C<<8)|(3<<16)|(3<<20)|(3<<24);
    tex.Size=0;info=XDecodeTexture(&tex);
    assert(XNativeTextureBytes(info,bytes)&&bytes==48);
    info.height=32768;assert(!XNativeTextureBytes(info,bytes));
    info=XDecodeTexture(&tex);info.depth=512;info.volume=true;info.width=4096;info.height=4096;
    assert(!XNativeTextureBytes(info,bytes));
    HostReadOptions();
    assert(g_options.width==640&&g_options.height==480&&g_options.logic==60);
    assert(g_options.msaa==1&&g_options.anisotropy==1&&g_options.renderScale==100);
    assert(!g_options.hdr&&!g_options.snow&&!g_options.widescreen&&g_options.originalBoost);
    std::puts("JET2_NATIVE_DEVICE_STATE PASS");
    return 0;
}
#ifndef JET2_NATIVE_DEVICE_STATE_TEST_NO_MAIN
int main(){return jet2_native_device_state_regression();}
#endif
