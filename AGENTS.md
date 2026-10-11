# LibreOffice Modern — Agent 入口

当前产品目标：在已有 Qt Quick/QML + C++ + 独立 LibreOfficeKit helper 上，
忠实复刻 **LibreOffice Writer 25.8.3.2 Classic / Standard Toolbar UI**。
使用官方资源、真实行为和截图；不凭印象设计、不提前现代化、不从零重写。
LO Modern/MD3 保留为实验皮肤。未验证命令 disabled，fixture 不计真实功能。
架构状态 **ACCEPT WITH CONDITIONS**，不是完整 Writer 或可发行版本。

## 启动与恢复

1. 读取本文件，执行 `git status --short --branch`、`git rev-parse HEAD`、
   `git worktree list --porcelain`；先保护未知修改和正在运行的任务。
2. 读取 [STATE](docs/agent/STATE.md)、[ROADMAP](docs/agent/ROADMAP.md) 和
   [自治协议](docs/agent/AUTONOMY.md)；运行 `python3 scripts/agent/check-handoff.py`。
3. 联网任务重新 `git fetch origin` 后再核对引用。STATE 是带日期的快照，
   实际 Git/源码/证据优先；缺失的本地证据必须报告，不能用聊天摘要补成 PASS。
4. 按当前任务读取技术文档、复核证据，选一项有依据且在授权范围内的工作。
   每轮保存简短状态与失败证据；资源结束就停止，不声称退出后自动运行。

## 源码与事实来源

- `main.cpp`、`qml/Main.qml`：应用及同一 Shell；`qml/components/`：语义组件。
- `engine/`：runtime、IPC、helper；`document/`：渲染、输入、编辑/保存状态。
- `commands/CommandRegistry.cpp`、`models/`：唯一真实命令映射及惰性模型。
- [Classic parity](docs/ui/classic-parity.md)、[官方参考](docs/ui/classic-reference.md)、
  [命令覆盖](docs/ui/command-coverage.csv)、[布局/皮肤/密度](docs/ui/layout-system.md)。
- [架构 ADR](docs/decisions/ADR-001-ui-framework.md)、
  [边界 ADR](docs/decisions/ADR-002-runtime-and-ui-boundaries.md)、
  [v2 验收](docs/integration-review-v2.md)、[图标试验](docs/ui/classic-iteration-01.md)。
- [开发验证](docs/validation-development.md)、[runtime 契约](docs/runtime-contract.md)、
  [helper 生命周期](docs/helper-lifecycle.md)、[截图发布](docs/ui/evidence-publishing.md)。

## 分支与权限

`main` 仍是 Flutter；Qt 候选为 `refactor/promote-qt-root`，Standard 图标历史在
`codex/classic-standard-icons-trial`，最新 Formatting/交互成果由 STATE 索引。v3 开发复用
`refactor/promote-qt-root`；治理分支保留为 checkpoint，详情见 [收敛方案](docs/agent/git-governance.md)。
以后 main 经授权接入 Qt 后，日常迭代复用 main，不默认创建分支/worktree/PR。
最新授权为自治权限 v3：连续实施和验证有依据的产品任务；敏感检查、必要完整回归、
重新 fetch 和 FF/竞争核对通过后，可正常推送本开发分支及独立 Flutter 归档，更新 Draft PR #1。
不按每个 GREEN 任务暂停；资源不足时保存交接，不声称后台持续运行。
**禁止合并 main、force-push、历史重写、
关闭 PR #1、删除历史分支、发布 Release、擅自标记 PR Ready**。远端非 FF、竞争或权限冲突停止相关写入。
后续用户明确授权可以改变此任务边界，不能被旧文档静默撤销。

保护旧 Flutter checkout 的 8 tracked + 2 untracked；archive/flutter-prototype 不包含这些修改。
本地恢复归档分支与哈希见 STATE；不得把该归档合入 Qt 代码。
不覆盖旧 checkout，不使用 `git clean -fdx` 清未知资产。已有 baseline worktree
的 CMake 测量修改也须保留。截图只用受控文档/fixtures；日志、runtime、私聊和
个人文件留 ignored `.local/`，不得提交凭据或新增通信授权。

## 常用验证

```sh
python3 scripts/agent/check-handoff.py
cmake -S . -B out/migration-verification -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/migration-verification -j4
# LM_LO_RUNTIME 必须由本机已验证 runtime 路径提供，不采用系统 26.8。
LM_RUNTIME_REQUIRE_MANIFEST=1 QT_QUICK_CONTROLS_STYLE=Basic \
  ctest --test-dir out/migration-verification --output-on-failure -j1
LM_BUILD_DIR=out/migration-verification scripts/run-design-lab.sh --test
python3 scripts/ui/publish-evidence.py --build-dir out/migration-verification --dry-run
```

先按 [开发验证](docs/validation-development.md) 导出 `LM_LO_RUNTIME`，完整截图测试
包含真实 Writer，也需要该 runtime。GUI 测试串行；同一构建目录只运行一个 Ninja。
文档治理改动只做相关验证，未运行的应用回归写 NOT RUN，不沿用旧 PASS。
ROADMAP Mermaid 的独立解析命令见 [治理验收](docs/agent/git-governance.md#治理验证与交接验收)。
