# Confine payload texture Xbox → BGRA8 GPU

`host/textures.cpp` ora usa `host/texture_bytes.h`:
- Tutte le conversioni packed originali leggono il payload LE
  esplicitamente, scrivono B,G,R,A come quattro byte; nessun cast
  uint16/32* non allineato, nessuna dipendenza da endian CPU. BGRA
  nativo conserva il percorso memcpy. YUV 4:2:2 dispari o buffer
  troncato viene rifiutato, non trasformato a metà.
- Unswizzle copia byte della texel; per BC1/2/3 originali nessun
  cambiamento dei byte dei blocchi, restano LE (il layer V4X fa tiling
  e swap necessari).
- Hash per replacement mantiene esattamente hash LE originale anche
  su PowerPC, inclusa lettura non allineata. Solid alpha BC1/2 e BGRA
  accedono a bytes LE, BC3 resta non solido come in precedenza.
- HostTextureShows legge il byte alpha BGRA corretto.
- Dump salva SDL ARGB8888 numerico nativo (skin::DecodeBlock già
  emette valori numerici); la conversione verso GPU non modifica il
  contratto PNG/UI. I texture replacement Sheet/Mod in questo file
  preparano staging BGRA per PowerPC, nessuna copia aggiuntiva su LE.

Il test sintetico non dipende da asset reali, valida formati packed,
rgba/bgra, YUV, fallback, bounds, LE hash conosciuto, alpha e upload
da valori ARGB numerici. Static_assert host passato; il ramo BE
native_argb_to_bgra va provato realmente su PowerPC.

```sh
c++ -std=c++17 -Wall -Wextra -Werror ports/xbox360/texture_bytes/texture_bytes_test.cpp -o /tmp/texture-bytes
/tmp/texture-bytes
cmake -S ports/xbox360/texture_bytes -B /tmp/xenos-bytes -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/xsdk/cmake/xsdk.cmake \
  -DXSDK_TOOLCHAIN=/path/to/xsdk-gcc -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/xenos-bytes
```
Marker target Xenia anche GPU null:
`XENON_TEXTURE_BYTES PASS: Xbox LE rows, BGRA bytes, alpha solid, stable LE hash`

Rimangono da esaminare upload di bitmap calcolate in `host/skins.cpp`,
`host/snow.cpp` che passano vector<uint32_t> numerici direttamente al
GPU. Non sono stati modificati qui. Il presente delta riguarda il
percorso payload texture originale e i replacement interni a textures.cpp;
nessun sorgente dell'asset o byte di gioco aggiunto.
