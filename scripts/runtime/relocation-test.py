#!/usr/bin/env python3
"""Relocate a verified Linux preview and open a generated ODT under private GUI isolation."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--package', type=Path, required=True)
    parser.add_argument('--destination', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    smoke = runpy.run_path(str(ROOT / 'scripts/agent/run-core-smoke.py'))
    if smoke['require_owned_gui_isolation'](parser)['mode'] != 'offscreen':
        parser.error('The relocation probe requires the private offscreen harness')

    local = (ROOT / '.local').resolve()
    source, destination, output = (path.resolve() for path in
                                   (args.package, args.destination, args.output))
    paths = (source, destination, output)
    if any(not path.is_relative_to(local) or path == local for path in paths):
        parser.error('Package, destination and output must be inside .local')
    if any(a.is_relative_to(b) for a in paths for b in paths if a != b) or len(set(paths)) != 3:
        parser.error('Use separate package, destination and evidence trees')
    if destination.exists() or output.exists() or not source.is_dir():
        parser.error('Only move a package into a new destination and capture into a new output')
    output.mkdir(parents=True)

    def audit(root, phase):
        with (output / f'{phase}.json').open('w') as report:
            subprocess.run([sys.executable, str(ROOT / 'scripts/runtime/runtime-tool.py'),
                            'verify-package', str(root)], stdout=report, check=True)

    audit(source, 'before-move')
    destination.parent.mkdir(parents=True, exist_ok=True)
    source.rename(destination)
    audit(destination, 'after-move')
    fixtures = output / 'fixtures'
    subprocess.run([sys.executable, str(ROOT / 'scripts/generate-fixtures.py'), str(fixtures)], check=True)

    # Prove the packaged launch path ignores inherited development overrides.
    env = dict(os.environ, LM_LO_RUNTIME='/missing/foreign-runtime',
               LM_LO_PROFILE='/missing/foreign-profile', LD_LIBRARY_PATH='/missing/foreign-libs',
               QT_PLUGIN_PATH='/missing/foreign-plugins', QT_FORCE_STDERR_LOGGING='1')
    frame = output / 'writer.png'
    log = output / 'runtime.log'
    launch = smoke['owned_command'](destination / 'launch',
                                    ('--smoke-output', str(frame), str(fixtures / '多页 validation.odt')))
    with log.open('w') as stream:
        result = subprocess.run(launch, cwd='/', env=env, stdout=stream,
                                stderr=subprocess.STDOUT, timeout=45)
    audit(destination, 'after-launch')
    image = frame.read_bytes() if frame.is_file() else b''
    mappings = log.read_text(errors='replace')
    report = dict(exitCode=result.returncode, originalDirectoryAbsent=not source.exists(),
                  realFrame=image.startswith(b'\x89PNG\r\n\x1a\n'),
                  frameSha256=hashlib.sha256(image).hexdigest() if image else None,
                  bundledQt='Validated Qt mappings:' in mappings,
                  bundledLibreOffice='Validated LO mappings:' in mappings,
                  immutableInventory=True, cleanCIArtifact=False, platform='linux-host-only')
    (output / 'relocation-result.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))
    return 0 if (result.returncode == 0 and report['realFrame'] and report['originalDirectoryAbsent']
                 and report['bundledQt'] and report['bundledLibreOffice']) else 1


if __name__ == '__main__':
    sys.exit(main())
