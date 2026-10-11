# LibreOffice Modern — Integration review v2

日期：2026-10-10。结论：**Qt 主线候选版本已交付，ACCEPT WITH CONDITIONS**。
本机工程、回归与受控 UI evidence 已完成；Human 视觉接受、main 合并和可发行
runtime 条件未解除。没有启动完整 Writer/Calc/Impress 开发或更换架构。

本报告是 v2 执行快照，不是实时 Git/权限台账。最新状态与治理门禁见
[STATE](agent/STATE.md)；后续图标成果见 [Classic 试验](ui/classic-iteration-01.md)。
2026-10-11 状态更新：Qt 已正式进入 main，PR #1 已 MERGED；下文保留 v2 当时的
分支、验收和待决策记录。主线迁移不解除完整 Classic/Human 视觉或发行条件。

## Git、工作区和迁移验收

测试与最终截图对应源码 HEAD：`6ba31e0f28141c5eb369b507ddc15a98d9c6ca8e`，
分支 `refactor/promote-qt-root`。本报告的后续提交仅更新交付文档；报告提交 HEAD
可用 `git log -1 -- docs/integration-review-v2.md` 读取。代码与文档均发布到迁移分支。
[PR #1](https://github.com/Axiaobo7788/libreoffice_modern/pull/1) 继续以 `main` 为 base，
保持 Draft，等待视觉审查和合并决策。没有 force push、历史重写、合并或删除分支。

开始时实际 fetch 后核对：main 和 archive/flutter-prototype 都是 `3b9c666`，
foundation 是 `9147b2e`，迁移分支是 `9bd13b1`。本轮复用已完成的 Qt 根目录迁移，
没有再搬目录。`CMakeLists.txt`、`main.cpp`、engine/document/commands/models/qml/
tests/scripts/docs/README 都在根目录；旧 Flutter 的 lib/native/android/ios/linux/
macos/windows/web/pubspec.yaml 根目录已不存在，归档和历史可恢复。

CMake 源路径、includes、匹配 Kit headers、测试宏、QML singleton/qmldir、resource
alias、Python staging、打包脚本与文档链接已复审。`/qt/qml/LibreOfficeModern` 是
有效资源前缀，没有机械替换。`.gitignore` 排除 out/.local/runtime，未提交二进制、
个人文档或 runtime。启动脚本支持 `LM_BUILD_DIR`。

全新 `out/migration-verification` configure/build 完成 application、helper、QML
模块/资源和全部测试目标；迁移阶段原有 CTest **10/10，135.69 s**，使用 staged
manifest runtime。最终构建和资源 smoke 也通过。证据：ignored
`.local/integration-v2/{configure.log,build.log,migration-ctest.log,final-ctest.log}`。
Design Lab 启动脚本在这个构建目录实际生成 frame。

历史独立 Flutter checkout（`文档/flutter projects/libre_office_modern`）开始/结束
均为 **8 tracked modified + 2 untracked**，未写入或删除。修改涉及 Classic toolbar、
module、Writer document_state/render/viewer、Linux runner、pubspec.yaml/lock；
未跟踪文件是 devtools_options.yaml 与 Writer scoll.dart。这些 Writer 源码修改
值得保留。建议后续独立建立带日期的安全归档分支，并保存 binary patch、两个
未跟踪文件副本与 SHA256 清单；不得覆盖 archive/flutter-prototype。本轮没有执行
这项归档。新增 baseline 测量 worktree 仅属于本轮实验，位于 ignored .local，
detached 在 9bd13b1；其 CMake 测量插桩未污染代码分支。preview worktree 独立存在。

## Runtime、ABI 和移动安装

实际 Core 为 LibreOfficeDev **25.8.3.2.0**，精确 build
`f48bd21eb74b0791477f054da186b072e103d642`，与 vendored 25.8 headers 匹配。
document class size / accessibility / paragraph / caret offsets 为
640 / 560 / 568 / 576；系统 26.8 是 632 / 552 / 560 / 568，被 ABI pin 拒绝。
Qt **6.11.2**，Linux x86_64 / KWin Wayland / AMD；桌面基础 DPR 1.25。
没有重新下载或构建完整 Core。

最终 6ba31e0 application/helper 再次打包并移动到中文、空格路径
`.local/integration-v2/交付安装 v2`：原安装目录不存在，cwd=/，污染 runtime/profile/
LD path 后 launch 成功，**exit 0、真实 Writer frame、6,248 文件哈希校验通过**；
56 个 Qt libraries，174 个 application/Qt ELF、280 个 runtime ELF 已审查，
4,295 个 runtime 文件。实际映射来自新安装路径。证据：delivery-package.log、
delivery-relocation.txt，以及新安装目录中的 relocation-result/dependencies/runtime.log。

这是使用显式 `--allow-unresolved` 的同主机开发包。缺 libjawt、libpython3.13 和
KDE JPEG-XR plugin 的 libjxrglue；`dependenciesResolved=false`、
`cleanCIArtifact=false`、`redistributableReviewComplete=false` 仍保留。
哈希/移动成功不等于发行版依赖、许可证、干净 CI 或跨机器安装验收。

## Tile IPC、队列和缓存

先用最小测试证明旧代码的问题：65 MiB payload 实际写出 **68,157,475 bytes**，
sender 没有报错；56 MiB visible cache 持续缺 8/56；无历史 Undo 将 clean 文档
错误标为 dirty。三项原始失败保留在 `before-hardening.txt`。

协议升级为配套 **v3**；单帧 body 上限仍 **64 MiB**，另有 4-byte 长度前缀。
原始 tile 像素每批 **4 MiB / 最多 64 tiles**，socket 发送尾与 read buffer 为
**8 MiB**，proxy pending 和 helper operation queues 各最多 **128**。
持续过载/坏尺寸/超限/非法协议 fail closed，显示失败，不无限排队。接收只累计
当前 frame，不 readAll 聚合；接收 QImage 共享 QByteArray 所有权，避免第二次
全量像素 memcpy。序列化仍有必要的有界副本，不宣称零拷贝传输。

Session 同时只允许一批 in-flight；epoch/revision/ticket 检查、过时任务取消及
空 ACK 释放 slot。取消的旧批在 ACK 前仍占 slot；新视口只保留最新需求。
断开/崩溃清除 in-flight，旧文档结果不能重新进入缓存。
最终组合回归曾出现 ACK 后晚到 invalidation 导致 session demand 未重新启动：
已用单个合并 timer 自动补绘，增加无需 view 再提交的确定性回归；原失败
12/13 logic、全 CTest 12/13、144.56 s 保留，修复后三轮 logic 13/13，再运行完整回归。同一 visible 集合去重，
viewport 静止后无需再提交已完成的 tile。

普通视口在 48 MiB 总缓存内分配 visible/history；大视口停用 history，visible
优先保留且受 **256 MiB / 1,024 tiles** 上限约束。不是只扩大固定 LRU。
36 个确定性矩阵覆盖 1280×800 / 2560×1440 / 3840×2160，DPR 1/1.25/2/2.5，
zoom 0.5/1/3。实际序列化最大 body **4,195,979 bytes**，最大 visible 原始像素
**249,696,000 bytes**，低于各自上限。matrix 模拟几何，不能冒称物理显示器验收。

以下对照使用同一受控文档、56 个 512×512 tiles、2.5 s 观察、实际 Core 像素；
viewport 为确定性模拟。`CacheBenchmark.cpp`、cache-before.json / cache-delivery.json 和独立
baseline/after 构建保留在 ignored `.local/integration-v2`。

| 指标 | 9bd13b1 修复前 | 6ba31e0 修复后 |
| --- | --- | --- |
| 唯一 visible tiles / 像素 | 56 / 56 MiB | 56 / 56 MiB |
| 完成 / 缺失 | 48 / 8 | 56 / 0 |
| client 视口提交 / 请求 tile 数 | 41 / 376 | 1 / 56 |
| native 有界 paint batches | 未分批 | 14 |
| 重复请求比例 | 85.11% | 0% |
| 观察中 probe hit ratio | 74.06% | 92.40% |
| 首 tile / 稳定时间 | 865.7 ms / 未稳定 | 519.9 ms / 301 ms |
| 观察结束 pending | true | false / 0 tiles |
| GUI / helper CPU time | 0.57 / 2.00 s | 0.24 / 0.23 s |
| GUI RSS 多次采样 | 228.9→231.9 MiB | 164.6→164.6 MiB |
| helper RSS 多次采样 | 235.1→237.2 MiB | 245.6→245.7 MiB |

旧提交频率约 16.4 client requests/s，包含初始渲染；新代码完成后的请求为零。
首 tile 从 open 起计，稳定时间从本次 viewport 请求后计。
CPU 表是整个观察窗口，不能解读为纯 idle CPU。RSS 只表示这些短时样本，
不是无泄漏证明。另一个真实 Core **100 MiB / 100 tiles**、100 次快速视口替换
测试在 **559 ms** 稳定；随后 600 ms 的 3 次采样：**0 paint requests/s、0 重复、
0 pending**，GUI/helper CPU 0.01/0.01 s、RSS 254.5 / 245.1→245.3 MiB；累计 cache
hit ratio 98.31%。证据：delivery-viewport-matrix.json、delivery-convergence.json、render-hardening.txt。
传输中 SIGSTOP/SIGKILL 后 pending 清零，重新打开受控副本并获得新 native pixels。

## 编辑状态和 invalidation

ReadOnly / Navigation / Mutating / Conditional 分类基于已验证 Registry 与 native
结果；未知命令保持 Conditional。UndoCount/RedoCount 为零、Cut 无文本选区、
拒绝 replacement、空撤销栈且 native paragraph 不变的无效删除，可以移除其
独立 intent guard。实际 GUI Ctrl+Z / Ctrl+Shift+Z / Ctrl+X no-op 维持 clean，
不触发保存保护。导航、选择、Copy clean；真正编辑继续 dirty。

失败异步 UNO、取消 composition 无法证明全局无修改，保留
`dirtyStateUnknown` 和原因。ModifiedStatus=false 不清未确认 intent；匹配
request/epoch/edit-generation 的 save 成功才可清除，期间新编辑不会被旧 save
确认吞掉。保存失败、timeout、helper crash 和恢复提示沿用原有保护。
Read-only 使用受控 LoadReadonly Writer 文档验证；Unix 0400 和两个独立 Kit
实例没有复现 native read-only，不能把它们计作成功证据。Save As 新文件后
当前只读 view 仍保守禁用编辑，需要 reopen，不声称实现完整 Writer 只读工作流。

INVALIDATE_TILES payload 为文档 twips；接受四字段，或 part 0/-1 的五字段，
或 Writer mode 0 的六字段。EMPTY、溢出、未知 part/mode/格式完整失效。
区域与 visible/history tile twips 相交才淘汰；IPC revision fence 和 QImage
身份更新避免旧 texture 继续显示。注入测试证明区域内淘汰、区域外保留。

**局部解析已实现，但 native-only 局部优化仍有条件**：该 runtime 小文本修改
有时不发 tile rectangle；后续跨页重排实际发出六字段 rectangle，再执行 Bold
又没有 rectangle。官方 paintTile 确实登记 painted bounds；尝试 paintPartTile
也不能消除缺失，原尝试保留，没有替换已有渲染 API。为避免旧页面，paragraph/
caret/ModifiedStatus/编辑命令完成事件也采用保守完整失效。真实文字、小范围/
跨行/跨页、受控图片与表格重排、全局格式及文档切换都与独立 fresh native paint
比较通过。另增真实文档中四次编辑与四档 zoom 几何交错、旧 paint 未确认时
替换视口的组合回归，最终十二个 tile 与独立 fresh paint 完全相同且请求收敛；
快速视口/zoom 与编辑事件保持 revision fence。没有用一次收到 rectangle
宣称 Core 一直可靠，没有为了优化保留已过期页面。

## Classic 结构和 UI 证据

官方 `libreoffice-25.8.3.2` menubar、standardbar、textobjectbar、statusbar、Sidebar、
commands/accelerators 和 Notebookbar 九项资源的 URL/SHA256 已保存。11 个菜单
层次/顺序/分隔符、32 标准与 28 格式工具栏默认可见位置、画布、可选右侧 Sidebar
和底部状态位置成为 Classic Reference v0.1。源来源与区域状态见
[classic-reference](ui/classic-reference.md)、[parity](ui/classic-parity.md)。

Layout、Skin、Density 独立；Classic 默认，旧 Modern experiment 保留比较；
LO Modern/MD3，Compact/Standard/Touch 不重排命令。13 个精确无参数 UNO identity
复用既有 Registry；Qt Open 复用文件对话框，Heading-1 是原第 14 个真实命令。
未验证参数的 font/style/export/print 等位置 disabled，Navigator/gallery/style
集合明确 fixtures。800 条 CSV 是上游结构 occurrence inventory，不是 800 个
可工作的按钮或第二 Registry；command-coverage.csv 仍为功能覆盖权威。
状态栏仅位置与 dirty/read-only/zoom 等已接线，不宣称官方 13 个 slot 全部实现。
中文 shell/已接线命令本地化，未实现参考命令的完整中文标签仍待补齐。

复用 Design Lab，每个实际 DPR 1/2 **214 captures**，共 **428 原始截图**；原有
111-image matrix 完整保留，增加 Classic 96 组合、交互与 live Writer。覆盖四档
屏幕、两皮肤/Light-Dark、三密度、英文/中文、高对比与 focus/hover/pressed/disabled。
region order、canvas 面积、标签裁剪、点击目标、popup 边界、contrast、焦点和
0 QML warnings 断言通过。窄屏滚动区域逐档验证末行能完整滚入视口，
截图里的可滚动内容裁切不计作不可达文字。额外 actual Qt offscreen DPR 1.25/2.5 执行真实 Writer
三档 viewport × 三 zoom，各 3/3 QtTest（包含 init/cleanup）通过，证据 delivery-dpr-{1.25,2.5}.txt；与 DPR 1/2
合计 36 个真实 Qt viewport/DPR/zoom 组合，但不是物理高 DPI 显示器验收。

视觉审查打开实际 PNG，修正过软件 Scene Graph tile 覆盖菜单、Classic fixture
侧栏错误出现在左侧和 Find 显示 URI。软件节点祖先 transform 状态用持久
QSGTransformNode 保留，增加 menubar 像素不变断言；仅 clip 或仅 backend image
node 的失败尝试仍保留。最终桌面/MD3/dark/菜单/侧栏/phone/tablet/live/状态
代表图已实际查看；结构断言与跨布局回归通过，Human 产品视觉接受仍 pending。

Publisher 实际运行 build/tests、受控文档生成、PNG 校验/尺寸优化、隐私 allowlist、
compiled SHA/源码稳定 fence 和 manifest；8 个单元测试与完整 dry-run 均已执行。
原始数据保留 `.local/ui-evidence/6ba31e0f2814-ve933fir`，发布 **16 PNG** 共
**1,390,107 bytes**，最大单张 **177,645 bytes**，低于 1.5 MB/1600px 预算。
manifest 含真实 DPR、Qt、layout/skin/density、语言、fixture/live、SHA256 和结果。
没有发布个人文档、机器用户名、绝对文档路径或 token。

截图分支 **ui-previews** 已 push，preview commit
`de5ab491ed9907ad798f79b1436cef31d1cdbf73`。GitHub 连接器实际读取 manifest 与
writer-live.png（PNG pixels 已显示），远端 blob SHA
`b29b8b8bf7bec4166eb36dd886e8d45eadce6e3b` 与本地 git hash-object 相同。

- [精选截图目录](https://github.com/Axiaobo7788/libreoffice_modern/tree/ui-previews/6ba31e0f28141c5eb369b507ddc15a98d9c6ca8e)
- [manifest.json](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/6ba31e0f28141c5eb369b507ddc15a98d9c6ca8e/manifest.json)
- [真实 Writer](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/6ba31e0f28141c5eb369b507ddc15a98d9c6ca8e/writer-live.png)
- [Classic overview](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/6ba31e0f28141c5eb369b507ddc15a98d9c6ca8e/overview.png)

GitHub 工具读取参数：repository `Axiaobo7788/libreoffice_modern`，ref `ui-previews`，
path `6ba31e0f28141c5eb369b507ddc15a98d9c6ca8e/<filename>`；包括 classic-desktop、
classic-md3、lo-modern-dark、md3-dark、inspector、navigator、menu、command-palette、
tablet、phone、high-contrast、states、focus、pressed。发布不会自动触发 ChatGPT
后台审查。复现入口：[evidence-publishing](ui/evidence-publishing.md)。

## 完整回归

QtTest totals 包含 init/cleanup；CTests 是入口数量。原有测试全部保留，没有
删除失败项、skip 或降低功能断言。真实 GUI 串行执行；native focus harness 使用
受控窗口并等待真实 popup closed 信号，避免 compositor 焦点/动画尚未完成。

| 最终验证 | 结果 | ignored evidence |
| --- | --- | --- |
| 全量 CTest | **13/13，98.86 s** | integration-v2/delivery-ctest.log |
| architecture-runtime / Wayland OpenGL API 3 / actual DPR 1.25 | **13/13** | .local/ctest/results.txt、evidence/metrics.json |
| architecture-runtime / Wayland Vulkan API 5 / actual DPR 2.5 | **13/13，49.949 s** | integration-v2/delivery-vulkan-results.txt、delivery-vulkan/metrics.json |
| Foundation save/process/manifest | **10/10** | .local/ctest/foundation.txt |
| Input | **11/11** | .local/ctest/input.txt |
| Accessibility subset | **8/8** | .local/ctest/accessibility.txt |
| Render hardening | **10/10** | .local/ctest/render-hardening.txt |
| Editing/invalidation | **13/13** | .local/ctest/logic-hardening.txt |
| Design Lab / DPR 1 and 2 | **7/7 each、214 PNG each** | ui-evidence/6ba31e0f2814-ve933fir/dpr-{1,2}/ |
| Real document save/no-op/close GUI protection | **6/6** | .local/ctest/design-safety.txt |
| Publisher safety unit cases | **8/8** | integration-v2/publisher-unit-final.txt |
| Runtime tool safety | **4 cases PASS** | final CTest output |
| Compiled application + Design Lab QML resources | **2 smoke PASS** | final CTest output |
| Final package hash/relocation | **PASS on this host** | 交付安装 v2/relocation-result.json |

Vulkan 80 次 reopen helper RSS 286.9→307.3 MiB，最后样本逐渐趋稳；这仍不是
长时间无泄漏证明。真实 fcitx commit、五命令入口、selection/navigation、ODT/DOCX
roundtrip、scroll/zoom、helper crash recovery 等基线保持通过。

## 保留的负面结果、Known issues 和验收边界

- 初始三项复现失败、helper 传输/生命周期首轮失败、坏证据目录及 invalidation
  缺 callback 试验、native 与 QSG 错误画面全部保留在 ignored integration-v2。
- Vulkan 首轮 **11/13**：窗口焦点未取得导致 fcitx 状态和 palette 查询失败；
  加入既有 KWin focus harness 后 **12/13**，暴露 popup exit 动画完成前的断言。
  现在等待 closed 信号后严格检查关闭，最终 13/13；两轮失败日志仍保留。
- Wayland 默认主机 KDE Breeze Controls 有 TextArea 类型/null binding warnings；
  来自主机 Qt style QML。功能回归通过，但不能称其零 warnings。publisher 使用
  Basic + 自有 semantic skin 的受控 captures 是 0 QML warnings。
  最终 Vulkan 复验也显式用 Basic，功能 13/13 且无上述 style binding warnings；
  它没有替代默认主机 Native style 的条件。System Native
  完整集成/主机 Breeze warning 修复仍属后续平台条件；不伪称通过其质量门槛。
- native libcurl version warning、故意杀 helper 的无 shutdown ACK warning 可复现；
  未删除日志。Core 全局 atexit 原问题继续用 isolated helper owned cleanup 后
  _Exit 隔离，不能称其正常 native global teardown 已修好。
- 完整发行版依赖、法律审查、可重建 clean CI Core artifact 和远程 CI **未完成**。
  本轮沒有创建 GitHub Release/installer 或安装系统依赖来掩盖缺失。
- **NOT RUN**：物理 4K/高 DPI 显示器、真实触屏/笔/软键盘、Orca/实际 AT-SPI 阅读、
  Qt Android kit/Android 实机、Windows/macOS/iOS、其他 compositor/X11、独立干净
  release/container。实际 Wayland/OpenGL/Vulkan 与 actual Qt offscreen 测试已运行，
  不将这些 NOT RUN 项混为通过。
- 全文 accessibility、任意范围高级 IME/reconversion、unsaved recovery/autosave/
  断电 atomic save、完整 Writer 命令与中文翻译、Tabbed/System Native 留在既定条件。
  tile 上限之外的超大视口显式失败，不宣称支持无限尺寸。

最终 diff、whitespace、生成数据/上游摘要、QML/resources、Git staged scope 和
相关 secret pattern 已复审；代码分支没有截图/原始日志/私有文档。当前授权范围内
发现的可复现缺陷已修复并验证。仍可机器化的后续工作是 native-only 精确区域
刷新、Core/平台 warning、release dependency/CI/legal、完整正文 API 与跨平台实现；
它们需要可靠 Core 行为、新 artifact 或相应环境，继续保留条件，不扩大本轮产品范围。

本轮开发停止。下一步先通过 GitHub 精选截图做 Human 视觉审查，决定 Classic
基线与皮肤调整，再作 PR #1/main 合并决策。没有 main 合并授权，不执行合并。
