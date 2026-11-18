# Human-like black-box UX review

状态：**OBSERVED / PARTIAL / PRIVATE-DESKTOP**。本工作流用于观察生产 Writer 的真实用户体验，不能替代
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

实际走查需要 Human 对当次执行环境的明确授权。Human 可以指定专用可丢弃 VM，也可以授权仓库 harness
创建测试自有的 private KWin/Wayland session。两者都必须使用受控 fixture、应用专用 LibreOffice profile
和独立 evidence root。Human 正在使用的宿主活动窗口绝不是默认截图或输入目标。

private-session 走查必须同时满足：

- 由 `run-isolated-gui-tests.py --gui-only` 创建并记录 private bus、XDG roots、HOME、LibreOffice profile、
  virtual KWin socket、run-owned product process 和 evidence root；
- mouse/keyboard 只能经该 private KWin 的 owned EIS channel 注入，截图只能来自 private display；
- private `Spectacle` 的 active window 只指 private display 中的 run-owned product，不得调用宿主
  `activewindow` 或控制宿主焦点；
- `--gui-only` 不启动 Fcitx；不得启动、替换、重载、配置或通过 D-Bus 改变宿主 Fcitx；
- harness 不访问宿主 session bus，也不修改全局 KDE/Wayland 环境；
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

该 run 因此只证明 UX-01 为 `OBSERVED / PASS with P2 findings`；后继 private-session 证据不能抹掉这次
误抓，也不能把宿主 `activewindow` 恢复成允许的控制方式。

## 测试自有 private desktop 用户旅程（2026-10-23）

后继走查通过 `run-isolated-gui-tests.py --gui-only --human-authorized-active-host` 创建测试自有的 private
bus、XDG/HOME、LibreOffice profile、virtual KWin/Wayland socket、EIS input channel 和 Spectacle capture
target。run manifest 明确 `privateFcitxExpected=false`；没有启动或发现 Fcitx 服务，没有访问宿主 session
bus，没有截取宿主活动窗口。`hostZeroInterferenceVerified=false` 仍被保留，因为 gui-only 模式刻意不查询
宿主；它证明的是不以宿主为目标，不是对宿主做过侵入式零干扰检测。

Reviewer 以连续普通用户旅程而非单个测试函数操作生产 Writer：

| ID | 状态 | 实际观察和边界 |
| --- | --- | --- |
| UX-01 | OBSERVED | 从生产启动页点击可见 New，建立空白 Writer；两条 Classic toolbar、collapsed Sidebar、ruler 区与页面可见。旧标题带 `Foundation & Design Lab`，source `223630f` 已改为 `LibreOffice Modern Writer` 并由 private production PNG 复验。 |
| UX-02 | OBSERVED | 输入两段英文，真实选择、更正、Undo、Redo；屏幕正文与最终文档一致。 |
| UX-03 | OBSERVED | 从 Formatting toolbar 将选区改为 Liberation Sans、16 pt、Bold，并通过可见段落入口居中；状态和正文有反馈。 |
| UX-04 | OBSERVED | 从生产 Writer 中可见的 Table > Insert > Insert Rows Below 完成一项结构编辑；第三行在画布中出现，随后通过可见 Save / Undo / Redo / File > Close / Open 闭环。ODF oracle 确认行数 `2 → 3 → 2 → 3`，重开仍为 3 行且原单元格文字保持。 |
| UX-05 | OBSERVED / P2 CLOSED | 通过可见 Image 入口插入受控 PNG，再从 Format 菜单设为 Wrap Before 与 Anchor to Paragraph。后继 private production journey 直接点选图片、观察八个手柄、拖动右下手柄，并通过可见 Save / Undo / Redo / File > Close / Open 完成保存重开。ODF 独立检查确认尺寸、history、正文、anchor 和 embedded PNG pixels。source `5dcf271` 以 native Undo history 区分一次真实 Wrap mutation 与已是当前模式的 no-op；DPR1/DPR2 production QML 均确认应用后不再显示“completion was not confirmed”假警告。同一 source 的 private-KWin 黑盒 journey `20261030-055845-aba7ff980e` 又从可见 Image、文件对话框、Format > Wrap > Before、Anchor > To Paragraph 走到 Save；10 张 production PNG 无假警告，独立 ODF oracle 为 `style:wrap="left"` 和一个 embedded PNG。未知/超时结果仍保留 dirty 保护。 |
| UX-06 | OBSERVED | 从真实 Standard toolbar Find and Replace 入口将 `workflow` 替换为 `journey`，看到完成反馈并保存；ODT 独立检查前者 0 次、后者 1 次。 |
| UX-07 | OBSERVED | 保存到 run-owned ODT，再通过生产 Open 对话框重开；可见 Writer 页面和内容恢复。完成判断不使用焦点作为伪 oracle。 |
| UX-08 | OBSERVED | 通过生产 PDF export 与文件对话框输出 PDF；独立检查为一页且包含 `Plain English editing journey.`。 |

