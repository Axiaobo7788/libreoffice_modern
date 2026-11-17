# 当前产品仪表盘

`AUTONOMOUS_DEVELOPMENT: ENABLED`。本文件是恢复入口，只保存唯一当前状态、最近验证指针和仍在生效的
PARKED / DEFERRED 边界；完整历史在 Git 历史、领域文档和 ignored `.local/` evidence 中。
状态日期：**2026-11-18**。

安全边界：`SAFE SOURCE DEVELOPMENT: ACTIVE`。宿主桌面、宿主 session bus 和宿主 Fcitx 不是自动化目标。
Human 已授权持续 `private-gui-autonomy`：仓库 test-owned `--offscreen` / `--gui-only` 可在现有隔离契约下
跨 Task、Feature 和 Product Batch 自主运行，不因 checkpoint 自动失效。native `--with-fcitx`、宿主窗口/
session bus/Fcitx 或扩大执行风险边界仍需新的 Human 边界处理；隔离异常必须 fail closed，不回退到宿主环境。

Human 当前方向（2026-11-17）：日常 Product Batch Reviewer/Human 复核延期，持续 GUI-first 自治推进；在 remainder
audit 表明产品接近约 90% 成熟度时再请求一次集中人工复核。该百分比只是复核时机，不是可由 Feature 数量机械凑出的完成度 oracle。

## 唯一 authoritative current state

<!-- LM_CURRENT_STATE_BEGIN -->
CURRENT_CHECKPOINT_SOURCE: `cd904bef8cc9a59ec911f52372a78aa44b0f784f`
REMAINDER_AUDIT_SOURCE: `cd904bef8cc9a59ec911f52372a78aa44b0f784f`
ACTIVE_MILESTONE: `Classic UI structure and visual fidelity (PARTIAL / REVIEW_DEFERRED)`
CURRENT_PRODUCT_BATCH: `File > Export... bounded generic PDF/EPUB picker — machine DONE; complete native export catalogue/options and whole Classic/Writer remain PARTIAL`
NEXT_READY: `Re-inventory the visible production Classic surface after the Generic Export checkpoint; prioritize the next common-path disabled or partial entry with an official 25.8.3.2 source, an authoritative typed implementation path and a bounded runtime gate. Do not continue from UNO/LOK inventory alone.`
VALIDATION_STATUS: `product/runtime source cd904be exact application/test build PASS; fixed 25.8.3.2 guisaveas.cxx confirms Export... is an export-only chooser. Exact DPR1 3/3 and DPR2 3/3 each produced six controlled PNGs; actual PDF %PDF and EPUB ZIP/PK oracles, dirty PDF, readonly EPUB, current identity/history, stale epoch, English/zh_CN title/filter/accept label, mouse/keyboard/focus/Accessible passed. Shared Core Smoke 11/11 passed. The first exact DPR1 run failed at QML load because FileDialog.width is not a Qt 6.11 public property; source cd904be removed that invalid customization and retained the failure evidence. The Qt fallback still truncates the long English PDF filter and keeps platform-owned location/Cancel strings in the host locale; these are DEFERRED P2, not hidden as PASS. Full CTest was NOT RUN for this bounded Feature; the latest registered non-native baseline remains 36/37 with only the pre-existing Qt Quick Save As picker failure. Every private run owned DBus/XDG/HOME/profile, started no Fcitx, cleaned owned processes and did not observe the host bus. Native Fcitx, host zero-interference and Human/Reviewer visual acceptance were NOT RUN / NOT CLAIMED.`
CI_SOURCE: `221f6f0a315a773a2c9e06e67ea52797f3402b3c`
CI_STATUS: `SUCCESS`

最新验证应用 source：`cd904bef8cc9a59ec911f52372a78aa44b0f784f`

最新验证记录：`.local/generic-export-cd904be-checkpoint/verification.json`；DPR1/DPR2 分别在
`.local/classic-generic-export-cd904be-dpr1/` 与 `.local/classic-generic-export-cd904be-dpr2/`。

Whole Page 产品增量来自
`054e7f458e273a09b25d716c1658f41cfe4a67e4`；Optimal 产品增量来自 `0ad74c2`。
代表 evidence：`.local/isolated-gui/optimal-zoom-dpr1-exact/20261118-002136-5c47aea39f/`、
`.local/isolated-gui/optimal-zoom-dpr2-exact/20261118-002154-e8e8d17cca/` 与
`.local/optimal-zoom-core-smoke-0ad74c2/report.json`。

