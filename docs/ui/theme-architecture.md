# Semantic skin and token architecture

The executable starts Qt Quick Controls **Basic** before loading any QML. Every business component uses the `Lm*` semantic components and `LmTheme` roles. LO Modern and MD3 are runtime semantic skins over that single Basic foundation. Density and color mode are independent. There are no imports of mutually exclusive Material/Universal/native control styles in business QML.

Qt's official [QQuickStyle documentation](https://doc.qt.io/qt-6/qquickstyle.html) requires style selection before QML types register and rules out changing the global style afterwards. The official [style selection documentation](https://doc.qt.io/qt-6/qtquickcontrols-styles.html) also explains that compile-time style selection cannot support runtime changes and lists platform-specific style availability. Thus this lab's switch changes semantic tokens, never calls `setStyle()` after load. Documentation versions may advance; implementation was built against the installed Qt 6.11.2.

`LmTheme.qml` is a small semantic configuration/token facade, not an application state container. It owns `skin`, `density`, `colorMode`, `dark` compatibility input, `highContrast`, `language`, and resolved semantic metrics/colors. It does not own sessions, commands, document text, model selection or platform paths. The JSON specification defines units, values and supported/reserved token states; no motion or shadow implementation is claimed solely because a token exists.

- LO Modern uses restrained green accent, small corners and compact office hierarchy.
- MD3 uses violet accent, larger corners and the same semantic states. It is an MD3-inspired optional skin, not a claim of complete Google Material component compliance.
- Light/Dark/Follow System resolve the same roles. Follow System reads the actual Qt SystemPalette window brightness; automatic changes depend on the platform plugin exposing palette updates. [SystemPalette](https://doc.qt.io/qt-6/qml-qtquick-systempalette.html) provides native palette roles. Physical OS theme switching is not proven by a screenshot.
- High Contrast replaces semantic roles with black/white and high visibility accent, square corners and 3 px focus. This is a selectable application mode; OS high contrast preference propagation is future work.
- Compact/Standard/Touch control sizes are 30/36/48 logical pixels, independent of skin. Touch targets remain at least 48 px, including status controls.
- English/Chinese shell and command presentation switch at runtime. Canonical registry IDs/labels remain stable. Current C++ palette search uses canonical English labels/IDs; this is explicitly a localization limitation rather than a duplicated QML command list.

## Classic desktop presentation

The shared Classic invariant is the pinned Writer hierarchy, order, visibility, grouping and
controller semantics. One set of QML controls owns keyboard and accessible behavior. One Registry,
document session and isolated LibreOfficeKit helper own action identity and document state.
[`LmClassicStyle`](../../qml/components/LmClassicStyle.qml) supplies only presentation. Its consumers
use roles for frame, menu, workspace, selector faces, control states, focus and relevant metrics.
The Sidebar, status bar and ruler retain their existing logical layout and consume the corresponding
frame or workspace roles. The desktop packs apply to the production Classic desktop surface
over Basic. Other layouts, MD3 and the fixture scenes keep their existing semantic presentation.

| Selection | Bounded implementation and reference |
| --- | --- |
| Auto | Uses the actual desktop QPA and a recognized KDE/Plasma or GNOME session identity on Linux. Unknown, conflicting and offscreen identities resolve to Qt Generic. |
| Breeze | Qualified against Writer 25.8.3.2 KF6/Qt6 with Breeze Light. The frame, workspace and fields may take the active Qt Window, Mid and Base roles under the existing legibility and color-mode guards. A controlled Light palette is available for an explicit cross-desktop choice. The Compact default field/band pair is 32/36 logical px, with font-sensitive minimums. |
| Adwaita | Qualified against Writer 25.8.3.2 GTK3/Adwaita in the matched Light scene. The field/band pair is 34/39 logical px. Frame, popups, selectors, control states and scrollbar colors come from the Adwaita reference and installed GTK3 theme resource. Focus and selected menu contrast use the application's accessibility floor. This pack paints with Qt Quick Basic. |
| Qt Generic | Functional fallback over Qt Quick Basic. Compact fields and bands are 30/32 logical px. It accepts readable Qt palette roles where available. No KDE or GTK library is required by this selection. |
| Windows and macOS | **NOT IMPLEMENTED / NOT QUALIFIED**. Auto can retain the identity on the corresponding real QPA while resolving Qt Generic as its presentation. Target OS plus a pinned native Writer capture and runtime/behavior check are needed before implementing either pack. |

Appearance in the existing development UI offers Auto, Breeze, Adwaita and Qt Generic for the
Classic layout with its default skin. Selection is session-scoped. A product Settings surface
and persistence remain future work. The selected pack does not take ownership of density, locale,
color mode, window decoration, file dialogs, the platform accessibility bridge, clipboard or IME.
Standard and Touch retain the 36/48 logical-pixel interaction targets. The Classic Compact menubar
still honors the 30 px project floor, including where native Adwaita can render a shorter band.
Dark and High Contrast remain supported application modes. Exact Dark, High Contrast and final
Human visual parity remain separate qualification claims.

| System Native boundary | Current conclusion |
|---|---|
| Linux | Native window decoration, file dialog, clipboard and input context can be retained. Qt Basic shell does not claim to reproduce KDE widgets. Linux Fusion is platform-oriented rather than a native KDE widget implementation. |
| Windows | Qt's Windows style is platform-specific. Prototype at startup behind the semantic contract; no Windows kit/runtime run this phase. |
| macOS | Qt macOS style and native menus require an actual macOS deployment/runtime. No self-drawn substitute is accepted as native completion. |
| Android/iOS | Native dialog/input/file access and supported style availability differ. Qt mobile kits/device validation remain required; no inference from a narrow desktop window. |

Next research: startup-selected true platform style behind the same semantics, with a restart-required mode if necessary. First isolate components whose custom backgrounds would override native painting. Do not advertise runtime System Native switching until those variants and their actual platform behavior are tested.

States are Normal, Hover, Pressed, Checked, Disabled and Keyboard Focus. Color is not the sole state cue: native checked/enabled/accessibility state and focus borders remain. Normal text and muted text target contrast >=4.5:1, focus/accent against surface >=3:1; DesignLabTests checks the resolved roles across LO/MD3/Light/Dark, all densities and High Contrast. These role-level checks do not replace full accessibility/device review.

Popover keyboard behavior follows Qt's [Popup documentation](https://doc.qt.io/qt-6/qml-qtquick-controls-popup.html): Escape closure requires active popup focus. LmPopover requests focus, and ColorPicker explicitly focuses its current swatch and restores the invoking picker on dismissal.
