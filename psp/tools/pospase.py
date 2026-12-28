#!/usr/bin/env python3
"""pospase.py entrada.s salida.s : repasa el ensamblador que deja traduce.py sin cambiar lo que hace.

  1. Borra cuentas y escrituras que nadie lee: registros enteros, sombra (los 96 bits altos) y temporales delante de B. Mira todo el programa a la vez.
  2. Quita cargas y guardados de temporales cuando el valor ya está en el registro o en la memoria.
  3. Acorta saltos que caen en otro salto y llena los huecos (`nop` tras un salto) con una instrucción anterior o con la primera del destino.
  4. Mete en el lugar de la llamada las funciones de hasta 4 instrucciones y resuelve al traducir las direcciones constantes.

Tercer argumento, partes a usar (todas si falta): i mete, c constantes, m muertas, r reenvía, h huecos.
Supone lo mismo que el traductor: el código solo lee la sombra con `N($28)`, y lo que se llama por puntero está en `tabla_saltos`."""
import sys, re
from collections import defaultdict, Counter
S0, SN = -0x3000, 512                                  # palabras de -0x3000 a -0x2801 delante de B
bit = lambda k: 1 << 32 + k
GPR = (1 << 32) - 2; SL = ((1 << SN) - 1) << 32; TODO = GPR | SL
SOMB = ((1 << 128) - 1) << 32; RESTO = SL & ~SOMB
# lo llamado por puntero solo recibe al día la parte alta de los registros que se conservan (igual que en traduce.py)
SALVA = sum(15 << 32 + 4 * r for r in (16, 17, 18, 19, 20, 21, 22, 23, 30, 31))
# lo que puede esperar quien llama desde C (llama_ps2 guarda lo suyo; se dejan igual el resultado y los registros que se conservan)
CRET = sum(1 << r for r in (2, 3, 16, 17, 18, 19, 20, 21, 22, 23, 28, 29, 30, 31))
D1 = set('lw lh lb lbu lhu addu addiu sra move lui ori sll subu or srl andi ext slt xori slti mflo nor and sltu sltiu xor sllv mfhi srlv min max srav seh seb mfc1 mfv'.split())
DU = {'movn', 'movz', 'ins', 'lwl', 'lwr'}
MEMR = {'lw': 1, 'lwc1': 1, 'lv.s': 1, 'lv.q': 4}; MEMW = {'sw': 1, 'swc1': 1, 'sv.s': 1, 'sv.q': 4}
OTROS = {'lh', 'lb', 'lbu', 'lhu', 'lwl', 'lwr', 'sb', 'sh', 'swl', 'swr'}
COND = {'beq', 'bne', 'blez', 'bgtz', 'bltz', 'bgez', 'bc1f', 'bc1t', 'beqz', 'bnez'}; LIK = {'bnel', 'beql', 'bc1tl', 'bc1fl', 'bltzl', 'bgtzl', 'bgezl', 'blezl', 'beqzl', 'bnezl'}
SALTO = COND | LIK | {'j', 'jal', 'jr', 'jalr'}
FP = re.compile(r'^(v\w*\.\w|mtv|mfv|lv\.[sq]|sv\.[sq]|\w+\.[sw]|c\.\w+\.s|cvt\.s\.w|trunc\.w\.s|mtc1|mfc1|lwc1|swc1)$')
OTRAS_OK = {'nop', 'mult', 'multu', 'div', 'divu', 'madd', 'mtlo', 'mthi', 'sw', 'sh', 'sb', 'swl', 'swr', '.word', 'cache'}
class In:
    __slots__ = 'op a u d mr mw t'.split()
    def __init__(x, t):
        x.t = t; p = t.split(None, 1); x.op = p[0]; x.a = [y.strip() for y in p[1].split(',')] if len(p) > 1 else []; u = d = 0; x.mr = x.mw = 0
        op = x.op; rs = []
        if op == '.word': x.u = x.d = 0; return
        for y in x.a:
            m = re.search(r'\$(\d+)\)?$', y); rs.append(int(m[1]) if m else None)
        if op in D1:
            d = 1 << rs[0]
            for r in rs[1:]: u |= 1 << r if r is not None else 0
        else:
            for r in rs: u |= 1 << r if r is not None else 0
            if op in DU: d = 1 << rs[0]
            elif op in ('jal', 'jalr'): d = 1 << 31; 
            elif op not in SALTO and op not in OTRAS_OK and not FP.match(op): raise SystemExit('no conozco ' + t)
        if op == 'jalr' and len(rs) == 2: u = 1 << rs[1]
        if x.a and x.a[-1].endswith('($28)'):
            m = re.match(r'^(-?\d+)\(\$28\)$', x.a[-1])
            if m and S0 <= int(m[1]) < S0 + 4 * SN:
                k = int(m[1]) - S0 >> 2; n = MEMR.get(op) or MEMW.get(op) or 1; b = ((1 << n) - 1) << 32 + k
                if op in MEMW: d |= b; x.mw = b
                elif op in MEMR: u |= b; x.mr = b
                else: u |= b
        elif x.a and re.search(r'\)$', x.a[-1]) and op not in SALTO: pass
        x.u = u & ~1; x.d = d & ~1
