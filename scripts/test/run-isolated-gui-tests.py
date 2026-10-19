#!/usr/bin/env python3
"""Run native Wayland/Fcitx tests in a test-owned desktop session.

The harness owns every process it terminates. It never discovers or signals a
host compositor, D-Bus daemon, or Fcitx instance. The child receives a manifest
that the C++ native test verifies before any mutating Fcitx call.
"""

from __future__ import annotations

import argparse
import json
import os
import secrets
import signal
import socket
import stat
import subprocess
import sys
import tempfile
import time
import urllib.parse
import uuid
import re
import html
from pathlib import Path
from typing import Any


def process_start_ticks(pid: int) -> int:
    value = Path(f"/proc/{pid}/stat").read_text(encoding="utf-8")
    close = value.rfind(")")
    fields = value[close + 2 :].split()
    return int(fields[19])


def run_gdbus(environment: dict[str, str], method: str, *arguments: str) -> str | None:
    command = [
        "gdbus",
        "call",
        "--session",
        "--dest",
        "org.fcitx.Fcitx5" if method.startswith("org.fcitx") else "org.freedesktop.DBus",
        "--object-path",
        "/controller" if method.startswith("org.fcitx") else "/org/freedesktop/DBus",
        "--method",
        method,
        *arguments,
    ]
    try:
        completed = subprocess.run(
            command, env=environment, text=True, capture_output=True, timeout=3, check=False
        )
    except subprocess.TimeoutExpired:
        return None
    return completed.stdout.strip() if completed.returncode == 0 else None


def observe_host(environment: dict[str, str]) -> dict[str, Any]:
    address = environment.get("DBUS_SESSION_BUS_ADDRESS", "")
    if not address:
        return {"status": "NOT OBSERVABLE", "reason": "no host session bus address"}
    owner = run_gdbus(
        environment,
        "org.freedesktop.DBus.GetNameOwner",
        "org.fcitx.Fcitx5",
    )
    if owner is None:
        return {"status": "NOT OBSERVABLE", "reason": "host Fcitx has no service owner"}
    owner_name = owner.strip("(), '\"")
    pid = run_gdbus(
        environment,
        "org.freedesktop.DBus.GetConnectionUnixProcessID",
        owner_name,
    )
    current = run_gdbus(
        environment, "org.fcitx.Fcitx.Controller1.CurrentInputMethod"
    )
    return {
        "status": "OBSERVED",
        "busAddress": address,
        "serviceOwner": owner,
        "servicePid": pid,
        "currentInputMethod": current,
    }


def terminate_owned(process: subprocess.Popen[Any] | None, timeout: float = 5.0) -> None:
    if process is None or process.poll() is not None:
        return
    process.terminate()
    try:
        process.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait(timeout=timeout)


def terminate_owned_group(process: subprocess.Popen[Any] | None, timeout: float = 5.0) -> None:
    if process is None or process.poll() is not None:
        return
    os.killpg(process.pid, signal.SIGTERM)
    try:
        process.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        os.killpg(process.pid, signal.SIGKILL)
        process.wait(timeout=timeout)


def terminate_owned_pid(pid: int, expected_start_ticks: int, timeout: float = 5.0) -> None:
    if pid <= 1 or not Path(f"/proc/{pid}").exists():
        return
    if process_start_ticks(pid) != expected_start_ticks:
        return
    os.kill(pid, signal.SIGTERM)
    deadline = time.monotonic() + timeout
    while Path(f"/proc/{pid}").exists() and time.monotonic() < deadline:
        time.sleep(0.05)
    if Path(f"/proc/{pid}").exists():
        os.kill(pid, signal.SIGKILL)


def private_fcitx_pid(environment: dict[str, str]) -> int | None:
    value = run_gdbus(
        environment,
        "org.freedesktop.DBus.GetConnectionUnixProcessID",
        "org.fcitx.Fcitx5",
    )
    if value is None:
        return None
    match = re.search(r"uint32\s+(\d+)", value)
    return int(match.group(1)) if match else None


