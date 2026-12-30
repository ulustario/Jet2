# Criteri di qualità e mantenibilità del port Xbox 360

Il ramo `xbox360-port` è il ramo di sviluppo nativo. Il ramo `xbox360-progress` contiene il registro vivo, le procedure di riproduzione e i riferimenti; il ramo principale upstream resta invariato. Non è un port dichiarato concluso finché non soddisfa i criteri di collaudo.

## Programmazione
- Separare codice gioco originale, adattamenti PPC, servizi della console, renderer, audio e strumenti di generazione. Non sostituire una libreria verificata con stub soltanto per far passare il linker.
- Preservare i tipi/ABI a 32 bit, verificare endianness per campo (interi, float, offset, pixel e PCM distinti). Controllare dimensioni, overflow, allineamenti, terminatori, errori e ownership. 
- Contratti espliciti tra archivi e provider; separare include SDK nativo e compatibility Win32. C++ con tipi standard e RAII dove compatibile; cleanup deterministico e thread lifecycle verificato.
- Adattamenti di staging con anchor esatte, errore esplicito quando non corrispondono alla revisione sorgente. Nessuna modifica nascosta a un altro target. Aggiornare le dipendenze solo con motivo e test documentati.
- Stile coerente con i sorgenti circostanti: denominazioni leggibili, commenti tecnici in italiano per i nuovi moduli del port, niente duplicazioni o cambi estetici massivi del codice upstream. Conservare attribuzioni e licenze del materiale effettivamente riutilizzato.

## Build, test e sicurezza dei dati
- Commit piccoli per area più merge integrati riproducibili; runner standard con versioni fissate e hash dei pacchetti. Cache solo toolchain, librerie, shader e strumenti verificati; no cache di build temporanee.
- Test deterministici con marker ed exit status controllati; distinguere host sanitizer, cross-compilation, Xenia guest e console reale. Un test fatto con un provider sintetico non dimostra l'altra parte dell'integrazione. Non disabilitare assert nelle fixture.
- Conservare diagnostica compatta di ogni errore, input generati e risultati essenziali; non pubblicare ISO, asset, audio, video, credenziali o dati privati. Il collaudo con risorse originali avviene separatamente con copia locale/autorizzata.
- Evitare dipendenze circolari tra agenti: codice su rami autonomi, integrazione unica, niente run duplicati. Controllare i diff e l'effettivo esito di CI prima di aggiornare lo stato.
- Prestazioni stock prima di opzioni future. Profilo video originale 640×480 4:3 e cadenza originale; output fisico con aspect fit. Qualsiasi miglioramento futuro solo dopo stabilità ed esplicita decisione; max 1920×1080.
- Xenia con renderer software verifica logica/pixel, non il frame rate reale. Misure prestazionali di CPU/GPU, memoria e latenza audio sulla 360 fisica; test carico sintetico dichiarato come tale.

## Definizione di completato
1. Toolchain, dipendenze, build pulita e XEX riproducibile.
2. Avvio, grafiche, salvataggi, audio, input, video e principali caricamenti sui dati reali autorizzati.
3. Tutti i livelli, passaggi storia, boss, finale, salvataggio/ricaricamento e uscite pulite; nessun crash noto nella campagna prevista.
4. Prestazioni/stabilità almeno comparabili all'originale nelle scene rappresentative, verifica su console fisica.
5. Documentazione completa per riprendere il lavoro da un altro ambiente o assistente, prerequisiti e limitazioni; ultimo binario stabile conservato separatamente secondo licenze e permessi.

Il [registro vivo](../PROGRESS.md) e la [guida ambiente](ENVIRONMENT.md) documentano con evidenza ciascuna fase.