NOP = In('nop')
BASE = 0x8c00000
def lee(f):
    global BASE
    P = []; tab = []; dat = 0
    for l in open(f):
        s = l.strip()
        if not s: continue
        if s.startswith('.set BASE_PS2'): BASE = int(s.split(',')[1], 0)
        if s.startswith('.data'): dat = 1
        if dat:
            m = re.match(r'\.word 0x([0-9a-f]+), (\w+)$', s)
            if m: tab.append(m[2])
            P.append(('d', l.rstrip('\n'))); continue
        s = s.split('#')[0].rstrip()
        m = re.match(r'([\w$]+):$', s)
        if m: P.append(('l', m[1]))
        elif s[0] == '.' and not s.startswith('.word'): P.append(('d', l.rstrip('\n')))
        elif s: P.append(('i', In(s)))
    # `. + N` pasa a ser una etiqueta
    pon = defaultdict(list); n = 0
    for i, (k, x) in enumerate(P):
        if k == 'i' and x.a and x.a[-1].startswith('. +'):
            c = int(x.a[-1][3:]) // 4; j = i
            while c: 
                j += 1; c -= P[j][0] == 'i'
            e = 'Q_%d' % n; n += 1; pon[j].append(e); x.a[-1] = e; x.t = x.op + ' ' + ', '.join(x.a)
    if pon:
        Q = []
        for i, y in enumerate(P):
            for e in pon.get(i, ()): Q.append(('l', e))
            Q.append(y)
        P = Q
    return P, tab
