# NMax compatibilità verificabile per Xenos

Tutti gli 11 VS baseline falliti (2,15,47-52,63,64,79) avevano
`GLSL.std.450 #80` = NMax nel report reale run 52765333356.
Il generatore FixedVertexSource usa max(dist,1e-6), max(dot(...),0)
e max(materialPower.x,0.0001) nel percorso illuminazione.

[Khronos SPIR-V 1.0 GLSL.std.450](https://registry.khronos.org/SPIR-V/specs/1.0/GLSL.std.450.html):
NMax preferisce l'operando non NaN; in caso di parità ritorna x.
Xenos SM3 MAX sceglie a se confronto ordinato a>=b, altrimenti b
(vedi Xenia Canary pinned `src/xenia/gpu/dxbc_shader_translator_alu.cc`
kMax). xost usa MAX per FMax. Quindi **solo quando b è literal finito**,
la semantica è la stessa per NaN, infinito e valori ordinari, e torna in
caso di parità anche con zero con segno. Quando literal finito nonzero
è a, si può scambiare: se i valori si eguagliano i bit coincidono
(e con NaN variabile, il literal resta b). Literal zero in a con
operando dinamico: non scambiarlo, altrimenti il segno di zero della
parità può cambiare. Literal NaN, infinito, denormale, o due operandi
dinamici: rifiuto, non mascherare il limite del compiler.

Il rewriter opera sul modulo SPIR-V 1.0 validato: verifica import esatto
GLSL.std.450, tipo scalar/vector f32 e literal OpConstant,
OpConstantComposite, OpConstantNull; trasforma solo NMax 80 → FMax 40
con la prova sopra. Nessun rewrite di NMin/NClamp. Riconvalida con
spirv-val dopo le modifiche, reflection dopo il rewrite. Hash SPIR-V
pre/post e lista dettagliata rewrite result-id, literal-id, bit pattern,
swap nel report. Moduli di altri set non toccati.
Test host Python include NaN, ±Inf come runtime input, signed zero,
denorm/NaN/Inf literal rejected, vector literal, malformed/unproved
cases. Eseguire `python3 ports/xbox360/gpu/nmax_rewrite_test.py`.

Lo shader xost reale deve essere ricompilato/ridimostrato, non
dichiarato automaticamente passato. Lo scope riguarda il backend Xbox
360, non il compiler PC.
