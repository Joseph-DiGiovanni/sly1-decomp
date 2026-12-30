# SPDX-License-Identifier: CC0-1.0
"""Run SN Systems' linker, ps2ld, and show what it says.

    python3 tools/link.py OPTIONS...

ps2ld prints its errors only to a terminal: into a pipe or a file a failed link would say nothing. So it
gets a terminal of its own here, whose output is passed on. Its exit status is this script's.
"""

import os
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import toolchain  # noqa: E402

BANNER = "ps2ld "


def run(options, cwd=None):
    """(exit status, what the linker printed, but for the line that names it)."""
    command = toolchain.linker()
    if command is None:
        return 1, "no ps2ld, or nothing to run it (docs/TOOLCHAIN.md)\n"
    try:
        import pty
    except ImportError:     # Windows
        proc = subprocess.run(command + options, cwd=cwd, capture_output=True, text=True, errors="replace")
        return proc.returncode, proc.stdout + proc.stderr
    ours, theirs = pty.openpty()
    proc = subprocess.Popen(command + options, cwd=cwd, stdin=subprocess.DEVNULL, stdout=theirs, stderr=theirs)
    os.close(theirs)
    output = b""
    while True:
        try:
            part = os.read(ours, 65536)
        except OSError:     # the linker is gone, and its terminal with it
            break
        if not part:
            break
        output += part
    os.close(ours)
    lines = output.decode(errors="replace").replace("\r", "").splitlines()
    return proc.wait(), "".join(line + "\n" for line in lines if line.strip() and not line.startswith(BANNER))


def main(argv=None):
    status, output = run(sys.argv[1:] if argv is None else argv)
    sys.stderr.write(output)
    return status


if __name__ == "__main__":
    sys.exit(main())
