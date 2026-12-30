# Boot: Progress, jetfont, logos, SprNorm BE

CActSequence::Init richiede prima Progress.dat, poi font (texture + bank8), poi CheckSaveIntegrity e cache builder; LoadLogos arriva dopo. SprNorm può essere caricato per il messaggio errore save e poi dai menu. Audio bank8 è già coperto dall'adapter audio AddWavInfo, non modificato qui.

- Progress.dat: 4 record diretti, modelli 0/1 e motion obbligatori perché CProgress li dereferenzia. Modello2 opzionale. Preflight bounded con model decoder e motion copy, flags/Create originali, rollback e ownership indipendente (freeProgress libera). readProgress dopo FinishRead + fileSize BE.
- jetfont.dat: sei texture bounded non vuote, registrazione refs solo al successo, cleanup partial font se il successivo caricamento bank8 non completa. FontReader PC invariato.
- Logo*.dat: due slot bounded, sentinel 0xFFFFFFFF per record assente come MakeLogoTextures. readLogo BE dopo FinishRead, count pubblicato solo se successo.
- SprNorm.bin e .dat: due sezioni ciascuno, riuso plan map con bin senza tabelle; slot keys/motions preservati e WideOwn sul bin residente. Dat preflight model+texture, shared CBufferEntryList con totale node count, stessi quattro gruppi di indici per flags 0x40/2, shaderIndex 3, stage1Key index1, drawMode 2/5 e CreateShared. Rollback texture/model/entry list, nessun asset dat trattenuto dopo Create. State 2/0xB BE direttamente dopo FinishRead fileSize, mantiene stati finali e freeSprNorm originali. GetSprNorm BE bound count.
- native32_endian.py aggiornato per 4 file boot e test applicazione strict su 14 file originali reali PASS. Non modifica pointer layout PPC32. Audio/save filesystem coordinati con agenti rispettivi. SaveData layout e title/menu/garage ulteriori non inclusi in questo step.

## Test sintetico
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined ports/xbox360/data/boot_resources_test.cpp -o /tmp/boot-resources
/tmp/boot-resources
```
Progress richieste/hole, font 6 BC1 raw e font troncato/hole, logo 2 con sentinel, SprNorm bin2 e flag liste. Sintassi GCC C++17 PASS. Native helper strict match PASS. Verifiche runtime host/PPC e GPU da fare. Nessuna risorsa reale di gioco.
