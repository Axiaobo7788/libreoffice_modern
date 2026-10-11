# 当前状态与恢复

自治 v3 快照：**2026-10-11**。当前开发 checkout 为 `refactor/promote-qt-root`；
治理分支保留历史 checkpoint，不逐任务建立分支/worktree。运行 `git rev-parse HEAD`
读取含交接文档的当前 HEAD，再执行 `python3 scripts/agent/check-handoff.py`。
活动开发引用：`origin/refactor/promote-qt-root`

| 审计引用 | HEAD |
| --- | --- |
| origin/main | `3b9c66629e8c477a3b6b1cf6e239272e07991a41` |
| origin/archive/flutter-prototype | `3b9c66629e8c477a3b6b1cf6e239272e07991a41` |
| origin/reboot/qml-validation | `05e6ccb4eaf8173837288258ec9e9d5e0979482b` |
| origin/feature/foundation-ui-v1 | `9147b2e8a6f9c5bda537f284079fa802843e5f9d` |
| origin/refactor/promote-qt-root | `5e690f4f49e351f5b9bd2ceb859a2dc2e98b1856` |
| origin/codex/classic-standard-icons-trial | `6c9430ffdee2665363e7973ac28ae0a50692b01d` |
| origin/codex/flutter-local-archive-20261011 | `56e05c2398e96569ac41e5e29dd7725253abb5cf` |
| origin/ui-previews | `de5ab491ed9907ad798f79b1436cef31d1cdbf73` |

引用是 fetch 后的 checkpoint，不是实时远端。指定活动开发引用可正常 FF 到当前
checkout 已包含的历史；恢复审计会明确报告 checkpoint 和 actual。未知竞争提交、
回退与其他引用漂移继续失败；此规则不代替 fetch 或授予 main 操作权限。

