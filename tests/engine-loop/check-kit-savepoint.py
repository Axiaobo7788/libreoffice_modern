"""Writer save boundaries, independent of the frontend's dirty guard."""
import argparse
import json
from pathlib import Path
import runpy

HERE = Path(__file__).resolve().parent
KIT = runpy.run_path(str(HERE / 'check-kit-count.py'))
WRITER = runpy.run_path(str(HERE / 'check-kit-writer.py'))
sha = KIT['sha']
MODES = ('key', 'group', 'paste', 'copy')


def verify_log(path, mode):
    rows = [json.loads(line) for line in path.read_text().splitlines()]
    assert rows[0]['version'] == dict(ProductName='LibreOfficeDev', ProductVersion='26.8',
                                      ProductExtension='.3.1', BuildId='')
    assert rows[-1] == {'joined': True}
    if mode == 'reopen':
        assert not any('reply' in e for e in rows)
        return
    replies = [e['reply'] for e in rows if 'reply' in e]
    assert [r['commandName'] for r in replies] == [
        '.uno:JumpToNextTable', '.uno:Undo', '.uno:Redo', '.uno:SelectAll']
    assert all(r['success'] is True for r in replies)
    # DispatchResultListener records the model flag *before* each
    # command. The final read-only request therefore checks Redo.
    assert all(type(r['wasModified']) is bool for r in replies)
    assert [r['wasModified'] for r in replies] == [False, True, False, True]
    values = [e for e in rows if 'stage' in e]
    assert [e['stage'] for e in values] == ['before-save', 'saved', 'edited', 'undo', 'redo']
    restored, depth = ('', 1) if mode == 'copy' else ('b', 2)
    final = 'bcd' if mode == 'group' else 'bc'
    assert [(e['paragraph']['content'], e['undo'], e['redo']) for e in values] == [
        ('b', 1, 0), ('b', 1, 0), (final, depth, 0), (restored, depth - 1, 1), (final, depth, 0)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage', type=Path)
    parser.add_argument('pin')
    parser.add_argument('probe', type=Path)
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    local = KIT['ROOT'] / '.local'
    if not __debug__ or local.is_symlink() or args.out.exists() or args.out.is_symlink() or not all(
            p.resolve().is_relative_to(local) for p in (args.stage, args.probe, args.out)):
        parser.error('Use private staging, active assertions and a fresh local output')
    stage, probe, out = args.stage.resolve(strict=True), args.probe.resolve(strict=True), args.out.resolve()
    inventory = KIT['verify'](stage, args.pin)
    out.mkdir(mode=0o700)
    seed = out / 'seed.odt'
    runpy.run_path(str(HERE.parent / 'stock-lok/reproduce.py'))['generate'](seed)
    report = dict(manifest=args.pin, binary=sha(probe), source=sha(HERE / 'kit-savepoint.cxx'),
                  driver=sha(Path(__file__)), harness=sha(HERE / 'check-kit-count.py'))
    failures = []
    for mode in MODES:
        dest = out / mode
        rec = report[mode] = KIT['exercise'](stage / 'runtime', probe, mode, seed, seed, dest)
        for label, name in [('saved', 'result.odt.saved.odt'), ('undo', 'undone.odt'),
                            ('redo', 'result.odt')]:
            sample = dest / name
            if not sample.exists():
                continue
            folder = dest / label
            data = rec[label] = KIT['exercise'](stage / 'runtime', probe, 'reopen', sample, seed, folder)
            for key, target in [('original', sample), ('reload', folder / 'result.odt')]:
                if target.exists():
                    data[key] = dict(cells=WRITER['cells'](target), odt=sha(target),
                                     xml=sha(target.with_suffix('.xml')))
        print(mode, {label: rec[label]['original']['cells'][0] for label in
                     ('saved', 'undo', 'redo') if label in rec}, flush=True)
        with (dest / 'result.json').open('x') as f:
            json.dump(rec, f, indent=2)
    with (out / 'report.json').open('x') as f:
        json.dump(report, f, indent=2)
    assert inventory == KIT['verify'](stage, args.pin) and report['binary'] == sha(probe)
    for mode in MODES:
        rec = report[mode]
        try:
            assert rec['exit'] == 0
            expected = dict(saved='b', undo='' if mode == 'copy' else 'b',
                            redo='bcd' if mode == 'group' else 'bc')
            for label, text in expected.items():
                pair = rec[label]
                assert pair['exit'] == 0 and pair['original']['odt'] == pair['input']
                for sample in ('original', 'reload'):
                    assert pair[sample]['cells'] == [(text, 0)] + [('', 0)] * 3
                verify_log(out / mode / label / 'events.jsonl', 'reopen')
            verify_log(out / mode / 'events.jsonl', mode)
        except (KeyError, AssertionError):
            failures.append(mode)
    assert not failures, failures
    print('Verified owned/copy boundaries, grouping and independent reload of every export')


if __name__ == '__main__':
    main()
