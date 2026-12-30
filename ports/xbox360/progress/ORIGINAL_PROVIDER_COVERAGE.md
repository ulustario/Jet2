# Copertura provider originali — chiusura archivi

Verifica sul checkout integrato `e8b35461159595f632963a376e5b5e8cabffa2b4` con selezione-first `9b95358ced5b9f637976fbdc03f670dbba9451b0` e promozione provider `a6ad1d0a7f734f2c05828079142cd770fa98562b`.

## Dati reali

L'artefatto [renderer inventory del run 52774398038](https://github.com/ulustario/Jet2/actions/runs/52774398038) (ID 18250579906) è un inventario di link rilocabile PPC di tre archivi, **non** il full link: 8388 simboli definiti, 818 riferimenti esterni upper bound. 523 riferimenti sono stati associati a corpi C++ effettivamente presenti nello staging; molti dei restanti sono CRT standard, simboli globali, costruttori, GPU/XAPI e classi in altri provider. Principali contributi già identificati: SaveData 40, CModel 38, PlayerSounds 37, CharacterGrid 18, VersusModeSelect 17, VersusTagDraw 15, GraffitiTagSave 14. Questi sono già nei gruppi native-data/audio, assenti dall'inventario iniziale dei soli core+renderer+bootstrap.

Il più importante provider originale ancora non selezionato era `JSRF/Player/PlayerHelpers.cpp`, con **48** riferimenti diretti abbinati alle sue funzioni, più il costruttore CPlayer. Il ramo stock ora seleziona il sorgente originale invece dell'overlay che introduce online/TickRate/normal stats. Sette ulteriori TU MUSASHI di file/stream/thread reali sono aggiunte: AsyncFile, CAlertableThread, CMFile2, CPositionNotifier, Thread, ThreadEntryPoints, ThreadFactory. La verifica host mostra sei oggetti compilati e aggregati `ld -r` senza duplicati; AsyncFile conserva il cast ptr→DWORD previsto PPC32. PlayerHelpers LP64 fallisce solo il controllo dimensione originale CPlayer 0x1178 e cast puntatore→DWORD: il controllo originale è mantenuto sul gate target, non mascherato. Aggiunte costanti HRESULT COM standard per ThreadEntryPoints.

## Copertura strutturale ripetibile

`audit_original_provider_coverage.py --prepared <staging>` legge le unità fisiche originali e i registri effettivi dei provider. Verifica **410/410 TU JSRF/MUSASHI originali non filler assegnate, zero mancanti**; 107 TU `fold_`/`unwind_` esclusi perché layout binario x86, non logica. Assegnazioni disgiunte:

| Provider | TU originali |
|---|---:|
| core (incluse 3 TU math originali) | 282 |
| bootstrap | 5 |
| native-data | 61 |
| renderer | 15 |
| audio | 47 |
| **Totale** | **410** |

Il gruppo native-data contiene inoltre **1** overlay WideFiles e **32** alias originali generati, per 94 complessive. La matematica è aggiunta al core CMake tramite `JET2_USE_REAL_MATH`: 3 TU originali e 2 overlay MatrixStack/MatrixQuaternions. Il checker attribuisce le 3 TU originali al core effettivo (282 originali + 2 overlay = 284 TU compilate), evitando di contarle anche nel renderer. Gli SDK XDK/CRT originali non appartengono alla copertura JSRF/MUSASHI: sono adattati dai provider PPC nativi, non compilati come blob x86. Il middleware CRI viene costruito dal proprio registro C separato.

Restano intenzionalmente esclusi gli overlay desktop-only (Net*, TickRate, custom language/online stats, PauseSettings, wide desktop, neve aggiuntiva). `JSRF/Stage/Snow.cpp` è solo un effetto nuovo del port desktop e non esiste nel decomp originale: nessuna funzione stock persa.

**Attenzione:** la copertura 410/410 non dimostra che le unità compilino tutte su PPC, che i simboli linkino completamente, né che il gioco sia giocabile. I gate PPC, main hardware, bootstrap sintetico e poi prove con dati reali restano distinti. Non adottare stub generici per chiudere simboli.
