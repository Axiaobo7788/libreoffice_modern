"""Verify the manifest-bound current Writer field identity on generated ODTs."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile
from zipfile import ZIP_STORED, ZipFile, ZipInfo

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
KIT = runpy.run_path(str(HERE / 'check-kit-count.py'))
MIME = 'application/vnd.oasis.opendocument.text'


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def generate(path):
    content = """<?xml version="1.0" encoding="UTF-8"?>
<office:document-content office:version="1.3"
 xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0"
 xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0">
 <office:body><office:text>
  <text:p><text:bookmark-ref text:reference-format="text" text:ref-name="LM_First">First</text:bookmark-ref>x<text:bookmark-ref text:reference-format="text" text:ref-name="LM_Second">Second</text:bookmark-ref></text:p>
  <text:p><text:bookmark-start text:name="LM_First"/>First target<text:bookmark-end text:name="LM_First"/></text:p>
  <text:p><text:bookmark-start text:name="LM_Second"/>Second target<text:bookmark-end text:name="LM_Second"/></text:p>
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
    with ZipFile(path, 'x') as archive:
        mime = ZipInfo('mimetype')
        mime.compress_type = ZIP_STORED
        archive.writestr(mime, MIME)
        archive.writestr(ZipInfo('content.xml'), content)
        archive.writestr(ZipInfo('META-INF/manifest.xml'), manifest)


def rows(path):
    return [json.loads(line) for line in path.read_bytes().splitlines()]


def available(value, view, readonly):
    assert set(value) == {'schema', 'status', 'viewId', 'identity', 'typeId', 'readOnly'}
    assert value['schema'] == 1 and value['status'] == 'available'
    assert value['viewId'] == view and value['typeId'] == 12
    assert value['readOnly'] is readonly
    assert isinstance(value['identity'], str) and value['identity'].isdigit()
    assert int(value['identity']) > 0
    return value['identity']


def none(value, view):
    assert value == {'schema': 1, 'status': 'none', 'viewId': view}


def unavailable(value):
    assert value == {'schema': 1, 'status': 'unavailable'}


def verify_writable(path):
    events = rows(path)
    assert events[0]['version'] == {
        'ProductName': 'LibreOfficeDev', 'ProductVersion': '26.8',
        'ProductExtension': '.3.1', 'BuildId': ''}
    assert events[-1] == {'joined': True}
    samples = {event['label']: event for event in events if 'label' in event}
    assert list(samples) == [
        'first', 'between', 'second', 'between-back', 'first-return',
        'first-selected', 'deleted', 'after-undo', 'after-redo',
        'after-restore', 'inactive', 'other', 'back']
    view = samples['first']['view']
    assert view >= 0
    first = available(samples['first']['state'], view, False)
    none(samples['between']['state'], view)
    second = available(samples['second']['state'], view, False)
    none(samples['between-back']['state'], view)
    assert first != second
    assert available(samples['first-return']['state'], view, False) == first
    assert available(samples['first-selected']['state'], view, False) == first
    none(samples['deleted']['state'], view)
    after_undo = available(samples['after-undo']['state'], view, False)
    assert after_undo not in {first, second}
    none(samples['after-redo']['state'], view)
    after_restore = available(samples['after-restore']['state'], view, False)
    assert after_restore not in {first, second, after_undo}
    unavailable(samples['inactive']['state'])
    other_view = samples['other']['view']
    assert other_view >= 0 and other_view != view
    available(samples['other']['state'], other_view, False)
    assert samples['back']['view'] == view
    assert available(samples['back']['state'], view, False) == after_restore
    expected_history = {
        'first': (0, 0), 'between': (0, 0), 'second': (0, 0),
        'between-back': (0, 0), 'first-return': (0, 0),
        'first-selected': (0, 0), 'deleted': (1, 0),
        'after-undo': (0, 1), 'after-redo': (1, 0),
        'after-restore': (0, 1), 'inactive': (0, 1), 'other': (0, 0),
        'back': (0, 1)}
    assert {label: (sample['undo'], sample['redo'])
            for label, sample in samples.items()} == expected_history
    replies = [event['reply'] for event in events if 'reply' in event]
    assert [reply['commandName'] for reply in replies] == [
        '.uno:Undo', '.uno:GoToStartOfDoc', '.uno:Redo',
        '.uno:GoToStartOfDoc', '.uno:Undo', '.uno:GoToStartOfDoc']
    assert all(reply['success'] is True for reply in replies)


