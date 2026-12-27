#!/usr/bin/env python3
"""reubica.py functions.tsv ram0.bin funciones0.txt ramN.bin N carpeta : copia psp/ y las herramientas con las direcciones del nivel N.
Las direcciones escritas a mano son las de Veldin; se cambian solas las que tienen pareja segura. Lo dudoso se imprime."""
import sys,os,re,shutil
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from direcciones import Mapa,tabla
tsv,r0,f0,rn,n,sal=sys.argv[1:7]; n=int(n); m=Mapa(tsv,r0,rn,n); T=tabla(tsv,n); aqui=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
F=[int(l.split()[0],16) for l in open(f0)]; pos=[(p[n],t) for _,t,p in T if n in p]; ini,fin=min(a for a,_ in pos),max(a+t for a,t in pos)
S={a for a in F if a<0x15ed80}|{a for a,_ in pos}
for a in F:
    c=m.codigo(a) if a>=0x1ead80 else None
    if c: S.add(c)
from funciones import completa
S=completa(rn,S,pos,ini&~0xff,fin)
os.makedirs(sal,exist_ok=True); open(sal+'/funciones.txt','w').write(''.join('%08x\n'%a for a in sorted(S)))
ESP={0x1ead80:ini&~0xff,0x2f2298:fin}
raras={}
def cambia(t,arch):
    def g(q):
        a=int(q.group(2),16)
        if not 0x15ed80<=a<0x300000: return q.group(0)
        if a in ESP: b=ESP[a]
        else:
            b,como=m(a)
            if como in('anterior','fuera') or a in m.dud: raras.setdefault((a,b,como),set()).add(arch)
        return q.group(1)+('%0*x'%(len(q.group(2)),b))
    return re.sub(r'\b(0x|sust_)((?:00)?[12][0-9a-fA-F]{5})(?=[uU]?\b)',g,t)
for d in('junto','logica','dibujo','sonido','tools'):
    for raiz,_,fs in os.walk(os.path.join(aqui,d)):
        if '__pycache__' in raiz: continue
        o=os.path.join(sal,os.path.relpath(raiz,aqui)); os.makedirs(o,exist_ok=True)
        for f in fs:
            a=os.path.join(raiz,f)
            if not f.startswith('nivel_') and ((d in('junto','logica','dibujo') and f.endswith(('.c','.h','.S'))) or f in('traduce.py','parches.py')) :
                x=open(a,encoding='utf-8',newline='').read(); open(os.path.join(o,f),'w',encoding='utf-8',newline='').write(cambia(x,f))
            else: shutil.copy2(a,o)
print('funciones',len(S),'codigo %x-%x'%(ini,fin)); 
for (a,b,c),f in sorted(raras.items()): print('  revisar %x > %x %s %s'%(a,b,c,' '.join(sorted(f))))
