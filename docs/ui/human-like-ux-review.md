# Human-like black-box UX review

状态：**OBSERVED / PARTIAL / SAFETY-STOPPED**。本工作流用于观察生产 Writer 的真实用户体验，不能替代
Qt Test、ODF/OOXML oracle、LibreOfficeKit runtime contract 或 Human 产品验收。

## 证据边界

黑盒 UX Reviewer 只看生产界面，并只通过屏幕上可发现的菜单、工具栏、对话框、鼠标和键盘操作。
进入 Reviewer 角色后，直到观察报告封存前不得读取实现、覆盖表或测试；不得调用
`DocumentSession`、UNO、LOK、测试辅助 API 或 Design Lab fixture，也不得根据源码存在某个方法推定功能可用。

Developer 阶段只能在报告封存后开始。Developer 可以读取源码、定位原因和修复，但不能用“代码已经实现”
推翻实际观察到的失败。两类证据分开记录：

- UX evidence：入口可发现性、操作步骤、屏幕反馈、任务是否完成、截图和最终用户文件。
- correctness evidence：Qt Test、native callback、history/dirty、保存重开、ODF/OOXML/PDF oracle 和故障路径。

UX 观察不得宣称数据正确性；自动化测试也不得宣称普通用户能够发现并完成该工作流。

## 执行安全门

实际走查需要 Human 对当次执行环境的明确授权。Human 可以指定专用可丢弃 VM，也可以明确授权当前
KDE Plasma / Wayland 桌面上的有界产品走查；后者不是批量 GUI/CTest、native Fcitx 或任意桌面自动化的
通用许可。无论采用哪种环境，都必须使用受控 fixture、应用专用 LibreOffice profile 和独立 evidence root。

宿主桌面走查还必须同时满足：

- 只定位、聚焦、截图和输入到精确 PID 对应的 LibreOffice Modern 产品窗口；
- 每次输入前验证产品 frame 仍为 active/showing，所有坐标仍位于其 screen extents 内；
- 截图必须绑定稳定产品窗口身份，`activewindow` 本身不是所有权证明；
- 不启动、替换、重载、配置或通过 D-Bus 改变宿主 Fcitx，不改变全局 KDE/Wayland 环境；
- 不操作其它用户窗口；一旦截图或输入命中其它窗口，立即停止当次 GUI 走查并保留私密事故证据；
- 私密误抓不得进入 publishable screenshot、manifest、Git 或外部 Reviewer 材料。

专用 VM 仍是更强隔离的可选路径；采用时继续记录 VM UUID、immutable base / disposable overlay、guest-only
display/input 和无宿主 session/profile/directory passthrough。脚本 marker、`offscreen`、CTest
`RESOURCE_LOCK` 或 scope cleanup 都不是桌面/Fcitx 隔离证明。

## 首次 Human 授权宿主桌面走查（2026-10-23）

source `5d92b7dd4f2c00adc463a56faf27d3f195168a4e` 使用生产 binary、manifest-bound LibreOffice
25.8.3.2 runtime 和 run-owned profile 实际启动。Tester 在读取实现前观察并封存了两步：

- 启动页真实显示 Classic menubar、两条 toolbar、collapsed Sidebar rail 和 statusbar，但标题仍是
  `LibreOffice Modern · Foundation & Design Lab`，初始状态是 `Foundation validation`；
- 可见 `New` toolbar 按钮的一次真实 mouse click 成功建立 live LOK Writer，页面、caret、字体/字号、页码与
  word/character 状态出现。

随后 `Spectacle --activewindow` 因桌面焦点变化误抓到 Chrome。下一次 AT-SPI keyboard 操作先验证产品
frame 的 ACTIVE state，验证失败后没有发送任何输入；走查按 Human 规则立即结束。误抓保留在 ignored、
mode-0600、明确禁止发布的 evidence 中；宿主 Fcitx PID/start/command 前后不变，且本次没有 Fcitx D-Bus
查询或 mutation。可发布受控截图为
`.local/human-ux-review-20261023-01/screenshots/01-launch-classic.png` 和
`02-new-document.png`；完整 source-blind 报告位于同目录 `ux-tester-report.md`，均不随 clone 分发。

因此 UX-01 为 `OBSERVED / PASS with P2 findings`；UX-02 至 UX-08 的实际正文操作、保存和输出均为
`NOT RUN`，不得从现有自动化结果补写为 UX PASS。下一次宿主桌面走查必须先用稳定窗口 identity 完成截图，
不能继续依赖 `activewindow`。

## 当前工具能力审计（2026-10-23）

| 能力 | 当前事实 | 结论 |
| --- | --- | --- |
| Hypervisor | QEMU 11.1.1、libvirt 12.7.0、`virt-install` 与可读写 `/dev/kvm` 可用 | 可作为后续专用 VM 基础 |
| Guest display clients | `spicy`、`gvncviewer` 可用 | 专用 VM 仍可作为更强隔离的后继路径，但不是 Human 本次授权的前置条件 |
| Capture tools | `spectacle` 可用 | 已证明 `activewindow` 会受桌面焦点竞争影响；后继必须绑定稳定产品窗口身份 |
| Input tools | AT-SPI 可按 PID、active state 和 screen extents fail closed；本机 `xdotool`/`ydotool`/`wtype` 不可用 | `New` mouse click 已实际成功；keyboard 因 active guard 失败而未发送 |
| Existing VMs | system libvirt 有四个已关闭的未知用户 domain；qemu session 无 domain | 既有 domain 全部受保护、未授权、不可复用 |
| Existing test harness | private bus/XDG/KWin/Fcitx harness 面向测试进程 | 不是 VM 级黑盒桌面，且 host zero-interference 尚未验证 |
| Codex UI control | 浏览器控制不提供 native-computer control；本次使用系统 AT-SPI + Spectacle | 输入 guard 有效，截图 ownership 仍需修复后才能继续完整走查 |

