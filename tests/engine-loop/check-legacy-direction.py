"""Private Writer helper. Persist independent prefixes, not intermediate savepoints."""
import json
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile
from xml.etree import ElementTree as ET
from zipfile import ZipFile, ZipInfo

HERE = Path(__file__).resolve().parent
SESSION = runpy.run_path(str(HERE / 'check-session-writer.py'))
WRITER = SESSION['WRITER']
sha = SESSION['sha']
STYLE = WRITER['NS'] + 'style:1.0}'
TEXT = WRITER['TEXT']
TABLE = WRITER['TABLE']
LEGACY = '25.8.3.2$Linux_X86_64 LibreOffice_project/8ca8d55c161d602844f5428fa4b58097424e324e'
MODERN = '26.8.3.1$Linux_X86_64 LibreOffice_project/861effc5289d539f15c4c18d1ba8579ffd78728b'


def fixture(seed, output, mode, producer, automatic, *, inherited=False):
    # Generator metadata is synthetic. Only A1 references the test style.
    attrs = f'style:writing-mode="{mode}"' if mode else ''
    if automatic:
        flag = f'style:writing-mode-automatic="{automatic}"'
        attrs = f'{flag} {attrs}' if automatic == 'true' else f'{attrs} {flag}'
    style = ('<style:style style:name="D" style:family="paragraph">'
             f'<style:paragraph-properties {attrs}/></style:style>')
    with ZipFile(seed) as src, ZipFile(output, 'x') as dst:
        for name in src.namelist():
            data = src.read(name)
            if name == 'content.xml':
                data = data.decode().replace('<office:document-content ',
                    f'<office:document-content xmlns:style="{STYLE[1:-1]}" ')
                if not inherited:
                    data = data.replace('<office:body>', '<office:automatic-styles>' + style
                                        + '</office:automatic-styles><office:body>')
                data = data.replace('<text:p/>', '<text:p text:style-name="D"/>', 1).encode()
            if name == 'META-INF/manifest.xml':
                for entry, enabled in [('meta.xml', producer), ('styles.xml', inherited)]:
                    if enabled:
                        data = data.replace(b'</manifest:manifest>',
                            f'<manifest:file-entry manifest:full-path="{entry}" '
                            'manifest:media-type="text/xml"/></manifest:manifest>'.encode())
            dst.writestr(ZipInfo(name), data)
        if inherited:
            dst.writestr(ZipInfo('styles.xml'),
                '<office:document-styles xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" '
                f'xmlns:style="{STYLE[1:-1]}" office:version="1.3">'
                f'<office:styles>{style}</office:styles></office:document-styles>')
        if producer:
            dst.writestr(ZipInfo('meta.xml'),
                '<office:document-meta xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" '
                'xmlns:meta="urn:oasis:names:tc:opendocument:xmlns:meta:1.0" office:version="1.3">'
                f'<office:meta><meta:generator>LibreOffice/{producer}</meta:generator>'
                '</office:meta></office:document-meta>')


def inspect(path):
    cells = WRITER['cells'](path)
    root = ET.parse(path.with_suffix('.xml'))
    with ZipFile(path) as saved:
        named = ET.fromstring(saved.read('styles.xml'))
    style = named.find(f'.//{STYLE}style[@{STYLE}name="D"]/{STYLE}paragraph-properties')
    paragraph = root.find(f'.//{TABLE}table-cell/{TEXT}p')
    name = paragraph.get(TEXT + 'style-name')
    styles = {s.get(STYLE + 'name'): s for s in root.iter(STYLE + 'style')
              if s.get(STYLE + 'family') == 'paragraph'}
    props = styles[name].find(STYLE + 'paragraph-properties') if name in styles else None
    attrs = props.attrib if props is not None else {}
    return dict(odt=sha(path), xml=sha(path.with_suffix('.xml')), cells=cells,
                inherited=style.get(STYLE + 'writing-mode') if style is not None else None,
                automatic_in_styles=any(STYLE + 'writing-mode-automatic' in s.attrib
                                        for s in named.iter(STYLE + 'paragraph-properties')),
                mode=attrs.get(STYLE + 'writing-mode'),
                automatic=attrs.get(STYLE + 'writing-mode-automatic'))


