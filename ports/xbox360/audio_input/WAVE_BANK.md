# WavInfo: banchi sonori su PowerPC

Overlay target-only in TrtSoundXbox.cpp e SoundBankPlay.cpp. Il desktop
rimane sul codice originale e non viene riscritto alcun payload audio.

- Tutti i chiamanti AddWavInfo (font, garage, player, people, effect, enemy
  ed evento) lo invocano subito dopo FinishRead. Il bound dell'ultimo
  trasferimento proviene da FileManager::pathFileOverlapped.InternalHigh;
  `pathFileBuf` fornisce la base ed il differenziale gestisce anche
  il banco annidato nella sezione di un evento. Nel ramo cache puo essere
  arrotondato alla dimensione del settore; non equivale sempre alla
  lunghezza logica RIFF. Non usare fileSize, che nel percorso cache non
  viene sempre aggiornato.
- Verifica count entro il numero di record di configurazione realmente
  disponibili (sizeof degli array originali, massimo 44). Verifica
  descrittori e offset successivo monotono, byte RIFF dentro entry, chunk
  fmt/data e loop smpl entro la dimensione RIFF. Formato e campioni sul
  disco restano LE, il puntatore in `formats` e la lunghezza dataSizes
  alimentano il percorso originale CreateBankSounds/CWave.
- Conserva la formula dei punti loop usata da WavInfo, non cambia frequenza
  campioni o contenuto. Se la validazione fallisce, count resta zero e
  AddWavInfo evita di creare un manager/banco non valido.
- Non risolve il parsing delle sezioni esterne dell'evento, che deve
  individuare correttamente il puntatore al banco prima di AddWavInfo.
  Non verifica audio fisico, stream del gioco completo o thread CRI.

## Test sintetico
```bash
g++ -std=c++20 -Wall -Wextra -Werror ports/xbox360/audio_input/wave_bank_test.cpp -o wave_bank_test
./wave_bank_test
```
Due RIFF fittizi, 2/6 canali, 48 kHz, campioni zero; verifica metadati
senza modificare i bytes originali, loop, troncamento, count, offset
circolare ed overflow. La lettura di un header a 6 canali non implica
supporto della riproduzione di file multicanale: il mixer produce
separatamente l'uscita stereo/5.1. Sintassi del test PASS; manca build
completa delle due unità game overlay nel target PowerPC.
