# Integrazione target-only nel backend D3D guest

Il codice host/device.cpp usa ora la CPU path PPC sotto `JET2_XBOX360_TARGET`, senza cambiare il percorso desktop:
- D3DDevice_CreateVertexShader: determina lunghezza della declaration legacy pointer-only con controllo reale IsBadReadPtr per ogni token/payload; poi parser host riusato con bounds. Valida anche header/length del programma, non crea handle fallito.
- Fetch: copia layout originale e prepara stream in native_vertex_bridge.hpp. Buffer host-created usa Format (NewBuffer memorizza size effettiva) più offset Data/memory; registered resource e DrawUP hanno solo pointer, quindi range minimo richiesto verificato tramite reale IsBadReadPtr, senza inventare una capacità. Il controllo non sostituisce una futura registry di dimensione logica di ogni risorsa.
- Fetch usa expand_vertex_declaration: float4 dense, default per stream assenti. Impedisce FVF ancora pesato nel percorso fixed (richiede CPU skinning o programmable declaration). Max 32 MiB expansion per draw (budget esplicito, non taglia dati).
- DrawIndices valida indice native WORD leggibile e base+low, abbandona draw non valido. DrawVertices/DrawUP/DrawIndices continuano a Submit e gpu::Draw esistenti solo se fetch riuscito. Geometry cache desktop non eseguito sul target finché non è verificata la lifetime dei buffer (evita probe prima della validazione).

Richiede include path contenente `fvf_host.inc` generato da prepare_fvf_fetch.py e vero backend di memoria IsBadReadPtr. Il backend D3DDevice completo e la pipeline Xenos non sono ancora linkati: gli hook sono codice effettivo, non prova del rendering. Il ramo non-Xbox preserva l'originale (verificato confronto condizionale al netto degli spazi vuoti).

Prova host: da repo con submodule,
```sh
python3 -B ports/xbox360/simd/prepare_fvf_fetch.py --out /tmp/jet2-vertex
g++ -std=c++17 -Wall -Wextra -Werror -O1 -fno-fast-math -ffp-contract=off -fno-strict-aliasing \
 -fsanitize=undefined -fno-sanitize-recover=all -I/tmp/jet2-vertex \
 ports/xbox360/simd/native_vertex_bridge_regression.cpp -o /tmp/native-vertex-regression
/tmp/native-vertex-regression
```
Il gate controlla pointer-only token scanner, payload costanti, dimensioni risorsa note/ignote, first/count, default stream, stride e troncamenti. Callback sintetico solo per verificare limiti noti delle tre allocazioni del test. Host GCC 14 con UBSan PASS exit 0. Inoltre le funzioni target NativeVertexReadable, NativeParseDeclaration, NativeFetch e D3DDevice_CreateVertexShader reali estratte dal device.cpp compilano syntax-only con tipi Slot/VertexLayout/VertexShaderObject/XResource/XHostResource reali.

Target PPC: compilare stessa prova senza sanitizer; `JET2_NATIVE_VERTEX_BRIDGE_TEST_NO_MAIN` consente di chiamare `jet2_native_vertex_bridge_regression()`. Aggiungere `JET2_VERTEX_BRIDGE_NATIVE_READ` e link reale memory ABI per controllare anche IsBadReadPtr su **array statico nell'immagine XEX e stack reale**, indispensabile per shader declarations e DrawUP; questo passo non è ancora stato eseguito.

Per il backend shader/device che usa l'effettivo host/device.cpp, generare fvf_host.inc in fase staging e passare `-I<generated>`; non duplicare il parser nel backend Xenos. UBYTE attributi raw in ordine logico, WORD/DWORD/float già nativi dal loader.
