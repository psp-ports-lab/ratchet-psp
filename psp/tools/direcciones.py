#!/usr/bin/env python3
"""Mapa de direcciones de Veldin a otro nivel: cada nivel trae el mismo motor, pero en otro sitio.
  direcciones.py functions.tsv ram0.bin ramN.bin N salida.json
Código: la tabla de funciones de la decomp. Datos: se comparan los operandos (lui + inmediato, y gp + inmediato) de cada función compartida."""
import sys,json,struct
from collections import Counter,defaultdict
import numpy as np
def tabla(ruta,n):
    r=[]
    for l in open(ruta,encoding='utf-8'):
        if l[0]=='#': continue
        c=l.rstrip('\n').split('\t'); p=dict((int(x.split(':')[0]),int(x.split(':')[1],16)) for x in c[5].split(','))
        r.append((c[0],int(c[2]),p))
    return r
def refs(m,a,n):
    """direcciones que arma cada instrucción de una función: {posición: dirección}"""
    alto={}; o={}
    for k in range(n):
        w=int(m[a//4+k]); op=w>>26; s=w>>21&31; t=w>>16&31; im=(w&0x7fff)-(w&0x8000)
        if op==15: alto[t]=(w&0xffff)<<16; continue
        if op in(9,13,32,33,34,35,36,37,38,39,40,41,42,43,46,49,55,57,63,30,31,54,62):
            if s==28 and op!=13: o[k]=('g',0x166d00+im)
            elif s in alto: o[k]=('l',(alto[s]|(w&0xffff)) if op==13 else alto[s]+im)
        if op in(9,13,32,33,34,35,36,37,38,39,55) and t in alto and t!=s: alto.pop(t)
        elif op in(9,13) and t==s and t in alto: alto.pop(t)
        elif op==0 and (w>>11&31) in alto: 
            d=w>>11&31
            if w&63 in(33,45) and (s==d or t==d): pass      # lui + índice: el alto sigue sirviendo
            else: alto.pop(d)
    return o
def mapa(ruta,r0,rn,n):
    a=np.fromfile(r0,'<u4'); b=np.fromfile(rn,'<u4'); fun={}; vot=defaultdict(Counter); sin=[]
    for nom,tam,p in tabla(ruta,n):
        if 0 not in p: continue
        if n not in p: sin.append((p[0],tam)); continue
        fun[p[0]]=(p[n],tam); x=refs(a,p[0],tam//4); y=refs(b,p[n],tam//4)
        for k,v in x.items():
            if k in y: vot[v[1]][y[k][1]]+=1
    dat={}; dud={}
    for v,c in vot.items():
        q=c.most_common(2); dat[v]=q[0][0]
        if len(q)>1 and q[1][1]*3>q[0][1]: dud[v]=q
    return fun,dat,dud,sin
class Mapa:
    def __init__(s,ruta,r0,rn,n):
        s.fun,s.dat,s.dud,s.sin=mapa(ruta,r0,rn,n); s.ini=sorted(s.fun); s.kd=sorted(s.dat); s.kfin=0x2f2298
    def codigo(s,a):
        import bisect; i=bisect.bisect_right(s.ini,a)-1
        if i>=0 and a<s.ini[i]+s.fun[s.ini[i]][1]: return s.fun[s.ini[i]][0]+a-s.ini[i]
    def dato(s,a):
        """exacto, o por el desplazamiento de los vecinos si los dos coinciden"""
        import bisect
        if a in s.dat: return s.dat[a],'exacto'
        i=bisect.bisect_right(s.kd,a); 
        if 0<i<len(s.kd):
            u,v=s.kd[i-1],s.kd[i]; du,dv=s.dat[u]-u,s.dat[v]-v
            if du==dv: return a+du,'vecinos'
            return a+du,'anterior'
        return a,'fuera'
    def __call__(s,a):
        if a<0x15ed80 and a not in s.dat: return a,'fijo'
        c=s.codigo(a)
        return (c,'codigo') if c is not None else s.dato(a)
if __name__=='__main__':
    m=Mapa(sys.argv[1],sys.argv[2],sys.argv[3],int(sys.argv[4])); json.dump({'fun':m.fun,'dat':m.dat},open(sys.argv[5],'w'))
    print('funciones',len(m.fun),'sin pareja',len(m.sin),'(%d KB)'%(sum(t for _,t in m.sin)//1024),'datos',len(m.dat),'dudosos',len(m.dud))
