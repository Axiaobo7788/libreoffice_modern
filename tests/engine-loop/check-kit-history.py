"""Single-step Writer history. Preserve the negative exit even when the file is correct."""
import argparse
import json
from pathlib import Path
import runpy

HERE = Path(__file__).resolve().parent
COUNT = runpy.run_path(str(HERE / 'check-kit-count.py'))
ROOT = COUNT['ROOT']
sha = COUNT['sha']


def history(path, locked):
    rows = [json.loads(line) for line in path.read_bytes().splitlines()]
    assert rows[0]['version'] == dict(ProductName='LibreOfficeDev', ProductVersion='26.8',
                                      ProductExtension='.3.1', BuildId='')
    assert rows[-1] == {'joined': True}
    replies = [r['reply'] for r in rows if 'reply' in r]
    commands = ['.uno:Undo', '.uno:Redo']
    assert [r['commandName'] for r in replies] == (commands[:1] if locked else commands * 2)
    samples = [e for e in rows if 'label' in e]
    labels = ['open', 'locked-undo'] if locked else [
        'open', 'empty-undo', 'empty-redo', 'edit', 'undo', 'redo']
    assert [e['label'] for e in samples] == labels
    view = samples[0]['before']['view']
    assert view >= 0
    for sample in samples:
        state, step = sample['before'], sample['label']
        assert state == sample['after'] and state['view'] == view
        assert state['access']['modelReadOnly'] == str(locked).lower()
        changed = step in ('edit', 'redo')
        assert int(state['undo']) == int(changed) and int(state['redo']) == int(step == 'undo')
        counts = json.loads(sample['raw'])
        assert counts['viewId'] == view
        totals = (5, 17, 15, 2) if changed else (2, 8, 8, 0)
        assert counts['document'] == dict(zip(
            ('words', 'characters', 'charactersNoSpaces', 'asianWords'), totals, strict=True))
        if step in ('empty-undo', 'empty-redo', 'locked-undo'):
            assert state == samples[0]['before'] and sample['raw'] == samples[0]['raw']
    actual = [r['success'] for r in replies]
    print('locked' if locked else 'writable', 'observed replies', actual, flush=True)
    assert all(type(v) is bool for v in actual)
    return actual


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage', type=Path)
    parser.add_argument('pin')
    parser.add_argument('probe', type=Path)
    parser.add_argument('out', type=Path)
    a = parser.parse_args()
    local = ROOT / '.local'
    if not __debug__ or local.is_symlink() or a.out.exists() or a.out.is_symlink() or not all(
            p.resolve().is_relative_to(local) for p in (a.stage, a.probe, a.out)):
        parser.error('Use reviewed private inputs, active assertions and a fresh local output')
    stage, exe, out = a.stage.resolve(strict=True), a.probe.resolve(strict=True), a.out.resolve()
    files = COUNT['verify'](stage, a.pin)
    out.mkdir(mode=0o700)
    seed = out / 'seed.odt'
    runpy.run_path(str(HERE.parent / 'stock-lok/reproduce.py'))['generate'](seed, with_table=False)
    report = dict(manifest=a.pin, probe=sha(exe), source=sha(HERE / 'kit-count.cxx'),
                  driver=sha(Path(__file__)), harness=sha(HERE / 'check-kit-count.py'))
    result, undone = out / 'history/result.odt', out / 'history/undone.odt'
    for mode in ('history', 'locked', 'reopen'):
        if mode == 'reopen' and not result.exists():
            break
        report[mode] = COUNT['exercise'](stage / 'runtime', exe, mode,
                                         result if mode == 'reopen' else seed, seed, out / mode)
    inspect = runpy.run_path(str(HERE / 'check-model-open.py'))['inspect']
    for target in (result, undone):
        if target.exists():
            report[target.name] = inspect(target)
    with (out / 'report.json').open('x') as f:
        json.dump(report, f, indent=2)
    assert report['probe'] == sha(exe) and files == COUNT['verify'](stage, a.pin)
    full = history(out / 'history/events.jsonl', False)
    locked = history(out / 'locked/events.jsonl', True)
    assert report['undone.odt']['paragraphs'] == ['Start', 'End']
    assert report['result.odt']['paragraphs'] == ['Alpha 中文 Start', 'End']
    assert not report['undone.odt']['cells'] and not report['result.odt']['cells']
    COUNT['verify_trace'](out / 'reopen/events.jsonl', 'reopen')
    assert locked == [False] and full == [False, False, True, True]
    assert all(report[k]['exit'] == 0 for k in ('history', 'locked', 'reopen'))
    print('Verified empty history, readonly, one Undo, one Redo and independent reload')


if __name__ == '__main__':
    main()
