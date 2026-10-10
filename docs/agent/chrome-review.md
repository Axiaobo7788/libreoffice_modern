# Chrome / ChatGPT 独立审查实验

日期：2026-10-10。**当前 Chrome 连接 VERIFIED；审查实验 BLOCKED（已有草稿）**。
早先的无 Chrome provider 结果保留在下方历史记录；它已不代表当前连接状态。
截至本次续试，未发送审查、未上传附件、未读取实验答复；独立审查增益 **NOT RUN**。
Git 治理和恢复工作不依赖本实验成功。

## 早先实际能力探测（历史失败）

| 探测/操作 | 实际结果 |
| --- | --- |
| OS / 桌面 | VERIFIED：Manjaro Linux x86_64、KDE/KWin、Wayland，DISPLAY/XWayland 可用 |
| Chrome | VERIFIED：现有 `/opt/google/chrome/chrome` 进程运行，版本参数 153.0.8010.47；没有启动/关闭用户浏览器 |
| 受支持浏览器 inventory | VERIFIED：`cua.getState()` 只返回 MCP Apps 与 Codex In-app Browser，两者无 tab；native apps 控制在本会话禁用 |
| Chrome GUI 连接 | BLOCKED：实际调用 `cua.createBrowserTab("chrome", "https://chatgpt.com/", {sessionName:"🔎 Classic review"})` 返回 `Browser is not available: chrome` |
| 用户已有 ChatGPT 登录是否可用 | NOT RUN：无法接入 Chrome；未读取 cookies、profile、密码或其他私人对话，不能判断用户登录状态 |
| GUI 新建对话/发送文本及图片/读取实际答复 | NOT RUN，未创建网页版测试对话，未发送任何仓库资料 |
| 一次澄清/反驳与模型修订 | NOT RUN，无网页答复可比较 |
| 长期通信接口 | NOT RUN；本轮不安装服务、修改全局桌面/浏览器安全配置或建立无限对话 |

本地必要证据：`.local/agent-governance-2026-10-10/browser-capability.json`。
工具调用本身为失败证据；这不是网络报错、登录失败或 ChatGPT 拒绝审查的证明。
内嵌浏览器与当前 Chrome 会话是不同控制面，不能用前者代替后者并声称复用了登录。

可行恢复方式：由用户配置本环境受支持的 Chrome 浏览器连接；恢复时先重新列出
providers，确认 Chrome 可见，再创建独立 ChatGPT 测试 tab 并检查实际页面。
本轮没有验证具体连接安装方式或版本，不建议凭猜测开启 remote-debugging 或复制
浏览器 profile。若出现登录/验证/权限/服务门禁，按真实结果停止对应实验。

## 当前有限实验续试

用户安装/启用扩展后的能力复测 **VERIFIED**：Chrome provider `3`（extension），
实际 Example Domain → IANA 导航、标题读取和 PNG 捕获成功；ChatGPT 已登录界面可读。
证据在 ignored `.local/chrome-capability-recheck-2026-10-10/result.json`。
本次续试复用同一 provider，没有重复普通网页接入测试。

先封存 Codex 内部审查，然后准备中性目标/边界/来源/历史测试摘录，三张受控原始
PNG 和 64 SVG 的官方来源清单；内部审查保持未发送。截图与封存文件哈希核对通过。

真实页面检查发现首页草稿“同”会带入项目的新聊天输入框。再次创建专用标签页，
点击明确的“新聊天”按钮后，该草稿仍在；没有输入、替换、清空或发送。已有待续
标签页被用户转为重要对话后未被修改，续试使用另一个专用标签页。
当前阻碍来自用户明确要求保留既有草稿；需用户先处理草稿或明确允许替换该测试
草稿。未将重复任务请求解释为覆盖草稿授权。

| 专项 | 当前证据结论 |
| --- | --- |
| 同一 Chrome provider 的真实网页读取 | VERIFIED |
| 独立新聊天入口/按钮操作 | VERIFIED；没有取得可安全使用的空白输入框 |
| 草稿保护 | VERIFIED：原内容保持，未发送 |
| 记忆问题发送 / 实际实验答复读取 | NOT RUN |
| 截图与 JSON 附件送达 | NOT RUN |
| 独立评审 / 一次争议协商 / 实际增益 | NOT RUN |

