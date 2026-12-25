# Desktop platform compatibility and deployment

Linux desktop is the verified implementation platform; the architecture retains
C++/Qt boundaries, but other platforms have open engineering gates.

| Platform | Current status | Required platform work |
|---|---|---|
| Linux Wayland/KDE/AMD | Implemented with limitations; real LO helper/input/rendering and two GPU/DPR configurations | Clean host baseline, complete deps, physical seat/candidate popup and screen-reader/device acceptance |
| Linux X11/other compositors | Not run | Native focus/clipboard/IME and renderer/deployment tests |
| Windows | Hosted UCRT64 x64 build, install and Qt startup PASS. Writer runtime and deployment NOT RUN | Compatible helper event loop and runtime/DLL audit, Qt Quick deployment, Windows document and input validation |
| macOS | Hosted arm64 build, install and Qt startup PASS. Writer runtime and deployment NOT RUN | Mach-O loaded image audit, app bundle helper/resource layout, signing, Cocoa input and accessibility |
| Android | NOT RUN — TOOLCHAIN UNAVAILABLE | Qt Android kit + architecture-matched Core/runtime, Activity/service lifecycle, app sandbox/URI documents, virtual keyboard/gesture/device validation |
| iOS | Not run — toolchain unavailable | iOS deployment/LO build, UIKit IME/VoiceOver and process isolation feasibility; spawning desktop helper cannot be assumed available |

No Android kit was found in the configured/common Qt locations. Desktop Qt ships
Android mkspec files; these are not an Android toolchain. SDK/NDKs alone do not
satisfy Qt Android build requirements. Nothing was installed or system-modified.

Qt logical px/DPR, scene graph textures and QQuickItem input are platform-neutral.
Rendering uses public Qt APIs; OpenGL and Vulkan have actual Linux regression.
No hard requirement for one GPU backend is placed in product QML. Font fallback
uses Qt/system fonts; Chinese/English captures verify the current host, not a
portable packaged font set. A licensed font/dependency policy is still required.

Linux loader audit uses ELF, `$ORIGIN`, `/proc/self/maps`, `ldd` and `readelf`.
Runtime admission refuses Writer Core on other platforms until their matched
native layouts and loaded-module audits exist. In the flat CMake install, the
helper is a sibling executable, with `.exe` on Windows. This layout also keeps
the application independent of the future macOS app bundle structure.

File API uses QUrl/QFileInfo/QDir and encoded bootstrap URLs. Unicode/space names,
relative project cwd and moved absolute package roots have tests. Only local-file
URLs are currently accepted; mobile content/security-scoped URLs require a file
access boundary, not conversion to a guessed filesystem path.

KWin script focus is an explicitly enabled, self-PID-only test fixture in the
existing validation suite; it is not product code or a compositor configuration
change. Unix kill fixtures are guarded and unsupported targets are not marked
passed. Fcitx private QPA access is optional test-only; product input uses public
Qt APIs. Linux tested fcitx5 commit/cancel differs from physical Wayland keyboard
seat and popup observation. Windows TSF/macOS/native mobile reconversion still
requires actual platform evidence.

System Native remains a target skin/deployment feasibility investigation:
platform file dialogs/integration can use Qt native boundaries where available,
while large document command chrome remains semantic Lm components. Dynamically
mixing native global styles is not a validated theme switch. See theme-architecture.

## Linux development preview

With a build and its Qt SDK installed, set `LM_KIT` to the verified 26.8.3.1
runtime and `LM_QTPATHS` to `qtpaths` from the build's actual Qt kit.

```sh
cmake --build out/preview --target libreoffice-modern --parallel 2
cmake --install out/preview --prefix .local/desktop-app
python3 scripts/runtime/runtime-tool.py package-dev \
  --source "$LM_KIT" --build .local/desktop-app \
  --qtpaths "$LM_QTPATHS" --dest .local/desktop-preview
python3 scripts/runtime/runtime-tool.py verify-package .local/desktop-preview
.local/desktop-preview/launch
```

The bundle copies the exact Kit manifest and payload, both executables, Qt
libraries, Quick imports and plugins, and local launch configuration. The
launcher ignores inherited Kit/profile, Qt import/plugin and Linux loader
overrides. Writer uses a separate application data profile outside the runtime.
Qt image plugins are limited to the listed Qt formats. LibreOffice import and
export filters come from the matched Kit. The preview still requires compatible
host system libraries and fonts. Clean-host and redistribution qualification
remain open.

The [Linux handoff assets](validation-development.md#fresh-linux-environment-and-handoff-assets)
carry the verified Kit separately from Modern and Qt. The inventory records required ELF
symbol versions and the host SONAMEs observed on the reference system. Verify both the
archive checksum and the Kit on the receiving machine before running Writer.

Run [the relocation probe](runtime-contract.md#repeatable-staging-and-relocation)
through the test-owned offscreen launcher to verify a real Writer frame and
both loaded library sets after moving to a new path. The evidence directory
stays outside the package, which is hashed again after shutdown.

## Windows and macOS build preflight

Run the manually dispatched [Desktop build preflight](../.github/workflows/desktop-build.yml)
on a source checkpoint that changes these build inputs. Choose Windows, macOS
or both. It records the source, native compiler, Qt and libarchive versions,
builds and installs both targets with tests disabled, and invokes the installed
desktop binary's Qt offscreen help path on the runner. The jobs use the runner's
Qt SDK and do not load a LibreOffice runtime. Build preflight, native Writer
validation and clean-machine deployment have separate evidence.

The [hosted checkpoint](https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/51781049538)
at `e22b2a81820f5dbe79f9d6c5eb5f9d34b645c6ba` passed on both platforms with Qt 6.12.1.
Windows used GNU 16.2.0 UCRT64 and macOS used AppleClang 17.0.0 on arm64. Both
installed the app and helper, then ran the installed app with `--help`.
The [first run](https://github.com/Axiaobo7788/libreoffice_modern/actions/runs/51780198463)
preserves the Windows SDK `near` collision and the macOS split-package QtQuick
lookup failure. The follow-up uses a neutral C++ variable name and supplies
Qt's component-prefix list explicitly for the separate Homebrew modules.

## Windows preview and release gates

The Linux candidate uses the repository's patched and manifest-bound
LibreOffice 26.8.3.1. The entry fix in
[`0001-linux-kit-unipoll-entry.patch`](../engine/patches/26.8.3.1/0001-linux-kit-unipoll-entry.patch)
is guarded for Linux. The current helper queues the first Writer load until the
Kit loop polls. A native Windows preflight must establish that callback and
clean shutdown with the selected Windows Core and matching headers. The same
first-poll requirement applies to macOS with its native execution mode. Both
platforms lack native Writer runtime qualification.

1. On a Windows x64 runner, establish the pinned Core/DLL identity, init/first
   poll, and clean stop using an isolated profile and a generated document.
2. Qualify the app and helper with the matching DLL/bootstrap layout and
   loaded-module provenance audit. Deploy Qt Quick plugins and dependencies
   with [windeployqt](https://doc.qt.io/qt-6.10/windows-deployment.html), then test
   the relocated app on a Windows machine without the development Qt SDK.
3. Verify create, open, edit, save and reopen against independent ODT contents.
   Include Unicode paths, readonly and helper failure. Release qualification
   additionally requires the platform input/accessibility and redistributable
   dependency gates in [runtime contract](runtime-contract.md#license-and-release-gates).
