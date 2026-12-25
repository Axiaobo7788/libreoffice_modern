#!/usr/bin/env python3
"""Safety regressions for package manifest verification, without external binaries."""
import importlib.util
import json
import os
from pathlib import Path
import tempfile
import types
import unittest
import platform
import subprocess
from unittest.mock import patch
spec = importlib.util.spec_from_file_location('runtime_tool', Path(__file__).with_name('runtime-tool.py'))
runtime = importlib.util.module_from_spec(spec)
spec.loader.exec_module(runtime)
class ManifestSafety(unittest.TestCase):
    def test_pinned_kit_manifest_is_never_rewritten_or_waived(self):
        with tempfile.TemporaryDirectory() as directory:
            temporary = Path(directory)
            root = temporary / 'runtime'
            core = 'program/libsofficeapp.so'
            self._create_synthetic_runtime(root, 'synthetic', core)
            manifest = root / 'manifest.json'
            original = json.dumps(dict(schema=runtime.SCHEMA, architecture=platform.machine(),
                                       sourceCommit='synthetic', engineContract={},
                                       files=[{k: entry[k] for k in ('path', 'sha256')}
                                              for entry in runtime.inventory(root)]))
            manifest.write_text(original)
            pin = runtime.sha(manifest)
            (temporary / 'KitPairPin.h').write_text(
                f'inline constexpr char kitManifestPin[] = "{pin}";\n')
            with patch.object(runtime, 'KIT_ROOT', temporary):
                self.assertEqual(runtime.verify(root)['manifestSha256'], pin)
                self.assertEqual(manifest.read_text(), original)
                manifest.write_text(original + '\n')
                with self.assertRaisesRegex(ValueError, 'Kit manifest pin mismatch'):
                    runtime.verify(root, allow_unresolved=True)
                manifest.write_text(original)
                (root / core).write_bytes(b'changed contents')
                with self.assertRaisesRegex(ValueError, 'SHA256 mismatch'):
                    runtime.verify(root, allow_unresolved=True)

    def test_package_loader_audit_never_accepts_host_qt(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'app').write_bytes(b'\x7fELFfixture')
            result = subprocess.CompletedProcess(
                ['ldd'], 0, 'libQt6Core.so.6 => /usr/lib/libQt6Core.so.6 (0x01)\n', '')
            with patch.object(runtime.subprocess, 'run', return_value=result):
                with self.assertRaisesRegex(ValueError, 'Qt dependency outside package'):
                    runtime.application_dependencies(root)

    def _create_synthetic_runtime(self, root, build_id, core_lib):
        (root / 'program').mkdir(parents=True)
        (root / 'share').mkdir(parents=True)
        for rel in ('program/fundamentalrc', 'program/bootstraprc',
                    'program/services.rdb', 'program/types.rdb',
                    'LICENSE', 'NOTICE'):
            (root / rel).write_text(f'fixture {rel}\n')
        (root / 'program/versionrc').write_text(
            f'[Version]\nbuildid={build_id}\n')
        if core_lib is not None:
            (root / core_lib).write_bytes(b'non-elf synthetic core library')

    def _stage_args(self, source, dest, allow_unresolved=False):
        return types.SimpleNamespace(
            source=source,
            dest=dest,
            version='25.8.3.2',
            tag='libreoffice-25.8.3.2',
            provenance='controlled unit-test fixture',
            build_configuration='unit-test synthetic layout',
            allow_unresolved=allow_unresolved,
            dictionary_extension=None,
        )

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
    def test_stage_and_verify_accepts_both_25832_layouts(self):
        cases = (
            ('split', 'f48bd21eb74b0791477f054da186b072e103d642', 'program/libsofficeapp.so'),
            ('merged', '8ca8d55c161d602844f5428fa4b58097424e324e', 'program/libmergedlo.so'),
        )
        for label, build_id, core_lib in cases:
            with self.subTest(layout=label), tempfile.TemporaryDirectory() as d:
                root = Path(d)
                source = root / 'source'
                dest = root / 'staged'
                self._create_synthetic_runtime(source, build_id, core_lib)
                runtime.stage(self._stage_args(source, dest))
                manifest = json.loads((dest / 'manifest.json').read_text())
                self.assertEqual(manifest['sourceCommit'], build_id)
                self.assertIn(core_lib, {f['path'] for f in manifest['files']})
                result = runtime.verify(dest)
                self.assertTrue(result['verified'])
                self.assertTrue(result['dependenciesResolved'])
    def test_stage_rejects_missing_both_core_libraries(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            source = root / 'source'
            dest = root / 'staged'
            self._create_synthetic_runtime(
                source, '8ca8d55c161d602844f5428fa4b58097424e324e', None)
            with self.assertRaisesRegex(
                    ValueError, r'libsofficeapp\.so or program/libmergedlo\.so'):
                runtime.stage(self._stage_args(source, dest))
            self.assertFalse(dest.exists())
    def test_stage_and_verify_reject_wrong_buildid(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            bad_source = root / 'bad-source'
            bad_dest = root / 'bad-staged'
            self._create_synthetic_runtime(
                bad_source, '0' * 40, 'program/libmergedlo.so')
            with self.assertRaisesRegex(ValueError, 'Unsupported LibreOffice Core buildid'):
                runtime.stage(self._stage_args(bad_source, bad_dest))
            self.assertFalse(bad_dest.exists())

            good_source = root / 'good-source'
            good_dest = root / 'good-staged'
            self._create_synthetic_runtime(
                good_source, '8ca8d55c161d602844f5428fa4b58097424e324e',
                'program/libmergedlo.so')
            runtime.stage(self._stage_args(good_source, good_dest))
            manifest_path = good_dest / 'manifest.json'
            manifest = json.loads(manifest_path.read_text())
            manifest['sourceCommit'] = '0' * 40
            manifest_path.write_text(json.dumps(manifest, indent=2) + '\n')
            with self.assertRaisesRegex(ValueError, 'Unsupported runtime sourceCommit'):
                runtime.verify(good_dest)
    def test_verify_rejects_tampered_staged_file(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            source = root / 'source'
            dest = root / 'staged'
            self._create_synthetic_runtime(
                source, '8ca8d55c161d602844f5428fa4b58097424e324e',
                'program/libmergedlo.so')
            runtime.stage(self._stage_args(source, dest))
            (dest / 'program/libmergedlo.so').write_bytes(b'tampered merged library')
            with self.assertRaisesRegex(ValueError, 'SHA256 mismatch'):
                runtime.verify(dest)
    def test_stage_strict_versionrc_buildid_parsing(self):
        valid_merged = '8ca8d55c161d602844f5428fa4b58097424e324e'
        valid_split = 'f48bd21eb74b0791477f054da186b072e103d642'
        # Valid CRLF under [Version] is accepted.
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            source = root / 'crlf-source'
            dest = root / 'crlf-staged'
            self._create_synthetic_runtime(source, valid_merged, 'program/libmergedlo.so')
            (source / 'program/versionrc').write_bytes(
                f'[Version]\r\nbuildid={valid_merged}\r\n'.encode())
            runtime.stage(self._stage_args(source, dest))
            self.assertTrue(runtime.verify(dest)['verified'])

        malformed = {
            'trailing_space': f'[Version]\nbuildid={valid_merged} \n',
            'leading_space_value': f'[Version]\nbuildid= {valid_merged}\n',
            'leading_space_key': f'[Version]\n buildid={valid_merged}\n',
            'trailing_tab': f'[Version]\nbuildid={valid_split}\t\n',
            'duplicate_evil': f'[Version]\nbuildid={valid_merged}\nbuildid={"0" * 40}\n',
            'duplicate_identical': f'[Version]\nbuildid={valid_merged}\nbuildid={valid_merged}\n',
            'spoof_section': f'[SpoofSection]\nbuildid={valid_merged}\n[Version]\nbuildid={"0" * 40}\n',
            'missing_section': f'buildid={valid_merged}\n',
            'uppercase_hex': f'[Version]\nbuildid={valid_merged.upper()}\n',
            'short_prefix': f'[Version]\nbuildid={valid_merged[:8]}\n',
        }
        for case, text in malformed.items():
            with self.subTest(case=case), tempfile.TemporaryDirectory() as d:
                root = Path(d)
                source = root / 'source'
                dest = root / 'staged'
                self._create_synthetic_runtime(source, valid_merged, 'program/libmergedlo.so')
                (source / 'program/versionrc').write_text(text)
                with self.assertRaisesRegex(ValueError, 'Unsupported LibreOffice Core buildid'):
                    runtime.stage(self._stage_args(source, dest))
                self.assertFalse(dest.exists())
    def test_verify_rejects_versionrc_manifest_commit_mismatch(self):
        valid_merged = '8ca8d55c161d602844f5428fa4b58097424e324e'
        valid_split = 'f48bd21eb74b0791477f054da186b072e103d642'
        for case, bad_text in (
            ('unpinned_commit', '[Version]\nbuildid=deadbeefdeadbeefdeadbeefdeadbeefdeadbeef\n'),
            ('other_validated_commit', f'[Version]\nbuildid={valid_split}\n'),
            ('trailing_space', f'[Version]\nbuildid={valid_merged} \n'),
        ):
            with self.subTest(case=case), tempfile.TemporaryDirectory() as d:
                root = Path(d)
                source = root / 'source'
                dest = root / 'staged'
                self._create_synthetic_runtime(source, valid_merged, 'program/libmergedlo.so')
                runtime.stage(self._stage_args(source, dest))
                versionrc = dest / 'program/versionrc'
                versionrc.write_text(bad_text)
                # Update manifest SHA256 to simulate a forged manifest matching modified versionrc.
                manifest_path = dest / 'manifest.json'
                manifest = json.loads(manifest_path.read_text())
                for entry in manifest['files']:
                    if entry['path'] == 'program/versionrc':
                        entry['sha256'] = runtime.sha(versionrc)
                        entry['size'] = versionrc.stat().st_size
                manifest_path.write_text(json.dumps(manifest, indent=2) + '\n')
                with self.assertRaisesRegex(ValueError, 'versionrc buildid mismatch'):
                    runtime.verify(dest)
    def test_verify_files_rejects_file_replaced_by_internal_symlink(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            source = root / 'source'
            dest = root / 'staged'
            self._create_synthetic_runtime(
                source, '8ca8d55c161d602844f5428fa4b58097424e324e',
                'program/libmergedlo.so')
            # Make bootstraprc and fundamentalrc share identical bytes/SHA256.
            shared = 'identical rc bytes\n'
            (source / 'program/fundamentalrc').write_text(shared)
            (source / 'program/bootstraprc').write_text(shared)
            runtime.stage(self._stage_args(source, dest))
            bootstrap = dest / 'program/bootstraprc'
            bootstrap.unlink()
            bootstrap.symlink_to('fundamentalrc')
            with self.assertRaisesRegex(ValueError, 'Unexpected symlink for manifested file'):
                runtime.verify(dest)
    def test_stage_cleans_up_dest_on_escaping_symlink_or_dependency_error(self):
        valid_merged = '8ca8d55c161d602844f5428fa4b58097424e324e'
        # 1. Escaping core library symlink fails before mkdir and leaves no dest.
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            outside = root / 'outside.so'
            outside.write_bytes(b'outside lib')
            source = root / 'source'
            dest = root / 'staged'
            self._create_synthetic_runtime(source, valid_merged, None)
            (source / 'program/libmergedlo.so').symlink_to(outside)
            with self.assertRaisesRegex(ValueError, 'Escaping symlink'):
                runtime.stage(self._stage_args(source, dest))
            self.assertFalse(dest.exists())
        # 2. Escaping non-core symlink caught post-mkdir cleans up dest completely.
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            outside = root / 'outside_extra.so'
            outside.write_bytes(b'outside extra')
            source = root / 'source'
            dest = root / 'staged'
            self._create_synthetic_runtime(source, valid_merged, 'program/libmergedlo.so')
            (source / 'program/extra.so').symlink_to(outside)
            with self.assertRaisesRegex(ValueError, 'Escaping symlink'):
                runtime.stage(self._stage_args(source, dest))
            self.assertFalse(dest.exists())
        # 3. Dependency failure during stage cleans up dest completely.
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            source = root / 'source'
            dest = root / 'staged'
            self._create_synthetic_runtime(source, valid_merged, 'program/libmergedlo.so')
            with patch.object(runtime, 'dependencies',
                              return_value=([], ['libfoo.so: not found'], [])):
                with self.assertRaisesRegex(ValueError, 'not found'):
                    runtime.stage(self._stage_args(source, dest, allow_unresolved=False))
            self.assertFalse(dest.exists())
    def test_allow_unresolved_never_waives_mixed_lo_internal_library(self):
        valid_merged = '8ca8d55c161d602844f5428fa4b58097424e324e'
        real_run = subprocess.run
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            foreign_dir = root / 'foreign_lo'
            foreign_dir.mkdir()
            foreign_sw = foreign_dir / 'libswlo.so'
            foreign_sw.write_bytes(b'\x7fELFfake')

            source = root / 'source'
            dest = root / 'staged'
            self._create_synthetic_runtime(source, valid_merged, 'program/libmergedlo.so')
            (source / 'program/libcallerlo.so').write_bytes(b'\x7fELFsynthetic')

            def fake_run_mixed(cmd, *args, **kwargs):
                if cmd[0] == 'ldd':
                    out = (f'\tlibKF5Optional.so.5 => not found\n'
                           f'\tlibswlo.so => {foreign_sw} (0x00007f0000000000)\n')
                    return subprocess.CompletedProcess(cmd, 0, out, '')
                if cmd[0] == 'readelf':
                    return subprocess.CompletedProcess(cmd, 0, '', '')
                return real_run(cmd, *args, **kwargs)

            with patch.object(runtime.subprocess, 'run', side_effect=fake_run_mixed):
                with self.assertRaisesRegex(ValueError, 'Mixed LO internal library'):
                    runtime.stage(self._stage_args(source, dest, allow_unresolved=True))
            self.assertFalse(dest.exists())

            # Stage cleanly with only an optional host unresolved dependency, then
            # confirm verify(--allow-unresolved) succeeds for unresolved host deps
            # yet STILL rejects Mixed LO internal library.
            def fake_run_unresolved_only(cmd, *args, **kwargs):
                if cmd[0] == 'ldd':
                    in_root = dest / 'program/libmergedlo.so'
                    out = (f'\tlibKF5Optional.so.5 => not found\n'
                           f'\tlibmergedlo.so => {in_root} (0x00007f0000000000)\n')
                    return subprocess.CompletedProcess(cmd, 0, out, '')
                if cmd[0] == 'readelf':
                    return subprocess.CompletedProcess(cmd, 0, '', '')
                return real_run(cmd, *args, **kwargs)

            with patch.object(runtime.subprocess, 'run', side_effect=fake_run_unresolved_only):
                runtime.stage(self._stage_args(source, dest, allow_unresolved=True))
                res = runtime.verify(dest, allow_unresolved=True)
                self.assertTrue(res['verified'])
                self.assertFalse(res['dependenciesResolved'])
                self.assertEqual(len(res['unresolvedDependencies']), 1)
                with self.assertRaisesRegex(ValueError, 'not found'):
                    runtime.verify(dest, allow_unresolved=False)

            with patch.object(runtime.subprocess, 'run', side_effect=fake_run_mixed):
                with self.assertRaisesRegex(ValueError, 'Mixed LO internal library'):
                    runtime.verify(dest, allow_unresolved=True)
    def test_dual_core_shadowing_rejected_by_stage_and_verify(self):
        valid_merged = '8ca8d55c161d602844f5428fa4b58097424e324e'
        valid_split = 'f48bd21eb74b0791477f054da186b072e103d642'
        cases = (
            ('merged_with_dir_soffice', valid_merged, 'program/libmergedlo.so',
             'program/libsofficeapp.so', 'dir', r'incomplete: program/libsofficeapp\.so'),
            ('merged_with_escaping_soffice', valid_merged, 'program/libmergedlo.so',
             'program/libsofficeapp.so', 'escaping', r'Escaping symlink: program/libsofficeapp\.so'),
            ('merged_with_broken_soffice', valid_merged, 'program/libmergedlo.so',
             'program/libsofficeapp.so', 'broken', r'incomplete: program/libsofficeapp\.so'),
            ('merged_with_fifo_soffice', valid_merged, 'program/libmergedlo.so',
             'program/libsofficeapp.so', 'fifo', r'incomplete: program/libsofficeapp\.so'),
            ('split_with_dir_merged', valid_split, 'program/libsofficeapp.so',
             'program/libmergedlo.so', 'dir', r'incomplete: program/libmergedlo\.so'),
            ('split_with_escaping_merged', valid_split, 'program/libsofficeapp.so',
             'program/libmergedlo.so', 'escaping', r'Escaping symlink: program/libmergedlo\.so'),
        )
        for label, build_id, valid_lib, shadow_lib, kind, pattern in cases:
            with self.subTest(case=label), tempfile.TemporaryDirectory() as d:
                root = Path(d)
                outside = root / 'outside_evil.so'
                outside.write_bytes(b'outside evil lib')

                def inject_shadow(base):
                    target = base / shadow_lib
                    if kind == 'dir':
                        target.mkdir()
                    elif kind == 'escaping':
                        target.symlink_to(outside)
                    elif kind == 'broken':
                        target.symlink_to('missing_target.so')
                    elif kind == 'fifo':
                        os.mkfifo(target)

                # 1. stage() must fail closed with zero leftover dest.
                bad_src = root / 'bad-src'
                bad_dest = root / 'bad-dest'
                self._create_synthetic_runtime(bad_src, build_id, valid_lib)
                inject_shadow(bad_src)
                with self.assertRaisesRegex(ValueError, pattern):
                    runtime.stage(self._stage_args(bad_src, bad_dest))
                self.assertFalse(bad_dest.exists())

                # 2. verify() on a validly staged runtime + injected shadow must fail closed.
                good_src = root / 'good-src'
                good_dest = root / 'good-dest'
                self._create_synthetic_runtime(good_src, build_id, valid_lib)
                runtime.stage(self._stage_args(good_src, good_dest))
                inject_shadow(good_dest)
                with self.assertRaisesRegex(ValueError, pattern):
                    runtime.verify(good_dest)
    def test_stage_rejects_top_level_allowed_symlinks_and_special_files(self):
        valid_merged = '8ca8d55c161d602844f5428fa4b58097424e324e'
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            outside_dir = root / 'outside_secret_dir'
            outside_dir.mkdir()
            (outside_dir / 'exfiltrated.txt').write_text('secret\n')
            outside_file = root / 'outside_secret.txt'
            outside_file.write_text('SECRET_OUTSIDE_DATA\n')
            outside_prog = root / 'outside_program'
            outside_prog.mkdir()

            def make_case(name, mutate, pattern):
                with self.subTest(case=name):
                    src = root / f'src-{name}'
                    dest = root / f'dest-{name}'
                    self._create_synthetic_runtime(src, valid_merged, 'program/libmergedlo.so')
                    mutate(src)
                    with self.assertRaisesRegex(ValueError, pattern):
                        runtime.stage(self._stage_args(src, dest))
                    self.assertFalse(dest.exists())

            make_case('escaping_help_dir',
                      lambda s: (s / 'help').symlink_to(outside_dir),
                      r'Escaping symlink: help')
            make_case('escaping_license_html',
                      lambda s: (s / 'LICENSE.html').symlink_to(outside_file),
                      r'Escaping symlink: LICENSE\.html')
            make_case('internal_help_symlink',
                      lambda s: (s / 'help').symlink_to('share'),
                      r'Source incomplete: help')
            make_case('internal_license_html_symlink',
                      lambda s: (s / 'LICENSE.html').symlink_to('LICENSE'),
                      r'Source incomplete: LICENSE\.html')
            def replace_program_with_escaping(s):
                (s / 'program').rename(root / 'moved-program-esc')
                (s / 'program').symlink_to(outside_prog)
            make_case('escaping_program_symlink',
                      replace_program_with_escaping,
                      r'Escaping symlink: program')
            def replace_program_with_internal(s):
                (s / 'program').rename(s / 'real_program')
                (s / 'program').symlink_to('real_program')
            make_case('internal_program_symlink',
                      replace_program_with_internal,
                      r'Source incomplete: program')
            make_case('fifo_credits_fodt',
                      lambda s: os.mkfifo(s / 'CREDITS.fodt'),
                      r'Source incomplete: CREDITS\.fodt')
    def test_verify_rejects_boolean_schema(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            source = root / 'source'
            dest = root / 'staged'
            self._create_synthetic_runtime(
                source, '8ca8d55c161d602844f5428fa4b58097424e324e',
                'program/libmergedlo.so')
            runtime.stage(self._stage_args(source, dest))
            manifest_path = dest / 'manifest.json'
            manifest = json.loads(manifest_path.read_text())
            manifest['schema'] = True
            manifest_path.write_text(json.dumps(manifest, indent=2) + '\n')
            with self.assertRaisesRegex(ValueError, 'Manifest schema/architecture incompatible'):
                runtime.verify(dest)
    def test_dependencies_rejects_foreign_aliased_soname_and_missing_abs_needed(self):
        valid_merged = '8ca8d55c161d602844f5428fa4b58097424e324e'
        real_run = subprocess.run
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            foreign_dir = root / 'foreign_lo'
            foreign_dir.mkdir()
            foreign_sw = foreign_dir / 'libswlo.so'
            foreign_sw.write_bytes(b'\x7fELFfake')
            foreign_alias = foreign_dir / 'libforeignalias.so'
            foreign_alias.symlink_to(foreign_sw)

            source = root / 'source'
            dest = root / 'staged'
            self._create_synthetic_runtime(source, valid_merged, 'program/libmergedlo.so')
            (source / 'program/libcallerlo.so').write_bytes(b'\x7fELFsynthetic')

            def fake_run_alias(cmd, *args, **kwargs):
                if cmd[0] == 'ldd':
                    out = f'\tlibforeignalias.so => {foreign_alias} (0x00007f0000000000)\n'
                    return subprocess.CompletedProcess(cmd, 0, out, '')
                if cmd[0] == 'readelf':
                    return subprocess.CompletedProcess(cmd, 0, '', '')
                return real_run(cmd, *args, **kwargs)

            with patch.object(runtime.subprocess, 'run', side_effect=fake_run_alias):
                with self.assertRaisesRegex(ValueError, 'Mixed LO internal library'):
                    runtime.stage(self._stage_args(source, dest, allow_unresolved=True))
            self.assertFalse(dest.exists())

            # Stage cleanly, then verify both aliased SONAME rejection and
            # strict fail-closed handling of missing absolute-path DT_NEEDED.
            def fake_run_clean(cmd, *args, **kwargs):
                if cmd[0] == 'ldd':
                    in_root = dest / 'program/libmergedlo.so'
                    return subprocess.CompletedProcess(
                        cmd, 0, f'\tlibmergedlo.so => {in_root} (0x00007f0000000000)\n', '')
                if cmd[0] == 'readelf':
                    return subprocess.CompletedProcess(cmd, 0, '', '')
                return real_run(cmd, *args, **kwargs)

            with patch.object(runtime.subprocess, 'run', side_effect=fake_run_clean):
                runtime.stage(self._stage_args(source, dest))

            with patch.object(runtime.subprocess, 'run', side_effect=fake_run_alias):
                with self.assertRaisesRegex(ValueError, 'Mixed LO internal library'):
                    runtime.verify(dest, allow_unresolved=True)

            def fake_run_missing_abs(cmd, *args, **kwargs):
                if cmd[0] == 'ldd':
                    return subprocess.CompletedProcess(
                        cmd, 0, '\t/foreign/libmergedlo.so => not found\n', '')
                if cmd[0] == 'readelf':
                    return subprocess.CompletedProcess(cmd, 0, '', '')
                return real_run(cmd, *args, **kwargs)

            with patch.object(runtime.subprocess, 'run', side_effect=fake_run_missing_abs):
                _, unresolved_errors, mixed_errors = runtime.dependencies(dest)
                self.assertEqual(len(unresolved_errors), 1)
                self.assertEqual(mixed_errors, [])
                with self.assertRaisesRegex(ValueError, 'not found'):
                    runtime.verify(dest, allow_unresolved=False)
    def test_internal_core_symlink_rejected_by_stage_and_verify(self):
        valid_merged = '8ca8d55c161d602844f5428fa4b58097424e324e'
        cases = (
            ('dual_core_share_symlink', 'program/libmergedlo.so',
             'program/libsofficeapp.so', '../share/evil.so'),
            ('single_core_share_symlink', None,
             'program/libmergedlo.so', '../share/evil.so'),
            ('dual_core_sibling_fundamentalrc', 'program/libmergedlo.so',
             'program/libsofficeapp.so', 'fundamentalrc'),
        )
        for label, base_core, sym_core, target in cases:
            with self.subTest(case=label), tempfile.TemporaryDirectory() as d:
                root = Path(d)
                bad_src = root / 'bad-src'
                bad_dest = root / 'bad-dest'
                self._create_synthetic_runtime(bad_src, valid_merged, base_core)
                (bad_src / 'share/evil.so').write_bytes(b'\x7fELFsynthetic evil')
                (bad_src / sym_core).symlink_to(target)
                with self.assertRaisesRegex(ValueError, f'Source incomplete: {sym_core}'):
                    runtime.stage(self._stage_args(bad_src, bad_dest))
                self.assertFalse(bad_dest.exists())

                # Even a manually crafted manifest listing the internal core symlink
                # must be rejected by verify().
                forged = root / 'forged'
                self._create_synthetic_runtime(forged, valid_merged, base_core)
                (forged / 'share/evil.so').write_bytes(b'\x7fELFsynthetic evil')
                (forged / sym_core).symlink_to(target)
                manifest = dict(
                    schema=runtime.SCHEMA,
                    version='25.8.3.2',
                    sourceCommit=valid_merged,
                    architecture=platform.machine(),
                    cleanCIArtifact=False,
                    files=runtime.inventory(forged),
                )
                (forged / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
                with self.assertRaisesRegex(ValueError, f'Runtime incomplete: {sym_core}'):
                    runtime.verify(forged)
    def test_dependencies_audits_program_symlink_outside_program_and_preserves_sibling(self):
        valid_merged = '8ca8d55c161d602844f5428fa4b58097424e324e'
        real_run = subprocess.run
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            foreign_dir = root / 'foreign_lo'
            foreign_dir.mkdir()
            foreign_sw = foreign_dir / 'libswlo.so'
            foreign_sw.write_bytes(b'\x7fELFfake')

            # 1. Non-core symlink program/libpluginlo.so -> ../share/evil_mixed.so
            # and multi-hop program/libhop.so -> hop1.so -> ../share/evil_mixed.so
            # MUST be audited by dependencies() and rejected when linking foreign LO.
            for label, make_links in (
                ('direct_share_symlink',
                 lambda s: (s / 'program/libpluginlo.so').symlink_to('../share/evil_mixed.so')),
                ('multi_hop_share_symlink',
                 lambda s: (
                     (s / 'program/hop1.so').symlink_to('../share/evil_mixed.so'),
                     (s / 'program/libhop.so').symlink_to('hop1.so'),
                 )),
            ):
                with self.subTest(case=label):
                    source = root / f'src-{label}'
                    dest = root / f'dest-{label}'
                    self._create_synthetic_runtime(source, valid_merged, 'program/libmergedlo.so')
                    (source / 'share/evil_mixed.so').write_bytes(b'\x7fELFevil_mixed')
                    make_links(source)

                    audited_paths = []
                    def fake_run_evil(cmd, *args, **kwargs):
                        if cmd[0] == 'ldd':
                            audited_paths.append(Path(cmd[1]).name)
                            if Path(cmd[1]).name == 'evil_mixed.so':
                                out = f'\tlibswlo.so => {foreign_sw} (0x00007f0000000000)\n'
                            else:
                                out = '\tlibc.so.6 => /lib/x86_64-linux-gnu/libc.so.6 (0x00007f0000000000)\n'
                            return subprocess.CompletedProcess(cmd, 0, out, '')
                        if cmd[0] == 'readelf':
                            return subprocess.CompletedProcess(cmd, 0, '', '')
                        return real_run(cmd, *args, **kwargs)

                    with patch.object(runtime.subprocess, 'run', side_effect=fake_run_evil):
                        with self.assertRaisesRegex(ValueError, 'Mixed LO internal library'):
                            runtime.stage(self._stage_args(source, dest, allow_unresolved=True))
                    self.assertFalse(dest.exists())
                    self.assertIn('evil_mixed.so', audited_paths)

            # 2. Valid sibling symlink inside program/ is NOT double-counted while
            # its regular sibling ELF target IS audited once.
            sib_src = root / 'src-sibling'
            sib_dest = root / 'dest-sibling'
            self._create_synthetic_runtime(sib_src, valid_merged, 'program/libmergedlo.so')
            (sib_src / 'program/libreal.so.1').write_bytes(b'\x7fELFreal')
            (sib_src / 'program/libreal.so').symlink_to('libreal.so.1')

            ldd_calls = []
            def fake_run_clean(cmd, *args, **kwargs):
                if cmd[0] == 'ldd':
                    ldd_calls.append(Path(cmd[1]).name)
                    return subprocess.CompletedProcess(
                        cmd, 0, '\tlibc.so.6 => /lib/x86_64-linux-gnu/libc.so.6 (0x00007f0000000000)\n', '')
                if cmd[0] == 'readelf':
                    return subprocess.CompletedProcess(cmd, 0, '', '')
                return real_run(cmd, *args, **kwargs)

            with patch.object(runtime.subprocess, 'run', side_effect=fake_run_clean):
                runtime.stage(self._stage_args(sib_src, sib_dest))
                ldd_calls.clear()
                res = runtime.verify(sib_dest)
            self.assertTrue(res['verified'])
            self.assertEqual(res['dependenciesChecked'], 1)
            self.assertEqual(ldd_calls, ['libreal.so.1'])
    def test_special_files_fifo_rejected_by_stage_and_verify_without_hang(self):
        valid_merged = '8ca8d55c161d602844f5428fa4b58097424e324e'
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            # 1. FIFO in source/help/ must fail stage() immediately with zero leftover dest.
            src_fifo = root / 'src-fifo'
            dest_fifo = root / 'dest-fifo'
            self._create_synthetic_runtime(src_fifo, valid_merged, 'program/libmergedlo.so')
            (src_fifo / 'help').mkdir()
            os.mkfifo(src_fifo / 'help/evil_fifo')
            with self.assertRaisesRegex(ValueError, 'Unsupported file type'):
                runtime.stage(self._stage_args(src_fifo, dest_fifo))
            self.assertFalse(dest_fifo.exists())

            # 2. Post-stage FIFO in help/ or program/ must fail verify() immediately.
            good_src = root / 'good-src'
            good_dest = root / 'good-dest'
            self._create_synthetic_runtime(good_src, valid_merged, 'program/libmergedlo.so')
            (good_src / 'help').mkdir()
            (good_src / 'help/index.txt').write_text('help\n')
            runtime.stage(self._stage_args(good_src, good_dest))

            for rel in ('help/evil_fifo', 'program/evil_fifo'):
                fifo = good_dest / rel
                os.mkfifo(fifo)
                try:
                    with self.assertRaisesRegex(ValueError, f'Unsupported file type: {rel}'):
                        runtime.verify(good_dest)
                finally:
                    fifo.unlink()

            # 3. Symlink-to-FIFO must fail verify() immediately without blocking on open().
            target_fifo = good_dest / 'help/target_fifo'
            sym_fifo = good_dest / 'help/sym_to_fifo'
            os.mkfifo(target_fifo)
            sym_fifo.symlink_to('target_fifo')
            try:
                with self.assertRaisesRegex(ValueError, r'Unsupported symlink target: help/sym_to_fifo'):
                    runtime.verify(good_dest)
            finally:
                sym_fifo.unlink()
                target_fifo.unlink()
    def test_verify_and_verify_package_reject_symlink_root_manifests(self):
        valid_merged = '8ca8d55c161d602844f5428fa4b58097424e324e'
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            source = root / 'source'
            dest = root / 'staged'
            self._create_synthetic_runtime(source, valid_merged, 'program/libmergedlo.so')
            runtime.stage(self._stage_args(source, dest))

            outside_manifest = root / 'outside-manifest.json'
            outside_manifest.write_bytes((dest / 'manifest.json').read_bytes())
            (dest / 'manifest.json').unlink()
            (dest / 'manifest.json').symlink_to(outside_manifest)
            with self.assertRaisesRegex(ValueError, 'Runtime manifest cannot be a symlink'):
                runtime.verify(dest)

            # Package manifest symlink check in verify_package().
            pkg = root / 'pkg'
            pkg.mkdir()
            (pkg / 'hello.txt').write_text('hello\n')
            pkg_manifest = dict(
                schema=runtime.SCHEMA,
                architecture=platform.machine(),
                files=runtime.inventory(pkg, ('package-manifest.json',)),
            )
            outside_pkg_manifest = root / 'outside-package-manifest.json'
            outside_pkg_manifest.write_text(json.dumps(pkg_manifest, indent=2) + '\n')
            (pkg / 'package-manifest.json').symlink_to(outside_pkg_manifest)
            with self.assertRaisesRegex(ValueError, 'Package manifest cannot be a symlink'):
                runtime.verify_package(pkg)
    def test_safe_path_symlink_loop_raises_value_error(self):
        valid_merged = '8ca8d55c161d602844f5428fa4b58097424e324e'
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / 'loop').symlink_to('loop')
            with self.assertRaisesRegex(ValueError, 'Symlink loop: loop'):
                runtime.safe_path(root, 'loop')
            (root / 'missing').symlink_to('absent')
            with self.assertRaisesRegex(ValueError,
                                        'Unresolvable manifest path: missing'):
                runtime.safe_path(root, 'missing')

            src = root / 'src-loop'
            dest = root / 'dest-loop'
            self._create_synthetic_runtime(src, valid_merged, 'program/libmergedlo.so')
            (src / 'help').mkdir()
            (src / 'help/loop').symlink_to('loop')
            with self.assertRaisesRegex(ValueError, 'Symlink loop: help/loop'):
                runtime.stage(self._stage_args(src, dest))
            self.assertFalse(dest.exists())
    def test_internal_regex_matches_merged_and_split_libraries(self):
        for name in ('libmergedlo.so', 'libsofficeapp.so', 'libuno_sal.so.3', 'libvclplug_svplo.so'):
            self.assertIsNotNone(runtime.INTERNAL.search(name), name)
        for name in ('libQt6Core.so.6', 'libc.so.6', 'libssl.so.3'):
            self.assertIsNone(runtime.INTERNAL.search(name), name)
if __name__ == '__main__':
    unittest.main()
