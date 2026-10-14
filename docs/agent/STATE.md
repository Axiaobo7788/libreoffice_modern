# 当前状态与恢复

主线收敛快照：**2026-10-11**。`main` 是正式 Qt/QML/C++/LibreOfficeKit 开发主线；
Flutter 最终归档与精选视觉证据独立保留。日常默认复用 main。运行 `git rev-parse HEAD`
读取含交接文档的当前 HEAD，再执行 `python3 scripts/agent/check-handoff.py`。
活动开发引用：`origin/main`

| 审计引用 | HEAD |
| --- | --- |
| origin/main | `2d43d17c7252e9abf8a991a4477ea55b03b3a044` |
| origin/archive/flutter-prototype | `56e05c2398e96569ac41e5e29dd7725253abb5cf` |
| origin/ui-previews | `516f245e99dee107fbb0ea828658020de1ce5980` |

引用是 fetch 后的 checkpoint，不是实时远端。指定活动开发引用可正常 FF 到当前
checkout 已包含的历史；恢复审计会明确报告 checkpoint 和 actual。未知竞争提交、
回退与归档/证据引用漂移继续失败；此规则不代替 fetch 或用户授权。这里的 main SHA
是 PR #1 合并时的 checkpoint，正常后续提交不能通过写入自身 SHA 来表示实时状态。

最新完整共享资格 source：`dac4838472483c9d420bd99de3fbd61f7b3ec4f0`。
最新验证应用 source：`dac4838472483c9d420bd99de3fbd61f7b3ec4f0`。
最新验证记录：`.local/footnote-feature-2026-10-14/exact-dac4838/verification.json`。
最新 Feature 验证应用 source：`a2524dc02d8d77a5bffd2a7fc68fa28fd80185f6`（产品提交
`c56b6a08133210be8601c6a970d7160200d72e41`，其后仅增加 formatting suite deadline）。
最新 Feature 验证记录：`.local/endnote-feature-2026-10-14/exact-a2524dc/verification.json`。
2026-10-14 Automatic Endnote v1 **FEATURE GATE: PASS / REPOSITORY HEALTH: DEGRADED**：
固定 Writer 25.8.3.2 `swriter.sdi` 与 `textsh1.cxx` 证明 `.uno:InsertEndnote`
是与 Footnote 共用 handler 的无参数自动编号槽；原 Standard 顺序47和
Insert > Footnote and Endnote > Endnote 现连接 `writer.insertEndnote`。note typed path
仅 allowlist Footnote/Endnote，共用单 pending，前端/helper 复核 epoch、真实
paragraph/caret/selection、native enabled 和 readonly，原始带参数调用拒绝。真实
endnote `i` 引用与中文正文、两级 Undo/Redo、dirty、save/reopen 通过；独立
ODF oracle 核对 `note-class=endnote`、citation/body 和 same-session content identity。
只读原文件字节不变；脚注/尾注交叉 pending、stale epoch/context、native no-op、
两类 helper kill/restart 均验证。

精确 source writer-formatting **41/41, 307.57s**；排除既有 PARKED Save As picker 后
Design Lab 软件 DPR1/2 各 **85/85、479图**，958图路径/hash/尺寸已建索，
report QML warnings为空。完整 CTest **17/18, 992.36s**；唯一失败两次均是
`classicSaveAsPickerWorkflow` affirmative-button 生命周期，该生产路径未改，原始
负例保留且不计为PASS。原300s formatting timeout及同一 data function 连续杀死
两个helper的fixture串扰均保留；planner10证明deadline只增至360s，注册/
RUN_SERIAL/environment不变。DPR2 两条已有 DelegateModel teardown warning 记 DEFERRED，
场景均通过，不宣称零全部Qt warning。完整共享绿线仍是上方 `dac4838`；
Endnote Feature 不把已知 Save As 归因为自身通过。当前docs/CI checkpoint待提交推送。
2026-10-14 Automatic Footnote v1 **FEATURE GATE: PASS**：Writer 25.8.3.2
`FN_INSERT_FOOTNOTE` 的无参数自动编号契约及 handler 已按固定源码核对；原 Standard 图标和
Insert > Footnote and Endnote > Footnote 均连接 guarded typed API。前端和 helper 复核 epoch、
真实 text/caret/selection、native enabled、readonly 和单 pending；raw 参数入口拒绝，helper
disconnect/restart 后恢复。真实脚注正文含中文、两级 Undo/Redo、dirty、保存重开及独立 ODF
oracle通过；只读原文件字节不变。Core 在脚注内保留 stale enabled callback，第二次真实 dispatch
返回 false；worker 仅在 Undo count、段落、caret、selection 全部未变时撤销对应 intent，已有
首个修改仍受保护。重新 configure 后精确 source 完整 CTest **18/18，977.88s**，完整 DPR1
**84/84、484图**；脚注 mouse toolbar / menu Return 在软件 DPR1/2 各 **4/4、6图**，零 QML
warning。独立 recovery 全矩阵的 DPR1 与 DPR2 各 **83/84**，均只复现已有 Qt Quick Save As
picker 生命周期失败；明确排除该 PARKED 函数后，各 **83/83、473图**通过。CTest 内 DPR1 的一次
84/84 不抹掉这两次负例。两 DPR 共946图的路径/hash/尺寸、错误 runtime 调用和source-identity
修复前记录均由 recovery 复核。手动 anchor/font、Special dialog、保护/复杂上下文与
Human 视觉仍 NOT RUN/DEFERRED。Footnote checkpoint `21b35a5` exact hosted CI SUCCESS。
2026-10-14 Select Cell/Row/Column v1 **FEATURE GATE: PASS**：官方 Writer25.8.3.2
`EntireCell/EntireRow/EntireColumn` 无参数槽和实际2x2 native preflight均已核对；普通B1、readonly A1、
outside table共九场景证明精确选区、零dirty/history与相同content.xml。EntireCell实际正确选中时返回
`success=false`，实现只对该已证实假阴性仍要求matching receipt加真实TEXT selection；Row/Column/
Table保留正向receipt。原Classic四入口、mouse/Return/Space/palette、focus/Accessible、readonly、
epoch/generation、stale/late/helper restart与raw参数拒绝均由共用typed path验证。精确source定向
Table **5/5 data rows + shared SelectTable**、软件DPR1/2各11/11和116张图、零QML warning；
Shared Core Smoke VERIFIED 23.31s。隔离KWin/private DBus/Fcitx完整 CTest **18/18，963.12s**，
Design Lab DPR1 **82/82、478张当前source图**。完整DPR2实际 **81/82、468张**，唯一
失败继续是PARKED的Qt Quick Save As预选回退到`profile.odt`；保留原始失败后，明确排除该
PARKED用例的其余完整DPR2清单 **81/81、467张**通过。双DPR共945张图、尺寸、hash、
零QML warning与负面记录已由recovery索引复核；没有把Save As计为PASS或已修复。初次相对
runtime路径与QtTest logger参数造成的两份执行器失败也保留，不计产品失败。当前
checkpoint `af2b4184d3b804295f772efb1d6bb81acd0f51c4` hosted Static quality
[run 38471399288](https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/38471399288) **SUCCESS**。
2026-10-14 Select Table v1 **FEATURE GATE: PASS**：原 Table > Select > Select Table 和 palette
已连接 guarded typed API；单层真实 A11y cell context、epoch/generation、native selection kind、
UNO receipt、双 deadline/ticket、readonly、stale/late、helper kill/restart、dirty/history 和 exact ODF
均通过。实际 Classic mouse/Return/Space/palette/focus/Accessible 在软件 DPR1/2 各6/6、9张新图；
精确source API3、protocol3、selection guard3 与 Shared Core Smoke VERIFIED。HIGH执行的应用patch
SHA256 `a4343bce68476ce049ffa3a4e6c340268ed42a612aafb57c7f855f36e94d0704`
与base6d→source266的应用/测试diff逐字节相同；完整 CTest **17/18，950.69s**，TableStructure10、
Delete9、Select3、Render11、Logic22、Formatting36、Foundation18、Input11、A11y8全通过；Design
Lab **78/79、470张图**。唯一失败仍是 Qt Quick Save As fallback picker 生命周期，这次在已有目标的
post-edit overwrite affirmative button；相关生产路径未改、其余78 UI及保存/Writer suite通过，归为
**KNOWN UNRELATED FAILURE / PARKED**，未skip、未降断言、未retry-until-green。
source266 的历史checkpoint已由后续main CI验证；其结果不代替上方sourcef7的exact CI。

以下 2026-10-13 source73 是上一轮共享选区安全 checkpoint，不覆盖上方最新事实。
2026-10-13 最新执行 source：`73b23096c7056c50ad424f2bc1fd42be21d64485`（已正常FF到远端main）。
**FEATURE GATE: PASS** — 有界native selection安全修复及相关用户工作流；
**REPOSITORY HEALTH: DEGRADED — KNOWN UNRELATED FAILURE**，不能称全仓绿。
当前完整configure/build、隔离Wayland/Fcitx CTest **16/17，907.71s**；Writer14、Formatting36、
Logic22、Foundation18、TableStructure10/Delete9、Image10、Render10、Input11、A11y8通过。
Design Lab DPR1 **74/75、452新PNG**，唯一失败是原Save As选中文件profile.odt。
正确editor/Ready状态、无保存信号与clean状态已保存；picker/测试/Registry/URL保存路径未改，
selection-kind不参与filename，按实际依赖调查归为KNOWN_UNRELATED；失败率/时序因果未估计。
当前相关DPR2 **13/13，43.25s**，含字体/样式/列表/行距/切文档/四Go场景，零QML warning；
完整当前DPR2 **NOT RUN**（无生产QML/视觉资源变更），未继承旧75/74结果。
精确索引 `.local/test-throughput-2026-10-13/high2/verification.json` 与 `ui-fixed-dpr2/`。
原source9b过宽context禁用导致字体失败及300秒超时为NEW_RELEVANT_FAILURE，负例和383部分
新图留 `high/`；未弱化断言、未skip、未retry-until-green。73将真实kind与段落状态分开，
frontend collapsed资格、native insertion/replacement/Go各自核对；两保存content.xml精确保留。
原typed1x1在整表选区丢A1/B1的真实负例留 `table-selection-preflight-2026-10-13/app-negative-2/`。

