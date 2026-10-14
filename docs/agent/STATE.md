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
| origin/main | `ba16bfa4be34b66fc498fcb7b72adfd960aa5a35` |
| origin/archive/flutter-prototype | `56e05c2398e96569ac41e5e29dd7725253abb5cf` |
| origin/ui-previews | `516f245e99dee107fbb0ea828658020de1ce5980` |

这里的 main SHA 是最近应用源码 checkpoint。后续仅文档/恢复工具提交可使活动引用正常 FF；
恢复脚本会核对该 checkpoint 已被 actual main 和当前 checkout 包含。未知竞争或回退仍失败。

## 当前身份与仓库健康

最新验证应用 source：`3d897e9221e0121290ffb55699ac1896a086a984`。
最新验证记录：`.local/comment-feature-2026-10-14/verification.json`（SHA256
`03e3f96aaf1e0ae4bba8a357827c0db4940d16314dc983e89bf40264ae4213b9`）。

- Comment checkpoint hosted Static quality：**SUCCESS**，exact HEAD `ba16bfa4`，run `38535793116`。
- 最新精确应用 source 完整注册 CTest：**18/18**（1097.64s）；软件 DPR1 Design Lab **96/96**、527 captures；DPR2 完整运行 **95/96** 仅复现 PARKED Save As picker，
  排除该用例后 **95/95**、516 captures；两档均零 QML warning。首次错误替换 live Wayland runtime 目录导致九个 GUI
  binary 启动失败，修正调用后对应 10/10 通过；负例仍保留。
- 当前 Comment insertion v1：**FEATURE GATE PASS**。Qt Quick Save As picker 的历史
  **PARKED / HUMAN** 失败未被本功能修改，也未用本次 PASS 改写。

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

**Current Product Batch：comment visibility and management。**

**刚完成 Feature：bounded Comment insertion v1 DONE。** 原 Standard/Insert 入口、typed text/author、
折叠光标/同段选区、Undo/Redo、dirty、save/reopen、readonly、stale/late、helper restart、ODF identity、
mouse/keyboard/focus/Accessible 已闭合。该结论不代表注释气泡、列表、导航、编辑/删除或 Track Changes
已经完成。

**Highest READY：可见 Comment list / navigation native contract preflight。** 先复用已验证的
`LOK_CALLBACK_COMMENT` Add/Remove payload，核对打开含既有批注文档时的初始 catalogue、定位 identity、
显示/隐藏与选择行为，确定 Qt Classic 能否提供可信的可见批注列表和跳转；没有可靠初始枚举或定位
契约时 PARKED，不以文件名、当前 selection 或插入时临时缓存伪造。编辑/删除和 Track Changes 分开调度。

## 最新 Feature 验证摘要

Comment insertion product commit `a7db00d`，evidence-sync test commit `3d897e9`：

- 固定源码与 runtime 证明 `.uno:InsertAnnotation` 的有界参数为 `Text:string`、`Author:string`；该 Core
  即使真实插入也返回 `success=false`，实现只接受 matching `LOK_CALLBACK_COMMENT action=Add` 作为
  成功确认，不把假阴性规则推广到其它 UNO。
- collapsed / backward selected-text 两条真实流程覆盖 stale epoch/generation、raw dispatch rejection、
  Unicode/emoji、Undo/Redo、dirty、五阶段 ODF、readonly bytes 和 helper kill/restart；selected ODF 含
  唯一 `office:annotation-end`，collapsed 不含。
- targeted formatting **5/5**；exact-source QML comment toolbar mouse 与 Insert menu Return **4/4**，
  七张受控截图、焦点与 Accessible 通过。首次 applied 截图早于 tile 刷新，测试现等待新的 completed
  tile batch；重跑两条画布都显示正文。report identity 为 `3d897e9`（产品 source `a7db00d` + tile-settle test）。
- 精确 source 完整注册 CTest **18/18**（1097.64s）；软件 DPR1 Design Lab **96/96**、527 captures；DPR2 完整运行 **95/96** 仅复现 PARKED Save As picker，
  排除该用例后 **95/95**、516 captures；两档均零 QML warning。缺 runtime、literal `$PWD`、一次编译类型推导及
  错误 Wayland runtime 调用都作为 negative evidence 保留，不计入 PASS。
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
| DEFERRED | Comment profile author identity、气泡样式、编辑/删除/resolve/线程、跨段/保护/复杂选区 | bounded insertion v1 已闭合；先完成可见列表与定位契约，再按用户价值拆分管理能力 |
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

战略复盘：Comment insertion 已把 comments 从完全缺失推进到可保存、可撤销的真实 mutation，但当前
画布没有可见批注列表/气泡，用户无法可靠重访或管理已有批注，因此 Milestone 仍远未完成。当前三个
产品瓶颈是 comments 的可见性/管理、Track Changes 完全缺失、page/header/footer 文档结构入口缺失；
完整 Classic Human 视觉验收是独立门禁。当前仍有 machine-actionable READY：Comment catalogue 与
navigation contract preflight。Reviewer、Human 视觉、Save As 和 Merge 的 PARKED 边界均不阻塞该工作；
push 或 CI SUCCESS 不是自治完成。
