# LibreOffice Modern

**A modern desktop interface for LibreOffice, starting with Writer.** LibreOffice Modern builds the user interface in Qt 6, Qt Quick/QML and C++. LibreOffice Core still owns document editing, layout, rendering, and file formats through a separate LibreOfficeKit helper.

Writer is the current product focus. The 25.8.3.2 Classic interface is the frozen Phase 1 reference. Phase 2 uses a versioned engine boundary to reduce UI-side workarounds while preserving document behavior. Writer remains partial, and Linux is the platform with runtime evidence. [Platform support and packaging](docs/platform-compatibility.md)

## Start here

| Goal | Entry point |
| --- | --- |
| Find the development baseline | `main` builds Modern directly from tracked source against the controlled LibreOffice **26.8.3.1** Engine ABI. See [current state](docs/agent/STATE.md) and the [roadmap](docs/agent/ROADMAP.md). |
| Recover a matching Engine | Follow the [26.8 development runtime contract](docs/runtime-contract.md#26-development-runtime) and [version-pinned Core patch stack](engine/patches/26.8.3.1/README.md). |
| Make a relocatable Linux preview or check a native build | Follow [desktop deployment](docs/platform-compatibility.md#linux-development-preview) and the [Windows and macOS preflight](docs/platform-compatibility.md#windows-and-macos-build-preflight). |
| Take over on a new Linux environment | Read [AGENTS.md](AGENTS.md), then use the [fresh clone and asset recovery steps](docs/validation-development.md#fresh-linux-environment-and-handoff-assets). |
| See Writer and the UI evidence | Read the [Classic reference](docs/ui/classic-reference.md), [parity report](docs/ui/classic-parity.md), and [selected screenshots](https://github.com/Axiaobo7788/libreoffice_modern/tree/ui-previews). |

A Git clone contains the source, command coverage and recorded decisions. Engine binaries,
profiles and raw evidence are local artifacts. `main` is the development line. Formal production
acceptance and release remain Human decisions. Native build preflight and real Writer admission
have separate evidence. The `checkpoint/lo25-writer-reference` tag
retains the matching application source for 25.8.3.2 differential runs.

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

Design Lab opens UI fixtures without an Engine. For real Writer documents, run the same binary
with `--runtime` pointing at the matching manifest-bound 26.8 directory. See the
[fish launch example](docs/validation-development.md#phase-2-local-writer-preview).

## Source map

- [`main.cpp`](main.cpp) and [`qml/`](qml/) own the desktop entry point, shell and controls.
- [`engine/`](engine/) owns the helper, IPC and runtime admission.
- [`document/`](document/) bridges document state, editing, input, rendering and accessibility.
- [`commands/CommandRegistry.cpp`](commands/CommandRegistry.cpp) routes enabled commands. The [coverage inventory](docs/ui/command-coverage.csv) identifies their tested scope.
- [`tests/`](tests/) and [`scripts/`](scripts/) own validation and tooling.

The [Flutter prototype](https://github.com/Axiaobo7788/libreoffice_modern/tree/archive/flutter-prototype) is archived. The [integration review](docs/integration-review-v2.md) records the Qt foundation and its acceptance conditions.
