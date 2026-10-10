# Classic parity ledger

Status: **structural prototype, ACCEPT WITH CONDITIONS**. No complete Writer feature parity claim.

| Area | Structural parity | Functional boundary |
| --- | --- | --- |
| Menus | Eleven top menus; exact XML hierarchy/order/separators | Thirteen exact shared registry mappings and Qt Open; remaining reference entries disabled |
| Standard toolbar | Official default visibility/order and all 32 original Colibre small icons, light/dark; display separators normalized to 10 real group boundaries | Save/Undo/Redo/Cut/Copy/Paste plus Qt Open; new/export/print/insert controls unimplemented; VCL chrome, density, split arrows and disabled grayscale still differ |
| Formatting toolbar | Official default visibility and selector positions; display separators normalized to 11 real group boundaries | Bold/Italic/Underline/left/center/right alignment; style/font/size and other slots fixtures |
| Canvas | Below both toolbars | Real native Writer tiles in application/live evidence; fixture text in Design Lab explicitly labeled |
| Sidebar | Optional Properties/Styles/Gallery/Navigator decks | Three verified actions; other decks/heading navigation fixtures |
| Status | Bottom status and zoom | Save guards, dirty/unknown, read-only and zoom live; page/word/language/view-layout slots inventoried only |
| Context | No-document/read-only command disabling; fixture image/table scenarios | Complete contextual toolbar switching awaits verified native state |
| Responsiveness | Menu collapse, scrollable toolbars, optional drawer | Adaptation preserves hierarchy; does not reproduce every VCL pixel |

`command-coverage.csv` remains the authority for real functionality. `official-command-inventory.csv` is a source/layout occurrence ledger with implementation status, attributes and source file, not a competing command registry. Human review is required before the candidate becomes the accepted visual baseline. Complete English/Chinese translation, native platform skin, Writer dialogs and Legacy Compatibility remain future work.

The first autonomous iteration uses a captured, running same-version official Writer and the published Qt baseline, rather than recollection of Writer's appearance. It fixes only Standard-toolbar icon identity. The evidence, unsuccessful attempts, regression results and proposed next step are recorded in [classic-iteration-01.md](classic-iteration-01.md). Extra prototype chrome, Formatting placeholders, ruler/status gaps and unimplemented features remain visible in that comparison. Architecture status remains **ACCEPT WITH CONDITIONS**.

Current session/branch/permission state is indexed in [STATE](../agent/STATE.md). The icon report is a historical one-iteration snapshot: its no-push/stop statements describe that run, not a permanent project rule. Chrome text review is available; image review remains unverified. Main integration remains a pending explicitly authorized action.

## Separator repair — 2026-10-10

**VERIFIED bounded presentation repair**, commit `f4baa746ad33696e717f589df9bedc48eea0126c`;
final verified source including click regression `c4f4bf5d852f3d6393065449d3ddcfa5b97771d0`;
fresh before source `5f7bcc0037dc72f69bfb5f41f30a8eda180a8fd8`. The external
[review](../agent/chrome-review.md) prompted inspection of the pinned
[Standard XML](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/standardbar.xml)
and [Formatting XML](https://github.com/LibreOffice/core/blob/libreoffice-25.8.3.2/sw/uiconfig/swriter/toolbar/textobjectbar.xml),
plus the owned official running reference described in [classic-reference](classic-reference.md).
Before repair, real QML Loader assertions reproduced 13/15 separators instead of
10/11: hidden commands left adjacent separators, Formatting started with a separator,
and both bars ended with one. The first test instrumentation error and corrected red
assertion are retained separately; neither is replaced by the final pass.

`LmClassicChrome.qml` now normalizes the filtered display list only. It removes
leading/trailing separators and merges adjacency without inventing boundaries or
changing the original reference arrays, visible command objects/order, Registry or
enabled/checked state. All 32/28 visible commands remain, including disabled entries.
Six original reference/inventory/extractor/Registry file hashes and all 64 SVGs remain
unchanged. This is a visual/structural bug fix, with no new Writer commands.

Actual QML tests check both bars' exact group boundaries, Loader geometry/state and
ten rendered edge cases. Classic assertions run in 96 skin/density/light-dark/width/
language combinations at each actual Qt offscreen DPR 1/2, and on the live LOK Writer.
Final fresh complete CTest **13/13, 166.86s**; Design Lab **19 passed, 0 failed/skipped**,
**230 PNG at each DPR**, zero QML warnings. All 219 common before/after captures were
compared: 114 non-Classic images are pixel-identical; all 105 Classic differences lie
within the two toolbar bands, including live Writer. Official, live Writer before/after,
Tablet and dark Touch Chinese Phone representatives were visually inspected locally.

Ignored `.local/classic-separators-2026-10-10/verification.json` indexes source identity,
logs and 460 final PNG hashes; `before/`, `after-final/`, `after-final-dpr2/`, `pixel-comparison-final.json`
and `negative-evidence.json` retain the evidence. These are local, not published images;
clones must regenerate missing evidence. Run `check-handoff.py --require-local-evidence`
to audit saved results; it does not itself run application regression.

The single external text re-review accepted the bounded fix based on records, retained
visual HOLD, and asked about actual click dispatch. The existing live Writer test now
clicks Formatting Bold and Standard Undo, checks exact Registry identities, native
checked true→false and confirmed dirty state. Focused live QML **4 passed**, then
complete regression was repeated on the final source. External review received only
the earlier f4 records; it did not independently inspect the later click test or PNGs.

Human visual acceptance, full Classic parity, VCL button states/chrome, Formatting
fixtures and physical high DPI remain **PARTIAL / NOT RUN**. Architecture remains
**ACCEPT WITH CONDITIONS**. Next candidate: collect comparable official normal/hover/
pressed/checked/disabled/focus button geometry before a separate bounded chrome change.
