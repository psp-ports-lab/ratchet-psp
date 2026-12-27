"""voces.py disco.iso salida.bin : todas las voces del juego (ayuda, tienda, personajes y escenas) en los cinco idiomas. El juego pide cada una por su sector del disco.
'VOZ1', cantidad; por cada una sector, posición y bytes, en orden de sector; luego el sonido, cada voz en un múltiplo de 2048."""
import sys, os, struct
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ref', 'openrac', 'tools', 'extract'))
from pathlib import Path
import numpy as np
from disc import Disc
with Disc(Path(sys.argv[1])) as d: s = d.survey()
G = {'help_audio', 'vendor_audio', 'qwark_boss_audio', 'space_audio', 'post_credits_audio', 'bindata', 'scene_audio'}
R = sorted({r['lba'] for r in s['global_references'] + [r for l in s['levels'] for r in l['references']] if r['group'] in G}); f = open(sys.argv[1], 'rb'); V = []
for l in R:
    f.seek(l * 2048); h = f.read(48)
    if h[:4] == b'VAGp': V.append((l, struct.unpack('>I', h[12:16])[0] & ~15))
p = (8 + 12 * len(V) + 2047) // 2048 * 2048; T = []
with open(sys.argv[2], 'wb') as o:
    o.write(bytes(p))
    for l, k in V:
        f.seek(l * 2048 + 48); x = np.frombuffer(f.read(k), np.uint8).reshape(-1, 16).copy(); n = len(x)
        while n > 2 and x[n - 1, 1] & 1: n -= 1      # los bloques de cierre los pone el reproductor
        x[:, 1] = 0; T.append((l, p, n * 16)); o.write(x[:n].tobytes()); z = -n * 16 % 2048; o.write(bytes(z)); p += n * 16 + z
    o.seek(0); o.write(struct.pack('<4sI', b'VOZ1', len(T)) + b''.join(struct.pack('<3I', *t) for t in T))
print(len(T), 'voces', p >> 20, 'MB')
