#!/usr/bin/env python3
"""Draw the 32x32, 16-colour program icon: a spark, dithered orange from VGA red and yellow."""
import math, struct, sys
pal=[(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(192,192,192),
     (128,128,128),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
px=[[None]*32 for _ in range(32)]
for y in range(32):
    for x in range(32):
        dx,dy=x-15.5,y-15.5; r=math.hypot(dx,dy); a=math.atan2(dy,dx)
        ray=abs(math.sin(a*5))
        if r<15 and (r<4.2 or ray<0.62*(1-r/24)+0.14):
            px[y][x]=9 if (x+y)%2 else 11
xor=bytearray(); andm=bytearray()
for y in range(31,-1,-1):
    row=bytearray(16); m=bytearray(4)
    for x in range(32):
        c=px[y][x]
        if c is None: m[x//8]|=0x80>>(x%8); c=0
        row[x//2]|= c<<4 if x%2==0 else c
    xor+=row; andm+=m
img=struct.pack('<IiiHHIIiiII',40,32,64,1,4,0,len(xor)+len(andm),0,0,16,0)+b''.join(bytes((b,g,r,0)) for r,g,b in pal)+xor+andm
open(sys.argv[1],'wb').write(struct.pack('<HHHBBBBHHII',0,1,1,32,32,16,0,1,4,len(img),22)+img)
