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
| origin/main | `bd44acaf77f8abfd17e09830958abf601291e73c` |
| origin/archive/flutter-prototype | `56e05c2398e96569ac41e5e29dd7725253abb5cf` |
| origin/ui-previews | `516f245e99dee107fbb0ea828658020de1ce5980` |

这里的 main SHA 是最近应用源码 checkpoint。后续仅文档/恢复工具提交可使活动引用正常 FF；
恢复脚本会核对该 checkpoint 已被 actual main 和当前 checkout 包含。未知竞争或回退仍失败。

## 当前身份与仓库健康

最新验证应用 source：`bd44acaf77f8abfd17e09830958abf601291e73c`。
最新验证记录：`.local/hyperlink-feature-2026-10-14/verification.json`（SHA256
`d3d8730d4665fe5833741290462371cf0836b0dba238f73ab50312ccd9d5d929`）。

- exact source hosted Static quality：**SUCCESS**，run `38507047239`。
- 最新完整共享全绿 source：`bd44acaf77f8abfd17e09830958abf601291e73c`（Hyperlink checkpoint）。
- 当前 Hyperlink high-risk gate：**FEATURE GATE PASS**。
- 当前精确源码 Gate：**HEALTHY 18/18**。Qt Quick Save As picker
  `classicSaveAsPickerWorkflow` 的 selectedFile 生命周期负例在同一 batch 早期运行与历史 source
  都曾复现，但最终精确运行通过；该间歇性风险继续 **PARKED / HUMAN**，失败摘要与 fingerprint
  由最新 verification index 固定。后来的 PASS 没有删除负例，也不表示 picker contract 已修复。

## Active Milestone 与 Product Batch

**Active Milestone：Footnotes and document references become genuinely usable。**

**Current Product Batch：automatic notes and named document references。**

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

**Current Feature：Hyperlink v1 DONE；进入 Reference Field native contract preflight。**

**Highest READY：Reference Field native contract preflight。** 固定 Writer 25.8.3.2 源码与真实 runtime
核对 `.uno:InsertReferenceField` 的 dialog/state、可安全自动化的 target/type/format 参数、bookmark 依赖、
Undo/Redo、dirty、save/reopen、readonly 与 ODF 表达。若只能依赖完整官方 dialog 或契约不足，则将该
slice PARKED，并重新比较 hyperlink edit/remove 或其他当前 Milestone 的 0→70 能力；不得猜字段参数。

## 最新 Feature 验证摘要

Hyperlink product commit `bd44aca`：

- typed/native targeted 6/6；完整 writer-formatting PASS（330.74s）；Shared Core Smoke PASS（27.42s）。
- Hyperlink 真实 QML toolbar/menu/Ctrl+K 专项在软件 DPR1 / DPR2 各 5/5、各 10 PNG；完整矩阵
  排除 PARKED picker 后各 91/91、502 图，总计 1004 张。manifest 实际 DPR 分别为 1/2 且 QML
  warnings 为空，已实际查看 dialog、applied link 和 readonly 状态。
- 完整注册 CTest 首轮 16/18：除上述 Save As 外，新增 Ctrl+K 后旧 scale test 的快捷键总数陈旧；
  测试改为同时验证 22 个 baseline、Ctrl+K 身份与一次 typed request，专项 3/3 与完整
  architecture-runtime 14/14 重跑通过。最终 exact-source 完整 CTest 18/18（1043.19s）；
  Save As 的先前失败仍作为间歇性 PARKED 风险保留。
- protocol 最后消息和首个越界消息 4/4，`ProtocolMessageCount` 防止新增消息再次遗漏 decoder 上界；
  baseline/applied/Undo/Redo/reopen 共十份 ODF 由独立 oracle 核对。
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
| DEFERRED | Bookmark management/protection/cross-reference 与 note 手动 anchor/font | 超出当前有界 v1；对应用户能力成为 READY 时重新预检 |
| DEFERRED | Hyperlink edit/remove、非 http(s)、文档内 target、跨段/保护/复杂选区 | bounded web-link v1 已闭合；对应用户能力重新进入调度时预检 |
| DEFERRED | Nested/protected/complex table selection | 单层普通路径 v1 已闭合；出现 P1 用户证据时提升 |

## 验证预算与吞吐观察

普通 Task 使用 targeted；普通 Feature 使用完整相关 suite + Shared Core Smoke；约 2–4 个相关能力构成
Product Batch 后统一做相关强门禁；保存/identity/lifecycle/helper/IPC/shared input/state/render/QML、安全、
crash/hang 仍立即升级 HIGH-RISK。P2/P3 默认 DEFERRED，不因此重复完整矩阵。

本 batch 已新增 Footnote、Endnote、Bookmark、Hyperlink 四项用户能力。Bookmark/Hyperlink 因共享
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

战略复盘：最近四项均增加真实引用能力而非视觉/治理小修，没有 easy-task bias。当前三大瓶颈是
reference-field 参数/目标契约、bookmark/hyperlink 管理能力和完整 Classic Human 视觉验收；第三项
不阻塞前两项。当前 Milestone 未完成，仍有独立 machine-actionable READY：Reference Field 原生
契约预检。Reviewer、Human
视觉、Save As 和 Merge 的 PARKED 边界均不阻塞该工作。完成维护 checkpoint 后必须返回该 READY，
不能把流程优化、文档提交、push 或 CI SUCCESS 解释为自治完成。
