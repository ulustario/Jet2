# Provenienza PCM16 e metadati RIFF: Xbox 360

Il contenuto DirectSound sul disco e little-endian. Il decoder ADX, invece,
produce `Sint16` nativi in memoria. La distinzione non si puo indovinare
dal tag PCM o dal numero di canali.

- `src/CRI/mw_snd.c` (overlay del sorgente Jet2Decomp, stesso comportamento
  desktop): in `mwlDsSetupBuf` il buffer e dichiarato nativo al mixer, subito
  dopo la creazione e prima del play. `mwDsTrns` scrive realmente campioni
  via memcpy o `mwlDsCopy1/2` con assegnazioni di Sint16; nessuna modifica
  al decoder, clock, ordine dei canali o codice thread CRI.
- `host/sound.cpp` su JET2_XBOX360_TARGET: PCM16 DirectSound ha ordine LE
  predefinito; il solo produttore ADX sopra lo marca nativo. Il lettore
  `audio_pcm.h` usa accessi sicuri anche disallineati e non cambia i byte
  nel buffer. ADPCM continua il decode gia LE. Il mixer e l'uscita SDL
  restano float nativi a 48 kHz. Su desktop non cambia la lettura PCM.
- `src/MUSASHI/RiffReader.cpp` (overlay): normalizza header chunk RIFF,
  FourCC LIST/RIFF, WAVEFORMATEX e i due offset del primo loop smpl in RAM,
  senza mutare i file o il payload. Verifica tag/dimensione extra format e
  decodifica l'eventuale samples-per-block per Xbox ADPCM.
- Ancora aperto: il container dei banchi `WavInfo::WavInfo` in
  TrtSoundXbox.cpp legge metadati file in forma nativa e necessita un
  adattamento distinto (offset, tabelle, loop, dimensioni). Il loader
  completo e il flusso di callback/thread ADX devono essere verificati nel
  vero XEX del gioco; non dichiariamo l'audio giocabile.

## Test sintetici
```bash
g++ -std=c++20 -Wall -Wextra -Werror ports/xbox360/audio_input/pcm_order_test.cpp -o pcm_order_test
./pcm_order_test
g++ -std=c++20 -Wall -Wextra -Werror ports/xbox360/audio_input/riff_metadata_test.cpp -o riff_metadata_test
./riff_metadata_test
```
Sintassi dei due test e host/sound.cpp con/senza macro target PASS; overlay
MUSASHI/CRI non ancora compilati nell'ambiente merged game target.
Nessun asset esterno o musicale. Nessun ricampionamento nuovo.

## Prova controller reale

`ports/xbox360/audio_probe/build.sh` produce anche `jet2_pad_probe.xex`
(link SDK soltanto). Campionamento passivo di quattro porte, quattro
letture per porta; invalid/disconnesso deve essere neutrale. Log DbgPrint:
`JET2_PAD_CONNECTED_MASK` con bit delle porte presenti,
`JET2_PAD_PHYSICAL_SKIP` se nessuna presente,
`JET2_PAD_PROBE_PASS`/FAIL. Non attiva il rumble, non genera input e non
dichiara funzionamento fisico se non c'e un controller. Sintassi con
header XSDK reali PASS; esecuzione ancora da fare.
