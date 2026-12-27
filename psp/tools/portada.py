"""portada.py imagen EBOOT.PBP : le pone al programa de inicio el ícono y el fondo del menú de la PSP, sacados del dibujo del título del propio disco (fondo.png, lo deja inicio.py).
Se puede repetir: reemplaza los que tenga."""
import io, struct, sys
from PIL import Image
im = Image.open(sys.argv[1]).convert('RGB'); w, h = im.size
def png(x): f = io.BytesIO(); x.save(f, 'PNG', optimize=True); return f.getvalue()
fondo = png(im.resize((480, 272), Image.LANCZOS)); icono = png(im.crop((w * 22 // 480, 0, w * 470 // 480, h * 249 // 272)).resize((144, 80), Image.LANCZOS))
b = open(sys.argv[2], 'rb').read(); assert b[:4] == b'\0PBP'; o = list(struct.unpack_from('<8I', b, 8)) + [len(b)]; s = [b[o[i]:o[i + 1]] for i in range(8)]
s[1], s[4] = icono, fondo; p = 40; c = b[:8]
for x in s: c += struct.pack('<I', p); p += len(x)
open(sys.argv[2], 'wb').write(c + b''.join(s)); print('ícono %d, fondo %d bytes' % (len(icono), len(fondo)))
