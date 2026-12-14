"""Stage the headless experimental gbuild subset, never a product runtime."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
from xml.etree import ElementTree as ET

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
ENTRY = runpy.run_path(str(HERE / 'check-entry.py'))
PAIR = runpy.run_path(str(HERE / 'check-kit-pair.py'))
sha = PAIR['sha']
# Sorted 26.8.3.1 core archive paths with file digests or verbatim symlink targets.
TREE = 'cc6ddb42975f2bebe835e5e894567daa9c63ecbeb17e49b37197d69e875f7c1a'
PATCHED = 'ed904b2bcd1fc7108d147dc083a6627d88cec746b9c31e0a66c927ab4c8bdaae'
MODEL = Path('desktop/source/lib/init.cxx')
MODEL_BASE = '5bc0f9eca29a4706e3cba401c94a2ba376560afbd45bdfe607714a073cb4f9e1'
MODEL_PATCHED = '08c4c2dde6747522bb467b91fe513ba5fb7d35428d832461aa0d432496543f6a'
COUNTS = Path('sw/source/uibase/uno/loktxdoc.cxx')
COUNTS_BASE = '9229f45f50bad3ad4c3c6dbbb50acd3f4841ed6b3484845d40bfa11744dc72fd'
COUNTS_PATCHED = '4711ef0cbcdb87f3858412c1db54e5f1d90438701a1fa082202f2f47f25cc11d'


def verify_sources(base, source, *, model=False, counts=False):
    fingerprint = hashlib.sha256()
    changed = []
    for file in sorted(base.rglob('*')):
        rel = file.relative_to(base)
        local = source / rel
        if file.is_symlink():
            original = os.readlink(file)
            actual = os.readlink(local) if local.is_symlink() else None
        elif file.is_dir():
            continue
        else:
            assert file.is_file()
            original = sha(file)
            actual = sha(local) if local.is_file() and not local.is_symlink() else None
        fingerprint.update(f'{rel}\0{original}\n'.encode())
        if original != actual:
            changed.append((rel, original, actual))
    assert fingerprint.hexdigest() == TREE, 'Unexpected pristine archive tree'
    expected = [(ENTRY['VCL'], ENTRY['PIN'], PATCHED)]
    if model:
        expected.insert(0, (MODEL, MODEL_BASE, MODEL_PATCHED))
    if counts:
        assert model
        expected.insert(1, (COUNTS, COUNTS_BASE, COUNTS_PATCHED))
    assert changed == expected, 'Unexpected Core source delta'


def services(source, program, output):
    # Use the upstream Rdb.mk packer on the built office components only.
    # URE components already have their own program/services.rdb.
    tree = ET.Element('list')
    components = {}
    for file in sorted((source / 'workdir/ComponentTarget').rglob('*.component')):
        component, = ET.parse(file).getroot()
        uri = component.attrib.get('uri', '')
        if uri.startswith('vnd.sun.star.expand:$LO_LIB_DIR/'):
            assert (program / uri.split('/')[-1]).is_file(), file.name
            ET.SubElement(tree, 'filename').text = str(file)
            components[str(file.relative_to(source))] = sha(file)
    target = program / 'services/services.rdb'
    target.parent.mkdir(exist_ok=True)
    assert not target.exists(), 'Do not overlay a full registry'
    subprocess.run(['xsltproc', '--nonet', '-o', target,
                    source / 'solenv/bin/packcomponents.xslt', '-'],
                   input=ET.tostring(tree, encoding='utf-8'), cwd=output, check=True)
    assert len(ET.parse(target).getroot()) == len(components) > 0
    return components


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pristine', type=Path)
    parser.add_argument('gbuild', type=Path)
    parser.add_argument('original_vcl', type=Path, help='Saved before applying the entry patch')
    parser.add_argument('output', type=Path, help='Fresh directory below ignored .local')
    args = parser.parse_args()
    if not __debug__:
        parser.error('Verification needs active assertions')
    out, source = args.output.resolve(), args.gbuild.resolve(strict=True)
    if out.exists() or not out.is_relative_to((ROOT / '.local').resolve()):
        parser.error('Use a new ignored directory')
    config = source / 'config_host.mk'
    assert 'export ENABLE_HEADLESS=TRUE' in config.read_text().splitlines()
    verify_sources(args.pristine.resolve(strict=True), source)
    out.mkdir(mode=0o700)
    candidate = out / 'candidate'
    for name in ('program', 'share', 'presets'):
        folder = source / 'instdir' / name
        assert folder.resolve().is_relative_to(source)
        assert all(not f.is_symlink() or f.resolve(strict=True).is_relative_to(source)
                   for f in folder.rglob('*'))
        shutil.copytree(folder, candidate / name)
    components = services(source, candidate / 'program', out)
    shutil.copytree(candidate, out / 'stock')
    shutil.copyfile(args.original_vcl, out / 'stock' / PAIR['VCL'])
    data = dict(pristine=ENTRY['BASE'], tree=TREE, entry=PATCHED,
                config=sha(config), components=components,
                candidate=PAIR['inventory'](candidate), stock=PAIR['inventory'](out / 'stock'))
    with (out / 'pair.json').open('x') as stream:
        json.dump(data, stream, indent=2)
    pin = sha(out / 'pair.json')
    PAIR['check_pair'](out, pin)
    print(f"{len(components)} components, {len(data['stock'])} files per variant, pair SHA-256 {pin}")


if __name__ == '__main__':
    main()
