# Probe mixer reale XEX e unità bootstrap audio/input

## Frame su PowerPC con thread/lock CPU reali

Il precedente audio_probe ha verificato apertura e consumo coda in
SDL-xenon. Questo secondo probe verifica il mixer software vero:
`host/sound.cpp::Frame`, `MixVoice`, decoder PCM con provenienza corretta,
DSP/spatial linkati, 48 kHz, stereo/5.1. Usa la stessa funzione test-only
HostAudioSyntheticFrame del test host; contiene solo valori numerici
costanti, non apre un dispositivo e non emette musica. Crea un worker
tramite KernelCreateThread, WaitForSingleObject, GetExitCodeThread,
CloseHandle del kernel Jet2 CPU reale, non mock. Il worker usa
sys::SoundThread nativo xsdk.

```bash
bash ports/xbox360/audio_probe/build_frame.sh \
  /path/xsdk /path/xsdk-gcc /path/sdl-install/lib/cmake/SDL3 \
  /path/Jet2-cpu /path/out-frame
```

CPU root deve essere il checkpoint `2be906c473362b129a85bbd86819023ab2de7bb5`
(`xbox360-wide-ownership`) o suo discendente. Lo script usa toolchain
e install SDL-xenon già preparati, non una seconda copia. Compila
kernel.cpp, sys_runtime/sys_paths, memory_services/memory_query_native,
memory_abi e wide_ownership dal CPU root. Unico hook game-only
HostMissionBuiltFreed provoca FAIL se raggiunto (probe non alloca
missioni); HostLog emette log XSDK. CMake separa il test dagli altri
audio_probe/pad_probe. L'eseguibile è `jet2_mixer_frame_probe.xex`.

Marker DbgPrint/Title Log:
- JET2_MIXER_FRAME_PROBE_BEGIN
- quattro JET2_MIXER_FRAME_PASS channels=2/6 order=little/native
- JET2_MIXER_FRAME_PROBE_PASS wait=0 worker=0 close=1
FALLIMENTO su valori errati, thread non terminato in 15 s o exit code
non nullo. Non equivale a verifica uscita audio fisica. Sintassi
dell'unità main con header reali PASS, script bash -n PASS; cross build
e Xenia da effettuare.

## Integrazione bootstrap

`ports/xbox360/audio_runtime.cmake` offre jet2_add_audio_runtime(target,
audio_root): host/sound.cpp, dsp56300.cpp, spatial.cpp, sys_audio.cpp,
native pads/input e music_local.cpp. Link SDL-xenon statico; aggiungere
una sola volta. Il layer CPU fornisce kernel e memoria, non duplicare
sys_posix/memory/stub. Se si linka libreria statica, lasciare che i
simboli game-level tirino i moduli necessari.

Le implementazioni game-level già nel sorgente merged:
- CreateSoundSystem: MUSASHI/CMGameSound8.cpp.
- StartADX, ShutdownAdx, FadeOutMusic, setMusic, ctor CTrtADXStreamManagerXbox,
  g_soundSystem: overlay CTrtADXStreamManagerXbox.cpp.
- ctor CTrtSoundXbox: SoundBankPlay.cpp; playSound: TrtSoundXbox.cpp.
- CreateInputManager/InputManager.cpp, CGamepad.cpp/CDirectInput8.cpp;
  InitInputs/readInput/DisarmButtons in PadHost, CRumble::Update in Rumble.
- HostInputGetState/GetCapabilities/SetState usati da xapi_names.cpp.

### Ponte controller per target locale

`host/xbox360/input.cpp` sostituisce host/input.cpp: niente port0 virtuale
per tastiera, apre solo porte XAM realmente presenti, converte pulsanti
e trigger nell'ABI XPad18 della prima Xbox, packet counter, hotplug,
deadzone originale Jet2, invert stick, feedback/rumbleresult. La 360 usa
LB/RB per White/Black; hint fisici corretti. API mouse/tastiera non
espongono input perché non disponibili; rete non attiva nel primo target
locale. La radio originale continua via CRI con dati locali del
giocatore; music_local.cpp non offre libreria musicale custom né file
inesistenti (il salvataggio ID custom assente usa il fallback originale).
Desktop host/input.cpp e host/music.cpp invariati.

Test host ponte API (XAM/SDL mock, native input/pads reali):
```bash
g++ -std=gnu++20 -D__stdcall= -Wall -Wextra -Werror \
    -Ihost/posix -I/path/xsdk/include -I/path/SDL-xenon/include \
    host/xbox360/input.cpp host/xbox360/pads.cpp \
    ports/xbox360/audio_input/native_input_bridge_test.cpp \
    ports/xbox360/audio_input/native_input_xam_mock.cpp -o native_input_bridge_test
./native_input_bridge_test
```
Sintassi delle tre unità verificata con header reali. Mock XAM deve
usare header XSDK senza conflitto con windows.h (unità separate); se
l'ordine include del test differisce dal toolchain reale, compilare le
unità singolarmente. Non si prova il controller fisico con mock.

Il manifest include sound_settings.cpp: HostSoundSetting/Set aggiorna g_options (volume e shuffle, validati), il gioco mantiene la sua persistenza nel save. Se bootstrap possiede gia queste API, usare l'opzione EXTERNAL_SETTINGS della funzione. Il menu output 360 espone Auto/Headphones/Stereo/5.1, converte `7.1` importato in 5.1; niente canali inesistenti. PC mantiene cinque opzioni.
