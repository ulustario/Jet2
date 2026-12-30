# Renderer stock Xbox 360: closure concreta

Funzione `jet2_add_host_renderer_runtime(name REPO <repo> [DISPLAY|OFFSCREEN] BACKEND <archive> EXISTING <archives...>)`.
DISPLAY usa `gpu::CreateXenosDisplay(false)` del backend WSI (c451bb44, scaled copy f0d00ec8).
OFFSCREEN è separato e può usare XENIA_EXPAND_INDICES. Non presentare frame offscreen.
Il backend DISPLAY richiede JET2_XENOS_DISPLAY e pacchetto shader incluso compositore/scale.
Il provider compila realmente device.cpp, shaders.cpp, globals.cpp (solo stato D3D guest),
textures.cpp, snow.cpp e video_options.cpp. `<name>_inventory` esegue ld -r su tutti gli
archivi selezionati per evidenziare eventuali duplicati e residual import.

Staging: invocare `apply_render_flow_fixups(path,text)` di native32_render_flow.py per Action.cpp
e ActMan.cpp originali. 35 chiamate DrawList* e drawListByMode verificati su sorgente reale,
con scope ripristinato dopo ogni draw e annidamento. HostCurrentDrawAction/HostDrawActionObject,
HostPlayerViews/StageUp/Playing/FlowState e HostLogWhere leggono le classi originali,
non un oggetto fittizio. Action.cpp LP64 audit compile PASS; ActMan.cpp audit vecchio manca
solo dichiarazione Sleep (presente nel target ABI attuale), non ancora runtime PPC.

Profilo stock: 640×480 render 4:3, 60 tick con REFRESH 59.94 originale, WSI fisica 720p,
1×MSAA/aniso, original boost, nessun HDR/neve/HD/mod/launcher desktop/online o musica custom.
DSP audio locale provvisorio (xboxDsp=0, secondo audio agent) finché verificato su dati reali.
Nessuna modifica ai default desktop. Pacchetto shader offline reale, shader assente = errore esplicito.
Le funzioni HLSL Snow originali vengono compilate uguali; la neve moderna è disabilitata.
CPU texture usa l'uploader e le conversioni endian originali/già portate del ramo GPU c3c8450,
con estensione totale e pitch verificati prima di accedere alla memoria. Payload asset LE,
output BGRA/BC come backend. Importante: le scritture runtime delle superfici graffiti tramite
Lock/Unlock necessitano ancora un confine texel native↔LE separato (non inferire dalla flag CREATED).

Test host GCC14 LP64: 6 TU reali + test, compilazione oggetti e ld -r senza duplicati PASS.
Link con --gc-sections ed esecuzione `JET2_NATIVE_DEVICE_STATE PASS` usando D3DDevice_* reali,
stato globale condiviso, indice WORD* nativo, texture lineare/BC e limiti layout, default stock.
`jet2_native_device_state_regression()` in ports/xbox360/simd/native_device_state_regression.cpp,
macro JET2_NATIVE_DEVICE_STATE_TEST_NO_MAIN. Niente fake GPU e niente file del gioco. Non è un test
grafico: manca prova PPC/Xenia e collegamento del backend/gioco completo.

Import residui dopo link parziale dei sei TU: HostCurrentDrawAction/DrawActionObject/PlayerViews,
HostLoadMenuSeconds/Playing/StageUp/LogWhere (hook Action e ActMan sopra);
HostHudHidden (input nativo); g_projectionBuffer/g_viewVolume (renderer game);
HostLog/Fatal/DumpThread(s)/FrameRecord (logger nativo); funzioni kernel timer/eventi/thread/SRW,
IsBadReadPtr, file/path (CPU provider); gpu::CreateXenosDisplay/XenosScaledCopy (backend GPU WSI).
Nessun import di SDL, HD sheets, skin/mod, PNG, online/network, async shader compiler o
launcher. Libreria standard C/C++ resta da verificare sulla toolchain xsdk.
