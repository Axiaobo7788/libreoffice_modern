"""Verify identity-correlated Writer field update, Undo/Redo and saved ODT state."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
from xml.etree import ElementTree
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile

MIME = 'application/vnd.oasis.opendocument.text'
TEXT = '{urn:oasis:names:tc:opendocument:xmlns:text:1.0}'


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def generate(path):
    content = """<?xml version="1.0" encoding="UTF-8"?>
<office:document-content office:version="1.3"
 xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0"
 xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0">
 <office:body><office:text>
  <text:p><text:bookmark-ref text:reference-format="text" text:ref-name="LM_First">First target</text:bookmark-ref>x<text:bookmark-ref text:reference-format="text" text:ref-name="LM_Second">Second target</text:bookmark-ref></text:p>
  <text:p><text:bookmark-start text:name="LM_Second"/>Second target<text:bookmark-end text:name="LM_Second"/></text:p>
  <text:p><text:bookmark-start text:name="LM_First"/>First target<text:bookmark-end text:name="LM_First"/></text:p>
 </office:text></office:body>
</office:document-content>
"""
    manifest = """<?xml version="1.0" encoding="UTF-8"?>
<manifest:manifest manifest:version="1.3"
 xmlns:manifest="urn:oasis:names:tc:opendocument:xmlns:manifest:1.0">
 <manifest:file-entry manifest:full-path="/" manifest:version="1.3" manifest:media-type="application/vnd.oasis.opendocument.text"/>
 <manifest:file-entry manifest:full-path="content.xml" manifest:media-type="text/xml"/>
