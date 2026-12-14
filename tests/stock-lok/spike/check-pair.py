"""Admit two requests together. Verify that only a settled write permits the next Tab."""
import json
import os
from pathlib import Path
import sys

from check import probe, require


def check_case(program, build, root, mode):
    out = root / mode
    try:
        ok = probe.run(program, build / 'guard', out, mode)
    except probe.UncertainEffect:
        if mode != 'pair-move':
            raise
        ok = False
    report = json.loads((out / 'result.json').read_text())
    rows = [line.split('\t', 4) for line in (out / (mode + '.tsv')).read_text().splitlines()]
    names = [r[3] for r in rows]

    def event(name):
        row, = [r for r in rows if r[3] == name]
        return row

    def order(*keys):
        seq = [int(event(k)[0]) for k in keys]
        require(seq == sorted(seq), f'{mode}: {keys}')

    written = (mode != 'pair-cancel-first',
               mode not in ('pair-cancel-next', 'pair-expired', 'pair-stale', 'pair-move'))
    code = 11 if mode == 'pair-move' else 0 if all(written) else 10
    require(ok == all(written) and report[mode + 'Exit'] == code, mode + ': outcome')
    require(report['observationComplete'] and report['reloadExit'] == 0, mode + ': incomplete')
    expected = [probe.EXPECTED[0], probe.EXPECTED[1] if written[0] else '',
                'A2 value' if written[1] else '', '']
    if mode == 'pair-paragraphs':
        expected[2] = 'A2 first\nA2 second'
        current = [json.loads(r[4]) for r in rows if r[3] == 'paragraph'][-1]
        require(current['content'] == 'A2 second' and int(current['position']) == 9,
                mode + ': native paragraph after write')
    for phase in ('filled', 'reloaded'):
        require(report[phase]['cells'] == expected, mode + ': ' + phase)
    require([r[4] for r in rows if r[3] == 'cursor.object'] == ['A1', 'A2'], mode + ': cursor')
    require(event('save.return')[4] == 'true', mode + ': save')
    order('B1.admitted', 'A2.admitted', 'tab.issue', 'tab.posted', 'B1.queue',
          'B1.drained', 'A2.drained', 'save.issue', 'save.return', 'closed')
    owner = rows[0][2]
    posting = event('tab.issue')[2]
    require((posting == owner) == (mode == 'pair-owner'), mode + ': unexpected caller')
    first, second = (event(cell + '.admitted')[4] for cell in ('B1', 'A2'))
    require(0 < int(first) < int(second), mode + ': ticket reuse')
    require(event('B1.queue')[4] == first, mode + ': first ticket')
    if mode == 'pair-move':
        order('B1.target.check', 'B1.paste.B.issue', 'modify.first', 'modify.moved',
              'modify.end', 'B1.native.true', 'withheld', 'A2.cancel.before-access', 'B1.drained')
        require(event('withheld')[4] == second, mode + ': withheld wrong request')
        require(event('B1.drained')[4] == 'uncertain' and event('A2.drained')[4] == 'rejected',
                mode + ': lost uncertainty')
        require(not any(k in names for k in ('B1.paste.B.readback', 'advance', 'tab.next.issue',
                    'tab.next.posted', 'A2.queue', 'A2.target.check', 'A2.paste.B.issue',
                    'A2.native.true', 'A2.paste.B.readback')), mode + ': unsafe advance')
        return
    order('B1.paste.B.readback' if written[0] else 'B1.cancel.before-access',
          'advance', 'tab.next.issue', 'tab.next.posted', 'A2.queue', 'B1.drained')
    require(event('A2.queue')[4] == event('advance')[4] == second, mode + ': second ticket')
    require(event('tab.next.issue')[2] == posting, mode + ': unexpected second caller')
    if mode == 'pair-stale':
        require(event('A2.inject-old-id')[4] == first, mode + ': not the first ticket')
    if mode == 'pair-duplicate':
        require(event('B1.late')[4] == first, mode + ': not the first ticket')
    if mode == 'pair-replay':
        order('B1.paste.B.readback', 'turn.replay', 'turn.duplicate', 'advance')
        require(event('turn.replay')[4] == event('turn.duplicate')[4] == first, mode + ': replay ID')
    if mode.startswith('pair-cancel'):
        require(event('cancel.won')[4] == (second if written[0] else first), mode + ': cancellation')

    for cell, sent in zip(('B1.', 'A2.'), written):
        require(event(cell + 'drained')[4] == ('confirmed' if sent else 'rejected'), mode + ': result')
        for name in ('target.check', 'paste.B.issue', 'native.true', 'paste.B.readback'):
            require(names.count(cell + name) == int(sent), mode + ': ' + cell + name)
        if sent:
            entered = cell + 'target.check'
            order(cell + 'queue', entered, cell + 'paste.B.issue', cell + 'native.true',
                  cell + 'paste.B.readback', cell + 'drained')
        else:
            entered = cell + ('cancel.before-access' if mode.startswith('pair-cancel')
                              else 'refused.before-access')
            order(cell + 'queue', entered, cell + 'drained')
        require(event(entered)[2] != owner, mode + ': expected VCL delivery')
        if mode != 'pair-owner':
            require(event(entered)[2] == posting, mode + ': changed VCL thread')
    if all(written):
        order('B1.paste.B.readback', 'A2.target.check')


if __name__ == '__main__':
    program, build = (Path(x).resolve(strict=True) for x in sys.argv[1:])
    root = Path(os.environ['LM_TEST_EVIDENCE']).resolve(strict=True) / 'pair'
    root.mkdir(mode=0o700)
    for case in probe.PAIR_CASES:
        check_case(program, build, root, case)
    print('Two independent paste requests checked. Physical Tab attribution remains open.')
