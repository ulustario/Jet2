// Prova reale XAM senza richiedere pulsanti, senza movimento dei motori.
#include "../audio_input/native_io.hpp"
#include <xsdk/log.h>
#include <xsdk/thread.h>

namespace io=jet2::xbox360::io;
namespace {
bool neutral(const pads::State& s) {
    return !s.connected && !s.buttons && !s.lt && !s.rt && !s.lx && !s.ly && !s.rx && !s.ry;
}
}
int main() {
    xsdk_log_set_dbgprint(true);
    xsdk_log_write("JET2_PAD_PROBE_BEGIN");
    bool valid=neutral(io::read_pad(-1)) && neutral(io::read_pad(4));
    unsigned seen=0;
    for(int tick=0;tick<4;++tick) {
        for(int port=0;port<4;++port) {
            const auto s=io::read_pad(port);
            if(s.connected) {
                seen|=1u<<port;
                xsdk_log_write("JET2_PAD_PORT %d buttons=0x%04x lt=%u rt=%u axes=%d,%d,%d,%d",
                    port,unsigned(s.buttons),unsigned(s.lt),unsigned(s.rt),int(s.lx),int(s.ly),int(s.rx),int(s.ry));
            } else if(!neutral(s)) {
                valid=false;
            }
        }
        // Campionamento ripetuto e passivo; nessuna richiesta di intervento.
        xsdk_thread_sleep(10);
    }
    xsdk_log_write("JET2_PAD_CONNECTED_MASK 0x%x",seen);
    if(!seen) xsdk_log_write("JET2_PAD_PHYSICAL_SKIP no controller connected");
    // PASS non promette hardware fisico: solo chiamate XAM/neutralita delle porte.
    xsdk_log_write("JET2_PAD_PROBE_%s",valid?"PASS":"FAIL");
    return valid?0:1;
}