class Prog:
    """bloques: [etiquetas], cuerpo, salto, hueco, siguiente"""
    def __init__(g, P, tab): g.tab = set(tab); g.haz(P)
    def haz(g, P):
        g.B = []; g.et = {}; cur = None; i = 0; cab = []
        def nuevo():
            nonlocal cur
            cur = dict(c=[], s=None, h=None, pre=[]); g.B.append(cur)
        nuevo(); datos = []; 
        while i < len(P):
            k, x = P[i]
            if k == 'l':
                if cur['c'] or cur['s']: nuevo()
                cur['pre'].append(x + ':'); g.et[x] = len(g.B) - 1
            elif k == 'd':
                if cur['c'] or cur['s']: nuevo()
                cur['pre'].append(x)
            else:
                if cur['s']: nuevo()
                if x.op in SALTO:
                    if P[i + 1][0] != 'i' or P[i + 1][1].op in SALTO: raise SystemExit('hueco raro: ' + x.t)
                    cur['s'] = x; cur['h'] = P[i + 1][1]; i += 1
                else: cur['c'].append(x)
            i += 1
        # función de PS2 de cada bloque, para los saltos por tabla
        import bisect
        F = sorted(int(e[2:], 16) for e in g.et if e.startswith('F_')); g.tf = defaultdict(set)
        fd = lambda e: F[max(0, bisect.bisect_right(F, int(e[2:], 16)) - 1)]
        for e in g.tab:
            if e.startswith('L_') and e in g.et and 'F_' + e[2:] not in g.et: g.tf[fd(e)].add(g.et[e])
        f = None; g.fu = []
        for b in g.B:
            for p in b['pre']:
                if p[:2] in ('L_', 'F_') and p[-1] == ':': f = fd(p[:-1])
            g.fu.append(f)
        # rutinas a mano que guardan `ra` en otro registro y vuelven con él
        # (los saltos por tabla usan siempre $25: un número de los datos que coincide con una etiqueta no hace tabla)
        gra = {(f, x.a[0]) for b, f in zip(g.B, g.fu) for x in b['c'] + [b['h'] or NOP] if len(x.a) > 1 and x.a[1] == '$31' and (x.op == 'move' or x.op == 'addiu' and x.a[2] == '0')}
        for i, (b, f) in enumerate(zip(g.B, g.fu)):
            b['ret'] = bool(b['s'] and b['s'].op == 'jr' and (b['s'].a[0] == '$31' or (b['s'].a[0] != '$25' or not g.tf.get(f)) and (f, b['s'].a[0]) in gra))
            if b['s'] and b['s'].op == 'jr' and not b['ret'] and not g.tf.get(f): print('vuelta desconocida', '%x' % (f or 0), b['s'].t)
        g.punt = {g.et[e] for e in g.tab if e in g.et and 'F_' + e[2:] in g.et}
    def lineas(g):
        for b in g.B:
            for p in b['pre']: yield p if p[-1] == ':' or p[0] in '\t.' else '\t' + p
            for x in b['c']: yield '\t' + x.t
            if b['s']: yield '\t' + b['s'].t; yield '\t' + b['h'].t
    def externo(g, i):
        """qué lee lo que está fuera del texto traducido"""
        s = g.B[i]['s']; t = s.a[0]
        if t == 'hw_sw' or t.startswith('sust_') or t in ('no_traducida', 'se_salta'): return GPR | RESTO
        if t == 'lento_asm':
            z = g.B[i]['h'].a[0]; hi = lo = None      # el hueco guarda la instrucción que se interpreta, armada con lui y ori
            for x in g.B[i]['c'][-6:]:
                if x.op == 'lui' and x.a[0] == z: hi = int(x.a[1], 0); lo = None
                elif x.op == 'ori' and x.a[0] == x.a[1] == z: lo = int(x.a[2], 0)
            if hi is not None and lo is not None:
                w = hi << 16 | lo; m = 0
                esc = 0      # el traductor deja al día justo antes cada registro que la instrucción lee (`completa`)
                for x in g.B[i]['c']: esc |= x.mw
                for r in (w >> 21 & 31, w >> 16 & 31, w >> 11 & 31):
                    if r in (1, 29) or esc >> 32 + 4 * r & 1: m |= 15 << 32 + 4 * r
                return GPR | RESTO | m
            print('lento sin instrucción a la vista', g.B[i]['h'].t, [x.t for x in g.B[i]['c'][-4:]])
            return TODO
        if t not in ('lento_asm', 'V') and not t.startswith('$'): print('fuera del texto', s.t)
        return TODO
    def vivos(g):
        n = len(g.B); G = [0] * n; K = [TODO] * n
        gen = []; 
        for b in g.B:
            u = 0; d = 0
            for x in b['c']: u |= x.u & ~d; d |= x.d
            gen.append((u, d))
        dest = []; dep = defaultdict(set)
        for i, b in enumerate(g.B):
            s = b['s']; t = None
            if s:
                if s.op in ('jr', 'jalr'): t = None
                else: t = g.et.get(s.a[-1])
                if t is not None: dep[t].add(i)
                if s.op == 'jr' and not b['ret']:
                    for y in g.tf.get(g.fu[i], ()): dep[y].add(i)
            if i + 1 < n: dep[i + 1].add(i)
            dest.append(t)
        PU = [0]; jal = [i for i, b in enumerate(g.B) if b['s'] and b['s'].op == 'jalr']
        def nx(i): return (G[i + 1], K[i + 1]) if i + 1 < n else (TODO, 0)
        def cola(i):      # función (G, K) desde el salto
            b = g.B[i]; s = b['s']; h = b['h']; t = dest[i]
            if not s: return nx(i)
            if s.op in COND:
                a = (G[t], K[t]) if t is not None else (TODO, 0); q = nx(i); r = a[0] | q[0], a[1] & q[1]
            elif s.op in LIK:
                a = (G[t], K[t]) if t is not None else (TODO, 0); q = nx(i); a = h.u | a[0] & ~h.d, a[1] | h.d; return s.u | a[0] | q[0], a[1] & q[1]
            elif s.op == 'j': r = (G[t], K[t]) if t is not None else (g.externo(i), 0)
            elif s.op == 'jal':
                a = (G[t], K[t]) if t is not None else (g.externo(i), 0); q = nx(i); r = a[0] | q[0] & ~a[1], a[1] | q[1]
            elif s.op == 'jalr': q = nx(i); a = GPR | RESTO | PU[0] & SALVA; r = a | q[0], q[1]
            elif b['ret']: r = 0, 0
            else:
                T = g.tf.get(g.fu[i]); r = (TODO, 0)
                if T:
                    x, y = 0, TODO
                    for z in T: x |= G[z]; y &= K[z]
                    r = x, y
            r = h.u | r[0] & ~h.d, r[1] | h.d
            return s.u | r[0] & ~s.d if s.op in ('jal', 'jalr') else s.u | r[0], r[1] | s.d
        W = list(range(n)); en = bytearray([1]) * n; vueltas = 0
        while W:
            i = W.pop(); en[i] = 0; a, k = cola(i); u, d = gen[i]; a = u | a & ~d; k |= d; k &= ~a if 0 else TODO; vueltas += 1
            if a != G[i] or k != K[i]:
                G[i] = a; K[i] = k
                for y in dep[i]:
                    if not en[y]: en[y] = 1; W.append(y)
                if i in g.punt and a & SL & ~PU[0]:
                    PU[0] |= a & SL
                    for y in jal:
                        if not en[y]: en[y] = 1; W.append(y)
        # lo que está vivo cuando vuelve cada función
        X = [None] * n; W = []
        def pon(i, x):
            if X[i] is None: X[i] = x; W.append(i)
            elif x & ~X[i]: X[i] |= x; W.append(i)
        for y in g.punt: pon(y, CRET)
        PX = 0
        while W:
            i = W.pop(); x = X[i]; b = g.B[i]; s = b['s']; t = dest[i]
            if not s or s.op in COND or s.op in LIK or s.op in ('jal', 'jalr'):
                if i + 1 < n: pon(i + 1, x)
            if s and (s.op in COND or s.op in LIK or s.op == 'j') and t is not None: pon(t, x)
            if s and s.op in ('jal', 'jalr') and i + 1 < n:
                v = G[i + 1] | x & ~K[i + 1]
                if s.op == 'jal':
                    if t is not None: pon(t, v)
                elif v & ~PX:
                    PX |= v
                    for y in g.punt: pon(y, PX | CRET)
            if s and s.op == 'jr' and not b['ret']:
                for y in g.tf.get(g.fu[i], ()): pon(y, x)
        g.G, g.K, g.X, g.dest, g.PU = G, K, X, dest, PU[0]
        g.en = lambda i: TODO if i >= n or X[i] is None else G[i] | X[i] & ~K[i]
        g.PX = PX
        return vueltas
    def tras_salto(g, i):
        """vivo justo después del hueco (h) y antes del salto"""
        b = g.B[i]; s = b['s']; t = g.dest[i]; x = g.X[i]
        if x is None: return TODO, TODO
        nx = g.en(i + 1)
        if not s: return nx, nx
        tt = g.en(t) if t is not None else g.externo(i) | x if s.op == 'j' else TODO
        if s.op in COND: r = tt | nx
        elif s.op in LIK: return tt, s.u | nx | s_(b['h'], tt)
        elif s.op == 'j': r = tt
        elif s.op == 'jal':
            a, k = (g.G[t], g.K[t]) if t is not None else (g.externo(i), 0); r = a | nx & ~k
        elif s.op == 'jalr': r = GPR | RESTO | g.PU & SALVA | nx
        elif b['ret']: r = x
        else:
            T = g.tf.get(g.fu[i]); r = 0
            for z in T or (): r |= g.en(z)
            if not T: r = TODO
        return r, (s.u | s_(b['h'], r) & ~(s.d)) if s.op in ('jal', 'jalr') else s.u | s_(b['h'], r)
