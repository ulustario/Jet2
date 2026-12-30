# Mesh CPU full-TU → input backend

Questo gate non usa la fixture MeshListsCpu né MeshConversionFixture. Compila la **TU MeshLists.cpp completa**, MMath.cpp, MMatrix.cpp e CollisionPlane.cpp reali nello staging globale PPC32. I globali di MeshLists e la matematica sono quelli delle unità originali. Sezioni non raggiunte (COM/renderer, allocazioni, etc.) vengono scartate dal linker; nessun mock di classe grafica. Non si invocano ancora MakeMeshBuffer/lighting/draw che richiedono implementazioni della piattaforma.

Aggiunge anche un bridge CPU riusabile dal renderer: `prepare_fvf_fetch.py` estrae direttamente Slot, VertexLayout, TypeSize, LayoutFromFvf, FetchAttribute da host/device.cpp (nessun nuovo mapping ATTR). `fvf_fetch.hpp` chiama tali funzioni esistenti, controllando buffer, stride, capacità, overflow/non-overlap e formato. Accetta solo FVF fixed function XYZ/XYZRHW **dopo** skinning, non l'input programmabile o ancora pesato; il backend richiederà un percorso separato per questi vertex declaration. I dati sono già parole numeriche native (il loader normalizza asset LE).

Dipendenze: staging globale col hook native32_math/native32_mesh e ABI game_build (xtl.h, xtl_calling, xtl_abi + legacy declarations); `__forceinline`, VirtualProtect, ERROR_SUCCESS e alias game_rint/fmin/fmax forniti da ABI. Header `ports/xbox360/gpu/xenos_render_state.hpp` e Vulkan-Headers del ramo GPU.

Comando host da repo dopo merge (e submodule inizializzato):
```sh
python3 -B ports/xbox360/game_build/prepare_game.py --repo . --output /tmp/jet2-meshfull
python3 -B ports/xbox360/simd/prepare_fvf_fetch.py --out /tmp/jet2-meshfull/generated
# VULKAN_HEADERS indica path .../vulkan-headers/include (stesso pin del backend).
g++ -std=c++17 -O1 -fno-fast-math -ffp-contract=off -frounding-math -fno-strict-aliasing \
 -ffunction-sections -fdata-sections -Wl,--gc-sections -fsanitize=undefined -fno-sanitize=vptr -fno-sanitize-recover=all \
 -Wno-unknown-pragmas -DJET2_XBOX360_SIMD_TEST \
 -Iports/xbox360/game_build/include -I/tmp/jet2-meshfull/compat -I/tmp/jet2-meshfull/compat/jet2_legacy \
 -Ix64/xbox360 -Ix64/include -I/tmp/jet2-meshfull/src/MUSASHI \
 -Iports/xbox360/simd -I/tmp/jet2-meshfull/generated -I"$VULKAN_HEADERS" -include xtl_calling.hpp \
 /tmp/jet2-meshfull/src/MUSASHI/{MeshLists,MMath,MMatrix,CollisionPlane}.cpp \
 ports/xbox360/simd/mesh_full_tu_regression.cpp -o /tmp/mesh-full-regression
/tmp/mesh-full-regression
```
Per Xenia, stessi sorgenti compilati PPC, senza sanitizer, `JET2_MESH_FULL_TEST_NO_MAIN` e chiamare `jet2_mesh_full_tu_regression()`. Non collegare i precedenti harness fixture MeshListsCpu, MeshConvertCpu, MMath mock/globali; le unità unificate forniscono gli stessi simboli.

Il gate esegue conversione FVF pesato → SkinVertices reale su tre vertici → fetch originale desktop (ATTR0, ATTR2, ATTR3, ATTR9, dati float4 dense con colore ARGB/UV) → adapter GPU vertex_layout/index_info/narrow_indices. Controlla anche geometry distance via vDistSquared vero, preservazione colore e UV, default delle lane, XYZRHW, set texture monocomponente con padding e rigetto troncamento/overlap/layout pesato. Non è un render grafico: verifica l'input CPU finale verso Vulkan.

Validato host GCC 14 con tutte quattro TU complete, ABI b34d8795 + dichiarazioni __forceinline/VirtualProtect/ERROR_SUCCESS concordate con agente ABI. Compilazione, link con GC e runtime in memoria anonima: exit 0, anche UBSan tranne vptr (il gate non include RTTI del CMGameGL completo). Restano compilazione PPC/Xenia e integrazione al renderer.
