#!/usr/bin/env python3
"""Builds the complete RATCHET folder from your own Ratchet & Clank disc (PS2, Europe, SCES-509.16).

    python3 psp/tools/build.py "Ratchet & Clank.iso" output [--work folder] [--pspdev folder] [--jobs n] [--no-videos]

Needs Python 3.10 or later with numpy, Pillow and imageio-ffmpeg. Downloads the disc format readers of the public OpenRAC decompilation and, on Windows,
the compilers. Everything else happens on this computer and nothing from the disc is sent anywhere. The result contains parts of the game: keep it to yourself.
If it stops halfway, run it again: it goes on from where it was.
"""
import argparse, hashlib, io, os, re, shutil, struct, subprocess, sys, tarfile, threading, time, urllib.request, zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import compila

ROOT = Path(__file__).resolve().parents[2]
ELF, ELF_SHA = 'SCES_509.16', '17f8a846329fd10798cb97847e9610e5eecd1867668420ed627b2292a96b122b'
OPENRAC_REV = '6ef91404e546c63e8086dcc1055529719a7b5f51'
OPENRAC_URL = f'https://codeload.github.com/OpenRAC/rac1-decomp/zip/{OPENRAC_REV}'
OPENRAC_SHA = 'b9dfca1a98ff53628c685e68628db6e6413fbb1db3feb045eb0896fa242e477f'      # of the files below (tree_sha)
WIN_PSPDEV = ('https://github.com/dmang-dev/pspdev-win/releases/download/v2/pspdev-win-15.2.0-v2.zip', '037f902acd90cfcf4711aeee6462479a6d0eabee6faf93ff44fe1081e653d512', 'PSP compiler (125 MB)')
WIN_MSYS = ('https://github.com/msys2/msys2-installer/releases/download/2026-12-16/msys2-base-x86_64-20261216.tar.xz', '4fc0648206189b7a97146dcd52ab305e26f64475910d7933f2e905d3d5c2b702', 'MSYS2 libraries (43 MB)')
LEVELS = range(19); VIDEOS = [1, *range(22, 40), *range(52, 64), 67, 68, 69, *range(75, 79), *range(84, 88)]; DUBBED = [n for n in VIDEOS if 22 <= n < 70 and n not in (53, 54)]
PROGRAM_END = 0x08BE8000      # a level program must end before this address or the console cannot reserve the memory of the game


class BuildError(Exception):
    """An error explained to the user, without a traceback."""


def say(text): print(text, flush=True)


# ---------------------------------------------------------------- disc

def check_disc(iso: Path) -> bytes:
    """Returns the executable of the disc after checking that it is the right game."""
    if not iso.exists(): raise BuildError(f'Cannot find {iso}')
    with open(iso, 'rb') as f:
        f.seek(16 * 2048)
        if f.read(6) != b'\x01CD001': raise BuildError('This file is not a DVD image. It must be an .iso; if it is .zip, .7z or .chd, convert it first.')
        f.seek(16 * 2048 + 158); lba, size = struct.unpack('<I4xI', f.read(12)); f.seek(lba * 2048); root = f.read(size); i = 0; found = None; names = []
        while i < len(root):
            n = root[i]
            if not n: i = (i // 2048 + 1) * 2048; continue
            name = root[i + 33:i + 33 + root[i + 32]].split(b';')[0].decode('ascii', 'replace'); names.append(name)
            if name == ELF: found = struct.unpack('<I4xI', root[i + 2:i + 14])
            i += n
        if not found:
            other = next((n for n in names if re.match(r'S[CL][EUPK][SMD]_\d', n)), 'none')
            raise BuildError(f'This disc is not the European Ratchet & Clank (SCES-509.16). Executable found: {other}.')
        f.seek(found[0] * 2048); elf = f.read(found[1])
    if hashlib.sha256(elf).hexdigest() != ELF_SHA:
        raise BuildError('The executable on the disc is not the expected one. The port needs the European version 2.00 of the disc (SCES-509.16); the first print is different. '
                         'If yours is that version, the copy is damaged: dump your disc again.')
    return elf


# ---------------------------------------------------------------- downloads

def file_sha(p: Path) -> str:
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        while b := f.read(1 << 20): h.update(b)
    return h.hexdigest()


def fetch(url, sha, what, dest: Path) -> Path:
    if sha and dest.exists() and file_sha(dest) == sha: return dest
    say(f'  downloading {what}'); dest.parent.mkdir(parents=True, exist_ok=True); tmp = dest.with_suffix('.part')
    try:
        with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'ratchet-psp-build'}), timeout=60) as r, open(tmp, 'wb') as o: shutil.copyfileobj(r, o, 1 << 20)
    except OSError as e: raise BuildError(f'Could not download {what} from {url}\n  ({e})\nCheck your connection and try again.')
    if sha and file_sha(tmp) != sha: tmp.unlink(); raise BuildError(f'The download of {what} does not match the expected file, so it was discarded. Please try again.')
    tmp.replace(dest); return dest


