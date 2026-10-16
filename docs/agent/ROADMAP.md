# 项目依赖与进度

状态来自 [STATE](STATE.md) 索引的实际报告，不使用百分比。DONE 只代表节点中
写明的有界成果完成；IN PROGRESS 表示已部分实现，可能当前暂停；BLOCKED
需要新证据、环境或决策；PLANNED 尚未实现。箭头表示后项验收所需的前置，
不是要求所有并行工作按同一顺序开发，也不是自治调度的全局停止条件。Qt main
已正式接入；Human 视觉/发行门禁只阻塞相应验收，不阻止 main 的正常产品开发。

```mermaid
flowchart TD
    Qt["DONE: Qt 根目录构建与迁移验证"]
    Lok["DONE: 固定 ABI / helper / 真实 Writer 基础验证"]
    Safe["DONE: 有界 tiles / cache 收敛 / 保存保护子集"]
    Structure["DONE: 官方 XML / Standard 32 + Formatting 25 图标 / 分隔符"]
    Evidence["DONE: 可重复截图工具 / v2 基线 / 同机官方 normal-state preflight"]
    Ui["IN PROGRESS: Classic 视觉与交互完整复刻"]
    Commands["IN PROGRESS: 真实 Writer 命令覆盖"]
    FontSlice["DONE: 字体/字号/字体颜色有界工作流与保存/只读边界"]
    Formatting["IN PROGRESS: Common formatting + list continuity bounded v1 DONE / advanced PARTIAL"]
    Lifecycle["IN PROGRESS: New + Classic Close bounded v1 DONE / Print PARKED"]
    ContentInsertion["DONE: Special Character + default TOC + Formula Object bounded v1"]
    Language["DONE: LanguageStatus + 三种 common language / 三 scope bounded v1"]
    SaveAs["DONE: ODT/DOCX Save As 普通 v1 机器工作流 / 高级 fidelity 未验收"]
    Pdf["DONE: 默认 PDF 导出 v1 身份/dirty/真实 UI / 高级未验收"]
    Image["DONE: 嵌入 PNG v1 / Undo保存离线重开 / 高级未验收"]
    Table["DONE: basic Table v1 有界机器出口 / 完整Table未验收"]
    ImageWrap["DONE: 六种图片环绕v1 / 原入口与保存history / 高级PARTIAL"]
    ImageAnchor["BLOCKED: 当前anchor状态接口 / 三槽native预检已验证"]
    PageBreak["IN PROGRESS: 普通分页API/UI与CTest通过 / HIGH SaveAs DPR1/2 gate PARKED"]
    Find["DONE: literal Find + current-match Replace + Replace All bounded machine v1 / Advanced Search DEFERRED"]
    TableManagement["IN PROGRESS: Cell-Row-Column-Table单层选择v1已验证 / Merge历史负例PARKED"]
    TableFormatting["IN PROGRESS: Split Cells + Borders + Background + Vertical Alignment bounded v1 DONE / Table sizing PARKED / Number Format preflight READY"]
    Notes["DONE: Notes/Bookmark/Hyperlink/页码Reference普通v1机器闭环"]
    Review["IN PROGRESS: Comments基础管理 + Track Changes决定/移至下一条/显示切换v1 DONE / edit-reply-resolve-record PARKED"]
    PageStructure["IN PROGRESS: 三字段v1 DONE / Header-Footer、Navigator、Page orientation PARKED"]
    Advanced["PLANNED: Advanced Formatting / 复杂上下文与管理"]
    Interaction["IN PROGRESS: IME / selection / focus / 响应式质量"]
    A11y["IN PROGRESS: focused paragraph 无障碍子集"]
    FullA11y["BLOCKED: 全文 API 与真实读屏验收"]
    Platforms["PLANNED: Windows / macOS / 移动与实机验收"]
    Runtime["BLOCKED: clean Core CI / 依赖 / 来源与法律闭合"]
    Governance["DONE: 导航 / 治理方案 / 恢复审计工具"]
    FlutterArchive["DONE: 旧 Flutter 十文件恢复核验与独立远端归档"]
    Reviewer["IN PROGRESS: 有限文字/图片已验证 / 长期机制 PARTIAL"]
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
    Lok --> Commands
    Commands --> FontSlice
    Commands --> Lifecycle
    Commands --> ContentInsertion
    Commands --> Language
    FontSlice --> Formatting
    Formatting --> Baseline
    Formatting -. next product focus .-> SaveAs
    Safe --> SaveAs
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
    Notes --> Baseline
    Language --> Baseline
    TableFormatting --> Baseline
    Review --> Baseline
    PageStructure --> Baseline
    Table -. next product focus .-> ImageWrap
    Image --> ImageWrap
    ImageWrap -. followup .-> ImageAnchor
    ImageWrap -. next product focus .-> PageBreak
    Safe --> PageBreak
    PageBreak -. independent next work .-> Find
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
    Lifecycle --> Baseline
    Interaction --> Baseline
    Human --> Baseline
    Baseline --> Release
    FullA11y --> Release
    Runtime --> Release
    Platforms --> Release
    Governance -.-> Reviewer
    Reviewer -. batch / triggered review .-> Human
    classDef done fill:#e5f4e8,stroke:#246338,color:#122b19;
    classDef active fill:#e5efff,stroke:#24579c,color:#132c50;
    classDef blocked fill:#fff0df,stroke:#915211,color:#412608;
    classDef planned fill:#f2f2f2,stroke:#606060,color:#202020;
    class Qt,Lok,Safe,Structure,Evidence,Governance,FlutterArchive,Main,FontSlice,SaveAs,Pdf,Image,Table,ImageWrap,Notes,Find,Language done;
    class Ui,Commands,Formatting,Lifecycle,PageBreak,TableManagement,TableFormatting,Review,PageStructure,Interaction,A11y,Reviewer,Dev,Daily active;
    class FullA11y,Runtime,Human,ImageAnchor blocked;
    class Platforms,Baseline,Release,Advanced planned;
```

