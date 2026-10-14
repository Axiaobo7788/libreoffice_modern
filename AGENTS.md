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
4. 按当前任务读取技术文档、复核证据。仓库健康确认后先恢复 STATE 声明的当前 Milestone，
   再选择最高价值 READY 产品任务；治理/整理不是恢复后的默认工作。`HUMAN_DIRECTED` 完成 Human
   指定 WHAT 后交付；`AUTONOMOUS_DEVELOPMENT` 中普通 Task 完成后默认重新调度而不是结束。
   临时 bounded maintenance 只暂时提高该任务优先级，完成后恢复长期自治，除非 Human 明确要求
   stop/pause/only-this-task，或全局停止条件成立。资源结束时保存可恢复状态，不声称退出后自动运行。

## 自治收敛摘要

自治模式按 **Task → Feature → Milestone** 三层判断完成度：Task 只闭合一个有限工程问题；
Feature 必须闭合对应用户工作流及必要失败边界；Milestone 才代表一个阶段性产品目标达到约定
验收。Task `DONE` 不等于 Feature/Milestone 完成，也不等于自治会话应结束。

受阻任务进入 `PARKED` 并记录精确 blocker 与恢复条件；Human/device/external gate 只阻塞依赖它的
claim/action，其他已授权机器工作继续。下一任务按产品价值、依赖解锁、缺口严重度、可验证性、
等待时间（aging）与风险/成本综合排序，避免连续挑选低风险视觉/治理小项而饿死高价值功能。
每完成约 4–6 个有效自治 Task 或一个 Feature，执行一次战略复盘并重新排序。

准备结束自治批次前，必须盘点整个已授权方向的 machine-actionable remainder，而不只检查当前
Task。只在没有高价值 READY 工作、剩余工作全部依赖 Human/device/external、出现系统性安全/
正确性风险、连续迭代没有新增有效证据，或会话/环境资源耗尽时结束。详细规则见
[自治协议](docs/agent/AUTONOMY.md)。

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

`main` 是 Qt/QML/C++/LibreOfficeKit 正式开发主线；`archive/flutter-prototype` 是
Flutter 最终归档；`ui-previews` 是独立 orphan 精选视觉证据。日常自治开发默认
使用 main，只有危险实验、大规模重构或明确 PR 工作才临时隔离，不逐任务建分支/worktree/PR。
已验证成果在敏感检查、必要回归、重新 fetch 和 FF/竞争核对通过后，可正常推送 main。
主线最终收敛已完成：远端长期只保留 main、archive/flutter-prototype、ui-previews；
退休分支已在最终 main CI 成功后按审计清理。该历史授权不推广到未经审查的新分支或资产。
PR #1 已 MERGED，保留历史，
不 reopen、删除或创建重复迁移 PR。详情见 [收敛记录](docs/agent/git-governance.md)。
**禁止 force-push、历史重写、覆盖未知修改、删除 tag/历史提交对象或发布 Release**。
远端非 FF、未知竞争或权限冲突停止相关写入。资源结束保存交接，不声称后台持续运行。
后续用户明确授权可以改变任务边界，不能被旧文档静默撤销。

保护旧 Flutter checkout 的 8 tracked + 2 untracked；正式 archive 的 `56e05c2` 已包含
全部十文件，并与原始哈希/隔离恢复匹配，身份见 STATE；不得把该归档合入 Qt 代码。
不覆盖旧 checkout，不使用 `git clean -fdx` 清未知资产。已有 baseline worktree
的 CMake 测量修改也须保留。截图只用受控文档/fixtures；日志、runtime、私聊和
个人文件留 ignored `.local/`，不得提交凭据或新增通信授权。

## 常用验证

先按 [四级验证预算](docs/agent/AUTONOMY.md#validation-budgettask--feature--product-batch--high-risk) 选择范围：
`python3 scripts/agent/validation-plan.py --base <verified-source>`。普通 Task 使用 Qt Test 函数级
验证和增量 target；普通 Feature 使用相关 suite + Shared Core Smoke；2–4 个能力组成 Product Batch
后统一做相关强验证、FF push/CI。以下全量命令用于 Milestone/高风险或新目录恢复，不是每个
Task/Feature 默认流程。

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
