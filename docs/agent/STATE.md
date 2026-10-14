# 当前产品仪表盘

`AUTONOMOUS_DEVELOPMENT: ENABLED`。本文件只保存当前恢复所需的事实和指针；历史法证材料位于
Git 历史、领域文档和 ignored `.local/`，不在这里重复展开。状态日期：**2026-10-14**。

## 仓库与架构

`main` 是 Qt 6 / Qt Quick / C++ / LibreOfficeKit Writer 正式开发主线；
`archive/flutter-prototype` 是 Flutter 最终归档；`ui-previews` 是独立视觉证据分支。
架构状态 **ACCEPT WITH CONDITIONS**，Classic / Writer 整体仍为 **PARTIAL**。
活动开发引用：`origin/main`

| 长期独立引用 | 已验证 HEAD |
| --- | --- |
| origin/main | `15301cae5ad6bd4d7b6b37daa5c9f46d0532ce99` |
| origin/archive/flutter-prototype | `56e05c2398e96569ac41e5e29dd7725253abb5cf` |
| origin/ui-previews | `516f245e99dee107fbb0ea828658020de1ce5980` |

`origin/main` 是活动引用，恢复时必须 fetch 后读取，不能把本文件中的旧 SHA 当远端事实。
下面的应用 source 是验证 checkpoint；后续仅文档提交可以是其正常后代。未知竞争或回退仍失败。

## 当前身份与仓库健康

最新验证应用 source：`a4b2ea4b410e856c609852910a69eb97439fd6a0`（本 checkpoint 只改变
validation infrastructure / Agent contract，没有修改产品 QML/C++ 行为）。
最新验证记录：`.local/validation-performance-2026-10-14/exact-a4b2ea4/verification.json`（SHA256
`e55d9ac2a05bd6ff45b89e33b7a205a34a280ae9867f6deed8c9dfabe769e7fd`）。

- Comment catalogue/navigation checkpoint `15301cae` hosted Static quality：**SUCCESS**（run
  `38568331353`）。当前 validation maintenance 仍待 FF push 与 exact HEAD hosted CI。
- 当前 exact-source comment parser/workflow/crash **6/6**，Classic toolbar/sidebar mouse 与
  Insert menu Return 在软件 DPR1/DPR2 各 **4/4**、各 11 captures，report source 均为 `5febd923`，
  QML warnings 为零；Shared Core Smoke **4/4**（205.83s）。
- validation maintenance 保持 18 个 CTest、timeout、fixture、environment 与断言不变；私有 offscreen
  suites 并行，共享 Wayland/DBus/Fcitx 组以 `lm_wayland_session` + `PROCESSORS 4` 独占执行。正确的
  private DBus/KWin/Fcitx exact-source CTest **18/18**（778.93s），相对 1076.90s 基线降低 27.7%。
  首个跨组并发候选的 Fcitx/focus 失败和共享桌面焦点负例均保留，未重试成 PASS。
- exact-source 软件 DPR1 **96/96**、531 captures、零 unexpected warning；DPR2 排除同一 PARKED picker
  后 **95/95**、520 captures，但 `DelegateModel::cancel` warning 在并发与串行 fallback 都出现。
  因此完整 DPR1/2 并行 **PARKED**，强门禁仍按约 606.77s 串行预算。Save As 本次 CTest/DPR1 PASS
  不清除历史 flaky/PARKED 证据。
- 当前 Comment catalogue/navigation v1：**FEATURE GATE PASS**；Repository Health 为
  **DEGRADED / KNOWN QUALIFICATIONS**。没有把 Save As 或 DelegateModel 负例改写为 PASS。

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

**刚完成 Feature：bounded Comment catalogue/list/navigation v1 DONE。** 打开既有批注文档时从
`getPostIts` 获得有界原生 catalogue，COMMENT callback 后重取权威列表；Qt Classic Comments sidebar
显示 inert plain text、作者、日期与 resolved 标记。导航使用 epoch-local id、catalogue generation、ticket、
原生 comment geometry 和内部 mouse action，覆盖 stale/late、只读、helper disconnect/restart、dirty/history
不变以及 mouse/Space/focus/Accessible。该结论不代表气泡视觉、编辑/删除/reply/resolve 或 Track Changes
已经完成。

