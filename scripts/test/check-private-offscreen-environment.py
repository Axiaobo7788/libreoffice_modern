#!/usr/bin/env python3
"""Fail closed unless the current process is inside owned offscreen isolation."""

from __future__ import annotations

import json
import os
import stat
import subprocess
import sys
from pathlib import Path


FORBIDDEN = (
    "DISPLAY", "WAYLAND_DISPLAY", "QT_IM_MODULE", "GTK_IM_MODULE",
    "SDL_IM_MODULE", "XMODIFIERS", "IBUS_ADDRESS", "FCITX5_DBUS_ADDRESS",
    "KDE_FULL_SESSION", "SESSION_MANAGER", "XAUTHORITY",
    "XDG_CURRENT_DESKTOP", "XDG_SESSION_DESKTOP", "XDG_SESSION_TYPE",
)
OWNED_PATH_KEYS = (
    "XDG_RUNTIME_DIR", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME",
    "HOME", "LM_LO_PROFILE",
)


def fail(message: str) -> int:
    print(f"offscreen isolation check failed: {message}", file=sys.stderr)
    return 1


def is_relative_to(path: Path, root: Path) -> bool:
    try:
        path.resolve().relative_to(root.resolve())
        return True
    except ValueError:
        return False


def main() -> int:
    manifest_value = os.environ.get("LM_GUI_TEST_ISOLATION_MANIFEST", "")
    token = os.environ.get("LM_GUI_TEST_ISOLATION_TOKEN", "")
    if not manifest_value or not token:
        return fail("manifest or token is absent")
    manifest_path = Path(manifest_value)
    try:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        return fail(f"manifest is unreadable: {error}")
    root = Path(str(manifest.get("ownedRoot", "")))
    if manifest.get("mode") != "offscreen" or manifest.get("token") != token:
        return fail("manifest mode or token does not match")
    if not root.is_dir() or not is_relative_to(manifest_path, root):
        return fail("manifest is outside the owned root")
    if manifest.get("compositorPid") is not None or manifest.get("fcitxPid") is not None:
        return fail("offscreen mode unexpectedly owns a compositor or Fcitx")
    if manifest.get("WAYLAND_DISPLAY") is not None or manifest.get("waylandSocket") is not None:
        return fail("offscreen manifest unexpectedly names a Wayland socket")
    if os.environ.get("QT_QPA_PLATFORM") != "offscreen":
        return fail("Qt platform is not offscreen")
    for key in FORBIDDEN:
        if os.environ.get(key):
            return fail(f"forbidden host session variable is present: {key}")
    for key in OWNED_PATH_KEYS:
        value = os.environ.get(key, "")
        if not value or not is_relative_to(Path(value), root):
            return fail(f"{key} is outside the owned root")
        if manifest.get(key) != value:
            return fail(f"{key} differs from the manifest")
    address = os.environ.get("DBUS_SESSION_BUS_ADDRESS", "")
    bus_socket = Path(str(manifest.get("busSocket", "")))
    if not address.startswith("unix:path=") or not is_relative_to(bus_socket, root):
        return fail("session bus is not rooted in the owned directory")
    if manifest.get("DBUS_SESSION_BUS_ADDRESS") != address:
        return fail("session bus address differs from the manifest")
    try:
        if not stat.S_ISSOCK(bus_socket.stat().st_mode):
            return fail("owned session bus path is not a socket")
        bus_pid = int(manifest["busPid"])
        proc_stat = Path(f"/proc/{bus_pid}/stat").read_text(encoding="utf-8")
        close = proc_stat.rfind(")")
        start_ticks = int(proc_stat[close + 2:].split()[19])
        command = Path(f"/proc/{bus_pid}/cmdline").read_bytes().split(b"\0")
    except (OSError, KeyError, TypeError, ValueError):
        return fail("owned session bus process identity is unavailable")
    expected_config = f"--config-file={root / 'runtime' / 'session-bus.conf'}".encode()
    if start_ticks != manifest.get("busStartTicks") or expected_config not in command:
        return fail("owned session bus process identity differs from the manifest")
    completed = subprocess.run(
        [
            "gdbus", "call", "--session", "--dest", "org.freedesktop.DBus",
            "--object-path", "/org/freedesktop/DBus", "--method",
            "org.freedesktop.DBus.NameHasOwner", "org.fcitx.Fcitx5",
        ],
        text=True, capture_output=True, timeout=3, check=False,
    )
    if completed.returncode != 0 or "false" not in completed.stdout.lower():
        return fail("private bus has an Fcitx owner or could not prove absence")
    print("private offscreen environment verified")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
