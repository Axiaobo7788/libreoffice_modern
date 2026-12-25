# Architecture Lab：构建、运行与边界

这是 Architecture Validation 与 Foundation v1 共用的可运行实验，不是正式 Writer 重写。
`main` 是正式 Qt/QML/C++/LibreOfficeKit 开发主线。Flutter 原型、旧 C wrapper 和独立旧 checkout 的十文件修改均保存在正式 `archive/flutter-prototype` / `56e05c2`；旧 checkout 保持不变，归档不合入 Qt。`ui-previews` 独立保存精选截图。当前引用与权限见 [STATE](agent/STATE.md)，历史 build/runtime 产物不进入 Git。

## 构建和运行

依赖：Qt ≥ 6.10（Core、Gui、Quick、QuickControls2、Network）、仓库内匹配的 LOK headers、
C++20 编译器、CMake ≥ 3.24、libarchive 开发库（helper 的 ODT 导入包检查）。
测试另外需要 Qt Test、DBus、Python 3。
Qt GuiPrivate 仅用于可选的 fcitx 平台插件注入测试，应用和 renderer 不依赖私有 Qt API。
可选 `Fcitx5Qt6DBusAddons` SDK 仅链接验证目标：从实际 input-context 的候选回调读取目标
词，在受控测试中选择其真实 index。缺 SDK 时保留原生 Space 路径和原断言，不假装已验证候选身份；
用户词频可以改变第一候选，不能把“世界必须排名第一”当作应用正确性条件。

```bash
cmake -S . -B out/validation -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/validation --parallel 2

# 选择与当前源码 manifest pin 一致的受控 LibreOfficeDev 26.8.3.1 runtime 根目录。
# 使用实际路径替换下面的示例；路径包含中文和空格也可。
export LM_LO_RUNTIME='/path/to/validated/instdir'
scripts/run-validation.sh
ctest --test-dir out/validation --output-on-failure -j4

# 可交互运行。文档和测试截图均为本项目生成，不读取个人文档。
out/validation/libreoffice-modern --runtime "$LM_LO_RUNTIME" \
  '.local/fixtures/多页 validation.odt'
```

