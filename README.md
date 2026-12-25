# LibreOffice Modern

A Qt 6 / Qt Quick (QML) and C++ office frontend backed by LibreOffice document semantics. The project has entered **Phase 2 — LibreOffice Engine Modernization** and remains **not yet a complete Writer replacement or a redistributable release**.

## Build

The build requires Qt 6.10+, CMake 3.24+, C++20, Ninja and the libarchive development library. Actual document rendering requires the validated LibreOffice runtime and matching LOK headers. The UI Design Lab can run without a runtime.

```sh
cmake -S . -B out/validation -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/validation -j4
scripts/run-design-lab.sh
ctest --test-dir out/validation --output-on-failure -j1
```

Full instructions and limitations: [Development guide](docs/validation-development.md), [Foundation status](docs/foundation-status.md), [Runtime contract](docs/runtime-contract.md), and [Classic reference](docs/ui/classic-reference.md). Writer 25.8.3.2 Classic is now the **feature-frozen Phase 1 conformance/reference baseline**. The active direction is Phase 2 Engine Modernization: establish a cleaner versioned frontend↔Core boundary while preserving LibreOffice's mature Writer semantics, layout and format compatibility. See [Current state](docs/agent/STATE.md) for the sole authoritative active Architecture Batch and current validation identity, and [Dependency roadmap](docs/agent/ROADMAP.md) for ordered Phase 2 milestone status and dependencies (historical M0-T test-architecture refactoring is sealed).

For a staged Linux build, see [Phase 2 local Writer preview](docs/validation-development.md#phase-2-local-writer-preview). [Platform compatibility](docs/platform-compatibility.md) tracks the Windows preview and release gates.

Agent entry: [AGENTS.md](AGENTS.md) → [Current state](docs/agent/STATE.md) → [Dependency roadmap](docs/agent/ROADMAP.md) and [Autonomy protocol](docs/agent/AUTONOMY.md). `main` is the formal Qt development branch; PR #1 is merged. Flutter is retained in `archive/flutter-prototype`, and `ui-previews` remains independent visual evidence. Daily development defaults to `main`; [Git convergence](docs/agent/git-governance.md) preserves the integration and historical audit records. Recheck Git for current identities. [Portable quality checks](docs/validation-development.md#portable-quality-gates-and-fresh-directory-recovery) have run successfully on GitHub Actions; consult the current HEAD's checks separately from local runtime validation.

The Qt foundation's historical acceptance is described in [Integration review v2](docs/integration-review-v2.md): bounded tile transport, convergent visible caching, guarded editing, and an [official Writer Classic reference](docs/ui/classic-reference.md). [Layout, skin and density](docs/ui/layout-system.md) are independent. The existing registry remains the authority for live commands; reference fixtures are labeled and unavailable commands disabled.

Reproducible [UI evidence publishing](docs/ui/evidence-publishing.md) runs the existing Design Lab matrix and controlled live Writer captures, then publishes selected PNGs and a manifest to the independent [`ui-previews` branch](https://github.com/Axiaobo7788/libreoffice_modern/tree/ui-previews). Full tests and evidence capture require the verified runtime even though the interactive fixture lab can open without one. Use `LM_BUILD_DIR=out/migration-verification` to select the fresh verification build.

## Sources

- `main.cpp`: desktop application entry
- `engine/`: LibreOfficeKit helper, runtime and protocol
- `document/`: document session, rendering, input and accessibility
- `commands/`, `models/`: command registry and lazy data models
- `qml/`: Qt Quick shell and semantic components
- `tests/`: C++/Qt tests
- `scripts/`, `docs/`: validation, packaging and documentation

The Flutter/Dart technical prototype is preserved on [`archive/flutter-prototype`](https://github.com/Axiaobo7788/libreoffice_modern/tree/archive/flutter-prototype). The old Qt architecture checkpoints remain in Git history. This branch has **ACCEPT WITH CONDITIONS** status, not a complete application or release.
