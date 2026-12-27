"""especiales.py memoria.bin funciones.txt ini fin [hw_conocidos.txt] : direcciones del código que tocan registros de la PS2"""
import struct,sys
m=open(sys.argv[1],'rb').read(); ini={int(l.split()[0],16) for l in open(sys.argv[2])}; r=set()
if len(sys.argv)>5: r|={int(x,16) for x in open(sys.argv[5]).read().split()}
for a,b in((0x112380,0x12F578),(int(sys.argv[3],16),int(sys.argv[4],16))):
    reg={}
    for p in range(a,b,4):
        w=struct.unpack_from('<I',m,p)[0]; o=w>>26; s=w>>21&31; t=w>>16&31; i=w&0xffff; si=(i&0x7fff)-(i&0x8000)
        if p in ini: reg={}
        if o==15: reg[t]=i<<16
        elif o in(13,9) and s in reg: reg[t]=(reg[s]|i) if o==13 else reg[s]+si
        elif (o>=32 or o in(26,27,30,31)) and s in reg and 0x10000000<=reg[s]+si<0x13000000: r.add(p)
        if o in(0,28) and w>>11&31 in reg: reg.pop(w>>11&31)
        elif t in reg and (o in(8,10,11,12,14,24,25,26,27,30) or 32<=o<=39 or o==55 or (o in(9,13) and s not in reg) or (o in(16,17,18) and s<4)): reg.pop(t,None)      # solo lo que de verdad escribe t
# registros que en toda la función solo reciben 0x1000 (lui puede venir después, en un salto hacia atrás)
L=sorted(ini)
for k,p0 in enumerate(L):
    p1=min(L[k+1] if k+1<len(L) else p0+4096,p0+0x8000); q={}
    if not(0x112380<=p0<0x12F578 or int(sys.argv[3],16)<=p0<int(sys.argv[4],16)): continue
    I=[(p,struct.unpack_from('<I',m,p)[0]) for p in range(p0,p1,4)]
    for p,w in I:
        o=w>>26; t=w>>16&31; d=w>>11&31
        if o==15: q.setdefault(t,set()).add(w&0xffff)
        elif o in(0,28): q.setdefault(d,set()).add(-1)
        elif o in(8,9,10,11,12,13,14,24,25,26,27,30,55) or 32<=o<=39 or (o in(16,17,18) and (w>>21&31)<4): q.setdefault(t,set()).add(-1)
    q={a:next(iter(b))<<16 for a,b in q.items() if len(b)==1 and 0x1000<=next(iter(b))<0x1300}
    for p,w in I:
        o=w>>26; s=w>>21&31; i=w&0xffff; si=(i&0x7fff)-(i&0x8000)
        if (o>=32 or o in(26,27,30,31)) and s in q and 0x10000000<=q[s]+si<0x13000000: r.add(p)
# esperas de DMA con la base puesta por quien llama: lw r, REG(b) y enseguida andi r, r, 0x100
for a_,b_ in((0x112380,0x12F578),(int(sys.argv[3],16),int(sys.argv[4],16))):
    for p in range(a_,b_-16,4):
        w=struct.unpack_from('<I',m,p)[0]
        if w>>26!=35 or w&0xffff not in(0x8000,0x9000,0xa000,0xb000,0xb400,0xc000,0xc400,0xd000,0xd400): continue
        t=w>>16&31
        if any(x>>26==12 and x&0xffff==0x100 and x>>21&31==t for x in struct.unpack_from('<3I',m,p+4)): r.add(p)
print('\n'.join('%x'%x for x in sorted(r)))
