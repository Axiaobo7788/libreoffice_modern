# Chrome / ChatGPT 独立审查实验

以下各次实验的轮数与停止边界是历史执行记录，当前连续任务池权限见
[STATE](STATE.md)。历史图片上传失败不代表当前连接/权限仍然失败。

日期：2026-10-10。**本轮总体 PARTIAL：有限文字闭环 VERIFIED，图片上传 BLOCKED。**
在已登录的 Chrome provider `3` 中新建独立项目测试对话，实际发送三个问题并读取
三份完成答复：记忆问题 → 中性证据审查 → 一次优先级澄清。之后停止。
没有修改应用、合并 main、推送、更新 PR #1、改账号设置或启动后台通信。
架构仍 **ACCEPT WITH CONDITIONS**；外部模型文字意见不等于产品验收。

## 通信与证据边界

| 项目 | 实际结论 |
| --- | --- |
| 既有 Chrome / 登录 | VERIFIED，复用已验证的 extension provider 3；本轮不重复普通网页接入测试 |
| 独立对话、文本发送与读取 | VERIFIED，三个实际消息回执及三个“回答已完成”结果；不是模拟输出 |
| 已有草稿保护 | VERIFIED，先记录原始单字“同”，获得仅限该测试输入框的明确授权后清空；其他重要对话不变 |
| PNG / JSON 送达 | BLOCKED，文件选择器 setFiles 两次被 file URL 权限门禁拒绝，实际附件数量为 0 |
| 用户更改权限后的重试 | VERIFIED 发生重试，仍被相同门禁拒绝；不能据此推断用户没有开启设置 |
| 扩展设置调查 | BLOCKED，受支持浏览器接口拒绝 chrome://extensions 协议；没有用其他控制面绕过 |
| 图像产品审查 | NOT RUN，模型明确没有看见本轮图片；独立视觉结论 HOLD |
| 一次双向澄清 | VERIFIED，模型调整优先级，并继续保留视觉 HOLD；没有第四条消息 |
| 长期双 Agent 成熟度 | PARTIAL，不能从一次文字闭环推定稳定附件通信、长期自治或视觉审查成熟 |

