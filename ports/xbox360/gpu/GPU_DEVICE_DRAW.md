# Gate reale gpu::Device::Submit

CMake: XENOS_DXC, XENOS_SPIRV_VAL, XENOS_XOST_ROOT (toolchain host già
compilata), XENOS_GPU_DEVICE_WIN32_INCLUDE. Target jet2_xenos_gpu_device_draw.
Riusa i due HLSL sintetici già validati via DXC con SPIR-V1.0; converte a
container nativo offline tramite writer V4X. Firma gpu::Draw vera e classe
concreta gpu::Device, non una seconda implementazione fixture.

Draw numero 1 attraverso geometry persistente espansa e UBO tint, draw 2
usa stream dinamico, stessa texture e UBO nuovo. Guard band ciano, rettangoli
annidati, oracle 4096 pixel tolleranza 1 per roundoff, file PPM.
Marker XENON DEVICE DRAW PASS e runtime compiled/read=0. Host syntax PASS;
XEX e runtime Xenia pendenti. Nessuna modifica di shader del gioco e asset.
Limite target interno: render target e depth non oltre 1920x1080.
