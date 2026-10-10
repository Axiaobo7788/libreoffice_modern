# Foundation Hardening & UI Design v1 — 状态与交接

日期：2026-10-09。分支：`feature/foundation-ui-v1`，
起点 `reboot/qml-validation` / `05e6ccb`。架构结论：**ACCEPT WITH CONDITIONS**。

本阶段已交付可运行的基础设施、可执行 UI 规范和同一 QML Shell 的 Design Lab。
**Foundation 的完整 P0/P1 验收尚未完成，不能作为可发行产品或完整 Writer 宣告完成。**
干净 CI artifact、完整依赖/许可证闭合与全文无障碍仍是明确条件。没有改变已确定的
Qt Quick + C++ + LOK helper 架构，没有启动 Writer/Calc/Impress 全面功能开发。

## 环境与恢复上下文

已先读取架构报告、ADR-001、development guide、environment findings、CMake 与
现有代码，核对 Git checkpoint，再建立本阶段分支。未覆盖 main、旧验证分支或
`checkpoint/qml-validation-start`。历史 Flutter checkout、wrapper 与 runtime 保留；
历史独立 checkout 本轮开始/结束均为 8 modified + 2 untracked，未对其写入。
大型文件全部在 ignored `out/` / `.local/`，没有提交 LO 二进制。

实际环境：Linux x86_64 / KDE KWin Wayland / Qt 6.11.2 / AMD，桌面基础 DPR 1.25；
fcitx5 与 pinyin Qt 平台输入上下文可用；Orca 不可用；Qt Android kit 不可用。
历史 LibreOfficeDev 25.8.3.2.0，Core build
`f48bd21eb74b0791477f054da186b072e103d642`；系统 LO 26.8.0.3 未作为合格 runtime。

## Implemented & tested

- **Runtime 与 ABI**：bundled locator/manifest、完整 SHA256/路径/CPU/精确 Core build
  检验、匹配的原版 25.8 headers、隐藏文件/新增文件/符号链接与缓存失效检验，
  pre-exec loader 环境隔离及真实 Linux LO/Qt 映射审查。系统 26.8 被实际拒绝，
  exit 2、没有生成文档 frame；不能以开发 override 绕过 ABI。
- **生命周期与数据保护**：明确 Starting/Ready/DocumentOpen/Editing/Saving/Closing/
  Stopped/Crashed/TimedOut/Recovering；request/epoch/edit-generation 保存确认；
  Save/Discard/Cancel 与窗口关闭保护；保存失败后显示错误并可重试；停止幂等与
  嵌套 shutdown 防护；独立 profile 所有权。实际 SIGSTOP/SIGKILL、pending save
  崩溃、failed recovery、冷/重复 stop、stop 后马上 open、停止中析构均验证。
- **输入子集**：同一真实 Writer 的 preedit/commit/cancel、真实段落 surrounding /
  cursor/anchor/正反选区、受限 ASCII 删除 + Unicode commit 与 stale replacement
  拒绝；候选 rect 的 scroll/zoom/DPR 变换；Qt Quick touch 路由、原生选词与端点
  拖动、独立 pan/pinch/arbitration 与 tablet 注入识别。真实 fcitx 输入继续保留。
- **Accessibility 子集**：公共 Qt accessible factory，Canvas Pane 与单个真实 focused
  paragraph 文本节点；Unicode/word/paragraph boundaries、cursor/selection/events、
  原生 caret、focus/viewport scrolling。1,600 段落仍为固定一个 paragraph QObject，
  关闭、崩溃、新 helper 的原文读回均测试；不是全文无障碍。
- **UI 与 Design Lab**：同一 Main Shell / registry / models，16 个语义组件的规范，
  LO Modern/MD3 × 三密度 × Light/Dark/Follow System/High Contrast；八个 Writer
  场景明确为 fixtures；中文/英文、四档宽度、focus/hover/pressed/checked/disabled、
  字体/颜色共享状态、popover/menu/dialog 键盘与 clipping/contrast 检验。
  Inspector 默认收起，图片/表格 fixture 不自动打开侧栏。