使用 `openai-docs` skill 的说明
仅是本机工具指导，不随仓库分发。上传排障依据是实际工具拒绝及
[官方扩展上传说明](https://developers.openai.com/codex/app/chrome-extension#upload-files)：
需用户允许 file URL 访问，并重启 Chrome task。本轮未能通过支持的接口独立读取
该设置，也没有修改权限、安装服务、读取 cookies 或绕过登录/挑战。
未来需在新的 Chrome task 中由用户核对正确扩展的权限，再单独验证四个受控附件
真正出现在消息中。本轮没有再次循环尝试，也没有通过其他方式转传图片。

## 封存对照与最小资料

Codex 在发送第一条问题之前封存内部评价，直到初次外部审查完成一直未发送。
原件 SHA256：`baa29f9457977eaba50092b099a22eb38cda3a72b764c9b0f688d8432107191b`。
哈希能核对本地内容一致性；它本身不是独立时间戳或视觉证据。第三条澄清只披露
相关的优先级假设，不把完整自评预先喂给外部评审者。

应用 source：`ee77a3c3f2766f9a70dc2cd8483d9201ac86a209`；基线 `1b40147`。
本次开始 checkout `6bc5b14`，其后仅治理文档；应用源码未改变。
文本包来自 [parity](../ui/classic-parity.md)、[图标试验](../ui/classic-iteration-01.md)
及 [唯一命令覆盖](../ui/command-coverage.csv)：明确原始目标、32 个既有 Standard
命令槽、64 light/dark 原始 SVG、disabled/fixture 边界、历史测试、源码和资源来源。
没有发送私有源码全文、个人文件、敏感日志或凭据。

三张 PNG 与一份资源 JSON 已核对且只来自受控证据，但**没有上传成功**：
官方工具栏、official/Qt before/after 对照、真正 LOK 八页样例文档。替代的正常文本
消息在开头明确披露图片未送达，要求不能以旧项目截图代替本次源码证据。
参考是 LibreOfficeDev 25.8.3.2.0 f48，与正式 tag 8ca 不同；XML / 64 SVG 字节匹配
是历史验证，不能声称整个发行二进制等价；官方有效 UI scale 未精确测量。
历史 CTest 13/13、Design Lab 8/8、DPR 1/2 各 219 PNG 等标明是历史结果，
本轮没有重跑应用，软件 DPR 不等于物理高 DPI。

## 长期上下文：PARTIAL

第一条消息只有用户指定的记忆问题，未附新报告、偏好总结、自评或图像。
实际回复恢复了早期 Flutter / 保留 LibreOffice core、Classic 忠实复刻优先、
禁止凭审美猜 UI、真实证据与自治交接等原则；这些细节不在该问题正文中，且多项
能与现有用户指令及 Flutter 归档交叉核对。存在有用既有项目上下文的证据。

模型明确称来源是部分历史摘录、项目上下文和记忆摘要，未声称完整聊天记录；
它不能确认最新 Qt/QML 边界、main 状态、完整验收规格和最终现代 UI 方案。
首次动机的逐字内容、声称的 2025-11-09 / 2026-10-08 日期、具体竞品比较及
PROJECT.md 历史要求，未独立证实；不能当作确认事实，也不能仅因未证实判为虚构。
同一项目中的一次实验不能区分保存记忆与历史检索，不能证明“长期记忆”对审查
质量的独立因果贡献。正式需求仍以用户指令 / ADR / 仓库事实为准。

## 独立审查：有一个可核对的新增发现

外部意见和封存自评一致：本轮是有界图标资源改善，不是新增 32 个功能或完成
整个 Writer；Formatting、Sidebar、Navigator、Status 与上下文行为仍 PARTIAL。
模型将这些已披露缺口归为已知边界，没有伪装成自己的新发现；资源哈希与测试
只是提交记录支持，实际渲染因未见图像 HOLD。

**新增检查点：隐藏命令过滤后的分隔符。** 模型引用
[官方 Standard XML](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/standardbar.xml)
中隐藏 EditDoc / ReadOnlyDoc 两侧分隔符，以及
[Formatting XML](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/textobjectbar.xml)
开头隐藏 DesignerDialog 后的分隔符，正确称其为风险而非已经证实的 Qt Bug。
这一项不在封存自评或发出的文字包中。Codex 随后重新读取两份官方 XML、实际
`LmClassicChrome.qml` 和 `ClassicReference.js`：当前只过滤 item.visible。
确定性模型核对发现 Standard / Formatting 各两组连续分隔符，Formatting 开头
和两条工具栏尾部也保留分隔符。原有 `toolbar-comparison.png` 的 Qt after 行
可见 Save 后双线，而官方行是一条；这是旧实现证据复核，不是本轮新运行截图。
尚未执行新 GUI 状态/全主题回归，没有在本轮修应用。

因此，至少一个外部建议触发了封存自评未覆盖的实际结构检查，具有有界增益。
多数其他意见重复既有范围；“测试指标代替产品成熟度”被合理表述为未来治理
风险，而不是凭缺图断言已经偏离。不能将一次新增检查推广为普遍质量保证。

## 一次优先级澄清与复审

封存 Codex 候选是先补按钮六种官方状态证据，再局部修 Classic 底板/尺寸。
初次外部推荐先把字号 fixture 变为真实 FontHeight 功能切片。这是实际分歧。
Codex 只读确认 Registry 14 个真实命令没有 FontHeight、UI 是 disabled 12 pt
fixture；说明 XML 存在入口不证明 LOK 参数、混合选区、状态、Undo 或 dirty/save
契约成立，要求区分值得调查和可以实施。仅发送这一次澄清。

实际最终答复撤回直接接通字号的优先级，改为先验证 Classic 呈现差异，证实后
有界修复；字号只做参数/状态预检。它仍不承认没有看过的视觉问题已被自己证实，
要求 normal/hover/pressed/checked/disabled/focus、缩放和共享皮肤隔离证据。
它还指出只提供哈希不能让它独立证明封存时间和完整内容。这个反向质疑合理。

可验证的是模型确实在获得澄清后修改了建议并保留不确定性；不能仅因修改方向
与 Codex 接近，就证明没有附和倾向。一次样本不足以评估稳定性或统计质量。
文字“批准”也不构成用户操作授权。网页对话至此停止。

## 后续整合与恢复

建议把外部评审用于官方资源/验收边界核对、任务优先级和完成报告质疑；它必须
提出可追溯依据，再由工程侧核查。当前不适合把它作为无人值守视觉验收或自动
合并门禁。附件权限、确实送达、回复完成判定、引用解析、数据 allowlist、单次
轮数与登录/服务限制都须保留。Human 产品决定继续独立。

下一轮推荐先按实际官方可见工具栏语义验证并修正首尾/连续分隔符，只调整
Classic 呈现，保留完整官方 inventory 与命令顺序；它比直接接通字号范围更小，
有官方 XML、代码模型与历史对照图三类依据。按钮状态采集仍是随后候选。
本轮没有启动这些实现任务，也没有后台重试。

ignored `.local/chatgpt-review-2026-10-10/` 保存封存自评、授权草稿原件、每次发出
文本、实际三份回复、对照评价、附件哈希、静态模型结果、通信状态、失败记录及
最终真实网页截图；私人聊天全文和截图没有进入 Git。证据缺失的 clone 不能
仅凭本报告重新声称实验 VERIFIED。

## 保留的负面证据与历史

| 时间/动作 | 结果及解释 |
| --- | --- |
| 早先未接入扩展 | Browser is not available: chrome；真实历史失败，已被后来 provider 3 实测连接取代，不再代表当前连接 |
| 扩展接入复测 | Example → IANA 导航、标题、PNG 及已登录 ChatGPT 界面 VERIFIED；详情在本机 chrome-capability-recheck 证据 |
| 本轮之前草稿门禁 | 新聊天仍继承“同”，未授权时保护未改；本轮明确授权后记录原文并替换，不能推广到未来其他草稿 |
| GUI 点击 / 等待 | 一次 Playwright 点击没有立即导航，支持的 AX 点击后验证成功；一次 waitFor 未确立回复完成，不计作 45 秒服务器超时 |
| 文件上传 | 两次 setFiles 拒绝，包括用户报告更改权限后的重试；0 附件；chrome:// 设置读取另被协议策略拒绝，未绕过 |
| 结果截图 | clip 接口再次在 5 秒超时，标准 Tab.getScreenshot 成功生成实际 JPEG；失败未抹去 |
| 既往治理解析 | ignored Mermaid 依赖缺失导致首次失败；恢复指定版本后成功。本轮最终解析和恢复检查见本地报告 |

上述首次通信实验的应用构建、CTest、真实 Writer 编辑/保存回归 **NOT RUN**。只做通信、
资料身份、只读结构核对与治理文档验证；不把历史 PASS 当新回归。

## 首次外部发现驱动的修复闭环 — 2026-10-10

用户随后明确授权有界分隔符修复及一次适当的文字复审。复用既有隔离分支和
独立测试对话，不重测接入/记忆、不重做图标、不新增工作区。最新实现和回归结果
见 [parity](../ui/classic-parity.md#separator-repair--2026-10-10) 与 [STATE](STATE.md)。

before source `5f7bcc0037dc72f69bfb5f41f30a8eda180a8fd8` 上新增的实际 QML red
测试确认 Standard/Formatting 的 13/15 冗余分隔符；修复 source
`f4baa746ad33696e717f589df9bedc48eea0126c` 的最小显示层规范化后为 10/11，
原始命令数据不变。先完成本机代码/截图自审、CTest 13/13 与两 DPR 矩阵，再发送
一次最小文字包。提交给模型的测试结果是该 source 的真实记录，不是历史图标 PASS。

本次 **1 条发送、1 份完成回复 VERIFIED**；发送前确认同一测试 URL、空输入框，
没有覆盖新草稿。没有图片附件，也未重试上传权限。模型实际给出有条件局部 PASS，
称重新核对官方 XML、得到相同 13→10 / 15→11 结果；Qt 源码和执行日志只是收到
的工程陈述，未独立复验。独立视觉继续 HOLD，没有把图片描述当观察。

**新增非阻塞检查点：重排后的实际点击分发。** 首次自审覆盖了 metadata/顺序/
状态和零意外 dispatch，但没有明确通过 Classic 按钮点击验证真实命令身份。
Codex 确认这个验证缺口后，在现有 live Writer 用例中补入真实 Formatting Bold
和 Standard Undo 点击，断言 Registry ID、原生 checked true→false、confirmed dirty
及无 helper 错误。聚焦运行 4 passed / 0 failed/skipped，测试提交
`c4f4bf5d852f3d6393065449d3ddcfa5b97771d0`；最终回归身份记录在 STATE。
这项是额外验证，不是已经发现错误分发，也没有修改命令实现或接通新功能。

外部模型的最后一次答复针对 f4 源码证据；它没有收到之后 c4 补验的资料，不能
声称最终测试提交被模型亲自复验。之后没有澄清或第二次发送，没有强求模型同意。
本次新增价值是具体点击验证缺口；与首轮分隔符发现一起说明文字审查可以帮助
增加有界测试，但不证明成熟双 Agent 系统或全面产品验收。

本地 ignored `.local/classic-separators-2026-10-10/` 保存先行 self-review、唯一
request、真实 reply DOM、网页 JPEG、补验日志和证据身份；Git 中只记录以上事实，
没有私人聊天全文。Human 视觉门禁与 **ACCEPT WITH CONDITIONS** 保留，完成后停止。
