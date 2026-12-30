# Primo backend gpu::Device Xbox 360 (offscreen)
Implementa vera interfaccia host/gpu.h, factory esplicita
gpu::CreateXenosOffscreen(bool cpu_indices). Texture native BGRA8, BC1/2/3,
upload mip/volume supportato da V4X, clear colore intero e rettangoli, depth,
copy, read BGRA, geometry native oppure espansa, lookup shader dal bundle
C offline, Submit con render pass e real pipeline/descriptors. Wait per
operazione: durata di risorse sicura, ma non architettura prestazionale.
Shader vengono conservati fino alla distruzione Device, come interfaccia
che non espone Release(Shader*).

Flag cpu_indices true solo per test Xenia DMA index draw (test SDK diretto
fallito su WARP), false per il percorso nativo hardware da collaudare.
Espansione condivisa, rifiuto shader VertexIndex (ispezione SPIR-V) prima
del draw. Nessuna modifica alle piattaforme desktop.

Gate `jet2_xenos_gpu_device` se CMake riceve XENOS_SHADER_PACK_DIR e
XENOS_GPU_DEVICE_WIN32_INCLUDE (overlay windows.h target). Esegue davvero
la classe gpu::Device: clear, partial clear, copy, readback 4096 pixel,
lookup e creazione moduli reali, geometry espansa e rifiuto indice errato.
Oracle BGRA rosso/blu. Marker `XENON DEVICE PASS`. Compila host con
originale gpu.h (firme reali); target e runtime da verificare in CI.

Limitazioni dichiarate: non è renderer finito; Render() con Submit non è
ancora testato da questo gate. No swapchain o present (EndFrame/Present
falliscono esplicitamente), niente MSAA o generateMips, Read solo BGRA,
no HDR output, feedback texture propria o letture depth attachment nello
stesso pass non supportati (fail esplicito), shader non catalogati
ritornano null. La fase seguente integra un draw con fixture HLSL compatibile
e readback, poi display/swapchain, pass caching, UBO/geometry frame ring e
descriptor/pipeline cache. Niente prestazione dichiarata finché misurata
su hardware reale.
