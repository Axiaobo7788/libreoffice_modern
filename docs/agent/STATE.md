# 当前产品仪表盘

`AUTONOMOUS_DEVELOPMENT: ENABLED`。本文件是恢复入口，只保存唯一当前状态、最近验证指针和仍在生效的
PARKED / DEFERRED 边界；完整历史在 Git 历史、领域文档和 ignored `.local/` evidence 中。
状态日期：**2026-12-26**。

安全边界：`SAFE SOURCE DEVELOPMENT: ACTIVE`。宿主桌面、宿主 session bus 和宿主 Fcitx 不是自动化目标。
Human 已授权持续 `private-gui-autonomy`：仓库 test-owned `--offscreen` / `--gui-only` 可在现有隔离契约下
跨 Task、Feature 和 Product Batch 自主运行，不因 checkpoint 自动失效。native `--with-fcitx`、宿主窗口/
session bus/Fcitx 或扩大执行风险边界仍需新的 Human 边界处理；隔离异常必须 fail closed，不回退到宿主环境。

Human 当前方向（2026-12-05）：项目正式从 Phase 1 Classic replication 转入 **Phase 2 LibreOffice Engine Modernization**。Phase 1 Writer 25.8.3.2 Classic 现为 FEATURE-FROZEN / regression-maintained 的历史 conformance/reference baseline；既有 PASS / PARTIAL / PARKED / negative evidence 全部保留，不改写为 Phase 2 证据。Phase 2 的长期方向是把反复出现在 Qt/DocumentSession/worker 的 LibreOffice workaround 下沉为更明确的 Engine contract，并保持 Writer 文档语义、layout 与格式兼容资产。

Human 已接受 M0-T。2026-12-06 的零私有补丁约束限定于 M1 原版对照。受控 Core 候选与对照分开保存。
Human 已授权将通过等价、安全和关键运行时验证的 26.8.3.1 候选收敛为 `main` 开发基线。
正式 Production Promotion 和 Release 保留独立 Human 门禁。

后续 Engine 调查可继续参考 current/upstream LibreOffice 与 matching Collabora Office/Online，但 Collabora 仍仅作工程证据，不作为产品语义权威或自动 runtime/engine 替代。

## 唯一 authoritative current state

<!-- LM_CURRENT_STATE_BEGIN -->
CURRENT_CHECKPOINT_SOURCE: `9180bebb8e139404a280c4868de7e557d5b78627`
REMAINDER_AUDIT_SOURCE: `9180bebb8e139404a280c4868de7e557d5b78627`
TEST_HARNESS_SOURCE: `2837a82769b241e5404a5ad62a97532b4b67f494`
ACTIVE_MILESTONE: `Phase 2 / M8 — Rendering Transport v2，ACTIVE；26.8 Production Promotion 继续 HUMAN / BLOCKED`
CURRENT_PRODUCT_BATCH: `M8-1 / DOING — Viewport-correlated render receipt preflight`
NEXT_READY: `READY — 继续 M8-1 在非首屏只读、125% 缩放/页界编辑重排与 stale/cancel 场景的像素 oracle；保留反例，不因单次重排或首屏只读通过就引入 Core receipt 或封版。`
VALIDATION_STATUS: `Ubuntu 22.04 x86_64 原生 Clang 18、官方归档及零模糊 21 补丁构建 Writer/Kit；manifest 4269f5bb…，217 文件 / 86 ELF 依赖，runtime-tool verify PASS，真实 classic-view-rendering-fault 私有 offscreen 2 次 PASS（初次帧信号时序失败已保留）；runtime 工具 27/27，验证计划 16/16。历史 Linux/Windows/macOS 验证仍按原身份保存，不冒充新宿主重验。非首屏只读、125% 缩放/页界编辑重排及 stale/cancel 全矩阵、完整生产差分、两平台 Writer runtime、干净机器部署与 native Fcitx NOT RUN。`
CI_SOURCE: `3a34af75647cb8ad2d2e9d23595cb8476145d185`
CI_STATUS: `SUCCESS`

最新验证应用 source：`e22b2a81820f5dbe79f9d6c5eb5f9d34b645c6ba`

最新验证记录：`.local/desktop-portability.9vXEm6Cx/checkpoint.json`。
最新原生宿主验证：`.local/native-kit-26.8.3.1/attestation.json`（源码归档 SHA-256
`83006a81…`、源码树 `cc6ddb42…`、配置 `53a9854e…`、ELF 报告 `330ae5b0…`、manifest
`4269f5bb57a6473adb99065f44e28a90313f9bb8fa7e29c9e48eab7e4b015437`）。
`classic-view-rendering-fault` 在 suite-owned private offscreen 中于该 Kit 通过两次：
`.local/isolated-gui/classic-view-rendering-fault/20261225-170246-871de66b34/` 及
`.local/isolated-gui/classic-view-rendering-fault/20261225-170345-697ff0f980/` 的 `result.json`；最初在 `.local/native-kit-26.8.3.1/classic-view-rendering-fault.log`
留下 ready 后帧信号空集的失败，已修正断言观测的实际恢复 epoch 并触发新帧，旧像素拒绝条件未减弱。
`stage-native-kit.py` 只生成 ignored 开发 Kit，不是生产包或人类批准的 Production Promotion。
原生 Kit 上的中间页（4/8）与末页（8/8）在 100%、125% 缩放、DPR1/2 的 private offscreen 取证：真实帧非空、与带墨迹缓存瓦片逐像素一致，且独立新 key 重绘与缓存一致；相邻情形不接受上一帧。DPR1 `.local/isolated-gui/m8-page-zoom-final-dpr1/20261225-172045-46f451ac02/`，DPR2 `.local/isolated-gui/m8-page-zoom-rendering-dpr2/20261225-172017-7299b38e78/` 均 PASS；原生缩放状态栏在 300% 首次裁切，改为按内容宽度布局后 `.local/isolated-gui/m8-page-zoom-fix/20261225-171055-62d7e9f747/` PASS。最初页面导航前置条件不足和 DPR2 比较图像 DPR 元数据不一致的失败证据保留于同系列 `20261225-171305-b193ddd015/`、`20261225-171828-bc3b981bb0/`；后者失败退出时 Qt SIGSEGV，修正图像元数据后通过，未把它记作 Core 崩溃。同一套件后续扩展至第 3/4 页边界同时可见：DPR1 `.local/isolated-gui/m8-page-boundary-dpr1/20261225-173328-8e20d93274/`、DPR2 `.local/isolated-gui/m8-page-boundary-dpr2/20261225-173313-849b95d50c/` 在 100% 与 125% 下均 PASS，验证两页的原生几何相邻与第 4 页带墨迹瓦片的屏幕帧、新 key 重绘一致。最初 DPR2 截图的物理输出高度 900 像素，取样落在截图外引发断言失败及退出 SIGSEGV；原始失败留在 `m8-page-boundary-dpr2/20261225-172502-bfe59c0f8b/`、`20261225-172708-efc5a85707/`、`20261225-172916-7048239fd2/`、`20261225-173114-7fa886fb53/`，最终调整页界取样到有效截图范围且未削弱逐像素断言。该矩阵只覆盖静态页与页界取样，尚未证明编辑/重排交错的因果相关性。
首屏同网格编辑回归延伸至 60 行受控粘贴造成物理页数增加的真实 Writer 重排：要求 revision 前进、可见几何代际收敛、旧帧拒绝、当前缓存瓦片与屏幕帧逐像素相同及独立新 key 绘制相同；DPR1 `.local/isolated-gui/m8-reflow-dpr1/20261225-173610-575dba4756/`、DPR2 `.local/isolated-gui/m8-reflow-dpr2/20261225-173621-8eaeb6efe2/` 均 PASS。重排后 runtime-tool verify 仍为 manifest `4269f5bb…`、217 文件 / 86 依赖 PASS；这不证明异步 stale/cancel 的全矩阵相关性。中间页的后续受控导航和 60 行粘贴造成物理页数增加后，第 4 页 100% 样本在 DPR1 `.local/isolated-gui/m8-page-reflow-dpr1/20261225-174755-7ad73c5094/` 与 DPR2 `.local/isolated-gui/m8-page-reflow-dpr2/20261225-174809-a397450ed6/` PASS：以当前原生页几何选出带墨迹瓦片，确认与编辑前样本不同、屏幕帧和新 key 重绘一致。最初未导航时第 4 页样本未变及导航后错误等待 viewport page 的失败证据保留在同系列 `20261225-174122-427cff3f53/`、`20261225-174309-0c9f364e18/`、`20261225-174538-619f9c3a55/`；前者退出 SIGSEGV，不将其归咎于 Core。导航的原生 caret 与 viewport 当前页是两个不同对象，不应据后者判断导航完成。
首屏 `readonly multi-page.odt` 上的编辑拒绝边界另于 DPR1 `.local/isolated-gui/m8-readonly-dpr1/20261225-175415-f4bf184bce/`、DPR2 `.local/isolated-gui/m8-readonly-dpr2/20261225-175400-c607fd9923/` PASS：受控粘贴后 revision/页数与 clean 状态不变，新帧与编辑前、缓存瓦片逐像素一致，独立新 key 绘制相同。DPR2 首次失败仅在无效的 detach 后异步变量上保存图像，保留 `20261225-175228-2faa787b4c/`，修正为保存 detach 前帧；非首屏只读取证尚未做。


