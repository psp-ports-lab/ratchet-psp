"""programa.py N : traduce a ensamblador de PSP el código del planeta N (work/nN). Corre desde la carpeta que tiene psp/, ref/openrac/ y work/, con la memoria del planeta en
work/ramN.bin y work/vumN.bin (las deja psp/arranque) y los números medidos de perfiles.zip ya sacados a work/."""
import sys, os, re, struct, subprocess, shutil
import numpy as np
sys.path.insert(0, 'psp/tools')
from direcciones import Mapa, tabla
n = int(sys.argv[1]); D = 'work/n%d' % n; TSV = 'ref/openrac/config/overlays/functions.tsv'; RAM = 'work/ram%d.bin' % n; T = D + '/t1'; os.makedirs(T, exist_ok=True)
def py(*a, cwd=None, **env):
    r = subprocess.run([sys.executable, *a], cwd=cwd, capture_output=True, text=True, encoding='utf-8', errors='replace', env={**os.environ, 'PYTHONUTF8': '1', **env})
    if r.returncode: sys.exit('%s: %s' % (a[0], (r.stdout + r.stderr)[-1500:]))
    return r.stdout
b = open('work/visto%d.bin' % n, 'rb').read(); t, k = struct.unpack_from('<2I', b); d = np.frombuffer(b, '<u4', k, 8); v = np.zeros(t, np.int64); v[np.cumsum(d.astype(np.int64))] = np.frombuffer(b, '<u4', k, 8 + 4 * k); np.save('work/visto_n%d.npy' % n, v)
if n:
    p = [(q[n], t) for _, t, q in tabla(TSV, n) if n in q]; ini, fin = min(a for a, _ in p) & ~0xff, max(a + t for a, t in p)
    print(py('psp/tools/reubica.py', TSV, 'work/ram0.bin', 'work/funciones.txt', RAM, str(n), D))
    m = Mapa(TSV, 'work/ram0.bin', RAM, n); o = [a if a < 0x15ed80 else m.codigo(a) for a in (int(x, 16) for x in open('work/hw.txt').read().split())]
    open(D + '/hw0.txt', 'w').write('\n'.join('%x' % x for x in o if x)); open(T + '/hw.txt', 'w').write(py(D + '/tools/especiales.py', RAM, D + '/funciones.txt', '%x' % ini, '%x' % fin, D + '/hw0.txt'))
    shutil.copy('psp/tools/vu_mano.py', D + '/tools/'); tr, pa, fu = D + '/tools/traduce.py', D + '/tools/parches.py', D + '/funciones.txt'
else: tr, pa, fu = 'psp/tools/traduce.py', 'psp/tools/parches.py', 'work/funciones.txt'; open(T + '/hw.txt', 'w').write(py('psp/tools/especiales.py', RAM, 'work/funciones.txt', '15ed80', '3f0000', 'work/hw.txt'))      # lo visto al simular más lo que se encuentra leyendo el código
print(py(pa, RAM, D + '/p1.s', MUERTE='1'), py('psp/tools/parches_log.py', RAM, D + '/p2.s'))
open(D + '/parches.s', 'w', encoding='utf-8', newline='\n').write('\n'.join(open(D + '/' + x, encoding='utf-8').read() for x in ('p1.s', 'p2.s')))
ret = next((l.split(':', 1)[1].strip() for l in open('work/masret.txt') if l.startswith('%d:' % n)), ''); A = os.path.abspath
print(py(A(tr), A(RAM), A('work/visto_n%d.npy' % n), A(fu), A('work/vum%d.bin' % n), 'codigo.s', A(D + '/parches.s'), cwd=T, MENU='1', MUERTE='1', TODO='1', MAS_RET=ret, CIELO=' '.join(re.findall(r'^#define CIELO_\w+ (?:0x)?([0-9a-f]+)', open('psp/junto/nivel_%d.h' % n, encoding='utf-8').read(), re.M)), MAS_ENV={1: '2afd00', 13: '2a6608'}.get(n, ''), ORDEN=A('work/orden%d.txt' % n)))
print(py('psp/tools/pospase.py', T + '/codigo.s', D + '/codigo.S'))
print('sin traducir', open(D + '/codigo.S').read().count('jal no_traducida'))
