// Gate CGamepad/CDirectInput originali. Solo il confine XAM è scriptato:
// nessuna sostituzione del provider Xbox legacy, delle classi o degli eventi.
#include "MUSASHI/CDirectInput8.hpp"
#include "MUSASHI/InputInterfaces.hpp"
#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" void jet2_core_log(const char*);
extern "C" void LegacyFixtureReset();
extern "C" void LegacyFixtureConnect(unsigned port,int connected);
extern "C" void LegacyFixtureMotion(unsigned port);
extern "C" void LegacyFixtureRumble(unsigned port,unsigned* calls,unsigned* left,unsigned* right);
extern "C" unsigned LegacyFixtureReads(unsigned port);
extern const DIDATAFORMAT g_joystickDataFormat;

namespace {
int fail(const char* label,int rc) {
    char text[160];
    std::snprintf(text,sizeof text,"JET2_LEGACY_INPUT FAIL %d: %s",rc,label);
    jet2_core_log(text);
    return rc;
}
#define CHECK(expr,code,label) do { if(!(expr)) return fail(label,code); } while(0)
struct Seen { unsigned count=0; GUID instance{}; };
BOOL __stdcall capture(const DIDEVICEINSTANCE* in,void* context) {
    auto& seen=*static_cast<Seen*>(context);
    if(!in || in->dwSize!=sizeof(*in)) return FALSE;
    ++seen.count;
    seen.instance=in->guidInstance;
    return TRUE;
}
BOOL __stdcall capture_object(const DIDEVICEOBJECTINSTANCE* in,void* context) {
    if(!in || in->dwSize!=sizeof(*in)) return FALSE;
    ++*static_cast<unsigned*>(context);
    return TRUE;
}
bool centered(const DIJOYSTATE& s) {
    if(s.lX || s.lY || s.rglSlider[0] || s.rglSlider[1] ||
       s.rgdwPOV[0]!=DWORD(-1))return false;
    for(BYTE b:s.rgbButtons)if(b)return false;
    return true;
}
}

