# Ambiente riproducibile — Jet2 Xbox 360

Le istruzioni seguono il [workflow del batch 38](https://github.com/ulustario/Jet2/blob/7439abeb15549ea152d2520fcfcb31080d8fa29c/.github/workflows/xbox360-toolchain.yml). Per versioni successive consultare il [workflow del ramo di sviluppo](https://github.com/ulustario/Jet2/blob/xbox360-port/.github/workflows/xbox360-toolchain.yml) insieme al [documento vivo](../PROGRESS.md).

## Revisioni verificate / requisiti

| Componente | Pin |
|---|---|
| Jet2 fork pubblico | [xbox360-port](https://github.com/ulustario/Jet2/tree/xbox360-port), revisione di riferimento [7439abeb](https://github.com/ulustario/Jet2/commit/7439abeb15549ea152d2520fcfcb31080d8fa29c) |
| Jet2Decomp submodule | `c4180434eeacf7bfb69ad82a97c52793a5bdaa8d` |
| XSDK | `xenosworks/xsdk`: `6fc921789543ca47eb869419dfef9fac35912999` |
| GCC/binutils/newlib | script fissato XSDK: GCC 15.3.0, GNU binutils 2.47, newlib 4.6.0.20260123; patch XSDK incluse; target `powerpc-xsdk-elf`, CPU Cell, ABI PPC32 big-endian. Non sostituire con GCC cross generico. |
| Vulkan4Xenon | `xenosworks/vulkan4xenon` `077b5e2a6e1d2944922e1402c712b5e50bcc3740`, Vulkan 1.0; headers vendorizzati dal commit |
| Xenos shader compiler (host XOST) | `xsdk/xenos-toolchain` della stessa revisione XSDK; costruire `build/host/libxsc.so` |
| SDL-xenon | `xenosworks/SDL-xenon` `adb87a744ae056f1849718770cf198fa6c4899f9`; statico audio-only |
| DXC | Microsoft DirectXShaderCompiler v1.8.2505.1, Linux x86_64 `linux_dxc_2025_07_14.x86_64.tar.gz`, SHA256 `f2213da1fc99dc8778c8823078e16ba97c7f80f86a1d4520ab1adf4b462bc48c` |
| SPIRV Tools | pacchetto Ubuntu 24.04 `spirv-tools`, registrare `spirv-val --version`; versione non fissata esplicitamente nello YAML. |
| Xenia Canary Windows x64 | revisione breve verificata `1abdb0b`, release `tools-xenia-canary-1abdb0b` nel fork, archivio `xenia_canary_windows.7z`, SHA256 `43204eb2fcf12c8e0ffaca3c2fa9f399f4f00bc8ef689b8c30f1d4d5ab18c3b3`; [Release persistente](https://github.com/ulustario/Jet2/releases/tag/tools-xenia-canary-1abdb0b). |
| Host di build | Ubuntu 24.04 x64, CMake ≥3.25, Ninja, Python3, Git, GCC host; 4 job di toolchain utilizzati in CI. Spazio: toolchain installata ~1.5 GB prima della compressione e temporanei più grandi durante build. |
| Host test emulatore | Windows Server 2022 x64 runner effimero, PowerShell, 7z, WARP D3D12 software per GPU offscreen; CPU test `gpu=null`. Il percorso Linux Xvfb/Lavapipe è separato e non garantisce WSI Xenos. |
| Console | Xbox 360 reale per WSI display e prestazioni, ambiente autorizzato per XEX non retail. No firmware, chiavi o giochi commerciali pubblicati. |

Verificare le revisioni dei sorgenti e gli hash degli strumenti prima di riutilizzare una cache. La [run del batch 38](https://github.com/ulustario/Jet2/actions/runs/52866370265) espone gli esiti per singolo job.

## Setup Linux locale equivalente (solo codice pubblico)

```bash
sudo apt-get update
sudo apt-get install -y build-essential bison flex texinfo libgmp-dev libmpfr-dev libmpc-dev curl xz-utils patch python3 cmake ninja-build spirv-tools git
git clone --branch xbox360-port https://github.com/ulustario/Jet2.git
cd Jet2
git checkout --detach 7439abeb15549ea152d2520fcfcb31080d8fa29c
git submodule update --init --recursive
git rev-parse HEAD
git -C Jet2Decomp rev-parse HEAD
# RUNNER_TEMP è il percorso di lavoro, esterno al checkout dei sorgenti.
export RUNNER_TEMP="${RUNNER_TEMP:-$HOME/jet2-xbox360-build}"
mkdir -p "$RUNNER_TEMP"
export XSDK="$RUNNER_TEMP/xsdk"
export XSDK_TOOLCHAIN="$RUNNER_TEMP/xsdk-gcc"
export V4X_ROOT="$RUNNER_TEMP/v4x"
export TOOLCHAIN="$XSDK_TOOLCHAIN/bin/powerpc-xsdk-elf-"
git clone https://github.com/xenosworks/xsdk.git "$XSDK"
git -C "$XSDK" checkout --detach 6fc921789543ca47eb869419dfef9fac35912999
(cd "$XSDK"; PREFIX="$XSDK_TOOLCHAIN" WORK="$RUNNER_TEMP/xsdk-gcc-work" JOBS=4 bash tools/toolchain/build.sh)
"$XSDK_TOOLCHAIN/bin/powerpc-xsdk-elf-g++" --version
make -C "$XSDK" -j4 TOOLCHAIN="$TOOLCHAIN" build/libxsdk.a
git clone https://github.com/xenosworks/vulkan4xenon.git "$V4X_ROOT"
git -C "$V4X_ROOT" checkout --detach 077b5e2a6e1d2944922e1402c712b5e50bcc3740
make -C "$V4X_ROOT" -j4 XSDK="$XSDK" TOOLCHAIN="$TOOLCHAIN" build/libvulkan4xenon.a
git clone https://github.com/xenosworks/SDL-xenon.git "$RUNNER_TEMP/sdl-xenon"
git -C "$RUNNER_TEMP/sdl-xenon" checkout --detach adb87a744ae056f1849718770cf198fa6c4899f9
bash ports/xbox360/audio_probe/build.sh "$XSDK" "$XSDK_TOOLCHAIN" "$RUNNER_TEMP/sdl-xenon" "$RUNNER_TEMP/jet2-audio"
export SDL3_DIR="$(dirname "$(find "$RUNNER_TEMP/jet2-audio/sdl-install" -name SDL3Config.cmake -type f)")"
```

Per riprendere una build esistente **non** ripetere clone, toolchain e SDL se gli strumenti verificati sono già presenti. Riutilizzare la directory CMake nello stesso ambiente/pin.

## Generazione shader offline (nessun dato gioco)

```bash
mkdir -p "$RUNNER_TEMP/jet2-dxc-download" "$RUNNER_TEMP/jet2-dxc"
archive="$RUNNER_TEMP/jet2-dxc-download/dxc.tar.gz"
curl -fL --retry 3 https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.8.2505.1/linux_dxc_2025_07_14.x86_64.tar.gz -o "$archive"
echo "f2213da1fc99dc8778c8823078e16ba97c7f80f86a1d4520ab1adf4b462bc48c  $archive" | sha256sum -c -
tar -xzf "$archive" -C "$RUNNER_TEMP/jet2-dxc"
"$RUNNER_TEMP/jet2-dxc/bin/dxc" --version
spirv-val --version
make -C "$XSDK" -j4 build/host/libxsc.so
python3 ports/xbox360/gpu/audit_listed_shaders.py --repo . --dxc "$RUNNER_TEMP/jet2-dxc/bin/dxc" --spirv-val "$(command -v spirv-val)" --xost "$XSDK/xenos-toolchain" --jobs 4 --keep-compiled --out "$RUNNER_TEMP/shader-audit"
python3 ports/xbox360/gpu/pack_shader_catalog.py --repo . --audit "$RUNNER_TEMP/shader-audit" --v4x "$V4X_ROOT" --xost "$XSDK/xenos-toolchain" --include-present --dxc "$RUNNER_TEMP/jet2-dxc/bin/dxc" --spirv-val "$(command -v spirv-val)" --out "$RUNNER_TEMP/jet2-shader-pack"
python3 -c 'import json,pathlib,hashlib,sys; p=pathlib.Path(sys.argv[1]); j=json.loads((p/"jet2_shader_pack_manifest.json").read_text()); assert not j["failures"] and j["summary"]["entries"]>0; assert all(hashlib.sha256((p/k).read_bytes()).hexdigest()==v for k,v in j["files"].items()); print(j["summary"])' "$RUNNER_TEMP/jet2-shader-pack"
```

Cache/reuse possibile se pin ed hash dei sorgenti shader coincidono. La modalità shader privata (`--private-local`) non è autorizzata per GitHub Actions.

## Preparazione e compilazione

Eseguire i comandi nella stessa sessione Bash dopo aver preparato gli strumenti e il pacchetto shader. La cartella di staging deve essere nuova. Le opzioni di CMake seguono il passo `main-configure` del workflow. I launcher di ccache sono facoltativi.

```bash
g=ports/xbox360/game_build
python3 -B "$g/test_inventory.py" . --native-endian --native-renderer
python3 -B "$g/test_native32_lifecycle.py" Jet2Decomp/src
python3 -B "$g/test_title_lifecycle.py"
python3 -B "$g/test_fixture_output.py"
export JET2_PREPARED="$RUNNER_TEMP/jet2-game-tree"
export GAME_BUILD="$RUNNER_TEMP/jet2-game-core"
python3 -B "$g/prepare_game.py" --native-endian --native-renderer --output "$JET2_PREPARED"
cmake -S "$g" -B "$GAME_BUILD" -G Ninja \
  -DJET2_USE_REAL_MATH=ON -DJET2_PREPARED="$JET2_PREPARED" \
  -DCMAKE_TOOLCHAIN_FILE="$XSDK/cmake/xsdk.cmake" -DXSDK_TOOLCHAIN="$XSDK_TOOLCHAIN" \
  -DCMAKE_BUILD_TYPE=Release -DJET2_BUILD_GAME_ALIAS_TEST=ON \
  -DJET2_BUILD_NATIVE_SERVICES=ON -DJET2_BUILD_GAME_AUDIO=ON -DJET2_LINK_BOOTSTRAP=ON \
  -DJET2_BUILD_SYNTHETIC_BOOT=ON -DJET2_BUILD_LEGACY_INPUT_PROBE=ON \
  -DJET2_BUILD_SYNTHETIC_SEQUENCE=ON -DJET2_BUILD_SYNTHETIC_DISPLAY=ON \
  -DJET2_BUILD_SYNTHETIC_MISSION=ON -DJET2_BUILD_SYNTHETIC_STAGE_VISIBILITY=ON \
  -DJET2_BUILD_SYNTHETIC_STAGE_FLOOR=ON -DJET2_BUILD_SYNTHETIC_STAGE_FRAME=ON \
  -DJET2_BUILD_SYNTHETIC_CHARACTER_SCRIPT=ON -DJET2_BUILD_SYNTHETIC_PLAYER_SPAWN=ON \
  -DJET2_V4X_LIBRARY="$V4X_ROOT/build/libvulkan4xenon.a" -DJET2_V4X_ROOT="$V4X_ROOT" \
  -DJET2_SHADER_PACK_DIR="$RUNNER_TEMP/jet2-shader-pack" -DSDL3_DIR="$SDL3_DIR"
cmake --build "$GAME_BUILD" --target jet2_360_game
cmake --build "$GAME_BUILD" --target jet2_360_synthetic_sequence_bundle \
  jet2_360_synthetic_runframe_bundle jet2_360_synthetic_display_bundle \
  jet2_360_synthetic_player_spawn_bundle
sha256sum "$GAME_BUILD/jet2_360_game.xex"
```

Il codice di ritorno del compilatore e il digest del candidato vanno associati alla revisione usata per la prova. Un hash può cambiare tra build. Confrontarlo con il file della stessa run.

## Xenia e criteri di prova

Usare la release Canary fissata sopra. Il workflow prepara una directory temporanea, estrae con 7-Zip, crea `portable.txt`, abilita i log e specifica i seguenti parametri per i job Windows.

- CPU con `--headless=true --flush_log=true --mount_cache=true --allow_game_relative_writes=true --gpu=null --log_file=<file>`.
- GPU offscreen con `--gpu=d3d12 --d3d12_adapter=-2 --readback_resolve=full --async_shader_compilation=false` al posto di `--gpu=null`.
- Audio opzionale con `--apu=xaudio2`.
- Timeout per prova definito nella matrice. Le prove di sequenza e cattura ammettono fino a 360 secondi, quella di rimozione dell’attore fino a 420. Controllare i marker nel log del guest e lo stato di uscita. Solo i casi negativi `missingmedia` e `shortfont` richiedono rispettivamente 24 e 25. Gli altri richiedono 0.
- Il percorso video su console si prova con `jet2-synthetic-display`. Il percorso offscreen si prova con `jet2-synthetic-runframe`. Il secondo non genera interrupt di display hardware. Per ripetere la diagnosi WSI del batch 37 con Xenia attivare `test_hardware_display_on_xenia` nell’avvio manuale del workflow.

## Collaudo su Xbox 360

1. Annotare revisione, SHA-256 del solo XEX, modalità video e tipo di supporto. Estrarre ogni pacchetto in una directory scrivibile separata su una console compatibile con XEX homebrew. Conservare una copia privata dei salvataggi.
2. Il pacchetto [jet2-hardware-display, batch 33](https://github.com/ulustario/Jet2/actions/runs/52816836487/artifacts/18269350578) è prodotto dalle campagne GPU complete. Il [job di compilazione](https://github.com/ulustario/Jet2/actions/runs/52816836487/job/163492859103) è riuscito, mentre nella stessa campagna sono fallite le prove separate di CStage poi corrette. Il codice della prova dei quadranti è invariato tra i batch 33 e 38. Nel pacchetto eseguire prima la variante native, poi expanded. Controllare la posizione dei quattro quadranti, la banda gialla in alto e la croce centrale. Nella seconda metà della prova il 4:3 deve occupare 960×720 su 1280×720, con due bordi neri da 160 pixel. Confrontare l’osservazione con i 360 flip.
3. Per `jet2-synthetic-display` mantenere intatta la cartella `fixture`. Cercare nel log `JET2_DISPLAY COUNTERS`, `JET2_DISPLAY PRESENT`, la chiusura pulita e uscita 0. Un timeout prima di RunFrame è un problema di inizializzazione. Un errore dopo l’invio va distinto da un difetto visivo.
4. Per il candidato principale usare una cartella nuova. Inserire la propria `Media` in `game/Media` o in `Media` accanto all’XEX. La prima posizione ha precedenza. Non inserire mai le risorse sintetiche nel candidato. Registrare fino a quale punto prosegue l’avvio, poi verificare titolo, ingresso in missione, controlli, audio e salvataggio con ricaricamento a freddo.
5. Confrontare le scene sulla stessa modalità video e riportare i tempi dei frame, i flip persi, la memoria e gli eventuali errori di I/O. Per il completamento valgono i [criteri di qualità](QUALITY.md). Condividere solo dati tecnici privi di identificativi e percorsi privati. Tenere file originali e salvataggi fuori da GitHub.

## Cache e artefatti

| Cache CI | Contenuto riusabile |
|---|---|
| `xsdk-ubuntu24-x64-6fc921789543ca47eb869419dfef9fac35912999-v1` | `xsdk-gcc` installato, non cartella di build temporanea |
| `jet2-native-libs-ubuntu24-xsdk-6fc921789543ca47eb869419dfef9fac35912999-v4x-077b5e2a6e1d2944922e1402c712b5e50bcc3740-v1` | libxsdk.a + libvulkan4xenon.a verificati con ar |
| `jet2-sdl-audio-ubuntu24-adb87a744ae056f1849718770cf198fa6c4899f9-xsdk-6fc921789543ca47eb869419dfef9fac35912999-v1` | SDL installata e compilata |
| `dxc-linux-x64-v1.8.2505.1-f2213da1` | archivio DXC ufficiale con SHA256 |
| `xenia-canary-win64-1abdb0b-43204eb2` | archivio Xenia verificato |
| shaderpack | chiave con pin XSDK/V4X/DXC e hash generatori/sorgenti; manifest e risultati validati |

La conservazione configurata è di sette giorni per il candidato principale, i test dei quadranti, i simboli e i log. È di due giorni per i pacchetti sintetici di sequenza, display, cattura e attore. In caso di scadenza, ricompilare la revisione indicata. Non caricare dati commerciali o shader ricavati da file privati.

## Come riprendere dopo interruzione

1. Aprire `BUILD_CORE.md`, i documenti dei singoli provider e la pagina Actions del ramo pubblico; confrontare i pin/commit con quelli registrati nel manifest.
2. Partire dal primo gruppo fallito e dai log, non ricompilare l'intera toolchain.
3. Mantenere separati i risultati di compilazione host, quelli PPC, quelli effettivamente eseguiti su Xenia e la futura prova fisica. Un XEX generato non coincide con gioco funzionante.
4. Aggiornare rapporto con commit, run, marker, errore preciso e prossima azione; usare cache solo per prodotti riusabili riusciti.
