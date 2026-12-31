# Fixture live: regione visibile della camera originale

`PlayerCamera::PlaceBehindPlayer` inizializza eye (0,18,-38), target
(0,14,0) rispetto al player. La camera reale, in `DrawListDefault(0x13)`,
applica `LookAt`, `CStageRegions::UpdateVisibleRegions(cameraPosition)`,
`LoadLightSettings`, poi `DrawChildren`. La vecchia fixture floor ha
volumi outer±10/sub±5 e collisone floor±8. L'occhio reale è fuori volume:
`UpdateVisibleRegions` azzera bit visibility e il codice `CPlayer::DrawPlayer`
ritorna prima del disegno quando `FindRegion(position)` non è visibile.

La variante isolata `live_stage_bin()` conserva esattamente collisioni,
rail, gruppi oggetti e tutte le altre sezioni. Cambia soltanto i punti dei
sei piani outer/sub a ±64, lasciando normali e riferimenti originali
alla geometria artificiale. Nessun setter forzato della visibilità, nessuna
camera iniettata, nessun mesh o shader commerciale. Il gate futuro
chiama `visible_camera_and_player` dopo un RunFrame stock; deve osservare
la vera camera figlia del vero player, un solo viewport player, entrambe
le posizioni nella regione0 e il bit realmente acceso dal draw originale.
Il helper non chiama `UpdateVisibleRegions`. La grafica reale resta una
verifica successiva alla semplice prova di proprietà e input.

Per la missione sintetica live si usa `LIVE_MISSION_FLAGS5=0x42A`:
0x2A disabilita ribbon già escluse dal replay; 0x400 disabilita inoltre
il sole opzionale di `CSunFlareSpawner` sui livelli major0/1. Il nostro
stage artificiale non ha sole o asset di flare, quindi non deve richiedere
quella risorsa. Il lens flare di gioco resta da collaudare, non è un fix
e non altera i valori delle fixture precedenti. Gli effetti di boost e
HUD non sono in questa prova, perché nessuna flag HUD né boost attivo.

Prove isolate:

```sh
python3 -B generate_live_stage.py --out /tmp/Stage-live.bin
# old è il floor_stage_bin() originale scritto in un file separato
# eseguire il vero decoder host contro entrambi:
g++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined \
   -I<staged-source>/src test_live_stage_fixture.cpp -o /tmp/live-stage
ASAN_OPTIONS=detect_leaks=0 /tmp/live-stage /tmp/Stage-old.bin /tmp/Stage-live.bin
```

Host ASan/UBSan-Werror PASS: reale decoder Stage.bin, sole variazioni
entro i punti piano dei due volumi, eye/target/player dentro, punto
esterno fuori, rifiuto file troncato. Hash vecchio floor
`24cfb714305889169621c50cffb1e5677f14634e91880a0d1dafc0057b2bac57`,
nuova variante
`1db5e812b6aeeb21d9071137160407edd8701fb5b58b35b411e5001ece8324b1`.
Header osservatore valido per gli header staged reali (g++ syntax).