bounded吞吐维护已有实际成果：Shared Core Smoke25.33s（Foundation5/Writer3/Design3，source8854），
相关函数也全部在当前full gate执行通过；普通Feature组合smoke不代替HIGH。独立DPR1/2
Go/Find/mouse并发各10/10/18PNG，路径/hash/实际DPR/owned PID/cleanup通过，完整矩阵并行
NOT RUN/不启用。Python -j1/-j2两suite均2/2、0.53/0.52s无实质收益，不改RUN_SERIAL；
full f5基线939.08s保留，当前907.71s非同一全部通过覆盖，不宣称性能改善。历史ff7零生产diff
的SaveAs/Find归因、P0-P3/DEFERRED/v1退出与产品batch规则已验证，planner10/recovery36/icons4/
tracked links/assets/Mermaid通过。exact source73 hosted [Static quality run38394641754](https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/38394641754)
实际 **SUCCESS**。后续仅文档HEAD的CI仍按实际Actions核对，不继承此SUCCESS。

Active Milestone切换为 **Footnotes and document references become genuinely usable**，完整
Classic/Writer PARTIAL、架构ACCEPT WITH CONDITIONS。原Table > Select四项普通单层v1已经退出；
nested/protected/complex selection为DEFERRED，Merge继续PARKED。Automatic Footnote 与 Endnote
普通v1已闭合并退出继续深挖；手动 anchor/font 与 Special dialog 留 Advanced/DEFERRED。
下一最高 machine-actionable READY 是 **Bookmark native contract preflight**：核对官方
`.uno:InsertBookmark` 参数/对话框语义、同名/无效名、native state、Undo/Redo、readonly、save/reopen
和实际ODF结构；证据不足时不猜JSON。其后重新比较 Hyperlink、Cross-reference 与
reference field 的可靠契约和用户价值。
新原生context3已实际确认inList2x2、outCount1/row-col=-1、物理页1正文真实caret、
outside SelectTable无选区、只读选择、零Undo/Redo与四content.xml精确相同；NoState/null查询
不能假冒native enabled。证据 `table-selection-preflight-2026-10-13/context-3/oracle.json`。
Merge仍PARKED：空格P3/Table Contents字体18pt在Undo变Standard且无availability；
RESUME WHEN可靠选择/状态契约与格式保留history。Save As仍PARKED/HUMAN：受支持Quick fix或
Human授权可审查adapter，不能切Widgets生产；其门禁不阻塞独立产品任务。页8首行下沿等视觉
polish为P2 DEFERRED，REVISIT WHEN导航主路径受影响或正式Classic定位验收；不继续无限深挖。
当前前三瓶颈：Bookmark/Reference/Hyperlink 等文档引用能力、Save As可靠初始化、Classic结构/行为。
外部本轮review NOT RUN；确定性Feature不依赖Reviewer。
完整恢复审计仍准确报告相对上方648共享视觉qualification的应用变化，静态恢复通过；该旧字段
不是当前Feature gate或全局停止判断。实机HiDPI/Vulkan/nativeGTK/Human视觉仍NOT RUN/HOLD。

Remainder Audit：授权方向仍有高价值machine-actionable work；表格四种选择v1已按普通用户出口停止
深挖，nested/protected为DEFERRED，Merge因实际Undo格式丢失继续PARKED。checkpoint/CI后必须跨
workstream重新调度下一项产品READY，不把Feature Done当自治完成。
本会话到达context/resource恢复边界时保存此checkpoint，下一会话直接继续产品，不重做迁移、
治理、图标、旧CI修复或无变化的完整矩阵。没有退出后后台Agent/服务。

以下为此前同日Task与历史checkpoint记录；其“下一READY/未push”以以上当前事实为准。
2026-10-13 恢复：远端main已正常包含 `8f3ea1b`，应用与完整执行source65无差异。
该HEAD hosted Static quality run38355237369失败：planner回归仍替换不存在的240秒字串；
CMake已为300秒，实际没有缩短，失败日志与本地复现留
`.local/ci-planner-maintenance-2026-10-13/`。有界修复读取实际超时、断言变更确实发生，
保留相等/增加允许、缩短拒绝，并拒绝registration/serial/environment/fixture变更与增时组合。
planner10、recovery36、icons4、tracked links/assets及Mermaid实际解析通过；应用GUI/CTest本轮NOT RUN。
修复source `751aaa36b277f4b3a357bf8647a488a7662af422` 已FF推送，exact HEAD hosted
Static quality run38357275804实际 **SUCCESS**，原失败日志保留；维护已闭合并返回产品自治。
物理页导航typed API Task专项 **VERIFIED**：真实当前页/页数、单pending/epoch/context/bounds、
readonly、几何确认、dirty/history/save/reopen、旧/畸形结果、超时晚回执及helper kill/restart。
`.local/go-to-page-feature-2026-10-13/api-3/` 为base751+准确patch身份，Logic5/Formatting9；
故意损坏ODF被新oracle拒绝。两次新测试错误的dirty假设已按现有安全契约纠正，负例保留。
API仅普通collapsed text cursor切片，UI/完整共享HIGH Gate尚NOT RUN，不宣称Feature完成。
原Go To Page入口UI Task已专项VERIFIED：DPR1/2各14/14，四真实新场景与原Find/重复导航/鼠标格式；
菜单/快捷键/invalid draft/Tab/ShiftTab/Escape/Accessible与只读文件字节通过，ui-4/5新截图已查看。
原QML未暴露方法调用的warning及新测试零宽矩形问题负例留存，现由C++正确epoch回执揭示光标。
重新调度已完成Find选区后的原生预检及实现Task：单段forward Find/backward选区、真实anchor/endpoints
与错误/缺失anchor拒绝；五保存oracle及API4 Logic6/Formatting9、UI6/7两DPR各14/14通过。
不放开对象/未知context；证据 selection-preflight/ 与api-4/，普通选区不再被当作collapsed-only排除。
当时下一READY为冻结组合候选执行完整共享HIGH Gate；最新执行与重新调度见上方。
受控官方页dialog tag与本机runtime XML字节匹配；完整Feature/Milestone仍PARTIAL。
旧SaveAs矛盾仍独立PARKED/HUMAN，不阻塞该导航工作或本次明确授权的维护推送。
完整恢复审计仍报告相对648的应用变化；不削弱该历史qualification检查。
当前应用Task候选 `938832d36dd289315bf6f818c0de9e5f3f27f870`，已在远端main；
最新完整接受身份仍为上方648。旧Find候选6c的完整执行身份9ef见下方，不能冒充938的强Gate。
938真实重复Home/End视口修复Task已验证；执行source `65f4fbbb3afc11eefccc80e02053eb9e9633c1b7`
configure/full build通过，隔离Wayland/Fcitx完整CTest **17/17，885.10s**；Formatting33、Logic18、
Input11、A11y8与保存/图片/表格完整suite通过。DPR1与软件DPR2均 **71/71、各454新PNG**，
DPR2 281.32s；1334证据hash在 `keyboard-navigation-feature-2026-10-13/checkpoint-1/verification.json`。
本次完整执行VERIFIED；旧Qt6.11 SaveAs post-Ready矛盾仍PARKED，未通过重跑宣称修复或清除qualification gate。
捕获QML binding warnings为零，实际DPR2 cleanup DelegateModel::cancel9/7与runtime libcurl warnings保留。
最新执行source65不等于最新完整接受source648；当前push/新发布/CI仍HOLD/NOT RUN，待已有可靠性门禁闭合。
`3594cb8` 新 configure/full build通过，但完整CTest **15/17，863.71s**：Design61/62
在DPR1重现Save As selectedFile=profile.odt；Formatting32/33在新增Find流程Undo尚不可用时失败。
428张本次DPR1 PNG、全部日志/保存文件hash留 `literal-find-feature-2026-10-13/checkpoint-1/verification.json`。
后续 `bacc0d9` 修复只读text context的Find QML通知，`51f830c` 等待原生Undo/Redo enabled，
`6c5518d` 修复pending期间大小写改变后旧结果误标当前选项。专项与完整相关suite见当前Milestone；
`9efbf24` 本次重新configure/full build通过；隔离Wayland/Fcitx CTest **17/17，885.22s**，
Formatting33、Logic18及其余完整suite通过；DPR1 **65/65、444新PNG**。完整软件DPR2
**64/65、434新PNG、259.08s**，再次仅Save As预选失败，零捕获QML binding warning。
索引 `literal-find-feature-2026-10-13/checkpoint-2/verification.json` 为PARTIAL，1307本地证据hash；
`ff7db7b` 仅补失败诊断，原断言保持：完整诊断DPR2同样64/65，真实model Ready/count138后
公开selectedFile仍profile.odt、编辑框仍源名，不能把等待Ready作为修复。当前push/publisher/CI HOLD/NOT RUN。
2026-10-13 新应用候选 source `7daaf16b2946aeb2bd44d65ad1c0ce2386ae6dae`：
两笔本地产品提交 `41b285f → 7daaf16`；原Standard/Insert第一项及Ctrl+Return连接无参数分页。
双层epoch/native text/availability/readonly fence，raw/参数绕过拒绝；15秒无ack仍保护dirty。
实际新页光标不可见和官方Ctrl+Y缺失已修复，caret replay不打断手动滚动、不抢菜单focus。
重新configure/full build及隔离Wayland/private DBus/Fcitx CTest **17/17，860.73s**；
Formatting30、Writer14、Foundation18、ImageWrap10、TableStructure10、TableDelete9、
logic15、input11、A11y8通过；真实start/middle/end、history/dirty/save/reopen与继承ODF分页语义。
DPR1完整58/426新PNG/零QMLwarning；两次fresh-XDG软件DPR2均**57 passed/1 failed/416PNG**。
失败均为Qt6.11 fallback Save As预选源文件却selectedFile=profile.odt，截图中文件名仍是源名。
SaveAs生产代码与整个测试函数同source648；没有新因果证据，没有弱化断言/skip/强写文件名。
**HIGH Gate PARTIAL，普通分页Feature checkpoint HOLD，NOT PUSHED；不把重跑当作修复。**
最新完整接受的source仍为上方648；候选证据`.local/page-break-verification-2026-10-13.json`
为PARTIAL，核验1258本次截图hash、79 ODT/2 DOCX、5 exports、116 image及182 table文件。
原错误Qt key小写、caret不可见、CtrlY、native readonly设置/锁干扰及owned Ninja重叠均保留。
missing/extra-break两个损坏ODF都被拒绝；implicit source defaults/reopen opacity等价PARTIAL。
固定Reviewer四图/两次发送/完整回复 VERIFIED，准确识别新页字符与光标；已有ODF断言澄清后
撤回持久化REVISE，没有新增阻断bug，增益PARTIAL；未执行测试。私聊留ignored本地，Human视觉HOLD。
当前源码publisher/新精选发布/远端CI **NOT RUN**（资格Gate未满足）；旧环绕发布是历史证据。
恢复审计会报告当前app与最新完整验证source不同，这是精确门禁，不能通过改脚本/旧PASS绕过。
架构ACCEPT WITH CONDITIONS、完整Writer/Classic PARTIAL，物理HiDPI/nativeGTK/Vulkan NOT RUN。

