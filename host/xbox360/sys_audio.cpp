// Target Xbox 360: configurazione speaker e priorita mixer.
// Non apre il driver audio: SDL-xenon possiede gia il client xsdk.
#include "../posix/sys.h"
#include "../../ports/xbox360/audio_input/native_io.hpp"
#include <xsdk/thread.h>

bool sys::AskSoundDevice(SoundDevice& out) {
    jet2::xbox360::io::SpeakerLayout layout{};
    if (jet2::xbox360::io::query_speakers(layout)) {
        out = {layout.channels,layout.speakers,layout.headphones};
    } else {
        out = {2,0x3,false};
    }
    return true;
}

void sys::SoundThread() {
    // Il feeder SDL-xenon viene portato a +1 quando attende il kernel.
    // Anche il mixer ha una priorita moderata, non TIME_CRITICAL=16:
    // non deve affamare il feeder, i worker CRI o il gioco.
    // Nessuna affinity forzata finche non misuriamo il carico reale.
    (void)xsdk_thread_set_priority(XSDK_CURRENT_THREAD,1,nullptr);
}
