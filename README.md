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

Full instructions and limitations: [Development guide](docs/validation-development.md), [Foundation status](docs/foundation-status.md), [Runtime contract](docs/runtime-contract.md), and [UI specification](docs/ui/writer-ux-spec.md).

## Sources

- `main.cpp`: desktop application entry
- `engine/`: LibreOfficeKit helper, runtime and protocol
- `document/`: document session, rendering, input and accessibility
- `commands/`, `models/`: command registry and lazy data models
- `qml/`: Qt Quick shell and semantic components
- `tests/`: C++/Qt tests
- `scripts/`, `docs/`: validation, packaging and documentation

The Flutter/Dart technical prototype is preserved on [`archive/flutter-prototype`](https://github.com/Axiaobo7788/libreoffice_modern/tree/archive/flutter-prototype). The old Qt architecture checkpoints remain in Git history. This branch has **ACCEPT WITH CONDITIONS** status, not a complete application or release.
