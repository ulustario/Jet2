# Audit filmati / sequenze di Jet Set Radio Future

## Dato confermato nel sorgente

Nel checkpoint integrato `09af2ca` e nel submodule Jet2Decomp, la ricerca su 
`host/`, `src/`, `Jet2Decomp/src/`, configurazione import e build non identifica
lettori video WMV/XMV, XMedia, FFmpeg o file .wmv. Il nome `host/video.h` riguarda
le opzioni di visualizzazione, non un decoder.

Il flusso di gioco originale identificato è:

- `JSRF/Event/ActSequence.cpp` (LoadLogos / StartLogos / WaitDestructLogos / FreeLogos):
  acquisizione e rilascio delle texture e avvio della title demo.
- `JSRF/Files/LogoFiles.cpp` (MakeLogoTextures / readLogo):
  `A:\\Media\\Title\\Logo*.dat`, texture via CTextureSlots e risorse originali.
- `JSRF/Menu/CLogoScreen.cpp` (Exec0Default / DrawListDefault):
  fade e quad testurizzati con timer e input nativi.
- `JSRF/Menu/CTitleScreen.cpp` (PlayAnimationForward):
  usa i modelli e le Motion del TitleFile, non una sequenza video compressa.
- `JSRF/Files/CPlayDemo.cpp` (ctor 0x0007AE10 / Exec0Default 0x0007B8D0):
  legge LoadedDemo TITLE o ENDING, crea la missione, imposta input registrati,
  timer e camera scriptata CDemoCamera, e sovrappone CTitleScreenHost oppure
  CEndingPicturesParent. E' rendering in tempo reale. Attende anche
  IsMissionLoaded e GetMusicState()==2 dopo setMusic(0/0x1B). Quindi 
  la reale pre-bufferizzazione CRI (0x2000 campioni) e' parte del gate
  della demo; non va bypassata per far partire il gioco.

Il test ADX sintetico ora ricalca la soglia del manager, attende il
prebuffer in stato 2 con WaitPlayStart attivo, rilascia la riproduzione
e verifica progresso e EOF. La prova non include asset originali.

## Cosa non possiamo ancora concludere

Il port indipendente EduDicaseGameplay/JetSetRadioFuture-X360 al commit
321acc481740a962aa0849fab8aebe274299c786 dichiara nel README che salta i filmati per lentezza WMV,
ma `x360/runtime/game/jsrf.cpp` righe 1–2 precisa che gli hook movie.cpp
del progetto precedente Bloody Roar non sono stati mantenuti (indirizzi
di un altro gioco). Non prova quindi che il codice Jet2 debba decodificare
WMV. La sorgente disponibile non mostra tale percorso; l'inventario media
completo della copia originale non e' ancora disponibile. Non dichiarare
che tutti i filmati funzionano o che non esistano in assoluto.

## Passo successivo corretto

Quando avremo la cartella Media estratta dalla copia originale dell'utente,
eseguire localmente `python3 ports/xbox360/audio_probe/audit_media_movies.py /percorso/Media`.
L'inventario controlla solo nomi e intestazioni contenitore (16 byte), non
riproduce file, non carica dati su GitHub e non esegue conversioni.
Verificare eventuali media compressi realmente referenziati prima di
scegliere un codec. Per un eventuale WMV/ASF reale, l'alternativa da
valutare e' decodifica software con codec open-source e misure sulla 360,
oppure conversione offline dei soli file legittimi dell'utente con un
media bridge nativo, preservando tempi, audio e formato; non implementare
un decoder o saltare scene senza prova della necessità. Il rendering di
scene in-engine e' per ora il percorso originale da completare.

Riferimento pubblico:
https://github.com/EduDicaseGameplay/JetSetRadioFuture-X360/tree/321acc481740a962aa0849fab8aebe274299c786
