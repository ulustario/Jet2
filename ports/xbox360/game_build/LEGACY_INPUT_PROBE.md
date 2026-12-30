# Gate legacy input reale CGamepad/CDirectInput

Il test `jet2_360_legacy_input_test` esercita le classi originali MUSASHI dallo staging (non una riscrittura), il provider `host/xbox360/input.cpp`, `pads.cpp`, il mapper XAM 360 effettivo e servizi reali (eventi, allocazioni, handle, refcount). Le sole due chiamate verso il dispositivo fisico XAM, GetState e SetState, ricevono dati deterministici per mezzo del linker `--wrap`. Questo permette di verificare le transizioni su un runner senza controller, senza sostituire i risultati delle classi o simulare l'intero adapter. Il test esistente Xenia pad resta separato e verifica l'API XAM reale senza tale fixture.

Oracoli: nessuna porta fantasma; open fallito; inserzione/rimozione e consumazione una volta degli eventi; manager EnumDevices/CreateDevice; 4 assi, 12 pulsanti, POV, 17 oggetti; formato DIJOYSTATE; conversione assi, soglia analog e angolo D-pad; numero pacchetto; vero kernel event su movimento e perdita dispositivo; property rumble originale, scaling e assenza invio duplicato; riaggancio, teardown reference count, motori a zero e handle invalido. Marker richiesto: `JET2_LEGACY_INPUT PASS: real CDirectInput/CGamepad, XAM scripted boundary, caps, state, hotplug, motors, refcounts`; stato guest 0 obbligatorio.

Configurare nel build integrato con `-DJET2_BUILD_LEGACY_INPUT_PROBE=ON`, dopo il provider legacy `6fdbf55dc1f71f40d876adfc15939a8592ecb696`. Build nello stesso albero/archivi:

```sh
cmake --build "$RUNNER_TEMP/jet2-game-core" --target jet2_360_legacy_input_test
```

Stato: entrambe le TU test compilate sintatticamente su host (header XTL staged veri e header xsdk pinned); non eseguibile su LP64 a causa dell'ABI GUID/puntatori PPC32 originale. Build e test XEX restano pending. Nessuna prova fisica di rumble, latenza o controller USB è dichiarata. Il target non è collegato al gioco e non può sostituire il backend hardware di una build di release.
