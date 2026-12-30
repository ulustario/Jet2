# Vertex declaration programmabile (CPU)

Estende il fetch FVF precedentemente riusato con il vero ParseDeclaration di host/device.cpp. Generatore estrae gli stessi Slot/VertexLayout/TypeSize/Layout/FetchAttribute, senza inventare registri ATTR. Il wrapper `vertex_declaration_fetch.hpp` impone un limite al parser originale (terminatore nel buffer, token validi, offset a 16 bit, registri e costanti shader, payload contiguo e tipo supportato). I token tessellator non sono gestiti neppure dal port host e vengono rifiutati esplicitamente.

Le sole correzioni del corpo fetch staged per PowerPC:
- copie memcpy delle float, WORD/DWORD/packed non allineati; UBYTE mantiene l'ordine logico delle componenti;
- sign extension esplicita di NORMPACKED3 (11/11/10), evitando lo shift signed UB della versione host.
- `static inline` per l'header condiviso, anche se un gate include solo FVF fixed.

`expand_vertex_declaration` supporta 16 stream, stride e offset, first/count, output float4 dense secondo bitmask originale. Stream assenti vengono omessi come nel Fetch host (default shader); il caso *tutti* assenti richiede il percorso draw default-only distinto. Rifiuta stride insufficiente, truncation/overlap, overflow, data type sconosciuto. Il modello di dati è **native DWORD/WORD/float** dopo decodifica LE al confine; per UBYTE, byte raw in ordine logico, non trattare un array di byte come DWORD da invertire. Per FVF packed il contratto nativo già stabilito non cambia.

Verifica host da radice repo con header GPU e Vulkan-Headers del backend:
```sh
python3 -B ports/xbox360/simd/prepare_fvf_fetch.py --out /tmp/jet2-vertex
g++ -std=c++17 -Wall -Wextra -Werror -O1 -fno-fast-math -ffp-contract=off -fno-strict-aliasing \
 -fsanitize=undefined -fno-sanitize-recover=all -I/tmp/jet2-vertex -I"$VULKAN_HEADERS" \
 ports/xbox360/simd/vertex_declaration_regression.cpp -o /tmp/vertex-regression
/tmp/vertex-regression
```
Per Xenia compilare la stessa prova PPC, senza sanitizer, `JET2_VERTEX_DECL_TEST_NO_MAIN`; chiamare `jet2_vertex_declaration_regression()`. Test due stream disallineati, skip token, packed11/11/10 con negativi, SHORT normalizzato, UBYTE, float2/3, D3DCOLOR, costanti originali e output layout Vulkan dense; first/count, stream mancanti, token troncati e sconosciuti. Host GCC 14 con -Wall -Wextra -Werror e UBSan in memoria ha compilato, linkato ed eseguito il test, exit 0. Non esegue ancora shader o framebuffer.
