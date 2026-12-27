"""marcador.py disco.iso salida.bin: saca del disco los dibujos del marcador (burbujas de vida, tornillo, botones) y los junta con las letras.
Salida: 'HUD1', ancho de 103 letras, paleta de 256 colores y una imagen de 256x256 de 8 bits con el orden que prefiere el GE.
Las letras son de la fuente que trae Pillow (Aileron, dominio público)."""
import sys, os, struct
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ref', 'openrac', 'tools', 'extract'))
from PIL import Image, ImageDraw, ImageFont
from pathlib import Path
from disc import Disc
from level import load_level
from formats import wad
u = struct.unpack_from
with Disc(Path(sys.argv[1])) as d: lv = load_level(d, d.survey()['levels'][0])
S = {k: (wad(v) if v[:3] == b'WAD' else bytes(v)) for k, v in lv.stored.items() if 'hud' in k}; H = S['hud_header']
_, io, fo, po, mo = u('<5I', H); pe = u('<8i', H, 0x14); me = u('<8i', H, 0x34)
def dato(tab, i, fines, n):
    d, g, w, h = u('<IHBB', H, tab + i * 8); b = next(b for b, e in enumerate(fines) if e and i < e); return S['hud_bank_%d' % b][d & 0x7fffffff:][:n or 1 << (w + h)], 1 << w, 1 << h
def cuadro(icono, j):
    k = io
    while u('<H', H, k)[0] != icono: k += 8
    p, m = u('<2h', H, fo + (u('<H', H, k + 4)[0] + j) * 4); im, w, h = dato(mo, m, me, 0); pal = dato(po, p, pe, 1024)[0]; P = []
    for i in range(256): c = pal[((i & 0xE7) | ((i & 8) << 1) | ((i & 16) >> 1)) * 4:][:4]; P.append((c[0], c[1], c[2], min(255, c[3] * 2)))
    r = Image.new('RGBA', (w, h)); r.putdata([P[x] for x in im]); return r if w == 32 else r.resize((32, 32))
hoja = Image.new('RGBA', (256, 256))
for n, (i, j) in enumerate([(30006, 3 * q) for q in range(10)] + [(30006, 30)] + [(30031, 3 * q) for q in range(10)] + [(30020, 2), (30020, 1), (30020, 0)]): hoja.paste(cuadro(i, j), (n % 8 * 32, n // 8 * 32))
hoja.paste(cuadro(60010, 0), (128, 222))      # guante de bombas, en el hueco debajo de las letras
letras = [chr(c) for c in range(32, 127)] + list('áéíóúñ¡¿'); f = ImageFont.load_default(16); an = []
for n, c in enumerate(letras):
    x, y = n % 16 * 16, 96 + n // 16 * 20; b = dict(zip('áéíóúñ¡¿', 'aeıounn!?'.replace('nn', 'n'))).get(c, c).replace('ı', 'i'); g = Image.new('RGBA', (16, 20)); e = ImageDraw.Draw(g); e.text((1, 0), b, font=f, fill=(255, 255, 255, 255), stroke_width=1, stroke_fill=(0, 0, 0, 255))
    if c in '¡¿': g = g.rotate(180); r = g.crop(g.getbbox()); v = g.getbbox()[1]; g = Image.new('RGBA', (16, 20)); g.paste(r, (0, v))      # la fuente no trae las letras del español: se arman con las que hay
    elif c in 'áéíóúñ':
        m = min(8, round(f.getlength(b)) // 2 + 1); l = [(m - 3, 3), (m, 1), (m + 1, 3), (m + 3, 1)] if c == 'ñ' else [(m - 1, 4), (m + 2, 1)]
        if c == 'í': e.rectangle((0, 0, 15, 6), fill=(0, 0, 0, 0))
        e.line(l, fill=(0, 0, 0, 255), width=4); e.line(l, fill=(255, 255, 255, 255), width=2)
    hoja.paste(g, (x, y)); an.append(min(16, round(f.getlength(b)) + 1))
q = hoja.quantize(256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE); pal = bytes(q.palette.getdata()[1]) if q.palette.mode == 'RGBA' else None; assert pal; pal = pal.ljust(1024, b'\0')
px = q.tobytes(); sw = b''.join(px[(by * 8 + r) * 256 + bx * 16:][:16] for by in range(32) for bx in range(16) for r in range(8))
open(sys.argv[2], 'wb').write(b'HUD1' + bytes(an).ljust(124, b'\0') + pal + sw); q.convert('RGBA').save(sys.argv[2] + '.png') if len(sys.argv) > 3 else None
