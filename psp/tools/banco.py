"""banco.py alijo.bin memoria.bin salida.bin : el banco 0 del marcador (vida, cifras, iconos fijos), que la PS2 dejaba siempre en su memoria de video. Es el primer bloque del alijo."""
import sys, os, struct
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ref', 'openrac', 'tools', 'extract'))
from formats import wad
b = bytes(wad(open(sys.argv[1], 'rb').read())); open(sys.argv[3], 'wb').write(b); print(sys.argv[3], len(b))
