# Audio e controller Xbox 360 — stato del port

**Obiettivo:** comportamento equivalente all'Xbox originale, stabile, offline.
Uscita PCM nativa 48 kHz, stereo/5.1; niente ricampionamento se il flusso è
già a 48 kHz. Il port non contiene e non scarica le risorse commerciali del
gioco: le prove usano dati sintetici e le risorse originali, quando serviranno,
rimarranno nella copia legittima locale del proprietario.

## Risultati realmente verificati

| Prova | Risultato e riferimento |
|---|---|
| Ponte controller Xbox originale → XAM Xbox 360 | mapping sintetico e configurazione speaker PASS; integrazione `db084a525491a915ec1ac17de8771176e5646cc0`, run [52758167683](https://github.com/ulustario/Jet2/actions/runs/52758167683) riuscito. L'uso di controller fisici con vibrazione resta da verificare sulla console. |
| Mixer software reale con worker PowerPC | Xenia PASS: valori PCM sintetici sinistro 0,0625, destro −0,03125; stereo/5.1, sorgenti LE e native, avvio/join/close del thread. Run [52766365531](https://github.com/ulustario/Jet2/actions/runs/52766365531), job 163321320102. |
| Apertura/accodamento/chiusura SDL-xenon | Xenia PASS stereo e 5.1 a 48 kHz, run 52766365531 job 163321315990 e run [52770368316](https://github.com/ulustario/Jet2/actions/runs/52770368316) job 163339964739. Il suono fisico HDMI/analogico non è ancora collaudato. |
| Controller nativo | Xenia probe PASS, run 52766365531 job 163321316064 e 52770368316 job 163339964567; assenza controller gestita senza inventare una porta connessa. |
| Storage audio e impostazioni | Xenia PASS, run 52770368316 job 163339968156: header ADX sintetico 48 kHz, file RIFF numerico, percorsi locali D:/A:, file troncato/mancante, impostazioni uscita. |
| Codec ADX vero | PowerPC XEX e Xenia PASS, marker JET2_ADX_CODEC_SYNTHETIC_PASS, run 52770368316 artefatto 18249487488. Header, loop numerici, campioni sintetici e fine stream, non musica. |
| WXCI vero + storage | PowerPC XEX e Xenia PASS rc=0 exit 0, marker JET2_WXCI_NATIVE_PROBE_PASS, run 52770368316 artefatto 18249367981. |
| Conversioni DSP/PCM | test host UBSan e prove sintetiche documentate: DSP scratch/image LE, origine PCM16 LE/native, RIFF; checkpoint `66ac77eb48d85480c3e3781af0947e951478980f`, `12afa63db49308c2f972682d87041062ed2cc643`. L'immagine DSP effettiva del gioco e le prestazioni sulla console non sono ancora validate. |

## Sviluppo completato negli archivi

- Driver controller e scelta diffusori nativi: `8d2d5ee252824fefb56fe4ff01c958e6f03a97ab`,
  `5a189a8d30a2c6e89bd638c547291258ed763d34`; host/XAM reali.
- Output SDL 48 kHz, PCM stereo/5.1 senza ricampionamenti aggiunti:
  `592a72694e1e3fdfb8b0fdb67d5f9e3e5a129aae`, probe
  `1bdc33de00e9ac3ae2394b9f87f84d25a4da2ed0`.
- Banchi WAV, metadati LE, letture limitate e payload originale:
  `edfd520b5bdc8b47036765899400216b69627caa`.
- Evento DAT, scene/dialogue reali (copia temporanea normalizzata, non PCM
  modificato), event wake e lock cooperativi:
  `9ca02b0fcd83197ee0d2187540a0f74d3dcaa49a`,
  `16f9eaac269f67590f6e72642aeae2b70d58e203`.
- Probe mixer vero e layer host audio/input condiviso:
  `8bf4f98340cb71691eccf048bad9737571119599`.
- WXCI native worker, sector EOF e file locale:
  `fe5bd7b039df22b12a79c365522c57c8de0e6c65`; middleware reale, manifest
  C/CPP e commons PPC32: `4eac65989f7f1c7e13bb3c7568e8f0a18db374a2`;
  ABI C e layout oggetti CRI: `e77b2f5608c1507fef21e9f8a27841d3a3e84a4b`.
- Callback CVFS, cache miss normale, chiusura e riapertura:
  `a95a21d589a0f1f0b68337d6b80cfe1179db2514`; gruppo sorgenti input/stream
  e runtime diagnostic reale: `bc7ea3e1c5ea26cec3260b7c3d102cbb11c4aa0b`.
- Forwarder ADXRNA reali (l'x86 usava salti senza prototipi, su PPC perderebbe
  argomenti e ritorni), init/teardown oggetti:
  `58209f429765e10716422723096e1a80f48bde8e`; refcount CVFS bilanciato e
  mancata apertura file con singolo unlock: `6d10cb0f8924fcd126f1b194a666ed86d9a06c0e`.
- Probe di init audio del gioco usa gli stessi archivi del main e la
  temporizzazione renderer reale: `f59a1618d9f112d6c0b06a8e327aa75369d43748`.
  Mappa simboli e conferme Xenia aggiornate in `AUDIO_INIT_LINK_MAP.md`
  checkpoint `1fef0359dd7a1dcabd6d5c1dbdffb2fc707689b7`.
- Correzione layout C++ nativo: `native32_audio.py` rimuove soltanto i
  controlli di offset privati VC7/STL negli oggetti CSoundBuffer/CStreamSound,
  mantiene controlli delle strutture gioco/DSound PPC32 e blocco DSP
  contiguo, riprende le correzioni HRESULT già usate da Jet2 Windows/Linux.
  Test trasformazioni su sorgenti originali PASS; compilazione PPC ancora
  da verificare. Manifest include UninitCopySoundBlock originale overlay.

## Stato aperto, non ancora dichiarato risolto

1. Il run 52770368316 ha fallito la compilazione dello step 108 (archivio
   C++ audio/input del gioco) e dello step 74 (regressione Frame mixer).
   Il log completo non era disponibile al connector; nel prossimo ciclo
   vengono salvati registri testuali separati. La precedente esecuzione
   del mixer resta valida per la revisione testata, non certifica l'ultima.
2. Integrare l'ABI C++ condivisa del target (tipi XTL/Win32 reali forniti dal
   gruppo build/CPU), la correzione layout audio e gli alias factory
   verificati. Non sostituire i simboli mancanti con implementazioni finte.
3. Eseguire il nuovo probe `jet2_game_audio_init_probe`: due cicli
   `CreateSoundSystem → StartADX → ADXT_Create/Destroy → ShutdownAdx`,
   heartbeat dei worker reali, errore controllato su nome file vuoto,
   chiusura e ripartenza. Marker atteso JET2_AUDIO_GAME_INIT_PASS rc=0.
   Richiede renderer vero e timer lazy pre-init (checkpoint renderer
   `274d86681ae66db01ff5aa97bc7c05b9aebb8aa9`), servizi nativi e SDL-xenon.
4. Verificare musica/voce/effetti con la copia legittima locale, timing
   audio e video, memoria e CPU sulla console fisica. Il pass codec non
   implica l'avvio completo JSRF. La scelta diffusori effettiva è nativa;
   le query di compatibilità Xbox originali XGetAudioFlags e
   IDirectSound_GetSpeakerConfig riportano ancora 0, non utilizzate
   direttamente dal gioco per l'uscita (nessuna mappatura inventata).
5. Verificare controller reali, deadzone originale, disconnessione,
   vibrazione e salvataggio impostazioni; niente miglioramenti opzionali
   prima della parità stabile.

Riferimenti tecnici vicini al codice: `ports/xbox360/audio_input/`,
`ports/xbox360/audio_probe/`, `ports/xbox360/game_build/AUDIO_GAME.md`,
`AUDIO_INIT_LINK_MAP.md`, `CRI_ABI_AUDIT.md`. Ogni marker è riferito
alla revisione che l'ha prodotto; i test delle revisioni successive
possono ancora rilevare regressioni.

## Stream ADX sintetico completo (nuovo gate)
Preparato `jet2_game_audio_init_probe_stream` con fixture ADX a 48 kHz stereo non musicale, file temporaneo, due playback CRI completi sullo stesso handle, avanzamento campioni e contatori SDL realmente accettati. Sintassi host e struttura constexpr superate; il gate Xenia è da eseguire. Vedi `../audio_probe/ADX_STREAM.md`.

### Diagnostica del run 52774398038
ADX codec e WXCI compilati; Frame mixer non compilato per guardia Git; l'archivio C++ ha esposto tre errori precisamente identificati: scope di `copy` VC7 in SoundBankPlay, sentinel int del CStageSoundQueue e macro XSDK intrin.h importate dal seed shuffle. Staging corretto con nuova dichiarazione `UINT copy`, `-1` e QPC reale per il seed, desktop intatto. Test staging PASS; ricompilazione PPC da verificare.

Correzione rilevata dal log `mixerframe-build.log` del run 52774398038: il runner shallow non possiede il vecchio SHA CPU e termina prima del compilatore. Entrambi gli script Frame e Storage avevano la stessa guardia ancestry (Storage log specifico non disponibile). Ora resta attivo il controllo sullo SHA quando disponibile; in checkout shallow si accetta esclusivamente la checkout integrata da compilare, con verifica dei TU/ABI effettivi. `bash -n` PASS; ricompilazione da verificare.

## Sequenze introduttive e finali
Audit `../audio_probe/MOVIE_AUDIT.md` identifica rendering in-engine da Logo.dat, modello/Motion title e LoadedDemo TITLE/ENDING, con dipendenza da GetMusicState()==2. Nessun decoder WMV nell'inventario corrente; non assumere che la presenza o assenza di eventuali filmati aggiuntivi sia già verificata. Script locale di inventario Media, self-test firme PASS. Il probe ADX sintetico ora controlla espressamente la soglia `0x2000` del manager in stato 2 WaitPlayStart prima del playback, da verificare su Xenia. Nessun salto artificiale della demo.

## Regressioni Batch10 verificate (run 52778495201)
- Artifact log 18253840023: quattro `JET2_MIXER_FRAME_PASS` effettivi su Xenia (2/6 canali, ordine little/native, left 0.062500 right -0.031250); `JET2_MIXER_FRAME_PROBE_PASS wait=0 worker=0 close=1`, exit guest 0 e ritorno dashboard.
- Artifact log 18252381896: `JET2_AUDIO_STORAGE_PROBE_PASS code=0`, exit 0 e ritorno dashboard.
- Il gate archivio audio C++ non è ancora concluso: corretto staging raw/overlay (f04e5ed0).

### Ownership runtime CRI
Gli oggetti SJD/RNA/SJ sono visitati dalle rispettive tabelle server anche se lo slot ADXT non è ancora pubblicato. Il percorso nativo conserva quindi la lock ADX ricorsiva anche durante l'allocazione/distruzione dei sotto-oggetti, e rilascia correttamente la lock Create in tutti e cinque i fallimenti parziali. Sintassi reale `adx_tlk.c` gcc -m32 freestanding PASS. Il probe init ora prova i quattro stream originali, invalid work area e riciclo slot con worker attivi; sintassi host PASS, Xenia ancora da eseguire. StartADX rilascia le interfacce anche sui fallimenti e il costruttore manager non dereferenzia un handle nullo. Desktop intatto.

## Chiusura finale mixer, Batch11
Sentinel BankSound corretto esplicitamente con `id` int = -1 e `index` UINT = 0xffffffff (staging e test GCC -m32 PASS). Aggiunto `HostShutdownAudio()` target-only, dopo il rilascio degli owner game: richiesta cooperativa; join query worker (3 s) prima di chiudere SDL, join mixer (5 s), chiusura dell'eventuale capture dal solo thread proprietario, e rilascio lock solo a vettore Buffer vuoto. Nessuna sospensione/terminazione arbitraria. Se un worker non esce o non chiude, ritorna false: il teardown non deve continuare. Idempotenza e stop finale (nessun restart dopo finalizzazione). Il test indipendente `jet2_mixer_shutdown_probe` usa sorgenti host/kernel reali, silenzio SDL, contatori coda, due chiamate shutdown, verifica che più nessun blocco sia accodato e restart rifiutato. Sintassi host C++20 target e desktop e probe PASS; Xenia ancora da eseguire. I due probe game audio init/stream invocano shutdown solo dopo teardown CRI/COM finale.


## Batch25 (run 52795759899): mixer/CRI e controller reali su PowerPC
- `18259557587`: **JET2_AUDIO_GAME_INIT_PASS**, due cicli StartADX/ShutdownAdx (cycle=0/1 rc=0), quattro handle, area insufficiente rifiutata, riciclo slot, worker e missing file. `JET2_AUDIO_GAME_INIT_MIXER_JOIN joined=1 again=1`; exit guest 0.
- `18259774759`: **JET2_LEGACY_INPUT PASS**, CDirectInput/CGamepad originali, caps/state/hotplug/motori/refcount; il solo confine XAM usa valori sintetici nel gate. Exit guest 0.
- `18260846663`: stream ADX produceva audio sul mixer/SDL (5.1), prebuffer ready1 stat2 buffered8192, active1 advancing1 queued1575 nonzero549, ma stato finale 0 anziché 5, samples0/rate1, exit8. Cleanup e mixer join idempotente confermati. Questo run non era PASS completo.
- Correzione `a78f5125528899998ba4b770479193d78f10bca0`: la trasformazione overflow-safe `audio_prepare.py` aveva confuso EOF fisico (ceil byte file / 2048) con EOS logico. Il decoder originale imposta EOS logico INT_MAX nei file non-loop dopo il decode header. Ora EOF fisico imposta correttamente stat3 del server stream, richieste limitate dal min fra file fisico ed EOS logico, e callback loop può eseguire seek prima del controllo EOF come l'originale. Nessuna modifica al gate guest forte.

## Batch26 (run 52798530102, head cedb20c): stream ADX end-to-end **PASS reale**
Artifact log `18262111096`, XEX `18262021393`:
- `JET2_ADX_STREAM_PREBUFFER ready=1 stat=2 error=0 buffered=8192`
- ciclo 0: stat=5 error=0 samples=48000 rate=48000 active=1 advancing=1 queued=151 nonzero=101
- ciclo 1: stat=5 error=0 samples=48000 rate=48000 active=1 advancing=1 queued=115 nonzero=101
- `JET2_ADX_STREAM_MIXER_JOIN joined=1 again=1`
- `JET2_ADX_STREAM_PASS rc=0`, exit guest 0 e ritorno dashboard.

Questo verifica la correzione EOF, il riuso dello stesso handle, stat5 naturale con esattamente il sample count dichiarato, stop a stat0, scrittura SDL realmente accettata, dati non nulli, teardown CRI/COM, rimozione file sintetico, join mixer idempotente. Il gate usa solo un ADX sintetico 48 kHz stereo (silenzio/impulsi isolati). È prova end-to-end sulla CPU emulata PowerPC con SDL-XSDK reale; non prova ancora la colonna sonora originale, il layout surround fisico, l'hardware 360 reale o tutto il gioco. Nessuna musica commerciale inclusa. Il precedente test legacy input marker è una prova firmware emulata con hardware XAM scriptato, non prova periferica fisica.
