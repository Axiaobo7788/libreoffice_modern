#!/usr/bin/env python3
"""Bounded selected-image Align Objects ODF oracle."""
import hashlib
import io
import json
import sys
from pathlib import Path
from xml.etree import ElementTree as E
from zipfile import ZIP_STORED, ZipFile
from PIL import Image

NS = {
    'office': 'urn:oasis:names:tc:opendocument:xmlns:office:1.0',
    'text': 'urn:oasis:names:tc:opendocument:xmlns:text:1.0',
    'style': 'urn:oasis:names:tc:opendocument:xmlns:style:1.0',
    'draw': 'urn:oasis:names:tc:opendocument:xmlns:drawing:1.0',
    'svg': 'urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0',
    'xlink': 'http://www.w3.org/1999/xlink',
}


def inspect_odt(path, expected_count=1):
    with ZipFile(path) as z:
        mimetype_info = z.getinfo('mimetype')
        assert mimetype_info.compress_type == ZIP_STORED, (path, mimetype_info.compress_type)
        assert z.read('mimetype') == b'application/vnd.oasis.opendocument.text', path
        content = E.fromstring(z.read('content.xml'))
        styles = {}
        auto_styles = content.find('office:automatic-styles', NS)
        if auto_styles is not None:
            for st in auto_styles.findall('style:style', NS):
                st_name = st.get('{' + NS['style'] + '}name')
                gp = st.find('style:graphic-properties', NS)
                if st_name and gp is not None:
                    styles[st_name] = {
                        'horizontalPos': gp.get('{' + NS['style'] + '}horizontal-pos'),
                        'horizontalRel': gp.get('{' + NS['style'] + '}horizontal-rel'),
                        'verticalPos': gp.get('{' + NS['style'] + '}vertical-pos'),
                        'verticalRel': gp.get('{' + NS['style'] + '}vertical-rel'),
                    }

        body = content.find('office:body/office:text', NS)
        assert body is not None, path
        paragraphs = [''.join(p.itertext()) for p in body.findall('text:p', NS)]
        frames = body.findall('.//draw:frame', NS)
        if expected_count is not None:
            assert len(frames) == expected_count, (path, len(frames), expected_count)
        else:
            assert len(frames) >= 1, (path, len(frames))

        by_name = {}
        for frame in frames:
            name = frame.get('{' + NS['draw'] + '}name')
            assert name and name not in by_name, (path, name)
            raw_z = frame.get('{' + NS['draw'] + '}z-index')
            assert raw_z is not None, (path, name)
            z_index = int(raw_z)
            style_name = frame.get('{' + NS['draw'] + '}style-name')
            gp = styles.get(style_name, {})

            image = frame.find('draw:image', NS)
            assert image is not None, (path, name)
            href = image.get('{' + NS['xlink'] + '}href')
            assert href and href.startswith('Pictures/') and '..' not in Path(href).parts, (path, href)
            raw = z.read(href)
            with Image.open(io.BytesIO(raw)) as decoded:
                decoded.load()
                pixels = (decoded.size, hashlib.sha256(decoded.convert('RGBA').tobytes()).hexdigest())

            by_name[name] = {
                'zIndex': z_index,
                'anchor': frame.get('{' + NS['text'] + '}anchor-type'),
                'x': frame.get('{' + NS['svg'] + '}x'),
                'y': frame.get('{' + NS['svg'] + '}y'),
                'width': frame.get('{' + NS['svg'] + '}width'),
                'height': frame.get('{' + NS['svg'] + '}height'),
                'horizontalPos': gp.get('horizontalPos'),
                'horizontalRel': gp.get('horizontalRel'),
                'verticalPos': gp.get('verticalPos'),
                'verticalRel': gp.get('verticalRel'),
                'imageBytes': hashlib.sha256(raw).hexdigest(),
                'pixels': pixels,
            }

        return {
            'text': paragraphs,
            'frames': by_name,
        }


def assert_invariant_except_pos(baseline, derived, path):
    assert derived['text'] == baseline['text'], (path, derived['text'], baseline['text'])
    assert set(derived['frames'].keys()) == set(baseline['frames'].keys()), (path, derived['frames'].keys())
    for name, b_frame in baseline['frames'].items():
        d_frame = derived['frames'][name]
        for key in ('zIndex', 'anchor', 'width', 'height', 'imageBytes', 'pixels'):
            assert d_frame[key] == b_frame[key], (path, name, key, d_frame[key], b_frame[key])


def assert_exact_alignment(frame, expected, path):
    for key in ('x', 'y', 'horizontalPos', 'horizontalRel', 'verticalPos', 'verticalRel'):
        assert frame[key] == expected[key], (path, key, frame[key], expected[key])


