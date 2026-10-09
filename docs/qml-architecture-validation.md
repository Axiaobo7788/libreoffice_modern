# QML Architecture Validation — LibreOffice Modern

日期：2026-10-09。最终架构结论：**ACCEPT WITH CONDITIONS**。
此次交付是可运行的 architecture lab、技术证据和决策，未开始正式 Writer 重写。
条件和升级标准见 [ADR-001](decisions/ADR-001-ui-framework.md)。

## 五个实验的判定

| 实验 | 判定 | 关键证据 | 剩余限制的归属 |
|---|---|---|---|
| EXP-01 Modern Shell + Design System | **PASS** | 完整最小 shell、semantic components、2 skins × 2 modes × 3 densities、adaptive inspector/palette/menu/dialog | 产品皮肤的完整规范和视觉定稿属于后续 UX 工作 |
| EXP-02 Real DocumentView | **PASS WITH ISSUES** | 真 LOK ODT/DOCX、8 页 fixture、native Scene Graph tiles、DPR 1.25/2、OpenGL/Vulkan、滚动／缩放／重开／崩溃恢复 | Core runtime 兼容和全局退出问题需要锁定／修复或认可隔离策略 |
| EXP-03 Input / IME / Desktop | **PASS WITH ISSUES** | 真文档键鼠、准确导航／删除、真实 fcitx 插件拼音／提交／取消／切换、Qt clipboard、context menu、text drop、基本 accessibility | 高级 IME query、文档全文 accessibility 和真实设备／读屏证据未完成 |
| EXP-04 Typed Command Registry | **PASS** | 14 real commands；5 surfaces 共用；真实 UNO enabled/checked/value；3,000 generated shortcuts；格式化 DOCX 初始状态和 Save 回归 | 只是 prototype 命令集合；未宣称覆盖完整 Writer 命令或 native dialog |
| EXP-05 Scale + Form Factor | **PASS** | 100,000 × 100 lazy table；大型 tree/list；复用、选择、键盘、持续双向定位／resize；desktop/tablet/phone 共享模型 | synthetic，不证明 Calc 产品完成；Qt Android kit 不可用，NOT RUN |

没有发现留下来的、难以合理解决的 Qt Quick 关键架构阻塞。修复过程中出现的
真实失败仍保留，不能用最终 PASS 覆盖它们。没有触发 Widgets baseline：已定位
问题来自 runtime 或本项目 bridge／test fixture，未出现需要 Widgets 诊断的
不可解决 QML 失败。

## 审计和重现环境

写 UI 前完成了旧资产审计。机器路径、原始命令输出及旧 Git 修改清单保存在
ignored `.local/audit-report.md`；可移植结论见
[environment findings](environment-findings.md)。

初始当前 checkout 在 `3b9c666` 上 clean；验证位于 `reboot/qml-validation`，
正式测试前建立 `checkpoint/qml-validation-start`。另一份旧 Flutter checkout
有 8 个 tracked 修改和 2 个 untracked 文件，未改动；没有发现不在其
remote-tracking refs 的 commits，这不等于已向远端验证同步。两份 wrapper.c/h
字节一致，最终再次验证 hash 一致。Flutter 和旧 wrapper 保留。

旧完整 runtime 约 812 MiB，直接在原位置只读使用：LibreOfficeDev
25.8.3.2.0，Core `f48bd21eb74b0791477f054da186b072e103d642`。没有复制 runtime
或提交 Core source/build。已知旧 Core checkout 不存在，相关文件名元数据扫描
也没有找到可复用的替代 build tree。

本轮主测试环境：Linux KDE/KWin Wayland、AMD/Mesa 加速、Qt 6.11.2 Quick /
Quick Controls / Wayland、CMake 4.4.3、Ninja 1.13.2、GCC 16.2.1、fcitx5
5.1.22 + pinyin。本机系统 LO 26.8.0.3 提供 headers/SDK，但未通过本实验的
unipoll loop 契约。应用最低 Qt 6.10；GuiPrivate 仅用于可选平台 IME 注入测试。

