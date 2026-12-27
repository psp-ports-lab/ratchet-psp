"""musica_menu.py musica.pcm EBOOT.PBP orden... : le pone al programa de inicio la música del menú de la PSP (SND0, ATRAC3 de 132 kb/s).
orden es cómo se llama a atracdenc, por ejemplo: wsl -u root /ruta/atracdenc. Se puede repetir: reemplaza la que tenga."""
import array, struct, subprocess, sys, tempfile, wave
from pathlib import Path
s = array.array('h', Path(sys.argv[1]).read_bytes()); n = len(s) // 2; pico = max(map(abs, s)); sube, baja = 882, 22050
for i in range(n):
    g = min(1, i / sube, (n - i) / baja) * 23000 / pico
    s[2 * i] = int(s[2 * i] * g); s[2 * i + 1] = int(s[2 * i + 1] * g)
with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as t:
    with wave.open(t + '/m.wav', 'wb') as w: w.setparams((2, 2, 44100, n, 'NONE', '')); w.writeframes(s.tobytes())
    subprocess.run(sys.argv[3:] + ['-e', 'atrac3', '-i', 'm.wav', '-o', 'm.oma'], cwd=t, check=True, stdout=subprocess.DEVNULL)
    d = Path(t, 'm.oma').read_bytes()
k = d.index(b'EA3\x01'); d = d[k + d[k + 5]:]; d = d[:len(d) // 384 * 384]      # cabecera OMA de 96 bytes y tramas de 384
fmt = struct.pack('<HHIIHHHHIHHHH', 0x270, 2, 44100, 384 * 44100 // 1024, 384, 0, 14, 1, 0x1000, 0, 0, 1, 0)
c = b'WAVE' + b''.join(a + struct.pack('<I', len(x)) + x for a, x in ((b'fmt ', fmt), (b'fact', struct.pack('<II', len(d) // 384 * 1024, 1024)), (b'data', d)))
at3 = b'RIFF' + struct.pack('<I', len(c)) + c
b = Path(sys.argv[2]).read_bytes(); assert b[:4] == b'\0PBP'; o = list(struct.unpack_from('<8I', b, 8)) + [len(b)]; x = [b[o[i]:o[i + 1]] for i in range(8)]
x[5] = at3; p = 40; c = b[:8]
for q in x: c += struct.pack('<I', p); p += len(q)
Path(sys.argv[2]).write_bytes(c + b''.join(x)); print('música %d bytes, %.1f s' % (len(at3), len(d) / 384 * 1024 / 44100))
