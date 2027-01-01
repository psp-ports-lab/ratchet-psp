"""Convierte un nivel del disco propio a geometría lista para el GE de la PSP (nivel.bin).

Uso: convierte.py disco.iso nivel salida.bin [todas] [huesos]
`huesos`: máximo por parte de un personaje (8 si no se dice). Con menos, cada vértice cuesta menos pero hay más partes.
Los lectores de formatos son los de OpenRAC/rac1-decomp (GPL-3.0), clonado en ref/openrac.
"""
import math, os, struct, sys, time
from collections import defaultdict
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'ref/openrac/tools/extract'))
from disc import Disc
from level import load_level, decoded, SECTION_NAMES
import numpy as np
from formats import unpack, wad, Texture
import terrain, ties, shrubs, mobys, moby_class, sky
import metal; import luz as luz_; luz_.prepara(terrain, ties)
from mesh import Mesh

HUESOS = int(sys.argv[5]) if len(sys.argv) > 5 else 8
RIGIDO = 12      # caras que tiene que juntar un hueso para tener su propia parte sin pesos
VE = 0xFFFF            # siempre visible
t0 = time.time()
iso, n, sal = Path(sys.argv[1]), int(sys.argv[2]), Path(sys.argv[3])
with Disc(iso) as d:
    TIT = n == 99      # la escena del título: `todas` es el ejecutable del disco y se escribe también vuelo.bin, con lo que se mueve
    if TIT:
        import titulo3d; lv = titulo3d.carga(d, d.survey(), Path(sys.argv[4]).read_bytes()); METAL = metal.texturas(lv, lv.stored['gs_ram']); sal.with_name('vuelo.bin').write_bytes(titulo3d.actores(lv))
    else: info = d.survey()['levels'][n]; lv = load_level(d, info); _q = info['ranges']['data']; _q = d.sectors(_q['lba'], _q['sectors'])
    if not TIT: _o, _s = unpack('<ii', _q, SECTION_NAMES.index('gs_ram') * 8); METAL = metal.texturas(lv, decoded(_q[_o:_o + _s])); del _q

# ---------------------------------------------------------------- blob
blob = bytearray(256)
def pon(b, al=16):
    while len(blob) % al: blob.append(0)
    o = len(blob); blob.extend(b); return o
tblob = bytearray()      # las texturas van juntas al final: el programa las lee en otra parte de la memoria
def pont(b, al=16):
    while len(tblob) % al: tblob.append(0)
    o = len(tblob); tblob.extend(b); return o

# ---------------------------------------------------------------- texturas: T8 con mipmaps, orden del GE
texs, tex_id, tex_igual = [], {}, {}
def swizzle(p, w, h):
    o = bytearray(w * h); i = 0
    for by in range(0, h, 8):
        for bx in range(0, w, 16):
            for y in range(8):
                a = (by + y) * w + bx; o[i:i + 16] = p[a:a + 16]; i += 16
    return bytes(o)