- **打包/移动**：最终源码编译的 application + helper、56 个 Qt libraries、plugins/QML
  与 4,295 个 LO runtime 文件独立复制。全部 6,248 个 package 文件哈希验证，
  174 个 application/Qt ELF 和 280 个 runtime ELF 依赖审查。移动到中文/空格路径，
  原目录不存在、cwd=/、污染旧 runtime/profile/LD path 后由 launch 清理并启动；
  新目录内真实 Writer frame 成功，GUI Qt 与 helper LO 实际映射均来自新安装目录。

## Implemented with limitations

- 本机开发包通过 hash/relocation，但 common OS/GPU/font/非 Qt 依赖仍来自主机。
  `--allow-unresolved` 是显式开发例外，结果保留 false dependency/CI/release flags；
  脚本默认严格失败，不通过删掉模块把错误隐藏。
- `_Exit` 仅是生产 helper 资源释放后的隔离策略；GUI 正常退出。Core 全局 atexit
  仍未修复，失效/停止 deadline 只限制等待；不保证任意 kernel/Core hang 可恢复。
- Dirty intent 保守保护取消 composition/无效修改，可能持续显示 dirty 到下一次
  confirmed save；不会为了减少提示把未确认编辑标为 clean。helper 重启打开磁盘
  内容，不恢复未保存编辑；没有 autosave/断电 atomic save/fsync 产品保证。
- IME context 仅当前段落，composition 期间未知范围返回 invalid QVariant。Cursor
  attribute 接受为呈现状态，不拒整条组合；LOK 内部 glyph/caret 位置与 arbitrary
  TextFormat 尚未实现。触控和笔测试是注入，不是物理设备验收。
- Accessible paragraph 只读；未知 line/attributes/layout/setters 明确 unknown/no-op，
  不生成全文假节点。接口测试不能证明 AT-SPI delivery/实际语音。
- MD3 是语义皮肤；System Native 是实际平台研究目标。中文 shell 标签可切换，但
  palette 搜索仍用 canonical English labels/IDs；OS 高对比度传播未实现。
  Fixtures 字体/颜色/图片/表格/Navigator 交互不计入 Writer 功能完成度。

## Blocked

1. 可发行 runtime：历史构建的干净配置/可重建 CI artifact 不存在；Java officebean
   缺 `libjawt`，Python loaders 缺 `libpython3.13`；host KDE JPEG-XR plugin 缺
   `libjxrglue.so.0`。完整 source/notice/module-license/replacement 审查未完成。
   不安装或替换系统工具链/ABI 来掩盖这些门槛。
2. 完整文档 accessibility：公开 Kit focused paragraph 接口不足以提供全文惰性树、
   稳定任意范围布局与 attributes；需受控 UNO/LOK 扩展及对应实际读屏验证。
3. 完整 IME 范围协议：Unicode/grapheme 任意 replacement、selection setter、
   reconversion、composition range 与内部 cursor layout 需要可靠 Core API。

## Not run

- Orca 实际阅读：**NOT RUN — Orca unavailable**。
- 物理 Wayland seat/candidate popup 视觉位置、触屏/触控笔/软键盘/palm rejection：
  **NOT RUN — Human/device unavailable**。
- Android：**NOT RUN — TOOLCHAIN UNAVAILABLE**；SDK/NDK 存在不等于 Qt kit。
- Windows/macOS/iOS、其他 Linux compositors/X11、真实 System Native controls、
  OS 配色切换/高对比度同步：未在相应平台/设备执行。
- 干净 CI/container release、最终 installer、签名与远程 CI：未执行。

## Future research

受控 Kit/UNO 全文范围与布局 API、Core loop/全局 atexit 根因修复、可重现 runtime
构建与跨发行版依赖政策、真实 native style 启动模式、platform locator/deployer/
input/file access、完整 autosave/recovery 与读屏器验收。这些是后续条件，不在本轮
启动完整 Writer/Calc/Impress、DrawingLayer renderer 或第二套 presentation 框架。

