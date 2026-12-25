#!/usr/bin/env python3
"""Deterministic recovery evidence fault injection; no app, network or private evidence."""
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

spec = importlib.util.spec_from_file_location('handoff', Path(__file__).with_name('check-handoff.py'))
audit = importlib.util.module_from_spec(spec)
spec.loader.exec_module(audit)


class EvidenceTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.source = 'a' * 40
        self.data = {'schemaVersion': 1, 'sourceCommit': self.source, 'testResult': 'PASS',
                     'designLabRuns': [], 'screenshots': []}
        # Header fixtures test evidence identity/geometry parsing, not image quality.
        png = b'\x89PNG\r\n\x1a\n' + b'\x00' * 8 + struct.pack('>II', 1, 1)
        ctest_total = len(audit.BASE_CTEST)
        self.data['ctest'] = dict(self.record('ctest.txt', '\n'.join(
            f'{i}/{ctest_total} Test #{i}: {name} .... Passed 1 sec'
            for i, name in enumerate(sorted(audit.BASE_CTEST), 1)) +
            f'\n100% tests passed out of {ctest_total}\n'), passed=ctest_total,
            failed=0, total=ctest_total)
        for dpr in (1, 2):
            prefix = f'dpr-{dpr}/'
            (self.root / prefix).mkdir()
            images = []
            for i in range(231):
                name = f'image-{i}.png'
                images.append({'file': name})
                record = self.record(prefix + name, png)
                self.data['screenshots'].append(dict(record, width=1, height=1))
            log = '\n'.join('PASS : DesignLabTests::' + case for case in
                            sorted(audit.BASE_DESIGN) + ['classicKeyboardAndAccessibility()'])
            log += '\nTotals: 20 passed, 0 failed, 0 skipped, 0 blacklisted, 100ms\n'
            self.data['designLabRuns'].append({'dpr': dpr, 'passed': 20, 'captures': 231,
                'log': self.record(prefix + 'tests.txt', log),
                'report': self.record(prefix + 'report.json', json.dumps({
                    'sourceCommit': self.source, 'dpr': dpr, 'captures': 231,
                    'images': images, 'qmlWarnings': []}))})

    def tearDown(self):
        self.temp.cleanup()

    def record(self, name, value):
        value = value.encode() if isinstance(value, str) else value
        (self.root / name).write_bytes(value)
        return {'file': name, 'sha256': hashlib.sha256(value).hexdigest()}

    def check(self, data=None, expected='BLOCKED', required=True):
        (self.root / 'index.json').write_text(json.dumps(data or self.data))
        errors = []
        result = audit.latest_evidence(self.root, '最新验证记录：`index.json`',
                                       self.source, errors, required)
        self.assertEqual(result['status'], expected, errors)
        return result

    def test_growing_suite_and_capture_inventory(self):
        self.assertEqual(self.check(expected='VERIFIED')['checkedScreenshotHashes'], 462)

    def schema_two(self):
        legacy = copy.deepcopy(self.data)
        runs = {run['dpr']: run for run in legacy.pop('designLabRuns')}
        ctest = legacy.pop('ctest')
        return {
            'schema': 2,
            'sourceCommit': self.source,
            'featureStatus': 'VERIFIED bounded feature',
            'repositoryHealth': 'DEGRADED / KNOWN QUALIFICATIONS',
            'targeted': {},
            'officialEvidence': {},
            'strongGate': {
                'ctest': dict(ctest, passed=len(audit.BASE_CTEST), failed=0,
                              total=len(audit.BASE_CTEST)),
                'dpr1': dict(runs[1]['report'], passed=runs[1]['passed'],
                             failed=0, captures=runs[1]['captures'],
                             qmlWarnings=0, log=runs[1]['log']),
                'dpr2': dict(runs[2]['report'], passed=runs[2]['passed'],
                             failed=0, captures=runs[2]['captures'],
                             qmlWarnings=0, log=runs[2]['log']),
            },
            'screenshots': legacy['screenshots'],
        }

    def test_strong_gate_schema_two_without_legacy_ctest_key(self):
        data = self.schema_two()
        data['validationRegistrationHead'] = 'b' * 40
        result = self.check(data, expected='VERIFIED')
        self.assertEqual(result['checkedScreenshotHashes'], 462)
        self.assertEqual(result['validationRegistrationHead'], 'b' * 40)

    def test_strong_gate_schema_two_rejects_moving_or_malformed_validation_head(self):
        for value in ('HEAD', '09aa8cb', ['b' * 40], 42):
            with self.subTest(value=value):
                data = self.schema_two()
                data['validationRegistrationHead'] = value
                self.check(data)

    def test_strong_gate_schema_two_rejects_failed_ctest(self):
        data = self.schema_two()
        data['strongGate']['ctest']['failed'] = 1
        self.check(data)

    def test_strong_gate_schema_two_rejects_missing_ctest(self):
        data = self.schema_two()
        del data['strongGate']['ctest']
        self.check(data)

    def test_strong_gate_schema_two_rejects_uncovered_dpr_exclusion(self):
        data = self.schema_two()
        data['strongGate']['dpr2']['excludedKnownParked'] = 'known picker'
        self.check(data)

    def test_strong_gate_schema_two_rejects_declared_qml_warning(self):
        data = self.schema_two()
        data['strongGate']['dpr2']['qmlWarnings'] = 1
        self.check(data)

    def compact_schema(self):
        def compact_record(name, value):
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            value = value.encode() if isinstance(value, str) else value
            path.write_bytes(value)
            return {'path': name, 'sha256': hashlib.sha256(value).hexdigest(),
                    'bytes': len(value)}

        png = b'\x89PNG\r\n\x1a\n' + b'compact recovery fixture'
        files = [
            compact_record('compact/ctest.txt', 'qualified CTest evidence'),
            compact_record('compact/formatting.txt', 'all formatting tests passed'),
            compact_record('compact/targeted.txt', 'all targeted tests passed'),
            compact_record('compact/core-smoke.json', '{"status":"VERIFIED"}'),
            compact_record('compact/dpr2.txt', 'qualified DPR2 evidence'),
            compact_record('compact/report.json', '{"captures":1}'),
            compact_record('compact/artifact.odt', b'controlled ODT fixture'),
            compact_record('compact/representative.png', png),
        ]
        for name in ('compact/rejected-gate', 'compact/rejected-runner'):
            (self.root / name).mkdir(parents=True)
        return {
            'schema': 1,
            'status': 'VERIFIED_WITH_KNOWN_QUALIFICATION',
            'scope': 'bounded feature; broader product remains PARTIAL',
            'sourceCommit': self.source,
            'workingPatchSha256': hashlib.sha256(b'').hexdigest(),
            'runtime': {
                'version': '25.8.3.2.0',
                'sourceTag': 'libreoffice-25.8.3.2',
                'sourceCommit': 'b' * 40,
                'manifestSha256': 'c' * 64,
            },
            'results': {
                'configureBuild': {'status': 'PASS', 'binarySourceIdentity': self.source},
                'ctest': {
                    'status': 'QUALIFIED', 'passed': 22, 'total': 23,
                    'onlyFailure': {
                        'test': 'design-lab', 'case': 'classicSaveAsPickerWorkflow',
                        'classification': 'PARKED/HUMAN known unrelated failure',
                    },
                },
                'writerFormatting': {'status': 'PASS', 'passed': 118, 'total': 118},
                'sectionTargetedEvidence': {'status': 'PASS', 'passed': 8, 'total': 8},
                'sharedCoreSmoke': {'status': 'PASS', 'passed': 11, 'total': 11},
                'dpr2DesignLab': {
                    'status': 'QUALIFIED', 'passed': 140, 'total': 141,
                    'pngCount': 658, 'scaleFactor': 2,
                    'onlyFailure': 'same registered Save As fingerprint',
                },
            },
            'negativeEvidence': [
                {'path': 'compact/rejected-gate', 'status': 'REJECTED',
                 'reason': 'invalid test registration'},
                {'path': 'compact/rejected-runner', 'status': 'REJECTED_RUNNER_CONFIGURATION',
                 'reason': 'invalid runner configuration'},
            ],
            'notClaimed': ['full product acceptance'],
            'files': files,
        }

    def test_compact_checkpoint_preserves_qualification_and_negative_evidence(self):
        result = self.check(self.compact_schema(), expected='VERIFIED')
        self.assertEqual(result['repositoryHealth'], 'DEGRADED')
        self.assertEqual(result['checkedScreenshotHashes'], 1)

    def test_compact_checkpoint_preserves_validation_registration_head(self):
        data = self.compact_schema()
        data['validationRegistrationHead'] = 'b' * 40
        result = self.check(data, expected='VERIFIED')
        self.assertEqual(result['validationRegistrationHead'], 'b' * 40)

    def test_compact_checkpoint_preserves_validation_maintenance_head(self):
        data = self.compact_schema()
        data['validationMaintenanceHead'] = 'd' * 40
        result = self.check(data, expected='VERIFIED')
        self.assertEqual(result['validationMaintenanceHead'], 'd' * 40)

    def test_compact_checkpoint_preserves_test_harness_head(self):
        data = self.compact_schema()
        data['testHarnessHead'] = 'd' * 40
        result = self.check(data, expected='VERIFIED')
        self.assertEqual(result['testHarnessHead'], 'd' * 40)

    def test_compact_checkpoint_rejects_malformed_test_harness_head(self):
        baseline = self.compact_schema()
        for value in ('HEAD', '97cc6e9', ['d' * 40], 42):
            with self.subTest(value=value):
                data = copy.deepcopy(baseline)
                data['testHarnessHead'] = value
                self.check(data)

    def test_compact_checkpoint_rejects_malformed_validation_maintenance_head(self):
        baseline = self.compact_schema()
        for value in ('HEAD', '9dcc004', ['d' * 40], 42):
            with self.subTest(value=value):
                data = copy.deepcopy(baseline)
                data['validationMaintenanceHead'] = value
                self.check(data)

    def test_compact_checkpoint_accepts_broad_dpr1_and_targeted_dpr2(self):
        data = self.compact_schema()
        broad = data['results'].pop('dpr2DesignLab')
        broad.update(status='PASS', passed=19, total=19, scaleFactor=1,
                     qmlWarnings=0)
        broad.pop('onlyFailure')
        data['results']['qualifiedDpr1DesignLab'] = broad
        data['results']['targetedDpr2DesignLab'] = {
            'status': 'PASS', 'passed': 5, 'total': 5, 'scaleFactor': 2,
            'pngCount': 1, 'qmlWarnings': 0,
        }
        result = self.check(data, expected='VERIFIED')
        self.assertEqual(result['repositoryHealth'], 'DEGRADED')
        self.assertEqual(result['knownUnrelatedFailures'], ['save-as-picker-selected-file'])

    def feature_compact_schema(self):
        data = self.compact_schema()
        data['validationGate'] = 'FEATURE'
        data['results']['ctest'] = {
            'status': 'NOT RUN',
            'reason': 'Feature budget used exact related suites and Shared Core Smoke',
        }
        data['results'].pop('dpr2DesignLab')
        data['results']['relatedDpr1DesignLab'] = {
            'status': 'PASS', 'passed': 9, 'total': 9, 'scaleFactor': 1,
            'pngCount': 1, 'qmlWarnings': 0,
        }
        data['results']['relatedDpr2DesignLab'] = {
            'status': 'PASS', 'passed': 9, 'total': 9, 'scaleFactor': 2,
            'pngCount': 1, 'qmlWarnings': 0,
        }
        return data

    def test_compact_feature_checkpoint_preserves_bounded_validation_budget(self):
        result = self.check(self.feature_compact_schema(), expected='VERIFIED')
        self.assertEqual(result['checkedScreenshotHashes'], 1)

    def test_compact_feature_checkpoint_accepts_exact_known_ctest_qualification(self):
        data = self.feature_compact_schema()
        data['results']['ctest'] = {
            'status': 'QUALIFIED', 'passed': 22, 'total': 23,
            'onlyFailure': {
                'test': 'design-lab',
                'case': 'classicSaveAsPickerWorkflow',
                'classification': 'PARKED/HUMAN known unrelated failure',
            },
        }
        result = self.check(data, expected='VERIFIED')
        self.assertEqual(result['knownUnrelatedFailures'],
                         ['save-as-picker-selected-file'])

    def test_compact_feature_checkpoint_rejects_missing_ctest_not_run_reason(self):
        data = self.feature_compact_schema()
        data['results']['ctest']['reason'] = ''
        self.check(data)

    def test_compact_feature_checkpoint_requires_both_dprs(self):
        data = self.feature_compact_schema()
        del data['results']['relatedDpr2DesignLab']
        self.check(data)

    def test_compact_feature_checkpoint_requires_shared_core_smoke(self):
        data = self.feature_compact_schema()
        del data['results']['sharedCoreSmoke']
        self.check(data)

    def test_compact_checkpoint_rejects_changed_file(self):
        data = self.compact_schema()
        (self.root / data['files'][0]['path']).write_text('changed after indexing')
        self.check(data)

    def test_compact_checkpoint_rejects_stale_source(self):
        data = self.compact_schema()
        data['sourceCommit'] = 'd' * 40
        self.check(data)

    def test_compact_checkpoint_rejects_lost_qualification(self):
        data = self.compact_schema()
        data['results']['ctest']['onlyFailure']['classification'] = 'unclassified'
        self.check(data)

    def test_compact_checkpoint_rejects_empty_negative_path(self):
        data = self.compact_schema()
        data['negativeEvidence'][0]['path'] = ''
        self.check(data)

    def test_nonvisual_compact_checkpoint_preserves_not_run_boundary(self):
        data = self.compact_schema()
        data['visualImpact'] = 'NONE'
        data['results'].pop('dpr2DesignLab')
        data['results']['visualValidation'] = {
            'status': 'NOT RUN',
            'reason': 'No QML, layout, skin or resource change',
        }
        data['notClaimed'].append('visual acceptance')
        data['files'] = [record for record in data['files']
                         if not record['path'].endswith('.png')]
        result = self.check(data, expected='VERIFIED')
        self.assertEqual(result['checkedScreenshotHashes'], 0)
        self.assertIsNone(result['visualBaselineSource'])

    def test_nonvisual_compact_checkpoint_rejects_missing_not_run_reason(self):
        data = self.compact_schema()
        data['visualImpact'] = 'NONE'
        data['results'].pop('dpr2DesignLab')
        data['results']['visualValidation'] = {'status': 'NOT RUN', 'reason': ''}
        data['notClaimed'].append('visual acceptance')
        self.check(data)

    def test_nonvisual_compact_checkpoint_rejects_visual_acceptance_claim(self):
        data = self.compact_schema()
        data['visualImpact'] = 'NONE'
        data['results'].pop('dpr2DesignLab')
        data['results']['visualValidation'] = {
            'status': 'NOT RUN', 'reason': 'No visual source changed'}
        self.check(data)

    def test_schema_number_alone_does_not_select_compact_format(self):
        data = copy.deepcopy(self.data)
        data['schema'] = 1
        self.check(data, expected='VERIFIED')

    def test_current_evidence_pointer_must_be_unique(self):
        errors = []
        result = audit.latest_evidence(
            self.root,
            '最新验证记录：`index.json`\n最新验证记录：`other.json`',
            self.source, errors, True)
        self.assertEqual(result['status'], 'NOT RUN')
        self.assertIn('STATE has ambiguous current evidence pointers', errors)

    def bookmark_checkpoint_schema(self):
        png = b'\x89PNG\r\n\x1a\n' + b'bookmark checkpoint screenshot'
        screenshot = self.record('bookmark.png', png)
        oracle = self.record('bookmark-oracle.json', '{"status":"VERIFIED"}')
        validation = 'b' * 40
        return {
            'schema': 1,
            'feature': 'exact-bookmark-deletion',
            'featureStatus': 'VERIFIED WITH QUALIFICATION',
            'repositoryStatus': 'DEGRADED',
            'source': {
                'productApplicationCommit': self.source,
                'validationRegistrationCommit': validation,
                'currentValidatedHead': validation,
                'validationRegistrationApplicationSourceUnchanged': True,
            },
            'runtime': {
                'version': '25.8.3.2.0',
                'sourceTag': 'libreoffice-25.8.3.2',
                'sourceCommit': 'c' * 40,
                'manifestSha256': 'd' * 64,
                'manifestRequired': True,
            },
            'privacy': {
                'status': 'VERIFIED',
                'pathsAreRelativeToEvidenceRoot': True,
                'containsEmail': False,
                'containsHostname': False,
                'containsPid': False,
                'containsUserHome': False,
                'containsUserName': False,
                'containsXdgOrDbusSessionData': False,
            },
            'knownUnrelatedFailure': {
                'id': 'qtquick-save-as-post-ready-selection',
                'status': 'PARKED/HUMAN',
                'test': 'classicSaveAsPickerWorkflow',
            },
            'validation': {
                'firstExactGate': {
                    'sourceCommit': self.source,
                    'status': 'BLOCKED',
                    'repositoryTestsPassed': 21,
                    'repositoryTestsTotal': 23,
                    'failures': [
                        {'classification': 'WATCHDOG_TIMEOUT'},
                        {'classification': 'KNOWN_UNRELATED_FAILURE'},
                    ],
                },
                'registeredFormatting1080': {
                    'productApplicationCommit': self.source,
                    'registrationCommit': validation,
                    'registeredTimeoutSeconds': 1080,
                    'status': 'VERIFIED',
                    'ctestTestsPassed': 2,
                    'ctestTestsTotal': 2,
                    'formattingTotals': {
                        'passed': 123, 'failed': 0, 'skipped': 0, 'blacklisted': 0,
                    },
                },
                'secondExactGate': {
                    'sourceCommit': validation,
                    'productApplicationCommit': self.source,
                    'status': 'DEGRADED',
                    'coreSmokeStatus': 'VERIFIED',
                    'repositoryTestsPassed': 22,
                    'repositoryTestsTotal': 23,
                    'formattingTotals': {
                        'passed': 123, 'failed': 0, 'skipped': 0, 'blacklisted': 0,
                    },
                    'onlyFailure': {
                        'classification': 'KNOWN_UNRELATED_FAILURE',
                        'function': 'classicSaveAsPickerWorkflow',
                    },
                },
                'dprEvidence': [
                    {
                        'dpr': dpr,
                        'sourceCommit': self.source,
                        'status': 'VERIFIED',
                        'captureCount': 669,
                        'reportQmlWarningCount': 0,
                        'excludedKnownUnrelatedTest': 'classicSaveAsPickerWorkflow',
                        'totals': {
                            'passed': 144, 'failed': 0, 'skipped': 0, 'blacklisted': 0,
                        },
                        'representativeImages': [
                            {'path': screenshot['file'], 'sha256': screenshot['sha256']},
                        ],
                    } for dpr in (1, 2)
                ],
            },
            'odfOracle': {
                'status': 'VERIFIED',
                'result': oracle['file'],
                'phases': {name: {} for name in
                           ('baseline', 'deleted', 'undo', 'redo', 'reopened')},
            },
            'fileHashes': {
                screenshot['file']: screenshot['sha256'],
                oracle['file']: oracle['sha256'],
            },
        }

    def test_bookmark_checkpoint_accepts_embedded_pointer_and_split_identity(self):
        data = self.bookmark_checkpoint_schema()
        (self.root / 'index.json').write_text(json.dumps(data))
        errors = []
        result = audit.latest_evidence(
            self.root, '证据目录：`controlled/`。最新验证记录：\n`index.json`',
            self.source, errors, True)
        self.assertEqual(result['status'], 'VERIFIED', errors)
        self.assertEqual(result['validationRegistrationHead'], 'b' * 40)
        self.assertEqual(result['checkedScreenshotHashes'], 1)

    def test_bookmark_checkpoint_rejects_unhashed_representative_screenshot(self):
        data = self.bookmark_checkpoint_schema()
        data['validation']['dprEvidence'][0]['representativeImages'][0]['sha256'] = '0' * 64
        self.check(data)

    def spell_online_checkpoint_schema(self):
        manifest = self.record('runtime-manifest.json', '{"runtime":"owned"}')
        files = []
        for name, value in (
                ('spell-targeted.log', '5/5 PASS'),
                ('spell-formatting.log', '154/154 PASS'),
                ('spell-core.log', '11/11 PASS'),
                ('spell-design.log', '5/5 PASS'),
                ('spell-architecture.log', '3/3 PASS')):
            record = self.record(name, value)
            files.append({'path': record['file'], 'sha256': record['sha256']})
        png = b'\x89PNG\r\n\x1a\n' + b'spell checkpoint screenshot'
        for index in range(3):
            record = self.record(f'spell-{index}.png', png + bytes([index]))
            files.append({'path': record['file'], 'sha256': record['sha256']})
        return {
            'schema': 1,
            'feature': 'automatic-spell-checking',
            'featureStatus': 'VERIFIED WITH KNOWN UNRELATED FAILURE',
            'repositoryStatus': 'DEGRADED',
            'sourceCommit': self.source,
            'runtime': {
                'version': 'LibreOffice 25.8.3.2',
                'sourceTag': 'libreoffice-25.8.3.2',
                'sourceCommit': 'f48bd21eb74b0791477f054da186b072e103d642',
                'manifestRequired': True,
                'manifest': {'path': manifest['file'], 'sha256': manifest['sha256']},
            },
            'dictionary': {
                'extensionId': 'org.openoffice.en.hunspell.dictionaries',
                'sourceTag': 'libreoffice-25-8-3',
                'sha256': '39ed13f5bd7ea1701836a8f3385ef13b3f628ba6c977b2a7fc2b00ecd48992d8',
                'profileOwnership': 'helper-owned isolated profile',
            },
            'validation': {
                'targetedCTest': {'status': 'PASS', 'passed': 5, 'total': 5},
                'sharedCoreSmoke': {'status': 'PASS', 'passed': 11, 'total': 11},
                'writerFormatting': {'status': 'PASS', 'passed': 154, 'total': 154},
                'designCorrections': {'status': 'PASS', 'passed': 5, 'total': 5},
                'architectureShortcutCorrection': {'status': 'PASS', 'passed': 3, 'total': 3},
                'packagedRuntimeAutodiscovery': {'status': 'PASS', 'passed': 1, 'total': 1},
                'runtimeTool': {'status': 'PASS', 'passed': 6, 'total': 6},
                'hostFcitxIsolation': {'status': 'PASS', 'passed': 1, 'total': 1},
                'registeredCTest': {
                    'status': 'QUALIFIED', 'passed': 32, 'total': 33,
                    'onlyFailure': 'classicSaveAsPickerWorkflow',
                    'classification': 'PARKED/HUMAN known unrelated failure',
                },
            },
            'evidenceFiles': files,
            'negativeEvidence': [
                {'status': 'PRESERVED', 'reason': 'shell unopkg mutated runtime user state'},
            ],
            'knownUnrelatedFailure': {
                'id': 'qtquick-save-as-post-ready-selection',
                'status': 'PARKED/HUMAN',
                'test': 'classicSaveAsPickerWorkflow',
            },
            'notClaimed': ['complete spelling dialog', 'all dictionaries', 'complete Writer'],
        }

    def test_spell_online_checkpoint_preserves_exact_qualification(self):
        data = self.spell_online_checkpoint_schema()
        result = self.check(data, expected='VERIFIED')
        self.assertEqual(result['checkedScreenshotHashes'], 3)
        self.assertEqual(result['knownUnrelatedFailures'],
                         ['qtquick-save-as-post-ready-selection'])

    def test_spell_online_checkpoint_rejects_changed_dictionary_identity(self):
        data = self.spell_online_checkpoint_schema()
        data['dictionary']['sha256'] = '0' * 64
        self.check(data)

    def test_spell_online_checkpoint_rejects_lost_ctest_qualification(self):
        data = self.spell_online_checkpoint_schema()
        data['validation']['registeredCTest']['onlyFailure'] = ''
        self.check(data)

    def test_strong_gate_schema_two_accepts_exact_known_failures(self):
        data = self.schema_two()
        names = sorted(audit.BASE_CTEST)
        passed = [name for name in names if name != 'design-lab']
        total = len(names)
        percent = round(100 * len(passed) / total)
        ctest = '\n'.join(
            f'{i}/{total} Test #{i}: {name} .... Passed 1 sec'
            for i, name in enumerate(passed, 1))
        ctest += (f'\n{percent}% tests passed, 1 tests failed out of {total}\n\n'
                  'The following tests FAILED:\n'
                  '\t  1 - design-lab (Failed) CAN_PARALLEL offscreen-private\n')
        data['strongGate']['ctest'] = dict(
            self.record('schema-two-degraded-ctest.txt', ctest),
            passed=len(passed), failed=1, total=total)
        dpr1 = data['strongGate']['dpr1']
        log = '\n'.join('PASS : DesignLabTests::' + case for case in
                        sorted(audit.BASE_DESIGN) + ['classicKeyboardAndAccessibility()'])
        log += '\nTotals: 20 passed, 1 failed, 0 skipped, 0 blacklisted, 100ms\n'
        dpr1['log'] = self.record('schema-two-degraded-dpr1.txt', log)
        dpr1['failed'] = 1
        data['strongGate']['dpr2']['excludedKnownParked'] = 'known picker'
        data['knownUnrelatedFailures'] = [{
            'id': 'save-as-picker-selected-file',
            'suite': 'design-lab',
            'fingerprint': 'selectedFile mismatch',
            'log': self.record('schema-two-save-as-failure.txt', 'selectedFile mismatch'),
        }]
        result = self.check(data, expected='VERIFIED')
        self.assertEqual(result['repositoryHealth'], 'DEGRADED')
        self.assertEqual(result['knownUnrelatedFailures'], ['save-as-picker-selected-file'])

    def test_strong_gate_schema_two_accepts_green_ctest_with_visual_known_failure(self):
        data = self.schema_two()
        dpr1 = data['strongGate']['dpr1']
        log = '\n'.join('PASS : DesignLabTests::' + case for case in
                        sorted(audit.BASE_DESIGN))
        log += (f'\nTotals: {len(audit.BASE_DESIGN)} passed, 1 failed, '
                '0 skipped, 0 blacklisted, 100ms\n')
        dpr1['log'] = self.record('schema-two-visual-failure-dpr1.txt', log)
        dpr1['passed'] = len(audit.BASE_DESIGN)
        dpr1['failed'] = 1
        data['knownUnrelatedFailures'] = [{
            'id': 'save-as-picker-selected-file',
            'suite': 'design-lab',
            'fingerprint': 'selectedFile mismatch',
            'log': self.record('schema-two-visual-failure.txt', 'selectedFile mismatch'),
        }]
        result = self.check(data, expected='VERIFIED')
        self.assertEqual(result['repositoryHealth'], 'DEGRADED')
        self.assertEqual(result['knownUnrelatedFailures'], ['save-as-picker-selected-file'])

    def test_strong_gate_schema_two_rejects_visual_failure_with_wrong_fingerprint(self):
        data = self.schema_two()
        dpr1 = data['strongGate']['dpr1']
        log = '\n'.join('PASS : DesignLabTests::' + case for case in
                        sorted(audit.BASE_DESIGN))
        log += (f'\nTotals: {len(audit.BASE_DESIGN)} passed, 1 failed, '
                '0 skipped, 0 blacklisted, 100ms\n')
        dpr1['log'] = self.record('schema-two-wrong-fingerprint-dpr1.txt', log)
        dpr1['passed'] = len(audit.BASE_DESIGN)
        dpr1['failed'] = 1
        data['knownUnrelatedFailures'] = [{
            'id': 'save-as-picker-selected-file',
            'suite': 'design-lab',
            'fingerprint': 'missing selectedFile fingerprint',
            'log': self.record('schema-two-wrong-fingerprint.txt', 'different failure'),
        }]
        self.check(data)

    def test_strong_gate_schema_two_rejects_green_ctest_total_mismatch(self):
        data = self.schema_two()
        data['strongGate']['ctest']['total'] = 99
        self.check(data)

    def test_strong_gate_schema_two_rejects_unmatched_dpr_failure(self):
        data = self.schema_two()
        data['strongGate']['dpr1']['failed'] = 1
        data['knownUnrelatedFailures'] = [{
            'id': 'clipboard-roundtrip',
            'suite': 'architecture-runtime',
            'fingerprint': 'clipboard mismatch',
            'log': self.record('schema-two-clipboard-failure.txt', 'clipboard mismatch'),
        }]
        self.check(data)

    def test_split_base_ctest_clean_degraded_and_fail_closed(self):
        # Clean split CTest baseline + ClassicShellChromeUiTests logs must PASS.
        split_names = sorted(audit.SPLIT_BASE_CTEST)
        total = len(split_names)
        data = copy.deepcopy(self.data)
        data['ctest'] = dict(self.record('split-ctest.txt', '\n'.join(
            f'{i}/{total} Test #{i}: {name} .... Passed 1 sec'
            for i, name in enumerate(split_names, 1)) +
            f'\n100% tests passed out of {total}\n'),
            passed=total, failed=0, total=total)
        for run in data['designLabRuns']:
            dpr = run['dpr']
            log = '\n'.join('PASS : ClassicShellChromeUiTests::' + case
                            for case in sorted(audit.BASE_DESIGN))
            log += f'\nTotals: {len(audit.BASE_DESIGN)} passed, 0 failed, 0 skipped, 0 blacklisted, 100ms\n'
            run['passed'] = len(audit.BASE_DESIGN)
            run['log'] = self.record(f'dpr-{dpr}/split-tests.txt', log)
        self.assertEqual(self.check(data, expected='VERIFIED')['checkedScreenshotHashes'], 462)

        # Dropping architecture-runtime-fault or classic-wayland-feature-ui must fail closed.
        for omitted in ('architecture-runtime-fault', 'classic-wayland-feature-ui'):
            incomplete = [n for n in split_names if n != omitted]
            bad = copy.deepcopy(data)
            bad['ctest'] = dict(self.record(f'split-missing-{omitted}.txt', '\n'.join(
                f'{i}/{len(incomplete)} Test #{i}: {name} .... Passed 1 sec'
                for i, name in enumerate(incomplete, 1)) +
                f'\n100% tests passed out of {len(incomplete)}\n'),
                passed=len(incomplete), failed=0, total=len(incomplete))
            self.check(bad, expected='BLOCKED')

        # Degraded schema-2 split CTest with declared classic-save-as-picker-ui failure must PASS.
        s2 = self.schema_two()
        deg_total = len(split_names) + 1
        percent = round(100 * len(split_names) / deg_total)
        deg_ctest = '\n'.join(
            f'{i}/{deg_total} Test #{i}: {name} .... Passed 1 sec'
            for i, name in enumerate(split_names, 1))
        deg_ctest += (f'\n{percent}% tests passed, 1 tests failed out of {deg_total}\n\n'
                      'The following tests FAILED:\n'
                      f'\t {deg_total} - classic-save-as-picker-ui (Failed)\n')
        s2['strongGate']['ctest'] = dict(
            self.record('split-degraded-ctest.txt', deg_ctest),
            passed=len(split_names), failed=1, total=deg_total)
        dpr1 = s2['strongGate']['dpr1']
        dpr1_log = '\n'.join('PASS : ClassicShellChromeUiTests::' + case
                             for case in sorted(audit.BASE_DESIGN))
        dpr1_log += f'\nTotals: {len(audit.BASE_DESIGN)} passed, 1 failed, 0 skipped, 0 blacklisted, 100ms\n'
        dpr1['log'] = self.record('split-degraded-dpr1.txt', dpr1_log)
        dpr1['passed'] = len(audit.BASE_DESIGN)
        dpr1['failed'] = 1
        dpr2 = s2['strongGate']['dpr2']
        dpr2_log = '\n'.join('PASS : ClassicShellChromeUiTests::' + case
                             for case in sorted(audit.BASE_DESIGN))
        dpr2_log += f'\nTotals: {len(audit.BASE_DESIGN)} passed, 0 failed, 0 skipped, 0 blacklisted, 100ms\n'
        dpr2['log'] = self.record('split-degraded-dpr2.txt', dpr2_log)
        dpr2['passed'] = len(audit.BASE_DESIGN)
        dpr2['excludedKnownParked'] = 'known picker'
        s2['knownUnrelatedFailures'] = [{
            'id': 'save-as-picker-selected-file',
            'suite': 'classic-save-as-picker-ui',
            'fingerprint': 'selectedFile mismatch',
            'log': self.record('split-save-as-failure.txt', 'selectedFile mismatch'),
        }]
        res = self.check(s2, expected='VERIFIED')
        self.assertEqual(res['repositoryHealth'], 'DEGRADED')
        self.assertEqual(res['knownUnrelatedFailures'], ['save-as-picker-selected-file'])

        # Degraded split CTest missing architecture-runtime-fault must fail closed.
        missing_passed = [n for n in split_names if n != 'architecture-runtime-fault']
        bad_s2 = copy.deepcopy(s2)
        bad_total = len(missing_passed) + 1
        bad_percent = round(100 * len(missing_passed) / bad_total)
        bad_ctest = '\n'.join(
            f'{i}/{bad_total} Test #{i}: {name} .... Passed 1 sec'
            for i, name in enumerate(missing_passed, 1))
        bad_ctest += (f'\n{bad_percent}% tests passed, 1 tests failed out of {bad_total}\n\n'
                      'The following tests FAILED:\n'
                      f'\t {bad_total} - classic-save-as-picker-ui (Failed)\n')
        bad_s2['strongGate']['ctest'] = dict(
            self.record('split-degraded-missing-fault.txt', bad_ctest),
            passed=len(missing_passed), failed=1, total=bad_total)
        self.check(bad_s2, expected='BLOCKED')

    def split_identity_schema(self):
        harness = 'b' * 40
        png = b'\x89PNG\r\n\x1a\n' + b'\x00' * 16

        def report(name, source, dpr, captures):
            return dict(self.record(name, json.dumps({
                'sourceCommit': source, 'dpr': dpr, 'captures': captures,
                'images': [{'file': f'image-{i}.png'} for i in range(captures)],
                'qmlWarnings': [],
            })), passed=captures, failed=0, captures=captures, qmlWarnings=0)

        dpr1 = report('split-dpr1.json', self.source, 1, 2)
        broad = report('split-dpr2.json', self.source, 2, 2)
        broad.update(failed=1, passed=1, negativeLog=self.record(
            'split-dpr2-negative.txt',
            'Totals: 1 passed, 1 failed, 0 skipped, 0 blacklisted, 1ms\n'))
        fixed = report('split-dpr2-fixed.json', harness, 2, 2)
        fixed.update(passed=3, log=self.record(
            'split-dpr2-fixed.txt',
            'Totals: 3 passed, 0 failed, 0 skipped, 0 blacklisted, 1ms\n'))
        return {
            'schema': 2,
            'applicationSource': self.source,
            'testHarnessHead': harness,
            'featureStatus': 'VERIFIED WITH PRESERVED NEGATIVE EVIDENCE',
            'repositoryHealth': 'DEGRADED / KNOWN QUALIFICATIONS',
            'strongGate': {
                'ctest': dict(self.record('split-ctest.txt',
                    '100% tests passed, 0 tests failed out of 18\n'),
                    passed=18, failed=0, total=18),
                'dpr1': dpr1,
                'dpr2Broad': broad,
                'dpr2AffectedAfterHarnessFix': fixed,
            },
            'featureGate': {'sharedCoreSmoke': dict(
                self.record('split-smoke.json', '{}'), passed=1, failed=0)},
            'officialEvidence': {},
            'negativeEvidence': {},
            'screenshots': [self.record('split-shot.png', png)],
        }

    def test_split_identity_schema_preserves_negative_run_and_harness_result(self):
        result = self.check(self.split_identity_schema(), expected='VERIFIED')
        self.assertEqual(result['testHarnessHead'], 'b' * 40)
        self.assertTrue(result['visualEvidenceReused'])

    def test_split_identity_schema_rejects_lost_negative_failure(self):
        data = self.split_identity_schema()
        data['strongGate']['dpr2Broad']['negativeLog'] = self.record(
            'split-dpr2-negative.txt',
            'Totals: 2 passed, 0 failed, 0 skipped, 0 blacklisted, 1ms\n')
        self.check(data)

    def test_known_unrelated_failure_is_visible_without_blocking_feature_evidence(self):
        names = sorted(audit.BASE_CTEST)
        passed = [name for name in names if name != 'design-lab']
        total = len(names)
        percent = round(100 * len(passed) / total)
        text = '\n'.join(
            f'{i}/{total} Test #{i}: {name} .... Passed 1 sec'
            for i, name in enumerate(passed, 1))
        text += (f'\n{percent}% tests passed, 1 tests failed out of {total}\n\n'
                 'The following tests FAILED:\n\t  1 - design-lab (Failed)\n')
        self.data['ctest'] = dict(self.record('degraded-ctest.txt', text),
                                  passed=len(passed), failed=1, total=total)
        self.data['testResult'] = 'PASS_WITH_KNOWN_UNRELATED_FAILURE'
        self.data['repositoryHealth'] = 'DEGRADED'
        self.data['knownUnrelatedFailures'] = [{
            'id': 'save-as-picker-selected-file',
            'suite': 'design-lab',
            'fingerprint': 'classicSaveAsPickerWorkflow selectedFile mismatch',
            'log': self.record('save-as-failure.txt',
                               'classicSaveAsPickerWorkflow selectedFile mismatch'),
        }]
        result = self.check(expected='VERIFIED')
        self.assertEqual(result['repositoryHealth'], 'DEGRADED')
        self.assertEqual(result['knownUnrelatedFailures'], ['save-as-picker-selected-file'])

    def test_known_unrelated_failure_accepts_ctest_label_suffix(self):
        names = sorted(audit.BASE_CTEST)
        passed = [name for name in names if name != 'design-lab']
        total = len(names)
        percent = round(100 * len(passed) / total)
        text = '\n'.join(
            f'{i}/{total} Test #{i}: {name} .... Passed 1 sec'
            for i, name in enumerate(passed, 1))
        text += (f'\n{percent}% tests passed, 1 tests failed out of {total}\n\n'
                 'The following tests FAILED:\n'
                 '\t  1 - design-lab (Failed) CAN_PARALLEL offscreen-private\n')
        self.data['ctest'] = dict(self.record('degraded-ctest.txt', text),
                                  passed=len(passed), failed=1, total=total)
        self.data['testResult'] = 'PASS_WITH_KNOWN_UNRELATED_FAILURE'
        self.data['repositoryHealth'] = 'DEGRADED'
        self.data['knownUnrelatedFailures'] = [{
            'id': 'save-as-picker-selected-file',
            'suite': 'design-lab',
            'fingerprint': 'classicSaveAsPickerWorkflow selectedFile mismatch',
            'log': self.record('save-as-failure.txt',
                               'classicSaveAsPickerWorkflow selectedFile mismatch'),
        }]
        result = self.check(expected='VERIFIED')
        self.assertEqual(result['repositoryHealth'], 'DEGRADED')

    def test_degraded_evidence_rejects_wrong_failure_fingerprint(self):
        names = sorted(audit.BASE_CTEST)
        passed = [name for name in names if name != 'design-lab']
        total = len(names)
        percent = round(100 * len(passed) / total)
        text = '\n'.join(
            f'{i}/{total} Test #{i}: {name} .... Passed 1 sec'
            for i, name in enumerate(passed, 1))
        text += (f'\n{percent}% tests passed, 1 tests failed out of {total}\n\n'
                 'The following tests FAILED:\n\t  1 - design-lab (Failed)\n')
        self.data['ctest'] = dict(self.record('degraded-ctest.txt', text),
                                  passed=len(passed), failed=1, total=total)
        self.data['testResult'] = 'PASS_WITH_KNOWN_UNRELATED_FAILURE'
        self.data['repositoryHealth'] = 'DEGRADED'
        self.data['knownUnrelatedFailures'] = [{
            'id': 'save-as-picker-selected-file',
            'suite': 'design-lab',
            'fingerprint': 'expected fingerprint',
            'log': self.record('save-as-failure.txt', 'different failure'),
        }]
        self.check()

    def test_stale_source(self):
        self.data['sourceCommit'] = 'b' * 40
        self.check()

    def baseline_fixture(self, changed='tests/ValidationTests.cpp'):
        def git(*args):
            return subprocess.check_output(['git', *args], cwd=self.root, text=True).strip()
        git('init', '-q')
        git('config', 'user.name', 'Recovery test')
        git('config', 'user.email', 'recovery@example.invalid')
        git('commit', '--allow-empty', '-qm', 'visual baseline')
        baseline = git('rev-parse', 'HEAD')
        path = self.root / changed
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text('controlled test change\n')
        git('add', changed)
        git('commit', '-qm', 'current behavior source')
        self.source = git('rev-parse', 'HEAD')
        self.data['sourceCommit'] = self.source
        self.data['visualBaselineSource'] = baseline
        for run in self.data['designLabRuns']:
            p = self.root / run['report']['file']
            report = json.loads(p.read_text())
            report['sourceCommit'] = baseline
            run['report'] = self.record(run['report']['file'], json.dumps(report))
        return baseline

    def test_nonvisual_test_reuses_explicit_ancestor_visual_baseline(self):
        baseline = self.baseline_fixture()
        result = self.check(expected='VERIFIED')
        self.assertTrue(result['visualEvidenceReused'])
        self.assertEqual(result['visualBaselineSource'], baseline)
        self.assertEqual(result['visualBaselineChangedPaths'], ['tests/ValidationTests.cpp'])
        self.assertEqual(result['checkedScreenshotHashes'], 462)

    def test_visual_baseline_rejects_production_change(self):
        self.baseline_fixture('document/DocumentSession.cpp')
        self.check()

    def test_visual_baseline_rejects_design_test_change(self):
        self.baseline_fixture('tests/DesignLabTests.cpp')
        self.check()

    def test_visual_baseline_rejects_fixture_change(self):
        self.baseline_fixture('scripts/generate-fixtures.py')
        self.check()

    def test_visual_baseline_rejects_build_change(self):
        self.baseline_fixture('CMakeLists.txt')
        self.check()

    def test_visual_baseline_rejects_missing_ancestor(self):
        self.baseline_fixture()
        self.data['visualBaselineSource'] = '0' * 40
        self.check()

    def test_visual_baseline_does_not_accept_failed_current_ctest(self):
        self.baseline_fixture()
        self.data['ctest'] = self.record('failed.txt', '92% tests passed out of 13')
        self.check()

    def test_visual_baseline_retains_hash_and_warning_checks(self):
        self.baseline_fixture()
        original_hash = self.data['screenshots'][0]['sha256']
        self.data['screenshots'][0]['sha256'] = '0' * 64
        self.check()
        self.data['screenshots'][0]['sha256'] = original_hash
        run = self.data['designLabRuns'][0]
        report = json.loads((self.root / run['report']['file']).read_text())
        report['qmlWarnings'] = ['binding error']
        run['report'] = self.record(run['report']['file'], json.dumps(report))
        self.check()

    def test_missing_optional_index(self):
        result = audit.latest_evidence(self.root, '最新验证记录：`absent.json`', self.source, [], False)
        self.assertEqual(result['status'], 'PARTIAL')

    def test_missing_required_index(self):
        errors = []
        result = audit.latest_evidence(self.root, '最新验证记录：`absent.json`', self.source, errors, True)
        self.assertEqual(result['status'], 'BLOCKED')

    def test_changed_hash(self):
        self.data['screenshots'][0]['sha256'] = '0' * 64
        self.check()

    def test_incomplete_inventory(self):
        self.data['screenshots'].pop()
        self.check()

    def test_wrong_geometry(self):
        self.data['screenshots'][0]['width'] = 2
        self.check()

    def test_failed_ctest_valid_hash(self):
        self.data['ctest'] = self.record('failed.txt', '92% tests passed out of 13')
        self.check()

    def test_old_suite_cannot_disappear(self):
        p = self.root / self.data['ctest']['file']
        self.data['ctest'] = self.record(p.name, p.read_text().replace('foundation-input', 'replacement'))
        self.check()

    def test_old_design_case_cannot_disappear(self):
        run = self.data['designLabRuns'][0]
        p = self.root / run['log']['file']
        run['log'] = self.record(run['log']['file'], p.read_text().replace('ownedWriterEvidence()', 'replacement()'))
        self.check()

    def test_counts_cannot_be_lowered(self):
        self.data['designLabRuns'][0]['passed'] = 18
        self.check()

    def test_report_mismatch(self):
        run = self.data['designLabRuns'][0]
        p = self.root / run['report']['file']
        report = json.loads(p.read_text()); report['captures'] = 230
        run['report'] = self.record(run['report']['file'], json.dumps(report))
        self.check()

    def test_warning_rejected(self):
        run = self.data['designLabRuns'][0]
        p = self.root / run['report']['file']
        report = json.loads(p.read_text()); report['qmlWarnings'] = ['binding error']
        run['report'] = self.record(run['report']['file'], json.dumps(report))
        self.check()

    def test_path_escape(self):
        self.data['screenshots'][0]['file'] = '../private.png'
        with self.assertRaisesRegex(ValueError, 'Unsafe'):
            self.check()


