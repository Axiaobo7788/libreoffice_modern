#!/usr/bin/env python3
"""Reproduce owned UI evidence; publish a small, traceable preview branch."""
import argparse, hashlib, json, os, re, shutil, subprocess, sys, tempfile
from datetime import datetime, timezone
from pathlib import Path
from PIL import Image
ROOT = Path(__file__).resolve().parents[2]
EXPECTED_REPOSITORY_NAME = 'libreoffice_modern'
SELECTED = {
 'overview':'classic-skin-0-density-1-dark-0-1440x900-en',
 'classic-desktop':'classic-skin-0-density-0-dark-0-1280x800-en',
 'classic-md3':'classic-skin-1-density-1-dark-0-1440x900-en',
 'lo-modern-dark':'classic-skin-0-density-1-dark-1-1280x800-en',
 'md3-dark':'classic-skin-1-density-1-dark-1-1280x800-en',
 'writer-live':'writer-live', 'inspector':'classic-inspector',
 'navigator':'classic-navigator', 'menu':'classic-menu-open',
 'command-palette':'palette-open',
 'tablet':'classic-skin-0-density-2-dark-0-800x800-zh',
 'phone':'classic-skin-1-density-2-dark-1-390x760-zh',
 'high-contrast':'high-contrast-1',
 'states':'fixture-selection-font-color', 'focus':'fixture-focus', 'pressed':'fixture-pressed'}
REQUIRED = ('scenario','layoutMode','skin','density','colorMode','language','viewportWidth','viewportHeight','actualDpr','qtVersion','documentKind','platform','renderer')
def run(argv,cwd=ROOT,env=None):
 return subprocess.run(argv,cwd=cwd,env=env if env is not None else dict(os.environ,GIT_TERMINAL_PROMPT='0'),check=True,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT).stdout.strip()
def git(*args,cwd=ROOT): return run(['git',*args],cwd)
def validate_report(report, source):
 if report.get('sourceCommit') != source: raise ValueError('Capture binary source commit does not match source HEAD')
 if report.get('qmlWarnings'): raise ValueError('QML warnings prevent publication')
 if len(report.get('images',[])) != report.get('captures'): raise ValueError('Incomplete capture metadata')
 for entry in report['images']:
  if any(k not in entry for k in REQUIRED): raise ValueError('Incomplete screenshot metadata')
  if entry['documentKind'] not in ('controlled-live-writer','ui-fixture'): raise ValueError('Personal/unknown document content is forbidden')
  if Path(entry['file']).name != entry['file'] or not entry['file'].endswith('.png'): raise ValueError('Unsafe screenshot filename')
  if entry['actualDpr'] <= 0 or entry['viewportWidth'] <= 0 or entry['viewportHeight'] <= 0: raise ValueError('Invalid viewport')
def parse_github_repository(remote):
 match=re.fullmatch(r'(?:https://github\.com/|git@github\.com:|ssh://git@github\.com/)([^/]+)/([^/]+?)(?:\.git)?/?',remote.strip(),re.IGNORECASE)
 if not match or match.group(2)!=EXPECTED_REPOSITORY_NAME:
  raise ValueError('Origin must be a GitHub LibreOffice Modern repository')
 return f'{match.group(1)}/{match.group(2)}'
def repository_identity():
 if Path(git('rev-parse','--show-toplevel')).resolve()!=ROOT.resolve():
  raise ValueError('Evidence publisher is not running from its repository root')
 return parse_github_repository(git('remote','get-url','origin'))
