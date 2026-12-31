# Gate sostenuto del primo logo con cold cache originale

Prerequisiti: full preload reale (1d571f1be80b079e6c09fd76754febb941b0e48e) e generatore cold cache (eae26a34e0b47738021f2b22d1ef3bd350242928). Non sostituisce il gate breve MIDFADE o il gate puro TITLE_FULL_PRELOAD. Integrare soltanto dopo esito effettivo di quei due gate.

CMake: stesso programma e librerie del gate logo breve, macro **JET2_LOGO_SUSTAINED_COLD_CACHE** senza MIDFADE. Generatore `python3 generate_boot_logo_frame.py --out <nuova-vuota> --full-cache`. Impostare timeout CI adeguato alla durata della vera emulazione software, senza modificare clock, velocità fade o input. Limite guest 1200 chiamate RunFrame (non 1200 frame artificiali); ogni tick controlla i contatori originali, ogni capture proviene dalla serial effettivamente presentata. Il gate termina durante i loghi, non oltre il primo stato1 sostenuto se cache completa; può continuare naturalmente nei loghi successivi mentre la vera cache lavora. Superare il limite o perdere l'attore è errore.

Osservazioni richieste:

- CCacheBuilder registrato inattivo dal vero sequencer, poi CFileLoader verifica ogni passaggio 0..11 con l'oracolo originale; nessun fileIndex o stato modificato. Controllo anche due reali bank SE, record già pubblicati.
- CFileLoader naturalmente assente, CLogoScreen::cacheBuilderStarted e vero builder attivo. Non si inizializzano marker o bitmap dal test, non si annulla il loader. Quando builder è naturalmente eliminato, 18 file byte-identici tra D: e Z: (9 TBL+9 payload), 10 CMP vuoti creati dal codice, nessun temporaneo ~. Richiesto anche successo del costruttore originario, non soltanto presenza marker.
- Durante stato0, alfa nero osservato tra 96 e 160, PPM reale `jet2_logo_fade.ppm`. Stato1, alfa zero e fadeOver reale, PPM `jet2_logo_sustained.ppm`, poi ≥8 tick reali di logo sostenuto e serial strettamente crescente, PPM `jet2_logo_stable.ppm`. Oracolo indipendente dei pixel con identico rettangolo rosso artificiale, nessuna immagine commerciale.
- Cleanup reverse FileFree per i 12 gruppi pubblicati come nel gate preload; record pendenti al FileManager/destructor originale. Il gate termina prima di qualsiasi CTitleScreen/CPlayDemo.

Guest atteso **JET2_LOGO_COLD_CACHE PASS: original preload, builder, fade, sustained stable pixels, clean shutdown** + exit0. Rendere obbligatori sia `python3 verify_logo_frame.py --cold-cache --log LOG --dir ARTIFACT` (3 PPM effettivi) sia `python3 generate_boot_title_cache.py --verify <bundle>/fixture` (directory Z: effettivamente raccolta). Non considerare successo unicamente il log o l'esistenza di un XEX.

Verifica host effettiva: sintassi C++17 con header originali pubblici e title_preload_oracle.hpp esatto, generazione full preload/cold cache/6 logo artificiali, selftest PPM positivo+negativo. Compilazione PowerPC, Xenia/WARP e durata ancora da verificare. Nessuna prova del titolo completo, audio musicale o hardware display.

Prossimo handoff naturale, gate distinto: dopo stato 15 di CLogoScreen e sua eliminazione, CActSequence passa FreeLogos→PrepareTitle→SetMethodAfterTitle→WaitEndTitle e crea CMissionManager con execSwitchValue 0x12; il suo titolo visibile nasce solo attraverso CPlayDemo, caricamento missione 0x5A, music ready 2, setupMssnFromBin, camera ed overlay. Non dichiarare titolo disegnato solo per la registrazione manager.
