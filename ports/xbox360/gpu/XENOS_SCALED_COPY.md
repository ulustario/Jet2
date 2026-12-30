# ScaledCopy originale (non enhancement)
Host/device.cpp può richiedere copia tra due render target wide di dimensioni
diverse anche quando renderScale=100. Originale DrawOver usa SV_VertexID e
nessun vertex buffer, non è espandibile nel fallback Xenia. 
La factory Xenos offre XenosScaledCopy (macro JET2_XENOS_DISPLAY) con
compositore vertex esplicito e quattro PS offline equivalenti al codice
originale: n=clamp(ceil(max(sw/dw,sh/dh)),1,4), k.xy come nel gioco,
n*n tap bilineari, ordine y/x, divide RGB per n*n, alpha=1.
Niente supersampling o opzioni nuove. Limite 1080p.
Il package --include-present genera shader compositore e scale n1..4;
anche fixture genera questi shader. Host target dovrebbe sostituire
soltanto ScaledCopy con call di helper, HostFatal se false, conservando
percorso desktop intatto.

Il gate compositor ora include checkerboard 64→64,64→32,48→16,64→16,
alpha della sorgente 50 e risultato 255; controlla pixel con tolleranza 1.
Marker XENON SCALE PASS. Host syntax PASS, runtime non ancora confermato.
