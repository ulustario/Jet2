# Cache compilazione C/C++ PowerPC (gate condizionale)

## Perché

Il run Jet2 Batch26 ha misurato 194.13 s nel core, 98.87% CPU media su 4 vCPU, iowait medio 0.107%; 284 TU vengono ricompilate in campagne successive. Il collo è prevalentemente CPU. Evitare ricompilazioni invarianti è più promettente del RAM disk; il risparmio reale dipende da hit rate, tempo preprocess, trasferimento cache e relink (non ancora misurato). Il primo run a cache vuota può perfino costare un po' di più. Nessun minuto/GHA nuovo è stato avviato qui.

## Compatibilità verificata a livello sorgente

XSDK pin 6fc921789543ca47eb869419dfef9fac35912999: `cmake/xsdk.cmake` imposta CMAKE_C/CXX_COMPILER a bin/powerpc-xsdk-elf-gcc/g++, -mcpu=cell -fno-pic, linker personalizzato e libxsdk; non ridefinisce C/CXX_COMPILER_LAUNCHER. CMake Ninja applica il launcher al comando di compilazione, non al linker. Il workflow attuale usa lo stesso `$RUNNER_TEMP/jet2-game-core` nell'iniziale core-configure e nel main-configure successivo, e stage stabile `$RUNNER_TEMP/jet2-game-tree`: entrambi devono configurare il launcher esplicitamente quando abilitato. Non cambiare compilatore, flags, -j, XEX packing, generator, preprocessor o workflow delle altre prove.

Su Ubuntu 24.04 il pacchetto ufficiale ccache è 4.9.1-1 (~578 kB amd64); aggiungere `ccache` all'installazione apt già presente oppure step opzionale `sudo apt-get install -y --no-install-recommends ccache` dopo l'apt update esistente. Nessun servizio remoto, nessun acquisto. L'ambiente cloud di sviluppo qui non ha ccache, CMake/Ninja o il binario PPC installati: non dichiarare compatibilità runtime o hit misurati. Il test PPC deve avvenire sul runner con SDK già pronto, senza lanciare una campagna soltanto per questo.