`LM_LO_RUNTIME` / `--runtime` 指向含 `program/`、`share/` 的 runtime 根目录。
默认寻找可执行文件旁的 `runtime/libreoffice`。开发构建要求匹配的 manifest
并在加载 Core 前拒绝未知 runtime。配对规则及 25.8.3.2 对照身份见
[运行时契约](runtime-contract.md#26-development-runtime)。

默认 profile 是应用自己的 AppLocalDataLocation/lok-profile。
`LM_LO_PROFILE` 可覆盖为另一个专用目录；校验拒绝个人 LibreOffice 配置目录、
runtime 内的目录及通过现存祖先符号链接指向这些位置的路径。Linux 上同时拒绝当前
GenericConfigLocation 和默认 HOME/.config 下的 LibreOffice profile，避免 XDG_CONFIG_HOME
迁移后放行原个人目录；测试只建立自身的受控路径，不读取或修改个人 profile 内容。
每个 helper 在这个专用 parent 下创建独立 QTemporaryDir profile，在进程停止后删除其拥有的目录；不会复用 parent 作为个人 profile。测试与编译资源 smoke 都只使用 ignored 本地目录。

测试输出在 `.local/evidence/<LM_RUN_NAME>`；`LM_RUN_NAME` 默认 `wayland`。
所有生成文档、截图、日志、构建和 profile 均不进入 Git。
脚本从自身位置确定仓库根目录，引用所有路径，源码不硬编码本机用户路径。

这是可见 Wayland GUI 测试，需要 compositor 给予窗口真实焦点，并允许实际
frame/polish；不要把窗口遮挡后的不绘制当作 delegate 规模证明。KDE/KWin 上
可显式 `export LM_KWIN_FOCUS_TEST=1`：测试使用临时 one-shot KWin script
激活自身 PID/title 的窗口，随即卸载。它不修改 KWin 配置，不随应用发布，也
不伪造 `QGuiApplication::focusWindow()`。其他 compositor 应在专用 GUI test
session 保持窗口实际活跃；不支持 Qt Android/读屏器时按报告记录 NOT RUN。

共享桌面可以在异步 IME 组合期间移走焦点。2026-10-12 的完整回归改在独立 DBus / KWin
virtual Wayland / Fcitx 与隔离 XDG config/data/cache 下串行执行，并用受控候选排序验证
“世界”不在第一位的路径；原失焦与候选误判日志保留。该环境证明实际 Qt/Fcitx/LOK 交互，
不等于物理显示器或共享桌面长期稳定性验收。当前精确源码、日志和隔离 runner 在 STATE
的 ignored evidence 索引；runner 未进入 CI，也没有声称新 clone 自动具备这套 GUI 环境。

### Phase 2 local Writer preview

从**仓库根目录**直接构建 Modern。使用本地保存的配套 runtime 时，
也可以把下例的 `/path/to/verified/runtime` 替换为 stage-33 下的 `runtime`。
在 fish 中运行：

```fish
set -l runtime /path/to/verified/runtime
env -u LM_RUNTIME_REQUIRE_MANIFEST \
    LM_LO_PROFILE="$PWD/.local/manual-writer-preview-profile" \
    out/validation/libreoffice-modern --runtime "$runtime"
```

默认新建空白文档。要打开示例，可在命令后追加受控 ODT 路径。该构建使用系统 Qt，
helper 仍按内置 manifest pin 校验 Core。新 clone 不包含配套二进制。候选构建、补丁和验证身份见
[26.8 补丁栈说明](../engine/patches/26.8.3.1/README.md)及 [STATE](agent/STATE.md)。
试用时请使用示例文档或文档副本。

## Validation budget and function-level execution

The normative budget is defined by [AUTONOMY](agent/AUTONOMY.md#validation-budget).
The planner MUST remain advisory: it proposes commands but MUST NOT execute, skip, or
filter registered tests, and MUST NOT replace evidence-based judgement.

```sh
python3 scripts/agent/validation-plan.py --base <verified-source>
python3 scripts/agent/validation-plan.py --base <base> --head <commit> --gate feature --json
python3 scripts/agent/validation-plan.py --base <batch-base> --head <batch-head> --gate batch --json
python3 scripts/agent/test-validation-plan.py
python3 scripts/agent/test-validation-plan.py --retrospective-json
```

The following function-selection syntax was executed against the real Qt 6.11.2
binaries on 2026-10-12. Agents SHOULD use it for Task gates instead of splitting an
executable without measured benefit:

```sh
# Use the matched build; use an incremental build when CMake inputs did not change.
cmake --build out/migration-verification --target formatting-tests design-lab-tests -j4
# Generate fixtures in a new ignored owned run directory and point LM_TEST_DOCUMENT there.
# LM_LO_RUNTIME plus LM_RUNTIME_REQUIRE_MANIFEST=1 MUST select the verified runtime,
# never the incompatible system 26.8 runtime. Even targeted offscreen QGui runs use
# a private bus/XDG/HOME boundary.
python3 scripts/test/run-isolated-gui-tests.py \
  --owned-base .local/isolated-gui --offscreen --timeout 300 -- \
  out/migration-verification/formatting-tests \
    mixedScriptFontWorkflow registryFontWorkflow readOnlyRejectsFormatting
LM_BUILD_DIR=out/migration-verification LM_DESIGN_EVIDENCE=<owned-run-dir>/ui \
  scripts/run-design-lab.sh --test classicMixedScriptFontSelectors
```

### Phase 2 M0-T test architecture (2026-12-06)

As of M0-T, the former monolithic test sources (`DesignLabTests.cpp`, `FormattingTests.cpp`,
`LogicHardeningTests.cpp`, `RenderHardeningTests.cpp`, and `TableTests.cpp`) are decomposed
into cohesive domain suites under `tests/core/`, `tests/writer/`, and `tests/ui/`, registered via
`tests/CMakeLists.txt` and `tests/cmake/{LmTestHelpers,CoreSuites,WriterSuites,UiSuites}.cmake`.

- **4-axis CTest labels**: every registered CTest declares `EVIDENCE_CLASS` (`UNIT`, `CONTRACT`,
  `ENGINE`, `FAULT`, `UI`, `CONFORMANCE`), `ENVIRONMENT` (`PURE`, `WORKER_PRIVATE`,
  `OFFSCREEN_PRIVATE`, `GUI_PRIVATE`, `NATIVE_IME_PRIVATE`), `DOMAIN`, and `SCHEDULING`
  (`CAN_PARALLEL`, `MUST_SERIAL`). Configure time fails closed on missing or unsafe declarations.
- **Normal-vs-fault separation**: `CONTRACT`-labeled shards contain zero `SIGSTOP`/`SIGKILL`
  fault-injection calls; helper crash, stall, timeout, quarantine, and late-receipt coverage lives
  in dedicated `FAULT` shards.
- **Immutable suite-owned evidence**: `scripts/test/run-isolated-gui-tests.py --suite-name <name>`
  writes each run into `.local/isolated-gui/<suite>/<runId>/` so split shards never collide or
  overwrite earlier evidence.
- **Machine-verified equivalence oracle**: run `python3 scripts/test/verify-test-inventory.py --report-sizes --strict-normal-fault`
  (also enforced in CTest `test-inventory-equivalence` and GitHub Actions `Static quality`) to verify
  100% pre-split slot traceability (`tests/inventory/pre-split-inventory.json` -> `migration-map.json`),
  zero orphan `_data()` helpers, strict normal/fault separation, and file-size bounds (< 4,000 LOC).
- **Targeted Design Lab / publish-evidence owner**: `scripts/run-design-lab.sh --test --suite <binary>`
  runs individual `classic-*-ui-tests` suites; `classic-shell-chrome-ui-tests` owns the 16-image
  `publish-evidence.py` matrix (259 captures per DPR).

Controlled fixtures, a dedicated profile, and the documented environment remain
mandatory; invoking a test binary directly does not run CTest fixture setup. Every run
MUST use a new evidence directory and MUST preserve earlier failures. One build directory
MUST have only one Ninja process. Every registered QGui test MUST use the tracked
isolated-GUI launcher; the resource lock only serializes private Wayland runs. Private offscreen
tests MAY overlap after the isolation requirements below are satisfied. Function selection
still runs Qt Test init/cleanup, and Design Lab cleanup
MUST retain the QML warning assertion. `LM_SOURCE_COMMIT` is a configure checkpoint, not
proof that the binary matches current HEAD; evidence MUST record the actual source, patch,
binary, and runtime identities. Unknown dependencies, resource collisions, or new failures
MUST upgrade or block the gate.

回放的是以下真实 commit 相对 parent；不是重新运行这些历史产品，也不冒充当前 GUI PASS：

| historical change | expected gate | planner gate | missing? | over-testing? | final judgement |
| --- | --- | --- | --- | --- | --- |
| Strikeout `c0d871e` | FEATURE | FEATURE | no | no full matrix | PASS：完整相关 native formatting、Classic Strikeout/clear/state/只读 |
| Super/Sub `7aa1284` | FEATURE | FEATURE | no | no full matrix | PASS：相关 suite/Classic escapement；仅 timeout 改动需 configure |
| CJK test/workflow `50c99e3` | TASK | TASK | no | no full matrix | PASS：共享 ODF/fixture 消费者需 formatting suite，UI 只跑 mixed-script function |
| Profile protection `b9a4919` | HIGH-RISK | MILESTONE_OR_HIGH_RISK | no | safety justified | PASS：logic/fault、Foundation/lifecycle、完整 CTest/Writer |
| Save ownership `9a51fdb` | HIGH-RISK | MILESTONE_OR_HIGH_RISK | no | safety justified | PASS：repeated save/dirty/identity/reopen、Foundation/Writer/failure |
| Docs checkpoint `515fcfb` | TASK | TASK | no | no application | PASS：static/handoff/docs；应用 build/GUI/CTest NOT RUN |

局限：以当前 inline private slots / CMake 显式注册为准，不是任意 C++/CMake parser；未知形状
或共享生产逻辑保守 HIGH。三个 native bool 和纯 literal labels/mapping 的 diff 例外都有故障测试；
没有证明局部的共享 QML/模型/资源变动不走例外。test helper 改动可能需要整个相关 suite。
不会估计百分比、自动认可 DoD、降低高风险或从文件未改推导所有依赖均安全。

最小 change-impact 提示只用于快速选预算：Table → table targeted/UI/Core Smoke；Find/Navigation →
对应导航/查找 targeted/UI/Core Smoke；Formatting → formatting targeted/UI/Core Smoke；docs-only →
static-only。Save/file identity/lifecycle、IPC/helper ownership、shared state/input/render/QML 或未知生产
依赖仍 fail closed 到 HIGH。它不是新的命令 Registry 或依赖 DSL。

本次函数调用实验（产品/测试 binary 未变）native 三个 function **23.48s**，UI 一个
function **7.69s / 4 PNG**，增量 build **0.27s**；完整 GUI/Writer/CTest 本轮 NOT RUN。
历史同源码完整流程为 CTest 429.20s + DPR2 额外运行，634 PNG。比较只说明有限任务预算
节省重复成本，不证明 targeted 覆盖等于 Milestone Gate。记录与首次解析遗漏三个 Python
注册入口的失败日志保留于 `.local/validation-budget-2026-10-12/`，回放修正后再启用。

随后恢复产品自治，实际应用预算：`7845e4d` 为 test-only Task，native 三 function
23.02s + UI 一个 9.79s/4 PNG；`d3820ec` 改共享 ODF oracle，因此升级相关完整 suite
23 passed/186.58s + 三 UI function 22.31s/10 PNG。v1 closure checkpoint 才重新 configure/
full build，完整 CTest 14/14/443.77s + DPR2 33 passed/126.49s，共 634 PNG；六张精选图
通过现有 prepare 发布，完整 CLI dry-run NOT RUN。各 Gate 覆盖不同，不以耗时比声称等效。
当前 full source、runtime、PNG/ODT hash 和负面结果见 STATE；后续仅文档提交不重跑应用。

### Product Batch retrospective — 2026-10-14

用真实历史 `c0d871e^..7aa1284`（Strikeout + Superscript/Subscript）回放：两个普通 Formatting
Feature 各自使用相关 formatting/UI + Core Smoke，Batch checkpoint 再统一运行完整 formatting、
这些相关 Design Lab functions 的 DPR1/2 与 Core Smoke；计划器明确把 full CTest、完整 Design Lab
matrix 和全 PNG inventory 列为不需要。旧的“每个 Feature 都支付 strong gate”会重复两次无关 CTest/
全矩阵；新策略只在 Batch 支付一次相关强验证。按当前 Bookmark 实测的 full CTest **1022.62s**、
DPR1相关余量 **252.19s**、DPR2完整 **317.84s** 量级，避免一次重复 strong bundle 可节省十几到
二十多分钟 wall-clock；这是成本来源估计，不把跨 source 时间当性能基准。

反例同样由真实 `c822a86` Bookmark range 回放：它修改 EngineProtocol、helper/session 和共享 QML，
即使显式 `--gate batch` 仍自动升级 `MILESTONE_OR_HIGH_RISK`、保留 full CTest。该 exact source 已实际
执行 CTest 17/18，唯一失败为既有 Save As fingerprint；formatting 45/45、DPR1排除该函数88/88、
DPR2完整89/89。策略改变频率，不降低 IPC/data-safety 门禁，也不清除负证据。

## Shared Core Smoke and resource isolation

A normal Feature checkpoint MUST run its complete related suite, representative
interaction evidence, and the existing shared-invariant smoke. Milestone and HIGH-RISK
changes MUST still pay the applicable strong gate. The smoke runner reuses existing Qt
functions; agents MUST NOT create a parallel harness merely to shorten the gate:

```sh
# The launcher creates the private bus, KWin socket, XDG/HOME tree and profile.
# The smoke runner rejects a marker-only or missing manifest invocation.
python3 scripts/test/run-isolated-gui-tests.py \
  --owned-base .local/isolated-gui --gui-only --timeout 720 -- \
  python3 scripts/agent/run-core-smoke.py \
    --build-dir out/migration-verification --output .local/new-owned-smoke
```

The runner MUST reject a pre-existing evidence directory, path escape, or symlink; it
records actual HEAD, patch, binary hash, Qt totals, and wall-clock and MUST NOT retry a
failure until green. It proves only the named shared invariants, not Feature completion or
Repository Health. The runner requires the launcher's manifest/token and exact environment;
a caller marker is not accepted as proof. Evidence MUST confirm the private bus, compositor
PID, absence of Fcitx, owned profile, and cleanup.
For parallel manifest-bound runs, use a test-owned read-only runtime copy and a separate writable
profile for each helper. LibreOffice 25.8.3.2 probes shared UNO cache writability by creating
and removing `stamp.sys`. The strict inventory can correctly reject that transient file if helpers
share a writable copy. Source `f546679` reproduced the race and verified the complete affected
Design Lab on an independent, byte-identical read-only copy. Preserve the original log and
verify the clone's manifest before and after the run. Keep required manifests and existing
optional release-dependency qualifications. Leave source installations and personal profiles
under their original ownership and permissions.
2026-10-13 source8854 smoke 实测 **25.33s**：Foundation5、Writer3、Design3 Qt totals全部通过；
当前完整 baseline sourcef5 CTest **939.08s**。这两者覆盖不同，仅说明普通 checkpoint 可避免无关全量成本。

The 2026-10-14 registration and source audit classifies resources as follows:

| Scope | Classification and execution boundary |
| --- | --- |
| architecture native Fcitx | **NATIVE_ISOLATED + MUST_SERIAL / `ime-native-isolated`**. Registered CTest explicitly uses launcher `--with-fcitx`, which starts a minimal Fcitx only after the private bus and KWin socket are ready. The C++ test independently verifies the manifest and service-owner PID before mutation. `RESOURCE_LOCK` only prevents test overlap |
| Foundation, image/table, accessibility, architecture and compiled-app Wayland suites | **PRIVATE_WAYLAND + MUST_SERIAL / `gui-private-no-ime`**. Every suite uses launcher `--gui-only` and receives an owned bus, KWin socket, XDG/HOME and LibreOffice profile, but no Fcitx process, Fcitx D-Bus service or inherited IM/session variables. `RESOURCE_LOCK lm_wayland_session` plus `PROCESSORS 4` prevents overlap; it is scheduling, not isolation |
| input-tests (`QInputMethodEvent` synthetic) | **PRIVATE_OFFSCREEN + CAN_PARALLEL / ime-synthetic**. The launcher gives the suite an owned session bus, XDG/HOME tree and LibreOffice profile, starts neither compositor nor Fcitx, and exercises preedit/commit/cancel/replacement/context. Offscreen rendering alone is not isolation |
| Python publisher and manifest-safety tests | **CAN_PARALLEL** because each owns a `TemporaryDirectory` and has no GUI/profile state. The measured 0.53s to 0.52s difference is negligible, so no custom scheduling is justified |
| design-lab, spelling, logic, formatting, render, design-safety, Writer link domain and compiled Design Lab smoke | **PRIVATE_OFFSCREEN + CAN_PARALLEL** under CTest. Each runs through launcher `--offscreen` with an owned bus, XDG/HOME tree, LibreOffice profile and evidence path; no compositor or Fcitx is started, and the private bus rejects transient Fcitx ownership |
| DPR1/2 using one existing session or evidence root | **MUST_SERIAL** because activation, Fcitx, output names, and cleanup ownership can collide |
| full DPR1/2 in separate processes, profiles, and evidence roots | **PARKED**: functional assertions and output isolation passed, but an intermittent `DelegateModel::cancel` warning appeared in complete concurrent runs and also reproduced in a serial fallback. Full-matrix concurrency MUST remain disabled until the warning is understood and clean evidence is repeatable |

Strong-gate timing evidence on 2026-10-14 compares baseline source `5febd923` with
validated maintenance source `a4b2ea4`:

```text
BEFORE:
CTest wall-clock: 1076.90s, sequential, 17/18; only the known Save As picker failure
DPR strong gate: 288s DPR1 + 318s DPR2-excluding-picker = 606.00s sequential
strong test total: 1682.90s

AFTER:
CTest wall-clock: 778.93s in private DBus/KWin/Fcitx, 18/18 PASS
DPR strong gate: 288.62s DPR1 + 318.15s serial DPR2-excluding-picker = 606.77s
strong test total: 1385.70s; reduction 297.20s / 17.66%
configure: 3s; source-identity rebuild: 132s; fresh configure/build: 4s/264s; no-op build: 0s
Coverage changed: NO
Assertions weakened: NO
Tests skipped: NO; the excluded DPR2 picker remained covered in DPR1
New flakes attributable to CTest scheduling: NO
```

The first CTest cross-group candidate completed in 397s but was rejected: the real
architecture suite lost Fcitx preedit, and Design Lab lost document focus then timed out.
The raw shared-desktop rerun then lost focus without process overlap, proving that a private
bus/compositor/profile remained mandatory. At that historical checkpoint every private GUI
suite also started Fcitx and all 18 tests passed in 778.93s; 2026-10-22 Human interference
evidence later proved that broad Fcitx startup was an unsafe and unnecessary part of that
environment. Both rejected scheduling failures and the later Human safety failure remain
negative evidence.

Current Wayland registration no longer relies on caller discipline. The launcher constructs a
clean allowlisted environment, an activation-free private bus and a private KWin socket before
starting any test child. Ordinary GUI suites use `--gui-only`: they do not start Fcitx, do not set
`QT_IM_MODULE=fcitx`/XIM/IBus selectors, monitor the private bus for transient Fcitx ownership,
and fail if such a service appears. The launcher also resolves process-group Unix-socket peers and
rejects host-runtime paths or a foreign `/bus/fcitx5` endpoint. Only the bounded native IME suite uses `--with-fcitx`; it starts
the minimal private daemon after the compositor socket is ready. Its C++ binary adds an independent
proof check: missing proof, a marker alone, a foreign runtime/bus/PID, the wrong launcher mode, or
a skipped native case causes refusal before `SetCurrentIM`. Cleanup checks PID, start time, UID,
executable and run-specific command identity and never uses broad process matching. If the harness
cannot start, the affected gate is INFRA / NOT RUN and MUST NOT fall back to the host desktop.
Each direct owned process is also launched with a Linux parent-death signal, and the private bus
runs in the foreground as an owned child. Shared Core Smoke applies the same boundary to its nested
Qt Test processes. The offscreen regression covers interruption before the launcher reaches
`finally`. The Wayland launcher waits for the expected KWin executable before recording its
identity. Cleanup requires that identity and the private socket argument. A direct child still
running after refused cleanup keeps its private directory and the run fails.

Private virtual KWin also uses `setpriv --no-new-privs`. Linux can clear the parent-death
signal when an executable gains file capabilities, and KWin packages can grant `CAP_SYS_NICE`.
A cancelled run left a private compositor alive with that packaging. The executable check
confirmed that the restricted compositor, private bus, bus monitor and controlled child exit
when the launcher is killed after startup. Normal shutdown also removed the owned root.
The same interrupted run left a stopped test helper, which was reaped separately after verifying
its original binary hash and isolated run identity. Descendant cleanup after forcible termination
remains a separate lifecycle boundary. Evidence is retained under `.local/gui-launcher-capability-cancel/`
and the interrupted run's `.local/isolated-gui/` receipt.

The earlier host-before/after comparison is retained only as **HOST FINAL OBSERVATION UNCHANGED**.
Human concurrent use on 2026-10-22 reproduced visible host Fcitx interference and invalidated the
former zero-interference acceptance claim. Machine equality cannot detect transient routing,
candidate or input-context disruption during a run. Until a Human repeats the bounded concurrent
diagnostic and reports success, **HOST ZERO INTERFERENCE = NOT VERIFIED / HUMAN REPRODUCED FAILURE**.
The Human reported interference again on 2026-10-23 after private-offscreen validation. That
negative evidence remains valid: an active desktop still requires explicit Human coordination before
the launcher creates any owned GUI resource. `LM_ENABLE_HUMAN_AUTHORIZED_GUI_TESTS=ON` remains the
configure-time gate and `LM_GUI_TEST_HUMAN_AUTHORIZED=1` remains the execution token. The matching
`LM_GUI_TEST_HUMAN_AUTH_SCOPE` distinguishes authorization class: `private-gui-autonomy`
authorizes repeated test-owned `--offscreen` and `--gui-only` runs across normal autonomous
Tasks, Features and Product Batches until Human revocation or a material execution-risk change;
`single-run` authorizes one invocation and remains mandatory for `--with-fcitx`. The autonomy
scope never authorizes host-window control, host session-bus access, host Fcitx or native IME.
Isolation/ownership anomalies fail closed, and automation MUST NOT broaden the permitted risk
class. The scope value is recorded in isolation evidence but, like the authorization token, is not
forwarded to the test child. This execution lease is separate from, and weaker than, the
owned-resource isolation proof. A future Human concurrent revalidation may justify further changes,
but this policy does not claim `HOST ZERO INTERFERENCE`.
`CurrentInputMethod` is user-controlled shared desktop state and was observed changing during a
separate read-only sample with no test launcher. It remains recorded in a timeline, but a change is
not causally attributed to the test. Service owner/PID/start-time and owned socket boundaries remain
machine-enforced; Human concurrent input remains the acceptance source for transient disruption.

The complete DPR concurrency candidate used separate processes, Qt temporary profiles,
evidence roots, and cleanup ownership against the same read-only manifest-bound runtime.
Its functional assertions passed, but an intermittent `DelegateModel::cancel` warning was
observed in complete parallel evidence and reproduced in the affected serial DPR2 fallback.
The warning predates the scheduling commits, so it is not attributed to the CTest change;
nevertheless full-matrix DPR concurrency is not enabled. DPR1 was 96/96 with 531 captures
and zero unexpected warnings; serial fallback DPR2 was 95/95 with 520 captures and the
single recorded warning. The Save As picker ran and passed in current CTest/DPR1, but its
older failures remain PARKED and visible. Exact hashes and rejected runs are indexed by
`.local/validation-performance-2026-10-14/exact-a4b2ea4/verification.json`.

The full shared visual matrix MUST run when shared QML, layout, skin, density, toolbar, or
focus dependencies change. A Feature-local matrix SHOULD cover its desktop, narrow,
readonly, keyboard, and required-DPR paths. If visual dependencies did not change, agents
MUST NOT repeat the entire historical visual Cartesian product merely for volume.
真实历史归因示例：source9ef及ff7 failure-only diagnostics的完整软件DPR2均64/65，
相同SaveAs profile.odt/Ready/count138 fingerprint；ff7生产依赖零变化、原断言保留，Find自身
相关用例通过。因此限定Find/diagnostic gate PASS，与 Repository DEGRADED（KNOWN_UNRELATED_FAILURE）
并存。不能把此结论自动推广给修改了共享backend/QML的新diff；这些仍先RELATED/UNKNOWN调查。
完整哈希与Git diff证明在 `historical-failure-attribution.json`，原失败继续保留。

最新suite wall-clock/对比/失败归因在 `.local/test-throughput-2026-10-13/`；保留完整f5基线。
同一suite无相应功能增长却增长超过20%只提示调查，不能按环境波动自动 FAIL/放宽 deadline。
函数级选择已可隔离Feature，当前Formatting283.36s未超过5分钟，不做无实测收益的大型拆suite。

## 所有权、线程和退出

| 所在位置 | 责任及对象 |
|---|---|
| GUI thread | DocumentSession、CommandRegistry、QAbstractItemModel、Qt clipboard、48 MiB QImage cache、QML presentation |
| GUI 进程 transport QThread | LibreOfficeEngine proxy、QLocalServer/Socket、QProcess；队列、启动／打开 deadline、退出和错误通知 |
| 独立 helper 主线程 | QCoreApplication、IPC 读取／发送；不加载 QML，不创建 GUI |
| helper worker QThread | 唯一 LOK Office/Document 所有者；unipoll 将此线程注册为 LibreOffice main thread；API 操作串行 |
| Qt Quick render thread | QQuickItem::updatePaintNode 创建／复用 QSG texture nodes；仅使用同步期间提供的 native QImage 快照 |

DocumentSession 显式拥有 proxy thread 和 helper 生命周期；QML 不持有裸 LOK
pointer，backend 不查询 QML object tree。视图、命令和 session 使用 QObject
properties/signals 交互；大模型为 C++ lazy models。

IPC 为有版本的、最大 64 MiB 的长度前缀 QDataStream 帧。
v3 的 tile 原始像素预算为每批 4 MiB / 64 tiles；发送 socket 队列最多
8 MiB，接收 socket buffer 为 8 MiB，当前帧最多 64 MiB。控制／native
操作队列最多 128 项，超限显式报错并停止 helper，不默默丢弃编辑命令。
GUI 仅保留一个在途 paint；取消任务必须确认后才能提交下一批。
所有可见 tiles 优先保留，普通视口的总 cache 为 48 MiB；大视口取消
历史缓存，最多 256 MiB / 1024 个可见 tiles。超出能力范围明确报错。
Scene Graph 仅持有可见纹理；CPU 图像跨 Qt 线程隐式共享，接收端以
QByteArray 所有权支持 QImage，避免额外的全量像素复制。
tile 是 C++ 原始像素字节，经 IPC 恢复 QImage 后进入 Scene Graph texture，
没有 QML JavaScript copy、PNG/base64 编解码、QQuickPaintedItem 或每帧重开文档。
当前有 native IPC copy，未宣称 zero-copy。

回调带不可变 document epoch；关闭／重开会更新 epoch，旧回调和旧 tile revision
被丢弃。最新 paint ticket 可取消过时批次，缓存按 revision/zoom/DPR/位置区分。
callback context 保留到 Office teardown，避免悬空引用。
command 的 enabled/checked/value 来自 UNO callback。按钮／菜单按 enabled
执行；键盘快捷键在 session ready 时把 intent 交给串行 backend，由 Core
检查实际状态，防止 Ctrl+A 后尚未返回的 Copy enabled callback 使 Ctrl+C
绕入内部剪贴板。没有真实选择时 copy/cut 不覆盖 Qt clipboard。

helper 的 Qt 分发只接收操作；每次 LibreOffice poll 执行一条 native 操作后返回
VCL，让派生 accelerator 事件和 callback flush 在下一条输入前得到处理。
native 操作的嵌套 yield 不可执行下一条操作，避免加载／绘制中重入 close。
等待使用 LibreOffice 给出的 timer deadline、Qt queued event 和 dispatcher wakeup，
没有固定 sleep 或轮询文档状态。
初始化必须先进入 runLoop，让 Desktop::Main 完成，然后加载文档。

正常关闭在销毁 document 前注销 callback，随后退出 LOK loop、销毁 Office、
清理线程和 socket，发送 Stopped 确认。仅 helper 在资源释放后使用 `_Exit`，
跳过本轮复现出的 SwAutoCorrect/clipboard 全局 atexit 崩溃；GUI 正常退出。
10 秒退出 deadline 是故障保护，超过才 kill，不用固定延迟猜测关闭完成。
helper 异常退出会使 session 进入错误状态；下一次 open 启动新 helper。
崩溃恢复不恢复未保存内容，当前实验未实现 autosave/recovery 产品策略。

## 发布 runtime 的后续构建边界

1. 以 `libreoffice-25.8.3.2` / 本轮验证的 core commit 为候选基线，锁定完整
   source commit、补丁、compiler、SDK、依赖和配置；不能仅锁 major version。
2. 在干净 CI/container 构建 Core/LOK，禁止直接把当前历史 runtime 当发布产物。
3. CI 为每个目标生成包含 program/share、依赖、许可证、build metadata、
   manifest 和 SHA256 的 versioned artifact。
4. 对该 artifact 运行本实验，尤其 Unicode 路径、IME、runLoop、close/reopen 和
   正常退出；不符合契约的 runtime 必须拒绝进入发布。
5. application packaging 将匹配的 artifact 放入 `app/runtime/libreoffice`，
   同时带上匹配的 `lm-lok-worker`。正式启动禁止系统回退。

本轮没有构建整个 LibreOffice，没有启动远程 CI，没有制作最终 installer。
未来 DrawingLayer → display list → GPU renderer 可作为单独研究；当前只验证
public Qt Quick Scene Graph + paintTile，不能以该研究阻塞本实验。

## Foundation v1 / Design Lab

同一个可执行文件和 `Main.qml` 提供真实文档、规模模型与 Design Lab 三个模式。
`scripts/run-design-lab.sh` 默认进入明确标注的 fixtures；没有 runtime 也可以查看
fixtures。指定 ODT/runtime 后切换“文档”才是实际 Writer 测试。

```bash
scripts/run-design-lab.sh
scripts/run-design-lab.sh --test
QT_SCALE_FACTOR=2 LM_DESIGN_EVIDENCE="$PWD/.local/design-lab-dpr2" scripts/run-design-lab.sh --test
```

Foundation v1 有 10 个 CTest 入口；当前 v2 有 13 个，保留旧 architecture-runtime、编译资源 smoke、fixtures，
新增 runtime manifest、保存/崩溃/停止安全、真实输入、正文 accessibility 子集，
Design Lab 和真实保存保护 UI，新增 render/logic hardening 与 publisher safety。
Registered Wayland GUI tests MUST run in launcher-owned GUI/DBus sessions and use the CTest
resource lock so those private sessions do not overlap. Ordinary suites use GUI-only mode; only
the explicit native IME suite owns a private Fcitx. The lock alone never authorizes
use of the host desktop. Registered offscreen QGui suites also MUST use launcher `--offscreen`;
setting `QT_QPA_PLATFORM=offscreen` without a private bus/XDG/HOME boundary is unsafe because Qt
can still discover the host input-method service. Independent private-offscreen processes MAY
overlap only under the isolation contract above. One build directory MUST have only one Ninja
process.

## Portable quality gates and fresh-directory recovery

A non-visual checkpoint MAY record `visualBaselineSource`, but baseline reuse MUST remain
fail closed. The visual source MUST be a real ancestor of the current source, and every
application-path change between them MUST be in the narrow oracle-only allowlist:
`tests/ValidationTests.cpp`, `tests/verify_table_insertion.py`, and existing status/static
governance paths. Production source, CMake, QML, resources, commands, helper code, Design
Lab, fixtures, or any other test change MUST reject reuse and require related Design
Lab/DPR evidence. Reuse only avoids copying hundreds of unchanged PNGs; original screenshot
hashes, actual DPR, coverage, warning, and failure checks remain required, and output MUST
declare `visualEvidenceReused`. An older run MUST NOT be represented as execution on current
source. Negative recovery tests MUST cover a missing/non-ancestor source, disallowed
production/build/resource/test changes, failed current CTest, damaged images, and warnings.

[Static quality 工作流](../.github/workflows/static-quality.yml) 仅检查 tracked 文档、
固定资源身份、恢复失败路径与实际 Mermaid 语法。无需私人 runtime、桌面或上传资产。
2026-10-11 的本地等价执行当时未运行 hosted CI。当前提交的 hosted 结果以 GitHub
Actions 上对应的 exact HEAD 为准。

```sh
python3 scripts/agent/check-handoff.py --static-only
python3 scripts/agent/test-handoff.py
python3 scripts/ui/test-classic-icons.py
npm install --prefix .local/agent-diagram-tools --ignore-scripts --no-audit --no-fund \
  mermaid@12.1.0 jsdom@30.1.2
node scripts/agent/check-mermaid.mjs .local/agent-diagram-tools/node_modules \
  docs/agent/ROADMAP.md
```

| 环境 | 能验收的范围 | 不可替代的条件 |
| --- | --- | --- |
| 普通 Linux CI / 新 clone | 上述静态门禁、原始资源与生成映射/别名/失败前不写入，恢复脚本 14 项故障注入 | 不证明 Qt 运行或本地历史截图存在 |
| Qt + 匹配 Core/headers/manifest | 真文档、render/edit/save/IPC、软件 offscreen Design Lab | 不能用系统 26.8 或仅 UI fixture 代替 |
| 真实 GUI/compositor | Wayland focus/input、编译应用 smoke、可见交互 | compositor focus 权限与专用受控文档/profile；KWin 特例不能推广到全平台 |
| Human-like black-box UX | 生产界面的入口发现、mouse/keyboard 用户任务、可见反馈、最终文档与 Classic 结构对照 | 必须有 Human 对当次 VM 或宿主桌面的明确授权；宿主模式只准操作 PID/窗口身份已验证的产品窗口，不得操作 Fcitx 或其它窗口。首次宿主 run 已实际完成启动与 New，随后因 `activewindow` 误抓 Chrome 而安全停止；输入 guard 未发送错误按键，状态为 `OBSERVED / PARTIAL`。详见[协议与事故边界](ui/human-like-ux-review.md) |
| 原生官方 UI 控制面 / 实机 | 官方六按钮状态、scale 校准、物理 DPI、读屏、Vulkan、其他 OS | 当前原生控制面禁用；相应项目 NOT RUN，不能用软件截图声称通过 |
| 正式发行环境 | clean Core build、依赖/许可/打包/迁移恢复 | 当前 Dev runtime 的成功不闭合发行条件 |

新环境使用下节的恢复入口。保存新 run 目录，保留原始失败日志和各自的源码身份。
根据实际变更选用验证预算，Publisher 与完整矩阵属于相应的验证门禁。

完整结果与未解除条件见 [Foundation status](foundation-status.md)；组件场景与
截图复现见 [Design Lab guide](ui/design-lab-development.md)。正式默认 discovery
要求 bundled manifest，未知 Core build 不能借显式开发 override 绕过 ABI 校验。
打包入口、哈希与依赖审查、移动测试见 [Runtime contract](runtime-contract.md)。
即使使用显式 `--allow-unresolved` 完成本机 Writer 实验，也不能宣称可发行。

## Fresh Linux environment and handoff assets

### Git 恢复

优先完整克隆 `main` 所在的仓库。恢复还需要归档和证据分支的远端引用。使用
single-branch clone 时显式获取这两个引用和历史 checkpoint 标签。

```sh
git fetch origin
git fetch origin \
  refs/heads/archive/flutter-prototype:refs/remotes/origin/archive/flutter-prototype \
  refs/heads/ui-previews:refs/remotes/origin/ui-previews \
  tag checkpoint/lo25-writer-reference tag checkpoint/lo26-stock-ordering \
  tag checkpoint/lo26-m7-overlay
git status --short --branch
git rev-parse HEAD
python3 scripts/agent/check-handoff.py --static-only
python3 scripts/agent/check-handoff.py
```

浅克隆先取回完整祖先历史。读取 [AGENTS](../AGENTS.md)、[STATE](agent/STATE.md) 与
[ROADMAP](agent/ROADMAP.md) 恢复当前任务。Git 保留 Modern、helper、匹配的 LOK
headers、Core 补丁、测试源码和已记录的结论。测试文档可用 `scripts/generate-fixtures.py`
重新生成。有测试源码检查点时，恢复工具会核对其祖先关系和 tests-only 差异。
缺本机原始证据的正常结果是 **PARTIAL**。`--require-local-evidence` 仅用于需要完整原件的法证审计。
精简交接证据独立校验，不能填充或代替原始 `.local/` 索引。

### Linux 工具链

应用需要 C++20、CMake ≥ 3.24、Ninja、Qt ≥ 6.10 的 Core、Gui、Quick、
QuickControls2、Network、LinguistTools，以及 libarchive 开发库。测试增加 Qt Test、
Qt DBus 和 Python ≥ 3.11。运行时校验需要 GNU binutils、`ldd`、GNU tar 和 zstd。
参考环境为 Manjaro Linux x86_64、GCC 16.2.1、CMake 4.5.1、Ninja 1.13.2、Qt 6.12.1、
libarchive 3.8.11、glibc 2.44。版本清单随交接资产保留，由接收环境选择匹配的 SDK。

离屏验证使用 `dbus-daemon`、`dbus-monitor` 和 util-linux 的 `setpriv`，
由仓库脚本创建测试专用的 bus、XDG、HOME 和 profile。Wayland 另需已验证支持 virtual
模式的 KWin 和 Qt Wayland 插件。参考字体为 Liberation Serif 与简体中文回退 Droid Sans，
使用 fontconfig 和 UTF-8 locale。可用 `fc-match 'Liberation Serif'` 和
`fc-match ':lang=zh-cn'` 检查接收端字体。字体变化会影响像素基线。宿主桌面与原生
Fcitx 授权不随资产交接。机器如有活动桌面，遵循 [隔离授权契约](#shared-core-smoke-and-resource-isolation)。

### 受控 Kit 与证据

从授权的私有交接渠道取得资产。每个目录有独立 `SHA256SUMS`。先与可信交付记录核对
归档摘要，再检查解包后的逐文件哈希和 ABI。

| 资产 | 用途与边界 |
| --- | --- |
| `lo-modern-26.8.3.1-stage33-linux-x86_64.tar.zst` 和 `kit-inventory.json` | 当前 Kit 的精确副本。资产索引记录字节数、SHA-256、Core 来源、每个文件、ELF 需求和参考机解析到的 SONAME。二进制含历史编译路径，仅在明确批准目标与访问范围后提供。 |
| `m8-handoff-evidence.tar.zst` | 精选可迁移 M8 证据，包含生成的 ODT、画布 crop、时间序列、独立探针源码及保留失败的定位。完整原始工作区日志、隔离 token、聊天与旧构建树留在本机。 |
| 官方 Core archive 或重建的 Kit | [固定来源、补丁顺序和实际 configure 参数](../engine/patches/26.8.3.1/README.md#development-base-and-replay) 可从 Git 取得。保留的原始 tarball 可按需另行交接。重建出的二进制需重新验证身份。 |

Kit 本身的已测 ELF 引用最高达 `GLIBC_2.38`、`GLIBCXX_3.4.32` 与
`CXXABI_1.3.13`。参考机依赖审计解析到 ICU 78、`libxml2.so.16` 和
`libxmlsec1-nss.so.10313` 等 SONAME。满足符号版本只是必要条件。接收环境须通过完整依赖
审计并实际打开文档。缺依赖时应选择相容的 Linux 环境，或另行重建并验收完整配对；
系统 LibreOffice、改写 manifest 或混用库均不符合当前 admission。

```sh
# 在持有归档和 SHA256SUMS 的目录中先验证归档摘要。
sha256sum -c SHA256SUMS

# 回到 Modern 仓库根目录。以新建的解包目录避免覆盖任何已有 Kit。
mkdir -p .local
kit_root=$(mktemp -d "$PWD/.local/imported-kit.XXXXXXXX")
tar --zstd --no-same-owner --delay-directory-restore \
  -xf "$asset_dir/lo-modern-26.8.3.1-stage33-linux-x86_64.tar.zst" -C "$kit_root"
kit="$kit_root/runtime"
python3 scripts/runtime/runtime-tool.py verify "$kit"

cmake -S . -B out/handoff -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build out/handoff --parallel 2 --target \
  libreoffice-modern rendering-invalidation-tests classic-view-sidebar-ui-tests
cmake --install out/handoff --prefix "$PWD/.local/handoff-installed"
python3 scripts/generate-fixtures.py "$PWD/.local/handoff-fixtures"
```

提前将 `asset_dir` 设为已校验的 Kit 资产目录的绝对路径。
正常人工启动见 [Writer preview](#phase-2-local-writer-preview)。
在没有活动宿主会话的 Linux 环境，可用下列命令验证安装后的真实 Writer 画布。
未打包的安装使用系统 Qt，helper 仍校验运行时 pin。此预览命令只移除要求审计 bundled Qt
的环境覆盖。用 [打包流程](platform-compatibility.md#linux-development-preview)
生成携带 Qt 的目录时，保留其额外的实际 Qt 装载审计。

```sh
evidence=$(mktemp -d "$PWD/.local/handoff-render.XXXXXXXX")
cp "$PWD/.local/handoff-fixtures/多页 validation.odt" "$evidence/多页 validation.odt"
python3 scripts/test/run-isolated-gui-tests.py --offscreen \
  --owned-base "$PWD/.local/handoff-isolation" --timeout 60 -- \
  env -u LM_RUNTIME_REQUIRE_MANIFEST "$PWD/.local/handoff-installed/libreoffice-modern" \
    --runtime "$kit" --smoke-output "$evidence/writer.png" \
    "$evidence/多页 validation.odt"
```

每次启动使用独占文档副本。交接验证中，同时用生产窗口和 UI 套件打开同一份受控
ODT 时曾观察到只读画面。该记录保留，恢复流程使用独占副本。

记录新环境的 Git、Qt、runtime manifest、实际结果和未执行项。当前 M8 的 helper/cache
合约与画布 oracle 分属 `core-rendering-contract`、`core-rendering-fault` 和
`classic-view-status-ui`。从 [STATE 的 NEXT_READY](agent/STATE.md#唯一-authoritative-current-state)
选择定向检查。当前 Linux 验证与两平台已通过的编译预检都保留各自的证据范围。

## v2 editing and invalidation evidence

Commands have ReadOnly, Navigation, Mutating and Conditional semantics. Immediate edit-generation guards remain in place; the helper can release an individual guard only after proving no native operation occurred (zero UndoCount/RedoCount, Cut without a text selection, rejected replacement, or unchanged deletion on an empty undo stack with identical native paragraph context). Core ModifiedStatus confirms modifications. A false ModifiedStatus or an unsuccessful asynchronous command cannot clear pending guards. Cancelled composition and unverified UNO operations retain an explicit unknown dirty state until a matching successful save. Read-only state comes from Core `.uno:ReadOnly`, tested using Writer's LoadReadonly document setting; Unix permissions and simultaneous independent LOK loaders did not reproduce this flag.

Invalidation coordinates are document twips. The Writer parser accepts four fields a fifth part of 0/-1, or six fields with Writer mode 0; invalid, overflowing, EMPTY, other-part and unknown-mode payloads conservatively clear the cache. Regional eviction retains only images outside the affected rectangle. Geometry keys no longer include the global revision; QSG texture replacement checks QImage identity, while IPC still fences epoch, revision and ticket.

The pinned runtime initially emitted no CALLBACK_INVALIDATE_TILES for small edits; later page reflow produced a six-field rectangle, but a following Bold command still produced no rectangle. Public paintTile registers painted bounds in upstream source. The failed trials with both paintTile and paintPartTile are retained in ignored evidence. Because native rectangle emission was incomplete, native text/context/caret and mutating command completion events also trigger conservative full invalidation. Tests compare cached images after text/line/page and image/table reflow and global formatting with independent fresh native paint. Regional callback injection verifies eviction, but does not certify real Core regional emission. Native rectangle parsing is implemented; complete native-only regional refresh is not accepted.

Tests use unique owned document copies and profiles. A killed helper left a lock beside the original shared fixture; this negative evidence is retained, and subsequent regression uses new copies rather than removing unknown locks or touching personal documents.

The v2 live screenshot check exposed software-renderer tiles drawn over the shell even while QQuickItem clip and scene coordinates were correct. Qt 6.11.2's software node updater caches ancestor state on transform/clip nodes, not basic container nodes; asynchronous insertion beneath a basic node lost inherited state. Persistent root and tile containers now use identity QSGTransformNode, with backend-created QSGImageNode children. A menubar pixel-invariance assertion failed before this fix and passed after it; negative screenshots and the unsuccessful clip-only/image-node-only trials remain in ignored evidence. The change keeps tile reuse and replaces textures only when image identity changes.
