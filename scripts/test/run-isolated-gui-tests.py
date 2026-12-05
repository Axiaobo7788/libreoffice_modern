#!/usr/bin/env python3
"""Run Qt GUI tests without treating the host desktop as a fixture.

``--offscreen`` owns a private session bus, XDG/HOME tree and LibreOffice
profile, but starts neither a compositor nor Fcitx. The default
``--gui-only`` mode additionally owns a KWin virtual compositor. Only explicit
``--with-fcitx`` starts a test-owned Fcitx for the single native input-method
suite.

Only native mode performs read-only host observations, comparing persistent
state before and after a run. Equality does not prove absence of transient
user-visible input interference; that claim remains a Human observation.
"""

from __future__ import annotations

import argparse
import hashlib
import html
import json
import os
import re
import secrets
import signal
import stat
import subprocess
import sys
import tempfile
import time
import urllib.parse
import uuid
from pathlib import Path
from typing import Any, Callable, Sequence


ALLOWED_EXACT_ENVIRONMENT = {
    "ASAN_OPTIONS", "CI", "FONTCONFIG_FILE", "FONTCONFIG_PATH", "LANG",
    "LANGUAGE", "LD_LIBRARY_PATH", "LIBGL_DRIVERS_PATH",
    "LIBVA_DRIVERS_PATH", "LLVM_PROFILE_FILE", "LM_BUILD_DIR",
    "LM_DESIGN_EVIDENCE", "LM_EPUB_EVIDENCE", "LM_EXPECTED_DPR",
    "LM_EXPORT_EVIDENCE", "LM_FORMATTING_EVIDENCE", "LM_IMAGE_EVIDENCE",
    "LM_LO_DICTIONARY_EXTENSION", "LM_LO_RUNTIME",
    "LM_NATIVE_FCITX_CASE", "LM_RUNTIME_REQUIRE_MANIFEST",
    "LM_RENDER_EVIDENCE", "LM_TABLE_EVIDENCE",
    "LM_TEST_DICTIONARY_EXTENSION",
    "LM_TEST_DOCUMENT", "LSAN_OPTIONS", "PATH", "QML2_IMPORT_PATH",
    "QML_IMPORT_PATH", "QT_DEVICE_PIXEL_RATIO", "QT_FONT_DPI",
    "QT_LOGGING_RULES", "QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH",
    "QT_SCALE_FACTOR", "QT_SCREEN_SCALE_FACTORS", "TSAN_OPTIONS",
    "UBSAN_OPTIONS", "VK_DRIVER_FILES", "VK_ICD_FILENAMES",
    "XDG_CONFIG_DIRS", "XDG_DATA_DIRS", "__GLX_VENDOR_LIBRARY_NAME",
}
ALLOWED_PREFIXES = ("LC_",)
SUITE_NAME_PATTERN = re.compile(r"^[A-Za-z0-9._-]+$")
MAX_SUITE_NAME_LENGTH = 128


def validate_suite_name(name: str) -> str:
    """Validate an optional suite folder name against traversal, hidden, or overlong paths."""
    if (
        not name
        or len(name) > MAX_SUITE_NAME_LENGTH
        or not SUITE_NAME_PATTERN.fullmatch(name)
        or name in {".", ".."}
        or ".." in name
        or name.startswith(".")
    ):
        raise ValueError(
            f"invalid --suite-name {name!r}: must match ^[A-Za-z0-9._-]+$ "
            f"with length <= {MAX_SUITE_NAME_LENGTH} and no leading dots or '..' traversal"
        )
    return name


FORBIDDEN_SESSION_KEYS = {
    "DBUS_SESSION_BUS_ADDRESS", "DESKTOP_SESSION", "DISPLAY",
    "FCITX5_DBUS_ADDRESS", "GTK_IM_MODULE", "IBUS_ADDRESS",
    "KDE_FULL_SESSION", "KDE_SESSION_VERSION", "QT_IM_MODULE",
    "SDL_IM_MODULE", "SESSION_MANAGER", "WAYLAND_DISPLAY", "XAUTHORITY",
    "XDG_CACHE_HOME", "XDG_CONFIG_HOME", "XDG_CURRENT_DESKTOP",
    "XDG_DATA_HOME", "XDG_RUNTIME_DIR", "XDG_SESSION_DESKTOP",
    "XDG_SESSION_TYPE", "XMODIFIERS",
}
ACTIVE_HOST_GUI_KEYS = {
    "DBUS_SESSION_BUS_ADDRESS", "DESKTOP_SESSION", "DISPLAY",
    "KDE_FULL_SESSION", "SESSION_MANAGER", "WAYLAND_DISPLAY",
    "XDG_CURRENT_DESKTOP", "XDG_SESSION_DESKTOP", "XDG_SESSION_TYPE",
}
HOST_GUI_AUTHORIZATION_ENV = "LM_GUI_TEST_HUMAN_AUTHORIZED"
HOST_GUI_AUTHORIZATION_SCOPE_ENV = "LM_GUI_TEST_HUMAN_AUTH_SCOPE"
PRIVATE_GUI_AUTONOMY_SCOPE = "private-gui-autonomy"
SINGLE_RUN_SCOPE = "single-run"
FCITX_ENABLED_ADDONS = (
    "dbus", "dbusfrontend", "keyboard", "pinyin", "punctuation",
)


def process_start_ticks(pid: int) -> int:
    value = Path(f"/proc/{pid}/stat").read_text(encoding="utf-8")
    close = value.rfind(")")
    return int(value[close + 2 :].split()[19])


