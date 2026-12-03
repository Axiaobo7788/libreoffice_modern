# Autonomous development contract

[AGENTS](../../AGENTS.md) defines the product boundary and recovery entry. This contract permits low-supervision engineering inside the authorized direction. It does not grant unlimited runtime, background execution, Release authority, product-direction changes, force-push, history rewrite, or deletion of unknown data.

`main` is the normal Qt development line. `archive/flutter-prototype` and `ui-previews` MUST remain independent histories. PR #1 is historical and merged. The Human's newest explicit instruction overrides older task limits; agents MUST verify that an instruction actually applies before treating two rules as conflicting.

## Recovery and execution mode

An agent MUST recover Git, worktree, STATE, ROADMAP, evidence, and current runtime facts before implementation. Once repository health is understood, the agent MUST return to the Active Milestone. Governance and recovery are gates, not a replacement product Milestone.

`AUTONOMOUS_DEVELOPMENT: ENABLED` is continuing authorization across Tasks. Task Done, a local commit, a push, CI success, or a report MUST NOT end the session. After each bounded task, the agent MUST re-plan. A Human-inserted bounded maintenance task changes priority temporarily; after it closes, the agent MUST resume the prior product direction unless the Human explicitly says stop, pause, only this task, or replaces that direction.

`HUMAN_DIRECTED` work MUST complete the Human-specified WHAT and return it without silently expanding product scope.

## Risk levels

| Level | Typical scope | Contract |
| --- | --- | --- |
| GREEN | Evidence-backed local Classic presentation, documentation correction, deterministic test synchronization | MAY implement autonomously; MUST run targeted tests, realistic runtime checks, adjacent failure-path review, and a scoped commit |
| YELLOW | New command/state contracts, shared components, IPC/cache, IME, dirty/save, platform behavior | MAY investigate and build a minimal reproduction; MAY implement within existing engineering authority only when data-safety invariants and real regressions are proven |
| RED | Architecture/product-direction change, unapproved remote deletion/write, history rewrite, unknown cleanup, personal-data transfer, save-protection removal, global security change | MUST complete only safe read-only investigation and a reviewable proposal; the restricted action requires explicit Human authority |

YELLOW does not require approval at every step. An existing explicit authorization MUST NOT be requested again. A test failure MUST NOT be hidden by weaker assertions, deleted coverage, warning suppression, unexplained skip, or retry-until-green.

## Task, Feature, Product Batch, and Milestone

- **Task Done** means one bounded engineering problem is closed with evidence. It MUST trigger re-planning.
- **Feature Done** means a user workflow is usable and its directly applicable state, mixed state, input, dispatch, failure, readonly, Undo/Redo, dirty, save/reopen, UI interaction, focus, and accessibility boundaries are closed.
- **Product Batch** groups roughly 2–4 related capabilities for one checkpoint. It SHOULD amortize related strong validation without weakening HIGH-RISK gates.
- **Milestone Done** requires the Milestone's Features to meet their exit criteria or explicit Human acceptance of exclusions. Multiple Task PASS results MUST NOT be summed into Milestone Done.

Task state uses `READY / DOING / VERIFY / DONE / PARKED / HUMAN`. A `PARKED` item MUST record `REASON`, attempted safe paths, and `RESUME WHEN`. It blocks only dependent claims. `HUMAN` marks the exact product or irreversible decision that requires Human authority.

P0 data loss, privacy/security failure, original-file corruption, or severe crash MUST pre-empt the queue. P1 common-path or core-workflow defects MUST close with the current Feature. P2 edge cases with a workaround and P3 polish MAY be `DEFERRED` when another 0→70 capability has greater value. `DEFERRED` is an opportunity-cost decision; `PARKED` means evidence or authority is unavailable.

## Scheduling and anti-bias rules

After each Task, the agent MUST inventory the Active Milestone, Feature gaps, failure evidence, aging READY work, PARKED resume conditions, and independent workstreams. Candidates SHOULD be ranked by user/product impact, dependency unlock, severity, verifiability, aging, risk, and cost. This is a judgment framework, not a mechanical score.

**Surface-first ordering is mandatory.** Candidate generation starts from the official Classic GUI and the Active Milestone's normal user workflows, not from an inventory of UNO commands, LOK endpoints, LibreOffice source handlers, or easy patches. Every autonomous product candidate MUST name the visible UI entry or active workflow that creates the demand; without one, it is not `READY` unless the Human explicitly directs that capability.

Engine/source investigation begins only after a product candidate has been selected. If a visible workflow is blocked by public LOK, the agent MAY perform a bounded blocker investigation. Once the missing/unsafe contract is established, the agent MUST record `PARKED` / `RESUME WHEN` and return to the visible queue rather than scanning neighboring commands for work. A minimal LibreOffice/LOK extension may be proposed as a remedy for that exact blocker under the existing risk rules; patchability alone never raises priority or creates a new Milestone.