main 已包含该 source、Chrome 图片审查记录 `4073a96` 与按原顺序重放的三笔最终
治理提交：`7f6ed6e → 65301b3`、`3ce13cf → fd9b2d9`、`06f28b2 → 48e1032`。
每笔均保留原身份的 cherry-pick -x 记录并验证 patch 等价；未制造额外 merge commit。
PR #1 已 **MERGED**，合并提交 `2d43d17`，时间 2026-10-11 10:59:48 UTC，保留历史。
用户已授权并完成本轮正常 FF 推送 main；CI 成功后，已被 main/archive 覆盖的退休分支也已
按审计清理。日常合格开发默认 main。force/history rewrite、未知资产清理、Release 仍禁止。
主线收敛 bounded task 已完成，不再限制后续产品工作；详见 [收敛记录](git-governance.md#当前主线收敛--2026-10-11)。

## 最新成果与状态

架构继续 **ACCEPT WITH CONDITIONS**，完整 Classic / Writer **PARTIAL**。

| 领域 | 限定事实 |
| --- | --- |
| Flutter 持久化 | VERIFIED：正式 archive/flutter-prototype 已为 56e05c2；十文件再次与原始 inventory、旧 checkout、Git blobs 和隔离恢复哈希匹配，敏感模式检查无命中。旧 8 tracked + 2 untracked 工作区不变；归档不合入 Qt，重复归档 ref 可清理 |
| Qt 主线与 PR | VERIFIED：main 已正式包含 Qt 根目录、32 Standard / 25 Formatting 图标、分隔符、键盘/语义和 v3 修复；4073a96 图片审查与三笔最终治理均已整合。PR #1 已 MERGED；最新 main 的远端身份/CI 按当前 Git 与 Actions 核对，历史静态成功不冒充本轮运行 |
| 鼠标格式操作 | VERIFIED：实际 Classic Bold 点击曾夺走正文焦点；限定 toolbar 的 Tab focus 修复后，点击一次、Core checked、立即打字和确认 dirty 测试通过。键盘/Accessible/readonly 保留；[parity](../ui/classic-parity.md) 记录差距 |
| 输入回归同步 | VERIFIED 有界：实际窗口/正文焦点、预编辑/提交、保存触发及 native availability 同步；Fcitx SDK 可用时读取当前 input-context 的实际候选并选择“世界”，不假设 Space 的第一候选排名。原无 SDK 路径与断言保留。专项排序干扰与隔离完整回归通过；共享桌面失焦、原候选“时节”等失败保留，实机稳定性 PARTIAL |
| 字体工作流 | VERIFIED 有界：原文本工作流与原生目录保留；新增 Latin/CJK mixed 0/empty、真实 selector family/size 输入、size Undo/Redo、confirmed dirty、四保存 ODT 的 Western/Asian 字体/字号与中文/样式/fr-FR/link、Unicode save/reopen、实际 QML/Accessible/readonly 通过。继承样式初始 state PARKED；CJK family Undo/Redo 新原生七保存预检通过，持久 family/cursor UI、glyph fallback/CTL/保护区未验收 |
| 现有段落样式 | VERIFIED 有界切片：128 原生 ParagraphStyles、内部 Style / 已观察 Template 别名、代表段落状态、跨段应用、Undo/Redo、两次保存重开、只读和实际 QML 控件通过。混合选区不是统一样式断言；创建/管理/完整本地化名称映射仍 PARTIAL |
| 默认项目符号/编号 | VERIFIED 有界切片：现有官方 toolbar/menu/palette 入口、native bool/混合段落语义、Undo/Redo、confirmed dirty、三次保存重开、只读/不可用/crash 与真实 QML 点击/快捷键/Accessible/focus 通过；保存的 ODT 为两项 bullet / 两项 number / off 零列表，正文保留。随后列表层级 1–10 的有界切片已验证；自定义/重启/保护区未验收 |
| 段落行距 | VERIFIED 有界切片：官方 Format > Spacing 的 1 / 1.5 / 2 native bool、混合段落、Undo/Redo、dirty/save/reopen、readonly/crash、实际菜单鼠标/Return/Space/Accessible/focus 与两皮肤三密度、800/390 窄屏通过。四个预检保存值的 ODT line-height 精确为 100/115/150/200%；1.15 缺 state subscription、通用对话框继续 disabled |
| 段落间距 | VERIFIED 有界切片：官方 Increase/Decrease、native enabled/disabled、零/5670 twips 上限/混合选区、Undo/Redo、confirmed dirty、四次保存重开、readonly/crash 与真实 QML 点击/横向导航/Return/Accessible 通过。ODT 上下间距均为 57/114/57/0 twips，正文精确保留；success=false 不被误用为未修改证明。任意输入/保护区未验收 |
| 列表层级缩进 | VERIFIED 有界：原 Increment/Decrement 入口仅在已观察 native 列表上下文与 enabled 状态开放；mouse/Space、Undo/Redo、dirty、两类列表保存重开及最大层级通过。ODT 深度为 2/2 和 10/10、原文保留；实际只读 native false 与注入旧回调均不绕过禁用。普通段落缩进 PARKED，未虚构宽度边界 |
| 清除直接格式 | VERIFIED 有界：原官方 ResetAttributes toolbar/menu/palette 与 Ctrl+M，native availability/readonly/crash，组合字体/对齐/行距/level-2 list、collapsed 当前词、Undo/Redo 和七份保存 ODT 的原文/命名样式/fr-FR/link 保留均通过；Core no-op ModifiedStatus=true 仍保留 dirty/关闭保护，表格/保护/RTL NOT RUN |
| 删除线 | VERIFIED 有界：原官方 Strikeout 入口与 Colibre 图标、原生 bool 与 mixed/cursor/current-word，Undo/Redo、dirty、八份 ODT 精确属性/原文/样式/fr-FR/link、保存重开/只读/crash 与实际 QML mouse/keyboard/Accessible/窄屏通过；double-line/custom/保护/RTL NOT RUN |
| 上标/下标 | VERIFIED 有界：原官方 SuperScript/SubScript 入口、argument-free toggle 与原生互斥 bool；mixed/cursor/current-word、Undo/Redo、dirty、九份 ODT 的 super/sub 58% 与 off/Clear、保存重开/只读/crash、真实 QML 点击/键盘/Accessible 与皮肤密度窄屏通过。手动位置/比例、保护/RTL/复杂脚本 NOT RUN |
| 段落对齐 | VERIFIED 有界普通 LTR：左/中/右/两端对齐 argument-free 与 native bool 同步，mixed 全 false、cursor、Undo/Redo、dirty、四次保存重开、readonly/crash/错误状态和实际 QML mouse/Tab/Return/Accessible/Ctrl+J 通过；ODT start/center/end/justify、原文精确。RTL/保护区/特殊 HTML NOT RUN |
| 相邻正确性修复 | VERIFIED：LOK saveAs 采用官方 TakeOwnership，使连续保存后的 native modified state 正确；EditDoc 补齐锁冲突只读保护；文档切换重新约束滚动范围，长→短文档不再出现无可见 tiles 的空白画布。原失败与确定性修复前后保留 |
| 个人 profile 隔离 | VERIFIED Linux：迁移 XDG_CONFIG_HOME 后同时拒绝配置位置与 HOME/.config 下的个人 LibreOffice profile，以及现存祖先符号链接；独立 helper profile 仍允许。原完整回归暴露的路径绕过已修复，新故障测试与 logic 14 passed；未读写个人 profile 内容 |
| 恢复与 CI | 本地 VERIFIED：36 项恢复测试、4 项图标提取测试、静态链接/资源及真正 Mermaid 解析。hosted checkpoint e56f148 的 main Static quality 成功（run 38200161492）；本次当前 HEAD 的精确运行另存 final-cjk/ci-checkpoint.json，不能继承 checkpoint 成功。Actions 固定官方 Node 24 SHA，原 Node 20 弃用日志保留。CI 不运行私有 Core/GUI |
| 官方视觉与外部审查 | 六按钮状态 NOT RUN；官方 UITest 替代路径的实际调用/截图仍未验证。2026-10-11 Chrome 图片联调 VERIFIED：新 task 中 PNG/JSON 盲读取、ASCII/中文空格路径、四张官方/当前/历史 Qt 图对照及完整回复/重载留存实际通过；审查增益与长期可靠性 PARTIAL，完整产品/Human 视觉仍 HOLD，见 [实验记录](chrome-review.md#图片传递与视觉审查联调--2026-10-11) |

## 最新证据与历史边界

`.local/core-formatting-2026-10-12/` 保存 release tag / Dev f48 的官方源码哈希、
native 回调与 typed 参数、连续三次保存、readonly/kill/restart、实际 QML 输入/弹出/焦点，
以及两 DPR 的完整图像/日志索引。首轮完整回归 **13/14** 的空白画布失败、修复前
滚动位置 25349.2 的确定性失败、save-copy 的 dirty unknown 与 stale-lock 只读发现均保留；
后来 PASS 不删除这些负面证据。封存 self-review 位于该根目录。
固定 Reviewer 已由 Human 定位，sourceac 的外部格式二审 **VERIFIED 有界通信 / PARTIAL 增益**：
实际 4 PNG、两次发送与完整回复，新增组合 ResetAttributes 回归意见，native no-op 证据后
撤回 clean-state 建议。新 sourcedbe 实现未再送二审；Human 完整视觉仍 HOLD。
私有定位、封存自评、真实聊天和网页 JPEG 位于 `.local/core-formatting-review-2026-10-12/`，
不提交会话 ID/全文。旧 Reviewer PARKED 已解除，不构成其他 Writer 任务的依赖。
source504 字体五图、sourcebb45801 样式五图与 source09dd849 列表四图已通过现有 publisher 的 prepare/报告/PNG 校验发布到独立 ui-previews（没有伪称完整 CLI dry-run）。source13a9f13 行距五图亦已发布；source55529ee 段落间距五图也已通过相同校验发布，含初始/增大/重开/混合/只读；[段落间距 manifest](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/55529ee7d176a1ccb4c10166a251bdd06f6197e5/manifest.json)。[最新行距 manifest](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/13a9f13e53fb9279d5e5067a4a5ec14d0b3cda4f/manifest.json)。

以下为 source `848416d1a8d5c7c3ee13d420b40b9bec9ec32e18` 的历史结果，不能冒充最新源码：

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
  preview worktree / ui-previews 独立，不参与代码合并。完整矩阵仅本地，精选截图按各自源码身份远端发布。

ignored 证据不会随 clone 分发；无证据时普通恢复应 PARTIAL，严格恢复应失败。
审计保存日志/哈希不是重新执行测试，不能用聊天摘要补成 PASS。

hosted 静态验证 source：`5e690f4f49e351f5b9bd2ceb859a2dc2e98b1856`；
[实际 push 运行](https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/38118894580) /
[实际 PR 运行](https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/38118895323)。
日志及 Action tag/commit/runtime 来源位于本轮证据根的 `actions-node24.*` /
`actions-provenance.json`；最终仅文档提交的 checks 仍须按 GitHub 当前 HEAD 核对。

## 主线收敛验证与恢复点

`.local/main-convergence-2026-10-11/` 保存重新 fetch 的 refs/PR/worktree 审计、十文件
隔离恢复、治理重放映射和 cleanup 判定。`pre-convergence.bundle` 已实际 verify，包含
整合前全部 refs/历史，保证重放后的原提交身份亦可恢复；未删 tag 或提交对象。
恢复检查现在要求 main/archive/ui-previews 三个明确身份，而非已退休的“五分支”数量；
只允许 STATE 声明的活动开发引用按已包含的祖先关系正常 FF，竞争/回退仍失败。
本轮运行静态/严格本地恢复、故障测试、Markdown 链接、真实 Mermaid 解析、应用
diff identity、敏感检查和 diff --check；精确输出与 main CI/清理结果留该证据目录。
本地 VERIFIED：27 项恢复测试（保留原 19 项并增加 main/三引用及拒绝边界）、4 项
图标提取测试、31 Markdown / 117 本地链接、114 原始 SVG hash、21 历史截图与
464 当前 source 截图 hash，以及真实 Mermaid flowchart-v2 解析；未运行浏览器渲染。
应用源码与 source848 等价，本轮 build/CTest/Writer GUI 回归 **NOT RUN**，未继承为新 PASS。

## 当前自治模式与 Active Milestone

**AUTONOMOUS_DEVELOPMENT: ENABLED**

当前 Active Milestone：**Footnotes and document references become genuinely usable**。
最新调度以文件顶部2026-10-14 checkpoint为准：Select Cell/Row/Column/Table单层v1与HIGH gate
已经完成并退出；Automatic Footnote/Endnote v1 的 native/API/Classic/保存重开/故障边界已
完成。下一最高 READY 为 Bookmark native contract preflight；参数、同名、readonly、history、
save/reopen 与ODF结构未证实前不连接UI。nested/protected table selection已DEFERRED，
Merge和Save As只阻塞各自 claim，不阻塞该文档引用 Milestone。
Find/navigation普通v1机器工作流已通过当前真实API/UI/CTest；共享HIGH SaveAs仍独立PARKED，
不宣称完整Find/Classic验收。以下保留其历史实施与门禁，当前READY/CI以顶部为准。
前一手动分页普通body API/UI与全CTest通过，但Feature HIGH checkpoint **PARKED / PARTIAL**：
REASON: source7da两次完整DPR2及source3594完整DPR1均失败于既有Qt6.11 Save As预选契约。
ATTEMPTED: fresh XDG/两完整矩阵、实际截图/URL、与648的SaveAs生产及测试完整函数diff；
不改断言、没有计作PASS。公共Qt FileDialog生命周期替代实验8个实际reuse/cold均通过，未复现应用负例；
不能据此推测修复。结果`.local/picker-lifecycle-preflight-2026-10-13/verification.json`为PARTIAL。
RESUME WHEN: 受支持的初始化修复与对应强验证，或Human明确接受精确已有边界；当前push HOLD。
只阻塞相应完整Gate/push/Feature Done，不阻塞独立的受控native Find产品研究。

当前Find本地Task候选：`eb8307e` typed literal API → `45a48a2` 原Edit > Find/CtrlF/Find Bar。
API单pending/epoch/ticket、只读、raw ExecuteSearch拒绝、畸形结果、15秒SIGSTOP晚结果及SIGKILL
实际验证；两个child单次QTimer在完成/reset/fail时取消，不累积后台timer。五保存ODT由独立oracle
核对content.xml完整不变及用户Z的Undo/Redo/reopen；错误正文/属性两fault被拒绝。
Task专项Logic5/Formatting8 passed（含init/cleanup及相邻三位置分页），不是最新全量Gate。
UI Task软件DPR1/2各9 passed、各28张新图：桌面真实菜单键盘、Tablet鼠标/Space、只读Phone、
英文/中文/前后/大小写/not-found、Accessible/焦点/Escape、原文档字节及dirty不变；真实矩形揭示。
官方findbar.xml顺序与WriterWindowState底部位置；F3/ShiftF3仅输入框捕获，不覆盖Writer全局
ExpandGlossary/ChangeCase身份。UI首轮错误菜单currentItem与原型全局F3边界证据均保留。
查找按钮仍文本，完整图标/视觉PARTIAL；FindAll/diacritics/Replace disabled，不宣称功能。
证据`.local/literal-find-feature-2026-10-13/api-3/`、`ui-task-review.json`及官方scope来源。
`605ac5a` 随后修复实测390宽度Tab进入被裁剪Previous：只滚动Find自身获得焦点的控件，
Tab/ShiftTab/Accessible focused、CtrlF重新揭示已聚焦且横向滚出视口的query、Escape均通过。
真实第8页匹配/手动回顶后重复同一矩形揭示、原字节/dirty不变，两软件DPR各10专项passed。
DPR2早抓的未完成tiles图仍保留为visual PARTIAL，等待实际pending收敛后新图已查看完整正文；
不把早期截图算完成证据。索引`focus-task-review.json`，当前API/UI只为有界Task VERIFIED。
`bacc0d9` 新真实readonly文档/QML binding回归已先失败再通过：text context失效与恢复时
图片插入一直false，原changed未通知Find；现在只补availability转变通知，旧epoch仍不能启用。
回调转变显式注入且owned helper暂停；恢复后的中文搜索、dirty和源文件字节由真实runtime验证。
`51f830c` 只修测试同步，等待真正native Undo/Redo enabled；原trigger/五ODT/历史断言保留。
完整Formatting33/33、Logic18/18通过，五Find保存ODT再次独立检查，证据`history-1/`。
`6c5518d` 实测pending期间切换MatchCase两方向旧label错误；记录已发送case选项，拒绝旧反馈。
真实readonly query编辑/case on/off及后续当前选项再次搜索，两软件DPR各10专项通过；
长文档/窄屏焦点/相邻鼠标格式仍通过，截图已查看，负面`ui-10`与正面`ui-12/13`分别保留。
当前HIGH checkpoint已实际执行、PARTIAL（上方17/17与DPR2失败）。近期完整接受source仍648，
不继承专项为全量PASS。下一READY为当前导航候选的完整强Gate与已预检物理页导航的typed API；Find图标、
FindAll/Replace仍有差距，优先真实导航而非polish。
当前push/新publisher/CI HOLD/NOT RUN，SaveAs DPR1/2门禁独立HOLD；不自动开放Replace/FindAll/Regex。
原生预检已实际VERIFIED有界：`.local/search-preflight-2026-10-13/verification.json`。
匹配Devf48下九case的实际选区/光标/矩形、casefold/精确大小写、前后/循环/中文/not-found，
原生clean/unsaved/readonly、用户编辑的Undo/Redo历史与五ODT正文通过；搜索前后content.xml
hash完全相同。官方typed参数/JSON转换类型均有pinned25.8.3.2来源，Command=0仅Find。
同一ExecuteSearch的Replace会修改文档，不能统一标ReadOnly；callback中part/highlightAll为字符串，
有真实矩形数据而不是仅凭command receipt。该原生预检之后已有上述本地API/UI Task；Find Feature/Milestone仍PARTIAL，预检和专项不是强Gate。

### Page break/Find重新调度与 Strategic Review — 2026-10-13

新增本地候选能力是原入口手动分页、继续输入、Undo/Redo/保存重开和可见native caret；
全量Gate暴露旧预选失效，未掩盖。前三瓶颈为**Save As可靠初始化、Find/导航、复杂表格/样式**。
分页机器专项通过不等于其HIGH Feature Done；独立Find原生语义已获得新证据，优先于polish。
下一会话必须恢复当前候选及DPR1/2负面证据后继续READY；外部Reviewer不是测试执行器，
Human完整视觉与Image anchor PARKED不阻塞这些工作。源/候选push仍受各自Gate约束。

STATUS: PARKED — 普通图片锚定的当前状态/availability契约。
REASON: 三个实际无参数槽可修改anchor，但145 native回调没有anchor状态；六个官方
anchor getCommandValues均null，pinned UNO payload列表没有相应项。不能用最后请求伪造checked。
ATTEMPTED: release8ca/Devf48 basesh与原popup哈希一致；三个native流程15ODT的anchor、
正文/链接/图片字节与像素/history通过；原no-op与过早回执实验保留并修正；实际callback
availability barrier后仍无状态，再查询六个官方getCommandValues。应用API/UI/readonly NOT RUN。
RESUME WHEN: 受支持的当前anchor/availability接口或匹配Core明确提供callback，可验证guard、
readonly和布局；ToPage/ToFrame在LOK中明确disabled，不擅自开放。完整Image仍PARTIAL。
证据`.local/image-anchor-preflight-2026-10-13/parked-contract.json`；原web.find无匹配的
“处理器缺失”推断已撤回，直接pinned文件找到实现，初始记录与更正均保留。

### Image wrapping v1出口与 Strategic Review — 2026-10-13

新增用户能力是选中嵌入PNG后真实设置六种环绕，撤销重做、立即保存及重开；不是按钮fixture。
六API与四真实UI输入路线、保存ODF/像素/正文/布局和失败保护已闭合普通有界工作流。
当前前三瓶颈为**图片锚定/布局管理、Classic结构/行为、复杂表格/样式管理**。
不让没有native checked值或任意RTL/style fidelity无限阻塞普通v1出口；这些仍PARTIAL。
锚定优先于再修图标/间距，因为已有官方入口、明确三个LOK支持槽和可验证ODF，直接增加布局能力。
READY仍存在，Feature checkpoint不结束自治；外部环绕review/Human视觉不阻塞独立native研究。

### Basic Table v1出口与 Strategic Review — 2026-10-13

用户现在能实际插表、输入中文、在当前格增删行列、删除整表后立即继续正文、撤销及保存重开。
这比继续icon/spacing改善更有产品价值；普通basic有界机器出口成立，不代表完整Table/Writer。
前三瓶颈转为**图片布局管理、Classic结构/行为、复杂表格/样式管理**。选择Image wrap是因为已有
原官方入口、六个无参数实现和可验证ODF；先处理身份/只读，不能仅依据enabled猜安全分发。
新增native跨操作history十ODT已验证；高级表格仍独立Future/PARKED，不阻止图片工作流。

STATUS: PARKED — Qt6.11 fallback Save As 初始选择可靠性。
REASON: sourcebd3 fresh XDG DPR2再现profile.odt；最新诊断PASS不能解释间歇失效。
ATTEMPTED: 官方public/impl/platform源码、当前目录/文件顺序与实际filter/ListView日志；
原始断言全部保留。拒绝延迟/持续写回用户文件名、私有API与全局环境绕行。
RESUME WHEN: 官方修复或public初始化契约，可由确定性实际Qt负/正例证明；没有未经确认的保存。
最新`picker-filter-preflight-2026-10-13/verification.json`：十二行public冷/复用、包含/不含过滤扩展名、
显式Popup.Item与默认模式仍全部正确，不能解释整应用负例，状态PARTIAL。未过滤cached index
是官方源码风险线索，尚不足以宣称完整已证明根因；当前Qt dev文件SHA与6.11.2一致，未发现可用fix。
最新 `save-picker-ready-preflight-2026-10-13/verification.json`：原断言保持，短序列11/11，
完整软件DPR2 64/65；actual Ready后仍profile.odt/正确editor，排除“仅等待模型”解释。
日志显示cached index32在未过滤count149时应用，随后index0 moveReason1切到profile；
filtered Ready count138。只证明该run事件链，不能用猜测的初始化顺序/文件名写回伪修复。
独立timing8行和135文件large8行仍正确，保留反证。没有修改production Qt或全局设置。

STATUS: DONE（有界Task）— 重复Home/End真实视口契约，source938；执行source65当前全量通过。
四个真实writable/readonly场景先失败（Core0个新caret回调、scroll停留手动位置），修复增加
epoch/ticket native key handled receipt；normal/Shift/Ctrl导航一次revealing，不清dirty或伪造context。
晚到receipt的旧epoch/ticket、focus切换及真实wheel取消在owned SIGSTOP/SIGCONT下通过；
相邻Find/分页/鼠标格式保留。最终source与ui-final-5 diff hash严格匹配，软件DPR2 **19/19、30.08s**；
DPR1 final-4 **19/19、26.53s**（最终取消后续快捷键前一行）；相邻Input11/Logic18/Render10为早期范围。
索引 `keyboard-navigation-feature-2026-10-13/self-review.json`；当前完整configure/build/CTest/DPR
已在source65新执行通过，见顶部；不继承9ef/早期专项。无新timer、无修改UNO映射/官方fixture/保存保护。
下一产品READY是已经获得native证据的物理页导航typed API/原Go To Page入口，不重复polish。
原生页导航独立预检 `page-navigation-preflight-2026-10-13/verification.json` 为VERIFIED有界：
Dev/release的init/unotxdoc两文件SHA相同；first/middle/last、readonly、unsaved/history与5 ODT通过。
`getPart()`仍0，不是Writer物理页号；首轮错误假设deadline保留，修正使用actual caret/page rectangles。
纯导航content.xml完全不变、Undo完整body、Redo/reopen仅Z及rsid，损坏导航ODF被拒绝。
这是private native预检，typed应用API/Go To Page UI、bounds/stale epoch/crash仍NOT IMPLEMENTED/NOT RUN。

STATUS: HUMAN / PARKED — Save As替代选择器的production集成选择。
REASON: QtQuick fallback整应用post-Ready错误仍无受支持public修复；切换Widgets/QApplication
涉及依赖、不同GUI测试表面、overwrite/epoch/identity/IME契约，不能仅凭standalone成功接入。
ATTEMPTED: 同Qt6.11.2实际public Widgets fallback预检8/8，cold/reuse、5/150文件目录、
真实directoryLoaded、Unicode editor/selectedFiles一致，实际图已查看；没有接受或保存任何文档。
证据 `.local/widget-picker-preflight-2026-10-13/verification.json`；截图含system sidebar身份，仅本地不发布。
RESUME WHEN: 支持的Quick upstream/public fix，或Human明确接受可审查的Widgets adapter范围后做真实全workflow验证。
nativeGTK/portal仅plugin存在，真实接入/保存/覆盖确认/应用集成NOT RUN；不是SaveAs修复。

### 当前恢复边界与 Remainder Audit — 2026-10-13

Active Milestone仍为Find/navigation，完整Feature/Milestone PARTIAL；AUTONOMOUS_DEVELOPMENT继续ENABLED。
本次真实增加literal Find/跨页与焦点能力、pending选项身份修复、readonly通知及重复原生键盘导航，
不是连续icon/docs polish。source65强执行全绿但既有SaveAs可靠性qualification仍PARKED。
整个授权方向仍有machine-actionable work：最高READY为物理页导航typed API与原Go To Page入口，
已有native2/五ODF/官方来源，可继续验证bounds、旧epoch、helper失败与实际UI。随后考虑复杂表格/样式。
前三产品瓶颈：SaveAs可靠选择/恢复、页导航与Classic结构/行为、复杂表格/样式管理。
FindAll/Replace/完整图标/视觉、Image anchor state与继承font state仍有各自Advanced/PARKED，
Human视觉/物理HiDPI/Vulkan/nativeGTK未验收，不阻断上述独立READY。
本次交接原因是会话/上下文恢复边界，不是Task/Feature完成或自治授权结束；没有后台Agent。
新会话核对Git与本次source65证据后直接继续最高READY，不重做迁移/治理/图标或无变化的全量测试。



### Table row/column Feature checkpoint 与 Strategic Review — 2026-10-13

新增用户能力为真实当前cell之前/之后插入行列；B2多段ODF与keyboard/focus/readonly证据成立。
前三瓶颈仍为表格删除/合并管理、图片管理、Classic结构/行为。下一READY删除三入口有官方无参数
契约与原生preflight；不继续无限图标/间距polish。普通插入v1达到有界机器出口，嵌套/保护/
任意replacement及Human视觉独立保留；不是完整Table里程碑DONE。

### Table checkpoint 与 Strategic Review — 2026-10-13

本批次新增的是可插入/输入/撤销/保存重开的真实表格，而非假按钮。六个关联 Task 分别
闭合 typed API、stale native context 防护、Classic UI、有效参数提交、真实 Fcitx 和诊断。
普通插入 v1 已有机器 closure candidate；完整 Table/Classic/Writer PARTIAL。当前前三瓶颈为
**表格结构管理、图片管理、Classic 结构/行为**。行/列前后插入原生预检14份ODT的
格数、A1/B1、history/readonly与原段落/链接已通过；匹配headers的后续状态探针实际观察正文disabled、表格enabled，current-cell/应用双层fence仍需闭合。
证据 `.local/table-structure-preflight-2026-10-13/verification.json`。下一 READY 沿真实契约扩展，
不继续无尽 polish，也不凭原生 enabled 或官方 XML 猜测参数。

STATUS: PARKED — 自动 table paragraph 恢复。
REASON: pinned Core 的 Undo/Redo 后 cell导航可让官方 focused paragraph 保持旧 B1。
ATTEMPTED: callback67刷新、重新读取官方 API、accessibility reattach；不能安全自动恢复。
真实用户 selection callback64 与输入能恢复正确内容；没有借隐藏 selection 修改用户状态。
RESUME WHEN: 官方受支持的准确 cell/paragraph 查询或有界 Core 修复，可通过 A1/B1/IME/history ODF。

STATUS: PARKED — 证明导航 Tab 未修改并解除 unknown。
REASON: U+0009 同时用于正文制表符/单元格导航/末格加行，现有证据不足以统一归为 Navigation。
ATTEMPTED: 真实 Tab/ShiftTab、dirty/save、native cells与 ODF；保守 unknown/保存保护继续保留。
RESUME WHEN: 覆盖上述路径与 save-generation 的明确 native unchanged 证据。

### Image Feature Gate 与 Strategic Review — 2026-10-13

新增用户能力是从本地受控 PNG 真正嵌入文档、撤销重做、保存离线重开和继续打字；API435aee6、
UI8d8a46d 的上方 exact-source HIGH Gate 验证真实 native/文档像素与 ODF 内容。官方原数据只改
两处已有 Registry 映射，800条来源/顺序/hash不变；PNG预算、禁用 replacement 边界公开。
普通 PNG v1 的必需工作流已闭合；更多格式、尺寸/anchor/wrap/保护上下文作为 Advanced，不让
理论完整图片管理无限阻塞更高价值工作。前三产品瓶颈是 **表格真实工作流、图片管理、Classic
结构/行为**；此次主动切换 Table，不继续 chooser/icon 微调循环。

Table 原生预检 VERIFIED 有界：`.local/table-insertion-preflight-2026-10-13/verification.json`，
source8d、同 runtime；官方 Writer SDI 定义 Columns/Rows 为 UInt16，JSON type `unsigned short`、
TableName 为 string。release/Dev 对应处理切片相同，不宣称完整 binary 等价。2×2实际 cell
输入A1中文/B1、Undo/Redo、七份ODT/重开及只读原字节由独立 oracle 验证。
**InsertTable 原生 Void result success=false / wasModified=false 仍确实修改文档**，只以
native ModifiedStatus/ODF作修改证据，不能借 false 清 dirty。官方有选区时会 DelRight；零/缺少
尺寸会开启原生 dialog，下一 API 必须拒绝。无 native enabled subscription，不伪造状态。
该原生预检时应用 API/UI **NOT IMPLEMENTED**；当前有界 API/UI Gate 见上方，预检本身不能代替 Feature。

Save As 自动预选 **PARKED**：REASON：Qt6.11.2 cached fileList 的未过滤index与实际过滤
Delegate 序列不同；界面seeded filename不证明实际 selected URL。ATTEMPTED：真实模型Ready/
count/render、实际delegate对照、官方Qt源码、关闭前一popup（无效尝试已撤回）。实际用户显式
编辑filename再Tab并检查最终URL/旧文件字节的原覆盖回归通过；不宣称自动预选已修复。
RESUME WHEN：有受支持的Qt修复或可有界实现的public chooser路径，并覆盖混合文件/过滤场景。

### PDF Feature Gate 与 Strategic Review — 2026-10-13

新增真实能力为默认 PDF 导出，独立 request/epoch/receipt 保留 editable identity 和 dirty；
Save/Save As pending 不交错确认，正文晚编辑继续被原保存 generation 保护。真实输入、取消、
覆盖 No、readonly copy、输出失败/超时/crash、关闭保护与恢复通过上方 exact-source HIGH Gate。
source9dc → a44 → 510 → 516 → d2b → 70 → 0d 各提交保留范围；70 的尝试未解决 DPR2，
0d 移除无效 TapHandler，不重写历史。模板首个 PDF filename 空白、system/toolkit 语言混合为
已观察低优先 READY；窄屏/native GTK/高级过滤与任意 fidelity 保留未验收边界。
战略复盘：保存/输出普通 v1 已可验证闭合，退出继续微调 chooser 的循环；前三产品瓶颈为
**图片嵌入、表格真实工作流、完整 Classic 结构/行为**。不让外部/Human 高级边界阻塞独立产品工作。

历史 Image native preflight（实现前）：`.local/image-insertion-preflight-2026-10-12/verification.json`，官方
25.8.3.2 `InsertGraphicDlg` / `svx.sdi` 核实 FileName:string local URL 与 AsLink:boolean false；
两个 release/Dev 源码切片相同不代表完整 binary 等价。run5/6 真实 PNG / Undo / Redo / ODT
保存重开 / readonly 拒绝；run6 原 PNG 被移出原路径后仍重开并渲染，嵌入图逐像素、原文本
精确，源只读字节不变。run7 观察到无文本选择的 native start/end 为 -1/-1；图片选择为
GRAPHIC_SELECTION 非 EMPTY，Undo/正文恢复为 EMPTY。**当时应用 API/UI NOT IMPLEMENTED**；当前真实 PNG 工作流见上方 Image Gate。
首轮探针 teardown crash、Undo false 误判与只读 string true 的错误断言保留；native preflight
不是 app/helper 崩溃或 Feature 完成证明。下一 READY 先阻止图片选中时误替换和旧 context dispatch。

### Save As Feature Gate 与重新调度 — 2026-10-12

已新增 `file.saveAs` 的官方 File 菜单映射、palette 和 Ctrl+Shift+S，原 Standard 默认隐藏项
及所有官方原始次序/来源/启用和图标身份保留。Qt public FileDialog 按当前格式新建、明确
parentWindow、先 folder 后 filename，默认覆盖确认保留。DOCX 选择需确认非标准格式风险，
取消不 dispatch；改用 ODT 重新挑目标并获得独立覆盖选择。会话 API 拒绝 empty/nonlocal/
格式后缀不匹配/stale epoch，已有 request/edit-generation/readonly alias 保护保留。
真实 DOCX/ODT 往返的每个受控字符/run 由 ZIP/XML 独立检查；不是通用 fidelity 验收。
生产及持久回归提交 `55b43e3 → 07b937d → fed8ff9 → 9795bc5 → 83ae12d`；上方 source
是最后实际编译应用/测试身份，后续覆盖台账与交接文档不是新 GUI 运行。

Feature self-review：普通文件选择、确认、失败/取消、身份、继续编辑、保存重开与只读副本
出口有机器证据；高级格式/复杂布局转换及原版 VCL 对话框像素等价为 Advanced/Human。
新二审 NOT RUN，不沿用历史 Reviewer PASS。没有把 Task 数/测试数相加成完整 Writer。
Strategic Review：本轮新增了用户实际另存 ODT/DOCX 的能力，退出继续深挖普通格式的循环。
前三瓶颈调整为 **PDF 独立导出、图片插入、表格真实工作流**；高级格式与完整 Classic 仍
各自保留边界，不成为这些独立 READY 的全局阻塞。

上方 PDF native preflight 之后已接入真实应用和 exact-source Gate；该历史预检仍留
`.local/pdf-export-preflight-2026-10-12/`。失败的 post-runLoop teardown 与普通 pdftotext 跨字体
run 顺序断言保留，后续 live-loop lifetime/layout-aware 独立文本与页面证据不抹掉负面结果。
Reviewer/物理设备/Human 完整视觉的 PARKED：REASON 为相应完整验收/设备未执行；ATTEMPTED
为限定截图与软件 DPR/私有 Wayland 回归；RESUME WHEN 为设备/产品审查可用。只阻塞相关 claim。

### Validation budget 与 Formatting v1 出口 — 2026-10-12

本轮验证策略改为 [TASK / FEATURE / HIGH-RISK](AUTONOMY.md#validation-budgettask--feature--milestone)：
普通 Task 函数级/邻近回归后本地提交；相关 Feature checkpoint 再完整相关 suite、代表 evidence、
FF push/CI；save/runtime/profile/IME/shared state/共享视觉等仍走重验证。只读
`validation-plan.py` 的六类真实历史回放通过，未知依赖保守升级；不是测试执行器或完成裁判。
基础设施提交 `c889523` 只改工具/规则/静态 CI，当时完整应用回归 **NOT RUN**；实际函数
实验 native 三个 function 23.48s、QML 一个 7.69s/4 PNG，增量 build 0.27s。该提交 hosted
[CI 已成功](https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/38215131837)。失败/六类回放：
`.local/validation-budget-2026-10-12/`。随后已恢复产品自治，而非停在工具交付。

**Formatting v1 closure candidate: VERIFIED 有界机器证据，完整 Milestone 仍 PARTIAL**。
普通文本出口 self-review 与本次完整回归对应如下；candidate 不代表全文/高级格式/发行完成。

| v1 能力 | 本次实际证据与边界 |
| --- | --- |
| 字体/字号、普通 Latin/CJK mixed | `mixedScriptFontWorkflow` + `classicMixedScriptFontSelectors`：真实 Latin12→Asian20/24→Latin12、选中“中”、导航不 dirty；family/size mixed、Undo/Redo、四保存/重开/只读，已有独立七保存逐字符 family Undo preflight 保留 |
| Bold/Italic/Underline | `clearDirectFormattingWorkflow` + 对应 QML：组合 BIU 及 font/strike/align/list/line 状态，四阶段 ODT 精确 bold/italic/underline，applied 副本重开 native checked；超链接命名样式下划线保留，错误 italic/underline 故障样本均被拒绝 |
| Strikeout、Super/Sub、Clear Direct Formatting | 同名 native/QML 工作流与独立 ODT：互斥/off/mixed/current-word、Undo/Redo/保存/重开；no-op dirty 保守保护仍在，不手动清 dirty |
| 现有段落样式、四种对齐、默认列表/层级、基本行距/段落间距 | native/Registry 同名完整 suite + 对应 Classic QML/保存/reopen；“基本”限既有已核实参数/默认行为，不包括通用管理对话框 |
| Undo/Redo、dirty、save/reopen、readonly、mouse/keyboard/Accessible | 上述工作流与 formattingCrashAndRestart/saveThenFormatAgain、Foundation/Writer/input/accessibility/DesignSafety 均在本次完整 CTest 内通过；不扩展为全文读屏或所有文档上下文 |

Advanced/PARKED 不无限阻塞 v1：继承样式初始 font callback 特例、glyph fallback 深验、CTL/RTL、
保护区、普通段落 indent Core anomaly、StyleUpdateByExample、任意间距/高级列表、table-cell。
只延期高级上下文；若发现影响普通文本或数据损坏，立即返回 v1 阻塞项并升级。缺 callback
仍 unavailable，不伪造值；原生 no-op unknown-dirty 仍保守提醒。当前未发现新的未隔离普通文本
数据损坏。Human 完整 Classic 视觉/正式发行与新外部 Feature 二审仍未完成。

本次 Task `7845e4d` 函数级 native/UI **23.02s + 9.79s，4 PNG** 后本地提交；Task `d3820ec`
修改共享 ODF checker，升级相关完整 formatting suite **23 passed / 186.58s**，UI 三 function
**5 passed（含 init/cleanup）/22.31s/10 PNG**，46 保存 ODT。随后 v1 closure 才运行顶部完整
Milestone Gate；不是每 Task 重跑 634 图。Task/Feature 精确 identity 见 `.local/formatting-cursor-task-2026-10-12/`
与 `.local/formatting-v1-checkpoint-2026-10-12/final/`，较早 binary/build 重叠的 exploratory 结果
保留但未用于验收。近期两个持久回归 Task DONE；没有新增 production 功能或改变 Registry。

Strategic Review：本轮主要增加可信用户工作流证据和降低普通 Task 固定验证成本；高级字体状态
继续 PARKED，不再无限串为普通 v1 出口依赖。最大的三个产品缺口是另存/格式选择入口与
转换/所有权边界、PDF 独立导出契约、图片/表格真实插入。据此首先选择 **Save As /
ODT-DOCX format selection 的受控 backend preflight**：现有 DocumentSession.save(url) 已接受两种
后缀且 worker 使用 TakeOwnership，但 UI 只有 Save；需要实际 DOCX 保存/重开身份、重复保存、
dirty/失败/只读另存与目标保护证据后才能接 UI。PDF 不应复用会改变当前文档身份的保存路径。
已实际执行该预检：`.local/save-as-preflight-2026-10-12/`。原错误 fixture 路径、长 XDG socket
启动失败与只读符号链接绕过分别保留；后者保存 success=true 且原文件哈希变化，是实际缺陷。
`6eaa2a1` 改用 filesystem equivalent 判断原路径/.. /symlink/hardlink，其他查验错误 fail closed，
不存在的新目标仍允许。Foundation 新持久测试与原保存保护专项 4 passed/9.20s，随后完整
HIGH-RISK Gate 14/14；同一探针修复后 alias rejected + 原字节不变，DOCX uppercase/Unicode/
保存期间编辑/重复保存/重开/ODT 往返/只读新副本与独立四文件 ZIP/XML 检查通过。
这是 backend preflight，复杂格式 fidelity / Save As UI / cancellation / overwrite confirmation
**NOT RUN**。空 URL 表示 Save 当前文档，UI Cancel 必须不调用 save；只读另存副本仍保留
LoadReadonly，不能宣布已经变为可编辑文档。下一 READY 为 **持久 DOCX 转换/身份失败路径回归，
再接 Classic Save As / 格式 selector**；不得跳过独立属性检查、取消与覆盖确认。

隔离 harness 的 DBus auto-activation 竞争与 portal mount 清理失败亦保留：当前完整回归实际
owner 为专用进程，后续 wrapper 更新仅本次私有 bus 的 activation environment（不用 --systemd），
NameHasOwner 不提前激活、核对 owner PID，5 Qt passed / wrapper exit0。portal mount 在 bus 退出
后消失再移除自身 runtime，原 exit1 没有抹除。证据：当前 checkpoint 的 activation-proof/
activation-proof-final/；旧 harness 没有 owner 记录时不外推环境隔离保证。

当前执行预算进入交接边界：已完成基础设施并返回产品自治，额外闭合两个持久格式回归和一项
真实数据安全缺陷；仍有上述 machine-actionable READY。恢复后继续 Save As，不将 Task Done
当作全局无任务，也不声称会话退出后有后台进程。该工作不依赖 Human Classic 视觉决定。


清除直接格式的有界用户工作流已 **DONE**：source `dbe0352` 的完整回归与两 DPR
实际 UI 通过，七份新保存 ODT 独立检查组合属性/光标词范围/Undo/Redo/保存重开。
Core 原生 no-op dirty 不被手工消除；之前失败保留在 `.local/core-formatting-2026-10-12/reset/`。
完整 Feature 的表格/保护/RTL 仍 NOT RUN，Milestone 不升级。

删除线的有界用户切片已 **DONE**：source `c0d871e` 的完整回归与两 DPR 通过，
原有用例未删减。八份新 ODT、正常/开启/Undo/重开/只读五图已核对并精选发布：
[manifest](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/c0d871e7471caf542484b6d3d18238c24d76a865/manifest.json)。
原错误 Redo ODF oracle、首帧前空白截图和过早抓取 inherited mixed 字号均保留。
原生对照证实延后 FontHeight=0 会到达，未配对 key-up 不改变结果；测试等待真实
mixed callback 与首帧，不用固定字号/假 selection value。独立验证器的错误线型/类型
fault ODT 被拒绝；96 Classic fixture 组合与上轮逐像素相同。新实现二审 NOT RUN。

上标/下标的有界用户切片已 **DONE**：source `3e62679` 的完整回归与两 DPR 通过；
原官方 Formatting/menu 入口已连接，原始资源、顺序、可见性与身份不变。九份新增 native
ODT 独立检查互斥/off/Clear、mixed/collapsed、Undo/Redo 与原文/命名样式/fr-FR/link。
两 DPR 的 96 Classic fixture 组合各与 sourcec0 逐像素相同；五张实际正文图已精选发布：
[manifest](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/3e62679eb37824baaaa5fbdeb4ead5b3b2e44721/manifest.json)。
既有 publisher prepare 的报告/PNG/身份/大小检查通过，完整 CLI dry-run NOT RUN。
原错误的 Classic 中文标签 oracle 保留；正式 Classic 仍使用官方 English reference，
完整本地化 PARTIAL。手动位置/比例、保护/RTL/复杂脚本与新实现外部二审 NOT RUN。

邻近回归证据在 `final-escapement/`：negative-1 的 exit143 原因未确定；negative-2/3
共享桌面失焦、英文 X / 保存等待 / 窄窗口污染；negative-4 的 XDG profile 绕过和
原生候选“时节”。修复实际同步/profile 判定，并在隔离 Wayland 验证真实候选身份；
四次原完整失败、临时 trace 与后来的 PASS 分别保留，不声明共享桌面无限稳定。

中英混排的持久 family-apply / size 用户切片已 **DONE 有界**：source50 的原生 mixed
0/empty、既有 FamilyName/Height 参数、size Undo/Redo、confirmed dirty、四阶段 ODT、
真实 Classic selector/Accessible、保存重开和 readonly 通过。正文、命名样式、Western/Asian
属性、fr-FR/link 由同一独立 ODF 检查器验证；错误 Asian 字号与丢失语言故障被拒绝。
四图已精选发布：[manifest](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/50c99e3cd4aa79de4101ba75f0e670f8bf9c50d9/manifest.json)。
两 DPR 的 96 Classic fixture 组合各与 source3e 逐像素相同，产品源码未变。
独立探针错用 FontName 的 success=true/no native modification/dirty-unknown 和缺 helper
启动失败仍保留；正确 Registry 参数未改，未用目录伪造当前 selection value。

此前 CJK family Undo/Redo 与脚本光标的预检已在 `7845e4d` 中持久化 native/QML，
不再作为未执行 READY。独立七保存与错误 FontName 参数负面证据仍保留于
`.local/core-formatting-2026-10-12/font-scripts/`；glyph fallback/CTL/保护与继承字体 bootstrap
未升级。最新完整验证 source/记录在顶部；恢复后继续独立 PDF export request，不重复已闭合普通 Save As/格式预检或工具/图标任务。

会话资源交接：整个授权方向仍有 PDF export、图片/表格等独立 machine-actionable READY。资源边界时保存
提交/完整证据与正常 FF/CI 检查点，恢复先核对 Git 和本节；AUTONOMOUS_DEVELOPMENT 保持
ENABLED，不声称退出后自动运行，也不把本次候选验收扩大成完整 Writer/Milestone DONE。

策略复盘：本轮新增清除格式、删除线和上标/下标的有界用户能力，并修复相邻数据隔离/
测试同步问题。字符格式连续三个切片后重新回到高 aging 的字体/CJK 状态契约，避免
容易任务偏差，没有转回图标/间距/治理循环。
前三产品瓶颈仍是原生初始字体状态、样式管理/任意段落格式、完整 Classic/平台验收。
对官方 getCommandValues 的 Writer/lokhelper 扩展检查再次确认没有通用 FontHeight 或
StyleUpdateByExample state 查询；源码证据在 `.local/core-formatting-2026-10-12/state-research/`。
未用目录替代 selection state，也未采用隐藏光标移动。

普通段落缩进 **PARKED**：两次实际 native 边界实验在第 16 次增加后仍报告 enabled，
保存左边距 14.1752in，caret 横坐标被页面宽度夹住；官方 IsMoveLeftMargin 读取
RES_LR_SPACE，而实际 MoveLeftMargin 操作 RES_MARGIN_TEXTLEFT。未用 Qt 视口猜上限。
安全替代已实现：同一官方身份仅开放列表层级，并明确 Tooltip/Accessible 限定。
RESUME WHEN：可靠普通段落 native 边界契约/匹配 Core 修复经回归证实。原候选 patch、
两次边界日志和来源哈希留 `.local/core-formatting-2026-10-12/indent/plain-candidate.json`。

StyleUpdateByExample **PARKED / PARTIAL**：官方 argument-free 处理路径和受控共享样式
已核对；实际选中第一段后更新 LMBodyA，第二段与保存重开均为 18.5pt，正文保留。
折叠光标只改变输入格式的首轮没有更新样式，负面证据保留。native availability 未订阅/未观察，
原预检一次 Undo 后 callback 仍为 18.5，不能声称完整撤销契约。新增 run-3 的四份实际
ODT 独立证明 LMBodyA 定义 direct/update/undo/redo 为 12/18.5/12/18.5pt，正文不变；
该 run 没有完整原生 callback/reopen 结果，不扩张为完整工作流 PASS。
RESUME WHEN：可靠 availability 与新鲜 state/reopen/界面契约闭合。新保存检查：
`.local/core-formatting-2026-10-12/style-update/run-3/odf-check.json`；历史预检索引：
`.local/core-formatting-2026-10-12/style-update/preflight.json`。UI 入口继续 disabled。

Font initial-state bootstrap **PARKED**：named inherited-style 受控文档打开时，helper 原始
trace 未发出 FontHeight/CharFontName，直到真实光标移动；目录不等于当前属性。
已核对 registerCallback / initializeForRendering、官方 doc_iniUnoCommands、getCommandValues
目录语义与 same-view setView 早返回；不隐藏移动光标、不猜当前字体。
额外核对公开 postWindow 只有 close/paste；受控 `.uno:Activate` 返回 success=true，
但仍无初始 font callbacks，不作为 bootstrap。未知命令的保守 dirty 也未改成静默清除。
RESUME WHEN：找到受支持且不改变选区的原生状态查询/刷新契约。精确日志在
`.local/core-formatting-2026-10-12/initial-state-trace/native-stderr-enabled.txt`。

本轮后续已闭合原生字体目录和现有段落样式切片；实际 QML 又发现并修复目录自动选择第一项、
未编辑 Tab focus-out 误发命令、不可用时 popup 不关闭的问题。异步 selection barrier 的
暂时样式值与真正稳定代表值也已分开，原始负面记录保留。Feature review 有界通过，
整体 Milestone 仍 PARTIAL；战略复盘继续推进列表/段落用户能力，不转回图标/间距。
默认列表工作流现已闭合有界切片，QML 实际 numbered/bullet 正文与 ODT 结构都已复核；
专项命令名笔误和错误的 Accessible 标签预期单独保留，已改为官方 Ordered/Unordered List 的精确断言，
没有降低产品标准。最新完整回归与两 DPR 覆盖原有全部用例。最大瓶颈：原生初始状态完整性、
任意段落间距/样式管理、Classic 结构/复杂上下文与平台验收。
行距切片已实现并完成当前源码两 DPR / 全回归；首次测试查找尚未挂入可视树的 Popup、
随后委托异步创建 race，以及外部 XML 检查错误回忆原文的预期均保留，修正为实际控件就绪
和与原始受控 fixture 的精确正文比较，未降低断言。Task DONE 后继续本 Milestone；Reviewer/Human 门禁只阻塞相应 claim。
段落间距切片随后闭合：两个按钮本来位于溢出区域，真实水平输入后必须等待 Flickable
停止移动再检查几何并点击；早期越界/未稳定点击失败保留。全回归包含全部原用例，四个
保存文件另以精确原文/序列化间距复核。自主复盘：已增加字体、样式选择、列表、行距与
段落间距能力，未转回视觉小项；前三瓶颈为初始 native state、样式管理/任意段落格式、
Classic/平台完整验收。当前未闭合 Milestone，不把这些切片合计成完整 Writer。

列表层级随后闭合：两个原始按钮只开放真实列表上下文，最大 native level 9 / 显示层级 10
及保存重开已测。初次 source dc60007 全回归 12/14 的负面证据在 final-list-indent 保留；
修复的是新增测试对只读 checked 的错误期待与误放在 mixed-font 的 crash 断言，
未删除原断言或放宽标准。最新 source0a8 完整回归和两 DPR 全部通过；三个保存 ODT
独立确认两段的 2/2、2/2、10/10 深度与原文，readonly/nested PNG 已查看。
五张精选图经现有 publisher prepare / 全报告 / PNG 检查发布；CLI dry-run NOT RUN。
[列表层级 manifest](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/0a8c3b34f7b6b56f28184c92b66b531e5ce746a9/manifest.json)。
自主重新排序：下一 READY 为 paragraph alignment，普通缩进/样式更新/初始 font
各自 PARKED；固定 Reviewer 的历史 PARKED 已在本次解除；本 Milestone 仍 PARTIAL，不因局部 Task DONE 停止。

段落对齐随后闭合：sourceac40e6e 全回归 14/14，formatting 18，29/298 各 DPR；
四份 ODT 与两端对齐 PNG 已另行检查。新增 Justify 与既有三命令统一 native state/lifecycle
门禁，原快捷键保留并新增官方 Ctrl+J，stress 精确总数相应从 3014 到 3015。
[五图 manifest](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/ac40e6e5d017d8f58c6645e04a452596faf44d56/manifest.json)。
Task DONE 后已重排并执行 ResetAttributes native 预检，没有把完整 Milestone 升级；
清除格式的 readonly/language/link native 预检随后通过，UI/failure lifecycle 仍 READY，
固定 Reviewer/Human 门禁不阻塞它。

此前 sourceac 持续会话在资源/上下文恢复边界收尾：所有应用改动已提交并逐里程碑全回归，
正常 FF 推送 main 与精选证据；当前 sourceac 无额外应用 diff。清除格式只到原生预检，
整个授权方向仍有 machine-actionable READY 工作，未宣称 Feature/Milestone DONE 或全局无任务。
下次从 main/STATE/严格恢复检查继续该最高 READY，而不是重复迁移/图标/治理。
AUTONOMOUS_DEVELOPMENT 授权继续有效；本会话退出后没有运行中的后台开发服务。

## 下一项与人工边界

最新有界实验：`.local/chrome-image-review-2026-10-11/`。开始 checkout `2d43d17`，
应用 source848 未变；本轮只有图片通信/证据及两份文档更新，应用回归 NOT RUN。
两个受控附件测试和一次四图审查后停止；实际消息/回复各三份，重载后七 PNG /
一 JSON 仍存在。本次没有历史 file URL 门禁，开关内部状态与旧失败根因仍 unknown。
首个 chooser 触发超时及等待 selector deadline 保留，没有修改权限或绕过控制。
模型给图标局部 PASS / 当前忠实度 REVISE / 功能与缩放 HOLD；额外强调的横向
滚动条和样式 fixture 文字已核对，主要重复已有差距，不计为新的功能 Bug。
该图片实验未启动修复、后台对话或远端写入；当时的候选是同条件官方工具栏溢出/几何采证。

优先闭合清除直接格式与样式/字体工作流；普通段落缩进只暂停受影响路径，不阻塞其他 READY 格式能力。
不以 catalogue 伪造当前 selection value。
官方六状态可调查 UITest 的隔离运行/图像能力，未经校准不修改底板。
完整菜单、标尺、状态栏、Sidebar/Navigator、原型开发 chrome 仍有差距。
[唯一命令覆盖](../ui/command-coverage.csv) 保持功能事实来源，fixture 不计真功能。

Qt 主线决定已完成；仍需 Human 决定完整 Classic 视觉基线和重大产品取舍。
全文无障碍、高级 IME、平台实机、物理高 DPI/Vulkan 与 clean Core CI /
发行依赖法律条件继续保留。正常已授权开发分支同步不再逐提交请示。
会话资源结束保存提交/身份/证据后停止；没有退出后持续运行的后台服务。


2026-10-12 清除格式当前检查点：source `dbe0352`，本地 full evidence 与每张 PNG 哈希
见最新 verification.json。现有 publisher prepare 校验两份完整报告、PNG/尺寸/大小后，
[五图 manifest](https://github.com/Axiaobo7788/libreoffice_modern/blob/ui-previews/dbe0352d8f9afcff2ef850c9251b69fd9c33bb19/manifest.json)
独立发布；CLI dry-run NOT RUN，不把复用 prepare 叫成完整 CLI 执行。
当前 main 的远端推送与 hosted CI 按对应 HEAD 单独核对；软件 DPR 不等于实机验收。
Task DONE 后已执行下一 Strikeout native 预检，持续自治仍 ENABLED。