def process_executable(pid: int) -> str:
    try:
        return Path(os.readlink(f"/proc/{pid}/exe")).name
    except (OSError, PermissionError):
        # KWin can ask the user service manager to move it into a transient
        # scope, after which Yama may deny /proc/<pid>/exe to its launcher.
        return Path(f"/proc/{pid}/comm").read_text(encoding="utf-8").strip()


def owned_command(
    command: Sequence[str], *, no_new_privileges: bool = False
) -> list[str]:
    """Request a parent-death signal for a direct child."""
    restrictions = ["--no-new-privs"] if no_new_privileges else []
    return ["setpriv", *restrictions, "--pdeathsig", "SIGKILL", *command]


def compositor_command(socket_name: str) -> list[str]:
    # Some KWin packages grant CAP_SYS_NICE on exec, which clears the
    # parent-death signal. The private virtual compositor needs no file caps.
    return owned_command([
        "kwin_wayland", "--virtual", "--socket", socket_name,
        "--width", "1280", "--height", "900", "--no-lockscreen",
        "--no-global-shortcuts", "--no-kactivities",
    ], no_new_privileges=True)


def wait_for_owned_exec(
    process: subprocess.Popen[Any], timeout: float = 2.0, *,
    expected_executable: str | None = None,
) -> str:
    """Wait for a direct child to finish exec before recording its identity."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise RuntimeError(
                f"owned process exited before exec with {process.returncode}"
            )
        executable = process_executable(process.pid)
        if expected_executable is not None:
            if executable == expected_executable:
                return executable
        elif executable != "setpriv":
            return executable
        time.sleep(0.01)
    raise RuntimeError(
        f"timed out waiting for owned {expected_executable or 'process'} exec"
    )


def direct_children_alive(
    **owned: subprocess.Popen[Any] | None,
) -> dict[str, bool]:
    # A failed identity comparison prevents signaling. It cannot prove that
    # a child is dead or make it safe to remove the child's private directory.
    return {
        name: process is not None and process.poll() is None
        for name, process in owned.items()
    }


def process_environment(pid: int) -> dict[str, str]:
    result: dict[str, str] = {}
    for item in Path(f"/proc/{pid}/environ").read_bytes().split(b"\0"):
        if b"=" not in item:
            continue
        key, value = item.split(b"=", 1)
        result[key.decode(errors="replace")] = value.decode(errors="replace")
    return result


def process_identity_matches(
    pid: int, expected_start_ticks: int, expected_executable: str,
    required_environment: tuple[str, str] | None = None,
    required_command_token: str | None = None,
) -> bool:
    try:
        if pid <= 1 or process_start_ticks(pid) != expected_start_ticks:
            return False
        if process_executable(pid) != expected_executable:
            return False
        status = Path(f"/proc/{pid}/status").read_text(encoding="utf-8")
        uid_line = next(line for line in status.splitlines() if line.startswith("Uid:"))
        if int(uid_line.split()[1]) != os.getuid():
            return False
        if required_environment:
            key, value = required_environment
            if process_environment(pid).get(key) != value:
                return False
        if required_command_token:
            arguments = Path(f"/proc/{pid}/cmdline").read_bytes().split(b"\0")
            if required_command_token.encode() not in arguments:
                return False
        return True
    except (FileNotFoundError, PermissionError, ProcessLookupError, ValueError):
        return False


def parse_uint32(value: str | None) -> int | None:
    match = re.search(r"uint32\s+(\d+)", value or "")
    return int(match.group(1)) if match else None


def run_gdbus(environment: dict[str, str], method: str, *arguments: str) -> str | None:
    command = [
        "gdbus", "call", "--session", "--dest",
        "org.fcitx.Fcitx5" if method.startswith("org.fcitx") else "org.freedesktop.DBus",
        "--object-path",
        "/controller" if method.startswith("org.fcitx") else "/org/freedesktop/DBus",
        "--method", method, *arguments,
    ]
    try:
        completed = subprocess.run(
            command, env=environment, text=True, capture_output=True,
            timeout=3, check=False,
        )
    except (OSError, subprocess.TimeoutExpired):
        return None
    return completed.stdout.strip() if completed.returncode == 0 else None


def observe_host(environment: dict[str, str]) -> dict[str, Any]:
    """Read a bounded persistent fingerprint without changing host Fcitx."""
    address = environment.get("DBUS_SESSION_BUS_ADDRESS", "")
    if not address:
        return {"status": "NOT OBSERVABLE", "reason": "no host session bus address"}
    owner = run_gdbus(environment, "org.freedesktop.DBus.GetNameOwner", "org.fcitx.Fcitx5")
    if owner is None:
        return {"status": "NOT OBSERVABLE", "reason": "host Fcitx has no service owner"}
    owner_name = owner.strip("(), '\"")
    pid = parse_uint32(run_gdbus(
        environment, "org.freedesktop.DBus.GetConnectionUnixProcessID", owner_name
    ))
    current = run_gdbus(environment, "org.fcitx.Fcitx.Controller1.CurrentInputMethod")
    start_ticks = None
    if pid:
        try:
            start_ticks = process_start_ticks(pid)
        except (OSError, ValueError):
            pass
    return {
        "status": "OBSERVED",
        "busAddressSha256": hashlib.sha256(address.encode()).hexdigest(),
        "serviceOwner": owner,
        "servicePid": pid,
        "serviceStartTicks": start_ticks,
        "currentInputMethod": current,
    }


def build_clean_environment(
    host: dict[str, str], root: Path, runtime: Path, config: Path, data: Path,
    cache: Path, home: Path, profile: Path, evidence: Path, mode: str,
) -> dict[str, str]:
    """Create an allowlisted child environment without mutating os.environ."""
    environment = {
        key: value for key, value in host.items()
        if key in ALLOWED_EXACT_ENVIRONMENT
        or any(key.startswith(prefix) for prefix in ALLOWED_PREFIXES)
    }
    environment.update({
        "HOME": str(home),
        "TMPDIR": str(root / "tmp"),
        "XDG_RUNTIME_DIR": str(runtime),
        "XDG_CONFIG_HOME": str(config),
        "XDG_DATA_HOME": str(data),
        "XDG_CACHE_HOME": str(cache),
        "QT_QPA_PLATFORM": "offscreen" if mode == "offscreen" else "wayland",
        "QT_QUICK_BACKEND": "software",
        "QT_QUICK_CONTROLS_STYLE": "Basic",
        "LM_LO_PROFILE": str(profile),
        "LM_TEST_EVIDENCE": str(evidence),
    })
    if not environment.get("LM_DESIGN_EVIDENCE"):
        environment["LM_DESIGN_EVIDENCE"] = str(evidence / "design")
    if not environment.get("LM_RENDER_EVIDENCE"):
        environment["LM_RENDER_EVIDENCE"] = str(evidence / "render")
    if not environment.get("LM_TABLE_EVIDENCE"):
        environment["LM_TABLE_EVIDENCE"] = str(evidence / "table")
    if mode != "offscreen":
        environment["LM_KWIN_FOCUS_TEST"] = "1"
    if mode == "with-fcitx":
        environment["QT_IM_MODULE"] = "fcitx"
    if host.get("LM_INPUT_TRACE") == "1":
        environment["LM_INPUT_TRACE"] = "1"
    return environment


def active_host_gui_keys(environment: dict[str, str]) -> list[str]:
    """Return inherited signals that this shell belongs to a GUI session."""
    return sorted(key for key in ACTIVE_HOST_GUI_KEYS if environment.get(key))


def gui_execution_authorization_error(
    mode: str, human_authorized_active_host: bool,
    host_environment: dict[str, str],
) -> str | None:
    """Refuse GUI execution without a matching Human authorization scope.

    This is a Human-coordination gate, not an isolation proof. Native Fcitx
    always requires a single-run authorization. Private offscreen and gui-only
    modes require authorization only when the caller inherited an interactive
    GUI/session environment; they may use a persistent Human-granted
    ``private-gui-autonomy`` scope. Authorization values are never forwarded to
    the test child.
    """
    active_keys = active_host_gui_keys(host_environment)
    needs_authorization = mode == "with-fcitx" or bool(active_keys)
    if not needs_authorization:
        return None
    reason = (
        "native Fcitx mode"
        if mode == "with-fcitx"
        else "active host GUI session: " + ", ".join(active_keys)
    )
    if not human_authorized_active_host:
        return (
            f"GUI test execution refused ({reason}); the launcher requires "
            "--human-authorized-active-host"
        )
    if host_environment.get(HOST_GUI_AUTHORIZATION_ENV) != "1":
        return (
            f"GUI test execution refused ({reason}); "
            f"{HOST_GUI_AUTHORIZATION_ENV}=1 is also required"
        )
    scope = host_environment.get(HOST_GUI_AUTHORIZATION_SCOPE_ENV, "")
    allowed_scopes = (
        {SINGLE_RUN_SCOPE}
        if mode == "with-fcitx"
        else {PRIVATE_GUI_AUTONOMY_SCOPE, SINGLE_RUN_SCOPE}
    )
    if scope not in allowed_scopes:
        expected = (
            SINGLE_RUN_SCOPE
            if mode == "with-fcitx"
            else f"{PRIVATE_GUI_AUTONOMY_SCOPE} or {SINGLE_RUN_SCOPE}"
        )
        return (
            f"GUI test execution refused ({reason}); "
            f"{HOST_GUI_AUTHORIZATION_SCOPE_ENV} must be {expected}"
        )
    return None


def terminate_owned_group(
    process: subprocess.Popen[Any] | None, expected_start_ticks: int,
    expected_executable: str, timeout: float = 5.0,
    required_command_token: str | None = None,
) -> None:
    if process is None or process.poll() is not None:
        return
    if not process_identity_matches(
        process.pid, expected_start_ticks, expected_executable,
        required_command_token=required_command_token,
    ):
        raise RuntimeError(f"refusing to signal changed {expected_executable} process identity")
    os.killpg(process.pid, signal.SIGTERM)
    try:
        process.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        if not process_identity_matches(
            process.pid, expected_start_ticks, expected_executable,
            required_command_token=required_command_token,
        ):
            raise RuntimeError(f"refusing to kill changed {expected_executable} process identity")
        os.killpg(process.pid, signal.SIGKILL)
        process.wait(timeout=timeout)


def terminate_owned_pid(
    pid: int, expected_start_ticks: int, expected_executable: str,
    required_command_token: str, timeout: float = 5.0,
) -> None:
    if pid <= 1 or not Path(f"/proc/{pid}").exists():
        return
    if not process_identity_matches(
        pid, expected_start_ticks, expected_executable,
        required_command_token=required_command_token,
    ):
        raise RuntimeError(f"refusing to signal changed {expected_executable} process identity")
    os.kill(pid, signal.SIGTERM)
    deadline = time.monotonic() + timeout
    while Path(f"/proc/{pid}").exists() and time.monotonic() < deadline:
        time.sleep(0.05)
    if Path(f"/proc/{pid}").exists():
        if not process_identity_matches(
            pid, expected_start_ticks, expected_executable,
            required_command_token=required_command_token,
        ):
            raise RuntimeError(f"refusing to kill changed {expected_executable} process identity")
        os.kill(pid, signal.SIGKILL)


def private_fcitx_pid(environment: dict[str, str]) -> int | None:
    return parse_uint32(run_gdbus(
        environment, "org.freedesktop.DBus.GetConnectionUnixProcessID", "org.fcitx.Fcitx5"
    ))


def wait_for(predicate, processes: list[subprocess.Popen[Any]], timeout: float, label: str) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        for process in processes:
            if process.poll() is not None:
                raise RuntimeError(
                    f"{label}: owned process {process.pid} exited with {process.returncode}"
                )
        if predicate():
            return
        time.sleep(0.1)
    raise RuntimeError(f"timed out waiting for {label}")


def create_bus(
    environment: dict[str, str], runtime: Path,
) -> tuple[str, subprocess.Popen[Any], str]:
    encoded_socket = urllib.parse.quote(str(runtime / "bus"), safe="/")
    address = f"unix:path={encoded_socket}"
    config = runtime / "session-bus.conf"
    config.write_text(
        f"""<!DOCTYPE busconfig PUBLIC \"-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN\"
 \"http://www.freedesktop.org/standards/dbus-1.0/busconfig.dtd\">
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
""", encoding="utf-8",
    )
    bus_log = (runtime / "dbus.log").open("wb")
    process = subprocess.Popen(
        owned_command([
            "dbus-daemon", f"--config-file={config}", "--nofork",
            "--print-address=1", "--nopidfile", "--nosyslog",
        ]),
        env=environment, text=True, stdout=subprocess.PIPE, stderr=bus_log,
        start_new_session=True,
    )
    executable = wait_for_owned_exec(process)
    assert process.stdout is not None
    reported_address = process.stdout.readline().strip()
    process.stdout.close()
    if not reported_address.lower().startswith(address.lower()):
        terminate_owned_group(
            process, process_start_ticks(process.pid), executable,
            required_command_token=f"--config-file={config}",
        )
        raise RuntimeError(
            f"unexpected dbus-daemon identity output: {reported_address!r}"
        )
    return reported_address, process, executable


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
""", encoding="utf-8",
    )


