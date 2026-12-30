# Contatori vblank hardware reali

gpu::XenosReadPresentCounters(Device*, XenosPresentCounters&) legge
xsdk_present_stats, contatori incrementati dal callback interrupt della
console. gpu::XenosWaitVBlank(Device*, previous, timeout_ms, counters)
attende che il contatore differisca da previous, con clock monotono
e limite iterazioni (1 ms sleep, max 1000 ms, nessun blocco infinito).
Il wrap uint32 è gestito per differenza. Restituisce false senza creare
eventi quando il display non è reale o il timeout scade. Solo device
delle factory Xenos.

Host target hardware deve usare questi contatori per callback vblank
e D3DDevice_BlockUntilVerticalBlank (anche ADX), dopo init display.
Prima dell'init o in Xenia offscreen, timer host esplicitamente pacing
software, non vblank fisico. Nessuna modifica 48k audio. Nessun dato
scanline inventato: xsdk pinned non espone API pubblica raster esatto.
Nessun presenter thread aggiunto.

Hardware smoke ora attende che tutti 360 flip siano realmente osservati
nei contatori interrupt, limite totale circa 1 s dopo ultimo Present,
e logga missed/late/system frames. Non è verifica pixel TV. 
Host syntax con header xsdk reali PASS; static_assert test della wait
normale, già avanzata, timeout, clock congelato, errore poll e wrap PASS.
Hardware/Xenia non eseguiti in questo task.
