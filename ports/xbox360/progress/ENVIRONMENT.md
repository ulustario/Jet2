# Ambiente riproducibile — Jet2 Xbox 360

Questo documento è un passaggio di consegne per continuare senza la macchina o la sessione dell'agente precedente. Fonte autorevole per gli ultimi pin e la matrice: [workflow xbox360-toolchain.yml](../../../.github/workflows/xbox360-toolchain.yml) (dal file in `ports/xbox360/progress/`, risalire tre livelli al repository). Usare sempre il commit integrato di `ulustario/Jet2` ramo `xbox360-port`, non il solo commit di una feature locale.

## Revisioni verificate / requisiti

| Componente | Pin |
|---|---|
| Jet2 fork pubblico | https://github.com/ulustario/Jet2, branch `xbox360-port`; registrare `git rev-parse HEAD` del checkpoint integrato. La tranche CMake coerente è `ebcd26759d98e8c7b1bbd04944c5c3165f8d5ac6` (da fondere con i provider in root). |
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

I pin sono estratti dalla configurazione effettiva del workflow verificato in checkpoint `6d6308c32a9d62063a7f14e8077a17dc4fe625ad`; se il workflow evolve, registrare il cambiamento nel rapporto.

## Setup Linux locale equivalente (solo codice pubblico)

```bash
sudo apt-get update
sudo apt-get install -y build-essential bison flex texinfo libgmp-dev libmpfr-dev libmpc-dev curl xz-utils patch python3 cmake ninja-build spirv-tools git
git clone --recurse-submodules https://github.com/ulustario/Jet2.git
cd Jet2
git checkout xbox360-port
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

## Staging e build incrementale del gioco

```bash
python3 -B ports/xbox360/game_build/test_inventory.py . --native-endian --native-renderer
# La destinazione deve essere nuova, non sovrascrivere una source tree precedente.
export JET2_PREPARED="$RUNNER_TEMP/jet2-game-tree"
python3 -B ports/xbox360/game_build/prepare_game.py --native-endian --native-renderer --output "$JET2_PREPARED"
export GAME_BUILD="$RUNNER_TEMP/jet2-game-core"
cmake -S ports/xbox360/game_build -B "$GAME_BUILD" -G Ninja \
  -DJET2_USE_REAL_MATH=ON -DJET2_PREPARED="$JET2_PREPARED" \
  -DCMAKE_TOOLCHAIN_FILE="$XSDK/cmake/xsdk.cmake" -DXSDK_TOOLCHAIN="$XSDK_TOOLCHAIN" -DCMAKE_BUILD_TYPE=Release
cmake --build "$GAME_BUILD" --target jet2_360_game_core_test jet2_game_bootstrap
# tentativo gruppi reali, separato dal core
cmake --build "$GAME_BUILD" --target jet2_game_native_data
cmake --build "$GAME_BUILD" --target jet2_game_renderer_inventory
# stessa directory, non ricompilare core in un secondo checkout
cmake -S ports/xbox360/game_build -B "$GAME_BUILD" -DJET2_BUILD_NATIVE_SERVICES=ON -DJET2_BUILD_GAME_AUDIO=ON
cmake --build "$GAME_BUILD" --target jet2_360_native_services jet2_game_audio jet2_game_audio_codec_probe jet2_game_audio_wxci_probe
# tentativo full hardware: richiede moduli integrati indicati in BUILD_CORE.md
cmake -S ports/xbox360/game_build -B "$GAME_BUILD" \
  -DJET2_LINK_BOOTSTRAP=ON -DJET2_V4X_LIBRARY="$V4X_ROOT/build/libvulkan4xenon.a" \
  -DJET2_V4X_ROOT="$V4X_ROOT" -DJET2_SHADER_PACK_DIR="$RUNNER_TEMP/jet2-shader-pack" -DSDL3_DIR="$SDL3_DIR"
cmake --build "$GAME_BUILD" --target jet2_360_host_renderer_inventory
cmake --build "$GAME_BUILD" --target jet2_game_audio_init_probe
cmake --build "$GAME_BUILD" --target jet2_360_game
```

I gruppi si compilano uno per volta per isolare il primo errore; il target main è da verificare. Non applicare `-fpermissive` indiscriminatamente per nascondere problemi di ABI e non usare `PARTIAL` del build desktop.

## Xenia e criteri di prova

Scaricare l'archivio Canary dalla Release persistente (SHA256 sopra); estrarre con 7-Zip, creare `portable.txt`, impostare `HKCU:\Software\Xenia\XEFLAGS` bit 0 solo sul runner effimero per superare la finestra primo avvio. Il workflow `xenia-*` configura:
- CPU: `--headless=true --flush_log=true --mount_cache=true --allow_game_relative_writes=true --gpu=null --log_file=<file>`.
- GPU offscreen: sostituire `--gpu=null` con `--gpu=d3d12 --d3d12_adapter=-2 --readback_resolve=full --async_shader_compilation=false`.
- Audio opzionale: `--apu=xaudio2`.
- timeout 90 s CPU, 150 s GPU/audio; leggere tutti i marker previsti e verificare uscita guest pulita. Il workflow conserva log su fallimento e successo.
- Il main display fisico non va dichiarato eseguibile su Xenia a causa del limite WSI del backend, distinto dal rendering offscreen. Prova fisica con copia legittima locale e nessun dato condiviso.

## Cache e artefatti

| Cache CI | Contenuto riusabile |
|---|---|
| `xsdk-ubuntu24-x64-6fc921789543ca47eb869419dfef9fac35912999-v1` | `xsdk-gcc` installato, non cartella di build temporanea |
| `jet2-native-libs-ubuntu24-xsdk-6fc921789543ca47eb869419dfef9fac35912999-v4x-077b5e2a6e1d2944922e1402c712b5e50bcc3740-v1` | libxsdk.a + libvulkan4xenon.a verificati con ar |
| `jet2-sdl-audio-ubuntu24-adb87a744ae056f1849718770cf198fa6c4899f9-xsdk-6fc921789543ca47eb869419dfef9fac35912999-v1` | SDL installata e compilata |
| `dxc-linux-x64-v1.8.2505.1-f2213da1` | archivio DXC ufficiale con SHA256 |
| `xenia-canary-win64-1abdb0b-43204eb2` | archivio Xenia verificato |
| shaderpack | chiave con pin XSDK/V4X/DXC e hash generatori/sorgenti; manifest e risultati validati |

Gli artefatti XEX di probe, inventari e log hanno normalmente 7 giorni di retention nello YAML verificato. Le versioni stabili riusabili possono essere salvate in Release per evitare scadenza automatica. Non caricare dati del gioco o shader derivati da capture private. Nessun token, credenziale, SDK proprietario o ISO necessario per riprodurre le prove sintetiche.

## Come riprendere dopo interruzione

1. Aprire `BUILD_CORE.md`, i documenti dei singoli provider e la pagina Actions del ramo pubblico; confrontare i pin/commit con quelli registrati nel manifest.
2. Partire dal primo gruppo fallito e dai log, non ricompilare l'intera toolchain.
3. Mantenere separati i risultati di compilazione host, quelli PPC, quelli effettivamente eseguiti su Xenia e la futura prova fisica. Un XEX generato non coincide con gioco funzionante.
4. Aggiornare rapporto con commit, run, marker, errore preciso e prossima azione; usare cache solo per prodotti riusabili riusciti.
