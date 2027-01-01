# Ratchet & Clank for PSP

Unofficial port of the first **Ratchet & Clank** (PS2, 2002) to the PSP. It runs natively on the console, without an emulator, and you
build it from your own disc.

**This repository does not contain the game.** There is no executable, music, disc image or ready-made `EBOOT.PBP` here. The program in
this repository reads your disc and builds your copy on your computer.

> **Early version.** All 19 planets load, but nobody has finished the game on a PSP yet. Expect bugs, and keep more than one save.

## What you need

- A **PSP-2000 or later** with custom firmware. The PSP-1000 does not have enough memory. Tested on a PSP-2000 with ARK.
- About 3 GB free on the Memory Stick.
- Your **Ratchet & Clank disc, European version 2.00 (SCES-509.16)**, as `.iso`. The American, Japanese and first European prints will not
  work. The builder checks it before starting.
- 64-bit Windows 10 or 11, or Linux, with about 11 GB free while it builds.

## How to build it

### Windows

1. Download **Source code (zip)** from the [latest release](https://github.com/psp-ports-lab/ratchet-psp/releases/latest) and unzip it.
2. Open `Build Ratchet.bat`.
3. Choose your disc image and the folder where you want the result.
4. Copy the `RATCHET` folder to `PSP/GAME` on your Memory Stick.

The first run downloads about 330 MB of tools to `C:\ratchet-psp-build`. The versions are pinned and every download is verified. Nothing is
installed on Windows, and you can delete that folder when you are done.

### Linux or WSL

With Python 3.10 or later, a C compiler and [PSPDEV](https://github.com/pspdev/pspdev):

```bash
pip install numpy pillow imageio-ffmpeg
python3 psp/tools/build.py "Ratchet & Clank.iso" output --pspdev /usr/local/pspdev
```

`--no-videos` leaves the films out, `--jobs 4` limits how much of the computer it uses. If it stops halfway, run it again: it goes on from
where it was. If something fails, look at `build_log.txt` in the work folder.

The `RATCHET` folder contains parts of your disc: **do not share it**.

## Is it safe?

All the code is here and you can read it before running it. There is no `.exe` in the repository; the ones it uses (Python, ffmpeg and the
compilers) are downloaded from their public pages.

- `Build Ratchet.bat` only opens `psp/windows/setup.ps1`, which downloads the tools and runs `psp/tools/build.py`.
- Downloads come from python.org, PyPI and GitHub. Each one is checked against a fixed SHA-256 hash and discarded if it does not match.
- It does not ask for administrator rights, install anything or send any data. Your disc never leaves your computer.
- Windows may show a blue warning (SmartScreen) because the `.bat` comes from the internet and is not signed.
- If someone gives you a ready-made `EBOOT.PBP`, it did not come from here.

## Language

English, French, German, Spanish and Italian, with their voices, like the original disc. The first time it takes the language of the
console. To change it: **Options > Language**.

## Controls

These are the classic ones. **Options > PSP** has two other layouts, one of them with the camera on L and R, and
**Options > Accessibility** lets you choose what each face button does.

| Button | Playing |
|---|---|
| Analog stick | Move |
| D-pad | Camera |
| Cross | Jump |
| Square | Wrench |
| Circle | Use the weapon in your hand |
| Triangle | Quick Select, talk, use |
| L | Look (L1 and L2) |
| R | Crouch (R1 and R2) |
| Start | Pause menu |
| Select | Map |
| Select + L | Save a photo to `PSP/PHOTO/RATCHET` |
| Select + R | Show or hide the FPS |

## Made for the PSP

The story, levels and difficulty are the ones of the original. **Options > PSP** adds:

- Control layouts, with the button names in the game texts changed to match.
- Assisted camera: off, slow or fast.
- Bigger on-screen counters.
- Frame rate: up to 50, steady 25, free, or free up to 30.
- Texture sharpness and a performance mode.
- FPS and battery on screen. It pauses by itself when the console wakes up and warns when the battery is low.

**Options > Accessibility** adds:

- Face buttons: put jump, weapon, wrench and Quick Select on the button you want. The help texts follow the change.
- Stick dead zone: normal, small or large.
- Look and crouch by holding the button or with one tap.
- Subtitles: original, large, or large on a solid black box.

## What works

- The intro, the films, the menus, the ship and the 19 planets.
- Weapons, gadgets, shops, scenes played by the game engine, music, voices and saving.
- Original lighting, water, chrome reflections and moving skies, with their stars. Explosions and lamps light up the ground and walls around them, depending on height and slope as on PS2. Characters cast a shadow with the shape of their pose. Weapon sights show up in first person, and the picture turns blue underwater.

All 19 planets have run on a real PSP-2000 in an automatic tour that visits several places of each one. Only a few have been played by hand.

## What is missing

- **Playing it through.** Every step that unlocks a planet has been checked with automatic tests. The two hoverboard races, the Batalia cannon and the Aridia shark hunt were also completed by an automatic player, with the rivals held back. Nobody has played the whole game from start to end yet.
- **Speed.** The goal is 25 FPS or more, and every planet averages above that on a PSP-2000. The heaviest are Batalia (26), Kalebo III (27), Gaspar (28), the final Veldin (29) and Quartu (30);
  the others go from 32 to 49. With many enemies or wide views it can still drop below 20 for a while.
- Sleep mode has not been tested enough on a console.

## Saves

The memory card is the `tarjeta` folder inside `RATCHET`. Copy it somewhere else before replacing the game with a newer version.

## How to help

You do not need to be a programmer: play and send your logs. **Issues > New issue** has one form for bugs and another to tell us how fast
it runs on your PSP. Everything is explained in [CONTRIBUTING.md](CONTRIBUTING.md).

Attach logs only (`inicio.txt`, `junto.txt`, `logica.txt` and their `_ant` copies): the other files in the folder contain parts of the game.

## How it is made

The game code is not in this repository. The builder reads it from your disc and translates it, instruction by instruction, from the PS2
processor to the one in the PSP. Drawing, sound, saving and the slowest calculations are written by hand for the PSP. To get the memory each
planet starts with, it runs the start-up code of the game on your computer; no console BIOS or emulator is needed. Details, in Spanish, are
in [docs/TECNICO.md](docs/TECNICO.md).

It would not exist without:

- [OpenRAC/rac1-decomp](https://github.com/OpenRAC/rac1-decomp) (GPL-3.0): its disc format readers and address tables, downloaded when you
  build.
- [OpenRAC](https://github.com/OpenRAC/OpenRAC) (its `extractor`, MIT, Kryštof "Lynder063" Malinda) and ReRAC (ISC, ReRAC contributors): how the
  3D scene of the title screen is stored and lit. Notice in `psp/tools`.
- [OpenGOAL](https://github.com/open-goal/jak-project) (ISC): the behaviour of the sound engine. Notice in `psp/sonido`.
- mcidclan (MIT): the start-up code of the Media Engine. Notice in `psp/sonido/me`.

## License and notice

The code in this repository is under the [GNU GPL, version 3](LICENSE). That license does not cover the game, which is not included and
belongs to its owners.

Ratchet & Clank and its trademarks belong to Sony Interactive Entertainment. This project is not affiliated with or endorsed by Sony or
Insomniac Games. It is free, it is not sold and it does not accept donations.

Ready-made builds, disc images and links to them are not shared here, and will be removed from Issues. If you own rights to something in
this repository and want it taken down, open an Issue and it will be handled.