def wait_for(predicate, processes: list[subprocess.Popen[Any]], timeout: float, label: str) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        for process in processes:
            if process.poll() is not None:
                raise RuntimeError(f"{label}: owned process {process.pid} exited with {process.returncode}")
        if predicate():
            return
        time.sleep(0.1)
    raise RuntimeError(f"timed out waiting for {label}")


def create_bus(environment: dict[str, str], runtime: Path) -> tuple[str, int]:
    # D-Bus addresses require percent escaping even though the actual Unix
    # socket remains at the project-derived filesystem path.
    encoded_socket = urllib.parse.quote(str(runtime / "bus"), safe="/")
    address = f"unix:path={encoded_socket}"
    config = runtime / "session-bus.conf"
    config.write_text(
        f"""<!DOCTYPE busconfig PUBLIC \"-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN\"
 \"http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd\">
<busconfig>
  <type>session</type>
  <listen>{html.escape(address)}</listen>
  <auth>EXTERNAL</auth>
  <policy context=\"default\">
    <allow send_destination=\"*\"/>
    <allow receive_sender=\"*\"/>
    <allow own=\"*\"/>
    <allow eavesdrop=\"true\"/>
  </policy>
</busconfig>
""",
        encoding="utf-8",
    )
    completed = subprocess.run(
        [
            "dbus-daemon",
            f"--config-file={config}",
            "--fork",
            "--print-address=1",
            "--print-pid=1",
            "--nopidfile",
            "--nosyslog",
        ],
        env=environment,
        text=True,
        capture_output=True,
        check=True,
    )
    lines = [line.strip() for line in completed.stdout.splitlines() if line.strip()]
    if len(lines) != 2 or not lines[0].lower().startswith(address.lower()):
        raise RuntimeError(f"unexpected dbus-daemon identity output: {lines!r}")
    return lines[0], int(lines[1])


def write_fcitx_profile(config_home: Path) -> None:
    profile = config_home / "fcitx5" / "profile"
    profile.parent.mkdir(parents=True)
    profile.write_text(
        """[Groups/0]
Name=default
Default Layout=us
DefaultIM=keyboard-us

[Groups/0/Items/0]
Name=keyboard-us

[Groups/0/Items/1]
Name=pinyin

[GroupOrder]
0=default
""",
        encoding="utf-8",
    )


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--owned-base", required=True, type=Path)
    parser.add_argument("--timeout", type=int, default=300)
    parser.add_argument("--require-fcitx-metrics", action="store_true")
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    if args.command and args.command[0] == "--":
        args.command = args.command[1:]
    if not args.command:
        parser.error("a child command is required after --")
    return args


