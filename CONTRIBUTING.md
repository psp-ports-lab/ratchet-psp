# How to help

*Issues and pull requests in Spanish are welcome too. También puedes escribir en español.*

## Sending logs (no programming needed)

The game writes down what happens by itself. The files are in `PSP/GAME/RATCHET` on your Memory Stick:

| File | What it has |
|---|---|
| `inicio.txt` | The intro, the films and the trips between planets |
| `nivelN/junto.txt` | The last time you played planet N: speed, memory and warnings |
| `nivelN/logica.txt` | What the game code did on that planet, and where it failed if it crashed |
| `build_log.txt` | From the builder, in `C:\ratchet-psp-build`, if the build failed |

N goes from 0 (Veldin, the first one) to 18, in the order of the story. The logs of the time before are kept as
`junto_ant.txt` and `logica_ant.txt`. **Opening the same planet twice more overwrites them**, so copy them before you play again.

1. Connect the PSP over USB and copy those files to your computer.
2. On GitHub, go to **Issues > New issue** and choose **Bug** or **Performance**.
3. Drag the files into the form.

The logs do not contain your name or account data. They are plain text, so you can read them before uploading; anything you attach is public.

**Never upload** `EBOOT.PBP`, the `.bin` and `.mem` files, the videos, your save or the whole folder. They contain parts of the game and the
Issue would be deleted.

## Sending code

1. Fork the repository and use one branch per change.
2. To compile, use the builder. [docs/TECNICO.md](docs/TECNICO.md) (in Spanish) explains how everything works.
3. Play the planets your change touches. For speed changes, measure on a real PSP: PPSSPP does not reproduce its timings.
4. Run `python3 psp/tools/check_repo.py`, which looks for files that must not be in the repository. GitHub runs it too.
5. Open the pull request and tell us what you tested.

Rules:

- Nothing from the game: no executables, images, sound, texts or code taken from the disc.
- If you bring code from another project, its license must be compatible with the GPL-3.0 and you must give credit.
- Small changes about a single topic get reviewed faster.

## Where to start

- Playing a planet from beginning to end and telling us if you could finish it.
- Speed on the planets that nobody has measured.
- The 3D title scene, which is a still picture for now.
