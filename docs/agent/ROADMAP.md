# 项目依赖与进度

## Phase 2 active roadmap（2026-12-25）

当前 active direction 已从 Classic command/surface completion 转为 **LibreOffice Engine Modernization**。下方原 Classic 大图继续保留，作为 Phase 1 已验证能力、PARTIAL/PARKED 边界和历史依赖图；它不再是自治 Agent 的默认任务生成器。

Phase 1：Writer 25.8.3.2 Classic Frontend Replacement Validation  
状态：**FEATURE-FROZEN / regression-maintained / historical conformance baseline**

下列序列描述 **Phase 2 开发主线**。默认开发构建使用受控 26.8.3.1；25.8.3.2 保留为差分对照。当前版本和验证身份以
[STATE](STATE.md) 为准。

Phase 2 当前执行序列：

```text
M0-T  Test Architecture Refactor                      DONE (33aa49c / SEALED)
  ↓
M0    Classic evidence freeze / transition seal       DONE (2df5dd3 + M0-T equivalence seal)
  ↓
M1    Writer ordering and 26.8 migration             PARTIAL / PROMOTION BLOCKED
      M1-1 stock path decision                        NEGATIVE SEALED
      M1-2 Linux Kit unipoll lifecycle                SEALED / Linux SVP only
      M1-3 Modern helper differential                 SEALED / isolated helper only
      M1-4 Initial model read-only veto               SEALED / isolated helper only
      M1-5 Writer count snapshot                      SEALED / query only, Undo FAIL
      M1-6 Writer single-step history receipt           SEALED / selected Tab FAIL
      M1-7 Selected text and table navigation           SEALED / bounded Kit path
      M1-8 Grouped typing at owned savepoints           SEALED / BOUNDED
      M1-9 Selected history and intervening edits       SEALED / BOUNDED
      M1-10 Writer word-count consumer                  SEALED / BOUNDED
      M1-11 Annotated Writer documents                 SEALED / BOUNDED
      M1-12 Writer document properties                 SEALED / BOUNDED
      M1-13 Writer export components                   SEALED / PARTIAL
      M1-14 Editing after export                       SEALED / BOUNDED
      M1-15 Writer formatting differential             SEALED / PARTIAL
      M1-16 Writer size state at range boundaries      SEALED / BOUNDED
      M1-17 Writer paragraph controls                  SEALED / PARTIAL
      M1-18 Cross-reader explicit alignment            SEALED / BOUNDED
      M1-19 Legacy paragraph direction                 SEALED / BOUNDED
      M1-20 Writer restart after uncertain edits       SEALED / BOUNDED
      M1-21 Writer selection and history snapshots     SEALED / BOUNDED
      M1-22 Writer page style status                   SEALED / BOUNDED
      M1-23 Modern executable on the 26.8 candidate    SEALED / BOUNDED
      M1-24 Compiled Writer lifetime and capture       SEALED / BOUNDED
      M1-25 Writer character selection snapshot        SEALED / BOUNDED
      M1-26 Typed character-state consumer              DONE / SEALED
      M1-27 Dialog-free Character basics transaction    DONE / SEALED
  ↓
M2    Engine RFC 0.1                                  DONE / SEALED
      M2-1 Manifest-bound Engine capability admission   DONE / SEALED
  ↓
M3    Authoritative Character Formatting State slice  DONE / SEALED
      M3-1 Dedicated Writer character-state getter      DONE / SEALED
  ↓
M4    Operation Receipt / Transaction slice           DONE / SEALED
      M4-1 Character transaction-local history receipt DONE / SEALED
  ↓
M5    Stable Object Identity slice                     DONE / SEALED
      M5-1 Current Writer field opaque identity        DONE / SEALED
  ↓
M6    Dialog-free semantic operation                   DONE / SEALED
      M6-1 Identity-correlated selected-field update   DONE / SEALED
  ↓
M7    Engine VCL / Geometry                            DONE / SEALED
      M7-1 Authoritative visible-page geometry         DONE / SEALED
      M7-2 Visible-page-correlated ruler geometry      DONE / SEALED
  ↓
M8    Rendering Transport v2                           ACTIVE
      M8-1 Viewport-correlated render receipt preflight DOING
  ↓
M9    Rust Engine Host                                 FUTURE
  ↓
M10   Hybrid Scene experiment                          FUTURE
```

M0-T（commits `538c6ec..33aa49c`）已完成全部测试架构拆分、7 项等价验证（`607/607` pre-split 槽位与 `96/96` `_data` 映射、`0` orphan、`17 -> 44` 测试可执行文件、`43 -> 124` CTest、最大单测文件 `28,592 -> 3,386 LOC`、最大 CTest watchdog `2,400s -> 390s`、normal/fault 严格分离、保留既有负证据、suite-owned 不可变证据路径与实测 `-j2` 并行）、独立 Reviewer `APPROVE` 与 Adversarial Challenger `CONFIRM_CORRECT` 签字及治理封版；生产头文件仅增 8 行窄 `friend struct` 测试访问声明（`document/DocumentSession.h` +4、`engine/LibreOfficeEngine.h` +4），零产品行为、runtime baseline（历史固定 TDF 25.8.3.2 `8ca8d55c`）或 Core 语义变更。Human 已于 2026-12-06 审阅并接受 M0-T 封版检查点，解除此前的 M1 前停止边界并授权 Phase 2 持续自治；永久 `GOVERNANCE_ROLLOVER` 生命周期（`READY → CONTRACT → DOING → VERIFY → SEALED → GOVERNANCE_ROLLOVER → NEXT_BATCH_SELECTION`）已落盘，`docs/agent/STATE.md` 为唯一权威可变指针，本文件（`docs/agent/ROADMAP.md`）维护有序里程碑状态与依赖。**M1（Stock LibreOffice 26.8.3 Migration）** 已在精确上游 `libreoffice-26.8.3.1` / commit `861effc5289d539f15c4c18d1ba8579ffd78728b` 上完成当前有界差分与 M1-25..27 additive Engine slices，并因 Production Promotion 的完整强门禁保持 `PARTIAL / PROMOTION BLOCKED`；M2 manifest admission、M3 dedicated Character state getter、M4 Character transaction-local receipt、M5 current-field identity、M6 identity-correlated semantic operation 与 M7 authoritative page/ruler geometry 均已封版；当前激活 **M8（Rendering Transport v2）**，从 M8-1 viewport-correlated render receipt preflight 开始。26.8.3.1 已进入 main 开发基线，25.8.3.2 保留为历史 conformance/differential 对照。

M1-1 的原版路径否定结论和 M1-2 的 Linux SVP 局部结果已封存。两版公开 Kit 与 M1-3 实验 helper 在普通表格和编号段落的 ODT 保存与重开结果一致。M1-3 补齐原版 Word 过滤器后通过 DOCX 验证，保留初次装配失败。M1-4 已验证首次只读拒绝和异常重启的独立配置，保留旧包误报与模型补丁单独应用时的恢复失败。M1-5 已验证无原生对话框的计数快照，保留撤销回执失败。M1-6 只封存单步历史结果，不改变整体 M4 状态。M1-7 在实验包修复重做后换格双写。M1-8 在 Kit 保留普通连续输入的保存点。M1-9 在单写者路径拒绝按键或文本粘贴前的旧菜单。M1-10 将 M1-5 的计数接回现有窗口。M1-11 补齐批注阅读验证并修复绘制偏移。M1-12 在实验包用受限快照恢复四字段，两个版本验证逗号输入。M1-13 实验包恢复 PDF、EPUB 和 HTML 组件，保留降采样蒙版差分。M1-14 验证导出后能否继续编辑。两版均可立即继续输入。M1-15 已验证移动光标后的字号操作，字符窗口仍有缺口。M1-16 修复字号跨界显示，保留同会话重启预期冲突。M1-17 在同版恢复段落对齐显示。跨版本隐式 RTL 仍有差异。M1-18 显式对齐互读通过，禁止在方向命令后隐式追加编辑。M1-19 仅保留 X 对 25.8 直接段落方向的兼容，否决改动继承样式的 W。M1-20 在 26.8.3.1 的 Y 只对干净崩溃保留锁身份。M1-21 区分选择与重做的模型和状态。M1-21 已区分重做数据和上下文迟到，M1-22 检查页样式状态订阅。M1-22 已恢复页样式订阅，M1-23 验证真实应用与 Kit 配套。M1-23 在 26.8 上启动真实应用并拒绝不匹配清单，M1-24 又修复退出与完整首帧并验证「关于」的 26.8 身份。M1-25 以一个局部 Core query 建立 character snapshot；M1-26 又改用官方 script-aware Formatting-toolbar state method，并通过 typed helper/session consumer 闭合 uniform/mixed/readonly/current-document、stale/loss 与真实 Classic Bold 焦点路径。M1-27 已用一个 Core transaction 闭合常用 Font/Size/Bold/Italic 的原子 mutation、authoritative readback、单步 Undo/Redo、readonly 与 save/reopen，并保留高级 Character 页面的不可用边界；不恢复 JSDialog ABI。M1 由此达到当前 evidence saturation 并封版，完整差分强门禁与 Production Promotion 仍 HUMAN / BLOCKED。M2-1 又把 0013..0015 patch stack 的能力身份绑定到现有 runtime manifest，在任何 additive tail call 前 fail closed；M2/Engine RFC 0.1 的最小可执行 admission boundary 已封版。M3-1 又以 dedicated Writer state getter 删除 M1-26 遗留的私有 `.uno:WriterCharacterState` 隧道，并通过 exact manifest admission、真实 state/transaction workflow 与隔离 Shared Core Smoke 封版。M4 已把 Character transaction 的 Undo/Redo before/after 收进同一 Core call 的 versioned receipt，并删除 worker 的跨边界 history reconstruction；M5 又建立 document-lifetime current-field identity snapshot。M6 又以同一 Core 临界区的 identity-correlated operation 闭合官方 Classic Update Selected Field，保留 generic raw command 拒绝。M4–M6 都不扩成通用回执或物理按键 completion。零私有补丁只限定原版对照。随后 M7-1 从 visible-page/status/ruler/canvas 不一致出发，建立了最小只读 geometry snapshot。

