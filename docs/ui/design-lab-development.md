# Design Lab run and verification

Use the same `libreoffice-modern` application and Main.qml. Click **Design Lab / 设计实验室** in primary workspace navigation. Click Appearance for LO Modern/Material 3, Compact/Standard/Touch, Light/Dark/Follow System, High Contrast and English/Chinese. Eight scenario selectors operate only on clearly labeled fixtures. Switch **Document** to test actual LOK input and formatting; **Models & scale** retains the original virtualization lab.

```bash
cmake -S . -B out/validation -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/validation -j4
# Override with LM_BUILD_DIR=out/migration-verification for the fresh migration build.
# UI-only entry works without a configured LibreOffice runtime.
scripts/run-design-lab.sh --design-lab

# Add a validated runtime/document to switch between fixtures and live Writer.
scripts/run-design-lab.sh --design-lab --runtime "$LM_LO_RUNTIME" '.local/fixtures/多页 validation.odt'

# Full suite includes ownedWriterEvidence; provide validated runtime and generated ODT.
export QT_QUICK_CONTROLS_STYLE=Basic
python3 scripts/generate-fixtures.py .local/fixtures
export LM_TEST_DOCUMENT="$PWD/.local/fixtures/多页 validation.odt"
# Export LM_LO_RUNTIME as described in ../validation-development.md first.
mkdir -p .local/design-lab .local/design-lab-dpr2
scripts/run-design-lab.sh --test -o .local/design-lab/results.txt,txt

# Same suite at Qt software pixel scale 2, not a physical-device acceptance test.
QT_SCALE_FACTOR=2 LM_DESIGN_EVIDENCE="$PWD/.local/design-lab-dpr2" \
  scripts/run-design-lab.sh --test -o .local/design-lab-dpr2/results.txt,txt
```

`DesignLabTests` loads the actual Main shell with actual C++ command/session/models. Fixture scenarios keep the session unopened so unsupported actions cannot touch Writer; the added `ownedWriterEvidence` test explicitly opens a generated document using the validated runtime. The full suite therefore requires Core, although the interactive fixture lab can open without it. Tests cover all eight scenarios, disabled real command state, fixture selection and focus, optional panel toggles, menu/palette/dialog keyboard behavior, QML warnings and text/focus contrast. The matrix covers 2 skins × 3 densities × 2 light/dark modes × 4 viewports × 2 languages, plus High Contrast and Follow System. Results and PNGs go to ignored `.local/design-lab*` directories.

This suite provides fixture/component evidence. The separate `architecture-runtime` remains required for real Core rendering/input/state/open/save/reopen/helper behavior; compiled-app-smoke covers QML resource packaging. Offscreen images and synthetic keyboard tests do not prove physical tablet/stylus use, assistive reading or native platform look. Follow System's resolved palette is captured; changing the actual operating system preference is not automated here.

Before feature development, maintain the coverage CSV and register real commands in C++, with actual argument and callback tests. Never wire specimen font/color/image/table controls straight to guessed UNO strings. Add authoritative context/navigation data before replacing their fixtures.

## Historical Foundation v1 evidence

The following table belongs to `9147b2e`, not the current suite. Later v2 and Standard-icon results are in [integration review](../integration-review-v2.md), [icon trial](classic-iteration-01.md) and [STATE](../agent/STATE.md): the icon source has 8/8 QtTest cases and 219 captures per DPR. No new application regression was run for the governance-only update.

| Check | Result | Evidence |
|---|---|---|
| Same-shell Design Lab/source QML | 5 QtTest cases passed, 0 failed/skipped, 7.578 s | `.local/ctest/design-lab.txt`, `.local/design-lab/report.json` |
| Screenshot/component matrix | 111 PNGs at DPR 1; 96 skin/density/light-dark/size/language combinations plus scenario/interaction/contrast/focus captures; no QML warnings | `.local/design-lab/` |
| DPR 2 | 5 cases passed, 0 failed/skipped, 14.731 s; 111 PNGs and no QML warnings | `.local/design-lab-dpr2/results-final.txt`, `report.json` |
| Real Main unsaved protection | 5 cases passed, 0 failed/skipped, 1.687 s; failed save → retry via Save button → confirmed close/reopen; crash Cancel/Discard; window close Cancel/Discard | `.local/ctest/design-safety.txt` |
| Compiled resources/entry | `--design-lab --smoke-output` passed without a document/runtime prerequisite | `.local/ctest/compiled-design-lab.png` |
| Integrated final regression | 10/10 CTest tests passed, 77.97 s | `.local/foundation-ctest-final.log` |

Visual inspection included the live fixture panel screenshot (both font selectors agree), Chinese MD3 Dark/Touch at 390×760, English desktop layouts and High Contrast. The phone lab's scenario selector occupies several rows; sample body remains scrollable. This is the explicit fixture presentation, not the final phone Writer command structure.

Negative evidence is retained: early Flow read-only implicitHeight assignment prevented Main loading; the first test cleanup then dereferenced a null window (test-only SIGSEGV, subsequently guarded). Actual screenshots exposed Basic-style horizontal padding not included in intrinsic button sizing and fractional Chinese font widths lost by layout allocation; the sizing now accounts for the real content box and reserves its intrinsic pixel width. Fixture editor tab traversal, shared picker state, dark indicators and popup keyboard focus were corrected and included in the final suite. Earlier logs remain under `.local/design-lab-results-*` and are not treated as final acceptance.

The helper emits the already documented historical libcurl/libproxy version warning; the deliberate SIGKILL case lacks normal shutdown acknowledgement as expected. Neither warning is erased by these successful UI tests.

No physical touch/stylus device, Orca reading, native Windows/macOS/mobile controls or physical OS palette toggle is proved by these tests. Current Chinese palette search still uses canonical English labels/IDs. The wider foundation retains ACCEPT WITH CONDITIONS.
