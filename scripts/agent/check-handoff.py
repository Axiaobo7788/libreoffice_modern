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
ICON_SOURCE = 'ee77a3c3f2766f9a70dc2cd8483d9201ac86a209'
BASE_CTEST = {'design-lab', 'validation-fixtures', 'ui-evidence-publisher',
              'runtime-manifest-safety', 'architecture-runtime', 'foundation-safety',
              'render-hardening', 'logic-hardening', 'design-safety',
              'foundation-input', 'foundation-accessibility', 'compiled-app-smoke',
              'compiled-default-writer-smoke', 'compiled-design-lab-smoke'}
SPLIT_BASE_CTEST = {
    'classic-shell-chrome-ui', 'classic-wayland-feature-ui',
    'validation-fixtures', 'test-inventory-equivalence',
    'ui-evidence-publisher', 'runtime-manifest-safety',
    'architecture-runtime', 'architecture-runtime-fault',
    'foundation-runtime-contract', 'foundation-lifecycle-contract',
    'foundation-lifecycle-fault', 'core-protocol-schema', 'core-history-invariants',
    'core-rendering-contract', 'core-rendering-fault',
    'core-session-lifecycle-contract', 'core-session-lifecycle-fault',
    'design-safety', 'foundation-input', 'foundation-accessibility',
    'compiled-app-smoke', 'compiled-default-writer-smoke', 'compiled-design-lab-smoke'}
BASE_DESIGN = {'initTestCase()', 'fixtureBoundaryAndStates()', 'themesSizesAndContrast()',
               'popupKeyboardAndFocus()', 'classicReferenceStructureAndSizes()',
               'classicStandardIconStates()', 'classicToolbarSeparators()',
               'ownedWriterEvidence()', 'cleanupTestCase()'} | {
    'classicToolbarSeparatorEdges(' + name + ')' for name in (
        'empty', 'only-separators', 'hidden-only', 'single-command', 'leading-trailing',
        'consecutive', 'hidden-command-group', 'hidden-separator', 'no-invented-boundary',
        'disabled-command-preserved')}
REQUIRED = (
    'AGENTS.md', 'docs/agent/AUTONOMY.md', 'docs/agent/STATE.md',
    'docs/agent/ROADMAP.md', 'docs/agent/git-governance.md',
    'docs/agent/chrome-review.md', 'docs/ui/classic-parity.md',
    'docs/ui/classic-reference.md', 'docs/ui/classic-iteration-01.md',
    'docs/integration-review-v2.md', 'docs/validation-development.md',
    'docs/ui/command-coverage.csv',
)
VISUAL_QUALIFICATION_TOOLS = {
    'scripts/ui/capture-lo-classic.py',
    'scripts/ui/compare-classic-captures.py',
    'scripts/ui/test-compare-classic-captures.py',
}


def git(root, *args):
    return subprocess.check_output(['git', *args], cwd=root, text=True).strip()


def is_agent_workspace_path(path):
    return path == '.agents' or path.startswith('.agents/')


def markdown_documents(root):
    names = git(root, 'ls-files', '--cached', '--others', '--exclude-standard', '--', '*.md').splitlines()
    return sorted({name for name in names if not is_agent_workspace_path(name)})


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


def check_snapshot(root, state, errors, fast_forwards=None):
    rows = re.findall(r'^\| (origin/[^| ]+) \| `([a-f0-9]{40})` \|$', state, re.M)
    refs = [ref for ref, _ in rows]
    required = {'origin/main', 'origin/archive/flutter-prototype', 'origin/ui-previews'}
    missing = required - set(refs)
    if missing:
        errors.append('STATE missing retained remote refs with exact SHAs: ' + ', '.join(sorted(missing)))
    if len(refs) != len(set(refs)):
        errors.append('STATE contains duplicate audited remote refs')
    active_refs = re.findall(r'^活动开发引用：`(origin/[^`\n]+)`$', state, re.M)
    active = active_refs[0] if len(active_refs) == 1 else None
    development_refs = {
        'origin/main', 'origin/refactor/promote-qt-root',
        'origin/codex/m1-stock-lok-reproducer',
    }
    if active_refs and (active not in refs or active not in development_refs):
        errors.append('STATE active development ref must identify one audited development line')
        active = None
    for ref, recorded in rows:
        try:
            actual = git(root, 'rev-parse', '--verify', ref)
            if actual != recorded:
                # A state document cannot contain the SHA of its own commit.
                # Accept only the explicitly active development checkpoint,
                # advanced normally to history already present in this checkout.
                def ancestor(before, after):
                    return subprocess.run(['git', 'merge-base', '--is-ancestor', before, after],
                                          cwd=root, capture_output=True).returncode == 0
                if (ref == active and
                        ancestor(recorded, actual) and ancestor(actual, 'HEAD')):
                    if fast_forwards is not None:
                        fast_forwards.append({'ref': ref, 'checkpoint': recorded, 'actual': actual,
                                              'status': 'Known fast-forward contained in HEAD'})
                    continue
                errors.append(f'Stale STATE ref {ref}: recorded {recorded}, actual {actual}; refresh state after fetch')
        except subprocess.CalledProcessError:
            errors.append(f'Missing ref {ref}; fetch explicitly and re-audit')
    return len(rows)


CURRENT_STATE_BEGIN = '<!-- LM_CURRENT_STATE_BEGIN -->'
CURRENT_STATE_END = '<!-- LM_CURRENT_STATE_END -->'


def check_current_state(root, state, errors):
    """Validate one machine-readable authoritative recovery section.

    This guard checks identity and internal consistency only. It deliberately
    does not choose a Milestone or READY item for the agent.
    """
    if state.count(CURRENT_STATE_BEGIN) != 1 or state.count(CURRENT_STATE_END) != 1:
        errors.append('STATE must contain exactly one authoritative current-state section')
        return {}
    before, remainder = state.split(CURRENT_STATE_BEGIN, 1)
    current, after = remainder.split(CURRENT_STATE_END, 1)

    required = (
        'CURRENT_CHECKPOINT_SOURCE', 'REMAINDER_AUDIT_SOURCE',
        'ACTIVE_MILESTONE', 'CURRENT_PRODUCT_BATCH', 'NEXT_READY',
        'VALIDATION_STATUS', 'CI_SOURCE', 'CI_STATUS')
    values = {}
    for key in required:
        matches = re.findall(rf'^{key}:\s*`([^`\n]+)`$', current, re.M)
        if len(matches) != 1:
            errors.append(f'STATE current section must contain exactly one {key}')
        else:
            values[key] = matches[0]

    harness_fields = re.findall(r'^TEST_HARNESS_SOURCE:[ \t]*(.*)$', current, re.M)
    if harness_fields:
        match = re.fullmatch(r'`([a-f0-9]{40})`', harness_fields[0])
        if len(harness_fields) != 1 or not match:
            errors.append('STATE TEST_HARNESS_SOURCE must be one exact commit SHA')
        else:
            values['TEST_HARNESS_SOURCE'] = match.group(1)

    verified = re.findall(r'^\u6700\u65b0\u9a8c\u8bc1\u5e94\u7528 source\uff1a`([a-f0-9]{40})`$', current, re.M)
    if len(verified) != 1:
        errors.append('STATE current section must contain exactly one verified application source')
    else:
        values['VERIFIED_APPLICATION_SOURCE'] = verified[0]

    sha_keys = ('CURRENT_CHECKPOINT_SOURCE', 'REMAINDER_AUDIT_SOURCE', 'CI_SOURCE')
    for key in sha_keys:
        if key in values and not re.fullmatch(r'[a-f0-9]{40}', values[key]):
            errors.append(f'STATE {key} must be an exact commit SHA')
    if all(key in values for key in ('CURRENT_CHECKPOINT_SOURCE',
                                      'REMAINDER_AUDIT_SOURCE')):
        if values['CURRENT_CHECKPOINT_SOURCE'] != values['REMAINDER_AUDIT_SOURCE']:
            errors.append('STATE checkpoint and Remainder Audit source conflict')
    if all(key in values for key in ('CURRENT_CHECKPOINT_SOURCE',
                                      'VERIFIED_APPLICATION_SOURCE')):
        checkpoint = values['CURRENT_CHECKPOINT_SOURCE']
        verified_source = values['VERIFIED_APPLICATION_SOURCE']
        if subprocess.run(['git', 'merge-base', '--is-ancestor', verified_source,
                           checkpoint], cwd=root, capture_output=True).returncode != 0:
            errors.append('STATE verified application source is not an ancestor of the current checkpoint')
    if 'TEST_HARNESS_SOURCE' in values and 'CURRENT_CHECKPOINT_SOURCE' in values:
        if subprocess.run(['git', 'merge-base', '--is-ancestor', values['TEST_HARNESS_SOURCE'],
                           values['CURRENT_CHECKPOINT_SOURCE']], cwd=root,
                          capture_output=True).returncode != 0:
            errors.append('STATE test harness is not contained in the current checkpoint')

    for key in ('CURRENT_CHECKPOINT_SOURCE', 'CI_SOURCE'):
        value = values.get(key)
        if value and re.fullmatch(r'[a-f0-9]{40}', value):
            if subprocess.run(['git', 'merge-base', '--is-ancestor', value, 'HEAD'],
                              cwd=root, capture_output=True).returncode != 0:
                errors.append(f'STATE {key} is not contained in current HEAD')

    for key in ('ACTIVE_MILESTONE', 'CURRENT_PRODUCT_BATCH', 'NEXT_READY',
                'VALIDATION_STATUS'):
        if key in values and not values[key].strip():
            errors.append(f'STATE {key} must not be empty')
    if values.get('CI_STATUS') not in {'SUCCESS', 'FAILURE', 'PENDING', 'NOT RUN'}:
        errors.append('STATE CI_STATUS must use SUCCESS/FAILURE/PENDING/NOT RUN')

    outside = before + after
    stale_patterns = {
        'Active Milestone': r'(?:\u5f53\u524d|\u5f53\u65f6) Active Milestone',
        'next READY': r'\u4e0b\u4e00 READY|\u4e0b\u4e00\u6700\u9ad8[^\n]*READY',
        'Remainder Audit': r'^## Remainder Audit\s*$',
    }
    for label, pattern in stale_patterns.items():
        if re.search(pattern, outside, re.M):
            errors.append(f'STATE contains historical {label} language outside the authoritative section')
    return values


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


