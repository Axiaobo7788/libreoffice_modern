# Git 治理、收敛方案与本轮验收

本文件主体是 2026-10-10 治理实验的历史快照；其中“本轮”、停止及权限措辞
只描述当次执行。当前授权与验证身份以 [STATE](STATE.md) 和实际 Git 为准。
任务池 v2 允许会话内连续本地开发与安全归档；main/远端/PR 动作仍须批准。

审计：2026-10-10，重新 `git fetch origin` 后核对全部 refs、祖先关系和 worktrees。
精确远端快照见 [STATE](STATE.md)，原始审计 JSON 保留 ignored
`.local/agent-governance-2026-10-10/`。本轮从最新已验证图标分支 `6c9430f`
建立 `codex/agent-governance-chrome-trial`；不重复 Qt 迁移，不修改应用代码。

## 实际提交关系

| 远端分支 | HEAD | main 独有 / 本分支独有 | 在图标候选中 | 价值与处理 |
| --- | --- | --- | --- | --- |
| main | 3b9c666 | 0 / 0 | 是 | 仍 Flutter 根目录；本轮保留 |
| archive/flutter-prototype | 3b9c666 | 0 / 0 | 是 | 已提交 Flutter 历史归档；不含独立 checkout 未提交修改 |
| reboot/qml-validation | 05e6ccb | 0 / 4 | 是 | Qt 架构验证 checkpoint；保留，无独有新成果需要再合入 |
| feature/foundation-ui-v1 | 9147b2e | 0 / 5 | 是 | Foundation 历史 checkpoint；保留，无需重复合入 |
| refactor/promote-qt-root | 1b40147 | 0 / 21 | 是 | Qt root + v2 hardening，PR #1 head |
| codex/classic-standard-icons-trial | 6c9430f | 0 / 23 | 是 | 候选之后 ee77a3c 图标实现、6c9430f 报告两个提交；当前已在远端 |
| ui-previews | de5ab49 | 5 / 3 | 否 | 独立 orphan 历史；仅精选 PNG/manifest，永不作为代码合并来源 |

由 `merge-base --is-ancestor`、`rev-list --left-right --count` 和 commit parents
证明代码链为 main → qml-validation → foundation → Qt root → Standard icons →
本轮治理。main 没有其他人新增的独有提交，目前技术上可 FF 至图标/治理候选。
“可 FF”不等于授权合并或产品验收完成，执行前还须重新 fetch。

PR #1 实际为 **OPEN、Draft、mergeStateStatus=CLEAN**，base=main，
head=refactor/promote-qt-root / 1b40147，reviewDecision 空，statusCheckRollup 空。
main API protected=false；这只是当时元数据，不绕过未来保护/权限/冲突。
PR body 保留 Human 视觉审查、条件接受及 main 决策；不含最新图标成果。
本轮未修改、关闭或 ready/merge PR，也未创建后续 PR。

## 工作区、遗留资产与可恢复性

- 起始 primary worktree 干净，trial 本地/远端均 6c9430f；无构建/测试/helper/soffice
  工作正在运行。Chrome 用户进程保留，不读取无关页面。
- 原有 detached baseline worktree 在 `.local/integration-v2/baseline-worktree` /
  9bd13b1，**CMakeLists.txt 有测量修改**，保留；preview worktree 在
  `.local/ui-previews-worktree` / de5ab49，干净，未切换或写入。无新增 worktree。
- ignored out/.local 中保留原 build、runtime、fixtures、截图、日志、profile 与负面
  证据。未使用 clean、reset、删除 checkout 或未知锁文件；代码根目录无旧 Flutter
  lib/native/platform/pubspec，历史/archive 可恢复已提交源码。
- 独立旧 Flutter checkout 仍有 **8 tracked + 2 untracked**。本轮只读检查并复制
  全部 10 文件、`git diff --binary HEAD`、SHA256 inventory 到 ignored
  `flutter-preservation/`，逐字节核对，结束再次对比旧状态和文件 hash。
  tracked：classic_toolbar、module、document_state、render、writer、Linux runner、
  pubspec.lock/yaml；untracked：devtools_options.yaml、scoll.dart。
  没有复制 runtime/个人文档、更新旧 index/分支或覆盖 archive。
  此本机备份 **PARTIAL**，不是远端持久归档；需要后续授权独立归档/安全备份。

## 推荐收敛顺序（本轮不执行远端或 main 动作）

1. 保留 archive 与历史 refs；旧 checkout 未提交源码先审查备份完整性，授权后独立
   持久归档，避免 main 更新后误以为所有 Flutter 工作已入 archive。
2. 验收 Qt root 候选：fresh build/full CTest/真实 Writer/QML resource/runtime ABI
   与开发 relocation已有历史证据。更新候选或合入前重新运行相关完整回归，确认
   架构条件接受范围。Human 视觉/条件接受决定与 main 操作授权必须明确。
3. **优先复用 PR #1**：在授权更新候选后，将候选正常 FF 到包含图标与本轮治理的
   被审查 tip，更新原 PR 描述/测试/截图身份；不需要新 PR 来重复 21 个提交。
   若希望先审 Qt 再审图标，可先处理原 PR，再以明确增量单独审两个提交；只在
   审查机制确有需要且得到授权时创建后续 PR。不得删除历史分支。
4. 审查通过且明确授权后，重新 fetch、核对 main 无独有提交、工作区与旧备份，
   优先正常 FF 将完整已验收成果推进 main；合后完整 CTest 和必要真实 Writer
   回归，再核对 FF 与分支保护后正常 push。非 FF/权限/状态冲突停止，不重写历史。
   若团队选择 GitHub 正常 merge，其 commit/PR 状态差异须按实际结果记录。
