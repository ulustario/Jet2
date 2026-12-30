# Verifica converter e reflection con fixture sintetiche indipendenti.
from compile_hlsl_xenos import annotate, reflect, ShaderError
import struct
def fails(fn):
    try:
        fn()
    except ShaderError:
        return
    raise AssertionError("doveva rifiutare")
source="""Texture2D texture0 : register(t0);
Texture3D texture2 : register(t2); SamplerState sampler1 : register(s1);
SamplerState sampler3 : register(s3);
cbuffer PSC : register(b1) { float4 tint; };
float4 main(float2 uv:TEXCOORD0):SV_Target {
    // texture0.Load(fake) e sampler3 non sono uso reale
    return texture0.Sample(sampler1,uv)+texture2.SampleLevel(sampler1,float3(uv,0),0)*tint;
}"""
out,plan=annotate(source)
assert plan==[{"texture":0,"sampler":1,"binding":2},{"texture":2,"sampler":1,"binding":4}]
assert out.count("vk::combinedImageSampler")==4 and "SamplerState sampler3" not in out
assert "texture0.Sample(jet2_xenos_sampler_t0,uv)" in out and "texture2.SampleLevel(jet2_xenos_sampler_t2," in out
assert "register(b1)" in out
fails(lambda:annotate(source.replace("texture0.Sample(sampler1,uv)","texture0.Load(int3(0,0,0))")))
fails(lambda:annotate(source.replace("texture0.Sample(sampler1,uv)","texture0.Sample(sampler1,uv)+texture0.Sample(sampler3,uv)")))
fails(lambda:annotate(source.replace("register(t2)","register(t6)")))
fails(lambda:annotate(source.replace("register(t2)","register(t2,space1)")))
fails(lambda:annotate(out))
def inst(op,*args):
    return [((1+len(args))<<16)|op,*args]
# Mini-modulo di reflection, non è uno shader eseguibile; spirv-val è
# obbligatorio per i veri shader. Type sampled image pointer @ set0 binding2,
# UBO struct pointer @ binding1. Modello execution fragment.
words=[0x07230203,0x00010000,0,100,0]
words+=inst(15,4,50,0x6e69616d,0)
words+=inst(27,8,7)+inst(32,9,0,8)+inst(59,9,10,0)
words+=inst(30,11,1)+inst(32,12,2,11)+inst(59,12,13,2)
words+=inst(71,10,33,2)+inst(71,10,34,0)+inst(71,11,2)+inst(71,13,33,1)+inst(71,13,34,0)
pack=lambda ws: struct.pack("<"+"I"*len(ws),*ws)
assert reflect(pack(words),"ps",plan)[1]=={2:"combined",1:"uniform"}
fails(lambda:reflect(pack(words),"vs",plan))
fails(lambda:reflect(pack(words),"ps",[]))
fails(lambda:reflect(pack(words[:-1]),"ps",plan))
bad=words.copy();bad[1]=0x00010300;fails(lambda:reflect(pack(bad),"ps",plan))
print("PASS: HLSL pairing, shared sampler, SPIR-V 1.0 reflection, fail-closed cases")