def local_evidence(root, errors, required):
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
        if data.get('sourceCommit') != ICON_SOURCE:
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


def exact_bookmark_evidence(root, index, data, source, errors, missing, required,
                            initial_error_count):
    """Verify the exact Bookmark Delete checkpoint and its validation-only head."""
    source_record = data.get('source', {})
    application_source = source_record.get('productApplicationCommit')
    validation_head = source_record.get('validationRegistrationCommit')
    current_head = source_record.get('currentValidatedHead')
    if (data.get('feature') != 'exact-bookmark-deletion' or
            data.get('featureStatus') != 'VERIFIED WITH QUALIFICATION' or
            data.get('repositoryStatus') != 'DEGRADED' or
            application_source != source or
            not re.fullmatch(r'[a-f0-9]{40}', str(validation_head or '')) or
            current_head != validation_head or
            source_record.get('validationRegistrationApplicationSourceUnchanged') is not True):
        errors.append('Bookmark checkpoint source/result/registration identity mismatch')

    runtime = data.get('runtime', {})
    if (runtime.get('version') != '25.8.3.2.0' or
            runtime.get('sourceTag') != 'libreoffice-25.8.3.2' or
            not re.fullmatch(r'[a-f0-9]{40}', str(runtime.get('sourceCommit', ''))) or
            not re.fullmatch(r'[a-f0-9]{64}', str(runtime.get('manifestSha256', ''))) or
            runtime.get('manifestRequired') is not True):
        errors.append('Bookmark checkpoint runtime identity is incomplete')

    privacy = data.get('privacy', {})
    if (privacy.get('status') != 'VERIFIED' or
            privacy.get('pathsAreRelativeToEvidenceRoot') is not True or
            any(privacy.get(key) is not False for key in (
                'containsEmail', 'containsHostname', 'containsPid', 'containsUserHome',
                'containsUserName', 'containsXdgOrDbusSessionData'))):
        errors.append('Bookmark checkpoint privacy result is incomplete')

    def resolved_record(relative):
        if not isinstance(relative, str) or not relative or Path(relative).is_absolute():
            raise ValueError('Unsafe Bookmark checkpoint evidence path')
        path = (index.parent / relative).resolve()
        if not path.is_relative_to(root):
            raise ValueError('Bookmark checkpoint evidence path escapes repository')
        return path

    checked = 0
    seen = set()
    file_hashes = data.get('fileHashes', {})
    if not isinstance(file_hashes, dict) or len(file_hashes) < 1:
        errors.append('Bookmark checkpoint lacks hashed evidence files')
    else:
        for relative, expected in file_hashes.items():
            if (not isinstance(expected, str) or
                    not re.fullmatch(r'[a-f0-9]{64}', expected)):
                errors.append('Malformed Bookmark checkpoint file hash')
                continue
            path = resolved_record(relative)
            if path in seen:
                errors.append('Duplicate Bookmark checkpoint file record')
                continue
            seen.add(path)
            if verify_file(root, path, expected, errors, missing, required) and path.suffix == '.png':
                checked += 1
                if not path.read_bytes().startswith(b'\x89PNG\r\n\x1a\n'):
                    errors.append('Bookmark checkpoint screenshot is not a PNG')

    validation = data.get('validation', {})
    first = validation.get('firstExactGate', {})
    first_failures = {item.get('classification') for item in first.get('failures', [])
                      if isinstance(item, dict)}
    if (first.get('sourceCommit') != source or first.get('status') != 'BLOCKED' or
            first.get('repositoryTestsPassed') != 21 or
            first.get('repositoryTestsTotal') != 23 or
            first_failures != {'WATCHDOG_TIMEOUT', 'KNOWN_UNRELATED_FAILURE'}):
        errors.append('Bookmark checkpoint did not preserve the first exact gate failures')

    registered = validation.get('registeredFormatting1080', {})
    totals = registered.get('formattingTotals', {})
    if (registered.get('productApplicationCommit') != source or
            registered.get('registrationCommit') != validation_head or
            registered.get('registeredTimeoutSeconds') != 1080 or
            registered.get('status') != 'VERIFIED' or
            registered.get('ctestTestsPassed') != registered.get('ctestTestsTotal') or
            registered.get('ctestTestsPassed') != 2 or
            totals.get('passed') != 123 or totals.get('failed') != 0 or
            totals.get('skipped') != 0 or totals.get('blacklisted') != 0):
        errors.append('Bookmark checkpoint formatting registration result mismatch')

    second = validation.get('secondExactGate', {})
    second_totals = second.get('formattingTotals', {})
    only_failure = second.get('onlyFailure', {})
    if (second.get('sourceCommit') != validation_head or
            second.get('productApplicationCommit') != source or
            second.get('status') != 'DEGRADED' or
            second.get('coreSmokeStatus') != 'VERIFIED' or
            second.get('repositoryTestsPassed') != 22 or
            second.get('repositoryTestsTotal') != 23 or
            second_totals.get('passed') != 123 or second_totals.get('failed') != 0 or
            second_totals.get('skipped') != 0 or second_totals.get('blacklisted') != 0 or
            only_failure.get('classification') != 'KNOWN_UNRELATED_FAILURE' or
            only_failure.get('function') != 'classicSaveAsPickerWorkflow'):
        errors.append('Bookmark checkpoint second exact gate result mismatch')

    dpr_runs = validation.get('dprEvidence', [])
    if (not isinstance(dpr_runs, list) or len(dpr_runs) != 2 or
            {run.get('dpr') for run in dpr_runs if isinstance(run, dict)} != {1, 2}):
        errors.append('Bookmark checkpoint must contain exact DPR1 and DPR2 evidence')
    else:
        for run in dpr_runs:
            totals = run.get('totals', {})
            if (run.get('sourceCommit') != source or run.get('status') != 'VERIFIED' or
                    run.get('captureCount') != 669 or
                    run.get('reportQmlWarningCount') != 0 or
                    run.get('excludedKnownUnrelatedTest') != 'classicSaveAsPickerWorkflow' or
                    totals.get('passed') != 144 or totals.get('failed') != 0 or
                    totals.get('skipped') != 0 or totals.get('blacklisted') != 0):
                errors.append(f'Bookmark checkpoint DPR{run.get("dpr")} result mismatch')
            for image in run.get('representativeImages', []):
                if (not isinstance(image, dict) or image.get('path') not in file_hashes or
                        image.get('sha256') != file_hashes.get(image.get('path'))):
                    errors.append('Bookmark checkpoint representative screenshot is not hash-bound')

    oracle = data.get('odfOracle', {})
    if (oracle.get('status') != 'VERIFIED' or
            oracle.get('result') not in file_hashes or
            len(oracle.get('phases', {})) != 5):
        errors.append('Bookmark checkpoint ODF oracle is missing or incomplete')
    known = data.get('knownUnrelatedFailure', {})
    if (known.get('id') != 'qtquick-save-as-post-ready-selection' or
            known.get('status') != 'PARKED/HUMAN' or
            known.get('test') != 'classicSaveAsPickerWorkflow'):
        errors.append('Bookmark checkpoint known unrelated failure mismatch')

    status = ('BLOCKED' if len(errors) > initial_error_count else
              ('PARTIAL' if missing else 'VERIFIED'))
    return {'status': status, 'checkedScreenshotHashes': checked, 'missing': missing,
            'visualBaselineSource': source, 'visualEvidenceReused': False,
            'visualBaselineChangedPaths': [], 'repositoryHealth': 'DEGRADED',
            'knownUnrelatedFailures': ['qtquick-save-as-post-ready-selection'],
            'validationRegistrationHead': validation_head,
            'applicationRegressionThisRun': 'NOT RUN; auditing saved results only'}


