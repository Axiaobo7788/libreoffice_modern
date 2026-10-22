#!/usr/bin/env python3
"""Read-only validation advice. Unknown production changes escalate; never execute tests."""
import argparse
import difflib
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess

GATES = ("TASK", "FEATURE", "PRODUCT_BATCH", "MILESTONE_OR_HIGH_RISK")
VISUAL_QUALIFICATION_TOOLS = {
    "scripts/ui/capture-lo-classic.py",
    "scripts/ui/compare-classic-captures.py",
}
# Budget rules, not a command registry. Only these already-tested, argument-free
# bool additions can be proved local by removing their new predicates/entries.
LOCAL_TOGGLES = {"writer.strikeout": ".uno:Strikeout", "writer.superscript": ".uno:SuperScript",
                 "writer.subscript": ".uno:SubScript"}


def impact_family(path):
    """Small, advisory mapping only; unknown/shared paths still fail closed below."""
    if path.startswith("docs/") or path in ("README.md", "AGENTS.md"):
        return "Documentation"
    if "Table" in path or path.startswith("tests/verify_table"):
        return "Table"
    if any(token in path for token in ("Search", "Navigation", "Find")):
        return "FindNavigation"
    if any(token in path for token in ("Bookmark", "Footnote", "Endnote", "Note")):
        return "DocumentReferences"
    if any(token in path for token in ("Formatting", "CommandRegistry", "LmTheme")):
        return "FormattingCommands"
    if any(token in path for token in ("Save", "Runtime", "EngineProtocol", "worker_main")):
        return "FileIdentityLifecycleOrIPC"
    if path.startswith(("qml/", "engine/", "document/", "commands/")) or path == "main.cpp":
        return "SharedApplication"
    if path.startswith(("scripts/agent/", ".github/workflows/")):
        return "ValidationRecovery"
    return "Unknown"


def git(root, *args):
    return subprocess.check_output(["git", "-C", str(root), *args], stderr=subprocess.PIPE)


def read_at(root, ref, path):
    if ref is None:
        file = root / path
        if file.is_symlink():
            return os.readlink(file)  # Never follow an untracked link into personal files.
        return file.read_bytes().decode('utf-8', errors='surrogateescape') if file.is_file() else ""
    result = subprocess.run(["git", "-C", str(root), "show", f"{ref}:{path}"],
                            capture_output=True)
    return result.stdout.decode('utf-8', errors='surrogateescape') if result.returncode == 0 else ""


def slots(text):
    """Current inline Qt private slots; reject unknown source shapes, no C++ parser claim."""
    section = text.split("private slots:", 1)[-1] if "private slots:" in text else ""
    return re.findall(r"^  void (\w+)\(", section, re.M)


def affected_slots(old, new):
    def spans(text):
        starts = [(i, m.group(1)) for i, line in enumerate(text.splitlines())
                  if (m := re.match(r"  void (\w+)\(", line))]
        return [(a, starts[i + 1][0] if i + 1 < len(starts) else len(text.splitlines()), name)
                for i, (a, name) in enumerate(starts)]
    changed, shared = set(), False
    valid = set(slots(new))
    for tag, a, b, c, d in difflib.SequenceMatcher(None, old.splitlines(), new.splitlines(),
                                                autojunk=False).get_opcodes():
        if tag == "equal":
            continue
        for text, lo, hi in ((old, a, b), (new, c, d)):
            if lo == hi:
                continue
            matches = [name for start, end, name in spans(text) if lo < end and hi > start]
            if not matches or any(name not in valid or name in
                                  ("initTestCase", "init", "cleanup", "cleanupTestCase")
                                  for name in matches):
                shared = True
            changed.update(name for name in matches if name in valid)
    return sorted(changed - {"initTestCase", "init", "cleanup", "cleanupTestCase"}), shared