def wanted(name): return name == 'config/overlays/functions.tsv' or re.fullmatch(r'tools/extract/(?!test_)\w+\.(py|tsv)', name)


def tree_sha(root: Path) -> str:
    """Hash of the files that are used: the bytes of a GitHub zip can change while its contents do not."""
    h = hashlib.sha256()
    for f in sorted((f.relative_to(root).as_posix() for f in root.rglob('*') if f.is_file() and wanted(f.relative_to(root).as_posix()))): h.update(f.encode() + b'\0' + (root / f).read_bytes().replace(b'\r\n', b'\n') + b'\0')
    return h.hexdigest()


def get_openrac(work: Path, given):
    out = work / 'openrac'
    if given:
        shutil.rmtree(out, ignore_errors=True)
        for f in given.rglob('*'):
            r = f.relative_to(given).as_posix()
            if f.is_file() and wanted(r): (out / r).parent.mkdir(parents=True, exist_ok=True); shutil.copyfile(f, out / r)
    if out.exists() and tree_sha(out) == OPENRAC_SHA: return out
    if given: raise BuildError('That copy of OpenRAC is not the expected revision: ' + OPENRAC_REV)
    data = fetch(OPENRAC_URL, None, 'the disc format readers of OpenRAC', work / 'downloads/openrac.zip'); shutil.rmtree(out, ignore_errors=True)
    with zipfile.ZipFile(data) as z:
        for m in z.infolist():
            r = m.filename.partition('/')[2]
            if not m.is_dir() and wanted(r): (out / r).parent.mkdir(parents=True, exist_ok=True); (out / r).write_bytes(z.read(m))
    if tree_sha(out) != OPENRAC_SHA: raise BuildError('The downloaded OpenRAC files are not the expected version.')
    data.unlink(); return out


def get_pspdev(work: Path, given):
    exe = compila.EXE
    for p in (given, Path(os.environ['PSPDEV']) if os.environ.get('PSPDEV') else None):
        if p and (p / f'bin/psp-gcc{exe}').exists(): return p.resolve()
    if os.name != 'nt':
        if Path('/usr/local/pspdev/bin/psp-gcc').exists(): return Path('/usr/local/pspdev')
        raise BuildError('Install the PSP compiler (github.com/pspdev/pspdev) and pass its folder with --pspdev.')
    out = work / 'pspdev'
    if (out / 'ready').exists(): return out
    tools = fetch(*WIN_PSPDEV, work / 'downloads/pspdev.zip'); msys = fetch(*WIN_MSYS, work / 'downloads/msys2.tar.xz'); say('  unpacking the compiler'); shutil.rmtree(out, ignore_errors=True)
    with zipfile.ZipFile(tools) as z: z.extractall(out)
    if not (out / 'bin').exists():      # the zip has a folder inside
        for p in list(next(p.parent for p in out.glob('*/bin')).iterdir()): shutil.move(p, out / p.name)
    with tarfile.open(msys, 'r:xz') as t:
        for m in t:
            if m.isfile() and re.search(r'/usr/bin/msys-[^/]+\.dll$', m.name) and not (out / 'bin' / m.name.rsplit('/', 1)[1]).exists(): (out / 'bin' / m.name.rsplit('/', 1)[1]).write_bytes(t.extractfile(m).read())
    (out / 'ready').write_text('ok'); tools.unlink(); msys.unlink(); return out


