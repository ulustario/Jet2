# Audit shader reali del renderer (senza ISO)

`host/shaderlist.h` contiene le key note dal renderer: 527 pixel shader
e molte vertex key. `host/device.cpp ListedPixel` ricostruisce le
key a 48 campi, `ListedVertex` distingue fixed function e hash dei
programmi NV2A. Non ricreiamo a mano le formule HLSL.

`audit_listed_shaders.py` compila il vero host/shaders.cpp con una
shim Windows solo tipi minimi (non modifica il file di progetto; in
una copia temporanea rimuove unicamente include host.h). L'exporter
`shader_audit_export.cpp` chiama FixedVertexSource/PixelSource sconosciuti
alla shim, ricostruisce esattamente le key dalla tabella con bounds
check. Esclude programmi vertex a hash senza bytecode e varianti
neve moderna (fuori dalla baseline originale); stub neve falliscono
esplicitamente se invocati con word nonzero. Non falsifica shader.

Per ogni sorgente: conversione combined resource + DXC SPIR-V 1.0 +
spirv-val + reflection. Se richiesto xost host compiler, abbassa anche
a container Xenos con register split 64/64 e ottimizzazione. Report
distinto per stage/indice: spirv-pass/fail, xenos-pass/fail, skip
motivato; errori dettagliati, hash, binding e flags. Se ci sono
fallimenti il comando ritorna 1 dopo aver scritto report. Nessun
asset richiesto, nessun workflow e nessuna nuova dipendenza nel target.

```sh
# Smoke iniziale, 3 shader per stage:
python3 ports/xbox360/gpu/audit_listed_shaders.py --repo . \
  --dxc /path/to/dxc --spirv-val /usr/bin/spirv-val \
  --out /tmp/jet2-shader-audit --limit 3
# Compilatore xost host pinned; non richiede SDK Microsoft:
make -C /path/to/xsdk build/host/libxsc.so
# Audit completo, includendo lowering Xenos:
python3 ports/xbox360/gpu/audit_listed_shaders.py --repo . \
  --dxc /path/to/dxc --spirv-val /usr/bin/spirv-val \
  --xost /path/to/xsdk/xenos-toolchain --jobs 4 --out /tmp/jet2-shader-audit
```

Conservare `shader_audit.json`. Di default cancella i file temporanei
sorgente/spirv/container, per non accumulare spazio; solo se
`--keep-compiled` conserva .spv/.bin di successo e quelle .spv il cui
lowering è fallito, utile futura cache/versione. Questi container non
sono ancora un bundle V4X (vanno aggiunti metadata resource).
La compilazione C++ della vera generator unit + exporter è stata
verificata sintatticamente; esecuzione host DXC/xost dell'intera
tabella ancora da effettuare. Il gate texture HLSL sintetico resta
separato. Non presume tutti gli shader compilabili.
