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
 'anchor':'sw/uiconfig/swriter/popupmenu/anchor.xml',
 'textContext':'sw/uiconfig/swriter/popupmenu/text.xml',
 'imageContext':'sw/uiconfig/swriter/popupmenu/graphic.xml',
 'standard':'sw/uiconfig/swriter/toolbar/standardbar.xml',
 'format':'sw/uiconfig/swriter/toolbar/textobjectbar.xml',
 'frame':'sw/uiconfig/swriter/toolbar/frameobjectbar.xml',
 'table':'sw/uiconfig/swriter/toolbar/tableobjectbar.xml',
 'changes':'sw/uiconfig/swriter/toolbar/changes.xml',
 'status':'sw/uiconfig/swriter/statusbar/statusbar.xml',
 'startMenu':'framework/uiconfig/startmodule/menubar/menubar.xml',
 'newMenu':'officecfg/registry/data/org/openoffice/Office/Common.xcu',
 'generic':'officecfg/registry/data/org/openoffice/Office/UI/GenericCommands.xcu',
 'writer':'officecfg/registry/data/org/openoffice/Office/UI/WriterCommands.xcu',
 'sidebar':'officecfg/registry/data/org/openoffice/Office/UI/Sidebar.xcu',
 'notebook':'sw/uiconfig/swriter/ui/notebookbar.ui',
 'shortcuts':'officecfg/registry/data/org/openoffice/Office/Accelerators.xcu'}
