#!/usr/bin/env python3
"""Traduce código de la PS2 (EE) a ensamblador de PSP, instrucción por instrucción y con los mismos registros.

  traduce.py memoria.bin visto.npy funciones.txt vum.bin salida.s [parches.s]

La memoria de la PS2 vive en una dirección fija B de la PSP. Los registros guardan direcciones de PS2 y `gp` vale B, así
que cada acceso suma gp. `sp` y `ra` guardan direcciones de la PSP. Los 32 bits bajos de cada registro van en el
registro de la PSP; los 96 altos ("sombra") en memoria, delante de B, y solo cuando alguien los lee. Los registros vf van
en la VFPU. Lo que no tiene traducción directa pasa por `lento`, que interpreta esa instrucción suelta en C."""
import sys, struct, re
from collections import defaultdict, Counter
import numpy as np

mem = open(sys.argv[1], 'rb').read(); visto = np.load(sys.argv[2]).astype(np.int64)
B = 0x08C00000; GP = 0x166D00; SPR = 0x02000000
RET = {0x0011b4c8, 0x0012dfb0, 0x00119008, 0x0011b6b8, 0x00118d80}      # se sustituyen en C (sust_XXXXXXXX)
import os
if os.environ.get('MUERTE'): RET |= {0x211908, 0x299b68, 0x1fd1d8, 0x1f9618, 0x1fc6f0, 0x1fde48, 0x2a1e38, 0x24e908, 0x257f4c, 0x29a7d0, 0x29a8d0, 0x29a868, 0x28ffb0, 0x29ba20}      # muerte del héroe: el programa conjunto vuelve a empezar
if os.environ.get('MENU'): RET = RET - {0x2a1e38, 0x29ba20} | {0x1f8938, 0x29c070, 0x250e88, 0x250fc0, 0x250b08, 0x250e00, 0x250e28, 0x250e58, 0x2a1c68, 0x2a1b58, 0x2a1ae8, 0x122598, 0x1224b0, 0x29a940, 0x1fc508, 0x1f9bb8, 0x250f40, 0x2a21a8, 0x2a2258, 0x290030, 0x290188, 0x266de8, 0x295010, 0x295090, 0x1236f0, 0x123f30, 0x124068, 0x1241f0, 0x1239d8, 0x1238b0, 0x123a10, 0x123ac8, 0x123c30, 0x123d48, 0x124340, 0x124528, 0x124410, 0x121a80, 0x12d818}      # menús originales
# Se traducen, pero el juego no las llama directo: lo hace el programa al terminar el paso (abren una escena y leen el disco).
ENV = {0x299b68, 0x29add8, 0x29c070, 0x28ffb0, 0x290030} | {int(x, 16) for x in os.environ.get('MAS_ENV', '').split()} if os.environ.get('MENU') else set()
RET = RET - ENV
RET |= {int(x, 16) for x in os.environ.get('MAS_RET', '').split()}      # dibujos propios de un nivel que se hacen en C
CIELO = [int(x, 16) for x in os.environ.get('CIELO', '').split()]; RET |= set(CIELO[1:])      # el cielo del planeta: su función se traduce y lo que dibuja se hace en C (junto/cielo.h)
TXT = [(0x112380, 0x12F578), (0x1ead80, 0x2F2298)]
def en_txt(a): return any(x <= a < y for x, y in TXT)
W = lambda a: struct.unpack_from('<I', mem, a)[0]
R = ['$%d' % i for i in range(32)]
SALVA = {16, 17, 18, 19, 20, 21, 22, 23, 30}; SALVAM = sum(1 << r for r in SALVA)

# ---- memoria delante de B ----
SOM, VFM, TMP, QACC, ANIM = -0x3000, -0x2E00, -0x2C00, -0x2BC0, -0x2904   # sombra de r, vf en memoria, temporales
som0 = lambda r, k=0: '%d($28)' % (SOM + 16 * r + k)
ALIAS = {}; som = lambda r, k=0: som0(ALIAS.get(r, r), k)     # $1 prestado a otro registro: su sombra sigue siendo la de $1
class Lento(Exception): pass

