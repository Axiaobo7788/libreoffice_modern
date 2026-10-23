#!/usr/bin/env python3
"""Extract pinned official layout data. Does not create a command registry."""
import argparse, csv, hashlib, json, re
from pathlib import Path
from urllib.request import urlopen
import xml.etree.ElementTree as ET
ROOT = Path(__file__).resolve().parents[2]
TAG = 'libreoffice-25.8.3.2'
BASE = f'https://raw.githubusercontent.com/LibreOffice/core/{TAG}/'
SOURCES = {
 'menu':'sw/uiconfig/swriter/menubar/menubar.xml',
 'standard':'sw/uiconfig/swriter/toolbar/standardbar.xml',
 'format':'sw/uiconfig/swriter/toolbar/textobjectbar.xml',
 'status':'sw/uiconfig/swriter/statusbar/statusbar.xml',
 'generic':'officecfg/registry/data/org/openoffice/Office/UI/GenericCommands.xcu',
 'writer':'officecfg/registry/data/org/openoffice/Office/UI/WriterCommands.xcu',
 'sidebar':'officecfg/registry/data/org/openoffice/Office/UI/Sidebar.xcu',
 'notebook':'sw/uiconfig/swriter/ui/notebookbar.ui',
 'shortcuts':'officecfg/registry/data/org/openoffice/Office/Accelerators.xcu'}
