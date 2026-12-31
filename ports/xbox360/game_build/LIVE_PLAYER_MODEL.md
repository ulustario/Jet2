# Fixture del primo player attivo: materiale e shader originali

Gate sintetico dopo New Game / story. Non include modelli, texture o audio di
JSRF. `generate_live_player_model.py::live_player_dat()` genera un
`Yoyo.dat` artificiale da associare al charID6 realmente scelto da
`CActSequence::PrepareHandleTitleMenuSelection`. Non cambia le vecchie
fixture replay/movimento: conserva il modello sintetico a 19 nodi, 18 ossa,
3 vertici pesati 0x1218, indici, chiavi texture e gli slot0/1/2/5/9.
Gli originari slot0/1/5/9 del primo tentativo B54 rimangono identici;
lo slot2 aggiunto è necessario per il blink (diagnosi sotto).
Ciascun modello aggiunge soltanto un `PackedMaterial` allineato di 20 byte
sul nodo mesh finale, con diffuse bianco opaco, specular RGB FFFFFF,
ambient FFFFFF, emissive0 e power1. Il vecchio modello era senza materiale.

## Motivo verificato nel codice originale

- `CMission::RunCommand CMD72` mode story0, controller non-negativo +4 in
  single player, crea preset e global del personaggio; il controller fisico
  attivo resta responsabilità del gate input separato.
- `WideParsePlayerDat` / originale `PlayerFileLoaders` costruisce
  `CLayeredModel` con flag2 (weighted), flag8 disattivato, `CreateWithOutline`
  (flag10), drawMode5, stage1Key `TextureKeyForKind(0)`, stage23Key0x102.
- `CModel::CopyParts` assegna material slot -1 quando non trova
  `PackedMaterial`. Nella camera reale, `CPlayer::DrawPlayer` fase5 passa
  ogni mesh a `SetModelColour`, che chiama `GetMaterialPart` e
  `SetMaterialPart` senza condizione: in quel caso il vecchio modello
  di test sarebbe un input invalido. Il loader può creare materiali veri
  mediante `CollectTextures/CreateMaterial`; non correggiamo il gioco per
  accomodare una fixture incompleta.
- `CLayeredModel::Draw` e `DrawAt` chiamano `DrawPartsByMaterial`.
  Il sentinel RGB FFFFFF seleziona `layeredShaders[0][8]` e
  `pixelShaders[5]`, mentre `DrawOutlineScaled` seleziona
  `layeredOutlineShaders[0]`. Shader index0 viene dal costruttore (non
  modificato dal loader); layout0x1218 `VertexDeclaration::WriteVertexDeclaration`
  usa sei registri (position, weight, packed indices, normal, uv0/1),
  mask0x003f. Derivazione dal gitlink `c4180434eeacf7bfb69ad82a97c52793a5bdaa8d`;
  nessuna aggiunta di shader per altri rami o combinazioni.
- `g_layeredProgram08` (34 istruzioni, header0x00222078) e `g_scaledProgram0`
  (31 istruzioni, header0x001f2078) sono i due nuovi VS realmente richiesti.
  Il PS clear (fog=0, texture stage0 e stage2) `g_pixelProgram5` è già
  nella lista effettiva PS474; l'outline dopo unbind delle texture usa
  il percorso fixed PS già censito. Il primo test runtime deve verificare
  le key reali (camera e fasi draw effettive), non presumerle dalla fixture.

| Shader | FNV64 | CRC32 | HLSL byte | SPIR-V SHA256 | Xenos SHA256 |
|---|---|---|---:|---|---|
| VS layered08 | 8e83aa3e7e19bdbb | 20e90cc9 | 7778 | 6b1932e992f959bd2bba729a73b0114f2ed40398b4de2603301382186e624491 | a2cf5e7164df4c9fc494fd63c7d29a87949467224138aa7d644269c142ee417d |
| VS outline0 | f7b07a16d7755556 | b4f001cd | 7451 | ee4e597671e3a62f306b2a9ac44a21610d5d66b41b80ef13dfeed7bbe2ca1d3e | b90c9958fded90cfc5069fbb3cccefed6f599cacb1632e83cd28b6bdd6217908 |
| PS474 (preesistente) | dddd88f1dee35387 | a87328ea | 2803 | 4b3464518a00f76aa5bfe91e3923f27355b2e1a3a4483805c3e43a33b7c7840f | bea5d1f8ad21faed294a264c6f4d15c001244ebcc919d7e6c6453e747869dbdd |