最新验证应用 source：`848416d1a8d5c7c3ee13d420b40b9bec9ec32e18`。
最新验证记录：`.local/autonomy-v3-2026-10-11/final/verification.json`。
其后只改交接 Markdown、agent 检查和独立静态 CI；应用源码未变，后续应用修改
必须重新验收，不继承这个 PASS。CI 与本机 runtime 验证身份分开。
main 对该 source **0 ahead / 40 behind**，推送前 Qt checkpoint 对该 source **0 / 19**；
最新远端已正常 FF 包含该 source，main 仍为其祖先。v3 已授权正常同步开发/归档分支及更新 Draft PR #1；**main 合并、
Ready、Release、force/history rewrite 仍未授权**。详细合并条件见
[收敛方案](git-governance.md#自治-v3-开发分支持久化--2026-10-11)。

## 最新成果与状态

架构继续 **ACCEPT WITH CONDITIONS**，完整 Classic / Writer **PARTIAL**。

| 领域 | 限定事实 |
| --- | --- |
| Flutter 持久化 | VERIFIED：十文件恢复、Git blobs、原始哈希与敏感检查再次通过；56e05c2 已实际正常 push 到独立 `codex/flutter-local-archive-20261011`；远端身份复核。旧 8 tracked + 2 untracked 工作区不变；原 archive 不覆盖，归档不合入 Qt |
| Qt 候选与 PR | 本地 VERIFIED：既有迁移、32 Standard / 25 Formatting 图标、分隔符、键盘/语义和 v3 修复全部 FF 汇入 refactor。VERIFIED：已正常 FF push，PR #1 描述更新且 OPEN/Draft/CLEAN；Node 24 静态 CI 的 push/PR 实际成功，未合 main |
| 鼠标格式操作 | VERIFIED：实际 Classic Bold 点击曾夺走正文焦点；限定 toolbar 的 Tab focus 修复后，点击一次、Core checked、立即打字和确认 dirty 测试通过。键盘/Accessible/readonly 保留；[parity](../ui/classic-parity.md) 记录差距 |
| 输入回归同步 | VERIFIED 有界：两次全回归的原始失败保留；Fcitx 测试现在等待逐字预编辑/实际提交和键盘切换，并检查正文焦点；未删除或降低原断言。专项复现及最终完整回归通过，不宣称所有环境无限稳定 |
| 字体状态 | PARTIAL：实际跟踪观察到 CharFontName、FontHeight 和 StyleApply 值；此前缺日志问题通过强制 stderr 采证解决。初始/混合选区、typed args、一般字体/字号/样式 selector 仍未验收，三个入口保持 disabled fixture |
| 恢复与 CI | 本地 VERIFIED：19 项恢复故障测试，含真实临时 Git 的正常 FF、竞争、回退与其他引用变化；4 项图标提取测试、静态链接/资源及真正 Mermaid 解析。hosted VERIFIED：5e690f4 的 push/PR Static quality 实际成功；Actions 固定官方 Node 24 SHA，原 Node 20 弃用日志保留。CI 不运行私有 Core/GUI |
| 官方视觉与外部审查 | 六按钮状态 NOT RUN；官方 UITest 替代路径的实际调用/截图仍未验证。2026-10-11 Chrome 图片联调 VERIFIED：新 task 中 PNG/JSON 盲读取、ASCII/中文空格路径、四张官方/当前/历史 Qt 图对照及完整回复/重载留存实际通过；审查增益与长期可靠性 PARTIAL，完整产品/Human 视觉仍 HOLD，见 [实验记录](chrome-review.md#图片传递与视觉审查联调--2026-10-11) |

## 本轮验证与证据

重新 configure/build：应用、helper、QML/resources、全部测试目标成功。
完整 **CTest 13/13，177.62s**；真实 Writer **13/13**、Foundation **10/10**、render
**10/10**、logic **13/13**、design safety **6/6**、input **11/11**、A11y 子集 **8/8**，
全部零失败/跳过。Qt 6.11.2，验证 runtime 为 LibreOfficeDev 25.8.3.2.0 /
`f48bd21eb74b0791477f054da186b072e103d642`，匹配 headers / manifest。

Design Lab 实际 offscreen/software DPR 1/2 各 **21 passed / 232 PNG / 零 QML warnings**，
共 464 PNG；每 DPR 保留原 96 Classic 组合。21 包含初始化、清理及数据行，不计作
21 项产品功能。DPR 1 修复前后共同 231 图逐像素相同；新用例截图及行为断言显示
按钮焦点差异。不是物理高 DPI 或 VCL 像素等价验收。

- `.local/autonomy-v3-2026-10-11/`：prepush-safety、initial-failure、recheck、input-isolation、
  input-fixed、mouse-before/after/after-2、pixel-comparison、formatting-state-observation；
  最终 build、CTest、两 DPR 截图/哈希在 `final/`。错误的首字母大写测试预期及其造成的
  后续污染也保留，修正预期并给受控文档增加失败清理；不丢弃负面证据。
- 已知 libcurl 警告、Qt 私有头测试构建提示、故意 crash/stall 日志保留；
  零 QML warnings 不意味着发行依赖闭合。
- v2 的 `.local/autonomy-v2-2026-10-11/verification.json` 与两 DPR 462 PNG/16 精选
  publisher dry-run 是历史证据，不冒充当前 source 或本轮远端截图发布。
- `.local/classic-iteration-01/` / `.local/classic-separators-2026-10-10/` 是官方参考、
  图标和分隔符历史。Dev f48 与 release tag `8ca8d55c161d602844f5428fa4b58097424e324e`
  不同；原始 XML/114 SVG 一致不能推导完整二进制等价。
- Flutter 原备份、恢复 clone 和 baseline worktree 的 CMake 测量修改保留；
  preview worktree / ui-previews 独立，不参与代码合并。当前截图仅本地，未新发布。

ignored 证据不会随 clone 分发；无证据时普通恢复应 PARTIAL，严格恢复应失败。
审计保存日志/哈希不是重新执行测试，不能用聊天摘要补成 PASS。

hosted 静态验证 source：`5e690f4f49e351f5b9bd2ceb859a2dc2e98b1856`；
[实际 push 运行](https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/38118894580) /
[实际 PR 运行](https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/38118895323)。
日志及 Action tag/commit/runtime 来源位于本轮证据根的 `actions-node24.*` /
`actions-provenance.json`；最终仅文档提交的 checks 仍须按 GitHub 当前 HEAD 核对。

## 下一项与人工边界

最新有界实验：`.local/chrome-image-review-2026-10-11/`。开始 checkout `2d43d17`，
应用 source848 未变；本轮只有图片通信/证据及两份文档更新，应用回归 NOT RUN。
两个受控附件测试和一次四图审查后停止；实际消息/回复各三份，重载后七 PNG /
一 JSON 仍存在。本次没有历史 file URL 门禁，开关内部状态与旧失败根因仍 unknown。
首个 chooser 触发超时及等待 selector deadline 保留，没有修改权限或绕过控制。
模型给图标局部 PASS / 当前忠实度 REVISE / 功能与缩放 HOLD；额外强调的横向
滚动条和样式 fixture 文字已核对，主要重复已有差距，不计为新的功能 Bug。
候选是同条件官方工具栏溢出/几何采证；本轮不启动修复、后台对话或远端写入。

优先推进 FontHeight / CharFontName 的受控 uniform/mixed-selection 和 typed-argument
验证，再决定真实 selector 接入；现在已有可观测 native 状态通道，不能用 catalogue
伪造当前值。官方六状态可并行调查 UITest 的隔离运行/图像能力，未经校准不修改底板。
完整菜单、标尺、状态栏、Sidebar/Navigator、原型开发 chrome 仍有差距。
[唯一命令覆盖](../ui/command-coverage.csv) 保持功能事实来源，fixture 不计真功能。

需 Human 决定：是否条件接受 Qt 开发主线并授权接入 main，完整 Classic 视觉基线，
重大产品取舍。全文无障碍、高级 IME、平台实机、物理高 DPI/Vulkan 与 clean Core CI /
发行依赖法律条件继续保留。正常已授权开发分支同步不再逐提交请示。
会话资源结束保存提交/身份/证据后停止；没有退出后持续运行的后台服务。
