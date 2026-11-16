# 当前产品仪表盘

`AUTONOMOUS_DEVELOPMENT: ENABLED`。本文件是恢复入口，只保存唯一当前状态、最近验证指针和仍在生效的
PARKED / DEFERRED 边界；完整历史在 Git 历史、领域文档和 ignored `.local/` evidence 中。
状态日期：**2026-11-16**。

安全边界：`SAFE SOURCE DEVELOPMENT: ACTIVE`。宿主桌面、宿主 session bus 和宿主 Fcitx 不是自动化目标。
QGui / Wayland / native IME 运行只能通过仓库的 test-owned harness 和 Human 单次授权门禁；缺失授权时记为
`NOT RUN / HUMAN-GATED`，不回退到宿主 Fcitx。

## 唯一 authoritative current state

<!-- LM_CURRENT_STATE_BEGIN -->
CURRENT_CHECKPOINT_SOURCE: `ceecd09572bf763ed29b6ddd2442eb540c25d7b8`
REMAINDER_AUDIT_SOURCE: `ceecd09572bf763ed29b6ddd2442eb540c25d7b8`
ACTIVE_MILESTONE: `Classic UI structure and visual fidelity (PARTIAL / REVIEW_PENDING)`
CURRENT_PRODUCT_BATCH: `Classic common insertion-dialog completion after bounded architecture maintenance`
NEXT_READY: `official Manual Break dialog bounded v1 over the existing typed Page/Line/Column Break workflows`
VALIDATION_STATUS: `architecture maintenance VERIFIED with private offscreen spelling 9/9 and Shared Core Smoke 11/11; full CTest NOT RUN`
CI_SOURCE: `710ab2fe1d7b3c25909f85633096df4d9a9a6928`
CI_STATUS: `SUCCESS`

最新验证应用 source：`dfbb44e81d39dc48733a26903c8a38d2fa4307d7`
最新验证记录：`.local/architecture-maintenance/verification.json`

### Current Remainder Audit

- 维护已将 spelling dialog 的 ticket/context/deadline/result/reset 事务状态提取到 session/worker
  domain owners；document identity、epoch、dirty/save、history 和 global lifecycle authority 仍在 facade。
- 应用、helper 和 backend 编译通过；`WriterDomainStateTests` **16/16 PASS**；private offscreen
  `spelling-safety` **4/4 PASS**、spell/dialog/thesaurus **5/5 PASS**、Shared Core Smoke **11/11 PASS**。
  harness 拥有 private bus/XDG/HOME/profile，未启动或观察 Fcitx；既有 helper 资源关闭未确认 warning 保留。
- 重新 inventory 正式 Classic 可见面后，Print/Print Preview、Page Style、Insert Mode、A11y
  等高显著入口仍有已登记 native blocker；原 `Insert > More Breaks > Manual Break...` 可直接复用三条
  已验证 typed break workflow，具备当前可见需求、官方 dialog 来源和有界验证路径，为新 READY。
- 当前三个产品瓶颈是：Classic 整体视觉/Human 验收仍未完成；部分正式可见普通入口仍 disabled/partial；
  public LOK 的状态、history 或 lifecycle 缺口阻塞一批已记录 workflow。
- 独立可执行工作仍存在；维护已达 hard stop，下一步返回 Manual Break 正式 GUI workflow，
  不从隐藏 UNO/LOK 能力清单生成 backlog。
<!-- LM_CURRENT_STATE_END -->

## 仓库、架构与远端身份

`main` 是 Qt 6 / Qt Quick / C++ / isolated LibreOfficeKit Writer 正式开发主线；
`archive/flutter-prototype` 是 Flutter 最终归档；`ui-previews` 是独立 orphan 视觉证据分支。
架构状态继续 **ACCEPT WITH CONDITIONS**，Classic / Writer 整体继续 **PARTIAL**。
活动开发引用：`origin/main`。

| 长期独立引用 | 本 checkpoint 已观察 HEAD |
| --- | --- |
| origin/main | `710ab2fe1d7b3c25909f85633096df4d9a9a6928` |
| origin/archive/flutter-prototype | `56e05c2398e96569ac41e5e29dd7725253abb5cf` |
| origin/ui-previews | `516f245e99dee107fbb0ea828658020de1ce5980` |

表中 SHA 只是该 checkpoint 的 fetch 快照。恢复时必须重新 fetch；Git、源码、runtime 和 evidence 高于本摘要。

## 最近完整验证的产品 checkpoint