所有文档为项目脚本生成或其临时副本；没有读取个人文档。每个 runtime suite
使用 QTemporaryDir 专用 profile；compiled resource app smoke 使用 ignored
`.local/ctest/app-profile`。profile 校验拒绝个人 LO 配置、runtime 内目录及
通过既有祖先符号链接指向它们的新路径。Unicode/空格路径已实际运行。

构建／运行步骤及线程所有权见 [development guide](validation-development.md)。
需要可见、实际活跃的 Wayland test window。测试可显式启用一次性 KWin focus
fixture：按自身 PID/title 激活，随后卸载，不改 compositor 配置、不伪造 Qt
focus 状态。遮挡窗口时通过真实 window capture 促成 frame/polish，避免把未
呈现的 delegate 或 pending TreeView layout 当作规模验证。

## 实际运行证据

- `cmake --build out/validation -j4` 成功。
- `.local/final-ctest-complete.log` 与 `.local/ctest/results.txt`：fixture、真实
  architecture runtime 和 compiled-QML application smoke；最终三个 CTest
  case 全部通过，runtime suite **13 passed / 0 failed / 0 skipped**。
- `.local/evidence/final-complete-hidpi-vulkan/`：Wayland、DPR 2、Vulkan backend 的完整
  suite **13 passed / 0 failed / 0 skipped**；含 metrics 和 native captures。
- `.local/evidence/navigation-negative/` → `navigation-fixed/`：精确文档文本
  断言复现并修正 Up/Down 映射；最终完整回归保留同一强断言。
- `.local/system-final-stderr.log`：本机系统 runtime 返回
  `LOK unipoll loop returned unexpectedly`，smoke exit 2；没有假装兼容。
- `.local/missing-runtime-stderr.log`：不提供 runtime 且不 opt-in system 时
  返回 `Runtime incomplete: program/libsofficeapp.so`，smoke exit 2。
- `.local/ctest/compiled-app.png` 来自实际打包 QML resource 的应用 frame，
  不只是测试引擎直接加载 source QML。skin、palette、tablet drawer、phone、
  table、Styles 和 fcitx composition captures 在各 suite 的 evidence 目录。

日志／截图／runtime／构建产物保持 ignored，本报告保存可移植判定和关键指标。
本轮仅本地构建和桌面验证；没有远程 CI、Android/device 或生产发布验收。

## 性能和资源实测

下表取自最终 source 的 `.local/ctest/evidence/metrics.json` 和
`.local/evidence/final-complete-hidpi-vulkan/metrics.json`。每列是一次完整 suite
的同机样本；负载／文件和字体 cache 预热状态不同，**不能据此比较后端优劣**。

| 指标 | Wayland OpenGL / DPR 1.25 | Wayland Vulkan / DPR 2 |
|---|---:|---:|
| Shell startup 至 exposed/实际 focus（包含 test focus fixture） | 1,232.2 ms | 540.9 ms |
| LOK documentLoad（不含 helper/Office init） | 1,034.0 ms | 314.6 ms |
| GUI open → session ready（含 init/transport） | 2,468.8 ms | 539.4 ms |
| GUI open → first native tile | 2,620.4 ms | 690.0 ms |
| Zoom → first returned tile batch | 42.5 ms | 34.6 ms |
| 40 次快速 scroll wall time（8 ms 注入间隔） | 340.0 ms | 335.7 ms |
| Scroll CPU，GUI + helper 合计；100% = 一个 logical core | 111.7% | 116.1% |
| Scroll 后 GUI / helper RSS | 245.2 / 234.5 MiB | 280.3 / 262.2 MiB |
| 记录到的 tile cache（上限 48 MiB） | 48,800 KiB | 49,152 KiB |
| Table stress GUI RSS 起点 → 终点 | 205.6 → 207.7 MiB | 320.7 → 322.2 MiB |
| Table delegates created / reused | 216 / 21,082 | 216 / 24,322 |
| Table data() reads | 21,298 | 24,538 |
| 3,000 synthetic shortcut dispatch | 0.660 ms | 0.597 ms |
| 80 reopen helper RSS 起点 → 终点 | 258.9 → 281.7 MiB | 308.9 → 321.4 MiB |
| 80 reopen samples 中的 helper RSS 峰值 | 299.8 MiB | 335.3 MiB |

