"""efectos.py disco.iso salida.bin [hoja.png]: texturas de partículas y de efectos del nivel (humo, chispas, rayos, estelas),
y los mensajes de ayuda de Veldin en español, con los botones de la PSP.
Salida: 'EFE1', cantidad de partículas, cantidad de efectos, tamaño, mensajes, posición de su tabla (fila, texto); una fila por textura
(paleta, imagen, ancho, alto); paletas y dibujos de 8 bits en el orden que prefiere el GE. Los dibujos de más de 64 de lado se reducen a la mitad, menos las letras."""
import sys, os, re, struct
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ref', 'openrac', 'tools', 'extract'))
from pathlib import Path
from disc import Disc
from level import load_level
from formats import wad
with Disc(Path(sys.argv[1])) as d: lv = load_level(d, d.survey()['levels'][int(sys.argv[4]) if len(sys.argv) > 4 else 0])
D = lv.stored['core_data']; D = bytes(wad(D) if D[:3] == b'WAD' else D); pb, eb = struct.unpack('<II', lv.index[0x64:0x6c])
filas = [(pb + p, pb + t, n, n) for p, _, t, n in (struct.unpack('<4i', x) for x in lv.table(0x50, 16))]; nP = len(filas)
filas += [(eb + p, eb + t, w, h) for p, t, w, h in (struct.unpack('<4i', x) for x in lv.table(0x58, 16))]
def swizzle(p, w, h): return b''.join(p[(y + j) * w + x:(y + j) * w + x + 16] for y in range(0, h, 8) for x in range(0, w, 16) for j in range(8))
cuerpo = bytearray(); hechos = {}; tab = []; base = 24 + len(filas) * 12; base = (base + 63) & ~63; vistas = []
def pon(b):
    b = bytes(b)
    if b not in hechos: hechos[b] = base + len(cuerpo); cuerpo.extend(b); cuerpo.extend(bytes(-len(cuerpo) % 64))
    return hechos[b]
for nf, (p, t, w, h) in enumerate(filas):
    q = D[p:p + 1024]; im = D[t:t + w * h]; pal = b''
    for i in range(256): c = q[((i & 0xE7) | ((i & 8) << 1) | ((i & 16) >> 1)) * 4:][:4]; pal += bytes((c[0], c[1], c[2], min(255, c[3] * 2)))
    while (w > 64 or h > 64) and nf - nP not in (1, 2, 3):      # las tres letras del juego van enteras
        im = b''.join(im[y * w:(y + 1) * w:2] for y in range(0, h, 2)); w //= 2; h //= 2
    vistas.append((pal, im, w, h)); tab.append(struct.pack('<IIHH', pon(pal), pon(swizzle(im, w, h)), w, h))
g = lv.stored['gameplay_pal']; g = bytes(wad(g) if g[:3] == b'WAD' else g)
def ayuda(i):
    o, = struct.unpack_from('<I', g, i * 4); n, = struct.unpack_from('<I', g, o); r = []
    for k in range(n): t, ide, v, _ = struct.unpack_from('<4i', g, o + 8 + k * 16); r.append((ide, v, g[o + t:g.index(b'\0', o + t)]))
    return r
VOCES = [0, 1, 2, 3, 7, 8, 9, 64, 65, 66, 67, 74, 76, 79, 80, 114, 115, 116, 118, 119, 121, 145, 146, 147]      # las mismas de sonido.py
LETRA = {0x9c: 'ó', 0x84: 'á', 0x94: 'í', 0x8c: 'é', 0xa4: 'ú', 0xa9: 'ñ', 0xae: '¡', 0xaf: '¿', 0x88: 'E', 0x98: 'O', 0x80: 'A', 0x90: 'I', 0xa0: 'U', 0xa8: 'N', 0xa7: 'u', 0xad: '', 1: '\1', 8: '\x08', 12: '\x0c',
         0x10: 'X', 0x11: 'círculo', 0x12: 'triángulo', 0x13: 'cuadrado', 0x14: 'L', 0x15: 'R', 0x16: 'L2', 0x17: 'R2', 0x18: 'la cruceta', 0x19: 'el stick'}
PROPIO = {20002: 'La cruceta mueve la cámara.'}      # el original habla del segundo stick
es = {i: t for i, _, t in ayuda(8)}; mens = []
for k, (i, v, _) in enumerate(ayuda(4)):
    if v not in VOCES or i not in es: continue
    t = ''.join('\x0c%s\x08' % LETRA[c] if 0x10 <= c <= 0x19 else LETRA[c] if c in LETRA else chr(c) for c in es[i]).replace('""', '"'); t = re.sub(' +([.,])', r'\1', t)
    if v in PROPIO or i in PROPIO: t = PROPIO.get(i, t)
    mens.append((k, t.strip().encode() + b'\0'))
for i in es:      # nombres de objetos y lo que dicen los personajes: fila = número del texto (20000 en adelante)
    if i < 20000 or 20640 <= i < 20900: continue
    t = ''.join('\x0c%s\x08' % LETRA[c] if 0x10 <= c <= 0x19 else LETRA[c] if c in LETRA else chr(c) for c in es[i]).replace('""', '"'); mens.append((i, t.strip().encode() + b'\0'))
at = base + len(cuerpo); q = at + len(mens) * 8; tt = b''; tx = b''
for k, t in mens: tt += struct.pack('<iI', k, q + len(tx)); tx += t
cuerpo += tt + tx
s = struct.pack('<4s5I', b'EFE1', nP, len(filas) - nP, base + len(cuerpo), len(mens), at) + b''.join(tab); s += bytes(base - len(s)) + cuerpo; open(sys.argv[2], 'wb').write(s); print(nP, len(filas) - nP, len(mens), 'mensajes', len(s) // 1024, 'KB')
if len(sys.argv) > 3:
    from PIL import Image
    H = Image.new('RGB', (12 * 66, 7 * 66), (60, 60, 90))
    for i, (pal, im, w, h) in enumerate(vistas):
        r = Image.new('RGBA', (w, h)); r.putdata([tuple(pal[x * 4:x * 4 + 4]) for x in im]); k = i if i < nP else i - nP + 48; r = r.resize((w * 2, h * 2) if w <= 32 else (w, h)); H.paste(r, (k % 12 * 66, k // 12 * 66), r)
    H.save(sys.argv[3])
