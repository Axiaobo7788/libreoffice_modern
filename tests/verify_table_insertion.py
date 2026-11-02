#!/usr/bin/env python3
"""Independent bounded ODT table/cell oracle; no native command success assumption."""
import hashlib,json,sys,re
from pathlib import Path
from xml.etree import ElementTree as E
from zipfile import ZipFile
NS={'office':'urn:oasis:names:tc:opendocument:xmlns:office:1.0','text':'urn:oasis:names:tc:opendocument:xmlns:text:1.0','table':'urn:oasis:names:tc:opendocument:xmlns:table:1.0','style':'urn:oasis:names:tc:opendocument:xmlns:style:1.0','fo':'urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0','xlink':'http://www.w3.org/1999/xlink'}
def body(path):
 with ZipFile(path) as z:
  result=E.fromstring(z.read('content.xml')).find('office:body/office:text',NS)
  assert result is not None
  return result

def paragraphs(node):return [''.join(p.itertext()) for p in node.findall('text:p',NS)]
def links(node):return [(a.get('{'+NS['xlink']+'}href'),''.join(a.itertext())) for a in node.findall('.//text:a',NS)]
args=sys.argv[1:]
if args[:1]==['--border']:
 source,baseline,none,outer,undo,redo,reopened=args[1:];assert len(args)==8
 def content(path):
  with ZipFile(path) as z:return z.read('content.xml')
 def borders(path):
  node=body(path);tables=node.findall('.//table:table',NS);assert len(tables)==1,(path,len(tables))
  root=E.fromstring(content(path))
  return [p.get('{'+NS['fo']+'}border') for p in root.findall('.//style:table-cell-properties',NS) if p.get('{'+NS['fo']+'}border') is not None]
 expected={'none':'none','outer':'0.5pt solid #000000','undo':'none','redo':'0.5pt solid #000000','reopened':'0.5pt solid #000000'}
 paths={'baseline':baseline,'none':none,'outer':outer,'undo':undo,'redo':redo,'reopened':reopened}
 checks=[]
 for name,path in paths.items():
  values=borders(path)
  if name in expected:assert values==[expected[name]],(name,values,expected[name])
  checks.append({'file':Path(path).name,'explicitBorders':values,'sha256':hashlib.sha256(Path(path).read_bytes()).hexdigest()})
 assert content(none)==content(undo),'Undo did not restore exact border-none content.xml'
 assert content(outer)==content(redo)==content(reopened),'Redo/reopen did not preserve exact outer-border content.xml'
 print(json.dumps({'status':'PASS','scope':'Writer 25.8.3.2 single-cell none/outer border mutation with exact ODF Undo/Redo/save/reopen; UI and arbitrary style fidelity are separate','checks':checks},ensure_ascii=False));sys.exit(0)
if args[:1]==['--background']:
 source,baseline,colored,undo,redo,reopened,nofill=args[1:];assert len(args)==8
 def content(path):
  with ZipFile(path) as z:return z.read('content.xml')
 def backgrounds(path):
  root=E.fromstring(content(path))
  return [p.get('{'+NS['fo']+'}background-color') for p in root.findall('.//style:table-cell-properties',NS) if p.get('{'+NS['fo']+'}background-color') is not None]
 expected={'baseline':[],'colored':['#ffbf00'],'undo':[],'redo':['#ffbf00'],'reopened':['#ffbf00'],'nofill':['transparent']}
 paths={'baseline':baseline,'colored':colored,'undo':undo,'redo':redo,'reopened':reopened,'nofill':nofill}
 checks=[]
 for name,path in paths.items():
  values=backgrounds(path);assert values==expected[name],(name,values,expected[name])
  checks.append({'file':Path(path).name,'cellBackgroundColors':values,'sha256':hashlib.sha256(Path(path).read_bytes()).hexdigest()})
 assert content(baseline)==content(undo),'Undo did not restore exact transparent baseline content.xml'
 assert content(colored)==content(redo)==content(reopened),'Redo/reopen did not preserve exact Gold background content.xml'
 print(json.dumps({'status':'PASS','scope':'Writer 25.8.3.2 single-cell official Gold/No Fill background mutation with exact ODF Undo/Redo/save/reopen; live current-color state and arbitrary style fidelity are separate','checks':checks},ensure_ascii=False));sys.exit(0)
