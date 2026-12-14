# Threaded LibreOfficeKit Writer can paste into the previous cell after Tab

Reproducer and draft upstream report. No issue has been submitted. This is a
standalone diagnostic for the TDF Linux x86-64 26.8.3.1 build
`861effc5289d539f15c4c18d1ba8579ffd78728b`. It uses stock C API calls,
the matching public and unstable headers, SVP and the default threaded loop.
It does not link Qt, use a helper, call an external clipboard or need a desktop.
Only the two files named below are needed. Never pass user documents to the binary.

## Reproduction

Use an extracted, verified TDF install whose `program` contains `libmergedlo.so`
and the matching Core source tree. Use g++ on Linux and Python 3.11+.
Run from this directory in a clean test environment, with a new output directory.

```sh
work=$(mktemp -d)
g++ -std=c++17 -O1 -pthread -I"$core/include" tab-paste.cpp -ldl -o "$work/probe"
python3 reproduce.py "$program" "$work/probe" "$work/case-1"
```

The Python entry point generates its only document, creates fresh homes/profiles,
disables session D-Bus and verifies the pinned library. It does not accept a document
path. It writes the input, saved and re-exported ODTs, unpacked XML, stderr, a TSV
for each process (sequence, monotonic ns, Linux thread, event, payload) and a
SHA-256 report. A mismatch, observation deadline or failed setup exits nonzero.
One matching observation does not clear this race. Predeclare a sample count
and retain **every** result in a different directory.

1. Load an ODT with one empty 2×2 table. Enter A1 via JumpToNextTable.
   Confirm success, focused row/column (0,0), paste `A1 中文` and verify the caret.
2. On the same calling thread post Tab down/up (key 1282) then immediately
   paste `B1 value`. No query, event pump, sleep or callback wait in between.
3. Observe the paragraph, save to a new ODT even on mismatch, close, then open
   the saved file in a fresh process and export again. Parse both files by cell.

## Expected and observed

A user expects A1 = `A1 中文`, B1 = `B1 value` and an empty second row.
In a fixed group of four trials on the same binary and input, trials 1, 3 and
4 contained `A1 中文B1 value` in A1 and empty B1 in both files. Trial 2
matched the expected result. Both pastes and saves reported success.
Input SHA-256 `24268cd5206c8e2bf4c2b33762a8c21e34b16a596fc2a1861b27e39ba47839fa`.

In trial 1, relative to the Tab call, paste returned true at +1.484 ms,
the focused paragraph reported the combined text at +30.896 ms and the
focused cell reported empty B1 at +30.913 ms. These timestamps indicate
callback delivery, not the exact instant of mutation.

### What if B1 already contains text?

Append `--prefilled-b1` to the same Python command, using another new
output directory. This changes only the generated seed and the XML oracle.
The non-SDK executable still receives `immediate`. The pinned release
helpers both landed at offset zero with no selection when B1 contained
`Keep B1 原文`. With the original 25.8.3.2 unipoll helper the saved and
reopened B1 was `B1 valueKeep B1 原文`. The 26.8 threaded helper appended
to A1 when issued immediately. Waiting to observe that B1 position was a
diagnostic control only.

With the standalone 26.8 probe, the predeclared order was prefilled,
empty, prefilled, empty. In runs 1 and 4 the second string survived reload
in A1, with B1 unchanged. Runs 2 and 3 matched. All four second paste
calls reported success regardless of actual destination.
This small sample establishes neither a rate nor a completion barrier.

### Shift+Tab back to A1 without a frontend

Use the same non-SDK binary. Choose a new directory per invocation.

```sh
python3 reproduce.py "$program" "$work/probe" "$work/back-1" return-direct
python3 reproduce.py "$program" "$work/probe" "$work/back-2" return-observed
```

Both arms establish B1 from the native cell callback, paragraph and
collapsed caret. Paste `B1 value` before `Keep B1 原文` and confirm
the resulting text and offset 8. Post Shift+Tab down/up and immediately
paste `R:`. Only the observation control waits for the return cell event
and reads A1 before pasting. Require `returnSetup`, `observationComplete`
and matching cells on disk and after independent reload.

The first direct trial left A1 at `A1 中文` and B1 at
`B1 valueR:Keep B1 原文`. Paste returned true before the callback
showing the edited B1 and the subsequent A1 focus notification. In the
second direct trial the A1 notification arrived before both key calls
had returned. This trial and both observation controls produced
`R:A1 中文` and `B1 valueKeep B1 原文`. Callback timestamps describe
observation order. They cannot establish the instant of Core mutation
or identify which physical key caused a transition.

## Question for upstream

