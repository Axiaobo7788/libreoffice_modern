# LibreOffice Modern

A Qt 6 / Qt Quick (QML) and C++ frontend for LibreOfficeKit. This repository is an experimental foundation, **not yet a complete Writer replacement or a redistributable release**.

## Build

Requirements: Qt 6.10+, CMake 3.24+, C++20, Ninja. Validated LibreOffice runtime and matching LOK headers are required for actual document rendering; the UI Design Lab can run without a runtime.

```sh
cmake -S . -B out/validation -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/validation -j4
scripts/run-design-lab.sh
ctest --test-dir out/validation --output-on-failure -j1
```

Full instructions and limitations: [Development guide](docs/validation-development.md), [Foundation status](docs/foundation-status.md), [Runtime contract](docs/runtime-contract.md), and [Classic reference](docs/ui/classic-reference.md). The current product target is faithful Writer 25.8.3.2 Classic replication; earlier modern UX specifications remain experiments.

Agent entry: [AGENTS.md](AGENTS.md) → [Current state](docs/agent/STATE.md) → [Dependency roadmap](docs/agent/ROADMAP.md) and [Autonomy protocol](docs/agent/AUTONOMY.md). [Git convergence](docs/agent/git-governance.md) records the actual ancestry and pending gates. Remote `main` remains Flutter at the 2026-10-11 audit; this Qt candidate has not been merged. Always recheck Git rather than treating this snapshot as a live branch assertion. [Portable quality checks](docs/validation-development.md#可移植质量门禁与新目录恢复) run without private runtime assets; their GitHub Actions execution is still NOT RUN.

The current Qt candidate is described in [Integration review v2](docs/integration-review-v2.md): bounded tile transport, convergent visible caching, guarded editing, and an [official Writer Classic reference](docs/ui/classic-reference.md). [Layout, skin and density](docs/ui/layout-system.md) are independent. The existing registry remains the authority for live commands; reference fixtures are labeled and unavailable commands disabled.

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
