"""Verify the pinned Writer character snapshot on generated ODT input only."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import subprocess
import tempfile
from zipfile import ZipFile, ZipInfo

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
KIT = runpy.run_path(str(HERE / 'check-kit-count.py'))
MIME = 'application/vnd.oasis.opendocument.text'


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def generate(path):
    content = """<office:document-content office:version="1.3"
 xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0"
 xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0"
 xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0"
 xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0"
 xmlns:svg="urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0">
 <office:font-face-decls>
  <style:font-face style:name="Liberation Serif" svg:font-family="'Liberation Serif'"/>
  <style:font-face style:name="Noto Sans CJK SC" svg:font-family="'Noto Sans CJK SC'"/>
 </office:font-face-decls>
 <office:automatic-styles>
  <style:style style:name="P1" style:family="paragraph">
   <style:text-properties style:font-name="Liberation Serif" fo:font-size="12pt"
    fo:font-weight="normal" fo:font-style="normal"/>
  </style:style>
  <style:style style:name="T2" style:family="text">
   <style:text-properties style:font-name-asian="Noto Sans CJK SC" style:font-size-asian="16pt"
    style:font-weight-asian="bold" style:font-style-asian="italic"/>
  </style:style>
 </office:automatic-styles>
 <office:body><office:text><text:p text:style-name="P1">Alpha <text:span
  text:style-name="T2">中文</text:span></text:p></office:text></office:body>
</office:document-content>"""
    manifest = f"""<manifest:manifest
 xmlns:manifest="urn:oasis:names:tc:opendocument:xmlns:manifest:1.0"
 manifest:version="1.3">
 <manifest:file-entry manifest:full-path="/" manifest:media-type="{MIME}"/>
 <manifest:file-entry manifest:full-path="content.xml" manifest:media-type="text/xml"/>
