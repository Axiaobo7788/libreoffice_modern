#!/usr/bin/env python3
"""Planner regressions + committed-history replay; no Core/GUI execution."""
import importlib.util
import json
import re
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('validation_plan', Path(__file__).with_name('validation-plan.py'))
planner = importlib.util.module_from_spec(spec)
spec.loader.exec_module(planner)


class VisualQualificationClassificationTests(unittest.TestCase):
    def test_only_known_external_capture_tools_are_classified(self):
        self.assertEqual(planner.VISUAL_QUALIFICATION_TOOLS, {
            'scripts/ui/capture-lo-classic.py',
            'scripts/ui/compare-classic-captures.py',
        })
        self.assertNotIn('scripts/ui/unknown.py', planner.VISUAL_QUALIFICATION_TOOLS)

# Immutable historical changes, not expected-current HEADs.
HISTORY = (
    ('Strikeout', 'c0d871e7471caf542484b6d3d18238c24d76a865', 'FEATURE', 'MEDIUM', 'classicStrikeoutWorkflow'),
    ('Superscript/Subscript', '7aa12842a21e884e642ff0f70733b90364c332f6', 'FEATURE', 'MEDIUM', 'classicEscapementWorkflow'),
    ('CJK tests', '50c99e3cd4aa79de4101ba75f0e670f8bf9c50d9', 'TASK', 'MEDIUM', 'classicMixedScriptFontSelectors'),
    ('Profile protection', 'b9a4919', 'MILESTONE_OR_HIGH_RISK', 'HIGH', None),
    ('Save ownership', '9a51fdbdc054d91bb7c801d636fb6b9728e643e5', 'MILESTONE_OR_HIGH_RISK', 'HIGH', None),
    ('Docs checkpoint', '515fcfbcfd84ad3429aac5df82141827a9f435e9', 'TASK', 'LOW', None),
)


def replay():
    rows = []
    for title, commit, gate, risk, ui in HISTORY:
        head = planner.git(ROOT, 'rev-parse', commit).decode().strip()
        plan = planner.plan(ROOT, head + '^', head)
        required = {item['target']: item['functions'] for item in plan['requiredTests']}
        missing = plan['gate'] != gate or plan['risk'] != risk
        if ui:
            missing |= ui not in required.get('design-lab-tests', [])
        over = gate != planner.GATES[-1] and 'full Design Lab DPR matrix' not in plan['notRequired']
        if risk == 'HIGH':
            missing |= not {'logic-hardening-tests', 'foundation-tests', 'validation-tests'} <= required.keys()
        if title == 'Docs checkpoint':
            missing |= bool(plan['buildTargets'] or required)
        rows.append({'historicalChange': title, 'commit': head, 'expectedGate': gate,
                     'plannerGate': plan['gate'], 'missing': bool(missing), 'overTesting': bool(over),
                     'judgement': 'FAIL' if missing or over else 'PASS', 'plan': plan})
    return rows


