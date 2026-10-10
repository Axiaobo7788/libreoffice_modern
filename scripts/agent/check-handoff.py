#!/usr/bin/env python3
"""Read-only recovery audit. Never fetch, mutate Git, run the app or contact a reviewer."""
import argparse
import hashlib
import json
import re
import struct
import subprocess
import sys
from pathlib import Path
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[2]
REQUIRED = (
    'AGENTS.md', 'docs/agent/AUTONOMY.md', 'docs/agent/STATE.md',
    'docs/agent/ROADMAP.md', 'docs/agent/git-governance.md',
    'docs/agent/chrome-review.md', 'docs/ui/classic-parity.md',
    'docs/ui/classic-reference.md', 'docs/ui/classic-iteration-01.md',
    'docs/integration-review-v2.md', 'docs/validation-development.md',
    'docs/ui/command-coverage.csv',
)


def git(root, *args):
    return subprocess.check_output(['git', *args], cwd=root, text=True).strip()


def without_fences(text):
    return re.sub(r'^```[^\n]*\n.*?^```\s*$', '', text, flags=re.M | re.S)


def anchors(text):
    # GitHub heading slug rules used by this repository, including Chinese headings.
    found = set()
    counts = {}
    for heading in re.findall(r'^#{1,6}\s+(.+)$', without_fences(text), re.M):
        slug = re.sub(r'[^\w\- ]', '', heading.lower()).replace(' ', '-')
        count = counts.get(slug, 0)
        counts[slug] = count + 1
        found.add(slug if count == 0 else f'{slug}-{count}')
    return found


def check_links(root, documents, errors):
    count = 0
    for relative in documents:
        path = root / relative
        if not path.is_file():
            errors.append(f'Missing tracked document: {relative}')
            continue
        text = without_fences(path.read_text())
        for target in re.findall(r'!?\[[^\]\n]*\]\((<[^>]+>|[^)\n]+)\)', text):
            target = target.strip().strip('<>')
            parts = urlsplit(target)
            if parts.scheme in ('https', 'http'):
                if not parts.netloc or ' ' in target:
                    errors.append(f'Malformed URL in {relative}: {target}')
                continue  # No network request and no private repository data transmission.
            if parts.scheme:
                continue
            destination = (path.parent / unquote(parts.path)).resolve() if parts.path else path
            if not destination.is_relative_to(root):
                errors.append(f'Local link escapes repository in {relative}: {target}')
            elif not destination.exists():
                errors.append(f'Broken local link in {relative}: {target}')
            elif parts.fragment and destination.suffix == '.md':
                if unquote(parts.fragment) not in anchors(destination.read_text()):
                    errors.append(f'Broken heading link in {relative}: {target}')
            count += 1
    return count


def check_snapshot(root, state, errors):
    rows = re.findall(r'^\| (origin/[^| ]+) \| `([a-f0-9]{40})` \|$', state, re.M)
    if len(rows) < 5:
        errors.append('STATE must identify the five audited remote refs with exact SHAs')
    for ref, recorded in rows:
        try:
            actual = git(root, 'rev-parse', '--verify', ref)
            if actual != recorded:
                errors.append(f'Stale STATE ref {ref}: recorded {recorded}, actual {actual}; refresh state after fetch')
        except subprocess.CalledProcessError:
            errors.append(f'Missing ref {ref}; fetch explicitly and re-audit')
    return len(rows)


def verify_file(root, path, expected, errors, missing, required):
    if not path.is_file():
        missing.append(str(path.relative_to(root)))
        if required:
            errors.append(f'Required local evidence missing: {path.relative_to(root)}')
        return False
    if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
        errors.append(f'SHA256 mismatch: {path.relative_to(root)}')
        return False
    return True