def exact_spell_online_evidence(root, index, data, source, errors, missing, required,
                                initial_error_count):
    """Verify the bounded Automatic Spell Checking feature checkpoint."""
    if (data.get('feature') != 'automatic-spell-checking' or
            data.get('featureStatus') != 'VERIFIED WITH KNOWN UNRELATED FAILURE' or
            data.get('sourceCommit') != source or
            data.get('repositoryStatus') != 'DEGRADED'):
        errors.append('Automatic Spell Checking checkpoint source/result mismatch')

    runtime = data.get('runtime', {})
    manifest = runtime.get('manifest', {})
    if (runtime.get('version') != 'LibreOffice 25.8.3.2' or
            runtime.get('sourceTag') != 'libreoffice-25.8.3.2' or
            runtime.get('sourceCommit') != 'f48bd21eb74b0791477f054da186b072e103d642' or
            runtime.get('manifestRequired') is not True or
            not isinstance(manifest, dict)):
        errors.append('Automatic Spell Checking runtime identity is incomplete')

    dictionary = data.get('dictionary', {})
    if (dictionary.get('extensionId') != 'org.openoffice.en.hunspell.dictionaries' or
            dictionary.get('sourceTag') != 'libreoffice-25-8-3' or
            dictionary.get('sha256') !=
            '39ed13f5bd7ea1701836a8f3385ef13b3f628ba6c977b2a7fc2b00ecd48992d8' or
            dictionary.get('profileOwnership') != 'helper-owned isolated profile'):
        errors.append('Automatic Spell Checking dictionary identity is incomplete')

    def record_path(record):
        if (not isinstance(record, dict) or not isinstance(record.get('path'), str) or
                not re.fullmatch(r'[a-f0-9]{64}', str(record.get('sha256', '')))):
            errors.append('Malformed Automatic Spell Checking evidence record')
            return None
        relative = Path(record['path'])
        path = (root / relative).resolve()
        if relative.is_absolute() or '..' in relative.parts or not path.is_relative_to(root):
            errors.append('Unsafe Automatic Spell Checking evidence path')
            return None
        return path if verify_file(root, path, record['sha256'], errors, missing, required) else None

    manifest_path = record_path(manifest)
    if manifest_path and hashlib.sha256(manifest_path.read_bytes()).hexdigest() != manifest['sha256']:
        errors.append('Automatic Spell Checking runtime manifest hash mismatch')

    validation = data.get('validation', {})
    expected_results = {
        'targetedCTest': {'passed': 5, 'total': 5},
        'sharedCoreSmoke': {'passed': 11, 'total': 11},
        'writerFormatting': {'passed': 154, 'total': 154},
        'designCorrections': {'passed': 5, 'total': 5},
        'architectureShortcutCorrection': {'passed': 3, 'total': 3},
        'packagedRuntimeAutodiscovery': {'passed': 1, 'total': 1},
        'runtimeTool': {'passed': 6, 'total': 6},
        'hostFcitxIsolation': {'passed': 1, 'total': 1},
    }
    for name, expected in expected_results.items():
        record = validation.get(name, {})
        if (not isinstance(record, dict) or record.get('status') != 'PASS' or
                record.get('passed') != expected['passed'] or
                record.get('total') != expected['total']):
            errors.append(f'Automatic Spell Checking {name} result mismatch')
    ctest = validation.get('registeredCTest', {})
    if (ctest.get('status') != 'QUALIFIED' or ctest.get('passed') != 32 or
            ctest.get('total') != 33 or
            ctest.get('onlyFailure') != 'classicSaveAsPickerWorkflow' or
            ctest.get('classification') != 'PARKED/HUMAN known unrelated failure'):
        errors.append('Automatic Spell Checking registered CTest qualification mismatch')

    files = data.get('evidenceFiles', [])
    if not isinstance(files, list) or len(files) < 8:
        errors.append('Automatic Spell Checking checkpoint lacks hashed evidence files')
        files = []
    checked = 0
    seen = set()
    for record in files:
        path = record_path(record)
        if not path:
            continue
        if path in seen:
            errors.append('Duplicate Automatic Spell Checking evidence record')
            continue
        seen.add(path)
        if path.suffix == '.png':
            checked += 1
            if not path.read_bytes().startswith(b'\x89PNG\r\n\x1a\n'):
                errors.append('Automatic Spell Checking screenshot is not a PNG')
    if checked != 3:
        errors.append('Automatic Spell Checking representative screenshot count mismatch')

    negative = data.get('negativeEvidence', [])
    if (not isinstance(negative, list) or
            not any(isinstance(item, dict) and item.get('status') == 'PRESERVED' and
                    item.get('reason') for item in negative)):
        errors.append('Automatic Spell Checking negative evidence is not preserved')
    known = data.get('knownUnrelatedFailure', {})
    if (known.get('id') != 'qtquick-save-as-post-ready-selection' or
            known.get('status') != 'PARKED/HUMAN' or
            known.get('test') != 'classicSaveAsPickerWorkflow'):
        errors.append('Automatic Spell Checking known unrelated failure mismatch')
    boundaries = data.get('notClaimed', [])
    if (not isinstance(boundaries, list) or len(boundaries) < 3 or
            not all(isinstance(item, str) and item for item in boundaries)):
        errors.append('Automatic Spell Checking checkpoint lacks explicit non-claims')

    status = ('BLOCKED' if len(errors) > initial_error_count else
              ('PARTIAL' if missing else 'VERIFIED'))
    return {'status': status, 'checkedScreenshotHashes': checked, 'missing': missing,
            'visualBaselineSource': source, 'visualEvidenceReused': False,
            'visualBaselineChangedPaths': [], 'repositoryHealth': 'DEGRADED',
            'knownUnrelatedFailures': ['qtquick-save-as-post-ready-selection'],
            'applicationRegressionThisRun': 'NOT RUN; auditing saved results only'}


def exact_fcitx_priority_evidence(root, index, data, source, errors, missing,
                                  required, initial_error_count):
    """Verify the bounded Fcitx safety correction and adjacent product checkpoint."""
    expected_status = 'MACHINE_ISOLATION_VERIFIED_WITH_HUMAN_FAILURE_RETAINED'
    if (data.get('sourceCommit') != source or
            data.get('status') != expected_status or
            data.get('productCommit') !=
            '711d660e562540d89c4ab3aac14a6f63a02a04d6'):
        errors.append('Fcitx priority-correction source/result mismatch')
    product = data.get('productCommit', '')
    if (not re.fullmatch(r'[a-f0-9]{40}', str(product)) or
            subprocess.run(['git', 'merge-base', '--is-ancestor', product, source],
                           cwd=root, capture_output=True).returncode != 0):
        errors.append('Index Entry product commit is not contained in verified source')

    runtime = data.get('runtime', {})
    if (runtime.get('version') != 'LibreOffice 25.8.3.2' or
            runtime.get('sourceTag') != 'libreoffice-25.8.3.2' or
            runtime.get('sourceCommit') !=
            'f48bd21eb74b0791477f054da186b072e103d642' or
            runtime.get('manifestRequired') is not True or
            not re.fullmatch(r'[a-f0-9]{64}',
                             str(runtime.get('manifestSha256', '')))):
        errors.append('Fcitx priority-correction runtime identity is incomplete')

    expected_results = {
        'configureBuild': None,
        'isolationCtest': 6,
        'launcherUnit': 6,
        'validationPlanner': 14,
        'handoffUnit': 76,
        'privacy': 229,
        'indexEntryBackend': 4,
        'indexEntryUi': 3,
    }
    results = data.get('results', {})
    for name, expected in expected_results.items():
        record = results.get(name, {})
        if record.get('status') != 'PASS':
            errors.append(f'Fcitx priority-correction {name} is not PASS')
        if expected is None:
            if record.get('binarySourceIdentity') != source:
                errors.append('Fcitx priority-correction build identity mismatch')
        elif record.get('passed') != expected or record.get('total') != expected:
            errors.append(f'Fcitx priority-correction {name} count mismatch')

    isolation = data.get('isolation', {})
    if (isolation.get('nativeFcitxActual') != 'PASS' or
            isolation.get('hostServiceIdentity') != 'UNCHANGED' or
            isolation.get('hostZeroInterferenceVerified') is not False or
            'HUMAN REPRODUCED FAILURE' not in
            str(isolation.get('humanConcurrentHostInput', ''))):
        errors.append('Fcitx priority-correction acceptance boundary is incomplete')

    checked_files = {}
    for record in data.get('files', []):
        if (not isinstance(record, dict) or
                not isinstance(record.get('path'), str) or
                not re.fullmatch(r'[a-f0-9]{64}',
                                 str(record.get('sha256', ''))) or
                not isinstance(record.get('bytes'), int)):
            errors.append('Malformed Fcitx priority-correction evidence file')
            continue
        relative = Path(record['path'])
        path = (root / relative).resolve()
        if (relative.is_absolute() or '..' in relative.parts or
                not path.is_relative_to(root)):
            errors.append('Unsafe Fcitx priority-correction evidence path')
            continue
        if verify_file(root, path, record['sha256'], errors, missing, required):
            checked_files[relative.name] = path
            if path.stat().st_size != record['bytes']:
                errors.append('Fcitx priority-correction evidence size mismatch: ' +
                              record['path'])
    required_files = {
        'build.txt', 'ctest.txt', 'gui-only-result.json', 'native-result.json',
        'native-metrics.json', 'static-targeted.txt', 'index-formatting.txt',
        'index-design.txt',
    }
    if not required_files.issubset(checked_files):
        errors.append('Fcitx priority-correction evidence inventory is incomplete')

    def saved_json(name):
        path = checked_files.get(name)
        return json.loads(path.read_text()) if path else {}

    native = saved_json('native-result.json')
    gui = saved_json('gui-only-result.json')
    metrics = saved_json('native-metrics.json')
    if (native.get('mode') != 'with-fcitx' or native.get('status') != 'PASS' or
            native.get('privateFcitxServiceObserved') is not True or
            native.get('hostServiceIdentityUnchanged') is not True or
            native.get('hostZeroInterferenceVerified') is not False or
            native.get('ownedRootRemoved') is not True or
            any(native.get('ownedProcessesAliveAfterCleanup', {}).values()) or
            native.get('broadProcessCleanupUsed') is not False):
        errors.append('Native Fcitx saved result violates the corrected boundary')
    if (gui.get('mode') != 'gui-only' or gui.get('status') != 'PASS' or
            gui.get('privateFcitxServiceObserved') is not False or
            gui.get('privateFcitxAbsentInGuiOnly') is not True or
            gui.get('parentEnvironmentUnchanged') is not True or
            any(gui.get('ownedProcessesAliveAfterCleanup', {}).values())):
        errors.append('GUI-only saved result does not prove Fcitx absence/cleanup')
    if not all(metrics.get(key) is True for key in (
            'fcitxIsolationVerified', 'fcitxRealCommitVerified',
            'fcitxOriginalStateRestored', 'fcitxTableCellsSaveReopenVerified')):
        errors.append('Native Fcitx metrics are incomplete')

    negative = data.get('negativeEvidence', [])
    if not isinstance(negative, list) or len(negative) < 3:
        errors.append('Fcitx priority-correction negative evidence is incomplete')
    else:
        for record in negative:
            relative = Path(str(record.get('path', '')))
            path = (root / relative).resolve()
            if (not str(record.get('status', '')).startswith('REJECTED') or
                    not record.get('reason') or relative.is_absolute() or
                    '..' in relative.parts or not path.is_relative_to(root) or
                    not re.fullmatch(r'[a-f0-9]{64}',
                                     str(record.get('sha256', '')))):
                errors.append('Malformed Fcitx priority-correction negative evidence')
                continue
            verify_file(root, path, record['sha256'], errors, missing, required)
    not_claimed = data.get('notClaimed', [])
    if (not isinstance(not_claimed, list) or len(not_claimed) < 4 or
            not any('zero-interference' in str(value) for value in not_claimed) or
            not any('full registered CTest' in str(value) for value in not_claimed)):
        errors.append('Fcitx priority-correction non-claims are incomplete')

    status = ('BLOCKED' if len(errors) > initial_error_count else
              ('PARTIAL' if missing else 'VERIFIED'))
    return {
        'status': status, 'checkedScreenshotHashes': 0, 'missing': missing,
        'visualBaselineSource': None, 'visualEvidenceReused': False,
        'visualBaselineChangedPaths': [], 'repositoryHealth': 'DEGRADED',
        'knownUnrelatedFailures': [
            'save-as-picker-selected-file',
            'human-concurrent-fcitx-interference-not-retested',
        ],
        'applicationRegressionThisRun':
            'Targeted isolation and Index Entry suites only; full CTest NOT RUN',
    }


