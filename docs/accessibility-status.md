# Document accessibility status

The document accessibility condition in ADR-001 remains open. This iteration
adds a real C++ focused-paragraph text interface. It does not expose the whole
Writer document, arbitrary character geometry, text attributes, or offset based
editing. The document canvas is a `Pane`, with one explicitly named **Focused
paragraph** child. Its `characterCount()` describes that paragraph only.

## Implemented boundary

`qt/document/DocumentAccessible.cpp` installs a public
`QAccessible::InterfaceFactory` for `ModernDocumentView` and a single owned
paragraph `QObject`. Qt owns the interfaces through its accessibility cache.
The ordinary `Accessible` attached properties remain on the QML item so the
Qt Quick parent tree can discover it. Public label properties provide the
localized name without importing Qt private implementation headers.

The helper enables the document's LOK accessibility state, obtains
`getA11yFocusedParagraph()` / `getA11yCaretPosition()`, and forwards their real
snapshot plus callbacks through the existing serialized IPC boundary. Session
epoch checks discard events from an old document. Closing or losing the helper
clears the snapshot. There is no OCR, synthetic document text, second editable
document model, or one-QML-item-per-paragraph tree.

LOK's focus listener can initially contain its construction defaults (empty
text and offset zero) before it observes a native paragraph focus/caret event.
These defaults are not accepted as a real empty paragraph. The helper now
enables accessibility before rendering initialization, and retains an explicit
context-known flag based on real focus/caret events or a nonempty native
snapshot. Until such evidence exists, the paragraph child is disabled with
unknown offsets. Selecting a non-text shape also invalidates text context.
This subset does not guarantee an immediately available paragraph after every
open; native caret navigation can establish the context.

| Capability | Current behavior | Status |
| --- | --- | --- |
| Document text | Current focused paragraph from Writer, read through `QAccessibleTextInterface`; canvas has no full-document text interface | Implemented with limitations |
| Character / word / sentence boundaries | Qt public Unicode boundary implementation over that real paragraph; grapheme clusters retain their UTF-16 range | Implemented with limitations |
| Paragraph boundary | Range of the focused paragraph only | Implemented with limitations |
| Visual line boundaries | Empty result with unknown offsets; wrapping layout is not available | Blocked |
| Cursor position | Real paragraph-relative UTF-16 offset, `-1` when unavailable | Implemented with limitations |
| Selection range | One native same-paragraph selection when callback indices are valid; cross-paragraph/unknown ranges are not invented | Implemented with limitations |
| Text / caret / selection notifications | Qt accessibility events for the focused node, including clearing content and disabled state | Implemented with limitations |
| Character bounds / hit testing | Empty rectangle / `-1`; a caret rectangle is not presented as a glyph rectangle | Blocked |
| Paragraph bounds | Empty rectangle; the canvas has its actual global logical rectangle | Blocked |
| Text attributes | Empty attributes and unknown run offsets | Blocked |
| Focus | Canvas focus action and focused paragraph descendant | Implemented with limitations |
| Scrolling | Canvas directional scroll actions; `scrollToSubstring(cursor,cursor)` reveals the real caret | Implemented with limitations |
| Arbitrary substring scrolling | No-op until the engine can locate the requested text range | Blocked |
| Offset based caret / selection setters | No-op; the paragraph query interface is explicitly read-only and has no editable-text interface | Blocked |
| Large documents | One Qt accessible paragraph child regardless of document paragraph count; query work and event diff storage scale with the focused paragraph | Implemented with limitations |
| Orca / speech output | `command -v orca` returned no executable in the current Linux environment | Not run — Orca unavailable |

Qt 6.11 has no public `QAccessibleViewportInterface` (introduced in Qt 6.12),
so this build uses the established action interface for directional scrolling.
No Qt upgrade or toolchain installation is required by this subset. The
read-only flag describes the accessible query node, not document protection;
ordinary keyboard and IME editing still use the native Writer canvas.

## Verification

`qt/tests/AccessibilityTests.cpp` is a separate real-runtime suite. It loads an
ODT in the isolated helper, writes Unicode/multiple paragraphs through Writer,
then checks the accessible interfaces rather than comparing metadata alone.
It covers the following cases:

- Real text and caret change when native document navigation changes paragraph.
- Word, paragraph, and an emoji with a zero-width joiner have correct text ranges.
- Native Shift+Right selection is visible to the interface; unsupported setters
  do not silently modify or manufacture a selection.
- The canvas has real geometry and focus/scroll actions. Unsupported text layout
  and attribute queries return unknown values.
- A 1,600-paragraph Writer document still exposes one paragraph child, and
  navigation returns another real paragraph.
- Closing a document clears text/cursor/selection without leaving stale content.
- Killing the isolated helper clears the accessible snapshot while retaining
  dirty/recovery flags; explicitly discarding the suite's own unsaved data and
  reopening produces a new helper and reads original fixture text again.