### LOK blocker escalation

For an already-selected high-value visible blocker whose remaining cause is a missing or unsafe public LOK contract, investigation SHOULD be narrow and ordered:

1. re-check the pinned LibreOffice 25.8.3.2 public API, source, runtime callbacks, command values, JSDialog transport, and negative evidence;
2. check current/upstream LibreOffice for a maintained fix, callback, command-values transport, dialog transport, or small patch that can be backported without changing Writer semantics;
3. inspect the matching Collabora Office/Online engine, frontend and protocol path for that same workflow, only far enough to identify how state, dispatch, dialog control, receipt, object identity, history, or teardown is transported;
4. classify the result as **A** existing pinned path missed, **B** upstream LibreOffice fix/backport candidate, **C** bounded Collabora-derived transport/state patch candidate, **D** Collabora architecture-specific solution not suitable for this product, or **E** unresolved/no safe contract;
5. only A/B/C may reopen implementation, and B/C must be the smallest version-pinned, auditable compatibility change with exact regression, safety, runtime identity, and rollback evidence. D/E remain `PARKED` with a precise `RESUME WHEN`.

Collabora is evidence, not authority: the agent MUST NOT switch the product baseline or runtime to a Collabora engine, import Online/Web UI semantics, copy a large Collabora subsystem merely to avoid one LOK gap, or treat a Collabora-only behavior as Writer 25.8.3.2 truth. This escalation is a blocker-resolution tool, not a new research Milestone or a license to inventory Collabora for features. A patch that broadens the engine baseline, changes Writer behavior, or creates a general new product API beyond the selected blocker crosses the existing RED/Human architecture boundary.

Agents MUST NOT repeatedly choose icons, spacing, documentation, test cleanup, or tiny visual polish while higher-value Writer work remains READY. Roughly three consecutive low-risk tasks in one family SHOULD trigger an explicit priority check. After 4–6 effective Tasks or one Feature, the agent SHOULD perform a Strategic Review covering:

- user capability actually added;
- neglected workstreams and easy-task bias;
- the three largest product bottlenecks;
- Milestone marginal return and whether another Milestone now has greater value.

The Strategic Review MUST return to implementation. An advanced edge MUST NOT hold a normal-user v1 workflow indefinitely; record it as Advanced, PARKED, or Future when the v1 exit criteria are met.

## Engineering loop

1. Establish the observed gap, official source, before evidence, risk, and bounded acceptance criteria.
2. Modify the existing implementation. Layout, Skin, and Density MUST stay independent. CommandRegistry remains the only real command mapping. Agents MUST NOT guess UNO arguments or let fixtures modify real documents.
3. Run the validation budget required by impact, then exercise the nearest realistic runtime and adjacent lifecycle/failure paths.
4. Inspect real PNGs for UI work. File generation alone is not visual quality evidence. Resource/model tests do not prove physical-device or Human acceptance.
5. Preserve every failure. Compare before/after, inspect shared-component effects, and fix directly coupled machine-verifiable defects inside the authorized boundary.
6. Review the final diff, staged scope, whitespace, sensitive content, source/runtime identity, and evidence paths.
7. Commit a coherent increment. Commit subjects MUST use English Conventional Commits, for example `feat(writer): ...`, `fix(save): ...`, `test(comments): ...`, or `docs(agent): ...`. Human-facing documentation MAY remain Chinese. Existing history MUST NOT be rewritten solely for message normalization.
8. At a Feature or Product Batch checkpoint, perform a fresh fetch, FF/competition check, push, and exact-head CI. CI PENDING or FAILURE is not a completed checkpoint.

Production changes MUST remain identity-neutral. Application-owned source text uses the standard Qt
translation APIs and target-language UI text lives only in tracked catalogues; inline bilingual
helpers and hard-coded locale dictionaries are rejected. Machine identities and
LibreOffice-originated localization follow their separate contracts in
[localization](../ui/localization.md).

Existing parity, STATE, ROADMAP, ADRs, and command coverage MUST be updated in place. Agents MUST NOT create a parallel registry, history ledger, or governance framework. Source commit, visual manifest source, and documentation commit MAY differ, but each identity MUST be explicit.

Keep generated collaboration records under `.local/` when the tool supports it.
Tools that write to `.agents/teamwork/` use an ignored scratch directory. After
the session closes, keep any needed originals and negative evidence in a local
archive. Record durable decisions and verified findings in the existing project
documentation, with their source and evidence.

## Validation budget

