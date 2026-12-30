# Staging e dipendenze del gruppo renderer MUSASHI

Il gruppo testato comprende venti TU reali complete: MeshLists, DrawObjects, QuadDrawing, ShadowVolumes, SseHelpers, Tangents, LinearCurve, GraphicsInitialize, DeviceSetup, MGameGL, MMath, MMatrix, CollisionPlane, MatrixStack, MatrixQuaternions, DeviceCaps, DeviceLights, CurveFactory, Curves, MatrixAngles. Le due matrici vengono dall'overlay src/; il resto dal submodule e dai corpi assembly sostitutivi di x64/ tramite apply_unit_fixups.

Estensione del helper whitelist: DrawObjects/QuadDrawing/ShadowVolumes, DeviceCaps/DeviceLights/DeviceSetup, GraphicsInitialize/MGameGL/CurveFactory/Curves/MatrixAngles. Il renderer resta in staging, senza abilitazione automatica della lista positiva. Tre adattamenti nativi:
* MGameGLFont::drawFormat: in x86 il va_list era (char*)((&fmt)+1); su PPC gli argomenti variadici possono essere nei registri. Usa va_start/va_end e la stessa wvsprintfA reale di host/posix/kernel.cpp, non una stub. La politica dimensione del buffer originale è separata.
* Intrinsic _rotl su uint32_t con conteggio modulo 32 per ShadowVolumes.
* GetVertexSize usa cascata fallthrough originale per numero set texture, ora esplicitamente annotata.

Verifica host di tutte venti TU con ABI b47a18e62e e dichiarazioni degli import esistenti (GlobalAlloc/LocalFree, GPTR, SetRect/CopyRect, XGetAVPack, wvsprintfA/_gcvt). `-fpermissive` **solo audit host64** perché alcune classi guest usano DWORD per un puntatore nativo a 32 bit; non abilitarlo nel target PPC32. Compilazione di ogni TU e link rilocabile `ld -r` PASS, nessuna definizione duplicata. Non è ancora un link eseguibile completo e non invoca Direct3D.

## Import esterni dopo il link rilocabile dei venti oggetti

- D3DDevice_* (buffer/texture/vertex shader/pixel shader, draw batch/indexed, transforms/viewport, state, stream, clear, render target, gamma, reset/swap, callback vblank), D3DResource_*, D3DSurface/Texture/VolumeTexture/VertexBuffer, Direct3D*, XGCompressRect/XGSet*Header, D3D_Alloc/FreeContiguousMemory, D3D__DirtyFlags/IndexData/RenderState/TextureState: da backend vero, CPU fetch/draw adapter e backend GPU; non risolvere con no-op.
- KernelVirtualAlloc/Free, VirtualProtect, GlobalAlloc/LocalFree: game_heap/memory ABI; CPU owner ha già adattato firma SIZE_T e GPTR. CloseHandle, CreateFileA, KernelReadFile, GetFileSize, FlushFileBuffers: file ABI esistente. SetRect/CopyRect, QueryPerformanceCounter/Frequency, _gcvt, wsprintfA/wvsprintfA: implementazioni reali di sistema. XGetAVPack/XGetVideoFlags/XGetVideoStandard: capacità video reali o strategia piattaforma esplicita, non fittizia.
- IID_IUnknown: `Jet2Decomp/src/XDK/Uuid/unknwn.c` (non duplicare un GUID arbitrario).
- CloseFile(void*) e ReadBytes(void*,void*,unsigned): `JSRF/Event/Event.cpp` (le vere funzioni usano file ABI). Non duplicarle se si collega Event.cpp.
- InitDrawPart2/4/5/6/7/8, ReleaseDrawPart2/4/5/6/7/8, CMGameGL::ClearDefaultViewport e DrawDebugExtras (bootstrap): alias leaf del linker originale JSRF/aliases.asm. `native32_render_aliases.generate_render_aliases(repo,build.functions)` restituisce bytes del TU NativeRendererAliases.cpp con corpi copiati dalle funzioni reali e verifica alias e corpo originale. Non usa cast di this tra classi diverse e non inventa un no-op: i leaf originali sono verificati identici. Aggiungere al manifest staging come unità generata, e non collegare due volte gli stessi alias se un generatore globale li fornisce già.
- Runtime C/C++: memcpy/memset/math/fenv, operator new/delete, unwind/RTTI (se supportato), clock/timer (sul target __rdtsc via time base PPC).

Nel gate del target compilare con xsdk i singoli oggetti e fare un link rilocabile o inventory `nm -u -C` prima del link finale. Le dipendenze game/ABI sopra sono verificabili e l'elenco distingue ciò che manca realmente dal codice già portato. Non è consentito dichiarare render PASS finché backend non produce frame reale.
