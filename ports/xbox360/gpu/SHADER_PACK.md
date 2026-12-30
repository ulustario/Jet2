# Catalogo shader Xbox 360

Per la lista reale Jet2, non inserire i file compilati nel repository. Generare
prima audit con --keep-compiled e poi il bundle deterministico:

```sh
python3 ports/xbox360/gpu/pack_shader_catalog.py --repo . --audit "$AUDIT" \
  --v4x "$V4X_ROOT" --xost "$XSDK_ROOT/xenos-toolchain" --out "$PACK"
```

Stesse revisioni xost/xsdk/Vulkan4Xenon usate nel gate. Il report deve provenire
dai sorgenti immutati; ogni HLSL generato coincide SHA-256, così come SPIR-V
validato. Il bundle nativo contiene container, literal, resource mapping e
SPIR-V 1.0; C lookup corrisponde alla sorgente esatta via FNV64+CRC32+lunghezza.
Gli shader identici sono deduplicati per SPIR-V *completo*. Hash-only e snow
modern esclusi dal report non vengono inventati. Ripetere in CI su modifica
a generatori/lista, conversione, compilatori o pin; chiave cache con hash di
report + input tools + revisioni. Salvare solo file generati, non temp.

Per l'XEX, configurare CMake GPU con `-DXENOS_SHADER_PACK_DIR="$PACK"` e
costruire `jet2_xenos_shader_pack`. Il gate crea tutti i moduli, seleziona
due sorgenti reali, costruisce il descriptor layout e alloca un set. Deve
riportare `errors=0`, `runtime_compiled=0`, `runtime_read=0`,
`XENON PACK PASS`. È prova di lookup offline e modulo/material layout, non
di rendering di ogni shader. Nessun bypass o fallback invisibile.

Il backend Xbox 360 può usare `create_cached_shader` come implementazione
della creazione shader da HLSL, `build_material_plan` per shader VS/PS,
`create_material_layout`, `material_pool`, `update_material` per associazioni
a buffer/texture/sampler reali. Lo shader e i descriptor richiedono lifetime
fino al fence. Niente modifica del backend desktop. Il bridge rifiuta binding
unsupported e sampler diversi per la stessa texture in stage diverse.
Instancing, shader runtime non catturati, generatore snow, rendering e cache
pipeline restano da integrare.

## Batch 33 — controllo del primo draw di CStage

Nel [job Xenia 163478410678](https://github.com/ulustario/Jet2/actions/runs/52811990322/job/163478410678)
il primo draw dopo SETUP3 richiede il pixel shader di 1935 byte con FNV64
`71525aef38fb9ce4` e CRC32 `bdb4bf81`. Il generatore esporta la variante
fixed-function dopo la lista standard. Occorre rigenerare anche l'audit.
Il pack completo richiede una riga riuscita per ogni shader esportabile,
verifica b1/t0/s0 e usa la sorgente CStage come sample_ps del probe XEX.
Per audit e pack parziali mantenere esplicito `--limit` in entrambi i comandi.

Dalla radice del repository, con GCC e il pacchetto completo già generato:

```sh
bash ports/xbox360/test_stage_validation.sh "$PACK" "$V4X_ROOT"
```

Il test host collega le due unità C generate, esegue find_cached_shader
anche con stage, dimensione e contenuto errati e controlla che ogni SPIR-V
abbia un container Xenos tramite la chiave V4X. Riesegue inoltre i controlli
della fixture CMD73 e del pavimento. Non inizializza la GPU. Per verificare
il frame servono ancora il run XEX e la cattura di stageframe.