def verify_readonly(path):
    events = rows(path)
    assert events[0]['version']['ProductVersion'] == '26.8'
    assert events[-1] == {'joined': True}
    samples = {event['label']: event for event in events if 'label' in event}
    assert list(samples) == [
        'first', 'between', 'second', 'between-back', 'first-return',
        'inactive', 'other', 'back']
    view = samples['first']['view']
    identity = available(samples['first']['state'], view, True)
    # Read-only Kit key events are rejected in this runtime. The important
    # contract is immutable identity/history and explicit read-only state, not
    # pretending that rejected navigation moved between fields.
    for label in ('between', 'second', 'between-back', 'first-return', 'back'):
        assert samples[label]['view'] == view
        assert available(samples[label]['state'], view, True) == identity
    unavailable(samples['inactive']['state'])
    other_view = samples['other']['view']
    assert other_view != view
    available(samples['other']['state'], other_view, True)
    assert all((sample['undo'], sample['redo']) == (0, 0)
               for sample in samples.values())
    assert not any('reply' in event for event in events)


def exercise(program, probe, sample, other, output, mode):
    output.mkdir()
    with tempfile.TemporaryDirectory(dir=output) as temporary:
        root = Path(temporary)
        source, foreign = root / 'input.odt', root / 'other.odt'
        shutil.copyfile(sample, source)
        shutil.copyfile(other, foreign)
        if mode == 'readonly':
            source.chmod(0o400)
            foreign.chmod(0o400)
        env = dict(PROGRAM=str(program), PROFILE=(root / 'profile').as_uri(),
                   INPUT=source.as_uri(), OTHER=foreign.as_uri(), MODE=mode,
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
        source_after, foreign_after = sha(source), sha(foreign)
    return {'exit': result.returncode, 'input': sha(sample),
            'inputAfter': source_after, 'other': sha(other),
            'otherAfter': foreign_after, 'events': sha(output / 'events.jsonl'),
            'stderr': sha(output / 'stderr')}


def verify_contract(stage, pin):
    inventory = KIT['verify'](stage, pin)
    manifest = json.loads((stage / 'runtime/manifest.json').read_bytes())
    contract = manifest['engineContract']
    assert contract['abi'] == 'lok26-unstable-tail-v3'
    assert contract['capabilities'][-1] == {
        'id': 'writer.current-field-identity', 'version': 1,
        'binding': 'currentFieldIdentity'}
    field = manifest['currentFieldIdentity']
    assert field['source'] == manifest['characterState']['source']
    assert field['header'] == manifest['characterTransaction']['header']
    assert field['libraries'] == {
        'office': inventory['program/libsofficeapp.so'],
        'writer': inventory['program/libswlo.so'],
        'vcl': inventory['program/libvcllo.so']}
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage', type=Path)
    parser.add_argument('pin')
    parser.add_argument('probe', type=Path)
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    local = ROOT / '.local'
    out = args.out.resolve()
    stage = args.stage.resolve(strict=True)
    probe = args.probe.resolve(strict=True)
    if (not __debug__ or local.is_symlink() or args.out.is_symlink() or out.exists()
            or not out.is_relative_to(local.resolve())
            or not stage.is_relative_to(local.resolve())):
        parser.error('Use active assertions, a reviewed private stage and fresh .local output')
    manifest = verify_contract(stage, args.pin)
    out.mkdir(mode=0o700)
    sample, other = out / 'fields.odt', out / 'other.odt'
    generate(sample)
    generate(other)
    report = {
        'source': sha(HERE / 'kit-current-field-identity.cxx'),
        'driver': sha(Path(__file__)), 'probe': sha(probe),
        'manifest': args.pin, 'input': sha(sample), 'other': sha(other),
        'runtime': {
            'sourceCommit': manifest['sourceCommit'],
            'office': sha(stage / 'runtime/program/libsofficeapp.so'),
            'writer': sha(stage / 'runtime/program/libswlo.so'),
            'vcl': sha(stage / 'runtime/program/libvcllo.so')}}
    program = stage / 'runtime/program'
    for name, mode in (('writable', 'writable'), ('restart', 'writable'),
                       ('readonly', 'readonly')):
        report[name] = exercise(program, probe, sample, other, out / name, mode)
        assert report[name]['exit'] == 0
        assert report[name]['input'] == report[name]['inputAfter'] == report['input']
        assert report[name]['other'] == report[name]['otherAfter'] == report['other']
        assert not (out / name / 'stderr').read_bytes()
        (verify_readonly if mode == 'readonly' else verify_writable)(
            out / name / 'events.jsonl')
    with (out / 'report.json').open('x') as stream:
        json.dump(report, stream, indent=2)
    assert verify_contract(stage, args.pin) == manifest
    print('Verified current-field identity, lifecycle replacement, read-only state, '
          'document/view scope, process restart and manifest admission')


if __name__ == '__main__':
    main()
