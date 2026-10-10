# Classic 自主迭代试验 01：标准工具栏官方图标

日期：2026-10-10。结论：**本轮局部修复通过；完整 Classic 视觉复刻尚未完成**。
只执行一次发现、核实、修改、测试、截图和评估闭环，结束后等待 Human 确认。
架构继续 **ACCEPT WITH CONDITIONS**。

## 工作起点与权限

基线为 `1b40147c488fd574444c18c226ec0ede75fbc1e5`，候选分支
`refactor/promote-qt-root`，起始工作区干净。独立工作分支为
`codex/classic-standard-icons-trial`。实际读取五份指定 UI/集成文档、当前 QML、
CMake、命令覆盖及测试，并通过 GitHub 连接器读取已经发布的
`6ba31e0f28141c5eb369b507ddc15a98d9c6ca8e/manifest.json`，查看其真实 Writer PNG。

本地实现提交：`ee77a3c3f2766f9a70dc2cd8483d9201ac86a209`。最终报告后续提交
仅补充证据与结论；最终截图和 compiled source SHA 均对应此实现提交。

本轮只做本地提交，不 push、不更新 PR、不合并 main，不修改 ui-previews。
远端只读核对时 main=`3b9c666`、候选=`1b40147`、ui-previews=`de5ab49`。
原 Flutter checkout 的 8 项 tracked 修改和 2 项 untracked 仍保留；没有覆盖、
清理或删除旧 checkout、已有 worktree、原始截图或个人文档。

## 参考来源与证据边界

