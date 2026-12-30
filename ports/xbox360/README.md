# Jet2 per Xbox 360

Il ramo `xbox360-port` compila il motore nativo PowerPC a 32 bit con xsdk. Il ramo principale resta invariato. Il gioco completo e le prestazioni sulla console devono ancora essere collaudati.

- [Documento vivo e risultati per area](https://github.com/ulustario/Jet2/blob/xbox360-progress/ports/xbox360/PROGRESS.md)
- [Preparazione dell’ambiente](https://github.com/ulustario/Jet2/blob/xbox360-progress/ports/xbox360/progress/ENVIRONMENT.md)
- [Workflow di compilazione e prove](../../.github/workflows/xbox360-toolchain.yml)

## Avvio locale

L’artefatto `jet2-game-hardware-candidate` contiene `jet2_360_game.xex`. Estrarlo in una directory privata e scrivibile, separata dai salvataggi in uso. Il candidato richiede una console compatibile con XEX homebrew e i file della propria copia locale autorizzata. Il ramo e gli artefatti non includono il gioco commerciale.

Il motore cerca prima `game/Media` accanto all’XEX, poi `Media` accanto all’XEX. Usare una sola delle due posizioni. Con i percorsi predefiniti `save` e `cache` si trovano nella stessa directory dell’XEX. Conservare una copia dei salvataggi prima di una prova e tenere tutti i dati privati fuori dal repository e da Actions.

All’avvio, `JET2_MEDIA` identifica il primo file problematico. Il codice 24 indica apertura fallita, 25 dimensioni, lettura o metriche non valide, 26 errore di chiusura. `READY` conferma solo i controlli preliminari di TNRoman.bin, Progress.dat, jetfont.dat e se_sys.dat. La presenza dei quattro file non basta per giocare.

## Prove distinte

| Artefatto | Cosa verifica |
|---|---|
| `jet2-player-spawn` | Creazione, curve, contatto col suolo, rimozione e rilascio dell’attore sintetico |
| `jet2-synthetic-sequence` | Inizializzazione, cache a freddo e apertura delle due texture iniziali sintetiche |
| `jet2-synthetic-runframe` | RunFrame con acquisizione offscreen 640×480 su Xenia |
| `jet2-synthetic-display` | RunFrame con display nativo e conferma dei flip su console fisica |

Estrarre ogni prova in una cartella vuota separata mantenendo intatta la sottocartella `fixture`. Per la verifica dei pixel sul televisore usare anche il [test dei quadranti](gpu/HARDWARE_DISPLAY_SMOKE.md).

Nel [batch 37](https://github.com/ulustario/Jet2/actions/runs/52865237621/job/163658933651) il display fisico su Xenia si è fermato in `xsdk_present_open` durante il riempimento della LUT. Il test di cattura e quello di uscita TV usano eseguibili separati. La prova fisica viene sempre compilata. L’opzione manuale `test_hardware_display_on_xenia` consente di ripetere la diagnosi con una diversa versione dell’emulatore. Non si può dedurre la cadenza della Xbox 360 dai tempi del renderer software.

## Riferimenti

Il progetto riutilizza il codice di Jet2 e il submodule Jet2Decomp fissato dal ramo. La separazione delle API e la conversione offline dei dati sono state studiate anche sul progetto JackTulli/halo3-xbox, senza riutilizzarne il codice.
