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


def check_trace(log, edit, *, history=False, typing=False, menu=False):
    events = [json.loads(line) for line in log.read_text().splitlines() if line.startswith('{')]
    steps = ['opened'] + (['before Tab'] if edit else [])
    if history or typing or menu:
        steps = ['opened', 'undo', 'redo', 'before Tab']
        replies = [json.loads(line.removeprefix('receipt ')) for line in log.read_text().splitlines()
                   if line.startswith('receipt ')]
        assert [r['commandName'] for r in replies] == ['.uno:Undo', '.uno:Redo']
        assert all(r['success'] is True for r in replies)
        if menu:
            steps = ['opened', 'menu opened', 'undo', 'redo']
            assert [line for line in log.read_text().splitlines() if line.startswith('old accepted')] == [
                'old accepted 0']
            assert [(e['text'], e['undo'], e['redo']) for e in events[1:4]] == [
                ('a', 1, 0), ('a', 1, 1), ('ab', 2, 0)]
            assert all(e['dirty'] for e in events[1:4])
        elif typing:
            steps = ['opened', 'owned', 'continued', 'undo', 'redo', 'close guarded']
            assert [e['text'] for e in events[1:6]] == ['b', 'bc', 'b', 'bc', 'bc']
            assert not events[1]['dirty'] and events[2]['dirty']
            assert events[4]['dirty'] and events[5]['dirty']
            assert replies[0]['wasModified'] is True and replies[1]['wasModified'] is False
        else:
            assert not events[1]['dirty'] and events[2]['dirty']
        assert all(e['epoch'] == events[0]['epoch'] for e in events[1:len(steps)])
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


def private_session(description, name, *, restart_control=False, history_control=False):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument('stage', type=Path)
    parser.add_argument('sha256', help='Expected manifest digest compiled into helper')
    if history_control:
        group = parser.add_mutually_exclusive_group()
        group.add_argument('--menu', action='store_true',
                           help='Reject a displayed Undo entry after another key or paste')
        group.add_argument('--history', action='store_true',
                           help='Separate single-step history and immediate Tab/save differential')
        group.add_argument('--typing', action='store_true',
                           help='Check the saved version, continued typing, history and close guard')
    if restart_control:
        group = parser.add_mutually_exclusive_group()
        group.add_argument('--restart', action='store_true',
                           help='Run the separate clean crash and lock ownership control')
        group.add_argument('--discard', action='store_true',
                           help='Discard an unsaved edit after helper loss and edit a fresh copy')
    args = parser.parse_args()
    if restart_control and args.restart:
        name = 'model-restart'
    if restart_control and args.discard:
        name = 'model-discard'
    if history_control and args.history:
        name = 'session-history'
    if history_control and args.menu:
        name = 'session-menu'
    if history_control and args.typing:
        name = 'session-typing'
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
    stage, identity, out, env, command = private_session(__doc__, 'session-writer', history_control=True)
    binaries = [stage / 'build' / name for name in ('roundtrip', 'lm-lok-worker')]
    hashes = {f.name: sha(f) for f in binaries}
    inputs = dict(stage=identity, binaries=hashes, driver=sha(Path(__file__)),
                  source=sha(HERE / 'session-writer.cxx'))
    with (out / 'inputs.json').open('x') as f:
        json.dump(inputs, f, indent=2)
    seed = out / 'plain.odt'
    runpy.run_path(str(HERE.parent / 'stock-lok/reproduce.py'))['generate'](seed)
    empty = ('', 0)
    plain = [('A1 中文', 0), ('B1 value', 0)]
    cases = {'plain': plain, 'list': [('B1 valueSeed', 2), empty]}
    if out.name == 'session-history':
        cases = {'history': plain}
    elif out.name == 'session-menu':
        cases = {kind: [('ab', 0), empty] for kind in ('menu-key', 'menu-paste')}
    elif out.name == 'session-typing':
        cases = {'typing': [('bc', 0), empty]}
    else:
        WRITER['fixture'](seed, out / 'list.odt')
    report = {}
    for kind in cases:
        sample = out / 'list.odt' if kind == 'list' else seed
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
                if mode == 'typing' and (Path(tmp) / 'owned.odt').is_file():
                    shutil.copyfile(Path(tmp) / 'owned.odt', dest / 'owned.odt')
            item = dict(exit=rc, input=original, trace=sha(dest / 'log'))
            report[dest.name] = item
            if (dest / 'owned.odt').exists():
                owned = dest / 'owned.odt'
                item.update(owned=WRITER['cells'](owned), ownedFile=sha(owned),
                            ownedXml=sha(owned.with_suffix('.xml')))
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
    for kind, first in cases.items():
        for suffix in (kind, 'reopen'):
            key = kind + '-' + suffix
            assert report[key]['exit'] == 0 and report[key]['cells'] == first + [empty, empty], key
            if suffix == 'typing':
                assert report[key]['owned'] == [('b', 0)] + [empty] * 3
            check_trace(out / key / 'log', suffix != 'reopen', history=suffix == 'history',
                        typing=suffix == 'typing', menu=suffix.startswith('menu-'))


if __name__ == '__main__':
    main()
