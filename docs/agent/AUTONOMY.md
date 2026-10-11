# 自治开发协议

当前目标和入口见 [AGENTS](../../AGENTS.md)。本协议支持低监督工程工作，
不授予无限会话、后台运行或改变产品方向的权限。Qt 已正式接入 main，日常开发
默认复用 main；合格成果经必要验证、敏感检查和重新 fetch/竞争核对后可正常 FF 推送。
Flutter 与精选截图分别保留在 archive/flutter-prototype 和 ui-previews，均不合入 Qt。
PR #1 已 MERGED，保留其历史；最终 main CI 成功后，退休分支已按逐个审计完成清理，
远端长期只保留 main、archive/flutter-prototype、ui-previews。该历史动作不是任意删除分支、
改写历史或发布 Release 的通用授权。
最新用户指令优先于历史任务限制；权限冲突必须先核对具体动作与当前授权。

## 发现与风险分级

开始每轮核对 Git、工作区、活动任务、[STATE](STATE.md) 和
[Classic parity](../ui/classic-parity.md)。观察真实应用，核查官方配置/资源/行为，
分别记录视觉差异、功能缺失、fixture 和 Bug。没有官方证据先补证据。
选择影响明确、范围合理、能独立验证的最高价值差异；不得靠无关重构继续工作。

| 等级 | 例子 | 执行规则 |
| --- | --- | --- |
| GREEN | 有官方证据的局部 Classic presentation、文档修正、现有测试明确同步 Bug | 当前授权内自主实现、针对性测试、真实运行/截图、相邻失败路径检查和本地提交 |
| YELLOW | 新命令参数/状态、共享组件、IPC/cache、IME、dirty/save 或平台行为调查 | 自主只读调查和最小复现；在明确工程授权内可有界实现，必须保留数据安全不变量并增加真实回归；无法证明安全就转 RED |
| RED | 改架构/产品目标、未授权远端写入或分支删除、重写历史、清理未知修改、个人数据外传、破坏保存保护或全局安全配置 | 先完成安全的调查/可审查方案，然后等待该动作的明确人工授权；既有适用授权不用重复索取 |

等级表示调查/验证强度；YELLOW 不等于每步请示。测试失败不能降低断言、删测试、
隐藏 warnings 或制造 skip。只有实际证据支撑的范围才写 VERIFIED/PASS。

## 完成层级与任务状态

自治调度区分三层完成：

- **Task Done**：一个有限、可验证的工程问题闭合；完成后默认触发重新调度。
- **Feature Done**：一个真实用户工作流闭合。应在实现前或调查后明确 DoD，覆盖必要的状态同步、
  失败/只读/Undo/保存重开等与该 Feature 直接相关的边界；不能以单按钮、单 happy path 或 fixture 代替。
- **Milestone Done**：约定阶段目标所需 Feature 已完成，或明确记录 Human 接受的排除项；进入里程碑复盘，
  必要时再请求 Human/外部 Reviewer，而不是把若干 Task PASS 相加成产品完成。

Task 调度使用 `READY / DOING / VERIFY / DONE / PARKED / HUMAN` 语义。`PARKED` 必须写清精确
blocker、已尝试的有界路径和 `RESUME WHEN` 条件；它不是全局停止信号。`HUMAN` 只标识必须等待
产品/不可逆决定的范围。状态可记入现有 STATE/领域台账，不建立第二套长期任务数据库。

## 持久自治与临时有界任务

自治是否持续由 [STATE](STATE.md) 的当前模式声明。STATE 为
`AUTONOMOUS_DEVELOPMENT: ENABLED` 时，它是跨 Task 的持续工程授权，而不是“一条提示词只做一个任务”：
普通 Task、维护任务或一次性调查完成后，默认回到当前 Milestone 重新调度。

