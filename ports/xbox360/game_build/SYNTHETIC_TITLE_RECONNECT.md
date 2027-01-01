# Gate originale finestra missione e riconnessione controller

Variante separata del New Game verificato in B55; nessun asset commerciale,
nessuna musica (soli ADX di silenzio). Il controller fisico2 è l'unico connesso
dal boot, come il gate live, ma non viene creato alcun player. Lo script
originale MissionBin registra SprNorm (tipo10) e comando immediato EF239,
arg7=1, arg8=0, senza testi o mappe originali. Le tre parti sono distinte:
1. generatore sintetico: 19 modelli rigidi con materiale reale, compresi
   3/4,15,0x4B,0x62,0x6B,0x6C..77,0x80 e motion9/0x12. Caption15 di
   StageIndex0 richiede motion9, non solo il bordo motion0x12. Le due
   texture artificiali soddisfano i loader 3/4;
2. confine XAM: disconnette e riconnette il solo fisico2 e invia un nuovo
   Start, tutti osservati attraverso il controller originale; non modifica
   globali, oggetti né flag game;
3. osservatore: proprietà window/map/risorsa e CMessageBox originale,
   controller2, flags0x200000 timeout=-1; apertura state1, disconnessione
   state3 con messaggio, permanenza, nuova connessione, ripresa state1,
   nuovo Start, chiusura state4 e flag scritto dallo script. WAIT60/Exit254
   e distruzione originali restano verificati dal precedente oracolo story.

Host: parser MissionBin/Map/Model con ASan/UBSan-Werror, test XAM con
header xsdk pin6fc9217, oracolo Python positivo/negativo e syntax-check
della TU nativa preparata. La prova reale Xenia è ancora da eseguire;
non dichiarare compatibilità hardware reale o multiplayer. I vecchi 91
probe della matrice B56 rimangono identici; questa è solo la prova92.
