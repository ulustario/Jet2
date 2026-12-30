# Gate replay deterministico stock

Il principio di verifica è ripreso dalla [documentazione TAS di doskutsu](https://github.com/ecliptik/doskutsu/blob/main/docs/TAS.md): ogni input tenuto resta valido sino all'evento logico successivo; il successo richiede un evento finale atteso, non il semplice scadere di un timeout. Per Jet2 non viene copiato il motore o aggiunta una modalità TAS nel gioco.

## Provenienza e limiti

`prepare_stock_replay.py` estrae dal *vero staging* lo stesso costruttore e `Exec0Default` di CPlayDemo, il costruttore CDemoCamera, la fase iniziale/finale di CActMan::RunFrame (transizioni, readInput/ActionExec, contatori), il ramo di replay state=1 e la creazione dei nuovi fronti pulsante di CPlayerInput::Exec0Default. Non altera nessuna funzione di produzione. Le chiamate missione/musica/registro azione sono confini controllati di test; non si eseguono il gioco, il player, il renderer o l'audio. Su host LP64 il solo cast DWORD di un indirizzo demo usa un cast esplicito via uintptr_t, non viene mai usato per dereferenziare.

I record RLE sintetici **LE** passano tramite `demo_input_to_native` effettivo. Il gate include due scenari demo (title/ending), attese missione-musica, due entries, fade condizionale e cancellazione finale; due sequenze replay (delete/action oppure ritorno allo state 6), conteggi RLE 2+1+2, esatto stato pulsanti/nuovi fronti. Verifica inoltre 8 cambi richiesti di pausa/evento/freezecam e lettura/input/ActionExec/contatori e hook HostStockLogicTick una volta per tick; il provider atomico reale viene verificato separatamente dal gate preinit clock. La scelta di saltare il disegno nel confine di test è indipendente dai tick; non è una misura FPS e non verifica presentazione.

Il digest FNV-1a 64 aggiornato su ogni campo logico serializzato LE è indipendente da padding, indirizzi, timebase e GPU. Ogni tick è verificato anche rispetto a valori attesi espliciti. Timeline attesa: tick 3 mission ready+musica, 5 waiting termina, 6 primo entry (3 frame), 9 cancellazione, 10 secondo (65 frame), 15 fade solo title, 75 ultima cancellazione, 76 player slots e azione demo cancellati. Il replay termina al sesto tick (5 input effettivi + fine). Digest attesi, derivati dalla timeline indipendentemente dal corpo originale:

- title: `955190ea1e17f173`
- ending: `accb88f3be853413`
- replay delete: `4b39f9d39f2983f3`
- replay state 6: `33ad94bf4596ea75`

GCC14 host ASan/UBSan: i corpi originali con correzione missionCode endian dello staging e decoder Jet2 corrente hanno prodotto esattamente i quattro digest, marker `JET2_NATIVE_STOCK_REPLAY PASS`. Il target deve ripetere l'identico confronto PPC32/Xenia; nessuna affermazione di gioco completo o di determinismo fisica reale.

## Esecuzione

Preparare prima lo staging nativo (come gli altri gate di core) e usare `ports/xbox360/simd/stock_replay_probe` con `-DJET2_PREPARED=...` e toolchain xsdk. L'XEX risultante è `jet2_360_stock_replay_test.xex`. In host passare esplicitamente `-DJET2_REPLAY_HOST=ON` e usare `ctest`.

Il passo successivo è un replay su scene reali con una copia di gioco autorizzata, hash per tick di stato player/missione/route/RNG e controlli eventi/obiettivi. Non cambiare semantica dei tick o durata delle missioni per far passare il test. Nessun asset del gioco incluso in questo gate.
