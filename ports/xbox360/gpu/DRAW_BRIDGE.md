# Bridge draw per backend Xbox360
Le funzioni in xenos_draw_backend.hpp accettano direttamente gpu::Sampler,
gpu::State e gpu::Draw dal codice originale. Creano VkPipeline da moduli
reali cached con layout material, vertex float4 dense ATTR, blend/depth/
stencil/topologia e dynamic state che V4X 1.0 espone. record_draw registra
comando nativo indicizzato oppure nonindexed espanso. Non modifica Desktop.

La policy dell'harness Xenia può scegliere espansione CPU indicizzata perché
il test diretto SDK su Xenia WARP ha dimostrato che le draw DMA 16/32-bit non
producono pixel, mentre auto-index produce il triangolo; hardware reale non
è stato testato. Mantenere native indexed per console e una scelta esplicita
per i test Xenia; niente scelta basata su supposizioni runtime. La geometria
espansa non è semanticamente valida se shader legge VertexIndex. Il caller
deve pre-validare il format con il metadata shader e usare
xenos_expand_indices.hpp; cache solo geometry immutabile.

Per una vera Device backend occorrono ancora: ownership Texture/Geometry/
Shader e fence, gestione pass e layout, buffers UBO da gpu::Draw constants,
descriptor pool per frame, texture image/view/sampler risorse native,
presentazione display. Non chiamare record_draw se target/geometry/material
non sono validati. Lo shader package verifica i moduli ma quì non è ancora
testata una draw completa con shader del gioco. 
