"""Compare pinned dispatch receipts against live XCell identity and persisted content."""
import json
import os
from pathlib import Path
import sys

from check import probe, require


def observe(program, build, output, mode):
    require(probe.run(program, build / 'guard', output, mode), 'save or reload mismatch')
    rows = [line.split('\t', 4) for line in (output / f'{mode}.tsv').read_text().splitlines()]
    requests = [i for i, row in enumerate(rows) if row[3] == 'cell.request']
    targets = [i for i, row in enumerate(rows) if row[3] == 'cell.actual']
    require([rows[i][4] for i in requests] == ['previous', 'next', 'previous'] + ['next'] * 4,
            'unexpected command sequence')
    require([rows[i][4] for i in targets] == ['A1', 'B1', 'A1', 'B1', 'A2', 'B2', 'B2'],
            'unexpected cursor objects')
    require([r[3] for r in rows if r[3].startswith(('tab.', 'paste.B.', 'native.'))] ==
            ['paste.B.issue', 'native.true', 'paste.B.readback', 'paste.B.return'],
            'a physical key, missing readback or repeated paste would invalidate this control')
    issue, = [i for i, row in enumerate(rows) if row[3] == 'paste.B.issue']
    ack, = [i for i, row in enumerate(rows) if row[3] == 'paste.B.return']
    require(targets[1] < issue < ack < requests[2], 'paste was not bounded by B1 and the next move')
    result = []
    for i, (start, stop) in enumerate(zip(requests, targets, strict=True)):
        require(start < stop and (not i or targets[i - 1] < start), 'overlapping calls')
        events = rows[start + 1:stop]
        name = '.uno:JumpToPrevCell' if rows[start][4] == 'previous' else '.uno:JumpToNextCell'
        if mode == 'kit-cells':
            receipt, = [json.loads(r[4]) for r in events if r[3] == 'callback.16']
            require(receipt['commandName'] == name, 'foreign command')
            result.append((receipt['success'], receipt['result']))
        else:
            state, = [r[4] for r in events if r[3] == 'dispatch.state']
            value, = [r[4] for r in events if r[3] == 'dispatch.value']
            result.append((state, value))
    return result


if __name__ == '__main__':
    program, build = (Path(x).resolve(strict=True) for x in sys.argv[1:])
    root = Path(os.environ['LM_TEST_EVIDENCE']).resolve(strict=True) / 'cell-dispatch'
    root.mkdir(mode=0o700)
    kit = observe(program, build, root / 'kit', 'kit-cells')
    typed = observe(program, build, root / 'typed', 'uno-cells')
    # Characterize the negative control. Never equate dispatch success with movement.
    require(kit == [(True, {'type': 'boolean'})] * 6 + [(False, {'type': 'void'})],
            'pinned LOK serialization changed, inspect the raw replies')
    require(typed == [('success', 'false')] + [('success', 'true')] * 5 + [('failure', 'void')],
            'typed outcomes disagree with movement')
    print('Previous cell at A1 and B1 has identical Kit success and result fields.')
    print('Typed results distinguished both. No physical Tab completion was measured.')