</manifest:manifest>
"""
    with ZipFile(path, 'x', ZIP_DEFLATED) as archive:
        archive.writestr('mimetype', MIME, compress_type=ZIP_STORED)
        archive.writestr('content.xml', content)
        archive.writestr('META-INF/manifest.xml', manifest)


def references(path):
    with ZipFile(path) as archive:
        root = ElementTree.fromstring(archive.read('content.xml'))
    return [''.join(node.itertext()) for node in root.iter(TEXT + 'bookmark-ref')]


def rows(path):
    return [json.loads(line) for line in path.read_bytes().splitlines()]


def history(receipt, before, after, redo_before=0, redo_after=0):
    assert receipt['history'] == {
        'undoBefore': before, 'undoAfter': after,
        'redoBefore': redo_before, 'redoAfter': redo_after}


def verify_writable(events):
    assert events[0]['version']['ProductVersion'] == '26.8'
    assert events[-1] == {'joined': True}
    samples = {event['label']: event['state'] for event in events if 'label' in event}
    operations = {event['operation']: event['receipt'] for event in events
                  if 'operation' in event}
    assert list(operations) == [
        'invalid', 'foreign', 'absent', 'different', 'apply', 'redo-refresh']
    first = samples['first']['identity']
    second = samples['second']['identity']
    assert first != second and samples['first-again']['identity'] == first
    assert samples['between']['status'] == 'none'
    assert operations['invalid']['status'] == 'invalid'
    assert operations['foreign']['status'] == 'stale'
    assert operations['absent']['status'] == 'none'
    assert operations['different']['status'] == 'stale'
    for name in ('invalid', 'foreign', 'absent', 'different'):
        history(operations[name], 0, 0)
        assert operations[name]['modified'] == {'before': False, 'after': False}
    applied = operations['apply']
    assert applied['status'] == 'applied'
    assert applied['identity'] == applied['identityAfter'] == first
    assert isinstance(applied['expandedChanged'], bool)
    history(applied, 1, 1)
    assert applied['modified'] == {'before': True, 'after': True}
    refreshed = operations['redo-refresh']
    assert refreshed['status'] in ('applied', 'unchanged')
    assert refreshed['identity'] == refreshed['identityAfter'] == first
    assert refreshed['expandedChanged'] == (refreshed['status'] == 'applied')
    history(refreshed, 1, 1)
    assert refreshed['modified'] == {'before': True, 'after': True}
    assert samples['after-update']['identity'] == first
    assert samples['after-undo']['identity'] == first
    assert samples['after-redo']['identity'] == first
    paragraphs = {event['label']: event['paragraph']['content'] for event in events
                  if 'label' in event}
    assert paragraphs['first'] == 'First targetxSecond target'
    assert paragraphs['target-edited'] == 'First targeZt'
    assert paragraphs['before-update'] == 'First targetxSecond target'
    assert paragraphs['after-update'] == 'First targeZtxSecond target'
    assert paragraphs['after-undo'] == 'First targetxSecond target'
    assert paragraphs['after-redo'] == 'First targeZtxSecond target'
    counts = {event['label']: (event['undo'], event['redo']) for event in events
              if 'label' in event}
    assert counts['target-edited'] == (1, 0)
    assert counts['after-update'] == (1, 0)
    assert counts['after-undo'] == (0, 1)
    assert counts['after-redo'] == (1, 0)
    replies = [event['reply']['commandName'] for event in events if 'reply' in event]
    assert replies == ['.uno:GoToEndOfDoc', '.uno:GoToStartOfDoc', '.uno:Undo',
                       '.uno:GoToStartOfDoc', '.uno:Redo', '.uno:GoToStartOfDoc']


def verify_readonly(events):
    operations = {event['operation']: event['receipt'] for event in events
                  if 'operation' in event}
    assert list(operations) == ['invalid', 'foreign', 'readonly']
    assert operations['invalid']['status'] == 'invalid'
    assert operations['foreign']['status'] == 'stale'
    assert operations['readonly']['status'] == 'readonly'
    for receipt in operations.values():
        history(receipt, 0, 0)
        assert receipt['modified'] == {'before': False, 'after': False}
    assert events[-1] == {'joined': True}


def exercise(program, probe, source, root, mode):
    run = root / mode
    run.mkdir()
    owned = run / 'input.odt'
    shutil.copyfile(source, owned)
    if mode == 'readonly':
        owned.chmod(0o400)
    paths = {name: run / f'{name}.odt' for name in ('output', 'undone', 'redone')}
    env = dict(PROGRAM=str(program), PROFILE=(run / 'profile').as_uri(),
               INPUT=owned.as_uri(), OUTPUT=paths['output'].as_uri(),
               UNDONE=paths['undone'].as_uri(), REDONE=paths['redone'].as_uri(),
               MODE=mode, PATH='/usr/bin:/bin', LANG='C.UTF-8',
               SAL_USE_VCLPLUGIN='svp', SAL_LOK_OPTIONS='unipoll',
               VCL_HIDE_WINDOWS='1', SAL_DISABLE_OPENCL='1',
               OOO_DISABLE_RECOVERY='1', DBUS_SESSION_BUS_ADDRESS='disabled:',
               URE_BOOTSTRAP=(program / 'fundamentalrc').as_uri())
    for key in ('HOME', 'TMPDIR', 'XDG_CONFIG_HOME', 'XDG_DATA_HOME',
                'XDG_CACHE_HOME', 'XDG_RUNTIME_DIR'):
        (run / key).mkdir(mode=0o700)
        env[key] = str(run / key)
    with (run / 'events.jsonl').open('xb') as stdout, \
         (run / 'stderr').open('xb') as stderr:
        result = subprocess.run([probe], cwd=run, env=env, timeout=40,
                                stdout=stdout, stderr=stderr)
    assert result.returncode == 0 and not (run / 'stderr').read_bytes()
    events = rows(run / 'events.jsonl')
    (verify_readonly if mode == 'readonly' else verify_writable)(events)
    if mode == 'readonly':
        assert references(owned) == ['First target', 'Second target']
        assert not any(path.exists() for path in paths.values())
    else:
        assert references(paths['output']) == ['First targeZt', 'Second target']
        assert not paths['undone'].exists() and not paths['redone'].exists()
    return {'exit': result.returncode, 'events': sha(run / 'events.jsonl'),
            'stderr': sha(run / 'stderr'),
            'files': {name: sha(path) for name, path in paths.items() if path.exists()}}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('program', type=Path)
    parser.add_argument('probe', type=Path)
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    root = args.out.resolve()
    local = Path(__file__).resolve().parents[2] / '.local'
    if (not __debug__ or root.exists() or not root.is_relative_to(local.resolve())
            or not args.program.resolve().is_dir() or not args.probe.resolve().is_file()):
        parser.error('Use active assertions, a fresh .local output and reviewed runtime/probe')
    root.mkdir(mode=0o700)
    source = root / 'source.odt'
    generate(source)
    report = {'source': sha(source), 'probe': sha(args.probe.resolve()),
              'driver': sha(Path(__file__)),
              'runtimeLibraries': {
                  name: sha(args.program.resolve() / name)
                  for name in ('libsofficeapp.so', 'libswlo.so', 'libvcllo.so')},
              'writable': exercise(args.program.resolve(), args.probe.resolve(), source,
                                   root, 'writable'),
              'readonly': exercise(args.program.resolve(), args.probe.resolve(), source,
                                   root, 'readonly')}
    with (root / 'report.json').open('x') as stream:
        json.dump(report, stream, indent=2)
    print('Verified identity-correlated field update, fail-closed boundaries, '
          'non-polluting history, source Undo/Redo and saved ODT state')


if __name__ == '__main__':
    main()