Prova host: DXC, spirv-val e xenos-toolchain lower entrambi VS e PS474
superati. Audit completo: tutte le 680 righe preesistenti identiche per
record, solo VS152/153 aggiunti; 540 file SPIR-V/Xenos già compilati
identici byte per byte. Pack completo 193→195 sorgenti (184→186 SPIR-V
unici, 0 errori): tutte le 193 entry preesistenti identiche, più soltanto
VS152/153 con UBO b0, nessuna texture. Scene/sample/present header
identici byte per byte. Prova B54 ASan/UBSan-Werror sul parser originale dei quattro modelli allora presenti, chiavi,
materiale, peso, troncamento. Confronto dati: MDLB 2630→2652 byte, 3 byte
preesistenti cambiati (offset materiale/count), append22 allineamento e
materiale; DAT 11232→11312 byte, SHA256
`6d4d5b6240da393e62b989a575b7258954e8ea32b517c6c17845af320cd6ef35`.

```sh
python3 -B generate_live_player_model.py --out /tmp/fixture-Yoyo.dat
g++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined \
  -I<staged-source>/src test_live_player_model.cpp -o /tmp/live-model
ASAN_OPTIONS=detect_leaks=0 /tmp/live-model /tmp/fixture-Yoyo.dat
```

Il vero gate futuro deve osservare `CPlayer`, `PlayerCamera`,
`CStageRegions`, `modelVisible`, materiali di tutte le mesh, pose e
lifecycle dopo frame stock. Nessuna chiamata draw o stato forzato
nell'oracolo; usare soltanto dati sintetici visibili e capture reale (come
B49). Non dichiarare una partita giocabile dalla sola compilazione.


## Diagnosi B54: slot naturale Blink nella prima camera reale

[Run B54](https://github.com/ulustario/Jet2/actions/runs/52985789411),
job [titlelive](https://github.com/ulustario/Jet2/actions/runs/52985789411/job/164060407820):
il loader originale CMD44/52 è arrivato al tick28. Il crash è avvenuto
in `CPlayer::DrawPlayer` fase5 prima del marker post-frame ACTOR:
PC 0x822B6054, LR 0x822B53F0, write 0x100000058. Dopo espansione basic
compression XEX, le istruzioni attorno al PC corrispondono byte per
byte al target movement della stessa build, simbolo DrawPlayer
0x822AD4D0+0x10A4 (shift 0x7AE0). Caricano
`partModels[0]` a +0xF8C, indicizzano `models[13]` a +0xF20,
scrivono `CModel::alphaOverride` +0x58 attraverso il sentinel -1.
Il sorgente originale `CPlayer::Blink()` cambia il modello1 in
modello2 durante i frame 0..5 e 21..25 di ciascun ciclo60. La fixture
non era mai stata sottoposta a questa camera live; mancava slot2.
Non è una modifica alla logica di gioco né una ragione per saltare il draw.

La correzione aggiunge esclusivamente uno slot sintetico2 con lo stesso
MDLB pesato/materiale già validato e la stessa lista di chiavi. Gli
slot0/1/5/9 e le due texture restano byte-identici: Yoyo.dat 11312→13972
byte, SHA256 `f567bc254a5f52438e4785f21b46daf67f41d77f27973bf0c1691375c69ba6c0`.
Confronto intero albero live (96 file): differiscono solo Yoyo.dat e
il corrispondente manifest. Nessun'altra variante usa questo generatore.
Il test host estrae il corpo effettivo di Blink dalla sorgente usata dal
target e lo esegue per 120 frame, controllando indipendentemente tutti
i confini e 22 selezioni dello slot2 appena verificato col parser reale.
L'oracolo guest controlla la proprietà di tutti e cinque i modelli e
delle tre parti realmente selezionate e osserva sia slot1 sia slot2 nei 60 tick,
con un marker del primo blink reale verificato indipendentemente, senza
alterare animazione o input.
Il workflow conserva anche mappa e .nm del solo target live per eventuali
diagnosi successive. Il collaudo Xenia della correzione è ancora aperto.
