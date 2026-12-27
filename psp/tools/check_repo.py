#!/usr/bin/env python3
"""Checks that the repo has no game files or build output. GitHub runs it on every pull request."""
import ast
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BAD_EXT = set(".iso .bin .cue .img .elf .pbp .prx .irx .rvd .at3 .wav .mp3 .bmp .png .jpg .gif .exe .dll .o .a .gcda .log".split())
BAD_NAME = ("sces_", "scus_", "ratchet.pbp")
MAGIC = {b"\x7fELF": "ELF executable", b"\0PBP": "EBOOT.PBP", b"~PSP": "PSP module", b"MZ": "Windows executable", b"RIFF": "audio"}
BIG = 700_000


def main():
    files = subprocess.run(["git", "ls-files", "-z"], cwd=ROOT, capture_output=True, check=True).stdout.decode().split("\0")
    bad = []
    for f in filter(None, files):
        p = ROOT / f
        data = p.read_bytes()
        if p.suffix.lower() in BAD_EXT or any(part.lower().startswith(BAD_NAME) for part in Path(f).parts):
            bad.append(f"{f}: this kind of file does not belong in the repo")
        for m, what in MAGIC.items():
            if data.startswith(m):
                bad.append(f"{f}: looks like {what}")
        if len(data) > BIG:
            bad.append(f"{f}: too big, {len(data) // 1024} KB")
        if b"\0" in data and f != "psp/tools/perfiles.zip":
            bad.append(f"{f}: is binary")
        if p.suffix == ".py":
            try:
                ast.parse(data, f)
            except SyntaxError as e:
                bad.append(f"{f}: {e}")
    print(*(bad or [f"{len(files) - 1} files, all good"]), sep="\n")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