当前没有观察到 P0/P1。source `49b78d0` 的后继 private production journey 已实际看到 horizontal ruler
inch ticks，并完成首末页导航、关闭与重开，因此先前“只有空白 ruler 区”的观察已由真实 GUI 修复证据闭合。
按普通用户影响排序的开放问题是：horizontal interactive markers 仍缺失；官方默认
`VerticalRuler=false`，因此 vertical ruler 不再作为默认表面缺失。source `22ea590` 又移除
desktop menubar 根 popup 的自造标题行，Format 的 33 项根结构在 1280×900 不再需要
滚动，因而 Wrap/Anchor 可直接发现；但 nested 菜单仍是 Back/title page，真实侧向
cascade 视觉／交互保持 PARTIAL。图片 Wrap 的假警告与 1280 px toolbar overflow 已由后继
exact-source production evidence 闭合，不再列为开放发现。
这些发现是后续 GUI-first 调度输入，不因后台已有命令或单测而自动视为完成。

authoring evidence 为 `.local/human-ux-isolated-runs/20261023-095245-7ffee8d5f3`；保存为
`20261023-095934-eeefff23f3`；首次 open/PDF 为 `20261023-101302-853a34e2f9`；Find/Replace 为
`20261023-104422-c742ede787`，其前一轮 open/PDF 为 `20261023-102532-275bc260da`；图片旅程为
`20261023-103456-3d0caba01e`；selected-image resize 旅程为
`.local/human-ux-image-resize-journey-runs/20261023-121107-b383dcdab4`；表格结构旅程为
`.local/human-ux-table-journey-runs/20261023-132907-99a1af65a5`；horizontal ruler 修复后 journey 为
`.local/human-ux-ruler-exact-runs/20261025-210007-0b6cb0a7f8`；Wrap feedback 修复后的连续图片旅程为
`.local/human-ux-image-wrap-confirmation-runs/20261030-055845-aba7ff980e`。这些目录保持 ignored，包含实际 PNG、run manifest 和受控输出；路径只作为
本机可追溯证据，不冒充 clone 中可恢复的发布材料。

### Toolbar overflow 连续生产旅程（2026-10-26）

toolbar popup patch（后提交为 `a652c3f752854ac183b90c774d4f326d92bc3271`）使用同一 private
KWin/Wayland、owned EIS 与 private Spectacle 通道执行了一次 bounded 连续旅程。Reviewer 从生产屏幕
发现两条可见 `More commands`，依次打开 Standard overflow、点击真实 Comment、取消真实 dialog，
再打开 Formatting overflow、执行 Increase Paragraph Spacing、观察 Undo 可用并撤销。过程中没有调用
DocumentSession/UNO/LOK 或 Design Lab，没有启动 Fcitx，也没有捕获/控制宿主活动窗口。

首轮 `.local/human-ux-toolbar-overflow-runs/20261026-011136-7cae193e78` 因四个 Formatting 行只暴露
模糊的 `Increase`/`Decrease` Accessible name 判为失败；这项实际可发现性问题没有被视觉截图 PASS
覆盖。修复后 `.local/human-ux-toolbar-overflow-runs/20261026-011718-725b958e7a` 为 `OBSERVED`，包含
六个实际 mouse step、六张生产 PNG 和 manifest。Comment dialog 与 paragraph-spacing mutation/Undo 都从
屏幕入口完成；后继 exact DPR1/DPR2 correctness matrix 各 **187/188**，唯一失败为独立 Save As picker。

Undo 后 statusbar 显示 `state unknown — save to confirm`，记录为 P2 保守反馈边界：任务可完成且不会漏报
未保存修改，但 clean history 的反馈不够明确。它不在本次低风险视觉修复中通过直接清除 dirty 来解决。
overflow popup 右上附近短暂残留的 `More commands` tooltip 记录为 P3；两项均不阻止当前 0→70 GUI
工作流继续推进。

### Classic holistic startup / formatting journey（2026-10-27）

