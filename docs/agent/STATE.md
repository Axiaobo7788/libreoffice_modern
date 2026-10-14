# 当前产品仪表盘

`AUTONOMOUS_DEVELOPMENT: ENABLED`。本文件只保存当前恢复所需的事实和指针；历史法证材料位于
Git 历史、领域文档和 ignored `.local/`，不在这里重复展开。状态日期：**2026-10-14**。

## 仓库与架构

`main` 是 Qt 6 / Qt Quick / C++ / LibreOfficeKit Writer 正式开发主线；
`archive/flutter-prototype` 是 Flutter 最终归档；`ui-previews` 是独立视觉证据分支。
架构状态 **ACCEPT WITH CONDITIONS**，Classic / Writer 整体仍为 **PARTIAL**。
活动开发引用：`origin/main`

| 审计引用 | HEAD |
| --- | --- |
| origin/main | `b467eeba846636a925ad7a18f034bc0e96dc7570` |
| origin/archive/flutter-prototype | `56e05c2398e96569ac41e5e29dd7725253abb5cf` |
| origin/ui-previews | `516f245e99dee107fbb0ea828658020de1ce5980` |

这里的 main SHA 是最近应用源码 checkpoint。后续仅文档/恢复工具提交可使活动引用正常 FF；
恢复脚本会核对该 checkpoint 已被 actual main 和当前 checkout 包含。未知竞争或回退仍失败。

## 当前身份与仓库健康

最新验证应用 source：`b467eeba846636a925ad7a18f034bc0e96dc7570`。
最新验证记录：`.local/reference-field-feature-2026-10-14/verification.json`（SHA256
`aa9a04929fe7869d333251acb11571378b8f9cd9f23c2bcd3faf7ce1fceacf1b`）。

- exact source hosted Static quality：**SUCCESS**，run `38514695998`。
- 最新完整共享全绿 source：`bd44acaf77f8abfd17e09830958abf601291e73c`（Hyperlink checkpoint）。
- 当前 Reference Field high-risk gate：**FEATURE GATE PASS**。
- 当前精确源码 Repository Health：**DEGRADED / KNOWN UNRELATED FAILURE，17/18**。唯一失败是未改动且
  已 **PARKED / HUMAN** 的 Qt Quick Save As picker `classicSaveAsPickerWorkflow`；Reference 的真实
  toolbar/menu 路径、writer-formatting 和其余 17 个注册目标通过。该失败不归因于 Reference，后续
  局部 PASS 也不能把它改写为已修复。

## Active Milestone 与 Product Batch

**最近完成的 Milestone：Footnotes and document references become genuinely usable（bounded machine v1）。**

**已完成 Product Batch：automatic notes and named document references。**

已增加的真实能力：

- Automatic Footnote v1：真实 typed command、正文、Undo/Redo、dirty、save/reopen、readonly、restart、
  Classic 原入口已验证。
- Automatic Endnote v1：同一官方 handler 契约下的尾注流程和 ODF note class 已验证。
- Bookmark v1：原 Standard / Insert 入口连接受控 dialog；Unicode 名称、重复/非法名、Undo/Redo、
  dirty、save/reopen、readonly、stale/helper failure 与实际 ODF 已验证。Core 返回假阴性时以 catalogue
  identity 确认，不用 UI 或 receipt 猜成功。
- Hyperlink v1：原 Standard / Insert / Ctrl+K 入口连接受控 web-link dialog；折叠光标与同段选中文字、
  stale generation、raw UNO 拒绝、Undo/Redo、dirty、save/reopen、readonly、helper restart 与实际 ODF
  已验证。Core 对有效 SetHyperlink 返回假阴性时只以新增 Undo 历史确认该有界 mutation。
- Cross-reference v1：原 Standard / Insert 入口连接受控 typed dialog；只向现有 bookmark 插入页码引用，
  精确参数、target identity、epoch/context、stale/late、Undo/Redo、dirty、save/reopen、readonly、helper
  restart 与 ODF field identity 已验证。其它引用格式与 target browser 保持延期。

**刚完成 Feature：Bookmark page-number cross-reference v1 DONE。**

当前 Milestone 的 automatic notes、named bookmark、web hyperlink 与 bookmark page-number reference 已有
普通 v1 闭环；高级管理/保护/其它引用格式作为独立 Advanced 延期，不继续用 90→95 阻塞新能力。

**Active Milestone：Comments and revision become genuinely usable。**

**Current Product Batch：bounded comment insertion。**

**Highest READY：Comment insertion native contract preflight。** 先用固定 Writer 25.8.3.2 源码、原
Standard/Insert 的 `.uno:InsertAnnotation` 身份和真实 runtime 确定 mutation/state、selection、author/text、
Undo/Redo、dirty、save/reopen、readonly 与 ODF 表达；契约不足则 PARKED，不猜参数，并重新比较 Page
Number/Header-Footer 等 0→70 能力。Track Changes 不与 comment v1 混成一个大实现。

## 最新 Feature 验证摘要

Reference Field product commit `b467eeb`：