def fcitx_command() -> list[str]:
    # Fcitx 5.1.22 publicly supports --disable/--enable. Qt communicates through
    # the private D-Bus frontend; desktop UI, XIM, Wayland-IM, clipboard,
    # notifications and optional cloud/history integrations are outside scope.
    return [
        "fcitx5", "-D", "--disable", "all", "--enable",
        ",".join(FCITX_ENABLED_ADDONS),
    ]


def process_unix_socket_paths(pid: int) -> list[str]:
    inodes: set[str] = set()
    try:
        for entry in Path(f"/proc/{pid}/fd").iterdir():
            try:
                target = os.readlink(entry)
            except OSError:
                continue
            match = re.fullmatch(r"socket:\[(\d+)\]", target)
            if match:
                inodes.add(match.group(1))
        lines = Path("/proc/net/unix").read_text(encoding="utf-8").splitlines()[1:]
    except OSError:
        return []
    paths: list[str] = []
    for line in lines:
        fields = line.split(maxsplit=7)
        if len(fields) == 8 and fields[6] in inodes:
            paths.append(fields[7])
    return sorted(set(paths))


def process_group_pids(leader_pid: int) -> list[int]:
    """Return same-UID members of a launcher-created process group."""
    result: list[int] = []
    for entry in Path("/proc").iterdir():
        if not entry.name.isdigit():
            continue
        pid = int(entry.name)
        try:
            if os.getpgid(pid) != leader_pid:
                continue
            status = (entry / "status").read_text(encoding="utf-8")
            uid_line = next(
                line for line in status.splitlines() if line.startswith("Uid:")
            )
            if int(uid_line.split()[1]) == os.getuid():
                result.append(pid)
        except (FileNotFoundError, PermissionError, ProcessLookupError, ValueError):
            continue
    return sorted(result)