</manifest:manifest>"""
    with ZipFile(path, 'x') as archive:
        for name, value in [('mimetype', MIME), ('content.xml', content),
                            ('META-INF/manifest.xml', manifest)]:
            archive.writestr(ZipInfo(name), value)


def exercise(runtime, probe, sample, other, output):
    output.mkdir()
    with tempfile.TemporaryDirectory(dir=output) as temporary:
        root = Path(temporary)
        env = dict(PROGRAM=str(runtime / 'program'), PROFILE=(root / 'profile').as_uri(),
                   INPUT=sample.as_uri(), OTHER=other.as_uri(), PATH='/usr/bin:/bin', LANG='C.UTF-8',
                   SAL_USE_VCLPLUGIN='svp', SAL_LOK_OPTIONS='unipoll', VCL_HIDE_WINDOWS='1',
                   SAL_DISABLE_OPENCL='1', OOO_DISABLE_RECOVERY='1',
                   DBUS_SESSION_BUS_ADDRESS='disabled:',
                   URE_BOOTSTRAP=(runtime / 'program/fundamentalrc').as_uri())
        for key in ('HOME', 'TMPDIR', 'XDG_CONFIG_HOME', 'XDG_DATA_HOME', 'XDG_CACHE_HOME',
                    'XDG_RUNTIME_DIR'):
            (root / key).mkdir(mode=0o700)
            env[key] = str(root / key)
        with (output / 'events.jsonl').open('xb') as stdout, (output / 'stderr').open('xb') as stderr:
            result = subprocess.run([probe], cwd=root, env=env, timeout=35,
                                    stdout=stdout, stderr=stderr)
    return result.returncode


def verify_log(path, readonly):
    rows = [json.loads(line) for line in path.read_bytes().splitlines()]
    version = rows[0]['version']
    assert version['ProductVersion'] == '26.8' and version['ProductExtension'] == '.3.1'
    assert rows[-1] == {'joined': True}
    samples = [row for row in rows
               if row.get('label') in ('uniform', 'afterEnd', 'mixed', 'other')]
    assert [row['label'] for row in samples] == ['uniform', 'afterEnd', 'mixed', 'other']
    assert all(row['view'] >= 0 for row in samples)
    assert [(row['undo'], row['redo']) for row in samples] == [(0, 0)] * 4
    assert [row['access']['modelReadOnly'] for row in samples] == [str(readonly).lower()] * 4
    uniform, after_end, mixed, other = (row['state'] for row in samples)
    assert uniform['schema'] == after_end['schema'] == mixed['schema'] == other['schema'] == 1
    assert uniform['viewId'] == after_end['viewId'] == mixed['viewId'] == samples[0]['view']
    assert other['viewId'] == samples[3]['view']
    assert uniform == {
        'schema': 1,
        'viewId': samples[0]['view'],
        'fontName': {'state': 'uniform', 'value': 'Liberation Serif'},
        'fontHeightTwips': {'state': 'uniform', 'value': 240},
        'fontWeight': {'state': 'uniform', 'value': uniform['fontWeight']['value'], 'bold': False},
        'fontPosture': {'state': 'uniform', 'value': uniform['fontPosture']['value'], 'italic': False},
    }
    expected_after_end = uniform if readonly else {
        'schema': 1,
        'viewId': samples[0]['view'],
        'fontName': {'state': 'uniform', 'value': 'Noto Sans CJK SC'},
        'fontHeightTwips': {'state': 'uniform', 'value': 320},
        'fontWeight': {
            'state': 'uniform', 'value': after_end['fontWeight']['value'], 'bold': True
        },
        'fontPosture': {
            'state': 'uniform', 'value': after_end['fontPosture']['value'], 'italic': True
        },
    }
    assert after_end == expected_after_end
    assert mixed == {
        'schema': 1,
        'viewId': samples[0]['view'],
        'fontName': {'state': 'mixed'},
        'fontHeightTwips': {'state': 'mixed'},
        'fontWeight': {'state': 'mixed'},
        'fontPosture': {'state': 'mixed'},
    }
    assert other == uniform | {'viewId': samples[3]['view']}
    inactive, = [row for row in rows if row.get('label') == 'inactive']
    assert set(inactive) == {'label', 'raw', 'undo', 'redo'}
    assert inactive['label'] == 'inactive' and json.loads(inactive['raw']) == {}
    assert (inactive['undo'], inactive['redo']) == (0, 0)
    assert samples[0]['selectionType'] == 0
    assert samples[1]['selectionType'] == 0
    assert samples[2]['selectionType'] != 0
    assert samples[3]['selectionType'] == 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage', type=Path)
    parser.add_argument('pin')
    parser.add_argument('probe', type=Path)
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    local = ROOT / '.local'
    out = args.out.resolve()
    if (not __debug__ or local.is_symlink() or out.exists() or args.out.is_symlink()
            or not all(path.resolve().is_relative_to(local)
                       for path in (args.stage, args.probe, out))):
        parser.error('Use active assertions, reviewed private inputs and a fresh .local output')
    stage = args.stage.resolve(strict=True)
    probe = args.probe.resolve(strict=True)
    inventory = KIT['verify'](stage, args.pin)
    out.mkdir(mode=0o700)
    seed = out / 'character-state.odt'
    generate(seed)
    original = sha(seed)
    report = dict(manifest=args.pin, runtime=sha(stage / 'runtime/manifest.json'),
                  probe=sha(probe), source=sha(HERE / 'kit-character-state.cxx'),
                  driver=sha(Path(__file__)), input=original)
    for name, readonly in [('writable', False), ('readonly', True)]:
        sample = out / f'{name}.odt'
        other = out / f'{name}-other.odt'
        sample.write_bytes(seed.read_bytes())
        other.write_bytes(seed.read_bytes())
        for document in (sample, other):
            document.chmod(0o400 if readonly else 0o600)
        before = sha(sample)
        other_before = sha(other)
        rc = exercise(stage / 'runtime', probe, sample, other, out / name)
        after = sha(sample)
        other_after = sha(other)
        report[name] = dict(exit=rc, before=before, after=after,
                            otherBefore=other_before, otherAfter=other_after,
                            events=sha(out / name / 'events.jsonl'),
                            stderr=sha(out / name / 'stderr'))
        verify_log(out / name / 'events.jsonl', readonly)
        assert rc == 0 and before == after == other_before == other_after == original
    assert inventory == KIT['verify'](stage, args.pin)
    with (out / 'report.json').open('x') as stream:
        json.dump(report, stream, indent=2)
    print('Verified script-aware/mixed/readonly character state with stable history and input SHA')


if __name__ == '__main__':
    main()
