# 当前状态与恢复

任务池 v2 快照：**2026-10-11**。已重新 fetch、核对祖先关系和 PR #1；以下不是
实时远端状态。当前 checkout 为 `codex/agent-governance-chrome-trial`，复用既有
隔离分支。运行 `git rev-parse HEAD` 读取包括最终交接文档在内的当前 HEAD，
避免提交 SHA 自引用；再运行 `python3 scripts/agent/check-handoff.py`。

| 审计引用 | HEAD |
| --- | --- |
| origin/main | `3b9c66629e8c477a3b6b1cf6e239272e07991a41` |
| origin/archive/flutter-prototype | `3b9c66629e8c477a3b6b1cf6e239272e07991a41` |
| origin/reboot/qml-validation | `05e6ccb4eaf8173837288258ec9e9d5e0979482b` |
| origin/feature/foundation-ui-v1 | `9147b2e8a6f9c5bda537f284079fa802843e5f9d` |
| origin/refactor/promote-qt-root | `1b40147c488fd574444c18c226ec0ede75fbc1e5` |
| origin/codex/classic-standard-icons-trial | `6c9430ffdee2665363e7973ac28ae0a50692b01d` |
| origin/ui-previews | `de5ab491ed9907ad798f79b1436cef31d1cdbf73` |

