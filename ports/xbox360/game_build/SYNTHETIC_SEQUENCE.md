# Inizializzazione e primo ciclo video

Ogni prova usa un pacchetto isolato con il marker `JET2_SEQUENCE_FIXTURE_V2` in `fixture/synthetic_sequence.id`. Prima di costruire CActMan controlla il marker, imposta JSRF_DATA e JSRF_SAVE nella fixture e applica i controlli del candidato. La missione mantiene il suo pacchetto distinto. Non mescolare i dati di prova con i file del gioco.

## Dati generati

- TNRoman.bin contiene metriche e un atlante sintetico.
- Progress.dat contiene due triangoli, un terzo slot vuoto e una traslazione su due frame.
- jetfont.dat contiene sei texture BC1 4×4 con chiavi distinte.
- se_sys.dat contiene sedici RIFF PCM16 mono di 128 campioni silenziosi a 22.050 Hz.
- Per i nomi localizzati J, E, F, G, S e I, la coppia di texture di avvio è composta da due blocchi BC1 4×4 con chiavi 0xD1000007 e 0xD1000008. Nessun marchio, immagine o suono commerciale.

## Percorsi di prova

Il costruttore e Init registrano le azioni reali, compresi i gestori di file e suono. Ogni prova controlla avanzamento, modelli, motion, pagine del testo, banco 8, integrità del salvataggio nella cartella vuota e chiusura. Ogni attesa della sequenza è limitata a 240 tick. Il watchdog esterno controlla il processo su Xenia.

1. `synthetic-sequence` esegue ActionExec, supera StartBuildCache e verifica il nuovo CCacheBuilder inattivo. Segue LoadLogos e StartLogos fino a WaitDestructLogos. Controlla i due slot e le dimensioni, le chiavi collegate allo schermo, il quad e la registrazione di CFileLoader. Si ferma prima del completamento delle dodici letture previste per il titolo. La costruzione di tutte le tabelle di cache resta da verificare.
2. `synthetic-runframe` attiva la cattura prima del costruttore. Confronta i tick della logica con m_dwFrameCount e le presentazioni con il seriale delle catture, quindi legge 640×480 pixel BGRA alla fine di Init. Il numero di pixel non neri è diagnostico. Il controllo cromatico della geometria di CStage è separato.
3. `synthetic-display` usa il backend WSI del candidato e richiede un flip completato per ogni presentazione. Su Xbox 360 verificare anche la resa sul televisore. Il timeout LUT di Xenia è documentato nel [rapporto di avanzamento](https://github.com/ulustario/Jet2/blob/xbox360-progress/ports/xbox360/PROGRESS.md).

Per le ultime due prove il punto di arresto è l’ingresso in StartBuildCache. Nessuna prova sintetica certifica il titolo giocabile.

## Controlli riproducibili

Dalla radice del checkout con il submodule inizializzato usare una cartella temporanea vuota.

```bash
work=$(mktemp -d)
g=ports/xbox360/game_build
python3 -B "$g/test_title_lifecycle.py"
python3 -B "$g/test_fixture_output.py"
python3 -B "$g/generate_boot_sequence.py" --out "$work/sequence"
g++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -Isrc \
  "$g/test_sequence_fixture.cpp" -o "$work/check"
"$work/check" "$work/sequence/fixture"
```

Per gli XEX usare la configurazione del workflow con `JET2_LINK_BOOTSTRAP`, `JET2_BUILD_SYNTHETIC_BOOT`, `JET2_BUILD_SYNTHETIC_SEQUENCE` e `JET2_BUILD_SYNTHETIC_DISPLAY` attivi.

```bash
cmake --build "$GAME_BUILD" --target jet2_360_synthetic_sequence_bundle \
  jet2_360_synthetic_runframe_bundle jet2_360_synthetic_display_bundle
```