def latest_evidence(root, state, source, errors, required):
    """Verify new application evidence separately from the historical icon trial."""
    initial_error_count = len(errors)
    missing = []
    checked = 0
    repository_health = 'HEALTHY'
    known_failure_ids = []
    ctest_degraded = False
    validation_head = None
    validation_maintenance_head = None
    matches = re.findall(r'^[^\n]*最新验证记录：\s*`([^`\n]+)`', state, re.M)
    if len(matches) != 1:
        if len(matches) > 1:
            errors.append('STATE has ambiguous current evidence pointers')
        if source != ICON_SOURCE:
            errors.append('New application source requires a current evidence index in STATE')
        return {'status': 'NOT RUN', 'checkedScreenshotHashes': 0, 'missing': []}

    def path_for(base, relative):
        relative = Path(relative)
        path = (base / relative).resolve()
        if relative.is_absolute() or '..' in relative.parts or not path.is_relative_to(root):
            raise ValueError('Unsafe current evidence path')
        return path

    def read_record(base, record):
        if (not isinstance(record, dict) or
                not isinstance(record.get('file'), str) or
                not re.fullmatch(r'[a-f0-9]{64}', str(record.get('sha256', '')))):
            errors.append('Malformed current evidence file record')
            return None
        path = path_for(base, record['file'])
        return path if verify_file(root, path, record['sha256'], errors, missing, required) else None

    index = path_for(root, matches[0])
    if not index.is_file():
        missing.append(str(index.relative_to(root)))
        if required:
            errors.append('Required current evidence index missing')
    else:
        data = json.loads(index.read_text())
        # Compact forensic indexes use ``schema`` plus top-level results/files;
        # the older exhaustive format uses ``schemaVersion`` and remains on
        # the unchanged legacy validation path below.
        compact_schema = (data.get('schema') == 1 and 'schemaVersion' not in data and
                          'workingPatchSha256' in data and isinstance(data.get('runtime'), dict) and
                          isinstance(data.get('results'), dict) and
                          isinstance(data.get('files'), list) and
                          isinstance(data.get('negativeEvidence'), list) and
                          isinstance(data.get('notClaimed'), list))
        schema_two = data.get('schema') == 2
        validation_head = data.get('validationRegistrationHead')
        if (validation_head is not None and
                (not isinstance(validation_head, str) or
                 not re.fullmatch(r'[a-f0-9]{40}', validation_head))):
            errors.append('Current evidence validation registration must be an exact commit SHA')
            validation_head = None
        validation_maintenance_head = data.get('validationMaintenanceHead')
        if (validation_maintenance_head is not None and
                (not isinstance(validation_maintenance_head, str) or
                 not re.fullmatch(r'[a-f0-9]{40}', validation_maintenance_head))):
            errors.append('Current evidence validation maintenance must be an exact commit SHA')
            validation_maintenance_head = None
        split_identity = schema_two and 'applicationSource' in data
        known_failures = data.get('knownUnrelatedFailures', [])
        degraded = False
        exact_bookmark_schema = (data.get('schema') == 1 and
                                 data.get('feature') == 'exact-bookmark-deletion' and
                                 isinstance(data.get('source'), dict) and
                                 isinstance(data.get('validation'), dict) and
                                 isinstance(data.get('fileHashes'), dict))
        if exact_bookmark_schema:
            return exact_bookmark_evidence(root, index, data, source, errors, missing,
                                           required, initial_error_count)
        exact_spell_online_schema = (data.get('schema') == 1 and
                                     data.get('feature') == 'automatic-spell-checking' and
                                     isinstance(data.get('validation'), dict) and
                                     isinstance(data.get('evidenceFiles'), list))
        if exact_spell_online_schema:
            return exact_spell_online_evidence(root, index, data, source, errors, missing,
                                               required, initial_error_count)
        exact_fcitx_priority_schema = (
            data.get('schema') == 1 and
            data.get('feature') ==
            'fcitx-priority-correction-and-index-entry-checkpoint' and
            isinstance(data.get('results'), dict) and
            isinstance(data.get('files'), list))
        if exact_fcitx_priority_schema:
            return exact_fcitx_priority_evidence(
                root, index, data, source, errors, missing, required,
                initial_error_count)
        if compact_schema:
            empty_patch = hashlib.sha256(b'').hexdigest()
            results = data['results']
            nonvisual_checkpoint = data.get('visualImpact') == 'NONE'
            validation_gate = data.get('validationGate', 'STRONG')
            feature_gate = validation_gate == 'FEATURE'
            if validation_gate not in ('FEATURE', 'STRONG'):
                errors.append('Current compact evidence has an unknown validation gate')
            test_harness_head = data.get('testHarnessHead')
            if (test_harness_head is not None and
                    not re.fullmatch(r'[a-f0-9]{40}', str(test_harness_head))):
                errors.append('Current compact evidence test harness is not an exact commit SHA')
                test_harness_head = None
            if (data.get('sourceCommit') != source or
                    data.get('status') != 'VERIFIED_WITH_KNOWN_QUALIFICATION' or
                    data.get('workingPatchSha256') != empty_patch or
                    not isinstance(data.get('scope'), str) or not data.get('scope')):
                errors.append('Current compact evidence source/result/patch mismatch')
            runtime = data.get('runtime', {})
            if (not isinstance(runtime.get('version'), str) or
                    not isinstance(runtime.get('sourceTag'), str) or
                    not re.fullmatch(r'[a-f0-9]{40}', str(runtime.get('sourceCommit', ''))) or
                    not re.fullmatch(r'[a-f0-9]{64}', str(runtime.get('manifestSha256', '')))):
                errors.append('Current compact evidence runtime identity is incomplete')
            build = results.get('configureBuild', {})
            if build.get('status') != 'PASS' or build.get('binarySourceIdentity') != source:
                errors.append('Current compact evidence build identity mismatch')

            for name, record in results.items():
                if (name in ('configureBuild', 'ctest', 'visualValidation') or
                        name.endswith('DesignLab')):
                    continue
                if (not isinstance(record, dict) or record.get('status') != 'PASS' or
                        not isinstance(record.get('passed'), int) or
                        record.get('passed') < 1 or record.get('passed') != record.get('total')):
                    errors.append(f'Current compact evidence {name} result is missing or failed')
            ctest = results.get('ctest', {})
            failure = ctest.get('onlyFailure', {})
            qualified_ctest = (
                ctest.get('status') == 'QUALIFIED' and
                isinstance(ctest.get('passed'), int) and
                isinstance(ctest.get('total'), int) and
                ctest.get('passed') + 1 == ctest.get('total') and
                failure.get('test') in ('design-lab', 'classic-save-as-picker-ui') and
                failure.get('case') == 'classicSaveAsPickerWorkflow' and
                'PARKED/HUMAN' in str(failure.get('classification', '')))
            if feature_gate:
                ctest_not_run = (
                    ctest.get('status') == 'NOT RUN' and
                    isinstance(ctest.get('reason'), str) and
                    bool(ctest.get('reason')))
                if not (ctest_not_run or qualified_ctest):
                    errors.append(
                        'Current compact Feature gate must preserve CTest NOT RUN '
                        'or the exact known Save As qualification')
                smoke = results.get('sharedCoreSmoke', {})
                if (smoke.get('status') != 'PASS' or
                        not isinstance(smoke.get('passed'), int) or
                        smoke.get('passed') < 1 or smoke.get('passed') != smoke.get('total')):
                    errors.append('Current compact Feature gate requires Shared Core Smoke')
            elif not qualified_ctest:
                errors.append('Current compact CTest qualification mismatch')
            if nonvisual_checkpoint:
                visual = results.get('visualValidation', {})
                if (visual.get('status') != 'NOT RUN' or
                        not isinstance(visual.get('reason'), str) or not visual.get('reason')):
                    errors.append('Current nonvisual compact evidence must preserve visual NOT RUN')
            else:
                design_results = [record for name, record in results.items()
                                  if name.endswith('DesignLab') and isinstance(record, dict)]
                scales = set()
                has_broad_coverage = False
                for record in design_results:
                    passed, total = record.get('passed'), record.get('total')
                    status = record.get('status')
                    scale = record.get('scaleFactor')
                    if scale in (1, 2):
                        scales.add(scale)
                    common_valid = (isinstance(passed, int) and isinstance(total, int) and
                                    isinstance(record.get('pngCount'), int) and
                                    record.get('pngCount') >= 1 and
                                    record.get('qmlWarnings', 0) == 0)
                    pass_valid = status == 'PASS' and common_valid and passed == total
                    qualified_valid = (status == 'QUALIFIED' and common_valid and
                                       passed + 1 == total and
                                       record.get('onlyFailure') ==
                                       'same registered Save As fingerprint')
                    if not (pass_valid or qualified_valid):
                        errors.append('Current compact Design Lab qualification mismatch')
                    if common_valid and passed >= len(BASE_DESIGN):
                        has_broad_coverage = True
                legacy_single_dpr2 = ('dpr2DesignLab' in results and
                                      len(design_results) == 1 and scales == {2})
                if feature_gate:
                    if scales != {1, 2} or not design_results:
                        errors.append('Current compact Feature gate needs exact related evidence at both DPRs')
                elif ((scales != {1, 2} and not legacy_single_dpr2) or
                      not has_broad_coverage):
                    errors.append('Current compact visual evidence needs both DPRs and one broad run')

            seen = set()
            compact_files = {}
            for record in data['files']:
                if (not isinstance(record, dict) or not isinstance(record.get('path'), str) or
                        not re.fullmatch(r'[a-f0-9]{64}', str(record.get('sha256', ''))) or
                        not isinstance(record.get('bytes'), int) or record.get('bytes') < 0):
                    errors.append('Malformed compact evidence file record')
                    continue
                path = path_for(root, record['path'])
                if path in seen:
                    errors.append('Duplicate compact evidence file record')
                    continue
                seen.add(path)
                if verify_file(root, path, record['sha256'], errors, missing, required):
                    compact_files[record['path']] = path
                    if path.stat().st_size != record['bytes']:
                        errors.append('Compact evidence file size mismatch: ' + record['path'])
                    if path.suffix == '.png':
                        checked += 1
                        if not path.read_bytes().startswith(b'\x89PNG\r\n\x1a\n'):
                            errors.append('Compact evidence screenshot is not a PNG')
            if not compact_files or (not nonvisual_checkpoint and checked == 0):
                errors.append('Current compact evidence lacks verified files/screenshots')

            negative = data.get('negativeEvidence', [])
            if not isinstance(negative, list) or not negative:
                errors.append('Current compact evidence lacks preserved negative evidence')
            else:
                for record in negative:
                    if (not isinstance(record, dict) or
                            not isinstance(record.get('path'), str) or not record.get('path') or
                            not str(record.get('status', '')).startswith('REJECTED') or
                            not isinstance(record.get('reason'), str) or not record.get('reason')):
                        errors.append('Malformed compact negative evidence record')
                        continue
                    path = path_for(root, record.get('path', ''))
                    if not path.exists():
                        missing.append(str(path.relative_to(root)))
                        if required:
                            errors.append('Required compact negative evidence missing')
            not_claimed = data.get('notClaimed', [])
            if (not isinstance(not_claimed, list) or not not_claimed or
                    not all(isinstance(item, str) and item for item in not_claimed)):
                errors.append('Current compact evidence lacks explicit non-claims')
            if nonvisual_checkpoint and not any('visual' in item.lower() for item in not_claimed):
                errors.append('Current nonvisual compact evidence must disclaim visual acceptance')
            status = ('BLOCKED' if len(errors) > initial_error_count else
                      ('PARTIAL' if missing else 'VERIFIED'))
            return {'status': status, 'checkedScreenshotHashes': checked, 'missing': missing,
                    'visualBaselineSource': None if nonvisual_checkpoint else source,
                    'visualEvidenceReused': False,
                    'visualBaselineChangedPaths': [], 'repositoryHealth': 'DEGRADED',
                    'knownUnrelatedFailures': ['save-as-picker-selected-file'],
                    'validationRegistrationHead': validation_head,
                    'validationMaintenanceHead': validation_maintenance_head,
                    'testHarnessHead': test_harness_head,
                    'applicationRegressionThisRun': 'NOT RUN; auditing saved results only'}
        if split_identity:
            strong_gate = data.get('strongGate', {})
            application_source = data.get('applicationSource')
            harness_head = data.get('testHarnessHead')
            feature_status = data.get('featureStatus', '')
            health = data.get('repositoryHealth')
            if (application_source != source or
                    not re.fullmatch(r'[a-f0-9]{40}', str(harness_head or '')) or
                    not isinstance(feature_status, str) or
                    not feature_status.startswith('VERIFIED') or
                    health not in ('HEALTHY', 'DEGRADED / KNOWN QUALIFICATIONS')):
                errors.append('Current split-identity evidence source/result/health mismatch')
            if isinstance(health, str) and health.startswith('DEGRADED'):
                repository_health = 'DEGRADED'

            ctest_record = strong_gate.get('ctest', {})
            ctest_log = read_record(root, ctest_record)
            if (ctest_record.get('failed') != 0 or
                    ctest_record.get('passed') != ctest_record.get('total') or
                    not isinstance(ctest_record.get('passed'), int)):
                errors.append('Current split-identity CTest result is missing or failed')
            elif ctest_log:
                total = re.search(r'100% tests passed(?:, 0 tests failed)? out of (\d+)',
                                  ctest_log.read_text())
                if not total or int(total[1]) != ctest_record['passed']:
                    errors.append('Current split-identity CTest log/count mismatch')

            def report(record, expected_source, dpr, allow_failure=False):
                report_path = read_record(root, record)
                if (not isinstance(record.get('passed'), int) or
                        not isinstance(record.get('failed'), int) or
                        record.get('failed') != (1 if allow_failure else 0) or
                        record.get('qmlWarnings') != 0):
                    errors.append(f'Current split-identity DPR{dpr} result mismatch')
                if report_path:
                    saved = json.loads(report_path.read_text())
                    if (saved.get('sourceCommit') != expected_source or saved.get('dpr') != dpr or
                            saved.get('captures') != record.get('captures') or
                            saved.get('qmlWarnings') != [] or
                            len(saved.get('images', [])) != record.get('captures')):
                        errors.append(f'Current split-identity DPR{dpr} report mismatch')

            dpr1 = strong_gate.get('dpr1', {})
            dpr2_broad = strong_gate.get('dpr2Broad', {})
            dpr2_fixed = strong_gate.get('dpr2AffectedAfterHarnessFix', {})
            report(dpr1, application_source, 1)
            report(dpr2_broad, application_source, 2, allow_failure=True)
            report(dpr2_fixed, harness_head, 2)
            broad_log = read_record(root, dpr2_broad.get('negativeLog', {}))
            fixed_log = read_record(root, dpr2_fixed.get('log', {}))
            if broad_log and not re.search(r'Totals:\s+\d+ passed, 1 failed, 0 skipped',
                                           broad_log.read_text()):
                errors.append('Current split-identity DPR2 negative log lost its failure')
            if fixed_log and not re.search(r'Totals:\s+3 passed, 0 failed, 0 skipped',
                                           fixed_log.read_text()):
                errors.append('Current split-identity DPR2 harness-fix log/count mismatch')
            if not isinstance(dpr2_broad.get('failed'), int) or dpr2_broad.get('failed') != 1:
                errors.append('Current split-identity DPR2 negative evidence is missing')

            for record in data.get('officialEvidence', {}).values():
                read_record(root, record)
            for record in data.get('negativeEvidence', {}).values():
                if isinstance(record, dict) and 'file' in record:
                    read_record(root, record)
            smoke = data.get('featureGate', {}).get('sharedCoreSmoke', {})
            if smoke.get('failed') != 0 or not isinstance(smoke.get('passed'), int):
                errors.append('Current split-identity shared smoke result is missing or failed')
            read_record(root, smoke)
            screenshots = data.get('screenshots', [])
            if not screenshots:
                errors.append('Current split-identity evidence lacks representative screenshots')
            for entry in screenshots:
                image = read_record(root, entry)
                if image:
                    checked += 1
                    raw = image.read_bytes()
                    if len(raw) < 24 or raw[:8] != b'\x89PNG\r\n\x1a\n':
                        errors.append('Current split-identity screenshot is not a PNG')
            status = ('BLOCKED' if len(errors) > initial_error_count else
                      ('PARTIAL' if missing else 'VERIFIED'))
            return {'status': status, 'checkedScreenshotHashes': checked, 'missing': missing,
                    'visualBaselineSource': application_source,
                    'visualEvidenceReused': harness_head != application_source,
                    'visualBaselineChangedPaths': [],
                    'repositoryHealth': repository_health,
                    'knownUnrelatedFailures': [],
                    'testHarnessHead': harness_head,
                    'applicationRegressionThisRun': 'NOT RUN; auditing saved results only'}
        elif schema_two:
            strong_gate = data.get('strongGate', {})
            ctest_record = strong_gate.get('ctest', {})
            feature_status = data.get('featureStatus', '')
            health = data.get('repositoryHealth')
            degraded = (health == 'DEGRADED / KNOWN QUALIFICATIONS' and
                        isinstance(known_failures, list) and bool(known_failures))
            if isinstance(health, str) and health.startswith('DEGRADED'):
                repository_health = 'DEGRADED'
            known_suites = {item.get('suite') for item in known_failures
                            if isinstance(item, dict)}
            runs = []
            for name, dpr in (('dpr1', 1), ('dpr2', 2)):
                record = strong_gate.get(name, {})
                runs.append({
                    'dpr': dpr,
                    'passed': record.get('passed'),
                    'failed': record.get('failed'),
                    'captures': record.get('captures'),
                    'log': record.get('log', {}),
                    'report': {'file': record.get('file'),
                               'sha256': record.get('sha256')},
                })
                failed = record.get('failed')
                known_design_failure = (degraded and name == 'dpr1' and failed == 1 and
                                        bool(known_suites & {'design-lab', 'classic-save-as-picker-ui'}))
                if ((failed != 0 and not known_design_failure) or
                        record.get('qmlWarnings') != 0):
                    errors.append(f'Current schema-2 {name} declares a failure or QML warning')
            screenshots = data.get('screenshots', [])
            evidence_base = root
            if (data.get('sourceCommit') != source or
                    not isinstance(feature_status, str) or
                    not feature_status.startswith('VERIFIED') or
                    health not in ('HEALTHY', 'DEGRADED / KNOWN QUALIFICATIONS')):
                errors.append('Current schema-2 evidence source/result/health mismatch')
            ctest_passed = ctest_record.get('passed')
            ctest_failed = ctest_record.get('failed')
            ctest_total = ctest_record.get('total')
            ctest_degraded = isinstance(ctest_failed, int) and ctest_failed > 0
            ctest_clean_valid = (isinstance(ctest_passed, int) and
                                 isinstance(ctest_failed, int) and
                                 isinstance(ctest_total, int) and ctest_failed == 0 and
                                 ctest_passed == ctest_total)
            ctest_degraded_valid = (degraded and isinstance(ctest_passed, int) and
                                    isinstance(ctest_failed, int) and
                                    isinstance(ctest_total, int) and ctest_failed > 0 and
                                    ctest_failed == len(known_failures) and
                                    ctest_passed + ctest_failed == ctest_total)
            if not (ctest_clean_valid or ctest_degraded_valid):
                errors.append('Current schema-2 CTest result is missing or failed')
            for item in known_failures:
                if (not isinstance(item, dict) or not item.get('id') or
                        not item.get('fingerprint') or not item.get('suite')):
                    errors.append('Known unrelated failure lacks id/fingerprint/suite')
                    continue
                known_failure_ids.append(item['id'])
                failure_log = read_record(root, item.get('log', {}))
                if failure_log and item['fingerprint'] not in failure_log.read_text():
                    errors.append('Known unrelated failure fingerprint is absent from its saved log')
            dpr1, dpr2 = strong_gate.get('dpr1', {}), strong_gate.get('dpr2', {})
            exclusion = dpr2.get('excludedKnownParked')
            dpr1_covered = dpr1.get('passed', -1) + dpr1.get('failed', -1)
            dpr2_covered = dpr2.get('passed', -1) + dpr2.get('failed', -1)
            if exclusion and dpr1_covered != dpr2_covered + 1:
                errors.append('Current schema-2 DPR exclusion is not covered by DPR1')
            for record in data.get('officialEvidence', {}).values():
                read_record(root, record)
            for record in data.get('targeted', {}).values():
                if (record.get('failed') != 0 or
                        not isinstance(record.get('passed'), int) or
                        record.get('passed') < 1):
                    errors.append('Current schema-2 targeted result is missing or failed')
                read_record(root, record)
        else:
            degraded = (data.get('testResult') == 'PASS_WITH_KNOWN_UNRELATED_FAILURE' and
                        data.get('repositoryHealth') == 'DEGRADED' and
                        isinstance(known_failures, list) and known_failures)
            if (data.get('schemaVersion') != 1 or data.get('sourceCommit') != source or
                    (data.get('testResult') != 'PASS' and not degraded)):
                errors.append('Current evidence schema/source/result mismatch')
            if degraded:
                repository_health = 'DEGRADED'
            ctest_degraded = bool(degraded)
            ctest_record = data.get('ctest', {})
            runs = data.get('designLabRuns', [])
            screenshots = data.get('screenshots', [])
            evidence_base = index.parent
        # A nonvisual test addition needs new behavior evidence, but does not
        # turn the earlier, unchanged rendered pixels into new-source captures.
        visual_source = data.get('visualBaselineSource', source)
        reused_visual_paths = []
        if visual_source != source:
            try:
                if (not isinstance(visual_source, str) or not re.fullmatch(r'[a-f0-9]{40}', visual_source) or
                        subprocess.run(['git', 'merge-base', '--is-ancestor', visual_source, source],
                                       cwd=root, capture_output=True).returncode != 0):
                    raise ValueError('Visual baseline must be a known ancestor of current source')
                reused_visual_paths = git(root, 'diff', '--name-only', visual_source, source).splitlines()
                # Fail closed on production, build, fixtures, resources and
                # Design Lab changes. These two test consumers do not draw UI;
                # the complete current CTest below still validates both.
                affected = set(application_paths(reused_visual_paths)) - {
                    'tests/ValidationTests.cpp', 'tests/verify_table_insertion.py'}
                if affected:
                    raise ValueError('Visual baseline reuse crosses changed application/visual paths: ' +
                                     ', '.join(sorted(affected)))
            except (OSError, ValueError, subprocess.CalledProcessError) as exc:
                errors.append(str(exc))
        log = read_record(evidence_base, ctest_record)
        if log:
            text = log.read_text()
            expected = ctest_record.get('passed', 13)  # Original schema-1 index.
            passed = re.findall(r'\d+/\d+ Test\s+#\d+:\s+(\S+)\s+\.+\s+Passed\b', text)
            if ctest_degraded:
                total = re.search(r'(\d+)% tests passed, (\d+) tests failed out of (\d+)', text)
                # CTest appends test labels after ``(Failed)`` when label
                # metadata is present.  Keep matching the exact suite name,
                # while accepting that diagnostic suffix from the original
                # unmodified log.
                failed = re.findall(r'^\s+\d+ - (\S+) \(Failed\)(?:\s+.*)?$', text, re.M)
                expected_failed = ctest_record.get('failed')
                expected_total = ctest_record.get('total')
                known_suites = {item.get('suite') for item in known_failures if isinstance(item, dict)}
                seen_suites = set(passed) | set(failed)
                if (not isinstance(expected, int) or not isinstance(expected_failed, int) or
                        not isinstance(expected_total, int) or not total or
                        int(total[2]) != expected_failed or int(total[3]) != expected_total or
                        len(passed) != expected or len(failed) != expected_failed or
                        set(failed) != known_suites or
                        not (BASE_CTEST.issubset(seen_suites) or SPLIT_BASE_CTEST.issubset(seen_suites))):
                    errors.append('Degraded CTest inventory does not match declared known failure')
                if not schema_two:
                    for item in known_failures:
                        if (not isinstance(item, dict) or not item.get('id') or
                                not item.get('fingerprint')):
                            errors.append('Known unrelated failure lacks id/fingerprint')
                            continue
                        known_failure_ids.append(item['id'])
                        failure_log = read_record(index.parent, item['log'])
                        if failure_log and item['fingerprint'] not in failure_log.read_text():
                            errors.append('Known unrelated failure fingerprint is absent from its saved log')
            else:
                total = re.search(r'100% tests passed(?:, 0 tests failed)? out of (\d+)', text)
                has_base = BASE_CTEST.issubset(passed) or SPLIT_BASE_CTEST.issubset(passed)
                min_expected = len(SPLIT_BASE_CTEST) if SPLIT_BASE_CTEST.issubset(passed) else len(BASE_CTEST)
                if (not isinstance(expected, int) or expected < min_expected or
                        not total or int(total[1]) != expected or len(passed) != expected or
                        not has_base):
                    errors.append('Current CTest total/passed suite inventory mismatch')
        if {run['dpr'] for run in runs} != {1, 2} or len(runs) != 2:
            errors.append('Current Design Lab evidence must include DPR 1 and 2')
        expected_images = set()
        reports_checked = 0
        for run in runs:
            report_path = read_record(evidence_base, run['report'])
            run_log = read_record(evidence_base, run['log'])
            expected_passed, expected_captures = run.get('passed'), run.get('captures')
            if (not isinstance(expected_passed, int) or expected_passed < len(BASE_DESIGN) or
                    not isinstance(expected_captures, int) or expected_captures < 230):
                errors.append('Current Design Lab expected coverage is missing or below baseline')
            if run_log:
                text = run_log.read_text()
                cases = re.findall(r'^PASS\s+: (?:DesignLabTests|ClassicShellChromeUiTests)::([^\n]+)', text, re.M)
                expected_failed = run.get('failed', 0)
                total = re.search(r'Totals: (\d+) passed, (\d+) failed, 0 skipped, 0 blacklisted,', text)
                if (not total or int(total[1]) != expected_passed or
                        int(total[2]) != expected_failed or len(cases) != expected_passed or
                        not BASE_DESIGN.issubset(cases)):
                    errors.append('Current Design Lab passed case inventory/count mismatch')
            if report_path:
                reports_checked += 1
                report = json.loads(report_path.read_text())
                if (report.get('sourceCommit') != visual_source or report.get('qmlWarnings') != [] or
                    report.get('dpr') != run['dpr'] or report.get('captures') != expected_captures or
                    len(report.get('images', [])) != expected_captures):
                    errors.append('Current Design Lab capture identity/count/warnings mismatch')
                expected_images.update(path_for(report_path.parent, image['file'])
                                       for image in report.get('images', []))
        if not screenshots:
            errors.append('Current evidence lacks screenshots')
        indexed_images = {path_for(evidence_base, entry['file']) for entry in screenshots}
        if reports_checked == len(runs) and (indexed_images != expected_images or
                                           len(indexed_images) != len(screenshots)):
            errors.append('Current PNG inventory does not match all report captures')
        for entry in screenshots:
            image = read_record(evidence_base, entry)
            if image:
                checked += 1
                raw = image.read_bytes()
                if (len(raw) < 24 or raw[:8] != b'\x89PNG\r\n\x1a\n' or
                    struct.unpack('>II', raw[16:24]) != (entry['width'], entry['height'])):
                    errors.append('Current evidence PNG/dimensions mismatch')
    status = 'BLOCKED' if len(errors) > initial_error_count else ('PARTIAL' if missing else 'VERIFIED')
    return {'status': status, 'checkedScreenshotHashes': checked, 'missing': missing,
            'visualBaselineSource': visual_source if index.is_file() else None,
            'visualEvidenceReused': bool(index.is_file() and visual_source != source),
            'visualBaselineChangedPaths': reused_visual_paths if index.is_file() else [],
            'repositoryHealth': repository_health,
            'knownUnrelatedFailures': known_failure_ids,
            'validationRegistrationHead': validation_head,
            'applicationRegressionThisRun': 'NOT RUN; auditing saved results only'}


