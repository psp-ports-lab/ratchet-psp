"""Tiras más largas para el GE. No cambia ningún triángulo: solo el orden y los vértices repetidos. No importa el sentido, porque no se descartan caras.
une: 0 no une tiras; 1 une solo las que comparten un vértice en la punta (no cuesta vértices); 2 además une el resto con dos vértices repetidos."""
from collections import defaultdict
def tiras(tris, une=2, tope=60000):
    arista = defaultdict(list); tris = [t for t in tris if len(set(t)) == 3]
    for i, (a, b, c) in enumerate(tris):
        for e in ((a, b), (b, c), (a, c)): arista[e if e[0] < e[1] else (e[1], e[0])].append(i)
    libre = [True] * len(tris); r = []
    vec = [{j for e in ((a, b), (b, c), (a, c)) for j in arista[e if e[0] < e[1] else (e[1], e[0])]} - {i} for i, (a, b, c) in enumerate(tris)]
    grado = [len(v) for v in vec]; cubos = defaultdict(set)      # se empieza por los triángulos con menos vecinos libres: dejan menos restos sueltos
    for i, g in enumerate(grado): cubos[min(g, 4)].add(i)
    def vecino(a, b, usa):
        m = -1
        for j in arista[(a, b) if a < b else (b, a)]:
            if libre[j] and j not in usa and (m < 0 or grado[j] < grado[m]): m = j
        return m
    def crece(s, usa):      # con un vértice repetido la tira puede doblar y seguir por el otro lado
        while True:
            i = vecino(s[-2], s[-1], usa)
            if i < 0 and len(s) > 2 and s[-3] != s[-1] and s[-3] != s[-2]:
                i = vecino(s[-3], s[-1], usa)
                if i >= 0: s.insert(-1, s[-3])
            if i < 0: return
            usa.add(i); a, b = s[-2:]; s.append(next(v for v in tris[i] if v != a and v != b))
    while True:
        i = next((next(iter(cubos[g])) for g in range(5) if cubos[g]), -1)
        if i < 0: break
        a, b, c = tris[i]; mejor = None
        for ini in ((a, b, c), (b, c, a), (c, a, b)):
            s, usa = list(ini), {i}; crece(s, usa); s.reverse(); crece(s, usa); v = len(s) - 1.25 * len(usa)
            if mejor is None or v < mejor[2]: mejor = (s, usa, v)
        for j in mejor[1]:
            libre[j] = False; cubos[min(grado[j], 4)].discard(j)
        for j in mejor[1]:
            for k in vec[j]:
                if libre[k]: cubos[min(grado[k], 4)].discard(k); grado[k] -= 1; cubos[min(grado[k], 4)].add(k)
        r.append(mejor[0])
    if not une: return r
    punta = defaultdict(set); queda = set(range(len(r)))      # ...a b + b c d... : los dos triángulos del medio son vacíos y no hay vértices de más
    for i, s in enumerate(r): punta[s[0]].add(i); punta[s[-1]].add(i)
    def saca(i): queda.discard(i); punta[r[i][0]].discard(i); punta[r[i][-1]].discard(i); return r[i]
    sal = []
    while queda:
        s = list(saca(min(queda)))
        while True:
            c = punta[s[-1]]
            if c: q = saca(min(c)); s += q if q[0] == s[-1] else q[::-1]; continue
            c = punta[s[0]]
            if c: q = saca(min(c)); s = (q if q[-1] == s[0] else q[::-1]) + s; continue
            break
        sal.append(s)
    if une > 1:
        s = sal[0] if sal else []
        for q in sal[1:]: s += [s[-1], q[0]] + q
        sal = [s] if s else []
    return [s[i:i + tope] for s in sal for i in range(0, max(1, len(s) - 2), tope - 2)]
def triangulos(ts): return sorted(tuple(sorted(s[i:i + 3])) for s in ts for i in range(len(s) - 2) if len(set(s[i:i + 3])) == 3)
