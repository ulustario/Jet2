# Evento .dat e worker CRI per Xbox 360

## Catena esterna audio dell'evento

Xbox360EventDat.hpp identifica i dodici descrittori top-level linkati
da offset LE, verifica progressione, bounds e il count del banco
seguente il dodicesimo. L'overlay EventFiles.cpp (solo macro target)
usa questi offset per chiamare i lettori originali e consegna il
puntatore corretto ad AddWavInfo. Non modifica i byte del file; evita
letture top-level native dei next. Le strutture interne di scena,
dialoghi, modelli, texture ed effetti, e il successivo .bin, richiedono
ancora adattamento endian separato. Non è un evento completamente
funzionante; un test sul helper non convalida i lettori interni.

```bash
g++ -std=c++20 -Wall -Wextra -Werror ports/xbox360/audio_input/event_dat_test.cpp -o event_dat_test
./event_dat_test
```

## Worker CRI ADX

Su Xbox 360 lo shim CPU ha verificato CreateThread(CREATE_SUSPENDED) e
ResumeThread una volta all'avvio, ma non SuspendThread asincrono.
Il worker safe che girava a vuoto non serve con lock ricorsiva.
L'overlay target di adx_mwin.c usa due eventi auto-reset (wake e ack),
rimuove la sospensione asincrona e il busy-wait di 200 milioni di giri.
Due worker vsync e un worker idle continuano a chiamare gli stessi
server; non cambia il codec o il contenuto PCM, né la frequenza di
stream. La lock ADX è condivisa anche dall'idle; un kick prima della
wait resta pendente, wake multipli coalescono. Il callback border
rilascia/riacquisisce tutte le lock del richiedente e attende fino a
3 secondi; non attribuisce un ack tardivo alla richiesta pendente.
mw_lock.c usa l'effettivo owner e livello, non la priorità 15 del
sistema originale, per ForceUnlock sul target.

Avvio thread usa entrypoint DWORD(void*) con firma coerente, controlla
creazione/avvio parziali e limita attese di errore a 3 s per worker.
Non ripete l'inizializzazione se restano worker parziali. Su PC il codice
originale resta intatto. Mancano ancora verifica completa del lifecycle,
test concorrente reale con server ADX e integrazione nel XEX del gioco;
il monitoraggio regressione va fatto con dati sintetici o risorse della
propria copia locale, non dati pubblicati in CI.

```bash
gcc -std=c11 -Wall -Wextra -Werror ports/xbox360/audio_input/adx_wake_test.c -o adx_wake_test
./adx_wake_test
```

Sintassi PASS per test evento, test mock eventi C, unità adx_mwin.c target
con dichiarazioni XTL equivalenti estratte dall'header (non una build
completa del gioco). Il mock dimostra l'uso auto-reset, kick prima
dell'attesa, coalescing, ack reset e cleanup di allocazione parziale.

## Asset locali (nessun dato nel repository)

Jet2 desktop usa `host/files.cpp::HostCreateFile` / TranslateRead:
D: punta alla cartella dati estratti dalla ISO propria dell'utente,
`JSRF_DATA` o game/Media; Z: alla cache, T:/U: al salvataggio.
CTrtSoundXbox apre D:\Media\Sounds\dsstdfx.bin (DSP); i banchi SE
dalla cartella Media/Sounds/SE. FileManager::BeginReadFromPath usa
CreateFile/ReadFile/VirtualAlloc e FinalizeRead, WavInfo valida i
metadati nel buffer. CTrtADXStreamManagerXbox chiama ADXT_StartFname
per gli stream; CRI wxci usa CreateFile/ReadFile tramite il layer host.
HostStreamFrames usa già byte BE dell'header ADX. Il percorso console
da integrare nel file mapping globale è D:\Media\... → game:\Media\...
(o root dati configurata), con Z: e T:/U: separati, non una nuova
directory musica o ISO inclusa nell'XEX.

Usare esclusivamente file estratti dalla copia del gioco del giocatore
e trasferiti manualmente nel dispositivo locale insieme alla XEX; non
metterli in GitHub, cache, artifact, release o job CI. Le verifiche
standalone usano solo silenzio/impulsi e fixture numeriche. Non vengono
scaricati, cercati o riprodotti file musicali esterni.
