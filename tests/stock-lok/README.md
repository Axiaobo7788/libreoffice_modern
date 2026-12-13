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