if args[:1]==['--vertical-alignment']:
 source,baseline,centered,undo,redo,reopened,bottom=args[1:];assert len(args)==8
 def content(path):
  with ZipFile(path) as z:return z.read('content.xml')
 def alignments(path):
  root=E.fromstring(content(path))
  return [p.get('{'+NS['style']+'}vertical-align') for p in root.findall('.//style:table-cell-properties',NS) if p.get('{'+NS['style']+'}vertical-align') is not None]
 expected={'baseline':[],'centered':['middle'],'undo':[],'redo':['middle'],'reopened':['middle'],'bottom':['bottom']}
 paths={'baseline':baseline,'centered':centered,'undo':undo,'redo':redo,'reopened':reopened,'bottom':bottom}
 checks=[]
 for name,path in paths.items():
  values=alignments(path);assert values==expected[name],(name,values,expected[name])
  checks.append({'file':Path(path).name,'cellVerticalAlignments':values,'sha256':hashlib.sha256(Path(path).read_bytes()).hexdigest()})
 assert content(baseline)==content(undo),'Undo did not restore exact top-aligned baseline content.xml'
 assert content(centered)==content(redo)==content(reopened),'Redo/reopen did not preserve exact centered content.xml'
 print(json.dumps({'status':'PASS','scope':'Writer 25.8.3.2 single-cell Top/Center/Bottom vertical-alignment mutation with exact ODF Undo/Redo/save/reopen; live checked state and arbitrary table fidelity are separate','checks':checks},ensure_ascii=False));sys.exit(0)
if args[:1]==['--readonly-copy']:
 source,target=args[1:];assert len(args)==3
 with ZipFile(source) as z:
  settings=z.read('settings.xml')
  settings,n=re.subn(rb'(<config:config-item\s[^>]*config:name="LoadReadonly"[^>]*>)false(</config:config-item>)',rb'\g<1>true\g<2>',settings)
  assert n==1, 'Expected exactly one native LoadReadonly=false setting'
  with ZipFile(target,'w') as output:
   for entry in z.infolist():output.writestr(entry,settings if entry.filename=='settings.xml' else z.read(entry.filename))
 print(json.dumps({'status':'PASS','scope':'Controlled readonly-copy fixture only; native readOnly must be tested separately'}))
 sys.exit(0)
if args[:1]==['--options']:
 source,*specs=args[1:];assert specs
 original=body(source);expected=paragraphs(original);assert not original.findall('.//table:table',NS)
 expectedOptions={
  'heading-split':(True,False),
  'heading-dontsplit':(True,True),
  'no-heading-split':(False,False),
  'no-heading-dontsplit':(False,True),
 }
 def option_state(path,expectedRows,expectedColumns):
  with ZipFile(path) as archive:root=E.fromstring(archive.read('content.xml'))
  text=root.find('office:body/office:text',NS);tables=text.findall('.//table:table',NS);assert len(tables)==1,(path,len(tables))
  table=tables[0];rows=table.findall('.//table:table-row',NS);assert len(rows)==expectedRows,(path,len(rows),expectedRows)
  assert all(len(row.findall('table:table-cell',NS))==expectedColumns for row in rows),(path,expectedColumns)
  header=table.find('table:table-header-rows',NS) is not None
  styleName=table.get('{'+NS['table']+'}style-name');assert styleName
  styles=root.findall('.//style:style',NS)
  matches=[style for style in styles if style.get('{'+NS['style']+'}family')=='table' and style.get('{'+NS['style']+'}name')==styleName]
  assert len(matches)==1,(path,styleName,len(matches))
  props=matches[0].find('style:table-properties',NS);assert props is not None
  dontSplit=props.get('{'+NS['style']+'}may-break-between-rows')=='false'
  return header,dontSplit
 checks=[]
 for spec in specs:
  mode,path=spec.split('=',1);expectedRows,expectedColumns=4,2
  if '@' in mode:
   mode,dimensions=mode.split('@',1);expectedRows,expectedColumns=map(int,dimensions.split('x',1))
  if mode=='undo':
   node=body(path);assert not node.findall('.//table:table',NS),(path,'Undo retained table')
   assert paragraphs(node)==expected,(path,paragraphs(node),expected)
   state={'heading':False,'dontSplit':False,'tableCount':0}
  else:
   assert mode in expectedOptions,mode
   heading,dontSplit=option_state(path,expectedRows,expectedColumns);assert (heading,dontSplit)==expectedOptions[mode],(path,heading,dontSplit,expectedOptions[mode])
   assert paragraphs(body(path))==expected+[''],(path,paragraphs(body(path)),expected)
   state={'heading':heading,'dontSplit':dontSplit,'tableCount':1,'rows':expectedRows,'columns':expectedColumns}
  checks.append({'file':Path(path).name,'mode':mode,**state,'sha256':hashlib.sha256(Path(path).read_bytes()).hexdigest()})
 print(json.dumps({'status':'PASS','scope':'Writer 25.8.3.2 typed InsertTable Heading and DontSplit Flags with semantic ODF header/may-break state; arbitrary repeated heading rows remain unavailable','checks':checks},ensure_ascii=False));sys.exit(0)
