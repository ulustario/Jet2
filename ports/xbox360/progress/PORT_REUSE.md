# Confronto con port Xbox 360 indipendente (MIT)

Riferimento pubblico: [EduDicaseGameplay/JetSetRadioFuture-X360](https://github.com/EduDicaseGameplay/JetSetRadioFuture-X360), head osservata `321acc481740a962aa0849fab8aebe274299c786`. Lettura del README, script build, inventario runtime e singoli file sorgente MIT; nessun eseguibile originale, SDK proprietario, codice gioco generato o asset scaricato. **Nessun codice del progetto esterno è incorporato in Jet2 da questa analisi.**

L'autore dichiara prova di tutte le 14 location su console reale, 720p/30 fps target con cali, cache al primo avvio. Dichiara anche filmati saltati e salvataggi/storia/boss/finale non ancora provati. È una prova di fattibilità dichiarata dall'autore, non un benchmark indipendente o una conferma di port completo.

| Componente pubblico MIT | Riuso valutato | Decisione nel port Jet2 |
|---|---|---|
| `x360/build_runtime.ps1`, `build_xex.ps1` | metodo unità indipendenti, errori per file, link e build incremental | Riusare il metodo già implementato con CMake/Ninja e xsdk; non richiedere XEDK/Visual Studio 2010. |
| `x360/runtime/core/input.cpp` | parser script input deterministico per smoke, scheduler generico; mappa RB/LB a black/white analogo al nostro backend | Candidato riuso diretto del parser solo se colma un gap, con bounds e gating test-only, mantenendo notices MIT. API XInput XDK va adattata. Non creare pad fantasma nel gioco normale. |
| `x360/runtime/kernel/files.cpp`: Normalize/WildMatch/ResolvePath e completion | algoritmo portable ma backend I/O e handle sono XDK/guest | Studiare invarianti e race; provider filesystem già nativo nel nostro ramo, non sostituire/duplicare. Riuso diretto solo di utility veramente indipendenti e mancanti, con licenza. |
| `x360/runtime/game/jsrf.cpp`: map-tour, telemetria/frame pacing | test sequenze missioni a intervalli, profili A/B, misurazione prestazioni | Adattare l'idea a metodi tipizzati CActSequence/CMission originali. I raw offset/guest address e impostazioni 30 fps non sono compatibili con il nostro ABI source e non si importano. |
| `x360/runtime/gpu/{vertex,texture,shaders,xenos,render_thread}.cpp`, `x360/runtime/xdk/d3d8.cpp` | caching GPU buffer, riduzione copie, formati/texture, traduzione stato | Studiare algoritmi indipendenti. XDK Direct3D9/Xenos API richiede adattatore per Vulkan4Xenon; provider reale nostro già implementato, non copiarlo integralmente. |
| `x360/runtime/audio/xaudio2.cpp`, `x360/runtime/xdk/dsound.cpp`, `x360/runtime/kernel/guestlock.cpp` | separazione mixer/thread del gioco, sincronizzazione | Valutare metodi, nostro backend SDL-xenon conserva 48 kHz e audio originale; XAudio2 XDK necessita adattamento. Non importare lock globale guest senza misura. |
| `x360/runtime/kernel/boot.cpp` e `cpu/x86_context.h`, `game/native.cpp` | caricamento XBE, TLS/ordinal imports, dispatch guest x86, emulazione registri | **Incompatibile**: il nostro XEX deriva dai sorgenti nativi Jet2Decomp, non esegue o carica XBE originale. Non importare codice generato né dipendere da XBE al bootstrap. |

Per qualsiasi copia futura autorizzata del codice MIT, conservare il copyright e il testo LICENSE/THIRD_PARTY di origine; alcuni moduli dell'altro progetto derivano da altri progetti MIT. Registrare file, commit, delta e test. Se l'idea è indipendente (es. workload map-tour), implementarla con i tipi nativi del nostro ramo invece di trasferire offset. Il [Vita port](https://github.com/AngeloGalav/jet2-vita/blob/main/vita/README.md) conferma utile separazione sorgenti 32-bit/portabilità e staging per TU; non è garanzia di prestazioni Xenon.

I percorsi condivisi con gli agenti:
- GPU `x360/runtime/gpu/{backend.h,render_thread.cpp,shaders.cpp,shaders.h,state.h,texture.cpp,texture.h,vertex.cpp,vertex.h,xenos.cpp}`, `x360/runtime/xdk/{d3d8.cpp,d3d8.h,layout.h}`.
- Audio `x360/runtime/audio/{audio.h,xaudio2.cpp}`, `x360/runtime/xdk/{dsound.cpp,hle.h,layout.h}`.
- CPU/storage `x360/runtime/kernel/{boot.cpp,files.cpp,guestlock.cpp,memory.cpp,memory.h,objects.cpp,ordinals.cpp,rtl.cpp,threads.cpp,xboxkrnl.cpp}`, `x360/runtime/cpu/{atomics.cpp,dispatch.cpp,x86_context.h,x86_ops.h}`.

**Priorità invariata:** port source-based open xsdk/V4X, fedeltà/stabilità originale, niente frame-rate cap o feature prelevate solo perché l'altro port le usa.
