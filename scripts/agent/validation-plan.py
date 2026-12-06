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
    helper_block = re.compile(
        r'^(?P<prefix>[ \t]*lm_register_ctest\()'
        r'(?P<body>[^()]*)'
        r'(?P<suffix>\)[ \t]*(?:#[^\r\n]*)?)'
        r'(?P<ending>\r?\n|$)', re.M)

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

        def _strip_inline_cmake_comments(raw_body):
            stripped_lines = []
            for ln in raw_body.splitlines(keepends=True):
                ending = ''
                if ln.endswith('\r\n'):
                    core, ending = ln[:-2], '\r\n'
                elif ln.endswith('\n'):
                    core, ending = ln[:-1], '\n'
                else:
                    core = ln
                out = []
                in_quote = False
                k = 0
                had_comment = False
                while k < len(core):
                    ch = core[k]
                    if ch == '\\' and in_quote and k + 1 < len(core):
                        out.append(ch)
                        out.append(core[k + 1])
                        k += 2
                        continue
                    if ch == '"':
                        in_quote = not in_quote
                        out.append(ch)
                        k += 1
                        continue
                    if ch == '#' and not in_quote:
                        had_comment = True
                        break
                    out.append(ch)
                    k += 1
                cleaned_core = ''.join(out)
                if had_comment:
                    cleaned_core = cleaned_core.rstrip(' \t')
                stripped_lines.append(cleaned_core + ending)
            return ''.join(stripped_lines)

        def replace_helper(match):
            body = _strip_inline_cmake_comments(match.group('body'))
            # Reject timeout tokens hidden inside quoted arguments.
            unquoted = re.sub(r'"(?:\\.|[^"\\])*"', '""', body)
            names = re.findall(r'(?<!\S)NAME\s+([A-Za-z0-9_.-]+)(?=\s|$)', unquoted)
            if len(names) != 1:
                raise ValueError('lm_register_ctest must declare a single NAME')
            target = names[0]
            seen_keys = set()

            def replace_helper_timeout(tmatch):
                key = tmatch.group('key')
                if key in seen_keys:
                    raise ValueError(f'Repeated {key} in lm_register_ctest({target})')
                seen_keys.add(key)
                watchdogs.append(((target,), int(tmatch.group('value'))))
                return tmatch.group('prefix') + '<timeout>'

            # Mask quoted values while normalizing only top-level timeout keywords.
            parts = re.split(r'("(?:\\.|[^"\\])*")', body)
            for idx in range(0, len(parts), 2):
                parts[idx] = re.sub(
                    r'(?P<prefix>(?<!\S)(?P<key>LAUNCHER_TIMEOUT|CTEST_TIMEOUT)[ \t]+)(?P<value>[0-9]+)(?=\s|$)',
                    replace_helper_timeout,
                    parts[idx],
                )
            return match.group('prefix') + ''.join(parts) + match.group('suffix') + match.group('ending')

        normalized = helper_block.sub(replace_helper, normalized)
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


def _strip_cmake_comments_and_functions(text):
    cleaned_lines = []
    for line in text.splitlines():
        out = []
        in_quote = False
        i = 0
        while i < len(line):
            c = line[i]
            if c == '\\' and in_quote and i + 1 < len(line):
                out.append(c)
                out.append(line[i + 1])
                i += 2
                continue
            if c == '"':
                in_quote = not in_quote
                out.append(c)
                i += 1
                continue
            if c == '#' and not in_quote:
                break
            out.append(c)
            i += 1
        cleaned_lines.append(''.join(out))
    cleaned = '\n'.join(cleaned_lines)
    # Remove function(...) ... endfunction() and macro(...) ... endmacro() bodies.
    result = []
    depth = 0
    for line in cleaned.splitlines():
        low = line.strip().lower()
        if re.match(r'^(?:function|macro)\s*\(', low):
            depth += 1
            continue
        if re.match(r'^(?:endfunction|endmacro)\s*\(', low):
            depth = max(0, depth - 1)
            continue
        if depth == 0:
            result.append(line)
    return '\n'.join(result)


