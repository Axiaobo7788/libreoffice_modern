# Repository migration: Flutter archive → Qt main

This commit promotes the verified Qt/QML foundation to a standalone repository root without rewriting LibreOffice Core or changing the architecture.

- Flutter/Dart's committed historical snapshot is preserved at `archive/flutter-prototype` (original `main` commit `3b9c66629e8c477a3b6b1cf6e239272e07991a41`). Any previously uncommitted changes in a separate Flutter checkout are **not** part of that remote snapshot and must be audited separately.
- Qt source is moved from `qt/` into root `engine/`, `document/`, `commands/`, `models/`, `qml/`, `tests/`, and `main.cpp`.
- Legacy Flutter directories and metadata are removed from the new working tree; they remain reachable from the archive branch and earlier Git history. No force-push or history rewrite is involved.
- CMake, included headers, script paths and documentation pointers have been updated for the new root layout. Runtime and UI behavior are not intentionally changed.
- **Acceptance gate**: a clean configure/build, full CTest (including Wayland runtime tests where available), QML resource-backed smoke, UI Design Lab screenshot run, ABI/header tool, and packaging/relocation validation must pass before updating `main`. The local historical runtime and ignored `.local/` evidence are not part of Git.
- This repository migration does not clear the release runtime, full accessibility, or advanced IME conditions.
