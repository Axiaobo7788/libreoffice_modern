"""Pinned SVP Writer count differential on generated documents only."""
import argparse
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile
from zipfile import ZipFile, ZipInfo

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
PAIR = runpy.run_path(str(HERE / 'check-kit-pair.py'))
sha = PAIR['sha']


def verify(path, pin):
    runtime = path / 'runtime'
    manifest = runtime / 'manifest.json'
    assert sha(manifest) == pin
    data = json.loads(manifest.read_bytes())
    assert data['experimental'] is True and data['sourceCommit'] == PAIR['REFERENCE']['BUILD']
    inventory = {f['path']: f['sha256'] for f in data['files']}
    assert PAIR['inventory'](runtime) == dict(inventory, **{'manifest.json': pin})
    return inventory


def exercise(runtime, exe, mode, sample, other, out, *, writer_worker=False):
    out.mkdir()
    program = runtime / 'program'
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        root = Path(tmp)
        doc, locked = root / 'a.odt', root / 'b.odt'
        shutil.copyfile(sample, doc)
        shutil.copyfile(other, locked)
        locked.chmod(0o400)
        assert not os.access(locked, os.W_OK)
        env = dict(PROGRAM=str(program), PROFILE=(root / 'profile').as_uri(),
                   MODE=mode, INPUT=doc.as_uri(), OTHER=locked.as_uri(),
                   OUTPUT=(out / 'result.odt').as_uri(), UNDONE=(out / 'undone.odt').as_uri(),
                   PATH='/usr/bin:/bin',
                   LANG='C.UTF-8', SAL_USE_VCLPLUGIN='svp', SAL_LOK_OPTIONS='unipoll',
                   VCL_HIDE_WINDOWS='1', SAL_DISABLE_OPENCL='1', OOO_DISABLE_RECOVERY='1',
                   DBUS_SESSION_BUS_ADDRESS='disabled:',
                   URE_BOOTSTRAP=(program / 'fundamentalrc').as_uri())
        for key in ('HOME', 'TMPDIR', 'XDG_CONFIG_HOME', 'XDG_DATA_HOME',
                    'XDG_CACHE_HOME', 'XDG_RUNTIME_DIR'):
            (root / key).mkdir(mode=0o700)
            env[key] = str(root / key)
        trace, errors = out / ('trace.tsv' if writer_worker else 'events.jsonl'), out / 'stderr'
        with trace.open('xb') as log, errors.open('xb') as err:
            command = [exe, '--worker'] if writer_worker else [exe]
            rc = subprocess.run(command, cwd=root, env=env, timeout=35,
                                stdout=log, stderr=err).returncode
        assert sha(doc) == sha(sample) and sha(locked) == sha(other)
    print(mode, 'exit', rc, flush=True)
    return dict(exit=rc, events=sha(trace), errors=sha(errors), input=sha(sample))