def prepare(raw, output, source, branch, reports, repository):
 output.mkdir(parents=True,exist_ok=False)
 timestamp=datetime.now(timezone.utc).isoformat()
 images=[]
 report=reports['1']; validate_report(report,source)
 for other in reports.values(): validate_report(other,source)
 by_file={x['file']:x for x in report['images']}
 for target,scenario in SELECTED.items():
  filename=scenario+'.png'; entry=dict(by_file[filename]); src=raw/'dpr-1'/filename
  with Image.open(src) as im:
   if im.format!='PNG': raise ValueError('Actual PNG required')
   im.load()
   if im.size!=(entry['pixelWidth'],entry['pixelHeight']): raise ValueError('Pixel dimensions differ from capture metadata')
   if all(lo==hi for lo,hi in im.convert('RGB').getextrema()): raise ValueError('Blank screenshot')
   preview=im.convert('RGB'); preview.thumbnail((1600,1600),Image.Resampling.LANCZOS)
   dest=output/(target+'.png'); preview.save(dest,optimize=True)
   if dest.stat().st_size>1_500_000: raise ValueError('Preview exceeds API-oriented 1.5 MB budget')
   entry.update({'file':dest.name,'publishedWidth':preview.width,'publishedHeight':preview.height,
    'bytes':dest.stat().st_size,'sha256':hashlib.sha256(dest.read_bytes()).hexdigest(),
    'sourcePngSha256':hashlib.sha256(src.read_bytes()).hexdigest(),
    'generatedAt':timestamp,'testResult':'PASS',
    'githubPath':f'{source}/{dest.name}',
    'url':f'https://github.com/{repository}/blob/ui-previews/{source}/{dest.name}',
    'rawUrl':f'https://raw.githubusercontent.com/{repository}/ui-previews/{source}/{dest.name}'})
   # Publish an allowlist of metadata, never raw paths or environment values.
   allowed=set(REQUIRED)|{'file','actualDpr','pixelWidth','pixelHeight','highContrast','systemLocale','surfaceType','publishedWidth','publishedHeight','bytes','sha256','sourcePngSha256','generatedAt','testResult','githubPath','url','rawUrl'}
   images.append({k:v for k,v in entry.items() if k in allowed})
 manifest={'schema':1,'sourceCommit':source,'sourceBranch':branch,'generatedAt':timestamp,
   'contentPolicy':'repository-owned fixtures and generated Writer documents only',
   'testResult':'PASS','captureCounts':{k:v['captures'] for k,v in reports.items()},
   'qualityChecks':['region order','minimum canvas area','label clipping','contrast','popup bounds','QML warnings','controlled live Writer','DPR viewport rendering'],
   'visualReview':'pending Human product review; Codex inspects representative PNGs separately',
   'screenshots':images}
 (output/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n')
 return manifest

def preview_worktree(path):
 # Restrict mutations to this dedicated worktree. Never switch the source tree.
 if path.exists():
  if git('branch','--show-current',cwd=path)!='ui-previews': raise ValueError('Preview worktree has the wrong branch')
  if git('status','--porcelain',cwd=path): raise ValueError('Preview worktree has uncommitted files')
  return path
 remote=run(['git','ls-remote','--heads','origin','ui-previews'])
 if remote:
  git('fetch','origin','ui-previews')
  local=subprocess.run(['git','show-ref','--verify','--quiet','refs/heads/ui-previews'],cwd=ROOT).returncode==0
  if local: git('worktree','add',str(path),'ui-previews')
  else: git('worktree','add','-b','ui-previews',str(path),'origin/ui-previews')
  git('merge','--ff-only','origin/ui-previews',cwd=path)
 else:
  git('worktree','add','--detach',str(path),'HEAD')
  git('switch','--orphan','ui-previews',cwd=path)
 return path

def main():
 p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,default=Path(os.environ.get('LM_BUILD_DIR','out/migration-verification')));p.add_argument('--dry-run',action='store_true');p.add_argument('--push',action='store_true');args=p.parse_args()
 if args.dry_run and args.push: p.error('--dry-run and --push are mutually exclusive')
 repository=repository_identity()
 if git('status','--porcelain'): raise ValueError('Commit source changes before capture/publish')
 source=git('rev-parse','HEAD');branch=git('branch','--show-current')
 build=args.build_dir if args.build_dir.is_absolute() else ROOT/args.build_dir
 raw=Path(tempfile.mkdtemp(prefix=source[:12]+'-',dir=ROOT/'.local/ui-evidence'))
 # Never accept an arbitrary document argument. This generator owns all content.
 run([sys.executable,'scripts/generate-fixtures.py',str(raw/'fixtures')])
 run(['cmake','-S',str(ROOT),'-B',str(build)])
 run(['cmake','--build',str(build),'-j','4'])
 reports={}
 for dpr in ('1','2'):
  folder=raw/f'dpr-{dpr}';folder.mkdir()
  env=dict(os.environ,LM_BUILD_DIR=str(build),LM_DESIGN_EVIDENCE=str(folder),
   LM_TEST_DOCUMENT=str(raw/'fixtures/多页 validation.odt'),QT_QPA_PLATFORM='offscreen',QT_QUICK_BACKEND='software',QT_SCALE_FACTOR=dpr)
  # Reuse the existing test driver and its full original matrix.
  result=run(['bash','scripts/run-design-lab.sh','--test','-o',str(folder/'tests.txt')+',txt'],env=env)
  (folder/'stderr.txt').write_text(result)
  tests=(folder/'tests.txt').read_text()
  if not re.search(r'Totals: \d+ passed, 0 failed, 0 skipped',tests): raise ValueError('Screenshot tests failed or skipped')
  reports[dpr]=json.loads((folder/'report.json').read_text())
 if git('rev-parse','HEAD') != source or git('status','--porcelain'): raise ValueError('Source changed during capture; keep raw evidence and rerun')
 selected=raw/'selected';manifest=prepare(raw,selected,source,branch,reports,repository)
 if not args.dry_run:
  preview=preview_worktree(ROOT/'.local/ui-previews-worktree');dest=preview/source
  if dest.exists():
   # Immutable evidence for each source SHA; verify and reuse an identical set.
   existing=json.loads((dest/'manifest.json').read_text())
   if [(x['file'],x['sha256']) for x in existing['screenshots']] != [(x['file'],x['sha256']) for x in manifest['screenshots']]:
    raise ValueError('Different evidence already exists for this source SHA; preserve it')
  else:
   shutil.copytree(selected,dest)
   (preview/'README.md').write_text(f'# LibreOffice Modern UI previews\n\nLatest validated source: `{source}` on `{branch}`.\n\n[Manifest]({source}/manifest.json) · [Overview]({source}/overview.png) · [Controlled live Writer]({source}/writer-live.png)\n\nOnly selected owned fixtures are published. Complete raw evidence remains ignored locally. Product visual acceptance is pending; publication does not trigger automatic ChatGPT review.\n')
   git('add',source,'README.md',cwd=preview)
   git('diff','--cached','--check',cwd=preview)
   git('commit','-m',f'preview: Qt UI evidence for {source[:12]}',cwd=preview)
  if args.push:
   env=dict(os.environ,GIT_TERMINAL_PROMPT='0')
   print(run(['git','push','origin','ui-previews'],cwd=preview,env=env))
 print(json.dumps({'sourceCommit':source,'localRaw':str(raw),'selectedImages':len(manifest['screenshots']),
  'published':args.push,'githubManifest':f'https://github.com/{repository}/blob/ui-previews/{source}/manifest.json',
  'githubDirectory':f'https://github.com/{repository}/tree/ui-previews/{source}'},ensure_ascii=False,indent=2))
if __name__=='__main__':
 try:
  (ROOT/'.local/ui-evidence').mkdir(parents=True,exist_ok=True)
  main()
 except (ValueError,subprocess.CalledProcessError,OSError,KeyError) as error:
  print(f'Evidence publishing failed: {error}',file=sys.stderr)
  if isinstance(error,subprocess.CalledProcessError): print(error.stdout,file=sys.stderr)
  sys.exit(1)
