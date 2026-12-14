"""Run the isolated Linux SVP runLoop control without loading any document."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

BUILD = "861effc5289d539f15c4c18d1ba8579ffd78728b"
MERGED = "c26bba443113346b1116cae5db5eebe6552e29799f74bd5f8866b2e3cacfa5d7"


def digest(path):
    with path.open("rb") as data:
        return hashlib.file_digest(data, "sha256").hexdigest()


def check(program, binary, output):
    if digest(program / "libmergedlo.so") != MERGED or (
        f"buildid={BUILD}" not in (program / "versionrc").read_text().splitlines()
    ):
        raise ValueError("requires the pinned stock TDF 26.8.3.1 Linux x86-64 build")
    output.mkdir(mode=0o700)
    report = {"build": BUILD, "core": MERGED, "probe": digest(binary)}
    for role in ("main", "worker"):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            (root / "profile").mkdir(mode=0o700)
            env = dict(PROGRAM=str(program), PROFILE=(root / "profile").as_uri(),
                       BUILD=BUILD, THREAD=role, CLOSURE="owned", PATH="/usr/bin:/bin",
                       LANG="C.UTF-8", SAL_USE_VCLPLUGIN="svp", SAL_LOK_OPTIONS="unipoll",
                       SAL_DISABLE_OPENCL="1", VCL_HIDE_WINDOWS="1", OOO_DISABLE_RECOVERY="1",
                       URE_BOOTSTRAP=(program / "fundamentalrc").as_uri(),
                       DBUS_SESSION_BUS_ADDRESS="disabled:")
            for key in ("HOME", "TMPDIR", "XDG_RUNTIME_DIR", "XDG_CONFIG_HOME",
                        "XDG_CACHE_HOME", "XDG_DATA_HOME"):
                (root / key).mkdir(mode=0o700)
                env[key] = str(root / key)
            log = output / (role + ".out")
            with log.open("xb") as trace, (output / (role + ".err")).open("xb") as err:
                try:
                    status = subprocess.run([binary], cwd=root, env=env, stdout=trace,
                                            stderr=err, timeout=20).returncode
                except subprocess.TimeoutExpired:
                    status = "TIMEOUT"
            lines = log.read_text().splitlines()
            report[role] = {"exit": status, "trace": digest(log)}
            print(role, status, lines[-1:] or ["no output"], flush=True)
    with (output / "result.json").open("x") as target:
        json.dump(report, target, indent=2)
    return int(any(report[role]["exit"] != 0 for role in ("main", "worker")))


if __name__ == "__main__":
    if len(sys.argv) != 4:
        raise SystemExit("usage: check-unipoll.py PROGRAM PROBE NEW_OUTPUT_DIR")
    sys.exit(check(*(Path(arg).resolve() for arg in sys.argv[1:])))