def process_group_unix_socket_paths(leader_pid: int) -> list[str]:
    paths: set[str] = set()
    for pid in process_group_pids(leader_pid):
        paths.update(process_unix_socket_paths(pid))
    return sorted(paths)


def process_group_socket_peers(leader_pid: int) -> list[dict[str, Any]]:
    """Resolve Unix-socket peer paths for a launcher-owned process group.

    ``/proc/<pid>/fd`` identifies the local socket inode but commonly omits the
    peer pathname. ``ss`` exposes both inodes, allowing the client side to be
    linked back to the server's filesystem or abstract socket name.
    """
    owned_pids = set(process_group_pids(leader_pid))
    if not owned_pids:
        return []
    try:
        completed = subprocess.run(
            ["ss", "-H", "-x", "-a", "-n", "-p"], text=True,
            capture_output=True, timeout=3, check=False,
        )
    except (OSError, subprocess.TimeoutExpired):
        return []
    rows: list[tuple[str, str, str, str, str]] = []
    inode_addresses: dict[str, str] = {}
    for line in completed.stdout.splitlines():
        fields = line.split()
        if len(fields) < 8:
            continue
        local_address, local_inode = fields[4], fields[5]
        peer_address, peer_inode = fields[6], fields[7]
        if local_address != "*":
            inode_addresses[local_inode] = local_address
        rows.append((line, local_address, local_inode, peer_address, peer_inode))
    result: list[dict[str, Any]] = []
    for line, local_address, local_inode, peer_address, peer_inode in rows:
        line_pids = {int(value) for value in re.findall(r"pid=(\d+)", line)}
        matching = sorted(owned_pids & line_pids)
        if not matching:
            continue
        resolved_peer = (
            peer_address if peer_address != "*"
            else inode_addresses.get(peer_inode, "")
        )
        result.append({
            "pids": matching,
            "localPath": "" if local_address == "*" else local_address,
            "localInode": local_inode,
            "peerPath": resolved_peer,
            "peerInode": peer_inode,
        })
    return result


