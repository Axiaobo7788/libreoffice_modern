"""Inspect the twelve controlled ODTs from WriterParagraphListsTests.

This is a file oracle only. Direction, status, callbacks and the test process
exit code have separate gates. Never infer a preset from three false flags.
"""
import argparse
from decimal import Decimal
import hashlib
import json
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile

NS = {name: f'urn:oasis:names:tc:opendocument:xmlns:{name}:1.0'
      for name in ('text', 'style', 'office')}
NS['fo'] = 'urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0'


def read(path):
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read('content.xml'))
    paragraphs = root.findall('./office:body/office:text/text:p', NS)
    assert len(paragraphs) == 2, path.name
    return root, paragraphs, [''.join(p.itertext()) for p in paragraphs]


def inspect(path, text, expected):
    root, paragraphs, actual = read(path)
    assert actual == text, path.name
    styles = root.findall('./office:automatic-styles/style:style', NS)
    for i, paragraph in enumerate(paragraphs):
        name = paragraph.attrib['{%s}style-name' % NS['text']]
        style, = [s for s in styles if s.get('{%s}name' % NS['style']) == name
                  and s.get('{%s}family' % NS['style']) == 'paragraph']
        props = style.find('style:paragraph-properties', NS)
        assert props is not None, (path.name, i, name)
        for key, value in expected.items():
            item = props.attrib['{%s}%s' % (NS['fo'], key)]
            if key.startswith('margin-'):
                assert item.endswith('in'), item
                item = round(Decimal(item[:-2]) * 1440)
            assert item == value, (path.name, i, key, item, value)
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('version', choices=('25.8', '26.8'))
    parser.add_argument('fixtures', type=Path)
    parser.add_argument('saves', type=Path)
    args = parser.parse_args()
    if not __debug__:
        parser.error('Assertions are required')
    formatting = read(args.fixtures / 'formatting validation.odt')[2]
    alignment = read(args.fixtures / 'alignment validation.odt')[2]
    assert formatting == ['Alpha formatting sample.', 'Beta formatting sample.']
    assert all(p.startswith(prefix + ' alignment sample') for p, prefix in
               zip(alignment, ('Alpha', 'Beta'), strict=True))
    files = {}
    for suffix, percent in [('1', 100), ('115', 115), ('15', 150), ('2', 200)]:
        path = args.saves / f'native-spacing-{suffix}.odt'
        files[path.name] = inspect(path, formatting, {'line-height': f'{percent}%'})
    for i, step in enumerate((1, 2, 1, 0)):
        path = args.saves / f'native-paragraph-step-{i}-value-{step}.odt'
        files[path.name] = inspect(path, formatting, {'margin-top': step * 57,
                                                      'margin-bottom': step * 57})
    # In the pinned 26.8 exporter, physical sides have their own ODF values.
    sides = ('start', 'end') if args.version == '25.8' else ('left', 'right')
    for i, value in enumerate((sides[0], 'center', sides[1], 'justify')):
        path = args.saves / f'native-alignment-{i}.odt'
        files[path.name] = inspect(path, alignment, {'text-align': value})
    print(json.dumps(dict(version=args.version, sha256=files), sort_keys=True))


if __name__ == '__main__':
    main()
