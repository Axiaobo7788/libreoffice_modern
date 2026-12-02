# Writer Classic Reference v0.1

The layout baseline is the official Writer Standard Toolbar (Classic) configuration at `libreoffice-25.8.3.2`. M0b (`31f14ac3`) validates both the signed TDF `libreoffice-25.8.3.2` release (`8ca8d55c161d602844f5428fa4b58097424e324e`, `--enable-mergedlib` `program/libmergedlo.so`) and the historical local Dev build (`f48bd21eb74b0791477f054da186b072e103d642`, `program/libsofficeapp.so`; see [runtime contract](../runtime-contract.md)); the Standard/Formatting/Table XML and vendored icons match the release resources byte-for-byte, as qualified below. Layout structure is authoritative; visual replication remains an ongoing acceptance goal and Qt semantic rendering is not yet VCL pixel parity.

| Region | Official source | Implementation |
| --- | --- | --- |
| Eleven menus | [menubar.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/menubar/menubar.xml) | Exact hierarchy/order/separators; nested virtual list; `Format > Lists` additionally connects `Promote Outline Level`, `Demote Outline Level`, `Promote Outline Level with Subpoints`, `Demote Outline Level with Subpoints` and `Insert Unnumbered Entry` alongside existing `No List`/`Restart Numbering`/`Add to List`; `Table > Size` additionally connects `Distribute Rows Evenly` (`writer.tableDistributeRows` / `.uno:DistributeRows`) for verified multi-row single-level table selections while `Distribute Columns Evenly` (`TABLE-024`), `Merge Table` (`TABLE-025`), and `TABLE-010/013..016/019` remain disabled/`PARKED`; unavailable/PARKED commands (`Move*`, `Jump*`) remain disabled |
| Application Start Center menu | [StartModule menubar.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/framework/uiconfig/startmodule/menubar/menubar.xml), [CloseDispatcher](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/framework/source/dispatch/closedispatcher.cxx#L510-L537) | File, Tools and Help replace the Writer menubar when the Start Center is visible. File retains the verified open, recent history, New > Text Document and Exit actions. The same application window returns to Writer chrome when a document opens. Other factories remain disabled. |
| Start Center Writer recent cards | [Fallback selection](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/control/recentdocsviewitem.cxx#L85-L106), [Colibre](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/icon-themes/colibre/res/writer128.png), [Colibre Dark](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/icon-themes/colibre_dark/res/writer128.png) | The Writer-only history grid uses the pinned file-type artwork for each card. The title and availability come from the existing history model. Content previews and encrypted-document icons still require their own state and privacy checks. |
| Start Center launchers | [Start Center XML](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/uiconfig/ui/startcenter.ui), [Open File artwork](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/icon-themes/colibre/framework/res/folder_32.png), [Writer Document artwork](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/icon-themes/colibre/res/odt_32_8.png) | Both launchers place the original 32 px Colibre icon next to the existing text label. The repository checks the pinned light and dark files against recorded hashes. |
| Writer text context menu | [text.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/popupmenu/text.xml), `framework/source/uielement/menubarmanager.cxx`, `vcl/source/window/menu.cxx` | All 45 top-level entries and 79 recursive occurrences retain official order and separators; `List` (`.uno:NumberingMenu`) connects `Promote Outline Level` and `Demote Outline Level` alongside existing `No List`/`Restart Numbering`/`Add to List` while `Bullets and Numbering...` and `*ListStyle` remain disabled; the displayed list follows current Registry availability, removes empty separator runs and keeps unsupported rows disabled or hidden instead of dispatching guessed commands |
| Writer selected-image context menu | [graphic.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/popupmenu/graphic.xml) | For a verified existing Writer graphic selection, right click or Shift+F10 exposes bounded Cut and Copy, plus the existing Replace, Caption, Anchor, Wrap, Align Objects (`Left`, `Centered`, `Right`, `Top`, `Middle`, `Bottom`) and Arrange (`Bring to Front`, `Forward One`, `Back One`, `Send to Back`) commands. Cut removes the current writable image after publishing the bounded image/png clipboard data and checking platform ownership. Copy exports image/png up to 2 MiB. The 52 pinned rows retain their source order, and unsupported entries (including DrawShell-only `To Foreground` / `To Background`) remain disabled. In an ordinary writable Writer document, a first unmodified right click resolves the image through a native menu receipt. |
| Standard toolbar | [standardbar.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/standardbar.xml), `vcl/source/window/toolbox.cxx`, `toolbox2.cxx` | 32 default visible command slots, official order and separators; clipped non-separator commands move to a fixed-end, anchor-aligned, content-sized overflow menu |
| New split menu | [Common.xcu](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/officecfg/registry/data/org/openoffice/Office/Common.xcu), `framework/source/uielement/newmenucontroller.cxx` | `Menus/New` provides 12 document/template rows and three separators in official order; only the verified Writer factory is enabled in the current Writer-only product |
| Formatting toolbar | [textobjectbar.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/textobjectbar.xml) | 28 default visible command slots; font family/size and existing paragraph styles have native editable selectors; bounded paragraph-style Update/New use original entries; default bullets/numbering use native toggles; Strikethrough and Superscript/Subscript use native checked state; Clear Direct Formatting uses native availability; Edit/full manager remain unavailable |
| Selected-image Frame toolbar | [frameobjectbar.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/frameobjectbar.xml), `WriterWindowState.xcu` | For an exact live Writer image selection, the Formatting band shows the official Anchor group, six Wrap controls, the `.uno:ObjectAlign` (`Align Objects`) dropdown/overflow popup (`Left`, `Centered`, `Right`, `Top`, `Middle`, `Bottom`), and four Arrange controls (`Bring to Front`, `Forward One`, `Back One`, `Send to Back` — 12 connected Frame commands, 24 light/dark entries in `classic-frame-icon-sources.json`). The cleared selection restores normal Formatting. DrawShell-only `To Foreground` / `To Background`, the remaining Frame groups, separate Image toolbar, and native checked Wrap/vertical-align states remain partial/disabled. |
| Track Changes Functions toolbar | [changes.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/changes.xml), `svx/source/tbxctrls/tbxdrctl.cxx` | Optional fourth row toggled by the original Standard-toolbar entry; exact 16 command identities, three separators and Colibre light/dark icons; already-verified Review actions are connected, while unverified recording/protection/compare/merge/dialog actions remain visibly disabled |
| Contextual bottom Table toolbar | [tableobjectbar.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/tableobjectbar.xml), `WriterWindowState.xcu` | Shown above the status bar for an active ordinary table context (toggled via `View > Toolbars > Table`). Surfaces 17 connected `tableDockCommands` in official order with 34 light/dark Colibre SVG digests in [classic-table-icon-sources.json](classic-table-icon-sources.json): 9 row/column insert, delete and cell/table select controls, `Split Cells...`, `Split Table...`, 3 strictly action-only vertical-alignment buttons (`Top`, `Center`, `Bottom` — zero fabricated checked state), `Caption...`, `Sort...`, and `Table Properties...`. `.uno:OptimizeTable` dropdown container and the remaining 14 visible `tableobjectbar.xml` entries stay visibly disabled/`PARKED` (with `TableCellBackgroundColor` and `SetBorderStyle` remaining inside `Table Properties...`). |
| Canvas | Native LOK tile API | Existing real Writer document view; Design Lab scenario 8 is explicitly a UI fixture |
| Sidebar | [Sidebar.xcu](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/officecfg/registry/data/org/openoffice/Office/UI/Sidebar.xcu), [TabBar.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/sidebar/TabBar.cxx), [SidebarController.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/sidebar/SidebarController.cxx), [tabbarcontents.ui](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/uiconfig/ui/tabbarcontents.ui), `sfx/uiconfig/ui/deck.ui`, `svx/uiconfig/ui/sidebartextpanel.ui`, `svx/uiconfig/ui/sidebarparagraph.ui`, [swcont.hxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/inc/swcont.hxx), [StyleList.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/control/StyleList.cxx), [stylecontextmenu.ui](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/uiconfig/ui/stylecontextmenu.ui) | Official collapsed rail/deck order, one expanded titlebar/close action, and the LOK-compatible Settings menu with dynamic deck list plus Close Sidebar; Dock/Undock and Customization follow the official LOK-hidden branch; Styles uses the official six family identities with only the real paragraph family enabled; Properties exposes a bounded Character/Paragraph workflow from existing typed commands; Navigator has real physical-page/live-bookmark navigation and Comments has its official rail identity; unsupported content stays disabled; optional, collapsed by default; mobile drawer |
| Status | [statusbar.xml](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/statusbar/statusbar.xml), [pszctrl.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/source/stbctrls/pszctrl.cxx), [view2.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/uiview/view2.cxx), [basesh.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/shells/basesh.cxx), [viewlayoutctrl.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/utlui/viewlayoutctrl.cxx), [zoomdialog.ui](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/cui/uiconfig/ui/zoomdialog.ui) | Bottom status position; modified/saving/read-only/unknown, page/word/Page Style/language, Selection Mode, selected non-rotated image Size, ViewLayout and viewport zoom live. Native Page Style uses official order 4 and width 79; Selection Mode uses order 7 and width 32; Size uses order 9, current module field units and the official `sc_size` asset; ViewLayout uses order 10, width 74, Single/Automatic/Book order and Colibre active assets; the official 130 px ZoomSlider slot has minus/slider/plus/percentage. The percentage and View > Zoom entry open the bounded official-shape Zoom & View Layout dialog. Position, Insert/Overwrite, digital signature, remaining official slots and the dialog's Optimal/whole-page/arbitrary-column modes are not implemented |
| Future Tabbed | [notebookbar.ui](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/ui/notebookbar.ui) | Source reference only; no Ribbon implementation |
| Labels and command properties | GenericCommands.xcu, WriterCommands.xcu | Official English labels; connected commands use the existing localized registry |
| Shortcuts | [Accelerators.xcu](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/officecfg/registry/data/org/openoffice/Office/Accelerators.xcu) | Pinned source retained by digest; implemented shortcuts remain the fourteen existing verified registry bindings |

`official-reference-sources.json` records every upstream URL and SHA256. Reproduce with `python3 scripts/ui/extract-classic-reference.py --cache .local/classic-upstream --fetch`. Omit `--fetch` to reuse the local source cache. The generator writes layout data to `qml/ClassicReference.js` and structural occurrences, including hidden commands and separators, to `official-command-inventory.csv`. The inventory contains 79 Writer text context rows, 52 Writer graphic context rows and 15 rows from the dynamic New menu. The active menu uses a virtual list. The two default toolbars expose 60 visible command positions, and the optional Track Changes Functions row adds 16 when opened. The contextual Table toolbar inventory holds 48 rows (32 default-visible command positions, of which 17 are surfaced in `tableDockCommands` with 34 light/dark Colibre entries in `classic-table-icon-sources.json`).

The generator maps an official occurrence when the existing Command Registry owns a verified contract. The inventory includes typed, parameterized and repeated entries across menus, toolbars, status and context resources. `writer.heading1` is available from the palette and sidebar. The official StyleApply toolbar selector dispatches the selected style through its typed path. Open and OpenFromWriter route to the existing Qt file dialog. See [command coverage](command-coverage.csv) for implementation and validation status.

Three parameterized identities, `writer.fontName`, `writer.fontSize` and `writer.paragraphStyle`, now live in the same
Registry. Classic's display adapters bind those verified selectors without rewriting the
official XML-derived entries/registry IDs. The argument-free palette excludes them until
it has a parameter interaction. Current values come only from native callbacks, never from
the native catalogue or point presets. See the current
[typed font contract](../runtime-contract.md#writer-font-dispatch-and-selection-state) and
[coverage](command-coverage.csv); the older preflight below remains historical evidence.

Writer 25.8.3.2's `FontSizeBox` uses `FieldUnit::POINT` and formats both the editor and list entries with
the localized point-unit suffix, while `SvxFontSizeBox_Base` dispatches the numeric
`FontHeight.Height:float`. Source `9c1a980` mirrors that boundary: Classic shows `12 pt` in English and
`12 磅` in Simplified Chinese, but the existing Registry/native state remains the bare value `12`.
Mixed and unavailable state remains empty/`—`; the font catalogue and preset list never manufacture a
current selection value.

The top menu order is File, Edit, View, Insert, Format, Styles, Table, Form, Tools, Window, Help. Narrow screens provide that same hierarchy from a single Menus entry. Source `d746579` replaces the former fixed 1050 logical-pixel cutoff with the actual localized menu-label allocation: current font advance, Classic control padding, minimum target width and row spacing decide whether the labels fit. This retains all eleven labels in the same-machine reference-equivalent 1024 logical-pixel allocation and in the tested 800-pixel English/Chinese cases, while 390 still collapses without clipping. Toolbars keep command order and expose clipped non-separator commands through a fixed-end, anchor-aligned popup sized to its actual rows; they do not show a product horizontal scrollbar or the larger reference-menu title/footer chrome. Skin and density can change without changing the layout data. Normal Classic Writer no longer displays application branding, prototype document tabs or lab navigation above the document; those development controls remain available only in the explicit `--design-lab` shell and are not claimed as official Writer elements.

A same-version private-KWin observation of the Writer Dev build
`f48bd21eb74b0791477f054da186b072e103d642` additionally fixes the desktop root-menu boundary: the
Format root has no title/close row, its entries through Group Shapes fit at 1280×900, and Text opens
as a side cascade. Source `22ea590` removes only the invented title row from desktop menubar roots;
source `c776618` adds the first-level desktop side cascade while preserving the root popup. The
390-pixel collapsed `Menus` panel retains its title controls. Source `3803294` then follows the same-version
`MenuBar::SelectItem` auto-popup contract: an already-open desktop root switches on adjacent-label
hover and root-level Left/Right, closing an old first-level child before replacing the root. This
establishes root switching and the first-level structure. Source `8326fa2` additionally follows the
release-tag `MouseSettings::mnMenuDelay=150` and `MenuFloatingWindow` highlight timer: hover over a
desktop root submenu opens or replaces its side child after 150 ms, while hover over an ordinary
enabled row closes the old child after the same delay. Click/keyboard activation cancels the pending
timer. Source `1d30a4c` applies the same recursive contract to one additional side child: the real
`Insert > Media > Scan` path keeps all three popup levels visible, restores the precise parent anchor
on Left/Escape and closes the whole stack on an outside press. Source `b5ec5b6` applies those same
first- and second-child desktop cascade rules to the official Writer text-context root: hover retains
parent focus, keyboard Right/Left/Escape traverses one level at a time, the parent stays visible, and
the 310 logical-pixel context width keeps labels and shortcuts readable. The 390-pixel narrow surface
still uses the bounded Back/title fallback. A third child and beyond also retain that fallback; this
does not establish arbitrary-depth behavior or cross-toolkit visual parity.

The official View > Zoom submenu now connects 50%, 75%, 100%, 150%, 200% and
Page Width to the real Qt document viewport. The status bar exposes the same
viewport through the official 130 logical-pixel ZoomSlider position with
minus/slider/plus/percentage controls. The percentage button and the original
`.uno:Zoom` View-menu entry open the same bounded official-shape Zoom & View
Layout dialog. It provides real Page Width, 100% and Custom 25–300% zoom plus
the existing typed Automatic, Single Page and fixed two-page Book layout modes.
These operations are local view state: they are available for read-only
documents and do not create document edits or history. Optimal, whole-page and
arbitrary-column behavior remains visibly disabled until its distinct contract
is implemented; this bounded dialog is not full official Zoom parity.

The official View > Status Bar, View > Rulers > Rulers, and View > Scrollbars
horizontal/vertical entries now control the actual Classic shell regions as
application-owned view state. Their checked and Accessible states follow the current
visibility, read-only documents may use them, and hiding a region returns its space to
the document canvas without changing document dirty/history state. The scrollbars bind
to the real viewport content dimensions and scroll offsets; they are not decorative
fixtures. The original command identities, menu order and reference data remain
unchanged, and these actions do not dispatch guessed raw UNO. This bounded slice is
session-local. Cross-restart persistence and the optional vertical ruler remain
unavailable.

The official `.uno:AvailableToolbars` View entry now opens a checked submenu for
the three toolbar resources that the Qt shell actually owns. The names and
identities come from Writer 25.8.3.2 `WriterWindowState.xcu`: Formatting
(`private:resource/toolbar/textobjectbar`), Standard
(`private:resource/toolbar/standardbar`), and Track Changes
(`private:resource/toolbar/changes`). They are ordered by their official UIName,
matching `ToolbarsMenuController`, and toggle the real toolbar bands without
changing document dirty/history state. Arbitrary installed toolbars, Configure,
Restore Visibility, Lock Toolbars, localized upstream metadata loading and
cross-restart persistence remain outside this bounded slice.

The adjacent official `View > View Images and Charts` entry remains disabled.
Writer 25.8.3.2 declares `.uno:ShowGraphics` as an AutoUpdate boolean view
option that is valid for read-only documents, and controlled writable/read-only
runtime probes confirm that its typed boolean action changes and restores the
rendered image tile without document history. The pinned public Kit command-state
list does not expose `ShowGraphics`, however: no initial or changed state is
published, command values are empty, successful visual changes still report a
false command receipt, and Core sends no tile invalidation. The Qt surface does
not infer a checked value from the private-profile default. This entry resumes
only when a maintained 25.8-compatible public state contract exists.

Writer 25.8.3.2 `WriterCommands.xcu` defines the View-menu
`.uno:ViewTrackChanges` identity with `TargetURL=.uno:ShowTrackedChanges`.
The Qt menu therefore preserves the official View label, `Show Tracked
Changes`, while sharing the already verified native-backed checked state and
typed visibility action used by Edit > Track Changes and the Track Changes
toolbar. This is a display-surface alias, not a second command or a raw-UNO
fallback.

The official Help menu keeps `.uno:CommandPopup` / `Search Commands` at its
original order 4. Source `16f8636` connects that visible identity to the
existing Qt command palette, whose results and activation continue through
`CommandSearchModel` and `CommandRegistry`. This is an application-owned
surface adapter, not a claim that the LibreOffice UNO popup was embedded or
that every Help item works. Source `bbd379a` preserves the pinned reference
labels `%PRODUCTNAME Help` and `About %PRODUCTNAME`, matching Writer's runtime
configuration-token model, and expands the token only at the Qt presentation
boundary from `QGuiApplication::applicationDisplayName()`. The visible labels
therefore use `LibreOffice Modern` without changing official source identity.
Source `0ebb8a6` retains `.uno:About` as the official UI identity but opens an
application-owned Qt modal instead of forwarding raw UNO. Its structure follows
the pinned `cui/uiconfig/ui/aboutdialog.ui` and `cui/source/dialogs/about.cxx`:
Close initially owns focus and version/build/UI/locale information is shown from
Qt application metadata plus the manifest-bound Writer runtime. Help Index and
the other unverified Help actions remain explicitly disabled.

The first mandatory status-bar item follows the official order 0, owner-draw,
16 logical-pixel `.uno:ModifiedStatus` occurrence. It uses the pinned Colibre
clean, modified and feedback assets for the active light or dark palette. The
display state comes from the session's authoritative dirty/dirty-unknown state;
activation is permitted only when the existing typed `file.save` action is
enabled, so the icon does not introduce an alternate save implementation. Mouse,
Space and Return restore document focus after activation. Standard density uses a
28 logical-pixel status strip and no longer reserves its leading width for the
internal `Writer · live LOK` diagnostic text. This bounded parity does not claim
the remaining official status controls or exact VCL pixel rendering.

The selected-image Size slice follows the adjacent official order 9 owner-draw control. Writer's
status controller formats the module field unit to two decimals and uses `sc_size`; the Writer shell
publishes `GetObjSize()` for Size. The current product converts only the authoritative positive twip
width/height from the native graphic-selection callback and hides unsupported/rotated contexts.
Writer's official Position value instead uses `GetAnchorObjDiff()`, which is not equivalent to the
callback's document x/y bounds, so Position remains unimplemented rather than guessed.

The same-machine official normal-state capture also shows LanguageStatus and the
zoom end actions as flat status-bar segments rather than persistent rounded dialog
buttons. Source `cc5b043` applies the existing Classic flat-idle contract to those
already-live controls while retaining hover, press, keyboard focus, popup dispatch,
zoom behavior and accessibility. It does not expand the language catalogue or add
status-bar commands.

The Page Style status item follows the official `statusbar.xml` order 4, width 79
`.uno:PageStyleName` occurrence and displays only a bounded value observed from the
current Writer document's native state callback. The application does not derive it
from the style catalogue. It remains observable for read-only documents and does not
change document history or dirty state. Because the official entry is not mandatory,
tablet and phone layouts omit it to preserve the right-hand zoom controls. This is a
read-only status slice; Page Style mutation, the Page Style dialog and the Writer Page
Sidebar deck remain separate unavailable workflows.

The Styles deck consumes the live paragraph- and character-style catalogues. Paragraph row activation uses the existing typed StyleApply path; New and Delete remain paragraph-only bounded workflows with conservative confirmation. Character row activation uses the native `CharacterStyles` catalogue and typed `StyleApply` family argument. The public `StyleApply` state callback remains the representative paragraph style, so Character deliberately shows no guessed current-style highlight. Its six family buttons use the pinned official Colibre identities in the official Paragraph, Character, Frame, Page, List, Table order; Paragraph and Character are enabled, while Frame, Page, List and Table remain disabled until their context/state contracts are authoritative. The original View > Styles entry and the Styles > Styles `.uno:DesignerDialog` entry open that same deck; neither dispatches guessed style parameters. This alias follows pinned `GenericCommands.xcu`, where `DesignerDialog` targets the Styles Sidebar, and `viewfrm.cxx`, where `SID_STYLE_DESIGNER` shows the Sidebar and selects `StyleListPanel`. The same pinned `WriterCommands.xcu` gives fourteen visible Styles-menu Quick Styles typed `StyleApply` TargetURLs: nine `ParagraphStyles` and five `CharacterStyles`. The generated reference also retains typed targets for the five `CharacterStyles` and five `ParagraphStyles` occurrences present in the pinned `text.xml` Character / Paragraph context submenus. Production enables each row only when the live native catalogue contains that exact target and guards deferred dispatch with document epoch and text-context generation. `NumberingStyles` and the context-only `QuotationsParStyle` identity without a typed TargetURL remain disabled rather than inheriting a guessed contract. Paragraph radio state follows the observed native representative value; Character rows remain intentionally unchecked because public LOK exposes no authoritative current/mixed CharacterStyles identity. The separate View > Sidebar entry follows Writer's `SID_SIDEBAR` child-window semantics: it shows or hides the complete rail/deck surface, preserves the current deck and expanded state, and reflects whole-Sidebar visibility with a checked menu state. Deck expansion remains independent, and no guessed UNO is dispatched. Expanded desktop decks share one titlebar and close action derived from the official deck container; closing restores focus to the selected rail button. The Sidebar Settings button follows `TabBar::UpdateMenus()`: it lists the current decks, leaves unavailable decks visible but disabled, and exposes Close Sidebar. The official LOK branch hides Dock/Undock and Customization, so the Qt menu does not invent those actions. Comments uses the pinned official `CommentsDeck` Colibre identity instead of an invented symbol. The Properties deck follows `Sidebar.xcu`: `TextPropertyPanel` is Character at order 120 and `ParaPropertyPanel` is Paragraph at order 200. Its bounded basic slice exposes only existing verified font family/size, emphasis, alignment, bullets and numbering contracts; the full official panel remains incomplete. The pinned runtime UI sources are `sidebartextpanel.ui` SHA256 `f9df465240cc268caa6e2004ff1352eda95177e3a470d86286133aa61664076e` and `sidebarparagraph.ui` SHA256 `5791ef5bfeb4fb57c3e4143b65fd14aa1313e340e0020e417c1c9a93dd9c3a5f`; pinned `Sidebar.xcu` is SHA256 `8789fd8d67f6d1e3cf5a8f1f78dfe02fc050480fc381932644ce386b53d3a0d1`. The Navigator deck follows the official Writer content-category order and connects the original View-menu and rail entries to typed physical-page and live-bookmark navigation. Headings, tables, frames, images and the remaining content categories stay visible but disabled until an authoritative current-document catalogue exists. This bounded page/bookmark slice is not a complete document Navigator; the live heading outline remains PARKED because public pinned LOK exposes neither its catalogue nor stable target navigation. Read-only navigation is allowed and does not change dirty/history. Gallery remains a fixture. Image/table Design Lab scenarios remain isolated fixtures, not a claim of complete contextual Writer editing.

The first autonomous Classic trial replaced the Standard toolbar's 32 letter/symbol placeholders with the original **Colibre small icons** from the same Core build. `classic-icon-sources.json` records the archive digests, installed `links.txt` alias resolution, all 64 light/dark SVG digests and pinned upstream file URLs. The 2026-10-11 batch adds 25 Formatting icons and their 50-file [separate provenance inventory](classic-format-icon-sources.json); three text selectors are excluded. The optional Track Changes Functions row adds sixteen official command identities and its own [light/dark provenance inventory](classic-changes-icon-sources.json); one identity reuses the already-vendored Insert Comment asset. The contextual selected-image Frame toolbar records its 12 connected commands (Anchor, 6 Wrap, Align Objects, and 4 Arrange entries) as 24 light/dark SVG digests in [its provenance inventory](classic-frame-icon-sources.json). The contextual bottom Table toolbar records its 17 connected `tableDockCommands` as 34 light/dark SVG digests in [its provenance inventory](classic-table-icon-sources.json) (extracted from the pinned `8ca8d55c` Colibre archives). The extractor compares every emitted SVG byte-for-byte with the pinned archive and rejects a different Core build before writing output. Reproduce all toolbar regions with `python3 scripts/ui/extract-classic-icons.py /path/to/verified/instdir`. The icons' own upstream `COPYING-ICONS` identifies **CC0**; that notice and the original theme README are retained in `qml/assets/classic/colibre/`.

The Standard-toolbar `.uno:TrackChangesBar` occurrence is a shell visibility controller, matching the official `SvxTbxCtlDraw` resource toggle rather than a document mutation. Its checked and Accessible state follows the optional fourth row, and narrow layouts keep the same action in the Standard overflow. The row retains the exact `changes.xml` order and group separators. Show/Previous/Next/Accept/Reject/Accept All/Reject All/Accept-or-Reject-to-Next and Insert Comment reuse their existing verified Registry contracts; recording, the full Manage dialog, comment-on-change, protection, comparison and merge remain disabled until their own authoritative contracts exist. This is a bounded Classic structure slice, not a claim that the complete Review workflow is implemented.

The running visual reference is Writer LibreOfficeDev 25.8.3.2.0 build `f48bd21eb74b0791477f054da186b072e103d642`, GTK3/X11, English, Classic Standard/Formatting toolbars, Colibre small icons, an isolated profile and the repository-generated eight-page ODT. The release tag itself is `8ca8d55c161d602844f5428fa4b58097424e324e`; the validated local Dev build has a different revision. M0b (`31f14ac3`) validates both the signed TDF release `8ca8d55c` (`libmergedlo.so`) and the historical Dev build `f48bd21e` (`libsofficeapp.so`) under [runtime contract](../runtime-contract.md) while retaining byte-identical XML and icon provenance. Its installed Standard and Formatting XMLs match the release tag byte-for-byte, as do all vendored icons. These checks establish resource identity, not equivalence of every runtime behavior or of a separately verified official distribution binary. Captures use only that owned client window. Icons are 16 logical pixels and rasterized at the actual Qt DPR. Skin and density still use their existing independent settings; dark mode selects the original dark SVG variant. Registry dispatch and original entry order are retained. Disabled icon attenuation uses the Qt component's opacity treatment; exact VCL grayscale rendering, button chrome, density and split-button arrows remain differences. Full visual or functional parity is not established. See [the historical trial](classic-iteration-01.md) and [current parity](classic-parity.md).

The normal-state reference shows plain menubar labels and flat toolbar actions; persistent rounded
plates are absent until an interaction/state requires feedback. Source `7442202` applies that bounded
normal-state rule only to Classic menus/actions, retaining selector boundaries and existing hover,
pressed, checked and focus feedback. Complete six-state cross-toolkit fidelity remains pending.
The same-machine reference also uses compact menu and toolbar rows rather than dialog-height vertical
padding. Source `62ff958` keeps the existing 30 logical-pixel Compact action/selector targets and uses
32 logical-pixel bands for the menubar, Standard toolbar and Formatting toolbar. Standard and Touch
density spacing remain independent. This is a bounded structure/allocation correction, not a claim of
cross-toolkit pixel identity or complete control-state parity.
The reference font-size selector displays `12 pt`. Pinned 25.8.3.2
[`FontSizeBox`](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svtools/source/control/ctrlbox.cxx)
formats its `FieldUnit::POINT` value with the localized unit, while
[`SvxFontSizeBox_Base`](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/source/tbxctrls/tbunocontroller.cxx)
continues to dispatch the numeric height. Source `9c1a980` follows that presentation/command split for
the toolbar and Properties Sidebar; it does not change native selection authority or UNO parameters.
The same tag keeps the style and font-name selectors at distinct traditional requests:
`SvxStyleBox_Base` uses `COMBO_WIDTH_IN_CHARS + 3` (21 characters) and
`SvxFontNameBox_Base` uses `COMBO_WIDTH_IN_CHARS + 5` (23 characters), with both implementations
preserving those widths through AppFont size requests. The same-machine GTK3 capture normalizes to
approximately `193.6 / 213.6 / 88.8` logical px for Style / Font Name / Font Size. Source `5ee42e2`
uses the rounded `194 / 214 / 89` allocations only in the Classic toolbar. Commands clipped after the
wider controls remain in the original order in a 288 logical-pixel, scrollable overflow popup.
The pinned Writer configuration defaults are `ShowRulers=true`, `HorizontalRuler=true` and
`VerticalRuler=false` in `officecfg/registry/schema/org/openoffice/Office/Writer.xcs`; the controlled
reference screenshot likewise has no vertical ruler. A valid LOK vertical-ruler callback therefore
documents implementation capability, not a default Classic-surface requirement.

## Same-machine visual reference preflight — 2026-10-16

**VERIFIED:** the controlled normal-state path can now capture the exact owned LibreOfficeDev
X11 client at 1280×800 and compare it with an exact-size LibreOffice Modern capture. The reference
uses GTK3/X11, `en-US`, Xft 96 DPI, 100% zoom, Colibre small icons, visible ruler, collapsed Sidebar,
a fresh isolated profile and controlled ODT SHA256
`1ab88bab40038a652c0b6e9a849375ab518ca6c28471a487c361b46e6765097d`. Runtime binary SHA256 is
`cd3fc81ebef07118306856878d95c9036c9f0191c2f0290bd526a2d891cd88cf`; installed Standard and
Formatting XML SHA256 values are `6b317c67d5125497e25a99327b2b7405c1047dd83ba2748c5475e5fd887fa4a8`
and `136918dd12be208604613584ab129a40d0b30e28adbe00cf0ea2ea90e332959d`. The owned window is selected
by the isolated profile marker, PID, title and WM_CLASS; ambiguous ownership fails closed. A repeat capture
was byte-identical and another differed in only 22 of 1,024,000 pixels, all within the one-pixel caret
blink column. The comparison tool reproduced identical PNG hashes across runs.

Run `scripts/ui/capture-lo-classic.py` for the owned X11 client and
`scripts/ui/compare-classic-captures.py` for the diagnostic bundle. The ignored evidence root is
`.local/classic-visual-reference-2026-10-16/e15389a-normal-5/`; its `bundle/manifest.json` SHA256 is
`c3881eace087663752bb63b3bd052ec368d05d6f1eafed1a2dac79107de10920`. It contains
`reference.png`, `modern.png`, `overlay.png` and `diff.png` plus sanitized provenance. The automatic
page-top measurement found reference `{x: 90, y: 164, width: 1023}` and Modern
`{x: 230, y: 252, width: 819}` in their **captured pixel buffers**. The original provenance omitted
the desktop output scale and incorrectly labelled that delta as logical pixels. A 2026-10-22 audit
found the active KDE output at scale `1.25`; the raw page-width ratio is independently `1023 / 819 =
1.249`. The old conclusion that Writer zoom or page width differed is therefore invalidated rather
than converted into a product constant. With the explicit scale correction the reference page width
is `818.4` logical pixels and Modern is `819`, a `0.6`-pixel diagnostic difference. The post-shell
Modern top is `146`; the normalized reference top is `131.2`, leaving about `14.8` logical pixels of
vertical structure difference. Reference horizontal center offset is `-30.8` logical pixels while
Modern is centered, which is evidence for the official collapsed Sidebar strip/canvas allocation,
not for changing document zoom. Raw pixel difference remains diagnostic because VCL/GTK and Qt
Quick rasterize differently and the two captures represent different logical viewport sizes.

Source `ec49dac` closes the resulting bounded breakpoint mismatch: the reference's 1280 physical px
at scale 1.25 is 1024 logical px, where Writer still exposes the horizontal ruler and collapsed
Sidebar strip. Classic therefore keeps its desktop surface at `width >= 1024`; the experimental
Modern/MD3 tablet breakpoint remains independent. The exact-source screenshot shows a real document,
ruler ticks and the 60 logical-pixel rail together, and opening Styles consumes the existing 260 px
deck without changing document zoom. This is structural evidence, not a claim of complete Sidebar or
cross-toolkit pixel parity.

Source `a2a9bae` closes the remaining bounded page-top allocation mismatch without changing document
zoom. The previous 1024 logical-pixel capture placed the page top at `150`; Classic inherited the
16-pixel document top margin used by the Modern/MD3 layouts. Classic now uses a zero top margin while
the experimental layouts retain 16. Exact DPR1/DPR2 captures measure page tops at `134` / `135.5`
logical pixels, compared with the scale-normalized reference `131.2`; page widths remain `819` /
`817.5` versus reference `818.4`. The screenshot inspection keeps ruler, collapsed rail, page and
status bar visible without clipping. This is a bounded allocation result, not cross-toolkit pixel
parity or complete ruler/Sidebar fidelity.

Source `344998e` supersedes only the fixed-width part of the historical rail implementation.
Writer 25.8.3.2 `sfx2/source/sidebar/TabBar.cxx` derives the TabBar default width from the vertical
toolbar preferred size, while `sfx2/uiconfig/ui/tabbarcontents.ui` gives the enclosing box a two-pixel
border. The Qt rail now retains its existing density-specific button targets and allocates
`buttonSize + 4`: 38 px Compact, 44 px Standard and 56 px Touch. This is a source-backed structural
rule, not a claim that GTK/VCL and Qt raw pixels are interchangeable. The 260 px expanded deck,
document zoom, command state and deck order remain unchanged.

The comparison tool now fails closed unless sanitized provenance supplies an explicit positive
`captureScale` for both images. Its manifest retains raw captured geometry and separately reports
scale-normalized logical geometry, viewport, and page-center offset. Historical bundle hashes and
the incorrect earlier interpretation remain preserved as negative evidence.

**PARTIAL / NOT RUN:** the official `com.sun.star.ui.test.UITest` service instantiates, but
`getTopFocusWindow()` cannot resolve the Writer window in this build; the executable also rejects
`--enable-uitest`. Stable semantic menu-open and checked/disabled button captures therefore remain
NOT RUN rather than falling back to fragile desktop coordinates. Four initial launches also aborted
inside the NVIDIA OpenCL startup self-test. The supported `SAL_DISABLE_OPENCL=1` environment switch
made the same exact runtime launch reproducibly; that qualification and the crash evidence are
preserved. Human/Reviewer fidelity acceptance is still pending.

## Classic source and platform reference family — 2026-11-18

The structural reference is the fixed `libreoffice-25.8.3.2` source tag. The preferred
Linux/KDE runtime is Writer 25.8.3.2 with its KF6/Qt6 VCL backend and a controlled KDE theme.
The pinned Dev runtime supplied GTK3 and gen only. A signed Arch Linux `libreoffice-fresh 25.8.3-3`
archive now provides a qualified primary reference. It reports `LibreOffice 25.8.3.2 580(Build:2)`
and its owned Writer process loaded KF6, Qt6 Wayland and Breeze. The isolated library search path
uses the archive's signed Boost 1.89 package. Both primary captures use the same owned Breeze Light
scheme, Colibre small icons and the same ODT. The [Arch package archive](https://archive.archlinux.org/packages/l/libreoffice-fresh/)
and local `kf6-archive-preflight/identity.json` preserve package provenance.

The secondary reference uses the manifest-bound
25.8.3.2 build, GTK3/Adwaita on owned Wayland, small Colibre icons, English, the controlled
eight-page ODT at 100% zoom, Standard and Formatting toolbars, and the collapsed Sidebar.
Both families use 1280×900 physical output at scale/DPR 1 and identical 1280×864 logical client crops.

| Region | Classic structure and generic contract | Backend and theme | Modern and remaining evidence |
| --- | --- | --- | --- |
| Menubar and popup | [Writer menu XML](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/menubar/menubar.xml), [VCL popup traversal](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/vcl/source/window/menufloatingwindow.cxx#L950-L1055). Hierarchy, keyboard progression and clipped overflow remain distinct from the rendering of the scroll affordance. | [GTK3 menubar and popup](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/vcl/unx/gtk3/gtksalmenu.cxx) use GTK widgets. The [Qt VCL backend](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/vcl/qt5/QtFrame.cxx#L1174-L1189) reads the native menubar font. | `LmClassicChrome` keeps paths and rows, exposes overflow, suppresses fully clipped rows and uses the startup application font for menubar labels. Exact geometry and live font changes remain PARTIAL. |
| Standard and Formatting | [Standard](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/standardbar.xml), [Formatting](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/textobjectbar.xml) and [VCL ToolBox item measurement](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/vcl/source/window/toolbox.cxx#L1348-L1435). The line fits the largest item and supported native control minimums. | Native control bounds and font metrics contribute to the band height. An isolated Qt Widgets diagnostic observed Fusion/Breeze combo hints of 25/32 px and toolbar hints of 33/44 px. These are toolkit probes. | Both Compact bands measure 36/43 px in the controlled default and 15 pt KDE scenes. Ordinary items allocate the 16 px icon and padding, with separate split-arrow width. Item pitch and other platform geometries remain PARTIAL. |
| Formatting selectors | Controller allocation and editable field/drop-down regions are distinct. | The [shared Qt VCL control implementation](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/vcl/qt5/QtGraphics_Controls.cxx#L846-L888) queries Qt style subcontrols. Exact border, arrow geometry and scale depend on the style. | `LmFontPicker` and `LmFontSelector` use separate field/drop-down regions with system palette roles in the desktop Classic palette path. Both KF6 and Modern fields measure 32/39 px in those two scenes. |
| Rulers and document viewport | Writer consumes its laid-out ruler and page geometry independently of work-area color. Existing real ruler and Sidebar allocation evidence is retained. | [Qt VCL frame roles](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/vcl/qt5/QtFrame.cxx#L1038-L1152) resolve `Window` and workspace `Mid` separately. | `Main.qml` uses the frame role. The first workspace experiment exposed opaque white LOK tile margins. After the tile alpha correction, production Classic uses an opaque `Mid` under the existing palette guards. The Breeze Light sample matches KF6 and the controlled paper interior stays identical. Page geometry remains PARTIAL. |
| Collapsed Sidebar | [TabBar](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/sidebar/TabBar.cxx#L69-L117) derives width from preferred toolbar size plus the resource border. Expansion has its own column. | Exact item size follows the backend and density. | The existing Compact rail allocation is 38 logical px. KDE qualification and deck fidelity remain PARTIAL. |
| Status bar | [VCL status layout](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/vcl/source/window/status.cxx) and the [Writer resource](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/statusbar/statusbar.xml) define position, order and control identities. | Frame face and label rendering follow the active palette and font. | KF6 measures 25 logical px. GTK3 and Modern measure 24 px. The current frame role and typed status entry points are independently evidenced. |

In this matched scene GTK3 reports menu/Standard/Formatting bands of 27/39/39 logical px.
Modern reports 32/32/32. The horizontal rulers expose 26 and 22 logical px respectively.
The page-top edge is at client y=147 and y=134 respectively. Page widths measured by
the same edge diagnostic are 796 and 819. These remain observed deltas from two distinct
presentation paths. The app continues to display the original 100% zoom.
`scripts/ui/compare-classic-captures.py` produced reference, Modern, overlay, diff and
provenance under `.local/classic-vertical-ruler-preflight/golden-pass1-final-comparison/`.
The primary KF6/Breeze Light comparison reports menu/Standard/Formatting heights of 30/36/36
logical px, compared with Modern 32/32/32. The respective ruler heights are 26 and 22 px. The
original automated KF6 measurement selected a ruler edge. The corrected comparison starts below the
128 px KF6 ruler boundary and at the 118 px Modern document viewport. It measures page x/y/width
of 207/144/796 and 204/134/819 respectively, all at 100% zoom. Source and visual panels for the
qualified pair are under `.local/classic-vertical-ruler-preflight/golden-primary-kf6-viewport-comparison/`.
The width and workspace follow-up uses the same official capture and a new exact-source Modern
capture in `.local/classic-vertical-ruler-preflight/golden-primary-current-comparison/`. The next exact
font and scrollbar capture is in `.local/classic-vertical-ruler-preflight/golden-primary-font-scroll-comparison/`.
The original ODT has no explicit master-page size, so its 23 px raw width difference
includes the runtimes' different default paper formats. In the follow-up isolated preflight,
explicit Letter measured 819/819 and explicit A4 796/797 px at 100%. The primary and Modern
document viewports span 1211 and 1228 px, which accounts for the 8–9 px centering delta.
The initial vertical offset was 10 px. Paper-format evidence is under
`.local/classic-vertical-ruler-preflight/pinned-paper-{letter,a4}-comparison/`.

The Pass 1 machine checkpoint fixes the reference paper to Letter and measures 819 logical px
for all three stacks. At DPR 1, KF6/Breeze Light, GTK3/Adwaita and Modern expose page tops
at y=144, 145 and 146 respectively. Their separate artifacts come from the same byte-identical ODT
and client geometry. With the controlled 15 pt setup, KF6 and Modern expose 170 and 165 px.
The ruler follows the glyph and inset contract and shares the guarded workspace color. Compact
native KF6 toolbar bands measure 36 px at default and 43 px at 15 pt. Modern derives the same
bounds in this scene from Qt text and control padding. The selectors measure 32/39 px.
Capture and reference links are in the existing [parity evidence](classic-parity.md#classic-shell-pass-1-machine-checkpoint).
See [bounded product evidence](classic-parity.md#classic-source-and-platform-aware-convergence-pass-1).

### Classic desktop style pack qualification — 2026-11-20

The shared [Writer structure](#classic-source-and-platform-reference-family--2026-11-18) comes
from the fixed Writer/VCL resources. The Compact size, typography and palette observations belong
to the corresponding backend and pack. Breeze retains the guarded QPalette mapping and qualified
default/large-font field and band pairs. The production recapture seeds only the owned KDE profile
with the same read-only Breeze Light scheme and preserves the existing 32/36 logical-pixel pair.
The Adwaita selectors and toolbar bands match the observed 34/39 pair. Adwaita Light frame and
workspace share `#f6f5f4`. Field, hover and checked samples use the installed GTK3
`Adwaita/gtk-contained.css` reference, alongside the recorded runtime. Higher contrast highlight
and focus colors retain visible selected text. Exact Dark/High Contrast backend parity is open.

Both new comparisons use byte-identical Letter input, 100% Writer zoom, physical 1280×900 and
the same logical client of 1280×864 at DPR 1. Modern Breeze keeps the preceding y=146 bound
while its signed KF6 reference measures y=144. Modern Adwaita measures y=152 and its GTK3
reference y=145. Page widths are all 819 logical px. The Adwaita field and band sizing is an
independent match. The remaining vertical delta includes the larger shared Classic menubar target
and separate ruler/viewport allocation. X-centering deltas from rail and scrollbar widths remain
visible. See the [Style Pack parity checkpoint](classic-parity.md#classic-style-pack-foundation2026-11-20).

## Formatting command preflight — 2026-10-11

This is a **PARTIAL contract investigation**, not a second command registry. The existing
[coverage CSV](command-coverage.csv) continues to classify font/size/general style selectors
as unimplemented. All source references below are pinned to `libreoffice-25.8.3.2`, not
inferred from command names.

| Candidate | Verified upstream facts | Actual native observation and remaining gate |
| --- | --- | --- |
| CharFontName | [svx.sdi](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/sdi/svx.sdi#L1214) declares SvxFontItem / SID_ATTR_CHAR_FONT, non-toggle, AutoUpdate, ReadOnlyDoc false; [textitem.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/editeng/source/items/textitem.cxx) handles the font family name member as a string | No STATE_CHANGED value observed in this owned open/paint/selection sequence; typed LOK JSON property/value and state subscription path still need confirmation |
| FontHeight | [svx.sdi](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/sdi/svx.sdi#L3095) declares SvxFontHeightItem / SID_ATTR_CHAR_FONTHEIGHT, non-toggle, AutoUpdate, ReadOnlyDoc false; [PutValue](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/editeng/source/items/textitem.cxx#L908) supports numeric points converted to twips | No STATE_CHANGED value observed here; item conversion alone does not establish the LOK JSON type/property name or a safe product range |
| Grow / Shrink | [svx.sdi](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/sdi/svx.sdi#L11672-L11705) declares argument-free SfxVoidItem commands; [Writer execution and state](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/shells/txtattr.cxx#L257-L310) applies a 2 pt step with 2–999.9 pt bounds and checks every mixed segment | Connected to `writer.increaseFontSize` / `writer.decreaseFontSize` in the original Format > Text positions. The official Formatting toolbar slots remain hidden by default. Pinned LOK has no Grow/Shrink state callback, so the bounded v1 accepts only an observed uniform FontHeight and leaves mixed selections disabled. |
| StyleApply | [sfx.sdi](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/sdi/sfx.sdi#L4444) declares Template string, Family UInt16, FamilyName string, Style string; non-toggle, ReadOnlyDoc false | STATE_CHANGED observed `Default Paragraph Style`; the existing verified Heading-1 mapping is narrower than a general style selector |

The existing live Writer test only records callbacks, without dispatching these three
candidate commands. Source `b62b428e0a6d9e52faedddfcdffc522fefd412b5` and values are in
ignored `after/formatting-command-observations.json` under the batch evidence root indexed
by [STATE](../agent/STATE.md). NOT OBSERVED is a limit of this sequence, not proof that
Core lacks the feature. Pinned upstream files/URLs/hashes and the failed nonexistent
toolbox3 fetch are also retained locally.

The final read-only investigation confirms the source-defined callback contract:
[FontName/FontHeight payload serializers](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/control/unoctitm.cxx#L952)
emit command=value, and both commands have status initialization enabled in that file.
[Rendering initialization](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/desktop/source/lib/init.cxx#L4611)
calls doc_iniUnoCommands; the current worker registers callbacks before calling it.
These two complete source files are byte-identical at the release tag and Dev f48 revision;
this narrows the source discrepancy, without proving binary/build equivalence. The matched
public OptionalFeatures enum has no extended-state switch to enable blindly.
[getCommandValues](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/desktop/source/lib/init.cxx#L6745)
returns the font catalogue for CharFontName and style catalogue for StyleApply, not current
selection values. A fresh targeted ownedWriterEvidence run (3 passed including init/cleanup)
still observed only StyleApply; the cause of missing font/size callbacks remains unresolved.
Requested helper callback tracing produced no raw callback lines in the saved test log,
so it is not counted as successful wire-level tracing. Hash comparisons and this negative
instrumentation evidence are in `format-state-preflight.json` / `font-state-trace/` locally.
Next investigation should distinguish initialization/cursor/selection behavior in uniform
and mixed-format owned documents, with a verified native callback observation path.

Before connecting a selector, confirm the exact typed LOK argument adapter, enabled/value
callback coverage, mixed-selection behavior, real document effect, Undo/Redo, dirty/save
guards, readonly rejection and failure handling with owned documents. No unknown callback
may silently clear unsaved edits. None of these three selectors gained a working backend
in this batch.

Derived layout metadata incorporates LibreOffice source licensed under MPL-2.0 and notices of incorporated Apache-2.0 work. Original notices: [MPL](https://www.mozilla.org/MPL/2.0/), [Apache license](https://www.apache.org/licenses/LICENSE-2.0), [LibreOffice NOTICE](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/NOTICE). Upstream XML remains an ignored source cache; metadata preserves provenance. Full product legal packaging remains a release condition.

v3 observation update: forcing Qt helper logs to stderr made callback tracing observable.
On the owned keyboard/formatting sequence, actual native values included CharFontName
`Liberation Serif`/`Liberation Sans`, FontHeight `12`/`18`, and StyleApply
`Default Paragraph Style`/`Body Text`/`Heading 1`. This is evidence of existing state
callbacks after editing/style changes, not acceptance of initial or mixed selection, typed
font arguments, or enabled selectors. The previous missing-log evidence is preserved;
see `.local/autonomy-v3-2026-10-11/formatting-state-observation.json` on the verification host.
The runtime also registers the official UITest service; the pinned
[XUITest](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/offapi/com/sun/star/ui/test/XUITest.idl)
and [XUIObject](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/offapi/com/sun/star/ui/test/XUIObject.idl)
provide an application-specific control alternative to investigate. Actual service calls,
image capture and the six official button states remain NOT RUN; registration is not GUI acceptance.

## Official paragraph direction controls — bounded v1（2026-10-30）

Writer 25.8.3.2 的 `sw/uiconfig/swriter/toolbar/textobjectbar.xml` 将
`.uno:ParaLeftToRight` 与 `.uno:ParaRightToLeft` 作为默认可见 Formatting toolbar
条目；固定 `svx.sdi` 将两者定义为无参数 boolean toggle，Writer text shell 将动作应用于
当前段落。公开 LOK 的 `ParaDirectionPayload` 进一步固定为包含 `commandName`、boolean
`disabled` 与字符串 `state` 的 JSON，而不是普通 `name=value` 或 QML 自行推断的 checked 状态。
官方英文标签为 `Left-To-Right` / `Right-To-Left`，快捷键为 `Ctrl+Shift+A` /
`Ctrl+Shift+D`；简体中文标签 `从左向右` / `从右向左` 来自同一
`libreoffice-25.8.3.2` translations tag。

产品 source `7566879b9626af326cf0fbebb8bf860f484d65b2` 在原两个 official slots 接入
Registry 与精确 JSON state parsing，并用现有 Colibre identity 呈现。当前有界范围是
**collapsed current paragraph**：LTR/RTL、对齐副作用、Undo/Redo、dirty、save/reopen、
readonly、helper restart 与 ODF `writing-mode` 均有真实证据。非空文本 selection 下，固定
public LOK 没有发布 authoritative mixed-selection direction transition，因此两项都 fail closed
为 disabled + indeterminate；不得从 selection endpoints、最后点击状态或可见几何猜测方向。

## Format > Text remaining character toggles preflight — 2026-11-30

The official `Format > Text` submenu (`menubar.xml /.uno:FormatMenu/.uno:FormatTextMenu`) keeps `.uno:UnderlineSingle` (`Single Underline`, order 2), `.uno:UnderlineDouble` (`Double Underline`, order 3), `.uno:Overline` (`Overline`, order 5), and `.uno:SmallCaps` (`Small capitals`, order 24) visibly disabled (`textobjectbar.xml` orders 18/29 remain `visible: false` by default). Pinned `libreoffice-25.8.3.2` source (`desktop/source/lib/init.cxx:3909-3969`, `sfx2/source/control/unoctitm.cxx:1177-1482`, `svx/sdi/svx.sdi:8967-9002`) and a standalone `lok_init_2` runtime probe against `.local/staged-runtime2/libreoffice` (`25.8.3.2.0`, `BuildId: f48bd21eb74b0791477f054da186b072e103d642`, `SAL_LOK_OPTIONS=compact_fonts`) confirm that all four commands execute Core mutations cleanly (ON/OFF toggling, caret-in-word, mixed-selection convergence, Undo/Redo, `LoadReadonly=true` rejection, zero dialogs/errors, and exact ODF `<style:text-properties>`, including bare argument-free `.uno:Overline` toggling cleanly via `svx.sdi:8992` `Toggle = TRUE` without opening `CharacterPropertiesDialog`; parameterized `Overline.LineStyle` mutates while returning `success=false`), **but** all four are absent from `GetKitUnoCommandList()` and `getCommandValues`. Consequently `doc_iniUnoCommands()` never binds dispatch state for them, `LOK_CALLBACK_STATE_CHANGED` / `SfxLokHelper::sendUnoStatus` remains `<UNOBSERVED>`, and `.uno:Underline=true/false` aliases both `UnderlineSingle` and `UnderlineDouble` without distinguishing them. Consistent with `CommandRegistry.cpp:1418` and `PARA-010` (`SpacePara115`), all four remain `PARKED` as checkable toggles until `GetKitUnoCommandList()` / `sendUnoStatus` publishes distinct native active state or explicit Human/product authorization accepts non-checkable (`checkable = false`) action-only entries.

## Contextual bottom Table toolbar surfacing & Table > Size / Merge preflight — 2026-12-01

- **Contextual bottom Table toolbar (`5d87b051`):** `sw/uiconfig/swriter/toolbar/tableobjectbar.xml` now surfaces `17` connected `tableDockCommands` (`34` light/dark Colibre SVG digests in [classic-table-icon-sources.json](classic-table-icon-sources.json), including 10 newly extracted pinned `8ca8d55c` SVGs). Added strictly action-only `writer.tableCellVertTop`, `writer.tableCellVertCenter`, and `writer.tableCellVertBottom` (`TABLE-012`, `checkable=false`, `stateObserved=false`, zero fabricated checked state, reusing `DocumentSession::setTableCellVerticalAlignment`) plus bottom-dock entries for `writer.insertTableCaption` (`TABLE-020`) and `writer.tableSort` (`SORT-002`) with `Main.qml` modal-guard parity. Hardened `isWellFormedUnoCommand()` (188-line byte-identical Worker/Session block with RFC 8259 §6 non-string `'.'` digit-neighbor checks closing Boost `json_parser` `SIGABRT` differentials) and blocked raw `.uno:InsertCaptionDialog`, `.uno:SortDialog`/`.uno:TableSort`, and `isTableCellVerticalAlignmentCommand()` in both `DocumentSession` and `LibreOfficeWorker`.
- **Table > Size > Distribute Rows Evenly & Step-a preflight (`730f3fd0`, watchdog calibration `464d640a`):** Connects `writer.tableDistributeRows` (`.uno:DistributeRows`, `TABLE-023`) at `menubar.xml /.uno:TableMenu/.uno:TableAutoFitMenu` order 3 and Command Palette via dedicated `TableDistributeRows{Actions,WorkerState,SessionState}` domain owners, multi-row selection tracking with `S11` single-left-press pointer guard, and Challenge-1 `UndoCount +1 && RedoCount == 0` confirmation (never trusting `FastCall` `success=true` or pre-dispatch `wasModified` alone). Backed by the 20-case unipoll LOK preflight on manifest-bound TDF 25.8.3.2 (`8ca8d55c`, `.local/classic-table-toolbar-preflight/preflight-evidence.json`, SHA256 `e1f990d5ad259351459592f8a95354b13dfc14d6d8aa39a0a864c05e11f4fa8c`), `.uno:DistributeColumns` (`TABLE-024`: `DC-P2` spurious single-column `SwUndoAttrTable` + `1.01`-twip Undo column-width drift across `DC-P2`/`DC-P3a`/`DC-P3b` + `DC-P3c` `rel-column-width` Undo rewrite) and `.uno:MergeTable` (`TABLE-025`: `MT-P4` synchronous VCL `SwMergeTableDlg` modal hang for 248 nested `pollCb` ticks until 5s watchdog `rc=124` with `jsDialogCallbacks=0`; `MT-P1`/`MT-P2` `success=false` + Undo spurious `Table2` header-row corruption; zero `CanMergeTable` state) remain visibly disabled and **`PARKED`**, with raw dispatch blocked in both `DocumentSession` and `LibreOfficeWorker`. The official `tableobjectbar.xml` `.uno:OptimizeTable` dropdown container likewise remains unconnected/disabled.
