# Bootstrap e rilascio risorse nativo

Il port nativo deve entrare nella sequenza originale, ma MGameGL, font,
shader, input, audio o render target possono fallire prima che l'intero
CActMan esista. Il percorso originale presumeva normalmente una title
termination di sistema e un allocatore/inizializzazione specifici.

Il modulo staging `native32_lifecycle.py` si applica **dopo native32_core**
e solo al target PPC32. Nessun cambiamento al port desktop.

- CMusashi inizializza a null i riferimenti shader e vertex buffer, verifica
  shader necessari e risultato UnlockVertices. Release dei propri figli in
  ordine inverso, una reference per oggetto: no while che forza il refcount
  a zero. Il provider audio target ha già ShutdownAdx idempotente.
- I registri grafici originali non acquisiscono riferimenti aggiuntivi
  (CMGameGL::AddResource); Release degli oggetti si deregistra prima della
  distruzione owner. Rimuovere il callback vblank usa il sentinel -1
  documentato in LinearCurve.cpp; NULL installerebbe il callback contatore.
- CActMan conserva due render target con sentinel 0xffffffff, concordato
  con il provider CTextureSlots. Fallimento del secondo non perde il primo.
  Il distruttore lascia FileManager, SoundManager e ADX vivi durante la
  distruzione della sequenza/figli, annulla la lettura pendente prima,
  poi rilascia manager, root, target e CMusashi. Usa i link e distruttori
  originali, rispettando i nodi già segnati DELETE. Le ricerche ID sono
  limitate alla tabella effettiva.
- Jet2LifecycleClean() è un'indicazione di teardown in C: vero soltanto
  se le reference che abbiamo rilasciato sono tornate a zero e la
  contabilità azioni è scesa a zero. Non costituisce una misura della RAM
  totale del titolo; il gate di bootstrap deve controllarla dopo il
  distruttore reale. Se non torna, segnala failure, non forza la memoria.

**Prove eseguite:** staging stretto su sorgenti originali e full inventory
native-endian/native-renderer del ramo attuale, compilazione host effettiva
Musashi.cpp, ActMan.cpp, Jet2.cpp PASS con header ABI audit. Il test Python
controlla esattezza/ordine dello staging; non esegue il gioco. Nessun mock
delle risorse. L'esecuzione del vero bootstrap/distruttore PPC/Xenia è
da verificare appena chiude il linker. Una sessione completa con scena
caricata, asset autorizzati e console reale resta necessaria.

XLaunchNewImageA(NULL) conserva la terminazione immediata del titolo
(contratto originale): non trasformarla in un ritorno normale che
lascerebbe proseguire call-site che si aspettano di non tornare.