Properties deck 的 Paragraph 组已复用真实 Registry/native 状态显示 LTR/RTL、paragraph
spacing 与 indent 增减；Character 组依据官方 `sidebartextpanel.ui` 接入
Superscript/Subscript、Clear Direct Formatting、Grow/Shrink 与 Font Color。Font Color 复用已有
`writer.fontColor` typed/native workflow 和共享 Classic palette；没有新增 raw UNO、Registry identity
或 document semantics。Character Highlighting 仍因 native mutation 不可靠而 PARKED。

### Current Remainder Audit

- Human 已将普通 private GUI 授权提升为持续 `private-gui-autonomy`：test-owned offscreen/gui-only
  可跨 Task、Feature、Product Batch 和 checkpoint 继续；launcher 对 token/scope/active-host 仍 fail closed，
  `--with-fcitx` 仍只接受 Human `single-run` scope，宿主窗口/session bus/Fcitx 仍不在自治范围。历史
  host-interference 负证据继续保留，不因持续 lease 被改写。
- `Format > Align Text` Product Batch 已 push 到 `df9e94b` 且 exact-head hosted Static quality
  **SUCCESS**。Human 已将日常 Product Batch/Milestone review 延期到可信接近约 90% 成熟度的集中复核，
  因此当前 routine Reviewer 状态为 **REVIEW_DEFERRED**，不冒充 Human acceptance。
- Properties Sidebar Paragraph direct-controls slice 已在 `d01c3ff` 达到 bounded machine v1：官方
  `sidebarparagraph.ui` 分组、真实 Registry/native state、mouse/focus/Accessible、readonly、dirty/history、
  save/reopen、DPR1/2 与实图均有生产证据；Shared Core Smoke **11/11 PASS**。这只是已有真实命令的第二
  presentation surface，不扩大为完整 Paragraph、Properties deck 或 Sidebar 完成。
- Properties Sidebar Character direct-controls slice 已在 product `b144e10` 达到 bounded machine v1：固定
  `sidebartextpanel.ui` 结构、真实 Registry/native state、mouse/keyboard/focus/Accessible、readonly、
  dirty/history、save/reopen、DPR1/2 与实图均有 exact-source 证据，Shared Core Smoke **11/11 PASS**；
  Font Color 使用共享 picker 的 namespaced object identity，避免与 Formatting toolbar popup 冲突。
  Highlighting 仍因 native mutation 不可靠而 PARKED。
- `Normal View / Web View` 预检已 **PARKED**：pinned runtime 不发布初始 `.uno:PrintLayout` state，
  dispatch 后 `.uno:BrowseView` state 仍为空；证据在 `.local/normal-web-view-preflight/`。`Show
  Whitespace` 同样在 initial/dispatch 后都无 state，证据在 `.local/show-whitespace-preflight/`。
  二者不能用最后点击或 raw UNO 乐观状态伪造，不再重复无变化 probe。
- `Format > Watermark...` 仍 **PARKED**：Core `SetWatermark()` 修改全部 page styles，但未建立可信
  Undo/Redo transaction。Page Style/orientation 的 native crash、Print timeout、Bullets and Numbering preset
  identity/gallery isolation 和 Save As picker 也保持原 blocker，不因 Align Text PASS 被抹去。
- `View > Show Boundaries` preflight 已 **PARKED**：initial 与 dispatch 后都没有 authoritative state；证据
  在 `.local/show-boundaries-preflight*.txt`。官方 Quick Find deck 需要 query/options、逐项 result identity、
  page grouping/count 与 navigation，而当前 typed Find All 只有 aggregate count/bounds，故也 **PARKED**，
  不用静态 fixture 冒充 deck。Properties Line Spacing popup 两次有界实现均未通过真实点击可见性断言，
  增量已完整回退并保留负证据；既有 Formatting toolbar/menu Line Spacing 不受影响。
- Strategic Review：Generic Export 修正了普通 File 菜单中可见的语义错误：官方通用入口不再暗中等同于
  HTML-only picker，并只暴露已有 typed/runtime 证据的 PDF/EPUB。完整 filter catalogue/options、Markdown、
  selection-only export 及平台 fallback locale/长标签仍未完成。当前三个产品瓶颈仍是 Classic 整体视觉/Human
  验收、正式可见普通入口中的 disabled/partial workflow、public LOK 的 state/history/lifecycle 缺口。
  当前 Feature 已达到 bounded machine v1；下一步必须从正式 production surface 重新 inventory，而不是沿
  Export 相邻格式或 UNO/LOK 清单继续。Classic / Writer 仍 **PARTIAL**，routine Reviewer 继续
  **REVIEW_DEFERRED**。
