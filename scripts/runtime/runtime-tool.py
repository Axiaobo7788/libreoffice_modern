#!/usr/bin/env python3
"""Linux staging/audit tool. Source runtime is never modified. No release claim."""
import argparse
import errno
import hashlib
import json
import os
import platform
from pathlib import Path
import re
import shutil
import subprocess
import sys

SCHEMA = 1
ALLOWED = ('program', 'share', 'help', 'presets', 'readmes', 'LICENSE', 'LICENSE.html', 'NOTICE', 'CREDITS.fodt')
INTERNAL = re.compile(r'(lo\.so(?:\.|$)|^libuno_|^libsofficeapp|^libmergedlo|^libvclplug_)')
LOK_CORE_LIBRARIES = ('program/libsofficeapp.so', 'program/libmergedlo.so')
VALIDATED_SOURCE_COMMITS = (
    'f48bd21eb74b0791477f054da186b072e103d642',
    '8ca8d55c161d602844f5428fa4b58097424e324e',
)
KIT_ROOT = Path(__file__).resolve().parents[2] / 'engine'
BUILDID_LINE_RE = re.compile(r'\Abuildid=([0-9a-f]{40})\Z')
ANY_BUILDID_RE = re.compile(r'^\s*buildid\s*=', re.IGNORECASE)
SECTION_HEADER_RE = re.compile(r'\A\[([^\[\]\r\n]+)\]\Z')
DICTIONARY_SHA256 = '62590e3683064ac8605c9b89a1fabd2f6ff8654feafea16f1e25bbf595da3769'
DICTIONARY_RELATIVE_PATH = Path('share/extensions/lm-english-dictionaries-2025.04.01.oxt')

def parse_versionrc_buildid(text):
    section = None
    matches = []
    for line in text.replace('\r\n', '\n').split('\n'):
        if line.lstrip().startswith('['):
            header = SECTION_HEADER_RE.match(line)
            section = header.group(1) if header else None
            continue
        if ANY_BUILDID_RE.match(line):
            strict = BUILDID_LINE_RE.match(line)
            if section != 'Version' or not strict:
                return None
            matches.append(strict.group(1))
    if len(matches) != 1:
        return None
    return matches[0]

