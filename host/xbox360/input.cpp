// Ponte API XInput della prima Xbox verso i quattro controller XAM 360.
// Per il primo target locale non si espongono mouse, tastiera o rete.
#include <windows.h>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include "../video.h"
#include "../pad_state.h"

struct XDeviceType { uint32_t reserved[3]; };
extern "C" {
XDeviceType XDEVICE_TYPE_GAMEPAD_TABLE={},XDEVICE_TYPE_MEMORY_UNIT_TABLE={};
}
#pragma pack(push,1)
struct XPad {
    WORD buttons;
    BYTE analog[8];  // A B X Y Black White LT RT
    SHORT lx,ly,rx,ry;
};
#pragma pack(pop)
struct XPadState { DWORD packet; XPad pad; };
static_assert(sizeof(XPad)==18 && offsetof(XPadState,pad)==4);

namespace {
DWORD known=0;
XPad last[4]{};
DWORD packets[4]{};
bool musicSkip=false,musicHeld=false,hudHeld=false,freeHeld=false,freeCam=false;
int hudMode=0;
ULONGLONG freeAsked=0,freeChanged=0;

bool connected(DWORD port) {
    if(port>=4) return false;
    pads::Start();
    return pads::Connected(int(port));
}
DWORD mask() {
    DWORD m=0;
    for(DWORD i=0;i<4;++i) if(connected(i)) m|=1u<<i;
    return m;
}
DWORD port_of(HANDLE h) { return DWORD(reinterpret_cast<uintptr_t>(h))-1; }
void deadzone(SHORT& x,SHORT& y,float from) {
    const float fx=x/32767.0f,fy=y/32767.0f;
    const float length=std::sqrt(fx*fx+fy*fy);
    if(length>=1.0f) return;
    float dead=g_options.stickDead/100.0f;
    if(dead<0) dead=0;
    if(dead>0.99f) dead=0.99f;
    if(length<=dead || length<=0.0f) { x=y=0;return; }
    const float to=from+(length-dead)/(1.0f-dead)*(1.0f-from);
    x=SHORT(std::lround(fx/length*to*32767.0f));
    y=SHORT(std::lround(fy/length*to*32767.0f));
}
XPad to_xpad(const pads::State& p) {
    XPad pad{};
    using namespace pads;
    const auto down=[&](Button b)->BYTE { return (p.buttons&(1u<<b))?255:0; };
    if(down(UP)) pad.buttons|=1;
    if(down(DOWN)) pad.buttons|=2;
    if(down(LEFT)) pad.buttons|=4;
    if(down(RIGHT)) pad.buttons|=8;
    if(down(START)) pad.buttons|=0x10;
    if(down(BACK)) pad.buttons|=0x20;
    if(down(L3)) pad.buttons|=0x40;
    if(down(R3)) pad.buttons|=0x80;
    pad.analog[0]=down(A);pad.analog[1]=down(B);
    pad.analog[2]=down(X);pad.analog[3]=down(Y);
    pad.analog[4]=down(RB);pad.analog[5]=down(LB);
    pad.analog[6]=p.lt;pad.analog[7]=p.rt;
    pad.lx=p.lx;pad.ly=p.ly;pad.rx=p.rx;
    pad.ry=g_options.stickInvert?SHORT(p.ry<-32767?32767:-p.ry):p.ry;
    deadzone(pad.lx,pad.ly,0.36f);deadzone(pad.rx,pad.ry,0.0f);
    return pad;
}
void extras(const XPad& pad) {
    const bool music=(pad.buttons&0x80)!=0;
    if(music&&!musicHeld) musicSkip=true;
    musicHeld=music;
    const bool hud=pad.analog[4]>30,free=pad.analog[5]>30;
    if(hud&&!hudHeld) hudMode=(hudMode+1)%3;
    if(free&&!freeHeld) freeAsked=GetTickCount64();
    hudHeld=hud;freeHeld=free;
}
}

