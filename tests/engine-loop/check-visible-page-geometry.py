#!/usr/bin/env python3
"""Verify the atomic Writer visible-page geometry primitive against page bounds."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile

MIME = 'application/vnd.oasis.opendocument.text'


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def generate(path):
    paragraphs = ['<text:p>Visible page 1</text:p>']
    paragraphs.extend(
        f'<text:p text:style-name="PageBreak">Visible page {page}</text:p>'
        for page in range(2, 5))
    content = f'''<?xml version="1.0" encoding="UTF-8"?>
<office:document-content office:version="1.3"
 xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0"
 xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0"
 xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0"
 xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0">
 <office:automatic-styles>
  <style:style style:name="PageBreak" style:family="paragraph">
   <style:paragraph-properties fo:break-before="page"/>
  </style:style>
 </office:automatic-styles>
 <office:body><office:text>{''.join(paragraphs)}</office:text></office:body>
</office:document-content>
'''
    manifest = '''<?xml version="1.0" encoding="UTF-8"?>
<manifest:manifest manifest:version="1.3"
 xmlns:manifest="urn:oasis:names:tc:opendocument:xmlns:manifest:1.0">
 <manifest:file-entry manifest:full-path="/" manifest:version="1.3" manifest:media-type="application/vnd.oasis.opendocument.text"/>
 <manifest:file-entry manifest:full-path="content.xml" manifest:media-type="text/xml"/>
</manifest:manifest>
'''
    with ZipFile(path, 'x', ZIP_DEFLATED) as archive:
        archive.writestr('mimetype', MIME, compress_type=ZIP_STORED)
        archive.writestr('content.xml', content)
        archive.writestr('META-INF/manifest.xml', manifest)


def rows(path):
    return [json.loads(line) for line in path.read_bytes().splitlines()]


def intersect(left, right):
    x = max(left['x'], right['x'])
    y = max(left['y'], right['y'])
    edge_x = min(left['x'] + left['width'], right['x'] + right['width'])
    edge_y = min(left['y'] + left['height'], right['y'] + right['height'])
    if edge_x <= x or edge_y <= y:
        return None
    return {'x': x, 'y': y, 'width': edge_x - x, 'height': edge_y - y}


def verify_geometry(event, pages, expected_status):
    geometry = event['geometry']
    assert geometry['schema'] == 2 and geometry['status'] == 'ready'
    assert set(geometry) == {
        'schema', 'status', 'viewId', 'pageCount', 'pageStatus', 'visible', 'pages'
    }
    assert isinstance(geometry['viewId'], int) and geometry['viewId'] >= 0
    assert geometry['pageCount'] == len(pages)
    assert geometry['pageStatus'] == expected_status
    assert geometry['visible'] == event['requested']
    expected = []
    print_bounds = {}
    for number, bounds in enumerate(pages, 1):
        overlap = intersect(bounds, event['requested'])
        if overlap:
            actual = geometry['pages'][len(expected)]
            assert set(actual) == {
                'number', 'bounds', 'printBounds', 'intersection'
            }
            assert actual['number'] == number
            assert actual['bounds'] == bounds
            assert actual['intersection'] == overlap
            printing = actual['printBounds']
            assert printing['width'] > 0 and printing['height'] > 0
            assert printing['x'] >= bounds['x']
            assert printing['y'] >= bounds['y']
            assert printing['x'] + printing['width'] <= bounds['x'] + bounds['width']
            assert printing['y'] + printing['height'] <= bounds['y'] + bounds['height']
            print_bounds[number] = printing
            expected.append(actual)
    assert len(geometry['pages']) == len(expected)
    assert event['undo'] == event['redo'] == 0
    return [page['number'] for page in expected], print_bounds


def verify(events):
    assert events[0]['version']['ProductVersion'] == '26.8'
    document = events[1]['document']
    pages = document['pages']
    assert len(pages) == 4 and document['width'] > 0 and document['height'] > 0
    assert document['viewId'] >= 0
    samples = {event['stage']: event for event in events if 'stage' in event}
    assert list(samples) == ['initial', 'first', 'middle', 'boundary', 'last']
    initial = samples['initial']
    assert initial['geometry']['schema'] == 2
    assert initial['geometry']['status'] == 'no-visible-area'
    assert initial['geometry']['viewId'] == document['viewId']
    assert set(initial['geometry']) == {'schema', 'status', 'viewId'}
    assert initial['undo'] == initial['redo'] == 0
    first, first_print = verify_geometry(samples['first'], pages, 'Page 1 of 4')
    middle, _ = verify_geometry(samples['middle'], pages, 'Page 3 of 4')
    boundary, boundary_print = verify_geometry(
        samples['boundary'], pages, 'Pages 1 and 2 of 4')
    last, _ = verify_geometry(samples['last'], pages, 'Page 4 of 4')
    assert first == [1] and middle == [3] and boundary == [1, 2] and last == [4]
    assert first_print[1] == boundary_print[1]
    assert len({json.dumps(event['readOnly'], sort_keys=True) for event in samples.values()}) == 1
    assert events[-1] == {'joined': True}
    return samples['initial']['readOnly']


def exercise(program, probe, source, root, mode):
    run = root / mode
    run.mkdir()
    owned = run / 'input.odt'
    shutil.copyfile(source, owned)
    if mode == 'readonly':
        owned.chmod(0o400)
    source_hash = sha(owned)
    env = dict(PROGRAM=str(program), PROFILE=(run / 'profile').as_uri(),
               INPUT=owned.as_uri(), PATH='/usr/bin:/bin', LANG='C.UTF-8',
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
    assert result.returncode == 0, (result.returncode, (run / 'stderr').read_text())
    assert not (run / 'stderr').read_bytes()
    access = verify(rows(run / 'events.jsonl'))
    assert sha(owned) == source_hash
    return {'exit': result.returncode, 'events': sha(run / 'events.jsonl'),
            'stderr': sha(run / 'stderr'), 'input': source_hash,
            'access': access}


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
    source_hash = sha(source)
    report = {
        'source': source_hash,
        'probe': sha(args.probe.resolve()),
        'driver': sha(Path(__file__)),
        'runtimeLibraries': {
            name: sha(args.program.resolve() / name)
            for name in ('libsofficeapp.so', 'libswlo.so', 'libvcllo.so')},
        'writable': exercise(args.program.resolve(), args.probe.resolve(), source,
                             root, 'writable'),
        'readonly': exercise(args.program.resolve(), args.probe.resolve(), source,
                             root, 'readonly'),
    }
    assert sha(source) == source_hash
    with (root / 'report.json').open('x') as stream:
        json.dump(report, stream, indent=2)
    print('Verified atomic visible-page and print geometry for '
          'first/middle/boundary/last areas, writable/read-only access, '
          'clean history and unchanged input')


if __name__ == '__main__':
    main()
