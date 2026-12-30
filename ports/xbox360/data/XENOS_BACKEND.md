# Backend Xbox 360: percorso minimo

Obiettivo: parità con Xbox originale prima di HDR, supersampling o miglioramenti.
Il gioco usa già `host/gpu.h::Device`; non scrivere un secondo renderer lato gioco.
Il futuro quarto backend deve essere istanziato in `host/device.cpp` solo dal target Xbox 360.

| Interfaccia esistente | Implementazione 360 |
|---|---|
| CreateTexture / Release | allocazione nativa Xenos, BGRA8/BC1/BC2/BC3/depth iniziali; upload con row/slice pitch e conversione dei componenti documentata per formato |
| ClearColour / ClearDepth / Copy / Read | render pass Vulkan 1.0, transizioni/resolve espliciti, staging per lettura; verificare confronto pixel su console |
| CreateGeometry / Release | upload dei vertici, indici 16/32 bit secondo dati disponibili; layout e ordine byte distinti dal CPU-native |
| CreateShader / ShaderCached | inventario delle permutazioni HLSL generate da Jet2; bundle offline Xenos via glslang-xenon/xost, nessun DXC dinamico |
| Submit / Prepare | pipeline cache per State; framebuffer, render pass, descriptor set, sampler e uniformi; niente dynamic rendering obbligatorio |
| EndFrame / Present / Resize | display Xenos/KHR_display, risoluzione e scaler della console; niente SDL surface |
| Samples / SetHdr / GpuTime | inizio 1 sample, HDR disabilitato, valori non supportati espliciti |

Dipendenze concrete: Vulkan4xenon espone Vulkan 1.0, mentre gpu_vulkan.cpp oggi pretende 1.1 e
chiama vkGetPhysicalDeviceFeatures2; non abbassare il numero di versione alla cieca. Il ramo
D3D11/Metal resta intatto. SDL-xenon fornisce input e audio, non una superficie video da usare
come su PC. Distinguere il null renderer di test dalla grafica valida: Xenia senza display
controller può dare un esito utile per CPU e log ma non certificare la presentazione Xenos.

Ordine dei test:
1. programma XEX indipendente: memoria e log;
2. decoder e caricamento dati sintetici PowerPC, renderer null;
3. texture semplice, shader precompilato, triangolo e readback; test hardware su 360;
4. modello e camera, supporto dei formati effettivi e dei blend del gioco;
5. stage completo, menu, controlli, audio e stabilità, quindi prestazioni.
Non è ancora un backend compilabile; questo documento fissa i confini e le prove.