if args[:1]==['--delete-input']:
 mode=args[1];assert mode in ('table','last-column')
 source,*saved=args[2:];assert len(saved)==5
 original=body(source);expected=paragraphs(original);assert not original.findall('.//table:table',NS)
 checks=[]
 for i,path in enumerate(saved):
  node=body(path);tables=node.findall('.//table:table',NS)
  assert len(tables)==(1 if i==0 else 0),(path,len(tables))
  if i==0:
   assert paragraphs(node)==expected+[''],(path,paragraphs(node))
   rows=tables[0].findall('table:table-row',NS)
   wanted=[['Cell one']] if mode=='last-column' else [['A1: 你好','B1: 世界X'],['','']]
   actual=[[''.join(c.itertext()) for c in r.findall('table:table-cell',NS)] for r in rows]
   assert actual==wanted,(path,actual,wanted)
  else:
   assert paragraphs(node)==expected+['ZX' if i==2 else 'ZX你好'],(path,paragraphs(node),expected)
  assert links(node)==links(original),(path,links(node),links(original))
  checks.append({'file':Path(path).name,'tableCount':len(tables),'exactBodyAndInputVerified':True,'originalParagraphsAndLinksPreserved':True,'sha256':hashlib.sha256(Path(path).read_bytes()).hexdigest()})
 print(json.dumps({'status':'PASS','scope':mode+' deletion then immediate native keyboard/IME, text Undo/Redo/save/reopen; no stale-cell content; ODF alone does not prove focus or real IME','checks':checks},ensure_ascii=False));sys.exit(0)
