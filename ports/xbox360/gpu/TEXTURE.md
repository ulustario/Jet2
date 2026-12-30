# Gate texture native Xbox 360

Target separato `jet2_xenos_texture.xex`: riusa il dispositivo, target
offscreen, render pass, fence e readback già adottati dal test RGB.
Aggiunge una pipeline grafica con texture native, vertex buffer di sei
vertici UV, sampler nearest, descriptor set distinti e caricamento
tramite staging. Usa solo dati sintetici.

## Formati

Vulkan4Xenon dichiara `textureCompressionBC=false` perché la feature
globale prometterebbe tutti i BC. Per ciascun formato si verificano
`vkGetPhysicalDeviceFormatProperties` (sampled) e
`vkGetPhysicalDeviceImageFormatProperties` (sampled + transfer dst;
8x8, mip 1, sample 1). Non si abilita una feature falsa e non si
richiede il bit Vulkan 1.1 TRANSFER_DST delle format properties.

- BGRA8: quadranti RGB/giallo con alpha variabile.
- BC1 RGBA: tre endpoint primari più blocco trasparente (modo 3 colori).
- BC2: alpha esplicito 4 bit, quattro colori.
- BC3: alpha endpoint, quattro colori.

Le fixture di BC rimangono in little endian byte per byte, non si
ricodificano in endian CPU; Xenos gestisce ordine dei dati e tiling nel
layer. Attributi float nativi CPU per i vertici. Niente conversione in
RGBA non compresso dei blocchi. Ancora da fare: mipmap, wrapping,
filtraggio lineare, formati palettizzati, blend e materiali del gioco.

## Build, esecuzione

Stessi pin xsdk/V4X e build della prova TRIANGLE.md:
```sh
cmake -S ports/xbox360/gpu -B /tmp/jet2-xenos -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/xsdk/cmake/xsdk.cmake \
  -DXSDK_TOOLCHAIN=/path/to/xsdk-gcc -DV4X_ROOT=/path/to/vulkan4xenon \
  -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/jet2-xenos --target jet2_xenos_texture
c++ -std=c++17 -Wall -Wextra -Werror ports/xbox360/gpu/texture_pixels_test.cpp -o /tmp/texture-test
/tmp/texture-test
```
Il bundle shader contiene solo texture.vert/frag del layer pinned e una
risorsa sampler, con hash e versione SPIR-V 1.0 verificati. Non serve
xost o glslang runtime (shader già compilati offline nel layer).
Nessun asset del gioco, nessuna dipendenza pesante aggiuntiva in cache.

Con GPU WARP/D3D12 o Vulkan su Xenia (mai `gpu=null`), il gate verifica
1600 pixel interni e 1392 esterni per ognuno dei 4 formati, con tolleranza 2
su tutti e quattro i canali e guard band sui bordi del quad e quadranti.
Log attesi:
```
XENON_TEXTURE format supported: BGRA8
XENON_TEXTURE format supported: BC1_RGBA
XENON_TEXTURE format supported: BC2
XENON_TEXTURE format supported: BC3
XENON_TEXTURE PASS: native textures and sampler descriptors
XENON_TEXTURE BGRA8: inside=1600 outside=1392 errors=0
XENON_TEXTURE BC1_RGBA: inside=1600 outside=1392 errors=0
XENON_TEXTURE BC2: inside=1600 outside=1392 errors=0
XENON_TEXTURE BC3: inside=1600 outside=1392 errors=0
XENON_TEXTURE IMAGE: jet2_texture_readback.ppm
XENON_TEXTURE RAW: jet2_texture_readback.bgra
XENON_TEXTURE PASS: sampled BGRA8 BC1 BC2 BC3, color and alpha readback
exit: status 0
```

PPM è un mosaico RGB 256x64 contenente quattro immagini lette dal target.
BGRA grezzo 65536 byte contiene quattro frame 64x64 sequenziali, ciascuno
row-major BGRA; valida anche alpha (PPM non lo supporta).
Resta un test GPU isolato, non prova del display fisico o gioco.

Stato: compilazione host sintattica con header pinned e -Werror,
bundle C estratto compilato sintatticamente, verifiche static_assert
fixture e oracle passate. XEX e runtime GPU ancora da verificare.
