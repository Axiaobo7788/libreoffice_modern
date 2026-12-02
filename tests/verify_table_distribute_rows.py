#!/usr/bin/env python3
"""Independent bounded ODT oracle for Table > Size > Distribute Rows Evenly (.uno:DistributeRows)."""
import difflib
import hashlib
import json
import re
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


def parse_length_twips(value):
    if not value:
        return None
    m = re.fullmatch(r'([+-]?\d+(?:\.\d+)?)(cm|mm|in|pt)', value.strip())
    if not m:
        return None
    num, unit = float(m.group(1)), m.group(2)
    if unit == 'in':
        return num * 1440.0
    if unit == 'cm':
        return num * (1440.0 / 2.54)
    if unit == 'mm':
        return num * (1440.0 / 25.4)
    if unit == 'pt':
        return num * 20.0
    return None


def read_content_xml(path):
    with ZipFile(path) as archive:
        return archive.read('content.xml')


def collect_styles(root):
    table_styles = {}
    col_styles = {}
    row_styles = {}
    cell_styles = {}
    for style in root.findall('.//style:style', NS):
        family = style.get(qn('style', 'family'), '')
        name = style.get(qn('style', 'name'), '')
        if family == 'table':
            props = style.find('style:table-properties', NS)
            table_styles[name] = {
                'width': props.get(qn('style', 'width')) if props is not None else None,
                'align': props.get(qn('table', 'align')) if props is not None else None,
            }
        elif family == 'table-column':
            props = style.find('style:table-column-properties', NS)
            col_styles[name] = {
                'columnWidth': props.get(qn('style', 'column-width')) if props is not None else None,
                'relColumnWidth': props.get(qn('style', 'rel-column-width')) if props is not None else None,
            }
        elif family == 'table-row':
            props = style.find('style:table-row-properties', NS)
            min_h = props.get(qn('style', 'min-row-height')) if props is not None else None
            row_h = props.get(qn('style', 'row-height')) if props is not None else None
            row_styles[name] = {
                'minRowHeight': min_h,
                'minRowHeightTwips': parse_length_twips(min_h),
                'rowHeight': row_h,
                'rowHeightTwips': parse_length_twips(row_h),
            }
        elif family == 'table-cell':
            props = style.find('style:table-cell-properties', NS)
            info = {}
            if props is not None:
                for attr in ('border', 'border-top', 'border-bottom', 'border-left',
                             'border-right', 'background-color'):
                    val = props.get(qn('fo', attr))
                    if val is not None:
                        info[attr] = val
                valign = props.get(qn('style', 'vertical-align'))
                if valign is not None:
                    info['vertical-align'] = valign
            cell_styles[name] = info
    return table_styles, col_styles, row_styles, cell_styles


def direct_table_rows(table):
    rows = []
    for child in list(table):
        if child.tag == qn('table', 'table-header-rows'):
            for row in list(child):
                if row.tag == qn('table', 'table-row'):
                    rows.append((True, row))
        elif child.tag == qn('table', 'table-row'):
            rows.append((False, child))
    return rows


def collect_direct_nested_tables(elem):
    nested = []
    for child in list(elem):
        if child.tag == qn('table', 'table'):
            nested.append(child)
        else:
            nested.extend(collect_direct_nested_tables(child))
    return nested


def collect_non_table_blocks(elem):
    blocks = []
    for child in list(elem):
        if child.tag == qn('table', 'table'):
            continue
        if child.tag in (qn('text', 'p'), qn('text', 'h')):
            blocks.append((child.tag, ''.join(child.itertext())))
        else:
            blocks.append((child.tag, collect_non_table_blocks(child)))
    return blocks