def s_(h, r): return h.u | r & ~h.d
def quitable(x):
    return x.op in D1 | DU or x.op in MEMW and x.mw
import os
LIM = [int(x) for x in os.environ.get('LIM', '0 99999999').split()]
def muertas(g):
    q = Counter()
    for i, b in enumerate(g.B):
        if g.X[i] is None or not LIM[0] <= i < LIM[1]: continue
        dh, v = g.tras_salto(i); s = b['s']
        if s and b['h'].op != 'nop' and quitable(b['h']) and not b['h'].d & (dh | 1 << 28 | 1 << 29 | 1 << 31): 
            b['h'] = NOP; q['hueco'] += 1; dh, v = g.tras_salto(i)
        o = []
        for x in reversed(b['c']):
            if quitable(x) and not x.d & (v | 1 << 28 | 1 << 29) and x.d | x.mw: q[x.op] += 1; continue
            if x.op == 'move' and x.a[0] == x.a[1]: continue
            v = s_(x, v); o.append(x)
        b['c'] = o[::-1]
    return q
def reenvia(g):
    """dentro de un bloque: guardar lo que ya está guardado, cargar lo que ya está en un registro"""
    q = Counter()
    for b in g.B:
        en = {}; o = []      # palabra -> registros que tienen su valor
        for x in b['c']:
            if x.op in ('sw', 'lw') and (x.mr or x.mw):
                k = x.mr or x.mw; r = int(x.a[0][1:]); t = en.get(k, set())
                if x.op == 'sw':
                    if r in t: q['sw'] += 1; continue
                    if r == 0: en[k] = {0}
                    else: en[k] = {r} | {0} & set()
                    o.append(x); continue
                if r in t: q['lw'] += 1; continue
                if t: x = In('move $%d, $%d' % (r, min(t))); q['mueve'] += 1
                for z in en.values(): z.discard(r)
                en.setdefault(k, set()).add(r); o.append(x); continue
            if x.op == 'move':
                d_, s1 = int(x.a[0][1:]), int(x.a[1][1:])
                for z in en.values():
                    z.discard(d_)
                    if s1 in z: z.add(d_)
                o.append(x); continue
            for r in range(1, 32):
                if x.d >> r & 1:
                    for z in en.values(): z.discard(r)
            if x.mw:
                for k in list(en):
                    if k & x.mw: del en[k]
            o.append(x)
        b['c'] = o
    return q