**Highest READY：Comment delete native contract preflight。** 先用固定 Writer 25.8.3.2 源码、真实
COMMENT Remove callback 与当前 catalogue identity 核实原命令、目标参数和成功证据；没有可靠 target
identity 或删除回执时 PARKED，不以当前 selection、列表行号或猜测的 UNO 参数删除。resolve/reply/edit
和 Track Changes 分开调度。

## 最新 Feature 验证摘要

Comment catalogue/navigation product commit `5febd92`：

- parser 对 `.uno:ViewAnnotations` / `getPostIts` 执行 4 MiB、4096 comments、字段与几何预算；任一坏条目
  原子拒绝整批。真实 HTML 经 `QTextDocumentFragment` 转成 inert plain text，不把批注正文当 QML rich text。
- document/session/helper 共用 epoch、catalogue generation、comment id 与 navigation ticket；worker 在跳转前
  重取 catalogue，使用第一 text range 或 anchor rect，导航后验证 Undo/Redo 数未变。late result、Undo/Redo
  期间早到 COMMENT callback 和 helper 断连均有显式收敛。
- targeted parser/workflow/crash **6/6**；完整 writer-formatting **57/57**；Shared Core Smoke **4/4**。
  软件 DPR1 完整 **96/96**、531 captures；DPR2 显式排除唯一 PARKED picker 后 **95/95**、520 captures；
  两档 report source 均为 `5febd923` 且零 QML warning。实际列表、mouse/Space、focus restore、Tooltip、
  Accessible.name 与 readonly 通过。
- exact-source 完整注册 CTest **17/18**，唯一 Save As 负例继续 PARKED；陈旧 Fcitx 断言修正后当前
  architecture-runtime PASS。原始失败、parser
  partial-output、真实 HTML parse、same-caret timeout、stale catalogue、瞬态 history 等负证据都保留在
  verification，不用后来 PASS 覆盖。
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
| PARKED / P3 | 完整 DPR1/2 并行 | 两次完整并发与一次串行 fallback 暴露间歇 `DelegateModel::cancel` warning；先定位该 warning 并取得可重复零 warning 证据再恢复，不阻塞串行强门禁或产品开发 |
| DEFERRED P3 | Bookmark duplicate error 同时出现在 dialog 与全局 banner | 不影响操作和数据；相关 dialog UX batch 再处理 |
| READY | Comment delete native contract | 固定源码、真实 Remove callback、target identity 和历史/保存边界可机器验证；不猜 UNO 参数 |
| DEFERRED | Comment profile author identity、气泡样式、编辑/resolve/reply/线程、跨段/保护/复杂选区 | catalogue/navigation v1 已闭合；按用户价值拆分后续管理能力 |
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
十几至数十分钟。没有把 HIGH-RISK Bookmark 降级。最新 strong gate 保持全部 18 项 CTest，并将
正确隔离环境的 wall-clock 从 1076.90s 降到 778.93s；DPR 并行候选因 warning 被 PARKED，最终
CTest + DPR 强验证从约 1682.90s 降到 1385.70s。覆盖未减少、断言未放宽、测试未 skip。

## 恢复与事实来源

恢复顺序：`AGENTS.md` → 实际 Git/工作树/worktree/fetch → 本文件 →
[ROADMAP](ROADMAP.md) → [AUTONOMY](AUTONOMY.md) → `python3 scripts/agent/check-handoff.py`。
功能事实以 [runtime contract](../runtime-contract.md)、[Classic parity](../ui/classic-parity.md) 和
[command coverage](../ui/command-coverage.csv) 为准。完整法证 evidence 不提交 Git；缺失时必须降级，
不能用本文件摘要补成 PASS。

## Remainder Audit

战略复盘：Comments 已从只会插入推进到可保存、可撤销、可从真实 catalogue 重访和导航；用户仍不能
删除、编辑、resolve 或回复，Track Changes 也完全缺失，因此 Milestone 仍未完成。当前三个产品瓶颈是
comment management、Track Changes、page/header/footer 文档结构入口；完整 Classic Human 视觉验收是
独立门禁。当前仍有 machine-actionable READY：Comment delete native contract preflight。Reviewer、
Human 视觉、Save As 和 Merge 的 PARKED 边界均不阻塞该工作；push 或 CI SUCCESS 不是自治完成。
