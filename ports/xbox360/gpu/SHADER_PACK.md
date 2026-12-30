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
