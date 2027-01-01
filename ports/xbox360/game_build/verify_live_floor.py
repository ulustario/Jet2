#!/usr/bin/env python3
"""Oracolo host indipendente del pavimento sintetico, via raggi world-space."""
import argparse,math
from pathlib import Path
W,H=640,480
HEADER=b"P6\n640 480\n255\n"
WORLD=(((-8,0,-8),(-8,0,8),(0,0,8),(0,0,-8)),((0,0,-8),(0,0,8),(8,0,8),(8,0,-8)))
COLORS=(b"\x00\xff\xff",b"\xff\xff\x00",b"\xff\x00\xff")
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def sub(a,b):return tuple(x-y for x,y in zip(a,b))
def unit(v):
    n=math.sqrt(dot(v,v))
    if not n>1e-10:raise ValueError("degenerate camera")
    return tuple(x/n for x in v)
def camera(eye,target):
    # Stock LookAt roll0: right from world-up cross forward; then corrected up.
    forward=unit(sub(target,eye));right=unit(cross((0,1,0),forward));up=cross(forward,right)
    return right,up,forward
def screen(v,eye,basis,tangent,aspect):
    x,y,z=[dot(sub(v,eye),axis) for axis in basis]
    if not 1<z<5000:raise ValueError("source geometry clipped at near/far")
    return W/2+W*x/(2*z*tangent),H/2-W*y/(2*z*tangent*aspect),z
def edge(a,b,p):return (b[0]-a[0])*(p[1]-a[1])-(b[1]-a[1])*(p[0]-a[0])
def check_poly(poly):
    if any(not all(math.isfinite(x) for x in p) or p[2]<=1 or p[2]>=5000 for p in poly):raise ValueError("invalid projected geometry")
    if any(edge(poly[i-1],poly[i],poly[(i+1)%len(poly)])<=1 for i in range(len(poly))):raise ValueError("invalid cull winding")
def inset(poly,p):
    return min(edge(a,b,p)/math.dist(a[:2],b[:2]) for a,b in zip(poly,poly[1:]+poly[:1]))
def actor_depth(poly,p):
    a,b,c=poly;area=edge(a,b,c);w=(edge(b,c,p)/area,edge(c,a,p)/area,edge(a,b,p)/area)
    if min(w)<-1e-8:raise ValueError("pixel not on actual actor")
    return 1/sum(x/v[2] for x,v in zip(w,poly))
def ray_floor(p,eye,basis,tangent,aspect):
    # Pixel ray in world coordinates has camera-space z component exactly 1.
    x=(p[0]-W/2)*2*tangent/W;y=(H/2-p[1])*2*tangent*aspect/W
    ray=[basis[0][i]*x+basis[1][i]*y+basis[2][i] for i in range(3)]
    if not ray[1]<0:raise ValueError("floor ray points away")
    z=-eye[1]/ray[1];world_x=eye[0]+z*ray[0];world_z=eye[2]+z*ray[2]
    return z,world_x,world_z
def near(color,expected):
    return all(abs(color[i]-expected[i])<=8 for i in range(3))
def verify(data,eye,target,tangent,aspect,actor):
    if not data.startswith(HEADER) or len(data)!=len(HEADER)+W*H*3:raise ValueError("PPM shape")
    if not all(math.isfinite(x) for x in (*eye,*target,tangent,aspect)) or min(tangent,aspect)<=0:raise ValueError("invalid camera")
    basis=camera(eye,target);floor=tuple(tuple(screen(v,eye,basis,tangent,aspect) for v in group) for group in WORLD)
    for poly in (*floor,actor):check_poly(poly)
    pixels=memoryview(data)[len(HEADER):];f=[0,0];body=covered=errors=outside=0;min_gap=math.inf
    for y in range(H):
        for x in range(W):
            p=x+.5,y+.5;c=pixels[3*(y*W+x):3*(y*W+x)+3];a=inset(actor,p)
            if a>=2:
                body+=1;errors+=not near(c,COLORS[2])
            for i,poly in enumerate(floor):
                d=inset(poly,p)
                if near(c,COLORS[i]) and d<-2:outside+=1
                if d<2:continue
                depth,wx,wz=ray_floor(p,eye,basis,tangent,aspect)
                if not (-8<wz<8 and (-8<wx<0 if i==0 else 0<wx<8)):raise ValueError("floor projection/ray disagreement")
                if a<-2:
                    f[i]+=1;errors+=not near(c,COLORS[i])
                elif a>=2:
                    gap=depth-actor_depth(actor,p)
                    if gap<=.005:raise ValueError("actual body not in front of floor")
                    min_gap=min(min_gap,gap);covered+=1;errors+=not near(c,COLORS[2])
            if near(c,COLORS[2]) and a<-2:outside+=1
    if min(f)<100 or body<16 or covered<8 or errors or outside:raise ValueError(f"{f=} {body=} {covered=} {errors=} {outside=}")
    return tuple(f),body,covered,min_gap
def selftest():
    e=(1,18,-39);t=(1,14,-1);tangent=math.tan((0x3555>>1)*math.tau/65536);a=1
    b=camera(e,t)
    actor=((335.813782,384.042755,30.352814/tangent),(304.189697,383.999359,30.359823/tangent),(319.999908,361.664062,30.179970/tangent))
    floor=tuple(tuple(screen(v,e,b,tangent,a) for v in group) for group in WORLD);data=bytearray(W*H*3)
    for y in range(H):
        for x in range(W):
            p=x+.5,y+.5
            for i,poly in enumerate((*floor,actor)):
                if inset(poly,p)>=0:data[3*(y*W+x):3*(y*W+x)+3]=COLORS[i]
    result=verify(HEADER+data,e,t,tangent,a,actor)
    assert result[:3]==((5786,5391),202,191) and 1.17<result[3]<1.18
    bad=bytearray(data);bad[:3]=COLORS[0]
    for wrong,geometry in ((HEADER+bad,actor),(HEADER+bytes(W*H*3),actor),(HEADER+data,tuple((x,y,z*2) for x,y,z in actor))):
        try:verify(wrong,e,t,tangent,a,geometry)
        except ValueError:continue
        raise AssertionError("incorrect floor pixels/depth accepted")
    print("JET2_LIVE_FLOOR_ORACLE_HOST PASS",result)
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--selftest",action="store_true");p.add_argument("--ppm",type=Path);p.add_argument("--eye",type=float,nargs=3);p.add_argument("--target",type=float,nargs=3);p.add_argument("--tangent",type=float);p.add_argument("--aspect",type=float);p.add_argument("--actor",type=float,nargs=9);a=p.parse_args()
    if a.selftest:selftest()
    else:
        if not (a.ppm and a.eye and a.target and a.tangent and a.aspect and a.actor):p.error("PPM, actual eye, target, tangent, aspect and actor xyz screen trace required")
        actor=tuple(tuple(a.actor[i:i+3]) for i in range(0,9,3))
        print("JET2_LIVE_FLOOR_ORACLE PASS",verify(a.ppm.read_bytes(),a.eye,a.target,a.tangent,a.aspect,actor))