def main():
    stage, identity, out, env, command = SESSION['private_session'](__doc__, 'direction')
    runtime = stage / 'runtime'
    expected = {r['path']: r['sha256'] for r in json.loads((runtime / 'manifest.json').read_text())['files']}
    expected['manifest.json'] = identity['manifest']
    inventory = SESSION['PAIR']['inventory']
    assert inventory(runtime) == expected
    probe = stage / 'build/direction-probe'
    inputs = [probe, probe.parent / 'lm-lok-worker', HERE / 'session-writer.cxx', Path(__file__)]
    hashes = {p.name: sha(p) for p in inputs}
    with (out / 'inputs.json').open('x') as f:
        json.dump(dict(stage=identity, files=hashes), f, indent=2)
    seed = out / 'plain.odt'
    runpy.run_path(str(HERE.parent / 'stock-lok/reproduce.py'))['generate'](seed)
    good = True
    for side, mode, inferred, text in [('rtl', 'rl-tb', 'lr-tb', 'A1 中文'),
                                      ('ltr', 'lr-tb', 'rl-tb', 'שלום')]:
        for label, producer, auto in [('legacy', LEGACY, ''), ('manual', LEGACY, 'false'),
                                      ('automatic', LEGACY, 'true'), ('modern', MODERN, ''),
                                      ('unknown', '', ''), ('implicit', LEGACY, ''),
                                      ('inherited', LEGACY, '')]:
            directory = out / (side + '-' + label)
            directory.mkdir()
            doc = directory / 'seed.odt'
            fixture(seed, doc, '' if label == 'implicit' else mode, producer, auto,
                    inherited=label == 'inherited')
            phases = ('paste', 'undo', 'redo', 'reopen') if label == 'legacy' else ('paste',)
            for phase in phases:
                case = directory / phase
                case.mkdir()
                arg = 'reopen' if phase == 'reopen' else f'direction-{side}-{phase}'
                source = directory / 'redo/result.odt' if phase == 'reopen' else doc
                digest = sha(source)
                target = case / 'result.odt'
                with tempfile.TemporaryDirectory() as tmp:
                    work = Path(tmp)
                    shutil.copyfile(source, work / 'input.odt')
                    with (case / 'log').open('xb') as log:
                        rc = subprocess.run(command(probe, [arg]), cwd=tmp, stdout=log,
                            stderr=subprocess.STDOUT, env=dict(env, LM_LO_PROFILE=str(work / 'profile'))).returncode
                    assert sha(work / 'input.odt') == sha(source) == digest
                    if (work / 'result.odt').is_file():
                        shutil.copyfile(work / 'result.odt', target)
                row = dict(rc=rc, input=digest, log=sha(case / 'log'))
                if target.is_file():
                    row.update(inspect(target))
                value = '' if phase == 'undo' else text
                wanted = mode if label in ('legacy', 'manual') else inferred
                row['ok'] = (rc == 0 and row.get('mode') == wanted
                             and row.get('cells') == [(value, 0)] + [('', 0)] * 3
                             and not row['automatic_in_styles']
                             and (label != 'inherited' or row['inherited'] == mode)
                             and (row.get('automatic') == 'false') == (label in ('legacy', 'manual')))
                with (case / 'result.json').open('x') as f:
                    json.dump(row, f, indent=2, ensure_ascii=False)
                print(side, label, phase, rc, row.get('mode'), row.get('automatic'), row['ok'], flush=True)
                good &= row['ok']
                if rc or not target.is_file():
                    break
    assert hashes == {p.name: sha(p) for p in inputs} and inventory(runtime) == expected
    assert good, 'Direction or cell contents did not match the declared producer and edit'


if __name__ == '__main__':
    main()
