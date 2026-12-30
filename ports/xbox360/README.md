# Prova indipendente per Xbox 360

Questo ramo sperimentale parte dal fork pubblico Jet2 e non altera il ramo main. La prova non include il gioco né asset. Compila un programma autonomo con xsdk, controlla il layout minimo della CPU e verifica il contenitore XEX2.

La compilazione positiva non è un port funzionante di Jet2: l'esecuzione deve ancora essere verificata su hardware.

Riferimenti tecnici:
- xsdk (commit fissato nel workflow)
- Jet2Decomp: struttura del motore originale
- Jet2: separazione host e overlay portabili
- JackTulli/halo3-xbox: separazione delle API e conversione offline dei dati; approccio metodologico, senza riutilizzarne il codice.

Passi successivi: inventario ABI, endian e SIMD; target dedicato del motore; memoria; renderer e shader; input/audio; menu e gameplay.
