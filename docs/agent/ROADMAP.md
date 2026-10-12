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
    Evidence["DONE: 可重复截图工具与 v2 基线发布"]
    Ui["IN PROGRESS: Classic 视觉与交互完整复刻"]
    Commands["IN PROGRESS: 真实 Writer 命令覆盖"]
    FontSlice["DONE: 字体/字号有界文本工作流与保存/只读边界"]
    Formatting["IN PROGRESS: 初始状态缺口 / 样式管理 / 段落 / 列表"]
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
    FontSlice --> Formatting
    Formatting --> Baseline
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
    Interaction --> Baseline
    Human --> Baseline
    Baseline --> Release
    FullA11y --> Release
    Runtime --> Release
    Platforms --> Release
    Governance -.-> Reviewer
    Reviewer -. optional advice .-> Human
    classDef done fill:#e5f4e8,stroke:#246338,color:#122b19;
    classDef active fill:#e5efff,stroke:#24579c,color:#132c50;
    classDef blocked fill:#fff0df,stroke:#915211,color:#412608;
    classDef planned fill:#f2f2f2,stroke:#606060,color:#202020;
    class Qt,Lok,Safe,Structure,Evidence,Governance,FlutterArchive,Main,FontSlice done;
    class Ui,Commands,Formatting,Interaction,A11y,Reviewer,Dev,Daily active;
    class FullA11y,Runtime,Human blocked;
    class Platforms,Baseline,Release planned;
```

| 节点 | 依据与范围 |
| --- | --- |
| Qt / LOK / Safe | [v2 集成](../integration-review-v2.md)：13 CTest、真实文档与编辑/渲染保护；不代表无限视口或完整 office engine |
| Structure / Ui | [官方参考](../ui/classic-reference.md)、[parity](../ui/classic-parity.md)：原始资源和 10/11 分隔符边界保留；本批次 Formatting 25 图标、实际键盘/checked 语义与全回归 VERIFIED；v3 鼠标点击后正文打字缺陷已修复；六状态新采集未完成，已调查官方 UITest 替代控制路径，视觉/行为仍未全面对齐 |
| Evidence | [发布工具](../ui/evidence-publishing.md)：v2 远端 baseline 可读取；最新 source3e62679 两 DPR 共 626 PNG 在本地；字体/样式/列表/行距/段落间距/列表层级/对齐/清除格式/删除线与本次上标下标的少量受控图已精选发布，完整矩阵不进 Git。最新五图 manifest 见 STATE；本次调用既有 publisher prepare，完整 CLI dry-run NOT RUN；v2 的 462 PNG / 16 精选 dry-run 是历史证据 |
| Commands | [唯一覆盖表](../ui/command-coverage.csv)：已有有界映射，Formatting/Sidebar/输出与复杂功能未完成 |
| FontSlice / Formatting | 2026-10-12 [STATE](STATE.md) source3e62679 的 native/QML 字体、原生目录、现有段落样式、默认列表、1/1.5/2 行距、段落间距增减、列表层级 1–10、普通 LTR 对齐、清除直接格式、删除线与上标/下标切片通过；完整 CTest 14/14，formatting 22 passed，两 DPR 626 PNG。字体中英混排的原生 typed/state/保存预检已取得证据，仍待持久回归与实际 UI；继承样式初始 font state PARKED。样式更新新增 Undo/Redo 保存定义证据，availability/state/reopen 仍 PARKED；名称本地化、普通段落缩进、表格/保护/RTL、1.15/任意段落间距/高级列表和复杂脚本仍未闭合。DONE 只指有界文本切片，不是整个 Font Feature 或 Milestone 完成 |
| Interaction / A11y | [IME](../input-method-integration.md)、[无障碍](../accessibility-status.md)：本批次 native checked / Return / Accessible press / readonly 回归；共享桌面失焦与候选“时节”失败保留，实际 Fcitx 候选身份/输入/保存同步在隔离 KWin virtual Wayland 完整回归通过，物理桌面长期稳定性 PARTIAL。当前段落/受限 replacement，不能推定全文读屏/实机 |
| Platforms / Runtime | [平台](../platform-compatibility.md)、[runtime](../runtime-contract.md)、[ADR](../decisions/ADR-001-ui-framework.md)：Linux 有证据，其他平台与发行闭合缺失 |
| Governance / Main / Daily | [收敛记录](git-governance.md#当前主线收敛--2026-10-11)：Qt 已正式进入 main，PR #1 已 MERGED，图片审查与三笔最终治理已收拢，退休分支清理完成。Daily 默认 main；STATE 当前启用持久 AUTONOMOUS_DEVELOPMENT，bounded maintenance 完成后恢复 Active Milestone。Human 视觉验收仅约束完整 Classic 基线；外部 ChatGPT 是按需 Reviewer，不构成所有任务的强制依赖 |
| FlutterArchive | [STATE](STATE.md)：56e05c2 本地分支完整 blobs 与十文件恢复匹配，旧 checkout 不变；独立远端归档已验证，归档不合入 Qt |
| Governance | 本轮 27 项恢复测试保留原 19 项并覆盖三分支/main 正常 FF、竞争/回退/缺引用/重复与未知活动引用；4 项图标提取及真实 Mermaid 解析通过。[静态 CI](../../.github/workflows/static-quality.yml) 的历史 push/PR 已实际通过，当前 HEAD 运行另核对；Node 24 Actions 固定 SHA，hosted 不替代 Core/GUI |
| Reviewer | [Chrome 实验](chrome-review.md)：有限文字闭环和 2026-10-11 PNG/JSON、四图对照及完整回复读取 VERIFIED；固定长期 Reviewer 的增益/稳定性仍 PARTIAL。2026-10-12 固定 Reviewer 实际四图和一次澄清已完成，新增组合清除格式测试意见与 native no-op 修订；新清除实现二审 NOT RUN，不表示后台运行 |
| Baseline / Release | 是未来验收目标；Classic 基线不等于全部 Writer 功能，发行依赖与全文/平台条件继续独立保留 |

图使用 [Mermaid 官方 flowchart 语法](https://mermaid.js.org/syntax/flowchart.html)。
只维护这张依赖索引与现有领域文档，不建立第二份功能 Registry 或历史日志。