Scroll wall time含注入间隔，CPU按 `/proc` ticks采样；没有宣称某个FPS或p95。
zoom测量是首个tile batch，不是整页完全稳定的frame。RSS包含shared/native
mapping，不能等同于heap allocations或相加作为private-memory总量。
大表格RSS终点包含delegate pool及capture读回，未创建全部一千万cells。
shortcut数字测量registry lookup/dispatch/信号，synthetic命令没有执行LOK业务。
每个实验的性能信息由这些指标、native captures和delegate/model计数支撑，
没有用“感觉流畅”替代测量。

## EXP-01 — shell / semantic components

实现 app bar、document tab、command/tab area、strip、inspector、status bar、
palette、菜单、appearance/about dialog 和 adaptive drawer。业务布局使用
LmButton、LmToolButton、LmCommandBar、LmTabStrip、LmInspector、LmSearchField、
LmMenu、LmDialog、LmCommandPalette、LmDrawer。

LmTheme 的 skin、mode、density 独立：LO Modern / Material 3 实验 skin，
light / dark，compact / standard / touch。control height 分别为 30/36/48
logical px，row height 为 28/34/48；Material skin 在 compact 下使用相同
生产力 density，不继承默认移动控件尺寸。用同一 engine 逐项切换 12 个组合，
捕获实际 frames，并检查 desktop/tablet/phone 布局和 drawer。

修复了默认 KDE/Breeze 样式干扰、light tree 继承 dark palette、phone 顶栏
拥挤、dialog popup 的不支持 attached property、delegate role 与控件 FINAL
`display` 属性冲突。prototype 的 semantic glyphs 和 token skin 不代表完整
MD3 component specification；代码未复制 Waywallen/Qcm.Material。
这些是可修复的集成／呈现问题，不是 QML 架构限制。

## EXP-02 — native document rendering / lifecycle

ModernDocumentView 是 C++ QQuickItem：LOK `paintTile` → native QImage →
C++ 48 MiB cache → versioned local IPC raw pixels → native QSG texture node。
texture 按 key 复用；tile key 包含 revision/zoom/DPR/位置。没有 scripting
decode、PNG/base64 每帧编码、QQuickPaintedItem 或 scroll/zoom 重新 load。
IPC 目前有 C++ byte copy，未宣称 zero-copy。

测试打开带中文／空格名字的 8 页 ODT、ODT/DOCX save/reopen；40 次快速 scroll、
24 次交替 zoom、三档 resize/fit、两种 DPR/backend；编辑 invalidation、
epoch/revision 旧结果丢弃、80 次 close/reopen 和真实 helper SIGKILL/recovery。
没有文件、缺 runtime、unsupported runtime 进入明确错误状态；快速
open/close/open 后恢复，helper crash 后使用新 PID 再次打开和绘制。

GUI session 拥有 transport QThread 和独立 helper。helper worker QThread
唯一持有 RAII Office/Document；unipoll 把它作为 LO main thread。load 必须在
Desktop::Main 初始化后进行，不能在 runLoop 前直接 load。poll 每次执行一条
native operation 并返回 VCL，嵌套 yield 不重入下一操作；等待用 LO deadline /
Qt dispatcher wakeup，不猜固定 native 完成延迟。

正常关闭注销 document callback、销毁 document、退出 loop、销毁 Office，
清理线程／socket并发送 Stopped。helper 之后 `_Exit` 跳过不安全 global atexit，
GUI 正常退出；故障 shutdown deadline 10 秒，超时才 kill。
原生 global destructor 崩溃由隔离控制，**不等于 Core 缺陷已修复**。
崩溃恢复未实现未保存内容恢复策略。

