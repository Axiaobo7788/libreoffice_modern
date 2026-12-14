"""Same-poll Writer ordering check. Input is generated, never supplied by the caller."""
import argparse
import json
import runpy
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from xml.etree import ElementTree as ET
from zipfile import ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[2]
STOCK = ROOT / 'tests/stock-lok'
NS = "{urn:oasis:names:tc:opendocument:xmlns:"
TABLE, TEXT = NS + "table:1.0}", NS + "text:1.0}"


def fixture(base, output):
    levels = ''.join(f'<text:list-level-style-number text:level="{i}" style:num-format="1" '
                     'style:num-suffix="."/>' for i in (1, 2, 3))
    styles = ('<office:automatic-styles><text:list-style style:name="L1">' + levels
              + '</text:list-style></office:automatic-styles>')
    seed = ('<text:list text:style-name="L1"><text:list-item><text:p>Seed</text:p>'
            '</text:list-item></text:list>')
    with ZipFile(base) as src, ZipFile(output, "x") as dst:
        for name in src.namelist():
            data = src.read(name)
            if name == "content.xml":
                data = data.decode().replace(
                    '<office:document-content ', '<office:document-content '
                    'xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" ')
                data = data.replace('<office:body>', styles + '<office:body>')
                data = data.replace('<text:p/>', seed, 1).encode()
            dst.writestr(ZipInfo(name), data)


def cells(path, *, two_paragraphs_in_a1=False):
    with ZipFile(path) as z:
        assert z.testzip() is None and z.namelist().count('content.xml') == 1
        xml = z.read('content.xml')
    with path.with_suffix('.xml').open('xb') as stream:
        stream.write(xml)
    table, = ET.fromstring(xml).iter(TABLE + 'table')
    rows = table.findall(TABLE + 'table-row')
    assert len(rows) == len(list(table.iter(TABLE + 'table-row'))) == 2
    values = []
    for row in rows:
        assert len(row) == 2
        for c in [row, *row]:
            assert not any('repeated' in k or 'spanned' in k for k in c.attrib)
        for cell in row:
            assert cell.tag == TABLE + "table-cell"
            depth = 0
            while len(cell) == 1 and cell[0].tag == TEXT + 'list':
                cell, = cell[0]
                assert cell.tag == TEXT + 'list-item'
                depth += 1
            assert len(cell) == (2 if two_paragraphs_in_a1 and not values else 1)
            for paragraph in cell:
                assert paragraph.tag == TEXT + 'p'
                assert all(n == paragraph or n.tag == TEXT + 'span' for n in paragraph.iter())
            values.append(('\n'.join(''.join(p.itertext()) for p in cell), depth))
    return values


def trace(path, mode, version, worker=False):
    rows = [s.split('\t', 4) for s in path.read_text().splitlines()]
    assert all(int(e[0]) == i for i, e in enumerate(rows, 1))
    assert all(int(a[1]) <= int(b[1]) for a, b in zip(rows, rows[1:]))
    def event(name):
        value, = [e[-1] for e in rows if e[3] == name]
        return value
    assert event("start") == mode and json.loads(event("version"))['BuildId'] == version
    if worker:
        assert rows[-1][3] == 'joined' and rows[-1][2] != rows[0][2]
        rows = rows[:-1]
        # No new document callback after detachment.
        assert [e[3] for e in rows[-4:]] == ['detached', 'closed', 'returned', 'destroyed']
    steps = [e[3] for e in rows if e[3] not in ('focus', 'cell', 'jumpResult')]
    assert all(e[2] == rows[0][2] for e in rows if e[3] in steps)
    edit = []
    if mode != 'reopen':
        reply = json.loads(event('jumpResult'))
        assert reply.get('success') is True and reply['commandName'] == '.uno:JumpToNextTable'
        context = next(json.loads(e[4]) for e in rows if e[3] == 'cell')
        assert int(context['row']) == int(context['col']) == 0
        before = json.loads(event('before'))
        assert context['inList'] == [{'rowCount': '2', 'colCount': '2'}]
        assert int(before['start']) == int(before['end']) == -1
        if mode == 'list':
            # A11y counts the generated list prefix. The saved ODF paragraph omits it.
            assert before == context['paragraph'] and before['content'] == '1. Seed'
            assert int(before['position']) == int(before['listPrefixLength']) == 3
        else:
            assert context['paragraph']['content'] == '' and int(context['paragraph']['position']) == 0
            assert before['content'] == 'A1 中文' and int(before['position']) == 5
        edit = ['jump', 'poll'] + (['poll'] if mode == 'plain' else []) + ['before', 'tab', 'paste']
    ending = ['detached', 'closed', 'returned', 'destroyed'] if worker else ['closed', 'returned']
    assert steps == ['start', 'version', 'poll'] + edit + ['save', 'saved', 'poll'] + ending


