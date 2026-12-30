# Audio e controller per Xbox 360: confini e primo adapter

Base port: 6a4d39171a8700e4409e9aa548eeb9455a6cb05e.
Riferimenti sorgenti verificati:
- xsdk 6fc921789543ca47eb869419dfef9fac35912999: include/xsdk/audio.h, include/xsdk/kernel.h.
- SDL-xenon adb87a744ae056f1849718770cf198fa6c4899f9: src/audio/xsdk/SDL_xsdkaudio.c, src/joystick/xsdk/SDL_sysjoystick.c e include/SDL3/SDL_audio.h.
- Jet2 host/sound.cpp, host/spatial.cpp, host/pads.cpp, host/input.cpp e host/posix/sys.h.

## Audio: usare la pipeline esistente, non riscriverla

Il mixer Jet2 simula DirectSound/MCPX e il DSP56300, produce 480 campioni per canale (10 ms a 48 kHz), con SDL_AUDIO_F32 (endianness nativa). SDL-xenon già apre il client xsdk: 48 kHz, F32BE, 6 canali, 256 campioni per blocco, 8 frame avanti di default. SDL gestisce la differenza di block size e il mix interleaved→planar; il driver scrive direttamente float nativi big-endian nel frame xsdk. Nessuna conversione di frequenza per la sua uscita a 48 kHz. Non aprire anche xsdk_audio_open dall'host: il driver accetta un solo client.

La selezione Auto ha un'incompatibilità specifica: AskDevice in host/sound.cpp, se sys::AskSoundDevice non è implementato, interpreta SDL_GetAudioDeviceFormat (sempre 6 canali nel driver xsdk) come un dispositivo fisico 5.1. In realtà xsdk_audio_speakers legge la configurazione della dashboard. Il nuovo query_speakers restituisce 2/6 canali e maschera 0x03/0x3F da tradurre in sys::SoundDevice, non il formato interno SDL. Sul target, inizializzare stereo come default se la dashboard non risponde (non scegliere 5.1 dal formato fisso SDL). Niente 7.1 inizialmente; fare test di mappatura e livelli dei singoli canali su console. Riservare thread hardware al feeder (SDL_HINT_AUDIO_XSDK_HARDWARE_THREAD) dopo benchmark, senza privilegio TIME_CRITICAL alla cieca; xsdk_audio_next_frame alza il feeder a +1 di default. host/sound.cpp oggi usa _beginthreadex, Sleep, QueryPerformance*, EnterCriticalSection, InterlockedExchange e SetThreadPriority, ancora da fornire nel layer target. Monitorare underrun e fallimenti di Put/ResumeAudioStream; non dichiarare audio operativo basandosi sul solo avvio in Xenia.

Endian audio: il parser del blocco Xbox ADPCM in DecodeBlock legge predictor e nibble esplicitamente little-endian e l'ordine dei byte è già corretto. Sample per PCM16 legge SHORT nativo direttamente: distinguere PCM16 proveniente da file Xbox/risorse LE e PCM16 già prodotto da decoder ADX in RAM nativa prima di introdurre swap. I campioni ADX su disco sono BE; non scambiare indiscriminatamente il mix native F32. DownloadImage e ScratchWord in host/sound.cpp leggono DWORD dal blob effetto DSP con memcpy nativo: adattare i boundary file little-endian usando il toolkit comune del port; verificare anche la serializzazione del seed e delle parole di Lfsr, non lo stato DSP già nativo, e i get/set dinamici delle strutture di effetto. CaptureHeader/fwrite nativi produrrebbero WAV BE non valido: disabilitare il dump fino a implementare serializzazione RIFF LE. Nessun dato commerciale richiesto per i test.

## Controller

SDL-xenon già implementa XamInputGetState e XamInputSetState per 4 utenti, rilevamento/hotplug, mapping Xbox 360 e rumble. host/pads.cpp può essere mantenuto come fallback; però assegna slot al primo libero e converte i trigger SDL in 0..255, e il driver inverte Y con ~value mentre l'host usa -value (errore potenziale di un'unità). Il codice nuovo usa l'indice nativo XAM 0..3, i trigger uint8_t originali e gli assi Y positivi verso alto; non tocca la logica Xbox originale in host/input.cpp che costruisce XPad (analogici A/B/X/Y e Black/White, non un XInput struct). Il polling diretto evita conversioni inutili. Il bit Guide non fa parte dei 16 pulsanti di Jet2. Nella futura unità host/pads del target: Read/Connected/Rumble delegano all'adapter, PlayStation=0, End ferma i motori di ogni porta, Start/Load caricano lo strato piattaforma e SDL_SetMainReady se SDL rimane usata per l'audio. Verificare che input.cpp, log e replay non assumano layout PC su file. Non aggiungere queste funzioni agli oggetti desktop.

## Codice e validazione

host/pad_state.h isola la stessa enum Button e la stessa State senza windows.h, senza cambiare il layout o la logica desktop. native_io.hpp usa direttamente tipi e costanti delle intestazioni xsdk pin sopra, non replica i numeri del protocollo. Le funzioni pure sono constexpr; il test usa XSDK real headers e mock di XamInputGetState, XamInputSetState e xsdk_audio_speakers.

Compilazione host con warning come errori:
```sh
g++ -std=c++17 -Wall -Wextra -Werror -I/path/to/xsdk/include ports/xbox360/audio_input/native_io_test.cpp -o native_io_test
./native_io_test
```
In questo checkpoint la compilazione -fsyntax-only con header xsdk reali e static_assert ha dato esito positivo (sandbox sola lettura, nessun eseguibile host scritto). Il test runtime con mock è pronto, ma non ancora eseguito. Nessun accesso a hardware, nessuna compilazione gioco, nessuna prova sonora. Non sono ancora sostituiti host/pads.cpp né sys::AskSoundDevice del target, perché quest'ultimo non esiste nel sistema di build corrente. Prossimo gate: compilare/linkare l'adapter PowerPC con xsdk, test assenza controller e configurazione stereo/5.1 su Xenia; pad reale, rumble e audio sulla console per la validazione finale.
