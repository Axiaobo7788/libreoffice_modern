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
        text = (ROOT/'CMakeLists.txt').read_text()
        match = re.search(r'writer-formatting PROPERTIES TIMEOUT (\d+)', text)
        self.assertIsNotNone(match)
        deadline = int(match[1])
        self.assertGreater(deadline, 1)
        self.assertFalse(planner.formatting_timeout_only(text, text))
        # Keeping the deadline is allowed for a real comment-only diff, but
        # an ineffective replacement must never claim a timeout increase.
        self.assertFalse(planner.formatting_timeout_only(text, text.replace(match[0], match[0])))
        self.assertTrue(planner.formatting_timeout_only(text, text + '\n# Keep the actual deadline.\n'))
        for value, accepted in ((deadline + 10, True), (deadline - 1, False)):
            with self.subTest(deadline=value):
                changed = text[:match.start(1)] + str(value) + text[match.end(1):]
                self.assertNotEqual(changed, text)
                self.assertEqual(planner.formatting_timeout_only(text, changed), accepted)

        registration = match[0] + ' RUN_SERIAL TRUE'
        with_run_serial = text[:match.start()] + registration + text[match.end():]
        self.assertFalse(planner.formatting_timeout_only(text, with_run_serial))
        increased_with_run_serial = with_run_serial.replace(
            registration,
            'writer-formatting PROPERTIES TIMEOUT ' + str(deadline + 10) +
            ' RUN_SERIAL TRUE', 1)
        self.assertFalse(planner.formatting_timeout_only(text, increased_with_run_serial))
        self.assertFalse(planner.formatting_timeout_only(with_run_serial, text))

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

        foundation = re.search(r'foundation-safety PROPERTIES TIMEOUT (\d+)', text)
        self.assertIsNotNone(foundation)
        foundation_deadline = int(foundation[1])
        self.assertGreater(foundation_deadline, 1)
        increased_foundation = (text[:foundation.start(1)] +
                                str(foundation_deadline + 10) +
                                text[foundation.end(1):])
        shortened_foundation = (text[:foundation.start(1)] +
                                str(foundation_deadline - 1) +
                                text[foundation.end(1):])
        self.assertTrue(planner.formatting_timeout_only(
            text, increased_foundation))
        self.assertFalse(planner.formatting_timeout_only(
            text, shortened_foundation))

        increased_both = increased_foundation.replace(
            match[0],
            'writer-formatting PROPERTIES TIMEOUT ' + str(deadline + 10), 1)
        self.assertTrue(planner.formatting_timeout_only(
            text, increased_both + '\n# Two measured watchdog increases.\n'))
        self.assertEqual(
            planner.registered_timeout_changes(text, increased_both),
            ('foundation-safety', 'writer-formatting'))

        design = re.search(r'design-lab PROPERTIES TIMEOUT (\d+)', text)
        self.assertIsNotNone(design)
        increased_design = (text[:design.start(1)] +
                            str(int(design[1]) + 10) + text[design.end(1):])
        shortened_design = (text[:design.start(1)] +
                            str(int(design[1]) - 1) + text[design.end(1):])
        self.assertTrue(planner.formatting_timeout_only(text, increased_design))
        self.assertFalse(planner.formatting_timeout_only(text, shortened_design))
        for before, after in (
            ('RESOURCE_LOCK lm_wayland_session', 'RESOURCE_LOCK other_session'),
            ('PROCESSORS 4', 'PROCESSORS 3'),
            ('LM_DESIGN_EVIDENCE=${CMAKE_CURRENT_SOURCE_DIR}/.local/design-lab',
             'LM_DESIGN_EVIDENCE=${CMAKE_CURRENT_SOURCE_DIR}/.local/other'),
            ('add_test(NAME writer-formatting',
             'add_test(NAME renamed-writer-formatting'),
            ('add_test(NAME writer-formatting COMMAND ${LM_OFFSCREEN_LAUNCHER}',
             'add_test(NAME writer-formatting COMMAND ${LM_GUI_ONLY_LAUNCHER}'),
            ('FIXTURES_REQUIRED documents', 'FIXTURES_REQUIRED other-documents'),
        ):
            with self.subTest(semantic=before):
                changed = text.replace(before, after, 1)
                self.assertNotEqual(changed, text)
                self.assertFalse(planner.formatting_timeout_only(text, changed))
                increased = changed.replace(match[0],
                    'writer-formatting PROPERTIES TIMEOUT ' + str(deadline + 10), 1)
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
            'design-lab', 'design-lab-fullscreen', 'validation-fixtures',
            'ui-evidence-publisher',
            'source-privacy', 'runtime-manifest-safety', 'spelling-safety',
            'spelling-native', 'spelling-ui-native', 'gui-isolation-safety',
            'gui-isolation-launcher-safety', 'offscreen-isolation-safety',
            'architecture-runtime', 'architecture-native-fcitx-isolated',
            'foundation-safety', 'image-wrap', 'table-structure', 'table-delete',
            'table-select', 'table-split', 'table-split-table', 'table-borders',
            'table-cell-background', 'table-cell-vertical-alignment',
            'table-distribute-rows', 'table-layout',
            'table-convert', 'table-text-to-table-preflight',
            'table-text-to-table', 'table-toolbar-ui', 'table-toolbar-gui-only',
            'render-hardening', 'logic-hardening',
            'writer-formatting', 'design-safety', 'foundation-input',
            'foundation-accessibility', 'recent-documents',
            'writer-domain-state', 'writer-link-domain', 'compiled-app-smoke',
            'compiled-default-writer-smoke', 'compiled-design-lab-smoke',
        })
        self.assertEqual(registered['source-privacy'], '${Python3_EXECUTABLE}')
        self.assertEqual(registered['design-lab-fullscreen'],
                         'design-lab-tests')
        self.assertEqual(registered['spelling-safety'], 'spelling-tests')
        self.assertEqual(registered['spelling-native'], 'spelling-tests')
        self.assertEqual(registered['spelling-ui-native'], 'design-lab-tests')
        self.assertIn('spellingSafety', targets['spelling-tests']['functions'])
        self.assertIn('spellOnlineWorkflow', targets['spelling-tests']['functions'])
        self.assertEqual(registered['gui-isolation-safety'], 'gui-isolation-tests')
        self.assertEqual(registered['gui-isolation-launcher-safety'],
                         '${Python3_EXECUTABLE}')
        self.assertEqual(registered['offscreen-isolation-safety'],
                         '${LM_OFFSCREEN_LAUNCHER}')
        self.assertEqual(registered['image-wrap'], 'image-tests')
        self.assertIn('imageWrapNativeGuard', targets['image-tests']['functions'])
        self.assertIn('imageWrapWorkflow', targets['image-tests']['functions'])
        self.assertEqual(registered['table-structure'], 'table-tests')
        self.assertEqual(registered['table-delete'], 'table-tests')
        self.assertEqual(registered['table-select'], 'table-tests')
        self.assertEqual(registered['table-split'], 'table-tests')
        self.assertEqual(registered['table-split-table'], 'table-tests')
        self.assertEqual(registered['table-borders'], 'table-tests')
        self.assertEqual(registered['table-cell-background'], 'table-tests')
        self.assertEqual(registered['table-cell-vertical-alignment'], 'table-tests')
        self.assertEqual(registered['table-distribute-rows'], 'table-tests')
        self.assertEqual(registered['table-layout'], 'table-tests')
        self.assertEqual(registered['table-convert'], 'table-tests')
        self.assertEqual(registered['table-text-to-table-preflight'], 'table-tests')
        self.assertEqual(registered['table-text-to-table'], 'table-tests')
        self.assertEqual(registered['table-toolbar-ui'], 'table-toolbar-tests')
        self.assertEqual(registered['table-toolbar-gui-only'], 'table-toolbar-tests')
        self.assertIn('tableDeleteWorkflow', targets['table-tests']['functions'])
        self.assertIn('selectCellRowColumnWorkflow', targets['table-tests']['functions'])
        self.assertIn('selectTableWorkflow', targets['table-tests']['functions'])
        self.assertIn('splitTableCellWorkflow', targets['table-tests']['functions'])
        self.assertIn('splitTableWorkflow', targets['table-tests']['functions'])
        self.assertIn('tableBorderArguments', targets['table-tests']['functions'])
        self.assertIn('tableBorderWorkflow', targets['table-tests']['functions'])
        self.assertIn('tableCellBackgroundArguments', targets['table-tests']['functions'])
        self.assertIn('tableCellBackgroundWorkflow', targets['table-tests']['functions'])
        self.assertIn('tableCellVerticalAlignmentContract', targets['table-tests']['functions'])
        self.assertIn('tableCellVerticalAlignmentWorkflow', targets['table-tests']['functions'])
        self.assertIn('tableDistributeRowsContract', targets['table-tests']['functions'])
        self.assertIn('tableDistributeRowsWorkflow', targets['table-tests']['functions'])
        self.assertIn('tableToTextWorkflow', targets['table-tests']['functions'])
        self.assertIn('textToTableContractPreflight', targets['table-tests']['functions'])
        self.assertIn('textToTableWorkflow', targets['table-tests']['functions'])
        self.assertIn('tableStructureWorkflow', targets['table-tests']['functions'])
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
        self.assertIn('mixedScriptFontWorkflow', targets['formatting-tests']['functions'])
        self.assertNotIn('open', targets['formatting-tests']['functions'])

    def test_every_wayland_test_uses_the_owned_session_launcher(self):
        text = (ROOT/'CMakeLists.txt').read_text()
        block = re.search(r'set\(LM_GUI_ONLY_TESTS(.*?)\)', text, re.DOTALL)
        self.assertIsNotNone(block)
        gui_only = set(re.findall(r'[A-Za-z0-9_-]+', block[1]))
        wrapped_gui = set(re.findall(
            r'add_test\(NAME ([\w-]+) COMMAND \$\{LM_GUI_ONLY_LAUNCHER\}',
            text))
        wrapped_native = set(re.findall(
            r'add_test\(NAME ([\w-]+) COMMAND \$\{LM_FCITX_LAUNCHER\}',
            text))
        self.assertTrue(gui_only)
        self.assertEqual(wrapped_gui, gui_only)
        self.assertEqual(wrapped_native, {'architecture-native-fcitx-isolated'})
        self.assertNotIn('foundation-input', gui_only)
        self.assertNotIn('QT_QPA_PLATFORM=wayland', text)
        launcher = re.search(
            r'set\(LM_ISOLATED_GUI_LAUNCHER_BASE(.*?)\)', text, re.DOTALL)
        self.assertIsNotNone(launcher)
        self.assertIn('scripts/test/run-isolated-gui-tests.py', launcher[1])
        self.assertIn('--owned-base', launcher[1])
        properties = re.search(
            r'set_tests_properties\(\$\{LM_GUI_ONLY_TESTS\} PROPERTIES(.*?)\)',
            text, re.DOTALL)
        self.assertIsNotNone(properties)
        self.assertIn('PROCESSORS 4', properties[1])
        self.assertIn('RESOURCE_LOCK lm_wayland_session', properties[1])
        self.assertIn('gui-private-no-ime', properties[1])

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


if __name__ == '__main__':
    import sys
    if sys.argv[1:] == ['--retrospective-json']:
        rows = replay()
        print(json.dumps(rows, ensure_ascii=False, indent=2))
        raise SystemExit(any(row['judgement'] != 'PASS' for row in rows))
    unittest.main()