Riferimenti primari:
- [CMake 3.x compiler launcher](https://cmake.org/cmake/help/v3.26/prop_tgt/LANG_COMPILER_LAUNCHER.html)
- [ccache 4.9.1 manual](https://ccache.dev/manual/4.9.1.html)
- [Ubuntu noble amd64 package](https://packages.ubuntu.com/noble/amd64/ccache)
- [GitHub Actions dependency cache](https://docs.github.com/en/actions/reference/workflows-and-actions/dependency-caching)

## Configurazione e correttezza

`ccache_identity.py` valida XSDK HEAD, target powerpc-xsdk-elf, versione reale GCC/G++ e ccache 4.x; hash SHA-256 dei binari gcc/g++, cc1, cc1plus e assembler interno risolto dal GCC; include hash specs e versione/architettura OS; genera digest riproducibile e config in directory di controllo separata dalla cache. Se un subprocess compiler non è risolto in modo inequivocabile dentro il toolchain, o un binario manca, disabilitare ccache e compilare normalmente; non sostituire arbitrariamente l'assembler host. Il file identity.json è anche extra_files_to_hash, oltre a compiler_check=content. Ccache include gli argomenti effettivi della compilazione (flags ABI, macro, ottimizzazione, include, forced headers, ecc.) e contenuto preprocessato nel suo hash per-oggetto; non serve invalidare l'intera cache per ogni nuovo commit: le modifiche reali sono miss per gli oggetti interessati.

Prima implementazione rigorosa **preprocessor mode** (direct_mode=false): in staging i file/header generati e l'ordine include possono cambiare; la modalità diretta ha un caso documentato in cui un header nuovo in un percorso più prioritario può produrre un hit vecchio. Preprocessing effettivo evita tale rischio; niente `time_macros`, `include_file_mtime`, `system_headers`, `file_stat_matches`, altre sloppiness, hash_dir disabilitato o rewrite base_dir. Percorsi stabili nello stesso runner; se cambiano, cache miss legittimi. Eventuale direct mode successivo richiede verifica della topologia include/stage e gate nuovo-header: non abilitarlo automaticamente.

Config: `384Mi` (384 MiB binari), compressione zstd livello 1, no hardlink/reflink, remote_storage vuoto, solo cache locale. `CCACHE_CONFIGPATH`/identity e directory temporanea restano fuori dall'archivio. Variabili CCACHE_* ereditate possono sovrascrivere config: in step runner pulito, non importare vecchie config o opzioni di utenza; se occorre, azzerare le variabili CCACHE_* per nome prima di impostare solo quelle autorizzate (mai stampare tutti gli env). Cache esclusivamente del codice pubblico Jet2, non della Z6, repository lavorativi, ISO, asset, audio/filmati, SDK proprietario, credenziali, sorgente privato o header contenente dati di gioco. Ccache può contenere output/diagnostica compilatore; non ripristinarlo/salvarlo durante future compilazioni con asset privati o commerciali incorporati. Nessun cache di cartelle CMake/build, sorgenti staged o file temporanei.

### Gate preliminare, prima di abilitare cache persistente

```bash
bash ports/xbox360/tools/ccache_smoke.sh --target "$RUNNER_TEMP/xsdk" "$RUNNER_TEMP/xsdk-gcc"
# oppure --host, solo gate Linux locale (non prova PPC)
```

Gate isolato senza codice o asset del gioco, cache temporanea 64 MiB separata, compilazione due TU C/C++ con CMake/Ninja vero. Cold: due miss e ELF32BE e_machine=20; warm dopo clean della sola fixture: due hit preprocessed, zero direct, hash byte-identici. Aggiunge un header più prioritario senza cambiare argv: due miss e output diverso; cambia flag: altri miss e output diverso. Mostra tempi di queste fasi e contatori, non stima tempo di tutto Jet2. `CCACHE_SMOKE_PASS mode=--target` necessario per attivare il launcher. Se install/gate/identity falliscono, output diagnostico e **build normale senza launcher**; nessuna cache persistente creata/salvata. Se ccache funziona ma cache GitHub assente, è normale cold build, non errore. Un errore reale di compilazione non viene mascherato/ignorato.

Self-test Python identity/config PASS, sintassi shell gate PASS. Esecuzione reale bloccata dalla mancanza di ccache/CMake/Ninja/toolchain PPC nell'ambiente locale di questo agente; runner successivo deve misurarla.

### Setup del workflow integrato, attivazione condizionale

Dopo SDK pronto e gate, preparare controlli fuori dalla cache, acquisire solo digest:
```bash
fingerprint="$(python3 -B ports/xbox360/tools/ccache_identity.py \
  --sdk "$RUNNER_TEMP/xsdk" --toolchain "$RUNNER_TEMP/xsdk-gcc" \
  --cache-dir "$RUNNER_TEMP/jet2-ccache" \
  --controls-dir "$RUNNER_TEMP/jet2-ccache-controls")"
echo "fingerprint=$fingerprint" >> "$GITHUB_OUTPUT"
# Negli step CMake selezionati:
export CCACHE_DIR="$RUNNER_TEMP/jet2-ccache"
export CCACHE_CONFIGPATH="$RUNNER_TEMP/jet2-ccache-controls/ccache.conf"
launcher="$(command -v ccache)"
# aggiungere al configure core e main:
# "-DCMAKE_C_COMPILER_LAUNCHER=$launcher" "-DCMAKE_CXX_COMPILER_LAUNCHER=$launcher"
# azzerare stats dopo restore e prima del primo core build:
ccache --zero-stats
# dopo core e fase main: ccache --show-stats; ccache --print-stats > file TSV separati
```

Quando launcher non abilitato esplicitare `-DCMAKE_C_COMPILER_LAUNCHER=` e `-DCMAKE_CXX_COMPILER_LAUNCHER=` anche al reconfigure, per evitare opzione persistente in CMake cache. Non applicarlo a link, XSDK toolchain build, asset import o prove altre. I path sorgente, flags e layout runtime restano identici.

### GitHub cache immutabile e limite spazio

Usare `actions/cache/restore@v4` con path **solo** `runner.temp/jet2-ccache`. Chiave per builder run (include digest esatto, runner os/arch e schema):
```yaml
key: jet2-ppc-ccache-ubuntu24-x64-v1-${{ steps.ccache-identity.outputs.fingerprint }}-${{ github.run_id }}-${{ github.run_attempt }}
restore-keys: |
  jet2-ppc-ccache-ubuntu24-x64-v1-${{ steps.ccache-identity.outputs.fingerprint }}-
```
Il fingerprint contiene pin XSDK, versione e binari GCC e ccache; le opzioni e contenuto preprocessato sono le chiavi per-oggetto. Nessun restore da prefisso più largo. GitHub cache key è immutabile: una nuova chiave run consente conservare nuovi oggetti, il prefisso resta stabile tra commit. Prima di save eseguire `ccache --cleanup`, riportare dimensione `du -sk`, e saltare save se >384MiB anche dopo cleanup. Solo ramo Xbox360 pubblico autorizzato, solo builder source-only verificato e gate successo, mai PR non fidata, mai private workflow o pull_request_target. Salvataggio opzionale in caso di rete/cache error: continuare build; log fallimento cache, non falsare risultato. In caso di restore fallito/corrotto, usare directory nuova dedicata o disabilitare launcher per quel job; non cancellare altra cache/toolchain.

Per non erodere quota 10GB del repository: conservare al massimo due snapshot recenti della famiglia ccache (~768 MiB al cap locale, misurare archivio effettivo; metadata/overhead possibili). La politica di rotazione deve filtrare famiglia *precisa* e ref e conservare almeno l'ultimo save completo; eliminare cache vecchie solo dopo verifica che il nuovo save sia riuscito e root autorizzi la pulizia; non toccare xsdk-gcc, libxsdk/V4X, SDL, Xenia, artifact stabili o cache professionali. Nessun delete automatico in questo commit. Il workflow evita un nuovo snapshot quando non ci sono miss; la famiglia va monitorata e limitata a due snapshot dopo validazione del nuovo save, senza toccare altre cache. Non salva se il builder è fallito.

### Misura e decisione

Nelle due campagne già necessarie, non avviare run extra: prima cold, poi restore warm, stessi target/config/-j, contatori ccache (preprocessed/direct hits, misses, uncacheable/errors), dimensione e tempi restore/save, telemetria già presente. Confrontare core wall con 194.13 s solo a quantità TU e flags comparabili; togliere il tempo del microgate e upload/download per giudicare beneficio netto. Non promettere secondi prima dei dati. Output XEX e regressioni originali devono restare PASS; eventuale hit anomalo va verificato con ricompilazione senza cache. Se hit scarsi per cambi stage, costi restore/save superano il guadagno o cache continua a essere espulsa, disattivarla. Usare direct mode solo dopo prova aggiuntiva rigorosa, non come scorciatoia. Il max cap è configurato, non assunzione sul working set: ccache stats mostrerà se 384 MiB bastano.

### Stato integrazione

Il workflow usa il gate PPC dopo staging, un restore con prefisso esatto e
un launcher che rimuove soltanto variabili CCACHE_* ereditate; il binario
ccache risolto è quello fingerprintato, i controlli restano fuori dal cache
artifact. Entrambi i configure della stessa build core esplicitano
l'eventuale launcher; in caso di gate/config/restore non riuscito usano
launcher vuoto e il normale compilatore. L'errore di compilazione reale
non viene ritentato o ignorato. Rapporti smoke, identità, statistiche core
e finali, byte effettivi compressi sono nel piccolo artifact
`jet2-ccache-report` (7 giorni). Il salvataggio è limitato a 384 MiB
apparenti compressi, miss >0 e builder pubblico riuscito.

Il gate PowerPC e l'hit rate reale devono ancora essere osservati nel
prossimo run coordinato: non è dichiarata alcuna accelerazione misurata
prima del run.