def _tokenize_cmake(text):
    tokens = []
    i = 0
    n = len(text)
    while i < n:
        while i < n and text[i] in ' \t\r\n':
            i += 1
        if i >= n:
            break
        if text[i] == '"':
            i += 1
            buf = []
            while i < n:
                if text[i] == '\\' and i + 1 < n:
                    buf.append(text[i + 1])
                    i += 2
                    continue
                if text[i] == '"':
                    i += 1
                    break
                buf.append(text[i])
                i += 1
            tokens.append(''.join(buf))
        else:
            start = i
            while i < n and text[i] not in ' \t\r\n':
                i += 1
            tokens.append(text[start:i])
    return tokens


def _collect_cmake_units(cmake, reader):
    units = [('', cmake)]
    seen_paths = {'CMakeLists.txt'}
    queue = [('', cmake)]
    while queue:
        base_dir, text = queue.pop(0)
        stripped = _strip_cmake_comments_and_functions(text)
        for sub in re.findall(r'add_subdirectory\(\s*"?([^"\s\)]+)"?\s*\)', stripped):
            sub_dir = f'{base_dir}/{sub}'.strip('/') if base_dir else sub.strip('/')
            cmake_rel = f'{sub_dir}/CMakeLists.txt'
            if cmake_rel in seen_paths:
                continue
            sub_text = reader(cmake_rel)
            if sub_text:
                seen_paths.add(cmake_rel)
                units.append((sub_dir, sub_text))
                queue.append((sub_dir, sub_text))
        for inc in re.findall(r'include\(\s*"?([^"\s\)]+\.cmake)"?\s*\)', stripped):
            inc_clean = re.sub(r'^\$\{CMAKE_CURRENT_SOURCE_DIR\}/', '', inc)
            inc_clean = re.sub(r'^\$\{PROJECT_SOURCE_DIR\}/', '', inc_clean)
            if inc.startswith('${PROJECT_SOURCE_DIR}/'):
                inc_rel = inc_clean
            else:
                inc_rel = f'{base_dir}/{inc_clean}'.strip('/') if base_dir else inc_clean
            if inc_rel in seen_paths or not inc_rel.startswith('tests/'):
                continue
            inc_text = reader(inc_rel)
            if inc_text:
                seen_paths.add(inc_rel)
                units.append((base_dir, inc_text))
                queue.append((base_dir, inc_text))
    return units


