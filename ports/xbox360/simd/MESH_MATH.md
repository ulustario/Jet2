# SIMD della geometria di MeshLists

Usa `prepare_mesh_math.py` per generare una prova standalone della parte CPU effettiva di MeshLists e SseHelpers, senza mock della matematica. Il preparatore include anche MMath, MMatrix, MatrixStack, MatrixQuaternions e CollisionPlane reali, per cui la matrice e la tabella trigonometrica sono quelle del gioco. Le sole fixture sono i tipi XTL di sistema, allocazione, due puntatori dei globali grafici; QuadDesc e dichiarazioni vengono estratti dai sorgenti originali. Nel port completo non si deve aggiungere il test MeshListsCpu se già si compila MeshLists intera; il medesimo codice arriva dall'overlay. Lo staging globale ripristina lo static del CopyRows privato di MeshLists (diverso dal CopyRows pubblico di DrawObjects) per evitare un doppio simbolo.

```sh
python3 -B ports/xbox360/simd/prepare_mesh_math.py --out /tmp/jet2-mesh
g++ -std=c++17 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-variable -Wno-missing-field-initializers -Wno-unknown-pragmas \
 -fno-fast-math -ffp-contract=off -frounding-math -fno-strict-aliasing -fsanitize=undefined \
 -DJET2_XBOX360_SIMD_TEST -DJET2_MMATH_TEST_NO_MAIN \
 -Iports/xbox360/simd/math_fixture -I/tmp/jet2-mesh -Ix64/xbox360 -Ix64/include \
 /tmp/jet2-mesh/*.cpp ports/xbox360/simd/mmath_regression.cpp ports/xbox360/simd/mesh_math_regression.cpp -o /tmp/mesh-regression
/tmp/mesh-regression
```

Per eseguire anche MMath da main proprio, chiamare `jet2_mmath_regression()` e `jet2_mesh_math_regression()` con `JET2_MMATH_TEST_NO_MAIN` e `JET2_MESH_TEST_NO_MAIN`. Il target PowerPC usa gli stessi unit source senza sanitizer. Non linkare fixture duplicate di matrix_regression.

Test: copy raw words e stride; skinning posizione/normale con pesi estremi e intermedi e indici osso packed; trasformazioni rigide; interpolazione con normalizzazione e sentinelle; quad ruotato (colori/coordinate packed preservati); segmenti e unpack colori; reciprocal scratch e normalizzazione triangolo con helper veri. Il controllo scalare per skinning usa prodotti double indipendenti dall'overlay, e la prova preserva la sentinella dopo il buffer. Le parole packed sono **già native** come richiedono le funzioni del motore; la conversione FVF sul disco spetta al loader. Non verifica D3D, GPU o frame completo.
