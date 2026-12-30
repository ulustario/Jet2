# Percorso CPU FVF → conversione → skinning

`native32_mesh.py` estende il precedente staging, **senza modificare la versione desktop**. La correzione viene applicata ai corpi reali di MeshLists dopo replace_asm_functions:

- La sorgente di ogni vertice ora parte da `mesh->vertices + i * mesh->stride`. Il percorso precedente camminava solo per i campi FVF; ignorava padding. Verifica puntatori, allineamento, dimensione e overflow prima di accedere alla memoria. Il decoder originale deve continuare a garantire i limiti reali dei buffer.
- Quando la mesh non ha coordinate texture, il codice originale scriveva due word per set indipendentemente dal numero di componenti FVF; per quattro set scriveva otto word e avanzava solo sei. La nuova versione usa il vero TexCoordSize per riempire esattamente ogni set.
- Nel ramo lighting, dopo aver già avanzato il puntatore per diffuse, ora legge il vero specular da source[0] invece di source[1] (oltre fine per ultimo vertice packed).
- WriteOutlineVertices verifica che l'input abbia una normale e che il layout di output sia posizione/colore e usi lo stride corretto.

`prepare_mesh_convert.py` genera fixture di test dagli **stessi** corpi staged e dichiarazioni originali, aggiungendoli al gate MeshLists/SseHelpers. Le funzioni FVF non vengono riscritte. Il callback lighting della fixture verifica solamente quali colori gli arrivano; non sostituisce il renderer o misura l'illuminazione.

Da radice repo con submodule presente:
```sh
python3 -B ports/xbox360/simd/prepare_mesh_convert.py --out /tmp/jet2-convert
g++ -std=c++17 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-variable -Wno-missing-field-initializers -Wno-unknown-pragmas \
 -fno-fast-math -ffp-contract=off -frounding-math -fno-strict-aliasing -fsanitize=undefined \
 -DJET2_XBOX360_SIMD_TEST -DJET2_MMATH_TEST_NO_MAIN -DJET2_MESH_TEST_NO_MAIN \
 -Iports/xbox360/simd/math_fixture -I/tmp/jet2-convert -Ix64/xbox360 -Ix64/include \
 /tmp/jet2-convert/*.cpp ports/xbox360/simd/mmath_regression.cpp ports/xbox360/simd/mesh_math_regression.cpp ports/xbox360/simd/mesh_convert_regression.cpp -o /tmp/mesh-convert-regression
/tmp/mesh-convert-regression
```
Per Xenia, gli stessi sorgenti staged senza sanitizer, `JET2_MESH_CONVERT_TEST_NO_MAIN`, chiamare `jet2_mesh_convert_regression()` dal runner. Non compilare i fixture insieme alla MeshLists completa. 3.200 combinazioni FVF con tutte le quantità di set, dimensioni 1..4, default normali/colori, tre vertici e padding, confrontate con riferimento scalare. Inoltre conversione FVF pesato → funzione SkinVertices reale, outline, specular/lighting, errori formato e pointer con sentinelle.

Il buffer CPU usa DWORD e WORD numerici nativi, non byte raw da disco; il backend GPU e i decoder mantengono i loro confini. Il decoder FVF può per ora rimanere rigoroso sullo stride esatto, oppure dopo validazione supportare padding senza normalizzarlo come dati. Non certifica la compatibilità della TU MeshLists completa con COM/graphics o l'output video.
