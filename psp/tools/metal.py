"""Lo que brilla como metal en los personajes y objetos: unos paquetes aparte, sin coordenadas de textura. El juego las saca de la normal vista desde
la cámara y pinta encima la textura de reflejo del nivel (cromo o vidrio). La PSP hace la misma cuenta con su mapa de entorno.

Los paquetes empiezan en el número +7 de la clase y son +6. La cabecera de sus vértices trae cuántos son; cada uno ocupa 16 bytes: posición (3 cortos),
dos ángulos de la normal, tres matrices, cuántas usa y tres pesos (de 256).
"""
import struct
import moby_class as mc
from formats import FormatError, Texture, span, unpack
from mesh import Mesh

CROMO, VIDRIO = ('metal', -2), ('metal', -3)

def malla_metal(dat, nombre='metal'):
    """La malla de metal de una clase, con sus pesos, o None."""
    if not dat[6]: return None
    tabla, = unpack('<i', dat); m = Mesh(nombre, normals=[]); m.skins = []; tex = None
    for i in range(dat[6]):
        lo, ls, _, tb, _, _, _, tr = unpack('<IHHIBBBB', dat, tabla + (dat[7] + i) * 16)
        v = mc.unpacks(span(dat, lo, ls * 16)); n, = unpack('<I', dat, tb); base = len(m.positions)
        if [c[0] for c in v] not in ([mc.INDICES], [mc.INDICES, mc.GS_BLOCKS]) or v[0][1] != mc.INDEX_ADDRESS or n != tr: raise FormatError('paquete de metal raro')
        for k in range(n):
            x, y, z, a, e, h0, h1, h2, nh, w0, w1, w2, _ = unpack('<3h10B', dat, tb + 16 + k * 16)
            m.positions.append((x / 1024, y / 1024, z / 1024)); m.uvs.append((0, 0)); m.normals.append(mc.normal(a, e))
            m.skins.append(((h0, 256),) if nh < 2 else tuple((h, w) for h, w in ((h0, w0), (h1, w1), (h2, w2))[:nh] if w))
        ix = v[0][3]; sec, bl = [ix[2]], []
        if len(v) > 1:
            q = v[1][3]
            for b in range(v[1][2] // 4): bl.append(unpack('<i', q, b * 64 + 32)[0]); sec.append(q[b * 16 + 12])
        emp, s, b = [], 0, 0
        for y in ix[4:]:
            if y == 0:
                y, s = sec[s], s + 1
                if y == 0: break
                tex, b = bl[b], b + 1; y |= 0x80
            if not 0 < y & 0x7f <= n: raise FormatError('índice de metal fuera de lugar')
            emp.append(((y & 0x7f) - 1, not y & 0x80, tex))
        else: raise FormatError('lista de metal sin final')
        emp = emp[:-3]
        for k in range(2, len(emp)):
            c, pinta, t = emp[k]
            if not pinta: continue
            if t not in (-2, -3): raise FormatError(f'metal con textura {t}')
            f = (base + emp[k - 2][0], base + emp[k - 1][0], base + c)
            if len(set(f)) == 3: m.faces.setdefault(('metal', t), []).append(f)
    return m if m.faces else None

def texturas(lv, gs):
    """Cromo de 128 x 128 y vidrio de 64 x 64: sus lugares en la memoria de la gráfica están en el índice del nivel."""
    ct, cp, vt, vp = unpack('<4I', lv.index, 0x90)
    return {CROMO: Texture(128, 128, gs[ct:ct + 16384], gs[cp:cp + 1024]), VIDRIO: Texture(64, 64, gs[vt:vt + 4096], gs[vp:vp + 1024])}