5. 核查 PR #1 状态，之后日常 Qt 迭代回归 main，使用明确增量提交；截图继续独立
   ui-previews。不以每轮新增 branch/worktree/PR 为默认工作方法。

本轮最新指令禁止自动合并 main，覆盖之前执行任务里的合并授权；本轮只本地提交。
未来明确授权可解除操作门禁。完整 Classic、全文 A11y/高级 IME、跨平台实机、
发行依赖/法律/clean CI 是继续保留的产品/发行条件，不暗示必须先完成整个 Writer
才能把条件接受的 Qt 基础接入 main。架构不升级为无条件 ACCEPT。

## 文档审计与事实来源

新增 AGENTS 只做导航；AUTONOMY 定协议；STATE 为唯一当前恢复摘要；ROADMAP
是依赖索引。既有 ADR、runtime/开发文档、command-coverage、Classic parity 保留
各自权威职责，不再复制 Registry、架构表或全量历史日志。

修正的操作性冲突：validation-development 将 Qt 候选称当前主线；早期 Design Lab
guide 声称完整测试不需要 Core且沿用 111 PNG/5 cases 的当前口吻；Writer UX v1
仍设想七菜单/平面菜单；product-principles 将实验现代布局当默认产品目标；
classic-reference 首句混同相同版本资源与正式发布二进制。现在明确 Classic 优先、
十一菜单、当前完整截图需受控 live runtime、historical snapshot 与 revision 边界。
基础/集成/图标报告保留原执行结果与失败，新增导航避免旧任务权限被误用于当前。

## 治理验证与交接验收

实际命令和输出保留 `.local/agent-governance-2026-10-10/`：

- `python3 scripts/agent/check-handoff.py --require-local-evidence`：Git/状态快照、
  ancestor、所有文档相对链接/锚点、64 SVG 与 screenshot/manifest SHA 复核。
- ROADMAP 用真正 Mermaid parser 解析；依赖工具仅 ignored 本地 npm 目录，
  无全局安装/服务/用户 Chrome 设置变化。解析结果/版本与失败尝试保留。
- 新会话模拟从 AGENTS 的入口顺序独立读取 Git → STATE/ROADMAP → 技术证据，
  逐一回答下表。它是新进程恢复审计，不是另一个独立 AI 评审。
- 不联网的文档/快照漂移和缺失本地证据检测使用受控临时目录；不得静默清理或
  把缺失记录当通过。最终 diff/whitespace/提交 allowlist/相关敏感内容检查。

结果：**31 Markdown、99 本地链接/锚点、5 远端快照引用、64 原始 SVG hash、
21 截图 hash** 核对通过；Mermaid **12.1.0** 实际解析 19 节点 flowchart-v2，
malformed control 被拒绝（仅 syntax，未宣称各客户端渲染都验收）。恢复失败路径
**6/6**：过时 ref、断链、无 ignored 证据的 clone→PARTIAL、严格模式缺证据→失败、
篡改 hash→失败、嵌套证据状态保持 BLOCKED。六个交接问题逐一通过；输出见 `handoff-final.json`、
`recovery-negative-cases.json`、`recovery-simulation.json`、`mermaid-final.json`。

最终失败审查复现：哈希错误使总检查失败，但初版嵌套 evidence 摘要仍写 VERIFIED。
现在哈希/source/尺寸错误均使嵌套摘要 BLOCKED。受控副本复现与修复验证保留在
`evidence-status-negative-before.json` / `evidence-status-fixed.json`，原始 PNG 未改变。

Mermaid 可复核命令（只在 ignored 本地目录安装标准 npm 包，不改变应用依赖）：

```sh
npm install --prefix .local/agent-diagram-tools --ignore-scripts --no-audit --no-fund \
  mermaid@12.1.0 jsdom@30.1.2
node scripts/agent/check-mermaid.mjs .local/agent-diagram-tools/node_modules \
  docs/agent/ROADMAP.md
```

Markdown 引用检查只校验本地目标/锚点和 URL 结构；私有 GitHub refs/PR/已发布
preview 目录另由 fetch/API/git tree 核实，不宣称所有外部 URL 都经过 HTTP 检查。

| 新会话问题 | 可查答案 |
| --- | --- |
| 到哪里了？ | main 是 Flutter；Qt/图标为候选，治理在 trial 后；STATE + 实际 Git |
| 哪些验证过？ | v2 与图标 source 明确，历史 13/13；hash/日志位置；本轮仅治理验证 |
| 未完成什么？ | parity + ROADMAP 的 Classic/功能/平台/全文/发行缺口，NOT RUN 保留 |
| 为什么 main 未合？ | 本轮禁止自动合并 + Human/条件接受待定；技术上 FF，无 Git 冲突 |
| 可安全做什么？ | 下一任务先补官方工具栏状态证据，或 Chrome provider 恢复后有限实验 |
| 什么须批准？ | main/远端候选/PR 动作、持久 Flutter 归档、核心方向/敏感数据边界 |

本轮应用 build/完整 CTest/真实 Writer 新回归 **NOT RUN**：没有应用代码改动，
不为治理文件重复无关测试。历史 PASS 只属于其明确 source，未写成本轮新 PASS。
交付后停止；最终治理 HEAD 用 `git log -1 --format=%H` 读取，不创建自引用提交。