M1-1 历史证据。M1 已完成精确版本采证、暂存和隔离构建。受控 ODT 已证实 threaded 模式下 Tab 后立即粘贴会非确定性写错单元格，错误在重开后仍存在。独立 stock LOK 已复现。提前验证的单视图空白单元格保护能拒绝同目标已有文本，但重入时可能已写入且无法确认。插表撤销重做后另有焦点通知缺失，文件正确仍保留该失败。两处回执丢失对照均保护未保存状态。显式导航命令的 SDK 布尔结果不能确认物理 Tab。已证实 VCL 回调内的同步粘贴仍可越过它并持久写错。分轮排队的样本写对了 B1，但独立移动也能产生同样的确认，仍缺原按键完成凭据。隔离 helper 已在提交前拒绝请求号替换、旧文档、已知折返导航与过期写入，独立 SDK 试验验证了入队后取消与写入互斥的边界。已验证实验回调的引用释放与关闭顺序，通用文档寿命和按键因果关系仍未闭合。事件泵也会执行额外导航，异步粘贴可能取错剪贴板内容。请求自带文本可保留原文，但直接粘贴会改写 Kit 视图剪贴板。补齐回调上下文后，25.8 Dev 轮询对照写对，26.8 在加载前返回。两者 threaded 对照均重开后仍错。连续粘贴暴露了保存掩盖拒绝与失败回调内可关闭的风险。仅合成表格双请求实验验证了保存前核对两笔写入、第一笔读回后立即保留修改状态。预填 A2 与八个历史快照已独立核验。独立 stock 即时保存还可能早于排队输入，原实验表格三项故障用例停在准备阶段。双段落保护版通过九组表格回归，但 SDK 到达空白 B1 后仍能出现同格输入反序。双回执只覆盖受控路径。独立会话对照确认编辑通知内同步保存会漏存，拒绝这一请求只在实验副本验证。正式包对照确认两版 threaded 均可写错，25.8 unipoll 正常进入首次轮询，26.8 未进入。插表历史后焦点缺失也见于 25.8 正确文件。两版均复现旧撤销请求作用于新编辑。编辑时失效和补读仅有局部效果，列表版本不能替代执行回执。两版均有连续输入跨保存点合并后重做误报未修改的反例，原会话仍保护关闭。表格结构对照吻合，但换版重开仍保留错写，26.8 粘贴会翻转旧文档显式段落方向。快捷键粘贴可在保存期间派发且未写入，单轮队列回调不足以保护保存。保存中观察到禁用粘贴，后继回执无法区分同内容的另一输入。原址保存也可写错并清洁关闭。原址保存后新编辑在 6 例保留未保存保护，先存副本的 25 样本退出 3。保存开始通知能撤销待执行的粘贴，无法阻止本次保存，尚缺存储前的安全拒绝。临时会话的回执保护在原址保存与副本各挡住一次拒绝后的存储，仍未验证一般化。实验中迟到粘贴可清空两类存储失败提示。单独会话对照保留提示，同号请求按保存类型隔离，尚无通用操作回执。连续粘贴在次笔拒绝后可能丢失首笔关闭保护。临时未决标记在撤销时过度保护。双读回对照尚缺逐操作凭据。两笔受控读回已按编号跨过 IPC，负回执一致性与一般顺序仍需验证。首笔回执冲突可放行普通关闭，分支试验已阻断该路径。预填格同样持久错写。单行目标原文与插入点保护仅在实验分支验证。反向 Shift+Tab 错写可重做。实验三笔保存保护通过受控对照，尚无通用顺序保证。发布第三笔时提前存储可在回调中无保护关闭。连续粘贴序号对照保住该边界，非通用回执。无前端反向复现也有两种落盘结果。公有预初始化未恢复 26 首次轮询。142–145 两版首次修订状态可迟到，八次独立重开与开关一致。146–150 两版只读暂不可由 ready 判断，过早粘贴虽确认却未写入。151–154 权限未知时拒绝剪贴板会损失首个快捷键，26.8 SDK 可在单视图样本中较早区分权限。155–160 的当前模型授权对照区分了介质与编辑状态，单视图首笔可用性有界改善，未提供目标确认。候选继续隔离，投产 BLOCKED，主线保留 25.8.3.2。参见[运行时差分](../runtime-contract.md#m1-stock-differential)。

上述长段是按提交顺序保留的历史执行摘要，其中的“当前激活 M4”仅描述原检查点；本文件顶部有序图和
`STATE.md` 唯一 current-state block 才是当前权威。`841bcbb` 已封版 M7：同一 SolarMutex 快照返回
visible rectangle、物理 page/print bounds 和官方本地化 page status，Modern 以 document epoch +
request generation + exact visible rectangle 关联，Classic page status 与 vertical ruler 不再使用独立
callback 的页身份/页带。Governance Rollover 已激活 M8-1，先验证 tile epoch/revision/ticket 能否
将接受像素与 exact viewport/layout snapshot 关联，不预设必须增加 Core receipt。

接下来的验收依赖分三条记录：

- **渲染**：[M8-1 的单瓦片与真实帧对照](../runtime-contract.md#m8-1-same-geometry-render-preflight)已验证同网格滚动复用、编辑后像素收敛及跨文档切换。下一项检查 helper 传输中退出和恢复后的画布。只有现有契约无法解释可复现结果时，才设计最小 Engine receipt。
- **正式引擎切换**：锁定候选应用、helper、Core 补丁和 manifest，在同一候选上闭合输入顺序、保存重开、Undo/Redo 与恢复等差分强门禁，再提交 Human 投产决定。保留 [M1 原版负证据](../runtime-contract.md#m1-stock-differential) 作为对照。
- **桌面部署**：Linux 26.8 开发预览已验证同机迁移、实际加载身份与真实 Writer 画布。Windows/macOS 使用[按需原生构建预检](../platform-compatibility.md#windows-and-macos-build-preflight)，待配对 Kit、原生 helper 轮询和加载审计闭合后再验证 Writer 与干净机器部署。

Phase 2 后续 Architecture Batch 以 repeated workaround/root-cause leverage 为优先级，而不是 UNO/LOK inventory 或 Classic 菜单缺口数量。可见用户工作流仍是语义验收 oracle；成熟 Writer layout/filter/model 默认保护，不因代码古老而进入重写队列。

### Project Health Maintenance（2026-12-25）

- **已验证**：实验线加入 push 静态 CI，恢复核对识别实验引用并继续拒绝未包含的竞争更新。STATE 的活跃契约在封版历史之前。CMake 将客户端和 helper 共用源码收敛到一个列表，保留各自的编译和链接配置，前后生成的命令与测试注册等价。
- **后续有界源码收敛**：stage-33 仍从五个固定 Git 提交取材，再拼装 Modern overlays、匹配的 runtime 和编译指纹。优先比较可直编实验源码与已封版 stage 的源文件及构建图；逐步迁入已经验证的能力和各自测试。保持历史重放路线、独立 profile、manifest admission 与 25.8 对照。只有同一输入的运行时差分验证通过后才切换实验构建入口。
- **按触及领域维护**：`DocumentSession` / `LibreOfficeWorker` 已有若干 owning state；新增同类事务时优先落入这些领域。UI 菜单、对话框、快捷键和焦点整理按可复现工作流推进。Engine IPC 的共享变更由 M8 证据决定，现有几何与 tile 字段先保持其语义范围。Classic parity 与 command coverage 继续作为历史验收和能力索引。

状态来自 [STATE](STATE.md) 索引的实际报告，不使用百分比。DONE 只代表节点中
写明的有界成果完成；IN PROGRESS 表示已部分实现，可能当前暂停；BLOCKED
需要新证据、环境或决策；PLANNED 尚未实现。箭头表示后项验收所需的前置，
不是要求所有并行工作按同一顺序开发，也不是自治调度的全局停止条件。Qt main
已正式接入；Human 视觉/发行门禁只阻塞相应验收，不阻止 main 的正常产品开发。

**下方 Classic 路线图现为 Phase 1 historical map。** 它继续定义既有功能事实和 PARKED/DEFERRED 边界，但不再覆盖上方 Phase 2 active roadmap。Phase 2 不以 API completeness 为目标；Engine/Core 改造必须由已经观察到的重复 workaround、PARKED root cause、生命周期/渲染/测试架构瓶颈或明确用户价值驱动，并以更少的 frontend LO-specific knowledge、更小的 upstream touch surface 和不退化的文档语义作为成功条件。

```mermaid
flowchart TD
    Qt["DONE: Qt 根目录构建与迁移验证"]
    Lok["DONE: 固定 ABI / helper / 真实 Writer 基础验证"]
    Safe["DONE: 有界 tiles / cache 收敛 / 保存保护子集"]
    Structure["DONE: 官方 XML / Standard 32 + Formatting 25 图标 / 分隔符"]
    Evidence["DONE: 可重复截图工具 / v2 基线 / 同机官方 normal-state preflight"]
    ClassicPacks["DONE: Classic presentation foundation / Breeze + Adwaita + Qt Generic / Windows and macOS NOT QUALIFIED"]
    Ui["IN PROGRESS: Classic 视觉与交互复刻 / active document title including readonly + application Start Center entry slice at 800 px and per-entry recent removal + Qt Full Screen shell + Sidebar basic and desktop/narrow routing including the collapsed rail at 800 px, narrow Styles and F11 + Properties Paragraph/Character direct controls and desktop Line Spacing presets + document scrollbars including both narrow drag axes + View > Toolbars including temporary readonly Formatting / Show Tracked Changes + Help > Search Commands / Writer Help + viewport Zoom + bounded status Zoom dialog + pack-specific Compact bands + official selector allocation + content-driven menubar + recursive side cascade and stable Escape dismissal + four-column menu rows + active-path feedback + segmented status bar and anchored language popup + page-top/ruler and 800 px horizontal ruler + Selection Mode + selected-image Size and current table-cell status + 800 px page-view controls + New/Undo/Redo/other split controllers + Track Changes toolbar + official text context menu + Character Font + Font Effects + Position + Asian Layout + Paragraph Indents/Spacing/Alignment/Text Flow Hyphenation/Breaks/Split Options bounded v1 DONE / full Classic PARTIAL"]
    Commands["IN PROGRESS: 真实 Writer 命令覆盖"]
    FontSlice["DONE: 字体/字号/字体颜色 + uniform 字号增减 + UPPERCASE/lowercase/Cycle Case (Shift+F3)/Sentence case/Capitalize Every Word/tOGGLE cASE + native Character Font 自定义 Western 字号 + Font Effects + Position + Asian Layout dialog 有界工作流"]
    Formatting["IN PROGRESS: Common formatting + Format > Text 扩展大小写 + Shadow / Outline Font Effect + current-paragraph LTR/RTL + list continuity + Format > Lists & textContext > List list structure + paragraph style select/update/new/delete + character style apply + official Styles sidebar/View/Styles-menu entries bounded v1 DONE / current-character-style identity and advanced PARTIAL"]
    ViewAids["IN PROGRESS: Formatting Marks typed view-state v1 DONE / View Images and Charts state transport BLOCKED / other view aids PARTIAL"]
    ParagraphLayout["IN PROGRESS: collapsed-current-paragraph indents + above/below + four common line-spacing modes + four common alignment choices + Text Flow automatic hyphenation + Page/Column Before/After breaks + Split Options bounded v1 DONE / remaining 7 dialog pages, advanced text-flow/alignment/spacing and mixed state PARTIAL"]
    Clipboard["DONE: rich Paste + Paste Unformatted + Classic HTML/bitmap/plain Paste Special 有界 v1 / advanced formats PARTIAL"]
    FormatTransfer["DONE: Clone Formatting one-shot bounded v1 / persistent and advanced contexts DEFERRED"]
    ContentImport["IN PROGRESS: Text from File guarded ODT import / DOCX target-content Undo loss PARKED / advanced formats PARTIAL"]
    Lifecycle["IN PROGRESS: New + Classic File/Window Close + application Exit + explicit-file editing focus bounded v1 DONE / Reload + Print PARKED"]
    ContentInsertion["IN PROGRESS: Special Character + default TOC + Formula Object + table/selected-image Caption bounded common v1 DONE / Text Box and advanced targets PARTIAL"]
    ContentControls["IN PROGRESS: Plain Text selected-text bounded v1 DONE / Rich Text + Checkbox PARKED / raw unverified variants fail closed"]
    Language["IN PROGRESS: common language + en-US automatic spellcheck, selectable spelling correction, current-word Thesaurus and Tools > AutoCorrect > While Typing bounded v1 DONE / advanced proofreading, AutoCorrect Apply/Options and locale coverage PARTIAL"]
    TocManage["IN PROGRESS: default TOC insert + current update/edit-title/removal bounded v1 DONE / advanced index management PARTIAL"]
    Sections["IN PROGRESS: named ordinary section insert + exact-one rename/remove bounded v1 DONE / multi-target and advanced options PARTIAL"]
    SaveAs["DONE: ODT/DOCX Save As 普通 v1 机器工作流 / 高级 fidelity 未验收"]
    SaveCopy["DONE: ODT/DOCX Save a Copy non-owning v1 / 高级格式与原子性 PARTIAL"]
    Pdf["DONE: 默认 PDF、All/Pages、图像设置及导出后查看 / 完整 Options PARTIAL / 文件名预选 BLOCKED"]
    Image["IN PROGRESS: 嵌入与选中图片替换 PNG/JPEG + Frame 锚点/环绕/对象对齐（Align Objects）/排序（Arrange） + drag resize + 图片菜单首击与有界 Copy/Cut/Paste 已验证 / 完整图片管理 PARTIAL"]
    Table["DONE: basic Table + Heading/Don't split bounded v1 有界机器出口 / 完整Table未验收"]
    ImageWrap["DONE: 六种图片环绕v1 / 原入口、native history确认与保存 / 高级PARTIAL"]
    ImageAnchor["IN PROGRESS: 三种anchor action-only v1 DONE / 当前radio状态与To Frame BLOCKED"]
    ManualBreaks["DONE: Page + Line + Column Break + official Manual Break dialog bounded v1 / advanced options and complex contexts PARTIAL"]
    SpecialWhitespace["IN PROGRESS: No-break Space + Non-breaking Hyphen + Soft Hyphen bounded v1 DONE / rare marks PLANNED"]
    Find["DONE: literal Find + View Toolbars Find + current-match Replace + Replace All + Find All + whole-word + diacritics + visible narrow-window feedback + table-caret Find and retry after a miss + movable desktop dialog + single-paragraph scoped Find All / Replace All + regex Find Next/Previous/Find All/Replace/Replace All and single-paragraph regex Current selection only Find All/Replace All bounded v1 / cross-paragraph scoped regex and advanced search PARTIAL"]
    TableManagement["IN PROGRESS: 单层选择 + Split Table + Table/Text 双向转换 + 800 px 起上下文 Table toolbar 17 项 tableDockCommands（含 CellVert 动作、Caption、Sort、TableDialog）与显隐 + Table > Size > Distribute Rows Evenly bounded v1 DONE / Distribute Columns、Merge Table、OptimizeTable 与高级上下文 PARKED"]
    TableFormatting["IN PROGRESS: Split Cells + Borders + Background + Vertical Alignment + Distribute Rows Evenly bounded v1 DONE / Table automatic or centered absolute width bounded v1 DONE / Distribute Columns-Optimal/Minimal sizing-number format-protection-pagination PARKED"]
    SortWorkflows["DONE: Table/Tools first-key selection Sort bounded v1 / advanced options DEFERRED"]
    DocumentStats["IN PROGRESS: native page/word status + desktop modeless Word Count bounded v1 DONE / stale native history totals and optional rows PARTIAL"]
    A11yCheck["BLOCKED: Accessibility Check deck/content and online count lack public LOK contract"]
    DocumentMetadata["DONE: Properties Description/Keywords bounded v1 / full metadata PARTIAL"]
    Epub["DONE: direct EPUB non-owning export bounded v1 / advanced options PARTIAL"]
    Html["DONE: guarded HTML non-owning export bounded v1 / general Export dialog PARTIAL"]
    Notes["IN PROGRESS: Notes/Bookmark/Hyperlink插入与受控external web open/页码Reference普通v1 + Bookmark Go To/Delete bounded v1 DONE / rename-protection PARTIAL"]
    Review["IN PROGRESS: Comments基础管理 + Track Changes决定/移至下一条/显示切换/Reject but Track (Insert/Delete) v1 DONE / edit-reply-resolve-record PARKED"]
    PageStructure["IN PROGRESS: Page Number／Count／Fixed Date／Title + Navigator page/bookmark/comments bounded v1 DONE / live headings、Header-Footer、Page orientation PARKED"]
    FieldMaintenance["IN PROGRESS: Update Fields 与 identity-correlated selected-field bounded v1 DONE / Update All PARKED / index与完整management PARTIAL"]
    Advanced["PLANNED: Advanced Formatting / 复杂上下文与管理"]
    Interaction["IN PROGRESS: IME / selection / focus / 响应式质量"]
    A11y["IN PROGRESS: focused paragraph 无障碍子集"]
    FullA11y["BLOCKED: 全文 API 与真实读屏验收"]
    Platforms["PLANNED: Windows / macOS / 移动与实机验收"]
    Runtime["BLOCKED: clean Core CI / 依赖 / 来源与法律闭合"]
    Governance["DONE: 导航 / 治理方案 / 恢复审计工具"]
    FlutterArchive["DONE: 旧 Flutter 十文件恢复核验与独立远端归档"]
    Reviewer["IN PROGRESS: 有限文字/图片已验证 / 长期机制 PARTIAL"]
    UXReview["IN PROGRESS: private-desktop UX journeys OBSERVED / image resize closed / table structure PARTIAL"]
    Human["BLOCKED: 完整 Classic 的 Human 视觉验收"]
    Main["DONE: Qt 正式 main / PR 1 已合并"]
    Dev["IN PROGRESS: main 验证与正常远端同步"]
    Daily["IN PROGRESS: main 上持续证据驱动产品自治"]
    Baseline["PLANNED: 官方 Classic 可验证验收基线"]
    Release["PLANNED: 完整可发行产品验收"]
    Qt --> Lok
    Lok --> Safe
    Qt --> Structure
    Safe --> Evidence
    Structure --> Ui
    Evidence --> Ui
    Structure --> ClassicPacks
    Evidence --> ClassicPacks
    ClassicPacks --> Ui
    Lok --> Commands
    Commands --> FontSlice
    Commands --> Lifecycle
    Commands --> ContentInsertion
    Commands --> ContentControls
    Commands --> FieldMaintenance
    Commands --> SortWorkflows
    Commands --> DocumentStats
    Commands --> A11yCheck
    Commands --> DocumentMetadata
    DocumentMetadata --> Epub
    Safe --> Html
    Commands --> Language
    Commands --> ViewAids
    Commands --> Clipboard
    Commands --> FormatTransfer
    Commands --> ContentImport
    ContentImport --> TocManage
    FontSlice --> Formatting
    Formatting --> ParagraphLayout
    Formatting --> Baseline
    Formatting -. next product focus .-> SaveAs
    Safe --> SaveAs
    SaveAs --> SaveCopy
    Safe --> Lifecycle
    SaveAs -. next product focus .-> Pdf
    Safe --> Pdf
    Pdf -. next product focus .-> Image
    Safe --> Image
    Image -. next product focus .-> Table
    Lok --> Table
    Table --> TableManagement
    TableManagement --> TableFormatting
    Commands --> Notes
    Commands --> Review
    Commands --> PageStructure
    Commands --> Sections
    Notes --> Baseline
    Language --> Baseline
    TableFormatting --> Baseline
    Review --> Baseline
    PageStructure --> Baseline
    DocumentStats --> Baseline
    A11yCheck --> Baseline
    DocumentMetadata --> Baseline
    Epub --> Baseline
    Html --> Baseline
    Sections --> Baseline
    ContentControls --> Baseline
    ViewAids --> Baseline
    ParagraphLayout --> Baseline
    Table -. next product focus .-> ImageWrap
    Image --> ImageWrap
    ImageWrap -. followup .-> ImageAnchor
    ImageWrap -. next product focus .-> ManualBreaks
    Safe --> ManualBreaks
    Commands --> SpecialWhitespace
    SpecialWhitespace --> Baseline
    ManualBreaks -. independent next work .-> Find
    Lok --> Find
    Formatting -. separate followup .-> Advanced
    Safe --> Interaction
    Lok --> A11y
    A11y --> FullA11y
    Lok --> Runtime
    Lok --> Platforms
    Governance --> Main
    FlutterArchive --> Main
    Qt --> Main
    Safe --> Main
    Main --> Dev
    Dev --> Daily
    Daily --> Ui
    Daily --> Commands
    Daily --> Interaction
    Ui --> Baseline
    Commands --> Baseline
    FormatTransfer --> Baseline
    ContentImport --> Baseline
    Lifecycle --> Baseline
    Interaction --> Baseline
    Human --> Baseline
    Baseline --> Release
    FullA11y --> Release
    Runtime --> Release
    Platforms --> Release
    Governance -.-> Reviewer
    Reviewer -. batch / triggered review .-> Human
    Ui -. batch / milestone UX evidence .-> UXReview
    UXReview -. sealed observations .-> Human
    classDef done fill:#e5f4e8,stroke:#246338,color:#122b19;
    classDef active fill:#e5efff,stroke:#24579c,color:#132c50;
    classDef blocked fill:#fff0df,stroke:#915211,color:#412608;
    classDef planned fill:#f2f2f2,stroke:#606060,color:#202020;
    class Qt,Lok,Safe,Structure,Evidence,ClassicPacks,Governance,FlutterArchive,Main,FontSlice,SaveAs,Pdf,Table,ImageWrap,Find,FormatTransfer,ContentImport done;
    class Ui,Commands,Formatting,ViewAids,ParagraphLayout,Clipboard,Language,TocManage,Sections,Lifecycle,ManualBreaks,TableManagement,TableFormatting,Image,ImageAnchor,Notes,Review,PageStructure,FieldMaintenance,ContentControls,Interaction,A11y,A11yCheck,Reviewer,Dev,Daily active;
    class SortWorkflows,DocumentStats,DocumentMetadata,Epub,Html done;
    class FullA11y,Runtime,Human,A11yCheck blocked;
    class UXReview progress;
    class Platforms,Baseline,Release,Advanced planned;
```

| 节点 | 依据与范围 |
| --- | --- |
| Qt / LOK / Safe | [v2 集成](../integration-review-v2.md)：13 CTest、真实文档与编辑/渲染保护；不代表无限视口或完整 office engine |
| Structure / Ui | [官方参考](../ui/classic-reference.md)、[parity](../ui/classic-parity.md)：原始资源和 10/11 分隔符边界保留；source `c8ed3bc` 让普通 Writer 默认移除三行 prototype/lab chrome，source `b8c0034` 闭合 60 logical px collapsed desktop rail，source `ec49dac` 又让同机 reference 已证明的 1024 logical px Classic desktop allocation 保留 rail、ruler 与可操作 expanded deck，同时不改变 Modern/MD3 tablet breakpoint；source `a2a9bae` 进一步只在 Classic 移除共享 Modern/MD3 的 16 px document top margin，使相同场景 page top 从 `150` 收敛到 DPR1 `134` / DPR2 `135.5`，接近官方 `131.2`，未改变 zoom、页面宽度或文档语义；source `0c24f4e` 连接官方 View > Sidebar toggle，source `c1a9a59` 又统一 official-style titlebar/close 并为 Comments 加入官方 rail identity；source `c2cb070` 给 Styles 六个 family 建立官方 Colibre identity，source `77115f4` 的 Product Batch 又闭合 Character/Paragraph Properties basic workflow 与 selector retranslation 可见性。source `49b78d0` 闭合 horizontal read-only inch ruler；source `54d398a` 又把官方 callback 已提供的 tab position/style 绘制为 authoritative read-only markers；source `7442202` 移除 Classic 常态圆角底板；source `bb73191` / `a652c3f` 以 official-style content-sized overflow popup 替换 toolbar scrollbar；source `60992c9` 进一步按 25.8.3.2 controller 证据为 Open/Save/Paste 闭合有界 split-arrow/popup v1，保留 primary action，Save 精确六行并从 toolbar 真实分发 Save a Copy，Paste 只暴露已验证的 Unformatted Text；source `ae52ab2` 又依据 25.8.3.2 `TableToolBoxControl` 加入 10×15 Insert Table quick grid，保留 full-dialog primary，复用 typed rows/columns/epoch 路径，并以真实 3×2 ODT oracle、mouse/keyboard/A11y/en-zh、readonly/stale 和 DPR1/2 各 12/12 闭合；source `e724c53` 进一步按同版本 `inserttable.ui` 与 LOK-active `instable.cxx` 显示 General/Options、Name 和四个官方 option，Rows/Columns 保持真实可用，未验证项明确 disabled，Styles 按官方 LOK 分支隐藏；exact workflow 3/3、15 captures、Shared Core Smoke 11/11；source `95c621e` 进一步在原 Formatting toolbar 槽位接入官方 `DROPDOWNONLY` Line Spacing popup，1/1.5/2 复用已验证 typed/native 命令，1.15 保持可见 disabled；source `1ebb1a0` 又从官方 `changes.xml` 加入可选 Track Changes Functions 第四行，保留 16 个命令/三组顺序与 Colibre identity，连接已有真实 Review Registry 动作，其余入口明确 disabled；source `7177bd7` 再从官方 `text.xml` 建立 45 项根结构/79 个递归 occurrence 的生产 text context menu，以 native-backed Registry availability 显示 Cut/Copy/TOC 等上下文动作并规范 separator，不猜测未实现命令；source `52daa51` 闭合 View 子菜单与状态栏的 fixed/Page Width/slider viewport zoom bounded v1；source `40921b5` / test source `f3f22a4` 又连接官方 View > Status Bar 与 View > Rulers > Rulers；source `ffc03ac` 又连接官方 View > Scrollbars 两个 checked toggle 与真实 viewport scroll offsets；source `1184215` 再按官方 ToolbarsMenuController / WriterWindowState UIName 与 resource identity 闭合三条实际 Qt toolbar 的 checked visibility submenu，保留完整动态 toolbar management 为 PARTIAL；source `16f8636` 又把原 Help > Search Commands (`.uno:CommandPopup`) 连到已有 Qt Command Palette，以真实 Registry dispatch 而不是 raw UNO 伪实现；source `bbd379a` 又保留原官方 `%PRODUCTNAME` 数据，仅在 Qt presentation boundary 将 Help 标签展开为 `LibreOffice Modern`；source `0ebb8a6` 在同一官方位置加入应用级 About modal，显示 Qt 应用与 manifest-bound Writer runtime/build 信息，不转发 raw UNO；source `7e5b941` 又从原 `.uno:HelpIndex` 入口按 UI locale 打开固定 25.8 Writer 帮助，鼠标/键盘/A11y、只读与文档状态不变已在 DPR1/2 验证；source `c7d188f` 进一步在官方 order/width 显示 native Page Style，并在窄屏隐藏其非 mandatory 槽位；source `e9ffa4b` 又按官方首位/16 px/owner-draw 结构加入 Modified Status clean/dirty/feedback 与既有 typed Save activation，并把 Standard 状态栏收敛到 28 logical px；source `cc5b043` 把已暴露的 LanguageStatus 与 zoom 端动作 normal 状态收敛为 Classic 平面 segment，同时保留 mouse/keyboard/focus/A11y 行为；source `3529181` 又让状态百分比和 `.uno:Zoom` 共用 bounded official-shape Zoom & View Layout，对 Page Width/100%/Custom 与既有 Automatic/Single/Book 提供真实行为。source `4b6889d` 闭合默认关闭的原 View > Rulers > Vertical Ruler 左轨，使用真实 native active-page geometry，DPR1/2 与生产菜单验证通过；source `c00b69c` 又连接实际菜单 Home/End，`f546679` 闭合从短窗口键盘 Exit、取消、编辑器焦点与真实 ODF 保存。`319d8af` 接通原生 Ctrl+Q 入口，生产 About、保存保护、取消后实存 ODF、再次退出已验证；Print/Print Preview、Page deck mutation、Page Style dialog、Insert/Overwrite 与 Outline Format 已按真实 blocker PARKED。完整 Paste clipboard-format popup、跨重启 view-state persistence、Optimal/whole-page/arbitrary Columns、其它 Styles families、horizontal interactive handles、完整 Sidebar/Properties/statusbar、完整六状态与视觉/行为仍未全面对齐，Reviewer/Human acceptance 待完成；Help 其余入口和 About 完整跨 toolkit 视觉 parity 继续 REVIEW_PENDING；New 与 Undo/Redo split controllers 已有独立 checkpoint，不再列为当前缺口 |
| Classic Quick Styles | source `2341474` 按固定 Writer 25.8.3.2 `WriterCommands.xcu` 的 typed TargetURL，在原 Styles 菜单连接 9 个 ParagraphStyles 与 5 个 CharacterStyles；只接受 live native catalogue 中的 exact identity，保留 epoch/context guard，paragraph radio 只读 authoritative representative state，character current/mixed 不猜测。test source `87a4f49` 以真实 row focus 稳定 keyboard 路径；DPR1/DPR2 各 7/7、相邻 Styles 4/4、native contract 4/4、Shared Core Smoke 11/11 PASS。source `babe10d` 又在固定 `text.xml` 的 Character / Paragraph 子菜单连接 5 + 5 个 exact native style occurrence，DPR1/DPR2 各 5/5、Shared Core Smoke 11/11 PASS；无 typed target 的 `QuotationsParStyle` 与 NumberingStyles 继续 disabled，完整 style manager 与完整 Classic 视觉验收继续 PARTIAL / REVIEW_PENDING |
| Classic Style Pack Foundation | [主题架构](../ui/theme-architecture.md#classic-desktop-presentation) 与 [原版参考](../ui/classic-reference.md#classic-source-and-platform-reference-family--2026-11-18)；`fa7e26e` 共用 Writer 结构、命令和状态，独立解析 Breeze、Adwaita 与 Qt Generic。两套原版、同 ODT 实图和独立 DPR/焦点/本地化验证已归档。Windows/macOS NOT QUALIFIED，完整 Classic 和 Human 视觉边界保持 PARTIAL / REVIEW_DEFERRED |
| Sidebar rail allocation | source `344998e` 依据 Writer 25.8.3.2 `TabBar.cxx` preferred-size 与 `tabbarcontents.ui` 两侧各 2 px border 规则，保留既有按钮尺寸并把 collapsed rail 从无证据的固定 60 px 收敛为 Compact / Standard / Touch 的 38 / 44 / 56 px；DPR1/DPR2 相关矩阵各 6/6、Shared Core Smoke 11/11 PASS。完整 deck 功能、官方 View > Sidebar show/hide 语义和 Human/Reviewer 视觉验收仍 PARTIAL / REVIEW_PENDING |
| Sidebar visibility semantics | source `cbfcd69` 依据 Writer 25.8.3.2 `ChildWindowExecute` / `ChildWindowState` 把完整 Sidebar visibility 与 deck expanded state 分离：默认 rail 可见时 View 项 checked，关闭会移除 rail/deck 并回收 canvas，恢复保留 deck/expanded state，Styles/Navigator 直达入口仍会重新显示目标 deck；DPR1/DPR2 相关矩阵各 9/9、Shared Core Smoke 11/11 PASS。`cff7303` 接通 800 px 的同一侧栏图标条、鼠标 Properties／Styles、完整显隐及 F6 焦点路径，DPR1/DPR2 各 17/17、Shared Core 5/5；完整 settings/decks、窄窗停靠几何、private-KWin Full Screen Exit 合成点击邻接失败及 Human 视觉验收仍 PARTIAL / DEFERRED / REVIEW_PENDING |
| Sidebar settings menu | source `4848b69` 依据 Writer 25.8.3.2 `TabBar::UpdateMenus()` 与 LOK 分支，连接动态 deck 列表、separator 和 Close Sidebar；可用 deck 可选择/展开，不完整 deck 保持 visible disabled，官方 LOK 隐藏的 Dock/Undock 与 Customization 不被伪造。DPR1/DPR2 相关矩阵各 11/11、各 25 PNG，Shared Core Smoke 11/11 PASS；首次实际 PNG 暴露并闭合 popup 错位。完整 deck、cross-toolkit parity 与 Human/Reviewer 验收仍 PARTIAL / REVIEW_PENDING |
| Properties Paragraph direct controls | source `d01c3ff` 依据 Writer 25.8.3.2 `sidebarparagraph.ui`，在既有 alignment/list controls 旁增加 LTR/RTL、paragraph spacing increase/decrease 与 indent increase/decrease 的第二真实 presentation surface；只复用已有 Registry/native state，indent 在非 list context 继续按 authority disabled。DPR1/DPR2 workflow 各 3/3、相邻 Sidebar 5/5、Shared Core Smoke 11/11、代表 PNG 已查看且 `qmlWarnings=[]`。完整 Paragraph/Properties/Sidebar 仍 PARTIAL；Sidebar Line Spacing popup 两次真实点击失败后已回退并 DEFERRED |
| Properties Character direct controls | product source `b144e10` 依据 Writer 25.8.3.2 `sidebartextpanel.ui`，在既有 font/emphasis 旁加入 Superscript/Subscript、Clear Direct Formatting、Grow/Shrink 与 Font Color；只复用既有 Registry/native state/typed workflow，Font Color 使用共享 Classic palette 的 namespaced instance，Grow/Shrink 浅/深色资源与固定 Colibre runtime 逐字节相等。exact DPR1/DPR2 各 3/3、各 6 PNG 且 `qmlWarnings=[]`，Shared Core Smoke 11/11；mouse/keyboard/focus/A11y、readonly、dirty/history 和 save/reopen 均覆盖。test source `e8f9bc1` 下 registered non-native CTest 36/37，唯一失败仍是已知 Save As picker；完整 Design Lab 219 PASS / 1 同一 FAIL / 1 SKIP。Highlighting 因 native mutation 不可靠保持 PARKED，完整 Character/Properties/Sidebar 仍 PARTIAL |
| Classic menu chrome | [parity](../ui/classic-parity.md) / [reference](../ui/classic-reference.md)：source `22ea590` 依据同版本 private-KWin Writer 实图移除 desktop menubar 根 popup 的自造 title/close 行，source `c776618` 保持父层并在右侧打开第一层 cascade；source `3803294` 又依据同版本 `MenuBar::SelectItem` 在已打开时用 menubar hover 和根级 Left/Right 切换相邻根；source `8326fa2` 按同版本 `MouseSettings` / `MenuFloatingWindow` 的 150 ms delay，在 root row hover 后打开、替换或关闭第一层 child，click/keyboard 会取消 pending timer。source `b5ec5b6` 将同一前两层 desktop side cascade 合同用于正式 text context root，保留 390 px Back/title fallback；source `0e0b196` 修复强门发现的 Styles 测试定位，source `6603682` 又阻止关闭文档后的缓存 runtime identity 污染 About。exact DPR1/DPR2 各 10/10、完整 Design Lab 214/215（唯一失败为既有 Save As）、Shared Core Smoke 11/11 PASS。第三层以后的完整 cascade、完整菜单命令与 Classic 视觉验收仍 PARTIAL / REVIEW_PENDING |
| Status ViewLayout | [official reference](../ui/classic-reference.md)、[parity](../ui/classic-parity.md)、[coverage](../ui/command-coverage.csv)：product `67ebd36` 已在官方 order 10 / width 74 槽位连接 Single、Automatic、Book typed page-view layout，使用官方 Colibre normal/active assets，并以 exact receipt、history/dirty invariant 和 native page geometry 确认。readonly、epoch/ticket、stale/late/timeout、helper restart、mouse/keyboard/focus/A11y 与 DPR1/2 实图已验证；test source `4c6bace` 的完整 Design Lab 200/201，唯一失败是既有 Save As picker。公开 LOK 不发布 checked callback，故默认来自 pinned Writer 默认而未声称跨重启持久化；完整 statusbar/Classic 仍 PARTIAL，Reviewer/Human acceptance 待完成。`c65e19c` 又依据固定版 GetXScroll/CalcPt 把 800 px 书本视图可见页面从 92 px 收敛到 298 px（原版 289 px、同一 ODT、100%）；两档 DPR 专项各 12/12，已授权注册组合 36/37，唯一已知 Save As 预选失败。 同批 `3bee1ea` 验证状态栏 Ctrl+S 写盘和选择模式锚定／方向键，DPR1/2 各 8/8，授权注册 36/37 只留既有 Save As 预选。 下一批 `6c8ef92` 完成 F6 到 Standard／Formatting／Sidebar 后的 Ctrl+S，实测写盘及模态／只读边界。 |
| Status Selection Mode | [parity](../ui/classic-parity.md)、[coverage](../ui/command-coverage.csv)：source `932ddd8` 闭合选项遮挡及窄窗回焦；Alt+Shift+F8 / Ctrl+Shift+F8 匹配固定 Writer 块选择切换，文件字节不变、保留 readonly 与模态边界。两档 DPR 各 10/10、授权注册 36/37 仅既有 Save As 预选失败。source `c37ab9b` 增加与焦点独立的单选标记，私有生产前后图、浅色/深色与两档各 6/6 已验证。完整状态栏继续 PARTIAL。 |
| Classic cascade mouse | [parity](../ui/classic-parity.md)：source `39743b5` 修复子菜单已打开时快速点祖先 Character 的丢失。固定版和 Qt 前后私有实证、两档 DPR 各 9/9、授权注册 36/37。完整菜单忠实度继续 PARTIAL。 | `0e04b98` 补全正文 Alt+C 与菜单标注，英文和简中私有生产窗口打开及取消后文件不变；两档 DPR 各 12/12，授权注册 36/37。Character 自定义字号仍有可见 typeahead 差距，已有固定 runtime 验证路径。
| Evidence | [发布工具](../ui/evidence-publishing.md)：v2 远端 baseline 可读取；same-machine Classic qualification 以 owned X11 client、isolated profile、受控 ODT 与 exact 1280×800 client capture 形成可重复 reference/current/overlay/diff ignored bundle，并明确 pixel diff 只作诊断。Show Track Changes source 686e163 的完整 CTest18/18、DPR1/2新增场景各3/3及真实tile/readonly/helper证据见 STATE；此前失败后修正证据继续由 STATE/Git/ignored bundles 保留，不无差别提交全部截图；本次未发布远端图片 |
| Human-like UX Review | [black-box protocol](../ui/human-like-ux-review.md)：首次宿主 run 的 `activewindow` 误抓继续作为私密负证据，宿主窗口不再作为自动化目标。后继使用 run-owned private bus/XDG/profile/KWin/EIS/Spectacle 且不启动 Fcitx；UX-01 至 UX-08 均已有连续 production journey `OBSERVED`。UX-04 从可见 Table 菜单完成插行、Save/Undo/Redo/Close/Open，并以 ODF `2 → 3 → 2 → 3` 行 oracle 验证；source `ad46466` 以八个 native handles 闭合选图拖拽缩放及保存重开；source `49b78d0` 又用同一黑盒通道实际闭合空白 horizontal ruler。source `a652c3f` 的后继 journey 从生产 overflow 完成 Comment 和 paragraph spacing。source `c97d421` 的新 holistic journey 又从启动连续走到 Table 插入/编辑/Save/Close，并修正 `Insert Table...` 可见文字与 AT-SPI name 不一致、separator 暴露空实现状态的问题；本 source 的 reopen/PDF 因 external-dialog driver 坐标边界 NOT RUN，历史 PASS 不冒充本轮。source `5dcf271` 以 native history、exact DPR1/DPR2 与连续 private-KWin 图片旅程闭合 Wrap false-negative warning；新 journey 从 Image 入口经文件对话框、Format > Wrap/Anchor 走到 Save，10 张 production PNG 无假警告，ODF 为 `style:wrap="left"`。Undo 后保守 dirty feedback、vertical ruler 的编辑与配置、interactive horizontal markers 与 English app / Chinese system picker ownership仍 P2 / PARTIAL；完整 Classic/Writer 与 Human acceptance 仍 PARTIAL |
| Commands | [唯一覆盖表](../ui/command-coverage.csv)：source `7ae835e` 的 bounded Special Character、source `dfb2b70` 的 default protected Table of Contents 与 source `01ec7e1` 的 Formula Object 已闭合真实 selection/context、Undo/Redo、dirty、save/reopen、readonly、restart 与 DPR1/2；Formula 还闭合 active native editor 的 Close/shutdown 生命周期。source `c6bd896` 进一步闭合原生 LanguageStatus、三种 common language 与 Current/Paragraph/Default scope；source `11ce442` / `d21aff4` / `7cf8e25` / `ba05d35` 闭合官方 `Tools > AutoCorrect > While Typing`（`writer.onlineAutoFormat` / `.uno:OnlineAutoFormat`）bounded toggle v1。source `87756ba` 闭合 Split Cells 三种普通拆分；source `934607a` / test fix `607b942` 闭合 `Table > Split Table...` 四种标题/边框模式拆分；source `0e8b81a`、`8350f1e`、`98c9ad6` 闭合 current-cell Borders、Background、Vertical Alignment；source `5d87b051` 在上下文底部 Table 工具栏接入 `TABLE-020`（Caption）、`SORT-002`（Sort）与严格 action-only `TABLE-012`（`CellVertTop`/`Center`/`Bottom`）并加固 RFC 8259 raw-UNO/JSON 守卫；source `730f3fd0` 通过领域所有者 `TableDistributeRows{Session,Worker}State` 闭合 `TABLE-023` `Table > Size > Distribute Rows Evenly`（`.uno:DistributeRows`）bounded v1，同时以 Step-a unipoll 实测负证据将 `TABLE-024`（`.uno:DistributeColumns`）与 `TABLE-025`（`.uno:MergeTable`）归档为 `PARKED`。source `75886ab` / test sync `11c40e4` 闭合 current named paragraph style 的 typed Update Style；source `fb5ccf4` / test sync `0a61a16` 闭合 typed New Style；source `5409161` 又闭合真实 paragraph Styles sidebar 与 typed Delete Style 的 catalogue/history/save/readonly/helper/ODF 契约。Edit Style 缺少 public bounded action transport，Optimal/Minimal sizing 无 public mutation；Distribute Columns 存在 1.01-twip Undo 列宽漂移与单列伪撤销，Merge Table 存在三表同步 VCL 模态挂死与 Undo 伪表头污染，Number Format、Unprotect 及 Row Split/Header Repeat 的 native Redo 丢失真实属性，均 PARKED。完整 Character Map/locale catalogue、高级 index/OLE/Math、Formatting/完整 Sidebar/输出与复杂功能未完成。Style management bounded paragraph v1 已形成，完整 manager 继续 PARTIAL |
| ContentControls | [STATE](STATE.md) / [coverage](../ui/command-coverage.csv)：source `52c6a34` 闭合 selected ordinary body text 的 Plain Text Content Control bounded v1；native state、selection bytes/hash、epoch/context、history/save/readonly/helper 与原 Classic Form 入口已有真实证据。collapsed cursor 会留下 placeholder 且一次 Undo 不能恢复 clean cursor，故继续 disabled；Rich Text 和 Picture/Check Box/Combo Box/Drop-Down/Date/Properties variants 继续 PARKED/PLANNED，完整 Content Controls 与 Writer 仍 PARTIAL |
| DocumentStats / A11yCheck | [STATE](STATE.md) / [Classic parity](../ui/classic-parity.md)：native page/word status source `dd3c476` 与 Word Count 产品 source `ffb2150` / validation `efd8a3a`（`37a5e41` 接入状态栏字数入口，`7a2d6d0` 接入单击页码并复用真实 Go to Page） 已闭合原生 localized status、文档/选区 snapshot、readonly、history/dirty 不变、epoch/helper 和原 Tools 入口。qualified DPR1/DPR2 各 149/149、各 692 captures、report 零 QML warning；官方 modeless live refresh/VCL parity 继续 DEFERRED。Accessibility Check fixed-source/runtime preflight 证明菜单 alias 无动作、direct deck 仅创建不可读空白 child window、online typed toggle 不发布 checked/count 且 dirty state 瞬态抖动，故 manual deck 与 automatic count 均 PARKED，未用 Qt fixture 或自行扫描器冒充 Writer 诊断 |
| DocumentMetadata / Epub / Html | [STATE](STATE.md) / [runtime](../runtime-contract.md)：产品 source `c0c1060` 通过固定原生 Properties dialog 的 read/update/readback 契约闭合 Keywords/Description、dirty/save/reopen、readonly、helper、原 Classic 入口与中英 UI；Title/Subject/custom/full tabs 继续 PARTIAL/PARKED。source `6adbeb2` 又闭合 direct EPUB 的 non-owning identity/dirty/history、共享 portable-export type fence、readonly/stale/helper/timeout、原 Classic 入口及实际 EPUB ZIP/package 与后续 ODT oracle；source `37354bd` 建立的 HTML typed backend 与保守 dirty-history 边界继续保留。source `eb3891c` / runtime fix `cd904be` 按固定 25.8.3.2 `guisaveas.cxx` 把官方 `Export...` 从错误的 HTML-only presentation 修正为 bounded PDF/EPUB export-only picker；exact DPR1/DPR2 各 3/3、各六张 PNG、实际 PDF/EPUB oracle、readonly/identity/epoch/Accessible 与 Shared Core Smoke 11/11 通过。完整 filter catalogue/options、Markdown、selection-only export、Qt fallback locale/长标签和输出 TOCTOU 继续 PARTIAL/DEFERRED/NOT VERIFIED |
| FontSlice / Formatting | [STATE](STATE.md)：历史字体/字号、现有样式选择、常用字符/段落格式工作流保持有界机器 VERIFIED。Font Color v1 使用官方 `.uno:Color` + 120 色 `standard.soc`；source `1f2b140` 又闭合 uniform selection/caret 的官方 `.uno:Grow/.uno:Shrink` 2 pt 步进、边界、history/save/readonly/helper 与原 Format > Text 入口，mixed 每段边界因 LOK 不可观察而 DEFERRED。source `fd5230e` 把官方 Format/text-context Character 入口连接到 native `CharacterPropertiesDialog` Font 页；source `7a75601` 继续把官方六页结构和 Font Effects 页接入同一 native dialog transaction，使用原生 catalogue/current/readback，闭合 family/style/size、Case/Relief/线型与四个 effect toggle 的 one-Undo、dirty/save/reopen/readonly/helper 及独立 ODF oracle；source `53219da` 又以相同 native transaction 闭合 Position 页的 Normal/Superscript/Subscript、0/90/270 degree、Pair kerning 与 no-hyphenation；source `3d6f7dd` 进一步闭合 Asian Layout 页的 Double-lined 与五个安全 enclosing-character identity。source `02fe8c9` 在 native `ParagraphPropertiesDialog` transaction 内闭合 Automatic Hyphenation，source `82be6ad` 又闭合 Insert + Page/Column + Before/After Breaks，并以真实 native readback、one-Undo、dirty/save/reopen/readonly/helper、ODF `fo:break-before/after` 和 DPR1/2 验证。Character 自定义 raise/lower、Scale width/Fit to line/Character spacing/Other Characters、Paragraph 高级 text-flow/alignment/spacing 与 mixed state 仍 PARTIAL/disabled；Highlighting mutation、Character Borders identity 仍 PARKED。段落 Tabs 的旧 New/OK 读回失败保留，`b0c4ca9` 以原生直接确认接通当前可写段落新增一个左对齐无前导符位置；双 DPR、真实键盘及 ODT 已验证，完整 Tabs 仍 PARTIAL。`13de6f3` 接通比例行距的真实百分比、预设归一及撤销保存重开。2b696bb 续接 At least 与 Fixed 绝对行距及独立 ODF；Leading 保持不可编辑。`5018c74` 接通 Tabs 单项删除及同窗草稿确认，双 DPR、取消、撤销重做与保存重开通过。UPPERCASE/lowercase source `13c6b28` 与扩展大小写 source `7865120` 使用无参数官方命令闭合 selected/current-word 的 UPPERCASE、lowercase、Cycle Case (`Shift+F3`)、Sentence case、Capitalize Every Word 与 tOGGLE cASE（2026-11-30 Step a `lok_init_2` 探针确认 `.uno:UnderlineSingle`/`.uno:UnderlineDouble`/`.uno:SmallCaps`/`.uno:Overline` 的 Core/ODF/Undo/ReadOnly 与 bare `nullptr` `.uno:Overline` 切换均 PASS，但 4 项均不在 `GetKitUnoCommandList()` 中且无独立 `sendUnoStatus` 激活态回调、`.uno:Underline` 混淆单/双下划线，按勾选开关契约均 `PARKED`；东亚全半角/假名命令仍禁用）；source `23d4480` 进一步在官方 `Format > Text` 子菜单第 10/11 项复用 `CHAR-014` Checkable 切换与 `IsActivePayload` 原生布尔架构启用 `writer.shadow`（`.uno:Shadowed`）与 `writer.outlineFont`（`.uno:OutlineFont`），双层拒绝非空未验证参数及 `LoadReadonly`（Formatting 工具栏第 23/24 项保持 `visible: false` 默认隐藏），经 `exact/verification.json`（`31112e85...`）`STRONG` 门禁（`-j4` CTest 38/38、串行 `design-lab` 278/279 仅历史 `classicSaveAsPickerWorkflow()`、私有生产 `--gui-only` 6 PNGs + `verify_reset_odt.py shadow-outline-both`、DPR1/DPR2 聚焦各 4/4）与 5-agent 门禁 PASS 闭合；source `7566879` 连接 collapsed current paragraph LTR/RTL；source `2e3babb` 闭合 No List/Restart/Add to List；source `f586360` + `2a4d1ef` + `b502ca7` + `c7606e2` 进一步在官方 `Format > Lists`（`[4..7, 14]`）、`textContext > List`（`[10, 11]`）与 Command Palette 启用 5 项 `SwListShell` 列表结构命令（`writer.listPromote` / `writer.listDemote` / `writer.listPromoteSubLevels` / `writer.listDemoteSubLevels` / `writer.listInsertUnnumbered`），抽取领域所有者 `ListStructureSessionState` / `ListStructureWorkerState` 并双层拒绝 raw UNO、普通/混合段落及 `LoadReadonly`（`Move*`/`Jump*`/`OutlineBullet`/`SetOutline`/`*ListStyle` 保持禁用），经 `exact-r2/verification.json`（`6973508c...`）`-j1` `STRONG` 验证（`-j1` CTest 38/38 PASS 含 `writer-formatting` 197/197 与 `logic-hardening` 93/93、standalone `design-lab-tests` 286/287 仅既有 `classicSaveAsPickerWorkflow()`、私有生产 6 PNGs + `verify_list_structure.py`、DPR1/DPR2 聚焦各 5/5、`Shared Core Smoke` 5/5）与 2-loop 门禁 PASS 闭合；source `95c621e` 连接 1/1.5/2 行距 popup；source `75886ab`、`fb5ccf4` 与 `5409161` 让 observed named paragraph style 可选择、更新、新建、删除并提供真实 Styles sidebar。Default-style no-op、Edit/完整 manager、localized mapping、其它 style families、精确 previous-list availability、Automatic/custom color、glyph fallback/selected-range bidi/保护与复杂上下文继续 Advanced/PARTIAL/PARKED；完整 Formatting/Writer/Classic 仍 PARTIAL |
| ViewAids / ParagraphLayout / Clipboard / FormatTransfer / ContentImport / TocManage / Spelling | source `91b05ba` 已闭合 Formatting Marks 的 native boolean state、typed API、显式 tile invalidation、history/dirty/save/readonly/helper 与原 Classic toolbar/menu/shortcut/A11y。source `eb7f03a` 先用官方 native `ParagraphPropertiesDialog` 每次读回精确值，闭合 collapsed current paragraph 的 direct left/right/first-line indents；source `0f02053` 又把同一 guarded native dialog transaction 扩展到段前/段后及 Single / 1.15 / 1.5 / Double 行距；source `15142de` 进一步从同版 native Alignment 页读取官方 label 与唯一 checked state，闭合 Left/Right/Center/Justified 四种常用对齐；source `f97fa56` 又读取 Text Flow 页四个 Split Options 的 native label/checked/enabled state，并按官方父子启用关系安全排序 action。三页共用 epoch/context/ticket、native readback、history/save/readonly/helper 防线，独立 ODF oracle 已覆盖 margin/line-height/text-align 与 keep-together/keep-with-next/orphans/widows。hyphenation/breaks、文本 selection/mixed state、高级行距第二值、Alignment advanced controls 和其余 7 页继续 PARTIAL/disabled。source `761f20d` / `f5e7aab` 已闭合 rich Paste + Paste Unformatted common clipboard bounded v1；source `a2f0677` 闭合 `.uno:FormatPaintbrush` one-shot v1。source `8fef270` / test sync `c6f75d2` 又闭合 `.uno:InsertDoc` 的 bounded ODT import、安全 snapshot、history/save/readonly/helper 与原 Classic picker。source `ad4c28a` 闭合 current TOC update；product `aab1307` / application `00c97de` / test sync `ea8b461` 闭合 current TOC removal；source `aee417b` 进一步闭合 current TOC title edit 的精确 native dialog identity/event、typed epoch/context/history fence、Undo/Redo、dirty/save/readonly/helper/late-result、原 Classic 入口及 ODF oracle。default insert + current update/edit/remove 已形成 bounded management v1；高级 index options/types/protected/complex contexts 仍 PARTIAL。source `b7cc426` 通过固定 English dictionary OXT、helper-owned profile provisioning、typed `.uno:SpellOnline` 与真实 tile/current-word、history/save/readonly/helper/Classic UI 证据闭合 en-US Automatic Spell Checking bounded v1；source `8432793` 用真实 native JSDialog snapshot/replay identity 闭合一次拼写更正，source `7454702` 又验证首项/中间项/末项选择、精确 index+文字绑定、history/save/reopen/readonly/helper 与原 Tools/F7/列表键盘/A11y 入口。source `0468ed9` 进一步使用 native Thesaurus dialog snapshot/replay 与 pinned MyThes index 闭合 current-word synonym replacement、Undo/Redo、dirty/save/reopen/readonly/helper 和原 Tools/Ctrl+F7/A11y 入口。source `11ce442`、`d21aff4`、`7cf8e25` 与 `ba05d35` 进一步在官方 `Tools > AutoCorrect > While Typing [0]` 启用 `writer.onlineAutoFormat`（`.uno:OnlineAutoFormat`），抽取领域状态所有者 `OnlineAutoFormatSessionState` / `OnlineAutoFormatWorkerState`，以 `.local/classic-online-autoformat-preflight/exact/verification.json`（`2ce2a252...`）`STRONG` 验证（`-j1` CTest 38/38、串行 `design-lab` 283/284、私有生产 6 PNGs + `verify_autocorrect.py`、DPR1/DPR2 各 4/4）闭合 While Typing bounded toggle v1，而 `Apply`、`Apply and Edit Changes` 与 `AutoCorrect Options...` 仍保持可见禁用。common controlled-en-US proofreading 与 While Typing v1 已形成；selected-text Thesaurus、连续多错误、Ignore/Change All、多 locale、个人词典、AutoCorrect Apply/Options 和完整 dialog parity 继续 PARTIAL/DEFERRED |
| Lifecycle | [STATE](STATE.md)：source `649482f` 的真实空白 Writer 与 source `5f7d1e6` 的原 Classic File > Close 已组成 bounded machine v1；dirty Save/Discard/Cancel、保存重开、readonly、epoch/helper close、mouse/keyboard/Accessible 均验证。source `337a130` / `297f3ed` 又闭合 privacy-safe Recent Documents 的 canonical local identity、MRU、重启、missing/readonly、dirty-open protection、clear-history 与 content-sized Classic submenu。source `d0f6937` 的 Reload preflight 证明 official API path 会跳过 dirty prompt 并替换 object shell，而 raw pinned-LOK dispatch 会 wedge dirty session；source `b3f18b8` 又证明 Repeat 缺少 target-specific state，raw 命令能 mutation 却返回 false。两条命令现均在 session/worker fail closed，待 public replacement / repeat-target lifecycle 后恢复。Print 两次受控调用均 90 秒 stall 且无输出/队列任务，也保持 PARKED；其后独立调度的 Line/Column Break bounded v1 已按 ManualBreaks 节点闭合，当前 READY 以 STATE 为准；完整 lifecycle/Writer 仍 PARTIAL |
| SaveAs / SaveCopy / Pdf / Image / Table | [STATE](STATE.md) / [runtime](../runtime-contract.md)：source `3e3194d` 以 typed non-owning ODT store 闭合 Save a Copy bounded v1；可写 dirty 与 readonly 副本可独立重开，当前文档 identity/dirty/history 不变，alias/stale/late/timeout/helper recovery 有双层 guard。Strong gate 25/26 与 exact DPR1 147/148 均只保留长期 PARKED Save As picker；排除且仅排除该函数的 exact DPR2 147/147、681 captures；TOCTOU、加密/签名、remote/non-ODT 和 power-loss atomicity 未验收。source8d 完整 CTest14/14、Foundation15、两 DPR688 PNG，PNG双层context/epoch/预算、官方入口/picker/焦点/中文继续输入、Undo/Redo/保存/移走原PNG后ODT重开及独立像素/原文检查通过。高级图片管理/保护/物理设备/Human未验收，PNG普通v1有界机器closure candidate。Table真实typed API/Classic UI/no-blur尺寸/IME cells/Undo/保存重开与32文件oracle已验证；Void false不等于未修改。context自动恢复/Tab dirty未知PARKED；四个行列前后操作及B2/多段严格ODF已验证；三删除槽与last-row/column/readonly/history/ODF通过；source dd815c3 新CTest16/16、删除后无refocus真Fcitx及十ODT通过；DPR1新执行renderer a4，DPR2旧a4基线，本次NOT RUN；native跨操作history另十ODT通过。basic v1有界机器出口，完整Table仍PARTIAL；source648290a环绕 HIGH CTest17/17、ImageWrap10、两DPR55/408PNG零warning，guard/readonly/history/立即保存/原UI已闭合普通v1；完整Image仍PARTIAL。source `e5d7bac` 已闭合 To Paragraph/To Character/As Character 三种 selected-image anchor action-only v1、真实 history/save/readonly/helper 与原 Classic 入口；六个 null query 证明当前 radio state 继续 PARKED，To Frame 保持 disabled。source `8d2f717` + `6ff0932` + `10c79e2` 进一步在官方 `Format > Arrange`、`imageContext > Arrange`、选中图片 `Frame` 工具栏（`classic-frame-icon-sources.json` 22 项深浅 Colibre 资产）与 Command Palette 接入 `IMAGE-011..014`（`Bring to Front` / `Forward One` / `Back One` / `Send to Back`），抽取领域所有者 `ImageArrangeSessionState` / `ImageArrangeWorkerState`，双层拒绝 raw UNO 与 `LoadReadonly`（DrawShell-only `To Foreground` / `To Background` 保持禁用），并以 `.local/classic-image-arrange-preflight/exact/verification.json`（`eff7fd2d...`）`-j1` `STRONG` 验证（`-j1` CTest 38/38、串行 `design-lab` 284/285 仅既有 `classicSaveAsPickerWorkflow()`、私有生产 6 PNGs + 像素翻转 + `verify_image_arrange.py`、DPR1/DPR2 聚焦各 4/4）与 5/5 严格门禁 PASS 闭合。source `a1372ac` + `95db0c4` + `2fb5591` + `260a58d` + `e24de85` 进一步在官方 `imageContext > Align Objects`（`graphic.xml` `.uno:ObjectAlign`）、选中图片 `Frame` 工具栏（`.uno:ObjectAlign` 下拉与 `classicFrameOverflow`，共计 12 条已接通 Frame 命令 / `classic-frame-icon-sources.json` 24 项深浅 Colibre 资产）与 Command Palette 接入 `IMAGE-015..020`（`Left` / `Centered` / `Right` / `Top` / `Middle` / `Bottom`），抽取领域所有者 `ImageAlignSessionState` / `ImageAlignWorkerState` 并保留水平 `STATE_CHANGED` `checked` 跨瞬态 `EMPTY`/`asChar`/invalidation 复位与 `Undo -> Save -> Redo`（垂直三项保持 `checkable: false`），双层拒绝 raw UNO、空选区/`As Character` 与 `LoadReadonly`，并以 `.local/classic-image-align-preflight/exact-r3/verification.json`（`b2eee6b5...`）`-j1` `STRONG` 验证（`-j1` CTest 38/38、完整隔离 `design-lab` 285/286 仅既有 `classicSaveAsPickerWorkflow()`、`image-tests` 30/30、`20/20` + `6/6` 压测、私有生产 6 PNGs + `meanX` 移位 + `verify_image_align.py`、DPR1/DPR2 聚焦各 4/4）与 5/5 严格门禁 PASS 闭合。source7daaf16分页API/UI与HIGH CTest17/17、Writer14、Formatting30、DPR1 58/426通过；两完整DPR2均57/58，旧Save As预选失败保留，HIGH checkpoint/push PARKED。literal Find native九case/五ODT/selection/readonly/history及eb8307e API、45a48a2实际UI有界Task已验证；605ac5a跨页/窄屏Tab/CtrlF/实际tile收敛后正文已验证；完整HIGH Gate PARTIAL / shared SaveAs gate PARKED，不把专项算Feature |
| ManualBreaks / SpecialWhitespace / Find / TableManagement / Notes / Review / PageStructure / Sections | [STATE](STATE.md)：普通body Page、Line、Column 三种常用 break 及物理页typed API/原GoToPage、forward/backward单段选区均已实际验证。Line 使用官方 `.uno:InsertLinebreak` / `Shift+Return` 与 ODF `text:line-break`；Column source `1b1640e` 使用 `.uno:InsertColumnBreak` / `Ctrl+Shift+Return`，以 history/context 后置条件避开 false receipt，并由真实 `fo:break-before="column"`、Undo/Redo、dirty、save/reopen、readonly、helper、原 Classic mouse/keyboard/A11y 与 DPR1/2 验证。source `7e0d36c` 又在官方 `insertbreak.ui` 结构上组合三条 typed workflow，闭合原 `Manual Break...` 的 mouse/keyboard/focus/A11y、中英、readonly、stale-document 与 DPR1/2 bounded dialog v1；Restart Location、Page Style、Change page number、Help 和复杂 context 仍明确 disabled/PARTIAL。source `4769f6a`、`d5807bd`、`ad169bc` 依次闭合 `.uno:InsertNonBreakingSpace`、`.uno:InsertHardHyphen` 与 `.uno:InsertSoftHyphen`；三者均使用 native history/context 后置条件避开 false receipt，并以 U+00A0 / U+2011 / U+00AD ODF oracle、Undo/Redo、dirty、save/reopen、readonly/helper 与原 Classic UI 验证。其余五个低频 formatting marks 保持独立未实现，不阻塞切换更高收益 0→70 工作。Literal Find、current-match Replace、Replace All 与 source `2c81503` 的 Find All bounded machine v1 已闭合；Find All 使用结构化 native geometry/count，readonly/history/dirty/save/reopen/helper 与原 Find Bar 入口均有证据。source `7c94b4b`、`1bb2c49` 与 `d5ab313` 又在 Find and Replace「其他选项 > 正则表达式」以同一 Literal Search typed 架构（`AlgorithmType=1`、`AlgorithmType2=2`）与 capability-epoch 防线闭合只读式 Find Next/Previous 与 Find All bounded v1（含 `^$` / `$` 空段落匹配，与 Whole words/Current selection only 互斥，继续禁用 Replace/Replace All），Formatting 7/7、Logic 7/7、DPR1/2 各 6/6、Shared Core 5/5、私有生产 gui-only PASS、授权注册 37/38 与串行 `design-lab` 269/270（`design-safety` 17/17，仅既有 Save As picker；保留 `1bb2c49` `^$`、`zh_CN`/`en_US` 与 `-j4` TOC 负证据）已在 `exact-regexp-fix` 验证；regex Replace/Replace All、regex Current selection only 与保护/复杂选区仍为 PARTIAL。source `9c9809e` + `45ba589` + `fb793ae` 进一步在同架构接通正则表达式 `Replace` 与 `Replace All`（`regularExpressionReplaceSupported` 能力与 epoch 门禁、`$2-$1` 反向引用、空替换 `""`、同段及连续相同段落单步替换、跨段 `^$/$` 不签发 ticket，双层拦截 raw `.uno:ExecuteSearch` 与只读写入；`45ba589` 修复 `finishLiteralReplace()` `foundNext` 连续相同段落确认、`worker_main.cpp` `send()` 主线程 queued marshaling 及 `verify_regex_replace.py` `<text:s/>`/`<text:tab/>` 展开；`fb793ae` 修复 `physicalPageNavigationNativeGuards()` 可见光标回调等待），Formatting 18/18、Logic 11/11（0 `QSocketNotifier` 警告）、DPR1/DPR2 各 14/14、Shared Core Smoke 5/5、私有生产 `gui-only` PASS（含保存重开读回与只读禁用）、授权注册 CTest `-j4` 37/37（`writer-formatting` 182/182、`logic-hardening` 84/84）与串行 `design-lab` 271/272（仅既有 `classicSaveAsPickerWorkflow` 失败；保留 `readonly-all.log` 与 `exact-remediation/registered-raw/formatting.txt` `-j4` page guard 竞态负证据）已在 `.local/classic-regexp-replace-preflight/exact-remediation-v2/verification.json` 验证；source `22aaf5b` + `a3fdbde` 进一步在同架构接入单段 `Current selection only` 下的正则 `Find All` 与 `Replace All`（`scopedRegularExpressionSupported` 能力与 epoch 门禁、`LmReplaceDialog` 传递 `selectionScopeGeneration`/`selectionScopeCaret`、`Find Next`/`Find Previous`/`Replace` 在仅当前选区下继续禁用、`Whole words only` 保持互斥、no-match 保留 `scopeCurrent` 且 `!dirty`、只读/越界/跨段与旧 helper 均 fail closed，`a3fdbde` 修复 `DesignSafetyTests::establishBodyCaret()` 光标同步且未改应用与 worker 二进制），Formatting 24/24、Logic 13/13（0 `QSocketNotifier` 警告）、DesignSafety 17/17、DPR1/DPR2 各 18/18（30 PNG、`qmlWarnings=[]`）、Shared Core Smoke 5/5、私有生产 `gui-only` PASS（可写选区 Find All→Replace All `$2-$1`→Undo→Redo→Ctrl+S 重开 3 段 ODF 与只读禁用）、授权注册 CTest `-j4` 37/37（`writer-formatting` 186/186、`logic-hardening` 84/84、`design-safety` 17/17）与串行 `design-lab` 273/274（仅既有 `classicSaveAsPickerWorkflow()` 失败，保留 `22aaf5b` `exact/registered-raw/design-safety.txt` `-j4` 光标竞态负证据）已在 `.local/classic-regexp-scoped-preflight/exact-v2/verification.json` 验证；跨段落/多范围 `regex Current selection only` 与保护/复杂选区仍为 PARTIAL。单层Select Table/Cell/Row/Column、Split Cells 与 current-cell Table Properties 三个 slice 均通过真实 history/save/readonly/helper 与原 Classic UI；source `934607a` + 测试隔离修复 `607b942` 进一步在原 `Table > Split Table...` 与上下文底部 `Table` 工具栏（`splittable.svg`）启用 `writer.tableSplitTable`（`.uno:SplitTable` `Type=1..4`）并抽取 `TableSplitSessionState`/`TableSplitWorkerState`，双层拒绝 raw `.uno:SplitTable`，完成 4 种模式 ODF、单步 Undo 合并与 Redo 恢复、`LoadReadonly`、私有生产 6 PNGs、`table-tests` 6/6、`writer-domain-state` 3/3、`logic-hardening` 3/3、DPR1/DPR2 聚焦 9/9（`qmlWarnings=[]`）、`-j4` CTest 38/38（`architecture-runtime` 29/29/1 skipped、`table-split-table` 6/6）与串行 `design-lab` 277/278（保留 `negative-934607a/` 与仅既有 `classicSaveAsPickerWorkflow()`）；source `5d87b051` 进一步将 `tableobjectbar.xml` 上下文底部 Table 工具栏扩展为 `17` 项 `tableDockCommands`（新增 `TABLE-020` Caption、`SORT-002` Sort 与 action-only `TABLE-012` `CellVertTop`/`Center`/`Bottom`、34 项深浅 Colibre 资产、`tests/TableToolbarTests.cpp` 及 188 行字节一致 RFC 8259 raw-UNO/JSON 守卫）；source `730f3fd0`（及 `table-select` watchdog 校准 `464d640a`）通过 `TableDistributeRows{Session,Worker}State` 与 Challenge-1 `UndoCount +1` 门禁闭合 `Table > Size > Distribute Rows Evenly`（`TABLE-023`）bounded v1，并凭 20 例 Step-a unipoll 实证（`preflight-evidence.json` SHA256 `e1f990d5...`）将 `.uno:DistributeColumns`（`TABLE-024`：1.01-twip Undo 漂移与 DC-P2 单列伪撤销）与 `.uno:MergeTable`（`TABLE-025`：`SwMergeTableDlg` 同步 VCL 模态挂死与 Undo 伪表头污染）归档为 `PARKED`，`.uno:OptimizeTable` 保持未接通禁用；Merge、嵌套表、非折叠选区、Sizing、Number Format、Unprotect、Row Split/Header Repeat 具有明确 native blocker/边界，Table formatting bounded machine v1 已退出而完整 Table 保持 PARTIAL。source `cf9ce6c` 闭合 exact-Tab Table to Text bounded v1；source `4ce3696` 又以真实 native selection digest/byte identity、epoch/context/ticket guard 和 redline fail-closed 闭合 exact-Tab Text to Table bounded v1，exact 2×2、Undo/Redo、dirty/save/reopen、readonly、helper 及原 Classic dialog/keyboard/focus/A11y 均有证据。validation maintenance `09aa8cb` 只同步 CTest/planner；shared-desktop raw CTest 23/26 保留既有 Save As、Wayland focus timeout 与 foundation watchdog 负证据。私有 strong gate 注册 CTest 25/26 只保留已登记 Save As，Shared Core Smoke 11/11；exact software DPR1 完整执行 146/147、680 PNG，qualified DPR2 排除且仅排除该函数后 146/146、679 PNG，先前完整 DPR2 146/147、680 PNG 及 raw warning 仍保留，report `qmlWarnings` 为空。固定 Reviewer 实际看到 5 张同源截图，支持 bounded common v1 且未发现 P0/P1；转换呈现 P2 PASS，完整 Classic dialog fidelity HOLD。完整 delimiter/options 和复杂 context DEFERRED；current-cell `.uno:InsertFormula` 已因 pinned Core 空单元格 Undo 残留计算结果且 public LOK 无安全替代 API 进入 PARKED。Automatic notes、bookmark insertion、web hyperlink、bookmark reference 与 Page Number／Page Count／Fixed Date／Title 四种 automatic fields v1 已闭合；application `6b8d7c9` 又闭合 live catalogue/Go To/exact Delete bounded management v1，readonly/dirty/history/helper 和原 dialog keyboard/mouse/A11y 已验证；validation `43e6268` 下 raw CTest 22/23 仅保留既有 Save As，exact DPR1/DPR2 各 144/144、各 669 captures。rename/protection/complex-hidden target 保持 PARTIAL/DEFERRED。Comments基础管理与 Track Changes catalogue/navigation/decision/visibility v1 已闭合，edit/reply/resolve/recording blockers 保留；source `319ab30` + `4a54c05` 进一步在官方 `Edit > Track Changes [12]` 与 `textContext [29]` 启用 `writer.reinstateTrackedChange`（`.uno:ReinstateTrackedChange`，`Reject but Track` / `拒绝但保留记录`，仅限 `Insert`/`Delete` 修订；抽取领域状态所有者 `RedlineDecisionSessionState` / `RedlineDecisionWorkerState` 并双层拒绝 raw `Reinstate*`/`Accept*`/`Reject*`/`Previous*`/`Next*` 与 `LoadReadonly`，`Format` 修订与 `RedlineProtectionKey` 文档安全 fail closed），并在 `.local/classic-reinstate-tracked-change-preflight/exact/verification.json`（`124f1a72...`）完成 `STRONG` 验证（`logic-hardening` 3/3、`design-safety` 17/17、`formatting` 8/8、DPR1/DPR2 聚焦各 7/7 `qmlWarnings=[]`、`validation-gui` 3/3、`Shared Core Smoke` 5/5、私有生产 `--gui-only` 6 PNGs + `verify_redline.py`、`-j1` CTest 38/38 PASS 含 `writer-formatting` 193/193 与 `logic-hardening` 89/89 + 串行 `design-lab` 282/283 仅既有 `classicSaveAsPickerWorkflow()` 失败，保留 `negative-design-lab-run1/` 瞬态竞态负证据；`ReinstateTrackedChangeToNext`/`ReinstateAllTrackedChanges` 及 `Format`/受保护修订保持禁用）；source `d16bc4a` 进一步在官方 Navigator 树（F5 浮动窗口与停靠 Sidebar `NavigatorDeck`）启用基于 `.uno:ViewAnnotations` / `DocumentSession::comments()` / `goToComment()` 的 `Comments` 目录与跨页跳转（`Headings`（`NAV-001`）等其余 13 类保持禁用且 0 子行，0 批注或错误时禁用；非模态/Sidebar 跳转回焦正文、`Escape` 关窗回焦、实时插入/删除/`Ctrl+Z` 同步与 `LoadReadonly` 原件不变），并在 `.local/classic-navigator-comments-preflight/exact-v2/verification.json` 完成 `STRONG` 验证（Formatting 8/8、Logic 7/7、`validation-gui` 4/4、DPR1/2 各 10/10 `qmlWarnings=[]`、Shared Core Smoke 5/5、私有生产 `--gui-only` 9 PNG PASS、`-j4` CTest 37/37 PASS 含 `writer-formatting` 188/188 与 `logic-hardening` 85/85 + 串行 `design-lab` 274/275 仅既有 `classicSaveAsPickerWorkflow()` at `DesignLabTests.cpp(19328)` `1004121ms`，保留 `exact/` `20261126-104315-40f3e39465` 与 `exact-v2` `20261126-114111-333d2d6655` 负证据）。source `4d05f4f` 闭合 named ordinary section insertion；source `7fc315c` 进一步闭合 exact-one rename；source `9226859` / test sync `aa6b98d` 又闭合 exact-one removal 的 native dialog identity、wrapper-only mutation、代表性格式 ODF oracle、history/save/readonly/helper/quarantine 和原 Classic 入口。multi-target/options/link/protect/hide/condition/columns 继续 PARTIAL/DEFERRED；Sections Product Batch Reviewer 当前 REVIEW_PENDING。Classic statusbar 的 page/word 与 LanguageStatus、三种 common language/三 scope 已闭合 bounded v1。source `a02d624` 以固定版 native sentinel 补齐选区“不检查拼写”，证实邻词波浪线、ODF 文本、重开与键盘路径；完整 locale catalogue、词典/拼写/断词仍 PARTIAL/PARKED。Page Structure 高级 blocker保留；完整 Classic/Writer 继续 PARTIAL |
| FieldMaintenance | [STATE](STATE.md) / [coverage](../ui/command-coverage.csv)：source `14cab8b` 以 typed argument-free `.uno:UpdateFields`、epoch/history/exclusive-operation guard、native dirty ownership与受控 bookmark-reference ODF oracle 闭合原 `Tools > Update > Fields` / F9 普通 v1；exact registered CTest 30/30、Shared Core Smoke 11/11、DPR1/2 各 5/5。source `5be6748` 又依据 official `FN_UPDATE_ALL` 明确开启 link update 并连带 index/chart/OLE 的事实，在 session/helper 双层拒绝 raw `.uno:UpdateAll` / `.uno:UpdateAllLinks`。source `69e1c0c` 固定 `.uno:UpdateSelectedField` 缺少 current-field identity 且真实 Undo 不恢复可见 field 的 P1 负契约；该历史负证据继续保留。source `84d0100` 在精确 26.8.3.1 Engine 上新增 opaque current-field identity 与同一 Core 临界区的 identity-correlated update receipt，闭合 bookmark-reference 普通 v1、clean modified/history、readonly、stale/absent/different identity、save/reopen、helper restart 及原 Classic mouse/keyboard/focus/A11y 入口；raw generic dispatch 仍双层拒绝。Update All/external-link refresh 保持 PARKED，index 与完整 field management 继续 PARTIAL；M6-1 不推定通用 operation receipt 或其它 field 类型完成 |
| IndexEntry | [STATE](STATE.md) / [coverage](../ui/command-coverage.csv)：product `711d660` 闭合 exact selected ordinary-body text 的 Alphabetical Index Entry bounded v1；typed epoch/context/selection identity、native dialog controls、history/save/readonly/helper、ODF paired-mark oracle 与原 Classic mouse/keyboard/focus/A11y 已验证。`.uno:IndexEntryDialog` 因无 public current-mark identity/受支持 modal action transport PARKED；Citation 只暴露 raw modeless window、无 typed record/control contract，也 PARKED。collapsed/complex/table/protected selection 与其它 index types/options 继续 PARTIAL |
| Interaction / A11y | [IME](../input-method-integration.md)、[无障碍](../accessibility-status.md)：本批次 native checked / Return / Accessible press / readonly 回归；共享桌面失焦与候选“时节”失败保留，实际 Fcitx 候选身份/输入/保存同步在隔离 KWin virtual Wayland 完整回归通过，物理桌面长期稳定性 PARTIAL。当前段落/受限 replacement，不能推定全文读屏/实机 |
| Platforms / Runtime | [平台](../platform-compatibility.md)、[runtime](../runtime-contract.md)、[ADR](../decisions/ADR-001-ui-framework.md)：Linux 有证据，M0b（`31f14ac3`）已验证双固定 `libreoffice-25.8.3.2` 运行时布局（官方签名 TDF `8ca8d55c` `libmergedlo.so` 与历史 Dev `f48bd21e` `libsofficeapp.so`）并加固清单/符号链接/FIFO fail-closed；clean Core CI、依赖闭合及 Windows/macOS 与发行闭合仍 `BLOCKED`/`PLANNED` |
| Governance / Main / Daily | [收敛记录](git-governance.md#当前主线收敛--2026-10-11)：Qt 已正式进入 main，PR #1 已 MERGED，图片审查与三笔最终治理已收拢，退休分支清理完成。Daily 默认 main；STATE 当前启用持久 AUTONOMOUS_DEVELOPMENT，bounded maintenance 完成后恢复 Active Milestone。Human 视觉验收仅约束完整 Classic 基线；固定外部 ChatGPT Reviewer 在每个有意义的 Product Batch 结束或约 3–5 个 substantial Features 后独立复核，并在主观 Classic、完成度争议、架构边界或连续不收敛修复时触发；它不是逐 Task 同步审批器，暂不可用只记录 REVIEW_PENDING/PARKED 且不阻塞无关 READY |
| FlutterArchive | [STATE](STATE.md)：56e05c2 本地分支完整 blobs 与十文件恢复匹配，旧 checkout 不变；独立远端归档已验证，归档不合入 Qt |
| Governance | 此前 27 项恢复测试保留原 19 项，本次 28 项另证明覆盖 CSV 只是文档、QML 与未知 CSV 仍阻塞旧应用 identity；原有测试并覆盖三分支/main 正常 FF、竞争/回退/缺引用/重复与未知活动引用；4 项图标提取及真实 Mermaid 解析通过。[静态 CI](../../.github/workflows/static-quality.yml) 的历史 push/PR 已实际通过，当前 HEAD 运行另核对；Node 24 Actions 固定 SHA，hosted 不替代 Core/GUI |
| Reviewer | [Chrome 实验](chrome-review.md)：有限文字闭环和 2026-10-11 PNG/JSON、四图对照及完整回复读取 VERIFIED；固定长期 Reviewer 的增益/稳定性仍 PARTIAL。2026-10-12 固定 Reviewer 实际四图和一次澄清已完成，新增组合清除格式测试意见与 native no-op 修订；新清除实现二审 NOT RUN，不表示后台运行 |
| Baseline / Release | 是未来验收目标；Classic 基线不等于全部 Writer 功能，发行依赖与全文/平台条件继续独立保留 |

架构维护 source `dfbb44e` 在不改变 proofreading 产品语义的前提下，将 spelling dialog 的
ticket/context/deadline/result/reset 事务状态从 `DocumentSession` / `LibreOfficeWorker` 提取为有界
domain owners；shared document identity、epoch、dirty/save/history 和 global lifecycle authority 仍由 facade
拥有。该变更不增加新的 roadmap 功能节点，完整 Spelling/Writer 仍按原节点保持 PARTIAL。

Page Structure 当前增量：source `9571ac2` 闭合当前 page style 的 1–3 个 automatic equal-width
`Format > Columns...` bounded v1。selected text、section、frame、manual width/spacing 与完整 dialog
fidelity 继续 PARTIAL；提交后的 Shared Core 受 active-host per-run Human gate 约束而 NOT RUN，不能从
前一产品 source 继承 PASS。完整 Page Structure、Classic 与 Writer 状态不变。

Classic 可见菜单当前增量：产品 source `0302dae` 已按官方 text-context alias 把
`Format > Align Text` 四个水平项目连接到既有 typed paragraph alignment Registry，三个
object/table vertical 项继续 disabled。应用 source `745dc4f` 的 native/QML/DPR1/DPR2/Shared Core 验证
已闭合；测试维护 source `9570410` 的完整 Design Lab 为
**219 PASS / 1 既有 Save As FAIL / 1 独立 Fullscreen SKIP**。
这个 bounded Feature 已达到 machine Feature Done，但不扩大为完整 Paragraph/Classic 完成。
`Format > Watermark...` 仍缺 exact Undo/Redo transaction，保持 PARKED，不用 raw UNO 或乐观状态绕过。

Classic View 菜单当前增量：产品 source `df2d261` 把官方 `View > Page Layout`
的 Single Page per Row、Multiple Pages per Row、Book View 按原顺序连接到已有
typed/native ViewLayout contract；验证 source `417e5a0` 的 domain **4/4**、native **3/3**、
production menu DPR1/DPR2 各 **3/3** 及 Shared Core **11/11** 全部通过。该 bounded Feature
为 machine Done，但完整 View 菜单、跨 toolkit 视觉与 Human/Reviewer 验收仍
**PARTIAL / REVIEW_DEFERRED**。Normal/Web radio pair 的 pinned-runtime preflight 已因初始/dispatch 后
均无 authoritative mode state 而 PARKED；Show Whitespace 也因相同 state 缺口 PARKED，不再重复 probe。

Classic Zoom 当前增量：产品 source `054e7f4` 以当前 physical page extent 实现 Entire Page 的
width/height fit；source `0ad74c2` 又以当前 page + authoritative horizontal-ruler text area 实现
Optimal text-width fit。菜单、status dialog、mouse/keyboard/focus/A11y、readonly、dirty/history、
DPR1/2 与 Shared Core 已闭合；read-only LOK 无 ruler state 时 Optimal fail closed。任意 Columns 与
Human/Reviewer 主观视觉验收继续 **PARTIAL / REVIEW_DEFERRED**。当前 GUI-first remainder inventory
可见 `View > Show Boundaries` 已因 initial/dispatch 后都没有 authoritative checked state 而 PARKED；官方
Quick Find deck 又因缺逐结果 identity/snippet/page grouping/navigation contract 而 PARKED。当前 GUI-first
inventory 转向 Properties Character 中已有 native-backed direct controls，不扫描相邻 UNO 能力，也不把
两次失败后已回退的 Sidebar Line Spacing popup 当作完成。

Classic Table Properties 已接通 `1cd61bd` 的居中双列列宽和 `64789df` 的固定宽度左／右对齐。隔离生产及独立 ODT 验证两列、总宽和一步撤销。自动宽度列编辑及 Automatic 转 Left/Right 仍等待精确原生历史。其他尺寸、复杂表格和整体视觉继续 PARTIAL。

Classic File > Properties 在 `766b3fa` 接通标题与主题。四字段通过固定版 Description 对话框的一次确认、重新读取和保存到 ODT。生产走查覆盖取消、键盘流程与焦点，readonly 保持查看。完整源对话框与其他页签仍 PARTIAL。

Classic Export as PDF 在 `b3791ec` 按固定版 Images 顺序加入 JPEG／无损。隔离生产窗口导出后由独立 PDF 解码器核对原图 RGB，测试同时覆盖物理单页、只读与未保存源。`794ff35` 在同一区域接通每次导出的 JPEG 质量 1–100，真实 PDF 大小与独立解码证明两档差异。`cecb101` 接通原 Images 降采样选项，私有生产与独立解码确认了关闭和自定义 240 DPI 两档。`9b8753c` 加入本次导出后查看，私有关联阅读器只收到已确认产物。完整 PDF Options 仍 PARTIAL，Selection 有单独的原生 dirty 阻塞。

Classic Save a Copy 在 `9f2fdf5` 增加普通 DOCX。独立 OOXML、生产取消与实际保存覆盖文件类型、当前未保存编辑、只读、保护原件及后续 Save。高级格式兼容性和平台选择器视觉仍 PARTIAL。

Classic 上下文底部 Table 工具栏与 `Table > Size` 当前增量：source `5d87b051` 将 `tableobjectbar.xml` 底部工具栏扩展至 17 项 `tableDockCommands`（含 `TABLE-020` Caption、`SORT-002` Sort 与 action-only `TABLE-012` 垂直对齐、34 项深浅 Colibre SVG 与 RFC 8259 raw-UNO/JSON 守卫），source `730f3fd0`（及 `464d640a` `table-select` watchdog 校准）闭合 `Table > Size > Distribute Rows Evenly`（`TABLE-023`）bounded v1 并将 `Distribute Columns`（`TABLE-024`）与 `Merge Table`（`TABLE-025`）经 Step-a unipoll 实测归档为 `PARKED`。post-M1/M2 全量剩余审计确认 12 个核心 Writer 表面均已无 P1 常见可见缺口（剩余未停放可见命令 81.6% 为专科/非 Writer/表单/绘图/外部能力），项目进入既有 Human 指定的约 90% 成熟度集中复核检查点（`REVIEW_DEFERRED` → 私有 KWin `--gui-only` 全流程 source-blind 黑盒 UX 复走查与集中人工/固定 Reviewer 复核）。

ParagraphLayout 当前增量：source `02fe8c9` 已把官方 Text Flow `LabelHyphenation` / `checkAuto`
接入既有 guarded native Paragraph transaction，并用 Undo/Redo、dirty、save/reopen、readonly、helper、
ODF `style:text-properties/fo:hyphenate` 与 DPR1/DPR2 实图闭合 Automatic Hyphenation bounded v1。
Breaks 与高级 hyphenation 继续 PARTIAL；Tabs 因 product readback 稳定回到 1.50in default 而 PARKED，
不发布焦点/时序启发式。下一 READY 以 STATE 的 visible Text Flow Breaks preflight 为准。

Classic 的短菜单视口已完成有界滚动与 AT-SPI 修复。平台视觉 Pass 1 的 KDE 黄金场景机器验证完成。
窗口和工作区色、菜单字体、标尺与工具栏分配和真实字号／滚动操作已有生产证据。GTK3 作为独立次参考，
同一显式 Letter ODT 的页宽一致。普通 Formatting 入口密度、Sidebar 分配、特定状态画法与最终视觉验收仍 PARTIAL。
结构、VCL 布局、平台和主题差异见 [Classic 参考矩阵](../ui/classic-reference.md#classic-source-and-platform-reference-family--2026-11-18)。
普通 Compact Formatting 现在直接显示已有行距入口，窄窗通过更多命令可达。正文焦点与 Ctrl+Z
已用同版本 KF6 参考和 Qt 生产路径验证。
Classic viewport 增量 `81a5818` 对齐横标尺与纵向滚动条的起始高度，保留原画布、滚动与侧栏宽度。
`abdd3f6` 将只读横标尺对齐原生纸面宽度、偏移和刻度零点，实际验证缩放、水平滚动和物理页切换。
`4d0a575` 闭合 Classic 桌面侧栏拖宽与本窗口内重开保留宽度。侧栏默认宽、互动标尺和平台样式仍 PARTIAL。
`ca806bb`、`7e13a3c` 与 `133b4a7` 验证 Styles 首开定位、F11 隐藏及重开、焦点与侧栏高度变化。
`67ff6a1` 恢复 Styles actions 菜单的真实新建与更新。模板载入因原生 Undo 未恢复导入样式继续 PARKED。
`a8d72b1` 闭合菜单的简体中文与禁用态。`a44dd4c` 修复 Compact 按钮越过侧栏边界，最小和首次展开宽度继续 PARTIAL。
`de19fdb` 让 Compact Styles 拖动下限由控件内容决定，`7caa8ca` 接通官方 Ctrl+F5。首次展开宽度继续 PARTIAL。
`876ebc1` 连接独立的浮动 Navigator 与既有页码、书签组件。侧轨保留停靠面板。
`41bc5e7`、`e6f5627` 闭合 Classic 主窗返回正文与默认侧栏／工具栏焦点循环。
`3325660` 闭合从真实 F10 进入 File、切 Edit、返回正文和进入 Open 文件选择器的键盘路径。工具栏内部方向键和
原生 Sidebar Help 焦点差异继续 PARTIAL。`01c7e19` 闭合正文单独 Escape 触发的错误保存提示；
受控生产前后对照与真实编辑保留均已验证。`b38e8f1` 恢复 Properties 的 Style 区和真实段落样式应用、保存重开，
并保留 Clone Formatting 与 New Style 的既有状态和焦点。原生 Style 标题选项与高级 Edit Style 仍 PARTIAL。
`0db84f0` 恢复 Standard 的方向键、Home／End 与 Escape，并实际通过键盘打开、取消文件选择器。
`fd35d3b` 闭合 Formatting 按钮 Esc 回正文，实机验证纯键盘字号取消、确认、保存与重开。
`a66d0df` 闭合 Formatting 图标左右键、进入字号和字段内光标边界。Formatting Home/End 与原版 Standard
最后 Draw Functions 仍 PARTIAL。
`e486b7b` 闭合从 Standard Open 用下方向键进入真实最近文档、Esc 回原按钮和 Enter 打开文件选择器。
`85737e5` 会通过文档关闭和保存保护执行 Ctrl+W，避免将关闭传给原生 helper。
`5721066`、`47db9aa` 在对应的 Qt 空白工作区呈现打开、新建和真实最近文档。关闭时折起编辑控件，重开后恢复。
私有生产走查完成选择本地文档、重开和焦点验证。`2b8c71c` 的独立应用菜单和 `dc7373e` 的最近记录
操作处于本地 checkpoint。完整 Start Center、其他模块和缩略图仍 PARTIAL，Qt DPR1 组合收尾待复核。
Writer 最近文档已提供固定版 Colibre 类型卡片。私有生产与专项测试验证了打开、方向键导航、失踪项和移除历史。
`80fb831` 为打开与新建补齐固定版 Colibre 图标。`6432031` 移除起始中心的 800 px 可见性门槛。731×510 与 390×600 已在私有生产通过；`03cb64f` 的两档专项解决组合收尾，当前注册回归仍需核对。
`aee288f` 补上起始中心单文件 ODT/DOCX 拖入及空状态提示，隔离生产走查已验证拖入、回正文及可写 ODT 保存重开。当前批次仍 PARTIAL，验证进度见 STATE。
`a17ae44` 让从起始中心打开失败的用户就地重试，私有生产已通过提示、键盘打开及换开受控文件。原生损坏包修复和提前结束等待仍 PARKED。
`b903248` 接入 Classic Tools > Options 的界面语言切片，应用级菜单、实时切换和重启保持已验证。完整配置树仍 PARTIAL，Writer 文档语言保持独立。
`040994a` 让短窗口的 Properties 拥有独立滚动条并在按 Tab 时揭示焦点，下部项目符号和编号可达。
当前 READY 与退休条件继续由 [STATE](STATE.md) 记录。

图使用 [Mermaid 官方 flowchart 语法](https://mermaid.js.org/syntax/flowchart.html)。
只维护这张依赖索引与现有领域文档，不建立第二份功能 Registry 或历史日志。

Formatting v1 出口与高级延期项见 STATE；当前 candidate 为有界机器验证，完整阶段 PARTIAL，不能把 FontSlice DONE
当作 Milestone DONE。Validation budget 已分 Task / Feature / Product Batch / High Risk 四级，Task 与普通 Feature
不默认支付完整矩阵与逐提交 push/CI；
高风险/Milestone 保留强验证。v1 后重新比较 Save As/PDF/Image/Table，不把高级格式无限串为
普通文本出口依赖。