MEM = {'lw', 'lh', 'lb', 'lbu', 'lhu', 'sw', 'sh', 'sb', 'lwc1', 'swc1'}
MOV = {'addu', 'addiu', 'sra', 'move', 'lui', 'ori', 'sll', 'subu', 'or', 'srl', 'andi', 'ext', 'slt', 'xori', 'slti', 'nor', 'and', 'sltu', 'sltiu', 'xor', 'sllv', 'srlv', 'srav', 'min', 'max', 'seh', 'ins', 'movn', 'movz', 'mov.s'} | MEM
# nada de cuentas de la FPU: su resultado tarda y conviene que quede algo entre ellas y quien lo usa
fr = lambda x: set(re.findall(r'\$f\d+', x.t))
def huecos(g):
    q = Counter(); vivo = {}
    for i, b in enumerate(g.B):
        s = b['s']
        if not s or b['h'].op != 'nop' or s.op in LIK: continue
        c = b['c']; bl = False; U = s.u | s.d; D = s.d; mem = False; sto = False; F = set(); ok = None
        if s.op in ('jal', 'jalr', 'jr'): U |= 1 << 31; D |= 1 << 31
        for j in range(len(c) - 1, max(-1, len(c) - 9), -1):
            x = c[j]
            if s.op.startswith('bc1') and x.op.startswith('c.'): break      # tiene que quedar una instrucción entre la comparación y el salto
            if x.op in MOV and not (x.d & (U | D)) and not (x.u & D) and not (x.op in MEM and (sto or mem and x.op[0] == 's')) and not (fr(x) & F) and '%' not in x.t:
                if not (s.op.startswith('bc1') and j == len(c) - 1 and j and c[j - 1].op.startswith('c.')): ok = j; break
            U |= x.u; D |= x.d; F |= fr(x)
            if x.op in MEM or x.op in ('lwl', 'lwr', 'swl', 'swr') or x.op[:3] in ('lv.', 'sv.'): mem = True; sto |= x.op[0] == 's'
        if ok is not None: b['h'] = c.pop(ok); q['de antes'] += 1
    return q
