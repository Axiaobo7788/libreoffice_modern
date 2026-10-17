#!/usr/bin/env python3
"""Reject identity-coupled tracked source and new legacy bilingual QML calls."""
from __future__ import annotations

import re
import socket
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TEXT_SUFFIXES = {'.cpp', '.h', '.hpp', '.qml', '.js', '.py', '.sh', '.cmake',
                 '.json', '.xml', '.ts', '.yml', '.yaml'}
LEGACY_LIMITS = {
    'qml/DesignLab.qml': 37,
    'qml/Main.qml': 169,
    'qml/components/LmClassicChrome.qml': 12,
    'qml/components/LmClassicColorPicker.qml': 5,
    'qml/components/LmClassicSidebar.qml': 50,
    'qml/components/LmColorPicker.qml': 2,
    'qml/components/LmCommandBar.qml': 2,
    'qml/components/LmCommandPalette.qml': 2,
    'qml/components/LmDocumentTabs.qml': 1,
    'qml/components/LmDocumentView.qml': 3,
    'qml/components/LmFindBar.qml': 16,
    'qml/components/LmFontPicker.qml': 1,
    'qml/components/LmFontSelector.qml': 10,
    'qml/components/LmInspector.qml': 4,
    'qml/components/LmNavigator.qml': 2,
    'qml/components/LmReplaceDialog.qml': 16,
    'qml/components/LmSplitButton.qml': 1,
    'qml/components/LmStatusBar.qml': 9,
}
PATH_ALLOWLIST = {
    ('scripts/agent/check-source-privacy.py', '/home/private'),
    ('scripts/ui/test-evidence-publisher.py', '/home/private'),
}


def git(*args: str) -> str:
    return subprocess.run(['git', *args], cwd=ROOT, check=True, text=True,
                          stdout=subprocess.PIPE, stderr=subprocess.DEVNULL).stdout.strip()


def tracked_source() -> list[Path]:
    paths = []
    for value in git('ls-files', '-z', '--cached', '--others', '--exclude-standard').split('\0'):
        if not value:
            continue
        path = Path(value)
        if path.parts[0] in {'docs', 'third_party'} or path.parts[:2] == ('engine', 'lok25'):
            continue
        if path.name == 'CMakeLists.txt' or path.suffix.lower() in TEXT_SUFFIXES:
            paths.append(path)
    return paths


def github_owner() -> str:
    remote = git('remote', 'get-url', 'origin')
    match = re.fullmatch(r'(?:https://github\.com/|git@github\.com:|ssh://git@github\.com/)([^/]+)/[^/]+?(?:\.git)?/?', remote, re.IGNORECASE)
    return match.group(1) if match else ''


def identity_literals() -> set[str]:
    values = {github_owner(), socket.gethostname()}
    for key in ('user.name', 'user.email'):
        try:
            values.add(git('config', '--get', key))
        except subprocess.CalledProcessError:
            pass
    return {value for value in values if len(value) >= 5}


def main() -> int:
    errors: list[str] = []
    home_patterns = [
        re.compile(r'/home/([A-Za-z0-9._-]+)'),
        re.compile(r'/Users/([A-Za-z0-9._-]+)'),
        re.compile(r'[A-Za-z]:[\\\\/]Users[\\\\/]([A-Za-z0-9._-]+)', re.IGNORECASE),
    ]
    identities = identity_literals()
    sources = tracked_source()
    for path in sources:
        relative = path.as_posix()
        try:
            text = (ROOT / path).read_text(encoding='utf-8')
        except UnicodeDecodeError:
            continue
        for line_number, line in enumerate(text.splitlines(), 1):
            for identity in identities:
                if identity.casefold() in line.casefold():
                    errors.append(f'{relative}:{line_number}: personal identity {identity!r}')
            for pattern in home_patterns:
                for match in pattern.finditer(line):
                    literal = match.group(0)
                    if (relative, literal) not in PATH_ALLOWLIST:
                        errors.append(f'{relative}:{line_number}: absolute user-home path {literal!r}')
        if path.suffix in {'.qml', '.js'}:
            count = text.count('LmTheme.tr(')
            limit = LEGACY_LIMITS.get(relative, 0)
            if count > limit:
                errors.append(f'{relative}: new LmTheme.tr debt ({count} > {limit})')
    if errors:
        print('Source privacy/i18n guard failed:')
        print('\n'.join(f'- {error}' for error in errors))
        return 1
    print(f'Source privacy/i18n guard passed: {len(sources)} tracked text files; '
          f'{sum(LEGACY_LIMITS.values())} legacy calls capped and may only decrease.')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