80 次重开的 RSS 样本保留预热、峰值和尾部波动；最终回归每次等到 first tile，
不是只等 open 返回。独立 80 次样本尾部进入约 290.8 MiB 平台，最后五个样本
相差约 12 KiB；完整 suite 的 RSS 受编辑、字体／Core cache、绘制和系统回收
影响，有波动。有限运行中未见持续线性增长或不可回收 session 级增幅；RSS
不是 heap leak detector，不能宣称无限会话零泄漏。callback contexts 保留到
Office teardown 以避免旧回调悬空，后续长时 soak 应继续检查这部分和 Core cache。

发布必须从锁定 commit 的 clean CI/container 构建 artifact，匹配 headers/
ABI、依赖、manifest/许可证/SHA256，随应用放入 `runtime/libreoffice`。当前
历史 runtime 只用于验证；发布不允许系统依赖。未来 DrawingLayer/display list
研究独立进行，本轮未实现。

## EXP-03 — actual document input / desktop

键盘／IME 两层验证都落在真实 LO 文档：

1. Qt input method event 更新 ni → nihao，commit 你好／世界，cancel quxiao。
   12 次快速 typing/Delete/Backspace/Enter/Home/End/arrows 后，精确验证最终
   文本为 `Alpha tes\n你好世界`；另验证中间 Delete、末尾 Backspace、Shift+Right
   的真实选择内容，不只检查字符串包含中文。
2. 通过当前运行的 `fcitx::QFcitxPlatformInputContext` 和真实 fcitx5 D-Bus
   controller 切换 pinyin，注入带 native keyval 的 Qt key events；观察 preedit
   `ni hao`，Space 选候选，连续提交你好／世界，Escape cancel，再切 keyboard-us
   输入 X。最终真实 document selection 为 `Fcitx: 你好世界X`。结束恢复原输入法。

caret rectangle 从 LOK cursor callback 转换 twips/zoom/scroll，暴露 Qt input
method query，并在变化时 update。修复了 LO zero-width caret 导致 rectangle
无效的问题。关闭／重开清除 composition 和旧选择叠层；不把旧文档的 preedit
带入新 session。鼠标 click/double click 选中真实单词 Mouse、drag 非空选择，
右键和 Menu-key context menu、文本 DnD 接受并实际写入文档。

Ctrl+C/X/V 实际连接 Qt rich/plain clipboard；复制有 HTML，rich 中文 paste、
cut、plain paste 后经 ODT/DOCX 重开验证内容。12 次 Home/Ctrl+A/Ctrl+C 无人为
间隔的 burst 每次覆盖不同 pending marker，检查真实 copy 结果；无选择 copy
保留原 Qt clipboard。Application Ctrl+O / Ctrl+Shift+P 与 document shortcuts
冲突检测分离，palette 有焦点时 Ctrl+B 不修改文档。

通过 QAccessible 检查 semantic button role/name、DocumentView name/parent 和
keyboard focus traversal。基础 metadata 没有破坏整体 accessibility tree。
**未实现**文档全文 QAccessibleTextInterface、完整 surrounding text、anchor/
replacement/reconversion。当前 query 对 surrounding text 返回空，cursor index
为 0，不能把 fcitx 基础成功推广为所有 IME 能力完成。

QPA 注入使用实际 plugin/service，但不是物理 Wayland seat 键盘输入；window
capture 也不包含外部候选 popup。几何 query 已检查，实际候选窗位置在多屏／
缩放／滚动后的视觉和设备证据仍是 Writer 前条件。日文 IME 未做附加验证。
Orca 不可用：screen-reader smoke **NOT RUN**，不是 PASS。

## EXP-04 — typed commands / callback direction

C++ Command 包含 id、label、semantic icon ID、UNO mapping、shortcut、enabled、
checked、value、category、context、arguments metadata。14 个 real commands
含 Bold/Italic/Underline/Undo/Redo/Save/三种 Align/Heading 1/选择和 clipboard。
UNO string 和 StyleApply arguments 只在 C++；QML binding Command state。

