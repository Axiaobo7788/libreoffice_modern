# Environment findings — architecture validation

Audit date: 2026-10-09. Machine-specific details and asset paths are in the ignored
`.local/audit-report.md`. Historical directories were inspected read-only.

- The audit started with a clean checkout at historical commit `3b9c666`; the validation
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
  This runtime fails the required unipoll event-loop contract in this experiment;
  it is not an accepted runtime. The historical 25.8.3.2 runtime passes the actual
  document/input/lifecycle tests. Development has an explicit system opt-in;
  packaged builds must require `runtime/libreoffice` and prohibit this fallback.
- Qt 6.11.2, Quick, Quick Controls, Wayland, CMake 4.4.3, Ninja 1.13.2 and GCC 16
  are installed. The current desktop is KDE Wayland with accelerated AMD/Mesa.
- fcitx5 5.1.22 and pinyin are installed and running. The real Qt fcitx platform
  plugin and D-Bus controller were exercised against the LOK document; the prior
  input method was restored. Orca is unavailable: screen reader **NOT RUN**.
- Android SDK/NDK assets exist, but no usable **Qt Android** kit was found in the
  checked installations: **NOT RUN — toolchain unavailable**. No toolchain was
  installed. An Android SDK alone does not make desktop Qt cross-compile capable.

## Reusable historical knowledge

Reuse explicit office/document ownership, isolated profile setup, encoded file
URLs, document size in twips, tiled rendering, client zoom/visible area, UNO state
callbacks, input and clipboard API boundaries. Replace the global C-wrapper
handles and Dart glue with RAII C++ resources and one serialized engine worker
in an isolated helper process. Native atexit and asynchronous input failures,
their fixes and remaining runtime conditions are recorded in the validation report.
The old loader's process-specific absolute paths and runtime `LD_LIBRARY_PATH`
mutation are not copied: dynamic-loader search setup must precede process launch.
