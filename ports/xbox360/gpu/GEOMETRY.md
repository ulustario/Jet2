# Geometria indicizzata e stato renderer

Riferimenti reali nel fork:
- `host/gpu.h`: gpu::State, Draw, Geometry, Device.
- `host/gpu_vulkan.cpp`: Build (densifica attributi ATTRn, float4),
  CreateGeometry (uint32 sorgente, riduzione a uint16), Submit (firstIndex,
  vertexOffset, blend/depth, descriptor).
- `host/shaders.cpp`: InputHeader / InputRegisters, cbuffer VSC b0,
  PSC b1, HLSL costruito dal programma e dallo stato NV2A.
- `host/dxc.cpp`: DXC vs_6_0/ps_6_0, -fvk-use-dx-layout,
  -fvk-t-shift 2 0, -fvk-s-shift 6 0, -fspv-target-env=vulkan1.1.

## Implementazione riusabile

`xenos_render_state.hpp` converte il vero contratto di gpu::State
tramite template: topology, cull/frontFace, wireframe solo se supportato,
depth test/write/compare, stencil compare/mask/reference/op, blend factor/op
e write mask. Non dipende da windows.h, rifiuta valori fuori range o depth
senza attachment e usa strutture Vulkan 1.0.
`vertex_layout` densifica 16 bit ATTRn in location e offset float4
verificando stride e limite. `index_info` valida indici e determina
uint16/uint32, `narrow_indices` verifica capacità. Sono valori CPU nativi,
non blob LE letti dai file; il layer configura fetch endian.

`xenos_buffer.hpp`: upload condiviso tra gate texture e geometria;
memoria coerente idonea per tipo di buffer, nessuna duplicazione del
codice di staging.

## Gate reale

Target separato `jet2_xenos_geometry.xex`: usa i due shader RGB già
validati dal triangolo, D24S8 e due pipeline (opaca e trasparente).
Quattro quad sintetici con vertex order volutamente permutato, 3 junk
indices, firstIndex=3, baseVertex=4*n. L'ultimo draw usa indici uint32
(oltre al uint16 dei primi tre); verifica il tipo, non ancora un indice
oltre 65535. Disegna verde vicino, rosso lontano, blu alpha 128 con
depth test ma senza depth write, giallo che deve risuperare il blu.
L'oracolo verifica cromia, alpha, depth rejection, blend, assenza di
depth write su trasparenza, guard band ai bordi e frame ciano di
controllo. Host static_assert rifiuta simulazioni con depth disabilitato,
depth write erroneo o blend disabilitato. Nessun asset del gioco.

Stesso CMake/pin di TRIANGLE.md, compilare:
```sh
cmake --build /tmp/jet2-xenos --target jet2_xenos_geometry
c++ -std=c++17 -Wall -Wextra -Werror \
  -I/path/to/vulkan4xenon/third_party/vulkan-headers/include \
  ports/xbox360/gpu/geometry_state_test.cpp -o /tmp/geometry-test
/tmp/geometry-test
```
Marker GPU Xenia:
```
XENON_GEOMETRY PASS: D24S8, indexed buffers, opaque and transparent pipelines
XENON_GEOMETRY pixels: checked=... errors=0
XENON_GEOMETRY IMAGE: jet2_geometry_readback.ppm
XENON_GEOMETRY PASS: uint16/uint32 indices, firstIndex, baseVertex, depth rejection and alpha blend
exit: status 0
```
PPM reale 128x64, primo frame geometria e secondo frame ciano.
Sintassi host e test static_assert verificati, XEX/runtime ancora da
verificare sul runner con GPU. Non conferma uscita sul display fisico.

## Prossimo ostacolo dei materiali reali (non ipotetico)

Il backend PC crea 12 binding: UBO 0..1, sampled images 2..5,
samplers 6..9, sampled images 10..11 (t4/t5 senza sampler). V4X
`src/descriptor.c supported_type` ammette SOLTANTO UBO (anche dynamic)
e combined image sampler, quindi questa layout fallisce prima di
qualunque draw. Occorre tradurre gli shader HLSL / SPIR-V 1.1 in
SPIR-V 1.0 e combinare immagini/sampler al confine shader/reflection.
Non cambiare binding a caso: t4/t5 senza sampler e Texture.Load
richiedono analisi per istruzione, come le coppie tN/sM non uguali.
Conservare b0/b1 e layout DX; eventuale rewriter deve validare resource
pairing e limiti. Per ogni shader: conservare source hash, flags/stage,
SPIR-V validato, container Xenos xost e metadati risorse; bundle offline
preferibile, cache runtime V4X versionata. Il compilatore xost supporta
subset SM3: niente bitwise, limiti 64 registri per stage, loop max 255,
alcune forme di branch/return/discard non supportate (docs/SUPPORT.md).
Testare shader effettivi generati (non un semplice cambio numero di
versione) e conservare fallback solo se esplicitamente validato. Il
backend PC resta intatto.