最新验证应用 source：`b62b428e0a6d9e52faedddfcdffc522fefd412b5`。
最新验证记录：`.local/autonomy-v2-2026-10-11/verification.json`。
最终交接只改 Markdown；不能把任何后续应用改动算作此 source 的 PASS。
main 相对该验证 source 为 **0 ahead / 34 behind**，Qt PR head 为 **0 / 13**，
均可 FF；文档提交之后的差额从 Git 重新计算。所有代码历史 checkpoint 已被包含。
[PR #1](https://github.com/Axiaobo7788/libreoffice_modern/pull/1) 仍 **OPEN / Draft / CLEAN**，
head 为 `1b40147`，没有 hosted checks；没有修改 PR、合并 main 或远端 push。
阻止 main 接入的是本轮权限及 Human 条件接受决定，不是 Git 冲突。
[收敛方案](git-governance.md#任务池-v2-预验收与收敛--2026-10-11) 区分开发主线与完整发行门禁。

## 本批次成果与边界

架构继续 **ACCEPT WITH CONDITIONS**，Classic 整体 **PARTIAL**。

| 任务 / 领域 | 当前事实 |
| --- | --- |
| TASK-01：Flutter 恢复 | VERIFIED：原有 8 tracked + 2 untracked 全部恢复、哈希和 Git blobs 核对；本地归档 `codex/flutter-local-archive-20261011` / `56e05c2398e96569ac41e5e29dd7725253abb5cf`；旧 checkout 不变，远端备份 NOT RUN |
| TASK-02：收敛预验收 | VERIFIED 限定于 Git/构建/回归与可执行方案；main/PR 操作仍待授权；ui-previews 不参与代码合并 |
| TASK-03：恢复压力测试 | VERIFIED：无会话历史的新 Agent 从 Git/文档回答六个恢复问题；发现并修正历史权限措辞；文档提交与应用验证身份分开 |
| TASK-06：Formatting 图标 | VERIFIED：25 个命令各有 light/dark 官方 Colibre SVG，50 个原始文件匹配固定 tag；三个 disabled selector 不计功能；原 Standard 32 图标不变 |
| TASK-09：Writer 工作流 | VERIFIED 有界回归：真实打开/输入/格式/Undo/Redo、ODT/DOCX 保存重开、Unicode 路径及崩溃/保存保护；不代表完整 Writer 或高级 IME |
| TASK-10：键盘和语义 | VERIFIED：复现并修正 Classic checked 未暴露和 Return 未激活；实际 QML + LOK 的 Tab/Shift+Tab、Space/Return/Enter、Accessible press、菜单 Escape、只读禁用回归通过 |
| TASK-11：证据审计 | VERIFIED：可接受新增测试/截图且保留原套件最低覆盖；14 项故障注入、4 项图标提取/身份测试；应用编译资源 114/114 hashes 与源文件一致 |
| TASK-12：可移植检查 | VERIFIED 本地等价静态门禁；[工作流](../../.github/workflows/static-quality.yml) 已准备，GitHub Actions NOT RUN；真实 LOK/GUI/发行门禁独立保留 |
| TASK-07 / 08 | PARTIAL：结构差距 A/B/C 及字体/字号/样式参数和状态预检见 [官方参考](../ui/classic-reference.md) 与 [parity](../ui/classic-parity.md)；没有接通新字体功能 |
| TASK-04 / 05 | 六种官方按钮状态的新采集 BLOCKED：当前受支持控制面只有 Chrome，native apps 禁用；捕获及依赖它的按钮底板修复 NOT RUN |
| TASK-13：外部审查 | 本批次 NOT RUN；历史文字闭环有价值，已处理发现不重复计数；新视觉 REVIEW HOLD，附件权限当前未重测 |

八项完成各自限定验收；00 是启动审计，不计产品任务。未实现入口仍 disabled /
NOT IMPLEMENTED。[唯一命令覆盖表](../ui/command-coverage.csv) 仍是功能事实来源。
全文无障碍、高级 IME、物理高 DPI/Vulkan、Windows/macOS/移动和发行依赖不升级为 PASS。

## 最新验证与证据

对上述 source 重新 configure/build，完整 **CTest 13/13，170.08s**。
真实 Writer **13/13**、Foundation **10/10**、render **10/10**、logic **13/13**、
design safety **6/6**、input **11/11**、A11y 子集 **8/8**，均零失败/跳过。
Design Lab 实际 offscreen/software DPR 1/2 各 **20 passed、231 PNG、零 QML warnings**，
含每 DPR 96 Classic skin/density/dark/viewport/language 组合。20 是 QtTest passed
计数，包含初始化/清理和数据行，不是二十项完整产品功能。
Qt 6.11.2；runtime 为验证的 LibreOfficeDev 25.8.3.2.0 / f48bd21eb74b0791477f054da186b072e103d642，
匹配 LOK headers 和 manifest。已知 libcurl 警告及故意 crash/stall 负面日志仍保留；
零 QML warnings 不意味着发布依赖已闭合。

- `.local/autonomy-v2-2026-10-11/`：完整构建/CTest、before/after/after-dpr2、
  verification、pixel-comparison、Formatting upstream hashes、compiled-icon-identity、
  恢复/故障测试、红色复现及测试仪器错误均独立保存。230 张共同图：117 完全相同，
  113 变化；114 张非 Classic 图逐像素相同。真实 Writer 正文区域不变，变化仅 Formatting
  图标带。`formatting-comparison.png` 为未缩放裁剪，已实际查看，不构成完整像素复刻。
- Publisher 全量 **dry-run VERIFIED**：两 DPR 共 462 PNG，精选 16 图、manifest 身份和
  隐私检查通过，`published=false`。`.local/ui-evidence/b62b428e0a6d-uq0eutwv/` 保留
  原始与精选图；输出的 GitHub 路径只是预期路径，本轮并未发布。
- `.local/classic-iteration-01/` 保存最初官方参考与 Standard 图标验收；
  `.local/classic-separators-2026-10-10/` 保存分隔符历史验收。
  Dev f48 与 release tag 8ca8d55c161d602844f5428fa4b58097424e324e 不同；资源一致不能
  推导发行二进制行为等价。官方六状态与可校准 UI scale 仍需新证据。
- `.local/agent-governance-2026-10-10/flutter-preservation/` 是十文件原备份；本批次
  `flutter-restoration.json` 保存真实恢复证明。local archive 不合入 Qt，不覆盖原 archive。
  baseline worktree 旧 CMake 测量修改及干净的 preview worktree 均保留。

ignored 证据不会随 clone 分发。普通恢复检查缺文件应 PARTIAL，严格模式应 BLOCKED；
从 [开发验证](../validation-development.md) 重新生成，不能靠聊天摘要补成成功。
本机严格审计同时核对 21 张历史图和 462 张最新图；审计本身不重新执行应用测试。

## 下批次与人工事项

最高价值视觉候选：用受支持的原生控制面或人工采证获取官方 normal/hover/pressed/
checked/disabled/focus 六状态及 scale/几何，再做有界 Classic chrome 改动。
当前不可捕获时，可继续独立研究 FontHeight/CharFontName 的 LOK typed arguments 与
STATE_CHANGED 契约；本批次受控文档只观察到 StyleApply 的 Default Paragraph Style，
没有观察到另两项回调，不据此判断功能不支持，更不能直接猜参接通。
末尾只读追查确认对应订阅/序列化源码存在，两个文件在 release/Dev revision 一致；
getCommandValues 的字体/样式目录不能当当前选区值。针对性重跑仍未观察到字体/字号，
所请求 tracing 未在日志形成原始回调证据；原因保持未知，见 `format-state-preflight.json`。
额外开发 chrome 的迁移位置需产品决定；标尺/状态栏/侧栏和完整菜单行为仍未完成。

需用户批准：旧 Flutter 归档远端备份、Qt 候选正常 FF 更新和 PR #1 修改、main 接入。
完整 Classic Human 视觉验收与架构条件接受继续独立保留。本批次结束前保存本地提交和
交接状态；没有后台持续运行服务。恢复后先重核 Git/证据，再调度新的安全任务。
