"""Check positive and adversarial key and target controls in separate processes and profiles."""
import json
import os
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import reproduce as probe


def require(condition, why):
    if not condition:
        raise RuntimeError(why)


def run(program, build, out, case, mode):
    ok = probe.run(program, build / 'guard', out / case, mode)
    report = json.loads((out / case / 'result.json').read_text())
    events = [line.split('\t', 4) for line in (out / case / f'{mode}.tsv').read_text().splitlines()]
    cell_ids = [row[4] for row in events if row[3] == 'cursor.object']
    order = [row[3] for row in events if not row[3].startswith('callback.')]
    start = order.index('cursor.object')
    end = order.index('save.issue')
    require(report['observationComplete'] and report['reloadExit'] == 0, case + ': observation incomplete')
    check, = [row for row in events if row[3] == 'target.check']
    require(check[2] != events[0][2], 'guard unexpectedly ran on the caller')
    if mode == 'guard':
        issue, = [row for row in events if row[3] == 'paste.B.issue']
        native, = [row for row in events if row[3] == 'native.true']
        readback, = [row for row in events if row[3] == 'paste.B.readback']
        require(check[2] == issue[2] == native[2] == readback[2], 'guard and paste ran on different threads')
        require(ok and cell_ids == ['A1', 'B1'], case + ': failed to reach B1')
        require(order[start:end] == ['cursor.object', 'tab.issue', 'tab.posted', 'dispatch.ack',
                                     'cursor.object', 'target.check', 'paste.B.issue',
                                     'native.true', 'paste.B.readback', 'paste.B.return', 'paragraph'],
                case + ': paste ordering')
    else:
        # The queue can acknowledge no movement or movement to the wrong cell.
        start_order = ['tab.issue', 'tab.posted']
        after = []
        if mode == 'omitted':
            start_order = ['tab.deliberately.omitted']
        elif mode == 'extra':
            start_order.append('fault.extra-tab')
        elif mode == 'occupied':
            after = ['fault.edit-same-cell', 'fault.confirmed']
            require([r[4] for r in events if r[3] == 'fault.confirmed'] == ['B1:occupied'],
                    'no intervening same-cell edit')
        else:
            after = ['fault.tab-after-observation', 'fault.confirmed']
            require([r[4] for r in events if r[3] == 'fault.confirmed'] == ['A2'], 'no interposition')
        observed = {'omitted': 'A1', 'extra': 'A2', 'interposed': 'B1', 'occupied': 'B1'}[mode]
        require(not ok and report[mode + 'Exit'] == 10 and cell_ids == ['A1', observed],
                case + ': missing rejection')
        require(order[start:end] == ['cursor.object', *start_order, 'dispatch.ack', 'cursor.object',
                                     *after, 'target.check', 'rejected.wrong.target', 'paragraph'],
                case + ': unexpectedly posted key or paste')
        existing = 'occupied' if mode == 'occupied' else ''
        require(all(report[k]['cells'] == [probe.EXPECTED[0], existing, '', ''] for k in ('filled', 'reloaded')),
                case + ': rejected paste changed the document')


if __name__ == '__main__':
    program, build = (Path(arg).resolve(strict=True) for arg in sys.argv[1:])
    evidence = Path(os.environ['LM_TEST_EVIDENCE']).resolve(strict=True)
    out = evidence / 'dispatch'
    out.mkdir(mode=0o700)
    for label, mode in [('forward', 'guard'), ('lost-key', 'omitted'), ('extra-key', 'extra'),
                        ('late-move', 'interposed'), ('same-cell-edit', 'occupied')]:
        run(program, build, out, label, mode)
    print('Five SDK controls verified. No general completion guarantee.')
