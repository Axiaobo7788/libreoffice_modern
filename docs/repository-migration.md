# Repository migration: Flutter archive → Qt main

`main` is now the formal Qt/QML/C++/LibreOfficeKit development branch. PR #1 is merged. The root migration described below was completed earlier; it is not repeated during branch convergence. Current identities and evidence are indexed in [STATE](agent/STATE.md).

- Flutter/Dart history is preserved at `archive/flutter-prototype` / `56e05c2398e96569ac41e5e29dd7725253abb5cf`, whose parent is the original Flutter `main` commit `3b9c66629e8c477a3b6b1cf6e239272e07991a41`. It also contains the separate checkout's eight tracked modifications and two untracked files, verified against their original hashes and an isolated restoration. That checkout remains unchanged; the archive is not merged into Qt.
- Qt source is moved from `qt/` into root `engine/`, `document/`, `commands/`, `models/`, `qml/`, `tests/`, and `main.cpp`.
- Legacy Flutter directories and metadata are removed from the new working tree; they remain reachable from the archive branch and earlier Git history. No force-push or history rewrite is involved.
- CMake, included headers, script paths and documentation pointers have been updated for the new root layout. Runtime and UI behavior are not intentionally changed.
- **Migration acceptance evidence**: a clean configure/build, full CTest (including Wayland runtime tests where available), QML resource-backed smoke, UI Design Lab screenshot run, ABI/header tool, and development packaging/relocation validation are recorded in the historical v2 report and later source-specific STATE evidence. New application changes still require their own relevant validation. The local historical runtime and ignored `.local/` evidence are not part of Git.
- This repository migration does not clear the release runtime, full accessibility, or advanced IME conditions.

## Local verification v2

The migration is already present at `9bd13b1`; it is not repeated. Both launch
scripts accept `LM_BUILD_DIR` (absolute or repository-relative), defaulting to
`out/validation`. Use `LM_BUILD_DIR=out/migration-verification` to exercise the
fresh build. `/qt/qml/LibreOfficeModern` is a Qt resource prefix and remains
valid; it is not an obsolete disk path. Final build, runtime, relocation and
regression evidence is recorded in `integration-review-v2.md`.

The separate historical Flutter checkout still has eight tracked modifications
and two untracked files. Their contents now match the official archive's Git blobs
and restored files, 10/10. Earlier reports describing them as unarchived remain
historical execution records; the current preservation status is in STATE.
