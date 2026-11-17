# DocumentView 输入协议与已验证边界

本轮沿用自定义 `ModernDocumentView` → `DocumentSession` → IPC → 串行 LOK
worker。普通 QML TextField 和 Design Lab fixtures 不计入 Writer 输入能力。
真实输入和文档正文使用同一 helper；QML 不组装 LOK 鼠标常量。

## IME 数据来源

`ItemAcceptsInputMethod` 接受 Qt `QInputMethodEvent`。
preedit 使用 LOK `postWindowExtTextInputEvent(0, LOK_EXT_TEXTINPUT, text)`，
commit 后发送 `LOK_EXT_TEXTINPUT_END`；cancel 和 focus-out 清空、结束 composition。
关闭／重开／helper 失效时清掉本地 composition 状态。
Session ready 变化显式更新 Qt `ImEnabled` 和 input queries；非 ready 状态清掉
cached caret，避免输入上下文保留旧候选位置。`ImQueryInput` 自身不包含
`ImEnabled`，因此只更新周围文本不能替代启用状态的通知。

`ImSurroundingText`、`ImCursorPosition`、`ImAnchorPosition`、
`ImCurrentSelection`、`ImTextBeforeCursor`、`ImTextAfterCursor` 使用 worker
读取的 **LOK 当前 focused paragraph** 和 Core accessibility selection/caret
数据。这是当前原生段落快照，不能当作整篇文档、永久文本模型或复刻的第二份文档。
snapshot 按 document epoch 丢弃陈旧回调。正文仍由 Core 唯一拥有。
`ImAbsolutePosition` 返回无效 QVariant：段落内索引不能冒充文档绝对索引。
没有可用快照时所有周围文本／selection／cursor／anchor 上下文 query 返回
无效 QVariant。active preedit 期间也返回不可用上下文：Qt surrounding 应排除
preedit，而公开 Kit paragraph API
没有 composition range，不能用相同字串匹配猜测应删除哪一段。commit/cancel
结束后恢复实时原生段落。这是 composition 期间的上下文限制，不宣称完成
依赖该范围的 reconversion。

