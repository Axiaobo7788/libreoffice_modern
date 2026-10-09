#!/usr/bin/env python3
"""Move an ignored staged package, verify it, and capture a real bundled Writer."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--package', type=Path, required=True)
parser.add_argument('--destination', type=Path, required=True)
parser.add_argument('--document', type=Path, required=True)
parser.add_argument('--allow-unresolved', action='store_true', help='Explicit development-only dependency limitations')
a = parser.parse_args()
if a.destination.exists():
    raise SystemExit('Destination exists; refusing to overwrite')
a.destination.parent.mkdir(parents=True, exist_ok=True)
# Rename preserves an exact package and proves old installation path is absent.
shutil.move(str(a.package), a.destination)
root = a.destination.resolve()
verify = [sys.executable, str(Path(__file__).with_name('runtime-tool.py')), 'verify-package', str(root)]
if a.allow_unresolved:
    verify.append('--allow-unresolved')
audit = subprocess.run(verify, capture_output=True, text=True, check=True)
(root/'relocation-dependencies.json').write_text(audit.stdout)
env = dict(os.environ)
# Poison common developer overrides. launch must clear these; successful open
# must come from its own hashed runtime, independently of historical checkout.
env.update(LM_LO_RUNTIME='/missing/foreign-runtime', LM_LO_PROFILE='/missing/foreign-profile',
           LD_LIBRARY_PATH='/usr/lib/libreoffice/program', QT_FORCE_STDERR_LOGGING='1')
with (root/'relocation-runtime.log').open('w') as log:
    result = subprocess.run([str(root/'launch'), '--smoke-output', str(root/'relocation.png'), str(a.document.resolve())], cwd='/', env=env, stdout=log, stderr=subprocess.STDOUT, timeout=45)
report = dict(exitCode=result.returncode, originalDirectoryAbsent=not a.package.exists(), newRoot=str(root),
              realFrame=(root/'relocation.png').exists(), cleanCIArtifact=False, platform='linux-host-only')
(root/'relocation-result.json').write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps(report))
raise SystemExit(result.returncode)