恢复记录：ignored `.local/chatgpt-review-2026-10-10/communication-status.json`；
封存自评、原始附件哈希、记忆问题和中性证据包在同目录。草稿处理后先发记忆问题，
再发证据；只允许一次争议澄清。不得据成功浏览器连接推定长期通信机制成熟。

本次仅验证治理更新：31 Markdown/99 本地引用、64 SVG 和历史图片身份检查
通过；ROADMAP 经 Mermaid 12.1.0 实际解析通过。首次解析因 ignored 依赖目录缺失
失败，恢复文档指定的本地依赖后通过；一次 clip 截图超时，后续标准截图接口成功。
负面证据保留在 `negative-evidence-retry.json`。没有重跑应用构建/CTest/Writer 回归。

## 已准备的最小审查包（未发送）

目标：Qt/QML 尽可能忠实复刻官方 Writer 25.8.3.2 Classic，而非提前现代化。
保留既有 Qt Quick/C++/LOKit 架构；未实现功能 disabled；本次只评审 Standard
工具栏的原始图标替换，不能把图标数量当 Writer 完成率。

验收资料来自 [parity](../ui/classic-parity.md) 与
[图标试验](../ui/classic-iteration-01.md)：32 既有位置不变、原始 Colibre small
light/dark SVG 共 64 个与 pinned 官方资源字节一致；菜单/工具栏顺序、真实命令
路径与正文保护保留。工具栏底板/状态/密度、Formatting、额外开发 chrome、
标尺/状态栏/侧栏和完整功能仍有缺口。Human 视觉接受仍未取得。

图片限以下受控证据（实际在本轮重新查看 comparison 和 after PNG，并核对哈希）：

- `.local/classic-iteration-01/official-toolbars.png`：运行的 LibreOfficeDev 25.8.3.2.0
  GTK3/X11；f48 与正式发布 tag 8ca revision 不同，UI XML 和图标与正式 tag 一致。
  正式发行二进制全部视觉/行为验收 NOT RUN，官方 UI scale 未测量。
- 同目录 `toolbar-comparison.png`：官方 / Qt before / Qt after 裁图，注明上述边界。
- 同目录 `after/writer-live.png`：真正 LOK Writer，仓库生成八页 ODT，无个人内容；
  source=`ee77a3c`，Qt offscreen DPR 1，1280×800。

必要历史测试：实现版本完整 CTest 13/13（165.81s），Design Lab 8/8，DPR 1/2
各 219 PNG；其他 DPR 为软件验证。本轮只复核历史日志，未重跑应用。
不发送无关源码、访问令牌、用户名/私人路径、完整原始日志或私人聊天记录。
受支持浏览器恢复后，先检查附件实际可见再请求评审，不能把 GitHub 私有 URL
默认当成模型已能读取的图片。

请求正文使用用户指定内容：

> 你是 LibreOffice Modern 项目的独立产品评审者。
>
> 请结合你能够可靠回忆的用户长期产品目标，以及本次提供的原始需求和实际证据进行评审。
>
> 请区分：
>
> 1. 当前任务是否局部完成；
> 2. 它是否真正改善了最终产品；
> 3. 距离完整 Classic UI 还有哪些实质差距；
> 4. 最值得下一轮修复的具体问题；
> 5. 哪些判断缺少证据、必须保留为不确定。
>
> 不要直接采信 Codex 的完成报告。
>
> 请最多提出三个有证据的高价值改进意见，并标记 PASS、REVISE 或 HOLD。
>
> 如果无法确认历史偏好，应明确说明，不要凭空补全记忆。

## 效果与自动化边界

ChatGPT 是否提供高价值意见、区分局部/整体、出现记忆错误/自我附和/证据不足：
全部 **NOT RUN**，无实验答复，不能替模型作答。相较单 Codex 的实际增益也未验证。
潜在价值仅是假设：独立查看同一证据、挑战完成判断、暴露证据缺口；需真实实验。

已适合自动化的是本机证据准备、SHA/manifest 校验、最小资料 allowlist 和恢复检查。
浏览器连接、已有登录、文本发送、图像上传/可见性、答复完成判定、引用解析和返工
意见质量仍需逐项实测。任何外部模型判断须经事实核对；人工产品/合并授权仍独立。
早先实验到连接失败处结束；当前续试停在草稿保护门禁，没有后台重试或长期机器人。
