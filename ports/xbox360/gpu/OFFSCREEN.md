# Prova Vulkan4Xenon offscreen (seconda fase)

Base Jet2: db084a525491a915ec1ac17de8771176e5646cc0.
Layer verificato da sorgenti: vulkan4xenon 077b5e2a6e1d2944922e1402c712b5e50bcc3740;
xsdk 6fc921789543ca47eb869419dfef9fac35912999.
L'obiettivo è la prima prova su target della queue e di un resolve reale Xenos,
non la grafica JSRF completa.

- `xenos_device.hpp`: usa il bootstrap esistente; verifica la singola famiglia
  grafica, supporto present quando richiesto, feature opzionali, ottiene VkDevice
  e VkQueue senza dipendere da SDL; non usa API Vulkan 1.1. Integrazione futura
  in CreateDevice di Jet2 solo per target 360.
- `xenos_offscreen_probe.cpp`: BGRA8 64×64, un'immagine optimal/attachment,
  un buffer transfer-dst host-visible/coherent (preferisce cached fra i tipi
  ammessi dai requirements), una render pass, framebuffer, due clear/store e
  copy-to-buffer in due regioni non sovrapposte, fence, readback. Verifica
  tutti gli 8192 pixel: primo rosso (BGRA 00 00 FF FF), poi ciano (FF FF 00 FF).
  Il buffer è inizializzato a 0xA5 prima del submit; niente pass se non copiato.
  I clear sono loadOp=CLEAR/storeOp=STORE, non vkCmdClearColorImage (CPU).
  La layer documenta che una render pass senza draw risolve realmente l'EDRAM
  (tests/test_copies.c::record_draws). Nessun shader necessario a questo gate.
  Se un fence fallisce, tenta idle limitato prima di distruggere le risorse,
  senza liberarle in volo se il device è perso.
- `xenos_device_test.cpp`: mock delle chiamate per success/errori,
  famiglia assente, feature non supportate, surface, queue nulla/cleanup,
  scelta memoria a maschera. Per eseguire il test host:
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic \
    -I/path/to/vulkan4xenon/third_party/vulkan-headers/include \
    ports/xbox360/gpu/xenos_device_test.cpp -o /tmp/xenos-device-test
/tmp/xenos-device-test
```

Entrambi i file C++ superano la compilazione sintattica host con GCC17 e
gli header reali pinned Vulkan/xsdk (-Wall -Wextra -Werror -pedantic, SDK
header in -isystem per flexible array C). Runtime host mock da eseguire in
ambiente scrivibile; non dichiarato passato. Nessuna compilazione PPC/azione
GitHub lanciata in questo ramo.

## Gate PowerPC e collaudo
Con toolchain xsdk e libvulkan4xenon.a già compilate (come nel workflow port):
```sh
cmake -S ports/xbox360/gpu -B /tmp/jet2-xenos -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/xsdk/cmake/xsdk.cmake \
  -DXSDK_TOOLCHAIN=/path/to/xsdk-gcc -DV4X_ROOT=/path/to/vulkan4xenon \
  -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/jet2-xenos
```
Eseguire jet2_xenos_offscreen.xex in **Xenia con GPU D3D12/WARP o Vulkan**
(se l'emulatore supporta l'accesso diretto xsdk al motore grafico) e su console
RGH. Marker richiesti:
- XENON_GPU PASS: Vulkan device + graphics queue (offscreen)
- XENON_GPU PASS: 8192 BGRA pixels, two render-pass clear resolves and readback
- exit: status 0

Il backend GPU null non valuta rendering. Una prova positiva su Xenia con
renderer software conferma readback in ambiente emulato, non timing/proprietà
elettriche né display reale sulla console. Xenia non espone il controller
display Xenos a xsdk; non facciamo swapchain. Un errore in xsdk_gpu_open,
fence o readback va diagnosticato senza trasformare il risultato in PASS.
La compilazione degli shader JSRF, pipeline di draw, texture, sincronismo e
present restano da integrare. Per mantenere indipendenza dagli altri gate,
il probe è un XEX separato; `run_xenos_offscreen_probe()` è riutilizzabile
compilando con JET2_INTEGRATED_GPU_PROBE.