source-blind run `20261027-034625-006ae22a96` 从生产启动页连续完成 New、英文输入、字体、字号、
Bold、Undo/Redo、Center 以及 Edit/Insert/Table 菜单浏览，随后在屏幕 `Insert Table...` 与 AT-SPI
`Table` 的同一 row 上停止并封存报告。Developer 阶段确认菜单视觉与语义名称来自不同 label source；
source `c97d421` 统一两者，并把 separator 从可操作语义中忽略。

exact run `20261027-040826-a0038e9ed5` 使用同一 private KWin/EIS/Spectacle 通道，成功按
`Insert Table...` 定位并完成 2×2 表格插入、三格文字输入、Save As、ODT 文件生成和 Close。独立
ZIP/XML 检查为 1 table / 4 cells，正文包含受控输入；AT-SPI dump 的 mismatch 已消失，separator 的
错误实现状态名称由 6 项降为 0。21 张生产 PNG、ODT、run manifest 与报告留在 ignored evidence；
报告 SHA256 为 `2dd503182fa3ea52c23a2a60c3517783bb834cba254f8afb60aa5ee5c080bf7a`。

本次 source 的 reopen/PDF 保持 **NOT RUN**：系统 Open dialog 属于独立辅助进程，driver 找到了屏幕和
文件 row，但沿用了主应用的 window-decoration 坐标补偿，未完成激活。没有改用内部 open API、坐标猜测
或 Tab 猜测制造通过；早期定位失败和后续 driver failure 全部保留。截图还显示 English application 与
中文 system picker 混合语言，先作为 P2 candidate，待同机官方 Writer/private-session 对照确定 ownership。

### Full-screen checkpoint 后的 holistic journey（2026-10-30）

source-blind private run `20261030-165059-73e660bc53` 再次从生产启动页连续使用可见 GUI：New、英文输入、
选区、font family、font size、Bold、Undo/Redo、Center、Edit/Insert/Table 菜单、Insert Table 对话框、
2×2 表格三格输入、Save 和 Close 均完成。它使用 run-owned bus/XDG/HOME/profile/KWin/EIS/Spectacle，
未启动或观察 Fcitx，也未捕获宿主活动窗口。实际保存的受控 ODT 留在 ignored evidence。

本轮未观察到 P0/P1，但封存了一个明确 P2：旧 Insert Table 对话框只显示 Rows/Columns 和一段“尚未实现”
说明，缺少官方 General/Options 层级。Developer 阶段依据 Writer 25.8.3.2 `inserttable.ui` 与
`instable.cxx`，由 source `e724c53` 补齐 Name 和四个 Options 的真实可见结构；没有 typed contract 的字段
保持 disabled，Styles 按官方 LOK 分支隐藏。后继 exact production-QML evidence 覆盖英文、中文、暗色、
高对比、390/800/1280/1440 宽度，未见裁剪；真实插表、保存重开与 ODF oracle 仍通过。

Close 后的 Open 仍为本轮 **NOT RUN**：KDE Open dialog 显示了受控文件与可见“打开”按钮，但 private
AT-SPI 没有暴露可可靠匹配的 button identity，driver 在发送猜测坐标或 Tab 之前停止。因此它是
external-dialog automation boundary，不被改写成产品 Open P1，也不引用历史 Open PASS 冒充本轮结果。

### Classic holistic startup / save journey（2026-11-03）

source `389326c10ef81cd284b1fcccef951155c58fd0df` 的 source-blind private-KWin journey
`20261103-053613-59ff89d34d` 只通过 production 屏幕、鼠标和键盘连续完成 New、英文输入、文本选区、
字体/字号、Bold、Undo/Redo、Center、Edit/Insert/Table 菜单、Insert Table、2×2 表格编辑、Save 与 Close。
受控 ODT SHA256 为 `596da97aca27ba3dd361f5ac54e20e8ccaf2d3e72f828ddd6695c02541a764e0`；本轮没有用内部
DocumentSession/UNO/LOK 或 Design Lab 捷径，也没有启动或观察 Fcitx。未观察到 P0/P1。

观察封存后确认一个 P2：无文档启动状态仍显示 `Foundation validation`，中央提示使用开发者措辞。
后继 source `7819e81c9e9c5a90a6f95516a84fd7dc9b05e157` 改为普通用户可理解的 no-document 状态和
New/Open 行动提示。exact private-KWin production 截图
`.local/startup-state-task/exact-production/20261103-055312-b23a0351e5/evidence/classic-production-startup.png`
SHA256 为 `96954229bc840b9e873f1c647762b14bac513ac05d63c077f0d6a195fb8bf2d1`，并由 DPR1/DPR2
runtime translation / Accessible workflow 各 **3/3 PASS** 支撑。