def host_compiler():
    """The compiler of this computer, for the start-up simulator."""
    for c in ('gcc', 'clang', 'cc'):
        if shutil.which(c): return [c]
    try: import ziglang; return [sys.executable, '-m', 'ziglang', 'cc']
    except ImportError: raise BuildError('A C compiler is needed: install gcc or clang, or run "pip install ziglang".')


# ---------------------------------------------------------------- steps

def anon(text: str) -> str:
    """The log is shared in bug reports: the home folder, which contains the user name, is written as ~."""
    for home in {str(Path.home()), os.environ.get('USERPROFILE', ''), os.environ.get('HOME', '')}:
        parts = [re.escape(x) for x in re.split(r'[\\/:]+', home) if x]
        if len(parts) > 1: text = re.sub(r'(?i)[\\/]?' + parts[0] + r':?[\\/]+' + r'[\\/]+'.join(parts[1:]) + r'(?![\w.-])', '~', text)
    return text


def free_memory() -> int | None:
    """Bytes that programs can still ask for, or None when the system does not tell."""
    try:
        if os.name == 'nt':
            import ctypes
            class Status(ctypes.Structure): _fields_ = [('size', ctypes.c_uint32), ('load', ctypes.c_uint32)] + [(k, ctypes.c_uint64) for k in ('phys', 'phys_free', 'page', 'page_free', 'virt', 'virt_free', 'ext')]
            s = Status(); s.size = ctypes.sizeof(s)
            return min(s.page_free, s.phys_free * 3 // 2) if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(s)) else None
        m = {k: int(v.split()[0]) << 10 for k, v in (l.split(':') for l in Path('/proc/meminfo').read_text().splitlines()) if v.split()}
        return m['MemAvailable'] + m.get('SwapFree', 0) // 2
    except (OSError, ValueError, KeyError, AttributeError): return None


class Build:
    def __init__(self, tree: Path, log: Path, env, jobs): self.tree, self.log, self.env, self.jobs, self.lock, self.alone = tree, log, env, jobs, threading.Lock(), threading.Lock()

    def note(self, name, text):
        with self.lock, open(self.log, 'a', encoding='utf-8') as f: f.write(f'\n===== {name}\n{anon(text)}')

    def run(self, name, *cmd, **env):
        """One tool, once: its mark is only left when it finishes well."""
        mark = self.tree / 'done' / re.sub(r'\W+', '_', name)
        if mark.exists(): return
        def go():
            t = time.time(); p = subprocess.run([str(c) for c in cmd], cwd=self.tree, env={**self.env, **env}, stdin=subprocess.DEVNULL, capture_output=True, text=True, encoding='utf-8', errors='replace')
            self.note(f'{name} ({time.time() - t:.0f} s)', p.stdout + p.stderr); return p
        p = go()
        if p.returncode and 'MemoryError' in p.stderr + p.stdout:      # the computer ran out of memory: the ones that failed try again one by one
            with self.alone: say(f'  {name}: not enough memory, trying again'); time.sleep(20); p = go()
        if p.returncode: raise BuildError(f'This step failed: {name}\n' + anon('\n'.join((p.stdout + p.stderr).splitlines()[-12:])) + f'\n\nThe full log is in {anon(str(self.log))}')
        mark.touch()

    def tool(self, name, script, *a, **env): self.run(name, sys.executable, f'psp/tools/{script}.py', *a, **env)

    def together(self, *calls, each=0):
        """Independent steps, several at a time. The first failure stops the ones that have not started. each: memory one of them needs, in GB."""
        jobs = self.jobs; free = free_memory() if each else None
        if free is not None and (fit := max(1, int((free / (1 << 30) - 1) / each))) < jobs: jobs = fit; say(f'  {jobs} at a time, to fit in the memory of this computer')
        with ThreadPoolExecutor(jobs) as x:
            fs = [x.submit(c) for c in calls]
            try:
                for f in fs: f.result()
            except BaseException:
                for f in fs: f.cancel()
                raise

    def make(self, name, folder: Path, sources, extra='', title=None, made=()):
        """Compiles one program in its own folder. sources: folders to copy next to each other; made: files written there."""
        mark = self.tree / 'done' / re.sub(r'\W+', '_', name)
        if mark.exists(): return
        shutil.rmtree(folder.parent, ignore_errors=True)
        for s, d in sources: shutil.copytree(s, folder.parent / d, dirs_exist_ok=True)
        for f, t in made: (folder / f).write_bytes(t if isinstance(t, bytes) else t.encode())
        ok, text = compila.compila(folder, self.env['PSPDEV'], self.env, extra, title); self.note(name, text)
        if not ok: raise BuildError(f'This step failed: {name}\n' + anon('\n'.join(text.splitlines()[-12:])) + f'\n\nThe full log is in {anon(str(self.log))}')
        mark.touch()


def boot(b: Build, elf: bytes, iso):
    """Runs the start-up code of the game on this computer, once per planet, to get the memory each one starts with."""
    w = b.tree / 'work'; (w / 'game.elf').write_bytes(elf); exe = w / ('boot' + compila.EXE)
    unix = [] if os.name == 'nt' else ['-D_GNU_SOURCE', '-D_fseeki64=fseeko64', '-D_aligned_malloc(n,a)=aligned_alloc(a,n)']
    b.run('compile the start-up simulator', *host_compiler(), '-O2', '-w', '-frounding-math', '-fno-strict-aliasing', '-fno-sanitize=all', *unix, '-o', exe, 'psp/arranque/arranca.c', '-lm')

    table = {l.split('\t')[0]: l.rstrip().split('\t')[5] for l in (b.tree / 'ref/openrac/config/overlays/functions.tsv').read_text('utf-8').splitlines() if l.count('\t') >= 5}

    def one(n):
        at = {k: next(x[3:] for x in table[f].split(',') if x.startswith('%02d:' % n)) for k, f in (('INIT', 'func_L00_002422D8'), ('PASO', 'func_L00_002657B8'), ('PIDE', 'func_0020D348'))}
        b.run(f'start-up {n}', exe, iso, 'work/game.elf', n, f'work/n{n}', TOPE='9000', CAPTURA='1', **at)
        b.run(f'objects {n}', exe, iso, 'work/game.elf', n, f'work/t{n}', TOPE='9000', CAPTURA='1', FUERZA='1', **at)
        b.tool(f'return to planet {n}', 'regreso', f'work/n{n}.cap', f'work/t{n}.cap', f'out/nivel{n}/regreso.bin')
        m = (w / f'n{n}.mem')
        if m.exists():      # 0x15ee80: 50 Hz (PAL). At 60 Hz the screens are misplaced and the scenes of the other version are asked for
            with open(m, 'rb') as f: f.seek(0x15ee80); pal = f.read(4)
            if pal != b'\1\0\0\0': raise BuildError(f'The start-up of planet {n} did not end in the 50 Hz mode of the European disc.')
        if m.exists(): d = m.read_bytes(); (w / f'ram{n}.bin').write_bytes(d[:32 << 20]); m.replace(w / f'nivel{n}.mem'); (w / f'n{n}.vum').replace(w / f'vum{n}.bin')
    b.together(*[lambda n=n: one(n) for n in LEVELS])


def title(b: Build, iso):
    """The 3D scene of the title screen, and its sound: the game plays five effects of a bank of its own, mixed here once."""
    exe = b.tree / 'work' / ('title_sound' + ('.exe' if os.name == 'nt' else ''))
    def scene(): b.tool('title scene', 'convierte', iso, 99, 'out/nivel0/titulo3d.bin', 'work/game.elf', 3)
    def sound():
        b.tool('title bank', 'sonido', iso, 99, 'work/sonido99.bin')
        b.run('title sound program', *host_compiler(), '-O1', '-w', '-fno-strict-aliasing', *(['-fno-sanitize=all'] if 'ziglang' in host_compiler() else []), '-DSND_HOST', '-o', exe, 'psp/sonido/titulo_pc.c', 'psp/sonido/snd989.c', 'psp/sonido/snd_spu.c', '-lm')
        b.run('title sound', exe, 'work/sonido99.bin', 'work/game.elf', 'out/titulo.pcm')
    b.together(scene, sound)


def heat(b: Build, n):
    """calor.bin and uso.bin: how much each texture is read per frame, measured beforehand and matched by content."""
    w = b.tree / 'work'; m = (w / f'nivel{n}.bin').read_bytes(); h = struct.unpack_from('<4s21I', m); k = (w / f'calor{n}.bin').read_bytes(); known = {k[i:i + 8]: k[i + 8:i + 16] for i in range(0, len(k), 16)}; o = b''; missing = 0
    for i in range(h[2]):
        x = struct.unpack_from('<9I', m, h[3] + i * 36); v = known.get(hashlib.md5(m[x[3]:x[0]] + m[x[0]:x[0] + 1024]).digest()[:8]); missing += v is None; o += v or struct.pack('<2I', 400, 100)
    f = b.tree / 'out' / f'nivel{n}'; (f / 'calor.bin').write_bytes(struct.pack('<2I', h[4], h[2]) + o); (f / 'uso.bin').write_bytes(struct.pack('<2I', h[4], h[2]) + struct.pack('<I', 1) * 6144); b.note(f'heat {n}', f'{h[2]} textures, {missing} not measured\n')


def level(b: Build, n):
    """The program of one planet."""
    t, src = b.tree, b.tree / ('psp' if not n else f'work/n{n}'); folder = t / 'obj' / f'nivel{n}' / 'junto'
    code = lambda f: (src / f).read_bytes()
    b.make(f'program {n}', folder, [(src / 'junto', 'junto'), (src / 'logica', 'logica'), (src / 'dibujo', 'dibujo'), (src / 'sonido', 'sonido'), (t / 'psp/cine', 'cine')], '-DMENU' + (f' -DNIVEL={n}' if n else ''), f'Ratchet {n}',
           [(f.name, f.read_bytes()) for f in (src / 'sonido').glob('*.[ch]')] + [('puente.S', code('logica/puente.S')), ('kubridge.S', code('logica/kubridge.S')), ('codigo.S', (t / f'work/n{n}/codigo.S').read_bytes()),
            ('logica.c', '#include "../logica/main.c"\n'), ('dibujo.c', '#include "../dibujo/main.c"\n')])
    end = compila.fin_de(folder / 'ratchet_junto.elf')
    if not 0 < end < PROGRAM_END: raise BuildError(f'The program of planet {n} does not fit in the memory of the console ({end:08x}).')


README = """Ratchet & Clank for PSP (unofficial port)

1. Connect the PSP over USB.
2. Copy the RATCHET folder to PSP/GAME on the Memory Stick (it needs about 3 GB free).
3. Eject the PSP from the computer and open the game in Game > Memory Stick.

You need a PSP-2000 or later with custom firmware.
The language is chosen in Options > Language.
This folder contains parts of your disc: do not share it.
"""


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('disc', type=Path); p.add_argument('output', type=Path); p.add_argument('--work', type=Path, help='folder for downloads and compilation (default: output/_work)')
    p.add_argument('--pspdev', type=Path); p.add_argument('--openrac', type=Path, help='use your own clone of OpenRAC/rac1-decomp'); p.add_argument('--jobs', type=int, default=max(1, min(8, (os.cpu_count() or 2) - 1)))
    p.add_argument('--no-videos', action='store_true', help='leave the films out: faster, and the folder takes 1 GB less')
    p.add_argument('--atracdenc', help='path to atracdenc, to put music in the PSP menu')
    a = p.parse_args(); work = (a.work or a.output / '_work').resolve(); iso = a.disc.resolve(); final = a.output.resolve() / 'RATCHET'
    try: import numpy, PIL, imageio_ffmpeg
    except ImportError as e: raise BuildError(f'Python module missing: {e.name}. Run: pip install numpy pillow imageio-ffmpeg')
    work.mkdir(parents=True, exist_ok=True); a.output.mkdir(parents=True, exist_ok=True)
    if shutil.disk_usage(work).free < 9 << 30: raise BuildError(f'Not enough space: about 9 GB free are needed in {work}')

    say('1/7 Checking your disc'); elf = check_disc(iso)
    say('2/7 Getting the tools ready'); pspdev = get_pspdev(work, a.pspdev); openrac = get_openrac(work, a.openrac)
    h = hashlib.sha256()
    for f in sorted(f for f in (ROOT / 'psp').rglob('*') if f.is_file() and '__pycache__' not in f.parts): h.update(f.relative_to(ROOT).as_posix().encode() + f.read_bytes())
    tree = work / 'build'; key = tree / 'version.txt'
    if not key.exists() or key.read_text() != h.hexdigest():      # another version of the port: start over
        shutil.rmtree(tree, ignore_errors=True); shutil.copytree(ROOT / 'psp', tree / 'psp', ignore=shutil.ignore_patterns('__pycache__')); shutil.copytree(openrac, tree / 'ref/openrac')
        for d in ('done', 'obj', 'out/videos', 'work', *(f'out/nivel{n}' for n in LEVELS)): (tree / d).mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(tree / 'psp/tools/perfiles.zip') as z: z.extractall(tree / 'work')
        key.write_text(h.hexdigest())
    env = {k: v for k, v in os.environ.items() if not k.startswith(('PSP', 'PYTHON'))} | {'PSPDEV': str(pspdev), 'PYTHONUTF8': '1', 'PYTHONDONTWRITEBYTECODE': '1', 'PATH': str(pspdev / 'bin') + os.pathsep + os.environ.get('PATH', '')}
    b = Build(tree, work / 'build_log.txt', env, a.jobs); b.log.write_text(f'ratchet-psp {(ROOT / "psp/VERSION").read_text().strip()}, {sys.platform}, Python {sys.version.split()[0]}\n', 'utf-8')

    say('3/7 Starting each planet to get its memory (a few minutes)'); boot(b, elf, iso)
    say('4/7 Translating the code of the game')
    b.tool('program code 0', 'programa', 0); b.together(*[lambda n=n: b.tool(f'program code {n}', 'programa', n) for n in LEVELS if n], each=2)

    say('5/7 Converting models, textures, sound and screens (the longest step)'); o = 'out'
    def model(n): b.tool(f'models {n}', 'convierte', iso, n, f'work/nivel{n}.bin', 'todas', 3); heat(b, n)
    b.together(*[lambda n=n: model(n) for n in LEVELS], *[lambda n=n: b.tool(f'sound {n}', 'sonido', iso, n, f'{o}/nivel{n}/sonido.bin') for n in LEVELS],
               *[lambda n=n: b.tool(f'effects {n}', 'efectos', iso, f'{o}/nivel{n}/efectos.bin', f'work/efectos{n}.png', n) for n in LEVELS],
               *[lambda n=n: b.tool(f'icons {n}', 'banco', f'work/n{n}.alijo', f'work/ram{n}.bin', f'{o}/nivel{n}/banco.bin') for n in LEVELS],
               lambda: b.tool('texts', 'textos', iso, 'work/textosN.bin', *LEVELS), lambda: b.tool('screens', 'inicio', iso, 'work'), lambda: b.tool('counters', 'marcador', iso, f'{o}/marcador.bin'),
               lambda: b.tool('menu files', 'disco', 'work/ram0.bin', iso, f'{o}/disco.bin'), lambda: b.tool('scenes', 'escenas', iso, 'work/ram%d.bin', f'{o}/escenas.bin'), lambda: b.tool('voices', 'voces', iso, f'{o}/voces.bin'))
    out = tree / 'out'; w = tree / 'work'
    for n in LEVELS: shutil.copyfile(w / f'textos{n}.bin', out / f'nivel{n}/textos.bin'); shutil.copyfile(w / f'carga{n}.bin', out / f'nivel{n}/carga.bin'); shutil.copyfile(out / 'marcador.bin', out / f'nivel{n}/marcador.bin'); shutil.copyfile(w / f'n{n}.alijo', out / f'nivel{n}/alijo.bin')
    for f in (*(f'inicio{l}.bin' for l in (0, 2, 3, 4, 5)), 'nombres.bin', 'musica.pcm', 'fondo.png'): shutil.copyfile(w / f, out / f)
    b.tool('title screen', 'titulo', 'out'); title(b, iso)
    if not a.no_videos:
        say('    films')
        b.together(*[lambda n=n: b.tool(f'film {n}', 'videos', iso, 'out/videos', n) for n in VIDEOS], *[lambda n=n: b.tool(f'film voices {n}', 'videos', iso, 'out/videos', n, DOBLAJES='1') for n in DUBBED])

    say('6/7 Compiling')
    m = tree / 'psp'; prx = {}
    for name, folder, src, extra in (('ratchet_caja', 'caja', 'caja', ()), ('ratchet_video', 'video', 'video', ()), ('ratchet_me', 'me', 'sonido/me', [('snd_me.h', (m / 'sonido/snd_me.h').read_bytes())])):
        b.make(folder, tree / 'obj' / folder / folder, [(m / src, folder)], made=extra); prx[name] = tree / 'obj' / folder / folder / f'{name}.prx'
    b.make('main program', tree / 'obj/main/inicio', [(m / 'inicio', 'inicio'), (m / 'cine', 'cine')]); b.together(*[lambda n=n: level(b, n) for n in LEVELS])

    say('7/7 Copying the result'); eboot = out / 'EBOOT.PBP'; shutil.copyfile(tree / 'obj/main/inicio/EBOOT.PBP', eboot)
    subprocess.run([sys.executable, 'psp/tools/portada.py', 'out/fondo.png', 'out/EBOOT.PBP'], cwd=tree, env=env, check=True, capture_output=True)
    if a.atracdenc: subprocess.run([sys.executable, 'psp/tools/musica_menu.py', 'out/musica.pcm', 'out/EBOOT.PBP', a.atracdenc], cwd=tree, env=env, check=True, capture_output=True)
    for n in LEVELS:
        d = out / f'nivel{n}'; shutil.copyfile(tree / f'obj/nivel{n}/junto/EBOOT.PBP', d / 'EBOOT.PBP'); shutil.copyfile(w / f'nivel{n}.bin', d / 'nivel3.bin'); shutil.copyfile(w / f'nivel{n}.mem', d / {0: 'quieto.mem', 1: 'novalis.mem'}.get(n, f'nivel{n}.mem'))
        for name, f in prx.items(): shutil.copyfile(f, d / f'{name}.prx')
    if shutil.disk_usage(a.output).free < sum(f.stat().st_size for f in out.rglob('*') if f.is_file()) + (100 << 20): raise BuildError(f'Not enough space in {a.output}: 3.2 GB are needed.')
    shutil.copytree(out, final, dirs_exist_ok=True, ignore=shutil.ignore_patterns('fondo.png')); (final.parent / 'README.txt').write_text(README, 'utf-8')
    say(f'\nDone: {final}\nCopy it to PSP/GAME on your Memory Stick.')


if __name__ == '__main__':
    for s in (sys.stdout, sys.stderr):
        if isinstance(s, io.TextIOWrapper): s.reconfigure(encoding='utf-8')
    try: main()
    except BuildError as e: say(f'\nThe build failed.\n{e}'); sys.exit(1)
