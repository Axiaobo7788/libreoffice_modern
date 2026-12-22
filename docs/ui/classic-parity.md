# Classic parity ledger

Status: **structural prototype, ACCEPT WITH CONDITIONS**. No complete Writer feature parity claim.

| Area | Structural parity | Functional boundary |
| --- | --- | --- |
| Menus | Eleven top menus; exact XML hierarchy/order/separators; localized content-driven collapse keeps all labels while they fit; desktop menubar roots use untitled menu chrome and two side-child levels; an open root switches through adjacent menubar hover or root-level Left/Right; both side-child levels use the official 150 ms hover delay, while a third child and beyond retain a bounded Back/title fallback | Verified shared Registry mappings and Qt Open; bounded default Table of Contents insertion and Character Font + Font Effects + Position + Asian Layout dialog; Format > Text connects Bold/Italic/Underline/Strikethrough/Superscript/Subscript/Shadow/Outline Font Effect/Increase/Decrease and six Latin Change Case entries (while Single Underline, Double Underline, Overline, and Small capitals are `PARKED` as checkable toggles after Step a LOK preflight); Format > Lists connects No List/Restart Numbering/Add to List plus Promote/Demote Outline Level (with and without Subpoints) and Insert Unnumbered Entry (`writer.list*`) while Move*/Jump* remain disabled; Format > Arrange connects Bring to Front/Forward One/Back One/Send to Back (`writer.imageArrange*`) for selected Writer images while To Foreground/To Background remain disabled; Edit > Track Changes connects Previous/Next/Accept/Reject/bulk/to-next/Show and bounded Reject but Track (Insert/Delete only); Table > Size connects `Distribute Rows Evenly` (`writer.tableDistributeRows` / `.uno:DistributeRows`) for verified multi-row single-level table selections while `Distribute Columns Evenly` (`TABLE-024`), `Merge Table` (`TABLE-025`), and `TABLE-010/013..016/019` remain disabled/`PARKED`; Tools > AutoCorrect connects While Typing (`writer.onlineAutoFormat`, `.uno:OnlineAutoFormat`) while Apply / Apply and Edit Changes / AutoCorrect Options remain visible disabled; official View > Styles and Styles > Styles open the real Styles deck; the Styles menu applies nine official paragraph and five character Quick Styles, while the text context Character / Paragraph submenus apply another five + five official occurrences through exact native catalogue identities; NumberingStyles and untyped `QuotationsParStyle` remain disabled; View > Sidebar toggles the current desktop deck; View > Full Screen uses the real Qt window mode and official Ctrl+Shift+J accelerator; Help > Search Commands opens the real command palette, Help Index opens the fixed 25.8 Writer help for the active UI locale, and About opens the application-owned version/runtime dialog; remaining reference entries disabled; arbitrary-depth recursive side-cascade behavior and the complete Character dialog remain PARTIAL |
| Standard toolbar | Official default visibility/order and all 32 original Colibre small icons, light/dark; display separators normalized to 10 real group boundaries; normal actions have no persistent plate; Compact band/field metrics come from the active [Classic style pack](theme-architecture.md#classic-desktop-presentation); New/Open/Save/Paste, Undo/Redo and Insert Table use bounded verified split arrows; New preserves the exact dynamic 12-row/3-separator structure and Insert Table opens the official 10×15 quick grid | Save/Undo/Redo/Cut/Copy/Paste plus Qt Open and bounded New Writer; bounded Save As/PDF/embedded PNG/Table/Special Character insertion verified; New routes only Text Document through the typed Writer workflow while other official module/template rows remain visible disabled; Open uses real recent-document state, Save exposes the exact six-row official popup, Undo/Redo expose current native action labels and dispatch a typed step count, Paste offers direct unformatted text and an HTML/plain chooser, and the Insert Table grid sends the existing typed row/column API; print remains unimplemented; the full available-format Paste popup, complete VCL state calibration and disabled grayscale still differ |
| Formatting toolbar | Official default visibility/order, 25 original Colibre small icons in light/dark, three text selectors and the official 120-color standard palette; display separators normalized to 11 real group boundaries; normal actions are flat while selectors retain control boundaries; Compact band/field metrics come from the active [Classic style pack](theme-architecture.md#classic-desktop-presentation); scale-normalized Style/Font/Size allocations are 194/214/89 logical px; font-size editor and popup show the localized point unit | Bold/Italic/Underline/Strikethrough/Superscript/Subscript/alignment; native font family/size/color and existing paragraph-style selectors; the visible `pt`/`磅` suffix is stripped before the unchanged typed numeric dispatch; default bullets/numbering and Clear Direct Formatting; Shadow and Outline Font Effect (`visible: false`, orders 23/24) remain hidden in the default Classic toolbar while connected via Format > Text; active selected Writer images switch the band to the bounded `Frame` toolbar (`frameobjectbar.xml`: Anchor, 6 Wrap, `.uno:ObjectAlign` Align Objects popup, and 4 Arrange controls with 24 light/dark Colibre entries in `classic-frame-icon-sources.json`); overflow remains scrollable without dropping tail commands; other slots fixtures |
| Track Changes Functions toolbar | Official optional fourth row from `changes.xml`; exact 16 commands, three groups and Colibre light/dark identity; Standard-toolbar toggle and phone overflow retain checked/focus/Accessible state | Existing Show/Previous/Next/Accept/Reject/bulk/to-next/comment Registry actions are real; recording, full Manage dialog, comment-on-change, protection, compare and merge stay visible disabled; complete Review remains PARTIAL |
| Contextual bottom Table toolbar | Official `tableobjectbar.xml` bottom dock (from 800 logical px, toggled via `View > Toolbars > Table`); 17 connected `tableDockCommands` in official order with 34 pinned light/dark Colibre SVGs (`classic-table-icon-sources.json`) | Row/column insert, delete, cell/table select, `Split Cells...`, `Split Table...`, strictly action-only `Align Top`/`Center Vertically`/`Align Bottom` (`TABLE-012`, zero fabricated checked state), `Caption...` (`TABLE-020`), `Sort...` (`SORT-002`), and `Table Properties...` live; `.uno:OptimizeTable` dropdown container and remaining 14 visible controls (`MergeCells`, `NumberFormat*`, `Protect`/`UnsetCellsReadOnly`, `InsertFormula`, `AutoSum`, `AutoFormat`, `LineStyle`/`FrameLineColor`) stay disabled/`PARKED` (`TableCellBackgroundColor`/`SetBorderStyle` live inside `Table Properties...`); full Table Properties/toolbar remains PARTIAL |
| Canvas | Below both toolbars | Real native Writer tiles in application/live evidence; fixture text in Design Lab explicitly labeled |
| Rulers | Horizontal Classic structure consumes public native ruler geometry, authoritative canvas geometry and current native tab records. The optional left vertical rail uses public native active-page geometry and the same viewport scale | Read-only horizontal and vertical v1 are runtime/visual verified. View > Rulers controls both rails, and the original Vertical Ruler item is off by default. The left tab selector and interactive tabs/indents/margins remain pending. Vertical fit across all toolkits, editing, placement options and cross-restart persistence remain partial |
| Sidebar | Official 25.8.3.2 collapsed desktop rail/deck order, Colibre light/dark identities, one expanded titlebar/close action, the official Character-before-Paragraph Properties grouping, and the LOK-compatible settings menu structure | Properties exposes existing real font, emphasis, alignment and list controls; Styles exposes the real paragraph-family catalogue while the other five official family identities remain disabled; Navigator exposes live physical-page, Bookmark and Comment navigation while Headings and the remaining 13 categories remain disabled; Comments and Manage Changes retain their bounded live workflows; Sidebar Settings can select available decks or close the complete Sidebar, while unavailable decks stay disabled and the official LOK-hidden Dock/Undock/Customization items are not fabricated |
| Status | Official bottom order, first mandatory 16 px Modified Status owner-draw slot, native Page Style order/width, official 32 px Selection Mode, selected-object Size and 74 px ViewLayout slots, and 130 logical-pixel ZoomSlider position; LanguageStatus and zoom end actions are flat while idle; Standard density is a 28 logical-pixel strip | The modified icon follows clean/dirty/unknown-feedback state and invokes the existing guarded `file.save` path by mouse or keyboard; page/word/Page Style/language, four native Selection Modes, selected non-rotated image size, Single/Automatic/Book page view and viewport zoom are live. View > Status Bar hides/restores the region and reclaims canvas height. Optional controls are omitted on compact/narrow layouts so zoom remains usable. Position, Insert/Overwrite, digital signature and remaining slots are incomplete |
| Context | Official Writer `text.xml` hierarchy/order/separators drive the production text popup and `graphic.xml` drives the selected-image popup; live Registry availability hides unsupported context-only rows and normalizes separator runs; desktop/phone bounds and nested headers follow the same shared Classic menu | Paste/Paste Special, Clone Formatting, Clear Direct Formatting, Character/Paragraph/List submenus (`List` connects No List/Restart Numbering/Add to List plus Promote/Demote Outline Level while Bullets and Numbering... and `*ListStyle` remain disabled), Insert Comment and Page Style identity are present in the ordinary text context; selection adds real Cut/Copy, current TOC adds real Edit/Remove, active Insert/Delete tracked changes add Reject but Track, and selected Writer images expose bounded Cut/Copy/Replace/Caption/Anchor/Wrap/Align Objects (`Left`, `Centered`, `Right`, `Top`, `Middle`, `Bottom`)/Arrange (`Bring to Front`, `Forward One`, `Back One`, `Send to Back`) with DrawShell-only `To Foreground`/`To Background` disabled. Unsupported field/hyperlink/Format-redline/footnote/section variants remain hidden or disabled until their native context is authoritative; complete contextual toolbars remain PARTIAL |
| Responsiveness | Localized content-driven menu collapse, fixed-end content-sized toolbar overflow menus, optional drawer | 1024/800 keep full menus when labels fit and 390 collapses; adaptation preserves hierarchy, while cross-toolkit pixel identity and every narrow-window behavior are not yet identical |

`command-coverage.csv` remains the authority for real functionality. `official-command-inventory.csv` is a source/layout occurrence ledger with implementation status, attributes and source file, not a competing command registry. Human review is required before the candidate becomes the accepted visual baseline. Complete English/Chinese translation, native platform skin, Writer dialogs and Legacy Compatibility remain future work.

The first autonomous iteration uses a captured, running same-version official Writer and the published Qt baseline, rather than recollection of Writer's appearance. It fixes only Standard-toolbar icon identity. The evidence, unsuccessful attempts, regression results and proposed next step are recorded in [classic-iteration-01.md](classic-iteration-01.md). Extra prototype chrome, Formatting placeholders, ruler/status gaps and unimplemented features remain visible in that comparison. Architecture status remains **ACCEPT WITH CONDITIONS**.

Current session/branch/permission state is indexed in [STATE](../agent/STATE.md). The icon report is a historical one-iteration snapshot: its no-push/stop statements describe that run, not a permanent project rule. Qt main integration and limited Chrome image communication are verified; the fixed Human-designated Reviewer is available and has reviewed controlled evidence; each review remains tied to its own source. See STATE for exact evidence and boundaries.

### Classic Style Pack Foundation（2026-11-20）

Exact source `fa7e26e` qualifies the shared Classic
presentation contract for the matched Linux scenes. The active selector, toolbar and chrome states
resolve through one pack object. The official commands, grouping, Sidebar and status structure,
action availability and focus/accessibility identities remain shared.

| Pack | Compact field / band | Production comparison |
| --- | --- | --- |
| Breeze | 32 / 36 logical px | Qualified owned Breeze Light scene, matched signed Writer KF6 capture. The 819 px Letter edge remains at client y=146, official y=144. |
| Adwaita | 34 / 39 logical px | Qualified Light scene against pinned GTK3. The matched workspace role and Letter width remain 819 px, with page top y=152, official y=145. |
| Qt Generic | 30 / 32 logical px | Functional fallback verified on an unknown desktop identity. In a separate run with no injected platform theme, the document rendered and the observer could not read an AT-SPI frame. |

Production mouse and keyboard exercised the real File menu, 16 pt selector and native Undo/Redo
states with the same controlled Letter file and unchanged input bytes. The two-DPR Style Safety
suite verifies localized Accessible names, actual style selector switching, hover, pressed and
focus, dirty/epoch/helper/history/command state and identical original file bytes. Related Design Lab
tests cover both experimental skins, dimensions, themes, menu/cascade, Sidebar/status, locale and
the existing open/close routes. The strong gate is 36/37 authorized CTest,
with the known post-Ready Save As picker failure. Shared Core Smoke passes 11/11.
Exact artifacts, early binding/state and test-fixture failures, raw teardown diagnostics and matched
reference captures are indexed in `.local/classic-style-pack-foundation/verification.json`.
The final capture reports contain no QQmlEngine warnings. The raw log retains the existing
separator-context, DelegateModel and engine-teardown diagnostics for comparison with the prior
full run.

Sidebar and page centering, menu/ruler sizes and fine state drawing still differ by reference backend.
Windows/macOS need their own verified runtime. Style selection is session-scoped in the existing
development Appearance UI. Native Fcitx is NOT RUN. Final Human visual acceptance remains
REVIEW_DEFERRED. Classic and Writer are PARTIAL.

### Character Font + Font Effects + Position + Asian Layout dialog bounded v1（2026-11-02）

Application and exact test source `3d6f7dd` extends the existing Writer 25.8.3.2 Format >
Character… and ordinary text-context Character > Character… occurrences connected by `7a75601` to
`writer.characterDialog`. The official six-page order is Font, Font Effects, Position, Asian
Layout, Highlighting and Borders. Font retains exact native family/style/size catalogue and
current-value handling; Font Effects adds exact native Case, Relief, Overline, Strikethrough and
Underline catalogues plus Outline, Shadow, Hidden and Individual words toggles. Source `53219da`
adds the native Position page: Normal/Superscript/Subscript, 0/90/270 degree rotation, Pair kerning
and Exclude from hyphenation are real editable controls. Scale width, Fit to line and Character
spacing expose their native labels/values but remain disabled because their action contract did not
survive the pinned preflight. Source `3d6f7dd` then adds the native Asian Layout page: Double-lined
and the five safe official start/end enclosing-character entries are real editable controls, with
disabled state represented by bracket index `-1`. Official `Other Characters…`, Highlighting and
Borders remain visible disabled.
Acceptance sends native control events as one dialog transaction and then reopens the native dialog
for exact readback; Qt does not invent generic `.uno:FontDialog` parameters or catalogue-derived
selection state.

The complete Writer Formatting suite passes **159/159** with initial state, stale ticket/context,
combined Font + Effects + Position + Asian Layout application, one Undo/Redo boundary, dirty, save/reopen,
readonly, save fence, helper termination, identity lock and fresh-copy recovery. Independent ODF
checks confirm `Liberation Mono / Bold / 14pt`, outline, solid single line-through, superscript,
90-degree rotation, line-height scaling, pair kerning, no-hyphenation, `style:text-combine="lines"`
and `(` / `)` enclosing characters. Earlier Position failures plus the corrected Asian strict-parser
and stale-binary failures remain preserved under ignored `.local/` evidence.

At exact source, Writer domain is **15/15**, production Character UI is **3/3** at DPR1 and DPR2
with seven captures per scale and zero QML warnings, and Shared Core Smoke is **11/11**. Evidence is
indexed by `.local/character-asian-layout-exact-3d6f7dd/verification.json`. This Feature gate does not
claim an exact-head full registered CTest PASS. Native Fcitx is **NOT RUN / HUMAN-GATED**; all GUI
evidence uses test-owned bus/XDG/HOME/profile and no run starts or observes Fcitx.

This is not the complete Writer dialog. Custom raise/lower and relative-size controls, Scale width,
Fit to line, Character spacing, `Other Characters…`, Highlighting and Borders remain **PARTIAL / NOT
IMPLEMENTED**. Highlighting mutation is unreliable in the pinned runtime; Borders exposes semantic
state only through drawing-area images. Both remain PARKED until a stable native contract exists.

### Active document identity and Classic Full Screen shell（2026-10-30）

Application source `3fee476` connects the existing official View order 31 entry to Qt's real
window full-screen mode rather than dispatching an unverified document command. The menu shows the
Writer 25.8.3.2 Linux/Windows `Ctrl+Shift+J` accelerator. Entering full screen removes the menubar,
toolbars, ruler, Sidebar/rail, status and development chrome; the remaining bounded toolbar contains
only the pinned official `fullscreenbar.xml` Colibre action, with mouse, keyboard, focus and
Accessible exit. Leaving restores the prior window mode and preserves the user's Sidebar, ruler and
status preferences; narrow responsive surfaces may keep desktop-only regions folded. Source
`9920d51` separately gives the production window its active document title and falls back to the
application identity after close.

Exact test source `89f9434` passes the registered private-Wayland DPR1 gate and a serial DPR2 gate,
each **3/3 PASS**, one inspected PNG and `qmlWarnings=[]`; application source `3fee476` passes Shared
Core Smoke **11/11**. The offscreen platform correctly cannot prove `QWindow::FullScreen`, so the
new registered gate is compositor-owned and no-Fcitx. Earlier virtualized-menu lookup failures, the
DPR2 responsive-restore mismatch and one too-early shortcut exit remain preserved as negative
evidence under `.local/classic-fullscreen/`. This bounded shell slice does not claim floating-toolbar
pixel identity, complete View-menu functionality, Human visual acceptance or complete Classic.

### Desktop menubar root chrome and bounded recursive cascade（2026-10-30）

Same-version Writer Dev build `f48bd21eb74b0791477f054da186b072e103d642` was observed in a
test-owned private KWin session. Its Format root has no application title/close row, keeps the root
through Group Shapes visible at 1280×900, and opens Text as a side cascade. Source `22ea590` removes
only the invented title chrome from production desktop menubar roots and gives the reclaimed height
to the official rows. Source `c776618` then keeps that root popup visible and opens its first-level
submenu beside it, with mouse/keyboard activation, bounded placement, parent-focus restoration,
outside dismissal and real command dispatch. Toolbar popups, text-context roots, narrow `Menus`
presentation and all command/Registry state remain unchanged. Deeper nesting retains a bounded
Back/title page inside the child popup.

Source `3803294` follows the same-version `MenuBar::SelectItem` auto-popup behavior: after one desktop
root is open, hovering another menubar label or pressing root-level Left/Right replaces the active
root without dismissing the menu stack. An open first-level cascade is closed before replacement,
so its deferred focus restoration cannot overwrite the new root. Exact DPR1/DPR2 checks are each
**3/3 PASS**, the adjacent menu matrix is **7/7 PASS**, and exact Shared Core Smoke is **11/11 PASS**.
The source-bound rollover evidence is indexed at
`.local/classic-menu-switching/checkpoint-3803294/verification.json`.

Source `8326fa2` follows the pinned 25.8.3.2 `MouseSettings::mnMenuDelay=150` and
`MenuFloatingWindow` highlight timer: pointer hover over an enabled root submenu waits rather than
opening synchronously, then opens or replaces the right-side child; hover over an ordinary enabled
row closes the old child after the same delay without dismissing the parent. Click and keyboard
activation cancel the pending timer before their immediate action, preventing a late focus reset.
The behavior is intentionally limited to desktop menubar roots, so toolbar/context/narrow popups do
not inherit it. Exact DPR1 adjacent-menu validation is **7/7 PASS** with 111 captures; exact DPR2 is
**3/3 PASS** with four captures; both reports have `qmlWarnings=[]`; Shared Core Smoke is **11/11
PASS**. The first adjacent run's 6/7 failure records a stale test synchronization assumption about
asynchronous Paragraph native availability and remains preserved. This slice still does not claim
complete deeper multi-level cascades, complete menu commands, cross-toolkit pixel identity or Classic
visual acceptance.

Source `1d30a4c` closes the next visible structural gap without claiming arbitrary recursion. The
official `Insert > Media > Scan` XML path now keeps the root, Media child and Scan child visible as
three side-by-side popups. The second child uses the same 150 ms hover contract; click/keyboard
cancels pending timers, Left/Escape restores the exact parent anchor, hovering an ordinary root row
closes both children while retaining the root, and an outside press closes the complete stack. Exact
DPR1 adjacent-menu validation is **7/7 PASS** with 112 captures; exact DPR2 is **3/3 PASS** with five
captures; both reports have `qmlWarnings=[]`; exact Shared Core Smoke is **11/11 PASS**. A self-review
found and corrected an intermediate close-policy placement on the unrelated table quick popup before
the exact-source gate. A third child and beyond still use the bounded Back/title fallback, so complete
recursive menus and subjective Classic fidelity remain **PARTIAL / REVIEW_PENDING**.

Test source `7e5b501` closes a responsive Repeater race exposed by the first full run without
weakening the product assertions. DPR1/DPR2 targeted production checks pass; Shared Core Smoke is
**11/11 PASS**. The first product-source registered gate retained the new-test race plus the
pre-existing Save As picker; the exact test-sync gate is **34/35** excluding native Fcitx, with only
that Save As picker remaining. Qualified DPR1 and DPR2 Design Lab runs are each **203/203 PASS**, produce 872 captures and report
`qmlWarnings=[]`; the earlier failure and raw runtime warnings remain preserved. Exact `c776618`
DPR1/DPR2 cascade checks and Shared Core Smoke pass; a subsequent test-only sync waits for responsive
toolbar geometry before checking overflow contents. That earlier slice did not claim submenu hover;
the later `8326fa2` source closes the first-level pointer behavior and `1d30a4c` adds one more side
child for real three-level paths. Arbitrary-depth cascades, complete menu labels/commands,
cross-toolkit pixel parity and Classic visual acceptance remain open.

### Official selected-image Size status control（2026-10-30）

source `3487150` fills Writer 25.8.3.2 status-bar order 9 with the official light/dark
`sc_size` Colibre asset. The value comes only from the current native graphic-selection callback:
valid positive twip width/height are converted to Writer's authoritative current ruler field unit
(`cm` or inch), localized to two decimal places, and exposed as translated static accessibility
text. Read-only documents retain the display; selection invalidation, unsupported units, rotated
graphics and compact/narrow layouts hide it rather than showing an inferred or stale value.

DPR1/DPR2 production workflows each pass **3/3**, produce eight captures and report
`qmlWarnings=[]`; the existing real image insert/Undo/Redo/save/reopen/readonly/ODF journey remains
intact. The registered strong gate is **34/35 suites PASS** and full Design Lab is **201/202 PASS**;
the sole failure is the pre-existing PARKED Qt Quick Save As post-Ready `selectedFile` reset, not an
object-size regression. The adjacent official Position control is deliberately not fabricated: Writer computes it
from `GetAnchorObjDiff()`, whereas the current public LOK callback exposes document bounds. This
bounded slice therefore does not claim Position, rotated-object dimensions, complete status-bar
parity or Human/Reviewer visual acceptance.

`30a3198` 让同一个 Size 状态槽显示原生 `.uno:StateTableCell` 文本。固定版
[Size 控制器](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/source/stbctrls/pszctrl.cxx#L203-L221)
直接监听这项状态。800 px 私有生产窗在可写和只读文件中显示 `Table1:B1`，同格移动时保留文本，删表、
离开表格和切换到新文档正文时清空。真实图片尺寸回归通过。DPR1/2 各 10/10，相关注册 5/5，
Shared Core 五项通过。完整状态栏、其它原生文本类别与位置度量仍为 PARTIAL。证据
`.local/classic-writer-table-ux/status-object-info/verification.json`。

### Official Writer Selection Mode status control（2026-10-30）

source `ea3a958f` fills the pinned Writer 25.8.3.2 status-bar order 7 / width 32 slot. The
official controller, menu UI and Writer SDI define four modes—Standard, Extending, Adding and
Block—and an `unsigned short` SelectionMode argument. Production uses the matching Colibre
light/dark icons and one typed API from both the status popup and the pre-existing Edit submenu;
the current checked mode comes only from the native UInt16 callback.

The bounded transaction requires current epoch/ticket, exact native target state, a well-formed
receipt with `wasModified=false`, and unchanged Undo/Redo. It covers all four transitions,
readonly documents, stale/late/duplicate results, timeout, helper disconnect/restart, reopen and
an adjacent ViewLayout change without dirty/history pollution. DPR1/DPR2 rendered workflows each
pass **3/3**, create five inspected PNGs and report `qmlWarnings=[]`; mouse, Space, Edit-menu
dispatch, focus restoration, Accessible radio/check state, runtime zh_CN and narrow hiding are
covered. Shared Core Smoke is **11/11 PASS**. Insert/Overwrite and digital-signature slots remain
incomplete; this slice does not make the whole status bar or Classic baseline complete.

#### 状态栏键盘保存和选择模式菜单（2026-11-23）

关闭语言菜单后，固定 Writer 以 Ctrl+S 写盘。Qt 原界面在语言触发项持有焦点时保留 dirty，
需要使用工具栏保存。产品 source `0256e5f` 在 Classic 状态栏复用现有 Save 命令。
同一八页 ODT 的私有生产复测验证按键后第一段增量写盘；QML 回归检验只分发一次、
正文回焦、关闭重开与只读字节不变。

固定版 [Selection Mode 控制器](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/source/stbctrls/selctrl.cxx#L133-L152)
把四个选项锚在点击位置。Qt 1200 逻辑像素私有生产对照中，状态触发项都在 `[503,746]`，
第一项从 `[311,258]` 移至 `[511,618]`。source `89bbe1d` 贴回状态项，Down 移到下一项，
Enter/Return 能实际切换原生模式且源文件字节不变。readonly 与 Edit 菜单入口有实测回归。
最终 exact source `3bee1ea` 两档 DPR 各 8/8、Shared Core 五项通过，
授权注册 36/37，仅已知 Save As 预选失败。保留夹具焦点及首次测试坐标构建失败。
证据 `.local/classic-writer-table-ux/status-selection-mode/exact/verification.json`。

#### 选择模式的悬停、窄窗和块选择快捷键（2026-11-23）

source `61be283` 移除菜单打开时覆盖「块选择」的提示；同一私有生产场景的重叠从
75×27 降为 0 逻辑像素，按 Esc 后提示仍正常出现。真实右边框拖窄到 795×770 时，
触发项消失；初次修复关闭了菜单但没有恢复正文焦点，窄窗按快捷键保持 Standard。
source `932ddd8` 进一步恢复正文焦点；同样拖窄后，Ctrl+Shift+F8 可立即切到 Block。

固定 Writer 25.8.3.2 对 Alt+Shift+F8、Ctrl+Shift+F8 的两次独立按键均表现
Standard → Block → Standard，对应 Writer 的主、辅
[Accelerators.xcu](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/officecfg/registry/data/org/openoffice/Office/Accelerators.xcu)
和 [原生切换处理](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/shells/textsh1.cxx#L2072-L2087)。
Qt 基线两组按键均未改变模式。source `139ffa1` 从 Classic 正文按键入口复用 typed selectionMode
请求及当前 epoch；只读可用，自动重复和 Go to Page 模态均不分发。固定版及 Qt 使用同一八页
ODT，独立文件字节不变；真实 native mode、Accessible、Undo/Redo 与 dirty 状态有两档 DPR 专项。

exact `2d1dc79` 两档 DPR 各 10/10，Shared Core 五项，授权注册 36/37，唯一既有 Save As 预选失败。
首次完整注册另复现字符对话框第二次打开后「字体效果」未保留。专项在真实 popup 的
opened 信号激活标签，旧延迟回调重置到「字体」，焦点断言失败；`2d1dc79` 限定回调只初始化仍选中的
「字体」页。两档保留选中和焦点断言，私有生产鼠标打开两次均可进入「字体效果」，样本文档未写入。
保留原版首轮观察启动时机、离屏提示探测、菜单关闭后失焦及字符重开负证据。完整 DPR2 和 native Fcitx
未运行。完整日志也保留既有间歇性 Qt `DelegateModel::cancel` 警告。证据 `.local/classic-writer-table-ux/selection-mode-tooltip/exact/verification.json`。

#### 选择模式已选标记与焦点（2026-11-23）

固定 Writer 的 [Selection Mode UI](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/uiconfig/ui/selectionmenu.ui)
为四个选项声明单选项。原版运行中按方向键移走高亮时，Block 圆点仍存在。Qt 原版具有正确的
native checked 和 Accessible 状态，实拍只有选项着色，缺少独立标记。source `c37ab9b` 绘制四个
单选圈，实心标记只跟随原生已选模式，文字按左侧排列。Qt 当前实际画面中，Block 中心 5×5 区域
由 0 个深色像素变为 21 个，移动到 Extending 后仍为 21，焦点行中心无实心标记。该测量比较的是
同一 Qt 场景，固定版截图用于核对单选语义和结构。受控 ODT 字节不变。

DPR1/2 各 6/6，包含浅色、深色、只读和现有键盘交互。Shared Core 五项，完整授权注册 36/37，
仅既有 Save As 预选失败，Writer 格式 169/169。完整 DPR2 和 native Fcitx 未运行。
证据 `.local/classic-writer-table-ux/selection-mode-checked-focus/exact/verification.json`。

#### 级联菜单展开时可点击祖先菜单（2026-11-24）

同一受控 ODT 在固定 Writer 25.8.3.2 中，从 Format > Text 级联移到上一级 Character，
在 0、75、150 ms 后按鼠标都能打开字符对话框。Qt 原版在 0、16、35、75 ms 只关闭
菜单，150、300 ms 才能打开。source `39743b5` 将 Qt Popup 的外部点击边界限定到实际
可见的祖先菜单，保留原有 150 ms 悬停切换和打开方向。Qt 私有生产六档均成功，
按住时间固定为 40 ms，ODT 字节不变。
[Qt 6.11.2 Popup 外部点击实现](https://github.com/qt/qtdeclarative/blob/v6.11.2/src/quicktemplates/qquickpopup.cpp#L495-L510)

两档 DPR 各 9/9，包含父菜单点击、三层菜单的离开与焦点、正文上下文和起始中心。
Shared Core 五项，授权完整注册 36/37，仅既有 Save As 预选失败，Writer 格式 169/169。
首次完整注册中断，且旧替换图片测试把 Spacing 子菜单错当作根菜单。相同应用的私有生产
图片选择器在 35 ms 点击后实际打开；测试助手源码 `8045807` 明确使用可见两级菜单，保留
键盘、鼠标、禁用与文件选择器断言。图片状态分隔线仍断言精确宽度，等待实际布局赋值。
已有 Qt 动画驱动 warning 在原日志。完整 DPR2 和 native Fcitx 未运行。
证据 `.local/classic-writer-table-ux/root-format-menu-timing/exact/verification.json`。

#### 正文用 Alt+C 打开 Character（2026-11-24）

固定 Writer `libreoffice-25.8.3.2`（源码 `8ca8d55`）在 `Accelerators.xcu` 将 `C_MOD2`
映射到 `FontDialog`，固定版 `XCUBasedAcceleratorConfiguration` 在无 locale override 时回退到
`en-US`。英文和简中实际私有 Writer 均由 Alt+C 打开对话框。Qt 旧版把字符按键传到 LOK，
没有打开对话框，同时将未保存状态标为未知；退出时正确地启动保护提示。

源码 `0e04b98` 在 Classic 正文焦点内使用同一按键触发已有 Character action，Format 菜单
显示相同键位。英文与简中实际打开、Escape 返回正文、正常退出，样本文件字节均不变。
两档 DPR 各 12/12，检查菜单、只读、已有字符对话框内重复 Alt+C 和历史/dirty 边界。
Shared Core 五项，授权注册 36/37，唯一失败为既有 Save As 预选，Writer 格式 169/169。
首次注册运行中断前完成 18 项；续跑用相同源码、二进制和 runtime 补齐余下 19 项，重复
执行的 fixture setup 已去重。
首次测试的鼠标菜单 Escape 回焦假设和固定版简中对话框标题误判保留原记录。完整 DPR2、
native Fcitx 和 Windows 实机未运行。证据 `.local/classic-writer-table-ux/character-shortcut-reference/exact/verification.json`。

后续字号 preflight 同一可见对话框发现：固定版接受键入 13.7，Qt 逐键跳到 72 pt 预设。
固定 native 的 `cbWestSize` 文本动作已证实单次撤销、重做、保存重开，并且仅选区 ODF
变化。此处记录差距，Qt 实现待后续独立验收。

### Standard toolbar New document split controller（2026-10-30）

source `d177d2dc6fee53e63f7b2c6c6c2070b0e1d1131e` 从固定 25.8.3.2 `Office/Common.xcu`
`Menus/New` 提取 12 个文档/模板行和 3 个分隔项，并保留 `NewMenuController` 的官方顺序。
`.uno:AddDirect` 主按钮不变；split popup 中只有 Text Document 使用已验证 typed New Writer
工作流，其他 module/template 行显示 disabled 与 `not implemented` Accessible 状态，不伪造跨模块能力。

实图发现 split popup 曾被真正 toolbar overflow 的 288 px 上限截断；两种 presentation 已分离，
1440×900 现可直接看到 Templates 尾项。exact-source DPR1/DPR2 各 **4/4 PASS**、各 7 captures、
`qmlWarnings=[]`；下拉鼠标创建又验证 epoch、blank identity、dirty=false 和 document focus。Shared
Core Smoke **11/11 PASS**。完整 Classic/New 文档类型仍为 **PARTIAL**：本轮没有实现 Calc、
Impress、HTML、Master Document 或 Templates 工作流。

### Standard toolbar Undo/Redo history split controllers（2026-10-29）

source `81c01fa0c3da27dbb9230827dff5cf89205f28e7` closes the visible gap where the
official Undo and Redo toolbar controls had only their primary one-step actions. Pinned Writer
25.8.3.2 exposes the current action catalogues through `getCommandValues(.uno:Undo/.uno:Redo)`
and native `UndoCount` / `RedoCount`; the official multi-step dispatch uses an `unsigned short`
`Undo` or `Redo` property. The product now parses that bounded native catalogue, preserves the
official action order and labels, and sends only the typed count selected from the current
document epoch and catalogue generation. It does not infer history from toolbar state, visible
text or an application-maintained command log.

The split arrows are enabled only when the primary Registry action and a current non-empty native
catalogue are both available. Mouse and keyboard activation, focus restoration, Accessible names,
readonly disablement, stale/late generation rejection and helper disconnect/reset are covered.
A real controlled Writer workflow creates two heterogeneous actions, undoes both to the clean
baseline, redoes both, saves and reopens with a fresh empty history. DPR1 and DPR2 rendered checks
each pass **3/3**. Final PNG SHA256 values are
`aacfd3b2ab23c76a92586f0092c7c5e9fa257a88dcde0c91b9c29625d21d3fc0` /
`d14391d5f3170329f0312de5759a675fd4dacf2b5d86fed9e9f5c46a8e6e8cfa`
at DPR1 and
`72a6d43cd939b2bfbe2c30e3769ff5ed5de42096367b80ec07c07768cd7d91bd` /
`7ae8437ee1c35941a184681c26d4b2e546b4c950b83d033c8dccbb59c3334009`
at DPR2 for Undo / Redo respectively; both images were inspected for clipping, popup anchoring and
focus visibility.

The high-risk registered gate is **34/35 suites PASS**. Its only failure is the unchanged Qt Quick
Save As post-Ready preselection fingerprint; the complete Design Lab passes **200/201** and the
new history menu passes. Shared Core Smoke passes **11/11**. Native Fcitx remains **NOT RUN /
HUMAN-GATED**. New-document type choices and the complete clipboard-format catalogue remain
**PARTIAL**; this bounded controller does not make the full Standard toolbar or Classic UI complete.

### Official Writer text context menu bounded v1（2026-10-29）

source `7177bd75680696a059e8dd432ada00d526e9dc1d` replaces the project-specific hard-coded
document popup with the pinned Writer 25.8.3.2 `popupmenu/text.xml` structure. The generated reference
retains 45 top-level entries and 79 recursive occurrences; the runtime display list uses current Registry
availability and the same leading/trailing/adjacent-separator normalization as the official
`HideDisabledEntries` path. It does not change command order, Registry identity, enabled state or Writer
document semantics, and it does not dispatch unsupported context commands.

The same-machine official private reference establishes the ordinary-text root order (Paste, Clone
Formatting, Clear Direct Formatting, Character, Paragraph, List, Insert Comment and Page Style). Production
evidence adds current selection Cut/Copy and current-TOC Edit/Remove only when their native-backed actions are
available. The root popup uses no application header, nested official submenus retain Back/title navigation,
and mouse, Return/Space, Escape/focus restoration, Accessible state and desktop/phone bounds are covered.

Exact-source DPR1 and DPR2 related matrices each pass **7/7**, produce 12 captures and report
`qmlWarnings=[]`; the real command-surface test dispatches `edit.copy`, and Shared Core Smoke passes
**11/11**. The registered gate excluding the Human-gated native Fcitx suite passes **34/35 suites**. Its
only failed suite is the complete Design Lab: the new context-menu and both TOC adjacent workflows pass, while
the only `FAIL!` entries remain the pre-existing PDF picker visibility and Save As post-Ready selected-file
failures. Unsupported field, content-control, hyperlink, tracked-change, footnote and section contexts remain
**PARTIAL**, and complete Classic visual acceptance remains **REVIEW_PENDING**.

### Official Track Changes Functions toolbar bounded v1（2026-10-29）

source `1ebb1a07274b095aeb9507b9d396f42c97b6feeb` imports the pinned Writer
`toolbar/changes.xml` and the matching Colibre assets instead of inventing a Review toolbar. The original
Standard-toolbar `Track Changes Functions` action controls an application-owned fourth-row visibility state,
matching the official resource-toolbar controller; it does not mutate the document or dispatch guessed UNO.
The 16 command identities and three separators remain in exact order. Existing verified Review Registry
actions are connected, while recording, the full Manage dialog, comment-on-change, protection, compare and
merge stay present but disabled.

Private offscreen exact-source structure checks pass at DPR1 and DPR2 (**3/3** each), including desktop,
dark mode, phone overflow, Return/Escape, focus and Accessible state. The controlled live Writer workflow is
also **3/3 PASS**: it opens the row through the real Standard overflow, activates the existing typed Show
Track Changes action from that row, and verifies checked-state synchronization, readonly, dirty/history
invariance and save/reopen. Shared Core Smoke is **11/11 PASS**. The product-source registered gate excluding
the Human-gated native Fcitx suite is **34/35**: every non-Design-Lab suite passed. The first complete Design Lab
exposed an asynchronous height-baseline assertion and its state cascade; test-sync sources `997e5d2` and
`0a8265a` add queued-layout waiting plus scope cleanup without changing product behavior. The final complete
Design Lab is **198/200**, 845 captures and `qmlWarnings=[]`; only the existing PDF picker visibility and Save As
post-Ready preselection failures remain. The first exact live invocation also omitted the controlled fixture
path and failed before opening a document. Both negative paths remain preserved rather than being overwritten.
Complete Review, Classic and Human/Reviewer visual acceptance remain **PARTIAL / REVIEW_PENDING**.

The adjacent visible Formatting slot `.uno:SetOutline` remains **PARKED**, not a hidden capability backlog.
Pinned source defines preset values 1–8, and a controlled existing numbered-list fixture proved that values
1/4/8 produce distinct ODF list templates, history, Undo/Redo and save/reopen behavior. However, fixed public
LOK exposes neither `getCommandValues(.uno:CurrentOutlineType)` nor a state callback, and startup/list-context
timing is not deterministic enough to establish the current checked preset. The UI therefore remains disabled.
`RESUME WHEN`: public pinned LOK exposes authoritative current outline type, or the Human authorizes a minimal
version-pinned Core/LOK state exposure; no catalogue/default guess may stand in for current selection state.

### Standard toolbar Open/Save/Paste split controllers（2026-10-28）

source `60992c979d155d075743233c310cf2e8a9cff85d` replaces three misleading single-action
Standard toolbar presentations with bounded split controls while keeping their primary Registry commands unchanged.
Pinned official evidence is `sw/uiconfig/swriter/toolbar/standardbar.xml`, the 25.8.3.2 controller
registration (`OpenFromWriter` / `SaveToolbarController` / `SvxClipBoardControl`) and
`framework/source/uielement/resourcemenucontroller.cxx` for the exact `.uno:SaveAsMenu` order.

The Open arrow displays the real application recent-document model or its empty state. The Save arrow
uses the exact six official rows: Save As, Export, Save a Copy, disabled Save as Template, separator,
and disabled Save Remote. The Paste arrow exposes only the already-verified typed Paste Unformatted Text
workflow; VCL's complete runtime clipboard-format catalogue is not guessed. Mouse/keyboard focus,
Accessible names, popup bounds, disabled no-document state and actual Save a Copy dispatch are covered.

Exact-source affected/adjacent Design Lab is **8/8 PASS** with zero report QML warnings, Shared Core
Smoke is **11/11**, and the registered gate excluding only Human-gated native Fcitx is **34/35**. Its
only failure is the unchanged `PARKED/HUMAN` Qt Quick Save As picker; full Design Lab is **197/198** and
Writer Formatting passes. New-document type, Undo/Redo history and the complete clipboard-format popup
remain **PARTIAL / PARKED** rather than fabricated options. The Insert Table quick grid is closed by the
newer checkpoint below.

### Standard toolbar Insert Table quick grid（2026-10-28）

source `ae52ab208e51034fc4f5fd9a757ca639f6753977` follows the pinned
`libreoffice-25.8.3.2` `svx/source/tbxctrls/layctrl.cxx` contract: a 10-column × 15-row grid with
15-logical-pixel cells, zero initial selection, mouse selection, bounded arrow-key navigation, Enter
insertion, Escape focus restoration and a More Options path to the existing full dialog. The toolbar
primary button still opens that full dialog; the new arrow opens only the quick grid. It reuses the
existing typed `insertTable(rows, columns, epoch)` path and adds no raw UNO, IPC or inferred parameter.

Exact-source DPR1 and DPR2 affected/adjacent matrices each pass **12/12**, produce 126 captures and
report `qmlWarnings=[]`. A rendered mouse selection inserts a real 3-column × 2-row table; an independent
ODT oracle confirms the dimensions. Keyboard, stale epoch, readonly, More Options, focus, Accessible and
runtime English/Chinese retranslation boundaries pass, and Shared Core Smoke passes **11/11**. Full CTest
is **NOT RUN** for this Feature budget; native Fcitx is **NOT RUN / HUMAN-GATED**. The Chinese split-arrow
tooltip still combines the official short label with an application-owned suffix because full official
LibreOffice command-label localization provenance is not yet integrated; this is **PARTIAL**, not a
reason to invent a parallel translation catalogue.

### Insert Table official dialog structure（2026-10-30）

private-KWin holistic production journey `20261030-165059-73e660bc53` independently observed that the
old More Options / Table menu dialog exposed only Rows and Columns plus an implementation note. The
official Writer 25.8.3.2 `sw/uiconfig/swriter/ui/inserttable.ui` instead groups Name/Columns/Rows under
General and Heading/Repeat heading rows/Heading rows/Don't split table over pages under Options.
`sw/source/ui/table/instable.cxx` explicitly hides Styles when LibreOfficeKit is active.

Source `e724c538cc1a3f8025f57a3553ce25accc6557eb` now reproduces that bounded LOK structure. Rows,
Columns and Insert keep the existing real typed workflow; Name and the four Options are visible but
disabled because no safe parameter/state contract is verified. Styles remains absent according to the
official LOK branch. English and official-source zh_CN labels retranslate in the already-open dialog,
and disabled controls expose explicit Accessible names/descriptions rather than pretending to work.

Exact-source `classicTableInsertionWorkflow` is **3/3 PASS** across mouse/keyboard/focus/A11y,
en/zh_CN, six skin/density/width combinations, actual insertion, limits, Undo/Redo, dirty,
save/reopen, readonly, stale epoch and ODF oracle; 15 captures report `qmlWarnings=[]`. Shared Core
Smoke is **11/11 PASS**. The first candidate run found an empty Accessible name on disabled Heading;
the later PASS does not erase that negative evidence. Full Name/options functionality and full VCL
dialog fidelity remain **PARTIAL / DEFERRED**, not fixtures counted as Writer capability.

Source `389326c10ef81cd284b1fcccef951155c58fd0df` closes the ordinary Heading and Don't split slice.
Pinned `swriter.sdi` exposes `Flags:long`; `itabenum.hxx` defines DefaultBorder `0x01`, Headline `0x02`
and SplitLayout `0x08`; `instable.cxx` consumes those flags and fixes the LOK direct path to one repeated
heading row. The Qt dialog therefore enables Heading and Don't split, preserves the official initial
no-heading/splitting-allowed state, and keeps Repeat heading / Heading rows visible but disabled at the
honest one-row boundary. Name, arbitrary repeat counts and Styles remain unavailable.

All four Heading × Don't-split combinations pass typed epoch/readonly/dirty/history/save/reopen coverage
and an independent ODF oracle for `table:table-header-rows` plus
`style:may-break-between-rows`. Exact-source production QML is **3/3 PASS**, 15 captures,
`qmlWarnings=[]`; the original quick grid and default typed insertion remain green. The registered gate
excluding Human-gated native Fcitx is **35/36**; the only failure is the unchanged PARKED Save As picker.
Design Lab is **207/208**, Foundation **29/29**, Writer Formatting **159/159**, and every registered Table
suite passes. The first UI run's hard-coded 4-row oracle assumption is preserved as negative evidence;
the oracle now binds expected dimensions explicitly instead of weakening the product assertion.

### Editable Writer on production startup（2026-11-03）

Source `c533fbe1f455fe97dfdb49b8b2144fdd28c7e779` closes the visible startup discontinuity that remained
after the no-document copy fix. A normal no-argument production launch now creates one real untitled
Writer through the existing guarded New workflow. An explicit document launch still opens only the
requested file, while Design Lab keeps its fixture-only contract. The application does not dispatch a
raw command or fabricate a canvas state.

The exact-source private-KWin production journey observes `Untitled 1`, a ready page, the current
style/font/size, an already focused Writer canvas, real text input and `3 words, 20 characters` without
first clicking New or the page. The inspected production PNG has SHA256
`fbeb65fc0d09995ee5d299736083c37fd9e117fb157c5461167f30fc9991869d`. The complete registered gate,
excluding only Human-gated native Fcitx, is **36/37 PASS**. Its sole failure is the unchanged PARKED
Qt Quick Save As picker; Design Lab is **207 PASS / 1 known failure / 1 intended skip**, Foundation
**29/29**, Writer Formatting **159/159**, Logic Hardening **79/79**, and Shared Core Smoke **11/11**.
This bounded workflow does not claim complete Classic parity or a fully green repository gate while
the known Save As failure remains.

### No-document startup copy（2026-11-03）

A private-KWin source-blind production journey found a direct P2 Classic shell defect before any document was
opened: the status bar exposed the internal phase label `Foundation validation`, while the central prompt described
“real LibreOffice rendering” instead of an ordinary user action. Source
`7819e81c9e9c5a90a6f95516a84fd7dc9b05e157` replaces those strings with `No document open` and a concise prompt
to create a Writer document or open ODT/DOCX. The visible prompt and its Accessible name share the same translated
text, and English / Simplified Chinese continue through the Qt translation catalogue rather than a bilingual helper.

Exact-source DPR1 and DPR2 runtime-translation workflows each pass **3/3**, produce three PNGs and report
`qmlWarnings=[]`; Shared Core Smoke passes **11/11**. The verified private-KWin production startup capture has
SHA256 `96954229bc840b9e873f1c647762b14bac513ac05d63c077f0d6a195fb8bf2d1`. Full registered CTest, Human
visual acceptance and native Fcitx remain **NOT RUN / HUMAN-GATED**. This bounded copy fix does not claim complete
Classic parity or change document behavior.

### Horizontal ruler authoritative tab markers（2026-10-27）

source `54d398aea379c3487db47aecc4fe3fe421469726` closes the observable gap where the
25.8.3.2 callback already supplied current tab records but the Qt ruler rendered only page, margins
and ticks. The implementation exposes the existing parsed `positionMm100/style` records and draws
read-only left/right/center/decimal/default markers on the authoritative canvas geometry. It does not
invent the left selector, paragraph-indent handles, drag actions or a second ruler state model.

Official evidence is `svx/source/dialog/svxruler.cxx` (`CreateJsonNotification`, `UpdateTabs`) and
`include/svtools/ruler.hxx` (`RULER_TAB_*`, `RULER_STYLE_INVISIBLE`) from the pinned
`libreoffice-25.8.3.2` source. Exact-source pure state validation is **3/3 PASS**; private offscreen
DPR1/DPR2 targeted runs are each **3/3 PASS**, expose eight current tabs and count **7 / 28** actual
marker pixels for the first tab. Adjacent Sidebar/View workflows are **4/4 PASS**. The registered
gate excluding the Human-gated native Fcitx suite is **34/35**; the single failure is the unchanged,
long-term `PARKED/HUMAN` Save As picker, while Design Lab is **196/197** and all other suites pass.
Interactive selector/indent/margin behavior remains **PARKED / PARTIAL** until authoritative public
state/action exists; visible geometry is not used to guess handle identity.

### Menubar content-driven collapse bounded increment（2026-10-27）

source `d7465798f6d58ec28a95d9d27b4be6385cfbaced` removes the fixed `width < 1050`
collapse boundary. The production menubar now derives the required width from the current localized
labels, Classic body font metrics, control padding, minimum control height and actual row spacing.
This follows the same-machine Writer 25.8.3.2 reference, which retains File through Help at the
scale-normalized 1024 logical-pixel allocation. Exact screenshots keep all eleven menus at 1024 and
800 in the tested English Compact and Chinese Touch combinations, while 390 still exposes the same
hierarchy through `Menus`; no label is clipped.

Exact-source DPR1 and DPR2 affected/adjacent runs each pass **5/5**, produce **103 captures**, and
report `qmlWarnings=[]`; Shared Core Smoke passes **11/11**. The first exact DPR1 invocation omitted
the controlled document environment and failed its fixture copy before product interaction; that
failure and safe owned-resource cleanup remain in the checkpoint. Full CTest is **NOT RUN** under the
Feature budget. Menu command semantics, Registry state, toolbar overflow, Sidebar allocation and
document behavior are unchanged. Complete menu interaction fidelity and Human/fixed-Reviewer visual
acceptance remain **PARTIAL / REVIEW_PENDING**.

### Formatting selector allocation bounded increment（2026-10-27）

source `5ee42e2cb901df03e656a5965212c1aa6a67cfb8` 将 Classic toolbar 的 paragraph style、font
family、font size 分配从 `172 / 172 / 64` 调整为 `194 / 214 / 89` logical px。依据同时来自固定
25.8.3.2 源码的 21／23 character traditional width request，以及同机 GTK3 reference 按 `1.25`
capture scale 归一化后的 `193.6 / 213.6 / 88.8` 实测边框。该调整只属于 Classic toolbar，未改变
Sidebar 布局或任何 native/Registry/UNO contract。

首轮 overflow 回归暴露 popup 高度超过原紧凑上限；最终以 288 logical px 有界并通过已有 ListView
滚动保留全部 clipped commands。exact-source DPR1／DPR2 相关矩阵各 **9/9 PASS、133 captures、
`qmlWarnings=[]`**；Shared Core Smoke **11/11 PASS**。完整 CTest 按 Feature budget **NOT RUN**；父
Product Batch strong gate 仍有效。完整跨 toolkit pixel parity 与 Human/Reviewer 视觉验收继续
**PARTIAL / REVIEW_PENDING**。

### Modified Status icon and official-height status bar bounded v1（2026-10-27）

source `e9ffa4bab3b3bf331988a97c5cb728a026384c10` 按 Writer 25.8.3.2
`statusbar.xml` order 0、mandatory、owner-draw、width 16 建立首个 Modified Status 槽位，并使用同版本
Colibre light/dark 的 clean、modified、feedback 三种原始 SVG。状态只来自 `DocumentSession` 的
dirty / dirty-unknown；点击、Space 或 Return 仅在现有 `file.save` Registry action 可用时调用同一 typed
保存路径，保存后把焦点还给文档。modified→clean 的 feedback 采用下一个 Qt event-loop turn，不猜测
VCL timer 时长。原内部 `Writer · live LOK` 文本退出正式状态栏首位，Standard 状态栏由约 56 px 收敛为
28 logical px，官方 page/word/Page Style/language 槽位从左侧连续排列。

exact-source registered CTest **34/35 suites**；唯一失败仍是早于本 Feature 的 Qt Quick Save As
post-Ready picker。DPR1 Design Lab **195/196**；DPR2 首轮因手工调用漏传注册的 dictionary extension
得到 **193/196**，补齐同一扩展后 Spelling/Thesaurus **4/4 PASS**，形成 qualified composite
**195/196**；两种 DPR report 均 `qmlWarnings=[]`。Shared Core Smoke **11/11**。真实 UI 已覆盖
clean/dirty/feedback/save/reopen、readonly、mouse/keyboard/focus/Accessible、light/dark 与 tablet/phone
边界。native Fcitx **NOT RUN / HUMAN-GATED**；证据由 test-owned offscreen session 产生，没有观察
宿主 bus/Fcitx 或活动窗口。完整状态栏、跨 toolkit pixel identity 与 Human/固定 Reviewer 主观验收继续
**PARTIAL / REVIEW_PENDING**。

### Status-bar flat action fidelity bounded increment（2026-10-27）

source `cc5b04336fb41ee02705f5124a74b48f79537b3f` 依据同版本官方 normal-state 运行截图，移除
LanguageStatus 与 Fit／minus／plus zoom 动作在 idle 状态下的持续圆角底板；已有 hover、pressed、focus、
Accessible、typed language popup 和 viewport zoom 语义均保持。exact-source DPR1／DPR2 受影响工作流各
**5/5 PASS**、各 11 captures、`qmlWarnings=[]`，Shared Core Smoke **11/11 PASS**。人工核看的 exact DPR2
截图确认 idle 段已平面化且 label／slider／percentage 未裁剪；该结论不扩大为完整 statusbar 或跨 toolkit
pixel parity。父 source `e9ffa4b` 的 strong gate 仍是本 Product Batch 的完整回归依据；固定 Reviewer 主观
复核保持 **REVIEW_PENDING**。

### Compact toolbar band geometry bounded increment（2026-10-27）

source `62ff9587b8dd13b595c4465de161fe6353f67a79` 依据同机 Writer 25.8.3.2 reference 和当前
production 截图，让 Compact Classic 的 menubar、Standard、Formatting 三条 band 使用 32 logical px，
同时保留全部按钮与 selector 的 30 logical px 点击目标；三行总 chrome 由 114 收敛为 96。Standard / Touch
density、不同行为状态、官方条目/顺序、Registry、ruler、Sidebar、zoom 与 Writer 文档语义不变。

exact-source DPR1 / DPR2 受影响/相邻路径各 **6/6 PASS**、各 103 captures、`qmlWarnings=[]`；覆盖真实
formatting ODT、三个 native selector、separator、overflow 与 96 组 Classic 结构矩阵。Shared Core Smoke
**11/11 PASS**。两次依赖 QQuick Flickable child `mapToScene()` 的内部坐标断言失败保留为负证据，最终测试
没有降低可见结果，而改用稳定的 chrome/canvas/ruler 几何与每个 target 位于 band 内的断言。完整 VCL
pixel identity、六状态视觉与 Human/固定 Reviewer acceptance 继续 **PARTIAL / REVIEW_PENDING**。

### Native Page Style status bounded v1（2026-10-26）

source `c7d188f3b35be8fb0d3c35e59a1f7d4761e949f0` 在 Writer 25.8.3.2
`statusbar.xml` order 4、width 79 的位置显示 `.uno:PageStyleName` 的真实 native callback 值；
受控文档初始显示 `Default Page Style`。payload 经过有界单行 Unicode 校验，并随 document reset 清除；
readonly 仍可观察，dirty/history 不变。Accessible 字符串可在 `en/zh_CN` 间运行时重译，native style
name 不被应用自行翻译。800×800 Tablet 与 390×760 Phone 隐藏这个官方非 mandatory 槽位，避免压出
zoom 端控件；桌面保持 page/word → Page Style → Language → Zoom 的官方顺序。

exact-source Logic **3/3**、DPR1/DPR2 各 **9/9**、各 120 captures、零 QML warning，Shared Core
Smoke **11/11**。初始 readonly 误假设与 800 px 越界负证据均保留，记录位于
`.local/page-style-status/checkpoint-c7d188f/verification.json`。该状态展示不等于 Page Style mutation、
dialog 或完整 Page deck；这些能力仍 **PARKED / NOT RUN**，完整 status bar 与视觉验收继续
**PARTIAL / REVIEW_PENDING**。

### Classic View visibility controls bounded v1（2026-10-26）

product source `40921b5d545d1e904b43cc41ddb2466c64dd3885`、test source
`f3f22a4a5fca780639baf43b0734a553cfeebc23` 将官方 `View > Status Bar` 与
`View > Rulers > Rulers` 接到 Classic shell 的真实 application-local view state。mouse/keyboard、
checked/Accessible state、focus return、readonly、dirty/history 不变，以及隐藏后实际回收
document/canvas 高度均已验证；官方命令 identity、顺序、Registry mapping 与生成 reference data
没有改变，也没有发送 raw UNO。

exact-source targeted **10/10**、DPR2 **5/5**、Shared Core Smoke **11/11**。registered gate
为 **34/35 suites PASS**；Design Lab 的 qualified composite exact-source evidence 覆盖除长期
Save As picker 外的全部 case，且保留单序列 `193/196` 及缺失 dictionary extension 的负证据，未把
补充 `4/4` 误报成完整单次 PASS。native Fcitx **NOT RUN**。view state 跨重启持久化、vertical ruler、
完整 View/statusbar 和 Human/Reviewer fidelity 仍 **PARTIAL / REVIEW_PENDING**。

### Classic View > Rulers > Vertical Ruler bounded v1（2026-11-18）

Source `4b6889d` 连接官方 `.uno:VRuler` 菜单，并保留总开关。按固定 25.8.3.2
[Writer view defaults](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/officecfg/registry/schema/org/openoffice/Office/Writer.xcs)
从左侧默认关闭。标尺使用当前 epoch 的原生 vertical ruler 回调、当前物理页坐标和既有 viewport scale。
普通只读文档禁用该开关。真实菜单和关闭文档经生产窗口验证，样本文档字节、Undo 和缩放均保持原值。

同机参考与 Qt 中白页各右移 **13 px**，每个程序各自的页面宽度保持原值。首末页的原生几何与独立
physical-page extent 在 **1 twip** 内一致。DPR1/DPR2 各 **5/5**，各 16 PNG，Shared Core Smoke **11/11**。
原始非 native CTest **35/37**，生产全屏键盘往返 2/2，单独的 test-only `4b88440` registered 复测
**2/2**。组合 **36/37**，剩余既有 Save As 预选问题。源身份与原始失败见
`.local/classic-vertical-ruler-preflight/verification.json`。拖动、右侧放置、重启持久化、Human
视觉验收和完整 Classic 均维持 **PARTIAL**。native Fcitx **NOT RUN**。

### Classic document scrollbars bounded v1（2026-11-03）

source `ffc03ac3ec84aa9284a7c2f3298943b2affbd15f` 保留 Writer 25.8.3.2
`View > Scrollbars` 中 `.uno:HScroll` / `.uno:VScroll` 的原始 identity、顺序与来源，
将两项连接到 Classic shell 自有的 session-local view state。水平/垂直控件绑定
`ModernDocumentView` 的真实 `documentWidth` / `contentHeight` / `scrollX` / `scrollY`；
mouse drag 真实移动文档 viewport，隐藏后把所占宽/高归还画布。这不是图像 fixture，
也不发送猜测 raw UNO。

exact-source DPR1 / DPR2 专项各 **3/3 PASS**、各 6 PNG、`qmlWarnings=[]`；
覆盖真实 thumb drag、menu mouse/keyboard、checked state、focus return、readonly、
dirty/history 不变以及 `en/zh_CN` Accessible runtime retranslation。Shared Core Smoke
**11/11 PASS**。排除且仅排除 Human-gated native Fcitx 的完整注册 gate 为
**36/37 suites**；唯一失败是已登记、与本改动无关的 Qt Quick Save As
post-Ready picker。完整 Design Lab 为 **207 PASS / 1 known failure / 1 intended skip**，
901 captures、零 QML warning。状态跨启动持久化、跨 toolkit 像素对等与完整 Classic
Human/Reviewer 验收仍 **PARTIAL / REVIEW_PENDING**。

### Classic View > Toolbars bounded v1（2026-11-03）

source `1184215cbdaddcde52145d158341e8ad66f809f1` 根据 Writer 25.8.3.2
`ToolbarsMenuController` 与 `WriterWindowState.xcu` 建立 `.uno:AvailableToolbars` 的真实 checked
submenu。该源码列出 Qt shell 确实拥有的 `Formatting`、`Standard` 与 `Track Changes` 三条 band，
使用官方 UIName、resource identity 和排序；隐藏/恢复会改变真实 Classic chrome 与 canvas allocation，
不会发送 raw UNO、修改 Registry 或污染 dirty/history。mouse、Return、Space、focus、Accessible、readonly
均由生产 QML workflow 覆盖。完整任意安装 toolbar、Configure/Restore/Lock、官方 localized metadata
加载和跨启动持久化保持 **PARTIAL**，不以静态假入口冒充。

exact-source DPR1 / DPR2 相关矩阵各 **3/3 PASS**、各 11 captures、`qmlWarnings=[]`；
Shared Core Smoke **11/11 PASS**。排除且仅排除 Human-gated native Fcitx 的完整注册 gate 为
**36/37 suites**；唯一失败仍为既有 Qt Quick Save As post-Ready picker。完整 Design Lab
**208 PASS / 1 known failure / 1 intended skip**，新 workflow 在完整矩阵中 PASS。首次漏传
manifest-bound runtime 的 ready 失败作为负证据保留。完整 Classic Human/Reviewer fidelity 继续
**PARTIAL / REVIEW_PENDING**。

### Classic View > Toolbars > Find（2026-11-21）

`60c181f` 在原菜单显示和隐藏现有查找底栏。固定版用菜单显示时正文保有焦点，使用 Ctrl+F 时聚焦同一栏的查询框。
两侧真实窗口均验证菜单勾选、鼠标与键盘；Qt 实际搜索并选中 Alpha，关闭后焦点回到正文，受控 ODT 的字节不变。
两档 DPR 还验证查找和其它工具栏的独立行为、简体中文“查找”及辅助功能。该检查点尚未接通 Match Diacritics。
精确记录见 `.local/word-count-live-product-lR192QOy/next-find-toolbar/exact-60c181f/verification.json`。
[WriterWindowState](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/officecfg/registry/data/org/openoffice/Office/UI/WriterWindowState.xcu)
和[官方简体中文资源](https://github.com/LibreOffice/translations/blob/libreoffice-25.8.3.2/source/zh-CN/officecfg/registry/data/org/openoffice/Office/UI.po)。

### 查找底栏的 Match Diacritics（2026-11-21）

固定版 Writer 和精确 Qt 生产窗口中，受控正文 `cafe café Cafe Café` 查找 `cafe` 分别得到
默认 **4**、匹配变音符号 **2**、同时匹配大小写 **1** 处。底栏的选项随原入口带入 Find and Replace；
实际替换并保存后独立 ODT 检查得到 `tea café Cafe Café`，对照文件字节不变。
`0348076` 按 helper 声明的能力启用，选项随当前请求和匹配标识验证。默认不勾选延续既有行为。
只读、旧 helper、选项改变后的迟到回执、撤销和保存重开均有证据。官方按钮尺寸、完整 Find 界面
与主观视觉验收继续 **PARTIAL / REVIEW_DEFERRED**。

完整强门禁 **36/37**，仅既有 Save As picker 未通过。Writer **166/166**、Logic
**81/81**、相关 DPR2 **25/25**、
Shared Core **5/5**。完整 DPR1 保留原有 Save As、全屏独立验收及 5 条已知类型 Qt 委托 warning。
原版初次坐标和退出失败、自动化撤销时序和 Match Case 用例状态遗留均留档。
仅测试修复 `7dafd60`，应用与 worker 二进制哈希与 `0348076` 相同。精确证据见 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/exact-0348076/verification.json`。
[官方 Find 控制器](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/source/tbxctrls/tbunosearchcontrollers.cxx#L115)、
[原版对话框资源](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/uiconfig/ui/findreplacedialog.ui#L859)、
[原版简体中文目录](https://github.com/LibreOffice/translations/blob/libreoffice-25.8.3.2/source/zh-CN/svx/messages.po)。

### Find 窄窗口结果反馈（2026-11-21）

`c977ea2` 将既有结果提示移出控件的横向裁剪范围。空间充足时继续同行；窄窗口在控件下方显示，
较长提示保留完整 Accessible 名称及悬浮全文。使用同一私有 Wayland、同一 800×770 窗口和 ODT，
键盘从查询框到 Find All，前后均选中四处并将焦点还给查询框。提示原位于窗口外 x=949；修复后从
x=8 显示完整文字，文件字节不变。

DPR1/DPR2 相关用例各 **27/27**、Shared Core **5/5**；包括桌面同行、800 px 平板、390 px
中文只读无匹配提示及相邻替换路径。改动限于 Find 组件和对应测试，当前完整注册 CTest **NOT RUN**。
本轮保留失败的宽度校准、旧版几何断言与前后生产 PNG。证据 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/exact-c977ea2/verification.json`。

### Contextual Table toolbar — bounded v1（2026-11-21）

固定 Writer 25.8.3.2 默认在表格内显示状态栏上方的 Table toolbar，离开表格后隐藏。源码 `3e51374` 根据真实原生
单元格上下文显示前三个官方组共九个命令，涵盖插入行列、删除和选择单元格／整表。原版工具栏隐藏的 Select Row／Column
仍可从既有菜单进入。
生产鼠标与独立 ODT 核验 2→3→2→3。键盘用 F6、方向键和 Return，并按实测原版保留工具栏按钮焦点；
Escape 返回正文。只读七个写操作禁用，选择整表与文件不变均有生产证据。简体中文标签来自固定版 WriterCommands 的 Label。
精确验证见 `.local/classic-table-toolbar-reference-UmSwViUY/exact-3e51374/verification.json`。Table 的全部 48 条
源记录及 18 个深浅 Colibre 资产已填写来源。

`14d094e` 将同一底栏接入 800 px 起的正式 Classic 文档区域。固定 25.8.3.2.0 GTK3 参考在测试专用
Wayland 输出 1.6 倍缩放下量得 800 逻辑像素：光标进入单元格时 Table 紧贴状态栏上方，返回正文则收起。
Qt 旧版同宽只显示 Table Contents。修正后实际鼠标点击底栏 Insert Rows Below，保存的 ODT 由两行变三行，
两处原文字仍处于不同单元格，受控源文件未改变。第一次 Ctrl+Home 实际到当前单元格开头，原走查
将此时的底栏消失误记为返回正文。后续实拍以第二次到表格开头、第三次到第 1 页为准；Qt 第一次按键
后的底栏消失及查找暂时失效，保留于 `.local/classic-writer-table-ux/search-export/`。
DPR1/2 各 16/16，含窄窗鼠标、F6/Return、
中英 Accessible 名称、只读、撤销、重做和重开。Shared Core 五项通过。保留两次驱动启动前提错误；
完整 CTest 与 Subjective Visual Acceptance 仍未运行。证据 `.local/classic-writer-table-ux/candidate/verification.json`。

`1684ed7` 从受保护的段落快照中独立出全文查找的可用性。第一次 Ctrl+Home 到当前格开头后，
经核实的原生文字光标可以立即查找，未匹配后可更换关键词继续。选区查找、替换和其它段落操作仍核对
原生段落或精确选区。私有 800 px 生产窗用真实菜单与键盘完成插行、查找未命中、立即重查、替换、保存和直接
导出。独立 ODT 核验保留三行和另一单元格文字，PDF 核验读到 8 页和两段文字。DPR1/2 专项各 12/12。
固定版首次 Ctrl+Home 后保留表格底栏。`1684ed7` 当时仍缺独立的底栏显示依据。定位、失败与前后图在
`.local/classic-writer-table-ux/search-export/caret-final/production-verification.json`。

`acc8948` 让底栏也读取原生 Select Table 命令的观察状态。Writer 25.8.3.2 在表格 shell 内提供该命令，
Qt 用它保持底栏显示，具体按钮仍依赖已验证的单元格上下文。私有生产窗确认第一次 Ctrl+Home 后底栏留在
B1，写入按钮在单元格待证实时禁用。正文与删表后收起，跨文档切换清除旧观察。ODT 独立确认保存行数
3→2→3→0→3，只读文件字节不变。DPR1/2 各 23/23，相关注册项 15/15，Shared Core 五项通过。
本次验证范围为表格栏显示和该命令的观察状态，完整注册 CTest 按 `1684ed7` 另外保留。已知 Qt 委托
和计时器警告原样保留。证据 `.local/classic-writer-table-ux/search-export/dock-state-followup/verification.json`。

`ff5a00e` 加入原 View > Toolbars > Table。与固定版对照，正文中可手动显示，进入表格后离开时收起，在表格内手动
隐藏后重新进入仍保持隐藏。菜单勾选来自真实底栏，隐藏后画布收回其空间。生产鼠标与 ODT 字节不变量通过；
两档 DPR 验证键盘、只读禁用、中文可访问名称及焦点归还。Qt 的 Linux 无障碍层在本次走查中可读取勾选状态，
没有报告 CHECKABLE 标志；Qt Test 独立验证本地 QAccessible。原观察失败及固定版首轮超时已保留。
证据见 `.local/classic-table-toolbar-reference-UmSwViUY/exact-ff5a00e/verification.json`。跨启动偏好、其余命令组和完整 Classic 继续 PARTIAL。

`3e81a4d` 让固定版 Split Cells 和 Table Properties 按原始相对顺序进入底栏，沿用已有 typed 对话框。
深浅 Colibre 资产和简体中文 Label 来自固定版，Merge Cells 和其它未验证动作仍保留原状态。
实际生产鼠标、取消、保存和独立 ODT 验证增加一个单元格及清除目标格边框，撤销分别恢复原始数据。
两档 DPR 验证菜单与底栏、F6／Return、对话框焦点和只读。撤销后同格不触发原生重读的 P2 原样保留。
精确记录见 `.local/classic-table-toolbar-reference-UmSwViUY/exact-3e81a4d/verification.json`。

### Classic viewport zoom bounded v1（2026-10-26）

source `52daa51eabfe876b7a2bab56c47dd9a21cb2d0ea` 依据 Writer 25.8.3.2
`menubar.xml` 和 `statusbar.xml` 闭合了官方 `View > Zoom` 中 50% / 75% / 100% /
150% / 200% / Page Width 的 viewport-only action，以及状态栏官方 130 logical px
`.uno:ZoomSlider` 槽位的 minus / slider / plus / percentage。命令保留官方顺序，
使用当前 document epoch guard，readonly 也可使用，操作后恢复文档焦点；它们不通过
raw UNO，也不改变 dirty/history。固定比例行以实际 viewport zoom 提供 checked
和 Accessible checkable 状态。Zoom 子菜单使用内容高度，不再显示内部开发 footer；原长
菜单的滚动契约仍保留。

exact-source DPR1 / DPR2 受影响与相邻流程各 **3/3 PASS**、各 6 PNG、
`qmlWarnings=[]`；Shared Core Smoke **11/11**。registered strong gate 排除且仅排除
Human-gated native Fcitx 后 **34/35 suites PASS**，唯一失败是已登记 Qt Quick Save As
post-Ready picker；Design Lab 为 **194/195**。证据位于 ignored
`.local/classic-viewport-zoom/`，包含菜单虚拟化、readonly 误解、无文档像素、过早捕获和
toolbar resize 跨用例污染的负证据，后来的 PASS 没有覆盖它们。native Fcitx **NOT RUN**。

该 source 当时的 Entire Page、Optimal View 和官方 Zoom dialog 仍 disabled / not implemented；
后续实现见下方 `Classic status Zoom dialog` 与 `Classic Whole Page / Optimal zoom` checkpoint。
该 bounded v1 本身不扩大为完整 status bar、完整 View 命令、完整 Classic 或 Writer 完成。

### Classic status Zoom dialog bounded v1（2026-11-03）

source `35291819eba500b9e73c975bcd09d5c98ade2b7f` 依据 Writer 25.8.3.2
[`zoomdialog.ui`](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/cui/uiconfig/ui/zoomdialog.ui)、
[`zoom.cxx`](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/cui/source/dialogs/zoom.cxx) 与
[`zoomctrl.cxx`](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/source/stbctrls/zoomctrl.cxx)
让状态栏百分比和原 `View > Zoom` 的 `.uno:Zoom` 条目打开同一个 Zoom & View Layout 对话框。
该 source 当时真实可用的 zoom 是 Page Width、100% 和 Custom 25–300%；View Layout 复用既有 typed
`document.viewLayout` contract，支持 Automatic、Single Page 和固定两页 Book。后续 Whole Page / Optimal
实现见下一节；任意 Columns 继续保持可见 disabled，不猜测未实现语义。readonly 可使用；document epoch/session 丢失会关闭，
布局 mutation 成功后才应用 zoom；所有操作保持 dirty/history 不变。mouse、keyboard、focus、Accessible 和
`en/zh_CN` runtime translation 均走正式生产组件。

首次 exact registered gate 在 product source `c7b065a` 排除且仅排除 Human-gated native Fcitx 后为
**35/36 suites PASS**；唯一失败 suite 是 Design Lab，其中包含既有 Save As picker 和两个随后复现并修复的
共享 menu lifecycle/异步 delegate 问题。该负证据保留，不能把后继专项 PASS 冒充同一次完整 CTest PASS。
最终 exact source `3529181` 的 qualified Design Lab 排除且仅排除既有 Save As picker 后为
**207/207 PASS，1 SKIP**，`qmlWarnings=[]`；DPR2 Zoom 专项 **3/3 PASS**、七张实际 PNG 且
`actualDpr=2`，桌面与 390×760 phone 均无观察到的裁剪或遮挡。证据位于 ignored
`.local/zoom-dialog-task/exact-3529181-qualified/` 与
`.local/zoom-dialog-task/exact-3529181-dpr2/`。native Fcitx **NOT RUN / HUMAN-GATED**，host
zero-interference **NOT VERIFIED**。完整 status bar、完整 Zoom parity 与 Human/固定 Reviewer 视觉验收继续
**PARTIAL / REVIEW_PENDING**。

### Classic Whole Page / Optimal zoom bounded v1（2026-11-18）

产品 source `054e7f458e273a09b25d716c1658f41cfe4a67e4` 让官方 `.uno:ZoomPage`
不经 raw UNO，而是使用当前 physical page 的权威 extent 计算 viewport width/height fit，移动到当前页并
同时居中；产品 source `0ad74c2eedd2b806fecd30f7216517e589c80d00` 又让官方
`.uno:ZoomOptimal` 从同一 current-page extent 及 horizontal ruler 的 `leftOffset / margin1 /
margin2 / pageWidth` 推导当前文字区域宽度，只在这些 native 几何完整、自洽时启用。两者均复用现有
viewport zoom/scroll 状态，不修改 Writer 内容、dirty 或 Undo/Redo；无权威几何时 fail closed，不能沿用
前一文档或从页面像素猜测文字区域。

生产 `View > Zoom` 菜单与状态栏 `Zoom & View Layout` 对话框都连接到同一 typed application action。
鼠标菜单、键盘 Whole Page、dialog radio/OK、focus restore 和 Accessible name/description 已覆盖；
readonly 文档仍可使用 page-geometry-only Whole Page，而本次 pinned read-only LOK view 不发布 ruler state，
因此 Optimal 明确 disabled 且不会复用 writable 文档的旧值。任意 Columns 仍保持可见 disabled。

exact working source 的 Input **3/3 PASS**；生产 workflow DPR1 / DPR2 各 **3/3 PASS**；相邻 Design Lab
Zoom workflow **3/3 PASS**；Shared Core Smoke **11/11 PASS**。DPR1 evidence 位于
`.local/isolated-gui/optimal-zoom-dpr1-exact/20261118-002136-5c47aea39f/`，DPR2 位于
`.local/isolated-gui/optimal-zoom-dpr2-exact/20261118-002154-e8e8d17cca/`；实际查看的
`classic-zoom-optimal-applied.png` 显示文字区域横向适配，未观察到正文裁剪或 Sidebar 遮挡。
首次错误期待官方 Accessible label 为 `Optimal View`、以及错误要求 readonly ruler state 的失败证据
均保留，后继 PASS 不覆盖它们。native Fcitx **NOT RUN / HUMAN-GATED**；host zero-interference
**NOT VERIFIED**；完整 Classic/Human/Reviewer 视觉验收继续 **PARTIAL / REVIEW_DEFERRED**。

### Bullets and Numbering dialog preflight（2026-11-03）

Writer 25.8.3.2 的官方 Format 菜单把 `.uno:OutlineBullet` 连接到
`BulletsAndNumberingDialog`；精确版本的 `txtnum.cxx` / `swriter.sdi` 表明 writable list context 会复用
同一原生 handler，OK 应用、Remove 移除、Cancel 不应修改文档。受控 `mixed script formatting.odt`
中的真实 native state 为 enabled，固定 public LOK 能打开原生六页对话框（Unordered、Ordered、Outline、
Image、Position、Customize）；Cancel 后 dirty 与 Undo/Redo 均保持不变。另一个受控 formatting fixture 中
同一命令为 disabled，产品必须尊重该 native availability，不能强制打开。

该预检也暴露两个不能绕过的 blocker。四个 preset 页只向 public JSDIALOG 暴露没有条目 identity 的
`drawingarea`，不能用像素坐标猜选项；而且仅打开再取消对话框就会写入运行时共享
`share/gallery/bullets.sdv`。后者已由 manifest 期望 hash
`65365530165a871772e21962a5d7dda107d8d010f329bf59c878eabc3465bbe4` 与变更后 hash
`b11bb3e78931d10e339748d89ca60269021df5ca963d117d137a0b70b6195103` 证明。被污染文件及逐阶段结果保留在
ignored `.local/bullets-numbering-dialog-preflight-2026-11-03/`；固定 staged runtime 已从另一份通过相同
manifest 的只读证据副本以新 inode 恢复，未覆盖共享 hardlink 上的负证据。

因此 custom list formatting 为 **PARKED / NOT IMPLEMENTED**。**REASON**：preset identity 无稳定语义，
且当前 native dialog 会写共享运行时状态。**ATTEMPTED**：官方 source/SDI/UI、enabled/disabled context、
六页/response/control snapshot、Cancel lifecycle 与运行时 manifest 前后比较。**RESUME WHEN**：运行时
gallery 写入被重定向到 test-owned/profile-owned 路径或得到可验证的不可变行为，并且目标 preset/control
提供稳定语义 action/readback。已有 `.uno:DefaultBullet` / `.uno:DefaultNumbering` 默认列表和 list continuity
工作流不受本结论影响，继续是真实功能。

### Production Classic shell structure（2026-10-22）

source `c8ed3bc1b686b42cbd78f623fce97d0c34cd21c2` 将普通 Writer 中三行非官方 prototype chrome
（品牌/快捷按钮栏、文档标签、Design Lab/Models/Inspector 导航）改为显式 lab shell 所有。默认 Classic
直接从官方 menubar、Standard 与 Formatting toolbars 开始；`--design-lab` 仍完整保留实验入口和原有测试。
这不改变官方条目、Registry、命令状态或 Writer 文档语义。

同一台机器、同一受控 ODT 的 shell 修复删除了 106 个 captured pixels 的非官方顶部占用；但后继审计发现
原 comparison provenance 漏记 KDE output scale `1.25`，不能把 1280×800 X11 与 Qt capture 的 raw pixels
直接称为相同 logical viewport。归一化后官方页宽 `818.4`、Modern `819`，此前“页宽少 204 logical px”
结论失效，文档缩放无需修改。官方 page center 相对 viewport 为 `-30.8` logical px、Modern 为 `-0.5`，这才是
collapsed Sidebar strip / canvas allocation 的有效后继证据；归一化页顶还保留约 `14.8` logical px 差距。
exact registered CTest **34/35**，唯一失败为已登记 Save As
picker；DPR1 完整 **185/186** 同一失败，DPR2 正确环境且只排除该项为 **185/185**、801 captures、
`qmlWarnings=[]`。raw pixel equality 仍不作为跨 toolkit 验收，Reviewer/Human visual acceptance 为
**REVIEW_PENDING**。

### Collapsed Sidebar rail（2026-10-23）

source `b8c0034dff882537bc677f2a7b721a13138c1157` 从官方 25.8.3.2
`officecfg/registry/data/org/openoffice/Office/UI/Sidebar.xcu` 提取默认 deck order/title，并从同 runtime 的
Colibre light/dark zip 固定十个 Sidebar SVG identity/hash。desktop Classic 在 collapsed/expanded 两种状态都
保留 60 logical px rail；Properties、Styles、Manage Changes 复用现有真实 panel deck，mouse、Space 与
Escape 可打开/折叠，焦点和 Accessible state 可观察。Gallery、Page、Style Inspector、
Accessibility Check、Find 与 Sidebar settings 没有足够真实功能契约，因此仍 disabled 并明确标记
not implemented。phone/tablet 与 Modern/MD3 layout 不消费该 Classic rail。

exact-source targeted **3/3**、资源 generator/hash **4/4**、Shared Core Smoke **11/11**。相同产品实现的
完整 Design Lab **186/187**，唯一失败为独立长期 PARKED 的 Save As picker；两条既有
`DelegateModel::cancel` 与 cleanup warning 继续保留。实际截图显示 collapsed canvas 1220 px，Styles
expanded 时 panel 260 px + rail 60 px、canvas 960 px。该结果只闭合 rail 的结构/身份/基本交互；完整
Sidebar deck 功能、optional vertical ruler、interactive horizontal ruler、跨 toolkit pixel fidelity 与
Reviewer/Human 视觉验收仍 **PARTIAL / REVIEW_PENDING**。horizontal ruler 的 read-only visible v1 已由下方
后继 checkpoint 闭合。官方配置和受控截图证明 vertical ruler 默认关闭；native callback preflight 只保留为
future capability 证据。下一 READY 按可见 toolbar overflow 差距排序，不以 rail、水平标尺或 callback
局部 PASS 扩大成完整 Sidebar、Rulers 或 Classic 完成。

### Content-sized collapsed Sidebar rail successor（2026-11-02）

source `344998e3eb2d253e97937ec776d69617d832850d` 修正上述历史实现中没有官方根据的
60 logical px 固定宽度。Writer 25.8.3.2 `TabBar.cxx` 使用垂直 toolbar preferred size，
`tabbarcontents.ui` 又在内层箱子上定义 2 px border。Qt rail 因此保留已有 Compact / Standard /
Touch 按钮尺寸，只把列宽收敛为 `buttonSize + 4`，即 38 / 44 / 56 logical px。该后继
不依赖旧固定 60 px 几何，也没有因 toolkit 原始像素差异而放大按钮目标。

exact DPR1 / DPR2 相关矩阵各 **6/6 PASS**：包含 collapsed/expanded、Styles/Comments/Properties、
1024 desktop boundary、View > Sidebar mouse/keyboard/check/focus 和 View status/ruler 邻接路径。
Shared Core Smoke **11/11 PASS**，app/QML cache build 与 privacy guard PASS。中间 44 px Compact 方案
因缺少足够 logical-scale 证据被放弃；菜单虚拟化、过早 scene coordinate 和 responsive 状态失败
保留在 ignored evidence。该 PASS 只闭合 rail allocation，完整 deck 功能、官方 `View > Sidebar`
的全部 show/hide 语义、跨 toolkit pixel parity 及 Human/Reviewer 验收继续 **PARTIAL /
REVIEW_PENDING**。

### Official View / Styles > Styles entries bounded v1（2026-11-03）

source `9e555611e9b1d12a7c50158feaf8b0d622fdc0c9` 把官方 25.8.3.2
`View > Styles`（`.uno:ViewSidebarStyles`）从 disabled reference entry 连接到既有真实 Styles deck。
它与 rail 的 `StyleListDeck` 共享同一 paragraph-style catalogue、apply/New/Delete 边界；menu action 只选择
deck 并展开 Sidebar，不发送 guessed UNO，也不改变 document epoch、dirty 或 history。mouse、Return、
Accessible name、deck/rail checked 与真实 list 可见性均由生产 QML 用例覆盖。

targeted **4/4**，相邻 Styles/rail/Navigator **7/7**。exact application source 的 registered CTest
**34/35 suites**，首轮 Design Lab 还保留 narrow→wide menu rebuild 的两个异步等待失败和既有 Save As
失败。仅测试后继 `97cc6e9` 增加真实 menu 可见等待后，完整 DPR1/DPR2 各 **190/191**、各 813 captures、
`qmlWarnings=[]`，唯一失败恢复为既有 Save As fingerprint。该结果不宣称完整 Style manager、窄屏 parity、
`.uno:Sidebar` toggle 或 Human/Reviewer visual acceptance；它们继续 **PARTIAL / REVIEW_PENDING**。

source `3dfee83a2e36791dc1862c848a279d8bc116b25d` 又把官方 Styles 菜单末项
`.uno:DesignerDialog` 连接到同一 deck。固定 25.8.3.2 `GenericCommands.xcu` 明确将它描述为
`Show the Styles Sidebar`，而 `viewfrm.cxx` 的 `SID_STYLE_DESIGNER` handler 显示 Sidebar 后选择
`StyleListPanel`；Qt 因而复用既有 typed Styles deck，不发送 guessed UNO，也不修改官方顺序或隐藏的
Formatting occurrence。exact-source DPR1 / DPR2 的 View 与 Styles 两个入口 mouse/keyboard 各 **4/4 PASS**，
真实 Styles workflow **3/3 PASS**、Shared Core Smoke **11/11 PASS**、`qmlWarnings=[]`。首次工作树运行因
顶层菜单 stale scene coordinate 与虚拟化 delegate 定位失败 **0/4**，负证据保留；修正测试后才形成上述
checkpoint。完整 Style manager、其它四个 family、Human/Reviewer 视觉验收继续 **PARTIAL / REVIEW_PENDING**。

### Official View > Sidebar toggle bounded v1（2026-10-26）

source `0c24f4eb1f0bb0cf25e9cf64928a195b68122c62` 将官方
`View > Sidebar`（`.uno:Sidebar`）连接到 desktop expanded/collapsed state，并与 Styles/Navigator
deck 直达动作保持分离。它保留当前 deck；菜单 checked、Accessible checkable/checked、mouse/Return、
焦点恢复、panel/rail/canvas geometry 与 document epoch/dirty 不变均由生产 QML 覆盖。phone/tablet
没有 desktop rail/panel，入口保持 disabled；没有 guessed UNO、fixture selection 或第二套状态源。

首轮 mouse 负例证明虚拟菜单条目未滚入 viewport 时不能把 delegate identity 当作可点击证据；修复后
targeted **4/4**、相邻 Styles/rail/Navigator **8/8**。exact-source 完整 Design Lab **192/193**、
819 captures、零 QML warning；唯一失败仍为长期 PARKED 的 Qt Quick Save As picker。
compiled production smoke **PASS**，DPR2 代表路径 **4/4**、6 captures、零 QML warning。
所有截图都来自 test-owned offscreen 会话，没有触及宿主窗口、session bus 或 Fcitx。

该 checkpoint 后继 source `c1a9a59` 已移除截图中暴露的 `SIDEBAR · REFERENCE`、重复 deck buttons 与
实现说明；具体 titlebar/close/Comments rail 证据见下一节。完整 deck-specific toolbar、其它 deck、窄屏
parity 和 Human/Reviewer 视觉验收继续 **PARTIAL / REVIEW_PENDING**。

### Complete Sidebar visibility semantics successor（2026-11-02）

source `cbfcd69483054797e2aba7d937c962dc013bbb02` 修正上述 v1 把 `.uno:Sidebar`
误当作 deck expanded/collapsed 的历史实现。Writer 25.8.3.2 `SfxViewFrame::ChildWindowExecute`
切换完整 `SID_SIDEBAR` child window，`ChildWindowState` 的 checked 值来自 `HasChildWindow()`；
`SID_SIDEBAR_DECK` 另有独立 ShowDeck 路径。Qt 现在同样分离完整 Sidebar visibility 与当前 deck
expanded state：默认 collapsed rail 存在时 View 项 checked；关闭同时隐藏 rail/deck 并把 1280 px
canvas 从 1242/982 恢复到 1280；重新显示会保留 deck identity 与展开状态。Styles/Navigator 直达入口
仍会显示 Sidebar 并展开目标 deck。document epoch、dirty/history 与 native command state不变。

exact DPR1 / DPR2 相关矩阵各 **9/9 PASS**、各 21 captures、`qmlWarnings=[]`，包含 mouse/keyboard、
Accessible checked、hidden/collapsed/expanded geometry、Styles、Navigator 与相邻 View 工作流；Shared Core
Smoke **11/11 PASS**。缺少 runtime identity 的工作树打开超时、旧函数名拒绝和 private-KWin Full Screen
Exit 点击邻接失败均保留；后者没有改变 Sidebar 进入 Full Screen 后正确隐藏的断言，但完整 Full Screen
synthetic click closure 仍 **DEFERRED**。完整 settings/decks、跨 toolkit pixel parity 与 Human/Reviewer
验收继续 **PARTIAL / REVIEW_PENDING**。

### Classic 桌面 Sidebar 边缘手势（2026-11-21）

私有 1280×820 生产窗口的右边缘拖动原会打开覆盖正文的 Properties 抽屉，同时留下桌面 rail。
`e3a4fd0` 按现有桌面 sidebar 可用性限制抽屉交互。相同桌面拖动不再遮挡正文，原 rail 按钮仍打开
固定 Properties 面板；800×770 的原抽屉手势保留。通过装饰栏实际最大化时旧抽屉关闭，Ctrl+F
聚焦查询框并选中真实文档匹配。三段生产走查的受控 ODT 字节未变。

相关 DPR1/DPR2 各 **14/14**、Shared Core **5/5**。保留原版应用的误触截图和首轮测试顺序的
失败。完整 CTest 此次 **NOT RUN**，前一跨层强门禁单独留档。精确证据 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/exact-e3a4fd0/verification.json`。
[Qt Quick Controls Drawer](https://doc.qt.io/qt-6/qml-qtquick-controls-drawer.html#interactive-prop)。

### Classic 窄窗 View > Sidebar（2026-11-21）

固定 Writer 25.8.3.2 在 853 逻辑像素宽的实际窗口仍启用 View > Sidebar，Ctrl+F5 切换原菜单勾选。
旧 Qt 800×770 生产窗口同一菜单项禁用。源码 `96dcbdd` 复用现有响应式 Properties 抽屉提供该入口；
实际生产菜单点击和 Ctrl+F5 可打开，Ctrl+F5 与标题关闭操作归还 Writer 正文焦点，ODT 字节不变。
桌面 dock 的菜单焦点按原路径处理，实际最大化后也能继续查找正文。

两档 DPR 各 **15/15**、Shared Core **5/5**、私有生产证据 **2/2**。首次桌面焦点回归、早期关闭将焦点
归还 View、以及 DPR2 完成后外层 SIGTERM 留档。只补齐未启动的阶段。窄窗使用 Qt 响应式抽屉，完整
原版 Sidebar 布局仍 **PARTIAL**。完整 CTest 此次 **NOT RUN**。精确证据 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/exact-96dcbdd/verification.json`。

### Classic 800 px 横向标尺（2026-11-21）

固定 Writer 25.8.3.2 与 Qt 私有生产窗口同为 800 逻辑像素宽、100% 缩放，原版默认显示水平标尺。
`17b2121` 将只读水平标尺和原 View > Rulers > Rulers 勾选接到此宽度的 Classic 正文。生产鼠标切换按
22 px 移动正文顶部，宽度、缩放和 ODT 字节保持不变，焦点回到正文。竖标尺、Sidebar 和滚动条沿用各自边界。

`dd61eb1` 修复相邻测试窗口激活和 Drawer 委托退出等待，应用与 helper 哈希一致。DPR1/DPR2 各
**12/12**、Shared Core **5/5**、实际生产 **2/2**。保留首次失败和全禁用 Scrollbars 子菜单无法
用 Escape 关闭的独立观察。完整 CTest 和 native Fcitx **NOT RUN**，标尺拖动与完整窄窗对照仍 **PARTIAL**。
精确证据 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-17b2121/verification.json`。

### Classic 窄窗横向滚动（2026-11-21）

固定版 Writer 在 800 逻辑像素宽和 100% 缩放下，普通鼠标拖动横向滚动条可查看右页缘。`f63ac98`
在 Classic 800 px 正文横向溢出时沿用同一滚动行为和原 View > Scrollbars > Horizontal Scroll Bar 菜单。
生产 Qt 的受控段落横移 86 px，隐藏滚动条还给正文 14 px 高度，恢复后几何复原。焦点回到正文，水平标尺
与页面同向移动，缩放和 ODT 字节不变。竖向滚动条控制仍按桌面边界。

应用 `f63ac98`、测试 `1959f93`，相关两档 DPR 各 **12/12**、Shared Core **5/5**、私有生产 **1/1**。
原测试 teardown 警告和缺少滚动条的负证据保留。鼠标点击展开时，原版可用 Escape 关闭整组菜单，Qt 中
Escape 后子菜单仍显示，需点到菜单外，后续单独修正。完整 CTest 和 native Fcitx **NOT RUN**。
精确证据 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-scrollbar-f63ac98/verification.json`。

### Classic Escape 后悬停重开（2026-11-21）

旧 Qt 在 800 px 的 View > Scrollbars 展开后，Escape 确实先关闭子菜单，静止鼠标随后触发了同一项悬停并重开。
`1356203` 按子菜单内的实际指针位置抑制这次重开，鼠标离开再进入时仍正常展开。真实生产验证两次 Escape
逐层退出，横移到可见 File 菜单仍可切换，ODT 字节不变。固定版鼠标操作一次 Escape 关闭整组菜单的差异保留。

测试版本 `bf38962` 显式初始化独立的桌面 File 场景。DPR1/DPR2 各 **12/12**，Shared Core **5/5**，
私有生产 **1/1**。早期定时、宽屏悬停回归、被弹层覆盖的鼠标目标和启动测试前置状态均留档。
完整 CTest 和 native Fcitx **NOT RUN**。
精确证据 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-escape-1356203/verification.json`。

### Classic 窄窗竖向滚动（2026-11-21）

同一八页 ODT 在固定 Writer 25.8.3.2 的 800 px 私有窗口可以拖动竖向滚动。Qt 原菜单项已存在但禁用。
`6efd6e3` 让 800 px Classic 正文使用原竖向滚动条。首版挡住侧栏边缘拖动，最终保留 14 px 滚动条
和本机实际 10 px Drawer 手势区。生产鼠标从首页拖到可见第 7 页，菜单隐藏／恢复时正文宽度 776↔800，
横向标尺、100% 缩放、焦点归还和文件字节均验证。相同窗口真实拖动右缘仍可打开 Sidebar。

两档 DPR 各 **12/12**、Shared Core **5/5**、私有生产 **1/1**。保留起初的手势失败，以及滚到后续正文页
时状态栏仍显示第 1 页的独立负证据。官方显示逻辑按可见页范围。完整 CTest 和 native Fcitx **NOT RUN**。
精确证据 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-vertical-6efd6e3/verification.json`。
[Writer 页码状态源码](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/uiview/view2.cxx#L1673-L1700)，[Qt Drawer 手势区](https://doc.qt.io/qt-6/qml-qtquick-controls-drawer.html#dragMargin-prop)。

### Classic 窄窗 Styles（2026-11-21）

固定 Writer 25.8.3.2 在 800 逻辑像素用 F11 开关 Styles。旧 Qt 的 View 入口虽然启用，点击与 F11 均
没有显示样式。应用 `0e5d76a` 把原 View 和 Styles 菜单与作用域内的 F11 接到实际窄窗抽屉，原桌面
dock 路径仍执行。可写文档用鼠标选择、Return 套用 Heading 1，再用实际保存及 Undo/Redo，独立 ODT
核验一级标题→段落→一级标题，重开后原生选中样式一致。只读实测可从 Properties 切到 Styles，尝试应用后
选中信息、可见正文和文件字节均保持；关闭归还正文焦点。

测试 harness `b103435` 处理 Qt 窗口隐藏后仍在创建的委托，并在同一诊断再次出现时失败。DPR1/DPR2
各 **16/16**、Shared Core **5/5**、生产 **2/2**、私有 Wayland 全屏 **3/3**。原 teardown 警告和
首次只读样本预期错误留档。完整 CTest、native Fcitx **NOT RUN**。样式 deck 的 VCL 布局仍 **PARTIAL**。
精确证据 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-styles-0e5d76a/verification.json`。

### Classic 窄窗折叠 Sidebar（2026-11-21）

固定 Writer 25.8.3.2 在 800 px 仍有默认折叠图标条，可用鼠标打开 Properties、切换 Styles，用 Ctrl+F5
关闭并恢复整条侧栏；旧 Qt 同宽只提供抽屉入口。`cff7303` 在 800 px 显示既有图标条并连接真实 deck。
鼠标、View 勾选、Ctrl+F5、Shift+F6 和 Ctrl+F6 实测通过，正文宽度 738→776→738 px，ODT 字节不变。
保留独立的滚动条和右缘手势操作区。760 px 验证原菜单仍打开抽屉。窄窗展开仍用抽屉，固定版用停靠 deck，
可见图标、选项与展开后的交互布局整体仍 **PARTIAL**。

两档 DPR 各 **17/17**、Shared Core **5/5**、私有生产 **1/1**；完整 CTest 与 native Fcitx **NOT RUN**。
精确证据 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-rail-cff7303/verification.json`。

### Classic 只读 Formatting 工具栏（2026-11-21）

同一只读 ODT 在固定 Writer 25.8.3.2 的 800 px 窗口默认只显示 Standard。View > Toolbars 的
Formatting 项启用且未勾选，鼠标可手动显示禁用的字体、字号、段落样式。退出重开同一私有 profile
又默认隐藏。旧 Qt 默认显示三项禁用选择器，新增渲染回归先失败。`5ae4f4f` 修正有效显隐状态，
单个只读文档内可切换，重开重置，保留独立的可写显隐偏好。实际 800 px 生产操作核验菜单勾选、
只读控件禁用、正文焦点、32 px 高度变化及 ODT 字节不变。测试保留只读不可分发及撤销／重做不变断言。

两档 DPR 各 **9/9**、Shared Core **5/5**、私有生产 **1/1**。完整 CTest 与 native Fcitx **NOT RUN**。
本切片只覆盖 Formatting 显隐；原版标题和只读标尺布局差异仍在。首次原版菜单点击坐标误差留档。
精确证据 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-readonly-format-5ae4f4f/verification.json`。

### Classic Writer 只读窗口标题（2026-11-21）

固定版 Writer 的标题结合文档标题和只读状态。旧 Qt 在底部显示 Read-only Writer，隐藏状态栏时
显式提示随之消失。`b32810a` 用当前可用文档状态给原生标题增加只读标记。800 px 私有生产实测
View 隐藏状态栏、Close、从只读状态切到新可写文档，标题正确更新，文件字节不变。
两档 DPR 的英文／简中分别 **3/3**，Shared Core **5/5**、私有生产 **1/1**。此前合并用例的 Qt
teardown 警告继续作为失败证据保存。完整 CTest、native Fcitx **NOT RUN**。
精确证据 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-readonly-title-b32810a/verification.json`。
[固定版标题来源](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/doc/sfxbasemodel.cxx#L4092-L4100)。

### LibreOfficeKit-compatible Sidebar Settings menu bounded v1（2026-11-02）

source `4848b691b58fdba97ea73a5581480ab06a7a1c03` 依据 Writer 25.8.3.2
`sfx2/source/sidebar/TabBar.cxx` 的 `UpdateMenus()`、`SidebarController.cxx` 与
`tabbarcontents.ui`，连接 rail 顶部原来 disabled 的 Sidebar Settings 入口。菜单保留动态 deck 列表、
separator 和 Close Sidebar；production 已有真实 deck 的项目可选择并展开，不完整 deck 仍可见 disabled。
同版本 LOK 分支隐藏 Dock/Undock 与 Customization，因此 Qt 没有凭空加入这两个 toolkit-specific 动作。
Close Sidebar 复用上一 checkpoint 的完整 child-window visibility 语义，选择 deck 与关闭后都恢复文档焦点。

首次 targeted PASS 因旧截图环境变量没有生成 PNG，不能作为视觉证据；改用当前 manifest 后实际 PNG
暴露 popup 首次打开落在窗口左上角。两个 `x/y + open()` 尝试及一次 lazy Overlay parent 首开失败均
保留为负证据。最终用 settings button 的 scene 坐标调用 `Menu.popup(point)`，DPR1 / DPR2 的首次 mouse
与 keyboard 打开都稳定位于右侧 rail 左边，文字无裁剪。exact-source 相关矩阵各 **11/11 PASS**、各
25 captures、`qmlWarnings=[]`，覆盖 available/disabled deck、LOK 隐藏项、Escape、focus、Accessible、
`en/zh_CN` 运行时重译、Navigator 选择、Close Sidebar 与 canvas 宽度回收；Shared Core Smoke
**11/11 PASS**。document epoch、dirty/history 和 native command state 不变。

完整 deck 内容、Dock/Undock、Customization、跨 toolkit pixel parity 与 Human/固定 Reviewer 主观验收
继续 **PARTIAL / REVIEW_PENDING**；这些未实现项没有被本有界菜单冒充完成。

### Official expanded Sidebar deck chrome bounded v1（2026-10-26）

source `c1a9a598d297c79bb3eddf087a769abb71ac0e5a` 依据 pinned 25.8.3.2 `Sidebar.xcu`、
`sfx/uiconfig/ui/deck.ui` 和同版本 Colibre 资源，让 expanded desktop Sidebar 只保留一个 deck titlebar、
official deck title 与 close action。Properties、Styles、Navigator、Comments、Manage Changes 共用该结构；
Comments 取得 official `CommentsDeck` icon 和真实 rail 入口。关闭后焦点返回当前 rail button；title、close
Accessible text 与运行时 `en/zh_CN` 一起重译。命令顺序、Registry、document epoch、dirty/history 与现有
真实 deck 功能没有改变。

实际 PNG 审查在较早 targeted PASS 后发现 Properties titlebar 和 B/I 控件被垂直居中；该负证据保留于
`.local/classic-sidebar-titlebar/targeted-3/`，修复后截图位于 `targeted-5/`。最终 targeted/adjacent
**8/8**；exact-source Design Lab **192/193**、821 captures、`qmlWarnings=[]`，唯一失败为既有 Qt Quick
Save As picker；DPR2 受影响/相邻路径 **8/8**、26 captures、`qmlWarnings=[]`；Shared Core Smoke
**11/11**。所有 GUI 证据来自 test-owned offscreen session，未捕获或
控制宿主活动窗口，也未启动或连接 Fcitx。Styles family selectors 仍显示 `·` 占位，是下一项需由官方资源
核实的可见差距；完整 Sidebar、Classic 与 Human/Reviewer 视觉验收继续 **PARTIAL / REVIEW_PENDING**。

### Official Styles identities + Properties basic workflow bounded v1（2026-10-26）

source `c2cb070` 使用 pinned LibreOffice 25.8.3.2 Colibre 资源替换 Styles deck 的五个 `·` 占位，保留
Paragraph、Character、Frame、Page、List、Table 的官方 family 顺序。只有已经拥有 live catalogue、apply、
New/Delete 契约的 Paragraph family 保持 enabled；其它 family 只有正式 identity，继续 disabled，没有把图标
改善扩大成 Style 功能完成。

source `c8a1deb` 又依据同版本 `Sidebar.xcu` 的 `TextPropertyPanel`（Character，order 120）与
`ParaPropertyPanel`（Paragraph，order 200）建立 Properties basic slice。Character 只复用已验证的 font
family/size、Bold/Italic/Underline/Strikethrough；Paragraph 只复用四种 alignment、Bullets/Numbering。
所有 value/enabled/checked state 与 dispatch 都来自现有 Registry/typed API；没有修改官方顺序、猜测 UNO
参数或用 fixture 冒充 current-document state。

真实受控 Writer workflow 覆盖 mouse Bold、keyboard Center、typed `18.5 pt`、native state 同步、焦点恢复、
dirty、save/reopen、readonly/no-dispatch、Accessible state，以及两种 skin × 三种 density × light/dark 与
运行时 `en/zh_CN`。首次 DPR2 PNG 审查发现语言/密度切换后 paragraph-style editor 虽保留 authoritative
value，水平滚动位置却把可见文字移出边界；负证据保留于
`.local/classic-properties-sidebar/exact-c8a1deb-dpr2/`。source `77115f4` 在 unfocused restore/retranslation
后复位 cursor/selection；exact-source DPR1/DPR2 受影响及相邻路径各 **5/5**、`qmlWarnings=[]`，Shared Core
Smoke **11/11**。registered non-native gate 的 `image-wrap` 120 秒旧 watchdog failure 也作为负证据保留；
validation-only source `2b943c6` 将与真实 121.247 秒 suite runtime 相容的 deadline 调到 180/210 秒后
注册复跑 **2/2 PASS**，未放宽内容断言。

这只闭合已有能力在 Properties 的普通 basic workflow，以及 Styles family 的官方可辨认 identity。完整
Properties controls/contextual panels、其它 Style families、窄屏 drawer、native Fcitx、Human/固定 Reviewer
视觉验收继续 **PARTIAL / NOT RUN / REVIEW_PENDING**。`command-coverage.csv` 无需新增能力行，因为本批次
没有增加后端命令，只增加第二个官方 presentation surface。

### Properties Character non-popup direct controls bounded v1（2026-11-18）

fixed tag `libreoffice-25.8.3.2` 的 `svx/uiconfig/ui/sidebartextpanel.ui`
（SHA256 `f9df465240cc268caa6e2004ff1352eda95177e3a470d86286133aa61664076e`）明确给出
SuperScript/SubScript、ResetAttributes 以及 Grow/Shrink 的 Character 面板分组。source `1f152ab` 先把前三个
官方直接控件接入 Properties；source `b67d5e2` 再完成 Grow/Shrink，其 light/dark SVG 与 manifest-bound
Colibre zip 逐字节相等，来源/hash 记录于 `classic-format-icon-sources.json`。所有按钮只复用已经验证的
Registry/native state/typed API，没有新增 raw UNO、猜测 selection state 或文档语义。

exact source `b67d5e2091a2e3fda631f0b8d548f4e1bce2bcd8` 的生产 Properties workflow 在 DPR1 和 DPR2
各 **3/3 PASS**，每次生成 6 张 controlled live-Writer PNG，`qmlWarnings=[]`；DPR1 ready/touch-zh 与
DPR2 ready 已实际查看，未见裁剪、遮挡或错位。交互覆盖 mouse Superscript/Grow、keyboard Subscript/Shrink、
mutual exclusion、Clear Direct Formatting、focus restore、Accessible name/state、readonly/no-dispatch、dirty/history 与
save/reopen；Shared Core Smoke **11/11 PASS**。QML lint 退出 0，仅保留既有 unresolved-type/unqualified warnings。

首个 Shared Core 调用因 output 目录已存在而在运行测试前 fail closed，负证据继续保留；使用新目录的
后继调用通过，没有 retry-until-green 或放宽断言。所有 GUI 运行均使用 test-owned offscreen bus/XDG/HOME/
LibreOffice profile，未启动 compositor 或 Fcitx，也未观察宿主 bus。该 checkpoint 完成时 Font Color 尚未进入
Properties，后继证据见下一节；Highlighting、完整 Properties/Sidebar/Classic、native Fcitx 与 Human/Reviewer
视觉验收继续分别为 **PARTIAL / NOT RUN / REVIEW_DEFERRED**。`command-coverage.csv` 无需新增 capability row，
因为本切片仅新增官方 presentation surface。

### Properties Character Font Color presentation bounded v1（2026-11-18）

product source `b144e107cc0b2cd995213cb8e5756abb8643aa34` 继续依据同一固定
`sidebartextpanel.ui`（SHA256 `f9df465240cc268caa6e2004ff1352eda95177e3a470d86286133aa61664076e`）
在 Character 组的官方位置加入 Font Color。它复用已经闭合的 `writer.fontColor` Registry/native state、
typed mutation 和共享 `LmClassicColorPicker`；新增 `objectNamePrefix` 只隔离 toolbar 与 Sidebar popup/swatches
的 UI identity，不改变官方 palette、command order、enabled/current-color authority 或文档语义。

exact product source 的 Properties workflow 在 DPR1 / DPR2 各 **3/3 PASS**，每次生成 6 张 controlled
live-Writer PNG，`qmlWarnings=[]`；两种 DPR 的 ready/formatted/touch-zh 代表图均已检查，未见裁剪、遮挡或
popup 错位。交互覆盖 mouse palette selection、keyboard selection、focus restore、Accessible name、readonly、
dirty/history 与 save/reopen，Shared Core Smoke **11/11 PASS**。test source
`e8f9bc126b8ec7e04d1217e09559fb48aa17cdf2` 同步 27 项 Formatting manifest（25 个 toolbar + Sidebar-only
Grow/Shrink）并将 Quick Styles Return 绑定到实际打开的 ListView；registered non-native CTest 为 **36/37**，
唯一失败是已登记的 Qt Quick Save As post-Ready picker。exact full Design Lab 为
**219 PASS / 1 同一已知 FAIL / 1 独立 Full Screen SKIP**；一条既有 `DelegateModel::cancel` 与 engine teardown
warning 保留，不因结果通过而隐藏。QML lint 退出 0，只有既有 unresolved-type/unqualified warnings。

所有 GUI 执行均使用 test-owned offscreen bus/XDG/HOME/profile，未启动 compositor 或 Fcitx，结束后 owned
process 全部清理；这不构成 host zero-interference 实测。Character Highlighting 仍因 native mutation 不可靠而
**PARKED**；完整 Character/Properties/Sidebar/Classic、native Fcitx 与 Human/Reviewer 视觉验收继续
**PARTIAL / NOT RUN / REVIEW_DEFERRED**。本切片没有新增后端能力，因此不增加 `command-coverage.csv` 行。

### Character Styles native application bounded v1（2026-11-03）

source `226704eda54e7fca00fd57c606a33b6e4f63f897` 启用生产 Styles deck 中已有的官方 Character family。固定
25.8.3.2 `getCommandValues(.uno:StyleApply)` 返回 live `CharacterStyles` catalogue，typed application path 只接受
精确 catalogue member 并发送 `FamilyName=CharacterStyles`；官方 Writer Core test 使用同一 family contract。公开
`StyleApply` state 继续表示 representative paragraph style，因此 Character rows 不伪造 current/mixed highlight。
Paragraph New/Delete 继续仅属于 Paragraph；Frame、Page、List 和 Table 仍保持可见 disabled。

隔离 native workflow 覆盖 catalogue parsing、writable selection、epoch/context rejection、unknown identity、readonly、native
dirty、Undo/Redo、save/reopen，并由独立 ODF oracle 确认两个 `Strong Emphasis` text span。真实 Classic Sidebar path
覆盖 family switching、Return、double-click、focus restoration、Accessible name/description、runtime `en/zh_CN`
retranslation 与实际 PNG。pre-commit 完整 `writer-formatting` **160/160 PASS**；exact-source strong gate identity 由
[STATE](../agent/STATE.md) 记录。current/mixed Character style identity、style create/delete/edit、filters/previews 及其余四个
family 继续 **PARTIAL / NOT IMPLEMENTED**；完整 Classic 视觉验收继续 **REVIEW_PENDING**。

### Navigator page / bookmark bounded v1（2026-10-26）

source `7fb7504c433ad1111fdf2dffd03fb82d8f0c108e` 把原 `View > Navigator` 和已定源的
Sidebar rail Navigator 按钮连到同一个生产 deck。面板按 Writer 25.8.3.2 `ContentTypeId` 顺序显示
Headings、Tables、Text frames、Images、OLE objects、Bookmarks、Sections、Hyperlinks、
References、Indexes、Comments、Drawing objects、Fields、Footnotes 与 Endnotes。其中只有
physical-page 和 live Bookmarks 是真实功能；其余类别保留官方结构并 disabled，没有用
fixture 或保存后 ODT 解析伪造 current-document catalogue。

page 和 bookmark 都复用现有 typed API、epoch/catalogue generation/ticket guard、readonly 与 helper
lifecycle 契约。实际截图发现原生导航成功但 canvas 仍停留在旧页的 P1 产品缺陷；
`ModernDocumentView` 现对 page/bookmark 结果的精确 caret rectangle 执行显式 reveal，同时让 Find 和
Comment 复用同一个有界 helper。修复前截图保留在
`.local/classic-navigator-v1/readonly-targeted-2/`；修复后 page 1 / readonly page 8 证据位于
`.local/classic-navigator-v1/viewport-fixed/`。

exact-source registered CTest 排除 Human-frozen native Fcitx 后 **34/35 suites**，唯一失败是已登记
Qt Quick Save As post-Ready `selectedFile` 不稳定；Navigator 用例在同一完整 Design Lab 中通过。
DPR2 为 **188/189**、811 captures、`qmlWarnings=[]`，同样只有 Save As 失败；Shared Core
Smoke **11/11**。生产 private-KWin black-box 已真实启动 app 并捕获 Classic/View 菜单，但固定
driver 未能可靠把焦点从 popup Close 移入虚拟列表的 Navigator 行，因此该独立入口走查保留
**PARTIAL**，不冒充全黑盒 PASS。live heading outline 与完整 Navigator 继续 **PARKED/PARTIAL**。

### Table > Size > Distribute Rows Evenly bounded v1 & Distribute Columns / Merge Table Step-a Preflight（2026-12-01）

source `730f3fd0c0ed4167d87d4391c5685dc65cbdfe2f`（28 文件；其后 `464d640a4007e86604b440c15937f2b5f89df818` 仅校准 `CMakeLists.txt` `table-select` 聚合 watchdog `120/150 -> 180/210`，零产品源码改动）在官方 Writer 25.8.3.2 `Table > Size > Distribute Rows Evenly`（`menubar.xml /.uno:TableMenu/.uno:TableAutoFitMenu` order 3）与 Command Palette 启用 `writer.tableDistributeRows`（`.uno:DistributeRows`，`平均分布各行`），同时依据 20 例 Step-a unipoll LOK 实测负证据将 `.uno:DistributeColumns`（`TABLE-024`）与 `.uno:MergeTable`（`TABLE-025`）正式归档为 **`PARKED`**。

- **`writer.tableDistributeRows`（`TABLE-023`）Bounded v1 架构与防线**：严格按架构边界抽取领域所有者 `TableDistributeRowsActions.h`、`TableDistributeRowsWorkerState` 与 `TableDistributeRowsSessionState`；基于 `LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED` 表/行/维度状态与 `TableDistributeRowsWorkerState` 多行选区追踪（覆盖 `SelectTable`、`EntireColumn`、`Shift+navigation`、`Shift+LeftClick`、`S11` 单左键 `count==1 && buttons==1` 指针守卫、跨维度 `rows==tableRows && columns==tableColumns` 与 `clearSelectionTracking()` 防线；`S08b` 行首普通 `Home` 保守清空锚点），并以 Challenge-1 后置条件 `undoAfter == undoBefore + 1 && redoAfter == 0 && receiptSuccess && validUndoBefore (< INT_MAX)` 判定 `applied`（绝不单凭 `FastCall=TRUE` 的 `success=true` 或分发前 `wasModified` 误判，确认 no-op 时恢复分发前 dirty/history 快照而不进入 quarantine；IPC 与 Session 校验 `(unchanged != mutationStarted)` 拒绝全假载体；`reserve()` 顶部停止前序 `deadline`）。`DocumentSession::command()` 与 `LibreOfficeWorker::command()` 双层拦截 raw `.uno:DistributeRows`、`.uno:DistributeColumns` 与 `.uno:MergeTable`；官方 `tableobjectbar.xml` 的 `.uno:OptimizeTable` 下拉容器保持未接通禁用（`test-classic-reference.py::test_table_size_menu_connects_distribute_rows_only`）。独立 ODF 校验脚本 `tests/verify_table_distribute_rows.py` 补齐递归嵌套 `<table:table>`、非直属块级子元素、单元格跨行/重复与未选行原始行高守恒（`--self-test` `O16`–`O19`）。
- **20 例 Step-a unipoll LOK 实证与 `PARKED` 负证据（`.local/classic-table-toolbar-preflight/preflight-evidence.json`，SHA256 `e1f990d5ad259351459592f8a95354b13dfc14d6d8aa39a0a864c05e11f4fa8c`，pinned `8ca8d55c` `SAL_LOK_OPTIONS=unipoll:compact_fonts`）**：
  - `.uno:DistributeRows`（`DR-P1..P6` 8/8 PASS）：`DR-P3a/P3b/P3c/P4` 全表/两行/整列均等行高且 `undoRowHeightMaxTwipDelta = 0.0`、Undo/Redo/重开与基线/已应用 `content.xml` 精确一致；`DR-P1`/`DR-P2` 折叠格与单行无操作不产生 Undo（实证 `FastCall` `success=true` 陷阱）；`DR-P5`/`DR-P6` 只读与受保护格安全拒绝。
  - `.uno:DistributeColumns`（`TABLE-024`，`DC-P1..P5` 7 例 -> **`PARKED`**）：`DC-P2` 单列多行选区（`EntireColumn` `A1+A2`）触发伪 `SwUndoAttrTable`（`UndoCount 0->1`、`ModifiedStatus=true`）并使 Col A/B 永久漂移 `1.01` twip（`1928.02->1927.01`、`5782.03->5783.04`）；`DC-P3a`/`DC-P3b` 撤销后同样存在 `1.01` twip 列宽漂移（`undoneEqualsBaselineSemantic=false`，与既有 Table Properties 自动列宽 1-twip 撤销漂移同源）；`DC-P3c` 相对宽表撤销改写 `style:rel-column-width`（`13107*->1542*`）；且 `GetKitUnoCommandList()`/`getCommandValues` 均缺省。
  - `.uno:MergeTable`（`TABLE-025`，`MT-P1..P5` 5 例 -> **`PARKED`**）：`MT-P4`（三相邻表中段 `bPrev=true && bNext=true`）触发原生同步 VCL 模态 `SwMergeTableDlg`（2 条 `LOK_CALLBACK_WINDOW` `unique_id="MergeTableDialog"`、`jsDialogCallbacks=0`），在 `postUnoCommand()` 内重入 248 次 `pollCb` 直至 5 秒 watchdog 退出（`rc=124`）直接挂死 worker；`MT-P1`/`MT-P2` 虽合并却因缺 `bCallDone` 返回 `success=false` 且单次 Undo 为 `Table2` 注入伪 `<table:table-header-rows>`（`hasHeaderRows=true/headerRowCount=1`，`MT-P1` Redo/重开持续污染）；且无 `CanMergeTable` 状态回调。
- **M3 验证与保留负证据（`.local/classic-table-toolbar-preflight/exact/verification.json`，SHA256 `9b84189260912bf29d1f4cd78fe901ac5e01fb62041a007af630bffea8f51e01`，source `464d640a`）**：`writer-domain-state` **26/26**、`table-distribute-rows` **4/4**（`141.50s`）、校准后 `table-select` **6/6**（`120.90s`）、`table-split-table` **6/6**、`table-borders` **11/11**、`table-cell-background` **4/4**、`table-cell-vertical-alignment` **4/4**、`table-layout` **3/3**、`table-convert` **3/3**、`table-text-to-table-preflight` **3/3**、`table-text-to-table` **3/3**、`table-toolbar-ui` **7/7**（7 PNGs）、`table-toolbar-gui-only` **4/4**（8 Wayland PNGs）、DPR2 `table-toolbar-tests` **7/7**（7 PNGs，`0` 非 LOK 警告）、`design-safety` **17/17**、串行声明序 DPR1 `design-lab-tests`（20 槽）**38/38**（`315` PNGs，`report.json qmlWarnings=[]`，保留 `1` 条已知 `DelegateModel::cancel` 控制台警告）、DPR2 `design-lab-tests`（9 受影响槽）**21/21**（`72` PNGs，`qmlWarnings=[]`，`0` `DelegateModel::cancel`）、组件级非 KWin6 Core Smoke **11/11**（含 3 项编译 smoke 与 `foundation-tests` 5 槽 **7/7**）；保留全部负证据（校准前 `table-select` 120s 超时 `20261201-213827`/`221223`、Ubuntu 24.04 `kwin 5.27.11` `architecture-runtime` / `run-core-smoke.py` `INFRA_FAILURE`、2-vCPU 下 5 项旧预算 watchdog 超时 `table-structure`/`table-delete`/`table-split`/`image-wrap`/`logic-hardening` [0 断言失败]、未排序 CLI 试跑 `20261202-010804`、编译 smoke 既有 `86` 条 teardown `TypeError`、`classicSaveAsPickerWorkflow()` `PARKED/HUMAN`）。

### Contextual Bottom Table Toolbar Surfacing — TABLE-020, SORT-002, TABLE-012（2026-12-01）

source `5d87b0514eaae0f82859f167d335d73597c8d6c5`（39 文件：28 修改 + 11 新增，Iter 5 门禁 5/5 一致 PASS）依据官方 Writer 25.8.3.2 `sw/uiconfig/swriter/toolbar/tableobjectbar.xml` 将上下文底部 Table 工具栏 `tableDockCommands` 由 `12` 项扩展至 **`17`** 项，并加固 UNO JSON 守卫：

- **5 项新增底栏命令与严格 action-only 边界**：按官方相对顺序接入 `writer.tableCellVertTop`（`.uno:CellVertTop`，order 20）、`writer.tableCellVertCenter`（`.uno:CellVertCenter`，order 21）、`writer.tableCellVertBottom`（`.uno:CellVertBottom`，order 22）、既有 `writer.insertTableCaption`（`.uno:InsertCaptionDialog`，`TABLE-020`，order 38）与既有 `writer.tableSort`（`.uno:TableSort`，`SORT-002`，order 39）。三项垂直对齐严格采用 **`checkable = false`、`stateObserved = false`、`value = ""`** 动作契约（复用 `DocumentSession::setTableCellVerticalAlignment` 与 `tableCellVerticalAlignmentAvailable()`，绝不伪造勾选态）；`Main.qml` 为底栏 `Caption...` 与 `Sort...` 补齐模态窗口守卫；补齐 10 张固定 `8ca8d55c` Colibre 深浅 SVG（`qml/assets/classic/colibre/{light,dark}/{cellverttop,cellvertcenter,cellvertbottom,insertcaptiondialog,tablesort}.svg`），使 `docs/ui/classic-table-icon-sources.json` 扩展至 **`34`** 项（`17` 唯一 UNO，同步更新 `check-handoff.py` 与 `test-classic-icons.py`）。
- **RFC 8259 raw-UNO/JSON 守卫与聚焦测试套件**：在 `engine/LibreOfficeWorker.cpp`（`:231-418`）与 `document/DocumentSession.cpp`（`:61-248`）保持 188 行字节完全一致的 `isWellFormedUnoCommand()`（SHA256 `d29637d8...`，含 RFC 8259 §6 非字符串 `'.'` 数字邻域守卫，消除 `QJsonDocument` 与 `boost::property_tree::read_json` 差异导致的 `SIGABRT`），并双层拦截 raw `.uno:InsertCaptionDialog`、`.uno:SortDialog`/`.uno:TableSort` 与 `isTableCellVerticalAlignmentCommand()`。新增独立聚焦测试套件 `tests/TableToolbarTests.cpp`（注册 `table-toolbar-ui` `--offscreen` 与 `table-toolbar-gui-only` `--gui-only`），在 M1 Iter 5（`table-toolbar-ui` 6/6、`table-toolbar-gui-only` 3/3、DPR2 6/6 零 QML 警告）与 M3 `464d640a`（`table-toolbar-ui` 7/7、`table-toolbar-gui-only` 4/4、DPR2 7/7 零 QML 警告、`table-cell-vertical-alignment` 4/4）均通过。

### Dual-25.8.3.2 Runtime Compatibility & Manifest Hardening（2026-12-01）

source `31f14ac3f25cba12294b02694b445f588476f041`（10 文件，Iter 4 门禁 5/5 一致 PASS）在 `docs/runtime-contract.md`、`engine/RuntimeConfig.cpp`、`engine/RuntimeManifest.{h,cpp}` 与 `scripts/runtime/runtime-tool.py` 实现固定 `libreoffice-25.8.3.2` 双构建兼容与清单加固：同时验证官方签名 TDF 发行版 `8ca8d55c161d602844f5428fa4b58097424e324e`（`--enable-mergedlib`、`program/libmergedlo.so`）与历史本地 Dev 构建 `f48bd21eb74b0791477f054da186b072e103d642`（`program/libsofficeapp.so`），在 `.local/staged-runtime2/libreoffice` 暂存完整 TDF 运行时（`14,160` 文件、`198` 项 ELF 依赖核验、`5` 项可选系统 KDE5/Java 未解析依赖、`versionrc` 与 TDF 原件字节一致、`dependenciesResolved: false`、`cleanCIArtifact: false`）；新增内部核心库与根目录 `manifest.json`/`package-manifest.json` 符号链接拒绝、`program/*` 多跳符号链接 ELF 审计、特殊文件（FIFO/socket）fail-closed 与符号链接循环安全报错，经 `test-runtime-tool.py` **25/25** 与 `FoundationTests::runtimeDualBuildContract` 验证（绝不使用宿主系统 LibreOffice）。

### Format > Text remaining character toggles preflight — PARKED as checkable toggles（2026-11-30）

Iteration 8 Step a 对官方 Writer 25.8.3.2 `Format > Text` 子菜单（`menubar.xml` `/.uno:FormatMenu/.uno:FormatTextMenu`）剩余 4 项字符格式切换——`.uno:UnderlineSingle`（`Single Underline`，顺序 2）、`.uno:UnderlineDouble`（`Double Underline`，顺序 3）、`.uno:Overline`（`Overline`，顺序 5）与 `.uno:SmallCaps`（`Small capitals`，顺序 24，`textobjectbar.xml` 第 18/29 项默认 `visible: false`）——完成源码核查与针对 `.local/staged-runtime2/libreoffice`（`LibreOfficeDev 25.8.3.2.0`，`BuildId: f48bd21eb74b0791477f054da186b072e103d642`）的受控 `lok_init_2` 只读实证探针（`SAL_USE_VCLPLUGIN=svp`、`SAL_LOK_OPTIONS=compact_fonts`；`unipoll:compact_fonts` 独立探针在首次 `pollCb` 前于 `SvpSalInstance::ImplYield` 挂起，而 `libsofficeapp.so`/`libswlo.so` 的 Core 分发、`doc_iniUnoCommands()`、`GetKitUnoCommandList()`、`SwTextShell`/`SwBaseShell`、`UNO_COMMAND_RESULT`、`LoadReadonly` 与 ODF 序列化路径完全一致；本纯文档闭合未改动任何源码，应用构建/GUI/CTest 均为 `NOT RUN`，最近已验证应用 source 仍为 `c7606e2`）。

- **Core 变更与 ODF/安全路径 PASS**：4 项在无参数 `nullptr` 下均可通过 `ON/OFF` 切换、词内折叠光标（`MZIX_PLAIN`）、混合选区收敛、`Undo`/`Redo`（`1/1` → `2/0`）、`LoadReadonly=true` 拒绝（`success: false`、`UndoCount=0`、`ModifiedStatus=false`）、零对话框/零错误（`win=0, jsdlg=0, err=0`）及 ODF `<style:text-properties>` 序列化（`text-underline-style="solid"` / `text-underline-type="double"` / `fo:font-variant="small-caps"` / `text-overline-style="solid"`）；`svx.sdi:8992` 为 `Overline` 声明 `Toggle = TRUE`，因此 bare `nullptr` `.uno:Overline` 直接安全切换而**不会**打开 `CharacterPropertiesDialog`（而带参数 `Overline.LineStyle` 虽变更 ODF 但返回 `success: false`）。
- **原生状态回调缺失（`PARKED` 阻塞原因）**：`.local/lo-source-25.8.3.2/desktop/source/lib/init.cxx:3909-3969`（`doc_iniUnoCommands()`）仅对 `GetKitUnoCommandList()`（`sfx2/source/control/unoctitm.cxx:1177-1457`）中的命令绑定 dispatch 监听。4 项全部不在 `GetKitUnoCommandList()` 与 `doc_getCommandValues` 中，导致在初始加载、选区、词内光标、开关切换、混合选区、Undo/Redo 与 `LoadReadonly=true` 下 `LOK_CALLBACK_STATE_CHANGED` / `SfxLokHelper::sendUnoStatus` 均为 `<UNOBSERVED>` 且 `getCommandValues` 为 `<NULL>`。`.uno:Underline=true/false` 仅合并报告单/双下划线而无法区分 `UnderlineSingle` 与 `UnderlineDouble`（混合时为 `false`），`.uno:SmallCaps` 与 `.uno:Overline` 则完全无状态回调。
- **判决与恢复条件**：依据 `commands/CommandRegistry.cpp:1418`（`IsActivePayload` 原生布尔契约，不得由夹具推断或乐观翻转）及 `PARA-010`（`.uno:SpacePara115`）先例，4 项作为可勾选切换开关（`CHAR-023`..`CHAR-026`）均保持 **`PARKED`**（菜单继续保持禁用），`RESUME WHEN`：`GetKitUnoCommandList()` / `sendUnoStatus` 发布各自独立原生激活态，或 Human/产品明确授权以 `checkable = false` 非勾选动作项接入；混合/负证据完整归档于 `.local/classic-format-text-preflight/preflight-negative-evidence.json`（SHA256 `4972c1669ccc0cc906daa57731d5496ba9e3bd184da3d8f5da494043d13896f7`）。下一候选为 **Contextual Bottom Table Toolbar Surfacing**（`tableobjectbar.xml`：`.uno:InsertCaptionDialog` `TABLE-020`、`.uno:TableSort` `SORT-002`、`.uno:CellVertTop`/`Center`/`Bottom` `TABLE-012`）。

### Classic List Structure (Format > Lists & textContext > List) bounded v1（2026-11-30）

source `f586360ac900068847566eca7be141791b9f0658`（Task 1 领域所有者、IPC、Registry 与基础/ODF 测试）、`2a4d1eff98aa0f55e3021cbf3ca0b9aaa043b57b`（Task 2 Classic `Format > Lists` / `textContext > List`、`LmClassicChrome.qml` 翻译与 `afterMenuClose`、`translations/libreoffice_modern_zh_CN.ts` 及 DesignLab/GUI 测试）、`b502ca7e44d608bece64b2b58bc16c6dec3ee47f`（`focusText` 等待 `session->findAvailable()` 修复启动竞态）及 `c7606e24b2c281709eadd624fa0a9ebb595c9c72`（在 `DocumentSession::command()`、`applyUndoRedoHistory()`、`exportPortable()`、`saveAs()`、`save()` 与 `LibreOfficeWorker::bookmarkNavigationConflictPending()` / `command()` / 兄弟操作补齐 `listStructurePending` 并发围栏并补充 `SIGSTOP` 回归）在官方 Writer 25.8.3.2 的 `Format > Lists`（`menubar.xml` `/.uno:FormatMenu/.uno:FormatBulletsMenu` `[4..7, 14]`）、`textContext > List`（`popupmenu/text.xml` `/.uno:NumberingMenu` `[10, 11]`）与 Command Palette 启用 5 项 `SwListShell` 列表结构命令：`writer.listPromote`（`.uno:IncrementLevel`，`Promote Outline Level` / `提升大纲级别`）、`writer.listDemote`（`.uno:DecrementLevel`，`Demote Outline Level` / `降低大纲级别`）、`writer.listPromoteSubLevels`（`.uno:IncrementSubLevels`，`Promote Outline Level with Subpoints` / `连同子段落提升大纲级别`）、`writer.listDemoteSubLevels`（`.uno:DecrementSubLevels`，`Demote Outline Level with Subpoints` / `连同子段落降低大纲级别`）与 `writer.listInsertUnnumbered`（`.uno:InsertNeutralParagraph`，`Insert Unnumbered Entry` / `插入无编号的条目`）。实现将原生与会话事务状态抽取至有界领域所有者 `ListStructureWorkerState` 与 `ListStructureSessionState`，基于 `GetKitUnoCommandList()` 原生回调（`.uno:EditDoc`、`.uno:DefaultBullet`、`.uno:DefaultNumbering`、`.uno:DecrementIndent`、`.uno:IncrementIndent`）推导可写性、当前列表成员身份（拒绝普通段落与普通+列表混合选区）与 level-0 / level-9 边界，以 `receiptObserved` + `historyCount`（`undoAfter == undoBefore + 1 && redoAfter == 0` 判为 `applied`；`!receiptWasModified` 且 undo/redo/段落/光标/选区均不变判为 `unchanged` 并恢复调用前 dirty/history 快照而不进入 quarantine，覆盖 `DEEP_L8` 子树超限无操作）解析 Core `SfxVoidItem` 回执；双层拒绝 raw `.uno:IncrementLevel`/`.uno:DecrementLevel`/`.uno:IncrementSubLevels`/`.uno:DecrementSubLevels`/`.uno:InsertNeutralParagraph`、普通/混合段落及 `LoadReadonly` 只读调用，`LmClassicChrome.qml` `translatedReferenceMenuLabel` 补齐 `.uno:FormatBulletsMenu`/`Lists` 与 `.uno:NumberingMenu`/`List`、`afterMenuClose` 纳入 `!id.startsWith("writer.list")` 校验，并同步 `ClassicReference.js`、`official-command-inventory.csv` 与 `translations/libreoffice_modern_zh_CN.ts`（`1511 finished`）。`Move*`、`Jump*`、`OutlineBullet`、`SetOutline` 与 `*ListStyle` 继续保持禁用与范围外。

`.local/classic-list-structure-preflight/exact-r2/verification.json`（`sha256: 6973508c4f99c5ccb17ae2cef12ddcec62d89e424b686e9fd6fdcbb8d54dfb25`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）记录 clean `c7606e2` 的 `-j1` `STRONG` 证据：静态检查 **7/7 PASS** + `test-validation-plan.py`（14/14）、`-j1` 构建与 `binaries.sha256` 9/9、`validation-fixtures` **1/1**、`writer-domain-state listStructureContract` **3/3**、`logic-hardening listStructureStateAndGuards` **3/3**（`--offscreen`，`0` 条 `QSocketNotifier` 警告，覆盖 `SIGSTOP` 下 `command()` / `applyUndoRedoHistory()` / `save()` / `saveAs()` / `export*()` / `saveCopy()` 拒绝）、`formatting-tests` 聚焦 **5/5**（`listStructureWorkflow`、`listStructureCrashRecovery`、`listStructureNativeGuard` 与 `tests/verify_list_structure.py` ODF oracle）、`design-safety` **17/17**（`--offscreen`）、DPR1/DPR2 聚焦 `design-lab-tests` 各 **5/5**（各 113 captures，`qmlWarnings=[]`，`0` out-of-window）、`validation-gui classicListStructureGuiWorkflow` **3/3**（`--gui-only`，4 PNGs）、Shared Core Smoke **5/5**（`--gui-only`，`workingPatchSha256` 为空补丁）；私有生产 `--gui-only`（`20261130-171417-be5ad0c41e`，`audit.json` `VERIFIED`，6 PNGs + `verify_list_structure.py` `demote_a` / `baseline` / `promote_a1` + `Ctrl+Z` / `Ctrl+Shift+Z` / `Ctrl+S` / 重开 clean + `zh_CN` `格式 > 列表` + `LoadReadonly` 禁用与原件字节不变）；授权注册 `-j1` CTest **38/38 PASS**（`2951.75s`，含 `writer-formatting` 197/197、`logic-hardening` 93/93、`writer-domain-state` 25/25、`foundation-safety` 33/33、`architecture-runtime` 35 passed / 0 failed / 1 skipped、`image-wrap` 30/30 及全部 `table-*` 套件）+ 完整隔离 `--offscreen` `design-lab-tests`（匹配 `CTestTestfile.cmake` 词典环境变量，`--timeout 1800`）**286/287**（`1052533ms`，`captures=1161`，`qmlWarnings=[]`，`0` out-of-window，5 条已知 `DelegateModel::cancel` 控制台警告，唯一失败为历史 `classicSaveAsPickerWorkflow()`，唯一跳过为 `classicFullScreenShellWorkflow()`）；显式保留 `exact/verification.json`（`d305976f...`，`b502ca7`）、`exact/negative-architecture-runtime-findavailable/`、`exact-r2/design-lab-missing-dict-env.txt` 与 `zhcn-negative/` 负证据，并记录固定 Writer 25.8.3.2 `SwUndoSplitNode::RedoImpl` 在 `.uno:InsertNeutralParagraph` 执行 `edit.undo` 后再 `edit.redo` 会将 `"1"` 拆分为独立 `<text:list-item>` 的 Core 边界（直接执行与 `edit.undo` 均符合 ODF oracle）。架构状态仍为 **ACCEPT WITH CONDITIONS**，完整 Formatting/Writer/Classic 仍 **PARTIAL**，`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0` 与完整 DPR2 `NOT RUN` 边界不变。

### Selected-Image / Graphic Align Objects bounded v1（2026-11-30）

source `a1372acf0a9bdc92ba021acf452c260bce1f79fc`（Task 1 领域所有者、IPC、Registry 与基础/ODF 测试）、`95db0c4d9232e360c39821d6dec19150c02d59f2`（Task 2 Classic `imageContext > Align Objects` / `Frame` 工具栏 `.uno:ObjectAlign` 下拉、`objectalign.svg` 深浅资产与 DesignLab/GUI 测试）、`2fb5591f145016df817140f8353851703faed667`（`image-wrap` 隔离运行环境修正）、`260a58d4ff65455612c11cd4a10d21fcf54f51bf`（`classicFrameOverflow` 子菜单标题与完整边界及祖先回归）及 `e24de85704e0ada89f50d9f0c433659d3e56f4d2`（保留水平 `STATE_CHANGED` `checked` 状态跨瞬态 `EMPTY`/`asChar`/invalidation 复位与 `Undo -> Save -> Redo` 稳定同步，并补充回归测试）在官方 Writer 25.8.3.2 的 `imageContext > Align Objects`（`graphic.xml` `.uno:ObjectAlign`）、选中图片 `Frame` 工具栏（`frameobjectbar.xml` `.uno:ObjectAlign` 下拉弹窗与 `classicFrameOverflow`，与 Anchor、6 项 Wrap、4 项 Arrange 共计 12 条已接通 Frame 命令 / `classic-frame-icon-sources.json` 24 项深浅 Colibre 资产）及 Command Palette 启用 6 项选中浮动图片对齐命令：`writer.imageAlignLeft`（`.uno:ObjectAlignLeft`，`Left` / `左对齐`）、`writer.imageAlignCenter`（`.uno:AlignCenter`，`Centered` / `居中`）、`writer.imageAlignRight`（`.uno:ObjectAlignRight`，`Right` / `右对齐`）、`writer.imageAlignTop`（`.uno:AlignUp`，`Top` / `顶端对齐`）、`writer.imageAlignMiddle`（`.uno:AlignMiddle`，`Middle` / `垂直居中`）与 `writer.imageAlignBottom`（`.uno:AlignDown`，`Bottom` / `底端对齐`）。实现将原生与会话事务状态抽取至有界领域所有者 `ImageAlignWorkerState` 与 `ImageAlignSessionState`，以原生 `historyCount` 与 `m_writerGraphicId` 解析 Core `SfxVoidItem` 回执并在确认 `unchanged`（如边界或 `As Character` 无操作）时恢复调用前 dirty/history 快照以抵消伪 `.uno:ModifiedStatus=true`、在 `applied == true` 时显式 `invalidate()` 重绘移动切片；水平三项通过 7 条件 `DocumentSession::imageAlignChecked()` 门禁暴露真实 `LOK_CALLBACK_STATE_CHANGED` `checked` 状态并跨瞬态 `EMPTY`/`asChar`/invalidation 复位保留，垂直三项保持 `checkable: false`（pinned Core 不发布权威垂直选中态）；双层拒绝 raw `.uno:ObjectAlignLeft`/`.uno:AlignCenter`/`.uno:ObjectAlignRight`/`.uno:AlignUp`/`.uno:AlignMiddle`/`.uno:AlignDown`、空选区/`As Character` 非浮动选区与 `LoadReadonly` 只读调用，`LmClassicChrome.qml` `afterMenuClose` 纳入 `!id.startsWith("writer.imageAlign")` 校验，同步 `ClassicReference.js`、`ClassicIcons.js`、`official-command-inventory.csv` 与 `translations/libreoffice_modern_zh_CN.ts`（`"Align Objects"` -> `"对象对齐"` 及 6 项 `CommandLabels`）。

`.local/classic-image-align-preflight/exact-r3/verification.json`（`sha256: b2eee6b5ba18f4cf0f6b2b02b105c37d44995e28609061c70babc1ef892e84d4`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）记录 clean `e24de85` 的 `-j1` `STRONG` 证据：静态检查 **7/7 PASS** + `test-validation-plan.py`（14/14）、`-j1` 构建与 `binaries.sha256` 9/9、`validation-fixtures` **1/1**、`writer-domain-state imageAlignContract` **3/3**、`logic-hardening imageAlignStateAndGuards` **3/3**（`--offscreen`，`0` 条 `QSocketNotifier` 警告）、完整 `image-tests` **30/30**（`--gui-only`，含 6 模式、边界/`As Character` 无操作、`Undo -> Save -> Redo` 与 `tests/verify_image_align.py` ODF oracle）、`20/20` 组合 `imageAlignWorkflow:right` 压测（pre-commit `10/10` + exact-HEAD `10/10` `9458`–`9641ms`）与 Challenger `6/6` 连续 `--gui-only` 压测、`design-safety` **17/17**（`--offscreen`）、DPR1/DPR2 聚焦 `design-lab-tests` 各 **4/4**（各 109 captures，`qmlWarnings=[]`，`0` out-of-window）、`validation-gui classicImageAlignGuiWorkflow` **3/3**（`--gui-only`，3 PNGs）、Shared Core Smoke **5/5**（`--gui-only`，`workingPatchSha256` 为空补丁）；私有生产 `--gui-only`（`20261130-094905-79b7522345`，`audit.json` `VERIFIED`，6 PNGs + `meanX` `413.0 -> 612.18 -> 887.45` + `verify_image_align.py` + `Ctrl+Z`/Redo/`Ctrl+S`/重开 clean `613.5` + `zh_CN` + `LoadReadonly` 禁用与原件字节不变）；授权注册 `-j1` CTest **38/38 PASS**（`3065.00s`，含 `writer-formatting` 194/194、`logic-hardening` 92/92、`image-wrap` 30/30、`design-safety` 17/17、`writer-domain-state` 24/24、`architecture-runtime` 34 passed / 0 failed / 1 skipped、`foundation-safety` 33/33）+ 完整隔离 `--offscreen` `design-lab-tests` **285/286**（`1090580ms`，`captures=1152`，`qmlWarnings=[]`，`0` out-of-window，8 条已知 `DelegateModel::cancel` 控制台警告，唯一失败为历史 `classicSaveAsPickerWorkflow()`，唯一跳过为 `classicFullScreenShellWorkflow()`）；保留 `260a58d` `exact/verification.json` 间歇性 `Undo -> Save -> Redo` 失败及 `exact-r3/negative-design-lab-*` 负证据；5-agent 严格门禁 PASS（Auditor CLEAN + 2 Reviewers APPROVE + 2 Challengers APPROVE）。架构状态仍为 **ACCEPT WITH CONDITIONS**，完整 Image/Classic 仍 **PARTIAL**，`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0` 与完整 DPR2 `NOT RUN` 边界不变。

### Selected-Image / Graphic Arrange bounded v1（2026-11-28）

source `8d2f7175f2a8d7c0603d7001e695e814d358b66b`（Task 1 领域所有者、IPC、Registry 与基础/ODF 测试）、`6ff09322828d0e76a3e55ef32633aae14d65c386`（Task 2 Classic 菜单/上下文/Frame 工具栏、8 张 Colibre SVG 资产与 DesignLab/GUI 测试）及 `10c79e206ef046de9a3c1dbc9cddefd208c9bd1a`（`classicImageArrangeWorkflow` 窄窗缩放复位与 `Shift+F10` 上下文菜单修正）在官方 Writer 25.8.3.2 的 `Format > Arrange`（`menubar.xml` `/.uno:FormatMenu/.uno:ArrangeMenu`）、`imageContext > Arrange`（`graphic.xml` `.uno:ArrangeFrameMenu`）、选中图片 `Frame` 工具栏（`frameobjectbar.xml`，与 Anchor、6 项 Wrap 共计 11 条已接通 Frame 命令 / `classic-frame-icon-sources.json` 22 项深浅 Colibre 资产）及 Command Palette 启用 4 项选中图片叠放排序命令：`writer.imageArrangeBringToFront`（`.uno:BringToFront`，`Bring to Front` / `置于顶层`）、`writer.imageArrangeForwardOne`（`.uno:ObjectForwardOne`，`Forward One` / `上移一层`）、`writer.imageArrangeBackOne`（`.uno:ObjectBackOne`，`Back One` / `下移一层`）与 `writer.imageArrangeSendToBack`（`.uno:SendToBack`，`Send to Back` / `置于底层`）。实现将原生与会话事务状态抽取至有界领域所有者 `ImageArrangeWorkerState` 与 `ImageArrangeSessionState`，通过原生 `historyCount` 与 `m_writerGraphicId` 解析 Core `SfxVoidItem` 回执并在确认 `unchanged`（如单图或边界 `As Character` 无操作）时恢复调用前 dirty/history 快照以抵消伪 `.uno:ModifiedStatus=true`、在 `applied == true` 时显式触发 `invalidate()` 重绘重叠切片；双层拒绝 raw `.uno:BringToFront`/`.uno:ObjectForwardOne`/`.uno:ObjectBackOne`/`.uno:SendToBack` 与 `LoadReadonly` 只读调用，`LmClassicChrome.qml` `afterMenuClose` 纳入 `!id.startsWith("writer.imageArrange")` 校验，并同步 `ClassicReference.js`、`ClassicIcons.js`、`official-command-inventory.csv` 与 `translations/libreoffice_modern_zh_CN.ts`（`LibreOfficeClassicMenus` `"Arrange"` -> `"排序"` 及 4 项 `CommandLabels` 固定 25.8.3.2 翻译）。DrawShell 专用的 `.uno:SetObjectToForeground`（`To Foreground`）与 `.uno:SetObjectToBackground`（`To Background`）继续保持禁用与范围外。

`.local/classic-image-arrange-preflight/exact/verification.json`（`sha256: eff7fd2d5b63158e53c5552744172ea18081da8ceb95b71ee3f7ca8260ee4dff`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）记录 clean `10c79e2` 的 `-j1` `STRONG` 证据：静态检查 **7/7 PASS**（`git diff --check`、`check-source-privacy.py` 319 文件、`test-classic-reference.py` 9/9、`test-classic-icons.py` 6/6、`test-validation-plan.py` 14/14、`test-handoff.py` 90/90、`check-handoff.py --static-only` 0 errors）、`-j1` 构建与 `binaries.sha256` 9/9、`validation-fixtures` **1/1**、`writer-domain-state imageArrangeContract` **3/3**、`logic-hardening imageArrangeStateAndGuards` **3/3**（`--offscreen`，`0` 条 `QSocketNotifier` 警告）、完整 `image-tests` **22/22**（`--offscreen`，含 4 模式、3 图单步与边界/As-Character 无操作及 `tests/verify_image_arrange.py` ODF oracle）、`design-safety` **17/17**（`--offscreen`）、DPR1/DPR2 聚焦 `design-lab-tests` 各 **4/4**（各 109 captures，`qmlWarnings=[]`，`0` out-of-window）、`validation-gui classicImageArrangeGuiWorkflow` **3/3**（`--gui-only`，3 张已检视 PNGs）、Shared Core Smoke **5/5**（`--gui-only`，`workingPatchSha256` 为空补丁）；私有生产 `--gui-only`（`20261128-095919-39ad185064`，`audit.json` `VERIFIED`，6 张已检视 PNGs + 重叠像素翻转 `22871B/11325R -> 21725R/11295B` + `verify_image_arrange.py` + `Ctrl+S`/Undo/Redo/重开 clean + `zh_CN` + `LoadReadonly` 禁用与原件字节不变）；授权注册 `-j1` CTest（`LC_CTYPE=en_US.UTF-8`）**38/38 PASS**（`2925.06s`，含 `writer-formatting` 194/194、`logic-hardening` 91/91、`image-wrap` 22/22、`design-safety` 17/17、`writer-domain-state` 23/23、`architecture-runtime` 33 passed / 0 failed / 1 skipped、`foundation-safety` 33/33、`table-split-table` 6/6、`design-lab-fullscreen` 3/3、`ui-evidence-publisher` PASS）+ 串行 `-j1` `design-lab` **284/285**（`1081349ms`，`captures=1142`，`qmlWarnings=[]`，`0` out-of-window，10 条已知 `DelegateModel::cancel` 控制台警告，唯一失败为历史 `classicSaveAsPickerWorkflow()`，唯一跳过为 `classicFullScreenShellWorkflow()`）；5-agent 门禁 PASS（Auditor CLEAN + 2 Reviewers APPROVE + 2 Challengers APPROVE）。架构状态仍为 **ACCEPT WITH CONDITIONS**，完整 Image/Classic 仍 **PARTIAL**，`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0` 与完整 DPR2 `NOT RUN` 边界不变。

### Tools > AutoCorrect > While Typing bounded v1（2026-11-27）

source `11ce4425fa98cd356a81a849b28288fd7cc97b6d`（领域所有者、Chrome 与基础测试）、`d21aff4a38ac7ebeb12ff87a7aa4f751b78223f2`（DesignLab 与 GUI 验证用例）、修复提交 `7cf8e25eeda63a0b5e706f398b39516d6345ba7e`（恢复 `ImageInsertion` 简中翻译、移除未用 `OnlineAutoFormatWorkerState::receiptSucceeded` 与补齐 `DesignLabTests.cpp` `LoadReadonly` `!checked` 断言）及 `ba05d350d46c36e07f34cedd3c047089642b0178`（`check-handoff.py` 排除 `.agents/` 元数据路径链接扫描并补充单测）在官方 Writer 25.8.3.2 `Tools > AutoCorrect > While Typing [0]`（`menubar.xml` `/.uno:ToolsMenu/.uno:AutoFormatMenu`）与 Command Palette 启用 `writer.onlineAutoFormat`（`.uno:OnlineAutoFormat`，`While Typing` / 固定 `WriterCommands.xcu` + `registry_zh-CN.xcd` 标签 `在输入时`）。实现将原生与会话开关事务状态抽取至有界领域所有者 `OnlineAutoFormatWorkerState` 与 `OnlineAutoFormatSessionState`，在 `DocumentSession::setOnlineAutoFormatEnabled()` 与 `LibreOfficeWorker::setOnlineAutoFormat()` 中强校验 `targetObserved`、`receiptObserved`、`receiptModified == false` 及 `Undo`/`Redo` 计数不变；双层拒绝 raw `.uno:OnlineAutoFormat`、`LoadReadonly`、图片选区、非文本/复杂选区与未观测原生状态，`LmClassicChrome.qml` `afterMenuClose` 纳入 `!id` 校验，并同步 `ClassicReference.js`、`official-command-inventory.csv` 与 `translations/libreoffice_modern_zh_CN.ts`。

`.local/classic-online-autoformat-preflight/exact/verification.json`（`sha256: 2ce2a252220ec6579bb4090ed14d8d7ce3c8077764f2fc5b7939cb3576321582`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）记录 clean `ba05d35` 的 `STRONG` 证据：`writer-domain-state onlineAutoFormatContract` **3/3**、`logic-hardening onlineAutoFormatStateAndGuards` **3/3**（`--offscreen`，`0` 条 `QSocketNotifier` 警告）、`design-safety` **17/17**（`--offscreen`）、`formatting-tests onlineAutoFormatWorkflow` **3/3**（`--offscreen`）、DPR1/DPR2 聚焦 `design-lab-tests` 各 **4/4**（各 104 captures，`qmlWarnings=[]`，`0` out-of-window）、`validation-gui classicOnlineAutoFormatGuiWorkflow` **3/3**（`--gui-only`，2 张已检视 PNGs）、Shared Core Smoke **5/5**（`workingPatchSha256` 为空补丁）、`validation-fixtures` **1/1**、静态检查 **7/7 PASS**（`git diff --check`、`check-source-privacy.py` 314 文件、`test-classic-reference.py` 9/9、`test-classic-icons.py` 6/6、`test-validation-plan.py` 14/14、`test-handoff.py` 90/90、`check-handoff.py --static-only` 0 errors）、`binaries.sha256` 8/8；私有生产 `--gui-only`（`20261127-195143-aa2a8330dd`，`audit.json` `VERIFIED`，6 张已检视 PNGs + `tests/verify_autocorrect.py` `on`/`both` + 开关与重开 clean + `LoadReadonly` 禁用且原件字节不变）；授权注册 `-j1` CTest（`LC_CTYPE=en_US.UTF-8`）**38/38 PASS**（`2867.77s`，含 `writer-formatting` 194/194、`logic-hardening` 90/90、`design-safety` 17/17、`architecture-runtime` 32 passed / 0 failed / 1 skipped、`foundation-safety` 33/33、`table-split-table` 6/6、`writer-domain-state` 22/22、`design-lab-fullscreen` 3/3、`ui-evidence-publisher` PASS）+ 串行 `-j1` `design-lab` **283/284**（`1093315ms`，`captures=1132`，`qmlWarnings=[]`，`0` out-of-window，7 条已知 `DelegateModel::cancel` 控制台警告，唯一失败为历史 `classicSaveAsPickerWorkflow()`，唯一跳过为 `classicFullScreenShellWorkflow()`）；5-agent 门禁 Round 2 PASS。`Tools > AutoCorrect > Apply`、`Apply and Edit Changes` 与 `AutoCorrect Options...` 保持可见禁用，不声称跨会话 profile 持久化，`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0` 与完整 DPR2 `NOT RUN` 边界不变。

### Edit > Track Changes > Reject but Track bounded v1（2026-11-27）

source `319ab307ca1dae511ecaa95aee7268d154e258b3`（Task 1 领域所有者、Chrome 与基础测试）与 `4a54c05f6fbc335ebe3373531fc9ff502ae3975e`（Task 2 DesignLab/GUI 测试）在官方 Writer 25.8.3.2 `Edit > Track Changes [12]`（`menubar.xml`）与 `textContext [29]`（`popupmenu/text.xml`）启用 `writer.reinstateTrackedChange`（`.uno:ReinstateTrackedChange`，`Reject but Track` / 固定 `WriterCommands.xcu` + `registry_zh-CN.xcd` 标签 `拒绝但保留记录`）。实现将原生与会话单条修订决定状态抽取至有界领域所有者 `RedlineDecisionWorkerState` 与 `RedlineDecisionSessionState`（修复 `LOK_CALLBACK_REDLINE_TABLE_ENTRY_MODIFIED` 缺失及 `"ranges"`/`"textRange"` 比对问题），仅允许对 `Insert`（原地堆叠为 `Delete`）与 `Delete`（保留原 `Delete` 并新增 `Insert`）两类追踪修订执行，并从 UI/session/worker 层对 `Format` 修订、`LoadReadonly` 与 `RedlineProtectionKey` 文档安全 fail closed，同时双层拒绝 raw `Reinstate*`/`Accept*`/`Reject*`/`Previous*`/`Next*` 调用；`LmClassicChrome.qml` `afterMenuClose` 纳入 `!id` 校验，并同步 `ClassicReference.js`、`official-command-inventory.csv` 与 `translations/libreoffice_modern_zh_CN.ts`。

`.local/classic-reinstate-tracked-change-preflight/exact/verification.json`（`sha256: 124f1a720935689154a44f2c8b5cad2ec89cdc80eb4b20ea4f85d1aceedd8f99`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）记录 clean `4a54c05` 的 `STRONG` 证据：`logic-hardening reinstateTrackedChangeStateAndGuards` **3/3**（`--offscreen`，`0` 条 `QSocketNotifier` 警告）、`design-safety` **17/17**（`--offscreen`）、`formatting-tests` 聚焦 **8/8**（`--offscreen`，含 `redlineContractValidation`、`redlineReinstateWorkflow`、`redlineReinstateGuardsAndCrashRecovery` 与 `redlineWorkflow`）、DPR1/DPR2 聚焦 `design-lab-tests` 各 **7/7**（各 108 captures，`qmlWarnings=[]`，`0` out-of-window）、`validation-gui classicReinstateTrackedChangeGuiWorkflow` **3/3**（`--gui-only`）、Shared Core Smoke **5/5**（`workingPatchSha256` 为空补丁）、`validation-fixtures` **1/1**、静态检查 **6/6 PASS**（`check-source-privacy.py` 309 文件、`test-classic-reference.py` 9/9、`test-classic-icons.py` 6/6、`test-validation-plan.py` 14/14、`test-handoff.py` 89/89、`check-handoff.py --static-only` 0 errors）、`binaries.sha256` 8/8；私有生产 `--gui-only`（`20261127-123913-5487791329`，`audit.json` `VERIFIED`，6 张已检视 PNGs + `tests/verify_redline.py` `reinstate-insert`/`reinstate-delete` + `Ctrl+Z`/`Ctrl+Shift+Z`/`Ctrl+S`/重开 + `LoadReadonly` 禁用/隐藏与原件字节不变）；授权注册 `-j1` CTest（`LC_CTYPE=en_US.UTF-8`）**38/38 PASS**（`2877.88s`，含 `writer-formatting` 193/193、`logic-hardening` 89/89、`design-safety` 17/17、`architecture-runtime` 31 passed / 0 failed / 1 skipped、`foundation-safety` 33/33、`table-split-table` 6/6、`writer-domain-state` 21/21、`design-lab-fullscreen` 3/3、`ui-evidence-publisher` PASS）+ 串行 `-j1` `design-lab` **282/283**（`1055463ms`，`captures=1127`，`qmlWarnings=[]`，`0` out-of-window，6 条已知 `DelegateModel::cancel` 控制台警告，唯一失败为历史 `classicSaveAsPickerWorkflow()`，唯一跳过为 `classicFullScreenShellWorkflow()`；保留 `negative-design-lab-run1/` 首轮 `classicSplitTableWorkflow(dock)` 瞬态加载竞态负证据）。`.uno:ReinstateTrackedChangeToNext`、`.uno:ReinstateAllTrackedChanges`、`Format` 修订与受保护/复杂上下文保持禁用或未实现，`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0` 与完整 DPR2 `NOT RUN` 边界不变。

### Format > Text Shadow & Outline Font Effect bounded v1（2026-11-27）

source `23d44801ecd30ac971f8df48565afc532095793a` 在官方 Writer 25.8.3.2 `Format > Text` 子菜单第 10、11 项（`menubar.xml`）启用两项字符效果切换：`writer.shadow`（`.uno:Shadowed`，`Shadow`）与 `writer.outlineFont`（`.uno:OutlineFont`，`Outline Font Effect`）。两者严格复用 `CHAR-014`（`writer.strikeout`）既有的 Checkable `CommandRegistry` 与 `LOK IsActivePayload` 原生布尔状态管线（不新增成员变量、计时器或 IPC 消息）：`DocumentSession::commandSemantics()` 将两者归类为格式变更而非导航，`DocumentSession::command()` 与 `LibreOfficeWorker::command()` 双层拒绝非空未验证参数及 `LoadReadonly` 只读调用，`LmClassicChrome.qml` 的 `afterMenuClose` 守卫对齐 `!id` 分支，并同步更新 `ClassicReference.js`、`official-command-inventory.csv` 与 `translations/libreoffice_modern_zh_CN.ts`（采用固定 25.8.3.2 `registry_zh-CN.xcd` 标签：`阴影`、`轮廓字`）。官方 Formatting 工具栏（`textobjectbar.xml` 第 23/24 项）在默认 Classic 布局中保持 `visible: false` 隐藏，仅通过 `Format > Text` 与 Command Palette 暴露。

`.local/classic-text-shadow-outline-preflight/exact/verification.json`（`sha256: 31112e85cc1eddf537a0b8762f2662bf7eb102e2ca8cc9dad21809d296db0e98`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）记录 clean `23d4480` 的 `STRONG` 证据：`logic-hardening shadowAndOutlineStateAndArgumentGuards` **3/3**（`--offscreen`，`0` 条 `QSocketNotifier` 警告）、`design-safety` **17/17**（`--offscreen`）、`writer-formatting` 聚焦 **5/5**（含 `shadowAndOutlineFontWorkflow`、`formattingCrashAndRestart` 与 `CHAR-021` `characterFormatDialogWorkflow`）、DPR1/DPR2 聚焦 `design-lab-tests` 各 **4/4**（各 103 PNGs，`qmlWarnings=[]`，`0` out-of-window）、`validation-gui classicShadowAndOutlineFontMenuWorkflow` **3/3**（`--gui-only`）、Shared Core Smoke **5/5**（`workingPatchSha256` 为空补丁）、`validation-fixtures` **1/1**、`check-source-privacy.py` PASS（305 文件）、`test-classic-reference.py` 9/9、`test-classic-icons.py` 6/6、`binaries.sha256` 8/8；私有生产 `--gui-only`（`20261127-034254-f84837d058`，`audit.json` `VERIFIED`，6 张已检视 PNGs + `tests/verify_reset_odt.py shadow-outline-both` + `Ctrl+Z` / `Ctrl+Shift+Z` / `Ctrl+S` / 重开勾选一致 + `LoadReadonly` 禁用与原件字节不变）；授权注册 CTest `-j4`（`LC_CTYPE=en_US.UTF-8`）**38/38 PASS**（`2476.85s`，含 `writer-formatting` 190/190、`logic-hardening` 88/88、`design-safety` 17/17、`architecture-runtime` 30 passed / 0 failed / 1 skipped、`foundation-safety` 33/33、`table-split-table` 6/6、`writer-domain-state` 21/21、`design-lab-fullscreen` 3/3）+ 串行 `-j1` `design-lab` **278/279**（`1051994ms`，`captures=1118`，`qmlWarnings=[]`，`0` out-of-window，7 条已知 `DelegateModel::cancel` 控制台警告，唯一失败为历史 `classicSaveAsPickerWorkflow()`，唯一跳过为 `classicFullScreenShellWorkflow()`）；保留 `zhcn-negative/` 负证据。混选时原生 `false` 不推定全文未格式化，受保护/RTL/复杂脚本上下文未测，`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0` 与完整 DPR2 `NOT RUN` 边界不变。

### Format > Text extended case commands bounded v1（2026-11-26）

source `78651206a15346cf3445fc9a256fe53068fd6fbd` 在官方 Writer 25.8.3.2 `Format > Text` 子菜单与快捷键系统扩展启用其余 4 项拉丁大小写转换命令：`writer.changeCaseCycle`（`.uno:ChangeCaseRotateCase`，`Cycle Case`，快捷键 `Shift+F3`）、`writer.changeCaseSentence`（`.uno:ChangeCaseToSentenceCase`，`Sentence case`）、`writer.changeCaseTitle`（`.uno:ChangeCaseToTitleCase`，`Capitalize Every Word`）与 `writer.changeCaseToggle`（`.uno:ChangeCaseToToggleCase`，`tOGGLE cASE`），与已有 `UPPERCASE` / `lowercase` 共用 `CHAR-018` typed `textCase` 管线（`isTextCaseCommand(uno)` 扩展至 6 条 `ChangeCase*` 命令，不新增成员变量、计时器或 IPC 消息，双层继续拒绝 raw `.uno:ChangeCase*`，`CommandRegistry::dispatchKey()` 对禁用态 `Shift+F3` 提前消费不透传给 LOK，`LmFindBar` 仅在 `find-query` 聚焦时局部处理 `F3`/`Shift+F3`）。`LmClassicChrome.qml` 的 `afterMenuClose` epoch 守卫对齐 `!id.startsWith("writer.changeCase")`，并同步生成 `ClassicReference.js` / `official-command-inventory.csv` 与 `translations/libreoffice_modern_zh_CN.ts`（采用固定 25.8.3.2 `registry_zh-CN.xcd` 标签：`大写字母`、`小写字母`、`循环切换大小写`、`首字母大写`、`词首字母大写`、`切换大小写`）。

`.local/classic-text-case-extended-preflight/exact/verification.json`（`sha256: d8dc465363fd3dac747ef2d2c4618dd922e55ae83b0aebca87b1f9f9331b257c`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）记录 clean `7865120` 的 `STRONG` 证据：Formatting **5/5**（3 条用例+init/cleanup，含 `textCaseExtendedModesWorkflow`）、Logic **3/3**（1 条用例+init/cleanup，`textCaseGuardsAndRecovery`，`0` 条 `QSocketNotifier` 警告）、`validation-gui` **5/5**（`--gui-only`，含 `classicTextCaseMenuAndShortcutWorkflow`）、DPR1/DPR2 `design-lab-tests` 各 **7/7**（各 5 条用例+init/cleanup、20 PNG、`qmlWarnings=[]`、`0` out-of-window）、Shared Core Smoke **5/5**（`workingPatchSha256` 为空补丁）、`validation-fixtures` **1/1**、`check-source-privacy.py` PASS（299 文件）；私有生产 `--gui-only`（`20261126-154045-0a9fb84d8d`，`audit.json` `VERIFIED`，6 PNGs + `tests/verify_text_case.py` + `LoadReadonly` 全 6 项禁用与 `Shift+F3` 无操作/原件字节不变）；授权注册 CTest `-j4`（`LC_CTYPE=en_US.UTF-8`）**37/37 PASS**（`2394.07s`，含 `writer-formatting` 189/189、`logic-hardening` 86/86、`design-safety` 17/17、`foundation-safety` 33/33、`design-lab-fullscreen` 3/3、`table-layout` 3/3、`writer-domain-state` 20/20）+ 串行 `-j1` `design-lab` **274/275**（`1026542ms`，`captures=1103`，`qmlWarnings=[]`，`0` out-of-window，7 条已知 Qt 控制台警告，唯一失败为历史 `classicSaveAsPickerWorkflow()` at `DesignLabTests.cpp(19328)`，唯一跳过为 `classicFullScreenShellWorkflow()`）。显式保留负证据：`exact/zhcn-negative/`（隔离 `--offscreen` 下 `LC_CTYPE=zh_CN.UTF-8` Fontconfig 将 `sans-serif` 解析为 `DroidSansFallback.ttf` 而非 `NotoSans-Regular.ttf` 致工具栏选择器宽度扩增溢出）及初始 AT-SPI `20261126-153832-d1f93c72e6`（PyGObject `Atspi.Accessible.get_text` 遮蔽）。`Small capitals`（`.uno:SmallCaps`）与东亚全半角/假名（`Half-width` / `Full-width` / `Hiragana` / `Katakana`）保持可见禁用，`Cycle Case` 光标处非词尾空白安全拒绝且维持 `textCaseAvailable() == true`，Core no-op `.uno:ModifiedStatus=true` 维持保守 dirty，`.ts` 后续条目 `<location>` -4 行偏移不影响 `.qm` 编译/查找；`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0` 与完整 DPR2 `NOT RUN` 边界不变。

### Navigator Comments bounded v1（2026-11-26）

source `d16bc4a2586626674de10689e34d3d742798086b` 在官方 Writer 25.8.3.2 Navigator 内容树（`F5` 浮动 `classicFloatingNavigator` 与停靠 Sidebar `NavigatorDeck`，`qml/components/LmNavigator.qml`）启用复用 `.uno:ViewAnnotations` / `DocumentSession::comments()` / `goToComment()` 的 `Comments` 目录与页码/坐标跳转。`Headings`（`NAV-001`）与其余 13 类保持禁用且 0 子行（`tree.count == 18` 不变）；当文档无批注或 `commentCatalogueError` 非空时，`Comments` 禁用且无子行。每条批注保留 `✓ ` 已解决前缀、单行 `ElideRight` 换行折叠与截断悬停 `ToolTip`；`DocumentSession::commentNavigationAvailable()` 与 `LibreOfficeWorker::goToComment()` 对称围栏 `*Pending()` 并发操作、旧 epoch/catalogue generation 及 `goToComment()` 清除书签选中态。双击、`Return` 或 `Space` 跳转后保持浮动 Navigator 非模态打开并将焦点还回正文，`Escape` 关闭浮窗或折叠桌面侧栏并回焦，`390×760` 窄窗抽屉在跳转后自动收起；实时插入、删除与 `Ctrl+Z` 撤销会同步更新目录且 `LoadReadonly` 原件字节不变。

`.local/classic-navigator-comments-preflight/exact-v2/verification.json`（`sha256: b17e1c25acf894a61962aa957ec279dafa4a4ec96e4a9d87d9fab7e3cedb8f96`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）记录 clean `d16bc4a` 的 `STRONG` 证据：Formatting **8/8**（6 条用例+init/cleanup，含 `commentNavigationMultiPageWorkflow` writable/readonly）、Logic **7/7**（5 条用例+init/cleanup，含 `commentNavigationStaleAndAmbiguousGuards`，`0` 条 `QSocketNotifier` 警告）、`validation-gui` **4/4**（`--gui-only`）、DPR1/DPR2 `design-lab-tests` 各 **10/10**（各 8 条用例+init/cleanup、32 PNG、`qmlWarnings=[]`、`0` out-of-window）、Shared Core Smoke **5/5**（`workingPatchSha256` 为空补丁）、`validation-fixtures` **1/1**、`check-source-privacy.py` PASS（299 文件）；私有生产 `--gui-only`（`20261126-115605-72a2ca135d`，`audit.json` `VERIFIED`，9 PNGs）覆盖可写与 `LoadReadonly` 鼠标/键盘全流程；授权注册 CTest `-j4` **37/37 PASS**（`2399.17s`，含 `writer-formatting` 188/188、`logic-hardening` 85/85、`design-safety` 17/17、`foundation-safety` 33/33、`design-lab-fullscreen` 3/3、`table-layout` 3/3、`writer-domain-state` 20/20）+ 串行 `-j1` `design-lab` **274/275**（`1004121ms`，`captures=1102`，`qmlWarnings=[]`，`0` out-of-window，保留 `6` 条既有 `DelegateModel::cancel`，唯一失败为历史 `classicSaveAsPickerWorkflow()` at `DesignLabTests.cpp(19328)`，唯一跳过为 `classicFullScreenShellWorkflow()`）。已保留 `exact/` Step 3 EIS 驱动 `BLOCKED`（`20261126-104315-40f3e39465`）与 `exact-v2` `LoadReadonly` `.uno:StatePageNumber` `BLOCKED`（`20261126-114111-333d2d6655`，固定 25.8.3.2 `postMouseEvent` 不重发该回调而状态栏维持 `"Page 1 of 8"`，SpinBox 更新为 `8`/`4`）；`Headings`（`NAV-001`）与其余 13 类、批注 edit/reply/resolve 及 `REVIEW_DEFERRED` / `LM_NATIVE_FCITX_CASE=0` 边界不变。

### Classic normal-state chrome（2026-10-25）

source `7442202913d3ab1cdf04cf188fe4410af25ca984` 依据同机受控 Writer 25.8.3.2
与旧 Qt 生产截图之间的明确差异，移除 Classic 顶层 menu、Standard/Formatting action 和 Font Color
action 在 normal state 持续显示的圆角底板。`flatWhenIdle` 默认关闭，只有上述 Classic presentation
显式启用；字体、字号、样式 selector、对话框及 Modern/MD3 未改变。hover、pressed、checked、disabled
与 active-focus 仍来自现有真实控件/Command Registry 状态，未从截图猜测命令状态。

exact-source private offscreen `20261025-214630-5b38c0a442` **4/4 PASS**，直接检查真实 QML normal
背景/边框、focus、hover、pressed、high contrast 及 Standard/Formatting 条目。private KWin production
journey `20261025-214642-e5f0f86099` 通过真实 File menu/Open dialog 完成打开、首末页导航、关闭和重开；
五张 PNG 显示 flat normal chrome、selector boundaries、checked alignment 和 disabled feedback。排除
Human-frozen native Fcitx 的 HIGH registered gate **34/35 PASS**，唯一失败仍是既有 Save As picker。
完整官方六状态跨 toolkit fidelity 与 Reviewer/Human acceptance 继续 **REVIEW_PENDING**。

### Classic toolbar overflow（2026-10-26）

source `bb731910baa0f96ebfb89299df0e82cf88a96b48` 依据官方 25.8.3.2
`vcl/source/window/toolbox.cxx` / `toolbox2.cxx` 的 clipped-item custom-menu 行为和同机官方截图，
用 Standard/Formatting 末端固定 `»` + 原顺序 overflow menu 替换旧 Qt horizontal scrollbar。被裁剪
条目不再留在直接 toolbar 的 focus/A11y surface；separator 不进入 menu；Registry identity、enabled/checked、
dispatch 与 official source data 不变。mouse、Return、Escape focus restore 与 Accessible name 均走生产 QML。

修复后 targeted **4/4**、相邻实际 formatting paths **10/10**、Shared Core Smoke **11/11**。
registered strong gate **34/35**、exact DPR1/DPR2 各 **187/188** 和 **809 captures**，唯一失败均为
既有 Save As picker；两份 report `qmlWarnings=[]`。

后继 source `a652c3f752854ac183b90c774d4f326d92bc3271` 将 overflow 单独呈现为 280 px 上限、按实际
command/separator rows 计算高度的锚定 popup，并隐藏通用菜单的 title、Back/Close 与 fixture footer。
Formatting 中四个短标签通过既有 Registry label 暴露完整 Accessible name。production black-box journey
从真实 Standard overflow 打开 Comment dialog，又从 Formatting overflow 应用 paragraph spacing 并 Undo；
首轮 journey 因 A11y 只有模糊 `Increase/Decrease` 判为失败，修复后的六步、六截图连续旅程为
`OBSERVED`。registered gate 首轮还暴露 Insert menu 滚动到底后 Caption 行只显示 29/34 px；测试改为
按目标 index 定位，仍要求整行可见和真实 mouse activation，定向 **3/3**。最终 exact-source DPR1/DPR2
均为 **187/188**、各 **809 captures**、零 QML warning，唯一失败回到既有 Save As picker。

toolbar overflow common path 已达到 bounded v1；完整 pixel-identical VCL popup、完整 Classic/Writer 与
Human/Reviewer acceptance 继续 **PARTIAL / REVIEW_PENDING**。下一项按 0→70 收益回到可见但 partial/
disabled 的 Sidebar 普通工作流，不继续积累 toolbar 微调。

### Horizontal ruler visible v1（2026-10-25）

source `49b78d0549ec96c29bd3e0d4a3d592a0446933a3` 闭合了上一轮实际截图中的空白标尺断点。真实
LibreOfficeDev 25.8.3.2（build `f48bd21eb74b0791477f054da186b072e103d642`）在布局前给出
`pageWidth=0`，布局后才给出有效 ruler state；其 `tabs` 对象以重复空键承载 direct child objects。
实现现在等待有效 viewport/layout 后再发布首次状态，并在 64 KiB 上限和整体 JSON 语法验证后保留
所有 official tab records。QML 继续只画 read-only page/margin/ticks，使用真实 canvas geometry；当前
runtime 的 inch unit 以八分之一英寸 minor ticks 呈现，没有伪造交互 tab、indent 或 margin drag。

exact-source private KWin targeted run `20261025-205947-acea4bf1d8` **3/3 PASS**；production black-box
journey `20261025-210007-0b6cb0a7f8` 从可见产品界面完成打开、首末页导航、关闭和重开，五张实际 PNG
均再次显示 ruler。DPR2 private offscreen/software run `20261025-205829-d567f6635b` 为 **PASS**，实际
截图 2560×1640、69 ticks、1594 tick-color pixels；不推定真实 Wayland/Vulkan DPR2。首次 private KWin
DPR2 因 scale 2 使固定 virtual screen 进入窄屏响应式布局、隐藏 desktop ruler 而失败，负证据保留。
candidate strong gate 在排除 Human-frozen native Fcitx 后 **34/35**，唯一失败仍是既有 Save As picker；
Shared Core Smoke **11/11**。horizontal read-only visible v1 为 **VERIFIED**，vertical ruler 与完整交互仍
**PARTIAL / REVIEW_PENDING**。

### Horizontal ruler native-state slice（2026-10-23）

source `3ecdd6ea1c4259075045b456d095cf83b301ce53` 增加 desktop Classic horizontal ruler 的最小真实结构。
它只消费 LibreOffice 25.8.3.2 public `LOK_CALLBACK_RULER_UPDATE` JSON 中的 page/margin/unit 几何，以及
`ModernDocumentView` 已有的 authoritative document origin/width；不改 Writer zoom，也不从 QML 重算第二套页面宽度。
当前呈现限定为 read-only page band、margin 和 centimetre ticks，tabs/indents/margin drag/vertical ruler 均未伪造。
无 native state 时只保留结构高度并明确报告 unavailable。

安全 gate 仅完成应用、翻译和 Design Lab 测试目标编译，以及纯 QCore ruler parser **3/3**；Qt GUI、offscreen、
Design Lab 执行、截图、LOK callback runtime、完整 CTest 和主观视觉全部 **NOT RUN / HUMAN-GATED**。因此该切片状态为
**IMPLEMENTED / GUI VALIDATION PENDING**，不能用源码或编译成功宣称 Classic ruler 视觉/行为完成。

后继 source `5d92b7dd4f2c00adc463a56faf27d3f195168a4e` 获 Human 授权在当前 KDE/Wayland 启动生产应用。
Tester 通过可见 New 按钮创建真实 live LOK Writer；实际截图中 ruler 结构高度存在，但没有显示官方参考中的
centimetre ticks、tab/indent markers 或可解释 margin band。因此 runtime/visual claim 从纯 `NOT RUN` 更新为
**OBSERVED NEGATIVE / PARTIAL**：组件已进入生产 surface，但当前普通新文档没有取得可见 native ruler state，
不得把 parser 通过当成 ruler Feature 完成。受控图和封存报告位于 ignored
`.local/human-ux-review-20261023-01/`；run 后继因截图 ownership 事故安全停止，没有继续交互。

后继 private production 表格旅程 `20261023-132907-99a1af65a5` 使用 test-owned bus/XDG/profile/
KWin/Wayland/EIS/Spectacle 且不启动 Fcitx；九张实际截图在插行、Undo/Redo 与重开各阶段都继续显示同一空白
ruler band，无障碍描述为 `Writer ruler state unavailable`。这把问题限定为缺失初始 authoritative ruler state，
不是标尺 QML 仅在某个 fixture 中不可见。

### Index Entry edit/delete and Citation preflight — PARKED（2026-10-22）

官方 `.uno:IndexEntryDialog` 在 current index mark 上能打开 `IndexEntryDialog-edit`，安全 inspect/close 不改变
dirty/history；但 public LOK 没有当前 mark identity，且两种非受支持的 modal event scheduling 实验均造成
SIGSEGV，因此不得以可见文本猜 edit/delete target。`.uno:InsertAuthoritiesEntry` 可安全 toggle 创建/关闭
`BibliographyEntryDialog`，native state 为 enabled 且不污染 dirty/history；public callback 只有 raw window
title/id/size，没有 JSDIALOG control tree、bibliography record identity 或 typed insertion contract。像素坐标、
Tab 顺序和开发者个人 bibliography database 均不是可接受实现。两项恢复条件分别是 public current-mark
identity + supported modal action transport，以及 semantic citation controls/typed bibliography API。

### Selected-text Index Entry — bounded v1（2026-10-22）

产品 source `711d660e562540d89c4ab3aac14a6f63a02a04d6` 将官方
`Insert > Table of Contents and Index > Index Entry...` 原位置连接到 typed
`writer.insertIndexEntry`。入口仅在 current writable ordinary-body 的精确非空 native text selection
和 `.uno:InsertIndexesEntry` observed enabled state 同时成立时启用；epoch、context generation、caret/anchor、
selected text 与单 intent 在 Session/helper 双层重验，generic raw UNO、readonly、stale/late、selection
invalidation 与 helper failure 均 fail closed。

helper 不根据命令名猜成功：它要求真实 `IndexEntryDialog-insert` 中 `entryed` 与 selection 一致、type 选择
为 Alphabetical Index，并发送官方 insert response；完成还必须观察 Undo 精确 `+1`、Redo `0`。独立 ODF
oracle 验证 paired alphabetical-index mark 在 apply/redo/reopen 存在、baseline/undo 不存在，正文选择文字不变。
backend workflow/crash recovery **4/4**，原 Classic 菜单 mouse/Return、Escape cancel、Space accept、focus 与
Accessible **3/3**。test-isolation 后继 source `7dc729c` 的限定 exact gate 没有改变 Writer semantics。

collapsed cursor、entry key/apply-to-all、非 alphabetical/user-defined index、复杂/跨段/table/protected selection
和完整 native dialog parity 继续 **PARTIAL / DEFERRED**。`.uno:IndexEntryDialog` 后继现已按上方证据
**PARKED**；完整 Index management、Classic 与 Writer 仍为 **PARTIAL**。

### Checkbox Content Control contract preflight — PARKED（2026-10-22）

官方 Writer 25.8.3.2 的 `.uno:InsertCheckboxContentControl` 是无参数、可写的
`InsertContentControl(CHECKBOX)` 命令。pinned runtime 在两个独立 ordinary-body fixture 中可用且会真实
插入一个 `loext:content-control checkbox=true`；但每次插入增加两条 Undo history。第一次 Undo 只删除
control wrapper，正文仍保留 `☐` 字符并保持 dirty；blank 和已有段落两份 ODF 都由独立 XML oracle 复现。

因此 Checkbox 继续 **PARKED**，原 Classic 入口保持 disabled reference。source `352f009` 同时在
Session/helper 两层拒绝所有尚未建立 typed contract 的 Content Control raw 命令，避免内部 generic UNO
绕过该 blocker；Plain Text 的既有 typed path 不受影响。定向 regression **4/4**、writer-formatting PASS，
完整 registered CTest **33/34**，唯一失败为已登记且无依赖的 Save As picker。不得用应用侧连续 Undo
补偿原生 history；恢复条件是 public LOK 提供 atomic history 或受支持事务 API。完整 Content Controls、
Form、Classic 与 Writer 仍为 **PARTIAL**。

### Plain Text Content Control selection workflow — bounded v1（2026-10-22）

source `52c6a34258a33ece3557db66e1c67af6a0659340` 将官方 Writer 25.8.3.2
`Form > Content Controls > Plain Text Content Control` 原位置连接到 typed
`writer.insertPlainTextContentControl`。当前只在 ordinary writable body 的精确非空 native text
selection 上 enabled；Session/helper 双层绑定 epoch、context generation、native state、selection
UTF-8 bytes/SHA256 与 history，并拒绝 generic raw UNO。成功由原生 receipt、Undo `+1` / Redo `0`、
selection 保留及独立 ODF plain-text content-control oracle 共同证明，不从 QML 文本猜测选择内容。

真实插入、Undo/Redo、dirty、save/reopen、readonly、stale/late、selection invalidation 与 helper
disconnect/crash/restart 均已覆盖；原 Classic mouse、menu keyboard、focus、Accessible 和 DPR1/DPR2
工作流各 **3/3**，各两张受控截图且 `qmlWarnings=[]`。完整 registered CTest **33/34**；唯一失败仍是
长期 `PARKED/HUMAN` 的 Qt Quick Save As post-Ready picker。collapsed-cursor 原生负证据会留下
placeholder，且一次 Undo 不能恢复 ordinary clean cursor，因此该路径继续 disabled。Rich Text 与其余
Content Control variants 继续 **PARTIAL / PARKED / NOT RUN**，本 slice 不构成完整 Form 或 Writer 完成。

## Separator repair — 2026-10-10

**VERIFIED bounded presentation repair**, commit `f4baa746ad33696e717f589df9bedc48eea0126c`;
final verified source including click regression `c4f4bf5d852f3d6393065449d3ddcfa5b97771d0`;
fresh before source `5f7bcc0037dc72f69bfb5f41f30a8eda180a8fd8`. The external
[review](../agent/chrome-review.md) prompted inspection of the pinned
[Standard XML](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/standardbar.xml)
and [Formatting XML](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/textobjectbar.xml),
plus the owned official running reference described in [classic-reference](classic-reference.md).
Before repair, real QML Loader assertions reproduced 13/15 separators instead of
10/11: hidden commands left adjacent separators, Formatting started with a separator,
and both bars ended with one. The first test instrumentation error and corrected red
assertion are retained separately; neither is replaced by the final pass.

`LmClassicChrome.qml` now normalizes the filtered display list only. It removes
leading/trailing separators and merges adjacency without inventing boundaries or
changing the original reference arrays, visible command objects/order, Registry or
enabled/checked state. All 32/28 visible commands remain, including disabled entries.
Six original reference/inventory/extractor/Registry file hashes and all 64 SVGs remain
unchanged. This is a visual/structural bug fix, with no new Writer commands.

Actual QML tests check both bars' exact group boundaries, Loader geometry/state and
ten rendered edge cases. Classic assertions run in 96 skin/density/light-dark/width/
language combinations at each actual Qt offscreen DPR 1/2, and on the live LOK Writer.
Final fresh complete CTest **13/13, 166.86s**; Design Lab **19 passed, 0 failed/skipped**,
**230 PNG at each DPR**, zero QML warnings. All 219 common before/after captures were
compared: 114 non-Classic images are pixel-identical; all 105 Classic differences lie
within the two toolbar bands, including live Writer. Official, live Writer before/after,
Tablet and dark Touch Chinese Phone representatives were visually inspected locally.

Ignored `.local/classic-separators-2026-10-10/verification.json` indexes source identity,
logs and 460 final PNG hashes; `before/`, `after-final/`, `after-final-dpr2/`, `pixel-comparison-final.json`
and `negative-evidence.json` retain the evidence. These are local, not published images;
clones must regenerate missing evidence. Run `check-handoff.py --require-local-evidence`
to audit saved results; it does not itself run application regression.

The single external text re-review accepted the bounded fix based on records, retained
visual HOLD, and asked about actual click dispatch. The existing live Writer test now
clicks Formatting Bold and Standard Undo, checks exact Registry identities, native
checked true→false and confirmed dirty state. Focused live QML **4 passed**, then
complete regression was repeated on the final source. External review received only
the earlier f4 records; it did not independently inspect the later click test or PNGs.

Human visual acceptance, full Classic parity, VCL button states/chrome, Formatting
fixtures and physical high DPI remain **PARTIAL / NOT RUN**. Architecture remains
**ACCEPT WITH CONDITIONS**. Next candidate: collect comparable official normal/hover/
pressed/checked/disabled/focus button geometry before a separate bounded chrome change.

### Character Highlighting contract preflight — 2026-10-15

The official Classic Formatting slot remains visible but disabled. Pinned
25.8.3.2 Writer/SVX sources establish `.uno:CharBackColor`, its desktop
`CharBackColor.Color:long` property, and the No Fill behavior. Actual native
callbacks on LibreOffice-reserialized controlled ODTs distinguish yellow, cyan,
mixed, and uniform full-selection state. However, the official property and
three bounded compatibility variants all produce no writable mutation, history,
dirty transition, or ODF change; read-only also remains unchanged. A uniform
single-paragraph run rules out mixed selection as the cause.

This is a **PARKED native mutation contract**, not a completed UI feature. No
Registry entry or color picker was added, and the disabled fixture still does
not count as Writer functionality. Source hashes, six mutation attempts, ODF
oracles, and negative probe evidence are indexed by [STATE](../agent/STATE.md).
The next independent 0→70 candidate is the official Format > Text uppercase and
lowercase workflow; complete Formatting and Classic parity remain **PARTIAL**.

### UPPERCASE / lowercase bounded v1 — 2026-10-15

**VERIFIED bounded Writer workflow**, product source `13c6b28`. Fixed
LibreOffice 25.8.3.2 SDI/handler sources and the manifest-pinned runtime agree
that `.uno:ChangeCaseToUpper` and `.uno:ChangeCaseToLower` are argument-free
writable text commands. Neither publishes a useful state callback, so their
availability comes from the current epoch, exact A11y text context, native
writable/readonly state and the existing pending-operation fences; the UI does
not invent a checked or selection value.

The typed API covers ordinary selected text and a collapsed caret's current
word. It rejects raw UNO dispatch, stale epoch/context, duplicate pending work,
readonly documents and helper failure. Selection conversion, Undo/Redo, dirty,
save/reopen, helper restart and exact ODF text were exercised while preserving
bold, italic and hyperlink identity. The original Classic `Format > Text`
entries 16/17 now dispatch through the Registry; mouse, Return, focus restoration,
Accessible names and disabled readonly state were checked in the actual QML
shell. Representative menu, upper, lower and readonly PNGs remain in the ignored
evidence bundle indexed by STATE.

Targeted Writer tests and actual Classic UI tests pass, as does the isolated
Shared Core Smoke. The exact-source private KWin/DBus/Fcitx CTest is **18/18**.
Full DPR1 is **113/113** with 576 captures; DPR2 broad **112/113** reproduces only
the PARKED Qt Quick Save As picker, and the same matrix excluding that one
unrelated function is **112/112** with 565 captures. Both reports have zero QML
warnings. The earlier shared-desktop focus/Fcitx failure and a wrong-primary-fixture
run remain negative evidence. Core can mark an already-target-case word modified
without adding Undo; the application deliberately preserves that native dirty signal. Cycle Case,
Sentence case, Capitalize Every Word, tOGGLE cASE and Asian-width/kana commands
remained disabled at `13c6b28` and required independent contracts (subsequently, `7865120`
enabled `Cycle Case (Shift+F3)`, `Sentence case`, `Capitalize Every Word`, and `tOGGLE cASE`
as documented in *Format > Text extended case commands bounded v1（2026-11-26）* and `CHAR-018`;
`Small capitals` and Asian-width/kana commands remain disabled). Complete Formatting and
Classic parity remain **PARTIAL**.

## Task-pool v2 — 2026-10-11

Verified application source: `b62b428e0a6d9e52faedddfcdffc522fefd412b5`.
Formatting's 25 non-selector visible entries now use their original Colibre SVGs,
including installed alias resolution. All 50 light/dark files match the pinned release
tag; [formatting provenance](classic-format-icon-sources.json) complements the unchanged
64-file Standard inventory. Source, installed packs and the actual application RCC object
agree on all 114 hashes. Disabled paragraph/font/size selectors remain fixtures. No new
UNO dispatch, argument contract or command ordering is implied by these icons.

Adjacent actual QML/LOK interaction checks exposed two concrete defects: a visually
checked Bold button did not expose its accessible checked state, and Return did not
activate the focused toolbar button. The shared Registry now declares the six existing
verified toggles as checkable metadata; native callbacks still determine checked/enabled.
Classic exposes these states and uses the Qt button activation path for Return/Enter,
as [official ToolBox::KeyInput](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/vcl/source/window/toolbox.cxx#L4403)
does for Return. Tab/Shift+Tab, Space/Return/Enter, Accessible press, exact native Bold
dispatch/checked transitions, menu Escape/focus restoration and read-only non-dispatch
were exercised with an owned Writer document. Modern components were not redesigned.
This is a real interaction/semantic improvement, without claiming full screen-reader support.

Fresh full CTest **13/13 (170.08s)**; Design Lab at actual software/offscreen DPR 1/2
**20 passed, 231 PNG, zero QML warnings per DPR**. The original 19 cases/data rows remain;
the new live keyboard test adds one. In 230 common captures, 117 are pixel-identical and
113 change; all 114 non-Classic images are identical. The live document body is identical,
with the changed bounding box restricted to the Formatting icon strip. Actual official,
before/after, dark, touch/Chinese, phone and live captures were inspected locally.
Ignored `.local/autonomy-v2-2026-10-11/verification.json` indexes the source/log/462-image
identities, before/after pixel comparison and preserved negative evidence. Publisher
dry-run selects 16 images; `published=false`. No current preview URL is claimed published.

### Remaining structure candidates

| Class | Observable gap and source | Safe next action |
| --- | --- | --- |
| A: bounded evidence-backed | Formatting placeholder identities and Classic accessible/Return defects were confirmed by the pinned resources and actual QML/LOK | Fixed above; retain original disabled entries and separator regressions |
| B: needs calibration/research | Rounded button plates, disabled opacity versus grayscale, split arrows, density and menu geometry differ from the owned GTK3 reference; scale is not fully calibrated | Collect six official button states and scale/geometry before changing presentation; current native control unavailable |
| B: needs native behavior contract | Horizontal/vertical rulers, status fields and full Sidebar/Navigator are absent or incomplete; official XML and owned screenshot show their locations | Establish document geometry/state/interaction contracts; do not promote static reference slots to real features |
| B: adaptation | Horizontal scrolling and phone menu/drawer preserve commands but differ from desktop VCL resizing | Compare controlled minimum window/overflow behavior before changing existing adaptive layouts |
| C: product decision | Branding, document tabs and lab/development navigation occupy extra space above official reference regions | Decide where development/navigation controls belong; do not remove functional entrances to improve screenshots |

TASK-07 is a partial, classified gap audit, not a claim of new ruler/status/sidebar behavior.
TASK-04 is BLOCKED and TASK-05 NOT RUN: current supported control surfaces expose Chrome
only, with native app control disabled. The historical reference is Dev f48, not proven
binary-equivalent to release 8ca; new hover/pressed/focus observations were not fabricated.
TASK-08 preflight is [recorded separately in the existing reference](classic-reference.md#formatting-command-preflight--2026-10-11).
External review this batch is NOT RUN / visual REVIEW HOLD. Full Classic remains
**PARTIAL**, architecture **ACCEPT WITH CONDITIONS**.

### v3 mouse formatting and typing — 2026-10-11

Actual QML + owned Writer reproduced a typing-target defect: clicking Classic Bold
moved active focus from the document to the toolbar button. Classic toolbar buttons
now use Tab focus, preserving mouse typing and existing keyboard/Accessible activation;
shared Modern buttons, command order, identities and separator normalization are unchanged.
The new native test checks one dispatch, Core checked state, document focus, subsequent
text and confirmed dirty state. Existing Tab/Shift+Tab/Space/Return/Enter/Accessible/readonly
regressions also passed. Before/after evidence and final full-suite identity are indexed
by [STATE](../agent/STATE.md); full Classic remains PARTIAL.

### Native font selectors and adjacent failure paths — 2026-10-12

Source `504eb25` adds real editable font family/point-size selectors in the original
Classic positions. Official typed properties and native mixed/default ambiguity are
documented in [runtime contract](../runtime-contract.md); no catalogue value substitutes
for selection state. Controlled Writer tests cover initial/cursor/mixed state, typed input,
Undo/Redo, confirmed dirty, save/reopen with Unicode paths, readonly and helper crash/restart.
Actual QML tests cover Return, Escape, invalid input without dispatch, popup selection,
exactly one dispatch, Tab/Shift+Tab, Accessible names and returning focus to the document.

Three evidence-backed adjacent defects were fixed: save-copy left Core modified state
inconsistent with editor ownership; stale-lock view readonly needed EditDoc as well as
load readonly; long-to-short document switching retained an out-of-bounds scroll position
and produced an empty canvas. Original failures remain in ignored evidence.
Fresh full CTest **14/14** and DPR 1/2 **23 passed / 251 PNG / zero QML warnings each**
are indexed by STATE. Representative edited/invalid/dark-touch captures were inspected.
Core font catalogue and CJK/complex-script/protected-section formatting remain unverified;
paragraph style is still disabled. External Feature review PARKED pending the trusted fixed
Reviewer locator; Human/full Classic visual acceptance remains HOLD.

### Native catalogues and existing paragraph styles — 2026-10-12

Source `bb45801` replaces Qt font suggestions with the document-native Core catalogue
(734 families here) and connects the existing StyleApply position to 128 native paragraph
style names. Values remain callback-only. Typed internal Style / observed display Template
names, cross-paragraph application, Undo/Redo, dirty, two saves/reopens, readonly, actual
QML Enter/popup/Tab/Accessible/focus and unavailable popup cleanup are verified. Unknown
names never create styles. Style management and localized catalogue display mapping remain
unimplemented; the representative StyleApply value does not prove selection uniformity.

Model installation no longer substitutes its first font for an unknown native value;
unedited Tab traversal no longer dispatches a formatting command. Original failures and
stale async mixed-style observations are retained. Helper trace confirms the named-style
fixture lacks initial font/size callbacks until cursor movement; supported state bootstrap
is PARKED, so overall font completeness stays PARTIAL.

Fresh CTest **14/14 (229.75s)**; formatting **11 passed**; DPR 1/2 **24 passed / 257 PNG /
zero QML warnings each**. [STATE](../agent/STATE.md) indexes all 514 hashes, runtime and
negative evidence. Five controlled style PNGs are [published by exact source identity](https://github.com/Axiaobo7788/libreoffice_modern/tree/ui-previews/bb45801dca42eaee893a3099050f9803d8060424).
Codex inspected initial/applied representatives; this is not VCL pixel or Human visual
acceptance. Next READY is real bullets/numbering, using official source and native preflight.

### Native default lists — 2026-10-12

Source `09dd849` connects only the official DefaultBullet/DefaultNumbering entries in
Formatting and Format menus to the single Registry. Native bool observations gate
availability/checked; readonly and helper loss disable them. Official source and native
mixed-selection tests establish the false state for a nonempty unlisted paragraph;
applying/Undo/Redo faithfully retains Core behavior rather than a fabricated mixed flag.
Actual QML mouse clicks, Ctrl+Z/Shift+Ctrl+Z/Ctrl+S, document focus, Accessible checked/
disabled, save/reopen and readonly refusal pass. Original command order, visibility,
10/11 separators, all resources and upstream hashes stay unchanged. Saved native ODTs
independently contain two bullet items, two numbered items, or no list after toggling off,
with both original paragraphs retained.

Fresh CTest **14/14 (251.21s)**, formatting **13 passed**, DPR 1/2 **25 passed / 261 PNG /
zero QML warnings each**. [Four controlled list images](https://github.com/Axiaobo7788/libreoffice_modern/tree/ui-previews/09dd84953f599832f839329bf25c6473ee6067bf)
and manifest are published; STATE indexes all 522 local image hashes. The incorrect test
function name and Accessible label expectation are preserved separately; exact official
Ordered/Unordered List labels now pass. Codex inspected the actual numbering canvas.
Only flat default lists are verified; nested/custom/restart/continue/protected-context
behavior remains PARTIAL. Next READY: official line-spacing presets and their state
contracts, especially the uninitialized SpacePara115. Milestone and full Classic remain PARTIAL.

### Native line-spacing presets — 2026-10-12

Source `13a9f13` connects the original Format > Spacing entries for 1 / 1.5 / 2 to
observed native boolean states. All official sources, menu hierarchy/order/visibility
and toolbar separators are unchanged; SpacePara115 and the generic LineSpacing dialog
remain disabled. Mixed/custom spacing can leave all three flags false. Initial status
is not fabricated; unavailable/readonly/crash disables commands. Successful menu
formatting returns document focus; Escape preserves menu navigation.

Native preflight and Registry tests verify mixed paragraphs, Undo/Redo, confirmed dirty,
save/reopen and exact ODT line-height 100/115/150/200 percent with original fixture text.
Actual QML mouse, Return/Space, Accessible checked/disabled, native reopen state and
12 skin/density/dark combinations plus 800/390 narrow menus pass. Fresh full CTest
**14/14 (281.48s)**, formatting **15 passed**, Design Lab DPR 1/2 **26 passed / 280 PNG /
zero QML warnings each**. [Five selected controlled images](https://github.com/Axiaobo7788/libreoffice_modern/tree/ui-previews/13a9f13e53fb9279d5e5067a4a5ec14d0b3cda4f)
and manifest are published; STATE indexes 560 local PNG hashes. Codex inspected reopened
and Phone menu images. Test readiness errors and incorrect remembered XML text remain
negative evidence; the corrected check compares exact original fixture text.

This closes a bounded preset workflow, not arbitrary paragraph spacing or the entire
Formatting Feature/Milestone. Next READY: paragraph spacing Increase/Decrease, whose
preflight showed real ODT changes despite result.success=false; preserve dirty and
verify the actual native workflow before connecting. Initial font bootstrap and
Human/fixed Reviewer gates remain separately PARKED.

### Native paragraph spacing increments — 2026-10-12

Source `55529ee` connects the original Increase/Decrease paragraph-spacing entries.
Native EnabledPayload controls availability, including zero, maximum and mixed-margin
selection. Official argument-free actions move upper/lower margins by 57 twips and
clamp at 5670; the unchanged native command result can report false after real mutation.
Dirty/save protection therefore retains authoritative native modified state and generations.
Official short Labels remain in reference data; full ContextLabel/TooltipLabel supplies
accessible names. Original command order, separators, resource/source identities remain.

Fresh full CTest **14/14 (306.10s)**, formatting **16 passed**, Design Lab DPR 1/2
**27 passed / 286 PNG / zero QML warnings each**. Actual toolbar mouse after horizontal
navigation, Return, native mixed/readonly/zero disable, Undo/Redo, crash reset and four
save/reopen values pass. Saved ODTs independently contain upper/lower margins
**57/114/57/0 twips** in both paragraphs and exact original text. Existing toolbar keyboard
focus policy is retained; no automatic document-focus claim is made for toolbar Return.
[Five controlled live images](https://github.com/Axiaobo7788/libreoffice_modern/tree/ui-previews/55529ee7d176a1ccb4c10166a251bdd06f6197e5)
include before/increased/reopened/mixed/readonly. Codex inspected increased and mixed PNGs.
The earlier out-of-window click and click before Flickable stopped remain negative evidence.

This closes the bounded increment workflow; arbitrary paragraph formatting and the whole
Milestone remain PARTIAL. Source `75886ab` and focus-order test sync `11c40e4` subsequently
connect the original Classic Update button and Styles menu entry to an argument-free typed
`.uno:StyleUpdateByExample` path. It requires a collapsed caret, the current observed native
named style and exact epoch/context; exact Undo `+1` is the mutation oracle. Real LMBodyA
propagation to two paragraphs, Undo/Redo, dirty, save/reopen, readonly, stale/mixed rejection,
helper restart, mouse/Space/focus/Accessible and an independent ODF oracle pass. Exact CTest is
**22/22**, Writer Formatting **98/98**, Design Lab **126/126**, and targeted software DPR2 is
**3/3** with three generated captures and zero report QML warnings; Codex inspected the applied
DPR2 image and the earlier DPR1 ready/applied/readonly triplet. The first exact gate's stale
Tab-order failure and an invalid default-style no-op assumption remain negative evidence.

This is a bounded current named-style update, not complete style management. Default-style
semantics, Style New/Edit/manager dialogs, localized display mapping and complex selections remain
DEFERRED / PARTIAL. Next READY is an official-source plus native runtime contract preflight for
`.uno:StyleNewByExample`; its style-name/dialog behavior must not be inferred from Update Style.

Source `fb5ccf4` and focus-order sync `0a61a16` now close that bounded paragraph-style creation
slice. LibreOffice 25.8.3.2 `sfx.sdi`, the toolbar controller and Writer handler establish
`.uno:StyleNewByExample` with `Param:string` plus paragraph `Family:short=2`; the no-argument form
opens LibreOffice's own dialog and is not used as a mutation shortcut. The Qt dialog validates a
unique native catalogue name, then the session/helper recheck writable collapsed-caret context,
epoch, text generation, native selection and history before dispatch. Pinned Core reports
`success=false` and creates three native history entries in the controlled fixture, so success is
proved by the exact new live-catalogue name, forward Undo history and cleared Redo rather than an
invented `+1` assumption.

Real Writer tests cover raw/duplicate/stale/mixed/readonly rejection, creation, Undo/Redo, dirty,
three save/reopen phases, helper disconnect/restart and an independent ODF style/content oracle.
The original Styles menu and Formatting `New` button share the typed workflow; mouse, keyboard,
modal shortcut guards, focus, Accessible names and readonly disabled state pass. Writer Formatting
is **99/99**. The first exact registered CTest was **21/22**: the complete Design Lab run retained the
known Save As picker failure and exposed one stale focus-order expectation. After synchronizing the
official Paragraph Style → Update → New → Font Name sequence, the affected pair is **4/4**; a single
justified test-sync rerun then passed CTest **22/22** and Design Lab DPR1/DPR2 **126/126** with 618
captures each and zero QML warnings. Shared Core Smoke is **11/11**. The first failure remains in
ignored evidence; current verification identity and hashes are indexed by STATE.

This remains paragraph-style creation v1. Character/list/page style creation, Edit Style, the full
style manager, localized display mapping and complex/protected selections are **DEFERRED / PARTIAL**;
complete Classic and Writer are not claimed.

Source `5409161` completes a bounded real paragraph-family Styles sidebar and typed deletion slice.
LibreOffice 25.8.3.2 `StyleList.cxx`, `templdlg.cxx`, `templatepanel.ui` and
`stylecontextmenu.ui` establish family selection, list activation and the New/Edit/Hide/Show/Delete
context-menu structure. Qt now shows the live paragraph-style catalogue rather than fixture rows;
single-click selects, Enter/Space applies through the existing typed StyleApply path, and the row
context menu exposes verified New and Delete while Edit remains disabled.

The Delete path uses `.uno:DeleteStyle` with `Param:string` and paragraph `Family:short=2`, guarded
by exact document epoch, catalogue generation, writable native context and one pending operation.
Success requires the target to disappear from a fresh catalogue, native Undo history to advance and
Redo to clear. The built-in `Title` no-op stays clean. Real tests cover raw/stale/missing/readonly
rejection, Undo/Redo, dirty, save/reopen, helper disconnect/restart and an independent ODF oracle.
The public catalogue does not expose `IsUserDefined` or `IsUsed`; the UI therefore confirms every
deletion and warns that paragraphs may be reassigned instead of guessing metadata.

Four related native style workflows pass **6/6**; four QML workflows pass separately **3/3** each;
Shared Core Smoke passes **11/11**. The first full registered run was **21/22**, retaining an obsolete
scale fixture assumption after production Styles replaced the fixture. Moving the 50,000-row fixture
to Models & scale Lab then passed the target **3/3** and full Architecture Runtime **2/2**. The final
source registered CTest is **21/22** in 1105.20s: only the independently PARKED Qt Quick Save As
post-Ready selection fails; all other 21 suites pass. Excluding that single Human-bound function,
software DPR1/DPR2 each pass **127/127** with 621 captures and zero report QML warnings. Cleanup
stdout still retains incubation warnings, so repository health remains qualified. Three real
1440×900 software DPR1 application captures cover ready/deleted/readonly. Offscreen synthetic
double-click did not reliably trigger the delegate; production double-tap remains present, while
pointer selection + keyboard apply and the actual right-click deletion path are verified. This
testing limitation is **DEFERRED P2** rather than presented as mouse-double-click proof.

Edit Style opens Core's generic `TemplateDialog2`, but public LOK exposes no bounded property action
transport that Qt can verify; it is **PARKED**. Other style families, filters, Hide/Show, preview,
localized display mapping and the complete manager remain **PARTIAL / DEFERRED**. Select, Update,
New, Delete and the real paragraph list form the bounded ordinary-user paragraph-style Product Batch;
complete Classic and Writer remain **PARTIAL**.

### Native list-level indent slice — 2026-10-12

Source `0a8c3b3` connects original IncrementIndent/DecrementIndent entries only when
observed native list context and EnabledPayload permit. Official identity/order/icons/
reference sources are unchanged; ordinary paragraph indentation is explicitly disabled.
Two boundary experiments retained native Increase enabled after 16 increments, while
serialized paragraph margin reached 14.1752in and caret x clamped at page width. Official
IsMoveLeftMargin reads RES_LR_SPACE but MoveLeftMargin changes RES_MARGIN_TEXTLEFT;
a guessed Qt viewport limit would conceal this contract gap. Plain paragraph path PARKED
until a reliable native boundary or matching Core fix is verified.

Real bullet/number list levels, Undo/Redo, confirmed dirty, Unicode-path save/reopen,
minimum/maximum disable, readonly/crash and actual toolbar mouse/Space/Accessible
pass. Independent ODT inspection confirms both original paragraphs at depth 2/2 for
bullet and number, and 10/10 at maximum. Readonly Core checked=false is retained even
when rendered document contains a list; injected stale writable callbacks cannot bypass
readonly guards. Tooltip/Accessible description states the list-only limitation.

Fresh CTest **14/14 (329.99s)**, formatting **17 passed**, Design Lab DPR 1/2 each
**28 passed / 292 PNG / zero QML warnings**, all original coverage retained. Source
dc60007's first full run **12/14** remains archived: new readonly-state expectation and
a misplaced added crash assertion were corrected without weakening original tests.
[Five controlled images](https://github.com/Axiaobo7788/libreoffice_modern/tree/ui-previews/0a8c3b34f7b6b56f28184c92b66b531e5ce746a9)
cover base/nested/reopened/plain-disabled/readonly; Codex inspected nested/readonly PNGs.
Published through existing prepare/report/PNG validation; full CLI dry-run NOT RUN.

This is bounded list-level capability, not generic indent, advanced list customization or
Milestone completion. Next READY: native paragraph alignment workflow including the
original JustifyPara slot; existing left/center/right dispatch tests are insufficient for
full mixed-state, Undo/save/reopen and failure-boundary acceptance.

### Native paragraph alignment — 2026-10-12

Source `ac40e6e` connects the original JustifyPara slot and official Ctrl+J; existing
left/center/right identities and shortcuts are retained, with native boolean observation
plus ready/writable/text-context gates. Argument-free Writer handlers and all four
IsActivePayload subscriptions match the release tag and current Dev revision byte-for-byte.
Original XML, SVG, order and separators are unchanged. Mixed paragraph alignment can
leave all four native flags false; no default or aggregate value is invented.

Initial uniform state, cursor changes, mixed selection, Undo/Redo, confirmed dirty,
four Unicode-path save/reopen states, readonly/stale callbacks, malformed state and
crash cleanup pass. Actual QML mouse, Ctrl+J, Tab/Shift+Tab, Return, Accessible press,
12 skin/density/dark combinations and 800/390 high-contrast Chinese-width navigation
pass. The original shortcut stress assertion increases exactly by one to 3015.
Saved ODTs independently contain start/center/end/justify in both original paragraphs.
Fresh CTest **14/14 (353.32s)**, formatting **18 passed**, Design Lab DPR 1/2 each
**29 passed / 298 PNG / zero QML warnings**, original coverage retained.
[Five controlled images](https://github.com/Axiaobo7788/libreoffice_modern/tree/ui-previews/ac40e6e5d017d8f58c6645e04a452596faf44d56)
cover initial/mixed/justified/reopened/readonly; Codex inspected the actual justified
canvas. Full matrices stay local; publisher prepare validates full reports and PNGs,
CLI dry-run NOT RUN. RTL/protected/special HTML contexts and whole Milestone remain PARTIAL.

Task DONE triggered native ResetAttributes preflight: four saved phases preserve named
styles and original text while direct 18.5pt returns to inherited 12/18pt and back through
Undo/Redo. This is PARTIAL backend evidence, not an implemented UI workflow. Next READY:
readonly, language/link preservation and a real Clear Direct Formatting toolbar slice.

Clear-formatting preflight extension (backend only): four boundary ODTs retain fr-FR in
every nonempty text run, the controlled hyperlink, original text and named styles across
direct/reset/Undo/Redo. A separate real readonly document reports native ResetAttributes
disabled and frontend suppression leaves dirty=false with no command result. Direction
callbacks were not observed. The hashed ignored index is in STATE; Registry, toolbar,
Ctrl+M, collapsed/no-op and UI lifecycle remain READY / NOT RUN, not implemented.


### Clear Direct Formatting — 2026-10-12

The existing official `.uno:ResetAttributes` positions now share the real
`writer.clearDirectFormatting` Registry identity and official Ctrl+M shortcut.
The [25.8.3.2 handler](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/shells/textsh1.cxx)
and native EnabledPayload establish argument-free dispatch and availability;
original XML/SVG/order/visibility/source hashes are unchanged. Missing/invalid state,
readonly and helper loss disable the entry. An unavailable Ctrl+M is consumed without
raw-key fallback. Toolbar Tooltip/Accessible.name uses Clear Direct Formatting.

Actual native tests combine font family, 18.5pt, bold, center alignment, 1.5 line spacing
and a level-two bullet list. Clear/Undo/Redo and seven saved phases are independently
checked in CTest against serialized ODF: named styles LMBodyA/LMBodyB and their 12/18pt
definitions, original text, fr-FR and the controlled hyperlink survive. Reset restores
inherited Serif sizes, normal weight, left alignment and 1.0 spacing; existing list
identity/depth stays intact. At a collapsed caret inside Alpha, the measured Core
contract clears that word's character formatting while surrounding words retain theirs;
Undo/Redo/save/reopen verify that boundary. This is not a generic assertion for all
cursor positions or document contexts.

Native no-op calls at collapsed/selected inherited-style text report ModifiedStatus=true
while Undo remains disabled. The application retains dirty and close protection until
save; it does not invent a clean state. The fixed external Reviewer withdrew its no-op
clean-state recommendation after this evidence. Its new useful suggestion was the
cross-format composition regression above; it has not reviewed this implementation.

Actual QML mouse/Tab/Shift+Tab/Space/Return/Accessible/Ctrl+M/Escape, readonly, both skins,
three densities, Light/Dark, Chinese high contrast and 800/390 widths passed targeted
checks. Before/after/reopen/phone/readonly PNGs were inspected. Initial font-family
fixture arrangement uses an already verified typed native command, not a claim that
inherited-font bootstrap is solved. Earlier async readiness and narrow-toolbar test
failures are preserved; the latter was fixed by real scrollbar positioning, without
weakening geometry assertions or changing product layout. Exact full regression source
and results remain in STATE. Tables/protection/RTL/complex scripts are NOT RUN; the
complete formatting Milestone and Classic product remain PARTIAL.


### Native Strikethrough — 2026-10-12

The existing official `.uno:Strikeout` Formatting and Format > Text entries now share
`writer.strikeout`, the original Colibre SVG and official Strikethrough label.
[25.8.3.2 SvxCrossedOutItem](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/sdi/svx.sdi)
Toggle and Kit IsActivePayload support argument-free dispatch and native checked state;
no new shortcut or JSON argument is invented. Invalid/absent state, readonly, context loss
and helper lifecycle disable it. XML/order/visibility/source hashes stay unchanged.

Native on/off, cursor and mixed range semantics, collapsed current-word behavior,
Undo/Redo, dirty, save/reopen and serialized single-line attributes are checked with the
same independent ODF preservation checker. Original text, named styles, inherited
font family/size, fr-FR and hyperlink must survive. A mixed selection is the measured
native false state, not a claim that all its text is unformatted. Clear Direct Formatting
combination regression now includes Strikethrough and must remove/undo/redo it correctly.

Actual QML mouse/keyboard traversal/Space/Return/Accessible, Undo/Redo, save/reopen,
readonly, two skins/three densities/Light-Dark/high-contrast Chinese/800-390 widths were
run; exact candidate full regression identity is in STATE. The original failed redo
ODF expectation is preserved: native redo restores solid, so the phase oracle was
corrected rather than weakening the saved-attribute assertion. Full double-line/custom,
protection, RTL and complex scripts remain NOT RUN; complete Classic/Writer stays PARTIAL.

The first targeted PNG exposed an evidence bug: pending=0 preceded the first paint,
and selection-text replies preceded deferred font-state callbacks. The final test
waits for an actual tile/page and native FontHeight=0 before capture. The standalone
probe confirms mixed inherited fonts from both cursor directions; an unpaired key-up
does not change the result. This does not solve initial inherited-font bootstrap.
Full sourcec0 CTest 14/14, formatting 21 and DPR 1/2 each 31/308 passed; all 96 Classic
fixture combinations are pixel-identical to sourcedbe. Eight new saved ODTs were
checked; wrong line style/type fault samples failed. Five owned images are published
via the existing publisher prepare; full CLI dry-run and new external review NOT RUN.

At this checkpoint, the next candidate was the existing official Superscript/Subscript
entries, with a six-save native preflight. The subsequent implementation and remaining
boundaries are recorded below; the earlier preflight does not count as UI completion.

### Native Superscript / Subscript — 2026-10-12

Two existing official Format > Text and Formatting entries now map to the shared
Registry. [Writer ExecCharAttr](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/shells/txtattr.cxx)
implements argument-free toggle and mutual exclusion; Kit IsActivePayload owns both
checked states. Original command order, SVGs, visibility and reference identities
remain intact. No guessed JSON arguments or new accelerator are introduced.

Native mutual exclusion, off/Clear, cursor/current-word, mixed-range booleans,
Undo/Redo, dirty, nine saved ODTs and reopen are verified by the same independent
preservation checker: automatic super 58% / sub 58% / normal position, exact original
text, named styles, inherited fonts, fr-FR and hyperlink. Invalid state, readonly and
helper crash disable both entries. Actual mouse/Tab/Shift-Tab/Space/Return/Accessible,
body focus, save/reopen, two skins/three densities/Light-Dark/high contrast and
800/390 widths are exercised; exact full candidate source/results are in STATE.

The first GUI test incorrectly expected Chinese names from the English Classic
reference. The failure is retained; reference labels are asserted, not translated
without an official localization baseline. Full command-name localization remains
PARTIAL. The added saved-document workflows justify a 240s total formatting-suite
deadline, after the preceding 21-case suite measured 162.83s; per-operation failure
limits and all correctness assertions remain unchanged. Wrong super/sub sign ODF
fault is rejected. Manual position/relative size, protected/RTL/complex scripts and
new external review are NOT RUN. Complete Feature contexts/Milestone remain PARTIAL.

Full source3e62679 CTest 14/14 and formatting 22 passed; offscreen/software DPR 1/2
each 32/313 passed with zero QML warnings. Nine new saved ODTs are independently
checked; the 96 Classic fixture combinations in each DPR are pixel-identical to
sourcec0. Five controlled live Writer images are published through the existing
publisher prepare; complete CLI dry-run NOT RUN. Full CTest uses isolated virtual
Wayland/Fcitx, including a controlled non-first candidate; it does not certify shared
physical desktop stability. Current exact evidence identity is in STATE.

The next task returned to FontHeight/CharFontName's mixed-script contract, after three
character-format slices. Existing verified `FamilyName` string and `Height` float
arguments change both Western/Asian attributes on a controlled Latin/CJK selection;
four saved ODTs prove size Undo/Redo and preserved Chinese text/style/language/link.
The native query after real cursor navigation also reflects the reopened value.
At that preflight checkpoint, inherited-font bootstrap, actual CJK selector/render,
glyph fallback and complex scripts remained PARTIAL / NOT RUN. Wrong standalone `FontName` argument
returned success without modification; the diagnostic and dirty/unknown guard are
preserved, rather than using a success flag as proof of editing. The Registry contract
was already correct and was not changed by this preflight.

### Mixed Latin / CJK font selectors — 2026-10-12

source50c99e3 adds generated owned fixtures and persistent tests, without changing
product QML/C++/runtime or command identity/arguments. The actual Classic editors show
native mixed 0/empty, accept family/size once, restore body focus and checked saved
values after real navigation on reopen. Size Undo/Redo, readonly/Accessible and exact
Chinese selection text are exercised. Four saved ODTs independently assert effective
Western/Asian family and 12/18 versus 20/24 inherited sizes, uniform 18.5, named styles,
fr-FR and hyperlink. The checker uses the French text range's position, so merging a
Chinese run cannot mask lost language; wrong Asian size and lost-language faults fail.

Full CTest 14/14 (429.20s), formatting 23 and DPR 1/2 each 33/317 pass; each DPR's 96
Classic fixture combinations remain pixel-identical to source3e. Four controlled live
images are selected through the existing publisher prepare; full CLI dry-run and new
external review NOT RUN. Glyph fallback identity, physical HiDPI, CTL/RTL/protection,
inherited-font bootstrap and complete Feature/Milestone acceptance remain open.

The earlier family Undo/cursor preflight is now persistent in source7845e4d native and
actual QML tests: Latin12 → Asian20 (actual selected “中”) → Asian24 → Latin12 remains
clean, and native family Undo/Redo returns mixed → applied. No production command or
selector behavior changed. Source d3820ec also checks combined Bold/Italic/Underline
through four saved ODT phases, Clear/Undo/Redo and applied-copy reopen, together with
actual QML checked states. The inherited InternetLink underline is retained after
Clear; wrong italic/underline ODT faults are rejected rather than weakening the oracle.

Related Feature Gate ran full formatting 23 passed and three QML functions (5 including
init/cleanup), 46 saved ODTs and ten images. Only the subsequent v1 closure checkpoint
ran full CTest 14/14 and DPR1/2 each 33/317. Six controlled live images were preserved
through existing publisher prepare; complete CLI dry-run and new external review NOT RUN.
Exact current identity/negative evidence are in STATE. Ordinary Formatting v1 is a
bounded closure candidate; initial inherited font bootstrap, advanced contexts, full
Classic Human acceptance and release remain open. Next READY is Save As/format-selection
contract preflight, not further unbounded formatting exploration.


## Ordinary Save As v1 checkpoint — 2026-10-12

Application source `83ae12d98f5a62c486a35d09d18b16c87e04dbf4` adds the existing official File > Save As identity
via local verified LOK saveAs, palette and Ctrl+Shift+S; it does not dispatch the native
UNO dialog. Official default-hidden Standard entry, order and source metadata remain
unchanged. Actual ODT/DOCX selector, Cancel/Escape, overwrite Yes/No, explicit DOCX risk
warning, separate ODT destination confirmation, same-file document epoch change and
readonly copy preserve save/dirty/identity protections. Accessible labels, real mouse/
keyboard/focus and narrow LO/MD3/high-contrast warning checks passed.

Full high gate: CTest 14/14 (456.02s), Writer13/Foundation12/formatting24, DPR1/2 each
34 passed /328 PNG/zero QML warnings; independent ZIP/XML checks cover all controlled
text/font/size/BIU runs in DOCX and returned ODT. First12/14 and standalone modal-click
failures are preserved; actual frame synchronization fixes the test's early click, and
modal failure cleanup prevents cross-test contamination. Advanced conversion fidelity,
filter options, native GTK/physical HiDPI, external new Feature review and full Human
Classic acceptance remain NOT RUN/HOLD. Ordinary Save As v1 is a bounded machine
closure candidate; complete Writer/Classic stays PARTIAL, ACCEPT WITH CONDITIONS.

[Six selected screenshots and manifest](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/83ae12d98f5a62c486a35d09d18b16c87e04dbf4/manifest.json)
were produced through existing publisher prepare (full CLI dry-run NOT RUN). Raw656
PNGs,49 saved files, before/after/negative cases and self-review stay in ignored
`.local/save-as-feature-2026-10-12/`. Strategic re-plan selects independent PDF export;
its native identity/dirty preflight passed, application export remains unimplemented.

## Default PDF export and coupled picker gate — 2026-10-13

Application source `0d7194fd2ca6119ae858f1e80267ef6b9617c9e8` connects the official
Standard / File > Export As > Export Directly as PDF identity and palette to a local
verified export API. Original ordering/resources/default visibility stayed intact.
ExportToPDF options were disabled at this checkpoint. Default export preserves original
editable identity, unsaved state and save confirmation. Actual picker cancel/overwrite,
mouse/Return/Space/Accessible/focus, readonly, late-edit PDF snapshot/ODT save/reopen and
pending-close disabled controls are tested. Full CTest14/14 (519.11s), Foundation14,
formatting24 and DPR1/2 each35 passed/337PNG/zeroQMLwarnings passed on this source.

Earlier source516/70 full CTest/DPR1 PASS coexisted with DPR2 FAIL; those were not Feature
passes. Native folder-model Ready/count/render synchronization prevents late selection
from replacing test input; exact latest URL and old DOCX bytes remain asserted. Public
modal focused button click adds Return without bypassing overwrite. Diagnostics,
ineffective TapHandler attempt, timeouts and old-target confirmation stay in ignored
`.local/pdf-export-feature-2026-10-12/`; no unconfirmed overwrite is called data loss.
[Six current controlled screenshots](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/0d7194fd2ca6119ae858f1e80267ef6b9617c9e8/manifest.json)
are FF published through existing prepare; full CLI dry-run NOT RUN. Actual representative
PNGs were inspected. Initial PDF filename blank and system/toolkit mixed locale are
observed lower-priority READY gaps. Narrow PDF picker/native GTK/physical HiDPI,
advanced options/arbitrary fidelity and complete Classic Human acceptance remain
NOT RUN/HOLD. Fixed Reviewer reviewed source70 four images and one clarification,
not the later source0d; its feedback adds keyboard/offline-image evidence, not acceptance.

Strategic re-plan selects Image embed/context/API/chooser, then Table. Ordinary Save As
and default PDF v1 are bounded machine closure candidates; full Writer/Classic PARTIAL,
architecture ACCEPT WITH CONDITIONS. Native Image preflight never makes its fixture usable.

### 直接 PDF 导出控件语言与焦点对照（2026-11-23）

同一八页 ODT 下，固定 Writer 25.8.3.2.0 GTK3 用已有文档基名预填名称框并选中文字。旧 Qt 在
800 px 私有窗口将焦点给弹窗、名称框留空，英文界面还显示系统中文取消按钮。两边按 Escape 都能
退出，源 ODT 字节不变。固定版使用
[Core 推荐文件名](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/doc/guisaveas.cxx#L1353-L1388)。
Qt 6.11.2 [后备实现](https://github.com/qt/qtdeclarative/blob/v6.11.2/src/quickdialogs/quickdialogsquickimpl/qquickfiledialogimpl.cpp#L137-L146)
只为已存在的文件填写名称框。建议文件名和名称框初始焦点保持 **PARKED**，等待支持的新建目标建议名和焦点 API。

`e536131` 让导出主操作、取消名称和 PDF 格式文字服从应用界面语言；工具栏提示与无障碍名称采用
固定版 [官方简体中文 TooltipLabel](https://github.com/LibreOffice/translations/blob/libreoffice-25.8.3.2/source/zh-CN/officecfg/registry/data/org/openoffice/Office/UI.po#L23221-L23229)。
私有生产窗口核对两种语言、真正的 Escape 和源文件字节，500 px 高候选另外核对主要控件均在窗口内。
两档 DPR 分别 8/8，相关注册 6/6，Shared Core 五项。完整 CTest 未在该提交重跑。旧 Design Safety
二进制与当前 QML 属性不匹配导致 warning/清理 abort，完整重建后单次注册复核通过。保留旧截图、原始
日志、工具栏英文观察和测试调用错误，详见 `.local/classic-writer-table-ux/pdf-picker/verification.json`。

## Embedded PNG v1 and modal focus checkpoint — 2026-10-13

Application source `8d8a46de715360f569df0be6b43a2f5d46ddb2a1` connects the original
Standard/Insert/palette identity to guarded local PNG insertion. Official source/order/
visibility/icon identities stay intact; only two existing registry mappings change.
Actual menu dispatch now waits for menu close/focus restoration before opening a modal;
ordinary toolbar actions still dispatch directly. Image picker mouse/Tab/Return/Escape,
directory navigation, cancellation, invalid PNG and readonly are tested, together with
native canvas pixels, Undo/Redo, ODT save/reopen after moving the original PNG, and actual
continued Chinese typing. Independent ODF checks retain original paragraphs/exact pixels.
Full HIGH Gate CTest14/14 (524.90s), Foundation15/formatting24 and DPR1/2 each36passed /
344PNG /zeroQMLwarnings passed. Generic lifecycle/IME/save/output regressions also passed.

[Six selected controlled images](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/8d8a46de715360f569df0be6b43a2f5d46ddb2a1/manifest.json)
were inspected and FF published through existing prepare; complete CLI dry-run NOT RUN.
Raw688PNG/49ODT-DOCX/5export/15image evidence and earlier failures stay ignored in
`.local/image-feature-2026-10-13/`. Qt6.11.2 automatic Save As preselection is PARKED:
its cached unfiltered list/index differs from actual filtered delegates. Explicit user
filename entry plus latest URL/old-byte assertions pass; this does not fix seeded selection.
No private Qt/global settings workaround. Full Classic Human acceptance stays HOLD;
new Image external Review, nativeGTK/physicalHiDPI/Vulkan, JPEG/image management/
replacement/anchor/wrap/protection and image-specific in-flight crash are NOT RUN.
PNG-only ordinary v1 is a bounded machine closure candidate, not complete image/Writer.
Strategic re-plan selects Table typed/context API from actual2x2/cell/ODF/readonly native
preflight; native Void success=false does not imply unchanged. Full architecture remains
ACCEPT WITH CONDITIONS, full Classic/Writer PARTIAL.

### Classic JPEG 插入 — bounded image v1（2026-11-20）

产品 `9d18085a37c84a023627a3bf690cbdbfccb3e5a9` 在原 Standard、Insert 菜单及命令搜索的插图入口接收 `.png`、`.jpg` 和
`.jpeg`。PNG 和 JPEG 共用当前可写正文光标、epoch、选区与 dirty/history 防线。Helper 先验证真实格式，
限制 16 MiB 输入、64 MiB 解码，再把经过验证的字节写入私有副本。固定 Writer 继续使用已验证的
`.uno:InsertGraphic` 和 `AsLink=false`，收到原生结果或销毁文档后释放副本。Classic 菜单的标准标签取自
[固定版 GenericCommands.xcu](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/officecfg/registry/data/org/openoffice/Office/UI/GenericCommands.xcu)，
命令搜索的简体中文 PopupLabel 来自[对应上游目录](https://github.com/LibreOffice/translations/blob/libreoffice-25.8.3.2/source/zh-CN/officecfg/registry/data/org/openoffice/Office/UI.po#L21085-L21093)。

两个格式的 API 和 QML 测试覆盖失效 selection/epoch、只读、扩展名和内容不符、预算与焦点。
私有生产窗用工具栏和 Qt 文件选择器完成 JPEG 插入、Ctrl+S、Undo/Redo 及移走源图后重开。
独立 ODT oracle 验证正文、嵌入像素与原始 JPEG 字节。注册 CTest **36/37**，唯一失败是既有 Save As picker。
DPR1 注册 Design Lab 含 **962 PNG**；DPR2 图片专项 **8/8**、
**25 PNG**，两次 Qt 报告均无 QML engine warnings。原始 teardown warning、额外逆序 DPR1
锚定偏一格和生产观察器的首次 dialog 角色误判均保留。Shared Core **11/11**，Writer **159/159**。
证据见 `.local/classic-jpeg-insert-preflight/exact-9d18085/verification.json`。该插图检查点的选中图片替换仍只接收 PNG。后续 JPEG 替换见下一节，链接图片、其他图像格式与 Human 视觉验收继续待定。

### Classic 选中图片的替换和 Frame 工具栏（2026-11-20）

`2985b80` 将 JPEG 接到原 `Format > Image > Replace Image`。PNG 与 JPEG 使用同一精确图片 ID、epoch、generation、
输入检查和 helper 私有快照。真实生产完成替换、保存、撤销、重做，移走替换源文件后重开仍显示嵌入图像。
独立 ODF 检查验证原图框、锚点、正文、尺寸和 JPEG 字节。完整相邻检查保留扩展名错配、只读与 helper 重启。

`8356d4d` 选图后在原文字格式行显示 Frame 的 Anchor Menu 和六项环绕。控件顺序和 Colibre 图标沿用
[固定版 Frame 配置](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/frameobjectbar.xml)。
受控文档实测鼠标选择 Through、保存、撤销、恢复原环绕与退出图像选区。两档 DPR 覆盖锚点键盘入口、可访问名称和英中切换。
工具栏对齐仍为局部，剩余 Frame 组、独立 Image 工具栏和环绕 checked state 待有足够证据闭合。

本源码完整注册 CTest 36/37，唯一失败为已知 Save As，Writer 159/159，Shared Core 11/11。
DPR1 Design Lab 225 项通过、962 张 PNG，DPR2 相邻用例 9/9、29 张 PNG。保留前一源码 Quick Styles 缺失请求和 Qt 测试
销毁期异步委托警告。正式 Frame 走查正常退出。证据在 `.local/classic-selected-image-toolbar-preflight/exact-8356d4d/verification.json`。
完整 Classic、Writer 和图片管理继续 PARTIAL，native Fcitx NOT RUN。

### Classic 已选中图片的右键菜单（2026-11-20）

产品 `080bba8` 使用固定版 [Graphic 菜单](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/popupmenu/graphic.xml)。普通右击和 Shift+F10 保留已确认的图片身份。
只接通既有替换、题注、锚点和环绕。延后执行前再次核对 epoch、ID 和 generation，单独按 Shift 不丢失图片选区。
私有生产走查完成替换选择器取消、题注、保存及撤销。独立 ODF 检查确认题注撤销后保留一张原图。

完整注册 36/37，唯一失败仍是已知 Save As。原始截图清单沿用旧配置 SHA，原件完整保留。
重新配置只重建截图测试，应用与 helper 哈希不变。新清单绑定当前源码，DPR1 27/27、DPR2 10/10。证据见 `.local/classic-selected-image-context-preflight/exact-080bba8/verification.json`。
首次直接右击、其余 Image 操作及 Human 视觉验收继续 PARTIAL。

`08f5a3e` 补齐普通可写文档里的首次右击。独立生产窗口从未选中状态直接打开图片菜单，
执行替换取消，随后保存和撤销题注。正文右击、同图重复操作和换文档旧回调均有回归。完整注册 36/37，
唯一失败为已知 Save As。截图来源生成器在本次构建开始时写入当前 SHA，实际 DPR1/DPR2 清单均可追溯。
证据见 `.local/classic-selected-image-context-preflight/exact-08f5a3e/verification.json`。图片 Copy 和完整视觉验收继续 PARTIAL。

`668359d` 接通选中嵌入图片的 Classic Copy 和 Ctrl+C。独立私有 Wayland 客户端收到与原图像素一致的 PNG。
2 MiB 上限由 IPC 队列预算约束。超限保留旧剪贴板与原文档，移动到其他文档后丢弃旧回执。
原生剪贴板第一次因 Paste 可用性返回 false 的失败以及读回验证均保留。这个 Copy checkpoint 的只读和链接图片边界仍未验收。
证据见 `.local/classic-selected-image-context-preflight/exact-668359d/verification.json`。

### 从 Standard Paste 和 Ctrl+V 粘贴有界 PNG（2026-11-20）

产品 `9dea3c5` 允许在已核对的可写正文折叠光标处粘贴不超过 2 MiB 的 PNG-only 剪贴板。
沿用 Classic 原入口和已有文本/HTML 优先级。App 和 helper 对 epoch、段落、光标和选区分别校验。
私有生产窗口从独立 Wayland clipboard 接收 PNG，ODT 验证正文不变、原像素、行内锚定、撤销、重做和重开。
DPR1/2 覆盖真实按键、工具栏、焦点、拒绝无效图像和只读，以及真实保存点的 dirty/Undo/Redo。
原始注册 CTest 35/37。真实生产全屏退出通过，仅修改测试等待窗口几何和焦点，专项复测通过，合计 36/37。唯一未关闭失败为已知 Save As。证据见 `.local/classic-selected-image-context-preflight/exact-9dea3c5/verification.json`。
替换选中正文/图片、表格内粘贴、JPEG-only 及其它 Paste Special 仍为 PARTIAL。

### 选中图片菜单 Cut 和 Ctrl+X（2026-11-20）

产品 `371aea6` 在当前可写图片上启用原菜单首项 Cut 和 Ctrl+X。复用已核对的 2 MiB PNG 读取和单次 ticket。
App 确认可交付的系统剪贴板，并在 helper 执行前核对相同文档、图片与 generation。手工选择其他图、Clipboard 失主和超限均走保守保护。
私有 Wayland 的菜单和键盘操作均独立读回 PNG 像素；Undo 恢复 ODT 中的原图和原锚定，Redo/保存重开确认为删除。
超预算保持旧剪贴板及文档，DPR1/2 对照 offscreen 无系统所有权不删除。完整注册 36/37，唯一失败仍是已知 Save As。证据见 `.local/classic-selected-image-context-preflight/cut-preflight/exact-371aea6/verification.json`。
本验证覆盖 PNG 剪贴板，不承诺完整图形格式和任意系统环境的交付。

## Bounded Table workflow — 2026-10-13

Verified source `05a264337692830988f9e787a618c45f3955de62`: real Classic Standard/Table-menu/palette insertion, native
UInt16 dimensions1–32 and256-cell budget, modal epoch/focus/readonly guards, native grid/cells,
Undo/Redo/dirty/save/reopen and exact ODF paragraphs/links/geometry. Pinned
[SDI](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/sdi/swriter.sdi),
[handler](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/shells/basesh.cxx)
and [dialog](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/ui/inserttable.ui)
justify Columns/Rows ordering, default2 and default Insert. Only two existing reference
Registry mappings changed; raw800-entry order/visibility/source identity retained.

External source0ff review identified no-blur parameter/Return verification and misleading
selection errors. Actual before:4 dimension cases failed; after:real Return/mouse/Tab-Space
ODF2x3/3x2 and empty/zero/over-budget rejection pass. Real Fcitx candidates in A1/B1,
cancel/English/text Undo/Redo/save/reopen pass; failed caret/async-state test assumptions retained.
Final HIGH CTest14/14 and DPR1/2 each43 passed/364PNG/zero QML warnings; [six previews](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/05a264337692830988f9e787a618c45f3955de62/manifest.json).
Native history/cell navigation may lack fresh paragraph: stale replacement/insertion rejected,
real selection/input refresh supported; automatic restoration and conservative Tab dirty unknown
PARKED. Full Table/Classic remains PARTIAL; management/nested/protected/arbitrary replacement,
physical HiDPI/native GTK/Vulkan/Human visual NOT RUN/HOLD. Reviewer does not execute tests.

## Native row/column insertion slice — 2026-10-13

Source `bd3d59832b9bf47800de73bcb4bb08a72a5cabe3` connects the four existing Table > Insert identities without changing the 800-item
source inventory/order/visibility. The SDI rows use SfxVoidItem and columns SfxImageItem; all four
input argument lists are empty, and native EnabledPayload is independent of item type. No
parameter dialog, optimistic checked state or generic Count dispatch is introduced.

Real menu mouse/Return/Space/palette, Accessible enabled state, returned document focus,
readonly phone and exact A1/B2 insertion positions passed; multiline A2, outside text/links,
Undo/Redo, dirty/save/reopen are checked from saved ODF. HIGH CTest15/15 (633.13s), latest
software DPR1/2 each47/376PNG/zeroQMLwarnings. Four tests moved into their own120s suite
with original99-line assertions byte-identical after the old Foundation timeout; no reduced gate.
[Six selected current UI images](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/bd3d59832b9bf47800de73bcb4bb08a72a5cabe3/manifest.json).

First DPR2 preselection failure survives alongside the passing full diagnostic recheck; Qt
fallback initial selection reliability remains PARKED, not fixed by fresh XDG or one PASS.
Fixed external Reviewer actually read four images and found the slot-type factual error and
B2 positioning gap; official source and new actual ODF evidence resolve these bounded points.
It did not execute tests. Weak high-contrast disabled differentiation remains a visual gap;
official six states and full Human acceptance HOLD/NOT RUN. Delete/merge/nested/protected
contexts remain unimplemented or preflight-only, not complete Table. Raw evidence and
negative gates remain ignored in `.local/table-structure-final-2026-10-13/` and preflight folders.

## Current-cell Table deletion checkpoint — 2026-10-13

Source `a4d6a216f707fbbb665e80fa9034925a2dff26d5` connects only the original three Table > Delete
identities/order. Native SfxVoidItem() slots send no guessed arguments; frontend/helper require
native enabled, readonly, epoch and fresh collapsed current-cell context, with one pending fence.
Seven actual A1/B2/last-row/last-column cases plus init/cleanup pass; exact ODF retains required
cells, multiline A2, outside text/links and Undo/Redo/save/reopen. Real readonly table,
queued stale selection, duplicate requests and helper interruption are covered. Actual QML
mouse/Return/Space/palette, document focus and390 Chinese MD3 Touch HC zero activation pass.
HIGH CTest16/16 (704.80s), software DPR1/2 each51/388PNG/zeroQMLwarnings;
[Five representative UI images](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/a4d6a216f707fbbb665e80fa9034925a2dff26d5/manifest.json).

wasModified is the pre-dispatch snapshot, not mutation evidence. Whole-table deletion can
return success=false yet remove the table. The visible unconfirmed-completion warning retains
dirty/save protection. Seven failed wrong expectations and official-source correction survive;
old timeout/SaveAs failures are not erased by this Gate. Weak HC disabled appearance remains
an existing visual gap. Fixed Reviewer actually inspected four images and raised one relevant
unproven gap: immediate input/IME without refocus after the table disappears. This is next READY;
no Feature/Milestone DONE claim. Full Table/Classic/Writer PARTIAL, ACCEPT WITH CONDITIONS.

## Basic Table immediate-input closure — 2026-10-13

Test source `dd815c3b872bb56ccac3aa342978a8855de36a34` leaves production rendering at a4.
Actual Fcitx after DeleteTable2x2 and last-column1x1 requires no refocus/navigation: English,
composition cancel/Chinese candidate, text Undo/Redo and ten strict saved/reopened ODT pass.
New CTest16/16 (720.16s); current DPR1 actual renderera4 51/388/zero warnings; DPR2 NOT RERUN,
unchanged a4 baseline retained. Recovery requires new behavior Gate and verifies the old render
identity instead of relabeling images. First preparation-context failure survives; stronger actual
paragraph/caret synchronization fixes the test setup, with post-delete assertions intact.

One bounded fixed-Reviewer clarification withdrew the input REVISE; later full Gate is independent.
Native cross-operation deletion/English/IME Undo restores the exact original cells, Redo returns
ZX你好; ten ODT checked. This is native evidence, not a combined GUI chain claim.
Ordinary basic Table v1 bounded machine exit is reached; full Table/Writer/Classic PARTIAL,
Human visual HOLD. Next product focus is original Format > Wrap: six native slots/30 ODT verified
in preflight, but current object guard/readonly/UI and unrelated-style fidelity are not yet closed.

## Guarded selected-image wrapping v1 — 2026-10-13

Source `648290acb6a70def9abbbc40ca3c189b6f119644` connects the original Format > Wrap None/Parallel/Optimal/Before/After/Through
identities and order. No original source metadata, visibility or sequence was changed; only the six
Registry mappings are connected. Background/Contour/AnchorOnly/TextWrap remain disabled fixtures.
Native state is availability only; no fake current-mode checkmark. Fresh graphic ID/generation/epoch,
readonly, single pending and helper/save boundaries are independently guarded.

New HIGH CTest17/17 (795.76s), ImageWrap10, Foundation18 and Writer13 pass. Fresh current-source
software DPR1/2 each55/408PNG/zeroQMLwarnings; four real UI rows cover mouse/Return/Space/palette,
actual image canvas, history/save/reopen, focus/Accessible and390 MD3 Touch Dark HC readonly.
Six native API modes plus immediate-save-before-ack independently validate ODT wrap, anchor,
geometry, original body/links and PNG bytes/pixels. Source `5dcf271` closes the later-observed false-negative
feedback: the helper now treats exact native Undo history `+1` as the bounded mutation result and unchanged
history plus the same graphic identity as a confirmed no-op. Writer's `SfxVoidItem success=false` no longer
creates a visible warning by itself; malformed, timed-out or ambiguous results still retain unsaved protection.
[Six representative actual UI images](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/648290acb6a70def9abbbc40ca3c189b6f119644/manifest.json).

Original wrong offscreen delegate click and disabled Strikethrough palette selection failures survive;
actual navigation/target/viewport synchronization fixed the test setup without removing effect assertions.
Reopened default writing-mode/background equivalence remains PARTIAL, as does arbitrary style/RTL
fidelity. Full Chinese submenu localization, native checked Wrap values, official six-state capture,
physical HiDPI/native GTK/Vulkan and Human full visual acceptance remain unverified.
External wrapping review NOT RUN; historical table review is separate. Ordinary selected PNG wrap v1
has bounded machine exit; full Image/Classic/Writer PARTIAL, ACCEPT WITH CONDITIONS.
Next READY is three ordinary anchor commands' native state/history/readonly contract, before any UI.

## Manual page-break candidate and literal Find preflight — 2026-10-13

Application source `7daaf16b2946aeb2bd44d65ad1c0ce2386ae6dae`, local commits41b285f/7daaf16,
connects original Standard order41/Insert first child and Ctrl+Return to native argument-free
InsertPagebreak. Original800 entries/source/order/visibility/icons are unchanged; only two Registry
mappings change. Parameterized InsertBreak remains disabled. Native epoch/text/availability/readonly
and single-pending fencing preserve edit/save protection. A real15s stopped helper retains dirty;
late receipt recovers. Start/middle/end five saved phases resolve inherited page-break properties,
exact removal/restoration, body/link/declared styles; missing/extra-break fault files are rejected.
Implicit defaults/reopened opacity materialization are PARTIAL, not arbitrary layout/style fidelity.

Actual earlier failures exposed an invisible new-page caret and missing official Ctrl+Y Redo alias;
both are fixed. Repeated native rects do not undo manual scroll, toolbar focus does not steal viewport.
Real mouse/Insert Return/CtrlReturn, immediate continued typing, Accessible/focus, readonly390 Chinese
MD3 Touch HC and old-menu document switch pass. High configure/full build and CTest17/17 (860.73s),
Writer14/Formatting30/Foundation18 pass. Fresh DPR1 Design58/426 zero QML warnings. Both current-source
full fresh-XDG DPR2 executions are57/58/416 zero QML warnings: unchanged Save As preselection reports
profile.odt while the visible filename is the controlled source. No assertions/skips were changed.
HIGH Gate PARTIAL, qualified push/new publisher/CI NOT RUN, Feature checkpoint HOLD. All1258 current
captures and both failures are preserved in `.local/page-break-verification-2026-10-13.json`.

Fixed Reviewer really read four images and described new-page text/caret; a request to clarify saved
pagination was withdrawn after one existing-assertion explanation. No new blocking bug, incremental
benefit PARTIAL. It did not execute tests/read the oracle file; Human/full Classic visual HOLD.

Independent literal Find preflight now has actual native casefold/exact-case, forward/backward/wrap,
CJK/not-found, selection/caret/rectangles, clean/unsaved/readonly, edit history and five ODT checks.
Baseline/after-search content.xml is byte-identical. Only official Command=FIND0 is researched;
Follow-up local API `eb8307e` and UI `45a48a2` now implement bounded literal Find, with actual
clean/dirty/history/readonly/failure and five-save content.xml oracle. Desktop original Edit menu,
CtrlF, field-local F3/ShiftReturn, mouse/Space, case/CJK/not-found/Escape and Accessible/focus pass
at software DPR1/2 (each9 passed /28 new PNG including adjacent page-break/mouse-formatting).
Source of structure: official findbar.xml, WriterWindowState bottom DockingArea1(0,1), and
FindTextFieldControl. Search text field250 logical px; default bar hidden. Disabled unsupported
FindAll/diacritics/replace entries remain. Text buttons are visual PARTIAL, no official icon parity
claim. First desktop test selected the wrong ListView currentItem; corrected to actual keyboard
navigation, negative retained. Actual official accelerators disprove global F3 Find: Writer F3 is
ExpandGlossary and ShiftF3 ChangeCaseRotateCase; only the focused query consumes them.
Follow-up `605ac5a` verifies page8 navigation and repeated-result reveal after manual scroll,
and fixes real clipped keyboard focus at390px. Tab/ShiftTab/Accessible focused, explicit CtrlF
revealing an already-focused horizontally scrolled entry, Escape, exact source bytes and clean
state pass at DPR1/2 (each10 targeted passes). Transient unfinished DPR2 tiles are retained as
negative visual evidence; current representative captures wait for actual pending convergence.
Find's own row scrolls on focus, without changing document selection or other toolbars.
Current source3594 complete CTest is15/17 (863.71s): DPR1 Save As preselection fails and new
Find workflow raced native Undo availability. Negative61/62 Design428PNG and32/33 Formatting
are retained. bacc0d9 fixes actual readonly QML availability notification;51f830c waits native
Undo/Redo without changing original history/ODF assertions (Formatting33/33, Logic18/18 pass).
6c5518d stores dispatched case options so a delayed old request cannot label changed Match Case;
real readonly query/case changes while the owned helper is paused, then current-options searches,
long/focus and adjacent mouse formatting pass (DPR1/2 each10 targeted passes), exact source bytes preserved.
Full current HIGH checkpoint is DOING; Save As qualification and push/CI/publisher remain HOLD/NOT RUN. Evidence: `.local/literal-find-feature-2026-10-13/`.
At that Find-only checkpoint, Replace/FindAll/Regex remained NOT IMPLEMENTED. Whole Writer/Classic
remain PARTIAL, architecture ACCEPT WITH CONDITIONS; physical HiDPI/native GTK/Vulkan NOT RUN.

## Bounded literal Replace v1 — 2026-10-15

当前 candidate 将官方 findbar 的 Find and Replace 入口连接到有界 typed API，只实现“替换当前已完成
Find 的匹配项”。应用发送固定源码核对过的 `.uno:ExecuteSearch` `Command=2` SearchItem 参数；raw UNO、
Replace All、正则和变音符号选项继续禁用。替换前必须同时满足当前 epoch、已完成 Find ticket、精确
native text selection、A11y paragraph/caret、native writable view 和可读 Undo/Redo history，不能用 Qt
字段文本或 catalogue 猜测当前选区。

真实 Writer 25.8.3.2 暴露了两个不能由回执名称推断的行为：有下一匹配时通过普通
`LOK_CALLBACK_TEXT_SELECTION` 返回下一项，而不是稳定依赖 search-result callback；替换最后一项时
Core 会在替换已经发生后返回 `success=false` 并发送 `SEARCH_NOT_FOUND`。实现只在正文确实变化、Undo
精确增加一项、Redo 清零且 continuation/terminal 证据匹配时确认成功；timeout、stale/late、selection
invalidation 或 helper 断开均保持 dirty unknown 的保护边界。

当前 targeted native workflow 已覆盖首项与末项替换、下一匹配、Undo/Redo、dirty、保存重开、ODF
oracle、readonly、stale ticket/epoch、Select All 失效、helper crash/restart 和 raw UNO 拒绝。实际 Classic
dialog 已覆盖 desktop light、MD3 touch dark 中文、readonly phone、mouse/keyboard/focus/Accessible，以及
pending 期间修改输入不错误标记旧结果。HIGH-RISK strong gate 与 exact-head CI 在 STATE 记录最终身份；
完整 Search/Replace、Classic/Writer 继续 PARTIAL。

## Bounded literal Replace All v1 — 2026-10-15

固定 LibreOffice 25.8.3.2 `SearchItem` enum 与 Writer search handler 证明 Replace All 使用
`.uno:ExecuteSearch` `Command=3`，返回值只表示是否找到并替换，不向 LOK 提供替换计数。当前实现因此只
显示“已替换全部匹配内容”或“未找到”，不从 UI、回调次数或文档文本推算虚假计数。

发送前同时要求 current epoch/context generation、真实 A11y paragraph/caret、普通文本 cursor/selection、
native writable view、`.uno:ReadOnly=false` 与可读 Undo/Redo history。受控负例证明 pinned Core 会对真实
`LoadReadonly=true` 文档执行 raw Command=3，因此 DocumentSession 与 worker 的双层 readonly guard 是
数据安全边界；generic raw UNO 继续拒绝。

成功必须由 bool receipt、Undo 精确 `+1` 和 Redo 清零共同确认；no-match 必须保持 history 与当前段落
snapshot 不变。timeout、malformed/late result、helper 断开或无法确认的变化保守保持 dirty unknown。
真实多匹配 ODT 已覆盖应用、Undo、Redo、保存重开与精确 `content.xml`；原 Classic 对话框的 mouse、
Return、focus、Accessible、readonly 与 pending 输入变化也通过。产品 source `cf7197e` 的完整 CTest
**18/18**、DPR1 **105/105**；DPR2 广矩阵唯一失败来自无关 table palette 异步测试，harness `b22fdb7`
保留相同终态并在受影响场景复测通过。regex、diacritics、Find All、保护/复杂选区继续 DEFERRED；完整
Classic/Writer 仍为 PARTIAL。

### Official Find and Replace entry and black-box workflow — 2026-10-23

source `223630f` 将官方 Writer 25.8.3.2 Edit menu order 14 与 Standard toolbar order 28 的
`.uno:SearchDialog` 映射为 `edit.findReplace`，并保留官方标签、顺序、Colibre search icon 与 Ctrl+H。
该命令只是打开已有 bounded typed Find/Replace dialog；它不会把 `.uno:SearchDialog` 作为 generic raw
UNO 转发给 helper，也不改变 Replace Current、Replace All 或 Find All 的既有 native 安全契约。

实际 QML 已覆盖菜单/toolbar、Ctrl+H、初始 Find focus、Escape focus restore、readonly phone、中文与
Accessible，相关运行 **6/6 PASS**。测试自有 private KWin/Wayland production journey 又从可见 Standard
toolbar 自行发现入口，将受控 ODT 的 `workflow` Replace All 为 `journey`、看到结果、关闭并保存；独立
`content.xml` oracle 为 `workflow=0`、`journey=1`。run
`.local/human-ux-isolated-runs/20261023-104422-c742ede787/` 保留四张实际 PNG、输入步骤和 manifest；没有
Fcitx 服务，也没有使用宿主活动窗口。正则、变音符号、高级查找选项和完整官方 dialog fidelity 继续
**PARTIAL / DEFERRED**。

### Find and Replace navigation actions — 2026-11-21

官方 Writer 的动作行依次提供 Find All、Find Previous、Find Next、Replace 和 Replace All。
Qt 现复用已有 typed 搜索入口补齐前两项，窄屏保持同一顺序换行。Find All 反馈真实匹配数，同时清除
单项替换身份，旧查询的迟到结果不用于新输入；只读可查找，不可替换。成功的单项查找在 helper
回调返回后先同步原生段落和选区，再发搜索结果，避免同一拼写的不同位置误用旧选择上下文。

源码 `286ec1a` 的相关 Writer 9/9、Design Lab DPR1/2 各 12 个实际用例及 Shared Core 5 项通过。
固定 runtime 的私有生产窗口使用鼠标操作并用独立 ODT oracle 验证上一匹配替换、保存、撤销及重做。
前后画面、原失败与恢复证据索引在
`.local/classic-search-dialog-h1jvfdnu/exact-286ec1a/verification.json`。完整 CTest 和 native Fcitx
本次未运行。整词匹配已有独立 native 预检，但 Qt 功能仍未实现；完整查找对话框仍 PARTIAL。

### Whole words only — 2026-11-21

同版本 Writer 的 Find and Replace 提供官方 Whole words only（全字匹配）。Qt 通过
`SearchItem.SearchFlags=0x10` 的 typed 路径接入 Find Next/Previous、Find All、Replace 和 Replace All。
修改查询选项使旧匹配失效。当前 helper 必须先声明能力，旧 helper 的运行实例保持普通字面查找。

受控正文 `cater cat scatter CAT catfish.` 普通查找得 5 处，全字得 2 处，叠加大小写得 1 处。
私有生产窗口和独立 ODT oracle 验证单项／全部替换、撤销和重做保存均保持三个较长单词。产品实现
`40aa622`；夹具修复 `91abb71` 的应用和 helper 二进制哈希一致，只重建 Design Lab
源码标记。完整相关门禁和原始负证据见 `.local/classic-search-dialog-h1jvfdnu/exact-40aa622/fixture-repaired/verification.json`。

### Desktop modeless Find and Replace — 2026-11-21

固定版原版对话框开启时可返回正文，正文按 Ctrl+H 会关闭它。源码 `2983ec6` 在 Classic 桌面
跟随此行为，窄屏和实验布局保留原模态对话框。正文移动令旧匹配失效，键入不会改查找字段。
从快速查找打开后，正文关闭路径保留正文焦点。普通键入撤销后的保守 dirty 状态由实际保存解除。

精确 Design Lab DPR1/2 各 16 项 Qt Test 结果，邻近焦点 9 项、Writer 搜索 11 项及 Shared Core
5 个用例通过。私有生产鼠标、快捷键、保存与撤销另由独立 ODT 检查确认。完整 CTest 和 native
Fcitx 本源码未运行。验证和负证据见
`.local/classic-search-dialog-h1jvfdnu/exact-2983ec6/verification.json`。

源码 `f1053c9` 跟随原版补齐桌面标题拖动。实际手势在固定版和 Qt 均移动 (150, 110) px，
查询保留。两档 DPR 下，靠边时完整保留对话框，标题可访问名称、窄屏模态位置、正文焦点及旧匹配失效
继续通过。私有生产从移动后的对话框转回正文，保存和撤销由独立 ODT 核验。早期不移动及一像素偏差
保留在 `.local/classic-search-dialog-h1jvfdnu/exact-f1053c9/verification.json`。窗口管理器级键盘移动、
跨启动位置持久化、正则及其他高级选项仍未验证为产品能力。

### Current selection only for Replace All — 2026-11-21

源码 `6e80af7` 在原对话框 Other options 提供单段选区限定的全部替换。固定 LibreOffice 25.8.3.2
的 SearchItem 选区 flags 与同机原版流程均已验证。Qt 在 helper 再核对段落、选区和文档坐标，过期范围不扩大为全文。
旧 helper 不提供此能力；只读禁用替换。私有生产与独立 ODT 确认首段两处替换、段外不变及撤销／重做。
两档 DPR、Writer 162/162、注册 36/37，唯一失败仍是已知 Save As。保留聚合中断、补测及委托警告。
精确证据见 `.local/classic-search-dialog-h1jvfdnu/selection-scope-preflight/exact-6e80af7/verification.json`。
该增量仅验证选区替换。跨段或复杂范围替换仍未验证。

源码 `83c0182` 在相同原版选项接通单段选区的查找全部。可写及只读均由固定 Core 返回两个匹配，保存文件、dirty 与历史保持不变。
多选结果会令原范围失效，保留勾选并要求用户重新确认。旧 helper 仍可不带限定查找，缺少 scoped Find All 能力时不下发该操作。
完整 Writer 164/164、注册 36/37（已知 Save As）、两档 DPR 和实际生产核验见 `.local/classic-search-dialog-h1jvfdnu/selection-scope-preflight/scoped-find-all-draft/exact-83c0182/verification.json`。正则、跨段、多范围及完整对话框仍为 PARTIAL。

### Regular expressions Find navigation and Find All（2026-11-25）

源码 `7c94b4b`、`1bb2c49` 与 `d5ab313` 在 Classic Find and Replace 的 `Other options > Regular expressions` 接通只读式 `Find Next`、`Find Previous` 与 `Find All`，复用既有 `LmReplaceDialog` + `DocumentSession` + `LiteralSearch` typed 架构（`SearchItem.AlgorithmType=1`、`AlgorithmType2=2`），未建立第二套搜索 backend；其中 `d5ab313` 修复 Writer 25.8.3.2 对空段落 `^$` / `$` 并发出零宽副矩形与正面积矩形时误判无效几何的问题。应用与 worker 按 `regularExpressionSearchSupported` 能力及 document epoch 门禁，旧能力或未声明能力时禁用正则项；正则勾选后与 `Whole words only`、`Current selection only` 互斥，且 `m_findMatchTicket` 恒为 `0`，UI 与会话双层继续禁用 `Replace` 与 `Replace All`（提示 `Replacement with regular expressions is unavailable.`）。

`exact-regexp-fix`（`d5ab313c6a8971f3f1eb7af88dc4e1338296c919`）验证 Formatting **7/7**（可写/只读正反导航、无匹配、非法语法、零宽与 `^$` 空段落模式及逐字节不变）、Logic **7/7**（参数边界与旧 helper 能力防线）、DPR1/DPR2 各 **6/6**（中英桌面/窄屏只读、Accessible、`qmlWarnings=[]`）、Shared Core **5/5**、私有生产 `gui-only` PASS（`Alpha12 → Alpha34 → Alpha12`、`Find All` 可见计数 `[2, 3]`、替换禁用、焦点归还且原稿不变）及授权注册 CTest **37/38** + 串行 `design-lab` **269/270**（`LANG=zh_CN.UTF-8 LANGUAGE=zh_CN LC_CTYPE=en_US.UTF-8`；`design-safety` 17/17、`writer-formatting` 175/175、`foundation-safety` 33/33、`logic-hardening` 82/82、`captures=1090`、`qmlWarnings=[]`、`0` 条 out-of-window 警告、保留 `6` 条既有 `DelegateModel::cancel`，唯一失败仍为既有 `classicSaveAsPickerWorkflow()`）。精确证据见 `.local/classic-regexp-find-preflight/exact-regexp-fix/verification.json`；同时保留 `1bb2c49` `^$` 负证据、`zh_CN`/`en_US` 区域与字体负证据及 `-j4` 下 `classicTableOfContentsUpdateWorkflow(update-menu-mouse)` 间歇失败负证据（`diag-toc.txt` 4/4 与串行 `design-lab` 均通过）。正则表达式 `Replace` / `Replace All`、`Current selection only` 正则与复杂选区仍独立为 `PARTIAL / DEFERRED`。

### Regular expressions Replace and Replace All（2026-11-25）

源码 `9c9809e51cadfb8d62c895e9f7abcff7c64920d0`、`45ba58966648a6663b8128b9bbf2ec5f1d8c3cc7` 与 `fb793aee6dd94e0c82ff26dd8317ee51076a6bf9` 在同一 Classic Find and Replace 的 `Other options > Regular expressions` 接通 `Replace` 与 `Replace All`（复用既有 `Message::LiteralReplace`、`DocumentSession::replaceCurrentRegularExpression` / `replaceAllRegularExpression` 与 `LmReplaceDialog.qml` typed 架构，未建立第二套搜索/替换 backend），移除过时的 `"Replacement with regular expressions is unavailable."` 提示，并保留与 `Whole words only`、`Current selection only` 的互斥防线。

- **安全边界与防线**：应用与 worker 通过 `regularExpressionReplaceSupported` 及 `m_regularExpressionReplaceEpoch` 拦截旧能力 helper；`LmReplaceDialog.qml` 以 `lastFindRegularExpression` / `pendingReplaceRegularExpression` 拦截跨选项/模式状态漂移，并对正则模式豁免字面字符串相等的 no-op 拦截（如 `$2-$1`、`""` 与 `pattern == replacement`）。`LibreOfficeWorker::finishLiteralReplace()` 在发出结果前刷新文本上下文并在 `foundNext` 分支确认唯一撤销增量与非空下一选区以支持同段与连续相同段落单步替换（`45ba589` 修复仅依赖未带段落 ID 的无障碍 JSON 文本快照导致连续相同段落误拒的问题）；`worker_main.cpp` 的 `send()` 将工作线程拒绝回执经 `Qt::QueuedConnection` 封送回 `&app` 主线程避免跨线程 `QLocalSocket` `QSocketNotifier` 警告与 IPC 阻塞；`tests/verify_regex_replace.py` 展开 ODF `<text:s/>` 与 `<text:tab/>` 校验前置/连续空格；`tests/FormattingTests.cpp` `physicalPageNavigationNativeGuards()`（`fb793ae`）为 `LOK_CALLBACK_INVALIDATE_VISIBLE_CURSOR` 补齐 `QTRY_VERIFY_WITH_TIMEOUT(..., 20000)` 等待而不弱化任何断言（保留 `45ba589` 下 `.local/classic-regexp-replace-preflight/exact-remediation/registered-raw/formatting.txt` `-j4` 竞态负证据）。`literalTextSelectionBounds()` 兼容多矩形与零面积副矩形，而跨段落 `^$` / `$` 选中继续不签发 `m_findMatchTicket`（保持单步 `Replace` 禁用，但 `Replace All` 覆盖 `^$`）。`DocumentSession::command` 拦截 raw `.uno:ExecuteSearch` 与 `LibreOfficeWorker` 校验 `.uno:ReadOnly` / `m_imageViewWritable` 共同闭合固定版 `LoadReadonly` 下原始 `REPLACE_ALL`（`Command=3`）绕过只读写入的漏洞（保留 `.local/classic-regexp-find-preflight/replace-preflight/readonly-all.log` 负证据）。
- **验证与证据**：在 `HEAD == fb793aee6dd94e0c82ff26dd8317ee51076a6bf9` 下通过 post-commit 构建与二进制 SHA256 锁定，Formatting **18/18**（12 条函数/18 数据行，含 `(Alpha)([0-9]+)` → `$2-$1` 反向引用、空替换 `""`、同段与连续相同段落替换 `identicalParagraphsSingleReplace`、反向正则/空白段落 `^$`/`pattern == replacement` 边界 `regularExpressionReplaceEdgeCases`、5 阶段 ODF oracle、崩溃恢复、`^$` 单步禁换与只读/raw 拦截）、Logic **11/11**（9 条函数/11 数据行，含能力混合安装降级、合同边界、畸形回执与活体 worker IPC 拒绝不阻塞 `workerMalformedSearchReplaceDoesNotStallIpc`、`0` 条 `QSocketNotifier` 警告）、DPR1/DPR2 `design-lab-tests` 各 **14/14**（各 12 条用例、24 张 PNG、`qmlWarnings=[]`、`0` 条 out-of-window 警告）、Shared Core Smoke **5/5**（`workingPatchSha256` 为空补丁）、私有生产 `--gui-only` PASS（可写文档经 `Ctrl+H` → `(Alpha)([0-9]+)` / `$2-$1` → `Find Next` → `Replace` → `Undo` → `Replace All` → `Undo` → `Redo` → `Escape` 回焦 → `Ctrl+S` → 退出重开读回 `"12-Alpha plain alpha50 34-Alpha."` 且 clean、原夹具不变；只读文档 `Find Next` 后 `Replace` / `Replace All` 保持禁用、`Escape` 回焦且字节不变；8 张 PNG）以及授权注册 CTest `-j4` **37/37** + 串行 `design-lab` **271/272**（`writer-formatting` 182/182、`logic-hardening` 84/84、`foundation-safety` 33/33、`design-safety` 17/17、`design-lab-fullscreen` 3/3、`table-layout` 3/3、`writer-domain-state` 20/20、`captures=1093`、`qmlWarnings=[]`、`0` 条 out-of-window 警告、保留 `5` 条既有 `DelegateModel::cancel`，仅既有 `classicSaveAsPickerWorkflow()` 失败）。精确证据索引见 `.local/classic-regexp-replace-preflight/exact-remediation-v2/verification.json`。跨段落/多范围正则替换与受保护/复杂选区继续保持 `PARTIAL / DEFERRED`。

### Regular expressions Current selection only（2026-11-26）

源码 `22aaf5b5719053c550c29d560732752d722d24ac` 与 `a3fdbdeaa0baea9ecd2a445d0d2a2192c5d879fa` 在同一 Classic Find and Replace 的 `Other options > Regular expressions` 与 `Current selection only` 组合接通单段选区限定 `Find All` 与 `Replace All`（严格复用既有 `LmReplaceDialog.qml` + `DocumentSession` + `LiteralSearch`/`LiteralReplace` typed 架构与 `SearchFlags::SelectionOnly` + `AlgorithmType=1`/`AlgorithmType2=2`，未建立第二套搜索或替换 backend）。`a3fdbde` 仅同步 `tests/DesignSafetyTests.cpp` `establishBodyCaret()` 的 `selectionReady` 障碍与 Beta/`Ctrl+Home` 光标收敛，应用与 worker 二进制 SHA256 与 `22aaf5b` 逐字节一致。

- **安全边界与防线**：应用与 worker 通过 `scopedRegularExpressionSupported` 与 `m_scopedRegularExpressionEpoch` 协商能力，旧能力或未声明能力时在 UI 保持 `Current selection only` 与 `Regular expressions` 互斥并在 session/worker 双层 fail closed。`LmReplaceDialog.qml` 将 `findAllReady`、`replaceAllReady` 及双向互斥门禁绑定 `scopedRegularExpressionSupported`，在正则分支向 `findAllRegularExpression` / `replaceAllRegularExpression` 传递 `selectionOnly.checked`、`selectionScopeGeneration` 与 `selectionScopeCaret`（`Find Next`、`Find Previous` 与单步 `Replace` 在 `Current selection only` 下继续禁用，`Whole words only` 保持互斥）。单段选区 `Find All` / `Replace All` 在 no-match 时保留 `scopeCurrent == true`、提示 `"Search key not found"` 且保持 `!dirty`；命中后更新原生选区/上下文使 `scopeCurrent` 失效并禁用继续操作，直到用户重新选择并开关 `Current selection only`；只读、跨段选区、错坐标/旧 generation 及旧 helper 均安全拒绝且不改变文档。
- **验证与证据**：在 `HEAD == a3fdbdeaa0baea9ecd2a445d0d2a2192c5d879fa` 下完成 post-commit 构建与二进制 SHA256 锁定，Formatting **24/24**（22 条用例+init/cleanup，含 `regularExpressionScopedSelectionWorkflow` 可写/只读 `Find All` 与 `Replace All`、no-match 保持范围、越界/跨段拒换及 ODF oracle）、Logic **13/13**（11 条用例+init/cleanup，含能力降级与边界拒绝、`0` 条 `QSocketNotifier` 警告）、DesignSafety **17/17**（15 条用例+init/cleanup）、DPR1/DPR2 `design-lab-tests` 各 **18/18**（各 16 条用例、30 张 PNG、`qmlWarnings=[]`、`0` 条 out-of-window 警告，验证可写/只读、中英及旧能力互斥顺序）、Shared Core Smoke **5/5**（`workingPatchSha256` 为空补丁）、私有生产 `--gui-only` PASS（可写文档经单段选区 `Find All` 返回 `"2 matches selected"` 且 `!dirty`/范围失效 → 重选后 `Replace All` `$2-$1` → `Undo` → `Redo` → `Escape` 回焦 → `Ctrl+S` → 退出重开读回 exact 3 段 ODF 文本；只读文档逆序勾选 `Regular expressions` + `Current selection only` 后 `Find All` 返回 `"2 matches selected"` 且 `Replace`/`Replace All` 保持禁用、`Escape` 回焦、夹具逐字节不变；8 张 PNG）以及授权注册 CTest `-j4` **37/37 PASS**（`writer-formatting` 186/186、`logic-hardening` 84/84、`design-safety` 17/17、`foundation-safety` 33/33、`design-lab-fullscreen` 3/3、`table-layout` 3/3、`writer-domain-state` 20/20）+ 串行 `design-lab` **273/274**（`captures=1096`、`qmlWarnings=[]`、`0` 条 out-of-window 警告、保留 `6` 条既有 `DelegateModel::cancel`，仅既有 `classicSaveAsPickerWorkflow()` 失败）。精确证据索引见 `.local/classic-regexp-scoped-preflight/exact-v2/verification.json`（同时保留 `22aaf5b` 下 `.local/classic-regexp-scoped-preflight/exact/registered-raw/design-safety.txt` `-j4` 剪贴板粘贴光标竞态负证据及 `readonly-all.log`、`exact-remediation/registered-raw/formatting.txt`、`classicSaveAsPickerWorkflow()` 负证据）。`Current selection only` 下的单步 `Find Next`/`Find Previous`/`Replace`、跨段落/多范围正则选区与受保护/复杂选区继续保持 `PARTIAL / DEFERRED`。

## Bounded literal Find All v1 — 2026-10-20

固定 LibreOffice 25.8.3.2 `SearchItem` enum、Writer search handler 与 manifest-bound runtime 共同证明
Find All 使用 `.uno:ExecuteSearch` `Command=1`。当前 typed API 只接受 literal query 与 Match Case，严格
核对 `searchString`、`highlightAll=true`、Writer part `0`、rectangle 数量/坐标与 64 KiB payload 上限；
显示的匹配数来自结构化 result entry，不从 Core 拼接的 selected text 或 UI 内容推算。

Session/helper 使用同一 search ticket、epoch/context、deadline 与 reopen quarantine；Find All 会清除旧的
Replace Current identity，但 readonly 允许查看，dirty、Undo/Redo 与保存内容保持不变。真实 3/1/0 匹配、
stale/late、selection invalidation、timeout、helper crash/restart、保存重开 `content.xml`、原 Find Bar
mouse/Return/focus/Accessible、中英 UI 与 DPR1/2 实际高亮 geometry 已通过。产品 source `2c81503`，
测试/evidence HEAD `5854833`；registered strong gate **29/30**，唯一失败仍为长期
`PARKED/HUMAN` 的 Save As picker。regex、diacritics、保护/复杂 selection 继续 Advanced / DEFERRED；
完整 Search、Classic 与 Writer 仍为 PARTIAL。


### Native keyboard navigation repeat — source938 / 2026-10-13

Official Writer `HOME_MOD1` / `END_MOD1` map to start/end of document in the pinned25.8.3.2
Accelerators. Four real editable/readonly cases failed after scrolling away from an unchanged cursor:
Core emits no new cursor callback for repeat boundary navigation. An epoch/ticket native key receipt
now reveals once for the initiating focused view; changed scroll/zoom/focus/session/key cancels it.
Old epoch/ticket and delayed-helper focus/wheel cases pass, with dirty and source bytes unchanged.
DPR2 final task19/19 and actual page1/page8 caret images are in ignored
`.local/keyboard-navigation-feature-2026-10-13/self-review.json`. This bounded Task is not full
navigation/Classic acceptance; source65 shared HIGH execution is17/17 plus both DPR71/71/454 PNG; existing Save As mismatch
remains PARKED. This historical keyboard Task preceded the physical page navigation slice below.

### Physical Go to Page slice — 2026-10-13

原官方Edit菜单order15 `.uno:GotoPage` 仅更新Registry映射为 `edit.gotoPage`；原顺序、来源与
可见性不变。该UNO是VCL对话框，应用使用已经验证的typed物理页API，不猜JSON参数。
[官方dialog XML](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/uiconfig/ui/gotopagedialog.ui)
与本机Dev runtime字节一致；[官方controller](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/source/dialog/gotodlg.cxx)
提供当前物理页、1至实际总页数、Page/of与OK/Cancel。Qt语义slice复用原Shell/组件，
Ctrl+G（unxwnt）与Ctrl+Shift+F5来自既有pinned Accelerators。实际页号来自页矩形/光标，
不使用Writer part0或fixture状态。readonly开放，未加载/非正文/未知状态关闭。

API Task source023已专项验证。UI Task base023+准确patch，软件DPR1/2各14/14，
包含四个新场景（1440/1280/800/390，两皮肤、三密度、明暗、中文/高对比度/只读）及
原Find/重复导航/鼠标格式邻近回归。实际菜单点击、Return/Space、Tab/ShiftTab/Escape、
Accessible.name、非法输入、重开dialog真实当前页与清洁文件字节通过；原光标揭示方法未
暴露给QML的warning/不可见负例保留，现由C++接收正确epoch的成功receipt揭示真实绘制光标。
新测试的零宽native矩形判断已改为更强的完整绘制光标包含断言；不削弱旧测试。
证据 `.local/go-to-page-feature-2026-10-13/ui-4/`、`ui-5/`，真实截图已查看。
当时共享HIGH/选区预检尚NOT RUN；同轮后续结果见下方。表格/保护/RTL仍不宣称支持。
原生/VCL像素一致性与Human完整Classic视觉仍HOLD；GoToPage暂采用现有caret揭示策略，
实际到第8页时其首行可位于viewport下沿，官方viewport定位仍需额外依据，未擅自polish。

同轮重新调度补齐已预检的普通 Find → Go to Page：实际forward/backward单段选区可用，
native anchor/endpoints再次核对，错/缺anchor拒绝，不释放未知/对象/IME guard。
API4 Logic6/Formatting9、UI6/7各14/14，新增原生五保存oracle通过。最终f5执行完整CTest17/17（939.08s），DPR1 75/75、软件DPR2 74/75；
唯一失败是已有PARKED SaveAs预选，Go/Find及邻近场景通过，零捕获QML warning。整体HIGH PARTIAL；
f5 exact hosted Static quality SUCCESS，索引见STATE。没有把DPR2失败算PASS或把机器slice当Human视觉验收。
上方collapsed-only是最初Task边界，最新有界能力已包括实际验证的单段选区；
跨段/表格/保护/RTL仍不计已验收，完整Classic/Writer PARTIAL、ACCEPT WITH CONDITIONS。

### Selected-table insertion safety — 2026-10-13

Actual native SelectTable can leave focused-paragraph endpoints collapsed while selecting all cells.
The pre-fix typed1x1 insertion erased both controlled A1/B1 texts. Native selection kind now independently
fences insertion/replacement/navigation; the frontend keeps formatting snapshots but does not treat the
opaque table range as a collapsed cursor. Original corrupted ODF, failed broad-context UI fix and timeout
remain in ignored evidence. Source73 complete related gate passes: Writer14/Formatting36/Logic22,
current DPR2 relevant13; globalCTest16/17 preserves the known SaveAs picker failure. Feature safety PASS
and Repository DEGRADED are separate. No SelectTable/Merge UI is opened by this fix; single-level native
readonly/outside/history preflight is verified, the next typed selection slice remains READY. See STATE.

### Table selection v1 — 2026-10-14

原官方 Table > Select 顺序和四个身份保持不变：`.uno:EntireCell`、`.uno:EntireRow`、
`.uno:EntireColumn`、`.uno:SelectTable` 分别连接 `writer.tableSelectCell`、
`writer.tableSelectRow`、`writer.tableSelectColumn`、`writer.tableSelectTable`。应用没有从 toolbar
状态或可见文字猜测表格：worker 解析真实 `LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED` 的单层
`inList`、row/column 与尺寸，维护单调 generation，并在 dispatch 前再次核对原生段落、caret、
selection kind、graphic context、epoch 和完整 cell identity。四命令均无参数；raw/带参数入口拒绝。

受控 2x2 Writer 表格证明 Cell/Row/Column 在 B1 的精确选择范围、readonly A1 范围、outside-table
无选区、零 dirty/history 和九份 exact `content.xml`。其中 EntireCell 的原生 result 明确出现
`success=false` 假阴性；实现只对该已证实命令结合 matching receipt 与实际 native TEXT selection
完成，Row/Column/Table 仍要求正向 result。共用路径继续覆盖排队 cell move 的 stale generation、
重复请求、双 deadline、late result、helper kill/restart 与 reopen。选择不创建 edit intent；同一
baseline 的 control-save 与 selected-save 做 exact `content.xml` 对照，原 source/readonly 字节不变。

实际 Classic 菜单的 Cell mouse、Row Return、Column Space，以及原 Select Table 的 mouse/Return/Space/
palette、focus restore、Accessible.name 和 readonly 均在软件 DPR1/2 通过；截图直接显示单格、整行、
整列和整表原生高亮。Feature HIGH gate 的 18 个注册 CTest 全部通过，完整 Design Lab DPR1
82/82、478图；DPR2完整执行81/82仅复现已PARKED的Save As预选失效，明确排除该用例的其余
81/81、467图通过。定向两 DPR 各11/11、116图；受核对的945张图均零 QML warning，详见
STATE。Nested/protected/complex
table 仍 DEFERRED，Merge 的真实 Undo 格式负例继续 PARKED；完整 Table/Classic/Writer 继续 PARTIAL。

### Automatic Footnote v1 — 2026-10-14

官方 Standard 顺序 46 的 `.uno:InsertFootnote` 和 Insert > Footnote and Endnote > Footnote 保持
Writer 25.8.3.2 原位置、标签和 Colibre `insertfootnote` 资源，现连接
`writer.insertFootnote`。固定 `swriter.sdi` 证明该槽是可无参数调用的 `SfxVoidItem`；本切片只做
自动编号，不发送未验证的 `NoteAnchorText` 或 `FontName`。前端和 helper 复用真实 paragraph、
caret、selection、epoch、readonly 与单 pending guard；generic raw 参数入口拒绝。

真实 Writer 流程证明脚注引用、中文脚注正文、两级 Undo/Redo、dirty、保存和重开。只读入口在
toolbar/menu/Accessible 都禁用且文件字节不变；helper kill 后 recovery guard 保留未确认修改并可
在 fresh copy 重启。Core 25.8 在脚注内未更新 EnabledPayload，第二次 dispatch 返回 false；实现只在
Undo count、段落、caret 与 selection 都未变时移除该 no-op intent，不把已有脚注清成 clean。
精确 source `dac4838` 完整 CTest 18/18，其内 DPR1 84/84；脚注两入口定向 DPR1/2 各4/4、各6图，
零 QML warning。独立 recovery DPR1/DPR2 各83/84，都只复现 PARKED 的 Save As picker；明确排除
该函数后各83/83、473图，946图由 recovery 核对。一次 DPR1 PASS 不覆盖这些负例。Endnote、
Special dialog、手动 anchor/font、保护/复杂上下文与 Human 视觉尚未验收；完整 Classic/Writer
继续 PARTIAL。

### Automatic Endnote v1 — 2026-10-14

官方 Standard 顺序 47 的 `.uno:InsertEndnote` 和 Insert > Footnote and Endnote > Endnote
保持 Writer 25.8.3.2 原位置、标签与 Colibre `insertendnote` 资源，现连接
`writer.insertEndnote`。固定 `swriter.sdi` 和 `textsh1.cxx` 证明 Endnote 与 Footnote
共用处理器，由无参数槽位身份选择 note class；应用不发送未验证的
anchor/font 参数。两类 note 共用一个 pending guard，前端与 helper 分别复核
command allowlist、epoch、paragraph、caret、selection、readonly 和 native enabled state。

真实 Writer 流程证明尾注引用 `i`、中文正文、两级 Undo/Redo、dirty、保存和重开；
独立 ODF oracle 核对 `text:note-class="endnote"`、citation/body 以及 same-session
Undo/Redo content identity。只读文件字节不变，脚注/尾注交叉 pending 被拒绝，两种
helper kill/restart 各自恢复。Classic toolbar mouse 和 Insert 子菜单 Return 的 focus/
Accessible/readonly/epoch guard 在真实 QML 通过。

产品提交 `c56b6a0`，精确验证 HEAD `a2524dc`。writer-formatting **41/41**（
307.57s）；排除既有 PARKED Save As picker 函数后，软件 DPR1/2 各 **85/85**、
各 479 图，report QML warnings 为空。完整 CTest **17/18**，唯一失败两次均为
`classicSaveAsPickerWorkflow` confirmation-button 生命周期；该路径未被本 Feature 修改，原始
负例保留，因此 Endnote v1 **FEATURE GATE: PASS** 与 Repository Health
**DEGRADED / KNOWN UNRELATED FAILURE** 分开记录。手动 anchor/font、Special dialog、
protected/nested/complex contexts 与 Human 视觉继续 DEFERRED；完整 Classic/Writer
继续 PARTIAL。

### Bookmark v1 — 2026-10-14

官方 Standard 顺序 48 的 `.uno:InsertBookmark` 和 Insert 菜单原入口保持 Writer 25.8.3.2 的位置、
标签与 Colibre `insertbookmark` 图标，现连接 `writer.insertBookmark`。应用提供受控 name dialog，
只发送已由固定源码与真实 runtime 证明的 `Bookmark:string`；缺参会打开 Core dialog，v1 不猜
`BookmarkText`。空名、重复名、控制字符、`/\\@*?\",#;` 与超过 1024 UTF-8 bytes 的名称均被拒绝。
入口在只读/无可验证文本上下文中 disabled，mouse、Return、focus restore 与 Accessible.name 使用
生产 QML 路径。

真实 runtime 表明有效插入可得到 `success=false`，而 bookmark 已实际存在；实现以有界
`.uno:Bookmarks?namePrefix=` catalogue 的 exact identity 变化确认该特定命令，没有把例外推广到
其他 UNO。Unicode bookmark、Undo/Redo、dirty、save/reopen、readonly 原文件、stale/late result、
timeout、helper disconnect/restart 与独立 ODF oracle 均通过。

产品 source `c822a86` 的 targeted 6/6、writer-formatting 45/45、Shared Core Smoke PASS；Bookmark
专项目标在软件 DPR1/2 各 5/5、各 13 图且无 QML warning。共享 protocol/session/helper 改动按
HIGH-RISK 执行完整 CTest 17/18；唯一失败是未改动并已 PARKED 的 Qt Quick Save As picker，明确
排除该函数后的 DPR1 88/88、492 图以及完整 DPR2 89/89、503 图通过。Feature v1 PASS 与
Repository DEGRADED 分开记录。duplicate error 同时显示 dialog/banner 为 P3 DEFERRED；bookmark
管理、保护、cross-reference 与 Human 视觉仍未验收，完整 Classic/Writer 继续 PARTIAL。

### Bookmark live catalogue and Go To v1 — 2026-10-18

Writer 25.8.3.2 的 `insertbookmark.ui` 在原 Bookmark 对话框内提供已有书签列表和 `Go to` 动作；
固定源码中的 `GotoSelectedBookmark()` 与 pinned runtime 共同证明实际导航参数为
`.uno:GotoMark` 的 `GotoMark:string`。应用没有新增另一个 Bookmark 入口，也没有猜测通用分页参数：
Standard 顺序 48 与 Insert 菜单仍打开原有 typed dialog，该 dialog 现显示实时
`.uno:Bookmarks?namePrefix=` catalogue，并只向当前 catalogue 中的 exact 名称发起 typed navigation。
初次打开不隐式选择第一项，插入与导航继续共享清楚的功能边界。

session/helper 双层核对 document epoch、catalogue generation、ticket、目标名称、native text context 与
单 pending fence。导航前后必须保持 Undo/Redo history 和 dirty 不变，并从真实 caret geometry 推导物理页；
readonly 文档允许导航。catalogue replacement、selection invalidation、stale/late result、helper disconnect/
restart 与 timeout quarantine 均有确定性路径。真实 range bookmark 可以通过 current-bookmark 查询确认
exact identity；Writer 对 collapsed point bookmark 不暴露该 identity，因此应用只报告
`observed-movement` 或 `idempotent-unconfirmed`，不会把“位置未变”伪装成 exact target PASS。

Classic dialog 的 mouse、list keyboard、Return、Tab/Shift+Tab、focus 与 Accessible 文本均走生产 QML。
产品提交 `d961b0a`、pending-name/busy-keyboard 安全修复 `31d53ac` 与相邻 toolbar
测试隔离修复 `08e1dbc` 的 exact-source 验证为：Shared Core Smoke **11/11**；
Formatting **122/122**；Logic **43/43**；注册 CTest **22/23 suites**，唯一失败为未改动且
指纹一致的 Qt Quick Save As picker（Design Lab **142 passed / 1 failed**）。排除且仅排除该已登记
picker 后，DPR1 与 DPR2 广矩阵各 **142/142**、**665** 张受控截图，两份 report 的
`sourceCommit` 均精确为 `08e1dbce1abb7822507346bca9ec541c15b63384`，`qmlWarnings`
均为空。原始 `DelegateModel::cancel` / engine-destruction warning 和早期长 socket 路径、Hyperlink
滚动断言负向证据保留。因此 catalogue + Go To 是 **bounded v1 DONE**，Repository Health
继续 **DEGRADED**。Delete 现由下方 exact typed slice 闭合；完整 rename/protection/complex-hidden
target 与 Human Classic 视觉仍为 **PARTIAL / NOT RUN**，完整 Classic/Writer 继续 **PARTIAL**。

### Exact Delete Bookmark v1 — 2026-10-18

Writer 25.8.3.2 的 `insertbookmark.ui` 在现有 Bookmark 对话框中把 Delete 放在 Go to 与
Insert 之间，官方 `DeleteBookmark()` 直接执行 singular `.uno:DeleteBookmark`，不显示确认框。
Writer SDI 和 pinned runtime 共同证明唯一参数为 `Bookmark:string`。应用没有改动官方原始顺序、
registry identity 或 catalogue source：原 Standard / Insert 入口仍打开同一 typed dialog，Delete
只使用当前 catalogue generation 中用户精确选中的名称。

session 先保留 edit intent，再核对 document epoch、catalogue generation、单 pending intent、exact
target 与 writable native context；worker 独立重新核对这些条件。成功不依赖 Core 的
`success` / `wasModified`：命令回执只是必要传输证据，权威终态还必须同时证明
after catalogue 等于 before catalogue 只减去 exact target、Undo `+1` 且 Redo `0`。成功时先发布
权威 catalogue 再发终端 result，避免 UI 短暂显示已删除的旧 target。

readonly 入口 disabled。protected exact bookmark 在当前 public LOK 中没有可依赖的 protection
state，所以 v1 不伪造主动 disabled，而是在 helper 内将未改 catalogue/history 的结果严格证明为
safe no-op。stale/foreign result 被忽略，catalogue invalidation 不能被旧 result 越过；deadline、matching
malformed/ambiguous terminal state 或 helper failure 进入 dirty unknown / recovery required，旧 helper 的 late
callback 不能清掉保护，explicit reopen/restart 才恢复。

候选阶段保存的受控 ODT oracle 覆盖 baseline/delete/Undo/Redo/reopen：只删除 `LM Exact 中文 %`，
保留 `LM Exact 中文 % extended` 和 `LM Other α`；Undo 恢复基线，Redo 与 reopen
保持删除结果。五个阶段均为 152 段，可见正文 SHA256 一致；同一 workflow/oracle
又在 exact registered gate 独立通过。Classic UI 的 mouse、
keyboard/Return、focus restore、Accessible 文本与动态 catalogue 更新都走 production QML。

应用 source `6b8d7c9`、验证 source `43e6268` 的终态为：Shared Core Smoke **11/11**；
Logic **52/52**；Formatting **123/123**（881.128s）；raw CTest **22/23 suites**，
唯一失败是指纹一致的既有 Qt Quick Save As picker（Design Lab **144 passed / 1 failed**）。
只排除该已登记函数的 exact-source DPR1/DPR2 各 **144/144**、各 **669 captures**，
report `qmlWarnings` 均为空。首次 strong gate 的 900.12s Formatting watchdog timeout、Save As、
`DelegateModel::cancel` 与 teardown pending-item warning 都保留；1080s maintenance 只调整完整注册
进程 watchdog，不改任何功能 deadline。

因此 exact Delete 是 **bounded v1 DONE**，Bookmark insertion/catalogue/Go To/Delete 形成普通管理
checkpoint。完整 rename/protection/complex-hidden target 与 Human Classic 视觉仍是
**PARTIAL / DEFERRED / NOT RUN**。一个未复现数据错误的 P2 边界是：相同内容的 catalogue
refresh 理论上可以推进 generation，导致安全的 no-op 保守地进入 recovery quarantine；该点
不值得在当前 Feature 90→95 阶段扩展整个 IPC 协议，保留 DEFERRED。

### Web Hyperlink v1 — 2026-10-14

官方 Standard 顺序 45 和 Insert 菜单顺序 18 的 `.uno:HyperlinkDialog` 保持 Writer 25.8.3.2
原位置、`Hyperlink...` 标签、Ctrl+K 与 Colibre `hyperlinkdialog` 图标，现连接
`writer.insertHyperlink`。固定源码与真实 runtime 证明该命令只提供 enabled 状态和官方 dialog
身份；实际有界修改使用 `.uno:SetHyperlink` 的 `Hyperlink.Text:string`、
`Hyperlink.URL:string`。应用只允许完整 http/https 地址，拒绝 generic raw dialog/mutation dispatch，
不猜 mail、file、文档内 target 或其他参数。

折叠光标会插入用户提供的显示文字，普通同段选区会保持当前文字并只添加链接。session 与 helper
分别复核 epoch、text-context generation、paragraph、caret、anchor、native selection、readonly 和单
pending intent；late result、timeout 与 helper disconnect 不能清除未确认 dirty。真实 Core 对有效
`.uno:SetHyperlink` 返回 `success=false`，实现依据新增 Undo 历史确认这一已证实 mutation，不把假阴性
推广到其他命令。

产品 source `bd44aca` 的 targeted 6/6、完整 writer-formatting PASS、Shared Core Smoke PASS，
Classic toolbar mouse、Insert menu Return、Ctrl+K selected-text 在软件 DPR1/2 各 5/5，manifest
无 QML warning；独立 ODF oracle 核对 baseline/applied/Undo/Redo/reopen。完整注册 CTest 的新增
Ctrl+K 陈旧断言已修复并以 architecture-runtime 14/14 重跑；最终 exact-source CTest 18/18，
排除 PARKED picker 的完整软件 DPR1/DPR2 各 91/91、502 图且零 warning。Qt Quick Save As picker
在同一 batch 早期和历史 source 的间歇性失败仍保留，不能由后来 PASS 抹掉。mail/file/document
targets、编辑/移除链接、跨段/保护/复杂选区与 Human 视觉继续 NOT IMPLEMENTED / NOT RUN；完整
References、Classic 和 Writer 仍 PARTIAL。

### Open external Web Hyperlink v1 — 2026-10-20

已有 `.uno:SetHyperlink` 插入流程之外，真实 Writer 画布现在支持 Ctrl+单击后有界打开外部 web link。
Qt 先把 LOK mouse release 排入同一 document queue，再发送已验证无参数的
`.uno:OpenHyperlinkOnCursor`；目标只来自当前 epoch 的
`LOK_CALLBACK_HYPERLINK_CLICKED`，不从 visible text、selection 或 tile geometry 猜测。固定 runtime
的负证据表明，仅发送原始 Ctrl+mouse 即使命中精确链接 rectangle 也不产生该 callback，因此组合路径是
当前可验证的最小官方 action。off-link 仍由 Core no-op。

收到目标后应用先显示 modal confirmation，Cancel 初始聚焦，URL 可选择；只有当前 request 的 Open 会调用
平台 URL handler。严格 parser 拒绝超过 8 KiB、非法/非 round-trip UTF-8、控制字符、userinfo、无 host
以及非 http/https scheme。取消、supersede、stale epoch/request、reset/reopen、helper disconnect/restart
均 fail closed；readonly 可导航且 dirty、Undo/Redo history、保存重开 identity 不变。generic raw
`.uno:OpenHyperlinkOnCursor` 参数在 session/helper 双层拒绝。

产品 source `64da8ff` 的 targeted Formatting **4/4**、完整 writer-formatting PASS、Shared Core Smoke
**11/11**；registered strong gate **29/30**，唯一失败为未改动且已 PARKED 的 Save As picker。完整
Design Lab **171/172、760 captures**，DPR2 原 Classic hyperlink 场景 **5/5、13 captures**；mouse、
Escape/Cancel、Open、focus/Accessible、English/zh_CN runtime retranslation 均通过，两份 report 都无 QML
warning。图片显示对话框布局无裁剪；Human/官方 VCL pixel parity 仍 NOT RUN。mail/file/document-internal
target、编辑/移除链接与复杂 selection 继续 DEFERRED/PARKED；完整 hyperlink/Classic/Writer 仍 PARTIAL。

### Bookmark page-number cross-reference v1 — 2026-10-14

官方 Standard 顺序 49 和 Insert 菜单顺序 20 的 `.uno:InsertReferenceField` 保持 Writer 25.8.3.2
原位置、`Cross-reference...` 标签与 Colibre `insertreferencefield` 图标，现连接
`writer.insertReference`。官方源码和固定 runtime 证明该 UNO 只负责 dialog/state 身份；实际有界
mutation 使用 `.uno:InsertField`，精确参数为 `Type:unsigned short=13`、
`SubType:unsigned short=2`、`Name:string`、`Content:string` 与 `Format:uint32=0`。该 Core 对错误的
`unsigned long` Format 会静默忽略，应用不以名称猜类型，也拒绝 generic raw dispatch。

v1 dialog 接收已经存在的 Bookmark 名称并明确显示 `Reference format: page number`。worker 通过
`.uno:Bookmarks?namePrefix=` 核对 exact target，再执行 epoch/context/ticket、readonly、native caret/text
和单 pending guard；stale/late、missing target、helper 断开及含糊 receipt 均不能清除保存保护。实际
Writer 测试覆盖 bookmark 创建后的页码引用、Undo/Redo、dirty、save/reopen、readonly bytes 和 helper
restart，独立 ODF oracle 核对 field identity。

产品 source `b467eeb` 的 Reference targeted 5/5、protocol 4/4、完整 writer-formatting PASS
（342.13s）；exact-source DPR1/DPR2 DesignLab 排除 PARKED picker 后各 93/93、各 509 captures；十四张 Reference
截图、toolbar mouse 与 Insert menu Return 路径通过，两份 report 都是 source `b467eeb` 且零 QML
warning。完整 CTest 17/18、DesignLab 93/94，唯一失败是未改动且已 PARKED 的 Save As picker，不能
归因于本功能。错误构建目录/缺 runtime 的配置失败保留为负证据。target browser、reference text/其它格式、
管理/保护/复杂选区继续 DEFERRED；完整 References、Classic 和 Writer 仍 PARTIAL。

### Comment insertion v1 — 2026-10-14

官方 Standard 顺序 52 和 Insert 菜单顺序 13 的 `.uno:InsertAnnotation` 保持 Writer 25.8.3.2
原位置、`Comment` 标签与 Colibre `insertannotation` 图标，现连接 `writer.insertComment`。固定源码、
UITest 与真实 runtime 共同证明本有界 mutation 使用 `Text:string`、`Author:string`；Qt dialog 不发送
未经验证的 Html/Date 参数，也不猜用户 profile author。generic raw UNO dispatch 被拒绝。

session/helper 分别复核 document epoch、text-context generation、原生 paragraph/caret/selection、
readonly、native enabled state 与单 pending intent。collapsed cursor 和同段 backward selection 均通过；
文本与 author 支持中文及合法 emoji，拒绝空值、控制字符、孤立 surrogate 和超过 64 KiB / 1 KiB
UTF-8 budget 的输入。Core 对真实插入仍给出 `success=false`，因此实现只接受 author 匹配且含 html 的
`LOK_CALLBACK_COMMENT action=Add` 作为完成证据；timeout/断连保持未确认 dirty，只有 history、段落、
caret 和 selection 全部未变时才证明 no-op。

真实 Writer 流程覆盖 stale/raw rejection、Undo/Redo、dirty、save/reopen、readonly bytes、helper
kill/restart 与五阶段 ODF oracle；selected comment 恰有一个 `office:annotation-end`，collapsed comment
没有。Classic toolbar mouse 与 Insert menu Return 的 dialog、Tab focus、Accessible.name、focus restore
和 readonly disabled 在生产 QML 通过。产品 source `a7db00d` targeted formatting **5/5**；exact-source
comment UI **4/4**、七张截图。首轮 applied screenshot 在新的 tile batch 完成前过早截取，测试现显式
等待 `paintedTiles` 增长及 in-flight 归零，重跑两入口正文均可见；失败证据没有被覆盖。

精确应用 source `3d897e9` 完整注册 CTest **18/18**（1097.64s）；软件 DPR1 **96/96**、
527 captures；DPR2 完整运行 **95/96** 仅复现 PARKED Save As picker，排除该用例后
**95/95**、516 captures；两档零 QML warning。缺 runtime、literal `$PWD`、一次编译类型推导和错误 Wayland runtime 调用均
保留为 negative evidence，不计 PASS。当前 v1 只闭合插入；批注列表/气泡、导航、编辑、删除、resolve、
thread、profile identity、复杂/保护上下文和 Track Changes 尚未实现。下一 READY 是利用真实
COMMENT callback/catalogue 证据建立可见列表与导航契约；完整 Comments、Classic、Writer 继续 PARTIAL。

### Comment catalogue and navigation v1 — 2026-10-14

Writer 25.8.3.2 的 `.uno:ViewAnnotations` / `getPostIts` 提供当前文档的原生批注集合；应用将其作为
catalogue 事实来源，并在 `LOK_CALLBACK_COMMENT` 后重新查询，而不是从插入历史、文件名或当前
selection 推导列表。parser 采用 4 MiB、4096 comments、字段长度与 geometry 数量预算，任一损坏条目
都会原子拒绝整批；批注 HTML 只转换成 inert plain text，不作为 QML rich text 执行。

`DocumentSession::goToComment(id, catalogueGeneration, epoch)` 是内部 typed API，不伪装成
Command Registry 或猜测 `.uno` 导航参数。comment id 只在当前 epoch catalogue 内有效；session/helper
共同校验 epoch、catalogue generation、ticket 和重新查询后的 exact id。worker 使用第一个原生 text
range，缺失时使用 anchor rectangle，并通过文档内部 mouse action 定位；返回后还验证 Undo/Redo 数量
没有改变。stale/late result、catalogue invalidation、helper disconnect/restart 和同步 reentrancy 都会清理
in-flight 状态。只读文档允许导航，但 dirty 与历史保持不变。

Classic Sidebar 的 Comments deck 现在显示实际作者、日期、resolved 标记和正文，支持 mouse 与 Space
激活、焦点返回文档、Tooltip 和 `Accessible.name`；没有批注时显示明确空状态。exact source
`5febd9236541dfce366b8d3367c7469275e4fe20` 的 parser/workflow/crash **6/6**、完整
writer-formatting **57/57**、Shared Core Smoke **4/4**；软件 DPR1 完整 **96/96**、531 captures，
DPR2 完整运行 **95/96** 只复现 PARKED Save As picker，显式排除该函数后 **95/95**、520 captures；
两档 report source identity 一致且零 QML warning。exact-source 完整注册 CTest **17/18**，唯一失败
仍是该 picker；更早 candidate 发现的陈旧 Fcitx 断言已修正，当前 architecture-runtime PASS，独立
**14/14** 证据仍保留。

本 v1 只闭合 catalogue/list/navigation。原生气泡视觉、编辑、删除、reply、resolve、thread/profile
identity、保护/复杂选区与 Track Changes 仍为 DEFERRED / NOT IMPLEMENTED；完整 Comments、Classic、
Writer 继续 **PARTIAL**。下一 READY 是 Comment delete native contract preflight，必须先证明 target 参数、
Remove callback 与 catalogue/Undo/save identity，不能以列表行号或 guessed UNO 参数删除。

### Comment deletion v1 — 2026-10-15

Writer 25.8.3.2 的 `TextShell::ExecField()` 将 `.uno:DeleteComment` 的 `Id` 读取为
`SvxPostItIdItem` 字符串并转换为 `uint32`；Qt 侧因此只接受规范十进制 `1..4294967295`，拒绝零、
前导零、符号、溢出和 catalogue 外 identity。`DocumentSession::deleteComment(id,
catalogueGeneration, epoch)` 与 helper 分别重验 current epoch、当前 catalogue generation、exact id、
已知 native writable 状态和单 pending intent，generic raw dispatch 不参与该流程。

真实 25.8.3.2 runtime 的直接 LOK 探针观察到 matching `COMMENT Remove(id)`；集成 helper 的同一操作
有时没有转发该 callback，且 `.uno:DeleteComment` receipt 固定为 `success=false`，但权威 catalogue 已
移除目标并新增一条 Undo。实现保留这项负证据：receipt 的布尔值不作为成功判断；只有 matching Remove
或 exact receipt 提供完成边界，且目标从重查 catalogue 消失、Undo 恰好 `+1`、Redo 为零时才确认成功。
未变化时必须同时证明 catalogue 与 Undo/Redo 全部不变；其它含糊结果继续保持 dirty/save 保护。

Classic 原 `Edit > Comment > Delete Comment` 入口连接当前已导航批注，Sidebar 每行提供显式删除按钮；
mouse/Return、焦点回正文、Tooltip、`Accessible.name`、readonly disabled、stale generation、helper
disconnect/restart、Undo 回到 clean、Redo、save/reopen 均有真实路径。高级 thread/author/all-comments
删除、编辑、reply、resolve、气泡视觉、保护/复杂上下文与 Track Changes 仍为 DEFERRED；完整 Comments、
Classic、Writer 继续 **PARTIAL**。精确 source 与强门禁结果由 STATE 的本 Feature checkpoint 记录。

### Track Changes navigation and single decision v1 — 2026-10-15

固定 Writer 25.8.3.2 的 `sw/sdi/swriter.sdi` 证明 `.uno:NextTrackedChange`、
`.uno:AcceptTrackedChange` 与 `.uno:RejectTrackedChange` 分别使用同名 `SfxUInt32Item`；应用只接受
原生 `AcceptTrackedChanges` catalogue 中的规范正 uint32 identity，不以列表行号、当前 part 或 UI
selection 猜测 target。catalogue parser 对响应总字节、revision 数量、文本与 geometry 数量设置硬上限，
任何损坏条目都会原子拒绝整批。

导航 typed API 同时校验 document epoch、catalogue generation、ticket、权威 catalogue 重查与 exact id；
完成还必须观察 matching `CurrentTrackedChangeId`、实际 text selection geometry，并证明 Undo/Redo history
不变。Accept/Reject 只在已导航的 writable exact revision 上启用；完成要求目标从重查 catalogue 消失、
其它 revision 不变、Undo 恰好 `+1`、Redo 清零，并具有 matching `REDLINE Remove` 或 exact command receipt
作为 trailing boundary。固定 runtime 对成功决定仍可能返回 `success=false`，该布尔值不作为成功或失败结论；
含糊 mutation 保持 dirty/save 保护，只有 catalogue 与 history 都精确不变才确认 no-op。

原 `Edit > Track Changes` Previous/Next/Accept/Reject 入口和 Classic `Manage Changes` Sidebar 现在连接同一
Command Registry；mouse、keyboard、focus restore、Tooltip、`Accessible.name` 与 readonly disabled 均由
生产 QML 验证。产品 source `36ee595` 的 targeted native 与 Classic UI 各 **6/6**；完整 CTest
**18/18**（779.99s）；软件 DPR1 **98/98**、538 captures，DPR2 排除已由 DPR1 覆盖且长期 PARKED 的
Save As picker 后 **97/97**、527 captures，两档 report source identity 一致且零 QML warning。Accept 与
Reject 都覆盖 Undo/Redo、dirty、save/reopen、readonly bytes、stale generation、helper kill/restart 和独立
ODF oracle。

Track recording 开启后的状态变化可以观察，但打开文档时的初始 checked state 不可可靠取得，因此本 v1
没有伪造 Record toggle；在该 checkpoint 中批量决定尚未实现，后续 bounded v1 见下节。过滤、
多作者、保护/复杂 revision、完整 Manage dialog、Comment edit/reply/resolve 与 native balloon parity
继续 PARKED / DEFERRED。该 Feature 只说明已有单条修订的
导航与决定普通工作流闭合，完整 Review、Classic 和 Writer 仍为 **PARTIAL**。

### Accept All / Reject All tracked changes v1 — 2026-10-15

固定 Writer 25.8.3.2 `sw/sdi/swriter.sdi` 将 `.uno:AcceptAllTrackedChanges` 与
`.uno:RejectAllTrackedChanges` 声明为无参数 `SfxVoidItem`；同版 upstream tiled-rendering
测试以两条 redline 验证批量决定后 catalogue 清空。真实 runtime 复现这一行为：
Accept All 保留两段插入文本，Reject All 恢复原文，两者都只新增一条 Undo；Undo 恢复
全部两条 revision 并回到 clean，Redo 再次批量决定，save/reopen 保留正确 ODF 终态。

`DocumentSession::decideAllRedlines()` 不使用 UI selection、行号或单条 id；它和 helper 独立重验
document epoch、catalogue generation、native writable/readonly、non-empty authoritative catalogue 与
其它 pending operation。完成必须同时观察 exact success receipt、catalogue 清空、Undo 精确 `+1`
和 Redo 清零；含糊 mutation、timeout 或 helper 断开仍保持 dirty/save 保护。只读从 UI、session、worker
三层拒绝，文件字节不变。

原 `Edit > Track Changes > Accept All / Reject All` 菜单顺序保留，Classic `Manage Changes`
Sidebar 也显示相同两个批量入口；mouse、keyboard、focus restore、Tooltip、`Accessible.name`
和 readonly disabled 均经生产 QML 验证。产品 source `61bf57e` 的 targeted redline regression **8/8**、
bulk UI **4/4**，exact-source CTest **18/18**（870.47s）；DPR1 **108/108**，DPR2 完整
运行 **107/108** 只复现已 PARKED 的 Save As picker，排除该单函数后 **107/107**、
552 captures、零 QML warning。

保护/复杂 revision、过滤/多作者管理、recording initial state
和完整 Manage dialog 未被本 Feature 宣称完成；Accept/Reject and Move to Next 的后续 bounded v1 见下节。
初次 preflight 复用旧 fixture 时 TrackChanges 录制状态未
持久，异常 cleanup 在任何批量命令发送前引发 Core close crash；该负证据保留，不冒充批量
命令崩溃。完整 Review、Classic 和 Writer 继续 **PARTIAL**。

### Accept / Reject and Move to Next v1 — 2026-10-15

固定 Writer 25.8.3.2 `sw/sdi/swriter.sdi` 将 `.uno:AcceptTrackedChangeToNext` 与
`.uno:RejectTrackedChangeToNext` 定义为同名 `SfxUInt32Item` 参数；同版 Writer handler 先按该 id
决定 exact revision，再执行原生 next-change 导航。真实 runtime 的 first/last 四组 probe 证明命令会
在剩余 catalogue 中 wrap 到准确下一项并更新 `CurrentTrackedChangeId` 与 selection geometry；省略参数
在 pinned LOK 下 disabled/no-op，因此没有用无参数 dispatch 猜测目标。

`DocumentSession::decideRedlineAndMoveToNext()` 复用 current epoch、catalogue generation、selected id
与 operation ticket；worker 在发送前独立核对 native current selection 和 writable state。成功必须同时
满足 exact target 消失、其它 revision metadata 不变、Undo 精确 `+1`、Redo 清零，以及返回的 next id、
catalogue 和真实 selection geometry 一致。只有一条 revision 时决定仍成功，但明确返回没有 next target；
late result、stale selection、readonly、timeout 或 helper 断开均不污染 dirty/history。

原 `Edit > Track Changes > Accept and Move to Next / Reject and Move to Next` 顺序保留，mouse、keyboard、
focus restore、Tooltip、`Accessible.name` 与 readonly disabled 均由生产 QML 验证。产品 source `a0a03ee`
及 deadline checkpoint `84ffbd4` 的 formatting suite **PASS 499.89s**；完整 CTest **17/18** 的唯一失败
仍为已 PARKED 的 Qt Quick Save As picker。排除该单函数的 DPR1/DPR2 当前 Design Lab 各 **109/109**、各 555 captures、
零 QML warning；DPR2 新场景另有 **4/4**、3 captures。首次 480 秒 suite timeout 保留，deadline 只增至
600 秒，没有改变 coverage、断言或 skip。

保护/复杂 revision、过滤/多作者、recording initial state 与完整 Manage dialog 不在该 bounded v1；
完整 Review、Classic 与 Writer 继续 **PARTIAL**。

### Show Track Changes — bounded v1（2026-10-15）

Writer 25.8.3.2 的 SDI 将 `.uno:ShowTrackedChanges` 定义为可在 readonly 文档使用的 boolean toggle；
Writer handler 以 `ShowTrackedChanges:boolean` 切换 hide-redlines view flag，state 由同一 native flag 反向给出。
产品 source `686e163` 只通过 typed epoch/ticket API 发送该参数，并由 native callback、修订 catalogue 与
Undo/Redo history 三重确认完成；假阴性 command receipt 不单独决定结果。由于 pinned Core 切换显示时没有
发 tile invalidation，DocumentSession 只在上述确认成功后执行一次全量 repaint。

两个真实 revision 的 writable/readonly 文档验证了插入修订在隐藏 tile 中消失、恢复后重新显示，catalogue、
dirty、Undo/Redo、保存重开及 readonly bytes 均不改变；stale epoch、重复提交、pending 中编辑串行化、helper
退出/重启也已覆盖。原 Edit > Track Changes > Show Track Changes 菜单已连接真实 Registry，mouse、Return、
focus restore、Accessible checkable/checked/name 均通过。完整 CTest **18/18**（1270.42s），新增场景 DPR1/2
各 **3/3**。过滤、多作者、保护/复杂 revision、recording initial state 和完整 Manage dialog 未由本切片完成；
完整 Review、Classic 与 Writer 继续 **PARTIAL**。

source `58ec34acef71d03760308d274608fabfca2e155d` 进一步根据同版本
`WriterCommands.xcu` 的 `TargetURL=.uno:ShowTrackedChanges` 把 View > Show Tracked Changes
原官方别名接入同一 typed action，保留 View 专用标签而不以 toolbar 标签替换。
DPR1 / DPR2 各 **3/3 PASS**、各 6 captures、`qmlWarnings=[]`；native workflow **3/3 PASS**，
Shared Core Smoke **11/11 PASS**。该增量只闭合原可见 View 入口，不扩大为完整 Review 完成。

### Help > Search Commands — application workflow bounded v1（2026-11-03）

Writer 25.8.3.2 `sw/uiconfig/swriter/menubar/menubar.xml` 在 Help 菜单原顺序 4 定义
`.uno:CommandPopup` / `Search Commands`。source
`16f8636abc8a618ff9250314ced8fec5191dbbb6` 保留这一官方表面 identity，但将它连到
产品已有的 Qt `LmCommandPalette`；搜索结果来自 `CommandSearchModel`，执行继续经
`CommandRegistry`，不猜测或直接发送 LibreOffice `.uno:CommandPopup`。

exact-source DPR1 相关 mouse/keyboard/focus 工作流 **4/4 PASS**；DPR2 单函数
**3/3 PASS WITH QUALIFICATION**。实际 PNG 已检查 Help 层级、选中行、palette 输入、
`Select All` 唯一结果与 `Ctrl+A`；真实 Registry dispatch 后文档恢复焦点，dirty 与
Undo/Redo history 不变。Shared Core Smoke **11/11 PASS**。DPR2 稳定复现既有
`DelegateModel::cancel: index out range 15 7` warning，故保留负证据且不声称
warning-free。完整 Help 功能、Classic 与 Human/Reviewer 验收继续
**PARTIAL / REVIEW_PENDING**。

### Classic `%PRODUCTNAME` presentation expansion — bounded parity v1（2026-11-03）

Writer 25.8.3.2 的 Help source 标签保留 `%PRODUCTNAME`，同版本
`officecfg/registry/data/org/openoffice/Setup.xcu` 把 product name 定义为 runtime
configuration value。source `bbd379a1fa63587d0ecbaba745097e6cf8e9cb05` 因此不改写
`ClassicReference.js` 或 `official-command-inventory.csv`，只在 Classic 展示边界从
`QGuiApplication::applicationDisplayName()` 展开令牌。生产界面现显示
`LibreOffice Modern Help` / `About LibreOffice Modern`，Accessible name 同步更新；两个
动作继续 disabled 且明确标识 `not implemented`，未伪造帮助或 About 功能。

exact-source DPR1 / DPR2 各 **3/3 PASS**、各 3 张 PNG、`qmlWarnings=[]`；实际
1280×800 / 2560×1600 截图中两个完整标签可读且未裁剪。DPR2 保留既有
`DelegateModel::cancel` raw warning。排除 Human-gated native Fcitx 的完整 registered
gate 为 **36/37 suites**；Design Lab **209 PASS / 1 known Save As failure / 1 intended
skip**，新 workflow 在完整矩阵内 PASS。该结论不声称 warning-free、完整 Help、
无条件 CTest 全绿或 Human/Reviewer 验收。ignored 索引位于
`.local/product-name-task/exact-bbd379a/verification.json`。

### Comment edit/reply native contract preflight — 2026-10-15

固定 Writer 25.8.3.2 的 `svx/sdi/svx.sdi` 与 `sw/sdi/swriter.sdi` 分别证明
`.uno:EditAnnotation` 使用 `Id/Author/Date/Text/Html/PositionX/PositionY`，`.uno:ReplyComment`
使用 `Id/Text/Html`；两条 handler 都要求按 exact uint32 id 找到已实例化的原生 `SwAnnotationWin`。
真实 runtime 在 tiled / non-tiled、valid id、正文/锚点点击与 active/no-argument 组合下均不能为 Reply
建立该 target，因此 Reply 始终 no-op，catalogue、dirty 与 history 不变。

EditAnnotation 可以按 valid id 修改权威 catalogue，设置 dirty、增加一条 Undo history，并在 ODT 保存重开
后保留内容；但 `.uno:Undo` state 始终 disabled，标准 Undo receipt 与 LOK Ctrl+Z 回退都无法撤销该修改，
重复相同文本还会继续增加 history。原生 `LoadReadonly=true` fixture 已报告 readonly 时，raw
EditAnnotation 仍然修改正文、dirty 与 history。应用层 guard 可以拒绝 readonly，却不能安全补造缺失的
document Undo/Redo，也不能以固定 `success=false` receipt 判断 mutation。

因此本预检没有暴露 Edit 或 Reply UI，两项进入 **PARKED**：只有固定 runtime/upstream 提供稳定 target、
document Undo/Redo 与 readonly 语义后才恢复。ignored 法证摘要位于
`.local/comment-edit-reply-preflight-2026-10-15/verification.json`（SHA256
`b4e0456c2b8e2f5d37cf8b6d670c14e8cb9c29034913738ef8da6193db90823f`）；完整 Review、Classic 和
Writer 继续 **PARTIAL**。

### Header/Footer native contract preflight — 2026-10-15

官方 Writer 菜单将 `.uno:InsertPageHeader`、`.uno:InsertPageFooter` 放在 `Insert > Header and Footer`；
固定 25.8.3.2 SDI 将两者声明为 `PageStyle:string` + `On:boolean`。同版本 upstream tiled-rendering
测试也以 `Default Page Style` 和 true/false 查询、增删两项。真实固定 runtime 对两项都返回 per-style
state callback，启用会置 dirty 并增加一条 Undo；native readonly 拒绝 mutation，直接启用的 Header 和
Footer 可保存重开，独立 ODF oracle 同时找到 `<style:header>` 与 `<style:footer>`。

但两份独立受控 ODT 都证明当前 history 不完整：Undo 能移除刚启用的 Header/Footer，随后却保持
`RedoCount=0`、`.uno:Redo=disabled`，标准 Redo 无法恢复；首次启用的 Undo 后 dirty 也没有回到 clean。
因此本预检没有连接原 Classic 入口，Header/Footer 进入 **PARKED**，等待 pinned/upstream LOK 提供可靠
Redo 与 clean-state boundary。ignored 摘要位于
`.local/header-footer-preflight-2026-10-15/verification.json`（SHA256
`0b5bbebd5527c2e35e915b2c37e67f79d6a55cb66123821d380625a3f679ba2a`）；完整 Page Structure、Classic
和 Writer 继续 **PARTIAL**。

### Automatic Page Number Field v1 — 2026-10-15

固定 Writer 25.8.3.2 的 `sw/uiconfig/swriter/popupmenu/insertfield.xml` 将
`.uno:InsertPageNumberField` 放在 Field popup 第一项；`WriterCommands.xcu` 给出 `Page Number Field`
标签，同版本 SDI/handler 证明命令无参数。Qt 现在在原 Standard `Field` dropdown 和
`Insert > Field` 子菜单中连接唯一 registry command；Date/Time、Title、Author、Subject 与
More Fields 保持可见 disabled fixture，没有从相邻命令猜测契约。

typed API 同时校验 document epoch、原生 enabled 状态、writable exact paragraph/caret context 和单一
pending intent；generic raw dispatch 只接受空参数并重定向 typed path，任何 JSON 参数都拒绝。成功 receipt
清除已验证的 edit intent，使紧随其后的 Undo 可以信任 Core `ModifiedStatus=false` 回到 clean；失败、超时、
stale document 或 helper disconnect 继续保持 dirty/save 保护。

真实 ODT oracle 证明 baseline/Undo 均没有页码字段，applied/Redo/reopened 恰有一个
`<text:page-number text:select-page="current">`，且 Undo 与 Redo 的 `content.xml` 分别回到精确对应哈希。
Classic 实际路径覆盖 toolbar mouse、菜单 keyboard/mouse、focus restore、Accessible name/disabled、readonly
与 document-switch stale deferred action。产品实现为 `54178cf`，验证语义修正为 `256f25d`；完整 CTest
**18/18**（806.01s），软件 DPR1 **99/99**、542 captures，DPR2 排除已由 DPR1 覆盖的 PARKED Save As
picker 后 **98/98**、531 captures，两档零 QML warning。首轮 17/18 的 composite-entry 旧断言和后续
QTRY 级联失败保留为 negative evidence；修正后受影响函数 7/7 与完整 gate 均通过。

ignored evidence 位于 `.local/page-number-field-feature-2026-10-15/verification.json`（SHA256
`314da90a9bee43dfeaf5b736e9afdb65a0473c4ae25413f7d65e889ab142a587`）。该 Feature 不代表 Page Number
Wizard、Header/Footer、其它动态 fields 或完整 Page Structure 已完成。

### Automatic Page Count Field v1 — 2026-10-15

固定 Writer 25.8.3.2 的 `insertfield.xml` 将 `.uno:InsertPageCountField` 放在 Field popup 第二项；
`WriterCommands.xcu` 给出 `Page ~Count` 标签，同版本 SDI/handler 证明命令无参数并使用文档统计页数字段。
Qt 现在在原 Standard `Field` dropdown 和 `Insert > Field` 子菜单中连接唯一 registry command；Page Count
In Range 与其余未验证条目保持可见 disabled fixture，没有从 Page Number 的相邻位置继承命令契约。

typed API 校验 document epoch、原生 enabled 状态、writable exact paragraph/caret context，并与其它自动内容
插入共享单一 pending intent；generic raw dispatch 只接受空参数并重定向 typed path，JSON 参数全部拒绝。
helper disconnect/restart、stale document 与 readonly 均不会产生 mutation、dirty 或 history 污染。

真实 ODT oracle 证明 baseline/Undo 没有页数字段，applied/Redo/reopened 恰有一个
`<text:page-count>`；Undo/Redo 对应的 `content.xml` 哈希一致，readonly bytes 不变。Classic 实际路径覆盖
toolbar mouse、菜单 keyboard/mouse、focus restore、Accessible name/disabled 与 document-switch stale action。
产品提交 `1c3e0f3` 的 targeted native **5/5**、Classic DPR1/2 各 **3/3**；完整 CTest **17/18**，唯一失败
仍为已独立 PARKED 的 Qt Quick Save As picker。排除该单函数后的软件 DPR1/2 各 **99/99**、535 captures，
两档零 QML warning。

ignored evidence 位于 `.local/page-count-field-feature-2026-10-15/verification.json`（SHA256
`ee2f3bc4c8cd1cafb761943b77e93723f55b97c116d862002172a775185eeb76`）。该 Feature 不代表 Page Count In
Range、其它动态 fields、Header/Footer 或完整 Page Structure 已完成。

### Page Count In Range native contract preflight — 2026-10-15

固定 25.8.3.2 的 popup、Writer command metadata、SDI 与 handler 均定义无参数
`.uno:InsertPageCountInRangeField`；`DS_PAGE_RANGE` 的官方定义是当前 section 的页数，而不是文档总页数。
但 pinned LOK 在有效正文光标没有发布该命令的 `STATE_CHANGED`。第二个受控 probe 不等待 state、直接发送
官方无参数命令，receipt 为 `success=false`；光标、正文、dirty、Undo/Redo 均不变，保存后的
`content.xml` 与 baseline 哈希完全一致。readonly 也保持无修改。

第一个 probe 因等待永不出现的 state 达到 deadline，随后 Core 在 document teardown 中崩溃；backtrace
保留为 teardown 负证据，不能表述成该命令本身造成崩溃。由于应用既不能观察可用性，也不能执行受支持的
mutation，本条目继续为可见 disabled fixture 并进入 **PARKED**。ignored 摘要位于
`.local/page-count-in-range-field-preflight-2026-10-15/verification.json`（SHA256
`33e924aae9a7277c8a1b378927b8c6d3d386cc62da1802bdb0532f8808f0d121`）。恢复条件是 pinned/upstream LOK
提供可观察 state 和可执行的无参数 command，并具备 history/readonly contract。后续 fixed Date 的实现与
验证结果见下一节。

### Automatic Fixed Date Field v1 — 2026-10-15

固定 Writer 25.8.3.2 的 `sw/uiconfig/swriter/popupmenu/insertfield.xml` 将
`.uno:InsertDateField` 放在 Field popup 第四项；`WriterCommands.xcu` 给出 `Date (fixed)` 标签，同版本
SDI/handler 证明命令无参数。Qt 现在在原 Standard `Field` dropdown 和 `Insert > Field` 子菜单中连接唯一
registry command；variable Date 与其余未验证条目保持可见 disabled fixture，没有从相邻命令猜测契约。

typed API 校验 document epoch、原生 enabled 状态、writable exact paragraph/caret context，并与其它自动内容
插入共享单一 pending intent；generic raw dispatch 只接受空参数并重定向 typed path，任何 JSON 参数都拒绝。
失败、timeout、stale document 或 helper disconnect 会清除 pending，并保持既有 dirty/save 保护。显示文本和
日期格式由 LibreOffice 与运行 locale 决定，应用不硬编码某种日期字符串。

独立 ODF oracle 不依赖显示语言：baseline/Undo 没有日期字段，applied/Redo/reopened 恰有一个
`text:date`，其 `text:date-value` 可解析且在保存重开后稳定，并明确包含 `text:fixed="true"`；Undo 回 clean、
Redo/再编辑 dirty，readonly bytes 不变。Classic 实际路径覆盖 toolbar mouse、菜单 keyboard/mouse、focus
restore、Accessible name/disabled 与 document-switch stale action。

产品提交 `7dec8f2` 的 targeted native **5/5**、Classic DPR1/2 各 **3/3**。首轮 18-suite CTest 的
**16/18** 已通过，`design-lab` 与 `writer-formatting` 仅因旧 300/420 秒 deadline 超时；负证据保留。只把
deadline 提高到 360/480 秒后，受影响 suite **3/3**，完整 `writer-formatting` **67/67**。exact strong-gate
HEAD `fbd6401` 的软件 DPR1 **101/101**、550 captures；DPR2 **100/101**、540 captures，唯一失败仍为已独立
PARKED 的 Qt Quick Save As picker。两档零 QML warning，没有改变注册、environment、断言或 skip。

ignored evidence 位于 `.local/fixed-date-field-feature-2026-10-15/verification.json`（SHA256
`47f2fca4d2826d85a967a87b682a51250b26b0d6ec8274a99ced467f6f54f3ef`）。该 Feature 不代表 variable Date、
Time、其它 fields、Header/Footer 或完整 Page Structure 已完成。下一 READY 是
`.uno:InsertDateFieldVar` 的独立 variable Date native contract preflight。

### Automatic Document Title Field v1 — 2026-10-20

固定 Writer 25.8.3.2 的 `insertfield.xml` 将 `.uno:InsertTitleField` 放在 Field popup 第七项；SDI
定义无参数命令，`textfld.cxx` 将其映射为 DocumentInfo `DI_TITLE`。Qt 保留原 Standard `Field`
dropdown 与 `Insert > Field` 顺序，只把该项连接到 `writer.insertTitleField`；Author、Subject 与 More
Fields 仍保持独立 disabled fixture，没有从相邻 metadata field 猜测契约。

typed API 要求当前 document epoch、原生 enabled state、可写 exact paragraph/caret context 和唯一共享
automatic-content pending intent；raw JSON 参数、stale epoch、重复请求、selection/context 变化、readonly
与 helper disconnect/restart 均 fail closed。Title 的显示长度由文档 metadata 决定，因此 worker 不再套用
其它单字符 field 的 `caret + 1` 假设，而要求 native Undo `+1`、selection 不变、paragraph 改变且 caret
前移；具体字段身份继续由保存后的 ODF oracle 证明。

受控 ODT 同时固定 `dc:title` 和预期中文标题。baseline/Undo 没有 `text:title`，applied/Redo/reopened
恰有一个值完全相同的 `<text:title>`；对应 Undo/Redo `content.xml` 哈希一致，Undo 回 clean、Redo 回
dirty，readonly bytes 不变。原 Classic mouse/Return、document focus、Accessible 和 disabled state 在
DPR1/DPR2 各 **3/3** 通过且 report 零 QML warning；exact-source Formatting **5/5**、完整
writer-formatting **PASS**、Shared Core Smoke **11/11**。registered strong gate **29/30** 的唯一失败仍是
既有 Qt Quick Save As picker；native Fcitx 在 test-owned isolation 中通过且宿主状态不变。

产品 source 为 `f2be53bc52b026e07b974c9924f5339f21b3de33`；ignored evidence 索引为
`.local/title-field-feature/exact-f2be53b/verification.json`（SHA256
`58d91a3d60e5e0e36d8231de4a025005c806a0a58e08e21bd7134ab7510bf3db`）。fixture 缺少
`meta.xml`、缺少 ODF manifest entry 与过长 runtime socket path 的三次失败继续保留。该 Feature 不代表
Author/Subject、More Fields、metadata editing 或完整 field management 已完成。

### Adjacent field and Print Preview contract preflights — 2026-10-20

固定 25.8.3.2 source 分别确认 Variable Time、Author、Subject 和 Print Preview 的官方身份；这只证明
command intent，不证明当前 public LOK 可安全执行。manifest-bound runtime 对
`.uno:InsertTimeFieldVar`、`.uno:InsertAuthorField`、`.uno:InsertTopicField` 都没有发布可用 state；后两条
官方无参数直发也不修改正文/history/dirty。Author/Subject 探针在 deadline 后销毁 Core document 时出现
SIGSEGV，该 teardown 负证据保留，不能把无 mutation 误写为安全实现。`.uno:PrintPreview` 虽由官方定义为
异步 bool toggle，但当前 runtime 同样不发布初始 state 或 command values，因此未强制 dispatch。

四项均保持可见 disabled fixture / **PARKED**，没有新增 Registry/API/UI。ignored verification SHA256
依次为 Variable Time `3eee02e8795775939181b3b5b46bbc50f39dc51dbeee3451254104d3c302d5ff`、
Author `cf7bf3632bca448994a50de705c866eb74c5289df8ce17416b0bfa2cef7e0cfb`、Subject
`7ac8bf92d5ed4f2eb145c4ec77ddda73ab2dffb26167444abb1d7689204833ff`、Print Preview
`0d14ff5baefd377f93e0a9797291a69cf004c87d0be912382d351ad6bf57bc56`。恢复条件是 public LOK 提供
可刷新 state、可确认 mutation/toggle、history/readonly/save 或 view lifecycle 及安全 teardown；不得从相邻
handler、SfxBoolItem 或命令名称推断可用性。

2026-11-24 的 Print Preview 有界升级调查复用固定版负证据。参考 Writer 预览保持独立
`SwPagePreview` 状态，退出通过同窗口的编辑 shell 切换。检视的 upstream 和同系 co-25.04
LOK 接口未建立该流程。Online 的 `downloadAs`/print 生成临时输出并返回下载回执。
它属于分类 D 的 Online 方案，桌面预览仍为 E / PARKED。浏览器调用方定位未闭合，记录保留。
未在本轮分发命令，继续等待可靠 enter/exit、现有编辑身份和安全 teardown。
本地证据 `.local/print-preview-bounded-escalation/verification.json`。


### Automatic Variable Date native contract preflight — 2026-10-15

固定 25.8.3.2 的 `insertfield.xml` 与 `WriterCommands.xcu` 将 `.uno:InsertDateFieldVar` 定义为 Field popup
第五项 `Date (variable)`；SDI 明确命令无参数，`textfld.cxx` 与 fixed Date 共用 handler，但选择 Date subtype
1。该源码证据只证明官方命令身份与意图，不证明当前 LOK 能执行。

真实 writable 正文光标中，pinned LOK 发布 Modified/Undo/Redo state，却没有发布该命令 state，command
values 也为空。第一个探针在等待 state 时按 deadline 退出且没有修改或崩溃；第二个探针不等待 state、发送
官方无参数命令，receipt 为 `success=false/wasModified=false`。正文、dirty、Undo/Redo 均不变；保存后的
`content.xml` 与 baseline SHA256 完全一致，没有 `text:date`；readonly 也保持无修改。

因此 variable Date 继续是可见 disabled fixture 并进入 **PARKED**，没有从 fixed Date 的可用 contract 推断
动态字段可用性。ignored evidence 位于
`.local/variable-date-field-preflight-2026-10-15/verification.json`（SHA256
`31fa33206107e1877898c5ff93f47eb167c1d26e999940c543cba4742100fcc0`）。恢复条件是 pinned/upstream LOK
提供可观察 state 和成功 dispatch，并具备 history/readonly contract。下一 READY 是
`.uno:InsertTimeField` 的独立 fixed Time native contract preflight。

### Automatic Fixed Time native contract preflight — 2026-10-15

固定 25.8.3.2 的 `insertfield.xml` 与 `WriterCommands.xcu` 将 `.uno:InsertTimeField` 定义为 Field popup
第六项 `Time (fixed)`；SDI 明确命令无参数，Writer date/time handler 选择固定 Time subtype 0。该源码证据
只证明官方命令身份与语义，不证明当前 LOK 可以执行，也不授权应用猜测显示格式、locale 或 JSON 参数。

真实 writable 正文光标中，pinned LOK 发布 Modified/Undo/Redo state，却没有发布该命令 state，command
values 为空。state-wait probe 按 deadline 退出且没有修改或崩溃；直接发送官方无参数命令的 receipt 为
`success=false/wasModified=false`。正文、dirty、Undo/Redo 均不变；保存后的 `content.xml` 与 baseline
SHA256 完全相同，没有 `text:time` 或 `text:fixed`；native readonly 文档也保持无修改。

因此 fixed Time 保持可见 disabled fixture 并进入 **PARKED**。ignored evidence 位于
`.local/fixed-time-field-preflight-2026-10-15/verification.json`（SHA256
`9f4cfdad399c96235a0d54e8973cfecec3e56e4d898f0ba60b11e4e0f42dff46`）。恢复条件是 pinned/upstream LOK
提供可观察 state 和成功 dispatch，并具备 history/readonly contract。Page Number、Page Count 与 Fixed Date
三个真实字段已构成 Page Structure 的 bounded entry v1；继续按 popup 顺序探测相邻字段的边际收益低于新的
0→70 用户能力，下一 Product Batch 转向 bounded literal Replace。

### Native page and word status — bounded v1（2026-10-15）

Writer 25.8.3.2 的 `sw/uiconfig/swriter/statusbar/statusbar.xml` 先后声明
`.uno:StatePageNumber` 与 `.uno:StateWordCount`。产品 source `dd3c476` 现在直接消费当前文档 epoch
内的原生 localized `STATE_CHANGED` payload，在 Classic 状态栏按官方顺序显示页面状态和字数；选区变化时
保留 Core 给出的 `Selected: …` 语义，不从 tile、页缓存或 UI 文本自行计算。状态只接受非空、最多 512 个
UTF-16 code unit 且不含 C0/C1 控制字符的 payload，关闭/切换文档即清空；该只读状态不会制造 dirty 或
Undo/Redo history。

真实受控 Writer 文档验证了初始页码/字数、Ctrl+A 后 selected count、文档关闭 reset、实际 QML 文本与
Accessible name。exact-source 私有 DBus/virtual KWin/Fcitx CTest **18/18**；完整 DPR1 与 DPR2 Design Lab
各 **106/106**、各 558 captures、零 QML warning。代表截图与完整法证位于 ignored
`.local/status-bar-feature-2026-10-15/verification.json`（SHA256
`398838895ce2eb6110fad57360b28f2b4337cb3ae2e0d8bdd3876e52491e565f`）。手机窄屏继续隐藏详情；选择模式、
语言、插入模式、页面样式、数字签名及其它官方 statusbar items 仍为 **PARTIAL / NOT IMPLEMENTED**，本切片
不宣称完整状态栏或完整 Classic。

### Word Count dialog — bounded native snapshot v1（2026-10-19）

固定 LibreOffice 25.8.3.2 的 `sw/source/ui/dialog/wordcountdialog.cxx`、
`sw/source/uibase/dialog/wordcountwrapper.cxx` 与 `sw/source/uibase/uiview/view1.cxx` 确认
`.uno:WordCountDialog` 是 Tools 菜单的 modeless `WordCountDialog`。匹配 runtime 真实回调又固定了
Selection/Document、words、characters with/without spaces、CJK、standardized pages、comments 的原生
control identity，以及 `close=7` 与真实 close event。产品 source
`ffb2150fc7bf6c2c531b1d30d0a8a39873575cc0` 只通过 typed request/epoch/context/ticket 路径打开该
原生 dialog，读取 LibreOffice 拥有的 localized labels 和 display-formatted count strings，然后关闭原生
dialog 并在 Qt 中显示有界 snapshot。应用不解析 localized `.uno:StateWordCount` 句子，也不重新维护
LibreOffice 统计翻译。

普通文档、Ctrl+A 选区和 native readonly 都返回真实统计；Undo/Redo、dirty 和文件字节保持
不变。应用层防护 stale/late result、deadline、helper disconnect/restart 和异常 native history mutation；
raw `.uno:WordCountDialog` 不能绕过 typed API。测试同步 source
`efd8a3addb6caf8c7526cd32eb0656d766d3bb24` 的 registered CTest **25/26**，Writer Formatting
**123/123**、Logic Hardening **71/71**；唯一失败仍为已登记的 Save As picker。完整 DPR1 Design Lab
**149/150**、693 captures，排除且只排除该 picker 的 DPR2 **149/149**、692 captures，两份 report
零 QML warning；Word Count 两档针对性各 **3/3**、各 4 图。测试同步前的 Sort 竞态负证据继续保留；
未改产品，加入真实 readiness barrier 后 Sort 与 Word Count 均通过。ignored evidence 索引为
`.local/word-count-feature-2026-10-19/exact-efd8a3a/verification.json`（SHA256
`ed2b713130e47bba6a5299fb61715abb6f0068573d09ba2f274220ed295827ce`）。

这是请求时 snapshot，不宣称复制了官方 modeless dialog 打开期间的 live refresh、每个 locale 或
VCL pixel parity。这些保持 **DEFERRED / PARTIAL**，不阻塞普通文档统计 bounded v1。

### Classic desktop live Word Count（2026-11-21）

`90974bc` 沿用 Tools、状态栏及固定版 Word Count 窗口的数据回调。桌面统计窗可拖动，正文可继续输入、选区和保存；
空白文档可直接读到零。每次发布只接受同一个窗口的完整原生计数组，source epoch、ticket、关闭回执和断开后重开均有回归。
窄屏、可选标准页和缺少实时回执的 helper 继续使用快照。固定版依据见
[SwWordCountFloatDlg](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/ui/dialog/wordcountdialog.cxx)。

同样私有生产操作的词数组为 0/2 → 0/3 → 3/3 → 0/2 → 1/2 → 0/2。固定版与 Qt 都在重做后保留旧总数，
正文仍为 `Alpha beta gamma`，精确 ODT 和重做后保存保护实际通过。继续追踪原生总数刷新，不承诺完整 Word Count parity。
DPR1 和 DPR2 验证真实焦点、拖动、读写、只读、关闭重开与窄屏回退。记录和代表截图见 `.local/word-count-live-product-lR192QOy/exact-90974bc/verification.json`。

### Automatic Spell Checking — bounded English v1（2026-10-21）

产品 source `b7cc42690c4969c0b888a205fcb59c9e336e493e` 保留官方 Tools 菜单与 Standard toolbar
中的 `.uno:SpellOnline` identity，但只允许 `writer.spellOnline` 的 typed boolean API 分发精确
`Enable:boolean`。helper 在第一次 `lok_init_2` 之前，将 SHA256 固定为
`39ed13f5bd7ea1701836a8f3385ef13b3f628ba6c977b2a7fc2b00ecd48992d8` 的 LibreOffice
English dictionaries 2025.04.01 OXT 安装到 app-owned 隔离 profile，并核对 extension id、
version 和 registered state。安装器使用独立 HOME/XDG 目录与自有进程清理，不读写
用户 LibreOffice profile；无可验证词典时原入口保持 visible but disabled，不暴露
state-only 假功能。

Session/helper 双层绑定 document epoch、ticket、native state、dictionary availability 与
Undo/Redo history；迟到回复、timeout、helper 断开/重启均 fail closed。真实 off/on tile 差异、
visible-cursor `mispelledWord`、Shift+F7、Tools menu mouse/keyboard/focus/Accessible、readonly、
dirty/history 不变、save/reopen 及独立 ODF `content.xml` oracle 已验证。发行打包会将
同一固定 OXT 纳入 runtime manifest，并在打包入口清除外部 dictionary override。

当前只声明受控 `en-US` 自动拼写线。完整 `Spelling and Grammar` 建议/替换对话框、
多语种词典和个人词典管理仍为 **PARTIAL / DEFERRED**。ignored evidence：
`.local/spell-online-feature-2026-10-21/verification.json`（SHA256
`6fd02bb008ad3d941ac982eaf9c230a3e427b9e881ebf631d83a821a49432c87`）。

### Spelling and Grammar selectable-correction workflow — bounded English v1（2026-10-21）

source `8432793` 在已验证的 helper-owned English dictionary 上连接官方 Tools/Standard
`.uno:SpellingAndGrammarDialog`、F7 与 typed Session API。worker 先打开真实 native `SpellingDialog`，读取
language、suggestions、`errorsentence` PNG 和 native labels，形成 SHA256 snapshot identity 后确定关闭；应用时
重新打开并核对同一 snapshot、精确 suggestion index 与文字，使用 native `change` action 更正，再以 Undo `+1` / Redo
`0`、dirty、save/reopen 和独立 ODF oracle 证明结果。epoch、context generation、ticket、single-flight、
readonly、selection invalidation、late result、helper disconnect/restart 均 fail closed；raw UNO 继续拒绝。

source `7454702` 在该契约上把静态首项展示替换为真实 native suggestions 列表；首项、中间项、末项及错误
index+文字组合拒绝均由受控 ODT、保存重开和独立 oracle 验证。Classic mouse、menu keyboard、F7、列表键盘、
focus、Accessible、en/zh_CN 热切换与 writable/readonly DPR1/DPR2 真实 UI 已验证。当前只支持受控 `en-US`
的**一次 snapshot、任意当前 native suggestion、一次更正**；错误句子按 LOK 实际提供的 PNG 显示，不伪造可编辑文本。
Ignore/Change All、同一会话连续处理多个错误、多 locale / personal dictionary 和完整 VCL
dialog parity 仍为 **PARTIAL / DEFERRED**。历史负证据继续保留：初始 callback race、盲目二次 dispatch 的
`SwSpellDialogChildWindow::LoseFocus()` crash、readonly native timeout、context generation 自失效及首轮 UI
failure 均未被后续 PASS 覆盖。ignored evidence 位于 `.local/spelling-dialog-feature/`；Feature 强门禁结论以
STATE 的 exact-source 记录为准。

### Thesaurus current-word replacement — bounded English v1（2026-10-22）

source `0468ed917c1c5069b0ac66af15609e5d71e0d0d3` 保留官方 Tools 菜单
`.uno:ThesaurusDialog` 与 Ctrl+F7 identity，并只通过 typed `requestThesaurus` /
`applyThesaurusReplacement` API 操作。worker 打开 pinned 25.8.3.2 的真实 native Thesaurus dialog，
读取 current word、native labels、relation 标题与候选行，形成 SHA256 snapshot identity 后确定关闭；
应用时重新打开并核对同一 snapshot、精确 candidate index 和文字，只允许 native replace action。
通用 UNO 路径在 session/helper 两层拒绝，receipt 也不能替代 native history 与 ODF 结果。

词典使用 LibreOffice dictionaries exact commit `60e2852`，固定 OXT SHA256
`62590e3683064ac8605c9b89a1fabd2f6ff8654feafea16f1e25bbf595da3769`，包含 pinned MyThes
所需的生成 index，只安装到 helper-owned profile。真实 current-word replacement、候选边界与错误
index+文字拒绝、Undo/Redo、dirty、save/reopen、readonly、context/epoch/ticket、late result、helper
restart 及独立 ODF oracle 均已验证；Classic mouse、menu keyboard、Ctrl+F7、列表键盘、focus、
Accessible 与运行时 en/zh_CN 切换通过。DPR1/DPR2 完整 Design Lab 各 183/184，唯一失败均为长期
`PARKED/HUMAN` 的 Save As picker。

当前 v1 明确拒绝真实 text selection；它不从 visible text、font catalogue 或 dialog label 推断
selection identity。selected-text / mixed / cross-paragraph replacement、连续会话、多 locale、个人词典和
完整 VCL pixel parity 保持 **PARTIAL / DEFERRED**。初次缺失 MyThes index、强门禁陈旧 shortcut 数量及
聚合 watchdog 失败均保留为 negative evidence。ignored evidence：
`.local/thesaurus-feature-20261022/verification.json`。

### New Writer workflow — bounded v1（2026-10-15）

产品 source `649482f1096eeb40da51b33ea2033a55157cc89c` 将官方 Standard / File > New 的
`.uno:AddDirect` identity 接到独立 typed `DocumentSession::createWriter()`；helper 只在该 typed bool
路径加载精确字面量 `private:factory/swriter`，通用 UNO/JSON 不获得任意 URL 或 factory 权限。当前文档
dirty 时 New 复用 Save / Discard / Cancel 保护；未保存新文档的首次 Save 打开既有 Save As picker，取消后
仍保留当前文本。latest request、document epoch、helper disconnect/restart 与 stale save epoch 均有边界。

真实空白 Writer 画布、标题 `Untitled 1`、Ctrl+N、toolbar mouse、File menu keyboard、正文焦点、Accessible
name、编辑、Undo/Redo、dirty、ODT 保存重开及 helper SIGKILL 后恢复均通过。exact-source 私有
KWin/DBus/Fcitx CTest **18/18**（944.59s）；软件 DPR1 **114/114**、578 captures；DPR2 排除已由 DPR1
覆盖且长期 PARKED 的 Save As picker 后 **113/113**、567 captures；两个 report 均零 QML warning。
ignored `.local/new-document-feature-2026-10-15/verification.json`（SHA256
`241944bb2a5bfd21599cc773b470bcf4348f8f4e2670fde026351723f6f10103`）索引完整结果、代表截图及首次
fixture 路径/focus 断言负证据。

撤销唯一编辑后 Core 报告 clean，但应用保守保留 dirty-state unknown，避免未确认编辑漏报；这是精度
DEFERRED，不影响普通 New v1。Print 的两个受控 90 秒 native 调用无回执、文件或队列任务，保持
PARKED。完整 document lifecycle / Classic / Writer 继续 **PARTIAL**。

### Classic File > Close workflow — bounded v1（2026-10-15）

产品 source `5f7d1e64ce8a9fd7f9670dd95cdae5b7a8dafac8` 保留官方 File 菜单第 5 项
`.uno:CloseDoc` 的身份/顺序，不向通用 UNO 猜参数；呈现层只在真实 `documentSession.ready` 时启用，
随后调用已有 typed `DocumentSession::close()`。dirty/save/export 继续复用 Save / Discard / Cancel
保护，关闭重置 document epoch 并走 helper close；无文档和关闭完成后该行恢复 disabled。

实际 Classic keyboard 与 mouse 路径、Accessible name/enabled、dirty Cancel 保留 epoch/Undo/源字节、
Save acknowledgement 后关闭、保存重开、关闭不污染新文档 Undo/Redo、只读关闭且文件字节不变均通过。
exact-source 私有 KWin/DBus/Fcitx CTest **18/18**（939.57s）；完整软件 DPR1 **115/115**、581 captures，
DPR2 排除 DPR1 已覆盖的 Save As Human 边界后 **114/114**、570 captures；Close 专项 DPR2 **3/3**，
两档 report 均为 exact source 且零 QML warning。截图检查未见裁剪或 popup 越界。ignored evidence：
`.local/close-document-feature-2026-10-15/verification.json`（SHA256
`2e0f0de23f1ce360f8dafd2c26e2a2b2078c2d44b443f9860f0bca31037b4471`）。首次 18/18 因未重新
configure 而嵌入旧 report identity，保留但不计 exact-source PASS。

**键盘关闭（2026-11-19）**。私有 Wayland 生产走查曾复现直接按 Ctrl+W 导致 helper 崩溃且标题仍显示旧文件。
产品 source `85737e503341473801f86ecfa4b49a18db04b03a` 将 Qt `StandardKey.Close` 接到同一个 `DocumentSession::close()`，
文档视图不再将该按键转发给 helper。真实关闭后 Ctrl+O 可用，关闭干净或只读文档保持文件字节。
dirty Cancel 保留 epoch 与 Undo，Save 在确认后才关闭，重开可读到刚保存的文字。
exact-source evidence：`.local/styles-splitter-content/close-keyboard-strong-85737e5/verification.json`。
本轮注册回归合计 36/37；唯一失败为已有 Save As picker 问题。
后续 DPR1/2 运行使用测试提交 `aa57335`，明确等待实际 Recent Documents 子菜单与可见条目，
保留了初次补跑的失败且应用源码一致。
原版关闭后可见 Open File、Writer Document 和 Recent Documents，Qt 空白工作区下一步补上已有操作的可见入口。

### Classic Writer start workspace（2026-11-19）

产品 source `6a1596d383c1b12119ddaa3c2b82847390eddf89`。官方 [25.8.3.2 Start Center UI](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/uiconfig/ui/startcenter.ui)
和同机 KF6 生产截图都在最后一份文档关闭后提供 Open File、Writer Document 和 Recent Documents。
Qt 工作区复用现有文件选择器、typed New 和真实最近文档。它显示失效条目但拒绝启动，
折起编辑工具栏、侧栏、标尺和状态栏，重开时按原窗口设置恢复。英文与简体中文使用 Qt 目录，
简中标签采自[同版本上游 locale](https://github.com/LibreOffice/translations/blob/libreoffice-25.8.3.2/source/zh-CN/sfx2/messages.po#L4704-L4737)。

私有生产走查从 Ctrl+W 到键盘打开／取消选择器、鼠标重开原文件和选择另一受控文件，文件字节一致。
两档 DPR 验证了键盘新建、无效最近项、焦点与 Accessible 名称。相关注册 **9/9**，
Design Lab DPR1/2 各 **5/5**，Shared Core **11/11**。保留中间版冗余编辑控件、平台标签混合语言
和已知 Save As 选择器失败。`6a1596d` 还验证了关闭完成时已打开的 File 菜单不失焦。
完整注册回归及 native Fcitx 本源 NOT RUN。
证据：`.local/styles-splitter-content/last-close-ready-work/verification.json`。

当前覆盖应用级起始页中的 Writer 入口及其文档流。固定版通过独立 StartModule 控制器和菜单提供应用级
起始页，打开文档后进入 Writer。关闭最后一个 Writer 文档时，框架可在同一外层窗口容器装回 StartModule。
在实拍中起始页根菜单为 File、Tools、Help。Qt `2b8c71c` 按独立 StartModule 定义接入这三个根和应用标题，
新建 Writer 后恢复编辑菜单。私有生产走查已完成取消选择器、重开只读文件、从 File > New 新建和返回起始中心，
两个受控 ODT 字节一致。DPR2 专项与 Shared Core 通过；DPR1 的专项界面断言通过但 Qt 收尾失败，整项仍 PARTIAL。
完整应用启动器、其他模块入口、缩略图、跨工具包主题及 Human 视觉仍 PARTIAL。
[创建 StartModule](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/desktop/source/app/app.cxx#L2619-L2665)、
[关闭后装回模块](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/framework/source/dispatch/closedispatcher.cxx#L510-L537)、
[独立菜单](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/framework/uiconfig/startmodule/menubar/menubar.xml)。

`dc7373e` 接入起始中心右上角的两个历史操作。上游 [startcenter.ui](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/uiconfig/ui/startcenter.ui#L10-L26)
和私有 KF6 实拍明确区分清空最近历史与清理打不开的记录。Qt 重新检查每个本地文件，通过单次原子写入更新历史，
选择性清理保留可读项及顺序。私有生产确认鼠标清理、键盘进入操作菜单、焦点恢复、重启后仍为空和两份 ODT 字节不变。

`4889390` 匹配同版起始中心 `Alt+F` 打开 File、`Escape` 回最近项的实测行为。英文 `~File` 和简中 `文件(~F)`
来自官方目录。最近历史操作菜单保持独占输入，[Qt 6.11.2 的 Alt 自动关闭](https://github.com/qt/qtdeclarative/blob/v6.11.2/src/quicktemplates/qquickmenu.cpp#L2278-L2284)
只在这个起始页 Popup 中处理。两个 DPR、真实生产和 Writer 邻近菜单分别通过；旧 DPR1 组合 teardown 失败留档。

`8d1c01b` 将 Writer 最近项改为卡片网格，浅色与深色图片来自固定版 Colibre `res/writer128.png`。
卡片显示文件类型，仍以完整文件名提供 Accessible 名称。方向键按网格移动，失踪项保持禁用。
私有生产实测鼠标打开只读文档、移除单项、退出后重启仍保留移除结果，两个受控文件的字节一致。
正文缩略图仍需清洁、加密和隐私条件的验证。
`12ecfcb` 与 `9853b88` 让普通文件名按两行显示，长名称仍可通过提示和 Accessible 名称读取，卡片图标高度一致。
DPR1 与 DPR2 专项、Shared Core 和私有生产走查通过。保留了首版固定字号区域引发重复截断的失败证据。

`80fb831` 沿固定版 Start Center XML 接入 `Open File` 与 `Writer Document` 的 32 px Colibre 图标。
两档 DPR 验证浅色英文与深色中文 Touch，包括 Accessible 名称、焦点和裁剪。800 px 私有生产验证选择器打开和取消、只读重开与鼠标新建，两个受控文件字节不变。已查看固定版用 Colibre 显示两个图标的原版实拍。Qt 样式和其余应用级模块入口仍有差距。
进一步实拍发现固定版在 731 逻辑像素宽度仍保留起始中心，Qt 在 731×510 关闭最后一份文档后只显示空编辑壳。当前 `width >= 800` 使打开、新建和最近文档三个起始页入口消失。DPR1 组合工作流的引擎收尾失败依旧存在。

`6432031` 将起始中心的可见性与 Writer 视口断点解耦。Qt 私有生产 731×510 和 390×600 关闭最后一份文档后均保留打开、新建和最近文档，390 px 使用已有堆叠布局。两档 DPR 检查范围包含 800、731 和 390 px，两套受控文件在打开、重开和新建后字节一致。原版实拍的窄窗口对照只覆盖约 731 逻辑 px。DPR1 组合销毁失败与历史操作组合的 Qt context 警告保留。

`b6156f3` 调整侧栏样式行的菜单生命周期。右键和 Shift+F10 只有在用户需要菜单时创建它。`03cb64f` 让字号、字体和段落样式选择器的翻译刷新与实例同生共灭。原先的销毁与无效上下文警告在两档 DPR 的起始中心组合各 9/9、字体与样式各 6/6 中均未出现；私有生产的 File > New > Text Document 往返通过。失败运行与调试日志保留作为边界证据。固定版空起始页的拖入文档入口另行验证。

`aee288f` 在最近文档区接收单个可读取的本地 ODT 或 DOCX，空记录时显示操作提示。固定版 [BackingWindow](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/dialog/backingwindow.cxx#L543-L555) 在该区域设置文件拖放监听器，实际空起始页也提示拖入。Qt 使用 Copy 动作并复用常规打开路径。隔离 QML 用例在 DPR1 和 DPR2 各 10/10，覆盖不合格 URL、文件消失、选择器打开、窄屏邻近路径和正文焦点。对应源码的私有 Wayland 生产候选从真实拖放源打开两种文件，正常 CMake 产物又完成键入、保存、关闭并从最近文档重开可写 ODT。独立 XML 核对保存结果，原只读文件保持字节一致。Shared Core 5/5，完整 Design Lab 保留既有 Save As 预选失败和 Qt 委托警告，全屏另在私有 Wayland 通过。

原先受控截断 ODT 打开超时后停在空编辑壳，显示 helper 退出。固定版 [BrokenPackageRequest 处理](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/uui/source/iahndl.cxx#L981-L1057) 与私有实拍确认，用户从起始中心拒绝修复后仍可就地打开其他文件。`a17ae44` 让从起始中心发起、尚未成功打开且无未保存编辑的失败回到起始中心，按纯文本显示文件名并聚焦 Open File。私有生产用回车打开选择器，换开另一份 Writer 文档并得到正文焦点。两个原文件字节一致。DPR1/2 各 11/11、Shared Core 5/5。现有打开超时仍生效，完整 Start Center 仍 PARTIAL。

当前 LOK [损坏包请求](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/desktop/source/lib/lokinteractionhandler.cxx#L330-L343) 仍交给原生交互处理。[Batch 选项](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/desktop/source/lib/init.cxx#L2720-L2724) 设置进程的对话取消模式。私有 unipoll 中，同一 helper 启用 Batch 后的下一次无参数打开也快速拒绝截断文件。继续使用现有打开和保护语义，原生修复与更快失败需要独立的安全契约。

`b903248` 接通应用级 Options 的界面语言。固定版 [语言页面资源](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/cui/uiconfig/ui/optlanguagespage.ui#L57-L87) 和已验证的 25.8.3.2 GTK3 运行显示 User interface 单独存在于 Languages and Locales > General。早期 KF6 归档的 Tools 菜单显示相同 Options 入口及 Alt+F12，该归档进入完整选项时的异常亦保留。Qt 从起始中心和 Writer 的同名菜单打开已实现的页面，桌面并排呈现标签与选择器，紧凑窗口上下排列。两档 DPR 各 7/7，Shared Core 5/5。生产验证取消保留英语、应用后即时中文、重启仍为中文，并保持受控文件字节。当前范围是两个已安装 Qt 界面语言。完整 Options 树与格式/文档语言配置不计为完成。

#### 800 px 关闭后回起始页（2026-11-21）

固定 Writer 25.8.3.2 的私有 800 px 窗口关闭最后一份受控文档后显示 Open File 和真实最近记录。
旧 Qt 同宽仅显示空白提示和灰色编辑栏。`6b7714e` 让 800 px 正式 Classic 使用既有起始页，不重建打开、
最近文档或新建逻辑。私有生产以 Ctrl+W、回车、Escape 与鼠标完成取消选择器、重开只读文件、新建空白 Writer，
两次回到正确的焦点；原文件字节不变。

应用 `6b7714e`，测试 `2501dea`，应用与 helper 哈希在测试修订前后相同。窄窗专项 DPR1/DPR2
各 **3/3**、Shared Core **5/5**、生产 **1/1**；五条相邻文件用例在 DPR1 各 **3/3**。组合运行的
teardown 诊断保留 **FAIL / REVIEW_PENDING**，对照远端基线 `083aed8` 同样复现，未改动警告门禁。
完整 CTest、native Fcitx **NOT RUN**，更窄窗口和原版完整起始页样式仍 **PARTIAL**。
精确证据 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-start-center-6b7714e/verification.json`。

#### 从已知路径打开（2026-11-20）

生产 source `fa7e26e` 的 Qt fallback 选择器支持 Ctrl+L。私有 Wayland 走查从 Ctrl+W 后的
Open File 进入选择器，用键盘输入带空格的受控 ODT 绝对路径，Enter 后焦点返回正文，两份源文件字节均未变。
输入不存在的路径时，选择器保留，但路径编辑栏静默收起。Qt 6.11.2 的 [breadcrumb 实现](https://github.com/qt/qtdeclarative/blob/v6.11.2/src/quickdialogs/quickdialogsquickimpl/qquickfolderbreadcrumbbar.cpp#L246-L288)
在内部校验该路径，公开 FileDialog 尚无可用的无效路径反馈接口。反馈改进保持 **PARKED**，待有受支持的
接口或 Human 同意应用自有的路径输入面后恢复。显式只读打开仍需可信的 load-time native contract。
截图、真实键盘步骤与早期焦点观察失败保留在 `.local/classic-open-path-preflight/`。

### Classic File > Exit workflow — bounded v1（2026-10-22）

产品 source `aaf9a858670abbeeff369230f0b2e84b8022f2a8` 将官方 File 菜单 order 34 的 `.uno:Quit`
接到应用拥有的 `root.close()` 生命周期；该 UNO 只保留官方 identity，不进入 generic command dispatch。
已有 `onClosing` guard 继续统一处理 clean、dirty 与 readonly：dirty Exit 显示 Save / Discard / Cancel，
只有保存确认或明确 Discard 才允许窗口关闭；Cancel 保持 document epoch、dirty、Undo/Redo 与源文件字节。
无文档时 Exit 仍 enabled，这与 document-owned Close 的 disabled 状态分离。

实际 QML 已覆盖 menu mouse、Return、focus 与 Accessible name/enabled；无文档 keyboard Exit、dirty
mouse Cancel、dirty keyboard Save 后关闭、readonly 直接关闭及字节不变均通过。DesignSafety **9/9**，
Shared Core Smoke **11/11**；完整注册 CTest **33/34**，DPR2 Design Lab **183/184**，两者唯一失败均为
长期 `PARKED/HUMAN` 的 Qt Quick Save As post-Ready `selectedFile`，Exit 本身及相邻 File menu 路径通过。
DPR2 stdout 保留既有 `DelegateModel::cancel` 与 engine-destruction incubation warning，不声明
warning-free。关键 ignored evidence 位于 `.local/exit-feature-20261022/`。

### Special Character typed insertion — bounded v1（2026-10-16）

产品 source `7ae835e50d367b4eb85fc6a6867ab025c0484318` 按固定 25.8.3.2 资源保留两种官方身份：
Insert 菜单使用 `.uno:InsertSymbol`，Standard toolbar 使用 controller `.uno:CharmapControl`；两者在 Qt
只连接同一个 `writer.insertSpecialCharacter`，实际 mutation 只发送官方 `Symbols:string` 与可选
`FontName:string`，generic raw UNO 不可绕过 typed epoch/context 边界。

有界 dialog 支持直接输入 Unicode、12 个常用字符与当前文档已枚举字体。session/helper 双层检查 current
document epoch、text context generation、原生 paragraph/caret/selection、readonly、输入上限与单一 pending；
成功要求段落精确成为预期文本且 Undo history 恰好增加一条。真实 runtime 对有效 `.uno:InsertSymbol`
返回 `success=false/wasModified=false`，因此回执明确不作为成功证明；不变结果撤销预标记 dirty，歧义变化
保守保留未保存状态。

真实 Writer 已覆盖选区替换、折叠光标、可选 Liberation Mono 仅作用于插入 run、周边粗体/链接保持、
Undo/Redo、dirty、保存重开、readonly、stale generation、重复请求及 helper SIGKILL/restart；ODF oracle
验证文本、font-family、粗体和 hyperlink identity。exact-source Formatting **4/4**；原 toolbar mouse 与 Insert
menu Return 的 DPR1/DPR2 定向 QML 各 **4/4**、7 captures。排除唯一已登记的 Qt Quick Save As picker 后，
完整 DPR1/DPR2 各 **116/116**、577 captures，report 均无 QML binding warning；DPR2 cleanup 的既有
`DelegateModel::cancel` 越界 warning 继续保留为 P3 负证据。相同产品 tree 的完整 CTest **17/18**，唯一失败
是该 Save As picker；为补齐被后续定向测试覆盖的汇总而执行的 exact rerun 为 **18/18**（1343.32s），
Special Character 与完整 writer-formatting 均通过。后一次 PASS 不抹除 picker 负证据或 PARKED/HUMAN 边界。
ignored evidence：`.local/special-character-preflight-2026-10-15/exact-7ae835e/verification.json`（SHA256
`d514f977b3be42b138b41bfa1e0c450a5f4a5a2be41968e6b85757801b7e892f`）。完整 LibreOffice Character Map、
搜索/分类/recent/favorites、glyph fallback 与复杂/保护选区仍为 **DEFERRED / NOT IMPLEMENTED**。

### Default Table of Contents insertion — bounded v1（2026-10-16）

产品 source `dfb2b70aed2438a10681bd3cab8561a2e4052415` 将官方 Insert > Table of Contents and Index >
Table of Contents 的 `.uno:InsertMultiIndex` 身份接到 typed API。固定 25.8.3.2 的 `swriter.sdi`、
`textidx.cxx`、`view2.cxx`、JSDialog executor 及真实 callback 共同证明：该命令无 UNO 参数，先打开
`TocDialog`；bounded v1 只接受该 dialog 声明的 `ok=1` / `cancel=0` response contract，并发送精确
`responsebutton` OK 事件。generic raw UNO 被拒绝，应用不猜索引参数，也不把 command receipt 当成功依据。

session/helper 双层要求 current epoch、text-context generation、collapsed native text cursor、writable state、
`.uno:InsertMultiIndex=enabled` 与单一 pending。只有 dialog close 后 Undo history 精确 `+1` 才确认成功；
取消和未修改失败清除预标记，歧义/timeout/helper 断开继续保守保护 dirty。实际 Writer fixture 使用显式
ODF heading levels 1/2，独立 oracle 验证一个 protected TOC 及 Alpha/Beta/中文 Gamma 条目顺序；Undo 后
索引消失，Redo、保存重开恢复同一结构。只读、stale generation、重复请求、helper SIGKILL/restart、原
Classic mouse/keyboard、focus 与 Accessible 也已通过。

targeted Formatting（含 Special Character 回归）**6/6**，Shared Core Smoke **11/11**；DPR1/DPR2
定向 QML 各 **4/4**、7 captures、零 QML warning。exact-source 完整 Design Lab DPR1/DPR2 各
**118/118**、584 captures、零 QML warning，report source 均为 `dfb2b70`。完整 CTest **17/18**，唯一失败为
既有 PARKED 的 Qt Quick Save As picker；TOC 两行与完整 writer-formatting 均通过。ignored evidence：
`.local/toc-feature-2026-10-16/final/verification.json`（SHA256
`84a372cfb2ad86124f4bc28e44cf6cda7ee1e1662b31a6bc870f1f01014d304f`）。当前只插入默认 heading
levels 1–10 且 protected 的目录；高级类型/选项、编辑、删除及保护/复杂插入上下文继续
**DEFERRED / NOT IMPLEMENTED**，current TOC update 的独立有界实现见下文；不宣称完整索引管理
或完整 Writer。

### Current Table of Contents update — bounded v1（2026-10-17）

产品 source `ad4c28ab99cba87c02fd482bd6e871528f7f0ae7` 将官方 Tools > Update >
Update Index 的 `.uno:UpdateCurIndex` 接入 typed current-TOC API。固定 25.8.3.2
Writer source 证明该命令无参数，state 只在当前光标可更新所在 TOX 时 enabled，
handler 更新 current TOX；应用没有猜 index name/part/JSON，generic raw UNO 继续拒绝。

session/helper 双层要求 current epoch/context generation、可写 native view、fresh paragraph/
caret/collapsed-selection identity、observed enabled state 与单一 pending。Core 的 command receipt
不是 mutation authority；只有 callback 退出后 exact Undo `+1` 才确认更新。即使目录已是
最新，固定 runtime 仍产生一条可撤销记录。unchanged rejection 撤回本操作的预标记；
歧义变化、timeout、transport loss 与 late result 持续保护 dirty/recovery，不会二次完成。

真实 stale TOC 从 Gamma 更新为 Delta，并通过 Undo/Redo、dirty、save/reopen、readonly
bytes unchanged、raw/stale/duplicate rejection 和 helper SIGKILL/restart。原 Classic 入口覆盖
mouse、Return、focus restore、Accessible name/state 与 readonly disabled；English/`zh_CN` 运行时
错误切换也已验证。内容候选 CTest **22/23**，Writer Formatting **105/105**，唯一失败
为长期 PARKED/HUMAN Save As picker。排除该单函数的 DPR1/DPR2 各 **134/134**、
636 captures；两轮的已知 `DelegateModel` 销毁 warning 继续保留。exact-source 定向
Formatting / Design Lab 分别 **5/5** / **5/5**。ignored 索引为
`.local/toc-update-preflight-2026-10-17/exact-ad4c28a/verification.json`（SHA256
`83c79bdf41adc7f37d8609979902ba638cf611830e278c7bf277c3955f7a81df`）。

高级索引类型/选项、edit 和复杂/保护上下文仍 **DEFERRED / PARTIAL**；current removal 的独立有界实现
见下文；本切片不宣称完整 index management、Classic 或 Writer。

### Current Table of Contents removal — bounded v1（2026-10-17）

产品 source `aab1307ce8a10f29f251c3b37fb4758ae9b42b81` 将官方 current-TOC text context menu
中 Update/Edit 后的 `.uno:RemoveTableOf` 无参数命令接入 typed 删除 API。固定 25.8.3.2
`swriter.sdi` 与 Writer handler 证明它删除 current TOX；该命令自身不发布 state，因此应用复用同一
current-index context 的 `.uno:UpdateCurIndex` enabled state，并结合独立 paragraph/caret/collapsed
selection/readonly identity。官方来源记录、命令顺序和 Registry identity 没有因呈现层实现而改写。

session/helper 双层要求 current epoch/context generation、可写 native view、observed current-index state
和单一 pending。Core 对真实 mutation 仍返回 `success=false`，command receipt 不是 authority；只有 callback
退出后 exact Undo `+1` 才确认删除。unchanged rejection 撤回本操作预标记；歧义、timeout、transport loss
与 late result 持续保护 dirty。generic raw UNO、readonly、stale context 和 duplicate request 均被拒绝，
helper SIGKILL/restart 后 in-flight 状态可恢复。

真实受控 ODT 的 live current TOC 已删除，独立 oracle 验证 removed/redone 文件无 TOC，baseline/undone
文件仍有 TOC；Undo/Redo、dirty、save/reopen、readonly bytes unchanged 均通过。原 Classic context-menu
mouse/keyboard、focus restore、Accessible name/state 和 readonly disabled 也已通过。registered CTest
**22/23**，Writer Formatting **109/109**；唯一失败仍是长期 PARKED/HUMAN Save As picker。最终
test-sync `ea8b461` 排除该单函数的完整 DPR1/DPR2 Design Lab 各 **136/136**、各 639 PNG；Shared
Core Smoke 11 项全部通过。`DelegateModel::cancel` 销毁期 warning、较早的 palette-test 失败和两次
DPR2 fixture 操作错误继续保留为负证据。ignored
索引为 `.local/toc-removal-feature/exact-ea8b461/verification.json`（SHA256
`29289b4eb6a2f67a0e47b70f42c24e12707762eac36b9d41ff8b2eda0a6a00c8`）。current TOC
Edit/Rename、高级 index options/types 和复杂/保护上下文继续 **PARTIAL / DEFERRED**；本切片不宣称完整
index management、Classic 或 Writer。

### Current Table of Contents title edit — bounded v1（2026-10-17）

产品 source `aee417bb0c4c7ab1161e0fd77768fe2fc0c8c356` 将官方 current-TOC text context menu 中
Update 与 Delete 之间的 `.uno:EditCurIndex` 连到 typed title-edit API。固定 25.8.3.2 source 和真实
runtime 证明该命令打开精确 `TocDialog`；worker 只向已验证的 `title` edit control 发送
JSON-escaped change event，再发送 exact `ok=1` response。generic raw UNO 和任意 dialog/control 输入均不暴露。

session/helper 双层要求 current epoch/context generation、可写 native view、fresh paragraph/caret/collapsed
selection、observed current-index state 与单一 pending。标题输入使用 trim 后 1–256 UTF-16 units、单行、
无 C0/C1 control 且 surrogate well-formed 的严格边界。成功只在 dialog 关闭且 exact Undo `+1` 后确认；
cancel/no-op 撤回本次预标记，timeout、transport loss、helper crash 和 late result 继续保护 dirty/recovery。

真实受控 ODT 已验证 Unicode title、Undo/Redo、dirty、save/reopen、readonly bytes unchanged、raw/stale/
duplicate rejection 与 helper restart；独立 ODF oracle 检查 baseline/edited/undone/redone/reopened title。原 Classic
context-menu mouse/keyboard、focus restore、Accessible name/description、readonly disabled 以及已打开 dialog 的
English/简体中文 runtime retranslation 均通过。内容等同候选 Writer Formatting **112/112**；
registered CTest **22/23** 只保留已登记 Save As picker；Shared Core Smoke **11/11**。commit 后 exact-source
定向 Formatting **5/5**、Design Lab **9/9**，13 captures；排除该单项的 exact-source DPR1/DPR2
Design Lab 各 **138/138**、各 644 captures、零 report QML warning。ignored 索引：
`.local/toc-edit-feature/exact-aee417b/verification.json`（SHA256
`2af4bd4a8da9b8f052425723fbb280fcd5ee077ca249ca696f09fda0c5f50081`）。

public state 没有可靠当前 title，所以 Qt dialog 明确请求“new title”，不伪造预填值。高级 index
options/types、protected/complex contexts 和完整 VCL dialog 视觉 fidelity 继续 **PARTIAL / NOT RUN**。
固定 Reviewer 附件尝试在文件选择前失去 Chrome 控制连接，没有发送消息或图片；本批外部复核
标记 **REVIEW_PENDING**，不冒充视觉验收。

### Formula Object — bounded v1（2026-10-16）

产品 source `01ec7e15e9156384bf6ad7359767f70513207a36` 将官方 Insert > Object > Formula Object 的
`.uno:InsertObjectStarMath` 接到独立 typed API；固定 25.8.3.2 资源和真实 runtime 共同证明它无参数，且
`.uno:InsertFormula` 是另一条 table formula 命令。原菜单顺序与 disabled/readonly 语义保留，generic raw
UNO 不可绕过 epoch、context、native caret/selection 与 writable guard。

真实 Writer 插入 ODF Formula embedded object；Core 的 `success=false/wasModified=false` 回执是已保留的
假阴性，成功只由 exact Undo history `+1` 确认。Escape 退出 native Math editor 后，Undo/Redo、dirty、
保存重开、readonly、stale/duplicate、helper SIGKILL/restart 与 ODF media/object identity 均通过。实际
Classic mouse/keyboard/focus/Accessible targeted **4/4**，core workflow/crash recovery **4/4**。完整 CTest
**17/18**，唯一失败为未改动且已 PARKED 的 Qt Quick Save As picker；软件 DPR1/DPR2 各 **120/121**，
同样只复现该 picker，Formula 场景通过、各 590 captures 且零 QML warning。排除该已登记单项后的两档
绿色矩阵各 **120/120**、589 captures、零 QML warning；其余 Design Lab 函数和断言均保留。

本 Feature 同时修复 active Math editor 的共享 teardown：Close/Open 或 helper shutdown 先发送 Escape，
再等待两个 VCL unipoll 回合才销毁文档。修复前 `corrupted double-linked list` 与 shutdown stall 继续作为
负证据。完整 OLE 管理、复杂/保护 selection 与 Math 编辑器自身功能仍 **DEFERRED**；本节只声明
Formula Object bounded insertion v1，不把 native editor 冒充 Qt 实现。

固定 Reviewer 的 Product Batch 文字/源码复核支持三个 content-insertion slice 的限定 PASS，未发现新的
P0/P1；它将假阴性回执的 history 判据限定于该已验证 Formula contract，并把 Escape + 两次 unipoll 记录为
pinned-runtime 的 P2 可移植性边界，禁止无证据推广到其它 OLE editor。Reviewer 未运行本地测试、未审计
当时尚未推送的 Formula diff，且未收到本轮截图，因此视觉复核 **NOT RUN**。

### List continuity management — bounded v1（2026-10-16）

产品 source `2e3babbf77d4ea5524be8ff779161ce6f04a9356` 在原 Classic
`Format > Lists` 层级连接官方 `No List`、`Restart Numbering` 与 `Add to List` 条目；没有改变上游条目
顺序、label、source hash 或其它 disabled fixture。命令分别使用经固定源码和 runtime 验证的
`.uno:RemoveBullets`、`.uno:NumberingStart` + `NumberingStart:boolean=true`、
`.uno:ContinueNumbering` typed contract。generic raw dispatch 不能绕过 writable/current document/context、
native list state 与单一 pending guard。

真实 Writer 工作流覆盖鼠标 Restart、Return 激活 Add to List、Space 激活 No List、document focus restore、
Accessible name/checkable/disabled、readonly 禁用与零 dispatch。独立 ODF oracle 验证 restart、continue、
remove、Undo/Redo 与 save/reopen 的列表身份；stale epoch/context、selection invalidation、duplicate、late
result、helper disconnect/restart、dirty/history 边界均由 native tests 覆盖。`writer-formatting` 完整 suite
**94/94**；Shared Core Smoke **11/11**。exact-source 实际 QML 三项检查 **5/5**，report identity 为
`2e3babbf77d4ea5524be8ff779161ce6f04a9356`，代表截图位于 ignored
`.local/list-actions-2026-10-16/exact-source-ui-2/`。

共享高风险门禁的注册 CTest 为 **17/18**；唯一失败是未改动且已独立 PARKED 的 Qt Quick Save As picker
post-Ready 预选失效。所有列表、runtime、render、logic、input、accessibility 与 compiled smoke 项通过；
未删除测试、未 skip、未以重试覆盖失败。Core 不提供“previous list exists”的权威 callback，并且在单一
列表中调用 Continue 仍会增加 history，因此 v1 只承诺当前 native list context 中的有界入口，精确的
previous-list availability 记为 **DEFERRED P2**。nested/custom/protected list 管理与完整 Writer/Classic
继续 **PARTIAL**。

### Language status and selection — bounded common v1（2026-10-16）

产品 source `c6bd8964765a90ad1b39fbc23beab141d7bf73ef` 将官方 Classic 状态栏语言项和原
`Tools > Language > For Selection / For Paragraph / For All Text` 层级接到 typed
`.uno:LanguageStatus` API。固定 25.8.3.2 菜单 XML、handler 与真实 callback 共同固定了
`Current_` / `Paragraph_` / `Default_` 前缀和 `Language:string` 参数；generic raw UNO 继续被拒绝。
当前有界列表为 English (USA)、French (France)、Chinese (simplified)，未将空的 command-values
结果或字体 catalogue 冒充完整语言清单。

真实 Writer 已覆盖 uniform/mixed native state、三种 scope、Undo/Redo、dirty、save/reopen 的 ODF
language/country、readonly、stale/late 与 helper crash/restart。原状态栏 popup 与 Classic 菜单的 mouse、
Return、focus restore、checked/Accessible 和 readonly disabled 已验证。exact-source CTest **17/18**；
唯一失败为未改动且已 PARKED 的 Qt Quick Save As picker。排除该已登记单函数后，完整 DPR1/DPR2
Design Lab 各 **122/122**、各 597 captures、零 QML warning；Shared Core Smoke **11/11**。失败日志
和超时前的负证据均保留，没有重试覆盖。

此处只声明 common-language machine v1。完整 locale 选择器、None、词典/拼写/断词、复杂或保护选区与
Human Classic 视觉验收仍为 **DEFERRED / PARTIAL**，不能把三种语言扩大成完整 Writer 语言工具。

#### 状态栏语言弹出位置与键盘（2026-11-23）

固定版 [LangSelectionStatusbarController](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/framework/source/uielement/langselectionstatusbarcontroller.cxx#L201-L205)
从点击处向上展开。旧 Qt 在左上角显示菜单，无法用 Down 到下一选项，且无障碍树缺少可见标题。
`d2fe7fd` 使用 Qt Popup 的父项定位，让现有菜单跟随语言按钮，支持上下键和屏幕阅读器标题。
800 px 私有实拍和键盘验证通过，Escape 返回按钮且源文件字节不变。两档 DPR 各 10/10，
含 1440→800 px 打开时重算位置、现有真实语言动作和焦点。相关注册 6/6，Shared Core 五项。
首版 overlay 坐标在文档就绪后停在旧位置，其截图和 Qt 现有工具包提示保留在
`.local/classic-writer-table-ux/status-language/verification.json`。完整状态菜单仍 PARTIAL。

#### 仅选区不检查拼写（2026-11-23）

固定版 [语言状态控制器](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/framework/source/uielement/langselectionstatusbarcontroller.cxx)
的可见 “None (Do not check spelling)” 通过 `Current_LANGUAGE_NONE` 派发。源码 `a02d624`
以同一 typed 语言链路实现状态栏入口，Qt 与 helper 分别要求真实选区。以原生 `;-` 后缀
判定当前选择，支持鼠标、方向键、Return 和数字键盘 Enter。只读、无选区、整段及整篇不写入。
简中来自固定版 framework/messages.po，保留原始命令身份。

私有 800 px 生产窗实测键盘、Undo/Redo、Save、重开与 radio 可访问性。独立 ODF
核验 `zxx-none` 只作用于所选五个字符，邻词保留原语言。自动拼写实图显示所选单词
的红色波浪线消失，未选拼写标记保持，关闭并重开后同样成立。初始未传测试字典和真实
Enter 未触发的旧记录保留。两档 DPR 专项各 8/8，Shared Core 五项，
完整 Writer 格式回归 169/169，完整授权注册 36/37，仅已知 Save As 预选失败。
测试未执行完整 DPR2 或 native Fcitx。证据 `.local/classic-writer-table-ux/no-spelling-preflight/exact-keyboard/verification.json`。

### Table > Split Table... — bounded v1（2026-11-27）

产品 source `934607a8228abc044f47b73f2d6e175604824a9a`（加测试隔离修复 `607b942ebe237ee73bae681f088db0d576122ff6`）依据固定 LibreOffice 25.8.3.2 `swriter.sdi`、`tabsh.cxx`、`splittable.ui` 与 `tblenum.hxx` 将原 Classic `Table > Split Table...`（`/.uno:TableMenu` order 9）与上下文底部 `Table` 工具栏（`table` order 16，Colibre 浅/深 `splittable.svg`）连接到 `writer.tableSplitTable`（`.uno:SplitTable`，`Type:unsigned short` 1–4：`BorderCopy=1` `Copy heading`、`ContentCopy=2` `Custom heading (apply Style)`、`BoxAttrCopy=3` `Custom heading`、`BoxAttrAllCopy=4` `No heading`），并在 `LmSplitTableDialog.qml` 提供官方四单选模态（默认 `Copy heading`）。领域事务状态从共享宿主抽离至 `TableSplitSessionState`（`document/writer/formatting/`）与 `TableSplitWorkerState`（`engine/writer/formatting/`）；`DocumentSession::command()` 与 `LibreOfficeWorker::command()` 双层拒绝 raw `.uno:SplitTable`，阻断 row 0（`IsInHeadline`）与原生 `SwSplitTableDlg::m_eRememberedSplitOption` 跨文档泄漏。

针对 Writer 25.8.3.2 在多次拆分/撤销后先发 `LOK_CALLBACK_UNO_COMMAND_RESULT`（`success=false, wasModified=true`）再发 `LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED` 的回调时序，worker 严格以后置条件 `undoAfter == undoBefore + 1 && redoAfter == 0 && tableStackSizeAfter == 1 && tableGenerationAfter != 0` 确认变更，并在提交前临时退役旧表上下文待 `refreshTextContext()` 重建；首行 `row 0`、嵌套表、非折叠选区、图形选区、pending edit 与 `LoadReadonly` 均 fail closed。`607b942` 在 `ValidationTests::skinDensityAndAccessibility()` 增加 C++ 本地捕获与 `qScopeGuard` 恢复 `LmTheme` 默认值，消除 `LmTheme.skin=1` 对后续 `classicSplitTableMenuAndDockWorkflow()` `tableToolbarDock` 绑定的污染。

`.local/classic-table-split-preflight/exact/verification.json`（`sha256: d492fd734be62e0d796e13db999ff93dc80d322fefb91c3b88e4be34008f68b8`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）记录 clean `607b942` 的 `STRONG` 证据：`writer-domain-state` 聚焦 **3/3**、`table-tests splitTableWorkflow` **6/6**（`--gui-only`，4 种模式 ODF + 单步 Undo 合并与 Redo 恢复 + 保存重开）、`logic-hardening splitTableGuardsAndRecovery` **3/3**（`--offscreen`，0 `QSocketNotifier`）、`validation-gui classicSplitTableMenuAndDockWorkflow` **3/3**（`--gui-only`）、DPR1/DPR2 聚焦 `design-lab-tests` 各 **9/9**（各 42 PNG、`qmlWarnings=[]`、`0` out-of-window）、`Shared Core Smoke` **5/5**（`workingPatchSha256` 为空补丁）、`validation-fixtures` **1/1**、`check-source-privacy.py` PASS（305 文件）、`test-classic-reference.py` **9/9**、`test-classic-icons.py` **6/6**、`binaries.sha256` **9/9**；私有生产 `--gui-only`（`20261127-001121-979548ead6`，`audit.json` `VERIFIED`，6 张已目检 PNG + `tests/verify_split_table.py --mode 1` + `LoadReadonly` 禁用与原件字节不变）；授权注册 CTest `-j4`（`LC_CTYPE=en_US.UTF-8`）**38/38 PASS**（`2461.80s`，含 `architecture-runtime` **29 passed / 0 failed / 1 skipped** 与 `table-split-table` **6/6**）+ 串行 `-j1` `design-lab` **277/278**（`1062416ms`，`captures=1114`，`qmlWarnings=[]`，`0` out-of-window，6 条已知 Qt 控制台警告，唯一失败为历史 `classicSaveAsPickerWorkflow()`，唯一跳过为 `classicFullScreenShellWorkflow()`）。显式保留 `exact/negative-934607a/`（`verification.json` `sha256: 3cdaef009e4732560264df950682d90d6c5f1860b5c1970d2f387fca43c5e06e`，记录 `934607a` 触发的 `LmTheme.skin=1` 隔离阻断）及 5 轮生产校准负证据；`Merge Table`、嵌套表、非折叠选区及 `REVIEW_DEFERRED` / `LM_NATIVE_FCITX_CASE=0` / 完整 DPR2 `NOT RUN` 边界不变。

### Split Cells — bounded v1（2026-10-16）

产品 source `87756bab6e2af6ed5c67576c6b5a60bf78ffb640` 将原 Classic
`Table > Split Cells...` 连接到 typed `.uno:SplitCell` API。固定 LibreOffice 25.8.3.2 的
`swriter.sdi`、`tabsh.cxx` 与 `splitcellsdialog.ui` 共同证明参数为 `Amount:long`、
`Horizontal:boolean`、`Proportional:boolean`；v1 限定 2–20，并只在横向拆分时接受 proportional。
官方条目顺序和 command identity 未改变，generic raw UNO 继续被拒绝。

Core 对真实横向、纵向与横向等比拆分都返回 `success=false`，但实际产生一条 Undo 且清空 Redo。
因此 session/helper 只以 current epoch/cell generation、单层 cell geometry、native enabled/readonly 和
exact history fence 确认修改；不能把 receipt 单独解释为失败或成功。三种 native 探针均完成
Undo/Redo、save/reopen 和独立 ODF oracle。产品测试还覆盖 stale/late result、selection invalidation、
duplicate pending、helper disconnect/restart、caller/worker timeout、dirty 与 readonly 不变。

原 Classic dialog 已验证 mouse、Return、focus restore、Accessible name、方向/等比控件、窄屏折叠菜单
和 readonly disabled。exact-source 注册 CTest **19/19**（1028.16s），Writer Formatting **97/97**；
软件 DPR1 Design Lab **124/124**、611 captures，DPR2 排除已登记且由 DPR1 覆盖的 Save As picker 后
**123/123**、600 captures，两档均零 QML warning。ignored 证据索引位于
`.local/table-formatting-preflight-2026-10-16/split-cell/exact-87756ba/verification.json`，SHA256 为
`bd8856fa12c5bbad5eb2c9c4b2945b103403613c74799c31e7a6125551bf6efb`。

nested/protected/merged cell context、物理 HiDPI 与 Human Classic 视觉验收仍为 **DEFERRED / NOT RUN**。
Merge Cells 的 native Undo 格式丢失继续 **PARKED**；Table Borders 随后以下述有界 v1 闭合。完整 Table、Classic
与 Writer 继续 **PARTIAL**。

### Table Borders — bounded current-cell v1（2026-10-16）

产品 source `0e8b81a6e893a3062fd2671a87d5f07fb1b1ff48` 保留原官方 `Table > Table Properties...`
`.uno:TableDialog` identity，但只打开明确标识的 Borders 有界 slice。固定 LibreOffice
25.8.3.2 的 `SequenceAsHashMap`、`SvxBoxItem` / `BorderLine2` serialization 与 Writer toolbar
handler 共同确认 `.uno:SetBorderStyle` 接受 `OuterBorder` / `InnerBorder` 两个 `[]any`
结构。v1 只实现官方单 cell 八种布置：None、Left、Right、Left and Right、Top、
Bottom、Top and Bottom、Outer；有线边使用官方细线 15 twips。没有从 UI 字样或
Font Color 契约猜测 table border 参数。

Core 对确实修改文档的 border command 仍返回 `success=false`；worker 因此只在 exact Undo
`+1`、Redo `0`、原生 cell identity 与不变的 caret/selection 都成立时确认 mutation。
session/helper 双层重验 current epoch、cell generation、单层普通 writable cell、native table-shell
enabled、single pending、readonly 和 timeout；stale/late result、selection invalidation、helper
disconnect/restart 及 generic raw `.uno:SetBorderStyle` / `.uno:TableDialog` 拒绝均有回归。

真实 Writer None/Outer 覆盖 Undo/Redo、dirty、save/reopen 与独立 ODF oracle。原 Classic 长菜单
末项、八按钮 dialog、mouse/keyboard/focus/Accessible、readonly disabled 已实际渲染和点击。
相邻回归暴露并修复了 ListView 在上一次长菜单后保留底部滚动、以及 popup 关闭后
菜单抢走文档焦点；Borders、Select Table 四入口与 Endnote 同进程 **8/8**。

exact-source Table Borders **11/11**、Writer Formatting **97/97**。注册 CTest **18/20**：
DesignLab **124/125** 的唯一失败是长期 PARKED Save As picker；architecture-runtime
**13/14** 的 clipboard 失败在未包含本批改动的 `4b03871` 同环境基线也复现，因此记为
repository-health qualification，不误归因本 Feature。DPR2 排除已在 DPR1 复现的 picker 后
**124/124**、605 captures、零 QML warning。ignored 证据索引位于
`.local/table-formatting-preflight-2026-10-16/borders/exact-0e8b81a/verification.json`，SHA256 为
`28e550dabf8629ab9a01b984b687cb572bd432d1b995a24faaf0617ff668befa`。

完整 Table Properties、线型/颜色/距离、mixed/multi-cell/nested/protected/merged context、物理
HiDPI 和 Human Classic 视觉验收继续 **DEFERRED / NOT RUN**。下一 READY 是 Table cell
background native contract preflight；先证明当前 cell state、typed color mutation、history、readonly 与
save/reopen，不复用无关颜色命令契约。完整 Table、Classic 与 Writer 仍为 **PARTIAL**。

### Table Cell Background — bounded current-cell v1（2026-10-16）

产品 source `8350f1ec9ae435d4213241bf665315abfd405deb` 在既有原官方
`Table > Table Properties...` 入口增加明确标识的 Cell background 有界 slice。固定 LibreOffice
25.8.3.2 的 SDI、toolbar controller 与 `PaletteManager` 共同确认
`.uno:TableCellBackgroundColor` 使用 `TableCellBackgroundColor.Color:long`；24-bit RGB 是颜色，
`-1` 是 No Fill。UI 复用仓库已有、带来源与 SHA256 的官方 `standard.soc` 120 色调色板，未从
Font Color 或 Character Highlighting 猜参数。

真实 runtime 证明有效 mutation 的 command receipt 仍为 `success=false`，因此 worker 只以 exact Undo
`+1`、Redo `0`、current epoch/cell generation、原生单层 cell identity、caret/selection 不变与
readonly/history fence 确认。selection invalidation、stale/late、duplicate、helper disconnect/restart、
caller/worker timeout 与 raw UNO 拒绝均有回归。真实 Writer Gold / No Fill 覆盖 Undo/Redo、dirty、
save/reopen 和独立 ODF `fo:background-color` oracle；源文件不被覆盖。

原 Classic 入口内的 No Fill 与官方调色板已验证 mouse、keyboard arrows/Return/Space、focus restore、
Accessible name、readonly disabled 和真实文档像素。首轮调色板打开时 swatch 未取得焦点的负例保留；
delegate 就绪后的 deferred focus 修复后同一严格路径通过。注册 CTest **20/21**，唯一失败是未改动且
长期 PARKED 的 Qt Quick Save As picker；Writer Formatting **97/97**，新增 Cell Background 注册测试
PASS。排除该已登记单函数后，完整软件 DPR1/DPR2 Design Lab 各 **124/124**、各 608 captures、
两档均为 exact `8350f1e` 且零 QML warning。

pinned LOK 在 direct mutation 时发布颜色，但 Redo 和 reopen 后仍回报 `-1`，command-values 也为空；
因此 v1 是 action-only，明确不显示伪造的当前颜色或 checked 状态。mixed/multi-cell/nested/protected/
merged context、任意 custom-color UI、物理 HiDPI 与 Human Classic 视觉验收继续
**DEFERRED / NOT RUN**。下一 READY 是官方 table object toolbar 的 Top/Center/Bottom cell vertical
alignment native contract preflight；先验证 state/history/readonly/save，不凭 command 名称直接接线。

### Table Cell Vertical Alignment — bounded current-cell v1（2026-10-16）

产品 source `98c9ad6c4b456b6b9a5208118339e588d2f80280` 在同一原官方
`Table > Table Properties...` dialog 中增加 Cell vertical alignment 的 Top、Center、Bottom 三个动作。
固定 LibreOffice 25.8.3.2 的 `tableobjectbar.xml`、SDI 与 Writer table shell 共同证明三条命令无参数，
分别写入 `text::VertOrientation::NONE`、`CENTER`、`BOTTOM`；应用没有根据 UNO 名称猜 JSON 属性。

pinned LOK 不发布三条命令的可靠 state callback，command-values 也为空。因此 v1 明确为 action-only，
不显示伪造的当前选中项。session/helper 在 dispatch 前后核对 current epoch、cell generation、普通单层
writable cell、native history、readonly 与 caret/selection identity；selection invalidation、stale/late、
single pending、helper disconnect/restart、caller/worker timeout 和 raw UNO 拒绝均有回归。真实 Center / Bottom、
Undo/Redo、dirty、save/reopen 与独立 ODF oracle 通过；readonly 保持 history/dirty 不变。

相关 gate **6/6 PASS**。首轮完整 CTest 暴露 Design Lab 在窗口 polish 前读取旧 dialog geometry；测试增加
bounded layout settle 后，实际 Table Properties 路径通过。完整 Design Lab 排除长期 PARKED 的 Qt Quick
Save As picker后 **124/124**，architecture-runtime 独立复跑 **2/2**；软件 DPR1/DPR2 专项各 **3/3**、
各 12 captures、零 report QML warning。新增 vertical section 后 390×760 的真实溢出以 phone 下 border
preset 两列布局修复；DPR2 780×1520 同路径也完整可操作。

current/mixed alignment state、multi-cell/nested/protected/merged context、物理 HiDPI 与 Human Classic
视觉验收继续 **DEFERRED / NOT RUN**。Borders、Cell Background 与 Vertical Alignment 组成 bounded
current-cell Table Properties Product Batch；完整 Table Properties、Classic 与 Writer 仍为 **PARTIAL**。

### Table Optimal Row/Column Sizing — public LOK contract PARKED（2026-10-16）

固定 LibreOffice `libreoffice-25.8.3.2` 的 Writer menu、SDI、table shell 与 core table source 证明：
`.uno:SetOptimalRowHeight` 和 `.uno:SetOptimalColumnWidth` 都是无参数官方命令；前者要求可收集多行并执行
两阶段 `BalanceRowHeight`，后者要求当前/选中非空 cell 并执行不缩窄的 `AdjustCellWidth(false, true)`。
应用没有根据命令名猜测 JSON 参数，也没有修改官方 inventory 身份。

受控 2×2 ODT 在 pinned runtime `f48bd21eb74b0791477f054da186b072e103d642` 上分别覆盖 current cell、
native cell/row/column/table selection。public LOK 对两条 Optimal 命令均不发布 state 或 command-values，
dispatch 均为 `success=false`，Undo、dirty 与保存后 ODF 不变；相邻 Minimal Row/Column 命令也没有 mutation。
因此没有新增 typed API、Registry 映射或伪可用 Classic 控件。ignored evidence summary SHA256 为
`70532c223057793b18b6cb16b7d2a309655b3b6b91056f53a79f8c6683d007fb`。只有出现支持实际 mutation、
readonly、history 与 save/reopen 证据的 public 25.8-compatible LOK path 时恢复；完整 Table 继续
**PARTIAL**。

### Table Number Format / Cell Protection / Row Pagination — native history PARKED（2026-10-16）

固定 25.8.3.2 的 SDI 与 Writer table shell 证明 Number Format 的 Currency / Percent / Decimal 是官方
无参数动作，Protect / Unprotect Cells 分别调用 `ProtectCells()` / `UnProtectCells()`，Row Split 与
Header Rows Repeat 是当前 table/row 的官方 toggle。所有预检都使用受控 2×2 ODT、manifest-bound
runtime 和独立 ODF oracle；应用没有因命令名直观而新增 raw dispatch。

Number Format 三种动作首次写入和 Undo 正常，但 Redo 消耗 history 后不恢复 number style。Protect 的完整
Undo/Redo 正常；Unprotect 首次删除保护、Undo 恢复保护，但 Redo 后 A1 仍是 `table:protected="true"`，且
native ModifiedStatus 没有反映首次 Unprotect。Row Split 与 Header Repeat 首次写入及 Undo 正常，但 Redo
均不恢复相应 ODF 属性。Number Format、Row Split 和 Header Repeat 的 raw public LOK 调用还会越过
`LoadReadonly=true`，表明未来实现必须保留应用/helper 双层 readonly guard。

因此这些官方入口继续保持 disabled / not implemented，没有用 UI checked state、手工 history 或保存时补丁
掩盖 Core 缺陷。ignored summaries SHA256 分别为
`d1108da8a288e91735db2e00aa254e074e14f12db0a13c489ce720925902f5a3`、
`27a73a5e993b0cdf380349f0d664d946cee507cecee044d4f8426be76e8b0cc8` 与
`6806123ad742ad22be6166a8afdbae16e25f7affe9c7127e686d7dd7cc5845f0`。只有 public LOK 能以 matching live
state + ODF 可靠完成 Redo/readonly/history 时恢复。Table Properties bounded current-cell batch 已达到机器
v1 出口；完整 Table / Classic / Writer 继续 **PARTIAL**。

### Formatting Marks — bounded Writer view-state v1（2026-10-17）

产品 source `91b05bae366a1420a994c17cd17233bbdc1fdeb4` 将官方 Standard toolbar order 32
和 View menu order 12 的 `.uno:ControlCodes` 接入同一个 typed view-state API。固定
LibreOffice 25.8.3.2 的 command metadata、Writer toolbar/menu 资源与 accelerator 配置共同确认
`Formatting Marks`、`controlcodes` 图标、checked toggle 语义和 `Ctrl+F10`；应用没有把其它
whitespace/boundary 开关合并进该命令，也不允许 raw JSON 绕过 boolean/history contract。

pinned runtime 的独立 writable probe 观察到 native state `false → true → false`，显示态 tile 与隐藏态
tile 不同，而 dirty、Undo、Redo 始终不变。Core 在这个 view option 改变后不发布 tile invalidation，
所以 worker 先确认 native state 与 history 不变量，session 才执行一次明确的全缓存失效；失败、timeout
或 helper disconnect 会清除 pending 并阻止过时结果。`LoadReadonly=true` 的真实 native 调用返回
`success=false` 且 state 不变，因此 v1 保守禁用 readonly 入口，没有把 writable 结果外推到只读文档。

原 Classic toolbar、View menu 与 `Ctrl+F10` 已覆盖 mouse、Return、focus restore、checked 与
Accessible state；representative DPR1/DPR2 各 **3/3**，随后 validation source `15cdfe2` 的完整
software DPR1 为 **128/129**，唯一失败是长期 PARKED 的 Save As picker；DPR2 明确排除该函数后
**128/128**。两轮共索引 1,247 张截图且零 QML warning。Writer Formatting **101/101**，Shared Core
Smoke **11/11**；私有 DBus/virtual KWin/Fcitx exact-source 注册强门禁 **21/22**，唯一失败仍为
Save As picker，完整 Architecture Runtime **14/14**。
native preflight 曾在共享 fixture 留下一个精确可识别的 LibreOffice lock；确认无 owner 后只删除该文件，
Page Break 与 table-cell context 两条因果复测均通过，未清除其它历史负证据。

ignored verification 位于
`.local/formatting-marks-feature/exact-15cdfe/verification.json`（SHA256
`22c8753bc712d57a084585a6a1b086e3b0f0979194a273b322df43b808d4d9a7`）。
Show Boundaries、Images and Charts、Show Whitespace 等相邻 view aids 没有因此冒充完成；完整 Classic /
Writer 继续 **PARTIAL**。

### View Images and Charts — public LOK state blocker（2026-11-03）

官方 Writer 25.8.3.2 将 `.uno:ShowGraphics` 定义为 `AutoUpdate=TRUE`、
`ReadOnlyDoc=TRUE` 的 `SfxBoolItem`，并将执行和状态交给 `ExecViewOptions` /
`StateViewOptions`。这证明菜单是 Core-owned Writer view option，不是 Qt 本地外观开关。

受控 image ODT 的 fixed-runtime probe 证明 typed `ShowGraphics:boolean=false`
真实隐藏图像，`true` 恢复精确 tile；可写和以 0444 文件确认的 native
readonly 路径均保持 dirty=false 且 Undo/Redo=0。但实际 LOK 运行时从未发布
`.uno:ShowGraphics` state，`getCommandValues()` 为空，成功变化后 receipt 仍报
`success=false`，也没有 tile invalidation。固定源码给出了直接原因：
`sfx2/source/control/unoctitm.cxx` 的 public Kit 状态列表含 `ControlCodes`，但不含
`ShowGraphics`。

因此本轮不新增 Registry/API/UI：没有权威初始值的 checked action 无法在重开、
helper restart 或异常后可信恢复，不能用 private profile 默认或应用内存状态补猜。
`View > View Images and Charts` 保持 disabled / PARKED。当受维护的 25.8-compatible
public LOK 能发布 enabled/boolean state 并允许有界验证 tile refresh、readonly 和 helper
recovery 时恢复。ignored 证据索引为
`.local/show-graphics-preflight-2026-11-03/verification.json`；最初 60 秒等待 state 的失败继续保留。

### Paragraph Indents & Spacing — bounded collapsed-paragraph v1（2026-11-02）

固定 LibreOffice `libreoffice-25.8.3.2` 的 `paradialog.ui`、`paraindentspacing.ui` 与 manifest-bound
runtime 共同确认官方 Paragraph 对话框的 10 页顺序，以及 Indents & Spacing 页的
`spinED_LEFTINDENT`、`spinED_RIGHTINDENT`、`spinED_FLINEINDENT`、`spinED_TOPDIST`、
`spinED_BOTTOMDIST` 和 `comboLB_LINEDIST` identity。public LOK 的直接 state blocker 仍成立：
`LeftRightParaMargin` state 陈旧，`ULSpacing` 不发布 current value，二者的 command-values 为空；Core
mutation receipt 也可能 `success=false` / `wasModified=false`。因此 source `0f02053` 不再用 raw/typed
UNO 参数猜当前 state，而是固定打开 native `ParagraphPropertiesDialog`，校验 catalogue/current values，
通过 native dialog actions 写入、接受，再重新打开原生对话框精确 readback。

Qt 对话框显示官方 10 页顺序；source `0f02053` 首先启用 Indents & Spacing 页，提供三项缩进、段前/段后，以及
Single、1.15 Lines、1.5 Lines、Double 四个自包含行距。Proportional、At least、Leading、Fixed 仍显示
native current value，但由于需要第二个值控件只能保留既有 selection，不能在 v1 新设；其余 9 页可见
disabled。桌面宽度依据实际 10 页内容扩到最多 920 logical px，窄屏仍用横向 Flickable，未改变 canvas
zoom 或 Writer 几何。官方页签文字保留 LibreOffice 本地化来源；Modern-owned 字段、error 与 Accessible
文字继续走 Qt translation pipeline。

Session/helper 双层拒绝 raw `.uno:ParagraphDialog` / `.uno:LeftRightParaMargin`，并绑定 document epoch、
context generation、preparation ticket、readonly、history、dirty 与 helper lifecycle。成功路径验证一次
Undo/Redo、save/reopen、stale/late、helper crash；独立 ODF oracle 确认 `fo:margin-left`、
`fo:margin-top`、`fo:margin-bottom` 和 `fo:line-height="200%"`。exact-source production QML DPR1/DPR2
各 **3/3 PASS**，覆盖 mouse/keyboard/focus/Accessible、readonly 和 en/zh_CN runtime retranslation；
Writer domain **15/15 PASS**，Paragraph 加相邻 break guard **5/5 PASS**，Shared Core Smoke
**11/11 PASS**。同一 working candidate 的完整 writer-formatting 为 **159/159 PASS**；提交后没有再
重复支付 19 分钟完整 suite，不能将 candidate full-suite 结果冒充 exact-source full-suite。

首次原生 action probe 因过严的即时 callback confirmation 失败；相邻 Column/Page Break guard 又因直接打开
带遗留 lock 的共享 fixture 失败。最终 action 只由 native dialog readback + history fence 确认，break tests
复制到 test-owned temporary directory；负证据均保留。

source `15142de` 又依据同版 `paragalignpage.ui` 和真实 native snapshot/action/readback 启用第二页
Alignment。四个 radio 只使用 `radioBTN_LEFTALIGN`、`radioBTN_RIGHTALIGN`、
`radioBTN_CENTERALIGN`、`radioBTN_JUSTIFYALIGN` 的官方 label 与 checked state；Center apply 使 dirty 与
Undo 各增加一次，Undo 回到 clean，Redo/save/reopen 恢复 `fo:text-align="center"`。exact-source
Writer domain **15/15**、Paragraph workflow **3/3**、DPR1/DPR2 生产 QML 各 **3/3** 和
Shared Core Smoke **11/11** 通过。首次 probe 验证 `selecttab` 为零基；首次 UI test 的过期 Repeater
delegate pointer SIGSEGV 作为负证据保留，最终测试在 reopen 后重新取得 delegate。

source `f97fa56` 再依据同版 `paradialog.ui` 页签定义与真实 native snapshot/action/readback 启用第三页
Text Flow 的 Split Options：`checkSplitPara`、`checkKeepPara`、`checkOrphan`、`checkWidow`。页签、
section 与四个 checkbox 均取自 LibreOffice runtime；Qt 只翻译 Modern-owned Accessible 说明。
第一次真实 workflow 暴露关闭 paragraph splitting 后 orphan/widow 会 disabled，因此最终 action 在关闭
父项前完成子项更改，readback 则保留 disabled checkbox 的 authoritative checked state。exact-source
domain/native/QML 各 **3/3 PASS**，六张 PNG 无裁剪且 `qmlWarnings=[]`，Shared Core Smoke **11/11**；
独立 ODF oracle 确认 `fo:keep-together`、`fo:keep-with-next`、`fo:orphans` 与 `fo:widows`。

source `02fe8c9` 继续在同一 Text Flow 页读取 `LabelHyphenation` 与 `checkAuto`，显示官方 Hyphenation /
Automatically，并把 automatic hyphenation 纳入相同 guarded native transaction。固定 runtime QCore preflight
先证明 false→true 产生一次 Undo、Undo 回 clean、Redo 恢复 modified；exact product workflow 又覆盖 stale
ticket/context、dirty、save/reopen、readonly、helper SIGKILL/restart。独立 ODF oracle 严格确认受控段落自动样式
的 `style:text-properties` 含 `fo:hyphenate="true"`（不是 paragraph-properties）。DPR1/DPR2 实际 QML
workflow 各 **3/3 PASS**、各六张 PNG、零 runtime QML warning；桌面与 800×800 未见裁剪或越界。

source `82be6ad` 又从同一 native Text Flow snapshot 接入 Breaks：`checkInsert` 控制是否插入，
`comboBreakType` 只暴露 runtime catalogue 的 Page / Column，`comboBreakPosition` 只暴露 Before / After。
固定同版本 LibreOffice `vcl/jsdialog/executor.cxx` 证明 JSON `listbox` 在远程 action 层由
`weld::ComboBox` 接收，因此产品发送 `combobox / selected / index;label`，不沿用首次无效 probe 的
`listbox` 猜测。启用父 checkbox 后才设置两个 combo，关闭则最后关闭父项；所有结果都需重新打开原生
对话框 readback 和 one-Undo history fence。QCore probes 分别证明 Page/Column × Before/After、Insert on/off、
Undo/Redo/dirty 和 ODF `fo:break-before` / `fo:break-after`，关闭时为 `auto`。

exact-source domain targeted **3/3 PASS**；真实 Paragraph 主路径及 alignment/spacing/readonly 相邻路径
**6/6 PASS**；DPR1/DPR2 production QML 各 **3/3 PASS**、各六张 PNG、`qmlWarnings=[]`，覆盖 mouse、
keyboard、focus、Accessible、中英 application-owned 说明和 800×800 边界；Shared Core Smoke **11/11**。
首次错误 action type 的负 probe，以及首次 QML 使用不存在的 `LmTheme.textMuted` 而被零 warning gate
拒绝并在失败清理时 SIGSEGV，均保留且不计入最终 PASS。完整 CTest 按 Feature budget **NOT RUN**。

Paragraph Tabs 的 standalone probe 能用 `ED_TABPOS` 新增 1.00in tab stop，但产品 guarded transaction 在
多轮 New/OK、单项限制和稳定 delay 后仍 readback 1.50in default。该切片因此 **PARKED**，不会发布焦点/
时序启发式；`RESUME WHEN` 是稳定 native JSDIALOG action/readback contract 或有界 atomic transaction。

文本 selection/mixed state、高级行距第二值、Alignment 的 last-line/expand/grid/vertical/word-spacing 控件、
Text Flow advanced hyphenation/Page Style break options、其余 7 页、完整 cross-toolkit visual parity 与 Reviewer/Human acceptance 继续
**PARTIAL / REVIEW_PENDING**。

### Paste Unformatted Text — bounded clipboard v1（2026-10-17）

官方 `libreoffice-25.8.3.2` Writer menubar 把 `.uno:PasteUnformatted` 放在
`Edit > Paste Special` 子菜单。应用保留这条官方 identity 和菜单顺序，但实际执行使用有界 typed
clipboard API：只读取本地 clipboard 的 `text/plain`，以 `text/plain;charset=utf-8` 交给 LOK
`paste()`，不会把同一来源中的 HTML、链接或粗体格式发送给 helper。HTML-only clipboard 保持禁用，
UTF-8 payload 上限为 16 MiB，避免接近 64 MiB IPC frame 边界。

session 在发送前检查 current document epoch、writable native text context、recovery、save/export 和
exclusive operation；helper 返回带 epoch/edit-intent 的 `PasteResult`。只有 LOK 同步接受的 paste 才建立
可验证 history boundary，使 Undo 回到保存点时能够安全清除 dirty；stale request、native rejection 或
helper 在确认前断开不会静默清除未确认编辑。原普通 Paste 也复用同一确认结果，修复了成功 paste 后
Undo 无法回到 clean save boundary 的真实缺陷。

真实 rich clipboard 来源被粘贴为一个精确 plain paragraph；独立 ODF semantic oracle 验证没有 hyperlink
或 bold，并覆盖 Undo、Redo、save、reopen。readonly bytes 不变，helper kill/restart、过期 epoch 和
HTML-only no-op 已验证。原 Classic 菜单覆盖 mouse、Return、focus restore、英文/中文
Accessible name、窄屏 Touch/dark/high-contrast readonly disabled。完整 Paste Special dialog、非文本格式、
超大 clipboard 和系统级 Wayland clipboard ownership 继续 **PARTIAL / PARKED**；它们不扩大本 v1 的
机器验收边界。

### Paste Special — bounded HTML/plain chooser（2026-11-18）

固定 Writer 25.8.3.2 的 `menubar.xml`、`popupmenu/text.xml` 和 `Accelerators.xcu` 提供
`.uno:PasteSpecial` 入口和 Ctrl+Shift+V。`cui/uiconfig/ui/pastespecial.ui` 提供标题、Selection
列表和按钮结构，`include/svtools/strings.hrc` 提供 HTML 与无格式文字的名称。
`55909cf` 连接菜单、右键级联和 Paste 工具栏下拉项，格式列表来自当前剪贴板。HTML 和无格式文字
分别复用现有真实粘贴路径，提交前复核文档 epoch、可写文本上下文与格式可用性，输入上限为 16 MiB。

`6e9f798` 修复实图中高对比度选中行不可读的问题。`61d15a6` 修复聚焦 Cancel 时按 Enter
会发出粘贴请求的问题。最终源 `bd0e23c` 的 DPR1/DPR2 组合各 **11/11**，各 48 张受控 PNG，
`qmlWarnings=[]`，Shared Core Smoke **11/11**。真实 Writer 回归检查取消后 selection、dirty、
Undo/Redo 和 epoch 保持原值，以及 HTML/纯文本执行后可撤销、右键行实际可见、文档切换关闭旧对话框。
HTML-only、超限、readonly 与 helper restart 由原生 Formatting 回归覆盖。

更多 MIME 类型、Source 与 Help、系统级 Wayland 剪贴板、平台视觉等价和 Human 视觉验收继续
**PARTIAL / REVIEW_DEFERRED**。首次委托定位、不可读选中行和取消误粘贴的失败证据均存于 ignored
`.local/`，不会被最终通过结果覆盖。

#### Paste Special 位图选择（2026-11-20）

产品 `d86f8e1` 复用已有安全 PNG 粘贴路径。固定 25.8.3.2 GTK3/Wayland 的原版对照中，
`image/png` 显示为 Bitmap Image (BMP)，混合剪贴板顺序是 HTML、位图、无格式文本。
英文和中文标签取自 [STR_FORMAT_BITMAP](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/include/svtools/strings.hrc#L30)
与[官方简体目录](https://github.com/LibreOffice/translations/blob/libreoffice-25.8.3.2/source/zh-CN/svtools/messages.po#L48-L52)。
两条私有 Wayland 真实 UI 路径均保存原 PNG 像素、保留原文、撤销后恢复，并且普通 Ctrl+V 仍优先 HTML。
同源码完整注册 36/37，唯一失败是已知 Save As。证据见 `.local/classic-image-paste-special-preflight/exact-d86f8e1/verification.json`。
较早的 `d86f8e1` 位图切片保存为行内锚定。`1d00e2f` 只在显式位图选择时以 helper 私有剪贴板读回和已验证 Writer 默认粘贴接入字符锚定。
两条真实 Wayland 路径验证等像素、正文、原生 Undo/Redo 和普通 Ctrl+V；独立 ODT 和强门禁记录见 `.local/classic-image-paste-special-preflight/exact-1d00e2f/verification.json`。其它格式与 Source/Help 保持 PARTIAL。

### Clone Formatting — bounded one-shot v1（2026-10-17）

官方 `libreoffice-25.8.3.2` 把 `.uno:FormatPaintbrush` 放在 Standard toolbar order 22 和
Format menu order 4。`sfx.sdi` 定义 `PersistentCopy:boolean`，官方 toolbar controller 明确区分单击
`false` 与双击 `true`；本 v1 只连接常用的 one-shot 单击路径，没有根据命令名称猜参数。

source `a2f06779f12f04f6172d1d9bb9b3138cd03dd597` 使用 native boolean callback 同步 checked/
available，并在 session、engine 和 helper 中保留 document epoch、typed ticket、实际 pointer edit intent、
history 与 timeout 边界。激活本身不得改变 Undo/Redo 或 dirty；只有真实目标产生一个新
Undo entry 才确认修改。raw UNO、readonly、stale epoch、并发文档动作与 helper 断开都 fail
closed；传输结果不确定时保守保留未确认 dirty，避免丢失可能的编辑。

真实 Writer 工作流程从 12 pt Liberation Serif source 复制到普通字符 target，验证 18 pt
Liberation Sans、Undo/Redo、dirty、save/reopen、readonly bytes 不变和 helper kill/restart。原
Classic toolbar 与 Format menu 覆盖 mouse、Return、focus restore、checked 和 Accessible name/state。
最终内容候选 CTest **22/23**，Writer Formatting **103/103**；唯一失败是长期 PARKED 的
Save As picker。DPR1 **131/132** 同一已知失败；排除该单函数后 DPR2 **131/131**、
629 captures、零 QML warning。exact-source 代表截图
`.local/format-paintbrush-preflight/exact-a2f0677/evidence/classic-clone-formatting-active.png` 的 SHA256 为
`81a651e15b73bd44d22db8ed16fe110cba03f344f13139ed17f220423b831f45`；它只证明 Classic 入口、
checked 和布局，修改语义由上述 native workflow 证明。

一次早期 preflight 把 target 放在段首插入边界：Core 产生 history/state 变化，但 Redo 与
save/reopen 不保留目标字符格式。该负证据没有被最终 PASS 覆盖；v1 改用单词内真实字符
target。persistent double-click、段首边界以及复杂/表格/保护/嵌套上下文保持 **DEFERRED**；
完整 Formatting、Classic 与 Writer 继续 **PARTIAL**。

### Text from File — bounded ODT import v1（2026-10-17）

LibreOffice `libreoffice-25.8.3.2` 将 `.uno:InsertDoc` 放在 Insert 菜单 order 10，官方
label 为 `Text from File...`。`sfx2/sdi/sfx.sdi` 定义可选的 `Name:string` 和
`Filter:string`；Writer 的 `sw/source/uibase/uiview/view2.cxx` 把 `Name` 作为 file URL 读取，
未提供 `Filter` 时自行识别。上游 `sw/qa/extras/uiwriter/uiwriter4.cxx` 测试也只发送
`Name`。因此应用不猜测 filter，也不允许 raw UNO 任意传入文件参数。

v1 只接受一个可读的本地 ODT，上限 32 MiB，且必须处于当前可写、无选区的
文本光标。GUI 与 helper 分别重验 epoch、原生 paragraph/caret/selection context 和文件
identity。helper 重新核对 UI 端 SHA-256，验证 ODT ZIP `mimetype` 条目，再将字节复制到
隔离 profile 的私有 snapshot 并 dispatch snapshot URL。原生成功回执不足以确认修改；
只有 exact Undo `+1` 与 Redo 清空才确认 mutation。UI 验证后、helper 读取前替换
源文件会被拒绝，而 snapshot 防止后续路径变化与原生导入竞争。

原 Classic 菜单入口打开有界 ODT picker，并覆盖 mouse、keyboard、focus 和 Accessible
state。真实 Writer 测试覆盖内容插入、单步 Undo/Redo、dirty、save/reopen、readonly、
stale context、源文件变化以及 helper disconnect/restart；独立 oracle 读取实际 ODT
`content.xml`，不依赖 Writer 在 Undo 边界可能保留的旧 selection object。raw
`.uno:InsertDoc` 继续拒绝。DOCX/plain text/filter choice、linked sections 和复杂/保护上下文
保持 **DEFERRED**；该 bounded slice 不声称完整 LibreOffice import dialog 或完整 Writer。

在 source `d456421` 之前，真实应用插入带页眉的源 ODT 时，Writer 会清空之前的 Undo，
即使完成回执不确认插入，正文和页眉仍能被保存。官方 `SwView::InsertMedium` 在含活动页眉／页脚的
页样式数量变化时会清空撤销历史。因此 helper 现在先对已经核对 SHA-256 的源包执行有界 ZIP/XML
检查，拒绝含页眉／页脚或无法验证的源包，并保留原文档与历史；只让通过检查的 ODT 进入原导入路径。
定向实测覆盖拒绝后原 Paste 可撤销、保存不含被拒绝的正文及普通 ODT 继续可导入。
独立的私有生产窗口补测也从 Classic 菜单选择带页眉的受控 ODT，看到拒绝提示，且能点击 Undo
撤回此前的最后一组输入。两次早期的焦点和指针坐标失败保留在本地 run evidence。

普通 DOCX 的 native 预检可插入、Undo、Redo；但把同一 DOCX 插入有页眉的既有 ODT 时，
即使 Undo 条目正常增加，Undo 仍丢失目标原有的首段文字。使用普通 ODT 源的对照在相同目标下
保留原正文。DOCX 继续 **PARKED**，直到能保证插入后 Undo 独立恢复原内容。原始包与 XML oracle
见 `.local/classic-word-text-import-preflight/`。

### Insert Section — bounded named ordinary-section v1（2026-10-17）

官方 `libreoffice-25.8.3.2` Writer Insert 菜单把 `.uno:InsertSection` 放在 order 9，label 为
`Section...`；SDI 定义 `RegionName:string`。无参数入口打开完整 native dialog，而参数化入口可插入
普通命名内容 section。本实现保留原菜单 identity/order，但只暴露明确说明范围的 Qt 对话框，不把
link、hidden、condition、protection 或 columns 伪装成已实现。

typed API 同时校验 current document epoch、原生 paragraph text、caret、collapsed selection、readonly、
recovery/save/export/exclusive operation 与单一 pending ticket；helper 在 dispatch 前重复校验。只有 native
结果包含有效实际 section name、Undo 精确 `+1` 且 Redo 清空时才确认 mutation。raw UNO、stale/late、
重复请求、超时及 helper disconnect/restart 都不能越过边界；不确定的 native mutation保守保留 dirty。

真实 ODT workflow 验证插入、Undo、Redo、dirty、保存重开和 readonly bytes 不变；独立 ODF oracle 证明
insert/redo 含命名 `text:section`，undo/readonly 不含。原 Classic 入口覆盖 mouse、Return、focus、
Accessible、English/`zh_CN` 与 DPR2。source `4d05f4f` 的定向 Formatting **6/6**、DPR2 Design Lab
**4/4**、Shared Core Smoke **11/11**；注册 CTest **22/23** 的唯一失败仍是既有 PARKED/HUMAN Save As
picker。完整 Sections management 以及 linked/protected/hidden/conditional/column options 保持
**PARTIAL/DEFERRED**，不扩大本 v1 的验收结论。

### Edit Sections — bounded exact-one ordinary-section rename v1（2026-10-18）

官方 `libreoffice-25.8.3.2` Writer Format 菜单把 `.uno:EditRegion` 放在 order 20，label 为
`Sections...`。pinned runtime 实际打开 exact `EditSectionDialog`，并发布 native `tree`、
`curname`、section property controls 及 numeric `ok=1` / `cancel=0`。实现只在 tree 含一个已选中的
普通 section、`curname` 与该条目匹配，且 link/protect/password/hide/condition/edit-in-readonly 均符合
bounded contract 时，发送新 `curname` 与 numeric OK。raw `.uno:EditRegion` /
`.uno:EditCurrentRegion` 仍拒绝，不允许绕过 typed API。

native dialog close 加 exact Undo `+1` / Redo `0` 才确认改名；same-name 是 clean no-op，multiple、
protected、hidden、conditional 和 nested 真实 fixture 均 fail closed。malformed result、worker timeout 或
application timeout 会把整个 session 隔离为 recovery-required/dirty-unknown，迟到 native result 不能恢复
ready 或生成第二个 UI completion；重开必须启动新 helper。真实 ODT 已验证
baseline/applied/undo/redo/reopened，原 Classic Format 菜单的 mouse/Return、focus、Accessible、readonly 及
English/`zh_CN` 对话框均有实际 QML 证据。

产品 source `7fc315c`、exact validation source `36756e0`：Writer Formatting **118/118**，Section
证据定向 **8/8**，Shared Core Smoke **11/11**，registered CTest **22/23**，DPR2 Design Lab
**140/141** 与 658 PNG。两个完整门禁的唯一失败都是相同的长期 PARKED/HUMAN
Save As picker fingerprint。证据索引为 `.local/section-rename-feature/exact-36756e0/verification.json`
（SHA256 `8735e6ce4ba6fafc1dd7e669ae242ca2b4425aaae61e12a5a7addeea533c1d28`）。当前 Qt 对话框不预填
现名；真实 linked fixture、column metadata、multi-section 目标选择、删除、Options、link/protect/hide/
condition/columns 与 Human Classic 视觉验收仍为 **NOT RUN/PARTIAL/DEFERRED**。

### Remove Section — bounded exact-one ordinary-section removal v1（2026-10-18）

官方 `Sections...` 继续使用 `.uno:EditRegion` / exact `EditSectionDialog`。pinned runtime 实证 numeric
`remove=102`、`ok=1`、`cancel=0`：Remove 先在 dialog 内暂存 wrapper 删除，tree 变空但 history/dirty
尚未提交；随后 OK 才生成一条 Undo。实现因此只接受唯一 selected 普通 section 与受支持属性，发送 Remove、
观察空 tree、发送 OK，并等待 native `.uno:EditRegion=disabled`、dialog close、Undo `+1` / Redo `0`
全部收敛后才报告成功。Qt 对话框要求二次确认；raw `.uno:EditRegion` 仍不能绕过 typed API。

真实 ODT workflow 覆盖 removed/undo/redo/reopened；独立 oracle 证明 section wrapper 只在 baseline/undo
存在，而正文以及代表性粗体、斜体、下划线、颜色、字体、段落属性、语言与 hyperlink 语义在五个阶段一致。
readonly 保持磁盘 bytes 不变；stale epoch、重复请求、safe rejection、helper disconnect/restart、timeout、
malformed/late result 均有 fail-closed 边界。staged 或歧义失败会隔离 session 并保留 dirty unknown，不能由
迟到结果重新恢复 ready。

产品 source `9226859302963032c8e76253fbfd037e8c557539`、test sync
`aa6b98dbd1e13b4b2a855a4b896388267edd440c`：Writer Formatting **120/120**、Logic Hardening
**39/39**、targeted Design Lab DPR1/DPR2 各 **4/4**、Shared Core Smoke **VERIFIED**。exact registered
CTest **22/23**，唯一失败为已登记 PARKED/HUMAN Save As picker；排除该单函数后的 owned DPR1/DPR2
各 **140/140**、各 661 captures、零 report QML warning，DPR2 保留一次已知 DelegateModel teardown
warning。验证索引为 `.local/section-remove-feature/exact-aa6b98d/verification.json`（SHA256
`5f5fcf209ba36ba1f588151f0087897c9a703c10fd6a3f3e98885670132ab2f1`）。固定 Reviewer 为
**REVIEW_PENDING**，未将本轮实现冒充独立复核。完整 multi-target、Options、linked/protected/hidden/
conditional/column section management 继续 **PARTIAL/DEFERRED**。

### Table to Text — bounded tab-delimited v1（2026-10-18）

官方 `libreoffice-25.8.3.2` 的 `.uno:ConvertTableToText` 是 `SfxVoidItem`，参数为
`Delimiter:string` / `FN_PARAM_1`；无参路径打开 native VCL dialog，collapsed cursor 位于表格内即可，
handler 只消费首个 UTF-16 code unit。pinned runtime 实证真实转换仍回报 `success=false` / `wasModified=false`，
因此两项回执都不是 mutation authority。

source `cf9ce6c6460b0610daea8562bf2618f2043c36ce` 只开放 exact Tab：session/helper 双层核对
document epoch、table generation、当前 ordinary single-level cell、paragraph/caret/selection、readonly 与 history，
并拒绝 raw、unsupported、stale、duplicate 请求。只有 native Undo 精确 `+1` 且 Redo 为 `0` 才确认成功；
safe no-op 恢复完整请求前 dirty/history snapshot，歧义 terminal state、timeout 或 helper loss 则隔离当前 epoch。
成功后旧 table identity 退休，陈旧 A11y paragraph 不会继续授权操作。

原 `Table > Convert > Table to Text...` 位置现连接 bounded Tabs dialog；`Text to Table...` 继续可见但
disabled。English/`zh_CN`、mouse、Return、focus、Accessible、cancel、context invalidation 与 readonly 均有
实际 workflow；这不代表完整 native dialog parity。exact targeted UI **3/3**、5 captures；私有 strong gate
CTest **24/24**、Table Convert **3/3**、Logic **58/58**、Shared Core Smoke **11/11**。完整 DPR1
**145/146** 的唯一失败仍是已登记 Save As picker，DPR2 **146/146**；分别为 675 / 685 captures，
两份 report 的 `qmlWarnings` 均为空。

ignored evidence 为 `.local/table-to-text-feature-2026-10-18/exact-cf9ce6c/verification.json`（SHA256
`bc91415d3a674f2fcd05bc2b128be119f8b26122242d612cf01d4cef71a05ac3`）；native preflight manifest SHA256
`ca8d3abdb1e9b9cbe74ba6ae1af78e439c452821074ecb495f422620f55b3a03`。早期 native state、A11y exit、
dirty snapshot、菜单激活、cursor settle 与真实 context 失败均保留。semicolon / paragraph / custom delimiter，
nested / merged / protected / tracked-change table 继续 **DEFERRED**；下一 READY 是
`.uno:ConvertTextToTable` 的独立 official/native contract preflight。

### Text to Table — bounded tab-delimited v1（2026-10-18）

官方 `libreoffice-25.8.3.2` 的 `.uno:ConvertTextToTable` 在这个有界切片中只使用
`Delimiter:string=TAB`、`WithHeader:boolean=false`、`RepeatHeaderLines:short=0`、
`WithBorder:boolean=true` 与 `DontSplitTable:boolean=false`。source
`4ce36969308a44a9c2cfe2f3dc9736dac85e448b` 先通过 typed preparation API 在 helper 内捕获
真实 native text selection 的 SHA-256 与 UTF-8 byte length，不向 QML 暴露被选文字；执行时再次
核对 document epoch、text-context generation、single-use ticket、A11y paragraph/caret/selection、
readonly、selection digest/length 与 native history。raw `.uno:ConvertTextToTable` 及方向别名
不能绕过 typed API。

Writer Core 会在转换前接受被选 redline，而 public LOK 没有 selection-local redline query；
bounded v1 因此只在当前 authoritative redline catalogue 有效且为空时开放，否则
fail closed。只有 exact Undo `+1` / Redo `0` 证明真实 mutation 后才确认成功；
safe rejection 恢复请求前 dirty/history，timeout、helper loss、malformed/late/stale/duplicate
结果保持 fail closed 或隔离当前 epoch。受控 Tab/换行文本已验证 exact 2×2 table、
cell A1→B1 真实 Tab navigation/caret geometry、Undo/Redo、dirty、save/reopen、readonly 与
helper restart。

原 `Table > Convert > Text to Table...` 位置现连接 bounded Tabs dialog；mouse、keyboard、
Return/Escape、focus restore、Accessible 和 context invalidation 均有实际 QML workflow。受控产品
evidence 为 `.local/text-to-table-feature-2026-10-18/candidate-c0cb34e/text-to-table-workflow.json`
（SHA256 `2a2c076e984454c154d1c5be493ae60bea0981237d066636aacb3976a2d82749`）；菜单、对话框、
完成后三张 PNG 的 SHA256 分别为
`0fa36c4d04dd8494c7f5a8431d35c4edeef4309cabff24ffe68c48f35bcd6329`、
`2063a6699c61040315ae65303b6357f26cebfc74c3e8cbf52933080075d87c19` 与
`56a17fc62d62ef8b6047d53747d4f72817a4444925aed0abaf1929e9921bdf92`。

当前 validation-maintenance HEAD `09aa8cb3a3a435d100b9165e23a1ddb312cc6b80` 只同步注册的
Text-to-Table timeout/planner inventory，不改变上述应用 identity。shared desktop 原始完整
CTest 是 **23/26**：Design Lab 仅命中已登记 Save As picker fingerprint，
architecture-runtime 为 Wayland focus timeout，foundation-safety 首轮 watchdog 后在 180s 预算下
exact standalone/registered targeted 均 PASS。这些负证据继续保留，不将 23/26 写成完整
PASS。私有 strong gate 注册 CTest **25/26**，唯一失败为已登记的
`classicSaveAsPickerWorkflow()`（**PARKED/HUMAN**）；Architecture Runtime 与 Foundation Safety
在私有隔离会话通过，Shared Core Smoke **11/11**。exact-source 软件 DPR1 完整执行
**146/147**、680 PNG，只保留同一 Save As 失败；DPR2 排除且仅排除该已登记函数后
**146/146**、679 PNG。先前 DPR2 完整执行 **146/147**、680 PNG 的 Save As 失败仍保留为负证据；
两档 report `qmlWarnings` 为空，新 Text-to-Table 与相邻 Table-to-Text workflow 均 PASS。raw
`DelegateModel::cancel` 与 engine-destruction warning 继续作为负证据保留。最新验证索引为
`.local/text-to-table-feature-2026-10-18/exact-4ce3696/verification.json`（SHA256
`c956e248c13431c9ecd35a130412832aedda7cdd2f86931e260a31f26725cf28`）。
semicolon/paragraph/custom delimiter、header/options、multirange、footnote 与保护/复杂上下文
继续 **DEFERRED**。完整 Table/Classic/Writer 继续 **PARTIAL**。固定 Reviewer 实际确认收到 5 张
1440x900 受控截图，独立复核支持 bounded common v1 且未发现 P0/P1；截图直接支持两个方向的
转换呈现，完整 Classic dialog fidelity 因缺少官方 VCL 对照继续 **HOLD**。Reviewer 观察到两个
bounded dialog 的大小写／解释文案不对称，但证据不足以判定 parity Bug，记录为 P2/HOLD。
下一 READY 是 current-cell table formula
`.uno:InsertFormula` native runtime contract preflight，不从 Formula Object、UI label 或静态 catalogue
推测当前公式值。

### Current-cell Table Formula — native history PARKED（2026-10-18）

官方 `libreoffice-25.8.3.2` 定义 `.uno:InsertFormula` 的 `Formula:string` 参数；VCL formula bar
会 trim ASCII space 并移除至多一个前导 `=`，raw handler 本身不做该规范化。pinned runtime 对空的
ordinary 1×1 cell 发送 body `1+2` 后真实显示 `3`、增加一条 Undo、dirty，并保存
`table:formula="ooow:1+2"`。但一次 Undo 后，保存的 ODF 虽已移除 formula attr，却把计算结果
`3` 保留成普通 cell text，而没有恢复原空单元格。

官方源码把该负例定位到 `SwUndoTableNumFormat::UndoImpl()`：原文本 `m_aStr` 为空时，恢复旧 attr
之后不会擦除当前计算结果。public LOK 只有通用 `postUnoCommand`；Writer command-values/state 不提供
当前公式源码，内部 `SwXCell::setFormula()` 也进入同一 Undo path。因此应用层不能通过 A11y computed
value、额外 Undo、sentinel 或事后清空安全修复，也不能把入口伪装成完整 Edit Formula。invalid formula
仍会成为真实 mutation，表格外同一命令会插入 expression field，receipt 的 `success/wasModified` 也不是
结果 authority。

该 Feature 为 **NOT IMPLEMENTED / PARKED P1**。ignored native evidence：
`.local/insert-formula-preflight-2026-10-18/summary.json`（SHA256
`fc9a45dc9f3156c11e3b9fdb80c611a1f080a1d5add172bfc22a392149072631`）和
`odf-oracle.json`（SHA256
`077b055bf458af53be2e6cdb7288e475f0ad2ce93dc8d5d26efe5eb2966b1f57`）；清单 63/63
哈希通过。待 manifest-bound Core 修复 empty-string Undo，或 public LOK 提供具有正确 history 的原子
current-cell formula API 后，再验证 set→Undo→Redo、dirty、save/reopen、readonly、stale/late/helper。

### Save a Copy — bounded ODT v1（2026-10-18）

应用 source `3e3194dc1b5bcb29f0cde67ef9771315ac3fd52d` 把官方 File 顺序 15、
`style="text"` 的 `.uno:SaveACopy` 连接到 typed `file.saveCopy`；命令身份只用于
Classic 位置，不直接 dispatch raw UNO。实际存储使用 LibreOffice 25.8.3.2
`saveAs(..., "odt", nullptr)` 的 non-owning store-to-copy contract，不更换当前文档
URL/title，不清除 dirty，不改变 edit generation 或 Undo/Redo。

session 与 worker 双层拒绝当前文件、等价路径、symlink 与 hard-link alias；
request/epoch/target 为不变回执身份，stale/late 结果不能认证新 session。timeout、
helper disconnect/crash 与 restart 走 output-state-unknown 和 recovery 边界。可写 dirty 文档
和 readonly 文档的副本均可独立重开；ODF semantic oracle 证明副本内容，
同时原文档身份、dirty 与 history 保持。普通已存在 target 的 overwrite 确认由
public Qt FileDialog 所有。

Feature gate 已通过 Writer Formatting **123/123**、Foundation Safety **23/23**、
Shared Core Smoke **11/11** 及定向 Classic DPR1/DPR2 各 **3/3**；DPR2 使用短
XDG runtime 路径后生成 2880×1800 的实际菜单/选择器截图且零 QML warning。
注册 strong gate 为 **25/26**，唯一失败是未改动、长期 PARKED/HUMAN 的
`classicSaveAsPickerWorkflow()`。exact-source publisher 的 DPR1 为 **147/148**、
682 captures，`classicSaveCopyWorkflow()` PASS，同一 Save As 指纹仍是唯一失败；
raw `DelegateModel::cancel` warning 与首次缺 runtime 的无效 publisher 运行均保留为
negative evidence。严格 publisher 因非零失败未生成可发布 manifest，不宣称远程视觉证据。
排除且仅排除该已登记函数的 exact-source DPR2 为 **147/147**、681 captures、
report 零 QML warning；raw cleanup 的 7 个 engine-destruction pending items 仍作为负证据。

本 v1 仅 ODT。验证后的 TOCTOU/symlink swap、加密/签名/密码文档、
remote/non-ODT target 与 power-loss atomicity 仍 **NOT VERIFIED**。系统 Qt 标准按钮跟随
system locale，在 English application locale 中仍可见中文“保存/取消”，记为既有
P2 mixed-locale 边界，不扩展本保存安全 Feature。文件安全与 copy workflow
bounded machine milestone 已达到 v1 出口；完整 Writer/Classic 继续 **PARTIAL**。

#### Save a Copy DOCX 增量（2026-11-24）

Qt source `9f2fdf50f67745c301e2cbc551bbd30337b43922` 通过同一文件选择器写出普通 DOCX 副本。ODT 和 DOCX 各以已打开文件类型
作为默认，最终采用用户确认的格式和同后缀目标。[固定版保存副本及过滤器选择](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/doc/guisaveas.cxx#L960-L987)
和 [Office Open XML Text](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/filter/source/config/fragments/filters/OOXML_Text.xcu)
确定 Word 2010–365 身份。固定版 Save a Copy 走普通副本保存，原 Save As 仍有独立格式确认。
私有实窗发现英文全称在 Qt 默认选择器里截掉扩展名，因此显示 `Word 2010–365 (*.docx)`。
取消无输出，独立 OOXML 核对未保存内容；后续 Ctrl+S 只写回原 ODT。只读、错误后缀、硬链接、超时与 helper
重启仍有专项。加密、签名、完整历史格式兼容与平台选择器视觉保持 PARTIAL。
首轮四个注册套件保留运行时限、启动等待和 Start Panel 弹窗失败。
同 SHA、同二进制和同超时配置的四套串行诊断完成，唯一剩余失败仍为既有 Save As 预选。
证据 `.local/save-copy-docx-visible-preflight/exact-docx/verification.json`。

### Writer selection Sort — bounded first-key v1（2026-10-19）

应用 source `f67f5065cf0559b02789016de014fe0d667e3ac3` 将官方 Writer 25.8.3.2
`Tools > Sort...`（`.uno:SortDialog`）和 `Table > Sort...`（`.uno:TableSort`）连接到
`writer.sortSelection` / `writer.tableSort`。两个入口使用相同的 typed application API，
但分别要求真实普通文本选区或单层 table selection；raw UNO 不可从 CommandRegistry 绕过。

prepare 阶段在 helper 内捕获 bounded native selection SHA-256/UTF-8 length，并在执行前重验
document epoch、text/table context generation、single-use ticket、A11y paragraph/caret/selection、
readonly、graphic context、redline catalogue 和 selection digest。执行阶段只接受固定版本实际暴露的
`SortDialog` identity/control contract：ascending 使用官方默认，descending 必须先发送 `down1`
change 并观察 native `checked=true` update 后才发送 OK。成功需要 dialog close 及 exact native
Undo `+1` / Redo `0`；safe no-op 恢复原 dirty/history，timeout、malformed/late/helper loss 或不确定
mutation 隔离当前 epoch 并保留未保存状态。

Qt 对话框只呈现官方默认的 first-key alphanumeric、case-insensitive 升序/降序切片，明确标记
Advanced Sort 未实现。原两个 Classic 菜单、mouse/keyboard/Return/Escape、focus restore、
Accessible、readonly disabled、selection invalidation 及 en/zh_CN runtime translation 均有实际
QML workflow。exact-source Logic **67/67**、Table **44/44**、text/table asc/desc ODF **6/6**、
DPR1/DPR2 各 **3/3**、Shared Core Smoke **VERIFIED**；同内容注册 strong gate **25/26**，唯一
失败为既有 `classicSaveAsPickerWorkflow()`（PARKED/HUMAN），新 Sort 在完整 Design Lab PASS。
证据索引 `.local/sort-feature-2026-10-19/exact-f67f506/verification.json`，SHA256
`a4aaa2baff5e1bc1be53c28b161750f7a0e7fe17ce9d8a513ccaa9e1b4662243`。exact-source 完整 DPR1
为 **148/149**、689 captures（唯一失败是已知 Save As picker），qualified DPR2 为
**148/148**、688 captures；两份 report 的 `qmlWarnings` 均为空。

早期 probe 证明 descending 若不等待 native checked 回执会按 ascending 执行，该失败继续保留。
Text-to-Table 后立即复用 transient table geometry 的边界记为 **DEFERRED P2**；稳定重开表格与原
Select Table 路径通过。多 key、numeric/locale/custom separator、保护/复杂上下文与完整官方
Advanced dialog 均 **DEFERRED / NOT RUN**。完整 Writer/Classic 继续 **PARTIAL**。

### Accessibility Check — public LOK contract PARKED（2026-10-19）

官方 `libreoffice-25.8.3.2` 的 Writer command metadata 将 Tools 菜单
`.uno:AccessibilityCheck` 指向 `.uno:SidebarDeck.A11yCheckDeck`。官方
`A11yCheckIssuesPanel` 在 LOK 模式下不自动扫描，只显示 Update；点击后才运行 Writer 自己的
`sw::AccessibilityCheck` 并按 Document、Styles、No Alt、Table、Formatting、Hyperlink 等组呈现问题。
因此 Qt 不能用独立扫描器或 fixture 列表替代这份原生事实来源。

manifest-bound LibreOfficeDev 25.8.3.2 runtime（BuildId
`f48bd21eb74b0791477f054da186b072e103d642`）中，菜单 alias 对可写文档不产生 action；直接 deck
命令仅创建 404×572 `type=child`，receipt 为 `success=false`，没有 JSDialog/issue catalogue，重复
dispatch 仍失败，public `paintWindow` 与 `paintWindowDPI` 都只得到同一空白 PNG。真实
`LoadReadonly=true` 文档不创建 child。可写路径能通过 `.uno:Sidebar` 干净关闭，dirty 与 Undo/Redo
不变；把 document destruction 移入 LOK poll 后生命周期也可干净结束。早期 probe 在 runLoop 返回后
直接销毁带 Sidebar 的 Writer document 曾 SIGSEGV，保留为错误 probe lifecycle 的 negative evidence。

`.uno:AccessibilityCheckOnline` 的官方参数是 `Enable:boolean`，但 typed true 调用未发布它自己的 checked
state，也未发布 `.uno:StateAccessibilityCheck` issue count，相关 command-values 均为空；扫描期间还观察到
多轮 `ModifiedStatus true/false` 瞬态。故手动问题列表与自动计数均为 **NOT IMPLEMENTED / PARKED**，
没有新增虚假入口。ignored verification
`.local/accessibility-check-preflight-2026-10-19/verification.json` SHA256 为
`f5ba5b7b46d0e58c99ba3286b90083097244a74f8a3f639f48db643bf61ba64a`。待 public
25.8-compatible LOK 暴露真实 issue/actions 或非空可访问 deck，并提供可靠 online state/count 后恢复。

### Document Properties Description / Keywords — bounded v1（2026-10-19）

产品 source `c0c10600dd4ce7c796456465a61a36f9e45447c1` 将官方 File > Properties...
`.uno:SetDocumentProperties` 入口连接到 typed read/update/readback API。固定 25.8.3.2 原生
`DocumentPropertiesDialog` 提供 Title、Subject、Keywords、Description 的当前值；Qt 对话框只编辑已验证
参数契约的 Keywords 与 Description，并明确保留 Title/Subject 为 LibreOffice-only。原始官方命令身份、
菜单顺序与 reference data 未改写，raw `.uno:SetDocumentProperties` / `.uno:Comments` / `.uno:Keywords`
不能绕过 typed guard。

真实 Writer workflow 已验证 Keywords/Description 写入、Title/Subject 不变、dirty、保存重开、ODF
`dc:description` 与重复 `meta:keyword`、readonly 查看/拒绝写入、stale/late、helper kill/restart 和 pending
期间保存拒绝。原 Classic mouse/keyboard/Ctrl+Enter/focus/Accessible、English/zh_CN 热切换以及 DPR1/DPR2
实际截图各 **3/3**；report 零 QML warning。内容等同 strong gate 的 25 个非 Design Lab suite 全通过；
exact-source 完整 DPR2 Design Lab 又完成 **150/151**、696 captures，唯一失败仍是已登记的 Save As picker，
report 零 QML warning。完整原生 tabs/custom properties、
Title/Subject 写入与 pixel parity 为 **PARTIAL / PARKED / NOT RUN**，本 v1 不代表完整 Properties。

#### Document Properties Title / Subject 增量

[固定 Writer 的 Description 页](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/uiconfig/ui/descriptioninfopage.ui)
和 [原生字段存储](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/dialog/dinfdlg.cxx)
确定了 Title/Subject 和既有 Keywords/Description 的顺序与写入职责。Qt source `766b3fa41144080f18afcf5ef17d9a2473aaf142` 在同一原生弹窗
核对四项现值及控件身份，编辑后一次确认，再重开读回。隔离生产的实际鼠标、Tab／Ctrl+Enter 及 Esc 均已验证。
独立 ODT 确认只改标题和主题，说明、关键字及正文保留。文件名与 editable URL 由原会话管理。
原生只读弹窗仍可报告 enabled，应用继续在会话及 helper 查询两道边界拒绝写入。保留无草稿回声与只读启动选项
不足两项负证据。完整原生页签和主观视觉继续 PARTIAL，例行复核延期。
证据 `.local/document-metadata-title-visible-preflight/exact-metadata/verification.json`。

实验分支 5e4dbc2 复核现有入口。手键 `a,b,a` 后保存，25.8.3.2 测试副本与 26.8 P 的
ODT 均保留顺序和重复项。仅调整分隔空格不产生编辑。见[差分证据](../runtime-contract.md#m1-12-writer-document-properties)。
未扩大属性页范围，未替换 Phase 1 验收。

### Direct EPUB export — bounded v1（2026-10-19）

产品 source `6adbeb24800f4927706184bff41960978f142c17` 将官方 File > Export As > EPUB
中 `.uno:ExportDirectToEPUB` 的直接导出身份连接到 typed `DocumentSession.exportEpub`；官方 Standard
toolbar 中同一条目继续按 XML 的 `visible=false` 保持隐藏，带选项的 `.uno:ExportToEPUB` 继续 disabled。
固定上游 tag `libreoffice-25.8.3.2`（source `8ca8d55c161d602844f5428fa4b58097424e324e`）和
manifest-bound runtime 25.8.3.2（revision `f48bd21eb74b0791477f054da186b072e103d642`）共同证明
`EPUB` filter、`application/epub+zip`、EPUB3/reflowable 默认和两个官方命令身份；Qt 没有猜测高级选项参数。

真实 Writer workflow 已验证可写／readonly 直接导出、覆盖与取消、current-file/符号链接/硬链接别名拒绝、
epoch/type/ticket 隔离、late result、timeout、helper kill/restart，以及导出前后 current URL/title、dirty、
edit generation、Undo/Redo 与 Save acknowledgement 不变。输出必须通过实际 ZIP package oracle：首个且不压缩的
`mimetype`、`META-INF/container.xml`、EPUB 3 OPF 和 XHTML 内容；随后独立 ODT 保存重开也通过。原 Classic
menu/palette 的 mouse/keyboard/focus/Accessible、English/zh_CN、picker cancel/overwrite 与运行时通知均由
实际 QML 场景覆盖。raw EPUB UNO 不能绕过 typed API。

exact-source 私有 Wayland/DBus/Fcitx strong gate 中 25 个非 Design Lab suite 全部通过，完整注册结果
**25/26**，唯一失败仍是已登记的 Qt Quick Save As picker；共享桌面原始运行同时保留该失败和两条被私有会话
排除为桌面污染的 IME 负证据。DPR1/DPR2 qualified 矩阵结果见 STATE 和 ignored
`.local/epub-export-preflight-2026-10-19/`。高级 EPUB options、任意 reader/layout fidelity、输出路径 TOCTOU、
远程目标、加密/签名与 power-loss atomicity 继续 **PARTIAL / NOT VERIFIED**；本 v1 不代表完整导出或完整 Writer。

### Guarded HTML export — bounded v1（2026-10-20）

产品 source `37354bddb95375fa022ff8eed3ed4c2a7b7ee1e6` 保留官方 File 菜单 order 22 的
`.uno:ExportTo` / `Export...` 入口和标签，但 Qt picker 明确只提供 HTML；没有把该有界实现冒充
LibreOffice 通用 Export dialog。typed `DocumentSession.exportHtml` 使用 Writer `html` filter，保持当前
editable URL/title/source bytes，支持 writable clean/dirty 与 readonly 文档，并由真实输出验证中英文正文。
session/helper 双层 target guard 拒绝 current path、hardlink、symlink、错误 suffix 与未验证 alias；raw
`.uno:ExportTo` 不能绕过 epoch/request/type、exclusive operation、timeout、close 与 recovery fence。

真实 preflight 暴露一个不能隐藏的 Core 语义：dirty 文档 HTML `storeToURL` 会改写 native modified
baseline。Undo 能恢复原正文但仍 dirty；若无应用保护，Redo 恢复未保存正文后 Core 可能回报 false-clean。
产品现在只在 dirty HTML export 成功后撤销 clean-history boundary 信任，继续允许 Undo/Redo，但在一次真实
Save 前保守保持 dirty/unknown。没有发送猜测的 `.uno:Modified`，也没有清除用户未保存状态。

应用 source `37354bd`、validation source `de32c47` 的 Foundation HTML/worker identity **2/2**（含 test-owned
helper 强杀、quarantine、重启与恢复后导出）、Formatting 相邻独占操作 **8/8**、DPR1/DPR2
Classic workflow 各 **3/3** 且各 5 张截图、Shared Core Smoke **11/11**。registered CTest **29/30**，唯一
失败为既有 Qt Quick Save As post-Ready picker；其余 Foundation、Logic、Formatting、Architecture、隔离
native Fcitx、A11y 与 compiled smoke 全部通过。ignored evidence 索引：
`.local/html-export-feature-2026-10-20/verification.json`（SHA256
`f4c33d2983f1ce496f39ac831e2a8c0530ae6d5a165bdf0b16eee228a782c7b4`）。advanced filters、外链资源
打包、任意 web fidelity、remote/加密/签名、TOCTOU 与 power-loss atomicity 继续 **PARTIAL / NOT VERIFIED**。

### Generic Export format picker — bounded v1（2026-11-18）

产品 source `eb3891c` 把上一节遗留的 HTML-only presentation 修正为一个有界通用导出 picker；运行时
修复 source `cd904be` 又在真实 QML 加载发现 `FileDialog.width` 不是 Qt 6.11 公共属性后移除该定制，保留
首次启动失败负证据。固定 tag `libreoffice-25.8.3.2` 的 `sfx2/source/doc/guisaveas.cxx` 证明
`.uno:ExportTo` 使用 `EXPORT_REQUESTED`、`FileDialogFlags::Export` 与 export-only filter list，而不是
HTML 专用入口。当前 picker 只列出已有 typed/backend 证据的 PDF 与 EPUB；Markdown 尚无产品 backend，
diagnostic XML 不属于普通用户格式，HTML typed backend 继续保留但不再冒充官方 generic Export。

真实 Classic File > Export... mouse entry、直接 Registry trigger、cancel/focus、dirty PDF、readonly EPUB、
epoch 关闭旧 picker、filter/suffix 绑定、English/zh_CN title/filter/accept button 与 Accessible name 均在
exact source `cd904be` 验证。DPR1/DPR2 各 **3/3 PASS**、各六张 1440×900 / 2880×1800 PNG；PDF `%PDF`
和 EPUB `PK` 独立文件 oracle 通过，current document identity、dirty/history 与 readonly source bytes 不变；
Shared Core Smoke **11/11 PASS**。首次 exact DPR1 因无效 public property 在 QML load 失败，修复后才通过，
该失败不因终态 PASS 被删除。Qt fallback 的英文长 filter 截断、English app 下系统位置/Cancel 文本仍随宿主
Qt locale、完整 export filter catalogue/options、selection-only export 与 Human/Reviewer fidelity 继续
**PARTIAL / DEFERRED / REVIEW_DEFERRED**；本 v1 不代表完整 LibreOffice Export dialog。

后续完整组合在相同 stem 的 PDF 与 EPUB 已存在时暴露覆盖目标错误：Qt 确认的是 PDF，
应用的通用导出回调曾把后缀改为 EPUB。`bd0e23c` 将 Qt 已确认的 URL 原样交给现有
typed export，文件后缀与所选格式不匹配时由 session 拒绝。最终 DPR1/DPR2 组合通过真实
覆盖提示验证了两个受控文件的字节均未修改、错误可见、合法 EPUB 导出仍成功，以及随后字体
测试不再被该提示遮挡。前序失败截图保存在
`.local/paste-special-focus-61d15a6/generic-export-negative/`。

`bd0e23c` 的组合截图报告在两种 DPR 均无运行时 binding warning。DPR2 组合与 DPR1 完整
Design Lab 结束时，原始日志仍有历史见过的 Qt engine destruction pending-item 警告，截图报告未覆盖
销毁阶段。原始日志保留在 `.local/classic-safety-bd0e23c/` 及对应隔离 launcher 记录中。

### Export as PDF — bounded All/physical Pages（2026-11-18）

`f8cc2ca` 连接原 Classic File > Export As > Export as PDF。原 PDF Options 的 Range 组提供
All 与 Pages。All 延续默认过滤器。Pages 用当前物理页数校验完整输入，支持单页、逗号列表与页段，
保留原有顺序及重复页。选择页码后仍由 Qt 文件对话框确认输出目标，已有文件身份和非拥有型导出保护
适用于两个入口。菜单、范围控件及中文标签来自同一固定版本。
[官方 PDF General 布局](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/filter/uiconfig/ui/pdfgeneralpage.ui)
[官方中文译名](https://github.com/LibreOffice/translations/blob/libreoffice-25.8.3.2/source/zh-CN/filter/messages.po)

固定 runtime 的默认过滤器会省略自动空白页，导致右页章节文档的第 2 页和第 3 页错位。Pages 使用
经验证的 `PageRange` 与 `IsSkipEmptyPages=false`。独立 PDF 解析确认第 2 页为空白，第 3 页包含
右页章节。相邻测试检查越界、错误语法、页数或 epoch 变化、已存在目标的字节、只读源和 Undo/Redo。
[官方 PDF 过滤器](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/filter/source/pdf/pdfexport.cxx)

exact DPR1/DPR2 的菜单、英文非法输入、键盘取消、中文 Accessible 名称与只读实导出各 **5/5**，
各 20 PNG。Shared Core Smoke **11/11**。完整 DPR1 Design Lab **221/222**，另有预期独立 Wayland
skip，946 PNG。唯一失败指纹为已知 Save As picker，原日志保留历史同类 Qt engine teardown 警告。
exact 非 native 注册 CTest **36/37**。选区导出、PDF/A、签名、高级选项和产品视觉验收继续
**PARTIAL**。本地证据索引为 `.local/classic-pdf-range-candidate/verification.json`。

#### Images 压缩选项增量（2026-11-24）

Qt source `b3791ecc7f95418be8ec844d5c899c3c9cf07c35` 复用上方固定版 Images 区域的选项顺序，只向 typed 导出路径传布尔
`UseLosslessCompression`。私有生产实际通过原 Classic 菜单和文件选择器导出；独立解码确认
无损 PDF 的 192×128 RGB 图像与原图逐像素一致。Foundation 核验 JPEG 区别、单页组合、只读、
未保存源及原生历史。Esc 不创建文件，源 ODT 字节和当前文档身份保留。
直接及通用导出继续使用默认过滤器。质量、重采样和其他高级设置保持 PARTIAL，Selection 单独 PARKED。
准确提交的两档专项各 2/2，已授权注册项 37/38，唯一失败仍是 Qt Quick Save As 预选。
本地证据 `.local/pdf-lossless-visible-preflight/exact-lossless/verification.json`。

#### JPEG 质量增量（2026-11-24）

Qt source `794ff35fb73c6ee8c5cb1f0adf62c4e7b7f76676` 在同一 Images 区域接通固定版 [JPEG 质量输入](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/filter/uiconfig/ui/pdfgeneralpage.ui#L5-L10)。
接受 1–100，初始 90，仅在 JPEG 模式显式传入 `Quality:long`。官方源字符串和简中来源随现有 Qt
翻译目录发布。私有生产窗口用鼠标及键盘实际取消并导出两档，嵌入 JPEG 分别为 834 和 29665 字节，
产物独立解码误差下降，原始 ODT 未写入。Foundation 验证只读、未保存和页范围组合，DPR1/
DPR2 核对对话框状态和键盘输入，首版 390 px 触屏密度的裁剪失败留存。首次授权注册 36/38，Save a Copy 在恢复时超限。
保持断言的双版本及完整 Foundation 诊断通过，合计 37/38。
尚未闭合的回归仍是既有的 Qt Quick Save As 预选。当前设置按次生效。持久偏好、降采样和高级选项仍为 PARTIAL。
本地证据 `.local/pdf-jpeg-quality-visible-preflight/exact-quality/verification.json`。

#### 图像分辨率增量（2026-11-24）

Qt source `cecb101338a42b0925d1306d9ab96473422de426` 在同一 Images 区域加入固定版降采样开关和可编辑下拉框。
默认启用 300 DPI，预设为 75／150／300／600／1200 DPI。单次自定义输入限于 75–1200，
越界会显示提示并禁止导出。与 JPEG 质量及无损选择独立。
生产鼠标及键盘实测关闭后维持 192×128，240 DPI 时解码为 56×38，
两份 PDF 为 32,716 和 19,722 字节。原始 ODT 字节保持，取消不写出。物理页、只读、
无损和原生状态在 Foundation 验证。DPR1/2 各 2/2、授权注册 37/38，
唯一失败是已知 Save As 预选。前次降采样预检的候选补全误判和独立探针链接失败保留。
索引 `.local/pdf-image-resolution-visible-preflight/exact-resolution/verification.json`。
[固定版控件与数值建议](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/filter/uiconfig/ui/pdfgeneralpage.ui#L277-L326)。

#### 导出后查看增量（2026-11-24）

Qt source `9b8753cd10cd2982af29b294d8a5cc8f2da0b1ff` 接通 Range 下方的「导出后查看 PDF」。
固定版由宿主存储流程发起系统打开，LOK 路径交由前端处理。本实现默认关闭，
只在显式勾选且当前 PDF 导出成功后向系统发送一次该本地目标。
原生产菜单走查验证取消无产物，默认关的导出不会启动测试阅读器，开启后
私有默认阅读器只收到 `viewed.pdf` 一次，SHA256 与实际文件一致，原 ODT 不变。
只读、重入、过期、取消和 helper 故障均有对应验证，两档 DPR 各 2/2。
授权注册 37/38，唯一失败是已知 Qt Quick Save As 预选。
首轮关联配置使平台接受请求但进程未收到文件，作为负证据保留。
测试阅读器证明实际文件接收，阅读器渲染、持久偏好与桌面打印预览仍独立。
本地索引 `.local/pdf-view-after-export-visible-preflight/exact-viewer/verification.json`。
[固定版存储及打开文件路径](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/doc/guisaveas.cxx#L1771-L1788)。

### File > Reload typed contract preflight（2026-10-19）

官方 `libreoffice-25.8.3.2` 的 `SfxViewFrame::ExecReload_Impl` 对 API request 不显示 dirty discard
prompt，并在内部清除 modified、创建新 `SfxObjectShell`、执行 load 后替换所有 views。public LOK 没有为这次
document replacement 提供 wrapper invalidation、identity、dirty ownership、失败回滚与 completion contract。
manifest-bound runtime 的 dirty raw `.uno:Reload` 调用没有 command receipt；session 表面仍是同一 epoch 且
`ready=true`，但随后 selection 与 save 均无回复。另一个受控 probe 在磁盘文件被故意破坏后再次 load 同一 URL，
仍得到缓存中的相同内容，因此不能把第二个 `documentLoad()` 冒充从磁盘 Reload。

产品 source `d0f69374474190b90535a32af5ef6196f186a039` 只加入 fail-closed boundary：
`DocumentSession` 与 worker 均在发送前拒绝 raw `.uno:Reload`，拒绝前后 current document、epoch、helper PID、
dirty/history 不变，selection、保存及 shutdown 仍可继续。targeted guard **3/3**；registered CTest
**27/28**，Writer Formatting、Foundation Safety、Architecture Runtime 与 isolated native Fcitx 均通过；
唯一失败是长期独立的 Save As picker。ignored verification SHA256 为
`ed5d74dbf0710767e1bc5f88630a0a25fa1204a62ca19cd9cd7ec24c377d1eb2`。Reload 入口继续
**NOT IMPLEMENTED / PARKED**；获得受支持且可确认的 replacement lifecycle 前，不使用 raw UNO、同 URL
load、fixture 或临时 URL identity trick 伪造功能。

### Edit > Repeat typed contract preflight（2026-10-19）

官方 `libreoffice-25.8.3.2` 的 `SfxViewFrame::StateHistory_Impl` 只有在当前 view shell 提供
`RepeatTarget`、Undo manager 有 repeat action 且 `CanRepeat()` 成立时才发布 Repeat，状态文字还包含实际
action comment；命令本身无参数且在 readonly 文档不可用。manifest-bound runtime 在 clean/no-history 和
键入单个 `R` 后均未发布 `.uno:Repeat` state。raw Repeat 在后一个场景真实把正文变为两个 `R`，但 receipt
仍为 `success=false`；一次 Undo 又只撤销第二个 `R`。因此不能从 raw receipt、Undo 可用性、Undo label 或
固定菜单文字推断 Repeat target。

产品 source `b3f18b8ed6c43a1de065aed9ea52bd201f6614a5` 只增加 fail-closed boundary：
`DocumentSession` 与 worker 在 native mutation 前拒绝 raw `.uno:Repeat`，原 Classic entry 继续 disabled，
没有伪造 typed API。targeted **3/3**、Writer Formatting **126/126**、Foundation Safety **26/26**；注册
CTest **27/28** 的唯一失败为既有 Save As picker。visual validation 因无 QML/layout/resource 改动
**NOT RUN**。ignored verification SHA256 为
`c7855553403c67bc88f68187e59d8c367468299c3275f12384403652d0957a8b`。Repeat 为
**NOT IMPLEMENTED / PARKED**；待 public LOK 暴露可刷新、target-specific 的 availability/state 以及可独立
确认的 mutation/history/readonly 契约后恢复。

### File > Recent Documents — bounded application v1（2026-10-19）

source `337a130` 保留官方 `.uno:RecentFileList` 菜单身份与顺序，但由 LibreOffice Modern 自己的
`RecentDocuments` model 管理 local-file MRU，而不读取或修改用户真实 LibreOffice profile。canonical identity、
重复打开置顶、持久化上限、进程重启、missing file disabled、readonly reopen、dirty-open protection、
clear-history、mouse/keyboard/focus/Accessible 与 synthetic-path privacy 已由 model、safety 和实际 QML
workflow 覆盖；source `297f3ed` 使有内容和空列表子菜单按条目收敛高度。两笔产品提交随后在
`f5ada16` exact-source registered CTest **29/30** 中通过，唯一失败仍为长期独立的 Save As picker。

该 v1 不同步 LibreOffice 或云端 recent lists，不追踪已移动文件的新身份，也不把私人绝对路径发布到
evidence。`.uno:RecentFileList` raw dispatch 不是 application history 的权威来源。

#### 从起始页移除一个最近项（2026-11-21）

签名归档的 LibreOffice 25.8.3.2 KF6 在鼠标停留历史卡片时显示右上角叉号。实际点击后卡片消失，
文件仍在且字节一致。旧 Qt 的现有列表没有该动作。`7f0fbf5` 在悬停和列表焦点时显示本行移除操作；
键盘 Delete 操作选中行。使用已保存的本地 URL 身份修改独立历史，重启后保留结果。模型验证同名不同路径、
未找到／失踪条目与失败写入，其他记录及文件不变。按钮中英文无障碍名称使用 Qt 目录。

最终 source `773e905` 验证末项移除时焦点回 Open File，原 Tab 切换警告留档。DPR1/DPR2
专项各 **3/3**、模型 **6/6**、Shared Core **5/5**、私有生产 **2/2**。
相邻原起始页 DPR1 断言通过，旧 teardown warning 在退出时再次出现，该跑次保持 **FAIL / REVIEW_PENDING**。
DPR2 及单独生产打开、取消、重开和新建通过。完整 CTest 与 native Fcitx **NOT RUN**。
原缩略图、置顶和完整起始页视觉仍 **PARTIAL**。精确证据 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-recent-remove-773e905/verification.json`。

### Insert > More Breaks > Line Break — bounded v1（2026-10-19）

官方 `libreoffice-25.8.3.2` 的 Writer menu/command/accelerator 资源将该入口定义为
`.uno:InsertLinebreak`、`Insert Manual Row Break` 和 `Shift+Return`，Writer handler 最终调用
`SwWrtShell::InsertLineBreak()`。当前 Qt 连接保留这个官方命令身份和 `Insert > More Breaks`
层次，并通过 typed argument-free API 限制在当前 epoch 的可写、折叠 ordinary text cursor。raw 参数、
stale epoch、选区、readonly 和重复 pending 均在 native mutation 前拒绝。

manifest-bound Writer 25.8.3.2 不发布 `.uno:InsertLinebreak` state callback，而且
`postUnoCommand(..., notifyWhenFinished=true)` 不完成该命令的 notification。实现没有伪造 enabled state，
而是在发送前使用 native ReadOnly 查询与精确 A11y paragraph/caret/selection 二次校验，再以 Undo `+1`、
Redo `0`、caret `+1` 和 paragraph snapshot 变化作为成功后置条件。早期 state-callback 和
command-notification timeout 失败继续保留为 negative evidence。

真实 Writer 工作流已验证插入、Undo/Redo、dirty、save/reopen、helper kill/restart，并用 ODT
`text:line-break` oracle 确认 baseline/undo 为 0、applied/redo/reopened 为 1，同时段落文字保持不变。
原 Classic mouse、Return、Shift+Return、focus、Accessible 和 readonly disabled/non-mutation 已由实际
QML 路径覆盖。selection replacement、table/protected/complex contexts 与完整 Manual Break dialog
均为 **DEFERRED / PARTIAL**；Column Break 已由下方独立有界工作流覆盖。
产品 source `54e349838af1cf8dba8edcc9a5b673f97dfa145e`；exact-source Formatting targeted 与
DPR1/DPR2 Classic 均 **5/5**，完整 Formatting **126/126**，完整 Design Lab **155/156**
仅保留既有 Save As picker 失败。ignored verification 索引见 STATE。

### Insert > More Breaks > Column Break — bounded v1（2026-10-19）

官方 `libreoffice-25.8.3.2` 的 Writer menu/accelerator/handler 将该入口定义为
`.uno:InsertColumnBreak`、`Insert Column Break`、`Ctrl+Shift+Return`，最终调用
`SwWrtShell::InsertColumnBreak()`。当前 Qt 在原 `Insert > More Breaks` 第二项、命令面板和官方快捷键
复用同一个 typed argument-free command；raw 参数、stale epoch、readonly、非折叠 selection、重复 pending
和不匹配的 paragraph/caret context 均在 native mutation 前拒绝。

manifest-bound Writer 25.8.3.2 会发布 enabled state，但其 command receipt 在真实修改后仍报告
`success=false` / `wasModified=false`，Undo/Redo receipt 也可能为 false。应用没有把回执名称当作事实，
而是以发送前后的 native history `Undo +1 / Redo 0`、相同 selection identity 和当前 epoch/context
共同确认完成；实际保存的 ODF 再作为独立 oracle：baseline/undo 没有
`fo:break-before="column"`，applied/redo/reopened 精确出现一个 column break，正文保持不变。

真实 Writer 与原 Classic UI 已覆盖 mouse、Return、`Ctrl+Shift+Return`、focus、Accessible、readonly、
Undo/Redo、dirty、save/reopen、stale/late、helper disconnect/restart。产品 source
`1b1640ed28ced4efa8f33a99ee866544d0d5b099` 的 exact-source Formatting 专项 **6/6**，
DPR1/DPR2 Classic 各 **5/5**、各 9 张 PNG 且 report 零 QML warning；完整 Formatting
**129/129**，Shared Core Smoke **11/11**。注册 strong gate **29/30** 的唯一失败仍是未改动、已登记的
Save As picker；其余 29 suite（含 isolated native Fcitx）全部通过。selection replacement、table、
protected/complex contexts 与带 page style/number options 的完整 Manual Break dialog 继续
**PARTIAL**，没有把普通正文切片扩大为完整分页系统；下方 bounded dialog v1 只组合已验证的三种
argument-free break，未实现高级分页参数。

### Insert > More Breaks > Manual Break... — bounded dialog v1（2026-11-17）

官方 Writer 25.8.3.2 的 `sw/uiconfig/swriter/ui/insertbreak.ui` 定义了 `Insert Break` 对话框：
`Line break`、`Column break`、默认的 `Page break`，以及 Restart Location、Page Style、Change page
number、Help、OK、Cancel。产品 source
`7e0d36c49bfa3bf66abcd70b7aedabe1b96b95de` 在原 `Insert > More Breaks > Manual Break...`
位置连接该结构；三种可用类型只分发既有 `writer.lineBreak`、`writer.columnBreak`、
`writer.pageBreak` typed API，不 raw dispatch `.uno:InsertBreak`，不改变 Registry/UNO identity。

当前 v1 覆盖 mouse、Return、Space/Tab、焦点归还、Accessible name/disabled state、English/zh_CN、
readonly 禁用、document epoch 变化时取消，以及三种真实 mutation 的 Undo/Redo、dirty、save/reopen。
分页符 Undo 延续既有 typed contract：Core 报 clean 后应用仍保守保留未确认 dirty 哨兵；测试明确验证
该 `dirtyStateUnknown` 边界，而没有把安全保护伪造成 false-clean。DPR1/DPR2 专项各 **3/3 PASS**，
Shared Core Smoke **11/11 PASS**；截图来自 private offscreen production QML，未启动 compositor 或
Fcitx，QML warning 为零，已知 helper `libcurl` 与单次 engine-destruction resource warning 保留。

Restart Location、Page Style、Change page number 和 Help 在 v1 中保持可见但 disabled，并带
`Not implemented` Accessible description；未验证参数不会被猜测或发送。selection/table/protected/
complex context、官方 toolkit 的完整像素一致性与高级分页参数继续 **PARTIAL / DEFERRED**；完整
Classic / Writer 不因该对话框闭合而升级。

### Format > Columns... — bounded current-page-style v1（2026-11-17）

固定 Writer 25.8.3.2 的 `menubar.xml` 将 `.uno:FormatColumns` 放在 Format order 18；同版本
`ColumnDialog` 在普通折叠正文光标处提供 `colsnf`、`applytolb` 与 `autowidth`。产品 source
`9571ac25ddee9f226ec120db7c885334163852ee` 只接受一个 native apply target、自动宽度和 1–3 栏，
并把原 Classic `Columns...` 入口连接到 typed Qt dialog。selected text、section、frame、多 target、
手动 width/spacing 与更高栏数不会被猜测，raw `.uno:FormatColumns` 在 session 层明确拒绝。

worker transaction 以 document epoch、request/intent、native paragraph/caret/selection、Undo/Redo 和
dialog reopen readback 共同确认结果；native `colsnf` 在栏数变化后动态改变 maximum，值比较因此只比较
稳定语义，同时仍分别校验每次 native range。真实 workflow 证明 ODF 页布局为 **1→2→1→2**（应用、
Undo、Redo、保存重开），并覆盖 dirty、readonly、selected-text fail-closed、stale ticket/context、save
fence、helper kill/restart。生产 QML 覆盖 mouse、keyboard、focus、Accessible、English/zh_CN 与
DPR1/DPR2；两种 DPR 各 **3/3 PASS**、各 3 张 PNG、`qmlWarnings=[]`。Writer domain exact-source
**17/17 PASS**，官方 reference **5/5 PASS**。

这些 GUI/Writer PASS 来自提交前同一 working tree 的 test-owned private offscreen bus/XDG/HOME/profile，
没有 compositor 或 Fcitx，且 owned processes 全部清理。提交后的 exact-source Shared Core Smoke 因当前
active-host per-run Human authorization gate 在创建任何 owned process 前拒绝，故本 checkpoint 明确为
**NOT RUN / HUMAN-GATED**，不继承 Manual Break 的 11/11。完整 Columns 对话框、任意 page style、复杂
context 与 cross-toolkit visual parity 继续 **PARTIAL / REVIEW_PENDING**；完整 Classic / Writer 状态不变。

### Insert > Formatting Mark > Non-breaking Space — bounded v1（2026-10-20）

官方 Writer 25.8.3.2 menu/accelerator/source 将该入口定义为
`.uno:InsertNonBreakingSpace`、`Insert No-break Space`、`Ctrl+Shift+Space`，Writer 最终插入
U+00A0。当前 Qt 保留原 `Insert > Formatting Mark` 第一项、命令面板与快捷键身份，并用 typed
argument-free API 限制为当前 epoch 的可写、折叠 ordinary text cursor；raw 参数、stale text/caret、
selection、readonly 与重复 pending 在 mutation 前拒绝。

pinned runtime 不发布该命令 state，raw Core receipt 即使真实修改也报告
`success=false` / `wasModified=false`。应用因此不采信回执，而是在发送前核对 native ReadOnly 与 A11y
paragraph/caret/selection，发送后要求 Undo `+1`、Redo `0`、selection 不变、caret `+1` 与 paragraph
变化；之后才生成一次 typed success。真实 ODF oracle 进一步确认 baseline/undo 含 0 个 U+00A0，
applied/redo/reopened 精确含 1 个，移除该字符后正文段落保持完全一致。

产品 source `4769f6a8299c46049df1d118b0a705290465aca0` 已覆盖 dirty、Undo/Redo、save/reopen、
readonly、stale/duplicate、helper kill/restart、原 Classic mouse/Return/`Ctrl+Shift+Space`、focus 与
Accessible。exact-source Formatting **132/132**、Shared Core Smoke **11/11**、DPR1/DPR2 各
**5/5** 且各 9 张 PNG；完整 DPR1 **161/162、731 captures**，唯一失败为已知 Save As picker，
仅排除该项的完整 DPR2 **161/161、730 captures**。两份 report 的 `qmlWarnings` 为空；文本日志中既有
`DelegateModel::cancel` / cleanup engine-destruction warnings 继续保留为负证据。selection replacement、
table/protected/complex contexts 继续
**DEFERRED**；Non-breaking Hyphen、Soft Hyphen 等同菜单项必须独立验证，不由本工作流推定完成。

### Insert > Formatting Mark > Non-breaking Hyphen — bounded v1（2026-10-20）

官方 Writer 25.8.3.2 menu/accelerator/source 将该入口定义为 `.uno:InsertHardHyphen`、
`Insert Non-breaking Hyphen`、`Ctrl+Shift+Minus`，Writer 最终插入 U+2011。当前 Qt 保留原
`Insert > Formatting Mark` 第二项、命令面板与 `Ctrl+Shift+-` 身份，并使用 typed argument-free API；
raw 参数、stale text/caret/epoch、selection replacement、readonly 与重复 pending 在 native mutation 前拒绝。

pinned runtime 不发布该命令 state，raw receipt 即使真实修改也报告
`success=false` / `wasModified=false`。应用只在 native Undo 增加、Redo 清空、selection identity 保持、
caret 前进且 paragraph 变化后确认完成。LibreOffice A11y 会把 U+2011 归一化显示为普通 `-`，因此它只
用于 context/caret 后置条件；精确字符身份由保存后的 ODF oracle 验证：baseline/undo 含 0 个 U+2011，
applied/redo/reopened 精确含 1 个。

产品 source `d5807bd88a8816056cd2f8dac9b3b8aaccb5c2a2` 的 exact-source Formatting **135/135**、
Shared Core Smoke **11/11**、Classic targeted **5/5**（9 张 PNG、零 report QML warning）、shortcut
registry **3/3**。registered strong gate **29/30**、完整 Design Lab **164/165**，唯一失败仍是既有
Save As picker；exact-source DPR2 排除且仅排除该项后 **164/164、739 captures**，report 零 QML
warning，isolated native Fcitx 与其余 suite 均通过且宿主 observation 不变。targeted teardown 的
1 个 incubation warning、DPR2 的两个 `DelegateModel::cancel` / cleanup 16-item warning 与首次漏传
runtime 的初始化失败继续保留。selection replacement、
table/protected/complex contexts 为 **DEFERRED**；Soft Hyphen 与其余标记仍需独立契约。

### Insert > Formatting Mark > Soft Hyphen — bounded v1（2026-10-20）

官方 Writer 25.8.3.2 menu/accelerator/source 将第三项定义为 `.uno:InsertSoftHyphen`、
`Insert Soft Hyphen`、`Ctrl+Minus`，最终插入 U+00AD。Qt 保留官方菜单顺序、命令面板与 `Ctrl+-`，
typed argument-free API 只允许当前 epoch 的可写、折叠 ordinary text cursor；raw 参数、stale
text/caret/epoch、selection replacement、readonly 与重复 pending 均在 native mutation 前拒绝。

pinned runtime 不发布该命令 state，raw receipt 对真实 mutation 仍报告
`success=false` / `wasModified=false`。应用要求 Undo 增加、Redo 清空、selection identity 保持、caret
前进且 paragraph 变化后才确认完成。A11y 将 U+00AD 归一化显示为普通 `-`，因此只用于 context/caret
后置条件；保存后的 ODF oracle 独立确认 baseline/undo 含 0 个 U+00AD，applied/redo/reopened 精确含 1 个。

产品 source `ad169bc08e1aaa6470b5d4d536b69ae9148428ac` 的 exact-source Formatting **138/138**、
Soft Hyphen targeted **5/5**、shortcut registry **3/3**。registered strong gate **29/30** 的唯一失败仍是
既有 Save As picker；排除且仅排除该项的完整 DPR1 **167/167、748 captures**，exact DPR2 Soft Hyphen
**5/5、9 captures**，两份 report 均为零 QML warning。isolated native Fcitx 与其余 suite 通过；DPR1
teardown 的 11-item cleanup warning、首次漏传 `LM_TEST_DOCUMENT` 的初始化失败和 raw false receipt
继续保留。selection replacement、table/protected/complex contexts 为 **DEFERRED**；Narrow No-break
Space、Zero-width Space、Word Joiner、LTR Mark 与 RTL Mark 保持 **PLANNED**，不由前三项推定完成。

## Font-size step commands — 2026-10-20

Official Writer 25.8.3.2 defines `.uno:Grow` and `.uno:Shrink` as argument-free
commands. Its text shell applies a 2 point step, clamps to 2–999.9 points and
disables a direction when the current uniform value, or any value in a mixed
selection, is already at that bound. The pinned LOK runtime does not emit
enabled callbacks for these two commands; its `FontHeight=0` mixed-state value
does not disclose the individual sizes needed to reproduce the official bound
check safely.

The Qt registry now connects the original Format > Text `Increase` / `Decrease`
rows to typed session actions. A matching document epoch and text-context
generation, writable ordinary text context, observed uniform `FontHeight`,
directional bounds and a single pending mutation are required before dispatch.
Completion requires both the expected native FontHeight state and a successful
command receipt. Stale context, raw arguments, read-only documents, mixed
selection, boundary no-ops and helper failure fail closed; dirty/history remain
protected. Real tests cover mouse and Return activation, focus and Accessible
state, Undo/Redo, save/reopen, readonly and helper restart. The official hidden
Formatting-toolbar entries stay hidden; no extra toolbar button was invented.

Mixed-size stepping remains **DEFERRED** until a public state contract exposes
the per-segment boundary information. This bounded uniform selection/caret v1
does not claim complete character formatting or complete Classic parity.

### Tools > Update > Fields — bounded v1（2026-10-20）

LibreOffice Writer 25.8.3.2 的 `WriterCommands.xcu` 将 `.uno:UpdateFields` 标为 `Fields`，
`Accelerators.xcu` 将 Writer 的 `F9` 绑定到同一命令；`swriter.sdi` 定义无参数
`SfxVoidItem UpdateFields`，`basesh.cxx` 最终调用 `SwViewShell::UpdateFields(true)`。当前 Qt 保留原
`Tools > Update > Fields` 位置、F9、命令面板和官方标签，并只通过 typed argument-free API 分发；
generic raw `.uno:UpdateFields` 及带参数调用均拒绝。

工作流只允许当前 epoch 的可写文档，并要求可靠 native Undo/Redo history、无 recovery/save/export 或
其它独占操作。selection invalidation、重复 pending、stale/late result、timeout、helper disconnect/restart
均 fail closed；readonly 前置不产生 dirty/history，成功后的 dirty 由 native ModifiedStatus 回调持有。
pinned runtime 对真实更新仍返回 `success=false`，所以布尔 receipt 不是完成证据。受控 fixture 使用
range bookmark：bookmark source 从 `Old target` 变为 `NewTarget` 后，F9 将缓存 reference 从
`Old target` 更新为 `NewTarget`，Undo/Redo count 保持不变；save/reopen 后的 `content.xml` 由独立
ODF oracle 验证。

产品 source `14cab8b437e4d500334c98f85eeb832929602ad4` 的 exact-source 完整 registered CTest
**30/30**、writer-formatting PASS、Architecture Runtime PASS、Shared Core Smoke **11/11**；
原 Classic DPR1/DPR2 mouse、keyboard、F9、readonly、focus/Accessible 各 **5/5**，report 零 QML
warning。只读截图中 Fields 保持官方位置但正确禁用。Update All、Update Index、Links、Charts、
Update Selected Field 当时与 Page Formatting 同为可见 disabled reference；前者后来由下文 M6-1
identity-correlated bounded v1 闭合，后者没有从本次 v1 推定完成，
完整 Field/Classic/Writer 继续 **PARTIAL**。

### Tools > Update > Update All / Links — fail-closed PARKED（2026-10-20）

同版本官方 `sw/source/uibase/shells/basesh.cxx` 的 `FN_UPDATE_ALL` handler 明确先调用
`EmbeddedObjectContainer::setUserAllowsLinkUpdate(true)`，再由 `LinkManager::UpdateAllLinks` 刷新全部
links，并继续 dispatch Fields、All Indexes 与 Charts，随后 reformat 及更新 OLE previews。它因此不是
已验证 `.uno:UpdateFields` 的扩大版，也不能仅凭菜单相邻关系复用字段更新契约。

当前 public LOK/session 无法在执行前提供完整 external-target catalogue、用户信任/提示、目标 identity、
失败范围与 rollback 结果。产品 source `5be6748d15587eb52193a41c724c42cb859b6f7d` 因而在
DocumentSession 和 helper 两层拒绝 generic raw `.uno:UpdateAll` 与 `.uno:UpdateAllLinks`；没有执行一次
可能访问外部资源的探测来换取表面 PASS。exact targeted **3/3** 证明两个入口都在 mutation 前拒绝、
dirty/history 与受控 ODT 字节不变、worker 返回匹配 epoch/intent 的 `editUnchanged`。完整 registered gate
**29/30** 的唯一失败仍是既有 Save As picker；Shared Core Smoke **11/11**。

**PARKED / RESUME WHEN：**受支持的 public API 能列举全部目标并提供 trust/prompt/result/rollback
contract，或出现可证明不触及外部资源的独立有界 target set。官方菜单入口继续 disabled reference；
这条安全边界不把 Index、Charts 或完整 field management 宣称完成；Update Selected Field 的
后续独立身份相关 bounded v1 见下一节，不能反推 Update All 安全。

### Tools > Update > Update Selected Field — identity-correlated bounded v1（2026-12-22）

历史 25.8.3.2 preflight 保留两类负证据：generic command receipt 可以在已发生 mutation 时返回
`success=false`；仅看 Undo count 也不能保证选中 field 的可见值已恢复。因此产品仍不使用
选区文字、caret 位置、菜单位置或 raw `.uno:UpdateSelectedField` 作为目标/完成判据。

Phase 2 source `84d0100d607d11866a99b6d27f1607bc55e7376b` 复用 M5-1 的 document-lifetime opaque
field identity，并在精确 26.8.3.1 Core 中新增局部 `updateWriterCurrentField` 操作。它在同一
SolarMutex scope 内校验 expected identity、readonly 和受支持的 bookmark-reference 类型，执行 Writer
现有 GetRef 更新，并返回 actual identity、typed outcome、history before/after 与 modified before/after。
清洁文档的单字段 refresh 不制造 dirty；已有 source edit 继续保持 dirty，且 Undo/Redo 只操作该
source edit。

原 Tools > Update > Update Selected Field 顺序和 command identity 未改变。菜单项只在 authoritative current
field state 支持时 enabled；mouse/keyboard 激活、文档 focus 恢复、Accessible name/disabled state、readonly、
stale popup action、helper disconnect/restart、save/reopen 及 ODT oracle 均已验证。三张 exact-stage PNG 已实际检查，
enabled 与 readonly disabled 状态可见。generic raw Session/Worker 路径仍 fail closed，不因 typed v1 而放开。

本 v1 不等于完整 field management：其他 field type、Field Properties、Convert Field To Text、Update All/
Links 及 Production Promotion 继续 **PARTIAL / PARKED / HUMAN**。M1 threaded ordering 负证据也未被这个有界语义
操作解除。

### Insert > Caption — bounded table + selected-image common v1（2026-10-21）

官方 Writer 25.8.3.2 menubar 将 `Caption...` 放在 Insert 菜单 order 16，并以
`.uno:InsertCaptionDialog` 打开原生 `InsertCaptionDialog`。table source
`6bb5bf6c51252580b696b0a2414b33784fd24ed0` 与 selected-image source
`5b781e17697ffb4a83548bac1af5f8e5f83e7862` 保留该命令身份和位置，并用同一个上下文化 Qt 输入框连接
两个有界目标。worker 使用真实 native JSDIALOG transport：普通单层 table cell 要求 Table category、
Arabic numbering、Above position；当前已选中图片要求 Figure category（index 5）、Arabic numbering
（index 6）、Below position（index 1）。两者都要求精确 `caption_edit`、OK/Cancel transport，没有从命令
名、图片 geometry 或相邻 table contract 猜目标，也没有把 Qt fixture 当作 Writer mutation。

Session/worker 双层要求当前 document epoch、table 的 text/table generation 或图片的 graphic
ID/generation、单一 pending ticket 与可靠 history；selection/context 变化、stale/late result、readonly、helper
disconnect/restart 以及 timeout 均 fail closed。成功后由真实 response、dialog close、Undo `+1`、Redo `0`
共同确认；dirty 由 native ModifiedStatus 持有。独立 ODF oracle 分别验证 `Table 1: Example caption 中文`
与 `Figure 1: Selected image 中文`，精确 Table/Figure sequence、图片数量、Undo/Redo、save/reopen 和结构
均保持正确。

image exact-source Formatting **6/6**、DPR1 Figure+Table **4/4**；Shared Core Smoke **11/11**；DPR2
Figure+Table **4/4**、6 captures，两个 report 均零 QML warning。candidate 完整 writer-formatting PASS，
registered strong gate **29/30**，Design Lab **175/176**；唯一失败仍是既有 `PARKED/HUMAN` Qt Quick
Save As picker。frame/object/drawing target、自定义 category/numbering/position/options、
nested/merged/protected/复杂上下文继续 **DEFERRED / PARTIAL**；该 common v1 不等于完整 Caption 或完整
Classic。Text Box 的 pinned-runtime bare/explicit/visible-area/no-notify/painted probes 其实已于
2026-10-18 完成且均为 no-op，因此保持 PARKED，不重复调查或强制 dispatch。重新排序后转向
已有真实 mutation/history/ODF 证据、但尚未接入的 selected-image anchor action-only 切片。

### Format > Anchor — selected-image action-only v1（2026-10-21）

官方 Writer popup `sw/uiconfig/swriter/popupmenu/anchor.xml`（pinned SHA256
`824c947d0684a3afde596c3f3d9dd84a23a0719ef0b0fc5b86255601a3ef3bb3`）依次定义 To
Paragraph、To Character、As Character、To Frame 四个 radio 项。application source
`e5d7bacd22401daab43dc93885558efb409bd956` 在原 `Format > Anchor` 位置连接前三条无参数命令；
To Frame 保持 disabled。当前 runtime 的六个 command-values query 均为空，因此 v1 只呈现 action，
不以最后请求伪造 checked/current anchor state。

DocumentSession 与 helper 都要求 exact epoch、selected graphic ID/generation、writable state、单一 ticket
与可靠 Undo/Redo snapshot。selection invalidation、stale/late result、timeout、helper disconnect/restart 和
readonly 均 fail closed；pending 期间 generic command 不能污染 mutation attribution。三种真实应用、
Undo/Redo、dirty、save/reopen 及独立 ODF `text:anchor-type`/正文/image bytes oracle 均通过。

registered `image-wrap`、三种 isolated workflow、Shared Core Smoke **11/11** 通过；DPR1/DPR2 原 Classic
mouse/Return/Space/focus/Accessible/readonly 各 **5/5**。完整 CTest 首次保留 Design Lab stale picker
`QPointer` SIGSEGV；validation sources `5eaa734`、`20d8a5f` 修复测试生命周期与 Qt fallback synthetic
double-click 后，完整 Design Lab **179/180**，唯一失败是已登记 `PARKED/HUMAN` Save As picker。

该结论不是完整 image management：当前 anchor radio state、To Frame、To Page、图片替换/压缩/crop 与
复杂保护上下文继续 PARTIAL/PARKED。下一独立 0→70 candidate 是 `.uno:ChangePicture` contract
preflight；没有参数与 lifecycle 证据前保持 disabled。

### Format > Image > Replace Image — bounded selected-image PNG v1（2026-10-21）

官方 Writer `sw/uiconfig/swriter/menubar/menubar.xml` 在 `Format > Image` order 3 定义
`.uno:ChangePicture` / Replace Image。application source
`9764dc07a961558f985d48aec1ee88918192964a` 在原位置接入 `writer.replaceImage`；该 UNO 只保留为
Classic UI identity。pinned runtime 的 selected-frame 实验确认实际有界 transport 是在当前精确图片选区
上向 `.uno:InsertGraphic` 发送 `FileName:string`、`AsLink:boolean=false`。实现没有猜测
`.uno:ChangePicture` 参数，也没有改变官方菜单顺序或原始 reference 数据身份。

DocumentSession 在进入异步 engine 队列前读取并限制 PNG bytes，engine/helper 各自持有 private snapshot；
即使调用后原文件被覆盖，替换仍使用已捕获内容。Session/helper 双层要求 exact epoch、graphic
ID/generation、writable state、单一 ticket 与可靠 history；selection invalidation、stale/late result、
timeout、helper disconnect/restart 和 readonly 均 fail closed。成功要求 receipt 已观察且 Undo 精确 `+1`、
Redo `0`；dirty 由 native ModifiedStatus 持有。独立 ODF oracle 验证红色原图被调用前捕获的蓝色 PNG
精确替换，Undo 恢复红色，Redo 和 save/reopen 恢复蓝色，同时正文、anchor 与 geometry 不变。

Image suite **14/14**、替换 targeted **3/3**；DPR1/DPR2 原 Classic picker 各 **3/3**、各 2 captures、
零 QML warning，覆盖 mouse、Return、focus、Accessible、选区失效及打开 picker 后 en/zh_CN 热切换。
Shared Core Smoke 子测试 **11/11**，但一次隔离 wrapper 的宿主 CurrentInputMethod 前后观察不一致作为
负证据保留；随后 no-op probe 与注册 native Fcitx gate 证明 test-owned bus/compositor/Fcitx 且宿主
service/PID/current IM 不变。完整注册 CTest **29/30**；本 Feature 与全部非 Design Lab 测试通过，唯一
失败仍为既有 `PARKED/HUMAN` Save As post-Ready picker。

该 v1 只接受本地、可解码、预算内 PNG，并替换当前精确选中的 embedded graphic。JPEG、链接图片、
多选、裁剪、压缩、另存图片、外部编辑、复杂保护上下文与完整 image management 继续
**DEFERRED / PARTIAL**；Crop 的 native teardown crash 继续 **PARKED**。

### Format > Image > Save Image — source/runtime preflight（2026-10-21）

官方 `svx/sdi/svx.sdi` 将 `.uno:SaveGraphic` 定义为零参数、允许 readonly document 的
`SfxVoidItem`。Writer `grfsh.cxx` 取得当前原图或变换后图像后，直接调用
`GraphicHelper::ExportGraphic`；该 helper 总是创建 `FileDialogHelper` 的
`FILESAVE_AUTOEXTENSION` picker，并由 picker 返回目标路径。官方路径没有可供当前 LOK typed API 使用的
非交互 destination 参数。

pinned runtime 的受控 selected-PNG probe 中，`.uno:SaveGraphic` 立即返回 `success:false`，没有
`LOK_CALLBACK_WINDOW`、没有输出文件；Undo/Redo、ModifiedStatus 及 ODF `content.xml`/embedded PNG
bytes 前后相同。发送 Escape 后销毁 document 仍在 `SwModule::GetRedlineMarkPos -> IsExtraData ->
SwViewShell::ImplEndAction -> doc_destroy` SIGSEGV。probe/source/runtime/official identities 与 core/backtrace
保存在 `.local/save-graphic-preflight-2026-10-21/`，verification SHA256 为
`3a1eebf3d00580ab60dbba7991e28e8f5427c02330a41570c0043f951f9f122d`。

因此 Save Image 保持 disabled / **PARKED**。RESUME WHEN：public 25.8-compatible LOK 暴露当前选中
graphic bytes，或提供非交互目标路径与确定 teardown 的正式契约。不得把 ODF zip 猜测映射、Qt-only
fixture 或原 Insert/Replace 参数包装成官方 Save Image 功能。

2026-11-20 在固定 Writer 25.8.3.2 的私有窗口复核。未变换的 JPEG 和 PNG 保留各自的原始编码字节和像素，
未填后缀时自动补齐。只读文档也能导出原图。取消未写入文件，拒绝覆盖保留已有目标字节，源 ODT 不变，
测试窗口正常关闭。独立选中图像的 PNG Copy 路径验证相同的当前对象与像素，dirty 和 Undo/Redo 不变。
变换导出、受保护实物导出及确认覆盖未运行。证据在 `.local/save-image-recheck-kaD7Pr/verification.json`。

Save Image 仍为 **PARKED**。现有选中图像 typed API 只提供 PNG 像素，没有可核验的导出锁、
原始编码和图像变换状态。固定版 `.uno:SaveGraphic` 查询为空。获得与当前选中图像绑定的导出权限和格式契约，
或确定可安全退出的原生导出回执后恢复。先前 raw SaveGraphic 的 teardown 负证据继续有效。
[Writer 固定版实现](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/shells/grfsh.cxx#L133-L171)
[导出锁检查](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/shells/grfsh.cxx#L699-L703)
[官方格式与文件选择实现](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/source/core/graphichelper.cxx#L175-L233)

### Classic 窗口关闭与格式对话框入口（2026-11-20）

在固定 Writer 对照里，单文档的 Window > Close Window 经保存保护回到起始区。Qt Classic 的 File 和 Window
入口现在共用同一保护流程。私有生产窗口实际验证取消保留源文档、放弃修改回到起始区，专项测试覆盖保存后重开和只读。
[Writer 25.8.3.2 菜单定义](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/menubar/menubar.xml#L834-L838)

Properties 的 Character 和 Paragraph 标题改用原版 More Options 图标与原有格式对话框。用真实键盘重复打开时，
Tab 在字段间移动，取消把焦点还给正文。Paragraph 的入口沿用当前可写折叠光标契约。固定 Writer 的字符对话框能报告
无列表行的 `18.5 pt`，Qt 现在显示并保留该值。修改 Bold 的独立 ODT 检查确认字号与正文不变，
真实 Writer 专项覆盖 Undo、Redo 和重开。分组验证索引在
`.local/classic-properties-options-ilCpCV/exact-46e957d/verification.json`。更广的视觉验收继续 REVIEW_DEFERRED。
[25.8.3.2 原版侧栏组件](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/uiconfig/ui/panel.ui#L62-L79)

Character 字号保留静态可访问名称，并把真实显示值加入可访问描述。12 pt 和 18.5 pt 经私有生产窗口
AT-SPI 前后对照，旧描述无可读取数值，新描述包含各自当前字号。验证索引
`.local/classic-properties-options-ilCpCV/custom-size-repair/size-a11y-candidate/exact-92344e2/verification.json`。

### Format > Image > Compress Image — source/runtime preflight（2026-10-21）

官方 `svx/sdi/svx.sdi` 将 `.uno:CompressGraphic` 定义为零参数、只适用于可写文档的 slot。Writer
`grfsh.cxx` 同步创建 `CompressGraphicsDialog`；只有用户确认后才会在一个 Undo group 内通过 `ReRead`
替换图像并恢复 crop/mirror。官方 dialog identity 为 `CompressGraphicDialog`，包含 lossless/JPEG、resolution、
interpolation 与 OK/Cancel controls。当前 public LOK 没有对应的 typed compression 参数契约。

pinned runtime 的受控 selected-PNG probe 中，`.uno:CompressGraphic` 返回 `success:false`，8 秒内没有
`LOK_CALLBACK_JSDIALOG` 或 window callback；没有接受任何 mutation，probe 前 Undo `1`、Redo `0`、
ModifiedStatus `true` 保持不变。销毁 document 随后在 `SwModule::GetRedlineMarkPos -> IsExtraData ->
SwViewShell::ImplEndAction -> doc_destroy` SIGSEGV。probe/source/runtime/official identities 与 core/backtrace
保存在 `.local/compress-image-preflight-2026-10-21/`，verification SHA256 为
`1f600d960cfa851110ade414ff30c239a064145121f058a00acb4b6f3a9eca48`。

因此 Compress Image 保持 disabled / **PARKED**。RESUME WHEN：public 25.8-compatible LOK 暴露可控的
官方 dialog，或提供文档化 typed compression 参数、精确 history/readonly/ODF 后置条件和确定 teardown。
不得猜测 dialog defaults、把 Qt-only 压缩器冒充 Writer 功能，或直接 dispatch 当前不安全命令。

### Format > Rotate or Flip — source/runtime preflight（2026-10-21）

官方菜单按 Toggle rotate mode、Left、Right、180、Reset、separator、Vertical、Horizontal 排列。
六条 transform 命令均无参数且不允许 readonly document；Writer 的 `ExecuteRotation` 修改
`RES_GRFATR_ROTATION`，`ExecAttr` 切换 `RES_GRFATR_MIRRORGRF`。Reset 的可用性取决于当前 rotation，
两个 Flip state 则由 mirror attribute 发布 boolean checked；这些 VCL 事实不能代替 tiled LOK mutation。

第一轮在刚插入图片后调用 RotateLeft 得到 `success:false / wasModified:true`，但 UndoCount 保持 `1`；
该 dirty 值可能只是尚未保存的插图，不能确认 rotate。第二轮先保存并重新打开基线，使用官方
`.uno:JumpToNextFrame` 取得 `LOK_CALLBACK_GRAPHIC_SELECTION` 的精确 Writer image，再分别运行
RotateLeft 和 FlipHorizontal。两条命令都返回 `success:false / wasModified:false`，UndoCount 从 `0`
保持 `0`，没有产生可接受 mutation；两条路径在 document destroy 时均 SIGSEGV。继续调用同族其它四条
命令只会重复相同 selection/dispatch/teardown 风险，故没有执行。

因此整个 Rotate or Flip submenu 保持 disabled / **PARKED**。ignored evidence 位于
`.local/image-transform-preflight-2026-10-21/`，verification SHA256 为
`959442f215227fa239afc2226ca459e595fad3c331e9fa02dff890de0eadfa9e`。RESUME WHEN：public
25.8-compatible LOK 在精确 selected-image context 中完成真实 transform，并提供一条可靠 Undo、readonly、
save/reopen 与确定 teardown。不得从最后点击伪造 current rotation/mirror state，也不得把 VCL handler
存在扩大为 LOK Feature 可用。

### Format > Image > Alt Text — source/runtime preflight（2026-10-21）

官方 `sw/sdi/swriter.sdi` 将 `.uno:ObjectTitleDescription` 定义为无参数 command。Writer
`frmsh.cxx` 只在 draw view 恰好有一个 marked object 时创建异步 `ObjectTitleDescDialog`；确认后分别调用
`SetObjTitle`、`SetObjDescription`、`SetObjDecorative`。25.8.3.2 runtime UI 明确包含
`object_title_entry`、`desc_entry`、`decorative`、`ok`、`cancel`，这些字段有真实 accessibility 语义，
不能由 Qt 根据图片文件名或可见文字猜测。

受控 probe 先插入一张 PNG，并通过 `LOK_CALLBACK_GRAPHIC_SELECTION` 的 `isWriterGraphic:true` 确认当前
精确图片选区。随后 `.uno:ObjectTitleDescription` 返回 `success:false`，没有
`LOK_CALLBACK_JSDIALOG`，window id 为 `0`，因此无法读取当前值或提交用户编辑。回执中的
`wasModified:true` 继承自尚未保存的插图，不能当作 Alt Text mutation。销毁 document 随后再次在
`SwModule::GetRedlineMarkPos -> IsExtraData -> SwViewShell::ImplEndAction -> doc_destroy` SIGSEGV。

因此 Alt Text 保持 disabled / **PARKED**。ignored evidence 位于
`.local/image-alt-text-preflight-2026-10-21/`，verification SHA256 为
`cd535d525e2554c4f3dd0c012c05f1e07844b335dd8de3dd01478c348094186b`。RESUME WHEN：public
25.8-compatible LOK 暴露可控的官方 dialog 或文档化 typed object-metadata API，并能证明精确 selection、
history、readonly、ODF 与确定 teardown。不得用 Qt-only metadata、文件名或 UI fixture 冒充 Writer 功能。

### Canvas selected-image drag resize — bounded common v1（2026-10-23）

application source `ad46466` 使用 public LOK graphic-selection callback 中的 opaque Writer image ID、
bounds 与八个 exact native handles，在生产 canvas 绘制选区轮廓和可拖动手柄。它没有从
bitmap 边缘、像素或 Qt fixture 猜测 selection，也没有改变官方菜单、Registry 或图片原始数据。
非旋转 ordinary embedded PNG 的当前 epoch/generation/ID/handle 一致后，mouse release 只发送一次
typed resize；成功需要 Core 回传新 bounds 且 Undo 精确 `+1` / Redo `0`。readonly、stale/late/
duplicate、no-op、selection invalidation、timeout、helper disconnect/restart 和 pending 期间的保存/命令/
指针输入都 fail closed；失焦、session 切换与销毁会释放 mouse grab。

private production journey `20261023-121107-b383dcdab4` 通过真实可见界面完成选图、拖拽、
Save、Undo、Redo、Close/Open 和重新选图；人工检查了选中/应用/撤销/重做/重开截图。独立
ODF oracle 验证 `2.4992 × 1.2492 in` 缩小为 `2.0102 × 1.0047 in`，Undo 恢复、
Redo/重开保留，正文、anchor、embedded PNG bytes/pixels 不变。targeted `image-wrap` +
`logic-hardening` **3/3**，Shared Core Smoke **11/11**。完整 registered gate 首轮
**33/35**：既有 Save As picker 与 stale `Ctrl+H` shortcut-count test 各一项；test source
`ed2126b` 同步精确快捷键身份后 `architecture-runtime` **2/2 PASS**，故当前仅剩与
本 Feature 无关的 Save As picker。受控 DPR2 broad Design Lab **186/187**、**807 captures**、
`qmlWarnings=[]`，唯一失败仍为该 Save As fingerprint；native Fcitx 按 Human 安全冻结
**NOT RUN**；exact-head CI
待推送后闭环。

早期错点图片本体导致移动的 run `20261023-113225-d494a56e39` 继续保留，后续 PASS 不抹除
这份发现性负证据。本 v1 不等于 crop、rotation、aspect-lock、keyboard resize、multi-selection、
linked/protected image 或完整 image management；图片 Wrap false-negative warning 已由 source `5dcf271`
以 native history result、exact DPR1/DPR2 production QML 与独立 ODF/history workflow 闭合。

### Production menu visible / accessible identity（2026-10-27）

source `c97d421` 修正 private production black-box journey 发现的实际语义差异：Table 菜单第一行
屏幕显示 `Insert Table...`，AT-SPI 却只暴露官方结构短 Label `Table`；separator 还被读成空的
`— not implemented` 项。菜单 row 现在以屏幕 `displayLabel` 作为 Accessible name，未实现后缀仍只加在
真实 command row；separator ignored 且 name 为空。命令顺序、Registry、state 与 dispatch 不变。

exact-source Table QML workflow 在 DPR1 / DPR2 各 **3/3 PASS、14 captures、零 QML warning**；
Shared Core Smoke **11/11 PASS**。修复前 run
`20261027-034625-006ae22a96` 和修复后 exact run `20261027-040826-a0038e9ed5` 保留同一 Table
菜单的 private PNG / AT-SPI dump；后者继续从真实生产 UI 完成 2×2 表格插入、编辑、Save As、ODT
生成和 Close。该 source 的 reopen / PDF 因 external file-dialog driver 坐标边界 **NOT RUN**，不扩大为
Writer 功能回归。完整菜单键盘/读屏验收与 Classic Human acceptance 仍 **PARTIAL / REVIEW_PENDING**。

### 1024 logical px Classic desktop surface（2026-10-27）

同机官方 reference 的 1280 physical capture 来自 1.25 output scale，即 1024 logical px；该 allocation
仍显示 horizontal ruler、collapsed Sidebar icon strip 与完整 desktop canvas。此前 production 的通用
`tablet < 1050` 判断同时隐藏 ruler 与 rail，造成可直接观察的结构差距。source `ec49dac` 为 Classic
建立独立的 `width >= 1024` desktop-surface 边界；Modern / MD3 保留既有 tablet 行为。1024 下 rail
占用 60 px、collapsed canvas/ruler 为 964 px，Styles 展开后 canvas 为 704 px；800 下两项仍隐藏。
命令顺序、Registry、native state、Writer zoom 与文档语义不变。

exact-source DPR1 / DPR2 的 `classicCollapsedSidebarRail + classicCompactToolbarGeometry` 各
**4/4 PASS、9 captures、`qmlWarnings=[]`**，Shared Core Smoke **11/11 PASS**。DPR1 的真实文档截图
已人工确认 ruler ticks、official-order rail icons、页面与窄化画布同时存在；完整 CTest、native Fcitx、
宿主桌面与 Reviewer **NOT RUN / REVIEW_PENDING**。external picker driver 两次 bounded 修复和官方
GTK3 private-Wayland reference 均受明确 INFRA 阻塞，不得用宿主 display、坐标或 Tab 顺序绕过。

### Classic page-top allocation（2026-10-27）

source `a2a9bae` 将 Classic 的 document top margin 从共享的 16 logical px 改为 0；Modern / MD3
继续保留 16。相同受控文档、100% zoom 与 1024 logical px viewport 下，page top 由 `150` 收敛为
DPR1 `134`；DPR2 captured `{x:146,y:271,width:1635}` 归一化为
`{x:73,y:135.5,width:817.5}`。同机官方 25.8.3.2 reference 为
`{x:72,y:131.2,width:818.4}`，故纵向差距由 `18.8` 降为 `2.8` / `4.3` logical px。
Writer zoom、页面宽度、文档内容、ruler、Sidebar rail、Registry 与命令语义不变。

exact-source DPR1 / DPR2 targeted、Shared Core Smoke **11/11** 均 PASS，真实截图未见页面、ruler、
rail 或状态栏裁剪。排除且仅排除 Human-gated native Fcitx 的 registered gate 为 **34/35 suites**；
Design Lab **196 PASS / 1 FAIL**，唯一失败仍是既有 Qt Quick Save As post-Ready picker，843 captures
且 `qmlWarnings=[]`。native Fcitx **NOT RUN / HUMAN-GATED**。evidence detector 的 DPR2 ruler-band
假阳性由 source `a90ac1f` 修正并以真实四图和 deterministic unit test 复核；完整 Classic 与
Human/Reviewer 视觉验收仍 **PARTIAL / REVIEW_PENDING**。

### Formatting toolbar Line Spacing popup（2026-10-29）

Writer 25.8.3.2 的 `ParaLineSpacingPopup` 将 Formatting toolbar `.uno:LineSpacing` 定义为
`DROPDOWNONLY`，官方 `ParaLineSpacingControl` 可见预设为 1 / 1.15 / 1.5 / 2。source
`95c621e` 在不改原 toolbar order/reference identity 的前提下连接该 popup：1、1.5、2 复用
已验证 typed Registry/native state，1.15 保留位置但 disabled。未实现或猜测 arbitrary/custom
spacing 和 above/below editor。

exact-source private offscreen 结构、split/overflow 及完整 Line Spacing 工作流在 DPR1 / DPR2
均为 **6/6 PASS**、各 123 captures、`qmlWarnings=[]`；native Registry workflow **3/3 PASS**，Shared Core Smoke
**11/11 PASS**。实际 PNG 确认 popup 锚定于官方 toolbar slot，checked 与 disabled row 可区分。
完整 custom line-spacing dialog 与 Classic/Human 视觉验收继续 **PARTIAL / REVIEW_PENDING**。

### 800 px Classic 状态栏页视图（2026-11-23）

固定版 [statusbar.xml 的 74 px 视图槽](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/statusbar/statusbar.xml#L28-L33)
在 800 逻辑像素保留单页、多页和书本布局。私有 GTK3 用同一八页文档点击书本及多页，仍为 100%，
Qt 原来三个入口均隐藏。`9ab676c` 在既有 800 px Classic 视口恢复该槽，复用已验证的 typed API。
私有生产逐个点击三种模式，真实勾选、页码、缩放、源文件不变量通过。只读、Return、视觉边界、焦点归还及
799 px 降级由两档 DPR 核验。Book 的横向页面落点与 GTK3 仍不一致，保留前后实图。
首轮组合测试受独立状态栏窗口抢占激活影响，`638e85f` 在其销毁后恢复 Writer 激活。
更正后两档各 10/10，相关注册 8/8，Shared Core 五项通过。完整最新 CTest 未运行。
精确身份和失败记录见 `.local/classic-writer-table-ux/status-view-layout/verification.json`。

精确应用源码 `c65e19c` 复用固定版 [GetXScroll](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/inc/view.hxx) /
[CalcPt](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/uiview/viewport.cxx)
的 30% 横向回视空间。仅在换布局或书本视图按原生光标回视时应用，保留原有明确导航、纵向滚动和缩放。
同一八页 ODT、800×526、100% 下露出页面约 298 px（原来约 92 px，固定版约 289 px），
三种布局切换、缩放、文档历史与源文件不变量均有实测。

私有生产实拍、私有 Wayland 四项、两档 DPR 专项各 12/12、Shared Core 五项通过。原完整注册
回归完整保存。首轮 Design Lab 同时发现 Help Index、About 测试在 Start Center 的初始焦点交接前开始；
`703a88a` 仅补测试等待，生产键盘另实测。同一应用源码完整复测 Design Lab 260 通过，
完整授权注册组合 36/37，只留已知 Save As 预选失败。全屏由独立注册项覆盖。
完整 DPR2、native Fcitx NOT RUN。证据见 `.local/classic-writer-table-ux/book-layout-matched/verification.json`。

### Insert / Overwrite status preflight（2026-10-29）

Writer 25.8.3.2 在 `statusbar.xml` order 6 把 `.uno:InsertMode` 放在 LanguageStatus 与
SelectionMode 之间；Linux/Windows 的 insert 文本为空，overwrite 文本为 `Overwrite`。
`SvxInsertStatusBarControl` 点击后分发零参 `.uno:InsertMode`，Insert 键也映射到同一
Writer slot；首次进入 overwrite 可触发 Core `QuerySetInsMode` 确认对话。

固定 public LOK 能发布初始布尔 `.uno:InsertMode=true`，但受控文档中真实 Insert key
和精确零参 action 都未改变该状态；两条路径也没有产生可被当前 embedding
消费的 `LOK_CALLBACK_JSDIALOG`。试验曾确认 rendered click signal 与 epoch guard，随后
回退全部 product/API/test 半成品，不将可读 state 伪装成可用 toggle。ignored 负证据
保留在 `.local/insert-mode-status/`。

该槽位现为 **NOT IMPLEMENTED / PARKED**。`RESUME WHEN`：固定版本 public LOK 暴露
安全 setter 或完整 query/action lifecycle，或 Human 授权一个版本固定的最小
Core/LOK exposure。本结论不扩大为整个 status bar 或 Classic 完成。

### Official Writer ViewLayout status control — bounded v1（2026-10-29）

Writer 25.8.3.2 的 `statusbar.xml` 在 order 10 以 74 logical px owner-draw 槽位放置
`.uno:ViewLayout`；`viewlayoutctrl.cxx` 按 Single / Automatic / Book 的原顺序使用
`emptypage` / `twopages` / `doublepage` 及各自 active Colibre 图标。产品 source
`67ebd366454b774617a0949e227d29ea34ffb297` 现在从原 status slot 通过 typed API 发送
`ViewLayout: []com.sun.star.beans.PropertyValue`：Single 为 `Columns=1, BookMode=false`，
Automatic 为 `Columns=0, BookMode=false`，Book 为 `Columns=2, BookMode=true`。没有将
`getPart()==0` 或最后点击的 QML 状态当作 Writer 页视图身份。

fixed public LOK 不发布可直接消费的 checked callback，因此 session 只从 pinned
`SwViewOption` 默认建立 Automatic；后续变更必须同时匹配 current epoch/ticket、exact typed
receipt、`wasModified=false`、Undo/Redo 不变以及 native `getPartPageRectangles` 几何。八页
fixture 从 Automatic 的 `12808×129276` 变为 Book 的 `25048×80904`；单物理页无法从排列
区分模式，只在 exact typed receipt 与合法 native rectangle 同时存在时接受。readonly 可用；
stale/late/duplicate、timeout 和 helper disconnect/restart 均由已有 epoch/ticket/reset 边界 fail closed，
不污染 dirty 或 history。

domain/logic/production QML targeted 均通过，Shared Core Smoke **11/11 PASS**。DPR1 / DPR2
Book 实图 SHA256 分别为
`0478185f8b7adb45265ebd24e8a43dfb0e92c490ca8abda1289e7a2faa6284d8` 和
`f03cf46ad49ea60c6671cc2204362258540dd87232499c9be234a868aed70218`。test source
`4c6bacee8ea77d7be5e78cb0164dc03709a80d53` 的完整 Design Lab 为 **200/201 PASS**、
858 captures、`qmlWarnings=[]`；文档插入后残留的 disabled Insert popup 曾使紧随其后的
PDF 点击只关闭菜单，现已以真实 Escape/focus-anchor 路径修正测试隔离；PDF 全工作流
PASS。唯一失败继续是既有 Qt Quick Save As post-Ready `selectedFile` 回落到
`profile.odt`，与本 Feature 无关并保持 **PARKED / HUMAN**。native Fcitx **NOT RUN /
HUMAN-GATED**。完整状态栏、跨重启 view-state persistence、Classic 像素一致性与 Human/
固定 Reviewer 验收仍为 **PARTIAL / REVIEW_PENDING**。

## Paragraph direction controls — 2026-10-30

source `7566879b9626af326cf0fbebb8bf860f484d65b2` 已把官方 Formatting toolbar 的
Left-To-Right / Right-To-Left 两个默认可见槽位连接到真实 Registry、精确
`ParaDirectionPayload` native state 和无参数 Writer 动作。DPR1 / DPR2 production QML
各 **3/3 PASS**，真实画布显示 RTL/LTR 段落几何，checked、readonly、mixed-selection
disabled、mouse/keyboard/focus/Accessible 均由同一生产表面验证；Writer Formatting 为
**158/158 PASS**，ODF oracle 分别确认 `rl-tb + end` 与 `lr-tb + start`，正文不变。

本切片没有把最后点击状态、font catalogue 或 fixture 当作当前段落方向。非空文本 selection
期间固定 public LOK 不发 authoritative mixed-state transition，故 production 明确禁用两项并
显示 indeterminate；selected-range direction 继续 **PARKED**，`RESUME WHEN` 为可验证的
25.8-compatible authoritative state exposure。完整 bidi / complex-script、完整 Formatting toolbar
和 Classic 视觉验收仍为 **PARTIAL / REVIEW_PENDING**；既有 Qt Quick Save As picker 失败与
Human-gated native Fcitx 均未被本结果改写。

## Classic chrome segmentation and menu columns — 2026-10-30

Writer 25.8.3.2 的 `statusbar.xml` 与同机实际 Format / Text 菜单共同固定了两个此前缺失的结构：
状态栏主要 owner-draw 槽之间有稳定竖分隔；菜单行把状态、标签、快捷键和子菜单箭头放在独立列中。
source `faf0880` 为 Modified、Page、Word Count、Page Style、Language、Selection Mode、Object Size、
状态文本和 View Layout 建立 segment；source `e95e22e` 让 root、cascade、nested cascade 复用相同四列
呈现。checkbox/radio 不改变 Registry authority；checked 行不再永久使用 hover 背景；内部呈现行从
Accessibility tree 忽略，语义仍由生产 ItemDelegate 暴露。

同一 working tree 的邻近像素检查发现 280 px text context 会截断 `Clear Direct Formatting`；最终
production context 使用 310 px，完整标签与 `Ctrl+M` 同时可见，而 Standard / Formatting overflow
继续保持原 280 px。命令顺序、真实点击分发、键盘逐层导航、focus restore 与文档 dirty/history 契约
均未改变。

重新 configure 后最终 `e95e22e` 的 DPR1 / DPR2 各 **6/6 PASS**、各 12 captures、
`qmlWarnings=[]`，共同覆盖菜单与状态栏；Shared Core Smoke **11/11 PASS**；app `qmlcachegen`/build、
privacy/i18n、handoff、official-reference 与 validation-planner 回归均通过。ignored evidence：
`.local/classic-status-segments/`、`.local/classic-menu-columns/`、`.local/classic-chrome-exact-e95e22e/`。所有 GUI
均在 test-owned offscreen bus/XDG/HOME/profile 内运行，未启动/观察 Fcitx 或捕获宿主活动窗口。

本项只完成有界 chrome fidelity；完整菜单宽度/主题状态、完整 status bar 和 Human/固定 Reviewer
主观验收仍为 **PARTIAL / REVIEW_PENDING**。

## Classic menu active-path feedback — 2026-10-30

同机 Writer 25.8.3.2 的 Format > Text 截图显示，side cascade 打开后父项保持实心蓝色，鼠标尚未进入
child 时首项不自动高亮。source `23f2562` 用同一 active-row 语义覆盖 root/cascade/nested：hover、
keyboard current 与打开 child 的父 anchor 都有明确路径反馈，mouse-open child 不再因 Qt 默认 current
状态误亮；状态图标、label、shortcut、arrow 同步切换 foreground。click/keyboard open、递归 Left/Escape、
focus restore、Registry/dispatch 和文档状态合同不变。

同机官方蓝 `#3584e4`、Qt system highlight `#308cc6` 配白字都不足 4.5:1；production 使用接近官方但
略深的 `#2f78ca`，测试直接验证 14 px active label 对比度不低于 4.5:1。exact-source DPR1/DPR2
`classicDesktopMenubarRootChrome` 各 **3/3 PASS**、各 5 captures；app build、privacy/i18n 与 official
reference 4/4、Shared Core Smoke **11/11 PASS**。证据：
`.local/classic-menu-active/checkpoint-23f2562/verification.json`。

该结果只闭合可见路径反馈；跨 toolkit 主观颜色验收、完整菜单状态和整体 Classic 仍为
**PARTIAL / REVIEW_PENDING**。

### Classic menu endpoints and Exit cancellation（2026-11-18）

Source `c00b69c` connects Home and End to the first or last enabled row of the focused
Classic menu. The File menu initially clipped Exit and End left focus on New. The corrected
production window scrolls Exit into view, activates it with Enter, and returns to New with Home.
The disabled vertical-ruler submenu row is covered by the adjacent test. The official endpoint
behavior is visible in the fixed Writer runtime and matches the
[25.8.3.2 VCL menu key path](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/vcl/source/window/menufloatingwindow.cxx#L962-L979).

Source `f546679` restores editor focus when File > Exit opens the existing unsaved protection.
In the private production window, Cancel keeps the document open, then Ctrl+S writes the edit.
An independent ODF XML check and a subsequent normal Exit passed. The original focus-loss
path, writable runtime refusal, and strict manifest behavior are preserved in the
`.local/classic-vertical-ruler-preflight/file-menu-focus-verification.json` index.
DPR1/DPR2 each **5/5**, Shared Core **11/11**, and non-native registered CTest **36/37**.
The identical-manifest read-only Design Lab recheck retained only the known Save As failure.
Source `319d8af` connects the original File > Exit Ctrl+Q hint to Qt's protected
window-close path. In the owned production window, About blocked the shortcut, an unsaved
document showed its save guard, Cancel returned editor focus, and Ctrl+S saved the expected
ODF content before a clean Ctrl+Q exit. DPR1/DPR2 each **5/5**, Shared Core **11/11**, and exact
read-only-runtime non-native CTest **36/37**, with the known Save As failure retained.
Design Lab produced 949 PNGs with zero QML warnings. Full evidence remains in
`.local/classic-vertical-ruler-preflight/quit-accelerator-verification.json`.
At `319d8af`, scroll discoverability and assistive-technology visibility for clipped rows were **PARTIAL**.


### Short Classic File menu viewport and AT-SPI（2026-11-18）

At 853×564 logical client px on a private 1.5-scale Wayland output, fixed GTK3 Writer displays
scroll arrows and supports Home/End, Up/Down and a native side cascade. Its AT-SPI bridge also
reported a clipped entry `SHOWING`/visible with off-viewport bounds. The prior Qt menu exposed
the same kind of false showing state. Qt 6.11.2's Quick accessible state checks opacity and the
window intersection. The official native VCL and GTK paths have separate adapters.
See [Qt Quick state](https://github.com/qt/qtdeclarative/blob/v6.11.2/src/quick/accessible/qaccessiblequickitem.cpp#L426-L444)
and [Qt AT-SPI mapping](https://github.com/qt/qtbase/blob/v6.11.2/src/gui/accessible/linux/qspi_constant_mappings.cpp#L58-L63).

Source `8e63f88` keeps fully clipped rows in the model and sets their presentation opacity to
zero in the real root and cascades. A persistent scrollbar with its own gutter marks desktop
overflow and separates the submenu arrow. Production Home/End and Up/Down reveal the appropriate
enabled rows. Right opens New > Text Document and Left returns. Fully clipped Exit/New report
neither `VISIBLE` nor `SHOWING`, while the targeted rows become visible and focused.
The normal-size overflow path and independent DPR1/DPR2 QAccessible regressions passed.
The test-owned ODT bytes are unchanged. The earlier failed Up transition and the reference GTK
bridge difference remain recorded. This is a bounded Modern exposure rule with platform
scrollbar rendering. Full screen-reader or per-platform accessibility qualification remains PARTIAL.

### Classic source and platform-aware convergence Pass 1

Source `e072673` resolves the production desktop Classic frame surface from the active Qt
`Window` palette in compatible appearance modes. Formatting selectors distinguish the editable
face and drop-down using existing control allocation, keyboard routes and Qt palette roles.
Private production mouse interaction selected 16 pt from Font Size, made native Undo available,
then restored the original value with Ctrl+Z and exposed Redo. The controlled ODT bytes were unchanged.
The captured system frame changed from `#ffffff` to `#efefef`. Secondary GTK3/Adwaita is `#f6f5f4`.
The page and ruler positions stayed fixed.
An owned KDE scheme with Window `#919191` exposed a 1.90:1 pairing with retained secondary label text.
Source `7859cc4` checks the existing foregrounds against the platform faces and restores the Classic
palette when the contrast falls below 4.5:1. The same production scheme and both DPR QML tests passed
with the compatibility guard. The default-theme capture remained pixel-identical after the guard.
See [W3C contrast guidance](https://www.w3.org/TR/WCAG22/#contrast-minimum). A rejected workspace-color
experiment made the native white tile surround prominent and remains in the evidence.

The [reference matrix](classic-reference.md#classic-source-and-platform-reference-family--2026-11-18)
separates source structure, VCL layout, backend and theme. The source-pinned GTK3 pair uses identical
1280×864 clients at scale/DPR 1. The menu/toolbar bands and page top still differ. The initial
checkpoint used GTK3 for runtime comparison. The primary KDE successor is recorded below.
The application remains **PARTIAL**, with routine visual review
**REVIEW_DEFERRED** and native Fcitx **NOT RUN**. See STATE for exact-source validation and
`.local/classic-vertical-ruler-preflight/golden-pass1-final-comparison/` for the diagnostic
overlay/diff.

### Writer canvas workspace compositing bounded v1

The pinned Writer [desktop paint path](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/core/view/viewsh.cxx#L1709-L1716)
leaves the workspace to the client in LOK mode. Before source `15a9e51`, the helper prefilled
each tile with white. The transparent fill now preserves the unpainted pixels so the workspace
shows through. The independent regression failed on the old helper with alpha 255 and passed
with alpha 0 at both raster scales. Fully painted paper remains opaque white.

A matched production pair at fixed 100% uses the same 1280×864 logical viewport and ODT.
The rendered page top edge, width and horizontal position stay fixed. The workspace sample
changes from white to the existing Qt workspace color. Native zoom, Single Page, multiple pages,
Book View, readonly rendering, tile cancellation and helper recovery have related evidence.
The source identity, exact gate and retained old white matte are recorded in `.local/classic-vertical-ruler-preflight/canvas-alpha-verification.json`.
Platform colors and the remaining structural geometry keep their separate qualifications.

### Same-version KF6 Classic normal-state comparison

The signed Arch package starts Writer `25.8.3.2 580(Build:2)` on owned Wayland. Its process
maps confirm KF6, Qt6 Wayland and Breeze. The matched production pair uses identical Breeze Light
settings and a 1280×864 logical viewport at DPR 1. The official menu/Standard/Formatting heights
are 30/36/36 px. Modern uses 32/32/32. Toolbar selector heights are 32 and 30 respectively.
The old automatic detector returned the ruler top as the page. With each measured viewport
start, the page top is 144 and 134 px respectively. The rejected detector result remains in
the evidence. The later width and workspace follow-up uses the same 1280×864 client scene.

`2ffb912` replaces the 40 px ordinary button minimum with the natural padded icon width of
32 px in production Compact Standard. The New split keeps its 32 px item plus a 10 px arrow.
At 1280 px, Cross-reference, Comment and Track Changes Functions are directly visible, along
with the disabled Line reference entry. Real mouse activation toggles the Track Changes toolbar.
Formatting sizes and the narrow fallback retain their existing geometry.
The VCL ToolBox basis is documented in the [reference matrix](classic-reference.md#classic-source-and-platform-reference-family--2026-11-18).

`7cc50c1` pulls the workspace from the Qt system palette's `Mid` role when the production
Classic palette is eligible and the role is opaque. The Breeze Light sample changes from
RGB 238/241/245 to 196/200/204, which matches KF6, and the same controlled paper interior is
pixel-identical to the previous Modern capture. Native screenshot pixels are diagnostic.
The current pair and overlay are in `.local/classic-vertical-ruler-preflight/golden-primary-current-comparison/`.
The remaining shared differences include menu fonts, band and ruler height, page geometry and
visual state treatment. Human visual acceptance stays REVIEW_DEFERRED.

### Classic startup typography and horizontal scrollbar

`59c8490` uses the [Qt application font](https://doc.qt.io/qt-6.10/qml-qtquick-application.html#font-prop)
for the text drawn in the production Classic menubar. The same font drives the menu width and
minimum label height. In the owned KDE 15 pt scene, File changed from 39×30 to 48×34 logical px.
The qualified KF6 File item measures 52×40 px. The first patch expanded the button without
resizing its label. The QML font showed no live notification in a running-process probe.
The verified scope covers startup typography.

`60562b1` shows the Classic horizontal scrollbar when zoomed content exceeds the visible width
and View enables the bar. The owned Modern journey verified 100% without a bar, 200% with a
real thumb drag, then 100% without the bar. Controlled ODT bytes stayed identical. The rejected
immediate visibility binding triggered a layout loop, so the accepted binding defers application.
[Writer viewport](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/uiview/viewport.cxx#L1037-L1078)
and [Writer scrollbar](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/uiview/scroll.cxx#L101-L114).

The shorter primary KF6 pair uses 853×564 logical px at scale 1.5. Home, End, Up, Down and
the New cascade were observed. At End, KF6 reports the clipped New row as SHOWING at y=−171.
Modern reports it as neither showing nor visible and keeps it in keyboard traversal.
The primary comparison is indexed in `.local/classic-vertical-ruler-preflight/short-menu-kf6-comparison.json`.

The exact test and image index is `.local/classic-vertical-ruler-preflight/classic-font-and-scroll-verification.json`.
The earlier design-lab keyboard failure arose before opening Insert, at the assumption that the
Standard-density toolbar item also had to fit. The current test verifies its rendered overflow row,
the Insert activation and the independent direct Compact button. Save As remains qualified separately.

### Classic shell Pass 1 machine checkpoint

Exact source `b8ef2ae9750e4d8cbbdec8eeb9d07def19706726` matches ruler surrounds to the guarded Qt workspace. The horizontal ruler
uses the measured digit ink and the source allocation for two edge insets, two label offsets and the border.
Owned native ruler-on/off comparisons give 26 px at the default font and 28 px at 15 pt. Modern
gives 26 and 27 px. [VCL ruler sizing](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svtools/source/control/ruler.cxx#L226-L241).

Compact production toolbar rows allocate the largest field height and separate band insets. The
editable selector and delegate get the same startup font. At default and 15 pt the fields are
respectively 32/39 px, with bands of 36/43 px, matching the measured KF6 scene. Real mouse use
selects 16 pt, verifies native Undo and then restores the state. Controlled document bytes stay
identical. A larger selector frame without a visible font change was rejected and retained.
[VCL ToolBox field minimum](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/vcl/source/window/toolbox.cxx#L1348-L1435).

The shared Letter fixture yields equal paper width of 819 logical px and page-top positions
KF6 144, GTK3 145 and Modern 146 at 100%. Modern previously measured y=134 in the same
desktop layout. The default 2 px difference matches the measured menubar allocation.
With 15 pt the primary KF6 and Modern tops are 170 and 165. Their menubar and ruler allocations
account for that remaining 5 px. Bundles use the
existing comparison script and live under `.local/classic-vertical-ruler-preflight/golden-primary-shell-pass-comparison/`
and `.local/classic-vertical-ruler-preflight/secondary-gtk3-shell-pass-comparison/`. The full
exact evidence index is `.local/classic-vertical-ruler-preflight/classic-shell-pass-accepted-verification.json`.

The tested production shell has no development controls. Shared layout retains pinned command identities.
Direct ordinary Formatting coverage and Sidebar/scrollbar widths still differ. Native
hover, pressed and disabled rasterization is backend-specific. Live font reload and some
state styling remain refinement items. Classic and Writer remain PARTIAL with Human visual review
deferred. In the 1280 px scene the follow-up compact allocation exposes the existing Unordered
List and Ordered List actions. Outline Format stays disabled. A real mouse action changed the
published checked state, enabled native Undo, and restored the state without a write to the fixture.
The known Save As picker qualification remains separate.

An earlier grouped run passed its table-cell-background Qt Test and then failed cleanup because the
launcher misrecorded the private KWin executable. Scoped recovery and independent PID verification
are preserved. The grouped gate records the exit of every registered private compositor.
The registered full run initially passed 35 of 37 tests. Alongside the existing Save As issue,
Design Safety inherited a read-only document after the intentional crash and the Design Lab spacing
case assumed the old viewport always needed displacement. The test-only harness revision
`08ab5c9402424f7fa13ebb5764b875dcb63b9e36` uses a distinct writable fixture and measures the actual clipped toolbar bounds.
It preserves the original assertions and captures complete corrected Design Safety and affected
DPR 1/2 workflows separately. This combination leaves the known Save As gate open.

### Compact Formatting Line Spacing direct access

In source `6325cc95b3b5197f229d12a4d1e671b51d4c9415`, the Line Spacing dropdown is directly
accessible in Compact Formatting at 1280 logical px. The 16 px symbol keeps a 30 px primary hit
target and the arrow keeps its own allocation. The original order, row height and selectors are stable.
At 1140 logical px, keyboard users can open the same options from More commands.
[Writer Formatting definition](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/textobjectbar.xml#L64-L75).

In the private Wayland production scene, both pinned KF6 and Modern applied 1.5, reopened the
popup, used Escape and returned to the editing caret. Ctrl+Z then restored single spacing.
Modern's pointer path previously left focus on the arrow and Ctrl+Z did not reach the editor.
Keyboard activation from the toolbar retains its own focus return. The controlled ODT bytes stayed
identical. The compared images and actual journey are indexed by
`.local/classic-vertical-ruler-preflight/paragraph-tools-strong-verification.json`. The original
nondispatch, a first selected DPR group that inherited 200% zoom, and the known Save As selection
failure remain in the evidence. The official popup reads its current paragraph spacing from
the native spacing item before enabling its four presets and Custom Value controls. The 1.15
toolbar preset remains disabled in Modern. Format > Paragraph already supports 1.15 through its
typed transaction for a collapsed writable paragraph.
[Official spacing state and action](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/source/sidebar/paragraph/ParaLineSpacingControl.cxx#L116-L155).

### Classic document scrollbar gutter and horizontal ruler allocation

Writer 25.8.3.2 allocates the vertical scrollbar from the top of the edit group beside its left-side
rulers. Its horizontal ruler excludes the scrollbar column. Qt source `81a5818` now gives the
horizontal ruler and editor the same right edge. In matched 1280 logical px production captures
the vertical bar moved from client y=130 to y=104, matching the Modern horizontal ruler. The
existing 14 px Qt gutter and Sidebar positions are preserved. The real 100→200→100% zoom and
pointer drag journey leaves the controlled ODT unchanged.
[Writer ViewResizePixel](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/uiview/viewport.cxx#L801-L875).

The original full registration and the complete Design Lab repeat using test-only `6b3059a`
are indexed by `.local/classic-vertical-ruler-preflight/scrollbar-allocation-harness-6b3059a/verification.json`. Both affected DPR groups pass 9/9 and Shared Core passes 11/11.
The initial failed full Design Lab is retained, including stale Sidebar allocation and early Find
readiness assertions. The corrected full repeat leaves the known Save As qualification.

At source `81a5818` the read-only horizontal ruler used aggregate document width for its scale. Its measured
853.87 logical px band is wider than the 816 px white area of the same controlled Letter page.
Native `pageWidth` and `pageOffset` provide the bounded next correction. The 21 px KF6 scrollbar
and 48 px complete dock are separate style and container observations.

The existing Format > Paragraph route saved `115%` and restored its original ODF spacing after
Undo with the toolbar and readiness-verified Ctrl+S. The raw LOK checked callback still excludes
1.15, so the direct toolbar entry stays PARKED. An early Ctrl+S that did not write and the original
Accessible-name lookup failure are recorded.
[LOK checked-state catalogue](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/control/unoctitm.cxx#L1090-L1132).

### Classic horizontal ruler physical page projection

In `abdd3f6` the Classic read-only ruler projects the current native `pageWidth` and `pageOffset`
through the existing viewport scale. Its zero combines page position and native null offset,
as in VCL. The controlled Letter band now starts at x≈206 and measures 816 logical px at 100%,
matching the actual inner paper. The original 853.87 px band and failed geometry test are retained.
[Writer ruler callback](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/source/dialog/svxruler.cxx#L1087-L1122), [VCL ruler projection](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svtools/source/control/ruler.cxx#L1018-L1027).

Exact Wayland architecture passes 15/15, affected Classic DPR1 and DPR2 each pass 8/8 with zero
QML warnings, and Shared Core passes 11/11. The QML change is confined to the read-only ruler.
The separate application screenshots cover zoom and real horizontal drag. Native Fcitx and full
registered CTest at this source were not run. Interactive handles and final visual acceptance
remain open. Evidence is indexed in
`.local/classic-vertical-ruler-preflight/horizontal-ruler-physical-exact-abdd3f6/verification.json`.

### Classic desktop Sidebar pointer sizing

Pinned KF6 Writer retains a measured 96 logical px pointer resize after the Styles deck collapses
and reopens. In the same 1280×864 client and controlled Letter ODT, its initial Styles expansion
occupies 211 px and Modern's current deck occupies 260 px. The deck, rail and scrollbar allocations
remain independent. [Writer Sidebar splitter and width retention](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/sidebar/SidebarController.cxx#L395-L498).

`4d0a575` gives the desktop Classic deck a pointer resize handle that retains width during the
window session. Its floor preserves current deck contents, and its upper bound reserves the minimum
canvas width. Real pointer use widens by 96 px, returns to the original canvas on collapse, and
restores the chosen width when reopened. The controlled ODT hash is identical throughout. The
splitter has an actual Qt Accessible role with English and Simplified Chinese names.

The registered strong gate is 36/37 with the known Save As selection failure. Design Lab's complete
run is 223/224. Both affected DPR groups and Shared Core pass. The original selector failure and the fixed-width
baseline failure are retained in `.local/classic-vertical-ruler-preflight/sidebar-resize-exact-4d0a575/verification.json`. Native Fcitx was not run. The exact native dock
minimum, keyboard splitter parity, persistence across restart and final visual acceptance remain
open.

The next scoped Task, `682368b`, exposes the existing native-confirmed paragraph highlight as
AT-SPI selected. The production LMBodyA row changes from unselected to selected, while LMBodyB
remains unselected. The related Sidebar, selector and rail tests pass at DPR 1 and 2. The
official Writer tree selects “Default Paragraph Style”. Qt still lacks a reliable mapping
between that native display name and the “Standard” catalogue identity, so that case remains
parked. See `.local/classic-vertical-ruler-preflight/styles-current-a11y/task-verification.json`.

`ca806bb` brings the exact native-confirmed paragraph style into view when opening or
reopening Styles. In the production document the first opening shows SampleStyle40, then
moving the caret to the next paragraph and reopening shows SampleStyle01. Both rows are
reported as selected in AT-SPI and the mouse opener keeps its existing focus. A rejected
candidate scrolled visually but lost recycled rows from the AT-SPI tree on reopen. The
fix disables delegate reuse only for paragraph styles. Both DPR groups passed 9 relevant
cases, and the controlled document stayed byte-identical. See
`.local/classic-vertical-ruler-preflight/styles-reveal/verification.json`.

The desktop Classic F11 route in `7e13a3c` follows the pinned Writer's observed cycle.
It opens Styles and focuses the current row, hides the whole Sidebar and returns focus
to Writer, then reopens Styles. This is a window shortcut for Writer's Linux/Windows mapping.
The private Linux production run kept the ODT byte-identical. Existing menu and rail checks
continued to pass. `133b4a7` keeps the opening row visible when the dock lays out at a
shorter final height. The related Wayland suite had 17 passing Qt Test functions with native
Fcitx registered separately. Both scoped DPR groups and Shared Core passed. The private 2×
Wayland output had only 640 logical px, so the desktop DPR2 shortcut checks used the owned
offscreen session. See `.local/classic-vertical-ruler-preflight/styles-reveal/f11-verification.json`.

The Styles actions menu in `67ff6a1` follows the pinned Writer's button and action order.
It reuses the existing typed paragraph-style creation and update paths, and shows Load Styles
from Template disabled. The private production run opened and cancelled the creation dialog,
saved an update from 12 pt to 18.5 pt, and saved 12 pt again after Undo. On a read-only document,
all three actions are disabled. Exact test source `7886d06` passed both targeted Wayland checks,
nine related cases at each DPR and Shared Core 11/11. Earlier focus and geometry observations
remain in `.local/classic-vertical-ruler-preflight/styles-reveal/styles-actions-verification.json`.
[Pinned action labels and order](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/dialog/templdlg.cxx#L928-L944).

`a8d72b1` gives the disabled row its own readable contrast role and uses the pinned
Simplified Chinese command labels. In the same private production menu, the disabled
label now renders with the muted text color and both enabled labels keep their original
text color. The open menu and opener accessible name retranslate at runtime, with
Escape still restoring focus. The pinned desktop reference gives the six family buttons
25×27 logical px accessibility bounds. Qt gives them 34×30. The same-window rail/F11
allocation measurements remain separate from those control sizes.
[Pinned Chinese command labels](https://github.com/LibreOffice/translations/blob/libreoffice-25.8.3.2/source/zh-CN/officecfg/registry/data/org/openoffice/Office/UI.po).

`a44dd4c` keeps the Compact Styles family buttons square at 30×30 logical px. With the
same ODT and 1280×864 private production client, Styles actions moved from a 4 px overlap
with the rail boundary to 12 px inside it. The Qt drag width sequence and the document bytes
matched before and after. The pinned KF6 Writer still reaches 211 logical px on this scene,
while Qt reaches 260 px. This leaves the minimum and first-open allocation to be verified
separately. See `styles-compact-controls-comparison.json` and
`styles-splitter-minimum-comparison.json` in the Styles evidence directory.
The first DPR2 group emitted the historical pending-incubation warning at engine teardown.
`3aac1db` adds a wait for zero queued objects after clearing the Styles list in that workflow.
The related DPR1 and DPR2 groups each then passed nine cases without this warning. The
original log remains in the evidence index, and the general teardown issue remains open.

`de19fdb` uses the Compact Styles action row's 228 px preferred width plus both 12 px margins
as the splitter floor. The real Qt pointer can reach 252 logical px with 30×30 family targets,
working actions, focus, and a remembered width after hiding and reopening. A forced 211 px
probe overran the Qt pane by 29 px. The independent KF6 width and Qt first-open width remain
separate measurements. See `.local/styles-splitter-content/verification.json`.

With `7caa8ca`, Ctrl+F5 invokes the existing View > Sidebar action and restores the editor on
hide. Linux private production evidence confirms that the expanded deck and width return on
the next invocation. The View menu renders the accelerator. Bare F5 and View > Navigator in
the pinned reference open a separate floating Navigator and focus the contents tree, including
when the rail's Navigator is already open.
[Pinned Writer accelerator table](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/officecfg/registry/data/org/openoffice/Office/Accelerators.xcu#L6455-L6465).

`876ebc1` provides that modeless window through View > Navigator and F5 and keeps the rail's
Navigator dock independent. The private production captures show both windows and verify return
to the prior Writer/rail focus, with the same document bytes and viewport allocation. Qt tests
also exercise a real page jump and invalidate the window when the document changes. The first
two F5 registrations were ambiguous within the Qt transient-window group. Later original failures
and the `5b7f4f4` focus synchronization are recorded in
`.local/styles-splitter-content/floating-navigator-verification.json`. Dock/undock, native window
decoration fidelity and unsupported Navigator categories remain open.

`41bc5e7` and `e6f5627` give Classic Writer a desktop pane cycle. Private production F6 goes
from Writer to Standard New, the Formatting paragraph-style editor, the expanded Sidebar,
and back to Writer. Shift+F6 reverses the cycle. Ctrl+F6 returns to Writer and preserves the
expanded deck. The modal and independent floating Navigator keep their own focus. The running
25.8.3.2 KF6 reference focuses Sidebar Deck Help, while Qt uses its existing Close Sidebar
Deck button. The controlled ODT bytes matched. Menu entry and arrow movement inside a toolbar
are separate work. [Pinned accessibility keys](https://github.com/LibreOffice/help/blob/libreoffice-25.8.3.2/source/text/shared/guide/keyboard.xhp#L36-L65).

The registered non-IME architecture suite passed 19 assertions and retained `DelegateModel::cancel`
and pending-delegate teardown warnings. Related Design Lab passed 11 cases at each DPR and Shared
Core passed 11. Scale-2 offscreen main-window tests passed. A transient-window focus failure in
that environment and the narrow-client failure using scale 2 with a fixed 1280 px private Wayland
output are preserved in `.local/styles-splitter-content/f6-pane-focus-verification.json`. Native
scale-2 floating focus and full CTest have no acceptance claim here.

`3325660` restores F10 access to the visible Classic File menu. The pinned KF6 reference and
the private Qt production window both open File without a selected item and remain there on
another F10. Right opens Edit and Down advances to an available row. Escape returns to Writer.
The real keyboard route also opens the existing file picker, cancels it and exits with the
same ODT bytes. The KF6 menubar anchor highlight and the picker language mix remain visible
differences. Related QML and keyboard gates passed at DPR 1 and 2. See
`.local/styles-splitter-content/f10-verification.json`.

The same replay exposed a separate editor defect. Bare Escape in a clean controlled ODT
showed an unknown unsaved state and a save prompt on quit. `01c7e19` keeps the native control
key and discards the Escape text payload. The production window now exits directly with identical
ODT bytes. A real typed edit retains dirty and Undo state after Escape. The original failures,
the ordered Format-menu measurement, and the final registered and DPR tests are in
`.local/styles-splitter-content/escape-verification.json`.
[Pinned LOK key payload contract](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/include/LibreOfficeKit/LibreOfficeKit.hxx#L243-L252).

With `6b27145` and `b38e8f1`, the desktop Properties dock shows Style before Character.
The order is the existing paragraph-style selector, Clone Formatting, Update Style, and New
Style. Private production applies `SampleStyle19` to the first paragraph, saves, and reopens
with the same text and unchanged second paragraph. Clone Formatting can be cancelled with
Escape. New Style initially opened while focus went back to Writer; the final route focuses
the name field and returns focus to Writer on cancel. The Chinese Style title follows the
pinned Sidebar translation. [Pinned panel order](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/officecfg/registry/data/org/openoffice/Office/UI/Sidebar.xcu#L407-L440) · [Pinned controls](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/uiconfig/ui/sidebarstylespanel.ui#L25-L95).

The matched DPR1/2 Properties and Styles runs pass with no QML warnings. The broader DPR1
sequence passes assertions and still reports a pending delegate at teardown. Both logs and
the real focus and ODF evidence remain in `.local/styles-splitter-content/properties-style-verification.json`.
Edit Style and the native panel-title options remain open.

`0db84f0` restores keyboard movement inside Standard after F6. The pinned KF6 and Qt
production results agree on the New, Open, Save and Open sequence, Home, and Escape back to
Writer. Qt End reaches its existing More commands button. The pinned KF6 scene had Draw
Functions at the end. In Qt, Return on the reachable Open command opens the real picker and
cancels with unchanged ODT bytes. Accessibility focus, overflow and the nearby toolbar/menu
tests are in `.local/styles-splitter-content/toolbar-keyboard-verification.json`.
[Pinned toolbar keyboard guide](https://github.com/LibreOffice/help/blob/libreoffice-25.8.3.2/source/text/shared/guide/keyboard.xhp#L63-L81).

The first overflow regression read two clipped entries before the toolbar was rendered and six
entries after opening the menu, on both the preceding QML and this feature. `df8bc29` keeps the
exact row and order assertions and samples after rendering. Both DPRs then passed all four
related Design Lab cases. The two original failures and the teardown warning remain archived.

`040994a` gives the Properties body its own scroll area when the window is short. At 500
logical px client height, pinned KF6 Writer (1165 px wide) exposes a separate Sidebar scrollbar.
The previous Qt window (1280 px wide) clipped Bullets and Numbering. In the repaired production
window at 1280×500, dragging down exposes both controls, dragging back returns to the top, and
Tab into Bullets brings it into view. The original ODT bytes are identical. The wheel test also
checks that sidebar scrolling leaves the document offset, epoch and dirty state intact. The
first two synthetic reverse-wheel failures lacked event timestamps, and an initial Design Lab
invocation omitted the fixture directory. Both are retained with the before/after PNGs and
the passing Wayland, software scale 2, Design Lab DPR1/2 and Shared Core results in
`.local/styles-splitter-content/short-properties-verification.json`.

`fd35d3b` closes the measured Escape gap on Formatting tool buttons. The pinned KF6 and
Qt production rows agree on the path from F6 to paragraph style, Update, New, family, size,
Bold and Italic when those actions are enabled. KF6 Escape on Italic returns to the document;
the preceding Qt build kept the button focused. The fixed build returns focus to Writer. The
typed size still cancels on Escape and applies on Enter. A keyboard-only save and reopen
shows 20 pt in the selected first paragraph and 12 pt in the unchanged second paragraph.
The independent ODF inspection resolves the fixture's implicit default and the saved automatic
paragraph style. The DPR2 paragraph-style assertions pass, with a pending-delegate warning at
teardown reproduced using the previous product QML and the same test binary. The DPR2 font
and overflow cases pass without QML warnings. Earlier observer failures and raw logs remain under
`.local/styles-splitter-content/formatting-escape-verification.json`.
[Pinned Writer ToolBox key handling](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/vcl/source/window/toolbox.cxx#L4077-L4092).

`a66d0df` follows the pinned KF6 Formatting movement from Bold right to Italic, left to Bold,
then left into Font Size. An additional arrow key stays in the editable field, and the Qt
regression asserts that the caret moves inside the existing value. The earlier real Qt build
stayed on Bold. Both Qt captures kept the controlled ODT unchanged. Existing Standard Home/End
and Formatting Tab/Escape remain covered. Representative production and DPR evidence is in
`.local/styles-splitter-content/formatting-arrows-verification.json`.

`e486b7b` follows the pinned KF6 Open split button's Down key into the live Recent Documents
list without an initial selection. Escape restores focus to the primary Open button. Enter
there still opens the ordinary file picker. An isolated Qt journey observed a real controlled
ODT in the menu and returned with identical file bytes. The keyboard path shares the existing
pointer menu and its document guards. Native KF6's additional recent-menu actions remain
outside this slice. Evidence is in `.local/styles-splitter-content/standard-open-down-verification.json`.
[Pinned ToolBox drop-down behavior](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/vcl/source/window/toolbox.cxx#L3940-L3981).

The pinned native Template Styles dialog was opened and cancelled over the controlled ODT.
In a separate owned helper session, the documented FileName and text-style Flags imported
LMImportedStyle into the ODT without altering its text. One Undo moved Insert file to Redo,
yet the independent post-Undo ODT still contained LMImportedStyle. This action is PARKED
until the native history and saved-document behavior can be reconciled. See
`official-load-styles-preflight` and `native-load-style-undo` in the same evidence directory.
[Pinned command arguments](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/sdi/swriter.sdi#L3929-L3938).

在实际私有窗口逐次 F6 后，固定 25.8.3.2 KF6 能在 Standard 的 New、Formatting 的段落样式、
Sidebar 的帮助按钮持焦点时保存。Qt 基线三处只能用工具栏按钮写出对同一八页 ODT 的单字符修改。
`8821cab` 与 `6c8ef92` 经现有 Save 命令修复三个路径，正常刷新保留焦点。
隔离 QML 验证每次仅分发一次、Go to Page 模态不分发、重开读回；
独立私有生产测到 Sidebar 在只读时保持初始字节。exact `6c8ef92` 两档 DPR 各 9/9，
完整授权注册 36/37 唯一已知 Save As 预选失败。证据 `.local/classic-writer-table-ux/save-pane-preflight/exact-all/verification.json`。

### Classic Word Count status entry（2026-11-18）

固定 25.8.3.2 在受控文档的状态栏字数上单击即可打开 Word Count，原 Qt 同位置只显示
native 文本。产品 `37a5e41` 用同一 `writer.wordCount` identity 接回原有快照对话框。
隔离生产窗口实测 15 字词、46 字符，Esc 回正文后 Ctrl+A 并再次打开可见相同选区统计，
受控 ODT 字节一致。已有 Tools 菜单、native 数据与只读边界继续适用。
精确测试 `6a39804` 两档 DPR 各 **6/6**、Shared Core **11/11**，覆盖 Tab/Space、真实鼠标、
狭宽布局、Accessible 与 zh_CN 切换。首次 DPR1 在刚可见时分隔线仍为 0 宽的失败保留，
修正测试时仍要求呈现为 1 px。快照入口验证通过，modeless 实时更新继续 **DEFERRED**。
本切片完整 CTest **NOT RUN**，精确 PNG 和日志见
`.local/classic-vertical-ruler-preflight/word-count-status-verification.json`。

### Classic Page Number status entry（2026-11-18）

固定 Writer 25.8.3.2 的状态栏页码单击打开 Go to Page，输入 3 跳到第三页。
原 Qt 此处只显示原生页码。产品 `7a2d6d0` 接通同一 `edit.gotoPage` identity，
复用现有 typed physical-page navigation 和焦点复位。生产隔离验证状态栏单击、第三页正文、
native 页码变化和原 ODT 字节不变。两档 DPR 各 **11/11**、Shared Core **11/11**，覆盖状态栏
Tab/Space、只读、页码边界和相邻的 Word Count 路径。此切片完整 CTest **NOT RUN**；
状态栏右键书签和 VCL 精确滚动位置继续独立。PNG 和原始记录见
`.local/classic-vertical-ruler-preflight/page-number-status-verification.json`。

## Classic desktop text-context side cascade — 2026-11-03

固定 Writer 25.8.3.2 `text.xml` 的 Character、Paragraph 与 Paste Special 是正式桌面右键子菜单；
同版本 `MouseSettings::mnMenuDelay=150` / `MenuFloatingWindow` 已固定菜单 hover 与逐层返回合同。
source `b5ec5b68c697a64cf05bb09fd741e125f861cbbb` 让 desktop text-context root 复用既有
menubar first/second side cascade：父层持续可见，hover 延迟打开且不抢 keyboard focus，普通父行延迟
关闭 child，Right / Left / Escape 逐层打开/返回；310 logical px 保留完整标签和快捷键。390 px phone
继续用 Back/title page；官方 occurrence、命令顺序、Registry authority 与 dispatch 均未改变。

强门还暴露两个相邻真实缺陷：`babe10d` 的 Styles menu test 将当前 `ListView` 留为空指针；About 在
先前文档已经关闭时把 `DocumentSession` 保留的诊断 runtime identity 显示成活动 engine。source
`0e0b1969d0544a4ef6f47b5fed819d1b09f0121b` 恢复真实渲染列表查找；source
`66036824ee11ddffc34ad6c8d3dbdd5172bf025b` 只在 document ready 时向 About 暴露 runtime identity，
并用 open → close → no-document About 覆盖缓存边界，未清空底层诊断值。

exact source 的 DPR1 / DPR2 相关路径各 **10/10 PASS**、各 20 captures、`qmlWarnings=[]`；完整
Design Lab **214 PASS / 1 known Save As failure / 1 expected fullscreen skip**、922 captures、
`qmlWarnings=[]`；Shared Core Smoke **11/11 PASS**。产品 source `b5ec5b6` 的同批 Foundation Safety
**29/29**、Logic Hardening **79/79** 通过。此前 720 秒 timeout、Styles/About/Save As 失败、三次错误
focus 假设与一次补测编译失败均保留为负证据。索引：
`.local/classic-context-side-cascade-exact-6603682/verification.json`。native Fcitx **NOT RUN /
HUMAN-GATED**；完整 arbitrary-depth context cascade、跨 toolkit 视觉验收和整体 Classic 仍为
**PARTIAL / REVIEW_PENDING**。

## Format > Watermark source-only preflight — 2026-11-17

固定 LibreOffice Writer 25.8.3.2 tag 对应 commit
`8ca8d55c161d602844f5428fa4b58097424e324e`：官方 `watermarkdialog.ui` 定义 Text、Font、
Angle、Transparency、Color 五个字段；`.uno:Watermark` 使用 typed `SfxWatermarkItem`，readonly 时
禁用，并由 Writer shell 提供当前状态。Core `SetWatermark()` 会遍历全部 page styles，按需启用 header
并创建、替换或删除 watermark shape；`GetWatermark()` 返回第一个实际使用的 page-style watermark。

该实现路径没有在 `SetWatermark()` 周围建立显式 Undo transaction，上游现有 UITest 也只覆盖重新打开
对话框后的值，没有覆盖 Undo/Redo。当前会话又没有 active-host matching Human gate，因此真实
history、dirty、readonly、save/reopen、ODF 与异常退出均 **NOT RUN / HUMAN-GATED**。该可见入口保持
**PARKED**；`RESUME WHEN` 是在 test-owned private harness 中证明 exact Undo/Redo、dirty/clean、
readonly、save/reopen、ODF 与安全 teardown，不以 raw generic UNO 或乐观 UI 状态替代。

## Format > Align Text horizontal aliases — bounded machine v1 — 2026-11-17

官方 Writer `view2.cxx` / `viewstat.cxx` 在 text context 中把 `.uno:CommonAlignLeft`、
`.uno:CommonAlignHorizontalCenter`、`.uno:CommonAlignRight`、`.uno:CommonAlignJustified` 精确映射到
paragraph left/center/right/block slots；vertical Top/Center/Bottom 仍属于 object/table context。source
`0302daeeb8f21a106a9a64ca96007939975d053b` 因而只把四个水平 menu identities 连接到既有
`writer.alignLeft/Center/Right/Justify` typed Registry，复用已经验证的 native boolean、mixed
fail-closed、Undo/Redo、dirty、save/reopen 与 readonly contract；三个 vertical 条目保持 disabled。

受控 `private-gui-batch` lease 下，native Formatting workflow **3/3**、真实 Classic
menu/reference/separator **5/5**、DPR1/DPR2 各 **3/3**、Shared Core **11/11** 通过。证据覆盖
mouse/keyboard/focus/Accessible、checked/mixed、readonly、Undo/Redo、dirty、save/reopen 和 helper lifecycle；
private offscreen launcher 拥有 bus/XDG/HOME/profile，未启动 compositor/Fcitx，且清理全部 owned
processes。DPR1/DPR2 的 menu PNG 均已实际查看，水平四项可用并显示 checked state，三个垂直项保持
disabled，未观察到裁剪。

exact-source `9570410` 的完整 Design Lab 为 **219 PASS / 1 FAIL / 1 SKIP**；唯一失败是早于本
Feature 且已登记的 Qt Quick Save As post-Ready picker，Fullscreen 由独立 private-Wayland gate 覆盖。
第一次人工 launcher 执行漏传 pinned dictionary 时 Spelling/Thesaurus 正确 fail closed；带正式 CMake
注册 OXT 的针对性执行 **4/4 PASS**，完整 Design Lab 两项也 PASS。这一负证据保留，不被
后来 PASS 抹去。Human/Reviewer 整体 Classic 视觉验收、RTL/protected/HTML-special 与三个 object/table
vertical 工作流仍 **PARTIAL / NOT IMPLEMENTED**。

## View > Page Layout 原入口 — bounded machine v1 — 2026-11-17

Writer 25.8.3.2 `menubar.xml` 在 View 菜单 order 2 放置 `Page Layout` 子菜单，内部依次是
`.uno:SinglePagePerRow`、`.uno:MultiplePagesPerRow`、`.uno:BookView` 三个 radio 项。产品
source `df2d26195e9d9cfcc32c9f419d92c29ad30ac972` 保留这些官方 identity、顺序和 label，
只在显示层映射到已有 `document.viewLayout` typed API：Single → `single`、Multiple →
`automatic`、Book → `book`。没有新增 raw UNO dispatcher，没有从 `getPart()==0`、菜单文本
或最后点击状态猜测 Writer 物理页/排列。

exact validation source `417e5a0337569d6a0c71ba70cc221681bb50ae64` 下，ViewLayout/history domain
**4/4 PASS**，native stale/foreign/invalid/readonly/geometry/helper-restart workflow **3/3 PASS**，真实
production View menu 在 DPR1 与 DPR2 各 **3/3 PASS**，Shared Core Smoke **11/11 PASS**。生产菜单
回归通过鼠标选择 Single、键盘 Return 选择 Book、再用鼠标恢复 Multiple，同时检查
radio/checked、focus restore、Accessible checkable/checked、readonly 及 dirty/history 不变。DPR1
1280×820 PNG SHA256 为
`c0a8b1b955cab7cc01bd9268ed4f92341ac32dda7c74e751aba5ea6a580916ad`；DPR2 2560×1640 PNG
SHA256 为 `287313026f6ccc919758f48107304d5c6c7e162ef28681353c7ae83dd627d014`，两张均已
实际查看，三项完整可见、Multiple checked、未观察到文字或 popup 裁剪。

首次真实菜单执行暴露测试 helper 只用 `QObject::findChildren` 无法可靠发现 QQuick Repeater
visual children，因此明确失败；测试修正为从 `window->contentItem()` 递归遍历
`QQuickItem::childItems()` 后才重跑 exact-source。更早把该回归放进超大 `DesignLabTests.cpp`
的路径导致单个 `cc1plus` 约 3.1 GiB RSS 与 swap 压力，已取消并迁到较小的
`ValidationTests` 套件；这些负证据不被最终 PASS 抹除。native fault path 仍记录
`LOK helper did not acknowledge resource shutdown` warning，测试本身通过且后续重启成功，没有隐藏 warning。

所有 QGui 运行都通过 test-owned private bus/KWin/XDG/HOME/profile，没有启动或观察 Fcitx，
也没有访问宿主 session bus；这不扩大为 host zero-interference 实测声明。完整 CTest、Human/
固定 Reviewer 主观验收、Normal View / Web View 与整体 Classic 仍
**NOT RUN / REVIEW_DEFERRED / PARTIAL**。

## Properties Sidebar Paragraph direct controls — bounded machine v1 — 2026-11-18

Writer 25.8.3.2 `svx/uiconfig/ui/sidebarparagraph.ui` 与 `Sidebar.xcu` 固定了 Properties deck 中
Paragraph panel 的 alignment、direction、spacing、indent 与 list 分组。产品 source
`d01c3ffc6709ec766712627475d80fa51ef52183` 在既有 alignment/list controls 旁加入 LTR/RTL、
paragraph spacing increase/decrease 与 indent increase/decrease；它们全部复用已验证的
Command Registry/native state，不新增 raw UNO、命令身份或 document semantics。indent controls 仍服从
既有 list-context authority，普通段落下 disabled 不被包装成能力。

exact-source private-offscreen Properties workflow 在 DPR1 / DPR2 各 **3/3 PASS**、各生成 6 张受控
PNG；相邻 collapsed rail 与 Sidebar menu mouse/keyboard 为 **5/5 PASS**，Shared Core Smoke 为
**11/11 PASS**。ready、Touch zh_CN 与 formatted 代表图已实际查看，新增控件未裁剪，真实 checked/
disabled state 可见；两次 DPR 报告均为 `qmlWarnings=[]`。验证覆盖 mouse、focus、Accessible、readonly、
dirty/history、save/reopen 与既有 helper lifecycle，private run 拥有 bus/XDG/HOME/profile、没有启动
compositor 或 Fcitx，也没有观察宿主 bus。完整 Paragraph/Properties/Sidebar 与 Human/Reviewer 视觉验收
继续 **PARTIAL / REVIEW_DEFERRED**。

## Visible-surface preflight boundaries — 2026-11-18

`View > Show Boundaries` 的固定 runtime native preflight 在初始查询与一次 dispatch 后都得到空 state；
negative evidence 保存在 `.local/show-boundaries-preflight.txt` 与
`.local/show-boundaries-preflight-after-dispatch.txt`。没有 authoritative checked state 时，最后点击或
action receipt 不能成为产品状态，故入口继续 **PARKED**。

官方 `Sidebar.xcu`、`sidebarquickfind.ui` 与 `QuickFindPanel.cxx` 表明 Quick Find deck 至少需要 query、
options、逐项 result identity/snippet、page grouping/count、selection 与 navigation。当前 typed Find All
只返回 aggregate count/bounds，无法建立真实 result list 或导航，因此该 deck **PARKED**；既有 Find Bar
继续是真实工作流，但不能冒充完整 Quick Find deck。

Properties Sidebar Line Spacing popup 的两次有界实现尝试分别因测试无法发现 Popup children、以及真实
点击后 popup 未保持 visible 而失败；负证据保存在
`.local/classic-properties-paragraph-line-spacing/targeted.txt` 与
`.local/classic-properties-paragraph-line-spacing-2/targeted.txt`。该未验证增量已完整回退并标记
**DEFERRED**；Formatting toolbar/menu 中已有的真实 1 / 1.5 / 2 Line Spacing 工作流不受影响。

## Classic Character Western Size 的真实输入

固定 LibreOffice Writer 25.8.3.2 可直接输入 `13.7`。Qt 原入口曾改选 `72 pt` 预设。
`d80f5ae` 保留原有字号下拉和 native staged apply，接受 2–999.9 pt 的有界 Western 值。
固定 LOK 预检证实，如果上一笔停留在 Font Effects，原生对话框直接接收 typed size 会丢弃修改。
提交现在先切到 Font 再发送 editable size。Qt 生产窗口先设置 Outline，再通过鼠标写入字号。
受控 ODT 只修改选中的 Alpha，原有 Outline 保留，重开读回 13.7 pt。DPR1/DPR2 各 7 项也覆盖
Tab、Accessible、非法数值、撤销/重做及保存。原生失败、旧截图和 exact-source 索引见
`.local/classic-writer-table-ux/character-custom-size-preflight/font-tab-exact/verification.json`。

授权注册回归 36/37，唯一失败仍为已知 Qt Quick Save As 预选。完整 DPR2、native Fcitx 与
独立 Asian/Complex 字号编辑未验证。Classic/Writer 继续 PARTIAL。

## Properties Sidebar Line Spacing 有界入口

固定 Writer 25.8.3.2 可在 Properties > Paragraph 打开行距预设及 Custom Value。实际鼠标和
Escape 截图见 `.local/classic-writer-table-ux/sidebar-line-spacing-reference/exact-layout/verification.json`。[固定版工具栏打开逻辑](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/source/sidebar/paragraph/ParaLineSpacingPopup.cxx#L32-L63)。

Qt 源码 `477bf05` 在桌面 Properties 中复用现有 Classic 行距菜单及 1、1.5、2 的实际命令状态。
鼠标打开后 Esc 回正文，键盘打开后回到侧栏触发钮。切换文档或隐藏触发钮会关闭旧菜单，
只读时入口不可用。新菜单宽度按原有字体、列和标题测量，禁用的 1.15 保留完整标签。
当前段落应用 1.5 后，独立 ODT 检查只在 Alpha 段落发现 `150%`。已保留初次真实鼠标
回焦失败及 180 px 时裁剪禁用项的截图。授权注册 36/37，唯一已知 Save As 预选失败，
相关 DPR1/DPR2 各 7/7，Shared Core 5/5，Writer 格式 169/169。完整 DPR2 和 native Fcitx 未运行。

1.15 的侧栏/工具栏选中态、Custom Value 与窄屏侧栏入口仍待验收。在 `477bf05` 检查点，
Tabs 的直接确认路径处于独立原生预检阶段，旧 New/OK 失败仍保留。完整 Classic 保持 PARTIAL。

## Paragraph Tabs 新增单项

固定 Writer 25.8.3.2 的制表位页包含位置、类型、前导符和编辑按钮。
源应用先读取原生位置表和英寸单位，保留同一可写段落的事务。
固定版确认对话框会提交待添加的位置。调查使用直接 OK 路径，旧 New/OK 后停在 1.50 in 的记录保留。
[固定版确认逻辑](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/cui/source/tabpages/tabstpge.cxx#L142-L153)。

`b0c4ca9` 在现有 Format > Paragraph 提供一次新增左对齐、无前导符的位置。输入 1.25 英寸、
Tab 到「确定」并按 Return 的私有生产走查保存了正确的 ODT，其他段落保持。撤销、重做和重开后
核对了原生读回，保存结果另由独立 ODT 检查确认。保留首版 Enter 不触发及宽输入框实图，以及原版和正式窗口的截图。
证据：`.local/paragraph-tabs-refresh/exact-product/verification.json`。DPR1/DPR2 各 4/4，Shared Core 5/5，
Writer 格式 170/170，授权注册 36/37，唯一失败是已知 Save As 预选。完整 DPR2 和 native Fcitx 未运行。

本切片无既有行编辑、删除、类型/前导符或与其他页同时提交，遇到不支持的原生单位和模式会关闭该页。
完整的段落对话框与 Classic 保持 PARTIAL。

## Paragraph Proportional 行距

固定 Writer 25.8.3.2 的 Indents & Spacing 在选择 Proportional 时显示独立的百分比数值。
固定版原图、137% 与 143% 的原生读回，以及 115% 读回 1.15 Lines 的结果均保留。
[固定版模式写入逻辑](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/cui/source/tabpages/paragrph.cxx#L135-L176)。

`13de6f3` 在当前可写段落复用现有事务，支持原生范围内且最高 300% 的整数百分比。
生产窗口用鼠标选择模式，Tab 进入数值，输入 137 并按 Return 确认。独立 ODT 核对
当前段落的 `fo:line-height="137%"`，相邻段落保持。回归验证 143% 撤销/重做、
115% 归一为原预设、只读、重开和保留现有制表位。首次窄窗测试在弹窗初始聚焦完成前
发送鼠标操作而未打开下拉。首次整编也发现数值查询函数覆盖了 Qt 内置间距信号，已改名。再次打开时也发现延迟的初始聚焦会重置已选择的页签，已保留实际点击的页签。保留截屏和警告，验证仍用真实鼠标和键盘。记录见 `.local/paragraph-proportional-preflight/character-focus/exact/verification.json`。

DPR1/DPR2 相关各 6/6，Shared Core 5/5，Writer 格式 171/171。
授权注册两轮分别捕获第四次段落菜单未就绪和 Character 的首次 Tab 焦点回退。
同一私有生产窗口的四次打开已通过。最小复现里，Character 从 Font 移到 Style 后，
旧延迟初始化把焦点抢回；修正后已在生产窗用键盘从 Font 到 Style、Size，并保存读回 13.7 pt。
新精确源码重跑全部 37 个授权注册，唯一保留失败是既有 Save As 预选。
固定 Reviewer 尝试超时（REVIEW_PENDING），没有发送资料。完整 DPR2 和 native Fcitx 未运行。
At least、Leading、Fixed 与 Sidebar Custom Value 保持原有边界。

## Table Properties 的整表对齐与宽度

固定 Writer 25.8.3.2 的 [Table Properties](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/ui/tableproperties.ui)
和 [Table 页](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/ui/formattablepage.ui)
提供五页结构和绝对宽度。产品 source `8227d86c4152880828bf294c1f318cc6e7245b67` 从原 Table 菜单及底栏打开同一对话框。当前普通可写
单层表格支持 Automatic 与 Center 绝对英寸宽度。名字只读，Columns、相对宽度及其它对齐暂未实现。
原有单元格边框、背景与垂直对齐保留相应页签。

固定版同机参考、实际生产鼠标/键盘、DPR1/2、保存及读回证据见
`.local/table-layout-visible-preflight/exact-fixed-focus/verification.json`。生产 ODT 位于受控隔离目录，只写测试文件。
输入 4.50、保存 4.5in、重开显示 Center／4.50，表格仍为 2×2；测试覆盖可写范围、只读、旧 epoch、
重复票据、撤销/重做及 helper 失败。底栏进入边框页后 Tab 到 None。隔离注册 37/38，
Save As 预选仍失败。完整注册首组结算 36/38，既有全屏第二次快捷键时序问题复现并保留；
同源独立注册复验、生产真实键盘三次进入/退出及基线对照通过，限定结论 37/38。
native Fcitx 与完整 DPR2 NOT RUN。原版 Spacing、Relative、文本方向、
其它对齐、表格重命名及主观视觉复核将继续保持各自 PARTIAL／PARKED 边界。

## Paragraph 的 At least 和 Fixed 行距

固定版 Writer 分别保存最低行高及固定行高。产品 source `2b696bb86dee10dbce3e8b8e9386926daf8938d6` 接通原
Format > Paragraph 的两种英寸绝对行距，通过同一原生字段验证当前值、提交和读回。[固定 Writer 源码](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/cui/source/tabpages/paragrph.cxx#L135-L176)

实际使用鼠标选模式、Tab 进入字段、输入 0.28／0.42、Tab 到确定，
保存后分别确认最低及固定 ODF 属性，Beta 不变。后端另验同一模式再编辑、撤销/重做、只读及旧票据。
DPR 1/2 专项为 5/5 及 5/5，Shared Core 5/5。证据见 `.local/paragraph-absolute-spacing-preflight/exact-layout/verification.json`。
保留展开期间的 DPR 2 测量负例及测试驱动的无障碍代理失效记录。Leading、其它度量单位、
复杂段落及 Sidebar Custom Value 仍 PARTIAL。完整 DPR 2 和 native Fcitx NOT RUN。

## Paragraph Tabs 的单项删除

[固定 Writer 源码](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/cui/source/tabpages/tabstpge.cxx#L443-L489)
表明删除只更新当前对话框草稿。Qt source `5018c747b06d71baa9e03a59711eeabe66956acb` 让原 Tabs 列表支持鼠标和键盘选中，
在同一原生窗口返回确切的剩余位置（包括空列表）后才确认应用。私有生产窗真实选中 2.00 in、删除、
Esc 取消，再删除、确认、保存和重新打开该页，1.00 in 保留，一次撤销恢复两项。Writer 独立 ODT 回归另覆盖
删除最后一项、过期票据、只读、撤销/重做和未改动其它段落。两档专项各 5/5 和 Shared Core 5/5。
证据和初次测试负例见 `.local/paragraph-tab-delete-preflight/exact-delete/verification.json`。Delete All、改变已有位置、类型和前导符继续 PARTIAL。

## Table Properties 的双列居中固定宽度

[固定 Writer 的 Columns 页](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/ui/tablecolumnpage.ui)
和 [列宽补偿实现](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/ui/table/tabledlg.cxx#L910-L947)
给出关闭两个自动调整选项时的总宽保持行为。Qt source `1cd61bd05d01763d5d48cc1569a93581f6b2872f` 依据此行为接通两列编辑、保持总宽，
并用同一原生窗口两项回报确认草稿，最后重开核对真实值。实际生产分别录入第一列 1.75 和第二列 3.00 in，
另一列得到 2.75 和 1.50 in。Esc 保持文件字节，确认保存后的两份 ODT 均保持原文字、结构和 4.50 in 总宽，
一步撤销回到两列各 2.25 in。两档专项各 3/3，通过原入口、键盘、可访问名称及返回正文焦点。
证据见 `.local/table-columns-visible-preflight/exact-columns/verification.json`。自动宽度微小几何漂移、早期原生重开页签及尾随零误判均保留。
适应表格宽度、按比例调整、复杂结构、其他对齐的列宽设置及完整视觉验收仍 PARTIAL。

## Table Properties 的双列固定宽度左／右对齐

[固定 Writer 的 Table 页](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/ui/formattablepage.ui)
定义六种对齐。Qt source `64789df29f66ea6b27c9737dfce869c6a2ef057d` 接通确证为两列绝对宽度时的 Left / Right、回 Center
和原有 Automatic 入口。切换固定对齐时，仅发送原生单选项，确认两列和总宽均保持。
隔离生产由鼠标选择、Tab 到 OK 后回车，并用 Esc 取消一项草稿。确认后分别保存 Left / Right，一步撤销恢复 Left。
独立 ODT 验证表名、正文及表外文字不变，列宽仍为 1.75 + 2.75 in，总宽 4.50 in。原生四个 Automatic 起点
的失败仍保留。From left、Manual、相对宽度、复杂列宽与完整对话框视觉仍 PARTIAL。
证据见 `.local/table-horizontal-alignment-visible-preflight/exact-alignment/verification.json`。保留首次无障碍名称失败及候选证据写入失败。
