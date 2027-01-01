<img align="right" width="108" alt="OpenThievius icon" src="branding/openthievius.png">

# Sly Cooper and the Thievius Raccoonus (PS2) Decompilation

[![OpenThievius](https://img.shields.io/badge/Project-OpenThievius-2a6db5?logo=github&logoColor=white)](https://github.com/OpenThievius/OpenThievius)
[![Discord](https://img.shields.io/badge/Discord-Join%20Community-5865F2?logo=discord&logoColor=white)](https://discord.gg/58HZCCvxHh)

A complete **decompilation** of the PlayStation 2 game *Sly Cooper and the Thievius Raccoonus* (Sucker Punch Productions, 2002) to C++. It covers two releases: NTSC-U v1.00 (`SCUS_971.98`) and PAL (`SCES_509.17`, *Sly Raccoon*). The project is part of **[OpenThievius](https://github.com/OpenThievius/OpenThievius)**.

`make` builds the game with the toolchain it was made with, and needs no disc. The same source builds both retail executables byte for byte, which [`matching/`](matching/README.md) proves with your own disc.

> [!NOTE]
> The repository contains **no game assets, retail executables or disassembly**. Playing the game requires a legally owned copy of it. Read [`LEGAL.md`](LEGAL.md) before contributing.

---

## Building the game

You need `make`, Python 3.9 or later, Sony's PlayStation 2 SDK 2.4, which holds the original compilers, assemblers and linker, and [wibo](https://github.com/decompals/wibo) or Wine to run them. The SDK is proprietary: the project does not distribute it or say where to get it.

```sh
git clone https://github.com/OpenThievius/sly1-decomp.git
cd sly1-decomp
ln -s /path/to/ee/gcc toolchain   # the SDK's; git ignores both links
ln -s /path/to/wibo wibo
make -j8                          # built: build/us/SCUS_971.98
make -j8 VERSION=eu               # built: build/eu/SCES_509.17, the PAL version
```

Run it in a PS2 emulator with your disc for the game's data: `pcsx2-qt -elf build/us/SCUS_971.98 -- <disc image>` (the PAL executable with the PAL disc).

This repository is the source of the game as it shipped, and does not change it: no fixes, features or mods. Each function compiles to retail's code, except where that cannot be done legally: the parts retail wrote in assembly, which are our own here. [`docs/BUILDING.md`](docs/BUILDING.md#where-it-differs-from-retail) lists every difference and how to build 20 library functions exactly, which takes an assembler the SDK does not have.

### The source

| Folder | Contents |
|---|---|
| `src/game/`, `include/` | the game, by area: `player`, `characters`, `bosses`, `objects`, `minigames`, `world`, `script`, `ui`, `camera`, `animation`, `physics`, `effects`, `render`, `audio`, `math`, `system` |
| `src/sdk/` | Sony's libraries |
| `src/runtime/`, `src/libm/` | the C and C++ runtime and the math library |
| `src/vu/` | the microprograms of the vector units |
| `tools/`, `tests/` | what the build and `make check` run |
| `matching/` | the proof that the source is the retail game's |

---

## Supported versions

- **NTSC-U** (`SCUS_971.98`) is the primary version.
- **PAL** (`SCES_509.17`, *Sly Raccoon*) is the same source with `VERSION_EU` defined.

---

## Documentation

| Document | Contents |
|---|---|
| [`docs/BUILDING.md`](docs/BUILDING.md) | How the build works, and the hand-written code |
| [`docs/TOOLCHAIN.md`](docs/TOOLCHAIN.md) | The original programs and flags |
| [`docs/PORTING.md`](docs/PORTING.md) | Where the PS2-specific code is, for porting |
| [`docs/VU_MICROCODE.md`](docs/VU_MICROCODE.md) | The VU microprograms |
| [`docs/DISC.md`](docs/DISC.md), [`docs/OBJECTS.md`](docs/OBJECTS.md) | The disc's data formats, and the level data's object classes and events |
| [`docs/NAMING.md`](docs/NAMING.md) | How functions, globals and types are named |
| [`docs/ROADMAP.md`](docs/ROADMAP.md) | Completed and planned work |
| [`AGENTS.md`](AGENTS.md) | The rules |

---

## Contributing

Contributions are welcome in several areas: code readability, research into the game's data formats, tooling and documentation.

- Read [`CONTRIBUTING.md`](CONTRIBUTING.md) and [`AGENTS.md`](AGENTS.md) first. The core rules: derive everything from the retail executable of your own disc and public hardware documentation, take nothing from anyone else's work, and commit nothing proprietary.
- Claim tasks in the pinned **[Contributor coordination](https://github.com/OpenThievius/sly1-decomp/issues/1)** issue.
- The game does not change: after any change to `src/` or `include/`, both versions still match ([`matching/`](matching/README.md)).
- Run `make check` before committing.
- Discussion, questions and coordination take place on **[Discord](https://discord.gg/58HZCCvxHh)**.

---

## Credits

sly1-decomp is part of [OpenThievius](https://github.com/OpenThievius/OpenThievius). The decompilation is its contributors' work, derived from the retail executable of a disc they own and from public hardware documentation; nothing comes from other projects or from the prototype ([`LEGAL.md`](LEGAL.md#our-own-work-only)).

Thanks to the developers of [OpenRAC](https://github.com/OpenRAC/OpenRAC), whose PlayStation 2 *Ratchet & Clank* decompilations inspired this project.

The build runs the Windows compiler and linker with [wibo](https://github.com/decompals/wibo) on Linux and macOS; each contributor installs it.

---

## License

- The repository is dedicated to the public domain under [CC0 1.0 Universal](LICENSE). [`LEGAL.md`](LEGAL.md) explains what this covers.
- It contains no third-party code ([`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)) and nothing proprietary: no game data, no SDK code or headers, no toolchain.
- *Sly Cooper* is a trademark of Sony Interactive Entertainment. Sucker Punch Productions developed the game. This is an unofficial fan project, not affiliated with or endorsed by either company.
