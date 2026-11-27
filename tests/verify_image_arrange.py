#!/usr/bin/env python3
"""Bounded selected-image Arrange ODF Z-order oracle."""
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


def inspect_odt(path, expected_count=None):
    with ZipFile(path) as z:
        mimetype_info = z.getinfo('mimetype')
        assert mimetype_info.compress_type == ZIP_STORED, (path, mimetype_info.compress_type)
        assert z.read('mimetype') == b'application/vnd.oasis.opendocument.text', path
        content = E.fromstring(z.read('content.xml'))
        body = content.find('office:body/office:text', NS)
        assert body is not None, path
        paragraphs = [''.join(p.itertext()) for p in body.findall('text:p', NS)]
        frames = body.findall('.//draw:frame', NS)
        if expected_count is not None:
            assert len(frames) == expected_count, (path, len(frames), expected_count)
        else:
            assert len(frames) >= 1, (path, len(frames))

        by_name = {}
        z_indices = []
        for frame in frames:
            name = frame.get('{' + NS['draw'] + '}name')
            assert name and name not in by_name, (path, name)
            raw_z = frame.get('{' + NS['draw'] + '}z-index')
            assert raw_z is not None, (path, name)
            z_index = int(raw_z)
            assert z_index >= 0, (path, name, z_index)
            z_indices.append(z_index)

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
                'imageBytes': hashlib.sha256(raw).hexdigest(),
                'pixels': pixels,
            }

        assert sorted(z_indices) == list(range(len(frames))), (path, z_indices)
        z_order = [name for name, _ in sorted(by_name.items(), key=lambda kv: kv[1]['zIndex'])]
        return {
            'text': paragraphs,
            'frames': by_name,
            'zOrder': z_order,
        }


def assert_invariant_except_z(baseline, derived, path):
    assert derived['text'] == baseline['text'], (path, derived['text'], baseline['text'])
    assert set(derived['frames'].keys()) == set(baseline['frames'].keys()), (path, derived['frames'].keys())
    for name, b_frame in baseline['frames'].items():
        d_frame = derived['frames'][name]
        for key in ('anchor', 'x', 'y', 'width', 'height', 'imageBytes', 'pixels'):
            assert d_frame[key] == b_frame[key], (path, name, key, d_frame[key], b_frame[key])


def file_sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def verify_two_images(args):
    assert len(args) == 6, args
    mode, baseline_path, applied_path, undone_path, redone_path, reopened_path = args
    assert mode in ('bring-to-front', 'forward-one', 'back-one', 'send-to-back'), mode

    baseline = inspect_odt(baseline_path, expected_count=2)
    flipped = [baseline['zOrder'][1], baseline['zOrder'][0]]

    checks = [{'file': Path(baseline_path).name, 'zOrder': baseline['zOrder'], 'sha256': file_sha(baseline_path)}]
    expected_orders = [
        (applied_path, flipped),
        (undone_path, baseline['zOrder']),
        (redone_path, flipped),
        (reopened_path, flipped),
    ]
    for path, expected_order in expected_orders:
        data = inspect_odt(path, expected_count=2)
        assert_invariant_except_z(baseline, data, path)
        assert data['zOrder'] == expected_order, (path, data['zOrder'], expected_order)
        checks.append({'file': Path(path).name, 'zOrder': data['zOrder'], 'sha256': file_sha(path)})

    print(json.dumps({
        'status': 'PASS bounded two-image arrange/history/body/geometry/PNG checks',
        'mode': mode,
        'checks': checks,
    }, ensure_ascii=False))


def verify_three_images(args):
    assert len(args) in (3, 4), args
    baseline_path, fwd1_path, back1_path = args[:3]
    baseline = inspect_odt(baseline_path, expected_count=3)
    assert baseline['zOrder'] == ['ImageA', 'ImageB', 'ImageC'], baseline['zOrder']

    fwd1 = inspect_odt(fwd1_path, expected_count=3)
    assert_invariant_except_z(baseline, fwd1, fwd1_path)
    # ImageA (z=0) -> ObjectForwardOne must shift one step to z=1, NOT jump to top z=2.
    assert fwd1['zOrder'] == ['ImageB', 'ImageA', 'ImageC'], fwd1['zOrder']

    back1 = inspect_odt(back1_path, expected_count=3)
    assert_invariant_except_z(baseline, back1, back1_path)
    assert back1['zOrder'] == ['ImageA', 'ImageB', 'ImageC'], back1['zOrder']

    checks = [
        {'file': Path(baseline_path).name, 'zOrder': baseline['zOrder'], 'sha256': file_sha(baseline_path)},
        {'file': Path(fwd1_path).name, 'zOrder': fwd1['zOrder'], 'sha256': file_sha(fwd1_path)},
        {'file': Path(back1_path).name, 'zOrder': back1['zOrder'], 'sha256': file_sha(back1_path)},
    ]

    if len(args) == 4:
        back_from_top_path = args[3]
        back_top = inspect_odt(back_from_top_path, expected_count=3)
        assert_invariant_except_z(baseline, back_top, back_from_top_path)
        # ImageC (z=2) -> ObjectBackOne must shift one step to z=1, NOT jump to bottom z=0.
        assert back_top['zOrder'] == ['ImageA', 'ImageC', 'ImageB'], back_top['zOrder']
        checks.append({'file': Path(back_from_top_path).name, 'zOrder': back_top['zOrder'], 'sha256': file_sha(back_from_top_path)})

    print(json.dumps({
        'status': 'PASS bounded three-image 1-step arrange checks',
        'checks': checks,
    }, ensure_ascii=False))


def verify_unchanged(args):
    assert len(args) == 2, args
    before_path, after_path = args
    before = inspect_odt(before_path)
    after = inspect_odt(after_path, expected_count=len(before['frames']))
    assert_invariant_except_z(before, after, after_path)
    assert after['zOrder'] == before['zOrder'], (after_path, after['zOrder'], before['zOrder'])
    print(json.dumps({
        'status': 'PASS bounded arrange unchanged invariant checks',
        'checks': [
            {'file': Path(before_path).name, 'zOrder': before['zOrder'], 'sha256': file_sha(before_path)},
            {'file': Path(after_path).name, 'zOrder': after['zOrder'], 'sha256': file_sha(after_path)},
        ],
    }, ensure_ascii=False))


def main():
    mode = sys.argv[1]
    rest = sys.argv[2:]
    if mode == '--two-images':
        verify_two_images(rest)
    elif mode == '--three-images':
        verify_three_images(rest)
    elif mode == '--unchanged':
        verify_unchanged(rest)
    else:
        raise AssertionError(f'Unknown mode: {mode}')


if __name__ == '__main__':
    main()