## 综合测试与截图

QtTest totals 包含 init/cleanup。没有降低旧覆盖或将 failures 改为 skip。

| 验证 | 结果 | ignored 证据 |
|---|---|---|
| 修改前 CTest baseline | 3/3，47.28 s；真实 runtime 13/13 | `.local/foundation-baseline.log` |
| 修复后完整 CTest | 10/10，77.97 s | `.local/foundation-ctest-final.log` |
| 原生 architecture regression，Wayland/OpenGL API 3/DPR 1.25 | 13/13，45.94 s | `.local/ctest/results.txt` / `evidence/metrics.json` |
| 原生 architecture regression，Wayland/Vulkan API 5/DPR 2.5 | 13/13，56.429 s | `.local/evidence/foundation-dpr2-vulkan/` |
| Foundation save/process/manifest | 10/10，15.495 s | `.local/ctest/foundation.txt` |
| Input，DPR 1.25 / 实际 2.0 Vulkan | 11/11 两轮，2.541 / 2.784 s | `.local/ctest/input.txt` / `.local/foundation-input-dpr2-final.txt` |
| Accessible subset，DPR 1.25 / 2.0 Vulkan | 8/8 两轮，2.485 / 2.439 s | `.local/ctest/accessibility.txt` / `.local/foundation-accessibility-dpr2-final.txt` |
| Design Lab offscreen，实际 DPR 1 / 2 | 5/5 两轮，7.578 / 14.731 s，111 captures/轮，0 QML warnings | `.local/design-lab/` / `.local/design-lab-dpr2/` |
| 真实保存/崩溃/窗口保护 UI | 5/5，1.687 s | `.local/ctest/design-safety.txt` |
| 新增 final package audit 后 smoke/manifest recheck | 4/4 CTest（含 fixture），4 Python safety cases | `.local/foundation-final-smoke.log` |
| 最终完整 package hash / ELF / relocation | 本机真实 Writer frame，exit 0，old directory absent；dependenciesResolved=false | `.local/移动安装 foundation-final/` |
| 未知 system Core build 拒绝 | exit 2，ABI incompatible，无 frame | `.local/unknown-abi-rejection-verified.log` |

Wayland `QT_SCALE_FACTOR=2` 是主机 1.25 的乘数，实际 DPR 为 2.5，表格报告实际值。
Input/accessible 用 1.6 得到实际 2.0；offscreen 基础 1，因此 Design Lab 为实际 2。
截图 matrix 为 2 skins × 3 density × 2 modes × 4 sizes × 2 languages = 96，
另有 15 个场景/交互/HighContrast/FollowSystem capture，每轮共 111。
包含 1440×900、1280×800、800×800 tablet、390×760 phone；role contrast 自动断言
和代表图视觉检查通过，不能替代 Human 产品/设备验收。

本轮 OpenGL 实际测量：shell 436 ms，document ready 539 ms、first tile 601 ms，
GUI/helper RSS 286.5/237.6 MiB。1,000 万 cell lazy table 创建 234 delegates、复用
28,103 次，GUI RSS 321.6→323.9 MiB；80 次 reopen helper RSS 280.7→289.6 MiB。
这些是本机测量值，不是发布性能预算或零泄漏证明。

## 保留的负面证据

- 初次使用 system 26.8 headers 对 25.8 runtime 调用 accessibility，实际进入
  `doc_setViewTimezone` SIGSEGV；slot offset 560 vs 552。原崩溃和 ABI offset probe
  保留在 `.local/foundation-a11y-abi-crash.txt` / `foundation-abi-offsets.txt`。
- 最小 loop probe：25.8 poll=1；26.8 poll=0。首次未禁用 OpenCL 的诊断触发 NVIDIA
  benchmark SIGSEGV；修正环境后的 loop 证据不擦掉原失败，且 probe 不声明 teardown。
