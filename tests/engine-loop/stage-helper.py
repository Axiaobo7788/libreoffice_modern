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
OFFICE = 'program/libsofficeapp.so'
WRITER = 'program/libswlo.so'


def extract(dst, commit, *paths):
    blob = subprocess.check_output(['git', 'archive', commit, '--', *paths], cwd=ROOT)
    with tarfile.open(fileobj=io.BytesIO(blob)) as archive:
        archive.extractall(dst, filter='data')


def model_layer(args, meta):
    pristine, build, digest = args.model_build
    build = Path(build).resolve(strict=True)
    sha = PAIR['sha']
    library = build / 'instdir' / OFFICE
    assert sha(build / 'config_host.mk') == meta['config']
    assert library.resolve(strict=True).is_relative_to(build)
    assert sha(library) == digest != meta['candidate'][OFFICE]
    STAGE['verify_sources'](Path(pristine).resolve(strict=True), build, model=True,
                            counts=bool(args.count_library), history=args.history_result,
                            selected_tab=args.selected_tab, savepoint=args.typing_savepoint)
    patch = ROOT / 'engine/patches/26.8.3.1/0002-kit-model-readonly.patch'
    assert sha(patch) == 'd83bda10fa8fb6415ab38314867ce47ed60cdbd2d948a4a5db50afe743155998'
    return library, dict(patch=sha(patch), source=STAGE['MODEL_PATCHED'], library=digest,
                         overlay=sha(HERE / 'model-access.patch'), reader=sha(HERE / 'KitModelAccess.h'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pair', type=Path)
    parser.add_argument('sha256', help='Reviewed pair digest from the document gate')
    parser.add_argument('out', type=Path)
    parser.add_argument('--model-build', nargs=3, metavar=('PRISTINE', 'GBUILD', 'LIB_SHA256'),
                        help='Add only the independently built model snapshot to the verified pair')
    parser.add_argument('--restart-profile', action='store_true',
                        help='Keep a session-owned installation URL across a confirmed helper crash')
    parser.add_argument('--count-library', metavar='LIBSW_SHA256',
                        help='Add the reviewed Writer count snapshot to the model build')
    parser.add_argument('--history-result', action='store_true',
                        help='Verify that the same Writer library includes the single-step result')
    parser.add_argument('--selected-tab', action='store_true',
                        help='Verify the single text selection keyboard navigation patch')
    parser.add_argument('--typing-savepoint', action='store_true',
                        help='Verify the bounded Writer typing group change')
    parser.add_argument('--history-input', action='store_true',
                        help='Bind history responses to dispatched text input in the single-owner stage')
    args = parser.parse_args()
    if args.history_input and not args.typing_savepoint:
        parser.error('History input requires the pinned single-owner typing stage')
    if args.restart_profile and not args.model_build:
        parser.error('Restart differential requires the model veto')
    if args.count_library and not args.model_build:
        parser.error('Count differential requires the model build')
    if args.history_result and not args.count_library:
        parser.error('History differential requires the Writer count stage')
    if args.selected_tab and not args.history_result:
        parser.error('Selected Tab differential requires the history stage')
    if args.typing_savepoint and not args.selected_tab:
        parser.error('Typing differential requires the selected Tab stage')
    out = args.out.resolve()
    local = ROOT / '.local'
    if (not __debug__ or local.is_symlink() or not out.is_relative_to(local)
            or out.exists() or args.out.is_symlink()):
        parser.error('Use active assertions and a fresh private directory below .local')
    pair = args.pair.resolve(strict=True)
    meta = PAIR['check_pair'](pair, args.sha256)
    PAIR['require_writer'](pair / 'candidate', docx=True)
    assert meta['tree'] == STAGE['TREE'] and meta['entry'] == STAGE['PATCHED']
    if args.model_build:
        library, layer = model_layer(args, meta)
    if args.count_library:
        build = Path(args.model_build[1]).resolve(strict=True)
        writer = build / 'instdir' / WRITER
        assert writer.resolve(strict=True).is_relative_to(build)
        assert PAIR['sha'](writer) == args.count_library != meta['candidate'][WRITER]
        patch = ROOT / 'engine/patches/26.8.3.1/0003-writer-count-snapshot.patch'
        assert PAIR['sha'](patch) == 'e8de9e15e982deb4a6fd82d5004ae0d4c0cf6a15d84877c18d15f45484c2e93b'
        counts = dict(source=STAGE['COUNTS_PATCHED'], library=args.count_library,
                      patch=PAIR['sha'](patch))
        if args.history_result:
            history = ROOT / 'engine/patches/26.8.3.1/0004-writer-history-result.patch'
            assert PAIR['sha'](history) == '4b94cf47eadbb2279fc7ab5fdeff408950b482e966bb82d20218a005b44117b5'
            counts['history'] = dict(patch=PAIR['sha'](history),
                                     sources={str(f): digest for f, _, digest in STAGE['HISTORY']})
    if args.selected_tab:
        patch = ROOT / 'engine/patches/26.8.3.1/0005-writer-selected-tab.patch'
        assert PAIR['sha'](patch) == '7703eeb3af6f6d69bad0bb803a2c26d9c2f75fc2c8a984e94f8307f20e25e958'
        selection = dict(patch=PAIR['sha'](patch), source=STAGE['SELECTED_TAB'][2])
    if args.typing_savepoint:
        patch = ROOT / 'engine/patches/26.8.3.1/0006-writer-typing-savepoint.patch'
        assert PAIR['sha'](patch) == '69cce32a7d6091b302600d605b6f89f8a4b7ab1c100c71782c774bc4b77a8691'
        typing = dict(patch=PAIR['sha'](patch),
                      sources={str(f): digest for f, _, digest in STAGE['SAVEPOINT']})
    out.mkdir(mode=0o700)
    src, runtime = out / 'src', out / 'runtime'
    extract(src, MODERN)
    # Reuse the quarantined ABI checks and unsupported-dialog refusals. Keep
    # Modern RuntimeConfig (unipoll). Only history-input changes the session and IPC.
    extract(src, ADAPTER, 'CMakeLists.txt', 'engine/lok26', 'engine/LokAdapter.h',
            'engine/LibreOfficeWorker.cpp', 'engine/LibreOfficeWorker.h',
            'tests/writer/WriterTableStructureTests.cpp')
    overlay = HERE / 'helper-overlay.patch'
    overlays = [overlay]
    if args.model_build:
        overlays.append(HERE / 'model-access.patch')
        shutil.copyfile(HERE / 'KitModelAccess.h', src / 'engine/KitModelAccess.h')
    if args.restart_profile:
        engine = src / 'engine/LibreOfficeEngine.cpp'
        assert PAIR['sha'](engine) == '1d685dd63a67ff1d1cd566d423a054ec9d3589526d907be160b493ff67eadd08'
        profile = HERE / 'owned-profile.patch'
        assert PAIR['sha'](profile) == 'efbe68a58b154cf36c054dfed5f0204e092815851cd8857fd4569c73e5205a4d'
        overlays.append(profile)
    for patch in overlays:
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', patch], cwd=src, check=True)
    if args.restart_profile:
        assert PAIR['sha'](engine) == 'f940359155687f805f9ba65c6d558bacc74becc366ed72622d48a62f316b8aee'
    if args.history_input:
        menu = HERE / 'history-input.patch'
        assert PAIR['sha'](menu) == '5eaaa4c3cc7bf2dbf75069177c123d095652e511d8b153de898624d9ecd6eae4'
        subprocess.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', menu], cwd=src, check=True)
        assert PAIR['sha'](engine) == '727e6639b42bf11babcdf7021a506e8409410dfe1a83175d60c7dea9e739bf7e'
    lok = src / 'engine/lok26'
    headers = json.loads((lok / 'headers.json').read_bytes())
    assert headers['sourceCommit'] == meta['pristine']
    assert len(headers['files']) == 4
    for file in headers['files']:
        assert PAIR['sha'](lok / file['path']) == file['sha256']
    shutil.copytree(pair / 'candidate', runtime)
    assert PAIR['inventory'](runtime) == meta['candidate']
    files = meta['candidate'].copy()
    if args.model_build:
        shutil.copyfile(library, runtime / OFFICE)
        files[OFFICE] = layer['library']
        if args.count_library:
            shutil.copyfile(writer, runtime / WRITER)
            files[WRITER] = counts['library']
        assert PAIR['inventory'](runtime) == files
    manifest = dict(schema=1, architecture='x86_64', sourceCommit=meta['pristine'],
                    pair=args.sha256, headers=headers, experimental=True,
                    files=[dict(path=p, sha256=d) for p, d in sorted(files.items())])
    if args.model_build:
        manifest['model'] = layer
    if args.count_library:
        manifest['counts'] = counts
    if args.selected_tab:
        manifest['selection'] = selection
    if args.typing_savepoint:
        manifest['typing'] = typing
    if args.history_input:
        manifest['historyInput'] = PAIR['sha'](menu)
    raw = json.dumps(manifest, sort_keys=True).encode()
    pin = hashlib.sha256(raw).hexdigest()
    with (runtime / 'manifest.json').open('xb') as f:
        f.write(raw)
    with (src / 'engine/KitPairPin.h').open('x') as f:
        f.write(f'inline constexpr char kitManifestPin[] = "{pin}";\n')
    identity = dict(modern=MODERN, adapter=ADAPTER, pair=args.sha256, manifest=pin,
                    overlay=PAIR['sha'](overlay), stage=PAIR['sha'](Path(__file__)))
    if args.model_build:
        identity['model'] = layer
    if args.restart_profile:
        identity['profileOverlay'] = PAIR['sha'](profile)
    if args.count_library:
        identity['counts'] = counts
    if args.selected_tab:
        identity['selection'] = selection
    if args.typing_savepoint:
        identity['typing'] = typing
    if args.history_input:
        identity['historyInput'] = PAIR['sha'](menu)
    with (out / 'identity.json').open('x') as f:
        json.dump(identity, f, indent=2)
    print(pin)


if __name__ == '__main__':
    main()
