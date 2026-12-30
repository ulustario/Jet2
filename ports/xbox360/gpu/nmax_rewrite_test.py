from compile_hlsl_xenos import lower_literal_nmax, ShaderError
import math
import struct
def inst(op,*args):return [((1+len(args))<<16)|op,*args]
def pack(words):return struct.pack("<"+"I"*len(words),*words)
def string_words(s):
    v=s.encode()+b"\0";v+=b"\0"*((-len(v))%4);return struct.unpack("<"+"I"*(len(v)//4),v)
def fixture(bits,first=False,vector=False,other_set=False):
    words=[0x07230203,0x00010000,0,100,0]+inst(11,1,*string_words("Other" if other_set else "GLSL.std.450"))+inst(22,2,32)
    words+=inst(43,2,3,bits)
    typ,lit=2,3
    if vector:
        words+=inst(23,4,2,2)+inst(44,4,5,3,3);typ,lit=4,5
    words+=inst(12,typ,20,1,80,lit if first else 21,21 if first else lit)
    return pack(words)
def words(data):return struct.unpack("<"+"I"*(len(data)//4),data)
def must_fail(data):
    try:lower_literal_nmax(data)
    except ShaderError:return
    raise AssertionError("rewrite doveva fallire")
data,changes=lower_literal_nmax(fixture(0))
assert words(data)[-3:]==(40,21,3) and not changes[0]["swapped"]
data,changes=lower_literal_nmax(fixture(0x3f800000,True))
assert words(data)[-3:]==(40,21,3) and changes[0]["swapped"]
data,changes=lower_literal_nmax(fixture(0x3f800000,vector=True))
assert words(data)[-3:]==(40,21,5) and len(changes[0]["literal_bits"])==2
must_fail(fixture(0,True));must_fail(fixture(0x80000000,True))
must_fail(fixture(0x7fc00000));must_fail(fixture(0x7f800000));must_fail(fixture(1)) # NaN, inf, denorm literal
bad=list(words(fixture(0)));bad[-1]=22;must_fail(pack(bad))
other=fixture(0,other_set=True);assert lower_literal_nmax(other)==(other,[])
# Modello di confronto ordinato Xenos SM3, verificato per NaN e signed zero.
def nmax(a,b):
    if math.isnan(a):return b
    if math.isnan(b):return a
    return b if a<b else a
def xenos_max(a,b):return a if a>=b else b
def bits(v):return struct.pack("<f",v)
vals=[float("nan"),float("inf"),-float("inf"),0.0,-0.0,-1.,1.,0.000001,9999.]
for literal in [0.0,-0.0,1.0,0.000001,-1.0]:
    for value in vals:
        assert bits(nmax(value,literal))==bits(xenos_max(value,literal))
        if literal!=0:
            assert bits(nmax(literal,value))==bits(xenos_max(value,literal))
# Conferma che swap zero arbitrario non sarebbe corretto per il tie originale.
assert bits(nmax(0.,-0.))!=bits(xenos_max(-0.,0.))
print("PASS: NMax literal-only rewrite, NaN, infinity, signed-zero, malformed/unproved refuse")