- 首次 strict runtime staging 未闭合 Java/Python 依赖；第一次 package 选到 Qt5
  qtpaths 失败；修正 Qt6 选择后继续。最终 complete audit 增加 JPEG-XR 缺依赖。
- 独立 agent 与 root 并发 Ninja 曾使 archive object truncated；保留日志后由 root
  单独 clean Qt build 成功，不清理旧 runtime/Flutter，也不将坏构建当代码结果。
- 第一次综合 9/10：fcitx 整个事件被错误 Cursor 判断拒绝，后续残余输入影响 clipboard；
  菜单 fixture 依赖旧 index 3。通过真实 rejection/官方 fcitx 源码确定原因，修复
  presentation Cursor，并按稳定 command ID 找到菜单项；保留最初 10 pass/3 fail。
- 输入几何、accessible 初始/反向位置假设、Design Lab binding/padding/focus/popover
  缺陷的首轮日志保留，详见各工作线文档。保存失败、helper timeout 的真实 warnings
  仍在最终日志里，没有因 happy path 通过而删除。

## 最终自我审查与剩余工作盘点

| Review | 本轮结论与未解除条件 |
|---|---|
| Architecture | 单 Shell/registry/session/serialized Core/Scene Graph 所有权保持；没有第二文本/渲染框架。精确 ABI pin 与 lifecycle fence 已测试；Core 退出政策仍条件接受。 |
| Security/data-loss | 任意 staging 覆盖、path traversal、escaping symlink、hidden injection、混合内部 LO libs 拒绝；save/crash/close 与 late edit 不假清 dirty；hash 无签名真实性保证。无 unsaved recovery/断电保证。 |
| Performance | cache 保持 48 MiB、虚拟化/80 reopen/固定 accessible 节点证据保留；真实段落事件 copy 不等于全文镜像；无发布 performance SLO/长时 leak 证明。 |
| Accessibility | 公共 C++ 接口真实子集与 controls metadata/focus 通过；全文能力与 Orca/AT-SPI 仍条件。 |
| UI consistency | 统一语义 tokens/state、独立 density/skin、optional panels、不伪装 runtime Qt global style；fixtures 和真实命令边界明确；全 native/mobile 尚未验收。 |
| Cross-platform | Linux loader/ELF/test adapters 隔离，QUrl/Unicode/DPR/public Qt 边界保持；其他平台 locator/process/deployment/IME 是具体实现门槛。 |
| Code quality | 最终 source diff、vendor hashes、CSV/JSON、Python safety/compile、Qt build、whitespace、staged scope 与 secret scan检查；无新增大型/私有 runtime binaries。 |

当前已发现的本机范围缺陷已修复并验证，剩余机器工作是上述 release/完整正文能力/
跨平台条件，需要新的 runtime artifact、Core API 或对应环境，不可用 fixtures 掩盖。
完整交付入口：[runtime contract](runtime-contract.md)、[helper lifecycle](helper-lifecycle.md)、
[input](input-method-integration.md)、[accessibility](accessibility-status.md)、
[platform](platform-compatibility.md)、[UI spec](ui/writer-ux-spec.md)、
[Design Lab run guide](ui/design-lab-development.md)、[ADR-002](decisions/ADR-002-runtime-and-ui-boundaries.md)。

当前停在这个阶段性基础交付；没有 push 或 merge main。

## 2026-10-10 后续状态

以上保留为 Foundation v1 的历史证据。后续 Qt root candidate、IPC/cache/dirty/
invalidation、官方 Classic 布局与实际 GitHub 截图发布已在
[Integration review v2](integration-review-v2.md) 汇总：最终 CTest 13/13，
Wayland/Vulkan 13/13，code/preview 独立分支已发布。main 与 Flutter archive 未修改。
原 48 MiB 固定缓存与 no-op dirty 的限制已被 v2 有界 visible 策略/native proof 修复；
native-only 局部 invalidation、发行条件、全文 accessibility、高级 IME 和设备条件
继续保留。架构结论仍是 **ACCEPT WITH CONDITIONS**，等待 Human 视觉审查和合并决定。
