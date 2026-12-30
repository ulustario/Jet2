# MMath, MMatrix e geometria collisioni (Xbox 360)

Questa regressione **collega le unità reali**: MMath.cpp, MMatrix.cpp, CollisionPlane.cpp di Jet2Decomp, con le sostituzioni assembly C++ già presenti in Jet2, più MatrixStack.cpp e MatrixQuaternions.cpp di src/MUSASHI. Nessun algoritmo di gioco viene duplicato. I globali di matematica, RNG, tabelle seno/coseno e matrice sono quelli veri. La fixture XTL implementa soltanto l'allocazione per il test (calloc/free; errore iniettabile) e le firme minime.

Il preparatore riusa `build.replace_asm_functions` e verifica che non resti assembly in alcun corpo. Non modifica il submodule o il build desktop. Contiene anche due adattamenti necessari per il futuro target:
- **SMVersion endian**: il DWORD nativo 0x00000200 è interpretato attraverso major e minor. Nell'header originale l'ordine dei campi della union è little-endian e l'import su PowerPC fallirebbe. Il layout staged inverte l'ordine dei tre campi in big-endian, conservando dimensione 4 e semantica numerica. È una struttura runtime, non un formato disco. Il test esegue export/import di entrambi i moduli e controlla anche una versione con tutti i campi diversi da zero.
- **TrianglePlane**: i due angoli sono float* nell'overlay; conserviamo dimensione 0x30 su target 32 bit e su host 64 bit analogamente a wide.py. Il test controlla la dimensione delle strutture.

Comando host da radice repo con Jet2Decomp già inizializzato:
```sh
python3 -B ports/xbox360/simd/prepare_math.py --out /tmp/jet2-math
g++ -std=c++17 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-variable -Wno-missing-field-initializers -Wno-unknown-pragmas \
 -fno-fast-math -ffp-contract=off -frounding-math -fno-strict-aliasing -fsanitize=undefined \
 -DJET2_XBOX360_SIMD_TEST -Iports/xbox360/simd/math_fixture -I/tmp/jet2-math -Ix64/xbox360 -Ix64/include \
 /tmp/jet2-math/*.cpp ports/xbox360/simd/mmath_regression.cpp -o /tmp/mmath-regression
/tmp/mmath-regression
```
Per Xenia, gli stessi sorgenti staged e il test nel runner con `JET2_MMATH_TEST_NO_MAIN`; chiamare `jet2_mmath_regression()`. Non collegare simultaneamente matrix_regression.cpp che definisce fixture dei medesimi globali, né altri shim di GraphSearch che definiscano vDistSquared. Nel target completo bisognerà includere gli adattamenti SMVersion/TrianglePlane nello staging globale prima di compilare anche i consumer dei loro header. La prova non sostituisce il test con i dati originali né verifica tutte le geometrie possibili.
