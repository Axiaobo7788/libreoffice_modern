# ADR-002 — Runtime, document context and semantic UI boundaries

Date: 2026-10-09. Status: **ACCEPT WITH CONDITIONS**.

Retain Qt Quick/QML + typed C++ application + isolated LibreOfficeKit helper.
Extend that foundation narrowly; do not reopen Widgets selection or begin a
complete Writer/Calc/Impress rewrite.

1. Pin the exact Core build and its public unstable LOK headers. A real mismatched
   function-table crash proves host headers are not an acceptable runtime ABI
   contract. Bundled discovery/manifest and helper version checks reject unknown
   builds. Development staging is repeatable; clean CI/release provenance and
   dependency/license clearance remain required.
2. GUI owns document dirty/save fences/protected-action policy. Helper owns native
   resources and callbacks. Process restart is separate from content recovery.
   `_Exit` is contained to the helper after owned teardown, preserving the known
   global-exit failure and the acceptance condition.
3. Real focused-paragraph context is a bounded snapshot from Core, shared by IME
   and a single C++ accessible paragraph. No independent document text mirror,
   render OCR, or thousands of QML text nodes are introduced. Public Kit does not
   yet supply whole-document offset/layout/attribute access. Full accessibility,
   Unicode replacement/reconversion and composition metadata remain conditions.
4. Same Shell hosts real document view and explicitly labelled Design Lab
   fixtures. Fixtures do not add Writer feature coverage. CommandRegistry remains
   the sole real command state/UNO mapping source; unsupported coverage entries
   have no pretend actionable buttons.
5. Lm semantic components/tokens implement runtime LO Modern/MD3/contrast/color
   modes independently of Compact/Standard/Touch density. Qt Basic global style
   is selected before QML registration. System Native requires real per-platform
   feasibility/deployment, not a self-drawn imitation or mixed global imports.
6. Inspector is opt-in and selection does not resize the canvas. Keyboard, menu,
   command search and context surfaces remain available. Full specifications,
   preview components and measured layout/contrast tests define the next Writer
   phase without claiming that all preview controls are engine integrations.

Evidence and exact remaining gates are in foundation-status.md, runtime-contract,
helper-lifecycle, input-method-integration, accessibility-status and docs/ui.
ADR-001's original conditional decision and negative validation record stand.