if args[:1]==['--convert-to-text']:
 source,baseline,applied,undone,redone,reopened=args[1:];assert len(args)==7
 expected=[['A1 中文','B1 value'],['A2 first','B2 value']]
 def tables(path):return body(path).findall('.//table:table',NS)
 def matrix(path):
  found=tables(path);assert len(found)==1,(path,len(found))
  return [[''.join(cell.itertext()) for cell in row.findall('table:table-cell',NS)] for row in found[0].findall('table:table-row',NS)]
 def rendered_paragraph(paragraph):
  value=paragraph.text or ''
  for child in paragraph:
   if child.tag=='{'+NS['text']+'}tab':value+='\t'
   elif child.tag=='{'+NS['text']+'}line-break':value+='\n'
   else:value+=''.join(child.itertext())
   value+=child.tail or ''
  return value
 def converted(path):
  node=body(path);assert not tables(path),(path,len(tables(path)))
  values=[rendered_paragraph(p) for p in node.findall('text:p',NS)]
  assert values[-3:]==['A1 中文\tB1 value','A2 first\tB2 value',''],(path,values)
  return {'paragraphs':values,'tabCount':sum(len(p.findall('.//text:tab',NS)) for p in node.findall('text:p',NS)),'links':links(node)}
 original=body(source);originalParagraphs=paragraphs(original);originalLinks=links(original)
 assert not tables(source)
 assert matrix(baseline)==expected and matrix(undone)==expected
 checks=[]
 signatures=[]
 for name,path in [('baseline',baseline),('applied',applied),('undo',undone),('redo',redone),('reopened',reopened)]:
  node=body(path);tableCount=len(node.findall('.//table:table',NS))
  item={'file':Path(path).name,'tableCount':tableCount,'sha256':hashlib.sha256(Path(path).read_bytes()).hexdigest()}
  if name in ('applied','redo','reopened'):
   value=converted(path);assert value['tabCount']==2,(path,value['tabCount'])
   assert value['paragraphs'][:-3]==originalParagraphs,(path,value['paragraphs'],originalParagraphs)
   assert value['links']==originalLinks,(path,value['links'],originalLinks)
   signature=(value['paragraphs'],value['tabCount'],value['links']);signatures.append(signature)
   item.update({'convertedParagraphs':value['paragraphs'][-3:],'tabCount':value['tabCount']})
  checks.append(item)
 assert signatures[0]==signatures[1]==signatures[2],'Redo/reopen did not preserve converted text semantics'
 assert paragraphs(body(baseline))==paragraphs(body(undone))==originalParagraphs+['']
 print(json.dumps({'status':'PASS','scope':'Writer 25.8.3.2 typed tab-delimited Table to Text workflow with native history/context/dirty and semantic ODF Undo/Redo/save/reopen; semicolon, paragraph and custom delimiters plus nested tables, merged cells, protection and tracked changes remain separate','checks':checks},ensure_ascii=False));sys.exit(0)
if args[:1]==['--convert-to-table']:
 source,baseline,applied,undone,redone,reopened=args[1:];assert len(args)==7
 expected=[['A1 中文','B1 value'],['A2 first','B2 value']]
 expectedParagraphs=['A1 中文\tB1 value','A2 first\tB2 value']
 def rendered_paragraph(paragraph):
  value=paragraph.text or ''
  for child in paragraph:
   if child.tag=='{'+NS['text']+'}tab':value+='\t'
   elif child.tag=='{'+NS['text']+'}line-break':value+='\n'
   else:value+=''.join(child.itertext())
   value+=child.tail or ''
  return value
 def top_level_paragraphs(path):return [rendered_paragraph(p) for p in body(path).findall('text:p',NS)]
 def tables(path):return body(path).findall('.//table:table',NS)
 def text_state(path):
  found=tables(path);assert not found,(path,len(found))
  values=top_level_paragraphs(path);assert values==expectedParagraphs,(path,values,expectedParagraphs)
  tabCount=sum(len(p.findall('.//text:tab',NS)) for p in body(path).findall('text:p',NS))
  assert tabCount==2,(path,tabCount)
  return (tuple(values),tabCount)
 def table_state(path):
  node=body(path);found=node.findall('.//table:table',NS);assert len(found)==1,(path,len(found))
  rows=found[0].findall('table:table-row',NS);assert len(rows)==2,(path,len(rows))
  cells=[row.findall('table:table-cell',NS) for row in rows]
  assert all(len(row)==2 for row in cells),(path,[len(row) for row in cells])
  matrix=[[''.join(cell.itertext()) for cell in row] for row in cells]
  assert matrix==expected,(path,matrix,expected)
  outside=top_level_paragraphs(path)
  assert all(not value for value in outside),(path,outside)
  return (tuple(tuple(row) for row in matrix),tuple(outside))
 textSignatures=[];tableSignatures=[];checks=[]
 for name,path in [('baseline',baseline),('applied',applied),('undo',undone),('redo',redone),('reopened',reopened)]:
  item={'file':Path(path).name,'sha256':hashlib.sha256(Path(path).read_bytes()).hexdigest()}
  if name in ('baseline','undo'):
   signature=text_state(path);textSignatures.append(signature)
   item.update({'tableCount':0,'topLevelParagraphs':list(signature[0]),'tabCount':signature[1]})
  else:
   signature=table_state(path);tableSignatures.append(signature)
   item.update({'tableCount':1,'rows':2,'columns':2,'matrix':[list(row) for row in signature[0]],'nonEmptyTopLevelParagraphs':0})
  checks.append(item)
 assert textSignatures[0]==textSignatures[1],'Undo did not restore exact tab-delimited paragraph semantics'
 assert tableSignatures[0]==tableSignatures[1]==tableSignatures[2],'Redo/reopen did not preserve converted table semantics'
 print(json.dumps({'status':'PASS','scope':'Writer 25.8.3.2 tab-delimited Text to Table semantic ODF preflight with exact two-paragraph Undo and exact 2x2 applied/Redo/save/reopen states; no duplicate source text outside the table; runtime dispatch, history, readonly and UI behavior require separate evidence','sourceSha256':hashlib.sha256(Path(source).read_bytes()).hexdigest(),'checks':checks},ensure_ascii=False));sys.exit(0)
