# Gate nativo di precaricamento completo

Variante separata del test synthetic_sequence.cpp, definire entrambi
`JET2_SYNTHETIC_TITLE` e `JET2_SYNTHETIC_TITLE_FULL_PRELOAD`,
generare bundle con `generate_boot_title_full_preload.py --out ...`.
Nessuna modifica CMake/workflow qui; il coordinatore integra solo dopo la
regressione titolo precedente. Non combinare con DISPLAY/CAPTURE: il gate usa
ActionExec originale senza misurare frame video o avanzare il logo artificialmente.

Dopo il vero indice1 della precedente prova (sette modelli, motion,
texture e playdemo), la variante osserva ogni successivo fileIndex, mai
modifica fileIndex o loadState. Ogni transizione richiede FileCheck e
verifica di record/texture native specifici nell'oracle. Dopo la reale
rimozione dell'attore FileLoader controlla tutti e 12 FileCheck, i manager
SE52/50 con 41/31 entry di PCM silenzioso, il cache PRESS copiato
esattamente (2 MiB confrontati a blocchi), fixed key 0x102/0x103 in due
texture 1024², flag MARKDEFAULTLOADED, assenza di fallback e di
preload read pendente. Se il cache builder ha già iniziato la propria
lettura non appartenente ai dodici preload, non la confonde con il gioco.
La verifica si ferma qui: non aspetta tutta la sequenza del logo, non
chiama CPlayDemo, non prova frame del titolo e non crea texture commerciali.
Rilascio FileFree inverso per i record pubblicati, eccetto MARKPRESSORTEX
il cui freer originale è Nop1Arg. Eventuale read corrente resta posseduto
dal FileManager/loader destructor. Verifica Jet2LifecycleClean originale.

Marker finali attesi (non ancora confermati guest):
- JET2_SYNTHETIC_TITLE_FULL_PRELOAD FILE 1..11
- JET2_SYNTHETIC_TITLE_FULL_PRELOAD MARKS: exact 2 MiB cache, two distinct native fixed-key 1024x1024 textures
- JET2_SYNTHETIC_TITLE_FULL_PRELOAD BANKS: 41+31 real PCM entries, loader naturally retired
- JET2_SYNTHETIC_TITLE_FULL_PRELOAD RELEASE: original FileFree in reverse order
- JET2_SYNTHETIC_TITLE_FULL_PRELOAD PASS: real 12 resources, loader retired, cache written and clean shutdown

Host, sorgenti base 0c2c6518: sintassi C++17 con header originali pubblici e
include POSIX del progetto PASS; quattro preprocessati identici (baseline,
TITLE, CAPTURE, DISPLAY) rispetto al sorgente originale del gate. Marker
JET2_TITLE_FULL_PRELOAD_HOST_SYNTAX_AND_FOUR_BASELINES_PASS.
Tutti i test parser della catena fixture hanno passato GCC ASan/UBSan.
La compilazione PPC, il link e l'esecuzione Xenia devono ancora essere
verificati sul candidato integrato. Nessun dato protetto o audio riconoscibile
incluso.