def verify_trace(path, mode):
    events = [json.loads(line) for line in path.read_bytes().splitlines()]
    assert events[0]['version'] == dict(ProductName='LibreOfficeDev', ProductVersion='26.8',
                                        ProductExtension='.3.1', BuildId='')
    assert events[-1] == {'joined': True}
    samples = [e for e in events if 'label' in e]
    labels = ['open']
    if mode in ('edit', 'undo'):
        labels += ['edit'] + (['partial'] if mode == 'edit' else []) + ['selection']
        replies = [(e['reply']['commandName'], e['other']) for e in events if 'reply' in e]
        assert replies == ([('.uno:SelectAll', False), ('.uno:Undo', False)] if mode == 'undo'
                           else [('.uno:StartOfParaSel', False), ('.uno:SelectAll', False),
                                 ('.uno:SelectAll', True)])
    if mode == 'undo':
        labels += ['undo']
    if mode == 'edit':
        labels += ['locked', 'locked-selection', 'after-foreign']
        assert [json.loads(e['inactive']) for e in events if 'inactive' in e] == [{}]
    assert [s['label'] for s in samples] == labels
    views = {}
    for e in samples:
        state = e['before']
        assert state == e['after']
        case = e['label']
        locked = case in ('locked', 'locked-selection', 'after-foreign')
        edited = case in ('edit', 'partial', 'selection') or mode == 'reopen'
        selected = case in ('selection', 'locked-selection', 'after-foreign')
        assert state['access']['modelReadOnly'] == str(locked).lower()
        assert state['view'] >= 0 and views.setdefault(locked, state['view']) == state['view']
        assert int(state['undo']) == int(edited and mode in ('edit', 'undo'))
        assert int(state['redo']) == int(case == 'undo')
        if mode == 'control':
            assert e['raw'] == ''
            continue
        text = 'Only two words' if locked else ('Alpha 中文 Start\nEnd' if edited else 'Start\nEnd')
        assert state['selection'] == ('Alpha 中文 ' if case == 'partial' else text if selected else '')
        expected = dict(words=3 if locked else 5 if edited else 2,
                        characters=len(text.replace('\n', '')),
                        charactersNoSpaces=len(''.join(text.split())),
                        asianWords=2 if edited else 0)
        blank = dict.fromkeys(expected, 0)
        selection = expected if selected else blank
        if case == 'partial':
            selection = dict(words=3, characters=9, charactersNoSpaces=7, asianWords=2)
        assert json.loads(e['raw']) == dict(viewId=state['view'], document=expected,
                                            selection=selection, comments=0)
    if mode == 'edit':
        assert views[True] != views[False]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('control', 'control_sha', 'candidate', 'candidate_sha', 'probe', 'out'):
        parser.add_argument(key, type=str if key.endswith('_sha') else Path)
    a = parser.parse_args()
    out = a.out.resolve()
    local = ROOT / '.local'
    if not __debug__ or local.is_symlink() or a.out.is_symlink() or out.exists() or not all(
            p.resolve().is_relative_to(local) for p in (a.control, a.candidate, a.probe, out)):
        parser.error('Use active assertions, reviewed private inputs and a fresh .local output')
    base, candidate = a.control.resolve(strict=True), a.candidate.resolve(strict=True)
    probe = a.probe.resolve(strict=True)
    old, new = verify(base, a.control_sha), verify(candidate, a.candidate_sha)
    assert set(old) == set(new) and {k for k in old if old[k] != new[k]} == {'program/libswlo.so'}
    out.mkdir(mode=0o700)
    seed, other = out / 'seed.odt', out / 'other.odt'
    runpy.run_path(str(HERE.parent / 'stock-lok/reproduce.py'))['generate'](seed, with_table=False)
    with ZipFile(seed) as src, ZipFile(other, 'x') as dst:
        for name in src.namelist():
            data = src.read(name)
            if name == 'content.xml':
                data = data.replace(b'<text:p>Start</text:p>', b'<text:p>Only two words</text:p>')
                data = data.replace(b'<text:p>End</text:p>', b'')
            dst.writestr(ZipInfo(name), data)
    report = dict(control=a.control_sha, candidate=a.candidate_sha, probe=sha(probe),
                  driver=sha(Path(__file__)), source=sha(HERE / 'kit-count.cxx'), other=sha(other))
    result = out / 'edit/result.odt'
    modes = ('control', 'edit', 'undo', 'reopen')
    for mode in modes:
        if mode == 'reopen' and not result.exists():
            break
        stage = base if mode == 'control' else candidate
        report[mode] = exercise(stage / 'runtime', probe, mode, result if mode == 'reopen' else seed,
                                other, out / mode)
    inspect = runpy.run_path(str(HERE / 'check-model-open.py'))['inspect']
    for export in (result, out / 'undo/result.odt', out / 'undo/undone.odt'):
        if export.exists():
            report[str(export.relative_to(out))] = inspect(export)
    with (out / 'report.json').open('x') as f:
        json.dump(report, f, indent=2)
    assert report['probe'] == sha(probe)
    assert verify(base, a.control_sha) == old and verify(candidate, a.candidate_sha) == new
    for mode in modes:
        verify_trace(out / mode / 'events.jsonl', mode)
    for key in ('edit/result.odt', 'undo/result.odt', 'undo/undone.odt'):
        title = 'Start' if key.endswith('undone.odt') else 'Alpha 中文 Start'
        assert report[key]['paragraphs'] == [title, 'End'] and report[key]['cells'] == []
    print('Verified counts, selection, history, readonly, view ownership and export/reload')
    for mode in modes:
        assert report[mode]['exit'] == 0, f'{mode} failed. Check the command replies separately.'


if __name__ == '__main__':
    main()
