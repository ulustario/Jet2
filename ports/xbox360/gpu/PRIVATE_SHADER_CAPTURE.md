# Shader da copia legittima: percorso privato locale

Il catalogo pubblico non contiene i 47 hash-only vertex program senza
bytecode. Jet2 già esporta HLSL realmente usato con JSRF_DUMP=n o tSECONDS.
Usare solo dati di una copia legittima in directory locale fuori dal checkout.
Conservare il log e i file dumpNNN.hlsl; non pubblicarli né inviarli a GitHub.
Il log contiene linee draw prog/fixed vsN psN, usate per la stage corretta.

```sh
python3 ports/xbox360/gpu/stage_private_shader_capture.py --repo . \
  --dump-log /private/jet2-draw.log --dump-dir /private/dump \
  --out /private/staged --private-local
python3 ports/xbox360/gpu/pack_shader_catalog.py --repo . \
  --audit "$PUBLIC_AUDIT" --v4x "$V4X_ROOT" --xost "$XSDK_ROOT/xenos-toolchain" \
  --dxc "$DXC" --spirv-val "$SPIRV_VAL" --include-present \
  --extra-shader-dir /private/staged --private-local --out /private/pack
```

Entrambi i tool rifiutano catture in GITHUB_ACTIONS e all'interno del repo.
Normalizzazione CRLF→LF per testo HLSL dumpato su Windows; rifiuto file non
regolari, symlink, assegnazione stage non verificabile, testo non UTF8.
Il bundle locale usa validazione DXC/SPIR-V/xost e dedup come quello pubblico;
manifest private_capture=true. Niente asset o shader catturati in commit,
cache GHA, release o log pubblici. I tool sono codice generico e non
contengono dati di gioco. Compilare il target con il bundle privato solo
sulla macchina autorizzata. Gli shader non supportati falliscono; il
backend logga solo stage/ATTR/hash/CRC/byte count se manca una sorgente,
mai il testo HLSL. Nessun dato di gioco estratto o acquisito in questo task.