真实回调断言包括三种格式 checked、三种 alignment checked、Heading value、
Undo 后 Redo enabled；Ctrl+S 通过 registry 保存并返回实际 LOK save 成功。
统一粗体 DOCX save/reopen 后初始 checked 为 true，再 toggle 更新为 false。
对混合格式的 boolean state 不假设必然 true。

同一个 writer.bold 在 toolbar、application menu、context menu、keyboard、
palette 点击／搜索 Enter 五个 surface 触发，检查 native callback 的状态变化。
palette 过滤用 C++ QSortFilterProxyModel，避免零高度隐藏 row 导致选择错误。
3,000 synthetic commands 使用 private Unicode shortcut keys，和 14 个真实
命令一起注册；拒绝 Ctrl+B 与保留 application Ctrl+O 冲突，逐个 dispatch。
synthetic commands 不声称提供 3,000 个真实 LibreOffice 功能。

enabled callback 是异步 GUI 快照。快捷键 session ready 时发送有序 intent，
由 Core 当前状态决定执行，防止 Ctrl+A 后 Copy enabled 尚未回到 GUI 时 raw
Ctrl+C 绕入 LO 内部 clipboard；按钮／菜单仍严格按 enabled。无选择时 native
copy/cut 不覆盖 Qt clipboard。这是本项目 bridge 的修复，不是 QML 限制。

## EXP-05 — lazy model scale / adaptive presentation

TableModel 是 100,000 × 100 logical cells，仅 data() 时生成字符串。
TableView 300 次跨纵／横定位（3 轮）、真实 frame 更新、selection rectangle、
Shift selection、Right/Down current index、resize；delegate 复用计数和 GUI RSS
实际采集。没有为所有 cells 创建对象。定位使用 positionViewAtCell，不能把
虚拟化后的 contentY=0 等同于 model row=0。

Navigator 是 lazy 1,000 roots × 100 children，共 101,000 nodes；实际 expand/
collapse 与快速 scroll。Styles 50,000、Inspector 100,000 条使用 ListView
reuseItems，实际滚动／捕获。Table/Tree/List 表示未来规模，不是 Calc、真实
Navigator 或 Styles 业务数据。

desktop 1280×820、tablet 800×760、phone 390×700 使用同一 command registry、
semantic layer，Touch targets 48 px。desktop inspector 常驻，tablet/phone
使用 drawer；phone strip 缩为 B / I / Format，fit 与横向文档 scroll 可用。
无真实 touch gesture/device、虚拟键盘或 mobile Office 产品验收。
Android SDK/NDK 存在而 Qt Android kit 不可用：
**NOT RUN — toolchain unavailable**；未安装工具链，不计作 QML 架构失败。

## 保留的负面证据和根因

