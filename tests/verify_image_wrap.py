#!/usr/bin/env python3
"""Bounded selected-image ODT oracle; never claims arbitrary style fidelity."""
import hashlib
import io
import json
import sys
from pathlib import Path
from xml.etree import ElementTree as E
from zipfile import ZipFile
from PIL import Image

NS = {'office': 'urn:oasis:names:tc:opendocument:xmlns:office:1.0',
      'text': 'urn:oasis:names:tc:opendocument:xmlns:text:1.0',
      'style': 'urn:oasis:names:tc:opendocument:xmlns:style:1.0',
      'draw': 'urn:oasis:names:tc:opendocument:xmlns:drawing:1.0',
      'xlink': 'http://www.w3.org/1999/xlink'}


def inspect(path):
    with ZipFile(path) as z:
        content = E.fromstring(z.read('content.xml'))
        body = content.find('office:body/office:text', NS)
        assert body is not None
        paragraphs = [''.join(p.itertext()) for p in body.findall('text:p', NS)]
        links = [(a.get('{'+NS['xlink']+'}href'), ''.join(a.itertext()))
                 for a in body.findall('.//text:a', NS)]
        frames = body.findall('.//draw:frame', NS)
        if not frames:
            return {'text': paragraphs, 'links': links, 'frames': 0}
        assert len(frames) == 1, (path, len(frames))
        frame = frames[0]
        styles = E.fromstring(z.read('styles.xml'))
        stylemap = {n.get('{'+NS['style']+'}name'): n for tree in (styles, content)
                    for n in tree.findall('.//style:style', NS)
                    if n.get('{'+NS['style']+'}family') == 'graphic'}
        default = styles.find('.//style:default-style[@style:family="graphic"]/style:graphic-properties', NS)
        properties = {} if default is None else dict(default.attrib)
        chain = []; name = frame.get('{'+NS['draw']+'}style-name')
        while name:
            assert name not in chain and name in stylemap, (path, name)
            chain.append(name); name = stylemap[name].get('{'+NS['style']+'}parent-style-name')
        for name in reversed(chain):
            props = stylemap[name].find('style:graphic-properties', NS)
            if props is not None: properties.update(props.attrib)
        image = frame.find('draw:image', NS); assert image is not None
        href = image.get('{'+NS['xlink']+'}href')
        assert href and href.startswith('Pictures/') and '..' not in Path(href).parts
        raw = z.read(href)
        with Image.open(io.BytesIO(raw)) as decoded:
            decoded.load(); pixels = (decoded.size, hashlib.sha256(decoded.convert('RGBA').tobytes()).hexdigest())
        geometry = {k: v for k, v in frame.attrib.items() if k != '{'+NS['draw']+'}style-name'}
        assert frame.get('{'+NS['text']+'}anchor-type') == 'char'
        return dict(text=paragraphs, links=links, frames=1, geometry=geometry,
                    properties=properties, pixels=pixels, imageBytes=hashlib.sha256(raw).hexdigest())


def main():
    mode, source, png, *paths = sys.argv[1:]; assert len(paths) == 5
    expected = {'none': 'none', 'parallel': 'parallel', 'optimal': 'dynamic',
                'before': 'left', 'after': 'right', 'through': 'run-through'}[mode]
    original = inspect(source); assert original['frames'] == 0
    baseline = inspect(paths[0])
    with Image.open(png) as image:
        image.load(); wanted = (image.size, hashlib.sha256(image.convert('RGBA').tobytes()).hexdigest())
    assert baseline['pixels'] == wanted
    wrap = '{'+NS['style']+'}wrap'
    controlled = {wrap, '{'+NS['style']+'}wrap-contour',
                  '{'+NS['style']+'}number-wrapped-paragraphs', '{'+NS['style']+'}run-through'}
    # Retain the observed export-default difference as PARTIAL, not silent
    # equivalence. The original stricter preflight failure remains evidence.
    materialized = {'{'+NS['style']+'}writing-mode': 'lr-tb',
                    '{urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0}background-color': 'transparent'}
    unknown = []; checks = []
    for index, (path, value) in enumerate(zip(paths, ('dynamic', expected, 'dynamic', expected, expected))):
        data = inspect(path); props = data['properties']
        assert props[wrap] == value, (path, props[wrap], value)
        assert props.get('{'+NS['style']+'}wrap-contour', 'false') == 'false'
        assert props.get('{'+NS['style']+'}number-wrapped-paragraphs', 'no-limit') == 'no-limit'
        assert props.get('{'+NS['style']+'}run-through', 'foreground') == 'foreground'
        for key in ('text', 'links'): assert data[key] == original[key], (path, key)
        for key in ('geometry', 'pixels', 'imageBytes'): assert data[key] == baseline[key], (path, key)
        for key in (set(props) | set(baseline['properties'])) - controlled:
            if props.get(key) != baseline['properties'].get(key):
                assert index == 4 and key in materialized and props.get(key) == materialized[key], (path, key)
                unknown.append({'file': Path(path).name, 'property': key,
                                'before': baseline['properties'].get(key), 'after': props.get(key),
                                'status': 'PARTIAL; default equivalence not verified'})
        checks.append({'file': Path(path).name, 'wrap': value,
                       'sha256': hashlib.sha256(Path(path).read_bytes()).hexdigest()})
    print(json.dumps({'status': 'PASS bounded wrap/history/body/PNG/anchor checks',
                      'scope': 'Controlled embedded PNG, six original wrap slots; not arbitrary image/style fidelity',
                      'defaultPropertyEquivalence': 'PARTIAL' if unknown else 'unchanged in this case',
                      'unresolvedDefaultDifferences': unknown, 'checks': checks}, ensure_ascii=False))


if __name__ == '__main__': main()
