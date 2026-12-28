"""sonido.py disco.iso nivel salida.bin: junta el banco de efectos del nivel, y su música.
Cabecera: 'SND1', efectos, granos, muestras y pistas, cada uno como (cantidad o bytes, posición). Pista: sector del disco, posición, bytes, se repite."""
import sys, os, struct
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ref', 'openrac', 'tools', 'extract'))
from pathlib import Path
from disc import Disc
from level import load_level
from formats import wad
VOCES = []      # las voces están en voces.bin (voces.py)
u = struct.unpack_from; iso = Path(sys.argv[1]); n = int(sys.argv[2])
with Disc(iso) as d:
    s = d.survey()
    if n == 99: q = next(r for r in s['global_references'] if r['group'] == 'sound_bank'); b = d.sectors(q['lba'], (q['bytes'] + 2047) // 2048)      # el de la pantalla de título
    else: b = load_level(d, s['levels'][n]).stored['sound_bank']
b = wad(b) if b[:3] == b'WAD' else bytes(b)
so, _, do, ds = u('<4I', b, 8); assert b[so:so + 4] == b'SBlk'; ns, ng = u('<HH', b, so + 0x16); t1, t2 = u('<II', b, so + 0x1c)
f = open(iso, 'rb'); pistas = []
def pista(l, rep):
    f.seek(l * 2048); h = f.read(48); assert h[:4] == b'VAGp', l; k = struct.unpack('>I', h[12:16])[0] & ~15; assert struct.unpack('>I', h[16:20])[0] == 44100
    x = bytearray(f.read(k))
    while len(x) > 32 and x[-15] & 1: del x[-16:]      # los bloques de cierre los pone el reproductor
    for i in range(1, len(x), 16): x[i] = 0
    pistas.append((l, bytes(x), rep))
mus = [r['lba'] for r in s['levels'][n]['references'] if r['group'] == 'music'] if n < 99 else []; [pista(l, 0) for l in mus]      # por canción: la entrada y el cuerpo, que se repite; al final, los puentes de una a otra
voz = {r['index']: r['lba'] for r in s['global_references'] if r['group'] == 'help_audio'}
for i in VOCES:
    if i in voz: pista(voz[i], 0)
o = bytearray(4096)
def pon(x):
    while len(o) % 2048: o.append(0)
    p = len(o); o.extend(x); return p
a = pon(b[so + t1:so + t1 + ns * 12]); g = pon(b[so + t2:so + t2 + ng * 40]); m = pon(b[do:do + ds])
struct.pack_into('<4s8I', o, 0, b'SND1', ns, a, ng, g, len(b[do:do + ds]), m, len(pistas), 64)
for i, (l, x, r) in enumerate(pistas): p = pon(x); struct.pack_into('<4I', o, 64 + i * 16, l, p, len(x), r)
open(sys.argv[3], 'wb').write(o); print(ns, 'efectos', ng, 'granos', ds // 1024, 'KB de muestras', len(pistas), 'pistas', len(o) // 1024, 'KB')