| 原始问题及 evidence | 调查结论／处理 | 是否 QML 架构性限制 |
|---|---|---|
| `.local/evidence/historical-second/results.txt`：bootstrap Entity 为空 | Unicode/空格路径的 bootstrap 使用未编码 pathname；改 QUrl encoded file URL，旧 runtime 原位置可运行 | 否，runtime URL bridge |
| `.local/system-gdb.log`、`.local/historical-encoded.log`：原生 SIGSEGV，包含 Clipboard、SwDoc/SwAutoCorrect、libc exit 栈 | 退出阶段 Core global lifetime/teardown 路径；helper 隔离且 owned resources 释放后 `_Exit`；Core 级最终修复/策略接受仍是条件，不能仅用 happy path 证明退出可靠 | 否；限制来自 native runtime，未修复上游 |
| `.local/evidence/isolated-expanded/results.txt`、`.local/evidence/surfaces-fixed/results.txt`：快速按键/删除后中文丢失／乱序 | 标准 Kit loop 不保证 bridge 调用与派生事件的预期顺序；用 unipoll/LO main thread，每 poll 一操作，nested yield 防重入 | 否，线程／事件循环 bridge |
| `.local/evidence/unipoll-first/helper-backtrace.txt`：Sfx filter matcher 崩溃 | 在 Desktop::Main 前 load；改为先 runLoop 再 deferred first load | 否，LO lifecycle 初始化 |
| `.local/evidence/unipoll-first/clean.txt`、`.local/system-final-stderr.log`：系统 26.8 loop 在首 poll 前返回 | 本机 runtime loop 不兼容；25.8 在同一实现通过。VCL ImplSVMain 初始化分支源码差异与行为相符；没有依赖 private ABI patch 或构建巨大 Core | 否，runtime 契约 |
| `.local/evidence/final-wayland/results.txt`：快速 Ctrl+A/C 丢失 Qt copy | GUI enabled 回调滞后导致 raw LOK clipboard 分支；修复 typed keyboard intent 与 empty selection 处理，强回归通过 | 否，clipboard bridge |
| `.local/evidence/navigation-negative/results.txt`：中文写在第一行 | Up/Down key code 映射反了；官方 Key.idl 确认 DOWN=1024、UP=1025；修正并从 contains 提升到完整文本断言 | 否，键映射错误；旧弱测试的 PASS 不能证明导航正确 |
| `.local/ctest-focus-failure-results.txt`：focusWindow null、clipboard false、Tree rows 未展开 | Wayland 没给测试窗口焦点／遮挡后 pending layout；明确真实 focus fixture 和实际 frame/polish 等待；原失败保留，非伪造焦点或跳过检查 | 否，GUI test 环境与同步 |
| `.local/evidence/lifecycle-audit/results.txt`、`.local/evidence/memory-80/metrics.json`：20 次短样本增长，80 次尾部平台 | 扩大同文档样本、保留预热和回收曲线；有限证据符合无明显持续增长，不宣称零 leak | 未见 QML 架构性证据；长时 Core/cache soak 后续仍有价值 |

此外，旧 suite 的 FINAL role 冲突、TableViewDelegate inherited required 属性
重复声明、palette 无效 current item、shortcut Unicode 大小写冲突和默认样式
污染均已修复。真实 libcurl version-information warning 保留，未通过隐藏日志
假装历史 runtime 已满足干净发布依赖契约。

定位时参考的是官方源码/API：
[LO 25.8 LOK initialization/dispatch](https://raw.githubusercontent.com/LibreOffice/core/libreoffice-25.8.3.2/desktop/source/lib/init.cxx)、
[LO VCL 25.8 main loop](https://raw.githubusercontent.com/LibreOffice/core/libreoffice-25.8.3.2/vcl/source/app/svmain.cxx)、
[当前 Core VCL main loop](https://raw.githubusercontent.com/LibreOffice/core/master/vcl/source/app/svmain.cxx)、
[LO Key.idl](https://raw.githubusercontent.com/LibreOffice/core/libreoffice-25.8.3.2/offapi/com/sun/star/awt/Key.idl)。
TableView 的定位、选择和复用遵循
[Qt TableView API](https://doc.qt.io/qt-6/qml-qtquick-tableview.html) 与
[SelectionRectangle API](https://doc.qt.io/qt-6/qml-qtquick-controls-selectionrectangle.html)；
renderer 使用 [QQuickItem extension API](https://doc.qt.io/qt-6/qquickitem.html)。

## 收口和剩余工作

本轮 lab 内已发现的可修复 bridge、生命周期、命令、输入、呈现和测试同步
问题均经过修复及实际回归；最终 diff 审查确认没有 QML 裸 LOK pointer／业务
UNO strings、无新增 runtime/binary/build 提交、无历史 Flutter 删除或外部旧
checkout 修改。进程隔离的所有权和 async 边界已有文档。

正式 Writer 前仍需执行 ADR 的条件：干净 pinned runtime artifact 和退出契约、
高级文档 IME query、全文 accessibility、真实 Wayland 键盘／候选位置及读屏
证据。它们是明确未完成工作，不能标成产品完成。Android/读屏器/设备覆盖
取决于缺失的工具／设备；本轮不安装巨大环境、不启动正式重写或发布。
本轮停在完整 validation report + ADR + 本地 commits。
