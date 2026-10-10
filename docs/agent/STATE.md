# 当前状态与恢复

任务池 v2 启动审计：2026-10-11，已重新 fetch origin 并只读核对 PR #1，引用未变化。以下是快照；运行
`git rev-parse HEAD` 和 `python3 scripts/agent/check-handoff.py` 获得当前精确值。
治理提交自身 SHA 从 Git 读取，避免文档自引用 SHA。当前开发 checkout 为
`codex/agent-governance-chrome-trial`；复用已有隔离分支，包含本轮已验证的显示层修复。

| 审计引用 | HEAD |
| --- | --- |
| origin/main | `3b9c66629e8c477a3b6b1cf6e239272e07991a41` |
| origin/archive/flutter-prototype | `3b9c66629e8c477a3b6b1cf6e239272e07991a41` |
| origin/refactor/promote-qt-root | `1b40147c488fd574444c18c226ec0ede75fbc1e5` |
| origin/codex/classic-standard-icons-trial | `6c9430ffdee2665363e7973ac28ae0a50692b01d` |
| origin/ui-previews | `de5ab491ed9907ad798f79b1436cef31d1cdbf73` |

最新验证应用 source：`c4f4bf5d852f3d6393065449d3ddcfa5b97771d0`。
最新验证记录：`.local/classic-separators-2026-10-10/verification.json`。
图标历史 source 为 `ee77a3c3f2766f9a70dc2cd8483d9201ac86a209`，身份单独核对，
不把旧图当新修复证据。main 相对远端图标候选 0 ahead / 23 behind，技术上可 FF。
[PR #1](https://github.com/Axiaobo7788/libreoffice_modern/pull/1) 仍 Draft/OPEN，
head 为 Qt 候选，未包含图标两提交；没有 hosted CI checks，不称远程 CI PASS。
未合并原因是本轮明确禁止 main 自动合并，及待 Human 的视觉/条件接受决定，
不是 Git 冲突。收敛步骤与门禁见 [治理方案](git-governance.md)。

| 领域 | 证据状态和限制 |
| --- | --- |
| Qt 根目录/LOK/render/edit/save 基础 | VERIFIED：见 [v2](../integration-review-v2.md)；整体架构仍 ACCEPT WITH CONDITIONS |
| Standard 官方图标 | VERIFIED：32 原有位置、64 light/dark 原始 SVG；[试验](../ui/classic-iteration-01.md) 与 [hash 来源](../ui/classic-icon-sources.json) |
| Classic 分隔符 | VERIFIED：显示层首尾/连续规范化；32/28 命令与状态不变，10/11 真实边界；[本轮证据](../ui/classic-parity.md#separator-repair--2026-10-10) |
| Classic 整体 | PARTIAL：结构原型；底板/状态、Formatting、额外开发 chrome、标尺/状态栏/侧栏仍有差距；[parity](../ui/classic-parity.md) |
| 功能 | PARTIAL：只计 [命令覆盖](../ui/command-coverage.csv) 中真实映射；disabled/fixture 不计实现 |
| runtime/平台/无障碍/IME/发行 | PARTIAL 或 BLOCKED：保持 ADR/v2 条件；全文 A11y、高级 IME、clean CI/依赖/法律和实机均未完成 |
| Chrome 独立评审 | PARTIAL：首轮新增分隔符发现已形成真实修复；本轮一次文字复审 VERIFIED、提出点击验证缺口，已补真实 Bold/Undo；图片视觉 HOLD；[报告](chrome-review.md) |
| 交接 | 历史图标与最新应用证据分别核对；脚本审计已保存的日志/PNG 身份，不自动运行回归或联系模型 |

## 最近验证与本地证据

最终 source 重新 configure/build 后完整 CTest **13/13，166.86s**；真实 Writer **13/13**、
Foundation **10/10**、render **10/10**、logic **13/13**、design safety **6/6**、
input **11/11**、A11y 子集 **8/8**。Design Lab actual offscreen DPR 1/2 各
**19 passed、230 PNG、零 QML warnings**，每 DPR 含 96 Classic 组合和十种实际
QML 渲染边界。新旧共同 219 图比对：114 非 Classic 图逐像素相同，105 Classic
图变化仅工具栏。软件 DPR 不等于物理高 DPI 或 Vulkan 验收。
原生日志仍有已知 libcurl 版本警告；故意 crash/stall 场景的 helper shutdown 警告
也保留在日志中。零 QML warnings 不代表 runtime 发行依赖已经闭合。

- `.local/classic-separators-2026-10-10/`：before 新运行 219 PNG、after-final/after-final-dpr2
  各 230 PNG、完整 CTest/子集日志、verification/pixel-comparison、真实 red 与
  测试仪器错误、Codex 自审及唯一外部文字复审。首版 f4 的日志/图独立保留，
  模型只收到 f4 记录，最终 c4 点击补验由本机完成。本轮本地证据，不推送截图。
  复现使用 AGENTS 中的
  runtime/build 命令，另设置 `QT_SCALE_FACTOR=2` 和独立 `LM_DESIGN_EVIDENCE`。

- `.local/classic-iteration-01/full-ctest.txt` 与 `comparison.json`；官方、before、after
  及 `toolbar-comparison.png` 原图在同目录。Dev reference revision f48 与正式 tag
  8ca 不同；XML/64 SVG 字节一致，正式发行二进制行为验收 NOT RUN。
- `.local/ui-evidence/ee77a3c3f276-mfolfo93/selected/manifest.json`：16 图，**未发布**；
  远端 ui-previews 仍为先前 6ba31e0 基线。复核来源身份而非把 URL 输出当成功。
- `.local/agent-governance-2026-10-10/`：本轮 Git/PR/browser 结果、恢复验证、失败
  尝试与 Flutter preservation。旧 Flutter 8 tracked + 2 untracked 已逐字节备份，
  旧 checkout 不变。2026-10-11 在隔离恢复目录实际应用 patch、恢复两份未跟踪文件，
  全部十份文件哈希及原 checkout 前后状态一致；安全本地归档分支
  `codex/flutter-local-archive-20261011` / `56e05c2398e96569ac41e5e29dd7725253abb5cf`
  保存完整 Git blobs。原 archive 不变，归档不合入 Qt；远端备份 NOT RUN/待批准。
  核验索引：`.local/autonomy-v2-2026-10-11/flutter-restoration.json`。

这些本地文件不会随 clone 出现；缺失必须写 missing/NOT RUN，从文档中的复现
命令重新生成，不借旧报告伪造当前通过。更新状态前重新核对 Git、证据和当前授权。

交接检查保留 21 张历史图标证据身份，并单独核对最新日志/460 PNG；11 项本地
故障注入验证 stale source/report、失败 CTest、缺失/不全/错误 PNG 与越界路径。
ROADMAP 用真实 Mermaid parser 解析，不把解析成功当图形渲染验收。

## 下一步与人工事项

本轮外部发现 → 实际 QML 失败复现 → 最小修复 → 两 DPR/真实 Writer/完整回归已
闭合。当前授权是会话内连续任务池，旧单次停止边界不再适用。候选：采集官方按钮 normal/hover/pressed/checked/
disabled/focus 六种状态与有效缩放/几何证据，再据差异局部修 Classic 底板/尺寸。
32 个图标和分隔符无需重做，字号功能仍仅是参数/状态预检候选。
图片上传的历史门禁未由本轮重新测试，不能沿用为当前确定失败；本轮文字复审
不提供图片，也不声称外部视觉通过。ignored `.local/chatgpt-review-2026-10-10/`
保存封存对照、真实答复、唯一一次澄清、失败证据和最终网页 JPEG；不随 clone 分发。

需用户决策：条件接受与 Human 视觉门禁、main 接入时机/方式、候选远端更新和
PR #1 修改、旧 Flutter 归档的远端备份。当前修复/交接提交仅本地可审查；不得从以前的
main 授权绕过本轮明确禁止合并。没有后台持续运行。
