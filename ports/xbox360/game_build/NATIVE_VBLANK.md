# Timing hardware: vblank effettivo e clock pre-init

Il provider WSI GPU 8d6f7508 espone XenosReadPresentCounters e XenosWaitVBlank.
Sul target DISPLAY, VBlankThread conta soltanto i delta reali e notifica le callback,
con attesa limitata a 1 s e diagnostica timeout. D3DDevice_BlockUntilVerticalBlank usa
la stessa fonte dopo la creazione del device. Nessun incremento fast sintetico DISPLAY.
Il profilo OFFSCREEN mantiene il timer di test; prima della WSI anche i worker CRI
usano il QPC come semplice pacing, non come misura vblank fisica.

Clock QPC nativo inizializzato lazily e condiviso fra audio/renderer. Prima
InitDevice lasciava frequency=0, causando divisione zero se CRI chiamava il timer.
Nessun reset dell'origine quando si crea il device. s_device, callback/count e ticks
condivisi sono atomici sul target; desktop invariato. Il timing gameplay 59.94 resta
quello originale e non viene rimisurato qui.

D3DDevice_GetRasterStatus DISPLAY fallisce con diagnostica esplicita, perché il
backend non espone scanline. I test OFFSCREEN possono usare il percorso timer
sintetico già dichiarato. CMGameGL::WaitForVBlank(mode) verrà adattata nel
native stage per mode 0 (vera attesa vblank); mode 1/2 richiedono scanline
non disponibile e non sono ancora validati su hardware. Nessun chiamante
diretto trovato nel sorgente originale.

Compilazione syntax completa host/device.cpp con firme GPU effettive PASS su host.
Test `native_preinit_clock_regression.cpp` predisposto per vero kernel/Xenia prima
CreateDevice; non ancora eseguito su target. Vblank fisico da provare su console.
