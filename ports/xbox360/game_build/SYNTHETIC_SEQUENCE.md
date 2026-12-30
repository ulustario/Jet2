# Prova nativa separata: ActSequence Init

Questo target prosegue **dopo** il costruttore già coperto da `jet2_360_synthetic_boot`: crea il vero `CActMan`, chiama `Init` (creazione effettiva di CActRoot, FileManager, ActSequence, sound managers, FadeManager) e fa tick con `ActionExec` originale fino a `eSEQUENCE_StartBuildCache`. Non esegue tale stato successivo, non chiama RunFrame/Present, non entra nei logo o title/mission, non riproduce musica e non attesta gioco giocabile. Il percorso deve passare CanSave/CheckSaveIntegrity reale in directory isolata. La prova fallisce se i servizi non funzionano.

## Fixture, tutte nuove e puramente sintetiche

- `fixture/Media/Font/TNRoman.bin`: riuso del generatore del gate costruttore, nessun glifo leggibile.
- `fixture/Media/Progress/Progress.dat`: 2 modelli con triangolo rigido XYZ+normale+UV, terzo slot vuoto consentito, motion 1 osso/2 frame/traslazione; verifica due buffer mesh reali. Non riproduce l'animazione o grafica del gioco.
- `fixture/Media/Font/jetfont.dat`: 6 BC1 4×4, key distinte; verifica texture reali e corrispondenza indici CTextRenderer, ma nessun disegno di testo.
- `fixture/Media/Sounds/SE/se_sys.dat`: bank SYS8 con 16 RIFF mono PCM16 22050 Hz, 128 campioni di silenzio ciascuna. Non è audio originale. Il vero AddWavInfo deve creare manager[8] e registrare 16 record da 300 B. Questo non è prova di riproduzione musicale, qualità audio o effetti DSP; `dsstdfx.bin` non è incluso né simulato.
- Marker `synthetic_sequence.id` esatto richiesto in `game:/fixture/` prima di impostare JSRF_DATA e JSRF_SAVE (save/cache separati); usare soltanto il bundle sintetico. Nuova directory obbligatoria se si rigenera, nessuna sovrascrittura di dati preesistenti.

Il fixup target-only di FontGarageFiles.cpp ora non marca font/sound loaded quando AddWavInfo fallisce: libera il buffer file, mantiene state 7 terminale non-loaded e consente cleanup delle texture parziali. La validità dei veri oggetti è comunque testata nel gate.

## Verifica host (eseguita sui decoder effettivi)

Da root:
```bash
python3 ports/xbox360/game_build/generate_boot_sequence.py --out /tmp/jet2-sequence-fixture
g++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -Isrc \
  ports/xbox360/game_build/test_sequence_fixture.cpp -o /tmp/jet2-sequence-fixture-test
ASAN_OPTIONS=detect_leaks=0 /tmp/jet2-sequence-fixture-test /tmp/jet2-sequence-fixture/fixture
```
Generazione 11.769 byte (incluso marker). Host ASan+UBSan PASS: progress/model/motion/font/bank veri, rifiuto truncation e count bank fuori capienza, compilazione rigorosa Werror. LeakSanitizer disattivato per ambiente sandbox. Anche syntax-only del TU guest su header staged PPC-candidate con host GCC14 LP64 e forzatura macro BE riuscito; non prova ABI PPC32. Il guard AddWavInfo è stato verificato applicando la trasformazione strict al vero sorgente originale. **Non ancora compilato/collegato/eseguito con xsdk/Xenia**.

## Candidata prova Xbox360

Configurare la medesima build reale/offscreen del costruttore con `-DJET2_BUILD_SYNTHETIC_BOOT=ON -DJET2_BUILD_SYNTHETIC_SEQUENCE=ON`, poi eseguire il target separato (non rilancia la prova costruttore):
```bash
cmake --build "$GAME_BUILD" --target jet2_360_synthetic_sequence_bundle
```
Conservare directory `synthetic-sequence/` intera, XEX e fixture incluse. Output guest attesi solo dopo effettiva attività:
- `JET2_SYNTHETIC_SEQUENCE INIT root/file/sequence/sound/fade`;
- `JET2_SYNTHETIC_SEQUENCE PROGRESS two mesh buffers + two-frame motion`;
- `JET2_SYNTHETIC_SEQUENCE FONT six textures/text renderer`;
- `JET2_SYNTHETIC_SEQUENCE BANK8 16 PCM entries and real manager`;
- `JET2_SYNTHETIC_SEQUENCE STATE StartBuildCache (not executed)`;
- `JET2_SYNTHETIC_SEQUENCE PASS: original Init, progress, font, bank8, text renderer, clean shutdown`, exit 0 e nessun lifecycle fault.

240 tick bounded, messaggio FAIL nominato se stato diverso o risultato incompleto. Eventuale blocco dentro chiamata reale è rilevato dal watchdog Xenia esterno, non dal contatore del loop. Nessun workflow aggiunto o lanciato. Il futuro gate title separato richiederà bank, logo/localizzazione, cache lifecycle, 7 CModel e almeno una motion non vuota, tutti generati sinteticamente, oppure la copia legittima locale del gioco per la prova reale.
