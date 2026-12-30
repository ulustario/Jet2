// Target Xbox 360: sostituisce host/pads.cpp, mantenendo le sue API.
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include "../pad_state.h"
#include "../posix/sys.h"
#include "../../ports/xbox360/audio_input/native_io.hpp"

namespace io = jet2::xbox360::io;

namespace {
// Tutte le chiamate, come nell'unità SDL desktop, sono sul thread del gioco.
bool loaded = false, started = false;
}

// L'avvio dell'SDK è gestito dall'entry point; non inizializziamo SDL GAMEPAD.
// SDL_SetMainReady rimane necessario per gli altri sottosistemi, es. audio.
void pads::Load() {
    if (loaded) return;
    sys::Start();
    SDL_SetMainReady();
    loaded = true;
}

void pads::Start() {
    if (!loaded) Load();
    // L'assenza di controller non è un errore: Read verifica XAM ogni volta.
    started = true;
}
pads::State pads::Read(int port) {
    return started ? io::read_pad(port) : State{};
}
bool pads::Connected(int port) {
    return Read(port).connected;
}
int pads::PlayStation(int) {
    return 0; // pad nativo Xbox
}
bool pads::Rumble(int port, uint16_t left, uint16_t right) {
    return started && io::rumble(port,left,right);
}
void pads::End() {
    if (!started) return;
    // Anche se il titolo termina con un controller rimosso, proviamo a
    // fermare entrambi i motori su tutte e quattro le porte.
    for (int port=0; port<4; ++port) (void)io::rumble(port,0,0);
    started = false;
}

extern "C" int HostTouchShown(void) { return 0; }
extern "C" float HostKeyboard(void) { return 0.0f; }
