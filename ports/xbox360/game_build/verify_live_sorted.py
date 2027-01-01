#!/usr/bin/env python3
"""Oracolo host indipendente del sort traslucido, con raggi ai piani world Z."""
import argparse,math,struct
from pathlib import Path
from verify_live_floor import W,H,HEADER,camera,screen,inset,check_poly,dot,sub
TRANSLATIONS=((6,12,-2),(6,12,4))
LOCAL=((-3,-2.5,0),(-3,2.5,0),(3,2.5,0),(3,-2.5,0))
RADIUS=4
ALPHA=8*17
NEAR=(0,0,ALPHA);FAR=(ALPHA,0,0);BOTH=(round(ALPHA*(255-ALPHA)/255),0,ALPHA)
def project(eye,target,tangent,aspect):
    basis=camera(eye,target)
    polys=tuple(tuple(screen(tuple(a+b for a,b in zip(v,t)),eye,basis,tangent,aspect) for v in LOCAL) for t in TRANSLATIONS)
    for p in polys:check_poly(p)
    z=[dot(sub(t,eye),basis[2]) for t in TRANSLATIONS]
    if not z[1]>z[0]>0:raise ValueError("incorrect positive camera-space sort depth")
    keys=tuple(struct.unpack("<I",struct.pack("<f",d+RADIUS))[0]|0x80000000 for d in z)
    if not keys[1]>keys[0]:raise ValueError("original sorted radix key")
    return basis,polys,keys
def ray_panel(p,eye,basis,tangent,aspect,i):
    x=(p[0]-W/2)*2*tangent/W;y=(H/2-p[1])*2*tangent*aspect/W
    ray=[basis[0][j]*x+basis[1][j]*y+basis[2][j] for j in range(3)]
    if not ray[2]>0:raise ValueError("panel ray away")
    camera_z=(TRANSLATIONS[i][2]-eye[2])/ray[2]
    world_x=eye[0]+camera_z*ray[0];world_y=eye[1]+camera_z*ray[1]
    if not (camera_z>0 and 3<world_x<9 and 9.5<world_y<14.5):raise ValueError("projection/ray disagree")
    return camera_z
def near(rgb,want):return all(abs(rgb[i]-want[i])<=2 for i in range(3))
def verify(data,eye,target,tangent,aspect):
    if not data.startswith(HEADER) or len(data)!=len(HEADER)+W*H*3:raise ValueError("invalid RGB P6")
    if min(tangent,aspect)<=0 or not all(math.isfinite(x) for x in (*eye,*target,tangent,aspect)):raise ValueError("invalid camera")
    basis,q,keys=project(eye,target,tangent,aspect);pixels=memoryview(data)[len(HEADER):]
    n=f=o=errors=outside=0;gap=math.inf
    for y in range(H):
        for x in range(W):
            p=x+.5,y+.5;c=pixels[3*(y*W+x):3*(y*W+x)+3];a,b=(inset(poly,p) for poly in q)
            if a>=2 and b>=2:
                diff=ray_panel(p,eye,basis,tangent,aspect,1)-ray_panel(p,eye,basis,tangent,aspect,0)
                if diff<=.005:raise ValueError("wrong physical panel depth")
                gap=min(gap,diff);o+=1;errors+=not near(c,BOTH)
            elif a>=2 and b<-2:n+=1;errors+=not near(c,NEAR)
            elif b>=2 and a<-2:f+=1;errors+=not near(c,FAR)
            outside+=int((near(c,NEAR) and a<-2) or (near(c,FAR) and b<-2) or (near(c,BOTH) and min(a,b)<-2))
    if min(n,f)<64 or o<128 or errors or outside:raise ValueError(f"{n=} {f=} {o=} {errors=} {outside=}")
    return n,f,o,gap,keys
def selftest():
    e=(1,18,-34.101394653);t=(1,14,3.898605824);tan=.765703499;a=1 # actual B58 stock camera
    _,poly,_=project(e,t,tan,a);good=bytearray(W*H*3);wrong=bytearray(good)
    for y in range(H):
        for x in range(W):
            p=x+.5,y+.5;n=inset(poly[0],p)>=0;f=inset(poly[1],p)>=0
            c=BOTH if n and f else NEAR if n else FAR if f else (0,0,0)
            good[3*(y*W+x):3*(y*W+x)+3]=bytes(c);wrong[3*(y*W+x):3*(y*W+x)+3]=bytes((ALPHA,0,BOTH[0]) if n and f else c)
    result=verify(HEADER+good,e,t,tan,a)
    assert result[:3]==(1497,244,2383) and 6.03<result[3]<6.05 and result[4][1]>result[4][0]
    stray=bytearray(good);stray[:3]=bytes(NEAR)
    for bad in (wrong,stray,bytes(W*H*3)):
        try:verify(HEADER+bad,e,t,tan,a)
        except ValueError:continue
        raise AssertionError("incorrect sort/color accepted")
    print("JET2_LIVE_SORTED_ORACLE_HOST PASS",result)
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--selftest",action="store_true");p.add_argument("--ppm",type=Path);p.add_argument("--eye",type=float,nargs=3);p.add_argument("--target",type=float,nargs=3);p.add_argument("--tangent",type=float);p.add_argument("--aspect",type=float);a=p.parse_args()
    if a.selftest:selftest()
    else:
        if not (a.ppm and a.eye and a.target and a.tangent and a.aspect):p.error("actual PPM/camera required")
        print("JET2_LIVE_SORTED_ORACLE PASS",verify(a.ppm.read_bytes(),a.eye,a.target,a.tangent,a.aspect))
