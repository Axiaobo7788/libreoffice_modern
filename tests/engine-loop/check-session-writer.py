"""Physical Tab then immediate paste/save through a private Modern session."""
import argparse
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
PAIR = runpy.run_path(str(HERE / 'check-kit-pair.py'))
WRITER = PAIR['WRITER']
sha = PAIR['sha']


def check_trace(log, edit):
    events = [json.loads(line) for line in log.read_text().splitlines() if line.startswith('{')]
    steps = ['opened'] + (['before Tab'] if edit else [])
    assert [e['stage'] for e in events] == steps + ['save requested', 'save replied', 'closed', 'stopped']
    assert all(a['ns'] <= b['ns'] for a, b in zip(events, events[1:]))
    assert not any(e['error'] for e in events)
    first, last = events[0], events[-1]
    assert first['version'] == dict(ProductName='LibreOfficeDev', ProductVersion='26.8',
                                    ProductExtension='.3.1', BuildId='')
    assert first['helper'] > 0 and all(e['helper'] == first['helper'] for e in events[:-1])
    assert last['helper'] == 0 and not last['ready']
    requested, replied = events[-4:-2]
    assert requested['pending'] and (not edit or requested['dirty'])
    assert replied['epoch'] == first['epoch'] and replied['ready']
    assert not (replied['dirty'] or replied['pending'] or replied['unknown'])


def private_session(description, name, *, restart_control=False):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument('stage', type=Path)
    parser.add_argument('sha256', help='Expected manifest digest compiled into helper')
    if restart_control:
        parser.add_argument('--restart', action='store_true',
                            help='Run the separate crash and lock ownership control')
    args = parser.parse_args()
    if restart_control and args.restart:
        name = 'model-restart'
    smoke = runpy.run_path(str(ROOT / 'scripts/agent/run-core-smoke.py'))
    receipt = smoke['require_owned_gui_isolation'](parser)
    stage = args.stage.resolve(strict=True)
    if (not __debug__ or receipt['mode'] != 'offscreen' or os.getenv('DISPLAY')
            or os.getenv('WAYLAND_DISPLAY') or not stage.is_relative_to(ROOT / '.local')
            or Path(tempfile.gettempdir()).resolve() != Path(receipt['ownedRoot']) / 'tmp'):
        parser.error('Use the isolated offscreen harness with private staging and active assertions')
    out = Path(os.environ['LM_TEST_EVIDENCE']).resolve(strict=True) / name
    assert out.is_relative_to(ROOT / '.local')
    out.mkdir(mode=0o700)
    runtime = stage / 'runtime'
    assert sha(runtime / 'manifest.json') == args.sha256
    identity = json.loads((stage / 'identity.json').read_bytes())
    assert identity['manifest'] == args.sha256
    env = dict(os.environ, LM_LO_RUNTIME=str(runtime), LM_RUNTIME_REQUIRE_MANIFEST='1')
    return stage, identity, out, env, smoke['owned_command']


def main():
    stage, identity, out, env, command = private_session(__doc__, 'session-writer')
    binaries = [stage / 'build' / name for name in ('roundtrip', 'lm-lok-worker')]
    hashes = {f.name: sha(f) for f in binaries}
    inputs = dict(stage=identity, binaries=hashes, driver=sha(Path(__file__)),
                  source=sha(HERE / 'session-writer.cxx'))
    with (out / 'inputs.json').open('x') as f:
        json.dump(inputs, f, indent=2)
    seed = out / 'plain.odt'
    runpy.run_path(str(HERE.parent / 'stock-lok/reproduce.py'))['generate'](seed)
    WRITER['fixture'](seed, out / 'list.odt')
    report = {}
    for kind in ('plain', 'list'):
        sample = out / (kind + '.odt')
        for mode in (kind, 'reopen'):
            dest = out / (kind + '-' + mode)
            dest.mkdir()
            target = dest / 'result.odt'
            with tempfile.TemporaryDirectory() as tmp:
                src = Path(tmp) / 'input.odt'
                original = sha(sample)
                shutil.copyfile(sample, src)
                env['LM_LO_PROFILE'] = str(Path(tmp) / 'profile')
                with (dest / 'log').open('xb') as log:
                    rc = subprocess.run(command(binaries[0], [mode]),
                                        cwd=tmp, env=env, stdout=log, stderr=subprocess.STDOUT).returncode
                assert sha(src) == sha(sample) == original
                if (Path(tmp) / 'result.odt').is_file():
                    shutil.copyfile(Path(tmp) / 'result.odt', target)
            item = dict(exit=rc, input=original, trace=sha(dest / 'log'))
            report[dest.name] = item
            if target.is_file():
                item.update(cells=WRITER['cells'](target), odt=sha(target), xml=sha(target.with_suffix('.xml')))
            print(dest.name, rc, item.get('cells'), flush=True)
            if not target.exists():
                break
            sample = target
    with (out / 'results.json').open('x') as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    assert hashes == {f.name: sha(f) for f in binaries}
    assert sha(stage / 'runtime/manifest.json') == identity['manifest']
    empty = ('', 0)
    for kind, first in [('plain', [('A1 中文', 0), ('B1 value', 0)]),
                        ('list', [('B1 valueSeed', 2), empty])]:
        for suffix in (kind, 'reopen'):
            key = kind + '-' + suffix
            assert report[key]['exit'] == 0 and report[key]['cells'] == first + [empty, empty], key
            check_trace(out / key / 'log', suffix != 'reopen')


if __name__ == '__main__':
    main()