def mitad(p, w, h, pal):
    """Copia a la mitad: promedio de cada cuatro puntos (el color pesa según su alfa) y el color más parecido de la paleta. Saltarse puntos hacía parpadear lo lejano."""
    c = np.array(pal, np.float32); c = np.concatenate([c[:, :3] * c[:, 3:] / 255, c[:, 3:]], 1); i = np.frombuffer(bytes(p), np.uint8).reshape(h, w)
    m = c[i].reshape(h // 2, 2, w // 2, 2, 4).mean((1, 3)).reshape(-1, 4); us = np.unique(i); u = c[us]; r = np.empty(len(m), np.uint8)
    for a in range(0, len(m), 4096): r[a:a + 4096] = us[((m[a:a + 4096, None] - u[None]) ** 2).sum(2).argmin(1)]
    return r.tobytes()
def textura(clave, t):
    if clave in tex_id: return tex_id[clave]
    igual = (t.width, t.height, t.pixels, t.palette)
    if igual in tex_igual: tex_id[clave] = tex_igual[igual]; return tex_id[clave]
    w, h, p, niv = t.width, t.height, bytes(t.pixels), []
    while True:
        bw = max(w, 16); bh = max(h, 8)
        q = p if bw == w and bh == h else b''.join((p[(y % h) * w:(y % h) * w + w] * (bw // w)) for y in range(bh))
        niv.append((pont(swizzle(q, bw, bh)), bw))
        if w <= 16 or h <= 16 or len(niv) == 4: break
        p = mitad(p, w, h, t.colours); w //= 2; h //= 2
    pal = t.colours; usados = set(t.pixels); a = [pal[i][3] for i in usados]
    clut = pont(b''.join(bytes(c) for c in pal), 64)
    alfa = 0 if min(a) >= 250 else 1
    r = len(texs); texs.append((clut, t.width, t.height, len(niv), alfa, niv))
    tex_id[clave] = tex_igual[igual] = r
    return r

# ---------------------------------------------------------------- tiras
from tiras_nuevas import tiras      # antes `def tiras`: mismas caras, menos tiras y sin vértices de más

# ---------------------------------------------------------------- mallas
# formatos de vértice: 0 = uv16 color5650 pos16 | 1 = uv16 pos16 | 2 = uv16 color8888 pos16 | 3 = pesos u8 uv16 normal8 pos16 | 4 = uv16 normal8 pos16
mallas = []; total = defaultdict(int)
def c565(c): return min(31, int(c[0] * 31 + .5)) | min(63, int(c[1] * 63 + .5)) << 5 | min(31, int(c[2] * 31 + .5)) << 11
def s16(v): return max(-32768, min(32767, round(v)))
def hereda(m, de):
    """Luz de un detalle lejano: la del modelo completo en los vértices más cercanos. Calculada aparte, al cambiar de detalle saltaba el brillo."""
    P = np.array(de.positions, np.float32); g = np.array(de.brillo, np.float32); Q = np.array(m.positions, np.float32); r = np.empty(len(Q), np.float32)
    for a in range(0, len(Q), 512):
        d = ((Q[a:a + 512, None] - P[None]) ** 2).sum(2); d[:, ~de.usados] = 1e30; w = d <= d.min(1, keepdims=True) * 1.02 + 1e-6; r[a:a + 512] = (w * g).sum(1) / w.sum(1)
    return r.tolist()
def oculta(v, b): return (((v + 32768 - b + 4 & ~7) + b if v < 32764 else 65528 + b) - 32768 if v > -32765 else b - 32768)      # b: 3 bits que van en lo más bajo
def malla(m, fmt, resuelve, centro=(0, 0, 0), luz_de=None, colores=None, nor=None):
    """Devuelve el número de malla. Las posiciones quedan en [-1, 1) * escala + centro."""
    esc = max((abs(p[k] - centro[k]) for p in m.positions for k in range(3)), default=1) * 1.0001 or 1
    partes, nv, nt = [], 0, 0
    luz = None
    if fmt == 0 and colores is None:   # luz sencilla por cara: solo ocupa el lugar del color real
        luz = [[0, 0, 0] for _ in m.positions]
        for fs in m.faces.values():
            for a, b, c in fs:
                A, B, C = (m.positions[i] for i in (a, b, c))
                u = [B[k] - A[k] for k in range(3)]; v = [C[k] - A[k] for k in range(3)]
                x = (u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0])
                for i in (a, b, c):
                    for k in range(3): luz[i][k] += x[k]
        luz = [.62 + .38 * max(0, (x[0] * .3 + x[1] * .4 + x[2] * .86) / (math.sqrt(sum(c * c for c in x)) or 1)) for x in luz]
        m.usados = np.zeros(len(luz), bool); m.usados[list({i for fs in m.faces.values() for f in fs for i in f})] = True; m.brillo = luz
        if luz_de is not None: luz = hereda(m, luz_de)
    for clave, fs in m.faces.items():
        brilla = isinstance(clave, tuple) and clave[0] == 'brillo'; clave = clave[1] if brilla else clave
        tx = 0xFFFF if clave is None or clave == moby_class.UNTEXTURED else textura(clave, resuelve(clave))
        grupos = [(None, fs)]
        if fmt == 3:   # como mucho 8 huesos por parte
            grupos, act, hs = [], [], []
            js = [frozenset(q for v in f for q, _ in m.skins[v]) for f in fs]
            for f, j in zip(fs, js):      # una cara con más de 8 huesos no cabe en una lista del GE: cada vértice se queda con los dos que más pesan
                if len(j) > 8:
                    for v in f: w = sorted(m.skins[v], key=lambda x: -x[1])[:2]; t_ = sum(p for _, p in w) or 1; m.skins[v] = [(q, p / t_ if isinstance(p, float) else round(p * sum(p2 for _, p2 in m.skins[v]) / t_)) for q, p in w]
            js = [frozenset(q for v in f for q, p in m.skins[v] if p) for f in fs]
            solo = defaultdict(list)      # caras que siguen a un solo hueso (unas 7 de cada 10): van sin pesos y el hueso entra en la matriz del modelo
            for f, j in zip(fs, js):
                if len(j) == 1: solo[j].append(f)
            solo = {j: fs1 for j, fs1 in solo.items() if len(fs1) >= RIGIDO}
            if solo: q = [(f, j) for f, j in zip(fs, js) if j not in solo]; fs, js = [f for f, _ in q], [j for _, j in q]
            if HUESOS >= 8:
                for f, j in zip(fs, js):
                    for g in grupos:
                        if len(g[0] | j) <= 8: g[0].update(j); g[1].append(f); break
                    else: grupos.append((set(j), [f]))
            else:          # primero los conjuntos con más caras: salen menos partes
                n = defaultdict(int)
                for j in js: n[j] += 1
                falta = dict(n)
                while falta:
                    s = set(max(falta, key=lambda j: (falta[j], len(j), sorted(j)))); tope = max(HUESOS, len(s))
                    while True:
                        gana = defaultdict(int)
                        for j, k in falta.items():
                            d = frozenset(j - s)
                            if d and len(s | j) <= tope: gana[d] += k
                        if not gana: break
                        s |= max(gana, key=lambda d: (gana[d] / len(d), sorted(d)))
                    grupos.append((s, [f for f, j in zip(fs, js) if j in falta and j <= s]))
                    for j in [j for j in falta if j <= s]: del falta[j]
            grupos += [(set(j), fs1, 1) for j, fs1 in solo.items()]
        for huesos, fs2, *rig in grupos:
            R = max(max(abs(m.uvs[v][0]), abs(m.uvs[v][1])) for f in fs2 for v in f); R = max(1, math.ceil(R))
            hs = sorted(huesos) if huesos else []
            uni, vs, idx = {}, [], []
            for f in fs2:
                q = []
                for v in f:
                    p = m.positions[v]; s, t = m.uvs[v]
                    b = b''
                    if fmt == 3 and not rig:
                        w = [0] * len(hs)
                        for j, k in m.skins[v]: w[hs.index(j)] += k
                        w = [x // 2 for x in w]; w[w.index(max(w))] += 128 - sum(w)
                        b = bytes(w) + (b'\0' if len(w) % 2 else b'')
                    s, t = s16(s / R * 32767), s16(t / R * 32767)
                    if nor: s, t = oculta(s, nor[v] & 7), oculta(t, nor[v] >> 3 & 7)      # hasta 1/8 de punto de la textura
                    b += struct.pack('<2h', s, t)
                    if fmt == 0:
                        g = luz[v] if luz else 0; g = c565((g, g, g * .96) if luz else [min(1, x) for x in colores[v]]); b += struct.pack('<H', g & ~32 | nor[v] >> 6 << 5 if nor else g)
                    elif fmt == 2: b += bytes(min(255, int(c * 255)) for c in m.colours[v])
                    elif fmt in (3, 4): b += struct.pack('<3bx', *(max(-127, min(127, round(c * 127))) for c in m.normals[v]))
                    b += struct.pack('<3h', *(s16((p[k] - centro[k]) / esc * 32767) for k in range(3)))
                    if fmt == 2: b += b'\0\0'
                    if b not in uni: uni[b] = len(vs); vs.append(b)
                    q.append(uni[b])
                idx.append(tuple(q)); nt += 1
            if not idx: continue
            ts = tiras(idx, 1 if fmt == 3 and not rig else 2)      # con pesos cada vértice cuesta más que empezar otra tira
            if not ts: continue
            dat = b''.join(vs[i] for s in ts for i in s); k = sum(map(len, ts)); nv += k
            partes.append((tx, pon(dat), pon(struct.pack('<%dH' % len(ts), *map(len, ts)), 4), len(ts), k, float(R), hs, int(bool(rig)) | brilla << 1))
    po = b''.join(struct.pack('<HHIIHHf8B', tx, len(hs), v, t, c, rg, R, *(hs + [0] * (8 - len(hs)))) + struct.pack('<I', k)
                  for tx, v, t, c, k, R, hs, rg in partes)
    r = len(mallas); mallas.append((pon(po, 4) if po else 0, len(partes), fmt, nv, nt, esc, *centro)); total[fmt, 'v'] += nv; total[fmt, 't'] += nt
    return r

def m34(mat, esc, centro=(0, 0, 0)):
    """Matriz columna de 4x4 con la escala y el centro de la malla metidos; 12 flotantes para el GE."""
    c = [mat[0:3], mat[4:7], mat[8:11], mat[12:15]]
    t = [c[3][k] + sum(c[j][k] * centro[j] for j in range(3)) for k in range(3)]
    return [c[j][k] * esc for j in range(3) for k in range(3)] + t
def largo(mat): return max(math.sqrt(sum(mat[c * 4 + k] ** 2 for k in range(3))) for c in range(3))

# ---------------------------------------------------------------- visibilidad
filas = lv.stored['occlusion']; nf = unpack('<3I', filas)
F = list(struct.iter_unpack('<2I', filas[16:16 + 8 * sum(nf)]))
oc_t = [a for a, _ in F[:nf[0]]] or [VE] * 9999; oc_tie = {b & 0xFFFF: a for a, b in F[nf[0]:nf[0] + nf[1]]}; oc_m = {b: a for a, b in F[nf[0] + nf[1]:]}
rejilla = bytes(16) if TIT else lv.block(unpack('<I', lv.index, 0x0c)[0]); g_o = pon(rejilla, 64)
def celda(x, y, z):
    x, y, z = int(x / 4), int(y / 4), int(z / 4); H = lambda o: struct.unpack_from('<H', rejilla, o)[0]; r = 4
    for v in (z, y):
        i = v - H(r)
        if not 0 <= i < H(r + 2) or not H(r + 4 + i * 2): return False
        r = H(r + 4 + i * 2) * 4
    i = x - H(r); return 0 <= i < H(r + 2) and H(r + 4 + i * 2) != 0xFFFF

inst = []   # esfera (4f), distancia, oclusión, tipo, mallas por detalle (3), cortes de detalle (2), color, matriz(12f), clase moby
def instancia(tipo, esf, dist, oc, ms, cortes, mats, col=0xFFFFFFFF, moby=-1):
    ms = (list(ms) + [ms[-1]] * 3)[:3]
    inst.append((tipo, struct.pack('<5fHH3Hh2fI12f', *esf, dist, oc, tipo, *ms, moby, *cortes, col, *mats)))
FAR = 1e6
DIST_VIEJA = True      # False: la distancia de dibujo del juego tal cual; se ven menos plantas lejanas (decisión de quien juega)
def esfera(M, bs, sc, dist):
    """Esfera de un objeto fijo o una planta. El centro y el radio del disco van sin la escala del modelo (`sc`): sin multiplicarla, una planta de 2 m
    ocupaba una esfera de 48 y se dibujaba aunque estuviera fuera de la vista. La distancia crece lo que baja el radio: se ven hasta donde se veían."""
    L = largo(M); ce = [M[12 + k] + sum(M[j * 4 + k] * bs[j] * sc for j in range(3)) for k in range(3)]
    r = bs[3] * sc * L * 1.1; return (*ce, r), dist + (max(0, bs[3] * L - r) if DIST_VIEJA else 0)
ident = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]

b = lv.block(unpack('<I', lv.index, 8)[0]); tt, nc = unpack('<II', b); paso = struct.unpack('<f', b[8:12])[0]
luzp = LZ = None; _r = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'work', 'ram%d.bin' % n)
if os.path.exists(_r):
    from direcciones import Mapa
    _t = os.path.join(os.path.dirname(_r), '..', 'ref', 'openrac', 'config', 'overlays', 'functions.tsv'); ram = open(_r, 'rb').read()
    _m = (lambda a: (a,)) if n == 0 else Mapa(_t, os.path.join(os.path.dirname(_r), 'ram0.bin'), _r, n); luzp, = struct.unpack_from('<I', ram, _m(0x160560)[0]); LZ = luz_.Luz(ram, lambda a: _m(a)[0])
if TIT: LZ = titulo3d.Luz(lv, ties)
# Memoria (KB) para copias de objetos con luz propia. La PSP-2000 deja 14567 KB para el dibujo y el emulador unos 19700: lo que no baja a 3072 está
# medido para que cada planeta use cerca de 13800. MALLAS: las que admite el programa.
LUZ_KB = {1: 2039, 2: 552, 3: 414, 4: 2121, 5: 1012, 6: 445, 8: 1262, 9: 416, 11: 1527, 12: 2284, 13: 2714, 14: 1788, 15: 1342, 16: 2267, 18: 2368}.get(n, 3072); MALLAS = 6100
A, B = terrain.terrain(b, 0), terrain.terrain(b, 2); NO = luz_.Normales(lv, unpack) if LZ and not TIT else None
if LZ and (LZ.nt != nc): print('*** luz: el terreno de la memoria no coincide', LZ.nt, nc); LZ = None
for i, (a, z) in enumerate(zip(A, B)):
    e = [v / 1024 for v in struct.unpack_from('<4f', b, tt + i * 64)]
    if TIT and not titulo3d.ve(lv, e): continue
    c = [round(v) for v in e[:3]]
    L = LZ.terreno(i) if LZ else None; N_ = NO.terreno(i) if NO else None; no = lambda m: [N_[q] for q in m.indice] if NO else None; col = lambda m: [L[q] for q in m.indice] if LZ else None
    ma = malla(a, 0, lambda k: lv.texture(*k), c, colores=col(a), nor=no(a)); mz = malla(z, 0, lambda k: lv.texture(*k), c, a, col(z), no(z))
    ea, ez = mallas[ma][5], mallas[mz][5]; assert ea > 0
    if abs(ea - ez) > 1e-6:   # misma matriz para los dos detalles
        mallas.pop(); m2 = Mesh(z.name, z.positions + [a.positions[max(range(len(a.positions)), key=lambda q: max(abs(a.positions[q][k] - c[k]) for k in range(3)))]], z.uvs + [(0, 0)], faces=z.faces); mz = malla(m2, 0, lambda k: lv.texture(*k), c, a, col(z) + [L[0]] if LZ else None, no(z) + [0] if NO else None)
    instancia(0, e, 720, oc_t[i], (ma, mz), (paso * 4, 60 + e[3] + 15), m34(ident, ea, c))      # el juego deforma de un detalle a otro entre 30 y 90 m del borde; aquí el cambio va entre los dos cortes, según lo que aguante el GE

tc = {}
for en in lv.table(0x20, 32):
    s, cid = unpack('<II', en); dat = lv.block(s); ms = []
    for l in range(3):
        if not dat[0x20 + l]: break
        h = bytearray(dat); h[0:4] = dat[l * 4:l * 4 + 4]; h[0x20] = dat[0x20 + l]
        ms.append(ties.tie_mesh(bytes(h), en[16:32], f'tie{cid}_{l}'))
    E = max(range(len(ms)), key=lambda q: max(abs(v) for p in ms[q].positions for v in p)); g = max(ms[E].positions, key=lambda p: max(map(abs, p)))
    for m in ms: m.positions.append(g); m.uvs.append((0, 0))     # misma escala en todos los detalles
    if LZ:
        for m in ms: m.indice.append(0)
    if NO: q = NO.objeto(dat); ms[0].nor = [[q[k] for k in m.indice] for m in ms]
    tc[cid] = (ms, struct.unpack_from('<3f', dat, 16), struct.unpack_from('<4f', dat, 0x30), *struct.unpack_from('<f', dat, 0x40))
TI = ties.tie_instances(lv.gameplay, tc)
if TIT: LZ.nm = len(TI := [t for t in TI if titulo3d.ve(lv, esfera(t['matrix'], *tc[t['class_id']][2:4], 0)[0])])
de_clase = defaultdict(list); copia = {}
for t in TI: de_clase[t['class_id']].append(t)
def malla_tie(ms, L): return [malla(m, 0, lambda k: lv.texture(*k), luz_de=ms[0] if m is not ms[0] else None, colores=[L[q] for q in m.indice] if L is not None else None, nor=ms[0].nor[i] if NO else None) for i, m in enumerate(ms)]
if LZ:      # un modelo repetido tiene otra luz en cada lugar: los objetos con luz parecida comparten copia
    assert LZ.nm == len(TI), (LZ.nm, len(TI)); pr = {}
    for c, v in de_clase.items():
        ms, _, bs, sc_ = tc[c]; radio = [bs[3] * sc_ * largo(t['matrix']) for t in v]; pr[c] = (np.stack([LZ.objeto(t['index']).ravel() for t in v]), np.array(radio) ** 2, sum(sum(map(len, m.faces.values())) for m in ms) * 12 * 1.7 + 200, len(ms))
    S, e_ = luz_.grupos(pr, LUZ_KB * 1024, MALLAS - 1500 - 2 * nc - sum(len(x[0]) for x in tc.values()) if n not in (6, 15, 16) else 1200)
    for c, v in S.items():
        for k, L in v:
            ids = malla_tie(tc[c][0], L)
            for q in k: copia[de_clase[c][q]['index']] = ids
    print('luz: %d clases, %d copias, error %.3f' % (len(S), sum(map(len, S.values())), e_))
else:
    for c in tc:
        ids = malla_tie(tc[c][0], None)
        for t in de_clase[c]: copia[t['index']] = ids
for t in TI:
    ms, (d0, d1, _), bs, sc_ = tc[t['class_id']]; ids = copia[t['index']]; M = t['matrix']; esf, dist = esfera(M, bs, sc_, min(720, t['draw_distance']))
    instancia(1, esf, dist, oc_tie.get(t['occlusion_index'] & 0xFFFF, VE), ids, (d0, d1), m34(M, mallas[ids[0]][5]))      # el juego usa el modelo completo hasta d0 y lo va deformando hasta d1; el tercero, de d1 a d2 = 2 d1 - d0

# Luz de las plantas: el juego deja en su memoria 24 colores por planta (uno por dirección, con la luz ambiental y las del nivel ya sumadas).
# Aquí se promedian según cuántos vértices miran a cada lado. El color guardado en el disco es solo la luz ambiental: en Veldin 2 sale negro.
def lados(dat):
    np, = struct.unpack_from('<h', dat, 0x28); w = [0] * 24
    for of, tam in struct.iter_unpack('<ii', dat[64:64 + np * 8]):
        p = shrubs.program(dat[of:of + tam], [shrubs.STCYCL, shrubs.STMOD, 0x6c, shrubs.STMOD, 0x6d, shrubs.STMOD, 0x6d])
        for *_, k in struct.iter_unpack('<4h', p[6].data): w[k & 0x7fff] += 1
    return w
sc = {}; lado = {}; info_c = {}
for en in lv.table(0x28, 48):
    s, cid = unpack('<II', en); dat = lv.block(s); m = shrubs.shrub_mesh(dat, en[16:32], f'shrub{cid}'); pl = unpack('<i', dat, 0x1c)[0]
    lado[cid] = lados(dat); info_c[cid] = (dat, en[32:48])
    sc[cid] = (malla(m, 1, lambda k: lv.texture(*k)), struct.unpack_from('<4f', dat), struct.unpack_from('<f', dat, pl)[0] if pl > 0 else 0, *struct.unpack_from('<f', dat, 0x20))
cartel = {}; nue = []
def cartel_de(cid, dat, info, sc_):
    """El cartel plano que reemplaza a una planta lejana: ancho, alto y base en el disco (+0x1c), y su textura de la memoria de video."""
    pl, = struct.unpack_from('<i', dat, 0x1c); _, an, al, z = struct.unpack_from('<4f', dat, pl); w, h, _, pal, px, *_ = struct.unpack('<8H', info); gs = lv.stored['gs_ram']; s = sc_ / 1024
    tx = Texture(w, h, bytes(gs[px * 256:px * 256 + w * h]), bytes(gs[pal * 256:pal * 256 + 1024])); m = Mesh(f'cartel{cid}', [(x * an * s / 2, 0, (z + y * al) * s) for x, y in ((-1, 0), (1, 0), (1, 1), (-1, 1))], [(0, 1), (1, 1), (1, 0), (0, 0)], faces={('cartel', cid): [(0, 1, 2), (0, 2, 3)]})
    return malla(m, 1, lambda k: tx)
for t in shrubs.shrub_instances(lv.gameplay, sc):
    i, bs, plano, sc_ = sc[t['class_id']]; M = t['matrix']; c = [min(255, v * 2) for v in t['colour']]
    if luzp:
        w = lado[t['class_id']]; q = luzp + t['index'] * 0x60; c = [min(255, round(2 * sum(w[j] * ram[q + j * 4 + k] for j in range(24)) / max(1, sum(w)))) for k in range(3)]
    if TIT:
        if not titulo3d.ve(lv, esfera(M, bs, sc_, 0)[0]): continue
        w = np.array(lado[t['class_id']], 'f4'); c = [min(255, round(v * 255)) for v in (LZ.planta(t, info_c[t['class_id']][0]) * w[:, None]).sum(0) / max(1, w.sum())]
    dist = t['draw_distance']; col = c[0] | c[1] << 8 | c[2] << 16 | 0xFF << 24
    if plano and plano < 255 and dist > plano:      # desde `plano` metros se ve un cartel; la planta se desvanece en los 8 metros siguientes
        cid = t['class_id']
        if cid not in cartel: nue.append((len(mallas), len(texs))); cartel[cid] = cartel_de(cid, *info_c[cid], sc_)
        esf, dist = esfera(M, bs, sc_, dist); instancia(2, esf, dist, VE, (i, cartel[cid]), (plano, FAR), m34(M, mallas[i][5]), col); continue
    esf, dist = esfera(M, bs, sc_, dist)
    instancia(2, esf, dist, VE, (i,), (FAR, FAR), m34(M, mallas[i][5]), col)

print('carteles', len(nue), 'desde malla %d y textura %d' % (nue[0][0], nue[0][1]) if nue else '', 'texturas nuevas', len(texs) - nue[0][1] if nue else 0)
# ---------------------------------------------------------------- mobys con piel
def quatmat(q):
    x, y, z, w = q
    return [1-2*(y*y+z*z), 2*(x*y+z*w), 2*(x*z-y*w), 2*(x*y-z*w), 1-2*(x*x+z*z), 2*(y*z+x*w), 2*(x*z+y*w), 2*(y*z-x*w), 1-2*(x*x+y*y)]
clases, cid2 = [], {}; _mi = [] if TIT else mobys.moby_instances(lv.gameplay)
usadas = {m['class_id'] for m in _mi} | {0}
if len(sys.argv) > 4: usadas = {unpack('<ii', en)[1] for en in lv.table(0x18, 32)}      # todas: el juego crea otras al jugar
nombres = mobys.moby_class_names()
armas = {c: o for o, c, _, _ in (unpack('<4i', e) for e in lv.table(0x80, 16))}      # lo que Ratchet lleva en la mano: va comprimido y aparte
def tendero():      # las animaciones del tendero de Gadgetrón vienen en un archivo aparte (sector 2904 del disco PAL)
    with open(sys.argv[1], 'rb') as q: q.seek(2904 * 2048); z = q.read(175 * 2048)
    k = z.find(b'WAD'); z = wad(z[k:]); return [(f'seq_{i:02}', z[o:], 0) for i, o in enumerate(unpack('<16i', z)) if o > 0]
import moby_anim
_paquete = moby_class.packet; _de = [0, 255]      # desde el paquete +10 (modelo completo) o +11 (simple) las caras brillan con color propio
def paquete(data, e, st, mesh, *r):
    a = {k: len(v) for k, v in mesh.faces.items()}; x = _paquete(data, e, st, mesh, *r); _de[0] += 1
    if _de[0] > _de[1]:
        for k in [k for k in mesh.faces if not (isinstance(k, tuple) and k[0] == 'brillo')]:
            q = mesh.faces[k][a.get(k, 0):]
            if q: del mesh.faces[k][a.get(k, 0):]; mesh.faces.setdefault(('brillo', k), []).extend(q)
        for k in [k for k, v in mesh.faces.items() if not v]: del mesh.faces[k]
    return x
moby_class.packet = paquete
def descompone(a, t, _d=moby_anim.decompose):
    try: return _d(a, t)
    except Exception: return tuple(t), (0., 0., 0., 1.), (1e-3, 1e-3, 1e-3)
def aplastados(d):      # el Piromático y otra clase tienen huesos aplastados, que no se pueden invertir: se dejan de una diezmilésima
    nj = d[8]; mt = unpack('<i', d, 0x14)[0]; 
    if not nj or not mt: return d
    d = bytearray(d)
    for j in range(nj):
        m = np.array([struct.unpack_from('<3f', d, mt + j * 64 + r * 16) for r in range(3)])
        if abs(np.linalg.det(m)) < 1e-12:
            for r in range(3): struct.pack_into('<3f', d, mt + j * 64 + r * 16, *(1e-3 if r == c else 0 for c in range(3)))
    return bytes(d)
falla = []
# La nave de Ratchet va en un archivo aparte (tres naves: Veldin a Umbris la verde, desde Batalia la roja, desde Oltanis la morada). Se ponen las que puede traer a este planeta.
naves = {}
if n and not TIT and len(sys.argv) > 4:
    from level import Texture
    with open(sys.argv[1], 'rb') as q:
        q.seek(1500 * 2048 + 0x12c8 + 8); T = unpack('<6i', q.read(24))
        for v in range(2 if n >= 14 else 1 if n >= 8 else 0, 3):
            q.seek(T[2 * v] * 2048); f = q.read(T[2 * v + 1] * 2048); h = unpack('<4i', f)
            for j, l in ((0, 256), (1, 128)): t = h[2 * j + 1]; naves[531 + v + 4 * j] = f[h[2 * j]:], Texture(l, l, f[t + 0x430:t + 0x430 + l * l], f[t + 0x30:t + 0x430]), 240 + 2 * v + j
for en in list(lv.table(0x18, 32)) + [struct.pack('<ii', 0, c) + bytes(8) + bytes([naves[c][2]]) * 16 for c in naves]:
    s, cid = unpack('<ii', en); nave = naves.get(cid)
    if nave and s: del naves[cid]; nave = None      # el planeta ya la trae
    if (not s and cid not in armas and not nave) or (cid not in usadas and not nave): continue
    if nave and cid in cid2: continue
    if nave and not en[16]: continue
    dat = nave[0] if nave else lv.block(s) if s else wad(lv.block(armas[cid])); sec = titulo3d.secuencia(lv, cid) if TIT else moby_class.ratchet_sequences(lv) if cid == 0 else tendero() if cid == 12 else None
    moby_anim.decompose = descompone if cid in (168, 176) else descompone.__defaults__[0]
    if cid in (168, 176): dat = aplastados(dat)
    _de[:] = 0, dat[10]
    try: mc = moby_class.moby_class(dat, en[16:32], f'moby{cid}', sec)
    except Exception as e: falla.append((cid, str(e))); continue
    if not mc.mesh: continue
    ms = [mc.mesh]
    if dat[5]:   # modelo simple: mismos paquetes, en otra parte de la tabla
        h = bytearray(dat); h[0:4] = struct.pack('<i', unpack('<i', dat)[0] + dat[4] * 16); h[4], h[5], h[6] = dat[5], 0, 0
        _de[:] = 0, dat[11]; ms.append(moby_class.moby_class(bytes(h), en[16:32], f'moby{cid}_s', sec).mesh)
    piel = mc.skeleton is not None and mc.joint_count <= 128
    try: mm = metal.malla_metal(dat)
    except Exception as e: falla.append((cid, 'metal', str(e))); mm = None
    if mm: ms.append(mm); mm.skins = mm.skins if piel else None
    g = max((p for m in ms for p in m.positions), key=lambda p: max(map(abs, p)))
    for m in ms:
        m.positions.append(g); m.uvs.append((0, 0)); m.normals.append((0, 0, 1))
        if m.skins is not None: m.skins.append(((0, 256),))
    ids = [malla(m, 3 if piel else 4, lambda k: nave[1] if nave and k[1] == nave[2] else lv.texture(*k) if k[0] == 'moby' else METAL.get(k)) for m in ms]; i_metal = ids.pop() if mm else 0xFFFF
    esc = mallas[ids[0]][5]; nj = nk = o_j = o_k = 0
    if piel:
        J = mc.skeleton.joints; nj = len(J)
        an = max(mc.skeleton.animations, key=lambda a: (min(len(a.times), 24), len(a.tracks)), default=None); nk = min(len(an.times), 32) if an and not TIT else 0
        o_j = pon(b''.join(struct.pack('<i3f12f', -1 if j.parent is None else j.parent, *j.scale, *(j.inverse_bind[c * 4 + k] * (esc if c < 3 else 1) for c in range(4) for k in range(3))) for j in J), 16)
        o_k = pon(b''.join(struct.pack('<4f3ff', *an.tracks.get((i, 'rotation'), [j.rotation] * nk)[k], *an.tracks.get((i, 'translation'), [j.translation] * nk)[k], 0) for k in range(nk) for i, j in enumerate(J)), 16)
    bs = struct.unpack_from('<4f', dat, 0x30)
    cid2[cid] = len(clases); clases.append((cid, ids, dat[14] if dat[5] else 255, mc.scale, esc, nj, nk, o_j, o_k, [v / 1024 for v in bs], i_metal))
for m in _mi:
    if m['class_id'] not in cid2 or m['class_id'] == 0: continue
    k = cid2[m['class_id']]; cid, ids, corte, ces, esc, nj, nk, oj, ok, bs, _ = clases[k]; M = m['matrix']
    M = [v * ces if i < 12 else v for i, v in enumerate(M)]; L = largo(M)
    ce = [M[12 + q] + sum(M[j * 4 + q] * bs[j] for j in range(3)) for q in range(3)]
    f = m['fields']; oc = VE if f.get('occlusion', 1) == 0 else oc_m.get(f['spawn_id'], VE)
    instancia(3, (*ce, bs[3] * L), f.get('draw_distance', 64), oc, ids, (corte if corte < 255 else FAR, FAR), m34(M, 1 if nj else esc), moby=k)

# ---------------------------------------------------------------- cielo
sk = sky.sky(lv.block(unpack("<I", lv.index, 0x10)[0]))
cielo = [malla(m, 2, lambda k: sk.textures[k[1]]) if m.triangles else 0xffff for m in sk.shells]      # el juego las pide por número
estrellas = [textura(('sky', i), sk.textures[i]) if n in (0, 2, 5, 6, 7, 13, 15, 17) and not TIT and i < len(sk.textures) else 0xffff for i in range(4)]

# ---------------------------------------------------------------- estaciones: donde el juego dice que puede haber cámara
pts = [m['matrix'][12:15] for m in _mi]; est = []
cand = [tuple(lv.ojo)] if TIT else [(x, y, z + 2.5) for x, y, z in pts if celda(x, y, z + 2.5)]
ini = next((m['matrix'][12:15] for m in _mi if m['class_id'] == 0), cand[0])
act = min(cand, key=lambda p: math.dist(p, ini)); est.append(act)
while len(est) < 24 and cand:   # la más lejana a las ya elegidas: cubre todo el nivel
    p = max(cand, key=lambda q: min(math.dist(q, e) for e in est))
    if min(math.dist(p, e) for e in est) < 6: break
    est.append(p)
ord_, resto = [est[0]], est[1:]
while resto: p = min(resto, key=lambda q: math.dist(q, ord_[-1])); resto.remove(p); ord_.append(p)

# ---------------------------------------------------------------- salida
nt_ = len(texs) * 36; ot = pon(bytes(nt_), 16)      # la tabla se llena cuando ya se sabe dónde empiezan
tabla_tex = lambda z: b''.join(struct.pack('<IHHHH4I4H', c, w, h, k, a, *[x[0] for x in v] + [0] * (4 - len(v)), *[x[1] for x in v] + [0] * (4 - len(v))) for c, w, h, k, a, v in [(c + z, w, h, k, a, [(x[0] + z, x[1]) for x in v]) for c, w, h, k, a, v in texs])
om = pon(b''.join(struct.pack('<IHHII4f', p, k, f, nv, nt, e, *c) for p, k, f, nv, nt, e, *c in mallas), 16)
inst.sort(key=lambda x: (x[0], struct.unpack_from('<H', x[1], 24)[0])); oi = pon(b''.join(x[1] for x in inst), 16)
oc = pon(b''.join(struct.pack('<iHHfffHHII4fHH', cid, *(ids * 2)[:2], corte, ces, esc, nj, nk, oj, ok, *bs, im, 0) for cid, ids, corte, ces, esc, nj, nk, oj, ok, bs, im in clases), 16)
oe = pon(b''.join(struct.pack('<3f', *p) for p in ord_), 16); os_ = pon(struct.pack('<%dH' % (len(cielo) + 4), *cielo, *estrellas), 4)
nin = [sum(x[0] == t for x in inst) for t in range(4)]
while len(blob) % 64: blob.append(0)
it = len(blob); blob[ot:ot + nt_] = tabla_tex(it); blob.extend(tblob); blob[88:92] = struct.pack('<I', it)
blob[0:88] = struct.pack('<4s21I', b'RAC1', len(blob), len(texs), ot, len(mallas), om, *nin, oi, len(clases), oc, len(ord_), oe, len(cielo), os_, g_o, n, cid2.get(0, 0), *[max(0, cid2.get(q, 0)) for q in (next((c for c in sorted(cid2, key=lambda c: -clases[cid2[c]][5]) if c), 0),)], len(rejilla))
sal.write_bytes(blob)
nm = ['terreno/ties', 'shrubs', 'cielo', 'con piel', 'mobys fijos']
for f in range(5): print(f'{nm[f]}: {total[f,"t"]} tri, {total[f,"v"]} vert ({total[f,"v"]/max(1,total[f,"t"]):.2f} por tri)')
print(f'instancias {nin}, texturas {len(texs)}, estaciones {len(ord_)}, clases {[(nombres.get(c[0], c[0]), c[5], c[6], [mallas[i][4] for i in c[1]], c[2]) for c in clases]}')
print(f'{len(blob)/1e6:.2f} MB en {time.time()-t0:.0f} s')
if falla: print('clases que no se pudieron leer', falla)
