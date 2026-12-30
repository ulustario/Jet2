# Compatibilita' SIMD Xbox 360

Il port x64 contiene gia' sostituzioni C++ delle funzioni assembly originali: non si riscrivono i corpi. Le overlay di MeshLists, QuadDrawing, MatrixStack, MatrixQuaternions, LinearCurve, MMath, SseHelpers, ecc. usano un sottoinsieme SSE di load/store, shuffle, operazioni float scalar/packed e conversioni float-int. `x64/xbox360` fornisce uno shim scalare per questi usi, acceso **solo** aggiungendo `-Ix64/xbox360` davanti a `x64/posix` e `x64/include` nel futuro target PPC. Nessuna modifica al build PC/ARM. L'originale `piii.h` mantiene gli helper PiiiRcpSS/PiiiRsqrtSS che usano reciprocali/radici esatte gia' scelti da Jet2; non sono necessarie le stime native _mm_rcp_ss/_mm_rsqrt_ss, menzionate solo in un commento. L'header `intrin.h` riusa gli Interlocked esistenti e fornisce il time base PPC per __rdtsc, non un contatore al clock x86.

Le lane hanno ordine logico, i trasferimenti di memoria usano memcpy (anche parole di colore e NaN, anche buffer non allineati). I dati sono in endian CPU: questo non sostituisce la decodifica LE di file/risorse. Le conversioni fuori range/NaN danno INT32_MIN come x86. MXCSR emula solamente i bit di rounding consultati da CurveBase; non DAZ, FTZ, flag o trap. La semantica floating-point presuppone -ffp-contract=off -fno-fast-math -frounding-math. La precisione e il supporto fenv di xsdk/PPC restano da verificare su Xenia e hardware. Non si pretende VMX ottimizzato: prima correttezza, poi misure e ottimizzazione.

Test host x86 (confronto native SSE, tutte 256 permutazioni, valori limite e NaN), e overlay reale LinearCurve:
```sh
g++ -std=c++17 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -frounding-math -fsanitize=undefined ports/xbox360/simd/sse_regression.cpp -o /tmp/sse-regression
/tmp/sse-regression
g++ -std=c++17 -Wall -Wextra -Werror -fno-strict-aliasing -fno-fast-math -ffp-contract=off -frounding-math -Ix64/xbox360 -fsanitize=undefined ports/xbox360/simd/curve_regression.cpp -o /tmp/curve-regression
/tmp/curve-regression
```
Il test curve include l'overlay esistente con i soli tipi minimali di test. Non compila il gioco completo. Prossimo gate: aggiungere la directory include al build target, eseguire il test curve (con logging xsdk al posto di puts) sul PowerPC emulato, quindi benchmark su console.
