# ADX runtime e init probe

La versione x86 ricostruiva i forwarder ADXRNA come funzioni C senza
argomenti/ritorni per ottenere un salto che in VC7 conservava lo stack.
In PPC non è un forwarding valido. Il generatore usa ora le firme reali
di mw_rna.c e inoltra ogni parametro, incluso il puntatore di ritorno Create
e il conteggio GetNumData. I lock chiamano la vera firma senza parametro.
Gli handle ADXT si pubblicano solo completi (used==1), si riservano durante
create/stop/destroy (used==2), così il server non vede strutture parziali.
Validazione buffer minimo/numero canali prima dell'allocazione.
Il mixer non dereferenzia un buffer se CreateSoundBuffer fallisce.
I contatori heartbeat dei worker PPC sono atomici.

Nuovo gate opzionale jet2_game_audio_init_probe. Passare INIT_RUNTIME con
gli archivi reali renderer/timer e servizi (RUNTIME), includendo il fix di
timer lazy pre-init del renderer. Non richiede texture, file o musica.
Esegue CreateSoundSystem/StartADX effettivi, doppio avvio idempotente,
ADXT_Create/Destroy di due handle con gli stessi work size originali,
heartbeat di vsync/idle reali, ShutdownAdx e Release, due cicli completi.
Marker JET2_AUDIO_GAME_INIT_PASS rc=0.
Non sostituisce il test con gli asset legittimi dell'utente né il collaudo
audio fisico. Sintassi probe C++ con dichiarazioni reali e 44 TU CRI
LP64/32 freestanding PASS; esecuzione PowerPC ancora da collaudare.
