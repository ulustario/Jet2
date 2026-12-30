# Stage t.bin / t.dat / modelset .dat (BE)

- Xbox360StageExtras.hpp: viste bounded dei 10x5 motion di t.bin, 20 coppie di part keys/modelli e gruppi texture 20/21/22 (cap 5/10/10) di t.dat. Le texture usano PlayerTexturePlan, payload raw; le chiavi hanno count esplicito, modelli via sized ModelNodes.
- Modelset .dat è stream separato: kind, model, extra (byte del model section), mode, textureCount, chiavi, model section; sentinel kind=0, seguita da lista size/payload texture e sentinel size=0. Verifica kind/mode, id, numero record, advance, dimensioni e texture. Duplicati fanno reference senza ricostruire mesh, anche se il secondo record non contiene mesh.
- WideKeepBackdropMotions registra le copie soltanto dopo tutte valide e mantiene il file t.bin come originale; WideLoadStageExtras staged keys/model, stessi CModel flags e draw mode, registra texture per ultime, RAII rollback. WideLoadStageModelSet prepara model nuovi, preserve flags/mode/draw/material dell'originale, incrementa references solo al successo, handle texture list e StageModelList compatibili con ReleaseGroup. CModel::Create void richiede prova runtime (non ogni errore interno è restituibile).
- MapStageLoaders::readStage1 e readStage2 usano versioni sized BE dopo FinishRead + fileSize; su errore non avanzano stato, PC conserva percorso storico.
- Native32 helper ports/xbox360/native32_endian.py: applica solo le tuple BE rilevanti e adattamenti specifici native PPC32, con verifica esatta occorrenza. Mantiene StageBin::StageBin originale PPC32 che fa relocation in place sulla copia native; possiede/frees copia esplicitamente, non cambia StageCollisions/OffPtr/StageRails. Aggiunge include e metodo texture sized e union TextureDesc, aggiorna cache fileSize. Funzione per-file `apply_native32_endian(rel: str,data: bytes,repo: Path)->bytes` da applicare dopo overlay nel prepare_game; non applica wide completo né riscrive pointer width. Verificata applicazione esatta ai 10 file originali con le tuple del checkpoint. Non è compilazione del gioco.

## Test
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined ports/xbox360/data/stage_extras_test.cpp -o /tmp/stage-extras
/tmp/stage-extras
```
Fixture sintetica disallineata modelset con record duplicato/reference, lista BC raw, t.bin nested e t.dat chiavi/mesh/texture, troncamenti/offset/count/sentinel. Sintassi GCC C++17 PASS e native helper strict match PASS. Runtime host/PPC e GPU da verificare. Map.bin/Map.dat ancora da adattare. Nessun asset del gioco.
