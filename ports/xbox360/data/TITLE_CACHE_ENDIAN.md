# Boot: cache tables e title / playdemo

- Cache00..08.tbl / DmCache: Xbox360Cache.hpp verifica count <=256 (bitmap CCacheBuilder), offset array allineato e stringhe NUL entro 260, drive D/A e prefisso Media, rifiuta traversal e overlap metadata. Su PPC32 WideRelocateCacheTable effettua relocation in-place dopo preflight, perché i puntatori nativi sono 4 byte; PC non cambia. Native helper patcha i due reader con fileSize, su errore libera file e non pubblica tabella corrotta. Corregge inoltre i due bug originali del bitmap (loop con pathIndex anziché index, IsTableDone accesso oltre riga e underflow count0), bit shift unsigned, senza modifiche desktop.
- Title.dat e Title.bin usano le due sezioni comuni, staged texture/model e copie keys/motions con WideOwn sul bin residente. Title.dat viene prima, Title.bin verifica copertura part keys prima del bind stato6. I 7 modelli e motion0 sono obbligatori perché CTitleScreen li usa senza controllo null. Texture assenti sentinel 0xFFFFFFFF come originale.
- Xbox360Demo.hpp ricostruisce header, DemoEntry, PlayerRecord e DemoCamEntry dai layout documentati. Limita stream input al successivo offset strutturato, verifica sentinel bit15 frames e count nonzero, quattro WORD LE per record (non DWORD swap), camera key native bounded, offset/path, evitando sovrapposizioni non identiche. WideLoadDemoSized copia PlayerStart + stream, camere, camera motion e DemoEntry; pubblica solo dopo successo e registra ogni blocco su file sorgente. readTitle e readEnding playdemo dopo FinishRead + fileSize BE. MissionCode numerico e CPlayDemo legge chapter con shift anziché overlay byte, PC preservato.
- Helper native32_endian.py aggiornato per TitleFiles, CPlayDemo, CacheCarEndingFiles e CCacheBuilder; applicazione strict su quei 4 file reali verificata. Non allarga puntatori PPC32. Nessun asset reale incluso.

## Test sintetici
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined ports/xbox360/data/title_cache_endian_test.cpp -o /tmp/title-cache
/tmp/title-cache
```
Cache path bounded (case-insensitive), traversal/count/no NUL, bitmap 0/255/256; demo header disallineato, replay run native WORD, camera animata completa, sentinel/overlap/offset invalidi. Sintassi GCC C++17 PASS. Runtime host/PPC e GPU da verificare. Assunzioni conservative su layout, state replay e camera key bounds da confrontare con dati autorizzati. Garage.bin/dat, ending texture e save schema (agente CPU) ancora separati.
