# Confine dei file originali e PowerPC

Base: Jet2 9ea1d33, Jet2Decomp c418043. Il port 360 mira inizialmente a qualità e fluidità originali, non alle estensioni PC.

Il lavoro già fatto da Jet2 non va replicato: src/JSRF/Files/WideFiles.hpp descrive i record Disc con campi a dimensione fissa e separa gli offset su disco dai puntatori in memoria. WideStage.cpp costruisce collisioni e altri record a partire da quei dati, ma interpreta ancora campi e vettori usando l'ordine nativo della macchina. Sulla 360 il layout a 32 bit è di nuovo utile, ma l'ordine dei byte cambia.

- MotionDisc/BoneKeysDisc: header, offset e array di chiavi; le rotazioni includono componenti a 16 bit. Prima prova del solo header in disc_headers.hpp.
- CameraDisc/CameraPathDisc: versione 0x1C1, offset e conteggi; chiavi contengono timestamp, float e valori interi. Prima prova del solo header.
- TextureRecordDisc: header 0x20, chiave, dimensioni, flag e livelli. Il payload (formato, tiling, colore e compressione) non viene convertito nel test.
- EventFiles.cpp::parseEventDatScene: a offset 0x30 legge direttamente parole, contatori e float; richiede lettura LE e controlli dei conteggi. Non sostituire senza conservare il formato e la durata.
- StageBin.cpp::StageBin: legge offset di collisioni, rail e modelli e li trasforma in puntatori. La conversione deve avvenire prima della relocation; evitare doppio scambio e distinguere offset, interi, float e byte.
- WideStage.cpp: riusare separazione e controlli Fits esistenti, adattando letture e array. Non scambiare indiscriminatamente intere strutture.
- CRI ADX: cri_be.h indica che gli header ADX usano big-endian. Non convertire come risorse little-endian.

Prima prova: disc_headers_test.cpp compila in C++17 con GCC, -Wall -Wextra -Werror -pedantic. Test sintetici little-endian con dati disallineati e troncati, verifica offset e numero di record, float IEEE754, header Motion, Camera e Texture. Pass con UBSan e ASan senza leak checker (non supportato nell'ambiente). Non sono stati verificati asset reali, esecuzione PowerPC o integrazione nei lettori del gioco.

Comando: g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=undefined disc_headers_test.cpp -o disc_headers_test && ./disc_headers_test

Grafica: conservare host/gpu.h::Device e host/device.cpp. Aggiungere backend dedicato, test null e più avanti renderer Xenos/Vulkan 1.0; evitare modifiche indiscriminate a Vulkan PC. Precedenti metodologici: JackTulli/halo3-xbox, Mayo1970/ioQuake360.
