#!/usr/bin/env python3
"""Independent bounded ODT oracle for Table > Split Table... (.uno:SplitTable)."""
import difflib
import hashlib
import json
import sys
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile

NS = {
    'office': 'urn:oasis:names:tc:opendocument:xmlns:office:1.0',
    'text': 'urn:oasis:names:tc:opendocument:xmlns:text:1.0',
    'table': 'urn:oasis:names:tc:opendocument:xmlns:table:1.0',
    'style': 'urn:oasis:names:tc:opendocument:xmlns:style:1.0',
    'fo': 'urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0',
}


def qn(prefix, local):
    return f'{{{NS[prefix]}}}{local}'


def read_content_xml(path):
    with ZipFile(path) as archive:
        return archive.read('content.xml')


def cell_styles_map(root):
    styles = {}
    for style in root.findall('.//style:style', NS):
        if style.get(qn('style', 'family')) != 'table-cell':
            continue
        name = style.get(qn('style', 'name'), '')
        props = style.find('style:table-cell-properties', NS)
        info = {}
        if props is not None:
            for attr in ('background-color', 'border', 'border-top'):
                val = props.get(qn('fo', attr))
                if val is not None:
                    info[attr] = val
        styles[name] = info
    return styles


def para_styles_map(root):
    parents = {}
    for style in root.findall('.//style:style', NS):
        if style.get(qn('style', 'family')) != 'paragraph':
            continue
        name = style.get(qn('style', 'name'), '')
        parent = style.get(qn('style', 'parent-style-name'), '')
        parents[name] = parent
    return parents


def resolve_named_para_style(style_name, parents):
    seen = set()
    cur = style_name
    while cur and cur not in seen:
        if cur in ('Table_20_Heading', 'Table_20_Contents'):
            return cur
        seen.add(cur)
        cur = parents.get(cur, '')
    return style_name


def parse_table(table, cell_styles, para_parents):
    has_header = table.find('table:table-header-rows', NS) is not None
    rows = []
    for row in table.findall('.//table:table-row', NS):
        cells = []
        for cell in row.findall('table:table-cell', NS):
            style_name = cell.get(qn('table', 'style-name'), '')
            cstyle = cell_styles.get(style_name, {})
            bg = cstyle.get('background-color', '')
            border = cstyle.get('border', '')
            border_top = cstyle.get('border-top', border)
            p = cell.find('text:p', NS)
            text = ''.join(p.itertext()) if p is not None else ''
            pstyle_raw = p.get(qn('text', 'style-name'), '') if p is not None else ''
            pstyle = resolve_named_para_style(pstyle_raw, para_parents)
            cells.append({
                'text': text,
                'bg': bg,
                'borderTop': border_top,
                'border': border,
                'paraStyle': pstyle,
                'paraStyleRaw': pstyle_raw,
            })
        rows.append(cells)
    return {'hasHeaderRows': has_header, 'rows': rows}


def inspect_doc(path):
    raw = read_content_xml(path)
    root = ET.fromstring(raw)
    body = root.find('office:body/office:text', NS)
    assert body is not None, path
    children = list(body)
    top_tags = [child.tag for child in children]
    top_paras = [''.join(c.itertext()) for c in children if c.tag == qn('text', 'p')]
    cell_styles = cell_styles_map(root)
    para_parents = para_styles_map(root)
    tables = [parse_table(t, cell_styles, para_parents)
              for t in children if t.tag == qn('table', 'table')]
    return {
        'raw': raw,
        'topTags': top_tags,
        'topParagraphs': top_paras,
        'tables': tables,
        'sha256': hashlib.sha256(Path(path).read_bytes()).hexdigest(),
    }


def table_texts(table):
    return [[c['text'] for c in row] for row in table['rows']]


