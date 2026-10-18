# Helper lifecycle and data safety

Status: **Implemented with limitations**. Process failure is contained; unsaved
content recovery is not implemented and is never reported as successful.

## State and ownership

DocumentSession exposes `Stopped → Starting → Ready → DocumentOpen`, `Editing`,
`Saving`, `Closing`, and `Crashed / TimedOut / Recovering`. Ready is acknowledged
from the first unipoll operation after Desktop::Main; DocumentOpen requires
successful load/render initialization. Close ACK follows callback unregistration
and document destruction. Restart uses a new helper PID/profile. Invalid/missing
load stays unavailable with an explicit error; it is not a recovered document.

GUI owns session, bounded image cache, input adapter and command models. Its
transport QThread owns QProcess/local channel. The isolated helper IPC thread
queues all native work to one LOK thread. The worker owns Office/Document RAII.
Each poll executes one operation; nested native yield cannot reenter the next
operation. Immutable callback epochs and session generations discard old work.
IPC protocol v3 pairs the exact helper with the application. A 4 MiB tile batch
occupies one session flight until its ACK, including cancellation; epoch,
revision and ticket fence the reply. Socket queues are bounded to 8 MiB and
operation/pending queues to 128. Disconnect or helper death clears the flight.

## Save fence and protected actions

Dirty intent is recorded before enqueueing edits, covering the interval before
Core's `.uno:ModifiedStatus` callback arrives. Editing commands, paste, character
keys and composition conservatively protect the document. Navigation/copy do
not mark edits. Native-proven no-op Undo/Redo, text Cut without selection,
rejected replacement and empty-history deletion can release only their own
intent guard. Cancelled asynchronous composition and unknown/failed UNO
operations retain an explicit unknown dirty reason until confirmed save;
false-clean is not accepted to optimize UX.

A save has a unique request ID, document epoch and edit generation. Only its
matching successful native `saveAs` confirmation can clear dirty, and only if no
later edit intent exists. A later edit queued after save remains unsaved even
when the earlier save succeeds. Failed save, pending-save helper death and a
30-second unknown-result deadline do not clear dirty. File path/title change
only after successful matching confirmation. The API supports ODT/DOCX locally;
format fidelity still depends on Core and is not a full Writer product promise.

A Save a Copy flight is independently non-owning and non-cancellable after native
dispatch. While it is pending, document replacement and overlapping save/export/copy
operations are fenced. Timeout, transport loss or helper death marks the copy output
unknown without clearing dirty or history and requires normal recovery/restart before
replacement work. A late receipt from the old epoch cannot certify a new session.

Normal close/open/stop requests with dirty or pending save emit `protectedAction`
and leave the document intact. Shell offers Save / Discard / Cancel. It continues
a protected action only after successful confirmation **and** no remaining dirty
edits; Save failure or subsequent editing keeps the dialog/document open.
Explicit discard is a separate boolean API path used by the destructive choice
and fixture resets; tests no longer rely on implicit loss when resetting cases.
Window close follows the same protection. Discard cannot race a pending save.

After SIGKILL, ready=false, error persists, pending save emits failure, dirty=true
and recoveryRequired=true. Reopen is guarded; only explicit discard permits
opening disk contents in a replacement process. The dialog disables Save on a
dead helper and states that unsaved contents have not been recovered. No UI label
or process restart certifies those contents as saved/recovered. This is loss
visibility and prevention of silent replacement, not an autosave/recovery system.

## Shutdown contract and remaining native failure

Cold and repeated stop also acknowledge completion; stopping is idempotent.
A transport shutdown guard prevents nested MetaCalls from deleting resources
twice while the bounded exit event loop is active.

Normal shutdown cancels tile work, unregisters callbacks, destroys Document,
ends unipoll, destroys Office and callback contexts, acknowledges Stopped,
flushes IPC and joins/deletes owned threads/socket/application resources.
The **isolated helper only** then uses `_Exit`. Main GUI exits normally.
Before this exit, caller must either have matched save confirmation for all edits
or explicitly discarded them. Destructor process teardown itself cannot present
a protection dialog; application flow must guard before QObject destruction.

The 10-second helper shutdown deadline kills a stalled helper and does not
pretend that the cleanup ACK arrived. Startup/open deadlines are 10/30 seconds.
Profile removal occurs only after the associated process stops, only for the
unique QTemporaryDir owned by that helper; configured parent and personal profile
are never recursively deleted. GUI SIGKILL can leave an orphan temporary profile;
no unverified profile or unsaved autosave is automatically imported/deleted.

Known native global atexit crashes from the previous phase remain unresolved.
Skipping unsafe process globals after owned cleanup is the current containment
strategy, not proof of normal Core/libc global teardown. Old native core traces
and the new ABI failure are preserved. No private ABI patch or giant Core rebuild
was attempted. ADR acceptance remains conditional on this policy/Core boundary.

The helper worker object is process-lifetime storage. Its explicit `shutdown()` runs
on the LOK thread and releases native resources before the thread stops; it is not
scheduled through a post-thread `deleteLater()` DeferredDelete event. The final
isolated `_Exit` reclaims the inert allocation. This containment follows observed
DeferredDelete teardown crashes; it does not convert earlier core traces into a clean
global teardown claim.

## Validation boundary

FoundationTests uses actual LO files: failed save, close/open guards, later-edit
save fence, ODT readback, real paragraph context, SIGSTOP→pending save→SIGKILL,
failed recovery, new-PID restart, explicit normal Stopped/restart, cold/repeated
stop and destruction while a stalled helper is stopping. Existing
80-reopen/native rendering/clipboard/ODT-DOCX tests remain. Final evidence and
counts are collected in [integration review v2](integration-review-v2.md) and the
historical foundation-status.md. No power-loss fsync/atomic-save,
whole-document autosave, OS-killed GUI or arbitrary Core-hang recovery claim is made.
