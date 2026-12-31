// Confine XAM con header xsdk effettivo, nessuna scrittura a g_inputs.
#include <xsdk/kernel.h>
#include <cassert>
#include <cstdio>
#include <initializer_list>
extern "C" int TitleMenuPadSet(unsigned);
extern "C" unsigned TitleMenuPadReads();
extern "C" unsigned TitleMenuPadButtons();
extern "C" unsigned TitleMenuPadPacket();
extern "C" int TitleLivePadStick(int);
extern "C" int TitleLivePadRawLY();
extern "C" uint32_t __wrap_XamInputGetState(uint32_t,uint32_t,INPUT_STATE*);
extern "C" uint32_t __wrap_XamInputSetState(uint32_t,uint32_t,const INPUT_VIBRATION*);
int main(){
    struct Expect { unsigned action;uint16_t buttons; };
    const Expect script[]={{0,0},{1,INPUT_GAMEPAD_START},{0,0},{1,INPUT_GAMEPAD_START},{0,0},
                           {2,INPUT_GAMEPAD_DPAD_DOWN},{0,0},{3,INPUT_GAMEPAD_DPAD_UP},{0,0},{1,INPUT_GAMEPAD_START},{0,0}};
    INPUT_STATE state{};
    assert(__wrap_XamInputGetState(4,0,&state)==ERROR_INVALID_PARAMETER&&__wrap_XamInputGetState(2,0,nullptr)==ERROR_INVALID_PARAMETER);
    for(unsigned port:{0u,1u,3u})assert(__wrap_XamInputGetState(port,0,&state)==ERROR_DEVICE_NOT_CONNECTED);
    unsigned packets=0;
    for(const auto e:script){
        assert(TitleMenuPadSet(e.action)&&__wrap_XamInputGetState(2,0,&state)==ERROR_SUCCESS);
        assert(state.packet_number==packets++&&state.gamepad.buttons==e.buttons&&TitleMenuPadButtons()==e.buttons&&TitleMenuPadPacket()==state.packet_number&&!state.gamepad.thumb_ly);
        assert(TitleMenuPadSet(e.action)&&__wrap_XamInputGetState(2,0,&state)==ERROR_SUCCESS&&state.packet_number==packets-1);
    }
    assert(TitleMenuPadPacket()==10&&TitleLivePadStick(24576)&&TitleMenuPadPacket()==11);
    assert(__wrap_XamInputGetState(2,0,&state)==ERROR_SUCCESS&&state.gamepad.thumb_ly==24576&&!state.gamepad.thumb_lx&&!state.gamepad.thumb_rx&&!state.gamepad.thumb_ry&&!state.gamepad.buttons&&!state.gamepad.left_trigger&&!state.gamepad.right_trigger);
    assert(TitleLivePadStick(24576)&&TitleMenuPadPacket()==11&&TitleLivePadRawLY()==24576&&!TitleLivePadStick(123));
    assert(TitleLivePadStick(0)&&TitleMenuPadPacket()==12&&!TitleLivePadRawLY()&&!TitleMenuPadSet(4));
    assert(__wrap_XamInputGetState(2,0,&state)==ERROR_SUCCESS&&!state.gamepad.thumb_ly&&state.packet_number==12&&TitleMenuPadReads()==24);
    const INPUT_VIBRATION motors{};
    assert(__wrap_XamInputSetState(2,0,&motors)==ERROR_SUCCESS&&__wrap_XamInputSetState(0,0,&motors)==ERROR_DEVICE_NOT_CONNECTED);
    std::puts("JET2_TITLE_LIVE_PAD_FIXTURE_HOST PASS: physical2 only, original menu 10 edges and LY24576/0 packet11/12");
}
