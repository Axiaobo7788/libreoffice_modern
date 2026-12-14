"""A cancelled write and a released document are distinct observations."""
import json
import os
from pathlib import Path
import sys

from check import probe, require


def verify(program, build, out, mode):
    written = mode in ('written-replace', 'written-payload')
    ok = probe.run(program, build / 'guard', out, mode)
    report = json.loads((out / 'result.json').read_text())
    rows = [line.split('\t', 4) for line in (out / f'{mode}.tsv').read_text().splitlines()]
    require(ok == written and report[mode + 'Exit'] == (0 if written else 10),
            mode + ': unexpected outcome')
    require(report['observationComplete'] and report['reloadExit'] == 0, mode + ': incomplete')
    expected = probe.EXPECTED if written else [probe.EXPECTED[0], '', '', '']
    for stage in ('filled', 'reloaded'):
        require(report[stage]['cells'] == expected, mode + ': incorrect ' + stage)
    events = [row[3] for row in rows if not row[3].startswith('callback.')]
    order = ['paste.enqueued']
    if mode in probe.PAYLOAD_CASES:
        order.append('caller.reused.clipboard.replaced')
    if written:
        order += ['target.check', 'paste.B.issue', 'native.true', 'paste.B.readback',
                  'outcome.ready', 'close.request', 'cancel.lost']
    else:
        order += ['close.request', 'cancel.won', 'cancel.before-access', 'outcome.ready']
    order += ['close.held', 'document.refs.released']
    if mode in probe.PAYLOAD_CASES:
        order.append('kit.request' if written else 'kit.second')
    order += ['paste.B.return'] if written else ['rejected.cancelled']
    order += ['paragraph', 'save.issue', 'save.return', 'document.destroyed']
    if mode in probe.REPLACE_CASES:
        order += ['replacement.open', 'replacement.saved']
        require(report['replacement']['cells'] == [''] * 4, 'write leaked to replacement')
    order += ['closed']
    require(events[events.index('paste.enqueued'):] == order, mode + ': callback order')
    require([r[4] for r in rows if r[3] == 'cursor.object'] == ['A1', 'B1'], mode + ': cursor')
    require([r[4] for r in rows if r[3] == 'save.return'] == ['true'], mode + ': save')
    for event in ('target.check', 'paste.B.issue', 'native.true', 'paste.B.readback'):
        require(events.count(event) == int(written), mode + ': ' + event)
    thread, = [r[2] for r in rows if r[3] == 'paste.enqueued']
    require(thread != rows[0][2], mode + ': expected VCL scheduling')
    require(all(r[2] == thread for r in rows if r[3] in ('cancel.before-access', 'target.check')),
            mode + ': unexpected callback thread')


if __name__ == '__main__':
    program, build = (Path(x).resolve(strict=True) for x in sys.argv[1:])
    root = Path(os.environ['LM_TEST_EVIDENCE']).resolve(strict=True) / 'lifetime'
    root.mkdir(mode=0o700)
    for case in ('cancel-close', *probe.REPLACE_CASES, *probe.PAYLOAD_CASES):
        verify(program, build, root / case, case)
    print('Verified cancellation, late close, replacement and request-owned paste data.')
