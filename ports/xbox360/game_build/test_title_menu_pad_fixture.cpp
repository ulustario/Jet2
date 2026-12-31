// Test host della sola fixture al confine XAM, con header SDK reale.
#include <xsdk/kernel.h>
#include <cassert>
#include <cstdio>
extern "C" int TitleMenuPadSet(unsigned);
extern "C" unsigned TitleMenuPadReads();
extern "C" unsigned TitleMenuPadButtons();
extern "C" unsigned TitleMenuPadPacket();
extern "C" uint32_t __wrap_XamInputGetState(uint32_t,uint32_t,INPUT_STATE*);
extern "C" uint32_t __wrap_XamInputSetState(uint32_t,uint32_t,const INPUT_VIBRATION*);
int main(){
    struct Expect { unsigned action;uint16_t buttons; };
    const Expect script[]={{0,0},{1,INPUT_GAMEPAD_START},{0,0},{1,INPUT_GAMEPAD_START},{0,0},
                           {2,INPUT_GAMEPAD_DPAD_DOWN},{0,0},{3,INPUT_GAMEPAD_DPAD_UP},{0,0}};
    INPUT_STATE state{};
    assert(__wrap_XamInputGetState(4,0,&state)==ERROR_INVALID_PARAMETER);
    assert(__wrap_XamInputGetState(0,0,nullptr)==ERROR_INVALID_PARAMETER);
    for(unsigned port=1;port<4;++port)
        assert(__wrap_XamInputGetState(port,0,&state)==ERROR_DEVICE_NOT_CONNECTED);
    unsigned packets=0;
    for(const auto e:script){
        assert(TitleMenuPadSet(e.action)&&__wrap_XamInputGetState(0,0,&state)==ERROR_SUCCESS);
        assert(state.packet_number==packets++&&state.gamepad.buttons==e.buttons&&TitleMenuPadButtons()==e.buttons&&TitleMenuPadPacket()==state.packet_number&&
               !state.gamepad.left_trigger&&!state.gamepad.right_trigger&&
               !state.gamepad.thumb_lx&&!state.gamepad.thumb_ly&&!state.gamepad.thumb_rx&&!state.gamepad.thumb_ry);
        assert(TitleMenuPadSet(e.action)&&__wrap_XamInputGetState(0,0,&state)==ERROR_SUCCESS&&
               state.packet_number==packets-1);
    }
    assert(!TitleMenuPadSet(4)&&TitleMenuPadReads()==18);
    const INPUT_VIBRATION motors{};
    assert(__wrap_XamInputSetState(0,0,&motors)==ERROR_SUCCESS);
    assert(__wrap_XamInputSetState(1,0,&motors)==ERROR_DEVICE_NOT_CONNECTED);
    std::puts("JET2_TITLE_MENU_PAD_FIXTURE_HOST PASS: only port0, Start and D-pad, exact packet changes");
}