int main() {
    LegacyFixtureReset();
    const unsigned baseline=g_directInputCount;
    auto* manager=new CDirectInput8(nullptr);
    CHECK(manager && g_directInputCount==baseline+1,1,"manager real ctor");
    CHECK(manager->Initialize(0,DIRECTINPUT_VERSION)==S_OK &&
        g_directInputCount==baseline+5,2,"manager initializes four controllers");
    Seen absent{};
    CHECK(manager->EnumDevices(4,capture,&absent,DIEDFL_ATTACHEDONLY)>=0 && absent.count==0,
        3,"no phantom connected pad");
    CHECK(!XInputOpen(&XDEVICE_TYPE_GAMEPAD_TABLE,2,0,nullptr) && GetLastError()!=0,
        4,"disconnected open fails");
    LegacyFixtureConnect(2,1); // only third native port
    DWORD added=0,removed=0;
    CHECK(XGetDeviceChanges(&XDEVICE_TYPE_GAMEPAD_TABLE,&added,&removed) &&
        added==4 && removed==0,5,"hotplug insertion mask");
    CHECK(!XGetDeviceChanges(&XDEVICE_TYPE_GAMEPAD_TABLE,&added,&removed) &&
        added==0 && removed==0,6,"change mask consumed once");
    Seen attached{};
    CHECK(manager->EnumDevices(4,capture,&attached,DIEDFL_ATTACHEDONLY)>=0 &&
        attached.count==1 && attached.instance.Data2==3,7,"original enum opens third port");
    IDirectInputDevice8* dev=nullptr;
    CHECK(manager->CreateDevice(&attached.instance,&dev,nullptr)==S_OK &&
        dev!=nullptr,8,"original manager CreateDevice");
    auto* pad=reinterpret_cast<CGamepad*>(dev);
    CHECK(pad==manager->gamepads[2] && pad->port==2 && pad->handle,9,"native port retained");
    DIDEVCAPS caps{};caps.dwSize=sizeof caps;
    CHECK(pad->GetCapabilities(&caps)==S_OK && caps.dwAxes==4 &&
        caps.dwButtons==12 && caps.dwPOVs==1,10,"legacy capabilities via real CGamepad");
    unsigned objects=0;
    CHECK(pad->EnumObjects(capture_object,&objects,0xffffffffu)==S_OK && objects==17,
        11,"original device object descriptions");
    CHECK(pad->SetDataFormat(&g_joystickDataFormat)==S_OK && pad->Acquire()==S_OK,
        12,"original DIJOYSTATE format");
    CHECK(pad->Poll()==S_OK,13,"neutral original poll");
    DIJOYSTATE state{};
    CHECK(pad->GetDeviceState(sizeof state,&state)==S_OK && centered(state),
        14,"neutral directinput state");
    CHECK(pad->GetDeviceState(sizeof state-1,&state)<0,15,"reject wrong record size");
    HANDLE event=CreateEventA(nullptr,FALSE,FALSE,nullptr);
    CHECK(event && pad->SetEventNotification(event)==S_OK,16,"real kernel event");
    LegacyFixtureMotion(2);
    XINPUT_STATE first{},same{};
    CHECK(XInputGetState(pad->handle,&first)==0 && XInputGetState(pad->handle,&same)==0 &&
        first.dwPacketNumber!=0 && same.dwPacketNumber==first.dwPacketNumber,
        17,"packet increments only on change");
    CHECK(pad->Poll()==S_OK && pad->GetDeviceState(sizeof state,&state)==S_OK,
        18,"motion through native legacy provider");
    CHECK(state.lX==32767 && state.lY==0 && state.rglSlider[0]==0 &&
        state.rglSlider[1]==32767 && state.rgdwPOV[0]==4500,
        19,"axes and POV through original Poll");
    CHECK(state.rgbButtons[0]==255 && state.rgbButtons[4]==255 &&
        state.rgbButtons[5]==255 && state.rgbButtons[6]==255 &&
        state.rgbButtons[7]==0 && state.rgbButtons[8]==0x80,
        20,"digital/analog mapping and threshold");
    CHECK(WaitForSingleObjectEx(event,0,FALSE)==WAIT_OBJECT_0 && pad->Poll()==S_OK &&
        WaitForSingleObjectEx(event,0,FALSE)==WAIT_TIMEOUT,21,"event on state change only");
    DIPROPRANGE rumble{};
    rumble.diph.dwSize=sizeof rumble;
    rumble.diph.dwHeaderSize=sizeof rumble.diph;
    rumble.diph.dwHow=DIPH_DEVICE;
    rumble.lMin=2500;rumble.lMax=7500;
    CHECK(pad->SetProperty(&g_rumbleProperty,&rumble.diph)==S_OK && pad->Poll()==S_OK,
        22,"original rumble property path");
    unsigned calls=0,left=0,right=0;
    LegacyFixtureRumble(2,&calls,&left,&right);
    CHECK(calls>0 && left==16383 && right==49151,23,"motor scaling and native port");
    const unsigned sent=calls;
    CHECK(pad->Poll()==S_OK,24,"repeat poll");
    LegacyFixtureRumble(2,&calls,&left,&right);
    CHECK(calls==sent,25,"no duplicate motor submission");
    LegacyFixtureConnect(2,0);
    CHECK(XGetDeviceChanges(&XDEVICE_TYPE_GAMEPAD_TABLE,&added,&removed) &&
        added==0 && removed==4,26,"hot unplug mask");
    CHECK(pad->Poll()<0 && WaitForSingleObjectEx(event,0,FALSE)==WAIT_OBJECT_0,
        27,"disconnect propagates failure and event");
    Seen gone{};
    CHECK(manager->EnumDevices(4,capture,&gone,DIEDFL_ATTACHEDONLY)>=0 && gone.count==0,
        28,"removed device not enumerated");
    LegacyFixtureConnect(2,1);
    CHECK(XGetDeviceChanges(&XDEVICE_TYPE_GAMEPAD_TABLE,&added,&removed) && added==4 &&
        pad->Poll()==S_OK,29,"reconnect existing original device");
    CHECK(pad->SetEventNotification(nullptr)==S_OK && CloseHandle(event),
        30,"close kernel event");
    const HANDLE handle=pad->handle;
    CHECK(pad->Release()==1 && manager->Release()==0 &&
        g_directInputCount==baseline,31,"original object reference teardown");
    LegacyFixtureRumble(2,&calls,&left,&right);
    CHECK(calls>sent && left==0 && right==0 && XInputPoll(handle)!=0,
        32,"native close stops motors and invalidates handle");
    CHECK(LegacyFixtureReads(2)>0 && LegacyFixtureReads(0)>0,
        33,"fixture reached native XAM boundary");
    jet2_core_log("JET2_LEGACY_INPUT PASS: real CDirectInput/CGamepad, XAM scripted boundary, caps, state, hotplug, motors, refcounts");
    return 0;
}