def main() -> int:
    args = parse_args()
    host_environment = dict(os.environ)
    host_before = observe_host(host_environment)

    base = args.owned_base.resolve()
    base.mkdir(parents=True, exist_ok=True)
    if base.is_symlink():
        raise RuntimeError("owned base must not be a symlink")
    run_id = f"{time.strftime('%Y%m%d-%H%M%S')}-{uuid.uuid4().hex[:10]}"
    evidence_root = base / run_id
    evidence_root.mkdir(mode=0o700)
    root = Path(tempfile.mkdtemp(prefix=f"lm-gui-{os.getuid()}-", dir="/tmp"))
    root.chmod(0o700)
    runtime = root / "runtime"
    config = root / "config"
    data = root / "data"
    cache = root / "cache"
    home = root / "home"
    profile = root / "libreoffice-profile"
    evidence = evidence_root / "evidence"
    for path in (runtime, config, data, cache, home, profile, evidence):
        path.mkdir(mode=0o700)
    write_fcitx_profile(config)

    environment = dict(host_environment)
    environment.update(
        {
            "XDG_RUNTIME_DIR": str(runtime),
            "XDG_CONFIG_HOME": str(config),
            "XDG_DATA_HOME": str(data),
            "XDG_CACHE_HOME": str(cache),
            "HOME": str(home),
            "QT_QPA_PLATFORM": "wayland",
            "QT_QUICK_BACKEND": "software",
            "QT_QUICK_CONTROLS_STYLE": "Basic",
            "QT_IM_MODULE": "fcitx",
            "XMODIFIERS": "@im=fcitx",
            "LM_KWIN_FOCUS_TEST": "1",
            "LM_LO_PROFILE": str(profile),
            "LM_TEST_EVIDENCE": str(evidence),
            "LM_TABLE_EVIDENCE": str(root / "table-evidence"),
        }
    )
    # Never let a private daemon fall back to the host X11 display.
    environment.pop("DISPLAY", None)
    environment.pop("XAUTHORITY", None)
    # Input trace can contain preedit/commit text and remains explicit opt-in.
    if host_environment.get("LM_INPUT_TRACE") != "1":
        environment.pop("LM_INPUT_TRACE", None)

    bus_pid = -1
    bus_start_ticks = 0
    compositor: subprocess.Popen[Any] | None = None
    fcitx: subprocess.Popen[Any] | None = None
    fcitx_pid = -1
    child: subprocess.Popen[Any] | None = None
    result = 125
    failure = ""
    socket_name = f"lm-gui-{run_id[-10:]}"
    wayland_socket = runtime / socket_name
    previous_signal_handlers: dict[int, Any] = {}

    def request_cleanup(signum: int, _frame: Any) -> None:
        raise InterruptedError(f"received signal {signal.Signals(signum).name}")

    for signum in (signal.SIGINT, signal.SIGTERM):
        previous_signal_handlers[signum] = signal.getsignal(signum)
        signal.signal(signum, request_cleanup)
    try:
        address, bus_pid = create_bus(environment, runtime)
        bus_start_ticks = process_start_ticks(bus_pid)
        environment["DBUS_SESSION_BUS_ADDRESS"] = address
        environment["WAYLAND_DISPLAY"] = socket_name

        fcitx_log = (evidence_root / "fcitx.log").open("wb")
        fcitx = subprocess.Popen(
            ["fcitx5", "-D"],
            env=environment,
            stdout=fcitx_log,
            stderr=subprocess.STDOUT,
        )
        wait_for(
            lambda: run_gdbus(
                environment, "org.fcitx.Fcitx.Controller1.CurrentInputMethod"
            )
            is not None,
            [fcitx],
            15,
            "explicit private Fcitx D-Bus service",
        )
        fcitx_pid = private_fcitx_pid(environment) or -1
        if fcitx_pid != fcitx.pid:
            raise RuntimeError("private Fcitx service owner is not the spawned daemon")

        kwin_log = (evidence_root / "kwin.log").open("wb")
        compositor = subprocess.Popen(
            [
                "kwin_wayland",
                "--virtual",
                "--socket",
                socket_name,
                "--width",
                "1280",
                "--height",
                "900",
                "--no-lockscreen",
                "--no-global-shortcuts",
                "--no-kactivities",
            ],
            env=environment,
            stdout=kwin_log,
            stderr=subprocess.STDOUT,
        )
        wait_for(lambda: wayland_socket.exists() and stat.S_ISSOCK(wayland_socket.stat().st_mode),
                 [compositor], 15, "private Wayland socket")

        if private_fcitx_pid(environment) != fcitx_pid:
            raise RuntimeError("private Fcitx owner changed after compositor startup")

        token = secrets.token_hex(32)
        manifest = {
            "schema": 1,
            "runId": run_id,
            "token": token,
            "uid": os.getuid(),
            "ownedRoot": str(root),
            "DBUS_SESSION_BUS_ADDRESS": address,
            "busSocket": str(runtime / "bus"),
            "XDG_RUNTIME_DIR": str(runtime),
            "XDG_CONFIG_HOME": str(config),
            "XDG_DATA_HOME": str(data),
            "XDG_CACHE_HOME": str(cache),
            "HOME": str(home),
            "WAYLAND_DISPLAY": socket_name,
            "waylandSocket": str(wayland_socket),
            "LM_LO_PROFILE": str(profile),
            "busPid": bus_pid,
            "busStartTicks": bus_start_ticks,
            "compositorPid": compositor.pid,
            "compositorStartTicks": process_start_ticks(compositor.pid),
            "fcitxPid": fcitx_pid,
            "fcitxStartTicks": process_start_ticks(fcitx_pid),
            "startedAt": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "command": args.command,
            "hostBefore": host_before,
        }
        manifest_path = root / "isolation-manifest.json"
        manifest_path.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n",
                                 encoding="utf-8")
        manifest_path.chmod(0o600)
        (evidence_root / "isolation-manifest.json").write_text(
            json.dumps(manifest, indent=2, ensure_ascii=False) + "\n",
            encoding="utf-8",
        )
        environment["LM_GUI_TEST_ISOLATION_MANIFEST"] = str(manifest_path)
        environment["LM_GUI_TEST_ISOLATION_TOKEN"] = token

        child_log = (evidence_root / "child.log").open("wb")
        child = subprocess.Popen(
            args.command,
            env=environment,
            stdout=child_log,
            stderr=subprocess.STDOUT,
            start_new_session=True,
        )
        try:
            result = child.wait(timeout=args.timeout)
        except subprocess.TimeoutExpired:
            failure = f"child timed out after {args.timeout}s"
            terminate_owned_group(child)
            result = 124
        if result != 0 and not failure:
            failure = f"child exited with {result}"
        if result == 0 and args.require_fcitx_metrics:
            metrics_path = evidence / "metrics.json"
            try:
                metrics = json.loads(metrics_path.read_text(encoding="utf-8"))
            except (OSError, json.JSONDecodeError) as error:
                failure = f"native Fcitx metrics missing or invalid: {error}"
                result = 126
            else:
                required = {
                    "fcitxIsolationVerified": True,
                    "fcitxRealCommitVerified": True,
                    "fcitxOriginalStateRestored": True,
                }
                missing = [key for key, value in required.items() if metrics.get(key) != value]
                if missing:
                    failure = f"native Fcitx case did not complete: {', '.join(missing)}"
                    result = 126
    except Exception as error:  # preserve exact local evidence, then fail closed
        failure = f"{type(error).__name__}: {error}"
        result = 125
    finally:
        terminate_owned_group(child)
        terminate_owned(fcitx)
        terminate_owned(compositor)
        if bus_pid > 1:
            try:
                terminate_owned_pid(bus_pid, bus_start_ticks)
            except (OSError, ValueError):
                pass

        host_after = observe_host(host_environment)
        host_unchanged = host_before == host_after
        if (args.require_fcitx_metrics and not host_unchanged
                and host_before.get("status") == "OBSERVED"
                and host_after.get("status") == "OBSERVED"):
            if not failure:
                failure = "observable host Fcitx identity/state changed during isolated run"
            result = 127
        root_removed = False
        if (root.parent == Path("/tmp") and root.name.startswith(f"lm-gui-{os.getuid()}-")
                and root.exists() and root.stat().st_uid == os.getuid()):
            import shutil

            shutil.rmtree(root)
            root_removed = not root.exists()
        summary = {
            "runId": run_id,
            "status": "PASS" if result == 0 else "FAIL",
            "exitCode": result,
            "failure": failure,
            "ownedRoot": str(root),
            "evidenceRoot": str(evidence_root),
            "ownedRootRemoved": root_removed,
            "ownedProcesses": {
                "dbus": bus_pid,
                "compositor": compositor.pid if compositor else None,
                "fcitx": fcitx_pid if fcitx_pid > 1 else None,
                "child": child.pid if child else None,
            },
            "hostBefore": host_before,
            "hostAfter": host_after,
            "hostObservationUnchanged": host_unchanged,
            "broadProcessCleanupUsed": False,
        }
        (evidence_root / "result.json").write_text(
            json.dumps(summary, indent=2, ensure_ascii=False) + "\n",
            encoding="utf-8",
        )
        print(json.dumps(summary, indent=2, ensure_ascii=False), flush=True)
        for signum, previous in previous_signal_handlers.items():
            signal.signal(signum, previous)
    return result


if __name__ == "__main__":
    raise SystemExit(main())
