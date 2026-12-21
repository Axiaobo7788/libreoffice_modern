"""Prove the bounded Writer character transaction on generated ODT input."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import subprocess
import tempfile
from zipfile import ZipFile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
STATE = runpy.run_path(str(HERE / 'check-character-state.py'))


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def exercise(program, probe, sample, output, mode):
    output.mkdir()
    with tempfile.TemporaryDirectory(dir=output) as temporary:
        root = Path(temporary)
        source = root / 'input.odt'
        source.write_bytes(sample.read_bytes())
        if mode == 'readonly':
            source.chmod(0o400)
        env = dict(PROGRAM=str(program), PROFILE=(root / 'profile').as_uri(),
                   INPUT=source.as_uri(), OUTPUT=(output / 'applied.odt').as_uri(),
                   UNDONE=(output / 'undone.odt').as_uri(),
                   REDONE=(output / 'redone.odt').as_uri(), MODE=mode,
                   PATH='/usr/bin:/bin', LANG='C.UTF-8', SAL_USE_VCLPLUGIN='svp',
                   SAL_LOK_OPTIONS='unipoll', VCL_HIDE_WINDOWS='1',
                   SAL_DISABLE_OPENCL='1', OOO_DISABLE_RECOVERY='1',
                   DBUS_SESSION_BUS_ADDRESS='disabled:',
                   URE_BOOTSTRAP=(program / 'fundamentalrc').as_uri())
        for key in ('HOME', 'TMPDIR', 'XDG_CONFIG_HOME', 'XDG_DATA_HOME',
                    'XDG_CACHE_HOME', 'XDG_RUNTIME_DIR'):
            (root / key).mkdir(mode=0o700)
            env[key] = str(root / key)
        with (output / 'events.jsonl').open('xb') as stdout, \
             (output / 'stderr').open('xb') as stderr:
            result = subprocess.run([probe], cwd=root, env=env, timeout=35,
                                    stdout=stdout, stderr=stderr)
        source_after = sha(source)
    return dict(exit=result.returncode, input=sha(sample), sourceAfter=source_after,
                events=sha(output / 'events.jsonl'), stderr=sha(output / 'stderr'))


def rows(path):
    return [json.loads(line) for line in path.read_bytes().splitlines()]


def exact_state(value, view, schema=1):
    assert value['schema'] == schema and value['viewId'] == view
    assert value['fontName'] == {'state': 'uniform', 'value': 'Liberation Sans'}
    assert value['fontHeightTwips'] == {'state': 'uniform', 'value': 360}
    assert value['fontWeight']['state'] == 'uniform' and value['fontWeight']['bold'] is True
    assert value['fontPosture']['state'] == 'uniform' and value['fontPosture']['italic'] is True
    # The authoritative state query additionally carries the native enum value;
    # the bounded mutation receipt intentionally carries only the semantic bool.
    assert set(value['fontWeight']) <= {'state', 'bold', 'value'}
    assert set(value['fontPosture']) <= {'state', 'italic', 'value'}
    if 'value' in value['fontWeight']:
        assert type(value['fontWeight']['value']) is int
    if 'value' in value['fontPosture']:
        assert type(value['fontPosture']['value']) is int


def verify_writable(path):
    events = rows(path)
    assert events[0]['version']['ProductVersion'] == '26.8'
    assert events[0]['version']['ProductExtension'] == '.3.1'
    assert events[-1] == {'joined': True}
    samples = {event['label']: event for event in events if 'label' in event}
    assert list(samples) == ['before', 'after', 'repeat', 'undo', 'redo']
    assert [(samples[name]['undo'], samples[name]['redo']) for name in samples] == [
        (0, 0), (1, 0), (1, 0), (0, 1), (1, 0)]
    assert all(samples[name]['selectionType'] != 0 for name in samples)
    view = samples['before']['view']
    assert view >= 0 and all(samples[name]['view'] == view for name in samples)
    assert all(samples[name]['state']['viewId'] == view for name in samples)
    assert all(samples['before']['state'][name]['state'] == 'mixed'
               for name in ('fontName', 'fontHeightTwips', 'fontWeight', 'fontPosture'))
    exact_state(samples['after']['state'], view)
    exact_state(samples['repeat']['state'], view)
    assert samples['undo']['state'] == samples['before']['state']
    exact_state(samples['redo']['state'], view)
    transactions = [event for event in events if 'transaction' in event]
    assert [event['transaction'] for event in transactions] == ['first', 'repeat']
    first, repeat = (event['receipt'] for event in transactions)
    assert first['schema'] == repeat['schema'] == 2
    assert first['status'] == 'applied' and repeat['status'] == 'unchanged'
    assert first['history'] == {
        'undoBefore': 0, 'undoAfter': 1, 'redoBefore': 0, 'redoAfter': 0}
    assert repeat['history'] == {
        'undoBefore': 1, 'undoAfter': 1, 'redoBefore': 0, 'redoAfter': 0}
    exact_state(first, view, schema=2)
    assert repeat == {
        'schema': 2, 'viewId': view, 'status': 'unchanged',
        'history': {'undoBefore': 1, 'undoAfter': 1,
                    'redoBefore': 0, 'redoAfter': 0}}


def verify_readonly(path):
    events = rows(path)
    assert events[-1] == {'joined': True}
    samples = {event['label']: event for event in events if 'label' in event}
    assert list(samples) == ['before', 'after']
    assert [(event['undo'], event['redo']) for event in samples.values()] == [(0, 0), (0, 0)]
    assert samples['after']['state'] == samples['before']['state']
    transaction, = [event['receipt'] for event in events if event.get('transaction') == 'first']
    assert transaction == {
        'schema': 2, 'viewId': samples['before']['view'], 'status': 'readonly',
        'history': {'undoBefore': 0, 'undoAfter': 0,
                    'redoBefore': 0, 'redoAfter': 0}}


def verify_reopen(path, applied):
    events = rows(path)
    assert events[-1] == {'joined': True}
    sample, = [event for event in events if event.get('label') == 'before']
    assert (sample['undo'], sample['redo']) == (0, 0)
    if applied:
        exact_state(sample['state'], sample['view'])
    else:
        assert all(sample['state'][name]['state'] == 'mixed'
                   for name in ('fontName', 'fontHeightTwips', 'fontWeight', 'fontPosture'))
    assert not any('transaction' in event for event in events)


def xml_sha(path):
    with ZipFile(path) as archive:
        assert archive.testzip() is None
        data = archive.read('content.xml')
    return hashlib.sha256(data).hexdigest(), data.decode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('program', type=Path)
    parser.add_argument('probe', type=Path)
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    local = ROOT / '.local'
    out = args.out.resolve()
    if (not __debug__ or local.is_symlink() or out.exists() or args.out.is_symlink()
            or not out.is_relative_to(local.resolve())):
        parser.error('Use active assertions and a fresh private output below .local')
    program = args.program.resolve(strict=True)
    probe = args.probe.resolve(strict=True)
    out.mkdir(mode=0o700)
    seed = out / 'seed.odt'
    STATE['generate'](seed)
    report = dict(source=sha(HERE / 'kit-character-transaction.cxx'),
                  driver=sha(Path(__file__)), probe=sha(probe), input=sha(seed),
                  sofficeapp=sha(program / 'libsofficeapp.so'),
                  writer=sha(program / 'libswlo.so'))
    writable = out / 'writable'
    report['writable'] = exercise(program, probe, seed, writable, 'writable')
    verify_writable(writable / 'events.jsonl')
    assert report['writable']['input'] == report['writable']['sourceAfter'] == report['input']
    for name in ('applied.odt', 'undone.odt', 'redone.odt'):
        document = writable / name
        digest, xml = xml_sha(document)
        report[name] = {'odt': sha(document), 'xml': digest}
        if name == 'undone.odt':
            assert 'Liberation Sans' not in xml
        else:
            assert 'Liberation Sans' in xml and '18pt' in xml
    assert report['applied.odt']['xml'] == report['redone.odt']['xml']
    readonly = out / 'readonly'
    report['readonly'] = exercise(program, probe, seed, readonly, 'readonly')
    verify_readonly(readonly / 'events.jsonl')
    assert report['readonly']['input'] == report['readonly']['sourceAfter'] == report['input']
    reopen = out / 'reopen'
    report['reopen'] = exercise(program, probe, writable / 'redone.odt', reopen, 'reopen')
    verify_reopen(reopen / 'events.jsonl', True)
    assert report['reopen']['input'] == report['reopen']['sourceAfter']
    reopen_undo = out / 'reopen-undo'
    report['reopenUndo'] = exercise(
        program, probe, writable / 'undone.odt', reopen_undo, 'reopen')
    verify_reopen(reopen_undo / 'events.jsonl', False)
    assert report['reopenUndo']['input'] == report['reopenUndo']['sourceAfter']
    with (out / 'report.json').open('x') as stream:
        json.dump(report, stream, indent=2)
    print('Verified one character transaction, one Undo unit, readonly refusal and save/reopen')


if __name__ == '__main__':
    main()
