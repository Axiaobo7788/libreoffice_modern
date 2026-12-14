"""Run the isolated Linux SVP runLoop control without loading any document."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

BUILD = "861effc5289d539f15c4c18d1ba8579ffd78728b"
MERGED = "c26bba443113346b1116cae5db5eebe6552e29799f74bd5f8866b2e3cacfa5d7"
CONTROL_BUILD = "8ca8d55c161d602844f5428fa4b58097424e324e"
CONTROL_MERGED = "fed25ca90169c3fa816ddbadddbecfb64c7603fca82dc7c2484b528d70a17102"


def digest(path):
    with path.open("rb") as data:
        return hashlib.file_digest(data, "sha256").hexdigest()


def polled_on_caller(lines, role, build):
    if len(lines) != 5 or lines[2] != "enter" or not lines[1].startswith("version="):
        return False
    start = re.fullmatch(r"pid=(\d+) caller=(\d+) context=owned", lines[0])
    if not start or (start[1] == start[2]) != (role == "main"):
        return False
    try:
        version = json.loads(lines[1].removeprefix("version="))
    except json.JSONDecodeError:
        return False
    return (isinstance(version, dict) and version.get("BuildId") == build
            and lines[3] == "poll=" + start[2]
            and bool(re.fullmatch(r"returned polls=[1-9]\d* wakes=\d+", lines[4])))


def check(program, binary, output, control_25=False):
    build, core = (CONTROL_BUILD, CONTROL_MERGED) if control_25 else (BUILD, MERGED)
    if digest(program / "libmergedlo.so") != core or (
        f"buildid={build}" not in (program / "versionrc").read_text().splitlines()
    ):
        raise ValueError(f"requires the pinned TDF Linux x86-64 build {build}")
    output.mkdir(mode=0o700)
    report = {"build": build, "core": core, "probe": digest(binary)}
    for role in ("main", "worker"):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            (root / "profile").mkdir(mode=0o700)
            env = dict(PROGRAM=str(program), PROFILE=(root / "profile").as_uri(),
                       BUILD=build, THREAD=role, CLOSURE="owned", PATH="/usr/bin:/bin",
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
            report[role] = {"exit": status, "trace": digest(log),
                            "polledOnCaller": polled_on_caller(lines, role, build)}
            print(role, status, lines[-1:] or ["no output"], flush=True)
    with (output / "result.json").open("x") as target:
        json.dump(report, target, indent=2)
    return int(any(report[role]["exit"] != 0 or not report[role]["polledOnCaller"]
                   for role in ("main", "worker")))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--control-25", action="store_true", help="require TDF 25.8.3.2 and its matching probe")
    parser.add_argument("program", type=Path)
    parser.add_argument("probe", type=Path)
    parser.add_argument("new_output_dir", type=Path)
    args = parser.parse_args()
    sys.exit(check(args.program.resolve(), args.probe.resolve(), args.new_output_dir.resolve(), args.control_25))
