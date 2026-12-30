# Integrazione API host native, passo 2

Base: db084a525491a915ec1ac17de8771176e5646cc0. Estende l'adapter verificato in native_io.hpp.

* host/pad_state.h espone dichiarazioni comuni, senza dipendenze Windows. host/pads.h mantiene nomi, tasti, configurazione e supporto touch Android; host/pads.cpp resta intatto.
* host/xbox360/pads.cpp definisce **tutte** le funzioni pads (Load/Start/Read/Connected/PlayStation/Rumble/End) più HostTouchShown/HostKeyboard. Il lifecycle resta idempotente, non inizializza il sottosistema gamepad SDL, usa le porte XAM native 0..3, considera assenza di controller normale e riprova ogni lettura. End prova a fermare entrambi i motori di tutte le porte.
* host/xbox360/sys_audio.cpp implementa il simbolo sys::AskSoundDevice del mixer. Su dashboard stereo/5.1 restituisce rispettivamente 2/6 canali e maschera WAVEFORMATEXTENSIBLE; se l'SDK non sa rispondere, stereo è il layout operativo prudente (non una rilevazione verificata). In questo caso true evita che AskDevice interpreti erroneamente SDL-xenon (sempre 6 canali del driver) come fisico 5.1. Non è avviato un altro client audio.

## Selezione delle unità

Nel futuro target Xbox 360 includere host/xbox360/pads.cpp e host/xbox360/sys_audio.cpp al posto di host/pads.cpp e della definizione AskSoundDevice di sys_posix/sys_windows. Non linkare entrambe le unità desktop e target; gli altri simboli sys provengono dal layer piattaforma del port, in particolare sys::Start deve essere fornito lì. SDL_SetMainReady viene invocata una sola volta nella Load come nell'unità originale, anche se il controller non usa SDL, perché il mixer audio continua a usarla. L'entry point deve aver inizializzato xsdk prima del lifecycle; non apriamo o chiudiamo SDL qui. Il build.py attuale non ha ancora il target 360 completo: queste unità sono linkabili in isolamento, non ancora nel gioco. L'ordine di startup e gli altri simboli host richiedono integrazione target.

Il test mock del precedente adapter verifica già il mapping puro. Il nuovo test di integrazione richiama le API host reali, esercita lifecycle, disconnessione/riconnessione, order/shutdown, 4 porte, richiesta di rumble, output stereo/5.1 e fallback. Compilare i tre file separatamente con gli header effettivi XSDK e SDL-xenon:

```sh
g++ -std=c++17 -Wall -Wextra -Werror -I/path/to/xsdk/include -I/path/to/SDL-xenon/include \
  host/xbox360/pads.cpp host/xbox360/sys_audio.cpp ports/xbox360/audio_input/native_io_integration_test.cpp -o native_io_integration_test
./native_io_integration_test
```

Questo checkpoint: compilazione sintattica con header veri (XSDK 6fc9217895, SDL-xenon adb87a744a) e warning come errori PASS; runtime delle nuove API mock ancora da eseguire (ambiente subagent sola lettura). Niente asset reali, nessuna prova sonora o hardware. Il prossimo gate deve collegare realmente queste unità in un XEX di prova con sys::Start e SDL_SetMainReady forniti dal target; per il test fisico misurare hotplug/rumble su controller e audio speaker test sintetico. I problemi endian documentati in README.md restano da risolvere prima del mixer completo.
