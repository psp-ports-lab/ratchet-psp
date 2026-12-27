"""titulo.py carpeta [grabaciones]: la pantalla de título. Deja en la carpeta videos/v90+L.vid (480 de ancho, 25 s; L es el idioma) y titulo.bin, la imagen que se ve mientras carga.
Sin grabaciones usa solo lo que sacaron del disco inicio.py y textos.py: el dibujo del título, su música y el «Press Start» de cada idioma, que parpadea.
Con una carpeta de grabaciones (titulo_L.mp4) pone en su lugar la escena 3D grabada; ver docs/TECNICO.md."""
import sys, os, struct, subprocess, tempfile, io
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, ImageDraw, ImageFont
from videos import F
sal = sys.argv[1]; ori = sys.argv[2] if len(sys.argv) > 2 else None; DURA = 24.76; SB = 44100 // 25 * 4; IDI = (0, 2, 3, 4, 5)
def escribe(l, c, pcm):
    """c: un JPEG por cuadro; pcm: el sonido"""
    mx = max(len(x) + 63 & ~63 for x in c) + 64 + SB; r = os.path.join(sal, 'videos', 'v%d.vid' % (90 + l))
    with open(r, 'wb') as f:
        f.write(struct.pack('<4s7I', b'VID1', 480, 272, len(c), 25000, 44100, mx, SB).ljust(64, b'\0'))
        for i, x in enumerate(c): f.write(struct.pack('<I', len(x)).ljust(64, b'\0') + x + bytes(-len(x) % 64) + pcm[i * SB:(i + 1) * SB].ljust(SB, b'\0'))
    print(l, len(c), 'cuadros', os.path.getsize(r) >> 20, 'MB, mayor', mx)
def quieta(im): q = Image.new('RGBA', (512, 272)); q.paste(im.convert('RGBA'), (0, 0)); open(os.path.join(sal, 'titulo.bin'), 'wb').write(q.tobytes())
def grabada(l):
    e = os.path.join(ori, 'titulo_%d.mp4' % l); v = 'fps=25,scale=480:272:flags=lanczos'
    with tempfile.TemporaryDirectory() as t:
        j = os.path.join(t, 'v.mjpg'); s = os.path.join(t, 's.raw')
        subprocess.run([F, '-v', 'error', '-y', '-t', str(DURA), '-i', e, '-an', '-vf', v, '-c:v', 'mjpeg', '-pix_fmt', 'yuvj420p', '-huffman', 'default', '-q:v', '4', '-f', 'mjpeg', j, '-t', str(DURA), '-vn', '-ar', '44100', '-ac', '2', '-f', 's16le', s], check=True)
        d = open(j, 'rb').read(); pcm = open(s, 'rb').read()
        if l == 4: subprocess.run([F, '-v', 'error', '-y', '-i', e, '-frames:v', '1', '-vf', 'scale=480:272', '-pix_fmt', 'rgba', '-f', 'rawvideo', s], check=True); quieta(Image.frombytes('RGBA', (480, 272), open(s, 'rb').read()))
    c = []; p = 0
    while p < len(d): q = d.find(b'\xff\xd9\xff\xd8', p); q = len(d) if q < 0 else q + 2; c.append(d[p:q]); p = q
    escribe(l, c, pcm)
def pide(l):
    """el texto 21031 del disco: «Press Start» en cada idioma"""
    b = open(os.path.join(sal, 'nivel0', 'textos.bin'), 'rb').read(); p, _, n = struct.unpack_from('<3I', b, 8 + 12 * l)
    o = next(r[0] for r in (struct.unpack_from('<4I', b, p + 16 * i) for i in range(n)) if r[1] == 21031) - 8 + p; return b[o:b.index(b'\0', o)]
def letrero(im, t):
    """letras celestes con borde. La fuente que trae Pillow no tiene tildes: se dibujan encima"""
    f = ImageFont.load_default(17); d = ImageDraw.Draw(im); s = ''.join({0x9c: 'o', 0xa7: 'u'}.get(x, chr(x)) for x in t).upper(); x = (480 - f.getlength(s)) / 2; y = 246
    d.text((x, y), s, font=f, fill=(150, 200, 255), stroke_width=2, stroke_fill=(8, 16, 48))
    for i, c in enumerate(t):
        if c not in (0x9c, 0xa7): continue
        m = x + f.getlength(s[:i]) + f.getlength(s[i]) / 2; L = [((m - 1, y + 1), (m + 2, y - 2))] if c == 0x9c else [((m - 3, y), (m - 2, y)), ((m + 2, y), (m + 3, y))]
        for w, k in ((5, (8, 16, 48)), (2, (150, 200, 255))):
            for q in L: d.line(q, fill=k, width=w)
    return im
def jpg(im): f = io.BytesIO(); im.save(f, 'JPEG', quality=92, subsampling=2); return f.getvalue()
def del_disco(l):
    im = Image.open(os.path.join(sal, 'fondo.png')).convert('RGB'); a, b = jpg(im), jpg(letrero(im.copy(), pide(l))); m = open(os.path.join(sal, 'musica.pcm'), 'rb').read(); n = int(DURA * 25)
    escribe(l, [b if i % 38 >= 13 else a for i in range(n)], (m * (n * SB // len(m) + 1))[:n * SB])
    if not l: quieta(im)
os.makedirs(os.path.join(sal, 'videos'), exist_ok=True)
with ThreadPoolExecutor(3) as x: list(x.map(grabada if ori else del_disco, IDI))
