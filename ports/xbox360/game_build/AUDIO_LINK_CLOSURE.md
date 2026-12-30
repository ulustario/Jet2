# Audio/game linkage closure

Il manifest del gruppo audio statico include anche le implementazioni originali
di controller/input tracker/device/factory/state, CEventGroup e stream
MUSASHI (file, memory, windowed, looping, factory), che sono dipendenze
dirette di CreateInputManager/CreateSoundSystem. Le TU già in gioco core o
bootstrap restano proprietà degli altri archivi via EXISTING.

Il probe WXCI con RUNTIME jet2_360_native_services usa HostLogLine/HostLog/
HostFatal e gestione lifetime reali del service archive, senza definizioni
duplicate locali. Richiede il checkpoint CPU che esporta HostLogLine.
Le routine desktop radio online sono escluse dalla variante offline, ma
la musica e gli stream originali restano abilitati. HostGameSeconds, HostFast
e D3DDevice_BlockUntilVerticalBlank restano forniti dal renderer reale.