def inventory(cmake, reader):
    targets = {}
    registered = {}

    def resolve_source(base_dir, src):
        if src.startswith('tests/'):
            return src
        return f'{base_dir}/{src}'.strip('/') if base_dir else src

    for base_dir, unit_text in _collect_cmake_units(cmake, reader):
        stripped = _strip_cmake_comments_and_functions(unit_text)

        for match in re.finditer(r'\bqt_add_executable\(\s*([\w-]+)\s+([\s\S]*?)\)', stripped):
            target = match.group(1)
            toks = _tokenize_cmake(match.group(2))
            srcs = [
                resolve_source(base_dir, t) for t in toks
                if t.endswith('.cpp') and not t.startswith('$')
            ]
            test_srcs = [
                s for s in srcs
                if s.startswith('tests/') and s != 'tests/GuiTestIsolation.cpp'
                and not s.startswith('tests/support/')
            ]
            if test_srcs:
                funcs = []
                for s in test_srcs:
                    funcs.extend(slots(reader(s)))
                targets[target] = {
                    'source': test_srcs[0],
                    'sources': test_srcs,
                    'functions': funcs,
                }

        for match in re.finditer(r'\blm_add_test_executable\(\s*([\w-]+)\s+([\s\S]*?)\)', stripped):
            target = match.group(1)
            toks = _tokenize_cmake(match.group(2))
            kw_stops = {
                'SOURCES', 'LINKS', 'EXTRA_DEFS', 'NEEDS_WORKER', 'NEEDS_QML',
                'NEEDS_TRANSLATIONS', 'NEEDS_ORACLES', 'NEEDS_SOURCE_COMMIT',
                'NO_BACKEND',
            }
            srcs = []
            if 'SOURCES' in toks:
                idx = toks.index('SOURCES') + 1
                while idx < len(toks) and toks[idx] not in kw_stops:
                    if toks[idx].endswith('.cpp') and not toks[idx].startswith('$'):
                        srcs.append(resolve_source(base_dir, toks[idx]))
                    idx += 1
            test_srcs = [
                s for s in srcs
                if s.startswith('tests/') and s != 'tests/GuiTestIsolation.cpp'
                and not s.startswith('tests/support/')
            ]
            if test_srcs:
                funcs = []
                for s in test_srcs:
                    funcs.extend(slots(reader(s)))
                targets[target] = {
                    'source': test_srcs[0],
                    'sources': test_srcs,
                    'functions': funcs,
                }

        for name, command in re.findall(
                r'add_test\(NAME ([\w-]+) COMMAND ([\s\S]*?)\n?[ \t]*\)', stripped):
            wrapped = re.search(r'\$<TARGET_FILE:([\w-]+)>', command)
            registered[name] = (wrapped.group(1) if wrapped else
                                command.strip().split()[0])

        for match in re.finditer(r'\blm_register_ctest\(([\s\S]*?)\)', stripped):
            toks = _tokenize_cmake(match.group(1))
            def single(key):
                return toks[toks.index(key) + 1] if key in toks and toks.index(key) + 1 < len(toks) else None
            name = single('NAME')
            if not name:
                continue
            target = single('TARGET')
            mode = single('MODE')
            if target:
                registered[name] = target
            elif single('PYTHON_SCRIPT'):
                if mode == 'PURE':
                    registered[name] = '${Python3_EXECUTABLE}'
                elif mode in ('OFFSCREEN_PRIVATE', 'WORKER_PRIVATE'):
                    registered[name] = '${LM_OFFSCREEN_LAUNCHER}'
                elif mode == 'GUI_PRIVATE':
                    registered[name] = '${LM_GUI_ONLY_LAUNCHER}'
                elif mode == 'NATIVE_IME_PRIVATE':
                    registered[name] = '${LM_FCITX_LAUNCHER}'
                else:
                    registered[name] = '${Python3_EXECUTABLE}'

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

    def require_ui_functions(functions=None):
        if 'design-lab-tests' in targets:
            require('design-lab-tests', functions)
            return
        if functions is None:
            ui_targets = sorted(t for t in targets if t.startswith('classic-') and t.endswith('-ui-tests'))
            if ui_targets:
                for ui_target in ui_targets:
                    require(ui_target)
            else:
                require('classic-shell-chrome-ui-tests')
            return
        for fn in functions:
            base_fn = fn.removesuffix('_data')
            owners = sorted(
                t for t, info in targets.items()
                if t.startswith('classic-') and t.endswith('-ui-tests') and base_fn in info['functions']
            )
            if owners:
                for owner in owners:
                    require(owner, [base_fn])
            else:
                require('classic-shell-chrome-ui-tests', [base_fn])

    def require_formatting():
        if 'formatting-tests' in targets:
            require('formatting-tests')
        else:
            require('writer-character-styles-tests')
            require('writer-paragraph-lists-tests')

    for path in sorted(paths):
        old, new = read_at(root, base, path), reader(path)
        if path.startswith('docs/') or path in ('README.md', 'AGENTS.md'):
            continue
        if path in ('scripts/agent/validation-plan.py', 'scripts/agent/test-validation-plan.py',
                    'scripts/agent/check-handoff.py', 'scripts/agent/test-handoff.py',
                    'scripts/agent/check-mermaid.mjs', 'scripts/agent/run-core-smoke.py',
                    'scripts/test/verify-test-inventory.py') or path.startswith('tests/inventory/'):
            reasons.append('Validation/recovery/inventory tooling: its own tests + static handoff')
            continue
        if path in VISUAL_QUALIFICATION_TOOLS:
            reasons.append('External Classic visual qualification tooling: syntax + controlled execution')
            continue
        if path == '.github/workflows/static-quality.yml':
            gate = max(gate, 1)
            reasons.append('Static CI changed: run its local checks and exact hosted checkpoint')
            continue
        if path == 'CMakeLists.txt' or (path.startswith('tests/') and path.endswith('CMakeLists.txt')):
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
        elif path.startswith('tests/') and path.endswith('.cmake'):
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
                reasons.append('Only registered CTest timeout/comment changed in test CMake shard')
            else:
                high.append(f'Test CMake helper changed: {path}')
        elif path == 'commands/CommandRegistry.cpp' and local_registry(old, new):
            gate = max(gate, 1)
            require_formatting()
            ui_fns = ['classicKeyboardAndAccessibility', 'classicReferenceStructureAndSizes']
            for function in ('classicStrikeoutWorkflow', 'classicEscapementWorkflow'):
                if any(function in info['functions'] for t, info in targets.items()
                       if t == 'design-lab-tests' or (t.startswith('classic-') and t.endswith('-ui-tests'))):
                    ui_fns.append(function)
            require_ui_functions(ui_fns)
            build.update(('libreoffice-modern', 'lm-lok-worker'))
            reasons.append('Proven local native-bool command additions; shared dispatch/state logic unchanged')
        elif path == 'qml/ClassicReference.js' and reference_mapping_only(old, new):
            visual = 'SHARED' if visual == 'SHARED' else 'LOCAL'
            require_ui_functions(['classicReferenceStructureAndSizes', 'classicToolbarSeparators'])
            build.add('libreoffice-modern')
            reasons.append('Only Registry mapping changed; official order/visibility/source/layout unchanged')
        elif path == 'qml/components/LmTheme.qml' and theme_labels_only(old, new):
            visual = 'SHARED' if visual == 'SHARED' else 'LOCAL'
            require_ui_functions(['classicKeyboardAndAccessibility'])
            build.add('libreoffice-modern')
            reasons.append('Literal command labels/icon text only; geometry/theme tokens unchanged')
        elif path.startswith(('qml/', 'models/')):
            visual = 'SHARED'
            high.append(f'Shared visual/layout/resource dependency: {path}')
        elif path in ('scripts/generate-fixtures.py', 'tests/verify_reset_odt.py'):
            require_formatting()
            reasons.append('Shared generated documents/ODF checker: complete formatting suite; no production visual change')
        elif path.startswith('tests/') and path.endswith('.cpp'):
            if path.startswith('tests/support/') or path == 'tests/GuiTestIsolation.cpp':
                high.append(f'Shared test support changed: {path}')
                continue
            matches = [t for t, info in targets.items()
                       if path in info.get('sources', [info['source']])]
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
                require_ui_functions(['classicReferenceStructureAndSizes'])
                visual = 'SHARED' if visual == 'SHARED' else 'LOCAL'
            else:
                high.append('Official UI generator logic/source changed')
        elif path.startswith(('engine/', 'document/', 'commands/', 'scripts/runtime/')) or path == 'main.cpp':
            high.append(f'Shared runtime/state/save/input/render/profile/lifecycle path: {path}')
        else:
            high.append(f'Unknown dependency, needs investigation: {path}')

    for fmt_target in ('formatting-tests', 'writer-character-styles-tests'):
        if fmt_target in required and fmt_target in targets:
            require(fmt_target, [f for f in ('registryFontWorkflow', 'readOnlyRejectsFormatting')
                                 if f in targets[fmt_target]['functions']])
    if requested in ('FEATURE', 'PRODUCT_BATCH'):
        expanded_formatting = False
        for fmt_target in ('formatting-tests', 'writer-character-styles-tests',
                           'writer-paragraph-lists-tests'):
            if fmt_target in required:
                require(fmt_target)
                expanded_formatting = True
        if expanded_formatting:
            reasons.append('Feature checkpoint: complete related native formatting suite, not unrelated visual matrix')
    if requested == 'PRODUCT_BATCH' and not high:
        gate = max(gate, 2)
        for target in tuple(required):
            if target != 'design-lab-tests' and not (target.startswith('classic-') and target.endswith('-ui-tests')):
                require(target)
        reasons.append('Product Batch checkpoint: complete related suites + Shared Core Smoke + related DPR2; no unrelated full CTest')
    if high or requested == GATES[-1]:
        gate = len(GATES) - 1
        if 'logic-hardening-tests' in targets:
            require('logic-hardening-tests')
        else:
            for core_target in ('protocol-schema-tests', 'history-invariant-tests',
                                'rendering-invalidation-tests', 'session-lifecycle-tests'):
                require(core_target)
        require('foundation-tests')
        require('validation-tests')
        if visual == 'SHARED' or requested == GATES[-1]:
            if 'design-lab-tests' in targets:
                require('design-lab-tests')
            else:
                require('classic-shell-chrome-ui-tests')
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
            dpr2_binary = 'design-lab-tests' if 'design-lab-tests' in targets else 'classic-shell-chrome-ui-tests'
            commands.append(['env', 'QT_SCALE_FACTOR=2', 'LM_DESIGN_EVIDENCE=<owned-dpr2-run>',
                             f'{build_dir}/{dpr2_binary}'])
    else:
        wayland_targets = {
            'foundation-tests', 'validation-tests', 'image-tests',
            'table-tests', 'accessibility-tests',
            'classic-wayland-feature-ui-tests',
            'writer-export-import-tests',
            'writer-table-structure-tests',
            'writer-table-format-convert-tests',
        }
        mixed_wayland_slots = {
            'classic-view-sidebar-ui-tests': {'classicFullScreenShellWorkflow'},
            'table-toolbar-tests': {
                'classicTableToolbarPrivateWaylandWorkflow',
                'classicTableDistributeRowsPrivateWaylandWorkflow',
            },
        }
        aggregate_timeouts = {
            'design-lab-tests': 720, 'formatting-tests': 2370,
            'logic-hardening-tests': 270, 'render-hardening-tests': 150,
            'foundation-tests': 480, 'validation-tests': 240,
            'image-tests': 1170,
            'classic-shell-chrome-ui-tests': 240,
            'classic-wayland-feature-ui-tests': 240,
            'writer-character-styles-tests': 1320,
            'writer-paragraph-lists-tests': 1200,
            'writer-structure-links-toc-fault-tests': 1800,
            'writer-export-import-tests': 720,
            'writer-table-structure-tests': 1680,
            'writer-table-format-convert-tests': 1980,
        }
        for target, functions in sorted(required.items()):
            needs_wayland = target in wayland_targets
            if target in mixed_wayland_slots:
                needs_wayland = not functions or bool(set(functions) & mixed_wayland_slots[target])
            mode = '--gui-only' if needs_wayland else '--offscreen'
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
        ui_dpr2_targets = [
            t for t in sorted(required)
            if t == 'design-lab-tests' or (t.startswith('classic-') and t.endswith('-ui-tests')
                                           and t != 'classic-wayland-feature-ui-tests')
        ]
        if gate == 2 and ui_dpr2_targets:
            for ui_target in ui_dpr2_targets:
                functions = required[ui_target] or []
                commands.append([
                    'env', 'QT_SCALE_FACTOR=2',
                    'LM_DESIGN_EVIDENCE=<owned-related-dpr2-run>', 'python3',
                    'scripts/test/run-isolated-gui-tests.py', '--owned-base',
                    '.local/isolated-gui', '--offscreen', '--timeout',
                    str(aggregate_timeouts.get(ui_target, 300)), '--',
                    f'{build_dir}/{ui_target}', *functions,
                ])
    fingerprint = hashlib.sha256()
    for path in sorted(paths):
        fingerprint.update(path.encode()); fingerprint.update(b'\0')
        fingerprint.update(reader(path).encode('utf-8', errors='surrogateescape'))
    static = ['git diff --check']
    if any(p.startswith('docs/') or p in ('AGENTS.md', 'README.md') for p in paths):
        static.append('python3 scripts/agent/check-handoff.py --static-only')
    if any(p.startswith(('tests/', 'scripts/test/')) for p in paths):
        static.append('python3 scripts/test/verify-test-inventory.py --strict-normal-fault')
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
