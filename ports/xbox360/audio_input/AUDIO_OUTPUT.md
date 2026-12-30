# Uscita audio Xbox 360: stream SDL-xenon e dump RIFF

Il mixer Jet2 lavora già a 48 kHz, float nativi (480 campioni/canale per blocco).
Il target deve definire `JET2_XBOX360_TARGET`, compilare host/sound.cpp come prima,
selezionare host/xbox360/sys_audio.cpp al posto della funzione desktop di
enumerazione speaker e collegare SDL-xenon con il driver audio XSDK abilitato.

- `host/xbox360/audio_output.hpp`: inizializzazione SDL verificando il driver
  "xsdk"; stream su dispositivo fisico 48 kHz F32BE, 6 canali / 256 frame.
  SDL gestisce la conversione di canali quando il mixer è stereo; *non* si
  cambia la frequenza e *non* si byteswappa il mix. Il backend SDL-xenon
  `src/audio/xsdk/SDL_xsdkaudio.c` interleave→planar e gestisce il singolo
  client xsdk_audio. La modalità 7.1 viene limitata a 5.1 sul target.
  Un riavvio del dispositivo chiude lo stream prima di aprirne uno nuovo.
  Se formato o resume falliscono, si distrugge lo stream e il mixer conserva
  la modalità senza dispositivo già prevista, invece di fingersi operativo.
- `host/audio_wav.h`: header e campioni IEEE float del dump WAV diagnostico
  serializzati in LE, senza alterare la memoria del mixer o i dati inviati a
  SDL. Limite RIFF 32 bit verificato prima della scrittura. Nessun contenuto
  musicale incluso.
- PCM16: rimane nativo per ora. Audit mostra `CRI/mw_snd.c::mwDsTrns` scrive
  `Sint16` prodotti in RAM dal decoder via Lock, mentre
  `JSRF/Sound/TrtSoundXbox.cpp::WavInfo` e `MUSASHI/RiffReader.cpp`
  attraversano RIFF del disco. Serve distinguere esplicitamente le provenienze
  prima di cambiare PCM16, e normalizzare i metadati RIFF al caricamento.
  Non è corretta una conversione globale di tutti i buffer PCM16.

## Verifica riproducibile, mock SDL e valori numerici sintetici

```sh
g++ -std=c++17 -Wall -Wextra -Werror -I/path/to/SDL-xenon/include \
    ports/xbox360/audio_input/audio_output_test.cpp -o audio_output_test
./audio_output_test
g++ -std=c++20 -Wall -Wextra -Werror \
    ports/xbox360/audio_input/wav_endian_test.cpp -o wav_endian_test
./wav_endian_test
```

Sintassi controllata con gli header SDL-xenon effettivi per il mock e con
gli header Jet2 per `sound.cpp` (target guard definita) e il test WAV.
La prova mock non verifica il driver reale; manca ancora il link completo
della piattaforma, inclusi sys::SoundThread(), _beginthreadex, Windows shim
e SDL-xenon compilata per PowerPC. Verifica audio hardware rimane necessaria;
nessuna prova di audio reale o prestazione continua viene dichiarata.