NS={'oor':'http://openoffice.org/2001/registry','install':'http://openoffice.org/2004/installation','menu':'http://openoffice.org/2001/menu', 'toolbar':'http://openoffice.org/2001/toolbar', 'xlink':'http://www.w3.org/1999/xlink'}
# Existing Registry identities: native actions or an explicit local LOK API.
# SaveAs opens the Qt filename/format picker; it never posts .uno:SaveAs. StyleApply
# is deliberately excluded: the toolbar selector has no Heading-1 arguments.
CONNECTED={'.uno:'+uno:cid for uno,cid in [('Bold','writer.bold'),('Italic','writer.italic'),('Underline','writer.underline'),('Strikeout','writer.strikeout'),('SuperScript','writer.superscript'),('SubScript','writer.subscript'),('ResetAttributes','writer.clearDirectFormatting'),('Undo','edit.undo'),('Redo','edit.redo'),('Save','file.save'),('SaveAs','file.saveAs'),('ExportDirectToPDF','file.exportPdf'),('InsertGraphic','writer.insertImage'),('WrapOff','writer.imageWrapNone'),('WrapOn','writer.imageWrapParallel'),('WrapIdeal','writer.imageWrapOptimal'),('WrapLeft','writer.imageWrapBefore'),('WrapRight','writer.imageWrapAfter'),('WrapThrough','writer.imageWrapThrough'),('ObjectAlignLeft','writer.imageAlignLeft'),('AlignCenter','writer.imageAlignCenter'),('ObjectAlignRight','writer.imageAlignRight'),('AlignUp','writer.imageAlignTop'),('AlignMiddle','writer.imageAlignMiddle'),('AlignDown','writer.imageAlignBottom'),('BringToFront','writer.imageArrangeBringToFront'),('ObjectForwardOne','writer.imageArrangeForwardOne'),('ObjectBackOne','writer.imageArrangeBackOne'),('SendToBack','writer.imageArrangeSendToBack'),('InsertPagebreak','writer.pageBreak'),('InsertLinebreak','writer.lineBreak'),('InsertColumnBreak','writer.columnBreak'),('HyperlinkDialog','writer.insertHyperlink'),('InsertFootnote','writer.insertFootnote'),('InsertEndnote','writer.insertEndnote'),('InsertPlainTextContentControl','writer.insertPlainTextContentControl'),('InsertBookmark','writer.insertBookmark'),('InsertReferenceField','writer.insertReference'),('InsertAnnotation','writer.insertComment'),('InsertTable','writer.insertTable'),('InsertRowsBefore','writer.tableRowsBefore'),('InsertRowsAfter','writer.tableRowsAfter'),('InsertColumnsBefore','writer.tableColumnsBefore'),('InsertColumnsAfter','writer.tableColumnsAfter'),('DeleteRows','writer.tableDeleteRows'),('DeleteColumns','writer.tableDeleteColumns'),('DeleteTable','writer.tableDeleteTable'),('EntireCell','writer.tableSelectCell'),('EntireRow','writer.tableSelectRow'),('EntireColumn','writer.tableSelectColumn'),('SelectTable','writer.tableSelectTable'),('LeftPara','writer.alignLeft'),('CenterPara','writer.alignCenter'),('RightPara','writer.alignRight'),('JustifyPara','writer.alignJustify'),('DefaultBullet','writer.bullets'),('DefaultNumbering','writer.numbering'),('SpacePara1','writer.lineSpacing1'),('SpacePara15','writer.lineSpacing15'),('SpacePara2','writer.lineSpacing2'),('ParaspaceIncrease','writer.paragraphSpacingIncrease'),('ParaspaceDecrease','writer.paragraphSpacingDecrease'),('IncrementIndent','writer.indentIncrease'),('DecrementIndent','writer.indentDecrease'),('SelectAll','edit.selectAll'),('Copy','edit.copy'),('Cut','edit.cut'),('Paste','edit.paste')]}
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
CONNECTED['.uno:ChangeCaseRotateCase']='writer.changeCaseCycle'
CONNECTED['.uno:ChangeCaseToSentenceCase']='writer.changeCaseSentence'
CONNECTED['.uno:ChangeCaseToTitleCase']='writer.changeCaseTitle'
CONNECTED['.uno:ChangeCaseToToggleCase']='writer.changeCaseToggle'
CONNECTED['.uno:InsertSymbol']='writer.insertSpecialCharacter'
CONNECTED['.uno:CharmapControl']='writer.insertSpecialCharacter'
CONNECTED['.uno:InsertMultiIndex']='writer.insertTableOfContents'
CONNECTED['.uno:UpdateCurIndex']='writer.updateTableOfContents'
CONNECTED['.uno:EditCurIndex']='writer.editTableOfContents'
CONNECTED['.uno:RemoveTableOf']='writer.removeTableOfContents'
CONNECTED['.uno:InsertObjectStarMath']='writer.insertFormulaObject'
CONNECTED['.uno:InsertDoc']='writer.insertDocument'
CONNECTED['.uno:ChangePicture']='writer.replaceImage'
CONNECTED['.uno:InsertSection']='writer.insertSection'
CONNECTED['.uno:EditRegion']='writer.editSections'
CONNECTED['.uno:RemoveBullets']='writer.removeList'
CONNECTED['.uno:NumberingStart']='writer.restartNumbering'
CONNECTED['.uno:ContinueNumbering']='writer.continueNumbering'
CONNECTED['.uno:IncrementLevel']='writer.listPromote'
CONNECTED['.uno:DecrementLevel']='writer.listDemote'
CONNECTED['.uno:IncrementSubLevels']='writer.listPromoteSubLevels'
CONNECTED['.uno:DecrementSubLevels']='writer.listDemoteSubLevels'
CONNECTED['.uno:InsertNeutralParagraph']='writer.listInsertUnnumbered'
CONNECTED['.uno:PasteUnformatted']='edit.pasteUnformatted'
CONNECTED['.uno:StyleUpdateByExample']='writer.updateParagraphStyle'
CONNECTED['.uno:StyleNewByExample']='writer.createParagraphStyle'
CONNECTED['.uno:ParagraphDialog']='writer.paragraphDialog'
CONNECTED['.uno:FormatColumns']='writer.pageColumns'
# Writer routes these Format > Align Text pseudo-slots to the same paragraph
# adjustment slots used by the Formatting toolbar whenever the active shell is
# a text context (sw/source/uibase/uiview/view2.cxx and viewstat.cxx).  The
# Registry commands below already fail closed outside the product's verified
# native text context, so the menu aliases do not invent a second dispatcher or
# infer checked state from the last click.
CONNECTED.update({
 '.uno:CommonAlignLeft':'writer.alignLeft',
 '.uno:CommonAlignHorizontalCenter':'writer.alignCenter',
 '.uno:CommonAlignRight':'writer.alignRight',
 '.uno:CommonAlignJustified':'writer.alignJustify',
})
CONNECTED['.uno:FontDialog']='writer.characterDialog'
CONNECTED['.uno:Shadowed']='writer.shadow'
CONNECTED['.uno:OutlineFont']='writer.outlineFont'
CONNECTED['.uno:SplitCell']='writer.tableSplitCell'
CONNECTED['.uno:SplitTable']='writer.tableSplitTable'
CONNECTED['.uno:CellVertTop']='writer.tableCellVertTop'
CONNECTED['.uno:CellVertCenter']='writer.tableCellVertCenter'
CONNECTED['.uno:CellVertBottom']='writer.tableCellVertBottom'
CONNECTED['.uno:InsertCaptionDialog']='writer.insertTableCaption'
CONNECTED['.uno:TableDialog']='writer.tableProperties'
CONNECTED['.uno:DistributeRows']='writer.tableDistributeRows'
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
 '.uno:RejectAllTrackedChanges':'writer.rejectAllTrackedChanges',
 '.uno:ReinstateTrackedChange':'writer.reinstateTrackedChange',
 '.uno:OnlineAutoFormat':'writer.onlineAutoFormat'})
