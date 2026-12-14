"""One disposable session per private launcher. Never accept a document path."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from reproduce import generate, inspect, sha


def reopen(plain, program, out, name):
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp).resolve()
        env = dict(PATH="/usr/bin:/bin", LANG="C.UTF-8", SAL_USE_VCLPLUGIN="svp",
                   SAL_LOK_OPTIONS="compact_fonts", SAL_DISABLE_OPENCL="1",
                   VCL_HIDE_WINDOWS="1", OOO_DISABLE_RECOVERY="1",
                   URE_BOOTSTRAP=(program / "fundamentalrc").as_uri(),
                   DBUS_SESSION_BUS_ADDRESS="disabled:")
        for key in ("HOME", "TMPDIR", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME", "XDG_RUNTIME_DIR"):
            (root / key).mkdir(mode=0o700)
            env[key] = str(root / key)
        path = root / "input.odt"
        shutil.copyfile(out / (name + ".odt"), path)
        target = out / (name + "-reload.odt")
        args = [plain, program, (root / "profile").as_uri(), path.as_uri(), target.as_uri(), "reload"]
        with (out / (name + ".tsv")).open("xb") as log:
            subprocess.run(args, env=env, cwd=root, stdout=log, check=True, timeout=35)
        return inspect(target)


def run(runtime, probe, worker, plain, case):
    operation, action, order = case.split("-")
    value = {"key": "z", "text": "Z", "paste": "paste"}[action]
    history = (operation, order) == ("history", "menu")
    rapid = operation == "rapid" and action == "paste" and order in ("accept", "reject")
    if not history and not rapid and (operation not in ("copy", "save") or order not in ("normal", "nested")):
        raise ValueError("unknown scenario")
    manifest = Path(os.environ["LM_GUI_TEST_ISOLATION_MANIFEST"]).resolve(strict=True)
    proof = json.loads(manifest.read_bytes())
    if (proof["mode"] != "offscreen" or not proof["token"] or
            proof["token"] != os.environ["LM_GUI_TEST_ISOLATION_TOKEN"] or
            proof["DBUS_SESSION_BUS_ADDRESS"] != os.environ["DBUS_SESSION_BUS_ADDRESS"] or
            Path(os.environ["TMPDIR"]).resolve(strict=True) != manifest.parent / "tmp" or
            os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY")):
        raise RuntimeError("requires the owned offscreen launcher")
    out = Path(os.environ["LM_TEST_EVIDENCE"]).resolve(strict=True)
    program = runtime / "program"
    core = sha(program / "libmergedlo.so")
    if core != "c26bba443113346b1116cae5db5eebe6552e29799f74bd5f8866b2e3cacfa5d7":
        raise ValueError("requires pinned stock 26.8.3.1")
    seed = out / "input.odt"
    generate(seed)
    report = dict(scenario=case, input=sha(seed), core=core, manifest=sha(runtime / "manifest.json"),
                  probe=sha(probe), worker=sha(worker), plain=sha(plain))
    env = dict(os.environ, LM_RUNTIME_REQUIRE_MANIFEST="1", LM_LO_RUNTIME=str(runtime), LM_SAVE_PROBE=case)
    with tempfile.TemporaryDirectory(dir=os.environ["TMPDIR"]) as tmp:
        root = Path(tmp).resolve()
        for source, name in ((probe, "probe"), (worker, "lm-lok-worker"), (plain, "plain")):
            shutil.copyfile(source, root / name)
            (root / name).chmod(0o700)
        result = subprocess.run([root / "probe"], cwd=root, env=env, timeout=115)
        report["exit"] = result.returncode
        if result.returncode not in (0, 1):
            raise RuntimeError(f"incomplete experiment, exit {result.returncode}")
        valid = result.returncode == 0 and sha(out / "original.odt") == report["input"] == sha(seed)
        for name in (("first", "later", "undo", "redo") if history else ("first", "later")):
            path = out / (name + ".odt")
            if not path.exists():
                valid &= name == "first" and order == "nested"
                continue
            saved = inspect(path)
            fresh = reopen(root / "plain", program, out, name)
            report[name] = dict(saved=saved, reopened=fresh)
            expected = [value, "", "", ""]
            if history:
                expected = ["A1 中文", value if name in ("later", "redo") else "", "", ""]
            if rapid:
                expected = ["A1 中文", "B1 value" if order == "accept" else "", "", ""]
            valid &= saved["cells"] == fresh["cells"] == expected
    report["valid"] = bool(valid)
    with (out / "result.json").open("x") as stream:
        json.dump(report, stream, indent=2)
    return valid


if __name__ == "__main__":
    if len(sys.argv) != 6:
        raise SystemExit("usage: check-session-save.py RUNTIME PROBE WORKER PLAIN SCENARIO")
    paths = [Path(p).resolve(strict=True) for p in sys.argv[1:5]]
    sys.exit(int(not run(*paths, sys.argv[5])))