桌面预览维护已回到 M8。原交接基线使用 `841bcbb` 的 stage-33 manifest；当前 Ubuntu 宿主已改用上述原生 manifest 和自建 Kit。
Windows 源码修复后的 Linux app/helper 与已迁移包逐字节相同。
[交接前检查点 exact-head Static quality](https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/51782423437) 为 SUCCESS。
上一应用 checkpoint `856559dd` 的 ODT Tab→粘贴、Core 逐字节重放与 DPR1/2 图片／字段证据仍按原 source 保存在
`.local/development-baseline-26/m8-verified.7jNXVZ3z/verification.json`。
M8-1 的独立 Kit、真实 helper/cache 观测及尚未验证的画布呈现边界见
[M8-1 运行时证据](../runtime-contract.md#m8-1-same-geometry-render-preflight)。

### Devin 交接

本机 Codex 的产品开发在本次交接后暂停，由 Devin 接续上方 M8 的 READY 工作。
从[新环境恢复入口](../validation-development.md#fresh-linux-environment-and-handoff-assets)
开始。已在同一 Linux 主机的远端新克隆中编译、安装、解包并核验配套 Kit，
重跑真实 Writer 启动、定向渲染及跨文档画布探针。Core 源码零模糊重放与保留的
构建树 26/26 文件一致。此交接未重建 Core 二进制，也未验证 Devin 的实际主机。

本机交接索引为 `.local/devin-handoff.FnwFK974/ASSET-INDEX.json`，本轮实测见同目录的
`restore-report.json`。Kit 及精选证据分别校验，
历史原始证据继续保存在原路径。Kit 含编译路径，限经明确批准的私有交接。
旧基线 worktree 的 benchmark 源码及其未提交 CMake 补丁已另存入小型证据包，
旧 checkout 的工作区保留原状。

### 26.8 迁移与平台交付

| 范围 | 已核实状态 |
| --- | --- |
| 26.8.3.1 开发基线 | 从仓库根目录构建 Modern，helper 使用 `engine/lok26` 和 stage-33 的配套 manifest。保留之前独立的 stage-26 启动截图 `.local/writer-launch-preview.s89a71/writer-classic.png`（`6c81fbfb…`），其 manifest 为 `79849d14…`，覆盖启动、打开与首帧。参见[本地预览](../validation-development.md#phase-2-local-writer-preview)。 |
| 25.8.3.2 差分参考 | `checkpoint/lo25-writer-reference` 指向原 `main` 的 `28bf83c`，保留完整历史 Modern 源码、`engine/lok25` 与相配的构建规则。该 SHA 的 [Static quality](https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/51711027825) 为 SUCCESS。 |
| Production Promotion | **M1 PARTIAL / PROMOTION HUMAN / BLOCKED**。原版 threaded 的错误单元格落盘反例仍有效。候选的完整差分强门禁、编辑顺序与存储不变量的投产验证仍待闭合。 |
| Linux 开发预览 | **VERIFIED / 同一 Linux 主机迁移**。新路径含中文和空格，三次清单重验一致，Writer PNG 与加载日志保存在 ignored evidence。见[构建和部署](../platform-compatibility.md#linux-development-preview)。 |
| Windows / macOS | **VERIFIED / 原生构建、安装和 Qt 启动预检**。经修正 SDK 宏冲突和 Homebrew Qt 子包查找后，[托管任务 2/2 SUCCESS](https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/51781049538)。原生 Writer runtime 保持 BLOCKED，恢复条件为取得匹配的原生 Kit 并闭合首次轮询、加载审计和文档验证。 |

### 从新克隆恢复 M7 检查点

Git 中的 [M7-2 运行时契约](../runtime-contract.md#m7-2-visible-page-correlated-ruler-geometry)记录了
应用 source、Core 补丁、stage-33 manifest、测试范围和证据 SHA-256。
[补丁与构建顺序](../../engine/patches/26.8.3.1/README.md#0021--visible-page-print-bounds-for-ruler-correlation)
给出匹配的 Core 输入，[几何 oracle](../../tests/engine-loop/check-visible-page-geometry.py)
和 [staging 入口](../../tests/engine-loop/stage-helper.py)均在 Git 中。
新机器没有原始报告时仍可恢复结论、边界和下一步。需要复跑时，先重建或取得与应用及 helper
配对的候选，再记录该机器的新结果。

### Current Remainder Audit

- 26.8 开发基线已直接构建。三个临时远端分支已退休，历史源码保留在三个 checkpoint tag。
  `agent/private-gui-autonomy` 仍供开放的 Draft PR #3 使用。正式投产仍需完整差分和 Human。
- M8-1 两种交错顺序均收敛到相同视口的新瓦片像素。同网格滚动与编辑交错时，在 DPR1/2 均观察到旧缓存
  已撤销后仍显示一个已提交旧帧，后续稳定画面与独立新瓦片一致。当前证据支持检查画布发布时序，尚无新增 Engine receipt 的依据。
  相同几何的跨文档切换在 DPR1/2 均撤销旧在途请求，稳定画面等于新瓦片。还有 helper 故障后的真实画布、不同页面及缩放组合需要验证。
  M1 threaded 顺序、PDF 蒙版、隐式 RTL 与完整强门禁仍 PARKED / NOT RUN。
  既有 REVIEW_PENDING 边界保留。架构 ACCEPT WITH CONDITIONS，Writer PARTIAL。
- 部署验证复现了两个早于本次维护的回归门禁。导航用例改以当前可见几何内的光标落点判断目标页；
  Foundation 新建保护用例已改用独占可写副本。两个注册套件均重验成功，保留原始 CTest 和 stage-33 对照失败。

### Phase 2 Architecture Batch — M8-1 / Viewport-correlated render receipt preflight — DOING

```text
ROOT_CAUSE: M7 now correlates page status and ruler geometry to one viewport snapshot, while rendered tile batches still cross the helper boundary with only frontend epoch/revision/ticket identity; those fields reject known stale work but do not prove that accepted pixels and M7 geometry describe the same Writer layout moment.
HYPOTHESIS: A bounded diagnostic can first determine whether the existing single-flight, cancellation, revision and invalidation contract already gives deterministic viewport/layout correlation; only a proven semantic gap warrants one minimal manifest-bound render receipt.
CURRENT_WORKAROUNDS: DocumentSession cancels on viewport/invalidation churn, keeps one batch in flight, waits for an ACK before reusing the slot and uses a coalesced late-invalidation pump. These safety mechanisms are valuable but are frontend-owned scheduling evidence rather than an authoritative Core layout receipt.
TARGET_PRIMITIVE: Preflight the existing paint path with exact viewport, page geometry, tile request and invalidation identities; if and only if it cannot correlate an accepted batch, define the smallest Engine-owned render receipt that binds pixels to the authoritative viewport/layout snapshot without leaking Writer frame pointers.
EXPECTED_USER_VALUE: Keep canvas pixels, page status and rulers mutually consistent during scroll, zoom, reflow and invalidation instead of accepting a visually stale but locally well-ticketed batch.
EXPECTED_WORKAROUND_DELETION: Candidate deletion is the family of callback-order and late-invalidation heuristics needed only because accepted pixels lack authoritative layout correlation; do not remove single-flight backpressure or bounded cache safety unless evidence proves them redundant.
NON_GOALS: No GPU scene rewrite, zero-copy claim, tile-size redesign, generic VCL object graph, hit-testing/input rewrite, Rust Engine Host, Hybrid Scene, arbitrary performance tuning or Production Promotion.
UPSTREAM_TOUCH_SURFACE: Start with zero Core changes and instrumentation of the existing manifest-bound 26.8 stage. One localized additive Core/Kit receipt is allowed only after a deterministic counterexample proves frontend epoch/revision/ticket insufficient.
EXPECTED_REBASE_RISK: Moderate-to-high around Writer reflow, invalidation ordering and paint lifetimes; low if the preflight proves the current contract sufficient and no primitive is added.
SUCCESS_CRITERIA: A controlled first/middle/last, partial-page, zoom and edit/reflow matrix either proves exact accepted-batch correlation across normal, stale, cancel, helper-restart and readonly paths, or yields a deterministic oracle that a minimal receipt closes; no sleep/retry/callback-count heuristic is accepted.
ROLLBACK_CONDITION: Stop or revert the batch if it merely renames frontend tickets, broadens the tile protocol without semantic proof, leaks mutable Core identities, weakens cache/backpressure limits or cannot distinguish stale pixels from a valid later render.
```
<!-- LM_CURRENT_STATE_END -->

## Phase 2 已封版证据

以下索引保存当时的结果、反例和未解除条件。活跃计划以上方区块为准。

- 实验 checkpoint `a8d20aa` 的 hosted CI 为 NOT RUN，远端 `main` 的静态结果有独立身份。M7-1/M7-2 从同一 SolarMutex 快照取得可见矩形、物理页／打印区域及页码状态。Core 无可复用的 layout generation，消费者使用当前 document epoch、请求 generation 与精确可见矩形。此前 Page 4 视口收到 Page 1 标尺回调的证据仍保留。架构 ACCEPT WITH CONDITIONS，Writer PARTIAL。
- M1-1 只封存否定结论。原版 26.8.3.1 threaded 的操作顺序不满足生产要求。原版 unipoll 未进入轮询。相同 XML、目标与权限无法证明按键因果。禁止重放不确定写入。证据见[差分](../runtime-contract.md#m1-stock-differential)及本地索引 permissionOrder、permissionFence、tabListContext。
- VCL 入口局部验证与 26.8 自建 Kit 对照均只有候选进入首次 poll。保留原版探针 SIGSEGV、编译超时、三套不完整运行时的空引用、崩溃和信息栏异常。M1-2 仅封存 Linux SVP 入口、受控文档与退出，见[运行时证据](../runtime-contract.md#m1-2-isolated-experiments)。
- 两版 Kit 的 16 份 ODT 与实验 helper 的四份结果都区分换格和列表缩进。保留旧前缀判据失败与数据库禁用链接失败。见[实际 helper](../runtime-contract.md#m1-3-modern-helper-differential)及 `engine-loop-01/helper-01/`。只读文件权限迟到在 unipoll 仍能复现，锁定副本均未写入。装配、首次编辑权限和缺失的 JSDialog 分开判断，暂不建设通用回执。
- Modern 并行回归：保存通知内替换文档，曾使 A 的粘贴进入 B 的正文。正文与光标相同的另一文档也曾被替换首字母。902c4a3 与 c5baeaf 在派发前检查原文档，八条路径均保留 B 的正文与 clean 状态。未证明日常 GUI 可触发，未进入 main。见 `.local/m1-26.8.3-differential/engine-loop-01/` 的 negative-01、session-audit.json、switch-01、second-audit.json、replace-switch-01、third-audit.json 和 smoke-03。
- PARKED — 原版 threaded 投产。已排除定时、目标、状态、权限、显式换格与队列回调作为通用按键回执。RESUME WHEN 新版本或新契约提供可验的执行顺序。投产仍需完整差分、所需 CI 和 Human。常规 REVIEW_DEFERRED，边界二审 REVIEW_PENDING，未在宿主桌面开启审查。

- M1-4 见[模型与重启对照](../runtime-contract.md#m1-4-model-access-and-crash-recovery)。首次只读问题与同会话重启已在独立候选 E 闭合。未覆盖实时解锁或跨应用崩溃恢复。旧候选 D 的重启失败、C 的假阳性和 helper-smoke-b 的 DOCX 失败均保留。
- M1-5 见[计数快照](../runtime-contract.md#m1-5-writer-count-snapshot)。候选 G 已修正 ODT 重开后中文计数归零。只验证了手动查询，不能声称已恢复字数统计窗口。原生标签、非空批注和实时更新留到消费层验证。
- M1-6 的[单步回执与跨格失败](../runtime-contract.md#m1-6-writer-history-result)分开判定。H 的回复与实际 Undo、Redo 一致。两版 Kit 均把重做恢复的 A1 选区延长到 B1，一次粘贴写入两格并持久化。25.8 受控对照同样失败，未改动该基线。
- M1-7 [单格选区](../runtime-contract.md#m1-7-selected-cell-travel)。保留 H 的正反向及多段双写、I 的多段双写和首个多段探针超时。J 仅在受控 Kit 路径修复，未更改 25.8 发布包。原生桌面、多重和保护选区未验收。
- M1-8 [保存点](../runtime-contract.md#m1-8-writer-typing-savepoints)。J 的撤销清空 A1，重做错误报告 clean。K 的普通连续按键不再合并进已保存动作。保留首编译错误，Modern 撤销回磁盘版本仍可能要求确认。覆盖写、删除与多人场景 DEFERRED，出现相应工作流证据时恢复。
- M1-9 [历史菜单](../runtime-contract.md#m1-9-history-input-boundary)。K 接受过期操作并丢弃刚输入的 b。L 仅验证单写者普通按键与文本粘贴边界，真实列表、迟到拒绝与文件结果一致。普通 Undo、多人、组合输入和任意异步命令没有获得新的完成语义。
- M1-10 [字数统计](../runtime-contract.md#m1-10-writer-count-consumer)。L 无入口结果，M 的实时窗口漏报，旧包打不开含批注文档。N 复用 0003，接回工具菜单与状态栏。只验收受控 en-US 配置。大文档性能、其他语言和自定义标准页 DEFERRED，恢复条件为相应产品配置或工作负载。
- M1-11 [批注绘制](../runtime-contract.md#m1-11-tiled-annotations)。N 的批注功能断言全过，实际 PNG 重叠。O 修复 twip 换算，文字分层和批注保存验证通过。DPR 2 菜单场景的页面与框同移 1 物理像素，绝对坐标检查失败。DEFERRED，若影响锚点相对位置、正文或点击则恢复。
- M1-12 [文档属性](../runtime-contract.md#m1-12-writer-document-properties)。O 菜单读取失败。P 复用既有同步写入并验证四字段，保留 false 回执却已落盘的反例。两个版本都拒绝过无空格逗号，修复后 XML、只读与仅间距变化通过。含逗号的单个原生关键字在 P 拒绝展平，DEFERRED 至可逆编辑器。
- M1-13 [导出组件](../runtime-contract.md#m1-13-writer-export-components)。P 缺少 PDF / EPUB，Q 缺少 Forms，R 补齐。75 DPI 额外不透明蒙版引发原图像数量断言失败，后续只读等待被 Qt Test 短路。保留原断言。DEFERRED 至可独立区分图像与蒙版并保留 25.8 对照的跨版本验收。
- M1-14 [导出后编辑](../runtime-contract.md#m1-14-editing-after-export)。两版回执时显示零字，正文仍有焦点。立即键入后文本、控件、字数与无障碍名称收敛。保留 25.8 测试副本缺失 libxml 的启动失败。
- M1-15 [字号](../runtime-contract.md#m1-15-writer-formatting-differential) 限定封存。0009 以真实 Writer 视图重新确认字号。保留无选区保存误判、原生状态滞后、首次构建中断与高级字符窗口失败。
- M1-16 [字号跨界](../runtime-contract.md#m1-16-writer-size-state-at-range-boundaries) T 与 S 的运行时文件一致，16 个观测点与原生值匹配。同一会话重启预期冲突曾 PARKED，在 M1-20 按未修改与未确认编辑分离。保留原故障、外部锁验证与全部断言。
- M1-17 [段落投影](../runtime-contract.md#m1-17-writer-paragraph-controls) 0010 恢复逻辑段首的物理侧状态。两版各 12 个文件符合各自存储契约。U 的 RTL 文档在 25 靠左，方向 XML 断言仍失败。
- M1-18 [显式侧对齐](../runtime-contract.md#m1-18-explicit-paragraph-alignment-across-readers) 两版读取一致。隐式 RTL 差异 PARKED，RESUME WHEN 有可保留逻辑样式且兼容旧读取器的上游契约。
- M1-19 [旧版直接方向](../runtime-contract.md#m1-19-writer-legacy-paragraph-direction) X 保留显式方向，排除改变默认值及命名样式的 W。仅限受控 Kit。
- M1-20 [重启权限](../runtime-contract.md#m1-20-restart-permission) Y 保留干净重启，显式丢弃未保存修改后原文件保持锁定，副本可编辑。页样式名称和高级字符对话框在 X 同样失败。高级字符对话框 PARKED，RESUME WHEN 能核验原生对话框回执。
- M1-21 [同轮正文](../runtime-contract.md#m1-21-writer-selection-and-history-snapshots) 撤销、重做、全选与普通文本粘贴对齐了选区回复前的正文。旧 Y 保存的重做结果正确，另保留诊断副本在文档关闭后写出失败的记录。
- M1-22 [页样式](../runtime-contract.md#m1-22-writer-page-style-status) Kit 只启用现有状态订阅，同一会话先后显示 FolioA、只读 FolioB 和默认值，原件哈希不变。
- M1-23 [编译版](../runtime-contract.md#m1-23-compiled-writer) 两档均显示合成 ODT 文字。原始空日志失败、每次 86 条绑定错误和 DPR 2 下半页未绘制均留存。
- M1-24 [应用退出与版本](../runtime-contract.md#m1-24-compiled-writer-lifetime-and-capture) 编译版退出错误已消失，DPR 2 下方页面恢复。只读文档对应的运行时名称由会话报告，关于窗口显示 LibreOfficeDev 26.8.3.1。无文档不显示缓存值。
- M1-25 [Writer character selection snapshot](../runtime-contract.md#m1-25-writer-character-selection-snapshot) 先以 `SwWrtShell::GetCurAttr` 合并 item set 输出 schema-1 只读状态；uniform/mixed/readonly/current-document 与历史/文件不变量通过，但 mixed script 的 active-script 语义在 M1-26 才修正。
- M1-26 [typed character-state consumer](../runtime-contract.md#m1-26-script-aware-typed-character-state-consumer) 已封版。0014 直接复用官方 Formatting toolbar 的 `SwBaseShell::GetTextFontCtrlState`，不再让 `QueryState` 把 mixed 压成 disabled；helper/session 只传播 typed Font/Size/Bold/Italic，并以 epoch/view/text-context/ticket、timeout、malformed result、helper loss/restart fail closed。只读可读，mixed 为 indeterminate，真实 Classic Bold 鼠标路径保留焦点。26.8 高级 Character JSDialog 仍不可用；相邻 `shadowAndOutlineFontWorkflow` 的唯一拒绝条件实证为 `jsDialogMissing=1`，不是 consumer 事务冲突。原始缺 fixture SIGSEGV、全套 formatting 超时、Clear Direct Formatting Undo 差分和该 JSDialog 失败均保留为负证据。
- M1-27 [dialog-free Character basics transaction](../runtime-contract.md#m1-27-dialog-free-character-basics-transaction) 已封版。0015 在 active scripts 上以一个 `SwWrtShell::SetAttrSet` 原子应用 Font/Size/Bold/Italic，并返回 authoritative readback；Modern 通过 document epoch、text-context generation、ticket、precondition、history delta 与 receipt fail closed。真实 mixed selection → apply → unchanged repeat → Undo/Redo → save/reopen、readonly、stale generation、helper loss/restart、Classic mouse/keyboard/focus/A11y 与 typed 13.7 pt 均通过。首次 Core 实现漏掉 document-shell readonly veto，direct test 真实观察到 readonly mutation 后修复；首次 workflow SIGSEGV、typed-size test teardown、stale-generation 测试竞态和 stage-04 failure 均作为负证据保留。

### Phase 2 Architecture Batch — M1-25 / Writer character selection snapshot — SEALED

```text
ROOT_CAUSE: The existing Writer Character action requests a native dialog. Kit 26.8 lacks the JSDialog channel required by that implementation.
HYPOTHESIS: A read-only snapshot of an existing uniform Writer selection can expose authoritative character state without opening a VCL dialog.
CURRENT_WORKAROUNDS: Legacy preparation opens a dialog, parses tab IDs and waits for callbacks. The 26.8 adapter currently rejects the request.
TARGET_PRIMITIVE: Compare one real selection's typed native character values to saved Writer content and the existing dialog contract before exposing an action.
EXPECTED_USER_VALUE: Make the existing Format > Character workflow trustworthy on 26.8 and avoid an enabled action that cannot prepare.
EXPECTED_WORKAROUND_DELETION: Remove reliance on dialog layout for the verified state subset. Leave unsupported edits unavailable.
NON_GOALS: No generic UNO bridge, fake BuildId, JSDialog ABI graft, broad command scan or assumption that a state query permits a write.
UPSTREAM_TOUCH_SURFACE: Start with the pinned candidate and native state. Only a proven exposure gap justifies a new localized Kit change.
EXPECTED_REBASE_RISK: Mixed scripts, range ambiguity and stale view selection. Preserve readonly and mixed-state refusal.
SUCCESS_CRITERIA: Verify typed values or precise unavailable state for controlled uniform, mixed, readonly and stale selections. Opening the workflow must not affect content or history.
ROLLBACK_CONDITION: Keep the unsupported path closed on context aliasing, unverifiable state or unexpected history. No production switch.
```

Evidence source `b3cad5a`: patch `1d52f418…`, patched `loktxdoc.cxx` `4099cec8…`,
`libswlo.so` `6fe1e638…`, manifest `37e5c016…`, probe `26a80478…`, input
`fbc8900f…` and report `6697c2d0…`. The private launcher used no compositor or Fcitx and
never addressed the host bus. The system XML-security SONAME drift was isolated as one same-source
relink (`libxsec_xmlsec.so` `8c5f4d4d…`) and recorded in the manifest; the immutable M1-24 runtime
was not changed.

```text
ADDED_CORE_LOC: 55
ADDED_MODERN_LOC: 0
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 candidate, policy review NOT RUN
```

### Phase 2 Architecture Batch — M1-26 / typed character-state consumer — SEALED

```text
ROOT_CAUSE: M1-25 proves authoritative native character state, but it remains a raw experimental Kit query. Modern cannot consume it with epoch/view/context ownership.
HYPOTHESIS: A bounded typed read request/result can carry schema-1 state through helper and session without exposing UNO or Writer item IDs to QML.
CURRENT_WORKAROUNDS: The 25.8 path prepares a native dialog and parses its layout. The 26.8 adapter rejects that path, so the existing action cannot safely prepare.
TARGET_PRIMITIVE: Typed CharacterState request/result with document epoch, view/context identity, mixed/unavailable values and stale/late rejection.
EXPECTED_USER_VALUE: Let the existing Character workflow show only verified current values on 26.8 while keeping unsupported edits visibly unavailable.
EXPECTED_WORKAROUND_DELETION: Delete the 26.8 dependency on native dialog preparation for the verified state subset; do not delete the 25.8 regression path yet.
NON_GOALS: No generic UNO bridge, no complete Character dialog, no guessed mutation parameters, no production promotion and no QML knowledge of Sw/Sfx identities.
UPSTREAM_TOUCH_SURFACE: Reuse patch 0013 only; no additional Core change unless typed-consumer evidence proves a missing semantic boundary.
EXPECTED_REBASE_RISK: Low in Modern transport, moderate at the localized Kit query. Mixed scripts and document switches are the main semantic risks.
SUCCESS_CRITERIA: Current uniform state reaches the product consumer; mixed/unavailable remains indeterminate; readonly is readable; stale epoch/view/context, late result and helper restart cannot publish another document's state.
ROLLBACK_CONDITION: Keep the 26.8 Character action unavailable if state aliases across documents, requires timing, mutates history/content or cannot fail closed after helper loss.
```

Evidence source `d8a9aa0`: 0014 patch `c1cc22bf…`, patched `loktxdoc.cxx`
`2b235442…`, `libswlo.so` `4d6eaa97…`, typed reader `b635719c…`, staged client
patch `e07b4a3a…` and stage-10 manifest `818102af…`. The direct Kit report is
`7253a52f…`; the clean 15-function consumer contract and Shared Core Smoke ran in
test-owned offscreen sessions with no compositor or Fcitx. The latter passed Foundation 5/5,
commands/clipboard 3/3 and Classic mouse formatting 3/3. The Character JSDialog remains
unsupported on 26.8 and is not relabelled as a consumer failure or a restored feature.

```text
ADDED_CORE_LOC: 12 (0014; 5 replaced)
ADDED_MODERN_LOC: 442 staged-client insertions (including bounded tests)
REMOVED_MODERN_WORKAROUND_LOC: 0 (legacy 25.8 path retained as historical regression oracle)
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 localized candidate; upstream policy review NOT RUN
```

### Phase 2 Architecture Batch — M1-27 / dialog-free Character basics transaction — SEALED

```text
ROOT_CAUSE: Kit 26.8 removed the JSDialog transport, so the visible Format > Character workflow cannot prepare or atomically apply even the common four values now available through M1-26.
HYPOTHESIS: One bounded Engine-owned mutation for Font/Size/Bold/Italic, correlated to one operation identity and followed by authoritative readback, can replace multiple frontend commands and produce one Writer Undo step without exposing Core identities.
CURRENT_WORKAROUNDS: The 25.8 historical path opens and parses CharacterPropertiesDialog; existing individual toolbar commands cannot by themselves prove one atomic dialog Apply or one correlated receipt on 26.8.
TARGET_PRIMITIVE: Versioned CharacterBasics target + current-state precondition + operation receipt/readback, implemented at the narrowest Writer/Kit boundary that can own one undo transaction.
EXPECTED_USER_VALUE: Restore the common visible Character workflow on the active 26.8 Engine while keeping unsupported tabs/fields explicitly unavailable.
EXPECTED_WORKAROUND_DELETION: Remove 26.8 dependence on native Character dialog layout for the four verified fields and avoid a frontend sequence of uncorrelated raw UNO mutations.
NON_GOALS: No full Character dialog parity, no JSDialog ABI restoration, no generic property bag, no QML UNO/Sw/Sfx knowledge and no production promotion.
UPSTREAM_TOUCH_SURFACE: Bounded Writer/Kit patch only if stock public APIs cannot provide atomic mutation plus receipt; no layout/filter/model rewrite.
EXPECTED_REBASE_RISK: Moderate: Writer undo grouping, script-specific font slots, mixed-selection preconditions and callback reentrancy require exact tests.
SUCCESS_CRITERIA: Controlled uniform selection applies one or more changed common fields with one correlated success receipt, exact native readback, one Undo/Redo unit, dirty/save/reopen correctness, readonly/stale/helper-loss refusal and no timing dependency.
ROLLBACK_CONDITION: Keep the Character entry unavailable on multi-step history, ambiguous target/readback, partial mutation, stale success, timing dependency or wider-than-bounded Core changes.
```

Evidence source `fbfa73c`: normalized 0015 patch `9fb3a528…`, final
`loktxdoc.cxx` `0fd42e76…`, patched LOK header `6e28268e…`, `libswlo.so`
`7d7b972e…`, typed reader `106a2126…`, Modern consumer `2b71b468…`, test overlay
`f0eb98b7…` and stage-06 manifest `4bc78789…`. Direct report
`result-direct-06/report.json` is `3bb52f14…`: one atomic apply produced exactly one Undo
item; repeating the target was `unchanged`; Undo/Redo and applied/undone save/reopen matched;
readonly returned `readonly` without content or history mutation. The related registered CTest
was 4/4 PASS and Shared Core Smoke report `shared-core-06/report.json` (`3fb7c38d…`) passed
Foundation 5/5, commands/clipboard 3/3 and Classic mouse formatting/focus 3/3. All GUI runs used
test-owned offscreen bus/XDG/HOME/profile roots, no compositor or Fcitx, never addressed the host
bus and removed every owned process. Final Character PNGs are under the stage-06
`classic-character-dialog-ui/20261221-135644-b1205de2e7/evidence/design/` root and were inspected.
Production promotion, complete Character tabs and the full M1 differential gate remain NOT RUN /
HUMAN / BLOCKED.

```text
ADDED_CORE_LOC: 266
ADDED_MODERN_LOC: 341 production + 1,159 test/staging/probe insertions
REMOVED_MODERN_WORKAROUND_LOC: 0 (the 25.8 historical dialog path remains the frozen oracle)
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1 (class C Modern-specific additive Engine API)
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 0 claimed; bounded localization/rebase review complete, upstream policy review NOT RUN
```

### Phase 2 Architecture Batch — M2-1 / manifest-bound Engine capability admission — SEALED

```text
ROOT_CAUSE: M1-25..27 proved useful additive state and transaction primitives, but the patched 26.8 unstable LOK tail is currently admitted through compile-time layout and staged-file hashes rather than one explicit versioned Engine capability contract.
HYPOTHESIS: A small manifest-bound capability identity, verified before any additive tail call, can make patched-vs-stock runtime admission deterministic and provide the executable core of Engine RFC 0.1 without a second protocol.
CURRENT_WORKAROUNDS: Each staged feature records its own patch/header/library hashes; LM_STOCK_LOK26 and LIBREOFFICEKIT_DOCUMENT_HAS prove structure but do not independently express the semantic patch-stack contract expected by the product binary.
TARGET_PRIMITIVE: Versioned Engine contract/capability identity for the existing character-state and character-transaction slice, bound to exact runtime manifest and ABI/source identities and propagated as typed admission state to the worker.
EXPECTED_USER_VALUE: Prevent a product built for Modern's 26.8 Engine from calling a stock or partially patched runtime with the same nominal LibreOffice version, while retaining the verified Character workflow.
EXPECTED_WORKAROUND_DELETION: Replace per-call implicit patch-stack assumptions with one fail-closed admission decision; keep feature-local semantic guards and receipts.
NON_GOALS: No new Writer command, no generic property bag or RPC redesign, no production promotion, no package release, no Core model/layout/filter change and no Rust host.
UPSTREAM_TOUCH_SURFACE: Prefer Modern runtime/manifest/adapter code and existing 0013..0015 metadata. Add no Core patch unless evidence proves the runtime cannot report an identity already available to the loader.
EXPECTED_REBASE_RISK: Low-to-moderate in Modern admission/packaging; high-risk only if the solution changes loaded ABI or helper lifecycle, which raises validation accordingly.
SUCCESS_CRITERIA: Exact stage-06 is admitted; stock 26.8, missing/partial capability metadata, wrong patch/header/library digest and mismatched ABI are rejected before any new tail call; legacy 25.8 historical validation remains isolated; helper restart cannot retain stale admission; tests prove the negative pairs without timing.
ROLLBACK_CONDITION: Reject the candidate design if it duplicates RuntimeManifest truth, permits nominal-version-only admission, requires frontend Core identities or broadens the Core patch stack merely to advertise metadata.
```

Evidence source `39fba0fd3159f084cf8a3da1fc91d6cace6d94ad`; prerequisite Python 3.14
staging safety fix `580b6f6c278a32093be7a1d6cb8cca957c475e19`. Clean stage-03 manifest is
`9ff880684b746d316d65fcb0ba388e5aba1eaa32dbab65bb276b77c7d7f64d48` and identity is
`4dc9c1e313e7d0f88c3173f014d6f6f0f923a02b05f4eb3546dc0aa3c7d97bac`. Worker/backend/
Foundation/Validation targets compiled. The pure Qt checker accepted only that exact runtime and
rejected all contract/capability/source/patch/header/library/header-inventory/old-stage/ABI
negative pairs before Kit load. Runtime tooling passed 25/25. No GUI or Writer semantic test ran;
M1-27 stage-06 remains the semantic oracle and Production Promotion remains HUMAN / BLOCKED.

```text
ADDED_CORE_LOC: 0
ADDED_MODERN_LOC: 109 staged production admission lines
REMOVED_MODERN_WORKAROUND_LOC: 0 (implicit admission assumptions replaced; feature guards retained)
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 0
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 0 (Modern loader/staging boundary only)
```

### Phase 2 Architecture Batch — M3-1 / dedicated Writer character-state Engine getter — SEALED

```text
ROOT_CAUSE: M1-26 made Character state authoritative and typed, but the helper still obtains it through getCommandValues(".uno:WriterCharacterState"); this leaks a private pseudo-UNO command into the Modern Engine adapter while M1-27 mutation already uses a dedicated tail.
HYPOTHESIS: A bounded versioned getWriterCharacterState tail, using the exact existing script-aware Writer state implementation and manifest admission, can remove the private command-name tunnel without changing state semantics or adding a generic API.
CURRENT_WORKAROUNDS: Core special-cases a private command string in getCommandValues; the helper knows that string, allocates raw JSON and separately checks the current view before parsing it.
TARGET_PRIMITIVE: One dedicated unstable LOK document getter returning schema-1 authoritative Character state for the current Writer view, admitted as writer.character-state v2 and consumed only by the existing typed KitCharacterState reader.
EXPECTED_USER_VALUE: Keep the visible basic Character workflow synchronized to Writer's real Latin/CJK/CTL state while making the Engine boundary explicit, testable and independent of generic command lookup.
EXPECTED_WORKAROUND_DELETION: Remove the private .uno:WriterCharacterState branch and helper command literal; retain semantic validation, font catalogue, epoch/context/ticket and mutation receipts.
NON_GOALS: No new formatting fields, no generic state/property bag, no callback framework, no JSDialog restoration, no Classic feature work, no production promotion and no protected Writer model/layout/filter change.
UPSTREAM_TOUCH_SURFACE: Bounded additive LOK/ITiledRenderable/SwXTextDocument getter plus removal of the M1-26 pseudo-command branch; exact 26.8.3.1 base only.
EXPECTED_REBASE_RISK: Low-to-moderate; the public unstable class tail and Writer state method are localized, but ABI/header identity and current-view lifetime require exact negative tests.
SUCCESS_CRITERIA: Dedicated getter returns byte-for-byte equivalent schema/value semantics for Latin, CJK, mixed, readonly and inactive/current-view cases; helper contains no private state command literal; no history/dirty/save mutation; wrong/partial runtime remains rejected; existing basic Character workflow regressions remain green.
ROLLBACK_CONDITION: Revert to the sealed M2 stage and keep M3 unshipped if the getter broadens Core knowledge, loses mixed/script state, introduces lifetime ambiguity, requires generic frontend parsing or cannot preserve existing M1-26/27 semantics deterministically.
```

Evidence source `05ef390`: patch 0016 `e32a6b2…`, stage-05 manifest `86fc3ca8…`,
identity `f90ead91…`, direct state report `35ef0591…`, direct transaction report
`6f8fb73c…` and isolated Shared Core Smoke report `ad997c6d…`. The dedicated getter
preserved the exact script-aware schema while the removed pseudo-UNO query now returns null.
Seven targeted Character/session/validation/Classic tests and all eleven Shared Core assertions
passed in test-owned environments without Fcitx or host-bus access. Initial malformed patch,
non-PIC checker link and patch-context whitespace failures remain negative evidence. Production
Promotion remains HUMAN / BLOCKED.

```text
ADDED_CORE_LOC: 109 additions / 60 deletions (net +49; existing state body moved out of the pseudo-command branch)
ADDED_MODERN_LOC: 11 staged production additions plus bounded admission/probe/staging tests
REMOVED_MODERN_WORKAROUND_LOC: 4 helper pseudo-command invocation lines and the private command literal
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 localized candidate; upstream policy review NOT RUN
```

### Phase 2 Architecture Batch — M4-1 / Character transaction-local authoritative history receipt — SEALED

```text
ROOT_CAUSE: applyWriterCharacterFormat returns status and readback, but Modern separately queries Undo/Redo counts before and after the call and reconstructs whether exactly one transaction committed across the Engine boundary.
HYPOTHESIS: Capturing Undo/Redo counts inside the same Writer Core call and SolarMutex scope, then returning them in a versioned receipt, can make this bounded transaction self-verifying and delete the cross-boundary history reconstruction.
CURRENT_WORKAROUNDS: The worker performs multiple generic UndoCount/RedoCount queries around the mutation and combines those observations with status/readback after control returns across the boundary.
TARGET_PRIMITIVE: writer.character-format-transaction v2 receipt carrying authoritative undoBefore/undoAfter/redoBefore/redoAfter from the same Core call, consumed by the existing typed transaction parser.
EXPECTED_USER_VALUE: Reject ambiguous Character mutations while preserving one-step Undo/Redo and save/reopen correctness without relying on separately sampled history state.
EXPECTED_WORKAROUND_DELETION: Remove worker critical-path history-count sampling for this Character transaction; retain epoch/context/ticket/readback and external lifecycle guards.
NON_GOALS: No generic receipt framework, physical key/Tab completion, operation nonce without an asynchronous need, new formatting fields, Classic feature work or Production Promotion.
UPSTREAM_TOUCH_SURFACE: Localized extension of the existing 0015 Core transaction method/receipt plus typed parser and manifest capability version only.
EXPECTED_REBASE_RISK: Low-to-moderate; Undo-manager counts are read inside the Writer call and receipt schema changes, without touching document model, layout or filters.
SUCCESS_CRITERIA: Applied emits exactly undoBefore to undoAfter +1 with redo reset; unchanged/readonly preserve counts; malformed or impossible receipts fail closed; repeat/Undo/Redo/save/reopen/readonly/stale/helper-restart tests remain green; worker no longer samples generic pre/post history for this transaction.
ROLLBACK_CONDITION: Reject the slice if counts cannot be captured atomically, disagree with real Undo/Redo, broaden the public API, or create false confidence for unrelated key commands.
```

Source `ca10b6e` closes this batch on the exact 26.8.3.1 Engine Base. Patch
`0017-writer-character-history-receipt.patch` is `9c8e06c1…`; the patched
`loktxdoc.cxx` is `eed7ac0b…` and `libswlo.so` is `ed6292e3…`. The admitted stage-10
manifest is `868c51ad…` and identity is `24984b34…`. Direct repeat/Undo/Redo/readonly/
save/reopen evidence passed (`5121f9a3…`); targeted CTest passed 8/8 and the exact-source
isolated Shared Core Smoke passed 11/11 (`965f013f…`) without compositor, Fcitx or host-bus
access. The first exact-source smoke used the stage root instead of `runtime/`, failed closed
before opening a document, and remains preserved beside the corrected immutable run.

```text
ADDED_CORE_LOC: 18 logical insertions plus one receipt schema replacement
ADDED_MODERN_LOC: 10 staged production insertions plus bounded parser/admission/tests
REMOVED_MODERN_WORKAROUND_LOC: 8 direct generic history sampling/guard lines from the Character mutation path
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 localized candidate; upstream policy review NOT RUN
```

### Phase 2 Architecture Batch — M5-1 / Current Writer field opaque identity snapshot — SEALED

```text
ROOT_CAUSE: The visible Update Selected Field entry is disabled because public LOK exposes neither authoritative current-field identity nor a safe way to prove that a later action still targets the same field.
HYPOTHESIS: A document-lifetime opaque identity emitted by Writer Core for the current field can distinguish same, changed and absent targets without leaking Sw/Sfx implementation details or guessing from displayed text.
CURRENT_WORKAROUNDS: Modern keeps Update Selected Field disabled; the negative preflight can only compare visible values/history after raw dispatch. Other object workflows use name, catalogue generation or geometry where their native contract permits it, but none proves current-field identity.
TARGET_PRIMITIVE: A manifest-bound read-only current Writer field snapshot with opaque document-lifetime identity, bounded field type metadata and explicit unavailable state. Field content/value is intentionally excluded.
EXPECTED_USER_VALUE: Establish the trustworthy target prerequisite for the existing Classic Update Selected Field workflow and future field properties without enabling an unsafe mutation.
EXPECTED_WORKAROUND_DELETION: Replace any proposed text/value/caret matching for this workflow with one authoritative identity; keep the existing raw command rejection until M6 supplies a correlated semantic operation.
NON_GOALS: No UpdateSelectedField mutation, generic object registry, persistent UUID in ODF, field-dialog implementation, hyperlink identity, heading catalogue, QML knowledge of Sw/Sfx types or Production Promotion.
UPSTREAM_TOUCH_SURFACE: One localized unstable Kit tail and Writer read implementation on the exact 26.8.3.1 base, plus manifest admission and direct probe; no layout/filter/document-model rewrite.
EXPECTED_REBASE_RISK: Moderate around field lifetime and Undo recreation; identity is document-lifetime only and must fail closed after deletion, Undo/Redo recreation, document switch or helper restart.
SUCCESS_CRITERIA: Same current field is stable across repeated reads and a cursor round-trip; distinct fields differ; no-field is explicit; readonly remains readable; deletion/Undo/Redo, switch/restart and malformed/old runtime cannot alias identity; reads do not alter history, dirty state or saved bytes.
ROLLBACK_CONDITION: Keep the visible action disabled and remove the slice if identity depends on address disclosure, displayed text/coordinates, survives invalid lifetime boundaries, mutates the document or requires a broad Core registry.
```

Source `458186b` seals the slice on exact upstream `861effc5289d539f15c4c18d1ba8579ffd78728b`.
Patch `0018-writer-current-field-identity.patch` is `ae612d96…`; final stage16 manifest is
`355059b1…` and identity is `f317a0f5…`. Direct report `a05945db…` validates stable same-field
reads, distinct fields, explicit no-field, cursor round-trip, readonly observation, deletion,
Undo/Redo recreation, active-document switching and process restart while preserving history and
both controlled ODT hashes. Runtime admission accepts only ABI v3 with the matching capability,
patch, source, header and library identities and rejects missing/tampered pairs.

Selected product/worker/Shared Core targets build against the final stage. Targeted CTest passed
7/7. The test-owned offscreen Shared Core Smoke passed 11/11 with report `ced1591f…` and isolation
result `3f0279f3…`; it started no compositor or Fcitx, never addressed the host bus and removed every
owned process. Full all-target build is NOT RUN on the normalized stage; the preceding semantically
identical build preserved the already-known staged-header `LOK_CALLBACK_JSDIALOG` compile gap in an
unrelated table target. Negative evidence also retains the initial ABI-slot insertion crash, two
overlay ordering/syntax failures, patch whitespace normalization, two fail-closed mistyped
`libxolo.so` identities and the first PIE checker link failure.

```text
ADDED_CORE_LOC: 124
ADDED_MODERN_LOC: 24 admission/ABI insertions in staged product overlays
REMOVED_MODERN_WORKAROUND_LOC: 0; the unsafe raw action remains rejected until M6
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 localized unstable-tail/read-snapshot candidate; upstream review NOT RUN
```

### Phase 2 Architecture Batch — M6-1 / Identity-correlated Update Selected Field — SEALED

```text
ROOT_CAUSE: The visible Classic Update Selected Field action remains disabled because a raw dispatch has neither an expected-target precondition nor authoritative operation-local result/history semantics.
HYPOTHESIS: Writer Core can validate M5's expected document-lifetime field identity and perform the existing selected-field update in one SolarMutex scope, returning a typed result that distinguishes applied, unchanged, stale, absent and readonly outcomes.
CURRENT_WORKAROUNDS: Modern rejects raw .uno:UpdateSelectedField in both session and helper. The old preflight could only compare visible value/history after dispatch and could not prove the target remained the same.
TARGET_PRIMITIVE: A manifest-bound semantic operation for the current Writer field that accepts the expected opaque identity and returns authoritative target identity, outcome, history before/after and modified-state evidence from the same Core call.
EXPECTED_USER_VALUE: Make the existing Tools > Update > Update Selected Field workflow safely usable without a dialog or target guessing.
EXPECTED_WORKAROUND_DELETION: Delete the raw command rejection only after the typed Engine/helper/session consumer proves stale, readonly, lifecycle, Undo/Redo and save/reopen boundaries; add no text/value/caret heuristic.
NON_GOALS: No generic object transaction framework, field-properties dialog, all-fields update, external-link refresh, persistent ODF UUID, generic UNO bridge, Classic redesign or Production Promotion.
UPSTREAM_TOUCH_SURFACE: Begin with bounded source/runtime preflight of the existing Writer update implementation; if viable, add one localized unstable Kit tail plus manifest capability and the minimum Modern typed consumer.
EXPECTED_REBASE_RISK: Moderate around field recreation, no-op updates, readonly/protected fields and history grouping. Identity remains document/process scoped and must fail closed across deletion, document switch or helper restart.
SUCCESS_CRITERIA: Exact target updates deterministically; stale/absent/different/readonly targets reject without mutation; applied/unchanged outcomes and history/modified receipt match ODT save/reopen; Undo/Redo is one coherent user action; helper/session lifecycle and admission fail closed; the original Classic mouse/keyboard/focus/A11y entry becomes enabled only when authoritative state permits it.
ROLLBACK_CONDITION: Keep the action disabled and remove the mutation slice if Core cannot bind validation and update atomically, if outcome requires timing/state heuristics, or if common fields cannot preserve deterministic history/save semantics.
```

Source `84d0100` seals M6-1 on exact LibreOffice 26.8.3.1 / upstream
`861effc5289d539f15c4c18d1ba8579ffd78728b`. Patch `0019` adds the unstable
`updateWriterCurrentField` tail. The call validates the expected M5 opaque identity and performs
the existing Writer reference-field update under one SolarMutex scope, then returns the actual
identity, typed outcome, history before/after and modified-state evidence. The Core-side clean
document path suppresses the update-only modified transition without suppressing a real source
edit, and the GetRef update preserves the native one-entry source-edit Undo/Redo stack.

The admitted stage is `stage-22-current-field-update-final-r5`: manifest
`63830b54d46643c0d21e2e9eaf5d27cebbf179c06a36f957cc7abb94733d5b9c`, identity
`9eb2b881c7293b82293188fd6a3ebd35dcdd40b6b807895978b9f39a2f76bd18`, ABI
`lok26-unstable-tail-v4` and capability `writer.current-field-update` v1. Core report
`1cc6d8c75acf705c8d58fa305897fc42522afd52f6fe31e290cbb98b159345cb` proves writable and
readonly fail-closed behavior. Canonical-path isolated contract, fault and Classic UI runs pass;
the UI evidence contains mouse, keyboard and readonly captures and verifies focus and accessible
enabled/disabled state. Shared Core Smoke passes 11/11 with report `2d919d0f…`. The r4 full related
suite keeps the unrelated `formulaObjectWorkflow()` failure visible while all 13 fault cases pass.

Negative evidence remains: one staging attempt used a partial tree as the pristine source and was
rejected; two manual launcher commands omitted the fixture and then used a relative cross-process
fixture path. Both failed and remain preserved. Running formal fixture setup and a canonical
absolute path closed that command-construction defect. This evidence does not erase M1 threaded
ordering failures or authorize Production Promotion.

```text
ADDED_CORE_LOC: 211
ADDED_MODERN_LOC: 461 production/admission additions, 12 production deletions
REMOVED_MODERN_WORKAROUND_LOC: 0 literal lines; the disabled product path is replaced by typed dispatch while the unsafe raw-command rejection is intentionally retained
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 localized identity-correlated operation candidate; upstream review NOT RUN
```

### Phase 2 Architecture Batch — M7-1 / Authoritative visible-page geometry snapshot — SEALED

```text
ROOT_CAUSE: Tile painting, native page-status callbacks and frontend scroll/ruler geometry are not one correlated snapshot; a viewport can show a later physical page while the status surface still reports Page 1, and historical ruler/page captures retain independent one-pixel or allocation discrepancies.
HYPOTHESIS: Writer layout can expose the active view's visible document rectangle and intersecting physical-page bounds from one SolarMutex-protected snapshot without requiring QML to infer page identity from pixels or callback order.
CURRENT_WORKAROUNDS: The product combines delayed page-number state, viewport scroll offsets, tile origins and local page/ruler allocation. These sources can describe different layout moments and cannot authoritatively name the visible physical page.
TARGET_PRIMITIVE: A manifest-bound read-only geometry snapshot containing view identity, visible rectangle in document coordinates, ordered intersecting physical page numbers/bounds and official localized page-status text; no Writer frame pointer or VCL object identity crosses the Engine boundary.
EXPECTED_USER_VALUE: Keep page status correct while scrolling and establish one trustworthy basis for page, ruler and canvas allocation before later rendering/input work.
EXPECTED_WORKAROUND_DELETION: Replace the visible-page status dependency on stale callbacks and remove local page-number inference when the typed consumer is proven; do not delete the existing tile transport in this batch.
NON_GOALS: No Rendering Transport v2, hit-testing/input rewrite, zoom redesign, generic VCL object tree, Web/Book view redesign, mobile layout or Production Promotion.
UPSTREAM_TOUCH_SURFACE: Start with pinned Writer layout/view source. If no existing supported snapshot suffices, add one localized read-only unstable Kit tail plus manifest capability and the minimum typed consumer.
EXPECTED_REBASE_RISK: Moderate around layout invalidation, partial multi-page intersections, zoom, view modes and document switches; no mutation/history risk is acceptable.
SUCCESS_CRITERIA: Controlled multi-page first/middle/last and partial-page views return the same physical pages and bounds as saved/layout evidence across scroll and zoom; document epoch, monotonic viewport request generation and exact echoed visible rectangle reject stale results; readonly, restart and document switch do not alias; the Classic page status consumes only the authoritative snapshot and representative page evidence remains warning-free.
ROLLBACK_CONDITION: Do not expose the primitive if obtaining a snapshot forces re-entrant layout, leaks unstable frame identities, remains dependent on callback timing or cannot correlate the exact document/view/request rectangle. A nonexistent Core layout-generation counter must not be fabricated.
```

Evidence source `49146fb`: exact upstream base `861effc5289d539f15c4c18d1ba8579ffd78728b`,
patch `01f9c8a1…`, manifest `ff17de64…`, staged identity `eec26dd4…`, ABI
`lok26-unstable-tail-v5` and capability `writer.visible-page-geometry` v1. Core oracle and
the typed consumer cover first/middle/partial/boundary/last pages, readonly, stale rectangle,
helper loss/restart and document switch. Targeted CTest passes 4/4 and isolated Shared Core Smoke
passes 11/11. Representative PNG `8ddd2907…` shows Page 4 content with `Page 4 of 8`. The
earlier Page-4/Page-1 mismatch remains preserved as negative evidence.

```text
ADDED_CORE_LOC: 138 additions, 2 deletions
ADDED_MODERN_LOC: 277 production/admission additions, 21 production/admission deletions
REMOVED_MODERN_WORKAROUND_LOC: 0 literal lines; stale page-status callback authority is superseded for the visible-page consumer
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 localized read-only geometry candidate; upstream review NOT RUN
```

### Phase 2 Architecture Batch — M7-2 / Visible-page-correlated ruler geometry — SEALED

```text
ROOT_CAUSE: M7-1 makes visible page identity and bounds authoritative, but the Classic vertical ruler still consumes an independently timed LOK_CALLBACK_VERTICAL_RULER_UPDATE payload and derives its page band from that callback plus local document origin.
HYPOTHESIS: Correlating the existing ruler metrics with the authoritative visible-page extent at the typed consumer boundary can remove the remaining visible-page/ruler split without adding another Core geometry primitive.
CURRENT_WORKAROUNDS: QML combines documentOriginY, callback pageOffsetMm100 and callback pageHeightMm100; the canvas and zoom helpers now use M7-1 page bounds, so these surfaces can still describe different page moments.
TARGET_PRIMITIVE: One bounded visible-page-correlated ruler projection using the M7-1 page extent for page identity/bounds and existing native ruler metrics only for margins, units and ticks; malformed or uncorrelated state fails closed.
EXPECTED_USER_VALUE: The ruler band and zero point follow the physical page actually visible on screen instead of a stale callback page while scrolling or zooming.
EXPECTED_WORKAROUND_DELETION: Remove QML authority over callback page offset/height for visible-page placement; retain the native ruler callback for official margin, unit and tick semantics.
NON_GOALS: No new Writer mutation, generic VCL object tree, hit-testing rewrite, Rendering Transport v2, horizontal-ruler redesign, Web/Book view expansion or Production Promotion.
UPSTREAM_TOUCH_SURFACE: Prefer zero additional Core changes and reuse M7-1. Additive Core work is allowed only if evidence proves a missing native ruler semantic that cannot be correlated in the typed consumer.
EXPECTED_REBASE_RISK: Low to moderate in Modern projection; risks are partial-page visibility, mixed page styles, zoom, document switch and callback invalidation. No timing wait is acceptable.
SUCCESS_CRITERIA: First/middle/last and partial-page scroll/zoom evidence shows ruler page band aligned to the M7-1 visible page extent; stale/malformed callback data cannot move the ruler to another page; readonly, document switch and helper restart remain safe; representative Classic evidence has no new QML warnings.
ROLLBACK_CONDITION: Keep the existing read-only ruler path if correlation requires guessed page numbers, fixed delays, fabricated layout generations, duplicated Core geometry or changes Writer document semantics.
```

Evidence source `841bcbb`: the diagnostic preserved a real Page-4 viewport / Page-1 ruler-callback
split. Patch `b208712b…` extends the existing snapshot to schema 2 with page-contained absolute
`printBounds`; no new Kit function-table slot was added. Clean stage-33 binds manifest `a1ad82e1…`,
identity `20b966fc…`, ABI `lok26-unstable-tail-v5` and capability
`writer.visible-page-geometry` v2. Direct oracle report `329ab64e…` covers
first/middle/boundary/last, writable/readonly and unchanged history/input. Targeted CTest passes 4/4
and isolated Shared Core Smoke passes 11/11 (`6e28e2e4…`, private DBus/KWin, `fcitx=null`). DPR1
PNG `c106eaeff…` was inspected directly: Page 4 content, `Page 4 of 8` and the vertical ruler band
agree, with zero QML warnings. The callback remains authoritative only for its ruler unit.

```text
ADDED_CORE_LOC: 11 additions, 1 deletion
ADDED_MODERN_LOC: 49 production/admission additions, 5 production/admission deletions
REMOVED_MODERN_WORKAROUND_LOC: 0 literal lines; callback page identity/extent authority is superseded while its official unit is retained
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 localized read-only print-bounds extension candidate; upstream review NOT RUN
```

## M1-1 历史检查点与尚未解除的边界

否定结论 SEALED，范围限原版执行路径，不代表 M1 DONE。实验分支相对本地 main 至 `74b22ee` 的统计（测试目录新增 5,059 行，含 README 862 行，未接入产品）：

```text
ADDED_CORE_LOC=0
ADDED_MODERN_LOC=0 (production only, 4197 probe and fixture lines separate)
REMOVED_MODERN_WORKAROUND_LOC=0
REMOVED_DUPLICATE_TEST_LOC=0
PRIVATE_ENGINE_PATCHES_ADDED=0
PRIVATE_ENGINE_PATCHES_REMOVED=0
UPSTREAMABLE_PATCHES=0
```

以下记录的「当前」和「下一步」仅适用于各自原始检查点。未解除的负证据继续有效。

历史验证摘要（至 160）：`M1 PARTIAL / BLOCKED — 155–160 showed that a URL, file hash and view number cannot carry permission across restarts. Worker rejection still allowed transient dirty. Open-time medium veto plus fresh view permission preserved first plain-text registry paste on two writable opens and withheld three locked ones. No ordering guarantee. Isolated clipboard guard withheld early intents, including on writable files. SDK view and model evidence distinguished permissions before delayed Kit status, nine fresh reopens in 151–154. Not a key receipt. Readonly counterexample: both release helpers acknowledged early Paste without a durable edit. The writable controls inserted once. All eight new reopens checked (146, 150). Both release helpers delivered delayed initial tracking status. Eight synthetic edits survived independent reopen. Four switches matched the new document through its first notification. Stock Shift+Tab reproduced wrong-target persistence without Qt or SDK. Preinit still reached no poll on release 26.8.3.1. No supported general barrier established. Early storage during edit publication lost the final input on immediate close. A bounded paste-only prefix control protected both storage kinds and admitted complete inputs (23 reopens in 137–139). Return to A1 persisted a wrong B1 edit even through Redo. The three-intent probe refused both partial stores. 42 independent reopens (133–136), including two untouched seeds. Prepopulated B1 reproduced persistent wrong placement without Qt. The SDK insertion-point control and isolated helper preserved text in a bounded table. 61 reopens in 128–132. No physical-key completion contract. Two injected contradictory replies allowed unprotected close in cfaddc8. Corrected experiment kept both unresolved and withheld dependent writes. 30 reopens including controls. No general Tab receipt. Two fixture readbacks correlated across IPC. 28 new reopens. Unproven acceptance blocked dependent storage. Conflicting negative fields were open at cfaddc8. Rapid B1 rejection lost protection after actual A1. An unresolved marker overprotected after Undo. Controlled readback kept both boundaries. No general operation receipt. Late paste erased two storage errors. Isolated session retained them. Typed storage controls refused four dependent sends. No general Tab receipt. Worker saveAs bypasses frame interception. Two dependent saves refused in the receipt experiment only. Save notification can revoke pending paste but cannot veto partial storage. Original nested-early still fails. Four copy admission controls distinguish refused input. Save before edit retained dirty in six cases. Copy-first 25 stopped at exit 3. 26 original session persisted wrong A1 via same-file Save and stopped clean. SDK direct paste returned true during notifying Save but wrote nothing. Ordered fixture retained B1. Unrelated equal paste passed a one-shot dispatch witness. Nested Paste was disabled, with FAILURE in the separate notifying probe. Both command variants delivered Paste inside Save and missed B1. Older reader shifted 26 RTL. 25 table controls reached all four faults. 89 paired structural projections agree. Direction workflow failed on both. 26 reversed explicit 25 direction on opposite paste. Both releases false clean after grouped typing across Save. Session protected close. Identical history across edits. 5 stale menu requests accepted. Earlier invalidation rejected them but a later stale snapshot still misdirected Undo. Both threaded releases wrong. 25 unipoll reached both callers, 26 neither. Original helper immediate paste wrong on 26. Insertion focus deadline also on 25 with correct files. Prior nested save/copy omitted input, diagnostic refusal only, history clean-state mismatch x3, owner-pump SIGSEGV x2. Earlier SDK same-cell reversal, prefix probe 4 saved + 2 refused, nine experimental table groups passed. Prior stock saves omitted queued input, effects 3/4, image 5/5 + 10/10, table fault 3 PASS 3 FAIL before injection incl setup/cleanup. Prior loopEdit exit 1, both threaded controls wrong on reload, 26.8 unipoll zero polls, Dev unipoll correct. Occupied A2 protected in paired probe, eight history exports checked, 23 IPC refusals (8 explicit unsupported). Earlier pairSave 5 exits 3, eventPump 7/10 mismatches, lifetime exit 78, insertion history focus FAIL. Production 25.8.3.2. Historical M0-T SEALED, local evidence PARTIAL.`

- 上述 CI 只属于远端 main 的记录。实验分支 `codex/m1-stock-lok-reproducer` 的 hosted CI、完整 M1 分波均 NOT RUN。主线保留 25.8.3.2，旧实验基底 `3faa1a8` 与本轮 overlay 均禁止打包或打开个人文件。实验分支完整 handoff BLOCKED，新增 `tests/stock-lok/` 的 42 个独立文件触发应用差异保护。静态检查通过，Git 核实相对 `33aa49c` 无其他非文档差异。保留原检查与历史应用身份。
- **DOCUMENT CORRECTNESS = HUMAN（仅投产），M1 PRODUCTION PROMOTION = BLOCKED**。原 helper 与无 Qt stock LOK 各自四次中三次写错 A1，重开仍错。插表历史焦点通知另有 FAIL。单视图空白格复核能拒绝四种干扰，重入后已写入也可能无法确认，禁止重放。两处断开均保护未保存状态。SDK 显式导航保留布尔值，但 VCL 回调内同步粘贴可越过物理 Tab。成功可写错，失败也可已写入。分轮排队的两组对照落入 B1，但省略 Tab 后独立移动到 B1 也能得到相同确认与 XML，XKeyHandler 没收到原键。见[运行时差分](../runtime-contract.md#m1-stock-differential)和本机 `.local/m1-26.8.3-differential/differential-index.json` 的 `stockOrdering`。
- 双请求实验已定位重入时第二笔越过第一笔读回、单靠保存成功掩盖第二笔拒绝、失败回调内可无提示关闭。见 `pastePair / pairSession / pairSave`。最后一组仅在空白格真实读回、两笔有序回执和一笔保存下保护成功。未证明通用 Tab 因果、跨视图或丢失回执后的恢复。旧的视图剪贴板覆盖、事件泵额外导航、取消后读取与轮询失败仍保留在同一索引。
- 新对照见 [M1 差分](../runtime-contract.md#m1-stock-differential)。预填 A2 后旧实验仍会掩盖第二笔拒绝，双回执保护了 B1 和 A2 原文。25.8 Dev 轮询超时与空回调上下文有关。26.8 使用有效上下文仍在加载前返回。两个版本的 threaded 对照均持久写错，不能据此推论 25.8 正式应用。
- 本轮 stock 直接粘贴写错 A1，三种排队输入保存后漏存，稍后副本存在。原实验 helper 也把粘贴写到 A1 开头，但按键和文本已保存，之后收到修改通知。SDK 仅验证单个后继回调内核对写入再保存。保留原三次执行被拒后的测试崩溃、字符对话框失败和表格准备失败。见[运行时差分](../runtime-contract.md#m1-stock-differential)。
- 隔离双段落保护覆盖原表格回归，两个 4×2 连续填表样本均通过。新风险是到达空白 B1 后同格的输入与粘贴仍可反序。实验核对前缀与段末光标，双回执阻止两次拒绝后的保存，但尚无按键完成凭据。见 `inputTail / tailSave / tableLong`。
- 本轮新增独立风险。原始实验会话从编辑通知同步保存，六次成功回执均漏存输入，三次还允许关闭。副本三次漏存。仅实验保护拒绝该窗口内的请求，随后独立保存正确。未证明生产 GUI 有此入口。另有三次历史清洁状态不一致，两次非契约轮询加载崩溃。见 `tailHistory / ownerPump / sessionReentry / copyPublication / replaySave`。
- RESUME WHEN：磁盘和内存压力已缓解，交换空间曾仅余 4 MiB，继续限制为串行小样本。顺序与对象寿命、缺失 JSDialog 的 15 项差分、完整分波与 PARKED 重测未闭合。仅在可验证且无 timing workaround 的契约和差分达标后提请 Human 决定投产。M2 未启动。Classic 冻结，常规复核 REVIEW_DEFERRED。
- 签名 25.8.3.2 正式包已独立核验，只用于私有临时对照。25 原表格用例通过并保留两条警告。两版的直接 threaded 输入均可漏存，原会话 25 unipoll 与 26 threaded 的立即粘贴分别写入 B1、A1。两版均可丢失插表历史后的焦点通知。见 `releaseDifferential / releaseSession / releaseFirstPoll / releaseTableHistory`。不将某次正确写入当作按键完成保证。
- 撤销对照见 [M1 差分](../runtime-contract.md#m1-stock-differential) 的 `releaseHistoryClean` 至 `historyArrival`，157 次独立重开。两版按键与扩展文本重做后仍保护关闭。5 次旧菜单请求撤销了 B1，2 次观察到新列表后旧请求被拒。编辑时失效保护只挡住旧版本，不能证明新版本内容新鲜。保留一次原生历史超时、条数与明细不一致、加载器警告和失败对照。证据仅限合成文档和会话接口，未验证 GUI 可达性。
- `nativeHistory` 至 `dispatchBoundary` 新增 124 次独立重开。两版按键跨保存点合并，重做后内容 bc 与磁盘 b 不同却报告未修改。原会话因未确认编辑仍保护普通关闭，再次显式保存后重开为 bc。保留两次严格 XML 失败、输入次序反转、直接保存对照退出 1 和原始时间线。历史列表完全相同也可能已发生编辑，禁止用于放行保存或关闭。
- `faultBaseline` 至 `directionNative` 见[差分记录](../runtime-contract.md#m1-stock-differential)。25.8 原始表格基线通过，26.8 原始 helper 仍有三项未进入故障注入。换版重开没有纠正已落盘的 A1 错写。独立的方向差分影响 25.8 原生生成的两个空段落，26.8 粘贴后方向翻转，撤销恢复，重做后重开仍翻转。单元格文字均正确。保留两个原会话测试失败及全部警告。
- `alignmentReplay` 至 `acceleratorSave`。旧断言在 26.8 三次失败。同版 PDF 的 RTL 行位置一致，25.8 读取新版文件时左移。保存时序对照保留 91 次独立 ODT 重开。一次后继回调已到 B1，粘贴还未执行。两种保存命令中均见粘贴嵌入保存且落盘和副本 B1 为空。换包两版均可写入新内容。此前纯 C 调用有正反样本，不据此估算概率。见[差分记录](../runtime-contract.md#m1-stock-differential)。
- `acceleratorGate / acceleratorStatus / acceleratorResult`，基底 `398e3ac`，独立程序源码仍为 `d81b232`。26 次独立重开。五种异常阻止保存，但未发原粘贴时，同视图另一次相同粘贴仍被误认。保存期间禁用粘贴，改用显式通知时收到粘贴失败。三组均退出 1。拒绝将这些信号用作原始按键凭据。
- `directNested` 至 `sessionAdmission`。新 [SDK 对照](../../tests/stock-lok/README.md#can-a-guarded-kit-paste-enter-during-a-notifying-save) `1cc5646` 复现提前保存时粘贴返回真但未写入。按写入读回顺序保存成功，三种干扰拒绝保存。相邻 24 例通过。真实 26 实验会话原址保存将两串写入 A1，重开仍错，关闭未拦截。25 与隔离保护对照正确。保存成功不证明编辑正确，禁止投产。
- `sessionSaveFirst / guardedSaveFirst`（98–99，基底 `c39971e`）先原址保存再粘贴或按键。两版原 helper 及 26 隔离保护共 6 例、12 次重开，首存仅 A1，后续副本有 B1，未保存保护有效。另一次 25 先存副本实验退出 3，仅首份文件，无重开。对应 26 副本先发未运行。
- `copyAdmission` 至 `modifyLines`（100–104，独立复现源码 `2983dda`）。副本等待期间拒绝粘贴和按键，完成后新输入可写。保存先开始时可撤销未执行粘贴，仍存出只有 A1 的文件。另存失败不等于编辑失败。保留原嵌套保存失败、私有总线启动失败和构建警告。只验证受控会话及 SDK，不代表产品修复。
- `frameSaveAdmission / sessionRefusal / sessionStorageAdmission`（105–107，实验基底 `1438dc2`）共 24 次重开。分发前拒绝只挡住命令，挡不住 helper 直存。实验 helper 拒绝三段粘贴后，旧会话仍报告保存成功。仅隔离的 IPC 对照保住原件并拒绝两次依赖保存，不能证明通用按键顺序。
- `copyReceiptBoundary` 至 `typedStorage`（108–112，实验 `a3b1b3b`）。两次迟到确认抹去失败提示，中止样本保留。分别核对受控拒绝、独立取证导出与 22 次重开。仅实验副本保留提示并区分同号保存和另存副本。仍依赖先确认 A1。
- `rapidStorage` 至 `rapidEffectClose`（113–118，实验 `fb39bd0`）。不等待 A1 时，拒绝 B1 后即使原生 A1 非空也可能无保护关闭。独立读回不足以修复会话。受控保留未决意图能保护关闭，显式保存后正常关闭。共 46 次重开，保留 6 次提前中止，未证明通用 Tab 完成。 119–120 的 22 次重开另证保守标记在撤销回原文时误报 dirty。仅绑定精确实验 helper 的读回对照同时满足关闭和撤销。
- `rapidReceipt` 至 `receiptHistory` 两笔空格到精确值的读回随 intent 返回。6 组依赖存储、3 组缺失或异型回执、3 组无存储拦截共 28 次重开。保留 7 次首存拒绝与构建失败。普通关闭受保护，双撤销回到空表可清脏，双重做恢复两格。仅限生成的空白表格，非物理 Tab 完成证明。
- `conflictedClose` 至 `typedHistory`。首笔已读回却漏掉 accepted 或同时回拒绝，旧实验失守两次，均在导出前退出 3。新实验按 intent 区分读回和未执行，冲突时保留未决。四项依赖保存拒绝，正常保存和撤销对照保留。30 次重开，仅限生成表格。一次沙箱未能创建私有总线，未运行该次探针。
- `occupiedLanding` 至 `occupiedSession`，两版 Tab 均在已有 B1 的开头折叠。26 原 helper 立即粘贴写错到 A1；无 Qt 的 stock 对照中空白、预填各自均有正反样本。SDK 试验在单行原文、插入点或选区改变时拒绝。实验 helper 保留原文和撤销历史，合计 61 次独立重开。未证明真实按键归属、格式未变或任意文档安全。
- `returnCell / returnUndo / returnRefusal / returnStorage`。原 26.8 确认 B1 后 Shift+Tab 紧接粘贴仍写入 B1，重做复现同一错误。实验 helper 单独拒绝第三笔时两种保存仍写出部分内容。仅在固定三笔实验 `281272f` 中，独立读回后才放行依赖保存，拒绝时保持原件和关闭保护。证据 133–136 含 42 次重开。未证明通用按键完成或任意编辑序列。
- `prefixBaseline / inlineClose / prefixProof`。第三笔发布回调里发起保存时，首件只含前两笔。保存成功回调中普通关闭使 epoch 前进，第三笔未入文件。`1a7efb8` 实验用会话发布前的编辑序号约束连续粘贴，8 组同二进制对照中提前和拒绝两类均阻止依赖存储，正常两笔、三笔放行。23 次重开含四份未改动原件。仅限新会话，不能推广到混合编辑或声称通用按键回执。
- `stockReturn / preinitLoop`（`37a9f99`）。无 Qt、无 SDK 的反向立即粘贴两次各有一对一错，观察对照两次正确。正向两个对照均错。六份落盘与重开一致。两阶段初始化 25 两个调用线程均轮询，26 均零轮询。M1 继续隔离。接下来验证已列出的跨版原生状态差分，物理按键完成和持久顺序仍为投产阻塞。
- `recordingState / Idle / Session / Switch`（142–145，源码 `736d2d3`）两版均可在首个修改前收到原生修订布尔值。原 helper 就绪后约 1.20–1.23 秒才收到，空目录可为开，保留插入修订也可为关。快速换文档首个值正确，未覆盖更晚通知。状态到达前为未知，不能据此启用生产开关。
- `recordingFirstEdit / Permission / View` 与 `permissionIntent / Observer`（146–150，`d2f46a2`）。两版首个文字可先于修订状态保存。只读文件八次在 ready 时提前开放粘贴，原 TrackChanges=false 也不能还原受保护文件中的真实记录开关。两版普通粘贴各有一次成功回执但未写入，隔离对照未发现只读内容被修改。保留启动失败 125、只读前置失败 3 及离屏拒绝用例的失败 1。
- `permissionGuard / Switch / Native / Authority`（151–154，`2c7d7cc`）。独立编译的试验副本在未知权限下拒绝粘贴，含同步通知期间。可写时也吞掉早期快捷键，不能投产。26.8 单视图 SDK 观察能较早区分权限，未收到视图状态时禁止写入。九次新进程重开，均非产品验收。保留 Qt 编译警告与探针编译失败。
- 155–160 的同路径重开、进程重启和两组不变的 Registry 客户端确认，授权只对当前打开有效。仅在 helper 处拒绝仍短暂变脏。`6b66815` 在打开时先检查介质，三次只读均未派发，两次可写首笔各落盘一次。只覆盖单视图、本地合成文档和纯文本，尚未证明 Tab 顺序。
- 下方为主线历史应用证据。本机仍缺 M0-T、Phase 1 冻结的两个 verification.json。新加载的签名包不替代当时封版环境。Dev f48bd21 仅限对照。

说明：历史 Phase 1 产品语义冻结应用 source 仍为 `464d640a4007e86604b440c15937f2b5f89df818`；`464d640a..33aa49c` 为纯测试架构重构与治理同步（生产头文件仅增 8 行零 ABI `friend struct ::lm::test::{SessionTestAccess,EngineTestAccess};` 声明），无产品行为或运行时变更。

历史 M0-T 验证记录：`.local/m0t-equivalence/verification.json`。
前一 Phase 1 冻结基线验证：`.local/classic-table-toolbar-preflight/exact/verification.json`。

### M1 原始 stock 对照契约（历史，未达到投产标准）

```text
ROOT_CAUSE:
  LibreOffice Modern remains technically pinned to the Phase 1 LibreOffice 25.8.3.2 runtime (TDF 8ca8d55c), vendored
  engine/lok25 headers (libreoffice-25.8.3.2 / f48bd21e), and 25.8-specific LOK ABI/manifest/worker assumptions.
  Phase 2 Engine RFC (M2) and Core vertical-slice work (M3–M6) must not be built on an unnecessarily stale 25.8 base.
  Step 0 compiler & upstream audits against exact stock libreoffice-26.8.3.1 (annotated tag 80b13170fbe29d19ee0a7b8f56cc4cb7fe8bfcb2,
  commit 861effc5289d539f15c4c18d1ba8579ffd78728b; no 26.8.3.2 exists; 26.8.3.1-macfix1 082986e0cae7 is macOS-only)
  confirmed hard ABI and architectural breaks: LibreOfficeKitClass 208->216 B and LibreOfficeKitDocumentClass 640->632 B
  (1cac4f1a69f0 removed sendDialogEvent at offsets 112/456, shifting setAccessibilityState 560->552,
  getA11yFocusedParagraph 568->560, and getA11yCaretPosition 576->568 by -8 B; 80c1a38018c3 removed
  setAllowChangeComments at offset 592; 3404d9946405 renamed _LibreOfficeKit{,Document} to
  LibreOfficeKit{,Document}Struct); upstream 8a91868e21ea (-6,437 LOC) deleted vcl/jsdialog/ and
  LOK_CALLBACK_JSDIALOG = 46 (plus b0e4238a4658 removed LOK_CALLBACK_COLOR_PALETTES = 65); and historical distro
  26.8.0.3 exhibited a unipoll runLoop early-return (polls=0) requiring direct live loop-probe verification on stock
  26.8.3.1.

HYPOTHESIS:
  LibreOffice Modern can migrate to exact stock LibreOffice 26.8.3.1 (commit 861effc5289d539f15c4c18d1ba8579ffd78728b;
  official TDF Linux x86_64 .deb SHA-256 e7cd3538e85818ff9dd9bb65386769fde927011242aace5a144989f4000dcabf, SDK SHA-256
  2290a2f541ab6e79827e8471ece5069198dcc8277944856fea8c96455820bd92, source tarball SHA-256
  83006a81376988d04a73eaa4dcf44f6f12774a81fd763726406a831905a9de28) with zero private LibreOffice Core semantic patches
  by replacing implicit 25.8 header/struct assumptions with vendored engine/lok26 headers, a narrow bounded
  engine/LokAdapter.h (with compile-time static_assert ABI layout proofs and fail-closed JSDialog capability guards),
  and strict RuntimeManifest 26.8.3.1 version/buildid verification, then validating behavior differentially on the
  sealed M0-T test architecture against the preserved 25.8.3.2 conformance oracle.

CURRENT_WORKAROUNDS:
  Hardcoded engine/lok25 header pin (CMakeLists.txt:9, engine/lok25/headers.json), 25.8.3.2 BuildId/version allowlist
  (engine/RuntimeManifest.{h,cpp}, scripts/runtime/runtime-tool.py, tests/FoundationTests.cpp) and 25.8.3.2 dictionary OXT pin / manifest
  delegation (engine/RuntimeConfig.cpp, engine/writer/spelling/DictionaryProfileProvisioner.cpp), and 7 raw struct _LibreOfficeKit{,Document}
  references in engine/LibreOfficeWorker.{h,cpp}; reliance on size-only LIBREOFFICEKIT_DOCUMENT_HAS (offsetof < nSize) which evaluates true
  (560 < 632) across shifted unstable slots and silently mis-dispatches to SIGSEGV; 15 JSDialog-backed Writer workflows in
  engine/LibreOfficeWorker.cpp (including 8 currently unguarded entry points: renameOnlySection, removeOnlySection, insertTableOfContents,
  editTableOfContents, sortSelection, updateParagraphIndents, updatePageColumns, updateCharacterFormat) that assume LOK_CALLBACK_JSDIALOG +
  sendDialogEvent exist; hardcoded 25.8 strings in LibreOfficeWorker.cpp:1204, qml/Main.qml:291, and UI/runtime tests.

TARGET_PRIMITIVE:
  Reproducible stock LibreOffice 26.8.3.1 Engine Base (exact upstream tag/commit, verified read-only staged TDF runtime
  & manifest in .local/staged-runtime-26.8.3.1/libreoffice, live loop-probe.cpp unipoll:compact_fonts verification,
  verbatim engine/lok26 headers + headers.json, narrow bounded engine/LokAdapter.h with static_assert ABI proofs
  [216 B / 632 B, A11y offsets 552/560/568] and fail-closed !lokSupportsJsDialog() guards on all 15 JSDialog entry
  points, updated RuntimeManifest/CMake/tooling, tracking refs libreoffice-26-8 [0a20075c...] & master [318aa2bc...])
  plus a classified 25.8.3.2-vs-26.8.3.1 differential conformance & PARKED re-probe delta report.

EXPECTED_USER_VALUE:
  Current upstream Writer fixes and maintenance on a supported exact stock 26.8.3.1 Engine Base; explicit fail-closed
  ABI/runtime safety (eliminating silent vtable mis-dispatch SIGSEGVs and headless VCL dialog hangs); clean auditable
  separation between upstream stock 26.8.3.1 behavior (including honest attribution of upstream JSDialog removal) and
  future Phase 2 Modern Engine primitives.

EXPECTED_WORKAROUND_DELETION:
  Retire hardcoded 25.8-only active product runtime/header coupling in Modern's build/manifest/LOK adapter (preserving
  25.8.3.2 in .local/staged-runtime2 & engine/lok25 strictly as historical differential conformance oracle rather than
  forced permanent dual-runtime complexity); eliminate unsafe size-only vtable-slot assumptions and raw _LibreOfficeKit*
  struct-tag leaks; close 8 unguarded JSDialog dispatch paths fail-closed; classify any 25.8-specific workarounds or
  PARKED probes resolved or changed by stock 26.8.3.1.

NON_GOALS:
  Zero private LibreOffice Core semantic patches (no re-adding JSDialog or patching sw/vcl/sfx2); no Engine API v2
  implementation; no StateSnapshot/ObjectId/Transaction redesign; no Rust Engine Host; no VCL or Rendering v2 redesign;
  no new Writer features or Classic command sweep; no opportunistic fixes for unrelated PARKED items; no altering
  upstream semantics merely to preserve 25.8 implementation accidents; no assertion weakening, dropped inventory slots,
  timeout broadening solely for PASS, or negative-evidence erasure.

UPSTREAM_TOUCH_SURFACE:
  0 private LibreOffice Core semantic patches (stock upstream libreoffice-26.8.3.1 / 861effc5289d539f15c4c18d1ba8579ffd78728b
  unchanged). All changes are confined to Modern's vendored engine/lok26 headers, bounded engine/LokAdapter.h,
  engine/RuntimeManifest & worker adapter/guards, CMake/packaging/privacy/runtime tooling, version-pin tests, and
  conformance documentation.

EXPECTED_REBASE_RISK:
  Low-to-moderate within Modern's bounded engine/runtime/test layer (CMakeLists.txt, engine/lok26/, engine/LokAdapter.h,
  engine/RuntimeManifest.*, engine/LibreOfficeWorker.{h,cpp}, scripts/runtime/, scripts/agent/check-source-privacy.py,
  tests/, docs/); zero upstream LibreOffice Core rebase risk.

SUCCESS_CRITERIA:
  (1) Exact stock 26.8.3.1 release/tag/commit, TDF .deb/SDK/source SHA-256 provenance, unpacked versionrc buildid
  (861effc5289d539f15c4c18d1ba8579ffd78728b), ldd/ELF audit, libmergedlo.so hash, LOK header hashes, and read-only
  manifest.json recorded (no floating branch or unverified system package); (2) live scripts/runtime/loop-probe.cpp
  (SAL_LOK_OPTIONS=unipoll:compact_fonts) empirically verified on stock 26.8.3.1; (3) Modern builds cleanly in
  out/m1-26.8.3 against engine/lok26 + bounded engine/LokAdapter.h with static_assert ABI proofs, strict cross-version
  RuntimeManifest rejection, and fail-closed !lokSupportsJsDialog() pre-dispatch guards across all 15 JSDialog-backed
  Writer workflows (closing all 8 unguarded entry points so stock 26.8.3.1 never opens headless VCL dialogs or hangs);
  (4) 0 private LibreOffice Core semantic patches; (5) sealed M0-T split CTest waves & machine-runnable PARKED re-probes
  (including Format > Text 4 switches UnderlineSingle/UnderlineDouble/SmallCaps/Overline, table/crash probes, SpacePara115,
  image-anchor, image-align(left), TrackChanges) executed on stock 26.8.3.1 with every difference classified honestly
  under {UNCHANGED, UPSTREAM_IMPROVED, UPSTREAM_CHANGED, UPSTREAM_REGRESSION, PREVIOUS_PARKED_NOW_FIXED, NEW_BLOCKER,
  ENVIRONMENT_BOUND} (the 15 JSDialog workflows attributed honestly as UPSTREAM_CHANGED / NEW_BLOCKER feeding M2/M6)
  and immutable evidence preserved in .local/m1-26.8.3-differential/; (6) 25.8.3.2 historical conformance baseline
  (.local/staged-runtime2, engine/lok25, .local/m0t-equivalence) preserved untouched and never relabeled as M1 evidence;
  (7) STATE/ROADMAP/runtime-contract/conformance report updated with exact 26.8.3.1 Product Base, tracking refs
  (libreoffice-26-8 & master), and all 7 mandatory post-implementation metrics (ADDED_CORE_LOC, ADDED_MODERN_LOC,
  REMOVED_MODERN_WORKAROUND_LOC, REMOVED_DUPLICATE_TEST_LOC, PRIVATE_ENGINE_PATCHES_ADDED,
  PRIVATE_ENGINE_PATCHES_REMOVED, UPSTREAMABLE_PATCHES); (8) required exact-head hosted Static quality CI PASS.

ROLLBACK_CONDITION:
  Any unattributed ABI/vtable/callback corruption or silent mis-dispatch, headless VCL dialog hang on stock 26.8.3.1,
  loop-probe unipoll failure without root-cause attribution, silent semantic regression disguised by weakened test
  assertions or dropped M0-T inventory slots, unintentional private Core semantic patch, broken GUI/Fcitx isolation
  invariant, fabricated source SHA, or failing Static quality CI halts M1 sealing and reverts or isolates the offending
  adapter change.
```

历史 M0-T 封版与治理交接的验证备注（仅适用于当时环境）

`PHASE2_M1_ACTIVE_DOCS_ROLLOVER / M0T_SEALED_BASELINE_VERIFIED_WITH_KNOWN_QUALIFICATION（Batch 0 为纯文档治理交接，application build/GUI/CTest: NOT RUN；M1 stock 26.8.3.1 运行时与差异验证尚未执行 [NOT RUN]，严禁将历史 M0-T / 25.8.3.2 证据改标为 M1 证据）。已封版 M0-T 基线完整保留：PHASE2_M0T_SEALED / VERIFIED_WITH_KNOWN_QUALIFICATION，source 33aa49c829eb1644f568b642bee9ce8d971a8f4a，.local/m0t-equivalence/verification.json SHA256 6a9fb8074a5a404658d0a1c7e65e864fb58e3aed2fd964710340564aa9dbc021；历史 Phase 1 产品语义冻结基线 464d640a4007e86604b440c15937f2b5f89df818 完整保留且 464d640a..33aa49c 仅在 DocumentSession.h/LibreOfficeEngine.h 增 8 行窄 friend struct 声明，零行为/ABI 变动；固定运行时保持 TDF 25.8.3.2 8ca8d55c，manifest SHA256 d2442f3e...，RUNTIME_CHANGE=NONE。7 项等价指标全过：(1) TEST_INVENTORY_EQUIVALENCE PASS（verify-test-inventory.py --report-sizes --strict-normal-fault：pre-split=607/607、96/96 _data、MOVED=441/SPLIT_WITH_TRACE=37/UNMOVED_BASELINE=129/INTENTIONALLY_REMOVED=0、live_slots=644、orphans=0、executables 17->44、CTests 43->124、补注册 table-sort 156.25s PASS）；(2) SEMANTIC_EQUIVALENCE PASS（0 断言削弱、0 Python oracle 删减、0 既有 QTRY 超时放宽、0 fault 泄漏进 CONTRACT）；(3) KNOWN_FAILURE_EQUIVALENCE PASS（全部历史边界原样保留，并因拆分 image-wrap 暴露既有未改断言失败 ImageTests::imageAlignWorkflow(left) @ ImageTests.cpp:1680，原样保留）；(4) RUNTIME_CHANGE NONE；(5) TEST_RUNTIME_DELTA（最大 CTest watchdog 2400s->390s 降 6.15x、launcher 2370s->360s、design-lab 1230s-><=330s、table-split >120s->74.34s PASS、table-select 120.90s->92.87s PASS）；(6) FAILURE_SCOPE_DELTA（最大单测文件 28,592 LOC->3,386 LOC 降 8.44x、0 文件 >4000 LOC、最大槽数 173->40、normal/fault 严格分离、4 轴标签 CAN_PARALLEL=84/MUST_SERIAL=40/23 域/0 misc）；(7) PARALLELISM_CHANGE（ctest -j2 21/21 CAN_PARALLEL PASS，687.12 sec*proc -> 389.87s 实墙钟 1.76x 加速，0 flake/碰撞；PURE 0.02-0.72s）。exact-HEAD 33aa49c 实测：全量 44 测试可执行文件 + libreoffice-modern + lm-lok-worker 构建 0 错 0 警告；publish-evidence.py --dry-run 由历史 BLOCKED 转为 PASS（.local/ui-evidence/33aa49c829eb-wy37_esu，DPR1 28/28 259 PNG 107.7s qmlWarnings=[] 含 1 条既有 DelegateModel::cancel；DPR2 28/28 259 PNG 148.6s qmlWarnings=[] 0 DelegateModel::cancel；16/16 selected manifest）；串行 GUI_PRIVATE smoke/runtime 7/7 PASS（146.97s）；全套静态与治理单测 15/15 PASS（含 test-validation-plan 16/16 + retrospective-json、test-handoff 91/91、test-isolated-gui-launcher 29/29、test-evidence-publisher 10/10、check-mermaid.mjs ROADMAP.md PASS）；独立 Reviewer APPROVE（0 P0/0 P1）与 Adversarial Challenger CONFIRM_CORRECT 签字。诚实保留 DevBox 环境与历史边界：Ubuntu 24.04 kwin_wayland 5.27.11 致 architecture-runtime / architecture-runtime-fault / classic-wayland-feature-ui 报 INFRA_FAILURE；缺 poppler-utils 致 writer-export-pdf-contract BLOCKED；classic-save-as-picker-ui 保留 PARKED/HUMAN；spelling-native / spelling-ui-native UNREGISTERED；architecture-native-fcitx-isolated HUMAN-GATED（LM_NATIVE_FCITX_CASE=0）；writer-export-import-fault 3 项原样 SIGSTOP-reopen 21.0-21.25s vs 既有 20000ms QTRY（2-vCPU 未放宽）；table-structure/table-delete 保持既有 120s 2-vCPU watchdog；ImageTests::imageAlignWorkflow(left) 既有失败原样保留；未声称 124 项单体整批全绿、26.8.3 迁移、Core/Engine v2/Rust 或 Human 视觉验收；ACCEPT WITH CONDITIONS，Classic/Writer PARTIAL，REVIEW_DEFERRED。历史 Phase 1 冻结基线（464d640a，.local/classic-table-toolbar-preflight/exact/verification.json SHA256 9b841892...；31f14ac3 M0b + 5d87b051 M1 + 730f3fd0 M2 + 464d640a M3：31/36 串行 CTest、11/11 非 KWin6 Core Smoke、DPR1 38/38 315 PNG、DPR2 21/21 + 7/7；远端 CI caac533 run 46789008519 & 2df5dd3 run 47506827600 均 SUCCESS）完整保留，未改写为 Phase 2 证据。M0-T 封版提交 349b4ec 远端 Static quality CI 47644949210（https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/47644949210，job tracked-evidence 146067621527）与 exact-HEAD cb42a3a 远端 Static quality CI 47645068792（https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/47645068792，job tracked-evidence 146068000035）均已达 SUCCESS（含 verify-test-inventory.py --strict-normal-fault 与 Actual Mermaid syntax）。`

### Phase 2 Architecture Batch — M0-T Test Architecture Refactor（DONE / SEALED，commits `538c6ec..33aa49c`）

```text
ROOT_CAUSE:
  Test-monolith bottleneck at Phase 1 freeze (DesignLabTests.cpp 28,592 LOC / 170 slots / 1230s watchdog;
  FormattingTests.cpp 16,383 LOC / 173 slots / 2400s watchdog; LogicHardeningTests.cpp 6,315 LOC / 74 slots / 300s;
  overgrown/fault-conflated ValidationTests.cpp 4,455 LOC, TableTests.cpp 4,077 LOC, FoundationTests.cpp 3,267 LOC;
  root CMakeLists.txt carrying 84% test boilerplate; normal-vs-fault conflation; shared mutable .local/design-lab &
  .local/integration-v2 paths; blocked publish-evidence.py due to unrelated PARKED/Wayland slots in DesignLabTests).

HYPOTHESIS:
  Freezing a machine-readable pre-split inventory oracle and decomposing the monoliths along
  Domain × Evidence Layer × Execution Environment with strict normal-vs-fault separation, lean generic support libs,
  test-local CMake with fail-closed 4-axis labels, and suite-owned immutable evidence roots will sharply shrink
  cognitive, failure, and rerun scope while preserving 100% validation strength and honest known qualifications.

CURRENT_WORKAROUNDS:
  1230s–2400s aggregate watchdogs; ad-hoc slot-list CLI invocations; inline SIGSTOP/SIGKILL tails inside normal tests;
  shared mutable evidence directories; missing per-slot UI reset in DesignLabTests; friend-class sprawl across headers;
  hardcoded monolith CTest lists in Python safety/planning/handoff scripts.

TARGET_PRIMITIVE:
  Frozen oracle (tests/inventory/{pre-split-inventory,migration-map}.json + scripts/test/verify-test-inventory.py);
  lean tests/support/{FixturePaths,WorkerSessionHarness,FaultInjection,ClassicUiHarness,SessionTestAccess};
  suite-owned immutable --suite-name evidence roots in scripts/test/run-isolated-gui-tests.py;
  test-local tests/CMakeLists.txt + tests/cmake/{LmTestHelpers,CoreSuites,WriterSuites,UiSuites}.cmake with fail-closed
  4-axis labels; 44 domain/UI executables & 124 normal/fault-separated CTest shards.

EXPECTED_USER_VALUE:
  Fast, localized, repeatable regression detection and unblocked visual evidence publishing before Phase 2 M1
  (stock LibreOffice 26.8.3 migration), preventing silent Writer semantic regressions during Engine modernization.

EXPECTED_WORKAROUND_DELETION:
  Retired DesignLabTests.cpp, FormattingTests.cpp, LogicHardeningTests.cpp, RenderHardeningTests.cpp, TableTests.cpp;
  eliminated 1230s–2400s monolith watchdogs (now <=390s CTest / <=360s launcher); eliminated shared mutable evidence
  collisions; replaced multi-suite friend sprawl with narrow SessionTestAccess/EngineTestAccess bridge; unblocked
  publish-evidence.py --dry-run via clean classic-shell-chrome-ui-tests (16/16 selected captures, 0 skips, 0 failures).

NON_GOALS:
  No LibreOffice 26.8.3 upgrade, no runtime change (pinned TDF 25.8.3.2 8ca8d55c retained), no LibreOffice Core edits,
  no Engine API v2, no Rust Engine Host, no rendering redesign, no Writer semantic/feature changes, no fixing unrelated
  PARKED items, no assertion weakening, no timeout widening solely for PASS, no negative-evidence deletion.

UPSTREAM_TOUCH_SURFACE:
  Zero upstream LibreOffice Core touch surface. Production headers received only 8 zero-ABI friend-struct lines
  (document/DocumentSession.h +4, engine/LibreOfficeEngine.h +4).

EXPECTED_REBASE_RISK:
  Very low (scoped strictly to tests/, CMakeLists.txt, scripts/{test,agent,ui}/, scripts/run-design-lab.sh, CI & docs).

SUCCESS_CRITERIA:
  100% inventory equivalence (607/607 slots + 96/96 _data mapped, 0 orphans), 0 test files >4,000 LOC (max 3,386 LOC),
  strict normal-vs-fault separation, fail-closed 4-axis labels & isolation locks, suite-owned immutable evidence roots,
  all 7 equivalence metrics proved, Reviewer APPROVE + Challenger CONFIRM_CORRECT, exact-head Static quality CI green,
  and clean STOP before M1. (ALL MET at 33aa49c829eb1644f568b642bee9ce8d971a8f4a.)

ROLLBACK_CONDITION:
  Any unexplained test disappearance, weakened assertion, product semantic drift, broken GUI/Fcitx isolation invariant,
  or failing Static quality CI gate halts advancement and rolls back the offending slice. (NONE TRIGGERED.)
```

| Equivalence Metric | Result | Machine-Verifiable Evidence (`33aa49c` / `.local/m0t-equivalence/verification.json`) |
| --- | --- | --- |
| `TEST_INVENTORY_EQUIVALENCE` | **PASS** | `607/607` pre-split slots + `96/96` `_data` mapped (`MOVED=441`, `SPLIT_WITH_TRACE=37`, `UNMOVED_BASELINE=129`, `INTENTIONALLY_REMOVED=0`), `644` live slots, `0` orphans, `17 -> 44` executables, `43 -> 124` CTests, previously unregistered `sortSelectionWorkflow` registered as `table-sort` (`156.25s` PASS) |
| `SEMANTIC_EQUIVALENCE` | **PASS** | `0` behavioral/runtime/ABI diffs (`DocumentSession.h` +4, `LibreOfficeEngine.h` +4 narrow friend struct only); `0` dropped assertions, `0` dropped `verify_*.py` oracles, `0` broadened existing `QTRY_*_WITH_TIMEOUT`, `0` fault leaks in `CONTRACT` shards |
| `KNOWN_FAILURE_EQUIVALENCE` | **PASS** | All Phase 1 boundaries preserved (`kwin 5.27.11`, missing `poppler-utils`, `PARKED/HUMAN` `classic-save-as-picker-ui`, `UNREGISTERED` native spelling, `LM_NATIVE_FCITX_CASE=0`, TDF en-US CJK/CTL, `table-structure`/`table-delete` 120s 2-vCPU, `writer-export-import-fault` 20s 2-vCPU `SIGSTOP`-reopen, DPR1 `DelegateModel::cancel`); exposed pre-existing unmodified `ImageTests::imageAlignWorkflow(left)` failure at `ImageTests.cpp:1680` preserved verbatim |
| `RUNTIME_CHANGE` | **NONE** | Stays on pinned TDF LibreOffice 25.8.3.2 (`8ca8d55c`, `LM_RUNTIME_REQUIRE_MANIFEST=1`); zero 26.8.3 / Core / Engine API v2 / Rust changes |
| `TEST_RUNTIME_DELTA` | **6.15× watchdog drop** | Max CTest watchdog `2,400s -> 390s` (launcher `2,370s -> 360s`; `design-lab` `1,230s -> <=330s`); `table-split` `>120s -> 74.34s` PASS; `table-select` `120.90s -> 92.87s` PASS; `image-wrap` `>270s -> 6 shards (79.5s–160.4s)`; `publish-evidence.py --dry-run` `BLOCKED -> PASS` (`16/16` selected captures, DPR1 `107.7s` / DPR2 `148.6s`) |
| `FAILURE_SCOPE_DELTA` | **8.44× file-size drop** | Max test `.cpp` `28,592 LOC -> 3,386 LOC` (`0/44` files `>4,000 LOC`); max slots/file `173 -> 40` (`4.33×`); strict `CONTRACT` vs `FAULT` isolation; `23` domains, `0` `misc` buckets; immutable `--suite-name` evidence roots |
| `PARALLELISM_CHANGE` | **1.76× measured speedup** | `ctest -j2` `21/21` `CAN_PARALLEL` PASS on 2-vCPU DevBox (`687.12 sec*proc -> 389.87s` wall-clock, `0` flakes, `0` collisions; `PURE` unit shards `0.02s–0.72s`); `GUI_PRIVATE` / `NATIVE_IME_PRIVATE` conservatively retain `MUST_SERIAL` + `PROCESSORS 4` + `RESOURCE_LOCK lm_wayland_session` |

前一列表结构验证：`.local/classic-list-structure-preflight/exact-r2/verification.json`（迁移前旧机历史记录，本环境 NOT LOCALLY AVAILABLE）。
前一对齐验证：`.local/classic-image-align-preflight/exact-r3/verification.json`。
前一排序验证：`.local/classic-image-arrange-preflight/exact/verification.json`。
前一自动更正验证：`.local/classic-online-autoformat-preflight/exact/verification.json`。
前一拒绝但保留记录验证：`.local/classic-reinstate-tracked-change-preflight/exact/verification.json`。
前一阴影轮廓字验证：`.local/classic-text-shadow-outline-preflight/exact/verification.json`。
前一拆分表格验证：`.local/classic-table-split-preflight/exact/verification.json`。
前一扩展大小写验证：`.local/classic-text-case-extended-preflight/exact/verification.json`。
前一批注导航验证：`.local/classic-navigator-comments-preflight/exact-v2/verification.json`。
前一选区正则验证：`.local/classic-regexp-scoped-preflight/exact-v2/verification.json`。
前一正则替换验证：`.local/classic-regexp-replace-preflight/exact-remediation-v2/verification.json`。
前一正则查找验证：`.local/classic-regexp-find-preflight/exact-regexp-fix/verification.json`。
前一导出后查看验证：`.local/pdf-view-after-export-visible-preflight/exact-viewer/verification.json`。
前一图像分辨率验证：`.local/pdf-image-resolution-visible-preflight/exact-resolution/verification.json`。
前一 JPEG 质量验证：`.local/pdf-jpeg-quality-visible-preflight/exact-quality/verification.json`。
前一 Word 副本验证：`.local/save-copy-docx-visible-preflight/exact-docx/verification.json`。
前一 PDF 图像验证：`.local/pdf-lossless-visible-preflight/exact-lossless/verification.json`。
前一文档属性验证：`.local/document-metadata-title-visible-preflight/exact-metadata/verification.json`。
前一表格对齐验证：`.local/table-horizontal-alignment-visible-preflight/exact-alignment/verification.json`。
前一列宽验证：`.local/table-columns-visible-preflight/exact-columns/verification.json`。
前一制表位删除验证：`.local/paragraph-tab-delete-preflight/exact-delete/verification.json`。
前一绝对行距验证：`.local/paragraph-absolute-spacing-preflight/exact-layout/verification.json`。
前一表格几何验证：`.local/table-layout-visible-preflight/exact-fixed-focus/verification.json`。
前一比例行距与 Character 键盘验证：`.local/paragraph-proportional-preflight/character-focus/exact/verification.json`。
前一制表位验证：`.local/paragraph-tabs-refresh/exact-product/verification.json`。
前一 Properties 行距登记：`.local/classic-writer-table-ux/sidebar-line-spacing-reference/exact-layout/verification.json`。
前一 Character 自定义字号：`.local/classic-writer-table-ux/character-custom-size-preflight/font-tab-exact/verification.json`。
前一 Character Alt+C 验收：`.local/classic-writer-table-ux/character-shortcut-reference/exact/verification.json`。
级联菜单鼠标验收：`.local/classic-writer-table-ux/root-format-menu-timing/exact/verification.json`。
选择模式选中标记验收：`.local/classic-writer-table-ux/selection-mode-checked-focus/exact/verification.json`。
选择模式键盘、遮挡和字符对话框重开：`.local/classic-writer-table-ux/selection-mode-tooltip/exact/verification.json`。
前一 Writer 工具栏焦点保存验证：`.local/classic-writer-table-ux/save-pane-preflight/exact-all/verification.json`。
状态栏和选择模式：`.local/classic-writer-table-ux/status-selection-mode/exact/verification.json`。
仅选区不检查拼写：`.local/classic-writer-table-ux/no-spelling-preflight/exact-keyboard/verification.json`。
800 px 书本视图：`.local/classic-writer-table-ux/book-layout-matched/verification.json`。
状态栏语言菜单：`.local/classic-writer-table-ux/status-language/verification.json`。
800 px 页视图：`.local/classic-writer-table-ux/status-view-layout/verification.json`。
不检查拼写原生预检：`.local/classic-writer-table-ux/no-spelling-preflight/verification.json`。
直接 PDF 导出本地化和选择器对照：`.local/classic-writer-table-ux/pdf-picker/verification.json`。
格内坐标及可写、只读状态栏：`.local/classic-writer-table-ux/status-object-info/verification.json`。
格内表格栏持续显示：`.local/classic-writer-table-ux/search-export/dock-state-followup/verification.json`。
查找、替换、直接导出及完整授权注册门禁：`.local/classic-writer-table-ux/search-export/caret-final/verification.json`。
保留首版未匹配后无法重查、首次 Ctrl+Home 底栏消失的误判、前后图及 Save As 负证据。
800 px 表格底栏首版接入：`.local/classic-writer-table-ux/candidate/verification.json`。
前一界面语言验证：`.local/classic-ui-language-options/final/verification.json`。
起始中心打开失败与重试验证：`.local/start-center-open-recovery/loader-ready/verification.json`。
拖入、编辑保存重开和上一份较广门禁：`.local/start-center-file-drop-draft/exact-aee288f/verification.json`。
本地起始中心批次记录（PARTIAL）：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-start-actions-dc7373e/checkpoint.json`。
本地起始中心键盘验证（含负证据）：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-start-mnemonic/checkpoint.json`。
固定版缺省卡片实拍与资源哈希：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/native-recent-fallback-owned/reference.json`。
卡片与文件名专项及历史失败证据：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-recent-card-caption/checkpoint.json`。
入口图标、窄桌面实拍对照、私有运行清理凭据及本次组合失败：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-start-launchers-80fb831/checkpoint.json`。
窄窗口修复、两种私有生产尺寸、DPR 与初始失败、销毁计数器证据：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-start-center-responsive-6432031/checkpoint.json`。
组合收尾修复、格式选择器回归和生产往返证据：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-start-center-font-restore-03cb64f/checkpoint.json`。
注册续跑保留同目录 `registered-dpr1*.log` 和失败栈。分段回收 37 个唯一注册名，原 Design Lab 有测试崩溃。
`.local/start-center-registered-fix-draft/` 中的完整复测有 254 通过、3 失败，另有 1 项由独立私有 Wayland 全屏注册验证。两个新增失败分别是共享临时文件和错用起始中心像素，现由 `d88137d`、`b0057e6` 修正并通过两档专项。保留已知 Save As 预选失败和 Qt 委托警告。
拖入、真实编辑重开及临时编译边界在 `.local/start-center-file-drop-draft/`。保留 offscreen 选择器遮挡后的失败和实际 Wayland 基线拒绝。
起始页最近记录移除的前一 Feature gate：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-recent-remove-773e905/verification.json`。
800 px 关闭返回起始页的前一 Feature gate：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-start-center-6b7714e/verification.json`。
只读 Formatting 前一 Feature gate：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-readonly-format-5ae4f4f/verification.json`。
窄窗折叠侧栏前一 Feature gate：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-rail-cff7303/verification.json`。
窄窗 Styles 前一 Feature gate：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-styles-0e5d76a/verification.json`。
窄窗竖向滚动前一 Feature gate：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-vertical-6efd6e3/verification.json`。
子菜单关闭前一 Feature gate：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-escape-1356203/verification.json`。
窄窗横向滚动前一 Feature gate：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-scrollbar-f63ac98/verification.json`。
窄窗水平标尺前一 Feature gate：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/exact-17b2121/verification.json`。
窄窗 Sidebar 入口前一 Feature gate：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/exact-96dcbdd/verification.json`。
桌面 Sidebar 边缘手势前一 Feature gate：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/exact-e3a4fd0/verification.json`。
窄窗口查找反馈前一 Feature gate：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/exact-c977ea2/verification.json`。
重音查找及替换前一强门禁：`.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/exact-0348076/verification.json`。
查找底栏显隐的前一 Feature gate：`.local/word-count-live-product-lR192QOy/next-find-toolbar/exact-60c181f/verification.json`。
Word Count 前一强门禁：`.local/word-count-live-product-lR192QOy/exact-90974bc/verification.json`。
表格底栏两个对话框的前一强门禁：`.local/classic-table-toolbar-reference-UmSwViUY/exact-3e81a4d/verification.json`。
表格显隐前一强门禁：`.local/classic-table-toolbar-reference-UmSwViUY/exact-ff5a00e/verification.json`。
表格上下文底栏前一强门禁：`.local/classic-table-toolbar-reference-UmSwViUY/exact-3e51374/verification.json`。
选区查找的前一强门禁：`.local/classic-search-dialog-h1jvfdnu/selection-scope-preflight/scoped-find-all-draft/exact-83c0182/verification.json`。
选区限量替换的前一强门禁：`.local/classic-search-dialog-h1jvfdnu/selection-scope-preflight/exact-6e80af7/verification.json`。
对话框拖动验证：`.local/classic-search-dialog-h1jvfdnu/exact-f1053c9/verification.json`。
非模态正文编辑验证：`.local/classic-search-dialog-h1jvfdnu/exact-2983ec6/verification.json`。
全字匹配和上一强门禁：`.local/classic-search-dialog-h1jvfdnu/exact-40aa622/fixture-repaired/verification.json`。
查找对话框导航前一验证：`.local/classic-search-dialog-h1jvfdnu/exact-286ec1a/verification.json`。
上一完整门禁记录：`.local/classic-properties-options-ilCpCV/custom-size-repair/size-a11y-candidate/exact-92344e2/verification.json`。
关闭、侧栏、重开焦点和自定义字号的前一验证在 `.local/classic-properties-options-ilCpCV/exact-46e957d/verification.json`。
上一完整应用验证保留在 `.local/classic-image-paste-special-preflight/exact-1d00e2f/verification.json`。
混合选区复制的同源码生产对照见 `.local/classic-image-paste-special-preflight/mixed-selection-mxoFaz/verification.json`。
位图选择的独立验证仍在 `.local/classic-image-paste-special-preflight/exact-d86f8e1/verification.json`。
图片 Cut 的独立验证仍在 `.local/classic-selected-image-context-preflight/cut-preflight/exact-371aea6/verification.json`。
PNG Paste 的独立验证仍在 `.local/classic-selected-image-context-preflight/exact-9dea3c5/verification.json`。
上一图片 Copy 验证仍在 `.local/classic-selected-image-context-preflight/exact-668359d/verification.json`。
JPEG 插入上一完整验证保留在 `.local/classic-jpeg-insert-preflight/exact-9d18085/verification.json`。Classic 样式包保留在
`.local/classic-style-pack-foundation/verification.json`。起始工作区闭环保留在
`.local/styles-splitter-content/last-close-ready-work/verification.json`。
前一强门禁 `.local/styles-splitter-content/close-keyboard-strong-85737e5/verification.json` 保留 36/37、
已知 Save As picker、早读菜单项的失败和修复。
父目录 `.local/styles-splitter-content/` 的 `standard-open-down-verification.json` 保留 Standard Open 与最近文档证据。
同目录 `formatting-arrows-verification.json` 保留 Formatting 方向键与字号光标边界证据。
同目录 `formatting-escape-verification.json` 保留 Tab、取消、键盘保存重开及原样式测试销毁警告的证据。
同目录 `short-properties-verification.json` 保留短窗口滚动、Tab 焦点和原版对照。
同目录 `toolbar-keyboard-verification.json` 保留 Standard 键盘与真实 Open 取消证据。
同目录 `properties-style-verification.json` 保留侧栏 Style 与 ODF 保存重开证据。
同目录 `escape-verification.json` 保留正文 Esc 和真实编辑保护验证。
同目录 `f10-verification.json` 保留生产菜单键盘和文件选择器证据。
同目录 `f6-pane-focus-verification.json` 保留 F6／Shift+F6 与 Ctrl+F6 验证。
同目录 `floating-navigator-verification.json` 保留原 F5 与双窗口验证。
Ctrl+F5 与菜单提前验证保留在同目录 `sidebar-shortcut-verification.json`。
同目录 `verification.json` 保留 `de19fdb` 的分隔器下限验证，`official-navigator-routes` 保留原生入口对照。
此前 Compact 按钮记录保留在 `.local/classic-vertical-ruler-preflight/styles-reveal/styles-compact-controls-verification.json`。
本地化和禁用态验证保留在同目录 `styles-actions-palette-verification.json`。
菜单首个闭环仍在同目录 `styles-actions-verification.json`，含只读生产验证。
F11 的独立记录保留在同目录 `f11-verification.json`。
侧栏定位和隔离器前一证据保留在同目录 `verification.json`。
此前的侧栏宽度注册回归：`.local/classic-vertical-ruler-preflight/sidebar-resize-exact-4d0a575/verification.json`。
前两项 viewport 验证仍在 `.local/classic-vertical-ruler-preflight/` 下的
`horizontal-ruler-physical-exact-abdd3f6/verification.json` 与 `scrollbar-allocation-harness-6b3059a/verification.json`。
此前行距和 Pass 1 精确记录在 `.local/classic-vertical-ruler-preflight/`，分别为
`paragraph-tools-strong-verification.json` 和 `classic-shell-pass-accepted-verification.json`。同目录
`classic-font-and-scroll-verification.json`、`canvas-alpha-verification.json` 与 `pass1-verification.json` 保留页外透明、同尺寸参考、短菜单状态、
字号/Undo、主题与前一完整回归。
此前页码入口的证据仍在同目录 `page-number-status-verification.json`。同目录
`word-count-status-verification.json` 保留字数与早读负证据，`quit-accelerator-verification.json`
与 `file-menu-focus-verification.json` 保留完整注册门禁、原始可写
runtime、只读复测、真实菜单与保存证据。上一版垂直标尺 `4b6889d` 和 test-only `4b88440`
的完整记录仍在同目录 `verification.json`。
启动焦点 `145f55e`、test-only `e41a7ed` 的历史验证仍在 `.local/classic-file-startup-focus-candidate/verification.json`。
ODT `d456421` 与 PDF `f8cc2ca` 的独立历史证据分别在 `.local/classic-odt-import-safety-candidate/verification.json`
和 `.local/classic-pdf-range-candidate/verification.json`。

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

### Phase 1 历史剩余审计（不参与 Phase 2 排序）

- **M3 Post-M1/M2 约 90% 成熟度剩余审计（`2026-12-02`，source `464d640a`）**：全量核对 `docs/ui/official-command-inventory.csv` 全部 `1,098` 行（`358` active / `264` structural / `476` not-implemented；`366` 唯一 `default_visible=True` not-implemented UNO 100% 划分为：`29` QML/C++ 适配器或他面已生效 + `2` 已在 `Table Properties...` 生效 + `85` `PARKED`/`LEGACY`/DrawShell 排除 + `250` 未停放余量，其中 **`0`** 项 P1 常见可见 Writer 缺口、`2` 项低增益重复入口、`44` 项次级/高 LOK 阻塞风险扩展、`204` 项 [`81.6%`] 专科/绘图/表单/非 Writer/外部能力）与 `docs/ui/command-coverage.csv` 全部 `209` 行（`11` YES + `150` bounded v1 + `45` `PARKED`/NO + `3` `LEGACY`，`0` 项未停放非遗产空白行）。按 2026-11-17 Human 方向，不机械扫边缘命令，转入约 90% 成熟度集中复核与私有 KWin `--gui-only` 全流程 source-blind 黑盒 UX 复走查（`docs/ui/human-like-ux-review.md`）；`ACCEPT WITH CONDITIONS`、Classic/Writer `PARTIAL`、`REVIEW_DEFERRED` 及全部既有 `PARKED`/Human 边界保持不变。
- **M2（`730f3fd0c0ed4167d87d4391c5685dc65cbdfe2f`）`Table > Size > Distribute Rows Evenly` Bounded v1 + Step-a `PARKED`（`TABLE-024`/`TABLE-025`）+ M3 `table-select` watchdog 校准（`464d640a4007e86604b440c15937f2b5f89df818`）**：在 `menubar.xml /.uno:TableMenu/.uno:TableAutoFitMenu` order 3 与 Command Palette 启用 `writer.tableDistributeRows`（`.uno:DistributeRows`），抽取领域所有者 `TableDistributeRows{Actions,WorkerState,SessionState}`，实现多行单层表选区追踪（含 `S11` 单左键指针守卫、跨维度与 `clearSelectionTracking()` 防线；`S08b` 行首 `Home` 保守清锚）与 Challenge-1 `UndoCount +1 && RedoCount == 0 && receiptSuccess && validUndoBefore (< INT_MAX)` 门禁，双层拦截 raw `.uno:DistributeRows`/`.uno:DistributeColumns`/`.uno:MergeTable`，`.uno:OptimizeTable` 保持未接通禁用。20 例 Step-a unipoll 实测（`.local/classic-table-toolbar-preflight/preflight-evidence.json`，SHA256 `e1f990d5ad259351459592f8a95354b13dfc14d6d8aa39a0a864c05e11f4fa8c`）确认 `.uno:DistributeRows` 8/8 PASS（0.0-twip Undo/Redo/重开 ODF 精度），并证实 `.uno:DistributeColumns`（`TABLE-024`：`DC-P2` 单列伪 `SwUndoAttrTable` + `1.01`-twip Undo 列宽漂移 + `DC-P3c` 相对宽改写）与 `.uno:MergeTable`（`TABLE-025`：`MT-P4` 三表同步 VCL `SwMergeTableDlg` 挂死 248 `pollCb` `rc=124` + `MT-P1/P2` `success=false` 与 Undo 伪表头污染）均为 **`PARKED`**。M3 验证（`.local/classic-table-toolbar-preflight/exact/verification.json`，SHA256 `9b84189260912bf29d1f4cd78fe901ac5e01fb62041a007af630bffea8f51e01`，source `464d640a`）：36 项串行 `-j1` CTest 中 31/36 PASS（含校准后 `table-select` 6/6 `120.90s`、`table-distribute-rows` 4/4、`table-toolbar-ui` 7/7、`table-toolbar-gui-only` 4/4、`writer-domain-state` 26/26、`design-safety` 17/17、Batch 1 13/13），5 项既有旧预算套件（`table-structure`/`table-delete`/`table-split` 120s、`image-wrap`/`logic-hardening` 270s）在 2-vCPU DevBox 触达 watchdog（`exit 124`，0 断言失败，原样保留）；组件级非 KWin6 Core Smoke 11/11 PASS；声明序 DPR1 20 槽 38/38 PASS（保留 1 条已知 `DelegateModel::cancel` 与未排序 CLI 负例 `20261202-010804`）、DPR2 9 槽 21/21 PASS、DPR2 `table-toolbar-tests` 7/7 PASS；诚实保留 Ubuntu 24.04 `kwin 5.27.11` `architecture-runtime`/`run-core-smoke.py` `INFRA_FAILURE`、校准前 `table-select` 120s 超时（`20261201-213827`/`221223`）、编译 smoke 既有 `86` 条 teardown `TypeError`、`spelling-native`/`spelling-ui-native` UNREGISTERED、`architecture-native-fcitx-isolated` NOT RUN（`LM_NATIVE_FCITX_CASE=0`）与旧机 `.local/` `NOT LOCALLY AVAILABLE`。
- **M1（`5d87b0514eaae0f82859f167d335d73597c8d6c5`，39 文件）上下文底部 Table 工具栏接入 & M0b（`31f14ac3f25cba12294b02694b445f588476f041`，10 文件）双 25.8.3.2 运行时兼容**：M1 将 `tableDockCommands` 扩展为 17 项（接入 `TABLE-020` Caption、`SORT-002` Sort 及严格 action-only `TABLE-012` `CellVertTop`/`Center`/`Bottom` 零伪造勾选态、`Main.qml` 模态守卫、10 张新 Colibre SVG 致 `classic-table-icon-sources.json` 达 34 项、188 行字节一致 RFC 8259 raw-UNO/JSON 守卫与聚焦 `tests/TableToolbarTests.cpp`，Iter 5 5/5 PASS）；M0b 同时验证签名 TDF `8ca8d55c`（`libmergedlo.so`）与历史 Dev `f48bd21e`（`libsofficeapp.so`）并加固核心库/根目录清单符号链接、多跳 ELF 审计与 FIFO fail-closed（`test-runtime-tool.py` 25/25、`runtimeDualBuildContract` PASS，Iter 4 5/5 PASS；`.local/staged-runtime2/libreoffice` `14,160` 文件、`198` ELF、`5` 未解析可选系统依赖、`versionrc` 字节一致）。
- **Iteration 8 Step a（`Format > Text` 剩余 4 项字符开关，2026-11-30，`PARKED`）**：对 `menubar.xml /.uno:FormatMenu/.uno:FormatTextMenu` 的 `.uno:UnderlineSingle`（`[2]`）、`.uno:UnderlineDouble`（`[3]`）、`.uno:Overline`（`[5]`）与 `.uno:SmallCaps`（`[24]`，`textobjectbar.xml [18, 29]` 默认 `visible: false`）执行固定 25.8.3.2 源码（`init.cxx:3909-3969`、`unoctitm.cxx:1177-1482`、`svx.sdi:8967-9002`）与 `.local/staged-runtime2/libreoffice`（`LibreOfficeDev 25.8.3.2.0`，`BuildId: f48bd21eb74b0791477f054da186b072e103d642`，`SAL_LOK_OPTIONS=compact_fonts`）受控 `lok_init_2` 只读实证探针。4 项在无参数 `nullptr` 下均通过 ON/OFF 切换、词内光标、混合选区收敛、Undo/Redo（`1/1 -> 2/0`）、`LoadReadonly=true` 拒绝（`success: false`）、`win=0, jsdlg=0, err=0` 及 ODF `<style:text-properties>` 校验（含 bare `nullptr` `.uno:Overline` 经 `svx.sdi:8992` `Toggle=TRUE` 安全切换而不打开 `CharacterPropertiesDialog`；带参数 `Overline.LineStyle` 虽变更 ODF 但返回 `success=false`）；**但** 4 项均不在 `GetKitUnoCommandList()` 与 `doc_getCommandValues` 中，致 `LOK_CALLBACK_STATE_CHANGED` / `SfxLokHelper::sendUnoStatus` 全场景 `<UNOBSERVED>`、`getCommandValues` 为 `<NULL>`，且 `.uno:Underline=true/false` 合并混淆单/双下划线而无法区分。依据 `commands/CommandRegistry.cpp:1418` 与 `PARA-010`（`.uno:SpacePara115`）先例，4 项作为可勾选开关（`CHAR-023`..`CHAR-026`）均 `PARKED`（负/混合证据归档于 `.local/classic-format-text-preflight/preflight-negative-evidence.json`，SHA256 `4972c1669ccc0cc906daa57731d5496ba9e3bd184da3d8f5da494043d13896f7`）；本纯文档闭合未改动任何源码，应用构建/GUI/CTest 为 `NOT RUN`（最新已验证应用仍为 `c7606e2`），Runner-up #2（**Contextual Bottom Table Toolbar Surfacing**：`.uno:InsertCaptionDialog`、`.uno:TableSort`、`.uno:CellVertTop`/`Center`/`Bottom`）保留为 `NEXT_READY`。
- `f586360`（Task 1 领域所有者、IPC、Registry 与基础/ODF 测试）、`2a4d1ef`（Task 2 Classic 菜单、i18n、`afterMenuClose` 与 DesignLab/GUI 测试）、`b502ca7`（`focusText` 等待 `findAvailable()`）与 `c7606e2`（`DocumentSession` / `LibreOfficeWorker` `listStructurePending` 并发围栏与 `SIGSTOP` 回归）在官方 `Format > Lists`（`[4..7, 14]`）、`textContext > List`（`[10, 11]`）与 Command Palette 启用 5 项 `SwListShell` 命令：`writer.listPromote`（`.uno:IncrementLevel`）、`writer.listDemote`（`.uno:DecrementLevel`）、`writer.listPromoteSubLevels`（`.uno:IncrementSubLevels`）、`writer.listDemoteSubLevels`（`.uno:DecrementSubLevels`）与 `writer.listInsertUnnumbered`（`.uno:InsertNeutralParagraph`）；抽取 `ListStructureSessionState` / `ListStructureWorkerState` 依据 `GetKitUnoCommandList()` 推导当前列表成员身份（拒绝普通/混合段落）与 level-0/level-9 边界，在 Core boundary no-op（如 `DEEP_L8`）恢复调用前 dirty/history 快照而不进入 quarantine，双层拒绝 raw UNO 与 `LoadReadonly`（`Move*`、`Jump*`、`OutlineBullet`、`SetOutline`、`*ListStyle` 保持禁用）。`.local/classic-list-structure-preflight/exact-r2/verification.json`（SHA256 `6973508c4f99c5ccb17ae2cef12ddcec62d89e424b686e9fd6fdcbb8d54dfb25`）实测：静态 checks 7/7、`-j1` 构建与 `binaries.sha256` 9/9、`writer-domain-state` 3/3、`logic-hardening` 3/3（`0` `QSocketNotifier`）、`formatting-tests` 5/5（含 `verify_list_structure.py` ODF）、`design-safety` 17/17、DPR1/DPR2 聚焦各 5/5（各 113 captures，`qmlWarnings=[]`）、`validation-gui` 3/3、`Shared Core Smoke` 5/5、私有生产 `--gui-only`（6 PNGs + `verify_list_structure.py` `demote_a`/`baseline`/`promote_a1` + `Ctrl+Z`/`Ctrl+Shift+Z`/`Ctrl+S`/重开 clean + `zh_CN` + `LoadReadonly` 禁用与原件字节不变）、`-j1` CTest **38/38 PASS**（`2951.75s`，`writer-formatting` 197/197、`logic-hardening` 93/93、`writer-domain-state` 25/25、`architecture-runtime` 35/0/1 skipped）+ standalone `--offscreen` `design-lab-tests` **286/287**（`1052533ms`，`captures=1161`，`qmlWarnings=[]`，仅既有 `classicSaveAsPickerWorkflow()` 失败与 `classicFullScreenShellWorkflow()` 跳过）；显式保留 `exact/verification.json`（`d305976f...`）及负证据，记录 pinned 25.8.3.2 `SwUndoSplitNode::RedoImpl` 在 `.uno:InsertNeutralParagraph` `edit.undo` 后再 `edit.redo` 的 `<text:list-item>` 拆分边界，保留 `ACCEPT WITH CONDITIONS`、`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0 / 完整 DPR2 NOT RUN` 与 `.uno:ShowResolvedAnnotations` `PARKED`。
- Classic 生产窗 F6 到 Standard、Formatting、Sidebar 后 Ctrl+S 已用同一八页 ODT 验证，并保留其焦点。正文和状态栏行为保留，Go to Page 模态不分发保存，Sidebar 只读文件字节不变。
- 同一个八页 ODT：选择模式菜单的提示遮挡从 75×27 降为 0，按 Esc 后悬停提示仍正常出现。真实拖窄至 795 px 会关闭失去锚点的菜单并将焦点还给正文。固定版和 Qt 的 Alt+Shift+F8、Ctrl+Shift+F8 均可在块选择与标准选择间切换，正文和文件字节不变。
- 固定版状态菜单的单选圆点随当前模式保留。Qt 私有生产窗已验证焦点移到 Extending 时，圆点仍在 Block，无障碍选中/焦点与源文件字节不变。深色、只读和两档 DPR 的相关路径通过。
- Format > Text 子菜单展开时，Qt 旧版从 0 到 75 ms 的四档祖先点击都会关闭菜单且无对话框。固定版三档全开。Qt 现按祖先可见范围判断外部关闭，六档都能打开 Character；正文 ODT 字节不变。深层子菜单、Escape 和真实外部点击回归保留。
- 英文和简中固定版与 Qt 已在私有生产窗口用 Alt+C 打开 Character。旧 Qt 未打开且将未保存状态标为未知；现从正文进入已有 typed dialog，Esc 后焦点恢复、样本字节不变，正常退出不提示。
- Character 的 Western Size 现可实际录入 13.7 pt。私有生产窗口先应用字体轮廓，再以鼠标选中 Size 并录入，ODF 仅修改选中的 Alpha，重开显示 13.7 pt。整套先后顺序复现过原生页签未切回时的无变化错误，源码 `d80f5ae` 显式选中 Font 后恢复。
- 桌面 Properties 行距已接通三个原生预设。私有生产窗真实鼠标验证 Escape 回正文、1.5 保存仅当前段落。捕获并修正了真实鼠标焦点与 1.15 标签裁剪。
- `b0c4ca9` 连接「格式 → 段落 → 制表位」。实测 1.25 和新增 2.00、撤销/重做、保存重开、只读/旧准备状态防线。原版实图和初次按 Enter 未提交保留在 `.local/paragraph-tabs-refresh/exact-product/verification.json`。目前只支持英寸及已确认的可写段落，1.15 直接状态、制表位批量和类型/前导符仍属其他边界。
- `13de6f3` 接通 Format > Paragraph 的比例行距。私有生产实测 137%，保存后只改当前段落。typed 回归另覆盖 143% 与 115% 预设。保留窄窗、菜单和 Character 首次 Tab 焦点负证据。Character 初始焦点在打开时设置，避免抢回字形焦点。同一生产窗口连续四次打开，现有制表位与 137% 同时保存。固定 Reviewer 连接超时，未发送资料，REVIEW_PENDING。
- 8227d86 接通原 Table 菜单与底栏入口的居中及英寸绝对宽度。生产私有窗口保存后读回；独立 ODT、真实撤销/重做、只读与 helper 恢复通过。底栏进 Borders 后的 Tab 回归已修复，首轮 IPC、焦点与 AT-SPI 测试负证据保留。完整 Table Properties 仍 PARTIAL，表格名称撤销仍 PARKED。
- 2b696bb 从原 Format > Paragraph 完成「至少／固定」绝对行距。键盘小数输入、同模式再编辑、撤销/重做、只读与文件重开均有证据。先前 DPR2 的过早测量、两次走查驱动失败已保留。Leading 保持不可编辑。
- 5018c74 接通制表位列表的单项删除。真实鼠标选择、键盘确认/取消、可访问命名及返回正文焦点已验。点击删除暂存草稿，原生窗口返回确切剩余列表后才确认。独立 ODT 和同窗重开覆盖删除第二项、删除最后一项和撤销重做；保留初始选中误判及按钮助记标记的两项负证据。
- 1cd61bd 接通原 Columns 页的双列居中固定宽度。真实生产分别确认 1.75 + 2.75 和 1.50 + 3.00 in，总宽 4.50 in、文字和表外段落不变，一次撤销恢复两列。自动宽度与合并当前格仍受 native 支持边界约束。
- 64789df 接通原 Table 页双列固定宽度左／右对齐。生产按 Tab 确认、取消和保存读回均使用真实界面，单次撤销还原左对齐，双列仍是 1.75 + 2.75 in。四个原生 Automatic 起点案例均有列宽漂移，此路径保持不可用。
- 766b3fa 接通「文件 → 属性」标题与主题。独立 ODT 验证文件身份和正文不变，确认后重开读回两个新值；同时保留说明、关键字编辑。只读、过期请求与 helper 恢复专项通过。
- b3791ec 从「文件 → 导出为 → 导出为 PDF」提供 JPEG／无损。真实生产窗口接受鼠标与键盘，无损与单页同时使用时 RGB 像素不变。直接导出保留原设置；Selection 因原生 dirty 副作用继续 PARKED。
- 9f2fdf5 从原 Save a Copy 入口保存普通 DOCX。固定版格式语义、只读、源文件别名保护及 helper 超时回归通过；真实鼠标与键盘走查保留未保存编辑，后续普通保存仅写回 ODT。已保留英文截短实图及首轮四套注册回归的超时和启动面板弹窗失败，串行诊断均未复现。
- 794ff35 让 JPEG Quality 在原 PDF Options 中接受 1–100。真实生产测试显示两档大小、像素误差均不同，取消和两次导出不改原稿。保留首版窄窗裁剪实测。
- 首次注册 Save a Copy 的恢复就绪为 22.950 秒，对照用例和一次完整 Foundation 诊断均通过，保留首次超限并维持原断言。
- cecb101 在 PDF Images 加入独立降采样。真实生产解码从 192×128 降到 56×38，保存的 PDF 从 32,716 降到 19,722 字节。越界与取消、两档 DPR 和第一次授权注册结果均有证据。
- 9b8753c 接通原 PDF Options 内「导出后查看」逐次勾选。生产同窗实际取消、默认关和开启导出均保留原稿，唯一的私有关联阅读器收到已确认的本地 PDF。
- 文件批次完成文档属性、普通 DOCX 副本、PDF 图像与成品查看。文件主缺口仍为打印／预览、选择器预选及 PDF 选区，恢复条件见本表。下一批回到界面中可见的查找导航，先精确验证正则表达式的普通路径。
- 查找与替换固定版「其他选项」的正则输入证据及受控预检保留在 `.local/classic-regexp-find-preflight/`。查找、替换的安全契约分别验收。
- `7c94b4b`、`1bb2c49` 与 `d5ab313` 已在原 Find and Replace「其他选项 > 正则表达式」接通只读式 Find Next/Previous 与 Find All。三者严格复用既有 Literal Search typed 架构（`AlgorithmType=1`、`AlgorithmType2=2`），通过 `regularExpressionSearchSupported` 与 epoch 门禁拦截旧能力 helper，并在 `d5ab313` 兼容空段落 `^$` / `$` 并发零宽副矩形与正面积矩形；选项与 `Whole words only`、`Current selection only` 互斥，正则查找永不签发 `m_findMatchTicket`，UI 与会话双层继续禁用 Replace / Replace All。
- `exact-regexp-fix`（`d5ab313c6a8971f3f1eb7af88dc4e1338296c919`）已完成 `binaries.sha256` 校验与 Formatting 7/7、Logic 7/7、DPR1/2 各 6/6（各 6 PNG, `qmlWarnings=[]`）、Shared Core 5/5、私有生产 `gui-only` PASS（`Alpha12→Alpha34→Alpha12`、Find All `[2, 3]`、替换禁用、焦点归还、原稿不变）及授权注册 CTest 37/38 + 串行 `design-lab` 269/270（`LANG=zh_CN.UTF-8 LANGUAGE=zh_CN LC_CTYPE=en_US.UTF-8`；`design-safety` 17/17、`writer-formatting` 175/175、`foundation-safety` 33/33、`logic-hardening` 82/82、`captures=1090`、`qmlWarnings=[]`、`0` 条 out-of-window 警告、保留 `6` 条既有 `DelegateModel::cancel`，仅既有 `classicSaveAsPickerWorkflow` 失败），并已由 `index-evidence.py` 写出 `.local/classic-regexp-find-preflight/exact-regexp-fix/verification.json`（`VERIFIED_WITH_KNOWN_QUALIFICATION`）。已保留 `1bb2c49` 空段落 `^$` 负证据、`zh_CN`/`en_US` 区域与字体负证据、`-j4` 下 `classicTableOfContentsUpdateWorkflow(update-menu-mouse)` 间歇失败负证据（`diag-toc.txt` 4/4 与串行 `design-lab` 均通过）、`4eff474` 标号生产负证据及早期 `exact-regexp` 候选作废记录。`.local/classic-regexp-find-preflight/replace-preflight/` 已确认固定版 regex Replace / Replace All（含 `$2-$1` 反向引用）、Undo/Redo 与重开有效，但原始 `REPLACE_ALL` 会绕过 `LoadReadonly`（`readonly-all.log`：`unexpected paragraph 3 True`），须在接入前复用 worker 只读、上下文与连续替换防线。
- `9c9809e51cadfb8d62c895e9f7abcff7c64920d0`、`45ba58966648a6663b8128b9bbf2ec5f1d8c3cc7` 与 `fb793aee6dd94e0c82ff26dd8317ee51076a6bf9` 已在同一 Find and Replace「其他选项 > 正则表达式」接通 `Replace` 与 `Replace All`（复用 `Message::LiteralReplace`、`DocumentSession::replaceCurrentRegularExpression`/`replaceAllRegularExpression`、`regularExpressionReplaceSupported` 能力与 epoch 门禁；`45ba589` 修复 `finishLiteralReplace()` `foundNext` 连续相同段落单步替换确认、`worker_main.cpp` `send()` 主线程 `Qt::QueuedConnection` 封送及 `tests/verify_regex_replace.py` `<text:s/>`/`<text:tab/>` 展开；`fb793ae` 修复 `FormattingTests::physicalPageNavigationNativeGuards()` `LOK_CALLBACK_INVALIDATE_VISIBLE_CURSOR` `QTRY_VERIFY_WITH_TIMEOUT(..., 20000)` 等待而不弱化断言；跨段 `^$/$` 不签发 `m_findMatchTicket`；`DocumentSession::command` 拦截 raw `.uno:ExecuteSearch` 与 `LibreOfficeWorker` 校验 `.uno:ReadOnly`/`m_imageViewWritable` 共同闭合上述 `readonly-all.log` 绕过）。`exact-remediation-v2` 验证（`.local/classic-regexp-replace-preflight/exact-remediation-v2/verification.json`）：Formatting 18/18（12 条函数/18 数据行，含 `identicalParagraphsSingleReplace` 与 `regularExpressionReplaceEdgeCases`）、Logic 11/11（9 条函数/11 数据行，含 `workerMalformedSearchReplaceDoesNotStallIpc`，`0` 条 `QSocketNotifier` 警告）、DPR1/DPR2 各 14/14（各 12 条用例、24 PNG、`qmlWarnings=[]`、`0` out-of-window 警告）、Shared Core Smoke 5/5（空补丁）、私有生产 `--gui-only` PASS（可写文档经 `$2-$1` `Replace`→`Undo`→`Replace All`→`Undo`→`Redo`→`Escape` 回焦→`Ctrl+S`→重开 clean `"12-Alpha plain alpha50 34-Alpha."`；只读禁用 `Replace`/`Replace All`、回焦且原件/只读件字节不变；8 PNG）及授权注册 CTest `-j4` 37/37 + 串行 `design-lab` 271/272（`writer-formatting` 182/182、`logic-hardening` 84/84、`foundation-safety` 33/33、`design-safety` 17/17、`design-lab-fullscreen` 3/3、`table-layout` 3/3、`writer-domain-state` 20/20、`captures=1093`、`qmlWarnings=[]`、`0` 条 out-of-window 警告、保留 `5` 条既有 `DelegateModel::cancel`，仅既有 `classicSaveAsPickerWorkflow` 失败；同时保留 `45ba589` 下 `.local/classic-regexp-replace-preflight/exact-remediation/registered-raw/formatting.txt` `-j4` page guard 回调竞态负证据）；`regex Current selection only` 与保护/复杂选区继续 `DEFERRED`。
- `22aaf5b5719053c550c29d560732752d722d24ac` 与 `a3fdbdeaa0baea9ecd2a445d0d2a2192c5d879fa` 已在同一 Find and Replace 对话框「其他选项 > 正则表达式」与「仅当前选区」组合接通单段选区限定 `Find All` 与 `Replace All`（复用既有 `LiteralSearch` / `LiteralReplace` typed 架构与 `scopedRegularExpressionSupported` 能力/epoch 门禁，`LmReplaceDialog.qml` 向 `findAllRegularExpression` / `replaceAllRegularExpression` 传递 `selectionScopeGeneration` 与 `selectionScopeCaret`；`Find Next`、`Find Previous` 与单步 `Replace` 在仅当前选区下继续禁用，`Whole words only` 与 `Regular expressions` 保持互斥；no-match 保留 `scopeCurrent` 且 `!dirty`，只读/越界/跨段选区及旧能力 helper 均 fail closed；`a3fdbde` 修复 `tests/DesignSafetyTests.cpp` `establishBodyCaret()` 的 `selectionReady` 障碍与 Beta/`Ctrl+Home` 光标收敛，未改变应用与 worker 二进制 SHA256）。`exact-v2` 验证（`.local/classic-regexp-scoped-preflight/exact-v2/verification.json`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）：Formatting 24/24（22 条用例+init/cleanup）、Logic 13/13（11 条用例+init/cleanup，`0` `QSocketNotifier` 警告）、DesignSafety 17/17（15 条用例+init/cleanup）、DPR1/DPR2 各 18/18（各 16 条用例、30 PNG、`qmlWarnings=[]`、`0` out-of-window 警告）、Shared Core Smoke 5/5（空补丁）、私有生产 `--gui-only` PASS（writable 选区 `Find All` `"2 matches selected"` 后 `scopeCurrent` 失效且 `!dirty` → 重新选中并 `Replace All` `$2-$1` → `Undo` → `Redo` → `Escape` 回焦 → `Ctrl+S` → 重开读回 exact 3 段 ODF 文本；readonly 逆序切换 `Find All` `"2 matches selected"` 且 `Replace`/`Replace All` 禁用、`Escape` 回焦、原夹具字节不变；8 PNG）及授权注册 CTest `-j4` 37/37 PASS（`writer-formatting` 186/186、`logic-hardening` 84/84、`design-safety` 17/17、`foundation-safety` 33/33、`design-lab-fullscreen` 3/3、`table-layout` 3/3、`writer-domain-state` 20/20）+ 串行 `design-lab` 273/274（`captures=1096`、`qmlWarnings=[]`、`0` 条 out-of-window 警告、保留 `6` 条既有 `DelegateModel::cancel`，仅既有 `classicSaveAsPickerWorkflow()` 失败；同时保留 `22aaf5b` 下 `.local/classic-regexp-scoped-preflight/exact/registered-raw/design-safety.txt` `-j4` 剪贴板粘贴光标竞态负证据及 `readonly-all.log`、`exact-remediation/registered-raw/formatting.txt`、`classicSaveAsPickerWorkflow()` 负证据）；跨段落/多范围正则选区与受保护/复杂选区继续 `DEFERRED`。
- `d16bc4a2586626674de10689e34d3d742798086b` 在官方 Navigator 树（`F5` 浮动窗口与停靠 Sidebar `NavigatorDeck`，`qml/components/LmNavigator.qml`）接通基于 `.uno:ViewAnnotations` / `DocumentSession::comments()` / `goToComment()` 的 `Comments` 目录与跨页跳转（`Headings`（`NAV-001`）与其余 13 类仍禁用且 0 子行，0 批注或 `commentCatalogueError` 时 `Comments` 禁用且无子行；已解决显示 `✓ `、单行 `ElideRight` 折叠换行与悬停 `ToolTip`；`DocumentSession::commentNavigationAvailable()` 与 `LibreOfficeWorker::goToComment()` 对称围栏 `*Pending()` 并发与旧 epoch/generation；双击/`Return`/`Space` 跳转后保持浮动 Navigator 非模态打开并还焦正文、`Escape` 关窗回焦、390×760 窄窗抽屉跳转自动收起、实时插入/删除/`Ctrl+Z` 同步与 `LoadReadonly` 原件不变）。`exact-v2` `STRONG` 验证（`.local/classic-navigator-comments-preflight/exact-v2/verification.json`，`sha256: b17e1c25acf894a61962aa957ec279dafa4a4ec96e4a9d87d9fab7e3cedb8f96`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）：Formatting 8/8（6 用例+init/cleanup，`commentNavigationMultiPageWorkflow(writable, readonly)`）、Logic 7/7（5 用例+init/cleanup，`commentNavigationStaleAndAmbiguousGuards`，`0` `QSocketNotifier` 警告）、`validation-gui` 4/4（`--gui-only`）、DPR1/DPR2 各 10/10（各 8 用例+init/cleanup、32 PNG、`qmlWarnings=[]`、`0` out-of-window）、`Shared Core Smoke` 5/5（空补丁）、`validation-fixtures` 1/1、`check-source-privacy.py` PASS（299 文件）；私有生产 `--gui-only`（`20261126-115605-72a2ca135d`，`audit.json` `VERIFIED`，9 PNGs）覆盖可写 `F5->Escape`/`F5->Return` 回焦、浮动 `dclick` C1 页 4、Sidebar 折叠展开/`dclick`/`Space`、实时批注插入/删除/`Ctrl+Z` 同步与 `LoadReadonly` 导航（夹具字节不变）；授权注册 CTest `-j4` **37/37 PASS**（`2399.17s`，含 `writer-formatting` 188/188、`logic-hardening` 85/85、`design-safety` 17/17、`foundation-safety` 33/33、`design-lab-fullscreen` 3/3、`table-layout` 3/3、`writer-domain-state` 20/20）+ 串行 `-j1` `design-lab` **274/275**（`1004121ms`，`captures=1102`，`qmlWarnings=[]`，`0` out-of-window，6 条既有 `DelegateModel::cancel`，唯一失败为历史 `classicSaveAsPickerWorkflow()` at `DesignLabTests.cpp(19328)`，唯一跳过为 `classicFullScreenShellWorkflow()`）。显式保留负证据：`exact/` Step 3 EIS 指针热插拔序列竞态 `BLOCKED`（`20261126-104315-40f3e39465`）、`exact-v2` `LoadReadonly` `postMouseEvent` 不重发 `.uno:StatePageNumber` 导致状态栏保留 `"Page 1 of 8"`（`20261126-114111-333d2d6655`），以及 Reviewer/Challenger 非阻塞观测（`5febd923` 继承的两项 P2 非对称防线：`commentCatalogue` 同 epoch 清 `m_commentNavigationBlocked` 与 `insertComment` 未围栏 `commentNavigationPending()`；Sidebar `NavigatorDeck` 复用 `LmNavigator` 内部标题；`goToBookmark()` 保留 `selectedCommentId` 致双行高亮）。门禁 PASS（`reviewer_nav_1`/`2` `APPROVE`、`challenger_nav_1`/`2` `APPROVE`、`auditor_nav_1` `CLEAN`）；`Headings`（`NAV-001`）与 `Sidebar Quick Find` 保持 `PARKED`、`Advanced Search` 保持 `DEFERRED`、`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0` / 完整 DPR2 `NOT RUN`。
- `78651206a15346cf3445fc9a256fe53068fd6fbd` 在官方 `Format > Text` 子菜单与快捷键系统扩展启用 `Cycle Case`（`.uno:ChangeCaseRotateCase`，`Shift+F3`）、`Sentence case`（`.uno:ChangeCaseToSentenceCase`）、`Capitalize Every Word`（`.uno:ChangeCaseToTitleCase`）与 `tOGGLE cASE`（`.uno:ChangeCaseToToggleCase`），严格复用既有 `CHAR-018` typed `textCase` 架构（`isTextCaseCommand(uno)` 扩展至 6 项，0 新增字段/计时器/IPC 消息，双层拒绝 raw `.uno:ChangeCase*`，`CommandRegistry::dispatchKey()` 消费禁用态 `Shift+F3` 不透传给 LOK，`LmFindBar` 仅在 `find-query` 聚焦时局部处理 `F3`/`Shift+F3`）；`LmClassicChrome.qml` `afterMenuClose` 对齐 `!id.startsWith("writer.changeCase")` epoch 守卫，同步 `ClassicReference.js`、`official-command-inventory.csv` 与 `translations/libreoffice_modern_zh_CN.ts`（固定 `registry_zh-CN.xcd` 标签：`大写字母`、`小写字母`、`循环切换大小写`、`首字母大写`、`词首字母大写`、`切换大小写`）。`exact/verification.json`（SHA256 `d8dc465363fd3dac747ef2d2c4618dd922e55ae83b0aebca87b1f9f9331b257c`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）实测 Formatting 5/5（3 用例+init/cleanup）、Logic 3/3（1 用例+init/cleanup，0 `QSocketNotifier` 警告）、`validation-gui` 5/5（`--gui-only`）、DPR1/DPR2 各 7/7（5 用例+init/cleanup，各 20 PNGs，`qmlWarnings=[]`，0 out-of-window）、`Shared Core Smoke` 5/5（空补丁）、`validation-fixtures` 1/1、`check-source-privacy.py` PASS（299 文件）；私有生产 `--gui-only`（`20261126-154045-0a9fb84d8d` `audit.json` `VERIFIED`，6 PNGs + `tests/verify_text_case.py` + `LoadReadonly` 禁用/`Shift+F3` 无操作与原件不变）；授权注册 CTest `-j4`（`LC_CTYPE=en_US.UTF-8`）**37/37 PASS**（`2394.07s`，含 `writer-formatting` 189/189、`logic-hardening` 86/86、`design-safety` 17/17、`foundation-safety` 33/33、`design-lab-fullscreen` 3/3、`table-layout` 3/3、`writer-domain-state` 20/20）+ 串行 `-j1` `design-lab` **274/275**（`1026542ms`，`captures=1103`，`qmlWarnings=[]`，0 out-of-window，7 条已知 Qt 控制台警告，唯一失败为历史 `classicSaveAsPickerWorkflow()` at `DesignLabTests.cpp(19328)`，唯一跳过为 `classicFullScreenShellWorkflow()`）。显式保留负证据与边界细节：`exact/zhcn-negative/`（隔离 `--offscreen` 下因缺少 `kdeglobals`/用户 `fonts.conf`，`LC_CTYPE=zh_CN.UTF-8` Fontconfig 将 `sans-serif` 解析为 `DroidSansFallback.ttf` 而非 `NotoSans-Regular.ttf` 致 `LmClassicStyle` 选择器总宽膨胀溢出，改用 `LC_CTYPE=en_US.UTF-8` 通过 `design-safety` 17/17 与 `classicCompactToolbarGeometry`）及初始 AT-SPI `20261126-153832-d1f93c72e6`（PyGObject `Atspi.Accessible.get_text` 遮蔽）；`Cycle Case` 于非词尾空白光标处安全返回 `success=false` 且维持 `textCaseAvailable() == true`（`m_textCaseError` 至下次调用/重开前保留）；Core 对已目标大小写 no-op 仍发 `.uno:ModifiedStatus=true` 且无 Undo 时维持保守 dirty；`.ts` 直接编辑导致后续 `CommandLabels` 条目 `<location>` 行号偏移 -4 行，对 `.qm` 编译（`1380 finished`）与运行时查找无影响（留待下次常规 `lupdate` 归一）；5-agent 门禁 PASS；`Small capitals`（`.uno:SmallCaps`）与东亚全半角/假名命令继续保持禁用，既有 `PARKED`/`DEFERRED`（含 `classicSaveAsPickerWorkflow()` `PARKED/HUMAN`、`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0` / 完整 DPR2 `NOT RUN`）不变。
- `934607a8228abc044f47b73f2d6e175604824a9a` 与测试隔离修复 `607b942ebe237ee73bae681f088db0d576122ff6` 在官方 `Table > Split Table...` 与上下文底部 `Table` 工具栏（`splittable.svg`）启用 `writer.tableSplitTable`（`.uno:SplitTable`，`Type=1..4`：`BorderCopy=1` `Copy heading`、`ContentCopy=2` `Custom heading (apply Style)`、`BoxAttrCopy=3` `Custom heading`、`BoxAttrAllCopy=4` `No heading`；`LmSplitTableDialog.qml` 默认 `Copy heading`），并抽取领域状态所有者 `TableSplitSessionState` 与 `TableSplitWorkerState`；`DocumentSession::command()` 与 `LibreOfficeWorker::command()` 双层拒绝 raw `.uno:SplitTable`。针对 Writer 25.8.3.2 多次拆分/撤销后先发 `LOK_CALLBACK_UNO_COMMAND_RESULT`（`success=false, wasModified=true`）再发 `LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED` 的回调顺序，`TableSplitWorkerState::resolve()` 依据 `undoAfter == undoBefore + 1 && redoAfter == 0 && tableStackSizeAfter == 1 && tableGenerationAfter != 0` 确认变更并临时退役旧表上下文待 `refreshTextContext()` 重建；`607b942` 在 `ValidationTests::skinDensityAndAccessibility()` 使用 C++ 本地捕获与 `qScopeGuard` 恢复 `LmTheme` 默认值。`exact/verification.json`（SHA256 `d492fd734be62e0d796e13db999ff93dc80d322fefb91c3b88e4be34008f68b8`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）实测 `writer-domain-state` 3/3、`table-tests splitTableWorkflow` 6/6、`logic-hardening splitTableGuardsAndRecovery` 3/3、`validation-gui` 3/3、DPR1/DPR2 聚焦 9/9（各 42 PNGs，`qmlWarnings=[]`）、`Shared Core Smoke` 5/5、私有生产 `--gui-only`（`20261127-001121-979548ead6` 6 PNGs + `verify_split_table.py --mode 1` + `LoadReadonly` 字节不变）、`-j4` CTest 38/38 PASS（`architecture-runtime` 29/29/1 skipped、`table-split-table` 6/6）与串行 `design-lab` 277/278（`captures=1114`，`qmlWarnings=[]`，唯一失败为历史 `classicSaveAsPickerWorkflow()`）；保留 `negative-934607a/`（`3cdaef009e4732560264df950682d90d6c5f1860b5c1970d2f387fca43c5e06e`）与 5 轮校准负证据；`Merge Table`、嵌套表、非折叠选区及原有 `PARKED`/`DEFERRED` 边界保持不变。
- `23d44801ecd30ac971f8df48565afc532095793a` 在官方 `Format > Text` 子菜单第 10/11 项（`menubar.xml`）启用 `writer.shadow`（`.uno:Shadowed`，`阴影`）与 `writer.outlineFont`（`.uno:OutlineFont`，`轮廓字`），严格复用 `CHAR-014` Checkable 切换与 `LOK IsActivePayload` 原生布尔架构（无新增头文件状态/计时器/IPC 字段，`DocumentSession::commandSemantics()` 归类为格式变更而非导航，双层拒绝非空未验证参数及 `LoadReadonly` 只读调用，`LmClassicChrome.qml` `afterMenuClose` 纳入 `!id` 守卫；Formatting 工具栏 `textobjectbar.xml` 第 23/24 项保持 `visible: false` 默认隐藏）。`exact/verification.json`（SHA256 `31112e85cc1eddf537a0b8762f2662bf7eb102e2ca8cc9dad21809d296db0e98`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）实测 `logic-hardening` 3/3（`0` `QSocketNotifier`）、`design-safety` 17/17、`writer-formatting` 5/5（含 `CHAR-021`）、DPR1/DPR2 聚焦 `design-lab-tests` 各 4/4（各 103 PNGs，`qmlWarnings=[]`）、`validation-gui` 3/3、`Shared Core Smoke` 5/5、私有生产 `--gui-only`（`20261127-034254-f84837d058`，6 PNGs + `tests/verify_reset_odt.py shadow-outline-both` + `Ctrl+Z`/`Ctrl+Shift+Z`/`Ctrl+S`/重开 + `LoadReadonly` 禁用与原件字节不变）、`-j4` CTest 38/38 PASS（`2476.85s`，含 `writer-formatting` 190/190、`logic-hardening` 88/88、`design-safety` 17/17、`architecture-runtime` 30 passed/0 failed/1 skipped）与串行 `design-lab` 278/279（`1051994ms`，`captures=1118`，`qmlWarnings=[]`，唯一失败为历史 `classicSaveAsPickerWorkflow()`）；保留 `zhcn-negative/` 负证据与原有 `PARKED`/`DEFERRED` 边界。
- `319ab307ca1dae511ecaa95aee7268d154e258b3` 与 `4a54c05f6fbc335ebe3373531fc9ff502ae3975e` 在官方 `Edit > Track Changes [12]` 与 `textContext [29]` 启用 `writer.reinstateTrackedChange`（`.uno:ReinstateTrackedChange`，`Reject but Track` / `拒绝但保留记录`），仅支持 `Insert`（原地堆叠 `Delete`）与 `Delete`（保留原 `Delete` 并新增 `Insert`）两类追踪修订；抽取领域状态所有者 `RedlineDecisionSessionState` / `RedlineDecisionWorkerState`（修复 `LOK_CALLBACK_REDLINE_TABLE_ENTRY_MODIFIED` 与 `"ranges"`/`"textRange"` 比对），双层拒绝 raw `Reinstate*`/`Accept*`/`Reject*`/`Previous*`/`Next*` 与 `LoadReadonly` 只读调用，`Format` 修订与 `RedlineProtectionKey` 受保护文档均 fail closed，`LmClassicChrome.qml` `afterMenuClose` 纳入 `!id` 校验，同步 `ClassicReference.js`、`official-command-inventory.csv` 与 `translations/libreoffice_modern_zh_CN.ts`。`exact/verification.json`（SHA256 `124f1a720935689154a44f2c8b5cad2ec89cdc80eb4b20ea4f85d1aceedd8f99`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）实测：`logic-hardening reinstateTrackedChangeStateAndGuards` 3/3（`0` `QSocketNotifier`）、`design-safety` 17/17、`formatting-tests` 8/8、DPR1/DPR2 聚焦 `design-lab-tests` 各 7/7（各 108 captures，`qmlWarnings=[]`）、`validation-gui classicReinstateTrackedChangeGuiWorkflow` 3/3、`Shared Core Smoke` 5/5、私有生产 `--gui-only`（`20261127-123913-5487791329`，6 PNGs + `tests/verify_redline.py` `reinstate-insert`/`reinstate-delete` + `Ctrl+Z`/`Ctrl+Shift+Z`/`Ctrl+S`/重开 + `LoadReadonly` 原件字节不变）、`-j1` CTest **38/38 PASS**（`2877.88s`，含 `writer-formatting` 193/193、`logic-hardening` 89/89、`design-safety` 17/17、`architecture-runtime` 31 passed/0 failed/1 skipped、`foundation-safety` 33/33）+ 串行 `-j1` `design-lab` **282/283**（`1055463ms`，`captures=1127`，`qmlWarnings=[]`，唯一失败为历史 `classicSaveAsPickerWorkflow()`，唯一跳过为 `classicFullScreenShellWorkflow()`；保留 `negative-design-lab-run1/` 瞬态竞态负证据）；`ReinstateTrackedChangeToNext`、`ReinstateAllTrackedChanges`、`Format` 修订及受保护/复杂上下文仍保持禁用/未实现，`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0` 与原有 `PARKED`/`DEFERRED` 边界不变。
- `11ce4425fa98cd356a81a849b28288fd7cc97b6d`、`d21aff4a38ac7ebeb12ff87a7aa4f751b78223f2`、修复提交 `7cf8e25eeda63a0b5e706f398b39516d6345ba7e` 与 `ba05d350d46c36e07f34cedd3c047089642b0178` 在官方 `Tools > AutoCorrect > While Typing [0]`（`menubar.xml` `/.uno:ToolsMenu/.uno:AutoFormatMenu`）启用 `writer.onlineAutoFormat`（`.uno:OnlineAutoFormat`，`While Typing` / 固定 `WriterCommands.xcu` + `registry_zh-CN.xcd` 标签 `在输入时`），抽取领域状态所有者 `OnlineAutoFormatSessionState` / `OnlineAutoFormatWorkerState` 并强校验 `targetObserved`/`receiptObserved`/`receiptModified==false` 与 `Undo`/`Redo` 计数不变；双层拒绝 raw `.uno:OnlineAutoFormat`、`LoadReadonly`、图片/非文本/复杂选区与未观测原生状态，`LmClassicChrome.qml` `afterMenuClose` 纳入 `!id` 校验，同步 `ClassicReference.js`、`official-command-inventory.csv` 与 `translations/libreoffice_modern_zh_CN.ts`（`7cf8e25` 恢复 `ImageInsertion` 简中翻译、移除未用 `OnlineAutoFormatWorkerState::receiptSucceeded` 并补齐 `DesignLabTests.cpp` `LoadReadonly` `!checked` 断言；`ba05d35` 排除 `.agents/` 元数据路径出 `check-handoff.py` Markdown 链接扫描并补充单测）。`exact/verification.json`（SHA256 `2ce2a252220ec6579bb4090ed14d8d7ce3c8077764f2fc5b7939cb3576321582`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）实测：静态检查 7/7 PASS（`check-source-privacy.py` 314 文件、`test-handoff.py` 90/90、`check-handoff.py --static-only` 0 errors）、`-j1` 构建与 `binaries.sha256` 8/8、`writer-domain-state` 3/3、`logic-hardening` 3/3（`0` `QSocketNotifier`）、`design-safety` 17/17、`formatting-tests` 3/3、DPR1/DPR2 聚焦 `design-lab-tests` 各 4/4（各 104 captures，`qmlWarnings=[]`）、`validation-gui` 3/3（`--gui-only`）、`Shared Core Smoke` 5/5、私有生产 `--gui-only`（`20261127-195143-aa2a8330dd`，6 PNGs + `tests/verify_autocorrect.py` `on`/`both` + 重开 clean + `LoadReadonly` 原件字节不变）、`-j1` CTest **38/38 PASS**（`2867.77s`，含 `writer-formatting` 194/194、`logic-hardening` 90/90、`design-safety` 17/17、`writer-domain-state` 22/22、`architecture-runtime` 32 passed/0 failed/1 skipped）+ 串行 `-j1` `design-lab` **283/284**（`1093315ms`，`captures=1132`，`qmlWarnings=[]`，唯一失败为历史 `classicSaveAsPickerWorkflow()`，唯一跳过为 `classicFullScreenShellWorkflow()`）与 5-agent 门禁 Round 2 PASS；`Apply`、`Apply and Edit Changes`、`AutoCorrect Options...` 保持可见禁用，不声称跨会话 profile 持久化，`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0` 与原有 `PARKED`/`DEFERRED` 边界不变。
- `a1372acf0a9bdc92ba021acf452c260bce1f79fc`（Task 1 领域所有者、IPC、Registry 与基础/ODF 测试）、`95db0c4d9232e360c39821d6dec19150c02d59f2`（Task 2 Classic `imageContext > Align Objects` / `Frame` 工具栏 `.uno:ObjectAlign` 下拉、`objectalign.svg` 深浅资产与 DesignLab/GUI 测试）、`2fb5591f145016df817140f8353851703faed667`（`image-wrap` 隔离运行环境修正）、`260a58d4ff65455612c11cd4a10d21fcf54f51bf`（`classicFrameOverflow` 子菜单标题与完整边界及祖先回归）及 `e24de85704e0ada89f50d9f0c433659d3e56f4d2`（保留水平 `STATE_CHANGED` `checked` 状态跨瞬态 `EMPTY`/`asChar`/invalidation 复位与 `Undo -> Save -> Redo` 同步）在官方 `imageContext > Align Objects`（`graphic.xml` `.uno:ObjectAlign`）、选中图片 `Frame` 工具栏（`frameobjectbar.xml` `.uno:ObjectAlign` 下拉与 `classicFrameOverflow`，共计 12 条已接通 Frame 命令 / `classic-frame-icon-sources.json` 24 项深浅 Colibre 资产）与 Command Palette 启用 `IMAGE-015..020`：`writer.imageAlignLeft`（`.uno:ObjectAlignLeft`）、`writer.imageAlignCenter`（`.uno:AlignCenter`）、`writer.imageAlignRight`（`.uno:ObjectAlignRight`）、`writer.imageAlignTop`（`.uno:AlignUp`）、`writer.imageAlignMiddle`（`.uno:AlignMiddle`）与 `writer.imageAlignBottom`（`.uno:AlignDown`）；抽取领域状态所有者 `ImageAlignSessionState` / `ImageAlignWorkerState`，以原生 `historyCount` 与 `m_writerGraphicId` 解析 Core `SfxVoidItem` 回执并在 `unchanged` 时恢复调用前 dirty/history 快照、在 `applied == true` 时显式 `invalidate()`，水平三项通过 7 条件 `imageAlignChecked()` 暴露真实 `checked`，垂直三项保持 `checkable: false`；双层拒绝 raw Align UNO、空选区/`As Character` 与 `LoadReadonly`，`LmClassicChrome.qml` `afterMenuClose` 纳入 `!id.startsWith("writer.imageAlign")` 校验。`exact-r3/verification.json`（SHA256 `b2eee6b5ba18f4cf0f6b2b02b105c37d44995e28609061c70babc1ef892e84d4`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）实测：静态检查 7/7 PASS + `test-validation-plan.py`（14/14）、`-j1` 构建与 `binaries.sha256` 9/9、`validation-fixtures` 1/1、`writer-domain-state` 3/3、`logic-hardening` 3/3（`0` `QSocketNotifier`）、`image-tests` 30/30、`20/20` 组合 `imageAlignWorkflow:right` 压测（pre-commit 10/10 + exact-HEAD 10/10）与 Challenger 6/6 压测、`design-safety` 17/17、DPR1/DPR2 聚焦 `design-lab-tests` 各 4/4（各 109 captures，`qmlWarnings=[]`）、`validation-gui` 3/3（`--gui-only`，3 PNGs）、`Shared Core Smoke` 5/5、私有生产 `--gui-only`（`20261130-094905-79b7522345`，6 PNGs + `meanX` `413.0->612.18->887.45` + `verify_image_align.py` + `Ctrl+Z`/Redo/`Ctrl+S`/重开 clean `613.5` + `zh_CN` + `LoadReadonly` 禁用与原件字节不变）、`-j1` CTest **38/38 PASS**（`3065.00s`，含 `writer-formatting` 194/194、`logic-hardening` 92/92、`image-wrap` 30/30、`design-safety` 17/17、`writer-domain-state` 24/24、`architecture-runtime` 34 passed/0 failed/1 skipped）+ 完整隔离 `--offscreen` `design-lab-tests` **285/286**（`1090580ms`，`captures=1152`，`qmlWarnings=[]`，8 条已知 `DelegateModel::cancel`，唯一失败为历史 `classicSaveAsPickerWorkflow()`，唯一跳过为 `classicFullScreenShellWorkflow()`；保留 `260a58d` `exact/verification.json` 与 `exact-r3/negative-design-lab-*` 负证据）及 5/5 严格门禁 PASS（Auditor CLEAN + 2 Reviewers APPROVE + 2 Challengers APPROVE）；完整 Image/Classic 仍 PARTIAL，`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0` 与原有 `PARKED`/`DEFERRED` 边界不变。
- `8d2f7175f2a8d7c0603d7001e695e814d358b66b`（Task 1 领域所有者、IPC、Registry 与基础/ODF 测试）、`6ff09322828d0e76a3e55ef32633aae14d65c386`（Task 2 Classic 菜单/上下文/Frame 工具栏、8 张 Colibre SVG 资产与 DesignLab/GUI 测试）及 `10c79e206ef046de9a3c1dbc9cddefd208c9bd1a`（`classicImageArrangeWorkflow` 窄窗缩放复位与 `Shift+F10` 上下文菜单修正）在官方 `Format > Arrange`、`imageContext > Arrange`、选中图片 `Frame` 工具栏（`frameobjectbar.xml`，与 Anchor/6 项 Wrap 共 11 条已接通 Frame 命令 / `classic-frame-icon-sources.json` 22 项深浅 Colibre 资产）与 Command Palette 启用 `IMAGE-011..014`：`writer.imageArrangeBringToFront`（`.uno:BringToFront`）、`writer.imageArrangeForwardOne`（`.uno:ObjectForwardOne`）、`writer.imageArrangeBackOne`（`.uno:ObjectBackOne`）与 `writer.imageArrangeSendToBack`（`.uno:SendToBack`）；抽取领域状态所有者 `ImageArrangeSessionState` / `ImageArrangeWorkerState`，以原生 `historyCount` 与 `m_writerGraphicId` 解析 Core `SfxVoidItem` 回执并在确认 `unchanged`（单图或边界 `As Character` 无操作）时恢复调用前 dirty/history 快照以抵消伪 `.uno:ModifiedStatus=true`，在 `applied == true` 时显式 `invalidate()` 重绘重叠切片；双层拒绝 raw Arrange UNO、DrawShell-only `.uno:SetObjectToForeground`/`.uno:SetObjectToBackground`（保持禁用）及 `LoadReadonly`，`LmClassicChrome.qml` `afterMenuClose` 纳入 `!id.startsWith("writer.imageArrange")` 校验，同步 `ClassicReference.js`、`ClassicIcons.js`、`official-command-inventory.csv` 与 `translations/libreoffice_modern_zh_CN.ts`（`"Arrange"` -> `"排序"` 及 4 项 `CommandLabels`）。`exact/verification.json`（SHA256 `eff7fd2d5b63158e53c5552744172ea18081da8ceb95b71ee3f7ca8260ee4dff`，`VERIFIED_WITH_KNOWN_QUALIFICATION`）实测：静态检查 7/7 PASS（`check-source-privacy.py` 319 文件、`test-handoff.py` 90/90、`check-handoff.py --static-only` 0 errors）、`-j1` 构建与 `binaries.sha256` 9/9、`validation-fixtures` 1/1、`writer-domain-state` 3/3、`logic-hardening` 3/3（`0` `QSocketNotifier`）、`image-tests` 22/22、`design-safety` 17/17、DPR1/DPR2 聚焦 `design-lab-tests` 各 4/4（各 109 captures，`qmlWarnings=[]`）、`validation-gui` 3/3（`--gui-only`，3 PNGs）、`Shared Core Smoke` 5/5、私有生产 `--gui-only`（`20261128-095919-39ad185064`，6 PNGs + 重叠像素翻转 `22871B/11325R->21725R/11295B` + `verify_image_arrange.py` + `Ctrl+S`/Undo/Redo/重开 clean + `zh_CN` + `LoadReadonly` 禁用与原件字节不变）、`-j1` CTest **38/38 PASS**（`2925.06s`，含 `writer-formatting` 194/194、`logic-hardening` 91/91、`image-wrap` 22/22、`design-safety` 17/17、`writer-domain-state` 23/23、`architecture-runtime` 33 passed/0 failed/1 skipped）+ 串行 `-j1` `design-lab` **284/285**（`1081349ms`，`captures=1142`，`qmlWarnings=[]`，唯一失败为历史 `classicSaveAsPickerWorkflow()`，唯一跳过为 `classicFullScreenShellWorkflow()`）及 5/5 严格门禁 PASS（Auditor CLEAN + 2 Reviewers APPROVE + 2 Challengers APPROVE）；完整 Image/Classic 仍 PARTIAL，`REVIEW_DEFERRED`、`LM_NATIVE_FCITX_CASE=0` 与原有 `PARKED`/`DEFERRED` 边界不变。
- 旧取消回归遗留的私有 KWin 和停住的 helper 均已按所属清单退出。`b5aa999` 验证私有 KWin 不取得文件能力，强制终止 launcher 后四个直接拥有的进程退出。任意后代强制退出仍是独立 lifecycle 边界。
- 前一批验证了页内几何、列宽和表格对齐。滚动后显示可见页仍保持原恢复条件。
- Reset to Default Language 保持 PARKED，因为已继承的选区仍会变脏并出现撤销项。Save As/PDF 选择器预填、Print/Preview 与部分 Writer 撤销边界各有独立恢复条件。完整 Classic/Writer PARTIAL，例行 Reviewer REVIEW_DEFERRED。

### 本阶段历史执行记录

- `b903248` 将原先禁用的 Classic Tools > Options 接到界面语言页，支持菜单、Alt+F12、取消、应用、确认、程序重启与文档状态不变。首次候选下拉框在翻译后重置索引的失败保留。正式配置页其他内容仍 PARTIAL，先回到用户可见的 Writer 编辑流程。
- `a17ae44` 已处理从起始中心打开失败后的应用级提示、焦点和重试。固定版选择不修复后回到起始中心，Qt 通过自己的 Open File 入口换开文件。失败文件未加入历史，两份文件未写入。Writer 已打开文档的故障及未保存保护沿用原路径。
- 原生损坏包修复与加速失败为 **PARKED**。**REASON**：LOK 把损坏包请求交给原生交互处理，当前安全的打开路径仍依赖既有超时。**ATTEMPTED**：固定版真实修复确认及拒绝、实际 Qt 超时、私有 LOK unipoll 的 `Batch` 预检。当前进程启用 `Batch` 后，下一次未传参数也继承快速拒绝，无法把该效果当作单次打开选项。**RESUME WHEN**：有作用域明确的原生失败／修复契约，并能覆盖打开、只读与保护对话。
- `aee288f` 补齐单个本地 ODT／DOCX 起始页拖入及空历史说明。官方 `BackingWindow` 在最近文档区装配文件拖放监听器。私有生产验证拖入、正文焦点及可编辑 ODT 保存重开，拒绝选择器可见、中途消失、多项、非本地或无复制动作。保留修复前截断 ODT 的等待及原始 helper 错误截图。
- `b6156f3` 延后创建侧栏样式行菜单，`03cb64f` 将翻译恢复绑定到格式选择器的生命周期。实际从失败进程查到三个选择器的旧回调；原版空起始页同机实拍与原始 `BackingWindow` 文件接收器是下一项产品候选依据。
- `6432031` 使起始中心的可见性由应用状态决定。私有生产在 731×510 与 390×600 验证打开与取消选择器、重开只读、新建及文件字节不变；390 px 使用已有垂直布局。Qt 计数器观察到销毁时仍有一个延迟创建，先闭合发布门禁。原版正文缩略图仍缺安全来源和加密状态依据。
- `80fb831` 接入两个固定版 Colibre 入口。原版在 731 逻辑像素保留起始中心，Qt 在 731×510 关闭文档后退回空编辑壳。优先修复这条可见路径，保留逐项验证和已有保存选择器边界。Qt 组合测试收尾复现同一失败，仍阻止批次推送。
- `8d1c01b` 接入起始中心 Writer 类型卡片，`9853b88` 使两行标题与固定图标区域兼容。真实打开、关闭、方向键、失踪项拒绝、历史移除持久化和 ODT 字节不变均有证据。生产按 `File > Close` 正常返回，展开菜单时 `Ctrl+W` 在同版本原版与 Qt 都由菜单保留。旧测试引擎收尾仍待复核，未推送。
- `2b8c71c` 的独立菜单及 `dc7373e` 的最近记录操作保存在本地。生产工作区已实测关闭、重开只读、菜单新建、
  清除不可用项和全部记录、退出再启动；实际文档不变。Qt 专项保留实际通过及收尾失败，候选尚未推送。
- `4889390` 补齐原版 Alt+F 和 Escape 焦点。独立历史操作 Popup 保有键盘所有权。F10 与固定版一致，
  在 Start Center 无动作。官方 Core 为未修改、未加密、非 headless 的文档生成最近预览，并在 LOK 中跳过；
  受控 ODT 也可能没有嵌入缩略图。缺省卡片可以独立取证，正文预览仍需明确来源与隐私条件。
- 本阶段复刻差距集中在起始页缩略图和完整模块导航、Writer 常用输出工作流的已知边界、以及验证夹具的收尾复现。
  独立生产流程可继续验证。不会用新的界面功能覆盖当前批次的验证债务。
- 全字匹配已通过真实查找、单项／全部替换、保存重开、撤销和重做。五处子串缩到两个整词，组合大小写后只选一处。
  匹配和选项必须同属当前 ticket，旧 helper 未声明能力时保留普通查找并禁用全字选项。
- 原始注册 Logic 在图片／表格样本发现生成器覆盖模板。修复后 XML 可解析，除 layout 样本外，旧 .odt 内容逐项一致。
  应用及 helper 二进制哈希保持一致，完整 Logic 复测修复；原测试和 Qt 委托警告完整保留。
- `2983ec6` 在桌面 Classic 查找对话框保持开启时支持点击正文、使旧匹配失效、键入及保存，且再次
  Ctrl+H 关闭后正文保有焦点。窄屏保持模态。私有生产走查通过快速查找栏的原入口，独立 ODT 核验
  普通键入、保存和撤销保存。早期焦点被拉回查找栏、原模态基线及普通键入撤销后保存前的保守 dirty 记录均已保留。
- `f1053c9` 补齐原版标题拖动。真实 Qt 与固定版在同一手势下移动 (150, 110) px，查询保留，
  正文仍可编辑。两档 DPR 验证拖至视口边界、标题 Accessible、窄屏居中和关闭焦点。
  原 Qt 不移动、首版一像素偏差和已贴边时仍向外拖动的失败记录均保留。
- 单段选区限定 Replace All 已验证（`6e80af7`）。受控段落内两处替换、范围外同词保留，保存／撤销／重做由独立 ODT 核验。
  原生范围改变或切到内容完全相同的另一段会停用已勾选的操作，必须重新选择并确认。只读禁用写入，
  旧 helper 缺少选区能力时仍可普通替换。首次完整聚合退出 143，保留原日志与隔离进程核对，随后仅补齐未完成组。
  原 DPR1 Design Lab 的 5 条已知类型 Qt 委托警告与 Save As 原始失败保留；全屏在独立私有 Wayland 注册项通过。
- `83c0182` 接通单段当前选区的 Find All，可写及只读均返回两个真实匹配，不改正文、dirty 或历史。新多选结果
  使旧范围失效，仍保留勾选并拒绝隐式扩大；旧 helper 禁用选区查找，用户取消限定后可全文命中四处。
  范围检查覆盖错位置。查找与替换共用的 epoch、helper 断开及错误回执防线也已验证。
  完整注册仅失败于已知 Save As，6 条 Qt 委托警告如实保留。Writer 聚合中断前 152 项，隔离补测 12 项，
  保留退出 143 与归属清理记录。
- `3e51374` 在普通表格上下文把前三个官方组显示于状态栏上方。九个入口复用已验证的 typed Registry，
  提供中英文可访问名称、键盘和鼠标。键盘插入按固定版保留按钮焦点，Escape 回正文。生产 ODT 的
  插入、撤销、重做行数为 2→3→2→3。只读禁止七种写入，仍可选整表，文件字节不变。
- 原 Qt 缺少表格底栏、原版和草稿焦点对照均保留。两个私有进程逐项覆盖全部 164 个 Writer 用例，
  6 条已知类型 Qt 委托警告与 Save As 失败均有原始记录。其余表格组依官方布局记录，合并与公式继续遵守原边界。
- `ff5a00e` 从 View > Toolbars > Table 手动显示或隐藏表格底栏。正文中手动显示后，进入表格再离开即可收起。
  表格内手动隐藏后重新进入仍隐藏。实际菜单勾选、焦点归还、只读禁用和 ODT 字节不变均有私有生产证据。
- `3e81a4d` 在底栏接入 Split Cells 和 Table Properties，复用现有 typed 对话框。真实私有生产鼠标、取消、保存、
  撤销及 ODT 验证覆盖拆分 4→5 和目标边框清除。两档 DPR 验证 F6／Return 与只读。撤销后焦点仍在同一格时，
  有时需离开再进入才能取回原生上下文，原失败和安全恢复保留在 `.local/classic-table-toolbar-reference-UmSwViUY/table-dialog-dock-candidate/same-cell-undo-boundary.json`。
- `90974bc` 让桌面 Word Count 保持开启、可拖动，并同步原生正文和选区统计。空白文档也可打开，窄屏与可选标准页维持快照。
  精确源码两条生产流程确认 2→3、选区 3、Ctrl+S 实际 ODT、关闭及重做后的保存保护。原版与 Qt 同步复现重做后总数暂留 2，
  正文仍正确，保留为原生 P2。原模态、试验 teardown 崩溃、空白入口禁用和重做负证据均收入当前验证索引。
- `60c181f` 通过 View > Toolbars > Find 显隐现有查找底栏，按固定版保留正文焦点；Ctrl+F 聚焦同一栏的输入框。
  私有生产实测勾选、键入并找到 Alpha、菜单／Escape 归还焦点和 ODT 字节不变。两档 DPR 验证“查找”的官方简体中文、
  工具栏顺序和其他启用入口。应用 diff 限于 Find 显隐分支、同栏焦点和翻译，完整当前 CTest 不在此次 Feature gate。
- `0348076` 接通 Match Diacritics，并在从底栏打开查找和替换时保留该选择。固定版与精确生产 Qt 对同一
  受控 ODT 得出 4→2→1 处，搜索期间文件字节不变；实际保存的正文为 `tea café Cafe Café`。
  只读搜索、旧 helper 拒绝严格模式、异步选项变更、原生撤销与保存重开均已验证。首次不准确的原版点击、
  可访问坐标偏差及自动化过早读取撤销启用态保留在证据索引。
  完整 Design Lab 首次因测试间遗留 Match Case 失败；仅测试 harness `7dafd60` 恢复用例原状态，
  应用、worker 与 Writer/Logic 测试二进制哈希一致。
- `c977ea2` 让 Find 的既有结果提示保持可见。受控 800×770 Classic 生产窗口中，同一键盘操作仍命中四处，
  结果从窗口外的 x=949 移到工具栏下方 x=8，查询框持续聚焦，ODT 字节不变。两档 DPR 验证 1440、800 与 390 px
  的边界和中文无匹配提示。宽屏在控件旁保留单行结果。
- `e3a4fd0` 修复桌面右边缘拖动误开 Properties 抽屉。1280 px 的相同手势后正文保持可操作，点击原 rail
  Properties 仍打开 dock；800 px 抽屉手势仍可用。实际最大化关闭旧抽屉，Ctrl+F 进入查找并选中文本，ODT 字节不变。
  首次测试顺序提前初始化 Writer、影响旧空壳几何用例的失败保留，原断言仍执行。
- `96dcbdd` 让 800 px Classic 用户通过 View > Sidebar 或 Ctrl+F5 打开 Properties 抽屉，快捷键、标题关闭与
  Escape 归还正文焦点。固定版在 853 逻辑像素的菜单实际启用，Ctrl+F5 切换勾选。Qt 的早期菜单焦点回归和关闭后
  焦点落到 View 均留档，修复后桌面两条原用例照常通过。实际最大化后仍能查找正文，文档字节不变。
- `17b2121` 使 800 逻辑像素的 Classic 生产正文显示只读水平标尺。两边原版与 Qt 同宽取证；Qt 实际菜单关闭、
  恢复各移动 22 px 的正文高度，100% 缩放、宽度和 ODT 字节不变。真实 Ctrl+F5 仍能切换窄窗抽屉并回到正文。
  Qt 的无效窗口快捷键上下文、销毁时委托工作以及全禁用 Scrollbars 子菜单无法用 Escape 关闭的原始证据保留。
- `f63ac98` 接通 800 px 有横向溢出时的原滚动条，鼠标拖动使正文文字横移 86 px 并露出右页缘。原 View
  菜单切换后只释放 14 px 高度，水平标尺、100% 缩放与 ODT 字节保持。早期测试在 Close 回执前销毁，后续按原生
  回执和起始页实际渲染收尾。固定版与 Qt 对照确认 Escape 退出仍有差异，即使子菜单已有启用的横向入口。
- `1356203` 阻止 Escape 关闭的子菜单在指针静止时因悬停重开。私有生产实测第二次 Escape 退出父菜单，
  移开再进入同一行仍正常展开，横移到可见 File 菜单能切换。固定版鼠标展开后一次 Escape 退出整组菜单，
  Qt 保留已有逐层键盘路径。首版覆盖全窗口并干扰宽屏 rollover，最终跟踪仅在子菜单内。
- `6efd6e3` 恢复 800 px 八页文档的竖向鼠标滚动以及原始 View 菜单。滚动条 14 px，既有 Drawer
  手势独占右缘 10 px；显示与隐藏实测正文宽度 776↔800 px，缩放、ODT 字节和焦点回归通过。
  正文已显示第 7 页而状态栏仍显示第 1 页，独立留档；固定版状态栏依据可见页范围。
- `0e5d76a` 将窄窗启用后无反应的 View > Styles、Styles 菜单入口及 F11 接到实际样式抽屉。
  改成 Heading 1、撤销和重做后的 ODT 结构依次为一级标题、普通段落、一级标题，重开原生选择仍为 Heading 1。
  只读可以从 Properties 切到 Styles 浏览，尝试套用后选中信息、正文与文档字节不变。
- `cff7303` 恢复 800 px 默认折叠侧栏图标条。私有生产验证鼠标 Properties／Styles、View 与 Ctrl+F5
  收起并恢复整条侧栏、Shift+F6 到侧栏和 Ctrl+F6 回正文。正文宽 738→776→738 px，ODT 字节不变。
  760 px 仍可从菜单打开既有抽屉。窄窗 Qt 展开的控件仍是抽屉，原版是停靠 deck。
- `5ae4f4f` 让只读 Classic 文档按固定版默认隐藏 Formatting。View > Toolbars 可手动显示，三个格式选择器
  继续禁用；再次关闭归还正文焦点与 32 px 高度。重开只读恢复默认，可写偏好独立；实际 ODT 字节不变。
- `6b7714e` 让 800 px 正式 Classic 在 Ctrl+W 后回到已有起始页。真实生产走查覆盖打开并取消选择器、
  鼠标重开只读最近文件、再次关闭并新建空白 Writer。可访问名称、键盘焦点、只读和 ODT 字节不变已验证。
  旧组合退出的 Qt 创建警告在远端基线使用相同诊断测试程序复现；两次无效的通用收尾变更已撤回。
- `7f0fbf5` 接入起始页单项最近记录移除，签名的固定 KF6 生产鼠标证实原行为只改历史。Qt 真窗口
  移除后重启未恢复条目，原始 ODT 字节一致。模型验证同名不同路径、失踪项、失败写入原子性和持久化。
  `773e905` 修复删除末项时 Tab 焦点交接，两档无该警告。旧相邻 fixture 的 DPR1 退出 warning 留档，
  精确生产的打开、取消、最近文件重开和新建回归另行通过。
- `b32810a` 让 Writer 原生窗口标题显示当前文档的只读状态。实际 View 隐藏状态栏后仍能读取标记，
  关闭、重开、新建后相应恢复，ODT 字节不变。中英文与两档 DPR 各自验证。
- Human 澄清了启动面边界。固定版由独立 StartModule 使用自己的菜单和窗口状态，关闭最后一个文档
  可在同一外层容器中装回该模块。Qt 已以固定 XML 接入独立三根菜单，并在私有生产中验证编辑器转换；
  DPR1 组合的 Qt 收尾失败保持 **REVIEW_PENDING**。新版本仍保留现有直接创建 Writer 的启动选项。
- 可见页诊断已用第 7 页原生矩形完成真实绘制，状态仍为 Page 1 of 8，caret、epoch 和 dirty 保持。
  页码仍 PARKED，待获得可信的可见页范围。跨工作流高影响限制仍是 Save As 预选、打印／预览和不可靠的原生撤销。
  例行 Reviewer 为 **REVIEW_DEFERRED**。


- 新走查扩到正式用户工作流，而非只清点禁用菜单。查找与替换现包含官方查找全部、查找上一项。
  同一拼写出现在多个位置时，成功单匹配先同步原生选区才能交给替换。私有生产 Writer 的真实操作和
  ODT 解析证明从上一匹配替换、保存、撤销保存、重做保存精确命中文档位置。
- 关闭对话框后快速查找栏保持焦点，Ctrl+S 未保存；工具栏保存同一文档通过。同版本原版 GTK3 Writer
  用实际键盘、焦点和 ODT 核验复现相同行为。差异候选撤回，保留原版截图、候选 QML warning 与日志。

- 全 Classic 可见面重新走查见 `.local/classic-visible-remainder-yGZ9nZ/verification.json`。11 个菜单、
  两工具栏、侧栏、状态栏、标尺、正文、上下文菜单、Open、Find/Replace 和键盘焦点均已观察。图片路径退出优先队列。
- Window > Close Window 复用原保存保护并回到 Writer 起始区。Properties 的 Character／Paragraph 打开原格式对话框。
  原生页签不再在内容相同时重建，重复打开后 Tab 在字段间移动。相关焦点负例及中止记录归档在
  `.local/classic-properties-options-ilCpCV/joint-gate/`。
- 原 Format > Character 允许当前 18.5 pt 无对应列表行。修改 Bold 后真实 ODT 的字重、字号和正文由独立检查确认。
  Writer 的真实原生专项包括 Undo、Redo 和重开。完整注册测试因 SIGTERM 分组，独立原始日志及已知 Save As 归入
  最新验证索引。
- 当前最高限制仍为 Qt Quick Save As 预选、原生 Print/Preview 和依赖真实撤销的常用格式工作流。已有
  Edit Hyperlink 与脚注设置预检发现原生 Undo 丢失原 URL 或不能在一次操作内恢复设置，继续停放。
  12 pt 与 18.5 pt 的实际 Character 控件现通过可访问描述提供真实当前值，保留原控件名称。
- 最新生产 Classic 可见面复核了 11 个菜单、双工具栏、Properties、状态栏、标尺、正文、上下文、
  Open／Find 替换及键盘路径。Window > Close Window 在可写文档已启用。当时的 app 截图和独立候选表见
  `.local/classic-remainder-verified-a6pVec/verification.json`。该轮观察只覆盖所列菜单情境，已由上方的实际查找与保存工作流补充。
- Format > Comments 的原生四页变体在同字体批注的同页与跨页测试中，一次 Undo 可恢复。混合字号实测中，
  选 Bold 会同时把第二条 18.5 pt 斜体改为 12 pt 正常字形。这条负证据把原样式单项候选降为 PARKED。
  Tools > Line Numbering 的一次 OK 也记录两条历史，第一次 Undo 后 ODF 仍开启行号。
- `9d18085` 在原 Classic 插图工作流同时接收 PNG、JPG、JPEG，并把已检验字节交给现有 native 嵌入动作。
  原生固定 runtime、两个 Qt Test 数据行、生产走查与独立 ODT 内容/图像字节 oracle 通过。早期附加 DPR1 的锚定
  导航偏一格和首轮生产 AT-SPI 角色误判保留。注册顺序下的图片锚定、插入与替换全部通过。
- 本地 `2985b80` 通过真实 `Format > Image > Replace Image`、保存、撤销、重做与移动原图后重开。
  图片 API 4/4，Writer 159/159。该次门禁中 Design Lab 同时录得既有 Save As 和历史 Quick Styles 偶发失败。
  `.local/classic-jpeg-replace-preflight/exact-2985b80/partial-validation.json` 保留原始结果和同源码独立键盘实测。
- 本地 `8356d4d` 让选中图片时原文字格式行切换到 Frame 的锚点与六项环绕。私有生产窗使用真实鼠标，
  保存后的 ODF 确认 Through，撤销后恢复原环绕，Escape 后恢复文字范围。证据在
  `.local/classic-selected-image-toolbar-preflight/exact-8356d4d/verification.json`。当前完整门禁复核 Quick Styles 通过。
  测试销毁期异步委托警告与两次 test-only 修复未消除警告的日志均保留。
- `080bba8` 选中图片后支持右击及 Shift+F10，菜单使用固定版 Graphic 配置。生产走查验证了替换选择器取消、
  键盘打开菜单及插入题注。独立 ODF 确认保存后只有一张原图，撤销移除题注并保留图片。
  首轮观察器误判已打开选择器的无障碍角色，原始负记录保留。
- `08f5a3e` 在普通可写 Writer 文档中，首次普通右击未选中图片即可打开图片菜单。复核了
  原生菜单回执、正文右键、换文档旧回调丢弃、图片替换取消，以及题注保存和撤销。撤销后仍有一张图片。
  首次右击通过带 epoch 和 ticket 的请求进入 Core，旧回执和目标不一致的回执不打开图片菜单。
- `87a1c0e` 修复截图来源标记。真实增量构建复现切换 SHA 只重编生成源，两档实际 Design Lab 清单通过 exact source 校验。
  上一源码的旧报告和本轮早期 DPR2 Qt 销毁诊断原样保留。
- `668359d` 选中嵌入图片后，可从原 Classic 菜单或 Ctrl+C 复制。私有 Wayland 独立客户端读取的 PNG 与原图像素一致。
  超过 2 MiB 的回传会保留原剪贴板和文档。DPR1/2 验证可点击入口、焦点、Undo/Redo、dirty 和换文档后的旧回执。
  原先的失败和固定版 API 返回 false 的负证据仍在，新的发送前标记读回证明剪贴板已更新。
- `9dea3c5` 接通原 Standard Paste 和 Ctrl+V 的 PNG-only 有界正文路径。双层核对当前可写折叠光标、文档 epoch、
  原生段落和选区。操作后使用 native Undo history 确认，回执不明确时保留未保存保护。HTML/plain 路径不变。
  私有 Wayland 的独立剪贴板客户端与 ODT 检查确认选中正文不会被覆盖，行内图片像素、正文、撤销、重做和重开均正确。
  早期 DPR2 原生段落不同步、首次光标测试失败、资源不足时的启动超时及 AT-SPI 取证脚本错误保留。
- `371aea6` 接通原图片菜单 Cut 和 Ctrl+X。只有 Qt 接收有界 PNG 且确认系统剪贴板所有权后才请求删除。
  Worker 重检同一可写图片、generation 与 epoch，使用原生 Undo history 确认。私有 Wayland 两条路径均核对独立客户端像素、
  ODT 原文和撤销恢复时的图片与锚定。超限保留原文档和原剪贴板。DPR1/2 验证没有系统 clipboard owner 时不删除原图。
  保留旧版 Ctrl+X 未剪切和 offscreen Qt 只接收本地 MIME 的观察。图形元数据和丰富格式剪贴板仍未闭合。
- `d86f8e1` 接通 Paste Special 的位图选项。固定 Writer GTK3/Wayland 从 `image/png` 显示 Bitmap Image (BMP)，
  混合剪贴板顺序为 HTML、位图、无格式文本。Qt 两条真实选择路径确认原 PNG 像素、原文和撤销。普通 Ctrl+V 仍优先 HTML。
  保留首轮直接快捷键未出现对话框的记录，随后在确认正文焦点和新剪贴板 offer 后复现旧版缺失位图的基线。
  该切片仍是 `as-char` 行内锚定；固定原版是 `char`。新原生预检验证 setClipboard 后读回精确 PNG，
  不传 `AnchorType` 的 native Paste 以一条 Undo 记录保存 `char`。证据见 `.local/classic-image-paste-special-preflight/native-default-anchor-1A5rUz/verification.json`。
  `1d00e2f` 已闭合默认 profile 的锚定差距。纯 PNG、HTML/PNG 两条生产路径各验证实际像素、正文、一次 Undo 和 Redo；普通 Ctrl+V 保留纯 PNG 行内锚定和混合 HTML 优先。DPR1/2 另以独立 ODT 检查验证正常与位图两条路径，覆盖旧 epoch 和只读拒绝。
  新增 ODT 检查初次在 DPR2 发现段落/光标几何回执顺序差异，失败日志已保存，测试等待二者后通过。只验证了 2 MiB 内的 PNG 且使用过验证的默认 profile。其它格式、Source/Help 和人工视觉验收保持开放。
- Human 确认私有验证按现有流程继续。此前 Daybreak 告警来源未确认，前次验证的测试会话已清理，
  其私有总线上未发现 Fcitx。私有生产走查与编译串行执行，保留现有宿主隔离边界。
- 截至 `fa7e26e`，Classic presentation 已从共享组件分离。Breeze 与 Adwaita 共用菜单、Registry、文档状态、
  Sidebar 和状态栏结构。Auto 在未知桌面使用 Qt Generic。Styles 与 Reference 测试各自准备 editor fixture。
  起始页首次使用时加载，之后保留同一个实例，隐藏时禁用输入并退出焦点和无障碍导航。无文档的 Styles 入口显示为禁用。
  早期失败保留。
- 生产按包的菜单、字号和撤销记录已有可复核实图。主要差距仍在原版 Sidebar/画布分配、控件状态的
  完整视觉、文件选择和尚未闭合的普通 Writer 工作流。样式包开发回到需要它们的可见功能，暂不展开
  Dark/High Contrast 像素收敛、Windows/macOS 或实验皮肤。Windows/macOS 的恢复条件见主题架构。
- 关闭后 Open File、Writer Document 与真实最近文档已在 `6a1596d` 证实。产品 `fa7e26e` 的实际走查
  验证 Ctrl+L 输入已知路径可打开受控 ODT 并把焦点还给正文。无效路径使路径栏静默收起；反馈改进 PARKED，
  待 Qt 提供受支持的无效路径通知或 Human 授权应用独立路径入口。显式只读打开仍待可信的 load-time native contract。
  原 Sidebar Help 焦点、Draw Functions、高级 Edit Style 和 Save As 保留原状态与恢复条件。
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
- Strategic Review：选择性粘贴与导出目标安全已进入 `71db07b`，该提交的 hosted Static quality **SUCCESS**。
  早期聚焦 Cancel 误粘贴、高对比度选中行不可读、DPR2 右键委托查找失败、Generic Export 覆盖确认错误及
  架构 suite 旧快捷键总数断言均有负证据。已登记 Save As 预选仍 **PARKED / HUMAN**。
- 可见 PDF 页范围的固定 runtime 预检确认单页、范围和离散列表。Core 会静默截断越界范围并部分接受
  错误语法，产品需完整校验范围再调用 typed export。右页样式的真实空白页 fixture 另外证明默认 filter
  跳过自动空白页，导致 PDF 页码与 Writer 物理页码错位。指定页码时使用经验证的
  `IsSkipEmptyPages=false`，第 2 页输出空白，第 3 页输出正确章节。原始页数/逐页文本见
  `.local/classic-pdf-page-range-preflight/oracle.log` 和
  `.local/classic-pdf-page-range-preflight/right-page-blank-option-oracle.log`。正式 Classic 视觉验收、普通 disabled/partial
  工作流与 public LOK state/history/lifecycle 缺口仍是三个产品瓶颈。整体 **PARTIAL / REVIEW_DEFERRED**。
- 已复现并修复的可见 **P1**。应用的「从文件插入文本」导入带页眉的源 ODT 时，已有的 Paste Undo 被清空，
  应用报告无法确认插入，但保存后的独立 ODF 检查证明正文和页眉已实际写入。逆向案例（目标已有页眉、源无页眉）
  保留原 Undo。产品复现与有界 ZIP/XML 识别预检见
  `.local/classic-word-text-import-preflight/app-history-oracle.json` 和同目录 `odt-style-oracle.log`。
  `d456421` 的 worker 写前验证已在真实 Foundation 与私有生产窗口验收。DOCX 预检发现目标在原生
  Undo 后会丢失原有首段；对照的普通 ODT 不丢失。全屏原始失败、生产复查与注册复测均已保留。
- 当前用户路径：明确文件参数打开时，旧私有生产 Writer 已显示 `Page 1 of 1`，直接键入仍未进入正文，
  点击画布后同样输入生效。证据在 `.local/classic-odt-import-safety-candidate/explicit-open-focus/`。
  `145f55e` 复用 epoch-bound 焦点，已通过私有生产、精确 DPR、强回归与相邻用例。证据在
  `.local/classic-file-startup-focus-candidate/`。
- `4b6889d` 已闭合从 `View > Rulers > Vertical Ruler` 打开与关闭只读尺、总开关及真实首末页定位。
  同机参考与 Qt 的白页均右移 13 px，各自宽度不变。已验证普通 `File > Close` 和文件字节未变。
  两项早期 raw 几何探针 teardown 失败、原始全屏失败和使用 Alt+F4 退出未生效均留档。
  尺面拖动、跨重启配置与产品视觉验收仍待完成，Save As、DOCX 导入与 EPUB 选项原阻碍仍有效。
- `c00b69c` 闭合短窗口 Classic 文件菜单的 Home/End。实图确认 End 把 `Exit` 带入可见区，
  Home 返回 `New`。`f546679` 又实测修复取消退出后焦点停在文件按钮的问题，沿原保存保护路径保留
  编辑，Ctrl+S 更新受控 ODT 并由独立 XML 检查验证。首版 Ctrl+S 无效的截图和日志留档。
- 可写测试 runtime 的 manifest 曾拒绝短暂的 `share/uno_packages/cache/stamp.sys`。被动监视捕获
  8 次创建和删除。清单同哈希的独立只读副本复跑整套 Design Lab 后，无断空格初次打开用例通过，
  监视无缓存事件。原始失败保留，manifest 校验继续严格执行。
- `319d8af` 接通原 `File > Exit` 显示的 Ctrl+Q。真实私有生产界面确认 About 阻止退出，
  脏文档进入原保存保护，取消后 Ctrl+S 写入受控 ODT 并通过 XML 检查，再次 Ctrl+Q 正常退出。
  原先快捷键无反应的证据仍保留。短窗口滚动及 AT-SPI 后续增量见下方。
- `37a5e41` 接通状态栏字数单击，复用现有 Tools > Word Count 的 native snapshot。
  实际生产验证 15 字词、46 字符的文档与选区统计、Esc 恢复正文焦点和 ODT 字节不变。
  只读、Tab/Space、Accessible、中英切换及相邻状态区宽度已在两档 DPR 验证。首次 DPR1
  早读分隔线宽度 0 的记录保留，测试同步提交仍验证 1 像素。实时 modeless 继续 DEFERRED。
- `7a2d6d0` 接通状态栏页码原入口。固定 Writer 25.8.3.2 单击打开 Go to Page，Qt 原先只有文本。
  当前生产验证单击、输入 3、正文和 native 页码到第 3 页，受控 ODT 字节不变。双 DPR 中覆盖
  Tab/Space、鼠标、只读、范围/焦点与字数入口相邻路径。页码书签右键菜单是独立范围。
- `8e63f88` 改进短 Classic File 菜单。在双方 853×564 logical client 的对照中，Modern 有持续
  滚动提示，完全裁掉的行不再报 AT-SPI SHOWING，键盘仍能带回启用项并打开 New 子菜单。官方 GTK3
  裁剪行的 AT-SPI 暴露差异和早期 Up 失败均留档。完整读屏与平台验收仍 PARTIAL。
- Pass 1 先闭合窗口和选择器的系统配色。真实 Qt Classic 应用使用字号下拉与 native Undo，原 ODT
  字节不变。自定义 KDE 配色曾让状态栏次要文字降至 1.90:1，守卫后同一窗口回退到可读配色。
  跨工具包依据见 [Classic 参考矩阵](../ui/classic-reference.md#classic-source-and-platform-reference-family--2026-11-18)。
  最初的等尺寸黄金场景使用 GTK3/Adwaita。GTK3 保持次参考，后续同版 KF6 观察见下方。
- `15a9e51` 保留 Writer native tile 的页外透明度。正式构建验证 DPR1/2 的
  alpha 255→0 回归及白色纸张。生产 A/B 固定 100% 缩放、同一 ODT 和窗口，纸张内部一致，原白带
  恢复为工作区底色。试版、原始块、回归失败和精确源码截图均留档。整体页顶和工具栏尺寸仍 PARTIAL。
- 同版本签名 Arch Writer `25.8.3.2 580(Build:2)` 已在隔离 Wayland 加载 KF6、Qt6 与 Breeze。
  双方使用同一 Breeze Light 设置与 1280×864 logical viewport。参考菜单/两工具栏 30/36/36 px，
  Modern 32/32/32 px。旧测量误取标尺，已依据实测搜索边界修正为页顶 144/134 px，缩放仍 100%。
- `2ffb912` 和 `7cc50c1` 闭合正式 Compact Standard 的 40→32 px 和 Qt `Mid` 工作区色。
  1280 px 下 Cross-reference、Comment、Track Changes Functions 与禁用的 Line 可见。拆分按钮宽度
  保持，受控正文无变更。首轮注册回归的 Cross-reference 键盘用例错误地依赖 Standard 工具栏露出，
  已保留全量与独立复现。后续验证分别覆盖直接按钮、溢出与 Insert 菜单。
- 当前精确生产证据确认系统 15 pt 菜单字体、100→200→100% 缩放与实际水平拖动。先前字体只改变按钮
  高度、滚动条绑定循环及进程内字体热刷新失败均留档。运行中字体重载尚未验证，恢复条件是受支持的
  Qt 通知有独立实证。
- 原 ODT 未指定纸型。显式 Letter 和 A4 同机实测页宽分别为 819/819 和 796/797 px。
  先前 10 px 页顶差距在确定标尺和两工具栏高度后缩到 2 px。横向差距与 Sidebar 和垂直滚动条占用一致。
- `b4124be` 与 `a7d2482` 给两标尺沿用工作区色，以真实数字字形和 VCL 留白计算横标尺。
  `b3455a2` 独立分配菜单及两工具栏高度，并让编辑中的字号、字体和样式值跟随 Qt 启动字体。
  15 pt 实图用字号选择、native Undo 与未更改 ODT 验证。初次测试在三级菜单委托生成前读到空值，
  保留了失败和实体窗口证据，等待实际委托后无回归。
- 当前 Pass 1 的 KDE 黄金场景机器验证闭合。GTK3 是独立次参考。仍有直接入口密度、边栏和滚动条
  分配、特定状态画法与最终视觉验收。Compact Formatting 已恢复项目符号和编号直接入口，并以实图验证原生
  checked 和 Undo。下一项是常用段落缩进和行距入口的可达性。Save As 仍为 HUMAN，Print / Page Style 保留原失败，
  整体 PARTIAL，routine Reviewer 为 REVIEW_DEFERRED。
- 隔离运行的旧启动器误记录 KWin 的短暂解释器身份，异常后确认一个私有进程仍在运行，已按 PIDFD 单独回收。
  新启动器等待真实可执行文件并明确记录仍活着的直接子进程。独立复核确认本轮注册测试的全部 17 个私有 KWin
  已停止。原始失败及恢复记录保留，未接触宿主 D-Bus、Fcitx 或活动窗口。
- 本机完整注册运行先复现两个额外测试问题。由刻意终止 helper 后复用的文档进入只读，
  列表控件准确反映原生权限。测试独立打开受控可写副本，维持所有原断言。段落间距的
  测试也改用实际工具栏可视宽度，仍验证必要平移、真实可见、鼠标与键盘操作。
  原始运行记录和测试身份分开保存，原生文档锁从未删除。
- `14ad4d3` 让现有 Line Spacing 在 1280 px Compact Formatting 直接可达。
  保留 30 px 主点击目标、独立箭头和选择器，1140 px 可通过更多命令键盘打开。`6325cc9` 仅在正文
  原先拥有焦点且用鼠标打开行距后，按 Escape 恢复正文焦点。真实 KF6 与 Qt 均从 1.5 返回单倍行距，
  文档字节保持不变。键盘从工具栏打开仍返回原按钮。未修复前 Ctrl+Z 没有到达正文，原始证据保留。
- 已通过私有生产 Format > Paragraph 选择 1.15，鼠标保存和等待正文／Save 可用后的 Ctrl+S 均写入
  `fo:line-height="115%"`，Undo 后再保存恢复原值。保留早按 Ctrl+S 没写盘的原始结果。固定 LOK
  仍不发布 `.uno:SpacePara115` checked state，直接工具栏项目继续 PARKED。
- Qt 纵向滚动条原比横标尺晚开始 26 逻辑像素。`81a5818` 让两者同起，横标尺和正文共享右侧边界。
  生产窗口验证横向拖动、缩回页宽及 ODT 哈希不变。侧栏边界的早期断言和原生 Find 就绪失败均留档。
- `abdd3f6` 将只读横标尺从 853.87 px 的整个幅面校准到原生纸面。Letter 场景在 100% 时标尺实测
  x≈206、宽 816 px，对应同窗口白纸区域。两档 DPR 验证 150% 缩放、横向滚动和首末页切换，文档仍 clean。
- 同窗同 ODT 的私有生产对照确认 KF6 与 Qt 的 Styles 展开增量为 211 px 和 260 px。`4d0a575` 闭合桌面
  Classic 拖宽与同窗口收起／重开保留宽度。96 px 手势保持固定 zoom 和文件哈希；Qt 下限沿当前内容宽度，
  上限保留最小画布宽度。211 px 原生默认宽度、跨重启状态与完整键盘分隔器行为仍待独立确认。
- `682368b` 将 Styles 已有当前段落高亮同步到无障碍选中状态。生产 AT-SPI 前后对照显示 LMBodyA 从
  未选中变为已选中，LMBodyB 保持未选中。原始断言失败已留档。官方对照的 “Default Paragraph Style”
  行为 selected，但 Qt 目录里的 “Standard” 当前仍未标记。公开目录给出程序名字，回调给出显示名字。
  **PARKED**，在可核验运行时界面语言和原生身份的可靠映射可用时恢复。
- `ca806bb` 闭合 Styles 首开与换段后重开的显示位置。受控生产对照中首开 SampleStyle40、重开
  SampleStyle01 都完整可见并在 AT-SPI 标为选中。鼠标继续保留 rail 焦点；没有派发样式命令，ODT 字节相同。
  保留原始屏外断言失败以及复用 delegate 时重开遗失 AT-SPI 前几行的失败。
- 私有总线监视器启动身份竞争已由 `3ac16e8` 闭合。清理检查曾拒绝向身份不匹配的 PID 发信号，本轮保留该失败；
  现仅在看到 dbus-monitor 实际可执行文件后才记录身份。无宿主会话访问，native Fcitx 未运行。
- `7e13a3c` 接通桌面 Classic F11。正反例均保留。生产窗口验证三次按键依次打开并聚焦
  SampleStyle40、隐藏整条 Sidebar 回到正文、再次打开。菜单、rail 行为及受控文档字节一致。
  `133b4a7` 修复菜单用例后侧栏延迟变矮而裁掉当前行。2× 私有 Wayland 实际只有 640 逻辑 px，
  保存该窄屏失败，以隔离 offscreen 的桌面逻辑尺寸验证相同断言。
- 独立 Wayland 客户端读回 Ctrl+C 和标准工具栏 Copy 的两段文字。反向发送 HTML，Ctrl+V 后保存的
  ODF 确认文字及 `Strong Emphasis` 粗体。原 Wayland 失败以及先按焦点段读文本的观察器失败保留。
  新证据只覆盖同一 test-owned KWin 和受控文档，见 Styles evidence 目录的
  `writer-clipboard-owned-client`、`clipboard-inbound-save`。
- 同文档独立新 profile 下，官方首次 rail 点击与首次 F11 分别增加 211 和 329 逻辑 px。先点击 rail 后
  在同窗口用 F11，两次展开均保留 211 px。Qt 两条入口均为 260 px。见 `next-sidebar-allocation-ready.json`。
  先对齐可见 Styles controls，再分辨内容最小值与保存宽度。
- `67ff6a1` 在 Sidebar 恢复官方 Styles actions 菜单。New 和 Update 复用既有真实路径，可写／只读生产场景均已跑过。
  保留 Wayland 初次匹配到隐藏 drawer 以及几何读取过早的负证据。`7886d06` 精确验证通过。
- `a8d72b1` 修复该菜单的禁用状态外观并接入官方简体中文。生产前后图中，禁用模板项从正常文字色切换为现有
  禁用色，两条可用动作的正常文字色不变。实际打开的菜单能在中英文间即时切换，Accessible 名称与 Escape
  返回焦点均通过。当前参考中 Styles 六个 family 按钮的 AT-SPI 尺寸为 25×27，Qt 为 34×30 logical px；
  官方同排另有 Fill Format Mode。两套控件的实际尺寸保留于 `styles-controls-geometry-review.json`。
  这仍未给出跨入口、密度或主题的固定宽度。
- 固定 Writer 以 F11 在同尺寸、同受控文档首次打开 Styles 后，拖动序列实测 329 → 297 → 265 → 233 → 211 px，
  后两次同方向拖动仍为 211 px。Qt 同文档、同客户区从 260 加宽到 356 再收窄，确认下限仍为 260 px。
  `a44dd4c` 先闭合真实挤压问题：Styles actions 按钮的右边界从越过侧栏 4 px 变为内留 12 px，六个 family
  按钮具备 30×30 logical px 点击目标。前后生产拖动宽度序列与文档哈希一致。见
  `styles-splitter-minimum-comparison.json` 和 `styles-compact-controls-comparison.json`。
  首次 DPR2 保留 Qt 销毁期 incubation warning。`3aac1db` 在同一个样式工作流退出前验证待创建项为零；
  两档重新执行均通过相关 9 项，本次未再出现该警告。通用 QML teardown 警告与完整并行矩阵仍未闭合。
  `de19fdb` 以实测 228 px 控件行和两侧 12 px 边距为 Compact Styles 的拖动下限。同文档 Qt 实测为 252 px；
  强制 211 px 时按钮越界 29 px，负证据保留。首次 Qt 展开仍为 260 px，其他 deck 保持原限，重开记住用户宽度。
- 固定 KF6 与 `7caa8ca` 的生产窗口均验证 Ctrl+F5 隐藏整个 Sidebar 并归还正文焦点，再按恢复已展开的面板与宽度。
  Qt View 菜单显示快捷键，F11 与 Ctrl+F5 各有独立入口。原生产观察在 AT-SPI 应用树未读到 View popup，截图仍确认显示，
  后续真实按键与 Qt 菜单测试留档。受控 ODT 字节一致。
- 原版与 `876ebc1` 的 View > Navigator／F5 涉及浮动窗口，侧轨保留停靠路径。实际 Qt F5 打开聚焦内容树，关窗回正文或
  原侧轨；两个 Navigator 可同时显示。受控文档字节一致，Qt 测试覆盖真实跳页与换文档关闭。首版双层 F5 的歧义、两次注册
  套件失败和一次原生焦点未返回时过早发键的日志均保留。`5b7f4f4` 以原生窗口焦点同步通过注册用例。
- KF6 同窗口实测 F6 从正文依次进入 Standard、Formatting、Sidebar、正文，首次到 Sidebar 会展开。主窗口 Ctrl+F6 恢复
  正文，独立浮动 Navigator 内 Ctrl+F6 保持原焦点。证据在 `.local/styles-splitter-content/official-focus-cycle`。
  **DEFERRED** KWin 窄浮动标题截断。单窗 flags 尝试未改善且失去鼠标关闭按钮，已撤回。模板导入和 Save As 仍各自 PARKED／HUMAN。
- `41bc5e7`、`e6f5627` 接通主窗 Ctrl+F6 与默认 F6／Shift+F6。私有生产窗口验证正反焦点轨迹、自动展开侧栏和 ODT 字节
  一致。同时验证原 About 和独立浮窗焦点。Qt 复用 Close Sidebar Deck，原版落在 Sidebar Deck Help。完整套件的委托索引
  与销毁期 warning、样式目录未就绪的两次失败、倍率 2 offscreen 浮窗焦点及固定宽 Wayland 前提失败均留档。
- `3325660` 接通实际 F10 菜单入口。原版和 Qt 都在首次 F10 打开 File，重复按键保持当前菜单，右键切 Edit，Escape 回正文。
  Qt 能从该入口打开并取消真实文件选择器。早期未选行仍持有焦点、Cut 在原生状态更新后禁用这两个失败已保留。
- `01c7e19` 让正文 Escape 继续作为 LOK 控制键，避免 Qt 的 U+001B 产生文字编辑意图。生产窗口由错误询问保存恢复为直接退出，
  受控 ODT 字节一致。真实编辑仍保留 dirty 与 Undo。`0e07e8b` 保留同一菜单尺寸断言并等待布局稳定；原失败和尺寸日志仍留档。
- `6b27145`、`b38e8f1` 在 Character 前接入官方 Style 区。私有生产从侧栏应用已存在的样式，保存并重开后 ODF 证明
  只改目标段样式。Clone Formatting 可开启再取消，New Style 对话框保留名称焦点，取消后还给正文。
  首次观察工具重载错误、New Style 焦点失败、Undo 后独立 Create 不可用的测试，以及扩展倍率 1 销毁警告均留档。
  原生 Style 标题选项、Edit Style 和 Save As picker 仍独立开放。
- `0db84f0` 对齐 F6 后的 Standard 键盘路径。原版和 Qt 均能从 New 移到 Open、Save，Home 回首项，Escape 回正文。
  Qt 在 End 触达现有 More commands，保留原版最后 Draw Functions 的差异。键盘实际打开并取消 Open，ODT 字节一致。
  `df8bc29` 在取样前生成实际渲染帧，同一溢出数量和顺序断言保持。基线和候选中早读的 2 项／打开时 6 项失败均留档。
- Load Styles from Template **PARKED**。在固定运行时的隔离实验中，按官方 `FileName` 和 `Flags` 导入确实改变了
  文档。Undo 移动了原生历史项，但独立 ODF 检查确认已导入样式仍存在。入口保持禁用。尝试与结果保存于同目录
  `official-load-styles-preflight` 和 `native-load-style-undo`。**RESUME WHEN** 固定运行时有可复核的 Undo／Redo
  及保存后重开契约可保证导入状态完整恢复。


## 仓库、架构与远端身份

`main` 是 Qt 6 / Qt Quick / C++ / isolated LibreOfficeKit Writer 正式开发主线；
`archive/flutter-prototype` 是 Flutter 最终归档；`ui-previews` 是独立 orphan 视觉证据分支。
架构状态继续 **ACCEPT WITH CONDITIONS**，Classic / Writer 整体继续 **PARTIAL**。
活动开发引用：`origin/main`

| 长期独立引用 | 本 checkpoint 已观察 HEAD |
| --- | --- |
| origin/main | `cd3879030da8068340fd91860118ce4b6a6a6b04` |
| origin/archive/flutter-prototype | `56e05c2398e96569ac41e5e29dd7725253abb5cf` |
| origin/ui-previews | `516f245e99dee107fbb0ea828658020de1ce5980` |

表中 SHA 只是该 checkpoint 的 fetch 快照。恢复时必须重新 fetch；Git、源码、runtime 和 evidence 高于本摘要。

## 历史验证 checkpoint

`b67d5e2` 扩展了真实 Classic Properties Character non-popup direct-control surface。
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
| PARKED | Format > Image > Save Image | 私有原版验证了原图 JPEG/PNG、后缀、只读、取消和拒绝覆盖；现有 typed selected PNG 只有图像像素，缺少绑定同一选中图像的导出锁、原始编码及变换契约；旧 raw SaveGraphic teardown SIGSEGV 保留。契约可核验后恢复，见 `.local/save-image-recheck-kaD7Pr/verification.json` |
| PARKED | Styles > Numbering 123 List Style | 固定版应用样式出现两个 native history 项，无可信 radio state；可精确确认首用 Undo/Redo 分组与当前样式后恢复，见 `.local/classic-numbered-style-nyt4mL/verification.json` |
| PARKED | 状态栏 Reset to Default Language | 固定版 `Current_RESET_LANGUAGES` 可清除直接 `zxx-none` 并保留所选加粗，撤销、重做及重开成立。但受控已经继承默认语言的选区仍会变脏并增加撤销记录。首个只读造样加载失败。取得直接语言状态或原生 no-op 证据并复核只读后恢复。见 `.local/classic-writer-table-ux/reset-language-preflight/verification.json` |
| PARKED | Edit > Hyperlink | Native modeless 对话框可核验 URL、文字、确认和关闭及一条历史。即使 Apply 后未保存就 Undo，独立 ODF 仍丢失原链接。得到一次可靠 Undo 恢复原 URL 的路径并覆盖 readonly 后恢复。证据 `.local/classic-edit-hyperlink-6uiKOJ/verification.json` |
| PARKED | Tools > Footnote/Endnote Settings | 固定版取消无修改，脚注前缀保存可核验。一次 OK 增加两条历史，第一次 Undo 未恢复原前缀。获得单一可靠可撤销操作或已有安全分组契约后恢复。证据 `.local/classic-footnote-settings-Nkw6vQ/verification.json` |
| PARKED | Format > Comments 样式单项 | 原生 Format All 会复制首条批注的其余字体属性，混合字号和斜体被归一；一次 Undo 可以恢复混合原值。显式支持完整格式范围或能权威核验不应变化的各条批注格式后恢复。证据 `.local/classic-comment-format-Rr8gBo/verification.json` |
| PARKED | Tools > Line Numbering | 取消正确，开启后 ODF 有行号配置，但一次 OK 增加两条历史，第一次 Undo 未移除配置。验证单次可靠撤销或原生分组后恢复。证据 `.local/classic-line-numbering-w1JYh5/verification.json` |
| PARKED | View Normal / Web mode | pinned runtime 不发布初始 PrintLayout state，dispatch 后 BrowseView state 仍为空；获得 authoritative current mode 与 guarded receipt 后恢复 |
| PARKED | View Show Whitespace | pinned runtime initial/dispatch 后都不发布 checked state；获得 authoritative state 后恢复，不用 last-click inference |
| PARKED | View Show Boundaries | pinned runtime initial 与 dispatch 后都不发布 authoritative state；获得可观察 checked state、guarded action 和 viewport confirmation 后恢复 |
| PARKED / P2 | 字数统计 Undo/Redo 后的原生总数 | 固定版和 Qt 同一 ODT、同样操作均保留旧总数，正文、原生选区及保存保护通过。固定 Core 或公开 API 能权威刷新文档总数后恢复；不从局部选区或本地正文估算。 |
| PARKED / P2 | 表格撤销后的同格上下文 | ODT 已正确恢复。生产走查点击同一格后，上下文仍未重新取得。移到正文再进表格可恢复。得到可验证的新鲜同格 identity 且无光标跳动后恢复。见 `.local/classic-table-toolbar-reference-UmSwViUY/table-dialog-dock-candidate/same-cell-undo-boundary.json` |
| PARKED | Edit > Select Text 只读选择光标 | 固定 LOK 返回 false，无当前开关状态，方向键行为没有可重复切换证据。 public LOK 能确认初始／切换状态及实际只读导航后恢复；见 `.local/classic-readonly-selection-cursor-ZQpIvSwA/verification.json` |
| PARKED | Sidebar Quick Find deck | 官方 deck 需要逐结果 identity/snippet/page grouping/navigation；当前 typed Find All 只有 aggregate count/bounds；获得 bounded result catalogue 与 navigation contract 后恢复 |
| DEFERRED | Properties Sidebar Line Spacing Custom Value | 固定版含四预设及 Custom Value。Qt 桌面 1/1.5/2 已用真实流程验证。自定义模式在可确认选区状态和原生写入后恢复。 |
| PARKED | 直接 Line Spacing 1.15 | pinned callback 未发布当前 1.15 选中状态。实际 typed Paragraph 可保存／撤销。获得同步状态及有界当前段落分发后恢复 |
| PARKED / HUMAN | Qt Quick Save As picker post-Ready 预选失效 | public Qt Quick contract 下无法可靠校正；Human 授权 production Widgets/QApplication adapter 或 Qt 提供受支持 contract 时恢复 |
| PARKED | 直接 PDF 导出的建议文件名和初始名称框焦点 | 固定版预填并选中文档基名；Qt 6.11.2 仅为已存在文件填写名称框，初始焦点在弹窗。两者 Escape 可返回正文。Qt 公开提供独立建议名称及焦点契约，或 Human 同意文件选择器边界变更后恢复。见当前 PDF 索引 |
| PARKED / P1 native history | Text from File DOCX 扩展 | 已试普通 DOCX、带页眉源及带页眉目标；有页眉的目标原有首段在原生 Undo 后消失，尽管历史条目正常；得到能独立恢复原正文的导入与 Undo 契约后恢复 |
| PARKED | Export as EPUB options | pinned runtime 忽略 typed JSON；可用的 `layout=fixed` 输出固定版式但移动当前光标到末页；在公开选项可验证且能保留可编辑上下文后恢复 |
| RESOLVED bounded v1 / historical P1 retained | Update Selected Field | `69e1c0c` 的 raw public-LOK history failure 继续作为负证据；`84d0100` 以 opaque identity + same-Core-critical-section typed receipt 闭合 bookmark-reference 普通 v1，raw generic dispatch 仍拒绝；其它 field 类型与通用 receipt 未推定完成 |
| PARTIAL / P3 repository health | Wayland clipboard roundtrip | 历史 Ctrl+C 负证据保留。当前私有 KWin 已有独立进程读回双路纯文本及反向 HTML 保存；其它 compositor、格式与宿主环境仍未验收 |
| DEFERRED / P2 | 文本与行内图片选区的跨文档粘贴 | 固定版和 Qt 均保存相同像素及行内锚定。Qt 保存多一个尾随空格和一个空段落。在普通使用中复现更实质影响，或取得有界原生格式契约后恢复 |
| PARKED / P1 native dirty | PDF Options > Selection | 固定版可选 Selection，显式私有目标确实只导出 Alpha。 clean 文档的原生 modified 却变为 true，撤销条目未增加。无目标路径也未收到文件选择器。保留 dirty/历史/身份且可独立验证选区隔离后恢复。见 `.local/pdf-selection-visible-preflight/verification.json` |
| PARKED | Table Properties > Columns 自动宽度 | 原版过渡允许操作，Undo 后 ODT 两列各漂移一个 twip。可靠原生撤销重新精确恢复列宽后恢复。 |
| PARKED | Table Properties > Table 从 Automatic 转为 Left/Right | 四次固定版试验在 Undo/Redo 后偏移列宽；取得 ODT 可证明的精确几何撤销后恢复。见 `.local/table-horizontal-alignment-visible-preflight/verification.json` |
| PARKED / P1 native history | Table Properties > Name | 固定版开放名称及单次历史，独立 ODT 证明保存前后撤销均未恢复原名。单次 Undo 可恢复原名并通过 ODT 及当前表格身份验证后恢复。见 `.local/table-name-visible-preflight/verification.json` |
| PARKED | Table Merge Undo 丢失格式 | native Core 负例；上游契约或独立高价值修复窗口出现时恢复 |
| PARKED / P1 native history | Current-cell Table Formula | 一次 Undo 移除 formula 后保留计算结果为文字；Core 修复或 public API 提供正确 history 后恢复 |
| PARKED | Optimal/Minimal table row/column sizing | pinned public LOK 无 state、receipt、history/dirty/ODF mutation；出现可验证 public path 时恢复 |
| PARKED / P1 | Table Number Format | 首次 mutation 与 Undo 正常，Redo 不恢复 ODF number style，raw command 可越过 readonly；Core/LOK 修复后恢复 |
| PARKED / P1 | Protect / Unprotect Cells | Unprotect Redo 后 cell 仍 protected，ModifiedStatus 不反映 mutation；获得正确 history/dirty 契约后恢复 |
| PARKED / P1 | Row Split / Header Rows Repeat | 首次 mutation/Undo 正常，Redo 不恢复属性，raw command 可修改 readonly；Core/LOK 修复后恢复 |
| PARKED | Image anchor state | runtime command-values 无可用状态契约；获得 authoritative native state 后恢复 |
| PARKED | Paragraph indent / spacing current state | mutation/history/ODF 已验证，但 LR/UL state 缺失或陈旧；获得 uniform/mixed query 或 Human 接受 set-only UI 时恢复 |
| PARKED / REVIEW_PENDING | 文件工作流组合测试的 Qt teardown | 旧组合和隔离换回 `083aed8` 的 Main.qml 都复现未完成创建；专项两档和相邻独立进程通过。定位组合顺序中的 Qt pending creator，或固定 Qt 提供可验证修复后恢复；原始失败和两次撤回日志见当前索引。 |
| FIXED IN TARGETED GATE | StartModule DPR1 组合工作流收尾 | `6432031` 仍在销毁时报一项未完成创建。失败计数和延迟菜单追踪已保留。侧栏按需菜单与选择器生命周期修复后，`03cb64f` 两档 DPR 分别 9/9，两个旧 Qt 警告未复现；继续由注册回归评估整个批次。 |
| PARKED / P3 | 完整 DPR1/2 并行 | 间歇 `DelegateModel::cancel` warning；定位并取得可重复零 warning 证据后恢复，不阻塞串行 gate |
| PARKED / P0 native crash | Image Crop teardown | pinned Core 进入 crop 后销毁文档 3/3 SIGSEGV；能安全退出 mode 并 teardown 后恢复，入口保持 disabled |
| PARKED | Rich Text Content Control / Chart / Frame / Text Box | preflight 得到 disabled/no-op、无 mutation 或未拥有 interactive lifecycle；获得完整 state/history/readonly/save/teardown 后逐项恢复 |
| PARKED | Comment resolve | `.uno:ResolveComment` 依赖原生 annotation-window context；Qt/LOK 可稳定建立 target context 时恢复 |
| PARKED | Track recording toggle | Phase 1 未观察到初始值。M1 隔离发行包能收到迟到的原生值。恢复条件为可验证的当前文档状态与写权限、切换确认及产品解冻 |
| PARKED | Comment edit/reply | Reply 无法建立 target；Edit 无 document Undo/Redo 且可越过 readonly；获得 stable target/history/readonly 后恢复 |
| PARKED | Writer Header/Footer | typed state/readonly/save 可用，但 Undo 后无 Redo 且 clean boundary 错误；获得可靠 history 后恢复 |
| PARKED | Page Count In Range / variable Date / fixed Time fields | pinned LOK 不发布 state，dispatch `success=false` 或无 mutation；获得 state/dispatch/history/readonly 后分别恢复 |
| PARKED | Character Highlighting mutation | state 可观察，但官方参数及兼容变体均无 mutation/dirty/history/ODF 变化；获得可复现 typed dispatch 后恢复 |
| PARKED | Writer Print | 两次受控 90 秒 LOK 调用均 timeout，无输出/队列任务；获得可重复 receipt 或 file-print contract 后恢复 |
| PARKED | Writer Print Preview | 固定版没有 native 预览 state/command values。经检视的上游与同系 Collabora 没有建立所需桌面视图契约。Online 的 downloadAs 属于导出方案。收到权威视图模式、进出回执和安全销毁契约后恢复。证据 `.local/print-preview-bounded-escalation/verification.json` |
| PARKED / HIGH lifecycle | Writer Reload | official path 跳过 dirty prompt 并替换 object shell，raw dispatch 会 wedge session；public LOK 提供 acknowledged replacement/rollback/stale-result 后恢复 |
| PARKED | Writer Repeat | public state 缺失，raw Repeat 可 mutation 但返回 `success=false`；获得 target-specific availability/history/readonly 后恢复 |
| PARKED | Heading outline / Navigator | public LOK 无 live heading catalogue，`.uno:JumpToMark` 对真实 outline 目标失败；获得 live catalogue 和可确认 caret geometry 后恢复 |
| PARKED P2 | 滚动后的可见页状态 | 八页私有生产已显示第 7 页正文，状态栏仍为 Page 1 of 8。现有 Worker/MATCHED runtime 诊断使用第 7 页的 native y=97028 并实际绘制，仍无新页码事件。获得权威并及时更新的可见页范围后恢复，保留现有 typed Go to Page 和 caret 语义。证据见 `.local/word-count-live-product-lR192QOy/next-find-toolbar/next-visible-diacritics/followup-narrow-feedback/followup-desktop-sidebar-edge/followup-narrow-sidebar-menu/followup-narrow-horizontal-ruler/visible-page-status-preflight/native-status.json` |
| PARKED / P0 native crash | Page Style / orientation | pinned LOK `.uno:ToggleOrientation` 第一次 writable 调用便 SIGSEGV；Core 不再崩溃且有可验证 history/save 或 bounded dialog transport 后恢复 |
| DEFERRED P2 | Continue Numbering availability | Core 不发布 previous-list state；v1 只在 observed current-list context 启用，获得 authority 后再提高精度 |
| DEFERRED P2 | New Writer Undo-all dirty 精度 | Core clean 后仍有 application unconfirmed edits；只有能区分当前 epoch 编辑且不漏报时恢复 |
| DEFERRED | Advanced Search | literal Find/current Replace/Replace All/Find All、重音匹配、Find-and-Replace regex Find/Find All/Replace/Replace All 及单段 regex `Current selection only` (`Find All` / `Replace All`) v1 已闭合；`Current selection only` 下的 `Find Next`/`Find Previous`/单步 `Replace`、跨段落/多范围选区（含跨段 `^$/$` 替换）、保护与复杂选区按独立安全边界预检与调度 |
| DEFERRED | Comment / Bookmark / Reference / Hyperlink advanced management | 相应 bounded v1 已闭合；author/thread/rename/protection/internal target 等按用户价值拆分后再调度 |
| DEFERRED P2 | Bookmark Delete same-content refresh | generation 理论上可使 safe no-op 进入 quarantine；未复现数据丢失或错删，有常见路径实证后恢复 |
| PARKED | Hyperlink removal target identity | public LOK 无 stable current-hyperlink identity；能独立证明 exact target 后恢复，不从文字/URL 猜测 |
| DEFERRED | Nested/protected/complex table selection | 单层普通路径 v1 已闭合；出现 P1 用户证据时提升 |
| DEFERRED P2 | Table cell background / vertical-alignment current state | action-only v1 已闭合；当前颜色/checked state 在 Redo/reopen 或 callback 中不可靠，获得 native state 后恢复 |
| DEFERRED | Full Special Character / TOC management | bounded insertion v1 已闭合；高级搜索、管理、更新/删除等在收益高于新能力时恢复 |
| PARKED | View > Show resolved comments (.uno:ShowResolvedAnnotations) | REASON: 固定 LibreOffice 25.8.3.2 `SwPostItMgr::PaintTile`（`PostItMgr.cxx:1259-1283`）在 LOK tiled 模式下不渲染右侧边栏批注卡片且不检查 `mbShow`（`probe hiddenHash==shownHash: true`，所有捕获 PNG 右侧批注栏为空白灰底），同时 `.uno:ViewAnnotations` 保持全部批注不变，导致开关对画布、Comments 侧栏及 Navigator 均无任何可见效果；已尝试安全路径（`ResolvedCommentsSessionState`/`ResolvedCommentsWorkerState`、菜单 `[19]`、readonly/0-comment/epoch 防线、DPR1/DPR2/`--gui-only` 状态验证，未提交变更已干净回退）。RESUME WHEN: 实现基于 `LOK_FEATURE_NO_TILED_ANNOTATIONS` 的客户端画布批注卡片渲染，或固定 Core `SwPostItMgr::PaintTile` 支持按 `mbShow` 过滤渲染边栏批注卡片。证据见 `.local/show-resolved-comments-preflight/negative-evidence.json` |
| PARKED | Format > Text 剩余字符开关 (.uno:UnderlineSingle / .uno:UnderlineDouble / .uno:SmallCaps / .uno:Overline) | REASON: 固定 LibreOffice 25.8.3.2 `GetKitUnoCommandList()`（`unoctitm.cxx:1177-1457`）与 `doc_getCommandValues()`（`init.cxx:6718-6925`）均未收录上述 4 项，`doc_iniUnoCommands()`（`init.cxx:3952-3968`）不绑定其 dispatch 状态，导致 `lok_init_2` 实证探针在加载、选区、词内光标、开关切换、混合选区、Undo/Redo 与 `LoadReadonly=true` 全场景下 `LOK_CALLBACK_STATE_CHANGED` / `sendUnoStatus` 均为 `<UNOBSERVED>`、`getCommandValues` 为 `<NULL>`；`.uno:Underline=true/false` 合并混淆单/双下划线而无法区分，`SmallCaps` 与 `Overline` 无任何状态回调；另一方面 Core ON/OFF 切换、词内光标、混合收敛、Undo/Redo、`LoadReadonly` 拒绝、零对话框（含 bare `nullptr` `.uno:Overline` 经 `svx.sdi:8992` `Toggle=TRUE` 直接切换）与 ODF `<style:text-properties>` 均 PASS。依据 `commands/CommandRegistry.cpp:1418` 与 `PARA-010`（`.uno:SpacePara115`）先例，作为可勾选切换开关 `PARKED`。RESUME WHEN: `GetKitUnoCommandList()` / `sendUnoStatus` 发布各自独立原生激活态，或 Human/产品明确授权以 `checkable = false` 非勾选动作项接入（`.uno:Overline` 仅限 bare `nullptr`）。证据见 `.local/classic-format-text-preflight/preflight-negative-evidence.json` |
| PARKED | Table > Size > Distribute Columns Evenly (.uno:DistributeColumns, TABLE-024) | REASON: 2026-12-01 固定 LibreOffice 25.8.3.2（`BuildId 8ca8d55c161d602844f5428fa4b58097424e324e`，`SAL_LOK_OPTIONS=unipoll:compact_fonts`）20 例 Step-a unipoll 实证探针（`.local/classic-table-toolbar-preflight/preflight-evidence.json`，SHA256 `e1f990d5ad259351459592f8a95354b13dfc14d6d8aa39a0a864c05e11f4fa8c`）证实：(1) `DC-P2` 单列多行选区（`EntireColumn` `A1+A2`）触发伪 `SwUndoAttrTable`（`UndoCount 0->1`、`ModifiedStatus=true`）并使 Col A/B 永久漂移 `1.01` twip（`1928.02->1927.01`、`5782.03->5783.04`）；(2) `DC-P3a`（整表 3 列）与 `DC-P3b`（2 列选区）撤销后均出现 `1.01` twip 列宽漂移（`undoneEqualsBaselineSemantic=false`，与既有 Table Properties 自动列宽 1-twip 撤销漂移同源），`DC-P3c` 相对宽表撤销改写 `style:rel-column-width`（`13107*->1542*`）；(3) `GetKitUnoCommandList()` 与 `getCommandValues` 均缺省且 `FastCall=TRUE` 无操作亦报 `success=true`。已尝试安全路径：7 例实测（`DC-P1..P5`）及 `DocumentSession`/`LibreOfficeWorker` 双层 raw `.uno:DistributeColumns` 拒绝；`.uno:OptimizeTable` 工具栏下拉保持未接通禁用。RESUME WHEN: 维护中的 25.8 兼容 Core 修复 `SwUndoAttrTable` 1.01-twip 列宽撤销漂移与单列伪撤销（或暴露权威多列选区状态与 0-twip 精确 ODF Undo/Redo/reopen 契约）。 |
| PARKED | Table > Merge Table (.uno:MergeTable, TABLE-025) | REASON: 2026-12-01 同批 Step-a unipoll 实证探针（`.local/classic-table-toolbar-preflight/preflight-evidence.json`，SHA256 `e1f990d5ad259351459592f8a95354b13dfc14d6d8aa39a0a864c05e11f4fa8c`）证实三重 public LOK 阻塞：(1) `MT-P4`（三相邻表中段 `bPrev=true && bNext=true`）触发原生 VCL 同步模态 `SwMergeTableDlg`（发出 2 条 `LOK_CALLBACK_WINDOW` `unique_id="MergeTableDialog"`、`jsDialogCallbacks=0`），在 `postUnoCommand` 内重入 248 次 `pollCb` 直至 5 秒 watchdog 退出（`rc=124`），直接卡死 `lm-lok-worker`；(2) `MT-P1`/`MT-P2`（两相邻表）因 `tabsh.cxx` 缺 `bCallDone` 在真实合并时仍回报 `success=false`，且单次 Undo 为 `Table2` 注入伪 `<table:table-header-rows>`（`hasHeaderRows=true/headerRowCount=1`，`undoneEqualsBaselineSemantic=false`；`MT-P1` Redo/重开延续伪表头）；(3) `GetKitUnoCommandList()` 与 `getCommandValues` 均无 `CanMergeTable` 相邻表状态。已尝试安全路径：5 例实测（`MT-P1..P5`）及 `DocumentSession`/`LibreOfficeWorker` 双层 raw `.uno:MergeTable` 拒绝（独立于既有 `TABLE-010` `.uno:MergeCells`）。RESUME WHEN: 维护中的 25.8 兼容 public LOK 暴露权威 `CanMergeTable` 相邻状态、无阻塞 JSDialog 或类型化合并方向参数（消除 `SwMergeTableDlg` 同步 VCL 挂起），且 Undo/Redo 保持精确 ODF 结构无伪表头污染。 |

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
