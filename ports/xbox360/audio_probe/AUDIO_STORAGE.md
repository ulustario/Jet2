# Audio storage/settings XEX sul bridge CPU reale

Probe indipendente da Frame e dallo storage_probe CPU (le cartelle dati
e save sono cache statiche nel processo). Usa una checkout CPU contenente
il checkpoint storage `3529977d967d95f2b3850407c829141406151e21` o discendente,
toolchain e SDL-xenon statici già preparati.

```bash
bash ports/xbox360/audio_probe/build_storage_audio.sh \
  /path/xsdk /path/xsdk-gcc /path/sdl-install/lib/cmake/SDL3 \
  /path/Jet2-cpu-storage /path/out-audio-storage
```

Link reale: host/files.cpp (HostStreamFrames, HostDiscFileWhole/Free),
host/posix/kernel.cpp e servizi CPU storage/memoria/ownership; host
sound/DSP/spatial e sound_settings reali. Marker finale DbgPrint:
`JET2_AUDIO_STORAGE_PROBE_PASS code=0`, o FAIL con codice distinto.

- Crea **solo** una nuova cartella game:/jet2_audio_storage_probe,
  rifiuta directory esistente, JSRF_DATA/SAVE puntano alla fixture.
- ADX header sintetico 16 byte senza dati compressi: 48000 Hz, 96000
  campioni. Verifica D:/A: tramite HostStreamFrames=121 tick; rifiuta
  header troncato o file mancante. HostDiscFileWhole restituisce stessi
  byte via memoria virtuale vera.
- RIFF diagnostico F32 6 canali, 48k, un frame di zeri: header/payload LE
  verificati, WaveBank::riff legge i metadati senza modificare dati.
- Impostazioni audio native verificate: valori iniziali -1, clamp volume
  0..100 e shuffle 0..2, quattro modalità output, 7.1 importato → 5.1.
- Elimina solo i tre file creati e le proprie directory. Nessun input da
  disco gioco, niente musica/asset esterni, nessuna CI con dati proprietari.

Sintassi unità con header veri e bash -n PASS. Link/runtime XEX da
effettuare sul runner autorizzato, non sono stati avviati job.

## Riduzione dipendenze bootstrap
Il port locale non richiede HostStreamModelled di rete per simulare la
durata delle tracce: usa il decoder reale ADX. InWorld() è false sul
target offline e il test-hook HostScreen desktop non è chiamato.
La musica originale usa i percorsi esistenti Media/Z_ADX (stream) e
Media/Sounds (DSP e SE), che il bridge CPU traduce dal D: virtuale alla
cartella legittima locale del giocatore. Non si aggiungono file
musicali né si sostituiscono tracce. Su PC restano i percorsi originali.