def check_assets(root, errors):
    counts = {}
    for filename, expected in (('classic-icon-sources.json', 66),
                               ('classic-format-icon-sources.json', 54),
                               ('classic-changes-icon-sources.json', 32),
                               ('classic-frame-icon-sources.json', 24),
                               ('classic-table-icon-sources.json', 34),
                               ('classic-shell-icon-sources.json', 2)):
        icons = json.loads((root / 'docs/ui' / filename).read_text())['icons']
        counts[filename] = len(icons)
        if len(icons) != expected or len({(e['uno'], e['mode']) for e in icons}) != expected:
            errors.append('Icon source inventory identity/count mismatch: ' + filename)
        for entry in icons:
            path = (root / entry['asset']).resolve()
            if not path.is_relative_to(root) or not path.is_file():
                errors.append('Missing/unsafe asset: ' + entry['asset'])
            elif hashlib.sha256(path.read_bytes()).hexdigest() != entry['sha256']:
                errors.append('Asset hash differs from pinned inventory: ' + entry['asset'])
    return counts


def application_paths(paths):
    # These CSVs are human-readable coverage/provenance ledgers, not generated
    # QML or runtime resources. The two external visual qualification tools do
    # not ship in or alter the Qt application. The root .gitignore only
    # controls Git's handling of untracked files. Keep unknown files fail-closed.
    return [p for p in paths if not (
        p.endswith('.md') or p.startswith('scripts/agent/') or
        p in ('.gitignore', '.github/workflows/static-quality.yml') or
        p in ('docs/ui/command-coverage.csv',
              'docs/ui/official-command-inventory.csv') or
        p in VISUAL_QUALIFICATION_TOOLS)]


