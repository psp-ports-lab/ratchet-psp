"""La escena 3D de la pantalla de título: el nivel chico que el disco trae aparte (tabla global 0x14e8) y lo que hacen sus cinco actores.

`carga` la deja como si fuera un nivel más, para que la lean los lectores de siempre: es el mismo índice con las tablas en otro orden (TitleScreenHeader en
transition.c de OpenRAC/rac1-decomp, GPL-3.0). Que se podía leer así lo mostró load_title, del extractor de OpenRAC (MIT, Kryštof "Lynder063" Malinda), que
sigue a TitleWorld de ReRAC (licencia ISC, Copyright (c) 2026 ReRAC contributors). La luz sigue la descripción de lighting.py y ReRAC, con cuentas propias.
"""
import math, struct
import numpy as np
import level as L
from formats import unpack, wad

ID, BASE, SECTOR = 99, 0x100, 2048
CUADROS, TROZO = 1398, 96      # la escena entera y lo que trae cada pedazo comprimido
TABLA_NORMAL = 0x165600      # 256 pares (coseno, seno) en el ejecutable

def carga(d, info, exe):
    ref = next(r for r in info['global_references'] if r['group'] == 'unknown_wad'); z = L.decoded(d.sectors(ref['lba'], (ref['bytes'] + SECTOR - 1) // SECTOR))
    h = unpack('<34i', z); assert 0 < h[1] <= len(z); c = bytearray(BASE)
    def tabla(a, n): struct.pack_into('<2i', c, a, h[n], h[n + 1] + BASE)
    for a, n in ((0, 2), (0x18, 6), (0x20, 8), (0x28, 10), (0x30, 12), (0x38, 14), (0x40, 16), (0x48, 18), (0x50, 20), (0x58, 22)): tabla(a, n)
    data = z[h[1]:]
    for a, v in ((8, h[4]), (0x10, h[5]), (0x60, h[24]), (0x64, h[25]), (0x68, h[26]), (0x6c, h[27] + BASE), (0x8c, len(data)), (0x90, h[28]), (0x94, h[29])): struct.pack_into('<i', c, a, v)
    lv = L.Level(ID, b'', {'gs_ram': z[h[0]:h[1]], 'occlusion': bytes(16), 'cab': z[:h[1]]}, bytes(c) + z[:h[1]], data, data[h[31]:], {'entry_point': 0, 'sections': []})
    lv.boundaries = L.core_boundaries(lv); lv.textures = L.textures(lv, z[h[0]:h[1]]); lv.cab = h
    lv.trozos = []; lista = h[32]
    for i in range(70):
        o, n = unpack('<2i', data, lista + i * 8)
        if not n: break
        lv.trozos.append(L.decoded(data[lista + SECTOR + o:lista + SECTOR + o + n]))
    assert unpack('<H', lv.trozos[0])[0] == CUADROS and len(lv.trozos) == -(-CUADROS // TROZO)
    k = unpack('<3fI4f', lv.trozos[0], unpack('<i', lv.trozos[0], 16)[0]); lv.ojo = np.array(k[:3]); lv.ab = k[7]
    a, b, g = k[4:7]; R = lambda i, j, t: np.array([[1. if p == q else 0 for q in range(3)] for p in range(3)]) + _giro(i, j, t)
    m = (R(0, 1, g) @ R(2, 0, b) @ R(1, 2, a)).T      # filas: lo que deja sceVu0RotMatrix X, Y y Z
    lv.ejes = np.array([-m[2], -m[0], m[1]])      # frente, izquierda y arriba, como los guarda el juego
    p, = struct.unpack_from('<I', exe, 0x1c); t, n = struct.unpack_from('<2H', exe, 0x2a)
    for i in range(n):
        ti, of, va, _, fs = struct.unpack_from('<5I', exe, p + i * t)
        if ti == 1 and va <= TABLA_NORMAL and TABLA_NORMAL + 2048 <= va + fs: lv.cs = np.frombuffer(exe, '<f4', 512, of + TABLA_NORMAL - va).reshape(256, 2)
    return lv
def _giro(i, j, t):
    m = np.zeros((3, 3)); m[i, i] = m[j, j] = math.cos(t) - 1; m[i, j] = -math.sin(t); m[j, i] = math.sin(t); return m

def ve(lv, e, margen=1.):
    """¿Entra la esfera en la vista? La cámara no se mueve, así que lo demás no hace falta."""
    v = np.array(e[:3]) - lv.ojo; r = e[3] + margen; z, x, y = lv.ejes @ v
    ty = .63 * .75; tx = ty * 16 / 9; return z > -r and abs(x) - z * tx < r * math.hypot(1, tx) and abs(y) - z * ty < r * math.hypot(1, ty)

class Luz:
    """La luz que el juego calcula al cargar: el color guardado más las dos luces de su fila. Mismas funciones que luz.Luz, que la lee de la memoria."""
    def __init__(self, lv, ties):
        self.lv = lv; g = lv.gameplay; self.fila = self.filas(g); self.b = lv.block(unpack('<I', lv.index, 8)[0]); self.t, self.nt = unpack('<II', self.b)
        self.at, = unpack('<I', g, 0x34); self.nm, = unpack('<I', g, self.at); self.nor = {}
        for en in lv.table(0x20, 32): s, c = unpack('<II', en); d = lv.block(s); self.nor[c] = np.frombuffer(d, '<i2', 256, unpack('<I', d, 12)[0]).reshape(64, 4)[:, :3] / 32768
    @staticmethod
    def filas(g):
        a, = unpack('<I', g, 4); n = min(12, unpack('<i', g, a)[0]); f = np.zeros((16, 16), '<f4'); f[:n] = np.frombuffer(g, '<f4', n * 16, a + 16).reshape(n, 16); return f
    def _filas(self, s):
        """Dos filas del nivel mezcladas según el número: fila, otra fila y peso de la segunda, de 256"""
        A = self.fila[s & 15]; w = (s >> 8 & 255) / 256
        if not w: return A
        r = A * (1 - w) + self.fila[s >> 4 & 15] * w
        for k in (4, 12): r[k:k + 3] /= np.linalg.norm(r[k:k + 3]) or 1
        return r
    def _suma(self, base, n, f):
        r = base / 128
        for k in (0, 8): d = n @ f[k + 4:k + 7]; r = r + np.maximum(d, d * f[k + 3])[:, None] * f[k:k + 3]
        return r
    def _base(self, c): c = np.asarray(c, 'i4'); return np.stack([(c >> s & 31) << 3 for s in (0, 5, 10)], 1)
    def terreno(self, i):
        o = self.t + i * 64; b = self.b; uno, = struct.unpack_from('b', b, o + 0x34); p = self.t + unpack('<I', b, o + 16)[0] + unpack('<H', b, o + 0x30)[0] + 16
        r = np.frombuffer(b, np.dtype([('p', '<u2'), ('a', 'u1'), ('e', 'u1'), ('c', '<u2'), ('s', '<u2')]), b[o + 0x3c], p); ca, ce = self.lv.cs[r['a']], self.lv.cs[r['e']]
        n = -np.stack([ca[:, 0] * ce[:, 0], ca[:, 1] * ce[:, 0], ce[:, 1]], 1); s = np.full(len(r), uno & 15) if uno >= 0 else r['s']; out = np.zeros((len(r), 3))
        for q in np.unique(s): k = s == q; out[k] = self._suma(self._base(r['c'][k]), n[k], self._filas(int(q)))
        return np.clip(out, 0, 255 / 128)
    def objeto(self, i):
        o = self.at + 16 + i * 0xe0; g = self.lv.gameplay; M = np.array(unpack('<16f', g, o + 16)).reshape(4, 4)[:3, :3]; M /= np.linalg.norm(M, axis=1)[:, None]; f = self._filas(unpack('<I', g, o + 0xd0)[0] & 0xffff)
        return np.clip(self._suma(self._base(unpack('<64H', g, o + 0x50)), -self.nor[unpack('<i', g, o)[0]] @ M, f), 0, 243 / 128)
    def planta(self, t, d):
        n = np.frombuffer(d, '<i2', 96, unpack('<I', d, 0x2c)[0]).reshape(24, 4)[:, :3] / 32768; M = np.array(t['matrix']).reshape(4, 4)[:3, :3]; M /= np.linalg.norm(M, axis=1)[:, None]
        return np.clip(self._suma(np.array([t['colour']] * 24), -n @ M, self._filas(t['directional_lights'] & 0xffff)), 0, 243 / 128)

def actores(lv):
    """vuelo.bin: la cámara, la niebla, las luces y los cinco objetos como los tiene el juego en memoria, con su pose en cada cuadro de la animación (uno cada
    dos de pantalla). Las posiciones son desde el comienzo del archivo; el programa las corrige al leerlo."""
    b = bytearray(64)
    def pon(x, al=16):      # devuelve dónde quedó
        while len(b) % al: b.append(0)
        o = len(b); b.extend(x); return o
    g = lv.gameplay; a, = unpack('<I', g); fondo = unpack('<6i', g, a); cerca, lejos, ic, il = unpack('<4f', g, a + 24); luz = Luz.filas(g)
    ajustes = pon(struct.pack('<3f9ff6i4f', *lv.ojo, *lv.ejes.ravel(), lv.ab, *fondo, lejos, (il - ic) / (lejos - cerca) * 1024, ic, il)); luces = pon(luz.tobytes())
    cl = {unpack('<ii', en)[1]: lv.block(unpack('<ii', en)[0]) for en in lv.table(0x18, 32) if unpack('<i', en)[0]}; na, = unpack('<H', lv.trozos[0], 12); np_ = CUADROS // 2; fichas = b''
    for k in range(na):
        clase = unpack('<i', lv.trozos[0], unpack('<i', lv.trozos[0], 20 + k * 4)[0])[0]; d = cl[clase]; nj = d[8]; rep = pon(d[unpack('<i', d, 0x18)[0]:][:nj * 16]) if nj else 0; pos, cua = [], []
        for c in lv.trozos:
            ini = unpack('<%di' % na, c, 20); todos = sorted({len(c), unpack('<i', c, 16)[0], *ini, *(unpack('<4i', c, o)[3] for o in ini)}); o = ini[k]; ac = unpack('<4i', c, o); assert ac[0] == clase
            q = o + 16; nc = c[q + 16]; fr = [q + x for x in unpack('<%dI' % nc, c, q + 28)]; todos = sorted({*todos, *fr})
            for i in range(TROZO // 2):
                if len(pos) == np_ or i >= nc: break
                pos.append(c[ac[3] + i * 16:ac[3] + i * 16 + 16]); cua.append(pon(c[fr[i]:next(x for x in todos if x > fr[i])]))
        while len(pos) < np_: pos.append(pos[-1]); cua.append(cua[-1])
        esc, = unpack('<f', d, 0x24); fichas += struct.pack('<2i2f4i', clase, nj, esc, unpack('<4f', d, 0x30)[3] / 1024 * esc * 1.5 + 2, rep, pon(b''.join(pos)), pon(struct.pack('<%dI' % np_, *cua)), 24 if d[6] else 0)
    f = pon(fichas); objetos = pon(bytes(256 * (na + 1) + 32 * na), 256); z = lv.stored['cab']; h = lv.cab
    # el logo (32 bits) y «Press Start» en los cinco idiomas del disco europeo (8 bits; la paleta de la PS2 trae cruzados los grupos de 8 colores)
    logo = pon(lv.core[h[33]:h[33] + 256 * 128 * 4], 64); letras = []
    for i in range(4, 9):
        pa, im, w, a = unpack('<4i', z, h[23] + i * 16); assert (w, a) == (256, 128); q = np.frombuffer(lv.core, np.uint8, 1024, h[26] + pa).reshape(8, 2, 2, 8, 4).transpose(0, 2, 1, 3, 4).reshape(256, 4).copy(); q[:, 3] = np.minimum(255, q[:, 3].astype(int) * 2)
        letras += [pon(q.tobytes(), 64), pon(lv.core[h[26] + im:h[26] + im + w * a], 64)]
    b[:64] = struct.pack('<4s15i', b'VUE1', len(b), np_, na, ajustes, luces, f, objetos, logo, pon(struct.pack('<10i', *letras)), *[0] * 6); b[4:8] = struct.pack('<i', len(b)); return bytes(b)

def secuencia(lv, clase):
    """La animación de un actor, como si fuera de su clase: Ratchet no trae ninguna propia en este archivo y sin eso no se leen sus huesos"""
    c = lv.trozos[0]
    for o in unpack('<%di' % unpack('<H', c, 12)[0], c, 20):
        if unpack('<i', c, o)[0] == clase: return [('titulo', c[o + 16:], 0)]