def sha(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()

def is_elf(path):
    with path.open('rb') as f:
        return f.read(4) == b'\x7fELF'

def safe_path(root, relative):
    p = Path(relative)
    if p.is_absolute() or '..' in p.parts or not relative:
        raise ValueError(f'Unsafe manifest path: {relative}')
    result = root / p
    try:
        resolved = result.resolve(strict=True)
    except RuntimeError as exc:
        raise ValueError(f'Symlink loop: {relative}') from exc
    except OSError as exc:
        if exc.errno == errno.ELOOP:
            raise ValueError(f'Symlink loop: {relative}') from exc
        raise ValueError(f'Unresolvable manifest path: {relative}') from exc
    if not resolved.is_relative_to(root.resolve()):
        raise ValueError(f'Escaping symlink: {relative}')
    return result

def validate_core_libraries(base, label):
    existing_core_libs = []
    for lib in LOK_CORE_LIBRARIES:
        entry = base / lib
        if entry.exists() or entry.is_symlink():
            if entry.is_symlink():
                try:
                    safe_path(base, lib)
                except ValueError as exc:
                    if not isinstance(exc.__cause__, FileNotFoundError):
                        raise
                raise ValueError(f'{label} incomplete: {lib}')
            resolved = safe_path(base, lib)
            if not resolved.is_file():
                raise ValueError(f'{label} incomplete: {lib}')
            existing_core_libs.append(lib)
    if not existing_core_libs:
        raise ValueError(f'{label} incomplete: program/libsofficeapp.so or program/libmergedlo.so')
    return existing_core_libs

def inventory(root, excluded=('manifest.json',)):
    entries = []
    for p in sorted(root.rglob('*')):
        if p.parent == root and p.name in excluded:
            continue
        if p.is_dir() and not p.is_symlink():
            continue
        relative = p.relative_to(root).as_posix()
        safe_path(root, relative)
        if p.is_symlink():
            target = p.resolve()
            if target.is_dir():
                raise ValueError(f'Directory symlink unsupported: {relative}')
            if not target.is_file():
                raise ValueError(f'Unsupported symlink target: {relative}')
            entries.append(dict(path=relative, type='symlink', target=os.readlink(p), sha256=sha(target)))
        elif p.is_dir():
            continue
        elif p.is_file():
            entries.append(dict(path=relative, type='file', size=p.stat().st_size, sha256=sha(p)))
        else:
            raise ValueError(f'Unsupported file type: {relative}')
    return entries

def dependencies(root):
    reports, unresolved_errors, mixed_errors = [], [], []
    root_resolved = root.resolve()
    program_dir = (root / 'program').resolve()
    seen_targets = set()
    env = loader_environment(root / 'program')
    for p in sorted((root / 'program').glob('*')):
        if p.is_symlink():
            sym_target = safe_path(root, p.relative_to(root).as_posix()).resolve()
            if not sym_target.is_file() or sym_target.parent == program_dir:
                continue
            candidate = sym_target
        elif p.is_file():
            candidate = p.resolve()
        else:
            continue
        if candidate in seen_targets or not is_elf(candidate):
            continue
        seen_targets.add(candidate)
        result = subprocess.run(['ldd', str(candidate)], env=env, text=True, capture_output=True)
        if 'not a dynamic executable' in result.stderr:
            continue
        if 'not found' in result.stdout:
            unresolved_errors.append(p.name + ': ' + result.stdout)
        resolved = []
        for line in result.stdout.splitlines():
            # Paths containing spaces are parsed through the trailing address.
            stripped = line.strip()
            if ' => /' in line:
                name, target = stripped.split(' => ', 1)
                target = target.rsplit(' (', 1)[0]
                target_path = Path(target).resolve()
                internal = bool(INTERNAL.search(name) or INTERNAL.search(target_path.name))
                if internal and not target_path.is_relative_to(root_resolved):
                    mixed_errors.append(f'Mixed LO internal library: {name} -> {target}')
                resolved.append(dict(soname=name, origin='runtime' if target_path.is_relative_to(root_resolved) else 'host', path=target))
            elif stripped.startswith('/') and ' => not found' not in stripped:
                target = stripped.rsplit(' (', 1)[0]
                target_path = Path(target).resolve()
                name = Path(target).name
                if (INTERNAL.search(name) or INTERNAL.search(target_path.name)) and not target_path.is_relative_to(root_resolved):
                    mixed_errors.append(f'Mixed LO internal library: {name} -> {target}')
        dynamic = subprocess.run(['readelf', '-d', str(candidate)], capture_output=True, text=True, check=True).stdout
        reports.append(dict(file=p.relative_to(root).as_posix(), dependencies=resolved,
                            rpath=[line.strip() for line in dynamic.splitlines() if 'RPATH' in line or 'RUNPATH' in line], warnings=result.stderr.strip()))
    return reports, unresolved_errors, mixed_errors

def copy_file(source, target):
    src_path = Path(source)
    if not src_path.is_file():
        raise ValueError(f'Unsupported file type: {source}')
    # Reflink copies retain independent file ownership; no hard links to source.
    subprocess.run(['cp', '--reflink=auto', '--preserve=mode,timestamps', str(source), str(target)], check=True)
    return str(target)

def loader_environment(library_path=None):
    env = dict(os.environ)
    for name in ('LD_LIBRARY_PATH', 'LD_PRELOAD', 'LD_AUDIT'):
        env.pop(name, None)
    if library_path is not None:
        env['LD_LIBRARY_PATH'] = str(library_path)
    return env

def install_dictionary_extension(source, runtime_root):
    """Copy the pinned English dictionary extension into a staged runtime."""
    if source is None:
        return None
    source = Path(source)
    if source.is_symlink() or not source.is_file():
        raise ValueError('Dictionary extension must be a regular non-symlink file')
    size = source.stat().st_size
    if size <= 0 or size > 8 * 1024 * 1024:
        raise ValueError('Dictionary extension size is unsafe')
    if sha(source) != DICTIONARY_SHA256:
        raise ValueError('Dictionary extension SHA256 mismatch')
    target = runtime_root / DICTIONARY_RELATIVE_PATH
    target.parent.mkdir(parents=True, exist_ok=True)
    copy_file(source, target)
    if target.is_symlink() or sha(target) != DICTIONARY_SHA256:
        raise ValueError('Staged dictionary extension verification failed')
    return target

def application_dependencies(root):
    """Audit packaged application/Qt ELF objects, retaining host dependencies."""
    env = loader_environment(root / 'lib')
    reports, errors = [], []
    for path in sorted(root.rglob('*')):
        if not path.is_file() or path.is_relative_to(root / 'runtime') or not is_elf(path):
            continue
        result = subprocess.run(['ldd', str(path)], env=env, text=True, capture_output=True)
        if 'not a dynamic executable' in result.stderr:
            continue
        relative = path.relative_to(root).as_posix()
        if 'not found' in result.stdout or result.returncode:
            errors.append(relative + ': ' + result.stdout + result.stderr)
        for line in result.stdout.splitlines():
            name, sep, target = line.strip().partition(' => ')
            if sep and name.startswith('libQt6') and target.startswith('/'):
                found = Path(target.rsplit(' (', 1)[0]).resolve()
                if not found.is_relative_to(root / 'lib'):
                    raise ValueError(f'{relative}: Qt dependency outside package: {name}')
        dynamic = subprocess.run(['readelf', '-d', str(path)], text=True, capture_output=True, check=True).stdout
        reports.append(dict(file=relative, ldd=result.stdout, warnings=result.stderr,
                            rpath=[line.strip() for line in dynamic.splitlines() if 'RPATH' in line or 'RUNPATH' in line]))
    return reports, errors

def stage(args):
    source, dest = args.source.resolve(), args.dest.absolute()
    if dest.exists() or dest.is_symlink():
        raise ValueError('Staging destination must not exist; refusing to overwrite')
    if dest.resolve().is_relative_to(source):
        raise ValueError('Staging destination must be outside the source runtime')
    for name in ALLOWED:
        entry = source / name
        if entry.exists() or entry.is_symlink():
            safe_path(source, name)
            if entry.is_symlink() or not (entry.is_dir() or entry.is_file()):
                raise ValueError(f'Source incomplete: {name}')
    if not (source / 'program').is_dir():
        raise ValueError('Source incomplete: program')
    validate_core_libraries(source, 'Source')
    for item in ('program/fundamentalrc', 'program/bootstraprc', 'program/services.rdb',
                 'program/types.rdb', 'program/versionrc', 'share', 'LICENSE', 'NOTICE'):
        if not (source / item).exists():
            raise ValueError(f'Source incomplete: {item}')
        safe_path(source, item)
    if (source / 'share').is_symlink() or not (source / 'share').is_dir():
        raise ValueError('Source incomplete: share')
    for item in ('program/fundamentalrc', 'program/bootstraprc', 'program/services.rdb',
                 'program/types.rdb', 'program/versionrc', 'LICENSE', 'NOTICE'):
        if not (source / item).is_file():
            raise ValueError(f'Source incomplete: {item}')
    versionrc = (source / 'program/versionrc').read_text(encoding='utf-8')
    source_commit = parse_versionrc_buildid(versionrc)
    if source_commit not in VALIDATED_SOURCE_COMMITS:
        raise ValueError(f'Unsupported LibreOffice Core buildid: {source_commit}')
    dest.mkdir(parents=True)
    try:
        for name in ALLOWED:
            p = source / name
            if p.is_dir():
                shutil.copytree(p, dest / name, symlinks=True, copy_function=copy_file)
            elif p.is_file():
                copy_file(p, dest / name)
        install_dictionary_extension(args.dictionary_extension, dest)
        reports, unresolved_errors, mixed_errors = dependencies(dest)
        if mixed_errors:
            raise ValueError('\n'.join(mixed_errors))
        if unresolved_errors and not args.allow_unresolved:
            raise ValueError('\n'.join(unresolved_errors))
        manifest = dict(schema=SCHEMA, version=args.version, sourceCommit=source_commit,
                        sourceTag=args.tag, provenance=args.provenance, architecture=platform.machine(), platform='linux',
                        buildConfiguration=args.build_configuration or 'Unknown: historical installation; no clean build record',
                        headers=json.loads((Path(__file__).resolve().parents[2]/'engine/lok25/headers.json').read_text()), compatibility=dict(protocol=2, unipoll='Validated 25.8.3.2 only', atexit='Isolated helper _Exit after owned cleanup'),
                        unresolvedDependencies=unresolved_errors, licenses=['LICENSE', 'LICENSE.html', 'NOTICE', 'CREDITS.fodt'], dependencies=reports,
                        cleanCIArtifact=False, redistributableReviewComplete=False, files=inventory(dest))
        (dest / 'manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n')
    except Exception:
        shutil.rmtree(dest, ignore_errors=True)
        raise
    print(json.dumps(dict(runtime=str(dest), files=len(manifest['files']), sourceCommit=manifest['sourceCommit'], cleanCIArtifact=False)))

def verify_files(root, manifest, excluded=('manifest.json',)):
    if (type(manifest.get('schema')) is not int or manifest['schema'] != SCHEMA
            or manifest.get('architecture') != platform.machine()):
        raise ValueError('Manifest schema/architecture incompatible')
    expected = set()
    for f in manifest['files']:
        rel = f['path']
        p = safe_path(root, rel)
        if rel in expected:
            raise ValueError('Duplicate manifest path')
        expected.add(rel)
        entry_type = f.get('type')
        if entry_type == 'symlink':
            if not p.is_symlink() or os.readlink(p) != f.get('target'):
                raise ValueError(f'Symlink mismatch: {rel}')
        elif entry_type == 'file':
            if p.is_symlink():
                raise ValueError(f'Unexpected symlink for manifested file: {rel}')
        else:
            raise ValueError(f'Unsupported manifest entry type: {rel}')
        if not p.is_file() or sha(p) != f['sha256']:
            raise ValueError(f'SHA256 mismatch: {rel}')
    actual = {f['path'] for f in inventory(root, excluded)}
    if expected != actual:
        raise ValueError(f'Unmanifested/missing files: {actual ^ expected}')
    return len(expected)

def verify(root, allow_unresolved=False):
    root = root.resolve()
    manifest_path = root / 'manifest.json'
    if manifest_path.is_symlink():
        raise ValueError('Runtime manifest cannot be a symlink')
    if not manifest_path.is_file():
        raise ValueError('Runtime manifest is missing or not a regular file')
    raw = manifest_path.read_bytes()
    manifest = json.loads(raw)
    if manifest.get('engineContract') is not None:
        return verify_pinned_runtime(root, raw, manifest, allow_unresolved)
    source_commit = manifest.get('sourceCommit')
    if source_commit not in VALIDATED_SOURCE_COMMITS:
        raise ValueError(f'Unsupported runtime sourceCommit: {source_commit}')
    validate_core_libraries(root, 'Runtime')
    versionrc_path = safe_path(root, 'program/versionrc')
    if not versionrc_path.is_file():
        raise ValueError('Runtime incomplete: program/versionrc')
    versionrc_commit = parse_versionrc_buildid(versionrc_path.read_text(encoding='utf-8'))
    if versionrc_commit not in VALIDATED_SOURCE_COMMITS or versionrc_commit != source_commit:
        raise ValueError(
            f'Runtime versionrc buildid mismatch: {versionrc_commit} != {source_commit}')
    count = verify_files(root, manifest)
    reports, unresolved_errors, mixed_errors = dependencies(root)
    if mixed_errors:
        raise ValueError('\n'.join(mixed_errors))
    if unresolved_errors and not allow_unresolved:
        raise ValueError('\n'.join(unresolved_errors))
    return dict(verified=True, files=count, dependenciesChecked=len(reports),
                cleanCIArtifact=manifest['cleanCIArtifact'],
                dependenciesResolved=not unresolved_errors,
                unresolvedDependencies=unresolved_errors)

def verify_pinned_runtime(root, raw, manifest, allow_unresolved=False):
    pin_file = (KIT_ROOT / 'KitPairPin.h').read_text(encoding='utf-8')
    pin = re.search(r'^inline constexpr char kitManifestPin\[\] = "([0-9a-f]{64})";$',
                    pin_file, re.MULTILINE)
    if not pin or hashlib.sha256(raw).hexdigest() != pin.group(1):
        raise ValueError('Kit manifest pin mismatch')
    validate_core_libraries(root, 'Runtime')
    # The candidate manifest contains regular files only. Adapt the in-memory
    # records to the common inventory checker without rewriting the pin.
    count = verify_files(root, {
        **manifest, 'files': [{**entry, 'type': 'file'} for entry in manifest['files']],
    })
    reports, unresolved, mixed = dependencies(root)
    if mixed or (unresolved and not allow_unresolved):
        raise ValueError('\n'.join(mixed + unresolved))
    return dict(verified=True, files=count, dependenciesChecked=len(reports),
                manifestSha256=pin.group(1), sourceCommit=manifest['sourceCommit'],
                cleanCIArtifact=False, dependenciesResolved=not unresolved,
                unresolvedDependencies=unresolved)

def verify_package(root, allow_unresolved=False):
    root = root.resolve()
    manifest_path = root / 'package-manifest.json'
    if manifest_path.is_symlink():
        raise ValueError('Package manifest cannot be a symlink')
    if not manifest_path.is_file():
        raise ValueError('Package manifest is missing or not a regular file')
    manifest = json.loads(manifest_path.read_text())
    count = verify_files(root, manifest, ('package-manifest.json',))
    reports, errors = application_dependencies(root)
    if errors and not allow_unresolved:
        raise ValueError('\n'.join(errors))
    return dict(packageVerified=True, files=count, applicationELFsChecked=len(reports),
                applicationDependenciesResolved=not errors, applicationUnresolvedDependencies=errors,
                runtime=verify(root / 'runtime/libreoffice', allow_unresolved),
                cleanCIArtifact=False)

def package_application(build, dest, qtpaths, pinned):
    # Executables have $ORIGIN/lib RUNPATH; qt.conf keeps imports/plugins local.
    for name in ('libreoffice-modern', 'lm-lok-worker'):
        copy_file(build / name, dest / name)
    if not qtpaths:
        raise ValueError('qtpaths6 unavailable')
    qml = Path(subprocess.check_output([qtpaths, '--query', 'QT_INSTALL_QML'], text=True).strip())
    plugins = Path(subprocess.check_output([qtpaths, '--query', 'QT_INSTALL_PLUGINS'], text=True).strip())
    qt_libraries = Path(subprocess.check_output(
        [qtpaths, '--query', 'QT_INSTALL_LIBS'], text=True).strip()).resolve()
    # Baseline staging deliberately includes QtQuick/QtQml import families to
    # cover lazy dialog/Controls imports. Clean CI should use qmlimportscanner.
    for name in ('QtQuick', 'QtQml'):
        shutil.copytree(qml / name, dest / 'qml' / name, symlinks=False, copy_function=copy_file)
    for name in ('platforms', 'wayland-shell-integration', 'wayland-graphics-integration-client',
                 'platforminputcontexts', 'platformthemes'):
        if (plugins / name).exists():
            shutil.copytree(plugins / name, dest / 'plugins' / name, symlinks=False, copy_function=copy_file)
    images = plugins / 'imageformats'
    if images.is_dir():
        target = dest / 'plugins/imageformats'
        target.mkdir()
        if pinned:
            # Bundle the Qt formats independent of optional third-party KDE plugins.
            # Writer's document filters come from the separately verified Kit.
            for name in ('gif', 'ico', 'jpeg', 'svg', 'tga', 'tiff', 'wbmp', 'webp'):
                plugin = images / f'libq{name}.so'
                if plugin.is_file():
                    copy_file(plugin, target / plugin.name)
        else:
            shutil.copytree(images, target, dirs_exist_ok=True, copy_function=copy_file)
    lib = dest / 'lib'
    lib.mkdir()
    needed = set()
    # Include Qt libraries used by plugins and QML plugins, not just executable.
    for p in list(dest.rglob('*.so')) + [dest / 'libreoffice-modern', dest / 'lm-lok-worker']:
        output = subprocess.run(['ldd', str(p)], env=loader_environment(qt_libraries),
                                text=True, capture_output=True, check=False).stdout
        for line in output.splitlines():
            if ' => /' in line:
                target = line.strip().split(' => ', 1)[1].rsplit(' (', 1)[0]
                library = Path(target)
                if library.name.startswith('libQt6'):
                    if not library.resolve().is_relative_to(qt_libraries):
                        raise ValueError(f'{p.name}: Qt library is outside the selected kit: {library.name}')
                    needed.add(library)
    for p in needed:
        copy_file(p.resolve(), lib / p.name)
    (dest / 'qt.conf').write_text('[Paths]\nPrefix=.\nLibraries=lib\nPlugins=plugins\nQmlImports=qml\n')
    # app code discovers its bundled runtime. Inherited developer overrides are
    # removed by this entry point; helper also sanitizes dynamic loader env.
    (dest / 'launch').write_text("""#!/bin/sh
set -eu
app_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
case "$app_dir" in *:*|*';'*) echo "Unsupported loader separator in installation path" >&2; exit 2;; esac
unset LM_LO_RUNTIME LM_LO_PROFILE LM_LO_DICTIONARY_EXTENSION LD_PRELOAD LD_AUDIT LD_LIBRARY_PATH QML_IMPORT_PATH QML2_IMPORT_PATH QT_PLUGIN_PATH QT_QPA_PLATFORM_PLUGIN_PATH
export LD_LIBRARY_PATH="$app_dir/lib"
export LM_RUNTIME_REQUIRE_MANIFEST=1
exec "$app_dir/libreoffice-modern" "$@"
""")
    (dest / 'launch').chmod(0o755)
    notices = dest / 'licenses'
    notices.mkdir()
    shutil.copy2(Path(__file__).with_name('redistribution-notes.md'), notices / 'redistribution-notes.md')
    # Capture host package provenance/licenses for bundled Qt objects. Preserve
    # omissions explicitly; this development package is not release cleared.
    package_names = set()
    if shutil.which('pacman'):
        for p in needed:
            result = subprocess.run(['pacman', '-Qoq', str(p.resolve())], text=True, capture_output=True)
            if result.returncode == 0:
                package_names.add(result.stdout.strip())
    for name in package_names:
        info = subprocess.run(['pacman', '-Qi', name], capture_output=True, text=True).stdout
        (notices / (name + '.package.txt')).write_text(info)
        license_dir = Path('/usr/share/licenses') / name
        if license_dir.exists():
            shutil.copytree(license_dir, notices / name, dirs_exist_ok=True)
    return len(needed)

def package(args):
    if sys.platform != 'linux':
        raise ValueError('The preview bundle builder requires Linux ELF tooling')
    source, dest = args.source.resolve(), args.dest.absolute()
    build = args.build.resolve()
    if dest.exists() or dest.is_symlink():
        raise ValueError('Package destination must not exist')
    if any(dest.resolve().is_relative_to(root) for root in (source, build)):
        raise ValueError('Package destination must be outside the input trees')
    pinned = args.command == 'package-dev'
    if pinned:
        runtime = verify(source, args.allow_unresolved)
        if 'manifestSha256' not in runtime:
            raise ValueError('Development packaging requires the pinned 26.8 Kit')
    qtpaths = (args.qtpaths if pinned else None) or shutil.which('qtpaths6')
    if not qtpaths and Path('/usr/lib/qt6/bin/qtpaths6').is_file():
        qtpaths = '/usr/lib/qt6/bin/qtpaths6'
    dest.mkdir(parents=True)
    try:
        count = package_application(build, dest, qtpaths, pinned)
        runtime_dest = dest / 'runtime/libreoffice'
        if pinned:
            shutil.copytree(source, runtime_dest, copy_function=copy_file)
        else:
            stage(argparse.Namespace(**{**vars(args), 'dest': runtime_dest}))
        reports, errors = application_dependencies(dest)
        if errors and not args.allow_unresolved:
            raise ValueError('\n'.join(errors))
        manifest = dict(schema=1, platform='linux', architecture=platform.machine(),
                        qtVersion=subprocess.check_output([qtpaths, '--qt-version'], text=True).strip(),
                        cleanCIArtifact=False, redistributableReviewComplete=False,
                        applicationELFsChecked=len(reports), applicationDependenciesResolved=not errors,
                        hostDependencies='System libraries remain required',
                        files=inventory(dest, ('package-manifest.json',)))
        (dest / 'package-manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
        verify_package(dest, args.allow_unresolved)
    except Exception:
        # The verified Kit can be read-only. Only make directories created
        # by this invocation writable so cleanup can remove its own copies.
        for directory, _, _ in os.walk(dest):
            Path(directory).chmod(0o700)
        shutil.rmtree(dest)
        raise
    print(json.dumps(dict(package=str(dest), qtLibraries=count, cleanCIArtifact=False)))

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='command', required=True)
    for command in ('stage', 'package'):
        p = sub.add_parser(command)
        p.add_argument('--source', type=Path, required=True)
        p.add_argument('--dest', type=Path, required=True)
        p.add_argument('--version', required=True)
        p.add_argument('--tag', default='libreoffice-25.8.3.2')
        p.add_argument('--provenance', required=True)
        p.add_argument('--build-configuration')
        p.add_argument('--allow-unresolved', action='store_true', help='Development experiment only: preserve unresolved dependencies in manifest; release remains blocked')
        p.add_argument('--dictionary-extension', type=Path,
                       help='Pinned English dictionary OXT to include in the staged runtime')
        if command == 'package':
            p.add_argument('--build', type=Path, required=True)
    for command in ('verify', 'verify-package'):
        p = sub.add_parser(command)
        p.add_argument('root', type=Path)
        p.add_argument('--allow-unresolved', action='store_true')
    preview = sub.add_parser('package-dev', help='Assemble the exact pinned 26.8 Linux developer preview')
    preview.add_argument('--source', type=Path, required=True)
    preview.add_argument('--dest', type=Path, required=True)
    preview.add_argument('--build', type=Path, required=True)
    preview.add_argument('--qtpaths', required=True, help='qtpaths from the application build Qt kit')
    preview.add_argument('--allow-unresolved', action='store_true')
    args = parser.parse_args()
    if args.command == 'verify':
        print(json.dumps(verify(args.root, args.allow_unresolved)))
    elif args.command == 'verify-package':
        print(json.dumps(verify_package(args.root, args.allow_unresolved)))
    elif args.command in ('package', 'package-dev'):
        package(args)
    else:
        globals()[args.command](args)

if __name__ == '__main__':
    try:
        main()
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
