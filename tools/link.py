# SPDX-License-Identifier: CC0-1.0
"""Run the linker and show what it says.

    python3 tools/link.py COMMAND...

ps2ld prints its errors only to a terminal: with its output in a pipe or a file, a failed link would say
nothing. So it gets a terminal of its own, whose output is passed on. Its exit status is this script's.
"""

import os
import pty
import subprocess
import sys


def main(command):
    ours, theirs = pty.openpty()
    linker = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=theirs, stderr=theirs)
    os.close(theirs)
    try:
        while said := os.read(ours, 65536):
            sys.stderr.buffer.write(said.replace(b"\r\n", b"\n"))
    except OSError:     # the linker is gone, and its terminal with it
        pass
    return linker.wait()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
