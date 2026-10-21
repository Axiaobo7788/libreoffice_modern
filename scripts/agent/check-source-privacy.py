#!/usr/bin/env python3
"""Reject identity-coupled source and non-catalogue translation ownership."""
from __future__ import annotations

import re
import socket
import subprocess
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TEXT_SUFFIXES = {'.cpp', '.h', '.hpp', '.qml', '.js', '.py', '.sh', '.cmake',
                 '.json', '.xml', '.ts', '.yml', '.yaml'}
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
            legacy_call = 'LmTheme' + '.tr('
            legacy_locale = 'LmTheme' + '.language'
            for banned, reason in (
                    (legacy_call, 'legacy bilingual translation call'),
                    (legacy_locale, 'duplicate theme locale authority'),
                    ('menuNames' + 'Zh', 'inline target-language label map')):
                if banned in text:
                    errors.append(f'{relative}: {reason}')
            if re.search(r'\b(?:language|locale)\s*[!=]==?\s*[\"\']zh(?:_CN)?[\"\']', text):
                errors.append(f'{relative}: manual Chinese UI language branch')
            if re.search(r'\bzh\s*:\s*[\"\']', text):
                errors.append(f'{relative}: inline zh target-language field')
        # Keep this ownership check narrower than an ASCII-only policy: controlled
        # documents, Unicode fixtures and multilingual sample content are valid.
        # Target-language UI literals and translation-call source text are not.
        if path.suffix == '.qml':
            for line_number, line in enumerate(text.splitlines(), 1):
                if not re.search(r'[\u3400-\u9fff]', line):
                    continue
                if (re.search(r'\b(?:qsTr|qsTranslate|qsTrId)\s*\(', line)
                        or re.search(r'\b(?:text|title|placeholderText|ToolTip\.text|Accessible\.(?:name|description))\s*:', line)):
                    errors.append(f'{relative}:{line_number}: target-language UI text outside catalogue')
            if re.search(r'\b(?:chinese|zh(?:Cn)?)\w*(?:Labels|Strings|Translations|Map)\b\s*=\s*\{',
                         text, re.IGNORECASE):
                errors.append(f'{relative}: hard-coded target-language dictionary')
        if (path.suffix in {'.cpp', '.h', '.hpp'} and path.parts[0] != 'tests'
                and path.parts[:2] != ('engine', 'lok25')):
            for line_number, line in enumerate(text.splitlines(), 1):
                if (re.search(r'[\u3400-\u9fff]', line)
                        and re.search(r'\b(?:tr|translate)\s*\(', line)):
                    errors.append(f'{relative}:{line_number}: target-language translation source')
        if relative == 'qml/components/LmTheme.qml':
            if re.search(r'\bproperty\s+string\s+language\b', text):
                errors.append(f'{relative}: duplicate theme language authority')
            if re.search(r'\bfunction\s+tr\s*\([^,]+,', text):
                errors.append(f'{relative}: legacy bilingual helper definition')
            if re.search(r'\bfunction\s+commandLabel\s*\(', text):
                errors.append(f'{relative}: hard-coded command-label translation map')

    catalogue = ROOT / 'translations/libreoffice_modern_zh_CN.ts'
    try:
        root = ET.parse(catalogue).getroot()
        if root.get('version') != '2.1' or root.get('language') != 'zh_CN' or root.get('sourcelanguage') != 'en':
            errors.append('translations/libreoffice_modern_zh_CN.ts: wrong Qt Linguist locale identity')
        for context in root.findall('context'):
            name = context.findtext('name', '')
            for message in context.findall('message'):
                source = message.findtext('source', '')
                translation = message.find('translation')
                if re.search(r'[\u3400-\u9fff]', source):
                    errors.append(f'{catalogue.relative_to(ROOT)}: non-English source in {name}: {source!r}')
                if translation is None:
                    errors.append(f'{catalogue.relative_to(ROOT)}: missing translation element in {name}: {source!r}')
                    continue
                state = translation.get('type', '')
                if state in {'vanished', 'obsolete'}:
                    errors.append(f'{catalogue.relative_to(ROOT)}: stale {state} message in {name}: {source!r}')
                if state == 'unfinished' and name != 'CommandLabels':
                    errors.append(f'{catalogue.relative_to(ROOT)}: unfinished zh_CN application string in {name}: {source!r}')
                if name == 'CommandLabels' and message.find('translatorcomment') is None:
                    errors.append(f'{catalogue.relative_to(ROOT)}: command label lacks provenance note: {source!r}')
    except (ET.ParseError, OSError) as error:
        errors.append(f'translations/libreoffice_modern_zh_CN.ts: invalid Qt Linguist document: {error}')
    if errors:
        print('Source privacy/i18n guard failed:')
        print('\n'.join(f'- {error}' for error in errors))
        return 1
    print(f'Source privacy/i18n guard passed: {len(sources)} tracked text files; '
          'legacy bilingual production calls are zero.')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