def local_evidence(root, source, errors, required):
    initial_error_count = len(errors)
    missing = []
    checked = 0
    comparison = root / '.local/classic-iteration-01/comparison.json'
    selected = root / '.local/ui-evidence/ee77a3c3f276-mfolfo93/selected/manifest.json'
    for path, kind in ((comparison, 'comparison'), (selected, 'manifest')):
        if not path.is_file():
            missing.append(str(path.relative_to(root)))
            if required:
                errors.append(f'Required local evidence missing: {path.relative_to(root)}')
            continue
        data = json.loads(path.read_text())
        if data.get('sourceCommit') != source:
            errors.append(f'Wrong evidence source: {path.relative_to(root)}')
        images = data['screenshots']
        if len(images) != (5 if kind == 'comparison' else 16):
            errors.append(f'Unexpected screenshot inventory: {path.relative_to(root)}')
        for entry in images:
            relative = Path(entry['file'])
            if relative.is_absolute() or '..' in relative.parts:
                errors.append('Unsafe evidence filename')
                continue
            image = path.parent / relative
            if verify_file(root, image, entry['sha256'], errors, missing, required):
                checked += 1
                raw = image.read_bytes()
                if len(raw) < 24 or raw[:8] != b'\x89PNG\r\n\x1a\n':
                    errors.append(f'Not an actual PNG: {relative}')
                elif kind == 'manifest' and struct.unpack('>II', raw[16:24]) != (entry['publishedWidth'], entry['publishedHeight']):
                    errors.append(f'PNG dimensions differ from manifest: {relative}')
        if kind == 'manifest' and (data.get('testResult') != 'PASS' or data.get('captureCounts') != {'1': 219, '2': 219}):
            errors.append('Historical icon manifest test identity differs from documented snapshot')
    log = root / '.local/classic-iteration-01/full-ctest.txt'
    if not log.is_file():
        missing.append(str(log.relative_to(root)))
        if required:
            errors.append('Required historical CTest log missing')
    elif '100% tests passed out of 13' not in log.read_text():
        errors.append('Historical CTest log does not match documented 13/13 result')
    status = 'BLOCKED' if len(errors) > initial_error_count else ('PARTIAL' if missing else 'VERIFIED')
    return {'checkedScreenshotHashes': checked, 'missing': missing, 'status': status,
            'applicationRegressionThisRun': 'NOT RUN'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--require-local-evidence', action='store_true',
                        help='Fail if this host lacks ignored historical screenshots/logs; clones may omit them')
    args = parser.parse_args()
    errors = []
    for path in REQUIRED:
        if not (ROOT / path).is_file():
            errors.append(f'Missing recovery entry: {path}')
    if errors:
        print(json.dumps({'status': 'BLOCKED', 'errors': errors}, indent=2))
        return 1
    state = (ROOT / 'docs/agent/STATE.md').read_text()
    refs = check_snapshot(ROOT, state, errors)
    # This is the verified application source, not the current documentation commit.
    match = re.search(r'最新验证应用 source：`([a-f0-9]{40})`', state)
    if not match:
        raise ValueError('STATE lacks exact verified application source SHA')
    source = match[1]
    ancestor = subprocess.run(['git', 'merge-base', '--is-ancestor', source, 'HEAD'], cwd=ROOT).returncode == 0
    if not ancestor:
        errors.append('Verified application source is not in current HEAD ancestry')
    changes = git(ROOT, 'diff', '--name-only', source).splitlines()
    changes += git(ROOT, 'ls-files', '--others', '--exclude-standard').splitlines()
    application_changes = [p for p in changes if not (
        p.endswith('.md') or p.startswith('scripts/agent/'))]
    if application_changes:
        errors.append('Application differs from last verified source; update evidence/state: ' + ', '.join(application_changes))
    names = git(ROOT, 'ls-files', '--cached', '--others', '--exclude-standard', '--', '*.md').splitlines()
    links = check_links(ROOT, sorted(set(names)), errors)
    icons = json.loads((ROOT / 'docs/ui/classic-icon-sources.json').read_text())['icons']
    if len(icons) != 64:
        errors.append('Standard icon source inventory must contain 64 assets')
    for entry in icons:
        path = (ROOT / entry['asset']).resolve()
        if not path.is_relative_to(ROOT) or not path.is_file():
            errors.append('Missing/unsafe Standard asset: ' + entry['asset'])
        elif hashlib.sha256(path.read_bytes()).hexdigest() != entry['sha256']:
            errors.append('Standard asset hash differs from pinned inventory: ' + entry['asset'])
    for relative in ('AGENTS.md', 'docs/agent/STATE.md', 'docs/ui/classic-parity.md'):
        if 'ACCEPT WITH CONDITIONS' not in (ROOT / relative).read_text():
            errors.append('Missing architecture condition boundary: ' + relative)
    evidence = local_evidence(ROOT, source, errors, args.require_local_evidence)
    result = {
        'status': 'BLOCKED' if errors else evidence['status'],
        'currentBranch': git(ROOT, 'branch', '--show-current'),
        'currentHead': git(ROOT, 'rev-parse', 'HEAD'),
        'workingTree': git(ROOT, 'status', '--porcelain=v1'),
        'worktrees': git(ROOT, 'worktree', 'list', '--porcelain'),
        'snapshotRefsChecked': refs, 'verifiedApplicationSource': source,
        'applicationSourceUnchanged': not application_changes,
        'documentsChecked': len(set(names)), 'localLinksChecked': links,
        'standardAssetHashesChecked': len(icons), 'historicalEvidence': evidence,
        'mermaidSyntax': 'NOT RUN by this Python audit; use a real Mermaid parser separately',
        'remoteFreshness': 'NOT RUN by this read-only tool; fetch explicitly before remote decisions',
        'errors': errors,
    }
    print(json.dumps(result, ensure_ascii=False, indent=2))
    return 1 if errors else 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as exc:
        print(json.dumps({'status': 'BLOCKED', 'error': str(exc)}, ensure_ascii=False))
        sys.exit(1)
