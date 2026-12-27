"""escenas.py disco.iso memorias(con %d) salida.bin : las escenas hechas con el motor de los 19 niveles, las de la tienda y las de la nave (partes de 50 Hz).
El juego las pide por sector, así que van tal cual: 'DSC1', cantidad; por cada tramo sector, sectores y posición (en sectores); luego los datos. Igual que disco.bin."""
import struct, sys
iso = open(sys.argv[1], 'rb'); W = lambda b, a: struct.unpack_from('<I', b, a)[0]; S = {}
iso.seek(1500 * 2048); T = iso.read(6 * 2048)
for a, n in ((0x15a0, 14), (0x12c8 + 14 * 8, 10), (0x12c8 + 8, 3), (0x1748, 20)):      # tienda, nave, los modelos de las tres naves y las imágenes de los créditos
    for i in range(n): S[W(T, a + 8 * i)] = W(T, a + 8 * i + 4)
n = 0
for k in range(19):
    b = open(sys.argv[2] % k, 'rb').read()[0x137c80 + 0x2afc:][:15 * 592]
    for e in range(15):
        p = struct.unpack_from('<71I', b, e * 592 + 0x11c); u = 0
        while u < 70 and p[u] and 0 < p[u + 1] - p[u] < 400: u += 1
        if u: S[p[0]] = p[u] - p[0]; n += 1
L = sorted(S.items()); p = (8 + 12 * len(L) + 2047) // 2048; cab = struct.pack('<4sI', b'DSC1', len(L))
for s, c in L: cab += struct.pack('<3I', s, c, p); p += c
with open(sys.argv[3], 'wb') as o:
    o.write(cab + bytes(-len(cab) % 2048))
    for s, c in L: iso.seek(s * 2048); o.write(iso.read(c * 2048))
print(n, 'escenas,', len(L), 'tramos,', p * 2 // 1024, 'MB')
