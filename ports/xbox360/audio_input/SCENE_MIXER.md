# Scene, dialogue, mixer e lifecycle CRI

Scene e dialogue degli eventi contengono actor cues, voice tracks, soundList
e tempi delle pagine: tutti influenzano il suono. Xbox360EventScene.hpp
prevalida il formato e normalizza in una copia temporanea soltanto parole
numeriche LE. Il parser originale riempie le strutture native e mantiene
la gestione originale di memoria/nomi. Conserva stringhe e motionHeader
opachi (il codice li copia/libera, non li interpreta). Nella dialogue
corregge sul target il salto del byte dopo un marker $r e aggiunge sentinella
per l'ultimo byte della memcpy originale. PC invariato. Restano da
adattare i loader interni di modelli, texture, effetti e .bin evento.

Host mixer: sys::SoundThread imposta priorita XSDK +1, non 16 e senza
affinita arbitraria. Usa _beginthreadex→KernelCreateThread (API CPU),
stack 128 KiB target, CloseHandle a thread avviato. SDL stream riapre
dopo errore entro il prossimo controllo, errore GetQueued/PutData provoca
rilascio e avanzamento mute gia previsto, senza accumulare in coda dati
non scritti. 48k float nativi invariati. La mancata creazione thread
mixer viene propagata da DirectSoundCreate sul target.

CRI: StartADX controlla HostAdxReady prima di ADXT_Init; ShutdownAdx
ferma e attende cooperativamente i worker prima di ADXT_Finish, mantiene
i callback lock fino al termine di ADXT_Finish (che chiama gia SVM_Finish)
e poi finalizza. Se worker non termina, HostFatal invece di liberare
memoria ancora utilizzata. Nessun doppio SVM_Finish. Tutto target-only.

## Verifiche riproducibili

```bash
g++ -std=c++20 -Wall -Wextra -Werror ports/xbox360/audio_input/event_scene_test.cpp -o event_scene_test
./event_scene_test
gcc -std=gnu11 -Wall -Wextra -Werror -pthread -DJET2_XBOX360_TARGET \
    -Iports/xbox360/audio_input/adx_mock src/CRI/adx_mwin.c src/CRI/mw_lock.c \
    ports/xbox360/audio_input/adx_thread_test.c -o adx_thread_test
./adx_thread_test
g++ -std=gnu++20 -D__stdcall= -DJET2_XBOX360_TARGET -DJET2_AUDIO_HOST_TEST \
    -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -Ihost/posix -I/path/to/SDL-xenon/include \
    host/sound.cpp host/dsp56300.cpp host/spatial.cpp \
    ports/xbox360/audio_input/mixer_frame_test.cpp -o mixer_frame_test
./mixer_frame_test
g++ -std=c++17 -Wall -Wextra -Werror \
    -I/path/to/xsdk/include -I/path/to/SDL-xenon/include \
    host/xbox360/pads.cpp host/xbox360/sys_audio.cpp \
    ports/xbox360/audio_input/native_io_integration_test.cpp -o native_io_integration_test
./native_io_integration_test
```

Fixture scene/dialogue: attore con cue/voice, soundList e pagine con marker
adiacenti, nomi preservati, dati troncati rifiutati. Thread test linka
adx_mwin e mw_lock reali, API OS emulate con pthread mutex ricorsivi,
eventi auto-reset e worker, callback SVM sintetiche: verifica acquisizione
annidata, rilascio/restore al confine, timeout 3s reale, seconda richiesta
e stop/join/cleanup. Mixer test linka le tre unità reali senza device,
usa hook test-only con Buffer e Frame reali, controlla il regime PCM
native/LE stereo e 5.1 (numeri costanti sintetici). Mock OS per lock e
log; nessun DSP image o asset. Non prova qualità o dispositivo fisico.

Sintassi PASS per event_scene_test, adx_thread_test, adx_mwin con firme
XTL equivalenti, sound.cpp target test/desktop, mixer_frame_test,
sys_audio e io_integration_test con header veri. Runtime e link dei nuovi
test vanno eseguiti nel computer scrivibile/target (nessun GHA avviato).
