// ABI gioco Xbox originale attraverso ponte XAM del target.
#include <windows.h>
#include "../../../host/video.h"
#include <cassert>
#include <cstring>

struct XDeviceType { uint32_t reserved[3]; };
#pragma pack(push,1)
struct XPad { WORD buttons; BYTE analog[8];SHORT lx,ly,rx,ry; };
#pragma pack(pop)
struct XPadState { DWORD packet;XPad pad; };
extern "C" {
extern XDeviceType XDEVICE_TYPE_GAMEPAD_TABLE;
void XInitDevices(DWORD,void*);
DWORD XGetDevices(const XDeviceType*);
BOOL XGetDeviceChanges(const XDeviceType*,DWORD*,DWORD*);
HANDLE XInputOpen(const XDeviceType*,DWORD,DWORD,const void*);
DWORD XInputPoll(HANDLE);
DWORD HostInputGetState(HANDLE,XPadState*);
DWORD HostInputGetCapabilities(HANDLE,void*);
DWORD HostInputSetState(HANDLE,BYTE*);
void MockPadConnected(int,bool);
void MockPadAdvance();
void MockPadRumble(int,uint16_t*,uint16_t*);
const char* HostKeyHint(int);
const char* HostButtonHint(int);
}
void HostInputEnd();
HostOptions g_options{};
extern "C" ULONGLONG GetTickCount64(void) {return 100;}
int main() {
    auto* type=&XDEVICE_TYPE_GAMEPAD_TABLE;
    MockPadConnected(2,true);
    XInitDevices(0,nullptr);assert(XGetDevices(type)==4);
    assert(!XInputOpen(type,0,0,nullptr)); // nessuna porta fantasma
    auto handle=XInputOpen(type,2,0,nullptr);assert(handle && XInputPoll(handle)==0);
    g_options.stickInvert=true;
    XPadState s{};assert(HostInputGetState(handle,&s)==0);
    assert(s.pad.buttons==0x11 && s.pad.analog[0]==255 && s.pad.analog[4]==255);
    assert(s.pad.analog[6]==85 && s.pad.analog[7]==86 && s.pad.lx==-32768 && s.pad.ry==32767);
    const auto packet=s.packet;assert(HostInputGetState(handle,&s)==0 && s.packet==packet);
    MockPadAdvance();assert(HostInputGetState(handle,&s)==0 && s.packet==packet+1 && s.pad.analog[7]==87);
    BYTE cap[25];assert(HostInputGetCapabilities(handle,cap)==0 && cap[0]==1 && cap[24]==255);
    BYTE feedback[72]{};
    const uint16_t left=1234,right=4321;
    std::memcpy(feedback+68,&left,2);std::memcpy(feedback+70,&right,2);
    assert(HostInputSetState(handle,feedback)==0);
    uint16_t l{},r{};MockPadRumble(2,&l,&r);assert(l==left && r==right);
    MockPadConnected(2,false);MockPadConnected(3,true);
    DWORD inserted{},removed{};
    assert(XGetDeviceChanges(type,&inserted,&removed) && inserted==8 && removed==4);
    assert(HostInputGetState(handle,&s)==ERROR_DEVICE_NOT_CONNECTED && s.pad.buttons==0);
    assert(!HostKeyHint(0) && std::strcmp(HostButtonHint(5),"RB")==0);
    HostInputEnd();MockPadRumble(3,&l,&r);assert(l==0 && r==0);
    return 0;
}
