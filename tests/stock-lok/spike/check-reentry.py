"""Check the outcome, native event nesting and saved text of one reentrant edit."""
import json
import os
from pathlib import Path
import sys

from check import probe, require


def verify(program, build, output, mode):
    moving = mode == 'move'
    try:
        ok = probe.run(program, build / 'guard', output, mode)
    except probe.UncertainEffect:
        if not moving:
            raise
    else:
        require(not moving and ok, 'missing uncertain effect or failed ordinary edit')

    report = json.loads((output / 'result.json').read_text())
    require(report[mode + 'Exit'] == (11 if moving else 0), 'wrong receipt')
    require(report['reloadExit'] == 0 and report['matches'] and report['observationComplete'],
            'B1 did not survive save and reload')
    events = [line.split('\t', 4) for line in (output / f'{mode}.tsv').read_text().splitlines()]
    steps = ['target.check', 'paste.B.issue', 'modify.first']
    if moving:
        steps.append('modify.moved')
    steps.extend(['modify.end', 'native.true'])
    if not moving:
        steps.append('paste.B.readback')
    nested = [row for row in events if row[3].startswith(('target.', 'paste.B.', 'modify.', 'native.'))]
    require([row[3] for row in nested] == steps + ['paste.B.uncertain' if moving else 'paste.B.return'],
            'unexpected dispatch order or repeated paste')
    threads = {row[2] for row in nested[:-1]}
    require(len(threads) == 1 and events[0][2] not in threads, 'not a nested VCL callback')
    require([row[4] for row in events if row[3] == 'after.cell'] == ['A2' if moving else 'B1'],
            'unexpected final view cursor')
    require([row[3] for row in events if row[3].startswith('listener.')] ==
            ['listener.added', 'listener.removed'], 'listener not removed')


if __name__ == '__main__':
    program, build = (Path(x).resolve(strict=True) for x in sys.argv[1:])
    root = Path(os.environ['LM_TEST_EVIDENCE']).resolve(strict=True) / 'reentry'
    root.mkdir(mode=0o700)
    for mode in ('watch', 'move'):
        verify(program, build, root / mode, mode)
    print('Both callbacks nested before paste returned. Moved cursor yielded uncertain effect, no retry.')
