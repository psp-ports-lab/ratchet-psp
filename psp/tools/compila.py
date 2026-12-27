"""Compila los Makefile del port sin make ni sh, para que en Windows baste con el compilador de PSP. Los pasos y las opciones son los de build.mak y build_prx.mak del PSPSDK."""
import os, re, shlex, subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
EXE = '.exe' if os.name == 'nt' else ''
def corre(orden, carpeta, env): return subprocess.run(orden, cwd=carpeta, env=env, capture_output=True, text=True, encoding='utf-8', errors='replace')
def compila(carpeta: Path, pspdev, env, extra='', titulo=None, hilos=4):
    """Devuelve (salió bien, registro). pspdev: la carpeta del compilador."""
    var = {k: v.strip() for k, v in re.findall(r'^(\w+)\s*=[ \t]*(.*)$', (carpeta / 'Makefile').read_text('utf-8'), re.M)}; reg = []
    nucleo, prx = var.get('USE_KERNEL_LIBS') == '1', var.get('BUILD_PRX') == '1'; psp = str(pspdev).replace('\\', '/') + '/psp'; lib = psp + '/sdk/lib'
    def haz(h, *a):
        p = corre([str(pspdev).replace('\\', '/') + '/bin/' + h + EXE, *a], carpeta, env); reg.append(' '.join([h, *a]) + '\n' + p.stdout + p.stderr)
        if p.returncode: raise RuntimeError('%s failed (%d): %s\n%s' % (h, p.returncode, a[-1], '\n'.join([l for l in (p.stdout + p.stderr).splitlines() if 'error' in l or 'undefined' in l][-8:] or (p.stdout + p.stderr).splitlines()[-8:])))
    cf = ['-I.', '-I%s/include' % psp, '-I%s/sdk/include' % psp, *shlex.split(var.get('CFLAGS', '').replace('$(EXTRA)', extra)), '-D_PSP_FW_VERSION=' + var.get('PSP_FW_VERSION', '600')]
    af = shlex.split(var.get('ASFLAGS', '').replace('$(CFLAGS)', ''))
    def uno(o): f = next(o[:-2] + s for s in ('.c', '.S') if (carpeta / (o[:-2] + s)).exists()); haz('psp-gcc', *cf, *(af if f.endswith('.S') else ()), '-c', '-o', o, f)
    try:
        objs = var['OBJS'].split(); t = var['TARGET']
        with ThreadPoolExecutor(hilos) as x: list(x.map(uno, objs))
        dirs = ['-L.', '-L%s/lib' % psp, '-L' + lib]; libs = var.get('LIBS', '').split(); fin = ['-Wl,-zmax-page-size=128']
        if prx and nucleo: arg = [*dirs, '-Wl,-q,-T%s/linkfile.prx' % lib, '-nostartfiles', *fin, *objs]
        elif prx: arg = [*dirs, '-specs=%s/prxspecs' % lib, '-Wl,-q,-T%s/linkfile.prx' % lib, *fin, *objs, lib + '/prxexports.o']
        else: arg = [*dirs, *fin, *objs]
        arg += ['-nostdlib', *libs, *'-lpspdebug -lpspdisplay_driver -lpspctrl_driver -lpspmodinfo -lpspsdk -lpspkernel'.split()] if nucleo else [*libs, *'-lpspdebug -lpspdisplay -lpspge -lpspctrl -lpspnet -lpspnet_apctl'.split()]
        haz('psp-gcc', *cf, *arg, '-o', t + '.elf'); haz('psp-fixup-imports', t + '.elf')
        if prx: haz('psp-prxgen', t + '.elf', t + '.prx')
        if 'EBOOT.PBP' in var.get('EXTRA_TARGETS', ''):
            haz('mksfoex', '-d', 'MEMSIZE=' + var.get('PSP_LARGE_MEMORY', '2'), titulo or var.get('PSP_EBOOT_TITLE', t), 'PARAM.SFO'); q = t + '.prx' if prx else t + '_strip.elf'
            if not prx: haz('psp-strip', t + '.elf', '-o', q)
            haz('pack-pbp', 'EBOOT.PBP', 'PARAM.SFO', *['NULL'] * 5, q, 'NULL')
    except (RuntimeError, StopIteration, OSError) as e: return False, ''.join(reg) + '\n%s\n' % e
    return True, ''.join(reg)
def fin_de(elf: Path):
    """dirección donde termina el programa: el símbolo _end de la tabla del ELF"""
    import struct
    b = elf.read_bytes(); so, = struct.unpack_from('<I', b, 32); n, = struct.unpack_from('<H', b, 48); S = [struct.unpack_from('<10I', b, so + 40 * i) for i in range(n)]
    for s in S:
        if s[1] != 2: continue
        x = S[s[6]]
        for o in range(s[4], s[4] + s[5], 16):
            nm, v = struct.unpack_from('<2I', b, o); q = x[4] + nm
            if b[q:q + 5] == b'_end\0': return v
    return 0
