# Prova di uno stream ADX end-to-end (in attesa di gate PowerPC)

Il codice genera in memoria un file ADX diagnostico non musicale di 54.070 byte:
intestazione big-endian, 48 kHz, stereo, 48.000 campioni per canale, 1.500
blocchi per canale e footer. Il segnale consiste in impulsi numerici isolati
separati da silenzio. Nessun dato del gioco caricato o distribuito.

Il nuovo target `jet2_game_audio_init_probe_stream` usa le stesse librerie
reali dell'init probe: CreateSoundSystem, StartADX, ADXT_Create,
ADXT_StartFname (chiamata usata dal gioco), CVFS/WXCI, ADXSJD, MWRNA,
DirectSound emulato dal motore, mixer e SDL-xenon. Scrive e rimuove soltanto
un proprio percorso temporaneo appena creato. Non contamina altri processi:
JSRF_DATA viene impostata prima di qualsiasi accesso; non combinare questo
probe con storage probe o bootstrap nello stesso XEX.

Il test richiede due playback completi sullo stesso handle, stato di
riproduzione attivo e tempo campioni crescente prima dell'EOF, durata
esatta finale, blocchi accettati dalla SDL e almeno un blocco con uscita
numerica non nulla. I contatori diagnostici sono opt-in solo su 360,
non modificano il mixing, e si incrementano soltanto DOPO successo di
SDL_PutAudioStreamData. Non costituiscono una misura di audio fisico.
Il test non usa CStreamSound: l'originale manager ADX usa direttamente
ADXT/MWRNA, che è il percorso corretto qui. Le WAV/PCM CStreamSound sono
un test separato da sviluppare secondo la necessità del gioco.

Marker `JET2_ADX_STREAM_PASS rc=0`; eventuale fallimento include stato,
codice d'errore, campioni, frequenza, blocchi SDL e blocchi nonzero.
Prima verifica host constexpr della struttura ADX superata; compilazione
e runtime PPC/Xenia ancora da eseguire.
