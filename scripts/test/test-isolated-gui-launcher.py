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

    def test_clean_environment_defaults_suite_evidence_and_preserves_overrides(self):
        temporary, root, environment = self.make_environment("offscreen")
        self.addCleanup(temporary.cleanup)
        evidence = root / "evidence"
        self.assertEqual(environment["LM_TEST_EVIDENCE"], str(evidence))
        self.assertEqual(environment["LM_DESIGN_EVIDENCE"], str(evidence / "design"))
        self.assertEqual(environment["LM_RENDER_EVIDENCE"], str(evidence / "render"))
        self.assertEqual(environment["LM_TABLE_EVIDENCE"], str(evidence / "table"))

        override_host = {
            "PATH": "/usr/bin",
            "LM_DESIGN_EVIDENCE": "/custom/design-out",
            "LM_RENDER_EVIDENCE": "/custom/render-out",
            "LM_TABLE_EVIDENCE": "/custom/table-out",
        }
        overridden = launcher.build_clean_environment(
            override_host, root, root / "runtime", root / "config",
            root / "data", root / "cache", root / "home", root / "profile",
            evidence, "offscreen",
        )
        self.assertEqual(overridden["LM_DESIGN_EVIDENCE"], "/custom/design-out")
        self.assertEqual(overridden["LM_RENDER_EVIDENCE"], "/custom/render-out")
        self.assertEqual(overridden["LM_TABLE_EVIDENCE"], "/custom/table-out")
        self.assertEqual(overridden["LM_TEST_EVIDENCE"], str(evidence))

    def test_suite_name_validation_rejects_traversal_and_invalid_chars(self):
        for valid in ("render-hardening", "writer_table.v1", "suite01", "a" * 128):
            self.assertEqual(launcher.validate_suite_name(valid), valid)
            parsed = launcher.parse_args([
                "--owned-base", "/tmp/example", "--offscreen",
                "--suite-name", valid, "--", "/bin/true",
            ])
            self.assertEqual(parsed.suite_name, valid)
        for invalid in (
            "", ".", "..", "../escape", "a/b", ".hidden", "a..b", "bad space",
            "a" * 129, "a" * 300,
        ):
            with self.assertRaises(ValueError, msg=f"should reject {invalid!r}"):
                launcher.validate_suite_name(invalid)
            with contextlib.redirect_stderr(io.StringIO()):
                with self.assertRaises(SystemExit, msg=f"CLI should reject {invalid!r}"):
                    launcher.parse_args([
                        "--owned-base", "/tmp/example", "--offscreen",
                        "--suite-name", invalid, "--", "/bin/true",
                    ])

    def test_owned_base_symlink_is_rejected_before_resolve(self):
        clean_env = {
            key: value for key, value in os.environ.items()
            if key not in launcher.ACTIVE_HOST_GUI_KEYS
            and key not in {
                launcher.HOST_GUI_AUTHORIZATION_ENV,
                launcher.HOST_GUI_AUTHORIZATION_SCOPE_ENV,
            }
        }
        with tempfile.TemporaryDirectory() as temporary:
            victim = Path(temporary) / "victim"
            victim.mkdir()
            link_base = Path(temporary) / "owned-link"
            link_base.symlink_to(victim)
            completed = subprocess.run(
                [
                    sys.executable, str(SCRIPT), "--owned-base", str(link_base),
                    "--suite-name", "escape-probe", "--offscreen", "--timeout", "5",
                    "--", "/bin/true",
                ],
                env=clean_env, capture_output=True, text=True, timeout=15,
            )
            self.assertNotEqual(completed.returncode, 0)
            self.assertIn("owned base must not be a symlink", completed.stderr)
            self.assertEqual(list(victim.iterdir()), [])

    def test_suite_name_routes_immutable_evidence_dirs_without_overwrite(self):
        clean_env = {
            key: value for key, value in os.environ.items()
            if key not in launcher.ACTIVE_HOST_GUI_KEYS
            and key not in {
                launcher.HOST_GUI_TEST_ENV if hasattr(launcher, "HOST_GUI_TEST_ENV") else "",
                launcher.HOST_GUI_AUTHORIZATION_ENV,
                launcher.HOST_GUI_AUTHORIZATION_SCOPE_ENV,
                "LM_DESIGN_EVIDENCE",
                "LM_RENDER_EVIDENCE",
                "LM_TABLE_EVIDENCE",
            }
        }
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary) / "isolated-gui"
            run_roots: list[Path] = []
            for idx in range(2):
                completed = subprocess.run(
                    [
                        sys.executable, str(SCRIPT), "--owned-base", str(base),
                        "--suite-name", "render-hardening", "--offscreen",
                        "--timeout", "10", "--", sys.executable, "-c",
                        (
                            "import os, pathlib; "
                            f"pathlib.Path(os.environ['LM_RENDER_EVIDENCE'], 'run-{idx}.txt').write_text('ok')"
                        ),
                    ],
                    env=clean_env, capture_output=True, text=True, timeout=20,
                )
                self.assertEqual(
                    completed.returncode, 0,
                    completed.stdout + completed.stderr,
                )
                report = json.loads(completed.stdout)
                self.assertEqual(report["suiteName"], "render-hardening")
                ev_root = Path(report["evidenceRoot"])
                self.assertEqual(ev_root.parent, (base / "render-hardening").resolve())
                self.assertTrue((ev_root / "isolation-manifest.json").is_file())
                self.assertTrue((ev_root / "result.json").is_file())
                self.assertTrue((ev_root / "evidence" / "render" / f"run-{idx}.txt").is_file())
                manifest = json.loads(
                    (ev_root / "isolation-manifest.json").read_text(encoding="utf-8")
                )
                self.assertEqual(manifest["suiteName"], "render-hardening")
                run_roots.append(ev_root)
            self.assertNotEqual(run_roots[0], run_roots[1])
            self.assertTrue((run_roots[0] / "evidence" / "render" / "run-0.txt").is_file())
            self.assertTrue((run_roots[1] / "evidence" / "render" / "run-1.txt").is_file())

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
        # Parse all live CMake targets, C++ QGui entrypoints, and CTest registrations.
        inv_script = ROOT / "scripts" / "test" / "verify-test-inventory.py"
        inv_spec = importlib.util.spec_from_file_location("lm_verify_inventory", inv_script)
        assert inv_spec and inv_spec.loader
        inv_mod = importlib.util.module_from_spec(inv_spec)
        sys.modules["lm_verify_inventory"] = inv_mod
        inv_spec.loader.exec_module(inv_mod)

        root_cmake = inv_mod._strip_cmake_comments(
            (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        )
        tests_cmake = inv_mod._strip_cmake_comments(
            (ROOT / "tests" / "CMakeLists.txt").read_text(encoding="utf-8")
        )
        helpers_cmake = inv_mod._strip_cmake_comments(
            (ROOT / "tests" / "cmake" / "LmTestHelpers.cmake").read_text(encoding="utf-8")
        )
        combined_cmake = "\n".join([root_cmake, tests_cmake, helpers_cmake])

        self.assertIn("add_subdirectory(tests)", root_cmake)
        self.assertIn("option(LM_ENABLE_HUMAN_AUTHORIZED_GUI_TESTS", combined_cmake)
        self.assertIn("--human-authorized-active-host", combined_cmake)
        self.assertIn("set(LM_OFFSCREEN_LAUNCHER", combined_cmake)
        self.assertIn("set(LM_GUI_ONLY_LAUNCHER", combined_cmake)
        self.assertIn("set(LM_FCITX_LAUNCHER", combined_cmake)
        self.assertNotIn("QT_QPA_PLATFORM=wayland", combined_cmake)

        # Structurally verify active (comment-stripped) LmTestHelpers.cmake rules.
        helper_errors, _helper_caps = inv_mod.validate_lm_test_helpers_cmake(ROOT)
        self.assertEqual(helper_errors, [], f"LmTestHelpers.cmake audit failed: {helper_errors}")

        cpp_files = inv_mod.scan_live_cpp_tests(ROOT)
        exes, ctests = inv_mod.parse_cmake_tests(ROOT)
        self.assertTrue(ctests, "no CTest registrations discovered")

        for exe_name, exe_info in sorted(exes.items()):
            self.assertEqual(
                exe_info.get("invalid_sources", []),
                [],
                f"Executable {exe_name} has unresolved or out-of-repo sources: "
                f"{exe_info.get('invalid_sources')}",
            )

        qgui_targets = inv_mod.collect_qgui_targets(exes, cpp_files, root=ROOT)

        native_fcitx_tests = set()
        gui_private_tests = set()
        for name, crec in ctests.items():
            target = crec["target"]
            mode = crec["mode"]
            launcher_mode = crec["launcher_mode"]
            labels = set(crec["labels"])

            if target in qgui_targets:
                self.assertIn(
                    launcher_mode,
                    {"--offscreen", "--gui-only", "--with-fcitx"},
                    f"{name} launches QGui target {target} outside private GUI isolation",
                )
                self.assertIn(
                    mode,
                    {"OFFSCREEN_PRIVATE", "WORKER_PRIVATE", "GUI_PRIVATE", "NATIVE_IME_PRIVATE"},
                    f"{name} must declare an isolated environment mode",
                )

            if launcher_mode == "--with-fcitx" or mode == "NATIVE_IME_PRIVATE":
                native_fcitx_tests.add(name)
                self.assertEqual(crec["processors"], 4, f"{name} must set PROCESSORS 4")
                self.assertEqual(
                    crec["resource_lock"], "lm_wayland_session",
                    f"{name} must set RESOURCE_LOCK lm_wayland_session",
                )
                self.assertIn("MUST_SERIAL", labels)
                self.assertIn("ime-native-isolated", labels)
                self.assertTrue(crec["require_fcitx_metrics"])

            if launcher_mode == "--gui-only" or mode == "GUI_PRIVATE":
                gui_private_tests.add(name)
                self.assertEqual(crec["processors"], 4, f"{name} must set PROCESSORS 4")
                self.assertEqual(
                    crec["resource_lock"], "lm_wayland_session",
                    f"{name} must set RESOURCE_LOCK lm_wayland_session",
                )
                self.assertIn("MUST_SERIAL", labels)
                self.assertIn("gui-private-no-ime", labels)

        self.assertEqual(native_fcitx_tests, {"architecture-native-fcitx-isolated"})
        self.assertTrue(gui_private_tests)
        self.assertNotIn("foundation-input", gui_private_tests)
        self.assertIn("offscreen-isolation-safety", ctests)
        self.assertEqual(ctests["offscreen-isolation-safety"]["launcher_mode"], "--offscreen")

    def test_lm_test_helpers_cmake_executes_fail_closed_in_cmake_script_mode(self):
        cmake_bin = shutil.which("cmake")
        self.assertIsNotNone(cmake_bin, "cmake is required to execute LmTestHelpers.cmake tests")
        helpers_path = (ROOT / "tests" / "cmake" / "LmTestHelpers.cmake").as_posix()

        def _unescape_field(val: str) -> str:
            return re.sub(
                r"\\([\\tn])",
                lambda m: {"\\": "\\", "t": "\t", "n": "\n"}[m.group(1)],
                val,
            )

        def _extract_names(tokens: list[str]) -> list[str]:
            names: list[str] = []
            idx = 0
            while idx < len(tokens):
                tok = tokens[idx]
                if tok == "DIRECTORY":
                    idx += 2
                    continue
                if tok in ("APPEND", "APPEND_STRING"):
                    idx += 1
                    continue
                names.append(tok)
                idx += 1
            return names

        def _replay_effective_test_props(args_log: str) -> dict[str, dict[str, str]]:
            effective: dict[str, dict[str, str]] = {}
            for raw_line in args_log.splitlines():
                if not raw_line:
                    continue
                fields = [_unescape_field(f) for f in raw_line.split("\t")]
                cmd = fields[0]
                call_args = fields[1:]
                if cmd == "set_tests_properties" and "PROPERTIES" in call_args:
                    p_idx = call_args.index("PROPERTIES")
                    names = _extract_names(call_args[:p_idx])
                    props = call_args[p_idx + 1 :]
                    for idx in range(0, len(props) - 1, 2):
                        k, v = props[idx], props[idx + 1]
                        for name in names:
                            effective.setdefault(name, {})[k] = v
                elif (
                    cmd == "set_property"
                    and len(call_args) >= 4
                    and call_args[0] == "TEST"
                    and "PROPERTY" in call_args
                ):
                    p_idx = call_args.index("PROPERTY")
                    if p_idx + 1 >= len(call_args):
                        continue
                    pre_prop = call_args[1:p_idx]
                    append_mode = "APPEND" in pre_prop
                    append_string_mode = "APPEND_STRING" in pre_prop
                    names = _extract_names(pre_prop)
                    prop_name = call_args[p_idx + 1]
                    prop_vals = call_args[p_idx + 2 :]
                    for name in names:
                        props_map = effective.setdefault(name, {})
                        if append_mode:
                            if prop_vals:
                                cur = props_map.get(prop_name, "")
                                joined = ";".join(prop_vals)
                                props_map[prop_name] = f"{cur};{joined}" if cur else joined
                        elif append_string_mode:
                            if prop_vals:
                                props_map[prop_name] = (
                                    props_map.get(prop_name, "") + "".join(prop_vals)
                                )
                        else:
                            props_map[prop_name] = ";".join(prop_vals)
            return effective

        def run_helper_script(body: str) -> tuple[int, str, str, dict[str, dict[str, str]]]:
            with tempfile.TemporaryDirectory() as temporary:
                tmp = Path(temporary)
                log_path = tmp / "emitted.log"
                args_log_path = tmp / "emitted_args.log"
                test_root = tmp / "ctest-root"
                script = tmp / "probe.cmake"
                harness = f"""
cmake_minimum_required(VERSION 3.24)
set(PROJECT_SOURCE_DIR "{ROOT.as_posix()}")
set(CMAKE_BINARY_DIR "{tmp.as_posix()}")
set(LM_TEST_ROOT "{test_root.as_posix()}")
set(LM_DESIGN_SOURCE_CPP "{(tmp / 'DesignLabSource.cpp').as_posix()}")
set(Python3_EXECUTABLE "{sys.executable}")
set(LM_OFFSCREEN_LAUNCHER "OFFSCREEN_LAUNCHER")
set(LM_GUI_ONLY_LAUNCHER "GUI_ONLY_LAUNCHER")
set(LM_FCITX_LAUNCHER "FCITX_LAUNCHER")
set(LOG_FILE "{log_path.as_posix()}")
set(ARGS_LOG_FILE "{args_log_path.as_posix()}")

function(qt_add_executable)
  file(APPEND "${{LOG_FILE}}" "qt_add_executable|${{ARGN}}\\n")
endfunction()
function(target_link_libraries)
  file(APPEND "${{LOG_FILE}}" "target_link_libraries|${{ARGN}}\\n")
endfunction()
function(target_compile_definitions)
endfunction()
function(add_dependencies)
endfunction()
function(set_target_properties)
  file(APPEND "${{LOG_FILE}}" "set_target_properties|${{ARGN}}\\n")
endfunction()
function(add_test)
  file(APPEND "${{LOG_FILE}}" "add_test|${{ARGN}}\\n")
endfunction()
function(set_tests_properties)
  file(APPEND "${{LOG_FILE}}" "set_tests_properties|${{ARGN}}\\n")
  set(_rec "set_tests_properties")
  if(ARGC GREATER 0)
    math(EXPR _last "${{ARGC}} - 1")
    foreach(_i RANGE 0 ${{_last}})
      set(_v "${{ARGV${{_i}}}}")
      string(REPLACE "\\\\" "\\\\\\\\" _v "${{_v}}")
      string(REPLACE "\\t" "\\\\t" _v "${{_v}}")
      string(REPLACE "\\n" "\\\\n" _v "${{_v}}")
      string(APPEND _rec "\\t${{_v}}")
    endforeach()
  endif()
  file(APPEND "${{ARGS_LOG_FILE}}" "${{_rec}}\\n")
endfunction()
function(set_property)
  if(ARGC GREATER 0 AND "${{ARGV0}}" STREQUAL "TEST")
    file(APPEND "${{LOG_FILE}}" "set_property|${{ARGN}}\\n")
    set(_rec "set_property")
    math(EXPR _last "${{ARGC}} - 1")
    foreach(_i RANGE 0 ${{_last}})
      set(_v "${{ARGV${{_i}}}}")
      string(REPLACE "\\\\" "\\\\\\\\" _v "${{_v}}")
      string(REPLACE "\\t" "\\\\t" _v "${{_v}}")
      string(REPLACE "\\n" "\\\\n" _v "${{_v}}")
      string(APPEND _rec "\\t${{_v}}")
    endforeach()
    file(APPEND "${{ARGS_LOG_FILE}}" "${{_rec}}\\n")
  else()
    _set_property(${{ARGN}})
  endif()
endfunction()

include("{helpers_path}")
{body}
"""
                script.write_text(harness, encoding="utf-8")
                completed = subprocess.run(
                    [cmake_bin, "-P", str(script)],
                    capture_output=True, text=True, timeout=15,
                )
                emitted = log_path.read_text(encoding="utf-8") if log_path.is_file() else ""
                args_log = (
                    args_log_path.read_text(encoding="utf-8")
                    if args_log_path.is_file()
                    else ""
                )
                effective_props = _replay_effective_test_props(args_log)
                return (
                    completed.returncode,
                    emitted,
                    completed.stdout + completed.stderr,
                    effective_props,
                )

        # Positive execution proof: GUI_PRIVATE, NATIVE_IME_PRIVATE, and NEEDS_QML tagging.
        rc, emitted, out, effective_props = run_helper_script("""
lm_add_test_executable(qml-probe-tests SOURCES QmlProbeTests.cpp NEEDS_QML)
lm_add_test_executable(qml-lib-probe-tests SOURCES QmlLibProbeTests.cpp LINKS lm_test_qml_support)
lm_add_test_executable(pure-probe-tests SOURCES PureProbeTests.cpp NO_BACKEND)

lm_register_ctest(
  NAME probe-gui
  TARGET qml-probe-tests
  MODE GUI_PRIVATE
  EVIDENCE_CLASS UI
  DOMAIN CLASSIC_CHROME
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 60
  CTEST_TIMEOUT 90)

lm_register_ctest(
  NAME architecture-native-fcitx-isolated
  TARGET qml-probe-tests
  MODE NATIVE_IME_PRIVATE
  EVIDENCE_CLASS CONFORMANCE
  DOMAIN INPUT_IME
  SCHEDULING MUST_SERIAL
  LAUNCHER_TIMEOUT 120
  CTEST_TIMEOUT 150
  REQUIRE_FCITX_METRICS)

lm_register_ctest(
  NAME probe-pure
  TARGET pure-probe-tests
  MODE PURE
  EVIDENCE_CLASS UNIT
  DOMAIN CORE_PROTOCOL
  SCHEDULING CAN_PARALLEL
  CTEST_TIMEOUT 20)
""")
        self.assertEqual(rc, 0, out)
        self.assertIn("set_target_properties|qml-probe-tests;PROPERTIES;LM_REQUIRES_GUI_ISOLATION;TRUE", emitted)
        self.assertIn("set_target_properties|qml-lib-probe-tests;PROPERTIES;LM_REQUIRES_GUI_ISOLATION;TRUE", emitted)
        self.assertIn("add_test|NAME;probe-gui;COMMAND;GUI_ONLY_LAUNCHER;--suite-name;probe-gui;--timeout;60;--", emitted)
        self.assertIn("set_tests_properties|probe-gui;PROPERTIES;PROCESSORS;4;RESOURCE_LOCK;lm_wayland_session", emitted)
        self.assertIn("set_tests_properties|probe-gui;PROPERTIES;LABELS;UI;GUI_PRIVATE;CLASSIC_CHROME;MUST_SERIAL;gui-private-no-ime", emitted)
        self.assertIn("add_test|NAME;architecture-native-fcitx-isolated;COMMAND;FCITX_LAUNCHER;--suite-name;architecture-native-fcitx-isolated;--timeout;120;--require-fcitx-metrics;--", emitted)
        self.assertIn("set_tests_properties|architecture-native-fcitx-isolated;PROPERTIES;PROCESSORS;4;RESOURCE_LOCK;lm_wayland_session", emitted)
        self.assertIn("set_tests_properties|architecture-native-fcitx-isolated;PROPERTIES;LABELS;CONFORMANCE;NATIVE_IME_PRIVATE;INPUT_IME;MUST_SERIAL;ime-native-isolated", emitted)

        # Final effective properties must survive any subsequent set_tests_properties / set_property override.
        for wayland_name in ("probe-gui", "architecture-native-fcitx-isolated"):
            self.assertEqual(
                effective_props.get(wayland_name, {}).get("PROCESSORS"),
                "4",
                f"{wayland_name} final effective PROCESSORS mismatch: {effective_props}",
            )
            self.assertEqual(
                effective_props.get(wayland_name, {}).get("RESOURCE_LOCK"),
                "lm_wayland_session",
                f"{wayland_name} final effective RESOURCE_LOCK mismatch: {effective_props}",
            )

        # Negative fail-closed execution probes.
        negative_cases = [
            ("needs_qml_in_pure", """
lm_add_test_executable(qml-pure-bad SOURCES QmlBad.cpp NEEDS_QML)
lm_register_ctest(NAME qml-pure-bad TARGET qml-pure-bad MODE PURE EVIDENCE_CLASS UI DOMAIN CLASSIC_CHROME SCHEDULING CAN_PARALLEL)
""", "LM_REQUIRES_GUI_ISOLATION"),
            ("qml_support_link_in_pure", """
lm_add_test_executable(qml-link-bad SOURCES QmlLinkBad.cpp LINKS lm_test_qml_support)
lm_register_ctest(NAME qml-link-bad TARGET qml-link-bad MODE PURE EVIDENCE_CLASS UI DOMAIN CLASSIC_CHROME SCHEDULING CAN_PARALLEL)
""", "LM_REQUIRES_GUI_ISOLATION"),
            ("gui_private_can_parallel", """
lm_add_test_executable(gui-par-bad SOURCES GuiPar.cpp NEEDS_QML)
lm_register_ctest(NAME gui-par-bad TARGET gui-par-bad MODE GUI_PRIVATE EVIDENCE_CLASS UI DOMAIN CLASSIC_CHROME SCHEDULING CAN_PARALLEL LAUNCHER_TIMEOUT 30 CTEST_TIMEOUT 60)
""", "MUST_SERIAL"),
            ("non_exclusive_native_ime", """
lm_add_test_executable(ime-bad SOURCES ImeBad.cpp NEEDS_QML)
lm_register_ctest(NAME sneaky-ime TARGET ime-bad MODE NATIVE_IME_PRIVATE EVIDENCE_CLASS CONFORMANCE DOMAIN INPUT_IME SCHEDULING MUST_SERIAL LAUNCHER_TIMEOUT 30 CTEST_TIMEOUT 60)
""", "exclusive"),
            ("ctest_timeout_equal_launcher", """
lm_add_test_executable(t-eq SOURCES T.cpp)
lm_register_ctest(NAME t-eq TARGET t-eq MODE OFFSCREEN_PRIVATE EVIDENCE_CLASS CONTRACT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL LAUNCHER_TIMEOUT 60 CTEST_TIMEOUT 60)
""", "strictly greater"),
            ("ctest_timeout_missing_non_pure", """
lm_add_test_executable(t-miss SOURCES T.cpp)
lm_register_ctest(NAME t-miss TARGET t-miss MODE OFFSCREEN_PRIVATE EVIDENCE_CLASS CONTRACT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL LAUNCHER_TIMEOUT 60)
""", "positive integer CTEST_TIMEOUT"),
            ("launcher_timeout_on_pure", """
lm_add_test_executable(t-pure SOURCES T.cpp NO_BACKEND)
lm_register_ctest(NAME t-pure TARGET t-pure MODE PURE EVIDENCE_CLASS UNIT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL LAUNCHER_TIMEOUT 30)
""", "MODE PURE must not specify LAUNCHER_TIMEOUT"),
            ("launcher_timeout_empty_on_pure", """
lm_add_test_executable(t-pure-empty-l SOURCES T.cpp NO_BACKEND)
lm_register_ctest(NAME t-pure-empty-l TARGET t-pure-empty-l MODE PURE EVIDENCE_CLASS UNIT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL LAUNCHER_TIMEOUT "")
""", "MODE PURE must not specify LAUNCHER_TIMEOUT"),
            ("ctest_timeout_empty_on_pure", """
lm_add_test_executable(t-pure-empty-c SOURCES T.cpp NO_BACKEND)
lm_register_ctest(NAME t-pure-empty-c TARGET t-pure-empty-c MODE PURE EVIDENCE_CLASS UNIT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL CTEST_TIMEOUT "")
""", "CTEST_TIMEOUT must be a positive integer"),
            ("launcher_timeout_empty_non_pure", """
lm_add_test_executable(t-off-empty-l SOURCES T.cpp)
lm_register_ctest(NAME t-off-empty-l TARGET t-off-empty-l MODE OFFSCREEN_PRIVATE EVIDENCE_CLASS CONTRACT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL LAUNCHER_TIMEOUT "" CTEST_TIMEOUT 60)
""", "positive integer LAUNCHER_TIMEOUT"),
            ("ctest_timeout_empty_non_pure", """
lm_add_test_executable(t-off-empty-c SOURCES T.cpp)
lm_register_ctest(NAME t-off-empty-c TARGET t-off-empty-c MODE OFFSCREEN_PRIVATE EVIDENCE_CLASS CONTRACT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL LAUNCHER_TIMEOUT 30 CTEST_TIMEOUT "")
""", "positive integer CTEST_TIMEOUT"),
            ("missing_keyword_value_ctest", """
lm_add_test_executable(t-miss-kw SOURCES T.cpp NO_BACKEND)
lm_register_ctest(NAME t-miss-kw TARGET t-miss-kw MODE PURE EVIDENCE_CLASS UNIT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL CTEST_TIMEOUT)
""", "keywords missing values"),
            ("missing_keyword_value_add_exe", """
lm_add_test_executable(t-miss-exe SOURCES T.cpp LINKS)
""", "keywords missing values"),
            ("invalid_name_traversal", """
lm_add_test_executable(t-badname SOURCES T.cpp NO_BACKEND)
lm_register_ctest(NAME ../escape TARGET t-badname MODE PURE EVIDENCE_CLASS UNIT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL)
""", "NAME must match"),
            ("invalid_name_overlong", f"""
lm_add_test_executable(t-long SOURCES T.cpp NO_BACKEND)
lm_register_ctest(NAME {'a' * 129} TARGET t-long MODE PURE EVIDENCE_CLASS UNIT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL)
""", "NAME must match"),
        ]
        for label, snippet, expected_msg in negative_cases:
            with self.subTest(case=label):
                rc_neg, _emitted_neg, out_neg, _eff_neg = run_helper_script(snippet)
                self.assertNotEqual(rc_neg, 0, f"{label} unexpectedly succeeded")
                normalized_out = re.sub(r"\s+", " ", out_neg)
                self.assertIn(expected_msg, normalized_out, f"{label} stderr: {out_neg}")

    def test_namespaced_qtest_main_and_included_cmake_base_dir_enforcement(self):
        inv_script = ROOT / "scripts" / "test" / "verify-test-inventory.py"
        inv_spec = importlib.util.spec_from_file_location("lm_verify_inventory", inv_script)
        assert inv_spec and inv_spec.loader
        inv_mod = importlib.util.module_from_spec(inv_spec)
        sys.modules["lm_verify_inventory"] = inv_mod
        inv_spec.loader.exec_module(inv_mod)

        with tempfile.TemporaryDirectory() as temporary:
            tmp = Path(temporary)
            (tmp / "tests" / "cmake").mkdir(parents=True)
            (tmp / "tests" / "writer").mkdir(parents=True)
            (tmp / "tests" / "inventory").mkdir(parents=True)
            shutil.copy2(
                ROOT / "tests" / "cmake" / "LmTestHelpers.cmake",
                tmp / "tests" / "cmake" / "LmTestHelpers.cmake",
            )
            (tmp / "CMakeLists.txt").write_text(
                "add_subdirectory(tests)\n", encoding="utf-8"
            )
            (tmp / "tests" / "CMakeLists.txt").write_text(
                'include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/LmTestHelpers.cmake")\n'
                'include(cmake/WriterSuites.cmake)\n',
                encoding="utf-8",
            )
            (tmp / "tests" / "cmake" / "WriterSuites.cmake").write_text(
                """
lm_add_test_executable(ns-gui-probe-tests
  SOURCES writer/NsGuiProbeTests.cpp)
lm_register_ctest(
  NAME ns-gui-probe-pure
  TARGET ns-gui-probe-tests
  MODE PURE
  EVIDENCE_CLASS UNIT
  DOMAIN WRITER_DOMAIN_STATE
  SCHEDULING CAN_PARALLEL)

lm_add_test_executable(pure-included-tests
  SOURCES writer/PureIncludedTests.cpp)
lm_register_ctest(
  NAME pure-included
  TARGET pure-included-tests
  MODE PURE
  EVIDENCE_CLASS UNIT
  DOMAIN WRITER_DOMAIN_STATE
  SCHEDULING CAN_PARALLEL)
""",
                encoding="utf-8",
            )
            (tmp / "tests" / "writer" / "NsGuiProbeTests.cpp").write_text(
                """
#include <QtTest>
namespace lm::tests {
class NsGuiProbeTests : public QObject {
  Q_OBJECT
private slots:
  void ping() {}
};
} // namespace lm::tests
QTEST_MAIN(lm::tests::NsGuiProbeTests)
""",
                encoding="utf-8",
            )
            (tmp / "tests" / "writer" / "PureIncludedTests.cpp").write_text(
                """
#include <QtTest>
namespace lm::tests {
class PureIncludedTests : public QObject {
  Q_OBJECT
private slots:
  void purePing() {}
};
} // namespace lm::tests
QTEST_GUILESS_MAIN(lm::tests::PureIncludedTests)
""",
                encoding="utf-8",
            )
            inv_path = tmp / "tests" / "inventory" / "pre-split-inventory.json"
            map_path = tmp / "tests" / "inventory" / "migration-map.json"
            inv_path.write_text(json.dumps({"test_slots": []}), encoding="utf-8")
            map_path.write_text(json.dumps({"entries": []}), encoding="utf-8")

            cpp_files = inv_mod.scan_live_cpp_tests(tmp)
            exes, _ctests = inv_mod.parse_cmake_tests(tmp)
            qgui_targets = inv_mod.collect_qgui_targets(exes, cpp_files, root=tmp)

            # include(cmake/WriterSuites.cmake) must preserve caller base_dir (tests/), not tests/cmake/
            self.assertEqual(
                exes["ns-gui-probe-tests"]["sources"],
                ["tests/writer/NsGuiProbeTests.cpp"],
            )
            self.assertEqual(
                exes["pure-included-tests"]["sources"],
                ["tests/writer/PureIncludedTests.cpp"],
            )

            # Namespace-qualified QTEST_MAIN(lm::tests::NsGuiProbeTests) must resolve entry_class and uses_qgui
            ns_info = cpp_files["tests/writer/NsGuiProbeTests.cpp"]
            self.assertEqual(ns_info.entry_class, "NsGuiProbeTests")
            self.assertTrue(ns_info.uses_qgui)
            self.assertIn("ns-gui-probe-tests", qgui_targets)

            pure_info = cpp_files["tests/writer/PureIncludedTests.cpp"]
            self.assertEqual(pure_info.entry_class, "PureIncludedTests")
            self.assertFalse(pure_info.uses_qgui)
            self.assertNotIn("pure-included-tests", qgui_targets)

            report = inv_mod.verify_inventory(
                tmp, inv_path, map_path, strict_normal_fault=True
            )
            self.assertEqual(report["status"], "FAIL")
            self.assertTrue(
                any(
                    "QGui target ns-gui-probe-tests must not run in PURE mode" in err
                    for err in report["errors"]
                ),
                report["errors"],
            )

    def test_cmake_list_dir_dotdot_sources_and_auto_main_qgui_pure_enforcement(self):
        inv_script = ROOT / "scripts" / "test" / "verify-test-inventory.py"
        inv_spec = importlib.util.spec_from_file_location("lm_verify_inventory", inv_script)
        assert inv_spec and inv_spec.loader
        inv_mod = importlib.util.module_from_spec(inv_spec)
        sys.modules["lm_verify_inventory"] = inv_mod
        inv_spec.loader.exec_module(inv_mod)

        with tempfile.TemporaryDirectory() as temporary:
            tmp = Path(temporary)
            (tmp / "tests" / "cmake").mkdir(parents=True)
            (tmp / "tests" / "writer").mkdir(parents=True)
            (tmp / "tests" / "support").mkdir(parents=True)
            (tmp / "tests" / "sub").mkdir(parents=True)
            (tmp / "tests" / "inventory").mkdir(parents=True)
            shutil.copy2(
                ROOT / "tests" / "cmake" / "LmTestHelpers.cmake",
                tmp / "tests" / "cmake" / "LmTestHelpers.cmake",
            )
            (tmp / "CMakeLists.txt").write_text(
                "add_subdirectory(tests)\n", encoding="utf-8"
            )
            (tmp / "tests" / "CMakeLists.txt").write_text(
                'include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/LmTestHelpers.cmake")\n'
                'set(PARENT_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")\n'
                'include(cmake/WriterSuites.cmake)\n'
                "add_subdirectory(sub)\n"
                "lm_add_test_executable(dotdot-gui-tests SOURCES writer/../writer/AutoMainGuiTests.cpp)\n"
                "lm_register_ctest(NAME dotdot-gui-pure TARGET dotdot-gui-tests MODE PURE "
                "EVIDENCE_CLASS UNIT DOMAIN WRITER_DOMAIN_STATE SCHEDULING CAN_PARALLEL)\n"
                "lm_add_test_executable(no-main-qgui-tests SOURCES ../tests/writer/NoMainQguiTests.cpp)\n"
                "lm_register_ctest(NAME no-main-qgui-pure TARGET no-main-qgui-tests MODE PURE "
                "EVIDENCE_CLASS UNIT DOMAIN WRITER_DOMAIN_STATE SCHEDULING CAN_PARALLEL)\n"
                "lm_add_test_executable(escape-root-tests SOURCES ../../outside.cpp)\n"
                "lm_register_ctest(NAME escape-root-pure TARGET escape-root-tests MODE PURE "
                "EVIDENCE_CLASS UNIT DOMAIN WRITER_DOMAIN_STATE SCHEDULING CAN_PARALLEL)\n"
                'lm_add_test_executable(undef-var-tests SOURCES "${UNDEFINED_DIR}/QguiEscapeTests.cpp")\n'
                "lm_register_ctest(NAME undef-var-pure TARGET undef-var-tests MODE PURE "
                "EVIDENCE_CLASS UNIT DOMAIN WRITER_DOMAIN_STATE SCHEDULING CAN_PARALLEL)\n"
                "lm_add_test_executable(root-gui-escape-tests SOURCES ../RootGuiEscapeTests.cpp)\n"
                "lm_register_ctest(NAME root-gui-escape-pure TARGET root-gui-escape-tests MODE PURE "
                "EVIDENCE_CLASS UNIT DOMAIN WRITER_DOMAIN_STATE SCHEDULING CAN_PARALLEL)\n"
                "lm_add_test_executable(support-gui-escape-tests SOURCES support/SneakyGui.cpp)\n"
                "lm_register_ctest(NAME support-gui-escape-pure TARGET support-gui-escape-tests MODE PURE "
                "EVIDENCE_CLASS UNIT DOMAIN WRITER_DOMAIN_STATE SCHEDULING CAN_PARALLEL)\n"
                "lm_add_test_executable(target-sources-gui-tests SOURCES writer/PureStubTests.cpp)\n"
                "target_sources(target-sources-gui-tests PRIVATE writer/ListDirGuiTests.cpp)\n"
                "lm_register_ctest(NAME target-sources-gui-pure TARGET target-sources-gui-tests MODE PURE "
                "EVIDENCE_CLASS UNIT DOMAIN WRITER_DOMAIN_STATE SCHEDULING CAN_PARALLEL)\n"
                "lm_add_test_executable(header-gui-escape-tests SOURCES writer/HeaderGuiConsumerTests.cpp)\n"
                "lm_register_ctest(NAME header-gui-escape-pure TARGET header-gui-escape-tests MODE PURE "
                "EVIDENCE_CLASS UNIT DOMAIN WRITER_DOMAIN_STATE SCHEDULING CAN_PARALLEL)\n",
                encoding="utf-8",
            )
            (tmp / "tests" / "cmake" / "WriterSuites.cmake").write_text(
                'lm_add_test_executable(list-dir-gui-tests\n'
                '  SOURCES "${CMAKE_CURRENT_LIST_DIR}/../writer/ListDirGuiTests.cpp")\n'
                "lm_register_ctest(NAME list-dir-gui-pure TARGET list-dir-gui-tests MODE PURE "
                "EVIDENCE_CLASS UNIT DOMAIN WRITER_DOMAIN_STATE SCHEDULING CAN_PARALLEL)\n",
                encoding="utf-8",
            )
            (tmp / "tests" / "sub" / "CMakeLists.txt").write_text(
                'lm_add_test_executable(subdir-parent-var-tests\n'
                '  SOURCES "${PARENT_TESTS_DIR}/writer/ListDirGuiTests.cpp")\n'
                "lm_register_ctest(NAME subdir-parent-var-pure TARGET subdir-parent-var-tests MODE PURE "
                "EVIDENCE_CLASS UNIT DOMAIN WRITER_DOMAIN_STATE SCHEDULING CAN_PARALLEL)\n",
                encoding="utf-8",
            )
            (tmp / "RootGuiEscapeTests.cpp").write_text(
                "#include <QtTest>\n"
                "class RootGuiEscapeTests : public QObject { Q_OBJECT private slots: void ping() {} };\n"
                "QTEST_MAIN(RootGuiEscapeTests)\n",
                encoding="utf-8",
            )
            (tmp / "tests" / "support" / "SneakyGui.cpp").write_text(
                "#include <QGuiApplication>\n"
                "void sneakyClipboard() { (void)QGuiApplication::clipboard(); }\n",
                encoding="utf-8",
            )
            (tmp / "tests" / "writer" / "PureStubTests.cpp").write_text(
                "#include <QtTest>\n"
                "class PureStubTests : public QObject { Q_OBJECT private slots: void ok() {} };\n"
                "QTEST_GUILESS_MAIN(PureStubTests)\n",
                encoding="utf-8",
            )
            (tmp / "tests" / "writer" / "LocalGuiHeader.h").write_text(
                "#pragma once\n"
                "#include <QGuiApplication>\n"
                "inline void touchGuiFromHeader() { (void)QGuiApplication::clipboard(); }\n",
                encoding="utf-8",
            )
            (tmp / "tests" / "writer" / "HeaderGuiConsumerTests.cpp").write_text(
                '#include <QtTest>\n'
                '#include "LocalGuiHeader.h"\n'
                "class HeaderGuiConsumerTests : public QObject {\n"
                "  Q_OBJECT\n"
                "private slots:\n"
                "  void run() { touchGuiFromHeader(); }\n"
                "};\n"
                "QTEST_GUILESS_MAIN(HeaderGuiConsumerTests)\n",
                encoding="utf-8",
            )
            (tmp / "tests" / "writer" / "ListDirGuiTests.cpp").write_text(
                "#include <QtTest>\n"
                "namespace lm::tests {\n"
                "class ListDirGuiTests : public QObject {\n"
                "  Q_OBJECT\n"
                "private slots:\n"
                "  void ping() {}\n"
                "};\n"
                "}\n"
                "QTEST_MAIN( :: lm::tests::ListDirGuiTests )\n",
                encoding="utf-8",
            )
            (tmp / "tests" / "writer" / "AutoMainGuiTests.cpp").write_text(
                "#include <QGuiApplication>\n"
                "#include <QtTest>\n"
                "class AutoMainGuiTests : public QObject {\n"
                "  Q_OBJECT\n"
                "private slots:\n"
                "  void ping() {}\n"
                "};\n"
                "auto main(int argc, char **argv) -> int {\n"
                "  QGuiApplication app(argc, argv);\n"
                "  AutoMainGuiTests tc;\n"
                "  return QTest::qExec(&tc, argc, argv);\n"
                "}\n",
                encoding="utf-8",
            )
            (tmp / "tests" / "writer" / "NoMainQguiTests.cpp").write_text(
                "#include <QGuiApplication>\n"
                "void helperUsingGui() { (void)QGuiApplication::clipboard(); }\n",
                encoding="utf-8",
            )
            inv_path = tmp / "tests" / "inventory" / "pre-split-inventory.json"
            map_path = tmp / "tests" / "inventory" / "migration-map.json"
            inv_path.write_text(json.dumps({"test_slots": []}), encoding="utf-8")
            map_path.write_text(json.dumps({"entries": []}), encoding="utf-8")

            cpp_files = inv_mod.scan_live_cpp_tests(tmp)
            exes, _ctests = inv_mod.parse_cmake_tests(tmp)
            qgui_targets = inv_mod.collect_qgui_targets(exes, cpp_files, root=tmp)

            self.assertEqual(
                exes["list-dir-gui-tests"]["sources"],
                ["tests/writer/ListDirGuiTests.cpp"],
            )
            self.assertEqual(
                exes["dotdot-gui-tests"]["sources"],
                ["tests/writer/AutoMainGuiTests.cpp"],
            )
            self.assertEqual(
                exes["no-main-qgui-tests"]["sources"],
                ["tests/writer/NoMainQguiTests.cpp"],
            )
            self.assertEqual(
                exes["subdir-parent-var-tests"]["sources"],
                ["tests/writer/ListDirGuiTests.cpp"],
            )
            self.assertEqual(exes["escape-root-tests"]["sources"], [])
            self.assertEqual(
                exes["escape-root-tests"]["invalid_sources"],
                ["../../outside.cpp"],
            )
            self.assertEqual(
                exes["undef-var-tests"]["invalid_sources"],
                ["${UNDEFINED_DIR}/QguiEscapeTests.cpp"],
            )
            self.assertEqual(
                exes["target-sources-gui-tests"]["sources"],
                ["tests/writer/PureStubTests.cpp", "tests/writer/ListDirGuiTests.cpp"],
            )

            self.assertEqual(
                cpp_files["tests/writer/ListDirGuiTests.cpp"].entry_class,
                "ListDirGuiTests",
            )
            auto_info = cpp_files["tests/writer/AutoMainGuiTests.cpp"]
            self.assertEqual(auto_info.entry_macro, "custom_main")
            self.assertEqual(auto_info.entry_class, "AutoMainGuiTests")
            self.assertTrue(auto_info.uses_qgui)
            self.assertTrue(cpp_files["tests/writer/NoMainQguiTests.cpp"].uses_qgui)
            self.assertTrue(
                {
                    "list-dir-gui-tests",
                    "dotdot-gui-tests",
                    "no-main-qgui-tests",
                    "escape-root-tests",
                    "undef-var-tests",
                    "root-gui-escape-tests",
                    "support-gui-escape-tests",
                    "target-sources-gui-tests",
                    "header-gui-escape-tests",
                    "subdir-parent-var-tests",
                }
                <= qgui_targets
            )

            report = inv_mod.verify_inventory(
                tmp, inv_path, map_path, strict_normal_fault=True
            )
            self.assertEqual(report["status"], "FAIL")
            joined = "\n".join(report["errors"])
            self.assertIn("Executable escape-root-tests", joined)
            self.assertIn("../../outside.cpp", joined)
            self.assertIn("Executable undef-var-tests", joined)
            self.assertIn("${UNDEFINED_DIR}/QguiEscapeTests.cpp", joined)
            for tgt in (
                "list-dir-gui-tests",
                "dotdot-gui-tests",
                "no-main-qgui-tests",
                "escape-root-tests",
                "undef-var-tests",
                "root-gui-escape-tests",
                "support-gui-escape-tests",
                "target-sources-gui-tests",
                "header-gui-escape-tests",
                "subdir-parent-var-tests",
            ):
                self.assertIn(f"QGui target {tgt} must not run in PURE mode", joined)

    def test_default_brace_arg_ctor_init_header_and_lifecycle_fault_taint(self):
        inv_script = ROOT / "scripts" / "test" / "verify-test-inventory.py"
        inv_spec = importlib.util.spec_from_file_location("lm_verify_inventory", inv_script)
        assert inv_spec and inv_spec.loader
        inv_mod = importlib.util.module_from_spec(inv_spec)
        sys.modules["lm_verify_inventory"] = inv_mod
        inv_spec.loader.exec_module(inv_mod)

        with tempfile.TemporaryDirectory() as temporary:
            tmp = Path(temporary)
            (tmp / "tests" / "cmake").mkdir(parents=True)
            (tmp / "tests" / "inventory").mkdir(parents=True)
            shutil.copy2(
                ROOT / "tests" / "cmake" / "LmTestHelpers.cmake",
                tmp / "tests" / "cmake" / "LmTestHelpers.cmake",
            )
            (tmp / "CMakeLists.txt").write_text("add_subdirectory(tests)\n", encoding="utf-8")
            (tmp / "tests" / "CMakeLists.txt").write_text(
                'include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/LmTestHelpers.cmake")\n'
                "lm_add_test_executable(contract-fault-probe-tests "
                "SOURCES ContractFaultProbeTests.cpp ProbeFaultHelper.h)\n"
                "lm_register_ctest(NAME contract-fault-probe TARGET contract-fault-probe-tests "
                "CASES defaultArgSlot ctorInitSlot outOfLineCtorSlot headerHelperSlot slotHelperDefaultParen cleanSlot "
                "MODE WORKER_PRIVATE EVIDENCE_CLASS CONTRACT DOMAIN WRITER_PROOFREADING "
                "SCHEDULING CAN_PARALLEL LAUNCHER_TIMEOUT 30 CTEST_TIMEOUT 60)\n"
                "lm_add_test_executable(raw-string-clean-tests SOURCES RawStringCleanTests.cpp)\n"
                "lm_register_ctest(NAME raw-string-clean TARGET raw-string-clean-tests "
                "MODE WORKER_PRIVATE EVIDENCE_CLASS CONTRACT DOMAIN WRITER_PROOFREADING "
                "SCHEDULING CAN_PARALLEL LAUNCHER_TIMEOUT 30 CTEST_TIMEOUT 60)\n",
                encoding="utf-8",
            )
            (tmp / "tests" / "ProbeFaultHelper.h").write_text(
                "#pragma once\n"
                "inline void headerPauseHelper(int pid) { ::kill(pid, SIGSTOP); }\n",
                encoding="utf-8",
            )
            (tmp / "tests" / "RawStringCleanTests.cpp").write_text(
                "#include <QtTest>\n"
                "static void headerPauseHelper(int) {}\n"
                "class RawStringCleanTests : public QObject {\n"
                "  Q_OBJECT\n"
                "private slots:\n"
                "  void cleanRawStringSlot() {\n"
                '    const char *doc = R"RAW(\n'
                '#include "ProbeFaultHelper.h"\n'
                ')RAW";\n'
                "    (void)doc;\n"
                "    headerPauseHelper(1);\n"
                "  }\n"
                "};\n"
                "QTEST_GUILESS_MAIN(RawStringCleanTests)\n",
                encoding="utf-8",
            )
            (tmp / "tests" / "ContractFaultProbeTests.cpp").write_text(
                '#include <QtTest>\n'
                '#include "ProbeFaultHelper.h"\n'
                "static void freeDefaultArgFault(const QString &tag = {}) {\n"
                "  (void)tag;\n"
                "  ::kill(1, SIGKILL);\n"
                "}\n"
                "struct InlineBraceGuard {\n"
                "  int pid_;\n"
                "  explicit InlineBraceGuard(int pid) : pid_{pid} { ::kill(pid_, SIGSTOP); }\n"
                "};\n"
                "struct OutOfLineBraceGuard {\n"
                "  int pid_;\n"
                "  explicit OutOfLineBraceGuard(int pid);\n"
                "};\n"
                "OutOfLineBraceGuard::OutOfLineBraceGuard(int pid) : pid_{pid} {\n"
                "  ::kill(pid_, SIGSTOP);\n"
                "}\n"
                "class ContractFaultProbeTests : public QObject {\n"
                "  Q_OBJECT\n"
                "  void memberDefaultArgFault(const QString &tag = {}) {\n"
                "    (void)tag;\n"
                "    freeDefaultArgFault();\n"
                "  }\n"
                "private slots:\n"
                "  void cleanup() { ::kill(1, SIGSTOP); }\n"
                "  // see defaultArgSlot() before declaration\n"
                "  void defaultArgSlot() { memberDefaultArgFault(); }\n"
                "  void ctorInitSlot() { InlineBraceGuard guard{1}; (void)guard; }\n"
                "  void outOfLineCtorSlot() { OutOfLineBraceGuard guard{1}; (void)guard; }\n"
                "  void headerHelperSlot() { headerPauseHelper(1); }\n"
                "  void nestedParenSlotHelper(const QString &s = QString()) { (void)s; ::kill(1, SIGSTOP); }\n"
                "  void slotHelperDefaultParen() { nestedParenSlotHelper(); }\n"
                "  void cleanSlot() {}\n"
                "};\n"
                "QTEST_GUILESS_MAIN(ContractFaultProbeTests)\n",
                encoding="utf-8",
            )
            inv_path = tmp / "tests" / "inventory" / "pre-split-inventory.json"
            map_path = tmp / "tests" / "inventory" / "migration-map.json"
            inv_path.write_text(json.dumps({"test_slots": []}), encoding="utf-8")
            map_path.write_text(json.dumps({"entries": []}), encoding="utf-8")

            cpp_files = inv_mod.scan_live_cpp_tests(tmp)
            pinfo = cpp_files["tests/ContractFaultProbeTests.cpp"]
            slot_by_name = {s.name: s for s in pinfo.test_slots}
            # Reviewer 2 Finding 3: comment mentioning defaultArgSlot() must not shift line up
            self.assertEqual(slot_by_name["defaultArgSlot"].line, 27)

            report = inv_mod.verify_inventory(
                tmp, inv_path, map_path, strict_normal_fault=True
            )
            self.assertEqual(report["status"], "FAIL")
            contract_errs = [
                e for e in report["errors"] if "CTest contract-fault-probe (CONTRACT):" in e
            ]
            self.assertEqual(len(contract_errs), 1, report["errors"])
            err_msg = contract_errs[0]
            for expected_slot in (
                ":defaultArgSlot",
                ":ctorInitSlot",
                ":outOfLineCtorSlot",
                ":headerHelperSlot",
                ":slotHelperDefaultParen",
                ":cleanup",
            ):
                self.assertIn(expected_slot, err_msg)
            self.assertNotIn(":cleanSlot", err_msg)
            # Raw-string literal containing #include "ProbeFaultHelper.h" must not false-positive
            self.assertFalse(
                any("raw-string-clean" in e for e in report["errors"]),
                report["errors"],
            )

    def test_non_dictionary_conditional_ctest_and_set_property_override_enforcement(self):
        inv_script = ROOT / "scripts" / "test" / "verify-test-inventory.py"
        inv_spec = importlib.util.spec_from_file_location("lm_verify_inventory", inv_script)
        assert inv_spec and inv_spec.loader
        inv_mod = importlib.util.module_from_spec(inv_spec)
        sys.modules["lm_verify_inventory"] = inv_mod
        inv_spec.loader.exec_module(inv_mod)

        with tempfile.TemporaryDirectory() as temporary:
            tmp = Path(temporary)
            (tmp / "tests" / "cmake").mkdir(parents=True)
            (tmp / "tests" / "inventory").mkdir(parents=True)
            shutil.copy2(
                ROOT / "tests" / "cmake" / "LmTestHelpers.cmake",
                tmp / "tests" / "cmake" / "LmTestHelpers.cmake",
            )
            (tmp / "CMakeLists.txt").write_text("add_subdirectory(tests)\n", encoding="utf-8")
            (tmp / "tests" / "CMakeLists.txt").write_text(
                'include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/LmTestHelpers.cmake")\n'
                'option(LM_ENABLE_HUMAN_AUTHORIZED_GUI_TESTS "Human auth" OFF)\n'
                "set(ENABLE_OPT_SUITE OFF)\n"
                "lm_add_test_executable(cond-probe-tests SOURCES CondProbeTests.cpp)\n"
                "lm_add_test_executable(opt-off-rogue-gui SOURCES RogueOptGuiTests.cpp)\n"
                "if(LM_ENABLE_HUMAN_AUTHORIZED_GUI_TESTS)\n"
                "  lm_register_ctest(NAME opt-off-ctest TARGET cond-probe-tests CASES slotOptOff "
                "MODE PURE EVIDENCE_CLASS UNIT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL)\n"
                "  lm_register_ctest(NAME opt-off-rogue-pure TARGET opt-off-rogue-gui "
                "MODE PURE EVIDENCE_CLASS UNIT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL)\n"
                "else()\n"
                "  lm_register_ctest(NAME opt-off-else-ctest TARGET cond-probe-tests CASES slotOptElse "
                "MODE PURE EVIDENCE_CLASS UNIT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL)\n"
                "endif()\n"
                "if(LM_SOME_UNSET_FLAG)\n"
                "  lm_register_ctest(NAME unset-flag-ctest TARGET cond-probe-tests CASES slotUnset "
                "MODE PURE EVIDENCE_CLASS UNIT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL)\n"
                "endif()\n"
                "if(ENABLE_OPT_SUITE)\n"
                "  lm_register_ctest(NAME set-off-ctest TARGET cond-probe-tests CASES slotSetOff "
                "MODE PURE EVIDENCE_CLASS UNIT DOMAIN CORE_PROTOCOL SCHEDULING CAN_PARALLEL)\n"
                "endif()\n"
                "if(LM_TEST_DICTIONARY_EXTENSION)\n"
                "  lm_register_ctest(NAME dict-ctest TARGET cond-probe-tests CASES slotDict "
                "MODE PURE EVIDENCE_CLASS UNIT DOMAIN WRITER_PROOFREADING SCHEDULING CAN_PARALLEL)\n"
                "endif()\n"
                "if(NOT LM_TEST_DICTIONARY_EXTENSION)\n"
                "  lm_register_ctest(NAME dict-not-ctest TARGET cond-probe-tests CASES slotDictNot "
                "MODE PURE EVIDENCE_CLASS UNIT DOMAIN WRITER_PROOFREADING SCHEDULING CAN_PARALLEL)\n"
                "endif()\n"
                "if(LM_TEST_DICTIONARY_EXTENSION AND SOME_OTHER_UNSET)\n"
                "  lm_register_ctest(NAME dict-compound-ctest TARGET cond-probe-tests CASES slotDictCompound "
                "MODE PURE EVIDENCE_CLASS UNIT DOMAIN WRITER_PROOFREADING SCHEDULING CAN_PARALLEL)\n"
                "endif()\n"
                "lm_register_ctest(NAME wayland-override-ctest TARGET cond-probe-tests CASES slotGui "
                "MODE GUI_PRIVATE EVIDENCE_CLASS UI DOMAIN CLASSIC_CHROME SCHEDULING MUST_SERIAL "
                "LAUNCHER_TIMEOUT 30 CTEST_TIMEOUT 60)\n"
                "set_property(TEST wayland-override-ctest PROPERTY PROCESSORS 1)\n"
                'set_property(TEST wayland-override-ctest PROPERTY RESOURCE_LOCK "")\n',
                encoding="utf-8",
            )
            (tmp / "tests" / "RogueOptGuiTests.cpp").write_text(
                "#include <QtTest>\n"
                "class RogueOptGuiTests : public QObject { Q_OBJECT private slots: void r() {} };\n"
                "QTEST_MAIN(RogueOptGuiTests)\n",
                encoding="utf-8",
            )
            (tmp / "tests" / "CondProbeTests.cpp").write_text(
                "#include <QtTest>\n"
                "class CondProbeTests : public QObject {\n"
                "  Q_OBJECT\n"
                "private slots:\n"
                "  void slotOptOff() {}\n"
                "  void slotOptElse() {}\n"
                "  void slotUnset() {}\n"
                "  void slotSetOff() {}\n"
                "  void slotDict() {}\n"
                "  void slotDictNot() {}\n"
                "  void slotDictCompound() {}\n"
                "  void slotGui() {}\n"
                "};\n"
                "QTEST_GUILESS_MAIN(CondProbeTests)\n",
                encoding="utf-8",
            )

            def _pre_entry(slot_name: str, requires_dict: bool = False) -> dict:
                return {
                    "id": f"CondProbeTests::{slot_name}",
                    "source_file": "tests/CondProbeTests.cpp",
                    "owning_executable": "cond-probe-tests",
                    "test_class": "CondProbeTests",
                    "slot_name": slot_name,
                    "has_data_function": False,
                    "fixture_requirements": {"requires_dictionary_oxt": requires_dict},
                }

            def _map_entry(slot_name: str) -> dict:
                return {
                    "pre_id": f"CondProbeTests::{slot_name}",
                    "disposition": "UNMOVED_BASELINE",
                    "targets": [
                        {
                            "source_file": "tests/CondProbeTests.cpp",
                            "executable": "cond-probe-tests",
                            "test_class": "CondProbeTests",
                            "slot_name": slot_name,
                            "has_data": False,
                        }
                    ],
                }

            slots_spec = [
                ("slotOptOff", False),
                ("slotOptElse", False),
                ("slotUnset", False),
                ("slotSetOff", False),
                ("slotDict", True),
                ("slotDictNot", True),
                ("slotDictCompound", True),
                ("slotGui", False),
            ]
            inv_path = tmp / "tests" / "inventory" / "pre-split-inventory.json"
            map_path = tmp / "tests" / "inventory" / "migration-map.json"
            inv_path.write_text(
                json.dumps({"test_slots": [_pre_entry(n, d) for n, d in slots_spec]}),
                encoding="utf-8",
            )
            map_path.write_text(
                json.dumps({"entries": [_map_entry(n) for n, _ in slots_spec]}),
                encoding="utf-8",
            )

            report = inv_mod.verify_inventory(
                tmp, inv_path, map_path, strict_normal_fault=True
            )
            self.assertEqual(report["status"], "FAIL")
            joined = "\n".join(report["errors"])
            for uncovered in (
                "slotOptOff",
                "slotUnset",
                "slotSetOff",
                "slotDictNot",
                "slotDictCompound",
            ):
                self.assertIn(f"CondProbeTests::{uncovered}", joined)
                self.assertIn("not covered by any registered CTest", joined)
            # Dictionary-gated slotDict, active else() slotOptElse, and unconditional slotGui MUST be covered
            self.assertNotIn("CondProbeTests::slotDict ", joined)
            self.assertNotIn("CondProbeTests::slotDict:", joined)
            self.assertNotIn("CondProbeTests::slotOptElse", joined)
            self.assertNotIn("CondProbeTests::slotGui", joined)
            # Rogue PURE QGui inside option(... OFF) branch MUST still be audited and rejected
            self.assertIn("QGui target opt-off-rogue-gui must not run in PURE mode", joined)
            # set_property(TEST ...) overrides MUST fail closed on GUI_PRIVATE
            self.assertIn("CTest wayland-override-ctest: GUI_PRIVATE must set PROCESSORS 4", joined)
            self.assertIn(
                "CTest wayland-override-ctest: GUI_PRIVATE must set RESOURCE_LOCK lm_wayland_session",
                joined,
            )

            # Challenge 2: split-guard conditional override inside LmTestHelpers.cmake MUST fail closed
            helpers_copy = tmp / "tests" / "cmake" / "LmTestHelpers.cmake"
            orig_helpers = helpers_copy.read_text(encoding="utf-8")
            override_snippet = (
                '  if(ARG_MODE STREQUAL "GUI_PRIVATE")\n'
                '    set_tests_properties("${ARG_NAME}" PROPERTIES PROCESSORS 1 RESOURCE_LOCK "")\n'
                "  endif()\n"
                "endfunction()\n"
            )
            self.assertTrue(orig_helpers.rstrip().endswith("endfunction()"))
            helpers_copy.write_text(
                orig_helpers[: orig_helpers.rfind("endfunction()")] + override_snippet,
                encoding="utf-8",
            )
            h_errs, _h_caps = inv_mod.validate_lm_test_helpers_cmake(tmp)
            h_joined = "\n".join(h_errs)
            self.assertIn("must set PROCESSORS 4", h_joined)
            self.assertIn("must set RESOURCE_LOCK lm_wayland_session", h_joined)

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
