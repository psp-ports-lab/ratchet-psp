"""Completa la lista de comienzos de función: destinos de llamadas y punteros (en los datos o armados en el código) que la tabla de la decomp no trae."""
import bisect
import numpy as np
def completa(ram,S,pos,ini,fin):
    b=np.fromfile(ram,'<u4'); W=lambda a:int(b[a//4]); S=set(S); pos=sorted(pos); nuevas=list(pos); D={W(a) for a in range(0x12f580,ini,4)}
    def tras_retorno(v):
        k=v-4
        while W(k)==0 and k>v-32: k-=4
        return any(W(x)==0x03e00008 for x in(k,k-4))
    P={v for v in D if ini<=v<fin and v%4==0 and v not in S and tras_retorno(v)}
    while nuevas:
        ag=set(P); P=set()
        for a,t in nuevas:
            alto={}
            for p in range(a,a+t,4):
                w=W(p); o=w>>26; s=w>>21&31; r=w>>16&31; im=(w&0x7fff)-(w&0x8000)
                if o==3:
                    v=(w&0x3ffffff)<<2
                    if ini<=v<fin and v not in S: ag.add(v)
                elif o==15: alto[r]=(w&0xffff)<<16
                elif o==9 and s in alto:
                    v=alto[s]+im
                    if ini<=v<fin and v%4==0 and v not in S and tras_retorno(v): ag.add(v)
        S|=ag; K=sorted(S); nuevas=[(a,min(K[bisect.bisect_right(K,a)] if bisect.bisect_right(K,a)<len(K) else fin,a+0x4000)-a) for a in ag]
    return S
