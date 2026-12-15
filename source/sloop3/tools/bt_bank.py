#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Downsample the factory bank, preserving set/zone IDs, loop times and sample pitch."""
import sys, struct, zlib, numpy as np
STEP=[7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
IDX=[-1,-1,-1,-1,2,4,6,8]
def step(p,i,c):
    s=STEP[i]; d=(s>>3)+((s if c&4 else 0))+((s>>1) if c&2 else 0)+((s>>2) if c&1 else 0)
    return max(-32768,min(32767,p-d if c&8 else p+d)),max(0,min(88,i+IDX[c&7]))
def decode(raw,n):
    p=i=0; out=[]
    for k in range(n):
        c=(raw[k//2]>>(4*(k%2)))&15; p,i=step(p,i,c); out.append(p)
    return np.asarray(out,dtype=np.float64)
def encode(x,ls):
    p=i=0; nibbles=[]; seeks=[]; loop=(0,0)
    for k,v in enumerate(np.clip(np.rint(x),-32768,32767).astype(int)):
        if k%1024==0: seeks.append((p&65535)|(i<<16))
        if k==ls: loop=(p,i)
        d=int(v)-p; c=8 if d<0 else 0; d=abs(d); s=STEP[i]
        for b,t in ((4,s),(2,s>>1),(1,s>>2)):
            if d>=t: c|=b;d-=t
        p,i=step(p,i,c);nibbles.append(c)
    if len(nibbles)%2:nibbles.append(0)
    return bytes(nibbles[k]|nibbles[k+1]<<4 for k in range(0,len(nibbles),2)),seeks,loop
def convert(src,dst):
    b=open(src,'rb').read()
    magic,ver,ns,nz,r0,doff,dlen,crc,nseek,r1=struct.unpack_from('<IHHHHIIIII',b)
    assert (magic,ver)==(0x42533353,4)
    data=b[doff:doff+dlen];assert zlib.crc32(data)&0xffffffff==crc
    sets=b[32:32+16*ns]; zo=32+16*ns
    break_zones=set()
    for j in range(ns):
        name,z0,zn,kind=struct.unpack_from('<8sHHB3x',sets,16*j)
        if kind==4: break_zones.update(range(z0,z0+zn))
    zones=[list(struct.unpack_from('<IIIIIhhBBBB',b,zo+28*j)) for j in range(nz)]
    blob=bytearray(); seek=[]; first=[]; cache={}
    for zi,z in enumerate(zones):
        off,n,ls,le,rate,root,pred,idx,lo,hi,looped=z
        key=(off,n,ls,le,rate,looped,zi in break_zones)
        if key not in cache:
            hz=rate*44100/65536
            ratio=0.80*(1. if zi in break_zones else min(1., 12000/hz))
            # Symmetric, windowed low-pass prior to resampling.
            x=decode(data[off:off+(n+1)//2],n)
            newn=max(2,round(n*ratio));newls=min(newn-1,round(ls*ratio));newle=min(newn-1,round(le*ratio))
            if looped: assert newle>newls
            else: newls=newle=newn-1
            if ratio<1:
                k=np.arange(-32,33); h=np.sinc(2*.45*ratio*k)*np.hanning(65); h/=h.sum()
                x=np.convolve(np.pad(x,(32,32),mode='edge'),h,mode='valid')
                x=np.interp(np.arange(newn)/ratio,np.arange(n),x)
            if ratio==1:
                enc=data[off:off+(n+1)//2]
                pp=ii=0;ss=[];lp=(0,0)
                for k in range(n):
                    if k%1024==0:ss.append((pp&65535)|(ii<<16))
                    if k==newls:lp=(pp,ii)
                    pp,ii=step(pp,ii,(enc[k//2]>>(4*(k%2)))&15)
            else:
                enc,ss,lp=encode(x,newls)
            no=len(blob);blob.extend(enc)
            if len(blob)%2:blob.append(0)
            cache[key]=(no,newn,newls,newle,round(rate*ratio),lp,ss)
        no,nn,nls,nle,nrate,lp,ss=cache[key]
        z[:5]=[no,nn,nls,nle,nrate];z[6:8]=lp
        first.append(len(seek));seek.extend(ss)
    body=sets+b''.join(struct.pack('<IIIIIhhBBBB',*z) for z in zones)+b''.join(struct.pack('<I',x) for x in first+seek)
    head=(32+len(body)+255)&~255
    hdr=struct.pack('<IHHHHIIIII',magic,ver,ns,nz,r0,head,len(blob),zlib.crc32(blob)&0xffffffff,len(seek),r1)
    out=hdr+body+b'\xff'*(head-32-len(body))+blob
    open(dst,'wb').write(out)
    print(f'Factory bank: {len(b)} -> {len(out)} bytes; {ns} sets, {nz} zones retained')
if __name__=='__main__':convert(*sys.argv[1:])