def local_registry(old, new):
    def entries(text):
        return dict(re.findall(r'^\s*\{"(writer\.(?:strikeout|superscript|subscript))",([^\n]+)\},\n', text, re.M))
    before, after = entries(old), entries(new)
    if any(after.get(name) != body for name, body in before.items()):
        return False  # Never erase modifications/deletions of an existing identity.
    for name, body in after.items():
        try:
            fields = json.loads('["' + name + '",' + body + ']')
        except ValueError:
            return False
        if len(fields) != 7 or fields[3:] != [LOCAL_TOGGLES[name], '', 'Character', True]:
            return False
    def remove(text):
        for name in LOCAL_TOGGLES:
            # Single-line initializer only; any other shared logic stays compared.
            text = re.sub(r'^\s*\{"' + re.escape(name) + r'",[^\n]+\},\n', '', text, flags=re.M)
            text = text.replace(f'c->id == "{name}" || ', '')
        return text
    return old != new and remove(old) == remove(new)


def reference_mapping_only(old, new):
    def parse(text):
        value = json.loads(text.split("var data = ", 1)[1].rstrip().removesuffix(";"))
        def strip(node):
            if isinstance(node, dict):
                return {k: strip(v) for k, v in node.items() if k != "registryId"}
            return [strip(v) for v in node] if isinstance(node, list) else node
        return strip(value)
    try:
        return old.split("var data = ", 1)[0] == new.split("var data = ", 1)[0] and parse(old) == parse(new)
    except (ValueError, IndexError):
        return False


def theme_labels_only(old, new):
    def strip(text):
        for literal in re.findall(r'const labels = (\{[^\n]+\})', text):
            labels = json.loads(literal)
            if not all(isinstance(v, str) for v in labels.values()):
                raise ValueError("Nonliteral labels")
            text = text.replace(literal, '{}')
        match = re.search(r'    function glyph\(id: string\): string \{[\s\S]*?\n    \}', text)
        if not match:
            raise ValueError('Unknown glyph function shape')
        body = re.sub(r'case "[^"\n]+": return "[^"\n]*";\s*', '', match[0])
        return text[:match.start()] + body + text[match.end():]
    try:
        return strip(old) == strip(new)
    except ValueError:
        return False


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
        # This is intentionally narrower than a CMake parser. Multiline quoted
        # or bracket arguments could hide command-looking text, so fail closed.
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
    # Historical name retained for callers.
    return registered_timeout_changes(old, new) is not None


def inventory(cmake, reader):
    targets = {}
    for target, source in re.findall(r'qt_add_executable\(([\w-]+) (tests/\w+\.cpp)\)', cmake):
        targets[target] = {"source": source, "functions": slots(reader(source))}
    registered = {}
    for name, command in re.findall(
            r'add_test\(NAME ([\w-]+) COMMAND ([\s\S]*?)\n?[ \t]*\)', cmake):
        wrapped = re.search(r'\$<TARGET_FILE:([\w-]+)>', command)
        registered[name] = (wrapped.group(1) if wrapped else
                            command.strip().split()[0])
    return targets, registered