deletion=args[:1]==['--delete']
dimensions=args[:1]==['--dimensions']
cellText=args[:1]==['--cell-text']
structure=args[:1]==['--structure']
split=args[:1]==['--split']
if split:
 mode=args[1];amount=int(args[2]);assert mode in ('horizontal','horizontal-proportional','vertical') and 2<=amount<=20
 source,*saved=args[3:];assert len(saved)==5
 changed=(1,amount,True) if mode=='vertical' else (amount,1,True)
 shapes=[(1,1,True),changed,(1,1,True),changed,changed]
elif deletion:
 mode=args[1];nonInitialCell=mode.endswith('-b2');operation=mode[:-3] if nonInitialCell else mode
 assert operation in ('delete-rows','delete-columns','delete-table','delete-last-row','delete-last-column')
 source,*saved=args[2:];assert len(saved)==5
 baseRows,baseCols=(1,2) if mode=='delete-last-row' else (2,1) if mode=='delete-last-column' else (2,2)
 changed=(1,2,True) if operation=='delete-rows' else (2,1,True) if operation=='delete-columns' else (0,0,False)
 shapes=[(baseRows,baseCols,True),changed,(baseRows,baseCols,True),changed,changed]
elif structure:
 mode=args[1];nonInitialCell=mode.endswith('-b2');operation=mode[:-3] if nonInitialCell else mode
 assert operation in ('rows-before','rows-after','columns-before','columns-after')
 source,*saved=args[2:];assert len(saved)==5
 changed=(3,2,True) if mode.startswith('rows') else (2,3,True)
 shapes=[(2,2,True),changed,(2,2,True),changed,changed]
elif cellText:
 expectedCells=args[1:3];assert len(expectedCells)==2
 source,*saved=args[3:];assert len(saved)==2
 shapes=[(2,2,True),(2,2,True)]
elif dimensions:
 rows,cols=map(int,args[1:3]);assert 1<=rows<=32 and 1<=cols<=32 and rows*cols<=256
 source,*saved=args[3:];assert len(saved)==1
 shapes=[(rows,cols,False)]
else:
 source,*saved=args;assert len(saved) in (1,2,5,7)
 shapes=[(0,0,False)] if len(saved)==1 else [(2,2,False),(2,2,True)] if len(saved)==2 else [(2,2,False),(0,0,False),(2,2,False),(2,2,True),(2,2,True),(1,1,False),(32,8,False)]
