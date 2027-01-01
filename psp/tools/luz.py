"""Luz horneada del terreno y los objetos fijos. El juego la calcula una vez, al cargar el nivel, con el color guardado, las luces del nivel y las de punto,
y la deja en su memoria: un color por punto del terreno y 64 por objeto fijo. Aquí se lee de esa memoria (work/ramN.bin). 128 es el color de la textura."""
import heapq, inspect, struct
import numpy as np

def lector(modulo, cambios):
    """Vuelve a crear un lector de OpenRAC con unas líneas cambiadas, para que también diga de qué color es cada vértice."""
    s = inspect.getsource(modulo)
    for a, b in cambios: assert s.count(a) == 1, a; s = s.replace(a, b)
    exec(compile(s, modulo.__file__, 'exec'), modulo.__dict__)
def prepara(terrain, ties):
    lector(terrain, [('            raise FormatError("terrain face index outside the vertex infos")\n        mesh.add_face(("terrain", textures[material]), face)\n    return mesh\n',
                      '            raise FormatError("terrain face index outside the vertex infos")\n        mesh.add_face(("terrain", textures[material]), face)\n    mesh.indice = [i[3] // 2 for i in infos]\n    return mesh\n')])
    lector(ties, [('    mesh = Mesh(name)\n', '    mesh = Mesh(name); mesh.indice = []\n'),
                  ('        writes = {}\n', '        writes, cuales = {}, {}\n        nr = len(regular) // 16; colores = data[start + (entry[8] + entry[9]) * 16:]; de = (nr + 3) & ~3\n        indices = list(colores[:nr]) + [colores[de + 4 * j] for j in range(len(raw) - nr)]\n'),
                  ('        for x, y, z, first, s, t, q, second in raw:\n', '        for (x, y, z, first, s, t, q, second), cual in zip(raw, indices):\n'),
                  ('            for address in {first, second} - {0}:\n', '            for address in {first, second} - {0}:\n                cuales[address] = cual\n'),
                  ('                primitive.append(len(mesh.positions))\n', '                primitive.append(len(mesh.positions)); mesh.indice.append(cuales[address])\n')])

class Luz:
    def __init__(self, ram, donde):      # donde: dirección de Veldin -> dirección en este nivel
        U = lambda a: struct.unpack_from('<I', ram, donde(a))[0]
        self.ram, self.T, self.nt, self.M, self.nm = ram, U(0x16100c), U(0x161010), U(0x161088), U(0x16108c)
    def terreno(self, i):
        r = self.T + i * 64; p, = struct.unpack_from('<I', self.ram, r + 16); o, = struct.unpack_from('<H', self.ram, r + 0x1e)
        return np.frombuffer(self.ram, np.uint8, self.ram[r + 0x29] * 16, p + o).reshape(-1, 4)[:, :3] / 128
    def objeto(self, i): return np.frombuffer(self.ram, np.uint8, 256, self.M + i * 0x1c0 + 0x40).reshape(64, 4)[:, :3] / 128

class Normales:
    """Hacia dónde mira cada punto del escenario, en 7 bits: lo usan las luces de explosiones y disparos (junto/luces.h). 128 direcciones repartidas en espiral."""
    def __init__(self, lv, unpack):
        k = np.arange(128); z = 1 - (2 * k + 1) / 128; r = np.sqrt(1 - z * z); f = k * 2.39996323; self.dir = np.stack([np.cos(f) * r, np.sin(f) * r, z], 1)
        self.b = lv.block(unpack('<I', lv.index, 8)[0]); self.t, = unpack('<I', self.b); self.lv, self.u = lv, unpack
    def codigo(self, n): return (n @ self.dir.T).argmax(1).tolist()
    def terreno(self, i, cod=True):
        o = self.t + i * 64; b = self.b; p = self.t + self.u('<I', b, o + 16)[0] + self.u('<H', b, o + 0x30)[0] + 16
        r = np.frombuffer(b, np.dtype([('p', '<u2'), ('a', 'u1'), ('e', 'u1'), ('r', '<u4')]), b[o + 0x3c], p); a, e = r['a'] * (np.pi / 128), r['e'] * (np.pi / 128)
        n = np.stack([np.cos(a) * np.cos(e), np.sin(a) * np.cos(e), np.sin(e)], 1); return self.codigo(n) if cod else n
    def objeto(self, d): return self.codigo(np.frombuffer(d, '<i2', 256, self.u('<I', d, 12)[0]).reshape(64, 4)[:, :3] / 32768)

def _parte(X):
    c = X[((X - X.mean(0)) ** 2).sum(1).argmax()]; c = np.stack([c, X[((X - c) ** 2).sum(1).argmax()]])
    for _ in range(12):
        a = ((X[:, None] - c[None]) ** 2).sum(2).argmin(1)
        if a.min() == a.max(): return None
        c = np.stack([X[a == k].mean(0) for k in (0, 1)])
    return a
def grupos(clases, tope, mallas):
    """clases: id -> (colores de cada objeto (n, 192), peso de cada uno, bytes de una copia del modelo, mallas por copia). Reparte `tope` bytes en copias con
    luz propia, primero donde más error quitan por byte. Devuelve id -> [(índices de los objetos, colores)] y el error medio que queda."""
    R = {c: [] for c in clases}; H = []; n = 0; err0 = tot = 0
    def mete(c, k):
        nonlocal n
        X, w, b, nm = clases[c]; x = X[k]; e = (((x - x.mean(0)) ** 2).sum(1) * w[k]).sum(); a = _parte(x) if len(k) > 1 and e > 1e-3 else None
        if a is None: R[c].append(k); return
        h = [k[a == q] for q in (0, 1)]; g = e - sum((((X[q] - X[q].mean(0)) ** 2).sum(1) * w[q]).sum() for q in h); n += 1; heapq.heappush(H, (-g / b, n, c, k, h))
    for c, (X, w, b, nm) in clases.items(): mete(c, np.arange(len(X)))
    while H:
        _, _, c, k, h = heapq.heappop(H); b, nm = clases[c][2:]
        if b > tope or nm > mallas: R[c].append(k); continue
        tope -= b; mallas -= nm
        for q in h: mete(c, q)
    S = {c: [(k, clases[c][0][k].mean(0).reshape(64, 3)) for k in v] for c, v in R.items()}
    e = sum(((clases[c][0][k] - m.ravel()) ** 2).sum() for c, v in S.items() for k, m in v); return S, (e / max(1, sum(x[0].size for x in clases.values()))) ** .5