LOK 公开的 paragraph/caret API 与相关 callback 结构见
[25.8.3.2 Kit C++ API](https://raw.githubusercontent.com/LibreOffice/core/libreoffice-25.8.3.2/include/LibreOfficeKit/LibreOfficeKit.hxx)
和 [Kit callback 枚举](https://raw.githubusercontent.com/LibreOffice/core/libreoffice-25.8.3.2/include/LibreOfficeKit/LibreOfficeKitEnums.h)。
其 struct API 是 unstable API；必须使用锁定的匹配 header/runtime，不能因
`LIBREOFFICEKIT_HAS` 为真就假设不同开发版本的函数槽兼容。

## Replacement 与 reconversion

Qt replacement 是相对于 preedit 起点的 UTF-16 范围；替换范围计算排除当前
preedit。本轮未用剪贴板、全选全文或模拟另一份全文来实现 replacement。
参见 [Qt QInputMethodEvent](https://doc.qt.io/qt-6/qinputmethodevent.html)。

当前可执行子集：

- 有真实、有效的 focused-paragraph snapshot；没有现存 selection 或 active preedit。
- replacement 区间在当前段落内，并跨过或接触当前 cursor。
- 被删除字符仅为可打印 ASCII；commit 可以是中文或其他 Unicode 文本。
- helper 在同一个串行操作中重读原生段落/caret/selection，必须与调用方
  expected snapshot 精确一致，再调用 `removeTextContext` 和原生 commit。
- 不支持／越界／陈旧请求产生 `inputMethodRejected` 或异步
  `replacementRejected`，不把请求降级成错误位置的普通插入。

限制的原因是公开 `removeTextContext` 重复执行 Backspace/Delete，而 Qt 范围
使用 UTF-16；组合字、surrogate、grapheme、段落边界和现存 preedit/selection
不能用相同计数可靠处理。实现依据为
[25.8.3.2 doc_removeTextContext](https://raw.githubusercontent.com/LibreOffice/core/libreoffice-25.8.3.2/desktop/source/lib/init.cxx)。
任意范围的 Unicode replacement、IME reconversion、周围文本 selection setter、
preedit 内部 cursor 的精确原生 glyph geometry 仍为 **Blocked / Future research**。
Qt `Selection` attribute 请求改动 surrounding selection，明确拒绝。
`Cursor` attribute 描述 preedit 的呈现位置／可见性，解析并保留该状态；
不能因为它位于 display 串开头或内部就丢弃有效的 composition/commit。
公开 LOK string 接口未提供该内部 cursor setter，实际候选位置仍使用原生
caret，未声称内部 glyph geometry 已映射。length=0 隐藏本视图的 caret marker。
LOK type/string 接口不能传递 Qt 任意 TextFormat/背景色/下划线/caret 颜色；
本轮 preedit 由 Core 默认格式显示，**不声称完整 attribute 支持**。
受控 Core/UNO 扩展需要真实范围定位、UTF-16 语义、undo 分组及当前 composition
位置 API；没有这些能力时不以猜测 Home/Right 次数伪装可靠 reconversion。

## Candidate 几何

Core caret 单位为 twips。视图用 `origin + twips * zoom / 15` 转为
Qt item logical coordinates；Qt 再进行 item/window/screen 和 DPR 转换。
不在 `ImCursorRectangle` 中重复乘 DPR。
scroll、zoom、resize 立即更新 cached caret 并调用 input method update，
不等待下一帧才更新候选位置。修复了原有 scroll 只通知 Qt、但 cached rect
尚未重算的相邻缺陷。anchor 有原生 selection endpoint 时使用该 endpoint；
没有可信 layout 信息时不能生成虚构 glyph rectangles。

实际 fcitx5+Wayland 输入只由独立的 `architecture-native-fcitx-isolated` suite 执行。
所有注册 offscreen QGui suite（包括 synthetic `QInputMethodEvent`）也必须通过
`run-isolated-gui-tests.py --offscreen` 获得 test-owned session bus、XDG/HOME 与
LibreOffice profile；该模式不启动 compositor 或 Fcitx，并监测 private bus 是否出现 Fcitx owner。
`QT_QPA_PLATFORM=offscreen` 只是平台插件选择，本身不阻止 Qt 连接宿主 D-Bus/Fcitx。
其余注册 Wayland GUI suite 通过 `scripts/test/run-isolated-gui-tests.py --gui-only`
获得无 service activation 的私有 session bus、短寿命 KWin virtual socket、独立
XDG/HOME 和 LibreOffice profile，但不启动 Fcitx，也不继承 host IM/session selector。
native suite 明确使用 `--with-fcitx`，在私有 KWin socket ready 后才启动最小 Fcitx；测试二进制在第一次
`SetCurrentIM` 前复核 manifest token、目录所有权、进程 start time、KWin 命令/socket、
Fcitx 环境与 D-Bus service owner PID。任意不匹配均在 mutation 前 fail closed；
普通桌面及其 Fcitx 永远不是自动化目标。synthetic `QInputMethodEvent` suite
仍在 private offscreen/software 环境快速执行，不连接任何 Fcitx daemon。
launcher 还会解析 owned process group 的 Unix socket peer；测试子进程连接 host runtime path
或非本次 private daemon 的 `/bus/fcitx5` endpoint 时立即失败。
所有 launcher 直接拥有的进程以及 Shared Core Smoke 的 nested Qt Test 还使用 Linux parent-death signal；
即使 CTest 先强杀 Python launcher，private bus、monitor 和测试子进程也不会成为 orphan。正常完成、失败、
timeout 与 SIGTERM 仍走精确 PID/start-time/process-group cleanup；这不改变“不以 host desktop 为 fixture”的边界。
host service/PID/current IM 前后相同只表示持久观测未变，不能证明运行期间零干扰。
2026-10-22 Human concurrent use 已复现 host 输入干扰；在 Human 用新的有界诊断重新确认前，
`HOST ZERO INTERFERENCE` 保持 **NOT VERIFIED / HUMAN REPRODUCED FAILURE**。
2026-10-23 Human 在后继 private-offscreen 产品验证期间再次报告输入法被抢占，因此本机 GUI/Fcitx
执行继续为 **HUMAN-GATED**；该负证据没有被本次策略调整删除。source
`ad38190167c1f1c05e854ac2ec455fc2a23076e2` 在创建 owned root、D-Bus、monitor、compositor、
Fcitx 或 child 之前检查调用环境。活动桌面下仍要求 CMake 显式启用和
`LM_GUI_TEST_HUMAN_AUTHORIZED=1`，并新增 `LM_GUI_TEST_HUMAN_AUTH_SCOPE`：
Human 可授予持续的 `private-gui-autonomy` scope，使 test-owned `--offscreen` /
`--gui-only` 在正常自治开发中跨 Task、Feature、Product Batch 和 checkpoint 重复运行，不再逐次
询问；它只在 Human 撤销或执行风险边界发生实质变化时失效。`--with-fcitx` 无论是否 headless 都
只接受 `single-run`。该 autonomy scope 不授权宿主窗口、宿主 session bus、宿主 Fcitx 或 native IME，
Agent 不得自行扩大风险类别。授权 token/scope 不进入 child，scope 只写入隔离 evidence；该门只协调
Human 使用时机，不能替代 manifest/PID/socket 隔离证明，也不把
`HOST ZERO INTERFERENCE` 提升为 VERIFIED。
宿主 `CurrentInputMethod` 也可能随 Human 正常切换而变化；独立无测试只读采样已观察到这一点。因此
launcher 记录 timeline，但只把 service identity 或 owned socket boundary 违规作为可归因的机器失败。

需要 Human 并发复测时，只在修复后的明确 native mode 使用
`run-isolated-gui-tests.py --with-fcitx --human-concurrent-check` 包裹
`validation-tests fcitxPlatformIme`。launcher 会打印 START/END，Human 可在该时间内于普通宿主应用正常
输入；工具不读取或记录 Human 输入内容，结果也必须由 Human 另行明确报告 PASS/FAIL，机器不得代填。
平台插件输入／DBus 切换／commit/cancel 可以自动测试；物理 seat、真实候选
popup 的视觉落点、触屏软键盘、第三方 reconversion 需 Human/device 验收。

## Touch 与 stylus adapter

`DocumentInputAdapter` 接收 Qt logical points，输出语义 intent，不依赖 LOK。
`ModernDocumentView` 是将这些 intent 转为文档鼠标／viewport 操作的 C++ 边界。
实现如下：

| 输入 | 语义和仲裁 |
|---|---|
| tap | 一次原生 document click，focus，请求 input method show |
| long press | 单指保持 500 ms、未超过 drag threshold 后 native double click 选词，发 context-menu intent |
| pan | 超过 Qt drag threshold 后只移动 viewport，不先发送文档 mouse-down |
| pinch | 两指距离比和中心位移；以中心文档点缩放，剩下一指不误转 tap／drag |
| selection handles | 只使用 Core TEXT_SELECTION_START/END 原生端点；48 DIP 命中区，保留手指 grip offset，调用公开 setTextSelection START/END |
| touch/mouse | 接受的 touch 不再重复执行 synthesized mouse；真实 mouse 仍可用 |
| stylus | 识别 tablet press/move/release、pressure、pointer type；映射普通文档定位／选择；hover 不发送 held button |

手写墨迹、pressure 笔刷、eraser 编辑不是本轮产品功能。
取消、focus-out、文档失效停止 adapter gesture。长按后移动要通过明确的
selection handle，不在 pan 和正文选区之间猜测用户 intent。
Qt Quick 中具体平台的 tablet 投递、palm rejection、多设备同时接触仍需真实设备。
官方事件行为见 [QTouchEvent](https://doc.qt.io/qt-6/qtouchevent.html) 和
[QTabletEvent](https://doc.qt.io/qt-6/qtabletevent.html)。

## 自动测试与证据

`input-tests` 包含 deterministic adapter tests 和真实 helper/DocumentView tests：

- tap/pan/cancel、pinch 后剩余手指、long press、handle grip、mouse arbitration、pen pressure/type/hover。
- 实际 Core 中文段落、cursor/anchor、Shift+Left 原生选区与 Qt surrounding queries。
- ASCII 删除范围 + 中文 commit，以及 Unicode/非 cursor 范围/selection attribute 明确拒绝。
- 实际 preedit/commit/cancel，scroll/zoom 后同步 candidate rect。
- Qt Quick synthetic touch route 到真实视图与 Core 的 pan/pinch/长按选词/handle 拖动；
  tablet event injection 识别 type/pressure（均为自动化注入，非真实设备）。
- 最后追加关闭中 composition/IME disable/候选 rect 清空与事件拒绝；最终集成结果
  在 foundation-status 记录，以下 10-slot 独立证据早于该追加 case。

```bash
LM_LO_RUNTIME='/path/to/validated/runtime' LM_RUNTIME_REQUIRE_MANIFEST=1 \
LM_TEST_DOCUMENT="$PWD/.local/ctest/fixtures/多页 validation.odt" \
  python3 scripts/test/run-isolated-gui-tests.py \
    --owned-base .local/isolated-gui --offscreen --timeout 90 -- \
    out/validation/input-tests -v1

# 另一轮实际 DPR，仅返回 item logical caret；Qt 处理屏幕尺度。
QT_SCALE_FACTOR=1.6 LM_LO_RUNTIME='/path/to/validated/runtime' \
LM_RUNTIME_REQUIRE_MANIFEST=1 \
LM_TEST_DOCUMENT="$PWD/.local/ctest/fixtures/多页 validation.odt" \
  python3 scripts/test/run-isolated-gui-tests.py \
    --owned-base .local/isolated-gui --offscreen --timeout 90 -- \
    out/validation/input-tests -v1
```

这些 `input-tests` 直接构造 `QInputMethodEvent`，属于 `ime-synthetic`；但 QGui 初始化
仍必须处于 private-offscreen launcher 内，不能继承宿主 D-Bus/Fcitx。它们不连接或切换
任何全局输入法。真实平台链路只用注册的独立
`architecture-native-fcitx-isolated`（label `ime-native-isolated`）；不要手工在个人桌面
给 native case 传一个布尔 marker。普通 architecture suite 的 label 是 `gui-private-no-ime`。

独立执行证据（10 包含 4 adapter、4 native、init/cleanup）：

| 环境 | 结果 | ignored 本地证据 |
|---|---|---|
| Wayland，实际 DPR 1.25，OpenGL API 3 | 10 passed / 0 failed / 0 skipped，2412 ms | `.local/evidence/input-confirmed/results.txt` |
| Wayland，实际 DPR 2.0，Vulkan API 5 | 10 passed / 0 failed / 0 skipped，2720 ms | `.local/evidence/input-confirmed-dpr2/results.txt` |

两个值通过 `LM_EXPECTED_DPR` 与实际 window DPR 比较；API/DPR 也打印在结果中。
真实段落测试包括 Emoji 的 UTF-16 cursor/anchor 与 Core selection，不只验证 BMP。
replacement 还覆盖排队输入改变原生段落后，helper 拒绝旧 snapshot 并保留
`abcx` 的竞态路径。

首轮 `.local/evidence/input-first/results.txt` 保留 8 passed / 2 failed：
一个断言把 zoom/resize 前后的不同 scroll 基准比较；另一个把 Core 合法的
zero-width caret 误判为空。改为实际 scroll 位移相等和 caret height 后，第二轮
`.local/evidence/input-second/results.txt` 全部通过。没有用最终通过删除首轮负证据。

原有 architecture suite 仍保留真实 fcitx 基础输入，不被 adapter tests 替代。
没有物理触屏／触控笔／候选 popup 观察的项目标记 **Not run — device/Human unavailable**。
任意 reconversion 和完整 Qt preedit attributes 标记 **Blocked**，不将基础输入
成功升级为“完整 IME 已完成”。真正的空段落仍是有效的 empty QString／位置 0；
unavailable 通过无效 QVariant 表达，避免 fcitx 将它声明为真实 SurroundingText capability。

## fcitx 回归调查

综合回归发现真实 fcitx preedit 消失；独立验证
`.local/fcitx-isolated-verified-im.txt` 在真实 pinyin 已确认的情况下捕获
`inputMethodRejected`，原因为 View 把非末尾 `Cursor` attribute 当成不支持的
文档位置修改而拒绝整条事件。fcitx 官方 `updateFormattedPreedit` 会为其 display
串附上 Cursor，转换候选的 cursor 可处于串开头；这不应阻断 composition。
见 [fcitx Qt 平台输入上下文实现](https://github.com/fcitx/fcitx5-qt/blob/master/qt5/platforminputcontext/qfcitxplatforminputcontext.cpp)。

已修复为上面的 presentation-state 处理；独立 native test 增加 Cursor=0 和
Cursor=2/hidden 的真实 composition→中文 commit，确认没有 rejection。
保留 surrounding 的诚实可用性和 enabled 生命周期通知，未撤掉真实 fcitx
测试，也未换成 QML TextField。最终重新运行的 fcitx / 全套结果由
foundation-status 记录。

`LM_INPUT_TRACE=1` 可以在生成 fixture 的调试运行中记录实际 IME event 属性和
commit/preedit；默认关闭，含文本的诊断日志只用于显式调试，留在测试拥有的
`.local/` evidence，不自动发布任意用户输入。
