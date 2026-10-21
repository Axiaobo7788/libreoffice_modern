#!/usr/bin/env python3
"""Safety regressions for package manifest verification, without external binaries."""
import importlib.util
from pathlib import Path
import tempfile
import unittest
import platform
spec = importlib.util.spec_from_file_location('runtime_tool', Path(__file__).with_name('runtime-tool.py'))
runtime = importlib.util.module_from_spec(spec)
spec.loader.exec_module(runtime)
class ManifestSafety(unittest.TestCase):
    def test_relative_escape(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            for path in ('../foreign', '/etc/passwd', 'program/../../foreign', ''):
                with self.assertRaises(ValueError):
                    runtime.safe_path(root, path)
    def test_link_escape_and_independent_hash(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)/'runtime'
            root.mkdir()
            outside = Path(d)/'outside'
            outside.write_text('foreign library')
            (root/'foreign.so').symlink_to(outside)
            with self.assertRaises(ValueError):
                runtime.inventory(root)
            (root/'foreign.so').unlink()
            file = root/'library.so'
            file.write_text('correct library')
            inventory = runtime.inventory(root)
            file.write_text('tampered library')
            self.assertNotEqual(inventory[0]['sha256'], runtime.sha(file))
    def test_profile_not_in_stage_allowlist(self):
        self.assertNotIn('user', runtime.ALLOWED)
        self.assertNotIn('cache', runtime.ALLOWED)
        self.assertNotIn('.lock', runtime.ALLOWED)
    def test_dictionary_extension_is_pinned_and_copied(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            source = root/'english.oxt'
            source.write_bytes(b'controlled dictionary fixture')
            target_root = root/'runtime'
            target_root.mkdir()
            with self.assertRaisesRegex(ValueError, 'SHA256 mismatch'):
                runtime.install_dictionary_extension(source, target_root)
            expected = runtime.hashlib.sha256(source.read_bytes()).hexdigest()
            original = runtime.DICTIONARY_SHA256
            try:
                runtime.DICTIONARY_SHA256 = expected
                target = runtime.install_dictionary_extension(source, target_root)
                self.assertEqual(target, target_root/runtime.DICTIONARY_RELATIVE_PATH)
                self.assertEqual(target.read_bytes(), source.read_bytes())
            finally:
                runtime.DICTIONARY_SHA256 = original
    def test_dictionary_extension_rejects_symlink(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            source = root/'english.oxt'
            source.write_bytes(b'controlled dictionary fixture')
            link = root/'linked.oxt'
            link.symlink_to(source)
            with self.assertRaisesRegex(ValueError, 'non-symlink'):
                runtime.install_dictionary_extension(link, root/'runtime')
    def test_complete_package_inventory_and_tampering(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root/'runtime').mkdir()
            nested = root/'runtime/manifest.json'
            nested.write_text('real runtime manifest is a package file')
            binary = root/'application'
            binary.write_text('original executable')
            manifest = dict(schema=runtime.SCHEMA, architecture=platform.machine(),
                            files=runtime.inventory(root, ('package-manifest.json',)))
            self.assertIn('runtime/manifest.json', {f['path'] for f in manifest['files']})
            self.assertEqual(runtime.verify_files(root, manifest, ('package-manifest.json',)), 2)
            binary.write_text('tampered executable')
            with self.assertRaisesRegex(ValueError, 'SHA256 mismatch'):
                runtime.verify_files(root, manifest, ('package-manifest.json',))
if __name__ == '__main__':
    unittest.main()