def enhebra(g):
    """`j A` donde A es otro `j B` o un `jr $31`; y `j A; nop` toma la primera instrucción de A"""
    q = Counter(); nue = {}; n = 0
    def fin(t, k=0):
        i = g.et.get(t)
        if i is None or k > 6: return t
        b = g.B[i]
        if not b['c'] and b['s'] and b['s'].op == 'j' and b['h'].op == 'nop': return fin(b['s'].a[0], k + 1)
        return t
    for i, b in enumerate(g.B):
        s = b['s']
        if not s or s.op != 'j': continue
        t = fin(s.a[0])
        if t != s.a[0]: s = b['s'] = In('j ' + t); q['j a j'] += 1
        d = g.et.get(t)
        if d is None: continue
        e = g.B[d]
        if not e['c'] and e['s'] and e['s'].op == 'jr' and (b['h'].op == 'nop' or e['h'].op == 'nop') and not (b['h'].d & e['s'].u):
            if b['h'].op == 'nop' or e['h'].op == 'nop': b['s'] = In(e['s'].t); b['h'] = e['h'] if b['h'].op == 'nop' else b['h']; q['j a jr'] += 1; continue
        if b['h'].op == 'nop' and e['c'] and (e['c'][0].op in MOV or e['c'][0].op in D1) and '%' not in e['c'][0].t:
            if d not in nue: nue[d] = 'Y_%d' % len(nue)
            b['h'] = e['c'][0]; b['s'] = In('j ' + nue[d]); q['primera del destino'] += 1
    if nue:
        B = []
        for i, b in enumerate(g.B):
            if i in nue: B.append(dict(c=[b['c'][0]], s=None, h=None, pre=b['pre'])); B.append(dict(c=b['c'][1:], s=b['s'], h=b['h'], pre=[nue[i] + ':']))
            else: B.append(b)
        g.B = B
    return q
ALU = {'addu', 'addiu', 'sra', 'move', 'lui', 'ori', 'sll', 'subu', 'or', 'srl', 'andi', 'ext', 'slt', 'xori', 'slti', 'nor', 'and', 'sltu', 'sltiu', 'xor', 'sllv', 'srlv', 'srav', 'min', 'max', 'seh', 'ins', 'movn', 'movz'}
def huecos2(g):
    """saltos condicionales que siguen con `nop`: toma la primera cuenta de uno de los dos caminos si en el otro nadie lee lo que escribe"""
    q = Counter(); usadas = Counter(b['s'].a[-1] for b in g.B if b['s'] and b['s'].op not in ('jr', 'jalr')); nue = {}; g.vivos(); fijo = 1 << 28 | 1 << 29 | 1 << 31
    vale = lambda x, otro: x.op in ALU and '%' not in x.t and x.d and not x.d & (otro | fijo)
    corta = {}
    for i, b in enumerate(g.B[:-1]):
        s = b['s']
        if not s or s.op not in COND or b['h'].op != 'nop' or g.X[i] is None: continue
        t = g.dest[i]; e = g.B[i + 1]
        if t is None: continue
        if e['c'] and i + 1 not in corta and all(p[-1] != ':' or not usadas[p[:-1]] and p[:-1] not in g.tab for p in e['pre']) and not any(p[-1] != ':' and 'balign' in p for p in e['pre']) and vale(e['c'][0], g.en(t)):
            b['h'] = e['c'].pop(0); q['del que sigue'] += 1; continue
        d = g.B[t]
        if d['c'] and t != i + 1 and not (t and g.B[t - 1]['s'] and g.B[t - 1]['s'].op in COND and all(p[-1] != ':' or usadas[p[:-1]] + (p[:-1] in g.tab) < 2 for p in d['pre'])) and vale(d['c'][0], g.en(i + 1)):
            corta.setdefault(t, 'Z_%d' % len(corta)); b['h'] = d['c'][0]; b['s'] = In(s.op + ' ' + ', '.join(s.a[:-1] + [corta[t]])); q['del destino'] += 1
    B = []
    for i, b in enumerate(g.B):
        if i in corta: B.append(dict(c=[b['c'][0]], s=None, h=None, pre=b['pre'])); B.append(dict(c=b['c'][1:], s=b['s'], h=b['h'], pre=[corta[i] + ':']))
        else: B.append(b)
    g.B = B; return q
