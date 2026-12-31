# Third-party notices

The repository holds **no third-party code** and takes none in: its contributors write everything
([LEGAL.md](LEGAL.md#our-own-work-only)). Library code in the retail executable is decompiled
from retail like the rest.

## Tools

Each contributor installs the tools the project runs; none of them is distributed with the
repository.

- The build needs only Python's standard library, and wibo or Wine to run the toolchain. `tools/modern_check.py`
  uses Clang.
- The toolchain is proprietary and never part of the repository ([docs/TOOLCHAIN.md](docs/TOOLCHAIN.md)).
