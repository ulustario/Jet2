# Gate shader/geometria Xbox 360

Estende la prova offscreen già riuscita, lasciando intatto il target
`jet2_xenos_offscreen`. Il target distinto `jet2_xenos_triangle.xex`
crea un vertex buffer interleaved con due attributi float4, due shader
(Vulkan 1.0, SPIR-V 1.0), pipeline grafica, viewport e scissor 64x64.
Disegna un triangolo a tre vertici RGB, poi risolve/copia il render target;
un secondo passaggio ciano senza draw resta il controllo della copia, del
fence e del clear. Nessuna risorsa originale JSRF.

## Dipendenze e build

- xsdk `6fc921789543ca47eb869419dfef9fac35912999`.
- Vulkan4Xenon `077b5e2a6e1d2944922e1402c712b5e50bcc3740`, libreria
  `build/libvulkan4xenon.a` e header già compilati nel workflow.
- Python 3 host estrae solo i due shader di test dal proprio sorgente
  `tests/shaders.c` del layer. Verifica gli hash FNV-1a, versione SPIR-V,
  dimensioni e le due entry esatte; nessun bundle intero o dipendenza
  binaria nuova in cache. Il sorgente estratto è generato e non versionato.
  I container Xenos offline del bundle pinned sono già disponibili;
  non servono glslang o xost sul runner per questo gate.
  Per i futuri shader originali Jet2 serviranno SPIR-V 1.0 e gli strumenti
  documentati nel layer (`tools/build_shaders.py`, glslang, xost della
  revisione xsdk), con verifica del subset shader e delle binding.
- Non è ancora l'integrazione dei materiali del gioco: il percorso
  dispositivo, buffer e pipeline riutilizza la stessa API Vulkan 1.0,
  quindi è un test per il futuro backend grafico Jet2, non per SDL o WSI.

```sh
cmake -S ports/xbox360/gpu -B /tmp/jet2-xenos -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/xsdk/cmake/xsdk.cmake \
  -DXSDK_TOOLCHAIN=/path/to/xsdk-gcc -DV4X_ROOT=/path/to/vulkan4xenon \
  -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/jet2-xenos --target jet2_xenos_triangle
c++ -std=c++17 -Wall -Wextra -Werror ports/xbox360/gpu/triangle_pixels_test.cpp -o /tmp/jet2-pixels
/tmp/jet2-pixels
```

Per integrazione in altro target: definire `JET2_XENOS_TRIANGLE_PROBE`
e `JET2_INTEGRATED_GPU_PROBE` su questo sorgente, linkare il bundle C
generato e chiamare `run_xenos_triangle_probe()`. Non linkare due copie dello
stesso sorgente nello stesso eseguibile; usare il target separato permette
di conservare il confronto con l'XEX offscreen precedente.

## Criterio di accettazione

Per 64x64, apice rosso (32,8), base verde (8,56), blu (56,56).
Confronto baricentrico in BGRA con tolleranza 12 livelli sui pixel
interni distanti dai bordi; guard band di circa 3 pixel lungo i bordi;
zona esterna nera esatta; alpha 255; copertura 1024..1280 pixel
(area teorica 1152). Il secondo frame deve essere completamente ciano.
Il test host static_assert rifiuta immagine vuota, RGB invertito,
triangolo capovolto e buffer troncato. L'immagine in
`game:\\jet2_shader_readback.ppm` è il readback reale a 128x64, non una
ricostruzione dell'oracolo né screenshot desktop.

Marker richiesti in Xenia Windows WARP/D3D12 o Vulkan reale
(non `gpu=null`):

```
XENON_SHADER PASS: two shader modules and graphics pipeline
XENON_SHADER pixels: inside=... outside=... coverage=... errors=0
XENON_SHADER PASS: RGB triangle, guarded coverage, interpolation and cyan control
XENON_SHADER IMAGE: jet2_shader_readback.ppm
exit: status 0
```

Conservare il PPM e controllarne visivamente e numericamente il contenuto.
Il gate non dimostra l'uscita su schermo fisico Xenos e non misura performance:
serve ulteriore test su console reale. Compilazione host sintattica di
pipeline e bundle con header fissati e -Werror verificata;
oracolo static_assert verificato. Il target PowerPC/XEX e l'esecuzione
con GPU Xenia devono essere verificati dal job successivo.