def assert_no_host_runtime_socket(
    paths: list[str], host_runtime: str, owned_root: Path, label: str,
) -> None:
    if not host_runtime:
        return
    host_prefix = str(Path(host_runtime).resolve()) + os.sep
    owned_prefix = str(owned_root.resolve()) + os.sep
    for path in paths:
        if path.startswith(host_prefix) and not path.startswith(owned_prefix):
            raise RuntimeError(f"{label} connected to host runtime socket: {path}")


def assert_no_foreign_fcitx_peer(
    peers: list[dict[str, Any]], private_fcitx_paths: list[str], label: str,
) -> None:
    allowed = set(private_fcitx_paths)
    for peer in peers:
        path = str(peer.get("peerPath", ""))
        if "/bus/fcitx5" in path and path not in allowed:
            raise RuntimeError(f"{label} connected to foreign Fcitx socket: {path}")


def parse_args(argv: Sequence[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--offscreen", action="store_true", help="private offscreen GUI without compositor or Fcitx")
    mode.add_argument("--gui-only", action="store_true", help="private GUI without Fcitx (default)")
    mode.add_argument("--with-fcitx", action="store_true", help="explicit private native Fcitx mode")
    parser.add_argument("--owned-base", required=True, type=Path)
    parser.add_argument(
        "--suite-name", default=None,
        help="Optional suite name (^[A-Za-z0-9._-]+$) for immutable suite-owned evidence routing",
    )
    parser.add_argument("--timeout", type=int, default=300)
    parser.add_argument("--require-fcitx-metrics", action="store_true")
    parser.add_argument("--human-concurrent-check", action="store_true")
    parser.add_argument(
        "--human-authorized-active-host", action="store_true",
        help=(
            "Human explicitly authorized GUI testing while this invocation "
            "can see an active host session; also requires "
            f"{HOST_GUI_AUTHORIZATION_ENV}=1 and "
            f"{HOST_GUI_AUTHORIZATION_SCOPE_ENV}=private-gui-autonomy|single-run"
        ),
    )
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args(argv)
    if args.command and args.command[0] == "--":
        args.command = args.command[1:]
    if not args.command:
        parser.error("a child command is required after --")
    if args.suite_name is not None:
        try:
            args.suite_name = validate_suite_name(args.suite_name)
        except ValueError as error:
            parser.error(str(error))
    if (args.require_fcitx_metrics or args.human_concurrent_check) and not args.with_fcitx:
        parser.error("Fcitx metrics/Human concurrent mode requires explicit --with-fcitx")
    args.mode = (
        "with-fcitx" if args.with_fcitx
        else "offscreen" if args.offscreen
        else "gui-only"
    )
    return args


def wait_for_child(
    child: subprocess.Popen[Any], timeout: int, with_fcitx: bool,
    fcitx_process: subprocess.Popen[Any] | None,
    safety_probe: Callable[[], None] | None = None,
) -> tuple[int, str]:
    deadline = time.monotonic() + timeout
    next_probe = 0.0
    while child.poll() is None:
        if time.monotonic() >= deadline:
            return 124, f"child timed out after {timeout}s"
        if with_fcitx and (fcitx_process is None or fcitx_process.poll() is not None):
            return 125, "private Fcitx process exited during child run"
        if safety_probe and time.monotonic() >= next_probe:
            safety_probe()
            next_probe = time.monotonic() + 1.0
        time.sleep(0.1)
    return child.returncode, "" if child.returncode == 0 else f"child exited with {child.returncode}"


def main(argv: Sequence[str] | None = None) -> int:
    args = parse_args(argv)
    host_environment = dict(os.environ)
    host_environment_snapshot = dict(os.environ)
    authorization_error = gui_execution_authorization_error(
        args.mode, args.human_authorized_active_host, host_environment
    )
    if authorization_error:
        print(authorization_error, file=sys.stderr)
        return 125
    observe_host_fcitx = args.mode == "with-fcitx"
    host_before = (
        observe_host(host_environment) if observe_host_fcitx
        else {"status": "NOT OBSERVED", "reason": f"{args.mode} never addresses the host bus"}
    )
    host_runtime = host_environment.get("XDG_RUNTIME_DIR", "")

    if args.owned_base.is_symlink():
        raise RuntimeError("owned base must not be a symlink")
    base = args.owned_base.resolve()
    base.mkdir(parents=True, exist_ok=True)
    if base.is_symlink():
        raise RuntimeError("owned base must not be a symlink")
    suite_base = base / args.suite_name if args.suite_name else base
    if suite_base.is_symlink():
        raise RuntimeError("suite evidence base must not be a symlink")
    suite_base.mkdir(parents=True, exist_ok=True)
    if suite_base.is_symlink():
        raise RuntimeError("suite evidence base must not be a symlink")
    run_id = f"{time.strftime('%Y%m%d-%H%M%S')}-{uuid.uuid4().hex[:10]}"
    evidence_root = suite_base / run_id
    evidence_root.mkdir(mode=0o700)
    root = Path(tempfile.mkdtemp(prefix=f"lm-gui-{os.getuid()}-", dir="/tmp"))
    root.chmod(0o700)
    runtime, config, data = root / "runtime", root / "config", root / "data"
    cache, home = root / "cache", root / "home"
    profile, evidence = root / "libreoffice-profile", evidence_root / "evidence"
    for path in (
        runtime, config, data, cache, home, profile, evidence,
        evidence / "design", evidence / "render", evidence / "table",
        root / "tmp",
    ):
        path.mkdir(mode=0o700)
    if args.mode == "with-fcitx":
        write_fcitx_profile(config)

    environment = build_clean_environment(
        host_environment, root, runtime, config, data, cache, home, profile,
        evidence, args.mode,
    )
    bus: subprocess.Popen[Any] | None = None
    bus_pid, bus_start_ticks = -1, 0
    bus_executable = "dbus-daemon"
    bus_monitor: subprocess.Popen[Any] | None = None
    bus_monitor_start_ticks = 0
    bus_monitor_executable = "dbus-monitor"
    bus_monitor_log_path = evidence_root / "fcitx-bus-monitor.log"
    compositor: subprocess.Popen[Any] | None = None
    compositor_start_ticks = 0
    compositor_executable = "kwin_wayland"
    fcitx: subprocess.Popen[Any] | None = None
    fcitx_pid, fcitx_start_ticks = -1, 0
    fcitx_executable = "fcitx5"
    child: subprocess.Popen[Any] | None = None
    child_start_ticks = 0
    child_executable = Path(args.command[0]).name
    result, failure = 125, ""
    socket_name = f"lm-gui-{run_id[-10:]}"
    wayland_socket = runtime / socket_name
    socket_inventory: dict[str, list[str]] = {}
    socket_peer_inventory: dict[str, list[dict[str, Any]]] = {}
    gui_only_fcitx_observed = False
    native_fcitx_observed = False
    host_observation_timeline: list[dict[str, Any]] = [{
        "elapsedMs": 0,
        "observation": host_before,
    }]
    host_observation_started = time.monotonic()
    previous_signal_handlers: dict[int, Any] = {}

    def request_cleanup(signum: int, _frame: Any) -> None:
        raise InterruptedError(f"received signal {signal.Signals(signum).name}")

    for signum in (signal.SIGINT, signal.SIGTERM):
        previous_signal_handlers[signum] = signal.getsignal(signum)
        signal.signal(signum, request_cleanup)
    try:
        address, bus, bus_executable = create_bus(environment, runtime)
        bus_pid = bus.pid
        bus_start_ticks = process_start_ticks(bus_pid)
        environment["DBUS_SESSION_BUS_ADDRESS"] = address
        needs_compositor = args.mode != "offscreen"
        if needs_compositor:
            environment["WAYLAND_DISPLAY"] = socket_name
        if private_fcitx_pid(environment) is not None:
            raise RuntimeError("private bus unexpectedly already owns an Fcitx service")
        if not args.with_fcitx:
            bus_monitor_log = bus_monitor_log_path.open("wb")
            bus_monitor = subprocess.Popen(
                owned_command([
                    bus_monitor_executable, "--session",
                    "type='signal',sender='org.freedesktop.DBus',"
                    "interface='org.freedesktop.DBus',member='NameOwnerChanged',"
                    "arg0='org.fcitx.Fcitx5'",
                ]),
                env=environment, stdout=bus_monitor_log,
                stderr=subprocess.STDOUT, start_new_session=True,
            )
            wait_for_owned_exec(bus_monitor, expected_executable=bus_monitor_executable)
            bus_monitor_start_ticks = process_start_ticks(bus_monitor.pid)
            time.sleep(0.1)
            if bus_monitor.poll() is not None:
                raise RuntimeError("gui-only Fcitx bus monitor exited during startup")

        if needs_compositor:
            kwin_log = (evidence_root / "kwin.log").open("wb")
            compositor = subprocess.Popen(
                compositor_command(socket_name),
                env=environment, stdout=kwin_log, stderr=subprocess.STDOUT,
                start_new_session=True,
            )
            compositor_start_ticks = process_start_ticks(compositor.pid)
            wait_for_owned_exec(compositor, expected_executable=compositor_executable)
            wait_for(
                lambda: wayland_socket.exists()
                and stat.S_ISSOCK(wayland_socket.stat().st_mode),
                [compositor], 15, "private Wayland socket",
            )
            socket_inventory["compositor"] = process_group_unix_socket_paths(
                compositor.pid
            )
            assert_no_host_runtime_socket(
                socket_inventory["compositor"], host_runtime, root,
                "private compositor",
            )

        if args.with_fcitx:
            fcitx_log = (evidence_root / "fcitx.log").open("wb")
            fcitx = subprocess.Popen(
                owned_command(fcitx_command()), env=environment, stdout=fcitx_log,
                stderr=subprocess.STDOUT, start_new_session=True,
            )
            fcitx_executable = wait_for_owned_exec(fcitx)
            fcitx_start_ticks = process_start_ticks(fcitx.pid)
            wait_for(
                lambda: run_gdbus(
                    environment, "org.fcitx.Fcitx.Controller1.CurrentInputMethod"
                ) is not None,
                [process for process in (compositor, fcitx) if process],
                15, "explicit private Fcitx D-Bus service",
            )
            fcitx_pid = private_fcitx_pid(environment) or -1
            if fcitx_pid != fcitx.pid:
                raise RuntimeError("private Fcitx service owner is not the spawned daemon")
            native_fcitx_observed = True
            socket_inventory["fcitx"] = process_group_unix_socket_paths(fcitx_pid)
            assert_no_host_runtime_socket(
                socket_inventory["fcitx"], host_runtime, root, "private Fcitx"
            )
        elif private_fcitx_pid(environment) is not None:
            raise RuntimeError("gui-only mode started or activated Fcitx")

        token = secrets.token_hex(32)
        manifest = {
            "schema": 2, "mode": args.mode, "suiteName": args.suite_name,
            "runId": run_id, "token": token,
            "humanAuthorizationScope": (
                host_environment.get(HOST_GUI_AUTHORIZATION_SCOPE_ENV)
                if args.human_authorized_active_host else None
            ),
            "uid": os.getuid(), "ownedRoot": str(root),
            "DBUS_SESSION_BUS_ADDRESS": address,
            "busSocket": str(runtime / "bus"), "XDG_RUNTIME_DIR": str(runtime),
            "XDG_CONFIG_HOME": str(config), "XDG_DATA_HOME": str(data),
            "XDG_CACHE_HOME": str(cache), "HOME": str(home),
            "WAYLAND_DISPLAY": socket_name if needs_compositor else None,
            "waylandSocket": str(wayland_socket) if needs_compositor else None,
            "LM_LO_PROFILE": str(profile), "busPid": bus_pid,
            "busStartTicks": bus_start_ticks,
            "compositorPid": compositor.pid if compositor else None,
            "compositorStartTicks": compositor_start_ticks if compositor else None,
            "fcitxPid": fcitx_pid if args.with_fcitx else None,
            "fcitxStartTicks": fcitx_start_ticks if args.with_fcitx else None,
            "fcitxCommand": fcitx_command() if args.with_fcitx else None,
            "startedAt": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "command": args.command, "hostBefore": host_before,
        }
        manifest_path = root / "isolation-manifest.json"
        manifest_text = json.dumps(manifest, indent=2, ensure_ascii=False) + "\n"
        manifest_path.write_text(manifest_text, encoding="utf-8")
        manifest_path.chmod(0o600)
        (evidence_root / "isolation-manifest.json").write_text(
            manifest_text, encoding="utf-8"
        )
        environment["LM_GUI_TEST_ISOLATION_MANIFEST"] = str(manifest_path)
        environment["LM_GUI_TEST_ISOLATION_TOKEN"] = token

        if args.human_concurrent_check:
            print(
                "HUMAN CONCURRENT HOST INPUT CHECK START: type normally in a host "
                "application until the END marker. Host input is not read or recorded.",
                flush=True,
            )
        child_log = (evidence_root / "child.log").open("wb")
        child = subprocess.Popen(
            owned_command(args.command), env=environment, stdout=child_log,
            stderr=subprocess.STDOUT, start_new_session=True,
        )
        child_start_ticks = process_start_ticks(child.pid)
        child_executable = wait_for_owned_exec(child)

        def merge_socket_paths(label: str, values: list[str]) -> None:
            socket_inventory[label] = sorted(
                set(socket_inventory.get(label, [])) | set(values)
            )

        def merge_socket_peers(
            label: str, values: list[dict[str, Any]],
        ) -> None:
            existing = {
                json.dumps(value, sort_keys=True): value
                for value in socket_peer_inventory.get(label, [])
            }
            for value in values:
                existing[json.dumps(value, sort_keys=True)] = value
            socket_peer_inventory[label] = [
                existing[key] for key in sorted(existing)
            ]

        def probe_owned_socket_boundaries() -> None:
            if compositor and compositor.poll() is None:
                merge_socket_paths(
                    "compositor", process_group_unix_socket_paths(compositor.pid)
                )
                assert_no_host_runtime_socket(
                    socket_inventory["compositor"], host_runtime, root,
                    "private compositor",
                )
            if fcitx and fcitx.poll() is None:
                merge_socket_paths(
                    "fcitx", process_group_unix_socket_paths(fcitx.pid)
                )
                assert_no_host_runtime_socket(
                    socket_inventory["fcitx"], host_runtime, root,
                    "private Fcitx",
                )
            if child.poll() is None:
                merge_socket_paths(
                    "child", process_group_unix_socket_paths(child.pid)
                )
                assert_no_host_runtime_socket(
                    socket_inventory["child"], host_runtime, root,
                    "GUI test child",
                )
                merge_socket_peers(
                    "child", process_group_socket_peers(child.pid)
                )
                child_peer_paths = [
                    str(value.get("peerPath", ""))
                    for value in socket_peer_inventory["child"]
                ]
                assert_no_host_runtime_socket(
                    child_peer_paths, host_runtime, root,
                    "GUI test child peer",
                )
                assert_no_foreign_fcitx_peer(
                    socket_peer_inventory["child"],
                    socket_inventory.get("fcitx", []),
                    "GUI test child",
                )
            if observe_host_fcitx:
                current_host = observe_host(host_environment)
                if current_host != host_observation_timeline[-1]["observation"]:
                    host_observation_timeline.append({
                        "elapsedMs": round(
                            (time.monotonic() - host_observation_started) * 1000
                        ),
                        "observation": current_host,
                    })

        time.sleep(0.15)
        if child.poll() is None:
            probe_owned_socket_boundaries()
        result, failure = wait_for_child(
            child, args.timeout, args.with_fcitx, fcitx,
            probe_owned_socket_boundaries,
        )
        if result == 124:
            terminate_owned_group(child, child_start_ticks, child_executable)
        if result == 0 and args.require_fcitx_metrics:
            metrics_path = evidence / "metrics.json"
            try:
                metrics = json.loads(metrics_path.read_text(encoding="utf-8"))
            except (OSError, json.JSONDecodeError) as error:
                failure, result = f"native Fcitx metrics missing or invalid: {error}", 126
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
        if not args.with_fcitx and private_fcitx_pid(environment) is not None:
            failure, result = "Fcitx service existed after gui-only child completion", 125
        if not args.with_fcitx:
            monitor_text = bus_monitor_log_path.read_text(
                encoding="utf-8", errors="replace"
            )
            if "org.fcitx.Fcitx5" in monitor_text:
                gui_only_fcitx_observed = True
                failure = "Fcitx service appeared transiently on the gui-only private bus"
                result = 125
        if args.human_concurrent_check:
            print(
                "HUMAN CONCURRENT HOST INPUT CHECK END: report PASS or FAIL "
                "separately; the harness does not infer the Human result.", flush=True,
            )
    except Exception as error:
        failure, result = f"{type(error).__name__}: {error}", 125
    finally:
        cleanup_errors: list[str] = []
        try:
            if child and child.poll() is None:
                terminate_owned_group(child, child_start_ticks, child_executable)
        except Exception as error:
            cleanup_errors.append(f"child: {error}")
        try:
            if bus_monitor and bus_monitor.poll() is None:
                terminate_owned_group(
                    bus_monitor, bus_monitor_start_ticks, bus_monitor_executable
                )
        except Exception as error:
            cleanup_errors.append(f"bus-monitor: {error}")
        try:
            if fcitx and fcitx.poll() is None:
                terminate_owned_group(
                    fcitx, fcitx_start_ticks, fcitx_executable
                )
        except Exception as error:
            cleanup_errors.append(f"fcitx: {error}")
        try:
            if compositor and compositor.poll() is None:
                terminate_owned_group(
                    compositor, compositor_start_ticks, compositor_executable,
                    required_command_token=socket_name,
                )
        except Exception as error:
            cleanup_errors.append(f"compositor: {error}")
        try:
            if bus and bus.poll() is None:
                terminate_owned_group(
                    bus, bus_start_ticks, bus_executable,
                    required_command_token=(
                        f"--config-file={runtime / 'session-bus.conf'}"
                    ),
                )
        except Exception as error:
            cleanup_errors.append(f"dbus: {error}")
        if cleanup_errors:
            failure = (failure + "; " if failure else "") + "; ".join(cleanup_errors)
            result = 125

        host_after = (
            observe_host(host_environment) if observe_host_fcitx
            else {"status": "NOT OBSERVED", "reason": f"{args.mode} never addresses the host bus"}
        )
        if host_after != host_observation_timeline[-1]["observation"]:
            host_observation_timeline.append({
                "elapsedMs": round(
                    (time.monotonic() - host_observation_started) * 1000
                ),
                "observation": host_after,
            })
        host_persistent_unchanged = host_before == host_after
        host_identity_keys = (
            "status", "busAddressSha256", "serviceOwner", "servicePid",
            "serviceStartTicks",
        )
        host_identity_unchanged = all(
            host_before.get(key) == host_after.get(key)
            for key in host_identity_keys
        )
        host_input_method_unchanged = (
            host_before.get("currentInputMethod") ==
            host_after.get("currentInputMethod")
        )
        if (args.with_fcitx and not host_identity_unchanged
                and host_before.get("status") == "OBSERVED"
                and host_after.get("status") == "OBSERVED"):
            if not failure:
                failure = "persistent host Fcitx service identity changed during isolated run"
            result = 127
        owned_processes_alive = direct_children_alive(
            child=child, fcitxBusMonitor=bus_monitor, fcitx=fcitx,
            compositor=compositor, dbus=bus,
        )
        if any(owned_processes_alive.values()):
            failure = (failure + "; " if failure else "") + (
                "owned process remained alive after cleanup"
            )
            result = 125
        root_removed = False
        if (not any(owned_processes_alive.values())
                and root.parent == Path("/tmp")
                and root.name.startswith(f"lm-gui-{os.getuid()}-")
                and root.exists() and root.stat().st_uid == os.getuid()):
            import shutil
            shutil.rmtree(root)
            root_removed = not root.exists()
        summary = {
            "runId": run_id, "mode": args.mode, "suiteName": args.suite_name,
            "status": "PASS" if result == 0 else "FAIL", "exitCode": result,
            "failure": failure, "ownedRoot": str(root),
            "evidenceRoot": str(evidence_root), "ownedRootRemoved": root_removed,
            "ownedProcesses": {
                "dbus": bus_pid, "compositor": compositor.pid if compositor else None,
                "fcitx": fcitx_pid if args.with_fcitx and fcitx_pid > 1 else None,
                "fcitxBusMonitor": bus_monitor.pid if bus_monitor else None,
                "child": child.pid if child else None,
            },
            "privateFcitxExpected": args.with_fcitx,
            "privateFcitxServiceObserved": (
                native_fcitx_observed or gui_only_fcitx_observed
            ),
            "privateFcitxAbsentInGuiOnly": (
                not args.with_fcitx and fcitx_pid < 0
                and not gui_only_fcitx_observed
            ),
            "privateFcitxAbsentWithoutFcitx": (
                not args.with_fcitx and fcitx_pid < 0
                and not gui_only_fcitx_observed
            ),
            "socketInventory": socket_inventory,
            "socketPeerInventory": socket_peer_inventory,
            "hostBefore": host_before, "hostAfter": host_after,
            "hostPersistentObservationUnchanged": host_persistent_unchanged,
            "hostServiceIdentityUnchanged": host_identity_unchanged,
            "hostInputMethodObservationUnchanged": host_input_method_unchanged,
            "hostObservationTimeline": host_observation_timeline,
            "hostZeroInterferenceVerified": False,
            "humanConcurrentHostInput": (
                "NOT RECORDED" if args.human_concurrent_check else "NOT RUN"
            ),
            "parentEnvironmentUnchanged": dict(os.environ) == host_environment_snapshot,
            "ownedProcessesAliveAfterCleanup": owned_processes_alive,
            "broadProcessCleanupUsed": False,
        }
        (evidence_root / "result.json").write_text(
            json.dumps(summary, indent=2, ensure_ascii=False) + "\n", encoding="utf-8"
        )
        print(json.dumps(summary, indent=2, ensure_ascii=False), flush=True)
        for signum, previous in previous_signal_handlers.items():
            signal.signal(signum, previous)
    return result


if __name__ == "__main__":
    raise SystemExit(main())
