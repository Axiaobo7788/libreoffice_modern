# Environment findings — architecture validation

Audit date: 2026-10-09. Machine-specific details and asset paths are in the ignored
`.local/audit-report.md`. Historical directories were inspected read-only.

- The current checkout is clean at historical commit `3b9c666`; the validation
  branch is `reboot/qml-validation`. Flutter sources remain historical references.
- A separate historical Flutter checkout has eight modified tracked files and two
  untracked files; no commits absent from its remote-tracking refs were found.
  This is not a live remote synchronization assertion. Those files were not changed.
- Historical `wrapper.c` and `wrapper.h` are byte-identical to this repository.
  No unpreserved wrapper improvements were discovered.
- A complete 812 MiB historical LibreOfficeDev runtime survives. Its executable
  reports 25.8.3.2.0, core commit `f48bd21eb74b0791477f054da186b072e103d642`.
  Bootstrap files, registries, library, and share directory exist. It is evaluated
  in place with a new private profile; nothing is copied into the repository.
- The historical Core source checkout is absent at its known location. Related
  home-directory filename metadata scanning found no replacement Core build tree.
- System LibreOffice 26.8.0.3 and its SDK provide LOK headers and shared libraries.
  Development may explicitly opt into this fallback; packaged builds must require
  `runtime/libreoffice` beside the application and fail if absent.
- Qt 6.11.2, Quick, Quick Controls, Wayland, CMake 4.4.3, Ninja 1.13.2 and GCC 16
  are installed. The current desktop is KDE Wayland with accelerated AMD/Mesa.
- fcitx5 and Chinese addons are installed and running; the Qt input plugin is
  selected. Screen-reader executable availability is checked in the private audit.
- An Android SDK exists. A usable **Qt Android** kit still needs verification;
  an Android SDK alone is not evidence that this desktop Qt can cross-compile.

## Reusable historical knowledge

Reuse explicit office/document ownership, isolated profile setup, encoded file
URLs, document size in twips, tiled rendering, client zoom/visible area, UNO state
callbacks, input and clipboard API boundaries. Replace the global C-wrapper
handles and Dart glue with RAII C++ resources and one serialized engine worker.
The old loader's process-specific absolute paths and runtime `LD_LIBRARY_PATH`
mutation are not copied: dynamic-loader search setup must precede process launch.