- 固定源码与 runtime 证明 `.uno:InsertReferenceField` 只是 dialog/state 身份；实际 mutation 是
  `.uno:InsertField`，参数为 `Type:unsigned short=13`、`SubType:unsigned short=2`、`Name:string`、
  `Content:string`、`Format:uint32=0`。`unsigned long` 在该 Core 会被静默忽略，应用不使用猜测类型。
- Reference targeted 5/5、protocol boundary 4/4、完整 writer-formatting PASS（342.13s）；真实 bookmark
  target、missing/stale/raw rejection、dirty/history、五阶段 ODF、readonly bytes 和 helper restart 通过。
- exact-source 软件 DPR1 / DPR2 排除 PARKED picker 后各 93/93、各 509 captures，report identity 均为
  `b467eeb` 且 QML warnings 为空；Reference toolbar mouse、Insert menu Return、readonly 及两档共十四张
  受控截图通过，并已实际查看 dialog 与插入后的页码 `1`。两次错误配置运行作为 negative evidence
  保留，没有计入 PASS。
- exact-source 完整 CTest 17/18（1061.93s）；writer-formatting 及另 16 个目标通过。DesignLab 93/94，
  唯一失败是上述 PARKED Save As picker；Reference 两条 UI 路径均通过。
- runtime 为受 manifest 约束的 LibreOffice 25.8.3.2，revision
  `f48bd21f0489d28f4f451a509acef89aa58e9c24`。

这次 high-risk 强门禁是共享 protocol/session/helper 改动所需，不是普通 Feature 的新默认。

## 严重度、阻塞与延期

**P0/P1：无已知未闭合项。**

| 状态 | 项目 | 原因 / Resume when |
| --- | --- | --- |
| PARKED / HUMAN | Qt Quick Save As picker post-Ready 预选失效 | public Qt Quick contract 下无法可靠校正；Human 授权生产 Widgets/QApplication adapter 或 Qt 提供受支持 contract 时恢复 |
| PARKED | Table Merge Undo 丢失合并前格式 | native Core 行为负例，当前 batch 无安全局部补偿；上游契约或独立高价值修复窗口出现时恢复 |
| PARKED | Image anchor state | runtime command-values 没有可用状态契约；获得可靠 native state contract 时恢复 |
| DEFERRED P3 | Bookmark duplicate error 同时出现在 dialog 与全局 banner | 不影响操作和数据；相关 dialog UX batch 再处理 |
| DEFERRED | Bookmark management/protection、Reference target browser/其它格式与 note 手动 anchor/font | 普通 page-number v1 已闭合；对应能力收益超过新 0→70 工作时重新预检 |
| DEFERRED | Hyperlink edit/remove、非 http(s)、文档内 target、跨段/保护/复杂选区 | bounded web-link v1 已闭合；对应用户能力重新进入调度时预检 |
| DEFERRED | Nested/protected/complex table selection | 单层普通路径 v1 已闭合；出现 P1 用户证据时提升 |

## 验证预算与吞吐观察

普通 Task 使用 targeted；普通 Feature 使用完整相关 suite + Shared Core Smoke；约 2–4 个相关能力构成
Product Batch 后统一做相关强门禁；保存/identity/lifecycle/helper/IPC/shared input/state/render/QML、安全、
crash/hang 仍立即升级 HIGH-RISK。P2/P3 默认 DEFERRED，不因此重复完整矩阵。

本 batch 已新增 Footnote、Endnote、Bookmark、Hyperlink、bookmark page-number Reference 五项用户能力。Bookmark/Hyperlink/Reference 因共享
IPC/session/helper 改动支付
一次强门禁：实现/调试为主要产品工作；targeted + related suite + smoke 约 6 分钟，完整 CTest 与双 DPR
约 26 分钟。回放 Strikeout + Superscript/Subscript 的普通 formatting batch 表明新策略保留相关 suite、
smoke 和相关 DPR2，同时可避免每个相邻 Feature 重复 full CTest/全矩阵，预期每少一次重复强门禁节省
十几至数十分钟。没有把 HIGH-RISK Bookmark 降级。

## 恢复与事实来源

恢复顺序：`AGENTS.md` → 实际 Git/工作树/worktree/fetch → 本文件 →
[ROADMAP](ROADMAP.md) → [AUTONOMY](AUTONOMY.md) → `python3 scripts/agent/check-handoff.py`。
功能事实以 [runtime contract](../runtime-contract.md)、[Classic parity](../ui/classic-parity.md) 和
[command coverage](../ui/command-coverage.csv) 为准。完整法证 evidence 不提交 Git；缺失时必须降级，
不能用本文件摘要补成 PASS。

## Remainder Audit

战略复盘：最近五项均增加真实引用能力而非视觉/治理小修；Reference 把已有 Bookmark 变成可保存重开的
页码引用。继续增加 target browser 或更多格式属于 90→95，收益低于 Comment 从 0→70。当前三个产品
瓶颈是 comments/revision 完全缺失、page/header/footer 文档结构入口缺失和完整 Classic Human 视觉验收；
第三项不阻塞前两项。当前仍有独立 machine-actionable READY：Comment insertion native contract preflight。
Reviewer、Human 视觉、Save As 和 Merge 的 PARKED 边界均不阻塞该工作。push 或 CI SUCCESS 不是自治完成。
