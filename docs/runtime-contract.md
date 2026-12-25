# Runtime contract

Status: **Implemented with limitations**. The release architecture locates a
bundled runtime, but this host-built experiment is not a clean CI release.

## 26 development runtime

`main` builds directly with [pinned Kit headers](../engine/lok26/headers.json)
and the controlled 26.8.3.1 Engine, based on LibreOffice Core commit
`861effc5289d539f15c4c18d1ba8579ffd78728b` with [patches 0001–0021](../engine/patches/26.8.3.1/README.md).
The Linux x86-64 development pair uses ABI `lok26-unstable-tail-v5` and the
[M7-2 manifest](#m7-2-visible-page-correlated-ruler-geometry)
`a1ad82e16506d4375dc1996fa183472c74054080cb8a517574ad4a1d85a4784d`.
The helper checks the complete manifest pin, Engine capabilities, file hashes and installation
contents before loading Core. It checks the actual Kit version and library mappings on startup.
The default runtime search is relative to the application. A developer can also specify the
matching runtime with `--runtime` or `LM_LO_RUNTIME`. The same admission checks apply.

A plain Git clone can build Modern without a Core binary or a generated Modern overlay.
For editing, use a copy of the reviewed runtime or reconstruct it with the pinned Core inputs and
the [retained replay reference](../engine/patches/26.8.3.1/README.md#development-base-and-replay).
A rebuild with a different manifest requires a separately verified pin update. Production
Promotion, Windows packaging and release have their own gates.

For the current pair, `scripts/runtime/runtime-tool.py verify` checks the exact manifest,
complete file inventory and Linux dependencies. `package-dev` assembles a preview from the
same Kit without rewriting the manifest. The historical `stage` and `package` commands
belong to the 25.8 reference. The [handoff flow](validation-development.md#fresh-linux-environment-and-handoff-assets)
documents archive recovery and host ABI checks. Use the pinned Core patch stack above for
source replay and historical component assembly.

The direct Modern development checkpoint `856559dd123bdd85bcba14f37c6e4c62f20928d8`
compiled and ran against the reviewed pair. The Core patch replay reproduced all 26 affected
source files byte for byte. The ODF oracle checked both the ordinary table and numbered
paragraph variants of Tab followed immediately by paste. The saved and reopened files each
matched their separate expected cell contents. Shared Core Smoke passed 11/11. Writer opened
the controlled document at DPR 1 and 2, with the selected-field workflow verified at both scales.
The first replay failures and the first incomplete command projection are retained in the
[current evidence index](agent/STATE.md#唯一-authoritative-current-state). This checkpoint
does not include a fresh Core binary rebuild or the full M1 production gate.

## Identity and ABI

`RuntimeConfig` is the locator; `RuntimeManifest` checks schema, CPU architecture,
Core build ID, relative paths, SHA256 and actual Linux loaded-library paths.
The historical helper at `checkpoint/lo25-writer-reference` is pinned to LibreOffice **25.8.3.2**, source tag
`libreoffice-25.8.3.2`, accepting the two validated builds with identical
`engine/lok25` headers and zero C++/LOK/Writer source delta: the official
signed release build `8ca8d55c161d602844f5428fa4b58097424e324e`
(`--enable-mergedlib`, `program/libmergedlo.so`) and the historical
LibreOfficeDev **25.8.3.2.0** source build
`f48bd21eb74b0791477f054da186b072e103d642` (`program/libsofficeapp.so`).
Four original upstream public headers and their notices/hashes are in
`engine/lok25`; `headers.json` records provenance. Host-installed headers are
no longer used. An unknown runtime is rejected before unstable document API use.
This is a supported-build contract, not a promise of compatibility with all LOK.

This phase found a real ABI crash: with system 26.8 headers, 25.8's accessibility
call entered `doc_setViewTimezone` and SIGSEGV. The public struct's `nSize` test
cannot detect reordered unstable slots. Offset probe:

| Table | sizeof document class | Accessibility | Focused paragraph | Caret |
|---|---:|---:|---:|---:|
| Pinned 25.8 | 640 | 560 | 568 | 576 |
| Installed 26.8 | 632 | 552 | 560 | 568 |

Evidence: `.local/foundation-a11y-abi-crash.txt`,
`.local/foundation-abi-offsets.txt`. Pinning fixes this bridge error; it does not
fix upstream Core global atexit or establish compatibility with system 26.8.

The minimal `scripts/runtime/loop-probe.cpp` uses no document API and stops at
loop return. On this host 25.8 reaches one poll; 26.8 returns with zero polls.
`.local/foundation-loop25-fixed.txt` and `foundation-loop26-fixed.txt` retain
versions and counts. The first diagnostic omitted the production OpenCL-disable
setting and hit an NVIDIA OpenCL initialization crash; its separate core/log
remain in `.local/foundation-loop25-crash.txt`. Probe now uses environment-only
arguments and the same OpenCL policy. It deliberately does not assert teardown.

## M1-2 isolated experiments

**Linked VCL boundary (`bbb9324`, `16dd326`).** The [candidate and rollback](../engine/patches/26.8.3.1/README.md)
apply only to an isolated source copy at `861effc5289d539f15c4c18d1ba8579ffd78728b`.
The Linux SVP control compared 37 regular files per directory. Only
`libvcllo.so` differed. Pristine SHA-256
`c3ee9d1aeb7f53ceaf7eae9f4d43536dd358300176402f68d6086a511da7e94e`,
candidate `660f61d72292444bd0c927629e49680ce5d802119ea67a0013de812e5ee68892`.
In ten processes, Kit mode on the initial thread and on a dedicated thread
returned without polling on stock. Each candidate entered once, suppressed
recursive entry, polled once on the caller and returned the application exit
code without reentry after quit. Inactive Kit, no poll and null closure
retained the early return. Both builds used the same test Application with
a private UNO context. No real document or office desktop was involved.

Keep the earlier missing unorc, bootstrap SIGSEGV in uno_getMapping before
InitVCL with incomplete UNO dependencies, tarball Git warnings, failed direct
object builds and timed-out candidate rebuild. Full VCL linking plus the
matching UNO bridge, services and configmgr enabled both controls. Local
`engine-loop-01/vcl-pair-01` records launcher ownership and the hash comparison.
This establishes VCL entry only. It cannot establish public Kit lifetime,
physical Tab completion or saved-file correctness.

**Modern edit publication (`f4a31e5`).** A direct observer of the dirty notification
can request a snapshot before the caller of `markEdited()` dispatches that edit.
The session rejects Save, Save As and Save a Copy during that notification, with
one failure signal and no recursive failure on a synchronous retry. Existing
in-flight requests retain their own receipts. This does not claim that a later
asynchronous Core operation has finished.

On the 25.8.3.2 TDF control, each of the three cases entered pending before
the change. Afterward none entered pending. The original bytes and epoch stayed
intact, close remained protected and all three subsequent Save As files had the
exact paragraph both in content.xml and on reopen. Shared Core Smoke passed all
three groups. The local `engine-loop-01/session-audit.json` binds each run to its
input diff, binary hashes and isolated logs. Keep the libcurl version, language
allowlist and injected helper shutdown warnings. No full product gate or promotion.

**Document replacement during input (`902c4a3`).** In a controlled direct
observer, saving while publishing an edit reported failure. Its listener
explicitly discarded A and opened B. The original paste then picked up B's
epoch. A real Select All of B returned `OLD-DOCUMENT-ONLYAlpha formatting sample.`
on the first line. This demonstrates a wrong-document edit in memory. No
claim about disk corruption or normal GUI reachability follows from this test.
The session now retains the original input epoch through context invalidation
and edit publication. A closed or replaced document cancels dispatch. Zero
intent remains valid for navigation. This check covers synchronous reentry,
not asynchronous completion of earlier Writer operations.

With the same 25.8.3.2 control, B retained its exact original text and stayed
clean for direct, clipboard and plain paste, key, composition, cut and bold.
The plain-text API also returned refusal. The three save scenarios above again
matched the XML and reopened text. Across protocol, history, rendering,
session lifecycle, copy and Foundation controls, 87 Qt Test entries passed
including setup and teardown, with no skips. All three Shared Core Smoke
groups passed separately. Keep `switch-01` (failure), `switch-02`, `smoke-02`,
and `second-audit.json` under `engine-loop-01`. Audit SHA-256
`9faf9457ce0f94a149e276f4ff15718e8e5671c294b26456995a74f28525d5f1`.
The same loader, language and deliberate helper shutdown diagnostics remain.

**Matching text is insufficient (`c5baeaf`).** A second real failure at
`bf12ef8` replaced the first letter of B when both documents shared
the same paragraph and cursor. The worker's text comparison alone admitted
the replacement. The session now checks the originating epoch during input
reservation, returns false and reports exactly one rejection. All eight
cross-document cases preserved B's complete text and clean state. On this
source, 88 Qt Test entries across the related groups above and 12 synthetic
input entries passed including setup and teardown. The three independent
ODT checks and all Shared Core Smoke groups passed. Native IME was not run.
Keep `replace-switch-01`, `replace-switch-02`, `smoke-03` and `third-audit.json`
(SHA-256 `96526c3d1853888d8e4f3ff710f5fdf001061f9e92b581db505984e9123c4e76`).

**Public Kit reference (`29ac037`).** The [isolated document control](../engine/patches/26.8.3.1/README.md#public-kit-document-control)
checked TDF 25.8.3.2, BuildId `8ca8d55c161d602844f5428fa4b58097424e324e`.
On the caller thread, one poll issued physical Tab, paste and immediate
Save As. In the plain case the B1 notification arrived after saving. Both
the original and the fresh-process re-export had A1 `A1 中文` and B1
`B1 value`. At the start of a numbered paragraph, both files contained
`B1 valueSeed` in A1 at depth two, with B1 empty. A2 and B2 stayed empty.
Keep `writer-t25-01` as a failed first validator. It expected bare `Seed`
in accessibility text. The historical list control and the exact saved
trace instead show `1. Seed`, position and list prefix length both 3.
The immutable trace was rechecked separately before running the tracked
control. `public-loop-control-01` results SHA-256
`940f8ebcd3f7e69519c175dcf687bc1e72f29e2af9c963e6124e2c1b0c09c01a`.
Use a separate source and binary identity for 26.8.3.1. The SVP-only
configuration without database connectivity linked VCL but failed at
svxcore with unresolved dbtools and OSQLParser references. Keep that
negative build. Restore upstream database connectivity for the Kit build.

**Self-built Kit entry (`0e5d052`).** On the [isolated pair](../engine/patches/26.8.3.1/README.md#self-built-public-kit-pair),
the 149,169 pinned source files and symlinks had only the declared entry
patch. The headless assembly included 35 office components. Of 106 files
per variant, only the VCL hashes above differed. Both reported
LibreOfficeDev 26.8.3.1 with an empty BuildId (tarball, no Git metadata).
Use the pinned archive and pair SHA-256
`e4f49c1fe7b5d810b12e88191800cd34b0ecf3db6a14919037166c046fb972bf`.
The shared libsofficeapp.so SHA-256 was
`5892463b6e0fb313ca7305c21bc65fa0f6c8b6b344ad835bfa249c9f2089b7ac`.

In six isolated processes, both ordinary threaded inits returned a Kit
whose destruction completed. On both process-main and dedicated callers,
stock runLoop returned with zero polls (negative control exit 1). The
candidate called the owner once and returned on a negative poll. All six
stderr logs were empty. Keep `pair-entry-01..03` for missing presets,
ExtensionManager and SimpleTextFormatter respectively. Adding the upstream
packages and services yielded `pair-entry-04` and the tracked
`check-entry-04` comparison. Retain tarball Git and SQL parser diagnostics.
This subset does not load Writer or test desktop startup.

**Writer pair and teardown (M1-2 SEALED for Linux SVP).** The same Kit
entry patch sufficed for physical Tab in the two 25.8 controls above.
No new Writer API, location estimate or callback barrier was needed.
At the pinned source, `SwXTextDocument::postKeyEvent` enters
`SfxLokHelper::postKeyEventAsync`. Its `postEventAsync` calls
`LOKPostAsyncEvent` inline for unipoll and posts a VCL user event otherwise.
This is an execution path for valid live views, not a general receipt
for dropped keys, asynchronous commands, nested edits or callbacks.

Retain these assembly failures under `engine-loop-01`. The first two
builds could not load either fixture. In `check-writer-01` the plain
case exited 11 and the list case crashed (SIGSEGV), both before Tab.
The unpatched threaded control failed to load too. Its exception stacks
identified SwScrollbar reading missing `svt/ui/scrollbars.ui`, then
ModuleUIConfigurationManager requesting FileSystemStorageFactory.
Adding UIConfig_svt alone still gave empty references. With fsstorage,
unordf and xmlsecurity all six opens succeeded, but `check-writer-03`
failed after the jump and before input. SfxInfoBarWindow builds
`sfx/ui/infobar.ui` on idle even without a display. Keep `pair-open-01..04`,
the load and edit diagnostic stacks, and upstream UIConfig warnings
(svt 6, sfx 7). The storage group changed together. Individual necessity
of every service was not isolated. The gate now rejects incomplete pairs.

Adding UIConfig_sfx yielded the 44-component, 214-file pair with only
VCL different. SHA-256 `552c5296466d4c79a1840698fd8ab3ee8e50a91c4805d65d16334d6d3b323a90`.
At `9e78cf4`, `check-writer-04` completed both scenarios. The plain trace
recorded Tab, paste, Save As, saved and B1 notification at 11–15.
The two new exports and their independent reopens matched the four
release control documents. Local `kit3/load-audit.json` SHA-256
`800058769eb25d5f30199c259a70fcc7961688a6a33658042224dfe92ca44184`.

At `8aea681`, `matched-control-{main,worker}-01` on 25.8 and
`check-writer-{main,worker}-01` on 26.8 matched all 16 ODT results.
Each worker detached callbacks, closed its document, returned from
runLoop and destroyed Office on its caller, then joined on a different
thread. Removing any of those five events failed the trace checker.
Keep the 25.8 language diagnostic. No 26.8 stderr. Local
`kit4/review.json` SHA-256
`16bc39a0bd501a048864d1146c532d5d31011c92f129f4872949ab81f4acf28b`.
Private offscreen ownership and cleanup checked. Inactive Kit, recursion
and threaded controls are scoped evidence. Actual graphical desktop,
Modern helper on that pair and full migration regression were NOT RUN.

Metrics from `eca88fe..8aea681` (application code separate from the
1,136 lines of isolated probes, test wiring and session regressions).
The 38 application deletions were edits to existing paths. No deployed
workaround was removed. One local upstream candidate, no submission.

```text
ADDED_CORE_LOC: 13
ADDED_MODERN_LOC: 95
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 candidate
```

## M1-3 Modern helper differential

The [isolated helper](../engine/patches/26.8.3.1/README.md#isolated-modern-helper)
uses Modern `8aea681` (including `c5baeaf`), the ABI adapter and matching
headers from `3faa1a8`, and the M1-2 unipoll candidate. It retains the
product session, IPC, worker queue and first-poll load. Removed JSDialog
calls remain unavailable. Never substitute a tarball's empty BuildId for
the pinned source, header, manifest and binary identities.

**ODT control.** With the 214-file pair above the compiled manifest pin was
`fa2e379b98e8429508bb1e9e1a2522ebfbc86c6b51fb3c7c5b59815e9f9e8516`.
Both builds produced the same helper and session probe bytes. Build B
(`5d6de7f`) retained a header constant needed to compile Foundation.
Missing, substituted and incomplete manifests, altered versionrc, and
missing or incorrect values for all four version fields were rejected.
Keep the initial GCC diagnostics and the first run without a usable event
trace. Only the explicitly traced run counts for session lifecycle.

Physical Tab, paste and Save As were submitted without pumping events
between them. In four fresh client/helper processes, both original ODTs
and both reopen exports matched the 25.8 worker control in all four cells,
including list depth. Each save had one positive reply in its original
epoch, clean state, close and acknowledged stop. All four existing table
insertion cases passed. The three edit-publication save cases also matched
the exact saved paragraph. Eight document-switch cases, copy receipts,
embedded read-only and unformatted-paste recovery passed. Keep the missing
shutdown acknowledgement on deliberate helper termination. Local evidence
under `engine-loop-01/helper-01/` includes `audit-b.json` SHA-256
`86dc3109ef6875ff40d95aa9bac3d7a6cee5724aa504782a0a27123ddd919aa5`
and `audit-life-b.json`
`e6e4b7186c44a63c80d9a75d6ccff6f4ad1dedc6ebca4cdc4e6c544db11401ec`.

**Two independent limits.** In `helper-smoke-b`, Shared Core Smoke
passed Foundation, saved and reopened the ODT, then failed at
`ValidationTests.cpp:1890` on DOCX save. The last UI group did not run.
The test assembly lacked WriterFilter, DocxExport and FormatDetector.
The ODT-only pair remains a valid direct Kit control. Helper staging now
checks the registered implementations and their libraries before building.

For initial file permissions the unchanged group 160 client was relinked
against build B. The same synthetic bytes opened owner-read-only, writable,
then owner-read-only in one helper. All three registry Paste calls issued
intents, dirtied the session and returned positive receipts. After EditDoc,
only the writable epoch had an Undo entry and one marker in its Save a Copy
XML. Both locked copies had none. The originals were unchanged. Unipoll
therefore does not establish write access at ready. Retain the launcher
import failure before the client started, Qt QBitArray warning and
`helper-access-check-b/audit.json`
`805a00ff4c29f5701141cdf6b3d42ee9ab9594d47104de87629fee10304b039b`.

**M1-3 SEALED for the isolated helper.** At `3498e5e` the DOCX check
rejected the old assembly and the seven incomplete combinations of the
three registrations with synthetic library presence. The real build
added libmswordlo, libsw_writerfilterlo and libooxlo plus their registry
entries. All other files, including Writer, were byte-identical to the
ODT control. Keep the archive build's absent Git metadata diagnostic.
The new 47-component pair SHA-256 is
`042f28c362deaf38b6fef3c3541b3c03941e018b999c5b9222adde9d1f366ff3`.
All six load controls passed. Only the patched unipoll entered the poll.
Fresh staging matched the source used for the incremental build. Both
manifest objects rebuilt. The new helper rejected the old manifest.

Under `082510e`, manifest
`b679364e64b9fe2eed856eb9e8a43e6d4226d3d9d39d497dbc18685c92e10113`,
helper `9a846b65702065643e059a1276e79f631fcfa28fa5613c033fab2b3dd27a1706`.
Four public Kit worker results and four Modern session results matched
the 25.8 control. All four insertion cases, both copy controls, Save As
and three Shared Core Smoke groups passed without skips. This includes
the original DOCX failure path, independent ODF/OOXML file checks and
reopened formatting. Isolation and cleanup receipts were checked.
`helper-01/audit-c.json` SHA-256
`fb5f55b7c1c40ec9aa34ce1192301ff6a968542cde831c8a756b4fbff26c50c2`.
Keep the existing worker queue for this slice. No general transaction,
permissions, other desktop platforms or promotion claim. The 395 added
lines under tests/engine-loop are isolated probes and assembly tooling.

```text
ADDED_CORE_LOC: 0
ADDED_MODERN_LOC: 0
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 0
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 0
```

**Permission terminology correction.** The earlier SDK probe called its
check “medium”. At the pinned revision [XStorable::isReadonly](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/doc/sfxbasemodel.cxx#L1634-L1639)
uses the object shell's [IsReadOnly](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/doc/objmisc.cxx#L444-L447).
That model state differs from IsReadOnlyMedium, IsLoadReadonly, and a
particular view's edit permission. Preserve the original observations.

## M1-4 Model access and crash recovery

**SEALED for the isolated Linux candidate at 11d35e0.** Apply
[0002 and the controlled overlays](../engine/patches/26.8.3.1/README.md#crash-recovery-control-linux-only)
on the M1-3 sources above. The original .uno:ReadOnly success field retains
its load-flag meaning. The additive modelReadOnly field reports the same
object-shell state as XStorable. Both values must be string booleans with
the expected command identity. Either true vetoes editing for this open.
Neither false can override a view refusal. Live unlocking is unverified.

* C (M1-3) advertised and dispatched the first Paste and reported dirty
  twice on locked originals, with zero Undo and no marker in either copy.
  D (model veto) and E (same Kit plus session-owned installation URL)
  rejected both attempts before dirty. In all three runs, one helper
  opened locked, writable, locked, then blank. The two editable documents
  each gained exactly one paste and one Undo entry. All twelve copies
  and twelve independent re-exports matched their actual XML oracles.
  Group 160 relinked with D confirmed no intents or receipts when locked.
  Keep the stale-client rejection, Qt QBitArray warning and C failure.
* D exposed an existing recovery defect. After killing the helper, C met
  the enabled assertion at 1027 ms and lost permission at 1642 ms.
  D was already read-only on reopen and failed the same assertion.
  These elapsed times describe the traces only. Writer includes the
  [installation URL](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/svl/source/misc/lockfilecommon.cxx#L228-L244)
  in its [own-lock decision](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/doc/docfile.cxx#L1672-L1689).
  A different URL made the old lock foreign to the replacement child.
* E keeps the unique session namespace only after a confirmed crash.
  A separate session on the same synthetic file saw read-only at ready
  and EditDoc=false. The original session restarted with a new process,
  new epoch and no previous marker. After EditDoc=true it pasted once,
  gained one Undo, retained dirty across Save a Copy and stopped normally.
  The independent reader exported the same single insertion, all four
  cells were empty and the original hash was unchanged. No manual lock
  changes. No claim about recovery across application exits.
* E repeated the physical Tab, immediate Paste and save controls, including
  the list case. All four saved and re-exported results matched the 25.8
  control. Copy, table, lifecycle, paste recovery and Foundation test
  totals were 4, 6, 16, 3 and 8 including setup and teardown. All passed
  with no skips. Preserve the seven expected deadline or missing shutdown
  acknowledgement warnings during injected faults, the Qt GuiPrivate
  configure warning, earlier patch rejects and archive Git diagnostic.
  All three Shared Core Smoke groups passed. Only private offscreen
  sessions were used, no native IME. No full migration, release or GUI gate.

Only libsofficeapp changed in the payload relative to C. D and E have
identical runtime bytes and helper. The manifest alone cannot distinguish
the two clients. Verify the profile overlay and linked client hashes too.
Local evidence under `engine-loop-01/helper-01/`, SHA-256:

```text
libsofficeapp       6b42cfbc357054c8d275907f26a14bf68436b1c5a15123b89556ba1f324dc2cf
manifest            4d4d6e107263f15b8ed9263ad2851f157345f808ebc3b8ed888b773059615329
worker              a2aa3025447b9514b3ce388b9d8913e44253749338b43acd95d70eca20b1da4d
audit-model.json    19584f3b84083646fe5dafc6e73396beca4abdda71dea8d5e6dcf7a826b94dfb
audit-life-e.json   5fa533847759abf8f3284324fe86bf70841b7579ef072c030a27456ebb5a5d8e
audit-e.json        2a448d466547ac558d8224fb977ec6267a8ea9f8baa21b3d35cfb9cf4c02a8a9
helper-foundation-e/receipt 616791389b912141cac7b3260a8cecffc3f70e97e84e36f8f3e8da02fd1ce3f6
helper-smoke-e/out/report.json 3c17931885ead97c4c387e7b840c2937cc96de66963bdbf5840b74c0e7109e0e

ADDED_CORE_LOC: 3
ADDED_MODERN_LOC: 52 experimental (22 reader, 4 worker, 26 session process owner), 0 production
REMOVED_MODERN_WORKAROUND_LOC: 0 (avoids a delayed-input queue)
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 candidate
```

## M1-5 Writer count snapshot

**SEALED for the count query at 60d4680. Combined check FAIL on Undo.**
The 25.8 Tools and status-bar workflow (WORDCOUNT-001) reads a native
dialog unavailable in the 26.8 adapter. The pinned office structure
request opens a file separately. Document properties cannot include the
live selection. [0003](../engine/patches/26.8.3.1/README.md#0003--writer-count-snapshot)
adds a view-checked query in sw/source/uibase/uno/loktxdoc.cxx only.
The earlier E control had no such query. Build G changes only libswlo
and the test manifest. No dispatch, ABI slot, product UI or live polling.

* The first build F used GetUpdatedDocStat as in the desktop dialog.
  The saved document retained 5 words but its Asian count dropped from
  2 to 0 on reopen. The [ODF statistics mapping](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/filter/xml/xmlmeta.cxx#L85-L130)
  omits that count. Preserve this result and the first Qt include failure.
* G uses Writer's existing selection and text node counters without
  setting document properties. It read 2 words before editing, then
  5 words / 17 characters / 15 excluding spaces / 2 Asian. The partial
  selection was 3 / 9 / 7 / 2. An independent load matched the edit.
  With a locked second document open, the inactive handle returned
  an empty object. The active selection stayed at 3 / 14 / 12 / 0.
  Selection, access flags and both history depths were unchanged across
  every query. Only zero comments tested. No performance, live window,
  localization or full Writer feature claim.
* The command receipt stayed negative even though Undo took history from
  1/0 to 0/1 and the two independent XML exports changed from the edited
  paragraphs to Start and End. Control, edit and reopen exited 0, Undo
  exited 4. The driver still fails. Do not replay or infer command
  success from counts. Earlier releaseUndo / replayBoundary evidence
  already refutes the general receipt assumption. Fix the lost native
  result rather than sampling more timing variants.

Local `engine-loop-01/count-01/` SHA-256. G is the pinned predecessor for
the next differential. The test has a dedicated SVP thread, generated
ODTs, fresh roots, disabled bus and Qt Core JSON only.

```text
libswlo                    ccdfdba0d635a4d70825bbd5d2e4a9456ebbd7668695dd7c1965172b4643526b
manifest                   386f60d7340e7a44488a351e44e44cc1792970701cdc21ef8bcd97d059cab379
results-01/report.json      9b3efc1966b6cabf8b284dd0b7c3b600e813107e4a6df31d9eb4e86d73ec86dc
results-02/report.json      b3f5d1f4c4411a0b5906e2e3a7f368f4e4194e3ac94cf8a46f61ca54fb1d0c05
results-03/report.json      5a2f1350bd2be92238a6bbad5295ec3d082c6be4733e5bc8f0c52a753fa234e4
ADDED_CORE_LOC: 43 (one replaced line)
ADDED_MODERN_LOC: 0 production
REMOVED_MODERN_WORKAROUND_LOC: 0 (no UI integration yet)
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 candidate
```

## M1-6 Writer history result

Experimental source `2c0e386` on the same 26.8.3.1 base. Rollback and
[reproduction](../engine/patches/26.8.3.1/README.md#0004--single-step-writer-history-result)
use separate G and H stages. No new public ABI. The Writer edit shell
discarded the synchronous UndoManager boolean. Sfx can treat a return
item itself as success. Patch 0004 returns an item only on ordinary
single-step Kit success, preserving the conflict branch and void callers.

* Same probe and input, empty Undo/Redo then real Undo/Redo. G returned
  false four times (exit 4). H returned false, false, true, true.
  Read-only Undo stayed negative. Both exported XML pairs matched
  byte for byte and an independent reopen matched Redo. The original
  count differential now passes on H. No general replay permission.
* H changed only the Writer library and manifest. Mixed G/H client
  verification was refused. Two-step Modern history, invariants,
  save-copy, lifecycle and table checks passed (38 Qt results including
  setup/cleanup). Four plain/list exports matched 25.8. Shared Core
  Smoke passed three groups. Test-owned offscreen only. No full gate.
* **Separate P0, FAIL**. Modern typed single-step G stopped on the false
  receipt. H completed both commands, restored A1, then physical Tab
  and one paste persisted A1 = `A1 中文B1 value`, B1 = `B1 value` across
  reopen. Direct Kit on G, H and 25.8.3.2 reproduced both writes.
  Redo selected offsets 0–5. Tab extended that mark to column 1.
  Neither the 0004 result change nor IPC is necessary for this defect.
  Do not promote or use personal documents.

Under the existing `engine-loop-01/` evidence root, see
`history-01/{control-01,candidate-01,original-01}/report.json`,
`history-01/tab-01/{direct,inspect}/`, `helper-01/helper-step-{g,h}/receipt`
and `helper-01/audit-h.json`. Preserve the failed processes and XML.

```text
Writer H       e7ea13e898424d8849fd2c70ade523a5511b6a387024687a9d97a3462264166e
manifest H     2a1f8b3404dcaf630dd0143f8ef4dc568efd569a284318a3145ea86ff0a78990
history G      f8ba91e5886980c478693a303c47737c132e82303ce01b715385adefa79551a0
history H      115d9690a1e24f31be2e5affee0a11db9ab688d8aa7722d1e6f1f9f6cdb3a211
typed steps H  dbb65062c8392d567cdeee427a190f49687becde6c8a228f6a0e8f42a584f63d
direct three   a3c6e8b620571022b2fe17dfc8badd8cad02ce50fab515346914e19847880fce
audit H        beedb797468df5ef2390debcde602078f84aa9c6fd2eda10703c26d7b96ed142
ADDED_CORE_LOC: 40
ADDED_MODERN_LOC: 0 production
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 candidate
```

## M1-7 Selected cell travel

At `de02164` the [isolated Kit patch](../engine/patches/26.8.3.1/README.md#0005--keyboard-cell-travel-with-a-selected-text-range)
changes only Writer keyboard travel in `sw/source/uibase/docvw/edtwin.cxx`.
The point moved while the mark remained in the source cell. On ordinary
selected text within one native table box, preserve the selection on
Writer's cursor stack, travel without the mark, forbid row append as
before and restore the stack on failure. Ordinary unselected input,
numbered indentation and explicit table selection keep their routes.
No Qt selection inference or pre-paste timing workaround.

One binary, same five generated cases, one export and one fresh reload
per case. H wrote both cells forward, backward and with two paragraphs.
I compared text nodes and still duplicated the multi-paragraph paste.
J compares table box start nodes. Only the destination changed in all
three move cases. At the first and last cell the selection survived
failed travel and all files stayed 2×2. The first multi-paragraph probe
timed out waiting only for focus. The observed cell event carried the
new paragraph. Keep that trace and require the selected range, command
results, untouched source, XML and independent load, not a callback alone.

The actual Modern single-step history list → Tab → paste → save path on
J and its independent reload produced identical content XML with A1
`A1 中文`, B1 `B1 value`. The original plain and list cases also passed
directly and via Modern. Single-step receipts, counts, adjacent Qt tests
(38 results including setup/cleanup), and three private Shared Core Smoke
groups passed. No desktop, full application, protected range or multi-view
claim. Keep 25.8 unchanged, including its known failure.

Local evidence under `engine-loop-01/selection-01/` (failed initial
candidate and timeout), `selection-02/` and `helper-01/helper-step-j/receipt`.

```text
Writer J       c0219d3a00a9cef9e0a50cc4b796cf707a79629f6021d24a66c6478686a5189c
manifest J     e2a17cca592a12d54d7bb99e64604cd26e1aee3bd2d4434fe4db8602414bdc9a
control-01     9d6dec81a708e564beaaad48393070a15a04fd5a5600c45e44d324366576d50f
first-control  200275fae9a0613ea8929e5f2ecd5bbd46fd3c55f140983832e0c95d5d04dd51
selection-01   ebfc4c1f52d233c0e0b8a17e9fc3a0f6d5475f3208d26734887b530ffcd8db60
typed steps J  5de80655e2409c5d3c668a0efc7d90e5960a2fb9377fdc4cc4f04da5edd1d566
audit J        9b3507758abd1e0bd1821f06ee8c784cb8ab519aa5e9b4fa33781f694fe5154e
ADDED_CORE_LOC: 33
ADDED_MODERN_LOC: 0 production
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 candidate
```

## M1-8 Writer typing savepoints

Bounded experimental result at `7b1d18b7dd7a4944e6031e31f5af3491312ab6ef` on the same 26.8.3.1 base.
[0006 and replay](../engine/patches/26.8.3.1/README.md) changes the
ordinary Kit insertion grouping candidate only. The saved action is
still readable by RSID handling. No change to desktop grouping, filters
or the frontend close guard. Keep the initial compile failure in
`engine-loop-01/savepoint-01/compile-01.log`.

In a fresh 2×2 document type b, save with ownership, type c, Undo, Redo.
J's Undo returned empty and Redo reported clean for bc with b on disk.
K returned b, then modified bc. Two subsequent keys cd still undid
together. The non-owning copy control correctly had no save boundary
and paste stayed a separate action. The same strict probe failed J for
key and group, passed K for all four paths and checked all four cells in
each of 12 exports and 12 independent reopens per package. Native
`wasModified` is the flag **before** dispatch. A separate read-only
command sampled the post-Redo state. No callback used as an input fence.

Both Modern clients protected close after Redo. J failed the Undo text
oracle. K retained a conservative unknown edit after Undo, confirmed
dirty after Redo and wrote bc to a new file while preserving owned b.
Reopen agreed. Keep the protection. No overwrite, deletion, nested
group, multi-view or general clean-state claim. The ordinary and list
differentials, selected-cell travel, counts, empty/locked history and
three Shared Core Smoke groups passed. 49 related Qt results include
setup and cleanup. Missing shutdown acknowledgements and deadline
warnings occurred in deliberate crash/stall cases. Receipts under
`engine-loop-01/helper-01/` show no private Fcitx and owned cleanup.
The 25.8 baseline and promotion gate are unchanged.

```text
Writer K        23c6cf35ffd7b9e3c516ba3a8eba3ec5bd893e1e40ce20a91dc274b6f922f517
manifest K      002d41ca674e4a88feb43fd475b50647b7bf12c76d36a8b1828f7a2b8fa27150
worker K        5401a5ce0757022ef372ba3cae7a5fd364bf7fd0b044cb1cf9d430889b68becc
control J       080e7455dfe42c0205414ebcad6da9734715e8a496f345637ee4b333d3f77430
candidate K     25b1b38d8792b1c793aa7d6a4de312c72573c0e83879865577dc7dd965318d70
typed J         419f447121228e89e48cd062d23e71930c493aeada5dc7d563b89ec8b2b90405
typed K         9fdaac3de26547909f41ca7b81447943b3aa55d63ff0633b013e27881db303d3
audit K         0a68743809251ac2d9e1b8347cbdb77d0f9e308f895fd694bed99468e7f08428
ADDED_CORE_LOC: 12
ADDED_MODERN_LOC: 0 production
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 candidate
```

## M1-9 History input boundary

**SEALED only for the tested single-owner client at `e902909e4e1b3410435004814e91885b648c9f5f`.**
The selected list carries an epoch and a delivery generation. Neither
says which input the worker had processed. With K, paste a, capture
the list, type or paste b, choose the previous entry without a client
event-loop turn. Both requests were accepted, Undo removed b, and the
saved and independently reloaded A1 was a. Retain both failing exits 36.

[L and replay](../engine/patches/26.8.3.1/README.md#modern-input-boundary-for-history-lists)
use the identical Kit files. In the pinned [single-owner dispatch](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/view/lokhelper.cxx#L1272-L1292)
the worker records the last key or text-paste intent on return and sends
it with each history snapshot. The session invalidates the old menu
on input dispatch. Only a newer list for the same input and epoch can
restore availability. The association neither clears dirty nor provides
a general completion signal. Do not use it for threaded Kit, arbitrary
commands, IME, overlapping views or a multi-action receipt.

L refused both old selections. Fresh Undo returned a, Redo ab. Both
ODTs and both reloads contained ab in A1 only. Synthetic out-of-order
replies with identical labels could not re-enable an old menu. The
private live Classic test used an injected paste, disabled the displayed
entry, then used mouse Undo, keyboard Redo and verified accessible name
and document focus. DPR 1 and 2 each passed with four PNGs. This is
not black-box UX acceptance. The staged archive has no Git HEAD, so
use the recorded identity, binary and overlay hashes for attribution.

Local evidence in `engine-loop-01/menu-01/` (initial post-overlay pin
failure preserved, staged checks now verify both steps) and
`helper-01/helper-menu-{k2,l}/receipt`, `helper-menu-ui-l-{1,2}/receipt`.
K and L also differ in the manifest pin. L refused K. Adjacent Qt
results 53/53 including setup/cleanup, menu UI 3/3 per scale,
three Shared Core Smoke groups, physical/list, typing and selected-cell
roundtrips passed. Retain helper deadline/acknowledgement warnings on
deliberate stop, crash and list fault paths. No main or release change.

```text
manifest L      738cff9b57ca84b78995479bb9279d051ad7ff4b0f758395b0188cb688cb1620
worker L        676237daaaeae03a9b13c08746cc12559d8a637934a7ebbebaee9d4ee9ccbe93
menu K          2a329b59919080e381de6cc4e6f119c96acf46bcf1298cf65e13242b29259bbf
menu L          2f8b2b6e26612cead40b60f23db635374f0bfa7aa87d2184ff86304f81fe8b11
UI identity     bc50a855ad3df1b2c92c3f586875715143233b3ac57dd4b67227b3ef021c4e92
audit L         b22aef07115468e567fcc58ba167437ea5eec7e860c71c4944e982264a101726
ADDED_CORE_LOC: 0
ADDED_MODERN_LOC: 47 experimental overlay only
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 0
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 0
```

## M1-10 Writer count consumer

**Bounded, experimental.** Source `abd4fa2`. [Build the staged client](../engine/patches/26.8.3.1/README.md#word-count-on-the-pinned-single-owner-client)
on the same six patches and matched Modern inputs as L. L rejected the
request without JSDialog. M opened the window but displayed zero after
pasting ten characters. The accepted paste was followed by state, text
focus and cursor callbacks (8, 62, 1), without a tile or selection event.
The first trace flag produced no helper details. An isolated numeric
trace confirmed no refresh was scheduled. Preserve both failures.

N invalidates the visible count at dispatch return and on selection,
focus, comment or command notifications. It coalesces queued work by
live ticket and rechecks epoch, Writer view and history. The current
snapshot alone supplies values. Reuse the existing close and recovery
paths. Labels come from the pinned English Writer resource. Custom page
lengths, other locales, large-file latency and general operation receipts
are outside this result.

A second failure preceded the count request. Writer could open the
generated document with annotations removed. A single annotation added
to a blank sample made load return an empty reference. Staging only
`sw/uiconfig/swriter/ui/annotation.ui` at the official UIConfig path
restored all three documents (1, 3 and 3 notes). N retains all 217 L
runtime file hashes and adds this one resource. No Core change.
An earlier standalone parser build omitted the unstable Kit header flag.
The first local audit used a mistranscribed worker digest. The binary,
both DPR input receipts, session tests and smoke agree byte for byte.

In `engine-loop-01/stats-01/`, retain the probe diagnostics and
`resource.json`. Under `n/`, the edit, Undo and reload traces agree
with three unzipped ODT outputs and the mixed-script selection checks.
Under `helper-01/`, see `helper-stats-{baseline,m,n}`, the M diagnostic
runs and `helper-stats-ui-n-{1,2}`. Session tests 7/7 (including setup
and cleanup), schema and domain 3/3 each, both UI runs 4/4 each.
The live dialog showed 2 words, 10 characters, 9 excluding spaces for
the document and then its selection. Save, Undo/Redo text, close, reopen,
document switch and readonly passed. Eight PNGs per DPR. Retain both
shutdown acknowledgement warnings in the injected helper exit test.
The three smoke groups and selected history, cell and typing roundtrips
passed. This is controlled integration evidence, with no promotion.

```text
manifest N       95c55b34dcdc64f7a4558d1aad0a2b08fe4444f8e11001897d8b250167b540ee
worker N         3872b8a55004e1a0f9ea065b0b7deac3609d02e1914fe984335356996c2c6b92
resource.json    118fc428e9dc4c211c4a62d5b176cfe76886c3f7174171abde2f198fac05a123
n/native.json    f392caafd1963b9d8f66a32a84d75eece8cd80ec63849a101f73dcffaddd4995
n/audit.json     6384cd958e68ebc01cb22948b5f911a1d30966515a278f28c58ed76514203987
ADDED_CORE_LOC: 0
ADDED_MODERN_LOC: 120 experimental adapter and overlay (excludes generated labels)
REMOVED_MODERN_WORKAROUND_LOC: 0 production
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 0
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 0
```

## M1-11 Tiled annotations

**Bounded, experimental.** Source `ab22111`. N already passed the
comment contract, fault and Classic interaction checks. Its screenshots
showed the author and date painted over the comment. The Kit path in
`sw/source/core/view/viewsh.cxx` configures a twip map. Writer's
`SwPostItMgr::PaintTile` and `SwAnnotationWin::PaintTile` retain this map
for the recursive widget draw. VCL was adding child offsets in pixels
directly to the logical position. [0007](../engine/patches/26.8.3.1/README.md#0007--child-offsets-in-tiled-annotation-painting)
converts a size rather than a point so the tile origin is applied once.
Only tiled painting with tiled annotations in twips uses this conversion.
No new frontend state, hiding of notes or zoom change. The first build
missed the map unit definition. A reverse and reapply on a separate
copy matched both source digests. The staging comparison also detected
an empty build-created ctest directory. Only the manifest pin differs
in the staged client sources and only VCL among the 218 runtime files.
The O manifest checker rejects N.

Mouse and keyboard captures both failed the separation check on N at
DPR 1 and 2. All four passed on O. In the 75-pixel-high note, the last
dark text row moved from offset 13 to 68. In the 147-pixel case it moved
from 34 to 141. Direct inspection confirmed visible text, author, date
and anchor. Retain the separate absolute-position **FAIL**: at DPR 2
the menu case's page and note shifted right one physical pixel together.
All gaps stayed three pixels. In the page-relative body comparison
126 pixels differed near the caret/anchor, with unchanged text bounds.
No pixel identity claim, general DPI or desktop acceptance.

Both N and O passed Writer comment contracts (8/8), faults (4/4),
Classic review at each DPR (5/5). Includes the ODT author, text and
range oracle for collapsed and selected text, history, deletion, reload,
readonly navigation and stale guards. O also passed rendering 16/16
and faults 4/4, the M1-10 suites, three smoke groups, selected history,
cell and typing exports with reload. Qt totals include setup/cleanup.
Retain the helper shutdown warnings on injected comment, count and
transfer failures. See `engine-loop-01/comments-01/` for paired
measurements, page comparison, build logs and audits. The private
offscreen receipts and PNGs remain under `helper-01/`. Host bus not
observed. Production unchanged.

```text
manifest O       323c958505a06a95cccca6281df060a3a86004033ce0f25f7d2368b63b15fe5c
worker O         3730a290e2a534e879588664c6cd85c56e9ee584c48c99db6720ea74ace696b3
VCL O            8128a690a4bf2fb6827d670be868c07a826ada215df1f30f84b73efb249f8f90
audit N          9cb16be37334351ec10b9c7ccf3124b54b2af7a67a0051046891fc7b21a6f466
audit O          ab689cf015f7f7a66545f6004f5cc33beea4595d447146aeca1be798de1706fe
page.json        cdac118a446c42daa5309f6d58a23b718f5433944141f19b02ecb207232143bf
ADDED_CORE_LOC: 12
ADDED_MODERN_LOC: 0 production
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 candidate
```

## M1-12 Writer document properties

**SEALED / bounded, 2026-12-15.** Package O failed at File > Properties.
The Writer test for the filtered structure query calls the model directly.
On the pinned Kit the live query returned no data on blank, populated
and read-only ODTs. Reopening a file would miss unsaved changes.
[0008](../engine/patches/26.8.3.1/README.md#0008--live-writer-description-fields)
adds a view-bound read of only Title, Subject, Description and ordered
Keywords. The file-wide and custom-property queries are not substitutes.
Only the Writer library changed across 218 runtime files. The P manifest
verifier rejected O. Reverse and reapply reproduced both source hashes.

The control transform returned false with a void result **after writing**
all four fields to the model. Saving showed the requested data in meta.xml.
Keep the failed control (exit 4). In P, use the existing Writer
DataJson transform in the single-owner unipoll loop only. Request
SynchronMode, URI-encode the JSON once, and send changed fields only.
The worker requires two writable flags, the original snapshot, a matching
view, the exact resulting values and unchanged native history. The session
still checks epoch, preparation, intent and generation. Never replay a
failed result. This does not prove atomic rollback or a general receipt.

Source b748f25 passed seven direct controls including independent reopens,
literal %32, Unicode, duplicate keywords, clear, preservation of custom
data and body, readonly and a foreign handle. The experimental parser
rejects ambiguous keyword arrays. Retain the initial GCC header-order
failure and the helper shutdown warning on injected failure. Worker
contract, fault, lifecycle, protocol and original Classic DPR 1/2 passed.
The cell, typing and two menu controls matched the reopened ODTs.

With the P worker and the same editor used on 25.8, typing a,b,a failed
before 5e4dbc2 on both versions. The 25.8 dialog returned formatted
separators and P declined a noncanonical request. Now only edited
keyword text is formatted before the no-op comparison and submission.
Both versions passed DPR 1/2 including exact XML, no-op, Ctrl+S, focus
and readonly reopen. The 26 comparison links the P libraries with the
updated Classic case and a harness loading the checkout QML. The frozen
P staging snapshot alone predates this editor change. Both smoke groups
passed all three executables. Preserve the 25 loader and language warnings.
The final six-case family including setup and cleanup was 8/8 on the
25.8 test copy and **6/8 on P**. EPUB and generic PDF failed export.
See `engine-loop-01/properties-01/` and its `commas/` and `p/` audits.
The first 25 audit looked for per-file hashes. Its receipts recorded
the exact base and hashed diff, verified byte-for-byte against Git.

```text
P manifest       9bfe48bae71032fc9e59532abac40c9c355b5a04c9c6f22f9636a79aa076e9f4
P worker         242ba22e5baae3d7b727a8e5b481da9ab3115fe4fdbf554de7a764c3857fc6a6
P Writer         1aa4bdb16b59c1a0a1fa0efc85f3035204d13c14863858d6661842aef1a5c60f
P audit          2447f14a81c96ec502db86a279ed9c3c97d7e41cb04d9758221319745f328ccb
input audit      32d43ee0b6a1a4c564e27ab60cf440f1d82185c4833e668c814bc9877ef74e6f
ADDED_CORE_LOC: 30
ADDED_MODERN_LOC: 9 product QML, experimental staging counted separately
REMOVED_MODERN_WORKAROUND_LOC: 0 production, staged client bypasses the dialog
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 1 candidate
```

## M1-13 Writer export components

Bounded assembly SEALED / PARTIAL at `2deb901`. P and Q use the same
Kit code. P cannot produce PDF or EPUB from the two-paragraph control.
Q adds the official filters. Both outputs preserve Start and End, but
HTML throws a missing com.sun.star.form.Forms exception even on plain
text. R also includes Library_frm. The [rebuild](../engine/patches/26.8.3.1/README.md#writer-export-components-after-0008)
retains all 47 component entries, adds three and binds five libraries.
No changes to Writer filters, application format handling or production.
Rollback selects the entire earlier stage and matching worker.

R passed the export/import cases 9/9, fault cases 7/7 including HTML
after recovery (11 shutdown warnings retained), and PDF 4/5 in targeted
private offscreen runs. Eight Classic cases across three invocations
passed at each DPR 1 and 2, with 88 PNGs total. Shared Core Smoke,
schema, domain state and table history, typing and menu save/reopens
passed. These checks do not qualify native desktop or a release.

Keep the original PDF failure. The 25.8 control passed 5/5. In Q and R
only 75 DPI downsampling produces an extra decoded PPM. pdfimages lists
one RGB image and one 59 by 40 soft mask, not a second picture. Each
mask byte decoded as 255. See PDFWriterImpl::writeBitmapObject in the
pinned vcl/source/pdf/pdfwriter_impl.cxx. Do not remove the mask in Core
or count the failed test as passed. Qt 6.11.2 QTRY_LOOP_IMPL stops waiting
once currentTestResolved is true. The follow-on readonly assertion also
failed. A diagnostic Q build preserving the image failure independently
waited for the readonly state and export reply. Both arrived and the
lossless pixels and source bytes matched. Both Kits also reported the two
locked models readonly before and after direct exports. This is bounded
evidence, not a general permission proof.

Local evidence under engine-loop-01/export-01 includes the missing-service
traces, initial staging and inventory errors, build logs, image observer
and independent decoder. See helper-01/helper-exports-{q,r}-* receipts.
Retain the diagnostic run separately from the unmodified test binary.

```text
R export inputs  6b9f2e07253d6b0e9182526652869c9175532dc69ed6d5f920b238dd2aaf21d5
R manifest       ca8e15652d9f87508128d631689b5ad9a533ba34ef56780db18477c42631f05d
R worker         e99a7d41d7da39b2925d046cdf37cef39d3aad472070d7117b1d6ea65a694378
export audit     61f037c0d3ff56f0111591b994804bb9660a1f2e2acf24f9253357e528deff37
ADDED_CORE_LOC: 0
ADDED_MODERN_LOC: 0 product, 46 experimental staging
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 0
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 0
```

## M1-14 Editing after export

The original export frame showed a zero count and disabled formatting
selectors over nonempty text on both builds. In the controlled observation,
the document retained focus and the same caret. The toolbar restored
Liberation Serif, 12 pt and LMBodyA and Writer reported 7 words and 32
characters without any caret nudge. The observations at 972 and 1029 ms
are not deadlines or ordering guarantees.

At `6fd05d0`, the existing Classic workflow types X without waiting for
those updates. It checks the final paragraph, caret and anchor, selectors,
7 words and 33 characters, accessible name, focus, unsaved identity and
unchanged bytes of the source and the exported PDF. Both 25.8 and R passed
at DPR 1 and 2. No product change warranted. To replay on R, use this
test source in place of the 5e4dbc2 UI test in the disposable build.
Keep the 25.8 staging failure (missing build-relative libxml), its earlier
incomplete hash list and the diagnostic-only unused wait result warning.
The bound control retains libproxy and language warnings.

```text
engine-loop-01/resume-01/audit.json 34e4be8731af8162b6f4659a97dbb5630ffc8e8f615478171754e77b33c99672
ADDED_CORE_LOC: 0
ADDED_MODERN_LOC: 0 product, 30 test
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 0
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 0
```

## M1-15 Writer formatting differential

**Bounded step fix, advanced dialog still PARTIAL.** On both the 25.8
control and R, moving Right three times through “Alpha” kept the 12 pt
state at generation 1 while text advanced through 2–4. Both size steps
disabled. R also lost Shrink after saving 999.9 pt (generation 2/3).
The normal toolbar matrix alone passed on both. Direct tests including
setup/teardown scored 10/10 and 9/10 respectively. Keep the separate
Character dialog failures on both (unsupported tab contract on 25.8,
no JSDialog transport on R). Revisit with an authoritative property
contract or a matching control, not a positional ABI substitution.

At `84bb7fd` apply [0009](../engine/patches/26.8.3.1/0009-writer-font-height.patch)
with zero fuzz on R and rebuild Library_sw. Use the R staging command
with the new libswlo SHA below and append `--font-height`. This opt-in
stage S reads the existing Writer dispatcher slot on the owning view.
[The consumer](../tests/engine-loop/height-consumer.patch) only revalidates
a matching native size in this generation. Unknown, mixed, wrong-view
or absent responses cannot renew it. Neither the query nor the key
barrier completes an edit. Roll back to R without changing main.

* Direct Kit verified two writable views, inactive handle refusal,
  mixed and locked cases with unchanged selections and history. Of the
  223 bundled files only libswlo changed. The paired source and overlay
  are checked by the staging tools. Retain the tarball Git warning
  and interrupted build (143), followed by a two-job continuation.
* S passed the same eight Writer tests plus `fontSizeAfterCaretMotion`
  (11/11), including stale generations, mixed scripts, limits, undo
  and saved formatting. Four Classic cases passed at DPR 1 and 2 (6/6
  each). In a separate menu check at both scales, Right ×3, mouse Grow,
  Undo, keyboard Shrink, focus, Accessible and mixed refusal passed.
  Shared Core Smoke, targeted protocol/domain and the selected table,
  savepoint and history menu controls passed. No full promotion gate.
* The initial collapsed-caret probe expected an existing word to grow
  and failed on an empty selector immediately after reopen. The ODT
  retained its 12 pt paragraph. In Writer's FN_GROW_FONT_SIZE path the
  range is the actual PaM. Only the newly typed b in Alpbha or the
  selected Alp in Alpha gained a 14 pt span. Both saved XMLs retained
  the rest at 12 and the next paragraph at 18. Reopened notifications
  confirmed the ranges, but a rapid traverse still observed stale values
  between changes. Preserve the preflight fixture-name error and the
  earlier negative samples. The transient selector needs a distinct check.

Local immutable results under `engine-loop-01/format-01/height/`:

```text
libswlo 1863f363fb49fcf414f2d1c4299e49371447d038484a873ddda876d7d075e4fa
manifest 98eebff69afdcd64b587897ae7e43c578f3cf06e1ce3726b360f7a62b8dfc93e
owner-proof.json 280815229f1bd1bdca8eabae39c2030a6a0a734c49ea3ede458358bc08a19f18
audit.json 777aa5cfcfa8ede0f7f827ca0a705a119f96aa2a09bf3d3d163f621c4f6f0cb6
files.json cb87c3ceaffd8e84de78ec5eab52e5be4f9d0c140748626844a4bbd2af582124
ADDED_CORE_LOC: 29
ADDED_MODERN_LOC: 26 isolated consumer, 33 test, 26 staging
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 0 reviewed
```

## M1-16 Writer size state at range boundaries

At `6d681a7` stage T uses the S invocation with the updated
[consumer](../tests/engine-loop/height-consumer.patch). All 223
runtime file hashes match S. The only new live behavior is in the
isolated DocumentSession. A changed text generation with a uniform
active-view size can update the selector before the coalesced status
arrives. It does not resolve a pending step or provide a write receipt.
An unobserved or mixed previous value still requires native status.

* Compile the same `fontSizeAtSavedRunBoundary` test with S and T.
  S shows 14 instead of 12 on leaving Alp. T passes in both directions.
  The saved ODT contains exactly one 14 pt span for Alp, with 12 pt
  surrounding text and an unchanged 18 pt second paragraph. In two
  controlled traversals, the previous selector or step state was stale
  at positions 4–8 on S. All 16 observations match the corresponding
  native reads on T. This is not a guarantee about every late callback.
* T passed 12/12 in the direct formatting subset and 6/6 at each DPR
  in the Classic subset, including setup/teardown. Smoke, targeted
  protocol/domain checks and the M1-15 history controls passed.
* **FAIL retained** on `formattingCrashAndRestart` for both S and T.
  The stopped child cannot acknowledge shutdown. Pending command
  rejection, disabled controls and recovery protection ran. On explicit
  discard/reopen the old test expects EditDoc=false even for the same
  session. Both candidates report true following M1-4's owned profile
  change. Assertions after that mismatch were not reached. T's separate
  `check-model-open.py --restart` proved a foreign session cannot edit,
  the original owner can recover, and the resulting copy contains one
  insertion. Keep the failure for profile-policy reconciliation before
  promotion. Do not delete a lock or weaken the historical assertion.

Return to S with the consumer and assembly script from `84bb7fd`.

```text
manifest e3d562100763cf103047ac2faa311cb7d395cad8b4acf9e06c1295139731b70d
engine-loop-01/size-state-01/audit.json 67f75971681bec50263be03238264e708a50c4ee1d8a382f9ea80ae41d034f3c
ADDED_CORE_LOC: 0
ADDED_MODERN_LOC: 16 isolated consumer, 44 test
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 0
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 0
```

## M1-17 Writer paragraph controls

U at `d31f4df` adds [0010](../engine/patches/26.8.3.1/0010-writer-kit-alignment.patch)
on the same pinned Core. Apply to the isolated T tree with zero fuzz, rebuild
`Library_sw`, replace the Writer digest in the T recipe and append
`--physical-alignment`. Only `program/libswlo.so` changes among 223 runtime files.
Revert to the complete T pair to roll back. The reverse patch dry-run passed.

The Writer default is now logical paragraph start. Its toolbar uses StartPara
and EndPara. The Kit clients use physical sides. At T an initial LTR paragraph
reported all four alignments false. On a fixture with explicit left, history
and alignment passed. Its diagnostic postflight compared two different fixture
hashes and failed. The originals, variant and runtime were checked separately.
Do not infer broken history from checks after an earlier Qt Test failure.

U changes only the Kit Left/Right status in SwTextShell::GetAttrState.
It uses the paragraph direction, resolves inherited direction at a single
paragraph and declines unresolved or mixed directions. It never changes
the stored item, dispatch or filter. The four start/end/left/right probes
passed with opposite directions and a mixed selection (6/6 including setup).

* A shared input directory contaminated the first T comparison with transient
  Writer locks. Isolated copies reproduced the sidebar read-only failure on
  both readers. `1d66682` uses the generated LoadReadonly fixture. The second
  open argument only discards changes. The 25.8 sidebar case passed 3/3.
* [File checks](../tests/engine-loop/check-paragraph-saves.py) take
  `25.8|26.8 FIXTURE_DIR WRITER_PARAGRAPH_LISTS_EVIDENCE_DIR`.
  Each reader produced 12/12 expected ODTs including 115%, with no 115%
  callback. Altering only the second paragraph failed. Text, style references,
  57/114/57/0 twips and both physical alignments were checked.
* Direct suite **7/8** on each. On 25 the direction slot is disabled. U now
  passes alignment, direction changes and undo/redo up to the original
  [direction file check](../tests/verify_paragraph_direction.py), which fails.
  Both directions are explicit but fo:text-align is absent. The later assertions
  in that slot were not reached. Do not weaken the original check.
* U Classic 7/7 at each DPR with 38 PNGs each and no QML warnings. These are
  isolated test builds. The archive build reports unknown source, so use the
  adjacent pinned manifest, inputs and executable digests. Smoke and history,
  immediate Tab/save/reopen, typing and menu controls passed.
* **Cross-reader FAIL**. On U the reloaded RTL paragraph is on the right.
  The production 25 reader shows the same ODT on the left. LTR matches.
  This confirms the earlier PDF difference on screen. The incomplete libxml
  stage, auxiliary fixture driver failure, original warnings and negative
  receipts remain local. No production inference from same-reader success.

```text
Writer 6184c16f48ada427db4a617b4774628432bde7c59694c0094656ac667614a6a8
manifest f0075cb178e6945b4b77ef3128a817eae149a4f460332fc68ce2713d81cc446d
engine-loop-01/paragraph-01/audit.json eeb4a08c0c926fe5b58aadf011dd3d6afbd65475d8fdcb83ebe3198659ccca3d
ADDED_CORE_LOC: 28
ADDED_MODERN_LOC: 0 product, 104 staging and tests
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 0 pending physical versus logical status policy
```

## M1-18 Explicit paragraph alignment across readers

At `38968f7` the U runtime and executable pins from M1-17 were unchanged.
A separate Classic UI probe copied the exact two direction saves, opened
each in U and pressed the already checked physical side button once.
One Registry event and a real undoable edit preceded Ctrl+S and reopen.
The two original paragraphs were unchanged. Only the first acquired
direct right or left alignment with its existing writing mode. Both U
and the unchanged 25.8 reader probe passed 4/4, including setup and
teardown. The latter retained two runtime warnings. The 25.8 screenshot
now places the RTL paragraph on the right.

This discriminates a user-chosen absolute side from the implicit style.
Do not add a second edit to the direction operation. It would create
history, freeze a relative style and change the document. The implicit
case is still a **cross-version failure**. Keep both observations.

Local: `engine-loop-01/side-01/audit.json`
(`97578d2a9f4b6a1af0432ff03c1f3fa22cbf29a7e14836bb839529121fab6483`).

```text
ADDED_CORE_LOC: 0
ADDED_MODERN_LOC: 0 tracked, local cross-reader controls only
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 0
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 0
```

## M1-19 Writer legacy paragraph direction

In the private Kit, pasting Latin text into an empty RTL cell, or Hebrew
into an LTR cell, could reverse the direction explicitly saved by Writer
25.8.3.2. This was **not** the stock wrong-cell failure. Text and the
three empty neighbours survived. The ASCII importer calls
[AutoSetParagraphDirections](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/core/doc/DocumentContentOperationsManager.cxx#L3836).
The older files specify a direct writing mode but no automatic flag.

Candidate X adds only [0011](../engine/patches/26.8.3.1/0011-writer-legacy-direction.patch)
over U. On the paragraph auto-style path in XMLPropStyleContext, only Kit
Writer documents identified by the importer as LO_258 with direct LR_TB
or RL_TB and **no** WritingModeAutomatic get false. No post-edit replay,
text inference or layout change. This is a compatibility decision for the
25.8 producer class, not proof of intent in arbitrary third-party files.
Class A candidate pending upstream policy review. Roll back by using U's
original manifest and helper. Clean forward and reverse application verified.

* Two original controlled Writer 25.8.3.2 ODTs from direction-stock-76,
  each checked after Paste, Undo, Redo and independent reopen of Redo.
  U and V kept the direction only on Undo (2/8). V ran after an early
  return for paragraphs without frame width. W passed 8/8 but changed
  defaults in styles.xml and **failed both inherited-style controls**.
  W used Release -O3, U/V/X used -O1. Reject the generic property mapper.
* X passed 8/8 with no new automatic flags in styles.xml. The
  [reproducible synthetic differential](../tests/engine-loop/check-legacy-direction.py)
  passed 20/20 including the 12 original synthetic inputs and two
  inherited directions. Both explicit flag values, 26.8, missing metadata,
  missing direction and named styles matched U. Run the session-writer.cxx
  probe as build/direction-probe in an isolated helper stage, with the X
  manifest SHA and --legacy-direction after --physical-alignment at staging.
  The commands check actual history results and dirty state. Separate
  sessions save each prefix so the observation does not move the savepoint.
* **FAIL retained** for literal alignment identity across readers (0/8).
  The independent 25.8 reload saved end/start instead of X's right/left.
  A separate comparison to the original 25.8 control found exact direction,
  alignment and automatic attributes in all eight 25.8 re-exports. Cell
  contents matched X in all eight. No claim of pixel identity or a fix
  for M1-17 implicit alignment.
* X schema 4/4, domain 3/3, Shared Core Smoke and Tab/history, typing,
  menu and save/reopen controls passed. No native IME or full release gate.
  Preserve the initial probe receipt-count failure, build diagnostics
  (archive Git version, make jobserver and Qt private API) and failed
  wrappers separately. Only libxolo.so differs among 223 runtime files.
  Manifest and probe identities are required, not the archive's blank BuildId.

```text
base 861effc5289d539f15c4c18d1ba8579ffd78728b
X 63ce2b08e1f7d678a6b538b4ec9c5e91bcf7757838a44fc157f46d064d8aa826
libxolo.so 7e15332d9503daa34c201903cd3bb243725d718c1a1157212d9bdcc9955aeccb
engine-loop-01/legacy-01/audit.json 8e71c51d82bd02dd6b2561ac6d91c818a7f14d22bd3e2c7e29bab65aafe75e1e
ADDED_CORE_LOC: 38
ADDED_MODERN_LOC: 0 product, 192 staging and tests
REMOVED_MODERN_WORKAROUND_LOC: 0
REMOVED_DUPLICATE_TEST_LOC: 0
PRIVATE_ENGINE_PATCHES_ADDED: 1
PRIVATE_ENGINE_PATCHES_REMOVED: 0
UPSTREAMABLE_PATCHES: 0 pending policy review
```

## M1-20 Restart permission

Y uses the same 26.8.3.1 Kit and worker as X. On X, the original formatting crash test failed on edit access. A synthetic dirty discard also reopened the locked original editable (client exit 16, the first runner then hit strict zip with no output). A clean restart alone passed. The test guard at 789a9e9 disarms the resume action after killing the owned helper. It changes no assertion.

At 8848411 the staged client adds `--clean-restart` on top of `--restart-profile` and the font stage. The session samples clean, crashed and no pending save/copy/export before reset. The engine also checks actual process loss. Only then may it reuse its empty installation namespace. No old profile contents, forced unlock, worker ABI change or extra Core patch. Roll back by omitting the option. The synthetic `check-model-open.py --restart` and `--discard` checks both deny a second session. After loss of a confirmed edit the normal open is guarded, explicit discard starts a fresh namespace with read-only original, and a copy is editable. Both positive cases have one Undo, unchanged inputs and matching saved and independently reopened text and cells.

Private offscreen Y passed clean/dirty controls, the original formatting restart case, lifecycle faults 5/5, Foundation 8/8, history/typing/menu checks, schema 4/4, domain 3/3 and Shared Core Smoke. Retain shutdown warnings, formatting 10/11 and lifecycle 21/24. X reproduces missing advanced dialog, page style and Redo mismatch. Select All failed only in Y's combined run. Do not attribute all four to recovery. No full strong gate or hosted experimental CI. The original smoke report records the precommit tree and working patch. Replay matched 783 source and 224 runtime files, excluding a generated empty build directory. See `.local/m1-26.8.3-differential/engine-loop-01/recovery-02/audit.json` (196 files, SHA256 `ef9ebb16d28765bd9a91bcc340117f8401c970b79e0776d6d0188582cb310c87`).

ADDED_CORE_LOC 0 · ADDED_MODERN_LOC 102 (including probes, test guards and overlay text) · REMOVED_MODERN_WORKAROUND_LOC 0 · REMOVED_DUPLICATE_TEST_LOC 0 · PRIVATE_ENGINE_PATCHES_ADDED 0 · PRIVATE_ENGINE_PATCHES_REMOVED 0 · UPSTREAMABLE_PATCHES 0.

## M1-21 Writer selection and history snapshots

In Y, selectionReady already returned R while the session still showed the previous paragraph. The failure-preserving ODT contained RAlpha and the untouched Beta paragraph. Select All returned both paragraphs before the session had a valid selection. These two failures concern observation order. They do not invalidate the stock threaded wrong-cell failure. The test used Ctrl+Home (1028 in offapi/com/sun/star/awt/Key.idl), despite its End comment. The key sequence did not change.

At ee452de add `--command-context` to the clean-restart stage. In the 26.8.3.1 single-owner Kit the three notified Writer commands run through desktop/source/lib/init.cxx, comphelper/source/misc/dispatchcommand.cxx and sfx2/source/control/unoctitm.cxx (a real dispatch listener forces synchronous Sfx execution). The helper reads the current native context after Undo, Redo and Select All, retaining the existing table veto. No change to selection queries, frontend, protocols, or Core. Z fixed those observations but exposed stale text immediately after plain paste. Z2 reads that context too, without treating paste acceptance as semantic proof. Omit the stage to roll back. No general claim about other commands or threaded execution.

The strengthened SessionLifecycleTests snapshot the paragraph and selection inside the signal. The identical client failed both cases on Y, then passed both on Z2 (4/4 including setup). The original client now passes 23/24 instead of 21/24. PageStyleName remains missing. The unformatted paste oracle checked application, Undo, Redo, reopen and readonly. The extra diagnostic copy on Z ran after the test closed the read-only document and failed. Preserve that failure separately. The four table/history workflows, two Classic interactions at DPR 1/2 and Shared Core Smoke passed in private offscreen sessions. No native IME or full strong gate. Local index `engine-loop-01/selection-history-01/audit.json` (213 files, SHA256 `04d124bb868236ec37749cca1bb3657dd340772dd87d1353464f929b9dbb3e9c`).

ADDED_CORE_LOC 0 · ADDED_MODERN_LOC 76 (includes overlay metadata and assertions) · REMOVED_MODERN_WORKAROUND_LOC 0 · REMOVED_DUPLICATE_TEST_LOC 0 · PRIVATE_ENGINE_PATCHES_ADDED 0 · PRIVATE_ENGINE_PATCHES_REMOVED 0 · UPSTREAMABLE_PATCHES 0.

## M1-22 Writer page style status

Z2 reported word and page counts but no page style. Its Classic status test failed before the first name. Writer's FN_STAT_TEMPLATE in sw/source/uibase/uiview/view2.cxx supplies GetCurPageStyle. The 26.8.3.1 Kit table in sfx2/source/control/unoctitm.cxx has a string payload for PageStyleName but does not subscribe. The initialization loop in desktop/source/lib/init.cxx skips the slot. StatusPageStyle is a separate Calc slot.

At 1208c7a patch 0012 changes one initialization flag. Rebuild Library_sfx and pass `--page-style-status <libsfxlo.so SHA256>` after the command-context and legacy-direction options. The sole runtime binary delta is program/libsfxlo.so (`dc10758c81cd2eb11ceffa6ccbfe48d103c5b0c51c6fcd5c8dcd11e9c5ca58d0`). The Kit manifest and helper pin changed accordingly. Reverse 0012, rebuild and omit the flag to return to Z2. No change to Writer model, page layout, document filters or frontend. The gbuild source archive emitted the existing non-Git diagnostic. Exact source hashes, not that diagnostic, identify the build.

Private Linux offscreen checks passed the 24 lifecycle cases including strengthened projection assertions, Shared Core Smoke and classicStatusBarUsesNativeDocumentState at both DPRs. The latter also exercises layout, save, readonly, language and accessibility. A separate same-helper control opened synthetic FolioA, readonly FolioB and Default Page Style in sequence with distinct epochs, empty history, no dirty transition observed and unchanged files. No physical display, full gate or hosted experimental CI claim. See `engine-loop-01/status-01/audit.json`, 113 files including 16 PNGs, SHA256 `39b39dc0b24741e880dfab5ace6a91fcfb3628934ef4218a4b4a1d3255f9a275`. The first link selection and probe header compilation failures remain there.

ADDED_CORE_LOC 1 · ADDED_MODERN_LOC 29 (staging) · REMOVED_MODERN_WORKAROUND_LOC 0 · REMOVED_DUPLICATE_TEST_LOC 0 · PRIVATE_ENGINE_PATCHES_ADDED 1 · PRIVATE_ENGINE_PATCHES_REMOVED 0 · UPSTREAMABLE_PATCHES 1 (candidate only).

## M1-23 Compiled Writer

At f162f01 the real executable and helper built from the M1-22 stage with Qt 6.11.2. Use a new build directory, Ninja, Release (-O1 -DNDEBUG), LM_STOCK_LOK26=ON and BUILD_TESTING=OFF. Build libreoffice-modern and lm-lok-worker. Use the staged identity.json and runtime alongside build/. Run [the compiled check](../tests/engine-loop/check-compiled-writer.py) with this stage and its manifest digest inside the authorized private offscreen launcher at both scales. This runs main.cpp without Design Lab. Qt comes from the development system. A Qt mapping log on a build without a lib directory is not package validation.

Manifest SHA256 `8f3eedca084927c34fdcdb4d0820924e8e169ce5a3bfe07a8d6c1d00ae821ee1` pins the 223-file Kit. Both runs mapped its Writer library, opened blank and prefilled ODT documents and showed Start, Keep B1 原文 and End. Changing only the copy of the manifest rejected it with exit 2 and no frame. The first diagnostic assertion failed with empty logs. Forcing Qt diagnostics to the owned stderr restored the exact error and reproduced identical DPR 1 images. Each valid run emitted 86 null language binding errors. The first 2560 × 1640 table frame missed the lower page. Keep these failures in `engine-loop-01/app-01/audit.json`, 56 files, SHA256 `516681092ed362fa9e1c35f8fc75eb40b6bbb60f360757e49ffbcc23e5b82a95`. Admission only. No complete-view, desktop, distribution or promotion claim.

ADDED_CORE_LOC 0 · ADDED_MODERN_LOC 96 (test) · REMOVED_MODERN_WORKAROUND_LOC 0 · REMOVED_DUPLICATE_TEST_LOC 0 · PRIVATE_ENGINE_PATCHES_ADDED 0 · PRIVATE_ENGINE_PATCHES_REMOVED 0 · UPSTREAMABLE_PATCHES 0.

## M1-24 Compiled Writer lifetime and capture

At 992a514 the language controller outlives QML teardown. The queued smoke capture requires all visible tiles, with no scheduled refresh or in-flight batch. Normal render scheduling, Writer behavior and the timeout are unchanged. M1-23 and M1-24 used the identical 26.8.3.1 candidate (patches 0001–0012), manifest and worker (SHA256 `df798b160dcb4b1a9bc2fd17251999e0e1b60ac472783f249a29436b786b3f10`). The new app digest is `1b5e8f70095ffca305ae163895cc48487e6bf2b9ee1ff18328a222104e539aff`.

Reproduce on a fresh private copy of the M1-22 stage. Take only main.cpp and document/ModernDocumentView.h from 992a514 over the staged app, then follow M1-23. With testing enabled in the private copy, also apply [about-runtime.patch](../tests/engine-loop/about-runtime.patch) with zero fuzz to the shell test and run experimentalKitAboutDialog on the generated readonly fixture. The existing classicAboutDialogWorkflow keeps the 25.8 BuildId and version assertions. Roll back by omitting these three staged file changes. No Kit or production switch.

* Real app, private offscreen DPR 1 and 2. All six new and table launches (including Chinese UI) mapped the pinned Writer library without QML diagnostics, compared with 86 null bindings per original launch. The sampled blank lower page was white at both scales, previously grey (184) at DPR 2. The English DPR 1 images matched the originals byte for byte. Both negative launches still rejected the modified manifest without loading Writer. Tile coverage does not imply all command states have arrived.
* Separate Classic QML integration at both scales. The Help menu showed **LibreOfficeDev 26.8.3.1** in About with the matching accessible name. The source archive returns an empty BuildId, so no artificial ID is displayed. After closing the document, a cached identity remained diagnostic only. Both no-document languages, focus, readonly, history and file bytes passed.
* Shared Core Smoke 3/3, targeted CTest 7/7 including fixtures, protocol, history, rendering and lifecycle normal/fault. Retain four helper shutdown warnings in forced loss tests and the Qt GuiPrivate configure warning. Handoff tests 91/91, planner 16/16. The planner flags shared paths as high risk. This is scoped experimental evidence only. Full CTest, physical desktop, complete DPR, package relocation and hosted experimental CI NOT RUN. Local `engine-loop-01/app-02/audit.json` records 287 files, SHA256 `eb523855f3c4046b0c81f1d7c483f0582a4cdeeea431141c5cb5d2d7f6f38c32`.

ADDED_CORE_LOC 0 · ADDED_MODERN_LOC 130 (30 app, 100 test/overlay) · REMOVED_MODERN_WORKAROUND_LOC 0 · REMOVED_DUPLICATE_TEST_LOC 0 · PRIVATE_ENGINE_PATCHES_ADDED 0 · PRIVATE_ENGINE_PATCHES_REMOVED 0 · UPSTREAMABLE_PATCHES 0.

## M1-25 Writer character selection snapshot

Patch 0013 adds the bounded public-Kit query `.uno:WriterCharacterState` to the pinned
26.8.3.1 candidate. It reads the same merged `SwWrtShell::GetCurAttr` item set used to
initialize Writer's Character dialog, but creates no dialog and performs no mutation. The
query first proves that `SfxViewShell::Current()`, the document shell, Writer shell and Kit
view identify the same current document, and repeats the current-view check after reading.
An inactive document therefore returns an empty JSON object instead of another document's
selection state.

Schema 1 reports `fontName`, `fontHeightTwips`, `fontWeight` and `fontPosture` independently
as `uniform`, `mixed` or `unavailable`; uniform weight/posture additionally report their
boolean bold/italic meaning. This is an Engine boundary, not a frontend UNO contract. QML
must not receive the command name or Writer item IDs, and the query does not authorize any
write. Mixed scripts and unsupported item classes remain a consumer-side indeterminate state.

The final source identity is patch `1d52f418da47f14c0591e13049806f95a45bf2a69d2622d91f7bfd5ce69d2d1f`,
patched `loktxdoc.cxx` `4099cec81b68efde699d75ff60962409360163b2693c81ddeb4b3076b79ddad2`,
and `libswlo.so` `6fe1e638e6c6f3521e3b59812a9f420c335e0bbc42430bc754e6840c574098e8`.
The clean staged manifest is `37e5c016428d5a6450afe87e0fe48772e6b53f35e165ddb9ce21cbd3a84af66f`.
The public-Kit probe is `26a804781c93f56f628789a5164e20c9919adc09b1efb357f1f1007722a345d7`;
its source is `25eaf85c904aad2207fca6e0f43202230a1cd22a98b28bfac47f684fbdb75896`
and the checker is `4be4fc07ee6f74eea19179aae6a1943fd4768ddde6ecc5f6cd62e1e6c0b100ff`.

The controlled ODT (`fbc8900f305b9e615f48c50608e17759346a26425f0f7330b40df804a119338b`)
contains 12 pt Liberation Serif plus a 16 pt bold italic Liberation Sans span. Writable and
readonly runs both observed the uniform caret state, all four mixed values after Select All,
and a valid state on a second current document. Re-querying the old document returned `{}`.
Both documents retained their exact input SHA and Undo/Redo remained `0/0`. The report SHA is
`6697c2d0d3f05af5e1fdeeee14afb0674d3bce955bc18b4dd1117307fecc906d`;
writable/readonly event streams are `4a77b6bbecac9d3e636803bc9e4475a4784341a88cd973e700484d07b00bebc0`
and `f2e3c8fa7bd8a9d191177e99f844f1b2279be2f02d7f30b55e6e69965ab1b4ac`.
The private offscreen launcher used an owned bus/profile and no compositor or Fcitx.

The original M1-24 stage failed before the query after a host package update removed the
`libxmlsec1*.so.10312` ABI required by its old `libxsec_xmlsec.so`. GDB located the exception
in `SEInitializer` during `initializeForRendering`. The final stage therefore records one
same-source relink of `libxsec_xmlsec.so` (`8c5f4d4d…`) and its exact `DT_NEEDED` list; it does
not alter the immutable M1-24 runtime or copy arbitrary host libraries. This packaging-drift
evidence is not a character-state semantic failure. Roll back by selecting the 0012 stage;
the shared gbuild work tree was restored to the 0012 source and binary hashes after capture.

Modern typed transport, epoch/context publication, helper-loss behavior and any visible
Character consumer remain M1-26. Production promotion is still HUMAN / BLOCKED.

## M1-26 script-aware typed character-state consumer

M1-25 established a read-only schema, but its direct merged item-set reader did not preserve
Writer's active-script choice at a CJK caret and an attempted `SfxBindings::QueryState` rewrite
collapsed a mixed selection to disabled. Patch 0014 (`c1cc22bf…`) therefore calls the same
`SwBaseShell::GetTextFontCtrlState` method used by Writer's Formatting toolbar. The final
`loktxdoc.cxx` is `2b235442…`, `libswlo.so` is `4d6eaa97…`, and the direct controlled report is
`7253a52f…`. Writable CJK state, Latin state, all-four-field mixed state, readonly readability,
inactive-document refusal, unchanged input SHA and `0/0` history all passed. The command-success
reply for readonly `GoToEndOfLine` did not move the caret and remains explicit negative evidence;
the test records observed state instead of treating request acceptance as semantic navigation.

The staged client consumes that schema through a typed Engine message and `KitCharacterState`
reader; QML receives only existing command states, never `.uno:WriterCharacterState`, Writer item
IDs or raw JSON. `DocumentSession` correlates document epoch, text-context generation and a
monotonic ticket, validates the returned view and focused paragraph again, and clears the four
published states on timeout, malformed data, context invalidation, document reset or helper loss.
Mixed values publish indeterminate state; unavailable values fail closed; readonly values remain
readable while the controls stay non-mutating. The client patch is `e07b4a3a…`, reader
`b635719c…`, and clean stage-10 runtime manifest `818102af…` on exact upstream
`861effc5289d539f15c4c18d1ba8579ffd78728b`.

The clean 15-function Writer character contract passed in the test-owned private offscreen
session at `character-consumer-work/runs/feature-06-stage10/`. Shared Core Smoke then passed
Foundation `5/5`, commands/clipboard `3/3`, and the real Classic mouse Bold/focus path `3/3`;
the report is `character-consumer-work/results/shared-core-smoke-04-stage10/report.json`.
Neither run started a compositor or Fcitx or addressed the host bus.

Do not broaden this result to the complete Character dialog. Kit 26.8 has no usable JSDialog
transport. The adjacent `shadowAndOutlineFontWorkflow` was reproduced after all mutations and its
request-preparation rejection had `conflict=0`, all transaction fields zero and
`jsDialogMissing=1`. Preserve the first missing-fixture null dereference, the later full-suite
timeout, the independent Clear Direct Formatting Undo difference and the JSDialog failure. They
are not hidden by the scoped PASS. M1-27 may replace only the common visible fields with an
Engine-owned atomic mutation/receipt; it must not restore the removed ABI or sequence unrelated
frontend commands as a fake transaction. Production promotion remains HUMAN / BLOCKED.

## M1-27 dialog-free Character basics transaction

Patch 0015 adds one bounded unstable-Kit tail operation for the common Writer Character fields:
font family, font height, bold and italic. It does not recreate JSDialog. Core validates the
current Writer view/document, document-shell/view/selection readonly state and bounded arguments,
reads the same script-aware state used by the Formatting toolbar, applies all changed active-script
items in one `SwWrtShell::SetAttrSet`, then returns schema-1 JSON with a semantic status and
authoritative readback. Empty/zero/negative arguments mean “leave unchanged”; an identical target
returns `unchanged` without creating history.

The Modern adapter accepts only typed basic Character data. Before mutation it re-reads the native
state and requires the document epoch, text-context generation, paragraph, caret, selection type,
Undo/Redo counts and catalogues to match the prepared target. After the Core call it requires the
same context, exact readback, `Undo + 1` and cleared Redo for `applied`. A readonly or confirmed
unchanged receipt preserves history and dirty state. Malformed, stale, late, duplicate or
helper-loss results fail closed; ambiguous post-call failure conservatively protects unsaved state.
QML receives no UNO, Sw, Sfx or raw receipt identity. Only the Font tab is enabled in basic mode;
Font Effects, Position and Asian Layout remain visibly unavailable.

The final tracked source is `fbfa73cde85e753a22de3ec63f4de060324f4485`. The normalized 0015
patch is `9fb3a528e4b89b5893dc1fe622995f2aa941fb935d609b02a4df4ba92ff8bf32`;
the final `loktxdoc.cxx` is `0fd42e76273eebb44957df536128ab1a5e166bf84d4d829a4c75a85863955e70`,
the patched LOK header is `6e28268efd0ac0239c2572f1a2011f2de20f51781cd99f3b6b7e5cdb2d241f0c`,
and `libswlo.so` is `7d7b972e278c5d9307f01f4134af25897615813f25d24d898db6ca1c574662b9`.
The Modern reader/consumer/tests are `106a2126…` / `2b71b468…` / `f0eb98b7…`; clean stage-06
manifest is `4bc787890b56d17901fb7d886a01b48a468c74a8e236a2cbafe0371114a35639`.

Direct Kit report `result-direct-06/report.json` (`3bb52f14…`) proves mixed initial state, one
atomic apply and one Undo unit, identical-target no-op, exact Undo/Redo, applied/undone save/reopen,
and readonly refusal with unchanged input/history. The registered related CTest was 4/4 PASS and
Shared Core Smoke report `shared-core-06/report.json` (`3fb7c38d…`) passed all 11 assertions.
Actual Classic English/Chinese/basic/typed-size/readonly PNG evidence was generated from stage-06
and inspected. Every run used test-owned offscreen bus/XDG/HOME/profile roots, no compositor or
Fcitx, no host-bus access and owned-process cleanup.

Negative evidence remains part of the result: the first Core version allowed a readonly mutation
because it checked only the view/selection veto and omitted `m_pDocShell->IsReadOnly()`; the direct
test exposed it and the final patch fixed it. The first workflow test crashed after assuming a
different signal arity; the typed-size diagnostic dereferenced a destroyed QML item; the initial
stale-generation test raced its own posted key event; stage-04 therefore failed before the test
synchronized on the authoritative generation transition. Those were corrected as test defects,
not hidden or converted to retries.

This is a sealed experimental Engine slice, not 26.8 production promotion. Complete Character
parity, the full M1 differential gate, packaging/release and Human promotion remain NOT RUN /
PARTIAL / BLOCKED. The next batch must make this additive ABI/capability expectation explicitly
manifest-bound before adding another primitive.

## M2-1 manifest-bound Engine capability admission

The experimental 26.8 client now admits the M1-26/27 additive tail only through the existing
whole-runtime manifest. Contract `org.libreoffice-modern.engine` version `0.1`, ABI
`lok26-unstable-tail-v1`, exact upstream base `861effc5289d539f15c4c18d1ba8579ffd78728b`, and the
two version-1 capabilities `writer.character-state` / `writer.character-format-transaction` are
part of the pinned JSON. Generated client constants additionally bind the reviewed state patch,
script-aware patch, transaction patch, shared Core source and public Kit header. The validator
cross-checks those fields against the manifest's exact `libsofficeapp`, `libsw`, `libvcl`, `libsfx`
and header inventory before any native library is initialized. A stock, partial, stale or merely
nominally compatible 26.8 runtime therefore cannot reach an additive tail call.

The clean ignored stage is `engine-loop-01/engine-contract-01/stage-03`: manifest
`9ff880684b746d316d65fcb0ba388e5aba1eaa32dbab65bb276b77c7d7f64d48`, identity
`4dc9c1e313e7d0f88c3173f014d6f6f0f923a02b05f4eb3546dc0aa3c7d97bac`. Worker, backend,
Foundation and Validation targets compile against it. The pure Qt admission checker accepted the
exact runtime and rejected missing/foreign contract identity, malformed capability sets, every
wrong source/patch/header/library binding, mutated header inventory, the M1-26 partial stage, the
M1-27 pre-contract stage and a foreign ABI. It did not load LibreOfficeKit or exercise a Writer
workflow. Existing M1-27 semantic evidence remains the workflow oracle; no historical PASS was
relabelled as M2 evidence.

The first check exposed that the Core source digest was only syntactically validated and mutually
equal between capabilities. Although the whole-manifest pin still prevented a real altered file
from loading, the bounded validator was not independently self-consistent. The final stage adds an
exact generated source pin rather than weakening the negative test. A separate Python 3.14
regression showed that non-strict `Path.resolve()` no longer reports a self-referential symlink;
the runtime staging tool now resolves strictly, distinguishes an escaping link from a dangling
core entry, and retains fail-closed cleanup. Both failures remain negative evidence.

This batch adds no LibreOffice Core patch, Writer command, IPC schema, package or production
runtime. Production Promotion and the full M1 differential gate remain HUMAN / BLOCKED.

## M3-1 dedicated Writer character-state getter

Source `05ef390` closes the bounded M3 state-boundary cleanup on the exact
LibreOffice 26.8.3.1 Engine Base. Patch
`engine/patches/26.8.3.1/0016-writer-character-state-getter.patch`
(`e32a6b2ad1189b44297560162a937bd2a598f5a3a6662ade2b06ed5bd8ab1238`)
adds a dedicated `getWriterCharacterState` tail and removes the private
`getCommandValues(".uno:WriterCharacterState")` special case. The old pseudo-UNO
query is explicitly tested to return null; the helper no longer owns that private command literal.

The admitted final stage is
`.local/m1-26.8.3-differential/engine-loop-01/engine-contract-01/stage-05-character-state-getter`
with manifest `86fc3ca8373faaeeff70878ef2466e8500c167d46ae5b3d2e884aca9db1f0d66`
and identity `f90ead91ae8762a6e51e73ebcb0ac8a2830a122c21c2987bd54de566177c9530`.
It declares `writer.character-state` v2 bound to the dedicated getter while the existing
Character transaction remains v1. Admission rejects old stages, old capability versions,
wrong patch/source/header/library identities and mutated header inventories before loading Kit.

The direct state report `35ef05912ac2f4fc33771ebb88af849a4e2761b7bfdb9a7c4fca25a3b3df95f6`
preserves Latin/CJK/CTL, mixed and readonly semantics. The unchanged transaction report
`6f8fb73ccd9e2d9a7e242cbfa92e3e29b0f519a66cf7e493ac9332da6761f100`
preserves one-step mutation, Undo/Redo and save/reopen. Seven targeted Character/session/
validation/Classic tests passed; isolated Shared Core Smoke passed 11/11 with report
`ad997c6df0f34e69c69902548666c981a9afdcfd1b9b3b9d4af766f87a9995e9`.
The test-owned sessions used neither Fcitx nor host-bus access.

Negative evidence is retained: the first staged patch had a malformed hunk, the first checker
link omitted PIC/PIE flags, and patch context whitespace initially failed `git diff --check`.
Each failed before product acceptance and was corrected without weakening admission or tests.
This batch does not solve stock threaded ordering and does not authorize Production Promotion;
26.8.3.1 remains experimental and HUMAN / BLOCKED for promotion.

## M4-1 Character transaction-local history receipt

Source `ca10b6e` seals the bounded M4 receipt slice on the exact LibreOffice 26.8.3.1
Engine Base. Patch `0017-writer-character-history-receipt.patch`
(`9c8e06c18365d8c013d4b42037d0f0bcd999165533aa8cce23ff02e44427c876`)
upgrades `writer.character-format-transaction` to schema/capability v2 and records
Undo/Redo before/after inside the same `SwXTextDocument::applyWriterCharacterFormat`
call and SolarMutex scope. The patched `loktxdoc.cxx` is `eed7ac0b…` and the built
`libswlo.so` is `ed6292e3…`. The worker no longer samples generic history counts around
this mutation; epoch, view/context, ticket, readback, readonly and lifecycle guards remain.

The admitted final stage is `stage-10-character-history-receipt`, with runtime manifest
`868c51ad48db2194ed851a44d858c6f9d1958470eca146b2f3f69ea0ab23fc10`
and identity `24984b34093cc29d7ff1c426aa59f587040d1d2d4b282acc68ecac797a3a4394`.
Exact admission accepts that pair and rejects the previous schema/capability and altered
patch/source/header/library identities. The direct transaction report
`5121f9a3aff84d62b7077e16f9b4fb23c2afb52eda79d8efc911d11473cefc61`
passes applied, unchanged repeat, Undo/Redo, readonly and ODT save/reopen. Targeted CTest
passed 8/8. Exact-source isolated Shared Core Smoke passed all 11 assertions; report
`965f013f98ec26d7f78881ea6e10b63f68b9265d679a8ced661e3b6cfefda2a4`
records `ca10b6e` and a clean tree. The owned offscreen sessions used a private bus/XDG/HOME/
profile, no compositor or Fcitx, no host-bus observation, and cleaned every owned process.

Negative evidence remains: stage-07/08 had stale patch hunk lengths, stage-09 exposed a
test variable collision, and the first tracked patch failed `git diff --check` on context
whitespace before zero-context regeneration and full revalidation. The first exact-source
smoke invocation passed the stage root instead of its `runtime/` directory, failed closed
at runtime inventory, and was preserved; the corrected immutable run above passed. A full
old-stage build also exposes the pre-existing 26.8 staged-header gap for
`LOK_CALLBACK_JSDIALOG` in one table test; it is not attributed to M4.

This receipt is authoritative only for the existing Character basics transaction. It is not
a generic operation receipt, physical-key/Tab completion proof or Production Promotion. The
stock threaded-ordering negative evidence and Human promotion gate remain unchanged.

## M5-1 current Writer field opaque identity

Source `458186b` seals the bounded Stable Object Identity slice on exact LibreOffice
26.8.3.1 / upstream `861effc5289d539f15c4c18d1ba8579ffd78728b`. Patch
`engine/patches/26.8.3.1/0018-writer-current-field-identity.patch`
(`ae612d966924f24fbeb1f9ba2ff40c6e6d8fb2f6ed1ca24457eedf0d32b4f413`) appends the unstable
`getWriterCurrentFieldState` tail. Writer returns schema-1 `available`, `none` or `unavailable`;
the available form contains view ID, an opaque decimal document-lifetime identity, bounded field
type ID and authoritative readonly state. It intentionally exposes neither an address, visible
text/value nor persistent ODF identity.

The final admitted stage is
`.local/m1-26.8.3-differential/engine-loop-01/engine-contract-01/stage-16-current-field-identity-normalized`
with manifest `355059b135e7667a6e51438e839e62d0e5492ee5cdc37f6e7bfaf42398857faf` and identity
`f317a0f5c347d459a736e61e287e6aa568eb2674680df2e5b79d3b66ca70ab9e`. Engine ABI
`lok26-unstable-tail-v3` requires `writer.current-field-identity` v1 bound to
`currentFieldIdentity`, and admission rejects missing, foreign or mismatched patch/source/header/
office/writer/vcl identities before a tail call.

Direct report `a05945db1156bcec0819338d6a8e2eb3f8a333d6369535b40f68a44bea43ad3b`
uses two generated bookmark-reference fields. It proves same-field stability across repeated reads
and cursor round-trip, distinct identities, explicit no-field, identity replacement after
delete/Undo/Redo recreation, inactive-document unavailable state, active-document/view scope,
process-restart scope and readonly observation. Reads preserve Undo/Redo counts and both controlled
ODT hashes. Readonly Kit key navigation is rejected by this runtime, so that path verifies stable
immutable identity rather than claiming the cursor moved.

The normalized source builds the product, worker and selected Shared Core targets. Seven targeted
CTest registrations pass. Test-owned offscreen Shared Core Smoke passes 11/11; report
`ced1591f46c894b97369fe7c6de8b2928e2a6e8b64ea94aea7153a7e5abcce15` and launcher result
`3f0279f325cadbcc2197d70b00af552be578c730bb4ee5735da6da9a8f2cee6c` show no compositor or
Fcitx, no host-bus observation and no surviving owned process. The normalized full all-target build
is NOT RUN; the preceding semantically identical build retained the known unrelated staged-header
`LOK_CALLBACK_JSDIALOG` table-test compile gap.

Negative evidence remains: the first prototype inserted a virtual before an existing slot and
crashed from ABI displacement; two overlay attempts failed syntax/order admission; the tracked
patch initially contained context whitespace and was regenerated as zero-context without changing
applied Core sources; two stage invocations rejected mistyped `libxolo.so` hashes; the first
standalone admission checker link used an incompatible PIE mode. None was retried into acceptance
without correcting and revalidating the precise cause.

M5 is read-only. It does not execute `.uno:UpdateSelectedField`, enable the Classic action or
authorize Production Promotion. M6 therefore binds the expected identity and mutation atomically;
raw dispatch and text/value/caret matching remain prohibited.

## M6-1 identity-correlated Update Selected Field

Source `84d0100d607d11866a99b6d27f1607bc55e7376b` adds the bounded
`updateWriterCurrentField` unstable Kit tail on exact LibreOffice 26.8.3.1. The operation accepts
the M5 opaque field identity, resolves and validates that identity while holding the SolarMutex,
executes Writer's existing single-reference-field update and returns one schema-1 receipt with:

- the active view and actual field identity/type/readonly state;
- `applied`, `unchanged`, `stale`, `absent`, `unsupported`, `readonly` or `unavailable` outcome;
- Undo/Redo counts before and after the call;
- modified state before and after the call.

Only bookmark-reference fields enter the v1 mutation. Other field types fail closed instead of
guessing update semantics. Writer's existing GetRef calculation is used; the localized Core fix
updates that selected field without introducing a second Undo action. A clean document temporarily
suppresses only the update-induced `SetModified`, while an existing source edit remains dirty. The
typed helper/session path owns epoch, text-context generation, ticket, timeout, stale/late result,
helper loss/restart and document-switch resets. Generic raw `.uno:UpdateSelectedField` remains
rejected at both Session and Worker boundaries.

The final stage is `stage-22-current-field-update-final-r5` with manifest
`63830b54d46643c0d21e2e9eaf5d27cebbf179c06a36f957cc7abb94733d5b9c`, identity
`9eb2b881c7293b82293188fd6a3ebd35dcdd40b6b807895978b9f39a2f76bd18`, ABI
`lok26-unstable-tail-v4`, Core patch
`af220c09ba902762f444942ab6eba7d06cd44ba81a27544e94ee38932a607520` and capability
`writer.current-field-update` v1. Direct Core report
`1cc6d8c75acf705c8d58fa305897fc42522afd52f6fe31e290cbb98b159345cb` proves writable and
readonly boundaries. Isolated contract and fault runs pass the targeted workflow; the real Classic
Tools > Update > Update Selected Field entry passes mouse and keyboard activation, focus return,
accessible name/state, readonly disabled state and three inspected PNG captures. Shared Core Smoke
passes 11/11. Save/reopen ODT oracles verify the source and visible reference through apply,
Undo and Redo.

Preserved negative evidence includes one rejected partial-pristine staging attempt and two manual
launcher command-construction failures (missing fixture, then a relative fixture URL crossing into
the helper). Formal fixture setup plus canonical absolute paths closed those harness mistakes. The
earlier M1 threaded ordering failures, the unrelated Formula Object failure and Production
Promotion gate remain unchanged. This slice is not a generic operation transaction or a physical
key completion contract.

## M1 stock differential

**Investigation ACTIVE, production promotion HUMAN / BLOCKED, 2026-12-14.** Experiment `3faa1a8` includes the
staging tools from `6746c8e`. Main retains the 25.8 helper and packaging contract.
Do not promote, package or open personal files in this experimental build.

The [upstream tag](https://github.com/LibreOffice/core/tree/libreoffice-26.8.3.1)
peels from `80b13170fbe29d19ee0a7b8f56cc4cb7fe8bfcb2` to
`861effc5289d539f15c4c18d1ba8579ffd78728b`. The TDF Linux x86_64 DEB bundle,
SDK and source tarball matched the three SHA-256 values in the [M1 contract](agent/STATE.md).
The four vendored headers matched the source archive. The unpacked versionrc and live
BuildId agreed. Tracking observations only were `libreoffice-26-8` at `a6d4a510875fc7c6d46dc1c4eb7a9cae3578a798`
and master at `00068ba390a07c8bdd2765d34564dc274e01a996`.

Ignored evidence lives under `.local/m1-26.8.3-differential/`. The index
`differential-index.json` has SHA-256 `ddde27bb7037e335a6e293449cdf4d66056fe6d86b0580bcb035c31e7d3d53d3`.
The previous `differential-index.before-permission-order.json` has SHA-256 `33e162cbf91c6809bc2486148eff0b8e7d453e38dc3a88d46fdbc4437d42dd25`.
The previous `differential-index.before-permission-path.json` has SHA-256 `6927a791545fe3801515ae4cb08e96ad8e38931840627402dc47221944e4ba05`.
The previous `differential-index.before-permission-restart.json` has SHA-256 `3e0d0fc517fa20e0f6e5acd0a79a7244acc8ebb8e12e46ae19c42bffea5da5da`.
The previous `differential-index.before-permission-authority.json` has SHA-256 `0d1d04ed5521260a99de59f7ffc3533e87df5c6f01d0f52ca661b599c4443f52`.
The previous `differential-index.before-permission-switch.json` has SHA-256 `bc913362051413090d4bd548f9fd134a78a8d215b9bb71064aceddcac77f86da`.
The previous `differential-index.before-permission-observer.json` has SHA-256 `c68aae6739c41484857a5641b4265a31fd2610e0346e28c5eada6c4c8799bc50`.
The previous `differential-index.before-recording-switch.json` has SHA-256 `ec3faed868c94f85781f22872b2d48201c4138e544b987d171573701486b77f6`.
The previous `differential-index.before-preinit-loop.json` has SHA-256 `13d2942379578a4420ba053e9483c0d9a1d3d3d000de1337d5170cf5ce7bfff9`.
The previous `differential-index.before-stock-return.json` has SHA-256 `66ecda5d83c263b35197b28a6d5f4467a839077f16a9e68cac3077a418ea8a41`.
The previous `differential-index.before-prefix-proof.json` has SHA-256 `c2dfdae8643b796085a59990b498c1dce640e7e0bf515ba5899a50e9887318c5`.
The previous `differential-index.before-return-proof.json` has SHA-256 `9fefc2ba78eda0230e6af04278dc6592937b181886dd51f0a507ca0a359945e4`.
The previous `differential-index.before-return-undo.json` has SHA-256 `bc22a5a41967fa7a77fcc68a53e065c5dc9a82b00e203eab718cb337a9982705`.
The previous `differential-index.before-occupied-session.json` has SHA-256 `7cf46a193b7300a775e2ea3aa648e4fe89955d8f75a2b57932cb4b9e4d9fdace`.
The previous `differential-index.before-occupied-stock.json` has SHA-256 `0fe0a7048fcb952fb8dbad6a5f9cdb8a6949c2538362bf3835fec260c8f2cee4`.
The previous `differential-index.before-typed-history.json` has SHA-256 `ed43ebe44746c076c08385fde2f3afba11a427e89a0e886e67b667020a893e31`.
The previous `differential-index.before-receipt-history.json` has SHA-256 `7365c8438f2d080cc2ba456ffa33a9761d1eba5bbfe8ee96c81afa0c2a71e082`.
The previous `differential-index.before-rapid-history.json` has SHA-256 `83e1b495bba8a7944d95f60f10dab91899161feb8c50d02d8e386270aa8184da`.
The previous `differential-index.before-rapid-effects.json` has SHA-256 `54d0968a039bf6eec3b7688cda2ffce69fe0323086f67eb1b5fc429463b41c06`.
The previous `differential-index.before-rapid-storage.json` has SHA-256 `e7b334322223ee2acf1915b96d06103a78f229335afcb427eaaf3c4b157f7daa`.
The previous `differential-index.before-typed-storage.json` has SHA-256 `9c6f81033bdfce3403041cd400c705d8091d1ef21507daef37788f03bc67b9cf`.
The previous `differential-index.before-late-storage.json` has SHA-256 `93bb91ad74165f0830fbcd247509fdd879a12cfd1058f0a59e5829634cad8c48`.
The previous `differential-index.before-late-save.json` has SHA-256 `53565d060a8714d43681c11661a5ccb62f30ebc5ae06095d597fab07bbe532de`.
The previous `differential-index.before-copy-receipts.json` has SHA-256 `170076642519a32e48bddfa4f7617008300311d86250ebd819dfa34c04980237`.
The previous `differential-index.before-storage-guard.json` has SHA-256 `593a19369cb2570f8b887eee2103f0946845c4914a200b8d25ff1da17cd43cfd`.
The previous `differential-index.before-session-refusal.json` has SHA-256 `36048ba8e73d188e9a2667759a42f194a4f94b979c1b7aabd9465b12b1de005d`.
The previous `differential-index.before-frame-admission.json` has SHA-256 `a2a2f6a0c7a7adf8913213b771d9e4b3817c5b2b7d975f7b1c9b3f6f047940c3`.
The previous `differential-index.before-modify-storage.json` has SHA-256 `adb233e6dbf7d3460c57c443687295ff4d3700adedf85e3f23dc62895b5500e3`.
The previous `differential-index.before-storage-refusal.json` has SHA-256 `38dc3abff3c739c36562b6a8938518f400ed837b2c3457736a0a346abb1f6a39`.
The previous `differential-index.before-save-revocation.json` has SHA-256 `2e522efcf385f9a34c99eeb56dc88d3f53784cc2c689e73c22fbc0adbdbcdb50`.
The previous `differential-index.before-copy-admission.json` has SHA-256 `2f1ed4e4c7e4f7e3213328f09e05b96eba0d71cf272fb07f35a9b9bbea9389bb`.
The previous `differential-index.before-save-first.json` has SHA-256 `b7d21d72757771b0f675f43e019151c1bb14432a56a216f155b9b1bac9fe75b3`.
The previous `differential-index.before-same-file.json` has SHA-256 `bc8af4de428f603606577eec653e755100b13910422b0b79d69f26485595ad9e`.
The previous `differential-index.before-storage-window.json` has SHA-256 `714f56458ecd0ca09648085f914d14bec5ac877fdf9b19c5954d18164070d614`.
The previous `differential-index.before-direct-nested.json` has SHA-256 `223fb8f756ce8871254541443a7b08a74189e5d82a9d4b4b6992d018a5d030e1`.
The previous `differential-index.before-paste-disabled.json` has SHA-256 `86f830f2235b0a5f57a6712a35a045344c0cb785da870b53c215a2b2744f3de0`.
The previous `differential-index.before-accelerator-gate.json` has SHA-256 `34cdcda764a5f80172a5c7dfb04acc3932f18bb2f3c2907db909260187f47024`.
The previous `differential-index.before-queued-save.json` has SHA-256 `e783946c25e1ea84979480533f122e055b43f1c59cb84dddeca7839621b152f0`.
The previous `differential-index.before-table-cross.json` has SHA-256 `0641e9454c384f35f57ba49a0c3efe54335c44553b3f74c09df7063286a62908`.
The previous `differential-index.before-savepoint.json` has SHA-256 `eb7c87c53203508252cde67795b10662007b5620614953dd5a03aaf7df542c2f`.
The previous `differential-index.before-history-menu.json` has SHA-256
`f73359dd8bc43a564956dc95f2858932a1d9f0983b26211219c21e823289ddff`.
The preceding `differential-index.before-release-history.json` has SHA-256
`0df627b859d93ee893126bfc9f091bf93fda2758174f07a40437902e60b8dcc7`.
The preceding `differential-index.before-signed-control.json` has SHA-256 `dc06ca425f48674653b790a04911b8a0baad19f35012ae9d9e6581603c95a5ac`.
The preceding `differential-index.before-publication.json` has SHA-256
`146ba256722bd65cbdc9ac42579bbb0dda2c839cde6622f10c9c9c7c4d5b74f7`.
The preceding `differential-index.before-long-table.json` has SHA-256
`016194369f6a86f43430604572b00152f30f8afddcf925499803963c98fd3c75`.
Previous snapshots `differential-index.before-input-tail.json` and
`differential-index.before-paragraphs.json` have SHA-256
`05b39747315d1daf2073a3612da9b782d2f0c8d7417abfac147f4a02317c1295` and
`60c79f217f7ce073bae613db8aad56c90a0c30c53a1a46a21e9f5ed9b5120cfd`.
The previous `differential-index.before-image-wave.json` has SHA-256
`116f7f36ba9e3fd7ca524f27676977163a7047d13ae5c32b5a1e70e78a3890e6`.
The previous `differential-index.before-save-order.json` has SHA-256 `0bfb99617803ad13006961e0bbcb34720ee3917bedf916d40783e03ad7d7b112`.
The previous `differential-index.before-loop-edit.json` has SHA-256 `a59267b96444b7634a61fdcf174210d66a85f349633e8d77612fc951a0f79337`.
The previous `differential-index.before-dialog.json` has SHA-256 `3539f900d72a8d600ef0ca81188fc5c70e20b2e91ab338a43132f85e8e81fca9`.
The previous `differential-index.before-history.json` has SHA-256 `6ca742881bc35d6ebd5b2eaf4532cb2f461730118074a03931a37b142f44a77b`.
The previous `differential-index.before-closure.json` has SHA-256 `af0eacd9c6d0b5f3b2e584f929202cd7f3c70a99c173b7e556246f5ee5a3720f`.
The previous `differential-index.before-occupied.json` has SHA-256 `c64b665709f02c978fa6b1030b1368d15e64344e2ad28c3797484e5892b16039`.
The previous `differential-index.before-save.json` has SHA-256 `acf7a098820856500e68c54e3a582bcd16cbc6d91b2da3b9991ce72e30576bc9`.
The previous `differential-index.before-session.json` has SHA-256 `8b9a1a6a2ec1bc6f3060d84ed2f39014f25a2493eec5278649c582ab5dfa668e`.
The previous `differential-index.before-sequence.json` has SHA-256 `a6aea9952fb3a3951bd0a2e2b0831404cb7a153aae2646fa41ac7866d727a60a`.
The previous `differential-index.before-loop.json` has SHA-256 `50e4d4169f7454e447aaeab977914ee4e83e2c7f3cf91c5e02c5421fb9fe1df6`.
The previous `differential-index.before-payload.json` has SHA-256 `bec9257cb30b96b8900cc5c8595c009d8d5885b8713589da9933a24d2300bf69`.
The previous `differential-index.before-pump.json` has SHA-256 `1cad438efc86e145881a52bbe2fc7373adef41f5907523db482f653bb8098f28`.
The previous `differential-index.before-lifetime.json` has SHA-256 `8912aa5d2a304a5c765de6e712ca96efce13a7180fa92cfdd1da7d4c6c3a0677`.
The previous `differential-index.before-claim.json` has SHA-256 `44145dc51003f5e4b683271ba9ff4a139839755aa61fe00b48f13f671b734b86`.
The previous `differential-index.before-intent.json` has SHA-256 `d221975c2a3c6a16bf92ed204492f0d0c232e233ad792cc1161695937d094416`.
The previous `differential-index.before-defer.json` has SHA-256 `fc0fac3e7f2566bc6768f3cc3264d05725862c0913e7ed84c5e57e3b6fee4b04`.
The previous `differential-index.before-thread-order.json` has SHA-256 `43841c2c67564025e94d9e4e0669a1e133e5543cf2668139bd7e04f98e6a8b29`.
The previous `differential-index.before-receipt-channel.json` has SHA-256 `ae81f3224e1764b1b6e56548b66cf005a8e085ac5cd2c6c504739c4fb41f42c1`.
The previous `differential-index.before-focus-receipt.json` has SHA-256 `b4c6949fd05a048f1a3a7ac6f87aeef4c0fc50fa7dffd3ef544142768b04134d`.
The pre-focus index `differential-index.before-focus-audit.json` has SHA-256 `e0a60f29287aaacc7427668e6b13cbbc40dfe0f33372b35d4c9e6e33b41864e0`.
The preceding `differential-index.before-stock-ordering.json` has SHA-256 `30bee135c5541e701152ae0828112ee11ac015228e4aae552c62c5ad177391de`.
The original `differential-index.before-cell-ordering.json` has SHA-256
`ea19a0ac6057ef232ee807cb0cdfbbb24c78e5df01c782b56276b3ba9f8ee7a4`.
The final read-only `staged/libreoffice/manifest.json` has SHA-256
`f1c7502a4c4f798e1ad29136f3c07fcb678db7f2c4c4c5600c7a6fba39f8cc9d`.
The first stage under `.local/staged-runtime-26.8.3.1/` recorded the original
unipoll probe setting. Both inventories match across 13,946 files. The merged Core
digest is `c26bba443113346b1116cae5db5eebe6552e29799f74bd5f8866b2e3cacfa5d7`.
Strict staging failed on libofficebean.so → libjawt.so. Development-only staging
retained this unresolved dependency across 205 ELF checks. The helper also logged
a libcurl version warning from libproxy. No release qualification.

| Classification | Evidence and boundary |
| --- | --- |
| ENVIRONMENT_BOUND | The sealed TDF 25.8 oracle and local M0-T index were unavailable. Dev f48bd21 gave one poll and 6/6 selected Foundation results on the earlier comparison build. Python 3.14 exposed a pre-existing symlink-loop check failure. The isolated tooling passed 26 cases with strict resolution. Main still has the old check. |
| UPSTREAM_CHANGED | Office/document sizes changed from 208/640 to 216/632. Accessibility slots moved from 560/568/576 to 552/560/568. JSDialog disappeared. The candidate guards all 15 paths, including eight previously unguarded dispatches. The initial end-to-end check covered only Word Count. See the separate IPC refusal probe below. |
| NEW_BLOCKER | Stock unipoll returned with zero polls. The isolated debugger saw InitVCL before ImplSVMain and no ImplSVMainRun. Compare [initialization](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L8396-L8405) with the [already-initialized return](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/vcl/source/app/svmain.cxx#L189-L200). |
| PARTIAL experiment | The threaded probe saw 17 callbacks off the owner thread. The worker queued owned copies and checked epoch on receipt. The early development build rendered the controlled ODT in `writer-first.png`. No final-build visual claim. Embedded Math requires the original poll teardown barrier and was guarded. |
| PARTIAL recovery | Undo/Redo first failed with unknown graphic selection. Immediate registration observed native EMPTY while 3/100 ms delays missed it. Earlier subscription preserved the unknown-state guard. An intermediate Word Count test expected the worker error at the session layer. Final checks cover both messages. Isolated offscreen `contract_final` 12/12 and `fault_final` 6/6 include setup/cleanup. Timing independence remains unproven. |
| NEW_BLOCKER | `table_first` 5 passed, 1 failed. `WriterTableStructureTests::tableNativeCellContextRejection` line 79, log SHA-256 `eceb166a06dd59186b995bbf185545670892c2f88f4ce70b7df5132731a02849`. |

The test created a 2×2 table, saved the blank table, undid/redid insertion,
pasted `A1 中文`, posted Tab down/up and immediately pasted `B1 value`.
The second paste reported success. The paragraph returned `A1 中文B1 value`
instead of `B1 value`. The assertion stopped the test before the filled file
was saved. That original run alone could not establish persistence.

**Controlled follow-up, 2026-12-13.** The same threaded helper and generated
input produced both outcomes. All four immediate pastes and saves reported
success. In `immediate-a/c/d`, A1 contained `A1 中文B1 value` and B1 was empty.
In `immediate-b`, A1 contained `A1 中文` and B1 contained `B1 value`.
These are observed cases, not a rate estimate. A separate instrumented helper
reproduced the wrong write immediately. Waiting for a fresh B1 status before
pasting in its paired control produced a correct file. The two original-helper
controls waiting for a new focused-cell callback timed out before pasting.

For all six completed writes, independent ZIP/XML reads, a fresh helper and
profile reading both cells from the filled ODT, and a new ODT exported after
reopen agreed. Undo removed the second paste alone and Redo restored its
actual target, despite `success=false` on those UNO results. The worker's
focused-cell cache stayed at A1 before save even on correct writes. All six
retained the focus deadline failure. See `cellOrdering` in the index and
`cell-ordering-01/{reproduce.md,summary.json,SHA256SUMS}` for the raw paths.

[Writer posts keys asynchronously](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/uibase/uno/unotxdoc.cxx#L4009-L4013).
In threaded mode [VCL queues the event](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/view/lokhelper.cxx#L1273-L1310)
while [paste dispatches a command](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L6180-L6207).
The traced worker returned from both posts before entering paste on the same
thread. For Tab, **completion semantics unavailable**. Neither the paste result
nor a later B1 status proves the target at mutation time. Exact VCL processing
order and upstream responsibility remain unproven. Promotion requires a
demonstrable ordering guarantee at the point of application. A sleep or
synthetic selection event cannot establish that guarantee.

### Stock-only reproducer and M1 dependency pull-forward

The [standalone reproducer and unsent issue draft](../tests/stock-lok/README.md)
at `1219230` removed Qt, helper, IPC and cached cell state. In four fixed
trials with the same binary and generated table, trials 1, 3 and 4 put both
strings in A1. Trial 2 put the second string in B1. Each saved XML agreed
with the XML exported in a new process and profile. A separate notified
`.uno:Paste` also reported success while writing to A1. This isolates the
risk to a stock call sequence. It does not establish a violation of a
published API guarantee.

On this pin, Writer reaches `GoNextCell` during key handling. The posted
event can still be pending when the caller enters paste. [Dispatch with
notification](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/control/unoctitm.cxx#L620-L657)
can force synchronous execution of that command. It provides no receipt
for a previous key. A separate SDK experiment used the unpublished
[AsyncCallback implementation](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/toolkit/source/awt/asynccallback.cxx#L83-L108)
to post a ticket on the VCL queue. Its acknowledgement also arrived for
a missing key and a double key. Checking B1 and then pasting in a separate
call was unsafe. An injected move to A2 persisted the text in A2.

At `f954c76`, a detached table cursor resolves the intended cell before
Tab. One VCL callback checks the ticket, deadline, single view, model,
controller, table, collapsed cursor and cell identity immediately before
calling paste. The forward case wrote B1. Omitted, doubled and interposed
keys each withheld the second paste. Save and fresh reload agreed for all
four. This is a single-view diagnostic, with no proof against nested
dispatch, no stable SDK lifecycle guarantee and no general key receipt.
Early secondary-context teardown produced a SIGSEGV and, in a separate
ordering, DisposedException. The disposable spike retains that context
through document and office teardown and terminates on ambiguous lifetime.
Do not use this policy for user documents.

The worker-09 overlay passed the table suite (6/6 including setup and
cleanup). Fixed-table, inserted-table and inserted-table with prior insertion
Undo/Redo all matched the four XML oracles (filled, Undo, Redo, reopen).
Only the last hit the focused-cell deadline (exit 12). The state label
reported B1 but callback 67 for B1 was absent in that epoch. Column data
was withheld. The previous worker-08 foundation 12/12 and fault 6/6 apply
only to that earlier build. The libcurl/libproxy version warning remains.
See `stockOrdering` and `stock-ordering-01/{final.json,summary-all.json,reproduction.md,SHA256SUMS}`.
A paired logging control (`stockOrdering.focusAudit`) retained exit 12
and exit 0 respectively with and without the initial history cycle.
In epoch 77, only the first cell callback (sequence 22) arrived in the
history case, despite the B1 state label at sequence 84. Without the
cycle, callbacks at 22 and 53 reported A1 then B1. [Paragraph focus and
caret changes take different paths](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/view/viewsh.cxx#L1399-L1507)
and [LOK can coalesce pending cell changes](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L1960-L1986).
The requested SAL logs were absent. Where the event was lost remains open.
No Core patch, runtime switch, issue submission or new milestone.

**Follow-up at `28b9752` (dependency pull-forward).** See
`stockOrdering.focusReceipt` and `focus-receipt-02/{final.json,reproduction.md,SHA256SUMS}`.
The plain immediate case again persisted both strings in A1. In a separate
[posted-key control](../tests/stock-lok/focus-history.py), B1 held `b` after
insertion Undo/Redo, despite missing callback 67. An explicit table exit
before Undo restored the notification in the control. Do not move a user's
cursor as a workaround. A diagnostic accessibility listener saw the old
table disposed and the replacement B1 focused. Querying the old parent
threw DisposedException. [Disposal](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/view/viewsh.cxx#L1162-L1169)
does not clear the last table used for [ancestor traversal](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/view/viewsh.cxx#L1285-L1339).
This supports a stale reference hypothesis. No internal throw stack was captured.

A same-cell intervention persisted `occupiedB1 value` under the old guard.
The new blank-cell precondition preserved `occupied`. One forward and four
rejection controls matched both exports. A [modify listener](../tests/stock-lok/spike/check-reentry.py)
ran inside paste on the VCL thread. Moving the caret to A2 there still
returned native success with B1 written. The spike reported uncertain
effect (11) and never replayed. Only the observer control confirmed B1.
One event-loop turn cannot guarantee atomicity.

Overlay `receipt-02` on `3faa1a8` passed table 6/6, selected Foundation
12/12 and fault 6/6 including setup and cleanup. Retained 23 libcurl warnings
and six shutdown warnings in fault cases. Fixed, insertion and insertion
history each matched filled, Undo, Redo and reopened XML plus reopened
native text. Insertion history **still failed** the focus deadline (12).
All 29 launcher receipts include cleanup checks. The diagnostic accessibility
hook and SDK listener are excluded from this helper. No general receipt or
production recovery guarantee follows.

**Receipt controls at `b1534b9`.** See `stockOrdering.receiptChannel`
and `receipt-channel-03/{cut-summary.json,final.json,reproduction.md,SHA256SUMS}`.
The injected helper on the previous overlay started with A1 filled, B1
empty and a clean DocumentSession. A confirmed paste persisted B1. A
pre-dispatch rejection left the clean document unchanged. Exiting just
before paste (90) or after exact native B1 readback but before reply (91)
left dirty and recovery set. Both ordinary reopens were blocked. After
explicit discard of each disposable session the new helper received no
paste. The unchanged original and its re-export had empty B1. This verifies
protection against silent replay, not recovery of unsaved text.

The [command comparison](../tests/stock-lok/README.md#can-a-command-result-prove-movement)
checked seven actual cell identities on each channel. Previous at A1
and previous at B1 produced identical Kit success and result fields.
The [no-argument dispatch path](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/control/unoctitm.cxx#L712-L740)
can succeed with a false result. [Kit serializes the type but omits boolean values](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L484-L509).
The SDK [DispatchHelper](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/framework/source/services/dispatchhelper.cxx#L108-L162)
preserved both values on this build. Explicit navigation bypasses parts
of Writer key handling and grants no receipt for an earlier physical key.

**Physical Tab with synchronous SDK paste.** The disposable diagnostic
derived from `b1534b9` is indexed at `stockOrdering.threadOrder` with
`thread-order-04/{raw/order.cpp,reproduction.md,final.json,SHA256SUMS}`.
It stages a private Kit clipboard, posts Tab down/up and immediately invokes
SDK DispatchHelper with `OnMainThread=true`. Only the calling thread and
inclusion of the two [Kit paste arguments](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L6180-L6207)
vary in the instrumented matrix. Text was read from both XCells before
the final queue marker. XML and fresh-process re-export agreed.

| Caller | AnchorType and IgnoreComments | SDK state / result | Cell on return → after marker | Persisted second string |
| --- | --- | --- | --- | --- |
| Outside VCL | Both | FAILURE / void | B1 → B1 | B1 |
| Inside VCL callback | Both | FAILURE / void | A1 → B1 | A1 (wrong) |
| Outside VCL | Neither | SUCCESS / void | B1 → B1 | B1 |
| Inside VCL callback | Neither | SUCCESS / void | A1 → B1 | A1 (wrong) |

[The synchronous executor](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/vcl/source/helper/threadex.cxx#L42-L65)
posts from another thread but runs inline on the main thread. The threaded
key path still queues Tab. In `typed-inline-bare` the dispatch succeeded at
sequence 16, the cursor was A1 at 19 and A1 already contained both strings
at 20. By 26 the cursor was B1. [Writer performs paste](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/uibase/shells/basesh.cxx#L379-L410)
without supplying an operation-specific result. The Sfx argument and
no-argument paths above derive success differently. Do not remove parameters,
retry on FAILURE or treat a main-thread call as a key receipt. Both initial
runs and three matrix runs returned nonzero. This rules out an unconditional
barrier and does not establish a guarantee for the external caller.

**Separate the write effect from the key receipt (M1 dependency pull-forward).**
The local `stockOrdering.deferredPaste` entry pins the 20 cases under
`defer-05/{reproduction.md,results.json,SHA256SUMS}`. Eleven launcher exits
were nonzero, including expected rejections. Four cases used the same SDK
diagnostic binary (`0bc4753220d6c19a739660ff420808ee16aacf292fcc60624b0317acc0ba2066`).
Each posted the real Tab on VCL. Within each argument pair only the second
callback changed, from direct invocation to an AsyncCallback queue entry.

| Paste dispatch | Direct call inside the first callback | Separately queued call |
| --- | --- | --- |
| Both Kit arguments | FAILURE, combined A1 | FAILURE, correct B1 |
| Neither argument | SUCCESS, combined A1 | SUCCESS, correct B1 |

Live cell objects, saved XML and the fresh-process re-export agreed. In
all four cases the eventual cursor was B1. A fresh extraction and build
of the local controls bundle produced a distinct executable. Its queued
bare case reproduced both XML hashes with the same input and Core.

The single-view guard withheld the dependent write for a missing or extra
key, stale ticket and expiry. A duplicate callback produced one write.
Moving to A2 inside a modify listener yielded an uncertain result after
the write. Never replay it. In three further groups, deliberately omitting
Tab and independently navigating to B1 gave the same confirmed write and
XML hash as a real Tab. This disproves key attribution by target identity.

The document controller accepted XKeyHandler registration. No press or
release reached it in the two groups instrumented from different calling
threads. The [frame interception path](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/view/frame2.cxx#L136-L144)
uses PreNotify while [Kit delivery](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/view/lokhelper.cxx#L1186-L1233)
calls KeyInput/KeyUp directly. Even an ordered [event list](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/vcl/source/app/salusereventlist.cxx#L65-L104)
can drop events for dead frames. The tested stock path still lacks a
completion receipt tied to the original key.

**M1 helper intent admission (dependency pull-forward).** The local
`stockOrdering.intentAdmission` entry binds the test source `dd67d27`,
the `3faa1a8` worker base and `intent-06/{results.json,bound-results.json,
reproduction.md,SHA256SUMS}`. Two groups of seven private helper cases
used a clean generated ODT already containing A1 text. Every output was
inspected by cell, reopened by a fresh plain stock process and inspected
again. Original bytes matched the fixture. Both probe builds retain a
Qt QBitArray compiler warning.

In group one, the target-only witness allowed paste after two injected
SDK moves B1 → A1 → B1. Invalidating the ticket on those same moves
prevented dispatch. The first permit nevertheless accepted request 14
in place of 13 in a separate fault test (`prior.log`, exit 1).
The second group used [PastePermit](../tests/stock-lok/spike/PastePermit.hxx)
in the isolated overlay (worker SHA-256
`bbc937ad4f1f5318930c10eb5e093bc5cbae49746568c85b2da4a59bca9ab70a`).

| Injected case | Observed dispatch and durable result |
| --- | --- |
| Normal or new epoch after opening another fixture | One write to B1 |
| Consume the same ticket twice | First authorized, second refused, one write |
| Return to B1 after two moves, exact deadline, deliver request 2 for 1, or supply the prior real epoch | No native paste, clean rejection, no Undo entry, B1 empty |

These are controlled fault injections before SDK submission. The epoch
substitution occurred inside the probe after an actual document change.
The duplicate exercised permit consumption only. No spontaneous IPC
substitution or duplicate was observed. Once submitted, the worker cannot
infer cancellation or consumption from final cell identity. The
[pinned event handler](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/view/lokhelper.cxx#L1186-L1221)
can return on disposal before key delivery. A future receipt must distinguish
that outcome from completion and from a lost reply after dispatch.

**After enqueue, before paste.** A separate Qt-free SDK experiment
at `0ae77d9` shares one non-reusable atomic decision between the caller
and the VCL callback. The callback checks target and content before
claiming permission to call paste. See `stockOrdering.queuedClaim`
and `claim-07/{queued-claim.zip,results.json,reproduction.md,SHA256SUMS}`
in the same local evidence directory.

- After enqueue, after checking the target, with a duplicate callback,
  and in the concurrent caller sample, cancellation won. There was no
  native paste call. B1 stayed empty. Preserve four probe exits 10
  (launcher exit 1), since the original reader still requires B1 text.
- In the concurrent trace VCL enqueued at sequence 15. The other thread
  requested cancellation at 17 and won at 18. VCL checked the target at
  19 and withheld the write at 20. Either winner is possible.
- Cancellation after claiming execution but before calling Kit already
  lost, as did cancellation after readback. Both wrote B1 once, as did
  the forward and duplicate delivery controls. The fresh process export
  agreed with saved XML for all eight cases.

This scopes the no-dispatch guarantee to a winning cancellation. A loss
alone cannot prove mutation. All callbacks drained before destruction.
The controls never released a live document early. There is no general
lifetime guarantee, key acknowledgement or production change.

**Cancelled jobs and document lifetime (2026-12-14).** The previous
diagnostic entered target lookup after winning cancellation. In the
instrumented single callback, cancel won at event 16 and document access
and position read followed at 19 and 20. The duplicate control also read
the old position. Both withheld paste. The document was kept alive.

The [SDK close controls](../tests/stock-lok/spike/check-lifetime.py) at
`fc0756d` exercise the pinned [callback lifetime](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/toolkit/source/awt/asynccallback.cxx#L83-L113).
A retained callback keeps its captured model and cell references after
the result and a queue marker. The owner waits for their release before
save, destroy and replacement. Instrumentation counted zero target reads
in the two pre-entry cancellations and two in the written control.
Cancellation during an active read still requires draining. Both
replacement exports were blank. With release deliberately withheld,
the disposable child exited 78 before explicit document destruction.
This is a diagnostic stop, not editor recovery.

`stockOrdering.pasteLifetime` points to `lifetime-08/verified.json`,
the replay notes and SHA-256 manifest. The final four SDK suites checked
12 cases with fresh-process re-export. Retain six native rejections
(10), one uncertain effect (11), both earlier control failures and the
held-reference exit. This establishes no physical key receipt.

**M1 event pumping and payload ownership.** The local
`stockOrdering.eventPump` entry points to `reschedule-09/{results.json,
reproduction.md,SHA256SUMS}`. Ten SDK controls on `fc0756d` posted physical
Tab within a VCL turn. All saved cells agreed with live reads and fresh
process re-exports. Seven missed the target or requested text. Each arm
ran once, so these are counterexamples only.

| Action before direct Kit paste | Tab alone | Tab then a queued extra move |
| --- | --- | --- |
| No event processing | A1 | A1 |
| XReschedule | B1 | A2 |
| XToolkitExperimental.processEventsToIdle | B1 | A2 |

All six direct pastes returned true. Both pumps ran the deliberately
queued B1 → A2 navigation inside the call. The [toolkit methods](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/toolkit/source/awt/vclxtoolkit.cxx#L2429-L2466)
process other events and provide no operation identity.

The four command controls staged `B1 value` on the isolated Kit clipboard.
[Threaded Kit](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L5331-L5338)
requests async dispatch. A [result listener](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L5529-L5536)
[forces synchronous Sfx dispatch](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/control/unoctitm.cxx#L628-L657).
Both notifying `.uno:Paste` calls wrote to A1 inline and reported success.
Without notification the ordinary sample wrote B1. Replacing the payload
after command return but before leaving the turn persisted `second packet`
in B1 instead. All four cursors settled on B1. A deferred paste must retain
its own request bytes. This still leaves physical key completion unresolved.

**Request-owned bytes.** At `a2b0862`, the [two additional lifetime cases](../tests/stock-lok/spike/check-lifetime.py)
reused the caller buffer and read back a different per-view Kit payload
between enqueue and delivery. Cancellation kept B1 empty and the newer
payload available. The guarded write preserved `B1 value` through reload,
but [direct Kit paste](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L6180-L6207)
also overwrote the newer view clipboard. Do not assume subsequent operations
can safely read shared paste data. `stockOrdering.pastePayload` links
`payload-10/verified.json` and replay instructions. Four suites checked 14
fresh re-exports, including seven deliberate rejections and one uncertain
write. Preserve the earlier isolation pre-exec failure (125, no child).

**Qt-free runLoop control.** See `stockOrdering.standaloneLoop` and
`unipoll-11/{loop.cpp,results.json,reproduction.md,SHA256SUMS}`. The
[public loop contract](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/include/LibreOfficeKit/LibreOfficeKit.hxx#L1118-L1134)
expects polling until exit. The probe requested exit on its first poll.
Stock 26.8.3.1 [entered the loop](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L7736-L7756)
and returned before polling in all eight no-document cases. They covered
process main and worker threads, compact fonts on/off and separate worker
controls for profile creation, VCL window suppression and private bus
availability. No host bus or Fcitx was used. The matching-header 25.8
Dev control timed out after 20 s before first poll or return in all eight
cases. Preserve the earlier Qt probe's single poll. These startup results
leave that discrepancy open and provide no matched TDF 25.8 baseline.

**Two consecutive edits and one Save (M1 dependency pull-forward).**
`stockOrdering.pastePair` at `3d35ea5` points to `sequence-12`. The final
unguarded stock control appended A2 text to B1 and reopened with A2 blank.
Eagerly scheduling both guarded turns let a nested VCL callback write A2
inside the first paste. Replaying a whole turn previously exited 96. The
[paired probe](../tests/stock-lok/spike/PairProbe.hxx) now consumes the
first result outside VCL before issuing the second key and deduplicates
delivery before posting. Five suites exercised 23 cases, including 11
rejections and two uncertain outcomes. Separate instrumented controls
checked nested dispatch and four Undo/Redo prefixes. All ten history
command callbacks reported false despite the expected live and durable
changes. None of these results establishes physical key attribution.

`pairSession` in `session-13` exercised seven real Qt session/IPC cases
against the earlier `intent-06` helper. Four ordinary or duplicate-permit
paths retained both edits after reopening. Injecting expiry twice produced
a successful Save with neither edit. Interruptions before and after the
first write protected reopen and produced no save file.

`pairSave` in `save-14` at `c8456d5` used a separate instrumented helper
with actual cell readback. The following are controlled second-request
faults, not observed IPC packet loss in production.

| Second result | Earlier immediate Save and fresh re-export | Final two-receipt experiment |
| --- | --- | --- |
| Both confirmed | B1 and A2 correct | Both correct for immediate, rapid and ordered input |
| Expired with rejection delivered or dropped | Success, only B1 inserted | Refused before native save |
| Confirmation dropped or replaced by the first ID | Success, both inserted, dirty returned after success | Refused before native save |

Withholding Save alone still allowed a synchronous stop from `saved(false)`
to discard B1 without a guard. The final disposable session retained dirty
as soon as the helper confirmed an actual empty-to-nonempty cell change.
All four refusals then protected stop in the signal, reopen and later stop.
This rule cannot be applied to generic accepted-only responses. The
[decision test](../tests/stock-lok/spike/pair-save-test.cpp) covers the IPC
owner's narrow two-receipt policy. The three local directories retain
`verified.json`, replay instructions and `SHA256SUMS`. Keep all five
exit-3 observations, the initial generator failure and QBitArray warning.
No application or Core patch was installed.

**Occupied target and history.** On the same disposable overlay, two
ordinary requests targeted a table with A2 already containing `Keep A2 原文`.
The guard rejected the second write without an injected fault. The earlier
proxy reported save success anyway. The paired probe withheld that save and
protected the confirmed B1 edit against immediate close. In `occupied-15`
and `history-17` fresh exports kept the original A2. The accepted pair
traversed native undo depths 2 → 1 → 0 → 1 → 2 with dirty false only at the
saved depth. The partial pair traversed 1 → 0 → 1 with dirty false only at
zero. All eight Save a Copy snapshots matched fresh-process XML by cell.
No support for editing nonempty targets is implied.

**Loop entry correction and cross-mode control.** The old test passed a
null client context. [SVP requires a live closure](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/vcl/headless/svpinst.cxx#L473-L483).
In `closure-16`, changing just the context on the same worker let Dev
f48bd21 poll. TDF 26.8.3.1 still returned before polling on both threads.
The [standalone probe](../tests/stock-lok/README.md#separate-startup-report-for-upstream-review)
at `3548bd9` uses a live context. [caa4036](https://github.com/LibreOffice/core/commit/caa4036188edddc071a428f53a8d858d8fab3585)
is an ancestor of the candidate. The early return matches the traced
startup sequence. Neither a binary bisect nor an upstream filing was made.

`stockOrdering.loopEdit` links `loop-edit-19`. One generated input, one
C++ source, matching headers per build, four predeclared arms, exit 1.
Each output was loaded and exported again in a new process and profile.

| Runtime | Threaded XML and re-export | Unipoll XML and re-export |
| --- | --- | --- |
| Dev 25.8 f48bd21 | Both strings in A1 | A1 and B1 correct |
| TDF 26.8.3.1 861effc | Both strings in A1 | Returned before load, no file |

For 26.8 threaded, relative to Tab submission, both key calls returned
at 0.037 ms, paste returned true at 1.355 ms and B1 was reported at
19.688 ms. The earlier paragraph callback contained both strings.
[The pinned key path](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/view/lokhelper.cxx#L1273-L1291)
delivers directly in unipoll and posts a user event otherwise. The Dev
control establishes neither TDF 25.8 equivalence nor universal ordering.
No threshold or delay is a completion test.

**Candidate IPC refusals.** `typedDialogRefusals` links `dialog-18`.
The original `3faa1a8` experimental helper returned 23 correlated
asynchronous refusals including 15 unchanged edit notifications and
eight read queries. Only eight errors explicitly cited unsupported runtime
capability. Others can reject context earlier. Original input bytes,
copied body and cell text survived independent reload. This does not exercise
23 full UI workflows. Retain the QBitArray warning and both indexer errors.
These five directories each contain replay instructions, a verification
script, verified records and SHA256SUMS under the existing local index.

**Does Save cover the submitted input?** `stockOrdering.saveOrdering`
uses the [same Save As semantics as the worker](../engine/LibreOfficeWorker.cpp)
on synthetic ODTs. Kit [calls storeAsURL under the Solar mutex](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L3678-L3905).
[Extended text](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L4855-L4883)
and physical input can still be queued. Each row is one fixed arm. Every
first save returned true and all twelve files matched their own new-process
re-export by cell. The later copy used storeToURL.

| Input after Tab | Immediate ODT | Copy after observation |
| --- | --- | --- |
| Kit paste | appended to A1 | appended to A1 |
| Notifying or silent paste dispatch | in B1 | in B1 |
| Ordinary b, extended text or Kit Ctrl+V | B1 empty | expected content in B1 |

In `sessionInput` the original experimental helper started on a clean
prefilled A1. Direct paste **prepended** the text to A1 and emitted a clean
save. Key and extended text both persisted in the first file and copy, yet
both sessions became dirty again after the save acknowledgement. The
observed-before-save control stayed clean. Both synchronous stop controls
persisted the text. Ten independent reloads verified these snapshots. This
is a wrong-target helper counterexample and a stock missing-input
counterexample. It does not prove lost keystrokes in the product UI.

The [reusable CLI](../tests/stock-lok/README.md#does-an-immediate-save-include-queued-input)
at `d5ee9e7` recorded three matching plain samples in `stockSaveProbe`,
with five single and nine paired SDK controls. Preserve the earlier failures.
In `saveTurn` both same-VCL-turn saves had empty B1 and XModifiable false
at return. After the turn B1 was populated and XModifiable true. Two
successor-turn saves checked the same view, model, controller, table, cell,
actual input and modified flag together before saving. Both worked. Four
deliberate omissions refused the dependent save. Omitting Tab had already
placed the input in A1. **Refusing Save cannot undo a wrong edit.** All
twelve snapshots matched their fresh re-exports. Preserve the first reload
driver error, the unknown first child exit and the hash-verified original
files used by the resumed checker. This is an experimental effect check
on a particular fixture. It supplies no general key identity.

**Selected M1 worker differentials.** `workerSubset` records three initial
permission failures on the non-executable experimental helper, followed by
SIGSEGV in all three test harnesses after failed open. Quarantine permissions
remain unchanged. Using private verified copies, spacing passed 4/4,
redlines 5/5 including accept/reject, character effects 3/4 (Qt totals
include setup and cleanup). Shadow and outline snapshots changed through
Undo/Redo, but dialog preparation failed at the unavailable character format
guard. Retain that failed assertion, the QBitArray build warning and the
libcurl version warnings. Prebuilt executable hashes are recorded separately
from application source identity. These are targeted tests, not a clean build.

`formatTextDifferential` compares Dev f48bd21 and stock 861effc on a writable
whole selection. The actual paragraph styles in 40 ODTs showed single and
double underline, small caps, overline and control Shadowed through toggle,
Undo, Redo and toggle off. Both builds emitted both Shadowed states. The
other four lacked dedicated callbacks and gave null command values.
All ten history results per build said false despite the ODF changes.
The 115% line spacing ODT also retained its value without a dedicated
callback. See the [pinned Kit subscriptions](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/control/unoctitm.cxx#L1165-L1211).
Classification UNCHANGED for these sampled state gaps only. Mixed and
readonly toggle probes remain outside this comparison.

`imageSubset` with the same quarantined worker passed anchors 5/5 and
alignment 10/10 including left alignment. `tableFault` exited 3 (Qt totals
3 pass including setup/cleanup, 3 fail). Only the insertion case reached its
fault and passed. Structure, deletion and selection failed during Tab/paste
setup before injection. Six incidents span the three failed functions.
Keep the initial incident-count verification failure and libcurl warnings.
No saved-cell conclusion follows from these setup assertions alone. Private
virtual Wayland receipts confirm cleanup without Fcitx in both subsets.

**How far does the guarded table probe get?** `paragraphAdmission`
confirmed two physical paragraphs in B1, four adversarial refusals and
the old single-line refusal. All six exports survived independent reload.
The focus-only wait timed out on the successful write. Callback 67 carried
the last paragraph while 62 did not. Keep the timeout. At `1fa932a` the
[paired probe](../tests/stock-lok/README.md#two-successive-tab-and-paste-requests)
checked B1 then two actual A2 paragraphs, current paragraph and caret.
`pairParagraphs` verified 24 SDK outcomes including 11 pre-dispatch
rejections and two uncertain effects. Preserve the initial missing Kit
declaration build failure. Only disposable probes accept the additional LF.

`paragraphHelper` and `paragraphFault` used a preflight and the tracked
experimental overlay respectively. Both reached all four original fault
functions (Qt 6/6 with setup and cleanup). Each recorded 27 transitions,
eight confirmed pastes and four shutdown acknowledgement warnings.
These results do not replace the original three setup failures.
`tableOrders` checked 23 functional rows (structure 8, delete 7, select 4,
insert 4) on the latter helper. Of 89 retained ODTs, 75 were five snapshots
each for 15 structure/delete rows. Per-cell paragraph sequences agreed for
baseline vs Undo and applied vs Redo vs reopen. Keep libcurl warnings.

**Can a paste overtake text within one cell?** `inputTail` started each of
12 SDK cases at a verified empty B1, eliminating initial Tab drift from
this comparison. After posting a key or Kit extended text, immediately paste
`-paste`. Both same-turn calls and the owner-thread extended input returned
true with only the suffix present. After the queue advanced the suffix
preceded the input. A1 remained intact. The owner-thread key was ordered.
All 24 snapshots matched fresh exports. The diagnostic exited 1.

Two successor callbacks checked the original model, controller, table, view,
whole prefix and [collapsed end position](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/core/unocore/unotext.cxx#L966-L984)
before writing. Four missing-input or moved-caret controls withheld the
paste. Two controls deliberately ignoring the moved caret wrote at the
start despite matching text and returned uncertain. At `2a68237` both
[plain tail probes](../tests/stock-lok/README.md#can-paste-overtake-typing-after-the-move)
and both save controls matched in `plainTail`. The immediate Tab arm
again persisted combined A1 and empty B1 (exit 1). All 15 adjacent SDK
cases met their separate contracts. No timing fix or key receipt follows.

In `sessionTail` the original `3faa1a8` worker ordered four samples.
The empty-only table overlay rejected both tails following extended input.
Even after observing the prefix, Save reported success with just the prefix
on disk. Ordinary key input clears the old guard, so two ordered key samples
supply no protection proof. `prefixCheck` used the same caller and a local
overlay permitting a single prefix after blank arrival. Four saved edits
and their copies matched eight fresh exports. Both immediate saves were
followed by dirty notifications. Retain the QBitArray build warning.

`tailSave` reused the earlier two-ticket probe with actual B1 and A2
pastes separated by a second Tab and a key or extended input. Two rejected
tails withheld Save, created no destination, protected immediate close and
preserved B1 plus the A2 prefix in diagnostic copies. Four confirmed pairs
saved the expected result. All ten exports matched independent reopens.
These are single-view, generated-document tests. No general typing,
composition, cancellation or save contract has been established. The
prefix and paired-save overlays remain outside the product.

The same private helper completed the other four table groups in
`tableLong` (12 test rows excluding setup and teardown). Two of the four
split-table cases filled native 4×2 tables without a wait between Tab and
paste. All 14 transitions had corresponding checks and readbacks. Those
documents lived in temporary storage. In the separate split-cell workflow,
all 15 retained ODTs matched the original oracle hashes. Each Undo restored
the baseline content.xml byte for byte, and Redo and reopening matched the
applied XML. Three resource shutdown warnings during fault injection and the
loader warnings remain in the logs. These nine table groups across three
runs used an experimental helper and do not clear the earlier failures.

**Does typed input return to the clean boundary?** In `tailHistory`, all
16 history moves and 21 saved snapshots agreed with fresh exports by cell.
Typing was a separate step. The two successful paired saves remained dirty
after Redo back to the saved state. The refused pair remained dirty at
Undo depth zero. All three children exited 3. Core reported clean while
the session still protected unresolved intents. An earlier rejected
sample showed only one history item at copy time, this one showed two.
Never clear the protection on text equality alone.

**Is polling optional?** In `ownerPump`, two unsupported diagnostics tried
loading before entering the 26.8 loop and after its zero-poll return. Both
terminated with SIGSEGV after the load marker, before any reported edit or
file. The SDK XReschedule method was deprecated and the experiment never
established a working pump. No claim about a supported Kit call order or
the precise crash site follows. Do not use either path.

**Can a save overtake unpublished input?** These are injected synchronous
observers on a disposable Modern session. They isolate a separate risk
from the stock threaded Tab failure. In [markEdited](../document/DocumentSession.cpp)
the generation is reserved and changed emitted before the caller queues
its edit. An observer can queue Save with the new generation first.
A subsequent successful receipt can clear dirty for that generation.
There is no evidence that an ordinary production GUI gesture requests a
save from inside this signal.

| M1 local index | Observation |
| --- | --- |
| `saveReentry` | After two confirmed pastes, all four nested saves omitted the final key or extended text, including two immediate closes. Three controls were correct. |
| `sessionReentry` | Original 3faa1a8 session and worker, empty A1, no Tab. Six nested saves reported success with empty A1 after reload. Three accepted immediate close. In three open sessions later copies contained the input. All three ordinary saves had the text. |
| `intentPublication` | Temporary refusal inside that signal blocked six saves and six closes without creating destinations. Three ordinary saves kept the text. Ordinary key and extended input still showed late dirty. |
| `copyPublication` | Three nested Save a Copy controls produced empty A1. Six nested requests with the [isolated overlay](../tests/stock-lok/README.md#can-save-run-before-an-edit-enters-the-helper-queue) were denied. Three ordinary controls and all twelve independent later saves retained input. |
| `replaySave` | At `5e69867` the portable driver retained one wrong nested save (exit 1), three refusals, two ordinary copies and six correct later saves. |

Preserve the initial offline reader error. An already confirmed edit makes
dirtyStateUnknown false even when a new edit is being published. The
single-session guard is a diagnostic only. It does not supply a receipt
for a key, cover arbitrary reentrancy or protect production documents.

**Matched release controls (M1, 2026-12-14).** The [TDF 25.8.3.2 archive](https://downloadarchive.documentfoundation.org/libreoffice/old/25.8.3.2/deb/x86_64/LibreOffice_25.8.3.2_Linux_x86-64_deb.tar.gz.mirrorlist)
matched SHA-256 `3c45bfbfd3087786c81e5e94411382d8238aa31ec0d16f312951d6f082bb82ff`
and the Build Team signature. Live BuildId `8ca8d55c`, merged Core SHA-256
`fed25ca90169c3fa816ddbadddbecfb64c7603fca82dc7c2484b528d70a17102`.
This new test-only stage does not restore the missing historical M0-T evidence.
Both initial 25 loads failed before editing on missing `libxml2.so.2`.
Only those private 25 processes received the signed distro compatibility library.
Keep unresolved deployment dependencies and the loader, language and build warnings.

| Probe | TDF 25.8.3.2 | TDF 26.8.3.1 |
| --- | --- | --- |
| [Owned unipoll startup](../tests/stock-lok/README.md#separate-startup-report-for-upstream-review) on main and worker | One poll each on the caller | Zero each, returned before load |
| Direct Kit, threaded Tab then paste | Both strings in A1 | Both strings in A1 |
| Direct Kit, immediate Save after Tab and queued input | Threaded missed key and extended text. Unipoll retained both. | Threaded missed key, retained extended text in this sample. |
| Real session using each version’s original helper, Tab then paste then Save | Unipoll wrote B1 | Threaded persisted both strings in A1 twice, including the later copy |

On 25 unipoll the direct paste also wrote B1. All missing inputs appeared in
separate later copies. Both helpers retained key, extended text and the
separate paste after observing empty B1. In all six direct session cases
Save succeeded while the session had no current column. Observation of a
new column cannot identify a key. Do not infer a fix or a race rate.
The isolated nested notification experiment on 25 also omitted all four
edits on first Save or Copy. Ordinary paste followed by Save retained it.
This is independent of the threaded race and requires a synthetic observer.

The unchanged `tableNativeCellContextRejection` and ODF oracle passed on
25 with libcurl version and language warnings. Two additional probes
rejected the old 26 BuildId pin before input. After pinning exactly the
25 build, insertion Undo/Redo again lost the B1 cell notification.
Waiting for it exited 3 before the second paste. Immediate paste exited
12 on observation timeout, yet the filled, Undo, Redo and fresh reload
XML were all correct. The reopened view reported A1 and B1. Missing
callback 67 alone therefore cannot identify a wrong write.

Local index entries `releaseDifferential` and `releaseSession` at `1865803`
cover 25 and 16 fresh process re-exports respectively. `releaseFirstPoll`
and `releaseTableHistory` at `fd43c43` retain the startup and insertion
evidence, including the failed controls. No historical PASS was transferred.

**History admission (M1 dependency pull-forward).** Local groups 50–52 at
`980c3d7` and 53–57 at `5b688d9` keep original exits, helper hashes,
commands and 157 independent re-exports. Each used generated documents and
a private bus and profile. These are session/API experiments. The
[menu](../qml/components/LmClassicChrome.qml) also checks epoch and generation
after close. Reachability through ordinary GUI gestures is unverified.

| Index key | Fresh re-exports | Observation |
| --- | ---: | --- |
| releaseHistoryClean | 18 | On both versions Undo and Redo restored expected cells. Paste returned clean. After key and extended text, modified was false but unresolved intents 2 and 3 still protected close. |
| releaseUndo | 28 | Seven complete shortcut controls produced correct files despite 14 false command results. The eighth, 26 key-after, saw native B1 text and no usable list. It exited 3 before Undo. |
| historySplit | 12 | Reading before the edit yielded one count and one action. Delivering between reads yielded one count and two actions. Both observations failed. Three diagnostic re-reads recovered. |
| historyRefresh | 16 | Without injection, key and extended text each exposed one action before two. Four cases and seven Foundation functions completed. Preserve nine libcurl warnings. |
| historyReplay | 20 | Four [typed menu cases](../tests/stock-lok/README.md#does-the-undo-list-describe-the-edit) preserved A1 and cycled B1. An original transient count mismatch and a successful nested Copy missing the edit remain failures. |
| historyToken | 26 | Five immediate requests used the old one-step entry after B1 input. They removed B1, not the A1 paste displayed before typing. Two delayed controls rejected the old generation. |
| historyReserve | 29 | Invalidate at edit reservation. All seven old requests refused and both new menu controls worked. One 26 key list remained stale until deadline. One count mismatch preceded a corrected list. |
| historyArrival | 8 | An injected early snapshot advanced generation 5 to 6. After B1 contained b, the list still named Paste. Selecting it undid typing. A second read at generation 7 correctly showed typing. |

[Kit handles the four queries separately](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L6700-L6753).
A newer response number establishes neither the edit that produced the list
nor the action that a positional Undo will remove. An extra focus-triggered
read may improve the display. It cannot admit a mutation or release Save.
Retain the failed offline checks for the duration inferred from the last signal
and the transient count mismatch. Neither is a permission to replay input.

**Typing across an owned savepoint (M1, generated tables only).**
Groups 58–67 add 124 independent re-exports. See the standalone
[history](../tests/stock-lok/README.md#does-the-complete-kit-history-fingerprint-identify-an-edit)
and [savepoint](../tests/stock-lok/README.md#does-undo-preserve-the-last-saved-version-across-grouped-typing)
cases. No Core changes. Both release builds reproduced the clean-state error.
This result is separate from the wrong-cell write after Tab.

| Local groups | Fresh exports | Evidence |
| --- | ---: | --- |
| nativeHistory, mergedSnapshot, plainSnapshot, strictReload | 36 | A second grouped key produced no new undo action. Typing a 65th b left both counts and both full Kit history lists identical. Changing that character to c changed a label. Preserve both strict span failures, exit 91, wrong A1 in the immediate case and B1 `-pasteb` instead of `b-paste` in tail-key. Independent rich reads confirmed the persisted ordering. The injected span remained a failed inspection after reload. |
| ownershipBoundary, plainBoundary | 28 | SDK B1 observation and plain A1 control. After saving b, typing c, Undo and Redo, Writer reported clean with bc while the owned file contained b. Undo went to empty. Pasting c separately restored b on Undo and reported modified on Redo. A non-owning copy never established the clean point. |
| sessionBoundary, groupedUndo | 34 | Original session and matching helper per release. Unresolved edit intents kept ordinary close protected even on a false clean signal. Explicit resave persisted bc and allowed clean stop. Preserve the failed keyboard cases. No GUI reachability or loss of a user file established. |
| replayBoundary | 10 | Stock 26 C API reproduced false clean without Qt, Tab or intermediate exports. Both Undo and Redo reported false despite changes. Paste control passed. The new immediate sample wrote B1, omitted Tab refused. Seven malformed variants rejected by the tightened trace reader on the archived traces. |
| dispatchBoundary | 16 | Both releases using plain `.uno:Save` on a generated working copy. A second explicit unconditional Save persisted bc even when wasModified was false. All four drivers exited 1. In the two paste controls, the original single-save oracle included the second Save’s clean notification. Independent checks split the trace at the second request and preserved the original failures. |

On the 26 pin, [ResetModified](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/core/doc/DocumentStateManager.cxx#L1833-L1842)
[marks the top undo action](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/core/undo/docundo.cxx#L221-L228).
[Contiguous typing](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/core/doc/DocumentContentOperationsManager.cxx#L2914-L2984)
can extend that action in place.
[Redo](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/core/undo/docundo.cxx#L730-L743)
can reach the same mark with different content. Neither a mark, a history
fingerprint nor ModifiedStatus can release an unresolved edit or authorize
silent discard. Preserve the existing session protection.

**Table and direction controls at `5b15e6c` (local groups 68–77).** The signed
25 build reached all four fault injections (20 warnings). The original 26
helper reached only insertion. The guarded 26 overlay remains diagnostic only. The four ordinary 25 suites recorded 23 passing Qt rows
including setup/cleanup and 56 warnings. All 89 paired ODTs matched the
guarded 26 projection for cells, paragraphs, links, body order and in-table
soft page breaks. Only one pair had identical content XML. Preserve the
initial parser rejection on a row boundary. Of 19 opposite-version re-exports,
both threaded wrong writes still had both strings in A1. The 25 unipoll
control retained B1. See `faultBaseline`, `tableBaseline` and `crossRelease`.

**UPSTREAM_CHANGED.** The unmodified [direction workflow](../tests/writer/WriterParagraphListsTests.cpp#L298-L382)
failed on 25 at disabled state and trigger (305/322), on 26 at right alignment
(326). Keep three warnings and both failures. In a separate stock table probe,
enabling only CTLFont in a fresh 25 profile changed refusal to success.
[25 dispatch](https://github.com/LibreOffice/core/blob/8ca8d55c161d602844f5428fa4b58097424e324e/sw/source/uibase/shells/txtattr.cxx#L387-L420)
conditionally adjusts alignment. [26 dispatch](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/uibase/shells/txtattr.cxx#L392-L404)
sets direction and disables automatic direction. Do not synthesize a second
command or infer a visual alignment from an ODF token.

In `directionNative` both readers received the same unmodified 25 exports.
Paste Latin-first text into an empty RTL A1 or Hebrew into an empty LTR A1.
25 retained the requested direction. 26 reversed both. Undo restored direction,
Redo and fresh reload retained the reversal. All four arms had correct cell
text despite eight false Undo/Redo results. 26 serialized end/start as
right/left even on Undo. In `directionControls` the 26 explicit
`style:writing-mode-automatic="false"` prevented reversal. Removing only that
flag reproduced it. A real 25 re-export also dropped the flag
(`directionRoundtrip`). The [text import path](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/filter/ascii/parasc.cxx#L504-L510)
calls [automatic inference](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/core/doc/DocumentContentOperationsManager.cxx#L3836-L3888)
with no layout. This compatibility risk is independent of Tab ordering.

**Reader-dependent layout.** Groups 78–80 at `12a126c` used the original
two-paragraph alignment fixture. The [unchanged file oracle](../tests/verify_paragraph_direction.py)
passed on CTL-enabled 25 and failed on 26 after RTL, Redo and reopen.
26 stored the requested directions without direct alignment. All five
caret rectangles matched. [Writer tests absolute and relative alignment
separately](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/uibase/shells/txtattr.cxx#L584-L646).
Across eight PDF exports, the second RTL line spanned 286.000–555.044 pt
except when 25 read the 26 file (56.700–325.744 pt). Both LTR pairs and
the untouched paragraph matched within each reader. All four outputs
resaved by 25 retained the original 26-reader line measurements on return
to 26. Preserve the first PDF probe build failure. No screen fidelity claim.

**Queued paste during Save (dependency pull-forward).** Groups 81–86
used disposable documents, Kit-local packets and 91 fresh ODT re-exports.
The [plain C API cases](../tests/stock-lok/README.md#does-putting-paste-and-save-on-the-keyboard-queue-preserve-the-edit)
at `d81b232` and the earlier two-release comparison at `12a126c`
retain both matching and missing B1 results. One notifying Save reported
success despite blank B1 in the working file and copy. A separate silent
Save had the same omission. Both releases also persisted a later replacement
packet. Keep the 12 rejected trace variants and the ordinary key missed
by the first save but present in the subsequent copy.

Three isolated SDK schedules at `d81b232` posted Tab and Ctrl+V from one
VCL turn. First observe cells, then add a forwarding Paste observer, then
document events. Each schedule reproduced the same eight file projections.
The [threaded accelerator](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/svtools/source/misc/acceleratorexecute.cxx#L206-L227)
[queues another dispatch](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/svtools/source/misc/acceleratorexecute.cxx#L495-L515).
The following sequence numbers belong to separate `acceleratorSave` traces.

| Save input | OnSave | Paste enter → return | OnSaveDone | B1 on disk and in later copy |
| --- | ---: | ---: | ---: | --- |
| Ctrl+S | 37 | 33 → 34 | 42 | B1 value |
| notifying command | 17 | 19 → 20 | 25 | empty |
| silent command | 26 | 34 → 35 | 40 | empty |

Both nested deliveries occurred on the save thread. The exact internal
reason for no write remains open. A single successor callback also observed
B1 empty before Paste ran. All four readback guards withheld Save including
one valid pending paste. A later copy still contained that edit. Neither
dispatcher return nor one queue turn establishes the effect or key identity.
Do not replay, close on clean alone or substitute Ctrl+S for an edit receipt.

**Attribution and nested delivery (dependency pull-forward).** Groups 87–89
used the isolated 26 SDK harness at `398e3ac` and 26 new process/profile
re-exports. All three aggregate exits were 1. The one-shot observer reserved
a ticket before input and checked the same view, model, controller, table,
collapsed B1, both strings and dirty state after dispatch. It withheld Save
for omitted Tab, absent paste, replaced packet, duplicate paste and stale
request. The separate forensic copy retained any effects, including combined
A1 after missing Tab. In `checked-other` the original Ctrl+V was never issued.
A different turn injected the same shortcut and packet at event 19. The
observer accepted that dispatch at 34 and saved a correct B1. Matching
content and a unique forwarded dispatch do not prove original key delivery.

In group 88 an initial [Paste status](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/control/unoctitm.cxx#L803-L844)
at delivery was disabled inside both command saves, enabled before the
key-initiated save. The probe detached the listener before forwarding.
Group 89 separately used XNotifyingDispatch, which can change synchrony.
It got Paste FAILURE twice inside Save and SUCCESS before Save. All three
groups 86, 88 and 89 agreed by cell across those arms, including empty B1
in both nested cases. The [save guard](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/doc/objstor.cxx#L1363-L1393)
[locks frame dispatch during storage](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/doc/objstor.cxx#L1748-L1755).
[Bound dispatch checks this lock](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/control/unoctitm.cxx#L689-L702).
These observations fit that path. They do not directly measure the private
lock bit. Neither checking status earlier nor retrying a failed paste is safe.

**A true paste result with no write (M1 dependency pull-forward).** Groups
90–92 include a [runnable SDK comparison](../tests/stock-lok/README.md#can-a-guarded-kit-paste-enter-during-a-notifying-save)
at `1cc5646`. The first instrumented case checked the real collapsed B1
before calling Kit. Its value stayed empty after a true return. The tracked
case logged OnSave at 15, paste at 17, true at 18, OnSaveDone at 23, clean
at 27, Save success at 28 and an unknown edit effect at 30. Both files
and both fresh exports had empty B1. [Kit returns the dispatch outcome](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L6180-L6206).
[The unnotified dispatch path returns true after calling dispatch](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/comphelper/source/misc/dispatchcommand.cxx#L47-L65).
Keep all three failing runs. Ordering Save after confirmed readback, release
and revalidation kept B1. Omitted Tab, extra Tab and a move after readback
withheld Save. The last copy still had both edits. All 24 adjacent SDK
controls passed. Ten traces with a required event removed were rejected.

**Storage and location.** Groups 93–95 used Kit
[storeAsURL and storeToURL](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L3899-L3902)
on disposable clones. Group 95 retained GuardedPaste unchanged. Its three
ordered arms included both edits. All early stores returned true before
the queued target check. Both saved and later files agreed with their
fresh re-exports. Keep the unused-variable diagnostic build warning.

| Early operation | First B1 | Later copy B1 | Model after delivery |
| --- | --- | --- | --- |
| TakeOwnership, same URL | empty | B1 value | clean at store return, then dirty |
| TakeOwnership, new URL | empty | empty | clean, old target rejected before paste |
| Save a Copy | empty | B1 value | dirty throughout |

In group 94 the new URL resolved the same model, controller, table and
collapsed B1 despite failed lookup with the old URL. No permission to
retarget the pending paste follows. These three storage cases differ from
the nested notifying Save above. All six groups 90–95 together checked
84 new reopens, including 24 neighboring controls.

**Session control.** Groups 96–97 exercised the original version-matched
backends and helpers, then changed only the 26 worker to the two-paragraph
diagnostic from group 31. No desktop GUI. Of twelve original sessions, the
26 immediate paste followed by ordinary Save to the current URL wrote
`A1 中文B1 value` to A1. B1 was blank. The session accepted Save, reported
clean and stopped without protection. The first file, later copy and both
reopens agreed. All six 25 controls and the other five 26 controls matched
their documents. The two overlay runs retained both texts. All Copy-first
runs kept dirty and blocked ordinary close. Preserve the failed original
run, initial reader path error, Qt QBitArray and language warnings.
28 fresh reopens. No failure rate, GUI reachability or general ordering
guarantee follows.

**Save before input, groups 98–99** at `c39971e`. Start Tab then immediately request same-URL Save and submit a paste or a printable key, with no event-loop turn between calls. Both original helpers and the 26 guarded variant wrote A1 alone in the first file. All six sessions retained the later B1 edit, dirty flag and close protection. All later copies and twelve independent reopens matched. This does not repair the opposite order in group 96.

The additional 25 copy-first arm stopped at probe exit 3 (launcher 1) while waiting for a second undo action. One copy, one action and blank B1 were observed. Only the first ODT was available. Later copy, reopen and the two 26 copy-first arms were NOT RUN. The [exclusive operation guard](../document/DocumentSession.h#L1337-L1369) includes a pending copy and [paste](../document/DocumentSession.cpp#L9396-L9408) can return before marking an edit. Preserve the failed attempt separately from the six same-URL cases. No UI claim.

**Separate edit and save outcomes (dependency pull-forward).** Groups 100–104 used only generated tables. `copyAdmission` at `896b2c4` measured both original sessions. An attempted paste or printable key during a pending copy left the request, edit generation and one-action history unchanged. A different input after the addressed copy acknowledgement advanced the edit generation once. Four later copies contained B1, all four sessions protected close and eight reopens agreed. Preserve the earlier incomplete group 98. The sandboxed private bus startup failed before the child ran (125), retained under `infra`. Both QBitArray compiler warnings remain.

The [standalone controls](../tests/stock-lok/README.md#can-a-guarded-kit-paste-enter-during-a-notifying-save) at `2983dda` use a one-shot cancellation claim for the queued edit. In `saveRevocation`, ticket 1 was queued at 14, OnSave arrived at 16, cancellation won at 17 and the job rejected before target access at 18. Native Save still succeeded with only A1. In the late control B1 was verified at 17 and drained at 23 before OnSave at 26. Cancellation lost at 27. The original nested-early remained a failure (11, aggregate 1). Seven schedules, 24 adjacent controls and 38 fresh reopens were inspected. Fifteen altered traces were rejected.

| Disposable 26 SDK comparison | Observed boundary |
| --- | --- |
| `storageRefusal`, 8 arms, 16 reopens | OnSaveAs and OnCopyTo each preceded their Done or Failed event. The four early cancellations prevented paste, including when storage failed. A regular file used as the destination parent forced four failures. The original bytes and URL stayed unchanged and the model remained dirty. Two ordered writes still had B1 in a separate forensic copy. The reloaded original in these arms is no evidence of a successful save. Preserve aggregate exit 1 and unused-variable warning. |
| `modifyStorage / modifyLines`, 4 arms, 8 reopens | A one-shot model modify listener requested Save inside paste or deferred it until after verified drain. Both one- and two-paragraph cases retained every B1 paragraph. Save inside the two-paragraph paste ended at event 27 before Kit returned at 30. The opposite nesting still loses the paste in nested-early. |

A won cancellation does not stop storage. A lost cancellation alone proves neither dispatch success nor absence of an edit. The modify listener is injected, with no claim of a production UI gesture. These controls cannot attribute a physical key or authorize replay.

**Before the helper stores (M1 dependency pull-forward).** Groups 105–107 at `1438dc2` cover 24 independent reopens. No shipped changes. Every aggregate exited 1. The ordinary success cases do not cancel the rejected edits or the direct storage mismatch.

* `frameSaveAdmission` intercepted notifying Save on the generated document's frame. A request before paste and one in a modify callback returned false, preserved the byte-identical original and retained dirty B1 for separate export. Forwarding once after verified drain stored both cells. Direct Kit saveAs with TakeOwnership entered OnSaveAs without querying the interceptor and stored only A1. This is the path used by [worker Save](../engine/LibreOfficeWorker.cpp#L13918-L13931). A command interceptor alone cannot protect it. The original pre-build generator failure remains archived.
* `sessionRefusal` used the isolated two-paragraph worker with the original experimental session. A one-line B1 paste succeeded. A three-paragraph request was intentionally outside the diagnostic contract. In both such traces, intent 2 was rejected at 11, then original Save or Save a Copy succeeded and cleared the error at 13. Only A1 was stored. Ordinary Save allowed clean close, whereas Copy left A1 protected. This is a session observation, not evidence of ordinary GUI reachability.
* `sessionStorageAdmission` used the same worker, an independently checked A1 state and [two ordered receipts](../tests/stock-lok/spike/PairSave.hxx) on one isolated IPC owner. Both rejections prevented the dependent send. The original remained byte-identical and no requested copy appeared. Ordinary close was protected before and after a separate forensic export retaining A1. The rejected cases still failed the requested B1 oracle. Both positive cases stored B1. An ordinary accepted-only response cannot supply the worker's guarded readback. Keep the QBitArray build warnings. No replay, general physical key acknowledgement or production promotion follows.

**Late paste after a storage refusal (M1 dependency pull-forward).** All arms used generated 2×2 tables. The worker checked B1 before the experiment perturbed the reply. The first target and the later diagnostic export are distinct. For a refused copy the first retained file is the source, never a fabricated copy. Rejection did not undo any applied edit.

* `copyReceiptBoundary / lateSaveControl` (108–109, `d09ecc7`). Lost, duplicate and stale replies prevented a copy send and kept dirty and close protection. Six independent reopens retained an empty original and an A1/B1 diagnostic export. For both Save and Save a Copy, delivering positive intent 2 after the deadline refusal cleared the session error while dirty stayed true. The original probes exited 3 before the close check. No reopens for those two arms. The outer exit 1 alone also describes a complete expected refusal.
* `lateStorageControl` (110, `409bc22`). With only the [disposable session change](../tests/stock-lok/spike/late-paste.diff), both late controls retained the error until the next explicit operation. Both protected stop before and after diagnostic export. Four reopens preserved the original bytes and the expected cell contents. This does not settle stale error presentation for other workflows.
* `storageKind / typedStorage` (111–112, `a3b1b3b`). The two request counters can both issue 1. The former decision API could not distinguish the callers in a synthetic control. No production misrouting was observed. The [typed test](../tests/stock-lok/spike/pair-save-test.cpp) detected the deliberately missing kind check (exit 14). The initial mutant failed to compile under Werror. Six sessions ignored 14 opposite-kind lookups with the same epoch and number. Two accepted requests saved both cells. Two rejected three-paragraph inputs and two expired confirmations withheld storage. Twelve reopens matched the corresponding XML, including A1 alone after actual B1 rejection. All builds retain their diagnostics including the Qt QBitArray warning.

These controls required prior independent confirmation of A1. They did not authenticate a physical Tab, authorize automatic recovery or change product storage. The existing historical overlays require their recorded header revision.

**No frontend wait before Tab (M1 dependency pull-forward).** Groups 113–118 use generated documents only. The second input is either a valid line or three paragraphs outside the experimental helper's contract. Rejection is intentional. Closing without protecting the first write is a failure. The six interrupted probes exited 3 **before** any snapshot or reopen. The 46 independent reopens below belong to the other arms.

* `rapidStorage / firstEffect` at `16d5950`. Start A1, Tab, B1 and storage before either paste reply reaches the session. On both immediate rejections, the first intent had left the pending set, native modified status had not arrived, and rejecting the second recalculated clean. An ordinary stop in the failed Save or Save a Copy signal advanced epoch 1 to 2 with zero protection signals. A second worker measured A1 exactly populated and B1 empty **before** sending the rejection. Both closes still failed. No first storage send occurred. Eight reopens cover only the accepted and late controls.
* `rapidCarry / rapidEffects`. The [isolated session](../tests/stock-lok/spike/rapid-paste.diff) retained the existing unresolved marker for an early acceptance behind a newer intent. This is conservative protection, not a positive edit receipt. Both immediate rejection cases protected ordinary close during the signal, before diagnostic export and afterwards. The [fixture helper](../tests/stock-lok/spike/first-cell.diff) also required an empty-to-exact A1 readback before posting Tab. Across the two sets of six, 24 reopens agreed with XML. Both aggregate exits were 1 due to refused storage.
* `rapidClose / rapidEffectClose`. The [direct session probe](../tests/stock-lok/README.md#does-rejecting-b1-discard-an-earlier-a1-edit) removed the storage interceptor. Even with both cell checks available, the original session lost protection on the rejected paste itself. The carry experiment retained A1, allowed an explicit copy without clearing dirty, then closed normally after explicit Save. Fourteen reopens include two existing copy controls. Preserve the Qt QBitArray and QChar compiler diagnostics. These results concern the experimental worker on 26.8.3.1. They do not demonstrate the same loss path in the shipped helper.

**Undo after two rapid pastes.** In `rapidHistory` (119), the original session and the carry variant matched all twelve XML and reload checks. Two Undos restored the blank cells and two Redos restored both values. Only the carry variant stayed dirty even after storing the blank diagnostic copy (exit 1). Neither the history counts nor these four cell values establish whole-document equality in general.

In `rapidWitness` (120), ten more reopens matched. A private comparison reused the proof control from `save-14` with **only** the hash-checked readback helper in 117. Rejected B1 did not lose A1 protection. Undo to the initial fixture became clean. A successful explicit Save permitted close. The existing paste signal itself cannot distinguish a generic acceptance from a verified empty-to-exact change. A pinned helper at launch is not a per-operation receipt. Do not deploy either comparison.

The three isolated receipt waves (121–123) carried a typed readback ID over
the experiment socket only after an observed empty-to-exact change in each
controlled cell. With dependent storage interception, two normal controls
stored both edits. Two rejected targets, two late effects and three pairs
without usable positive evidence (older helper, previous ID, string ID)
refused the first store. Original and separate forensic copy were each
reopened, 18 projections. In a separate build without that interceptor,
ordinary close at the second reply stayed protected on acceptance and
rejection. Two Undos reached a clean blank table and two Redos restored both
values. Ten more independent reopens matched. Initial build failures and
compiler warnings remain archived. This is a dependency pull-forward,
limited to this input and positive proof. A measured cell change cannot
identify which physical key caused navigation.

**Negative receipt controls (124–127, M1 dependency pull-forward).**
At `cfaddc8`, the worker recorded a real A1 effect. A fault injector kept the
positive ID but omitted the acceptance field or also reported refusal.
Both cases lost dirty protection on B1 refusal. Close advanced epoch 1 to
2 and both probes exited 3 before export. These are synthetic reply faults,
not claims that the released Kit emits such messages. One sandbox launch
failed before the bus started. The unmodified control yielded two reopens.

At `c62d35d`, the [scoped decoder](../tests/stock-lok/spike/CellReceipt.hxx)
requires separate, mutually exclusive IDs for a measured write and a
pre-dispatch refusal. Neither injected packet resolved A1. The unchanged
observer saw protected close on B1 rejection. When B1 actually succeeded,
neither anomaly authorized the dependent Save or Save a Copy. Four primary
targets remained untouched or absent. Separate exports preserved both edits.
Two healthy controls stored both. The corrected waves verified 6 + 12 + 10
fresh reopens including nominal Undo through clean and Redo without storage
interception. This does not authenticate an arbitrary helper or authorize
retry after an unknown effect.

**Existing text at the destination (128–132).** The original 25 unipoll
and 26 threaded helpers both entered occupied B1 with a collapsed caret at
offset zero. Original 25 inserted before the existing text. Original 26
immediate paste appended to A1. The error survived both the first store
and a later copy. Both position-observation controls matched. There were
12 independent reopens. The [standalone input](../tests/stock-lok/README.md#what-if-b1-already-contains-text)
at `54a085c` reproduced the mismatch without Qt. Of four predeclared
alternating trials, 1 and 4 were wrong on disk and after reload. The
empty and occupied cases each had both outcomes.

At `16ebfef` the bounded SDK control captured the adjacent cell's
single-line text before posting Tab. A detached text range then checked
the insertion point and original suffix in the paste callback. The three
same-cell changes (move, selection, edit with the caret back at start)
refused before paste. Nine observations plus 26 adjacent controls each
reopened the generated result. The disposable helper in the original
session driver now preserved both cells in direct and observed arms.
The no-wait pair restored B1's original text through Undo and Redo.
Ten helper reopens, no reserved storage experiment. The initial SDK
compiler failure, local build-script failures and language warnings are
retained. Plain-text equality cannot establish formatting identity,
physical key causality, or absence of intervening edits.

**Returning to occupied A1 (133–134, experimental checkout `8ef04f9`).**
The [schedules](../tests/stock-lok/README.md#does-a-return-to-a1-consume-the-right-paste)
use generated ODTs and a session driver, not a GUI gesture. After a
confirmed B1 insertion, Shift+Tab immediately followed by paste left
A1 as `A1 中文` and B1 as `B1 valueR:Keep B1 原文` with the original
26.8.3.1 helper. In the burst, A1 contained `R:A1 中文B1 value` and
B1 kept its seed. Both reported success and survived a later copy and
fresh reloads. The observed control, 25 unipoll and guarded 26 kept
`R:A1 中文` and `B1 valueKeep B1 原文`. In the independent history
probe the original 26 Redo restored the wrong B1. All three rejected
stale epoch and generation and showed the same Undo counts 3 → 2 → 3
and dirty false → true → false. 18 plus 12 fresh reopens.

**A refused third edit (135–136, M1 dependency pull-forward).**
On the same guarded helper, the occupied-cell experiment explicitly
refused a multi-paragraph third paste before execution. Without a storage
check, Save and Copy still produced files containing only the first two
writes and cleared the error. Save allowed ordinary close. At `281272f`
a separate IPC-side control required the third correlated readback.
Both attempted destinations stayed absent after refusal. Error feedback
was present at storage failure, before the separate forensic export.
Ordinary close was protected. The single-line controls saved all three
edits. Group 135 has four reopens. Group 136 has eight (two untouched
originals, two destinations and four forensic copies). Check the indexed
`returnRefusal` and `returnStorage` drivers and receipts. Both compiler
and runtime warnings remain local. No app, runtime or Core change.
A fixed count cannot identify a real session's last intended edit.

**Storage during edit publication (137–139, M1 dependency pull-forward).**
At `ea2f057` the disposable session emitted changed for intent 3 before
queueing that paste. Save and Copy requested from this callback both
reported success with only two edits on disk. The later forensic files
contained all three. On a separate ordinary close *inside* Save success,
the session advanced from epoch 1 to 2 without protection before the late
positive receipt. The saved file still lacked the third edit on reload.
This probe exited 2 without a later file. Copy retained protection.
Seven fresh reopens total. This is a synchronous session observer, not
evidence of a particular GUI gesture or of a new Core defect.

At `1a7efb8` a [bounded paste prefix](../tests/stock-lok/README.md#can-the-session-announce-more-edits-than-the-ipc-owner-has-seen)
bound each request to the edit generation captured before publishing storage.
The IPC owner refused when intent 3 had not arrived, still forwarded it
once and retained close protection even inside the refusal callback. It
also refused an explicitly rejected third paste. One binary admitted
two and three confirmed pastes under both storage kinds. Group 138 has
16 independent reopens (four seeds, four destinations, eight later copies).
The initial compile error and Qt header warning are retained. Only fresh
paste-only sessions with contiguous IDs starting at 1 are in scope. No
physical key receipt, general clean point, cross-thread atomicity guarantee
or production change follows.

**Reverse stock reproduction (140, `37a9f99`).**
The [two-file diagnostic](../tests/stock-lok/README.md#shifttab-back-to-a1-without-a-frontend)
confirmed B1 at offset 8 before both direct Shift+Tab trials. In trial 1,
paste returned true 777 µs after key issue. The edited B1 and A1 focus
callbacks arrived at 9,607 and 9,622 µs respectively. Save succeeded.
B1 contained `B1 valueR:Keep B1 原文`. In trial 3 the A1 notification
preceded the return from posting the key pair and A1 became `R:A1 中文`.
Both observed controls matched. The two forward controls, with and without
seed text, persisted a wrong A1. All six independent reopens matched their
first XML. All 16 altered setup traces were rejected. These timings do not
establish causality or a safe wait. No Qt, SDK or helper was linked.

**Two-stage startup (141).** Insert only the public `lok_preinit` before
`lok_init_2` in the existing loop control. Both release builds printed
`Init vcl` and returned 0 at the preliminary stage. Full initialization
then supplied the pinned BuildId. Main and worker reached one poll each on
25.8.3.2 and no polls or wakes on 26.8.3.1. The
[preload](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L8323-L8329)
and [second initialization](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L8368-L8415)
both reach VCL initialization with unipoll. Same process, no fork,
no document and no change to the stock engine.

**Recording status (142–145, source `736d2d3`).** Subscribe before
render initialization on both stock releases. Empty change lists occurred
with recording both on and off. In eight controlled edits the native flag
preceded the edit, with a single optional toggle after initial observation.
Only enabled cases produced an insertion covering `Review 42` in A1.
Native counts, ODF change IDs and ranges agreed on save and fresh export
in eight new processes. Disabling recording retained an existing insertion.
Idle controls also received the initial flag before any query or edit.

The original 25 unipoll and 26 threaded helpers in separate private sessions
each reported off, on, off, on across four epochs. First values arrived
1,203–1,229 ms after ready. In a second run, switching before delivery
in both directions yielded the new document's first value on both builds.
Checks cover the observation interval only. Missing state is unknown.
Neither elapsed time nor the redline catalogue indicates permission to toggle.
These local probes leave the Phase 1 UI frozen and its earlier missing
notifications on record. Compiler warnings remain in the build logs.

**First edit and read-only counterexample (146–150, `d2f46a2`).**
In four stock threaded trials, the confirmed A1 edit and Save finished
before the first recording callback. Only enabled files contained an
insertion, verified again in four fresh processes. This is the writable
control. Preserve the initial private bus startup failure (125, no child).

The first owner-read-only clone on 25.8 failed the immediate read-only
precondition (exit 3, 26 not started). A separate observation on both
original helpers kept that early check, continued, and failed on both
(exit 1). All eight sessions initially exposed Paste and Paste Unformatted.
[ReadOnly](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L6244-L6255)
reports the load flag. View permission arrived as EditDoc=false
612–636 ms after ready. All eight recording flags were false even though
four underlying files had recording on. [IsActivePayload](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/control/unoctitm.cxx#L945-L951)
defaults to false when no Boolean is extracted. These traces cannot
distinguish that case from an explicit false.

The real registry dispatched a single early text Paste in each session.
Both helpers acknowledged it on a read-only clone, transiently dirty,
then clean with no Undo entry. On the matched Save a Copy comparison
the same positive reply on writable clones produced an insertion and
one Undo entry. XML and independent fresh exports agreed in all four
cases. The locked cases failed the admission expectation (exit 1).
No modification of the locked input was detected. Classification
`UNCHANGED` between release controls for this false-positive reply.
Keep recording, write permission and proof of actual edit distinct.

**Clipboard admission (151–152, `2c7d7cc`, dependency pull-forward).**
The [isolated overlay](../tests/stock-lok/README.md#read-only-view-and-clipboard-admission)
used two clean backend builds and the original helpers. It denied clipboard
commands and consumed Ctrl+V and Ctrl+Shift+V before EditDoc, inside its
initial notification and under confirmed read-only. Early writable input
was consumed too. Only a distinct later Ctrl+V inserted text. Switching
writable → locked → writable on one worker per version refused prior-epoch
plain paste and admitted a single unformatted paste in epoch 3. Six new
process exports matched the first XML. No production patch, user feedback
or automatic replay. The probe used an offscreen registry, not a window.

**Early authority (153–154).** A separate 26.8.3.1 SDK observation
required one model at the expected URL and one view. On identical
recording-on clones, XStorable reported the medium permission before
the first Kit EditDoc event in all four cases. The two short-lived frame
listeners received a status inside addStatusListener. With read-only
permissions, the frame reported EditDoc false and recording disabled
while Kit later reported both false. The file still had recording on.

In three further controlled A1 trials the SDK probe required a writable
model and exactly one positive current-frame EditDoc response. A missing
listener and a read-only file each withheld paste. On the writable path
one paste created one insertion. Save completed before Kit EditDoc on
all three paths. In each case the extracted XML, the native catalogue and
a separate process re-export agreed. This is single-view evidence only.
No guarantee of synchronous delivery, enduring permission, physical key
completion, or generic ordered edits follows. Preserve the SDK compile
diagnostics and the Qt QBitArray warning.

In 155–156, three opens at the same URL and two fresh processes showed why
permissions must be reacquired. Even identical URL, seed bytes and view 0
could refer to writable and locked media across restarts. No denied edit was
attempted in the SDK controls. In 157–158, a helper-only refusal returned a
negative paste result but left the registry able to issue the request and
temporarily dirty the session. Keep both failing controls and the initial
libcurl link error. The alternative at `6b66815` also vetoed locked media on
open. Cases 159–160 reused the exact clients from 150 and 158. No intent or
Undo entry appeared on three locked opens. Both writable opens inserted
once with one Undo entry before saving. All five copies matched XML and
independent re-exports. This probes single-view local ODT and plain text
via the registry. Shortcut input, live unlock and Save As transitions were
not tested here. A positive permission check cannot acknowledge navigation.

**Stock execution decision (161–163, `74b22ee`).** The stock control remains
unmodified. Stop adding ordering samples without a changed contract. The
following synthetic checks discriminate between three implementation choices.

- `permissionOrder` combined the real view check with the earlier VCL turn.
  All three checks and paste returns were positive. The direct write went
  to A1, rescheduling reached B1, and rescheduling with an intervening
  movement wrote A2. Preserve both failed exports, the initial private
  bus startup failure before probe execution and the deprecation warning.
- `permissionFence` retained five pre-write refusals. The owner revoked the
  claim on a view lock request even though the SDK still reported writable.
  No edit was attempted on that path. Real queued Tab and deliberately
  omitted Tab followed by independent navigation yielded identical
  confirmations and identical content XML. An effect check cannot identify
  which input ran.
- `tabListContext` compared a posted Tab with explicit next-cell navigation,
  each followed by a posted q. Release 25 unipoll and 26 threaded agreed in
  all four pairs of scenarios. On a plain paragraph both actions reached
  B1. At the beginning of a numbered paragraph, Tab deepened the list and
  produced qSeed in A1. Explicit navigation left the original list level
  and inserted q into B1. Each of eight saves was inspected again after a
  fresh process exported it. This excludes replacing a key with navigation
  even when a navigation result is available. See the pinned
  [Writer key handler](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/uibase/docvw/edtwin.cxx#L2146-L2192).

The negative decision concerns the tested stock integration. Keep 25.8 in
production. Investigate restoring the existing main-thread Kit loop in an
isolated build before designing a separate receipt API. Test callback entry
and teardown first. A correct first poll alone does not validate editing.

Full split waves, historical PARKED matrix, native IME, final DPR evidence and
M1 sign-off remain NOT RUN. Interim delta against `f20e06f` for the quarantined
candidate only (excluding 2,372 vendored/header metadata lines) is
`ADDED_CORE_LOC=0`, `ADDED_MODERN_LOC=476` including tooling/tests,
`REMOVED_MODERN_WORKAROUND_LOC=0` credited, `REMOVED_DUPLICATE_TEST_LOC=0`,
`PRIVATE_ENGINE_PATCHES_ADDED=0`, `PRIVATE_ENGINE_PATCHES_REMOVED=0`,
`UPSTREAMABLE_PATCHES=0`. No new frontend UNO knowledge or Engine v2 contract.

## Location and loader isolation

Default install layout:

```text
Application/
  libreoffice-modern
  lm-lok-worker
  launch
  qt.conf
  lib/             Qt shared libraries
  plugins/         Qt platform/input/image plugins
  qml/             Qt Quick and QtQml imports
  licenses/
  runtime/libreoffice/
    manifest.json
    program/
    share/
    LICENSE, NOTICE, ...
```

Application location is derived from `applicationDirPath`, not working directory.
Default bundled discovery requires a manifest. Explicit `--runtime` or
`LM_LO_RUNTIME` is a development override; system fallback requires explicit
`--allow-system-runtime` and still cannot bypass the ABI/build check. The package
entry `launch` removes developer runtime/profile/loader/import overrides and sets
a known application `lib` search path before exec. Packaged GUI startup audits
actual Qt mappings as well as the helper's LO mappings.

ELF executables use `$ORIGIN/lib` RUNPATH. The helper receives a fresh pre-exec
`LD_LIBRARY_PATH` of only its chosen runtime `program` and application `lib`;
it does not append the caller's path and removes LD_PRELOAD/LD_AUDIT/UNO_PATH/bootstrap
injection. Bootstrap URLs are percent-encoded for Unicode/spaces. Each helper
gets a unique temporary profile outside the runtime/personal profile.

On Linux, personal-profile rejection covers both the configured generic config
directory and the default `HOME/.config/libreoffice`, including existing ancestor
symlinks. Relocating `XDG_CONFIG_HOME` must not make the original personal profile
eligible for a helper. The relocation regression creates only owned fixtures and
also checks that a dedicated helper profile remains valid; it never opens personal
profile content. Exact current source/test identity is indexed in STATE.

Linux `/proc/self/maps` verifies LO internal modules load from the chosen runtime
and rejects mixed internal builds. The runtime and packaged application/Qt reports check ELF ldd and
RPATH/RUNPATH and preserves external dependency paths and warnings. Common OS/GPU
libraries remain host dependencies; this is not an all-distribution binary.
Hash validation is cached per process after full verification; changed manifest
or ordinary file metadata invalidates it. Complete inventory checks, including
hidden files and directory symlinks, still run before a cached success. Live mutation of an installation is
unsupported. These hashes identify content; they are not signed authenticity.

## Repeatable staging and relocation

For current 26.8 development packaging, use [the Linux preview flow](platform-compatibility.md#linux-development-preview).
`package-dev` verifies the compiled Kit pin and copies the manifest byte-for-byte.
The relocation probe generates its own Writer fixture and requires private
offscreen isolation. From a checkout with authorization for that isolation:

```sh
python3 scripts/test/run-isolated-gui-tests.py --offscreen \
  --owned-base .local/deployment-tests --suite-name desktop-relocation --timeout 240 -- \
  python3 scripts/runtime/relocation-test.py --package .local/desktop-preview \
    --destination '.local/移动安装 relocation' --output .local/desktop-relocation-evidence
```

When the runner inherits an active desktop session, the existing
[GUI isolation authorization](validation-development.md) also applies. The
probe preserves separate inventory audits before the move, after the move and
after launching Writer. Both actual loaded-library audits and the rendered PNG
must pass.

The 25.8 reference checkout retains the historical staging and packaging recipe:

```sh
python3 scripts/runtime/runtime-tool.py stage \
  --source "$LM_LO_RUNTIME" --dest .local/my-runtime/libreoffice \
  --version 25.8.3.2.0 --provenance 'Describe actual source/build provenance' \
  --dictionary-extension .local/runtime-input/english-dictionaries-2025.04.01.oxt
python3 scripts/runtime/runtime-tool.py verify .local/my-runtime/libreoffice
python3 scripts/runtime/runtime-tool.py package \
  --source "$LM_LO_RUNTIME" --build out/validation --dest .local/my-package \
  --version 25.8.3.2.0 --provenance 'Describe actual source/build provenance'
```

Destinations must not exist; no overwrite/delete of arbitrary paths. Copies use
reflink where available, never hard-link source libraries. Source `user`, `cache`,
`.lock` and SDK are excluded. All staged files have hashes; symlinks escaping the
installation, traversal, missing or unmanifested files fail verification.
Manifest records version/commit/tag/provenance/architecture/build configuration,
headers, licenses, compatibility, every file and dependency/RUNPATH details.

Strict audit currently fails for this historical installation: optional Java
`libofficebean.so` needs libjawt, and Python loaders need libpython3.13. The host's
other Python version is not substituted. Complete application/plugin audit also
found the host KDE JPEG-XR image plugin missing `libjxrglue.so.0`; this is retained
as an unresolved dependency in the historical evidence. `--allow-unresolved`
is an explicit development experiment. Verification reports
`dependenciesResolved=false` and the unresolved dependencies. `verify-package` hashes all executables,
Qt libraries/plugins/QML, notices and the runtime manifest, and re-audits both
application and runtime ELF dependencies; it does not qualify a release. No existing
LO features or failed dependencies are silently removed. A local Writer
relocation test can still establish the bundled Writer path's narrower boundary.

The current English linguistic extension is content-pinned separately from the
Core runtime. Its SHA256 is
`62590e3683064ac8605c9b89a1fabd2f6ff8654feafea16f1e25bbf595da3769`.
It uses the LibreOffice dictionaries source at exact commit
`60e2852c76bfa05b501658809ca4c1a2d4b06388` (the source selected by the
`libreoffice-25.8.3.2` Core tree) and includes both `th_en_US_v2.dat` and the
generated `th_en_US_v2.idx` required by the pinned MyThes loader. The earlier
`39ed13…` spelling checkpoint did not contain that generated index and therefore
is historical spelling evidence, not a usable Thesaurus package. Staging and
helper provisioning reject every other hash, copy the accepted OXT into an
owned runtime/profile snapshot, and never read a personal LibreOffice profile.
The binary asset remains an external runtime input; it is not committed to this
repository or treated as a release-ready dependency bundle.

## License and release gates

Original LO LICENSE/NOTICE/CREDITS are copied, as are available host Qt package
license/provenance records. The accompanying redistribution notes describe
unfulfilled source/notice/replacement requirements. See official
[LibreOffice licenses](https://www.libreoffice.org/licenses/),
[Qt licensing](https://doc.qt.io/qt-6/licensing.html) and
[Qt deployment](https://doc.qt.io/qt-6/linux-deployment.html).

**Blocked for release**: clean reproducible CI artifact/build configuration,
full dependency closure (including Java/Python and JPEG-XR), corresponding source/license
clearance and supported Linux baseline. Non-Linux deployment and loader audits
are NOT RUN. No runtime binaries, local packages or large logs are committed.

## Writer font dispatch and selection state

The pinned 25.8.3.2 contract is `FontHeight.Height: float` (points) for
`.uno:FontHeight`, and `CharFontName.FamilyName: string` for `.uno:CharFontName`.
The member names and types come from official
[svxitems.sdi](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/sdi/svxitems.sdi),
the command items from [svx.sdi](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/sdi/svx.sdi),
and conversion from [textitem.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/editeng/source/items/textitem.cxx).
For example, the LOK JSON argument is
`{"FontHeight.Height":{"type":"float","value":18.5}}`.
The official [FontSizeBox](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svtools/source/control/ctrlbox.cxx)
uses 2–999.9 points with one decimal digit; the selector slice should validate
that range rather than silently clamp an invalid input.

`LOK_CALLBACK_STATE_CHANGED` reports `FontHeight=<number>` and
`CharFontName=<family>`. The [LOK state serializers](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/control/unoctitm.cxx)
lose the enabled/DONT_CARE distinction: `0` / empty can mean mixed formatting
**or** disabled/unavailable state. Never substitute a catalogue default or
claim every empty state means a mixed selection. Document readiness, read-only
and verified text context remain independent applicability gates.

[WriterCharacterStylesTests](../tests/writer/WriterCharacterStylesTests.cpp) (formerly `FormattingTests`) uses generated owned documents
with 12 pt Liberation Serif / 18 pt Liberation Sans paragraphs. It verifies
initial and cursor state, mixed selection, typed 18.5 pt / Liberation Mono,
native synchronization, Undo/Redo, dirty, save/reopen under a Unicode path, and
read-only rejection. These are native contract tests; selector interaction and
all Writer formatting features require their own evidence. Official source
hashes and equality checks against runtime revision `f48bd21` are retained in
ignored `.local/core-formatting-2026-10-12/official-sources.json`.

Writer's argument-free `.uno:Grow` and `.uno:Shrink` commands use a separate
contract from the typed selector. The pinned [command declarations](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/sdi/svx.sdi#L11672-L11705)
are `SfxVoidItem`; no JSON property is accepted. The Writer implementation
[steps every applicable font-height range by 40 twips (2 points)](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/shells/txtattr.cxx#L257-L310),
clamping to 2–999.9 points, and its state logic disables a direction when a
uniform value or any mixed segment is already at that direction's bound. The
pinned LOK state subscription does not expose Grow/Shrink enabled callbacks,
so the application derives only the safe uniform case from the current
`FontHeight`, writable text context and document generation. `FontHeight=0`
does not expose individual mixed values; both actions therefore remain
disabled for mixed-size selections rather than risking a boundary no-op after
dirty intent has been reserved.

Font Color uses the separate official `SID_ATTR_CHAR_COLOR` contract. Writer
25.8.3.2 routes `.uno:Color` through `ExecTextCtrl` / `GetTextCtrlState`, while
the SVX color controller dispatches `{"Color":{"type":"long","value":RGB}}`.
The application accepts only exact `#RRGGBB`, converts it to that 24-bit long,
and never derives current state from a QML swatch. Native decimal callbacks map
back to normalized lower-case RGB. Core serializes both automatic color and a
mixed selection as `-1`; the UI therefore reports this as indeterminate and
does not invent which case applies. The Classic popup contains the 120 exact
entries from release `extras/source/palettes/standard.soc` (SHA256
`2bc5d546c4e8c11e9079782d79973cb910d71e4c46ac796ad5e483fef9f1ecc9`),
which is byte-identical to the pinned runtime palette. Controlled red/blue
paragraphs verify cursor/mixed state, strict input, native synchronization,
Undo/Redo, dirty protection, save/reopen, readonly and helper restart; ODF
oracles independently verify the persisted `fo:color`. The generic Core receipt
can be `success=false` after a real mutation, so state/history/save evidence—not
that receipt alone—owns completion. Automatic/custom color UI and color-dialog
management remain outside this bounded v1.

Character Highlighting uses a distinct slot and cannot inherit the Font Color
argument contract by analogy. The pinned 25.8.3.2 sources define
`SID_ATTR_CHAR_BACK_COLOR` as `SvxColorItem CharBackColor`; the desktop palette
dispatches `CharBackColor.Color: long`, and Writer exposes the visible
`RES_CHRATR_HIGHLIGHT` (falling back to `RES_CHRATR_BACKGROUND`) through
`.uno:CharBackColor`. A LibreOffice-reserialized two-color fixture publishes
yellow `16776960`, cyan `65535`, and mixed `-1`; a one-color fixture publishes
yellow for cursor and full selection, so the state contract is independently
observable.

The mutation contract is **PARKED** for the pinned LOK. On both mixed and
uniform selections, the official desktop member plus bounded compatibility
variants (`CharBackColor`, `Color`, and deprecated `.uno:BackColor`) all return
without mutation: dirty remains false, Undo/Redo counts remain zero, and saved
ODF retains the original `fo:background-color`. Read-only remains unchanged as
expected. The application therefore keeps the official slot as a disabled
fixture rather than presenting a color picker that cannot reliably edit the
document. Resume only when LOK exposes a reproducible typed dispatch with
state, history, read-only, and save/reopen evidence. Ignored
`.local/char-back-color-preflight-2026-10-15/verification.json` indexes the
official-source hashes, state probes, six mutation attempts, ODF oracles, and
retained negative evidence.

The editor's save operation passes `TakeOwnership` to LOK `saveAs`, for both
in-place save and an explicitly chosen ODT/DOCX destination. Official
[doc_saveAs](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/desktop/source/lib/init.cxx)
otherwise uses `storeToURL` (save a copy); `TakeOwnership` selects `storeAsURL`,
updates Core's document location and resets its native modified state. Without
it, the shell's clean state after a successful copy diverged from Core: the next
format edit stayed dirty-unknown and emitted no new ModifiedStatus=true.
`saveThenFormatAgain` verifies successive native dirty/clean cycles and a new
Unicode destination plus save/reopen. Epoch/request/edit-generation protection
remains independent; a successful save never clears edits made after its request.


The read-only save guard compares filesystem identity, including symlinks, hard links
and alternate path spelling, rather than only URL strings. A controlled preflight
proved the old symlink alias was accepted and changed the original bytes. Source6eaa2a1
rejects same-file aliases before dispatch, fails closed on unexpected identity-query
errors, and still permits a genuinely new target. Foundation verifies rejected aliases,
original hashes and new-copy/reopen; the copy retains its native LoadReadonly setting.
A standalone Unicode DOCX/ODT roundtrip also preserves later-edit guards and repeated
Save. Exact source/runtime/negative evidence is in STATE. The ordinary Save As UI now
uses a strict `saveAs(url, format, expectedEpoch)` fence: empty/nonlocal targets,
mismatched ODT/DOCX suffixes and stale documents are rejected. A fresh public Qt
FileDialog preserves overwrite confirmation; accepting DOCX requires a foreign-format
warning, and changing to ODT requires a new target/overwrite choice. Cancel never calls
the legacy empty-URL Save. Menu, palette, shortcut, actual dialog, request lifetime,
read-only new copy and independently checked DOCX/ODT round trips are covered by the
current STATE checkpoint. Arbitrary conversion fidelity and advanced filter options
remain outside this bounded slice.

Save a Copy is a separate non-owning ODT operation. `saveCopy(url, expectedEpoch)`
uses `saveAs(..., "odt", nullptr)` without `TakeOwnership`; it never changes the
current document URL/title, dirty acknowledgement, edit generation, Undo or Redo.
The session and helper independently reject the current document and filesystem
aliases, including symlink and hard-link identities, and raw `.uno:SaveACopy` cannot
bypass the typed API. The public Qt FileDialog owns confirmation before overwriting an
ordinary existing target. The request carries immutable request/epoch/target identity;
stale or late receipts are quarantined. Timeout, disconnect or helper death leave the
output state unknown, keep recovery protection active and require bounded helper
replacement before another document is opened. Writable-dirty and read-only source
copies have independent reopen and ODF semantic oracles. This bounded v1 is ODT-only.
Path-identity TOCTOU or symlink replacement after validation, encrypted/signed/password
documents, remote or non-ODT targets and power-loss atomicity remain NOT VERIFIED.

Default PDF export now uses `exportPdf(localUrl, expectedEpoch)` and independent
ExportPdf/ExportedPdf IPC messages. The worker uses LOK saveAs(pdf) without
`TakeOwnership`; receipts never change editable URL/title, edit generation, dirty
or Save acknowledgement. Local suffix/epoch and filesystem-equivalent aliases are
checked; stale request/epoch receipts are ignored. Pending Save/export cannot interrupt
one another. A 30s unknown-output timeout and transport/helper failure preserve
unsaved recovery protection; reopening a stalled helper first performs bounded teardown.
Immutable receipt targets survive reentrant observers that start a second export.

Actual official Standard/File/palette entries use the local chooser/API, not guessed
UNO option JSON. Fresh public FileDialog retains overwrite confirmation and fallback
Popup.Item; focused buttons accept Return/Space through the normal button path.
Save/Discard are unavailable while export is pending; Cancel cancels the close request,
allowing export and later editing to continue. The exact source in STATE passed real
readonly export, invalid/alias/overwrite/cancel, late-edit PDF snapshot plus independent
ODT save/reopen, crash and timeout recovery. Advanced options/PDF-A/signing, arbitrary
fidelity/native GTK/physical HiDPI and narrow PDF chooser remain NOT RUN.
Initial standalone teardown crash and later DPR2 stale target/timeout failures remain
indexed; no old-target write/data loss is inferred from an overwrite confirmation.
The PDF filename prefill and mixed system/toolkit locale remain observed UI gaps.

Direct EPUB export uses `exportEpub(localUrl, expectedEpoch)` and separate
`ExportEpub` / `ExportedEpub` IPC messages. The worker calls the pinned runtime's
`saveAs(..., "epub", nullptr)` without `TakeOwnership`; it therefore preserves the
editable document URL/title, edit generation, dirty and Save acknowledgement, and
Undo/Redo history. EPUB and PDF share one explicitly kind-tagged portable-export
slot, so a stale completion for one format cannot confirm or clear the other. The
session and helper both reject relative paths, wrong suffixes, current-document
aliases (including symlink and hard-link identities), non-regular targets, stale
epochs, overlapping save/export, and raw `.uno:ExportToEPUB` /
`.uno:ExportDirectToEPUB` dispatch.

The package oracle requires the ZIP `mimetype` entry to be first and uncompressed,
`META-INF/container.xml` to identify the root package, an EPUB 3 OPF package, and
actual XHTML content. The exact source in STATE also verifies writable and readonly
export, overwrite/cancel, timeout, helper loss/restart, a late completion after the
document changed, and a later independent ODT save/reopen. The connected Classic
entry is only **Export Directly as EPUB**; the options-based **EPUB...** entry stays
disabled until its native option/state contract is available. Arbitrary reader and
layout fidelity, advanced EPUB options, target-identity TOCTOU after validation,
remote output, encrypted/signed documents and power-loss atomicity remain
**PARTIAL / NOT VERIFIED**.

Embedded PNG insertion is a bounded application feature (`writer.insertImage`), not an
image-management feature. The pinned [Writer handler](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/uiview/view2.cxx)
and [SDI contract](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/sdi/svx.sdi)
define FileName:string (encoded local URL) and AsLink:boolean false. The local public
PNG picker dispatches only through DocumentSession.insertImage with its captured epoch.
GUI and helper independently gate writable/collapsed native paragraph and cursor context,
known EMPTY graphic selection, no composition, no recovery or concurrent save/export.
The helper rechecks actual paragraph/caret/read-only before sending UNO; stale context
cannot replace an existing selected graphic or delete a text range. File limit is16 MiB;
PNG header/decode budget is64 MiB, without guessing a native command enabled state.
Pre-dispatch rejection resolves only the matching unchanged intent; async failure keeps
unknown unsaved changes. A queue acceptance is not a modification receipt. Native result
and confirmed ModifiedStatus govern success/dirty; save generation/request fences remain.
Actual official toolbar/menu/palette and keyboard/Accessible tests cover cancellation,
invalid PNG, native insertion, Undo/Redo, ODT save/reopen without the original PNG and
continued Chinese input; independent ODF/pixel checks preserve original paragraph text.
Image replacement, management, JPEG, protected contexts, physical display and Human
acceptance are NOT RUN. Generic helper crash tests do not prove image-specific in-flight
failure. Source/evidence identity is in STATE; native preflight alone was not Feature PASS.

Table insertion is a bounded real API/Classic UI slice, not native preflight only.
Pinned Writer SDI/handler require Columns/Rows SfxUInt16Item (`unsigned short` JSON).
Frontend and helper reject zero/out-of-range/>256-cell dimensions, stale epoch, readonly,
noncollapsed/graphic/unknown paragraph or composition before dispatch. Official selection
deletion and native-dialog fallback are never used as parameter UI. Void success=false is
not an unchanged proof; existing intent/edit-generation/save protections remain.
Core focused-paragraph cache can be stale after table history/cell navigation. Worker
invalidates the snapshot before those operations; only fresh paragraph/selection/cell
callbacks restore it, not caret-offset-only callback63. Replacement/new insertion reject
unavailable context. Actual native text input/Fcitx/cancel/Undo/ODF save/reopen and public
SpinBox valid/live no-blur/default-Return behavior are in STATE. Missing context has an
explicit diagnostic, distinct from actual text selection/readonly/epoch. Automatic
paragraph restoration, conservative Tab dirty unknown and arbitrary replacement remain
PARKED; nested/protected/table management and physical/Human validation are not claimed.

Native font suggestions use the document's `getCommandValues(.uno:CharFontName)`
with `SAL_LOK_OPTIONS=unipoll:compact_fonts`. The official
[25.8 Core implementation](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/desktop/source/lib/init.cxx)
provides a flat `FontNames` array; the legacy object repeats every size and treats
dots in family names as property-tree paths. The helper reads this once per open,
accepts at most 1 MiB / 8192 names / 256 UTF-16 units per name, and sends it in the
epoch-tagged Opened message. Malformed/empty/over-budget catalogues stay empty
with an explicit nonfatal error; document editing and native selection value are
independent. Closed/crashed/loading sessions expose no stale choices. No Qt font
list substitutes for Core. A missing requested family can remain the document's
native value while Core substitutes glyphs; catalogue membership does not rewrite it.

2026-10-12 targeted actual runtime observed 734 Core families, preserved a deliberately
missing requested family, and exercised the actual Classic popup with exactly one
dispatch and restored document focus. This is environment-specific capability,
not a cross-platform font guarantee. Deterministic tests cover malformed/empty/large
responses and preserve dotted/Chinese names; CJK text shaping remains unverified.


## Existing paragraph style selection

The official [sfx.sdi StyleApply slot](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/sdi/sfx.sdi#L4444)
accepts `Style:string`, `Template:string`, and `FamilyName:string`.
[Writer docst.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/app/docst.cxx)
resolves `Style` (internal name) with `FamilyName=ParagraphStyles` to DisplayName;
`Template` is the UI-name path. Only existing native catalogue names or actual
observed paragraph display names are accepted. The observed-name set is bounded
to 8192, cleared when the document becomes unavailable, and never guesses translations.
Unknown text does not create a style or invoke an argument-free headless dialog.

`getCommandValues(.uno:StyleApply)` supplies internal `commandValues.ParagraphStyles`
([Core implementation](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/desktop/source/lib/init.cxx));
other families and the `Commands` array, including ResetAttributes, are excluded.
The same 1 MiB / 8192-name / 256-unit limits apply to each catalogue.
The native StyleApply callback reports a representative paragraph style, not a
uniform/mixed aggregate. A selection barrier does not flush every async state
callback: an initial LMBodyB observation settled to LMBodyA after SelectAll.
Tests now wait for the actual settled state; the earlier observation is retained.

Actual named-style fixtures exercise LMBodyA/LMBodyB, applying Heading 1 across
both, Undo/Redo restoring the distinct paragraphs, dirty, save/reopen, readonly,
and the internal `Text body` versus native display `Body Text` alias. Applying
a known display alias to a mixed selection is verified even after the current
representative changes to Heading 1. Style creation/editing/management and full
localized catalogue display mapping remain unimplemented.

Actual QML exposed additional boundaries: model installation can select the first
font without a native state, and editable ComboBox emits activated on focus-out
([Qt 6.11.2 implementation](https://code.qt.io/cgit/qt/qtdeclarative.git/tree/src/quicktemplates/qquickcombobox.cpp?h=6.11.2)).
Selectors restore model indices from native value, keep unknown values empty,
distinguish unedited Tab traversal from Enter application, and close popups on
unavailable state. Some inherited-style documents do not emit initial font/size
callbacks until cursor movement. They stay empty/disabled; no hidden navigation
or catalogue fallback is used to pretend current state is known. Initial native
state completeness on those documents remains PARTIAL and needs a supported
state-query/bootstrap contract.


## Default bullets and numbering

Official [svx.sdi](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/sdi/svx.sdi)
exposes DefaultBullet / DefaultNumbering with optional `On:boolean`.
[Writer txtnum.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/shells/txtnum.cxx)
uses that value when supplied and otherwise toggles `SelectionHasBullet/Number`.
The bounded Registry slice uses the official argument-free toggle, with actual native
IsActivePayload boolean checked state; it never optimistically flips a fixture.
Availability requires ready, writable native view, verified text context and an observed
boolean. Close/crash clears observation and disables both commands.

[Selection predicates](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/core/edit/ednumber.cxx)
walk selected text nodes; a nonempty unlisted paragraph produces false. This native
boolean is not a three-state mixed-selection API. Real tests cover a mixed selection
where applying bullets makes both paragraphs listed, Undo restores the distinct state,
and Redo restores both. The original official command locations, order, separator and
resource identities stay unchanged; only verified Registry adapters are added.

Native preflight verifies both toggles, explicit On:boolean, Undo/Redo, confirmed dirty,
three saves/reopens, readonly rejection, and extracted ODT list-level definitions with
two original text paragraphs (or no list when toggled off). This implements default
lists only: list-format dialogs, custom levels, restart/continue controls, nested lists,
complex scripts and protected-section behavior are not included in this slice.

## Paragraph line-spacing presets

Official [svx.sdi](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/svx/sdi/svx.sdi)
defines argument-free SpacePara1 / SpacePara115 / SpacePara15 / SpacePara2.
[Writer txtattr.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/shells/txtattr.cxx)
sets automatic single spacing or proportional 115/150/200 percent. The bounded
Registry slice connects only 1 / 1.5 / 2, whose native boolean status subscriptions
exist in [unoctitm.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/control/unoctitm.cxx).
SpacePara115 is absent from that subscription inventory and the real preflight did
not observe its callback; its original Classic entry remains disabled. No generic
LineSpacing dialog or guessed typed argument is sent.

Availability requires ready, writable native view, verified text context and an
observed boolean. Missing initial status keeps the entry disabled; it is not inferred
from a font/style catalogue. Mixed or unsupported spacing can leave all three flags
false, as Writer's actual item-state calculation does; this is not an invented mixed
state. Close/crash clears observations. Actual menu mutation returns focus to the
document; Escape cancellation restores the originating menu control.

The native preflight saves all four values and independently checks both paragraphs'
ODT `fo:line-height` as exactly 100%, 115%, 150% or 200%, retaining the original text.
Registry tests exercise distinct paragraph values, mixed selection, Undo/Redo,
confirmed dirty, save/reopen, readonly and malformed/cleared status. QML tests exercise
mouse, Return/Space, native checked/accessibility state, menu focus and narrow paths.
These are preset slices; arbitrary line/paragraph spacing and full paragraph dialogs
remain unimplemented. Latest complete-candidate evidence and source are in STATE.

## Paragraph spacing increase/decrease

The official argument-free ParaspaceIncrease / ParaspaceDecrease commands and
EnabledPayload subscriptions are present in the pinned svx.sdi / unoctitm.cxx.
[Writer viewtab.cxx](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/uiview/viewtab.cxx)
increments or decrements both upper/lower paragraph margins by 57 internal twips,
clamping to 0..5670. Its state handler disables both actions for mixed margins,
Decrease at zero, and Increase when both margins reach the limit. Registry observes
these native enabled/disabled values, with ready/writable/text-context gates; it
does not calculate limits or infer availability from fixture values.

This Writer handler takes a const SfxRequest and does not mark it Done. The Sfx
dispatch listener therefore reports success=false even when the real document changed.
In [Kit's listener](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/desktop/source/lib/init.cxx),
wasModified is captured before dispatch; it is not an after-change flag. These result
fields must not silently discard pending edits. Native ModifiedStatus, actual
Undo/Redo and saved content establish the mutation. The existing generation/epoch
save protections remain in force.

Tests save/reopen four uniform margin values (57/114/57/0 twips), verify both original
paragraphs, native mixed/zero/maximum disabling, readonly/crash and real toolbar input.
Exported ODT decimal lengths are converted back to the nearest integer twip for this
serialization check; the application sends no typed spacing value or unit conversion.
Official GenericCommands ContextLabel/TooltipLabel supplies the full accessible names
for the short Increase/Decrease entries. All official positions, sources and icons
are preserved. Arbitrary upper/lower editors and paragraph dialogs remain outside
this bounded incremental workflow; final source and full regression are indexed in STATE.

## Bounded list-level indent slice (2026-10-12)

`.uno:IncrementIndent` / `.uno:DecrementIndent` are official argument-free commands
(`svx.sdi`). Writer `textsh1.cxx` changes list level through `NumUpDown` in list
context, and otherwise changes paragraph margin. Kit uses EnabledPayload for both.
The Registry only enables this slice when an observed native DefaultBullet or
DefaultNumbering boolean identifies the current list and native indent availability
is observed enabled; readonly/unavailable/malformed/crash disables it. Native list
state transitions refresh availability, without optimistic checked or level values.
The first/last supported levels remain native, not guessed Qt numeric state.

Plain paragraph indent remains disabled. A controlled width-boundary experiment in
`.local/core-formatting-2026-10-12/indent/` saved a 14.1752in left margin while
IncrementIndent still reported enabled and caret rendering stopped moving at x11367.
`SwEditShell::IsMoveLeftMargin` reads RES_LR_SPACE, but `SwDoc::MoveLeftMargin` reads
and writes RES_MARGIN_TEXTLEFT; the corresponding release/Dev source files match.
The initial native guard assumption failed twice and is preserved, including raw
callbacks, ODT, source hashes and an isolated candidate patch. No viewport-based
margin limit is invented. Zero-margin Decrease also calls native SetModified even
when its displayed margin is unchanged; native dirty protection is retained.

Real default bullet/number list levels, Undo/Redo, save/reopen and boundaries are
validated separately from ordinary paragraph indent. Custom definitions, restart,
protected/RTL contexts and a full style manager remain outside this bounded slice.

## Native paragraph alignment slice (2026-10-12)

`writer.alignLeft/Center/Right/Justify` use argument-free `.uno:LeftPara`,
`.uno:CenterPara`, `.uno:RightPara` and `.uno:JustifyPara`. Official `svx.sdi` and
Writer `txtattr.cxx` directly set paragraph adjustment; no guessed enum/JSON is sent.
`sfx2/source/control/unoctitm.cxx` subscribes all four as IsActivePayload booleans.
The existing left/center/right identities now require ready, writable, verified text
context and observed true/false state just like the new Justify identity. Close/crash
clears state; malformed payload disables it; readonly cannot be bypassed by a stale
boolean. Checked state comes from Core, not local activation.

Uniform paragraphs and cursor changes select the corresponding native flag. Mixed
alignment invalidates Writer's adjustment item, and IsActivePayload's default false
can leave all four flags false; this does not invent an aggregate mixed value or pick
a default. Native callbacks after Undo/Redo and save/reopen own current state. The
controlled normal LTR fixture persists ODT `fo:text-align=start/center/end/justify`
with original text. RTL, protected regions and special HTML contexts remain NOT RUN;
IsActivePayload alone does not expose all native disabled-context reasons.

Official release/runtime-revision sources and native preflight are in ignored
`.local/core-formatting-2026-10-12/alignment/`; related full candidate identity is
recorded in STATE. Ctrl+J is the official en-US JustifyPara accelerator. Original
Classic SVG, slot position, order and reference metadata remain unchanged.

## Direct current-cell row/column insertion slice (2026-10-13)

`TableStructure` is a typed, epoch-fenced request for the four direct Before/After insertion
slots in `engine/TableActions.h`; no UNO arguments are sent. Writer25.8 SDI rows are
SfxVoidItem, columns SfxImageItem, both with empty input arguments; native enabled
subscriptions do not depend on this item type. Generic command/Count requests are refused.

Frontend and worker independently require observed native enabled, actual writable view,
fresh matching paragraph/caret, collapsed selection and no composition/object selection.
Only one structural request may be pending; native receipt releases it, pre-dispatch rejection
can prove unchanged, while timeout/transport failure keeps unknown edits and recovery
protection. Native success=false is not an unchanged proof. Context is invalidated before
dispatch; lifecycle/epoch clearing and save-generation fences remain. The real Table menu
returns focus to the document; Registry owns availability and identity. Tests include A1/B2
with multiline A2, exact shifted cell positions, Undo/Redo/save/reopen, stale queued selection,
readonly, duplicate queue and helper failure. Full Table and protected/nested contexts are not
claimed. STATE indexes exact source and current full/negative evidence.

## Guarded current-cell deletion (2026-10-13)

The existing typed TableStructure allowlist also includes DeleteRows/DeleteColumns/DeleteTable:
three official SfxVoidItem() argument-free slots, original Table > Delete order and Registry IDs.
Insertion guards, single pending/rejection/late receipt/epoch/helper/save-generation fences
remain. A1/B2 and last row/column removal, actual readonly table, exact ODF history/reopen and
queued interruption are tested. Removing the last row/column removes the whole table.

DispatchResultListener wasModified is a PRE-DISPATCH IsModified snapshot (official init.cxx),
not a mutation result. DeleteTable destroys its shell and can return success=false while modifying.
Neither false field proves unchanged. Show unconfirmed completion and retain dirty/save protection;
only positive pre-dispatch rejection or the authoritative native/save contract can reconcile state.
ReadOnlyDoc=true, argument-free JumpToNextTable is navigation and does not mark readonly
documents dirty; explicit parameters remain refused. No multi-cell/merge/nested claim.

## Guarded selected-image wrapping (2026-10-13)

ImageWrap is a typed, parameter-free request for six official SfxVoidItem slots in
engine/ImageActions.h. GRAPHIC_SELECTION must identify a WriterGraphic with valid positive geometry
and a bounded numeric document-local ID; a monotonic generation and epoch fence the selected object.
Clipboard selection type and stale SVG exports cannot substitute for current image identity.
Both GUI and helper invalidate context before input/selection/general commands and require fresh
native availability and independently checked writable view. A raw wrap command with arguments is
rejected before creating an edit intent. One pending operation is allowed; close/failure/epoch clear
context, while timeout or uncertain receipt preserves unknown edits and save/close protection.

Native Wrap state is EnabledPayload, not a checked mode. The Registry therefore does not synthesize
checkmarks. SfxVoid false can still change image layout: an unconfirmed-completion warning remains
visible with dirty protection; it is not presented as confirmed success and does not clear dirty.
Immediate Save queues behind the already-dispatched wrap and is verified by saved ODF and reopen.
Six native modes, Undo/Redo, readonly, stale queued input, duplicate requests and helper interruption
have bounded application tests. Original Format menu order and disabled unsupported entries remain.
Reopened writing-mode/background materialization is explicitly PARTIAL; arbitrary style fidelity is
not claimed. Anchor/Page/Frame and other management do not become supported through this allowlist.

## Guarded manual page-break candidate and literal-search contract (2026-10-13)

InsertPagebreak is an argument-free non-toggle SfxVoidItem. Session and helper independently fence
native collapsed text/cursor/availability/epoch/readonly. Pending is reserved before edit-intent
signals; raw commands/unverified arguments/stale epoch are rejected before mutation. Failure/15s
no-receipt retain unknown dirty and close protection; late receipt recovers. False is not proof of
unchanged state. Original save request/epoch/edit-generation fences remain. Normal body ODF/history
and actual new-page typing pass; high complete DPR2 gate is PARTIAL due unchanged Save As preselection.
Parameterized InsertBreak/header/table/protected/RTL/custom-page-style support is not established.

Native Find preflight verifies the official Find Bar parameter sequence: SearchString:string,
CellType:short VALUE1, Backward:boolean, SearchFlags:long0, TransliterateFlags:long (documented case/
diacritics flags), Command:short FIND0 or FIND_ALL1, AlgorithmType:short ABSOLUTE0,
AlgorithmType2:short ABSOLUTE1,
SearchFormatted:boolean false, UseAttrItemList:boolean false. Parser maps short/long explicitly.
ExecuteSearch can also Replace: do not classify its unrestricted raw arguments as ReadOnly. Native
SEARCH_RESULT_SELECTION has searchString and rectangle entries; part/highlightAll are serialized
strings. SEARCH_NOT_FOUND and actual selection/caret, not just receipt, prove the result. Native
search preserves controlled content.xml and user Undo/Redo/dirty/readonly. Application candidate
`5854833` exposes validated literal FIND and bounded FIND_ALL, never raw ExecuteSearch.
Session/helper have epoch/ticket/single-pending and cancellable child deadlines. Callback geometry,
selection, identity and native receipt are required; malformed/timeouts fence Find until reopen,
late epoch/ticket results are ignored and helper exit completes pending state. Search adds no edit
intent and never clears prior dirty. Actual five-save oracle checks complete content.xml equality.
Local UI candidate `45a48a2` dispatches the vendor Findbar identity locally, retains query focus,
reveals actual matched geometry and restores document focus on Escape. F3/ShiftF3 are field-local
per official FindTextFieldControl; Writer global accelerator identities remain untouched.
FIND_ALL additionally requires the exact query, `highlightAll=true`, Writer part `0`, 1–256 entries,
at most 1024 bounded rectangles and a 64 KiB payload; its count comes from structured entries, never
concatenated selected text. It shares the search ticket and invalidates prior current-match replacement
identity. Targeted native/UI and the registered HIGH gate are VERIFIED WITH the known unrelated Save As
qualification; physical DPI and complete official visual parity remain NOT RUN/PARTIAL. Regex and
diacritics controls remain unavailable.

Find availability通知有界修复（bacc0d9）：只读文档的text context失效/恢复也更新changed，
不能依赖一直为false的imageInsertionAvailable。真实QQml binding和旧epoch注入、恢复后native
中文搜索/原文件字节保持已验证。Find Bar（6c5518d）同时检查发送query与MatchCase快照，
pending期间用户改变选项后，旧结果不标记新选项；新选项再次搜索仍走相同typed native API。
这两个Task不清除dirty、不改变原参数/Registry；当前完整共享HIGH/SaveAs门禁仍PARTIAL。


### Physical page navigation preflight — 2026-10-13

The pinned [Writer implementation](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/uibase/uno/unotxdoc.cxx)
implements `setPart(n)` as `GotoPage(n + 1, true)` and `getParts()` as page count.
The [public wrapper](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/desktop/source/lib/init.cxx)
and this Writer file are byte-identical at the local Dev f48 revision; this does not prove whole-release binary equality.
The [SDK](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/include/LibreOfficeKit/LibreOfficeKit.hxx)
explicitly distinguishes Writer page rectangles from parts. Actual `getPart()` remains zero after jumping to page8;
never use it as the physical page number.

The owned eight-page native preflight verifies target-page caret geometry and focused text for first/middle/last,
readonly navigation and unsaved edit/history/save/reopen. Pure navigation preserves exact `content.xml`; Undo
preserves exact body and styles; Redo/reopen contain only the expected Z plus its native rsid span. The first wrong
part-number hypothesis, overly literal plain-Z oracle and a rejected corrupted ODF remain in ignored
`.local/page-navigation-preflight-2026-10-13/verification.json`. This is a contract preflight, not an application
API or UI feature. Page bounds, stale epoch, helper failure and actual Go To Page UI remain NOT RUN/NOT IMPLEMENTED;
`.uno:GotoPage` is a VCL dialog with no verified typed page argument and must not be guessed.

The subsequent application API Task uses `goToPage(physicalPage, expectedEpoch)` with a single monotonic
ticket, current text/cursor/native rectangle snapshot, fresh native bounds (1–65535) and actual page/caret
geometry confirmation. Both GUI and helper reject stale documents; the helper rechecks collapsed text context,
composition/object selection and geometry before dispatch. Readonly navigation is allowed. Counts and current
physical page come from `getParts()` plus `getPartPageRectangles()`/native caret, never a part index or fixture.
Metadata parsing is bounded to 1 MiB. Reflow is checked again before completion. Raw `.uno:GotoPage` is rejected
at both boundaries because it opens a VCL dialog. One owned worker deadline (10s) and client deadline (15s)
stop on finish/reset/failure; timeout blocks retries until reopen and late tickets cannot complete a new request.
Navigation does not create edit intents or clear dirty/history. Existing conservative Undo clean-state protection
remains; save confirms it. Actual API tests cover bounds, stale snapshots, first/middle/last/same page, readonly
file, five saved ODFs, Undo/Redo/reopen, malformed/late results and helper kill/restart.
Evidence `.local/go-to-page-feature-2026-10-13/api-3/`: Logic5/Formatting9; earlier failed test assumptions and
invalid overlapping build are retained. This is a bounded ordinary collapsed text-cursor Task; UI and shared HIGH
Feature Gate are still pending. Tables/object contexts, protection/RTL and full Classic parity are not claimed.


Navigation key completion is an IPC execution receipt, not a fabricated native cursor rectangle or
mutation acknowledgment. Only normal/Shift/Ctrl navigation key inputs request a nonzero ticket;
Alt/Meta preserve their previous ordinary dispatch. The client and worker fence document epoch,
the session drops stale/unready receipts, and the view consumes only its current monotonic ticket.
Scroll/zoom/focus/session/subsequent key changes cancel pending reveal. A boundary no-op can reveal
its unchanged cached native cursor after actual key execution; genuine cursor changes retain the
existing follow path. Dirty, edit generations, native context guards and bounded transport queues
are unchanged. Source938 Task evidence is bounded; source65 shared HIGH execution now passes17/17 and both DPR71/71.
The prior Quick Save As post-Ready selection mismatch remains PARKED, not fixed by this navigation patch.

### Guarded table selection

`selectTableSelection(uno, expectedEpoch)` is a typed read-only selection operation, independent of the
generic edit dispatcher. Its allowlist is the parameterless Writer 25.8.3.2 slots `.uno:EntireCell`,
`.uno:EntireRow`, `.uno:EntireColumn` and `.uno:SelectTable`; all other identities and every parameterized raw
dispatch fail closed. The frontend exposes the four actions only for a fresh single-level table-cell snapshot
with native selection type `NONE` and known-empty graphic selection. A request captures the command identity,
document epoch, a monotonic table-context generation, row/column, table dimensions, focused paragraph and
caret. The helper re-reads and compares all values before posting that exact allowlisted command. Readonly
documents are intentionally allowed.

The cell identity comes from bounded parsing of `LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED`. `inList` enters at
most eight levels, `outCount` leaves only known levels, dimensions are 1–65535, and row/column must be in range.
Only exactly one table level is exported to the client. Malformed, outside-table and nested contexts clear the
v1 availability rather than guessing. A successful completion requires the matching UNO receipt and actual
native text-selection kind. The verified 25.8.3.2 `.uno:EntireCell` path reports `success=false` even when its
cell range is observably correct, so that command alone treats the matching boolean receipt as an execution
receipt and still requires actual `LOK_SELTYPE_TEXT`; Row, Column and Table require `success=true`. Session and
worker have independent bounded deadlines; epoch/ticket matching ignores late results, and helper failure clears
the pending client ticket. Timeout/malformed transport blocks retries until reopen; an ordinary stale cell
rejection can recover after a fresh callback.

Selection creates no edit intent and never clears existing dirty state or adds Undo/Redo history. A controlled
2x2 preflight proves the exact Cell, Row and Column selected text at B1, the corresponding readonly A1 ranges,
outside-table rejection, zero history/dirty and identical `content.xml` across nine native scenarios. Product
tests add all four Classic entries, stale epoch, raw-argument refusal, exact saved ODF, readonly, mouse/Return/
Space, focus and Accessible state. The shared typed path also covers queued stale cell movement, duplicate
requests, late result and helper disconnect/restart. Nested/protected/complex table contexts remain DEFERRED;
the bounded v1 never extrapolates their selection semantics.

The following selected-text Task closes ordinary Find → Go to Page. A new native preflight on source18
observes real `start=0/end=23/cursor=23` and caret/page geometry after Find, then proves exact navigation
`content.xml` and the same five-file history oracle. The client now captures its observed anchor; the worker
requires both actual native selection endpoints as well as paragraph, cursor, rectangle and epoch. Missing or
wrong anchors cannot authorize a selected-context request; collapsed requests retain their existing contract.
Actual forward Find and backward within-paragraph selection are verified; objects/composition/unknown
contexts keep the existing guards. API4 Logic6/Formatting9 and UI6/7 DPR1/2 each14 pass; shared HIGH pending.
Evidence `.local/go-to-page-feature-2026-10-13/selection-preflight/` preserves the native observations and
ODF oracle. Cross-paragraph/protected/RTL/table contexts remain outside this bounded verified slice.

### Guarded default table-of-contents insertion

`insertTableOfContents(expectedEpoch, expectedContextGeneration)` 是 bounded default TOC 的唯一应用 mutation
路径。Writer 25.8.3.2 将无参数 `.uno:InsertMultiIndex` 路由到原生 `TocDialog`；helper 只接受匹配的
dialog identity、window id 以及同时声明 `ok=1` / `cancel=0` 的 response contract，再发送精确
`{"id":"ok","type":"responsebutton","cmd":"click","data":"1"}`。通用 command 路径拒绝
`.uno:InsertMultiIndex`，因此不会绕过 current document/context 或打开无法管理的原生 dialog。

session 与 worker 独立检查 current epoch、context generation、native paragraph/caret/selection、readonly、
observed enabled state 和单一 pending。原生 dialog 回调先退出再排队发送/收尾，避免在 LibreOffice callback
中查询 history 或重入 UI。只有匹配 window 关闭且 Undo count 精确增加一条才确认成功；unchanged 结果撤销
对应预标记，任何歧义变化、timeout 或 transport loss 保留 unsaved/recovery 保护。关闭文档先发送 cancel，
所有 late result 受 epoch/intent/generation 严格隔离。

真实测试覆盖默认 heading levels 1–10、protected TOC、三条显式 ODF headings、取消、Undo/Redo、dirty、
save/reopen、readonly、stale/duplicate、helper disconnect/restart 及实际 Classic mouse/keyboard/focus/A11y。
高级索引类型和选项、编辑、删除与复杂/保护上下文不在此插入 contract 内。

### Guarded current table-of-contents update

`updateTableOfContents(expectedEpoch, expectedContextGeneration)` 是当前 Writer 目录的唯一
应用更新路径。LibreOffice Writer 25.8.3.2 源码将无参数 `.uno:UpdateCurIndex`
限定为 current TOX：状态只在光标位于当前目录且文档可写时 enabled，handler 只调用
`UpdateTableOf(*pBase)`。generic command 路径拒绝该 UNO identity，应用不传递猜测的 index
名称、part 或 JSON 参数。

session 和 helper 分别要求 current epoch/context generation、writable native view、fresh
paragraph/caret/collapsed-selection identity、observed enabled state 与单一 pending。helper 在
LibreOffice callback 退出后再查询 history；只有 Undo count 精确增加一条才确认修改。即使
目录已是最新，固定 runtime 仍会产生一条可撤销记录，所以 receipt 或文本对比都不代替
native history authority。unchanged 拒绝撤回对应预标记；歧义变化、timeout 或 transport loss
保守保留 unsaved/recovery 保护。late result 受 epoch/intent/generation 隔离且不能二次完成。

真实回归使用由 Writer 生成的 protected TOC，只修改 body heading 构造 stale 文档，
验证 Gamma→Delta 更新、Undo/Redo、dirty、save/reopen、readonly、raw/stale/duplicate
拒绝、timeout/late receipt 与 helper disconnect/restart。ODF oracle 只验证目录与 body heading
语义，不从保存后文件反推 live availability。其它 index 类型、编辑选项、删除与复杂/
保护上下文仍为 PARTIAL / DEFERRED。

### Guarded Formula Object insertion

`insertFormulaObject(expectedEpoch, expectedContextGeneration)` 是 Writer bounded Formula Object v1 的唯一
应用 mutation 路径。固定 25.8.3.2 的菜单、SDI、handler 与真实 runtime 共同确认官方命令是无参数
`.uno:InsertObjectStarMath`；`.uno:InsertFormula` 属于表格公式，不可互换。generic raw dispatch 被拒绝，
应用不猜 OLE、Math 或公式文本参数。

session 与 worker 分别要求 current epoch、context generation、writable native view、fresh paragraph/caret、
collapsed native text selection 与单一 pending。该 Core 对真实插入返回 `success=false/wasModified=false`，
所以只有匹配请求后 Undo history 精确增加一条才确认插入；不变结果清除本次预标记，timeout、传输丢失或
歧义变化继续保留 dirty/recovery 保护。真实 ODF oracle 确认插入的是 Formula 媒体类型 embedded object，
不是图片或 UI fixture；Escape 返回 Writer 后 Undo 删除、Redo 恢复，保存重开仍含相同公式对象。

Formula 插入会进入 native Math editor。关闭当前文档或停止 helper 前，worker 必须先发送 Escape，并让 VCL
完成两个后续 unipoll 回合，再销毁文档。修复前在 active editor 中 Close/Open 可复现
`corrupted double-linked list`，helper teardown 也无法完成；该负证据保留。当前测试覆盖 active editor 的
Close/Open 与 `stop(true)`、readonly、stale/duplicate、helper crash/restart、dirty/history 以及原 Classic
mouse/keyboard/focus/A11y。复杂/保护 selection、完整 OLE 管理与独立公式编辑器功能不在此 bounded contract。

### Native selection must agree with paragraph context

Selected Writer table cells can retain a collapsed focused-paragraph snapshot in Dev25.8.3.2.
The real native selection type therefore independently fences insertion and cursor-adjacent replacement.
The worker carries nativeSelectionType separately from focused-paragraph content; the frontend never
treats an unrepresented table/complex selection as a collapsed insertion cursor. Formatting state remains
usable for ordinary selections; the independent fresh native guard still rejects insertion/replacement. This rejects stale queued requests before mutation without clearing dirty
optimistically. The controlled pre-fix typed1x1 insert erased A1/B1 text; the saved negative ODF and strict
exact-content oracle remain in `.local/table-selection-preflight-2026-10-13/`. No Merge/SelectTable UI is
opened by this safety fix. Targeted native table preservation and existing selected Go/Find guards pass;
full shared-state regression is required before the remote checkpoint.

### Guarded automatic footnote and endnote insertion

`insertFootnote(expectedEpoch)` and `insertEndnote(expectedEpoch)` are the only application
paths for Writer's parameterless `.uno:InsertFootnote` and `.uno:InsertEndnote` slices.
The pinned 25.8.3.2 `swriter.sdi` declarations are `SfxVoidItem` slots and the common
`textsh1.cxx` handler selects the note class from the slot identity. The handler also accepts
optional manual anchor and font arguments, but v1 does not guess or expose them. Generic raw
dispatch rejects every argument and the engine allowlists only these two note commands. The
session requires the matching observed native enabled state, writable verified text context,
current epoch and no pending note. Footnote and endnote share one pending slot, so they cannot
race each other. The helper independently rechecks command identity, native writable state,
paragraph, caret and selection before posting the command.

The edit intent is created before asynchronous dispatch, so a missing or late receipt
cannot silently clear an unsaved change. Core can return `success=false` for a second
note while the caret is already inside a note and can leave the earlier enabled payload
stale. That result is classified as a proven no-op only when native Undo count,
paragraph snapshot, caret and selection type all remain unchanged; otherwise dirty stays
protected. A helper disconnect clears native in-flight state while the session enters its
existing recovery-required path. Actual tests cover automatic reference/body insertion,
Unicode body text, two-step Undo/Redo, save/reopen ODF note class/citation/body semantics,
readonly bytes, stale epoch/context, duplicate and cross-note requests, and separate helper
restart paths for both note classes. Contextual disabling inside an existing note, the Special
dialog, manual anchor/font and protected/complex contexts remain outside this bounded contract.

### Guarded bookmark insertion

`insertBookmark(name, expectedEpoch)` is the sole application mutation path for the bounded
`.uno:InsertBookmark` slice. Writer 25.8.3.2 source and the real runtime establish the typed argument as
`Bookmark:string`; omitting it opens LibreOffice's own dialog. This v1 does not send `BookmarkText` or infer
any additional field. The application rejects empty names, control characters, `/\\@*?\",#;`, and names over
1024 UTF-8 bytes before dispatch. It queries `.uno:Bookmarks?namePrefix=...` before and after mutation, so a
duplicate or unavailable catalogue fails closed instead of relying on a visible label.

The exact Core runtime accepts empty/otherwise-invalid values and can auto-rename a duplicate, which differs
from the official dialog contract; those native negative observations are retained. A valid insertion can also
return a boolean `success=false` receipt after the bookmark exists. The worker therefore confirms success only
when the bounded catalogue changes to contain the exact requested identity, while still requiring a matching
ticket and dispatch receipt. It never generalizes that exception to another command.

The session and worker independently require the current document epoch, writable verified text context,
fresh paragraph/caret/native selection state and one pending bookmark intent. Stale/late results cannot satisfy
a newer request. Timeouts or malformed transport preserve the edit intent; helper disconnect enters the normal
recovery-required path and clears in-flight state without declaring the document clean. Actual Writer tests cover
Unicode names, duplicate/invalid names, Undo/Redo, dirty, save/reopen with an independent ODF bookmark oracle,
readonly source bytes, stale context and helper restart. Bookmark management, protection semantics,
cross-reference creation and complex selections remain outside this bounded v1.

### Guarded web hyperlink insertion

`insertHyperlink(text, url, expectedEpoch, expectedContextGeneration)` is the sole application
mutation path for the bounded web-link slice. `.uno:HyperlinkDialog` remains the official UI/state
identity; Writer 25.8.3.2 source and the real runtime establish the mutation as `.uno:SetHyperlink`
with exactly `Hyperlink.Text:string` and `Hyperlink.URL:string`. Generic raw dispatch rejects both
commands. The v1 accepts only complete `http://` or `https://` URLs with a host and bounded text/URL
payloads; it does not infer mail, file, document targets or dialog-only fields.

The session captures a monotonic text-context generation with the epoch, paragraph, caret and anchor.
For a native text selection the display text must exactly equal the selected range; a collapsed caret may
insert new display text. The helper independently re-reads native writable state, focused paragraph,
caret and selection type before mutation. Only one intent can be pending. Context changes close the UI
and stale/late results cannot satisfy a newer request.

This Core build reports a boolean `success=false` receipt for a successful `.uno:SetHyperlink`. The
worker therefore confirms this specific mutation from an increased native Undo count after the matching
receipt. When history, paragraph, caret and selection all remain unchanged it proves a no-op and removes
only that intent; ambiguous timeout or transport loss preserves dirty/recovery protection. Tests cover
collapsed and selected text, raw/stale rejection, duplicate pending, Undo/Redo, save/reopen ODF link
identity, readonly bytes and helper restart. Editing/removing links, non-web targets, cross-paragraph and
protected/complex selections remain outside this bounded contract.

### Guarded bookmark page-number reference insertion

`insertReference(target, expectedEpoch, expectedContextGeneration)` is the sole application mutation path
for the bounded cross-reference slice. `.uno:InsertReferenceField` remains the official dialog/state identity.
Writer 25.8.3.2 source plus the pinned real runtime establish the actual mutation as `.uno:InsertField` with
exactly `Type:unsigned short=13`, `SubType:unsigned short=2`, `Name:string=<bookmark>`, `Content:string=""`
and `Format:uint32=0`. The same runtime silently ignores an `unsigned long` Format value, so the application
uses the observed `uint32` contract and rejects generic raw dispatch of either command.

The worker resolves the requested target through `.uno:Bookmarks?namePrefix=...` and requires exact bookmark
identity before mutation. Session and worker independently require the current epoch, context generation,
writable native text/caret context and one pending intent. Late results cannot satisfy a newer request. Native
Undo count plus paragraph/caret/selection evidence confirms the specific mutation or proves a no-op; ambiguous
transport loss preserves dirty/recovery protection. Tests cover missing and stale targets, raw-command rejection,
Undo/Redo, dirty, save/reopen ODF field identity, readonly source bytes and helper restart. This v1 exposes only
bookmark page-number references. Target browsing, reference text and other formats remain separate work.

### Heading outline navigation unavailable in the pinned public LOK contract

Writer 25.8.3.2 source contains internal Navigator and outline handlers, but its public
`SwXTextDocument::supportsCommand()` forwarding list does not include
`.uno:ExtractDocumentStructure`, `.uno:Navigator`, `.uno:Outline` or `.uno:JumpToMark`.
The pinned runtime consequently rejects those command-value queries. `.uno:Layout` returns page validity only,
not heading text, levels or stable identities. A controlled three-heading document also proved that dispatching
`.uno:JumpToMark` with two real `name|outline` targets returns `success=false` and leaves the focused paragraph,
caret and visible cursor unchanged. The application therefore does not parse a saved ODT, use duplicate-prone
heading text as identity, or present the VCL-only Navigator panel as a live Qt workflow. This Feature remains
PARKED until public LOK exposes both a live current-document heading catalogue and stable native navigation with
independent caret/geometry confirmation.

### Page orientation mutation unavailable in the pinned public LOK contract

Writer 25.8.3.2 exposes `.uno:PageDialog` as the official Classic Format-menu entry. Its public LOK layer also
special-cases `.uno:ToggleOrientation`: `doc_postUnoCommand()` calls `ExecuteOrientationChange()` directly,
which queries page-size and margin dispatcher state and records an undo context. A controlled writable Writer
probe against the pinned runtime crashed with SIGSEGV inside `doc_postUnoCommand()` on the first
`.uno:ToggleOrientation` call. GDB confirmed the probe was still at the initial writable stage; Undo, Redo,
readonly dispatch and save/reopen had not run. The application therefore does not register either the crashing
shortcut or a guessed `PageDialog` adapter. This Feature remains PARKED until public LOK provides a non-crashing
typed orientation mutation with verifiable readonly/history/save behavior, or a supported bounded PageDialog
action transport becomes available.

### Guarded list continuity management

`removeList(expectedEpoch, expectedContextGeneration)`、
`restartNumbering(expectedEpoch, expectedContextGeneration)` 与
`continueNumbering(expectedEpoch, expectedContextGeneration)` 是 bounded list management v1 的三个应用
mutation 入口。固定 Writer 25.8.3.2 的菜单、SDI、handler 与真实 runtime 共同确认其命令分别为无参数
`.uno:RemoveBullets`、带精确 `NumberingStart:boolean=true` 的 `.uno:NumberingStart` 和无参数
`.uno:ContinueNumbering`。generic raw dispatch 在应用和 helper 两层拒绝这三条命令，不能绕过 typed guard。

session 与 worker 分别要求 current document epoch、context generation、writable native view、fresh paragraph /
caret / native selection、已观察到的 bullet 或 numbering state，以及单一 pending list intent。原生 boolean
receipt 对这些命令不是权威完成信号：只有匹配 ticket 后 Undo count 精确增加一条才确认 mutation；history、
paragraph、caret 与 selection 都不变时，只撤销本 intent 的 edit generation；timeout、transport loss 或歧义
变化继续保留 dirty/recovery 保护。helper disconnect 会清除 native in-flight 状态，late result 不能满足新
epoch 或 context 的请求。

真实 Writer 测试覆盖 No List、Restart Numbering、Add to List、Undo/Redo、dirty、save/reopen、readonly、
stale/late、selection invalidation、helper crash/restart 与独立 ODF list oracle。Core 没有发布“前面存在可合并
列表”的 callback，且在只有单一列表时 dispatch Continue 仍会增加 history；因此 v1 只在当前原生 list
context 中启用该入口，不把其可用性描述成精确的 previous-list 判定。这个 **DEFERRED P2** 精度边界不阻塞
普通列表连续性工作流；nested/custom/protected list 管理继续 PARTIAL。

### Guarded language status and selection

`setLanguage(scope, language, expectedEpoch, expectedContextGeneration)` 是 bounded common-language v1 的
唯一 mutation 入口。固定 Writer 25.8.3.2 的菜单资源和 `textsh1.cxx` handler、以及真实 runtime callback
共同证明命令是 `.uno:LanguageStatus`，参数为精确 `Language:string`，值使用 `Current_`、`Paragraph_` 或
`Default_` 前缀。generic raw dispatch 在应用和 helper 两层拒绝。当前 v1 只发送已验证的
`English (USA)`、`French (France)` 与 `Chinese (simplified)`；它不从显示 label 推断任意 locale。

当前选区状态只来自原生 `.uno:LanguageStatus=<label>;<locale>` callback，混合选区使用原生 `*`。
固定 runtime 对 `getCommandValues(".uno:LanguageStatus")` 返回空结果，因此应用没有用 font catalogue、
静态语言清单或 fixture 伪造当前 selection value。session/helper 分别要求 current epoch、text-context
generation、writable native paragraph/caret/selection、已观察的 language state 与单一 pending intent。
late result 不能满足新的 epoch/context；helper disconnect 清除 in-flight 状态并进入既有恢复保护。

该 Core 对真实 language mutation 返回 `success=false`，所以 boolean receipt 不作为完成证明；只有匹配
请求后 Undo history 精确增加一条才确认成功。history、paragraph、caret 和 selection 均不变时撤销本 intent，
歧义 timeout/transport loss 继续保护 dirty/recovery。真实 Writer 流程覆盖 Current/Paragraph/Default、
Undo/Redo、dirty、save/reopen ODF language/country、readonly 源字节、stale context 与 helper restart；原
Classic statusbar 和 Tools > Language 层级覆盖 mouse/keyboard/focus/Accessible。完整 locale chooser、None、
语言包/词典、拼写/断词以及保护或复杂选区继续 **DEFERRED / PARTIAL**。

## Guarded Document Properties description and keywords slice (2026-10-19)

`requestDocumentProperties` / `updateDocumentProperties` 是 File > Properties 的唯一应用入口；
`.uno:SetDocumentProperties`、`.uno:Comments` 和 `.uno:Keywords` 的 generic raw dispatch 在 session 层拒绝。
固定 25.8.3.2 runtime 的 `DocumentPropertiesDialog` 提供 Title、Subject、Keywords、Description 四个精确
control 值和 close lifecycle。读取只接受 current document epoch/text-context generation、单一 ticket 与
原生 Undo/Redo history 不变；Qt 不解析 ODF package 来伪造当前 UI state。

bounded v1 只写入已由固定 runtime 验证的 `Comments:string` 与 `Keywords:string` 参数。worker 在每次 mutation
前重新查询 `.uno:ReadOnly`，保存 dispatch 前的四个原生值和 history，顺序发送需要变化的命令，再重新打开
同一原生对话框作 authoritative readback。只有 Keywords/Description 与请求完全一致、Title/Subject 不变、
Undo/Redo history 仍不变时才确认编辑并进入 dirty；command receipt 本身不是成功判据。readonly、stale/
late、helper loss、malformed payload 或不确定 mutation 均 fail closed，后者保留 dirty/recovery；pending 期间
Save/Save As/PDF export 被拒绝，避免把未确认 metadata 包装成已保存状态。

真实测试覆盖 dirty、普通 save/reopen、ODF `dc:description`/重复 `meta:keyword` oracle、readonly viewing、
update rejection、helper kill/restart、runtime language switch 及原 Classic mouse/keyboard/focus/Accessible。
Title/Subject 写入、custom properties、完整原生 tabs、复杂 metadata 与 Classic pixel parity 未实现；read-only
展示不能扩大为完整 Document Properties 完成声明。

## M7-1 authoritative visible-page geometry

M7-1 在精确 `libreoffice-26.8.3.1` / upstream
`861effc5289d539f15c4c18d1ba8579ffd78728b` 上增加只读 unstable-tail
`getWriterVisiblePageGeometry`。Writer 在一次 SolarMutex 临界区中取得当前 Kit view 的
LOK visible area、相交的物理页号/完整页边界/交集矩形，并通过现有
`SwView::StateStatusLine` 生成官方本地化 page-status 文本。`StateStatusLine` 仅在 LOK
活动时使用 LOK visible area，桌面 VCL 路径保持原行为。跨 Engine 边界不传递
`SwPageFrame*`、VCL 对象身份或任何可变 Writer frame pointer。

该 Core 路径没有可复用的真实 layout-generation counter。Modern 因此不伪造该字段：
每次 viewport request 使用单调 generation，session 只接受当前 document epoch、当前 generation
且 Core 原样回显的 visible rectangle 与请求完全相同的结果。页号必须严格递增，页边界
必须位于当前 document bounds，intersection 必须精确等于 page bounds 与 visible area
的交集。过期、跨文档、malformed、helper 断开/重启结果均 fail closed。这个关联边界
对当前只读 viewport query 已充分，但不得被扩大声明为通用 layout transaction。

审核身份为 patch `01f9c8a1…`、manifest `ff17de64…`、stage identity `eec26dd4…`、
ABI `lok26-unstable-tail-v5`、capability `writer.visible-page-geometry` v1。Core oracle 覆盖
first/middle/partial/boundary/last、readonly、Undo/Redo 不变及源文件不变；typed consumer
相关 CTest 4/4 与隔离 Shared Core Smoke 11/11 通过。代表图
`classic-visible-page-status-scrolled.png` 显示 Page 4 内容与 `Page 4 of 8` 一致，SHA-256
`8ddd2907789f6780bc947a792068d6a88a31154dab953eec3e026861a39c98c5`。原先 Page 4 画布/
Page 1 状态的负证据继续保留。M7-1 没有改变文档、history 或 dirty 语义，也不解除
26.8 Production Promotion 的 Human gate。

## M7-2 visible-page-correlated ruler geometry

M7-2 先保留了一个可重现的负证据：当 authoritative viewport 已位于物理 Page 4 时，
`LOK_CALLBACK_VERTICAL_RULER_UPDATE` 仍可提供 Page 1 的页高与页偏移。因此该 callback 不再被视为
visible page identity、page band 或 print area 的权威来源；它只继续提供官方 ruler unit。

精确 `libreoffice-26.8.3.1` / upstream
`861effc5289d539f15c4c18d1ba8579ffd78728b` 上的 patch
`b208712b6edb44620911b90d9955485b236897911bbc9fd0446d6958cd7f0585` 将既有
`getWriterVisiblePageGeometry` 升级为 schema 2：每个相交物理页还返回文档绝对坐标中的
`printBounds`。该区域必须严格包含于对应 `pageBounds`，页号、页边界、可见交集及请求矩形
继续按 M7-1 契约校验。没有增加 Kit function-table slot，ABI 仍为
`lok26-unstable-tail-v5`；manifest-bound capability `writer.visible-page-geometry` 升为 v2。

Modern typed consumer 只接受当前 document epoch、viewport request generation 以及完全匹配的
visible rectangle。Classic vertical ruler 的 page band 和 print area 由该 authoritative page/print
geometry 投影；malformed print bounds、stale result、document switch 与 helper restart 全部
fail closed。不伪造 Core layout generation，也不用 QML 像素或 callback 页高猜测页身份。

封版 source 为 `841bcbbd3c1053cfb865ef8f10fb3f125edf7565`。stage-33 manifest
`a1ad82e16506d4375dc1996fa183472c74054080cb8a517574ad4a1d85a4784d`，stage identity
`20b966fced3ff4d049be9b36ac9f885265a92060c108825ff4393b5f00f335ff`。直接 Core oracle
report `329ab64e9cbdbb1902737eed29e7bf4113eab0d1330898659eb355294f7770b7` 覆盖
first/middle/boundary/last、writable/readonly、Undo/Redo 不变与输入文件不变。相关
CTest 4/4 PASS；私有 DBus/KWin 的 Shared Core Smoke 11/11 PASS（report
`6e28e2e4ccc1e375c529b63650018c338291dde826495a96658fc69b7991d124`，`fcitx=null`）。
代表图 `classic-visible-page-status-scrolled.png` 的 SHA-256 为
`c106eaeff104e7052aea19eaaea57faa5a82471a56ef31e36068368e54a19bbe`；实际检查显示 Page 4
内容、`Page 4 of 8` 与垂直标尺页带一致，QML warnings 为 0。

M7-2 是只读 geometry contract，没有改变文档、history、dirty 或 save/reopen 语义。
完整 M1 差分强门禁未运行，26.8 Production Promotion 仍为 Human / BLOCKED。

## M8-1 same-geometry render preflight

Ubuntu 22.04 原生 26.8.3.1 manifest `4269f5bb57a6473adb99065f44e28a90313f9bb8fa7e29c9e48eab7e4b015437` 的 bounded 后续：`classic-view-page-zoom-rendering` 在受控 8 页文档的第 4、8 页，以 100%、125% 缩放分别在 DPR1/2 对照帧像素、带墨迹缓存瓦片与独立新 key 重绘，4 个情形每个 DPR 均 PASS。渲染样本在 `.local/isolated-gui/m8-page-zoom-final-dpr1/20261225-172045-46f451ac02/` 和 `.local/isolated-gui/m8-page-zoom-rendering-dpr2/20261225-172017-7299b38e78/`。初次用 `goToPage` 但无文本上下文的拒绝、DPR2 像素一致而元数据不一致时断言失败及退出 SIGSEGV 均保留在同系列失败目录；后续按真实滚动定位并将 Core 图像 DPR 元数据归一后通过。现有 zoom 工作流曾揭示 300% 标签裁切，内容宽度布局后独立 private offscreen 通过。在第 3/4 页界同时可见的 100%、125% 取证又于 DPR1 `.local/isolated-gui/m8-page-boundary-dpr1/20261225-173328-8e20d93274/`、DPR2 `.local/isolated-gui/m8-page-boundary-dpr2/20261225-173313-849b95d50c/` 通过：几何覆盖两页，末页的带墨迹瓦片与真实帧、新 key 重绘一致。DPR2 初次取样超过 offscreen 截图物理高度而失败并伴随测试退出 SIGSEGV 的日志原样保留，调整截取范围后通过，尚无证据归因为 Core。此处仅证明静态中/末页及页界像素收敛，不证明跨编辑/重排的因果回执。 首屏同网格编辑随后加入 60 行粘贴、物理页数增加的重排场景：DPR1 `.local/isolated-gui/m8-reflow-dpr1/20261225-173610-575dba4756/` 与 DPR2 `.local/isolated-gui/m8-reflow-dpr2/20261225-173621-8eaeb6efe2/` 均 PASS，要求 revision/几何收敛、旧帧不同、新帧与当前缓存瓦片和独立新 key 绘制逐像素一致；随后原生导航到第 4 页再粘贴导致页数增加，以第 4 页当前原生几何取样：DPR1 `.local/isolated-gui/m8-page-reflow-dpr1/20261225-174755-7ad73c5094/`、DPR2 `.local/isolated-gui/m8-page-reflow-dpr2/20261225-174809-a397450ed6/` 均 PASS，真实帧与缓存瓦片、新 key 绘制相同且不接受编辑前样本。未导航的样本不变、以 viewport page 误判 caret 导航的失败及其测试退出异常分别留在同系列早期证据目录。受控只读多页 ODT 首屏在 DPR1 `.local/isolated-gui/m8-readonly-dpr1/20261225-175415-f4bf184bce/` 与 DPR2 `.local/isolated-gui/m8-readonly-dpr2/20261225-175400-c607fd9923/` 也 PASS：尝试粘贴后 revision、页数、clean 状态均不变，后续帧、缓存与新 key 瓦片相同。非首屏只读、125% 缩放/页界的编辑及 stale/cancel 仍未取证，不能据此引入或排除 Core receipt。


The [native probe](../tests/engine-loop/kit-visible-page-geometry.cxx) and its
[driver](../tests/engine-loop/check-visible-page-geometry.py) at
`6b8003874fb4fabbe37f70eb030c4d285584d0b5` ran against the M7-2 stage-33 manifest
`a1ad82e16506d4375dc1996fa183472c74054080cb8a517574ad4a1d85a4784d`.
On the first page of a generated Writer document, one paste changed the Undo
count from 0 to 1. Two identical paints before the edit matched each other.
Two identical paints after the edit also matched each other. The before and
after pixel digests differed while every schema-2 geometry field remained equal
across both paint sequences. No native tile invalidation was observed in the
recorded paste-to-paint window. The input ODT was byte-identical afterwards.

With the reviewed stage-33 runtime, a Linux reproduction from the repository root is:

```bash
# stage points to the reviewed M7-2 stage, with its runtime/ directory.
probe_run=$(mktemp -d "$PWD/.local/m8-native.XXXXXX")
read -r -a qt_core_flags <<< "$(pkg-config --cflags --libs Qt6Core)"
c++ -std=c++20 -O2 -fPIC -I engine/lok26 \
  tests/engine-loop/kit-visible-page-geometry.cxx "${qt_core_flags[@]}" -ldl \
  -o "$probe_run/kit-geometry"
python3 tests/engine-loop/check-visible-page-geometry.py "$stage/runtime/program" \
  "$probe_run/kit-geometry" "$probe_run/comparison" \
  --compare-paint-manifest a1ad82e16506d4375dc1996fa183472c74054080cb8a517574ad4a1d85a4784d
```

The old geometry-only mode and readonly control passed. A mismatched manifest
was refused before creating the run directory. The first probe link failed with
Qt's protected-symbol copy relocation. Building with `-fPIC` resolved it.
Comparison report SHA-256 is
`bfd42323a8b0cf62a18ac21a2cfe2a3c6ec2624a648808c165862d53a2a640d9`, with raw
events `3aa89f7e078623f45306de647c02e5c509f9349620063b595e85aeb812d90bb8`.
Both remain under the ignored `.local/m8-render-preflight.ZDUtFd/` run.

Existing helper regressions were linked from the sealed stage-33 backend and
test-support archives with the unchanged rendering test source. In separate
private offscreen runs, large viewport cancellation, both reflow rows,
rapid edits plus zoom and helper death during transfer passed. The normal
and fault Qt Test logs were 6/6 and 3/3 including setup and cleanup, with
SHA-256 `97a7b0b906fbd166cd83ad72a4b92102121ea4debf2a10b02ec5c197953f51ee`
and `70d6192e850a49259d075a1ef78f0a2fc7130905faef4554a411b8a839f62e52`.
The contract runs compared settled pixels with a fresh paint. M8-1 still
needs per-batch evidence of what reached the canvas before convergence.
Geometry equality alone cannot identify a rendered content revision.

The direct-build regression at test harness `df9681da7f6442b0817298f948614be2e25c65d9`
queues paint and paste in both orders for one visible tile. It records the
helper ticket/revision, invalidation, native paragraph observation, and image
publication to the visible cache on a monotonic clock. In the paint-first case,
revision 2 published the old image before the updated paragraph was observed.
In the edit-first case, the old ticket returned an empty batch after
invalidation. Neither case published the pre-edit image after the new
paragraph was observed. Both reached revision 4, matched a fresh-key pixel
oracle, and retained the same authoritative visible geometry.

The rendering contract and fault registrations passed, with 18 and 4 Qt Test
passes including setup and cleanup. The contract log SHA-256 is
`be053c8ba4ea19bbefab2c26a4c9d8a0b0b6cfec519a6f1ac8a4fbf3c02ee361`.
The observer sees cache publication. It still takes a separate Writer canvas
check to correlate an actual frame swap and same-grid scrolling with those
images. These two orderings provide no evidence for adding an Engine receipt yet.

The next test reads the window backing store at `frameSwapped` in the isolated
Qt software offscreen session. It uses an unedited 16-pixel scroll to establish
reuse of the same tile grid without another paint, then interleaves that scroll
with an actual Writer paste. The settled frame crop must match the pixels of an
independently requested fresh tile, with device scale accounted for separately.
This prevents a screenshot-triggered fresh render from masquerading as the
previously displayed frame.

At test harness `2837a82769b241e5404a5ad62a97532b4b67f494`, the two exact-scale
runs passed. Each observed one original-pixel frame after the edited paragraph
was reported, while the tile cache had already evicted the old image. Once
the cache contained the updated image, the captured frames matched the edited
pixels. The prior DPR2 comparison failed on image metadata, comparing the
backing-store image tagged DPR2 with raw Core pixels tagged DPR1. The corrected
oracle asserts the backing-store DPR and compares the same device pixels with no
tolerance. Raw traces, both scale captures, and that failed comparison remain in
`.local/desktop-portability.9vXEm6Cx/checkpoint.json`.

This sample distinguishes delayed presentation from stale tile acceptance for
the same-grid edit. A separate local probe at
`82ddfe06f3826d1493009553a0586ef36efc4465` then loaded two generated ODTs with
identical page extents and different first headings. It queued one old paint
and immediately opened the second document. Both DPR1 and DPR2 cleared the
old pending request and produced a new-epoch frame matching an independent
paint. Neither run observed original pixels in a frame after the new document
became ready. The probe, fixture pair, timestamps, and before/after crops are
indexed in the same local checkpoint. The diagnostic remains local.

The samples provide no reason to add an Engine receipt yet. The next boundary
is the actual displayed frame when the helper exits during paint and Writer
recovers in a new epoch.