最新验证应用 source `dfbb44e` 不新增产品能力；它将已验证 proofreading workflow 的
feature-local transaction state 从两个 facade 提取到稳定 domain owners。精确 evidence 见
`.local/architecture-maintenance/verification.json`，包含领域合同、真实 LibreOffice spelling/thesaurus 工作流和
Shared Core Smoke。完整 CTest、native Fcitx 与 host zero-interference 仍 **NOT RUN / NOT CLAIMED**。

最近新增用户能力的产品切片仍是 source `7e5b941` 的 Classic
`Help > LibreOffice Modern Help`；其 DPR1 / DPR2、中英、只读与文档不变性 evidence 保留在
`.local/classic-help-index-exact-7e5b941/verification.json`。完整 Help 菜单、Classic 视觉一致性与
固定 Reviewer/Human 验收继续 **PARTIAL / REVIEW_PENDING**。

## 仍在生效的负证据、PARKED 与 DEFERRED

下表保留仍影响产品调度或验收的边界。它们不能因后续其他路径 PASS 而被抹去，也不会自动阻塞独立 READY。

| 状态 | 项目 | REASON / RESUME WHEN |
| --- | --- | --- |
| PARKED / HUMAN | Qt Quick Save As picker post-Ready 预选失效 | public Qt Quick contract 下无法可靠校正；Human 授权 production Widgets/QApplication adapter 或 Qt 提供受支持 contract 时恢复 |
| PARKED / P1 native history | Update Selected Field | public LOK 不发布 current-field identity/state，一次 Undo 不恢复当前可见 field；获得 stable identity 与 exact history/dirty/save contract 后恢复 |
| PARKED / P3 repository health | Wayland clipboard roundtrip | 当前 source 与无本批改动的基线都无法读回 Ctrl+C；在可控 clipboard owner/compositor 中定位后恢复 |
| PARKED | Table Merge Undo 丢失格式 | native Core 负例；上游契约或独立高价值修复窗口出现时恢复 |
| PARKED / P1 native history | Current-cell Table Formula | 一次 Undo 移除 formula 后保留计算结果为文字；Core 修复或 public API 提供正确 history 后恢复 |
| PARKED | Optimal/Minimal table row/column sizing | pinned public LOK 无 state、receipt、history/dirty/ODF mutation；出现可验证 public path 时恢复 |
| PARKED / P1 | Table Number Format | 首次 mutation 与 Undo 正常，Redo 不恢复 ODF number style，raw command 可越过 readonly；Core/LOK 修复后恢复 |
| PARKED / P1 | Protect / Unprotect Cells | Unprotect Redo 后 cell 仍 protected，ModifiedStatus 不反映 mutation；获得正确 history/dirty 契约后恢复 |
| PARKED / P1 | Row Split / Header Rows Repeat | 首次 mutation/Undo 正常，Redo 不恢复属性，raw command 可修改 readonly；Core/LOK 修复后恢复 |
| PARKED | Image anchor state | runtime command-values 无可用状态契约；获得 authoritative native state 后恢复 |
| PARKED | Paragraph indent / spacing current state | mutation/history/ODF 已验证，但 LR/UL state 缺失或陈旧；获得 uniform/mixed query 或 Human 接受 set-only UI 时恢复 |
| PARKED / P3 | 完整 DPR1/2 并行 | 间歇 `DelegateModel::cancel` warning；定位并取得可重复零 warning 证据后恢复，不阻塞串行 gate |
| PARKED / P0 native crash | Image Crop teardown | pinned Core 进入 crop 后销毁文档 3/3 SIGSEGV；能安全退出 mode 并 teardown 后恢复，入口保持 disabled |
| PARKED | Rich Text Content Control / Chart / Frame / Text Box | preflight 得到 disabled/no-op、无 mutation 或未拥有 interactive lifecycle；获得完整 state/history/readonly/save/teardown 后逐项恢复 |
| PARKED | Comment resolve | `.uno:ResolveComment` 依赖原生 annotation-window context；Qt/LOK 可稳定建立 target context 时恢复 |
| PARKED | Track recording toggle | 开启后可观察，initial checked state 不可观察；获得可靠 initial state 后恢复 |
| PARKED | Comment edit/reply | Reply 无法建立 target；Edit 无 document Undo/Redo 且可越过 readonly；获得 stable target/history/readonly 后恢复 |
| PARKED | Writer Header/Footer | typed state/readonly/save 可用，但 Undo 后无 Redo 且 clean boundary 错误；获得可靠 history 后恢复 |
| PARKED | Page Count In Range / variable Date / fixed Time fields | pinned LOK 不发布 state，dispatch `success=false` 或无 mutation；获得 state/dispatch/history/readonly 后分别恢复 |
| PARKED | Character Highlighting mutation | state 可观察，但官方参数及兼容变体均无 mutation/dirty/history/ODF 变化；获得可复现 typed dispatch 后恢复 |
| PARKED | Writer Print | 两次受控 90 秒 LOK 调用均 timeout，无输出/队列任务；获得可重复 receipt 或 file-print contract 后恢复 |
| PARKED / HIGH lifecycle | Writer Reload | official path 跳过 dirty prompt 并替换 object shell，raw dispatch 会 wedge session；public LOK 提供 acknowledged replacement/rollback/stale-result 后恢复 |
| PARKED | Writer Repeat | public state 缺失，raw Repeat 可 mutation 但返回 `success=false`；获得 target-specific availability/history/readonly 后恢复 |
| PARKED | Heading outline / Navigator | public LOK 无 live heading catalogue，`.uno:JumpToMark` 对真实 outline 目标失败；获得 live catalogue 和可确认 caret geometry 后恢复 |
| PARKED / P0 native crash | Page Style / orientation | pinned LOK `.uno:ToggleOrientation` 第一次 writable 调用便 SIGSEGV；Core 不再崩溃且有可验证 history/save 或 bounded dialog transport 后恢复 |
| DEFERRED P2 | Continue Numbering availability | Core 不发布 previous-list state；v1 只在 observed current-list context 启用，获得 authority 后再提高精度 |
| DEFERRED P2 | New Writer Undo-all dirty 精度 | Core clean 后仍有 application unconfirmed edits；只有能区分当前 epoch 编辑且不漏报时恢复 |
| DEFERRED | Advanced Search | literal Find/current Replace/Replace All/Find All v1 已闭合；regex/diacritics/保护/复杂选区在收益超过新 0→70 能力时单独预检 |
| DEFERRED | Comment / Bookmark / Reference / Hyperlink advanced management | 相应 bounded v1 已闭合；author/thread/rename/protection/internal target 等按用户价值拆分后再调度 |
| DEFERRED P2 | Bookmark Delete same-content refresh | generation 理论上可使 safe no-op 进入 quarantine；未复现数据丢失或错删，有常见路径实证后恢复 |
| PARKED | Hyperlink removal target identity | public LOK 无 stable current-hyperlink identity；能独立证明 exact target 后恢复，不从文字/URL 猜测 |
| DEFERRED | Nested/protected/complex table selection | 单层普通路径 v1 已闭合；出现 P1 用户证据时提升 |
| DEFERRED P2 | Table cell background / vertical-alignment current state | action-only v1 已闭合；当前颜色/checked state 在 Redo/reopen 或 callback 中不可靠，获得 native state 后恢复 |
| DEFERRED | Full Special Character / TOC management | bounded insertion v1 已闭合；高级搜索、管理、更新/删除等在收益高于新能力时恢复 |

