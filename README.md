# LibreOffice Modern

**A modern desktop interface for LibreOffice, starting with Writer.** LibreOffice Modern builds the user interface in Qt 6, Qt Quick/QML and C++. LibreOffice Core still owns document editing, layout, rendering, and file formats through a separate LibreOfficeKit helper.

Writer is the current product focus. The 25.8.3.2 Classic interface is the frozen Phase 1 reference. Phase 2 uses a versioned engine boundary to reduce UI-side workarounds while preserving document behavior. Writer remains partial, and Linux is the platform with runtime evidence. [Platform support and packaging](docs/platform-compatibility.md)

## Start here

| Goal | Entry point |
| --- | --- |
| Find the product baseline | [Default branch `main`](https://github.com/Axiaobo7788/libreoffice_modern/tree/main) uses the pinned 25.8.3.2 helper. Read its [branch status](https://github.com/Axiaobo7788/libreoffice_modern/blob/main/docs/agent/STATE.md). |
| Find the latest engine progress | The [Phase 2 status](https://github.com/Axiaobo7788/libreoffice_modern/blob/codex/m1-stock-lok-reproducer/docs/agent/STATE.md), [roadmap](https://github.com/Axiaobo7788/libreoffice_modern/blob/codex/m1-stock-lok-reproducer/docs/agent/ROADMAP.md), and [Core patch provenance](https://github.com/Axiaobo7788/libreoffice_modern/blob/codex/m1-stock-lok-reproducer/engine/patches/26.8.3.1/README.md) live on `codex/m1-stock-lok-reproducer`. Its patched 26.8.3.1 runtime is experimental. |
| Take over as a contributor or agent | Read [AGENTS.md](AGENTS.md), then the status for the line you are working on. Check the current Git refs and [recovery guide](docs/validation-development.md#portable-quality-gates-and-fresh-directory-recovery). |
| See Writer and the UI evidence | Read the [Classic reference](docs/ui/classic-reference.md), [parity report](docs/ui/classic-parity.md), and [selected screenshots](https://github.com/Axiaobo7788/libreoffice_modern/tree/ui-previews). |

A Git clone contains the source, command coverage, and recorded decisions. Locally built engines, profiles, and raw validation evidence may be absent on a new machine. The Phase 2 status records the tested source, runtime identities, and remaining gates. To read it without switching branches, explicitly fetch the experimental branch. This also works in a shallow single-branch checkout:

```sh
git fetch --no-tags origin refs/heads/codex/m1-stock-lok-reproducer &&
  git show FETCH_HEAD:docs/agent/STATE.md | sed -n '1,55p'
```

The recovery checker needs commit history. If the checkout is shallow, run `git fetch --unshallow origin` before the static check:

```sh
python3 scripts/agent/check-handoff.py --static-only
```

## Build and preview on Linux

Install Qt 6.10 or newer with Quick, Quick Controls 2, Network and Linguist Tools, a C++20 compiler, CMake 3.24 or newer, Ninja, and the libarchive development package. From the repository root:

```sh
cmake -S . -B out/preview -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build out/preview --target libreoffice-modern --parallel 2
env LM_BUILD_DIR=out/preview scripts/run-design-lab.sh
```

Design Lab opens the UI fixtures without a LibreOffice runtime. For real Writer documents, use the runtime whose version, headers and manifest match the built helper. Setup and platform-specific tests are in the [development guide](docs/validation-development.md) and [runtime contract](docs/runtime-contract.md). If you have a staged 26.8 build, see the [fish launch example](https://github.com/Axiaobo7788/libreoffice_modern/blob/codex/m1-stock-lok-reproducer/docs/validation-development.md#phase-2-local-writer-preview).

## Source map

- [`main.cpp`](main.cpp) and [`qml/`](qml/) own the desktop entry point, shell and controls.
- [`engine/`](engine/) owns the helper, IPC and runtime admission.
- [`document/`](document/) bridges document state, editing, input, rendering and accessibility.
- [`commands/CommandRegistry.cpp`](commands/CommandRegistry.cpp) routes enabled commands. The [coverage inventory](docs/ui/command-coverage.csv) identifies their tested scope.
- [`tests/`](tests/) and [`scripts/`](scripts/) own validation and tooling.

The [Flutter prototype](https://github.com/Axiaobo7788/libreoffice_modern/tree/archive/flutter-prototype) is archived. The [integration review](docs/integration-review-v2.md) records the Qt foundation and its acceptance conditions.
