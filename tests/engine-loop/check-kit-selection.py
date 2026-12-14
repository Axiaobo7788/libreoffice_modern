"""Physical table travel with selected text after a single Undo/Redo."""
import argparse
import json
from pathlib import Path
import runpy

HERE = Path(__file__).resolve().parent
KIT = runpy.run_path(str(HERE / 'check-kit-count.py'))
WRITER = runpy.run_path(str(HERE / 'check-kit-writer.py'))
sha = KIT['sha']


def verify_selection(path, mode):
    rows = [s.split('\t', 4) for s in path.read_text().splitlines()]
    assert all(int(r[0]) == i for i, r in enumerate(rows, 1))
    assert all(int(a[1]) <= int(b[1]) for a, b in zip(rows, rows[1:]))
    assert rows[-1][3] == 'joined' and rows[-1][2] != rows[0][2]
    assert all(r[2] == rows[0][2] for r in rows[:-1])
    assert [r[3] for r in rows[-5:]] == ['detached', 'closed', 'returned', 'destroyed', 'joined']
    def values(key):
        return [r[4] for r in rows if r[3] == key]
    assert values('start') == [mode]
    version, = values('version')
    assert json.loads(version) == dict(ProductName='LibreOfficeDev', ProductVersion='26.8',
                                       ProductExtension='.3.1', BuildId='')
    replies = [json.loads(r[4]) for r in rows if r[3] in ('jumpResult', 'history')]
    assert [r['commandName'] for r in replies] == ['.uno:JumpToNextTable', '.uno:Undo', '.uno:Redo']
    assert all(r['success'] is True for r in replies)
    before, = map(json.loads, values('before'))
    text = 'line-two' if mode == 'multiple' else 'A1 中文'
    assert before['content'] == text and (int(before['start']), int(before['end'])) == (0, len(text))
    if mode == 'multiple':
        assert values('range') == ['A1 中文 line-two']
    edge = mode in ('first', 'last')
    assert values('retained') == (['A1 中文'] if edge else [])
    assert [r[3] for r in rows if r[3] in ('before', 'tab', 'paste', 'retained', 'save', 'saved')] == [
        'before', 'tab', 'retained' if edge else 'paste', 'save', 'saved']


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
    cases = dict(forward=['A1 中文', 'B1 value', '', ''], reverse=['B1 value', 'A1 中文', '', ''],
                 first=['A1 中文', '', '', ''], last=['', '', '', 'A1 中文'],
                 multiple=['A1 中文\nline-two', 'B1 value', '', ''])
    report = dict(manifest=args.pin, binary=sha(probe), source=sha(HERE / 'kit-writer.cxx'),
                  driver=sha(Path(__file__)), harness=sha(HERE / 'check-kit-count.py'))
    for mode in cases:
        sample = seed
        for operation in (mode, 'reopen'):
            key = mode if mode == operation else mode + '-reopen'
            dest = out / key
            row = report[key] = KIT['exercise'](stage / 'runtime', probe, operation, sample,
                                                seed, dest, writer_worker=True)
            sample = dest / 'result.odt'
            if not sample.is_file():
                break
            row.update(cells=WRITER['cells'](sample, two_paragraphs_in_a1=mode == 'multiple'),
                       odt=sha(sample), xml=sha(sample.with_suffix('.xml')))
            print(key, row['cells'], flush=True)
    with (out / 'report.json').open('x') as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    assert inventory == KIT['verify'](stage, args.pin) and report['binary'] == sha(probe)
    for mode, labels in cases.items():
        verify_selection(out / mode / 'trace.tsv', mode)
        WRITER['trace'](out / (mode + '-reopen') / 'trace.tsv', 'reopen', '', worker=True)
        for key in (mode, mode + '-reopen'):
            assert report[key]['exit'] == 0 and report[key]['cells'] == [(s, 0) for s in labels], key
    print('Verified forward/reverse travel and selection retention at both boundaries')


if __name__ == '__main__':
    main()
