# Audio init, mappa di link reale per il main 870b0b1

Il CMake di bootstrap definisce l'archivio gioco prima degli archivi
host. Il gate init va aggiunto DOPO questi ultimi (non ricompilare o
duplicare host/sound.cpp):
```cmake
jet2_add_game_audio_init_probe(jet2_game_audio_init_probe
  PREPARED "${JET2_PREPARED}" REPO "${JET2_REPO}"
  AUDIO jet2_game_audio HOST_AUDIO jet2_360_host_audio
  RUNTIME jet2_game_core jet2_360_native_services
          jet2_360_host_renderer jet2_360_gpu ${JET2_BOOTSTRAP_LIBRARIES})
```
Il renderer deve contenere il timer lazy pre-init reale del checkpoint
274d8668. Non aggiungere main Jet2.cpp al probe. Se il linker richiede ulteriori
oggetti reali, risolvere ciascun simbolo, senza definizioni fittizie.
Il probe chiama lo stesso StartADX/ShutdownAdx/ADXT_Create/Destroy del gioco.

## Provenienza simboli

| Simboli richiesti | Implementazione concreta nel gruppo |
|---|---|
| CreateSoundSystem, CMGameSound8, g_libraryObjectCount | MUSASHI/CMGameSound8.cpp, SoundSystemFactory.cpp, SoundFactoryFunctions.cpp |
| OpenStream, CreateMemStream, stream RIFF/file | MUSASHI/StreamFactoryEntries.cpp, StreamFactory.cpp, FileStream.cpp, CMemStream/MemStreamFactory/MemStreamEntryPoints, CWindowedStream, LoopingStream, RiffReader/RiffFactory/EntryPoints |
| Event/COM factory, event groups | MUSASHI/EventFactory.cpp, EventFactoryCreate.cpp, EventEntryPoints.cpp, Event.cpp, CEventGroup.cpp, AlertableThreadEvents.cpp; alias QueryInterface nativi a cura build/core |
| CreateInputManager, g_joystickDataFormat, controller | MUSASHI/InputManagerFactory, InputManager, CMGameInput8, CGamepad, CDirectInput8/Factory, InputEntryPoints, CInputDevice/Tracker, DeviceObject, Controller, CControllerItem, InputStateTables (se già core dedup) |
| g_soundSystem, StartADX, ShutdownAdx, setMusic | overlay JSRF/Sound/CTrtADXStreamManagerXbox.cpp |
| CTrtSoundXbox, playSound, WavInfo | JSRF/Sound/SoundBankPlay.cpp, TrtSoundXbox.cpp e relative unità, loader endian già adattato |
| ADXT_Init/Finish, ADXT_Create/Destroy, ADXRNA | CRI adx_xb, adx_tlk, adx_tlk2, adx_rnas, mw_rna, mw_snd; forwarder firma reale PPC |
| wxCi/CVFS, ADXSTM, read, callback e teardown | CRI wxci, cri_cvfs, wxci_dev, adx_stmc, adx_wxfic; file via HostCreateFile e kernel reale |
| SVM, lock e thread ADX | CRI svm, adx_mwin, mw_lock, adx_crs; kernel reale CreateThread, ExitThread, Event, Sleep, CriticalSection |
| DirectSoundCreate, IDirectSoundBuffer_*, mixer PCM e DSP | host/sound.cpp, dsp56300.cpp, spatial.cpp, host/xbox360/sys_audio.cpp, SDL-xenon statico |
| HostInputGetState/GetCapabilities/SetState, XGetDevices, XInputOpen/Close/Poll, HostMusicSkip | host/xbox360/input.cpp e pads.cpp; XAM fisico via native_io, aliases host/xapi_names.cpp |
| HostCustomMusic*, impostazioni audio | host/xbox360/music_local.cpp (funzione custom desktop disattivata offline), sound_settings.cpp, g_options del renderer |
| HostCreateFile, GetFileSize, KernelReadFile, HostLogLine/HostLog/Fatal/Event | jet2_360_native_services (host/files, kernel, native diagnostics CPU 9bd779a1), no duplicate fixture |
| HostGameSeconds, HostFast, D3DDevice_BlockUntilVerticalBlank | host/device.cpp native renderer, timer reale (274d8668) e display hardware nel gioco |
| IID_IUnknown/IClassFactory/GUID_NULL | guid.cpp game core reale |

## Limiti verificati / irrisolti

- Run 52770368316: compilatore PowerPC CRI e XEX codec ADX riusciti; XEX WXCI
  reale link riuscito; archivio C++ audio/input non riuscito (step108);
  Frame mixer regressione compile fallita (step74) dopo precedente PASS.
  Codec numerico e WXCI reale sono poi entrambi PASS su Xenia (run
  52770368316, marker JET2_ADX_CODEC_SYNTHETIC_PASS e JET2_WXCI_NATIVE_PROBE_PASS rc=0,
  exit 0). Il job log completo non era ancora disponibile via connector
  (Transport closed). Non dichiarare l'archivio gioco linkato prima dei log e fix.
- Il boot init integrato non è ancora eseguito. Le prove precedenti 48 kHz
  SDL, mixer e mapping controller sintetico sono separate. Le correzioni
  successive del ciclo ADXT/ADXRNA richiedono un nuovo build e nuova prova.
- La query compatibilità `XGetAudioFlags` in host/files e
  `IDirectSound_GetSpeakerConfig` in host/sound riportano ancora 0; in
  MUSASHI il primo è solo memorizzato in CMGameSound8.audioFlags, secondo
  inoltrato dalla vtable e nessun caller gioco individuato. Non è il
  meccanismo reale output: sys::AskSoundDevice/XAM e mixer forniscono il
  comportamento 48 kHz stereo/5.1. Non inventare codici Xbox non verificati.
- Le funzioni opzionali desktop online/custom sono disabilitate; non
  costituiscono un requisito del gioco originale. Nessun asset del gioco
  è necessario ai probe. Le risorse legittime locali serviranno per
  verificare playback/voce/effetti reali, non vengono distribuite.
