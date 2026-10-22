#!/usr/bin/env python3
"""Cheap developer-safety regressions for the private GUI launcher."""

from __future__ import annotations

import importlib.util
import contextlib
import io
import os
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock


ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "test" / "run-isolated-gui-tests.py"
SPEC = importlib.util.spec_from_file_location("lm_isolated_gui", SCRIPT)
assert SPEC and SPEC.loader
launcher = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(launcher)


class IsolatedGuiLauncherTests(unittest.TestCase):
    def make_environment(self, with_fcitx: bool):
        temporary = tempfile.TemporaryDirectory()
        root = Path(temporary.name)
        paths = [root / name for name in (
            "runtime", "config", "data", "cache", "home", "profile", "evidence"
        )]
        for path in paths:
            path.mkdir()
        host = {
            "PATH": "/usr/bin",
            "LANG": "en_US.UTF-8",
            "LM_LO_RUNTIME": "/opt/test-runtime",
            "LM_NATIVE_FCITX_CASE": "1",
            "DBUS_SESSION_BUS_ADDRESS": "unix:path=/run/user/1000/bus",
            "WAYLAND_DISPLAY": "wayland-0",
            "DISPLAY": ":0",
            "QT_IM_MODULE": "fcitx",
            "GTK_IM_MODULE": "fcitx",
            "XMODIFIERS": "@im=fcitx",
            "IBUS_ADDRESS": "unix:path=/run/user/1000/ibus",
            "KDE_FULL_SESSION": "true",
            "XDG_CURRENT_DESKTOP": "KDE",
            "XDG_RUNTIME_DIR": "/run/user/1000",
            "LM_INPUT_TRACE": "not-opted-in",
        }
        before = dict(host)
        environment = launcher.build_clean_environment(
            host, root, paths[0], paths[1], paths[2], paths[3], paths[4],
            paths[5], paths[6], with_fcitx,
        )
        self.assertEqual(host, before)
        return temporary, root, environment

    def test_gui_only_uses_clean_environment_without_fcitx(self):
        temporary, root, environment = self.make_environment(False)
        self.addCleanup(temporary.cleanup)
        self.assertEqual(environment["DBUS_SESSION_BUS_ADDRESS"] if "DBUS_SESSION_BUS_ADDRESS" in environment else None, None)
        self.assertNotIn("WAYLAND_DISPLAY", environment)
        self.assertNotIn("DISPLAY", environment)
        self.assertNotIn("QT_IM_MODULE", environment)
        self.assertNotIn("GTK_IM_MODULE", environment)
        self.assertNotIn("XMODIFIERS", environment)
        self.assertNotIn("IBUS_ADDRESS", environment)
        self.assertNotIn("KDE_FULL_SESSION", environment)
        self.assertNotIn("XDG_CURRENT_DESKTOP", environment)
        self.assertNotIn("LM_INPUT_TRACE", environment)
        self.assertEqual(environment["HOME"], str(root / "home"))
        self.assertEqual(environment["XDG_RUNTIME_DIR"], str(root / "runtime"))
        self.assertEqual(environment["LM_LO_RUNTIME"], "/opt/test-runtime")
        self.assertEqual(environment["LM_NATIVE_FCITX_CASE"], "1")

    def test_native_mode_sets_only_qt_fcitx_selector(self):
        temporary, _root, environment = self.make_environment(True)
        self.addCleanup(temporary.cleanup)
        self.assertEqual(environment["QT_IM_MODULE"], "fcitx")
        self.assertNotIn("XMODIFIERS", environment)
        self.assertNotIn("GTK_IM_MODULE", environment)
        self.assertNotIn("IBUS_ADDRESS", environment)

    def test_native_mode_disables_desktop_frontends(self):
        command = launcher.fcitx_command()
        self.assertEqual(command[:4], ["fcitx5", "-D", "--disable", "all"])
        self.assertEqual(command[4], "--enable")
        self.assertEqual(
            set(command[5].split(",")),
            {"dbus", "dbusfrontend", "keyboard", "pinyin", "punctuation"},
        )

    def test_socket_peer_resolution_rejects_foreign_fcitx(self):
        output = (
            'u_str ESTAB 0 0 * 100 * 200 '
            'users:(("client",pid=4242,fd=3))\n'
            'u_str ESTAB 0 0 @private/bus/fcitx5/ 200 * 100 '
            'users:(("fcitx5",pid=4343,fd=4))\n'
        )
        with mock.patch.object(launcher, "process_group_pids", return_value=[4242]), \
             mock.patch.object(
                 launcher.subprocess, "run",
                 return_value=SimpleNamespace(stdout=output, returncode=0),
             ):
            peers = launcher.process_group_socket_peers(4242)
        self.assertEqual(peers[0]["peerPath"], "@private/bus/fcitx5/")
        with self.assertRaisesRegex(RuntimeError, "foreign Fcitx socket"):
            launcher.assert_no_foreign_fcitx_peer(peers, [], "test child")
        launcher.assert_no_foreign_fcitx_peer(
            peers, ["@private/bus/fcitx5/"], "test child"
        )

    def test_fcitx_metrics_require_explicit_native_mode(self):
        with contextlib.redirect_stderr(io.StringIO()):
            with self.assertRaises(SystemExit):
                launcher.parse_args([
                    "--owned-base", "/tmp/example", "--require-fcitx-metrics",
                    "--", "/bin/true",
                ])
        parsed = launcher.parse_args([
            "--owned-base", "/tmp/example", "--with-fcitx",
            "--require-fcitx-metrics", "--", "/bin/true",
        ])
        self.assertEqual(parsed.mode, "with-fcitx")

    def test_ctest_registration_splits_gui_and_native_modes(self):
        cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        self.assertIn("set(LM_GUI_ONLY_LAUNCHER", cmake)
        self.assertIn("set(LM_FCITX_LAUNCHER", cmake)
        self.assertIn("architecture-native-fcitx-isolated COMMAND ${LM_FCITX_LAUNCHER}", cmake)
        self.assertIn('LABELS "MUST_SERIAL;gui-private-no-ime"', cmake)
        self.assertIn('LABELS "MUST_SERIAL;ime-native-isolated"', cmake)


if __name__ == "__main__":
    unittest.main()
