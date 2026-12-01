#!/usr/bin/env python3
"""Pinned icon identity, selector boundaries and fail-closed extraction; no runtime needed."""
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

spec = importlib.util.spec_from_file_location('icons', Path(__file__).with_name('extract-classic-icons.py'))
icons = importlib.util.module_from_spec(spec); spec.loader.exec_module(icons)
ROOT = icons.ROOT


class IconTests(unittest.TestCase):
    def test_start_center_writer_fallback_image(self):
        hashes = {
            'light': 'c18bce0e0b5a9924f98d082888e315edc117f68dbae6462edf07306afe071cf3',
            'dark': 'a80071c8b564a7163d8fdccd89b9e64348689dcec3888cdf3e18efbc31db3204',
        }
        for mode, digest in hashes.items():
            with self.subTest(mode=mode):
                path = ROOT / f'qml/assets/classic/colibre/{mode}/start-writer128.png'
                self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(), digest)

    def test_start_center_launcher_icons(self):
        hashes = {
            ('light', 'start-open-file.png'): '4e13fd37acf02a6dd7cdef97598b36b987529cd6da6d286658d535b96ad96ec0',
            ('dark', 'start-open-file.png'): '871f26c6002fbeececa967fe504414edc20d4682ff7630e23aec2216e3c4e8ef',
            ('light', 'start-new-writer.png'): '946f9b302cdb2cf65a73c6f5e804704761f84341210b5d53ecdcfa585ac5f066',
            ('dark', 'start-new-writer.png'): '22816be748cdaf86a8aed8ae07e587ef09492de59422ceb10b34c0e6b01eb48c',
        }
        for (mode, name), digest in hashes.items():
            with self.subTest(mode=mode, name=name):
                path = ROOT / 'qml/assets/classic/colibre' / mode / name
                self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(), digest)

    def test_alias_chain(self):
        self.assertEqual(icons.resolve_alias('a', {'a': 'b', 'b': 'c'}), ('c', ['a', 'b']))

    def test_alias_cycle_rejected(self):
        with self.assertRaisesRegex(ValueError, 'cycle'):
            icons.resolve_alias('a', {'a': 'b', 'b': 'a'})

    def test_both_inventories_and_generated_mapping(self):
        source = (ROOT / 'qml/ClassicReference.js').read_text().split('var data = ', 1)[1].strip().removesuffix(';')
        layout = json.loads(source)
        mapping_text = (ROOT / 'qml/ClassicIcons.js').read_text()
        for region, variable, visible_count, inventory_count, name in (
                ('standard', 'standard', 32, 33, 'classic-icon-sources.json'),
                ('format', 'formatting', 25, 25, 'classic-format-icon-sources.json'),
                ('changes', 'changes', 16, 16, 'classic-changes-icon-sources.json'),
                ('frame', 'frame', 12, 12, 'classic-frame-icon-sources.json'),
                ('table', 'table', 17, 17, 'classic-table-icon-sources.json')):
            manifest = json.loads((ROOT / 'docs/ui' / name).read_text())
            self.assertEqual(manifest['tag'], icons.TAG)
            self.assertIn(manifest['runtimeBuild'], icons.VALIDATED_BUILDS)
            self.assertEqual(manifest['logicalIconSize'], 16)
            entries_in_scope = layout[region]
            if region == 'frame':
                entries_in_scope = [e for e in entries_in_scope
                                    if e['uno'] in layout['frameDockCommands']]
            if region == 'table':
                entries_in_scope = [e for e in entries_in_scope
                                    if e['uno'] in layout['tableDockCommands']]
            visible = {e['uno'] for e in entries_in_scope if e['visible'] and
                       not e.get('separator') and e['uno'] not in icons.FIELDS}
            entries = visible | icons.DEFAULT_HIDDEN_ICONS[region]
            if region == 'format':
                entries |= set(icons.FORMAT_SIDEBAR_ICONS)
            self.assertEqual(len(manifest['icons']), 2 * len(entries))
            mapping = json.loads(re.search('var ' + variable + r' = (\{.*?\});', mapping_text, re.S)[1])
            self.assertEqual(set(mapping), entries)
            self.assertEqual(len(visible), visible_count)
            self.assertEqual(
                len(entries),
                inventory_count + (len(icons.FORMAT_SIDEBAR_ICONS)
                                   if region == 'format' else 0))
            self.assertEqual({(e['uno'], e['mode']) for e in manifest['icons']},
                             {(uno, mode) for uno in entries for mode in ('light', 'dark')})
            for e in manifest['icons']:
                path = (ROOT / e['asset']).resolve()
                self.assertTrue(path.is_relative_to(ROOT))
                self.assertEqual(path.name, mapping[e['uno']] + '.svg')
                self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(), e['sha256'])

        manifest = json.loads(
            (ROOT / 'docs/ui/classic-sidebar-icon-sources.json').read_text())
        self.assertEqual(manifest['tag'], icons.TAG)
        self.assertIn(manifest['runtimeBuild'], icons.VALIDATED_BUILDS)
        self.assertEqual(manifest['logicalIconSize'], 18)
        self.assertEqual(len(manifest['icons']), 22)
        sidebar_text = (ROOT / 'qml/ClassicSidebar.js').read_text()
        options = manifest['panelMoreOptions']
        self.assertEqual(options['logicalIconSize'], 11)
        self.assertIn('var panelOptionsIcon = "sidebar-more-options";', sidebar_text)
        self.assertEqual([item['mode'] for item in options['icons']], ['light', 'dark'])
        for item in options['icons']:
            self.assertEqual(item['requested'], 'sfx2/res/symphony/morebutton.png')
            self.assertEqual(hashlib.sha256((ROOT / item['asset']).read_bytes()).hexdigest(),
                             item['sha256'])
        decks = json.loads(re.search(r'var decks = (\[.*?\]);',
                                     sidebar_text, re.S)[1])
        self.assertEqual(
            [deck['id'] for deck in decks],
            [deck[0] for deck in icons.SIDEBAR_DECKS])
        self.assertEqual(
            [deck['orderIndex'] for deck in decks],
            [deck[2] for deck in icons.SIDEBAR_DECKS])
        assets = {
            entry['asset']: entry['sha256'] for entry in manifest['icons']}
        self.assertEqual(len(assets), 22)
        for asset, expected_hash in assets.items():
            path = (ROOT / asset).resolve()
            self.assertTrue(path.is_relative_to(ROOT))
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(),
                             expected_hash)

        family_manifest = json.loads(
            (ROOT / 'docs/ui/classic-style-family-icon-sources.json').read_text())
        self.assertEqual(family_manifest['tag'], icons.TAG)
        self.assertIn(family_manifest['runtimeBuild'], icons.VALIDATED_BUILDS)
        self.assertEqual(family_manifest['logicalIconSize'], 16)
        self.assertEqual(len(family_manifest['icons']), 12)
        families = json.loads(re.search(r'var styleFamilies = (\[.*\]);',
                                        sidebar_text, re.S)[1])
        self.assertEqual([family['id'] for family in families],
                         [family[0] for family in icons.STYLE_FAMILIES])
        self.assertEqual([family['familyId'] for family in families],
                         [family[2] for family in icons.STYLE_FAMILIES])
        self.assertEqual(
            {(entry['id'], entry['mode'])
             for entry in family_manifest['icons']},
            {(family[0], mode) for family in icons.STYLE_FAMILIES
             for mode in ('light', 'dark')})
        for entry in family_manifest['icons']:
            path = (ROOT / entry['asset']).resolve()
            self.assertTrue(path.is_relative_to(ROOT))
            expected = next(family['icon'] for family in families
                            if family['id'] == entry['id'])
            self.assertEqual(path.name, expected + '.svg')
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(),
                             entry['sha256'])

        status_manifest = json.loads(
            (ROOT / 'docs/ui/classic-status-icon-sources.json').read_text())
        self.assertEqual(status_manifest['tag'], icons.TAG)
        self.assertIn(status_manifest['runtimeBuild'], icons.VALIDATED_BUILDS)
        self.assertEqual(status_manifest['logicalIconSize'], 16)
        self.assertEqual(status_manifest['region'],
                         'writer-statusbar-modified')
        standard_manifest = json.loads(
            (ROOT / 'docs/ui/classic-icon-sources.json').read_text())
        if status_manifest['runtimeBuild'] == standard_manifest['runtimeBuild']:
            self.assertEqual(status_manifest['packs'], {
                mode: {
                    'file': pack['file'],
                    'sha256': pack['sha256'],
                }
                for mode, pack in standard_manifest['packs'].items()
            })
        else:
            self.assertEqual(set(status_manifest['packs']), {'light', 'dark'})
            for mode in ('light', 'dark'):
                self.assertEqual(set(status_manifest['packs'][mode]),
                                 {'file', 'sha256'})
                self.assertEqual(status_manifest['packs'][mode]['file'],
                                 standard_manifest['packs'][mode]['file'])
                self.assertRegex(status_manifest['packs'][mode]['sha256'],
                                 r'^[0-9a-f]{64}$')
        self.assertEqual(
            {(entry['state'], entry['mode'])
             for entry in status_manifest['icons']},
            {(state, mode) for state in ('no', 'yes', 'feedback')
             for mode in ('light', 'dark')})
        for entry in status_manifest['icons']:
            path = (ROOT / entry['asset']).resolve()
            self.assertTrue(path.is_relative_to(ROOT))
            self.assertEqual(path.name,
                             'doc_modified_' + entry['state'] + '.svg')
            self.assertEqual(path.parent.name, entry['mode'])
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(),
                             entry['sha256'])

        layout_manifest = json.loads((
            ROOT / 'docs/ui/classic-view-layout-icon-sources.json').read_text())
        self.assertEqual(layout_manifest['tag'], icons.TAG)
        self.assertIn(layout_manifest['runtimeBuild'], icons.VALIDATED_BUILDS)
        self.assertEqual(layout_manifest['region'],
                         'writer-statusbar-view-layout')
        self.assertEqual(layout_manifest['logicalIconSize'], 16)
        self.assertEqual(len(layout_manifest['icons']), 12)
        self.assertEqual(
            {(entry['state'], entry['mode'])
             for entry in layout_manifest['icons']},
            {(state, mode) for state, _name in icons.VIEW_LAYOUT_ICONS
             for mode in ('light', 'dark')})
        for entry in layout_manifest['icons']:
            path = (ROOT / entry['asset']).resolve()
            self.assertTrue(path.is_relative_to(ROOT))
            self.assertEqual(path.parent.name, entry['mode'])
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(),
                             entry['sha256'])

        selection_manifest = json.loads((
            ROOT / 'docs/ui/classic-selection-mode-icon-sources.json').read_text())
        self.assertEqual(selection_manifest['tag'], icons.TAG)
        self.assertIn(selection_manifest['runtimeBuild'], icons.VALIDATED_BUILDS)
        self.assertEqual(selection_manifest['region'],
                         'writer-statusbar-selection-mode')
        self.assertEqual(selection_manifest['logicalIconSize'], 16)
        self.assertEqual(len(selection_manifest['icons']), 8)
        self.assertEqual(
            {(entry['state'], entry['mode'])
             for entry in selection_manifest['icons']},
            {(state, mode) for state, _name in icons.SELECTION_MODE_ICONS
             for mode in ('light', 'dark')})
        for entry in selection_manifest['icons']:
            path = (ROOT / entry['asset']).resolve()
            self.assertTrue(path.is_relative_to(ROOT))
            self.assertEqual(path.parent.name, entry['mode'])
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(),
                             entry['sha256'])

        shell_manifest = json.loads((
            ROOT / 'docs/ui/classic-shell-icon-sources.json').read_text())
        self.assertEqual(shell_manifest['tag'], icons.TAG)
        self.assertIn(shell_manifest['runtimeBuild'], icons.VALIDATED_BUILDS)
        self.assertEqual(shell_manifest['region'], 'writer-classic-shell')
        self.assertEqual(shell_manifest['logicalIconSize'], 16)
        self.assertEqual(
            {(entry['uno'], entry['mode'])
             for entry in shell_manifest['icons']},
            {(uno, mode) for uno, _title, _requested in icons.SHELL_ICONS
             for mode in ('light', 'dark')})
        shell_mapping = json.loads(re.search(
            r'var shell = (\{.*?\});', mapping_text, re.S)[1])
        self.assertEqual(set(shell_mapping),
                         {uno for uno, _title, _requested in icons.SHELL_ICONS})
        for entry in shell_manifest['icons']:
            path = (ROOT / entry['asset']).resolve()
            self.assertTrue(path.is_relative_to(ROOT))
            self.assertEqual(path.parent.name, entry['mode'])
            self.assertEqual(path.name,
                             shell_mapping[entry['uno']] + '.svg')
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(),
                             entry['sha256'])

    def test_missing_pack_member_writes_nothing(self):
        # A valid build identity is insufficient if even the last icon is absent.
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); (root / 'qml').mkdir()
            source = ROOT / 'qml/ClassicReference.js'
            (root / 'qml/ClassicReference.js').write_bytes(source.read_bytes())
            runtime = root / 'runtime'
            (runtime / 'program').mkdir(parents=True)
            (runtime / 'program/versionrc').write_text('[Version]\nbuildid=' + icons.BUILD + '\n')
            (runtime / 'share/config').mkdir(parents=True)
            layout = json.loads(source.read_text().split('var data = ', 1)[1].strip().removesuffix(';'))
            names = {e['uno'].split(':')[1].lower() for region in ('standard', 'format', 'changes')
                     for e in layout[region] if e['visible'] and not e.get('separator') and e['uno'] not in icons.FIELDS}
            for theme in ('colibre_svg', 'colibre_dark_svg'):
                with zipfile.ZipFile(runtime / f'share/config/images_{theme}.zip', 'w') as z:
                    z.writestr('links.txt', '')
                    for name in names:
                        if theme == 'colibre_dark_svg' and name == 'pararighttoleft': continue
                        z.writestr(f'cmd/sc_{name}.svg', '<svg/>')
            with patch.object(icons, 'ROOT', root), patch.object(sys, 'argv', ['extract', str(runtime)]):
                with self.assertRaises(KeyError): icons.main()
            self.assertFalse((root / 'qml/assets').exists())
            self.assertFalse((root / 'docs').exists())
            self.assertFalse((root / 'qml/ClassicIcons.js').exists())

    def test_accepts_release_build_and_rejects_unpinned_build(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'qml').mkdir()
            source = ROOT / 'qml/ClassicReference.js'
            (root / 'qml/ClassicReference.js').write_bytes(source.read_bytes())
            runtime = root / 'runtime'
            (runtime / 'program').mkdir(parents=True)

            (runtime / 'program/versionrc').write_text(
                f'[Version]\nbuildid={icons.RELEASE_BUILD}\n')
            with patch.object(icons, 'ROOT', root), patch.object(sys, 'argv', ['extract', str(runtime)]):
                with self.assertRaises(FileNotFoundError) as exc:
                    icons.main()
            self.assertIn('images_colibre_svg.zip', str(exc.exception))
            self.assertFalse((root / 'qml/assets').exists())
            self.assertFalse((root / 'docs').exists())

            rejected_versionrc = {
                'unpinned': f'[Version]\nbuildid={"0" * 40}\n',
                'trailing_space': f'[Version]\nbuildid={icons.RELEASE_BUILD} \n',
                'leading_space_value': f'[Version]\nbuildid= {icons.RELEASE_BUILD}\n',
                'leading_space_key': f'[Version]\n buildid={icons.RELEASE_BUILD}\n',
                'trailing_tab': f'[Version]\nbuildid={icons.BUILD}\t\n',
                'duplicate_buildid': f'[Version]\nbuildid={icons.RELEASE_BUILD}\nbuildid={"0" * 40}\n',
                'spoof_section': f'[SpoofSection]\nbuildid={icons.RELEASE_BUILD}\n[Version]\nbuildid={"0" * 40}\n',
                'missing_section': f'buildid={icons.RELEASE_BUILD}\n',
                'uppercase_hex': f'[Version]\nbuildid={icons.RELEASE_BUILD.upper()}\n',
                'short_prefix': f'[Version]\nbuildid={icons.RELEASE_BUILD[:8]}\n',
            }
            for case, text in rejected_versionrc.items():
                with self.subTest(case=case):
                    (runtime / 'program/versionrc').write_text(text)
                    with patch.object(icons, 'ROOT', root), patch.object(sys, 'argv', ['extract', str(runtime)]):
                        with self.assertRaises(SystemExit) as ctx:
                            icons.main()
                        self.assertNotEqual(ctx.exception.code, 0)
                    self.assertFalse((root / 'qml/assets').exists())
                    self.assertFalse((root / 'docs').exists())


if __name__ == '__main__':
    unittest.main()
