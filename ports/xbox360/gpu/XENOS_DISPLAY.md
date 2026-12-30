# Display fisico Xbox 360 e gate compositore

Factory gpu::CreateXenosDisplay(false) (native indexed hardware; non
assumere bug hardware da Xenia), build JET2_XENOS_DISPLAY.
`pack_shader_catalog.py --include-present --dxc ... --spirv-val ...`
aggiunge due shader compositore sintetici offline e genera
jet2_present_sources.h; preserva gli altri shader catalogati.

Usa reale V4X VK_KHR_display, swapchain BGRA8 1280x720 RGB FIFO (unica
modalità disponibile alla revisione fissata), acquire con fence bounded,
disegna come color attachment (non transfer su immagine swapchain),
transizione GENERAL→PRESENT, vkQueuePresentKHR. VSync imposto dal layer;
nessuna falsa promessa di disabilitarlo. Output 720p per baseline e
target interni massimo 1920x1080. Non aggiunge migliorie grafiche.
La factory ritorna null se il display fisico non può inizializzarsi.

Xenia non prova xsdk_present_open. `jet2_xenos_gpu_device_compose` usa
stesso compositore su un'immagine offscreen reale, sfondo nero e texture
8x8 metà rossa superiore, metà blu inferiore, picture centrata 48x32
su 64x64. Oracle 3808 pixel, orientamento, bilineare, guard band, PPM.
Marker XENON COMPOSE PASS. Nessuna finta swapchain né Present no-op.
Host syntax entrambe macro PASS, XEX e runtime pendenti; WSI fisica da
collaudare su console reale. Prestazioni per-draw sync ancora non finali.
