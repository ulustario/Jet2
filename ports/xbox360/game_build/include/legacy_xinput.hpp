// ABI logico XInput della prima Xbox usato dal wrapper MUSASHI.
// Inclusione dopo i tipi Win32/xtl; nessuna dipendenza dall'XInput 360.
#pragma once
#include <cstddef>
#include <cstdint>

#pragma pack(push,1)
struct XINPUT_GAMEPAD {
    WORD wButtons;
    BYTE bAnalogButtons[8];  // A B X Y Black White LT RT
    SHORT sThumbLX,sThumbLY,sThumbRX,sThumbRY;
};
struct XINPUT_RUMBLE { WORD wLeftMotorSpeed,wRightMotorSpeed; };
struct XINPUT_CAPABILITIES {
    BYTE SubType;
    WORD Reserved;
    union { XINPUT_GAMEPAD Gamepad; } In;
    union { XINPUT_RUMBLE Rumble; } Out;
};
#pragma pack(pop)
struct XINPUT_STATE { DWORD dwPacketNumber; XINPUT_GAMEPAD Gamepad; };
struct XINPUT_FEEDBACK_HEADER {
    DWORD dwStatus;
    std::uint32_t hEvent; // handle Xbox a 32 bit; zero se nessun evento
    BYTE Reserved[60];
};
struct XINPUT_FEEDBACK { XINPUT_FEEDBACK_HEADER Header; XINPUT_RUMBLE Rumble; };
static_assert(sizeof(XINPUT_GAMEPAD)==18);
static_assert(sizeof(XINPUT_CAPABILITIES)==25 && offsetof(XINPUT_CAPABILITIES,In)==3);
static_assert(sizeof(XINPUT_STATE)==24 && offsetof(XINPUT_STATE,Gamepad)==4);
static_assert(sizeof(XINPUT_FEEDBACK)==72 && offsetof(XINPUT_FEEDBACK,Rumble)==68);

extern "C" {
void __stdcall XInitDevices(DWORD,void*);
DWORD __stdcall XGetDevices(XPP_DEVICE_TYPE*);
BOOL __stdcall XGetDeviceChanges(const XPP_DEVICE_TYPE*,DWORD*,DWORD*);
HANDLE __stdcall XInputOpen(const XPP_DEVICE_TYPE*,DWORD,DWORD,const void*);
void __stdcall XInputClose(HANDLE);
DWORD __stdcall XInputPoll(HANDLE);
DWORD __stdcall HostInputGetState(HANDLE,XINPUT_STATE*);
DWORD __stdcall HostInputGetCapabilities(HANDLE,XINPUT_CAPABILITIES*);
DWORD __stdcall HostInputSetState(HANDLE,XINPUT_FEEDBACK*);
}
inline DWORD XInputGetState(HANDLE h,XINPUT_STATE* out) {return HostInputGetState(h,out);}
inline DWORD XInputGetCapabilities(HANDLE h,XINPUT_CAPABILITIES* out) {return HostInputGetCapabilities(h,out);}
inline DWORD XInputSetState(HANDLE h,XINPUT_FEEDBACK* in) {return HostInputSetState(h,in);}