def verify_standard(mode, paths):
    source, before, applied, undone, redone, reopened = paths
    docs = {name: inspect_doc(path) for name, path in (
        ('source', source), ('before', before), ('applied', applied),
        ('undone', undone), ('redone', redone), ('reopened', reopened)
    )}
    expected_before_rows = [
        ['H1', 'H2'],
        ['R1C1', 'R1C2'],
        ['R2C1 中文', 'R2C2'],
        ['R3C1', 'R3C2'],
    ]
    expected_outside = ['Table split outside paragraph.', 'Trailing body paragraph.']
    for name in ('source', 'before', 'undone'):
        d = docs[name]
        assert len(d['tables']) == 1, (name, len(d['tables']))
        assert table_texts(d['tables'][0]) == expected_before_rows, (name, table_texts(d['tables'][0]))
        assert d['topParagraphs'] == expected_outside, (name, d['topParagraphs'])

    expected_t1_rows = [['H1', 'H2'], ['R1C1', 'R1C2']]
    expected_split_outside = ['Table split outside paragraph.', '', 'Trailing body paragraph.']
    signatures = []
    for name in ('applied', 'redone', 'reopened'):
        d = docs[name]
        assert len(d['tables']) == 2, (name, len(d['tables']))
        assert d['topParagraphs'] == expected_split_outside, (name, d['topParagraphs'])
        # Confirm separator paragraph is physically between the two tables.
        t_indices = [i for i, tag in enumerate(d['topTags']) if tag == qn('table', 'table')]
        assert len(t_indices) == 2 and t_indices[1] == t_indices[0] + 2, (name, d['topTags'])
        assert d['topTags'][t_indices[0] + 1] == qn('text', 'p'), (name, d['topTags'])

        t1, t2 = d['tables']
        assert not t1['hasHeaderRows'], (name, 'Table1 should not gain header rows')
        assert table_texts(t1) == expected_t1_rows, (name, table_texts(t1))

        if mode == 1:
            assert not t2['hasHeaderRows'], (name, 'Mode 1 must not add table-header-rows')
            assert table_texts(t2) == [['R2C1 中文', 'R2C2'], ['R3C1', 'R3C2']], (name, table_texts(t2))
            for cell in t2['rows'][0]:
                assert cell['borderTop'] == '0.5pt solid #000000', (name, cell)
                assert cell['bg'] != '#dbe5f1', (name, cell)
        elif mode == 2:
            assert t2['hasHeaderRows'], (name, 'Mode 2 must create table-header-rows')
            assert table_texts(t2) == [['H1', 'H2'], ['R2C1 中文', 'R2C2'], ['R3C1', 'R3C2']], (name, table_texts(t2))
            for cell in t2['rows'][0]:
                assert cell['bg'] == '#dbe5f1', (name, cell)
                assert cell['borderTop'] == '0.5pt solid #000000', (name, cell)
        elif mode == 3:
            assert t2['hasHeaderRows'], (name, 'Mode 3 must create table-header-rows')
            assert table_texts(t2) == [['R2C1 中文', 'R2C2'], ['R3C1', 'R3C2']], (name, table_texts(t2))
            for cell in t2['rows'][0]:
                assert cell['bg'] == '#dbe5f1', (name, cell)
                assert cell['borderTop'] == '0.5pt solid #000000', (name, cell)
                assert cell['paraStyle'] == 'Table_20_Contents', (name, cell)
        elif mode == 4:
            assert t2['hasHeaderRows'], (name, 'Mode 4 must create table-header-rows')
            assert table_texts(t2) == [['R2C1 中文', 'R2C2'], ['R3C1', 'R3C2']], (name, table_texts(t2))
            for cell in t2['rows'][0]:
                assert cell['bg'] == '#dbe5f1', (name, cell)
                assert cell['borderTop'] == '0.5pt solid #000000', (name, cell)
                assert cell['paraStyle'] == 'Table_20_Heading', (name, cell)

        signatures.append({
            't1': t1,
            't2': t2,
        })

    assert signatures[0] == signatures[1] == signatures[2], 'APPLIED/REDONE/REOPENED Table structures diverged'
    print(json.dumps({
        'status': 'PASS',
        'mode': mode,
        'table2HeaderRows': docs['applied']['tables'][1]['hasHeaderRows'],
        'table2Rows': table_texts(docs['applied']['tables'][1]),
        'table2Row0ParaStyles': [c['paraStyle'] for c in docs['applied']['tables'][1]['rows'][0]],
        'checks': {name: docs[name]['sha256'] for name in docs},
    }, ensure_ascii=False))


def verify_native_byte_exact(mode, paths):
    before, applied, undone, redone, reopened = paths
    assert mode in (1, 2), mode
    docs = {name: inspect_doc(path) for name, path in (
        ('before', before), ('applied', applied),
        ('undone', undone), ('redone', redone), ('reopened', reopened)
    )}
    assert len(docs['before']['tables']) == 1
    assert len(docs['undone']['tables']) == 1
    if docs['before']['raw'] != docs['undone']['raw']:
        a = docs['before']['raw'].decode('utf-8').replace('><', '>\n<').splitlines()
        b = docs['undone']['raw'].decode('utf-8').replace('><', '>\n<').splitlines()
        diff = '\n'.join(list(difflib.unified_diff(a, b, fromfile='before', tofile='undone', lineterm=''))[:60])
        raise AssertionError(f'Undo content.xml is not byte-identical to BEFORE:\n{diff}')
    for name in ('applied', 'redone', 'reopened'):
        d = docs[name]
        assert len(d['tables']) == 2, (name, len(d['tables']))
        t2 = d['tables'][1]
        if mode == 1:
            assert not t2['hasHeaderRows'] and len(t2['rows']) == 2, (name, t2)
        else:
            assert t2['hasHeaderRows'] and len(t2['rows']) == 3, (name, t2)
    assert docs['applied']['raw'] == docs['redone']['raw'] == docs['reopened']['raw'], \
        'APPLIED/REDONE/REOPENED content.xml are not byte-identical'
    print(json.dumps({
        'status': 'PASS',
        'mode': mode,
        'nativeByteExact': True,
        'checks': {name: docs[name]['sha256'] for name in docs},
    }, ensure_ascii=False))


def main():
    args = sys.argv[1:]
    if len(args) == 8 and args[0] == '--mode':
        mode = int(args[1])
        assert mode in (1, 2, 3, 4), mode
        verify_standard(mode, args[2:])
        return 0
    if len(args) == 7 and args[0] == '--native-byte-exact':
        mode = int(args[1])
        verify_native_byte_exact(mode, args[2:])
        return 0
    sys.stderr.write(
        'Usage:\n'
        '  verify_split_table.py --mode <1|2|3|4> SOURCE BEFORE APPLIED UNDONE REDONE REOPENED\n'
        '  verify_split_table.py --native-byte-exact <1|2> BEFORE APPLIED UNDONE REDONE REOPENED\n'
    )
    return 2


if __name__ == '__main__':
    raise SystemExit(main())
