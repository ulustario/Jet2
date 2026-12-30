# Verifica stato grafico originale

Audit host/device.cpp FixedState e backend precedente: ReverseCompare,
shader ReverseDepth, clear 1-z e D24S8, cull CLOCKWISE, mapping write
mask e blend/stencil enum corrispondono alla semantica Vulkan/V4X.
GPU::Sampler anisotropic forza linear min/mag/mip come host desktop,
solo se richiesto dal gioco (profilo stock AF=1). La capability wireframe
nativa viene abilitata soltanto se esposta dal driver per conservare
MGameGL::SetFillMode, senza aggiungere una opzione. Border non supportato
(oltre trasparente nero e bianco opaco) resta fail-closed, non approssimato.
Mip chain 3D non supportata da V4X: log e null espliciti, non scartare mip.
Limite target 1080p e profilo originale invariati.

Gate aggiuntivo jet2_xenos_gpu_device_stencil (stessa fixture HLSL):
usa gpu::Device vero, texture bianca e sintesi geometria, D24S8 clear
stencil 0xA0; write mask low nibble 0x0F reference0x5A -> 0xAA.
Seconda e terza draw colorano interno rosso e guard blu tramite compare
EQ/NE. Quarta draw depth NEVER e stencilDepthFailOp REPLACE su rettangolo
interno -> 0x33. Quinta verde con read mask0x0F e ref3. Oracle tutti
4096 pixel, PPM jet2_device_stencil.ppm, XENON STENCIL PASS. Testa
proprio gli stati usati da ombre/spotlights del gioco (non asset).
Host syntax PASS; runtime su Xenia ancora da provare.