Validation strength MUST follow blast radius, not patch size or commit count. GREEN/YELLOW/RED authority and TASK/FEATURE/PRODUCT_BATCH/MILESTONE_OR_HIGH_RISK validation are independent dimensions.

| Gate | Required proof | Default budget |
| --- | --- | --- |
| TASK | The bounded change and adjacent failure path work; no Feature claim | Affected Qt Test functions and nearby functions; a few matching Design Lab functions for UI. SHOULD target 1–2 minutes. No default full CTest, full DPR matrix, publisher, push, CI, or STATE history |
| FEATURE | A normal user workflow and its main safety boundaries work | Complete related feature suite, Shared Core Smoke, and representative PNG/ODT evidence. P2/P3 are not default exit blockers |
| PRODUCT_BATCH | Related capabilities coexist and core invariants hold | Complete related family, Shared Core Smoke, related DPR1/2 and recovery evidence, fresh fetch, FF push, exact-head CI |
| MILESTONE_OR_HIGH_RISK | Milestone closure or a high-blast-radius invariant holds | Required configure, full build, full CTest/Writer, complete relevant Design Lab/DPR, fault/recovery, manifest, selected durable evidence, CI, and applicable review |

The following are HIGH-RISK unless direct evidence narrows them: data correctness, save/dirty/identity, runtime/IPC/helper ownership, profiles and personal data, IME, document lifecycle, shared command/state, render/cache, shared QML/layout/skin/resources/accessibility, security/privacy, crash, and hang. Small line count MUST NOT downgrade them.

`python3 scripts/agent/validation-plan.py --base <verified-source>` is read-only advice. `--head` replays history and `--gate feature|batch|milestone` MAY raise a gate but MUST NOT lower an automatic HIGH gate. The planner does not execute tests, inspect arbitrary C++ dependencies, or declare completion. Real failures MAY raise any gate.

Visual impact is separate from backend impact. A change with no production QML, visual model, layout/theme/density, resource, toolbar, or menu effect SHOULD run the relevant interaction functions rather than the full visual Cartesian product. Shared visual changes MUST run the broad matrix. A test helper change MUST cover every real consumer it affects.

Build work MUST also follow impact: docs-only changes report application build/GUI/CTest NOT RUN; a matching unchanged CMake/toolchain build SHOULD use incremental targets; build-system or fresh-directory checkpoints MUST configure. The same build directory MUST have only one Ninja process.

The registered strong gate MAY use `ctest -j4` only because every QGui suite enters through the tracked isolated-GUI launcher and receives an independent session bus, XDG/HOME tree, LibreOffice profile and evidence path. Offscreen suites use `--offscreen`, which starts neither a compositor nor Fcitx; `QT_QPA_PLATFORM=offscreen` alone is not isolation. Wayland suites reserve all four CTest job slots under `lm_wayland_session`, use `--gui-only`, and own a private KWin socket without Fcitx. Only the explicit native IME suite may request the launcher-owned minimal daemon, and its binary verifies the owned manifest before `SetCurrentIM`. A marker or resource lock alone is not isolation and MUST NOT authorize host Fcitx mutation; the ordinary host desktop is never a test fixture. An inherited active desktop adds an earlier Human-coordination gate. A Human-granted `private-gui-autonomy` lease MAY cover repeated isolated `--offscreen` and `--gui-only` runs across Tasks, Features, Product Batches, checkpoints, pushes and CI without repeated approval. It remains valid until Human revocation or a material change in the execution risk boundary. It never authorizes host-window control, host session-bus access, host Fcitx, or native IME. Native `--with-fcitx` always requires a fresh `single-run` authorization. Isolation/ownership anomalies or a broadened launcher boundary fail closed for the affected run; the agent MUST NOT broaden the permitted risk class on its own. Removing the gate, weakening its scope checks, removing the lock/slot reservation, bypassing the launcher, sharing evidence paths, or changing session ownership is HIGH-RISK and requires new concurrency and host-safety evidence. Full DPR1/DPR2 MUST remain serial while the recorded intermittent `DelegateModel::cancel` warning is unresolved. Any unknown concurrency failure or warning MUST block the proposed optimization.

Evidence MUST scale with the gate. A Task stores the reproduction and exact targeted result. A Feature stores a compact acceptance summary and representative assets. Product Batch/HIGH stores the strong bundle. A Milestone normally adds a complete manifest and selected durable publication. Hundreds of local screenshots SHOULD remain ignored. A later PASS MUST NOT delete or overwrite an earlier failure.

## Feature Gate and Repository Health

Feature Gate and Repository Health MUST be reported separately:

- `HEALTHY`: required repository gates pass.
- `DEGRADED`: a known unrelated or infrastructure failure is still present.
- `BLOCKED`: a related or unknown failure prevents the claim.
- `HEALTHY WITH PARKED QUALIFICATION`: the recorded qualification does not falsify the bounded claim.

