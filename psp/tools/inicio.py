"""inicio.py disco.iso carpeta: dibujos de los viajes (inicioL.bin, uno por idioma), música del viaje (musica.pcm), pantallas de carga (cargaN.bin) y nombres.bin (los nombres que van encima, 5 idiomas x 19, 256x32).
L: 0 inglés, 2 francés, 3 alemán, 4 español, 5 italiano. inicioL.bin: 'INI1', cantidad y por imagen {posición, ancho, alto, tipo}; tipo 0 = 32 bits, 1 = 8 bits con paleta de 256 colores delante.
Orden: 0 fondo del título; 1-19 planetas; 20-38 sus nombres; 39-55 textos de la historia; 56-74 vistas de cada planeta."""
import sys, os, struct, re
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ref', 'openrac', 'tools', 'extract'))
from pathlib import Path
from PIL import Image
from disc import Disc
from formats import wad
from videos import F, subprocess, tempfile
iso, sal = sys.argv[1:3]; f = open(iso, 'rb')
with Disc(Path(iso)) as d: G = d.survey()['global_references']
def crudo(g, i): r = [r for r in G if r['group'] == g][i]; f.seek(r['lba'] * 2048); return f.read(r['bytes'])
def lee(g, i=0): b = crudo(g, i); return bytes(wad(b)) if b[:3] == b'WAD' else b
def fip(b, o=0):      # imagen 2FIP de 256 colores
    w, h = struct.unpack_from('<2I', b, o + 8); p = b[o + 32:o + 1056]; P = [(lambda c: (c[0], c[1], c[2], min(255, c[3] * 2)))(p[((i & 0xE7) | ((i & 8) << 1) | ((i & 16) >> 1)) * 4:][:4]) for i in range(256)]
    m = Image.new('RGBA', (w, h)); m.putdata([P[x] for x in b[o + 1056:o + 1056 + w * h]]); return m
def pot(n): return 1 << (n - 1).bit_length()
I = []
def pon(m, tipo):
    w, h = m.size; W = pot(w)
    if tipo == 0: q = Image.new('RGBA', (W, h)); q.paste(m, (0, 0)); d = q.tobytes()
    else: q = Image.new('RGBA', (W, h)); q.paste(m, (0, 0)); q = q.quantize(256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE); d = bytes(q.palette.getdata()[1]).ljust(1024, b'\0') + q.tobytes()
    I.append((d, w, h, tipo))
t = lee('unknown_wads'); fondo = next(fip(t, m.start()) for m in re.finditer(b'2FIP', t) if struct.unpack_from('<2I', t, m.start() + 8) == (512, 512)).convert('RGB').crop((0, 0, 512, 416)); fondo = fondo.resize((480, 360), Image.LANCZOS).crop((0, 14, 480, 286)); pon(fondo.convert('RGBA'), 0); fondo.save(os.path.join(sal, 'fondo.png'))
t = lee('transition'); L = [m.start() for m in re.finditer(b'2FIP', t)]; T = [o for o in L if struct.unpack_from('<2I', t, o + 8) == (128, 128)][:19]; N = [o for o in L if struct.unpack_from('<2I', t, o + 8) == (256, 32)]
for o in T: pon(fip(t, o), 1)
IDI = (0, 2, 3, 4, 5); NOM = b''; TX = {}      # en el disco van seguidos: inglés, francés, alemán, español e italiano, 19 nombres cada uno
for k, l in enumerate(IDI):
    antes = I; I = []
    for o in N[k * 19:k * 19 + 19]: a = fip(t, o).getchannel('A'); NOM += a.tobytes(); m = Image.new('RGBA', a.size, (255, 255, 255, 0)); m.putalpha(a); pon(m, 1)
    s = lee('space_plates', k); n = struct.unpack_from('<19I', s)
    # las letras de la historia son un hueco en una placa negra: se invierten
    for o in n[2:19]: a = fip(s, o); g = a.getchannel('A').point(lambda x: 255 - x); m = Image.new('RGBA', a.size, (255, 255, 255, 0)); m.putalpha(g); pon(m, 1)
    TX[l] = I; I = antes
open(os.path.join(sal, 'nombres.bin'), 'wb').write(NOM); COMUN = I; I = []
np = len([r for r in G if r['group'] == 'planets']); print('vistas', np)
for i in range(19):
    v = fip(lee('planets', min(i, np - 1))).convert('RGB').crop((0, 0, 306, 109)); pon(v.convert('RGBA'), 1)
    c = Image.new('RGB', (480, 272)); c.paste(v.resize((480, 171), Image.LANCZOS), (0, 40)); q = c.convert('RGBA'); W = Image.new('RGBA', (512, 272)); W.paste(q, (0, 0)); open(os.path.join(sal, 'carga%d.bin' % i), 'wb').write(W.tobytes())
VIS = I
for l in IDI:
    I = COMUN + TX[l] + VIS; p = 8 + 16 * len(I); p = p + 63 & ~63; c = b'INI1' + struct.pack('<I', len(I)); d = b''
    for x, w, h, k in I: c += struct.pack('<4I', p + len(d), w, h, k); d += x + bytes(-len(x) % 64)
    open(os.path.join(sal, 'inicio%d.bin' % l), 'wb').write(c.ljust(p, b'\0') + d); print(l, (p + len(d)) >> 10, 'KB,', len(I), 'imágenes')
with tempfile.TemporaryDirectory() as tm:      # el sonido del viaje por el espacio, un archivo por lado
    for k, i in enumerate((0, 18)): open(os.path.join(tm, '%d.vag' % k), 'wb').write(crudo('space_audio', i))
    subprocess.run([F, '-v', 'error', '-y', '-i', os.path.join(tm, '0.vag'), '-i', os.path.join(tm, '1.vag'), '-filter_complex', 'join=inputs=2:channel_layout=stereo', '-ar', '44100', '-f', 's16le', os.path.join(sal, 'musica.pcm')], check=True)
print('musica.pcm', os.path.getsize(os.path.join(sal, 'musica.pcm')) / 176400, 's')