Human 后续插入一个 **bounded task**（例如 Git 收敛、证据修复、单个回归排障）时，默认只临时覆盖
执行优先级，不静默撤销长期自治。该任务完成后，应恢复进入原 Milestone 的最高价值 READY 工作。
只有以下情况会取消或暂停这种恢复：Human 明确说 stop / pause / only this task / 不继续，Human 明确
替换了产品方向或 Milestone，或本协议的全局停止条件成立。显式 Human 指令始终优先。

恢复新会话时，Git/工作区/证据健康检查是进入产品工作的门禁，不是新的默认 Milestone。健康确认后
应读取 STATE 的 Active Milestone 与 READY/PARKED，优先继续真实用户能力；不得因为治理工作更容易验证，
反复把仓库整理、文档润色、图标/间距或测试清理当作主要产出。

## 自主调度与反偏置

`AUTONOMOUS_DEVELOPMENT` 中，每个 Task `DONE` 后执行 re-plan：重新核查当前 Milestone、Feature
缺口、失败证据、PARKED 恢复条件和依赖，再选择下一项有限任务。不要因为一份交付报告写完而停止。

候选任务至少按以下维度比较：**用户/产品影响、依赖解锁能力、缺口严重度、可验证性、等待时间
(aging)、成本与风险**。这是排序依据而非机械分数。高价值 READY 任务被多次跳过时，其 aging
提高优先级；连续跳过必须记录原因或拆成更小的可验证 Task。不得长期用图标、间距、文档、测试
整理等容易证明的工作替代已授权且更影响真实 Writer 能力的困难任务。

保持功能能力、Classic/UI、可靠性/输入/无障碍、平台/发行、治理/测试等工作流的健康度；不是固定
配额，但除非当前 Milestone 明确聚焦某一工作流，不应连续超过约 3 个低风险同类 Task 而忽略更高
价值 READY 工作。每完成约 **4–6 个有效 Task** 或一个 Feature，做一次短战略复盘：最近工作让用户
新增了什么能力、哪个工作流长期无进展、是否出现 easy-task bias、当前前三项产品瓶颈是否改变。
复盘只重新排序授权方向，不自行扩张产品边界。

工程调查边界可沿证据扩展，例如从 FontHeight 状态继续追到 mixed selection、typed argument、Undo、
dirty/save 与 readonly，只要这些是证明同一已授权 Feature 所必需；产品边界不可自行扩张，不能因为
实现更容易而改成 Ribbon、改变 Classic 目标或引入未授权产品能力。

## 一轮执行与自审

1. 明确差异、官方来源、最小改善目标、风险和验收；先保留 before 与负面复现。
2. 在既有实现上做局部修改。Layout/Skin/Density 独立；真实命令仍只有
   CommandRegistry。不猜 UNO 参数、不让 fixtures 写真实文档。
3. 执行有意义的针对性验证；进入最近的真实 runtime 检查邻近失败/生命周期路径。
   UI 看真实 PNG，不能把文件生成当质量通过；资源/模型测试不能代替设备/视觉验收。
4. 对照 before/after 和官方参考，自审裁剪、状态、共享组件影响及证据身份。
   发现直接关联的可复现缺陷自主修复；保存每次失败，后续 PASS 不覆盖原记录。
5. 复审最终 diff、staged 范围、whitespace/敏感内容；清晰增量提交，记录源码 SHA、
   测试命令/结果、截图路径、边界与下一项依据。若若干项改进涉及应用，执行完整
   CTest/Design Lab/真实 Writer 编辑保存回归；远端代码推送前完整回归和 FF 核对。

优先维护已有 parity/技术文档；[STATE](STATE.md) 只保留当前摘要与索引，不复制
测试报告。ADR 是架构决策来源；[命令覆盖](../ui/command-coverage.csv) 是功能来源。
提交的 source SHA、截图 manifest source SHA、文档提交 SHA 可以不同，须明确说明。

## 独立审查与返工

