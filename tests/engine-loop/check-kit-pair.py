"""Linux headless local-build comparison. Never use a packaged or personal install."""
import argparse
import json
import os
from pathlib import Path
import re
import runpy
import subprocess
import tempfile
from xml.etree import ElementTree as ET

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
REFERENCE = runpy.run_path(str(HERE.parent / 'stock-lok/check-unipoll.py'))
WRITER = runpy.run_path(str(HERE / 'check-kit-writer.py'))
sha = REFERENCE['digest']
VCL = 'program/libvcllo.so'


def inventory(root):
    files = {}
    for f in sorted(root.rglob('*')):
        if f.is_symlink() or not (f.is_file() or f.is_dir()):
            raise ValueError('The staged pair must contain only directories and regular files')
        if f.is_file():
            files[f.relative_to(root).as_posix()] = sha(f)
    return files


def check_pair(path, pin):
    manifest = path / 'pair.json'
    if not path.is_relative_to((ROOT / '.local').resolve()) or sha(manifest) != pin:
        raise ValueError('Expected the reviewed private pair and its exact manifest digest')
    pair = json.loads(manifest.read_bytes())
    assert pair['pristine'] == REFERENCE['BUILD']
    a, b = pair['stock'], pair['candidate']
    assert set(a) == set(b) and {k for k in a if a[k] != b[k]} == {VCL}
    assert {'program/libsofficeapp.so', 'program/services/services.rdb',
            'program/unorc', 'share/registry/main.xcd'} <= a.keys()
    assert 'program/libmergedlo.so' not in a
    for name in ('stock', 'candidate'):
        root = path / name
        assert not root.is_symlink() and inventory(root) == pair[name]
    return pair


def require_writer(root, *, docx=False):
    # SVP still constructs the scrollbar on load and an info bar on idle.
    # A bootstrap-only pair can enter runLoop and then abort in either builder.
    for ui in ('svt/ui/scrollbars.ui', 'sfx/ui/infobar.ui'):
        ET.parse(root / 'share/config/soffice.cfg' / ui)
    registry = ET.parse(root / 'program/services/services.rdb')
    components = [c for c in registry.getroot()
                  if (root / 'program' / c.attrib['uri'].split('/')[-1]).is_file()]
    services = {s.attrib['name'] for c in components for s in c.findall('.//{*}service')}
    required = {'com.sun.star.' + service for service in (
        'text.TextDocument', 'comp.Writer.XMLOasisImporter', 'comp.Writer.XMLOasisExporter',
        'embed.FileSystemStorageFactory', 'rdf.URI', 'security.DocumentDigitalSignatures')}
    if required - services:
        raise ValueError(f'Missing Writer services: {sorted(required - services)}')
    if docx:
        # The 26.8 Word filter and detector advertise generic services.
        # Check the implementation names used by the filter registration
        # and WriterFilter::filter, not any document.ImportFilter.
        implementations = {i.attrib['name'] for c in components
                           for i in c.findall('./{*}implementation')}
        missing = {'com.sun.star.comp.' + name for name in
                   ('oox.FormatDetector', 'Writer.WriterFilter', 'Writer.DocxExport')} - implementations
        if missing:
            raise ValueError(f'Missing DOCX implementations: {sorted(missing)}')


