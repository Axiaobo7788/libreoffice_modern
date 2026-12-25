#!/usr/bin/env python3
"""Identity and source pin checks for native archive staging (no Core build)."""
import runpy
from pathlib import Path
import tempfile
import uuid
import unittest
from unittest.mock import patch

stage = runpy.run_path(str(Path(__file__).with_name('stage-native-kit.py')))

CONFIG = '\n'.join(f'export LIBO_VERSION_{name}={value}' for name, value in (
    ('MAJOR', 26), ('MINOR', 8), ('MICRO', 3), ('PATCH', 1)))


class NativeStageIdentityTests(unittest.TestCase):
    def test_archive_build_has_empty_buildid_and_exact_version(self):
        stage['validate_build_identity']('[Version]\nbuildid=\n', CONFIG)
        for rc in ('[Version]\nbuildid=modern-commit\n', '[Version]\n',
                   'buildid=\nbuildid=\n'):
            with self.subTest(versionrc=rc), self.assertRaisesRegex(ValueError, 'BuildId'):
                stage['validate_build_identity'](rc, CONFIG)
        with self.assertRaisesRegex(ValueError, 'development version'):
            stage['validate_build_identity']('buildid=\n', CONFIG.replace('PATCH=1', 'PATCH=2'))

    def test_invalid_source_archive_never_creates_output(self):
        with tempfile.TemporaryDirectory() as directory:
            archive = Path(directory) / 'archive'
            archive.write_bytes(b'not the pinned upstream archive')
            dest = Path(directory) / '.local' / f'native-stage-negative-{uuid.uuid4().hex}'
            with patch.dict(stage['stage'].__globals__, ROOT=Path(directory)):
                with patch.object(stage['platform'], 'machine', return_value='x86_64'):
                    with self.assertRaisesRegex(ValueError, 'source archive SHA-256 mismatch'):
                        stage['stage'](archive, Path(directory), Path(directory) / 'candidate', dest)
            self.assertFalse(dest.exists())


if __name__ == '__main__':
    unittest.main()
