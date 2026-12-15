"""First-ready registry Paste, copy, then independent reopen on an owned Kit."""
import json
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile
from xml.etree import ElementTree as ET
from zipfile import ZipFile

HERE = Path(__file__).resolve().parent
SESSION = runpy.run_path(str(HERE / 'check-session-writer.py'))
sha = SESSION['sha']


def inspect(path):
    with ZipFile(path) as z:
        assert z.testzip() is None and z.namelist().count('content.xml') == 1
        xml = z.read('content.xml')
    content = path.with_suffix('.xml')
    with content.open('xb') as f:
        f.write(xml)
    ns = SESSION['WRITER']
    body, = ET.fromstring(xml).iter(ns['NS'] + 'office:1.0}text')
    return dict(odt=sha(path), xml=sha(content),
                paragraphs=[''.join(p.itertext()) for p in body.findall(ns['TEXT'] + 'p')],
                cells=[''.join(c.itertext()) for c in body.iter(ns['TABLE'] + 'table-cell')])


def main():
    stage, identity, out, env, command = SESSION['private_session'](
        __doc__, 'model-open', restart_control=True)
    discard = out.name == 'model-discard'
    restart = discard or out.name == 'model-restart'
    client_name = 'model-restart' if restart else out.name
    if restart:
        assert identity['profileOverlay'] == sha(HERE / 'owned-profile.patch')
        if 'cleanRestart' in identity:
            assert identity['cleanRestart'] == sha(HERE / 'clean-restart.patch')
    client, reader, worker = [stage / 'build' / name for name in
                              (client_name, 'roundtrip', 'lm-lok-worker')]
    files = [client, reader, worker, HERE / (client_name + '.cxx'), Path(__file__),
             HERE / 'check-session-writer.py', stage / 'runtime/manifest.json']
    hashes = {f.name: sha(f) for f in files}
    seed = out / 'seed.odt'
    runpy.run_path(str(HERE.parent / 'stock-lok/reproduce.py'))['generate'](seed)
    digest = sha(seed)
    report = dict(stage=identity, files=hashes, seed=digest, copies=[])
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        inputs = [root / f'input{i}.odt' for i in range(3)]
        for i, f in enumerate(inputs):
            shutil.copyfile(seed, f)
            f.chmod(0o600 if i == 1 else 0o400)
        env['LM_LO_PROFILE'] = str(root / 'profile')
        with (out / 'log').open('xb') as log:
            rc = subprocess.run(command(client, ['--discard'] if discard else []),
                                cwd=root, env=env, stdout=log,
                                stderr=subprocess.STDOUT).returncode
        report.update(exit=rc, log=sha(out / 'log'))
        for f in root.glob('copy*.odt'):
            shutil.copyfile(f, out / f.name)
        assert all(sha(f) == digest for f in inputs)
    for copy in sorted(out.glob('copy*.odt')):
        dest = out / copy.stem
        dest.mkdir()
        item = dict(name=copy.name, saved=inspect(copy))
        report['copies'].append(item)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'input.odt'
            shutil.copyfile(copy, path)
            env['LM_LO_PROFILE'] = str(path.parent / 'profile')
            with (dest / 'log').open('xb') as log:
                result = subprocess.run(command(reader, ['reopen']), cwd=tmp, env=env,
                                        stdout=log, stderr=subprocess.STDOUT)
            item.update(exit=result.returncode, trace=sha(dest / 'log'))
            assert sha(path) == item['saved']['odt']
            saved = path.parent / 'result.odt'
            if saved.exists():
                item['reopened'] = inspect(shutil.copyfile(saved, dest / saved.name))
        print(copy.name, item['saved']['paragraphs'], 'reader', item['exit'], flush=True)
    with (out / 'results.json').open('x') as f:
        json.dump(report, f, indent=2)
    assert hashes == {f.name: sha(f) for f in files}
    assert rc == 0, f'First-edit contract failed ({rc}), inspect the trace'
    cases = [1] if restart else [0, 1, 2, 3]
    for i, item in zip(cases, report['copies'], strict=True):
        assert item['name'] == f'copy{i}.odt' and item['exit'] == 0
        SESSION['check_trace'](out / f'copy{i}/log', False)
        for export in [item['saved'], item['reopened']]:
            assert export['cells'] == ([] if i == 3 else [''] * 4)
            expected = ['Initial paste'] if i == 3 else [
                'Initial pasteStart' if i == 1 else 'Start', 'End']
            assert export['paragraphs'] == expected


if __name__ == '__main__':
    main()