VM 路径若以后单独获批，可验证当前 QEMU 的 public QMP display/input 能力，或使用只暴露该 guest 的
VNC/SPICE endpoint。宿主路径则必须先补齐稳定 product-window screenshot ownership。两种控制层都只能产生
目标桌面或产品窗口的 screen、mouse 和 keyboard 事件，不能调用应用内部接口；不得用未验证的 ownership
脚本给出虚假安全结论。

## Source-blind 执行协议

1. Developer 先准备受控空白文档、图片资产和 run-owned 输出目录，但不提供功能覆盖表或实现提示。
2. Reviewer 使用不继承 Developer 实现上下文的独立阶段，只得到产品目标、任务卡、Classic 25.8.3.2
   固定参考身份和启动入口；观察报告封存前不得读取仓库实现。
3. Reviewer 从屏幕自行寻找入口；允许普通用户会尝试的菜单浏览、工具栏、快捷键和对话框操作。
4. 每个任务使用有界探索：记录尝试过的可见入口，不用内部捷径把失败改写成成功。
5. 操作前、关键反馈、失败点和最终结果分别截图；记录可复现的 mouse/key steps。
6. 报告连同 source/runtime/run manifest 和所有文件 SHA256 封存后，才切换到 Developer 角色。
7. 修复后使用新的 run-owned profile/evidence root 复测；VM 模式另用新的 disposable overlay。原始失败证据继续保留。

## 首轮八项用户任务

每项都必须记录：用户预期、实际可见入口、完整操作步骤、是否无需猜测、反馈是否清楚、功能断点、
截图 ID、复现步骤，以及最终 run-owned 文档/输出结果。

| ID | 用户任务 | 黑盒完成条件 |
| --- | --- | --- |
| UX-01 | 启动并创建文档 | 从生产入口到可输入的空白 Writer；能判断文档已就绪 |
| UX-02 | 输入和编辑普通文本 | 输入两段英文，选择/更正文字，执行 Undo/Redo；屏幕反馈和最终正文一致 |
| UX-03 | 修改字体、字号、段落 | 只从可见 Classic 入口改变选区字体、字号和一种常用段落属性，并可看出当前状态 |
| UX-04 | 插入和编辑表格 | 插入 2×2 表格、填写四格，并完成一种可发现的结构编辑；最终文档保持可编辑 |
| UX-05 | 插入图片并调整布局 | 从受控 PNG 插入，尝试可发现的 resize 与 layout/wrap；记录不可发现或未实现的边界 |
| UX-06 | 查找与替换 | 查找一个重复词并替换；确认范围、计数/反馈及正文结果，而非调用内部 search API |
| UX-07 | 保存、关闭、重新打开 | 保存到 run-owned 路径，关闭并通过生产 UI 重开；内容和可见格式保持 |
| UX-08 | 导出 PDF | 从生产 UI 导出到 run-owned 路径，并在同一授权环境中独立打开/检查页数和可见内容 |

任务卡不预告按钮名称、命令 ID、对话框控件路径或当前实现状态。标准快捷键可以作为普通用户的独立尝试，
但必须同时记录界面是否提供可发现入口；快捷键成功不能自动消除入口缺失的 UX 问题。

## 视觉对照

参考是固定 LibreOffice Writer 25.8.3.2 Classic，记录其 build identity、theme、viewport、DPR、locale、
zoom、icon set 和 Sidebar/ruler 状态。与 Modern 对照时优先检查：

- menubar、Standard/Formatting toolbars 的结构、溢出和状态反馈；
- collapsed/expanded Sidebar、horizontal/vertical ruler 和 canvas allocation；
- 页面位置、缩放、焦点、键盘导航、dialog/popup 边界和 status feedback；
- 图标身份、disabled/checked/pressed/focus，以及任务进行中/成功/失败的可见反馈。

跨 toolkit 的 raw pixel equality 不能单独决定 PASS。先报告会改变普通任务结果、入口发现或内容区域的
结构性差异，再记录轻微像素差异。现有 same-machine reference 使用 tag-matched resources，但 Dev build
revision 与 release tag 并非完整二进制等价；每次对照必须保留这个限定。

## 结果、严重度与证据

- `P0`：数据丢失、不可恢复或严重安全问题；立即停止相关路径。
- `P1`：八项核心任务之一无法完成，或结果不可信。
- `P2`：任务可完成，但入口、反馈、焦点或步骤明显不合理。
- `P3`：轻微视觉或易用性问题。

单次观察记录至少包含：scenario ID、source/runtime、授权环境与目标窗口 identity、环境参数、用户预期、可见入口、
精确输入步骤、发现性判断、反馈、最终结果、severity、截图 SHA256、输出文档/PDF SHA256 和 Reviewer 报告 SHA256。
publishable manifest 不得包含宿主私人路径、个人文档、cookies、credentials、输入历史或 run 外任意用户数据。

状态只使用：`PREPARED`（方案就绪）、`NOT RUN`（未执行）、`OBSERVED`（黑盒观察封存）、
`DEVELOPER VERIFIED`（根因/修复另有工程证据）、`HUMAN-GATED`（等待具体运行授权）。没有截图和真实输入证据时，
不得使用 `OBSERVED`。

Human-like UX Review 在有意义的 Product Batch 结束或重要 GUI Milestone 前执行，不是逐 Task 门禁，也不替代
固定外部 Reviewer。授权环境或可靠控制通道暂不可用时，只将 UX claim 保持 `NOT RUN / HUMAN-GATED`，其它安全
READY 源码工作继续。
