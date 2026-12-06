# UI Evidence Publisher

Run from a clean committed source checkout with the verified 25.8.3.2 runtime:

```sh
export LM_LO_RUNTIME=/path/to/verified/libreoffice
python3 scripts/ui/publish-evidence.py --build-dir out/migration-verification --dry-run
python3 scripts/ui/publish-evidence.py --build-dir out/migration-verification --push
```

`--dry-run` actually configures/builds the fresh-root targets (`classic-shell-chrome-ui-tests` after M0-T), generates repository-owned documents, runs the existing Design Lab test driver at DPR 1 and 2, verifies PNGs and complete metadata, and prepares sixteen selected images plus a manifest. It does not commit or push. Without `--dry-run`, the publisher commits to the dedicated `ui-previews` worktree; `--push` explicitly publishes it. Source checkout/branch never switches. Existing preview history is preserved; no force push. A divergent remote or dirty preview worktree fails visibly. The tool reuses current Git authentication and never creates credentials. Repository URLs are derived from the current `origin`; the publisher accepts any GitHub owner only when the repository basename is exactly `libreoffice_modern`, it is running from that repository root, and all existing preview-worktree and fast-forward protections pass.

Raw captures, reports and controlled documents are retained in ignored `.local/ui-evidence/<source-prefix>-<unique-run>/`. The original 111-image matrix per DPR remains, with Classic and controlled live Writer captures added. Only sixteen representative PNGs enter the preview branch under `<source-commit>/`, alongside `manifest.json`. Preview size is bounded to 1600px and 1.5 MB per PNG; originals remain local. PNGs retain readable text. Manifest fields include source branch/commit, scenario, layout, skin, density, color/high-contrast mode, language, logical viewport, measured DPR, actual Qt/platform/renderer, fixture/live ownership, pixel sizes, timestamps, test results, SHA256 and complete GitHub paths/URLs.

The compiled capture binary embeds its configure-time source SHA; the publisher reconfigures and builds before capture, rejects a dirty source tree, stale binary report, skipped/failed tests, QML warnings, unknown document ownership, unsafe filenames, blank/non-PNG content or incorrect dimensions. It accepts no arbitrary document parameter. Raw absolute paths and environment values are not included in the published manifest. Unit tests exercise preparation and rejection paths without Git/network mutation; the full dry-run separately exercises the actual application.

The reused tests check region order, canvas space, label clipping, target density, contrast, bounded menus and focus behavior across the matrix. Live Writer checks an unchanged menubar pixel region after native painting and exercises 1280×800, 2560×1440, 3840×2160 at three zoom levels. DPR in metadata is read from the Qt window, not assumed from an environment variable. These offscreen runs are actual Qt viewport tests with a software renderer; physical high-DPI monitor, Wayland/OpenGL and Vulkan acceptance are separate evidence.

A successful PNG write proves capture only. Codex additionally opens representative desktop/phone/theme/live/menu/sidebar images, fixes concrete visual defects, and reruns the matrix. Published evidence awaits Human product review; uploading does not automatically trigger ChatGPT background review. Private documents, user profiles, usernames and tokens must never appear in published captures or metadata.

Existing evidence for a source SHA is immutable; a different screenshot set for that SHA is rejected rather than silently overwritten. A push failure leaves the local preview commit and raw evidence intact, reports failure, and cannot count as successful publication. Output provides the exact GitHub folder and manifest paths for connected GitHub readers.

## Same-machine Classic qualification

Classic visual qualification is separate from the ordinary Feature screenshot matrix and publisher.
For shared Classic chrome/layout work, launch the verified 25.8.3.2 GUI runtime with an isolated
profile and controlled document, then capture only its owned X11 client:

```sh
python3 scripts/ui/capture-lo-classic.py \
  --profile-marker <isolated-profile-marker> \
  --title <controlled-document-title> \
  --output .local/classic-visual-reference/reference.png

python3 scripts/ui/compare-classic-captures.py \
  .local/classic-visual-reference/reference.png \
  .local/design-lab/writer-live.png \
  --provenance .local/classic-visual-reference/provenance.json \
  --output-dir .local/classic-visual-reference/bundle
```

The capture fails unless profile marker, PID, title and WM_CLASS identify exactly one window. The
comparison emits `reference.png`, `modern.png`, `overlay.png`, `diff.png` and `manifest.json`, with
one repeatable page/canvas geometry measurement. The caller owns the sanitized provenance file; it
must record exact source/runtime/document identity without personal paths or credentials. It must
also record an explicit positive `reference.captureScale` and `modern.captureScale`: equal PNG pixel
dimensions do not prove equal logical viewport dimensions when X11/compositor and Qt DPR paths
differ. The manifest preserves raw captured-pixel geometry and reports a separate normalized logical
geometry, viewport, and center offset. Pixel difference is diagnostic and never an automatic
fidelity verdict. Raw bundles remain ignored under
`.local/`; publishing a reviewed subset to `ui-previews` is a separate decision. Ordinary Writer
Feature gates do not launch the external GUI reference runtime.
