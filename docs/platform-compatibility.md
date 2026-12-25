# Platform compatibility — Foundation v1

Linux desktop is the verified implementation platform; the architecture retains
C++/Qt boundaries, but other platforms have open engineering gates.

| Platform | Current status | Required platform work |
|---|---|---|
| Linux Wayland/KDE/AMD | Implemented with limitations; real LO helper/input/rendering and two GPU/DPR configurations | Clean host baseline, complete deps, physical seat/candidate popup and screen-reader/device acceptance |
| Linux X11/other compositors | Not run | Native focus/clipboard/IME and renderer/deployment tests |
| Windows | NOT RUN / no preview package | Native toolchain, compatible helper event loop and runtime/DLL audit, Qt Quick deployment, Windows document and input validation |
| macOS | Not run — toolchain unavailable | App bundle Frameworks/Resources helper location, signing/hardened runtime, macdeployqt, Cocoa IME/VoiceOver, entitlements/process policy |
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

Linux loader audit and staging scripts are isolated in RuntimeManifest's
Q_OS_LINUX block and scripts/runtime. `$ORIGIN`, ELF/ldd/readelf, Arch package
license harvesting and /proc metrics are Linux-specific; they are not portable
release implementations. RuntimeConfig currently discovers Linux program .so/rc
layout; future per-platform locator/deployer must provide matching layouts without
changing document/presentation ownership. Helper executable suffix/location must
be resolved on Windows/macOS rather than assuming the Linux binary name.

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

## Windows preview and release gates

The Linux candidate uses the repository's patched and manifest-bound
LibreOffice 26.8.3.1. The entry fix in
[`0001-linux-kit-unipoll-entry.patch`](../engine/patches/26.8.3.1/0001-linux-kit-unipoll-entry.patch)
is guarded for Linux. The current helper queues the first Writer load until the
Kit loop polls. A native Windows preflight must establish that callback and
clean shutdown with the selected Windows Core and matching headers. Windows
compilation, first poll, and Writer document operations remain **NOT RUN**.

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