<!-- LM_CURRENT_STATE_END -->

## 仓库、架构与远端身份

`main` 是 Qt 6 / Qt Quick / C++ / isolated LibreOfficeKit Writer 正式开发主线；
`archive/flutter-prototype` 是 Flutter 最终归档；`ui-previews` 是独立 orphan 视觉证据分支。
架构状态继续 **ACCEPT WITH CONDITIONS**，Classic / Writer 整体继续 **PARTIAL**。
活动开发引用：`origin/main`。

| 长期独立引用 | 本 checkpoint 已观察 HEAD |
| --- | --- |
| origin/main | `221f6f0a315a773a2c9e06e67ea52797f3402b3c` |
| origin/archive/flutter-prototype | `56e05c2398e96569ac41e5e29dd7725253abb5cf` |
| origin/ui-previews | `516f245e99dee107fbb0ea828658020de1ce5980` |

表中 SHA 只是该 checkpoint 的 fetch 快照。恢复时必须重新 fetch；Git、源码、runtime 和 evidence 高于本摘要。

## 最近完整验证的产品 checkpoint

最新应用 source `b67d5e2` 扩展真实 Classic Properties Character non-popup direct-control surface。
应用/test build、DPR1/DPR2 各 **3/3**、Shared Core **11/11** 已通过；qml lint 仅保留已有
unresolved-import/unqualified warnings，运行 evidence 的 `qmlWarnings=[]`。完整 CTest 没有为这个 bounded
presentation slice 重跑；远端 exact-head CI 仍待本 checkpoint 完成。
native Fcitx、host zero-interference 与 Human/Reviewer 主观视觉
验收继续 **NOT RUN / NOT CLAIMED / REVIEW_DEFERRED**。
首次 production-menu 运行失败、早先 DesignLabTests 编译内存压力与 native helper shutdown warning
都保留，不因后续 PASS 抹除。

前一应用 source `9571ac2` 的 Format > Columns bounded current-page-style v1 证据继续保留在
`.local/page-columns/checkpoint-9571ac2/verification.json`，但不替代本次 Align Text 的 exact-source 证据。

前一应用 source `7e0d36c` 的 Manual Break dialog v1 与 Shared Core 11/11 evidence 继续保留在
`.local/manual-break/exact-7e0d36c/verification.json`，但不自动传递到 Page Columns source。

此前 architecture maintenance source `dfbb44e` / recovery `ceecd09` 的 spelling domain-owner 与
state-drift guard evidence 继续保留在 `.local/architecture-maintenance/verification.json`，未被本次产品
checkpoint 覆盖或重跑。

前一个产品切片 source `7e5b941` 的 Classic `Help > LibreOffice Modern Help` 证据继续保留在
`.local/classic-help-index-exact-7e5b941/verification.json`；它与本次 Manual Break 互不替代。
完整 Help 菜单、完整分页系统、Classic 视觉一致性与固定 Reviewer/Human 验收继续
**PARTIAL / REVIEW_PENDING**。

## 仍在生效的负证据、PARKED 与 DEFERRED

下表保留仍影响产品调度或验收的边界。它们不能因后续其他路径 PASS 而被抹去，也不会自动阻塞独立 READY。

| 状态 | 项目 | REASON / RESUME WHEN |
| --- | --- | --- |
| PARKED | View Normal / Web mode | pinned runtime 不发布初始 PrintLayout state，dispatch 后 BrowseView state 仍为空；获得 authoritative current mode 与 guarded receipt 后恢复 |
| PARKED | View Show Whitespace | pinned runtime initial/dispatch 后都不发布 checked state；获得 authoritative state 后恢复，不用 last-click inference |
| PARKED | View Show Boundaries | pinned runtime initial 与 dispatch 后都不发布 authoritative state；获得可观察 checked state、guarded action 和 viewport confirmation 后恢复 |
| PARKED | Sidebar Quick Find deck | 官方 deck 需要逐结果 identity/snippet/page grouping/navigation；当前 typed Find All 只有 aggregate count/bounds；获得 bounded result catalogue 与 navigation contract 后恢复 |
| DEFERRED | Properties Sidebar Line Spacing popup | 两次真实 QML 点击尝试分别未找到 popup children、随后 popup 未保持 visible；增量已回退。现有 toolbar/menu Line Spacing 继续可用；在收益高于新的 direct-control 能力且能闭合 popup lifecycle 时恢复 |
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
