# Integrazione progressiva nel gioco

Primo loader effettivo: `src/JSRF/Files/WideStage.cpp::LoadGrindPathRecord`.
`x64/wide.py` collega già questo loader agli oggetti di stage tipo 2 e 3, passando `entry->size`.
La variante big-endian converte i tre DWORD di intestazione e ciascuno dei sei float di ogni nodo,
costruendo un blocco nativo di proprietà del record. La variante little-endian resta invariata.
Il parser condiviso è ora `src/JSRF/Files/Xbox360Disc.hpp`: i test esistenti lo includono mediante
il file di compatibilità in questa cartella, senza una seconda implementazione.

Verifica con sole fixture sintetiche:
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=undefined ports/xbox360/data/grind_path_test.cpp -o /tmp/grind-path-test
/tmp/grind-path-test
```

Le prove verificano coordinate/normalizzazioni numeriche, proprietà del blocco, buffer disallineato, taglio,
offset e count fuori intervallo. Restano da verificare la compilazione PowerPC del gioco e gli asset locali.
Non è una conversione dell'intero StgNN_.bin: prima dell'invocazione anche FileSectionEntry e gli altri
offset del contenitore devono essere decodificati. Le mappe intere e i nodi delle collisioni richiedono
la stessa politica per riferimenti, array e float. Animazioni e telecamere richiedono conteggi e dati
completi, non solo il loro header; texture e mesh non possono essere scambiate integralmente a DWORD.
