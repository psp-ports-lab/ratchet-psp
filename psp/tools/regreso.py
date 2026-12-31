"""Arma regreso.bin de un nivel (ver psp/junto/regreso.h) con dos capturas del simulador de arranque:
la normal y otra en la que se crean todos los objetos, de donde salen los que en la primera visita no están.
  regreso.py normal.cap todos.cap salida.bin"""
import bisect, os, struct, sys


def lee(ruta):
    d = open(ruta, 'rb').read(); m, nr, ne, base, nst, comun, lo, tam, grupos = struct.unpack_from('<9I', d); assert m == 0x31504143, ruta
    p = 36; reg = [struct.unpack_from('<8i', d, p + 32 * i) for i in range(nr)]; p += 32 * nr
    enl = [struct.unpack_from('<IIi', d, p + 12 * i) for i in range(ne)]; p += 12 * ne
    mob = [d[p + 256 * i:p + 256 * i + 256] for i in range(nst)]; p += 256 * nst
    ex = [struct.unpack_from('<202i', d, p + 808 * i) for i in range(nst)]; p += 808 * nst
    var = d[p:p + tam]; assert len(var) == tam, ruta
    v = [struct.unpack_from('<I', x, 0x78)[0] for x in mob]; orden = sorted(set(x for x in v if x))
    largo = {a: (b - a) for a, b in zip(orden, orden[1:])}
    if orden: largo[orden[-1]] = lo + tam - orden[-1]
    return dict(reg=reg, enl=enl, base=base, comun=comun, mob=mob, ex=ex, v=v, orden=orden, largo=largo, var=var, lo=lo, grupos=grupos)


def main():
    a, t = lee(sys.argv[1]), lee(sys.argv[2]); n = len(a['reg']); assert n == len(t['reg']) and [r[1:7] for r in a['reg']] == [r[1:7] for r in t['reg']], 'las dos capturas no coinciden'
    dueno = lambda c: {r[7]: k for k, r in enumerate(c['reg']) if r[7] >= 0}
    rel = []; quien = set()
    for c, nuevo in ((a, False), (t, True)):
        du = dueno(c); por = {}
        for i, v in enumerate(c['v']):
            if v and i in du: por[v] = du[i]
        for tipo, dir_, val in c['enl']:
            if tipo & 255 == 3: continue
            j = bisect.bisect_right(c['orden'], dir_) - 1
            if j < 0: continue
            v = c['orden'][j]
            if dir_ >= v + c['largo'][v] or v not in por: continue
            k = por[v]
            if (a['reg'][k][7] < 0) != nuevo: continue      # cada objeto sale de una sola captura
            if tipo == 0: quien.add(k); rel.append((k, 0, dir_ - v, val))
            elif nuevo and tipo == 1:
                ini = struct.unpack_from('<I', c['var'], dir_ - c['lo'])[0]; rel.append((k, 1, dir_ - v, ini - v))
            elif nuevo and tipo == 2: rel.append((k, 2, dir_ - v, val))
    comun = {(k, off): val for k, tp, off, val in rel if tp == 2}; rel = [r for r in rel if r[1] < 2]
    for k, r in enumerate(a['reg']):
        if r[7] >= 0:
            x = a['ex'][r[7]]; rel += [(k, 2, y & 0xffff, y >> 16) for y in x[2:2 + x[1]]]
    rel += [(tp >> 8, 3, d_, val) for tp, d_, val in a['enl'] if tp & 255 == 3]
    cab = 32; obj = b''; datos = bytearray(); ini = cab + 24 * n + 12 * len(rel) + 15 & ~15; nuevos = 0
    for k in range(n):
        _, clase, id_, gru, regla, s6, s7, ind = a['reg'][k]; c = a if ind >= 0 else t; i = c['reg'][k][7]; assert i >= 0, (k, a['reg'][k])
        v = c['v'][i]; tam = c['largo'].get(v, 0); lee_ = c['ex'][i][0]
        var = bytearray(c['var'][v - c['lo']:v - c['lo'] + tam]) if v else bytearray()
        if ind < 0:
            nuevos += 1
            for (q, off), val in comun.items():
                if q == k: struct.pack_into('<I', var, off, a['comun'] + val)
        lleva = ind < 0 or lee_ or k in quien or regla & 16 or regla & 7      # del que ya no está se reparten las variables
        d = 0
        if lleva: d = ini + len(datos); datos += c['mob'][i] + var; datos += bytes(-len(datos) % 16)
        obj += struct.pack('<6h4B2I', clase, max(id_, -1), s6, s7, ind, 0, gru & 255, regla & 255, bool(lee_), 0, tam, d)
    rels = b''.join(struct.pack('<HHIi', *r) for r in rel)
    falta = ini - (cab + len(obj) + len(rels))
    sal = struct.pack('<4s7I', b'REG1', n, len(rels) // 12, ini, len(a['mob']), a['base'], ini + len(datos), a['grupos']) + obj + rels + bytes(falta) + datos
    os.makedirs(os.path.dirname(sys.argv[3]) or '.', exist_ok=True); open(sys.argv[3], 'wb').write(sal); print(f'{n} objetos, {nuevos} que aparecen despues, {len(rels) // 12} enlaces, {sum(1 for x in a["ex"] if x[0])} leen lo guardado, {len(sal) >> 10} KB')


main()