original=body(source);expected=paragraphs(original);assert not original.findall('.//table:table',NS)
shapes=shapes[:len(saved)]
checks=[]
for path,(rows,cols,filled) in zip(saved,shapes):
 node=body(path);tables=node.findall('.//table:table',NS)
 assert len(tables)==(1 if rows else 0),(path,len(tables))
 assert paragraphs(node)==expected+([''] if rows or deletion else []),(path,paragraphs(node),expected)
 assert links(node)==links(original),(path,links(node),links(original))
 values=[]
 for t in tables:
  assert t.get('{'+NS['table']+'}name')
  actualRows=t.findall('table:table-row',NS);assert len(actualRows)==rows,(path,len(actualRows),rows)
  for r in actualRows:
   cells=r.findall('table:table-cell',NS);assert len(cells)==cols,(path,len(cells),cols)
   values.append([''.join(c.itertext()) for c in cells])
 wanted=[['']*cols for _ in range(rows)]
 if filled:
  if split:
   wanted[0][0]='A1 中文'
  elif deletion:
   initial=[['A1 中文','B1 value'],['A2 firstA2 second','B2 value']] if nonInitialCell else [['A1 中文','B1 value'],['','']]
   if mode=='delete-last-row':initial=[['A1 中文','B1 value']]
   elif mode=='delete-last-column':initial=[['A1 中文'],['B1 value']]
   wanted=initial if (rows,cols)==(baseRows,baseCols) else [initial[0 if nonInitialCell else 1]] if operation=='delete-rows' else [[r[0 if nonInitialCell else 1]] for r in initial]
   if nonInitialCell and (rows,cols)==(2,2):assert paragraphs(actualRows[1].findall('table:table-cell',NS)[0])==['A2 first','A2 second']
   if nonInitialCell and operation=='delete-columns' and cols==1:assert paragraphs(actualRows[1].findall('table:table-cell',NS)[0])==['A2 first','A2 second']
  elif structure:
   if nonInitialCell:
    cells=[(0,0,'A1 中文'),(0,1,'B1 value'),(1,0,'A2 firstA2 second'),(1,1,'B2 value')]
    for r,c,text in cells:
     shiftedR=r+(1 if rows==3 and operation=='rows-before' and r==1 else 0)
     shiftedC=c+(1 if cols==3 and operation=='columns-before' and c==1 else 0)
     wanted[shiftedR][shiftedC]=text
    multiRow=2 if rows==3 and operation=='rows-before' else 1
    multiCell=actualRows[multiRow].findall('table:table-cell',NS)[0]
    assert paragraphs(multiCell)==['A2 first','A2 second'],(path,paragraphs(multiCell))
   else:
    ri=1 if operation=='rows-before' and rows==3 else 0
    ci=1 if operation=='columns-before' and cols==3 else 0
    wanted[ri][ci]='A1 中文'
    wanted[ri][ci+(2 if operation=='columns-after' and cols==3 else 1)]='B1 value'
  else:wanted[0]=expectedCells if cellText else ['A1 中文','B1 value']
 assert values==wanted,(path,values,wanted)
 checks.append({'file':Path(path).name,'rows':rows,'columns':cols,'cells':rows*cols,'cellTextVerified':True,'originalParagraphsAndLinksPreserved':True,'sha256':hashlib.sha256(Path(path).read_bytes()).hexdigest()})
if split:
 def content(path):
  with ZipFile(path) as z:return z.read('content.xml')
 assert content(saved[0])==content(saved[2]),'Undo did not restore exact baseline content.xml'
 assert content(saved[1])==content(saved[3])==content(saved[4]),'Redo/reopen did not preserve exact split content.xml'
scope="Explicit dimensions and empty cells" if dimensions else "Pre-dispatch rejection preserves original paragraphs/links with no table" if len(saved)==1 else "Controlled2x2/cell/Undo/Redo/ODT reopen"
if len(saved)==2:scope="Explicit native IME A1/B1 text and save/reopen" if cellText else "Stale native cell-context replacement/insertion rejected; original A1/B1 and document preserved"
if len(saved)==7:scope+=" and1x1/32x8 dimension boundaries"
if deletion:scope="Argument-free "+mode+" current-cell deletion including last row/column removal; native history/save/reopen"
if structure:scope="Argument-free "+mode+" native structure/cell preservation/Undo/Redo/save/reopen"
if split:scope="Typed "+mode+" current-cell split; exact content.xml Undo/Redo/save/reopen"
print(json.dumps({"status":"PASS","scope":scope+"; ODF oracle alone does not prove UI/nested/protection/arbitrary fidelity","checks":checks},ensure_ascii=False))
