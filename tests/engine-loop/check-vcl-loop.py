"""Paired Linux SVP checks, built with the same locally pinned Core toolchain."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
VCL = "libvcllo.so"


def digest(file):
    with file.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def pair(inputs):
    variants = {}
    for variant in ("stock", "candidate"):
        program = inputs / "pair" / variant / "program"
        files = {}
        for file in program.iterdir():
            if file.is_symlink() or not file.is_file():
                raise ValueError(f"expected regular library or registry: {file.name}")
            files[file.name] = digest(file)
        if not {VCL, "libgcc3_uno.so", "services.rdb"} <= files.keys():
            raise ValueError("missing VCL or UNO support")
        variants[variant] = files
    a, b = variants.values()
    if a.keys() != b.keys() or {k for k in a if a[k] != b[k]} != {VCL}:
        raise ValueError("only libvcllo.so may differ")
    return variants


def exercise(inputs, variant, mode):
    program = inputs / "pair" / variant / "program"
    api = inputs / "api"
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        env = dict(PATH="/usr/bin:/bin", LANG="C.UTF-8", LD_LIBRARY_PATH=str(program),
                   SAL_USE_VCLPLUGIN="svp", VCL_HIDE_WINDOWS="1", SAL_DISABLE_OPENCL="1",
                   DBUS_SESSION_BUS_ADDRESS="disabled:", LOOP_CASE=mode,
                   URE_INTERNAL_LIB_DIR=program.as_uri(), LO_LIB_DIR=program.as_uri())
        for key in ("HOME", "TMPDIR", "XDG_RUNTIME_DIR", "XDG_CONFIG_HOME",
                    "XDG_CACHE_HOME", "XDG_DATA_HOME"):
            (root / key).mkdir(mode=0o700)
            env[key] = str(root / key)
        ini = root / "unorc"
        ini.write_text("[Bootstrap]\nUserInstallation=" + (root / "profile").as_uri()
                       + "\nUNO_TYPES=" + (api / "udkapi.rdb").as_uri() + " "
                       + (api / "offapi.rdb").as_uri() + "\nUNO_SERVICES="
                       + (program / "services.rdb").as_uri() + " "
                       + (api / "configmgr.component").as_uri() + "\n")
        env["URE_BOOTSTRAP"] = ini.as_uri()
        result = subprocess.run([inputs / "probe-final"], cwd=root, env=env,
                                stdout=subprocess.PIPE, text=True, timeout=18)
    lines = result.stdout.splitlines()
    print(variant, mode, result.returncode, lines, flush=True)
    if result.returncode:
        raise RuntimeError("probe failed before comparison")
    expected = ["initialized", "return=0 main=0 nested=0 polls=0"]
    if variant == "candidate" and mode in ("kit", "worker"):
        expected = ["initialized", "nested entry suppressed", "caller poll",
                    "return=23 main=1 nested=1 polls=1"]
    return lines == expected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("inputs", type=Path)
    args = parser.parse_args()
    smoke = runpy.run_path(str(ROOT / "scripts/agent/run-core-smoke.py"))
    smoke["require_owned_gui_isolation"](parser)
    inputs = args.inputs.resolve()
    artifacts = pair(inputs)
    extras = ("probe-final", "api/udkapi.rdb", "api/offapi.rdb", "api/configmgr.component")
    print(json.dumps(dict(programs=artifacts, inputs={f: digest(inputs / f) for f in extras}),
                     sort_keys=True), flush=True)
    results = [exercise(inputs, variant, mode) for variant in artifacts
               for mode in ("kit", "worker", "inactive", "no-poll", "null")]
    return int(not all(results))


if __name__ == "__main__":
    sys.exit(main())
