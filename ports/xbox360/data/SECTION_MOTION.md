# FileSection e Motion: adattamento big-endian Xbox 360

- `Xbox360Section.hpp`: cursore sui record del formato FileSection originale (header 16 byte, count a +4; entry 16 byte, offset/next/size a +0/+4/+8). Gli offset sono relativi alla sezione. Il preflight verifica il buffer e la catena prima di restituire record, senza relocation o scritture. Richiede una catena crescente; non dereferenzia il next finale. Il contenitore non è ancora inserito nei chiamanti esistenti: serve propagare la lunghezza reale.
- `Xbox360Motion.hpp`: decodifica l'animazione completa (MotionDisc di 8 byte, BoneKeysDisc di 16 byte), non solo l'header. Usa View per interi e float little-endian e decodifica translation/scale come tre float, rotation come tre short con segno. Verifica bounds, conteggi, canali conosciuti, frame positivi rappresentabili come short, riferimenti rispetto ai metadati e overflow prima di allocare. Mantiene 32 record di riserva (default) e l'ownership di un'unica allocazione, con limite difensivo di 64 MiB.
- `WideLoadMotionCopy(data,size)` usa il decoder solo su big-endian; corpo storico identico sulle piattaforme little-endian. Il loader Progress usa questa variante con dimensione tramite la trasformazione di x64/wide.py. Si tratta di un singolo punto d'integrazione con dimensione, non di un port completo: WideLoadMotion (senza lunghezza), relocation dei contenitori, modelli, camera e tutti gli altri chiamanti rimangono da adattare. Le assunzioni sui formati devono essere confrontate con dati autorizzati. Test sintetici, nessun asset reale.

## Test host

```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=undefined ports/xbox360/data/section_motion_test.cpp -o /tmp/section-motion
/tmp/section-motion
```

Sintassi verificata con GCC in C++17 (warning come errori); l'esecuzione e la compilazione PowerPC vanno confermate nell'ambiente di integrazione. I test sintetici coprono dati disallineati, pose complete, valori con segno, payload indipendente dopo la copia, canali assenti, catena malformata, overflow e troncamenti.