# Local UI dispatcher, never forwarded as a LOK/UNO command.
CONNECTED['vnd.sun.star.findbar:FocusToFindbar']='edit.find'
CONNECTED['.uno:SearchDialog']='edit.findReplace'
CONNECTED['.uno:GotoPage']='edit.gotoPage'

# Commands connected by LmClassicChrome's presentation adapter rather than by
# the generated reference model itself. The inventory still records the real
# Registry identity without changing the pinned layout data.
INVENTORY_REGISTRY_OVERRIDES = {
 '.uno:InsertIndexesEntry': 'writer.insertIndexEntry',
 '.uno:SpellOnline': 'writer.spellOnline',
 '.uno:SpellingAndGrammarDialog': 'writer.spellingGrammar',
 '.uno:ThesaurusDialog': 'writer.thesaurus',
 '.uno:SetAnchorToPara': 'writer.imageAnchorParagraph',
 '.uno:SetAnchorAtChar': 'writer.imageAnchorCharacter',
 '.uno:SetAnchorToChar': 'writer.imageAnchorAsCharacter',
 '.uno:ViewTrackChanges': 'writer.showTrackedChanges',
}

ANCHOR_INVENTORY_LABELS = {
 '.uno:SetAnchorToPara': 'To Paragraph',
 '.uno:SetAnchorAtChar': 'To Character',
 '.uno:SetAnchorToChar': 'As Character',
 '.uno:SetAnchorToFrame': 'To Frame',
}