def split_identity_base(root, source, evidence, errors, declared_harness=None):
    """Check the test-only Git boundary independently of local evidence availability."""
    evidence_harness = evidence.get('testHarnessHead')
    if declared_harness and (evidence_harness or evidence.get('status') == 'VERIFIED'):
        if evidence_harness != declared_harness:
            errors.append('STATE test harness differs from the local evidence identity')
            return source
    harness = evidence_harness or declared_harness
    if not harness:
        return source
    if (subprocess.run(['git', 'merge-base', '--is-ancestor', source, harness], cwd=root,
                       capture_output=True).returncode != 0 or
            subprocess.run(['git', 'merge-base', '--is-ancestor', harness, 'HEAD'], cwd=root,
                           capture_output=True).returncode != 0):
        errors.append('Verified test harness is not between application source and current HEAD')
        return source
    changed = git(root, 'diff', '--name-only', source, harness).splitlines()
    unsafe = [path for path in application_paths(changed)
              if not path.startswith('tests/')]
    if unsafe:
        errors.append('Verified test harness contains non-test changes: ' + ', '.join(unsafe))
        return source
    return harness


def registered_timeout_changes(old, new):
    """Return changed registered CTest names, or None for any unsafe shape."""
    if old == new:
        return None

    registration = re.compile(
        r'^[ \t]*add_test\([ \t]*NAME[ \t]+'
        r'([A-Za-z0-9_.+${}-]+)[ \t]+COMMAND(?=[ \t])', re.M)
    watchdog = re.compile(
        r'^(?P<prefix>[ \t]*set_tests_properties\([ \t]*'
        r'(?P<targets>[A-Za-z0-9_.+${}-]+(?:[ \t]+[A-Za-z0-9_.+${}-]+)*)'
        r'[ \t]+PROPERTIES[ \t]+TIMEOUT[ \t]+)'
        r'(?P<value>[0-9]+)'
        r'(?P<suffix>(?:[ \t]+[^()\r\n]*)?\)[ \t]*(?:#[^\r\n]*)?)'
        r'(?P<ending>\r?\n|$)', re.M)
    launcher_watchdog = re.compile(
        r'(?P<prefix>^[ \t]*add_test\([ \t]*NAME[ \t]+'
        r'(?P<target>[A-Za-z0-9_.+${}-]+)[ \t]+COMMAND[ \t]+'
        r'\$\{(?:LM_ISOLATED_GUI_LAUNCHER|LM_OFFSCREEN_LAUNCHER|LM_GUI_ONLY_LAUNCHER|LM_FCITX_LAUNCHER)\}'
        r'[ \t\r\n]+--timeout[ \t]+)'
        r'(?P<value>[0-9]+)'
        r'(?P<suffix>[ \t\r\n]+--[^\)]*\))'
        r'(?P<ending>[ \t]*(?:#[^\r\n]*)?\r?\n|$)', re.M)

    def normalize(text):
        if re.search(r'\[(=*)\[', text):
            raise ValueError('CMake bracket argument is outside the narrow watchdog grammar')
        for line in text.splitlines():
            if len(re.findall(r'(?<!\\)"', line)) % 2:
                raise ValueError('Multiline CMake quoted argument is outside the narrow watchdog grammar')
        text = ''.join(line for line in text.splitlines(keepends=True)
                       if line.strip() and not line.lstrip().startswith('#'))
        registered = set(registration.findall(text))
        watchdogs = []

        def replace(match):
            targets = tuple(match.group('targets').split())
            if (not targets or any(target not in registered for target in targets) or
                    re.search(r'(?<!\S)TIMEOUT(?=\s|$)', match.group('suffix'))):
                raise ValueError('Unregistered CTest watchdog')
            watchdogs.append((targets, int(match.group('value'))))
            return (match.group('prefix') + '<timeout>' + match.group('suffix') +
                    match.group('ending'))

        normalized = watchdog.sub(replace, text)
        def replace_launcher(match):
            target = match.group('target')
            if (target not in registered or
                    re.search(r'(?<!\S)--timeout(?=\s|$)', match.group('suffix'))):
                raise ValueError('Unregistered or repeated isolated launcher watchdog')
            watchdogs.append(((target,), int(match.group('value'))))
            return (match.group('prefix') + '<timeout>' + match.group('suffix') +
                    match.group('ending'))

        normalized = launcher_watchdog.sub(replace_launcher, normalized)
        if not watchdogs:
            raise ValueError('No registered CTest watchdog')
        return normalized, watchdogs

    try:
        before_text, before = normalize(old)
        after_text, after = normalize(new)
    except ValueError:
        return None
    if before_text != after_text or len(before) != len(after):
        return None

    changed = []
    for (old_targets, old_timeout), (new_targets, new_timeout) in zip(before, after):
        if old_targets != new_targets or new_timeout < old_timeout:
            return None
        if new_timeout > old_timeout:
            changed.extend(new_targets)
    return tuple(dict.fromkeys(changed))


