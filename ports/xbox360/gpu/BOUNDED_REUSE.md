# Riuso limitato per renderer stock

Dopo PASS del vero gpu::Device Submit/Compose, riduciamo allocazioni
per draw senza cambiare render state o introdurre opzioni. 
- 128 pipeline LRU massimo: VS/PS immutable pointer, stato completo,
  stride, formati colore e depth. Single sample baseline. Render pass
  compatibility Vulkan (format/samples/subpass uguali; load/store e
  framebuffer non fanno parte della chiave), dynamic stencil reference/
  scissor/viewport/blend constants fuori chiave.
- 64 sampler LRU massimo, key stato originale. Oggetti espulsi distrutti
  solo dopo queue wait già sincrona; ultima cache non accumula build.
- Un descriptor pool/set per pipeline, riscrive ogni binding richiesto
  prima del draw, nessun descriptor stale usato. Queue completata prima
  della modifica di uniform, sampler o texture.
- Due uniform scratch buffer, crescita geometrica da 256 byte fino a
  maxUniformBufferRange esposto dal device; nessun archivio per draw.
  Scrive dati correnti e range richiesto, sempre. 

Gate Device Draw preserva oracle 4096 pixel; in due draw identiche per
pipeline/sampler ma UBO e scissor differenti deve osservare 1 miss/1 hit
pipeline, 1 miss/1 hit sampler, 1 alloc uniform 256 byte, 0 shader
runtime compile/read. Marker XENON DEVICE REUSE. Host syntax PASS;
actual target run in attesa. Nessuna prestazione rivendicata; il backend
resta sincrono. Passo seguente, dopo il test, scratch geometria dinamica
e batching con fence/lifetime verificati. Non aggiunge migliorie.