class ApplicationIdentityTests(unittest.TestCase):
    def test_repository_metadata_does_not_change_application_identity(self):
        # Exercise actual Git changes, with two application paths as controls.
        with tempfile.TemporaryDirectory() as folder:
            root=Path(folder)
            subprocess.run(['git','init','-q'],cwd=root,check=True)
            subprocess.run(['git','config','user.name','Recovery fixture'],cwd=root,check=True)
            subprocess.run(['git','config','user.email','fixture@example.invalid'],cwd=root,check=True)
            names = ('.gitignore',
                     'docs/ui/command-coverage.csv',
                     'docs/ui/official-command-inventory.csv',
                     'qml/Main.qml', 'docs/ui/unknown.csv',
                     'scripts/ui/capture-lo-classic.py',
                     'scripts/ui/compare-classic-captures.py',
                     'scripts/ui/test-compare-classic-captures.py',
                     'scripts/ui/unknown.py')
            for name in names:
                p=root/name; p.parent.mkdir(parents=True,exist_ok=True); p.write_text('before')
            subprocess.run(['git','add','.'],cwd=root,check=True)
            subprocess.run(['git','commit','-qm','source'],cwd=root,check=True)
            for name in names:
                (root/name).write_text('after')
            changes=audit.git(root,'diff','--name-only','HEAD').splitlines()
            self.assertEqual(audit.application_paths(changes),
                             ['docs/ui/unknown.csv','qml/Main.qml','scripts/ui/unknown.py'])

    def test_split_harness_base_accepts_only_test_changes(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            subprocess.run(['git', 'init', '-q'], cwd=root, check=True)
            subprocess.run(['git', 'config', 'user.name', 'Recovery fixture'], cwd=root, check=True)
            subprocess.run(['git', 'config', 'user.email', 'fixture@example.invalid'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '--allow-empty', '-qm', 'application'], cwd=root, check=True)
            source = audit.git(root, 'rev-parse', 'HEAD')
            (root / 'README.md').write_text('verified development baseline\n')
            subprocess.run(['git', 'add', 'README.md'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '-qm', 'docs before harness'], cwd=root, check=True)
            (root / 'tests').mkdir()
            (root / 'tests/check.cpp').write_text('strict test\n')
            subprocess.run(['git', 'add', '.'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '-qm', 'harness'], cwd=root, check=True)
            harness = audit.git(root, 'rev-parse', 'HEAD')
            (root / 'STATE.md').write_text('checkpoint\n')
            subprocess.run(['git', 'add', '.'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '-qm', 'docs'], cwd=root, check=True)
            errors = []
            self.assertEqual(audit.split_identity_base(
                root, source, {'testHarnessHead': harness}, errors), harness)
            self.assertEqual(errors, [])
            fresh_errors = []
            missing = audit.latest_evidence(
                root, '最新验证记录：`missing.json`', source, fresh_errors, False)
            self.assertEqual(audit.split_identity_base(
                root, source, missing, fresh_errors, harness), harness)
            self.assertEqual(missing['status'], 'PARTIAL')
            self.assertEqual(fresh_errors, [])
            self.assertEqual(audit.split_identity_base(
                root, source, {'status': 'VERIFIED', 'testHarnessHead': source},
                fresh_errors, harness), source)
            self.assertRegex(fresh_errors[0], 'differs from the local evidence')

    def test_split_harness_base_rejects_product_changes(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            subprocess.run(['git', 'init', '-q'], cwd=root, check=True)
            subprocess.run(['git', 'config', 'user.name', 'Recovery fixture'], cwd=root, check=True)
            subprocess.run(['git', 'config', 'user.email', 'fixture@example.invalid'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '--allow-empty', '-qm', 'application'], cwd=root, check=True)
            source = audit.git(root, 'rev-parse', 'HEAD')
            (root / 'document').mkdir()
            (root / 'document/session.cpp').write_text('product change\n')
            subprocess.run(['git', 'add', '.'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '-qm', 'unsafe harness'], cwd=root, check=True)
            harness = audit.git(root, 'rev-parse', 'HEAD')
            errors = []
            self.assertEqual(audit.split_identity_base(
                root, source, {'testHarnessHead': harness}, errors), source)
            self.assertRegex(errors[0], 'non-test changes')
            errors.clear()
            self.assertEqual(audit.split_identity_base(
                root, source, {'status': 'PARTIAL'}, errors, harness), source)
            self.assertRegex(errors[0], 'non-test changes')

    def test_formatting_registration_allows_only_non_shortening_timeout(self):
        text = ('add_test(NAME writer-formatting COMMAND formatting-tests)\n'
                'set_tests_properties(writer-formatting PROPERTIES TIMEOUT 900 '
                'FIXTURES_REQUIRED documents ENVIRONMENT "QT_QPA_PLATFORM=offscreen")\n'
                'add_test(NAME foundation-safety COMMAND foundation-tests)\n'
                'set_tests_properties(foundation-safety PROPERTIES TIMEOUT 120 '
                'FIXTURES_REQUIRED documents ENVIRONMENT "QT_QPA_PLATFORM=wayland")\n')
        increased = text.replace('TIMEOUT 900', 'TIMEOUT 1080') + '# measured watchdog\n'
        self.assertTrue(audit.formatting_timeout_only(text, increased))
        self.assertTrue(audit.formatting_timeout_only(text, text + '# same watchdog\n'))
        self.assertFalse(audit.formatting_timeout_only(text, text))
        self.assertFalse(audit.formatting_timeout_only(text, text.replace('TIMEOUT 900', 'TIMEOUT 899')))
        foundation_increased = text.replace('TIMEOUT 120', 'TIMEOUT 180')
        self.assertTrue(audit.formatting_timeout_only(text, foundation_increased))
        self.assertFalse(audit.formatting_timeout_only(
            text, text.replace('TIMEOUT 120', 'TIMEOUT 119')))
        self.assertTrue(audit.formatting_timeout_only(
            text, foundation_increased.replace('TIMEOUT 900', 'TIMEOUT 1080')))
        for before, after in (
            ('FIXTURES_REQUIRED documents', 'FIXTURES_REQUIRED other'),
            ('QT_QPA_PLATFORM=offscreen', 'QT_QPA_PLATFORM=wayland'),
            ('NAME writer-formatting', 'NAME renamed-writer-formatting'),
            ('COMMAND formatting-tests', 'COMMAND other-tests'),
        ):
            changed = text.replace(before, after).replace('TIMEOUT 900', 'TIMEOUT 1080')
            self.assertFalse(audit.formatting_timeout_only(text, changed))
        for fake in (
            ('set(example "add_test(NAME ghost COMMAND noop)")\n'
             'set_tests_properties(ghost PROPERTIES TIMEOUT 10)\n'),
            ('not_add_test(NAME ghost COMMAND noop)\n'
             'set_tests_properties(ghost PROPERTIES TIMEOUT 10)\n'),
            ('add_test(NAME ghost COMMAND noop)\n'
             'my_set_tests_properties(ghost PROPERTIES TIMEOUT 10)\n'),
            ('add_test(NAME ghost COMMAND noop)\n'
             'set_tests_properties(ghost PROPERTIES '
             'ENVIRONMENT "MODE=safe TIMEOUT 10 ")\n'),
            ('add_test(NAME ghost COMMAND noop)\n'
             'set_tests_properties(ghost PROPERTIES TIMEOUT 10 TIMEOUT 1)\n'),
        ):
            with self.subTest(fake=fake.splitlines()[0]):
                self.assertFalse(audit.formatting_timeout_only(
                    fake, fake.replace('10', '20')))
        with_serial = text.replace('TIMEOUT 900', 'TIMEOUT 1080 RUN_SERIAL TRUE')
        self.assertFalse(audit.formatting_timeout_only(text, with_serial))
        isolated = (
            'add_test(NAME foundation-safety COMMAND ${LM_ISOLATED_GUI_LAUNCHER}\n'
            '  --timeout 300 -- $<TARGET_FILE:foundation-tests>)\n'
            'set_tests_properties(foundation-safety PROPERTIES TIMEOUT 330)\n')
        increased_isolated = isolated.replace('--timeout 300', '--timeout 420').replace(
            'TIMEOUT 330', 'TIMEOUT 450')
        self.assertTrue(audit.formatting_timeout_only(isolated, increased_isolated))
        offscreen = isolated.replace('LM_ISOLATED_GUI_LAUNCHER',
                                     'LM_OFFSCREEN_LAUNCHER')
        increased_offscreen = increased_isolated.replace(
            'LM_ISOLATED_GUI_LAUNCHER', 'LM_OFFSCREEN_LAUNCHER')
        self.assertTrue(audit.formatting_timeout_only(offscreen,
                                                      increased_offscreen))
        self.assertFalse(audit.formatting_timeout_only(
            isolated, increased_isolated.replace('--timeout 420', '--timeout 299')))
        self.assertFalse(audit.formatting_timeout_only(
            isolated, increased_isolated.replace('foundation-tests', 'other-tests')))
        self.assertFalse(audit.formatting_timeout_only(
            isolated, increased_isolated.replace('-- $<TARGET_FILE', '--timeout 999 -- $<TARGET_FILE')))

    def test_validation_registration_base_accepts_only_evidence_bound_timeout_commit(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            subprocess.run(['git', 'init', '-q'], cwd=root, check=True)
            subprocess.run(['git', 'config', 'user.name', 'Recovery fixture'], cwd=root, check=True)
            subprocess.run(['git', 'config', 'user.email', 'fixture@example.invalid'], cwd=root, check=True)
            (root / 'CMakeLists.txt').write_text(
                'add_test(NAME writer-formatting COMMAND formatting-tests)\n'
                'set_tests_properties(writer-formatting PROPERTIES TIMEOUT 900 '
                'FIXTURES_REQUIRED documents ENVIRONMENT "QT_QPA_PLATFORM=offscreen")\n')
            subprocess.run(['git', 'add', '.'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '-qm', 'application'], cwd=root, check=True)
            source = audit.git(root, 'rev-parse', 'HEAD')
            (root / 'CMakeLists.txt').write_text(
                '# measured complete-suite watchdog\n'
                'add_test(NAME writer-formatting COMMAND formatting-tests)\n'
                'set_tests_properties(writer-formatting PROPERTIES TIMEOUT 1080 '
                'FIXTURES_REQUIRED documents ENVIRONMENT "QT_QPA_PLATFORM=offscreen")\n')
            (root / 'scripts/agent').mkdir(parents=True)
            (root / 'scripts/agent/test-validation-plan.py').write_text('strict registration test\n')
            subprocess.run(['git', 'add', '.'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '-qm', 'validation registration'], cwd=root, check=True)
            validation = audit.git(root, 'rev-parse', 'HEAD')
            (root / 'STATE.md').write_text('checkpoint\n')
            subprocess.run(['git', 'add', '.'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '-qm', 'docs'], cwd=root, check=True)
            errors = []
            self.assertEqual(audit.validation_registration_base(
                root, source, {'validationRegistrationHead': validation}, errors), validation)
            self.assertEqual(errors, [])
            for invalid in ('HEAD', validation[:7], [validation], 42):
                with self.subTest(invalid=invalid):
                    errors = []
                    self.assertEqual(audit.validation_registration_base(
                        root, source, {'validationRegistrationHead': invalid}, errors), source)
                    self.assertEqual(errors,
                                     ['Verified validation registration is not an exact commit SHA'])

    def test_validation_maintenance_base_accepts_tests_and_watchdog_increase(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            subprocess.run(['git', 'init', '-q'], cwd=root, check=True)
            subprocess.run(['git', 'config', 'user.name', 'Recovery fixture'], cwd=root, check=True)
            subprocess.run(['git', 'config', 'user.email', 'fixture@example.invalid'], cwd=root, check=True)
            (root / 'CMakeLists.txt').write_text(
                'add_test(NAME suite COMMAND suite-tests)\n'
                'set_tests_properties(suite PROPERTIES TIMEOUT 180)\n')
            (root / 'tests').mkdir()
            (root / 'tests/inventory.cpp').write_text('expected = 31;\n')
            subprocess.run(['git', 'add', '.'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '-qm', 'application'], cwd=root, check=True)
            source = audit.git(root, 'rev-parse', 'HEAD')
            (root / 'CMakeLists.txt').write_text(
                '# measured aggregate watchdog\n'
                'add_test(NAME suite COMMAND suite-tests)\n'
                'set_tests_properties(suite PROPERTIES TIMEOUT 300)\n')
            (root / 'tests/inventory.cpp').write_text('expected = 32;\n')
            subprocess.run(['git', 'add', '.'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '-qm', 'validation maintenance'], cwd=root, check=True)
            maintenance = audit.git(root, 'rev-parse', 'HEAD')
            (root / 'STATE.md').write_text('checkpoint\n')
            subprocess.run(['git', 'add', '.'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '-qm', 'docs'], cwd=root, check=True)
            errors = []
            self.assertEqual(audit.validation_maintenance_base(
                root, source, {'validationMaintenanceHead': maintenance}, errors), maintenance)
            self.assertEqual(errors, [])

            (root / 'document.cpp').write_text('product change\n')
            subprocess.run(['git', 'add', '.'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '-qm', 'unsafe maintenance'], cwd=root, check=True)
            unsafe = audit.git(root, 'rev-parse', 'HEAD')
            errors = []
            self.assertEqual(audit.validation_maintenance_base(
                root, source, {'validationMaintenanceHead': unsafe}, errors), source)
            self.assertRegex(errors[0], 'outside tests and CMake watchdogs')

    def test_markdown_documents_and_untracked_filter_exclude_agents_metadata(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            subprocess.run(['git', 'init', '-q'], cwd=root, check=True)
            subprocess.run(['git', 'config', 'user.name', 'Recovery fixture'], cwd=root, check=True)
            subprocess.run(['git', 'config', 'user.email', 'fixture@example.invalid'], cwd=root, check=True)
            (root / 'docs').mkdir()
            (root / 'docs/target.md').write_text('# Target\n')
            (root / 'docs/valid.md').write_text('[target](target.md)\n')
            subprocess.run(['git', 'add', '.'], cwd=root, check=True)
            subprocess.run(['git', 'commit', '-qm', 'docs'], cwd=root, check=True)

            agents_dir = root / '.agents/teamwork/agent'
            agents_dir.mkdir(parents=True)
            (agents_dir / 'handoff.md').write_text(
                '    ```cpp\n    auto cb = [&](const QString &error) {};\n    ```\n'
                '[x](missing.md)\n')
            (agents_dir / 'proposed.patch').write_text('diff\n')

            docs = audit.markdown_documents(root)
            self.assertEqual(docs, ['docs/target.md', 'docs/valid.md'])
            errors = []
            checked = audit.check_links(root, docs, errors)
            self.assertEqual(checked, 1)
            self.assertEqual(errors, [])

            (root / 'engine').mkdir()
            (root / 'engine/new.cpp').write_text('// new\n')
            untracked = [
                path for path in audit.git(root, 'ls-files', '--others', '--exclude-standard').splitlines()
                if not audit.is_agent_workspace_path(path)
            ]
            self.assertEqual(audit.application_paths(untracked), ['engine/new.cpp'])

            (root / 'docs/new-draft.md').write_text('[missing](nope.md)\n')
            docs_with_draft = audit.markdown_documents(root)
            self.assertIn('docs/new-draft.md', docs_with_draft)
            draft_errors = []
            audit.check_links(root, docs_with_draft, draft_errors)
            self.assertEqual(len(draft_errors), 1)
            self.assertIn('docs/new-draft.md', draft_errors[0])


class SnapshotTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.run_git('init', '-q')
        self.run_git('commit', '--allow-empty', '-qm', 'checkpoint')
        self.base = audit.git(self.root, 'rev-parse', 'HEAD')
        self.refs = ['main', 'archive/flutter-prototype', 'reboot/qml-validation',
                     'feature/foundation-ui-v1', 'refactor/promote-qt-root', 'ui-previews']
        for name in self.refs:
            self.run_git('update-ref', 'refs/remotes/origin/' + name, self.base)
        self.state = '活动开发引用：`origin/refactor/promote-qt-root`\n' + '\n'.join(
            f'| origin/{name} | `{self.base}` |' for name in self.refs)
        self.run_git('commit', '--allow-empty', '-qm', 'validated development')
        self.tip = audit.git(self.root, 'rev-parse', 'HEAD')

    def tearDown(self):
        self.temp.cleanup()

    def run_git(self, *args):
        subprocess.run(['git', '-c', 'user.name=Recovery test', '-c',
                        'user.email=recovery@example.invalid', *args], cwd=self.root,
                       check=True, capture_output=True)

    def check(self):
        errors, advances = [], []
        self.assertEqual(audit.check_snapshot(self.root, self.state, errors, advances), len(self.refs))
        return errors, advances

    def converge(self):
        self.refs = ['main', 'archive/flutter-prototype', 'ui-previews']
        self.state = '活动开发引用：`origin/main`\n' + '\n'.join(
            f'| origin/{name} | `{self.base}` |' for name in self.refs)

    def test_converged_three_refs(self):
        self.converge()
        self.assertEqual(self.check(), ([], []))

    def test_main_known_fast_forward(self):
        self.converge()
        self.run_git('update-ref', 'refs/remotes/origin/main', self.tip)
        errors, advances = self.check()
        self.assertEqual(errors, [])
        self.assertEqual(advances[0]['actual'], self.tip)

    def test_main_competitor_rejected(self):
        self.converge()
        other = audit.git(self.root, '-c', 'user.name=Recovery test', '-c',
                          'user.email=recovery@example.invalid', 'commit-tree',
                          'HEAD^{tree}', '-p', self.base, '-m', 'external main update')
        self.run_git('update-ref', 'refs/remotes/origin/main', other)
        self.assertTrue(self.check()[0])

    def test_main_rewind_rejected(self):
        self.converge()
        self.state = self.state.replace(f'| origin/main | `{self.base}` |',
                                        f'| origin/main | `{self.tip}` |')
        self.assertTrue(self.check()[0])

    def test_archive_drift_after_convergence_rejected(self):
        self.converge()
        self.run_git('update-ref', 'refs/remotes/origin/archive/flutter-prototype', self.tip)
        self.assertTrue(self.check()[0])

    def test_missing_retained_ref_rejected(self):
        self.converge()
        self.refs.remove('ui-previews')
        self.state = self.state.replace(f'\n| origin/ui-previews | `{self.base}` |', '')
        self.assertTrue(self.check()[0])

    def test_duplicate_ref_rejected(self):
        self.converge()
        self.refs.append('main')
        self.state += f'\n| origin/main | `{self.base}` |'
        self.assertTrue(self.check()[0])

    def test_unknown_active_ref_rejected(self):
        self.converge()
        self.state = self.state.replace('活动开发引用：`origin/main`',
                                        '活动开发引用：`origin/ui-previews`')
        self.assertTrue(self.check()[0])

    def test_known_development_fast_forward(self):
        self.run_git('update-ref', 'refs/remotes/origin/refactor/promote-qt-root', self.tip)
        errors, advances = self.check()
        self.assertEqual(errors, [])
        self.assertEqual(advances[0]['actual'], self.tip)

    def test_experimental_development_ref_follows_only_contained_fast_forward(self):
        self.converge()
        branch = 'codex/m1-stock-lok-reproducer'
        ref = 'origin/' + branch
        self.refs.append(branch)
        self.state = self.state.replace('活动开发引用：`origin/main`', f'活动开发引用：`{ref}`')
        self.state += f'\n| {ref} | `{self.base}` |'
        self.run_git('update-ref', 'refs/remotes/' + ref, self.tip)
        errors, advances = self.check()
        self.assertEqual(errors, [])
        self.assertEqual([(row['ref'], row['actual']) for row in advances], [(ref, self.tip)])

        other = audit.git(self.root, '-c', 'user.name=Recovery test', '-c',
                          'user.email=recovery@example.invalid', 'commit-tree',
                          'HEAD^{tree}', '-p', self.base, '-m', 'competing experiment')
        self.run_git('update-ref', 'refs/remotes/' + ref, other)
        errors, advances = self.check()
        self.assertTrue(errors)
        self.assertEqual(advances, [])

    def test_uncontained_competitive_update_rejected(self):
        other = audit.git(self.root, '-c', 'user.name=Recovery test', '-c',
                          'user.email=recovery@example.invalid', 'commit-tree',
                          'HEAD^{tree}', '-p', self.base, '-m', 'external competitor')
        self.run_git('update-ref', 'refs/remotes/origin/refactor/promote-qt-root', other)
        self.assertTrue(self.check()[0])

    def test_other_reference_remains_exact(self):
        self.run_git('update-ref', 'refs/remotes/origin/main', self.tip)
        self.assertTrue(self.check()[0])

    def test_unannounced_active_reference_rejected(self):
        self.state = self.state.replace('活动开发引用：', '历史开发引用：')
        self.run_git('update-ref', 'refs/remotes/origin/refactor/promote-qt-root', self.tip)
        self.assertTrue(self.check()[0])

    def test_rewind_rejected(self):
        self.state = self.state.replace(f'| origin/refactor/promote-qt-root | `{self.base}` |',
                                        f'| origin/refactor/promote-qt-root | `{self.tip}` |')
        self.assertTrue(self.check()[0])


class CurrentStateTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        subprocess.run(['git', 'init', '-q'], cwd=self.root, check=True)
        subprocess.run(['git', '-c', 'user.name=Recovery test', '-c',
                        'user.email=recovery@example.invalid', 'commit',
                        '--allow-empty', '-qm', 'checkpoint'], cwd=self.root,
                       check=True)
        self.source = audit.git(self.root, 'rev-parse', 'HEAD')

    def tearDown(self):
        self.temp.cleanup()

    def state(self, **changes):
        values = {
            'CURRENT_CHECKPOINT_SOURCE': self.source,
            'REMAINDER_AUDIT_SOURCE': self.source,
            'ACTIVE_MILESTONE': 'Classic UI structure and visual fidelity',
            'CURRENT_PRODUCT_BATCH': 'bounded recovery maintenance',
            'NEXT_READY': 'REINVENTORY_REQUIRED',
            'VALIDATION_STATUS': 'PARTIAL / GUI VALIDATION PENDING',
            'CI_SOURCE': self.source,
            'CI_STATUS': 'SUCCESS',
        }
        values.update(changes)
        fields = '\n'.join(f'{key}: `{value}`' for key, value in values.items())
        return (f'{audit.CURRENT_STATE_BEGIN}\n{fields}\n'
                f'最新验证应用 source：`{self.source}`\n'
                f'{audit.CURRENT_STATE_END}\n')

    def check(self, state):
        errors = []
        values = audit.check_current_state(self.root, state, errors)
        return values, errors

    def test_unique_consistent_current_state_passes(self):
        values, errors = self.check(self.state())
        self.assertEqual(errors, [])
        self.assertEqual(values['CURRENT_CHECKPOINT_SOURCE'], self.source)

    def test_duplicate_current_section_rejected(self):
        section = self.state()
        self.assertTrue(self.check(section + section)[1])

    def test_conflicting_remainder_source_rejected(self):
        other = 'f' * 40
        errors = self.check(self.state(REMAINDER_AUDIT_SOURCE=other))[1]
        self.assertTrue(any('conflict' in error for error in errors))

    def test_tracked_test_harness_is_an_exact_checkpoint_ref(self):
        values, errors = self.check(self.state(TEST_HARNESS_SOURCE=self.source))
        self.assertEqual(errors, [])
        self.assertEqual(values['TEST_HARNESS_SOURCE'], self.source)
        for value in (self.source[:7], 'f' * 40):
            with self.subTest(value=value):
                self.assertTrue(self.check(self.state(TEST_HARNESS_SOURCE=value))[1])
        duplicate = self.state(TEST_HARNESS_SOURCE=self.source).replace(
            audit.CURRENT_STATE_END,
            f'TEST_HARNESS_SOURCE: `{self.source}`\n{audit.CURRENT_STATE_END}')
        self.assertTrue(self.check(duplicate)[1])

    def test_older_verified_source_may_precede_current_checkpoint(self):
        subprocess.run(['git', '-c', 'user.name=Recovery test', '-c',
                        'user.email=recovery@example.invalid', 'commit',
                        '--allow-empty', '-qm', 'new checkpoint'], cwd=self.root,
                       check=True)
        checkpoint = audit.git(self.root, 'rev-parse', 'HEAD')
        state = self.state(CURRENT_CHECKPOINT_SOURCE=checkpoint,
                           REMAINDER_AUDIT_SOURCE=checkpoint)
        values, errors = self.check(state)
        self.assertEqual(errors, [])
        self.assertEqual(values['VERIFIED_APPLICATION_SOURCE'], self.source)

    def test_empty_next_ready_rejected(self):
        errors = self.check(self.state(NEXT_READY=' '))[1]
        self.assertTrue(any('NEXT_READY must not be empty' in error for error in errors))

    def test_historical_current_language_rejected(self):
        state = self.state() + '\n**当前 Active Milestone：old**\n'
        errors = self.check(state)[1]
        self.assertTrue(any('historical Active Milestone' in error for error in errors))


if __name__ == '__main__':
    unittest.main()