def mete(g, tope=4):
    """funciones de un solo bloque y pocas instrucciones: su cuerpo va en el lugar de la llamada"""
    q = Counter(); g.vivos()
    for i, b in enumerate(g.B[:-1]):
        s = b['s']
        if not s or s.op != 'jal' or g.dest[i] is None or g.X[i] is None or g.en(i + 1) >> 31 & 1: continue
        d = g.B[g.dest[i]]
        if not d['ret'] or d['s'].a[0] != '$31' or len(d['c']) > tope or any((x.u | x.d) >> 31 & 1 for x in d['c'] + [d['h']]) or b['h'].u >> 31 & 1: continue
        b['c'] += [x for x in [b['h']] + d['c'] + [d['h']] if x.op != 'nop']; b['s'] = b['h'] = None; q[s.a[0]] += 1
    return q
ACC = re.compile(r'^(.*, )(-?\w+)\(\$(\d+)\)$')
def fijas(g, base):
    """direcciones que se conocen al traducir: `addu $aux, $28, $x` con x constante pasa a `lui $aux`, y la cuenta de x suele quedar sin uso"""
    q = Counter(); g.vivos(); s16 = lambda v: (v & 0x7fff) - (v & 0x8000); num = lambda t: int(t, 0) if re.match(r'^-?\w+$', t) and t[-1] != ')' else None
    for i, b in enumerate(g.B):
        if g.X[i] is None: continue
        K = {}; c = b['c'] + ([b['h']] if b['s'] else []); nh = len(b['c'])
        for k, x in enumerate(b['c']):
            if x.op == 'addu' and x.a[1] == '$28' and int(x.a[2][1:]) in K:
                r = int(x.a[2][1:]); a = int(x.a[0][1:]); v = base + K[r]; us = []; ok = True; m = k + 1
                while m < len(c):
                    y = c[m]
                    if m == nh and b['s'].u >> a & 1: ok = False
                    if y.u >> a & 1:
                        z = ACC.match(y.t)
                        if not z or int(z[3]) != a or re.search(r'\$%d\b' % a, z[1]) or num(z[2]) is None or m == nh and b['s'].op in LIK: ok = False; break
                        us.append((m, z))
                    if y.d >> a & 1: break
                    m += 1
                if m >= len(c) and (g.tras_salto(i)[0] >> a & 1 or b['s'] and b['s'].op in LIK and g.en(i + 1) >> a & 1): ok = False
                if m < len(c) and m == nh and b['s'].op in LIK: ok = False
                if ok and us:
                    o = [v + num(z[2]) for _, z in us]; hi = min(o) + 0x8000 >> 16
                    if all(-0x8000 <= y - (hi << 16) < 0x8000 for y in o):
                        c[k] = In('lui $%d, 0x%x' % (a, hi)); q['fijas'] += 1
                        for (m, z), y in zip(us, o): c[m] = In('%s%d($%d)' % (z[1], y - (hi << 16), a))
                        x = c[k]
            v = None; op = x.op
            if op == 'lui' and num(x.a[1]) is not None: v = num(x.a[1]) << 16
            elif op == 'addiu' and int(x.a[1][1:]) in K and num(x.a[2]) is not None: v = K[int(x.a[1][1:])] + num(x.a[2])
            elif op == 'ori' and int(x.a[1][1:]) in K and num(x.a[2]) is not None: v = K[int(x.a[1][1:])] | num(x.a[2])
            elif op == 'move' and int(x.a[1][1:]) in K: v = K[int(x.a[1][1:])]
            for r in list(K):
                if x.d >> r & 1: del K[r]
            if v is not None and 0 <= v < 0x2004000 and x.a[0] not in ('$0', '$28', '$29'): K[int(x.a[0][1:])] = v
        if b['s']: b['h'] = c.pop()
        b['c'] = c
    return q