[Writer](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/uibase/uno/unotxdoc.cxx#L4009-L4013)
[queues keyboard input](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sfx2/source/view/lokhelper.cxx#L1273-L1310).
[Paste](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L6180-L6207)
can dispatch before that queued input is processed. Does the threaded API
provide a supported ordering guarantee across these calls? If not, could it
expose a correlated key completion or ordered editing queue with an explicit
failure outcome for lost targets? A successful paste cannot identify the
cell or confirm an earlier key. The observation alone does not establish a
violation of a documented API guarantee.

## Independent focus issue after Undo and Redo

Use the current three files in this directory and the plain stock binary
compiled above. Run `python3 focus-history.py "$program" "$work/probe" "$work/focus"`.
It creates a new blank input for each case. After insertion, A1 receives
the same paste. Tab and the character `b` both use posted key events.
There is no second paste or SDK dependency. Success requires the B1 cell
notification as well as correct saved and reopened XML and paragraph text.
An observed deadline returns a nonzero driver status even if both ODTs agree.

| After inserting the table | Column events before Tab | Column after Tab | Saved and reopened B1 |
| --- | --- | --- | --- |
| No history operations | 0 | 1 | b |
| Undo and Redo insertion | 0 | Missing (FAIL) | b |
| Leave the table before Undo and Redo | 0, −1, 0 | 1 | b |

The third case confirms table exit via callback 67 before Undo. It is a
diagnostic control only. Do not silently move the cursor to work around
the failure. This is distinct from the immediate paste writing to A1.

## Optional SDK experiment, excluded from the stock build

For the exact two-file upstream version use commit `1219230`. The default build
above still uses plain LOK only. The separate `M1_SDK_GUARD` variant needs the
matching extracted GNU/Linux SDK (the directory containing `bin/cppumaker`).
From the repository root, with the existing private offscreen lease where required:

```sh
base=$(mktemp -d "$PWD/.local/m1-order-XXXXXXXX")
bash tests/stock-lok/spike/build.sh "$core" "$program" "$sdk" "$base/build"
python3 scripts/test/run-isolated-gui-tests.py --offscreen --human-authorized-active-host \
  --owned-base "$base/isolated" --timeout 180 --suite-name m1-order \
  -- /usr/bin/python3 -B tests/stock-lok/spike/check.py "$program" "$base/build"
python3 scripts/test/run-isolated-gui-tests.py --offscreen --human-authorized-active-host \
  --owned-base "$base/isolated" --timeout 180 --suite-name m1-reentry \
  -- /usr/bin/python3 -B tests/stock-lok/spike/check-reentry.py "$program" "$base/build"
python3 scripts/test/run-isolated-gui-tests.py --offscreen --human-authorized-active-host \
  --owned-base "$base/isolated" --timeout 180 --suite-name m1-cell-dispatch \
  -- /usr/bin/python3 -B tests/stock-lok/spike/check-cell-dispatch.py "$program" "$base/build"
python3 scripts/test/run-isolated-gui-tests.py --offscreen --human-authorized-active-host \
  --owned-base "$base/isolated" --timeout 180 --suite-name m1-lifetime \
  -- /usr/bin/python3 -B tests/stock-lok/spike/check-lifetime.py "$program" "$base/build"
python3 scripts/test/run-isolated-gui-tests.py --offscreen --human-authorized-active-host \
  --owned-base "$base/isolated" --timeout 210 --suite-name m1-pair \
  -- /usr/bin/python3 -B tests/stock-lok/spike/check-pair.py "$program" "$base/build"
```

The build checks stale, malformed, duplicate, expired and late replies without
opening an office. The integration driver starts with five blank tables.
A detached Writer table cursor resolves the expected adjacent cell **before**
posting the key. The test checks the fixture's B1 independently. A per-request
UNO AsyncCallback marker can also return if no key was posted or two keys
were posted. Only the same model, controller, view, table and expected
collapsed XCell allow the paste. The fourth control moves again between the first observation and the final check.
The fifth writes `occupied` at B1 without changing the target cell. An identity-only
guard appended the second paste to that edit. By default the experiment
admits only single-line UTF-8 plain text into a blank cell in this layout.
The disposable table helper and the second request in `pair-paragraphs`
also admit one LF between two nonempty lines. CR, tab, NUL, empty lines
and a third paragraph are refused. No application target links the probe.
The final object check, blank check, paste and native text readback share one
VCL callback. All four injected faults must return rejection code 10, never
issue paste B and preserve the document including any intervening edit.
An indeterminate effect (11) fails even when the driver can save and inspect
the result. No retry is safe. This cannot rule out an edit followed by its
reversal, reentrant dispatch, or side effects elsewhere in an arbitrary document.

Four further controls put `Keep B1 原文` in B1. A read before Tab binds
the expected cell text. In the callback a detached range must have an empty
prefix at the collapsed view cursor before paste, and exactly `B1 value`
afterwards. The whole cell must also preserve the original suffix. A move
by one character, a selection or a changed value with the cursor returned
to the start must each refuse before dispatch. The oracle reopens the export
in all four cases. This is limited to generated single-line plain text.
The same text and caret can hide formatting changes or a move away and back.

The separate reentry test registers an SDK modify listener before paste B.
Both controls require notification on the VCL thread **inside** the paste
call. The observer leaves the cursor in B1. The second listener moves it to
A2 once. In that case native success and correct B1 text coexist with an
unexpected cursor. The driver requires code 11, exactly one dispatch, and
correct saved and reopened cells. It never repeats the edit. This listener
is diagnostic only and isn't installed by the worker or plain reproducer.

### Can a command result prove movement?

The third test compares two isolated processes. Each sends one explicit
navigation command at a time and checks the actual XCell after each result.
The native model, controller and table must remain the same. The case issues
no physical Tab. Forward motion explicitly disables row creation using the
[pinned slot argument](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/sdi/swriter.sdi#L7501-L7520).

| Command | Actual cell | Kit success and result | SDK dispatch state and value |
| --- | --- | --- | --- |
| Previous at A1 | A1 | true, boolean without value | success, false |
| Previous at B1 | A1 | true, boolean without value | success, true |
| Next at A1 | B1 | true, boolean without value | success, true |
| Next at B2, append disabled | B2 | false, void | failure, void |

The typed control uses a fresh DispatchHelper for each call. The test
requires the negative observation on this pin. Dispatch success by itself
cannot prove a move. Neither result identifies a previous physical key.
The guard still checks B1 before paste and compares both document exports.
Do not map Tab to this command. Writer also handles fields, lists, object
selection and AutoCorrect in its [keyboard path](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/sw/source/uibase/docvw/edtwin.cxx#L2151-L2192).

### Experimental helper overlay

`spike/worker.diff` is an isolated Modern helper experiment against
`3faa1a8c4057b8809344ec7639169b7936656d57`. It is not a Core patch.
Replay to a new file, with the matching ABI, in a disposable build only:

```sh
git show 3faa1a8:engine/LibreOfficeWorker.cpp > "$base/original.cpp"
patch -F0 --batch -o "$base/LibreOfficeWorker.cpp" "$base/original.cpp" < tests/stock-lok/spike/worker.diff
sha256sum "$base/LibreOfficeWorker.cpp"
```

Expect `87b7bcfc336fa3b99fd7415612c267ebbd6b7d110347b7bb2609f5e1e2aa06d5`.
The single-line overlay at `e661417` produced
`ebff8eeb807832ec4df887e4032aa74cb604d88cf7887e330bc5692024013a46`.
Use the original experimental worker compile and link arguments with this
translation unit, the spike and original engine include directories, and the
SDK flags and libraries in `build.sh`. Keep the resulting helper out of the
application build. The local differential index records the exact commands,
binaries and separate profiles. The overlay serializes initial subscription,
checks same-epoch immediate table transitions and drops obsolete coordinates.
It rejects unsupported targets. It cannot be installed for general editing.
In particular, ordinary indentation, row creation at table end, nested or
protected tables, multi-view, input composition and reentrant dispatch are
outside the proof. The load experiment exits its disposable helper on
ambiguous callback lifetime. The second component context must outlive
both LOK document and office. See the [runtime evidence](../../docs/runtime-contract.md#m1-stock-differential).

## Local scheduling controls

The ignored M1 evidence directory contains
`defer-05/thread-order-controls.zip` (SHA-256
`d53a210611fa66c985b750ba3c983c67f2b5a75b7a3e76aae5cf3759fee8c175`).
Use its README and internal checksums in a fresh owned directory. It
contains the supplemental SDK sources for direct versus queued dispatch,
cancellation and unrelated navigation. The standalone stock reproduction
above does not need this bundle. No private evidence was published.

## Single-owner paste admission

`spike/build.sh` also builds the standalone `permit-test.cpp` under NDEBUG.
For a quick check without LibreOffice, run from the repository root:

```sh
work=$(mktemp -d)
g++ -std=c++17 -Wall -Wextra -Werror -pthread -DNDEBUG tests/stock-lok/spike/permit-test.cpp -o "$work/permit-test"
"$work/permit-test"
```

In the disposable helper, begin a ticket at Tab, bind the first paste
intent and message epoch, then consume it once against the live document
before SDK submission. The worker must invalidate it for intervening
actions even if they return to the same cell. The local `intent-06`
supplement exercises two explicit SDK moves, a document change, a
mismatched delivery, expiry and duplicate consumption. It does not cover
unobserved moves, delayed callbacks after submission or end-to-end key
acknowledgement. The helper overlay above does not implement this permit.

At the next boundary, give the queued VCL callback and its caller the
same fresh `QueuedPaste` instance. Only a successful `cancel()` rules
out dispatch. If `start()` wins just before native paste, the caller
must await effect evidence or retain uncertainty. There is no reset.
A cancelled job can still receive a callback. Its captured document
must remain valid until the callback is drained. The `claim-07` stock
controls do not authorize early teardown or claim a Tab completion.

## Closing with a pending callback

`check-lifetime.py` uses a real Tab with an observed B1 precondition.
It cancels a queued paste before delivery, with a duplicate callback,
then closes or replaces the document. A third case requests replacement
after confirmed paste. The caller holds an extra callback reference
through a queue marker. Even though the outcome is available, the
document must stay alive. Only after releasing that reference and
draining the operation does the probe save and close. Replacement opens
a second generated ODT on the same office and checks its export is blank.

Two more cases reuse the caller's string and set another text payload on
the isolated Kit view after enqueue, with a readback before callback delivery.
Cancellation leaves B1 blank and the replacement on the Kit clipboard.
With dispatch, B1 must contain the original request after save and reopening.
Direct Kit paste also replaces the view clipboard with that request. This
control does not establish clipboard preservation for a following command.

Cancellation before callback entry bypasses all target reads. A racing
cancellation after entry does not stop an in-progress read. The owner
always waits for reference release. A missing release or abandoned
pending operation terminates the disposable process (78). This does
not define an editor recovery policy or acknowledge the key itself.

## Two successive Tab and paste requests

For the plain control call `reproduce.run(program, binary, out, "double-immediate")`
with `pathlib.Path` arguments, the plain binary and a new output directory.
This adds a second Tab and `A2 value` without a query or wait between requests.
It retains both exports even when the second paste also misses its target.

The SDK pair probe admits both payloads before posting either key. It resolves
the two destinations on the generated 2×2 table with a detached cursor.
After the first paste, only its own confirmed effect or a deliberate
pre-dispatch cancellation permits the second step. The caller waits outside
VCL, then the next step checks the expected source cell again. An uncertain
first effect withholds both the next key and the next write. The owner must
still drain captured references before closing.

`check-pair.py` also sends the table workflow's two paragraphs to A2 after
writing B1. The readback must match the entire A2 payload. The native
current paragraph must be `A2 second` with the caret at its end. Saved
and independently reloaded ODTs must contain separate `text:p` elements
for `A2 first` and `A2 second`. Neither a single paragraph containing
a literal LF nor an inline break meets this condition. The paragraph
query does not certify delivery of a particular focus callback.

Other arms exercise owner and VCL posting, duplicate job and whole-turn
delivery, cancellation of either write, an expired paste deadline, a stale
ticket and a nested cursor move. It verifies native event order and both
exports. Cancellation and expiry apply to the write. They do not undo a
posted key. These controls establish neither physical key attribution nor a
general editor policy for concurrent operations.

## Save immediately after the pair

The disposable [PairSave](spike/PairSave.hxx) control only decides whether
one Save or Save a Copy may be sent. Choose the route before issuing input.
`PairSave` covers A1 and B1. `ReturnSave` also requires the third paste
on the return to A1. Its owner registers the actual paste intents in
one epoch, consumes final receipts from the ordered helper channel and calls
`take` on reservation, receipt or deadline. Pass the same storage kind and
request ID to `reserve` and `take`. The two operations have separate counters.
A lookup for the other operation cannot consume even a refusal. An expired, missing or replayed
receipt never grants permission. The deadline can only refuse a write.
The helper must have checked the actual change in each expected cell.
A positive Kit return alone cannot supply this evidence.

Run the decision tests without Qt or LibreOffice from the repository root.

```sh
work=$(mktemp -d)
g++ -std=c++17 -Wall -Wextra -Werror -DNDEBUG tests/stock-lok/spike/pair-save-test.cpp -o "$work/pair-save-test"
"$work/pair-save-test"
```

The separate [session experiment](../../docs/runtime-contract.md#m1-stock-differential)
checks the actual file, reopening and protection during the failure signal
itself. A successful write to the first cell must remain protected even
before Writer reports the document modified. This experiment permits no
third edit, second save or generalization to unrelated paste results.

### Read-only view and clipboard admission

Keep this diagnostic separate from the ordered paste overlay. Use a fresh
source export of `3faa1a8` only. Apply [paste-access.diff](spike/paste-access.diff)
from that copy's root with `patch -p1 -F0 --batch`. Build `lm_backend` there
with `LM_STOCK_LOK26` OFF for 25 and ON for 26. Link the matching library,
headers and definitions in each session probe. Keep the two original
helper executables unmodified. Never apply the diff to a working checkout.

Use the isolated offscreen launcher, a privately owned plain-text clipboard
and generated table seeds. File permissions apply only to disposable clones.
Connect the session and real registry before opening a document. Log the
epoch, native EditDoc state, paste receipts, dirty and Undo depth.

1. Without the overlay, compare owner-read-only and writable clones. On first
   ready, trigger `edit.paste` once. After initial permission and recording
   notifications, Save a Copy, stop, inspect XML and re-export in a new process.
   Compare the actual insertion against the positive receipt on both builds.
2. With the overlay, require [pasteWithheld](spike/PasteAdmission.hxx) at
   first ready while permission is unknown, inside the first EditDoc signal
   before the session applies it, and after confirmed read-only. Check zero
   receipts and an unchanged copy on the locked path. On the writable path
   dispatch a **new** Ctrl+V once permission is known. Require one receipt,
   one Undo entry, one insertion in both exports and a protected stop.
3. On one worker open writable, locked, then writable clones. At each ready
   repeat the unknown-state checks, then refuse plain paste for the prior
   epoch. Trigger Paste Unformatted once on the third document and verify
   that only the third epoch produced a receipt and an insertion.

The guard consumes the shortcut while access is unknown, even on a document
that later proves writable. No input is queued or replayed. This exposes a
usability cost and leaves the physical-key ordering problem open. The probe
does not exercise drag and drop, IME, every editing path or a production UI.

### Early medium and permission control

Use a separate disposable export of `3faa1a8` with the 26.8 SDK. Apply
[view-access.diff](spike/view-access.diff) alone with `patch -p1 -F0 --batch`.
Add the directory of [ViewAccess.hxx](spike/ViewAccess.hxx) to the worker
include path. Use the SDK flags and libraries in [build.sh](spike/build.sh),
including generated headers for Desktop, XModel, XStorable, XDispatchProvider,
XStatusListener and URLTransformer. Relink the helper with the replaced
worker object. On the test machine the system linker search path needed
`-Wl,-rpath-link,/usr/lib` before the staged program path for Qt's libcurl.

Use the same isolated offscreen launcher and unchanged registry client as
the first control above. Trigger plain-text Paste once at first ready.
Repeat on locked, writable and locked clones in one session. Require no
intent, transient dirty state or Undo entry on either locked open. Require
one insertion, receipt and Undo entry in the writable epoch. Check each
Save a Copy against XML and a fresh export. Verify the originals separately.

The medium veto lasts for that open. At paste the probe also requires one
matching model, one current view and a synchronous positive EditDoc status.
It declines new untitled documents and ambiguous contexts. No permission
is reused across opens. Unlock, Save As, rich content and shortcut handling
are outside this control. Write access does not identify the target cell
or acknowledge preceding input.

### Late confirmation after refused storage

Apply [late-paste.diff](spike/late-paste.diff) only to a disposable copy of
`3faa1a8:document/DocumentSession.cpp`, using the separate session-object
build described below. Keep the application and Kit unchanged. This control
tests whether accepting an earlier paste can erase a later storage failure.
It does not specify how long all application errors should remain visible.

1. After the worker confirms the B1 change, hold only that reply at the
   experimental IPC receiver. Let the dependent Save or Save a Copy expire.
2. Require one matching failure, no storage send and no change to the seed.
   Deliver the held reply once, after the refusal. Confirm the paste intent
   cleared, the same failure remains, the document is dirty and stop is blocked.
3. Make a separate forensic export and independently reopen both files.
   The original must remain empty. The export must contain both values.
   For a refused copy, check absence of its destination again after export.

The [M1 differential](../../docs/runtime-contract.md#m1-stock-differential)
keeps the unmodified failures and the changed control. An outer nonzero
exit alone cannot distinguish a refusal from an interrupted experiment.

## Separate startup report for upstream review

**SVP returns from unipoll before polling a valid client on Linux.** This
second reproducer opens no document. Use a verified TDF 26.8.3.1 extraction,
matching headers and a new output directory. Only `unipoll.cpp` and
`check-unipoll.py` are needed. Run inside the project’s private environment.

```sh
work=$(mktemp -d)
g++ -std=c++17 -Wall -Wextra -Werror -O1 -pthread -I"$core/include" unipoll.cpp -ldl -o "$work/loop"
python3 -B check-unipoll.py "$program" "$work/loop" "$work/result"
```

The first poll requests exit. A valid non-null context remains alive until
process exit. The driver tests both the initial and a separate calling
thread, one fresh process and profile per case. On the pinned binary both
return with zero polls and zero wakeups (exit 1). A timeout or ABI mismatch
is a separate failure. Do not continue editing after loop return.

For a positive control, compile the same C++ file against the matching
25.8 headers and use the [TDF 25.8.3.2 release](https://downloadarchive.documentfoundation.org/libreoffice/old/25.8.3.2/deb/x86_64/LibreOffice_25.8.3.2_Linux_x86-64_deb.tar.gz.mirrorlist).
Its `libxml2.so.2` dependency must be available to the isolated process.
The harness does not inherit the caller's library path.

```sh
g++ -std=c++17 -Wall -Wextra -Werror -O1 -pthread -I"$core25/include" unipoll.cpp -ldl -o "$work/loop25"
python3 -B check-unipoll.py --control-25 "$program25" "$work/loop25" "$work/control"
```

Each mode checks its own merged Core hash and BuildId. Success also
requires a live version record, the expected process/thread relationship,
first poll on the caller and a positive final poll count. With release
`8ca8d55c` both calls reached one poll and returned after requesting exit.
With `861effc5` neither caller reached its first poll. This comparison
requires no table input, command dispatch or document loading.

[The public contract](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/include/LibreOfficeKit/LibreOfficeKit.hxx#L1118-L1134)
expects a running loop. The [unipoll initialization](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L8396-L8405)
initializes VCL. [runLoop](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L7737-L7754)
then enters soffice_main. The shared [ImplSVMain early return](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/vcl/source/app/svmain.cxx#L189-L222)
introduced in [caa4036](https://github.com/LibreOffice/core/commit/caa4036188edddc071a428f53a8d858d8fab3585)
can bypass SVMainRun for an already initialized VCL. The diagnostic
observed this path on the release. No parent/child binary bisect or private
patch was performed. A separate control with null context is unsuitable
for validation because [SVP checks the closure before calling poll](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/vcl/headless/svpinst.cxx#L473-L483).
Please confirm the intended entry point for a pre-initialized Kit and
cover the first poll in a headless startup regression. This report is
unsent and does not assert that the threaded input race has the same cause.

## Does an immediate Save include queued input?

With the same plain binary and private environment as above, use fresh
output directories for these additional stock-only cases.

```sh
python3 -B reproduce.py "$program" "$work/probe" "$work/b-key" save-key
python3 -B reproduce.py "$program" "$work/probe" "$work/b-text" save-text
```

Both enter A1 and post Tab, followed by either a single `b` key or
`B1 value` via Kit extended text input. No desktop input method is involved.
Immediately call `saveAs(..., "odt", "TakeOwnership")`. Preserve that file
as `filled.odt`. Only then observe the text callback or a deadline and
export `copy.odt` without taking ownership. Reopen each file in a fresh
process and inspect all four 2×2 cell arrays. Any unexpected cell or
observation deadline fails the case. Compare the original save with its
own reload even when the later copy has the expected text. A late callback
does not by itself establish that a write missed the saved file.

In a separate six-arm stock comparison the first files lacked the key
and extended text, while both later copies contained them. All four
re-exports agreed with their own inputs. The two cases above also produced
matching snapshots in another run. These are order-sensitive observations.
The probes do not turn input into paste, require any fixed delay, or infer
the state of a production frontend.

## Can paste overtake typing after the move?

The plain probe has two more independent arms. Use fresh output directories.

```sh
python3 -B reproduce.py "$program" "$work/probe" "$work/typed" tail-key
python3 -B reproduce.py "$program" "$work/probe" "$work/committed" tail-text
```

Require a B1 focus event and an empty paragraph before issuing the input.
Post the ordinary key or Kit text input and immediately paste `-paste`.
No query or event pump separates the edits. Both orders can end observation.
Only `b-paste` or `B1 value-paste`, respectively, with the caret at the
end and matching saved and reopened cells can pass. The JSON distinguishes
the observed starting cell, current paragraph and file comparisons.
No keyboard or input method service is involved.

In a separate SDK scheduling experiment, both calls in the same VCL turn
produced reversed text. On the owner thread, extended text also reversed
in one sample. The plain probes also produced correctly ordered files.
Keep each sample, including mixed results. The starting observation
cannot identify which key caused a move or acknowledge either edit.

### Can Save run before an edit enters the helper queue?

This is a Modern session diagnostic, separate from the Qt-free upstream
cases. Run only against the quarantined 3faa1a8 build. It injects a
synchronous observer of `DocumentSession::changed`. No GUI gesture or
production autosave path is implied. One fresh process owns one session
and a synthetic, hash-checked, blank 2×2 table. There is no physical Tab.

Build [session-save.cpp](spike/session-save.cpp) against the experimental
`liblm_backend.a`, matching headers (`LM_STOCK_LOK26`, `LOK_USE_UNSTABLE_API`),
Qt6Test, Qt6Quick and Qt6Network. Keep this control. To build the second
executable, first apply [session-publication.diff](spike/session-publication.diff)
to a **separate** translation unit. Compile it with the original session
compile flags and the original document include directory, then link the
resulting object before that same static library. Never install either probe.

```sh
git show 3faa1a8:document/DocumentSession.cpp > "$base/original-session.cpp"
patch -F0 --batch -o "$base/DocumentSession.cpp" "$base/original-session.cpp" tests/stock-lok/spike/session-publication.diff
```

Use the isolated offscreen launcher with its existing authorization contract.
Set `runtime` to the manifest-bound 26.8.3.1 root, `worker` to the stock
experimental helper, `plain` to the non-SDK tab-paste binary and `probe`
to one of the two executables. Give each invocation a fresh evidence root.

```sh
python3 scripts/test/run-isolated-gui-tests.py --offscreen --human-authorized-active-host \
  --owned-base "$base/isolated" --timeout 210 --suite-name m1-session-save \
  -- /usr/bin/python3 -B tests/stock-lok/spike/check-session-save.py \
  "$runtime" "$probe" "$worker" "$plain" save-paste-nested
```

Each scenario combines `save` or `copy`, `paste`, `key` or `text` (Kit
extended text), and `normal` or `nested`. Normal requests follow the input
call. Nested requests arrive during edit notification. The control can
report success on an empty first file (exit 1). The experimental guard
must refuse a nested request, leave no first file and block ordinary close.
A distinct later Save goes to another file after observing the text.
Both files, when present, must contain the single input in A1 on disk
and after another process loads and exports them. Inspect `events.jsonl`,
`result.json` and both sets of XML. A mismatch remains a failure.

The thread-local flag models only this single-session synchronous interval.
It cannot order already queued Kit events, confirm composition, distinguish
two sessions on a thread or certify that an arbitrary save is safe.

### Does rejecting B1 discard an earlier A1 edit?

Use `rapid-paste-accept` and `rapid-paste-reject` with the same isolated
session driver. Both use the **table experiment worker** built with
[worker.diff](spike/worker.diff), not the normal helper. The first case
enters one line in B1. The second presents three lines to the two-paragraph
guard to produce a real rejection. The rejection is specific to this probe.
Neither case waits between the first paste, Tab and the second paste.

For a stricter worker, apply [first-cell.diff](spike/first-cell.diff)
to the output of `worker.diff` before compiling. This restricts the first
paste to the blank A1 in this generated table and requires a readback.
Never use this fixture-specific worker for other documents.

Compare the original session with this alternative to the publication
experiment. Start with fresh files, keeping the original engine object.

```sh
git show 3faa1a8:document/DocumentSession.cpp > "$base/plain-session.cpp"
patch -F0 --batch -o "$base/late.cpp" "$base/plain-session.cpp" tests/stock-lok/spike/late-paste.diff
patch -F0 --batch -o "$base/carry.cpp" "$base/late.cpp" tests/stock-lok/spike/rapid-paste.diff
```

The probe requests ordinary close from the second paste result. No Save
is pending and there is no storage interceptor. An unprotected close
advances the epoch and fails the probe before export. The alternative
retains unresolved earlier input without claiming the paste changed the
document. On either outcome, close must be protected, Save a Copy must
retain dirty, and an explicit Save must permit clean close. Each snapshot
and its fresh re-export must preserve A1. B1 must be empty on rejection.
This control does not prove Undo-to-clean or general physical Tab completion.

### Does a measured change survive the trip back to the session?

Use [cell-receipt.diff](spike/cell-receipt.diff) in a separate disposable
directory. Start with flat copies of `engine/{LibreOfficeWorker.h,LibreOfficeEngine.h,worker_main.cpp,LibreOfficeEngine.cpp}`
from `3faa1a8`, the two-step worker above and `late.cpp` as `DocumentSession.cpp`.
Do not apply `rapid-paste.diff`. Apply with `patch -d "$dir" -p1 --batch -F0`,
regenerate both Qt meta-objects and recompile the affected objects, helper
and probe against those headers. Repeat both rapid cases and the two-paste
Undo/Redo control with fresh profiles. This version has no storage interceptor.

Only the controlled empty-to-exact table edits may produce a positive
`readbackIntent`. A rejection before dispatch carries `refusedIntent`.
An uncertain effect carries neither. The [decoder](spike/CellReceipt.hxx)
requires exactly one matching proof and consistent typed fields. Never let a
missing boolean convert a real write into a refusal. This protocol is specific
to the two guarded calls. It does not establish physical Tab completion.

```sh
g++ -std=c++20 -Wall -Wextra -Werror -DNDEBUG -fPIC tests/stock-lok/spike/cell-receipt-test.cpp \
    $(pkg-config --cflags --libs Qt6Core) -o "$work/cell-receipt-test"
"$work/cell-receipt-test"
```

For fault controls, alter only the first outgoing packet **after** readback.
Keep its ID and proof. In separate runs remove `accepted`, or set it false
and attach the rejection error. In the observation probe require an unknown
first result with the original intent still pending. Try ordinary close
inside the second reply even if the first result was malformed. With B1
rejected, the epoch must stay unchanged and a copy must retain A1. With
B1 applied, a dependent store reserved before either reply must still be
refused by PairSave. Inspect the unchanged original and separate diagnostic
copy after reopening. Keep the unmodified rapid and history probes as
controls, including Undo to clean. Never inject into the normal helper.

For the occupied 2×2 control only, apply [occupied-cell.diff](spike/occupied-cell.diff)
after `cell-receipt.diff` in that directory and use the matching
[GuardedPaste.hxx](spike/GuardedPaste.hxx). Generate the fixture with
`generate(path, prefilled=True)`. Its SHA-256 is
`af42125577084a0334829ec82dae546a0d447d51b712dead0cef759e0f1874fd`.
The local `occupied-session-132` drivers are indexed separately. Do not
replace the empty-table input of the unmodified session probe. The portable
SDK controls above run without those local files. No reserved storage experiment is
part of this control. The session must retain the original B1 through
both Undos and both Redos. Restoring just A1 must leave B1 unmodified.

### Does a return to A1 consume the right paste?

Use the occupied B1 seed above with the isolated session probe. After A1
contains `A1 中文`, send Tab, paste `B1 value`, send Shift+Tab, paste `R:`
and request Save immediately. Compare three schedules separately.

1. Observe both moves at offset zero with no selection, and verify the B1
   insertion before returning.
2. Verify the same B1 insertion but paste immediately after Shift+Tab.
3. Send all four operations after A1 with no intermediate observation.

In every case require `R:A1 中文` and `B1 valueKeep B1 原文` in the
first ODT, a later copy and their independent reopens. Undo must remove
only `R:`. Redo must restore it to A1. A caret back in A1, three Undo
entries and a clean saved document can coexist with the wrong contents.

For the **experimental helper only**, compare the last schedule with and
without the three-receipt storage check. Substitute `R:\nsecond\nthird`
for the last paste as a negative control. The occupied-cell experiment
rejects multiple paragraphs before calling paste. Require refusal of the
dependent Save or Save a Copy, no destination, an observable error and a
protected ordinary close. Export a separate forensic copy only after the
terminal result. It must preserve the first two writes. Reopen the original
seed separately and never count it as a successful destination. See
[groups 133–136](../../docs/runtime-contract.md#m1-stock-differential)
for the local drivers and limitations. This fixed-length check cannot
infer arbitrary batch boundaries or acknowledge a physical key.

### Can the session announce more edits than the IPC owner has seen?

Keep the generated occupied-cell input. Trigger one storage request from
the synchronous session change notification for the third intent, before
the caller queues that paste. In a separate process request ordinary close
inside the first storage reply. Retain the first file even if close succeeds
and a forensic copy is no longer possible. This is a session reentrancy
probe, with no claim that an ordinary GUI gesture invokes the callback.

The isolated `PrefixSave` variant uses one fresh paste-only epoch. Capture
the session edit generation *before* publishing Save or Save a Copy, carry
it with that request to the IPC owner and supply it as the final argument
to `reserve`. Never derive this value from the last paste received by the
IPC owner. Register the actual intents with `issue`, and feed `receipt`
only the matching worker readback decision. Keep the same one-shot
`take` semantics as the pair control. If storage overtook an announced
edit, refuse storage immediately and still forward the edit exactly once.
Keep ordinary close protected during this refusal and after late input.

This experiment requires consecutive IDs starting at 1. Gaps, unexpected
native changes and other edit types cannot be inferred from a count.
The indexed local drivers at `prefix-baseline-137`, `inline-close-139`
and `prefix-proof-138` compare two and three writes, refused third paste,
and early storage. The header has no application target or Core patch.

### Does the Undo list describe the edit?

Use the session driver above with `history-key-menu`, `history-text-menu`
or `history-paste-menu`. Run each in a fresh owned directory. For the
comparison helper only, unpack `git archive 3faa1a8c4057b8809344ec7639169b7936656d57`
into an empty disposable source directory, apply
[history-invalidation.diff](spike/history-invalidation.diff) there with
`patch --batch --fuzz=0 -p1`, configure a separate Release build with
`-DLM_STOCK_LOK26=ON` and build only `lm-lok-worker`. Keep the original
helper for the control. The overlay never edits LibreOffice Core.

The driver saves A1, observes an empty cell after Tab, submits one edit and
requires a new two-entry history. It checks the typed one-step Undo and Redo
path, including rejection of old generations and foreign epochs. The files
must preserve A1 and show empty, edited, empty and edited B1 respectively in
the original exports and fresh re-exports. A missing update retains the
post-input file and fails. This exercises the session API without QML.

The extra read can repair a stale list or a split count/detail pair. An
unrelated focus callback could consume it and a missing callback cannot
trigger it. Never use this signal to release a queued edit or Save, clear
dirty, or authorize a request from an old list.

### Does the complete Kit history fingerprint identify an edit?

Use the plain C API executable from the first section. Run once per fresh
directory. Both cases observe B1 in the generated table, type 64 identical
letters and read the caret, text, Undo and Redo counts and both raw action
lists. They then type one more letter, read again and save. The executable
compares all four strings before formatting the trace.

```sh
python3 -B reproduce.py "$program" "$work/probe" "$work/repeated" history-repeat
python3 -B reproduce.py "$program" "$work/probe" "$work/control" history-control
```

On the pinned build, another b gave identical history data (exit 1).
A c changed the label (exit 0). Check `matches` for file contents and
`historyDistinguishesEdit` separately. Both exports and independent reopens
retained 65 characters. The failure is in using history as an edit detector.
Grouping consecutive typing is normal Writer behavior. This probe never
uses a history event as a key receipt.

If a generated paragraph contains a simple text span, the plain-text check
still fails. The driver preserves the failed inspection and SHA-256 values
and obtains a separate reload export before reporting that failure.
It never repeats the original edit.

### Does Undo preserve the last saved version across grouped typing?

This separate plain C API case stays in A1. It needs neither Tab nor an SDK.
Use the probe built above and fresh output directories.

```sh
python3 -B reproduce.py "$program" "$work/probe" "$work/key-boundary" savepoint-key
python3 -B reproduce.py "$program" "$work/probe" "$work/paste-boundary" savepoint-paste
```

Type b, wait for the observed text and modified notification, perform a
TakeOwnership save, observe clean, then type c. The control pastes c instead.
After each Undo and Redo result read the paragraph and action list. Only
then export a copy. Reopen the saved file and the copy in separate processes.

On 26.8.3.1 both saved files contained b and both copies contained bc,
including after reopen (`matches`). Typing undid both characters together
and Redo reported clean even though bc differed from the owned b
(`savepointPreserved` false, exit 1). Pasting undid only c and Redo
reported modified (exit 0). Both command results had success false in
both runs despite actual changes. A clean notification alone cannot
authorize discarding the document. This probe does not attempt a close
through the application or establish loss of a user's file.

### Does putting paste and save on the keyboard queue preserve the edit?

Use the same plain C API probe, new directories and generated 2×2 document.
The driver opens a separate writable clone. It never uses the host keyboard,
system clipboard or an existing user file. All keys go to the Kit document
and the UTF-8 packet goes to the [Kit view clipboard](https://github.com/LibreOffice/core/blob/861effc5289d539f15c4c18d1ba8579ffd78728b/desktop/source/lib/init.cxx#L6146-L6180).

After observing A1 text and modified state, post Tab, then Ctrl+V. Compare
Ctrl+S with notifying and silent Save. Only the observe arm waits for text
before notifying Save. The replace control changes the packet immediately
after posting Ctrl+V. The omit control deliberately withholds Tab.

```sh
status=0
for mode in queue-keys queue-notify queue-observe queue-silent queue-replace queue-omit
do
  python3 -B reproduce.py "$program" "$work/probe" "$work/$mode" "$mode" || status=1
done
exit "$status"
```

Each arm preserves the working file after close and a later exported copy.
Each gets its own fresh process and profile for re-export. Inspect
`filled`, `reloaded`, `copy`, `copy-reloaded`, `saveResults`, `afterTabCells`,
`paragraphs`, `deadlines` and the original TSV. A timeout is a failed
observation. The copy never overwrites the working file.

On the pinned build one silent Save left B1 blank in all four files after
reporting clean. Another standalone control saw a successful notifying
Save with the same omission. Other notifying and silent samples retained
B1. Replacement saved `other packet` in B1 and omission saved both strings
in A1 despite a clean notification. Both controls keep the original target
and payload assertions and exit nonzero on mismatch. A clean event cannot
identify an edit, and Ctrl+V does not reserve the caller's packet. Do not
replay a failed arm to obtain a matching export.

### Can a guarded Kit paste enter during a notifying Save?

Use the optional [SDK build](#optional-sdk-experiment-excluded-from-the-stock-build)
and a fresh private output directory. This is an instrumented schedule for the
pinned threaded runtime. It uses a real posted Tab, a queued GuardedPaste and
the document's own save events. There is no desktop shortcut or system
clipboard. Keep the same private offscreen authorization as above.

```sh
python3 scripts/test/run-isolated-gui-tests.py --offscreen --human-authorized-active-host \
  --owned-base "$base/nested" --timeout 150 --suite-name m1-nested-save \
  -- /usr/bin/python3 -B tests/stock-lok/spike/check-nested-save.py "$program" "$base/build"
```

Inspect `nested/<mode>/result.json`, the TSV, both ODTs and their independent
re-exports. A refused Save leaves the working file byte-identical to the
empty seed. The later copy intentionally preserves any in-memory edit.

| Mode | Evidence required |
| --- | --- |
| nested-ordered | Confirm the write, drain its references and recheck the view, model, table, collapsed B1, both texts and dirty state before Save. Require both texts on disk and reload. |
| nested-omit / nested-extra | Omit or double Tab. Require no B1 paste and no Save. Only the forensic copy contains A1 text. |
| nested-move | Move again after confirmed paste. Withhold Save and preserve uncertainty. The copy must still contain both values. |
| nested-early | Start Save in the submission turn before draining the edit. Keep the same requirement for both saved texts. |
| nested-cancel | Same early Save, but let OnSave cancel the pending edit by its one-shot claim. Require a rejection before target access, no paste call and only A1 in all four files. |
| nested-late | Let OnSave attempt cancellation after verified write and drain. Require a lost cancellation, the original readback and both texts in all four files. |

The nested-early case returned true from Kit paste **inside** OnSave to OnSaveDone.
The notifying Save reported success and the document reported clean, but B1
was empty in all four files. This remains a failing case (probe exit 11,
driver exit 1). Inspect the original artifacts even when the driver fails.
The ordered control shows a bounded dependency on this edit. It cannot
attribute a physical Tab, authorize replay or justify a runtime switch.

The two cancellation controls use the same document broadcaster and check
the edit ticket. A won cancellation means no dispatch for that job. The
native Save can still succeed with A1 alone, so the probe must report the
edit rejected (exit 10, no content match). A lost cancellation alone
cannot establish a write. The late case requires independent readback and
both reopens. This experiment covers same-URL Save only. It does not veto
storage, identify who requested Save or make delivery reliable.
