# Repository migration: Flutter archive → Qt main

This commit promotes the verified Qt/QML foundation to a standalone repository root without rewriting LibreOffice Core or changing the architecture.

- Flutter/Dart's committed historical snapshot is preserved at `archive/flutter-prototype` (original `main` commit `3b9c66629e8c477a3b6b1cf6e239272e07991a41`). Any previously uncommitted changes in a separate Flutter checkout are **not** part of that remote snapshot and must be audited separately.
- Qt source is moved from `qt/` into root `engine/`, `document/`, `commands/`, `models/`, `qml/`, `tests/`, and `main.cpp`.
- Legacy Flutter directories and metadata are removed from the new working tree; they remain reachable from the archive branch and earlier Git history. No force-push or history rewrite is involved.
- CMake, included headers, script paths and documentation pointers have been updated for the new root layout. Runtime and UI behavior are not intentionally changed.
- **Acceptance gate**: a clean configure/build, full CTest (including Wayland runtime tests where available), QML resource-backed smoke, UI Design Lab screenshot run, ABI/header tool, and packaging/relocation validation must pass before updating `main`. The local historical runtime and ignored `.local/` evidence are not part of Git.
- This repository migration does not clear the release runtime, full accessibility, or advanced IME conditions.

## Local verification v2

The migration is already present at `9bd13b1`; it is not repeated. Both launch
scripts accept `LM_BUILD_DIR` (absolute or repository-relative), defaulting to
`out/validation`. Use `LM_BUILD_DIR=out/migration-verification` to exercise the
fresh build. `/qt/qml/LibreOfficeModern` is a Qt resource prefix and remains
valid; it is not an obsolete disk path. Final build, runtime, relocation and
regression evidence is recorded in `integration-review-v2.md`.

The separate historical Flutter checkout still has eight tracked modifications
and two untracked files. Several are substantive Writer rendering/state source
changes. They are absent from `archive/flutter-prototype`. A separate archive
branch plus a patch and hash inventory of the two untracked files is the proposed
preservation route; this integration task leaves that checkout untouched and
does not overwrite the existing archive.
