#!/usr/bin/env python3
"""Deterministic recovery evidence fault injection; no app, network or private evidence."""
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import struct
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
        self.data['ctest'] = self.record('ctest.txt', '\n'.join(
            f'{i}/13 Test #{i}: {name} .... Passed 1 sec'
            for i, name in enumerate(sorted(audit.BASE_CTEST), 1)) + '\n100% tests passed out of 13\n')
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

    def test_stale_source(self):
        self.data['sourceCommit'] = 'b' * 40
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


if __name__ == '__main__':
    unittest.main()
