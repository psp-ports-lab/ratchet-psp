"""videos.py disco.iso carpeta [números...]: pasa los videos del disco (PSS: MPEG-2 y sonido por idioma) a VID1, lo que lee psp/inicio.
VID1: 'VID1', ancho, alto, cuadros, cuadros por segundo x1000, frecuencia, tamaño del registro mayor, bytes de sonido por cuadro; luego, por cada cuadro, el largo del JPEG,
el JPEG (completo a múltiplos de 64) y su trozo de sonido PCM de 16 bits. Los números son los de la tabla del disco (0x17f8):
1 presentación, 21+n el del nivel n, 52+n los de la historia, 67-69 extra, 84-87 los de la pantalla de título. Usa ffmpeg (imageio_ffmpeg)."""
import sys, os, struct, subprocess, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ref', 'openrac', 'tools', 'extract'))
from pathlib import Path
import imageio_ffmpeg
from disc import Disc
F = imageio_ffmpeg.get_ffmpeg_exe(); IDIOMA = int(os.environ.get('IDIOMA', 4))
def separa(b, idioma):
    """paquetes del PSS -> video, y el sonido del idioma (o el único que haya)"""
    p = 0; v = bytearray(); a = {}; n = len(b)
    while p + 6 <= n:
        if b[p:p + 3] != b'\0\0\1':
            q = b.find(b'\0\0\1', p)
            if q < 0: break
            p = q; continue
        t = b[p + 3]
        if t == 0xBA: p += 14 + (b[p + 13] & 7); continue
        if t == 0xB9: p += 4; continue
        l = b[p + 4] << 8 | b[p + 5]; c = b[p + 6:p + 6 + l]
        if t == 0xE0: v += c[3 + c[2]:]
        elif t == 0xBD: d = c[3 + c[2]:]; a.setdefault(d[3], bytearray()).extend(d[4:])
        p += 6 + l
    return bytes(v), bytes(a.get(idioma) or a.get(0) or b'')
def convierte(iso, r, sal):
    with open(iso, 'rb') as f: f.seek(r['lba'] * 2048); b = f.read(r['bytes'])
    v, a = separa(b, IDIOMA); fr, ch = struct.unpack_from('<2I', a, 12); pcm = b''
    with tempfile.TemporaryDirectory() as t:
        m = os.path.join(t, 'v.m2v'); open(m, 'wb').write(v); s = os.path.join(t, 's')
        FPS = os.environ.get('FPS', '25'); j = os.path.join(t, 'v.mjpg')
        subprocess.run([F, '-v', 'error', '-y', '-threads', '3', '-i', m, '-vf', os.environ.get('FILTRO', 'scale=448:336,crop=448:272'), '-c:v', 'mjpeg', '-pix_fmt', 'yuvj420p', '-huffman', 'default', '-q:v', os.environ.get('CAL', '5'), '-f', 'mjpeg', j], check=True)
        inter, = struct.unpack_from('<I', a, 20); d = a[a.index(b'SSbd') + 8:]      # ADPCM de la PS2 entrelazado: cada canal pasa como un VAG
        for k in range(2): z = b''.join(d[i + (k % ch) * inter:i + (k % ch + 1) * inter] for i in range(0, len(d) - inter * ch + 1, inter * ch)); open('%s%d.vag' % (s, k), 'wb').write(b'VAGp' + struct.pack('>IIII', 3, 0, len(z), fr) + bytes(28) + z)
        subprocess.run([F, '-v', 'error', '-y', '-i', s + '0.vag', '-i', s + '1.vag', '-filter_complex', 'join=inputs=2:channel_layout=stereo', '-ar', '44100', '-f', 's16le', s + '.raw'], check=True); pcm = open(s + '.raw', 'rb').read()
        d = open(j, 'rb').read()
    c = []; p = 0
    while p < len(d):
        q = d.find(b'\xff\xd9\xff\xd8', p); q = len(d) if q < 0 else q + 2; c.append(d[p:q]); p = q
    fps = float(FPS); sb = int(44100 / fps) * 4; mx = 0
    mx = max(len(x) + 63 & ~63 for x in c) + 64 + sb
    with open(sal, 'wb') as f:
        f.write(struct.pack('<4s7I', b'VID1', 448, 272, len(c), int(fps * 1000), 44100, mx, sb).ljust(64, b'\0'))
        for i, x in enumerate(c): y = x + bytes(-len(x) % 64); mx = max(mx, len(y)); f.write(struct.pack('<I', len(x)).ljust(64, b'\0') + y + pcm[i * sb:(i + 1) * sb].ljust(sb, b'\0'))
    print(r['index'], os.path.basename(sal), len(c), 'cuadros', round(len(c) / fps), 's, sonido', round(len(pcm) / 176400), 's,', os.path.getsize(sal) >> 20, 'MB, cuadro mayor', mx, 'bytes', fr, ch, flush=True)
def doblajes(iso, r, dst, k):
    """vNN.sL: el sonido de los otros idiomas (L: 0 inglés, 2 francés, 3 alemán, 5 italiano) en IMA ADPCM estéreo, bloques de 2048 bytes. El español va dentro del VID1."""
    with open(iso, 'rb') as f: f.seek(r['lba'] * 2048); b = f.read(r['bytes'])
    base = separa(b, 4)[1]; t = 0; q = []
    for l in (0, 2, 3, 5):
        a = separa(b, l)[1]
        if a == base or (l and a == separa(b, 0)[1]): continue
        fr, ch = struct.unpack_from('<2I', a, 12); inter, = struct.unpack_from('<I', a, 20); d = a[a.index(b'SSbd') + 8:]
        with tempfile.TemporaryDirectory() as tmp:
            s = os.path.join(tmp, 's')
            for c in range(2): z = b''.join(d[i + (c % ch) * inter:i + (c % ch + 1) * inter] for i in range(0, len(d) - inter * ch + 1, inter * ch)); open('%s%d.vag' % (s, c), 'wb').write(b'VAGp' + struct.pack('>IIII', 3, 0, len(z), fr) + bytes(28) + z)
            subprocess.run([F, '-v', 'error', '-y', '-i', s + '0.vag', '-i', s + '1.vag', '-filter_complex', 'join=inputs=2:channel_layout=stereo', '-ar', '44100', '-c:a', 'adpcm_ima_wav', '-block_size', '2048', s + '.wav'], check=True); w = open(s + '.wav', 'rb').read()
        i = w.index(b'data'); n, = struct.unpack_from('<I', w, i + 4); open(os.path.join(dst, 'v%02d.s%d' % (k, l)), 'wb').write(w[i + 8:i + 8 + n]); t += n; q.append(l)
    print(k, 'idiomas', q, t >> 20, 'MB', flush=True)
if __name__ == '__main__':
    iso, dst = sys.argv[1:3]; os.makedirs(dst, exist_ok=True)
    with Disc(Path(iso)) as d: M = {r['index']: r for r in d.survey()['global_references'] if r['group'] == 'mpeg'}
    print(sorted(M)[:4], len(M)) if len(sys.argv) < 4 else None
    if os.environ.get('DOBLAJES'):
        for k in map(int, sys.argv[3:]): doblajes(iso, next(r for r in M.values() if (r['toc_offset'] - 0x17f8) // 8 == k), dst, k)
        sys.exit()
    for k in map(int, sys.argv[3:]): convierte(iso, next(r for r in M.values() if (r['toc_offset'] - 0x17f8) // 8 == k), os.path.join(dst, 'v%02d.vid' % k))
