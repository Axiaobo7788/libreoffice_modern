#!/usr/bin/env python3
"""Bounded manual-page-break ODT oracle: exact text/links and original style properties."""
import hashlib
import json
import sys
from pathlib import Path
from xml.etree import ElementTree as E
from zipfile import ZipFile

NS = {'office': 'urn:oasis:names:tc:opendocument:xmlns:office:1.0',
      'text': 'urn:oasis:names:tc:opendocument:xmlns:text:1.0',
      'style': 'urn:oasis:names:tc:opendocument:xmlns:style:1.0',
      'fo': 'urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0',
      'xlink': 'http://www.w3.org/1999/xlink',
      'svg': 'urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0'}


def q(value):
    prefix, local = value.split(':'); return '{'+NS[prefix]+'}'+local


class Document:
    def __init__(self, path):
        with ZipFile(path) as archive:
            self.content = E.fromstring(archive.read('content.xml'))
            styles = E.fromstring(archive.read('styles.xml'))
        self.styles = {n.get(q('style:name')): n for tree in (styles, self.content)
                       for n in tree.iter(q('style:style'))}
        self.defaults = {n.get(q('style:family')): self.properties(n)
                         for n in styles.iter(q('style:default-style'))}
        self.faces = {n.get(q('style:name')): n.get(q('svg:font-family'), '').strip("'\"")
                      for tree in (styles, self.content) for n in tree.iter(q('style:font-face'))}
        self.body = self.content.find('office:body/office:text', NS); assert self.body is not None
        self.paragraphs = self.body.findall('text:p', NS)
        assert len(self.paragraphs) == len(list(self.body.iter(q('text:p')))), 'Unexpected nested content'
        self.text = [''.join(p.itertext()) for p in self.paragraphs]
        self.links = [(n.get(q('xlink:href')), ''.join(n.itertext())) for n in self.body.iter(q('text:a'))]

    @staticmethod
    def properties(node):
        props = {}
        for name in ('style:text-properties', 'style:paragraph-properties'):
            child = node.find(q(name))
            if child is not None: props.update(child.attrib)
        return props

    def inherited(self, name, seen=()):
        if not name or (name == 'Standard' and name not in self.styles): return {}
        assert name not in seen and name in self.styles, 'Missing/cyclic style'
        node = self.styles[name]
        props = self.inherited(node.get(q('style:parent-style-name')), seen+(name,))
        props.update(self.properties(node)); return props

    def named_parent(self, name):
        seen = set()
        while name not in ('LMBodyA', 'LMBodyB'):
            assert name and name not in seen and name in self.styles, 'Lost named paragraph style'
            seen.add(name); name = self.styles[name].get(q('style:parent-style-name'))
        return name

    def characters(self, keys):
        chars = []
        for paragraph in self.paragraphs:
            props = dict(self.defaults.get('paragraph', {}))
            props.update(self.inherited(paragraph.get(q('text:style-name'))))
            parent = self.named_parent(paragraph.get(q('text:style-name')))
            def visit(node, current, link=None):
                current = dict(current); current.update(self.inherited(node.get(q('text:style-name'))))
                if node.tag == q('text:a'): link = node.get(q('xlink:href'))
                def add(text):
                    values = {k: (self.faces.get(current.get(k), current.get(k)) if k.startswith(q('style:font-name')) else current.get(k)) for k in keys}
                    for char in text or '': chars.append((char, parent, link, values))
                add(node.text)
                for child in node: visit(child, current, link); add(child.tail)
            visit(paragraph, props)
        return chars

    def breaks(self):
        return [i for i, p in enumerate(self.paragraphs)
                if self.inherited(p.get(q('text:style-name'))).get(q('fo:break-before')) == 'page']


def verify(mode, source, paths):
    assert mode in ('end', 'start', 'middle', 'readonly') and len(paths) == 5
    original = Document(source); assert original.text == ['Alpha 中文样例。 Alpha formatting sample.', 'Beta 字体测试。']
    assert not original.breaks()
    keys = set().union(*(original.properties(n).keys() for n in original.styles.values())) - {q('fo:break-before')}
    original_chars = original.characters(keys); baseline = Document(paths[0]); checks = []; unresolved = []
    baseline_keys = keys | set().union(*(baseline.properties(n).keys() for n in baseline.styles.values()), *baseline.defaults.values())
    baseline_keys.discard(q('fo:break-before')); baseline_chars = baseline.characters(baseline_keys); native_defaults = []
    changed_text = original.text+[''] if mode == 'end' else ['']+original.text if mode == 'start' else [original.text[0][:4], original.text[0][4:], original.text[1]] if mode == 'middle' else original.text
    for index, path in enumerate(paths):
        current = Document(path); changed = index in (1, 3, 4) and mode != 'readonly'
        assert current.text == (changed_text if changed else original.text), (path, current.text)
        assert current.links == original.links, (path, 'changed links')
        current_chars = current.characters(keys)
        assert len(current_chars) == len(original_chars)
        for before, after in zip(original_chars, current_chars):
            assert before[:3] == after[:3], (path, 'changed original character/paragraph/link identity')
            for key, value in before[3].items():
                if value is not None: assert after[3].get(key) == value, (path, key, value, after[3].get(key))
                elif index == 0 and after[3].get(key) is not None: unresolved.append(key)
        actual_baseline = current.characters(baseline_keys)
        assert len(actual_baseline) == len(baseline_chars)
        for before, after in zip(baseline_chars, actual_baseline):
            assert before[:3] == after[:3], (path, 'changed baseline character identity')
            for key, value in before[3].items():
                if after[3].get(key) != value:
                    # This one native reopen materialization is recorded as unknown,
                    # not asserted equivalent or ignored across unrelated attributes.
                    assert index == 4 and key == '{urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0}opacity' and value is None and after[3].get(key) == '100%', (path, key, value, after[3].get(key))
                    native_defaults.append({'property': key, 'before': value, 'after': after[3].get(key), 'status': 'PARTIAL; default equivalence not verified'})
        expected_breaks = [2 if mode == 'end' else 1] if changed else []
        assert current.breaks() == expected_breaks, (path, current.breaks(), expected_breaks)
        for name in ('LMBodyA', 'LMBodyB'):
            for key, value in original.properties(original.styles[name]).items():
                assert current.properties(current.styles[name]).get(key) == value, (path, name, key)
        checks.append({'file': Path(path).name, 'paragraphs': current.text, 'pageBreakParagraphs': expected_breaks,
                       'sha256': hashlib.sha256(Path(path).read_bytes()).hexdigest()})
    return {'status': 'PASS bounded exact page break/history/body/link/original declared style and native-baseline checks', 'checks': checks,
            'implicitSourceDefaults': {'status': 'PARTIAL' if unresolved else 'unchanged', 'materializedKeys': sorted(set(unresolved))},
            'nativeReopenDefaultEquivalence': 'PARTIAL' if native_defaults else 'unchanged', 'unresolvedNativeDefaults': native_defaults[:1],
            'scope': 'Controlled normal body text only; actual page rectangles/rendering checked by caller; table/header/protected/RTL/custom page style not claimed'}


if __name__ == '__main__':
    print(json.dumps(verify(sys.argv[1], sys.argv[2], sys.argv[3:]), ensure_ascii=False))
