# 当前产品仪表盘

`AUTONOMOUS_DEVELOPMENT: ENABLED`。本文件只保存当前恢复所需的事实和指针；历史法证材料位于
Git 历史、领域文档和 ignored `.local/`，不在这里重复展开。状态日期：**2026-11-03**。

当前执行边界：`SAFE SOURCE DEVELOPMENT: ACTIVE`；批量 `HOST GUI/FCITX TEST EXECUTION: FROZEN`；
测试自有的 private KWin/Wayland `GUI VALIDATION: AUTHORIZED`；`HOST ZERO-INTERFERENCE: NOT VERIFIED`。
Human 正在使用的宿主活动窗口、宿主 session bus 和宿主 Fcitx 不是自动化目标。private gui-only run 必须
由 harness 拥有 bus、XDG/HOME、profile、Wayland socket、EIS input 和截图目标，且不启动 Fcitx。

## 仓库与架构

`main` 是 Qt 6 / Qt Quick / C++ / LibreOfficeKit Writer 正式开发主线；
`archive/flutter-prototype` 是 Flutter 最终归档；`ui-previews` 是独立视觉证据分支。
架构状态 **ACCEPT WITH CONDITIONS**，Classic / Writer 整体仍为 **PARTIAL**。
活动开发引用：`origin/main`

| 长期独立引用 | 已验证 HEAD |
| --- | --- |
| origin/main | `963bb652a55c644adad04fccac97b323cec735b8` |
| origin/archive/flutter-prototype | `56e05c2398e96569ac41e5e29dd7725253abb5cf` |
| origin/ui-previews | `516f245e99dee107fbb0ea828658020de1ce5980` |

`origin/main` 是活动引用，恢复时必须 fetch 后读取，不能把本文件中的旧 SHA 当远端事实。
表中 main SHA 是本 checkpoint 开始前的 fetch 基线；当前产品/测试/文档提交可作为其正常后代。
下面的应用 source 是验证 checkpoint；后续仅文档提交可以是其正常后代。未知竞争或回退仍失败。

## 最新产品 checkpoint — Classic Help > LibreOffice Modern Help

最新验证应用 source：`7e5b94104252e5ae9352ccfad386ff0330c2ef2f`；最新验证记录：
`.local/classic-help-index-exact-7e5b941/verification.json`。Writer 25.8.3.2 官方
`sw/uiconfig/swriter/menubar/menubar.xml` 保留 `.uno:HelpIndex` 的原始 Help 菜单身份与顺序；
Qt 应用层现在从原 Classic 入口打开固定 25.8 Writer 帮助，English 指向
`en-US/text/swriter/main0000.html`，简体中文指向 `zh-CN/text/swriter/main0000.html`。
这是应用拥有的外部 URL 路由，不伪造 raw UNO dispatch；系统拒绝打开时使用 Qt i18n
通知，不改变文档状态。

exact source 的 DPR1 / DPR2 各 **3/3 PASS**，各 3 张 PNG，`qmlWarnings=[]`；覆盖英文鼠标、
中文键盘、无文档与只读文档，并验证完整 URL、焦点/Accessible enabled、popup 关闭、
epoch、dirty、Undo/Redo 与原文件字节不变。两次 exact run 均由 private offscreen harness
拥有 bus/XDG/HOME/profile，未启动或观察 Fcitx，所有 owned process 已清理。首次 working-tree
调用因 Qt Test 输出目录尚未创建而在进入测试前失败，负证据保留；建目录后通过。
完整 Help 菜单、Classic 视觉一致性和外部 Reviewer/Human 验收继续 **PARTIAL /
REVIEW_PENDING**。本次因 Human 停电前明确要求，在保存 checkpoint、远端同步和本轮进程清理后
停止，不重排下一任务。

## 上一产品 checkpoint — desktop text-context side cascade

上一验证应用 source：`66036824ee11ddffc34ad6c8d3dbdd5172bf025b`；产品提交：
`b5ec5b68c697a64cf05bb09fd741e125f861cbbb`；上一验证记录：
`.local/classic-context-side-cascade-exact-6603682/verification.json`。固定 Writer 25.8.3.2
`text.xml` 的 Character、Paragraph、Paste Special 等桌面子菜单现在复用已验证的 Classic
side-cascade 表现：父菜单保持可见，150 ms hover 不抢键盘焦点，Right / Left / Escape 保持逐层
打开与返回；310 logical px 文本上下文宽度保留完整标签和快捷键。390 px 窄屏仍使用原 Back/title
fallback；命令顺序、Registry、enabled/checked authority 和 dispatch 没有改变。

强验证先真实暴露 `babe10d` 遗留的空 Styles `ListView` 测试定位，以及 About 在关闭文档后把缓存
runtime identity 显示成活动 Writer engine 的顺序依赖错误。source `0e0b196` 恢复当前渲染菜单列表；
source `6603682` 保留底层诊断 identity，但只在 document ready 时向 About 展示，并以先打开/关闭受控
文档的回归覆盖该边界。exact source 的 DPR1 / DPR2 相关矩阵各 **10/10 PASS**、各 20 张 PNG、
`qmlWarnings=[]`；完整 Design Lab **214 PASS / 1 known Save As failure / 1 expected fullscreen skip**、
922 张 PNG、`qmlWarnings=[]`；Shared Core Smoke **11/11 PASS**。此前 720 秒 run 的 Styles/About/
Save As 失败与 timeout、三次错误 focus 测试假设、首次 About 补测编译失败均作为负证据保留。
Foundation Safety **29/29**、Logic Hardening **79/79** 属于产品 source `b5ec5b6` 的同批强门；
后续 About 变更只触及应用呈现层并由 exact full Design Lab / Core Smoke 覆盖。native Fcitx
**NOT RUN / HUMAN-GATED**；全部 GUI 使用 test-owned bus/XDG/HOME/profile，未启动或观察 Fcitx，
`hostZeroInterferenceVerified=false`。

固定外部 Reviewer 在证据发送前发生 Chrome debugger detach，实际没有发送文字或附件；状态保持
**REVIEW_PENDING**，不能声称独立视觉复审。当前 Active Milestone 仍为
**Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）**；该结构切片已退出，
下一 READY 必须重新从正式 Classic 可见面按用户价值排序。

## 上一产品 checkpoint — Classic text-context Quick Styles

上一验证应用 source：`babe10d6d9db1e8d9db6bac11b1406fdb2acc65f`；上一验证记录：
`.local/classic-context-quick-styles-exact-babe10d/verification.json`。固定 Writer 25.8.3.2
`text.xml` 在正式文本右键菜单中定义 Character / Paragraph 两个子菜单；固定
`WriterCommands.xcu` 为其中 5 个 CharacterStyles 与 5 个 ParagraphStyles identity 提供
typed `StyleApply` TargetURL。production 只为这两个 occurrence 复用既有 native catalogue、typed
application 与 epoch/context guard；无 typed target 的 `QuotationsParStyle` 仍可见 disabled，
NumberingStyles 没有被顺带提升。

真实右键 workflow 以 mouse 应用 Heading 2、以 keyboard 应用 Strong Emphasis，并验证 native
state、focus、Accessible radio semantics、Undo/Redo、dirty、save/reopen 与 readonly。exact HEAD 的
DPR1 / DPR2 各 **5/5 PASS**、各 11 张 PNG、`qmlWarnings=[]`；reference model **5/5 PASS**；
Shared Core Smoke **11/11 PASS**。首次运行在 Popup 打开前查找虚拟化 ListView 而安全失败，
未触发产品动作；修正为等待真实 Popup 后一次通过，负证据保留。完整 CTest **NOT RUN**
（Feature budget）；native Fcitx **NOT RUN / HUMAN-GATED**。全部 QGui 使用 test-owned
bus/XDG/HOME/profile，未启动或观察 Fcitx，`hostZeroInterferenceVerified=false`。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
该右键可见 workflow 的 bounded v1 已退出；下一 READY 继续从正式 Classic 可见面按用户价值重排。

## 上一产品 checkpoint — Classic Styles menu Quick Styles

上一验证应用 source：`2341474d7bb6eb32550579e831bba793529f76cc`；上一验证记录：
`.local/classic-quick-styles-exact-2341474/verification.json`。键盘同步测试 source：
`87a4f4950bf99aded73858d2d398ee0280eede3c`。固定 Writer 25.8.3.2
`WriterCommands.xcu` 将 Styles 菜单的 9 项 paragraph Quick Styles（含 Horizontal Line）和
5 项 character Quick Styles 定义为带 `Style:string` / `FamilyName:string` 的
`.uno:StyleApply` TargetURL。production Classic 现在保留官方 identity、顺序和 radio 呈现，
但只在 target 精确存在于 live `ParagraphStyles` / `CharacterStyles` catalogue 且既有 typed command
可用时启用；菜单关闭后的 dispatch 另有 document epoch / text-context generation guard。
`NumberingStyles`、文本右键菜单 occurrence 与完整 Style manager 没有被顺带提升。

真实 UI 以 mouse 应用 Title、以 keyboard 应用 Strong Emphasis，并验证 native state、focus、
Accessible radio semantics、Undo/Redo、dirty、save/reopen、readonly 与 stale document switch；
Character current/mixed identity 仍不从 paragraph-only callback 猜测。exact application source 的
DPR1 / DPR2 相关路径各 **7/7 PASS**、各 8 张 PNG、`qmlWarnings=[]`；相邻 Styles workflow
**4/4 PASS**、9 张 PNG；native paragraph/character contract **4/4 PASS**；reference model
**5/5 PASS**；Shared Core Smoke **11/11 PASS**。首次 preflight 漏传固定 runtime 而 fail closed；
两次 Return 同步失败证明虚拟化 row 尚未取得 active focus，最终测试要求真实 row focus + enabled
后通过，负证据均保留。完整 CTest **NOT RUN**（Feature budget）；native Fcitx **NOT RUN /
HUMAN-GATED**。全部 QGui 使用 test-owned bus/XDG/HOME/profile，未启动或观察 Fcitx，
`hostZeroInterferenceVerified=false`。

**当时 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
该可见 workflow 的 bounded v1 已退出；下一 READY 继续从正式 Classic 可见面按用户价值重排，
不得由相邻 style/UNO catalogue 自动生成。

## 上一产品 checkpoint — Classic Styles > Styles

上一验证应用 source：`3dfee83a2e36791dc1862c848a279d8bc116b25d`；上一验证记录：
`.local/classic-manage-styles-exact-3dfee83/verification.json`。固定 Writer 25.8.3.2
`GenericCommands.xcu` 将 Styles 菜单末项 `.uno:DesignerDialog` 定义为显示 Styles Sidebar；
`viewfrm.cxx` 的 `SID_STYLE_DESIGNER` handler 同样先显示 Sidebar，再选择
`StyleListPanel`。production Classic 现在在官方顺序和 identity 下复用已验证的 Styles deck，
不发送 guessed UNO，不改变 document epoch、dirty 或 history；官方默认隐藏的
Formatting toolbar occurrence 仍保持隐藏。

exact-source DPR1 / DPR2 的 `View > Styles` 与 `Styles > Styles` mouse/keyboard 各 **4/4 PASS**，
相邻真实 Styles workflow **3/3 PASS**，Shared Core Smoke **11/11 PASS**，
reference model **4/4 PASS**，`qmlWarnings=[]`。首次工作树运行因 stale menubar scene
coordinate 和虚拟化 delegate 定位方式失败 **0/4**，负证据继续保留。所有 QGui 均使用
test-owned bus/XDG/HOME/profile；未启动或观察 Fcitx，native Fcitx **NOT RUN /
HUMAN-GATED**，`hostZeroInterferenceVerified=false`。完整 Style manager、其它四个 family、完整
Classic / Writer 与 Human/固定 Reviewer 视觉验收仍为 **PARTIAL / REVIEW_PENDING**。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
该 GUI-first Task 已退出；下一 READY 必须重新从正式 Classic 可见面按用户价值排序，
不从隐藏 UNO/LOK 清单生成。

## 上一产品 checkpoint — Classic Help > About

该 checkpoint 验证应用 source：`0ebb8a65f66b96dafe729917d3c4c689c11e2692`；历史验证记录：
`.local/classic-about-exact-0ebb8a6/verification.json`。DPR1 / DPR2
证据分别位于 `.local/classic-about-exact-0ebb8a6-dpr1/` 与
`.local/classic-about-exact-0ebb8a6-dpr2/`，Shared Core Smoke 位于
`.local/core-smoke-about-exact-0ebb8a6/`。官方 Writer 25.8.3.2 的
`aboutdialog.ui` / `about.cxx` 证明 About 是应用级 modal：标题为
`About %PRODUCTNAME`，Close 初始获得焦点，并显示版本、build、UI 与 locale 信息。
production Classic 保留 `.uno:About` 的官方 identity / order，但由 Qt 应用层打开真实
`LmAboutDialog`，不伪造 UNO dispatch。无文档时显示应用版本、Qt Quick 与 UI locale；
文档 ready 时再显示 manifest-bound Writer engine/build。原始 LOK JSON 只在 presentation
boundary 解析，Build 按官方视觉边界缩写而 Accessible name 保留完整 identity。

exact-source DPR1 / DPR2 各 **3/3 PASS**、各三张 1280×800 / 2560×1600 PNG，
`qmlWarnings=[]`；mouse / keyboard、Close focus / Accessible、`en/zh_CN` live switch、
no-document / readonly、modal shortcut suppression、document focus restore、epoch、dirty、
Undo/Redo 与文件 byte identity 均通过。Shared Core Smoke **11/11 PASS**；Design Safety
**10/10 PASS**。首次 Design Safety 两次因漏传 fixture/runtime 在 `initTestCase()` fail closed，
随后完整受控环境通过；既有 manifest runtime `libcurl` warning 与预期 helper-crash cleanup
warning继续保留。完整注册 CTest **NOT RUN**（Feature blast radius）；native Fcitx
**NOT RUN / HUMAN-GATED**；所有 QGui 都使用 test-owned bus/XDG/HOME/profile，未启动或观察
Fcitx，`hostZeroInterferenceVerified=false`。

About bounded v1 已退出；Help Index 与其余 Help 动作仍 disabled。当前 Active Milestone
与最新 READY 见上方 checkpoint。

## 上一产品 checkpoint — Classic `%PRODUCTNAME` presentation expansion

该 checkpoint 验证应用 source：`bbd379a1fa63587d0ecbaba745097e6cf8e9cb05`；验证记录：
`.local/product-name-task/exact-bbd379a/verification.json`。Writer 25.8.3.2 在官方 Help
标签中保留 `%PRODUCTNAME`，`officecfg/registry/data/org/openoffice/Setup.xcu`
又证明产品名属于 runtime configuration。production Classic 因此不修改
`ClassicReference.js` 或 official command inventory，而只在 Qt presentation boundary 用
`QGuiApplication::applicationDisplayName()` 将令牌展开为 `LibreOffice Modern`。Help 菜单
在该历史 source 显示 `LibreOffice Modern Help` 和 `About LibreOffice Modern`；当时两个动作
均 disabled，Accessible name 同步展开并保留 `not implemented` 语义。About 的后续真实实现见上方
最新 checkpoint。

exact-source DPR1 / DPR2 相关工作流各 **3/3 PASS**，各 3 张 PNG，
`qmlWarnings=[]`；1280×800 / 2560×1600 实图已检查两个完整标签、焦点选中与
裁剪边界。DPR2 仍复现既有 `DelegateModel::cancel: index out range 15 7`
raw warning，故不声称 warning-free。排除且仅排除 Human-gated native Fcitx 的完整
registered gate 为 **36/37 suites**；Design Lab **209 PASS / 1 known Save As failure /
1 intended skip**，新 workflow 在完整矩阵内 PASS。既有 Qt Quick Save As post-Ready
picker 失败没有 retry、skip 或放宽断言。所有 QGui 均使用 test-owned
bus/XDG/HOME/profile，没有启动或观察 Fcitx；native Fcitx **NOT RUN /
HUMAN-GATED**，`hostZeroInterferenceVerified=false`。

该历史 checkpoint 只退出产品名令牌可见断点；当前 Active Milestone 与 About 状态见上方最新
checkpoint。完整 Help / Classic 与 Human/固定 Reviewer 验收仍为
**PARTIAL / REVIEW_PENDING**。

**View > View Images and Charts native contract preflight：PARKED。** 官方
`swriter.sdi` / `_viewsh.sdi` 证明 `.uno:ShowGraphics` 是 `AutoUpdate=TRUE`、
`ReadOnlyDoc=TRUE` 的 Writer view option，由 Core `ExecViewOptions` / `StateViewOptions`
拥有语义。固定 runtime 的 typed `ShowGraphics:boolean` 在可写和真实
`EditDoc=false` 只读 ODT 上都能使图片 tile 消失并精确恢复，dirty 始终
false，Undo/Redo 始终为零。但 pinned public LOK 的 `GetKitUnoCommandList()`
未包含 `ShowGraphics`；60 秒初始监听及两次 action 均无 state callback，
`getCommandValues()` 为空，receipt 在真实变化后仍报 `success=false`，Core 也不发
tile invalidation。因此不能安全初始化、恢复或确认官方 checked toggle，现有
View 入口保持 disabled，不用默认值或 optimistic UI 冒充 native state。ignored 索引：
`.local/show-graphics-preflight-2026-11-03/verification.json`。**RESUME WHEN：** 受维护的
25.8-compatible public LOK 发布 enabled/boolean state，并可有界确认 tile refresh、
readonly 与 helper restart；不为此扫描相邻 View 命令。

## 上一产品 checkpoint — Classic Help > Search Commands

该 checkpoint 验证应用 source：`16f8636abc8a618ff9250314ced8fec5191dbbb6`；验证记录：
`.local/search-commands-task/exact-16f8636/verification.json`。Writer 25.8.3.2
`sw/uiconfig/swriter/menubar/menubar.xml` 在 Help 菜单的原顺序 4 提供 `.uno:CommandPopup` /
`Search Commands`。production Classic 保留该官方 identity 与位置，并打开已有的
Qt `LmCommandPalette` / `CommandSearchModel` / `CommandRegistry` 工作流；没有伪造
UNO `CommandPopup` 后端。exact-source DPR1 **4/4 PASS**，DPR2 **3/3 PASS WITH
QUALIFICATION**，Shared Core Smoke **11/11 PASS**；DPR2 保留既有
`DelegateModel::cancel` warning。

## 上一产品 checkpoint — Classic View > Show Tracked Changes official alias

该 checkpoint 验证应用 source：`58ec34acef71d03760308d274608fabfca2e155d`；验证记录：
`.local/view-tracked-changes-task/exact-58ec34a/verification.json`。Writer 25.8.3.2
`WriterCommands.xcu` 明确把 View 菜单的 `.uno:ViewTrackChanges` 以 `TargetURL`
指向 `.uno:ShowTrackedChanges`。production Classic 现在在原官方 View 位置保留
`Show Tracked Changes` 标签，并复用已验证 typed/native-backed
`writer.showTrackedChanges` 的 availability、checked state 与 dispatch；没有新增 raw UNO、
IPC 或后端能力。原 Edit > Track Changes 和 Track Changes toolbar 路径继续有效。

exact-source DPR1 / DPR2 各 **3/3 PASS**、各 6 captures、`qmlWarnings=[]`，实际 PNG
已检查菜单层级、官方标签、checked 与生产 surface；mouse / Return、focus、
Accessible、readonly、dirty/history 不变均通过。同一 native tracked-visibility workflow
**3/3 PASS**，覆盖 stale/duplicate、save/reopen 与 helper kill/restart；其中预期的 helper kill
保留 shutdown acknowledgement warning。Shared Core Smoke **11/11 PASS**，application/QML cache
build **PASS**。所有 QGui 使用 test-owned bus/XDG/HOME/profile；native Fcitx **NOT RUN /
HUMAN-GATED**，`hostZeroInterferenceVerified=false`。完整 Review / Classic 与 Human/Reviewer 视觉验收
继续 **PARTIAL / REVIEW_PENDING**。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
该 GUI-first Task 已退出；下一 READY 必须再从正式 Classic 可见面按用户价值排序，
不把相邻 View/UNO 命令自动形成 backlog。

## 上一产品 checkpoint — Classic View > Toolbars bounded v1

该 checkpoint 验证应用 source：`1184215cbdaddcde52145d158341e8ad66f809f1`；验证记录：
`.local/classic-toolbars-task/exact-1184215/verification.json`。官方 25.8.3.2
`.uno:AvailableToolbars` 现在为三条 Qt 实际拥有的 Writer toolbar 提供 checked submenu：
`Formatting`、`Standard`、`Track Changes`。条目使用官方 `WriterWindowState.xcu` UIName、
resource identity 与本地化名称排序；mouse/Return/Space 均改变真实 toolbar band allocation，菜单关闭后
恢复文档焦点。隐藏命令不会改变 Registry、文档 dirty/history 或 readonly，画布会取回释放的高度。
完整任意安装 toolbar、Configure/Restore/Lock 与跨启动持久化继续 **PARTIAL**，未伪造。

exact-source DPR1 / DPR2 相关矩阵各 **3/3 PASS**、各 11 captures、`qmlWarnings=[]`，实际 PNG 已检查
菜单层级、勾选、默认与 customized toolbar allocation。Shared Core Smoke **11/11 PASS**。排除且仅排除
Human-gated native Fcitx 的完整注册 gate 为 **36/37 suites**；完整 Design Lab **208 PASS /
1 known Save As failure / 1 intended skip**，新 workflow 在完整矩阵内 PASS。所有 QGui 均由 harness
拥有 private bus/XDG/HOME/profile；native Fcitx **NOT RUN / HUMAN-GATED**，
`hostZeroInterferenceVerified=false`。首次 targeted run 漏传 `LM_LO_RUNTIME` 而在 document ready 前
失败，作为环境负证据保留，不计产品失败。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
本 Feature 与 scrollbars 组成的 view-shell Product Batch 已完成 machine checkpoint；固定 Reviewer
batch review 仍 `REVIEW_PENDING`，不阻塞下一项独立 GUI-first READY。

## 上一产品 checkpoint — Classic document scrollbars bounded v1

该 checkpoint 验证应用 source：`ffc03ac3ec84aa9284a7c2f3298943b2affbd15f`；验证记录：
`.local/classic-scrollbars-task/exact-ffc03ac/verification.json`。官方 `View > Scrollbars` 中水平/垂直两项
现在控制 Classic desktop 的真实 viewport scrollbars：它们绑定 document content dimensions
与 scroll offsets，mouse drag 真实滚动文档，隐藏后归还画布宽/高。原官方 identity、
顺序和 reference data 不变，实现不发送 guessed raw UNO。

exact-source DPR1 / DPR2 专项各 **3/3 PASS**、各 6 PNG、`qmlWarnings=[]`，覆盖
menu mouse/keyboard、checked state、真实 thumb drag、focus、readonly、dirty/history 不变与
`en/zh_CN` Accessible retranslation。Shared Core Smoke **11/11 PASS**。排除且仅排除
Human-gated native Fcitx 的完整注册 gate 为 **36/37 suites**；唯一失败是既有
Qt Quick Save As post-Ready picker。完整 Design Lab 为 **207 PASS / 1 known failure /
1 intended skip**、901 captures、零 QML warning。所有 QGui 均由 harness 拥有 private
bus/XDG/HOME/profile；native Fcitx **NOT RUN / HUMAN-GATED**，
`hostZeroInterferenceVerified=false`。状态跨启动持久化、完整 Classic visual parity 与
Human/Reviewer 验收仍 **PARTIAL / REVIEW_PENDING**。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
scrollbars bounded v1 已退出；下一 READY 必须重新从正式可见 Classic 产品面按 GUI-first
排序，不从隐藏 UNO/LOK 库存生成队列。

## 上一产品 checkpoint — Character Styles native application bounded v1

该 checkpoint 验证应用 source：`226704eda54e7fca00fd57c606a33b6e4f63f897`；该 checkpoint 验证记录：
`.local/character-style-feature/exact/verification.json`。生产 Styles deck 的官方 Character family 不再是 disabled
fixture：它读取固定 Writer 25.8.3.2 `getCommandValues(.uno:StyleApply)` 返回的 live
`CharacterStyles` catalogue，只接受精确 native member，并通过 typed
`FamilyName=CharacterStyles` application path 修改真实选区。公开 `StyleApply` callback 仍只提供
representative paragraph style，因此 Character rows 明确不伪造 current/mixed highlight；New/Delete
也继续仅属于 Paragraph family。Frame、Page、List、Table 仍可见 disabled。

exact-source native targeted 与 Classic Sidebar targeted 在 DPR1、DPR2 均 **PASS**；真实 UI 覆盖
Return、double-click、focus restoration、Accessible name/description、`en/zh_CN` runtime
retranslation 与 PNG，DPR2 图为 2880×1800。完整 `writer-formatting` **160/160 PASS**，包含
catalogue、selection/context、epoch/generation、unknown identity、readonly、dirty、Undo/Redo、
save/reopen、helper crash/restart；独立 ODF oracle 确认两个 `Strong Emphasis` text span。
初始完整注册 CTest 排除且仅排除 Human-gated native Fcitx 后为 **35/37 suites PASS**：除既有
Qt Quick Save As post-Ready picker 外，Design Lab 还暴露“只有 Paragraph family 可用”的 stale test
assumption；private-KWin Full Screen Exit 首次退出后仍报告 `FullScreen`。test harness source
`c1c44edcc169d4771616a32c9c8c84a873d938be` 修正该断言后，完整 Design Lab 为
**207 PASS / 1 known Save As failure / 1 intended skip**；Full Screen 同一注册测试的一次有界复现
**PASS**，故 qualified aggregate inventory 为 **36/37**，只剩既有 Save As。两次初始失败均继续作为
negative evidence，不以后继 PASS 抹除。Shared runtime/foundation/render/table/smoke 均通过。

所有 QGui 均由 harness 拥有 private bus/XDG/HOME/profile；DPR1/2 targeted 使用 offscreen，
Full Screen 使用 private KWin，均未启动或观察 Fcitx。native Fcitx **NOT RUN / HUMAN-GATED**，
`hostZeroInterferenceVerified=false`。current/mixed Character style identity、Character style
create/delete/edit、filters/previews 与其它四个 family 继续 **PARTIAL / NOT IMPLEMENTED**；完整
Classic 视觉验收仍 **REVIEW_PENDING**。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
Character Styles existing-style application bounded v1 已退出；下一 READY 必须重新从正式可见
Classic 产品面按 GUI-first 排序，不把相邻 style catalogue 或 UNO/LOK 能力自动提升为工作队列。

## 上一产品 checkpoint — 启动即可编辑的空白 Writer

上一验证应用 source：`c533fbe1f455fe97dfdb49b8b2144fdd28c7e779`；上一验证记录：
`.local/default-writer-feature/exact-c533fbe/verification.json`。无位置参数的正式启动现在通过
已有 guarded New Writer workflow 自动建立一个真实 `Untitled 1` 文档；显式文档路径仍只
打开该文档，Design Lab 仍保持 fixture 启动契约。此路径没有另造 session/UNO 快捷方式，
复用 document epoch、dirty/history、save/reopen 和 helper lifecycle 保护。

exact-source private-KWin production journey `20261103-064932-4f826c1ac5` 在页状态 ready 后
观察到 Writer canvas 已获得焦点，无需点击 New 或画布；真实 EIS 输入
`Startup typing probe` 后，画布和状态栏显示 `3 words, 20 characters`。生产截图
SHA256 `fbeb65fc…991869d`。完整注册门禁（排除且仅排除 Human-gated native
Fcitx）为 **36/37 PASS**；唯一失败是长期 `PARKED/HUMAN` 的 Qt Quick Save As
post-Ready picker。Design Lab **207 PASS / 1 known failure / 1 intended skip**，Foundation
**29/29**，Writer Formatting **159/159**，Logic Hardening **79/79**，Shared Core Smoke
**11/11**。早期漏传 runtime/fixture、过早读取 focus 及错误 evidence 路径的失败均保留，
没有被后续 PASS 覆盖。

所有 GUI 运行由 harness 拥有 private bus/XDG/HOME/profile；黑盒路径额外拥有 private
KWin/EIS/Spectacle，不启动、观察或修改 Fcitx，不捕获宿主活动窗口。
`hostZeroInterferenceVerified=false`、native Fcitx **NOT RUN / HUMAN-GATED**。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
启动可编辑 workflow bounded v1 已退出；完整 Classic/Writer 与 Human/Reviewer 验收未完成。
下一 READY 需重新从正式可见 Classic 产品面按 GUI-first 排序，不从隐藏 UNO/LOK 清单生成。

## 上一产品 checkpoint — Classic no-document startup copy

上一验证应用 source：`7819e81c9e9c5a90a6f95516a84fd7dc9b05e157`；上一验证记录：
`.local/startup-state-task/exact-7819e81/verification.json`。source-blind private-KWin production journey
`20261103-053613-59ff89d34d` 从可见 GUI 连续完成 New、英文输入、字体/字号、Bold、Undo/Redo、Center、
Edit/Insert/Table 菜单、2×2 表格编辑、Save 与 Close；未观察到 P0/P1。该 journey 同时发现 no-document
启动页仍向普通用户显示内部阶段词 `Foundation validation`，并以“real LibreOffice rendering”开发说明作为
中央提示。source `7819e81` 将它们改为 `No document open` 与可操作的“新建 Writer 文档或打开 ODT/DOCX”
提示，使用正式 Qt `en/zh_CN` translation，并使 `Accessible.name` 跟随可见文本。

exact-source runtime translation workflow 在 DPR1 / DPR2 各 **3/3 PASS**、各三张 PNG、
`qmlWarnings=[]`；Shared Core Smoke **11/11 PASS**。private-KWin production 启动图
`classic-production-startup.png` SHA256 为 `96954229…bf2d1`，未观察到裁剪、遮挡或 shell 几何回归。
首次 targeted invocation 因输出目录缺失未执行，第二次因漏传 manifest-bound runtime 正确失败；负证据继续
保留。完整注册 CTest **NOT RUN**（Feature blast radius）；native Fcitx **NOT RUN / HUMAN-GATED**，
`hostZeroInterferenceVerified=false`。同一 source-blind journey 在 Close 后的 KDE Open 对话框因外部 AT-SPI
button identity 不匹配而停止；这不作为产品 Open 回归，reopen/PDF 也未由本轮证明。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。** 本 Task
只移除首次启动时用户可见的内部验证措辞，不改变 Writer 文档语义。下一 READY 必须重新从正式可见 Classic
产品面按 GUI-first 排序；完整 Classic / Writer、Human visual acceptance 与固定 Reviewer 仍未完成。

## 上一产品 checkpoint — Insert Table Heading / Don't split bounded v1

上一验证应用 source：`389326c10ef81cd284b1fcccef951155c58fd0df`；测试同步 HEAD：
`c3cd9391fa5ae30674b1d4aa0b77d5c83edb1fa0`（仅修复 Zoom 菜单虚拟 delegate 的有界等待，
不改变应用源码）。
上一验证记录：`.local/table-options-feature-2026-11-03/exact-389326c/verification.json`。固定 Writer 25.8.3.2
`swriter.sdi` / `itabenum.hxx` / `instable.cxx` 证明 `.uno:InsertTable` 的 `Flags:long` 以
`DefaultBorder=0x01` / `Headline=0x02` / `SplitLayout=0x08` 表达结构，且 LOK direct handler 只支持
一行 repeated heading。production Insert Table 对话框现在使 Heading 和 Don't split 成为真实可用
选项，保留官方初始值（no heading / splitting allowed）；Repeat heading 与 Heading rows 继续可见，
但以明确 disabled 的 one-row 边界呈现。Name 和 Styles 仍未实现，没有伪造任意重复行或 style
能力。

typed API 沿用现有 epoch/context/readonly/dirty/history/helper 保护；四种 heading × dont-split 组合都经
过真实 insert、Undo/Redo、save/reopen 和独立 ODF `table-header-rows` /
`style:may-break-between-rows` oracle。exact-source `classicTableInsertionWorkflow` **3/3 PASS**，15 张
production QML PNG，`qmlWarnings=[]`；中英切换、mouse/keyboard/focus/Accessible、390 px 高对比
Touch、readonly 与既有 quick-grid 相邻路径已验证。完整注册门禁（排除且仅排除 Human-gated
native Fcitx）为 **35/36 suites PASS**；唯一失败是既有 `PARKED/HUMAN` Save As QtQuick picker。
Design Lab **207/208**、Foundation **29/29**、Writer Formatting **159/159**，全部注册 Table 套件通过。
exact 证据位于 `.local/table-options-feature-2026-11-03/exact-389326c/`；完整门禁与首次
oracle 维度假设失败分别保留在同级 `full-ctest/` 与 `design-failed-oracle-dimensions/`。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
Insert Table 常用 options bounded v1 已退出；Name、arbitrary repeated heading rows、Styles、完整 VCL parity
与 Human/Reviewer 验收仍 PARTIAL。Bullets and Numbering 依下述 gallery mutation / semantic control blocker
保持 PARKED。下一 READY 必须重新从正式可见 Classic 产品面按 GUI-first 排序，不横向扫描
相邻 UNO/LOK 能力。

## 上一产品 checkpoint — Classic status Zoom dialog bounded v1

上一验证应用 source：`35291819eba500b9e73c975bcd09d5c98ade2b7f`；上一精确测试 source 同一提交。上一验证记录：
`.local/zoom-dialog-task/exact-3529181/verification.json`。状态栏百分比与原
`View > Zoom` 的 `.uno:Zoom` 入口现在打开同一个 official-shape Zoom & View Layout 对话框；Page Width、
100% 与 Custom 25–300% 真实改变 viewport，Automatic、Single Page 与固定两页 Book 复用既有 typed
ViewLayout API。Optimal、whole-page 与任意 Columns 明确 disabled。readonly、epoch/session loss、dirty/history
不变量、mouse/keyboard/focus/Accessible 及 `en/zh_CN` runtime translation 已覆盖。

最初 product source `c7b065a` 的 registered gate 排除且仅排除 native Fcitx 后为 **35/36 suites PASS**；
Design Lab 暴露既有 Save As picker、异步 delegate 同步和共享 reusable menu focus lifecycle 失败。后两项由
`2ffd567` / `3529181` 修复，负证据继续保留。final exact source 的 qualified Design Lab 排除且仅排除既有
Save As picker 后为 **207/207 PASS，1 SKIP**，`qmlWarnings=[]`；DPR2 Zoom 专项 **3/3 PASS**、七张实际
PNG、`actualDpr=2`，桌面与 phone 图片未观察到裁剪/遮挡。证据位于
`.local/zoom-dialog-task/exact-3529181-qualified/` 与
`.local/zoom-dialog-task/exact-3529181-dpr2/`。native Fcitx **NOT RUN / HUMAN-GATED**；host
zero-interference **NOT VERIFIED**。不能把后继 qualified Design Lab 扩大成 final HEAD 完整 CTest PASS。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。** 完整
Zoom parity 仍缺 Optimal、whole-page 与 arbitrary Columns，完整 status bar / Classic / Writer 也仍 PARTIAL。
Paragraph 与 Zoom 已形成一个有意义的 Classic Product Batch；固定 Reviewer 因不能控制 Human 当前浏览器而
保持 **REVIEW_PENDING**。下一 READY 必须从正式可见 Classic 产品面重新按 GUI-first inventory 选择；不从
相邻 UNO/LOK 能力生成队列。

### 最新有界 preflight — Bullets and Numbering custom dialog PARKED

官方 Format > Bullets and Numbering 的 `.uno:OutlineBullet` 在真实 enabled list context 可打开固定
Writer 25.8.3.2 原生六页 `BulletsAndNumberingDialog`，Cancel 保持 dirty/history 不变；在另一个 native-disabled
context 则正确 fail closed。预检没有升级成产品实现：preset 页只暴露无条目 identity 的 `drawingarea`，不能用
像素坐标猜选项；更重要的是，仅打开/取消即把共享运行时 `share/gallery/bullets.sdv` 从 manifest hash
`6536553…bbe4` 改成 `b11bb3…5103`。负证据与阶段结果位于
`.local/bullets-numbering-dialog-preflight-2026-11-03/`；staged runtime 已从独立、hash 正确的证据副本以新
inode 恢复，受影响的 hardlink 副本保留负证据。

状态：**PARKED / NOT IMPLEMENTED**。**RESUME WHEN**：gallery 写入被重定向到 test-owned/profile-owned
位置或能证明不可变安全，且目标 preset/control 有稳定语义 action/readback。已有 default bullets/numbering
与 list continuity 不受影响。此 blocker 不改变 Active Milestone；下一 READY 继续从正式可见 Classic 产品面
重新 inventory，不从相邻列表/UNO 能力横向扫描。

## 上一产品 checkpoint — Paragraph Text Flow Breaks bounded v1

上一验证应用 source：`82be6adf141c60ca46ab110da71817e855bcb5ee`；上一精确测试 source 同一提交。上一验证记录：
`.local/paragraph-breaks-feature/exact-82be6ad/verification.json`。原官方 Format > Paragraph… 入口继续走
typed `writer.paragraphDialog`。固定 Writer 25.8.3.2 native `ParagraphPropertiesDialog` 的 Text Flow 页现在从
`checkInsert`、`comboBreakType`、`comboBreakPosition` 读取真实 Insert、Page/Column、Before/After 状态、官方
label 与 enabled dependency，并在已有 guarded native dialog transaction 内回放。远程动作使用同版本
LibreOffice executor 所要求的 `combobox / selected / index;label`，没有猜通用 UNO 参数，也没有把 catalogue
冒充 current state。Page Style 等高级 Break 选项未进入本 bounded v1。

产品继续复用 document epoch、text-context generation、preparation ticket、native readback、readonly、
history/dirty/save fence 与 helper lifecycle。fixed-runtime QCore probes 已分别证明 Page/Column × Before/After、
Insert on/off、单一 Undo、Undo→clean、Redo→modified 与保存后的 `fo:break-before` / `fo:break-after`；关闭 Insert
保存为 `auto`。exact-source domain targeted **3/3 PASS**；真实 paragraph 主路径和 alignment/spacing/readonly
相邻路径 **6/6 PASS**，覆盖 stale ticket/context、apply/readback、Undo/Redo、dirty、save/reopen、readonly 与
helper restart，独立 ODF oracle PASS。production QML 在 DPR1/DPR2 各 **3/3 PASS**、各六张 PNG、零 runtime
QML warning；实际图片检查未见 1440×900 或 800×800 裁剪/遮挡，并覆盖 mouse、keyboard、focus、Accessible
与 en/zh_CN application-owned 说明。Shared Core Smoke **11/11 PASS**；production build/QML cache、source
privacy 与 `diff --check` PASS。

负证据继续保留：首次 preflight 把 JSON `listbox` 错当远程 action type，Column 未生效；官方 executor source
证明必须按 `weld::ComboBox` 发送后才获得真实 Column ODF。首次 production QML run 又使用不存在的
`LmTheme.textMuted`，工作流虽通过但零 warning cleanup 正确失败，失败清理随后 SIGSEGV；修正为已有
`LmTheme.muted` 后才获得上述 exact PASS。完整注册 CTest、完整 Design Lab DPR1/DPR2、native Fcitx 与 Human
cross-toolkit acceptance 均 **NOT RUN / HUMAN-GATED**；所有 QGui 都在 test-owned bus/XDG/HOME/profile 中
运行，未启动/发现 Fcitx，host zero-interference 仍 **NOT VERIFIED**。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。** Paragraph
对话框的 Indents & Spacing、四种 common Alignment、Text Flow Automatic Hyphenation、Breaks 与 Split Options
已形成 bounded machine v1；高级 hyphenation、Page Style Break、Alignment advanced controls、高级行距、
text selection/mixed state 及其余七页仍 PARTIAL/disabled。Paragraph Tabs 试验继续 **PARKED**：standalone
probe 能新增 1.00in tab stop，但产品 guarded transaction 仍稳定 readback 1.50in default；`RESUME WHEN` 是
获得稳定 native JSDIALOG action/readback contract 或有界 atomic domain transaction。固定 Reviewer 按 Product
Batch cadence 为 **REVIEW_PENDING**。下一 READY 必须重新从正式可见 Classic 产品面做 GUI-first inventory，
不得从相邻 UNO/LOK inventory 生成队列。

## 上一产品 checkpoint — Character Asian Layout dialog bounded v1

上一验证应用 source：`3d6f7ddc5e3dbc41b3cb6680c80422e6cab995f2`；上一精确测试 source 同一提交。原官方
Format > Character… / text-context Character > Character… 继续连接 `writer.characterDialog`；固定 Writer
25.8.3.2 `CharacterPropertiesDialog` 的官方六页顺序为 Font、Font Effects、Position、Asian Layout、
Highlighting、Borders。Qt 对话框现在真实实现前四页，Highlighting 与 Borders 保持可见 disabled，未伪造完整
Writer 对话框。

Asian Layout 页从 native dialog JSON 读取 Double-lined、Start character、End character 的真实状态、官方标签
和安全的前五个 enclosing-character identity；启用时可选择 `( / [ / < / {` 等官方条目，关闭时 bracket identity
严格为 `-1`。Accept 在既有 guarded native dialog transaction 内写入并重新打开原生对话框读回；typed API 复用
document epoch、text-context generation、preparation ticket、history/dirty/save/helper lifecycle 保护，不猜通用
UNO 参数，也不从 catalogue 制造当前 selection。官方 `Other Characters…` 入口保持可见 disabled，直至有可靠的
character picker contract。

完整 `writer-formatting` **159/159 PASS**，覆盖 initial state、stale/late ticket/context、组合 Font + Effects +
Position + Asian Layout 更改、一次 Undo/Redo、dirty、save/reopen、readonly、save fence、helper SIGKILL、identity
lock 与 fresh-copy recovery；独立 ODF oracle 额外确认 `style:text-combine="lines"` 及 `(` / `)` 起止字符。
Writer domain 完整套件 **15/15 PASS**；exact production Asian Layout UI 在 DPR1 / DPR2 各 **3/3 PASS**、各七张
PNG、零 QML warning，覆盖 mouse/keyboard/focus/Accessible、readonly 与 `en/zh_CN` runtime retranslation；
Shared Core Smoke **11/11 PASS**。Feature gate 未运行完整注册 CTest，不得扩大为 exact-head full CTest PASS。
native Fcitx **NOT RUN / HUMAN-GATED**；所有 GUI 运行使用 test-owned bus/XDG/HOME/profile，不启动/观察 Fcitx；
host zero-interference 仍 **NOT VERIFIED**。

首次 strict parser 错误地要求 disabled Double-lined 仍有 bracket selection，以及一次未 relink Design Lab 的 stale
binary 失败，均作为负证据保留；后续 PASS 不覆盖它们。上一验证记录：
`.local/character-asian-layout-exact-3d6f7dd/verification.json`。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。** Character 四页
Product Batch 已达到 bounded machine v1，但完整对话框仍未完成：Highlighting 因 pinned LOK mutation 不可靠而
**PARKED**；Borders 的原生语义状态仅存在于 drawing-area 图像，当前无稳定可读 identity，保持 **PARKED**；
`Other Characters…` 也保持 disabled。Quick Find 的分页、snippet 与稳定 hit identity blocker 不变。固定 Reviewer
按 Product Batch cadence 为 **REVIEW_PENDING**；Human 正在使用的浏览器不是自动化目标。下一 READY 必须从
正式可见 Classic 产品面重新按 GUI-first 排序，不横向扫描隐藏 UNO/LOK 能力。

## 上一产品 checkpoint — LibreOfficeKit-compatible Sidebar Settings menu

上一验证应用 source：`4848b691b58fdba97ea73a5581480ab06a7a1c03`；细节与证据位于
`.local/classic-sidebar-settings-checkpoint-4848b69/verification.json`。official deck list/Close Sidebar、DPR1/DPR2 各
**11/11 PASS** 和 Shared Core Smoke **11/11 PASS** 的限定结论保持；本段不再作为当前 READY 来源。

## 上一产品 checkpoint — 官方 View > Sidebar child-window 语义

上一验证应用与精确测试 source：`cbfcd69483054797e2aba7d937c962dc013bbb02`。Writer 25.8.3.2 的
`SfxViewFrame::ChildWindowExecute` 切换完整 Sidebar child window；production 已把完整 Sidebar visibility
与 deck expanded state 分离。exact DPR1 / DPR2 相关矩阵各 **9/9 PASS**、各 21 张 PNG，Shared Core Smoke
**11/11 PASS**。详细证据位于
`.local/classic-sidebar-visibility-checkpoint-cbfcd69/verification.json`；private-KWin Full Screen Exit 合成
点击的邻接失败继续保留为 **DEFERRED**，未被后继 settings menu 的 PASS 覆盖。

## 上一产品 checkpoint — Classic content-sized Sidebar rail

上一验证应用 source：`344998e3eb2d253e97937ec776d69617d832850d`；上一精确测试 source：
`344998e3eb2d253e97937ec776d69617d832850d`。Writer 25.8.3.2
`sfx2/source/sidebar/TabBar.cxx` 从垂直 toolbar preferred size 得到 TabBar 默认宽度；
`sfx2/uiconfig/ui/tabbarcontents.ui` 又在内层箱子两侧各保留 2 px border。production 因此不再
硬编码 60 logical px，而是保留原有密度按钮目标并以 `buttonSize + 4` 分配 rail：Compact
38、Standard 44、Touch 56 logical px。这一修正只回收无证据的水平空白；不改 Colibre 图标、
deck 顺序、按钮尺寸、expanded panel 260 px、文档 zoom、Registry 或 Writer 语义。

exact DPR1 / DPR2 相关矩阵各 **6/6 PASS**，同时覆盖 collapsed/expanded 几何、1024 px Classic
desktop boundary、View > Sidebar mouse/keyboard/check/focus、View status/ruler 邻接工作流；实图无裁剪。
Shared Core Smoke **11/11 PASS**，app/QML cache build、privacy 和 `diff --check` 均 PASS。ignored
checkpoint 为 `.local/classic-sidebar-width/checkpoint-344998e/verification.json`。首次邻接运行保留了
virtualized menu lookup、stale scene coordinate 命中 File 以及 800→1280 responsive state 过早读取的负证据；
最终测试通过真实 View 按钮键盘激活、菜单数据 identity 定位与严格布局等待闭合，
未删除或放宽产品断言。所有 GUI 运行由 harness 拥有 bus/XDG/HOME/profile；Smoke 额外拥有
private KWin，均未启动/观察 Fcitx。host zero-interference 仍 **NOT VERIFIED**。

上一验证记录：`.local/classic-sidebar-width/checkpoint-344998e/verification.json`。

## 上一产品 checkpoint — 官方 Insert Table 对话框结构

上一验证应用 source：`e724c538cc1a3f8025f57a3553ce25accc6557eb`；上一精确测试 source：
`e724c538cc1a3f8025f57a3553ce25accc6557eb`。private-KWin
holistic production journey `20261030-165059-73e660bc53` 从启动连续完成 New、英文输入、选区、
字体/字号、Bold、Undo/Redo、Center、Edit/Insert/Table 菜单、2×2 表格输入、Save 与 Close；未观察到
P0/P1。该 source-blind 观察确认旧 Insert Table 对话框只有 Rows/Columns 和一段开发说明，是相对
Writer 25.8.3.2 的可见 P2 结构缺口。后继 source `e724c53` 按同版本 `inserttable.ui` 显示
General / Options、Name、Heading、Repeat heading rows、Heading rows 与 Don't split table over pages；
仅已有 typed contract 的 Rows/Columns/Insert 可用，其余字段明确 disabled，未猜测 UNO 参数。
同版本 `instable.cxx` 在 LOK active 时隐藏 Styles，因此本界面不伪造 Styles group。

exact-source `classicTableInsertionWorkflow` **3/3 PASS**，覆盖真实 Table menu / Command Palette、
mouse/keyboard/focus/Accessible、en/zh_CN runtime retranslation、256-cell 上限、actual insert、Undo/Redo、
dirty、save/reopen、readonly、stale epoch 与 ODF oracle；15 captures，`qmlWarnings=[]`。首次 candidate run
暴露 disabled Heading 的 Accessible name 为空，最终 source 显式绑定后通过，失败证据保留在
`.local/classic-insert-table-official-dialog-working/`。Shared Core Smoke **11/11 PASS**，exact evidence
位于 `.local/classic-insert-table-official-dialog/exact-e724c53/` 与 `core-smoke-e724c53/`。所有运行使用
test-owned bus/XDG/HOME/profile；offscreen targeted 不启动 compositor/Fcitx，smoke 使用 private KWin 且
不启动/观察 Fcitx。native Fcitx **NOT RUN / HUMAN-GATED**，host zero-interference 继续 **NOT VERIFIED**。
上一验证记录：`.local/classic-insert-table-official-dialog/checkpoint-e724c53/verification.json`。

同一 black-box journey 的 Close 后 Open 因 external KDE dialog 的私有 AT-SPI button identity 未能可靠匹配
而停止；历史 Open PASS 不冒充本轮 PASS。该 driver 边界与产品 Open 能力分开记录。完整 Name/options、
Styles、完整 Classic dialog fidelity 和 Human/固定 Reviewer 验收继续 **PARTIAL / REVIEW_PENDING**。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
本 Task 只闭合已观察到的普通表格对话框结构与 fail-closed 状态；下一 READY 继续按正式可见 Classic
产品面重新排序，不从隐藏 UNO/LOK 能力生成队列。

## 上一产品 checkpoint — Active document title / Classic Full Screen

该 checkpoint 验证应用 source：`3fee4760e498070fdfbd0d9fe3886f9d69e41555`；对应精确测试 source：
`89f94349f0281792d4ca132b1aa62160f953fea6`。正式窗口标题已显示当前文档名，关闭后恢复应用身份；
View order 31 `Full Screen` 现在使用 Qt 真实窗口模式，显示官方 `Ctrl+Shift+J`，隐藏
Classic/development chrome，并以固定 `fullscreenbar.xml` 的 Colibre 图标提供鼠标/键盘/焦点/
Accessible 退出。退出恢复先前窗口模式，保留 Sidebar/ruler/status 偏好；窄宽响应式界面继续
按既有规则折叠桌面区域。

DPR1 注册 private-Wayland gate 和串行 DPR2 gate 均 **3/3 PASS**，各1张实际 PNG，
`qmlWarnings=[]`；应用 source `3fee476` Shared Core Smoke **11/11 PASS**，app/QML cache/
translation build PASS。测试拥有 private bus/XDG/HOME/profile/KWin socket，未启动/观察 Fcitx，
未捕获或控制宿主活动窗口。offscreen 不支持真实 `QWindow::FullScreen`，不被冒充为 PASS；
初始虚拟列表定位、DPR2 响应式恢复及捷径键帧同步失败均保留于
`.local/classic-fullscreen/`。固定 Reviewer 在 Human 工作期间仍 **REVIEW_PENDING**。
上一验证记录：`.local/classic-fullscreen/checkpoint-3fee476/verification.json`。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
下一 READY 重新按 GUI-first 盘点正式 Classic 表面；不把有界全屏 shell 扩大为完整 View 或 Classic DONE。

## 上一产品 checkpoint — Classic menu active-path feedback

上一验证应用 source：`23f2562b5a84b3e1e441565e688097063130684f`。同机 Writer 25.8.3.2
Format > Text 运行截图证明，鼠标打开侧级联后父路径使用实心蓝色 active row，未进入的 child 首项不被
自动选中；当前 Qt 先前只显示绿色 focus outline，且自动把 child `Bold` 同时描边。production 现在在
root、cascade、nested cascade 统一显示状态/标签/快捷键/箭头的 active foreground/background，父路径在
child 打开期间持续可见；鼠标 hover 不预选 child，click/keyboard 打开仍保留 current-row focus feedback。
命令、Registry、dispatch、menu delay、focus restore 和文档语义均未改。

官方同机蓝 `#3584e4` 及 Qt system highlight `#308cc6` 配白字均低于 4.5:1；最终 Classic token 使用
接近参考的 `#2f78ca`，在 14 px 标签上达到 4.5:1，高对比模式继续使用既有 accent/onAccent 合同。
exact-source DPR1 / DPR2 `classicDesktopMenubarRootChrome` 均 **3/3 PASS**、各 5 captures，app
`qmlcachegen`/build、Shared Core Smoke **11/11 PASS**、privacy/i18n 与 official-reference 4/4 PASS。上一验证记录：
`.local/classic-menu-active/checkpoint-23f2562/verification.json`。所有 GUI 运行使用 test-owned offscreen
bus/XDG/HOME/profile，未启动/观察 Fcitx 或捕获宿主活动窗口。首次漏传 `LM_LO_RUNTIME` 的 ready 失败和
system palette 对比度失败均保留为 negative evidence。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
本 Task 不扩大为完整菜单/Human visual DONE；固定 Reviewer 仍因不能控制 Human 正在使用的浏览器保持
**REVIEW_PENDING**。下一 READY 必须重新从正式可见 Classic 表面盘点，避免继续低价值菜单微调。

## 上一产品 checkpoint — Classic chrome 分段与菜单列结构

上一验证应用 source：`e95e22ec4bc7f4ef9fd683974123703345e1e694`，其直接前置
`faf08804c8dfa7f9e1d06cf11c447c49005f089a` 完成状态栏分段。固定 Writer 25.8.3.2 的
`statusbar.xml` 与同机实际界面共同固定了 Modified、Page、Word Count、Page Style、Language、
Selection Mode、Object Size、状态文本和 View Layout 之间的竖向 segment；production 现在保留各槽
真实 native 文本/状态，同时以 1 px 分隔、受限宽度、clip/elide 保证长文本不会互相覆盖。

同机 Writer 的 Format / Text 菜单证明 Classic 行不是把 checked、label、shortcut 和 submenu arrow
拼成一个字符串，而是固定的状态列、标签列、右对齐快捷键列与尾部箭头列。`e95e22e` 在三个 desktop
cascade 层复用同一个呈现组件；checkbox/radio 只显示在官方状态槽，checked 不再让整行永久高亮，
外层 delegate 继续独占 Accessible 语义。命令顺序、Registry、enabled/checked authority、dispatch 和
文档语义均未改。相邻 text-context 检查曾发现 280 px 下 `Clear Direct Formatting` 被截断；最终 source
用 310 px production context 宽度闭合该回归，toolbar overflow 仍保持原 280 px 合同。

重新 configure 后 exact-source DPR1 / DPR2 各为 **6/6 PASS**、各 12 张 capture、
`qmlWarnings=[]`，共同覆盖状态栏 standalone、Format root/cascade、text context 及
Standard/Formatting overflow；production app `qmlcachegen`/build **PASS**。exact `e95e22e`
Shared Core Smoke **11/11 PASS**。
privacy/i18n、handoff 82/82、official reference 4/4、validation planner 14/14 及 diff check 均 PASS。
证据位于 `.local/classic-status-segments/`、`.local/classic-menu-columns/` 和
`.local/classic-chrome-exact-e95e22e/`；上一验证记录：
`.local/classic-chrome-exact-e95e22e/verification.json`。全部 GUI 运行使用 test-owned offscreen
bus/XDG/HOME/profile，未启动或观察 Fcitx；宿主活动窗口未捕获。早期 status native 用例两次在 ready
前 timeout、以及 context 菜单标签截断的中间截图继续作为 negative evidence 保留。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
本批次闭合的是有界 chrome 结构，不扩大为完整 status bar、任意菜单或 Classic DONE。固定 Reviewer
复核因不能在 Human 工作期间控制其浏览器窗口而保持 **REVIEW_PENDING**；下一 READY 重新按正式可见
Classic 表面盘点，优先核对菜单 hover/current/focus 反馈与官方蓝色 active-row 语义是否仍为最高价值，
不得从隐藏 UNO/LOK 能力生成队列。

## 最新产品 checkpoint — Classic recursive desktop side cascade

上一验证应用 source：`1d30a4c347d98cfc0e3a175899aa38ae12fba7a4`。固定 release tag
`libreoffice-25.8.3.2` 的 `MouseSettings` 把 menu delay 初始化为 **150 ms**；
`MenuFloatingWindow` 递归使用该 delay 打开、替换或关闭 active submenu。production 现在把
`Insert > Media > Scan` 等真实三层 XML 路径显示为 root + first child + second child 三个同时
可见的侧向 popup，不再用应用自造的 Back/title page 取代第二层结构。两层 pointer hover 均遵循
150 ms；即时 click/keyboard 会取消待执行 timer；Left/Escape 只退回一层并恢复精确 anchor focus；
最深 popup 外点击关闭完整菜单栈。普通 root 行仍在同一 delay 后关闭两层 child 而保留 root。
toolbar popup、text-context root、390 px collapsed `Menus`、菜单顺序、Registry、enabled/checked 和 Writer
文档语义均未改。第三个 child 以后的更深路径仍保留 bounded Back/title fallback。

exact-source DPR1 相邻菜单矩阵 **7/7 PASS**、112 captures；DPR2 targeted **3/3 PASS**、5 captures；
两份 report 均 `qmlWarnings=[]`。Shared Core Smoke **11/11 PASS**，clean build **PASS**。工作树 self-review
曾发现 nested `NoAutoClose` 错误落在表格快速插入 popup；在 exact-source 验证前已移回 cascade popup，
并增加外部点击关闭三层栈的交互回归。早期错位实现及其首次 PASS 保留在 ignored 证据，
不被后续 PASS 覆盖。所有运行使用 test-owned bus/XDG/HOME/profile；Shared Core Smoke 另拥有
private KWin socket，均未启动或观察 Fcitx。native Fcitx **NOT RUN / HUMAN-GATED**，host
zero-interference **NOT VERIFIED**。

代表 evidence 位于 `.local/classic-deep-cascade/`；DPR1 / DPR2 deep-cascade PNG SHA256 分别为
`82e4c4882fb85d6c3965d038699246071fa6437dcdd44e3773ee144d5ce250a2` 和
`fcaed7bcf365aca518649da35348c99011dacd2ecac847751c75161bad6d19d5`。主观 Classic 视觉二审仍
**REVIEW_PENDING**；任意深度递归、完整菜单命令和 Classic/Writer 整体继续 **PARTIAL**。
上一验证记录：`.local/classic-deep-cascade/checkpoint-1d30a4c/verification.json`。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
下一 READY 必须重新从正式可见 Classic 表面按 GUI-first 盘点；本切片不扩大为任意深度
menu Feature 或 Classic DONE。

## 上一产品 checkpoint — Classic desktop menu root switching

验证应用 source `380329482aef968229d73fa3fff36a332a3241d0` 闭合已开启 desktop 根菜单的
相邻 menubar hover 与根级 Left/Right 切换；旧 child 在切换前安全关闭。exact DPR1/DPR2 各
**3/3 PASS**、相邻菜单 **7/7 PASS**、Shared Core Smoke **11/11 PASS**。完整法证与配置负证据位于
`.local/classic-menu-switching/checkpoint-3803294/verification.json`；后继 source `8326fa2` 增加 root
entry 的 150 ms submenu hover，而未删除此 checkpoint。

## 上一产品 checkpoint — Image Wrap native completion

上一验证应用 source：`5dcf271c7ed21e59ec33ef70b171b612590c0ead`。首次 Human-like
black-box journey 已经证明 Wrap Before 实际修改文档，但 Writer 的 `SfxVoidItem`
receipt `success=false` 会让 production UI 误报“completion was not confirmed”。现在 helper 在发送
六种无参图片环绕命令前记录 native Undo/Redo history 和 graphic identity，并通过 typed
`ImageWrapResult` 返回当前 epoch/intent：Undo count `+1` 且 Redo 为零才确认真实修改；history
不变且 graphic identity 不变则确认已是目标模式的 no-op。malformed、timeout、stale/
late/duplicate、helper disconnect 或其它模糊结果仍 fail closed，不静默清除未保存保护。

exact-source `image-wrap` **2/2 PASS**（真实 runtime 流程 90.17 s）；DPR1 / DPR2
production QML 各 **6/6 PASS**、各 20 张 capture、`qmlWarnings=[]`，确认 applied/no-op 均不再出现
假警告；Shared Core Smoke **11/11 PASS**。排除且仅排除 Human-gated native Fcitx 的完整
registered gate 为 **34/35 suites PASS**（34 绿，1933.49 s）；Design Lab **202/203 PASS**，
唯一失败是未改动且已登记的 Qt Quick Save As post-Ready `selectedFile -> profile.odt`。
后续 private-KWin 黑盒 production journey `20261030-055845-aba7ff980e` 又从可见 Image
入口、系统文件对话框、Format 滚动菜单、Wrap Before、Anchor to Paragraph 一直走到 Save；
10 张实际 production PNG 无假警告，独立 ODF oracle 为 `style:wrap="left"` 且含一个 embedded PNG。
首次漏传 `LM_LO_RUNTIME` 导致文档 ready 前失败的负证据与中断后 exact owned
KWin PID 清理均保留。
native Fcitx **NOT RUN / HUMAN-GATED**；所有实际 QML 执行都使用 test-owned bus/XDG/
HOME/profile，未观察或修改宿主 Fcitx。ignored evidence 位于
`.local/image-wrap-confirmation-fix/exact-5dcf271/`。上一验证记录：
`.local/image-wrap-confirmation-fix/exact-5dcf271/verification.json`。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
Image Wrap feedback P2 已退出，不把全部 Image 或 Classic 扩大为 DONE。推送/exact-head CI 后必须从
当前正式可见 Classic 产品面重新 inventory，不从隐藏 UNO/LOK 能力生成队列。

## 上一产品 checkpoint — Paragraph direction controls

上一验证应用 source：`32415a7fc0272c2611ffce4fb6c5dafb932a341c`；产品实现提交为
`7566879b9626af326cf0fbebb8bf860f484d65b2`。固定 Writer
25.8.3.2 的 `textobjectbar.xml`、`svx.sdi`、Writer text shell 与公开 LOK
`ParaDirectionPayload` 共同固定了 Formatting toolbar 的 Left-To-Right / Right-To-Left
默认可见槽位、无参数动作、快捷键和精确 JSON state。production 现在从原 official slots
连接真实 Registry/Colibre identity，并仅在 writable collapsed current paragraph 使用 native
state；不从最后点击、可见文字或几何猜测 checked。

Writer Formatting **158/158 PASS**；重新 configure 后 binary/report identity 精确为
`32415a7`，串行 DPR1 / DPR2 production QML 各 **3/3 PASS**、各 5 张 capture，真实画布、
mouse/keyboard/focus/Accessible、readonly 与 mixed-selection disabled
均验证。ODF oracle 确认 RTL `writing-mode=rl-tb` + `text-align=end`、LTR
`writing-mode=lr-tb` + `text-align=start`，正文不变；Undo/Redo、dirty、save/reopen 与 helper
restart 保持。排除且仅排除 Human-gated native Fcitx 的 registered strong gate 首轮暴露三个
stale test assumption；对应 shortcut count、split delegate 与 overflow identity 均已在同一 source
定向修正并 PASS；完整 exact-source registered gate **NOT RUN**，未把旧 source identity 或定向
PASS 冒充 clean strong gate。首次 exact-source DPR1/2 并行 run 都在打开受控 ODT 时 timeout，
隔离清理完整；改用绝对 manifest-bound 路径的串行 run 后 PASS，早期失败继续保留。唯一产品无关失败仍是既有 Qt Quick Save As
post-Ready `selectedFile` 回落到 `profile.odt`，继续 **PARKED / HUMAN**。native Fcitx
**NOT RUN / HUMAN-GATED**。

非空 selection 的固定 public LOK 不发布 authoritative mixed-direction transition；production 因此
fail closed 为两项 disabled + indeterminate。selected-range direction 为 **PARKED**：
`RESUME WHEN` 为 public 25.8-compatible authoritative state，或 Human 授权的最小版本固定
Core/LOK state exposure。完整 bidi/complex contexts 与 Formatting/Classic 仍 **PARTIAL**。
上一验证记录：`.local/paragraph-direction-v1/verification.json`。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
Paragraph direction collapsed-current-paragraph v1 已退出；下一 READY 必须重新从正式可见
Classic 产品面按 GUI-first 排序，不从隐藏 UNO/LOK 能力生成队列。

## 最新产品 checkpoint — selected-image Size status

上一验证应用 source：`34871506a3fca55cb502d899728ad462d81396bb` 。固定 Writer 25.8.3.2
`statusbar.xml` 的 order 9，以及 `SvxPosSizeStatusBarControl` / Writer shell 源码，共同固定了
选中图片的尺寸文本、当前 Writer field unit 和官方 `sc_size` Colibre 图标。production
现在只在 current epoch/generation 的非旋转、有效 native graphic selection 上，将 LOK 回调的
twip 宽高转成两位小数的 cm / in，并在官方 Selection Mode 之后、ViewLayout 之前显示。
readonly 仍可观察；selection invalidation 立即隐藏；compact/narrow 不挤占状态栏。

DPR1 / DPR2 真实 production QML 各 **3/3 PASS**，各生成 8 张 capture，`qmlWarnings=[]`；
插入受控 PNG 后的实际显示为 `2.50 x 1.25`，中英 runtime retranslation、Accessible 文本、
Escape/End 失效与后续 Undo/Redo/save/reopen/readonly/ODF 原有图片旅程继续通过。Logic
target **3/3 PASS**，Shared Core Smoke **11/11 PASS**，privacy/i18n/static recovery PASS。实图与
报告位于 `.local/object-size-status-3487150/`。官方 Position 使用 `GetAnchorObjDiff()`，而
当前 public LOK 回调只有 document bounds；本切片不用 x/y 猜测官方 Position，旋转图片
也 fail closed。排除且仅排除 Human-gated native Fcitx 的 registered strong gate 为
**34/35 suites PASS**；唯一失败仍是既有 Qt Quick Save As post-Ready `selectedFile`
回落到 `profile.odt`，继续 **PARKED / HUMAN**，不归因本切片。Design Lab 本身为
**201/202 PASS**，本次 `classicEmbeddedImageWorkflow` 通过。
上一验证记录：`.local/object-size-status-3487150/verification.json`。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
Size 只读 bounded v1 已退出；Position、Insert/Overwrite、数字签名、其他状态槽和完整
Classic 仍未完成。下一 READY 必须重新从正式可见 Classic 产品面按 GUI-first 排序。

## 上一产品 checkpoint — Official Writer Selection Mode

上一验证应用 source：`ea3a9585db45d8eb5663da898532cea43275c18a`。固定 Writer 25.8.3.2 `statusbar.xml`、`selctrl.cxx`、
`selectionmenu.ui` 与 `swriter.sdi` 共同固定了 status order 7 / width 32，以及 Standard、
Extending、Adding、Block 四种模式和 `SelectionMode:unsigned short` 参数。production 现在在原
Classic 状态栏槽位显示同版本 Colibre light/dark 图标，并从状态 popup 和既有 Edit > Selection
Mode 菜单发送同一 typed API；不从 QML checked 状态或可见文字猜测当前模式。

成功确认需要 current epoch/ticket、authoritative `.uno:SelectionMode` UInt16 callback、合法 receipt
shape、`wasModified=false` 和不变的 Undo/Redo。Core 25.8 对该 view-only action 的 receipt
`success=false`，所以 receipt success 不被冒充为 authority。0→1→2→3→0、readonly、stale/late/
duplicate、timeout、helper SIGKILL/restart、document reopen，以及改变 ViewLayout 后模式状态仍保持，
均已覆盖；dirty/history 不变。DPR1/DPR2 production QML 各 **3/3 PASS**、各 5 captures、
`qmlWarnings=[]`，覆盖真实状态 popup、Edit 菜单、mouse/keyboard/focus/Accessible、zh_CN runtime
retranslation、readonly 与窄屏隐藏。Shared Core Smoke **11/11 PASS**，协议尾部往返/越界拒绝
**4/4 PASS**，domain contract **3/3 PASS**，icon/provenance **4/4 PASS**，privacy/i18n guard PASS。

ignored evidence 位于 `.local/selection-mode-feature-2026-10-30/`。首次 QML run 使用 Return 激活通用
Button、以及 control 可见但 RowLayout 尚未结算 width 的两条失败均保留；后继改用 Qt 标准 Space
路径和异步等待精确 32 px，并未放宽产品几何。所有 GUI 使用 test-owned offscreen bus/XDG/HOME/
profile，未启动/观察 Fcitx 或宿主 bus；native Fcitx **NOT RUN / HUMAN-GATED**。
上一验证记录：`.local/selection-mode-feature-ea3a958/verification.json`。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
Selection Mode bounded v1 已退出；Insert/Overwrite、数字签名与完整 Classic 状态栏仍未完成。下一
READY 必须重新从正式可见 Classic 面按 GUI-first inventory 选择，不扫描隐藏 UNO/LOK 能力。

## 最新产品 checkpoint — Official New document split menu

上一验证应用 source：`d177d2dc6fee53e63f7b2c6c6c2070b0e1d1131e`。固定 Writer 25.8.3.2
`framework/source/uielement/newmenucontroller.cxx` 与 `Office/Common.xcu` 的 `Menus/New`
现进入官方 reference generator：15 个结构项保留原顺序、三个分隔组与来源 hash。production
Standard toolbar `.uno:AddDirect` 保留原主按钮，新的 split arrow 显示完整官方结构；只有
Text Document 通过已验证 typed `DocumentSession::createWriter()` 可用，Spreadsheet、Presentation、
HTML、Master Document、Templates 等保持可见 disabled，没有伪造 Calc/Impress/template 能力。

实图发现 split popup 错用 288 px toolbar-overflow 上限、导致 Business Cards / Master Document /
Templates 在 1440×900 下被隐藏；已将真正 overflow 与 split popup 的高度策略分开，现在官方
12 个文本行和 3 个分隔项无需滚动即可见。exact-source DPR1 / DPR2 实际 QML 各 **4/4
PASS**、各 7 captures、`qmlWarnings=[]`；鼠标打开、Escape/focus、Accessible disabled 状态、
Text Document 创建后 epoch / blank identity / dirty=false / document focus 均已验证。Shared Core Smoke
**11/11 PASS**。所有运行使用 test-owned bus/XDG/HOME/profile，没有 Fcitx 服务或宿主 bus
观察；native Fcitx **NOT RUN / HUMAN-GATED**。

ignored evidence 位于 `.local/classic-new-menu-d177d2d/`。首次定向运行遗漏
`LM_LO_RUNTIME` 而在 document ready 前失败，以及修复高度前隐藏尾项的 PNG，均保留为负证据。
上一验证记录：`.local/classic-new-menu-d177d2d/verification.json`。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
New split controller 有界 v1 已退出；完整 clipboard-format popup 仍因缺少可靠的 dynamic Core format
identity 不可伪造。下一 READY 必须重新从正式可见 Classic 面选择，不扫描隐藏 UNO/LOK 能力。

## 上一产品 checkpoint — Standard Undo/Redo native history menus

上一验证应用 source：`81c01fa0c3da27dbb9230827dff5cf89205f28e7`。Writer 25.8.3.2 的
`getCommandValues(.uno:Undo/.uno:Redo)`、`UndoCount` / `RedoCount` 与官方 `SfxUInt16Item`
handler 已固定 native catalogue、action label/order 和多步 `unsigned short` 参数契约。production
Standard toolbar 现从原 Undo/Redo 独立箭头显示 current document 的真实 native action catalogue；点击第
N 行只发送 typed `Undo` / `Redo = N`，不从 UI 文本、enabled 状态或应用侧编辑日志猜测 history。

worker 对 payload/count/索引/label 做有界原子解析，并在 state/command-result/edit/IME/paste 边界合并刷新；
session 与 QML 双层保持 epoch/catalogue-generation、readonly、步数及 Registry availability 防护。
helper 断开/重启、document reset、stale/late/duplicate、malformed catalogue 均 fail closed。受控真实 Writer
流程建立 Paste + Insert Special Character 两条不同历史，Undo 2 恢复原文和 clean，Redo 2 恢复 `Ω` 和
dirty，保存重开保留正文且新文档 history 为空；只读 split arrows 和 Accessible state 同步禁用。

targeted domain / logic / native workflow / production QML 均 PASS；Shared Core Smoke **11/11 PASS**。
排除且仅排除 Human-gated native Fcitx 的 registered high-risk gate 为 **34/35 suites PASS**；完整
Design Lab **200/201 PASS**，唯一失败是既有 Qt Quick Save As post-Ready `selectedFile` 回落到
`profile.odt`，保持 **PARKED / HUMAN**，不归因本 Feature。最终 DPR1 / DPR2 production QML 各
**3/3 PASS**；Undo/Redo PNG SHA256 为 DPR1
`aacfd3b2…d21d3fc0` / `d14391d5…e6e8cfa`，DPR2
`72a6d43c…7d91bd` / `7ae8437e…3334009`，均已实际检查 popup anchoring、文字裁剪与焦点边框。
ignored evidence 位于 `.local/ui-evidence/undo-redo-history-exact-dpr1/`、
`.local/ui-evidence/undo-redo-history-exact-dpr2/`、`.local/undo-redo-history-core-smoke-exact/`、
`.local/ctest/undo-redo-history-*.txt`；较早 empty-stack/string-index/stale catalogue 失败继续保留为
负证据。native Fcitx **NOT RUN / HUMAN-GATED**，所有本轮 GUI 均使用 test-owned private
bus/XDG/HOME/profile，未观察宿主 bus/Fcitx。
上一验证记录：`.local/undo-redo-history/checkpoint-81c01fa/verification.json`。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
Undo/Redo bounded history controller 已退出；New document type dropdown、完整 clipboard-format popup、
Print、若干 status slots 和完整 Classic Human/固定 Reviewer 视觉验收仍未完成或已有 PARKED 边界。
exact-head CI 后必须按当前正式可见 Classic 面重新 inventory 并选择新的 0→70 READY，不能把相邻
UNO/LOK catalogue 横向扫描成队列。

## 最新产品 checkpoint — Official Writer ViewLayout status control

上一验证应用 source：`67ebd366454b774617a0949e227d29ea34ffb297`
测试生命周期同步 source：`4c6bacee8ea77d7be5e78cb0164dc03709a80d53`。Writer 25.8.3.2 官方 `statusbar.xml`、
`viewlayoutctrl.cxx`、`swriter.sdi` 与 Colibre 包固定了 order 10 / width 74 的 Single、
Automatic、Book 三项状态栏控件。production 已从该原槽位使用 typed
`ViewLayout: []com.sun.star.beans.PropertyValue` 调用 fixed 25.8.3.2 runtime：Single 使用
`Columns=1/BookMode=false`，Automatic 使用 `0/false`，Book 使用 `2/true`。

成功确认同时要求 current epoch/ticket、exact typed receipt、`wasModified=false`、不变的
Undo/Redo 与合法 native page rectangles；不从 `getPart()==0`、QML 点击或 preset catalogue 猜测
Writer 状态。默认 Automatic 来自 pinned `SwViewOption`；公开 LOK 不发布可消费 checked
callback，故未声称跨重启持久化。readonly、stale/late/duplicate、timeout、helper disconnect/restart、
dirty/history 不变已验证。实图使用官方 light/dark active assets，保留 18/31/25 宽度、
mouse/Space/Return/focus/Accessible，并在 compact/narrow 隐藏这个 non-mandatory slot。

exact DPR1/DPR2 Book PNG SHA256 分别为
`0478185f8b7adb45265ebd24e8a43dfb0e92c490ca8abda1289e7a2faa6284d8` /
`f03cf46ad49ea60c6671cc2204362258540dd87232499c9be234a868aed70218`；Shared Core Smoke
**11/11 PASS**。test source `4c6bacee` 的完整 Design Lab **200/201 PASS**、858 captures、
`qmlWarnings=[]`；PDF 与文档插入均 PASS。此前 disabled Insert popup 残留使 PDF 的第一次
工具栏点击只关闭 popup，已用真实 Escape 及 anchor-focus 路径修正测试隔离。唯一失败仍是
既有 Qt Quick Save As post-Ready `selectedFile -> profile.odt`，保持 **PARKED / HUMAN**；
native Fcitx **NOT RUN / HUMAN-GATED**。ignored evidence 位于
`.local/view-layout-feature-2026-10-29/`、`.local/design-lab-full-exact-4c6bace/` 和
`.local/isolated-gui/20261029-211850-02f2809e0e/`。
上一验证记录：`.local/view-layout-feature-2026-10-29/checkpoint-67ebd36/verification.json`。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
ViewLayout bounded v1 已退出，不把完整状态栏或 Classic 扩大为 DONE。下一 READY 必须重新从
正式可见 Classic 面按 GUI-first 排序；完整状态栏、跨重启 view-state persistence 与 Human/
固定 Reviewer 主观验收仍为 **PARTIAL / REVIEW_PENDING**。

## 最新产品 checkpoint — Official Writer text context menu

上一验证应用 source：`7177bd75680696a059e8dd432ada00d526e9dc1d`。固定 Writer
25.8.3.2 `sw/uiconfig/swriter/popupmenu/text.xml` 的 45 个根条目与 79 个递归 occurrence 已进入
官方 reference generator；结构 inventory 从 823 增至 902，但它仍只是来源/布局 ledger，不代表
902 个功能。production document popup 不再使用项目自造的固定命令数组，而按原 source order、当前
Registry availability 和官方 `HideDisabledEntries` separator 语义生成显示列表。普通正文、selection
与 current TOC 分别显示各自真正可用的命令；未知 field/hyperlink/redline/footnote/section context 不会
因 XML 中存在就被猜测分发。

同机官方 private Writer reference 确认普通文本根顺序；Qt root popup、Paste Special 子菜单、selection、
phone/dark、mouse/Return/Space/Escape、focus、Accessible 与真实 `edit.copy` Registry dispatch 均已验证。
exact-source DPR1 / DPR2 相关矩阵各 **7/7 PASS**、各 12 captures、`qmlWarnings=[]`；Shared Core
Smoke **11/11 PASS**。排除且仅排除 Human-gated native Fcitx 的 registered strong gate为
**34/35 suites PASS**；完整 Writer Formatting **PASS**，新 Context Menu 及相邻 TOC edit/remove 均
PASS。唯一失败 suite 仍是完整 Design Lab，其两条 `FAIL!` 与既有指纹相同：PDF picker 未出现、Save As
post-Ready `selectedFile` 回落到 profile path；未归因于本 Feature，也没有 retry 掩盖。

ignored evidence 位于 `.local/context-menu-runs/` 与
`.local/context-menu-core-smoke-exact-7177bd7/`。最早无 runtime／无 text context／未等待 Comment state、
readonly TOC context 误判、ListView `QObject::findChild` 误用及 stale source identity 均作为负证据保留；
后继 PASS 不覆盖它们。所有 GUI 执行使用 test-owned bus/XDG/HOME/profile，offscreen 或 private KWin，
不启动/观察宿主 Fcitx 或活动窗口；native Fcitx **NOT RUN / HUMAN-GATED**。
上一验证记录：`.local/context-menu-runs/checkpoint-7177bd7/verification.json`
（SHA256 `de0687801637d3fe7c70cd3e218243a50fb25d8c10154e920877252d7157e0e4`）。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
official text context bounded v1 已退出；完整 field/hyperlink/redline/footnote/section context、contextual
toolbar 与完整 Classic 视觉验收仍 PARTIAL。下一 READY 必须从当前正式可见 Classic 面重新 inventory；
不能把新增的 79 条 official occurrence 当作 UNO/LOK backlog。固定 Reviewer 在本 Product Batch
结束前保持 **REVIEW_PENDING**，不阻塞独立可见 READY。

## 最新产品 checkpoint — Official Track Changes Functions toolbar

上一验证应用 source：`1ebb1a07274b095aeb9507b9d396f42c97b6feeb`。固定 LibreOffice
`libreoffice-25.8.3.2` 的 `sw/uiconfig/swriter/toolbar/changes.xml` 定义 16 个命令与三个分组；
`SvxTbxCtlDraw` 则证明 Standard toolbar 的 `.uno:TrackChangesBar` 是
`private:resource/toolbar/changes` 的 shell visibility controller。production Classic 现在从该原入口
打开可选第四行，并在窄屏从同一 Standard overflow 到达；已验证的 Show/Previous/Next/
Accept/Reject/bulk/to-next/comment Registry actions 真实连接，其余 recording/Manage/protection/
compare/merge 等入口保持可见 disabled，不伪造能力。

exact-source private offscreen 结构在 DPR1 / DPR2 各 **3/3 PASS**，覆盖官方顺序、三组 separator、
light/dark Colibre、desktop/phone overflow、mouse/Return/Escape、focus 与 Accessible。受控 live Writer
**3/3 PASS**：通过真实 Standard overflow 打开第四行，再从真实 toolbar 调用既有 typed
Show Track Changes，验证 checked 同步、readonly、dirty/history 不变与 save/reopen。Shared Core Smoke
**11/11 PASS**，source/working patch 均精确绑定；ignored evidence 位于
`.local/track-changes-toolbar/exact-1ebb1a0/`。首次 exact live 调用漏传 `LM_TEST_DOCUMENT`，在复制
fixture 前失败，保留为调用负证据；后继新目录 PASS 不覆盖它。所有 GUI run 使用 test-owned
offscreen bus/XDG/HOME/profile，不启动 compositor/Fcitx，也不观察宿主 bus；
`HOST ZERO-INTERFERENCE` 仍不作侵入式声明。

product-source registered strong gate 排除且仅排除 Human-gated native Fcitx 后为 **34/35 suites PASS**：
formatting、foundation、architecture、logic/render、table、accessibility、compiled app 等 34 个套件通过；
唯一失败 suite 为完整 Design Lab。首次完整矩阵的即时 height 基线导致 Track Changes 两个函数
级联失败，另有既有 PDF/Save As picker；test-sync `997e5d2` / `0a8265a` 只加入 queued-layout 等待与
scope cleanup。最终 test source `0a8265a214bfb705b96b76ad82f925adfe80ad1c` 的完整 Design Lab
为 **198/200 PASS**、845 captures、`qmlWarnings=[]`，两个 Track Changes 函数均 PASS；仅剩既有
`classicPdfExportWorkflow` picker 未出现与 `classicSaveAsPickerWorkflow` post-Ready selectedFile
回退到 profile path。前两次完整矩阵 **196/200**、**197/200** 及全部隔离结果继续保留，不以最终
结果覆盖。代表 PNG SHA256：DPR1 toolbar
`5d9aa3e4d2329ba45a7e389496a0a19060839ce799fabdd587514dee7498f69c`，DPR2 toolbar
`8a41b7e55793c9b6e045d9e688b5edeb5ef73c2e43c313bce14a54bce590aaed`，live Writer
`0d20fdd5ff1b3934189704dbc08c86390a74a74ed5933a40808d14cac522b3e2`。
上一验证记录：`.local/track-changes-toolbar/checkpoint-1ebb1a0/verification.json`
（SHA256 `0bdc69c6051884a5e599c3f16a24b85aa6d0b9e35e9fe3c8b278338d1d266568`）。

相邻可见 Formatting `.uno:SetOutline` 预检已精确 **PARKED**：既有编号列表中 UInt16 1/4/8
确实产生不同 ODF template、history、Undo/Redo 与 save/reopen，但固定 public LOK 不提供
`.uno:CurrentOutlineType` command-values/state callback，且启动/列表上下文时序不足以建立可靠 checked
preset。`RESUME WHEN`：public pinned LOK 暴露 authoritative current type，或 Human 授权最小、版本固定的
Core/LOK state exposure；不得以 preset catalogue 猜当前选择。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
Track Changes Functions 结构切片已达普通用户可用的 bounded v1；完整 Review/Classic、记录模式、完整
Manage dialog 和 Human/固定 Reviewer 视觉验收仍未完成。完成 strong gate / exact-head CI 后，从正式
Classic 可见面重新排序下一项 0→70 READY，不以 disabled toolbar 相邻 UNO 库存生成队列。

## 上一产品 checkpoint — Classic Line Spacing toolbar popup

上一验证应用 source：`95c621e3457602241376e5940bacd36c3d0b1182`。固定 LibreOffice
`libreoffice-25.8.3.2` 的 `ParaLineSpacingPopup` 把 Formatting toolbar `.uno:LineSpacing`
注册为 `DROPDOWNONLY`，`ParaLineSpacingControl` 和官方 UI 则给出 1 / 1.15 / 1.5 / 2
四个预设。production toolbar 现在从原官方位置打开这四行 popup；1、1.5、2 仅复用
已验证的 typed Registry/native state，1.15 保留官方可见身份但 disabled。未猜测
任意/custom line-spacing 参数，也未改变命令顺序、原官方 reference 数据或文档语义。

exact-source private offscreen UI 在 DPR1 / DPR2 均为 **6/6 PASS**、各 123 captures、
`qmlWarnings=[]`；鼠标 primary、独立箭头 Return/Escape/焦点恢复、readonly、Undo/Redo、
dirty、保存重开和多皮肤/密度均通过。native Registry line-spacing workflow **3/3 PASS**，
Shared Core Smoke **11/11 PASS**。代表 PNG SHA256
`90e6e7789971d908803705b4eed30ee1380c6f0030eb2d5afe29161822d2df33`（DPR1）/
`c3a4d44671da1e5e8af9670a2dab88ea8cf71e0d62f5475abd86d3923e496252`（DPR2）。首次调用遗漏
`LM_LO_RUNTIME` 导致两个文档函数在 ready 前失败，该负证据保留，不计入产品 PASS。
上一验证记录：`.local/classic-line-spacing-toolbar/checkpoint-95c621e/verification.json`
（SHA256 `af2a3cf39cc42103068ef6fe38c0f2efea6c20346e5bd8279e2b3f75770f3d2e`）。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
本批已连续闭合 Standard split controllers、Insert Table quick grid 与 Formatting Line Spacing
popup；固定 Reviewer 复核在不能安全操作 Human 正在使用的 Chrome 时保持
**REVIEW_PENDING**。官方状态栏 `.uno:InsertMode` 预检现已精确
**PARKED**：25.8.3.2 固定 public LOK 可读取布尔状态，但真实 Insert key 与官方零参
`.uno:InsertMode` 都未切换模式；首次进入 overwrite 的 Core 查询对话也没有通过当前
LOK JSDialog 产生可消费 callback。已回退全部半成品 UI/API，没有伪造可点操作。
`RESUME WHEN`：固定版本 public LOK 暴露安全 setter 或完整 query/action lifecycle，或 Human
授权一个版本固定的最小 Core/LOK exposure。ignored 负证据位于
`.local/insert-mode-status/`；实验不更改宿主 Fcitx，且不计作产品 PASS。下一项从正式
Classic 可见面重新排序，不横向扫描相邻 status/UNO/LOK 能力。Character Highlighting、
Chart、Text Box、Print 等已有 PARKED 证据的入口不重复调查。

## 上一产品 checkpoint — Classic Insert Table quick grid

上一验证应用 source：`ae52ab2`。固定
LibreOffice `libreoffice-25.8.3.2` 的 `svx/source/tbxctrls/layctrl.cxx` 明确给出
`TableToolBoxControl` 的 **10 列 × 15 行、15 logical px cell**、鼠标选择、方向键边界、
Enter 插入与 More Options 完整对话框契约。production Standard toolbar 现在让 Insert Table
保持原 primary dialog，并由独立可聚焦箭头打开同结构 quick grid；网格只复用既有 typed
`DocumentSession::insertTable(rows, columns, epoch)`，没有新增 raw UNO、IPC 或猜测参数。

exact source DPR1/DPR2 相关/相邻验证各 **12/12 PASS**、各 126 captures、`qmlWarnings=[]`；
真实鼠标从网格插入 3×2 表格并由独立 ODT oracle 验证，键盘、More Options、stale epoch、readonly、
document focus、Accessible 与 en/zh_CN runtime retranslation 均通过。Shared Core Smoke
**11/11 PASS**。本 Feature checkpoint 按 validation budget 未重复 full CTest；native Fcitx
**NOT RUN / HUMAN-GATED**，既有 Qt Quick Save As post-Ready picker 继续与本 Feature 无关。
上一验证记录：`.local/classic-table-quick-grid/checkpoint-ae52ab2/verification.json`（SHA256
`e65c40628d31bbb7908d96a26f8bcd9a6c65c956b3d1e7a62b84a53e7c0bf952`）。

该 checkpoint 已证明 Standard toolbar 的官方结构拥有 Open/Save/Paste 与 Insert Table
有界 split controller。New 文档类型受 Writer-only 产品边界约束，Undo/Redo history dropdown
与完整 Paste format catalogue 在没有 authoritative list/state contract 前继续
**PARTIAL / PARKED**；不得因相邻 UNO/LOK 容易探测而把隐藏能力提升为 READY。

## 上一产品 checkpoint — Standard toolbar verified split controllers

上一验证应用 source：`60992c979d155d075743233c310cf2e8a9cff85d`。固定
LibreOffice Writer 25.8.3.2 的 `standardbar.xml` 与 controller registration 证明 Open、Save、
Paste 不是普通单动作按钮：Open 使用 `RecentFileList`，Save 使用
`.uno:SaveAsMenu`，Paste 的 popup 由当前 clipboard formats 构造。production Standard toolbar
现在为三者保留独立 primary action 与可聚焦的箭头动作：Open 显示当前真实 Recent
Documents/空态；Save 严格显示 Save As、Export、Save a Copy、disabled Template、separator、
disabled Remote 六行；Paste 只显示当前 typed API 真实拥有的 Paste Unformatted Text，
不伪造其它 clipboard formats。命令顺序、Registry state、primary dispatch 和文档语义未改变。

exact-source private offscreen 相关/相邻回归 **8/8 PASS**，报告
`sourceCommit=60992c979d155d075743233c310cf2e8a9cff85d`且 `qmlWarnings=[]`；实际 Save a Copy
从 toolbar popup 只分发一次并打开 production dialog，Paste Unformatted 真实 workflow、
keyboard/focus/Accessible 及 readonly 相邻路径均通过。Shared Core Smoke **11/11 PASS**。
排除且仅排除 Human-gated native Fcitx 的 registered strong gate 为 **34/35 suites PASS**；
唯一失败仍是长期 `PARKED/HUMAN` 的 Qt Quick Save As post-Ready picker，完整 Design Lab
为 **197/198 PASS**，Writer Formatting **PASS**，其它 runtime/table/accessibility/compiled suites 均通过。
native Fcitx **NOT RUN / HUMAN-GATED**。

ignored 证据位于 `.local/classic-toolbar-split/exact-60992c9/` 与
`.local/classic-toolbar-split/core-smoke-60992c9-retry/`。修复前实际 Save Copy 点击暴露的
test raw-pointer use-after-free/SIGSEGV、组合运行中的布局等待与 Recent Documents 顺序依赖、
以及首次 Shared Core Smoke 遗漏 runtime manifest 的失败记录均继续保留；后继 PASS 不覆盖它们。
上一验证记录：`.local/classic-toolbar-split/checkpoint-60992c9/verification.json`（SHA256
`f1975bc2add00a816e370a85d4198fd1746d2f664f85925f9277b8d9b9588f47`）。

该 checkpoint 的下一候选 Insert Table quick grid 已由最新 checkpoint 闭合。page-top/ruler/
Sidebar/toolbar 结构 Product Batch 仍等待固定 Reviewer 独立复核；Reviewer 不可用不阻塞其它 READY。

## 上一产品 checkpoint — Horizontal ruler authoritative tabs

上一验证应用 source：`54d398aea379c3487db47aecc4fe3fe421469726`。LibreOffice Writer
25.8.3.2 的 `SvxRuler::CreateJsonNotification()` 会发布 current tab 的 mm100 position/style，
`svtools/ruler.hxx` 则定义 left/right/center/decimal/default 与 invisible flag。此前 parser 已保留这些
authoritative records，但 production ruler 只显示 page/margin/ticks；本 checkpoint 将 records 作为
read-only QML model 暴露，并在真实 page geometry 上绘制对应 marker，不改变 Writer zoom、文档状态、
命令、dirty/history 或 View visibility contract。

exact-source pure state test **3/3 PASS**；private offscreen DPR1/DPR2 targeted 各 **3/3 PASS**，
均取得 8 个 authoritative tabs，首个 marker 的实际 tick-color pixels 分别为 **7 / 28**；相邻
collapsed Sidebar 与 View ruler workflow **4/4 PASS**。排除且仅排除未获授权的 native Fcitx 后，
registered strong gate 为 **34/35 suites PASS**；唯一失败仍是长期 `PARKED/HUMAN` 的 Qt Quick
Save As post-Ready picker。完整 Design Lab **196/197**，其 report 明确记录 exact source `54d398a`；
Writer Formatting、Architecture Runtime、Foundation、render/table/accessibility 与 compiled smoke 均通过。
ignored 验证记录：`.local/ruler-tabs/checkpoint-54d398a/verification.json`（SHA256
`7719f45e8c6ab13ca4e6b591ea14e5acafedbdfe3f8db851dd8a3aa76b4e0b65`）。早期 empty-tabs race、
Repeater visual-child lookup 误用及 delegate 被 page band 覆盖的三份负证据继续保留。

public ruler callback 不提供 left tab-selector state 或 paragraph-indent handle identity，因此交互 selector、
indent/margin drag 明确 **PARKED / RESUME WHEN：**固定 25.8 public contract 提供 authoritative state/action，
或 Human 授权一个满足现有最小 patch 边界的 Core exposure。不得从可见像素猜 handle identity。

## 上一产品 checkpoint — Classic page-top allocation

上一验证应用 source：`a90ac1fd1ef1dbeb0261ed4fc170a1ab3cd06ce9`；产品变更为 `a2a9bae`，
`900e049` 同步相邻 QML teardown / menu assertion，`a90ac1f` 只修正 visual evidence detector。
同机 Writer 25.8.3.2 reference 的 page top 为 164 captured px，在已核实的 1.25 output scale 下是
`131.2` logical px。上一 source `ec49dac` 的相同 1024 logical px 场景为 `150`；Classic 此前仍把
Modern / MD3 使用的 16 px document top margin 带入正式 reference layout。Classic 现在把该 margin
设为 0，Modern / MD3 继续为 16。页面 origin 因实际 viewport 分配移动，Writer zoom、页面宽度、
文档内容、ruler、Sidebar rail、Registry 与文档语义均未改变。

exact-source 目标截图检测到 DPR1 `{x:72,y:134,width:819}`、DPR2
`{x:146,y:271,width:1635}`，归一化后 page top 分别为 `134` / `135.5`，相对官方差距由
`18.8` 收敛到 `2.8` / `4.3` logical px。两张真实 PNG 已人工检查，未见页面、ruler、rail、状态栏
裁剪；DPR1 / DPR2 targeted 均 PASS、`qmlWarnings=[]`，Shared Core Smoke **11/11 PASS**。
证据检测器另修正 DPR2 把约 83.4% 宽 ruler band 误认作页面的假阳性，官方、修复前及 exact
DPR1/DPR2 四张真实图片现在分别稳定返回预期 page edge。

应用 source `900e049` 排除且仅排除 Human-gated native Fcitx 的 exact registered gate 为
**34/35 suites PASS**；唯一失败仍是
既有 Qt Quick Save As post-Ready picker，Design Lab **196 PASS / 1 FAIL**、843 captures、
`qmlWarnings=[]`，Writer Formatting 与其它注册套件均通过。native Fcitx **NOT RUN / HUMAN-GATED**。
上一验证记录：`.local/classic-page-top/checkpoint-a90ac1f/verification.json`（SHA256
`e9c472d8fa059efb6a23ad9f111818aac03d5ba39ba97c929acf34d9728160f6`）。exact `a90ac1f`
重新 configure/build，并在干净工作树完成 DPR1/DPR2 targeted 与 Shared Core Smoke；首次 targeted DPR1
调用在 QTest 打开日志前因父目录不存在而被 infrastructure 拒绝；该负证据保留，后继新目录 PASS
不覆盖它。所有 GUI run 使用 test-owned offscreen bus/XDG/HOME/profile，不启动或观察宿主 Fcitx，
不捕获宿主窗口；`HOST ZERO-INTERFERENCE` 仍不作侵入式声明。

**该 checkpoint 后的调度状态：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
本 Product Batch 已连续闭合 selector allocation、content-driven menubar、menu visible/A11y identity、
1024 desktop surface 与 page-top allocation。下一步先按固定 Reviewer cadence 对代表截图做独立复核；
无论 Reviewer 是否可用，随后都从正式 Classic 可见面重新选择一个结构性 READY，优先核实 horizontal
ruler 的官方 markers/tab selector 与当前只读刻度之间的可观察差距，不横向扫描 UNO/LOK 能力。

## 上一产品 checkpoint — Classic 1024 logical px desktop surface

上一验证应用 source：`ec49dac112b8191fd211ebf1419ba2589bf548c1`。同机 Writer 25.8.3.2
reference 在 1280 physical px、1.25 output scale 下等价于 1024 logical px，仍显示 horizontal ruler、
collapsed Sidebar icon strip 与完整 desktop canvas。此前 production 把 `600 <= width < 1050` 一律视为
tablet，导致同一 1024 allocation 同时隐藏 ruler 和 Sidebar rail。Classic 现在使用独立、证据限定的
`width >= 1024` desktop-surface 边界；Modern / MD3 的原 tablet breakpoint 不变。collapsed rail 占用真实
60 logical px，Styles 可由 mouse / keyboard 在该宽度展开真实 deck，画布按 `1024 -> 964 -> 704`
收敛；800 与 390 窄屏仍不显示 desktop rail / ruler，未通过修改 Writer zoom 伪造几何一致。

exact-source `classicCollapsedSidebarRail + classicCompactToolbarGeometry` 在 DPR1 / DPR2 各
**4/4 PASS、9 captures、`qmlWarnings=[]`**；Shared Core Smoke **11/11 PASS**。DPR1 截图
`classic-selector-allocation-1024.png` 已人工检查，确认真实文档、ruler ticks、Sidebar official-order icons
及缩窄页面同时可见；DPR2 同路径通过。ignored evidence 位于
`.local/classic-sidebar-reference-width/exact-ec49dac-*`。验证记录：
`.local/classic-sidebar-reference-width/checkpoint-ec49dac/verification.json`（SHA256
`9cbe480c014fd7c9fb5ff2c96d372e474ca0d87a3f4b781382472aebb3d26ff4`）。完整 CTest、native Fcitx、宿主桌面捕获与固定
Reviewer 本 checkpoint **NOT RUN / REVIEW_PENDING**。

本次 source-blind continuous journey 的 external Open dialog driver 已做两次有根据的私有修复尝试：
去除外部进程错误的 59 px decoration offset 后，KDE picker 仍未向 private AT-SPI 暴露可定位的
Open button；同机官方 LibreOfficeDev GTK3 reference 在 private KWin/Wayland 下又于窗口出现前
`Failed to open display`。两条路径保留为 **PARKED / INFRA**，没有回退到宿主显示、坐标猜测或 Tab 顺序。

## 上一产品 checkpoint — Classic 菜单语义与连续黑盒旅程

上一验证应用 source：`c97d42107334dfaf4029b8c83b3f794234ff0a2b`。一次 source-blind private
KWin/Wayland 生产旅程发现：Table 菜单屏幕显示 `Insert Table...`，同一 showing/enabled AT-SPI row
却名为 `Table`；六条 separator 还被暴露为空的 `— not implemented` 项。根因是菜单视觉文字使用
Command Registry `displayLabel`，Accessible name 仅对白名单命令使用同一来源，其余退回官方结构数据中的
短 Label。菜单 row 现在让可见文字与 Accessible name 共用 `displayLabel`，separator 标记为 ignored 且
不再生成实现状态名称；命令顺序、enabled/checked、Registry、dispatch 和文档语义均未改变。

exact-source `classicTableInsertionWorkflow` 在 DPR1 / DPR2 各 **3/3 PASS、14 captures、零 QML warning**，
同时断言实际 QML Table row 的 `displayLabel == Accessible.name == command.label`；Shared Core Smoke
**11/11 PASS**。修复后 production
旅程从启动页依次完成 New、英文输入、Liberation Sans、16 pt、Bold、Undo/Redo、Center、Edit/Insert/Table
菜单、2×2 表格插入与三格输入、Save As、ODT 生成及 Close。ODT 独立 ZIP/XML 检查为 1 table、4 cells，
正文包含受控三格内容。相同 AT-SPI dump 中 `Insert Table...` 已一致，separator 的错误实现状态名称由
6 项降为 0。exact run `.local/classic-holistic-journey-runs/20261027-040826-a0038e9ed5/` 封存
21 张 private-display PNG、ODT 与 source-blind 报告；报告 SHA256
`2dd503182fa3ea52c23a2a60c3517783bb834cba254f8afb60aa5ee5c080bf7a`。
上一验证记录：`.local/human-ux-accessible-menu/checkpoint-c97d421/verification.json`（SHA256
`26b4f00ea707e4f29439e1bdf355af5a5d71342f8f9df9c95067d470e672c4b4`）。

reopen completion / PDF export 在本次新旅程中 **NOT RUN**：跨进程系统 Open dialog 的屏幕、文件行与
私有 AT-SPI identity 均已观察，但 driver 错用了主应用 59 px decoration 补偿，未激活外部窗口；没有用
内部 API 或猜测 Tab 顺序绕过。此前 UX-07/08 的独立 production journey 仍是历史 PASS，不能冒充本次
source 的结果。所有 run 使用 test-owned bus/XDG/HOME/profile/KWin/EIS/Spectacle，不启动 Fcitx，不访问
宿主窗口或 session bus；`HOST ZERO-INTERFERENCE` 仍不作侵入式声明。完整 CTest、native Fcitx 和固定
Reviewer 本轮 **NOT RUN / REVIEW_PENDING**。

该段原定的同机 system-dialog 对照与 driver 修复已由上方 checkpoint 执行并进入 `PARKED / INFRA`；
不得再次把它们当作无需新证据即可重复尝试的 READY。

## 上一产品 checkpoint — Classic menubar content-driven collapse bounded increment

上一验证应用 source：`d7465798f6d58ec28a95d9d27b4be6385cfbaced`。同机 Writer 25.8.3.2
reference 在 1280 physical px、`1.25` capture scale（1024 logical px）仍显示 File 到 Help 全部 11 项菜单；
此前 production 用固定 `width < 1050` 过早替换为 `Menus`。Classic menubar 现在按当前 locale、字体、
density 的真实 label advance、control padding、最小点击宽度与 Row spacing 计算所需宽度，只在内容实际
放不下时折叠。1024 和 800 的英文 Compact、800 的中文 Touch 均保留完整菜单，390 phone 仍折叠；
菜单顺序、Registry、command state、toolbar overflow、Sidebar 与文档语义不变。

exact-source DPR1 / DPR2 受影响 menubar 矩阵与相邻 toolbar overflow 各 **5/5 PASS、各 103 captures、
`qmlWarnings=[]`**；Shared Core Smoke **11/11 PASS**。首次 exact DPR1 调用遗漏 `LM_TEST_DOCUMENT`，
受控 fixture copy 在产品交互前失败；该日志与 launcher 安全清理结果保留，随后使用新建受控 fixture
目录通过，没有覆盖失败证据。上一验证记录：
`.local/classic-menubar-allocation/checkpoint-d746579/verification.json`（SHA256
`aa12fbe5e08ecfd1e5e5311da4e133e7945ec766c97b448a657dc6c37e636de6`）。完整 CTest 按 Feature budget
**NOT RUN**；native Fcitx **NOT RUN / HUMAN-GATED**。所有 GUI run 使用 test-owned bus/XDG/HOME/profile，
private bus 上 Fcitx 不存在，未捕获宿主窗口；`HOST ZERO-INTERFERENCE` 仍 **NOT VERIFIED**。

父应用 source `e9ffa4bab3b3bf331988a97c5cb728a026384c10` 仍拥有当前 Product Batch 的 registered
strong gate。完整菜单交互 parity、cross-toolkit pixel identity、六状态 fidelity 与 Human/固定 Reviewer
主观验收继续 **PARTIAL / REVIEW_PENDING**。

该段声明的完整启动／普通格式化 journey 已由上方 `c97d421` checkpoint 执行；其最高价值 P2 菜单语义
断点已闭合。不得再次把这份 journey 或同一 Accessible mismatch 当作未完成 READY。

## 上一产品 checkpoint — Classic Formatting selector allocation bounded increment

上一验证应用 source：`5ee42e2cb901df03e656a5965212c1aa6a67cfb8`。Writer 25.8.3.2
`SvxStyleBox_Base` 与 `SvxFontNameBox_Base` 分别请求 21／23 字符的传统宽度；同机 GTK3 reference
按已验证的 `1.25` capture scale 归一化后，Style／Font Name／Font Size 完整边框约为
`193.6 / 213.6 / 88.8` logical px。Classic toolbar 现在使用 `194 / 214 / 89`，不再把前两者都压到
172、字号压到 64；Sidebar 自有布局、native state、typed dispatch 与文档语义不变。

扩大 selector 后，首轮回归发现 Formatting overflow popup 超过已有 300 px 紧凑上限；负证据保留。
最终 popup 上限为 288 logical px，现有 ListView 滚动保留全部尾部官方命令、顺序、focus 与
Accessible 入口。exact-source DPR1 / DPR2 相关矩阵各 **9/9 PASS、各 133 captures、
`qmlWarnings=[]`**，覆盖 production 1280 与 scale-normalized 1024、800/390、三 density、两 skin、
明暗、中英、真实 font/mixed-script/Properties 工作流、separator 和 overflow；Shared Core Smoke
**11/11 PASS**。验证记录：`.local/classic-selector-allocation/checkpoint-5ee42e2/verification.json`
（SHA256 `d081a7e3a74dd692a44a2d24ce38afcdfb052f6730039a94238b518518693807`）。完整 CTest 按 Feature
budget **NOT RUN**；完整 Formatting toolbar 与视觉验收继续 **PARTIAL / REVIEW_PENDING**。

## 上一产品 checkpoint — Classic font-size point-unit fidelity bounded increment

上一验证应用 source：`9c1a980b6bac2d36ccd63b9bef18163a6920213e`。固定 Writer 25.8.3.2
`FontSizeBox` 使用 `FieldUnit::POINT`，以本地化 point 单位格式化编辑框和 popup 可见值；
`SvxFontSizeBox_Base` 仍把纯数值作为 `FontHeight.Height:float` 分发。Classic Formatting toolbar 与
Properties Sidebar 现在显示 `12 pt`（`zh_CN` 为 `12 磅`），popup 预设同样带单位；QML 在调用现有
typed Registry 前只剥离自己生成的本地化显示后缀。native state、mixed/unavailable、readonly、参数范围、
dirty、Undo/Redo 与保存契约均保持纯数值和原有 authority，不把单位文本写入 UNO 参数。

exact-source 受影响真实 Writer UI 路径 DPR1 / DPR2 各 **6/6 PASS、各 30 captures、
`qmlWarnings=[]`**，覆盖 toolbar、
Sidebar、mixed CJK selection、普通输入、带单位输入、Escape、popup、运行时 en/zh 切换、focus、Accessible、
Undo/Redo、save/reopen 与 readonly。Shared Core Smoke **11/11 PASS**；translation release 生成 981 个完整
翻译且无 unfinished，source privacy/i18n guard 通过。代表截图：
`.local/classic-font-unit/exact-9c1a980/evidence/classic-fonts-uniform.png`、
`classic-fonts-popup.png`、`classic-properties-sidebar-touch-zh.png`。首次运行遗漏 `LM_LO_RUNTIME`，两个
document-ready 失败后由 SIGINT 终止；该 INFRA-invalid 日志与 owned-resource cleanup 结果保留，未冒充产品
回归或 PASS。上一验证记录：`.local/classic-font-unit/checkpoint-9c1a980/verification.json`（SHA256
`11f610e2c46e84312738ce603433646c09ab610a11d478e8061af6225040db93`）。native Fcitx **NOT RUN /
HUMAN-GATED**；所有 GUI 验证使用 test-owned bus/XDG/HOME/profile，Fcitx 未出现，未捕获宿主窗口。

父应用 source `e9ffa4bab3b3bf331988a97c5cb728a026384c10` 仍拥有当前 Classic structure Product Batch 的
registered strong gate；本切片未重复完整 CTest。完整 Formatting toolbar、cross-toolkit pixel identity、
六状态 fidelity 与 Human/固定 Reviewer 主观验收继续 **PARTIAL / REVIEW_PENDING**。

该段的后继 READY 已由上方 selector allocation checkpoint 闭合；不得再次把它作为未完成任务。

## 上一产品 checkpoint — Classic Compact toolbar geometry bounded increment

上一验证应用 source：`62ff9587b8dd13b595c4465de161fe6353f67a79`。同机 Writer
25.8.3.2 reference 与 production 截图确认：Compact Classic 的 menubar、Standard 和 Formatting 三条
band 不应继续复用 dialog-style 的 8 px 纵向 padding。Compact 现在保留每个控件原有 30 logical px
点击目标，把三条 band 从 38 收敛为 32 logical px，总 chrome 从 114 收敛为 96；Standard 与 Touch
density 维持原 spacing。命令顺序、Registry、enabled/checked、ruler 22 px、Sidebar、viewport zoom 与
Writer document semantics 均未改变。

exact-source DPR1 / DPR2 受影响与相邻路径各 **6/6 PASS**、各 103 captures、`qmlWarnings=[]`；
Shared Core Smoke **11/11 PASS**。代表截图使用能提供真实 initial native state 的受控 formatting ODT，
实际显示 `Default Paragraph Style`、`Liberation Serif`、`12`；这不会掩盖另一类文档已登记的 inherited-font
bootstrap 缺口，也没有从 catalogue 伪造 selection。两次不稳定 QQuick 内部 child-coordinate 断言失败均
保留，最终回归验证稳定的 chrome/canvas/ruler 几何、30 px target containment、separator、overflow 和
96 组 Classic 结构矩阵。上一验证记录：`.local/classic-toolbar-geometry/checkpoint-62ff958/verification.json`
（SHA256 `25076f4b20f414e6a611781930b66040c0fe5d1219a0afdf2288a00df3891a05`）。native Fcitx
**NOT RUN / HUMAN-GATED**；所有 GUI 运行使用 test-owned private bus/XDG/HOME/profile，没有观察宿主
bus/Fcitx 或活动窗口。

父应用 source `e9ffa4bab3b3bf331988a97c5cb728a026384c10` 仍拥有当前 Classic structure Product Batch 的
registered strong gate；完整 cross-toolkit pixel identity、六状态 toolbar fidelity 与 Human/固定 Reviewer
主观验收继续 **PARTIAL / REVIEW_PENDING**。

该段的后继 READY 已由上方 font-size point-unit checkpoint 闭合；不得再次把它作为未完成任务。

## 上一产品 checkpoint — Classic status-bar action fidelity bounded increment

上一验证应用 source：`cc5b04336fb41ee02705f5124a74b48f79537b3f`。同版本官方 Writer 运行截图显示
LanguageStatus 与 zoom 端动作在 idle 状态是平面 status segments；当前 Qt 实现此前仍显示持续圆角按钮。
现在语言段以及 Fit／minus／plus 共用现有 `LmButton.flatWhenIdle` 呈现契约，normal 状态透明，已有 hover、
pressed、focus、Accessible、typed language popup 和 viewport zoom 行为不变。DPR1 与 DPR2 exact-source
受影响工作流各 **5/5 PASS**、各 11 captures、`qmlWarnings=[]`；Shared Core Smoke **11/11 PASS**。
截图人工核看确认 idle 底板已移除且文字、slider、百分比未裁剪。

父应用 source `e9ffa4bab3b3bf331988a97c5cb728a026384c10` 仍拥有当前 status-bar Product Batch 的强验证：
registered CTest **34/35**、qualified DPR1/DPR2 各 **195/196**，唯一保留失败是既有 Qt Quick Save As
post-Ready picker。上一验证记录：`.local/language-status-fidelity/checkpoint-cc5b043/verification.json`
（SHA256 `5ac722dd63b2a4ef677f77ed517914fa8418ea0e98d6a28bc03c0e174d638031`）。native Fcitx **NOT RUN /
HUMAN-GATED**；所有运行使用 test-owned private bus/XDG/HOME/profile，未观察宿主 bus/Fcitx 或活动窗口。
完整 statusbar、跨 toolkit pixel identity 与 Human/固定 Reviewer 主观验收继续 **PARTIAL /
REVIEW_PENDING**。

该段的后继 READY 已由上方 Compact toolbar geometry checkpoint 闭合；不得再次把它作为未完成任务。

## 上一产品 checkpoint — native Page Style status bounded v1

上一验证应用 source：`c7d188f3b35be8fb0d3c35e59a1f7d4761e949f0`；产品实现 source：
`5bf2ea261ac4e6627e6227decacf7813ad8dc353`。Writer 25.8.3.2 官方
`statusbar.xml` order 4、width 79 的 `.uno:PageStyleName` 现在显示来自真实
`LOK_CALLBACK_STATE_CHANGED` 的当前页面样式；初始受控文档值为 `Default Page Style`，并非
静态 catalogue 或 fixture。该状态按 document reset 清除，拒绝 control/newline、畸形 surrogate 和
超过 256 个 QString units 的 payload；readonly 文档仍可观察，dirty/history 不变。Accessible label 与
description 支持运行时 `en/zh_CN` 重译，但 Core 提供的动态样式名保持原值。桌面顺序为
page/word → Page Style → Language → Zoom；800×800 Tablet 与 390×760 Phone 隐藏这个官方非 mandatory
槽位，避免挤出右端 zoom 控件。

exact-source Logic **3/3 PASS**；DPR1 / DPR2 受影响与相邻路径各 **9/9 PASS**、各 **120 captures**、
`qmlWarnings=[]`；Shared Core Smoke **11/11 PASS**。首轮把 `open(url, true)` 错当成 readonly open 的
测试假设，以及 source `5bf2ea2` 在 800 px Tablet 的越界负证据均保留；最终 readonly 使用受控只读
文件，响应式修复位于 `c7d188f`。aggregate suite 仍报告一个早于本 Feature 的 engine-destruction
cleanup warning，不扩写为本功能回归。native Fcitx **NOT RUN**；GUI 证据来自 test-owned
offscreen/private-KWin 会话，没有捕获或控制宿主窗口，也没有访问宿主 bus/Fcitx。

上一验证记录：`.local/page-style-status/checkpoint-c7d188f/verification.json`（SHA256
`898bd380529c911032b2ca9bf57e060269cc7a63d16ad053f970d8f5e4d1604c`）。Page Style mutation、
Page Style dialog、orientation 与不同 page-style 间的 caret transition 没有因此实现；它们继续按既有
native contract **PARKED / NOT RUN**。完整 status bar 与 Human/固定 Reviewer 视觉验收继续
**PARTIAL / REVIEW_PENDING**。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
Print / Print Preview 和 Page deck mutation 已各自有明确 PARKED 证据，不能再次作为 READY。下一项必须
从当前正式 Classic production surface 重新选择一个可见且有独立 contract 的 0→70 工作流；不得因
`.uno:PageStyleName` 已可观察而用只读状态伪装完整 Page deck。

## 上一产品 checkpoint — Classic View 可见性控制 bounded v1

该 checkpoint 验证应用 source：`f3f22a4a5fca780639baf43b0734a553cfeebc23`；产品实现 source：
`40921b5d545d1e904b43cc41ddb2466c64dd3885`。Writer 25.8.3.2 官方菜单中的
`View > Status Bar`（`.uno:StatusBarVisible`）和 `View > Rulers > Rulers`（`.uno:Ruler`）
现在连接到实际 Classic shell 的应用级 view state，而不是 raw UNO 或 UI fixture。mouse / keyboard
均可切换；菜单 checked 与 Accessible checkable/checked 状态同步；动作后恢复文档焦点。隐藏
status bar 或 horizontal ruler 会把实际高度归还给 document/canvas。readonly 允许使用；document
dirty、Undo/Redo history、command registry identity、官方菜单顺序和源数据均不改变。

exact-source affected/adjacent targeted **10/10 PASS**、DPR2 **5/5 PASS**、Shared Core Smoke
**11/11 PASS**，均为 `qmlWarnings=[]`。registered non-native-Fcitx gate 保留 **34/35 suites PASS**：
唯一 suite failure 是 Design Lab；其中新 View workflow 已通过，首轮另暴露并修正了 1440×900 下
Table 菜单本来可完整容纳却被测试强制要求 overflow 的 stale geometry assumption。修正后完整
Design Lab 单序列为 **193/196**；已登记的 Qt Quick Save As post-Ready picker failure 继续保留，另两项
spelling/thesaurus failure 来自该手工调用漏传 CTest 注册的 dictionary extension。使用相同 exact source
补齐注册环境后 spelling/thesaurus **4/4 PASS**。因此当前为 qualified composite evidence：除已知
Save As 外，所有 Design Lab case 都有 exact-source PASS；不把单次完整序列误报为全绿。native Fcitx
**NOT RUN**；所有 GUI 证据来自 test-owned offscreen bus/XDG/HOME/profile，没有观察或控制宿主活动
窗口，也没有访问宿主 bus/Fcitx。

代表截图与报告位于 `.local/classic-view-controls/exact-f3f22a4-targeted/`、
`exact-f3f22a4-dpr2/`、`exact-f3f22a4-core-smoke/`、`exact-f3f22a4-designlab/` 和
`exact-f3f22a4-dictionaries/`。上一验证记录：
`.local/classic-view-controls/checkpoint-f3f22a4/verification.json`（SHA256
`7b03b0d342ce183005a08fe440a2f70f131e7c95e46d69718b6445a012f53363`）。

view state 尚未跨应用重启持久化；vertical ruler、完整 View/statusbar、六状态
视觉 fidelity 与 Human/固定 Reviewer acceptance 继续 **PARTIAL / REVIEW_PENDING**。此处当时尚未实现的
scrollbar toggles 已由上方 source `ffc03ac` 闭合。当前用户正在使用
宿主桌面，Reviewer 浏览器操作不在本 checkpoint 执行。该段记录当时的候选；后续 Print bounded
preflight 已确认 stall 并 PARKED，当前 Active Milestone 与 READY 以上方最新 checkpoint 为准。

## 上一产品 checkpoint — Classic viewport zoom bounded v1

该 checkpoint 验证应用 source：`52daa51eabfe876b7a2bab56c47dd9a21cb2d0ea`。原 `View > Zoom` 现在以
Writer 25.8.3.2 `menubar.xml` 的原始位置和顺序提供 50% / 75% / 100% / 150% /
200% 以及 Page Width；状态栏依据同版本 `statusbar.xml` 的 130 logical px
`.uno:ZoomSlider` 槽位提供 minus / slider / plus / percentage。这些是应用拥有的
viewport action，不经 raw UNO，不修改文档、dirty 或 history；它们校验当前 document
epoch，readonly 文档也可使用，操作后焦点返回文档。固定比例的 checked 与 A11y
checkable 状态来自当前 viewport zoom。长菜单仍保持滚动，Zoom 子菜单改为内容高度并
移除了面向内部开发的 footer。

exact-source DPR1 / DPR2 受影响与相邻路径各 **3/3 PASS**、各 6 张 PNG、
`qmlWarnings=[]`，证据分别位于 `.local/classic-viewport-zoom/exact-52daa51-targeted/`
和 `.local/classic-viewport-zoom/exact-52daa51-dpr2/`；Shared Core Smoke **11/11**，记录于
`.local/classic-viewport-zoom/exact-52daa51-core-smoke/report.json`。完整 registered gate 排除且仅
排除 Human-gated native Fcitx 后为 **34/35 suites PASS**；唯一失败是长期登记的 Qt Quick
Save As post-Ready `selectedFile` fingerprint，Design Lab 为 **194/195**。Writer formatting、
rendering、runtime/helper、table/image 和 accessibility 相关套件均通过。native Fcitx **NOT RUN**；
所有 GUI 证据使用 test-owned offscreen bus/XDG/HOME/profile，没有捕获或控制宿主活动
窗口，也没有访问宿主 bus/Fcitx。
该 checkpoint 记录：`.local/classic-viewport-zoom/checkpoint-52daa51/verification.json`（SHA256
`59a20b7e57469765b3d30b4978aa383fd4fed3c1dcaf04f97e42001a0d234450`）。

Entire Page、Optimal View 和官方 Zoom dialog 继续 disabled / not implemented；status percentage
不冒充该 dialog。完整 statusbar slots、六状态跨 toolkit fidelity 和 Human/固定 Reviewer
视觉验收继续 **PARTIAL / REVIEW_PENDING**。**当前 Active Milestone：Classic UI structure
and visual fidelity（PARTIAL / REVIEW_PENDING）。** 下一轮必须重新盘点官方正式
Classic product surface：优先于继续 zoom 70→90 细化，选择一个未被 Page/Find/
Accessibility native blocker 占据、又能独立验证的可见 0→70 入口。

## 上一产品 checkpoint — official Styles identities + Properties basic workflow bounded v1

上一验证应用 source：`77115f4423c610c61501ccfd146acf17f895925d`。本 Product Batch 先在
`c2cb070` 用固定 LibreOffice 25.8.3.2 Colibre 资源替换 Styles deck 的五个不可辨认 `·`，保留官方
Paragraph、Character、Frame、Page、List、Table 顺序；只有已有真实 paragraph family 保持 enabled，
其它 family 仍 disabled。随后 `c8a1deb` 依据同版本 `Sidebar.xcu` 的 `TextPropertyPanel`（Character，
order 120）与 `ParaPropertyPanel`（Paragraph，order 200）建立 Properties 基础面板，只复用已经验证的
font family/size、Bold/Italic/Underline/Strikethrough、四种 alignment、Bullets/Numbering Registry 状态和
typed dispatch，没有新增或猜测 UNO 参数。

真实受控 Writer 路径验证了 mouse Bold、keyboard Center、typed 18.5 pt、native checked/value 同步、
document focus 恢复、dirty、保存重开、readonly 禁用与无 dispatch、Accessible name/state，以及两种 skin ×
三种 density × light/dark 和运行时 `en/zh_CN`。首次 DPR2 PNG 审查又发现段落样式 selector 在切换中文
Touch 后虽保留 native value，实际 TextField 却因水平滚动位置显示为空；负证据保留于
`.local/classic-properties-sidebar/exact-c8a1deb-dpr2/`。`77115f4` 在失焦恢复和运行时重译后把可见位置复位
到 authoritative value 开头，并增加 visible editor/cursor 回归；修复后 exact-source DPR1/DPR2 受影响与
相邻路径各 **5/5**、`qmlWarnings=[]`，PNG 位于
`.local/classic-properties-sidebar/exact-77115f4-dpr1/` 与 `exact-77115f4-dpr2/`。Shared Core Smoke
**11/11**，记录于 `.local/classic-properties-sidebar/exact-77115f4-core-smoke/report.json`。
上一验证记录：`.local/classic-properties-sidebar/checkpoint-77115f4/verification.json`（SHA256
`8eb0a85379450419d07d4e33c89a3136348bec6ea7a02ed07e3a4b5d3ca79a60`）。

完整 registered non-native-Fcitx gate 在 Properties source `c8a1deb` 上保留一个既有 Qt Quick Save As
post-Ready `selectedFile` failure；`image-wrap` 首次 120 秒 aggregate watchdog failure 也保留，诊断证明
15/15 内容通过且真实耗时 121.247 秒，validation-only source `2b943c6` 将 launcher/CTest deadline 调整为
180/210 秒后注册复跑 **2/2 PASS**。该完整 gate 没有在 `77115f4` 上重复；后者改变的是共享 selector
呈现并已支付 exact-source related suite、DPR1/DPR2 与 Shared Core Smoke。native Fcitx **NOT RUN**；所有
GUI 证据由 test-owned offscreen/private-KWin session 产生，未捕获或控制宿主活动窗口，也未访问宿主 bus/Fcitx。

完整官方 Character/Paragraph 控件集、其它 Properties contextual panels、其它 Style families、窄屏 drawer
parity 与 Human/固定 Reviewer 视觉验收继续 **PARTIAL / REVIEW_PENDING**。**当前 Active Milestone：
Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。** 该 Sidebar 0→70 batch 结束后，
下一最高可见 READY 是对当前 rail 中仍 disabled 的官方 Writer Page deck 做有界 product-surface preflight：
先核对 25.8.3.2 `WriterPageDeck` 的真实 panel/order、当前可观察 page state 和可验证用户入口；契约不足则
精确 PARKED，并回到其它可见 Classic queue，不横向扫描相邻 UNO/LOK 能力。

## 上一产品 checkpoint — official expanded Sidebar deck chrome bounded v1

上一验证应用 source：`c1a9a598d297c79bb3eddf087a769abb71ac0e5a`；测试 source 为同一提交。expanded desktop Sidebar
不再显示 `SIDEBAR · REFERENCE`、重复 deck selector 和实现说明文字；Properties、Styles、Navigator、
Comments 与 Manage Changes 现在复用同一个 official-style deck titlebar。close button 折叠当前 deck 并把
焦点还给当前 rail button，title 与 close 的 Accessible text 随运行时 `en/zh_CN` 切换。Comments 使用
25.8.3.2 `CommentsDeck` 的官方 Colibre light/dark icon，并由真实 rail 入口到达；没有改变命令 identity、
document epoch、dirty/history 或现有 Comments 后端边界。

首轮截图虽已通过 targeted assertion，却暴露 Properties 的 titlebar 与 B/I 控件被垂直居中的真实布局错误；
负证据保留于 `.local/classic-sidebar-titlebar/targeted-3/`。修复 fixed titlebar geometry 和 Properties fill
后，targeted/adjacent **8/8**，更正截图位于 `targeted-5/`。exact-source 完整 Design Lab **192/193**、
821 captures、`qmlWarnings=[]`，唯一失败仍是已登记 Qt Quick Save As post-Ready `selectedFile` fingerprint；
DPR2 受影响/相邻路径 **8/8**、26 captures、`qmlWarnings=[]`；Shared Core Smoke **11/11**。代表性
collapsed、Styles、Comments、Properties PNG 位于
`.local/classic-sidebar-titlebar/exact-c1a9a59-full/`，全部来自 test-owned offscreen bus/XDG/HOME/profile，
没有 compositor、Fcitx、宿主 bus、宿主活动窗口捕获或控制；native Fcitx **NOT RUN**。
上一验证记录：`.local/classic-sidebar-titlebar/checkpoint-c1a9a59/verification.json`（SHA256
`a603c734a64958a67c5fb36d833bc31f19261823a5b4816b4a692368a84b1349`）。

完整 deck-specific toolbar、全部官方 deck 功能、窄屏 drawer parity 与 Human/固定 Reviewer 视觉验收仍
**PARTIAL / REVIEW_PENDING**。**当前 Active Milestone：Classic UI structure and visual fidelity
（PARTIAL / REVIEW_PENDING）。** 下一可见候选来自同一生产截图：Styles deck 左侧五个 family selector
仍是不可辨认的 `·` 占位，需先用 25.8.3.2 官方 Styles Sidebar 资源核实其 icon/order/checked semantics；
若证据成立，再做有界呈现修复，不扫描隐藏 UNO/LOK 能力。

## 上一产品 checkpoint — Navigator page / bookmark bounded v1

上一验证应用 source：`7fb7504c433ad1111fdf2dffd03fb82d8f0c108e`。原 `View > Navigator` 和官方
Sidebar rail Navigator 入口现打开同一个生产 deck；面板保留 Writer 25.8.3.2 的 15 个
content-category 顺序，用 typed `goToPage` 和 live bookmark catalogue / `goToBookmark` 闭合 physical
page 与 bookmark 两个普通路径。Headings 与其余类别保留 disabled；没有用 fixture、可见文本或
保存后 ODT 解析伪造 current-document state。readonly 可导航，dirty/history 与文件 bytes 不变。

首轮真实截图暴露一个 P1：native page/bookmark 结果成功，面板也显示目标页，但 canvas 没有
跟随 bookmark caret。共享 `ModernDocumentView` 现根据结果的精确 rectangle 显式 reveal，Find 与
Comment 复用同一有界 helper。修复前 page/canvas 错配保留于
`.local/classic-navigator-v1/readonly-targeted-2/`；修复后 page 1 和 readonly page 8 截图位于
`.local/classic-navigator-v1/viewport-fixed/`。targeted Navigator + adjacent Find/Comment/Bookmark **12/12**，
Logic guards **9/9**，Formatting page/bookmark lifecycle **9/9**，Shared Core Smoke **11/11**。

exact-source registered CTest 排除且仅排除 Human-frozen native Fcitx 后为 **34/35 suites**；唯一失败是
已登记 Qt Quick Save As post-Ready `selectedFile` fingerprint，Navigator 在同一完整 Design Lab 中 PASS。
exact DPR2 为 **188/189**、811 captures、`qmlWarnings=[]`，同样只有 Save As 失败。native Fcitx
**NOT RUN**；所有 GUI 证据都在 test-owned bus/XDG/HOME/profile 上，没有启动 Fcitx。完整记录位于
`.local/classic-navigator-v1/exact-7fb7504/`。上一验证记录：
`.local/classic-navigator-v1/exact-7fb7504/verification.json`（SHA256
`dd9349936b74a591968a5b37a3f10a36a37178de50ede4c56fd9b87e94c72524`）。

生产 private-KWin black-box 三次真实启动 exact app 并截取 Classic/View 菜单，但固定 driver 在
popup Close 与虚拟列表之间无法稳定聚焦到 Navigator 行；失败分别保留于
`.local/isolated-gui/20261026-044900-85a856b75f/`、`20261026-045006-b9c8cc8016/` 与
`20261026-045055-26698e5fd6/`。该独立黑盒入口走查是 **PARTIAL**，不把 test PASS 冒充全黑盒 PASS。
live heading catalogue/navigation 继续 **PARKED**：只在 public LOK 提供 text/level/stable identity 和可独立
确认的 target navigation 后恢复。

## 上一产品 checkpoint — Classic toolbar overflow 用户旅程

上一验证应用 source：`a652c3f752854ac183b90c774d4f326d92bc3271`。前一 source `bb73191`
已用 fixed-end `»` overflow menu 替代 Standard/Formatting 的产品 horizontal scrollbar；本 checkpoint
又把该入口从 560 px 通用 reference popup 收敛为 toolbar-specific、content-sized command menu。弹层
锚定在实际 `»` 下方，只保留命令行和 8 px padding，不再显示标题、Back/Close chrome 或
“Unavailable entries”说明；命令 identity、顺序、Registry enabled/checked、separator 归一化和 dispatch
均未改变。Formatting 中官方短标签 `Increase/Decrease` 现在通过已有 Registry label 暴露为明确的
Indent/Paragraph Spacing Accessible name。

生产 black-box journey 使用 test-owned private KWin/Wayland、private bus/XDG/HOME/profile、owned EIS
和 private Spectacle，只从真实屏幕完成：打开受控 ODT、发现两条 `More commands`、从 Standard overflow
打开真实 Comment dialog 并取消、从 Formatting overflow 执行 Increase Paragraph Spacing、看到 Undo
可用并撤销。首轮 journey 暴露四个 Formatting 条目的 Accessible name 只有 `Increase/Decrease`；负证据
保留在 `.local/human-ux-toolbar-overflow-runs/20261026-011136-7cae193e78`。修复后六步 journey 为
`OBSERVED`，六张生产 PNG 与报告位于
`.local/human-ux-toolbar-overflow-runs/20261026-011718-725b958e7a/`。它没有启动 Fcitx，也没有瞄准
宿主 session/window。Undo 后 statusbar 显示 `state unknown — save to confirm` 是已观察 P2 精度边界；
本 checkpoint 不以清除保守状态换取视觉 PASS。

最终 targeted/adjacent 为 **4/4** 与 **8/8**，Shared Core Smoke **11/11**。首轮 registered strong gate
排除且仅排除 Human-frozen native Fcitx 后为 **34/35 suites**；完整 Writer Formatting 通过。Design Lab
先同时保留既有 Save As picker 与菜单滚动后 Caption 行只显示 29/34 px 的新负证据；后者通过按目标 index
定位且继续要求完整可见、真实 mouse activation 修复，定向 **3/3**。exact-source DPR1/DPR2 完整
Design Lab 均为 **187/188**、各 **809 PNG**、`qmlWarnings=[]`，唯一失败恢复为既有 Qt Quick Save As
post-Ready `selectedFile` fingerprint。证据分别在
`.local/classic-overflow-compact/exact-a652c3f-dpr1-20261026-021834/` 与
`.local/classic-overflow-compact/exact-a652c3f-dpr2-20261026-022828/`。上一验证记录：
`.local/classic-overflow-compact/checkpoint-a652c3f/verification.json`。

当前 toolbar overflow 普通用户路径达到 bounded v1；这不宣称 pixel-identical VCL popup、完整六状态或
完整 Classic。固定 Reviewer/Human visual acceptance 继续 **REVIEW_PENDING**。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。**
下一轮不继续 toolbar 微调；按 GUI-first 和 0→70 收益，最高价值候选回到可见但 disabled/partial 的
Sidebar 普通工作流，先以 official Navigator 入口和当前生产旅程建立有界可用性契约。interactive ruler
markers、Undo 后保守 dirty feedback 与完整六状态分别保持 PARTIAL/DEFERRED/REVIEW_PENDING。

## 上一产品 checkpoint — Horizontal ruler 可见用户旅程闭合

上一验证应用 source：`49b78d0549ec96c29bd3e0d4a3d592a0446933a3`。先前生产走查已经证明
horizontal ruler 只占据结构高度、没有刻度。真实 25.8.3.2 runtime 又证明：Writer 在首个 viewport
布局前返回 `pageWidth=0`，布局后才给出有效 `.uno:RulerState`；官方 `tabs` 同时使用重复空 member name
编码 tab-stop 序列，普通 `QJsonObject` 会折叠这些条目。当前实现只在得到正页面宽度后发布首次状态，
按 64 KiB 上限读取，并从已完成整体语法校验的原始对象中保留全部 official tab records。Classic QML
继续是 read-only 呈现，使用 authoritative canvas origin/width，现同时显示官方 runtime 返回的 inch
刻度；没有改变 zoom、命令、保存或文档内容。

exact-source private KWin run `20261025-205947-acea4bf1d8` 的实际 callback、geometry、Repeater count
与窗口像素断言 **3/3 PASS**；production black-box journey `20261025-210007-0b6cb0a7f8` 只通过可见
界面完成打开 8 页受控文档、鼠标聚焦、`Ctrl+End` / `Ctrl+Home`、`File > Close`、生产 Open 对话框
重开，并再次观察到 ruler。五张 PNG 已直接审查，A11y 暴露 `Horizontal ruler`，且明确说明 tabs/margins
交互尚不可用。DPR2 private offscreen/software run `20261025-205829-d567f6635b` 为 **PASS**：实际
DPR 2、69 个 inch ticks、1594 个可见 tick-color pixels；它不冒充真实 Wayland/Vulkan DPR2。
先前 private KWin DPR2 run `20261025-205747-4d016b2e9f` 因固定 1280×900 物理屏在 scale 2 下进入
窄屏布局并隐藏 desktop ruler，保持为响应式负证据，未重跑抹除。

完整构建 **PASS**；candidate working patch 的 Shared Core Smoke **11/11**；注册门禁明确排除
Human-frozen native Fcitx 后 **34/35**，唯一失败仍是已登记的 Qt Quick Save As post-Ready
`selectedFile`。Writer formatting、architecture runtime、foundation lifecycle、表格、图片、可访问性和
compiled production smoke 均通过；native Fcitx **NOT RUN**，所有本轮 GUI run 都使用 test-owned
bus/XDG/HOME/profile/KWin 或 offscreen，且没有启动 Fcitx。source privacy/i18n guard **PASS**。
上一验证记录：`.local/ruler-checkpoint-49b78d0/verification.json`。

horizontal ruler 的普通 read-only visible v1 已退出；interactive tabs/indents/margin drag 与完整视觉验收
仍 PARTIAL。后继官方配置审计证明 vertical ruler 默认关闭，因此不能把 native callback 可用性扩大为
默认产品需求；当前调度以本文件顶部 checkpoint 为准。

## 2026-10-23 产品调度修正 — GUI / workflow first

Human 明确要求后续自治不要把“接更多 LOK/UNO 能力”本身当成进度。**当前可见 GUI 与普通用户工作流
定义需求，Core/UNO/LOK 只定义实现手段。** 自治候选必须先指出官方 Classic 中已经可见的入口或
Active Milestone 中明确的用户工作流；仅因为某个命令、handler 或 patch 容易接通，不足以成为
`READY`。

已登记的 public LOK blocker 不因发现 patched-LOK 路线而自动恢复。只有当某个**当前可见/主工作流
blocker** 已确认由 public LOK 单点造成、LibreOffice Core 已拥有正确语义，并且最小版本绑定 patch
可以只暴露现有行为/状态时，才允许按既有风险规则提出 LOK/Core 扩展；不得建立 API-completeness
工作流、批量扫描 UNO，或为了扩大后端能力面挤占独立的可见 `READY` 工作。

该修正没有创建新 Milestone。默认折叠 Sidebar rail 已在下方 checkpoint 实现；当前继续由正式
Classic product surface 排序可见结构与交互断点。

## 最新产品 checkpoint — selected-image drag resize 完整用户旅程

上一验证应用 source：`ed2126b79487fe43fb496709107cb19270e1df4a`；其中产品实现为
`ad464662341dd3bf43ddb10601792ca3c2b8bce7`，后继只同步了 Find and Replace
快捷键验证清单。

应用 source `ad46466`把 public LOK `LOK_CALLBACK_GRAPHIC_SELECTION` 的精确图片 identity、bounds
和八个 native handles 带到现有 Qt canvas，以 24 logical px hit target / 10 logical px 可见手柄提供
鼠标拖拽缩放。拖拽只在当前 writable document、epoch、graphic generation、opaque image ID、
native handle 起点与非旋转图片同时匹配时发出一次 typed request；完成需要 native bounds 变化且
Undo 精确 `+1` / Redo `0`。pending 期间命令、保存和指针输入由现有 exclusive-operation guard 拒绝；
stale epoch/generation/ID/start、no-op、readonly、selection 变化、late result、timeout、helper crash/restart
均 fail closed。切换 session、失焦或对象销毁会释放 mouse grab，不留下卡死的拖拽状态。

最终 private-desktop production journey `20261023-121107-b383dcdab4` 只通过屏幕中可见的图片、
工具栏、File 菜单和 Open dialog 完成：选图见八个手柄 → 拖动右下手柄 → Save → Undo →
Save → Redo → Save → Close/Open → 重新选图。7 张实际 PNG 已人工查看；ODF oracle 确认尺寸从
`2.4992 × 1.2492 in` 变为 `2.0102 × 1.0047 in`，Undo 精确恢复，Redo/重开保留新尺寸，
正文、anchor、embedded PNG bytes/pixels 均不变。早期错点图片本体导致移动而非缩放的 run
`20261023-113225-d494a56e39` 作为负证据保留。所有操作使用 test-owned bus/XDG/profile/
KWin/Wayland/EIS/Spectacle，没有启动 Fcitx，没有捕获或操作宿主活动窗口；由于刻意不查询
宿主 bus，`hostZeroInterferenceVerified=false` 仍如实保留。

当前 exact-content targeted `image-wrap` + `logic-hardening` **3/3**，Shared Core Smoke **11/11**，
源码 privacy/i18n guard **PASS**。Product Batch 完整 registered gate（明确不含 Human-gated native
Fcitx）首轮 **33/35**：仅有已知 Save As picker 失效，以及 `Ctrl+H` 已进入
Registry 而强验证数量仍为 32 的 stale test assumption。后者在 test source `ed2126b`
增加精确 `edit.findReplace == Ctrl+H` 身份断言后，private `architecture-runtime`
**2/2 PASS**；原始失败日志保留，当前只剩已登记的 Save As picker `PARKED/HUMAN`。
DPR2 broad Design Lab 在补齐受控 fixture 与 dictionary 后 **186/187**、**807 captures**、
`qmlWarnings=[]`，唯一失败为同一 Save As fingerprint；两次缺失 fixture/dictionary 的
无效调用均提前终止并以 `REJECTED_RUNNER_CONFIGURATION` 保留，不计入 PASS。
native Fcitx 本地 strong gate 按 Human 安全冻结 **NOT RUN**；没有连接宿主 Fcitx。
exact-head `5bb1e5a` hosted Static quality run `39905803618` **SUCCESS**。该结论是 ordinary selected embedded PNG resize bounded v1，
不是 crop/rotation/aspect-lock/multi-selection/protected/linked image 或完整 image management。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。** UX-05
的 resize + layout/save/reopen 用户旅程现已 `OBSERVED`；当时发现的 Wrap false-negative warning
后来已由顶部 source `5dcf271` checkpoint 闭合，本段仅保留原始观察语境。
UX-04 又在 private production run `20261023-132907-99a1af65a5` 中从可见 Table 菜单完成
Insert Rows Below → Save → Undo → Redo → Save → Close/Open；九张 PNG 与独立 ODF oracle 确认
`2 → 3 → 2 → 3` 行和重开 3 行，故升级为 `OBSERVED`。截图同时再次证明 horizontal ruler 只有结构高度而无
刻度/页边距；下一最高价值可见 READY 是闭合该已观察到的标尺断点，不转去扫描隐藏 UNO/LOK 能力。

## 最新产品 checkpoint — Classic visible workflow closure

上一验证应用 source：`223630f`。Human-like private-desktop 走查发现官方 Standard toolbar / Edit menu 中的
`.uno:SearchDialog` 仍是 disabled reference，而真实 bounded Find/Replace 对话框只能从先打开 Find Bar 后的
次级入口到达。当前 source 将官方 `Find and Replace...`（Ctrl+H）接到既有 typed replacement workflow；
没有转发 generic raw UNO，也没有改变已验证的 search/history/save 契约。菜单、toolbar、keyboard、focus、
Accessible 和 readonly 三种 QML 场景实际 **6/6 PASS**。私有 production journey 从可见 toolbar 完成
`workflow` → `journey` Replace All、反馈和保存，ODT 独立 oracle 为前者 0、后者 1；run
`20261023-104422-c742ede787` 的四张实际 PNG 和 run manifest 保持 ignored。

同一 source 把误导性的生产窗口标题 `LibreOffice Modern · Foundation & Design Lab` 改为
`LibreOffice Modern Writer`；en、zh_CN 和 unsupported-locale fallback 在已实例化窗口实际 retranslate
测试中通过，private production PNG 也直接观察到新标题。完整 search 高级选项和完整 Writer 仍
**PARTIAL**。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。** 当前
Product Batch 的黑盒八项旅程已经形成下面的入口/反馈 inventory。最高价值独立 READY 是先完成本轮
table 结构编辑缺口的 black-box 观察，再按结果选择可见 GUI 修复；当时的图片 Wrap
false-negative warning 后来已由 source `5dcf271` 以 native history result 闭合，仍保留
“不能仅清除保护性 warning 来掩盖 Core receipt 不可靠”这一证据边界。

## 上一产品 checkpoint — Horizontal ruler native-state slice

Horizontal ruler 实现 source：`3ecdd6ea1c4259075045b456d095cf83b301ce53`。它已实现 desktop Classic horizontal ruler 的最小
read-only 结构：解析 public `LOK_CALLBACK_RULER_UPDATE` 的 page/margin/unit 几何，使用现有
`ModernDocumentView` 的 authoritative document origin/width 对齐 canvas，只绘制 page band、margin 和 centimetre
ticks。它没有改变 zoom、命令、document semantics 或渲染/保存路径，也没有伪造 tabs、indents、margin drag
或 vertical ruler。

当前 host GUI/Fcitx freeze 下只执行了应用、translation resource、Design Lab test binary 编译和纯 QCore parser
专项 **3/3**；source privacy **PASS**。Qt GUI、offscreen、Design Lab 运行、真实 callback、PNG、A11y runtime、
完整 CTest 均 **NOT RUN / HUMAN-GATED**。状态严格为 **IMPLEMENTED / GUI VALIDATION PENDING**，不是 Feature Done。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。** horizontal ruler
runtime/visual acceptance 依赖 Human 授权的安全 GUI 环境；该 claim 保持 HUMAN-GATED。下一独立 safe-source READY
是按同一 GUI-first 顺序核实 vertical ruler 的官方/native contract 与 canvas allocation，且不能用未运行的 UI
代码累积成完成声明。

## 2026-10-23 Human-like black-box UX Review 用户旅程

[黑盒 UX Review 协议](../ui/human-like-ux-review.md) 状态 **OBSERVED / PARTIAL / PRIVATE-DESKTOP**。
首次 Human 授权的宿主 run 在生产启动/New 后因 `Spectacle --activewindow` 焦点竞争误抓 Chrome 而
`SAFETY-STOPPED`；私密负证据继续 ignored，宿主 `activewindow` 永久不作为 UX 截图手段。后继 run 改用
`run-isolated-gui-tests.py --gui-only` 的测试自有 private bus、XDG/HOME、LibreOffice profile、virtual
KWin/Wayland socket、EIS input 和 private Spectacle。manifest 明确没有 Fcitx service、没有访问宿主 bus、
没有 broad cleanup；`hostZeroInterferenceVerified=false` 仍如实保留，因为 gui-only 路径刻意不查询宿主。

八项连续普通用户旅程当前结果：

- UX-01 `OBSERVED`：生产启动与 New；旧开发标题形成 P2，已由 source `223630f` 修复并实际截图确认；
- UX-02 `OBSERVED`：英文输入、选择、更正、Undo/Redo；
- UX-03 `OBSERVED`：Liberation Sans、16 pt、Bold、Center 均从可见 toolbar 完成；
- UX-04 `OBSERVED`：从可见 Table > Insert > Insert Rows Below 完成插行，并通过 Save/Undo/Redo/
  Close/Open 与 ODF 行数 oracle 验证结构持久化；
- UX-05 `OBSERVED / P2 CLOSED`：受控 PNG 插入、Wrap Before、Anchor to Paragraph、选图八手柄拖拽缩放、
  Save/Undo/Redo/Close/Open 均从可见生产界面完成；ODF 独立确认 geometry/history/body/anchor/
  embedded PNG。原始 journey 观察到的“不确认完成”假警告已由 source `5dcf271`
  以 native history result 和 exact-source production evidence 闭合；
- UX-06 `OBSERVED`：官方 Find and Replace 入口、Replace All、可见反馈、保存及 ODT oracle 完成；
- UX-07 `OBSERVED`：通过生产 Save/Open 对话框保存和重开，完成 oracle 不再误用 focus；
- UX-08 `OBSERVED`：通过生产 PDF export/save 对话框导出，独立检查一页和目标正文。

authoring、save、open/PDF、Find/Replace 和 image-layout 的 run IDs 依次为
`20261023-095245-7ffee8d5f3`、`20261023-095934-eeefff23f3`、`20261023-101302-853a34e2f9`、
`20261023-104422-c742ede787`、`20261023-103456-3d0caba01e`；resize 旅程为
`20261023-121107-b383dcdab4`，表格结构旅程为 `20261023-132907-99a1af65a5`。完整截图、manifest、controlled ODT/PDF
位于 `.local/human-ux-isolated-runs/`，未发布。详细步骤、边界与负证据见协议文档。

## 上一产品 checkpoint — Classic collapsed Sidebar rail

历史验证应用 source：`b8c0034dff882537bc677f2a7b721a13138c1157`。普通 desktop Classic Writer
现在始终保留 **60 logical px** 的折叠 Sidebar rail；顺序、标题与 light/dark 图标来自固定
LibreOffice 25.8.3.2 `Sidebar.xcu` 和 Colibre 包。Properties、Styles、Manage Changes 三个已有真实
deck 可由 mouse / Space 打开，再次激活或 Escape 折叠；其余官方 deck 和 Sidebar settings 仍明确
disabled / not implemented，不把静态入口宣称成功能。rail 在 expanded Sidebar 右侧保持位置，画布从
1220 缩到 960 logical px；phone/tablet 与非 Classic layout 不显示该 desktop rail。Accessible name、
disabled description、focus border 与中英 catalogue 均接入现有 Qt i18n / A11y 路径。

exact-source targeted Sidebar **3/3**，官方资源/hash unit **4/4**，Shared Core Smoke **11/11**；后者记录于
`.local/core-smoke-sidebar-b8c0034/report.json`，`workingPatchSha256` 为空补丁哈希。相同产品实现的完整
Design Lab **186 passed / 1 known failure**；唯一失败仍是长期 `PARKED/HUMAN` 的 Qt Quick Save As
post-Ready `selectedFile`，另保留两条既有 `DelegateModel::cancel` 与 cleanup 9-item warning。首次完整调用
遗漏 `LM_LO_RUNTIME` 的失败和中止时暴露的 launcher orphan 均保留为负证据；后者已由下方安全维护闭合。
最新两次 private offscreen run 都没有启动/发现 Fcitx、没有连接宿主 runtime socket，owned root 与所有
owned PID 已回收。截图 `classic-sidebar-collapsed.png` / `classic-sidebar-styles-open.png` 为实际本轮输出；
完整 Classic 主观视觉与固定 Reviewer/Human acceptance 继续 **REVIEW_PENDING**。

**当前 Active Milestone：Classic UI structure and visual fidelity（PARTIAL / REVIEW_PENDING）。** collapsed
Sidebar rail 的 0→70 结构切片已退出；下一 machine-actionable READY 是独立核实并实现官方 Writer 的
horizontal ruler 与 canvas geometry 最小切片。vertical ruler、完整 deck 功能、完整视觉/行为与 Human
acceptance 继续分别取证，不能用 rail PASS 扩大为完整 Sidebar 或 Classic 完成。

## 上一产品 checkpoint — Classic production shell 结构收敛

历史验证应用 source：`c8ed3bc1b686b42cbd78f623fce97d0c34cd21c2`。普通 Classic Writer 现在默认从
官方 menubar、Standard toolbar、Formatting toolbar 开始，不再让品牌/快捷按钮栏、原型文档标签和
Document / Design Lab / Models & scale 开发导航占用正文高度。三组原型控件没有删除；只有显式
`--design-lab` 才启用 lab shell，因此现有 Design Lab、Appearance、Inspector 和 Modern 实验仍可从
受支持脚本进入。命令顺序、Registry、LOKit、dirty/history/save 与官方 reference 数据均未改变。

同机 25.8.3.2 shell 修复删除了 **106 captured px** 的非官方顶部占用。后继调查发现旧 comparison
provenance 漏记 KDE output scale `1.25`：reference `1023` 与 Modern `819` 的 raw page-width 比率
`1.249` 来自 capture scale，而非 Writer zoom。错误的 12-twips/logical-pixel 候选只在未提交 working tree
短暂验证，确认会重复应用桌面缩放后已完整撤回；当前产品仍使用原有 15 twips/logical pixel。
新 comparison 要求双方显式 `captureScale`，归一化页宽为官方 `818.4` / Modern `819`；官方页面中心相对
viewport 左移 `30.8` logical px、Modern 为居中，保留 collapsed Sidebar/icon strip 与 canvas allocation
的真实结构线索；归一化页顶约差 `14.8` logical px。像素比较只作几何诊断，Human/Reviewer 视觉验收仍
**REVIEW_PENDING**。
固定 Reviewer 标签页 URL/标题已重新核对；Chrome extension 在连接该既有标签页时两次于 CDP
`Emulation.setFocusEmulationEnabled` 超时，本次没有发送消息、没有创建替代对话。
上一验证记录：`.local/image-resize-checkpoint-ed2126b/verification.json`。
exact-source targeted UI/A11y/i18n **6/6**；registered CTest **34/35**，唯一失败是长期
`PARKED/HUMAN` 的 Qt Quick Save As post-Ready `selectedFile`。DPR1 完整 Design Lab **185/186**、
802 captures；DPR2 首次运行还因调用遗漏受控 dictionary OXT 出现两项无效环境失败，修正环境且仅排除
已登记 Save As 后 **185/185**、801 captures、`qmlWarnings=[]`。早期 runtime 选择失败、双 Ninja 被立即
中止的负面执行证据和 DPR2 无效调用均保留在 ignored `.local/`。

Index Entry 后继调查得到两个明确 blocker：`.uno:IndexEntryDialog` 只有当前 mark 存在时启用，但 public
LOK 不暴露 target identity，且两种非受支持 modal event 调度都触发 SIGSEGV；
`.uno:InsertAuthoritiesEntry` 可安全 toggle 打开/关闭 `BibliographyEntryDialog`，却只提供 raw window
identity/bitmap surface，没有语义 control/record identity 或 typed citation API。两项均 **PARKED**，不得用
可见文本、像素坐标、Tab 顺序或个人 bibliography profile 猜 target。两项保持 **PARKED**；当前 Active
Milestone 与 READY 以上方最新 Sidebar checkpoint 为准。

## 最近安全维护 — Fcitx host 干扰与 private offscreen 边界

**PRIVATE OFFSCREEN HARNESS VERIFIED / PRIVATE QT GUI RETEST VERIFIED / HUMAN CONCURRENT HOST INPUT
FAILED AND NOT RETESTED。** 2026-10-22 Human 在完整 Design Lab offscreen suite 执行期间报告宿主
Fcitx 持续被抢占；该 run 已立即终止，未完成门禁不能计作 PASS。重新审计确认此前只隔离了 Wayland
注册项，`design-lab`、formatting、logic、render、synthetic IME 等 QGui suite 仍直接继承宿主
`DBUS_SESSION_BUS_ADDRESS` 与 IM selector。`QT_QPA_PLATFORM=offscreen` 只选择平台插件，不能证明不连接
宿主 Fcitx；因此旧的“private offscreen”状态和由这些直接运行得出的 host-safety claim 已作废。

安全修复 source `d9c2ae875f9a1015be6d7a54192e518331a48edf` 给同一 launcher 增加
`--offscreen`：创建 test-owned bus、XDG/HOME、LibreOffice profile 和 evidence root，不启动 KWin 或
Fcitx、不继承 DISPLAY/WAYLAND/IM/session 变量、也不观察宿主 bus；private bus 上出现 transient Fcitx
owner 或 child 连接 host-runtime/foreign Fcitx socket 都会失败。十个原直接 QGui/offscreen CTest 入口、
Design Lab/validation 脚本、Shared Core Smoke 与 validation planner 已转入 owned launcher；marker-only
smoke 也会 fail closed。实际非 Qt isolation probe **PASS**：manifest bus PID/start/config、private socket、
owned paths、Fcitx absence 与 cleanup 全部通过，compositor/Fcitx 均为 null；生成 CTest 中直接
`QT_QPA_PLATFORM=offscreen` 注册数为 **0**。初始 launcher unit **10/10**、planner **14/14**、handoff
**76/76**、publisher **9/9**、privacy **233/233**、静态 recovery VERIFIED。

后继验证中，第一次完整 suite 因漏传 runtime 出现预期配置失败；手动中止又发现 CTest 可先杀死 launcher，
使独立 session 的 child/private bus/monitor 暂时 orphan。精确 owned PID 已停止且临时根已删除；负证据没有
被后续 PASS 覆盖。source `b2e195b073a0e72d84d2068bafd851ab95b18d00` 将 private bus 改成前台 owned
child，并用 `setpriv --pdeathsig SIGKILL` 给 launcher 的 bus、monitor、compositor、Fcitx 与 test child 加
内核级 parent-death 约束；SIGKILL launcher 回归证明三个 offscreen child 均不会 orphan。source `b0b36fb`
又给 Shared Core Smoke 的 nested Qt Test 加同样约束。launcher unit 现 **11/11**，registered
offscreen-isolation-safety **1/1**，exact `b2e195b` Static quality **SUCCESS**。

修复后实际 Qt Sidebar targeted **3/3**、manifest-bound 完整 Design Lab **186/187**（唯一既有 Save As）、
exact-source Shared Core Smoke **11/11** 均通过 private offscreen wrapper；每个 result 都记录 compositor/Fcitx
为 null、private bus 无 Fcitx、host bus `NOT OBSERVED`、owned root removed、所有 owned process false、
未使用 broad cleanup。此前 source `7dc729c` 的 private native Fcitx 功能证据继续保留，但本次没有重新运行
native Fcitx 或 Human concurrent diagnostic。`HOST ZERO INTERFERENCE` 继续
**NOT VERIFIED / HUMAN REPRODUCED FAILURE**；只有 Human 明确选择的后续并发诊断才能改变该状态。

2026-10-23 Human 在后继 offscreen 产品验证后再次报告 Fcitx 被抢占；当场审计未发现残留 test/Qt/helper/
private-bus/compositor 进程，宿主 Fcitx PID 未被停止，随后只读查询为 `pinyin`。该现场负证据优先于
machine-only summary，故所有 host GUI/Fcitx 执行立即冻结。source
`ad38190167c1f1c05e854ac2ec455fc2a23076e2` 又增加执行前 Human coordination gate：活动桌面上的
offscreen/Wayland 模式必须同时具有显式 CMake 配置与本次运行授权；native Fcitx 在任何环境都要求双重
授权；拒绝发生在创建 owned root 或任意 child 之前，授权值也不传入 child。纯逻辑 launcher safety
**14/14**（明确排除会实际启动 private bus 的 SIGKILL case）、新增门专项 **5/5**、validation planner
**14/14**、source privacy **233/233** 通过；Qt GUI、offscreen、Wayland、native Fcitx、Design Lab、完整
CTest 本 checkpoint 均 **NOT RUN / HUMAN-GATED**。
两份独立 CMake configure 证明默认生成的 CTest 命令不包含授权参数，只有显式
`LM_ENABLE_HUMAN_AUTHORIZED_GUI_TESTS=ON` 的配置才包含该参数。tracked Markdown/hash 静态恢复与 Mermaid
syntax 通过；完整只读 recovery 因当前 safety source 尚无 GUI evidence、且既有 Design Lab 日志 hash 已变化而
保持 **BLOCKED**，没有把历史 GUI PASS 继承到当前 source。

## 上一产品 checkpoint — selected-text Index Entry bounded v1

历史验证应用 source：`7dc729ccf526d8f60b0b0fddd245a3bce5367ba3`；产品实现提交为
`711d660e562540d89c4ab3aac14a6f63a02a04d6`。官方 Writer 25.8.3.2
`Insert > Table of Contents and Index > Index Entry...` 的 `.uno:InsertIndexesEntry` 现在只在 current writable
ordinary-body 非空 native text selection 上通过 typed API 使用。Session/helper 双层绑定 document epoch、
text-context generation、精确 selected text、caret/anchor、native enabled state、single intent 与 history；generic
raw command、readonly、stale/late/duplicate、selection invalidation 和 helper disconnect/crash 均 fail closed。

worker 验证真实 `IndexEntryDialog-insert`、`entryed` text、Alphabetical Index type `1` 和 insert response，成功还
要求精确 Undo `+1` / Redo `0`；独立 ODF oracle 证明 `Alpha` selection 得到一对同 id 的
`alphabetical-index-mark-start/end`，Undo 移除、Redo 恢复，save/reopen 保留。exact targeted backend
`indexEntryWorkflow` + crash recovery **4/4**，Classic UI **3/3**；原菜单 mouse/Return、Escape cancel、Space
accept、focus restore 与 Accessible names 均使用生产 QML。完整 writer-formatting 与 Shared Core Smoke 的同一
产品 candidate PASS；本次 test-isolation maintenance 没有改变 Writer semantics，未为此重复完整矩阵。

当前 bounded v1 不包括 collapsed cursor、复杂/跨段/table/protected selection、entry key、apply-to-all、
non-alphabetical/user-defined index 或完整官方 dialog parity。`.uno:IndexEntryDialog` 后继 preflight 已因缺少
public current-mark identity 和受支持 modal action transport 转为 **PARKED**；两次非受支持 action scheduling
路径的 Core SIGSEGV 继续作为负面证据保留，不能再从可见文本猜 target。

历史验证记录：`.local/fcitx-priority-correction/exact-7dc729c/verification.json`（SHA256
`e755f3648f46cad8849a8303fda7d8bea91fc1dbdf383112ce8a0926ba1b4e2f`）。完整 registered CTest、完整
DPR1/DPR2 与 Human concurrent host input 本 checkpoint **NOT RUN**；该限定不被 targeted PASS 扩大。

## 上一产品 checkpoint — Checkbox Content Control preflight 与 raw guard

历史验证应用 source：`352f0093b5ae0023ce906fda59e8de11032bd0bc`。状态 **PARKED WITH VERIFIED
FAIL-CLOSED GUARD / KNOWN UNRELATED FAILURE**。官方 Writer 25.8.3.2 将
`.uno:InsertCheckboxContentControl` 定义为无参数命令，并调用
`InsertContentControl(CHECKBOX)`。manifest-bound runtime 在两个独立的可写 ordinary-body fixture 中都
发布 `enabled` 并真实插入 checkbox；但一次命令产生 **两条 Undo history**，第一次 Undo 只移除
`loext:content-control` 包装，仍在正文留下字面量 `☐`，document 继续 dirty。独立 ODF oracle 在 blank
与 page-baseline 两份文档中都复现该残留；这不是普通用户可接受的一次命令／一次 Undo 契约。

应用没有接通该功能，也没有用“双 Undo”补偿污染跨保存、重开及后续编辑的 history。Session 与 helper
现会在 native dispatch 前拒绝 Rich Text、Picture、Checkbox、Combo Box、Drop-Down、Date、Properties
及 Delete 的 unverified raw Content Control 命令；已经验证的 Plain Text typed API 不受影响。定向 raw
guard + Plain Text regression **4/4**，完整 writer-formatting **PASS**（1126.99s）；registered strong gate
**33/34**（1920.63s），Foundation、Architecture Runtime、isolated native Fcitx 和相邻表格套件通过，唯一
失败仍是长期 `PARKED/HUMAN` 的 Qt Quick Save As post-Ready `selectedFile`。历史验证记录：
`.local/checkbox-content-control-preflight-20261022/verification.json`（SHA256
`81b6a725e9625ad6d5030afd785358bbbc4c3ba50099a54dcfb23e14a826c7fe`）。

**REASON：**原生 checkbox 插入不是 atomic user action；一次 Undo 会留下可见字符。
**ATTEMPTED：**固定官方 SDI/handler，运行 disabled selection 与两个 enabled writable fixture，核对
receipt/history/dirty 及保存后的 ODF，并在 Session/helper 双层 fail closed。
**RESUME WHEN：**pinned/upstream public LOK 提供一条命令对应一条正确 Undo 的 checkbox 插入，或提供受支持
的显式事务 API；不得用应用侧额外 Undo 猜测历史边界。

该段仅保留 Content Controls 历史 checkpoint：Plain Text selected-text v1 DONE，Rich Text 与 Checkbox
PARKED，其余 variant 未宣称完成。其后选择的 `.uno:InsertIndexesEntry` 已在上方“最新产品 checkpoint”闭合；
本段不再作为当前 Active Milestone 或 READY 的来源。

## 最新产品 checkpoint — Plain Text Content Control selection-only bounded v1

该 checkpoint 应用 source：`52c6a34258a33ece3557db66e1c67af6a0659340`。状态 **VERIFIED WITH
KNOWN UNRELATED FAILURE**。Qt 保留官方 Writer 25.8.3.2 `Form > Content Controls` 第二项
`.uno:InsertPlainTextContentControl`，并只在当前可写、普通正文的精确非空 native text selection 上通过
typed Session/engine/worker API 插入。命令不接受参数；generic raw UNO 在 session/helper 两层拒绝。
availability 由 native command state、当前 A11y selection、epoch/context generation 及所选 UTF-8
文字的 SHA256/byte identity 共同持有，不从可见 QML 文本或 catalogue 猜测 selection。

helper 在 dispatch 前后重验同一 selection identity，并以 command receipt、精确 Undo `+1` / Redo `0`
和 selection 保留共同确认成功。真实 selection insertion、Undo/Redo、dirty、save/reopen、readonly、
selection invalidation、stale/late result、helper disconnect/crash/restart 均通过；独立 ODF oracle 验证唯一
plain-text content control 包住原选中文字。原 Classic mouse、menu keyboard、focus 与 Accessible 入口在
DPR1/DPR2 各 **3/3**，各两张受控截图，report `qmlWarnings=[]`。exact-source backend **4/4**、完整
writer-formatting **PASS**、Shared Core Smoke candidate **11/11**；完整 registered CTest **33/34**
（2667.84s），唯一失败是长期 `PARKED/HUMAN` 的 Qt Quick Save As post-Ready `selectedFile`，未重试到绿。
隔离 GUI strong gate 记录宿主 Fcitx service/PID/current IM 前后不变。该 checkpoint 验证记录：
`.local/plain-text-content-control-feature-20261022/verification.json`（SHA256
`f6c3de8ddd7c5db364a15748f2ec053b4177516ac76d656128a463e305e008d9`）。

collapsed-cursor 实验会创建 placeholder，且一次 Undo 不能恢复普通 clean cursor，因此本 v1 明确保持
disabled；table/复杂/protected/redline/multi-range selection 与 Rich Text、Picture、Check Box、Combo Box、
Drop-Down、Date 和 Properties 仍为 **PARTIAL / PARKED / NOT RUN**。早期缺失 runtime、错误 caret 几何和
UI menu item 未实例化 crash 均作为 negative evidence 保留。

**当前 Active Milestone：Writer dynamic-content maintenance remains genuinely usable（PARTIAL）。**
Plain Text selection-only v1 已退出，不继续用 collapsed-cursor 90→95 边界阻塞新能力。下一最高
machine-actionable READY 是同一官方菜单 order 3 的 `.uno:InsertCheckboxContentControl` 独立
source/runtime contract preflight：先证明 native state、ordinary cursor/selection target、真实 ODF
mutation、Undo/Redo、dirty、readonly、save/reopen 与 teardown，再决定是否建立 typed API；不得从本次
Plain Text handler 或命令名称推定参数和语义。Content Controls Product Batch 尚未结束，固定 Reviewer
按 batch cadence 稍后复核，不作为逐 Feature 同步审批器。

## 最新产品 checkpoint — Classic File > Exit bounded v1

该 checkpoint 应用 source：`4b34a86d3ba0c0d10bf81e66571b355f9081f328`；产品提交
`aaf9a858670abbeeff369230f0b2e84b8022f2a8`。状态 **VERIFIED WITH
KNOWN UNRELATED FAILURE**。官方 Writer 25.8.3.2 File 菜单 order 34 的 `.uno:Quit` 只作为 Classic
identity；Qt 通过 application-owned `root.close()` 进入既有窗口关闭保护，不向 LOK 猜测或发送 raw Quit。
无文档 Exit、dirty Save/Discard/Cancel、readonly、mouse/keyboard/focus/Accessible、document epoch、
Undo/Redo、源文件字节与实际保存后关闭均已覆盖。Close 仍是 document-owned APP-004；Exit 是
application-owned APP-006，两者没有混同。

DesignSafety **9/9**、Exit 定向 Design Lab **3/3**、Shared Core Smoke **11/11**。完整注册 CTest
**33/34**（2780.69s），DPR2 Design Lab **183/184**（673.51s）；唯一失败均为长期
`PARKED/HUMAN` 的 Qt Quick Save As post-Ready `selectedFile`，没有重复到绿。DPR2 首次调用遗漏
fixture environment 的无效失败已单独保留，随后按注册环境正确执行；既有 `DelegateModel::cancel` 与
engine-destruction incubation warnings 也保留。该 checkpoint 验证记录：
`.local/exit-feature-20261022/verification.json`；产品 diff SHA256 与强门禁 working patch SHA256 均为
`657ab5de81fc86e146d193418e6c9f2a8ca7c86671e8d2966009bea72b43dafb`。

**Active Milestone：single-document Writer lifecycle and common File workflows remains PARTIAL。** New、
Open、Recent、Save/Save As、Save a Copy、Close 与 Exit 的 common machine paths 已有真实闭环；Reload、
Print 和 remote/multi-window lifecycle 仍各自受已记录 contract 阻塞或未实现。当前 Feature v1 已退出，
exact-head CI 后重新按 0→70 用户价值选择下一个 READY，不继续把 Exit 的多窗口 90→95 边界扩成当前工作。

固定 Reviewer 对上一 proofreading Product Batch 的复核新增一个 **DEFERRED P2**：DPR1 与上传后的
DPR2 thesaurus 截图底部候选行可见裁剪；不影响 bounded workflow 的 P1 PASS，相关 dialog visual batch
再处理。Reviewer 建议的 interactive Hyphenation 已复用现有 evidence 刷新：manifest-bound runtime 对
`.uno:Hyphenate` 返回 `success=false`，无 JSDialog/window/action、无 dirty/history mutation，故
**PARKED**。RESUME WHEN：public 25.8-compatible LOK 暴露可控的官方 hyphenation dialog/action 与
deterministic teardown；不能把 receipt、Qt-only dialog 或自行断词器冒充 Writer 功能。

## 最新产品 checkpoint — Thesaurus bounded English current-word v1

该 checkpoint 应用 source：`0468ed917c1c5069b0ac66af15609e5d71e0d0d3`；只同步测试库存与有依据的
聚合 watchdog、未改变产品 deadline 的 validation maintenance HEAD：
`94871d5cf468a70e81d45f6726da1017cfc42d20`。状态 **VERIFIED WITH KNOWN
QUALIFICATION**。Qt 保留官方 Tools 菜单 `.uno:ThesaurusDialog` 与 Ctrl+F7 identity，
通过 typed Session/engine/worker API 打开真实 native Thesaurus dialog，读取原词、native labels、
关系标题和候选行，形成 SHA256 snapshot identity 后确定关闭；应用时重新打开并核对同一 snapshot、
精确候选 index 与文字，只允许 native replace action 修改当前词。raw UNO 继续在 session/helper 双层拒绝。

受控 `en-US` 当前词已经覆盖第一／中间／末尾页边界中的代表性候选、错误 index+文字拒绝、
selection/context invalidation、epoch/ticket/single-flight、stale/late result、readonly、helper
SIGKILL/restart、精确 Undo `+1` / Redo `0`、dirty、save/reopen 及独立 ODF oracle。原 Classic Tools
mouse、menu keyboard、Ctrl+F7、列表键盘选择、focus、Accessible 和运行时 en/zh_CN 切换均通过。
当前 v1 明确拒绝真实 text selection；在官方 same-paragraph selection identity 契约可验证前，不从可见
文本或 font catalogue 猜 selection。

运行身份是 LibreOfficeDev 25.8.3.2.0 / Core `f48bd21`；词典来自 LibreOffice dictionaries
`60e2852`，固定 OXT SHA256 `62590e3683064ac8605c9b89a1fabd2f6ff8654feafea16f1e25bbf595da3769`，
包含 pinned MyThes 所需的生成 index，并只进入 helper-owned profile。Spelling native **5/5**、
Thesaurus/Spelling UI **5/5**、Shared Core Smoke **11/11**、Writer Formatting **152/152**。
exact-source 完整 CTest 首轮 **30/34** 保留为负证据：除长期 Save As 外，shortcut 库存仍期待 31、
LogicHardening 180 秒与 Foundation 300 秒聚合 watchdog 过期。同步后 architecture-runtime、
LogicHardening **75/75**（202.50s）、Foundation **27/27**（313.55s）均通过，故 qualified composite
为 **33/34**，唯一未闭合项仍是 `PARKED/HUMAN` 的 Qt Quick Save As post-Ready `selectedFile`。
最新隔离 run `20261022-055332-a11213bd10` 证明宿主 Fcitx bus/service/PID/current IM 前后不变。

DPR1/DPR2 完整 Design Lab 各 **183/184**、各 **795 captures**；唯一失败均为相同 Save As 指纹。
两份 report 的 `qmlWarnings` 为空，但 DPR2 stdout 保留四条间歇性 `DelegateModel::cancel` 与 cleanup
14 items incubation warning，因此不声明 warning-free。代表截图位于 `.local/spelling-ui/` 与
`.local/thesaurus-feature-20261022/exact-0468ed9/dpr2/`。该 checkpoint 验证记录：
`.local/thesaurus-feature-20261022/verification.json`。

**Active Milestone review：Writer proofreading becomes genuinely usable 的 common controlled-en-US v1 DONE；
完整 proofreading 继续 PARTIAL。** Automatic Spell Checking、单次可选拼写更正和当前词 Thesaurus 已形成
真实可撤销、可保存、可重开的普通用户闭环。selected-text Thesaurus、连续多错误、Ignore/Change All、
个人词典、多 locale 与完整 VCL parity 作为 Advanced / DEFERRED，不继续用 90→95 边界阻塞新的 0→70
Writer 能力。下一 Product Milestone 将在 fixed Reviewer batch review 与当前 coverage 重排后选定；
Reviewer 不可用时标记 `REVIEW_PENDING`，其它 READY 工作继续。

## 最新维护 checkpoint — Qt i18n ownership correction

该维护验证应用 source：`3e661342604000b12d862cdfd925afb64fafea5a`；只增加 Design Lab 注册
watchdog 且未重编应用的 validation registration HEAD：
`98e99efcec1d2f3e9d01e1a89004e1ac1d952ca5`。状态 **VERIFIED WITH KNOWN
QUALIFICATION**。Production QML/C++ 现在只保留 English source text，`zh_CN` 翻译只存于
tracked Qt Linguist TS；production `LmTheme.tr(English, Chinese)`、`LmTheme.language` 及手写
Chinese command map 均为零。`UiLanguageController` + `QTranslator` + QML retranslate 继续支持
运行时 English/`简体中文` 切换，已打开 dialog、Accessible name、C++ error/status、动态
Classic command label 和未支持 locale 的 English fallback 均通过；Writer 文档文本、epoch、
dirty 与 Undo/Redo 不受 UI locale 切换影响。

TS 当前有 **966 active / 866 translated / 100 unfinished / 0 vanished-or-obsolete / 34
contexts**；100 条 unfinished 全部是不扩张手工翻译面的 LibreOffice-originated
`CommandLabels` 兼容边界，`.qm` 使用 `-nounfinished` 安全回退 English。`lupdate`
连续运行哈希稳定，source privacy guard 核对 **204** 个 tracked text files 并阻止新
legacy bilingual caller。DPR1/DPR2 Design Lab 各 **181/182**、各 **788 captures**；唯一
断言失败仍是长期 `PARKED/HUMAN` 的 Qt Quick Save As post-Ready `selectedFile`。stdout 中
保留已登记 `DelegateModel::cancel` / cleanup incubation warnings，不宣称 warning-free。

exact application source 的 Writer Formatting **154/154**；注册 CTest 合并结论 **32/33**：
首轮时所有非 Design Lab 套件通过，Design Lab 因陈旧 600s 聚合 watchdog 在仍前进时
timeout；standalone 测得 551.67s 后仅将注册 timeout 增至 750s，不改注册、环境或
产品 deadline，复验在 550.98s 自然结束并只剩同一 Save As 失败。初始 invalid
`String.arg()` warning、5 个 Classic 上下文 A11y label 回归、600s timeout 及 Save As 失败均保留为
negative evidence。历史验证记录：
`.local/i18n-ownership-2026-10-21/exact-3e66134/verification.json`。

该 bounded maintenance **DONE**，不改变产品 Milestone。后续 Active Milestone 和 READY 以上方最新产品
checkpoint 为准。

## 最新结构维护 checkpoint — Link domain ownership extraction

`859b141` 把 hyperlink/reference 的 Session/worker transaction state 与三个 QML dialog
从中心类抽入稳定 domain owner；writer-link-domain **8/8**、真实 hyperlink/reference 专项 **7/7** 通过，
未改变命令 identity、协议或产品行为。validation maintenance `c03e4d6` 同步新增注册测试的 planner
清单，并依据上述 225–230 秒实测把 Foundation 聚合 watchdog 调整为 300/330 秒；内部产品 deadline
没有改变。`859b141` hosted Static quality 因陈旧 planner 清单失败，修复后的 exact-head hosted CI 在 push 前
**NOT RUN**。固定 Reviewer 的 architecture-boundary 复核为 **REVIEW_PENDING**。

## 最近产品 checkpoint — Automatic Spell Checking bounded English v1

最近验证应用 source：`b7cc42690c4969c0b888a205fcb59c9e336e493e`。状态为 **VERIFIED WITH
KNOWN UNRELATED FAILURE**。Qt 保留官方 Tools 菜单与 Standard default-hidden slot 的
`.uno:SpellOnline` identity，通过 `writer.spellOnline` typed API 分发精确 `Enable:boolean`；
raw generic UNO 在 session/helper 双层 fail closed。只有当 SHA256 固定的 LibreOffice English
dictionaries 2025.04.01 OXT 在首次 office init 前被安装并在 helper-owned 隔离 profile 中核对
extension id/version/registered state 后，入口才 enabled；无词典时保持 visible but disabled。

Session/helper 双层绑定 epoch、ticket、native state、history 与 helper lifecycle。真实 off/on tile、
visible-cursor `mispelledWord`、Shift+F7、Tools menu mouse/keyboard/focus/Accessible、readonly、
dirty/history 不变、save/reopen、helper SIGKILL/restart、独立 ODF `content.xml` oracle 及 packaged-runtime
auto-discovery 均通过。词典打包进入 runtime manifest，入口清除外部 override，不读写用户
LibreOffice profile。开发中曾发现 shell `unopkg` 的 `javaldx` 会写 runtime `user/`，该路径已换成
direct `unopkg.bin` 并保留 negative evidence；后续重验 runtime 未被修改。
最近验证记录：`.local/spell-online-feature-2026-10-21/verification.json`。

针对性门禁 **5/5**、Shared Core Smoke **11/11**、writer-formatting **154/154**、完整注册
CTest 原始 **31/33**。两个本 Feature 引起的失败均是测试清单的陈旧数量假设：
Standard 库存 `32→33` 和 shortcut `29→30`；改为同时校验 32 个 default-rendered 图标、
33 个库存哈希及显式 Shift+F7 后，Design correction **5/5**、architecture correction **3/3**。
因此 qualified registered gate 为 **32/33**，唯一剩余是长期 `PARKED/HUMAN` 的 Qt Quick Save As
post-Ready picker，未归因于本 Feature。ignored evidence：
`.local/spell-online-feature-2026-10-21/verification.json`（SHA256
`52e9eae704ce6275f847828b39cad42642482c9383e9fdb916b171f318485613`）。

对话框工作仍 **DEFERRED**，不由 Automatic Spell Checking 的完成扩大声明；其当前
READY/PARKED 边界以上方 Active Milestone 声明为准。

## 近期产品 checkpoint — Selected-image Replace Image bounded PNG v1

历史验证应用 source：`9764dc07a961558f985d48aec1ee88918192964a`。状态为 **VERIFIED WITH KNOWN
UNRELATED FAILURE**。Qt 在官方 `Format > Image` order 3 的 `.uno:ChangePicture` / Replace Image
位置接入 `writer.replaceImage`。该 UNO 只作为官方 Classic UI identity；真实 mutation 使用经过 native
selected-frame 实验确认的 typed transport，在 helper 内部向 `.uno:InsertGraphic` 发送私有 PNG snapshot
的 `FileName:string` 与 `AsLink:boolean=false`，没有猜测 `.uno:ChangePicture` 的参数或把 Insert Image
入口冒充替换。

Session/helper 双层绑定 document epoch、selected graphic ID/generation、ticket、writable/readonly、
history 与 helper lifecycle。文件内容在排队前同步读取，并在 engine/helper 两侧转存到 test-owned/private
snapshot，消除用户选中后原文件变化的 TOCTOU；selection invalidation、stale/late result、timeout、helper
disconnect/restart 均 fail closed。成功要求 command receipt、精确 Undo `+1` / Redo `0` 与像素 oracle
共同成立；dirty 继续由 native ModifiedStatus 持有。真实替换、Undo/Redo、save/reopen、readonly 与
helper recovery 已覆盖，独立 ODF oracle 证明原图红色像素被预先捕获的蓝色 PNG 精确替换，正文、anchor
与 geometry 保持不变。

exact-source Image suite **14/14**，替换 targeted **3/3**；Classic DPR1/DPR2 各 **3/3**、各 2 张受控
截图且 QML warnings 为零；runtime Qt translation workflow **3/3**，已打开 picker 的中英热切换、
keyboard/mouse/focus/Accessible 与选区失效均通过。Shared Core Smoke 子测试 **11/11**，但一次 wrapper
前后宿主 CurrentInputMethod 从 `pinyin` 变为 `keyboard-us` 的观察不一致继续作为负证据保留，不能当作
host-safety PASS；随后无操作隔离 probe 及注册 `architecture-native-fcitx-isolated` 都证明 test-owned
bus/compositor/Fcitx，宿主 service/PID/current IM 不变。完整注册 CTest **29/30**，所有非 Design Lab
测试及本 Feature 通过；唯一失败是长期 `PARKED/HUMAN` 的 Qt Quick Save As post-Ready picker。
关键 ignored evidence：`.local/image-replacement-feature-v2-2026-10-21/`，替换 oracle SHA256
`26c7520f4ead3fada885f1196e1ae2259cafb1e0c40dcc3f109b0b99614b03e6`，完整 CTest log SHA256
`55dd41953bd932608b76da2f0e3b68e1a0561e64a153e0c1221a395ac13d0930`。

selected-image 的 insert、wrap、anchor action、caption、PNG replace 普通路径已形成 bounded common
slice；完整图片管理继续 **PARTIAL**。Crop 因 native teardown crash 仍 **PARKED**，anchor current-state
仍 **PARKED**。后继 `.uno:SaveGraphic` source/runtime preflight 也已完成并 **PARKED**：官方 25.8.3.2
定义零参数 slot，handler 无条件进入 `GraphicHelper::ExportGraphic` 的 VCL file picker；pinned LOK
返回 `success:false`、没有 window callback 或输出文件，Escape 后销毁 document 仍 SIGSEGV。Undo/Redo、
ModifiedStatus 与受控 ODF content/image bytes 未变化。ignored verification：
`.local/save-graphic-preflight-2026-10-21/verification.json`（SHA256
`3a1eebf3d00580ab60dbba7991e28e8f5427c02330a41570c0043f951f9f122d`）。RESUME WHEN：public
25.8-compatible LOK 提供 selected-graphic bytes 或非交互目标路径契约，并有确定 teardown；当前产品不得
dispatch 该命令。

后继 `.uno:CompressGraphic` source/runtime preflight 也已完成并 **PARKED**：官方零参数 slot 同步创建
`CompressGraphicDialog`，用户确认后才会在一个 Undo group 内重读图片并恢复 crop/mirror；当前 public LOK
没有可替代 dialog 的 typed 参数契约。pinned runtime 返回 `success:false`，8 秒内没有 JSDialog/window，
随后销毁 document 在 `SwModule::GetRedlineMarkPos -> IsExtraData -> SwViewShell::ImplEndAction` SIGSEGV。
没有接受 mutation；Undo/Redo 与 ModifiedStatus 保持 probe 前状态。ignored verification：
`.local/compress-image-preflight-2026-10-21/verification.json`（SHA256
`1f600d960cfa851110ade414ff30c239a064145121f058a00acb4b6f3a9eca48`）。RESUME WHEN：public
25.8-compatible LOK 暴露可控的官方 dialog，或有文档化 typed compression 参数与确定 teardown；当前产品
不得猜测 dialog defaults 或强制 dispatch。

后继 `Format > Image > Rotate or Flip` preflight 也已 **PARKED**：官方六条 rotate/flip 命令均为零参数，
rotation 由 `SwGrfShell::ExecuteRotation` 修改 `RES_GRFATR_ROTATION`，flip 由 `ExecAttr` 修改
`RES_GRFATR_MIRRORGRF`。但 pinned runtime 中，保存重开后以官方 `.uno:JumpToNextFrame` 重新取得的精确
图片选区上，`.uno:RotateLeft` 与 `.uno:FlipHorizontal` 均返回 `success:false / wasModified:false`，
UndoCount 保持 `0`，没有产生可接受 mutation；两条路径在 document destroy 时又 SIGSEGV。第一次未重开
的 RotateLeft 仅继承插图后的 dirty 状态，UndoCount 仍为 `1`，不能作为成功。ignored verification：
`.local/image-transform-preflight-2026-10-21/verification.json`（SHA256
`959442f215227fa239afc2226ca459e595fad3c331e9fa02dff890de0eadfa9e`）。RESUME WHEN：public
25.8-compatible LOK 能在 selected-image identity 下完成真实 transform，并提供精确一条 Undo、readonly、
save/reopen 与确定 teardown；当前产品不得从官方 VCL handler 推定 tiled LOK 实际可用。

图片 accessibility metadata preflight 也已 **PARKED**：官方 `.uno:ObjectTitleDescription` 只在恰好一个
marked object 上启用，异步 `ObjectTitleDescDialog` 读取并写入 Title、Description、Decorative；当前 public
LOK 没有等价 typed 参数。受控 Writer 图片已由 graphic-selection callback 精确确认，但命令返回
`success:false`，没有 `LOK_CALLBACK_JSDIALOG` 或 window id；插图已使文档 dirty，因此回执中的
`wasModified:true` 不是本命令 mutation 证据。销毁 document 又在同一
`SwModule::GetRedlineMarkPos -> IsExtraData -> SwViewShell::ImplEndAction -> doc_destroy` 路径 SIGSEGV。
ignored verification：`.local/image-alt-text-preflight-2026-10-21/verification.json`（SHA256
`cd535d525e2554c4f3dd0c012c05f1e07844b335dd8de3dd01478c348094186b`）。RESUME WHEN：public
25.8-compatible LOK 暴露可控官方 dialog 或文档化 object metadata typed API，并通过 selection identity、
history、readonly、ODF 与确定 teardown；当前产品不得伪造 accessibility metadata 编辑器。

连续三个 selected-image 后继都止于同一 public-LOK/dialog 或 teardown 边界，继续同族 preflight 的边际收益
已低于新能力。调度现切换到核心 proofreading：下一最高 machine-actionable READY 是把已验证的 test-owned
English dictionary user-profile registration 变成受控、可回滚、可打包的 helper profile provision，再闭合原
`Spelling and Grammar` 入口的单次 JSDialog 生命周期。必须使用 app-owned profile/授权词典；不得读取用户
LibreOffice profile，也不得从 `SpellOnline` boolean state 冒充真实拼写功能。

## 最近产品 checkpoint — Paragraph direct indents bounded collapsed-paragraph v1

历史验证应用 source：`eb7f03a90013c2194ac55b59df36919ac581ee17`。状态为
**VERIFIED WITH KNOWN UNRELATED FAILURE**。Qt 保留原 `Format > Paragraph…` 入口，通过
`writer.paragraphDialog` 打开有界 direct-indent 对话框。worker 必须先打开并校验官方 native
`ParagraphPropertiesDialog` 及三个 indent controls，再使用 typed `.uno:LeftRightParaMargin`
`LRSpace.*` 成员写入，最后重新打开 native dialog 读回精确值。原 public state callback 仍不可信，
没有被当作当前值。

该 v1 只接受 writable ordinary text 的 collapsed caret；任何文本 selection/mixed context 及 readonly
均 fail closed。Session/helper 双层绑定 epoch、context generation、ticket、history 与 helper lifecycle，
拒绝 raw `.uno:ParagraphDialog` / `.uno:LeftRightParaMargin`。真实 apply、Undo/Redo、dirty、save/reopen、
stale/late result、selection invalidation、disconnect/restart 与 readonly 已覆盖；独立 ODF oracle 验证受控
Alpha 段落的 `fo:margin-left`。原 Classic 入口覆盖 mouse/keyboard/focus/Accessible、readonly 与中英
runtime retranslation。

exact-source Writer domain state **9/9**、真实 Paragraph workflow **3/3**（16.331s）、DPR1/DPR2
Classic 各 **3/3** 且各 3 captures，report source 均为 `eb7f03a` 且零 QML warning。ignored 记录
历史验证记录：`.local/paragraph-indent-feature-2026-10-21/verification.json`（SHA256
`795fa57792e2b4db79e7c8cd9b3fcedfe8bb83598a9e9f4a94f649ec94eff4eb`）。candidate 完整 writer-formatting 在注册 watchdog
从 1080 秒有依据上调到 1200 秒后 **PASS 1090.56s**；该变更未改产品 request deadline 或注册
的其它语义。registered strong gate 合并结论 **29/30**，唯一失败是长期
`PARKED/HUMAN` 的 Qt Quick Save As post-Ready picker。Shared Core Smoke **11/11**；隔离 run
`20261021-032523-9aeeeb4f62` 证明宿主 Fcitx bus/service/PID/current IM 前后不变且没有 broad
process cleanup。初次缺 runtime、recovery 预期诊断、1080 秒超时与 Save As 失败继续作为负证据保留。

Paragraph before/after spacing（`.uno:ULSpacing`）、selection/mixed state 和其它 Paragraph dialog 设置
继续 **PARKED / PARTIAL**；这些 90→95 边界不阻塞新能力。重新核对覆盖表与 ignored evidence 后，
`.uno:DrawText` / Text Box 已确认于 2026-10-18 完成五种 pinned-runtime probe 并因全部 no-op 进入
**PARKED**，不得重复或强制 dispatch。Dynamic-content 当前剩余的 Chart/Frame/Text Box 都有已记录的
native blocker，因此该 Milestone 保持 **PARTIAL / PARKED**，转入新的 selected-image placement 产品切片。
该 checkpoint 的后继已完成上方 selected-image anchor action-only v1；当前 checked/current-state 缺失仍
PARKED，不从最后请求推断。

## 最新产品 checkpoint — Insert Caption table + selected-image bounded common v1

历史验证应用 source：`5b781e17697ffb4a83548bac1af5f8e5f83e7862`。状态为
**VERIFIED WITH KNOWN UNRELATED FAILURE**。Qt 保留官方 Insert 菜单 order 16 的单一
`.uno:InsertCaptionDialog` / `Caption...` 身份，并在既有 current-table v1 之外加入当前已选中、可写图片的
typed workflow。固定 Writer 25.8.3.2 的真实 native dialog 证明图片目标使用 Figure category（index 5）、
Arabic numbering（index 6）和 Below position（index 1）；worker 必须逐项匹配该 JSDIALOG contract 后才会
写入 caption 并点击 OK，不从图片 geometry、菜单名或 table contract 猜目标。

Session/helper 双层绑定 document epoch、graphic ID/generation、单 pending intent、readonly/history 与 helper
lifecycle。选区变化、stale/late result、timeout、disconnect/restart 均 fail closed；成功要求原生 dialog
response/close、Undo 精确 `+1`、Redo `0`。ODF oracle 验证唯一图片保持、`Figure 1: Selected image 中文`、
`text:sequence name="Figure"` value `1` / formula `ooow:Figure+1`，Undo 删除题注而保留图片，Redo 与
save/reopen 恢复完全相同的 sequence/caption。

exact-source Formatting **6/6**、DPR1 Figure+Table Caption **4/4**；candidate 完整 writer-formatting
**PASS 1076.52s**，Shared Core Smoke **11/11**，DPR2 **4/4**、6 captures，DPR1/DPR2 report 均零 QML
warning。registered strong gate **29/30**；Design Lab **175/176**，唯一失败仍为长期
`PARKED/HUMAN` 的 Qt Quick Save As post-Ready picker。isolated native Fcitx 与 test-owned smoke 均
PASS，launcher 观察到宿主 service/PID/current IM 前后不变。第一次 UI run 的同步 focus 断言、第二次在
`Ctrl+End` context callback 前过早插图的 stale-context 拒绝，以及 native preflight 两次在 dialog 打开时
销毁 document 的 core dump 都作为负证据保留。ignored 验证索引：
历史验证记录：`.local/image-caption-feature-2026-10-20/verification.json`（SHA256
`e2c3afef851e325e16a4f7d7c02181e7438c315d0282e97dffcd3b6b34b4ab6b`）。

**当前 Active Milestone：Writer dynamic-content maintenance remains genuinely usable（PARTIAL）。**
Table + selected-image Caption 已达到 bounded common v1；frame/drawing/object target、自定义
category/numbering/position/options 和复杂 nested/protected contexts 继续 **DEFERRED / PARTIAL**，不再用
Caption 的 90→95 阻塞新能力。下一最高 machine-actionable READY 是官方 Insert order 12
`.uno:DrawText` / `Text Box` 的独立 source/runtime contract preflight；必须先证明 target、交互、history、
readonly、save/reopen 与 teardown，不能把 Qt-only drawing fixture 当作 Writer Text Box。该 Caption Product
Batch 的固定 Reviewer 复核在 exact-head push 后执行；Reviewer 不阻塞该独立 READY。

## 最近产品 checkpoint — Insert Caption current-table bounded v1

历史验证应用 source：`6bb5bf6c51252580b696b0a2414b33784fd24ed0`；同一 checkpoint 还包含
Foundation 旧 HTML recovery spy/断言修复 `eb7db53de5f620c4d76484683a2af23f4c30e393`。状态为
**VERIFIED WITH KNOWN UNRELATED FAILURE**。Qt 现已把官方 Insert 菜单 order 16 的
`.uno:InsertCaptionDialog` / `Caption...` 接到当前可写、普通单层 table cell 的 bounded typed workflow。
worker 驱动真实 native `InsertCaptionDialog` JSDIALOG，要求精确的 `caption_edit`、Table category、
Arabic numbering、Above position 与 OK/Cancel transport；generic raw command 不能绕过 typed API。

Session/worker 复用 document epoch、text/table context generation、单 pending ticket、readonly/history 与
helper lifecycle guard。selection invalidation、stale/late result、disconnect/restart 和 timeout 均 fail closed；
成功由 dialog response/close 及 exact Undo `+1`、Redo `0` 共同确认，dirty 继续由 native ModifiedStatus
持有。独立 ODF oracle 验证 `Table 1: Example caption 中文`、精确 Table sequence、Undo/Redo、
save/reopen 以及 table/cell 结构。exact-source Formatting **5/5**、DPR1/DPR2 Classic 各 **3/3**
且各四张受控截图、report 零 QML warning，Shared Core Smoke **11/11**。candidate registered gate
**28/30** 中 Caption/product suites 全部通过；修复并独立复验 Foundation stale assertion 后合并结果
**29/30**，唯一失败仍为长期 `PARKED/HUMAN` 的 Qt Quick Save As post-Ready picker。isolated GUI
记录证明宿主 Fcitx service/PID/current IM 前后不变。ignored 验证索引：
`.local/table-caption-feature-2026-10-20/verification.json`（SHA256
`08195b74019b08eb0639c27b0d73d56df8c296cb18f44fe16f0a992063fc5285`）。

**当前 Active Milestone：Writer dynamic-content maintenance remains genuinely usable（PARTIAL）。**
current-table Caption v1 已闭合普通用户路径；Figure/image、frame/object/drawing、category/numbering/position/
options 和复杂表格目标继续 **DEFERRED / PARTIAL**。重新比较依赖解锁与 0→70 用户价值后，下一最高
machine-actionable READY 是当前图片 target 的独立 `.uno:InsertCaptionDialog` official/native contract
preflight：先证明 graphic-selection target identity、实际 dialog category/position、history、readonly、save/reopen
和 teardown，再决定是否扩展 typed API；不得从 table dialog 数值或可见图片 geometry 推定契约。

## 最新产品 checkpoint — Guarded HTML export bounded v1

历史验证应用 source：`de32c4787b2263e304c34c9f4edc395ce5f00284`（产品实现提交
`37354bddb95375fa022ff8eed3ed4c2a7b7ee1e6`，其后仅增加 recovery 测试）。状态为
**VERIFIED WITH KNOWN UNRELATED FAILURE**。Qt 现已把官方 File 菜单 order 22 的
`.uno:ExportTo` / `Export...` 身份连接到明确限定为 HTML 的 typed picker；没有伪造 LibreOffice
原生通用 Export dialog 或高级 filter options。可写 dirty、clean 与 readonly 文档均通过真实
Writer `html` filter，输出包含英文/中文正文；当前 ODT identity、title 和 source bytes 在 export
阶段不变，raw native dialog dispatch 不能绕过 typed API。

session/worker 双层拒绝 current-file、符号链接、硬链接、错误后缀与未验证 target，复用
epoch/request/type、exclusive-operation、timeout、close、helper disconnect/restart 边界。真实负证据表明：
Writer 在已经 dirty 的文档上执行 HTML `storeToURL` 会改变 Core 的 modified baseline；Undo 后虽然正文
恢复，Redo 可恢复未保存正文却报告 false-clean。应用因此在 dirty HTML export 成功后撤销
clean-history boundary 信任，允许 Undo/Redo 继续使用，但在一次真实 Save 前保守保持 dirty/unknown，避免
静默漏报未保存内容。该 native baseline 行为保持 **DEFERRED**，没有用猜测的 `.uno:Modified` 重置。

应用 source `37354bd`、validation source `de32c47` 的 Foundation HTML/worker identity **2/2**（含 test-owned
helper 强杀、quarantine、重启与恢复后导出）、Formatting 相邻独占操作 **8/8**、DPR1/DPR2
实际 Classic workflow 各 **3/3**（各 5 张受控截图，report 零 QML warning）、test-owned GUI 中 Shared
Core Smoke **11/11**。registered strong gate **29/30**；Foundation、Logic、Formatting、Architecture、
isolated native Fcitx、A11y 与 compiled smoke 全部通过，唯一失败仍是长期 `PARKED/HUMAN` 的 Qt Quick
Save As post-Ready selected-file fingerprint。宿主 Fcitx service/PID/current IM 前后不变。ignored
历史验证记录：`.local/html-export-feature-2026-10-20/verification.json`（SHA256
`f4c33d2983f1ce496f39ac831e2a8c0530ae6d5a165bdf0b16eee228a782c7b4`）。

**当前 Active Milestone：Writer dynamic-content maintenance remains genuinely usable（PARTIAL）。**
Title、Page Number、Page Count、Fixed Date 与 Update Fields 已形成 bounded common machine slice；本轮对
Variable Time、Author、Subject 和 Print Preview 的独立固定源码/runtime preflight 都未获得可执行 state
contract，均精确 PARKED，没有从相邻 handler 或命令名称猜测功能。重新比较 0→70 用户价值后，下一最高
machine-actionable READY 是官方 `Insert > Caption...`（`.uno:InsertCaptionDialog`）对当前图片/表格上下文的
source/runtime contract preflight：先确认 native target identity、dialog/action transport、history、readonly、
save/reopen 与 teardown；证据不足则 PARKED 并继续跨 workstream 调度，不能用 Qt-only caption fixture 冒充功能。

## 最新产品 checkpoint — Insert Title Field bounded v1

历史验证应用 source：`f2be53bc52b026e07b974c9924f5339f21b3de33`。状态为
**VERIFIED WITH KNOWN UNRELATED FAILURE**。固定 Writer 25.8.3.2 的 Field popup、SDI 与
`textfld.cxx` 证明 `.uno:InsertTitleField` 是无参数的 DocumentInfo `DI_TITLE` 字段插入；Qt 现已在原
Standard Field dropdown 与 `Insert > Field` 第七项连接 typed API。命令只接受当前 epoch、可写且原生
可用的精确正文光标，并与其它 automatic-content 插入共享单一 pending intent；generic raw JSON 参数在
session/helper 边界前拒绝。

受控 ODT 的 `dc:title` 为 `LibreOffice Modern Field Title 中文`。真实插入显示完全相同的文字并生成唯一
`<text:title>`；Undo 删除并回 clean，Redo 恢复并回 dirty，保存重开保持字段和 metadata title。readonly、
stale epoch、重复 pending、selection/context invalidation 与 helper 强杀/重启均 fail closed；原 Classic
mouse/Return、document focus、Accessible 与 disabled 状态已验证。exact-source targeted Formatting
**5/5**，DPR1/DPR2 Classic 各 **3/3** 且 report 零 QML warning，完整 writer-formatting **PASS**，
Shared Core Smoke **11/11**。registered strong gate **29/30**，唯一失败仍为长期 `PARKED/HUMAN` 的 Qt
Quick Save As post-Ready picker；isolated native Fcitx **PASS**，宿主 service/PID/current IM 前后不变。

首次 fixture 缺少 `meta.xml`、第二次缺少对应 ODF manifest entry，以及过长 test-owned
`XDG_RUNTIME_DIR` 导致 `QLocalServer` listen error 17 的失败均保留；修正的是测试输入/运行根，不是降低
产品断言。历史验证记录：`.local/title-field-feature/exact-f2be53b/verification.json`（SHA256
`58d91a3d60e5e0e36d8231de4a025005c806a0a58e08e21bd7134ab7510bf3db`）。

**当前 Active Milestone：Writer dynamic-content maintenance remains genuinely usable（PARTIAL）。**
Title Field 已闭合普通用户 bounded v1；Update All 与 Update Selected Field 继续按各自证据 PARKED，完整
field management 仍 PARTIAL。下一最高 machine-actionable READY 是同一官方 metadata-field 组的
`.uno:InsertAuthorField` 独立 source/runtime preflight；不得从 Title 的 handler 邻接关系推定 native state、
history 或显示语义。Author/Subject 如能各自闭合，可与 Title 组成一次有意义的 Product Batch 后触发固定
Reviewer；任一 contract 不足则精确 PARKED 并重新排序。

## 最近产品安全 checkpoint — Update Selected Field fail-closed

历史验证应用 source：`69e1c0ce477406e85e6afa9270ea05b0169d327e`。状态为 **PARKED WITH
VERIFIED FAIL-CLOSED GUARD / KNOWN UNRELATED FAILURE**。固定 25.8.3.2 源码确认
`.uno:UpdateSelectedField` 只更新当前 cursor field，并创建独立 Undo；但 manifest-bound runtime 不发布
该命令或 field dialog 的 state/value，也不提供可由 Qt 验证的 current-field identity。受控双 reference
文档证明命令会把当前 `Ref: Old target` 更新为 `Ref: NewTarget`，同时另一个 reference 也刷新；原始
command receipt 仍为 `success=false`。一次 Undo 虽把 history 从 2 降到 1，却没有把当前可见 field
恢复为 `Ref: Old target`，所以不能把 history count 冒充正确 Undo/Redo 语义。

generic raw `.uno:UpdateSelectedField` 现由 session/helper 双层在 mutation 前拒绝，原 Classic 入口继续
disabled reference。exact-source targeted fields **6/6**、完整 writer-formatting **PASS**、Shared Core
Smoke **11/11**；registered strong gate **29/30**，唯一失败仍是长期 `PARKED/HUMAN` 的 Qt Quick Save
As post-Ready picker。isolated native Fcitx **PASS**，宿主 service/PID/current IM 前后不变。首次 targeted
运行使用过长 `XDG_RUNTIME_DIR` 导致 Unix socket `EEXIST` 的失败日志保留；改用短 test-owned runtime 根后
通过，不将环境失败归为产品缺陷。历史验证记录：
`.local/update-selected-field-preflight-2026-10-20/verification.json`（SHA256
`ec0e94798badce7748866affbd4ed481c6e7465fbb177c0148b260858c3bfafa`）。

**REASON：**public LOK 缺少权威 current-field identity，且真实 Undo 后可见 field 结果错误。
**ATTEMPTED：**固定官方 handler/Undo source，运行两-reference native mutation/history 探针，并在两层
generic dispatch fail closed。
**RESUME WHEN：**public LOK 提供稳定 current-field identity/state，且 pinned/upstream runtime 的 exact
update → Undo → Redo 可见值、dirty/history 与 save/reopen 契约通过。该项不阻塞其它 dynamic-content READY。

**当前 Active Milestone：Writer dynamic-content maintenance remains genuinely usable（PARTIAL）。**
Update Fields 和受控 external web follow/open 已闭合 bounded v1；Update All/external-link refresh 与
Update Selected Field 均按各自真实 contract PARKED。下一项必须重新比较其它 0→70 Writer 能力，不因
连续相邻 Update 菜单项继续深挖同一 blocker。

## 最近产品 checkpoint — External web hyperlink opening bounded v1

历史验证应用 source：`64da8ff997530e93dceff837b496f2c827be823b`。状态为
**VERIFIED WITH KNOWN UNRELATED FAILURE**。Qt 现已把真实 Writer 文档中的 Ctrl+单击链接连接到
argument-free `.uno:OpenHyperlinkOnCursor`，只接受当前 epoch 的
`LOK_CALLBACK_HYPERLINK_CLICKED` 所返回目标；URL 经过严格 UTF-8、长度、控制字符、scheme、host 与
userinfo 校验，只允许 http/https。应用在调用平台 URL handler 前显示明确确认框，默认焦点为 Cancel；
取消、陈旧 request/epoch、重开、reset、helper 断开/重启均不能打开目标。readonly 文档允许安全导航，
操作不改变 dirty 或 Undo/Redo history，generic raw command 参数在 session/helper 双层拒绝。

pinned runtime 的直接 Ctrl+mouse 即使命中精确链接 rectangle 也未发出 callback，因此产品路径在真实
LOK mouse release 后再排队官方无参数 command；off-link 仍由 Core 安全 no-op，不从 Qt 文本或 geometry
猜 URL。exact-source targeted Formatting **4/4**、完整 writer-formatting **PASS**、Shared Core Smoke
**11/11**，DPR2 原 Classic workflow **5/5**（13 captures），完整 Design Lab **171/172**（760 captures）；
所有 hyperlink 场景与中英 runtime retranslation、mouse/Escape/Open、focus/Accessible 均通过，report
零 QML warning。registered strong gate **29/30**，唯一失败是长期 `PARKED/HUMAN` 的 Qt Quick Save As
post-Ready selected-file fingerprint；没有重跑到绿。验证索引：
`.local/hyperlink-open-feature/exact-64da8ff/verification.json`（SHA256
`83ab06394988f06acc2d9f68ad5f05f1d09882d8ac71709ad1cea4c82a748624`）。

**当前 Active Milestone：Writer dynamic-content maintenance remains genuinely usable（PARTIAL）。**
Update Fields 与受控外部 web hyperlink follow/open 已闭合 bounded v1；Update All / external-link refresh
继续按下方契约 PARKED。mail/file/document-internal target、链接编辑/移除和复杂 selection 属于独立
DEFERRED/PARKED 边界，不能把当前安全 follow workflow 扩大为完整 hyperlink management。exact-head CI
闭环后重新排序下一项 0→70 Writer READY；Feature checkpoint 不是自治停止条件。

## 最近产品安全 checkpoint — Update All / external-link refresh

历史验证应用 source：`5be6748d15587eb52193a41c724c42cb859b6f7d`。状态为 **PARKED WITH
VERIFIED FAIL-CLOSED GUARD / KNOWN UNRELATED FAILURE**。官方 Writer 25.8.3.2
`basesh.cxx` 的 `FN_UPDATE_ALL` handler 会先调用
`EmbeddedObjectContainer::setUserAllowsLinkUpdate(true)`，随后更新全部 links，并串行触发 fields、indexes、
charts、reformat 与 OLE preview；这不是已闭合 `.uno:UpdateFields` 的安全同义操作。当前 public LOK/session
没有提供完整 external-target catalogue、信任/提示、target identity、rollback 与结果契约，因此
`.uno:UpdateAll` 和 `.uno:UpdateAllLinks` 的 generic raw dispatch 现由 session/helper 双层显式拒绝。

定向 exact-source 测试 **3/3**：可写受控 ODT 的 dirty/history/字节身份不变，direct helper 对两个命令均
返回匹配 epoch/intent 的 `editUnchanged`。registered strong gate **29/30**；writer-formatting、
foundation-safety、architecture-runtime、test-owned native Fcitx 等其余 29 suite 全部通过，唯一失败为长期
`PARKED/HUMAN` 的 Qt Quick Save As post-Ready picker，负证据保留且未重跑到绿。Shared Core Smoke
**11/11**，source identity 精确、working patch 为空；隔离记录证明宿主 Fcitx owner/PID/current IM 前后不变。
历史验证记录：`.local/update-all-guard-feature/exact-5be6748/verification.json`（SHA256
`d80e76b0aef15b52a682638959f93ec5f4df0d653423afd823f73533edee63a0`）。

**REASON：**无法在自动更新前列举并授权 external links/charts/OLE targets，也无法给出完整失败/回滚语义。
**ATTEMPTED：**固定官方源码/SDI/command identity，验证当前 runtime 边界，并在两层 raw path fail closed。
**RESUME WHEN：**受支持的 public API 提供完整 target catalogue、信任/提示、结果与 rollback contract，或
存在可证明不触及外部资源的独立有界 target set。该 PARKED 项不阻塞其它 dynamic-content / Writer READY。

## 最近产品 checkpoint — Update Fields bounded v1

历史验证应用 source：`14cab8b437e4d500334c98f85eeb832929602ad4`。状态为 **VERIFIED WITH
RETAINED NEGATIVE EVIDENCE / REVIEW_PENDING**。Qt 现已把官方 `Tools > Update > Fields` 与 `F9`
连接到 argument-free typed `.uno:UpdateFields` API；generic raw dispatch 被 session/helper 双层拒绝。
命令只允许当前 epoch 的可写文档，在可靠 native Undo/Redo history、无恢复/保存/导出或其它独占操作时
启动。selection invalidation、重复请求、stale/late result、timeout、helper disconnect/restart 均有明确
guard；readonly 和失败前置不会产生 dirty 或 history，成功更新由 native ModifiedStatus 持有 dirty。

受控 ODT 使用 range bookmark：source 从 `Old target` 改为 `NewTarget` 后，缓存的 bookmark reference
由 `Old target` 更新为 `NewTarget`；pinned Core 原始 command receipt 仍为 `success=false`，因此产品不把
布尔回执冒充事实，而以 readonly/history 不变量、dirty/save/reopen 和独立 ODF oracle 闭合工作流。
exact-source writer-formatting、Design Lab、Architecture Runtime 与完整 registered CTest **30/30**；
Shared Core Smoke **11/11**，test-owned private GUI run 记录宿主 Fcitx service/PID/current IM 前后不变。
DPR1/DPR2 原 Classic mouse/keyboard/F9/readonly/focus/Accessible 各 **5/5**，截图报告零 QML warning。
第一次漏传 runtime、Find/paste 删除 bookmark、per-character key 输入只保留首字符、以及旧 pre-final
shortcut-count 失败均作为 ignored 负证据保留；后者已由 exact architecture test 与完整门禁确认修复。

**当前 Active Milestone：Writer dynamic-content maintenance remains genuinely usable（PARTIAL）。**
Update Fields 普通 v1 已闭合；Update All / external-link refresh 已按上方证据 fail closed 并 PARKED；
这不等同于 index、selected-field actions 或完整 field management。下一项产品 READY 在 exact-head CI 后
按新的 0→70 用户能力重新排序；不得从本命令
推断相邻 Update actions 共用相同生命周期或成功语义。固定 Reviewer 尚未到 Product Batch 边界，保持
**REVIEW_PENDING**，不阻塞独立 READY。

## 历史产品 checkpoint — Literal Find All bounded v1

历史验证应用 source：`5854833621376daf29375c17acf105870f6621bc`；产品实现提交为
`2c815038a1d0751399ea1bfc8ffa5c567e3379d8`，后两笔提交只同步测试 focus 顺序和代表性截图。
状态为 **VERIFIED WITH KNOWN UNRELATED FAILURE / REVIEW_PENDING**。Qt 现已把原 Find Bar 的
`Find All` 入口连接到 `.uno:ExecuteSearch` `SearchItem.Command=1` typed API，并严格解析同 query、
`highlightAll=true`、Writer part `0` 的有界 search-result selection。结果计数来自结构化 rectangle entry，
不从拼接 selected text、UI 字段或回调次数猜测；1–256 个 entry、最多 1024 个 rectangle 和 64 KiB payload
以外均 fail closed。

Session/helper 复用现有单一 search ticket、epoch/context、deadline、reopen quarantine 与 helper restart
边界；readonly 可导航，Find All 不产生 edit intent、dirty 或 Undo/Redo history，并使旧的 current-match
Replace identity 失效。正常 3/1/0 匹配、保存重开精确 `content.xml`、stale/late、selection invalidation、
timeout、helper kill/restart、原 Classic mouse/Return/focus/Accessible、中英 UI 与真实选区 geometry 已验证。
targeted Logic **4/4**、Formatting workflow **3/3**、Classic workflow **5/5**；registered strong gate
**29/30**，其余 suite（含 isolated native Fcitx **3/3** 和 isolation safety **7/7**）通过，唯一失败仍为
既有 `PARKED/HUMAN` 的 Qt Quick Save As post-Ready picker。完整 DPR1 Design Lab **168/169**、750 张
PNG，只保留同一 Save As fingerprint；exact-head targeted DPR1 **5/5**、DPR2 **6/6**，报告均零 QML
warning。首次漏传 runtime、错误比较 ODT ZIP 容器字节及完整门禁的 Save As 负例均保留。历史验证记录：
`.local/find-all-feature/exact-2c81503/verification.json`（SHA256
`27775c2780624187ae1bd0bb473325f866fa66a5822cec65acec8b27884f1d7f`）。

**当前 Active Milestone：Writer literal search common workflows bounded machine v1 DONE；完整 Search / Writer
继续 PARTIAL。** Literal Find、current-match Replace、Replace All 与 Find All 已覆盖普通用户的常用 literal
workflow。regex、diacritics、保护/复杂 selection 属于 Advanced / DEFERRED，不用同一 Feature 的 70→90
阻塞新的 0→70 能力。Character Highlighting 已有 pinned-runtime 无 mutation 负证据并保持 **PARKED**，
不会重新当作 READY。Find/Replace Product Batch 的固定 Reviewer 复核为 **REVIEW_PENDING**；在没有当前
action-time Human confirmation 时不发送代表性消息，也不阻塞 exact-head CI 后重新排序的独立产品工作。

## 历史产品 checkpoint — Soft Hyphen bounded v1

历史验证应用 source：`ad169bc08e1aaa6470b5d4d536b69ae9148428ac`。**VERIFIED WITH KNOWN
UNRELATED FAILURE / REVIEW_PENDING。** Qt 现已连接官方
`Insert > Formatting Mark > Insert Soft Hyphen`、`.uno:InsertSoftHyphen` 与 `Ctrl+-`，并通过 typed
argument-free API 限制为当前 epoch 的可写、折叠 ordinary text cursor。raw 参数、stale
epoch/text/caret、selection replacement、readonly、重复 pending 与 helper disconnect/restart 均 fail closed。
pinned Core 对真实 mutation 仍返回 `success=false/wasModified=false`，所以 typed completion 只在 native
history、selection、caret 与 paragraph 后置条件同时满足后确认。A11y 会把 U+00AD 归一化为可见 `-`；
精确字符身份由保存后的 ODF oracle 证明：baseline/undo 为 0，applied/redo/reopened 为 1。

exact-source targeted Formatting **5/5**、完整 Formatting **138/138**、原 Classic mouse/Return/
`Ctrl+-`/focus/Accessible/readonly DPR2 **5/5**（9 张 PNG、report 零 QML warning）、shortcut registry
**3/3**。registered strong gate **29/30**，唯一失败为既有 `PARKED/HUMAN` 的 Qt Quick Save As
post-Ready picker；排除且仅排除该项的完整 DPR1 **167/167、748 captures**，report 零 QML warning，
isolated native Fcitx **3/3**。DPR1 teardown 的 11-item engine cleanup warning、第一次漏传
`LM_TEST_DOCUMENT` 的 Validation 初始化失败、raw false receipt/A11y normalization 与原 strong-gate
Save As failure均作为负证据保留。历史验证记录：
`.local/special-whitespace-soft-hyphen-feature-2026-10-20/exact-ad169bc/verification.json`（SHA256
`ad2406829c889ac3224b70206709232c21b03e7b3ec82621b801f0a45d0f022d`）。前三个常用 Formatting Mark
插入已组成 bounded Product Batch；selection replacement、table/protected/complex contexts 与其余五个低频
标记继续 **DEFERRED / PLANNED**。固定 Reviewer 的封存自评和请求已准备，但消息尚未发送，因此为
**REVIEW_PENDING**，不阻塞新的高价值 READY。


**当时 Active Milestone：Core character formatting and document authoring remains genuinely usable（PARTIAL）。**
连续三项 special-whitespace Feature 已达到 Product Batch 检查点；剩余低频标记的 90→95 收益低于新的
0→70 能力。exact-head CI 闭环后，下一最高 machine-actionable READY 是官方 Formatting toolbar
`Increase Font Size` / `Decrease Font Size`（`.uno:Grow` / `.uno:Shrink`）的 source/runtime contract
preflight：复用已验证的 FontHeight current/mixed state，但不得从按钮名称推断 mutation、步进、边界、
history 或 readonly。若 public LOK 契约足够，再闭合 typed action 与原 Classic 入口；否则精确 PARKED 后
重新排序。

## 最近产品 checkpoint — Non-breaking Hyphen bounded v1

历史验证应用 source：`d5807bd88a8816056cd2f8dac9b3b8aaccb5c2a2`。**VERIFIED WITH KNOWN
UNRELATED FAILURE。** Qt 现已连接官方 `Insert > Formatting Mark > Insert Non-breaking Hyphen`、
`.uno:InsertHardHyphen` 与 `Ctrl+Shift+-`，并使用 typed argument-free API 限制为当前 epoch 的可写、
折叠 ordinary text cursor。raw 参数、stale epoch/text/caret、selection replacement、readonly、重复 pending
与 helper disconnect/restart 均 fail closed；pinned Core 的 raw receipt 即使修改成功仍为
`success=false/wasModified=false`，因此 typed completion 由 native history、selection、caret 与 paragraph
后置条件确认。LibreOffice A11y 会把 U+2011 显示为普通 `-`，精确字符身份只由保存后的 ODF oracle
确认：baseline/undo 为 0，applied/redo/reopened 为 1。

exact-source targeted Formatting **5/5**、完整 Formatting **135/135**、原 Classic mouse/Return/
shortcut/focus/Accessible/readonly **5/5**（9 张 PNG、report 零 QML warning）、shortcut registry **3/3**，
test-owned private GUI session 内 Shared Core Smoke **11/11**。registered strong gate **29/30**；完整
Design Lab **164/165**，唯一失败均为既有 `PARKED/HUMAN` 的 Qt Quick Save As post-Ready picker。
exact-source DPR2 排除且仅排除该项后 **164/164、739 captures**，report 零 QML warning；日志保留
两个 `DelegateModel::cancel` 和 cleanup 16-item warning。
Architecture Runtime、Foundation、isolated native Fcitx 与其余 suite 全部通过；16 个 private GUI run
均记录 host Fcitx observation unchanged、owned root removed 且未使用 broad cleanup。targeted Design Lab
teardown 的 1 个 incubation-item warning、第一次漏传 runtime 的 Validation 初始化失败和 raw preflight
receipt/A11y 负证据均保留。历史验证记录：
`.local/special-whitespace-hyphen-feature-2026-10-20/exact-d5807bd/verification.json`（SHA256
`77d5887aad64c104741d97df81744709935929dfc3e00ac07d959df927e46ebe`）。selection replacement、
table/protected/complex contexts 继续 **DEFERRED**；Soft Hyphen 与其余 formatting marks 保持独立契约。

## 最近产品 checkpoint — Non-breaking Space bounded v1

历史验证应用 source：`4769f6a8299c46049df1d118b0a705290465aca0`。**VERIFIED WITH RETAINED
NEGATIVE EVIDENCE。** Qt 现已连接官方 `Insert > Formatting Mark > Insert No-break Space`、
`.uno:InsertNonBreakingSpace` 与 `Ctrl+Shift+Space`，通过 typed argument-free API 将普通正文折叠光标
限制在当前 epoch/native context。raw 参数、stale epoch/text/caret、selection replacement、readonly、重复
pending 与 helper disconnect/restart 均有 fail-closed 证据；成功不采信 pinned Core 的
`success=false/wasModified=false` raw receipt，而由 native Undo `+1`、Redo `0`、selection identity、
caret `+1` 与 paragraph 变化共同确认，再以保存后的 U+00A0 精确 ODF oracle 验证
baseline/undo 为 0、applied/redo/reopened 为 1。dirty、Undo/Redo、save/reopen、原 Classic
mouse/Return/shortcut/focus/Accessible 与 readonly disabled/non-mutation 已闭合。

exact-source targeted Formatting **5/5**、完整 Formatting **132/132**、test-owned GUI session 内 Shared
Core Smoke **11/11**；registered strong gate **29/30**，唯一失败仍为既有 `PARKED/HUMAN` 的 Qt Quick
Save As post-Ready picker。exact-source 完整 DPR1 **161/162、731 captures**（同一 Save As 失败）；DPR2
以当前二进制 89 个显式函数仅排除该项后 **161/161、730 captures**。两份 report 的 `qmlWarnings` 均为空，
但文本日志保留 DPR1 的两个间歇 `DelegateModel::cancel` 与 cleanup 13-item warning，以及 DPR2 cleanup
8-item warning；没有用重跑抹掉。targeted DPR1/DPR2 各 **5/5**、各 9 张 PNG且未产生新 QML runtime
warning。source privacy/i18n、handoff 68/68、validation planner 14/14、Mermaid 与 qmllint command 均通过，
但全仓 qmllint 仍有既存静态 warnings，不能扩大为 warning-free。

第一次完整 Formatting 调用因漏传 `LM_LO_RUNTIME` 从首个 open 起失败，随后在失败继续路径崩溃；首次
全 DPR1 又因未刷新 CMake 的 configure-time source identity 而报告旧 `1b1640e`；两者均作为
INFRA-invalid 日志保留，未当作产品回归或 PASS。历史验证记录：
`.local/special-whitespace-feature-2026-10-19/verification.json`（SHA256
`4be648bcd7627788946f305de6329fb568fc9c6f79a00b5de2085e43ba294bc2`）。selection replacement、
table/protected/complex contexts 继续 **DEFERRED**；其余 Formatting Mark 命令保持独立未实现入口。

## 历史产品 checkpoint — Column Break bounded v1

历史验证应用 source：`1b1640ed28ced4efa8f33a99ee866544d0d5b099`。**VERIFIED WITH KNOWN
UNRELATED FAILURE / REVIEW_PENDING。** 该 source 的 `.uno:InsertColumnBreak` typed workflow、
真实 ODF/Undo/Redo/save/reopen、readonly/helper 与原 Classic mouse/keyboard/Accessible 证据见下方
Active Milestone；exact-source targeted、DPR1/DPR2 均通过，完整 registered strong gate 的唯一失败仍为
长期 `PARKED/HUMAN` 的 Save As picker。当前 hosted exact-head CI 在 push 前 **NOT RUN**。
历史验证记录：`.local/column-break-feature/exact-1b1640e/verification.json`（SHA256
`c3d395fcc0f102272042654d600aee04f9d26fccc955de7875ffbf9d4c230f3e`）。

## 最近 bounded maintenance — Writer 领域所有权拆分

历史验证应用 source：`f5ada16cf93668759c07f903d5b4576f22a6a574`。**VERIFIED / REVIEW_PENDING。**
该 source 在不改变
QML-facing API、UNO/IPC identity、dirty/history/save/readonly 语义的前提下，把 Bookmark 与 Section
两组真实领域状态从 `DocumentSession` / `LibreOfficeWorker` 移入各自 session / worker owner；request
identity、timer、late-result、disconnect/reset 与 mutation outcome interpretation 由领域 owner 管理，
共享 epoch、文档身份、dirty/save/recovery authority 仍由 facade 持有。`LmBookmarkDialog.qml` 从
`Main.qml` 独立为真实可复用组件，Bookmark/Section action tests 也开始迁入独立
`writer-domain-state-tests`。第三个同类状态簇必须先提取 owner 的规则已加入 Agent contract。

维护后的主文件体积从 `DocumentSession.cpp/.h` **9371/1529 → 9258/1506**、
`LibreOfficeWorker.cpp/.h` **8864/905 → 8675/849**、`Main.qml` **3726 → 3289**、
`FormattingTests.cpp` **8835 → 8707**；这是有界职责转移，不是宣称中央类已完成全面拆分。
targeted Bookmark/Section formatting **15/15**、Logic hardening **28/28**、真实 QML workflow
**11/11**、新 domain state **8/8**，`qmllint`、privacy guard、validation planner **14/14** 均通过。
exact-source 私有 DBus/virtual KWin/Fcitx 注册强门禁 **29/30**（1612.91s），唯一失败仍是长期
`PARKED/HUMAN` 的 Qt Quick Save As post-Ready selected-file；isolated native Fcitx **PASS**，
普通 host Fcitx 未被用作测试 fixture。历史验证记录：
`.local/structural-decomposition-2026-10-19/verification.json`（SHA256
`f48a0d3b22cff7f2b937722b2447744c1372d6c568d83287097a9ff4d1b18002`）。固定 Reviewer 的架构复核
在浏览器消息确认前为 **REVIEW_PENDING**；该待审项不改变机器验证结论，也不阻塞下一独立 READY。

## 最近 bounded maintenance — native Fcitx 隔离

**SUPERSEDED ACCEPTANCE BOUNDARY：**以下 source/PASS 是历史机器证据；其 private ownership 与最终状态
观测仍有效，但“普通 host 未受运行期干扰”的结论已被 2026-10-22 Human reproduction 作废。它们不得再
用作 `HOST ZERO INTERFERENCE` PASS。

**VERIFIED。** 实现 source `2f67f3081a5e13b941cd4b2160f2d6383349abd5` 将真实 Fcitx
integration 从普通 host session 移入测试拥有的 private D-Bus、XDG/HOME、LibreOffice profile、
virtual KWin socket 与显式 `fcitx5 -D`；CTest 注册入口自动调用 launcher，C++ 在首次
`SetCurrentIM` 前独立验证 manifest token、UID、PID/start time、进程环境、Wayland socket 和三个
D-Bus service owner。缺 manifest、仅 marker、foreign PID/runtime/bus 均 fail closed；
`RESOURCE_LOCK` 只承担并发互斥，不再冒充桌面隔离。

exact-source fail-closed safety **7/7**、真实 native Fcitx **3/3**、synthetic input **11/11**。
真实运行完成拼音 candidate/preedit/commit、表格跨 cell、保存重开与删除后继续输入；private original
IM 在正常退出前已验证恢复。host Fcitx owner `:1.11932` / PID `2202042` / IM `pinyin` 在最终运行
前后不变；普通 child failure、timeout、child `SIGKILL` 与 wrapper `SIGTERM` 四条 fault path 也都只
回收 manifest 记录的 owned process、删除临时 root，并保持 host observation 不变。没有使用
`pkill` / `killall`。验证索引：`.local/fcitx-isolation-maintenance/exact-2f67f30/verification.json`
（SHA256 `9cf5d47d054a0be41a9731b2645a7bf3346aa30652bcdc442dab950865cb6568`）。
完整 Writer / Design Lab 产品回归本 maintenance **NOT RUN**，因为生产文档语义、命令和 QML 未改；
下方后一项 Reload checkpoint 已重新支付强门禁。exact-head hosted Static quality run `39191703105`
对 `173a2d9c44e93b9b92b33e1a8a7a3833be5c90c3` 达到 **SUCCESS**。这是 bounded
developer-safety maintenance；Save As 与 Reviewer 边界保持原状态。

后续注册收敛 source `96a4c6230ffd0eeca21bc42bd4f51220190e278c` **VERIFIED**：
不再只隔离 native Fcitx 入口，而是让全部 **16** 个注册 Wayland GUI suite
都通过同一 test-owned launcher 获得独立 bus、KWin socket、Fcitx、XDG/HOME 和
LibreOffice profile；CTest 中剩余直接 `QT_QPA_PLATFORM=wayland` 注册数为 **0**。
exact-source Architecture **13 passed / 1 expected native-case skip**，独立 native Fcitx
**3/3 PASS**，实际 candidate/preedit/commit 与 isolated original IM restore 均成功；两个 run 中
host PID `3316046` / IM `keyboard-us` 前后不变。child exit 23、timeout 与 `SIGKILL`
均只回收 owned PID/root，不使用 broad cleanup。

同内容候选完整 CTest **28/30**（28 suites PASS）：既有 Save As picker 仍是
`KNOWN_UNRELATED_FAILURE / PARKED/HUMAN`，另一失败是 Line Break 后 shortcut 总数仍期待
23 的旧测试假设。后者已改为明确验证第 24 个 `Shift+Return`，并在 exact
source Architecture PASS，因此 qualified aggregate 为 **29/30**，不冒充第二次完整
CTest。一条 accessibility 私有 run 的观察窗口内 host IM 曾由 `keyboard-us` 变为
`pinyin`，但该子进程只持有私有 bus/path，无证据可归因测试；已作为 unknown
external observation 保留，不用它证明 host safety。验证索引：
`.local/fcitx-isolation-maintenance/verification.json`（SHA256
`7cccc0fb0f928b3230702c8fa5fd1323d8b6f687334782bcddeed6bf4ee68c43`）。exact-head hosted
Static quality 在本地 checkpoint 时 **NOT RUN**，push 后必须到达 terminal SUCCESS。

## 最近产品安全 checkpoint — Reload preflight

该次验证应用 source：`d0f69374474190b90535a32af5ef6196f186a039`。官方 25.8.3.2
`SfxViewFrame::ExecReload_Impl` 在 API 调用中跳过交互式 dirty discard prompt、清除 modified 并替换
`SfxObjectShell` / views；当前 public LOK 没有把该 replacement lifecycle、失败回滚或 document-wrapper
失效作为可确认事务暴露。manifest-bound runtime 的 raw `.uno:Reload` 在 dirty 文档上无 command receipt，
表面仍为相同 epoch/ready/dirty，但后续 selection 与 save 均无回复；这是一条可复现的 helper/session wedge。
把同一 URL 再次 `documentLoad()` 也不是替代方案：磁盘内容被故意破坏后，第二次 load 仍返回缓存中的相同
模型。

因此 source `d0f6937` 在 `DocumentSession` 与 worker 双层拒绝 raw `.uno:Reload`，不改变当前文档、
epoch、helper PID、dirty/history；拒绝后 selection、保存与 helper shutdown 继续工作。targeted guard
**3/3**；注册强门禁 **27/28**（1614.03s），Writer Formatting **PASS**（891.90s）、Foundation
Safety **PASS**（212.13s）、Architecture Runtime **PASS**（86.56s）、isolated native Fcitx
**PASS**（22.04s）；唯一失败是长期 `PARKED/HUMAN` 的 Qt Quick Save As post-Ready
selected-file。DPR 截图矩阵因无 QML/布局/resource 改动 **NOT RUN**。该次验证记录：
`.local/reload-preflight-2026-10-19/verification.json`（SHA256
`ed5d74dbf0710767e1bc5f88630a0a25fa1204a62ca19cd9cd7ec24c377d1eb2`）。Reload 为
**PARKED**；RESUME WHEN：public 25.8-compatible API 提供可确认的 document replacement、identity、
dirty ownership、失败回滚与 stale-result contract。不能用 raw UNO、同 URL load、fixture 或临时 URL
identity trick 冒充 Reload。

## 最近产品安全 checkpoint — Repeat preflight

历史 checkpoint 验证应用 source：`b3f18b8ed6c43a1de065aed9ea52bd201f6614a5`。官方 25.8.3.2
`SfxViewFrame::StateHistory_Impl` 仅在存在真实 `RepeatTarget`、repeat action count 且 `CanRepeat()` 时发布
Repeat，并把具体 action comment 放入状态文字；`ExecHistory_Impl` 也直接对该 target 执行 Repeat。当前
manifest-bound LOK 对 clean/no-history 与真实键入后的文档均未发布 `.uno:Repeat` state；键入后 raw
Repeat 确实把正文从单个 `R` 变为两个 `R`，但 command receipt 仍为 `success=false`，一条 Undo 又只撤销
第二个 `R`。因此 receipt、Undo label 或静态菜单均不能安全证明 availability / target identity。

source `b3f18b8` 在 `DocumentSession` 与 worker 双层拒绝 raw `.uno:Repeat`，不创建假 typed API，也不启用
原 Classic fixture。targeted guard **3/3**；Writer Formatting **126/126**（891.43s）、Foundation Safety
**26/26**（210.61s）、注册强门禁 **27/28**（1610.70s），唯一失败仍是长期 `PARKED/HUMAN` 的 Save As
picker；isolated native Fcitx 与 synthetic IME 均 PASS，宿主 Fcitx 只读观测前后不变。视觉验证因无
QML/layout/resource 改动 **NOT RUN**。历史验证记录：
`.local/repeat-preflight-2026-10-19/exact-b3f18b8/verification.json`（SHA256
`c7855553403c67bc88f68187e59d8c367468299c3275f12384403652d0957a8b`）。Repeat 为
**NOT IMPLEMENTED / PARKED**；RESUME WHEN：public 25.8-compatible LOK 发布可刷新、target-specific 的
Repeat state，并允许独立确认 mutation/history/readonly。不能把 raw mutation 或 false receipt 包装成可用功能。

## 当前身份与仓库健康

上一验证应用 source：`6adbeb24800f4927706184bff41960978f142c17`；产品实现 source 同为
`6adbeb24800f4927706184bff41960978f142c17`。当前新增能力是 Writer direct EPUB export bounded v1：
官方 File > Export As 中 `.uno:ExportDirectToEPUB` 只作为 typed API 身份，应用与 helper 通过独立
`ExportEpub` / `ExportedEpub` 协议、current epoch/type/target fence 和 non-owning `saveAs(..., "epub")`
导出；原 `.uno:ExportToEPUB` options 入口保持 disabled，Standard toolbar 的同一直接入口继续遵守官方
`visible=false`。真实 EPUB 必须通过 first/uncompressed `mimetype`、container、EPUB 3 OPF 和 XHTML
package oracle；导出前后 current URL/title、dirty/edit generation、Save acknowledgement 与 Undo/Redo
不变，随后独立 ODT 保存重开也通过。

exact-source 私有 DBus/virtual KWin/Fcitx 注册强门禁 **25/26**（1658.09s）：25 个非 Design Lab suite
全部通过，Architecture Runtime **PASS**（103.08s）、Writer Formatting **PASS**（906.23s），唯一失败是
长期 `PARKED/HUMAN` 的 Qt Quick Save As post-Ready selected-file。共享桌面原始门禁 **24/26** 还保留该
失败及 synthetic IME newline / Fcitx second-preedit 丢失；后二者在私有会话消失，故不能归因于 EPUB。
排除且仅排除已登记 Save As 单函数的 exact DPR1/DPR2 各 **151/151**、各 701 PNG；DPR2 复现既有
`DelegateModel::cancel`，两档还保留 runtime libcurl 与 7/12 个 incubation cleanup warning，不宣称
warning-free。六张 EPUB 代表图已实际检查无裁剪/溢出；English shell 下原生文件选择器仍随 host Chinese
locale，是 mixed-toolkit locale qualification。上一验证记录：
`.local/epub-export-preflight-2026-10-19/verification.json`（SHA256
`c99c3d7e53b0905339c187a642e65a7ef9fa36993e969f8e1a09804e802be9ad`）。advanced options、任意 reader
fidelity、输出 TOCTOU、remote/encrypted/signed/power-loss 与 Human Classic 视觉验收继续
**PARTIAL / NOT VERIFIED**；固定 Reviewer 为 **REVIEW_PENDING**，远端 exact-head CI 在 push 前
**NOT RUN**。

上一验证应用 source：`70120369d16c749f0ae120452083f4033a6eff98`；产品实现 source：
`c0c10600dd4ce7c796456465a61a36f9e45447c1`；helper 生命周期安全提交仍为
`ed3927d761f3bca7b767942e83e1ee5e91125edc`。当前新增能力是 Writer Document Properties
Description / Keywords bounded v1：原 File > Properties 入口只通过 typed API 打开固定 25.8.3.2
`DocumentPropertiesDialog`，以原生对话框回读当前 Title、Subject、Keywords、Description；Qt 只允许修改
Keywords 与 Description，Title/Subject 在缺少公开写入契约时保持只读说明。raw metadata UNO、过期
epoch/context、readonly、helper loss、超时以及保存/导出重叠均 fail closed；成功必须由写后原生回读、
Title/Subject 不变与 Undo/Redo history 不变共同确认。

内容等同候选的 registered strong gate 中 25 个非 Design Lab suite 全部通过，Writer Formatting 与 Logic
Hardening 通过；完整 Design Lab 在旧 480 秒聚合 watchdog 下仍在推进并被终止，单独运行在 454.36 秒完成
**150/151**，唯一失败是长期 PARKED/HUMAN Save As picker。watchdog 只提高到 600 秒，未改变任何产品请求
deadline、断言、resource lock 或环境。commit 后 exact-source Logic **4/4**、真实 Writer **3/3**、
DPR1/DPR2 UI 各 **3/3**，两档 report 均零 QML warning；实际截图已检查无裁剪/溢出并验证运行时
English/zh_CN 与 readonly。exact-source 完整 DPR2 又以 **150/151**、696 captures 完成，唯一失败仍是
同一 Save As picker，report 零 QML warning。helper-kill 路径仍保留 resource-shutdown warning，首次缺少
runtime 的无效定向运行、cached EditDoc race 和并发 gate 的一次 TOC initial-ready 失败均保留为 negative
evidence，不宣称 warning-free。

上一验证记录：
`.local/document-properties-feature-2026-10-19/exact-7012036/verification.json`（SHA256
`eac4f1fbfc39b44684b9b50387f1b4addd482ab412be7e5287058be305f560a2`）。Title/Subject/custom properties、
完整原生 tabs、任意 metadata 和 Classic pixel parity 继续 **PARTIAL / PARKED / NOT RUN**；远端
exact-head CI 在 push 前 **NOT RUN**。

历史 checkpoint 验证应用 source：`aee417bb0c4c7ab1161e0fd77768fe2fc0c8c356`。它将官方
`.uno:EditCurIndex` 的 exact `TocDialog` title/OK event 接到 typed current-TOC title edit API，
闭合 current epoch/context、readonly、raw/stale/duplicate rejection、timeout/late、helper restart、
Undo/Redo、dirty、save/reopen、ODF title oracle 以及原 Classic mouse/keyboard/focus/Accessible。内容等同
候选 Formatting **112/112**、Shared Core Smoke **11/11**、registered CTest **22/23**，唯一失败是
已登记 PARKED/HUMAN Save As picker。commit 后 exact-source Formatting **5/5**、Design Lab **9/9**、13 captures；
排除该单项的 exact-source DPR1/DPR2 Design Lab 各 **138/138**、各 644 captures、零 report QML
warning。一次不完整 DPR2 fixture 失败、一次 QtTest selector 语法失败、已登记
`DelegateModel::cancel`/销毁 pending-item warning 与 Save As 失败均继续保留，没有被后来 PASS 覆盖。
历史 checkpoint 验证记录：`.local/toc-edit-feature/exact-aee417b/verification.json`（SHA256
`2af4bd4a8da9b8f052425723fbb280fcd5ee077ca249ca696f09fda0c5f50081`）。固定 Reviewer 通道在文件选择前
失去 Chrome 控制连接，没有发送消息/图片，因此本 Product Batch 为 **REVIEW_PENDING**。
完整 index management / Classic / Writer 仍 **PARTIAL**；exact-head hosted CI 在本状态提交 push 前
**NOT RUN**。

历史 checkpoint 验证应用 source：`ea8b4618b838147adbe5c921b461a4519ee02bb1`；产品实现为
`aab1307ce8a10f29f251c3b37fb4758ae9b42b81`，相邻 command-palette 精确匹配排序修复为
`3ac8fe1e4195c8e99731244bb19bdfd858431d49`；其中应用实现 source 为
`00c97de42454da0ce8dcd2f3981ffca0dd1f1d04`。官方 current-TOC context menu 的无参数
`.uno:RemoveTableOf` 已接入 typed 删除 API：复用 `.uno:UpdateCurIndex` 的真实 current-index
state，只允许 current epoch/context、可写 collapsed native cursor、observed enabled 和单一 pending。
Core 对真实删除仍返回 `success=false`，因此只有 callback 退出后 exact Undo `+1` 才确认 mutation；
generic raw UNO、readonly、stale/late、重复请求和 helper disconnect/restart 均不能越过双层 guard。
真实受控 ODT 已验证 TOC 删除、Undo/Redo、dirty、save/reopen 和内容 oracle；原 Classic context-menu
mouse/keyboard/focus/Accessible 及 readonly disabled 也已闭合。

registered CTest **22/23**（1229.02s）；Writer Formatting **109/109**（738.52s），其余 21 suite
通过，唯一长期已知失败仍是 PARKED/HUMAN Save As picker。该轮 Design Lab 使用旧 test binary 暴露
palette 排序旧预期及其后续 picker 污染；在 test-only `ea8b461` 重新 build 后，排除同一已登记 Save As
函数的完整 DPR1/DPR2 Design Lab 各 **136/136**（400.68s / 457.36s）、各 639 PNG。三张实际 TOC
图片覆盖 mouse、keyboard 与 readonly；Shared Core Smoke **VERIFIED**（Foundation 5/5、Validation 3/3、
Design 3/3）。首次 DPR2 漏传 fixture 与第二次误选非多页 fixture 的失败日志均保留；第三次使用受控多页
fixture 后通过，没有覆盖前两次负证据。
`DelegateModel::cancel` 销毁期 warning 继续保留，不能声称 warning-free。历史 checkpoint 验证记录：
`.local/toc-removal-feature/exact-ea8b461/verification.json`（SHA256
`29289b4eb6a2f67a0e47b70f42c24e12707762eac36b9d41ff8b2eda0a6a00c8`）。完整 index
management / Classic / Writer 继续 **PARTIAL**；hosted exact-head CI 在本状态提交 push 前
**NOT RUN**。

历史 checkpoint 验证应用 source：`ad4c28ab99cba87c02fd482bd6e871528f7f0ae7`。它将官方
Tools > Update > Update Index 的无参数 `.uno:UpdateCurIndex` 接入 typed current-TOC API；
只有 current epoch/context、可写 collapsed native cursor、observed enabled 与 exact Undo `+1`
共同成立才确认更新。真实 stale TOC 已验证 Gamma→Delta、Undo/Redo、dirty、
save/reopen、readonly、raw/stale/duplicate reject、helper kill/restart 与 timeout/late-result 隔离；
目录已最新时 Core 仍产生一条 Undo，因此应用不用文本差分或 command receipt
代替 native history authority。原 Classic 鼠标／键盘入口、focus、Accessible、readonly disabled
及 English/`zh_CN` 错误状态已通过。

内容等同最终候选的完整 CTest **22/23**（1181.42s），Writer Formatting
**105/105**；唯一失败是长期 PARKED/HUMAN Save As picker。排除该已登记单函数后，
DPR1/DPR2 Design Lab 各 **134/134**、各 636 captures；两轮都保留已登记的
`DelegateModel` 销毁期 warning。Shared Core Smoke **VERIFIED**。commit 后重新 configure
的 exact-source Formatting **5/5**、i18n/Classic 定向 Design Lab **5/5**，三张 TOC 图片
report 的 source 为 `ad4c28a`。历史 checkpoint 验证记录：
`.local/toc-update-preflight-2026-10-17/exact-ad4c28a/verification.json`（SHA256
`83c79bdf41adc7f37d8609979902ba638cf611830e278c7bf277c3955f7a81df`）。原生 probe 在
poll callback 外销毁 document 的两次 core dump、首次缺 fixture 的操作失败、Save As 与
DelegateModel 负例都未被后续 PASS 覆盖。完整 index management / Classic / Writer 继续
**PARTIAL**；hosted exact-head CI 在本状态提交 push 前 **NOT RUN**。

历史 checkpoint 验证应用 source：`c6f75d2f69d07c70566bbf2696894236ed76e0eb`；产品实现提交为
`8fef2709aeb9f58b36bb2001032f7b39d9015ccb`，后继两笔只同步 FileDialog 的目录记忆与虚拟化测试。
官方 Insert > `Text from File...` 的 `.uno:InsertDoc` 已接入 bounded ODT import v1：只接受不超过
32 MiB 的本地 ODT，以 SHA-256、stored `mimetype`、current epoch/native text context/edit intent 和
private snapshot 双层约束；官方 `Name:string` 被证实，`Filter` 留给 Writer 自行识别。真实内容插入、单步
Undo/Redo、dirty、save/reopen、readonly、source TOCTOU、stale context、helper disconnect/restart、原
Classic mouse/keyboard/focus/Accessible 与 English/`zh_CN` 错误状态均已闭合。

产品 source 的注册 CTest **22/23**（1144.32s）；Architecture Runtime、Foundation、Writer Formatting
等 22 suite 全部通过，Design Lab 同时保留长期 PARKED/HUMAN Save As picker 和本次新用例的
ListView 虚拟化负例。后者不改产品，通过 FolderListModel `fileName` role 定位并滚动真实 delegate 后，
exact `c6f75d2` 的 qualified DPR1/DPR2 各 **132/132**、各 633 captures、零 QML warning。直接写已打开
FileDialog `currentFolder` 触发 Qt 6.11.2 SIGSEGV 的失败也保留，没有作为修复。历史 checkpoint 验证记录：
`.local/insert-doc-preflight-2026-10-17/exact-c6f75d2/verification.json`（SHA256
`c04f886c769c331bf8b9125daf02c6c89fb61b470c8b630c66b6c7035ab86340`）。DOCX/plain text/filter choice、
linked sections、复杂/保护上下文与 Human Classic 视觉验收为 **DEFERRED**；完整 content import、Classic、
Writer 继续 **PARTIAL**。hosted exact-head Static quality run `39009741839` 已对
`b588a9fea931e42c4c083671b577dc5f41ed3e6b` 达到 **SUCCESS**。

历史 checkpoint 验证应用 source：`a2f06779f12f04f6172d1d9bb9b3138cd03dd597`。官方 Standard order 22 / Format
menu order 4 的 `.uno:FormatPaintbrush` 已接入 typed one-shot Clone Formatting v1：使用固定
`PersistentCopy:boolean=false`、native boolean state、current epoch 与 edit intent/history fence；真实
mouse target、Undo/Redo、dirty、save/reopen、readonly、stale、raw UNO reject、helper disconnect/restart
和原 Classic mouse/keyboard/focus/Accessible 均已闭合。C++ 错误也进入现有 Qt 翻译目录，English /
`zh_CN` 热切换不会改变阻断语义或文档状态。

内容等同最终候选的注册 CTest **22/23**（1143.34s），Writer Formatting **103/103**；唯一失败仍是
PARKED/HUMAN Save As picker。完整 DPR1 Design Lab **131/132**，同一已知失败；排除该一项后的 DPR2
**131/131**、629 captures、零 QML warning。commit 后重新 configure 的 exact-source Format Paintbrush
**3/3**、i18n/Classic/A11y 相邻回归 **5/5**，6 张代表图的 report source 为 `a2f0677` 且零 QML warning。
历史 checkpoint 验证记录：`.local/format-paintbrush-preflight/exact-a2f0677/verification.json`（SHA256
`d4ffdf4ba682cc08300d23bcccfd00dc88db39dc857dfda44693b183b3550d0e`）。paragraph-start 插入边界、
persistent double-click、复杂/表格/保护上下文保持 **DEFERRED**；完整 Formatting/Classic/Writer 仍
**PARTIAL**。hosted exact-head CI 在状态提交 push 前 **NOT RUN**。

上一验证应用 source：`5f7da076e2bff0e3b389d93ed90da9e89771baa7`。bounded privacy-neutrality +
Qt i18n foundation maintenance **DONE**：production/tooling/fixtures 不再依赖已知个人开发者身份；evidence
publisher 从受约束的当前 GitHub `origin` 推导 owner，同时继续要求项目 basename、repository root、专用
`ui-previews` worktree、clean 与 fast-forward。English source fallback 与内嵌 `zh_CN` `.qm` 已接入
`QTranslator`/QML retranslation；运行时切换真实更新 shell button、打开中的 dialog、Accessible name 与
status，并保持受控 Writer 文本和 dirty 不变。unsupported locale 安全回退 English。该历史
checkpoint 当时尚存 **342** 个 `LmTheme.tr` legacy callers；它们已由上方当前 i18n
ownership checkpoint 清零，不再是当前债务。官方 LibreOffice labels 继续等待有来源的
localized metadata，不另造完整翻译表。

exact-source CTest **22/23**（1125.48s），唯一失败仍是 PARKED/HUMAN Save As picker；其中新 i18n
workflow PASS、Writer Formatting PASS、Architecture 14/14、Foundation 19/19。DPR1 除该已知失败外
**130/130**，629 captures、零 QML warning；排除该单函数的 DPR2 **130/130**，628 captures、零 QML
warning。英／中实际对话框 PNG 已人工检查；首轮英文 OK 随 host locale 变中文的失败已修复并保留。
历史 checkpoint 验证记录：`.local/privacy-i18n-foundation/exact-5f7da07/verification.json`（SHA256
`c5b36405248983de533018e2db9b9da7e65b3246f571fca6a63a01ba83342058`）。hosted exact-head CI 在状态
提交 push 前 **NOT RUN**。这只是 infrastructure maintenance；Active Milestone 随后已恢复并完成上方
Clone Formatting 的 bounded common v1。

上一验证应用 source：`f5e7aab64fcc963d8e7b25381fe3522e3440e0a6`；产品实现提交为
`761f20d4f3a0f2dcdf61d93421820eacb658d683`，相邻 A11y 修复为 `f5e7aab`。它把官方
`Edit > Paste Special > Paste Unformatted Text` 接到有界 typed plain-text clipboard API；rich clipboard
来源只发送 `text/plain;charset=utf-8`，不会把 HTML、hyperlink 或 bold 交给 helper。`PasteResult`
以 epoch/edit-intent 确认 LOK 同步接受结果，修复普通 Paste / Undo 无法回到 clean save boundary 的真实
dirty/history 缺口；stale、native rejection 或 helper 在确认前退出仍保守保留未确认编辑。

最终 exact-source Paste workflow **3/3**、Shared Core Smoke **11/11**、Foundation **19/19**；完整
Writer Formatting **102/102**。首次注册强门禁 **20/22** 暴露四个本次菜单 Accessible name 回归和一条
陈旧 New Writer dirty 断言；修复后完整 Design Lab **129/130**，唯一失败是长期 PARKED 的 Save As picker，
627 captures、零 QML warning，Foundation 在原 120 秒 deadline 内 **19/19**。最终注册 CTest
**21/22**，唯一失败仍是同一 Save As picker；完整 DPR2 排除该已覆盖 picker 后 **129/129**、626 captures、
零场景 QML warning。完整 Architecture Runtime **14/14** 继续通过。历史 checkpoint 验证记录：
`.local/paste-unformatted-feature/exact-f5e7aab/verification.json`（SHA256
`6cccc09d12c5c038c7aa2942c572d4024f8ceae875aa78562f525708ab935f85`）。完整 Paste Special、非文本格式、
系统级 Wayland clipboard ownership、Classic / Writer 仍 **PARTIAL**；固定 Reviewer 为
**REVIEW_PENDING**。

上一验证应用 source：`15cdfe272346385d0bb310c148a2ada5d3b6c797`；产品实现提交为
`91b05bae366a1420a994c17cd17233bbdc1fdeb4`。它把官方 Writer
`.uno:ControlCodes` 接入 typed boolean API、原 Standard toolbar / View menu 与 `Ctrl+F10`，闭合
native state、epoch/ticket、history/dirty、显式 tile invalidation、save/reopen、readonly fail-closed、
helper restart、mouse/keyboard/focus/Accessible。Writer Formatting **101/101**，software DPR1 完整矩阵 **128/129**、DPR2 排除既有 Save As 后 **128/128**，共 1,247 张截图且
零 QML warning；Shared Core Smoke **11/11**。私有强门禁 exact-source **21/22**，唯一失败是长期
PARKED 的 Save As picker；Architecture Runtime **14/14**、Writer Formatting **101/101**。历史 checkpoint 验证记录：
`.local/formatting-marks-feature/exact-15cdfe/verification.json`（SHA256
`22c8753bc712d57a084585a6a1b086e3b0f0979194a273b322df43b808d4d9a7`）。
完整 Classic / Writer 仍为 **PARTIAL**；固定 Reviewer 继续 **REVIEW_PENDING**。

上一验证应用 source：`d49c9c59314f342728911f11af315bec35273164`；产品实现提交为
`5409161cc7cc92b5d4067b6d23af7110ba2e2023`，后继只更新 Style 事实来源。它在原有 paragraph-style
select/update/new typed workflow 上增加真实 Styles sidebar 与 typed Delete Style；详细产品、安全边界与
官方依据见下方 Active Milestone。相关 native style workflow **6/6**，隔离 QML style workflow 四次各
**3/3**，Shared Core Smoke **11/11**。最终 registered CTest **21/22**（1105.20s），唯一失败是已登记
`classicSaveAsPickerWorkflow` post-Ready selection；其它 21 suite 包括 Writer Formatting 与 Architecture
Runtime 全部通过。排除该 PARKED/HUMAN 单函数的 software DPR1/DPR2 Design Lab 各 **127/127**、
各 621 captures，report 零 QML warning；stdout 分别保留 6/5 个 incubation cleanup warning。
历史 checkpoint 验证记录：
`.local/style-manager-feature-2026-10-17/exact-d49c9c5/verification.json`（SHA256
`3b5494b1b3d1b048066fb92722bf2a7aa841fcaf9d6cfedec4d9dcd0c700b67b`）。本 checkpoint hosted Static
quality 在 push 前 **NOT RUN**；Repository Health 为 **DEGRADED / KNOWN QUALIFICATIONS**，既有 Save As、
DelegateModel 与 incubation warning 均没有被本次 PASS 清除。

上一验证应用 source：`0a61a16c3438df2c0dfaaee7fb73f96841cdc830`；产品实现提交为
`fb5ccf4053ebb550835502d254810dc036a0b124`，后继只同步官方新增 slot 的焦点顺序测试。它把 paragraph-family
`.uno:StyleNewByExample` 接入 typed application/helper API、原 Classic Formatting `New` 按钮、Styles
menu 与有界名称对话框；完整证据位于
`.local/style-new-preflight-2026-10-16/exact-0a61a16/verification.json`（SHA256
`5e9f93c515b1b261b0510b7e87e18e37f7743da9ec9f2639e0212aa47b01d042`）。

上一验证应用 source：`11c40e49794368ceccf99a9f6f434158ec710334`；产品实现提交为
`75886ab5a2f3e17f1438237bc5978cbca8772e46`，后继只同步原 Classic toolbar 的相邻焦点顺序测试。
它把官方 current named paragraph style 的 Update by Example 接入 typed API、原 Formatting toolbar 与
Styles menu。exact local CTest **22/22**，Writer Formatting **98/98**，Design Lab DPR1 **126/126**；
DPR2 broad **125/126** 只复现长期 PARKED 的 Qt Quick Save As picker，保留后排除该单函数的 qualified
DPR2 **125/125**。历史 checkpoint 验证记录：
`.local/style-management-feature-2026-10-16/exact-11c40e4/verification.json`（SHA256
`ce264d3e8c8ba9e1e9d44fbaad7e7b6c4b1bb34ec1662f2a29347bb49fe1b364`）。该 source 的 hosted
Static quality 在本状态提交 push 前 **NOT RUN**。

上一验证应用 source：`e15389a1bd2e181e8df1ccdcc66c1a4c48c32276`；产品实现提交为
`98c9ad6c4b456b6b9a5208118339e588d2f80280`，后继只同步同一场景的 bounded layout settle。
它在原 Classic
`Table > Table Properties...` 的有界 dialog 中接通 current-cell Top / Center / Bottom 垂直对齐。
历史 checkpoint 验证记录：`.local/table-formatting-preflight-2026-10-16/vertical-alignment/exact-e15389a/verification.json`
（SHA256 `67f90eca4b0fdbdecd2be50fcc0d8046e95864bf921b05e74fab4e58ac209e83`）；代表 ODF oracle 位于
同目录 `odf-oracle.json`。

当前 table vertical-alignment checkpoint 已 FF push；exact HEAD `b939a34` 的 hosted Static quality
run `38884274672` **SUCCESS**。后继 same-machine Classic visual-reference maintenance 不改应用源码。
受控 25.8.3.2 GTK3/X11 normal state、Modern exact `e15389a`、overlay/diff 和 provenance 已形成可重复
ignored bundle：`.local/classic-visual-reference-2026-10-16/e15389a-normal-5/bundle/manifest.json`
（SHA256 `c3881eace087663752bb63b3bd052ec368d05d6f1eafed1a2dac79107de10920`）。页面顶边自动测量为
reference `{90,164,1023}`、Modern `{230,252,819}`，delta `+140/+88/-204` logical px；这是诊断出的
Classic 结构差距，不是完整视觉 PASS。官方 UITest 顶层窗口不可得、`--enable-uitest` 不受该构建支持，
菜单与 stateful toolbar capture **NOT RUN**；Human/固定 Reviewer fidelity 继续 **REVIEW_PENDING**。

- 固定 25.8.3.2 的 table object toolbar、SDI 与 handler 证明三条命令都是无参数的
  `.uno:CellVertTop` / `.uno:CellVertCenter` / `.uno:CellVertBottom`，分别写入
  `text::VertOrientation::{NONE,CENTER,BOTTOM}`。pinned LOK 不发布可靠 CellVert state callback，
  command-values 也为空，所以 v1 明确为 action-only，不伪造 checked/current alignment。
- current epoch/cell generation、单层普通 writable cell、native history、readonly、single pending、
  selection invalidation、stale/late、helper disconnect/restart、caller/worker timeout 与 raw UNO 拒绝均在
  session/helper 双层校验。真实 Center / Bottom、Undo/Redo、dirty、save/reopen 与独立 ODF oracle 通过；
  readonly 返回 false 且 history/dirty 不变。
- 相关 precommit gate **6/6 PASS**。首轮 exact-source 注册 CTest **20/22**（1663.99s）：新 Table
  Properties 场景暴露测试在窗口 polish 前读取旧 geometry，随后造成共享焦点环境污染；只增加 bounded
  layout settle 后，exact `e15389a` 的注册 CTest **22/22 PASS**（1118.72s），其中 Writer Formatting
  **97/97**、Cell Vertical Alignment **4/4**、Design Lab **125/125**。软件 DPR1 完整矩阵
  **125/125**、623 captures、零 QML warning；软件 DPR2 广矩阵 **124/125** 只复现长期 PARKED 的
  Qt Quick Save As picker，保留该负证据后排除这一个已由 DPR1 覆盖的函数，其余 **124/124**、
  612 captures、零 QML warning。
- 手机 Touch 对话框新增内容后真实溢出的负证据保留；仅将 border preset 在 390 宽度改为两列，最终
  390×760 与 DPR2 780×1520 均完整可操作。一次探测 staged pyuno 意外生成 Python 3.14 bytecode，runtime
  manifest 按设计拒绝；精确删除该单个探测产物后 manifest safety 与完整 22-suite gate 均通过，污染失败日志
  继续保留。exact checkpoint 的 Repository Health 为 **HEALTHY**；历史 Save As qualification 继续
  **PARKED**，不把它归因于本 Feature。
- mixed/multi-cell/nested/protected/merged context、可靠 current-state、物理 HiDPI 与 Human Classic 视觉验收
  为 **DEFERRED / NOT RUN**；完整 Table Properties、Classic 与 Writer 仍 **PARTIAL**。

上一验证应用 source：`8350f1ec9ae435d4213241bf665315abfd405deb`；它在原 Classic
`Table > Table Properties...` 的有界 dialog 中接通真实 current-cell background。验证记录：
`.local/table-formatting-preflight-2026-10-16/cell-background/exact-8350f1e/verification.json`（SHA256
`9e49624a300736accb0e315a1dbbc25f2323b294b645976d50cd2e1b536049a7`）。

上一验证应用 source：`0e8b81a6e893a3062fd2671a87d5f07fb1b1ff48`；它把官方 Classic
`Table > Table Properties...` 的有界 Borders slice 接到 typed API。验证记录：
`.local/table-formatting-preflight-2026-10-16/borders/exact-0e8b81a/verification.json`（SHA256
`28e550dabf8629ab9a01b984b687cb572bd432d1b995a24faaf0617ff668befa`）。本状态提交的 hosted
Static quality 在 push 前 **NOT RUN**。

- 固定 25.8.3.2 源码与真实 runtime 共同固定 `.uno:SetBorderStyle` 的 `OuterBorder` / `InnerBorder`
  `[]any` + `BorderLine2` 结构；v1 只提供官方单 cell 的 None、Left、Right、Left and Right、
  Top、Bottom、Top and Bottom、Outer 八种预设，细线宽度 15 twips。完整 Table Properties、线型/颜色/
  距离与多 cell 编辑没有冒充完成。
- Core 对真实 border mutation 返回 `success=false`；helper 以 exact Undo `+1`、Redo `0`、原生
  cell identity 和不变的 caret/selection 确认修改。session/helper 双层重验 current epoch、cell
  generation、单层普通 writable cell、native enabled、single pending、stale/late、readonly 与 helper
  disconnect/restart；generic `.uno:SetBorderStyle` / `.uno:TableDialog` 继续拒绝未验证参数。
- 真实 Writer 覆盖 None/Outer、Undo/Redo、dirty、save/reopen 与 exact ODF；原 Classic 长菜单、有界
  dialog、mouse/keyboard/focus/Accessible、readonly 和 DPR2 均已实际运行。一个相邻回归暴露菜单
  ListView 保留底部滚动与关闭后抢焦点；显示层修复后，Borders、Select Table 四种入口与
  Endnote 同进程 **8/8**。
- exact-source 注册 CTest **18/20**（1527.01s）：Table Borders **11/11**、Writer Formatting
  **97/97** 及其他 16 suite 通过。DesignLab **124/125** 的唯一失败是长期 PARKED Save As
  picker；architecture-runtime **13/14** 的 clipboard 失败在未包含本批修改的 `4b03871` 同条件
  基线也可复现，所以是 repository-health qualification，不冒充 full PASS 也不误归因于
  Borders。软件 DPR2 排除已在 DPR1 复现的 picker 后 **124/124**、605 captures、零 QML
  warning。
- nested/protected/merged/multi-cell context、高级 border 配置、物理 HiDPI 与 Human Classic 视觉验收为
  **DEFERRED / NOT RUN**。Merge Cells 的真实 Undo 格式丢失继续 **PARKED**；完整
  Table/Classic/Writer 仍为 **PARTIAL**。

上一验证应用 source `87756bab6e2af6ed5c67576c6b5a60bf78ffb640` 将官方 Classic
`Table > Split Cells...` 接到有界 typed API；其记录继续位于
`.local/table-formatting-preflight-2026-10-16/split-cell/exact-87756ba/verification.json`。

- 固定 25.8.3.2 的 SDI、handler 与 dialog 共同固定 `.uno:SplitCell` 参数：`Amount:long`、
  `Horizontal:boolean`、`Proportional:boolean`。v1 接受 2–20，且 proportional 只用于横向拆分；generic raw
  UNO 被拒绝。Core 对三种有效拆分均返回 `success=false`，所以应用只以 exact Undo `+1`、Redo `0` 和
  当前 cell/context identity 确认修改，不把假阴性 receipt 当失败，也不凭 UI 猜成功。
- current epoch/cell generation、单层普通 cell geometry、native enabled、writable/readonly、single pending、
  stale/late、helper disconnect/restart 与 caller/worker deadline 均在 session/helper 双层校验。实际 Writer
  覆盖横向、纵向、横向等比、Undo/Redo、dirty、save/reopen 与 exact ODF；原 Classic dialog 覆盖 mouse、
  keyboard、focus/Accessible、窄屏折叠菜单和 readonly disabled。
- exact-source 注册 CTest **19/19**（1028.16s）；其中 Writer Formatting **97/97**。软件 DPR1 Design Lab
  **124/124**、611 captures、零 QML warning；DPR2 排除已由 DPR1 覆盖且长期 PARKED 的 Save As picker 后
  **123/123**、600 captures、零 QML warning。早期错误 runtime、两次测试导航假设失败和 preliminary
  Save As 负例均保留，后续 PASS 没有抹除。
- nested/protected/merged cell context、物理 HiDPI 与 Human Classic 视觉验收为 **DEFERRED / NOT RUN**。
  Merge Cells 的真实 Undo 格式丢失继续 **PARKED**；完整 Table/Classic/Writer 仍为 **PARTIAL**。

上一验证应用 source `c6bd8964765a90ad1b39fbc23beab141d7bf73ef` 将官方 Classic 状态栏语言项与
`Tools > Language > For Selection / Paragraph / All Text` 接到有界 typed API，其验证记录继续位于
`.local/language-status-preflight-2026-10-16/exact-c6bd896/verification.json`。

- 固定 25.8.3.2 菜单、handler 与真实 runtime 证明 `.uno:LanguageStatus` 使用精确
  `Language:string`，并以 `Current_`、`Paragraph_`、`Default_` 区分 scope。原生 callback 提供
  `<label>;<locale>` 或 mixed `*`；command-values 返回空，应用没有伪造完整语言 catalogue。
- v1 只发送 English (USA)、French (France)、Chinese (simplified)。session/helper 双层校验 writable、
  current epoch/context、native paragraph/caret/selection/state 与单一 pending；exact Undo `+1` 确认修改，
  timeout/transport ambiguity 继续保护 dirty/recovery。三种 scope、Undo/Redo、save/reopen、readonly、
  stale/late 与 helper disconnect/restart 均有真实 Writer 证据。
- exact-source `writer-formatting` PASS（660.53s）；Shared Core Smoke **11/11**。注册 CTest **17/18**，
  唯一失败为未改动且已 PARKED 的 Qt Quick Save As picker；其余 17 suite 通过。排除该已登记单函数后，
  完整 DPR1/DPR2 Design Lab 各 **122/122**、各 597 captures、零 QML warning。
- 完整 locale chooser、None、词典/拼写/断词、保护或复杂选区及 Human Classic 视觉验收继续
  **DEFERRED / PARTIAL**。Language bounded machine v1 不扩大成完整 Writer 语言工具；固定 Reviewer
  按 Product Batch cadence **REVIEW_PENDING**，不阻塞独立 READY 产品工作。

- Classic File > Close bounded v1 复用 `DocumentSession::close()`、document epoch、helper close 与既有
  Save / Discard / Cancel 保护；无文档时原菜单行禁用，dirty Cancel 保留 epoch/Undo/源字节，Save 确认后
  才关闭且重开可见编辑，只读关闭不改字节。keyboard/mouse/focus/Accessible 和关闭后恢复 disabled 已验证。
- exact-source 私有 KWin/DBus/Fcitx CTest **18/18**（939.57s）；完整软件 DPR1 **115/115**、581 captures，
  DPR2 排除 DPR1 已覆盖的 Save As Human 边界后 **114/114**、570 captures；Close 专项 DPR2 **3/3**。
  两档 report source 均为 `5f7d1e6` 且零 QML warning。第一次全门禁虽 18/18，但 report 仍嵌入旧 configure identity；
  它保留为负证据，重新 configure/build 后才运行并计入上述 exact gate。
- New Writer bounded v1 通过独立 typed `createWriter()` API 创建真实
  `private:factory/swriter` 文档；普通路径、current epoch、latest request、dirty 保存保护、Discard、Save As
  取消、Ctrl+N、原 File > New / Standard 入口、mouse/keyboard/focus/Accessible、Undo/Redo、保存重开及
  helper kill/restart 均已验证。未保存文档首次 Save 复用既有 Save As picker，空路径不会发送。
- exact-source 私有 KWin/DBus/Fcitx CTest **18/18**（944.59s）；软件 DPR1 **114/114**、578
  captures，DPR2 排除已由 DPR1 覆盖且长期 PARKED 的 Save As picker 后 **113/113**、567 captures；
  两档 report 的 source identity 均为 `649482f` 且零 QML warning。首次 DPR1 漏传受控 fixture 路径产生的
  环境失败和一次过严 FileDialog focus 断言均保留为负证据，没有计作产品缺陷或被覆盖。
- Core 在撤销新文档唯一编辑后报告 clean，但应用仍有未确认编辑；v1 保守显示 dirty-state unknown，防止
  静默丢失修改。这是 **DEFERRED P2** 的精度边界，不以扩大共享 dirty 协议阻塞普通 New 工作流。

- Font Color bounded v1 使用官方 `.uno:Color` / `Color:long` typed contract、原 Formatting slot 与
  25.8.3.2 `standard.soc` 的 120 色标准调色板。uniform cursor/selection、mixed `-1`、typed RGB、
  Undo/Redo、dirty、save/reopen、readonly、stale/late、helper restart 及 Classic mouse/keyboard/focus/
  Accessible 均已验证；Core 对 Automatic 与 mixed 都发布 `-1`，因此 UI 不伪造 Automatic/custom-color
  状态。exact HEAD 私有 KWin/DBus/Fcitx 串行 CTest **18/18**（1312.29s），其中 Writer Formatting
  **83/83**；DPR1 **112/112**、572 captures。DPR2 broad **111/112** 只复现已登记 Save As picker，
  排除该单函数后其余 **111/111**、561 captures；受影响软件 DPR2 子集另有 **9/9**、132 captures、
  零 report QML binding warnings。
- 首次非隔离并行 full gate 的 desktop focus/IME 失败及 Comment writable-context race 均保留为负证据。
  Comment race 原因是原生 Undo/Redo 初始 disabled 不再提供偶然同步屏障，测试现等待权威 writable state，
  未放宽产品断言。DPR2 排除 run 还复现一次未使测试失败的 `DelegateModel::cancel` QWARN，继续按既有
  P3 PARKED 边界保留；Save As picker 等历史负例也没有因本次完整 PASS 被删除。

- Accept / Reject and Move to Next bounded v1 使用固定 25.8.3.2 的同名 `uint32` revision id；
  helper 只接受当前 native revision selection，决定 exact target 后从权威 catalogue 取得 next id，
  并以真实 selection geometry 导航。first/last wrap、单一 revision 无 next、Undo/Redo、dirty、save/reopen、
  readonly、stale/late 与 helper restart 均已验证；无参数调用的 disabled/no-op 负证据继续保留。
- 产品 source 的首轮完整 Gate 暴露 `writer-formatting` 在 480 秒 deadline 后超时；新增 Feature cases 已
  完成且没有 assertion failure。只把该 suite deadline 延长到 600 秒后，exact harness 的 formatting
  **PASS 499.89s**。完整 CTest **17/18**，唯一失败仍是已 PARKED 的 Qt Quick Save As picker；排除该
  单函数的 DPR1/DPR2 当前 Design Lab 各 **109/109**、各 555 captures、零 QML warning；DPR2 新场景另有 **4/4**。

- Accept All / Reject All tracked changes bounded v1 现在使用官方无参数命令、current epoch /
  catalogue generation、native writable/readonly 与精确 history fence。两个 revision 的真实 Writer
  流程均以一次 Undo 决定全部条目，Undo/Redo、dirty、save/reopen、ODF 正反 oracle、helper
  restart 和 readonly 不变已验证；原 Classic 菜单与 Manage Changes Sidebar 的 mouse/keyboard/focus/
  Accessible 路径也已连接。
- exact-source 隔离 DBus/virtual KWin/Fcitx CTest **18/18**（870.47s）；DPR1 Design Lab
  **108/108**（323.51s）。DPR2 完整运行 **107/108** 只复现已 PARKED 的 Save As picker；
  保留失败后排除该单函数的其余矩阵 **107/107**（354.93s）、552 captures、零 QML warning。
- 原生 preflight 的第一次 fixture 复用失败与异常 cleanup Core crash 继续保留；该路径未发送
  Accept All / Reject All，不被后来成功样本改写为命令崩溃。

- Classic 状态栏已按 25.8.3.2 `statusbar.xml` 的首两项消费原生 `.uno:StatePageNumber` 与
  `.uno:StateWordCount`。真实 Writer initial/selected state、document-local reset、payload bounds、A11y 与
  dirty 不变均已验证；完整 CTest **18/18**，DPR1/2 各 **106/106**、各 558 captures、零 QML warning。
- Spelling and Grammar preflight 证明单次命令实际打开结构化 JSDialog，但当前 runtime 无 dictionary，仓库也无
  dialog lifecycle/action adapter；盲目第二次 UNO toggle 会使 pinned Core 崩溃。因此入口保持 disabled，状态为
  **DEFERRED**，不把 receipt 或 SpellOnline state 冒充功能。

- Bounded literal Replace All v1 使用官方 `.uno:ExecuteSearch` `Command=3` typed 参数；current epoch/context、
  A11y paragraph/caret、native writable/readonly 双层防线及 Undo/Redo history fence 均在发送前重验。
  原始 generic UNO 继续拒绝，regex、diacritics、保护/复杂选区不冒充完成。
- 真实 Writer formatting **72/72**、Logic **24/24**、实际 Classic QML **6/6**、Shared Core Smoke
  **11/11**；覆盖多匹配、无匹配、Undo/Redo、dirty、三次保存、重开、精确 ODF、readonly、stale/late、
  helper crash/restart、pending 输入变化、mouse/keyboard/focus/Accessible。LOK 只返回 bool，UI 不伪造计数。
- exact-source 私有 DBus/virtual KWin/Fcitx 完整 CTest **18/18**（858.57s）；DPR1 **105/105**、557
  captures、零 QML warning。DPR2 广矩阵 **103/104** 的唯一失败是 table palette 在 selection receipt 后同步
  断言异步 command state；隔离复现通过，harness 保留相同严格终态并改为有限等待后，受影响场景 **3/3**。
  初始失败日志继续保留，没有整套 retry-until-green、skip 或断言放宽。
- 负证据：pinned Core 会在真实 `LoadReadonly=true` 文档上执行 raw Command=3；因此应用层和 worker 的
  native readonly guard 都不可省略。该 Core 行为没有被后来的产品 PASS 抹除。
- Search/Replace bounded machine v1 及其 split application/harness recovery evidence 已进入 main；exact HEAD hosted
  static CI `38666114612` **SUCCESS**。当前 statusbar checkpoint 的远端 CI 在 push 前 **NOT RUN**。Repository
  Health 继续 **DEGRADED / KNOWN QUALIFICATIONS**，历史 Save As、DelegateModel 与其它 PARKED 负例仍保留。

## Active Milestone 与 Product Batch

**刚完成 Milestone：Writer file safety and copy workflows bounded machine v1 DONE。**

Save a Copy source `3e3194dc1b5bcb29f0cde67ef9771315ac3fd52d` 复用但不混同 Save As/PDF
的 non-owning store 基础，闭合了 ODT copy 的当前 identity、dirty、history、readonly、alias、
stale/late、timeout 和 helper recovery；原 Classic File 菜单、palette、mouse/keyboard/focus/Accessible
已有真实工作流。与既有普通 Save/Save As 和默认 PDF export 一起，当前单文档的 common file
safety/copy 用户路径达到有界机器 v1 出口。高级 filter/fidelity、加密签名、remote、TOCTOU 和
power-loss atomicity 继续 PARTIAL/NOT VERIFIED，不把它们扩写成 release PASS。长期 Qt Quick
Save As post-Ready 预选失效仍 **PARKED/HUMAN**，不由本 Feature 的 picker PASS 覆盖。
固定 Reviewer 对本 Milestone 的独立复核为 **REVIEW_PENDING**；机器出口由 Git、官方来源、
runtime/tests 与受控截图支持，该待审项不阻塞独立排序 READY。

**刚完成 Feature：Writer selection Sort bounded common v1 DONE。** 应用 source
`f67f5065cf0559b02789016de014fe0d667e3ac3` 连接原 `Tools > Sort...` 与
`Table > Sort...`，使用 typed preparation/operation API、private native selection digest、
epoch/context/single-use ticket、readonly/redline/history 与 helper quarantine；QML 只暴露与官方
25.8.3.2 默认一致的 first-key alphanumeric、case-insensitive 升序/降序切片，不把 Advanced Sort
冒充完成。text paragraphs 与 table rows 四种升降序均通过真实 Undo/Redo、dirty、save/reopen 和
ODF 语义 oracle；raw UNO 不能绕过 typed API。

exact-source Feature gate：Logic **67/67**、Table **44/44**、Sort ODF **6/6**、DPR1/DPR2
Classic workflow 各 **3/3**、Shared Core Smoke **VERIFIED**。同内容 candidate 注册 strong gate
为 **25/26**，唯一失败仍是未改动的 `classicSaveAsPickerWorkflow()` post-Ready selectedFile
不一致（**PARKED/HUMAN**）；新 Sort workflow 在完整 Design Lab **PASS**。ignored 索引为
`.local/sort-feature-2026-10-19/exact-f67f506/verification.json`（SHA256
`a4aaa2baff5e1bc1be53c28b161750f7a0e7fe17ce9d8a513ccaa9e1b4662243`）。早期 descending
在 `down1` native checked 回调前发送 OK 的失败保留为 negative evidence；实现等待实际
`checked=true` 后再确认。Text-to-Table 后立即建立 table selection 的短暂 geometry 边界记为
**DEFERRED P2**，稳定重开表格与原 Select Table 路径已通过，不扩展本 v1。完整多 key、numeric、
locale/custom separator 与官方 Advanced dialog 继续 **DEFERRED / NOT RUN**。

**刚完成 Feature：Writer Word Count bounded native snapshot v1 DONE。** 产品 source
`ffb2150fc7bf6c2c531b1d30d0a8a39873575cc0` 只信任固定 LibreOffice 25.8.3.2
`WordCountDialog` 的结构化 controls 与 close event；应用不解析 localized status sentence、不自行
重算统计。文档/选区计数、readonly、原 Tools 菜单、palette、keyboard/mouse/focus/
Accessible、dirty/history 不变、epoch/context/ticket、stale/late、deadline 与 helper restart 已有真实
runtime 证据。官方 modeless live refresh 和 pixel parity 是 70→95 边界，保持 DEFERRED/PARTIAL。

**刚完成 Milestone：Writer document statistics become genuinely usable（bounded common machine v1 DONE）。**
原生 Classic page/word status 与 Tools > Word Count snapshot 现已覆盖普通查看、选区、readonly 和主要
安全边界；继续深挖 live-update/VCL parity 的收益低于新 0→70 能力。Strategic Review：
最近真实增加 Save a Copy、text/table Sort 与 Word Count，没有用表面 UI 掩盖 Formula、
paragraph layout 或 Save As 负证据。重新排序后，下一最高 machine-actionable READY 是紧随
Word Count 的官方 `Tools > Accessibility Check...`：先用固定 source 和真实 runtime 核对
`.uno:AccessibilityCheck` 的 state/dialog/issue identity、readonly、dirty/history、helper 与关闭生命周期。
不得用 Qt fixture 或自行扫描器冒充 Writer 诊断；如 public LOK contract 不足则精确 PARKED 后重新排序。

**Accessibility diagnostics native contract preflight：PARKED。** 官方
`libreoffice-25.8.3.2` 把 `.uno:AccessibilityCheck` 定义为
`.uno:SidebarDeck.A11yCheckDeck` 的 TargetURL；LOK 模式的面板还明确要求用户点击 Update 后才运行
Writer 自己的 `sw::AccessibilityCheck`。manifest-bound runtime 中，菜单 alias 对受控可写文档不产生
window/result/state；直接 deck 命令只创建 404×572 的 `type=child` 窗口、返回
`success=false`，`paintWindow` / `paintWindowDPI` 均得到同一空白图，重复选择 deck 仍无 issue
catalogue 或 JSDialog。真实 `LoadReadonly=true` 文档连 child window 也不创建。显式 `.uno:Sidebar`
关闭、poll 内注销 callback 并销毁文档能够干净退出，dirty 与 Undo/Redo 不变；最初在 runLoop 返回后
直接 destroy 的 probe 曾于 Writer close 中 SIGSEGV，该错误探针生命周期作为 negative evidence 保留，
不归因为产品命令。

独立的 `.uno:AccessibilityCheckOnline` 官方参数为 `Enable:boolean`，但 typed true 调用只产生多轮
`ModifiedStatus true/false` 瞬态，既不发布 `.uno:AccessibilityCheckOnline` checked state，也不发布
`.uno:StateAccessibilityCheck` issue count，两个 command-values 也为空；因此不能暴露无状态 toggle 或
伪造 status count。ignored 索引
`.local/accessibility-check-preflight-2026-10-19/verification.json`（SHA256
`f5ba5b7b46d0e58c99ba3286b90083097244a74f8a3f639f48db643bf61ba64a`）保留官方 source、runtime
identity、可写/readonly、空白 paint、clean teardown 与两次错误 teardown crash。**RESUME WHEN：**
public 25.8-compatible LOK 暴露官方 issue catalogue/actions，或提供非空且可访问的 native deck 与
deterministic input/state；automatic path 还需可靠 toggle/count state。没有新增 Registry/API/UI。

**刚完成 Milestone：Writer document metadata becomes genuinely usable（bounded Description / Keywords
machine v1 DONE；完整 Properties PARTIAL）。** 产品 source `c0c1060` 通过固定
`DocumentPropertiesDialog` 的结构化 controls、close event 和 native history 建立 typed read/update/readback
契约；真实 Writer 已闭合 current epoch/context、single-use preparation、dirty、save/reopen、readonly、
stale/late、helper kill/restart、保存重叠保护、原 Classic mouse/keyboard/focus/Accessible 以及 en/zh_CN
热切换。ODF oracle 精确验证 `dc:description` 和重复 `meta:keyword`，并证明 Title/Subject 保持原值。
完整 tabs/custom properties 与 Title/Subject 写入没有公开可靠 contract，因此留作 PARTIAL/PARKED，不用 70→95
边界阻塞新的 0→70 能力。

**刚完成 Milestone：Writer portable publishing becomes genuinely usable（bounded direct PDF / EPUB machine
v1 DONE；完整 publishing PARTIAL）。** source `6adbeb2` 在既有 default PDF 基础上闭合 direct EPUB 的
non-owning identity/dirty/history、共享 portable-export kind fence、readonly、alias、stale/late、timeout、
helper restart、实际 package oracle 与原 Classic menu/palette。options-based PDF/EPUB、高级 filter、任意
fidelity、remote、TOCTOU、签名/加密和 power-loss atomicity 仍按事实保持 PARTIAL/NOT VERIFIED；不以
70→95 边界阻塞新能力。该 Product Batch 的固定 Reviewer 为 **REVIEW_PENDING**，机器验收不依赖其意见。

**刚完成 Milestone：Writer recent-document access becomes genuinely usable（bounded application v1 DONE）。**
source `337a130` 以 identity-neutral application-owned JSON history 连接官方
`File > Recent Documents` 结构；canonical local identity、MRU 去重与上限、重启恢复、missing file、
readonly、dirty open protection、clear-history、路径展示与原 Classic mouse/keyboard/focus/Accessible 已由
真实 model / QML workflow 覆盖。source `297f3ed` 进一步让该子菜单按内容收敛高度，而不改变父 File 菜单。
本地 history 不读取或修改用户真实 LibreOffice profile，发布 evidence 不包含私人完整路径。上述能力与
Bookmark/Section 拆分一起在 `f5ada16` exact-source 强门禁中通过；完整跨设备 recent files、remote URL、
文件移动后的身份追踪与 LibreOffice profile 互操作未宣称完成。

**刚完成 Milestone：Writer manual breaks become genuinely usable（ordinary-body bounded machine v1 DONE；
完整分页仍 PARTIAL）。** `Insert > More Breaks > Line Break` 现已使用官方
`.uno:InsertLinebreak` / `Shift+Return` 身份和 typed argument-free API，闭合普通 body cursor 的 native
mutation、Undo/Redo、dirty、save/reopen、readonly、stale/duplicate pending、helper restart、ODF
`text:line-break` oracle 与原 Classic mouse/keyboard/focus/Accessible。pinned runtime 不发布该命令的 state
callback，而且 requested command notification 不完成；实现因此使用 native ReadOnly + exact A11y context
发送前 guard，并以 Undo/caret/paragraph 后置条件确认成功，不猜测不存在的 enabled payload。
Column Break 产品 source `1b1640ed28ced4efa8f33a99ee866544d0d5b099` 进一步连接官方
`.uno:InsertColumnBreak` / `Ctrl+Shift+Return` 与原 More Breaks 第二项。真实 Core mutation 后 receipt 仍可
报告 false；成功只由 enabled/native context、Undo `+1` / Redo `0` 和相同 selection identity 确认，并由
保存后的 `fo:break-before="column"` 独立验证 baseline/undo 0、applied/redo/reopened 1。readonly、raw args、
stale/duplicate、helper crash/restart、dirty/save/reopen、原 Classic mouse/Return/shortcut/focus/Accessible
均已闭合。exact-source Formatting 专项 **6/6**、DPR1/DPR2 各 **5/5**、各 9 张 PNG 且 report 零
QML warning；完整 Formatting **129/129**、Shared Core Smoke **11/11**。注册 strong gate **29/30**
仅保留长期已知 Save As picker failure，其余 29 suite（含 isolated native Fcitx）通过；
`DelegateModel::cancel` warning 继续作为既有负证据。selection/table/protected/complex contexts、完整
Manual Break dialog 的 page style/number options 继续 **DEFERRED / PARTIAL**，不阻塞该普通用户 v1 出口。
ignored 索引 `.local/column-break-feature/exact-1b1640e/verification.json` SHA256 为
`c3d395fcc0f102272042654d600aee04f9d26fccc955de7875ffbf9d4c230f3e`。

该 Milestone 最近为 Page、Line、Column 三种普通正文 break 增加了真实用户能力，未用 receipt 或 fixture
冒充结果；继续深挖完整 dialog 的 90→95 收益低于下一项独立 0→70 Writer 能力。

**当前 Active Milestone：Writer special whitespace becomes genuinely usable。** Non-breaking Space
与 Non-breaking Hyphen 已分别由 source `4769f6a` / `d5807bd` 闭合 ordinary-body bounded v1；完整
special whitespace 仍为 **PARTIAL**。下一最高 machine-actionable READY 是同一官方菜单的
**Insert Soft Hyphen**：必须独立核对 `.uno:InsertSoftHyphen`、官方快捷键、pinned runtime
receipt/A11y/history、U+00AD ODF、readonly/helper 与 Classic UI 契约，不能把前两个命令的完成条件
机械套用。selection/table/protected/complex contexts 保持高级边界，不阻塞新的 0→70 能力。

**上一 Milestone：Writer spelling assistance becomes genuinely usable（PARTIAL / PARKED）。**
`.uno:SpellOnline` 的固定 25.8.3.2 源码和 native contract 已封闭：`Enable:boolean`、
`true/false` state、readonly 可用、不增加 dirty/Undo/Redo；Core receipt 的 `success=false`
不是成功判据，desktop LOK 还必须显式设置 `LOK_ALLOWLIST_LANGUAGES`。使用官方
`libreoffice-25-8-3` dictionaries commit `9b79e75` 构造的 English extension，经 `unopkg`
注册到隔离 user profile 后，受控 en-US Writer 文档的 off/on tile SHA256 真实不同，
光标进入 `qqqspellerror` 时 native visible-cursor 回调为 `mispelledWord: 1`，dirty 与
history 保持不变。

产品仍未接入 toggle：默认 manifest-bound runtime 不含 dictionary；仅解压到 bundled
extensions 或用 `unopkg --shared` 虽会得到 registered cache，pinned LOK 中仍无下划线、
tile 差异或 misspelled cursor state。只暴露 boolean 开关会造成默认无效的假功能。因此
automatic spellcheck 为 **PARKED / HIGH runtime-profile lifecycle**；在可许可的受控词典
artifact 能在 Office 初始化前受支持地安装到每个隔离 LOK user profile，并有 availability、
rollback、restart 和 packaged-runtime 证据时恢复。ignored 结果：
`.local/spell-online-preflight-2026-10-17/verification.json`（SHA256
`913842b88a6bfada7616b1dfad825684eccfc65863f0cace08916348012e769a`）。`SpellingAndGrammarDialog`
的 JSDialog lifecycle/action 继续作为独立 **DEFERRED**，不与此 view toggle 混为一个 Feature。

**刚完成 Milestone：Writer content import becomes genuinely usable（bounded ODT machine v1 / complete
PARTIAL）。** `.uno:InsertDoc` 的官方 `Name:string`、私有 snapshot、安全输入边界、真实 content/history/
save/readonly/helper 和原 Classic 入口已经闭合普通 ODT 路径。DOCX/plain text/filter choice、linked sections
和复杂上下文是后续高级范围，不用同一 Feature 的 70→90 阻塞新的 0→70 能力。重新比较 READY 后，最高
价值方向是官方 Standard/Tools 的 `.uno:SpellOnline` automatic spellcheck contract preflight：先用固定
25.8.3.2 source、manifest-bound runtime 和受控拼写错误文档确认 native checked state、词典可用性、实际
拼写标记、readonly/history/dirty 与 helper restart；不能用静态词表或 QML fixture 冒充 Writer 拼写结果。

**刚完成 Feature：Clone Formatting one-shot bounded v1 DONE。** 一次激活、真实目标应用、原生状态、
history/save/readonly/helper 和原 Classic 入口已经闭合普通用户路径；persistent double-click 与高级上下文
是 90→95 的 **DEFERRED**，不继续阻塞新的 0→70 能力。Formatting transfer 完整范围保持 PARTIAL，
当前 common v1 已退出。

**刚完成 Product Batch：common clipboard editing bounded machine v1 DONE。** 原有 rich Paste 与本次
Paste Unformatted Text 已组成普通 Writer clipboard 工作流；真实 plain/rich source、Undo/Redo、dirty、
save/reopen、readonly、stale/helper、原 Classic menu、mouse/keyboard/focus/Accessible 和 semantic ODF
均已闭合。完整 Paste Special dialog、非文本格式和系统 Wayland ownership 保持 **PARTIAL / PARKED**，
不再以 clipboard 90→95 阻塞新的 0→70 能力。固定 Reviewer 按 Product Batch cadence
**REVIEW_PENDING**，不会阻塞独立 READY。

**刚完成 Feature：Formatting Marks bounded Writer view-state v1 DONE。** source `91b05ba` 使用
官方 `.uno:ControlCodes` boolean state 与原 Classic 入口；真实 tile、history/dirty、save/reopen、
readonly、stale/helper 和 UI/A11y 边界均已闭合。Core 不发布 tile invalidation 的负证据通过
“worker 确认 state/history 后由 session 全量失效”处理，没有把 view toggle 记为文档修改。该独立
0→70 能力完成后不继续堆相邻小 toggle；重新排序的最高 machine-actionable READY 是 paragraph layout
contract preflight：复用已观察到的 `.uno:LeftRightParaMargin` structured state，结合官方
LibreOffice 25.8.3.2 item/dispatch source，先固定 ordinary paragraph 的 left/right/first-line 与
before/after spacing 参数、mixed/readonly/history/save 契约，再决定最小 typed dialog slice。

**Paragraph layout contract preflight：PARKED。** 固定 25.8.3.2 源码和 manifest-bound runtime 已证明
`.uno:LeftRightParaMargin` 的 `LRSpace.*` 与 `.uno:ULSpacing` 的 `ULSpacing.*` 扁平 typed 参数可以真实写入
ODF，且 Undo/Redo 可恢复；两个有效 mutation 的 Core receipt 都是 `success=false` / `wasModified=false`，
不能作为 mutation 判据。决定性阻碍是 current state：`LeftRightParaMargin` 只在初始化时发布一次零值，
之后 uniform、mixed、光标切换与真实 mutation 均不刷新；`ULSpacing` 不发布 state，两个 command-values
查询始终为空。若把一次性值用于 Paragraph 对话框，会在普通主路径显示并覆盖陈旧值，因此没有新增
Registry/API/UI。ignored mutation/state 结果 SHA256 分别为
`03feb94d951b717d2cc09e8f754a626faf9ecb27c1969916b15cac106512a39b` 与
`65aff961670cd48ea33b55a77284ca85d1f23e27326c37938582da61cf0ff707`。获得可刷新、可区分 mixed 的 public
LOK state/query 契约，或 Human 明确接受不显示当前值的 set-only 产品形态时恢复。普通 paragraph layout
保持 **PARTIAL / PARKED**；随后转入的 `Edit > Paste Special > Paste Unformatted Text` 有界 clipboard
workflow 已按上方 Product Batch checkpoint 闭合，没有用 raw UNO 或 rich HTML 冒充 plain-text paste。

**刚完成 Feature：Paragraph Styles sidebar + Delete Style bounded v1 DONE。** application source
`5409161` 把 Classic Styles deck 从样例列表替换为真实 paragraph-style catalogue；单击选择、Enter/Space
应用、右键菜单、确认对话框和 readonly disabled/Accessible 状态均连接现有 typed style workflow。新增
`.uno:DeleteStyle` typed application/helper API 使用官方 `Param:string`、`Family:short=2`，以 exact epoch、
catalogue generation、writable context、single pending、fresh catalogue 与 native history 防护；只有目标从
新 catalogue 消失、Undo 前进且 Redo 清零才确认删除。内置 `Title` 的 native no-op 返回失败并保持 clean，
helper disconnect/restart、caller/worker timeout、raw UNO 拒绝、Undo/Redo、dirty、save/reopen 和独立 ODF
oracle 均通过。public LOK 不提供 `IsUserDefined` / `IsUsed`，因此 UI 对所有候选保守确认，并明确提示已使用
样式可能使段落重新分配；没有把名字目录伪装成完整 metadata。

相关四个 native style workflow **6/6**，四个 QML workflow 分别隔离运行均 **3/3** 且无 teardown
warning；同进程组合 **6/6** 但保留一次既有 Qt incubation teardown warning。Shared Core Smoke
**11/11**。首次 registered CTest **21/22** 的唯一失败是旧 `stylesList` fixture 仍假设它位于生产 Sidebar；
该负例保留。fixture 移入 Models & scale Lab 后目标函数 **3/3**、完整 Architecture Runtime **2/2**；最终
source 的 registered CTest **21/22** 只复现已 PARKED/HUMAN 的 Save As picker，其余 21 suite 通过。
排除该单函数的 software DPR1/DPR2 各 **127/127**、各 621 captures，report 零 QML warning；cleanup
incubation warning 继续作为 P3 负证据。三张 1440×900 software DPR1 实际应用截图覆盖
ready/deleted/readonly，Codex 已检查；合成 offscreen double-click 不可靠，生产 `TapHandler` 双击保留，
mouse selection + keyboard apply 与实际 right-click deletion 已验证，synthetic double-click 记为 **DEFERRED P2**。

固定 25.8.3.2 的 `StyleList.cxx`、`templdlg.cxx`、`templatepanel.ui` 与 `stylecontextmenu.ui` 证明官方
paragraph family list、row activation、New/Update 与 New/Edit/Hide/Show/Delete context menu 结构。
Edit Style 的真实命令只打开通用 `TemplateDialog2`，public LOK 没有可验证的 bounded property mutation/action
transport，因此为 **PARKED**；character/list/frame/page/table families、filter、hide/show、preview、localized
display mapping 与完整 manager 继续 **PARTIAL / DEFERRED**。select/update/new/delete 现在组成普通 paragraph
style management v1 Product Batch；固定 Reviewer 复核为 **REVIEW_PENDING**，不阻塞独立 READY 工作。

**刚完成 Feature：New Style from Selection bounded paragraph-style v1 DONE。** application source
`fb5ccf4`、test sync `0a61a16` 使用官方 `.uno:StyleNewByExample` 的 `Param:string` 与
`Family:short=2` contract，连接原 Formatting toolbar `New` 和 Styles menu。真实 Core 的命令回执
为 false、受控文档会新增三个 Undo history entry，因此 mutation 只由 fresh exact live catalogue、
history 前进与 Redo 清零共同确认，不猜单步实现。raw/duplicate/stale/mixed/readonly rejection、
Undo/Redo、dirty、三阶段 save/reopen、helper kill/restart、独立 ODF oracle、mouse/keyboard/focus/
Accessible 与 modal shortcut guard 均通过。Writer Formatting **99/99**、Shared Core Smoke **11/11**；
首次 registered CTest **21/22** 保留已 PARKED Save As picker 和新官方 slot 暴露的旧 focus-order
断言；后者修正后 test-sync exact CTest **22/22**、Design Lab DPR1/DPR2 各 **126/126**、各 618 captures、
零 QML warning。完整 style creation/manager 仍 **PARTIAL**；character/list/page
styles、Edit Style、localized display mapping 与复杂选区均未冒充完成。

**刚完成 Feature：Update Style by Example bounded current named-style v1 DONE。** source `75886ab`
通过 typed application/helper API 连接原 Classic Formatting `Update` 按钮与 Styles menu；只在 writable、
collapsed caret、observed native named paragraph style、exact epoch/context 下发送官方无参数命令，并以 native
Undo `+1` 确认 mutation。真实 LMBodyA direct 18.5pt 更新传播到第二段，Undo/Redo、dirty、三阶段保存与重开、
readonly、raw/stale/mixed rejection、helper kill/restart、mouse/Space/focus/Accessible 和独立 ODF oracle 均通过。
测试同步 `11c40e4` 将旧 Paragraph Style → Font Name 焦点假设修正为官方 Paragraph Style → Update → Font Name
顺序；第一次 exact gate **21/22** 的失败保留，第二次 exact CTest **22/22**（1083.28s），Writer Formatting
**98/98**、Design Lab DPR1 **126/126**。DPR2 broad **125/126** 只复现长期 PARKED 的 Save As picker；
保留失败后排除该单函数的 qualified DPR2 **125/125**、615 captures、零 QML warning。targeted software
DPR2 **3/3**、三张 2880×1800 capture、report 零 QML warning；Codex 已检查 applied 图。ignored
verification SHA256 为 `ce264d3e8c8ba9e1e9d44fbaad7e7b6c4b1bb34ec1662f2a29347bb49fe1b364`。
Paragraph style select/update/new 已由上方真实 Sidebar/Delete 切片扩展为 bounded ordinary-user Product
Batch；完整 Style management 仍 **PARTIAL**。Edit Style 的 official/native preflight 已完成并按上方理由
**PARKED**，不能从命令名称或 VCL dialog 猜 Qt API。

**刚完成 Milestone：Writer table formatting becomes genuinely usable（bounded current-cell machine v1 / complete PARTIAL）。**
Borders、Cell Background 与 Vertical Alignment 已组成普通 current-cell Table Properties workflow；随后
五类官方 table formatting/management 候选都取得可复现 public LOK blocker，因此不以不安全补偿无限拖延
新的 0→70 用户能力。完整 Table、复杂/多 cell context 与上游阻塞项继续 **PARTIAL / PARKED**。

**刚完成 Feature：Cell vertical alignment bounded current-cell v1 DONE。** 官方 Top / Center / Bottom
无参数命令、typed/native guard、Undo/Redo、dirty、save/reopen、readonly、stale/late、helper 与原 Classic
Table Properties 入口已闭合。LOK 不发布可靠 current state，因此 UI 保持 action-only；没有把三个动作伪装成
checked group。Borders、Cell Background 与 Vertical Alignment 现在组成 bounded current-cell Table
Properties Product Batch；完整 dialog 与复杂选区仍 PARTIAL。Human 插入的 bounded same-machine Classic
visual-reference preflight 已 **PASS**，没有改应用源码。官方 Optimal Row Height / Optimal Column Width
的无参数 native contract preflight 已完成并 **PARKED**：固定 25.8.3.2 源码证明两条命令的真实 handler
与 GetState 条件，但 pinned public LOK 在 current cell 以及 native cell/row/column/table selection 下都不发布
state，也都返回 `success=false`、Undo/dirty/ODF 不变；Minimal Row/Column 两个相邻命令同样无 mutation。
ignored summary `preflight-summary.json` SHA256 为
`70532c223057793b18b6cb16b7d2a309655b3b6b91056f53a79f8c6683d007fb`。没有新增 Registry/API/UI；
获得可验证 history/readonly/save 的 public LOK path 时恢复。

Table Number Format、Protect / Unprotect Cells 与相邻 row-pagination toggle 的 official-source +
pinned-runtime contract preflight 也已完成，均因真实 P1 history 缺陷进入 **PARKED**，没有新增 Registry/API/UI：

- Currency / Percent / Decimal 首次写入和 Undo 正常，但 Redo 消耗 history 后不恢复 number style；raw
  dispatch 还会修改 `LoadReadonly=true` 文档。ignored summary SHA256
  `d1108da8a288e91735db2e00aa254e074e14f12db0a13c489ce720925902f5a3`。
- Protect 首次写入、Undo/Redo、保存重开正常；Unprotect 首次删除保护和 Undo 正常，但 Redo 后 A1 仍为
  `table:protected="true"`，且 native ModifiedStatus 始终为 false。ignored summary SHA256
  `27a73a5e993b0cdf380349f0d664d946cee507cecee044d4f8426be76e8b0cc8`。
- Row to Break Across Pages 与 Header Rows Repeat Across Pages 首次写入预期 ODF、Undo 正常，但 Redo
  都不恢复属性，raw dispatch 还会污染 readonly history。ignored summary SHA256
  `6806123ad742ad22be6166a8afdbae16e25f7affe9c7127e686d7dd7cc5845f0`。

这批证据说明继续在同一表格属性族追求 90→95 的收益低于跨 workstream 新能力。**当前 Active
Milestone：Writer style management becomes genuinely usable（PARTIAL）**；paragraph style 的既有选择器、
Update 与 New bounded v1 已按上述 exact evidence 闭合，最高 READY 转为 `.uno:EditStyle` 的 official/native
contract preflight。Style management 与 Table Properties Product Batch 的固定 Reviewer 复核保持
**REVIEW_PENDING**，不阻塞该 machine-actionable 工作。

**刚完成 Milestone：Writer language state and selection become genuinely usable（bounded common-language
machine v1）。** 原生 uniform/mixed state、Current/Paragraph/Default typed mutation、Undo/Redo、dirty、
save/reopen、readonly、stale/helper 与原 Classic statusbar/menu 已闭合；完整语言清单、词典/拼写/断词和
复杂上下文留作 Advanced / PARKED，不用 90→95 阻塞新的 0→70 能力。固定 Reviewer 复核
**REVIEW_PENDING**。

**刚完成 Milestone：Writer list structure and continuity become genuinely usable（bounded machine v1）。**
既有 default bullets/numbering 与本次 No List、Restart Numbering、Add to List 已组成 ordinary Classic
workflow；typed state、history、dirty、save/reopen、readonly、stale/helper 与实际 UI 均已闭合。精确
previous-list availability 是 DEFERRED P2，nested/custom/protected lists 继续 Advanced / PARTIAL，不用
90→95 阻塞新的语言能力 0→70。固定 Reviewer Product Batch 复核 **REVIEW_PENDING**。

**Current Product Batch：common content insertion（Special Character + default TOC + Formula Object 已
DONE；固定 Reviewer Product Batch 有界复核 PASS，视觉 NOT RUN）。**

**刚完成 Product Batch：New and Close document entry points（bounded machine v1）。** New Writer 与原
File > Close 已闭合普通创建/编辑/保存/放弃/取消/关闭/重开及只读安全边界；完整 Writer/lifecycle 仍
PARTIAL。固定 Reviewer 已完成有界文字复核：支持 New / Close machine v1 **PASS**，未发现 P0/P1；它未
查看该 batch 的实际图片，因此视觉复核 **NOT RUN**。Print 的两个受控 90 秒调用继续 PARKED。

**刚完成 Feature：Special Character bounded insertion v1 DONE。** 官方菜单、Standard toolbar、typed
参数、原生 selection/context、history/dirty/save/readonly/restart 与实际 QML 已闭合普通用户路径；完整
Character Map 与高级上下文延期。

**刚完成 Feature：default Table of Contents bounded insertion v1 DONE。** 原 Classic 嵌套菜单、typed
API、native `TocDialog`、真实 headings、Undo/Redo、dirty、save/reopen、readonly、stale/duplicate、helper
restart 与 DPR1/2 已闭合普通用户路径；高级 index 管理延期。

**刚完成 Feature：Formula Object bounded insertion v1 DONE。** 原 Insert > Object 入口、typed API、native
Math object、Undo/Redo、dirty、save/reopen、readonly、stale/helper 与 active-editor Close/shutdown 安全边界
已闭合；完整 OLE/Math editor 延期。固定 Reviewer 同意 Formula 假阴性回执只能按该命令已验证的 exact
history/ODF contract 处理，也将 Escape + 两次 unipoll 限定为 pinned-runtime stabilization，不可泛化到
其它 OLE editor。随后 Writer heading outline/Navigator 的官方/native contract preflight 证明当前 public
LOK 既不暴露 live unsaved heading catalogue，也不能通过 `.uno:JumpToMark` 的 `name|outline` 形式稳定导航，
因此该 Feature 已进入 PARKED；不能用保存后的 ODT 解析、重复 heading 名或 VCL-only Navigator panel
冒充真实工作流。随后 Page Style / orientation preflight 证明 pinned LOK 的 public
`.uno:ToggleOrientation` 会在第一个 writable 调用中于 `doc_postUnoCommand()` 崩溃；官方 Classic
`.uno:PageDialog` 仍没有可由 Qt 安全承载的 public action/state transport，因此该 Feature 也进入 PARKED。
Split Cells 已以 source `87756ba` 闭合普通三模式 typed v1；Table Borders 已以
source `0e8b81a` 闭合官方八种普通单 cell 预设；Table Cell Background 已以 source `8350f1e`
闭合官方 palette/No Fill 与原 Classic Table Properties 入口。下一最高价值 READY 是 cell vertical
alignment native contract preflight；已知 Merge Undo 格式丢失继续 PARKED，不用 UI 或猜测参数绕过
该数据正确性边界。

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

**上一 Milestone（PARTIAL / PARKED）：Comments and revision become genuinely usable。**

**Current Product Batch：comment and revision visibility and management。**

**刚完成 Feature：bounded single-redline navigation and decision v1 DONE。** 应用从原生
`AcceptTrackedChanges` catalogue 获得有界 revision identity/geometry，使用 current epoch、catalogue
generation 与 ticket 导航；Accept/Reject 只发送官方 `uint32` 参数。成功要求目标从权威 catalogue 消失、
其它 revision 不变、Undo 精确 `+1` 与 matching Remove 或 exact receipt 边界；假阴性 receipt 不替代这些
证据。原 `Edit > Track Changes` 与 Sidebar、mouse/keyboard/focus/Accessible、readonly、stale、Undo/Redo、
dirty、save/reopen、helper crash/restart 均已验证。Record toggle 初始 checked 不可观察，完整 Review 仍未完成。

**刚完成 Feature：bounded Accept All / Reject All tracked changes v1 DONE。** 官方两条命令无
参数，不从 UI selection 或行号猜目标。Session 和 helper 分别重验 epoch、catalogue generation、
native writable 与 non-empty authoritative catalogue；成功还必须有 exact success receipt、catalogue
清空、Undo 精确 `+1` 且 Redo 清零。两条原 Classic 菜单入口与 Sidebar 批量按钮已连接；
Undo/Redo、dirty、save/reopen、readonly、stale generation、helper crash/restart 及 ODF 正反 oracle
均以两个真实 revision 验证。

**前一 Feature：bounded single-comment deletion v1 DONE。** 在既有 catalogue/navigation 之上，typed
删除以 current identity/generation/epoch 和 native writable 状态为边界；原 Edit 菜单与 Sidebar、
mouse/Return、focus/Accessible、readonly、stale、Undo/Redo、save/reopen、helper crash/restart 均已验证。
编辑/reply/resolve/thread 与气泡视觉继续延期。

前一 Feature：bounded Comment catalogue/list/navigation v1 DONE。打开既有批注文档时从
`getPostIts` 获得有界原生 catalogue，COMMENT callback 后重取权威列表；Qt Classic Comments sidebar
显示 inert plain text、作者、日期与 resolved 标记。导航使用 epoch-local id、catalogue generation、ticket、
原生 comment geometry 和内部 mouse action，覆盖 stale/late、只读、helper disconnect/restart、dirty/history
不变以及 mouse/Space/focus/Accessible。该历史 Feature 本身不代表气泡视觉、编辑/删除/reply/resolve；
后续 Track Changes v1 的独立边界见上文及 parity。

Comment edit/reply native contract preflight 已完成并进入 **PARKED**。固定源码已确认两条命令的
`Id/Text/Html` 参数和 annotation-window 依赖；真实 runtime 中 Reply 在 tiled / non-tiled、valid id、
正文/锚点点击与 active/no-argument 下均无操作。Edit 可按 valid id 修改、置 dirty、增加 `UndoCount`
并保存重开，但 `.uno:Undo` 与 Ctrl+Z 原生回退均无法撤销，`.uno:Undo` state 仍为 disabled；同文编辑
还会新增 history。更严重的是原生 `LoadReadonly=true` fixture 报告 readonly 后，raw EditAnnotation 仍
可修改正文和 history。应用层可以拒绝 readonly，却不能安全补造原生 Undo/Redo，因此不暴露伪完整 UI。
证据：`.local/comment-edit-reply-preflight-2026-10-15/verification.json`（SHA256
`b4e0456c2b8e2f5d37cf8b6d670c14e8cb9c29034913738ef8da6193db90823f`）。

**最近完成的 Milestone：Page structure entry becomes genuinely usable（bounded machine v1）。**

**已完成 Product Batch：common page fields and structure entry。** Page Number、Page Count 与 Fixed Date
三个普通字段入口已形成真实用户工作流；完整 Page Structure 仍为 **PARTIAL**，Header/Footer 与其它字段
只按各自 native contract 继续 PARKED 或后续重新调度。

Header/Footer native contract preflight 已完成并进入 **PARKED**。固定 SDI 和 upstream tiled-rendering
测试证明 `PageStyle:string` + `On:boolean`，真实 runtime 也可观察 per-style state、dirty、每次 mutation
一条 Undo、native readonly 拒绝，以及 Header/Footer ODF 保存重开；但两份独立受控文档中，Undo 后
`RedoCount=0`、`.uno:Redo=disabled`，Redo 无法恢复结构，首次启用的 Undo 也不回到 clean。应用层不能
为 page-style mutation 补造安全 history，因此不暴露伪完整入口。证据：
`.local/header-footer-preflight-2026-10-15/verification.json`（SHA256
`0b5bbebd5527c2e35e915b2c37e67f79d6a55cb66123821d380625a3f679ba2a`）。

**刚完成 Feature：automatic Page Number field v1 DONE。** 原 Classic `Insert > Field > Page Number` 与
Standard `Field` dropdown 使用同一 registry command；其它 popup 条目保持可见 disabled fixture。功能只在
native enabled 的 writable exact text context 执行，保存重开仍是动态当前页字段，不等同于 Page Number
Wizard、Header/Footer 或完整 page style。

**刚完成 Feature：automatic Page Count field v1 DONE。** 原 Classic `Insert > Field > Page Count` 与
Standard `Field` dropdown 使用同一 registry command；功能只在 native enabled 的 writable exact text context
执行，保存重开仍是动态文档页数，不等同于 Page Count In Range 或其它 fields。

**刚完成 Feature：automatic fixed Date field v1 DONE。** 原 Classic `Insert > Field > Date (fixed)` 与
Standard `Field` dropdown 使用同一 registry command；功能只在 native enabled 的 writable exact text context
执行，保存重开保留插入时的日期值。显示文本由 LibreOffice/locale 决定，应用不猜日期格式；该 Feature
不等同于 variable Date、Time 或完整 Field 管理。

Variable Date native contract preflight 已完成并进入 **PARKED**。官方 25.8.3.2 定义无参数
`.uno:InsertDateFieldVar` 并由同一 handler 使用 Date subtype 1；但 pinned LOK 在有效正文光标不发布 state，
command values 为空。受控直发 receipt 为 `success=false/wasModified=false`，正文、dirty、Undo/Redo 与保存后
`content.xml` 全部不变，readonly 同样无修改。证据：
`.local/variable-date-field-preflight-2026-10-15/verification.json`（SHA256
`31fa33206107e1877898c5ff93f47eb167c1d26e999940c543cba4742100fcc0`）。

Fixed Time native contract preflight 已完成并进入 **PARKED**。官方 popup、label、SDI 与 handler 证明
`.uno:InsertTimeField` 是无参数的固定时间字段命令；但 pinned LOK 在有效正文光标不发布 state，直接
dispatch 返回 `success=false/wasModified=false`。正文、dirty、Undo/Redo 均不变，保存后的 `content.xml`
与 baseline SHA256 完全一致且没有 `text:time`；native readonly 文档也保持无修改。证据：
`.local/fixed-time-field-preflight-2026-10-15/verification.json`（SHA256
`9f4cfdad399c96235a0d54e8973cfecec3e56e4d898f0ba60b11e4e0f42dff46`）。

Page Count In Range native contract preflight 已完成并进入 **PARKED**。固定源码证明命令无参数并映射到
当前 section 的 `DS_PAGE_RANGE`，但 pinned LOK 在有效正文光标不发布该命令 state；直接 dispatch 返回
`success=false`，正文、dirty、history 与保存后的 `content.xml` 均不变。首个等待 state 的探针 deadline 后
在 Core document teardown 崩溃，backtrace 作为独立负证据保留，不能误写成命令执行崩溃。证据：
`.local/page-count-in-range-field-preflight-2026-10-15/verification.json`（SHA256
`33e924aae9a7277c8a1b378927b8c6d3d386cc62da1802bdb0532f8808f0d121`）。

**最近完成的 Milestone：Search and replacement become genuinely usable（bounded machine v1）。**

**已完成 Product Batch：literal search and bounded replacement。** Literal Find、current-match Replace 与
Replace All 已形成普通用户闭环；完整高级 Search/Replace、Classic 和 Writer 继续 **PARTIAL**。regex、
diacritics、保护/复杂上下文作为 Advanced / DEFERRED，不用 90→95 阻塞下一项 0→70 用户能力。

**刚完成 Feature：bounded current-match literal Replace v1 DONE。** 原 findbar Find and Replace 入口、真实
typed API、native result/history/state、安全 failure fence 与保存重开均已闭合；Core 最后一项替换返回
`success=false` 的真实语义以 `SEARCH_NOT_FOUND + changed paragraph + exactly one Undo` 证明，不把回执名称
直接当成功或失败。

**刚完成 Feature：bounded literal Replace All v1 DONE。** 固定官方源码确认 Command=3；受控多匹配文档
确认 bool receipt、单一 Undo、Undo/Redo、dirty、save/reopen 与 no-match。实现不虚构 LOK 未提供的替换计数；
原 Classic 入口在普通可写文本上下文可用，readonly 与 raw UNO 均由双层防线拒绝。

**上一 Active Milestone：Core character formatting becomes genuinely usable（bounded common v1 / complete PARTIAL）。**

**已完成 Product Batch：standard character color and highlighting。** Font Color bounded v1
已闭合真实 standard-palette 工作流；Automatic/custom color management 仍 PARTIAL。Character Highlighting
预检证明 state 可观察，但 pinned LOK 的官方 typed mutation 及三个有界兼容变体在 uniform/mixed selection
均无修改、history 或 dirty，已进入 PARKED；不能把 Font Color 参数、静态 palette 或 fixture 冒充真实功能。

**已完成 Product Batch：common text case transformations（bounded v1）。** 官方
`.uno:ChangeCaseToUpper` / `.uno:ChangeCaseToLower` 已形成真实 selection/current-word、Undo/Redo、dirty、
save/reopen、readonly、stale/late、helper restart 与原 Format > Text 入口闭环。Cycle/Sentence/Title/Toggle
以及 Asian-width/kana 变换仍为独立 Advanced；不以相邻命令数量把普通 v1 无限延长。
Review visibility and management Product Batch 已完成 machine v1，edit/reply/resolve/recording blocker 继续
PARKED，不回到其 90→95 边界阻塞本批次。

## 最新 Feature 验证摘要

UPPERCASE / lowercase 产品提交 `13c6b28`：

- 固定 25.8.3.2 SDI/handler source 与 manifest-pinned runtime 确认两条命令均无参数；native 不发布
  可用 state callback，因此 Registry 只依赖 current epoch/context、A11y text identity 与权威 readonly。
- selected mixed English/中文与 collapsed current word、raw/stale/duplicate guards、Undo/Redo、dirty、
  save/reopen、readonly、helper kill/restart、ODF 正文/粗体/斜体/超链接 oracle 均通过；Core 对已是目标
  case 的 word 会返回成功、置 modified 且不增加 Undo，应用保守保留 dirty，不伪造 no-op clean。
- targeted Writer **4/4**、实际 Classic QML **3/3**、Shared Core Smoke **11/11**；exact-source 私有
  KWin/DBus/Fcitx CTest **18/18**（943.64s）。完整 DPR1 **113/113**、576 captures；DPR2 broad
  **112/113** 只复现已 PARKED 的 Save As picker，排除该单函数后其余 **112/112**、565 captures；
  两档 report 均零 QML warning。先前共享桌面 focus/Fcitx 17/18 与错误 primary fixture 的导航失败均保留为
  negative evidence。菜单、upper、lower、readonly 代表 PNG 已实际检查无裁剪/溢出。

Font Color 产品提交 `9870db7`，测试后继 `5b21398`，exact 验证 HEAD `bbaca59`：

- 固定 25.8.3.2 Writer/SVX 源码与真实 runtime 共同确认 `.uno:Color` 的 `Color:long` RGB 参数和十进制
  native state；应用只接受精确 `#RRGGBB`，标准颜色来自同版本 `standard.soc`，不从 UI 猜 selection。
- uniform cursor/selection、mixed、typed dispatch、Undo/Redo、dirty、save/reopen、readonly、stale/late、
  helper crash/restart 与真实 ODF color oracle 通过。Core receipt 可能在实际 mutation 后返回 false，成功判断
  以 native state/history/ODF 为准；Undo 后 Core ModifiedStatus 假阴性由应用 fail-safe dirty unknown 保护。
- Classic 原 Formatting slot 的 mouse/keyboard/focus/Accessible 和浅色/深色/密度/DPR2 受影响组合通过。
  exact 私有 KWin/DBus/Fcitx CTest **18/18**，Writer Formatting **83/83**；DPR2 affected **9/9**、
  132 captures、零 QML warning。完整 DPR1 **112/112**；DPR2 broad 只复现已知 picker，受控排除后
  **111/111**。未宣称 Automatic/custom picker 或高级 color management 完成。

Character Highlighting native preflight（应用源码仍为 `bbaca59`，探针基于 current `4d10d41` 文档状态）：

- 固定 25.8.3.2 SDI/Writer/SVX/LOK source 证明官方桌面属性为 `CharBackColor.Color:long`；同 runtime
  callback 在 LO-reserialized fixture 上发布 yellow `16776960`、cyan `65535`、mixed `-1`，uniform
  full selection 保持 yellow，排除了“仅因 mixed selection 无操作”的假设。
- official nested property、直接 slot member、通用 `Color` member 和 deprecated `.uno:BackColor` 在
  uniform/mixed writable selection 均 `success=false` 且没有 dirty/history/ODF 变化；readonly 同样不变。
  因此 Feature **NOT IMPLEMENTED / PARKED**，不新增 Registry 或假 color picker。
- ignored `.local/char-back-color-preflight-2026-10-15/verification.json` SHA256
  `e7d504e4770fcf0631e8dac87aa49c356ed24b52fb955ebac9c5ff1f0cad5b9c` 索引 source、state、六次
  mutation、ODF oracle 与错误 system-header/404/standalone-soffice/teardown 负证据。应用 build/CTest/GUI
  本 Task **NOT RUN**，因为没有应用源码修改。
- Human 指定的固定 Reviewer 对话已完成本 Product Batch 的有限文字复核：P1 支持 Font Color bounded v1
  的限定机器结论，P1 支持将 tested pinned LOK 下的 Character Highlighting 保持 PARKED 并停止盲猜参数，
  P2 支持进入 uppercase/lowercase 预检。Reviewer 未运行本地测试、未收到新截图，视觉复核 **NOT RUN**；
  ignored `reviewer-summary.json` SHA256
  `d446287fcbf49c8ecc0f66624601bf2c95428a84da1ff43f289583d015fd41b4` 保留通信与边界摘要。

Show Track Changes 产品提交 `686e163`：

- 固定 25.8.3.2 SDI/handler/state 源码与真实 runtime 共同确认 boolean 参数、readonly 可用性及
  native checked state；应用通过 typed epoch/ticket API 调用，不开放 raw JSON。
- writable/readonly 中均验证真实 tile 显示差异、catalogue/history/dirty 不变、save/reopen、stale epoch、
  pending 串行化、helper kill/restart；Core 不发 tile invalidation 时仅在 native state 与不变量确认后强制
  全量 repaint。原 Classic 菜单的 keyboard/mouse/focus/Accessible checked 路径通过。
- 完整 CTest **18/18**（1270.42s）；exact `542ddb5` DPR1 **111/111**、569 captures；DPR2 broad
  先保留既有 Save As picker 失败，排除该项的运行又暴露 Bookmark toolbar settle 偶发断言，未用重试掩盖。
  test-only `13391fe` 增加 bounded contentX settle 后受影响 DPR2 **3/3**，没有降低最终可见性断言；两档
  report 均零 QML warning。ignored 证据位于 `.local/tracked-visibility-feature-2026-10-15/`。直接 LOK
  probe 在写完有效结果后因不受支持的 teardown
  顺序触发 Core close crash，该负证据保留；产品 helper 的受控 lifecycle 与 crash/restart 路径已通过。

Accept / Reject and Move to Next 产品提交 `a0a03ee`，deadline checkpoint `84ffbd4`：

- 固定 25.8.3.2 SDI 与 Writer handler、四组 first/last native probe 共同确认同名 `uint32` 参数；无参数
  调用 disabled/no-op。实现只接受当前 native selection 的 exact id，决定后重取 catalogue，验证 peer
  revision 未改变、Undo 精确 `+1`、next id 与 selection geometry 一致；单一 revision 明确返回 no-next。
- targeted native/UI 及相邻单条/批量 regression 全部通过；exact harness 的 formatting **PASS 499.89s**。
  完整 CTest **17/18** 只保留已知 Save As picker；其余当前 Design Lab **109/109**、555 captures、零
  QML warning；DPR2 当前矩阵同为 **109/109**、555 captures，新场景另有 **4/4**。deadline 从 480 调到 600 秒，没有改变 coverage、断言或 skip。
- 不包括保护/复杂 revision、过滤/多作者管理、recording initial state 或完整 Manage dialog；完整
  Review/Classic/Writer 继续 PARTIAL。

Accept All / Reject All tracked changes 产品提交 `61bf57e`：

- 官方 25.8.3.2 SDI 与 upstream tiled-rendering test 确认两条命令无参数；实测 runtime 中
  两条都清空两个 revision、产生一条 Undo，Accept 保留插入文本而 Reject 恢复原文。
- targeted redline native/single-regression **8/8**，bulk UI **4/4**；完整 CTest **18/18**。
  DPR1 **108/108**；DPR2 排除已登记 Save As picker 后 **107/107**，552 captures、零 QML warning。
- 不包括保护/复杂 revision、过滤/多作者管理、recording initial state 或完整 Manage dialog；
  完整 Review/Classic/Writer 继续 PARTIAL。

Classic native page/word status 产品提交 `dd3c476`：

- 官方 Writer statusbar 顺序、真实 localized state 与 selected word count 由 Core 所有；应用不从缓存或选区文本
  推算值。状态随 document epoch 隔离并在关闭时清空，异常/超长 payload fail closed。
- targeted Logic/QML 各 **3/3**；exact-source 私有 DBus/virtual KWin/Fcitx CTest **18/18**（851.80s）；
  完整 DPR1 与 DPR2 各 **106/106**、各 558 captures、零 QML warning。DPR2 实图已检查无状态栏裁剪。
- 该 Feature 只闭合官方页码/字数两个状态项；其它 statusbar controls、完整 Classic 与 Writer 继续 PARTIAL。

Literal Replace All 产品提交 `cf7197e`，测试 harness 后继 `b22fdb7`：

- 固定官方 SearchItem contract 对 Replace All 只发送 `Command=3`；DocumentSession 与 worker 分别核对
  epoch/context、native A11y identity、readonly/writable state 和 history，不从 UI 字段猜测 native context。
- Core 成功只给 bool receipt；成功还必须精确增加一条 Undo 并清空 Redo，无匹配必须保持 history 与段落
  snapshot 不变。异常 transport/result 保守保留 dirty unknown，helper crash 后必须恢复。
- runtime 为 manifest 约束的 LibreOffice 25.8.3.2，revision
  `f48bd21eb74b0791477f054da186b072e103d642`。regex/diacritics、保护/复杂 selection 均未被本 Feature
  宣称完成；raw readonly mutation 是保留的 Core 负证据。

这次 high-risk 强门禁是共享 protocol/session/helper 改动所需，不是普通 Feature 的新默认。

## 严重度、阻塞与延期

**P0/P1：已发布产品路径无已知未闭合项；下列 native P1 证据阻止对应未实现入口接入。**

| 状态 | 项目 | 原因 / Resume when |
| --- | --- | --- |
| PARKED / HUMAN | Qt Quick Save As picker post-Ready 预选失效 | public Qt Quick contract 下无法可靠校正；Human 授权生产 Widgets/QApplication adapter 或 Qt 提供受支持 contract 时恢复 |
| PARKED / P1 native history | Update Selected Field | 官方 handler 依赖 cursor field；public LOK 不发布 current-field identity/state，真实双 reference preflight 的一次 Undo 未恢复当前可见 field。获得稳定 identity 及 exact update→Undo→Redo/dirty/save 契约后恢复；raw session/helper dispatch 已 fail closed |
| PARKED / P3 repository health | Wayland clipboard roundtrip | `commandsAndClipboard` 在当前 source 和未包含本批改动的 `4b03871` 基线均无法读回 Ctrl+C 文本；在可控 Wayland clipboard owner/compositor 环境复现并定位后恢复，不误归因 Table Borders |
| PARKED | Table Merge Undo 丢失合并前格式 | native Core 行为负例，当前 batch 无安全局部补偿；上游契约或独立高价值修复窗口出现时恢复 |
| PARKED / P1 native history | Current-cell Table Formula | `.uno:InsertFormula` 参数与真实 mutation/save 已固定，但原空单元格一次 Undo 会移除 `table:formula` 后把计算结果保留为普通文字；public LOK 无当前公式值或替代原子 setter。manifest-bound Core 修复 `SwUndoTableNumFormat` 空文本恢复并通过 set→Undo→Redo/dirty/save，或提供正确 history 的 public API 后恢复；不以 sentinel、额外 Undo 或应用层清空补偿 |
| PARKED | Optimal/Minimal Table Row Height / Column Width typed mutation | 固定 25.8.3.2 源码确认官方无参数命令；pinned public LOK 在 current cell 和 native cell/row/column/table selection 下均无 state、无成功回执、无 history/dirty/ODF mutation；获得支持实际 mutation、readonly、history 与 save/reopen 的 public LOK path 时恢复 |
| PARKED / P1 | Table Number Format | Currency/Percent/Decimal 首次 mutation 与 Undo 正常，但 native Redo 不恢复 ODF number style；raw command 可越过 LoadReadonly；public LOK 修复 exact Redo/readonly/history 契约后恢复 |
| PARKED / P1 | Protect / Unprotect Cells | Protect 完整 history 正常；Unprotect 首次 mutation 与 Undo 正常，但 native Redo 后 cell 仍 protected，ModifiedStatus 也不反映 mutation；public LOK 修复 exact protection history/dirty 契约后恢复 |
| PARKED / P1 | Row Split / Header Rows Repeat | 两个 toggle 首次 ODF mutation 与 Undo 正常，但 native Redo 均不恢复属性，raw command 还会修改 readonly；public LOK 修复 exact history/readonly 契约后恢复 |
| PARKED | Image anchor state | runtime command-values 没有可用状态契约；获得可靠 native state contract 时恢复 |
| PARKED | Ordinary paragraph indent / spacing current state | `LRSpace.*` / `ULSpacing.*` mutation、Undo/Redo 与 ODF 已验证；public LOK 只发布一次陈旧 LR 零值、没有 UL state，两个 command-values 为空。获得可刷新 uniform/mixed current-state query，或 Human 明确接受 set-only UI 时恢复 |
| PARKED / P3 | 完整 DPR1/2 并行 | 两次完整并发与一次串行 fallback 暴露间歇 `DelegateModel::cancel` warning；先定位该 warning 并取得可重复零 warning 证据再恢复，不阻塞串行强门禁或产品开发 |
| PARKED / P0 native crash | Image Crop mode teardown | pinned 25.8.3.2 进入 crop mode 后销毁文档即使发送 Escape 仍 3/3 SIGSEGV；public LOK 能确定退出 crop mode 且 teardown 不崩溃后恢复，当前入口保持禁用 |
| PARKED | Rich Text Content Control / Chart / Frame / Text Box native insertion | 受控 preflight 分别得到 stable disabled/no-op、无 mutation 或未拥有的 interactive lifecycle；获得可验证 state、真实 mutation、history/readonly/save 与安全 teardown contract 后逐项恢复，不能强制 dispatch 或伪造 UI |
| DEFERRED P3 | Bookmark duplicate error 同时出现在 dialog 与全局 banner | 不影响操作和数据；相关 dialog UX batch 再处理 |
| PARKED | Comment resolve native contract | 真实探针证明 `.uno:ResolveComment` 依赖原生 annotation window context；获得可由 Qt/LOK 稳定建立的 target context 时恢复 |
| PARKED | Track recording toggle | 开启后状态可观察，但 initial checked state 不可观察；获得可靠初始 state contract 时恢复 |
| PARKED | Comment edit/reply native contract | Reply 无法建立 annotation-window target；Edit 的 raw mutation 无可用 document Undo/Redo 且会越过 native readonly；获得支持稳定 target、Undo/Redo 与 readonly 的 LOK contract 时恢复 |
| PARKED | Writer Header/Footer native contract | typed state、readonly、持久化可用，但 Undo 后无 Redo 且 clean boundary 错误；获得可靠 document history contract 时恢复 |
| PARKED | Automatic Page Count In Range field native contract | 固定源码定义无参数 current-section page count；pinned LOK 不发布 state，直接 dispatch `success=false` 且无 mutation；LOK 暴露可靠 state/dispatch/history/readonly contract 时恢复 |
| PARKED | Automatic variable Date field native contract | 固定源码定义无参数动态日期 subtype；pinned LOK 不发布 state，直接 dispatch `success=false` 且无 mutation；LOK 暴露可靠 state/dispatch/history/readonly contract 时恢复 |
| PARKED | Automatic fixed Time field native contract | 固定源码定义无参数固定时间字段；pinned LOK 不发布 state，直接 dispatch `success=false` 且正文/history/content.xml 不变；LOK 暴露可靠 state/dispatch/history/readonly contract 时恢复 |
| PARKED | Character Highlighting typed mutation | `.uno:CharBackColor` state 在 uniform/mixed selection 可观察，但官方 `CharBackColor.Color:long` 及三个兼容变体均无 mutation/dirty/history/ODF 变化；pinned/upstream LOK 暴露可复现 typed dispatch、Undo/Redo、readonly 与 save/reopen contract 时恢复 |
| PARKED | Writer Print typed dispatch | 官方 `PrintOptions` 参数与 25.8.3.2 handler 已固定；两个受控 90 秒 LOK 调用均超时且无输出文件/打印队列任务；获得可重复完成回执的虚拟打印机或可靠 LOK file-print contract 时恢复 |
| PARKED / HIGH document lifecycle | Writer Reload | official API path skips the dirty prompt and replaces the object shell; raw pinned-LOK dispatch wedges the dirty session, while a second same-URL load reuses cached content. Resume when public LOK exposes acknowledged document replacement, identity/dirty ownership, failure rollback and stale-result semantics; raw UNO and `open()` reuse remain prohibited |
| PARKED | Writer Repeat last action | official state requires a real RepeatTarget, repeat count and CanRepeat; pinned LOK emits no `.uno:Repeat` state, while raw Repeat can mutate and still return `success=false`. Resume when public LOK exposes refreshable target-specific availability and independently confirmable mutation/history/readonly; raw dispatch is blocked at session and worker |
| PARKED | Writer heading outline / Navigator | 固定源码与 pinned runtime 证明 public LOK 不支持实时 heading catalogue；`.uno:JumpToMark` 对两个真实 `name|outline` 目标均 `success=false` 且 caret/geometry 不移动。获得包含 text/level/stable identity 的 live catalogue 与可独立确认 caret/geometry 的稳定 native navigation contract 时恢复 |
| PARKED / P0 native crash | Writer Page Style / orientation | 官方 Classic 入口是 `.uno:PageDialog`；pinned LOK 专用 `.uno:ToggleOrientation` 在第一个 writable 调用中于 `doc_postUnoCommand()` SIGSEGV，尚未到 Undo/readonly/save 阶段。pinned/upstream public LOK 不再在 tiled/headless Writer context 崩溃，并提供可验证 writable/readonly/history/save 契约，或出现受支持的 bounded PageDialog action transport 时恢复 |
| DEFERRED P2 | Continue Numbering 精确 previous-list availability | Core 未发布 previous-list callback，单一列表中 Continue 也会增加 history；v1 只在 observed current list context 启用。获得权威 prior-list identity/availability state 时恢复精度工作 |
| DEFERRED P2 | New Writer Undo-all dirty 精度 | Core clean 后仍有 application unconfirmed edits，v1 保守保持 dirty-state unknown；只有能区分当前 epoch 已确认/未确认编辑且不漏报的共享 dirty contract 才恢复 |
| DEFERRED | Advanced Search options | bounded literal Find/current Replace/Replace All/Find All v1 已闭合；regex、diacritics、保护/复杂选区在收益高于新 0→70 能力时独立预检 |
| DEFERRED | Comment profile author identity、气泡样式、编辑/reply/线程、跨段/保护/复杂选区 | insertion/catalogue/navigation/delete v1 已闭合；按用户价值拆分后续管理能力 |
| DEFERRED | Bookmark rename/protection、Reference target browser/其它格式与 note 手动 anchor/font | Bookmark live catalogue/Go To/Delete bounded management v1 已闭合；public LOK 未暴露 bookmark protection state，rename/protection 和其余引用能力在收益超过新的 0→70 工作时重新预检 |
| DEFERRED P2 | Bookmark Delete same-content catalogue refresh | 理论上相同内容的 catalogue refresh 仍可推进 generation，使安全的 pre-dispatch/no-op 保守地进入 recovery quarantine；未复现数据丢失或错删，获得常见路径实证后再考虑扩展协议 |
| PARKED | Hyperlink removal native context identity | public LOK 没有稳定的 current-hyperlink context identity；获得可在 dispatch 前后独立证明精确 target 的 public contract 后恢复，不从可见文字或 URL 猜测 |
| DEFERRED | Hyperlink edit、非 http(s)、文档内 target、跨段/保护/复杂选区 | bounded web-link v1 已闭合；对应用户能力重新进入调度时预检 |
| DEFERRED | Nested/protected/complex table selection | 单层普通路径 v1 已闭合；出现 P1 用户证据时提升 |
| DEFERRED P2 | Table cell background current-color state | direct mutation state 可观察，但 Redo/reopen 后 pinned LOK 回报 `-1` 且 command-values 为空；获得可复现 selection/current-color state 后再增加 checked/current-color UI，当前 action-only v1 不受阻 |
| DEFERRED P2 | Table cell vertical-alignment current state | pinned LOK 对三条 CellVert 命令不发布 state callback，command-values 为空；获得可复现当前 cell/mixed selection state 后再增加 checked group，当前 action-only v1 不受阻 |
| DEFERRED | Full Special Character map | bounded typed Unicode/font insertion v1 已闭合；搜索、分类、recent/favorites、glyph fallback 与复杂/保护选区在收益高于新的 0→70 能力时恢复 |
| DEFERRED | Full Table of Contents / index management | default protected TOC insertion v1 已闭合；高级类型/选项、编辑、更新、删除及复杂/保护上下文在收益高于新的 0→70 能力时恢复 |

## 验证预算与吞吐观察

普通 Task 使用 targeted；普通 Feature 使用完整相关 suite + Shared Core Smoke；约 2–4 个相关能力构成
Product Batch 后统一做相关强门禁；保存/identity/lifecycle/helper/IPC/shared input/state/render/QML、安全、
crash/hang 仍立即升级 HIGH-RISK。P2/P3 默认 DEFERRED，不因此重复完整矩阵。

已完成的 page structure batch 新增 Automatic Page Number、Page Count 与 Fixed Date Field v1。Fixed Date 的共享
session/helper/QML 改动支付 strong gate：首轮 18-suite 的 16 项通过，两项只因旧 deadline 超时；提高 deadline
后相关 suite **3/3**，DPR1 **101/101**，DPR2 **100/101** 中唯一失败为已知 PARKED Save As。此前
notes/references batch 的 Footnote、Endnote、Bookmark、Hyperlink、
bookmark page-number Reference 五项用户能力保持已验证。Bookmark/Hyperlink/Reference 因共享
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

战略复盘：Comments 已闭合插入、真实 catalogue/list/navigation 与单条删除；Track Changes 已闭合
现有修订的 catalogue/navigation/单条 Accept/Reject、Undo/Redo 与保存重开。edit/reply/resolve 和 Track
recording 现均有精确 upstream/native blocker，继续深挖会把 90→95 的不安全补偿置于新能力 0→70 之前，
因此该 Milestone 保持 PARTIAL / PARKED，并切换到 page fields / structure。Header/Footer 也已证明受
native Redo/clean boundary 阻塞，不为追求 UI 表面完成补造 history。Page Number、Page Count 与 Fixed Date
Field 已完成普通 v1；Page Count In Range、Variable Date 与 Fixed Time 均因当前 LOK state/dispatch 缺失进入
PARKED。三个真实字段已满足 bounded entry v1，继续按 popup 顺序探测 Title/Author/Subject 的 90→95 收益
低于新用户能力 0→70，因此切换到 Search and Replace。Literal Find、current-match Replace 与 Replace All
bounded v1 已闭合，普通搜索替换工作流达到本 Milestone 的 machine v1 退出条件。继续 regex/diacritics/
复杂上下文的 90→95 收益低于新能力。当前三个产品瓶颈是拼写/语言工具完全未接通、header/footer
upstream history、comment management upstream contract；完整 Classic Human 视觉验收是独立门禁。
Human 指定的 normative contract / strong-gate wall-clock maintenance 已完成；Comments blocker 复核和
Spelling preflight 均提供了新负证据，不能通过 UI 补造完整功能。Classic 状态栏原生 page/word state 已成为
可验证的独立 v1。当前 Comments/Revision 中 Accept All / Reject All、Accept/Reject and Move to Next 与
Show Track Changes 均已完成 bounded v1；Review Product Batch 已达到 machine v1 退出条件。新的
character-formatting batch 已经通过 Font Color 增加真实用户能力；Character Highlighting preflight 也以
uniform/mixed native evidence 证明 pinned LOK mutation contract 不可用并进入 PARKED，不能继续盲猜参数。
该 Product Batch 已按 cadence 使用 Human 指定的固定 Reviewer 完成有限文字复核；Reviewer 支持 Codex
封存判断“Font Color bounded v1 DONE，Highlighting PARKED，不扩大为完整颜色功能”，但未运行测试且
视觉复核 NOT RUN。UPPERCASE / lowercase bounded v1 已闭合 common text-case Product Batch；Advanced
text case 的 90→95 低于文档生命周期和内容插入 0→70。New / Close Product Batch 现以 `5f7d1e6` 和
exact HIGH gate 闭合，固定 Reviewer 有界文字复核 PASS、视觉 NOT RUN。Special Character source
`7ae835e`、default TOC source `dfb2b70` 与 Formula Object source `01ec7e1` 已分别闭合 bounded v1；
Formula 同时修复了 active native editor 的共享 Close/shutdown P1 生命周期缺陷。继续补完整 Character Map、
高级 index 或完整 OLE 的 90→95 收益低于新能力 0→70。该 Product Batch 已达到三个 substantial Features；
fixed Reviewer 文字/源码复核支持限定 PASS，未发现 P0/P1，并明确视觉 **NOT RUN**。Writer heading
outline/Navigator preflight 已以 fixed source 与真实 runtime 证明 live catalogue 和 stable navigation 两项必要
contract 均缺失，已 PARKED，不写 ODT parser 或 VCL fixture 伪实现。Page Style / orientation preflight
也已确认 public LOK 专用入口在第一个 writable 调用中崩溃，不能接入产品。列表连续性现以 source
`2e3babb` 闭合 No List / Restart / Continue 的 bounded machine v1；精确 previous-list availability 留作
DEFERRED P2。LanguageStatus 现以 source `c6bd896` 闭合原生 uniform/mixed state、三种 common language、
Current/Paragraph/Default、history/dirty/save/readonly/helper 与原 Classic UI 的 bounded machine v1；完整
locale catalogue、None、词典/拼写/断词继续 PARTIAL/PARKED，不能用静态 catalogue 或 native dialog fixture
补造能力。

Split Cells 已以 source `87756ba` 完成普通用户 v1；Table Borders 已以 source `0e8b81a` 闭合
八种普通单 cell 预设；Table Cell Background 已以 source `8350f1e` 闭合官方 palette/No Fill；Cell
Vertical Alignment 又以 source `98c9ad6` 闭合 Top/Center/Bottom、真实 history/save/readonly/helper 与原
Classic Table Properties 入口。当前 cell/mixed state 等 90→95 边界均已延期。bounded same-machine
Classic visual-reference preflight 是 Human 插入的 maintenance；随后 Optimal/Minimal sizing、Number Format、
Protect/Unprotect 与 Row Split/Header Repeat 均取得可复现 native blocker。继续深挖同一 table property 家族的
收益低于新 workstream 0→70，因此 Table formatting bounded machine v1 在 current-cell Properties batch 后
退出，切换到 **Writer style management**；paragraph style select/update/new/delete 与真实 Styles sidebar
bounded v1 已闭合，Edit Style 因 public action transport 缺失进入 PARKED。Formatting Marks 又以
source `91b05ba` 闭合真实 view-state；当前转向更高价值的 ordinary paragraph layout typed contract，
避免在相邻 view toggle 上形成 easy-task bias。Paragraph layout preflight 已因 current/mixed state 缺失
PARKED，common clipboard bounded v1 已闭合；`.uno:FormatPaintbrush` one-shot formatting transfer v1 与
`.uno:InsertDoc` bounded ODT import v1 也已闭合，`.uno:SpellOnline` preflight 已按上方进入 runtime-profile
lifecycle PARKED。current TOC update/edit-title/removal bounded v1 现已闭合，default insertion 与当前目录管理形成
bounded machine v1。Named ordinary Section 以 source `4d05f4f` 闭合插入，以产品 source `7fc315c` / exact validation
source `36756e0` 闭合 exact-one rename，并以产品 source
`9226859302963032c8e76253fbfd037e8c557539` / test sync `aa6b98d` 闭合 exact-one removal 的 native dialog
identity、wrapper-only mutation、format-preserving ODF oracle、history/dirty/save/readonly/helper/quarantine 和
原 Classic 入口。完整 multi-target/Options/linked/protected/hidden/conditional/column section management
保持 PARTIAL/DEFERRED。Bookmark live catalogue/Go To/Delete 现以应用 source `6b8d7c9` 闭合 bounded
management v1；干净验证 source `43e6268` 下 Formatting **123/123**、Logic **52/52**、
Shared Core Smoke **11/11**，raw CTest **22/23** 仅保留既有 Save As，exact DPR1/DPR2 各
**144/144**、各 669 captures。完整 Bookmark rename/protection/complex-hidden target 继续 PARTIAL；
Table-to-Text exact Tab bounded v1 已以 source `cf9ce6c` 闭合；Text-to-Table exact Tab bounded v1
又以 source `4ce3696` 闭合，二者组成 table/text conversion bounded common v1 的机器出口。
current-cell `.uno:InsertFormula` preflight 已固定官方参数、VCL normalization、table/outside-table
分支、readonly、history、dirty、save/reopen 和 ODF；原空单元格 Undo 残留计算结果是 pinned Core 的
P1 数据正确性缺陷，且 public LOK 无 current formula getter/替代 setter，因此该 Feature 已按明确
RESUME WHEN 进入 PARKED，不实现仅覆盖非空单元格的低收益表面切片。当时重新比较 READY 后，选择
File > Save a Copy bounded ODT v1 作为下一项 0→70 能力：在不改变当前文档 identity、dirty 和
history 的前提下生成可重开副本，并复用已经验证的 non-owning export/save 与
request/epoch/helper 防护。
Merge Undo 格式丢失、Print stall、Save As picker、
Header/Footer history、Comment edit/reply/resolve 和 Track recording 初始 state 继续按既有 RESUME WHEN
保持 PARKED。固定 Reviewer cadence 已完成本 Product Batch 复核：5 张受控截图真实送达，限定结论
P1 PASS，完整 Classic fidelity HOLD，并支持 current-cell formula preflight；Reviewer 没有执行本地测试，
其意见不替代 Git/runtime evidence。完整 Style management/Formatting/Classic/Writer 继续 **PARTIAL**，push 或 CI SUCCESS 也不等于
自治完成。

Save a Copy 又以 source `3e3194d` 闭合 ODT non-owning copy 的普通 dirty/readonly、
identity/history、alias、timeout/helper 与原 Classic UI 边界；file safety/copy bounded machine v1
因此达到出口。高级格式、TOCTOU、加密/签名和 power-loss atomicity 留作
PARTIAL/NOT VERIFIED，不阻塞新 0→70 能力。Sort 随后以 source `f67f506` 闭合 text/table
selection 的 first-key/first-column bounded v1，完整 Advanced Sort 保持 DEFERRED。Word Count 又以
产品 source `ffb2150` / validation source `efd8a3a` 闭合 LibreOffice-owned localized labels/counts、
原 Tools 入口、readonly、history/dirty 不变、stale/helper 与两档完整 qualified Design Lab；
document statistics bounded common machine v1 已达到出口。Accessibility Check 随后因 public LOK 不暴露
真实 issue catalogue/checked/count 进入 PARKED；Document Properties 又以产品 source `c0c1060` 闭合
Description / Keywords bounded v1，完整 metadata 保持 PARTIAL。当前不存在依赖 Human/device/Reviewer 的
全局停止理由。direct EPUB export 又以 source `6adbeb2` 闭合 non-owning identity、dirty/history、
readonly/stale/helper/timeout、真实 package oracle 与原 Classic 入口；portable publishing bounded machine
v1 达到出口。当前三个主要产品瓶颈仍是 public LOK 对多个高价值 native workflow 的状态／生命周期缺口、
长期 Save As picker Human 边界，以及完整 Classic 的 Human 视觉验收；它们都不阻塞独立 investigation。
Reload 已按上方精确负证据进入 PARKED，不再列为 READY。随后 Literal Find All 与本轮 Update Fields
bounded v1 均已闭合；当前必须在 exact-head CI 后重新比较新的 0→70 用户能力，不把 Update All 或其它
相邻命令视为自动继承本次 typed contract。
