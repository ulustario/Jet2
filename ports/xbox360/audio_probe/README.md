# Prova nativa Xbox 360: audio SDL-xenon

Eseguibile autonomo, non avvia il gioco né richiede file/asset del gioco. Usa
l'adapter reale `host/xbox360/audio_output.hpp` e la stessa API di coda usata
da `host/sound.cpp`. Sei blocchi di 480 campioni per canale, 48 kHz, silenzio
con un solo impulso numerico a bassa ampiezza. Due prove: stereo e 5.1.

## Compilazione

Prerequisiti: toolchain xsdk PowerPC già installata, Git, Make, CMake >= 3.25,
Ninja, Python3. Checkout puliti:
- xsdk `https://github.com/xenosworks/xsdk` commit `6fc921789543ca47eb869419dfef9fac35912999`.
- SDL-xenon `https://github.com/xenosworks/SDL-xenon` commit `adb87a744ae056f1849718770cf198fa6c4899f9`.

```bash
bash ports/xbox360/audio_probe/build.sh /path/xsdk /path/xsdk-gcc /path/SDL-xenon /path/output
```

Lo script non riscarica né ricostruisce il compilatore: controlla le due
revisioni e usa `make build/libxsdk.a` (non `make all`, che include titoli e
test GPU). Configura SDL con solo audio abilitato e link statico, installa
gli header, l'archivio e le config CMake; costruisce il probe con
`SDL3::SDL3-static` e `xsdk_add_xex`. L'eseguibile è
`output/probe/jet2_audio_probe.xex`. Nessun Vulkan/shader/asset necessario;
libxsdk.a contiene altri oggetti del SDK ma il linker seleziona quelli usati.
Non si usa una SDL installata sul PC o il backend dummy.

Cache consigliata: toolchain esistente; `xsdk/build/libxsdk.a` e object file/
dipendenze SDK se giustificati dalle dimensioni; `output/sdl-install` (solo
archivio statico, header, file CMake, licenza). Chiave con SHA xsdk, SHA SDL,
versione toolchain, opzioni CMake audio-only. Non serve conservare
`output/sdl-build` né i file temporanei della toolchain. Lo script corrente
riconfigura e ricompila SDL se gli oggetti non sono disponibili; il job futuro
può saltare la fase SDL e usare direttamente il CMake del probe con
`-DSDL3_DIR=<sdl-install>/lib/cmake/SDL3` (verificando l'esatta cartella).
Il profilo SDL audio-only non è il profilo completo del futuro gioco.

## Esecuzione / verifica

Avviare l'XEX con Xenia Canary usando un driver audio emulato, anche senza
video. Non usare un backend APU che impedisca il progresso delle callback
e considerare un risultato FAIL utile, non equivalente a un successo audio.
In particolare un test che scade non prova che il codice sia corretto.
Il log del titolo `game:\jet2_audio_probe.log` e DbgPrint (attivato dal
programma) contengono:
- `JET2_AUDIO_PROBE_BEGIN`
- `JET2_AUDIO_PASS init-real-xsdk-driver`
- per ciascun 2/6 canali: formato source/device 48k, pausa, sei blocchi
  inseriti, byte di coda esatti (23040 / 69120), flush, ripresa, coda
  consumata entro 3 secondi, chiusura.
- `JET2_AUDIO_STATS` (diagnostica, non misura audio fisico).
- marker finale `JET2_AUDIO_PROBE_PASS failures=0`; in alternativa FAIL.

La seconda apertura dimostra anche che SDL ha rilasciato il client XSDK
unico del primo stream. Eventuale controllo automatico deve attendere il
marker finale, non solo il codice di uscita di Xenia. Un PASS prova
inizializzazione, formati, gestione della coda e riapertura in quel runtime,
non qualità, latenza o segnale analogico. Verifica audio fisico e carico
sostenuto su Xbox 360 reale ancora necessaria.

## Verifiche svolte

`bash -n build.sh` PASS. Sintassi C++17 con header SDL-xenon e XSDK reali,
`-Wall -Wextra -Werror -DSDL_BYTEORDER=4321` PASS sul compilatore host;
il define simula il risultato del preprocessor PowerPC a solo scopo di
controllo sintattico, non emula il processore. Il mock adapter precedente
rimane una verifica distinta. Nessuna cross-build o esecuzione XEX è stata
effettuata in questo passaggio (toolchain presente nella cache del runner,
non in questo ambiente read-only).