## 现有验证与已知边界

- 验证预算按 blast radius 而不是 commit 数量：Task 用 targeted，Feature 用相关 suite + Shared Core Smoke，
  Product Batch 增加相关 DPR/recovery/exact-head CI，HIGH-RISK 边界执行对应 strong gate。
- 完整 DPR 必须串行，直到 `DelegateModel::cancel` warning 被定位并有可重复零 warning 证据。
- native Fcitx 只能在 test-owned bus/XDG/HOME/KWin/Fcitx manifest 证明和 Human 双重授权下运行；
  `hostZeroInterferenceVerified=false` 仍是限定条件。
- 历史完整 CTest/DPR PASS 只属于各自 evidence 中的 exact source，不自动传递到当前工作树。
- 仓库健康中已知 Save As picker 和 Wayland clipboard 失败不能重新归因于无关 Feature。

## 恢复与事实来源

恢复顺序：`AGENTS.md` → 实际 Git/worktree/fetch → 本文件 →
[ROADMAP](ROADMAP.md) → [AUTONOMY](AUTONOMY.md) → `python3 scripts/agent/check-handoff.py`。

功能事实以 [runtime contract](../runtime-contract.md)、[Classic parity](../ui/classic-parity.md)、
[official reference](../ui/classic-reference.md) 和 [command coverage](../ui/command-coverage.csv) 为准。
完整法证 evidence 保留在 ignored `.local/`；缺失时必须降级为 PARTIAL / NOT RUN，不能用本文件补成 PASS。
