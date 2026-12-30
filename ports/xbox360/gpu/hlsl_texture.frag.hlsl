// Fixture sintetica: binding logici t0/s0 e cbuffer b1 come Jet2.
Texture2D<float4> texture0 : register(t0);
SamplerState sampler0 : register(s0);
cbuffer PSC : register(b1) { float4 colourScale; };
float4 main(float2 uv:TEXCOORD0) : SV_Target {
    return texture0.Sample(sampler0,uv)*colourScale;
}