NS={'oor':'http://openoffice.org/2001/registry','menu':'http://openoffice.org/2001/menu', 'toolbar':'http://openoffice.org/2001/toolbar', 'xlink':'http://www.w3.org/1999/xlink'}
# Existing Registry identities: native actions or an explicit local LOK API.
# SaveAs opens the Qt filename/format picker; it never posts .uno:SaveAs. StyleApply
# is deliberately excluded: the toolbar selector has no Heading-1 arguments.
CONNECTED={'.uno:'+uno:cid for uno,cid in [('Bold','writer.bold'),('Italic','writer.italic'),('Underline','writer.underline'),('Strikeout','writer.strikeout'),('SuperScript','writer.superscript'),('SubScript','writer.subscript'),('ResetAttributes','writer.clearDirectFormatting'),('Undo','edit.undo'),('Redo','edit.redo'),('Save','file.save'),('SaveAs','file.saveAs'),('ExportDirectToPDF','file.exportPdf'),('InsertGraphic','writer.insertImage'),('WrapOff','writer.imageWrapNone'),('WrapOn','writer.imageWrapParallel'),('WrapIdeal','writer.imageWrapOptimal'),('WrapLeft','writer.imageWrapBefore'),('WrapRight','writer.imageWrapAfter'),('WrapThrough','writer.imageWrapThrough'),('InsertPagebreak','writer.pageBreak'),('InsertLinebreak','writer.lineBreak'),('InsertColumnBreak','writer.columnBreak'),('HyperlinkDialog','writer.insertHyperlink'),('InsertFootnote','writer.insertFootnote'),('InsertEndnote','writer.insertEndnote'),('InsertPlainTextContentControl','writer.insertPlainTextContentControl'),('InsertBookmark','writer.insertBookmark'),('InsertReferenceField','writer.insertReference'),('InsertAnnotation','writer.insertComment'),('InsertTable','writer.insertTable'),('InsertRowsBefore','writer.tableRowsBefore'),('InsertRowsAfter','writer.tableRowsAfter'),('InsertColumnsBefore','writer.tableColumnsBefore'),('InsertColumnsAfter','writer.tableColumnsAfter'),('DeleteRows','writer.tableDeleteRows'),('DeleteColumns','writer.tableDeleteColumns'),('DeleteTable','writer.tableDeleteTable'),('EntireCell','writer.tableSelectCell'),('EntireRow','writer.tableSelectRow'),('EntireColumn','writer.tableSelectColumn'),('SelectTable','writer.tableSelectTable'),('LeftPara','writer.alignLeft'),('CenterPara','writer.alignCenter'),('RightPara','writer.alignRight'),('JustifyPara','writer.alignJustify'),('DefaultBullet','writer.bullets'),('DefaultNumbering','writer.numbering'),('SpacePara1','writer.lineSpacing1'),('SpacePara15','writer.lineSpacing15'),('SpacePara2','writer.lineSpacing2'),('ParaspaceIncrease','writer.paragraphSpacingIncrease'),('ParaspaceDecrease','writer.paragraphSpacingDecrease'),('IncrementIndent','writer.indentIncrease'),('DecrementIndent','writer.indentDecrease'),('SelectAll','edit.selectAll'),('Copy','edit.copy'),('Cut','edit.cut'),('Paste','edit.paste')]}
CONNECTED['.uno:DeleteComment']='writer.deleteComment'
CONNECTED['.uno:Color']='writer.fontColor'
CONNECTED['.uno:Grow']='writer.increaseFontSize'
CONNECTED['.uno:Shrink']='writer.decreaseFontSize'
CONNECTED['.uno:InsertNonBreakingSpace']='writer.nonBreakingSpace'
CONNECTED['.uno:InsertHardHyphen']='writer.nonBreakingHyphen'
CONNECTED['.uno:InsertSoftHyphen']='writer.softHyphen'
CONNECTED['.uno:FormatPaintbrush']='writer.formatPaintbrush'
CONNECTED['.uno:ChangeCaseToUpper']='writer.changeCaseUpper'
CONNECTED['.uno:ChangeCaseToLower']='writer.changeCaseLower'
CONNECTED['.uno:InsertSymbol']='writer.insertSpecialCharacter'
CONNECTED['.uno:CharmapControl']='writer.insertSpecialCharacter'
CONNECTED['.uno:InsertMultiIndex']='writer.insertTableOfContents'
CONNECTED['.uno:UpdateCurIndex']='writer.updateTableOfContents'
CONNECTED['.uno:InsertObjectStarMath']='writer.insertFormulaObject'
CONNECTED['.uno:InsertDoc']='writer.insertDocument'
CONNECTED['.uno:ChangePicture']='writer.replaceImage'
CONNECTED['.uno:InsertSection']='writer.insertSection'
CONNECTED['.uno:EditRegion']='writer.editSections'
CONNECTED['.uno:RemoveBullets']='writer.removeList'
CONNECTED['.uno:NumberingStart']='writer.restartNumbering'
CONNECTED['.uno:ContinueNumbering']='writer.continueNumbering'
CONNECTED['.uno:PasteUnformatted']='edit.pasteUnformatted'
CONNECTED['.uno:StyleUpdateByExample']='writer.updateParagraphStyle'
CONNECTED['.uno:StyleNewByExample']='writer.createParagraphStyle'
CONNECTED['.uno:SplitCell']='writer.tableSplitCell'
CONNECTED['.uno:TableDialog']='writer.tableProperties'
CONNECTED['.uno:SaveACopy']='file.saveCopy'
CONNECTED['.uno:ExportDirectToEPUB']='file.exportEpub'
CONNECTED['.uno:SetDocumentProperties']='file.documentProperties'
CONNECTED['.uno:ConvertTableToText']='writer.tableToText'
CONNECTED['.uno:TableSort']='writer.tableSort'
CONNECTED['.uno:WordCountDialog']='writer.wordCount'
CONNECTED['.uno:SortDialog']='writer.sortSelection'
CONNECTED.update({
 '.uno:ControlCodes':'view.formattingMarks',
 '.uno:ShowTrackedChanges':'writer.showTrackedChanges',
 '.uno:PreviousTrackedChange':'writer.previousTrackedChange',
 '.uno:NextTrackedChange':'writer.nextTrackedChange',
 '.uno:AcceptTrackedChange':'writer.acceptTrackedChange',
 '.uno:AcceptTrackedChangeToNext':'writer.acceptTrackedChangeToNext',
 '.uno:RejectTrackedChange':'writer.rejectTrackedChange',
 '.uno:RejectTrackedChangeToNext':'writer.rejectTrackedChangeToNext',
 '.uno:AcceptAllTrackedChanges':'writer.acceptAllTrackedChanges',
 '.uno:RejectAllTrackedChanges':'writer.rejectAllTrackedChanges'})
