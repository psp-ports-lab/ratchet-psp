"""textos.py disco.iso salidaN.bin nivel... : los textos del juego en sus cinco idiomas, uno por nivel (N se cambia por el número).
Salida: 'TXT1', bytes del idioma más largo y, por cada idioma de 0 a 5 (el 1 no se usa), posición, bytes y cantidad. Cada idioma va como en el disco: filas de 16 bytes
(posición del texto contada desde 8 bytes antes, número, voz, 0) y los textos."""
import sys, os, struct
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ref', 'openrac', 'tools', 'extract'))
from pathlib import Path
from disc import Disc
from level import load_level
from formats import wad
with Disc(Path(sys.argv[1])) as d:
    sv = d.survey()['levels']
    for n in map(int, sys.argv[3:]):
        g = load_level(d, sv[n]).stored['gameplay_pal']; g = bytes(wad(g) if g[:3] == b'WAD' else g); cab = b''; o = bytearray(); ini = 128; mx = 0
        for l in range(6):
            p, = struct.unpack_from('<I', g, 16 + l * 4); c, t = struct.unpack_from('<2I', g, p); t = (t + 3 & ~3) - 8
            if l == 1: cab += bytes(12); continue
            o += bytes(-len(o) % 64); cab += struct.pack('<3I', ini + len(o), t, c); o += g[p + 8:p + 8 + t]; mx = max(mx, t)
        s = struct.pack('<4sI', b'TXT1', mx) + cab; open(sys.argv[2].replace('N', str(n)), 'wb').write(s + bytes(ini - len(s)) + o); print(n, mx, len(o) // 1024, 'KB')