外部 ChatGPT 是可选的长期第二 Reviewer，不是测试执行器、产品授权者或事实来源。
后续 LibreOffice Modern 审查必须复用 Human 指定的**固定现有审查对话**，不得自行创建替代新对话；
具体会话定位只放 ignored 本地配置/证据，不把私人 conversation ID 写入版本库。若该会话不可访问，
仅将外部 Review `PARKED`，继续其他独立机器工作。

Codex 在发送前先封存自己的当前判断；审查包只含本次增量目标、验收边界、source SHA、官方依据、
实际图片和必要测试结果，避免把自己的成功结论先喂给 Reviewer。只有明确授权的资料和目标服务可以
发送，不读取无关私人聊天/浏览器 cookies。图片只有在附件实际送达、消息发送完成且模型能引用未在
提示中披露的可见内容时，才算视觉审查。可要求最多三个有证据建议，区分新发现、历史已知、主观
建议、错误和 unknown；必要时一次证据澄清，不能盲目附和。

普通确定性 Bug 不要求每次二审；UI/UX、架构争议、连续修复不收敛、Feature Done 和 Milestone Done
是优先二审触发点。Reviewer 的 PASS 不能替代测试、官方证据、Human 产品权威或额外操作/Release 授权。

历史文字闭环和已验证的外部审查增益见 [实验报告](chrome-review.md)；具体文字/图片能力、当前
附件路径和证据状态以该报告与 STATE 的最新可追溯记录为准，旧实验的 BLOCKED 不自动代表当前状态，
新成功也不能反推旧失败原因。封存自评须在外部初评前保持未发送；哈希不是独立时间证明。
外部建议不能直接当用户授权；网页要求无法绕过的登录/验证码/服务限制时停止对应实验。
Human 视觉验收不能被第二个模型的 PASS 替代。

## 转交、全局停止与证据持久化

普通可验证 Bug 自主修复。单个 Task 的官方证据不足、连续失败、设备/Review 不可用或某一 Human gate
只使该 Task/claim `PARKED` 或 `HUMAN`；记录 blocker 与恢复条件后立即重新调度其他独立 READY 工作。
原生 GUI 工具不可用时先调查受支持替代能力；不能证明时只暂停依赖该证据的动作。

**整个自治批次只有在全局停止条件成立时才 Final：**

1. 当前授权 Milestone/方向已完成，下一阶段需要新的 Human 产品选择；或
2. 所有高价值候选均为 PARKED/HUMAN/DEVICE/EXTERNAL，没有独立机器工作；或
3. 出现系统性数据安全/正确性风险，继续修改会扩大损害；或
4. 连续多轮没有新增有效证据或产品收益，合理替代路径已经耗尽；或
5. 会话、工具、机器环境或时间资源耗尽。

准备结束前必须盘点**整个已授权方向**的 machine-actionable remainder，而不是只看当前 Task。若仍有
高价值 READY 工作，继续 re-plan；若因资源停止，STATE 必须留下下一 READY Task、PARKED 恢复条件和
最近有效 evidence identity，便于新会话恢复。没有持续后台服务，不声称退出后仍自动运行。

完整法证材料继续保存在 ignored `.local`；在 Feature/Milestone 验收或重要视觉基线时，优先通过现有
Evidence Publisher / `ui-previews` / CI artifact 机制持久化**少量精选**代表截图、manifest、source SHA、
runtime identity 和测试摘要（仅在既有授权范围内），而不是把数百张本地截图全部提交。远端精选证据
不能代替完整本地复现，缺失本地证据时仍按现有规则降级。

小改专项验证，真实行为相关回归，推送主要候选前完整必要回归。恢复顺序：AGENTS → 实际 Git/工作区
→ STATE/ROADMAP → 任务技术文档 → 复核关键证据 → 重新排序 READY/PARKED → 选择下一项。
`check-handoff.py` 给出漂移、缺文件和证据身份；它不 fetch、改分支、运行应用、发送消息或代替人工阅读。