# Presentation-layer ownership that is intentionally separate from the command
# registry. Keys are occurrence-specific because a command may be a native
# viewport control in one surface while remaining unsupported in another.
IMPLEMENTATION_OVERRIDES = {
 ('frame', '', '.uno:AnchorMenu'): 'connected-action-submenu',
 ('frame', '', '.uno:ObjectAlign'): 'connected-action-submenu',
 ('imageContext', '', '.uno:AnchorMenu'): 'connected-action-submenu',
 ('imageContext', '', '.uno:WrapMenu'): 'connected-action-submenu',
 ('imageContext', '', '.uno:ObjectAlign'): 'connected-action-submenu',
 ('imageContext', '', '.uno:ArrangeFrameMenu'): 'connected-action-submenu',
 ('menu', '/.uno:ViewMenu/.uno:PagesLayout', '.uno:SinglePagePerRow'): 'qt-writer-view-layout',
 ('menu', '/.uno:ViewMenu/.uno:PagesLayout', '.uno:MultiplePagesPerRow'): 'qt-writer-view-layout',
 ('menu', '/.uno:ViewMenu/.uno:PagesLayout', '.uno:BookView'): 'qt-writer-view-layout',
 ('menu', '/.uno:ViewMenu/.uno:ZoomMenu', '.uno:ZoomPage'): 'viewport-whole-page',
 ('menu', '/.uno:ViewMenu/.uno:ZoomMenu', '.uno:ZoomOptimal'): 'viewport-optimal-text-width',
 ('menu', '/.uno:ViewMenu/.uno:ZoomMenu', '.uno:Zoom'): 'qt-zoom-view-layout-dialog',
 ('menu', '/.uno:FormatMenu', '.uno:AnchorMenu'): 'connected-action-submenu',
 ('menu', '/.uno:FormatMenu', '.uno:ArrangeMenu'): 'connected-action-submenu',
 ('menu', '/.uno:ViewMenu', '.uno:Sidebar'): 'qt-sidebar-visibility-toggle',
 ('menu', '/.uno:ViewMenu', '.uno:FullScreen'): 'qt-window-fullscreen',
 ('menu', '/.uno:ViewMenu', '.uno:ViewSidebarStyles'): 'qt-styles-sidebar-deck',
 ('menu', '/.uno:FormatStylesMenu', '.uno:DesignerDialog'): 'qt-styles-sidebar-deck',
 ('menu', '/.uno:ViewMenu', '.uno:Navigator'): 'qt-navigator-page-bookmarks',
 ('menu', '/.uno:ViewMenu', '.uno:AvailableToolbars'): 'qt-toolbar-visibility-menu',
 ('menu', '/.uno:ViewMenu', '.uno:StatusBarVisible'): 'qt-view-visibility-toggle',
 ('menu', '/.uno:ViewMenu/.uno:RulerMenu', '.uno:Ruler'): 'qt-view-visibility-toggle',
 ('menu', '/.uno:ViewMenu/.uno:ScrollBarMenu', '.uno:HScroll'): 'qt-view-scrollbar-toggle',
 ('menu', '/.uno:ViewMenu/.uno:ScrollBarMenu', '.uno:VScroll'): 'qt-view-scrollbar-toggle',
 ('menu', '/.uno:ViewMenu', '.uno:ViewTrackChanges'): 'connected-targeturl-alias',
 ('menu', '/.uno:ViewMenu/.uno:ZoomMenu', '.uno:ZoomPageWidth'): 'viewport-zoom',
 ('menu', '/.uno:ViewMenu/.uno:ZoomMenu', '.uno:Zoom50Percent'): 'viewport-zoom',
 ('menu', '/.uno:ViewMenu/.uno:ZoomMenu', '.uno:Zoom75Percent'): 'viewport-zoom',
 ('menu', '/.uno:ViewMenu/.uno:ZoomMenu', '.uno:Zoom100Percent'): 'viewport-zoom',
 ('menu', '/.uno:ViewMenu/.uno:ZoomMenu', '.uno:Zoom150Percent'): 'viewport-zoom',
 ('menu', '/.uno:ViewMenu/.uno:ZoomMenu', '.uno:Zoom200Percent'): 'viewport-zoom',
 ('standard', '', '.uno:TrackChangesBar'): 'application-track-changes-toolbar',
 ('format', '', '.uno:DesignerDialog'): 'qt-styles-sidebar-deck',
 ('status', '', '.uno:ModifiedStatus'): 'native-dirty-save-control',
 ('status', '', '.uno:PageStyleName'): 'native-state-display',
 ('status', '', '.uno:LanguageStatus'): 'connected',
 ('status', '', '.uno:ZoomSlider'): 'viewport-zoom',
}

STYLE_APPLY_TARGET = re.compile(
 r'^\.uno:StyleApply\?Style:string=([^&]+)&FamilyName:string=(ParagraphStyles|CharacterStyles)$')

STYLE_APPLY_PARENTS = {
 ('menu', '/.uno:FormatStylesMenu'),
 ('textContext', '/.uno:CharacterMenu'),
 ('textContext', '/.uno:ParagraphMenu'),
}

def implementation_for(region, parent, command, registry_id, popup, separator,
                       style_target=None):
 override = IMPLEMENTATION_OVERRIDES.get((region, parent, command))
 if override:
  return override
 if style_target:
  return 'qt-native-style-application'
 if registry_id:
  return 'connected'
 if command in ('.uno:Open', '.uno:OpenFromWriter'):
  return 'application-open'
 if command == '.uno:AddDirect':
  return 'application-new-writer'
 if command in ('.uno:CloseDoc', '.uno:CloseWin'):
  return 'application-close-document'
 if command == '.uno:Quit':
  return 'application-quit'
 if command == '.uno:RecentFileList':
  return 'application-recent-documents'
 if command == '.uno:CommandPopup':
  return 'application-command-palette'
 if command == '.uno:About':
  return 'application-about-dialog'
 if region == 'startMenu' and command == '.uno:HelpIndex':
  return 'application-help'
 if command == '.uno:ModifiedStatus':
  return 'session-status'
 if command == '.uno:Zoom' and region == 'status':
  return 'viewport-zoom'
 if popup is not None or separator:
  return 'structural-reference'
 return 'not-implemented'