extern "C" {
void __stdcall XInitDevices(DWORD,void*) { known=mask(); }
DWORD __stdcall XGetDevices(const XDeviceType* type) {
    return type==&XDEVICE_TYPE_GAMEPAD_TABLE?(known=mask()):0;
}
BOOL __stdcall XGetDeviceChanges(const XDeviceType* type,DWORD* inserted,DWORD* removed) {
    if(!inserted || !removed) return FALSE;
    *inserted=*removed=0;
    if(type!=&XDEVICE_TYPE_GAMEPAD_TABLE)return FALSE;
    const DWORD m=mask();*inserted=m&~known;*removed=known&~m;known=m;
    return *inserted||*removed;
}
HANDLE __stdcall XInputOpen(const XDeviceType* type,DWORD port,DWORD,const void*) {
    return type==&XDEVICE_TYPE_GAMEPAD_TABLE && connected(port)?reinterpret_cast<HANDLE>(uintptr_t(port+1)):nullptr;
}
void __stdcall XInputClose(HANDLE) {}
DWORD __stdcall XInputPoll(HANDLE h) { return connected(port_of(h))?ERROR_SUCCESS:ERROR_DEVICE_NOT_CONNECTED; }
DWORD __stdcall HostInputGetState(HANDLE h,XPadState* out) {
    if(!out) return ERROR_INVALID_PARAMETER;
    const DWORD port=port_of(h);
    *out={};
    if(port>=4) return ERROR_DEVICE_NOT_CONNECTED;
    pads::Start();
    const auto p=pads::Read(int(port));
    const auto pad=p.connected?to_xpad(p):XPad{};
    if(port==0) extras(pad);
    if(std::memcmp(&pad,&last[port],sizeof pad)) {last[port]=pad;++packets[port];}
    if(!p.connected) return ERROR_DEVICE_NOT_CONNECTED;
    out->packet=packets[port];out->pad=pad;
    return ERROR_SUCCESS;
}
DWORD __stdcall HostInputGetCapabilities(HANDLE h,void* out) {
    if(!out) return ERROR_INVALID_PARAMETER;
    if(!connected(port_of(h))) return ERROR_DEVICE_NOT_CONNECTED;
    std::memset(out,0,25);static_cast<BYTE*>(out)[0]=1;
    std::memset(static_cast<BYTE*>(out)+3,0xff,22);
    return ERROR_SUCCESS;
}
DWORD __stdcall HostInputSetState(HANDLE h,BYTE* feedback) {
    if(!feedback) return ERROR_INVALID_PARAMETER;
    const DWORD port=port_of(h);
    WORD left{},right{};
    std::memcpy(&left,feedback+68,2);std::memcpy(&right,feedback+70,2);
    const DWORD status=port<4 && pads::Rumble(int(port),left,right)?ERROR_SUCCESS:ERROR_DEVICE_NOT_CONNECTED;
    std::memcpy(feedback,&status,4);return status;
}
const char* HostKeyHint(int) { return nullptr; }
const char* HostPadHint(int) { return nullptr; } // nessun controller PlayStation
const char* HostButtonHint(int control) {
    static const char* names[]={"A","B","X","Y","LB","RB","LT","RT","Back","Start","L3","R3","Up","Down","Left","Right"};
    return control>=0 && control<pads::BUTTONS?names[control]:"";
}
void HostCrossMenu(void) {} // conversione WASD non applicabile
int HostMouseTurn(int,int* yaw,int* pitch) { if(yaw)*yaw=0;if(pitch)*pitch=0;return 0; }
int HostMouseClicked(void) { return 0; }
int HostHudHidden(void) { return hudMode>=1; }
int HostNamesHidden(void) { return hudMode==2; }
int HostFreeCam(void) { return freeCam; }
void HostFreeCamTake(void) {
    if(freeAsked && GetTickCount64()-freeAsked<150) {freeCam=!freeCam;freeChanged=GetTickCount64();}
    freeAsked=0;
}
void HostFreeCamEnd(void) { freeCam=false;freeAsked=freeChanged=0; }
float HostFreeCamNotice(void) {
    if(!freeChanged)return 0;
    const float t=float(GetTickCount64()-freeChanged)/1000.0f;
    return t<1.5f?1.0f:t<2.0f?(2.0f-t)*2:0;
}
int HostMusicSkip(void) { const bool v=musicSkip;musicSkip=false;return v; }
// Primo port offline: nessun server e nessun input remoto esposto.
void HostNetTick(void) {}
}
int HostPlayStation() { return 0; }
void HostInputEnd() { pads::End(); }
