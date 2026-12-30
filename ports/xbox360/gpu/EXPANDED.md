# Fallback espansione indicizzata preservando Draw

Diagnostica Xenia WARP ha mostrato index fetch 0 pixel per tutti i
casi Vulkan4Xenon firstIndex/binding offset, uint16/32 BE/LE, mentre
nonindexed stessa pipeline 496 green. NON deduciamo che hardware
Xenos reale fallisca: xsdk test_indexed è passato su console.
Il fallback è un percorso aggiuntivo, non una sostituzione obbligata.

`xenos_expand_indices.hpp`: input CPU float4 per ATTR del vero gpu::Draw,
stride verificato, indici uint32 nativi, rispetto di firstIndex e
baseVertex firmato, controlli out-of-bound, overflow e alias. Rifiuta
shader che leggono vertexIndex (l'espansione cambierebbe la semantica).
Il nuovo stream ha un vertice per indice, preservando ordine,
topologia (senza primitive restart), shader, material e stato
depth/blend. Predisporre cache per Geometry immutabile/versionata;
per Draw transienti misurare costo di copy e limitare `max_bytes`.

Il gate usa la *stessa identica* scena geometria: 16 vertici unici
(512 byte), indice non sequenziale e offset, espansa in 24 vertici
(768 byte; +50% rispetto ai soli vertici, +244 byte vs 512+12 di
indice uint16 condiviso senza prefisso). Stessa depth LESS, D24S8,
blend RGB/alpha e no depth write della trasparenza, stesso oracle.
Il target separato `jet2_xenos_geometry_expanded.xex` non chiama
vkCmdDrawIndexed, non tocca target originale, non abbassa oracle.
Marker `XENON_EXPANDED PASS: expanded native vertex stream and D24S8 opaque/transparent pipelines`
e `XENON_EXPANDED PASS: indexed source expanded to nonindexed draw streams, depth rejection and alpha blend`;
`XENON_GEOMETRY pixels: checked=... errors=0` rimane il verdetto.
PPM `jet2_expanded_readback.ppm` 128x64. Stessa CMake di GEOMETRY.md.
Host syntax e unit compile-time bounds PASS, runtime Xenia ancora
da verificare.

Performance da misurare sul gioco: rapporto indexCount/vertexCount,
bytes uploaded, cache hit, costo draw; elevato riuso indici può
aumentare parecchio memoria. Conservare native indexed per hardware
se validato; non duplicare ogni frame le geometrie statiche.