def parse_table(table, table_styles, col_styles, row_styles, cell_styles):
    tstyle_name = table.get(qn('table', 'style-name'), '')
    tstyle = table_styles.get(tstyle_name, {})
    columns = []
    for child in list(table):
        if child.tag != qn('table', 'table-column'):
            continue
        cstyle_name = child.get(qn('table', 'style-name'), '')
        cstyle = col_styles.get(cstyle_name, {})
        repeat = int(child.get(qn('table', 'number-columns-repeated'), '1'))
        for _ in range(repeat):
            columns.append({
                'columnWidth': cstyle.get('columnWidth'),
                'columnWidthTwips': parse_length_twips(cstyle.get('columnWidth')),
                'relColumnWidth': cstyle.get('relColumnWidth'),
            })
    rows = []
    for in_header, row in direct_table_rows(table):
        rstyle_name = row.get(qn('table', 'style-name'), '')
        rstyle = row_styles.get(rstyle_name, {})
        cells = []
        for cell in list(row):
            if cell.tag == qn('table', 'table-cell'):
                cstyle_name = cell.get(qn('table', 'style-name'), '')
                cstyle = cell_styles.get(cstyle_name, {})
                paras = [''.join(p.itertext()) for p in cell.findall('text:p', NS)]
                cells.append({
                    'kind': 'cell',
                    'paragraphs': paras,
                    'blocks': collect_non_table_blocks(cell),
                    'nestedTables': [
                        parse_table(nt, table_styles, col_styles, row_styles, cell_styles)
                        for nt in collect_direct_nested_tables(cell)
                    ],
                    'rowsSpanned': cell.get(qn('table', 'number-rows-spanned'), '1'),
                    'colsSpanned': cell.get(qn('table', 'number-columns-spanned'), '1'),
                    'colsRepeated': cell.get(qn('table', 'number-columns-repeated'), '1'),
                    'protected': cell.get(qn('table', 'protected'), 'false'),
                    'style': cstyle,
                })
            elif cell.tag == qn('table', 'covered-table-cell'):
                cells.append({
                    'kind': 'covered',
                    'colsRepeated': cell.get(qn('table', 'number-columns-repeated'), '1'),
                    'protected': cell.get(qn('table', 'protected'), 'false'),
                    'blocks': collect_non_table_blocks(cell),
                    'nestedTables': [
                        parse_table(nt, table_styles, col_styles, row_styles, cell_styles)
                        for nt in collect_direct_nested_tables(cell)
                    ],
                })
            else:
                cells.append({'kind': 'other', 'tag': cell.tag})
        rows.append({
            'inHeaderRows': in_header,
            'rowsRepeated': row.get(qn('table', 'number-rows-repeated'), '1'),
            'minRowHeight': rstyle.get('minRowHeight'),
            'minRowHeightTwips': rstyle.get('minRowHeightTwips'),
            'rowHeight': rstyle.get('rowHeight'),
            'rowHeightTwips': rstyle.get('rowHeightTwips'),
            'cells': cells,
        })
    return {
        'name': table.get(qn('table', 'name'), ''),
        'width': tstyle.get('width'),
        'align': tstyle.get('align'),
        'columns': columns,
        'rows': rows,
    }


def inspect_content_xml(raw, file_sha256='', label='<memory>'):
    root = ET.fromstring(raw)
    body = root.find('office:body/office:text', NS)
    assert body is not None, label
    children = list(body)
    top_tags = [child.tag for child in children]
    top_paras = [''.join(c.itertext()) for c in children if c.tag == qn('text', 'p')]
    table_styles, col_styles, row_styles, cell_styles = collect_styles(root)
    tables = [parse_table(t, table_styles, col_styles, row_styles, cell_styles)
              for t in children if t.tag == qn('table', 'table')]
    return {
        'raw': raw,
        'topTags': top_tags,
        'topParagraphs': top_paras,
        'tables': tables,
        'sha256': file_sha256,
        'contentXmlSha256': hashlib.sha256(raw).hexdigest(),
    }


def inspect_doc(path):
    raw = read_content_xml(path)
    return inspect_content_xml(
        raw,
        file_sha256=hashlib.sha256(Path(path).read_bytes()).hexdigest(),
        label=path,
    )


def xml_diff_snippet(raw_a, raw_b, label_a, label_b):
    a = raw_a.decode('utf-8', errors='replace').replace('><', '>\n<').splitlines()
    b = raw_b.decode('utf-8', errors='replace').replace('><', '>\n<').splitlines()
    return '\n'.join(list(difflib.unified_diff(a, b, fromfile=label_a, tofile=label_b, lineterm=''))[:60])


