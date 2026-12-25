#!/usr/bin/env python3
"""Stage an exact-source, locally built 26.8.3.1 Kit for development only."""
import argparse
import hashlib
import json
from pathlib import Path
import platform
import re
import runpy
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
PATCHES = ROOT / 'engine/patches/26.8.3.1'
SOURCE_SHA256 = '83006a81376988d04a73eaa4dcf44f6f12774a81fd763726406a831905a9de28'
SOURCE_COMMIT = '861effc5289d539f15c4c18d1ba8579ffd78728b'
STAGE = runpy.run_path(str(ROOT / 'tests/engine-loop/stage-kit-pair.py'))
PAIR = runpy.run_path(str(ROOT / 'tests/engine-loop/check-kit-pair.py'))
RUNTIME = runpy.run_path(str(ROOT / 'scripts/runtime/runtime-tool.py'))


def digest(path):
    with path.open('rb') as data:
        return hashlib.file_digest(data, 'sha256').hexdigest()


def pin(name):
    header = (ROOT / 'engine/KitPairPin.h').read_text()
    match = re.search(r'^inline constexpr char ' + name +
                      r'\[\] = "([0-9a-z.\-]+)";$', header, re.MULTILINE)
    if not match:
        raise ValueError(f'Missing Engine pin: {name}')
    return match.group(1)


def validate_build_identity(versionrc, config):
    values = re.findall(r"^buildid=(.*)$", versionrc, re.MULTILINE)
    if values != [""]:
        raise ValueError("Archive build must have one empty BuildId, not an enclosing Git commit")
    for name, value in (("LIBO_VERSION_MAJOR", "26"), ("LIBO_VERSION_MINOR", "8"),
                        ("LIBO_VERSION_MICRO", "3"), ("LIBO_VERSION_PATCH", "1")):
        if not re.search(rf"^export {name}={value}$", config, re.MULTILINE):
            raise ValueError("Unexpected LibreOffice development version")