Close 后的 Open 步骤因 external KDE dialog 没有暴露预期 AT-SPI button identity 而停止。该 driver 边界
保留为负证据，不推翻历史 Open 产品验证，也不能冒充本轮 reopen/PDF PASS。完整八项 journey 与 Human/
固定 Reviewer 视觉验收继续 **PARTIAL / REVIEW_PENDING**。

### Direct editable startup journey（2026-11-03）

exact source `c533fbe1f455fe97dfdb49b8b2144fdd28c7e779` 的 private-KWin run
`20261103-064932-4f826c1ac5` 从无参数的真实生产入口启动，没有点击 New，也没有调用
DocumentSession/UNO/LOK 或 Design Lab。Tester 等待真实 `Page 1 of 1` 状态后，观察到
`Untitled 1 — LibreOffice Modern Writer`、页面、插入光标、Default Paragraph Style、
Liberation Serif / 12 pt 和已聚焦的 Writer canvas。经 private EIS 直接输入
`Startup typing probe` 后，截图中正文可见，状态栏显示 `3 words, 20 characters`，
且 `focusRequiredCanvasClick=false`。

实际 PNG 位于 ignored run-owned evidence，SHA256 为
`fbeb65fc0d09995ee5d299736083c37fd9e117fb157c5461167f30fc9991869d`。harness 拥有 private
bus/XDG/HOME/profile/KWin/EIS/Spectacle，没有启动或观察 Fcitx，也没有捕获宿主活动窗口。
三次早期探针在 native page ready 前读取 focus 而得到 false，作为同步负证据保留；
加入页状态等待后的 exact run 无需补点画布。本次只证明启动后立即可输入的有界
workflow，完整八项 journey 和 Human/固定 Reviewer 视觉验收仍为
**PARTIAL / REVIEW_PENDING**。

### 显式文件启动的生产复查（2026-11-18）

旧 source `d456421` 通过文件参数启动，已显示 `Page 1 of 1`，但第一次输入仍需点正文。
source `145f55e` 按被接受的文档 epoch 在 ready 时聚焦画布，文件打开路径不再次请求顶层窗口激活。
私有生产窗口复查了可写 ODT 直接输入并保存、新建、只读、DOCX 直接输入和从 Recent Documents
重开。独立 ZIP/XML 验证了保存的可写 ODT 文本，readonly 副本字节未变。精确 DPR1/DPR2 新用例均
验证旧 epoch 的焦点请求不能抢走后来文档的焦点。证据位于 ignored
`.local/classic-file-startup-focus-candidate/verification.json`。

## 当前工具能力审计（2026-10-23）

| 能力 | 当前事实 | 结论 |
| --- | --- | --- |
| Hypervisor | QEMU 11.1.1、libvirt 12.7.0、`virt-install` 与可读写 `/dev/kvm` 可用 | 可作为后续专用 VM 基础 |
| Guest display clients | `spicy`、`gvncviewer` 可用 | 专用 VM 仍可作为更强隔离的后继路径，但不是 Human 本次授权的前置条件 |
| Capture tools | private `spectacle` 可用 | private display 的 active window 是 run-owned product；宿主 `activewindow` 继续禁止 |
| Input tools | private KWin EIS helper 可用 | mouse/keyboard 仅进入 run-owned virtual compositor；不操作宿主焦点或输入法 |
| Existing VMs | system libvirt 有四个已关闭的未知用户 domain；qemu session 无 domain | 既有 domain 全部受保护、未授权、不可复用 |
| Existing test harness | private bus/XDG/KWin harness 可运行 `--gui-only` | 已完成连续 production journey；无 Fcitx，host zero-interference 仍不作侵入式声明 |
| Codex UI control | 浏览器控制不提供 native-computer control | 本流程复用 private compositor 的 EIS 与 private Spectacle，不依赖宿主窗口控制 |

VM 路径仍可作为更强隔离的可选方案。当前默认路径是 run-owned private compositor；两种控制层都只能产生
目标桌面或产品窗口的 screen、mouse 和 keyboard 事件，不能调用应用内部接口，也不能以 private display
替代 Writer 数据正确性测试。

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