def lifecycle(program, probe, output, role, candidate):
    output.mkdir()
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        env = dict(PROGRAM=str(program), PROFILE=(root / 'profile').as_uri(),
                   PATH='/usr/bin:/bin', LANG='C.UTF-8', SAL_USE_VCLPLUGIN='svp',
                   SAL_DISABLE_OPENCL='1', VCL_HIDE_WINDOWS='1', OOO_DISABLE_RECOVERY='1',
                   URE_BOOTSTRAP=(program / 'fundamentalrc').as_uri(),
                   DBUS_SESSION_BUS_ADDRESS='disabled:')
        if role != 'threaded':
            # Source tarballs can have an empty git buildid. Pin the binary trees
            # separately, then check every reported version field below.
            env.update(SAL_LOK_OPTIONS='unipoll', THREAD=role, CLOSURE='owned',
                       BUILD='"ProductVersion": "26.8"')
        for key in ('HOME', 'TMPDIR', 'XDG_RUNTIME_DIR', 'XDG_CONFIG_HOME',
                    'XDG_CACHE_HOME', 'XDG_DATA_HOME'):
            (root / key).mkdir(mode=0o700)
            env[key] = str(root / key)
        with (output / 'trace').open('xb') as log, (output / 'stderr').open('xb') as err:
            rc = subprocess.run([probe], env=env, cwd=root, stdout=log, stderr=err,
                                timeout=28).returncode
    lines = (output / 'trace').read_text().splitlines()
    print(output.name, rc, lines[-1:], flush=True)
    identity, = [json.loads(line[8:]) for line in lines if line.startswith('version=')]
    build, = [line[8:] for line in (program / 'versionrc').read_text().splitlines()
              if line.startswith('buildid=')]
    assert identity['BuildId'] == build and build in ('', REFERENCE['BUILD'])
    assert identity['ProductVersion'] == '26.8' and identity['ProductExtension'] == '.3.1'
    if role == 'threaded':
        assert rc == 0 and len(lines) == 2 and lines[-1] == 'destroyed'
    else:
        start = re.fullmatch(r'pid=(\d+) caller=(\d+) context=owned', lines[0])
        assert start and (start[1] == start[2]) == (role == 'main')
        assert lines[2] == 'enter'
        if candidate:
            assert rc == 0 and REFERENCE['polled_on_caller'](lines, role, build)
            assert re.fullmatch(r'returned polls=1 wakes=\d+', lines[-1])
        else:
            # A changed upstream baseline calls for reassessment of the patch.
            assert rc == 1 and len(lines) == 4 and re.fullmatch(r'returned polls=0 wakes=\d+', lines[-1])
    return identity


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pair', type=Path)
    parser.add_argument('sha256')
    parser.add_argument('probes', type=Path, help='Matching poll, threaded and writer executables')
    parser.add_argument('--entry-only', action='store_true', help='No Writer correctness claim')
    parser.add_argument('--worker', action='store_true', help='Run Writer with dedicated caller teardown')
    args = parser.parse_args()
    if args.worker and args.entry_only:
        parser.error('--worker requires the Writer gate')
    if not __debug__:
        parser.error('Verification needs active assertions')
    smoke = runpy.run_path(str(ROOT / 'scripts/agent/run-core-smoke.py'))
    manifest = smoke['require_owned_gui_isolation'](parser)
    if (manifest['mode'] != 'offscreen' or os.getenv('DISPLAY') or os.getenv('WAYLAND_DISPLAY')
            or Path(tempfile.gettempdir()).resolve() != Path(manifest['ownedRoot']) / 'tmp'):
        parser.error('Requires an owned offscreen run')
    out = Path(os.environ['LM_TEST_EVIDENCE']).resolve(strict=True) / 'kit-pair'
    assert out.is_relative_to((ROOT / '.local').resolve())
    out.mkdir(mode=0o700)
    path, probes = args.pair.resolve(strict=True), args.probes.resolve(strict=True)
    pair = check_pair(path, args.sha256)
    if not args.entry_only:
        # check_pair already proved all files other than VCL identical.
        require_writer(path / 'candidate')
    names = ['poll', 'threaded'] if args.entry_only else ['poll', 'threaded', 'writer']
    assert all((probes / name).is_file() for name in names)
    inputs = dict(pair=args.sha256, probes={name: sha(probes / name) for name in names})
    with (out / 'inputs.json').open('x') as file:
        json.dump(inputs, file, indent=2)
    versions = []
    for variant in ('stock', 'candidate'):
        for role in ('threaded', 'main', 'worker'):
            versions.append(lifecycle(path / variant / 'program',
                                      probes / ('threaded' if role == 'threaded' else 'poll'),
                                      out / (variant + '-' + role), role, variant == 'candidate'))
    assert all(v == versions[0] for v in versions)
    if not args.entry_only:
        assert 'program/libswlo.so' in pair['candidate']
        fixtures = runpy.run_path(str(HERE.parent / 'stock-lok/reproduce.py'))
        WRITER['run'](path / 'candidate/program', probes / 'writer', versions[0]['BuildId'],
                      out, None, sha, fixtures['generate'], args.worker)
        for trace in out.glob('*/trace.tsv'):
            version, = [json.loads(line.split('\t', 4)[4]) for line in trace.read_text().splitlines()
                        if '\tversion\t' in line]
            assert version == versions[0]
    check_pair(path, args.sha256)


if __name__ == '__main__':
    main()