def table_non_height_signature(doc):
    tables = []
    for table in doc['tables']:
        tables.append({
            'name': table['name'],
            'width': table['width'],
            'align': table['align'],
            'columns': table['columns'],
            'rows': [
                {
                    'inHeaderRows': row['inHeaderRows'],
                    'rowsRepeated': row['rowsRepeated'],
                    'cells': row['cells'],
                }
                for row in table['rows']
            ],
        })
    return {
        'topTags': doc['topTags'],
        'topParagraphs': doc['topParagraphs'],
        'tables': tables,
    }


def twip_delta(a, b):
    if a is None and b is None:
        return 0.0
    if a is None or b is None:
        return float('inf')
    return abs(a - b)


def assert_valid_row_height_units(doc_name, table):
    for idx, row in enumerate(table['rows']):
        if row['minRowHeight'] is not None:
            assert row['minRowHeightTwips'] is not None, (
                'Unparseable style:min-row-height',
                doc_name, table['name'], idx, row['minRowHeight'],
            )
        if row['rowHeight'] is not None:
            assert row['rowHeightTwips'] is not None, (
                'Unparseable style:row-height',
                doc_name, table['name'], idx, row['rowHeight'],
            )
        for cell in row['cells']:
            for nested_table in cell.get('nestedTables', ()):
                assert_valid_row_height_units(doc_name, nested_table)


def verify_lifecycle_docs(target_rows, min_twips, docs):
    for name, doc in docs.items():
        assert len(doc['tables']) == 1, (name, len(doc['tables']))
        assert_valid_row_height_units(name, doc['tables'][0])

    before_sig = table_non_height_signature(docs['before'])
    applied_sig = table_non_height_signature(docs['applied'])
    assert before_sig == applied_sig, (
        'Distribute Rows altered non-row-height table structure/text/borders/columns:\n'
        f'BEFORE={before_sig}\nAPPLIED={applied_sig}'
    )

    before_rows = docs['before']['tables'][0]['rows']
    applied_rows = docs['applied']['tables'][0]['rows']
    assert len(before_rows) == len(applied_rows), (len(before_rows), len(applied_rows))
    assert target_rows and all(0 <= r < len(applied_rows) for r in target_rows), (
        target_rows, len(applied_rows)
    )

    target_heights = []
    for idx in target_rows:
        tw = applied_rows[idx]['minRowHeightTwips']
        assert tw is not None, (idx, applied_rows[idx])
        assert tw > min_twips, (idx, tw, min_twips)
        target_heights.append(tw)

    spread = max(target_heights) - min(target_heights)
    assert spread <= 0.5, (target_rows, target_heights, spread)

    target_set = set(target_rows)
    for idx, (brow, arow) in enumerate(zip(before_rows, applied_rows)):
        if idx in target_set:
            continue
        assert brow['minRowHeight'] == arow['minRowHeight'], (
            'Unselected row raw minRowHeight changed', idx, brow, arow
        )
        assert brow['rowHeight'] == arow['rowHeight'], (
            'Unselected row raw rowHeight changed', idx, brow, arow
        )
        assert twip_delta(brow['minRowHeightTwips'], arow['minRowHeightTwips']) == 0.0, (
            'Unselected row minRowHeight changed', idx, brow, arow
        )
        assert twip_delta(brow['rowHeightTwips'], arow['rowHeightTwips']) == 0.0, (
            'Unselected row rowHeight changed', idx, brow, arow
        )

    undone_rows = docs['undone']['tables'][0]['rows']
    undo_max_delta = 0.0
    for brow, urow in zip(before_rows, undone_rows):
        undo_max_delta = max(
            undo_max_delta,
            twip_delta(brow['minRowHeightTwips'], urow['minRowHeightTwips']),
            twip_delta(brow['rowHeightTwips'], urow['rowHeightTwips']),
        )
    assert undo_max_delta == 0.0, (undo_max_delta, before_rows, undone_rows)

    if docs['before']['raw'] != docs['undone']['raw']:
        diff = xml_diff_snippet(docs['before']['raw'], docs['undone']['raw'], 'before', 'undone')
        raise AssertionError(f'UNDONE content.xml is not byte-identical to BEFORE:\n{diff}')
    if docs['applied']['raw'] != docs['redone']['raw']:
        diff = xml_diff_snippet(docs['applied']['raw'], docs['redone']['raw'], 'applied', 'redone')
        raise AssertionError(f'REDONE content.xml is not byte-identical to APPLIED:\n{diff}')
    if docs['applied']['raw'] != docs['reopened']['raw']:
        diff = xml_diff_snippet(docs['applied']['raw'], docs['reopened']['raw'], 'applied', 'reopened')
        raise AssertionError(f'REOPENED content.xml is not byte-identical to APPLIED:\n{diff}')

    return {
        'status': 'PASS',
        'targetRows': sorted(target_set),
        'equalizedMinRowHeightTwips': round(target_heights[0], 2),
        'targetSpreadTwips': round(spread, 4),
        'undoMaxTwipDelta': undo_max_delta,
        'byteExactUndo': True,
        'byteExactRedo': True,
        'byteExactReopen': True,
        'checks': {name: docs[name]['sha256'] for name in docs},
    }