def formatting_timeout_only(old, new):
    """Recognize only non-shortening registered CTest watchdog/comment diffs."""
    return registered_timeout_changes(old, new) is not None


def validation_registration_base(root, source, evidence, errors):
    """Accept an evidence-bound timeout-only CTest registration checkpoint."""
    head = evidence.get('validationRegistrationHead')
    if not head:
        return source
    if not isinstance(head, str) or not re.fullmatch(r'[a-f0-9]{40}', head):
        errors.append('Verified validation registration is not an exact commit SHA')
        return source
    if (subprocess.run(['git', 'merge-base', '--is-ancestor', source, head], cwd=root,
                       capture_output=True).returncode != 0 or
            subprocess.run(['git', 'merge-base', '--is-ancestor', head, 'HEAD'], cwd=root,
                           capture_output=True).returncode != 0):
        errors.append('Verified validation registration is not between application source and current HEAD')
        return source
    changed = git(root, 'diff', '--name-only', source, head).splitlines()
    application_changed = application_paths(changed)
    if application_changed != ['CMakeLists.txt']:
        errors.append('Verified validation registration contains application changes other than CMakeLists.txt: ' +
                      ', '.join(application_changed))
        return source
    before = git(root, 'show', f'{source}:CMakeLists.txt')
    after = git(root, 'show', f'{head}:CMakeLists.txt')
    if not formatting_timeout_only(before, after):
        errors.append('Verified validation registration changes more than registered non-shortening CTest watchdogs/comments')
        return source
    return head


