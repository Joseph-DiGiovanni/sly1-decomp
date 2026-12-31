## What changed

<!-- What you changed, and why. -->

## What you verified

<!-- The commands you ran and what they printed. -->

- [ ] `make check`
- [ ] `make` builds `build/us/SCUS_971.98` (and `make VERSION=eu` builds `build/eu/SCES_509.17`, if PAL is affected)
- [ ] If `src/`, `include/` or the build changed: `make -f matching/Makefile` prints `MATCH`, and so does `VERSION=eu`
- [ ] No game data, generated assembly or toolchain files in the diff
