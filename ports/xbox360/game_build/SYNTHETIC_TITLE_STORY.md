# Gate futuro: dal menu titolo alla prima missione sintetica

**Stato:** fixture e oracolo separati, fixture host con i decoder effettivi
MissionBin, MissionDat e Mark verificata con ASan/UBSan e `-Werror`;
sintassi oracolo contro header staged. Integrazione CMake/CI e avvio guest
non ancora eseguiti. Dipende dal gate menu interattivo e dal parser che
riconosce la tabella distinta MissionExit. Non è gameplay commerciale.

La variante estende esclusivamente la fixture sintetica di menu. I file
aggiunti `mssn0101.bin/.dat` rappresentano capitolo1/missione01 con Stage10
sintetico già utilizzato dalla demo. L'unico script è WAIT87 (60 tick,
flag missione 0x1B1) seguito dal blocking CMD230 (exit index0) che legge
il vero record Exit254. Due texture Press del capitolo1 blu/giallo BC2,
1 MiB ciascuna, devono realmente sostituire i file cache rosso/verde del
capitolo0. `g_park.adx` è esclusivamente silenzio diagnostico ADX, uguale
alla fixture `title.adx`, non musica o altro asset originale.

## Sequenza osservabile

1. Dopo l'oracolo a nove passi del menu, `Selection` invia Start al confine
   XAM. Il vero `CTitleScreen::RunTitleMenu` deve selezionare New Game,
   state7/chosen=1, globale NEXTSEQUENCEMETHOD=14, richiesta audio30.
   Il frame71 osserva pacchetto XAM9 con tracker ancora neutro; rilascia Start
   al confine XAM per pacchetto10. Il frame72 osserva Start fisico byte8,
   press=held=1 e scelta; il frame73 release=1. Attende il fade e i distruttori.
   Il titolo conserva 60 s di silenzio fino alla scelta con sample progress;
   cue30 `g_park.adx` è lo stesso ADX 60 s non-loop, verifica decoder vera e
   due letture progressive a 48k; non pretende uno stop prima di Init.
2. Il vero `CActSequence::PrepareHandleTitleMenuSelection` svuota il
   resource manager della demo, libera i due mark e Stage10, imposta
   chapter1/mission01/character6 e resetta il salvataggio. Non chiamare
   manualmente FreeAllResources prima di questa transizione. Il padre
   mantiene una missione sibling al tick della distruzione di CPlayDemo,
   poi endTitleDemo distrugge il manager e missione. Il gate controlla
   questo intervallo e la cronologia 12→13→14→17→18→19→28→29→30→31→0.
3. `LoadMarks`/`WaitLoadMarks` devono generare i due file cache chapter1
   con byte esatti e senza fallback. L'assenza degli handle vecchi e la
   successiva registrazione dei nuovi sono verificati; indirizzi/slot
   possono essere riutilizzati dall'allocatore e non sono vincolo.
4. Il nuovo manager normale crea missionId0x10001, setup2 (tre risorse
   registrate + mark key0x102/0x103), setup3 con geometria e action
   manager. Nessun player/camera è creato dallo script minimo.
5. Il timer originale arriva a zero in esattamente 60 tick, scrive il
   flag, dispatcha exit254 agli stati99→100, distrugge la missione; il
   manager termina e la sequenza ritorna naturalmente a Init, rilasciando
   risorse e i due mark. Fermarsi a Init prima del prossimo bootstrap.

Il futuro target deve mantenere i controlli precedenti del logo e del
menu non selezionato. Per la sola variante story, le condizioni demo
"timer zero", "chosen=0", "ADX stopped", liberazione manuale del
resource manager sono sostituite dalle condizioni specifiche sopra: la
selezione termina la demo prima del timer e può lasciare audio attivo.
Non forzare alcuno stato per ottenere il risultato; nessun confronto di
prestazioni/immagine reale con il gioco pubblicato.