| 节点 | 依据与范围 |
| --- | --- |
| Qt / LOK / Safe | [v2 集成](../integration-review-v2.md)：13 CTest、真实文档与编辑/渲染保护；不代表无限视口或完整 office engine |
| Structure / Ui | [官方参考](../ui/classic-reference.md)、[parity](../ui/classic-parity.md)：原始资源和 10/11 分隔符边界保留；本批次 Formatting 25 图标、实际键盘/checked 语义与全回归 VERIFIED；v3 鼠标点击后正文打字缺陷已修复。同机 25.8.3.2 normal-state preflight 已量出 Modern 页面顶边 `+140/+88/-204` logical-px 差距；官方 UITest 顶层窗口不可得，菜单/六状态新采集 NOT RUN，视觉/行为仍未全面对齐 |
| Evidence | [发布工具](../ui/evidence-publishing.md)：v2 远端 baseline 可读取；same-machine Classic qualification 以 owned X11 client、isolated profile、受控 ODT 与 exact 1280×800 client capture 形成可重复 reference/current/overlay/diff ignored bundle，并明确 pixel diff 只作诊断。Show Track Changes source 686e163 的完整 CTest18/18、DPR1/2新增场景各3/3及真实tile/readonly/helper证据见 STATE；此前失败后修正证据继续由 STATE/Git/ignored bundles 保留，不无差别提交全部截图；本次未发布远端图片 |
| Commands | [唯一覆盖表](../ui/command-coverage.csv)：source `7ae835e` 的 bounded Special Character、source `dfb2b70` 的 default protected Table of Contents 与 source `01ec7e1` 的 Formula Object 已闭合真实 selection/context、Undo/Redo、dirty、save/reopen、readonly、restart 与 DPR1/2；Formula 还闭合 active native editor 的 Close/shutdown 生命周期。source `c6bd896` 进一步闭合原生 LanguageStatus、三种 common language 与 Current/Paragraph/Default scope。source `87756ba` 闭合 Split Cells 三种普通拆分；source `0e8b81a` 闭合当前普通 cell 的八种官方 Borders 预设；source `8350f1e` 闭合官方 palette/No Fill；source `98c9ad6` 闭合 Top/Center/Bottom 垂直对齐的 typed/history/save/readonly/helper 与原 Classic Table Properties 入口。完整 Character Map/locale catalogue、高级 index/OLE/Math、Formatting/Sidebar/输出与复杂功能未完成；Navigator、Page orientation 与 Optimal/Minimal table sizing 因 public LOK blocker PARKED。下一产品 READY 为 Table Number Format typed contract preflight |
| FontSlice / Formatting | [STATE](STATE.md)：历史字体/字号、样式、常用字符/段落格式工作流保持有界机器 VERIFIED。Font Color v1 使用官方 `.uno:Color` + 120 色 `standard.soc`；UPPERCASE/lowercase source `13c6b28` 使用两条无参数官方命令，闭合 selected/current-word、Undo/Redo、dirty、save/reopen、readonly、helper restart 与原 Classic 入口。source `2e3babb` 进一步闭合原 Format > Lists 的 No List、Restart Numbering、Add to List typed workflow，Formatting 94/94、Core Smoke 11/11、exact QML 5/5；full registered CTest 17/18 唯一为已 PARKED Save As picker。精确 previous-list availability 为 DEFERRED P2。Automatic/custom color 仍 PARTIAL；Character Highlighting mutation PARKED；其它 case 与 glyph fallback/RTL/保护、StyleUpdate/custom spacing/高级列表/table-cell 继续 Advanced/PARKED；完整 Formatting/Writer/Classic 仍 PARTIAL |
| Lifecycle | [STATE](STATE.md)：source `649482f` 的真实空白 Writer 与 source `5f7d1e6` 的原 Classic File > Close 已组成 bounded machine v1；dirty Save/Discard/Cancel、保存重开、readonly、epoch/helper close、mouse/keyboard/Accessible 均验证。Close exact HIGH gate CTest 18/18、DPR2 3/3 且零 QML warning。固定 Reviewer 有界文字复核 PASS、未发现 P0/P1，视觉 NOT RUN。Print 两次受控调用均 90 秒 stall 且无输出/队列任务，保持 PARKED；完整 lifecycle/Writer 仍 PARTIAL |
| SaveAs / Pdf / Image / Table | [STATE](STATE.md) / [runtime](../runtime-contract.md)：source8d 完整 CTest14/14、Foundation15、两 DPR688 PNG，PNG双层context/epoch/预算、官方入口/picker/焦点/中文继续输入、Undo/Redo/保存/移走原PNG后ODT重开及独立像素/原文检查通过。高级图片管理/保护/物理设备/Human未验收，PNG普通v1有界机器closure candidate。Table真实typed API/Classic UI/no-blur尺寸/IME cells/Undo/保存重开与32文件oracle已验证；Void false不等于未修改。context自动恢复/Tab dirty未知PARKED；四个行列前后操作及B2/多段严格ODF已验证；三删除槽与last-row/column/readonly/history/ODF通过；source dd815c3 新CTest16/16、删除后无refocus真Fcitx及十ODT通过；DPR1新执行renderer a4，DPR2旧a4基线，本次NOT RUN；native跨操作history另十ODT通过。basic v1有界机器出口，完整Table仍PARTIAL；source648290a环绕 HIGH CTest17/17、ImageWrap10、两DPR55/408PNG零warning，guard/readonly/history/立即保存/原UI已闭合普通v1；完整Image仍PARTIAL。三种普通anchor15ODT与六null查询已验证，当前state接口PARKED；ToPage/ToFrame由LOK禁用。source7daaf16分页API/UI与HIGH CTest17/17、Writer14、Formatting30、DPR1 58/426通过；两完整DPR2均57/58，旧Save As预选失败保留，HIGH checkpoint/push PARKED。literal Find native九case/五ODT/selection/readonly/history及eb8307e API、45a48a2实际UI有界Task已验证；605ac5a跨页/窄屏Tab/CtrlF/实际tile收敛后正文已验证；完整HIGH Gate PARTIAL / shared SaveAs gate PARKED，不把专项算Feature |
| PageBreak / Find / TableManagement / Notes / Review / PageStructure | [STATE](STATE.md)：普通body分页、物理页typed API/原GoToPage及forward/backward单段选区均已实际验证。Literal Find、current-match Replace 与 Replace All bounded machine v1 已闭合；Command=3 以 native readonly/history/context 双层防线、单一 Undo、保存重开和原 Classic 入口验证，不虚构 LOK 未提供的替换计数；regex/diacritics/复杂选区继续 Advanced / DEFERRED。单层Select Table/Cell/Row/Column 的 native context、stale/late/helper/readonly/dirty/history/exact ODF及原Classic UI均通过；Split Cells 普通三模式、当前 cell 八种 Borders 预设、官方 palette/No Fill Cell Background 与 Top/Center/Bottom Vertical Alignment 的 typed/history/save/readonly/helper 及原 Classic UI v1 已闭合。nested/protected/merged/multi-cell context 留 DEFERRED，Merge Undo 格式负例 PARKED；Optimal/Minimal row/column sizing 的固定源码契约已确认，但 pinned public LOK 在所有受控 native selection 下都无 state/mutation，故 PARKED。下一产品 READY 为 Table Number Format contract preflight。Automatic notes、bookmark、web hyperlink、bookmark reference 与三个 page fields v1 已闭合。Comments基础管理与 Track Changes catalogue/navigation/decision/visibility v1 已闭合，edit/reply/resolve/recording blockers 保留。Classic statusbar 的 page/word 与 LanguageStatus、三种 common language/三 scope 已闭合 bounded v1；完整 locale catalogue、词典/拼写/断词仍 PARTIAL/PARKED。Page Structure 高级 blocker 保留，完整 Classic/Writer 继续 PARTIAL |
| Interaction / A11y | [IME](../input-method-integration.md)、[无障碍](../accessibility-status.md)：本批次 native checked / Return / Accessible press / readonly 回归；共享桌面失焦与候选“时节”失败保留，实际 Fcitx 候选身份/输入/保存同步在隔离 KWin virtual Wayland 完整回归通过，物理桌面长期稳定性 PARTIAL。当前段落/受限 replacement，不能推定全文读屏/实机 |
| Platforms / Runtime | [平台](../platform-compatibility.md)、[runtime](../runtime-contract.md)、[ADR](../decisions/ADR-001-ui-framework.md)：Linux 有证据，其他平台与发行闭合缺失 |
| Governance / Main / Daily | [收敛记录](git-governance.md#当前主线收敛--2026-10-11)：Qt 已正式进入 main，PR #1 已 MERGED，图片审查与三笔最终治理已收拢，退休分支清理完成。Daily 默认 main；STATE 当前启用持久 AUTONOMOUS_DEVELOPMENT，bounded maintenance 完成后恢复 Active Milestone。Human 视觉验收仅约束完整 Classic 基线；固定外部 ChatGPT Reviewer 在每个有意义的 Product Batch 结束或约 3–5 个 substantial Features 后独立复核，并在主观 Classic、完成度争议、架构边界或连续不收敛修复时触发；它不是逐 Task 同步审批器，暂不可用只记录 REVIEW_PENDING/PARKED 且不阻塞无关 READY |
| FlutterArchive | [STATE](STATE.md)：56e05c2 本地分支完整 blobs 与十文件恢复匹配，旧 checkout 不变；独立远端归档已验证，归档不合入 Qt |
| Governance | 此前 27 项恢复测试保留原 19 项，本次 28 项另证明覆盖 CSV 只是文档、QML 与未知 CSV 仍阻塞旧应用 identity；原有测试并覆盖三分支/main 正常 FF、竞争/回退/缺引用/重复与未知活动引用；4 项图标提取及真实 Mermaid 解析通过。[静态 CI](../../.github/workflows/static-quality.yml) 的历史 push/PR 已实际通过，当前 HEAD 运行另核对；Node 24 Actions 固定 SHA，hosted 不替代 Core/GUI |
| Reviewer | [Chrome 实验](chrome-review.md)：有限文字闭环和 2026-10-11 PNG/JSON、四图对照及完整回复读取 VERIFIED；固定长期 Reviewer 的增益/稳定性仍 PARTIAL。2026-10-12 固定 Reviewer 实际四图和一次澄清已完成，新增组合清除格式测试意见与 native no-op 修订；新清除实现二审 NOT RUN，不表示后台运行 |
| Baseline / Release | 是未来验收目标；Classic 基线不等于全部 Writer 功能，发行依赖与全文/平台条件继续独立保留 |

图使用 [Mermaid 官方 flowchart 语法](https://mermaid.js.org/syntax/flowchart.html)。
只维护这张依赖索引与现有领域文档，不建立第二份功能 Registry 或历史日志。

Formatting v1 出口与高级延期项见 STATE；当前 candidate 为有界机器验证，完整阶段 PARTIAL，不能把 FontSlice DONE
当作 Milestone DONE。Validation budget 已分 Task / Feature / Product Batch / High Risk 四级，Task 与普通 Feature
不默认支付完整矩阵与逐提交 push/CI；
高风险/Milestone 保留强验证。v1 后重新比较 Save As/PDF/Image/Table，不把高级格式无限串为
普通文本出口依赖。