def stage(archive, pristine, built, dest):
    if platform.machine() != 'x86_64':
        raise ValueError('Native Kit requires x86_64')
    if digest(archive) != SOURCE_SHA256:
        raise ValueError('Official source archive SHA-256 mismatch')
    local = (ROOT / '.local').resolve(strict=True)
    if dest.exists() or dest.is_symlink() or not dest.resolve().is_relative_to(local) or dest.resolve() == local:
        raise ValueError('Use an absent destination under the ignored .local directory')
    if pristine.resolve() == built.resolve():
        raise ValueError('Pristine and patched source trees must be independent')
    flags = dict.fromkeys('''model counts history selected_tab savepoint annotation
        properties height alignment legacy_direction page_style character_state
        script_character_state character_transaction character_state_getter
        character_history_receipt current_field_identity current_field_update
        visible_page_geometry'''.split(), True)
    STAGE['verify_sources'](pristine, built, **flags)
    config = built / 'config_host.mk'
    if 'export ENABLE_HEADLESS=TRUE' not in config.read_text().splitlines():
        raise ValueError('Expected a configured headless Core build')
    validate_build_identity((built / 'instdir/program/versionrc').read_text(),
                            config.read_text())
    headers = json.loads((ROOT / 'engine/lok26/headers.json').read_bytes())
    if headers['sourceCommit'] != SOURCE_COMMIT or len(headers['files']) != 4:
        raise ValueError('LOK header provenance mismatch')
    for entry in headers['files']:
        name = entry['path']
        if (digest(ROOT / 'engine/lok26' / name) != entry['sha256'] or
                digest(built / 'include' / name) != entry['sha256']):
            raise ValueError(f'LOK header does not match built Core: {name}')

    dest.mkdir(mode=0o700)
    runtime = dest / 'runtime'
    for name in ('program', 'share', 'presets'):
        folder = built / 'instdir' / name
        if not folder.resolve(strict=True).is_relative_to(built):
            raise ValueError(f'Core output escapes build tree: {name}')
        if any(f.is_symlink() and not f.resolve(strict=True).is_relative_to(built)
               for f in folder.rglob('*')):
            raise ValueError(f'Core output contains external symlinks: {name}')
        shutil.copytree(folder, runtime / name)
    components = STAGE['services'](built, runtime / 'program', dest)
    PAIR['require_writer'](runtime, docx=True)
    files = PAIR['inventory'](runtime)
    source = digest(built / 'sw/source/uibase/uno/loktxdoc.cxx')
    if source != pin('kitCharacterStateSource'):
        raise ValueError('Writer source digest differs from pinned M7-2 semantics')
    header = digest(built / 'include/LibreOfficeKit/LibreOfficeKit.h')
    office = files['program/libsofficeapp.so']
    writer = files['program/libswlo.so']
    vcl = files['program/libvcllo.so']
    sfx = files['program/libsfxlo.so']
    basic = dict(office=office, writer=writer, vcl=vcl)
    patch = {str(i): digest(next(PATCHES.glob(f'{i:04d}-*.patch')))
             for i in range(1, 22)}
    expected_patches = {
        13: 'kitCharacterStatePatch', 14: 'kitScriptCharacterStatePatch',
        15: 'kitCharacterTransactionPatch', 16: 'kitCharacterStateGetterPatch',
        17: 'kitCharacterTransactionReceiptPatch', 18: 'kitCurrentFieldIdentityPatch',
        19: 'kitCurrentFieldUpdatePatch', 20: 'kitVisiblePageGeometryPatch',
        21: 'kitVisiblePageRulerPatch',
    }
    for i, name in expected_patches.items():
        if patch[str(i)] != pin(name):
            raise ValueError(f'Core patch differs from Engine contract: {i}')
    metadata = dict(source=source, header=header, libraries=basic)
    manifest = dict(
        schema=1, architecture='x86_64', sourceCommit=SOURCE_COMMIT,
        headers=headers, experimental=True,
        nativeBuild=dict(sourceArchive=SOURCE_SHA256, sourceTree=STAGE['TREE'],
                         config=digest(config), components=components,
                         replayPrerequisites=digest(PATCHES / '0020-replay-prerequisites.diff'),
                         patches=patch),
        files=[dict(path=name, sha256=value) for name, value in sorted(files.items())],
        characterState=dict(source=source, core=patch['13'], scriptCore=patch['14'],
                            library=writer),
        characterStateGetter=dict(metadata, core=patch['16']),
        characterTransaction=dict(metadata, core=patch['15'], receiptCore=patch['17'],
                                  libraries={**basic, 'sfx': sfx}),
        currentFieldIdentity=dict(metadata, core=patch['18']),
        currentFieldUpdate=dict(metadata, core=patch['19'], identityCore=patch['18'],
                                identityHeader=header),
        visiblePageGeometry=dict(metadata, core=patch['20'], rulerCore=patch['21']),
        engineContract=dict(schema=1, id=pin('kitEngineContractId'),
                            version=pin('kitEngineContractVersion'),
                            abi=pin('kitEngineContractAbi'),
                            baseSourceCommit=SOURCE_COMMIT,
                            capabilities=[
                                dict(id='writer.character-state', version=2,
                                     binding='characterStateGetter'),
                                dict(id='writer.character-format-transaction', version=2,
                                     binding='characterTransaction'),
                                dict(id='writer.current-field-identity', version=1,
                                     binding='currentFieldIdentity'),
                                dict(id='writer.current-field-update', version=1,
                                     binding='currentFieldUpdate'),
                                dict(id='writer.visible-page-geometry', version=2,
                                     binding='visiblePageGeometry')]))
    reports, unresolved, mixed = RUNTIME['dependencies'](runtime)
    if unresolved or mixed:
        raise ValueError('Incomplete or mixed Core dependencies: ' + repr(unresolved + mixed))
    dependency_report = dest / 'elf-dependencies.json'
    dependency_report.write_text(json.dumps(reports, indent=2) + '\n')
    manifest['nativeBuild']['elfDependenciesSha256'] = digest(dependency_report)
    raw = json.dumps(manifest, sort_keys=True).encode()
    (runtime / 'manifest.json').write_bytes(raw)
    sha = hashlib.sha256(raw).hexdigest()
    (dest / 'attestation.json').write_text(json.dumps({
        'manifestSha256': sha, 'sourceArchive': SOURCE_SHA256,
        'configSha256': digest(config), 'dependenciesChecked': len(reports),
        'dependencyReportSha256': digest(dependency_report),
        'runtimeFiles': len(files)}, indent=2) + '\n')
    print(json.dumps({'runtime': str(runtime), 'manifestSha256': sha,
                      'files': len(files), 'dependenciesChecked': len(reports)}))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('pristine', type=Path)
    parser.add_argument('built', type=Path)
    parser.add_argument('dest', type=Path)
    args = parser.parse_args()
    if not __debug__:
        parser.error('Staging requires active assertions')
    stage(*(item.resolve() for item in (args.archive, args.pristine, args.built)),
          args.dest.absolute())


if __name__ == '__main__':
    main()