class PlannerTests(unittest.TestCase):
    def test_retrospective(self):
        for row in replay():
            with self.subTest(change=row['historicalChange']):
                self.assertEqual(row['judgement'], 'PASS', row['plan'])
                smoke = any('scripts/agent/run-core-smoke.py' in command for command in row['plan']['commands'])
                self.assertEqual(smoke, row['expectedGate'] == 'FEATURE')

    def test_registry_shared_change_cannot_be_local(self):
        text = (ROOT/'commands/CommandRegistry.cpp').read_text()
        self.assertFalse(planner.local_registry(text, text.replace('m_session->ready()', 'true', 1)))
        self.assertFalse(planner.local_registry(text, text + '\n// unreviewed shared logic\n'))
        self.assertFalse(planner.local_registry(text, text.replace('.uno:Strikeout', '.uno:Save')))
        parent=planner.read_at(ROOT,'c0d871e^','commands/CommandRegistry.cpp')
        added=planner.read_at(ROOT,'c0d871e','commands/CommandRegistry.cpp')
        self.assertFalse(planner.local_registry(parent, added.replace('.uno:Strikeout', '.uno:Save')))

    def test_reference_structure_not_just_extension(self):
        text = (ROOT/'qml/ClassicReference.js').read_text()
        self.assertTrue(planner.reference_mapping_only(text, text.replace('"registryId":"writer.bold"', '"registryId":""', 1)))
        self.assertFalse(planner.reference_mapping_only(text, text.replace('"visible":true', '"visible":false', 1)))
        self.assertFalse(planner.reference_mapping_only(text, 'evil();\n' + text))

    def test_theme_geometry_not_labels(self):
        text = (ROOT/'qml/components/LmTheme.qml').read_text()
        self.assertTrue(planner.theme_labels_only(text, text.replace('"加粗"', '"Bold"')))
        self.assertFalse(planner.theme_labels_only(text, text + '\nproperty int width: 10\n'))
        geometry = '\nfunction geometry(s) { switch(s) { case "width": return "40"; } }'
        self.assertFalse(planner.theme_labels_only(text + geometry, text + geometry.replace('"40"', '"50"')))

    def test_timeout_cannot_relax_registration_or_shorten_deadline(self):
        text = (ROOT/'tests/CMakeLists.txt').read_text()
        def helper_timeout_match(name, key='CTEST_TIMEOUT'):
            return re.search(
                rf'(lm_register_ctest\([^()]*NAME\s+{re.escape(name)}\b[^()]*\b{key}\s+)(\d+)',
                text,
            )

        match = helper_timeout_match('spelling-safety', 'CTEST_TIMEOUT')
        self.assertIsNotNone(match)
        deadline = int(match[2])
        self.assertGreater(deadline, 1)
        self.assertFalse(planner.formatting_timeout_only(text, text))
        # Keeping the deadline is allowed for a real comment-only diff, but
        # an ineffective replacement must never claim a timeout increase.
        self.assertFalse(planner.formatting_timeout_only(text, text.replace(match[0], match[0])))
        self.assertTrue(planner.formatting_timeout_only(text, text + '\n# Keep the actual deadline.\n'))
        for value, accepted in ((deadline + 10, True), (deadline - 1, False)):
            with self.subTest(deadline=value):
                changed = text[:match.start(2)] + str(value) + text[match.end(2):]
                self.assertNotEqual(changed, text)
                self.assertEqual(planner.formatting_timeout_only(text, changed), accepted)

        launcher_match = helper_timeout_match('spelling-safety', 'LAUNCHER_TIMEOUT')
        self.assertIsNotNone(launcher_match)
        l_val = int(launcher_match[2])
        self.assertTrue(planner.formatting_timeout_only(
            text, text[:launcher_match.start(2)] + str(l_val + 10) + text[launcher_match.end(2):]))
        self.assertFalse(planner.formatting_timeout_only(
            text, text[:launcher_match.start(2)] + str(l_val - 1) + text[launcher_match.end(2):]))

        # Adding a second timeout or extra keyword inside lm_register_ctest must fail closed.
        dup_timeout = text[:match.end(2)] + '\n  CTEST_TIMEOUT 999' + text[match.end(2):]
        self.assertFalse(planner.formatting_timeout_only(text, dup_timeout))

        # Preserve legacy add_test / set_tests_properties / --timeout grammar verification.
        isolated = (
            'add_test(NAME foundation-safety COMMAND ${LM_ISOLATED_GUI_LAUNCHER}\n'
            '  --timeout 300 -- $<TARGET_FILE:foundation-tests>)\n'
            'set_tests_properties(foundation-safety PROPERTIES TIMEOUT 330)\n')
        increased_isolated = isolated.replace('--timeout 300', '--timeout 420').replace(
            'TIMEOUT 330', 'TIMEOUT 450')
        self.assertTrue(planner.formatting_timeout_only(isolated, increased_isolated))
        self.assertFalse(planner.formatting_timeout_only(
            isolated, increased_isolated.replace('--timeout 420', '--timeout 299')))
        self.assertFalse(planner.formatting_timeout_only(
            isolated, increased_isolated.replace('foundation-tests', 'other-tests')))
        self.assertFalse(planner.formatting_timeout_only(
            isolated, increased_isolated.replace('-- $<TARGET_FILE', '--timeout 999 -- $<TARGET_FILE')))

        foundation = helper_timeout_match('foundation-lifecycle-fault', 'CTEST_TIMEOUT')
        self.assertIsNotNone(foundation)
        foundation_deadline = int(foundation[2])
        self.assertGreater(foundation_deadline, 1)
        increased_foundation = (text[:foundation.start(2)] +
                                str(foundation_deadline + 10) +
                                text[foundation.end(2):])
        shortened_foundation = (text[:foundation.start(2)] +
                                str(foundation_deadline - 1) +
                                text[foundation.end(2):])
        self.assertTrue(planner.formatting_timeout_only(
            text, increased_foundation))
        self.assertFalse(planner.formatting_timeout_only(
            text, shortened_foundation))

        sp_in_inc = re.search(
            r'(lm_register_ctest\([^()]*NAME\s+spelling-safety\b[^()]*\bCTEST_TIMEOUT\s+)(\d+)',
            increased_foundation,
        )
        self.assertIsNotNone(sp_in_inc)
        increased_both = (increased_foundation[:sp_in_inc.start(2)] +
                          str(deadline + 10) +
                          increased_foundation[sp_in_inc.end(2):])
        self.assertTrue(planner.formatting_timeout_only(
            text, increased_both + '\n# Two measured watchdog increases.\n'))
        self.assertEqual(
            set(planner.registered_timeout_changes(text, increased_both)),
            {'foundation-lifecycle-fault', 'spelling-safety'})

        writer_text = (ROOT/'tests/cmake/WriterSuites.cmake').read_text()
        ws_match = re.search(
            r'(lm_register_ctest\([^()]*NAME\s+writer-character-styles-contract\b[^()]*\bCTEST_TIMEOUT\s+)(\d+)',
            writer_text,
        )
        self.assertIsNotNone(ws_match)
        ws_val = int(ws_match[2])
        self.assertTrue(planner.formatting_timeout_only(
            writer_text,
            writer_text[:ws_match.start(2)] + str(ws_val + 10) + writer_text[ws_match.end(2):]))
        self.assertFalse(planner.formatting_timeout_only(
            writer_text,
            writer_text[:ws_match.start(2)] + str(ws_val - 1) + writer_text[ws_match.end(2):]))
        self.assertFalse(planner.formatting_timeout_only(
            writer_text,
            writer_text.replace('DOMAIN WRITER_FORMATTING', 'DOMAIN CORE_ARCHITECTURE', 1)))

        ui_text = (ROOT/'tests/cmake/UiSuites.cmake').read_text()
        ui_match = re.search(
            r'(lm_register_ctest\([^()]*NAME\s+classic-shell-chrome-ui\b[^()]*\bCTEST_TIMEOUT\s+)(\d+)',
            ui_text,
        )
        self.assertIsNotNone(ui_match)
        ui_val = int(ui_match[2])
        self.assertTrue(planner.formatting_timeout_only(
            ui_text,
            ui_text[:ui_match.start(2)] + str(ui_val + 10) + ui_text[ui_match.end(2):]))
        self.assertFalse(planner.formatting_timeout_only(
            ui_text,
            ui_text[:ui_match.start(2)] + str(ui_val - 1) + ui_text[ui_match.end(2):]))
        self.assertFalse(planner.formatting_timeout_only(
            ui_text,
            ui_text.replace('DOMAIN CLASSIC_CHROME', 'DOMAIN CORE_ARCHITECTURE', 1)))

        design_safety = helper_timeout_match('design-safety', 'CTEST_TIMEOUT')
        self.assertIsNotNone(design_safety)
        increased_design = (text[:design_safety.start(2)] +
                            str(int(design_safety[2]) + 10) + text[design_safety.end(2):])
        shortened_design = (text[:design_safety.start(2)] +
                            str(int(design_safety[2]) - 1) + text[design_safety.end(2):])
        self.assertTrue(planner.formatting_timeout_only(text, increased_design))
        self.assertFalse(planner.formatting_timeout_only(text, shortened_design))

        for before, after in (
            ('NAME spelling-safety', 'NAME renamed-spelling-safety'),
            ('MODE WORKER_PRIVATE', 'MODE GUI_PRIVATE'),
            ('SCHEDULING MUST_SERIAL', 'SCHEDULING CAN_PARALLEL'),
            ('FIXTURES_REQUIRED documents', 'FIXTURES_REQUIRED other-documents'),
            ('LM_NATIVE_FCITX_CASE=0', 'LM_NATIVE_FCITX_CASE=1'),
            ('DOMAIN WRITER_PROOFREADING', 'DOMAIN CORE_ARCHITECTURE'),
        ):
            with self.subTest(semantic=before):
                changed = text.replace(before, after, 1)
                self.assertNotEqual(changed, text)
                self.assertFalse(planner.formatting_timeout_only(text, changed))
                m_ch = re.search(
                    r'(lm_register_ctest\([^()]*NAME\s+design-safety\b[^()]*\bCTEST_TIMEOUT\s+)(\d+)',
                    changed,
                )
                self.assertIsNotNone(m_ch)
                increased = changed[:m_ch.start(2)] + str(int(m_ch[2]) + 10) + changed[m_ch.end(2):]
                self.assertNotEqual(increased, changed)
                self.assertFalse(planner.formatting_timeout_only(text, increased))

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
            ('set(example "lm_register_ctest(NAME ghost CTEST_TIMEOUT 10)")\n'),
            ('lm_register_ctest(NAME ghost EXTRA_ENV "CTEST_TIMEOUT 10")\n'),
        ):
            with self.subTest(fake=fake.splitlines()[0]):
                self.assertFalse(planner.formatting_timeout_only(
                    fake, fake.replace('10', '20')))

        actual = planner.plan(ROOT, '4ce3696', '09aa8cb')
        actual_required = {item['target'] for item in actual['requiredTests']}
        self.assertIn('foundation-tests', actual_required)
        self.assertNotIn('formatting-tests', actual_required)

    def test_actual_inventory_includes_foreach_and_function_slots(self):
        targets, registered = planner.inventory((ROOT/'CMakeLists.txt').read_text(), lambda p:(ROOT/p).read_text())
        self.assertEqual(set(registered), {
            'validation-fixtures',
            'test-inventory-equivalence', 'ui-evidence-publisher',
            'source-privacy', 'runtime-manifest-safety', 'spelling-safety',
            'spelling-native', 'spelling-ui-native', 'gui-isolation-safety',
            'gui-isolation-launcher-safety', 'offscreen-isolation-safety',
            'architecture-runtime', 'architecture-runtime-fault',
            'architecture-native-fcitx-isolated',
            'foundation-runtime-contract', 'foundation-lifecycle-contract',
            'foundation-lifecycle-fault',
            'image-insert-replace-resize-contract', 'image-wrap-contract',
            'image-anchor-contract', 'image-arrange-contract',
            'image-align-contract', 'image-fault',
            'writer-export-import-contract', 'writer-export-pdf-contract',
            'writer-export-import-fault',
            'table-insertion', 'table-structure', 'table-delete',
            'table-select', 'table-split', 'table-split-table', 'table-borders',
            'table-cell-background', 'table-cell-vertical-alignment',
            'table-distribute-rows', 'table-layout',
            'table-convert', 'table-text-to-table-preflight',
            'table-text-to-table', 'table-sort',
            'table-structure-fault', 'table-split-distribute-fault',
            'table-format-fault', 'table-convert-sort-fault',
            'table-toolbar-ui', 'table-toolbar-gui-only',
            'core-protocol-schema', 'core-history-invariants',
            'core-rendering-contract', 'core-rendering-fault',
            'core-session-lifecycle-contract', 'core-session-lifecycle-fault',
            'writer-character-styles-contract', 'writer-character-effects-contract',
            'writer-character-textcase-dialog-contract',
            'writer-character-styles-fault',
            'writer-paragraph-lists-contract', 'writer-lists-contract',
            'writer-list-structure-columns-contract',
            'writer-paragraph-lists-fault',
            'writer-search-nav-contract', 'writer-search-replace-contract',
            'writer-navigation-fault', 'writer-search-fault',
            'writer-review-redlines-contract', 'writer-review-comments-contract',
            'writer-review-fault',
            'writer-insert-fields-contract', 'writer-insert-breaks-contract',
            'writer-insert-fields-fault', 'writer-insert-breaks-fault',
            'writer-structure-links-contract', 'writer-structure-sections-toc-contract',
            'writer-bookmarks-navigation-fault', 'writer-bookmarks-deletion-fault',
            'writer-sections-rename-fault', 'writer-sections-removal-fault',
            'writer-links-captions-fault', 'writer-toc-properties-fault',
            'writer-proofreading-contract', 'writer-proofreading-fault',
            'writer-table-guards-contract', 'writer-table-guards-fault',
            'writer-image-guards-contract', 'writer-image-guards-fault',
            'classic-shell-chrome-ui',
            'classic-view-sidebar-ui', 'classic-view-status-ui',
            'classic-view-page-zoom-rendering', 'classic-view-rendering-fault',
            'classic-fullscreen-ui',
            'classic-lifecycle-files-ui', 'classic-start-center-clipboard-ui',
            'classic-export-metadata-ui', 'classic-export-pdf-options-ui',
            'classic-export-pdf-fault-ui', 'classic-save-as-picker-ui',
            'classic-styles-font-ui', 'classic-character-effects-ui',
            'classic-character-dialog-ui',
            'classic-paragraph-lists-ui', 'classic-paragraph-dialog-direction-ui',
            'classic-table-structure-ui', 'classic-table-format-convert-ui',
            'classic-search-find-nav-ui', 'classic-search-replace-ui',
            'classic-search-nav-fault-ui',
            'classic-insert-fields-ui', 'classic-insert-breaks-ui',
            'classic-links-bookmarks-sections-ui', 'classic-toc-ui',
            'classic-links-toc-fault-ui',
            'classic-review-ui', 'classic-image-ui', 'classic-proofreading-ui',
            'classic-wayland-feature-ui',
            'design-safety', 'foundation-input',
            'foundation-accessibility', 'recent-documents',
            'writer-domain-state', 'writer-link-domain', 'compiled-app-smoke',
            'compiled-default-writer-smoke', 'compiled-design-lab-smoke',
        })
        self.assertEqual(len(targets), 44)
        self.assertIn('validation-tests', targets)
        self.assertIn('classic-wayland-feature-ui-tests', targets)
        self.assertIn('writer-export-import-tests', targets)
        self.assertIn('writer-table-structure-tests', targets)
        self.assertIn('writer-table-format-convert-tests', targets)
        self.assertIn('gui-isolation-tests', targets)
        self.assertIn('writer-domain-state-tests', targets)
        self.assertIn('writer-link-domain-tests', targets)
        self.assertIn('classic-shell-chrome-ui-tests', targets)
        self.assertEqual(registered['source-privacy'], '${Python3_EXECUTABLE}')
        self.assertEqual(registered['test-inventory-equivalence'], '${Python3_EXECUTABLE}')
        self.assertEqual(registered['classic-fullscreen-ui'],
                         'classic-view-sidebar-ui-tests')
        self.assertEqual(registered['classic-wayland-feature-ui'],
                         'classic-wayland-feature-ui-tests')
        self.assertEqual(registered['spelling-safety'], 'spelling-tests')
        self.assertEqual(registered['spelling-native'], 'spelling-tests')
        self.assertEqual(registered['spelling-ui-native'],
                         'classic-proofreading-ui-tests')
        self.assertIn('spellingSafety', targets['spelling-tests']['functions'])
        self.assertIn('spellOnlineWorkflow', targets['spelling-tests']['functions'])
        self.assertEqual(registered['gui-isolation-safety'], 'gui-isolation-tests')
        self.assertEqual(registered['gui-isolation-launcher-safety'],
                         '${Python3_EXECUTABLE}')
        self.assertEqual(registered['offscreen-isolation-safety'],
                         '${LM_OFFSCREEN_LAUNCHER}')
        self.assertEqual(registered['image-wrap-contract'], 'image-tests')
        self.assertEqual(registered['image-anchor-contract'], 'image-tests')
        self.assertEqual(registered['image-arrange-contract'], 'image-tests')
        self.assertEqual(registered['image-align-contract'], 'image-tests')
        self.assertEqual(registered['image-fault'], 'image-tests')
        self.assertIn('imageWrapNativeGuard', targets['image-tests']['functions'])
        self.assertIn('imageWrapWorkflow', targets['image-tests']['functions'])
        self.assertIn('embeddedImageApiWorkflow', targets['image-tests']['functions'])
        self.assertEqual(registered['writer-export-import-contract'], 'writer-export-import-tests')
        self.assertEqual(registered['writer-export-pdf-contract'], 'writer-export-import-tests')
        self.assertEqual(registered['writer-export-import-fault'], 'writer-export-import-tests')
        self.assertEqual(registered['table-insertion'], 'writer-table-structure-tests')
        self.assertEqual(registered['table-structure'], 'writer-table-structure-tests')
        self.assertEqual(registered['table-delete'], 'writer-table-structure-tests')
        self.assertEqual(registered['table-select'], 'writer-table-structure-tests')
        self.assertEqual(registered['table-split'], 'writer-table-structure-tests')
        self.assertEqual(registered['table-split-table'], 'writer-table-structure-tests')
        self.assertEqual(registered['table-distribute-rows'], 'writer-table-structure-tests')
        self.assertEqual(registered['table-structure-fault'], 'writer-table-structure-tests')
        self.assertEqual(registered['table-split-distribute-fault'], 'writer-table-structure-tests')
        self.assertEqual(registered['table-borders'], 'writer-table-format-convert-tests')
        self.assertEqual(registered['table-cell-background'], 'writer-table-format-convert-tests')
        self.assertEqual(registered['table-cell-vertical-alignment'], 'writer-table-format-convert-tests')
        self.assertEqual(registered['table-layout'], 'writer-table-format-convert-tests')
        self.assertEqual(registered['table-convert'], 'writer-table-format-convert-tests')
        self.assertEqual(registered['table-text-to-table-preflight'], 'writer-table-format-convert-tests')
        self.assertEqual(registered['table-text-to-table'], 'writer-table-format-convert-tests')
        self.assertEqual(registered['table-sort'], 'writer-table-format-convert-tests')
        self.assertEqual(registered['table-format-fault'], 'writer-table-format-convert-tests')
        self.assertEqual(registered['table-convert-sort-fault'], 'writer-table-format-convert-tests')
        self.assertEqual(registered['table-toolbar-ui'], 'table-toolbar-tests')
        self.assertEqual(registered['table-toolbar-gui-only'], 'table-toolbar-tests')
        self.assertIn('tableDeleteWorkflow', targets['writer-table-structure-tests']['functions'])
        self.assertIn('selectCellRowColumnWorkflow', targets['writer-table-structure-tests']['functions'])
        self.assertIn('selectTableWorkflow', targets['writer-table-structure-tests']['functions'])
        self.assertIn('splitTableCellWorkflow', targets['writer-table-structure-tests']['functions'])
        self.assertIn('splitTableWorkflow', targets['writer-table-structure-tests']['functions'])
        self.assertIn('tableDistributeRowsContract', targets['writer-table-structure-tests']['functions'])
        self.assertIn('tableDistributeRowsWorkflow', targets['writer-table-structure-tests']['functions'])
        self.assertIn('tableStructureWorkflow', targets['writer-table-structure-tests']['functions'])
        self.assertIn('tableBorderArguments', targets['writer-table-format-convert-tests']['functions'])
        self.assertIn('tableBorderWorkflow', targets['writer-table-format-convert-tests']['functions'])
        self.assertIn('tableCellBackgroundArguments', targets['writer-table-format-convert-tests']['functions'])
        self.assertIn('tableCellBackgroundWorkflow', targets['writer-table-format-convert-tests']['functions'])
        self.assertIn('tableCellVerticalAlignmentContract', targets['writer-table-format-convert-tests']['functions'])
        self.assertIn('tableCellVerticalAlignmentWorkflow', targets['writer-table-format-convert-tests']['functions'])
        self.assertIn('tableToTextWorkflow', targets['writer-table-format-convert-tests']['functions'])
        self.assertIn('textToTableContractPreflight', targets['writer-table-format-convert-tests']['functions'])
        self.assertIn('textToTableWorkflow', targets['writer-table-format-convert-tests']['functions'])
        self.assertIn('sortSelectionWorkflow', targets['writer-table-format-convert-tests']['functions'])
        self.assertIn('classicTableToolbarLayoutIconsAndLabels', targets['table-toolbar-tests']['functions'])
        self.assertIn('classicTableToolbarCellVerticalAlignmentWorkflow', targets['table-toolbar-tests']['functions'])
        self.assertIn('classicTableToolbarCaptionAndSortWorkflow', targets['table-toolbar-tests']['functions'])
        self.assertIn('classicTableToolbarOverflowAndEpochFence', targets['table-toolbar-tests']['functions'])
        self.assertIn('classicTableToolbarPrivateWaylandWorkflow', targets['table-toolbar-tests']['functions'])
        self.assertIn('classicTableDistributeRowsWorkflow', targets['table-toolbar-tests']['functions'])
        self.assertIn('classicTableDistributeRowsPrivateWaylandWorkflow', targets['table-toolbar-tests']['functions'])
        self.assertEqual(registered['foundation-input'], 'input-tests')
        self.assertEqual(registered['recent-documents'],
                         'recent-documents-tests')
        self.assertEqual(registered['writer-domain-state'],
                         'writer-domain-state-tests')
        self.assertEqual(registered['core-protocol-schema'],
                         'protocol-schema-tests')
        self.assertEqual(registered['core-rendering-contract'],
                         'rendering-invalidation-tests')
        self.assertEqual(registered['writer-search-nav-contract'],
                         'writer-search-navigation-contract-tests')
        self.assertEqual(registered['writer-navigation-fault'],
                         'writer-search-navigation-fault-tests')
        self.assertEqual(registered['writer-search-fault'],
                         'writer-search-navigation-fault-tests')
        self.assertIn('mixedScriptFontWorkflow',
                      targets['writer-character-styles-tests']['functions'])
        self.assertNotIn('open',
                         targets['writer-character-styles-tests']['functions'])

    def test_every_wayland_test_uses_the_owned_session_launcher(self):
        root_text = (ROOT/'CMakeLists.txt').read_text()
        tests_text = (ROOT/'tests/CMakeLists.txt').read_text()
        helpers_text = (ROOT/'tests/cmake/LmTestHelpers.cmake').read_text()
        cmake_units = planner._collect_cmake_units(
            root_text, lambda p: (ROOT / p).read_text()
        )
        combined = '\n'.join(
            [root_text, helpers_text] + [unit_text for _base, unit_text in cmake_units]
        )
        self.assertNotIn('QT_QPA_PLATFORM=wayland', combined)

        launcher = re.search(
            r'set\(LM_ISOLATED_GUI_LAUNCHER_BASE(.*?)\)', tests_text, re.DOTALL)
        self.assertIsNotNone(launcher)
        self.assertIn('scripts/test/run-isolated-gui-tests.py', launcher[1])
        self.assertIn('--owned-base', launcher[1])

        gui_only = set()
        native = set()
        for _base, unit_text in cmake_units:
            for block in re.findall(r'(?m)^\s*lm_register_ctest\(([^()]*)\)', unit_text):
                m_name = re.search(r'\bNAME\s+([\w-]+)', block)
                m_mode = re.search(r'\bMODE\s+([A-Z_]+)', block)
                m_sched = re.search(r'\bSCHEDULING\s+([A-Z_]+)', block)
                self.assertIsNotNone(m_name)
                self.assertIsNotNone(m_mode)
                self.assertIsNotNone(m_sched)
                if m_mode[1] == 'GUI_PRIVATE':
                    gui_only.add(m_name[1])
                    self.assertEqual(m_sched[1], 'MUST_SERIAL')
                elif m_mode[1] == 'NATIVE_IME_PRIVATE':
                    native.add(m_name[1])
                    self.assertEqual(m_sched[1], 'MUST_SERIAL')
                    self.assertIn('REQUIRE_FCITX_METRICS', block)

        self.assertTrue(gui_only)
        self.assertEqual(native, {'architecture-native-fcitx-isolated'})
        self.assertNotIn('foundation-input', gui_only)
        stripped_helpers = '\n'.join(
            line.split('#', 1)[0] for line in helpers_text.splitlines()
        )
        self.assertIn('PROCESSORS 4', stripped_helpers)
        self.assertIn('RESOURCE_LOCK lm_wayland_session', stripped_helpers)
        self.assertIn('gui-private-no-ime', stripped_helpers)
        self.assertIn('ime-native-isolated', stripped_helpers)
        self.assertIn('${LM_GUI_ONLY_LAUNCHER}', stripped_helpers)
        self.assertIn('${LM_FCITX_LAUNCHER}', stripped_helpers)
        self.assertIn('--suite-name', stripped_helpers)

    def test_include_cmake_preserves_caller_base_dir_and_inline_comments(self):
        files = {
            'CMakeLists.txt': 'add_subdirectory(tests)\n',
            'tests/CMakeLists.txt': 'include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/WriterSuites.cmake")\n',
            'tests/cmake/WriterSuites.cmake': (
                'lm_add_test_executable(writer-sample-tests\n'
                '  SOURCES writer/SampleTests.cpp)\n'
                'lm_register_ctest(\n'
                '  NAME writer-sample\n'
                '  TARGET writer-sample-tests\n'
                '  MODE WORKER_PRIVATE\n'
                '  EVIDENCE_CLASS CONTRACT\n'
                '  DOMAIN WRITER_FORMATTING\n'
                '  SCHEDULING CAN_PARALLEL\n'
                '  LAUNCHER_TIMEOUT 30\n'
                '  CTEST_TIMEOUT 60)\n'
            ),
            'tests/writer/SampleTests.cpp': 'class SampleTests {\nprivate slots:\n  void sampleSlot() {}\n};\n',
        }
        targets, registered = planner.inventory(
            files['CMakeLists.txt'], lambda p: files.get(p, '')
        )
        self.assertIn('writer-sample-tests', targets)
        self.assertEqual(targets['writer-sample-tests']['source'], 'tests/writer/SampleTests.cpp')
        self.assertEqual(targets['writer-sample-tests']['functions'], ['sampleSlot'])
        self.assertEqual(registered['writer-sample'], 'writer-sample-tests')

        # Inline # comments inside lm_register_ctest must not be misparsed as timeouts.
        before = (
            'lm_register_ctest(\n'
            '  NAME foo\n'
            '  TARGET foo-tests\n'
            '  MODE PURE\n'
            '  EVIDENCE_CLASS UNIT\n'
            '  DOMAIN CORE_PROTOCOL\n'
            '  SCHEDULING CAN_PARALLEL\n'
            '  CTEST_TIMEOUT 30 # LAUNCHER_TIMEOUT 10\n'
            ')\n'
        )
        after = before.replace('# LAUNCHER_TIMEOUT 10', '# LAUNCHER_TIMEOUT 20')
        self.assertEqual(planner.registered_timeout_changes(before, after), ())
        shortened = before.replace('CTEST_TIMEOUT 30', 'CTEST_TIMEOUT 29')
        self.assertIsNone(planner.registered_timeout_changes(before, shortened))

    def test_direct_function_and_shared_helper(self):
        old = 'class T {\n  void helper() {\n  }\nprivate slots:\n  void first() {\n    QVERIFY(true);\n  }\n  void second() {\n    QVERIFY(true);\n  }\n};'
        functions, shared = planner.affected_slots(old, old.replace('QVERIFY(true);', 'QVERIFY(false);', 1))
        self.assertEqual(functions, ['first']); self.assertFalse(shared)
        _, shared = planner.affected_slots(old, old.replace('void helper()', 'void other()'))
        self.assertTrue(shared)

    def test_working_tree_staged_untracked_and_deleted_high_path(self):
        with tempfile.TemporaryDirectory(prefix='lm-plan 中文 ') as folder:
            root = Path(folder)
            subprocess.run(['git','init','-q',str(root)],check=True)
            for key, value in (('user.name','Planner Test'),('user.email','planner@example.invalid')):
                planner.git(root,'config',key,value)
            (root/'CMakeLists.txt').write_text((ROOT/'CMakeLists.txt').read_text())
            (root/'docs').mkdir(); (root/'docs/note.md').write_text('baseline\n')
            (root/'engine').mkdir(); (root/'engine/RuntimeConfig.cpp').write_text('guard\n')
            planner.git(root,'add','.'); planner.git(root,'commit','-qm','fixture')
            base=planner.git(root,'rev-parse','HEAD').decode().strip()
            (root/'docs/note.md').write_text('staged\n'); planner.git(root,'add','docs/note.md')
            (root/'docs/extra.md').write_text('untracked\n')
            plan=planner.plan(root,base)
            self.assertEqual(plan['gate'],'TASK'); self.assertFalse(plan['buildTargets'])
            self.assertIn('docs/extra.md',plan['changedAreas'])
            (root/'engine/RuntimeConfig.cpp').unlink()
            plan=planner.plan(root,base,requested='TASK')
            self.assertEqual(plan['gate'],'MILESTONE_OR_HIGH_RISK')
            self.assertNotIn('full CTest',plan['notRequired'])

    def test_explicit_escalation_and_invalid_revision(self):
        head=planner.git(ROOT,'rev-parse','515fcfb').decode().strip()
        plan=planner.plan(ROOT,head+'^',head,requested='MILESTONE_OR_HIGH_RISK')
        self.assertEqual(plan['risk'],'HIGH')
        with self.assertRaises(subprocess.CalledProcessError):
            planner.plan(ROOT,'not-a-real-ref')

    def test_product_batch_delays_full_gate_but_keeps_related_dpr_and_smoke(self):
        base = planner.git(ROOT, 'rev-parse', 'c0d871e^').decode().strip()
        head = planner.git(ROOT, 'rev-parse', '7aa1284').decode().strip()
        plan = planner.plan(ROOT, base, head, requested='PRODUCT_BATCH')
        self.assertEqual(plan['gate'], 'PRODUCT_BATCH')
        self.assertEqual(plan['risk'], 'MEDIUM')
        self.assertIn('FormattingCommands', plan['impactFamilies'])
        self.assertIn('full CTest', plan['notRequired'])
        rendered = [' '.join(command) for command in plan['commands']]
        self.assertTrue(any('run-core-smoke.py' in command for command in rendered))
        self.assertTrue(any('QT_SCALE_FACTOR=2' in command and 'design-lab-tests' in command
                            for command in rendered))
        self.assertFalse(any(command.startswith('ctest ') for command in rendered))

    def test_product_batch_cannot_downgrade_shared_ipc_high_risk(self):
        head = planner.git(ROOT, 'rev-parse', 'c822a86').decode().strip()
        plan = planner.plan(ROOT, head + '^', head, requested='PRODUCT_BATCH')
        self.assertEqual(plan['gate'], 'MILESTONE_OR_HIGH_RISK')
        self.assertEqual(plan['risk'], 'HIGH')
        self.assertIn('FileIdentityLifecycleOrIPC', plan['impactFamilies'])
        self.assertNotIn('full CTest', plan['notRequired'])
        ctest = [command for command in plan['commands'] if command and command[0] == 'ctest']
        self.assertEqual(len(ctest), 1)
        self.assertIn('-j4', ctest[0])

    def test_binary_identity_and_do_not_follow_private_links(self):
        with tempfile.TemporaryDirectory() as folder:
            root=Path(folder)
            (root/'image.png').write_bytes(b'\x89PNG\xff\x00')
            self.assertEqual(planner.read_at(root,None,'image.png').encode('utf-8','surrogateescape'),b'\x89PNG\xff\x00')
            (root/'private').write_text('MUST NOT READ')
            (root/'link').symlink_to('private')
            self.assertEqual(planner.read_at(root,None,'link'),'private')


    def test_post_m0t_high_risk_and_split_target_resolution(self):
        plan = planner.plan(ROOT, 'HEAD', 'HEAD', requested='MILESTONE_OR_HIGH_RISK')
        required = {item['target'] for item in plan['requiredTests']}
        self.assertEqual(required, {
            'protocol-schema-tests',
            'history-invariant-tests',
            'rendering-invalidation-tests',
            'session-lifecycle-tests',
            'foundation-tests',
            'validation-tests',
            'classic-shell-chrome-ui-tests',
        })
        self.assertTrue(any('classic-shell-chrome-ui-tests' in ' '.join(cmd)
                            for cmd in plan['commands']))
        self.assertFalse(any('Missing Qt test target' in r for r in plan['reason']))


if __name__ == '__main__':
    import sys
    if sys.argv[1:] == ['--retrospective-json']:
        rows = replay()
        print(json.dumps(rows, ensure_ascii=False, indent=2))
        raise SystemExit(any(row['judgement'] != 'PASS' for row in rows))
    unittest.main()
