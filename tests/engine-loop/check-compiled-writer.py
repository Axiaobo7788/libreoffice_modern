"""Launch the compiled 26.8 app, never the system install or a user's document."""
import json
from pathlib import Path
import runpy
import shutil
import struct
import subprocess
import tempfile

from PIL import Image, ImageChops

HERE = Path(__file__).resolve().parent
SESSION = runpy.run_path(str(HERE / 'check-session-writer.py'))
sha = SESSION['sha']
inventory = SESSION['PAIR']['inventory']


def check_page(frame):
    # Both controlled one-page documents have an empty, white lower body.
    # An early DPR 2 capture showed only grey workspace below the first batch.
    with Image.open(frame) as image:
        w, h = image.size
        region = image.crop((w // 4, h * 2 // 3, w * 3 // 4, h * 4 // 5))
        assert region.convert('RGB').getextrema() == ((255, 255),) * 3, frame.name


def main():
    stage, identity, out, env, command = SESSION['private_session'](
        __doc__, 'compiled-writer')
    build, runtime = stage / 'build', stage / 'runtime'
    # Only run the local developer build produced from the verified helper stage.
    assert build.resolve() == build and runtime.resolve() == runtime
    cache = (build / 'CMakeCache.txt').read_text().splitlines()
    assert 'LM_STOCK_LOK26:BOOL=ON' in cache
    source, = [Path(s.split('=', 1)[1]).resolve(strict=True)
               for s in cache if s.startswith('CMAKE_HOME_DIRECTORY:INTERNAL=')]
    assert source.is_relative_to(SESSION['ROOT'] / '.local')
    assert sha(source.parent / 'identity.json') == sha(stage / 'identity.json')
    assert sha(source / 'engine/LibreOfficeWorker.cpp') == identity['worker']
    manifest = json.loads((runtime / 'manifest.json').read_bytes())
    expected = {f['path']: f['sha256'] for f in manifest['files']}
    expected['manifest.json'] = identity['manifest']
    assert manifest['experimental'] is True and inventory(runtime) == expected
    assert manifest['sourceCommit'] == '861effc5289d539f15c4c18d1ba8579ffd78728b'
    app, worker = build / 'libreoffice-modern', build / 'lm-lok-worker'
    for binary in (app, worker):
        assert binary.is_file() and not binary.is_symlink()
        assert identity['manifest'].encode() in binary.read_bytes()
    seed = out / 'table.odt'
    generate = HERE.parent / 'stock-lok/reproduce.py'
    runpy.run_path(str(generate))['generate'](seed, prefilled=True)
    inputs = [app, worker, source / 'main.cpp', source / 'qml/Main.qml',
              source / 'document/ModernDocumentView.h',
              source / 'engine/RuntimeManifest.cpp', generate, seed, Path(__file__)]
    before = {f.name: sha(f) for f in inputs}
    report = dict(stage=identity, files=before, cases={})
    with (out / 'inputs.json').open('x') as f:
        json.dump(report, f, indent=2)
    for case in ('new', 'table', 'table-zh', 'wrong-pin'):
        frame = out / (case + '.png')
        log = out / (case + '.log')
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            root = runtime
            if case == 'wrong-pin':
                # Keep the runtime files intact. Change only a private copy
                # of the manifest so rejection cannot mean missing libraries.
                root = work / 'mismatch'
                shutil.copytree(runtime, root)
                with (root / 'manifest.json').open('ab') as f:
                    f.write(b'\n')
            args = ['--runtime', str(root), '--smoke-output', str(frame)]
            doc = work / 'Writer table.odt'
            if case != 'new':
                shutil.copyfile(seed, doc)
                args.append(str(doc))
            # As in the relocation test, keep Qt diagnostics on the owned
            # stream even on platforms with a non-console message handler.
            local = dict(env, LM_LO_PROFILE=str(work / 'profile'), LM_LO_RUNTIME=str(root),
                         QT_FORCE_STDERR_LOGGING='1')
            if case == 'table-zh':
                settings = work / 'config/LibreOfficeModern/ArchitectureLab.conf'
                settings.parent.mkdir(parents=True)
                settings.write_text('[interface]\nlocale=zh_CN\n')
                local['XDG_CONFIG_HOME'] = str(work / 'config')
            with log.open('xb') as stream:
                result = subprocess.run(command(app, args), cwd=work, env=local,
                                        stdout=stream, stderr=subprocess.STDOUT, timeout=50)
            if case != 'new':
                assert sha(doc) == before[seed.name]
        record = dict(exit=result.returncode, log=sha(log))
        if frame.exists():
            with frame.open('rb') as f:
                header = f.read(24)
            assert header[:8] == b'\x89PNG\r\n\x1a\n' and header[12:16] == b'IHDR'
            record.update(png=sha(frame), size=struct.unpack('>II', header[16:24]))
        report['cases'][case] = record
        print(case, record, flush=True)
    with (out / 'results.json').open('x') as f:
        json.dump(report, f, indent=2)
    assert inventory(runtime) == expected
    assert before == {f.name: sha(f) for f in inputs}
    new, table, chinese, bad = report['cases'].values()
    assert new['exit'] == table['exit'] == chinese['exit'] == 0
    assert new['size'] == table['size'] == chinese['size'] and min(new['size']) > 0
    assert new['png'] != table['png']
    assert bad['exit'] == 2 and 'png' not in bad
    assert b'Experimental Kit manifest pin mismatch' in (out / 'wrong-pin.log').read_bytes()
    assert b'Validated LO mappings:' not in (out / 'wrong-pin.log').read_bytes()
    for case in ('new', 'table', 'table-zh'):
        log = (out / (case + '.log')).read_text()
        assert str(runtime / 'program/libswlo.so') in log
        assert 'TypeError:' not in log and 'qrc:/' not in log, case
        check_page(out / (case + '.png'))
    # Same input, distinct chrome. A blinking caret alone cannot qualify.
    assert table['png'] != chinese['png']
    with Image.open(out / 'table.png') as en, Image.open(out / 'table-zh.png') as zh:
        menu = (0, 0, en.width // 2, en.height // 32)
        assert ImageChops.difference(en.crop(menu).convert('RGB'),
                                     zh.crop(menu).convert('RGB')).getbbox()
    print('Compiled startup, admission and page coverage. Inspect labels and text separately.')


if __name__ == '__main__':
    main()
