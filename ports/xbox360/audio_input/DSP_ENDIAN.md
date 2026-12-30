# Endian delle immagini effetto, scratch MCPX e DMA

Base 5a189a8d30a2c6e89bd638c547291258ed763d34. Obiettivo: un solo confine coerente, anche su PowerPC big-endian.

* host/audio_endian.h riusa View/Writer del toolkit comune. La nuova funzione parse_effect_header legge command, descriptor, count, totalScratch e mappe LE, valida lunghezze e offset senza overflow (accumulo 64 bit, max 64 record) e la lunghezza totale del codice, senza acquisire alcun asset commerciale.
* host/sound.cpp usa quel parser per DownloadImage; memorizza l'immagine a byte come in origine, carica parole con ScratchWord esplicito LE. L'output del registro LFSR deve usare i byte meno significativi nell'ordine LE, così come il seed da 8 byte; prima dipendeva dal memcpy nativo.
* SetEffectData riceve DWORD nativi prodotti dalle strutture del gioco in RAM. Converte **solo** la copia byte destinata allo scratch MCPX in LE; GetEffectData, WriteX e le strutture numeriche restano native. Controlla che range e copia differita non possano sforare lo scratch.
* host/dsp56300.cpp::Dma legge/scrive lo stesso scratch LE, 16 e 32 bit in entrambe le direzioni, preservando la rappresentazione numerica a 24 bit del DSP. Prima leggeva/scriveva con memcpy nativo: correggere solo DownloadImage avrebbe fatto divergere il flusso su BE.
* Il PCM16 in RAM è lasciato invariato: Sample riceve anche dati ADX già decodificati dalla CPU, oltre a risorse eventualmente LE. Serve tracciare la provenienza di ogni buffer (file LE vs decoder nativo) prima di intervenire sul boundary. Il predittore Xbox ADPCM già legge i due byte esplicitamente LE. Il dump opzionale RIFF/WAV resta da serializzare in LE; il mix F32 nativo, volume, effetti numerici e uscita SDL a 48 kHz non cambiano. Nessun ricampionamento nuovo.
* Tutti i cambiamenti su dati validi sono bit-equivalenti a memcpy LE su desktop. Nessun backend video o Windows-specifico è sostituito.

## Test sintetico

Il test non contiene l'immagine effetto reale, musica o asset. Usa un header artificiale, pattern di byte interi e il DMA pubblico attraverso registri X dell'interprete DSP reale. Verifica dati disallineati, conversione di DWORD nativi, parte bassa del registro, descriptor troncato/campi fuori range, e DMA 16/32 in entrambe le direzioni.

```sh
g++ -std=gnu++20 -Wall -Wextra -Werror -fsanitize=undefined \
  host/dsp56300.cpp ports/xbox360/audio_input/dsp_endian_test.cpp -o dsp_endian_test
./dsp_endian_test
```

Sintassi dell'intero host/sound.cpp con shim Windows del progetto e header SDL reali (g++ -D__stdcall= -std=gnu++20 -fsyntax-only): PASS.
Sintassi completa dell'interprete DSP e test nuovo con warning-as-error: PASS.
L'esecuzione runtime del test nuovo e sul target Xenia non è ancora avvenuta in questo checkpoint (sandbox sola lettura). Il mixer completo, le risorse reali e l'audio hardware restano non verificati.
