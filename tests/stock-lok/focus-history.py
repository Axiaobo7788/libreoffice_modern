"""Observe table navigation independently from paste dispatch using only stock LOK."""
from pathlib import Path
import sys
import reproduce

if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit("usage: focus-history.py PROGRAM_DIR PROBE_BINARY NEW_OUTPUT_DIR")
    program, binary, root = (Path(x).resolve() for x in sys.argv[1:])
    root.mkdir(mode=0o700)
    passed = [reproduce.run(program, binary, root / mode, mode)
              for mode in reproduce.KEY_CASES]
    sys.exit(0 if all(passed) else 1)