# ---- funciones ----
import bisect
inicios = sorted({int(l.split()[0], 16) for l in open(sys.argv[3])})
# La lista trae comienzos falsos: la instrucción pegada a un `jr $31` no puede empezar una función. Si se corta ahí, la función pierde lo último que hace
# (devolver la pila o poner el resultado). Solo vale si aparta pila, porque entonces es una función cuyo comienzo quedó tras un salto suelto.
_w = lambda a: int.from_bytes(mem[a:a + 4], 'little')
_f = [a for a in inicios if _w(a - 4) == 0x03e00008 and not (_w(a) >> 16 == 0x27bd and _w(a) & 0x8000)]
print('comienzos falsos', len(_f)); inicios = [a for a in inicios if a not in set(_f)]
# y las que solo se conocen por un puntero en los datos: empiezan apartando pila justo después del final de otra
_b = np.frombuffer(mem, '<u4')
_c = set(_b[(_b >= TXT[1][0]) & (_b < TXT[1][1]) & (_b & 3 == 0)].tolist())
_d = set()
for _k in range(TXT[1][0], TXT[1][1], 4):      # o por una dirección armada con lui + addiu
    _w = int(_b[_k // 4])
    if _w >> 26 != 15: continue
    for _y in range(_k + 4, min(_k + 160, TXT[1][1]), 4):
        _q = int(_b[_y // 4])
        if _q >> 26 == 9 and _q >> 21 & 31 == _w >> 16 & 31:
            _v = ((_w & 0xffff) << 16) + ((_q & 0x7fff) - (_q & 0x8000))
            if TXT[1][0] <= _v < TXT[1][1] and _v & 3 == 0: _c.add(_v); _d.add(_v)
        if (_q >> 26 in (8, 9, 12, 13, 14, 15, 35, 32, 36, 33, 37) and _q >> 16 & 31 or _q >> 26 == 0 and _q >> 11 & 31) == _w >> 16 & 31: break
for _v in _c - set(inicios):
    _x = int(_b[_v // 4])
    if (_x >> 16 == 0x27bd and _x & 0x8000 or _v in _d and _x) and any(W(_v - k) == 0x03e00008 or W(_v - k) >> 16 == 0x1000 or W(_v - k) >> 26 == 2 for k in range(8, 44, 4)): bisect.insort(inicios, _v); print('función por puntero %x' % _v)
CORTES = (0x12f578, 0x2f2298)      # aquí acaba el código de las bibliotecas y el del nivel; lo que sigue son datos
def fin(i): x = inicios[i + 1] if i + 1 < len(inicios) else inicios[i] + 0x4000; return min([x] + [c for c in CORTES if inicios[i] < c])
import bisect
def func_de(a): return inicios[bisect.bisect_right(inicios, a) - 1]
ejec = {func_de(int(a) * 4) for a in np.nonzero(visto)[0]}

# rutinas a mano que guardan `ra` en otro registro y vuelven con él
VUELVE = {0x1fe938, 0x1fff80, 0x1fff90, 0x2003b4, 0x2003bc, 0x2580a4, 0x258244}
class I:   # una instrucción
    __slots__ = 'a w o s t d h f im ret'.split()
    def __init__(x, a):
        w = W(a); x.a, x.w, x.o, x.s, x.t, x.d, x.h, x.f = a, w, w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w >> 6 & 31, w & 63; x.im = (w & 0x7fff) - (w & 0x8000); x.ret = 31
        if a in VUELVE: x.ret = x.s; x.s = 31
def salto(i):   # (tipo, destino) tipo: 'b' condicional, 'bl' likely, 'j', 'jal', 'jr', 'jalr'
    if i.o == 1 and i.t in (0, 1, 2, 3, 16, 17): return ('b' if i.t in (0, 1) else 'bl' if i.t < 4 else 'bal'), i.a + 4 + i.im * 4
    if i.o in (4, 5, 6, 7): return ('j' if i.o == 4 and i.s == i.t else 'b'), i.a + 4 + i.im * 4
    if i.o in (20, 21, 22, 23): return 'bl', i.a + 4 + i.im * 4
    if i.o in (17, 18) and i.s == 8: return ('b' if i.t < 2 else 'bl'), i.a + 4 + i.im * 4
    if i.o in (2, 3): return ('j' if i.o == 2 else 'jal'), (i.w & 0x3ffffff) << 2
    if i.o == 0 and i.f in (8, 9): return ('jr' if i.f == 8 else 'jalr'), None
    return None

datos = np.frombuffer(mem[0x12F580:0x1ead80], '<u4')
apunta = {int(x) for x in datos if en_txt(int(x)) and x % 4 == 0}

# cierre: funciones ejecutadas y todo lo que llaman
# (también las que el código usa como puntero: su dirección se arma con lui + addiu)
SIGUE = []; conj, pila, son = set(), list(ejec), set(inicios)
if os.environ.get('MUERTE'): pila += [x for x in (0x29b770, 0x2618d8, 0x2677b8, 0x28f458, 0x2e0888, 0x2a8a20, 0x2d2e60, 0x2e3128, 0x2e3fa0, 0x2d8898, 0x2dacc0,
    0x2c39d0, 0x2aedd0, 0x2b08a0, 0x2d93e8, 0x2ec210, 0x2ec6c8, 0x2ecfb0, 0x2ed088, 0x2edb70, 0x2edc60) if x in son] + [W(a) for a in range(0x1b2200, 0x1b2344, 4) if W(a) in set(inicios)]      # guante, bomba, pedazos, cámaras y todas las partículas      # solo actúa a veces (nave del héroe). Las demás apuntadas desde los datos no entran en la memoria: se saltan
if os.environ.get('MENU'): pila += [0x277030, 0x277a88, 0x2781d8, 0x2777c0, 0x202e48, 0x2018e0, 0x24c308, 0x24b638, 0x23b8e0, 0x204dc8, 0x1f9f58, 0x1fcc50, 0x2a1540, 0x29d988, 0x29ba20, 0x29bed8, 0x29a300, 0x1f9da0, 0x291868, 0x2901a8, 0x29c2e8, 0x245f90, 0x241350, 0x28fb78, 0x29afb8, 0x1f92e8, 0x1edc00, 0x1ee3c0, 0x1fa3d0, 0x1fa178] + sorted(ENV)
pila += CIELO[:1]
if os.environ.get('TODO'): pila += [x for x in apunta if x in son]      # niveles sin recorrer: todo lo que los datos señalan (objetos, enemigos, estados)
while pila:
    f = pila.pop()
    if f in conj or not en_txt(f) or f in RET or f in (0x268b38, 0x28d030): continue      # estas dos usan bal y nunca se han visto en marcha
    conj.add(f); alto_de = {}
    for a in range(f, fin(bisect.bisect_left(inicios, f)), 4):
        i = I(a); s = salto(i)
        if s and s[1] and en_txt(s[1]) and (s[0] in ('jal', 'j') or func_de(s[1]) != f): pila.append(func_de(s[1]))
        if i.o == 15: alto_de[i.t] = (i.w & 0xffff) << 16
        elif i.o == 9 and i.s in alto_de and alto_de[i.s] + i.im in son: pila.append(alto_de[i.s] + i.im)
    # si no termina en un salto fijo, sigue de largo en la que viene
    e = fin(bisect.bisect_left(inicios, f)); u = e - 4
    while u > f and W(u) == 0: u -= 4
    if not any(x >= f and ((W(x) & 0xfc1fffff) == 8 or W(x) >> 26 == 2 or W(x) >> 16 == 0x1000) for x in (u, u - 4)) and e in son: pila.append(e); SIGUE.append(f)
print('siguen de largo', len(SIGUE), ' '.join('%x' % x for x in SIGUE[:40]))
conj = sorted(conj); cs = set(conj)
ins = {}
for f in conj:
    for a in range(f, fin(bisect.bisect_left(inicios, f)), 4): ins[a] = I(a)

# ---- efecto de cada instrucción sobre los registros enteros ----
# lee32, leeS (sombra), escribe32, tipo del resultado: 'S' (32 con signo), 'W' (sombra válida), ('=', r...) W si alguno de r lo es
LOADS = {32, 33, 34, 35, 36, 37, 38}; STORES = {40, 41, 42, 43, 46}
def efecto(i):
    o, s, t, d, f = i.o, i.s, i.t, i.d, i.f; N = ((), (), (), 'S')
    if o == 0:
        if f in (0, 2, 3): return (t,), (), (d,), 'S'
        if f in (4, 6, 7): return (s, t), (), (d,), 'S'
        if f in (8,): return (s,), (), (), 'S'
        if f == 9: return (s,), (), (31,), 'S'
        if f in (10, 11): return (s, t, d), (s, t, d), (d,), ('=', s, d)
        if f in (16, 18): return (), (), (d,), 'S'
        if f in (17, 19): return (s,), (), (), 'S'
        if f in (20, 22, 23): return (s, t), (t,), (d,), 'W'
        if f in (24, 25): return (s, t), (), (d,), 'S'
        if f in (26, 27): return (s, t), (), (), 'S'
        if f in (32, 33, 34, 35): return (s, t), (), (d,), 'S'
        if f in (36, 37, 38, 39, 44, 45, 46, 47): return (s, t), ('p', s, t), (d,), (('=', s, t) if f < 40 or 0 in (s, t) else 'A')
        if f in (42, 43): return (s, t), (s, t), (d,), 'S'
        if f in (40,): return (), (), (d,), 'S'
        if f in (41,): return (s,), (), (), 'S'
        if f in (56, 58, 59, 62): return (t,), (('p', t) if f == 56 else (t,)), (d,), 'W'
        if f == 60: return (t,), (), (d,), 'W'
        if f == 63: return (), (t,), (d,), 'S'
        return N
    if o == 1: return (s,), ((s,) if i.t < 4 or i.t in (16, 17) else ()), ((31,) if i.t in (16, 17) else ()), 'S'
    if o == 2: return N
    if o == 3: return (), (), (31,), 'S'
    if o in (4, 5, 20, 21): return (s, t), (s, t), (), 'S'
    if o in (6, 7, 22, 23): return (s,), (s,), (), 'S'
    if o in (8, 9): return (s,), (), (t,), 'S'
    if o in (10, 11): return (s,), (s,), (t,), 'S'
    if o == 12: return (s,), (), (t,), 'S'
    if o in (13, 14): return (s,), ('p', s), (t,), ('=', s)
    if o in (24, 25): return (s,), ('p', s), (t,), ('=', s)
    if o == 15: return (), (), (t,), 'S'
    if o == 16: return (), (), ((t,) if s == 0 else ()), 'S'
    if o == 17: return ((t,), (), (), 'S') if s in (4, 6) else ((), (), (t,), 'S') if s in (0, 2) else N
    if o == 18:
        if s == 1: return (), (), (t,), 'W'
        if s == 5: return (t,), (t,), (), 'S'
        if s == 2: return (), (), (t,), 'S'
        if s == 6: return (t,), (), (), 'S'
        return N
    if o == 28:
        if f in (0,): return (s, t), (), (d,), 'S'
        if f in (16, 18): return (), (), (d,), 'W'
        if f in (17, 19): return (s,), (s,), (), 'S'
        if f == 24: return (s, t), (), (d,), 'S'
        if f == 26: return (s, t), (), (), 'S'
        return (s, t), (s, t), (d,), 'W'
    if o in (32, 33, 35, 36, 37): return (s,), (), (t,), 'S'
    if o in (34, 38): return (s, t), (), (t,), 'S'
    if o == 39: return (s,), (), (t,), 'W'
    if o == 55: return (s,), (), (t,), 'W'
    if o in (26, 27): return (s, t), (t,), (t,), 'W'
    if o == 30: return (s,), (), (t,), 'W'
    if o in (40, 41, 43, 42, 46): return (s, t), (), (), 'S'
    if o == 63: return (s, t), (t,), (), 'S'
    if o in (44, 45): return (s, t), (t,), (), 'S'
    if o == 31: return (s, t), (t,), (), 'S'
    if o in (49, 57, 54, 62, 47, 51): return (s,), (), (), 'S'
    raise SystemExit('efecto %08x %08x' % (i.a, i.w))

# ---- huecos de la pila donde una función guarda registros del que llama ----
guarda = {}      # a -> registro
for f in conj:
    esc, hueco = set(), {}
    for a in range(f, fin(bisect.bisect_left(inicios, f)), 4):
        i = ins[a]
        if i.o in (31, 63) and i.s == 29 and i.t in SALVA | {31} and i.t not in esc and i.im not in hueco: guarda[a] = i.t; hueco[i.im] = (i.t, i.o); continue
        if i.o in (30, 55) and i.s == 29 and i.im in hueco and hueco[i.im][0] == i.t: guarda[a] = i.t
        esc |= set(efecto(i)[2])

# ---- bloques ----
lideres = set(conj); func = {}
for f in conj:
    for a in range(f, fin(bisect.bisect_left(inicios, f)), 4): func[a] = f
for a, i in ins.items():
    s = salto(i)
    if s:
        lideres.add(a + 8)
        if s[1] in ins: lideres.add(s[1])
lideres |= {x for x in apunta if x in ins}
lideres = {x for x in lideres if x in ins}
if len(sys.argv) > 6:      # un tramo a mano que pasa por encima de un comienzo de bloque tiene que terminar en otro comienzo
    for x, y in re.findall(r'^#@ (\w+) (\w+)', open(sys.argv[6], encoding='utf8').read(), re.M):
        x, y = int(x, 16), int(y, 16)
        if y in ins and any(x < z < y for z in lideres): lideres.add(y)
orden = sorted(lideres); sig = {}
bloques = {}
for a in orden:
    l = [a]; b = a
    while True:
        if salto(ins[b]):
            if b + 4 in ins: l.append(b + 4)
            break
        b += 4
        if b not in ins or b in lideres: break
        l.append(b)
    bloques[a] = l
tablas = defaultdict(list)
for x in apunta:
    if x in ins and x not in cs: tablas[func[x]].append(x)

def info(b):   # (lista normal, salto, hueco, siguiente)
    l = bloques[b]
    if salto(ins[l[-1]]) and l[-1] + 4 not in ins and W(l[-1] + 4): print('SIN HUECO %x' % l[-1])
    if len(l) >= 2 and salto(ins[l[-2]]): return l[:-2], ins[l[-2]], ins[l[-1]], l[-1] + 4
    if salto(ins[l[-1]]): return l[:-1], ins[l[-1]], None, l[-1] + 4
    return l, None, None, l[-1] + 4
INF = {b: info(b) for b in bloques}

# tipos hacia adelante
def tras(i, m):
    if i.a in guarda: return m
    _, _, e, tp = efecto(i)
    for r in e:
        if r == 0: continue
        v = tp in ('W', 'A') if isinstance(tp, str) else any(m >> x & 1 for x in tp[1:] if x)
        if tp == 'A': v = (m >> i.s | m >> i.t) & 1 or i.f in (46, 47)
        m = m | 1 << r if v else m & ~(1 << r)
    return m
ent = {b: 0 for b in bloques}; sale = defaultdict(int); llamadores = defaultdict(set); vistoB = set()
trabajo = list(conj)
def une(b, m):
    if b in ent and (b not in vistoB or m & ~ent[b]): ent[b] |= m; vistoB.add(b); trabajo.append(b)
for b in list(tablas): pass
while trabajo:
    b = trabajo.pop(); vistoB.add(b); l, s, h, nx = INF[b]; m = ent[b]
    for a in l: m = tras(ins[a], m)
    if not s: une(nx, m); continue
    k, dst = salto(s); mh = tras(h, m) if h else m
    if k in ('b', 'bal'): une(dst, mh); une(nx, mh)
    elif k == 'bl': une(dst, mh); une(nx, m)
    elif k == 'j': une(dst, mh)
    elif k in ('jal', 'jalr'):
        if k == 'jal' and dst in ent: une(dst, mh & ~SALVAM); llamadores[func.get(dst)].add(b); x = sale[func[dst]]
        else: x = 0
        une(nx, mh & SALVAM | x & ~SALVAM)
    if (k == 'jr' and s.s == 31) or (k == 'j' and dst in func and func[dst] != func[b]):
        f = func[b]; x = sale[f] | (mh & ~SALVAM if k == 'jr' else sale[func[dst]])
        if k == 'j': llamadores[func[dst]].add(b)
        if x & ~sale[f]: sale[f] |= x; trabajo += [c for c in llamadores[f]]
    elif k == 'jr':
        for x in tablas[func[b]]: une(x, mh)

# sombra necesaria, hacia atrás
def antes(i, n, m):   # n: necesaria después; m: tipos antes
    if i.a in guarda: return n
    _, le, e, tp = efecto(i); q = any(n >> r & 1 for r in e if r)
    for r in e: n &= ~(1 << r)
    p = le and le[0] == 'p'
    if not p or q:
        for r in (le[1:] if p else le):
            if r and (q or not e or i.f in (42, 43) and i.o == 0 or i.o in (10, 11, 17, 18, 19) or tp == 'S'): n |= 1 << r
    if not q and le and not p and i.o == 28 or i.o == 0 and i.f in (20, 22, 23, 58, 59, 62, 10, 11):
        for r in le: 
            if r != 'p' and r: n |= 1 << r
    return n
tip = {}      # tipos antes de cada instrucción
for b in bloques:
    m = ent[b]; l, s, h, nx = INF[b]
    for a in l: tip[a] = m; m = tras(ins[a], m)
    if s: tip[s.a] = m
    if h: tip[h.a] = m
nec = {b: 0 for b in bloques}; necsal = defaultdict(int); nd = {}
pred = defaultdict(set)
def salidas(b):
    l, s, h, nx = INF[b]
    if not s: return [nx]
    k, dst = salto(s)
    return [dst, nx] if k in ('b', 'bl', 'bal') else [dst] if k == 'j' else [nx, dst] if k == 'jal' else [nx] if k == 'jalr' else tablas[func[b]] if s.s != 31 else []
for b in bloques:
    for x in salidas(b): pred[x].add(b)
trabajo = list(bloques); enc = set(trabajo)
retb = defaultdict(list)
for b in bloques:
    s = INF[b][1]
    if s and salto(s)[0] == 'jr' and s.s == 31: retb[func[b]].append(b)
while trabajo:
    b = trabajo.pop(); enc.discard(b); l, s, h, nx = INF[b]; g = lambda x: nec.get(x, 0)
    if not s: n = g(nx)
    else:
        k, dst = salto(s)
        if k in ('b', 'bal'): n = g(dst) | g(nx); nd[s.a] = n; n = antes(h, n, tip[h.a]) if h else n
        elif k == 'bl': x = g(dst); nd[s.a] = x; n = (antes(h, x, tip[h.a]) if h else x) | g(nx)
        elif k == 'j': n = g(dst); nd[s.a] = n; n = antes(h, n, tip[h.a]) if h else n
        elif k in ('jal', 'jalr'):
            y = g(nx)
            if k == 'jal' and dst in func:
                f = func[dst]
                if y & ~SALVAM & ~necsal[f]:
                    necsal[f] |= y & ~SALVAM
                    for r in retb[f]:
                        if r not in enc: enc.add(r); trabajo.append(r)
            n = y & SALVAM | (g(dst) if k == 'jal' else 0); nd[s.a] = n; n = antes(h, n, tip[h.a]) if h else n
        else:
            n = necsal[func[b]] if s.s == 31 else 0
            if s.s != 31:
                for x in tablas[func[b]]: n |= g(x)
            nd[s.a] = n; n = antes(h, n, tip[h.a]) if h else n
        n = antes(s, n, tip[s.a])
    for a in reversed(l): nd[a] = n; n = antes(ins[a], n, tip[a])
    if n != nec[b]:
        nec[b] = n
        for p in pred[b]:
            if p not in enc: enc.add(p); trabajo.append(p)
# uniones: un registro de 32 bits que llega a un punto donde otro camino lo trae de 64 necesita su parte alta al día. Se marca hacia
# atrás desde cada unión y la instrucción que lo definió la escribe.
NOALTA = ~(1 | 1 << 28 | 1 << 29 | 1 << 31)
unE = {b: 0 for b in bloques}; retE = defaultdict(int); ed = {}
def defs(i):
    x = 0
    if i.a not in guarda:
        for r in efecto(i)[2]: x |= 1 << r
    return x
def ltip(b):
    l, s, h, nx = INF[b]; m = ent[b]
    for a in l: m = tras(ins[a], m)
    return m, tras(h, m) if h else m
quien = defaultdict(set)
for b in bloques:
    s = INF[b][1]
    if s and salto(s)[0] == 'jal' and salto(s)[1] in func: quien[func[salto(s)[1]]].add(b)
trabajo = list(bloques); enc = set(trabajo)
while trabajo:
    b = trabajo.pop(); enc.discard(b); l, s, h, nx = INF[b]; m, mh = ltip(b)
    arista = lambda x, t: (ent[x] & nec[x] & ~t | unE[x]) if x in ent else 0
    if not s: n = arista(nx, m)
    else:
        k, dst = salto(s); f = func[b]
        if k == 'bl': ed[s.a] = arista(dst, mh); n = ed[s.a] & ~defs(h) | arista(nx, m)
        else:
            if k in ('b', 'bal'): n = arista(dst, mh) | arista(nx, mh)
            elif k == 'j': n = arista(dst, mh)
            elif k == 'jal': n = arista(dst, mh) | arista(nx, mh)
            elif k == 'jalr': n = arista(nx, mh)
            elif s.s == 31: n = sale[f] & necsal[f] & ~mh
            else:
                n = 0
                for x in tablas[f]: n |= arista(x, mh)
            ed[s.a] = n
            if h: n &= ~defs(h)
        if h: ed[h.a] = ed[s.a]
    for a in reversed(l): ed[a] = n; n &= ~defs(ins[a])
    if n & ~unE[b]:
        unE[b] |= n
        for x in pred[b]:
            if x not in enc: enc.add(x); trabajo.append(x)

# mitad alta de 128 bits: solo la cambian las cargas de 128, qmfc2 y las cuentas de 128; las demás la dejan como estaba
BAJA = {0x08: (0x12, 0x16, 0x1a), 0x09: (0x0e,)}      # pextl* y pcpyld solo leen la mitad baja
def alta(i, n):
    if i.a in guarda: return n
    if i.o == 28 or i.o == 30 or i.o == 18 and i.s == 1:
        n &= ~(1 << (i.d if i.o == 28 else i.t))
        if i.o == 28 and not (i.f in BAJA and i.h in BAJA[i.f]) and i.f not in (0, 1, 16, 17, 18, 19, 24, 25, 26, 27, 32, 33): n |= 1 << i.t | (1 << i.s if i.f in (0x08, 0x28, 0x09, 0x29) else 0)
    if i.o == 31 or i.o == 18 and i.s == 5: n |= 1 << i.t
    return n & ~1
in2 = {b: 0 for b in bloques}; n2 = {}; trabajo = list(bloques); enc = set(trabajo)
while trabajo:
    b = trabajo.pop(); enc.discard(b); l, s, h, nx = INF[b]; g2 = lambda x: in2.get(x, 0)
    if not s: n = g2(nx)
    else:
        k, dst = salto(s); n = 1 << 2 if k == 'jr' and s.s == 31 else 0
        for x in salidas(b): n |= g2(x)
        if h: n2[h.a] = n; n |= alta(h, n)
        n2[s.a] = n
    for a in reversed(l): n2[a] = n; n = alta(ins[a], n)
    if n & ~in2[b]:
        in2[b] |= n
        for x in pred[b]:
            if x not in enc: enc.add(x); trabajo.append(x)

# registros guardados cuya sombra cambia dentro de la función
cambia = defaultdict(set)
for a, i in ins.items():
    if a in guarda: continue
    m2 = tras(i, tip.get(a, 0))
    for r in efecto(i)[2]:
        if r in SALVA and m2 >> r & 1: cambia[func[a]].add(r)

# ---- registro auxiliar ----
# El código compilado usa $1 solo como auxiliar propio; el escrito a mano lo usa como uno más. Cada función recibe un auxiliar que no
# usa ($at en el texto). Las que no tienen ninguno libre (y las que ellas llaman) van en modo M: su $1 vive en memoria.
usa = {}
for f in conj:
    x = set()
    for a in range(f, fin(bisect.bisect_left(inicios, f)), 4): e_ = efecto(ins[a]); x |= set(e_[0]) | set(e_[2]) | {y for y in e_[1] if y != 'p'}
    usa[f] = x
# Las rutinas a mano que guardan `ra` en t6-t9 cuentan con que lo que llaman no toque esos registros: ahí no pueden servir de auxiliar.
# Lo mismo toda rutina a mano (se reconocen por `addi`, que el compilador nunca usa): sabe qué registros toca lo que ella llama y deja vivos los demás.
veda = {f: set() for f in conj}; llama = {}
for f in conj:
    r = range(f, fin(bisect.bisect_left(inicios, f)), 4)
    llama[f] = {func[x[1]] for x in (salto(ins[a]) for a in r) if x and x[1] in func and func[x[1]] != f and func[x[1]] in conj}
amano = {f for f in conj if any(W(a) >> 26 == 8 and W(a) >> 16 & 31 for a in range(f, fin(bisect.bisect_left(inicios, f)), 4))} | {func[v] for v in VUELVE if v in func and func[v] in conj}
for g in amano:
    ocupa = usa[g] & {12, 13, 14, 15, 24, 25}; pila = list(llama[g]); ya = set()
    while pila:
        f = pila.pop()
        if f in ya: continue
        ya.add(f); veda[f] |= ocupa; pila += llama[f]
print('a mano', len(amano), 'con registros vedados', sum(1 for f in conj if veda[f]))
aux = {}; modoM = set(); pila = []
for f in conj:
    if 1 not in usa[f]: aux[f] = 1; continue
    l = [r for r in (25, 24, 15, 14, 13, 12) if r not in usa[f] | veda[f]]
    if l: aux[f] = l[0]
    else: pila.append(f)
while pila:
    f = pila.pop()
    if f in modoM: continue
    modoM.add(f); aux[f] = 1
    for a in range(f, fin(bisect.bisect_left(inicios, f)), 4):
        x = salto(ins[a])
        if x and x[1] in func and (x[0] == 'jal' or func[x[1]] != f) and 1 in usa[func[x[1]]]: pila.append(func[x[1]])
        if x and x[1] in func and x[0] == 'jal' and 1 not in usa[func[x[1]]]: pass

# ---- VFPU ----
# columnas: vf en registro salvo los menos usados; C700 temporal, C710 temporal 2, C720 ACC, C730 = (Q, I, temporal, FLT_MAX)
FUERA = {23: 0, 27: 1, 25: 2, 26: 3}; cols = ['%d%d' % (m, c) for m in range(8) for c in range(4)][:28]
VC = dict(zip([n for n in range(32) if n not in FUERA], cols)); T0, T1, ACC, KK = '70', '71', '72', '73'
def q(c, n=4): return ('S' if n == 1 else 'C') + c + '0'
def comp(c, k): return 'S' + c + str(k)
SUF = {1: 's', 2: 'p', 3: 't', 4: 'q'}
def pre(tipo, sw=(0, 1, 2, 3), neg=0): return '.word 0x%08x' % ({'s': 0xDC000000, 't': 0xDD000000}[tipo] | sum(k << 2 * j for j, k in enumerate(sw)) | neg << 16)
def mascara(m): return '.word 0x%08x' % (0xDE000000 | sum(256 << j for j in range(4) if not m >> (3 - j) & 1))
CONT = {8: 1, 12: 2, 14: 3, 15: 4}
class V:
    def __init__(x): x.o = []
    def lee(x, n, tmp):
        if n in FUERA: x.o.append('lv.q %s, %d($28)' % (q(tmp), VFM + 16 * n)); return tmp
        return VC[n]
def dos(op, D, S, T, m, bc=None):   # D.m = S op T(.bc)
    o = []
    if m in (8, 4, 2, 1):
        k = {8: 0, 4: 1, 2: 2, 1: 3}[m]; o.append('%s.s %s, %s, %s' % (op, comp(D, k), comp(S, k), comp(T, k if bc is None else bc))); return o
    n = CONT.get(m)
    if n and bc is not None and bc >= n and op != 'vmul': n = None      # el prefijo no alcanza componentes fuera del tamaño
    if op == 'vmul' and bc is not None:
        if not n: o.append(mascara(m))
        o.append('vscl.%s %s, %s, %s' % (SUF[n or 4], q(D), q(S), comp(T, bc))); return o
    if bc is not None: o.append(pre('t', (bc,) * 4))
    if not n: o.append(mascara(m))
    o.append('%s.%s %s, %s, %s' % (op, SUF[n or 4], q(D), q(S), q(T))); return o
def uno(op, D, S, m, sw=None):
    o = []; n = CONT.get(m)
    if m in (8, 4, 2, 1):
        k = {8: 0, 4: 1, 2: 2, 1: 3}[m]; return ['%s.s %s, %s' % (op, comp(D, k), comp(S, sw[k] if sw else k))]
    if sw and n and max(sw[:n]) >= n: n = None
    if sw: o.append(pre('s', sw))
    if not n: o.append(mascara(m))
    return o + ['%s.%s %s, %s' % (op, SUF[n or 4], q(D), q(S))]
def vuop(w):   # parte vectorial común al modo macro y al microcódigo; None si no la sabe
    m, t, s, d, fn = w >> 21 & 15, w >> 16 & 31, w >> 11 & 31, w >> 6 & 31, w & 63; f2 = (w & 3) | (w >> 4 & 0x7c) if fn >= 0x3c else None
    v = V(); o = v.o; bc = None; T = None; acc = f2 is not None
    if f2 == 0x2f: return []
    if m == 0 and f2 not in (0x1f,): return []
    if fn < 0x1c: k = ('add', 'sub', 'madd', 'msub', 'max', 'min', 'mul')[fn >> 2]; bc = fn & 3
    elif fn < 0x3c:
        k = {0x1c: 'mul', 0x1d: 'max', 0x1e: 'mul', 0x1f: 'min', 0x20: 'add', 0x21: 'madd', 0x22: 'add', 0x23: 'madd', 0x24: 'sub', 0x25: 'msub', 0x26: 'sub', 0x27: 'msub', 0x28: 'add', 0x29: 'madd', 0x2a: 'mul', 0x2b: 'max', 0x2c: 'sub', 0x2d: 'msub', 0x2e: 'opm', 0x2f: 'min'}.get(fn)
        if k is None: return None
        if fn < 0x28: T = KK; bc = 0 if fn in (0x1c, 0x20, 0x21, 0x24, 0x25) else 1
    elif f2 < 0x10: k = ('add', 'sub', 'madd', 'msub')[f2 >> 2]; bc = f2 & 3
    elif 0x18 <= f2 < 0x1c: k = 'mul'; bc = f2 & 3
    elif f2 in (0x1c, 0x1e): k = 'mul'; T = KK; bc = 0 if f2 == 0x1c else 1
    elif 0x20 <= f2 < 0x28: k = ('add', 'madd', 'add', 'madd', 'sub', 'msub', 'sub', 'msub')[f2 - 0x20]; T = KK; bc = 1 if f2 & 2 else 0
    elif f2 in (0x28, 0x29, 0x2a, 0x2c, 0x2d, 0x2e): k = {0x28: 'add', 0x29: 'madd', 0x2a: 'mul', 0x2c: 'sub', 0x2d: 'msub', 0x2e: 'opa'}[f2]
    elif 0x10 <= f2 < 0x18 or f2 in (0x1d, 0x30, 0x31):
        if t == 0: return []
        S = v.lee(s, T0); D = VC.get(t); fuera = D is None
        if fuera: D = v.lee(t, T1)
        if f2 < 0x18:
            n = (0, 4, 12, 15)[f2 & 3]; op = 'vi2f' if f2 < 0x14 else 'vf2iz'; c = CONT.get(m)
            if m in (8, 4, 2, 1): kk = {8: 0, 4: 1, 2: 2, 1: 3}[m]; o.append('%s.s %s, %s, %d' % (op, comp(D, kk), comp(S, kk), n))
            elif c: o.append('%s.%s %s, %s, %d' % (op, SUF[c], q(D), q(S), n))
            else: o.append('%s.q %s, %s, %d' % (op, q(T0), q(S), n)); o += uno('vmov', D, T0, m)
        elif f2 == 0x1d: o += uno('vabs', D, S, m)
        elif f2 == 0x30: o += uno('vmov', D, S, m)
        else: o += uno('vmov', D, S, m, (1, 2, 3, 0))
        if fuera: o.append('sv.q %s, %d($28)' % (q(D), VFM + 16 * t))
        return o
    else: return None
    S = v.lee(s, T0)
    if T is None: T = S if t == s else v.lee(t, T1)
    D = ACC if acc else VC.get(d); fuera = D is None
    if not acc and d == 0: return []
    if k in ('opa', 'opm'):   # S.yzx * T.zxy
        dst = ACC if k == 'opa' else T0
        o += [pre('s', (1, 2, 0, 3)), pre('t', (2, 0, 1, 3)), 'vmul.t %s, %s, %s' % (q(dst), q(S), q(T))]
        if k == 'opa': return o
        if fuera: D = T1; o.append('lv.q %s, %d($28)' % (q(D), VFM + 16 * d))
        o.append('vsub.t %s, %s, %s' % (q(D), q(ACC), q(T0)))
    elif k in ('madd', 'msub'):
        o += dos('vmul', T0, S, T, m, bc) if CONT.get(m) or m in (4, 2, 1) else dos('vmul', T0, S, T, 15, bc)
        if fuera: D = T1; o.append('lv.q %s, %d($28)' % (q(D), VFM + 16 * d))
        o += dos('vadd' if k == 'madd' else 'vsub', D, ACC, T0, m)
    else:
        op = 'v' + k
        if fuera:
            if m == 15: D = T0; o += dos(op, D, S, T, m, bc)
            else: o += dos(op, T0, S, T, 15, bc); D = T1; o.append('lv.q %s, %d($28)' % (q(D), VFM + 16 * d)); o += uno('vmov', D, T0, m)
        else: o += dos(op, D, S, T, m, bc)
    if fuera: o.append('sv.q %s, %d($28)' % (q(D), VFM + 16 * d))
    return o
TOPE = ['vmin.s S730, S730, S733', '.word 0x%08x' % (0xDD000000 | 0xE4 | 1 << 16), 'vmax.s S730, S730, S733']
def vubaja(w):
    m, t, s = w >> 21 & 15, w >> 16 & 31, w >> 11 & 31; f2 = (w & 3) | (w >> 4 & 0x7c); fsf, ftf = w >> 21 & 3, w >> 23 & 3; v = V(); o = v.o
    if f2 in (0x30, 0x31, 0x2f): return vuop(w)
    if f2 == 0x3b: return []
    if f2 == 0x38: S = v.lee(s, T0); T = v.lee(t, T1); return o + ['vdiv.s S730, %s, %s' % (comp(S, fsf), comp(T, ftf))] + TOPE
    if f2 == 0x39: T = v.lee(t, T1); return o + ['vabs.s S732, %s' % comp(T, ftf), 'vsqrt.s S730, S732']
    if f2 == 0x3a: S = v.lee(s, T0); T = v.lee(t, T1); return o + ['vabs.s S732, %s' % comp(T, ftf), 'vsqrt.s S732, S732', 'vdiv.s S730, %s, S732' % comp(S, fsf)] + TOPE
    return None

# marcas de signo: el código las lee un poco después de una resta; se guarda el resultado de esa resta
MACV = -0x28F0; macsrc = set()
def fmac(i):
    if i.o != 18 or i.s < 16: return False
    fn = i.f; f2 = (i.w & 3) | (i.w >> 4 & 0x7c)
    if fn < 0x3c: return fn < 0x30 and not 0x10 <= fn < 0x18 and fn not in (0x1d, 0x1f, 0x2b, 0x2f)
    return f2 < 0x10 or 0x18 <= f2 < 0x2f and f2 not in (0x1d, 0x1f)
for a, i in ins.items():
    if i.o == 18 and i.s == 2 and i.d == 17:
        x = a - 4
        while x > a - 240 and x in ins and not fmac(ins[x]): x -= 4
        if x in ins and fmac(ins[x]): macsrc.add(x)
        else: print('sin origen de marcas %x' % a)

# ---- emisión ----
LENTO = Counter(); raro = Counter(); lentos = []
class E:
    def __init__(e, M, A): e.at = None; e.out = []; e.M = M; e.A = A
    def __call__(e, x): e.out.append(x)
    def base(e, r, off):
        if e.M and r == 1: return '%d($1)' % off
        if r == 29: return '%d($29)' % off
        if r in (0, 28):
            a = B + off + (GP if r == 28 else 0); hi = (a + 0x8000) >> 16; lo = (a & 0x7fff) - (a & 0x8000)
            if e.at != ('k', hi): e('lui $at, 0x%x' % hi); e.at = ('k', hi)
            return '%d($at)' % lo
        if e.at != r: e('addu $at, $28, $%d' % r); e.at = r
        return '%d($at)' % off
    def mata(e, r):
        if e.at == r: e.at = None
    def tmp(e): e.at = None
def completa(e, r, m):   # deja en memoria los 128 bits de r
    if r == 0: return
    if r == 29: e.tmp(); e('subu $at, $29, $28'); e('sw $at, %s' % som(29)); e('sw $0, %s' % som(29, 4)); return
    if r == 1 and e.M:
        if not m >> 1 & 1: e.tmp(); e('lw $at, %s' % som(1)); e('sra $at, $at, 31'); e('sw $at, %s' % som(1, 4))
        return
    e('sw $%d, %s' % (r, som(r)))
    if not m >> r & 1: e.tmp(); e('sra $at, $%d, 31' % r); e('sw $at, %s' % som(r, 4))
def canal(i):
    # registro del DMA al que apunta, si la dirección se arma unas líneas antes con lui 0x1000 y ori
    if not 0x1ead80 <= i.a < 0x3f0000 or i.o not in (35, 43) or not i.s: return 0
    for k in range(i.a - 4, i.a - 0x240, -4):
        x = W(k)
        if x >> 26 == 13 and x >> 21 & 31 == i.s and x >> 16 & 31 == i.s: return (x & 0xffff) + i.im
        if x >> 26 == 15 and x >> 16 & 31 == i.s and x & 0xffff in (0x1000, 0x1001): return ((x & 0xffff) << 16) + i.im & 0xffff
        if x >> 26 in (15, 35, 9) and x >> 16 & 31 == i.s: return 0
    return 0
def lento(e, i, m, porque=''):
    if ALIAS: raise Lento
    le32, les, esc, _ = efecto(i); LENTO[i.a] += 1; lentos.append(i.a)
    for r in sorted(set(x for x in le32 + les if x != 'p') - {0}):
        if r in (29, 31, 28): raro['lento lee $%d' % r] += 1
        completa(e, r, m)
    vs = []
    if i.o == 18 and i.s >= 16: vs = [i.w >> 16 & 31, i.w >> 11 & 31, i.w >> 6 & 31]
    if i.o == 18 and i.s in (1, 5): vs = [i.d]
    if i.o in (54, 62): vs = [i.t]
    vs = [x for x in sorted(set(vs)) if x in VC]
    for x in vs: e('sv.q %s, %d($28)' % (q(VC[x]), VFM + 16 * x))
    e('sw $31, %d($28)' % TMP); e('lui $at, 0x%x' % (i.w >> 16)); e('ori $at, $at, 0x%x' % (i.w & 0xffff)); e('jal lento_asm'); e('sw $at, %d($28)' % (TMP + 12)); e('lw $31, %d($28)' % TMP); e.tmp()
    for x in vs:
        if x: e('lv.q %s, %d($28)' % (q(VC[x]), VFM + 16 * x))
    for r in esc:
        if r and not (r == 1 and e.M): e('lw $%d, %s' % (r, som(r)))
def mueve(e, d, s, m, n):   # d = s completo si hace falta
    if s == 29 and d != 29: e('subu $%d, $29, $28' % d); e.mata(d); return
    if d == 29: e('addu $29, $%d, $28' % s); return
    if n >> d & 1 and m >> s & 1 and d != s:
        for k in (4, 8, 12): e('lw $at, %s' % som(s, k)); e('sw $at, %s' % som(d, k))
        e.tmp()
    if d != s: e('move $%d, $%d' % (d, s)); e.mata(d)
OPR = {33: 'addu', 32: 'addu', 35: 'subu', 34: 'subu', 36: 'and', 37: 'or', 38: 'xor', 39: 'nor', 42: 'slt', 43: 'sltu', 4: 'sllv', 6: 'srlv', 7: 'srav'}
MEMO = {32: 'lb', 33: 'lh', 35: 'lw', 36: 'lbu', 37: 'lhu', 40: 'sb', 41: 'sh', 43: 'sw', 34: 'lwl', 38: 'lwr', 42: 'swl', 46: 'swr'}
def emite(e, i, n):
    emite1(e, i, n); x = ed.get(i.a, 0) & defs(i) & NOALTA
    if x and i.a not in guarda and i.a not in PENDIENTE:
        x &= ~tras(i, tip.get(i.a, 0))
        for r in range(1, 28):
            if x >> r & 1:
                e.tmp(); e('lw $at, %s' % som(1) + '\n\tsra $at, $at, 31' if r == 1 and e.M else 'sra $at, $%d, 31' % r); e('sw $at, %s' % som(r, 4))
PENDIENTE = set()
def emite1(e, i, n):
    if i.s == 29 and i.t and i.o in (10, 11, 12, 13, 14):      # cuentas con sp: primero pasa a dirección de PS2
        op, im = {10: ('slti', i.im), 11: ('sltiu', i.im), 12: ('andi', i.w & 0xffff), 13: ('ori', i.w & 0xffff), 14: ('xori', i.w & 0xffff)}[i.o]
        e('subu $%d, $29, $28' % i.t); e('%s $%d, $%d, %d' % (op, i.t, i.t, im)); return e.mata(i.t)
    if i.o == 0 and 29 in (i.s, i.t) and i.f not in (33, 45, 37) and visto[i.a // 4]: print('sp en cuenta', '%x' % i.a)
    f = func[i.a]
    if f not in modoM: return emite0(e, i, n)
    le, ls, es, _ = efecto(i); m = tip.get(i.a, 0)
    if 1 not in le and 1 not in ls and 1 not in es: return emite0(e, i, n)
    if i.a in guarda: return emite0(e, i, n)
    x = next(y for y in (24, 25, 15, 14, 13) if y not in set(le) | set(ls) | set(es) | {i.s, i.t, i.d}); j = I(i.a)
    simple = i.o in (0, 8, 9, 10, 11, 12, 13, 14, 15) and not (i.o == 0 and i.f in (56, 58, 59, 60, 62, 63, 20, 22, 23)) or i.o in MEMO and i.o < 40 and i.o not in (30, 34, 38) or i.o == 17 and i.s in (0, 4)
    ancho = m >> 1 & 1 and 1 in ls or 1 in es and (tras(i, m) >> 1 & 1)
    if not ancho and (simple and 29 not in (i.s, i.t) or i.o in (49, 57, 54, 62) and i.s == 1):
        if 1 in le: e('lw $1, %s' % som(1)); e.at = None
        elif i.o not in MEMO: e.at = None
        if i.s == 1 and (i.o in MEMO or i.o in (49, 57, 54, 62)): e('addu $1, $1, $28'); e.at = 1
        emite0(e, i, n & ~2)
        if 1 in es: e('sw $1, %s' % som(1)); e.at = None
        elif i.s == 1 or 1 in le: e.at = None
        return
    o0 = list(e.out); at0 = e.at
    e('sw $%d, %d($28)' % (x, TMP + 8)); e.at = None
    if 1 in le or 1 in ls: e('lw $%d, %s' % (x, som(1)))
    for k in 'std':
        if getattr(j, k) == 1 and (k != 'd' or i.o in (0, 28)) and (k != 's' or i.o not in (16, 17, 18)): setattr(j, k, x)
    if i.o in (16, 17, 18) and i.t == 1: j.t = x
    tip2 = tip.get(i.a, 0); cam = lambda v: v & ~(1 << x) | (v >> 1 & 1) << x
    tip[i.a] = cam(tip2); ALIAS[x] = 1
    try: emite0(e, j, cam(n))
    except Lento: e.out[:] = o0; e.at = at0; o0 = None
    finally: ALIAS.clear(); tip[i.a] = tip2
    if o0 is None: return lento(e, i, m)
    if 1 in es: e('sw $%d, %s' % (x, som(1)))
    e('lw $%d, %d($28)' % (x, TMP + 8)); e.at = None
MM = {(0x3f, 0): 'psllw', (0x3e, 0): 'psrlw', (0x3c + 3, 0): 'psraw'}
def mmi(i):
    f, h = i.f, i.h
    if f in (0x3c, 0x3e, 0x3f): return {0x3c: 'psllw', 0x3e: 'psrlw', 0x3f: 'psraw'}[f]
    if f == 0x37: return 'psrah'
    if f == 0x08: return {0: 'paddw', 1: 'psubw', 3: 'pmaxw', 0x12: 'pextlw', 0x16: 'pextlh', 0x17: 'ppach', 0x1a: 'pextlb', 0x1b: 'ppacb'}.get(h)
    if f == 0x28: return {2: 'pceqw', 3: 'pminw', 0x12: 'pextuw', 0x16: 'pextuh'}.get(h)
    if f == 0x09: return {0x0e: 'pcpyld', 0x12: 'pand', 0x13: 'pxor', 0x1f: 'prot3w'}.get(h)
    if f == 0x29: return {0x0e: 'pcpyud', 0x12: 'por', 0x13: 'pnor', 0x1b: 'pcpyh'}.get(h)
def mm(e, i, n, m):
    """cuentas de 128 bits, palabra por palabra sobre la sombra. Devuelve 0 si no sabe hacerla."""
    k = mmi(i); s, t, d = i.s, i.t, i.d
    if not k or 29 in (s, t, d) or d in (0, 28) or 28 in (s, t): return 0
    if k in ('psllw', 'psrlw', 'psraw', 'psrah', 'prot3w', 'pcpyh'): s = 0
    if k in ('pextlb', 'ppacb', 'ppach') and s: return 0
    A1 = n >> d & 1 or d == 31; A2 = n2.get(i.a, 0) >> ALIAS.get(d, d) & 1 or d == 31; alto = A1 or A2; R = [y for y in (24, 25, 15, 14, 13, 12, 11, 10) if y not in (i.s, i.t, i.d, e.A)][:2]; X, Y = '$%d' % R[0], '$%d' % R[1]; D = '$%d' % d; G = '$at'
    e.tmp(); e('sw %s, %d($28)' % (X, -0x28D0)); e('sw %s, %d($28)' % (Y, -0x28CC))
    def p(r, w, z):        # palabra w del registro r; z: temporal donde ponerla
        if r == 0: return '$0'
        if w == 0: return '$%d' % r
        if w == 1 and not m >> r & 1: e('sra %s, $%d, 31' % (z, r)); return z
        e('lw %s, %s' % (z, som(r, 4 * w))); return z
    def g(v, w):           # guarda la palabra w del resultado
        if w == 0:
            if v != D: e('move %s, %s' % (D, v))
        elif A1 if w == 1 else A2: e('sw %s, %s' % (v, som(d, 4 * w)))
    ws = ((1,) if A1 else ()) + ((2, 3) if A2 else ()) + (0,)
    if k in ('paddw', 'psubw', 'pmaxw', 'pminw', 'pand', 'por', 'pxor', 'pnor', 'pceqw', 'psllw', 'psrlw', 'psraw', 'psrah'):
        for w in ws:
            b = p(t, w, Y); a = p(s, w, X) if k[0:2] != 'ps' or k == 'psubw' else 0; q_ = D if w == 0 else X
            if k == 'psrah':
                e('seh %s, %s' % (G, b)); e('sra %s, %s, %d' % (G, G, i.h & 15)); e('sra %s, %s, %d' % (q_, b, i.h & 15)); e('ins %s, %s, 0, 16' % (q_, G))
            elif k in ('psllw', 'psrlw', 'psraw'): e('%s %s, %s, %d' % ({'psllw': 'sll', 'psrlw': 'srl', 'psraw': 'sra'}[k], q_, b, i.h))
            elif k == 'pceqw': e('xor %s, %s, %s' % (q_, a, b)); e('sltiu %s, %s, 1' % (q_, q_)); e('subu %s, $0, %s' % (q_, q_))
            else: e('%s %s, %s, %s' % ({'paddw': 'addu', 'psubw': 'subu', 'pmaxw': 'max', 'pminw': 'min', 'pand': 'and', 'por': 'or', 'pxor': 'xor', 'pnor': 'nor'}[k], q_, a, b))
            g(q_, w)
    elif k in ('pextlh', 'pextuh'):
        def par(ws_, hi, q_):      # medias `hi` de t y s
            b, a = ws_
            if hi:
                if a == '$0': e('srl %s, %s, 16' % (q_, b)); return
                e('srl %s, %s, 16' % (G, b)); e('srl %s, %s, 16' % (q_, a)); e('sll %s, %s, 16' % (q_, q_)); e('or %s, %s, %s' % (q_, q_, G))
            else: 
                if a == '$0': e('andi %s, %s, 0xffff' % (q_, b)); return
                if b == '$0': e('sll %s, %s, 16' % (q_, a)); return
                e('andi %s, %s, 0xffff' % (G, b)); e('sll %s, %s, 16' % (q_, a)); e('or %s, %s, %s' % (q_, q_, G))
        if k == 'pextlh':
            if alto:
                v = p(t, 1, Y), p(s, 1, X); Z = '$%d' % next(y for y in (9, 8, 7, 6, 5, 4) if y not in (i.s, i.t, i.d, e.A)); e('sw %s, %d($28)' % (Z, -0x28C8))
                
                if A2: par(v, 1, Z); g(Z, 3); par(v, 0, Z); g(Z, 2)
                if A1: v = p(t, 0, Y), p(s, 0, X); par(v, 1, Z); g(Z, 1)
                e('lw %s, %d($28)' % (Z, -0x28C8))
            par((p(t, 0, Y), p(s, 0, X)), 0, X); g(X, 0)
        else:
            Z = '$%d' % next(y for y in (9, 8, 7, 6, 5, 4) if y not in (i.s, i.t, i.d, e.A)); e('sw %s, %d($28)' % (Z, -0x28C8)); v = p(t, 2, Y), p(s, 2, X)
            if alto:
                par(v, 1, Z); e('sw %s, %d($28)' % (Z, -0x28C4)); par(v, 0, Z); v = p(t, 3, Y), p(s, 3, X); g(Z, 0); par(v, 1, Z); g(Z, 3); par(v, 0, Z); g(Z, 2); e('lw %s, %d($28)' % (Z, -0x28C4)); g(Z, 1)
            else: par(v, 0, Z); g(Z, 0)
            e('lw %s, %d($28)' % (Z, -0x28C8))
    elif k == 'pextlb':
        def dos(b, hi, q_): e('ext %s, %s, %d, 8' % (G, b, 24 if hi else 8)); e('ext %s, %s, %d, 8' % (q_, b, 16 if hi else 0)); e('ins %s, %s, 16, 8' % (q_, G))
        if A2: b = p(t, 1, Y); dos(b, 1, X); g(X, 3); dos(b, 0, X); g(X, 2)
        if A1: dos(p(t, 0, Y), 1, X); g(X, 1)
        dos(p(t, 0, Y), 0, X); g(X, 0)
    elif k == 'ppach':
        a = p(t, 0, X); b = p(t, 1, Y); e('andi %s, %s, 0xffff' % (X, a)); e('ins %s, %s, 16, 16' % (X, b))
        if alto: e('sw %s, %d($28)' % (X, -0x28C8)); a = p(t, 2, X); b = p(t, 3, Y); e('andi %s, %s, 0xffff' % (X, a)); e('ins %s, %s, 16, 16' % (X, b)); g(X, 1); g('$0', 2); g('$0', 3); e('lw %s, %d($28)' % (X, -0x28C8))
        g(X, 0)
    elif k == 'ppacb':
        def cua(a, b): e('ext %s, %s, 16, 8' % (G, a)); e('andi %s, %s, 0xff' % (X, a)); e('ins %s, %s, 8, 8' % (X, G)); e('ins %s, %s, 16, 8' % (X, b)); e('srl %s, %s, 16' % (G, b)); e('ins %s, %s, 24, 8' % (X, G))
        b = p(t, 1, Y); cua(p(t, 0, X), b)
        if alto: e('sw %s, %d($28)' % (X, -0x28C8)); a = p(t, 2, X); b = p(t, 3, Y); cua(a, b); g(X, 1); g('$0', 2); g('$0', 3); e('lw %s, %d($28)' % (X, -0x28C8))
        g(X, 0)
    elif k == 'pextlw':
        if alto: a = p(t, 1, X); b = p(s, 1, Y); g(a, 2); g(b, 3); g(p(s, 0, X), 1)
        g(p(t, 0, X), 0)
    elif k == 'pextuw':
        if alto: 
            a = p(t, 2, X); b = p(s, 2, Y); g(b, 1); e('sw %s, %d($28)' % (a, -0x28C8)); a = p(t, 3, X); b = p(s, 3, Y); g(a, 2); g(b, 3); e('lw %s, %d($28)' % (X, -0x28C8)); g(X, 0)
        else: g(p(t, 2, X), 0)
    elif k == 'pcpyld':
        if alto: g(p(s, 0, X), 2); g(p(s, 1, X), 3); g(p(t, 1, X), 1)
        g(p(t, 0, X), 0)
    elif k == 'pcpyud':
        if alto:
            a = p(s, 2, X); b = p(s, 3, Y); g(b, 1); e('move %s, %s' % (G, a)) if t else 0; o_ = G if t else a
            if t != d: g(p(t, 2, X), 2) if t else 0; g(p(t, 3, Y), 3) if t else 0
            if not t: e('move %s, %s' % (G, a)); o_ = G; g('$0', 2); g('$0', 3)
            g(o_, 0)
        else: g(p(s, 2, X), 0)
    elif k == 'prot3w':
        a = p(t, 1, X)
        if alto: b = p(t, 2, Y); g(p(t, 0, G), 2); g(b, 1); g(p(t, 3, Y), 3) if t != d else 0
        g(a, 0)
    elif k == 'pcpyh':
        a = p(t, 0, X); e('andi %s, %s, 0xffff' % (G, a)); e('sll %s, %s, 16' % (X, a)); e('or %s, %s, %s' % (X, X, G)); e('sw %s, %d($28)' % (X, -0x28C8))
        if alto: a = p(t, 2, X); e('andi %s, %s, 0xffff' % (G, a)); e('sll %s, %s, 16' % (X, a)); e('or %s, %s, %s' % (X, X, G)); g(X, 2); g(X, 3)
        e('lw %s, %d($28)' % (X, -0x28C8)); g(X, 1) if alto else 0; g(X, 0)
    if d != R[0]: e('lw %s, %d($28)' % (X, -0x28D0))
    e('lw %s, %d($28)' % (Y, -0x28CC)); e.tmp(); e.mata(d); return 1
HA, HV = -0x2B80, -0x2B7C      # dirección y valor que recibe hw_sw (puente.S)
def presta(e, i, k):      # k registros prestados
    R = [y for y in (24, 25, 15, 14, 13, 12, 11, 10) if y not in (i.s, i.t, i.d, e.A)][:k]; e.tmp()
    for y, o in zip(R, (-0x28D0, -0x28CC, -0x28C8)): e('sw $%d, %d($28)' % (y, o))
    return ['$%d' % y for y in R]
def devuelve(e, R):
    for y, o in zip(R, (-0x28D0, -0x28CC, -0x28C8)): e('lw %s, %d($28)' % (y, o))
    e.tmp()
def alta(e, r, z, m): e('move %s, $0' % z if r == 0 else ('lw %s, %s' % (z, som(r, 4))) if m >> r & 1 else 'sra %s, $%d, 31' % (z, r))
def suma64(e, i, m):      # dadd, dsub y sus variantes, con la parte alta
    s, t, d = i.s, i.t, i.d; R = X, Y = presta(e, i, 2); alta(e, s, X, m); alta(e, t, Y, m)
    if i.f in (46, 47): e('sltu $at, $%d, $%d' % (s, t)); e('subu %s, %s, %s' % (X, X, Y)); e('subu %s, %s, $at' % (X, X)); e('subu $%d, $%d, $%d' % (d, s, t))
    else: e('addu %s, %s, %s' % (X, X, Y)); e('addu $at, $%d, $%d' % (s, t)); e('sltu %s, $at, $%d' % (Y, s)); e('addu %s, %s, %s' % (X, X, Y)); e('move $%d, $at' % d)
    e('sw %s, %s' % (X, som(d, 4))); devuelve(e, R); e.mata(d); return 1
def corre64(e, i, n, m):      # dsllv, dsrlv, dsrav
    s, t, d, f = i.s, i.t, i.d, i.f; R = X, Y, Z = presta(e, i, 3); alta(e, t, X, m); e('move %s, $%d' % (Y, t)); e('andi $at, $%d, 32' % s)
    if f == 20: e('movn %s, %s, $at' % (X, Y)); e('movn %s, $0, $at' % Y); e('nor $at, $%d, $0' % s); e('srl %s, %s, 1' % (Z, Y)); e('srlv %s, %s, $at' % (Z, Z)); e('sllv %s, %s, $%d' % (X, X, s)); e('or %s, %s, %s' % (X, X, Z)); e('sllv %s, %s, $%d' % (Y, Y, s))
    else:
        e('sra %s, %s, 31' % (Z, X) if f == 23 else 'move %s, $0' % Z); e('movn %s, %s, $at' % (Y, X)); e('movn %s, %s, $at' % (X, Z)); e('nor $at, $%d, $0' % s); e('sll %s, %s, 1' % (Z, X)); e('sllv %s, %s, $at' % (Z, Z))
        e('srlv %s, %s, $%d' % (Y, Y, s)); e('or %s, %s, %s' % (Y, Y, Z)); e('%s %s, %s, $%d' % ('srav' if f == 23 else 'srlv', X, X, s))
    if n >> d & 1: e('sw %s, %s' % (X, som(d, 4)))
    e('move $%d, %s' % (d, Y)); devuelve(e, R); e.mata(d); return 1
def bytes128(e, i, n, m):      # pextlb con dos fuentes y psubsb (resta de bytes con tope)
    s, t, d = i.s, i.t, i.d; A1 = n >> d & 1 or d == 31; A2 = n2.get(i.a, 0) >> ALIAS.get(d, d) & 1 or d == 31; R = X, Y, Z = presta(e, i, 3); G = '$at'
    def p(r, w, z):
        if r == 0: return '$0'
        if w == 0: return '$%d' % r
        if w == 1: alta(e, r, z, m)
        else: e('lw %s, %s' % (z, som(r, 4 * w)))
        return z
    if i.h == 0x1a:
        def par(b, a, h): e('ext %s, %s, %d, 8' % (Z, b, h)); e('ext %s, %s, %d, 8' % (G, a, h)); e('ins %s, %s, 8, 8' % (Z, G)); e('ext %s, %s, %d, 8' % (G, b, h + 8)); e('ins %s, %s, 16, 8' % (Z, G)); e('ext %s, %s, %d, 8' % (G, a, h + 8)); e('ins %s, %s, 24, 8' % (Z, G))
        if A2: b = p(t, 1, Y); a = p(s, 1, X); par(b, a, 16); e('sw %s, %s' % (Z, som(d, 12))); par(b, a, 0); e('sw %s, %s' % (Z, som(d, 8)))
        if A1: par(p(t, 0, Y), p(s, 0, X), 16); e('sw %s, %s' % (Z, som(d, 4)))
        par(p(t, 0, Y), p(s, 0, X), 0); e('move $%d, %s' % (d, Z))
    else:
        if func.get(i.a) == 0x251b58: A1 = A2 = 0      # solo mira los signos de la palabra baja
        if A2: return 0
        for w in ((1, 0) if A1 else (0,)):
            b = p(t, w, Y); a = p(s, w, X)
            for k in range(4):      # el resultado se junta en la memoria: no alcanzan los registros
                if k == 3: e('sra %s, %s, 24' % (Z, a)); e('sra %s, %s, 24' % (G, b))
                else: e('sll %s, %s, %d' % (Z, a, 24 - 8 * k)); e('sra %s, %s, 24' % (Z, Z)); e('sll %s, %s, %d' % (G, b, 24 - 8 * k)); e('sra %s, %s, 24' % (G, G))
                e('subu %s, %s, %s' % (Z, Z, G)); e('addiu %s, $0, 127' % G); e('min %s, %s, %s' % (Z, Z, G)); e('addiu %s, $0, -128' % G); e('max %s, %s, %s' % (Z, Z, G)); e('sb %s, %d($28)' % (Z, -0x28C4 + k))
            e('lw %s, %d($28)' % (Z, -0x28C4)); e('sw %s, %s' % (Z, som(d, 4)) if w else 'move $%d, %s' % (d, Z))
    devuelve(e, R); e.mata(d); return 1
def compara(e, i, m):      # slt y sltu de 64 bits
    s, t, d = i.s, i.t, i.d; R = [y for y in (24, 25, 15, 14, 13) if y not in (s, t, d, e.A)][:2]; X, Y = '$%d' % R[0], '$%d' % R[1]; e.tmp()
    e('sw %s, %d($28)' % (X, -0x28D0)); e('sw %s, %d($28)' % (Y, -0x28CC))
    for r, z in ((s, '$at'), (t, X)): e('move %s, $0' % z if r == 0 else ('lw %s, %s' % (z, som(r, 4))) if m >> r & 1 else 'sra %s, $%d, 31' % (z, r))
    e('xor %s, $at, %s' % (Y, X)); e('%s $at, $at, %s' % ('slt' if i.f == 42 else 'sltu', X)); e('sltu %s, $%d, $%d' % (X, s, t)); e('movn %s, $at, %s' % (X, Y)); e('move $%d, %s' % (d, X))
    e('lw %s, %d($28)' % (X, -0x28D0)); e('lw %s, %d($28)' % (Y, -0x28CC)); e.mata(d); return 1
def emite0(e, i, n):
    """n: sombra necesaria después de i"""
    a, w, o, s, t, d, f, h = i.a, i.w, i.o, i.s, i.t, i.d, i.f, i.h; m = tip.get(a, 0); r = lambda x: '$%d' % x; W64 = lambda *x: any(m >> y & 1 for y in x if y)
    if w == 0: return
    if o == 28 and mm(e, i, n, m): return
    if o == 28 and f == 8 and h in (0x19, 0x1a) and d not in (0, 28, 29) and not {28, 29} & {s, t}:
        o_ = list(e.out)
        if bytes128(e, i, n, m): return
        e.out[:] = o_
    if o == 0 and f in (20, 22, 23) and d not in (0, 28, 29) and not {28, 29} & {s, t}: return corre64(e, i, n, m)
    if o == 0 and f in (44, 45, 46, 47) and d not in (0, 28, 29) and not {28, 29} & {s, t} and n >> d & 1 and W64(s, t) and s and t: return suma64(e, i, m)
    if o == 0 and f in (46, 47) and d not in (0, 28, 29) and not {28, 29} & {s, t} and n >> d & 1: return suma64(e, i, m)
    if o == 0 and f in (42, 43) and d not in (0, 29) and 29 not in (s, t) and W64(s, t): return compara(e, i, m)
    if a in guarda:
        x = guarda[a]; ss = x in cambia[func[a]]; k = (4,) if o in (63, 55) else (4, 8, 12)
        if o in (31, 63):
            if ss:
                for j in k: e('lw $at, %s' % som(x, j)); e('sw $at, %d($29)' % (i.im + j))
                e.tmp()
            e('sw $%d, %d($29)' % (x, i.im))
        else:
            if ss:
                for j in k: e('lw $at, %d($29)' % (i.im + j)); e('sw $at, %s' % som(x, j))
                e.tmp()
            e('lw $%d, %d($29)' % (x, i.im)); e.mata(x)
        return
    esc = [x for x in efecto(i)[2] if x]
    if efecto(i)[2] and not esc and o not in (28,) and not (o == 0 and f in (24, 25, 9)): return   # escribe en $0
    if 29 in esc and not (o in (8, 9) and s == 29 or o == 0 and f in (32, 33, 34, 35, 44, 45, 37)): raro['escribe sp %08x' % a] += 1
    if o == 0:
        if f in (0, 2, 3): e('%s $%d, $%d, %d' % ({0: 'sll', 2: 'srl', 3: 'sra'}[f], d, t, h)); return e.mata(d)
        if f in (32, 33, 34, 35):
            if d == 29 and s == 29: return e('%s $29, $29, $%d' % (OPR[f], t))
            if 29 in (s, t, d):
                if f in (34, 35) or d == 29: raro['sp %08x' % a] += 1
                x = t if s == 29 else s
                if x == 0: return mueve(e, d, 29, m, n)
                e('subu $at, $29, $28'); e.tmp(); e('addu $%d, $at, $%d' % (d, x)); return
            if 28 in (s, t): raro['gp %08x' % a] += 1
            e('%s $%d, $%d, $%d' % (OPR[f], d, s, t)); return e.mata(d)
        if f in (4, 6, 7): e('%s $%d, $%d, $%d' % (OPR[f], d, t, s)); return e.mata(d)
        if f in (36, 37, 38, 39, 44, 45, 46, 47):
            if f in (37, 44, 45, 38) and 0 in (s, t): return mueve(e, d, s or t, m, n) if s or t else (e('move $%d, $0' % d), e.mata(d))[0]
            if 29 in (s, t, d) or 28 in (s, t): raro['sp/gp %08x' % a] += 1
            if n >> d & 1 and (W64(s, t) or f in (46, 47)):
                if f in (44, 45, 46, 47): return lento(e, i, m)
                for x in (s, t):
                    if x and not m >> x & 1: e('sra $at, $%d, 31' % x); e('sw $at, %s' % som(x, 4))
                # la parte alta, con un registro prestado
                x = next(y for y in (24, 25, 15, 14, 13) if y != e.A and y not in (s, t, d)); op = OPR[f]; hs = som(s, 4) if s else None
                e('sw $%d, %d($28)' % (x, TMP + 4)); e(('lw $at, %s' % som(s, 4)) if s else 'move $at, $0'); e(('lw $%d, %s' % (x, som(t, 4))) if t else 'move $%d, $0' % x)
                e('%s $at, $at, $%d' % (op, x)); e('sw $at, %s' % som(d, 4)); e('lw $%d, %d($28)' % (x, TMP + 4)); e.tmp()
            e('%s $%d, $%d, $%d' % ({44: 'addu', 45: 'addu', 46: 'subu', 47: 'subu'}.get(f) or OPR[f], d, s, t)); return e.mata(d)
        if f in (42, 43):
            if W64(s, t): return lento(e, i, m)
            e('%s $%d, $%d, $%d' % (OPR[f], d, s, t)); return e.mata(d)
        if f in (10, 11):
            if W64(t): 
                e('lw $at, %s' % som(t, 4)); e('or $at, $at, $%d' % t); e.tmp(); c = 1
            else: c = t
            if n >> d & 1 and W64(s, d): return lento(e, i, m)
            if s == 29: raro['movz sp'] += 1
            e('%s $%d, $%d, $%d' % ('movz' if f == 10 else 'movn', d, s, c)); return e.mata(d)
        if f in (24, 25, 26, 27):
            e('%s %s$%d, $%d' % ({24: 'mult', 25: 'multu', 26: 'div', 27: 'divu'}[f], '$0, ' if f > 25 else '', s, t))
            if f < 26 and d: e('mflo $%d' % d); e.mata(d)
            return
        if f in (16, 18): e('%s $%d' % ('mfhi' if f == 16 else 'mflo', d)); return e.mata(d)
        if f in (17, 19): return e('%s $%d' % ('mthi' if f == 17 else 'mtlo', s))
        if f == 60:
            if n >> d & 1: e('sll $at, $%d, %d' % (t, h)); e('sw $at, %s' % som(d, 4)); e.tmp()
            e('move $%d, $0' % d); return e.mata(d)
        if f in (62, 63):
            if W64(t): e('lw $%d, %s' % (d, som(t, 4)))
            else: e('sra $%d, $%d, 31' % (d, t))
            if h: e('%s $%d, $%d, %d' % ('srl' if f == 62 else 'sra', d, d, h))
            if f == 62 and n >> d & 1: e('sw $0, %s' % som(d, 4))
            return e.mata(d)
        if f in (56, 58, 59):
            if f == 56 and not n >> d & 1: e('sll $%d, $%d, %d' % (d, t, h)); return e.mata(d)
            if h == 0: return mueve(e, d, t, m, n)
            x = next(y for y in (24, 25, 15, 14, 13) if y != e.A and y not in (t, d)); e('sw $%d, %d($28)' % (x, TMP + 4)); e(('lw $at, %s' % som(t, 4)) if W64(t) else 'sra $at, $%d, 31' % t); e.tmp()
            if f == 56: e('sll $at, $at, %d' % h); e('srl $%d, $%d, %d' % (x, t, 32 - h)); e('or $at, $at, $%d' % x); e('sll $%d, $%d, %d' % (d, t, h))
            else: e('sll $%d, $at, %d' % (x, 32 - h)); e('srl $%d, $%d, %d' % (d, t, h)); e('or $%d, $%d, $%d' % (d, d, x)); e('%s $at, $at, %d' % ('srl' if f == 58 else 'sra', h))
            if n >> d & 1: e('sw $at, %s' % som(d, 4))
            e('lw $%d, %d($28)' % (x, TMP + 4)); return e.mata(d)
        if f in (12, 13, 15, 52): return
        return lento(e, i, m)
    if o == 1: return lento(e, i, m)
    if o in (8, 9, 24, 25):
        if o > 9 and n >> t & 1 and (W64(s)): return lento(e, i, m) if i.im else mueve(e, t, s, m, n)
        if s == 28:
            v = GP + i.im; e('lui $%d, 0x%x' % (t, (v + 0x8000) >> 16)); e('addiu $%d, $%d, %d' % (t, t, (v & 0x7fff) - (v & 0x8000))); return e.mata(t)
        if s == 29 and t != 29:
            e('subu $%d, $29, $28' % t)
            if i.im: e('addiu $%d, $%d, %d' % (t, t, i.im))
            return e.mata(t)
        if t == 29 and s != 29: raro['sp= %08x' % a] += 1
        e('addiu $%d, $%d, %d' % (t, s, i.im)); return e.mata(t)
    if o in (10, 11):
        if W64(s): return lento(e, i, m)
        e('%s $%d, $%d, %d' % ('slti' if o == 10 else 'sltiu', t, s, i.im)); return e.mata(t)
    if o in (12, 13, 14):
        if o > 12 and n >> t & 1 and m >> s & 1 and s != t: 
            for k in (4, 8, 12): e('lw $at, %s' % som(s, k)); e('sw $at, %s' % som(t, k))
            e.tmp()
        e('%s $%d, $%d, 0x%x' % (('andi', 'ori', 'xori')[o - 12], t, s, w & 0xffff)); return e.mata(t)
    if o == 15: v = w & 0xffff; v -= 0x2000 if 0x2000 < v < 0x2200 else 0; e('lui $%d, 0x%x' % (t, SPR >> 16 if v == 0x7000 else v)); return e.mata(t)
    if o == 16: return e('move $%d, $0' % t) if s == 0 else None
    if o in MEMO:
        if t == 29 or t == 31 and o in (40, 41): raro['mem sp %08x' % a] += 1
        if t == 28: raro['mem gp %08x' % a] += 1
        if a in HWP:
            c = canal(i)      # órdenes al DMA de la memoria rápida: las tres primeras solo guardan un número y la espera nunca espera
            if c == 0xd400 and o == 35: e('move $%d, $0' % t); return e.mata(t)
            if c in (0xd410, 0xd420, 0xd480) and o == 43 and t not in (28, 29, 31): e('lui $at, %%hi(hw + 0x%x)' % c); e('sw $%d, %%lo(hw + 0x%x)($at)' % (t, c)); return e.tmp()
            if o == 43 and t not in (28, 29) and s not in (0, 28, 29):
                e.tmp(); e('sw $31, %d($28)' % TMP); e('sw $%d, %d($28)' % (t, HV)); e('addiu $at, $%d, %d' % (s, i.im)); e('jal hw_sw'); e('sw $at, %d($28)' % HA); e('lw $31, %d($28)' % TMP); return e.tmp()
            return lento(e, i, m)
        b = e.base(s, i.im)
        if t == 29 and o == 43 and '$at' not in b and '$1)' not in b: e('subu $at, $29, $28'); return e('sw $at, %s' % b)      # la pila se guarda como dirección de PS2
        if t == 29 and o == 43:      # sin mover $sp ni un instante: si justo hay una interrupción y $sp está fuera de la pila del hilo, la PSP mata al hilo
            x = next(y for y in (24, 25, 15, 14, 13) if y != e.A and y != s and '$%d)' % y not in b); e('sw $%d, %d($28)' % (x, TMP + 4)); e('subu $%d, $29, $28' % x); e('sw $%d, %s' % (x, b)); return e('lw $%d, %d($28)' % (x, TMP + 4))
        if t == 29 and o == 35: e('lw $at, %s' % b); e('addu $29, $at, $28'); return e.tmp()      # y al recuperarla vuelve a ser dirección de la PSP (arcos eléctricos de Hoven)
        e('%s $%d, %s' % (MEMO[o], t, b))
        if o < 40: e.mata(t)
        return
    if o == 39: b = e.base(s, i.im); e('lw $%d, %s' % (t, b)); e.mata(t); return e('sw $0, %s' % som(t, 4)) if n >> t & 1 else None
    if o in (49, 57): b = e.base(s, i.im); return e('%s $f%d, %s' % ('lwc1' if o == 49 else 'swc1', t, b))
    if o in (30, 55):
        if n >> t & 1 and o == 30: b = e.base(s, i.im); e('lv.q C%s0, %s' % (T0, b)); e('sv.q C%s0, %s' % (T0, som(t))); e('lw $%d, %s' % (t, b)); return e.mata(t)
        if n >> t & 1:
            x = next(y for y in (24, 25, 15, 14, 13) if y != e.A and y not in (s, t)); b = e.base(s, i.im); b2 = e.base(s, i.im + 4); e('lwc1 $f0, %s' % b2) if 0 else None
            e('sw $%d, %d($28)' % (x, TMP + 4)); e('lw $%d, %s' % (x, b2)); e('sw $%d, %s' % (x, som(t, 4))); e('lw $%d, %d($28)' % (x, TMP + 4)); e('lw $%d, %s' % (t, b)); return e.mata(t)
        b = e.base(s, i.im); e('lw $%d, %s' % (t, b)); return e.mata(t)
    if o == 31:
        if t == 0: b = e.base(s, i.im); e('vzero.q C%s0' % T0); return e('sv.q C%s0, %s' % (T0, b))
        if t in (29, 31, 28): raro['sq $%d %08x' % (t, a)] += 1
        completa(e, t, m); b = e.base(s, i.im); e('lv.q C%s0, %s' % (T0, som(t))); return e('sv.q C%s0, %s' % (T0, b))
    if o == 63:
        if t == 0: b = e.base(s, i.im); e('sw $0, %s' % b); return e('sw $0, %s' % e.base(s, i.im + 4))
        if t in (29, 31, 28): raro['sd $%d %08x' % (t, a)] += 1
        b = e.base(s, i.im); e('sw $%d, %s' % (t, b)); b = e.base(s, i.im + 4); x = next(y for y in (24, 25, 15, 14, 13) if y != e.A and y not in (s, t)); e('sw $%d, %d($28)' % (x, TMP + 4))
        e(('lw $%d, %s' % (x, som(t, 4))) if W64(t) else 'sra $%d, $%d, 31' % (x, t)); e('sw $%d, %s' % (x, b)); return e('lw $%d, %d($28)' % (x, TMP + 4))
    if o in (47, 51): return
    if o in (54, 62):
        b = e.base(s, i.im)
        if o == 54:
            if t == 0: return
            if t in FUERA: e('lv.q C%s0, %s' % (T0, b)); return e('sv.q C%s0, %d($28)' % (T0, VFM + 16 * t))
            return e('lv.q %s, %s' % (q(VC[t]), b))
        if w == 0xf9240000 and W(a - 4) == 0x21290040: e('cache 0x18, %s' % b)      # huesos: los 64 bytes se escriben enteros (la mitad aquí, el resto en el bucle siguiente); no hace falta leerlos antes de la memoria
        if t in FUERA: e('lv.q C%s0, %d($28)' % (T0, VFM + 16 * t)); return e('sv.q C%s0, %s' % (T0, b))
        return e('sv.q %s, %s' % (q(VC[t]), b))
    if o == 17:
        F = lambda x: '$f%d' % x; fd, fs, ft = h, d, t
        if s == 0: e('mfc1 $%d, $f%d' % (t, fs)); return e.mata(t)
        if s == 4: return e('mtc1 $%d, $f%d' % (t, fs))
        if s == 2: e('move $%d, $0' % t); return e.mata(t)
        if s == 6: return
        if s == 20: return e('cvt.s.w $f%d, $f%d' % (fd, fs))
        if s == 16:
            if f in (0, 1, 2, 3): 
                if f == 3:      # la PS2 no tiene infinitos: entre cero da el mayor número, con su signo (con infinito, luego infinito * 0 trababa las animaciones)
                    e('mfc1 $at, $f%d' % ft); e('ext $at, $at, 23, 8'); e('bne $at, $0, . + 36'); e('div.s $f%d, $f%d, $f%d' % (fd, fs, ft)); e('mfc1 $at, $f%d' % fd); e('srl $at, $at, 31'); e('sll $at, $at, 8'); e('xori $at, $at, 0x101'); e('sll $at, $at, 23'); e('nor $at, $at, $0'); e('mtc1 $at, $f%d' % fd)      # sin mirar cómo quedó escrito 0/0: el emulador y la consola lo escriben distinto
                    return e.tmp()
                if f == 1 and fs == ft: return e('mtc1 $0, $f%d' % fd)      # x - x es la forma del juego de poner cero; con basura en x la PSP daría NaN y trababa las animaciones
                e('%s.s $f%d, $f%d, $f%d' % (('add', 'sub', 'mul', 'div')[f], fd, fs, ft))
                if w == 0x46030842 and W(a + 4) in (0xA30A0052, 0xAF050068):      # avance de la animación (MobyProc): da vueltas hasta que la fracción baje de 1; con NaN, infinito o un número enorme no salía nunca (Flota de Drek)
                    e('mfc1 $at, $f1'); e('ext $at, $at, 23, 8'); e('sltiu $at, $at, 0x87'); e('bne $at, $0, . + 16'); e('nop'); e('mtc1 $0, $f1'); e('sw $24, %d($28)' % ANIM); e.tmp()
                return
            if f == 4: e('abs.s $f%d, $f%d' % (fd, ft)); return e('sqrt.s $f%d, $f%d' % (fd, fd))
            if f in (5, 6, 7): return e('%s.s $f%d, $f%d' % (('abs', 'mov', 'neg')[f - 5], fd, fs))
            if f == 36: return e('trunc.w.s $f%d, $f%d' % (fd, fs))
            if f in (50, 52, 54): return e('c.%s.s $f%d, $f%d' % ({50: 'eq', 52: 'lt', 54: 'le'}[f], fs, ft))
            if f == 48: return e('c.f.s $f%d, $f%d' % (fs, ft))
            # acumulador: con registros sueltos de la VFPU
            pasa = lambda x, S: (e('mfc1 $at, $f%d' % x), e('mtv $at, %s' % S)); e.tmp()
            if f in (40, 41): pasa(fs, 'S700'); pasa(ft, 'S701'); e('%s.s S702, S700, S701' % ('vmax' if f == 40 else 'vmin')); e('mfv $at, S702'); return e('mtc1 $at, $f%d' % fd)
            if f in (24, 25, 26, 28, 29, 30, 31): 
                pasa(fs, 'S700'); pasa(ft, 'S701'); A = '%d($28)' % QACC
                if f in (24, 25, 26): e('%s.s S702, S700, S701' % {24: 'vadd', 25: 'vsub', 26: 'vmul'}[f]); return e('sv.s S702, ' + A)
                e('vmul.s S702, S700, S701'); e('lv.s S703, ' + A); e('%s.s S702, S703, S702' % ('vadd' if f in (28, 30) else 'vsub'))
                if f >= 30: return e('sv.s S702, ' + A)
                e('mfv $at, S702'); return e('mtc1 $at, $f%d' % fd)
        return lento(e, i, m)
    if o == 18:
        if s >= 16:
            fn = w & 63
            if fn == 0x38:
                e('sw $31, %d($28)' % TMP); e('sw $1, %d($28)' % (TMP + 8)); e('jal vu0_%d' % (w >> 6 & 0x7fff)); e('nop'); e('lw $1, %d($28)' % (TMP + 8)); e('lw $31, %d($28)' % TMP); return e.tmp()
            x = vubaja(w) if fn >= 0x3c and ((w & 3) | (w >> 4 & 0x7c)) >= 0x30 else None if 0x30 <= fn < 0x3c else vuop(w)
            if x is None: return lento(e, i, m)
            for y in x: e(y)
            if a in macsrc: e('sv.q %s, %d($28)' % (q(ACC if fn >= 0x3c else VC[h]), MACV))
            return
        if s == 2 and d == 17:
            e('move $%d, $0' % t)
            for k in range(4): e('lw $at, %d($28)' % (MACV + 4 * k)); e('srl $at, $at, 31'); e('sll $%d, $%d, 1' % (t, t)); e('or $%d, $%d, $at' % (t, t))
            e('sll $%d, $%d, 4' % (t, t)); e.tmp(); return e.mata(t)
        if s == 1:
            if d == 0: pass
            if not n >> t & 1 and d not in FUERA: e('mfv $%d, S%s0' % (t, VC[d])); return e.mata(t)
            if d in FUERA: e('lv.q C%s0, %d($28)' % (T0, VFM + 16 * d)); c = T0
            else: c = VC[d]
            e('sv.q C%s0, %s' % (c, som(t))); e('mfv $%d, S%s0' % (t, c)); return e.mata(t)
        if s == 5:
            if d == 0: return
            c = VC.get(d, T0)
            if t == 0: e('vzero.q C%s0' % c)
            elif not m >> t & 1 and d not in FUERA: e('mtv $%d, S%s0' % (t, c)); e('sra $at, $%d, 31' % t); e.tmp(); e('mtv $at, S%s1' % c)
            else: completa(e, t, m); e('lv.q C%s0, %s' % (c, som(t)))
            return e('sv.q C%s0, %d($28)' % (c, VFM + 16 * d)) if d in FUERA else None
        return lento(e, i, m)
    if o == 28:
        if f == 0: e('madd $%d, $%d' % (s, t)); return (e('mflo $%d' % d), e.mata(d))[0] if d else None
    return lento(e, i, m)
HWP = {int(x, 16) for x in open('hw.txt').read().split()}

import os; MIGA = int(os.environ.get('MIGA', '0')); TRZ = []; TRAZAF = int(os.environ.get("TRAZAF", "0"), 16); TRAZA = int(os.environ.get('TRAZA', '0'), 16)
lab = lambda a: 'L_%x' % a
out = []; colas = []; ncola = 0
parches = {}
if len(sys.argv) > 6:
    for tr in re.split(r'^#@ ', open(sys.argv[6], encoding='utf8').read(), flags=re.M)[1:]:
        c, t = tr.split('\n', 1); c = c.split(); parches[int(c[0], 16)] = (int(c[1], 16), t)
# orden del código (work/ordena.sh): lo que corre en cada paso va junto y en el orden que menos vacía la caché; lo demás, aparte
ORDEN = [l.split() for l in open(os.environ['ORDEN'])] if os.environ.get('ORDEN') else []; CAL = {int(x[1], 16) for x in ORDEN if x[0] == 'b'}; FORD = [int(x[1], 16) for x in ORDEN if x[0] == 'f']; TROZOS = []; actual = None
if ORDEN:      # los tramos escritos a mano saltan a bloques vecinos: van siempre con lo de cada paso
    ob_ = sorted(bloques)
    for zz_x, (zz_y, zz_t) in parches.items():
        zz_k = max([zz_z for zz_z in ob_ if zz_z <= zz_x], default=zz_x); CAL.add(zz_k); CAL |= {zz_z for zz_z in ob_ if zz_x <= zz_z <= zz_y} | {int(zz_z, 16) for zz_z in re.findall(r'\bL_([0-9a-f]+)', zz_t)}
def destino(a): return lab(a) if a in bloques else 'no_traducida'
def cierra_bloque(e, s, h, nx, b):
    """salto con su hueco"""
    global ncola
    k, dst = salto(s); m = tip[s.a]; n = nd[s.a]
    leidos = set(efecto(s)[0]); e.lee1 = e.M and 1 in leidos
    hs = E(e.M, e.A); hs.at = e.at
    if h and h.w: emite(hs, h, nd_h(b))
    esch = set(efecto(h)[2]) if h else set(); hop = hs.out
    if k == 'jal' and (dst in RET or dst in ENV): dl = 'sust_%08x' % dst
    elif k in ('jal', 'j', 'b', 'bl', 'bal'):
        dl = destino(dst)
        if k in ('b', 'bl') and (func.get(dst) != func[b] or ORDEN and (dst in CAL) != (b in CAL)): dl2 = 'T_%d' % (len(colas) + ncola * 7 + 1000000); ncola += 1; dl2 = 'T_%d' % ncola; colas.append((dl2, [], dl, dst in CAL)); dl = dl2
    fcc = s.o in (17, 18)
    choca = bool(leidos & esch - {0}) or fcc and h and h.o == 17 and h.f >= 48
    if k in ('jal', 'jalr', 'jr', 'j', 'bal') or k == 'b' and not choca:
        W64 = [x for x in leidos if x and m >> x & 1]
        cond = None
        if k == 'b' and not fcc and W64:      # comparación de 64 bits: deja el resultado en $at
            for y in hop: e(y)
            hop = []; cond = compara64(e, s, m)
        if k in ('jr', 'jalr') and not (k == 'jr' and s.s == 31):
            if choca: raise SystemExit('jr choca %x' % s.a)
            for y in hop: e(y)
            hop = []; e('addu $at, $28, $%d' % s.s); e('lw $at, 0($at)'); e('jr $at' if k == 'jr' else 'jalr $at'); e('nop'); return
        if k == 'jr' and choca and 31 in esch: raise SystemExit('jr ra choca %x' % s.a)
        if h and h.o in (63, 31, 43) and h.t == 31 and k in ('jal', 'jalr'): raise SystemExit('ra en hueco %x' % s.a)
        if e.lee1 and not cond:
            for y in hop: e(y)
            hop = []; e('lw $1, %s' % som(1))
        uno_ = len(hop) == 1
        if not uno_:
            for y in hop: e(y)
        ult = e.out[-1] if e.out else ''
        if fcc and (ult.startswith('c.') ): e('nop')
        if k == 'jal': e('jal ' + dl)
        elif k == 'jr': e('jr $%d' % s.ret)
        elif k == 'j': e('j ' + dl)
        elif k == 'bal': raise SystemExit('bal')
        else: e(cond % dl if cond else condicion(s, dl))
        e(hop[0] if uno_ else 'nop'); return
    # likely, o el hueco pisa lo que lee la condición: el hueco va en una cola aparte
    W64 = [x for x in leidos if x and m >> x & 1]; cond = compara64(e, s, m) if W64 and not fcc else None
    if e.lee1 and not cond: e('lw $1, %s' % som(1)); e.at = None
    if e.out and e.out[-1].startswith('c.') and fcc: e('nop')
    if k == 'bl' and len(hop) == 1 and not cond and not e.lee1:
        e(condicion(s, dl).replace(' ', 'l ', 1)); e(hop[0]); return
    ncola += 1; c = 'K_%d' % ncola; e(cond % c if cond else condicion(s, c)); e('nop')
    colas.append((c, hs_de(e, h, b), dl, not h or visto[h.a // 4] * 50 >= PASOS))
    if k == 'b': 
        e2 = E(e.M, e.A); emite(e2, h, nd_h(b))
        for y in e2.out: e(y)
def hs_de(e, h, b):
    x = E(e.M, e.A)
    if h: emite(x, h, nd_h(b))
    return x.out
def nd_h(b): 
    l, s, h, nx = INF[b]; return nd[s.a]
def condicion(s, dl):
    if s.o == 1: return '%s $%d, %s' % ('bltz' if s.t in (0, 2) else 'bgez', s.s, dl)
    if s.o in (4, 5, 20, 21): return '%s $%d, $%d, %s' % ('beq' if s.o in (4, 20) else 'bne', s.s, s.t, dl)
    if s.o in (6, 7, 22, 23): return '%s $%d, %s' % ('blez' if s.o in (6, 22) else 'bgtz', s.s, dl)
    if s.o == 17: return '%s %s' % ('bc1f' if s.t in (0, 2) else 'bc1t', dl)
    return 'beq $0, $0, %s' % dl if s.t in (0, 2) else 'bne $0, $0, %s' % dl     # bc2
def compara64(e, s, m):
    e.tmp(); hi = lambda x: som(x, 4)
    if s.o == 1: 
        e('lw $at, %s' % hi(s.s)); return '%s $at, %%s' % ('bltz' if s.t in (0, 2) else 'bgez')
    if e.M and s.s == 1 and s.o in (6, 7, 22, 23): e('sw $24, %d($28)' % (TMP + 4)); e('lw $24, %s' % som(1)); e('sltu $24, $0, $24'); e('lw $at, %s' % hi(1)); e('or $at, $at, $24'); e('lw $24, %d($28)' % (TMP + 4)); return '%s $at, %%s' % ('blez' if s.o in (6, 22) else 'bgtz')
    if s.o in (6, 7, 22, 23):
        x = next(y for y in (24, 25, 15, 14, 13) if y != e.A and y != s.s); e('sw $%d, %d($28)' % (x, TMP + 4)); e('sltu $%d, $0, $%d' % (x, s.s)); e('lw $at, %s' % hi(s.s)); e('or $at, $at, $%d' % x); e('lw $%d, %d($28)' % (x, TMP + 4)); return '%s $at, %%s' % ('blez' if s.o in (6, 22) else 'bgtz')
    op = 'beq' if s.o in (4, 20) else 'bne'
    if e.M and 1 in (s.s, s.t):
        y = s.t if s.s == 1 else s.s; x = 24 if y != 24 else 25; z = 15
        e('sw $%d, %d($28)' % (x, TMP + 4)); e('sw $15, %d($28)' % (TMP + 8))
        if y == 15: raise SystemExit('compara $15')
        e('lw $%d, %s' % (x, som(1))); e('xor $%d, $%d, $%d' % (x, x, y)); e(('lw $at, %s' % hi(1)) if m >> 1 & 1 else 'lw $at, %s' % som(1))
        if not m >> 1 & 1: e('sra $at, $at, 31')
        e(('lw $15, %s' % hi(y)) if y and m >> y & 1 else 'sra $15, $%d, 31' % y); e('xor $at, $at, $15'); e('or $at, $at, $%d' % x); e('lw $%d, %d($28)' % (x, TMP + 4)); e('lw $15, %d($28)' % (TMP + 8)); return op + ' $at, $0, %s'
    if 0 in (s.s, s.t):
        x = s.s or s.t; e('lw $at, %s' % hi(x)); e('or $at, $at, $%d' % x); return op + ' $at, $0, %s'
    x = next(y for y in (24, 25, 15, 14, 13) if y != e.A and y not in (s.s, s.t)); e('sw $%d, %d($28)' % (x, TMP + 4))
    for z, reg in ((s.s, '$at'), (s.t, '$%d' % x)): e(('lw %s, %s' % (reg, hi(z))) if m >> z & 1 else 'sra %s, $%d, 31' % (reg, z))
    e('xor $at, $at, $%d' % x); e('xor $%d, $%d, $%d' % (x, s.s, s.t)); e('or $at, $at, $%d' % x); e('lw $%d, %d($28)' % (x, TMP + 4)); return op + ' $at, $0, %s'

salta_hasta = 0; ninst = 0; ncc = 0; PASOS = int(ORDEN[0][1]) if ORDEN else 1
def vacia(sig=None):   # saltos largos pendientes; si el bloque anterior sigue de largo, pasa por encima
    global ninst
    if colas and sig: out.extend(['\tj ' + lab(sig), '\tnop']); ninst += 2
    for c, x, dl, _ in colas: out.extend([c + ':'] + ['\t' + y for y in x] + ['\tj ' + dl, '\tnop']); ninst += len(x) + 2
    del colas[:]
for b in orden:
    l, s, h, nx = INF[b]
    if ORDEN: actual = [b, len(out), None, []]; TROZOS.append(actual); colas[:] = actual[3]; ncc = 0
    elif b in cs: vacia(b); ncc = 0
    if b in cs: out.append('\t.balign 16\n\t.globl F_%x\nF_%x:' % (b, b))
    if os.environ.get('MIRA') and b in (0x254218, 0x251e30):      # solo para pruebas: guarda el primer objeto con la cabecera o la animación fuera de la memoria
        def ma(op, r, k): return '\tlui $1, %%hi(mira+%d)\n\t%s $%d, %%lo(mira+%d)($1)' % (k, op, r, k)
        out.append('\n'.join([ma('sw', 24, 16), ma('sw', 25, 20), '\taddu $24, $28, $4\n\tlw $25, 36($24)\n\tsrl $1, $25, 25\n\tbnez $1, 7f\n\tnop\n\tlbu $24, 0x52($24)\n\tsll $24, $24, 2\n\taddu $25, $28, $25\n\taddu $25, $25, $24\n\tlw $24, 0x48($25)\n\tsrl $1, $24, 25\n\tbeqz $1, 8f\n\tnop\n7:',
            ma('lw', 24, 0), '\tbnez $24, 8f\n\tnop', ma('sw', 4, 0), ma('sw', 31, 4), '8:', ma('lw', 24, 16), ma('lw', 25, 20)]))
    out.append(lab(b) + ':')
    if os.environ.get('MIRA') and b in (0x265914, 0x265920):      # y qué objeto se estaba actualizando cuando se dañó s0
        out.append('\tlui $1, %hi(mira+24)\n\tsw $16, %lo(mira+24)($1)' if b == 0x265914 else '\tandi $1, $16, 255\n\tbeqz $1, 7f\n\tnop\n\tlui $1, %hi(mira+24)\n\tlw $1, %lo(mira+24)($1)\n\tlui $2, %hi(mira+28)\n\tsw $1, %lo(mira+28)($2)\n7:')
    if os.environ.get('MIRA') and b == 0x251e28: out.append('\n'.join('\tlui $1, %%hi(mira+%d)\n\tsw $%d, %%lo(mira+%d)($1)' % (32 + 4 * k, r, 32 + 4 * k) for k, r in enumerate((15, 24, 11, 12, 2, 4))))      # objeto que no estaba en su celda
    if b < salta_hasta: continue
    e = E(func[b] in modoM, aux[func[b]]); cortado = False
    if TRAZA and b not in parches and (b in cs if TRAZA == 1 else TRAZA <= b < TRAZAF if TRAZAF else func[b] == TRAZA): TRZ.append(b); e('sw $31, %d($28)' % (-0x28E0)); e('lui $31, 0x%x' % (b >> 16)); e('ori $31, $31, 0x%x' % (b & 0xffff)); e('sw $31, %d($28)' % (-0x28DC)); e('jal traza_asm'); e('nop'); e('lw $31, %d($28)' % (-0x28E0))
    if MIGA == 1 or MIGA == 2 and func[b] == b: e('lui $at, 0x%x' % (b >> 16)); e('ori $at, $at, 0x%x' % (b & 0xffff)); e('sw $at, %d($28)' % (-0x28DC))      # último bloque, para el diagnóstico
    medio = 0
    for a in ([b] if b in parches and parches[b][0] != b and parches[b][0] in bloques else l):     # un parche puede empezar justo en un salto
        if a < medio: continue
        if a in parches: 
            hasta, t = parches[a]; e.out += [x.strip() for x in t.strip().split('\n')]
            if hasta == a: e.at = None; emite(e, ins[a], nd[a]); continue      # tramo que va delante del original
            if hasta not in bloques: e.at = None; medio = hasta; continue      # termina a mitad del bloque: sigue desde ahí
            salta_hasta = hasta; cortado = True; break
        emite(e, ins[a], nd[a])
    if not cortado:
        if s and s.a in parches: raise SystemExit('parche en salto')
        if s: cierra_bloque(e, s, h, nx, b)
        if s and h and h.a in lideres and salto(s)[0] in ('b', 'bl') : pass
        if nx not in bloques and (not s or salto(s)[0] in ('b', 'bl', 'jal', 'jalr')): e('j no_traducida'); e('nop')
        elif (h is not None and h.a in lideres) and (not s or salto(s)[0] in ('b', 'bl', 'jal', 'jalr')): e('j ' + lab(nx)); e('nop')   # el hueco es también destino de otro salto
    au = '$%d' % aux[func[b]]; out += ['\t' + x.replace('$at', au) for x in e.out]; ninst += len(e.out)
    colas[ncc:] = [(c, [y.replace('$at', au) for y in x], dl, z) for c, x, dl, z in colas[ncc:]]; ncc = len(colas)
    if ORDEN: actual[3] = list(colas); colas[:] = []
if ORDEN:
    zz_tx = {}; sig_ = {}; pc_ = {}
    for zz_i, (zz_b, zz_ini, zz__, zz_q) in enumerate(TROZOS):
        zz_fin = TROZOS[zz_i + 1][1] if zz_i + 1 < len(TROZOS) else len(out); zz_tx[zz_b] = [zz_y for zz_z in out[zz_ini:zz_fin] for zz_y in zz_z.split('\n')]; sig_[zz_b] = TROZOS[zz_i + 1][0] if zz_i + 1 < len(TROZOS) else None; pc_[zz_b] = zz_q
    fun_ = {}; f_ = None
    for zz_b, *zz__ in TROZOS:
        if zz_b in cs: f_ = zz_b
        fun_.setdefault(f_, []).append(zz_b)
    zz_nuevo = []; zz_tam = lambda zz_L: sum(1 for zz_y in zz_L if zz_y[:1] == '\t' and zz_y[1:2] != '.')
    def zz_cola(zz_q): return [zz_y for zz_c, zz_x, zz_dl, zz__ in zz_q for zz_y in [zz_c + ':'] + ['\t' + zz_z for zz_z in zz_x] + ['\tj ' + zz_dl, '\tnop']]
    def zz_pon(zz_L):
        zz_o = []
        for zz_i, zz_b in enumerate(zz_L):
            zz_o += zz_tx[zz_b]; zz_u = [zz_y.strip() for zz_y in zz_tx[zz_b] if zz_y[:1] == '\t' and zz_y[1:2] != '.']
            if len(zz_u) > 1 and zz_u[-2].split()[0] in ('j', 'jr'): continue
            if sig_[zz_b] is not None and (zz_i + 1 == len(zz_L) or zz_L[zz_i + 1] != sig_[zz_b]): zz_o += ['\tj ' + lab(sig_[zz_b]), '\tnop']
        return zz_o
    zz_lej = []; zz_lejt = 0; vistas = set()
    def suelta():
        global zz_lej, zz_lejt
        zz_nuevo.extend(zz_cola(zz_lej)); zz_lej = []; zz_lejt = 0
    for zz_f in FORD + [zz_f for zz_f in fun_ if zz_f not in set(FORD)]:
        zz_L = [zz_b for zz_b in fun_.get(zz_f, ()) if zz_b in CAL]
        if not zz_L or zz_f in vistas: continue
        vistas.add(zz_f); zz_q = [zz_x for zz_b in zz_L for zz_x in pc_[zz_b]]; zz_o = zz_pon(zz_L) + zz_cola([zz_x for zz_x in zz_q if zz_x[3]]); zz_lej += [zz_x for zz_x in zz_q if not zz_x[3]]; zz_t_ = zz_tam(zz_o)
        if zz_lejt + zz_t_ + zz_tam(zz_cola(zz_lej)) > 26000: suelta()        # los saltos cortos llegan a 32768 instrucciones
        zz_nuevo.append('\t.balign 16'); zz_nuevo += zz_o; zz_lejt += zz_t_
    suelta(); zz_ncal = zz_tam(zz_nuevo)
    for zz_f in fun_:
        zz_L = [zz_b for zz_b in fun_[zz_f] if zz_b not in CAL]
        if zz_L: zz_nuevo += zz_pon(zz_L) + zz_cola([zz_x for zz_b in zz_L for zz_x in pc_[zz_b]])
    out[:] = zz_nuevo; ninst = zz_tam(zz_nuevo); print('codigo de cada paso %d B de %d B' % (zz_ncal * 4, ninst * 4))
else: vacia()

# ---- programas de VU0 ----
vum = open(sys.argv[4], 'rb').read(); hechos = set(); pend = sorted({ins[a].w >> 6 & 0x7fff for a in ins if ins[a].o == 18 and ins[a].s >= 16 and ins[a].f == 0x38}); nvu = 0
def micro(ini):
    """Línea recta hasta el bit E o un `jr`; los `bal` son llamadas. Las sumas de comprobación de ceros (FMOR) se resuelven a mano."""
    o = ['vu0_%d:' % ini, 'sw $31, %d($28)' % (TMP + 16 + 4 * (ini % 7)) if ini == 419 else 'nop']; a = ini; dest = set(); vis = []
    subs = set(); fmor = {}
    while True:
        lo, up = struct.unpack_from('<II', vum, a * 8); vis.append((a, lo, up)); c = lo >> 25
        if vis[-2:-1] and vis[-2][2] >> 30 & 1 and not vis[-2][2] >> 31 == 9: break
        if len(vis) > 1 and vis[-2][1] >> 25 == 0x24 and not vis[-2][2] >> 31: break
        a += 1
        if a > 511: break
    im = lambda lo: ((lo & 0x3ff) - (lo & 0x400))
    for a, lo, up in vis:
        if lo >> 25 == 0x29 and not up >> 31: dest.add(a + 1 + im(lo))
    # retrasa un salto una instrucción
    pend_s = None; mask = {}
    for a, lo, up in vis:
        if a in dest: o.append('V_%d_%d:' % (ini, a))
        c = lo >> 25; fin_ = up >> 30 & 1; u = vuop(up & 0x01ffffff | 0x4a000000)
        if u is None: raise SystemExit('micro %d %d' % (ini, a))
        low = []
        if up >> 31: low = ['lui $1, 0x%x' % (lo >> 16), 'ori $1, $1, 0x%x' % (lo & 0xffff), 'mtv $1, S731']
        elif lo in (0, 0x8000033c) : pass
        elif c == 0x40 and (lo & 63) >= 0x3c: low = vubaja(lo) or []
        elif c == 0x08: mask[lo >> 16 & 31] = lo & 0x7ff
        elif c in (0x1b,) or c == 0x40: pass
        elif c == 0x21: subs.add(a + 1 + im(lo)); prox = ['jal vu0s_%d' % (a + 1 + im(lo)), 'nop']
        elif c == 0x24: prox = ['jr $31', 'nop']
        elif c == 0x29:
            eje = {8: 0, 4: 1, 2: 2}[mask[lo >> 11 & 31]] if mask.get(lo >> 11 & 31) else {8: 0, 4: 1, 2: 2}[mask[lo >> 16 & 31]]
            # la marca de cero de vf31.eje (escrito por el programa y guardado en memoria)
            u = u + ['mfv $1, S%s%d' % (VC[31], eje), 'sll $1, $1, 1']; prox = ['beq $1, $0, V_%d_%d' % (ini, a + 1 + im(lo)), 'nop']
        else: raise SystemExit('micro bajo %d %08x' % (a, lo))
        # la mitad baja lee antes que la alta escriba; aquí los MOVE/MR32 usan vf0, que no cambia
        o += low + u if not up >> 31 else u + low
        if pend_s: o += pend_s
        pend_s = prox if not up >> 31 and lo >> 25 in (0x21, 0x24, 0x29) and lo not in (0, 0x8000033c) else None
    if ini == 419: o.append('lw $31, %d($28)' % (TMP + 16 + 4 * (ini % 7)))
    o += ['jr $31', 'nop']
    return o, subs
usados = {400, 402, 419}
for p in pend:
    if p not in usados: out += ['vu0_%d:' % p, '\tj no_traducida', '\tnop']
hechas = set()
import hashlib, vu_mano
if hashlib.md5(vum).hexdigest()[:8] == vu_mano.MD5_VUM: out += vu_mano.TEXTO; usados = set()      # escritos a mano
for p in sorted(usados):
    x, subs = micro(p); out += ['\t.balign 16'] + ['\t' + y if not y.endswith(':') else y for y in x]
    for z in subs - hechas:
        hechas.add(z); y, _ = micro(z); y[0] = 'vu0s_%d:' % z; out += [('\t' + k if not k.endswith(':') else k) for k in y]

with open(sys.argv[5], 'w', newline='\n') as f:
    f.write('\t.set noreorder\n\t.set noat\n\t.set nomacro\n\t.set BASE_PS2, 0x%x\n\t.text\n' % B + '\n'.join(out) + '\n\t.data\n\t.balign 16\n\t.globl tabla_saltos\ntabla_saltos:\n')
    for b in orden:
        if b in cs or b in apunta: f.write('\t.word 0x%x, %s\n' % (b, lab(b)))
    falta = [b for b in inicios if en_txt(b) and b not in bloques]
    for b in inicios:      # llamadas por puntero a lo que no se tradujo: aviso en vez de saltar a código de PS2
        if en_txt(b) and b not in bloques: f.write('\t.word 0x%x, nt_%x\n' % (b, b))
    f.write('\t.word 0, 0\n\t.text\n' + ''.join(('nt_%x: lui $1, 0x%x\n\tj '+('se_salta' if os.environ.get('MUERTE') else 'no_traducida')+'\n\tori $1, $1, 0x%x\n') % (b, b >> 16, b & 0xffff) for b in falta))
print('modo M', ' '.join('%x' % f for f in sorted(modoM)))
print('funciones', len(conj), 'instrucciones PS2', len(ins), 'PSP', ninst)
c = Counter()
for a in lentos:
    if visto[a // 4]: c[a] = int(visto[a // 4])
print('lentas por cuadro %.0f en %d sitios' % (sum(c.values()) / 900, len(c)))
open('lentos.txt', 'w').write('\n'.join('%x %.1f' % (a, x / 900) for a, x in c.most_common()))
for k, x in raro.most_common(40): print(k, x, visto[int(k.split()[-1], 16) // 4] / 900 if re.search(r'[0-9a-f]{8}$', k) else '')

if TRAZA: open('traza.pcs', 'w').write('\n'.join('%x' % x for x in TRZ)); open('traza.map', 'w').write('\n'.join('%d %s' % (k, -1 if k in FUERA else VC[k]) for k in range(1, 32)))
