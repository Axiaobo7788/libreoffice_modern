#!/usr/bin/env python3
"""Publisher and capture source validation without network or repository changes."""
import importlib.util, json, subprocess, tempfile, unittest
from pathlib import Path
from PIL import Image, ImageDraw
spec=importlib.util.spec_from_file_location('publisher',Path(__file__).with_name('publish-evidence.py'))
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
class PublisherTests(unittest.TestCase):
 def setUp(self):
  self.temp=tempfile.TemporaryDirectory();self.root=Path(self.temp.name);self.raw=self.root/'raw';(self.raw/'dpr-1').mkdir(parents=True);self.sha='a'*40
  self.report={'sourceCommit':self.sha,'qmlWarnings':[],'captures':len(m.SELECTED),'images':[]}
  for scenario in m.SELECTED.values():
   image=Image.new('RGB',(200,100),'white');ImageDraw.Draw(image).text((10,10),'Owned UI fixture',fill='black');image.save(self.raw/'dpr-1'/(scenario+'.png'))
   self.report['images'].append(dict(file=scenario+'.png',scenario=scenario,layoutMode='classic-reference',skin='lo-modern',density='standard',colorMode='light',language='en',systemLocale='zh_CN',surfaceType='qt-file-dialog',viewportWidth=200,viewportHeight=100,actualDpr=1,qtVersion='6.11.2',documentKind='ui-fixture',platform='offscreen',renderer='software',pixelWidth=200,pixelHeight=100,privatePath='/home/private/document.odt'))
 def tearDown(self): self.temp.cleanup()
 def prepare(self): return m.prepare(self.raw,self.root/'selected',self.sha,'main',{'1':self.report,'2':self.report},'example-org/libreoffice_modern')
 def test_repository_identity_is_owner_neutral_and_bounded(self):
  for remote in ('https://github.com/example-org/libreoffice_modern.git','git@github.com:sample-owner/libreoffice_modern.git','ssh://git@github.com/example/libreoffice_modern'):
   self.assertEqual(m.parse_github_repository(remote).split('/')[1],'libreoffice_modern')
  for remote in ('https://example.com/example/libreoffice_modern.git','https://github.com/example/other.git','file:///tmp/libreoffice_modern'):
   with self.assertRaisesRegex(ValueError,'GitHub LibreOffice Modern'): m.parse_github_repository(remote)
 def test_dry_run_manifest_and_pngs(self):
  result=self.prepare();self.assertEqual(len(result['screenshots']),16)
  encoded=json.dumps(result);self.assertNotIn('/home/',encoded);self.assertNotIn('privatePath',encoded)
  for image in result['screenshots']:
   self.assertEqual(image['systemLocale'],'zh_CN');self.assertEqual(image['surfaceType'],'qt-file-dialog')
   file=self.root/'selected'/image['file'];self.assertEqual(m.hashlib.sha256(file.read_bytes()).hexdigest(),image['sha256']);self.assertLess(file.stat().st_size,1_500_000)
 def test_stale_binary_rejected(self):
  self.report['sourceCommit']='b'*40
  with self.assertRaisesRegex(ValueError,'commit'): self.prepare()
 def test_unknown_document_rejected(self):
  self.report['images'][0]['documentKind']='personal'
  with self.assertRaisesRegex(ValueError,'forbidden'): self.prepare()
 def test_path_escape_rejected(self):
  self.report['images'][0]['file']='../private.png'
  with self.assertRaisesRegex(ValueError,'filename'): self.prepare()
 def test_warning_rejected(self):
  self.report['qmlWarnings']=['binding error']
  with self.assertRaisesRegex(ValueError,'warnings'): self.prepare()
 def test_pixel_mismatch_rejected(self):
  self.report['images'][0]['pixelWidth']=1000
  with self.assertRaisesRegex(ValueError,'dimensions'): self.prepare()
 def test_fake_png_rejected(self):
  file=self.raw/'dpr-1'/(next(iter(m.SELECTED.values()))+'.png');Image.new('RGB',(200,100),'white').save(file,format='JPEG')
  with self.assertRaisesRegex(ValueError,'PNG'): self.prepare()
 def test_blank_rejected(self):
  file=self.raw/'dpr-1'/(next(iter(m.SELECTED.values()))+'.png');Image.new('RGB',(200,100),'white').save(file)
  with self.assertRaisesRegex(ValueError,'Blank'): self.prepare()
class CaptureSourceTests(unittest.TestCase):
    def test_source_unit_follows_checkout_head(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            checkout = root / 'source checkout'
            hooks = root / 'empty hooks'
            checkout.mkdir()
            hooks.mkdir()
            output = root / 'DesignLabSource.cpp'
            generator = Path(__file__).with_name('write-design-lab-source.cmake').resolve()
            git = ['git', '-C', str(checkout), '-c', 'user.name=Example Tester',
                   '-c', 'user.email=test@example.invalid', '-c', 'commit.gpgsign=false',
                   '-c', f'core.hooksPath={hooks}']

            def generate(project):
                subprocess.run(['cmake', f'-DLM_PROJECT_ROOT={project}',
                                f'-DLM_SOURCE_OUTPUT={output}', '-P', generator], check=True)
                return output.read_text()

            def advance(message):
                subprocess.run([*git, 'commit', '--quiet', '--allow-empty', '-m', message], check=True)
                return subprocess.check_output([*git, 'rev-parse', 'HEAD'], text=True).strip()

            subprocess.run([*git, 'init', '--quiet', '--template='], check=True)
            first = advance('test: create source fixture')
            self.assertIn(first, generate(checkout))
            second = advance('test: change source identity')
            self.assertIn(second, generate(checkout))
            self.assertNotIn(first, output.read_text())
            unchanged = output.stat().st_mtime_ns
            generate(checkout)
            self.assertEqual(unchanged, output.stat().st_mtime_ns)
            nested = checkout / 'exported source'
            nested.mkdir()
            self.assertIn('"unknown"', generate(nested))
            self.assertNotIn(second, output.read_text())

if __name__=='__main__': unittest.main()
