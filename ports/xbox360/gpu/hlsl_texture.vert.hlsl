// Fixture sintetica: stesso contratto ATTRn float4 di Jet2.
struct Input { float4 position : ATTR0; float4 uv : ATTR1; };
struct Output { float4 position : SV_Position; float2 uv : TEXCOORD0; };
Output main(Input v) {
    Output o;
    // DXC -fvk-invert-y riporta la coordinata al riferimento Vulkan del gate.
    o.position=float4(v.position.x,-v.position.y,v.position.z,v.position.w);
    o.uv=v.uv.xy;
    return o;
}