def validation_maintenance_base(root, source, evidence, errors):
    """Accept one evidence-bound commit containing only tests and watchdog increases."""
    head = evidence.get('validationMaintenanceHead')
    if not head:
        return source
    if not isinstance(head, str) or not re.fullmatch(r'[a-f0-9]{40}', head):
        errors.append('Verified validation maintenance is not an exact commit SHA')
        return source
    if (subprocess.run(['git', 'merge-base', '--is-ancestor', source, head], cwd=root,
                       capture_output=True).returncode != 0 or
            subprocess.run(['git', 'merge-base', '--is-ancestor', head, 'HEAD'], cwd=root,
                           capture_output=True).returncode != 0):
        errors.append('Verified validation maintenance is not between application source and current HEAD')
        return source
    changed = git(root, 'diff', '--name-only', source, head).splitlines()
    application_changed = application_paths(changed)
    unsafe = [path for path in application_changed
              if path != 'CMakeLists.txt' and not path.startswith('tests/')]
    if ('CMakeLists.txt' not in application_changed or
            not any(path.startswith('tests/') for path in application_changed) or unsafe):
        errors.append('Verified validation maintenance contains changes outside tests and CMake watchdogs: ' +
                      ', '.join(unsafe or application_changed))
        return source
    before = git(root, 'show', f'{source}:CMakeLists.txt')
    after = git(root, 'show', f'{head}:CMakeLists.txt')
    if not formatting_timeout_only(before, after):
        errors.append('Verified validation maintenance changes more than registered non-shortening CTest watchdogs/comments')
        return source
    return head


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--require-local-evidence', action='store_true',
                        help='Fail if this host lacks ignored historical/current evidence; clones may omit it')
    parser.add_argument('--static-only', action='store_true',
                        help='Check tracked docs/assets only; no saved runtime evidence or ref freshness claim')
    args = parser.parse_args()
    errors = []
    for path in REQUIRED:
        if not (ROOT / path).is_file():
            errors.append(f'Missing recovery entry: {path}')
    if errors:
        print(json.dumps({'status': 'BLOCKED', 'errors': errors}, indent=2))
        return 1
    state = (ROOT / 'docs/agent/STATE.md').read_text()
    current_state = check_current_state(ROOT, state, errors)
    if args.static_only:
        names = markdown_documents(ROOT)
        links = check_links(ROOT, names, errors)
        counts = check_assets(ROOT, errors)
        for relative in ('AGENTS.md', 'docs/agent/STATE.md', 'docs/ui/classic-parity.md'):
            if 'ACCEPT WITH CONDITIONS' not in (ROOT / relative).read_text():
                errors.append('Missing architecture condition boundary: ' + relative)
        print(json.dumps({'status': 'BLOCKED' if errors else 'VERIFIED',
                          'scope': 'Tracked Markdown links and pinned asset hashes only',
                          'localLinksChecked': links, 'assetHashesChecked': counts,
                          'applicationRegressionThisRun': 'NOT RUN',
                          'gitAndRuntimeEvidence': 'NOT RUN; use full recovery mode',
                          'errors': errors}, ensure_ascii=False, indent=2))
        return 1 if errors else 0
    fast_forwards = []
    refs = check_snapshot(ROOT, state, errors, fast_forwards)
    # This is the verified application source, not the current documentation commit.
    source = current_state.get('VERIFIED_APPLICATION_SOURCE')
    if not source:
        raise ValueError('STATE lacks exact verified application source SHA')
    ancestor = subprocess.run(['git', 'merge-base', '--is-ancestor', source, 'HEAD'], cwd=ROOT).returncode == 0
    if not ancestor:
        errors.append('Verified application source is not in current HEAD ancestry')
    evidence = latest_evidence(ROOT, state, source, errors, args.require_local_evidence)
    comparison_source = validation_maintenance_base(ROOT, source, evidence, errors)
    if comparison_source == source:
        comparison_source = split_identity_base(
            ROOT, source, evidence, errors, current_state.get('TEST_HARNESS_SOURCE'))
    if comparison_source == source:
        comparison_source = validation_registration_base(ROOT, source, evidence, errors)
    changes = git(ROOT, 'diff', '--name-only', comparison_source).splitlines()
    changes += [path for path in git(ROOT, 'ls-files', '--others', '--exclude-standard').splitlines()
                if not is_agent_workspace_path(path)]
    # Static CI has its own hosted validation; it does not change app/runtime sources.
    application_changes = application_paths(changes)
    if application_changes:
        errors.append('Application differs from last verified source; update evidence/state: ' + ', '.join(application_changes))
    names = markdown_documents(ROOT)
    links = check_links(ROOT, names, errors)
    asset_counts = check_assets(ROOT, errors)
    for relative in ('AGENTS.md', 'docs/agent/STATE.md', 'docs/ui/classic-parity.md'):
        if 'ACCEPT WITH CONDITIONS' not in (ROOT / relative).read_text():
            errors.append('Missing architecture condition boundary: ' + relative)
    historical_evidence = local_evidence(ROOT, errors, args.require_local_evidence)
    current_evidence = evidence
    result = {
        'status': 'BLOCKED' if errors else ('PARTIAL' if 'PARTIAL' in
                  (historical_evidence['status'], current_evidence['status']) else historical_evidence['status']),
        'currentBranch': git(ROOT, 'branch', '--show-current'),
        'currentHead': git(ROOT, 'rev-parse', 'HEAD'),
        'workingTree': git(ROOT, 'status', '--porcelain=v1'),
        'worktrees': git(ROOT, 'worktree', 'list', '--porcelain'),
        'snapshotRefsChecked': refs, 'verifiedApplicationSource': source,
        'snapshotFastForwards': fast_forwards,
        'applicationSourceUnchanged': not application_changes,
        'documentsChecked': len(set(names)), 'localLinksChecked': links,
        'assetHashesChecked': asset_counts, 'historicalEvidence': historical_evidence,
        'currentEvidence': current_evidence,
        'repositoryHealth': current_evidence.get('repositoryHealth', 'UNKNOWN'),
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
