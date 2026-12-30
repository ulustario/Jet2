// Target Xbox 360: solo il rilevamento della configurazione audio.
// Non apre il driver audio: SDL-xenon è già proprietaria del client xsdk.
#include "../posix/sys.h"
#include "../../ports/xbox360/audio_input/native_io.hpp"

bool sys::AskSoundDevice(SoundDevice& out) {
    jet2::xbox360::io::SpeakerLayout layout{};
    if (jet2::xbox360::io::query_speakers(layout)) {
        out = {layout.channels,layout.speakers,layout.headphones};
    } else {
        // Il fallback SDL del mixer leggerebbe il formato fisso di 6 canali
        // e sceglierebbe 5.1 anche con una dashboard non interrogabile.
        // Riportiamo quindi il layout effettivo prudente, non una rilevazione.
        out = {2,0x3,false};
    }
    return true;
}