def run(program, binary, version, out, shim, sha, generate, worker=False):
    seed = out / 'plain.odt'
    generate(seed)
    fixture(seed, out / 'list.odt')
    report = {}
    empty = ('', 0)
    for kind in ('plain', 'list'):
        sample = out / (kind + '.odt')
        initial = cells(sample)
        assert initial == ([empty] if kind == 'plain' else [('Seed', 1)]) + [empty] * 3
        for mode in (kind, 'reopen'):
            d = out / (kind + '-' + mode)
            d.mkdir()
            target = d / 'result.odt'
            with tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                exe = root / 'probe'
                shutil.copyfile(binary, exe)
                exe.chmod(0o700)
                if shim is not None:
                    (root / 'lib').mkdir()
                    shutil.copyfile(shim, root / 'lib/libxml2.so.2')
                doc = root / 'input.odt'
                original = sha(sample)
                shutil.copyfile(sample, doc)
                env = dict(PROGRAM=str(program), PROFILE=(root / 'profile').as_uri(),
                           MODE=mode, INPUT=doc.as_uri(), OUTPUT=target.as_uri(),
                           PATH='/usr/bin:/bin', LANG='C.UTF-8', SAL_USE_VCLPLUGIN='svp',
                           SAL_LOK_OPTIONS='unipoll', VCL_HIDE_WINDOWS='1', SAL_DISABLE_OPENCL='1',
                           OOO_DISABLE_RECOVERY='1', DBUS_SESSION_BUS_ADDRESS='disabled:',
                           URE_BOOTSTRAP=(program / 'fundamentalrc').as_uri())
                for key in ('HOME', 'TMPDIR', 'XDG_CONFIG_HOME', 'XDG_DATA_HOME',
                            'XDG_CACHE_HOME', 'XDG_RUNTIME_DIR'):
                    (root / key).mkdir(mode=0o700)
                    env[key] = str(root / key)
                with (d / 'trace.tsv').open('xb') as log, (d / 'run.err').open('xb') as err:
                    command = [exe, '--worker'] if worker else [exe]
                    rc = subprocess.run(command, cwd=root, env=env, timeout=35,
                                        stdout=log, stderr=err).returncode
                assert sha(doc) == sha(sample) == original
            info = dict(exit=rc, trace=sha(d / 'trace.tsv'), input=original, binary=sha(binary))
            report[d.name] = info
            if target.exists():
                info.update(cells=cells(target), xml=sha(target.with_suffix('.xml')), odt=sha(target))
            print(d.name, rc, info.get('cells'), flush=True)
            if not target.exists():
                break
            sample = target
    with (out / 'results.json').open('x') as stream:
        json.dump(report, stream, ensure_ascii=False, indent=2)
    for kind in ('plain', 'list'):
        expected = ([('A1 中文', 0), ('B1 value', 0)] if kind == 'plain'
                    else [('B1 valueSeed', 2), empty]) + [empty] * 2
        for mode in (kind, 'reopen'):
            key = kind + '-' + mode
            assert report[key]['exit'] == 0 and report[key]['cells'] == expected, key
            trace(out / key / 'trace.tsv', mode, version, worker)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('program', type=Path, help='Pinned TDF 25.8.3.2 control program directory')
    parser.add_argument('binary', type=Path, help='Probe built with matching headers')
    parser.add_argument('--libxml2', type=Path, help='Optional private control loader dependency')
    parser.add_argument('--worker', action='store_true', help='Dedicated caller with Office teardown and join')
    args = parser.parse_args()
    if not __debug__:
        parser.error('Verification needs active assertions')
    smoke = runpy.run_path(str(ROOT / 'scripts/agent/run-core-smoke.py'))
    manifest = smoke['require_owned_gui_isolation'](parser)
    root = Path(manifest['ownedRoot']).resolve()
    if (manifest['mode'] != 'offscreen' or os.getenv('DISPLAY') or os.getenv('WAYLAND_DISPLAY')
            or Path(tempfile.gettempdir()).resolve() != root / 'tmp'):
        parser.error('Requires the owned offscreen environment and private temporary directory')
    out = Path(os.environ['LM_TEST_EVIDENCE']).resolve(strict=True) / 'writer-loop'
    if not out.is_relative_to((ROOT / '.local').resolve()):
        parser.error('Keep forensic evidence in the ignored test output')
    reference = runpy.run_path(str(STOCK / 'check-unipoll.py'))
    fixture_source = runpy.run_path(str(STOCK / 'reproduce.py'))
    sha = fixture_source['sha']
    program = args.program.resolve(strict=True)
    version = reference['CONTROL_BUILD']
    if (sha(program / 'libmergedlo.so') != reference['CONTROL_MERGED']
            or f'buildid={version}' not in (program / 'versionrc').read_text().splitlines()):
        parser.error('Unexpected release control')
    if args.libxml2 and sha(args.libxml2) != (
            '7e05bdfecc5871ebb5628e501e94e7ea51af592dc8f285decb679177c45dda7f'):
        parser.error('Unexpected control loader dependency')
    out.mkdir(mode=0o700)
    run(program, args.binary.resolve(strict=True), version, out, args.libxml2, sha,
        fixture_source['generate'], args.worker)


if __name__ == '__main__':
    main()