- [官方 Standard XML](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/standardbar.xml)：默认 32 个命令槽、顺序和分隔符。
- [官方 Formatting XML](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/textobjectbar.xml)：对照第二行，保持本轮范围。
- [Colibre SVG](https://github.com/LibreOffice/core/tree/libreoffice-25.8.3.2/icon-themes/colibre_svg) 与 [Dark SVG](https://github.com/LibreOffice/core/tree/libreoffice-25.8.3.2/icon-themes/colibre_dark_svg)：本轮采用原始图标。
- [原始图标授权说明](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/icon-themes/colibre_svg/COPYING-ICONS)：CC0；保留 notice 和上游 README。
- 本机实际运行 **LibreOfficeDev Writer 25.8.3.2.0**，build
  `f48bd21eb74b0791477f054da186b072e103d642`，GTK3/X11，英文，Classic，
  Colibre small，独立 profile，仅打开仓库生成的八页 ODT。

正式发布 tag 对应 `8ca8d55c161d602844f5428fa4b58097424e324e`；本机已验证
Dev runtime 与它的 revision 不同。没有把 Dev 版本号当成发布二进制身份。
上游比较列出的差异为 configure.ac 及 dictionaries/helpcontent2/translations
submodule revision；参考 revision 调查 JSON 单独保留，未声称相同父提交或完整二进制等价。
安装目录里的 Standard/Formatting XML 与发布 tag **SHA256 完全一致**；
64 个 SVG 也逐一从 pinned 上游 URL 读取并逐字节匹配。上述证据足以判断本轮
选定的图标差异，但不证明不同 revision 的全部运行行为相同。官方发行包二进制的
完整视觉验收 **NOT RUN**，保持明确边界。

参考截图仅捕获已核对 PID/profile/标题的自有 Writer 客户区，1280×800 pixels；
没有截整个桌面。GTK 与 Qt 为不同 toolkit，官方窗口有效 UI scale 没有程序化测量，
因此不计算跨 toolkit 的全屏像素误差或宣称像素级 parity。

## 发现与选题

| 真实差异 | 分类 | 本轮处理 |
| --- | --- | --- |
| Standard 使用 `Fi/Sp/Ch/Te`、箭头、字样等占位，官方使用 Colibre 图标 | 视觉占位 | 选定修复全部 32 个原有位置 |
| Formatting 的多个按钮仍为字母，样式/字体字段是 disabled fixtures | 视觉占位与功能缺失 | 保留并记录 |
| 菜单/工具栏每个按钮常态有圆角外框，官方普通工具栏按钮常态较平 | 视觉差异 | 下一项候选 |
| 品牌栏、文档 tabs、实验导航占据额外高度 | 原型结构差异 | 未修改 |
| 标尺、状态栏详细信息、侧栏及复杂弹窗尚不完整 | 功能/结构缺口 | 未宣称实现 |
| Export/Print/复杂插入等 disabled | 未实现入口 | 图标改变不等于接线或功能实现 |

优先图标的理由：官方资源与实际窗口互相印证；32 个位置已经存在；无需猜 UNO
参数或更改引擎；可通过资源完整性、加载状态及真实截图验证，风险低且差异清晰。

## 实现与评价

- 从已验证 Core 的 `images_colibre_svg.zip` 和 `images_colibre_dark_svg.zip`
  提取可见 Standard 图标；遵循包内 `links.txt`，例如 OpenFromWriter → Open、
  InsertObjectChart → DrawChart。记录 pack/alias/file SHA256 和 pinned URL 于
  [classic-icon-sources.json](classic-icon-sources.json)，未生成另一份 Command Registry。
- 增加 `scripts/ui/extract-classic-icons.py`，检查 exact 已验证 build，离线可重复提取。
  两次提取 66 个产物哈希不变；系统 26.8 runtime 被拒绝且没有写入产物。
- `LmButton` 使用已有 Button `icon.source`，保留文字按钮尺寸计算、标签裁剪检查、
  tooltip、可访问名称、键盘焦点、pressed 和 disabled 状态。SVG 为 16 logical px，
  sourceSize 随实际 Qt DPR 调整，避免只用 16px 位图放大。
- 仅 Standard 设置官方图标；两份工具栏的命令顺序、Registry、编辑/保存/渲染 C++
  均没有改动。未实现项仍 disabled，原真实命令继续原路径。
- CMake 将 64 SVG 放进现有 QML resource prefix；源码加载与编译后的 qrc 应用均验证。

图标身份从 **0/32 原始 Colibre → 32/32**；light/dark 合计 **64/64** 上游字节匹配。
这是资源身份指标，不是“Writer 功能完成率”或“整体 UI 相似度”。同条件 Qt 前后
1280×800 截图的正文矩形 `(0,236)–(1280,758)` 像素相同；新图标没有覆盖正文。

实际查看 PNG 后确认：常用 Open/Save/Cut/Copy/Paste、搜索/插入等辨识符与官方
资源一致，文字占位问题已改善。控件底板、工具栏密度/overflow、split arrows、
Formatting 占位仍不同；disabled 图标采用 Qt opacity，而非完整 VCL grayscale。
这些差距没有因本轮成功而消失，也没有以“更现代”为理由更改 Classic 目标。

## 实际执行的验证

| 验证 | 结果 |
| --- | --- |
| configure + 全部 application/helper/QML/测试目标 build | PASS，`out/migration-verification` |
| 完整 CTest | **13/13，165.81 秒**，0 failed，未删测试或制造 skip |
| Design Lab 全量 | **8/8**；保留原矩阵，增加 Standard icon states |
| Classic 96 组合 | 两皮肤 × 三密度 × 两明暗 × 四 viewport × 两语言；32 图标每次 Ready/哈希/尺寸/裁剪/a11y 检查 |
| native runtime 文档回归 | **13/13** |
| render / logic hardening | **10/10、13/13** |
| Foundation / Input / Accessibility / Save UI | **10/10、11/11、8/8、6/6** |
| actual Qt offscreen DPR 1.25 / 2.5 专项 | 各 **4/4**；focus/hover/pressed/disabled/高对比与真实 Writer 三 viewport × 三 zoom |
| Wayland 编译后应用及 Design Lab smoke | PASS；实际查看 qrc 图标与真实文档 frame |
| 64 SVG 上游核验、重复提取及错误 runtime 拒绝 | PASS |
| Evidence Publisher 完整 dry-run | PASS；DPR 1/2 各 **8/8**，各 **219 PNG**，合计 **438**；16 张精选图与 manifest 哈希验证，published=false |
| 相同测试流程的前后真实画布截图 | 基线与最终各 **4/4**，均 1280×800、DPR 1；最终 source SHA=`ee77a3c`，正文像素相同 |

专项结果包含 init/cleanup，不把它们当额外功能。QML warnings 为零；历史 runtime
的 libcurl version-info native warning 仍可能出现，不混称成 0 native warnings。
offscreen DPR 测试是实际 Qt 软件渲染，不能等同物理高 DPI 显示器。未新增 Vulkan、
真实 Android 或发行依赖验收；已有架构条件保持。

## 保留的失败证据

ignored `.local/classic-iteration-01/` 保留以下尝试，后续 PASS 不覆盖原记录：

1. 官方 runtime 使用 VCL `gen` 启动：XML “Document is empty”，exit 134。
   没有修改 Core；GTK3 成功后在受控 X11 窗口获取参考。`gen` 失败原因未闭合。
2. 第一次 baseline live test 未设置 runtime：3 passed / 1 failed，提示 runtime
   incomplete。补上已验证 runtime 后 baseline **4/4**。
3. 首次图标实现给 `Text.implicitHeight` 赋值：QML 无法加载，1 passed / 1 failed。
   改为内容容器，保留原文字度量及 clipping 断言。
4. 初版专项检查沿 QObject ownership 查 Loader 内容，错误统计 0 图标：
   3 passed / 2 failed。改为真实 visual ancestry 遍历，仍严格要求 **32**，未降低断言。

## 截图与追溯

原始证据：`.local/classic-iteration-01/`（ignored，不进入代码分支或自动发布）。

- `official-writer.png`、`official-toolbars.png`：实际参考 GUI。
- `before/writer-live.png`：基线真实 Qt Writer。
- `after/writer-live.png`：实现提交后的最终实际 Qt Writer，与 before 使用相同测试流程。
- `toolbar-comparison.png`：官方、Qt 修改前、Qt 修改后三行裁图；原始图分别保留。
- `official-capture.json`、`upstream-icon-verification.json`、`comparison.json`、
  `reference-revision-details.json`：来源、完整哈希匹配与正文不变证据。
- build/CTest 日志，before/after QtTest 日志及 report.json：实际运行结果。

本轮 GitHub 图片没有发布；之前的 baseline previews 仍可读取。本轮图片在最终
聊天交付中使用本机绝对路径显示。最终 manifest 位于
`.local/ui-evidence/ee77a3c3f276-mfolfo93/selected/manifest.json`；实际 source SHA
为 `ee77a3c3f2766f9a70dc2cd8483d9201ac86a209`，branch 与当前独立分支一致。
16 张精选 PNG 总计 **1,391,381 bytes**，最大单张 **177,849 bytes**。
Publisher 输出的 GitHub 路径是未来可发布的位置，本轮没有对应远端文件，
不能作为已经发布的链接。没有改动 preview worktree。

## 下一项建议与停止点

建议下一轮选 **Classic 工具栏按钮的常态底板与边框**：实际参考显示普通工具栏
按钮常态平整，当前 Qt 持续显示圆角按钮框。应先补充正式发布版本以及官方
hover/pressed/checked/disabled 状态截图，再只调整 Classic 按钮 presentation，
保持全局文字按钮和命令状态；不能凭截图的一帧猜所有交互规则。

最终 diff 已审查。本轮选定问题没有未修的机器可验证缺陷；剩余图标外框/密度、
Formatting、官方发行包状态基线和完整功能均为下一轮候选，未自动展开。
当前完成标准是一个可复核的局部改善闭环。结束后暂停，等待用户确认机制，
不继续开发、不 push、不合并。
