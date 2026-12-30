// Ponte API XInput della prima Xbox verso i quattro controller XAM 360.
// Per il primo target locale non si espongono mouse, tastiera o rete.
#include <windows.h>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include "../video.h"
#include "../pad_state.h"

struct XPP_DEVICE_TYPE { DWORD Reserved[3]; };
#include "../../ports/xbox360/game_build/include/legacy_xinput.hpp"
extern "C" {
XPP_DEVICE_TYPE XDEVICE_TYPE_GAMEPAD_TABLE={},XDEVICE_TYPE_MEMORY_UNIT_TABLE={};
}
using XPad=XINPUT_GAMEPAD;
using XPadState=XINPUT_STATE;

namespace {
DWORD known=0;
bool opened[4]{};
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
DWORD port_of(HANDLE h) {
    const auto value=reinterpret_cast<uintptr_t>(h);
    if(value<1 || value>4 || !opened[value-1]) return DWORD(-1);
    return DWORD(value-1);
}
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
    if(down(UP)) pad.wButtons|=1;
    if(down(DOWN)) pad.wButtons|=2;
    if(down(LEFT)) pad.wButtons|=4;
    if(down(RIGHT)) pad.wButtons|=8;
    if(down(START)) pad.wButtons|=0x10;
    if(down(BACK)) pad.wButtons|=0x20;
    if(down(L3)) pad.wButtons|=0x40;
    if(down(R3)) pad.wButtons|=0x80;
    pad.bAnalogButtons[0]=down(A);pad.bAnalogButtons[1]=down(B);
    pad.bAnalogButtons[2]=down(X);pad.bAnalogButtons[3]=down(Y);
    pad.bAnalogButtons[4]=down(RB);pad.bAnalogButtons[5]=down(LB);
    pad.bAnalogButtons[6]=p.lt;pad.bAnalogButtons[7]=p.rt;
    pad.sThumbLX=p.lx;pad.sThumbLY=p.ly;pad.sThumbRX=p.rx;
    pad.sThumbRY=g_options.stickInvert?SHORT(p.ry<-32767?32767:-p.ry):p.ry;
    deadzone(pad.sThumbLX,pad.sThumbLY,0.36f);deadzone(pad.sThumbRX,pad.sThumbRY,0.0f);
    return pad;
}
void extras(const XPad& pad) {
    const bool music=(pad.wButtons&0x80)!=0;
    if(music&&!musicHeld) musicSkip=true;
    musicHeld=music;
    const bool hud=pad.bAnalogButtons[4]>30,free=pad.bAnalogButtons[5]>30;
    if(hud&&!hudHeld) hudMode=(hudMode+1)%3;
    if(free&&!freeHeld) freeAsked=GetTickCount64();
    hudHeld=hud;freeHeld=free;
}
}

extern "C" {
void __stdcall XInitDevices(DWORD,void*) { known=mask(); }
DWORD __stdcall XGetDevices(XPP_DEVICE_TYPE* type) {
    return type==&XDEVICE_TYPE_GAMEPAD_TABLE?(known=mask()):0;
}
BOOL __stdcall XGetDeviceChanges(const XPP_DEVICE_TYPE* type,DWORD* inserted,DWORD* removed) {
    if(!inserted || !removed) return FALSE;
    *inserted=*removed=0;
    if(type!=&XDEVICE_TYPE_GAMEPAD_TABLE)return FALSE;
    const DWORD m=mask();*inserted=m&~known;*removed=known&~m;known=m;
    return *inserted||*removed;
}
HANDLE __stdcall XInputOpen(const XPP_DEVICE_TYPE* type,DWORD port,DWORD slot,const void*) {
    if(type!=&XDEVICE_TYPE_GAMEPAD_TABLE || port>=4 || slot!=0) {
        SetLastError(ERROR_INVALID_PARAMETER); return nullptr;
    }
    if(!connected(port)) { SetLastError(ERROR_DEVICE_NOT_CONNECTED); return nullptr; }
    opened[port]=true;
    return reinterpret_cast<HANDLE>(uintptr_t(port+1));
}
void __stdcall XInputClose(HANDLE h) {
    const DWORD port=port_of(h);
    if(port<4) { (void)pads::Rumble(int(port),0,0);opened[port]=false;last[port]={};packets[port]=0; }
}
DWORD __stdcall XInputPoll(HANDLE h) {
    const DWORD port=port_of(h);
    return port<4 && connected(port)?ERROR_SUCCESS:ERROR_DEVICE_NOT_CONNECTED;
}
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
    out->dwPacketNumber=packets[port];out->Gamepad=pad;
    return ERROR_SUCCESS;
}
DWORD __stdcall HostInputGetCapabilities(HANDLE h,XINPUT_CAPABILITIES* out) {
    if(!out) return ERROR_INVALID_PARAMETER;
    *out={};
    if(!connected(port_of(h))) return ERROR_DEVICE_NOT_CONNECTED;
    out->SubType=1; // pad standard, mappato in 8 pulsanti analogici
    out->In.Gamepad.wButtons=0xff;
    std::memset(out->In.Gamepad.bAnalogButtons,0xff,8);
    out->In.Gamepad.sThumbLX=out->In.Gamepad.sThumbLY=-1;
    out->In.Gamepad.sThumbRX=out->In.Gamepad.sThumbRY=-1;
    out->Out.Rumble={0xffff,0xffff};
    return ERROR_SUCCESS;
}
DWORD __stdcall HostInputSetState(HANDLE h,XINPUT_FEEDBACK* feedback) {
    if(!feedback) return ERROR_INVALID_PARAMETER;
    const DWORD port=port_of(h);
    const DWORD status=port<4 && pads::Rumble(int(port),feedback->Rumble.wLeftMotorSpeed,
        feedback->Rumble.wRightMotorSpeed)?ERROR_SUCCESS:ERROR_DEVICE_NOT_CONNECTED;
    feedback->Header.dwStatus=status;
    if(feedback->Header.hEvent) (void)SetEvent(reinterpret_cast<HANDLE>(uintptr_t(feedback->Header.hEvent)));
    return status;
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
void HostInputEnd() { for(unsigned port=0;port<4;++port) if(opened[port]) XInputClose(reinterpret_cast<HANDLE>(uintptr_t(port+1))); pads::End(); }