def run_self_test():
    assert abs(parse_length_twips('25.4mm') - 1440.0) < 1e-6, parse_length_twips('25.4mm')
    assert abs(parse_length_twips('2.54cm') - 1440.0) < 1e-6, parse_length_twips('2.54cm')
    assert parse_length_twips('1in') == 1440.0, parse_length_twips('1in')
    assert parse_length_twips('72pt') == 1440.0, parse_length_twips('72pt')
    assert parse_length_twips('10px') is None, parse_length_twips('10px')
    assert parse_length_twips('') is None
    assert parse_length_twips(None) is None

    def row_props(min_h, exact_h):
        attrs = []
        if min_h is not None:
            attrs.append(f'style:min-row-height="{min_h}"')
        if exact_h is not None:
            attrs.append(f'style:row-height="{exact_h}"')
        return ' '.join(attrs)

    def make_xml(r0_h, r1_h, r2_h, r2_exact=None, inner_text='I1C1',
                 list_text='Bullet 1', row_span='2', col_span='1', cov_repeat='1'):
        r0_attr = row_props(r0_h, None)
        r1_attr = row_props(r1_h, None)
        r2_attr = row_props(r2_h, r2_exact)
        return (
            '<?xml version="1.0" encoding="UTF-8"?>'
            '<office:document-content'
            ' xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0"'
            ' xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0"'
            ' xmlns:table="urn:oasis:names:tc:opendocument:xmlns:table:1.0"'
            ' xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0"'
            ' xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0">'
            '<office:automatic-styles>'
            '<style:style style:name="T1" style:family="table">'
            '<style:table-properties style:width="17cm" table:align="margins"/>'
            '</style:style>'
            '<style:style style:name="T1.A" style:family="table-column">'
            '<style:table-column-properties style:column-width="8.5cm"/>'
            '</style:style>'
            f'<style:style style:name="T1.1" style:family="table-row"><style:table-row-properties {r0_attr}/></style:style>'
            f'<style:style style:name="T1.2" style:family="table-row"><style:table-row-properties {r1_attr}/></style:style>'
            f'<style:style style:name="T1.3" style:family="table-row"><style:table-row-properties {r2_attr}/></style:style>'
            '<style:style style:name="T1.C" style:family="table-cell">'
            '<style:table-cell-properties fo:border="0.5pt solid #000000"/>'
            '</style:style>'
            '</office:automatic-styles>'
            '<office:body><office:text>'
            '<text:p>Before</text:p>'
            '<table:table table:name="Table1" table:style-name="T1">'
            '<table:table-column table:style-name="T1.A" table:number-columns-repeated="2"/>'
            '<table:table-row table:style-name="T1.1">'
            f'<table:table-cell table:style-name="T1.C" table:number-rows-spanned="{row_span}" table:number-columns-spanned="{col_span}">'
            f'<text:p>R1C1</text:p><text:list><text:list-item><text:p>{list_text}</text:p></text:list-item></text:list>'
            '</table:table-cell>'
            '<table:table-cell table:style-name="T1.C"><text:p>R1C2</text:p></table:table-cell>'
            '</table:table-row>'
            '<table:table-row table:style-name="T1.2">'
            f'<table:covered-table-cell table:number-columns-repeated="{cov_repeat}"/>'
            '<table:table-cell table:style-name="T1.C">'
            '<text:p>R2C2</text:p>'
            '<table:table table:name="Inner1" table:style-name="T1">'
            '<table:table-column table:style-name="T1.A"/>'
            '<table:table-row table:style-name="T1.3">'
            f'<table:table-cell table:style-name="T1.C"><text:p>{inner_text}</text:p></table:table-cell>'
            '</table:table-row>'
            '</table:table>'
            '</table:table-cell>'
            '</table:table-row>'
            '<table:table-row table:style-name="T1.3">'
            '<table:table-cell table:style-name="T1.C"><text:p>R3C1</text:p></table:table-cell>'
            '<table:table-cell table:style-name="T1.C"><text:p>R3C2</text:p></table:table-cell>'
            '</table:table-row>'
            '</table:table>'
            '<text:p>After</text:p>'
            '</office:text></office:body></office:document-content>'
        ).encode('utf-8')

    def make_docs(before_raw, applied_raw):
        b = inspect_content_xml(before_raw, label='before')
        a = inspect_content_xml(applied_raw, label='applied')
        return {
            'source': b,
            'before': b,
            'applied': a,
            'undone': inspect_content_xml(before_raw, label='undone'),
            'redone': inspect_content_xml(applied_raw, label='redone'),
            'reopened': inspect_content_xml(applied_raw, label='reopened'),
        }

    def expect_assertion_error(label, fn):
        try:
            fn()
        except AssertionError:
            return
        raise AssertionError(f'Expected AssertionError for {label}')

    # O16 control: 3 outer rows preserved (non-flattening nested Inner1), valid partial [0,1].
    ctrl_before = make_xml('0.9451in', '0.2361in', '0.2361in')
    ctrl_applied = make_xml('0.9451in', '0.9451in', '0.2361in')
    ctrl_docs = make_docs(ctrl_before, ctrl_applied)
    ctrl_res = verify_lifecycle_docs([0, 1], 900.0, ctrl_docs)
    assert ctrl_res['status'] == 'PASS'
    assert len(ctrl_docs['applied']['tables'][0]['rows']) == 3

    # O17: nested table cell text corruption must fail.
    expect_assertion_error(
        'O17_nested_table_mutation',
        lambda: verify_lifecycle_docs(
            [0, 1], 900.0,
            make_docs(ctrl_before, make_xml('0.9451in', '0.9451in', '0.2361in', inner_text='CORRUPTED')),
        ),
    )

    # O17b: non-direct <text:list> text inside a cell must fail.
    expect_assertion_error(
        'O17b_list_in_cell_mutation',
        lambda: verify_lifecycle_docs(
            [0, 1], 900.0,
            make_docs(ctrl_before, make_xml('0.9451in', '0.9451in', '0.2361in', list_text='MUTATED')),
        ),
    )

    # O18: cell row-span, col-span, and covered-cell repeat mutations must all fail.
    expect_assertion_error(
        'O18_row_span',
        lambda: verify_lifecycle_docs(
            [0, 1], 900.0,
            make_docs(ctrl_before, make_xml('0.9451in', '0.9451in', '0.2361in', row_span='3')),
        ),
    )
    expect_assertion_error(
        'O18_col_span',
        lambda: verify_lifecycle_docs(
            [0, 1], 900.0,
            make_docs(ctrl_before, make_xml('0.9451in', '0.9451in', '0.2361in', col_span='2')),
        ),
    )
    expect_assertion_error(
        'O18_cov_repeat',
        lambda: verify_lifecycle_docs(
            [0, 1], 900.0,
            make_docs(ctrl_before, make_xml('0.9451in', '0.9451in', '0.2361in', cov_repeat='2')),
        ),
    )

    # O19: unselected row None -> '24px', both '24px', and raw unit rewrite '1in' -> '25.4mm' must fail.
    expect_assertion_error(
        'O19_none_to_24px',
        lambda: verify_lifecycle_docs(
            [0, 1], 900.0,
            make_docs(
                make_xml('0.9451in', '0.2361in', None),
                make_xml('0.9451in', '0.9451in', '24px'),
            ),
        ),
    )
    expect_assertion_error(
        'O19_both_24px',
        lambda: verify_lifecycle_docs(
            [0, 1], 900.0,
            make_docs(
                make_xml('0.9451in', '0.2361in', '0.2361in', r2_exact='24px'),
                make_xml('0.9451in', '0.9451in', '0.2361in', r2_exact='24px'),
            ),
        ),
    )
    expect_assertion_error(
        'O19_raw_unit_rewrite',
        lambda: verify_lifecycle_docs(
            [0, 1], 900.0,
            make_docs(
                make_xml('0.9451in', '0.2361in', '1in'),
                make_xml('0.9451in', '0.9451in', '25.4mm'),
            ),
        ),
    )

    print(json.dumps({
        'status': 'PASS',
        'selfTest': True,
        'mm25_4Twips': parse_length_twips('25.4mm'),
        'cm2_54Twips': parse_length_twips('2.54cm'),
        'in1Twips': parse_length_twips('1in'),
        'pt72Twips': parse_length_twips('72pt'),
        'oracleHardeningCases': [
            'O16_nested_control',
            'O17_nested_table_mutation',
            'O17b_list_in_cell_mutation',
            'O18_cell_span_repeat_mutation',
            'O19_unselected_unparseable_and_raw_mutation',
        ],
    }, ensure_ascii=False))
    return 0


