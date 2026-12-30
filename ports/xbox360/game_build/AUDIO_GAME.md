# Audio game runtime PPC32

include(ports/xbox360/game_build/audio_game_runtime.cmake)
jet2_add_game_audio_runtime(jet2_game_audio
    PREPARED "${JET2_PREPARED}" REPO "${JET2_REPO}" CORE jet2_game_core
    EXISTING jet2_game_core jet2_game_bootstrap jet2_game_native_data jet2_game_renderer
    RUNTIME ${JET2_BOOTSTRAP_LIBRARIES})
# aggiungere jet2_game_audio e jet2_game_audio_cri nel gruppo link reale.
# RUNTIME abilita il probe WXCI con storage/kernel reali. Niente mock.

Il progetto superiore deve abilitare C e CXX. Il manifest seleziona i sorgenti
staged originali di CRI, JSRF Sound e MUSASHI Sound/Input. Non rimpiazza
PadHost/Rumble/game core ne' i backend audio. Il layer host separato
jet2_add_audio_runtime resta necessario. I commons del middleware sono derivati
dall'ASM submodule: dimensioni originali PPC32 (nessun raddoppio x64).
Lo shim C descrive precisamente l'ABI host PPC32 e le dichiarazioni DirectSound
già presenti; funzioni reali host/kernel risolvono i simboli.

Il generatore audio_prepare.py elimina doppi swap nei veri header/block ADX,
usa load espliciti anche disallineati e corregge il controllo del footer.
Il parser ADX tradizionale conserva il comportamento e l'ordine dei campioni
PCM nativi; nessun ricampionamento aggiunto. I formati non-ADX (AIFF/AU/SPSD/WAV
interni al CRI) restano da verificare separatamente: non dichiariamo supporto
completo per questi percorsi.

Due XEX opzionali/probe: jet2_game_audio_codec_probe con marker
JET2_ADX_CODEC_SYNTHETIC_PASS (header sintetico, loop numerici, campione
impulso/valore zero, fine marker, non musica), e jet2_game_audio_wxci_probe
marker JET2_WXCI_NATIVE_PROBE_PASS rc=0 (file numerico 2051 byte in sola directory
temporanea game:/jet2_wxci_probe, settore finale zero padding, stop richiesta).
Non richiedono dati del gioco.
Verificate trasformazioni e sintassi host dei due probe. Link target e test
effettivi restano da eseguire; nessun GHA avviato qui.
