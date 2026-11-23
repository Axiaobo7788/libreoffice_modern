#!/usr/bin/env python3
"""Cheap developer-safety regressions for the private GUI launcher."""

from __future__ import annotations

import importlib.util
import contextlib
import io
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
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
    def test_compositor_exec_cannot_acquire_file_capabilities(self):
        command = launcher.compositor_command("lm-gui-example")
        self.assertEqual(
            command[:8],
            ["setpriv", "--no-new-privs", "--pdeathsig", "SIGKILL",
             "kwin_wayland", "--virtual", "--socket", "lm-gui-example"],
        )
        self.assertNotIn("--no-new-privs", launcher.owned_command(["sleep", "1"]))

    def test_compositor_identity_waits_for_intended_executable(self):
        child = mock.Mock(pid=123)
        child.poll.return_value = None
        with (mock.patch.object(
                launcher, "process_executable",
                side_effect=["python3.14", "setpriv", "kwin_wayland"]
        ) as executable, mock.patch.object(launcher.time, "sleep")):
            self.assertEqual(
                launcher.wait_for_owned_exec(
                    child, expected_executable="kwin_wayland"
                ),
                "kwin_wayland",
            )
        self.assertEqual(executable.call_args_list, [mock.call(123)] * 3)

    def test_compositor_identity_refuses_unexpected_executable(self):
        child = mock.Mock(pid=123)
        child.poll.return_value = None
        with (mock.patch.object(launcher.time, "monotonic", side_effect=[0, 0.01, 0.03]),
              mock.patch.object(launcher.time, "sleep"),
              mock.patch.object(launcher, "process_executable", return_value="python3.14")):
            with self.assertRaisesRegex(RuntimeError, "waiting for owned kwin_wayland"):
                launcher.wait_for_owned_exec(
                    child, timeout=0.02, expected_executable="kwin_wayland"
                )

    def test_unverified_compositor_is_never_signaled_or_reported_dead(self):
        child = mock.Mock(pid=123)
        child.poll.return_value = None
        with (mock.patch.object(launcher, "process_identity_matches", return_value=False),
              mock.patch.object(launcher.os, "killpg") as signal_group):
            with self.assertRaisesRegex(RuntimeError, "refusing to signal changed"):
                launcher.terminate_owned_group(child, 456, "kwin_wayland")
            signal_group.assert_not_called()
            self.assertEqual(
                launcher.direct_children_alive(compositor=child, dbus=None),
                {"compositor": True, "dbus": False},
            )
        child.poll.return_value = 0
        self.assertEqual(
            launcher.direct_children_alive(compositor=child),
            {"compositor": False},
        )

    def test_private_bus_monitor_waits_for_its_own_executable(self):
        probe = """
import runpy
import sys
from pathlib import Path

main = runpy.run_path(sys.argv.pop(1))["main"]
real_executable = main.__globals__["process_executable"]
delayed_monitor = False

def executable(pid):
    global delayed_monitor
    name = real_executable(pid)
    if name == "dbus-monitor" and not delayed_monitor:
        delayed_monitor = True
        return Path(sys.executable).resolve().name
    return name

main.__globals__["process_executable"] = executable
result = main()
assert delayed_monitor, "bus monitor race was not exercised"
raise SystemExit(result)
"""
        with tempfile.TemporaryDirectory() as temporary:
            completed = subprocess.run(
                [
                    sys.executable, "-c", probe, str(SCRIPT), "--offscreen",
                    "--owned-base", temporary, "--timeout", "8", "--",
                    "/bin/sleep", "0.2",
                ],
                env={"PATH": os.environ.get("PATH", "")},
                capture_output=True, text=True, timeout=15,
            )
            self.assertEqual(completed.returncode, 0,
                             completed.stdout + completed.stderr)
            report = json.loads(completed.stdout)
            self.assertTrue(report["privateFcitxAbsentWithoutFcitx"])
            self.assertFalse(any(report["ownedProcessesAliveAfterCleanup"].values()))

    def make_environment(self, mode: str):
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
            "LM_GUI_TEST_HUMAN_AUTHORIZED": "1",
            "LM_GUI_TEST_HUMAN_AUTH_SCOPE": "private-gui-autonomy",
            "LM_INPUT_TRACE": "not-opted-in",
        }
        before = dict(host)
        environment = launcher.build_clean_environment(
            host, root, paths[0], paths[1], paths[2], paths[3], paths[4],
            paths[5], paths[6], mode,
        )
        self.assertEqual(host, before)
        return temporary, root, environment

    def test_gui_only_uses_clean_environment_without_fcitx(self):
        temporary, root, environment = self.make_environment("gui-only")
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
        self.assertNotIn("LM_GUI_TEST_HUMAN_AUTHORIZED", environment)
        self.assertNotIn("LM_GUI_TEST_HUMAN_AUTH_SCOPE", environment)
        self.assertEqual(environment["HOME"], str(root / "home"))
        self.assertEqual(environment["XDG_RUNTIME_DIR"], str(root / "runtime"))
        self.assertEqual(environment["LM_LO_RUNTIME"], "/opt/test-runtime")
        self.assertEqual(environment["LM_NATIVE_FCITX_CASE"], "1")
        self.assertEqual(environment["QT_QPA_PLATFORM"], "wayland")
        self.assertEqual(environment["LM_KWIN_FOCUS_TEST"], "1")

    def test_offscreen_uses_private_paths_without_desktop_or_ime(self):
        temporary, root, environment = self.make_environment("offscreen")
        self.addCleanup(temporary.cleanup)
        self.assertEqual(environment["QT_QPA_PLATFORM"], "offscreen")
        self.assertEqual(environment["QT_QUICK_BACKEND"], "software")
        self.assertNotIn("LM_KWIN_FOCUS_TEST", environment)
        private_keys = {
            "XDG_RUNTIME_DIR", "XDG_CONFIG_HOME", "XDG_DATA_HOME",
            "XDG_CACHE_HOME",
        }
        for key in launcher.FORBIDDEN_SESSION_KEYS - private_keys:
            self.assertNotIn(key, environment)
        for key in ("HOME", "XDG_RUNTIME_DIR", "XDG_CONFIG_HOME",
                    "XDG_DATA_HOME", "XDG_CACHE_HOME", "LM_LO_PROFILE"):
            self.assertTrue(Path(environment[key]).is_relative_to(root))

    def test_native_mode_sets_only_qt_fcitx_selector(self):
        temporary, _root, environment = self.make_environment("with-fcitx")
        self.addCleanup(temporary.cleanup)
        self.assertEqual(environment["QT_IM_MODULE"], "fcitx")
        self.assertNotIn("XMODIFIERS", environment)
        self.assertNotIn("GTK_IM_MODULE", environment)
        self.assertNotIn("IBUS_ADDRESS", environment)

    def test_active_host_private_gui_accepts_persistent_autonomy_scope(self):
        host = {
            "DBUS_SESSION_BUS_ADDRESS": "unix:path=/run/user/1000/bus",
            "WAYLAND_DISPLAY": "wayland-0",
            "XDG_CURRENT_DESKTOP": "KDE",
        }
        error = launcher.gui_execution_authorization_error(
            "offscreen", False, host
        )
        self.assertIn("active host GUI session", error)
        self.assertIn("--human-authorized-active-host", error)

        error = launcher.gui_execution_authorization_error(
            "offscreen", True, host
        )
        self.assertIn(launcher.HOST_GUI_AUTHORIZATION_ENV, error)

        host[launcher.HOST_GUI_AUTHORIZATION_ENV] = "1"
        error = launcher.gui_execution_authorization_error(
            "offscreen", True, host
        )
        self.assertIn(launcher.HOST_GUI_AUTHORIZATION_SCOPE_ENV, error)

        host[launcher.HOST_GUI_AUTHORIZATION_SCOPE_ENV] = launcher.PRIVATE_GUI_AUTONOMY_SCOPE
        self.assertIsNone(launcher.gui_execution_authorization_error(
            "offscreen", True, host
        ))
        self.assertIsNone(launcher.gui_execution_authorization_error(
            "gui-only", True, host
        ))

    def test_headless_non_native_mode_needs_no_human_authorization(self):
        self.assertIsNone(launcher.gui_execution_authorization_error(
            "offscreen", False, {"PATH": "/usr/bin", "CI": "1"}
        ))

    def test_active_host_refuses_before_creating_owned_resources(self):
        host = {
            "PATH": os.environ.get("PATH", "/usr/bin"),
            "DBUS_SESSION_BUS_ADDRESS": "unix:path=/run/user/1000/bus",
            "WAYLAND_DISPLAY": "wayland-0",
        }
        with mock.patch.dict(os.environ, host, clear=True), \
             mock.patch.object(
                 launcher.Path, "mkdir",
                 side_effect=AssertionError("owned resources must not be created"),
             ), \
             contextlib.redirect_stderr(io.StringIO()) as stderr:
            result = launcher.main([
                "--owned-base", "/tmp/forbidden-gui-run", "--offscreen",
                "--", "/bin/true",
            ])
        self.assertEqual(result, 125)
        self.assertIn("GUI test execution refused", stderr.getvalue())

    def test_native_mode_always_requires_single_run_scope(self):
        self.assertIn(
            "--human-authorized-active-host",
            launcher.gui_execution_authorization_error(
                "with-fcitx", False, {"PATH": "/usr/bin", "CI": "1"}
            ),
        )
        self.assertIn(
            launcher.HOST_GUI_AUTHORIZATION_ENV,
            launcher.gui_execution_authorization_error(
                "with-fcitx", True, {"PATH": "/usr/bin", "CI": "1"}
            ),
        )
        autonomy_host = {
            launcher.HOST_GUI_AUTHORIZATION_ENV: "1",
            launcher.HOST_GUI_AUTHORIZATION_SCOPE_ENV: launcher.PRIVATE_GUI_AUTONOMY_SCOPE,
        }
        self.assertIn(
            launcher.SINGLE_RUN_SCOPE,
            launcher.gui_execution_authorization_error(
                "with-fcitx", True, autonomy_host
            ),
        )
        single_host = {
            launcher.HOST_GUI_AUTHORIZATION_ENV: "1",
            launcher.HOST_GUI_AUTHORIZATION_SCOPE_ENV: launcher.SINGLE_RUN_SCOPE,
        }
        self.assertIsNone(launcher.gui_execution_authorization_error(
            "with-fcitx", True, single_host
        ))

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

    def test_offscreen_mode_is_explicit_and_excludes_native_options(self):
        parsed = launcher.parse_args([
            "--owned-base", "/tmp/example", "--offscreen", "--", "/bin/true",
        ])
        self.assertEqual(parsed.mode, "offscreen")
        with contextlib.redirect_stderr(io.StringIO()):
            with self.assertRaises(SystemExit):
                launcher.parse_args([
                    "--owned-base", "/tmp/example", "--offscreen",
                    "--human-concurrent-check", "--", "/bin/true",
                ])

    def test_offscreen_child_probe_fails_closed_without_manifest(self):
        probe = ROOT / "scripts" / "test" / "check-private-offscreen-environment.py"
        completed = subprocess.run(
            [sys.executable, str(probe)], env={"PATH": os.environ.get("PATH", "")},
            text=True, capture_output=True, check=False,
        )
        self.assertNotEqual(completed.returncode, 0)
        self.assertIn("manifest or token is absent", completed.stderr)

    def test_launcher_sigkill_cannot_orphan_owned_children(self):
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary) / "runs"
            process = subprocess.Popen(
                [
                    sys.executable, str(SCRIPT), "--owned-base", str(base),
                    "--offscreen", "--timeout", "30", "--", "/bin/sleep", "30",
                ],
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                env={
                    key: value for key, value in os.environ.items()
                    if key not in launcher.ACTIVE_HOST_GUI_KEYS
                    and key not in {
                        launcher.HOST_GUI_AUTHORIZATION_ENV,
                        launcher.HOST_GUI_AUTHORIZATION_SCOPE_ENV,
                    }
                },
            )
            owned: list[tuple[int, int, str]] = []
            owned_root: Path | None = None
            try:
                deadline = time.monotonic() + 8
                while time.monotonic() < deadline:
                    manifests = list(base.glob("*/isolation-manifest.json"))
                    children_file = Path(
                        f"/proc/{process.pid}/task/{process.pid}/children"
                    )
                    if manifests and children_file.exists():
                        child_pids = [
                            int(value) for value in
                            children_file.read_text(encoding="utf-8").split()
                        ]
                        try:
                            identities = [
                                (
                                    pid, launcher.process_start_ticks(pid),
                                    launcher.process_executable(pid),
                                )
                                for pid in child_pids
                            ]
                        except (FileNotFoundError, ProcessLookupError):
                            time.sleep(0.05)
                            continue
                        if {item[2] for item in identities} >= {
                            "dbus-daemon", "dbus-monitor", "sleep",
                        }:
                            owned = identities
                            manifest = json.loads(
                                manifests[0].read_text(encoding="utf-8")
                            )
                            owned_root = Path(manifest["ownedRoot"])
                            break
                    time.sleep(0.05)
                self.assertTrue(owned, "launcher did not start its owned children")
                process.kill()
                process.wait(timeout=3)
                deadline = time.monotonic() + 3
                while (any(Path(f"/proc/{pid}").exists() for pid, _, _ in owned)
                       and time.monotonic() < deadline):
                    time.sleep(0.05)
                self.assertFalse(
                    [pid for pid, _, _ in owned if Path(f"/proc/{pid}").exists()],
                    "owned children survived launcher SIGKILL",
                )
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait(timeout=3)
                if process.stdout:
                    process.stdout.close()
                for pid, ticks, executable in owned:
                    if launcher.process_identity_matches(pid, ticks, executable):
                        os.kill(pid, signal.SIGKILL)
                if owned_root and owned_root.exists():
                    self.assertEqual(owned_root.parent, Path("/tmp"))
                    self.assertTrue(
                        owned_root.name.startswith(f"lm-gui-{os.getuid()}-")
                    )
                    self.assertEqual(owned_root.stat().st_uid, os.getuid())
                    shutil.rmtree(owned_root)

    def test_ctest_registration_splits_gui_and_native_modes(self):
        cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        self.assertIn("option(LM_ENABLE_HUMAN_AUTHORIZED_GUI_TESTS", cmake)
        self.assertIn("--human-authorized-active-host", cmake)
        self.assertIn("set(LM_OFFSCREEN_LAUNCHER", cmake)
        self.assertIn("set(LM_GUI_ONLY_LAUNCHER", cmake)
        self.assertIn("set(LM_FCITX_LAUNCHER", cmake)
        self.assertIn("architecture-native-fcitx-isolated COMMAND ${LM_FCITX_LAUNCHER}", cmake)
        self.assertIn('LABELS "MUST_SERIAL;gui-private-no-ime"', cmake)
        self.assertIn('LABELS "MUST_SERIAL;ime-native-isolated"', cmake)
        direct_qgui_targets = {
            "design-lab-tests", "spelling-tests", "render-hardening-tests",
            "logic-hardening-tests", "formatting-tests", "design-safety-tests",
            "input-tests", "writer-link-domain-tests", "libreoffice-modern",
        }
        for name in (
            "design-lab", "spelling-safety", "render-hardening",
            "logic-hardening", "writer-formatting", "design-safety",
            "foundation-input", "writer-link-domain",
            "compiled-design-lab-smoke", "offscreen-isolation-safety",
        ):
            self.assertRegex(
                cmake,
                rf"add_test\(NAME {name} COMMAND \$\{{LM_OFFSCREEN_LAUNCHER\}}",
            )
        registrations = re.findall(
            r"add_test\(NAME ([\w-]+) COMMAND ([\s\S]*?)\n?[ \t]*\)", cmake
        )
        for name, command in registrations:
            target = re.search(r"\$<TARGET_FILE:([\w-]+)>", command)
            if target and target.group(1) in direct_qgui_targets:
                self.assertTrue(
                    any(wrapper in command for wrapper in (
                        "${LM_OFFSCREEN_LAUNCHER}",
                        "${LM_GUI_ONLY_LAUNCHER}",
                        "${LM_FCITX_LAUNCHER}",
                    )),
                    f"{name} launches QGui code outside private GUI isolation",
                )

    def test_tracked_gui_entry_scripts_delegate_to_owned_launcher(self):
        design = (ROOT / "scripts" / "run-design-lab.sh").read_text(encoding="utf-8")
        validation = (ROOT / "scripts" / "run-validation.sh").read_text(encoding="utf-8")
        smoke = (ROOT / "scripts" / "agent" / "run-core-smoke.py").read_text(
            encoding="utf-8"
        )
        self.assertIn("run-isolated-gui-tests.py", design)
        self.assertIn("--offscreen", design)
        self.assertIn("LM_GUI_TEST_HUMAN_AUTHORIZED", design)
        self.assertIn("LM_GUI_TEST_HUMAN_AUTH_SCOPE", design)
        self.assertIn("--human-authorized-active-host", design)
        self.assertIn("run-isolated-gui-tests.py", validation)
        self.assertIn("--gui-only", validation)
        self.assertIn("LM_GUI_TEST_HUMAN_AUTHORIZED", validation)
        self.assertIn("LM_GUI_TEST_HUMAN_AUTH_SCOPE", validation)
        self.assertIn("--human-authorized-active-host", validation)
        self.assertIn("LM_GUI_TEST_ISOLATION_MANIFEST", smoke)
        self.assertIn('"--pdeathsig", "SIGKILL"', smoke)
        self.assertNotIn("LM_SMOKE_GUI_ISOLATED", smoke)


if __name__ == "__main__":
    unittest.main()
