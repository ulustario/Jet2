# Bootstrap Vulkan Xbox 360

Sorgenti verificati: Jet2 commit 9ea1d33 (host/gpu_vulkan.cpp), vulkan4xenon
077b5e2a6e1d2944922e1402c712b5e50bcc3740 (src/instance.c, src/display.c,
src/physical_device.c, src/proc_addr.c, docs/SUPPORT.md) e xsdk
6fc921789543ca47eb869419dfef9fac35912999.

Il modulo C++17 `xenos_bootstrap.hpp` prepara l'istanza Vulkan 1.0, individua
la singola GPU, costruisce il display nativo 1280x720 via KHR_display e
calcola i parametri della swapchain BGRA8/FIFO. Nei test può creare
un'istanza senza display. Non carica SDL e non chiama simboli Vulkan 1.1.

Punti d'innesto futuri in host/gpu_vulkan.cpp:
- CreateInstance: bootstrap console usa vkGetInstanceProcAddr linkato
  staticamente, VK_API_VERSION_1_0 e soltanto KHR_surface/KHR_display.
- CreateDevice: identificare physical prima di creare superficie (contrario a
  SDL su PC); interrogare vkGetPhysicalDeviceFeatures (1.0), mai
  vkGetPhysicalDeviceFeatures2; render pass e descriptor set ordinari.
- CreateSwapchain: query dei formati/mode/capabilities, applicare il profilo
  nativo, niente resize desktop, HDR o present mode non FIFO. L'uso
  COLOR_ATTACHMENT_BIT è già quello del percorso esistente.
- Creazione device: una queue grafica (famiglia 0); nessuna compute.
  Abilitare soltanto feature pubblicizzate dalla layer e swapchain se display.
- Shader: Jet2 oggi genera HLSL per DXC; il layer accetta SPIR-V, anche
  compilazione runtime via xost se non trova un bundle. Ma il sottoinsieme
  Xenos non accetta istruzioni bitwise, certi flow e shader model moderni:
  inventario e compilazione offline delle varianti effettive prima di
  tentare runtime. Non confondere API 1.0 nominale e compatibilità totale.
- Memoria GPU: heap dichiarato 256 MiB (budget, non misura), allocazione
  fisica a pagine 64 KiB; tipo 1 cache CPU solo per transfer-only, GPU non
  lo legge. Valutare allocazioni/sincronizzazione e limiti di memoria
  condivisa, non copiare il budget PC.
- Formati: interrogare supporto BC1/2/3 singolarmente; una feature BC globale
  può mancare senza implicare assenza di tutti i formati compressi.
  Niente HDR nella prima versione.

Comando test host con i veri header Vulkan usati dal layer:
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=undefined \
    -I/vulkan4xenon/third_party/vulkan-headers/include \
    ports/xbox360/gpu/xenos_bootstrap_test.cpp -o /tmp/xenos-test
/tmp/xenos-test
```
Il driver è simulato: il test controlla la richiesta 1.0, enumerazione
display, superficie, errori, formato BGRA8, FIFO e assenza di dipendenze SDL.
Non certifica hardware, GPU o Xenia; Xenia non espone il display controller
Xenos (l'avvio CPU è separato dalla presentazione). Da integrare nel renderer
e provare su console reale, quindi aggiungere shader e draw.