def file_sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def verify_aligned(args):
    assert len(args) == 6, args
    mode, baseline_path, applied_path, undone_path, redone_path, reopened_path = args
    expected_map = {
        'left': ('horizontal', 'left'),
        'center': ('horizontal', 'center'),
        'right': ('horizontal', 'right'),
        'top': ('vertical', 'top'),
        'middle': ('vertical', 'middle'),
        'bottom': ('vertical', 'bottom'),
    }
    assert mode in expected_map, mode
    axis, expected_pos = expected_map[mode]

    baseline = inspect_odt(baseline_path, expected_count=1)
    b_name, b_frame = next(iter(baseline['frames'].items()))
    assert b_frame['horizontalPos'] == 'from-left', b_frame
    assert b_frame['verticalPos'] == 'from-top', b_frame
    assert b_frame['x'] is not None and b_frame['y'] is not None, b_frame

    applied = inspect_odt(applied_path, expected_count=1)
    assert_invariant_except_pos(baseline, applied, applied_path)
    a_frame = applied['frames'][b_name]
    if axis == 'horizontal':
        assert a_frame['horizontalPos'] == expected_pos, (applied_path, a_frame)
        assert a_frame['horizontalRel'] == 'paragraph', (applied_path, a_frame)
        assert a_frame['x'] is None, (applied_path, a_frame)
        assert a_frame['verticalPos'] == b_frame['verticalPos'], (applied_path, a_frame)
        assert a_frame['verticalRel'] == b_frame['verticalRel'], (applied_path, a_frame)
        assert a_frame['y'] == b_frame['y'], (applied_path, a_frame)
    else:
        assert a_frame['verticalPos'] == expected_pos, (applied_path, a_frame)
        assert a_frame['verticalRel'] == 'paragraph', (applied_path, a_frame)
        assert a_frame['y'] is None, (applied_path, a_frame)
        assert a_frame['horizontalPos'] == b_frame['horizontalPos'], (applied_path, a_frame)
        assert a_frame['horizontalRel'] == b_frame['horizontalRel'], (applied_path, a_frame)
        assert a_frame['x'] == b_frame['x'], (applied_path, a_frame)

    undone = inspect_odt(undone_path, expected_count=1)
    assert_invariant_except_pos(baseline, undone, undone_path)
    assert_exact_alignment(undone['frames'][b_name], b_frame, undone_path)

    for path in (redone_path, reopened_path):
        derived = inspect_odt(path, expected_count=1)
        assert_invariant_except_pos(baseline, derived, path)
        assert_exact_alignment(derived['frames'][b_name], a_frame, path)

    print(json.dumps({
        'status': 'PASS bounded align/history/body/geometry/PNG checks',
        'mode': mode,
        'checks': [
            {'file': Path(p).name, 'sha256': file_sha(p)}
            for p in (baseline_path, applied_path, undone_path, redone_path, reopened_path)
        ],
    }, ensure_ascii=False))


def verify_as_char(args):
    assert len(args) == 4, args
    baseline_path, middle_path, bottom_path, undone_path = args

    baseline = inspect_odt(baseline_path, expected_count=1)
    b_name, b_frame = next(iter(baseline['frames'].items()))
    assert b_frame['anchor'] == 'as-char', b_frame
    assert b_frame['verticalPos'] == 'top', b_frame
    assert b_frame['verticalRel'] == 'baseline', b_frame

    expected_steps = [
        (middle_path, 'middle'),
        (bottom_path, 'bottom'),
        (undone_path, 'middle'),
    ]
    checks = [{'file': Path(baseline_path).name, 'verticalPos': b_frame['verticalPos'], 'sha256': file_sha(baseline_path)}]
    for path, vpos in expected_steps:
        derived = inspect_odt(path, expected_count=1)
        assert_invariant_except_pos(baseline, derived, path)
        d_frame = derived['frames'][b_name]
        assert d_frame['anchor'] == 'as-char', (path, d_frame)
        assert d_frame['verticalPos'] == vpos, (path, d_frame, vpos)
        assert d_frame['verticalRel'] == 'baseline', (path, d_frame)
        for key in ('x', 'y', 'horizontalPos', 'horizontalRel'):
            assert d_frame[key] == b_frame[key], (path, key, d_frame[key], b_frame[key])
        checks.append({'file': Path(path).name, 'verticalPos': d_frame['verticalPos'], 'sha256': file_sha(path)})

    print(json.dumps({
        'status': 'PASS bounded as-char vertical align/undo checks',
        'checks': checks,
    }, ensure_ascii=False))


def verify_unchanged(args):
    assert len(args) == 2, args
    before_path, after_path = args
    before = inspect_odt(before_path, expected_count=None)
    after = inspect_odt(after_path, expected_count=len(before['frames']))
    assert_invariant_except_pos(before, after, after_path)
    for name, b_frame in before['frames'].items():
        assert_exact_alignment(after['frames'][name], b_frame, after_path)
    print(json.dumps({
        'status': 'PASS bounded align unchanged invariant checks',
        'checks': [
            {'file': Path(before_path).name, 'sha256': file_sha(before_path)},
            {'file': Path(after_path).name, 'sha256': file_sha(after_path)},
        ],
    }, ensure_ascii=False))


def main():
    mode = sys.argv[1]
    rest = sys.argv[2:]
    if mode == '--aligned':
        verify_aligned(rest)
    elif mode == '--as-char':
        verify_as_char(rest)
    elif mode == '--unchanged':
        verify_unchanged(rest)
    else:
        raise AssertionError(f'Unknown mode: {mode}')


if __name__ == '__main__':
    main()