The corrected suite passed **8/8**, with no failures or skips, in the integrated
Linux Wayland run (Qt 6.11.2, validated LO 25.8.3.2, 2.350 s). The retained log
is `.local/accessibility-final-wayland.txt`; CTest records it as
`foundation-accessibility`. The overall foundation regression result is
reported separately; this pass does not erase failures in other suites.
Direct interface checks do not prove AT-SPI event delivery,
Orca speech, braille output, reading order in a complete document, or physical
screen reader navigation. These remain separate acceptance evidence.

## Negative evidence and ABI correction

The first actual call to `setAccessibilityState` compiled against the installed
26.8 headers while using the 25.8 runtime crashed the helper. The preserved
backtrace at `.local/foundation-a11y-abi-crash.txt` enters
`doc_setViewTimezone`, showing that a newer unstable function-table layout
selected the wrong entry. A size-based `LIBREOFFICEKIT_DOCUMENT_HAS` test does
not prove compatibility between two layouts.

The build now uses the official **LibreOffice 25.8.3.2** LOK headers in
`qt/engine/lok25/LibreOfficeKit`, and runtime compatibility checks pin the
corresponding supported build. This corrects the demonstrated mismatch; it
does not establish compatibility with arbitrary future LOK versions. The
crash remains evidence even when the corrected runtime suite passes. The
earlier Core shutdown/global-destruction failures also remain in the lifecycle
report; accessibility does not justify removing the helper process boundary.

`.local/accessibility-first.txt` records a reverse-selection fixture failure:
the test assumed that Right would only collapse an existing selection. The
fixture now establishes and observes a known native caret before testing a
reversed selection, while retaining the exact cursor/anchor assertions.
`.local/accessibility-caret-fixture.txt` passed all seven cases then present.
The subsequently added crash/reopen test in
`.local/accessibility-final-offscreen.txt` exposed the initial empty/default
context described above (seven passes, one failure). Both negative records
remain. The corrected crash/reopen test explicitly navigates to real original
fixture text and never treats the default empty snapshot as recovery proof.

## Full document blocker and controlled extension path

The public LOK API exports selection text, a focused paragraph snapshot, its
caret position, selection coordinates, and rendering calls. It does not export
an enumerable Writer paragraph text tree with stable paragraph identities,
lazy text-range reads, character attributes and per-character layout bounds.
Selecting the entire document to obtain text would alter the user's selection
and still supply no layout mapping; it is not used for accessibility queries.
`getCommandValues` is not a generic UNO object or accessibility-tree bridge.
Its supported dispatch in the pinned `desktop/source/lib/init.cxx` returns
specific command data, such as fonts, styles, undo, comments and geometry.

The existing UNO accessibility interfaces offer a credible extension path:
`XAccessibleContext` exposes children, while `XAccessibleText` exposes text
ranges, boundary segments, attributes, character bounds, caret/selection
changes and substring scrolling. Writer already implements these interfaces
in `sw/source/core/access/accpara.cxx`. This is stronger evidence than inventing
a full document text mirror in the application. It is **feasibility research**,
not an implemented or tested bridge.

A subsequent controlled extension should retain the same helper ownership and
serialize requests against the same live document/view. It needs capability
negotiation, document/view epoch and layout revision checks, stable accessible
node identities, bounded lazy range reads, invalidation/reflow events, unit
conversion and native selection acknowledgements. Test tables, lists, fields,
headers/footers, text frames, bidi text and very large documents before claiming
coverage. Exposing private `LibLODocument_Impl` pointers or connecting to a
second soffice instance would add ABI or ownership ambiguity and is not the
implemented solution. A small supported LOK extension or an in-process UNO
component needs a separate integration proof; no LibreOffice Core rebuild was
performed for this workline.

## Official technical references

- [Qt custom accessibility factories](https://doc.qt.io/qt-6/accessible-qwidget.html)
  and [QAccessible interface ownership](https://doc.qt.io/qt-6/qaccessible.html).
- [QAccessibleTextInterface](https://doc.qt.io/qt-6.11/qaccessibletextinterface.html)
  and [Qt 6.11.2 Unicode boundary implementation](https://github.com/qt/qtbase/blob/v6.11.2/src/gui/accessible/qaccessible.cpp).
- [Qt 6.11.2 Quick item accessibility factory](https://github.com/qt/qtdeclarative/blob/v6.11.2/src/quick/accessible/qquickaccessiblefactory.cpp)
  and [Quick item tree implementation](https://github.com/qt/qtdeclarative/blob/v6.11.2/src/quick/accessible/qaccessiblequickitem.cpp).
- [Pinned LOK declarations](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/include/LibreOfficeKit/LibreOfficeKit.h),
  [callback schema](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/include/LibreOfficeKit/LibreOfficeKitEnums.h),
  [Kit implementation](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/desktop/source/lib/init.cxx)
  and [view shell focused paragraph forwarding](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sfx2/source/view/viewsh.cxx).
- [UNO XAccessibleContext](https://api.libreoffice.org/docs/idl/ref/interfacecom_1_1sun_1_1star_1_1accessibility_1_1XAccessibleContext.html),
  [UNO XAccessibleText](https://api.libreoffice.org/docs/idl/ref/interfacecom_1_1sun_1_1star_1_1accessibility_1_1XAccessibleText.html)
  and [Writer accessible paragraph implementation](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/source/core/access/accpara.cxx).
