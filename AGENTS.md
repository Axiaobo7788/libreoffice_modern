# LibreOffice Modern — Agent entry

LibreOffice Modern builds a modern desktop UI for LibreOffice, starting with Writer. The Qt
application owns presentation and interaction. The isolated LibreOfficeKit helper runs Core, which
owns the document model, editing, layout, and formats.

Start with [README](README.md#start-here). After fetching, use the checked-out line's
[STATE](docs/agent/STATE.md) for its validation scope. A new clone can recover Git history, decisions
and recorded evidence identities. Treat missing local runtime or raw evidence as unavailable and
rebuild or recheck it for the intended source.
Use the [Linux recovery entry](docs/validation-development.md#fresh-linux-environment-and-handoff-assets)
to fetch the archival refs, verify a transferred Kit and build in a new directory.

## Product and architecture contract

The project is now in **Phase 2 — LibreOffice Engine Modernization**.

Phase 1 proved that a Qt Quick/QML + C++ frontend can replace the Writer desktop surface on the existing isolated LibreOfficeKit-helper architecture. The Writer 25.8.3.2 Classic work is now **FEATURE-FROZEN / regression-maintained** and remains a historical conformance/reference corpus. Historical Classic PASS / PARTIAL / PARKED evidence MUST remain intact and MUST NOT be relabeled as Phase 2 evidence.

The active Phase 2 objective is to reduce LibreOffice-specific frontend workaround logic by establishing a cleaner, versioned engine boundary while preserving LibreOffice's mature document semantics, layout and format compatibility.

- LibreOffice Modern owns product UX. LibreOffice Engine owns authoritative document semantics.
- Phase 1 Writer 25.8.3.2 runtime and evidence remain the historical conformance and differential baseline. The supported Phase 2 product Engine Base progression (moving to stock LibreOffice 26.8.3 at an exact upstream source commit, then additive Engine primitives) is governed solely by the active Architecture Batch recorded in [STATE](docs/agent/STATE.md) and ordered in [ROADMAP](docs/agent/ROADMAP.md).
- Agents MUST preserve Writer semantics, document compatibility, negative evidence and known PARKED boundaries.
- Architecture status remains **ACCEPT WITH CONDITIONS**.
- Agents MUST NOT restart from scratch or rewrite mature Writer layout/filter/model subsystems merely because their implementation is old.
- Protected-by-default architectural areas include SwNodes representation, Writer/SwFrame layout, writerfilter/xmloff/ww8/OOXML compatibility cores, SdrModel fundamentals and font/layout compatibility semantics. Focused evidence-backed bug fixes are still allowed.
- Rust MAY later be used for isolated Engine Host / IPC / supervision responsibilities, but MUST NOT be inserted between Qt and Writer Core prematurely or merely as modernization symbolism (only when authorized by an evidence-backed Architecture Batch contract).

## Phase 2 planning contract

The visible product and real document semantics remain the acceptance oracle, but autonomous work selection is no longer a Classic command-completeness sweep.

Phase 2 planning is **root-cause and leverage driven**:

1. preserve or improve existing user capability;
2. identify repeated frontend workaround classes, PARKED root causes, lifecycle ambiguity or test-architecture bottlenecks;
3. prefer one bounded shared primitive that deletes/simplifies multiple workarounds over another feature-local workaround;
4. minimize upstream touch surface and keep Core changes additive/localized where practical;
5. seal evidence, execute governance rollover, re-plan from repository truth, and continue to the next highest-leverage READY Architecture Batch unless a genuine Human gate or hard stop boundary applies.

Rule of Three:

- first materially similar workaround: a bounded local workaround MAY be accepted;
- second: mark a root-cause candidate;
- third: do not add another equivalent frontend workaround by default; evaluate an Engine/Core primitive;
- a fourth equivalent workaround requires explicit architectural justification.

Every Architecture Batch MUST state at least:

```
ROOT_CAUSE
HYPOTHESIS
CURRENT_WORKAROUNDS
TARGET_PRIMITIVE
EXPECTED_USER_VALUE
EXPECTED_WORKAROUND_DELETION
NON_GOALS
UPSTREAM_TOUCH_SURFACE
EXPECTED_REBASE_RISK
SUCCESS_CRITERIA
ROLLBACK_CONDITION
```

After completing an Architecture Batch, report the 7 post-implementation metrics (as supporting evidence alongside semantic conformance proof, not a raw optimization target):

```text
ADDED_CORE_LOC
ADDED_MODERN_LOC
REMOVED_MODERN_WORKAROUND_LOC
REMOVED_DUPLICATE_TEST_LOC
PRIVATE_ENGINE_PATCHES_ADDED
PRIVATE_ENGINE_PATCHES_REMOVED
UPSTREAMABLE_PATCHES
```

### Single mutable active-batch pointer and permanent Governance Rollover

- `docs/agent/STATE.md` is the **sole authoritative mutable pointer** for `ACTIVE_MILESTONE`, `CURRENT_PRODUCT_BATCH`, `NEXT_READY`, the active Architecture Batch contract, and current validation identity.
- `docs/agent/ROADMAP.md` owns ordered milestone/batch status and dependencies.
- Long-lived governance files (`AGENTS.md`, `docs/agent/AUTONOMY.md`, `README.md`) describe durable Phase 2 policy and product direction. They MUST NOT hard-code a particular currently active Architecture Batch unless clearly historical or illustrative.

Every Architecture Batch follows the permanent lifecycle:

```text
READY → CONTRACT → DOING → VERIFY → SEALED → GOVERNANCE_ROLLOVER → NEXT_BATCH_SELECTION
```

When an Architecture Batch is sealed, the agent MUST perform **Governance Rollover** before starting implementation on the next batch:

1. preserve its exact source and evidence identities;
2. mark the batch `DONE` / `SEALED` in `docs/agent/STATE.md` and `docs/agent/ROADMAP.md`;
3. remove or update any stale active-batch wording so governance never remains split (`STATE = batch N finished` while `AGENTS.md`/`AUTONOMY.md`/`README.md = batch N still active` is prohibited);
4. identify dependency-unlocked candidates from current repository evidence;
5. rank candidates by leverage and risk;
6. author the next 11-field Architecture Batch contract in `docs/agent/STATE.md`;
7. continue autonomous execution unless a genuine Human gate or hard stop boundary applies. Do NOT create a parallel governance ledger.

The directional Phase 2 sequence is maintained in [ROADMAP](docs/agent/ROADMAP.md) (with historical M0-T test-architecture refactoring sealed, followed directionally by stock 26.8.3 migration, Engine RFC 0.1, and bounded vertical slices such as authoritative state, receipts/transactions, stable object identity, and dialog-free semantic operations). Dependencies and new evidence may reorder bounded batches; adjacent opportunities do not automatically enter the active batch.

Test architecture health is a durable invariant: preserve the sealed M0-T structure (domain ownership, normal/fault separation, 4-axis classification, suite-owned immutable evidence roots, bounded source size, bounded rerun scope, and explicit scheduling). New tests MUST be placed in their owning domain/evidence/environment shard rather than reconverging into monolithic suites.

LibreOffice/LOK/Core investigation in Phase 2 MAY produce additive reusable Engine primitives when the active Architecture Batch justifies them; such work is no longer restricted to one visible Classic menu blocker. However, Core changes MUST remain evidence-backed, semantically conservative, version-pinned, regression-tested and localized. Collabora remains engineering evidence only, never product authority or an automatic engine/runtime switch.

## Recovery contract

Every new session MUST recover from repository facts before changing the product:

1. Read this file and run `git status --short --branch`, `git rev-parse HEAD`, and `git worktree list --porcelain`.
2. Protect unknown changes and running work. The agent MUST NOT use `git clean -fdx` or overwrite an unknown checkout.
3. Read [STATE](docs/agent/STATE.md), [ROADMAP](docs/agent/ROADMAP.md), and [AUTONOMY](docs/agent/AUTONOMY.md).
4. Run `python3 scripts/agent/check-handoff.py`.
5. A network or remote-write task MUST run `git fetch origin` and re-check refs. STATE is a dated snapshot; Git, source, runtime, and evidence take precedence.
6. Missing ignored evidence MUST be reported as missing or PARTIAL. Chat history MUST NOT be used to manufacture PASS evidence.
7. After repository health is understood, the agent MUST resume the Active Milestone and highest-value READY product work. Recovery, governance, documentation, and test cleanup MUST NOT become the default Milestone.

In `HUMAN_DIRECTED` mode, complete the Human-specified WHAT and hand it back. In `AUTONOMOUS_DEVELOPMENT`, Task Done MUST trigger re-planning. A bounded maintenance task temporarily changes priority only; after it closes, the agent MUST return to the Active Milestone unless the Human explicitly says stop, pause, only this task, or changes the product direction.

## Task, Feature, Product Batch, and Milestone

- **Task Done** closes one bounded engineering problem. It does not complete a Feature, Product Batch, Milestone, or autonomous session.
- **Feature Done** requires a real user workflow and its necessary state, input, failure, readonly, history, save/reopen, UI, focus, and accessibility boundaries as applicable.
- **Product Batch** groups roughly 2–4 related user capabilities for one checkpoint and avoids repeating the strong gate for every Task.
- **Milestone Done** requires the defined Features to meet their exit criteria, or explicit Human acceptance of exclusions.
- A blocked item MUST be recorded as `PARKED` with `REASON`, attempted safe paths, and `RESUME WHEN`. `PARKED` MUST NOT stop independent READY work.
- P0/P1 defects MUST be closed when they affect the current Feature. P2/P3 items MAY be `DEFERRED` when their opportunity cost exceeds a new 0→70 capability.
- When a central class receives a third materially similar feature-local pending/generation/result/reset cluster, the agent SHOULD extract a domain owner while naturally touching that area, unless evidence shows the state is genuinely cross-cutting.

After roughly 4–6 effective Tasks or one Feature, the agent SHOULD perform a short Strategic Review for user capability gained, workstream starvation, easy-task bias, top product bottlenecks, and Milestone marginal return. The review MUST lead back to execution.

When a third similar feature-local state, request, timer, or result cluster would be added to a shared facade or worker, the agent MUST extract the stable domain responsibility instead of extending the central class again. The facade keeps shared document and lifecycle authority; the domain owner keeps its own bounded transaction state and reset contract.

## Independent Reviewer cadence

The Human-designated fixed external ChatGPT conversation is the persistent independent Reviewer. Agents MUST reuse that conversation and MUST NOT create a substitute Reviewer thread unless the Human directs it.

By default, Reviewer consultation is attempted at the end of each meaningful Product Batch and before claiming Human-reviewed Milestone Done. If the Human explicitly defers routine review to a later maturity checkpoint, the agent records `REVIEW_DEFERRED` instead of stopping; objective milestone work may continue, but the agent MUST NOT relabel deferred review as Human acceptance. Reviewer consultation is still REQUIRED for:

- subjective Classic visual-fidelity judgments;
- disputed Feature Done or Milestone Done claims;
- architecture-boundary or responsibility-growth concerns;
- repeated fixes that fail to converge after two reasonable attempts.

This cadence is not a per-Task, per-commit, or per-Feature approval gate. The Human MAY explicitly defer routine Product Batch Reviewer consultation to a later maturity checkpoint; while that direction is active, routine batch review is recorded as deferred and MUST NOT interrupt autonomous execution. Required review for a disputed completion claim, major architecture-boundary concern, repeated non-convergence, or a genuinely subjective final-fidelity decision still applies unless the Human explicitly resolves that exact boundary. Reviewer unavailability or browser/tool failure MUST be recorded as `REVIEW_PENDING` (or `PARKED` only when the exact dependent claim requires the review) and MUST NOT block unrelated READY work. Reviewer P0/P1 findings MUST return to the active queue; P2/P3 findings MAY be `DEFERRED`. Reviewer feedback remains advisory: Git, official LibreOffice sources, runtime tests, screenshots, and the Human remain authoritative.

## Sources of truth

- Application entry: `main.cpp`, `qml/Main.qml`; semantic UI components: `qml/components/`.
- Runtime, IPC, helper: `engine/`; rendering/input/edit/save state: `document/`.
- Real command mapping: `commands/CommandRegistry.cpp`; lazy models: `models/`.
- Product evidence: [Classic parity](docs/ui/classic-parity.md), [official reference](docs/ui/classic-reference.md), [command coverage](docs/ui/command-coverage.csv), [layout/skin/density](docs/ui/layout-system.md).
- Architecture: [ADR-001](docs/decisions/ADR-001-ui-framework.md), [ADR-002](docs/decisions/ADR-002-runtime-and-ui-boundaries.md), [v2 review](docs/integration-review-v2.md).
- Validation: [development validation](docs/validation-development.md), [runtime contract](docs/runtime-contract.md), [helper lifecycle](docs/helper-lifecycle.md), [evidence publishing](docs/ui/evidence-publishing.md).
- Localization and identity-neutral source: [localization contract](docs/ui/localization.md).

Agents MUST update the existing STATE, ROADMAP, parity, and coverage sources. They MUST NOT create a parallel command registry, status ledger, or governance framework.

Production source, tooling, and fixtures MUST be identity-neutral: no personal developer names,
accounts, emails, hostnames, home paths, profile paths, or repository-owner constants. New
application-owned user-facing strings MUST use the Qt translation pipeline, and target-language UI
translations MUST NOT be embedded beside source strings in production QML/C++. The legacy
`LmTheme.tr(english, chinese)` API and hard-coded locale dictionaries are prohibited. Machine
identifiers are not translatable, and LibreOffice-originated localized strings retain official
provenance.

## Git, evidence, and permission contract

`main` is the active Qt/QML/C++/LibreOfficeKit development line. A verified development-baseline change requires relevant parity, correctness and runtime safety evidence. Formal Production Promotion and release retain their Human gates. `archive/flutter-prototype` is the final Flutter archive. `ui-previews` is the independent orphan visual-evidence branch. Daily autonomous work MUST use `main`; temporary branches/worktrees are reserved for hazardous experiments, large refactors, or explicit PR work.

Validated work MAY be fast-forward pushed to `main` after relevant validation, sensitive-content review, final diff review, a fresh fetch, and a competition check. Agents MUST NOT force-push, rewrite history, overwrite unknown changes, delete tags or unknown assets, publish a Release, reopen PR #1, or create a duplicate migration PR. A non-fast-forward, unknown competing commit, or permission conflict MUST stop only the affected remote write.

The legacy Flutter checkout has 8 tracked and 2 untracked protected files; archive commit `56e05c2` contains the verified ten-file recovery. Agents MUST NOT overwrite that checkout or merge the archive into Qt. Existing baseline-worktree measurements and ignored `.local/` evidence MUST also be preserved.

Screenshots MUST use controlled documents or fixtures. Credentials, private chats, personal documents, runtime binaries, and forensic logs MUST remain ignored. Negative evidence MUST be preserved; a later PASS does not erase an earlier crash, timeout, race, stall, or contradictory result.

Human-like black-box UX review is a separate Product Batch/Milestone evidence channel. The Reviewer MUST remain source-blind until its observation report is sealed and MUST use only the production screen, mouse, keyboard, menus, toolbars, and dialogs. It MAY run in a Human-authorized disposable VM or in the repository's test-owned private KWin/Wayland session. The latter MUST own its bus, XDG roots, LibreOffice profile, input channel, window and capture target; it MUST NOT capture or control the host active window, connect to the host session bus, or start/change host Fcitx. Without an authorized owned environment the review is `NOT RUN / HUMAN-GATED`. See [the black-box UX review contract](docs/ui/human-like-ux-review.md).

## Commit contract

Commit subjects MUST use English Conventional Commits.

Examples:

- `feat(writer): add comment navigation`
- `fix(save): preserve document identity`
- `test(comments): cover stale navigation results`
- `docs(agent): record validation evidence`

Agents MUST NOT rewrite existing history solely to normalize commit-message language. Human-facing and project-status documentation MAY remain in Chinese.

## Validation contract

The validation budget in [AUTONOMY](docs/agent/AUTONOMY.md#validation-budget) MUST be chosen by blast radius rather than commit count. `python3 scripts/agent/validation-plan.py --base <verified-source>` is advisory; it is not a completion oracle.

Task gates SHOULD use affected Qt Test functions and nearby failure paths. Feature gates MUST use the complete related suite plus Shared Core Smoke and representative evidence. Product Batch checkpoints MUST add related DPR/recovery evidence and exact-head CI. Milestone or HIGH-RISK changes MUST run the strong gate required by their actual impact.

Data correctness, save/dirty/identity, runtime/IPC/helper lifecycle, profile/personal-data safety, IME, document lifecycle, shared command/state, rendering/cache, shared QML/layout/skin/resources, security/privacy, crash, and hang changes MUST NOT be downgraded for speed. Tests MUST NOT be skipped, deleted, weakened, retried until green, or hidden behind warning suppression.

Every registered QGui suite MUST run through `scripts/test/run-isolated-gui-tests.py` against a test-owned session bus, XDG/HOME roots, and LibreOffice profile. `--offscreen` owns those resources but starts neither a compositor nor Fcitx; offscreen rendering by itself is not isolation. Wayland suites use `--gui-only` and additionally own a KWin socket. Only the explicit native IME suite may use `--with-fcitx`; its binary MUST additionally verify the owned manifest before any mutating D-Bus call and fail closed otherwise. Non-native modes MUST NOT observe the host bus and MUST continuously reject an Fcitx service on their private bus. `RESOURCE_LOCK lm_wayland_session` controls test concurrency; it is not desktop, D-Bus, compositor, or input-method isolation. The ordinary host desktop and its Fcitx instance are never automation targets. Private offscreen suites MAY run in parallel with one another; isolated Wayland suites retain the lock and reserve all four CTest job slots. The same build directory MUST have only one Ninja process. Full DPR1/DPR2 MUST remain serial while the recorded intermittent `DelegateModel::cancel` warning is unresolved; targeted DPR processes MAY overlap only with separate profiles, evidence roots, cleanup ownership, and warning-free evidence.

When the launcher inherits an active host GUI/session environment, it MUST refuse before creating
any owned process unless the Human explicitly enabled the CMake gate and supplied a matching
authorization scope. A Human MAY grant a persistent `private-gui-autonomy` lease for normal
test-owned `--offscreen` and `--gui-only` validation. That lease continues across Tasks,
Features, Product Batches, checkpoints, pushes and CI until the Human revokes it or the execution
risk boundary changes. It MUST NOT authorize host-window control, host session-bus access, host
Fcitx access, or native IME. Native `--with-fcitx` always requires a fresh `single-run`
authorization and MUST reject the autonomy lease. Any isolation/ownership anomaly or change that
materially broadens the launcher boundary invalidates the autonomy lease for the affected run and
fails closed. An agent MUST NOT broaden the permitted risk class on its own. Authorization is only
a Human-coordination gate and never replaces the private bus/PID/XDG/socket/manifest isolation
proof. The historical host-interference negative evidence remains valid.

```sh
python3 scripts/agent/check-handoff.py
cmake -S . -B out/migration-verification -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/migration-verification -j4
# LM_LO_RUNTIME MUST point to the verified manifest-bound runtime, never an unverified system package (e.g. host 26.8.0.3).
LM_RUNTIME_REQUIRE_MANIFEST=1 QT_QUICK_CONTROLS_STYLE=Basic \
  ctest --test-dir out/migration-verification --output-on-failure -j4
LM_BUILD_DIR=out/migration-verification scripts/run-design-lab.sh --test
python3 scripts/ui/publish-evidence.py --build-dir out/migration-verification --dry-run
```

Documentation-only changes MUST report application build/GUI/CTest as NOT RUN. Historical PASS belongs only to its recorded source. Before final handoff, the agent MUST inspect the final diff and inventory all remaining machine-actionable work.
