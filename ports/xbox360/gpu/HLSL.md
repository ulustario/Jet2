# Conversione HLSL vera per Vulkan4Xenon

Il renderer Jet2 produce HLSL dinamico (host/shaders.cpp, device.cpp)
con due cbuffer b0/b1 e texture/sampler t/s. Vulkan4Xenon non implementa
descriptor sampled-image e sampler separati. Il compilatore DXC ha
[attributi combinedImageSampler e binding documentati](https://github.com/microsoft/DirectXShaderCompiler/wiki/Vulkan-combined-image-sampler-type).
Il backend Windows resta invariato.

## Conversione fail-closed

`compile_hlsl_xenos.py`:
1. Individua dichiarazioni statiche Texture2D/3D/Cube e SamplerState
   registrate t0..3 e s0..3; individua le coppie reali dalle chiamate
   Sample, SampleLevel, SampleBias, SampleGrad. I commenti non contano.
2. Mantiene binding b0,b1. Coppia texture tN + sampler sM ha binding
   deterministico N+2, manifest esplicito texture/sampler.
   Anche uno stesso sampler logico condiviso fra più texture è
   supportato: una dichiarazione sampler alias per ogni texture, sempre
   con binding identico alla relativa immagine. I sampler logici non
   usati vengono rimossi. Più sampler differenti per una stessa texture
   non sono ancora supportati e la conversione si ferma.
3. DXC host, target Vulkan 1.0, `-fvk-use-dx-layout` (non cambiare
   layout CPU delle costanti), stage IO in ordine dichiarazione,
   flip-y come backend PC. Nessun t/s-shift perché binding espliciti.
4. `spirv-val --target-env vulkan1.0` obbligatorio. Parser binario
   verifica versione SPIR-V 1.0, stage, binding set=0, tipi effettivi
   (UBO b0/b1 o combined image sampler previsti dal pairing).
   Il manifest registra hash sorgente originale/convertito/SPIR-V,
   flags, versioni compiler/validator e reflection.
5. Genera C con uint32_t nativi dal binario SPIR-V little endian,
   senza bundle GLSL. XSDK/xost compila i veri moduli sul target.

`Texture.Load`, dimension queries, gather, UAV, sampler parameters,
array di risorse, t4/t5 e annotazioni Vulkan già presenti richiedono
analisi dedicata: NON sono convertiti silenziosamente.
La pipeline dinamica del gioco richiede ancora integrazione generator
HLSL, descriptor material, cache versionata, conversione di questi
casi e test su shader effettivi. Non promette compilabilità di ogni
shader solo perché DXC ha generato SPIR-V: xost può rifiutare opcodes
o limiti di register/flow.

## Gate HLSL su GPU

`hlsl_texture.vert.hlsl` usa float4 per input ATTR0/1 come Jet2.
`hlsl_texture.frag.hlsl` usa t0/s0 e cbuffer b1. Compila in combinato
binding 2 e UBO 1; questi tipi vanno confermati dal binario.
Il gate riusa upload e readback texture dei quattro formati, con
moltiplicatore colore non banale letto dalla UBO (R*0.5, G*1, B*0.25).
Così una UBO ignorata o binding errato causa errore. L'alpha resta intatto.
Il gate verifica anche `v4x_shader_counts()` (>=2 moduli compilati
o letti dalla cache); nessun bundle offline precompilato può mascherare
il risultato. Nessun asset del gioco.

Requisiti host Linux: DXC ufficiale pinned, ad es.
[v1.8.2505.1](https://github.com/microsoft/DirectXShaderCompiler/releases/tag/v1.8.2505.1)
(client `linux_dxc_2025_07_14.x86_64.tar.gz`), spirv-tools
(`spirv-val`), Python3. Il workflow deve verificare pin/hash del
download e salvare il manifest; non c'è download automatico nello script.
`XENOS_DXC` e `XENOS_SPIRV_VAL` sono path file espliciti.
```sh
python3 ports/xbox360/gpu/compile_hlsl_xenos_test.py
cmake -S ports/xbox360/gpu -B /tmp/jet2-xenos -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/xsdk/cmake/xsdk.cmake \
  -DXSDK_TOOLCHAIN=/path/to/xsdk-gcc -DV4X_ROOT=/path/to/vulkan4xenon \
  -DXENOS_DXC=/path/to/dxc -DXENOS_SPIRV_VAL=/usr/bin/spirv-val \
  -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/jet2-xenos --target jet2_xenos_hlsl
```

Conservare `hlsl_texture_manifest.json`; Xenia WARP/D3D12 o Vulkan,
non GPU null, atteso:
```
XENON_HLSL shaders: compiled=2 read=0
XENON_TEXTURE BGRA8: inside=1600 outside=1392 errors=0
XENON_TEXTURE BC1_RGBA: inside=1600 outside=1392 errors=0
XENON_TEXTURE BC2: inside=1600 outside=1392 errors=0
XENON_TEXTURE BC3: inside=1600 outside=1392 errors=0
XENON_HLSL IMAGE: jet2_hlsl_readback.ppm
XENON_HLSL RAW: jet2_hlsl_readback.bgra
XENON_HLSL PASS: DXC SPIR-V 1.0, runtime Xenos compile, combined binding 2 and UBO b1
exit: status 0
```
PPM RGB 256x64 e BGRA raw quattro frame 64x64 sequenziali.

Stato: unit test annotazione/relazione sampler/share, reflection,
rifiuti su resource non supportate e versione errata PASS; syntax
host C++ -Werror PASS; oracolo colore scalato static_assert PASS.
DXC e spirv-val non presenti nell'ambiente host dell'analisi: il
compilatore effettivo, XEX e runtime GPU devono ancora essere provati.