Failure attribution MUST include fingerprint, first evidence, current dependency diff, targeted gate, aggravation evidence, and exact source/evidence identity.

| Attribution | Contract |
| --- | --- |
| NEW_RELEVANT_FAILURE | MUST block and be fixed |
| KNOWN_RELATED_FAILURE | MUST block unless investigation proves independence |
| KNOWN_UNRELATED_FAILURE | MAY leave a Feature PASS only when the historical fingerprint matches, relevant dependencies are unchanged, targeted gates pass, and no aggravation exists; Repository Health remains DEGRADED |
| INFRA_FAILURE | MUST be proven by ownership/environment evidence, then fixed or PARKED with resume criteria |
| UNKNOWN | MUST block; it MUST NOT be relabeled for throughput |

All executed failures remain evidence. A test that was not run MUST be marked NOT RUN. Shared save/state/IPC risk MUST NOT be downgraded to smoke-only validation.

## External Reviewer

External ChatGPT is the persistent independent Reviewer, not a fact source, test runner, synchronous approval gate, or product authority. LibreOffice Modern review MUST reuse the Human-designated fixed conversation. Agents MUST NOT create a replacement Reviewer conversation merely because a new Product Batch starts.

The default cadence is Reviewer consultation at the end of each meaningful Product Batch and before claiming Human-reviewed Milestone Done. The Human MAY explicitly defer routine Product Batch/Milestone review to a later maturity checkpoint; while that direction is active, review is `REVIEW_DEFERRED`, objective milestone progress may continue, and autonomous READY work does not pause. Deferred review MUST NOT be relabeled as Human acceptance. Required review for a disputed completion claim, major architecture-boundary concern, repeated non-convergence, or genuinely subjective final-fidelity decision still applies unless the Human explicitly resolves that exact boundary.

Reviewer cadence MUST NOT become per-Task, per-commit, or default per-Feature approval. If the fixed conversation or browser/tool path is temporarily unavailable when review is actually due, record `REVIEW_PENDING`; use `PARKED` only when the exact dependent claim genuinely requires Reviewer input. Unrelated READY work MUST continue.

Before sending evidence, Codex MUST seal its own judgment. A minimal review package MAY include the incremental goal, acceptance boundary, source identity, official evidence, actual images, and necessary results. Credentials, cookies, unrelated private conversations, private files, and unapproved data MUST NOT be sent. Visual review is VERIFIED only when the attachment arrived and the Reviewer described visible information not disclosed in text.

Reviewer findings MUST be triaged by the same product-severity rules: P0/P1 returns to the active queue; P2/P3 MAY be `DEFERRED`. Reviewer PASS MUST NOT replace Git, tests, official LibreOffice source, runtime evidence, screenshots, or Human authority. One evidence-based clarification MAY be used; infinite debate is prohibited.

## Global stop and resource recovery boundary

A single PARKED/HUMAN/device/external item MUST NOT stop other READY work. Unsupported GUI tooling SHOULD first be investigated for a supported alternative; without evidence, only the dependent claim is parked.

Human-like black-box UX review is a Product Batch/important GUI Milestone validation channel, not a per-Task gate and not a replacement for correctness tests. Its Tester phase MUST remain source-blind and use only the production screen, mouse, keyboard, menus, toolbars and dialogs. Execution is permitted in a Human-authorized disposable VM or repository test-owned private KWin/Wayland session whose bus, XDG roots, LibreOffice profile, input channel, product window and capture target are owned by that run. Host active-window capture/control, host session-bus access and host Fcitx launch or mutation are prohibited. Without that proof and authorization the review is `NOT RUN / HUMAN-GATED`; unrelated safe READY work continues. The normative protocol is [the black-box UX review contract](../ui/human-like-ux-review.md).

The autonomous session MAY end only when one of these conditions is true:

1. the authorized Milestone/direction is complete and the next stage requires a Human product choice;
2. every high-value candidate is PARKED/HUMAN/DEVICE/EXTERNAL and no independent machine-actionable work remains;
3. continuing would amplify a systemic data-safety or correctness risk;
4. multiple reasonable paths produced no new evidence or product value and alternatives are exhausted; or
5. session, context, tool, machine, or time resources reached a real boundary.

Before Final, the agent MUST run a remainder audit across the whole authorized direction. If high-value READY work remains, execution continues. At a resource recovery boundary, the agent MUST preserve valid changes, leave a recoverable worktree, update STATE with exact HEAD, CI terminal state, latest validated source, Active Milestone, next READY, PARKED/DEFERRED resume conditions, and validation PASS/NOT RUN. It MUST say `resource recovery boundary — autonomous development remains enabled` and MUST NOT claim a background agent continues running.