def verify_unchanged(baseline_path, after_path):
    baseline = inspect_doc(baseline_path)
    after = inspect_doc(after_path)
    if baseline['raw'] != after['raw']:
        diff = xml_diff_snippet(baseline['raw'], after['raw'], 'baseline', 'after')
        raise AssertionError(f'AFTER content.xml diverged from BASELINE:\n{diff}')
    assert baseline['tables'] == after['tables'], 'Table summary diverged'
    print(json.dumps({
        'status': 'PASS',
        'unchanged': True,
        'contentXmlSha256': baseline['contentXmlSha256'],
        'checks': {'baseline': baseline['sha256'], 'after': after['sha256']},
    }, ensure_ascii=False))
    return 0


def verify_lifecycle(target_rows, min_twips, paths):
    source, before, applied, undone, redone, reopened = paths
    docs = {
        name: inspect_doc(path)
        for name, path in (
            ('source', source), ('before', before), ('applied', applied),
            ('undone', undone), ('redone', redone), ('reopened', reopened),
        )
    }
    result = verify_lifecycle_docs(target_rows, min_twips, docs)
    print(json.dumps(result, ensure_ascii=False))
    return 0


def main():
    args = sys.argv[1:]
    if args == ['--self-test']:
        return run_self_test()
    if len(args) == 3 and args[0] == '--unchanged':
        return verify_unchanged(args[1], args[2])
    if args and args[0] == '--lifecycle':
        i = 1
        target_rows = None
        min_twips = 500.0
        positional = []
        while i < len(args):
            if args[i] == '--rows' and i + 1 < len(args):
                target_rows = [int(x.strip()) for x in args[i + 1].split(',') if x.strip()]
                i += 2
            elif args[i] == '--min-twips' and i + 1 < len(args):
                min_twips = float(args[i + 1])
                i += 2
            else:
                positional.append(args[i])
                i += 1
        if target_rows is not None and len(positional) == 6:
            return verify_lifecycle(target_rows, min_twips, positional)
    sys.stderr.write(
        'Usage:\n'
        '  verify_table_distribute_rows.py --self-test\n'
        '  verify_table_distribute_rows.py --unchanged BASELINE AFTER\n'
        '  verify_table_distribute_rows.py --lifecycle --rows <csv> [--min-twips <float>] '
        'SOURCE BEFORE APPLIED UNDONE REDONE REOPENED\n'
    )
    return 2


if __name__ == '__main__':
    raise SystemExit(main())
