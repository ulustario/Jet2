# Regressione delle unità Matrix reali

Compila e collega `src/MUSASHI/MatrixStack.cpp` e `src/MUSASHI/MatrixQuaternions.cpp` senza riscriverle, riusando lo shim SSE. La fixture fornisce soltanto i tipi XTL e i globali che normalmente arrivano dalla libreria MMatrix/MMath e dalla piattaforma. Le strutture e firme del motore provengono dagli header originali del submodule Jet2Decomp; non sono duplicate. Gli alias rint/fmin/fmax riproducono il comportamento già presente in posix.h. `__ptr32` è vuoto: su PPC i puntatori sono a 32 bit. Il test host è a puntatori nativi e non misura l'ABI dei pacchetti disco.

Da radice del repo con submodule presente:
```sh
g++ -std=c++17 -Wall -Wextra -Werror -Wno-unused-parameter -fno-fast-math -ffp-contract=off -frounding-math -fno-strict-aliasing -fsanitize=undefined \
 -DJET2_XBOX360_SIMD_TEST -Iports/xbox360/simd/matrix_fixture -Ix64/xbox360 -Ix64/include -IJet2Decomp/src/MUSASHI \
 src/MUSASHI/MatrixStack.cpp src/MUSASHI/MatrixQuaternions.cpp ports/xbox360/simd/matrix_regression.cpp -o /tmp/matrix-regression
/tmp/matrix-regression
```
Per riferimento desktop nativo usare `-Ix64/posix` al posto di `-Ix64/xbox360`. Per Xenia usare gli stessi tre sorgenti nel target PPC di test, senza sanitizer; `JET2_MATRIX_TEST_NO_MAIN` consente di chiamare `jet2_matrix_regression()` dal runner integrato.

Prove: push/pop e identità, traslazione, trasformazione normale e vertice, trasformazione con stride e sentinel, prodotti in ordine diverso contro riferimento scalare double, trasposizione, inversione verificando il prodotto di ritorno, rotazioni asse e quaternion, scala. I test rispettano la convenzione row-major dell'overlay. Non provano tutte le funzioni (es. LookAt) o l'integrazione con il gioco completo. L'overlay assume un input valido (TransformVertices con n>0, matrice invertibile con pivot non nullo, stack allocato); non cambia la semantica originaria per casi fuori contratto. Nessun cambiamento ai sorgenti desktop. Rimane il collegamento ai globali reali, il percorso build.py e l'ABI PPC di sistema (da collaudare su Xenia e console).