def main():
 p=argparse.ArgumentParser(); p.add_argument('--cache',type=Path,required=True); p.add_argument('--fetch',action='store_true'); args=p.parse_args()
 roots={}; provenance={}
 for name,path in SOURCES.items():
  file=args.cache/path
  if args.fetch and not file.exists():
   file.parent.mkdir(parents=True,exist_ok=True); file.write_bytes(urlopen(BASE+path,timeout=30).read())
  raw=file.read_bytes(); roots[name]=ET.fromstring(raw); provenance[name]={'path':path,'url':BASE+path,'sha256':hashlib.sha256(raw).hexdigest()}
 labels={}; context_labels={}; popup_labels={}; target_urls={}
 for key in ('generic','writer'):
  for node in roots[key].iter('node'):
   cmd=node.get('{'+NS['oor']+'}name','')
   if not cmd.startswith(('.uno:', 'vnd.')) and cmd != 'service:com.sun.star.deployment.ui.PackageManagerDialog': continue
   for prop in node.findall('prop'):
    name=prop.get('{'+NS['oor']+'}name')
    val=prop.find('value')
    if val is None or not val.text: continue
    if name=='Label': labels[cmd]=val.text.replace('~','')
    elif name=='ContextLabel': context_labels[cmd]=val.text.replace('~','')
    elif name=='PopupLabel': popup_labels[cmd]=val.text.replace('~','')
    elif name=='TargetURL': target_urls[cmd]=val.text
 inventory=[]
 def entries(node,region,parent='',source_key=None):
  result=[]
  source_key = source_key or region
  for order,el in enumerate(list(node)):
   kind=el.tag.rsplit('}',1)[-1]; attrs={k.rsplit('}',1)[-1]:v for k,v in el.attrib.items()}
   cmd=attrs.get('id',attrs.get('href','')); sep='separator' in kind
   if kind in ('menupopup',): continue
   label=labels.get(cmd,cmd.removeprefix('.uno:')) if not sep else ''
   if region != 'startMenu' and cmd == 'service:com.sun.star.deployment.ui.PackageManagerDialog':
    label = cmd  # Keep the existing Writer reference dataset unchanged.
   if region == 'imageContext':
    label = context_labels.get(cmd, popup_labels.get(cmd, label))
   item={'uno':cmd,'label':label,'separator':sep,'visible':attrs.get('visible','true')!='false','registryId':CONNECTED.get(cmd,''),'order':order,'attributes':attrs}
   style_target = None
   # Writer's Quick Styles are official aliases to a typed StyleApply target.
   # Keep this occurrence-specific: only the visible Styles menu and the two
   # pinned text-context submenus have a validated interaction contract.
   if (region, parent) in STYLE_APPLY_PARENTS:
    match=STYLE_APPLY_TARGET.fullmatch(target_urls.get(cmd,''))
    if match:
     style_target={'styleName':match.group(1),'styleFamily':match.group(2)}
     item.update(style_target)
   popup=el.find('menu:menupopup',NS)
   if popup is not None:
    item['children']=entries(popup,region,parent+'/'+cmd,source_key)
   inventory_registry_id = INVENTORY_REGISTRY_OVERRIDES.get(cmd, item['registryId'])
   if region == 'imageContext' and cmd in ('.uno:Cut', '.uno:Paste'):
    # Only Copy has a bounded graphic clipboard operation.
    inventory_registry_id = ''
   inventory_label = ANCHOR_INVENTORY_LABELS.get(cmd, label) if source_key == 'anchor' else label
   inventory.append({'region':region,'parent':parent,'order':order,'kind':kind,'uno':cmd,'label':inventory_label,'default_visible':item['visible'],'registry_id':inventory_registry_id,'implementation':implementation_for(region,parent,cmd,inventory_registry_id,popup,sep,style_target),'source':SOURCES[source_key],'attributes':json.dumps(attrs,ensure_ascii=False,sort_keys=True)})
   result.append(item)
  return result
 data={'version':'Classic Reference v0.1','tag':TAG,'sources':provenance}
 for region in ('menu','textContext','imageContext','standard','format','frame','table','changes','status'):
  data[region]=entries(roots[region],region)
  if region == 'frame':
   data['frameDockCommands'] = [
    item['uno'] for item in data[region]
    if item['visible'] and not item['separator']
    and (item['uno'] in ('.uno:AnchorMenu', '.uno:ObjectAlign') or item['registryId'])
   ]
  if region == 'table':
   # The dock takes its order from Writer's XML and exposes the verified
   # structure and dialog actions. Keep all other entries in the source inventory.
   first_optional_group = next(item['order'] for item in data[region]
                               if item['uno'] == '.uno:MergeCells')
   ready_controls = {
    '.uno:SplitCell', '.uno:SplitTable',
    '.uno:CellVertTop', '.uno:CellVertCenter', '.uno:CellVertBottom',
    '.uno:InsertCaptionDialog', '.uno:TableSort', '.uno:TableDialog',
   }
   dock = [item['uno'] for item in data[region]
           if item['visible'] and item['registryId']
           and (item['order'] < first_optional_group or item['uno'] in ready_controls)]
   data['tableDockCommands'] = dock
   for row in inventory:
    if (row['region'] == region and row['order'] >= first_optional_group
        and row['uno'] and row['uno'] not in dock):
     row['implementation'] = 'not-implemented'
 # .uno:AddDirect is populated by NewMenuController from the pinned dynamic
 # New menu rather than by standardbar.xml. Preserve the official order and
 # source identity here without turning private:factory URLs into commands.
 new_menu = None
 for node in roots['newMenu'].iter('node'):
  if node.get('{'+NS['oor']+'}name') == 'New':
   new_menu = node
   break
 assert new_menu is not None
 data['newMenu'] = []
 for order, node in enumerate(new_menu.findall('node')):
  url = ''
  title = ''
  for prop in node.findall('prop'):
   name = prop.get('{'+NS['oor']+'}name')
   value = prop.find('value')
   if value is None or not value.text:
    continue
   if name == 'URL':
    url = value.text
   elif name == 'Title':
    title = value.text.replace('~', '')
  if not url:
   continue
  separator = url == 'private:separator'
  item = {'uno': url, 'label': '' if separator else title,
          'separator': separator, 'visible': True, 'registryId': '',
          'order': order,
          'attributes': {'module': node.get('{'+NS['install']+'}module', '')}}
  if url == 'private:factory/swriter':
   item['newWriterDocument'] = True
  data['newMenu'].append(item)
  inventory.append({'region':'newMenu','parent':'','order':order,
                    'kind':'separator' if separator else 'menuitem',
                    'uno':'' if separator else url,
                    'label':'' if separator else title,
                    'default_visible':True,'registry_id':'',
                    'implementation':'structural-reference' if separator else
                      ('application-new-writer' if url == 'private:factory/swriter'
                       else 'not-implemented'),
                    'source':SOURCES['newMenu'],
                    'attributes':json.dumps(item['attributes'],ensure_ascii=False,sort_keys=True)})
 # AnchorMenu is populated by its official popup resource at runtime rather
 # than nested in menubar.xml. Keep those occurrences in the source ledger
 # without duplicating them in the generated top-level menu model.
 entries(roots['anchor'], 'menu', '/.uno:FormatMenu/.uno:AnchorMenu', 'anchor')
 data['startMenu']=entries(roots['startMenu'], 'startMenu')
 assert len(data['menu'])==11
 assert [root['uno'] for root in data['startMenu']] == [
  '.uno:PickList', '.uno:ToolsMenu', '.uno:HelpMenu']
 assert len(data['textContext'])==45
 assert len(data['newMenu'])==15
 # Sidebar/notebookbar/accelerators remain source references, not fake commands.
 data['sidebarPanels']=[n.get('{'+NS['oor']+'}name') for n in roots['sidebar'].iter('node') if n.find("prop[@oor:name='ImplementationURL']",NS) is not None]
 (ROOT/'qml/ClassicReference.js').write_text('// Derived layout: LibreOffice MPL-2.0 / incorporated Apache-2.0. See docs/ui/classic-reference.md.\n.pragma library\nvar data = '+json.dumps(data,ensure_ascii=False,separators=(',',':'))+';\n')
 with (ROOT/'docs/ui/official-command-inventory.csv').open('w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=list(inventory[0]),lineterminator="\n"); w.writeheader(); w.writerows(inventory)
 (ROOT/'docs/ui/official-reference-sources.json').write_text(json.dumps({'tag':TAG,'sources':provenance},indent=2)+'\n')
 print(json.dumps({'inventoryRows':len(inventory),'topMenus':len(data['menu']),'standardVisible':sum(x['visible'] and not x['separator'] for x in data['standard']),'formatVisible':sum(x['visible'] and not x['separator'] for x in data['format'])}))
if __name__=='__main__': main()
