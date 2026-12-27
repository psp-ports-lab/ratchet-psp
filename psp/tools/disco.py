"""disco.py memoria.bin iso salida.bin : junta en un archivo lo que los menús leen del disco durante el juego (animaciones, imágenes, mapas y ayuda).
Salida: 'DSC1', cantidad; por cada uno sector, sectores y posición (en sectores de 2048); luego los datos."""
import struct, sys
b = open(sys.argv[1], 'rb').read(); T = 0x137c80; W = lambda a: struct.unpack_from('<I', b, T + a)[0]; S = set()
for a, z in ((0x10, 0x18), (0x18, 0x1a0), (0x2c8, 0x328), (0x328, 0x4f8), (0x500, 0x820), (0x820, 0x950), (0x950, 0xf00), (0x1388, 0x13b8), (0x14e8, 0x1530), (0x1610, 0x1618), (0x16a8, 0x17f8)):
    for o in range(a, z, 8):
        s, c = W(o), W(o + 4)
        if s and 0 < c < 0x800 and s < 2300000: S.add((s, c))
f = open(sys.argv[2], 'rb'); L = sorted(S); cab = struct.pack('<4sI', b'DSC1', len(L)); p = (8 + 12 * len(L) + 2047) // 2048; D = []
for s, c in L: cab += struct.pack('<3I', s, c, p); f.seek(s * 2048); D.append(f.read(c * 2048)); p += c
open(sys.argv[3], 'wb').write(cab + bytes(-len(cab) % 2048) + b''.join(D)); print(len(L), 'archivos,', p * 2, 'KB')