# Local UI dispatcher, never forwarded as a LOK/UNO command.
CONNECTED['vnd.sun.star.findbar:FocusToFindbar']='edit.find'
CONNECTED['.uno:SearchDialog']='edit.findReplace'
CONNECTED['.uno:GotoPage']='edit.gotoPage'
def main():
 p=argparse.ArgumentParser(); p.add_argument('--cache',type=Path,required=True); p.add_argument('--fetch',action='store_true'); args=p.parse_args()
 roots={}; provenance={}
 for name,path in SOURCES.items():
  file=args.cache/path
  if args.fetch and not file.exists():
   file.parent.mkdir(parents=True,exist_ok=True); file.write_bytes(urlopen(BASE+path,timeout=30).read())
  raw=file.read_bytes(); roots[name]=ET.fromstring(raw); provenance[name]={'path':path,'url':BASE+path,'sha256':hashlib.sha256(raw).hexdigest()}
 labels={}
 for key in ('generic','writer'):
  for node in roots[key].iter('node'):
   cmd=node.get('{'+NS['oor']+'}name','')
   if not cmd.startswith(('.uno:', 'vnd.')): continue
   for prop in node.findall('prop'):
    if prop.get('{'+NS['oor']+'}name')=='Label':
     val=prop.find('value')
     if val is not None and val.text: labels[cmd]=val.text.replace('~','')
 inventory=[]
 def entries(node,region,parent=''):
  result=[]
  for order,el in enumerate(list(node)):
   kind=el.tag.rsplit('}',1)[-1]; attrs={k.rsplit('}',1)[-1]:v for k,v in el.attrib.items()}
   cmd=attrs.get('id',attrs.get('href','')); sep='separator' in kind
   if kind in ('menupopup',): continue
   label=labels.get(cmd,cmd.removeprefix('.uno:')) if not sep else ''
   item={'uno':cmd,'label':label,'separator':sep,'visible':attrs.get('visible','true')!='false','registryId':CONNECTED.get(cmd,''),'order':order,'attributes':attrs}
   popup=el.find('menu:menupopup',NS)
   if popup is not None: item['children']=entries(popup,region,parent+'/'+cmd)
   inventory.append({'region':region,'parent':parent,'order':order,'kind':kind,'uno':cmd,'label':label,'default_visible':item['visible'],'registry_id':item['registryId'],'implementation':'connected' if item['registryId'] else 'application-open' if cmd in ('.uno:Open','.uno:OpenFromWriter') else 'application-new-writer' if cmd == '.uno:AddDirect' else 'application-close-document' if cmd == '.uno:CloseDoc' else 'application-quit' if cmd == '.uno:Quit' else 'application-recent-documents' if cmd == '.uno:RecentFileList' else 'session-status' if cmd == '.uno:ModifiedStatus' else 'viewport-zoom' if cmd == '.uno:Zoom' else 'structural-reference' if popup is not None or sep else 'not-implemented','source':SOURCES[region],'attributes':json.dumps(attrs,ensure_ascii=False,sort_keys=True)})
   result.append(item)
  return result
 data={'version':'Classic Reference v0.1','tag':TAG,'sources':provenance}
 for region in ('menu','standard','format','status'): data[region]=entries(roots[region],region)
 assert len(data['menu'])==11
 # Sidebar/notebookbar/accelerators remain source references, not fake commands.
 data['sidebarPanels']=[n.get('{'+NS['oor']+'}name') for n in roots['sidebar'].iter('node') if n.find("prop[@oor:name='ImplementationURL']",NS) is not None]
 (ROOT/'qml/ClassicReference.js').write_text('// Derived layout: LibreOffice MPL-2.0 / incorporated Apache-2.0. See docs/ui/classic-reference.md.\n.pragma library\nvar data = '+json.dumps(data,ensure_ascii=False,separators=(',',':'))+';\n')
 with (ROOT/'docs/ui/official-command-inventory.csv').open('w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=list(inventory[0]),lineterminator="\n"); w.writeheader(); w.writerows(inventory)
 (ROOT/'docs/ui/official-reference-sources.json').write_text(json.dumps({'tag':TAG,'sources':provenance},indent=2)+'\n')
 print(json.dumps({'inventoryRows':len(inventory),'topMenus':len(data['menu']),'standardVisible':sum(x['visible'] and not x['separator'] for x in data['standard']),'formatVisible':sum(x['visible'] and not x['separator'] for x in data['format'])}))
if __name__=='__main__': main()
