"""Assemble an ignored, single-pair Modern differential. No product build option."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import runpy
import shutil
import subprocess
import tarfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
MODERN = '8aea6811f74a9c3451a689ef7e6a87c20a5c1d46'
ADAPTER = '3faa1a8c4057b8809344ec7639169b7936656d57'
PAIR = runpy.run_path(str(HERE / 'check-kit-pair.py'))
STAGE = runpy.run_path(str(HERE / 'stage-kit-pair.py'))


def extract(dst, commit, *paths):
    blob = subprocess.check_output(['git', 'archive', commit, '--', *paths], cwd=ROOT)
    with tarfile.open(fileobj=io.BytesIO(blob)) as archive:
        archive.extractall(dst, filter='data')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pair', type=Path)
    parser.add_argument('sha256', help='Reviewed pair digest from the document gate')
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    out = args.out.resolve()
    local = ROOT / '.local'
    if (not __debug__ or local.is_symlink() or not out.is_relative_to(local)
            or out.exists() or args.out.is_symlink()):
        parser.error('Use active assertions and a fresh private directory below .local')
    pair = args.pair.resolve(strict=True)
    meta = PAIR['check_pair'](pair, args.sha256)
    PAIR['require_writer'](pair / 'candidate', docx=True)
    assert meta['tree'] == STAGE['TREE'] and meta['entry'] == STAGE['PATCHED']
    out.mkdir(mode=0o700)
    src, runtime = out / 'src', out / 'runtime'
    extract(src, MODERN)
    # Reuse the quarantined ABI checks and unsupported-dialog refusals. Keep
    # Modern RuntimeConfig (unipoll), session, worker_main and IPC unchanged.
    extract(src, ADAPTER, 'CMakeLists.txt', 'engine/lok26', 'engine/LokAdapter.h',
            'engine/LibreOfficeWorker.cpp', 'engine/LibreOfficeWorker.h',
            'tests/writer/WriterTableStructureTests.cpp')
    overlay = HERE / 'helper-overlay.patch'
    subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', overlay], cwd=src, check=True)
    lok = src / 'engine/lok26'
    headers = json.loads((lok / 'headers.json').read_bytes())
    assert headers['sourceCommit'] == meta['pristine']
    assert len(headers['files']) == 4
    for file in headers['files']:
        assert PAIR['sha'](lok / file['path']) == file['sha256']
    shutil.copytree(pair / 'candidate', runtime)
    assert PAIR['inventory'](runtime) == meta['candidate']
    manifest = dict(schema=1, architecture='x86_64', sourceCommit=meta['pristine'],
                    pair=args.sha256, headers=headers, experimental=True,
                    files=[dict(path=p, sha256=d) for p, d in sorted(meta['candidate'].items())])
    raw = json.dumps(manifest, sort_keys=True).encode()
    pin = hashlib.sha256(raw).hexdigest()
    with (runtime / 'manifest.json').open('xb') as f:
        f.write(raw)
    with (src / 'engine/KitPairPin.h').open('x') as f:
        f.write(f'inline constexpr char kitManifestPin[] = "{pin}";\n')
    identity = dict(modern=MODERN, adapter=ADAPTER, pair=args.sha256, manifest=pin,
                    overlay=PAIR['sha'](overlay), stage=PAIR['sha'](Path(__file__)))
    with (out / 'identity.json').open('x') as f:
        json.dump(identity, f, indent=2)
    print(pin)


if __name__ == '__main__':
    main()
