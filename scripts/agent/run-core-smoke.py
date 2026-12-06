#!/usr/bin/env python3
"""Run existing shared invariants in an already isolated GUI session; no build or retry."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
# Existing Qt functions, not a new test harness or command registry.
CASES = (
    ('foundation-tests', ('saveAndCloseProtection', 'readOnlySaveAsFileIdentity',
                          'normalStopAndRestart'), 120),
    ('validation-tests', ('commandsAndClipboard',), 180),
    ('classic-character-styles-ui-tests', ('classicMouseFormattingKeepsDocumentFocus',), 300),
)
OFFSCREEN_UI_BINARIES = frozenset({'classic-character-styles-ui-tests'})


def owned_command(binary, functions):
    """Prevent a nested smoke child from surviving a killed smoke runner."""
    return ["setpriv", "--pdeathsig", "SIGKILL", str(binary), *functions]


def require_owned_gui_isolation(parser):
    manifest_path = Path(os.environ.get('LM_GUI_TEST_ISOLATION_MANIFEST', ''))
    token = os.environ.get('LM_GUI_TEST_ISOLATION_TOKEN', '')
    try:
        manifest = json.loads(manifest_path.read_text(encoding='utf-8'))
        root = Path(manifest['ownedRoot']).resolve()
        manifest_path.resolve().relative_to(root)
    except (OSError, ValueError, KeyError, json.JSONDecodeError):
        parser.error('Run through scripts/test/run-isolated-gui-tests.py; isolation manifest is invalid')
    if not token or manifest.get('token') != token:
        parser.error('Run through scripts/test/run-isolated-gui-tests.py; isolation token differs')
    if manifest.get('mode') not in ('offscreen', 'gui-only'):
        parser.error('Shared Core Smoke requires private no-Fcitx GUI isolation')
    for key in ('DBUS_SESSION_BUS_ADDRESS', 'XDG_RUNTIME_DIR', 'XDG_CONFIG_HOME',
                'XDG_DATA_HOME', 'XDG_CACHE_HOME', 'HOME', 'LM_LO_PROFILE'):
        if os.environ.get(key) != str(manifest.get(key, '')):
            parser.error(f'Isolated environment differs from manifest: {key}')
    if manifest.get('fcitxPid') is not None:
        parser.error('Shared Core Smoke must not run with Fcitx')
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir', default='out/migration-verification')
    parser.add_argument('--output', required=True, help='New ignored directory inside .local')
    args = parser.parse_args()
    output = (ROOT / args.output).absolute()
    local = (ROOT / '.local').resolve()
    if output.exists() or not output.resolve().is_relative_to(local):
        parser.error('Output must be a new directory inside the repository .local')
    if any(p.is_symlink() for p in (output, *output.parents) if p.is_relative_to(ROOT)):
        parser.error('Output may not traverse symlinks')
    if not os.environ.get('LM_LO_RUNTIME') or os.environ.get('LM_RUNTIME_REQUIRE_MANIFEST') != '1':
        parser.error('Provide the verified runtime and LM_RUNTIME_REQUIRE_MANIFEST=1')
    require_owned_gui_isolation(parser)
    build = (ROOT / args.build_dir).resolve()
    for binary, _, _ in CASES:
        if not (build / binary).is_file():
            parser.error(f'Missing existing binary: {binary}; build separately')
    source = subprocess.check_output(['git', '-C', str(ROOT), 'rev-parse', 'HEAD'], text=True).strip()
    patch = subprocess.check_output(['git', '-C', str(ROOT), 'diff', 'HEAD'])
    output.mkdir(parents=True)
    (output / 'working.patch').write_bytes(patch)
    fixture = output / 'fixtures'
    subprocess.run([sys.executable, str(ROOT / 'scripts/generate-fixtures.py'), str(fixture)], check=True)
    env = dict(os.environ, LM_TEST_DOCUMENT=str(fixture / '多页 validation.odt'),
               LM_TEST_EVIDENCE=str(output / 'writer'), LM_DESIGN_EVIDENCE=str(output / 'ui'))
    env.pop('LM_LO_PROFILE', None)  # Existing tests create their own QTemporaryDir profiles.
    records = []
    start = time.monotonic()
    for binary, functions, deadline in CASES:
        current = dict(env)
        if binary in OFFSCREEN_UI_BINARIES:
            current.update(QT_QPA_PLATFORM='offscreen', QT_QUICK_BACKEND='software')
        log = output / (binary + '.txt')
        beginning = time.monotonic()
        code = None
        timed_out = False
        with log.open('w') as stream:
            try:
                with subprocess.Popen(owned_command(build / binary, functions), env=current,
                                      stdout=stream, stderr=subprocess.STDOUT,
                                      start_new_session=(os.name == 'posix')) as process:
                    try:
                        code = process.wait(timeout=deadline)
                    except subprocess.TimeoutExpired:
                        timed_out = True
                        if os.name == 'posix':
                            os.killpg(process.pid, signal.SIGTERM)
                        else:
                            process.terminate()
                        try:
                            code = process.wait(timeout=5)
                        except subprocess.TimeoutExpired:
                            if os.name == 'posix':
                                os.killpg(process.pid, signal.SIGKILL)
                            else:
                                process.kill()
                            code = process.wait()
            except subprocess.TimeoutExpired:
                timed_out = True
        totals = re.findall(r'Totals: (\d+) passed, (\d+) failed, (\d+) skipped', log.read_text(errors='replace'))
        passed = code == 0 and not timed_out and len(totals) == 1 and int(totals[0][0]) > 0 and totals[0][1:] == ('0', '0')
        records.append(dict(binary=binary, functions=functions, exitCode=code, timedOut=timed_out,
                            seconds=round(time.monotonic() - beginning, 2), totals=totals,
                            passed=passed, binarySha256=hashlib.sha256((build / binary).read_bytes()).hexdigest()))
        print(binary, 'PASS' if passed else 'FAIL', records[-1]['seconds'], flush=True)
        if not passed:
            break  # Keep the failure; never retry until green.
    ok = len(records) == len(CASES) and all(r['passed'] for r in records)
    report = dict(status='VERIFIED' if ok else 'BLOCKED', scope='Shared Core Smoke only; no Feature/Repository acceptance claim',
                  sourceCommit=source, workingPatchSha256=hashlib.sha256(patch).hexdigest(),
                  runnerSha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                  seconds=round(time.monotonic() - start, 2), guiIsolation='Declared by caller; inspect session ownership evidence',
                  results=records, sha256={str(p.relative_to(output)): hashlib.sha256(p.read_bytes()).hexdigest()
                                         for p in output.rglob('*') if p.is_file()})
    (output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print('Shared Core Smoke', report['status'], report['seconds'], flush=True)
    return 0 if ok else 1


if __name__ == '__main__':
    raise SystemExit(main())