def redondea(L):
    """La PS2 redondea a 16 la dirección de lq, sq, lqc2 y sqc2. Lo hace psp/caja al fallar el acceso, menos en el hueco de un salto: ahí se redondea antes."""
    o = []; n = 0
    for x in L:
        m = re.match(r'\s*[ls]v\.q\s+\w+,\s*(-?\w+)\((\$\d+)\)', x)
        if m and m[2] not in ('$28', '$29') and o and re.match(r'\s*(b|j)[a-z0-9]*\s', o[-1]) and not re.match(r'\s*break', o[-1]):
            y = '\tins %s, $0, 0, 4' % m[2]; assert not re.search(re.escape(m[2]) + r'\b', o[-1]) and int(m[1], 0) % 16 == 0, (o[-1], x)
            if len(o) < 2 or o[-2] != y: o.insert(-1, y); n += 1
        o.append(x)
    return o, n
LQ = re.compile(r'(\tlv\.q (\w+), (-?\d+\(\$\d+\))\n\tsv\.q \2, (-?\d+\(\$28\))\n)\tlw (\$\d+), \3\n(\tsw \5, \4\n)?')
def palabra(L):      # lq: la palabra baja sale de la copia, porque con la dirección sin redondear sería otra
    t, n = LQ.subn(lambda m: m[1] + '\tlw %s, %s\n' % (m[5], m[4]), '\n'.join(L) + '\n'); return t.split('\n')[:-1], n
def salida(g, f, cola): L, n = palabra(list(g.lineas())); print('lq', n); L, n = redondea(L); print('redondeos en huecos', n); open(f, 'w', newline='\n').write('\n'.join(L + cola) + '\n')
if __name__ == '__main__':
    P, tab = lee(sys.argv[1]); k = next(i for i, (a, x) in enumerate(P) if a == 'd' and x.strip().startswith('.data')); cola = [x for a, x in P[k:]]; P = P[:k]
    ni = sum(a == 'i' for a, x in P); g = Prog(P, tab); tot = Counter(); PARTES = sys.argv[3] if len(sys.argv) > 3 else 'icmrh'
    if 'r' in PARTES: tot += reenvia(g)
    if 'i' in PARTES: q = mete(g); print('metidas', sum(q.values()), q.most_common(12))
    if 'c' in PARTES: print(dict(fijas(g, BASE)))
    if 'm' in PARTES:
        for v in range(3):
            g.vivos(); q = muertas(g); print('vuelta', v, sum(q.values()), dict(q.most_common(8)), 'sombra que puede leer lo llamado por puntero: %d palabras' % bin(g.PU).count('1'), 'viva al volver: %d' % bin(g.PX & SL).count('1'), flush=True)
            if sum(q.values()) < 50: break
    if 'h' in PARTES: print(dict(huecos(g))); print(dict(enhebra(g)))
    if 'h' in PARTES: g = Prog([(('l', p[:-1]) if p[-1] == ':' else ('d', p)) if isinstance(p, str) else ('i', p) for b in g.B for p in b['pre'] + b['c'] + ([b['s'], b['h']] if b['s'] else [])], tab); print(dict(huecos2(g)))
    print('instrucciones %d -> %d' % (ni, sum(len(b['c']) + 2 * bool(b['s']) for b in g.B))); salida(g, sys.argv[2], cola)
