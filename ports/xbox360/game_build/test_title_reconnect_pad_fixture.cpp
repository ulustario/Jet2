#include <xsdk/kernel.h>
#include <cassert>
#include <cstdio>
extern "C" int TitleMenuPadSet(unsigned);
extern "C" int TitleReconnectSet(int);
extern "C" int TitleReconnectConnected();
extern "C" unsigned TitleMenuPadPacket();
extern "C" uint32_t __wrap_XamInputGetState(uint32_t,uint32_t,INPUT_STATE*);
int main(){
 INPUT_STATE s{};
 for(unsigned p=0;p<4;++p)assert(__wrap_XamInputGetState(p,0,&s)==(p==2?ERROR_SUCCESS:ERROR_DEVICE_NOT_CONNECTED));
 assert(TitleReconnectConnected()&&TitleMenuPadPacket()==0);
 assert(TitleReconnectSet(0)&&!TitleReconnectConnected()&&TitleMenuPadPacket()==1);
 assert(__wrap_XamInputGetState(2,0,&s)==ERROR_DEVICE_NOT_CONNECTED);
 assert(TitleReconnectSet(0)&&TitleMenuPadPacket()==1&&!TitleReconnectSet(2));
 assert(TitleReconnectSet(1)&&TitleReconnectConnected()&&TitleMenuPadPacket()==2);
 assert(__wrap_XamInputGetState(2,0,&s)==ERROR_SUCCESS&&s.packet_number==2&&!s.gamepad.buttons);
 assert(TitleMenuPadSet(1)&&__wrap_XamInputGetState(2,0,&s)==ERROR_SUCCESS&&s.gamepad.buttons==INPUT_GAMEPAD_START&&s.packet_number==3);
 assert(TitleMenuPadSet(0)&&__wrap_XamInputGetState(2,0,&s)==ERROR_SUCCESS&&!s.gamepad.buttons&&s.packet_number==4);
 std::puts("JET2_RECONNECT_XAM_HOST PASS physical2 disconnect/reconnect/fresh Start and packet identity");
}
