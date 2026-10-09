# ADR-001：LibreOffice Modern 主 presentation 技术

日期：2026-10-09

状态：**ACCEPT WITH CONDITIONS**

范围：Architecture Validation；不授权开始正式 Writer 重写。

## 决策

保留并验证以下方向：

```text
Qt Quick / QML semantic presentation
        ↕ QObject properties / signals / C++ models
DocumentSession / CommandRegistry / rendering coordinator
        ↕ versioned native IPC
LibreOfficeEngine helper: serialized C++ LOK worker
        ↕ LibreOfficeKit
pinned LibreOffice Core runtime
```

DocumentView 使用自定义 `QQuickItem` 和 public Qt Quick Scene Graph API。
QML 负责布局、皮肤、density、响应式呈现和轻量 UI 状态；C++ 负责文档、
LOK 生命周期、输入、剪贴板、UNO、命令状态、缓存和大模型。

这次验证证明了真实 LOK 文档与 QML 的渲染、输入和 typed command 边界可用。
详细环境、五个实验的判定、指标和负面证据见
[validation report](../qml-architecture-validation.md)；重现步骤和线程所有权见
[development guide](../validation-development.md)。

## 进入正式 Writer 开发前的条件

| 条件 | 完成标准 | 本轮状态 |
|---|---|---|
| 可重复的专用 runtime | 锁定 Core commit、构建配置、匹配的 LOK ABI/headers、依赖和补丁；干净 CI/container 产出带 manifest、许可证和 SHA256 的 artifact；该 artifact 通过这套渲染／IME／生命周期实验；发布禁止系统 fallback | 本机历史 25.8.3.2 已通过；CI/artifact/发布打包未执行 |
| LOK 事件循环和退出契约 | 确认选定 runtime 的 unipoll、LO main-thread affinity、回调、close/shutdown 正常工作；对 helper 资源释放后 `_Exit` 的 workaround 做 Core 级复现／修复或明确批准其隔离策略 | 25.8.3.2 可运行；本机系统 26.8.0.3 的 runLoop 失败；原生全局 atexit 崩溃仍有负面证据，已通过 helper 隔离控制 |
| 完整文档 IME 契约 | 补足 surrounding text、cursor/anchor/selection、replacement/reconversion；覆盖 composition 中切换焦点／文档；以真实 Wayland 键盘来源检查候选窗在缩放、DPR、滚动后的实际位置 | Qt IME 和真实 fcitx5 平台插件提交／取消／中英切换通过；关闭时清除 composition 已回归；高级 query 和物理键盘／候选窗视觉证据尚缺 |
| 文档文本 accessibility | 在保持 semantic controls/focus tree 的基础上实现文档文本、选择、caret 的 Qt accessibility bridge，并以可用读屏器验证 | 基础角色／名称／parent／键盘 focus 通过；文档全文 text interface 未实现，Orca 不可用 |

这些条件属于 Core runtime、我们自己的 bridge 和后续完整文档 integration。
本轮没有证据表明 Qt Quick 无法合理承担这些边界。Android kit 不可用属于
平台验证覆盖缺口，不构成 QML 架构失败。

## 技术依据

- 同一真实文档 session 在滚动、缩放、重绘、DPR 变化和编辑期间保持打开；
  native pixels 经 C++ cache/IPC/texture 进入 Scene Graph，不经过 scripting
  image decode，不使用 `QQuickPaintedItem`。
- fcitx5 实际 Qt 平台插件将拼音 composition 和候选提交送入自定义
  DocumentView，再进入 LibreOffice 文档；不是普通 QML TextInput 的替代证明。
- 同一 Command 在 toolbar、menu、context menu、keyboard 和 palette 被触发，
  enabled/checked/value 由真实 UNO callback 更新。快捷键意图进入串行 backend，
  避免 GUI 回调滞后把快速复制导向 LibreOffice 内部剪贴板。
- lazy 100,000 × 100 table、101,000-node tree、50,000 styles 和 100,000
  properties 使用 Qt Quick 虚拟化／复用；没有为一千万 cells 创建 QML objects。
- LO Modern 与 Material 3 实验皮肤、light/dark、三种 density 和三档宽度共享
  semantic components 及同一 command model。
- 原生退出崩溃、标准 Kit loop 的快速输入乱序、系统 unipoll 提前返回都保留了
  失败记录。通过分离进程、正确 main-loop 初始化和操作顺序解决了 lab 中的
  可修复部分，未把它们归咎于 QML。

## Widgets 的地位

不建立第二套主 frontend，不预先做 Widgets prototype。本轮没有留下无法合理
解决的 Qt Quick 关键失败，故未触发 Widgets baseline。
只有未来出现可重复的关键 QML 失败，并由最小 QWidget + 同一 LOK runtime
对照证明 Widgets 能解决而 Qt Quick 无法合理解决时，才重新开启该讨论。

## 后果和范围限制

本轮停在可运行 lab、报告、ADR 和本地 commits。Flutter prototype、旧 wrapper、
历史 checkout 和旧 runtime 保留。没有启动 Writer/Calc/Impress 重写，没有
DrawingLayer renderer、完整 mobile app、插件／Agent/MCP、最终 installer 或
大规模 LibreOffice build。未来 DrawingLayer → display list → GPU renderer
独立立项，当前 `paintTile` + Scene Graph 足以支撑这次决策。

上述条件完成并取得对应证据后，才能把状态升级为无条件 **ACCEPT**。