def plan(root, base, head=None, requested="TASK", build_dir="out/migration-verification"):
    base = git(root, "rev-parse", "--verify", f"{base}^{{commit}}").decode().strip()
    if head:
        head = git(root, "rev-parse", "--verify", f"{head}^{{commit}}").decode().strip()
    args = ["diff", "--no-ext-diff", "--name-only", "-z", base]
    if head:
        args.append(head)
    paths = set(filter(None, git(root, *args).decode().split('\0')))
    if head is None:
        paths.update(filter(None, git(root, "ls-files", "--others", "--exclude-standard", "-z")
                            .decode().split('\0')))
    reader = lambda path: read_at(root, head, path)
    targets, registered = inventory(reader("CMakeLists.txt"), reader)
    required, reasons, high = {}, [], []
    gate = GATES.index(requested)
    visual = "NONE"
    configure = False
    build = set()
    def require(target, functions=None):
        if target not in targets:
            high.append(f"Missing Qt test target {target}")
            return
        if functions is not None:
            functions = [f.removesuffix('_data') for f in functions]
            missing = set(functions) - set(targets[target]['functions'])
            if missing:
                high.append(f"Missing Qt functions {target}: {sorted(missing)}")
            functions = sorted(set(functions) - missing)
        if target in required and (required[target] is None or functions is None):
            required[target] = None
        elif target in required:
            required[target] = sorted(set(required[target] + functions))
        else:
            required[target] = functions
        build.add(target)

    for path in sorted(paths):
        old, new = read_at(root, base, path), reader(path)
        if path.startswith('docs/') or path in ('README.md', 'AGENTS.md'):
            continue
        if path in ('scripts/agent/validation-plan.py', 'scripts/agent/test-validation-plan.py',
                    'scripts/agent/check-handoff.py', 'scripts/agent/test-handoff.py',
                    'scripts/agent/check-mermaid.mjs', 'scripts/agent/run-core-smoke.py'):
            reasons.append('Validation/recovery tooling: its own tests + static handoff')
            continue
        if path in VISUAL_QUALIFICATION_TOOLS:
            reasons.append('External Classic visual qualification tooling: syntax + controlled execution')
            continue
        if path == '.github/workflows/static-quality.yml':
            gate = max(gate, 1)
            reasons.append('Static CI changed: run its local checks and exact hosted checkpoint')
            continue
        if path == 'CMakeLists.txt':
            configure = True
            timeout_tests = registered_timeout_changes(old, new)
            if timeout_tests is not None:
                gate = max(gate, 1)
                for test_name in timeout_tests:
                    target = registered.get(test_name)
                    if target not in targets:
                        high.append(f'Cannot map CTest watchdog to Qt test target: {test_name}')
                    else:
                        require(target)
                reasons.append('Only registered CTest timeout/comment changed; registration/environment unchanged')
            else:
                high.append('Build/target/test registration or dependency discovery changed')
        elif path == 'commands/CommandRegistry.cpp' and local_registry(old, new):
            gate = max(gate, 1)
            require('formatting-tests')
            require('design-lab-tests', ['classicKeyboardAndAccessibility', 'classicReferenceStructureAndSizes'])
            for function in ('classicStrikeoutWorkflow', 'classicEscapementWorkflow'):
                if function in targets['design-lab-tests']['functions']:
                    require('design-lab-tests', [function])
            build.update(('libreoffice-modern', 'lm-lok-worker'))
            reasons.append('Proven local native-bool command additions; shared dispatch/state logic unchanged')
        elif path == 'qml/ClassicReference.js' and reference_mapping_only(old, new):
            visual = 'SHARED' if visual == 'SHARED' else 'LOCAL'
            require('design-lab-tests', ['classicReferenceStructureAndSizes', 'classicToolbarSeparators'])
            build.add('libreoffice-modern')
            reasons.append('Only Registry mapping changed; official order/visibility/source/layout unchanged')
        elif path == 'qml/components/LmTheme.qml' and theme_labels_only(old, new):
            visual = 'SHARED' if visual == 'SHARED' else 'LOCAL'
            require('design-lab-tests', ['classicKeyboardAndAccessibility'])
            build.add('libreoffice-modern')
            reasons.append('Literal command labels/icon text only; geometry/theme tokens unchanged')
        elif path.startswith(('qml/', 'models/')):
            visual = 'SHARED'
            high.append(f'Shared visual/layout/resource dependency: {path}')
        elif path in ('scripts/generate-fixtures.py', 'tests/verify_reset_odt.py'):
            require('formatting-tests')
            reasons.append('Shared generated documents/ODF checker: complete formatting suite; no production visual change')
        elif path.startswith('tests/') and path.endswith('.cpp'):
            matches = [t for t, info in targets.items() if info['source'] == path]
            if not matches:
                high.append(f'Unknown test registration: {path}')
            for target in matches:
                functions, shared = affected_slots(old, new)
                require(target, None if shared or not functions else functions)
                if shared:
                    reasons.append(f'Shared test setup/helper changed: {target} suite')
        elif path == 'scripts/ui/extract-classic-reference.py':
            # Only the existing UNO->Registry literal mapping is allowed local.
            def strip(text):
                for name in LOCAL_TOGGLES:
                    text = re.sub(r"\('[^']+','" + re.escape(name) + r"'\),?", '', text)
                return text
            if strip(old) == strip(new):
                require('design-lab-tests', ['classicReferenceStructureAndSizes'])
                visual = 'SHARED' if visual == 'SHARED' else 'LOCAL'
            else:
                high.append('Official UI generator logic/source changed')
        elif path.startswith(('engine/', 'document/', 'commands/', 'scripts/runtime/')) or path == 'main.cpp':
            high.append(f'Shared runtime/state/save/input/render/profile/lifecycle path: {path}')
        else:
            high.append(f'Unknown dependency, needs investigation: {path}')

    if any('formatting-tests' == t for t in required):
        require('formatting-tests', [f for f in ('registryFontWorkflow', 'readOnlyRejectsFormatting')
                                    if f in targets['formatting-tests']['functions']])
    if requested in ('FEATURE', 'PRODUCT_BATCH') and 'formatting-tests' in required:
        require('formatting-tests')
        reasons.append('Feature checkpoint: complete related native formatting suite, not unrelated visual matrix')
    if requested == 'PRODUCT_BATCH' and not high:
        gate = max(gate, 2)
        for target in tuple(required):
            if target != 'design-lab-tests':
                require(target)
        reasons.append('Product Batch checkpoint: complete related suites + Shared Core Smoke + related DPR2; no unrelated full CTest')
    if high or requested == GATES[-1]:
        gate = len(GATES) - 1
        require('logic-hardening-tests')
        require('foundation-tests')
        require('validation-tests')
        if visual == 'SHARED' or requested == GATES[-1]:
            require('design-lab-tests')
        build = {'ALL'}
        reasons += high or ['Explicit Milestone/high-risk escalation']
    elif paths and not reasons:
        reasons.append('Documentation only; application build/GUI/CTest NOT RUN')
    if gate in (1, 2):
        reasons.append('Fresh fetch, competition/FF check and exact hosted CI at checkpoint')
    commands = []
    if configure:
        commands.append(['cmake', '-S', '.', '-B', build_dir, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=RelWithDebInfo'])
    if build:
        commands.append(['cmake', '--build', build_dir, *([] if 'ALL' in build else ['--target', *sorted(build)]), '-j4'])
    if gate == len(GATES) - 1:
        commands.append(['ctest', '--test-dir', build_dir, '--output-on-failure', '-j4'])
        if visual == 'SHARED' or requested == GATES[-1]:
            commands.append(['env', 'QT_SCALE_FACTOR=2', 'LM_DESIGN_EVIDENCE=<owned-dpr2-run>',
                             f'{build_dir}/design-lab-tests'])
    else:
        wayland_targets = {
            'foundation-tests', 'validation-tests', 'image-tests',
            'table-tests', 'accessibility-tests',
        }
        aggregate_timeouts = {
            'design-lab-tests': 720, 'formatting-tests': 2370,
            'logic-hardening-tests': 270, 'render-hardening-tests': 150,
            'foundation-tests': 420, 'validation-tests': 240,
        }
        for target, functions in sorted(required.items()):
            mode = '--gui-only' if target in wayland_targets else '--offscreen'
            timeout = aggregate_timeouts.get(target, 300) if not functions else 300
            commands.append([
                'python3', 'scripts/test/run-isolated-gui-tests.py',
                '--owned-base', '.local/isolated-gui', mode,
                '--timeout', str(timeout), '--', f'{build_dir}/{target}',
                *(functions or []),
            ])
        if gate in (1, 2) and required:
            commands.append([
                'python3', 'scripts/test/run-isolated-gui-tests.py',
                '--owned-base', '.local/isolated-gui', '--gui-only',
                '--timeout', '720', '--', 'python3',
                'scripts/agent/run-core-smoke.py', '--build-dir', build_dir,
                '--output', '<new-owned-smoke-run>',
            ])
        if gate == 2 and 'design-lab-tests' in required:
            functions = required['design-lab-tests'] or []
            commands.append([
                'env', 'QT_SCALE_FACTOR=2',
                'LM_DESIGN_EVIDENCE=<owned-related-dpr2-run>', 'python3',
                'scripts/test/run-isolated-gui-tests.py', '--owned-base',
                '.local/isolated-gui', '--offscreen', '--timeout', '720', '--',
                f'{build_dir}/design-lab-tests', *functions,
            ])
    fingerprint = hashlib.sha256()
    for path in sorted(paths):
        fingerprint.update(path.encode()); fingerprint.update(b'\0')
        fingerprint.update(reader(path).encode('utf-8', errors='surrogateescape'))
    static = ['git diff --check']
    if any(p.startswith('docs/') or p in ('AGENTS.md', 'README.md') for p in paths):
        static.append('python3 scripts/agent/check-handoff.py --static-only')
    if any(p.startswith('scripts/agent/') for p in paths):
        static.append('python3 scripts/agent/test-validation-plan.py')
    if any(p in paths for p in ('scripts/agent/check-handoff.py', 'scripts/agent/test-handoff.py',
                               '.github/workflows/static-quality.yml')):
        static += ['python3 scripts/agent/test-handoff.py', 'python3 scripts/ui/test-classic-icons.py',
                   'python3 scripts/agent/test-validation-plan.py']
    if 'docs/agent/ROADMAP.md' in paths or '.github/workflows/static-quality.yml' in paths:
        static.append('node scripts/agent/check-mermaid.mjs <mermaid-node-modules> docs/agent/ROADMAP.md')
    return {
        'risk': 'HIGH' if gate == len(GATES) - 1 else ('MEDIUM' if required else 'LOW'),
        'gate': GATES[gate], 'base': base, 'head': head or git(root, 'rev-parse', 'HEAD').decode().strip(),
        'comparison': 'committed range' if head else 'base to working tree, including nonignored untracked files',
        'changedContentSha256': fingerprint.hexdigest(), 'changedAreas': sorted(paths),
        'impactFamilies': sorted({impact_family(path) for path in paths}),
        'visualImpact': visual, 'configureRequired': configure, 'buildTargets': sorted(build),
        'requiredTests': [{'target': t, 'functions': f or 'ALL'} for t, f in sorted(required.items())],
        'registeredCTest': registered, 'commands': commands,
        'staticChecks': sorted(set(static)),
        'optionalTests': ['Evidence-driven adjacent interaction/accessibility or extra DPR function'],
        'notRequired': ([] if gate == len(GATES) - 1 else ['full CTest', 'full Design Lab DPR matrix', 'all PNG hash inventory', 'ui-previews publishing'])
                       + (['per-task push/CI/STATE history'] if gate == 0 else []),
        'reason': reasons or ['No changes'],
        'escalationConditions': ['Relevant/unknown failure, unknown dependency or shared helper impact overrides this advice',
                                 'Known unrelated failure needs fingerprint/dependency evidence; preserve it in Repository Health',
                                 'Only escalate known risk; --gate cannot downgrade automatic HIGH',
                                 'High-risk: full registered CTest + relevant DPR/Writer/fault evidence; reviewer if applicable',
                                 'Source/binary/runtime identity and negative logs required; no historical PASS promotion'],
        'execution': 'NOT RUN: planner is read-only; commands need validated runtime, generated fixtures, isolated profiles and serial GUI',
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base', required=True)
    parser.add_argument('--head', help='Replay a committed range; default includes working tree')
    parser.add_argument('--gate', choices=('task', 'feature', 'batch', 'milestone'), default='task')
    parser.add_argument('--build-dir', default='out/migration-verification')
    parser.add_argument('--json', action='store_true')
    args = parser.parse_args()
    root = Path(git(Path.cwd(), 'rev-parse', '--show-toplevel').decode().strip())
    try:
        result = plan(root, args.base, args.head,
                      GATES[('task', 'feature', 'batch', 'milestone').index(args.gate)],
                      args.build_dir)
    except (subprocess.CalledProcessError, OSError, UnicodeError) as error:
        parser.exit(2, f'Cannot safely plan: {error}\n')
    if args.json:
        print(json.dumps(result, ensure_ascii=False, indent=2))
    else:
        for key in ('risk', 'gate', 'changedAreas', 'impactFamilies', 'visualImpact', 'buildTargets', 'requiredTests', 'staticChecks',
                    'optionalTests', 'notRequired', 'reason', 'escalationConditions', 'execution'):
            print(f'{re.sub(r"(?<!^)(?=[A-Z])", " ", key).upper()}: {result[key]}')
        print('COMMANDS (advice only):')
        for command in result['commands']:
            print(' ', shlex.join(command))


if __name__ == '__main__':
    main()
